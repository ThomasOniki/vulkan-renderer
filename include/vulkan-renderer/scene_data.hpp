#pragma once

#include "vulkan-renderer/compiler/export.hpp"
#include "vulkan-renderer/object_desc.hpp"
#include "vulkan-renderer/scene_desc.hpp"
#include "vulkan-renderer/vertex_desc.hpp"
#include "yacsl/containers/vector.hpp"
#include "yacsl/type_aliases.hpp"
#include <vulkan/vulkan_core.h>

namespace vulkan_renderer {

class SceneData {
public:
  explicit SceneData(SceneDesc const& desc) noexcept VULKAN_RENDERER_API;

  [[nodiscard]] auto draw_calls(this SceneData const& self) noexcept {
    return self.draw_calls_.slice();
  }
  [[nodiscard]] auto vertices(this SceneData const& self) noexcept {
    return self.vertices_.slice();
  }
  [[nodiscard]] auto indices(this SceneData const& self) noexcept {
    return self.indices_.slice();
  }
  [[nodiscard]] auto indirect_commands(this SceneData const& self) noexcept {
    return self.indirect_commands_.slice();
  }

private:
  struct PipelineDesc {
    VertexDesc vertex_desc;
    IndexType  index_type;

    constexpr bool operator==(this PipelineDesc const&,
                              PipelineDesc const&) noexcept = default;
  };
  struct DrawCall {
    PipelineDesc desc;
    yacsl::u64   indirect_buffer_offset = 0;
    yacsl::u32   indirect_draw_count    = 0;
  };

private:
  yacsl::containers::Vector<DrawCall>                     draw_calls_;
  yacsl::containers::Vector<yacsl::u8>                    vertices_;
  yacsl::containers::Vector<yacsl::u8>                    indices_;
  yacsl::containers::Vector<VkDrawIndexedIndirectCommand> indirect_commands_;
};

} // namespace vulkan_renderer
