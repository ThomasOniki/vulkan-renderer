#pragma once

#include <vulkan/vulkan_core.h>

#include "vulkan-renderer/bind_group.hpp"
#include "vulkan-renderer/compiler/export.hpp"
#include "vulkan-renderer/vertex_desc.hpp"
#include "yacsl/containers/ref_wrapper.hpp"
#include "yacsl/containers/vector.hpp"
#include "yacsl/memory/arena.hpp"
#include "yacsl/memory/lifetimes.hpp"
#include "yacsl/ranges/slice.hpp"
#include "yacsl/type_aliases.hpp"

namespace vulkan_renderer {

class Material {
public:
  struct Description {
    VertexDesc vertex_desc;

    // These must be SPIRV 1.0 binaries with entrypoints called main
    yacsl::ranges::Slice<yacsl::u8 const> vertex_shader_code   = {nullptr, 0ZU};
    yacsl::ranges::Slice<yacsl::u8 const> fragment_shader_code = {nullptr, 0ZU};

    yacsl::ranges::Slice<BindGroup* const, yacsl::u32> bind_groups;

    VkPrimitiveTopology topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;

    constexpr bool operator==(this Description const&,
                              Description const&) noexcept = default;
  };

  explicit Material(Description const& desc,
                    VkRenderPass       render_pass = VK_NULL_HANDLE) noexcept
      VULKAN_RENDERER_API;
  ~Material() noexcept { deinit(); }

  Material() noexcept = default;

  Material(Material&& other) noexcept
      : _vertex_attributes(yacsl::memory::move(other._vertex_attributes)),
        _vertex_stride(other._vertex_stride), _topology(other._topology),
        _vertex_shader_module(other._vertex_shader_module),
        _fragment_shader_module(other._fragment_shader_module),
        _layout(other._layout), _pipeline(other._pipeline),
        _render_pass(other._render_pass) {
    other._layout = VK_NULL_HANDLE;
  }

  Material& operator=(this Material& self, Material&& other) noexcept {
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

  Material(Material const&)                            = delete;
  Material& operator=(this Material&, Material const&) = delete;

  // Called by RenderCmdEncoder::bind_pipeline()
  void update_render_pass(this Material& self,
                          VkRenderPass   render_pass) noexcept;

  [[nodiscard]] auto layout(this Material const& self) noexcept {
    return self._layout;
  }

public:
  yacsl::containers::Vector32<VkVertexInputAttributeDescription>
                                               _vertex_attributes;
  yacsl::containers::Vector32<VkDescriptorSet> _descriptor_sets;
  yacsl::containers::Vector32<yacsl::u32>      _descriptor_set_instance_counts;
  yacsl::u32                                   _vertex_stride = 0;

  VkPrimitiveTopology _topology               = VK_PRIMITIVE_TOPOLOGY_MAX_ENUM;
  VkShaderModule      _vertex_shader_module   = VK_NULL_HANDLE;
  VkShaderModule      _fragment_shader_module = VK_NULL_HANDLE;
  VkPipelineLayout    _layout                 = VK_NULL_HANDLE;
  VkPipeline          _pipeline               = VK_NULL_HANDLE;
  VkRenderPass        _render_pass            = VK_NULL_HANDLE;

private:
  void init(this Material& self) noexcept;
  void deinit(this Material& self) noexcept VULKAN_RENDERER_API;
};

} // namespace vulkan_renderer
