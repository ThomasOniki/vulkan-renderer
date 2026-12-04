#include "vulkan-renderer/bind_group.hpp"
#include "vulkan-renderer/cmd_encoder.hpp"
#include "vulkan-renderer/context.hpp"
#include "vulkan-renderer/swapchain.hpp"
#include "vulkan-renderer/window.hpp"

int main() {
  auto context_init = vulkan_renderer::ContextInitializer();

  auto window    = vulkan_renderer::Window({800, 800}, "spinning cube");
  auto swapchain = vulkan_renderer::Swapchain(window);

  auto bind_group = vulkan_renderer::BindGroup({
      .instance_count = vulkan_renderer::Swapchain::FRAMES_IN_FLIGHT,
  });

  while (!window.should_close()) {
    auto encoder = vulkan_renderer::CmdEncoder();
    encoder.begin_rendering(swapchain.current_render_target(),
                            {.r = 1.0, .g = 1.0, .b = 1.0, .a = 1.0});
    encoder.end();
    swapchain.draw_frame(encoder);
    window.update();
  }
}
