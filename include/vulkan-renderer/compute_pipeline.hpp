#pragma once

#include "vulkan-renderer/compiler/export.hpp"
#include <vulkan/vulkan_core.h>

namespace vulkan_renderer {

class ComputePipeline {
public:
  struct Description {
    // This must be a SPIRV 1.0 binaries with entrypoints called main
    yacsl::ranges::Slice<yacsl::u8 const> shader_code = {nullptr, 0ZU};

    yacsl::ranges::Slice<VkDescriptorSetLayout const, yacsl::u32>
        bind_group_layouts;

    constexpr bool operator==(this Description const&,
                              Description const&) noexcept = default;
  };

  explicit ComputePipeline(Description const& desc) noexcept
      VULKAN_RENDERER_API;
  ~ComputePipeline() noexcept VULKAN_RENDERER_API;

  ComputePipeline(ComputePipeline const&)                        = delete;
  ComputePipeline(ComputePipeline&&)                             = delete;
  auto& operator=(this ComputePipeline&, ComputePipeline const&) = delete;
  auto& operator=(this ComputePipeline&, ComputePipeline&&)      = delete;

  [[nodiscard]] auto layout(this ComputePipeline const& self) noexcept {
    return self.layout_;
  }
  [[nodiscard]] auto pipeline(this ComputePipeline const& self) noexcept {
    return self.pipeline_;
  }

private:
  VkPipelineLayout layout_   = VK_NULL_HANDLE;
  VkPipeline       pipeline_ = VK_NULL_HANDLE;
};

} // namespace vulkan_renderer
