#include "vulkan-renderer/shader.hpp"
#include "vulkan-renderer/state.hpp"
#include "yacsl/debug/assert.hpp"
#include "yacsl/debug/log.hpp"
#include "yacsl/memory/lifetimes.hpp"
#include "yacsl/type_aliases.hpp"

namespace vulkan_renderer {

Shader::Shader(yacsl::ranges::Slice<yacsl::u8 const> code) noexcept {
  auto u32_code =
      yacsl::containers::Vector<yacsl::u32>((code.len() + 3) / 4 * 4);
  yacsl::memory::copy(code, u32_code.bytes().data());

  VkShaderModuleCreateInfo info = {
      .sType    = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO,
      .codeSize = u32_code.len(),
      .pCode    = u32_code.data(),
  };

  yacsl::debug::assert_eq(
      STATE->vk.CreateShaderModule(STATE->device, &info,
                                   &STATE->vk_cpu_alloc_callbacks, &_handle),
      VK_SUCCESS);
  yacsl::debug::log_debug("Created shader module {}", _handle);
}

void Shader::deinit(this Shader& self) noexcept {
  STATE->vk.DestroyShaderModule(STATE->device, self._handle,
                                &STATE->vk_cpu_alloc_callbacks);
  yacsl::debug::log_debug("Destroyed shader module {}", self._handle);
}

} // namespace vulkan_renderer
