#include "vulkan-renderer/cmd_encoder.hpp"
#include "vulkan-renderer/compute_pipeline.hpp"
#include "vulkan-renderer/render_target.hpp"
#include "vulkan-renderer/state.hpp"
#include "yacsl/containers/stack_array.hpp"
#include "yacsl/containers/vector.hpp"
#include "yacsl/debug/assert.hpp"
#include "yacsl/debug/log.hpp"
#include "yacsl/ranges/slice.hpp"
#include "yacsl/type_aliases.hpp"
#include <vulkan/vulkan_core.h>

using yacsl::containers::StackArray, yacsl::containers::Vector;
using yacsl::debug::assert_eq, yacsl::debug::log_debug,
    yacsl::debug::log_trace1;
using yacsl::ranges::Slice, yacsl::u32, yacsl::u64;

namespace vulkan_renderer {

CmdEncoder::CmdEncoder() noexcept {
  VkCommandBufferAllocateInfo info = {
      .sType              = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO,
      .commandPool        = STATE->cmd_pool,
      .level              = VK_COMMAND_BUFFER_LEVEL_PRIMARY,
      .commandBufferCount = 1,
  };
  assert_eq(
      STATE->vk.AllocateCommandBuffers(STATE->device, &info, &_cmd_encoder),
      VK_SUCCESS);
  log_debug("Allocated command buffer {}", _cmd_encoder);
}

CmdEncoder::~CmdEncoder() noexcept {
  if (_cmd_encoder != VK_NULL_HANDLE) {
    wait_queue_idle();
    STATE->vk.FreeCommandBuffers(STATE->device, STATE->cmd_pool, 1,
                                 &_cmd_encoder);
    log_debug("Freed command buffer {}", _cmd_encoder);
  }
}

void CmdEncoder::begin(this CmdEncoder& self) noexcept {
  VkCommandBufferBeginInfo info = {
      .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO,
  };
  assert_eq(STATE->vk.BeginCommandBuffer(self._cmd_encoder, &info), VK_SUCCESS);
  self._began = true;
  log_trace1("Began command buffer {}", self._cmd_encoder);
}

void CmdEncoder::end(this CmdEncoder& self) noexcept {
  yacsl::debug::assert_(self._began,
                        "Called end() on a CmdEncoder that hadn't begun!");
  if (self._render_pass != VK_NULL_HANDLE) {
    self._render_pass = VK_NULL_HANDLE;
    STATE->vk.CmdEndRenderPass(self._cmd_encoder);
  }
  assert_eq(STATE->vk.EndCommandBuffer(self._cmd_encoder), VK_SUCCESS);
  self._began = false;
  log_trace1("Ended command buffer {}", self._cmd_encoder);
}

void CmdEncoder::copy_buffers(this CmdEncoder& self, GPUBuffer const& src,
                              GPUBuffer const&               dst,
                              Slice<VkBufferCopy const, u32> regions) noexcept {
  STATE->vk.CmdCopyBuffer(self._cmd_encoder, src.handle(), dst.handle(),
                          regions.len(), regions.data());
  log_trace1("Copied {} regions of buffer {} to buffer {}", regions.len(),
             src.handle(), dst.handle());
}

void CmdEncoder::begin_rendering(this CmdEncoder&    self,
                                 RenderTarget const& target,
                                 ClearColor          color) noexcept {
  if (!self._began) {
    self.begin();
  }
  self._render_pass = target.render_pass;

  VkClearValue clear_value = {
      .color = {.float32 = {color.r, color.g, color.b, color.a}},
  };

  VkRenderPassBeginInfo begin_info = {
      .sType       = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO,
      .renderPass  = target.render_pass,
      .framebuffer = target.framebuffer,
      .renderArea =
          {
              .offset = {.x = 0, .y = 0},
              .extent = {.width = target.size[0], .height = target.size[1]},
          },
      .clearValueCount = 1,
      .pClearValues    = &clear_value,
  };

  STATE->vk.CmdBeginRenderPass(self._cmd_encoder, &begin_info,
                               VK_SUBPASS_CONTENTS_INLINE);

  VkViewport viewport = {
      .x        = 0,
      .y        = 0,
      .width    = static_cast<float>(target.size[0]),
      .height   = static_cast<float>(target.size[1]),
      .minDepth = 0,
      .maxDepth = 1,
  };
  STATE->vk.CmdSetViewport(self._cmd_encoder, 0, 1, &viewport);

  VkRect2D scissor = {
      .offset = {.x = 0, .y = 0},
      .extent = {.width = target.size[0], .height = target.size[1]},
  };
  STATE->vk.CmdSetScissor(self._cmd_encoder, 0, 1, &scissor);
}

void CmdEncoder::bind_pipeline(this CmdEncoder& self,
                               RenderPipeline&  pipeline) noexcept {
  pipeline.update_render_pass(self._render_pass);
  STATE->vk.CmdBindPipeline(self._cmd_encoder, VK_PIPELINE_BIND_POINT_GRAPHICS,
                            pipeline.pipeline());
  log_trace1("Bound graphics pipeline {}", pipeline.pipeline());
}

void CmdEncoder::bind_index_buffer(
    this CmdEncoder& self, GPUBuffer const& buffer,
    yacsl::ranges::IntegerRange<yacsl::u64> range, VkIndexType type) noexcept {
  STATE->vk.CmdBindIndexBuffer(self._cmd_encoder, buffer.handle(),
                               range.begin(), type);
  log_trace1("Bound bytes [{}, {}) of index buffer {}", *range.begin(),
             *range.end(), buffer.handle());
}

void CmdEncoder::bind_vertex_buffer(
    this CmdEncoder& self, GPUBuffer const& buffer,
    yacsl::ranges::IntegerRange<yacsl::u64> range) noexcept {
  StackArray<VkBuffer, 1>     handles = {buffer.handle()};
  StackArray<VkDeviceSize, 1> offsets = {range.begin()};
  STATE->vk.CmdBindVertexBuffers(self._cmd_encoder, 0, handles.len(),
                                 handles.data(), offsets.data());
  log_trace1("Bound bytes [{}, {}) of vertex buffer {}", *range.begin(),
             *range.end(), buffer.handle());
}

void CmdEncoder::bind_group(this CmdEncoder& self, VkDescriptorSet group,
                            VkPipelineLayout pipeline_layout) noexcept {
  STATE->vk.CmdBindDescriptorSets(self._cmd_encoder,
                                  self._render_pass != VK_NULL_HANDLE
                                      ? VK_PIPELINE_BIND_POINT_GRAPHICS
                                      : VK_PIPELINE_BIND_POINT_COMPUTE,
                                  pipeline_layout, 0, 1, &group, 0, nullptr);
  log_trace1("Bound descriptor set {}", group);
}

void CmdEncoder::draw(this CmdEncoder& self, Draw draw) noexcept {
  STATE->vk.CmdDraw(self._cmd_encoder, draw.vertices.len(),
                    draw.instances.len(), draw.vertices.begin(),
                    draw.instances.begin());
  log_trace1("Drew with vertices [{}, {}), instances [{}, {})",
             *draw.vertices.begin(), *draw.vertices.end(),
             *draw.instances.begin(), *draw.instances.end());
}

void CmdEncoder::draw_indexed(this CmdEncoder& self,
                              IndexedDraw      draw) noexcept {
  STATE->vk.CmdDrawIndexed(self._cmd_encoder, draw.indices.len(),
                           draw.instances.len(), draw.indices.begin(),
                           draw.vbo_offset, draw.instances.begin());
  log_trace1(
      "Drew indexed with indices [{}, {}), instances [{}, {}), VBO offset {}",
      *draw.indices.begin(), *draw.indices.end(), *draw.instances.begin(),
      *draw.instances.end(), draw.vbo_offset);
}

void CmdEncoder::draw_indexed_indirect(
    this CmdEncoder& self, GPUBuffer const& indirect_buffer,
    yacsl::ranges::IntegerRange<yacsl::u32> draws, yacsl::u32 stride) noexcept {
  STATE->vk.CmdDrawIndexedIndirect(self._cmd_encoder, indirect_buffer.handle(),
                                   draws.begin(), draws.len(), stride);
  log_trace1("Drew indexed with indirect buffer {}, draws [{}, {}), stride {}",
             indirect_buffer.handle(), *draws.begin(), *draws.end(), stride);
}

void CmdEncoder::bind_pipeline(this CmdEncoder& self,
                               ComputePipeline& pipeline) noexcept {
  STATE->vk.CmdBindPipeline(self._cmd_encoder, VK_PIPELINE_BIND_POINT_COMPUTE,
                            pipeline.pipeline());
  log_trace1("Bound compute pipeline {}", pipeline.pipeline());
}

void CmdEncoder::dispatch(this CmdEncoder&              self,
                          yacsl::math::Vec3<yacsl::u32> dimensions) noexcept {
  STATE->vk.CmdDispatch(self._cmd_encoder, dimensions[0], dimensions[1],
                        dimensions[2]);
  log_trace1("Dispatched {}x{}x{} threads", dimensions[0], dimensions[1],
             dimensions[2]);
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
      .pCommandBuffers    = &self._cmd_encoder,
      .signalSemaphoreCount =
          submit_info.signal_semaphore == VK_NULL_HANDLE ? u32{0} : u32{1},
      .pSignalSemaphores = &submit_info.signal_semaphore,
  };
  assert_eq(
      STATE->vk.QueueSubmit(STATE->queue, 1, &info, submit_info.signal_fence),
      VK_SUCCESS);
  log_trace1("Submitted command buffer {}", self._cmd_encoder);
}

void CmdEncoder::wait_queue_idle() noexcept {
  log_debug("Waiting for queue {}...", STATE->queue);
  STATE->vk.QueueWaitIdle(STATE->queue);
}

} // namespace vulkan_renderer
