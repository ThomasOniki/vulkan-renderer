#pragma once

#include "vulkan-renderer/compiler/export.hpp"
#include "yacsl/ranges/slice.hpp"
#include "yacsl/type_aliases.hpp"
#include <vulkan/vulkan_core.h>

namespace vulkan_renderer {

class GPUBuffer {
public:
  enum class MemoryType : yacsl::u8 {
    GPUOptimalReadOnly,
    GPUOptimalWriteOnly,
    GPUOptimalReadWrite,
    MapOnWrite,
    AlwaysMap,
  };

  struct Layout {
    yacsl::usize section_size  = 0;
    yacsl::u32   section_count = 1;
  };

  // VK_BUFFER_USAGE_TRANSFER_SRC_BIT will be added automatically when
  // memory_type == MemoryType::Optimal
  explicit GPUBuffer(Layout layout, VkBufferUsageFlags usage,
                     MemoryType memory_type) noexcept VULKAN_RENDERER_API;

  explicit GPUBuffer(
      yacsl::ranges::Slice<yacsl::u8 const> data, VkBufferUsageFlags usage,
      MemoryType memory_type = MemoryType::GPUOptimalWriteOnly) noexcept
      VULKAN_RENDERER_API
      : GPUBuffer({.section_size = data.len(), .section_count = 1}, usage,
                  memory_type) {
    write(data);
  }

  ~GPUBuffer() noexcept { deinit(); }

  GPUBuffer() noexcept = default;

  GPUBuffer(GPUBuffer&& other) noexcept
      : buffer_(other.buffer_), memory_(other.memory_),
        padded_section_size_(other.padded_section_size_),
        memory_type_(other.memory_type_) {
    other.buffer_ = VK_NULL_HANDLE;
  }

  GPUBuffer& operator=(this GPUBuffer& self, GPUBuffer&& other) noexcept {
    self.deinit();
    self.buffer_              = other.buffer_;
    self.memory_              = other.memory_;
    self.padded_section_size_ = other.padded_section_size_;
    self.memory_type_         = other.memory_type_;
    other.buffer_             = VK_NULL_HANDLE;
    return self;
  }

  GPUBuffer(GPUBuffer const&)                             = delete;
  GPUBuffer& operator=(this GPUBuffer&, GPUBuffer const&) = delete;

  struct RWInfo {
    yacsl::u32 section;
  };

  // May use a staging buffer if memory_type_ is GPUOptimal.
  void write(this GPUBuffer& self, yacsl::ranges::Slice<yacsl::u8 const> data,
             RWInfo info = {0}) noexcept {
    self.access(info, &data, true);
  }
  void read(this GPUBuffer& self, yacsl::ranges::Slice<yacsl::u8> data,
            RWInfo info = {0}) noexcept {
    self.access(info, &data, false);
  }

  [[nodiscard]] auto padded_section_size(this GPUBuffer const& self) noexcept {
    return self.padded_section_size_;
  }
  [[nodiscard]] auto handle(this GPUBuffer const& self) noexcept {
    return self.buffer_;
  }

private:
  void access(this GPUBuffer& self, RWInfo info, void* pvoid_data,
              bool write) noexcept VULKAN_RENDERER_API;

private:
  VkBuffer       buffer_              = VK_NULL_HANDLE;
  VkDeviceMemory memory_              = VK_NULL_HANDLE;
  yacsl::usize   padded_section_size_ = 0;
  void*          mapped_              = nullptr;
  MemoryType     memory_type_         = MemoryType::GPUOptimalReadOnly;

private:
  void deinit(this GPUBuffer& self) noexcept VULKAN_RENDERER_API;
};

} // namespace vulkan_renderer
