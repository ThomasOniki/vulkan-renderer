#include "vulkan-renderer/cmd_buffer.hpp"
#include "vulkan-renderer/context.hpp"
#include "yacsl/debug/assert.hpp"
#include <vulkan/vulkan_core.h>

using yacsl::debug::assert_eq;

namespace vulkan_renderer {

CmdBuffer::CmdBuffer(Context& context) noexcept : context_(&context) {
  VkCommandBufferAllocateInfo info = {
      .sType              = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO,
      .commandPool        = context.cmd_pool(),
      .level              = VK_COMMAND_BUFFER_LEVEL_PRIMARY,
      .commandBufferCount = 1,
  };
  assert_eq(vkAllocateCommandBuffers(context.device(), &info, &cmd_buf_),
            VK_SUCCESS);
}

CmdBuffer::~CmdBuffer() noexcept {
  if (context_ != nullptr) {
    vkQueueWaitIdle(context_->queue());
    vkFreeCommandBuffers(context_->device(), context_->cmd_pool(), 1,
                         &cmd_buf_);
  }
}

void CmdBuffer::begin(this CmdBuffer& self) noexcept {
  VkCommandBufferBeginInfo info = {
      .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO,
  };
  assert_eq(vkBeginCommandBuffer(self.cmd_buf_, &info), VK_SUCCESS);
}

void CmdBuffer::end(this CmdBuffer& self) noexcept {
  assert_eq(vkEndCommandBuffer(self.cmd_buf_), VK_SUCCESS);
}

void CmdBuffer::submit(this CmdBuffer const& self,
                       SubmitInfo            submit_info) noexcept {
  VkPipelineStageFlags wait_stages =
      VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
  VkSubmitInfo info = {
      .sType                = VK_STRUCTURE_TYPE_SUBMIT_INFO,
      .waitSemaphoreCount   = submit_info.wait_semaphores.len(),
      .pWaitSemaphores      = submit_info.wait_semaphores.data(),
      .pWaitDstStageMask    = &wait_stages,
      .commandBufferCount   = 1,
      .pCommandBuffers      = &self.cmd_buf_,
      .signalSemaphoreCount = 1,
      .pSignalSemaphores    = &submit_info.signal_semaphore,
  };
  assert_eq(
      vkQueueSubmit(self.context_->queue(), 1, &info, submit_info.signal_fence),
      VK_SUCCESS);
}

} // namespace vulkan_renderer
