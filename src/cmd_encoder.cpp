#include "vulkan-renderer/cmd_encoder.hpp"
#include "vulkan-renderer/context.hpp"
#include "yacsl/containers/vector.hpp"
#include "yacsl/debug/assert.hpp"
#include "yacsl/ranges/slice.hpp"
#include "yacsl/type_aliases.hpp"
#include <vulkan/vulkan_core.h>

using yacsl::debug::assert_eq, yacsl::containers::Vector;
using yacsl::ranges::Slice, yacsl::u32, yacsl::u64;

namespace vulkan_renderer {

CmdEncoder::CmdEncoder() noexcept {
  VkCommandBufferAllocateInfo info = {
      .sType              = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO,
      .commandPool        = CONTEXT->cmd_pool,
      .level              = VK_COMMAND_BUFFER_LEVEL_PRIMARY,
      .commandBufferCount = 1,
  };
  assert_eq(
      CONTEXT->vk.AllocateCommandBuffers(CONTEXT->device, &info, &cmd_encoder_),
      VK_SUCCESS);
}

CmdEncoder::~CmdEncoder() noexcept {
  if (cmd_encoder_ != VK_NULL_HANDLE) {
    CONTEXT->vk.QueueWaitIdle(CONTEXT->queue);
    CONTEXT->vk.FreeCommandBuffers(CONTEXT->device, CONTEXT->cmd_pool, 1,
                                   &cmd_encoder_);
  }
}

void CmdEncoder::begin(this CmdEncoder& self) noexcept {
  VkCommandBufferBeginInfo info = {
      .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO,
  };
  assert_eq(CONTEXT->vk.BeginCommandBuffer(self.cmd_encoder_, &info), VK_SUCCESS);
}

void CmdEncoder::end(this CmdEncoder& self) noexcept {
  assert_eq(CONTEXT->vk.EndCommandBuffer(self.cmd_encoder_), VK_SUCCESS);
}

void CmdEncoder::copy_buffers(this CmdEncoder& self, GPUBuffer const& src,
                              GPUBuffer const&               dst,
                              Slice<VkBufferCopy const, u32> regions) noexcept {
  CONTEXT->vk.CmdCopyBuffer(self.cmd_encoder_, src.handle(), dst.handle(),
                            regions.len(), regions.data());
}

void CmdEncoder::submit(this CmdEncoder const& self,
                        SubmitInfo             submit_info) noexcept {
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
      .pCommandBuffers    = &self.cmd_encoder_,
      .signalSemaphoreCount =
          submit_info.signal_semaphore == VK_NULL_HANDLE ? u32{0} : u32{1},
      .pSignalSemaphores = &submit_info.signal_semaphore,
  };
  assert_eq(CONTEXT->vk.QueueSubmit(CONTEXT->queue, 1, &info,
                                    submit_info.signal_fence),
            VK_SUCCESS);
}

} // namespace vulkan_renderer
