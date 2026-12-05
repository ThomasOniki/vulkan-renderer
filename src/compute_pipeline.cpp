#include "vulkan-renderer/compute_pipeline.hpp"
#include "pipelines.hpp"
#include "vulkan-renderer/context.hpp"
#include "yacsl/debug/assert.hpp"
#include "yacsl/debug/log.hpp"
#include <vulkan/vulkan_core.h>

using yacsl::debug::assert_eq, yacsl::debug::log_debug;

namespace vulkan_renderer {

ComputePipeline::ComputePipeline(Description const& desc) noexcept
    : layout_(create_pipeline_layout(desc.bind_group_layouts)) {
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
      .layout             = layout_,
      .basePipelineHandle = VK_NULL_HANDLE,
      .basePipelineIndex  = -1,
  };
  assert_eq(CONTEXT->vk.CreateComputePipelines(
                CONTEXT->device, CONTEXT->pipeline_cache, 1, &info,
                &CONTEXT->vk_cpu_alloc_callbacks, &pipeline_),
            VK_SUCCESS);
  log_debug("Create compute pipeline {}", pipeline_);

  CONTEXT->vk.DestroyShaderModule(CONTEXT->device, shader_module,
                                  &CONTEXT->vk_cpu_alloc_callbacks);
  log_debug("Destroyed shader module {}", shader_module);
}

ComputePipeline::~ComputePipeline() noexcept {
  CONTEXT->vk.DestroyPipeline(CONTEXT->device, pipeline_,
                              &CONTEXT->vk_cpu_alloc_callbacks);
  log_debug("Destroyed compute pipeline {}", pipeline_);
  CONTEXT->vk.DestroyPipelineLayout(CONTEXT->device, layout_,
                                    &CONTEXT->vk_cpu_alloc_callbacks);
  log_debug("Destroyed compute pipeline layout {}", pipeline_);
}

} // namespace vulkan_renderer
