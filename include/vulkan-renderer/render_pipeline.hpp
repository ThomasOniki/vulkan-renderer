#pragma once

#include "vulkan-renderer/compiler/export.hpp"
#include "vulkan-renderer/vertex_desc.hpp"
#include "yacsl/containers/vector.hpp"
#include "yacsl/type_aliases.hpp"
#include <vulkan/vulkan_core.h>

namespace vulkan_renderer {

class RenderPipeline {
public:
  struct Description {
    VertexDesc vertex_desc;

    // This must be a SPIRV 1.0 binary with entrypoints vsmain and fsmain.
    yacsl::ranges::Slice<yacsl::u8 const> shader_code = {nullptr, 0ZU};

    constexpr bool operator==(this Description const&,
                              Description const&) noexcept = default;
  };

  explicit RenderPipeline(Description const& desc,
                          VkRenderPass render_pass = VK_NULL_HANDLE) noexcept
      VULKAN_RENDERER_API;
  ~RenderPipeline() noexcept VULKAN_RENDERER_API;

  RenderPipeline(RenderPipeline&& other) noexcept
      : vertex_attributes_(yacsl::memory::move(other.vertex_attributes_)),
        vertex_stride_(other.vertex_stride_),
        shader_module_(other.shader_module_), layout_(other.layout_),
        pipeline_(other.pipeline_), render_pass_(other.render_pass_) {
    other.layout_   = VK_NULL_HANDLE;
    other.pipeline_ = VK_NULL_HANDLE;
  }

  RenderPipeline(RenderPipeline const&)                             = delete;
  RenderPipeline& operator=(this RenderPipeline&, RenderPipeline&&) = delete;
  RenderPipeline& operator=(this RenderPipeline&,
                            RenderPipeline const&)                  = delete;

  // Called by RenderCmdEncoder::bind_pipeline()
  void update_render_pass(this RenderPipeline& self,
                          VkRenderPass         render_pass) noexcept;

  [[nodiscard]] auto pipeline(this RenderPipeline const& self) noexcept {
    return self.pipeline_;
  }

private:
  yacsl::containers::Vector32<VkVertexInputAttributeDescription>
             vertex_attributes_;
  yacsl::u32 vertex_stride_;

  VkShaderModule   shader_module_;
  VkPipelineLayout layout_;
  VkPipeline       pipeline_ = VK_NULL_HANDLE;
  VkRenderPass     render_pass_;

private:
  void init(this RenderPipeline& self) noexcept;
};

} // namespace vulkan_renderer
