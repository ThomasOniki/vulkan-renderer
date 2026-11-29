#pragma once

#include "vulkan-renderer/vertex_desc.hpp"

namespace vulkan_renderer {

// size = (usize)type
enum class IndexType : yacsl::u8 {
  U16 = 2,
  U32 = 4,
};

struct GraphicsPipelineDesc {
  VertexDesc vertex_desc;
  IndexType  index_type = IndexType::U32;

  constexpr bool operator==(this GraphicsPipelineDesc const&,
                            GraphicsPipelineDesc const&) noexcept = default;
};

} // namespace vulkan_renderer
