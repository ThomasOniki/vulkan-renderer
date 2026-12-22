#include "vulkan-renderer/compute_context.hpp"

#include <vulkan/vulkan_core.h>

#include "common.hpp"
#include "vulkan-renderer/compute_pipeline.hpp"
#include "vulkan-renderer/gpu_buffer.hpp"
#include "vulkan-renderer/state.hpp"
#include "yacsl/containers/vector.hpp"
#include "yacsl/debug/assert.hpp"
#include "yacsl/debug/log.hpp"
#include "yacsl/math/vector.hpp"
#include "yacsl/memory/arena.hpp"
#include "yacsl/ranges/slice.hpp"
#include "yacsl/type_aliases.hpp"

using yacsl::containers::Vector;
using yacsl::debug::assert_eq, yacsl::debug::log_debug,
    yacsl::debug::log_trace1;
using yacsl::ranges::Slice, yacsl::u32, yacsl::u64;

namespace vulkan_renderer {

ComputeContext::ComputeContext() noexcept {
  VkCommandBufferAllocateInfo info = {
      .sType              = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO,
      .commandPool        = STATE->cmd_pool,
      .level              = VK_COMMAND_BUFFER_LEVEL_PRIMARY,
      .commandBufferCount = 1,
  };
  assert_eq(STATE->vk.AllocateCommandBuffers(STATE->device, &info, &_handle),
            VK_SUCCESS);
  log_debug("Allocated command buffer {}", _handle);
}

ComputeContext::~ComputeContext() noexcept {
  if (_handle != VK_NULL_HANDLE) {
    wait_queue_idle();
    STATE->vk.FreeCommandBuffers(STATE->device, STATE->cmd_pool, 1, &_handle);
    log_debug("Freed command buffer {}", _handle);
  }
}

BindGroup
ComputeContext::create_bind_group(this ComputeContext& /*self*/,
                                  BindGroup::Description const& desc) noexcept {
  return vulkan_renderer::create_bind_group(desc, 1);
}

void ComputeContext::begin(this ComputeContext& self) noexcept {
  VkCommandBufferBeginInfo info = {
      .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO,
  };
  assert_eq(STATE->vk.BeginCommandBuffer(self._handle, &info), VK_SUCCESS);
  log_trace1("Began command buffer {}", self._handle);
}

void ComputeContext::end(this ComputeContext& self) noexcept {
  assert_eq(STATE->vk.EndCommandBuffer(self._handle), VK_SUCCESS);
  log_trace1("Ended command buffer {}", self._handle);
}

void ComputeContext::copy_buffers(
    this ComputeContext& self, GPUBuffer const& src, GPUBuffer const& dst,
    Slice<VkBufferCopy const, u32> regions) noexcept {
  STATE->vk.CmdCopyBuffer(self._handle, src._buffer, dst._buffer, regions.len(),
                          regions.data());
  log_trace1("Copied {} regions of buffer {} to buffer {}", regions.len(),
             src._buffer, dst._buffer);
}

void ComputeContext::bind(this ComputeContext& self,
                          ComputePipeline&     pipeline) noexcept {
  STATE->vk.CmdBindPipeline(self._handle, VK_PIPELINE_BIND_POINT_COMPUTE,
                            pipeline._pipeline);
  log_trace1("Bound compute pipeline {}", pipeline._pipeline);
}

void ComputeContext::bind(this ComputeContext& self, BindGroup const& group,
                          VkPipelineLayout pipeline_layout) noexcept {
  STATE->vk.CmdBindDescriptorSets(self._handle, VK_PIPELINE_BIND_POINT_COMPUTE,
                                  pipeline_layout, 0, 1, &group._sets[0], 0,
                                  nullptr);
  log_trace1("Bound descriptor set {}", group);
}

void ComputeContext::dispatch(
    this ComputeContext&          self,
    yacsl::math::Vec3<yacsl::u32> dimensions) noexcept {
  STATE->vk.CmdDispatch(self._handle, dimensions[0], dimensions[1],
                        dimensions[2]);
  log_trace1("Dispatched {}x{}x{} threads", dimensions[0], dimensions[1],
             dimensions[2]);
}

void ComputeContext::submit(this ComputeContext const& self,
                            SubmitInfo                 submit_info) noexcept {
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
      .pCommandBuffers    = &self._handle,
      .signalSemaphoreCount =
          submit_info.signal_semaphore == VK_NULL_HANDLE ? u32{0} : u32{1},
      .pSignalSemaphores = &submit_info.signal_semaphore,
  };
  assert_eq(
      STATE->vk.QueueSubmit(STATE->queue, 1, &info, submit_info.signal_fence),
      VK_SUCCESS);
  log_trace1("Submitted command buffer {}", self._handle);
}

void ComputeContext::wait_queue_idle() noexcept {
  log_debug("Waiting for queue {}...", STATE->queue);
  assert_eq(STATE->vk.QueueWaitIdle(STATE->queue), VK_SUCCESS);
}

} // namespace vulkan_renderer
