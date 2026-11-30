#pragma once

#include "vulkan-renderer/compiler/export.hpp"
#include "yacsl/ranges/slice.hpp"
#include "yacsl/type_aliases.hpp"
#include <vulkan/vulkan_core.h>

namespace vulkan_renderer {

class GPUBuffer {
public:
  enum class MemoryType : yacsl::u8 {
    Mappable,
    Optimal,
  };

  // VK_BUFFER_USAGE_TRANSFER_SRC_BIT will be added automatically when
  // memory_type == MemoryType::Optimal
  explicit GPUBuffer(yacsl::u64 size, VkBufferUsageFlags usage,
                     MemoryType memory_type) noexcept VULKAN_RENDERER_API;

  explicit GPUBuffer(yacsl::ranges::Slice<yacsl::u8 const, yacsl::u64> data,
                     VkBufferUsageFlags                                usage,
                     MemoryType memory_type = MemoryType::Optimal) noexcept
      VULKAN_RENDERER_API : GPUBuffer(data.len(), usage, memory_type) {
    write(data);
  }

  ~GPUBuffer() noexcept { deinit(); }

  GPUBuffer() noexcept = default;

  GPUBuffer(GPUBuffer&& other) noexcept
      : buffer_(other.buffer_), memory_(other.memory_), size_(other.size_),
        memory_type_(other.memory_type_) {
    other.buffer_ = VK_NULL_HANDLE;
  }

  GPUBuffer& operator=(this GPUBuffer& self, GPUBuffer&& other) noexcept {
    self.deinit();
    self.buffer_      = other.buffer_;
    self.memory_      = other.memory_;
    self.size_        = other.size_;
    self.memory_type_ = other.memory_type_;
    other.buffer_     = VK_NULL_HANDLE;
    return self;
  }

  GPUBuffer(GPUBuffer const&)                             = delete;
  GPUBuffer& operator=(this GPUBuffer&, GPUBuffer const&) = delete;

  // May use a staging buffer if memory_type_ is Optimal.
  void write(this GPUBuffer&                                   self,
             yacsl::ranges::Slice<yacsl::u8 const, yacsl::u64> data,
             yacsl::u64 offset = 0) noexcept VULKAN_RENDERER_API;

  [[nodiscard]] auto size(this GPUBuffer const& self) noexcept {
    return self.size_;
  }
  [[nodiscard]] auto handle(this GPUBuffer const& self) noexcept {
    return self.buffer_;
  }

private:
  VkBuffer       buffer_      = VK_NULL_HANDLE;
  VkDeviceMemory memory_      = VK_NULL_HANDLE;
  yacsl::u64     size_        = 0;
  MemoryType     memory_type_ = MemoryType::Mappable;

private:
  void deinit(this GPUBuffer& self) noexcept VULKAN_RENDERER_API;
};

} // namespace vulkan_renderer
