#pragma once

#include <vulkan/vulkan_core.h>

#include "vulkan-renderer/bind_group.hpp"
#include "vulkan-renderer/compiler/export.hpp"
#include "yacsl/math/vector.hpp"
#include "yacsl/ranges/slice.hpp"
#include "yacsl/type_aliases.hpp"

namespace vulkan_renderer {

class ComputePipeline;
class GPUBuffer;

class ComputeContext {
public:
  explicit ComputeContext() noexcept VULKAN_RENDERER_API;

  ~ComputeContext() noexcept VULKAN_RENDERER_API;

  struct WaitInfo {
    VkSemaphore          semaphore;
    VkPipelineStageFlags stage;
  };

  struct SubmitInfo {
    yacsl::ranges::Slice<const WaitInfo, yacsl::u32> wait_infoes;
    VkSemaphore signal_semaphore = VK_NULL_HANDLE;
    VkFence     signal_fence     = VK_NULL_HANDLE;
  };

  [[nodiscard]] BindGroup create_bind_group(
      this ComputeContext&          self,
      BindGroup::Description const& desc) noexcept VULKAN_RENDERER_API;

  void begin(this ComputeContext& self) noexcept VULKAN_RENDERER_API;
  void end(this ComputeContext& self) noexcept VULKAN_RENDERER_API;

  void copy_buffers(
      this ComputeContext& self, GPUBuffer const& src, GPUBuffer const& dst,
      yacsl::ranges::Slice<VkBufferCopy const, yacsl::u32> regions) noexcept;

  struct ClearColor {
    yacsl::f32 r;
    yacsl::f32 g;
    yacsl::f32 b;
    yacsl::f32 a;
  };

  void bind(this ComputeContext& self,
            ComputePipeline&     pipeline) noexcept VULKAN_RENDERER_API;

  void bind(this ComputeContext& self, BindGroup const& group,
            VkPipelineLayout pipeline_layout) noexcept VULKAN_RENDERER_API;

  void dispatch(this ComputeContext&          self,
                yacsl::math::Vec3<yacsl::u32> dimensions) noexcept
      VULKAN_RENDERER_API;

  void submit(this ComputeContext const& self,
              SubmitInfo submit_info) noexcept VULKAN_RENDERER_API;

  static void wait_queue_idle() noexcept VULKAN_RENDERER_API;

  ComputeContext(ComputeContext&& other) noexcept : _handle(other._handle) {
    other._handle = VK_NULL_HANDLE;
  }
  ComputeContext(ComputeContext const&)                             = delete;
  ComputeContext& operator=(this ComputeContext&, ComputeContext&&) = delete;
  ComputeContext& operator=(this ComputeContext&,
                            ComputeContext const&)                  = delete;

public:
  VkCommandBuffer _handle = VK_NULL_HANDLE;
};

} // namespace vulkan_renderer
