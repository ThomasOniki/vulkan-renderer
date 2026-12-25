#include <stddef.h>
#include <vulkan/vulkan_core.h>

#include "vulkan-renderer/material.hpp"
#include "vulkan-renderer/scene.hpp"
#include "vulkan-renderer/shader.hpp"
#include "vulkan-renderer/state.hpp"
#include "vulkan-renderer/vertex_desc.hpp"
#include "vulkan-renderer/window.hpp"
#include "yacsl/containers/result.hpp"
#include "yacsl/containers/stack_array.hpp"
#include "yacsl/containers/vector.hpp"
#include "yacsl/debug/log.hpp"
#include "yacsl/image/color_space.hpp"
#include "yacsl/math/vector.hpp"
#include "yacsl/memory/arena.hpp"
#include "yacsl/ranges/slice.hpp"
#include "yacsl/type_aliases.hpp"

int main() {
  auto state_init = vulkan_renderer::StateInitializer();

  auto window     = vulkan_renderer::Window({800, 800}, "hello triangle");
  auto render_ctx = window.create_render_context();

  auto scenes =
      render_ctx.load_gltf(VULKAN_RENDERER_EXAMPLE_ASSET_DIR "/suzanne.glb")
          .value();

  //  while (!window.should_close()) {
  //    render_ctx.clear({.r = 0.0F, .g = 0.0F, .b = 0.0F, .a = 1.0F});
  //    render_ctx.render_scenes(scenes.slice());
  //    render_ctx.draw_frame();
  //  }
  yacsl::debug::flush_logger();
}
