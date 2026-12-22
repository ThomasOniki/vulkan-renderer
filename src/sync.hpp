#pragma once

#include "vulkan-renderer/state.hpp"
#include "yacsl/debug/assert.hpp"
#include <vulkan/vulkan_core.h>

namespace vulkan_renderer {

inline VkSemaphore create_semaphore() noexcept {
  VkSemaphoreCreateInfo info = {
      .sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO,
  };
  VkSemaphore semaphore = VK_NULL_HANDLE;
  yacsl::debug::assert_eq(
      STATE->vk.CreateSemaphore(STATE->device, &info,
                                &STATE->vk_cpu_alloc_callbacks, &semaphore),
      VK_SUCCESS);
  return semaphore;
}

inline VkFence create_fence(VkFenceCreateFlags flags) noexcept {
  VkFenceCreateInfo info = {
      .sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO,
      .flags = flags,
  };
  VkFence fence = VK_NULL_HANDLE;
  yacsl::debug::assert_eq(STATE->vk.CreateFence(STATE->device, &info,
                                                &STATE->vk_cpu_alloc_callbacks,
                                                &fence),
                          VK_SUCCESS);
  return fence;
}

} // namespace vulkan_renderer
