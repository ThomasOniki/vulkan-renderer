#include <vulkan/vulkan_core.h>

#include "vulkan-renderer/gpu_buffer.hpp"
#include "vulkan-renderer/material.hpp"
#include "vulkan-renderer/render_context.hpp"
#include "vulkan-renderer/scene.hpp"
#include "vulkan-renderer/state.hpp"
#include "yacsl/containers/hash_map.hpp"
#include "yacsl/containers/result.hpp"
#include "yacsl/containers/vector.hpp"
#include "yacsl/debug/log.hpp"
#include "yacsl/memory/arena.hpp"
#include "yacsl/memory/lifetimes.hpp"
#include "yacsl/ranges/integer_range.hpp"
#include "yacsl/ranges/slice.hpp"
#include "yacsl/type_aliases.hpp"

namespace vulkan_renderer {

using yacsl::u8, yacsl::u32, yacsl::u64, yacsl::usize;
using yacsl::containers::HashMap, yacsl::containers::Vector,
    yacsl::containers::Vector32;
using yacsl::debug::log_trace1;

namespace {
struct Key {
  Material*                     material;
  Scene::Description::IndexType index_type = Scene::Description::IndexType::U16;

  constexpr bool operator==(this Key const&, Key const&) = default;
};

struct Hash {
  constexpr usize operator()(this Hash const& /*self*/,
                             Key const& key) noexcept {
    return static_cast<u32>(key.index_type) * 123 ^
           key.material->_vertex_stride * 456 ^
           key.material->_vertex_attributes.len() * 789;
  }
};
} // namespace

Scene RenderContext::load_scene(this RenderContext const& /*self*/,
                                Scene::Description const& desc) noexcept {
  Vector<u8>                             vertices;
  Vector<u8>                             indices;
  Vector32<VkDrawIndexedIndirectCommand> indirect_commands;
  Vector<Scene::DrawCall, 16>            draw_calls;

  auto index_map =
      HashMap<Key, Vector<usize>, 8, yacsl::memory::MainArenaAllocator, Hash>(
          8);

  for (usize const obj_index : desc.objects.indices()) {
    auto inserted = index_map.try_insert(
        Key{
            .material   = &*desc.objects[obj_index].material,
            .index_type = desc.objects[obj_index].index_type,
        },
        1ZU, obj_index);
    if (inserted.is_error()) {
      inserted.error_unchecked().push(obj_index);
    }
  }

  for (auto const& [key, mapped_indices] : index_map) {
    draw_calls.push(Scene::DrawCall{
        .material   = key.material,
        .index_type = key.index_type == Scene::Description::IndexType::U16
                          ? VK_INDEX_TYPE_UINT16
                          : VK_INDEX_TYPE_UINT32,
        .indirect_draw_range =
            {
                indirect_commands.len(),
                indirect_commands.len() +
                    static_cast<u32>(mapped_indices.len()),
            },
    });
    for (auto const index : mapped_indices) {
      u32 stride = desc.objects[index].material->_vertex_stride;
      vertices.resize((vertices.len() + stride - 1) -
                      (vertices.len() + stride - 1) % stride);

      auto index_size = static_cast<u32>(desc.objects[index].index_type);
      indirect_commands.push({
          .indexCount =
              static_cast<u32>(desc.objects[index].indices.len() / index_size),
          .instanceCount = 1,
          .firstIndex    = static_cast<u32>(indices.len() / index_size),
          .vertexOffset  = static_cast<yacsl::i32>(vertices.len() / stride),
          .firstInstance = 0,
      });

      vertices.push_range(desc.objects[index].vertices);
      indices.push_range(desc.objects[index].indices);
    }
  }

  Scene scene;
  scene._vertex_buffer =
      GPUBuffer(vertices.bytes(), VK_BUFFER_USAGE_VERTEX_BUFFER_BIT);
  scene._index_buffer =
      GPUBuffer(indices.bytes(), VK_BUFFER_USAGE_INDEX_BUFFER_BIT);
  scene._indirect_buffer = GPUBuffer(
      {indirect_commands.bytes().data(), indirect_commands.bytes().len()},
      VK_BUFFER_USAGE_INDIRECT_BUFFER_BIT);
  scene._draw_calls = yacsl::memory::move(draw_calls);
  return scene;
}

void RenderContext::render_scene(this RenderContext const& self,
                                 Scene const&              scene) noexcept {
  VkIndexType index_type = VK_INDEX_TYPE_MAX_ENUM;

  VkCommandBuffer cmd_buf = self._cmd_bufs[self._frame_index];

  VkDeviceSize vbo_offset = 0;
  STATE->vk.CmdBindVertexBuffers(cmd_buf, 0, 1, &scene._vertex_buffer._buffer,
                                 &vbo_offset);

  log_trace1("Bound vertex buffer {}", scene._vertex_buffer._buffer);

  for (auto const& draw_call : scene._draw_calls) {
    if (index_type != draw_call.index_type) {
      index_type = draw_call.index_type;
      STATE->vk.CmdBindIndexBuffer(cmd_buf, scene._index_buffer._buffer, 0,
                                   index_type);
      log_trace1("Bound index buffer {} with type {}",
                 scene._index_buffer._buffer, index_type);

      Material& material = *draw_call.material;

      material.update_render_pass(self._render_pass);

      yacsl::containers::Vector32<VkDescriptorSet> sets;
      yacsl::u32                                   set_index = 0;

      if (material._descriptor_sets.len() > 0) {
        for (yacsl::u32 count : material._descriptor_set_instance_counts) {
          if (count == 1) {
            sets.push(material._descriptor_sets[set_index]);
          } else {
            yacsl::debug::assert_eq_unchecked(
                count, self._cmd_bufs.len(),
                "Tried to bind material that references a BindGroup created "
                "with another DrawContext!");
            sets.push(material._descriptor_sets[set_index + self._frame_index]);
          }
          set_index += count;
        }
        STATE->vk.CmdBindDescriptorSets(
            self._cmd_bufs[self._frame_index], VK_PIPELINE_BIND_POINT_GRAPHICS,
            material._layout, 0, sets.len(), sets.data(), 0, nullptr);
        log_trace1("Bound descriptor sets {}", sets);
      }

      STATE->vk.CmdBindPipeline(self._cmd_bufs[self._frame_index],
                                VK_PIPELINE_BIND_POINT_GRAPHICS,
                                material._pipeline);
      log_trace1("Bound graphics pipeline {}", material._pipeline);

      STATE->vk.CmdDrawIndexedIndirect(cmd_buf, scene._indirect_buffer._buffer,
                                       0, 1,
                                       sizeof(VkDrawIndexedIndirectCommand));
    }
  }
}

} // namespace vulkan_renderer
