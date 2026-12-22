#pragma once

#include <vulkan/vulkan_core.h>

#include "vulkan-renderer/compiler/export.hpp"
#include "yacsl/containers/ref_wrapper.hpp"
#include "yacsl/containers/vector.hpp"
#include "yacsl/memory/arena.hpp"
#include "yacsl/memory/lifetimes.hpp"
#include "yacsl/ranges/slice.hpp"
#include "yacsl/type_aliases.hpp"

namespace vulkan_renderer {

class GPUBuffer;
class UniformBuffer;
class Texture;

class BindGroup {
public:
  struct Description {
    yacsl::u32 instance_count = 0;

    struct UniformBuffer {
      yacsl::containers::RefWrapper<vulkan_renderer::UniformBuffer> buffer;
      VkShaderStageFlags                                            visibility;
    };
    struct StorageBuffer {
      yacsl::containers::RefWrapper<GPUBuffer> buffer;
      VkShaderStageFlags                       visibility;
    };
    struct Texture {
      yacsl::containers::RefWrapper<vulkan_renderer::Texture> texture;
      VkShaderStageFlags                                      visibility;
    };

    // These must have instance_count sections.
    yacsl::ranges::Slice<UniformBuffer const, yacsl::u32> ubos;
    yacsl::ranges::Slice<StorageBuffer const, yacsl::u32> ssbos;
    yacsl::ranges::Slice<Texture const, yacsl::u32>       textures;

    constexpr bool operator==(this Description, Description) = default;
  };

  explicit BindGroup(Description const& desc) noexcept VULKAN_RENDERER_API;
  ~BindGroup() noexcept VULKAN_RENDERER_API;

  BindGroup(BindGroup&& other) noexcept
      : _pool_index(other._pool_index), _layout(other._layout),
        _sets(yacsl::memory::move(other._sets)) {
    other._layout = VK_NULL_HANDLE;
  }

  BindGroup(BindGroup const&)                                  = delete;
  BindGroup& operator=(this BindGroup& self, BindGroup&&)      = delete;
  BindGroup& operator=(this BindGroup& self, BindGroup const&) = delete;

  [[nodiscard]] auto layout(this BindGroup const& self) noexcept {
    return self._layout;
  }

  [[nodiscard]] auto instance(this BindGroup const& self,
                              yacsl::u32            index) noexcept {
    return self._sets[index];
  }

private:
  yacsl::usize                                 _pool_index;
  VkDescriptorSetLayout                        _layout = VK_NULL_HANDLE;
  yacsl::containers::Vector32<VkDescriptorSet> _sets;
};

} // namespace vulkan_renderer
