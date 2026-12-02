#pragma once

#include "vulkan-renderer/compiler/export.hpp"
#include "vulkan-renderer/gpu_buffer.hpp"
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
    yacsl::ranges::Slice<const WaitInfo, yacsl::u32> wait_infoes = {};
    VkSemaphore signal_semaphore = VK_NULL_HANDLE;
    VkFence     signal_fence     = VK_NULL_HANDLE;
  };

  void begin(this CmdEncoder& self) noexcept VULKAN_RENDERER_API;
  void end(this CmdEncoder& self) noexcept VULKAN_RENDERER_API;

  void copy_buffers(
      this CmdEncoder& self, GPUBuffer const& src, GPUBuffer const& dst,
      yacsl::ranges::Slice<VkBufferCopy const, yacsl::u32> regions) noexcept;

  void submit(this CmdEncoder const& self,
              SubmitInfo             submit_info) noexcept VULKAN_RENDERER_API;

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
};

} // namespace vulkan_renderer
