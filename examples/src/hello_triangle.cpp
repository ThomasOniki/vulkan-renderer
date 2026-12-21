#include <vulkan/vulkan_core.h>
#include <stddef.h>

#include "vulkan-renderer/cmd_encoder.hpp"
#include "vulkan-renderer/renderer.hpp"
#include "vulkan-renderer/scene.hpp"
#include "vulkan-renderer/state.hpp"
#include "vulkan-renderer/vertex_desc.hpp"
#include "vulkan-renderer/window.hpp"
#include "yacsl/containers/stack_array.hpp"
#include "yacsl/containers/vector.hpp"
#include "yacsl/debug/log.hpp"
#include "yacsl/fs/file.hpp"
#include "yacsl/type_aliases.hpp"
#include "yacsl/containers/result.hpp"
#include "yacsl/fs/common.hpp"
#include "yacsl/math/vector.hpp"
#include "yacsl/memory/arena.hpp"
#include "yacsl/ranges/slice.hpp"

using vulkan_renderer::Renderer, vulkan_renderer::Scene;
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
      .attributes = {{
          .type   = VertexAttributeType::F32x2,
          .offset = offsetof(Vertex, position),
      }},
      .stride     = sizeof(Vertex),
  };

  auto vertex_spirv =
      yacsl::fs::File::open(VULKAN_RENDERER_EXAMPLE_SHADER_BUILD_DIR
                            "/vertex/hello_triangle.spv",
                            yacsl::fs::OpenFlags::Read)
          .value()
          .read();
  auto fragment_spirv =
      yacsl::fs::File::open(VULKAN_RENDERER_EXAMPLE_SHADER_BUILD_DIR
                            "/fragment/red.spv",
                            yacsl::fs::OpenFlags::Read)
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
                  .topology             = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST,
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

  auto window = vulkan_renderer::Window({
      .size             = {800, 800},
      .title            = "hello triangle",
      .frames_in_flight = 2,
  });

  auto cmd_encoders = yacsl::containers::Vector<vulkan_renderer::CmdEncoder>(
      window.frames_in_flight());

  while (!window.should_close()) {
    auto& encoder = cmd_encoders[window.current_frame_index()];
    encoder.begin_rendering(window.current_render_target(),
                            {.r = 1.0, .g = 1.0, .b = 1.0, .a = 1.0});
    renderer.render_scene(encoder, scene);
    encoder.end();

    window.draw_frame(encoder);
  }
  yacsl::debug::flush_logger();
}
