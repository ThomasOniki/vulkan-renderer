#pragma once

#include "vulkan-renderer/render_pipeline_desc.hpp"
#include "yacsl/ranges/slice.hpp"
#include "yacsl/type_aliases.hpp"

namespace vulkan_renderer {

struct ObjectDesc {
  RenderPipelineDesc pipeline_desc;
  IndexType          index_type = IndexType::U32;

  yacsl::ranges::Slice<yacsl::u8 const> vertices = {nullptr, 0ZU};
  yacsl::ranges::Slice<yacsl::u8 const> indices  = {nullptr, 0ZU};

  constexpr bool operator==(this ObjectDesc const&,
                            ObjectDesc const&) noexcept = default;
};

struct SceneDesc {
  yacsl::ranges::Slice<ObjectDesc> objects;
};

} // namespace vulkan_renderer
