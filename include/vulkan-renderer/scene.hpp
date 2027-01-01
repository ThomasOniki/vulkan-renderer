#pragma once

#include "vulkan-renderer/gpu_buffer.hpp"
#include "vulkan-renderer/material.hpp"
#include "yacsl/containers/vector.hpp"
#include "yacsl/ranges/integer_range.hpp"
#include "yacsl/type_aliases.hpp"
#include <vulkan/vulkan_core.h>

namespace vulkan_renderer {

class RenderContext;

// size = (usize)type
enum class IndexType : yacsl::u8 {
  U16 = 2,
  U32 = 4,
};

class Scene {
public:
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

class SceneBuilder {
public:
  struct MemoryRegion {
    yacsl::u8 const* data   = nullptr;
    yacsl::usize     stride = 0;

    constexpr bool operator==(this MemoryRegion const& self,
                              MemoryRegion const& other) noexcept = default;
  };
  struct VertexBuffer {
    yacsl::containers::Vector32<MemoryRegion> attributes;
    yacsl::usize                              vertex_count = 0;

    constexpr bool operator==(this VertexBuffer const& self,
                              VertexBuffer const& other) noexcept = default;
  };

  struct IndexBuffer {
    IndexType    type = IndexType::U32;
    MemoryRegion data;
    yacsl::usize index_count = 0;

    constexpr bool operator==(this IndexBuffer const& self,
                              IndexBuffer const&      other) noexcept = default;
  };

  struct Object {
    Material material;

    VertexBuffer vbo;
    IndexBuffer  ibo;

    constexpr bool operator==(this Object const& self,
                              Object const&      other) noexcept = default;
  };

  static IndexBuffer
  packed_ibo(yacsl::ranges::Slice<yacsl::u16 const> packed) noexcept {
    return {
        .type = IndexType::U16,
        .data =
            {
                .data   = packed.bytes().data(),
                .stride = sizeof(yacsl::u16),
            },
        .index_count = packed.len(),
    };
  }
  static IndexBuffer
  packed_ibo(yacsl::ranges::Slice<yacsl::u32 const> packed) noexcept {
    return {
        .type = IndexType::U32,
        .data =
            {
                .data   = packed.bytes().data(),
                .stride = sizeof(yacsl::u32),
            },
        .index_count = packed.len(),
    };
  }

  template <yacsl::meta::MutableType Self>
  Self&& add_object(this Self&& self, Object&& obj) noexcept {
    self._objects.push(yacsl::memory::move(obj));
    return yacsl::memory::forward<Self>(self);
  }
  template <yacsl::meta::MutableType Self>
  Self&& add_object(this Self&& self, Object const& obj) noexcept {
    self._objects.push(obj);
    return yacsl::memory::forward<Self>(self);
  }

  Scene build(this SceneBuilder const& self,
              RenderContext const&     ctx) noexcept VULKAN_RENDERER_API;

private:
  yacsl::containers::Vector<Object> _objects;
};

} // namespace vulkan_renderer
