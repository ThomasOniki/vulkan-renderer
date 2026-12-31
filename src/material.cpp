#include "vulkan-renderer/material.hpp"

#include <vulkan/vulkan_core.h>

#include "common.hpp"
#include "vulkan-renderer/bind_group.hpp"
#include "vulkan-renderer/state.hpp"
#include "vulkan-renderer/vertex_desc.hpp"
#include "yacsl/containers/stack_array.hpp"
#include "yacsl/containers/vector.hpp"
#include "yacsl/debug/assert.hpp"
#include "yacsl/debug/log.hpp"
#include "yacsl/ranges/integer_range.hpp"
#include "yacsl/ranges/slice.hpp"
#include "yacsl/type_aliases.hpp"

using yacsl::u8, yacsl::u32, yacsl::containers::StackArray,
    yacsl::debug::assert_eq, yacsl::debug::log_debug;

namespace vulkan_renderer {

static VkFormat
vertex_attribute_type_to_vkformat(VertexAttributeType type) noexcept;

Material::Material(Description const& desc, VkRenderPass render_pass) noexcept
    : _vertex_attributes(desc.vertex_desc.attributes.len()),
      _vertex_stride(desc.vertex_desc.stride), _topology(desc.topology),
      _vertex_shader_module(
          create_shader_module(desc.vertex_glsl, VK_SHADER_STAGE_VERTEX_BIT)),
      _fragment_shader_module(create_shader_module(
          desc.fragment_glsl, VK_SHADER_STAGE_FRAGMENT_BIT)),
      _render_pass(render_pass) {
  for (auto const index : desc.vertex_desc.attributes.indices()) {
    _vertex_attributes[index] = {
        .location = index,
        .binding  = 0,
        .format   = vertex_attribute_type_to_vkformat(
            desc.vertex_desc.attributes[index].type),
        .offset = desc.vertex_desc.attributes[index].offset,
    };
  }

  yacsl::containers::Vector32<VkDescriptorSetLayout> set_layouts;
  set_layouts.reserve(desc.bind_groups.len());
  _descriptor_sets.reserve(desc.bind_groups.len());
  for (auto const& group : desc.bind_groups) {
    set_layouts.push(group->_layout);
    _descriptor_sets.push_range(group->_sets);
    _descriptor_set_instance_counts.push(group->_sets.len());
  }

  _layout = create_pipeline_layout(set_layouts.slice());
  log_debug("Created pipeline layout {}", _layout);

  if (render_pass != VK_NULL_HANDLE) {
    init();
  }
}

void Material::update_render_pass(this Material& self,
                                  VkRenderPass   render_pass) noexcept {
  if (self._render_pass != render_pass) {
    VkPipeline old_pipeline = self._pipeline;
    self._render_pass       = render_pass;
    self.init();
    if (old_pipeline != VK_NULL_HANDLE) {
      STATE->vk.DestroyPipeline(STATE->device, old_pipeline,
                                &STATE->vk_cpu_alloc_callbacks);
      log_debug("Destroyed graphics pipeline {}", old_pipeline);
    }
  }
}

void Material::init(this Material& self) noexcept {
  auto shader_stages = StackArray<VkPipelineShaderStageCreateInfo, 2>({
      {
          .sType  = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO,
          .stage  = VK_SHADER_STAGE_VERTEX_BIT,
          .module = self._vertex_shader_module,
          .pName  = "main",
      },
      {
          .sType  = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO,
          .stage  = VK_SHADER_STAGE_FRAGMENT_BIT,
          .module = self._fragment_shader_module,
          .pName  = "main",
      },
  });
  VkVertexInputBindingDescription vertex_binding = {
      .binding   = 0,
      .stride    = self._vertex_stride,
      .inputRate = VK_VERTEX_INPUT_RATE_VERTEX,
  };

  VkPipelineVertexInputStateCreateInfo vertex_input = {
      .sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO,
      .vertexBindingDescriptionCount   = 1,
      .pVertexBindingDescriptions      = &vertex_binding,
      .vertexAttributeDescriptionCount = self._vertex_attributes.len(),
      .pVertexAttributeDescriptions    = self._vertex_attributes.data(),
  };
  VkPipelineInputAssemblyStateCreateInfo input_assembly = {
      .sType    = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO,
      .topology = self._topology,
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
      .layout              = self._layout,
      .renderPass          = self._render_pass,
      .subpass             = 0,
      .basePipelineHandle  = self._pipeline,
      .basePipelineIndex   = -1,
  };

  assert_eq(STATE->vk.CreateGraphicsPipelines(
                STATE->device, STATE->pipeline_cache, 1, &info,
                &STATE->vk_cpu_alloc_callbacks, &self._pipeline),
            VK_SUCCESS);
  log_debug("Created graphics pipeline {} with render pass {}", self._pipeline,
            self._render_pass);
}

void Material::deinit(this Material& self) noexcept {
  if (self._layout != VK_NULL_HANDLE) {
    log_debug("Waiting for queue {}...", STATE->queue);
    assert_eq(STATE->vk.QueueWaitIdle(STATE->queue), VK_SUCCESS);

    if (self._pipeline != VK_NULL_HANDLE) {
      STATE->vk.DestroyPipeline(STATE->device, self._pipeline,
                                &STATE->vk_cpu_alloc_callbacks);
      log_debug("Destroyed graphics pipeline {}", self._pipeline);
    }
    STATE->vk.DestroyPipelineLayout(STATE->device, self._layout,
                                    &STATE->vk_cpu_alloc_callbacks);
    log_debug("Destroyed graphics pipeline layout {}", self._layout);

    STATE->vk.DestroyShaderModule(STATE->device, self._fragment_shader_module,
                                  &STATE->vk_cpu_alloc_callbacks);
    log_debug("Destroyed fragment shader module {}",
              self._fragment_shader_module);
    STATE->vk.DestroyShaderModule(STATE->device, self._vertex_shader_module,
                                  &STATE->vk_cpu_alloc_callbacks);
    log_debug("Destroyed vertex shader module {}",
              self._fragment_shader_module);
  }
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
