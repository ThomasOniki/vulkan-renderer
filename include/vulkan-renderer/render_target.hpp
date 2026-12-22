#pragma once

#include "yacsl/math/vector.hpp"
#include "yacsl/type_aliases.hpp"
#include <vulkan/vulkan_core.h>

namespace vulkan_renderer {

// Non owning
struct RenderTarget {
  VkFramebuffer                 framebuffer = VK_NULL_HANDLE;
  VkRenderPass                  render_pass = VK_NULL_HANDLE;
  VkSwapchainKHR                swapchain   = VK_NULL_HANDLE;
  yacsl::math::Vec2<yacsl::u32> size        = {0, 0};
  yacsl::u32                    frame_index = 0;
};

} // namespace vulkan_renderer
