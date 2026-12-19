#pragma once

#include "vulkan-renderer/compiler/export.hpp"
#include "vulkan-renderer/gpu_buffer.hpp"
#include "vulkan-renderer/texture.hpp"
#include "yacsl/containers/ref_wrapper.hpp"
#include "yacsl/containers/vector.hpp"
#include "yacsl/memory/lifetimes.hpp"
#include "yacsl/ranges/slice.hpp"
#include "yacsl/type_aliases.hpp"
#include <vulkan/vulkan_core.h>

namespace vulkan_renderer {

class BindGroup {
public:
  struct Description {
    yacsl::u32 instance_count = 0;

    struct Buffer {
      yacsl::containers::RefWrapper<GPUBuffer> buffer;
      VkShaderStageFlags                       visibility;
    };
    struct Texture {
      yacsl::containers::RefWrapper<vulkan_renderer::Texture> texture;
      VkShaderStageFlags                                      visibility;
    };

    // These must have instance_count sections.
    yacsl::ranges::Slice<Buffer const, yacsl::u32>  ubos;
    yacsl::ranges::Slice<Buffer const, yacsl::u32>  ssbos;
    yacsl::ranges::Slice<Texture const, yacsl::u32> textures;

    constexpr bool operator==(this Description, Description) = default;
  };

  explicit BindGroup(Description const& desc) noexcept VULKAN_RENDERER_API;
  ~BindGroup() noexcept VULKAN_RENDERER_API;

  BindGroup(BindGroup&& other) noexcept
      : pool_index_(other.pool_index_), layout_(other.layout_),
        sets_(yacsl::memory::move(other.sets_)) {
    other.layout_ = VK_NULL_HANDLE;
  }

  BindGroup(BindGroup const&)                                  = delete;
  BindGroup& operator=(this BindGroup& self, BindGroup&&)      = delete;
  BindGroup& operator=(this BindGroup& self, BindGroup const&) = delete;

  [[nodiscard]] auto layout(this BindGroup const& self) noexcept {
    return self.layout_;
  }

  [[nodiscard]] auto instance(this BindGroup const& self,
                              yacsl::u32            index) noexcept {
    return self.sets_[index];
  }

private:
  yacsl::usize                                 pool_index_;
  VkDescriptorSetLayout                        layout_ = VK_NULL_HANDLE;
  yacsl::containers::Vector32<VkDescriptorSet> sets_;
};

} // namespace vulkan_renderer
