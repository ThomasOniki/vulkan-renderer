#include <stddef.h>
#include <vulkan/vulkan_core.h>

#include "vulkan-renderer/bind_group.hpp"
#include "vulkan-renderer/cmd_encoder.hpp"
#include "vulkan-renderer/gpu_buffer.hpp"
#include "vulkan-renderer/render_pipeline.hpp"
#include "vulkan-renderer/state.hpp"
#include "vulkan-renderer/vertex_desc.hpp"
#include "vulkan-renderer/window.hpp"
#include "yacsl/containers/stack_array.hpp"
#include "yacsl/containers/vector.hpp"
#include "yacsl/debug/log.hpp"
#include "yacsl/fs/file.hpp"
#include "yacsl/math/vector.hpp"
#include "yacsl/memory/bytes_of.hpp"
#include "yacsl/type_aliases.hpp"
#include "yacsl/containers/ref_wrapper.hpp"
#include "yacsl/containers/result.hpp"
#include "yacsl/fs/common.hpp"
#include "yacsl/memory/arena.hpp"
#include "yacsl/ranges/integer_range.hpp"
#include "yacsl/ranges/slice.hpp"

using vulkan_renderer::GPUBuffer;
using vulkan_renderer::VertexDesc, vulkan_renderer::VertexAttributeType;
using yacsl::containers::StackArray, yacsl::usize, yacsl::u16;
using yacsl::math::Vec2, yacsl::f32;

int main() {
  auto state_init = vulkan_renderer::StateInitializer();

  struct Vertex {
    Vec2<f32> position;
  };

  constexpr auto vertices = StackArray<Vertex, 3, usize>({
      {.position = {-0.05F, +0.05F}},
      {.position = {+0.05F, +0.05F}},
      {.position = {+0.00F, -0.05F}},
  });

  auto vbo = GPUBuffer(vertices.bytes(), VK_BUFFER_USAGE_VERTEX_BUFFER_BIT);

  constexpr auto indices = StackArray<u16, 3, usize>{0, 1, 2};
  auto ibo = GPUBuffer(indices.bytes(), VK_BUFFER_USAGE_INDEX_BUFFER_BIT);

  auto vertex_desc = VertexDesc{
      .attributes = {{
          .type   = VertexAttributeType::F32x2,
          .offset = offsetof(Vertex, position),
      }},
      .stride     = sizeof(Vertex),
  };

  auto vertex_spirv =
      yacsl::fs::File::open(VULKAN_RENDERER_EXAMPLE_SHADER_BUILD_DIR
                            "/vertex/mouse.spv",
                            yacsl::fs::OpenFlags::Read)
          .value()
          .read();
  auto fragment_spirv =
      yacsl::fs::File::open(VULKAN_RENDERER_EXAMPLE_SHADER_BUILD_DIR
                            "/fragment/mouse.spv",
                            yacsl::fs::OpenFlags::Read)
          .value()
          .read();

  struct UniformData {
    alignas(8) Vec2<yacsl::f32> mouse_pos = {};
    alignas(4) bool mouse_pressed         = false;
  };
  auto ubo = GPUBuffer(
      {.section_size = sizeof(UniformData), .section_count = 2},
      VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT, GPUBuffer::MemoryType::AlwaysMap);

  auto bind_group = vulkan_renderer::BindGroup({
      .instance_count = 2,
      .ubos           = {{
          .buffer = ubo,
          .visibility =
              VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT,
      }},
      .ssbos          = {},
      .textures       = {},
  });

  auto pipeline = vulkan_renderer::RenderPipeline({
      .vertex_desc          = vertex_desc,
      .vertex_shader_code   = vertex_spirv.slice(),
      .fragment_shader_code = fragment_spirv.slice(),
      .bind_group_layouts   = {bind_group.layout()},
      .topology             = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST,
  });

  auto window = vulkan_renderer::Window({
      .size             = {800, 800},
      .title            = "hello triangle",
      .frames_in_flight = 2,
  });

  auto cmd_encoders = yacsl::containers::Vector<vulkan_renderer::CmdEncoder>(
      window.frames_in_flight());

  while (!window.should_close()) {
    auto& encoder = cmd_encoders[window.current_frame_index()];

    UniformData ubo_data = {
        .mouse_pos     = window.mouse_pos_normalized(),
        .mouse_pressed = window.key_pressed(vulkan_renderer::Window::Key::LMB),
    };
    ubo.write(yacsl::memory::bytes_of(ubo_data),
              {.section = window.current_frame_index()});

    encoder.begin_rendering(window.current_render_target(),
                            {.r = 0.0, .g = 0.0, .b = 0.0, .a = 1.0});
    encoder.bind_index_buffer(ibo, {0, indices.len()}, VK_INDEX_TYPE_UINT16);
    encoder.bind_vertex_buffer(vbo, {0, vertices.len()});
    encoder.bind(pipeline);
    encoder.bind(bind_group.instance(window.current_frame_index()),
                 pipeline.layout());
    encoder.draw_indexed({
        .indices    = {0, indices.len()},
        .instances  = {0, 1},
        .vbo_offset = 0,
    });
    encoder.end();

    window.draw_frame(encoder);
  }
  yacsl::debug::flush_logger();
}
