#pragma once

#include "vulkan-renderer/vertex_desc.hpp"
#include "yacsl/ranges/slice.hpp"
#include "yacsl/type_aliases.hpp"

namespace vulkan_renderer {

// size = (usize)type
enum class IndexType : yacsl::u8 {
  U16 = 2,
  U32 = 4,
};

struct GraphicsPipelineDesc {
  VertexDesc vertex_desc;
  IndexType  index_type = IndexType::U32;

  // This must be a SPIRV 1.0 binary with entrypoints vsmain and fsmain.
  yacsl::ranges::Slice<yacsl::u8 const> shader_code = {nullptr, 0ZU};

  constexpr bool operator==(this GraphicsPipelineDesc const&,
                            GraphicsPipelineDesc const&) noexcept = default;
};

} // namespace vulkan_renderer
