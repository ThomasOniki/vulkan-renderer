#pragma once

#include <vulkan/vulkan_core.h>

#include "vulkan-renderer/compiler/export.hpp"
#include "vulkan-renderer/data_type.hpp"
#include "yacsl/containers/string.hpp"
#include "yacsl/containers/vector.hpp"
#include "yacsl/memory/arena.hpp"
#include "yacsl/memory/lifetimes.hpp"
#include "yacsl/ranges/slice.hpp"
#include "yacsl/ranges/string_view.hpp"
#include "yacsl/type_aliases.hpp"

namespace vulkan_renderer {
class BindGroup;

struct Material {
  yacsl::containers::Vector32<DataType> vertex_attribute_types;

  yacsl::containers::String vertex_glsl   = nullptr;
  yacsl::containers::String fragment_glsl = nullptr;

  yacsl::containers::Vector32<BindGroup*> bind_groups;

  VkPrimitiveTopology topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;

  constexpr bool operator==(this Material const&,
                            Material const&) noexcept = default;
};

} // namespace vulkan_renderer
