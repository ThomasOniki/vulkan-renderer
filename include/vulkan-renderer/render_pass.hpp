#pragma once

#include "vulkan-renderer/cmd_buffer.hpp"
#include "vulkan-renderer/compiler/export.hpp"
#include "vulkan-renderer/gpu_buffer.hpp"
#include "vulkan-renderer/object_desc.hpp"
#include "vulkan-renderer/render_target.hpp"
#include "yacsl/ranges/integer_range.hpp"
#include "yacsl/type_aliases.hpp"
#include <vulkan/vulkan_core.h>

namespace vulkan_renderer {

class RenderPass {
public:
  explicit RenderPass(CmdBuffer&          cmd_buf,
                      RenderTarget const& target) noexcept VULKAN_RENDERER_API;
  void end(this RenderPass& self) noexcept VULKAN_RENDERER_API;

  void bind_pipeline(this RenderPass& self,
                     VkPipeline       pipeline) noexcept VULKAN_RENDERER_API;

  void bind_index_buffer(this RenderPass& self, GPUBuffer const& buffer,
                         yacsl::ranges::IntegerRange<yacsl::u64> range,
                         VkIndexType type) noexcept VULKAN_RENDERER_API;
  void
  bind_vertex_buffer(this RenderPass& self, GPUBuffer const& buffer,
                     yacsl::ranges::IntegerRange<yacsl::u64> range) noexcept
      VULKAN_RENDERER_API;

private:
  CmdBuffer* cmd_buf_;
};

} // namespace vulkan_renderer
