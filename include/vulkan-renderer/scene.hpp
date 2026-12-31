#pragma once

#include "vulkan-renderer/gpu_buffer.hpp"
#include "vulkan-renderer/material.hpp"
#include "yacsl/containers/vector.hpp"
#include "yacsl/ranges/integer_range.hpp"
#include "yacsl/type_aliases.hpp"
#include <vulkan/vulkan_core.h>

namespace vulkan_renderer {

class Scene {
public:
  struct Description {
    // size = (usize)type
    enum class IndexType : yacsl::u8 {
      U16 = 2,
      U32 = 4,
    };

    struct Object {
      Material  material;
      IndexType index_type = IndexType::U32;

      yacsl::ranges::Slice<yacsl::u8 const> vertices = {nullptr, 0ZU};
      yacsl::ranges::Slice<yacsl::u8 const> indices  = {nullptr, 0ZU};

      constexpr bool operator==(this Object const& self,
                                Object const&      other) noexcept = default;
    };

    yacsl::ranges::Slice<Object> objects;
  };

  friend class RenderContext;

  Scene() noexcept = default;
  ~Scene() noexcept VULKAN_RENDERER_API;

  Scene(Scene&&)            = default;
  Scene& operator=(Scene&&) = default;

  Scene(Scene const&)            = delete;
  Scene& operator=(Scene const&) = delete;

public:
  struct DrawCall {
    yacsl::containers::Vector32<VkVertexInputAttributeDescription>
                                                 vertex_attributes;
    yacsl::containers::Vector32<VkDescriptorSet> descriptor_sets;
    yacsl::containers::Vector32<yacsl::u32>      descriptor_set_instance_counts;
    yacsl::u32                                   vertex_stride = 0;

    VkPrimitiveTopology topology               = VK_PRIMITIVE_TOPOLOGY_MAX_ENUM;
    VkShaderModule      vertex_shader_module   = VK_NULL_HANDLE;
    VkShaderModule      fragment_shader_module = VK_NULL_HANDLE;
    VkPipelineLayout    layout                 = VK_NULL_HANDLE;
    VkPipeline          pipeline               = VK_NULL_HANDLE;
    VkRenderPass        render_pass            = VK_NULL_HANDLE;
    VkIndexType         index_type             = VK_INDEX_TYPE_MAX_ENUM;
    yacsl::ranges::IntegerRange<yacsl::u32> indirect_draw_range;
  };

  yacsl::containers::Vector<DrawCall, 16> _draw_calls;
  GPUBuffer                               _index_buffer;
  GPUBuffer                               _vertex_buffer;
  GPUBuffer                               _indirect_buffer;
};

} // namespace vulkan_renderer
