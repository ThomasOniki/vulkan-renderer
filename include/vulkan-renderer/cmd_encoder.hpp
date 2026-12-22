#pragma once

#include <vulkan/vulkan_core.h>

#include "vulkan-renderer/compiler/export.hpp"
#include "yacsl/math/vector.hpp"
#include "yacsl/ranges/slice.hpp"
#include "yacsl/type_aliases.hpp"

namespace vulkan_renderer {

class ComputePipeline;
class GPUBuffer;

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

  void bind(this CmdEncoder& self,
            ComputePipeline& pipeline) noexcept VULKAN_RENDERER_API;

  void bind(this CmdEncoder& self, VkDescriptorSet group,
            VkPipelineLayout pipeline_layout) noexcept VULKAN_RENDERER_API;

  void dispatch(this CmdEncoder&              self,
                yacsl::math::Vec3<yacsl::u32> dimensions) noexcept
      VULKAN_RENDERER_API;

  void submit(this CmdEncoder const& self,
              SubmitInfo             submit_info) noexcept VULKAN_RENDERER_API;

  static void wait_queue_idle() noexcept VULKAN_RENDERER_API;

  CmdEncoder(CmdEncoder&& other) noexcept : _handle(other._handle) {
    other._handle = VK_NULL_HANDLE;
  }
  CmdEncoder(CmdEncoder const&)                              = delete;
  CmdEncoder& operator=(this CmdEncoder&, CmdEncoder&&)      = delete;
  CmdEncoder& operator=(this CmdEncoder&, CmdEncoder const&) = delete;

public:
  VkCommandBuffer _handle      = VK_NULL_HANDLE;
  VkRenderPass    _render_pass = VK_NULL_HANDLE;
  bool            _began       = false;
};

} // namespace vulkan_renderer
