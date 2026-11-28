#include "vulkan-renderer/render_pass.hpp"
#include "vulkan-renderer/render_target.hpp"
#include <vulkan/vulkan_core.h>

namespace vulkan_renderer {

RenderPass::RenderPass(CmdBuffer& cmd_buf, RenderTarget const& target) noexcept
    : cmd_buf_(&cmd_buf) {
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

  cmd_buf.context().vk().CmdBeginRenderPass(cmd_buf.handle(), &begin_info,
                                            VK_SUBPASS_CONTENTS_INLINE);
} // namespace vulkan_renderer

void RenderPass::end(this RenderPass& self) noexcept {
  self.cmd_buf_->context().vk().CmdEndRenderPass(self.cmd_buf_->handle());
}

} // namespace vulkan_renderer
