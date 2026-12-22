#include <vulkan/vulkan_core.h>

#include "vulkan-renderer/bind_group.hpp"
#include "vulkan-renderer/compute_context.hpp"
#include "vulkan-renderer/compute_pipeline.hpp"
#include "vulkan-renderer/gpu_buffer.hpp"
#include "vulkan-renderer/state.hpp"
#include "yacsl/containers/ref_wrapper.hpp"
#include "yacsl/containers/result.hpp"
#include "yacsl/containers/stack_array.hpp"
#include "yacsl/containers/vector.hpp"
#include "yacsl/debug/log.hpp"
#include "yacsl/fs/common.hpp"
#include "yacsl/fs/file.hpp"
#include "yacsl/math/vector.hpp"
#include "yacsl/ranges/slice.hpp"
#include "yacsl/type_aliases.hpp"

using yacsl::containers::StackArray, vulkan_renderer::GPUBuffer,
    vulkan_renderer::BindGroup;

int main() {
  auto state_init = vulkan_renderer::StateInitializer();

  StackArray<yacsl::u32, 5, yacsl::usize> ssbo_data = {1, 2, 3, 4, 5};
  yacsl::debug::log_info("values: {}", ssbo_data);

  auto ssbo = GPUBuffer(ssbo_data.bytes(), VK_BUFFER_USAGE_STORAGE_BUFFER_BIT,
                        GPUBuffer::MemoryType::GPUOptimalReadWrite);

  auto bind_group = BindGroup({
      .instance_count = 1,
      .ubos           = {},
      .ssbos          = {{
          .buffer     = ssbo,
          .visibility = VK_SHADER_STAGE_COMPUTE_BIT,
      }},
      .textures       = {},
  });

  auto spirv    = yacsl::fs::File::open(VULKAN_RENDERER_EXAMPLE_SHADER_BUILD_DIR
                                        "/compute/double.spv",
                                        yacsl::fs::OpenFlags::Read)
                      .value()
                      .read();
  auto pipeline = vulkan_renderer::ComputePipeline({
      .shader_code        = spirv.slice(),
      .bind_group_layouts = {bind_group.layout()},
  });

  vulkan_renderer::ComputeContext encoder;
  encoder.begin();
  encoder.bind(pipeline);
  encoder.bind(bind_group.instance(0), pipeline.layout());
  encoder.dispatch({ssbo_data.len(), 1, 1});
  encoder.end();
  encoder.submit({
      .wait_infoes      = {},
      .signal_semaphore = VK_NULL_HANDLE,
      .signal_fence     = VK_NULL_HANDLE,
  });
  vulkan_renderer::ComputeContext::wait_queue_idle();

  ssbo.read(ssbo_data.bytes());
  yacsl::debug::log_info("doubled values: {}", ssbo_data);
}
