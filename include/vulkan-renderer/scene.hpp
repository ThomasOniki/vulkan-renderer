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
      Material* material   = nullptr;
      IndexType index_type = IndexType::U32;

      yacsl::ranges::Slice<yacsl::u8 const> vertices = {nullptr, 0ZU};
      yacsl::ranges::Slice<yacsl::u8 const> indices  = {nullptr, 0ZU};

      constexpr bool operator==(this Object const& self,
                                Object const&      other) noexcept {
        return &*self.material == &*other.material &&
               self.index_type == other.index_type &&
               self.vertices == other.indices;
      }
    };

    yacsl::ranges::Slice<Object> objects;
  };

  friend class RenderContext;

  Scene() noexcept  = default;
  ~Scene() noexcept = default;

  Scene(Scene&&)            = default;
  Scene& operator=(Scene&&) = default;

  Scene(Scene const&)            = delete;
  Scene& operator=(Scene const&) = delete;

private:
  struct DrawCall {
    Material*                               material   = nullptr;
    VkIndexType                             index_type = VK_INDEX_TYPE_MAX_ENUM;
    yacsl::ranges::IntegerRange<yacsl::u32> indirect_draw_range;
  };

  yacsl::containers::Vector<DrawCall, 16> _draw_calls;
  GPUBuffer                               _index_buffer;
  GPUBuffer                               _vertex_buffer;
  GPUBuffer                               _indirect_buffer;
};

} // namespace vulkan_renderer
