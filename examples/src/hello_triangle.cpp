#include "vulkan-renderer/cmd_encoder.hpp"
#include "vulkan-renderer/renderer.hpp"
#include "vulkan-renderer/scene.hpp"
#include "vulkan-renderer/state.hpp"
#include "vulkan-renderer/swapchain.hpp"
#include "vulkan-renderer/vertex_desc.hpp"
#include "vulkan-renderer/window.hpp"
#include "yacsl/containers/stack_array.hpp"
#include "yacsl/containers/vector.hpp"
#include "yacsl/debug/log.hpp"
#include "yacsl/os/file.hpp"
#include "yacsl/type_aliases.hpp"
#include <vulkan/vulkan_core.h>

using vulkan_renderer::Renderer, vulkan_renderer::Window,
    vulkan_renderer::Scene;
using vulkan_renderer::VertexDesc, vulkan_renderer::VertexAttributeType;
using yacsl::containers::StackArray, yacsl::usize, yacsl::u16;
using yacsl::math::Vec2, yacsl::f32;

int main() {
  auto state_init = vulkan_renderer::StateInitializer();
  auto renderer   = Renderer();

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

  auto vertex_spirv =
      yacsl::os::File::open(VULKAN_RENDERER_EXAMPLES_DIR
                            "/shaders/vertex/hello_triangle.spv",
                            yacsl::os::File::OpenFlags::Read)
          .value()
          .read();
  auto fragment_spirv = yacsl::os::File::open(VULKAN_RENDERER_EXAMPLES_DIR
                                              "/shaders/fragment/red.spv",
                                              yacsl::os::File::OpenFlags::Read)
                            .value()
                            .read();

  auto objects = StackArray<Scene::Description::Object, 1, usize>({
      {
          .pipeline_desc =
              {
                  .vertex_desc          = vertex_desc,
                  .vertex_shader_code   = vertex_spirv.slice(),
                  .fragment_shader_code = fragment_spirv.slice(),
                  .bind_group_layouts   = {},
              },
          .index_type = Scene::Description::IndexType::U16,
          .vertices   = vertices.bytes(),
          .indices    = indices.bytes(),
      },
  });

  auto scene_desc = Scene::Description{
      .objects = objects.slice(),
  };

  Scene scene = renderer.load_scene(scene_desc);

  auto window = Window({800, 400}, "hello triangle");
  auto swapchain =
      vulkan_renderer::Swapchain({.window = window, .frames_in_flight = 2});

  auto cmd_encoders = yacsl::containers::Vector<vulkan_renderer::CmdEncoder>(
      swapchain.frames_in_flight());

  while (!window.should_close()) {
    auto& encoder = cmd_encoders[swapchain.current_frame_index()];
    encoder.begin_rendering(swapchain.current_render_target(),
                            {.r = 1.0, .g = 1.0, .b = 1.0, .a = 1.0});
    renderer.render_scene(encoder, scene);
    encoder.end();

    swapchain.draw_frame(encoder);
    window.update();
  }
  yacsl::debug::flush_logger();
}
