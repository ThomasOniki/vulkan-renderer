#include "vulkan-renderer/bind_group.hpp"
#include "vulkan-renderer/cmd_encoder.hpp"
#include "vulkan-renderer/context.hpp"
#include "vulkan-renderer/gpu_buffer.hpp"
#include "vulkan-renderer/swapchain.hpp"
#include "vulkan-renderer/window.hpp"
#include "vulkan/vulkan_core.h"
#include "yacsl/containers/stack_array.hpp"

using yacsl::containers::StackArray;

int main() {
  auto context_init = vulkan_renderer::ContextInitializer();

  auto window    = vulkan_renderer::Window({800, 800}, "spinning cube");
  auto swapchain = vulkan_renderer::Swapchain(window);

  struct UBOData {
    float time;
  };

  auto ubo = vulkan_renderer::GPUBuffer(
      {
          .section_size  = sizeof(UBOData),
          .section_count = vulkan_renderer::Swapchain::FRAMES_IN_FLIGHT,
      },
      VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT,
      vulkan_renderer::GPUBuffer::MemoryType::AlwaysMap);

  auto bind_group = vulkan_renderer::BindGroup({
      .instance_count = vulkan_renderer::Swapchain::FRAMES_IN_FLIGHT,
      .ubos =
          {
              {.buffer = ubo, .visibility = VK_SHADER_STAGE_VERTEX_BIT},
          },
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
