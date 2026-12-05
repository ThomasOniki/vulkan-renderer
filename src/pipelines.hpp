#pragma once

#include "vulkan-renderer/state.hpp"
#include "yacsl/debug/assert.hpp"
#include "yacsl/debug/log.hpp"
#include "yacsl/ranges/slice.hpp"
#include "yacsl/type_aliases.hpp"
#include <vulkan/vulkan_core.h>

namespace vulkan_renderer {

inline VkPipelineLayout create_pipeline_layout(
    yacsl::ranges::Slice<VkDescriptorSetLayout const, yacsl::u32>
        set_layouts) noexcept {
  VkPipelineLayoutCreateInfo info = {
      .sType                  = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO,
      .setLayoutCount         = set_layouts.len(),
      .pSetLayouts            = set_layouts.data(),
      .pushConstantRangeCount = 0,
  };

  VkPipelineLayout layout = nullptr;
  yacsl::debug::assert_eq(
      STATE->vk.CreatePipelineLayout(STATE->device, &info,
                                     &STATE->vk_cpu_alloc_callbacks, &layout),
      VK_SUCCESS);
  yacsl::debug::log_debug("Created pipeline layout {}", layout);
  return layout;
}

inline VkShaderModule
create_shader_module(yacsl::ranges::Slice<yacsl::u8 const> code) noexcept {
  auto u32_code =
      yacsl::containers::Vector<yacsl::u32>((code.len() + 3) / 4 * 4);
  yacsl::memory::copy(code, u32_code.bytes().data());

  VkShaderModuleCreateInfo info = {
      .sType    = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO,
      .codeSize = u32_code.len(),
      .pCode    = u32_code.data(),
  };

  VkShaderModule module = VK_NULL_HANDLE;
  yacsl::debug::assert_eq(
      STATE->vk.CreateShaderModule(STATE->device, &info,
                                   &STATE->vk_cpu_alloc_callbacks, &module),
      VK_SUCCESS);
  yacsl::debug::log_debug("Created shader module {}", module);

  return module;
}

} // namespace vulkan_renderer
