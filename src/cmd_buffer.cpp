#include "vulkan-renderer/cmd_buffer.hpp"
#include "context.hpp"
#include "yacsl/containers/vector.hpp"
#include "yacsl/debug/assert.hpp"
#include "yacsl/ranges/slice.hpp"
#include "yacsl/type_aliases.hpp"
#include <vulkan/vulkan_core.h>

using yacsl::debug::assert_eq, yacsl::containers::Vector;
using yacsl::ranges::Slice, yacsl::u32, yacsl::u64;

namespace vulkan_renderer {

CmdBuffer::CmdBuffer() noexcept {
  VkCommandBufferAllocateInfo info = {
      .sType              = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO,
      .commandPool        = CONTEXT->cmd_pool(),
      .level              = VK_COMMAND_BUFFER_LEVEL_PRIMARY,
      .commandBufferCount = 1,
  };
  assert_eq(
      CONTEXT->vk().AllocateCommandBuffers(CONTEXT->device(), &info, &cmd_buf_),
      VK_SUCCESS);
}

CmdBuffer::~CmdBuffer() noexcept {
  if (cmd_buf_ != VK_NULL_HANDLE) {
    CONTEXT->vk().QueueWaitIdle(CONTEXT->queue());
    CONTEXT->vk().FreeCommandBuffers(CONTEXT->device(), CONTEXT->cmd_pool(), 1,
                                     &cmd_buf_);
  }
}

void CmdBuffer::begin(this CmdBuffer& self) noexcept {
  VkCommandBufferBeginInfo info = {
      .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO,
  };
  assert_eq(CONTEXT->vk().BeginCommandBuffer(self.cmd_buf_, &info), VK_SUCCESS);
}

void CmdBuffer::end(this CmdBuffer& self) noexcept {
  assert_eq(CONTEXT->vk().EndCommandBuffer(self.cmd_buf_), VK_SUCCESS);
}

void CmdBuffer::copy_buffers(this CmdBuffer& self, GPUBuffer const& src,
                             GPUBuffer const&               dst,
                             Slice<VkBufferCopy const, u32> regions) noexcept {
  CONTEXT->vk().CmdCopyBuffer(self.cmd_buf_, src.handle(), dst.handle(),
                              regions.len(), regions.data());
}

void CmdBuffer::submit(this CmdBuffer const& self,
                       SubmitInfo            submit_info) noexcept {
  Vector<VkSemaphore> wait_semaphores;
  wait_semaphores.reserve(submit_info.wait_infoes.len());
  Vector<VkPipelineStageFlags> wait_stages;
  wait_stages.reserve(submit_info.wait_infoes.len());

  for (auto wait_info : submit_info.wait_infoes) {
    wait_semaphores.push(wait_info.semaphore);
    wait_stages.push(wait_info.stage);
  }

  VkSubmitInfo info = {
      .sType              = VK_STRUCTURE_TYPE_SUBMIT_INFO,
      .waitSemaphoreCount = submit_info.wait_infoes.len(),
      .pWaitSemaphores    = wait_semaphores.data(),
      .pWaitDstStageMask  = wait_stages.data(),
      .commandBufferCount = 1,
      .pCommandBuffers    = &self.cmd_buf_,
      .signalSemaphoreCount =
          submit_info.signal_semaphore == VK_NULL_HANDLE ? u32{0} : u32{1},
      .pSignalSemaphores = &submit_info.signal_semaphore,
  };
  assert_eq(CONTEXT->vk().QueueSubmit(CONTEXT->queue(), 1, &info,
                                      submit_info.signal_fence),
            VK_SUCCESS);
}

} // namespace vulkan_renderer
