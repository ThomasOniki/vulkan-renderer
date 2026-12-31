#pragma once

#include "vulkan-renderer/bind_group.hpp"
#include "yacsl/containers/tuple.hpp"
#include "yacsl/ranges/slice.hpp"
#include "yacsl/type_aliases.hpp"
#include <vulkan/vulkan_core.h>

namespace vulkan_renderer {

struct BufferInfo {
  VkBufferUsageFlags usage;
  VkDeviceSize       size;
  yacsl::u32         mem_type_index;
};
yacsl::containers::Tuple<VkBuffer, VkDeviceMemory>
create_buffer(BufferInfo buffer_info) noexcept;
VkImageView      create_image_view(VkImage image, VkFormat format) noexcept;
VkSemaphore      create_semaphore() noexcept;
VkFence          create_fence(VkFenceCreateFlags flags) noexcept;
VkPipelineLayout create_pipeline_layout(
    yacsl::ranges::Slice<VkDescriptorSetLayout const, yacsl::u32>
        set_layouts) noexcept;
VkShaderModule create_shader_module(yacsl::ranges::StringView glsl,
                                    VkShaderStageFlagBits     stage) noexcept;

BindGroup create_bind_group(BindGroup::Description const& desc,
                            yacsl::u32 instance_count) noexcept;

} // namespace vulkan_renderer
