#include "vulkan-renderer/cmd_buffer.hpp"
#include "vulkan-renderer/context.hpp"
#include "vulkan-renderer/gpu_scene.hpp"
#include "vulkan-renderer/object_desc.hpp"
#include "vulkan-renderer/render_pass.hpp"
#include "vulkan-renderer/renderer.hpp"
#include "vulkan-renderer/scene_data.hpp"
#include "vulkan-renderer/scene_desc.hpp"
#include "vulkan-renderer/swapchain.hpp"
#include "vulkan-renderer/vertex_desc.hpp"
#include "vulkan-renderer/window.hpp"
#include "yacsl/containers/stack_array.hpp"
#include "yacsl/containers/vector.hpp"
#include "yacsl/debug/log.hpp"
#include "yacsl/math/matrix.hpp"
#include "yacsl/type_aliases.hpp"
#include <vulkan/vulkan_core.h>

using vulkan_renderer::CmdBuffer, vulkan_renderer::RenderPass;
using vulkan_renderer::Context, vulkan_renderer::Renderer,
    vulkan_renderer::Window, vulkan_renderer::Swapchain;
using vulkan_renderer::SceneDesc, vulkan_renderer::ObjectDesc,
    vulkan_renderer::VertexDesc, vulkan_renderer::VertexAttributeType,
    vulkan_renderer::IndexType, vulkan_renderer::SceneData,
    vulkan_renderer::GPUScene;
using yacsl::containers::StackArray, yacsl::usize, yacsl::u16;
using yacsl::math::Vec2, yacsl::f32;

static auto create_scene_data() {
  struct Vertex {
    Vec2<f32> position;
  };
  auto vertices = StackArray<Vertex, 3, usize>({
      {.position = {-0.5, 0.5}},
      {.position = {0.5, 0.5}},
      {.position = {0.5, 0.5}},
  });
  auto indices  = StackArray<u16, 3, usize>{0, 1, 2};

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

  auto objects = StackArray<ObjectDesc, 1, usize>({
      {
          .vertex_desc = vertex_desc,
          .index_type  = IndexType::U16,
          .vertices    = vertices.bytes(),
          .indices     = indices.bytes(),
      },
  });

  auto scene_desc = SceneDesc{
      .objects = objects.slice(),
  };

  return SceneData(scene_desc);
}

int main() {
  auto context  = Context();
  auto renderer = Renderer(context);

  SceneData scene_data = create_scene_data();
  GPUScene  gpu_scene  = renderer.load_scene(scene_data);

  auto window    = Window({800, 400}, "hello triangle");
  auto swapchain = Swapchain(context, window);

  yacsl::containers::Vector<CmdBuffer, 4> cmd_bufs;
  cmd_bufs.reserve(swapchain.image_count());

  for (yacsl::usize i = 0; i < swapchain.image_count(); ++i) {
    cmd_bufs.push(CmdBuffer(context));
  }

  while (!window.should_close()) {
    auto [render_target, image_available_semaphore, image_index] =
        swapchain.next_image();

    cmd_bufs[image_index].begin();
    auto render_pass = RenderPass(cmd_bufs[image_index], render_target);
    render_pass.end();
    cmd_bufs[image_index].end();

    cmd_bufs[image_index].submit({
        .wait_semaphores  = {image_available_semaphore},
        .signal_semaphore = swapchain.render_finished_semaphore(image_index),
        .signal_fence     = swapchain.render_finished_fence(),
    });

    swapchain.present(image_index);

    window.update();
  }
  yacsl::debug::flush_logger();
}
