#pragma once

#include "vulkan-renderer/gpu_buffer.hpp"
#include "vulkan-renderer/graphics_pipeline.hpp"
#include "yacsl/containers/vector.hpp"
#include "yacsl/type_aliases.hpp"
#include <vulkan/vulkan_core.h>

namespace vulkan_renderer {

class Renderer;

class GPUScene {
public:
  friend class Renderer;

  GPUScene() noexcept  = default;
  ~GPUScene() noexcept = default;

  GPUScene(GPUScene&&)            = default;
  GPUScene& operator=(GPUScene&&) = default;

  GPUScene(GPUScene const&)            = delete;
  GPUScene& operator=(GPUScene const&) = delete;

private:
  struct DrawCall {
    GraphicsPipeline pipeline;
    VkIndexType      index_type;
    yacsl::u64       indirect_buffer_offset;
    yacsl::u32       indirect_draw_count;
  };

  yacsl::containers::Vector<DrawCall, 16> draw_calls_;
  GPUBuffer                               index_buffer_;
  GPUBuffer                               vertex_buffer_;
  GPUBuffer                               indirect_buffer_;
};

} // namespace vulkan_renderer
