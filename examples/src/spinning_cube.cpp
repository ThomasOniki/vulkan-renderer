#include "vulkan-renderer/bind_group.hpp"
#include "vulkan-renderer/cmd_encoder.hpp"
#include "vulkan-renderer/context.hpp"
#include "vulkan-renderer/gpu_buffer.hpp"
#include "vulkan-renderer/render_pipeline.hpp"
#include "vulkan-renderer/swapchain.hpp"
#include "vulkan-renderer/vertex_desc.hpp"
#include "vulkan-renderer/window.hpp"
#include "yacsl/containers/stack_array.hpp"
#include "yacsl/math/matrix.hpp"
#include "yacsl/math/transformations.hpp"
#include "yacsl/math/vector.hpp"
#include "yacsl/type_aliases.hpp"
#include <vulkan/vulkan_core.h>

using yacsl::containers::StackArray;

int main() {
  auto context_init = vulkan_renderer::ContextInitializer();

  auto window    = vulkan_renderer::Window({800, 800}, "spinning cube");
  auto swapchain = vulkan_renderer::Swapchain(window);

  struct UBOData {
    alignas(64) yacsl::math::Mat4<yacsl::f32> mpv;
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

  struct Vertex {
    yacsl::math::Vec3<yacsl::f32> pos;
  };

  // with z = -0.5
  // |0 1|
  // |2 3|
  // with z = +0.5
  // |4 5|
  // |6 7|
  auto vertices = StackArray<Vertex, 8, yacsl::usize>({
      {.pos = {-0.5, -0.5, -0.5}},
      {.pos = {+0.5, -0.5, -0.5}},
      {.pos = {-0.5, +0.5, -0.5}},
      {.pos = {+0.5, +0.5, -0.5}},
      {.pos = {-0.5, -0.5, +0.5}},
      {.pos = {+0.5, -0.5, +0.5}},
      {.pos = {-0.5, +0.5, +0.5}},
      {.pos = {+0.5, +0.5, +0.5}},
  });
  auto vbo      = vulkan_renderer::GPUBuffer(vertices.bytes(),
                                             VK_BUFFER_USAGE_VERTEX_BUFFER_BIT);

  // clang-format off
  auto indices = StackArray<yacsl::u16, 24, yacsl::usize>({
      1, 0, 2, 1, 2, 3,
      4, 5, 6, 6, 5, 7,
			2, 0, 4, 4, 6, 2,
			1, 3, 5, 7, 5, 3,
  });
  // clang-format on

  auto ibo = vulkan_renderer::GPUBuffer(indices.bytes(),
                                        VK_BUFFER_USAGE_INDEX_BUFFER_BIT);

  auto vertex_spirv = yacsl::os::File::open(VULKAN_RENDERER_EXAMPLES_DIR
                                            "/shaders/vertex/spinning_cube.spv",
                                            yacsl::os::File::OpenFlags::Read)
                          .value()
                          .read();
  auto fragment_spirv = yacsl::os::File::open(VULKAN_RENDERER_EXAMPLES_DIR
                                              "/shaders/fragment/red.spv",
                                              yacsl::os::File::OpenFlags::Read)
                            .value()
                            .read();

  auto vertex_desc = vulkan_renderer::VertexDesc{
      .attributes =
          {
              {
                  .type   = vulkan_renderer::VertexAttributeType::F32x3,
                  .offset = offsetof(Vertex, pos),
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
      });

  StackArray<vulkan_renderer::CmdEncoder,
             vulkan_renderer::Swapchain::FRAMES_IN_FLIGHT>
      cmd_encoders;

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
               yacsl::math::translate(yacsl::math::Vec3<yacsl::f32>{0, 0, 10}) *
               yacsl::math::rotate_y(time),
    };
    ubo.write({
        .data    = {reinterpret_cast<yacsl::u8*>(&ubo_data), sizeof(ubo_data)},
        .section = swapchain.current_frame_index(),
    });
    time += 0.001F;

    auto& encoder = cmd_encoders[swapchain.current_frame_index()];
    encoder.begin_rendering(swapchain.current_render_target(),
                            {.r = 1.0, .g = 1.0, .b = 1.0, .a = 1.0});

    encoder.bind_vertex_buffer(vbo, {0, vbo.padded_section_size()});
    encoder.bind_index_buffer(ibo, {0, ibo.padded_section_size()},
                              VK_INDEX_TYPE_UINT16);
    encoder.bind_group(bind_group.instance(swapchain.current_frame_index()),
                       pipeline.layout());
    encoder.bind_pipeline(pipeline);

    encoder.draw_indexed({
        .indices    = {0, indices.len()},
        .instances  = {0, 1},
        .vbo_offset = 0,
    });

    encoder.end();

    swapchain.draw_frame(encoder);
    window.update();
  }
}
