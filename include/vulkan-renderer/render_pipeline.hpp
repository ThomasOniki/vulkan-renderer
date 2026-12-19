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
      : _vertex_attributes(yacsl::memory::move(other._vertex_attributes)),
        _vertex_stride(other._vertex_stride), _topology(other._topology),
        _vertex_shader_module(other._vertex_shader_module),
        _fragment_shader_module(other._fragment_shader_module),
        _layout(other._layout), _pipeline(other._pipeline),
        _render_pass(other._render_pass) {
    other._layout = VK_NULL_HANDLE;
  }

  RenderPipeline& operator=(this RenderPipeline& self,
                            RenderPipeline&&     other) noexcept {
    self.deinit();
    self._vertex_attributes    = yacsl::memory::move(other._vertex_attributes);
    self._vertex_stride        = other._vertex_stride;
    self._topology             = other._topology;
    self._vertex_shader_module = other._vertex_shader_module;
    self._fragment_shader_module = other._fragment_shader_module;
    self._layout                 = other._layout;
    self._pipeline               = other._pipeline;
    self._render_pass            = other._render_pass;
    other._layout                = VK_NULL_HANDLE;
    return self;
  }

  RenderPipeline(RenderPipeline const&)            = delete;
  RenderPipeline& operator=(this RenderPipeline&,
                            RenderPipeline const&) = delete;

  // Called by RenderCmdEncoder::bind_pipeline()
  void update_render_pass(this RenderPipeline& self,
                          VkRenderPass         render_pass) noexcept;

  [[nodiscard]] auto pipeline(this RenderPipeline const& self) noexcept {
    return self._pipeline;
  }
  [[nodiscard]] auto layout(this RenderPipeline const& self) noexcept {
    return self._layout;
  }

private:
  yacsl::containers::Vector32<VkVertexInputAttributeDescription>
                                                     _vertex_attributes;
  yacsl::containers::Vector32<VkDescriptorSetLayout> _bind_group_layouts;
  yacsl::u32                                         _vertex_stride = 0;

  VkPrimitiveTopology _topology               = VK_PRIMITIVE_TOPOLOGY_MAX_ENUM;
  VkShaderModule      _vertex_shader_module   = VK_NULL_HANDLE;
  VkShaderModule      _fragment_shader_module = VK_NULL_HANDLE;
  VkPipelineLayout    _layout                 = VK_NULL_HANDLE;
  VkPipeline          _pipeline               = VK_NULL_HANDLE;
  VkRenderPass        _render_pass            = VK_NULL_HANDLE;

private:
  void init(this RenderPipeline& self) noexcept;
  void deinit(this RenderPipeline& self) noexcept VULKAN_RENDERER_API;
};

} // namespace vulkan_renderer
