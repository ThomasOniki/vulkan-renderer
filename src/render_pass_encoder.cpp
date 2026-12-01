#include "vulkan-renderer/render_pass_encoder.hpp"
#include "vulkan-renderer/context.hpp"
#include "vulkan-renderer/gpu_buffer.hpp"
#include "vulkan-renderer/graphics_pipeline.hpp"
#include "vulkan-renderer/render_target.hpp"
#include "yacsl/containers/stack_array.hpp"
#include <vulkan/vulkan_core.h>

using yacsl::containers::StackArray;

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
}

void RenderPassEncoder::bind_vertex_buffer(
    this RenderPassEncoder& self, GPUBuffer const& buffer,
    yacsl::ranges::IntegerRange<yacsl::u64> range) noexcept {
  StackArray<VkBuffer, 1>     handles = {buffer.handle()};
  StackArray<VkDeviceSize, 1> offsets = {range.begin()};
  CONTEXT->vk.CmdBindVertexBuffers(self.cmd_buf_->handle(), 0, handles.len(),
                                   handles.data(), offsets.data());
} // namespace vulkan_renderer

} // namespace vulkan_renderer
