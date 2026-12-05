#include "vulkan-renderer/render_pipeline.hpp"
#include "vulkan-renderer/context.hpp"
#include "vulkan-renderer/vertex_desc.hpp"
#include "yacsl/containers/stack_array.hpp"
#include "yacsl/containers/vector.hpp"
#include "yacsl/debug/assert.hpp"
#include "yacsl/debug/log.hpp"
#include "yacsl/memory/lifetimes.hpp"
#include "yacsl/ranges/slice.hpp"
#include "yacsl/type_aliases.hpp"
#include <vulkan/vulkan_core.h>

using yacsl::u8, yacsl::u32, yacsl::containers::StackArray,
    yacsl::ranges::Slice, yacsl::containers::Vector, yacsl::debug::assert_eq,
    yacsl::debug::log_debug;

namespace vulkan_renderer {

static VkPipelineLayout
create_layout(yacsl::ranges::Slice<VkDescriptorSetLayout const, yacsl::u32>
                  set_layouts) noexcept {
  VkPipelineLayoutCreateInfo info = {
      .sType                  = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO,
      .setLayoutCount         = set_layouts.len(),
      .pSetLayouts            = set_layouts.data(),
      .pushConstantRangeCount = 0,
  };

  VkPipelineLayout layout = nullptr;
  assert_eq(CONTEXT->vk.CreatePipelineLayout(CONTEXT->device, &info,
                                             &CONTEXT->vk_cpu_alloc_callbacks,
                                             &layout),
            VK_SUCCESS);
  log_debug("Created pipeline layout {}", layout);
  return layout;
}

static VkShaderModule create_shader_module(Slice<u8 const> code) noexcept {
  auto u32_code = Vector<u32>((code.len() + 3) / 4 * 4);
  yacsl::memory::copy(code, u32_code.bytes().data());

  VkShaderModuleCreateInfo info = {
      .sType    = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO,
      .codeSize = u32_code.len(),
      .pCode    = u32_code.data(),
  };

  VkShaderModule module = VK_NULL_HANDLE;
  assert_eq(CONTEXT->vk.CreateShaderModule(CONTEXT->device, &info,
                                           &CONTEXT->vk_cpu_alloc_callbacks,
                                           &module),
            VK_SUCCESS);
  log_debug("Created shader module {}", module);

  return module;
}

static VkFormat
vertex_attribute_type_to_vkformat(VertexAttributeType type) noexcept;

RenderPipeline::RenderPipeline(Description const& desc,
                               VkRenderPass       render_pass) noexcept
    : vertex_attributes_(desc.vertex_desc.attributes.len()),
      bind_group_layouts_(desc.bind_group_layouts),
      vertex_stride_(desc.vertex_desc.stride),
      vertex_shader_module_(create_shader_module(desc.vertex_shader_code)),
      fragment_shader_module_(create_shader_module(desc.fragment_shader_code)),
      layout_(create_layout(desc.bind_group_layouts)),
      render_pass_(render_pass) {
  for (auto const index : desc.vertex_desc.attributes.indices()) {
    vertex_attributes_[index] = {
        .location = index,
        .binding  = 0,
        .format   = vertex_attribute_type_to_vkformat(
            desc.vertex_desc.attributes[index].type),
        .offset = desc.vertex_desc.attributes[index].offset,
    };
  }

  if (render_pass != VK_NULL_HANDLE) {
    init();
  }
}

RenderPipeline::~RenderPipeline() noexcept {
  if (layout_ != VK_NULL_HANDLE) {
    if (pipeline_ != VK_NULL_HANDLE) {
      CONTEXT->vk.DestroyPipeline(CONTEXT->device, pipeline_,
                                  &CONTEXT->vk_cpu_alloc_callbacks);
      log_debug("Destroyed pipeline {}", pipeline_);
    }
    CONTEXT->vk.DestroyPipelineLayout(CONTEXT->device, layout_,
                                      &CONTEXT->vk_cpu_alloc_callbacks);
    log_debug("Destroyed pipeline layout {}", layout_);

    CONTEXT->vk.DestroyShaderModule(CONTEXT->device, fragment_shader_module_,
                                    &CONTEXT->vk_cpu_alloc_callbacks);
    CONTEXT->vk.DestroyShaderModule(CONTEXT->device, vertex_shader_module_,
                                    &CONTEXT->vk_cpu_alloc_callbacks);
    log_debug("Destroyed shader modules {} and {}", vertex_shader_module_,
              fragment_shader_module_);
  }
}

void RenderPipeline::update_render_pass(this RenderPipeline& self,
                                        VkRenderPass render_pass) noexcept {
  if (self.render_pass_ != render_pass) {
    VkPipeline const old_pipeline = self.pipeline_;
    self.render_pass_             = render_pass;
    self.init();
    if (old_pipeline != VK_NULL_HANDLE) {
      CONTEXT->vk.DestroyPipeline(CONTEXT->device, old_pipeline,
                                  &CONTEXT->vk_cpu_alloc_callbacks);
      log_debug("Destroyed pipeline {}", old_pipeline);
    }
  }
}

void RenderPipeline::init(this RenderPipeline& self) noexcept {
  auto shader_stages = StackArray<VkPipelineShaderStageCreateInfo, 2>({
      {
          .sType  = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO,
          .stage  = VK_SHADER_STAGE_VERTEX_BIT,
          .module = self.vertex_shader_module_,
          .pName  = "main",
      },
      {
          .sType  = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO,
          .stage  = VK_SHADER_STAGE_FRAGMENT_BIT,
          .module = self.fragment_shader_module_,
          .pName  = "main",
      },
  });
  VkVertexInputBindingDescription vertex_binding = {
      .binding   = 0,
      .stride    = self.vertex_stride_,
      .inputRate = VK_VERTEX_INPUT_RATE_VERTEX,
  };

  VkPipelineVertexInputStateCreateInfo vertex_input = {
      .sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO,
      .vertexBindingDescriptionCount   = 1,
      .pVertexBindingDescriptions      = &vertex_binding,
      .vertexAttributeDescriptionCount = self.vertex_attributes_.len(),
      .pVertexAttributeDescriptions    = self.vertex_attributes_.data(),
  };
  VkPipelineInputAssemblyStateCreateInfo input_assembly = {
      .sType    = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO,
      .topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST,
      .primitiveRestartEnable = VK_FALSE,
  };
  VkPipelineViewportStateCreateInfo viewport = {
      .sType         = VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO,
      .viewportCount = 1,
      .pViewports    = nullptr,
      .scissorCount  = 1,
      .pScissors     = nullptr,
  };
  VkPipelineRasterizationStateCreateInfo rasterization = {
      .sType = VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO,
      .depthClampEnable        = VK_FALSE,
      .rasterizerDiscardEnable = VK_FALSE,
      .polygonMode             = VK_POLYGON_MODE_FILL,
      .cullMode                = VK_CULL_MODE_BACK_BIT,
      .frontFace               = VK_FRONT_FACE_COUNTER_CLOCKWISE,
      .depthBiasEnable         = VK_FALSE,
      .lineWidth               = 1.0,
  };
  VkPipelineMultisampleStateCreateInfo multisample = {
      .sType = VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO,
      .rasterizationSamples  = VK_SAMPLE_COUNT_1_BIT,
      .sampleShadingEnable   = VK_FALSE,
      .alphaToCoverageEnable = VK_FALSE,
      .alphaToOneEnable      = VK_FALSE,
  };
  VkPipelineColorBlendAttachmentState color_blend_attachment = {
      .blendEnable    = VK_FALSE,
      .colorWriteMask = VK_COMPONENT_SWIZZLE_R | VK_COMPONENT_SWIZZLE_G |
                        VK_COMPONENT_SWIZZLE_B | VK_COMPONENT_SWIZZLE_A,
  };
  VkPipelineColorBlendStateCreateInfo color_blend = {
      .sType         = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO,
      .logicOpEnable = VK_FALSE,
      .attachmentCount = 1,
      .pAttachments    = &color_blend_attachment,
  };
  auto dynamic_states                      = StackArray<VkDynamicState, 2>({
      VK_DYNAMIC_STATE_VIEWPORT,
      VK_DYNAMIC_STATE_SCISSOR,
  });
  VkPipelineDynamicStateCreateInfo dynamic = {
      .sType             = VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO,
      .dynamicStateCount = dynamic_states.len(),
      .pDynamicStates    = dynamic_states.data(),
  };
  VkGraphicsPipelineCreateInfo info = {
      .sType               = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO,
      .stageCount          = shader_stages.len(),
      .pStages             = shader_stages.data(),
      .pVertexInputState   = &vertex_input,
      .pInputAssemblyState = &input_assembly,
      .pTessellationState  = nullptr,
      .pViewportState      = &viewport,
      .pRasterizationState = &rasterization,
      .pMultisampleState   = &multisample,
      .pDepthStencilState  = nullptr,
      .pColorBlendState    = &color_blend,
      .pDynamicState       = &dynamic,
      .layout              = self.layout_,
      .renderPass          = self.render_pass_,
      .subpass             = 0,
      .basePipelineHandle  = self.pipeline_,
      .basePipelineIndex   = -1,
  };

  assert_eq(CONTEXT->vk.CreateGraphicsPipelines(
                CONTEXT->device, CONTEXT->pipeline_cache, 1, &info,
                &CONTEXT->vk_cpu_alloc_callbacks, &self.pipeline_),
            VK_SUCCESS);
  log_debug("Created pipeline {} with render pass {}", self.pipeline_,
            self.render_pass_);
}

VkFormat vertex_attribute_type_to_vkformat(VertexAttributeType type) noexcept {
  switch (type) {
  case VertexAttributeType::U8x1:
    return VK_FORMAT_R8_UINT;
  case VertexAttributeType::U8x2:
    return VK_FORMAT_R8G8_UINT;
  case VertexAttributeType::U8x3:
    return VK_FORMAT_R8G8B8_UINT;
  case VertexAttributeType::U8x4:
    return VK_FORMAT_R8G8B8A8_UINT;
  case VertexAttributeType::U16x1:
    return VK_FORMAT_R16_UINT;
  case VertexAttributeType::U16x2:
    return VK_FORMAT_R16G16_UINT;
  case VertexAttributeType::U16x3:
    return VK_FORMAT_R16G16B16_UINT;
  case VertexAttributeType::U16x4:
    return VK_FORMAT_R16G16B16A16_UINT;
  case VertexAttributeType::U32x1:
    return VK_FORMAT_R32_UINT;
  case VertexAttributeType::U32x2:
    return VK_FORMAT_R32G32_UINT;
  case VertexAttributeType::U32x3:
    return VK_FORMAT_R32G32B32_UINT;
  case VertexAttributeType::U32x4:
    return VK_FORMAT_R32G32B32A32_UINT;
  case VertexAttributeType::I8x1:
    return VK_FORMAT_R8_SINT;
  case VertexAttributeType::I8x2:
    return VK_FORMAT_R8G8_SINT;
  case VertexAttributeType::I8x3:
    return VK_FORMAT_R8G8B8_SINT;
  case VertexAttributeType::I8x4:
    return VK_FORMAT_R8G8B8A8_SINT;
  case VertexAttributeType::I16x1:
    return VK_FORMAT_R16_SINT;
  case VertexAttributeType::I16x2:
    return VK_FORMAT_R16G16_SINT;
  case VertexAttributeType::I16x3:
    return VK_FORMAT_R16G16B16_SINT;
  case VertexAttributeType::I16x4:
    return VK_FORMAT_R16G16B16A16_SINT;
  case VertexAttributeType::I32x1:
    return VK_FORMAT_R32_SINT;
  case VertexAttributeType::I32x2:
    return VK_FORMAT_R32G32_SINT;
  case VertexAttributeType::I32x3:
    return VK_FORMAT_R32G32B32_SINT;
  case VertexAttributeType::I32x4:
    return VK_FORMAT_R32G32B32A32_SINT;
  case VertexAttributeType::F16x1:
    return VK_FORMAT_R16_SFLOAT;
  case VertexAttributeType::F16x2:
    return VK_FORMAT_R16G16_SFLOAT;
  case VertexAttributeType::F16x3:
    return VK_FORMAT_R16G16B16_SFLOAT;
  case VertexAttributeType::F16x4:
    return VK_FORMAT_R16G16B16A16_SFLOAT;
  case VertexAttributeType::F32x1:
    return VK_FORMAT_R32_SFLOAT;
  case VertexAttributeType::F32x2:
    return VK_FORMAT_R32G32_SFLOAT;
  case VertexAttributeType::F32x3:
    return VK_FORMAT_R32G32B32_SFLOAT;
  case VertexAttributeType::F32x4:
    return VK_FORMAT_R32G32B32A32_SFLOAT;
  [[unlikely]]
  default:
    return VK_FORMAT_UNDEFINED;
  }
}

} // namespace vulkan_renderer
