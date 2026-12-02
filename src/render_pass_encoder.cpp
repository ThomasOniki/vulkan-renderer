#include "vulkan-renderer/render_pass_encoder.hpp"
#include "vulkan-renderer/context.hpp"
#include "vulkan-renderer/gpu_buffer.hpp"
#include "vulkan-renderer/graphics_pipeline.hpp"
#include "vulkan-renderer/render_target.hpp"
#include "yacsl/containers/stack_array.hpp"
#include "yacsl/debug/log.hpp"
#include <vulkan/vulkan_core.h>

using yacsl::containers::StackArray, yacsl::debug::log_trace1;

namespace vulkan_renderer {

RenderPassEncoder::RenderPassEncoder(CmdBuffer&          cmd_buf,
                                     RenderTarget const& target) noexcept
    : cmd_buf_(&cmd_buf), render_pass_(target.render_pass) {
  VkClearValue clear_value = {
      .color = {.float32 = {1, 1, 1, 1}},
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

  CONTEXT->vk.CmdBeginRenderPass(cmd_buf.handle(), &begin_info,
                                 VK_SUBPASS_CONTENTS_INLINE);

  VkViewport viewport = {
      .x        = 0,
      .y        = 0,
      .width    = static_cast<float>(target.size[0]),
      .height   = static_cast<float>(target.size[1]),
      .minDepth = 0,
      .maxDepth = 1,
  };
  CONTEXT->vk.CmdSetViewport(cmd_buf.handle(), 0, 1, &viewport);

  VkRect2D scissor = {
      .offset = {.x = 0, .y = 0},
      .extent = {.width = target.size[0], .height = target.size[1]},
  };
  CONTEXT->vk.CmdSetScissor(cmd_buf.handle(), 0, 1, &scissor);
} // namespace vulkan_renderer

void RenderPassEncoder::end(this RenderPassEncoder& self) noexcept {
  CONTEXT->vk.CmdEndRenderPass(self.cmd_buf_->handle());
}

void RenderPassEncoder::bind_pipeline(this RenderPassEncoder& self,
                                      GraphicsPipeline& pipeline) noexcept {
  pipeline.update_render_pass(self.render_pass_);
  CONTEXT->vk.CmdBindPipeline(self.cmd_buf_->handle(),
                              VK_PIPELINE_BIND_POINT_GRAPHICS,
                              pipeline.pipeline());
}

void RenderPassEncoder::bind_index_buffer(
    this RenderPassEncoder& self, GPUBuffer const& buffer,
    yacsl::ranges::IntegerRange<yacsl::u64> range, VkIndexType type) noexcept {
  CONTEXT->vk.CmdBindIndexBuffer(self.cmd_buf_->handle(), buffer.handle(),
                                 range.begin(), type);
  log_trace1("Bound bytes [{}, {}) of index buffer {} (command buffer {})",
             *range.begin(), *range.end(), buffer.handle(),
             self.cmd_buf_->handle());
}

void RenderPassEncoder::bind_vertex_buffer(
    this RenderPassEncoder& self, GPUBuffer const& buffer,
    yacsl::ranges::IntegerRange<yacsl::u64> range) noexcept {
  StackArray<VkBuffer, 1>     handles = {buffer.handle()};
  StackArray<VkDeviceSize, 1> offsets = {range.begin()};
  CONTEXT->vk.CmdBindVertexBuffers(self.cmd_buf_->handle(), 0, handles.len(),
                                   handles.data(), offsets.data());
  log_trace1("Bound bytes [{}, {}) of vertex buffer {} (command buffer {})",
             *range.begin(), *range.end(), buffer.handle(),
             self.cmd_buf_->handle());
}

void RenderPassEncoder::draw_indexed_indirect(
    this RenderPassEncoder& self, GPUBuffer const& indirect_buffer,
    yacsl::ranges::IntegerRange<yacsl::u32> draws, yacsl::u32 stride) noexcept {
  CONTEXT->vk.CmdDrawIndexedIndirect(self.cmd_buf_->handle(),
                                     indirect_buffer.handle(), draws.begin(),
                                     draws.end() - draws.begin(), stride);
  log_trace1("CmdDrawIndexedIndirect(\n"
             "  command buffer: {},\n"
             "  buffer: {},\n"
             "  offset: {},\n"
             "  draw count: {},\n"
             "  stride: {}\n"
             "}",
             self.cmd_buf_->handle(), indirect_buffer.handle(), *draws.begin(),
             draws.end() - draws.begin(), stride);
}

} // namespace vulkan_renderer
