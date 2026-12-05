#include "vulkan-renderer/bind_group.hpp"
#include "vulkan-renderer/cmd_encoder.hpp"
#include "vulkan-renderer/compute_pipeline.hpp"
#include "vulkan-renderer/context.hpp"
#include "vulkan-renderer/gpu_buffer.hpp"
#include "yacsl/containers/stack_array.hpp"
#include "yacsl/debug/log.hpp"
#include "yacsl/type_aliases.hpp"
#include <vulkan/vulkan_core.h>

using yacsl::containers::StackArray, vulkan_renderer::GPUBuffer,
    vulkan_renderer::BindGroup;

int main() {
  auto context_init = vulkan_renderer::ContextInitializer();

  StackArray<yacsl::u32, 5, yacsl::usize> ssbo_data = {1, 2, 3, 4, 5};
  yacsl::debug::log_info("values: {}", ssbo_data);

  auto ssbo = GPUBuffer(
      {
          .section_size  = sizeof(ssbo_data),
          .section_count = 1,
      },
      VK_BUFFER_USAGE_STORAGE_BUFFER_BIT,
      vulkan_renderer::GPUBuffer::MemoryType::AlwaysMap);

  ssbo.write(ssbo_data.bytes());

  auto bind_group = BindGroup({
      .instance_count = 1,
      .ubos           = {},
      .ssbos =
          {
              {
                  .buffer     = ssbo,
                  .visibility = VK_SHADER_STAGE_COMPUTE_BIT,
              },
          },
  });

  auto spirv    = yacsl::os::File::open(VULKAN_RENDERER_EXAMPLES_DIR
                                        "/shaders/compute/double.spv",
                                        yacsl::os::File::OpenFlags::Read)
                      .value()
                      .read();
  auto pipeline = vulkan_renderer::ComputePipeline({
      .shader_code        = spirv.slice(),
      .bind_group_layouts = {bind_group.layout()},
  });

  vulkan_renderer::CmdEncoder encoder;
  encoder.begin();
  encoder.bind_pipeline(pipeline);
  encoder.bind_group(bind_group.instance(0), pipeline.layout());
  encoder.dispatch({ssbo_data.len(), 1, 1});
  encoder.end();
  encoder.submit({
      .wait_infoes      = {},
      .signal_semaphore = VK_NULL_HANDLE,
      .signal_fence     = VK_NULL_HANDLE,
  });
  vulkan_renderer::CmdEncoder::wait_queue_idle();

  ssbo.read(ssbo_data.bytes());
  yacsl::debug::log_info("doubled values: {}", ssbo_data);
  yacsl::debug::flush_logger();
}
