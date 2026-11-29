#include "vulkan-renderer/renderer.hpp"
#include "vulkan-renderer/gpu_scene.hpp"
#include "yacsl/type_aliases.hpp"
#include <vulkan/vulkan_core.h>

namespace vulkan_renderer {

using yacsl::u8, yacsl::u64, yacsl::usize;

GPUScene Renderer::load_scene(this Renderer const& self,
                              SceneData const&     data) noexcept {
  GPUScene scene;
  scene.vertex_buffer_ = GPUBuffer(*self.context_, data.vertices(),
                                   VK_BUFFER_USAGE_VERTEX_BUFFER_BIT);
  scene.index_buffer_  = GPUBuffer(*self.context_, data.indices(),
                                   VK_BUFFER_USAGE_INDEX_BUFFER_BIT);
  scene.indirect_buffer_ =
      GPUBuffer(*self.context_, data.indirect_commands().bytes(),
                VK_BUFFER_USAGE_INDIRECT_BUFFER_BIT);
  return scene;
}

} // namespace vulkan_renderer
