#pragma once

#include "vulkan-renderer/compiler/export.hpp"
#include "vulkan-renderer/context.hpp"
#include "vulkan-renderer/gpu_buffer.hpp"
#include "yacsl/ranges/slice.hpp"
#include "yacsl/type_aliases.hpp"
#include <vulkan/vulkan_core.h>

namespace vulkan_renderer {

class CmdBuffer {
public:
  explicit CmdBuffer(Context& context) noexcept VULKAN_RENDERER_API;

  ~CmdBuffer() noexcept VULKAN_RENDERER_API;

  struct WaitInfo {
    VkSemaphore          semaphore;
    VkPipelineStageFlags stage;
  };

  struct SubmitInfo {
    yacsl::ranges::Slice<const WaitInfo, yacsl::u32> wait_infoes = {};
    VkSemaphore signal_semaphore = VK_NULL_HANDLE;
    VkFence     signal_fence     = VK_NULL_HANDLE;
  };

  void begin(this CmdBuffer& self) noexcept VULKAN_RENDERER_API;
  void end(this CmdBuffer& self) noexcept VULKAN_RENDERER_API;

  void copy_buffers(
      this CmdBuffer& self, GPUBuffer const& src, GPUBuffer const& dst,
      yacsl::ranges::Slice<VkBufferCopy const, yacsl::u32> regions) noexcept;

  void submit(this CmdBuffer const& self,
              SubmitInfo            submit_info) noexcept VULKAN_RENDERER_API;

  [[nodiscard]] auto handle(this CmdBuffer const& self) noexcept {
    return self.cmd_buf_;
  }

  CmdBuffer(CmdBuffer&& other) noexcept
      : context_(other.context_), cmd_buf_(other.cmd_buf_) {
    other.context_ = nullptr;
  }
  CmdBuffer(CmdBuffer const&)                             = delete;
  CmdBuffer& operator=(this CmdBuffer&, CmdBuffer&&)      = delete;
  CmdBuffer& operator=(this CmdBuffer&, CmdBuffer const&) = delete;

  Context const& context(this CmdBuffer const& self) noexcept {
    return *self.context_;
  }

private:
  Context*        context_;
  VkCommandBuffer cmd_buf_ = VK_NULL_HANDLE;
};

} // namespace vulkan_renderer
