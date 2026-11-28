#include "vulkan-renderer/gpu_buffer.hpp"
#include "yacsl/debug/assert.hpp"
#include "yacsl/memory/lifetimes.hpp"
#include "yacsl/ranges/slice.hpp"
#include "yacsl/type_aliases.hpp"
#include <vulkan/vulkan_core.h>

namespace vulkan_renderer {

using yacsl::u8, yacsl::u32, yacsl::usize, yacsl::ranges::Slice;
using yacsl::debug::assert_, yacsl::debug::assert_eq;

GPUBuffer GPUBuffer::create(Context& context, usize size,
                            VkBufferUsageFlags usage,
                            MemoryType         memory_type) noexcept {
  auto buffer = GPUBuffer(context);

  yacsl::u32 const queue_family_index =
      context.device_info().queue_family_index;
  VkBufferCreateInfo info = {
      .sType                 = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO,
      .size                  = size,
      .usage                 = usage,
      .sharingMode           = VK_SHARING_MODE_EXCLUSIVE,
      .queueFamilyIndexCount = 1,
      .pQueueFamilyIndices   = &queue_family_index,
  };
  assert_eq(context.vk().CreateBuffer(context.device(), &info,
                                      &context.vk_cpu_alloc_callbacks(),
                                      &buffer.buffer_),
            VK_SUCCESS);

  VkMemoryAllocateInfo alloc_info = {
      .sType           = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO,
      .allocationSize  = size,
      .memoryTypeIndex = memory_type == MemoryType::Mappable
                             ? context.device_info().mappable_memory_type_index
                             : context.device_info().optimal_memory_type_index,
  };
  assert_eq(context.vk().AllocateMemory(context.device(), &alloc_info,
                                        &context.vk_cpu_alloc_callbacks(),
                                        &buffer.memory_),
            VK_SUCCESS);

  return buffer;
}

GPUBuffer::~GPUBuffer() noexcept {
  if (context_ != nullptr) {
    context_->vk().FreeMemory(context_->device(), memory_,
                              &context_->vk_cpu_alloc_callbacks());
    context_->vk().DestroyBuffer(context_->device(), buffer_,
                                 &context_->vk_cpu_alloc_callbacks());
  }
}

void GPUBuffer::map(this GPUBuffer&                    self,
                    yacsl::ranges::IntegerRange<usize> range) noexcept {
  assert_eq(self.context_->vk().MapMemory(
                self.context_->device(), self.memory_, range.begin(),
                range.end() - range.begin(), 0, &self.mapped_),
            VK_SUCCESS);
}
void GPUBuffer::unmap(this GPUBuffer& self) noexcept {
  self.context_->vk().UnmapMemory(self.context_->device(), self.memory_);
  self.mapped_ = nullptr;
}

void GPUBuffer::write_to_mapped(this GPUBuffer const&                 self,
                                yacsl::ranges::Slice<yacsl::u8 const> data,
                                yacsl::usize offset) noexcept {
  assert_(self.mapped_ != nullptr, "Tried to write to unmapped GPUBuffer!\n");

  yacsl::memory::copy(data, static_cast<u8*>(self.mapped_) + offset);
}

void GPUBuffer::flush_mapped(
    this GPUBuffer const&                     self,
    yacsl::ranges::IntegerRange<yacsl::usize> range) noexcept {
  VkMappedMemoryRange memory_range = {
      .sType  = VK_STRUCTURE_TYPE_MAPPED_MEMORY_RANGE,
      .memory = self.memory_,
      .offset = range.begin(),
      .size   = range.end() - range.begin(),
  };
  assert_eq(self.context_->vk().FlushMappedMemoryRanges(self.context_->device(),
                                                        1, &memory_range),
            VK_SUCCESS);
}

GPUBuffer GPUBuffer::create_filled(Context&                      context,
                                   Slice<u8 const, yacsl::usize> data,
                                   VkBufferUsageFlags usage) noexcept {
  // This is commented because I the buffer copying isn't implemented yet and
  // I'll forget to do it if create_filled() "just works" because it doesn't use
  // a staging buffer.
  // bool const both_mappable_and_optimal =
  //     context.device_info().mappable_memory_type_index ==
  //     context.device_info().optimal_memory_type_index;

  GPUBuffer staging_buffer = create(
      context, static_cast<usize>(data.len()),
      // both_mappable_and_optimal ? usage : VK_BUFFER_USAGE_TRANSFER_SRC_BIT,
      VK_BUFFER_USAGE_TRANSFER_SRC_BIT, MemoryType::Mappable);
  staging_buffer.map({0, data.len()});
  staging_buffer.write_to_mapped(data);
  staging_buffer.flush_mapped({0, data.len()});
  staging_buffer.unmap();

  // if (both_mappable_and_optimal) {
  //   return staging_buffer;
  // }

  GPUBuffer buffer =
      create(context, static_cast<usize>(data.len()),
             usage | VK_BUFFER_USAGE_TRANSFER_DST_BIT, MemoryType::Optimal);

  return buffer;
}

} // namespace vulkan_renderer
