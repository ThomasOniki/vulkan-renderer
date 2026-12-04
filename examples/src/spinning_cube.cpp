#include "vulkan-renderer/bind_group.hpp"
#include "vulkan-renderer/cmd_encoder.hpp"
#include "vulkan-renderer/context.hpp"
#include "vulkan-renderer/swapchain.hpp"
#include "vulkan-renderer/window.hpp"
#include "yacsl/containers/stack_array.hpp"

using yacsl::containers::StackArray;

int main() {
  auto context_init = vulkan_renderer::ContextInitializer();

  auto window    = vulkan_renderer::Window({800, 800}, "spinning cube");
  auto swapchain = vulkan_renderer::Swapchain(window);

  auto bind_group = vulkan_renderer::BindGroup({
      .instance_count = vulkan_renderer::Swapchain::FRAMES_IN_FLIGHT,
  });

  StackArray<vulkan_renderer::CmdEncoder,
             vulkan_renderer::Swapchain::FRAMES_IN_FLIGHT>
      cmd_encoders;

  while (!window.should_close()) {
    cmd_encoders[swapchain.current_frame_index()].begin_rendering(
        swapchain.current_render_target(),
        {.r = 1.0, .g = 1.0, .b = 1.0, .a = 1.0});
    cmd_encoders[swapchain.current_frame_index()].end();
    swapchain.draw_frame(cmd_encoders[swapchain.current_frame_index()]);
    window.update();
  }
}
