#include "vulkan-renderer/gpu_buffer.hpp"
#include "vulkan-renderer/cmd_buffer.hpp"
#include "yacsl/containers/option.hpp"
#include "yacsl/debug/assert.hpp"
#include "yacsl/type_aliases.hpp"
#include "yacsl/utils/nil.hpp"
#include <vulkan/vulkan_core.h>

namespace vulkan_renderer {

using yacsl::u8, yacsl::u32, yacsl::u64, yacsl::containers::Option;
using yacsl::debug::assert_eq;

GPUBuffer::GPUBuffer(Context& context, u64 size, VkBufferUsageFlags usage,
                     MemoryType memory_type) noexcept
    : context_(&context), size_(size), memory_type_(memory_type) {
  if (memory_type_ != MemoryType::Mappable) {
    usage |= VK_BUFFER_USAGE_TRANSFER_DST_BIT;
  }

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
                                      &buffer_),
            VK_SUCCESS);

  VkMemoryRequirements requirements;
  context.vk().GetBufferMemoryRequirements(context_->device(), buffer_,
                                           &requirements);

  VkMemoryAllocateInfo alloc_info = {
      .sType           = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO,
      .allocationSize  = requirements.size,
      .memoryTypeIndex = memory_type == MemoryType::Mappable
                             ? context.device_info().mappable_memory_type_index
                             : context.device_info().optimal_memory_type_index,
  };
  assert_eq(context.vk().AllocateMemory(context.device(), &alloc_info,
                                        &context.vk_cpu_alloc_callbacks(),
                                        &memory_),
            VK_SUCCESS);

  assert_eq(
      context.vk().BindBufferMemory(context.device(), buffer_, memory_, 0),
      VK_SUCCESS);
}

void GPUBuffer::deinit(this GPUBuffer& self) noexcept {
  if (self.context_ != nullptr) {
    self.context_->vk().FreeMemory(self.context_->device(), self.memory_,
                                   &self.context_->vk_cpu_alloc_callbacks());
    self.context_->vk().DestroyBuffer(self.context_->device(), self.buffer_,
                                      &self.context_->vk_cpu_alloc_callbacks());
  }
}

void GPUBuffer::write(this GPUBuffer&                                   self,
                      yacsl::ranges::Slice<yacsl::u8 const, yacsl::u64> data,
                      yacsl::u64 offset) noexcept {
  GPUBuffer*        to_map         = &self;
  Option<GPUBuffer> staging_buffer = yacsl::utils::NIL;
  if (self.memory_type_ != MemoryType::Mappable) {
    to_map = &staging_buffer.emplace(*self.context_, data.len(),
                                     VK_BUFFER_USAGE_TRANSFER_SRC_BIT,
                                     MemoryType::Mappable);
  }

  void* mem = nullptr;
  assert_eq(self.context_->vk().MapMemory(self.context_->device(), self.memory_,
                                          0, data.len(), 0, &mem),
            VK_SUCCESS);
  memcpy(mem, data.data(), data.len());

  self.context_->vk().UnmapMemory(self.context_->device(), self.memory_);

  if (to_map != &self) {
    auto cmd_buf = CmdBuffer(*self.context_);
    cmd_buf.begin();
    VkBufferCopy region = {
        .srcOffset = 0,
        .dstOffset = offset,
        .size      = data.len(),
    };
    cmd_buf.copy_buffers(*to_map, self, {region});
    cmd_buf.end();
    cmd_buf.submit({});
    self.context_->vk().QueueWaitIdle(self.context_->queue());
  }
}

} // namespace vulkan_renderer
