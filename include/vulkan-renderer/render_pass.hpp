#pragma once

#include "vulkan-renderer/cmd_buffer.hpp"
#include "vulkan-renderer/compiler/export.hpp"
#include "vulkan-renderer/render_target.hpp"
#include <vulkan/vulkan_core.h>

namespace vulkan_renderer {

class RenderPass {
public:
  explicit RenderPass(CmdBuffer&          cmd_buf,
                      RenderTarget const& target) noexcept VULKAN_RENDERER_API;
  void end(this RenderPass& self) noexcept VULKAN_RENDERER_API;

private:
  CmdBuffer* cmd_buf_;
};

} // namespace vulkan_renderer
