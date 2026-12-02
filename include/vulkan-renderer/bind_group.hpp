#pragma once

#include "vulkan-renderer/compiler/export.hpp"
#include "vulkan/vulkan_core.h"
#include "yacsl/type_aliases.hpp"

namespace vulkan_renderer {

class BindGroup {
public:
  struct Description {
    constexpr bool operator==(this Description, Description) = default;
  };

  explicit BindGroup(Description const& desc) noexcept VULKAN_RENDERER_API;
  ~BindGroup() noexcept VULKAN_RENDERER_API;

  BindGroup(BindGroup&&)                                       = delete;
  BindGroup(BindGroup const&)                                  = delete;
  BindGroup& operator=(this BindGroup& self, BindGroup&&)      = delete;
  BindGroup& operator=(this BindGroup& self, BindGroup const&) = delete;

private:
  yacsl::usize          pool_index_;
  VkDescriptorSetLayout layout_ = VK_NULL_HANDLE;
  VkDescriptorSet       set_    = VK_NULL_HANDLE;
};

} // namespace vulkan_renderer
