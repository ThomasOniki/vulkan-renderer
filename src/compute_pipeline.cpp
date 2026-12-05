#include "vulkan-renderer/compute_pipeline.hpp"
#include "pipelines.hpp"
#include "vulkan-renderer/context.hpp"
#include "yacsl/debug/assert.hpp"
#include <vulkan/vulkan_core.h>

using yacsl::debug::assert_eq;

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

  CONTEXT->vk.DestroyShaderModule(CONTEXT->device, shader_module,
                                  &CONTEXT->vk_cpu_alloc_callbacks);
}

ComputePipeline::~ComputePipeline() noexcept {
  CONTEXT->vk.DestroyPipeline(CONTEXT->device, pipeline_,
                              &CONTEXT->vk_cpu_alloc_callbacks);
  CONTEXT->vk.DestroyPipelineLayout(CONTEXT->device, layout_,
                                    &CONTEXT->vk_cpu_alloc_callbacks);
}

} // namespace vulkan_renderer
