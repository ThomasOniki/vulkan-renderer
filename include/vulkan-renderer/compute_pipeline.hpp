#pragma once

#include <vulkan/vulkan_core.h>

#include "vulkan-renderer/compiler/export.hpp"
#include "yacsl/ranges/slice.hpp"
#include "yacsl/ranges/string_view.hpp"
#include "yacsl/type_aliases.hpp"

namespace vulkan_renderer {

class ComputePipeline {
public:
  struct Description {
    yacsl::ranges::StringView glsl;

    yacsl::ranges::Slice<VkDescriptorSetLayout const, yacsl::u32>
        bind_group_layouts = {nullptr, yacsl::u32{0}};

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
    return self._layout;
  }

public:
  VkShaderModule   _shader   = VK_NULL_HANDLE;
  VkPipelineLayout _layout   = VK_NULL_HANDLE;
  VkPipeline       _pipeline = VK_NULL_HANDLE;
};

} // namespace vulkan_renderer
