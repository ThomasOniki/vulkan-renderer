#include "vulkan-renderer/uniform_buffer.hpp"
#include "vulkan-renderer/state.hpp"
#include "yacsl/debug/log.hpp"

using yacsl::debug::log_debug;

namespace vulkan_renderer {

void UniformBuffer::deinit(this UniformBuffer& self) noexcept {
  STATE->vk.UnmapMemory(STATE->device, self._memory);
  STATE->vk.FreeMemory(STATE->device, self._memory,
                       &STATE->vk_cpu_alloc_callbacks);
  STATE->vk.DestroyBuffer(STATE->device, self._buffer,
                          &STATE->vk_cpu_alloc_callbacks);
  log_debug("Destroyed buffer {}", self._buffer);
}

} // namespace vulkan_renderer
