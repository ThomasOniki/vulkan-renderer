#include <stddef.h>
#include <vulkan/vulkan_core.h>

#include "vulkan-renderer/camera.hpp"
#include "vulkan-renderer/data_type.hpp"
#include "vulkan-renderer/gpu_buffer.hpp"
#include "vulkan-renderer/material.hpp"
#include "vulkan-renderer/scene.hpp"
#include "vulkan-renderer/state.hpp"
#include "vulkan-renderer/texture.hpp"
#include "vulkan-renderer/window.hpp"
#include "yacsl/containers/ref_wrapper.hpp"
#include "yacsl/containers/result.hpp"
#include "yacsl/containers/stack_array.hpp"
#include "yacsl/containers/vector.hpp"
#include "yacsl/fs/file.hpp"
#include "yacsl/image/color_space.hpp"
#include "yacsl/math/matrix.hpp"
#include "yacsl/math/transformations.hpp"
#include "yacsl/math/vector.hpp"
#include "yacsl/memory/arena.hpp"
#include "yacsl/memory/bytes_of.hpp"
#include "yacsl/ranges/slice.hpp"
#include "yacsl/time/duration.hpp"
#include "yacsl/time/timer.hpp"
#include "yacsl/type_aliases.hpp"

using vulkan_renderer::DataType;
using yacsl::containers::StackArray;

int main() {
  auto state_init = vulkan_renderer::StateInitializer();

  auto window = vulkan_renderer::Window({800, 800}, "cube");

  struct Vertex {
    yacsl::math::Vec3<yacsl::f32> pos;
    yacsl::math::Vec3<yacsl::f32> normal;
    yacsl::math::Vec2<yacsl::f32> uv;
  };

  // with z = -0.5
  // |0 1|
  // |2 3|
  // with z = +0.5
  // |4 5|
  // |6 7|
  auto vertices = StackArray<Vertex, 24, yacsl::usize>({
      {.pos = {-0.5, +0.5, -0.5}, .normal = {0, 0, -1}, .uv = {0.0F, 0.0F}},
      {.pos = {+0.5, +0.5, -0.5}, .normal = {0, 0, -1}, .uv = {0.0F, 1.0F}},
      {.pos = {-0.5, -0.5, -0.5}, .normal = {0, 0, -1}, .uv = {1.0F, 0.0F}},
      {.pos = {+0.5, -0.5, -0.5}, .normal = {0, 0, -1}, .uv = {1.0F, 1.0F}},
      {.pos = {-0.5, +0.5, +0.5}, .normal = {0, 0, +1}, .uv = {0.0F, 0.0F}},
      {.pos = {+0.5, +0.5, +0.5}, .normal = {0, 0, +1}, .uv = {0.0F, 1.0F}},
      {.pos = {-0.5, -0.5, +0.5}, .normal = {0, 0, +1}, .uv = {1.0F, 0.0F}},
      {.pos = {+0.5, -0.5, +0.5}, .normal = {0, 0, +1}, .uv = {1.0F, 1.0F}},

      {.pos = {-0.5, +0.5, -0.5}, .normal = {0, +1, 0}, .uv = {0.0F, 0.0F}},
      {.pos = {+0.5, +0.5, -0.5}, .normal = {0, +1, 0}, .uv = {0.0F, 1.0F}},
      {.pos = {-0.5, +0.5, +0.5}, .normal = {0, +1, 0}, .uv = {1.0F, 0.0F}},
      {.pos = {+0.5, +0.5, +0.5}, .normal = {0, +1, 0}, .uv = {1.0F, 1.0F}},
      {.pos = {-0.5, -0.5, -0.5}, .normal = {0, -1, 0}, .uv = {0.0F, 0.0F}},
      {.pos = {+0.5, -0.5, -0.5}, .normal = {0, -1, 0}, .uv = {0.0F, 1.0F}},
      {.pos = {-0.5, -0.5, +0.5}, .normal = {0, -1, 0}, .uv = {1.0F, 0.0F}},
      {.pos = {+0.5, -0.5, +0.5}, .normal = {0, -1, 0}, .uv = {1.0F, 1.0F}},

      {.pos = {-0.5, +0.5, -0.5}, .normal = {-1, 0, 0}, .uv = {0.0F, 0.0F}},
      {.pos = {-0.5, -0.5, -0.5}, .normal = {-1, 0, 0}, .uv = {0.0F, 1.0F}},
      {.pos = {-0.5, +0.5, +0.5}, .normal = {-1, 0, 0}, .uv = {1.0F, 0.0F}},
      {.pos = {-0.5, -0.5, +0.5}, .normal = {-1, 0, 0}, .uv = {1.0F, 1.0F}},
      {.pos = {+0.5, +0.5, -0.5}, .normal = {+1, 0, 0}, .uv = {0.0F, 0.0F}},
      {.pos = {+0.5, -0.5, -0.5}, .normal = {+1, 0, 0}, .uv = {0.0F, 1.0F}},
      {.pos = {+0.5, +0.5, +0.5}, .normal = {+1, 0, 0}, .uv = {1.0F, 0.0F}},
      {.pos = {+0.5, -0.5, +0.5}, .normal = {+1, 0, 0}, .uv = {1.0F, 1.0F}},
  });
  auto vbo      = vulkan_renderer::GPUBuffer(vertices.bytes(),
                                             VK_BUFFER_USAGE_VERTEX_BUFFER_BIT);

  // clang-format off
  auto indices = StackArray<yacsl::u16, 36, yacsl::usize>({
      1, 0, 2, 1, 2, 3,
      4, 5, 6, 6, 5, 7,

			8, 9, 10, 10, 9, 11,
			12, 14, 13, 13, 14, 15,

			17, 16, 18, 17, 18, 19,
			20, 21, 22, 22, 21, 23,
  });
  // clang-format on

  auto ibo = vulkan_renderer::GPUBuffer(indices.bytes(),
                                        VK_BUFFER_USAGE_INDEX_BUFFER_BIT);

  auto render_ctx = window.create_render_context();

  struct UniformData {
    alignas(64) yacsl::math::Mat4<yacsl::f32> view;
    alignas(64) yacsl::math::Mat4<yacsl::f32> projection;
    alignas(64) yacsl::math::Vec3<yacsl::f32> cam_pos;
  };
  auto ubo = render_ctx.create_ubo(sizeof(UniformData));

  auto texture =
      vulkan_renderer::Texture::open_file(
          VULKAN_RENDERER_EXAMPLE_ASSET_DIR "/colors.qoi", window.format())
          .value();

  auto bind_group = render_ctx.create_bind_group({
      .ubos     = {{.buffer = ubo, .visibility = VK_SHADER_STAGE_VERTEX_BIT}},
      .ssbos    = {},
      .textures = {{.texture    = texture,
                    .visibility = VK_SHADER_STAGE_FRAGMENT_BIT}},
  });

  auto scene =
      vulkan_renderer::SceneBuilder()
          .add_object({
              .material =
                  {
                      .vertex_attribute_types = {DataType::F32x3,
                                                 DataType::F32x3,
                                                 DataType::F32x2},
                      .vertex_glsl =
                          yacsl::fs::File::read_chars(SHADER_DIR "/3d.vert")
                              .value(),
                      .fragment_glsl = yacsl::fs::File::read_chars(
                                           SHADER_DIR "/texture.frag")
                                           .value(),
                      .bind_groups   = {&bind_group},
                      .topology      = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST,
                  },
              .vbo =
                  {
                      .attributes =
                          {
                              {
                                  .data   = vertices.bytes().data() +
                                            offsetof(Vertex, pos),
                                  .stride = sizeof(Vertex),
                              },
                              {
                                  .data   = vertices.bytes().data() +
                                            offsetof(Vertex, normal),
                                  .stride = sizeof(Vertex),
                              },
                              {
                                  .data   = vertices.bytes().data() +
                                            offsetof(Vertex, uv),
                                  .stride = sizeof(Vertex),
                              },
                          },
                      .vertex_count = vertices.len(),
                  },
              .ibo = vulkan_renderer::SceneBuilder::packed_ibo(indices.slice()),
          })
          .build(render_ctx);

  vulkan_renderer::Camera camera;
  camera.input_window = &window;
  camera.position[2]  = -2;

  while (!window.should_close()) {
    {
      using enum vulkan_renderer::Window::Key;
      camera.fly({
          .left_key     = A,
          .right_key    = D,
          .up_key       = Space,
          .down_key     = LeftShift,
          .forward_key  = W,
          .backward_key = S,
      });
    }

    UniformData ubo_data = {
        .view       = camera.view(),
        .projection = yacsl::math::project<yacsl::f32>({
            .aspect = static_cast<yacsl::f32>(window.framebuffer_size()[0]) /
                      static_cast<yacsl::f32>(window.framebuffer_size()[1]),
            .fov    = 3.0F,
            .znear  = 0.1F,
            .zfar   = 500.0F,
        }),
        .cam_pos    = camera.position,
    };
    render_ctx.write_to(ubo, yacsl::memory::bytes_of(ubo_data));

    render_ctx.clear({.r = 0.0F, .g = 0.0F, .b = 0.0F, .a = 1.0F});
    render_ctx.render_scene(scene);
    render_ctx.draw_frame();
  }
}
