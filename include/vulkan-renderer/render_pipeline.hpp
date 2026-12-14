#pragma once

#include "vulkan-renderer/compiler/export.hpp"
#include "vulkan-renderer/vertex_desc.hpp"
#include "yacsl/containers/vector.hpp"
#include "yacsl/ranges/slice.hpp"
#include "yacsl/type_aliases.hpp"
#include <vulkan/vulkan_core.h>

namespace vulkan_renderer {

class RenderPipeline {
public:
  struct Description {
    VertexDesc vertex_desc;

    // These must be SPIRV 1.0 binaries with entrypoints called main
    yacsl::ranges::Slice<yacsl::u8 const> vertex_shader_code   = {nullptr, 0ZU};
    yacsl::ranges::Slice<yacsl::u8 const> fragment_shader_code = {nullptr, 0ZU};

    yacsl::ranges::Slice<VkDescriptorSetLayout const, yacsl::u32>
        bind_group_layouts;

    VkPrimitiveTopology topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;

    constexpr bool operator==(this Description const&,
                              Description const&) noexcept = default;
  };

  explicit RenderPipeline(Description const& desc,
                          VkRenderPass render_pass = VK_NULL_HANDLE) noexcept
      VULKAN_RENDERER_API;
  ~RenderPipeline() noexcept { deinit(); }

  RenderPipeline() noexcept = default;

  RenderPipeline(RenderPipeline&& other) noexcept
      : vertex_attributes_(yacsl::memory::move(other.vertex_attributes_)),
        vertex_stride_(other.vertex_stride_), topology_(other.topology_),
        vertex_shader_module_(other.vertex_shader_module_),
        fragment_shader_module_(other.fragment_shader_module_),
        layout_(other.layout_), pipeline_(other.pipeline_),
        render_pass_(other.render_pass_) {
    other.layout_ = VK_NULL_HANDLE;
  }

  RenderPipeline& operator=(this RenderPipeline& self,
                            RenderPipeline&&     other) noexcept {
    self.deinit();
    self.vertex_attributes_    = yacsl::memory::move(other.vertex_attributes_);
    self.vertex_stride_        = other.vertex_stride_;
    self.topology_             = other.topology_;
    self.vertex_shader_module_ = other.vertex_shader_module_;
    self.fragment_shader_module_ = other.fragment_shader_module_;
    self.layout_                 = other.layout_;
    self.pipeline_               = other.pipeline_;
    self.render_pass_            = other.render_pass_;
    other.layout_                = VK_NULL_HANDLE;
    return self;
  }

  RenderPipeline(RenderPipeline const&)            = delete;
  RenderPipeline& operator=(this RenderPipeline&,
                            RenderPipeline const&) = delete;

  // Called by RenderCmdEncoder::bind_pipeline()
  void update_render_pass(this RenderPipeline& self,
                          VkRenderPass         render_pass) noexcept;

  [[nodiscard]] auto pipeline(this RenderPipeline const& self) noexcept {
    return self.pipeline_;
  }
  [[nodiscard]] auto layout(this RenderPipeline const& self) noexcept {
    return self.layout_;
  }

private:
  yacsl::containers::Vector32<VkVertexInputAttributeDescription>
                                                     vertex_attributes_;
  yacsl::containers::Vector32<VkDescriptorSetLayout> bind_group_layouts_;
  yacsl::u32                                         vertex_stride_ = 0;

  VkPrimitiveTopology topology_               = VK_PRIMITIVE_TOPOLOGY_MAX_ENUM;
  VkShaderModule      vertex_shader_module_   = VK_NULL_HANDLE;
  VkShaderModule      fragment_shader_module_ = VK_NULL_HANDLE;
  VkPipelineLayout    layout_                 = VK_NULL_HANDLE;
  VkPipeline          pipeline_               = VK_NULL_HANDLE;
  VkRenderPass        render_pass_            = VK_NULL_HANDLE;

private:
  void init(this RenderPipeline& self) noexcept;
  void deinit(this RenderPipeline& self) noexcept VULKAN_RENDERER_API;
};

} // namespace vulkan_renderer
