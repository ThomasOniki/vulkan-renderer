#include "vulkan-renderer/cmd_encoder.hpp"
#include "vulkan-renderer/context.hpp"
#include "vulkan-renderer/gpu_scene.hpp"
#include "vulkan-renderer/render_cmd_encoder.hpp"
#include "vulkan-renderer/renderer.hpp"
#include "vulkan-renderer/scene_desc.hpp"
#include "vulkan-renderer/swapchain.hpp"
#include "vulkan-renderer/vertex_desc.hpp"
#include "vulkan-renderer/window.hpp"
#include "yacsl/containers/stack_array.hpp"
#include "yacsl/containers/vector.hpp"
#include "yacsl/debug/log.hpp"
#include "yacsl/math/matrix.hpp"
#include "yacsl/os/file.hpp"
#include "yacsl/type_aliases.hpp"
#include <vulkan/vulkan_core.h>

using vulkan_renderer::CmdEncoder;
using vulkan_renderer::Renderer, vulkan_renderer::Window,
    vulkan_renderer::Swapchain;
using vulkan_renderer::SceneDesc, vulkan_renderer::ObjectDesc,
    vulkan_renderer::VertexDesc, vulkan_renderer::VertexAttributeType,
    vulkan_renderer::IndexType, vulkan_renderer::GPUScene;
using yacsl::containers::StackArray, yacsl::usize, yacsl::u16;
using yacsl::math::Vec2, yacsl::f32;

int main() {
  auto context_init = vulkan_renderer::ContextInitializer();
  auto renderer     = Renderer();

  struct Vertex {
    Vec2<f32> position;
  };

  constexpr auto vertices = StackArray<Vertex, 3, usize>({
      {.position = {-0.5, 0.5}},
      {.position = {0.5, 0.5}},
      {.position = {0, -0.5}},
  });
  constexpr auto indices  = StackArray<u16, 3, usize>{0, 1, 2};

  auto vertex_desc = VertexDesc{
      .attributes =
          {
              {
                  .type   = VertexAttributeType::F32x2,
                  .offset = offsetof(Vertex, position),
              },
          },
      .stride = sizeof(Vertex),
  };

  auto shader_code = yacsl::os::File::open(VULKAN_RENDERER_EXAMPLES_DIR
                                           "/shaders/hello_triangle.spv",
                                           yacsl::os::File::OpenFlags::Read)
                         .value()
                         .read();

  auto objects = StackArray<ObjectDesc, 1, usize>({
      {
          .pipeline_desc =
              {
                  .vertex_desc = vertex_desc,
                  .index_type  = IndexType::U16,
                  .shader_code = shader_code.slice(),
              },
          .vertices = vertices.bytes(),
          .indices  = indices.bytes(),
      },
  });

  auto scene_desc = SceneDesc{
      .objects = objects.slice(),
  };

  GPUScene gpu_scene = renderer.load_scene(scene_desc);

  auto window    = Window({800, 400}, "hello triangle");
  auto swapchain = Swapchain(window);

  yacsl::containers::Vector<CmdEncoder, 4> cmd_encoders;
  cmd_encoders.reserve(swapchain.image_count());

  for (yacsl::usize i = 0; i < swapchain.image_count(); ++i) {
    cmd_encoders.push(CmdEncoder());
  }

  while (!window.should_close()) {
    auto& cmd_encoder = cmd_encoders[swapchain.current_image_index()];
    cmd_encoder.begin();
    auto render_encoder = vulkan_renderer::RenderCmdEncoder(
        cmd_encoder, swapchain.current_render_target());
    renderer.render_scene(render_encoder, gpu_scene);
    render_encoder.end();
    cmd_encoder.end();

    swapchain.draw_frame(cmd_encoder);
    window.update();
  }
  yacsl::debug::flush_logger();
}
