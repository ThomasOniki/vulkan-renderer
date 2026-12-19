#pragma once

#include "vulkan-renderer/compiler/export.hpp"
#include "vulkan-renderer/compute_pipeline.hpp"
#include "vulkan-renderer/gpu_buffer.hpp"
#include "vulkan-renderer/render_pipeline.hpp"
#include "vulkan-renderer/render_target.hpp"
#include "vulkan-renderer/texture.hpp"
#include "yacsl/math/vector.hpp"
#include "yacsl/ranges/integer_range.hpp"
#include "yacsl/ranges/slice.hpp"
#include "yacsl/type_aliases.hpp"
#include <vulkan/vulkan_core.h>

namespace vulkan_renderer {

class CmdEncoder {
public:
  explicit CmdEncoder() noexcept VULKAN_RENDERER_API;

  ~CmdEncoder() noexcept VULKAN_RENDERER_API;

  struct WaitInfo {
    VkSemaphore          semaphore;
    VkPipelineStageFlags stage;
  };

  struct SubmitInfo {
    yacsl::ranges::Slice<const WaitInfo, yacsl::u32> wait_infoes;
    VkSemaphore signal_semaphore = VK_NULL_HANDLE;
    VkFence     signal_fence     = VK_NULL_HANDLE;
  };

  void begin(this CmdEncoder& self) noexcept VULKAN_RENDERER_API;
  void end(this CmdEncoder& self) noexcept VULKAN_RENDERER_API;

  void copy_buffers(
      this CmdEncoder& self, GPUBuffer const& src, GPUBuffer const& dst,
      yacsl::ranges::Slice<VkBufferCopy const, yacsl::u32> regions) noexcept;

  struct ClearColor {
    yacsl::f32 r;
    yacsl::f32 g;
    yacsl::f32 b;
    yacsl::f32 a;
  };

  // Will call begin() if neccessary
  void begin_rendering(this CmdEncoder& self, RenderTarget const& target,
                       ClearColor color) noexcept VULKAN_RENDERER_API;

  void bind_pipeline(this CmdEncoder& self,
                     RenderPipeline&  pipeline) noexcept VULKAN_RENDERER_API;
  void bind_index_buffer(this CmdEncoder& self, GPUBuffer const& buffer,
                         yacsl::ranges::IntegerRange<yacsl::u64> range,
                         VkIndexType type) noexcept VULKAN_RENDERER_API;
  void
  bind_vertex_buffer(this CmdEncoder& self, GPUBuffer const& buffer,
                     yacsl::ranges::IntegerRange<yacsl::u64> range) noexcept
      VULKAN_RENDERER_API;

  void
  bind_group(this CmdEncoder& self, VkDescriptorSet group,
             VkPipelineLayout pipeline_layout) noexcept VULKAN_RENDERER_API;

  struct Draw {
    yacsl::ranges::IntegerRange<yacsl::u32> vertices;
    yacsl::ranges::IntegerRange<yacsl::u32> instances = {0, 1};
  };
  void draw(this CmdEncoder& self, Draw draw) noexcept VULKAN_RENDERER_API;

  struct IndexedDraw {
    yacsl::ranges::IntegerRange<yacsl::u32> indices;
    yacsl::ranges::IntegerRange<yacsl::u32> instances  = {0, 1};
    yacsl::i32                              vbo_offset = 0;
  };
  void draw_indexed(this CmdEncoder& self,
                    IndexedDraw      draw) noexcept VULKAN_RENDERER_API;

  void draw_indexed_indirect(
      this CmdEncoder& self, GPUBuffer const& indirect_buffer,
      yacsl::ranges::IntegerRange<yacsl::u32> draws,
      yacsl::u32 stride = sizeof(VkDrawIndexedIndirectCommand)) noexcept
      VULKAN_RENDERER_API;

  void bind_pipeline(this CmdEncoder& self,
                     ComputePipeline& pipeline) noexcept VULKAN_RENDERER_API;

  void dispatch(this CmdEncoder&              self,
                yacsl::math::Vec3<yacsl::u32> dimensions) noexcept
      VULKAN_RENDERER_API;

  void submit(this CmdEncoder const& self,
              SubmitInfo             submit_info) noexcept VULKAN_RENDERER_API;

  static void wait_queue_idle() noexcept VULKAN_RENDERER_API;

  [[nodiscard]] auto handle(this CmdEncoder const& self) noexcept {
    return self.cmd_encoder_;
  }

  CmdEncoder(CmdEncoder&& other) noexcept : cmd_encoder_(other.cmd_encoder_) {
    other.cmd_encoder_ = VK_NULL_HANDLE;
  }
  CmdEncoder(CmdEncoder const&)                              = delete;
  CmdEncoder& operator=(this CmdEncoder&, CmdEncoder&&)      = delete;
  CmdEncoder& operator=(this CmdEncoder&, CmdEncoder const&) = delete;

private:
  VkCommandBuffer cmd_encoder_ = VK_NULL_HANDLE;
  VkRenderPass    render_pass_ = VK_NULL_HANDLE;
  bool            began_       = false;
};

} // namespace vulkan_renderer
