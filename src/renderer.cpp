#include "vulkan-renderer/renderer.hpp"
#include "vulkan-renderer/cmd_encoder.hpp"
#include "vulkan-renderer/render_pipeline.hpp"
#include "vulkan-renderer/scene.hpp"
#include "yacsl/containers/hash_map.hpp"
#include "yacsl/containers/vector.hpp"
#include "yacsl/memory/lifetimes.hpp"
#include "yacsl/type_aliases.hpp"
#include <vulkan/vulkan_core.h>

namespace vulkan_renderer {

using yacsl::u8, yacsl::u32, yacsl::u64, yacsl::usize;
using yacsl::containers::HashMap, yacsl::containers::Vector,
    yacsl::containers::Vector32;

namespace {
struct Key {
  RenderPipeline::Description   pipeline_desc;
  Scene::Description::IndexType index_type = Scene::Description::IndexType::U16;

  constexpr bool operator==(this Key const&, Key const&) = default;
};

struct Hash {
  constexpr usize operator()(this Hash const& /*self*/,
                             Key const& key) noexcept {
    return static_cast<u32>(key.index_type) * 123 ^
           key.pipeline_desc.vertex_desc.stride * 456 ^
           key.pipeline_desc.vertex_desc.attributes.len() * 789;
  }
};
} // namespace

Scene Renderer::load_scene(this Renderer const& /*self*/,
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
            .pipeline_desc = desc.objects[obj_index].pipeline_desc,
            .index_type    = desc.objects[obj_index].index_type,
        },
        1ZU, obj_index);
    if (inserted.is_error()) {
      inserted.error_unchecked().push(obj_index);
    }
  }

  for (auto const& [key, mapped_indices] : index_map) {
    draw_calls.push(Scene::DrawCall{
        .pipeline   = RenderPipeline(key.pipeline_desc, VK_NULL_HANDLE),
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
      u32 stride = desc.objects[index].pipeline_desc.vertex_desc.stride;
      vertices.resize((vertices.len() + stride - 1) -
                      (vertices.len() + stride - 1) % stride);

      auto index_size = static_cast<u32>(desc.objects[index].index_type);
      indirect_commands.push(VkDrawIndexedIndirectCommand{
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
  scene.vertex_buffer_ =
      GPUBuffer(vertices.bytes(), VK_BUFFER_USAGE_VERTEX_BUFFER_BIT);
  scene.index_buffer_ =
      GPUBuffer(indices.bytes(), VK_BUFFER_USAGE_INDEX_BUFFER_BIT);
  scene.indirect_buffer_ = GPUBuffer(
      {indirect_commands.bytes().data(), indirect_commands.bytes().len()},
      VK_BUFFER_USAGE_INDIRECT_BUFFER_BIT);
  scene.draw_calls_ = yacsl::memory::move(draw_calls);
  return scene;
}

void Renderer::render_scene(this Renderer const& /*self*/, CmdEncoder& encoder,
                            Scene const& scene) noexcept {
  VkIndexType index_type = VK_INDEX_TYPE_MAX_ENUM;
  encoder.bind_vertex_buffer(scene.vertex_buffer_,
                             {0, scene.vertex_buffer_.padded_section_size()});
  for (auto& draw_call : scene.draw_calls_) {
    if (index_type != draw_call.index_type) {
      index_type = draw_call.index_type;
      encoder.bind_index_buffer(scene.index_buffer_,
                                {0, scene.index_buffer_.padded_section_size()},
                                index_type);
    }
    encoder.bind_pipeline(draw_call.pipeline);

    encoder.draw_indexed_indirect(scene.indirect_buffer_,
                                  draw_call.indirect_draw_range);
  }
}

} // namespace vulkan_renderer
