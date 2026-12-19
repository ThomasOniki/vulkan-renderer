#pragma once

#include "vulkan-renderer/state.hpp"
#include "yacsl/debug/assert.hpp"

namespace vulkan_renderer {

inline VkImageView create_image_view(VkImage image, VkFormat format) noexcept {
  VkImageViewCreateInfo info = {
      .sType    = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO,
      .image    = image,
      .viewType = VK_IMAGE_VIEW_TYPE_2D,
      .format   = format,
      .subresourceRange =
          {
              .aspectMask = VK_IMAGE_ASPECT_COLOR_BIT,
              .levelCount = 1,
              .layerCount = 1,
          },
  };
  VkImageView image_view = VK_NULL_HANDLE;
  yacsl::debug::assert_eq(
      STATE->vk.CreateImageView(STATE->device, &info,
                                &STATE->vk_cpu_alloc_callbacks, &image_view),
      VK_SUCCESS);
  return image_view;
}

} // namespace vulkan_renderer
