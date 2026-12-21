#include <stddef.h>
#include <vulkan/vulkan_core.h>

#include "vulkan-renderer/bind_group.hpp"
#include "vulkan-renderer/cmd_encoder.hpp"
#include "vulkan-renderer/gpu_buffer.hpp"
#include "vulkan-renderer/render_pipeline.hpp"
#include "vulkan-renderer/state.hpp"
#include "vulkan-renderer/texture.hpp"
#include "vulkan-renderer/vertex_desc.hpp"
#include "vulkan-renderer/window.hpp"
#include "yacsl/containers/stack_array.hpp"
#include "yacsl/math/matrix.hpp"
#include "yacsl/math/transformations.hpp"
#include "yacsl/math/vector.hpp"
#include "yacsl/memory/bytes_of.hpp"
#include "yacsl/type_aliases.hpp"
#include "yacsl/containers/ref_wrapper.hpp"
#include "yacsl/containers/result.hpp"
#include "yacsl/containers/vector.hpp"
#include "yacsl/fs/common.hpp"
#include "yacsl/fs/file.hpp"
#include "yacsl/memory/arena.hpp"
#include "yacsl/ranges/integer_range.hpp"
#include "yacsl/ranges/slice.hpp"

using yacsl::containers::StackArray;

int main() {
  auto state_init = vulkan_renderer::StateInitializer();

  auto window = vulkan_renderer::Window({
      .size             = {800, 800},
      .title            = "textured spinning cube",
      .frames_in_flight = 2,
  });

  struct UBOData {
    alignas(64) yacsl::math::Mat4<yacsl::f32> mpv;
  };

  auto ubo = vulkan_renderer::GPUBuffer(
      {
          .section_size  = sizeof(UBOData),
          .section_count = window.frames_in_flight(),
      },
      VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT,
      vulkan_renderer::GPUBuffer::MemoryType::AlwaysMap);

  auto texture =
      vulkan_renderer::Texture::open_file(
          VULKAN_RENDERER_EXAMPLE_ASSET_DIR "/colors.qoi", window.format())
          .value();

  auto bind_group = vulkan_renderer::BindGroup({
      .instance_count = window.frames_in_flight(),
      .ubos     = {{.buffer = ubo, .visibility = VK_SHADER_STAGE_VERTEX_BIT}},
      .ssbos    = {},
      .textures = {{.texture    = texture,
                    .visibility = VK_SHADER_STAGE_FRAGMENT_BIT}},
  });

  struct Vertex {
    yacsl::math::Vec3<yacsl::f32> pos;
    yacsl::math::Vec2<yacsl::f32> uv;
  };

  // with z = -0.5
  // |0 1|
  // |2 3|
  // with z = +0.5
  // |4 5|
  // |6 7|
  auto vertices = StackArray<Vertex, 24, yacsl::usize>({
      {.pos = {-0.5, -0.5, -0.5}, .uv = {0.0F, 0.0F}},
      {.pos = {+0.5, -0.5, -0.5}, .uv = {0.0F, 1.0F}},
      {.pos = {-0.5, +0.5, -0.5}, .uv = {1.0F, 0.0F}},
      {.pos = {+0.5, +0.5, -0.5}, .uv = {1.0F, 1.0F}},
      {.pos = {-0.5, -0.5, +0.5}, .uv = {0.0F, 0.0F}},
      {.pos = {+0.5, -0.5, +0.5}, .uv = {0.0F, 1.0F}},
      {.pos = {-0.5, +0.5, +0.5}, .uv = {1.0F, 0.0F}},
      {.pos = {+0.5, +0.5, +0.5}, .uv = {1.0F, 1.0F}},

      {.pos = {-0.5, -0.5, -0.5}, .uv = {0.0F, 0.0F}},
      {.pos = {+0.5, -0.5, -0.5}, .uv = {0.0F, 1.0F}},
      {.pos = {-0.5, -0.5, +0.5}, .uv = {1.0F, 0.0F}},
      {.pos = {+0.5, -0.5, +0.5}, .uv = {1.0F, 1.0F}},
      {.pos = {-0.5, +0.5, -0.5}, .uv = {0.0F, 0.0F}},
      {.pos = {+0.5, +0.5, -0.5}, .uv = {0.0F, 1.0F}},
      {.pos = {-0.5, +0.5, +0.5}, .uv = {1.0F, 0.0F}},
      {.pos = {+0.5, +0.5, +0.5}, .uv = {1.0F, 1.0F}},

      {.pos = {-0.5, -0.5, -0.5}, .uv = {0.0F, 0.0F}},
      {.pos = {-0.5, +0.5, -0.5}, .uv = {0.0F, 1.0F}},
      {.pos = {-0.5, -0.5, +0.5}, .uv = {1.0F, 0.0F}},
      {.pos = {-0.5, +0.5, +0.5}, .uv = {1.0F, 1.0F}},
      {.pos = {+0.5, -0.5, -0.5}, .uv = {0.0F, 0.0F}},
      {.pos = {+0.5, +0.5, -0.5}, .uv = {0.0F, 1.0F}},
      {.pos = {+0.5, -0.5, +0.5}, .uv = {1.0F, 0.0F}},
      {.pos = {+0.5, +0.5, +0.5}, .uv = {1.0F, 1.0F}},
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

  auto vertex_spirv =
      yacsl::fs::File::open(VULKAN_RENDERER_EXAMPLE_SHADER_BUILD_DIR
                            "/vertex/textured_spinning_cube.spv",
                            yacsl::fs::OpenFlags::Read)
          .value()
          .read();
  auto fragment_spirv =
      yacsl::fs::File::open(VULKAN_RENDERER_EXAMPLE_SHADER_BUILD_DIR
                            "/fragment/texture.spv",
                            yacsl::fs::OpenFlags::Read)
          .value()
          .read();

  auto vertex_desc = vulkan_renderer::VertexDesc{
      .attributes =
          {
              {
                  .type   = vulkan_renderer::VertexAttributeType::F32x3,
                  .offset = offsetof(Vertex, pos),
              },
              {
                  .type   = vulkan_renderer::VertexAttributeType::F32x2,
                  .offset = offsetof(Vertex, uv),
              },
          },
      .stride = sizeof(Vertex),
  };

  auto pipeline = vulkan_renderer::RenderPipeline(
      vulkan_renderer::RenderPipeline::Description{
          .vertex_desc          = vertex_desc,
          .vertex_shader_code   = vertex_spirv.slice(),
          .fragment_shader_code = fragment_spirv.slice(),
          .bind_group_layouts   = {bind_group.layout()},
          .topology             = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST,
      });

  auto cmd_encoders = yacsl::containers::Vector<vulkan_renderer::CmdEncoder>(
      window.frames_in_flight());

  float time = 0;

  while (!window.should_close()) {
    UBOData ubo_data = {
        .mpv = yacsl::math::project<yacsl::f32>({
                   .aspect =
                       static_cast<yacsl::f32>(window.framebuffer_size()[0]) /
                       static_cast<yacsl::f32>(window.framebuffer_size()[1]),
                   .fov   = 3,
                   .znear = 0.1F,
                   .zfar  = 500,
               }) *
               yacsl::math::translate(yacsl::math::Vec3<yacsl::f32>{0, 0, 2}) *
               yacsl::math::rotate_y(time) * yacsl::math::rotate_x(time),
    };
    ubo.write(yacsl::memory::bytes_of(ubo_data),
              {.section = window.current_frame_index()});
    time += 0.001F;

    auto& encoder = cmd_encoders[window.current_frame_index()];
    encoder.begin_rendering(window.current_render_target(),
                            {.r = 1.0, .g = 1.0, .b = 1.0, .a = 1.0});

    encoder.bind_vertex_buffer(vbo, {0, vbo.padded_section_size()});
    encoder.bind_index_buffer(ibo, {0, ibo.padded_section_size()},
                              VK_INDEX_TYPE_UINT16);
    encoder.bind(bind_group.instance(window.current_frame_index()),
                 pipeline.layout());
    encoder.bind(pipeline);

    encoder.draw_indexed({
        .indices    = {0, indices.len()},
        .instances  = {0, 1},
        .vbo_offset = 0,
    });

    encoder.end();

    window.draw_frame(encoder);
  }
}
