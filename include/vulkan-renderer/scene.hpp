#pragma once

#include "vulkan-renderer/gpu_buffer.hpp"
#include "vulkan-renderer/render_pipeline.hpp"
#include "yacsl/containers/vector.hpp"
#include "yacsl/ranges/integer_range.hpp"
#include "yacsl/type_aliases.hpp"
#include <vulkan/vulkan_core.h>

namespace vulkan_renderer {

class Renderer;

class Scene {
public:
  struct Description {
    // size = (usize)type
    enum class IndexType : yacsl::u8 {
      U16 = 2,
      U32 = 4,
    };

    struct Object {
      RenderPipeline::Description pipeline_desc;
      IndexType                   index_type = IndexType::U32;

      yacsl::ranges::Slice<yacsl::u8 const> vertices = {nullptr, 0ZU};
      yacsl::ranges::Slice<yacsl::u8 const> indices  = {nullptr, 0ZU};

      constexpr bool operator==(this Object const&,
                                Object const&) noexcept = default;
    };

    yacsl::ranges::Slice<Object> objects;
  };

  friend class Renderer;

  Scene() noexcept  = default;
  ~Scene() noexcept = default;

  Scene(Scene&&)            = default;
  Scene& operator=(Scene&&) = default;

  Scene(Scene const&)            = delete;
  Scene& operator=(Scene const&) = delete;

private:
  struct DrawCall {
    RenderPipeline                          pipeline;
    VkIndexType                             index_type;
    yacsl::ranges::IntegerRange<yacsl::u32> indirect_draw_range;
  };

  yacsl::containers::Vector<DrawCall, 16> draw_calls_;
  GPUBuffer                               index_buffer_;
  GPUBuffer                               vertex_buffer_;
  GPUBuffer                               indirect_buffer_;
};

} // namespace vulkan_renderer
