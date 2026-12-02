#pragma once

#include "vulkan-renderer/cmd_encoder.hpp"
#include "vulkan-renderer/compiler/export.hpp"
#include "vulkan-renderer/gpu_buffer.hpp"
#include "vulkan-renderer/graphics_pipeline.hpp"
#include "vulkan-renderer/render_target.hpp"
#include "yacsl/ranges/integer_range.hpp"
#include "yacsl/type_aliases.hpp"
#include <vulkan/vulkan_core.h>

namespace vulkan_renderer {

class RenderCmdEncoder {
public:
  explicit RenderCmdEncoder(CmdEncoder&         cmd_encoder,
                            RenderTarget const& target) noexcept
      VULKAN_RENDERER_API;
  void end(this RenderCmdEncoder& self) noexcept VULKAN_RENDERER_API;

  void bind_pipeline(this RenderCmdEncoder& self,
                     GraphicsPipeline& pipeline) noexcept VULKAN_RENDERER_API;

  void bind_index_buffer(this RenderCmdEncoder& self, GPUBuffer const& buffer,
                         yacsl::ranges::IntegerRange<yacsl::u64> range,
                         VkIndexType type) noexcept VULKAN_RENDERER_API;
  void
  bind_vertex_buffer(this RenderCmdEncoder& self, GPUBuffer const& buffer,
                     yacsl::ranges::IntegerRange<yacsl::u64> range) noexcept
      VULKAN_RENDERER_API;

  void draw_indexed_indirect(
      this RenderCmdEncoder& self, GPUBuffer const& indirect_buffer,
      yacsl::ranges::IntegerRange<yacsl::u32> draws,
      yacsl::u32 stride = sizeof(VkDrawIndexedIndirectCommand)) noexcept
      VULKAN_RENDERER_API;

private:
  CmdEncoder*  cmd_encoder_;
  VkRenderPass render_pass_;
};

} // namespace vulkan_renderer
