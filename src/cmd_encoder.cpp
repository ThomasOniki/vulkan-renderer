#include "vulkan-renderer/cmd_encoder.hpp"
#include "vulkan-renderer/compiler/export.hpp"
#include "vulkan-renderer/compute_pipeline.hpp"
#include "vulkan-renderer/context.hpp"
#include "vulkan-renderer/render_target.hpp"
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
      .commandPool        = CONTEXT->cmd_pool,
      .level              = VK_COMMAND_BUFFER_LEVEL_PRIMARY,
      .commandBufferCount = 1,
  };
  assert_eq(
      CONTEXT->vk.AllocateCommandBuffers(CONTEXT->device, &info, &cmd_encoder_),
      VK_SUCCESS);
  log_debug("Allocated command buffer {}", cmd_encoder_);
}

CmdEncoder::~CmdEncoder() noexcept {
  if (cmd_encoder_ != VK_NULL_HANDLE) {
    wait_queue_idle();
    CONTEXT->vk.FreeCommandBuffers(CONTEXT->device, CONTEXT->cmd_pool, 1,
                                   &cmd_encoder_);
    log_debug("Freed command buffer {}", cmd_encoder_);
  }
}

void CmdEncoder::begin(this CmdEncoder& self) noexcept {
  VkCommandBufferBeginInfo info = {
      .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO,
  };
  assert_eq(CONTEXT->vk.BeginCommandBuffer(self.cmd_encoder_, &info),
            VK_SUCCESS);
  self.began_ = true;
  log_trace1("Began command buffer {}", self.cmd_encoder_);
}

void CmdEncoder::end(this CmdEncoder& self) noexcept {
  yacsl::debug::assert_(self.began_,
                        "Called end() on a CmdEncoder that hadn't begun!");
  if (self.render_pass_ != VK_NULL_HANDLE) {
    self.render_pass_ = VK_NULL_HANDLE;
    CONTEXT->vk.CmdEndRenderPass(self.cmd_encoder_);
  }
  assert_eq(CONTEXT->vk.EndCommandBuffer(self.cmd_encoder_), VK_SUCCESS);
  self.began_ = false;
  log_trace1("Ended command buffer {}", self.cmd_encoder_);
}

void CmdEncoder::copy_buffers(this CmdEncoder& self, GPUBuffer const& src,
                              GPUBuffer const&               dst,
                              Slice<VkBufferCopy const, u32> regions) noexcept {
  CONTEXT->vk.CmdCopyBuffer(self.cmd_encoder_, src.handle(), dst.handle(),
                            regions.len(), regions.data());
  log_trace1("Copied {} regions of buffer {} to buffer {}", regions.len(),
             src.handle(), dst.handle());
}

void CmdEncoder::begin_rendering(this CmdEncoder&    self,
                                 RenderTarget const& target,
                                 ClearColor          color) noexcept {
  if (!self.began_) {
    self.begin();
  }
  self.render_pass_ = target.render_pass;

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

  CONTEXT->vk.CmdBeginRenderPass(self.cmd_encoder_, &begin_info,
                                 VK_SUBPASS_CONTENTS_INLINE);

  VkViewport viewport = {
      .x        = 0,
      .y        = 0,
      .width    = static_cast<float>(target.size[0]),
      .height   = static_cast<float>(target.size[1]),
      .minDepth = 0,
      .maxDepth = 1,
  };
  CONTEXT->vk.CmdSetViewport(self.cmd_encoder_, 0, 1, &viewport);

  VkRect2D scissor = {
      .offset = {.x = 0, .y = 0},
      .extent = {.width = target.size[0], .height = target.size[1]},
  };
  CONTEXT->vk.CmdSetScissor(self.cmd_encoder_, 0, 1, &scissor);
}

void CmdEncoder::bind_pipeline(this CmdEncoder& self,
                               RenderPipeline&  pipeline) noexcept {
  pipeline.update_render_pass(self.render_pass_);
  CONTEXT->vk.CmdBindPipeline(
      self.cmd_encoder_, VK_PIPELINE_BIND_POINT_GRAPHICS, pipeline.pipeline());
  log_trace1("Bound graphics pipeline {}", pipeline.pipeline());
}

void CmdEncoder::bind_index_buffer(
    this CmdEncoder& self, GPUBuffer const& buffer,
    yacsl::ranges::IntegerRange<yacsl::u64> range, VkIndexType type) noexcept {
  CONTEXT->vk.CmdBindIndexBuffer(self.cmd_encoder_, buffer.handle(),
                                 range.begin(), type);
  log_trace1("Bound bytes [{}, {}) of index buffer {}", *range.begin(),
             *range.end(), buffer.handle());
}

void CmdEncoder::bind_vertex_buffer(
    this CmdEncoder& self, GPUBuffer const& buffer,
    yacsl::ranges::IntegerRange<yacsl::u64> range) noexcept {
  StackArray<VkBuffer, 1>     handles = {buffer.handle()};
  StackArray<VkDeviceSize, 1> offsets = {range.begin()};
  CONTEXT->vk.CmdBindVertexBuffers(self.cmd_encoder_, 0, handles.len(),
                                   handles.data(), offsets.data());
  log_trace1("Bound bytes [{}, {}) of vertex buffer {}", *range.begin(),
             *range.end(), buffer.handle());
}

void CmdEncoder::bind_group(this CmdEncoder& self, VkDescriptorSet group,
                            VkPipelineLayout pipeline_layout) noexcept {
  CONTEXT->vk.CmdBindDescriptorSets(self.cmd_encoder_,
                                    self.render_pass_ != VK_NULL_HANDLE
                                        ? VK_PIPELINE_BIND_POINT_GRAPHICS
                                        : VK_PIPELINE_BIND_POINT_COMPUTE,
                                    pipeline_layout, 0, 1, &group, 0, nullptr);
  log_trace1("Bound descriptor set {}", group);
}

void CmdEncoder::draw(this CmdEncoder& self, Draw draw) noexcept {
  CONTEXT->vk.CmdDraw(self.cmd_encoder_,
                      draw.vertices.end() - draw.vertices.begin(),
                      draw.instances.end() - draw.instances.begin(),
                      draw.vertices.begin(), draw.instances.begin());
  log_trace1("Drew with vertices [{}, {}), instances [{}, {})",
             *draw.vertices.begin(), *draw.vertices.end(),
             *draw.instances.begin(), *draw.instances.end());
}

void CmdEncoder::draw_indexed(this CmdEncoder& self,
                              IndexedDraw      draw) noexcept {
  CONTEXT->vk.CmdDrawIndexed(
      self.cmd_encoder_, draw.indices.end() - draw.indices.begin(),
      draw.instances.end() - draw.instances.begin(), draw.indices.begin(),
      draw.vbo_offset, draw.instances.begin());
  log_trace1(
      "Drew indexed with indices [{}, {}), instances [{}, {}), VBO offset {}",
      *draw.indices.begin(), *draw.indices.end(), *draw.instances.begin(),
      *draw.instances.end(), draw.vbo_offset);
}

void CmdEncoder::draw_indexed_indirect(
    this CmdEncoder& self, GPUBuffer const& indirect_buffer,
    yacsl::ranges::IntegerRange<yacsl::u32> draws, yacsl::u32 stride) noexcept {
  CONTEXT->vk.CmdDrawIndexedIndirect(self.cmd_encoder_,
                                     indirect_buffer.handle(), draws.begin(),
                                     draws.end() - draws.begin(), stride);
  log_trace1("Drew indexed with indirect buffer {}, draws [{}, {}), stride {}",
             indirect_buffer.handle(), *draws.begin(), *draws.end(), stride);
}

void CmdEncoder::bind_pipeline(this CmdEncoder& self,
                               ComputePipeline& pipeline) noexcept {
  CONTEXT->vk.CmdBindPipeline(self.cmd_encoder_, VK_PIPELINE_BIND_POINT_COMPUTE,
                              pipeline.pipeline());
  log_trace1("Bound compute pipeline {}", pipeline.pipeline());
}

void CmdEncoder::dispatch(this CmdEncoder&              self,
                          yacsl::math::Vec3<yacsl::u32> dimensions) noexcept {
  CONTEXT->vk.CmdDispatch(self.cmd_encoder_, dimensions[0], dimensions[1],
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
      .pCommandBuffers    = &self.cmd_encoder_,
      .signalSemaphoreCount =
          submit_info.signal_semaphore == VK_NULL_HANDLE ? u32{0} : u32{1},
      .pSignalSemaphores = &submit_info.signal_semaphore,
  };
  assert_eq(CONTEXT->vk.QueueSubmit(CONTEXT->queue, 1, &info,
                                    submit_info.signal_fence),
            VK_SUCCESS);
  log_trace1("Submitted command buffer {}", self.cmd_encoder_);
}

void CmdEncoder::wait_queue_idle() noexcept {
  log_debug("Waiting for queue {}...", CONTEXT->queue);
  CONTEXT->vk.QueueWaitIdle(CONTEXT->queue);
}

} // namespace vulkan_renderer
