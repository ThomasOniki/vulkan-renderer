#pragma once

#include "yacsl/ranges/slice.hpp"
#include "yacsl/type_aliases.hpp"
#include <vulkan/vulkan_core.h>

namespace vulkan_renderer {

VkImageView      create_image_view(VkImage image, VkFormat format) noexcept;
VkSemaphore      create_semaphore() noexcept;
VkFence          create_fence(VkFenceCreateFlags flags) noexcept;
VkPipelineLayout create_pipeline_layout(
    yacsl::ranges::Slice<VkDescriptorSetLayout const, yacsl::u32>
        set_layouts) noexcept;
VkShaderModule
create_shader_module(yacsl::ranges::Slice<yacsl::u8 const> code) noexcept;

} // namespace vulkan_renderer
