#include "vulkan-renderer/scene_data.hpp"
#include "vulkan-renderer/object_desc.hpp"
#include "vulkan-renderer/scene_desc.hpp"
#include "yacsl/containers/hash_map.hpp"
#include "yacsl/containers/vector.hpp"
#include "yacsl/memory/arena.hpp"
#include "yacsl/type_aliases.hpp"
#include <vulkan/vulkan_core.h>

namespace vulkan_renderer {

SceneData::SceneData(SceneDesc const& desc) noexcept {
  struct Hash {
    constexpr yacsl::usize operator()(
        this Hash const& /*self*/,
        vulkan_renderer::SceneData::PipelineDesc const& pipeline) noexcept {
      return static_cast<yacsl::usize>(pipeline.index_type) * 1234 ^
             pipeline.vertex_desc.stride;
    }
  };
  using yacsl::usize;
  using yacsl::containers::HashMap, yacsl::containers::Vector;
  auto index_map = HashMap<SceneData::PipelineDesc, Vector<usize>, 8,
                           yacsl::memory::MainArenaAllocator, Hash>(8);

  for (usize const obj_index : desc.objects.indices()) {
    PipelineDesc pipeline_desc = {
        .vertex_desc = desc.objects[obj_index].vertex_desc,
        .index_type  = desc.objects[obj_index].index_type,
    };
    auto inserted = index_map.try_insert(pipeline_desc, 1ZU, obj_index);
    if (inserted.is_error()) {
      inserted.error_unchecked().push(obj_index);
    }
  }

  for (auto const& [pipeline_desc, indices] : index_map) {
    draw_calls_.push(DrawCall{
        .desc = pipeline_desc,
        .indirect_buffer_offset =
            indirect_commands_.len() * sizeof(VkDrawIndexedIndirectCommand),
        .indirect_draw_count = static_cast<yacsl::u32>(indices.len()),
    });
    for (auto const index : indices) {
      yacsl::u32 stride = desc.objects[index].vertex_desc.stride;
      vertices_.resize((vertices_.len() + stride - 1) -
                       (vertices_.len() + stride - 1) % stride);

      auto index_size = static_cast<yacsl::u32>(desc.objects[index].index_type);
      indirect_commands_.push(VkDrawIndexedIndirectCommand{
          .indexCount = static_cast<yacsl::u32>(
              desc.objects[index].indices.len() / index_size),
          .instanceCount = 1,
          .firstIndex    = static_cast<yacsl::u32>(indices_.len() / index_size),
          .vertexOffset  = static_cast<yacsl::i32>(vertices_.len() / stride),
          .firstInstance = 0,
      });

      vertices_.push_range(desc.objects[index].vertices);
      indices_.push_range(desc.objects[index].indices);
    }
  }
}

} // namespace vulkan_renderer
