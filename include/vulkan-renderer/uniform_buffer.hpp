#pragma once

#include <vulkan/vulkan_core.h>

#include "vulkan-renderer/compiler/export.hpp"

namespace vulkan_renderer {

class UniformBuffer {
public:
  UniformBuffer(VkDeviceSize section_size, VkBuffer buffer,
                VkDeviceMemory memory, void* mapped) noexcept
      : _section_size(section_size), _buffer(buffer), _memory(memory),
        _mapped(mapped) {}

  constexpr UniformBuffer() noexcept = default;
  ~UniformBuffer() noexcept { deinit(); }

  UniformBuffer(UniformBuffer const&)                       = delete;
  auto operator=(this UniformBuffer&, UniformBuffer const&) = delete;

  UniformBuffer(UniformBuffer&& other) noexcept
      : _section_size(other._section_size), _buffer(other._buffer),
        _memory(other._memory), _mapped(other._mapped) {
    other._buffer = VK_NULL_HANDLE;
  }
  UniformBuffer& operator=(this UniformBuffer& self,
                           UniformBuffer&&     other) noexcept {
    self.deinit();
    self._section_size = other._section_size;
    self._buffer       = other._buffer;
    self._memory       = other._memory;
    self._mapped       = other._mapped;
    other._buffer      = VK_NULL_HANDLE;
    return self;
  }

public:
  VkDeviceSize   _section_size = 0;
  VkBuffer       _buffer       = VK_NULL_HANDLE;
  VkDeviceMemory _memory       = VK_NULL_HANDLE;
  void*          _mapped       = nullptr;

  void deinit(this UniformBuffer& self) noexcept VULKAN_RENDERER_API;
};

} // namespace vulkan_renderer
