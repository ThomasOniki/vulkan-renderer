#pragma once

#include "vulkan-renderer/compiler/export.hpp"
#include "vulkan-renderer/context.hpp"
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
  explicit GPUBuffer(Context& context, yacsl::u64 size,
                     VkBufferUsageFlags usage,
                     MemoryType memory_type) noexcept VULKAN_RENDERER_API;

  explicit GPUBuffer(
      Context& context, yacsl::ranges::Slice<yacsl::u8 const, yacsl::u64> data,
      VkBufferUsageFlags usage,
      MemoryType memory_type = MemoryType::Optimal) noexcept VULKAN_RENDERER_API
      : GPUBuffer(context, data.len(), usage, memory_type) {
    write(data);
  }

  ~GPUBuffer() noexcept VULKAN_RENDERER_API;

  GPUBuffer(GPUBuffer&& other) noexcept
      : context_(other.context_), buffer_(other.buffer_),
        memory_(other.memory_), size_(other.size_),
        memory_type_(other.memory_type_) {
    other.context_ = nullptr;
  }

  GPUBuffer(GPUBuffer const&)                             = delete;
  GPUBuffer& operator=(this GPUBuffer&, GPUBuffer const&) = delete;
  GPUBuffer& operator=(this GPUBuffer&, GPUBuffer&&)      = delete;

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
  Context*       context_;
  VkBuffer       buffer_ = VK_NULL_HANDLE;
  VkDeviceMemory memory_ = VK_NULL_HANDLE;
  yacsl::u64     size_;
  MemoryType     memory_type_;
};

} // namespace vulkan_renderer
