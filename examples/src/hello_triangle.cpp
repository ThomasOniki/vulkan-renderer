#include <stddef.h>
#include <vulkan/vulkan_core.h>

#include "vulkan-renderer/data_type.hpp"
#include "vulkan-renderer/material.hpp"
#include "vulkan-renderer/scene.hpp"
#include "vulkan-renderer/state.hpp"
#include "vulkan-renderer/window.hpp"
#include "yacsl/containers/result.hpp"
#include "yacsl/containers/stack_array.hpp"
#include "yacsl/containers/vector.hpp"
#include "yacsl/debug/log.hpp"
#include "yacsl/fs/file.hpp"
#include "yacsl/image/color_space.hpp"
#include "yacsl/math/vector.hpp"
#include "yacsl/memory/arena.hpp"
#include "yacsl/ranges/slice.hpp"
#include "yacsl/type_aliases.hpp"

using vulkan_renderer::DataType;
using yacsl::containers::StackArray, yacsl::usize, yacsl::u16;
using yacsl::math::Vec2, yacsl::f32;

int main() {
  auto state_init = vulkan_renderer::StateInitializer();

  struct Vertex {
    Vec2<f32> position;
  };

  constexpr auto vertices = StackArray<Vertex, 3, usize>({
      {.position = {-0.5, 0.5}},
      {.position = {0.5, 0.5}},
      {.position = {0, -0.5}},
  });
  constexpr auto indices  = StackArray<u16, 3, usize>{0, 1, 2};

  auto window     = vulkan_renderer::Window({800, 800}, "hello triangle");
  auto render_ctx = window.create_render_context();

  auto scene =
      vulkan_renderer::SceneBuilder()
          .add_object({
              .material =
                  {
                      .vertex_attribute_types = {DataType::F32x2},
                      .vertex_glsl            = yacsl::fs::File::read_chars(
                                                    SHADER_DIR "/hello_triangle.vert")
                                                    .value(),
                      .fragment_glsl =
                          yacsl::fs::File::read_chars(SHADER_DIR "/red.frag")
                              .value(),
                      .bind_groups = {},
                      .topology    = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST,
                  },
              .vbo =
                  {
                      .attributes   = {{
                          .data   = vertices.bytes().data() +
                                    offsetof(Vertex, position),
                          .stride = sizeof(Vertex),
                      }},
                      .vertex_count = vertices.len(),
                  },
              .ibo =
                  {
                      .type = vulkan_renderer::IndexType::U16,
                      .data = indices.bytes(),
                  },
          })
          .build(render_ctx);

  while (!window.should_close()) {
    render_ctx.clear({.r = 0.0F, .g = 0.0F, .b = 0.0F, .a = 1.0F});
    render_ctx.render_scene(scene);
    render_ctx.draw_frame();
  }
  yacsl::debug::flush_logger();
}
