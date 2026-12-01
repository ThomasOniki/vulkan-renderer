#pragma once

#include "vulkan-renderer/compiler/export.hpp"
#include "vulkan-renderer/graphics_pipeline_desc.hpp"
#include "yacsl/containers/vector.hpp"
#include "yacsl/type_aliases.hpp"
#include <vulkan/vulkan_core.h>

namespace vulkan_renderer {

class GraphicsPipeline {
public:
  explicit GraphicsPipeline(GraphicsPipelineDesc const& desc,
                            VkRenderPass render_pass = VK_NULL_HANDLE) noexcept
      VULKAN_RENDERER_API;
  ~GraphicsPipeline() noexcept VULKAN_RENDERER_API;

  GraphicsPipeline(GraphicsPipeline&& other) noexcept
      : vertex_attributes_(yacsl::memory::move(other.vertex_attributes_)),
        vertex_stride_(other.vertex_stride_),
        shader_module_(other.shader_module_), layout_(other.layout_),
        pipeline_(other.pipeline_), render_pass_(other.render_pass_) {
    other.layout_   = VK_NULL_HANDLE;
    other.pipeline_ = VK_NULL_HANDLE;
  }

  GraphicsPipeline(GraphicsPipeline const&)            = delete;
  GraphicsPipeline& operator=(this GraphicsPipeline&,
                              GraphicsPipeline&&)      = delete;
  GraphicsPipeline& operator=(this GraphicsPipeline&,
                              GraphicsPipeline const&) = delete;

  // Called by RenderPassEncoder::bind_pipeline()
  void update_render_pass(this GraphicsPipeline& self,
                          VkRenderPass           render_pass) noexcept;

  [[nodiscard]] auto pipeline(this GraphicsPipeline const& self) noexcept {
    return self.pipeline_;
  }

private:
  yacsl::containers::Vector<VkVertexInputAttributeDescription>
             vertex_attributes_;
  yacsl::u32 vertex_stride_;

  VkShaderModule   shader_module_;
  VkPipelineLayout layout_;
  VkPipeline       pipeline_ = VK_NULL_HANDLE;
  VkRenderPass     render_pass_;

private:
  void init(this GraphicsPipeline& self) noexcept;
};

} // namespace vulkan_renderer
