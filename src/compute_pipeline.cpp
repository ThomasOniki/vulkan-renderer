#include "vulkan-renderer/compute_pipeline.hpp"
#include "pipelines.hpp"
#include "vulkan-renderer/state.hpp"
#include "yacsl/debug/assert.hpp"
#include "yacsl/debug/log.hpp"
#include <vulkan/vulkan_core.h>

using yacsl::debug::assert_eq, yacsl::debug::log_debug;

namespace vulkan_renderer {

ComputePipeline::ComputePipeline(Description const& desc) noexcept
    : _layout(create_pipeline_layout(desc.bind_group_layouts)) {
  VkShaderModule shader_module = create_shader_module(desc.shader_code);

  VkComputePipelineCreateInfo info = {
      .sType = VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO,
      .stage =
          {
              .sType  = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO,
              .stage  = VK_SHADER_STAGE_COMPUTE_BIT,
              .module = shader_module,
              .pName  = "main",
          },
      .layout             = _layout,
      .basePipelineHandle = VK_NULL_HANDLE,
      .basePipelineIndex  = -1,
  };
  assert_eq(STATE->vk.CreateComputePipelines(
                STATE->device, STATE->pipeline_cache, 1, &info,
                &STATE->vk_cpu_alloc_callbacks, &_pipeline),
            VK_SUCCESS);
  log_debug("Create compute pipeline {}", _pipeline);

  STATE->vk.DestroyShaderModule(STATE->device, shader_module,
                                &STATE->vk_cpu_alloc_callbacks);
  log_debug("Destroyed shader module {}", shader_module);
}

ComputePipeline::~ComputePipeline() noexcept {
  STATE->vk.DestroyPipeline(STATE->device, _pipeline,
                            &STATE->vk_cpu_alloc_callbacks);
  log_debug("Destroyed compute pipeline {}", _pipeline);
  STATE->vk.DestroyPipelineLayout(STATE->device, _layout,
                                  &STATE->vk_cpu_alloc_callbacks);
  log_debug("Destroyed compute pipeline layout {}", _pipeline);
}

} // namespace vulkan_renderer
