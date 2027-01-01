#include <vulkan/vulkan_core.h>

#include "common.hpp"
#include "vulkan-renderer/gpu_buffer.hpp"
#include "vulkan-renderer/material.hpp"
#include "vulkan-renderer/render_context.hpp"
#include "vulkan-renderer/scene.hpp"
#include "vulkan-renderer/state.hpp"
#include "yacsl/containers/hash_map.hpp"
#include "yacsl/containers/result.hpp"
#include "yacsl/containers/vector.hpp"
#include "yacsl/debug/log.hpp"
#include "yacsl/memory/arena.hpp"
#include "yacsl/memory/lifetimes.hpp"
#include "yacsl/ranges/integer_range.hpp"
#include "yacsl/ranges/slice.hpp"
#include "yacsl/type_aliases.hpp"

namespace vulkan_renderer {

using yacsl::u8, yacsl::u32, yacsl::u64, yacsl::usize;
using yacsl::containers::HashMap, yacsl::containers::Vector,
    yacsl::containers::Vector32, yacsl::containers::StackArray;
using yacsl::debug::log_trace1, yacsl::debug::log_debug,
    yacsl::debug::assert_eq;

namespace {
struct Key {
  Material  material;
  IndexType index_type = IndexType::U16;

  constexpr bool operator==(this Key const&, Key const&) = default;
};

struct Hash {
  constexpr usize operator()(this Hash const& /*self*/,
                             Key const& key) noexcept {
    return static_cast<u32>(key.index_type) * 123 ^
           key.material.vertex_attribute_types.len() * 789;
  }
};
} // namespace

static void create_pipeline(Scene::DrawCall* draw_call) noexcept {
  auto shader_stages = StackArray<VkPipelineShaderStageCreateInfo, 2>({
      {
          .sType  = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO,
          .stage  = VK_SHADER_STAGE_VERTEX_BIT,
          .module = draw_call->vertex_shader_module,
          .pName  = "main",
      },
      {
          .sType  = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO,
          .stage  = VK_SHADER_STAGE_FRAGMENT_BIT,
          .module = draw_call->fragment_shader_module,
          .pName  = "main",
      },
  });
  VkVertexInputBindingDescription vertex_binding = {
      .binding   = 0,
      .stride    = draw_call->vertex_stride,
      .inputRate = VK_VERTEX_INPUT_RATE_VERTEX,
  };

  VkPipelineVertexInputStateCreateInfo vertex_input = {
      .sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO,
      .vertexBindingDescriptionCount   = 1,
      .pVertexBindingDescriptions      = &vertex_binding,
      .vertexAttributeDescriptionCount = draw_call->vertex_attributes.len(),
      .pVertexAttributeDescriptions    = draw_call->vertex_attributes.data(),
  };
  VkPipelineInputAssemblyStateCreateInfo input_assembly = {
      .sType    = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO,
      .topology = draw_call->topology,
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
      .layout              = draw_call->layout,
      .renderPass          = draw_call->render_pass,
      .subpass             = 0,
      .basePipelineHandle  = draw_call->pipeline,
      .basePipelineIndex   = -1,
  };

  assert_eq(STATE->vk.CreateGraphicsPipelines(
                STATE->device, STATE->pipeline_cache, 1, &info,
                &STATE->vk_cpu_alloc_callbacks, &draw_call->pipeline),
            VK_SUCCESS);
  log_debug("Created graphics pipeline {} with render pass {}",
            draw_call->pipeline, draw_call->render_pass);
}

static void update_render_pass(Scene::DrawCall* draw_call,
                               VkRenderPass     render_pass) noexcept {
  if (draw_call->render_pass != render_pass) {
    VkPipeline old_pipeline = draw_call->pipeline;
    draw_call->render_pass  = render_pass;
    create_pipeline(draw_call);
    if (old_pipeline != VK_NULL_HANDLE) {
      STATE->vk.DestroyPipeline(STATE->device, old_pipeline,
                                &STATE->vk_cpu_alloc_callbacks);
      log_debug("Destroyed graphics pipeline {}", old_pipeline);
    }
  }
}

static VkFormat vertex_attribute_type_to_vkformat(DataType type) noexcept {
  switch (type) {
  case DataType::U8x1:
    return VK_FORMAT_R8_UINT;
  case DataType::U8x2:
    return VK_FORMAT_R8G8_UINT;
  case DataType::U8x3:
    return VK_FORMAT_R8G8B8_UINT;
  case DataType::U8x4:
    return VK_FORMAT_R8G8B8A8_UINT;
  case DataType::U16x1:
    return VK_FORMAT_R16_UINT;
  case DataType::U16x2:
    return VK_FORMAT_R16G16_UINT;
  case DataType::U16x3:
    return VK_FORMAT_R16G16B16_UINT;
  case DataType::U16x4:
    return VK_FORMAT_R16G16B16A16_UINT;
  case DataType::U32x1:
    return VK_FORMAT_R32_UINT;
  case DataType::U32x2:
    return VK_FORMAT_R32G32_UINT;
  case DataType::U32x3:
    return VK_FORMAT_R32G32B32_UINT;
  case DataType::U32x4:
    return VK_FORMAT_R32G32B32A32_UINT;
  case DataType::I8x1:
    return VK_FORMAT_R8_SINT;
  case DataType::I8x2:
    return VK_FORMAT_R8G8_SINT;
  case DataType::I8x3:
    return VK_FORMAT_R8G8B8_SINT;
  case DataType::I8x4:
    return VK_FORMAT_R8G8B8A8_SINT;
  case DataType::I16x1:
    return VK_FORMAT_R16_SINT;
  case DataType::I16x2:
    return VK_FORMAT_R16G16_SINT;
  case DataType::I16x3:
    return VK_FORMAT_R16G16B16_SINT;
  case DataType::I16x4:
    return VK_FORMAT_R16G16B16A16_SINT;
  case DataType::I32x1:
    return VK_FORMAT_R32_SINT;
  case DataType::I32x2:
    return VK_FORMAT_R32G32_SINT;
  case DataType::I32x3:
    return VK_FORMAT_R32G32B32_SINT;
  case DataType::I32x4:
    return VK_FORMAT_R32G32B32A32_SINT;
  case DataType::F16x1:
    return VK_FORMAT_R16_SFLOAT;
  case DataType::F16x2:
    return VK_FORMAT_R16G16_SFLOAT;
  case DataType::F16x3:
    return VK_FORMAT_R16G16B16_SFLOAT;
  case DataType::F16x4:
    return VK_FORMAT_R16G16B16A16_SFLOAT;
  case DataType::F32x1:
    return VK_FORMAT_R32_SFLOAT;
  case DataType::F32x2:
    return VK_FORMAT_R32G32_SFLOAT;
  case DataType::F32x3:
    return VK_FORMAT_R32G32B32_SFLOAT;
  case DataType::F32x4:
    return VK_FORMAT_R32G32B32A32_SFLOAT;
  [[unlikely]]
  default:
    return VK_FORMAT_UNDEFINED;
  }
}

Scene SceneBuilder::build(this SceneBuilder const& self,
                          RenderContext const&     ctx) noexcept {
  Vector<u8>                             vertices;
  Vector<u8>                             indices;
  Vector32<VkDrawIndexedIndirectCommand> indirect_commands;
  Vector<Scene::DrawCall, 16>            draw_calls;

  auto index_map =
      HashMap<Key, Vector<usize>, 8, yacsl::memory::MainArenaAllocator, Hash>(
          8);

  for (usize const obj_index : self._objects.indices()) {
    auto inserted = index_map.try_insert(
        Key{
            .material   = self._objects[obj_index].material,
            .index_type = self._objects[obj_index].ibo.type,
        },
        1ZU, obj_index);
    if (inserted.is_error()) {
      inserted.error_unchecked().push(obj_index);
    }
  }

  for (auto const& [key, mapped_indices] : index_map) {
    Scene::DrawCall draw_call = {
        .vertex_attributes =
            Vector32<VkVertexInputAttributeDescription>{
                key.material.vertex_attribute_types.len()},
        .vertex_stride        = 0,
        .topology             = key.material.topology,
        .vertex_shader_module = create_shader_module(
            key.material.vertex_glsl.view(), VK_SHADER_STAGE_VERTEX_BIT),
        .fragment_shader_module = create_shader_module(
            key.material.fragment_glsl.view(), VK_SHADER_STAGE_FRAGMENT_BIT),
        .render_pass = ctx._render_pass,
        .index_type  = key.index_type == IndexType::U16 ? VK_INDEX_TYPE_UINT16
                                                        : VK_INDEX_TYPE_UINT32,
        .indirect_draw_range =
            {
                indirect_commands.len(),
                indirect_commands.len() +
                    static_cast<u32>(mapped_indices.len()),
            },
    };

    for (auto const index : key.material.vertex_attribute_types.indices()) {
      draw_call.vertex_attributes[index] = {
          .location = index,
          .binding  = 0,
          .format   = vertex_attribute_type_to_vkformat(
              key.material.vertex_attribute_types[index]),
          .offset = draw_call.vertex_stride,
      };
      draw_call.vertex_stride +=
          static_cast<yacsl::u32>(key.material.vertex_attribute_types[index]) &
          0B11111;
    }

    yacsl::containers::Vector32<VkDescriptorSetLayout> set_layouts;
    set_layouts.reserve(key.material.bind_groups.len());
    Vector32<u32> _descriptor_set_instance_counts;
    draw_call.descriptor_sets.reserve(key.material.bind_groups.len());
    for (auto const& group : key.material.bind_groups) {
      set_layouts.push(group->_layout);
      draw_call.descriptor_sets.push_range(group->_sets);
      draw_call.descriptor_set_instance_counts.push(group->_sets.len());
    }

    draw_call.layout = create_pipeline_layout(set_layouts.slice());
    log_debug("Created pipeline layout {}", draw_call.layout);

    create_pipeline(&draw_call);

    draw_calls.push(draw_call);
    for (auto const index : mapped_indices) {
      u32         stride = draw_call.vertex_stride;
      auto const& object = self._objects[index];
      vertices.resize((vertices.len() + stride - 1) -
                      (vertices.len() + stride - 1) % stride);

      auto index_size = static_cast<u32>(object.ibo.type);
      indirect_commands.push({
          .indexCount    = static_cast<u32>(object.ibo.index_count),
          .instanceCount = 1,
          .firstIndex    = static_cast<u32>(indices.len() / index_size),
          .vertexOffset  = static_cast<yacsl::i32>(vertices.len() / stride),
          .firstInstance = 0,
      });

      u8* dst = vertices.grow(stride * object.vbo.vertex_count).data();

      for (auto const& attrib_idx : object.vbo.attributes.indices()) {
        usize attrib_size =
            static_cast<u32>(
                object.material.vertex_attribute_types[attrib_idx]) &
            0B11111;
        auto attrib = object.vbo.attributes[attrib_idx];
        for (usize i = 0; i < object.vbo.vertex_count; ++i) {
          yacsl::memory::copy({attrib.data + attrib.stride * i, attrib_size},
                              dst + stride * i);
        }
        dst += attrib_size;
      }

      dst = indices
                .grow(static_cast<usize>(object.ibo.type) *
                      object.ibo.index_count)
                .data();
      for (usize i = 0; i < object.ibo.index_count; ++i) {
        yacsl::memory::copy({object.ibo.data.data + i * object.ibo.data.stride,
                             static_cast<usize>(object.ibo.type)},
                            dst + i * static_cast<usize>(object.ibo.type));
      }
    }
  }

  Scene scene;
  scene._vertex_buffer =
      GPUBuffer(vertices.bytes(), VK_BUFFER_USAGE_VERTEX_BUFFER_BIT);
  scene._index_buffer =
      GPUBuffer(indices.bytes(), VK_BUFFER_USAGE_INDEX_BUFFER_BIT);
  scene._indirect_buffer = GPUBuffer(
      {indirect_commands.bytes().data(), indirect_commands.bytes().len()},
      VK_BUFFER_USAGE_INDIRECT_BUFFER_BIT);
  scene._draw_calls = yacsl::memory::move(draw_calls);
  return scene;
}

void RenderContext::render_scene(this RenderContext const& self,
                                 Scene const&              scene) noexcept {
  VkIndexType index_type = VK_INDEX_TYPE_MAX_ENUM;

  VkCommandBuffer cmd_buf = self._cmd_bufs[self._frame_index];

  VkDeviceSize vbo_offset = 0;
  STATE->vk.CmdBindVertexBuffers(cmd_buf, 0, 1, &scene._vertex_buffer._buffer,
                                 &vbo_offset);

  log_trace1("Bound vertex buffer {}", scene._vertex_buffer._buffer);

  for (auto& draw_call : scene._draw_calls) {
    if (index_type != draw_call.index_type) {
      index_type = draw_call.index_type;
      STATE->vk.CmdBindIndexBuffer(cmd_buf, scene._index_buffer._buffer, 0,
                                   index_type);
      log_trace1("Bound index buffer {} with type {}",
                 scene._index_buffer._buffer, index_type);

      update_render_pass(&draw_call, self._render_pass);

      yacsl::containers::Vector32<VkDescriptorSet> sets;
      yacsl::u32                                   set_index = 0;

      if (draw_call.descriptor_sets.len() > 0) {
        for (yacsl::u32 count : draw_call.descriptor_set_instance_counts) {
          if (count == 1) {
            sets.push(draw_call.descriptor_sets[set_index]);
          } else {
            yacsl::debug::assert_eq_unchecked(
                count, self._cmd_bufs.len(),
                "Tried to bind material that references a BindGroup created "
                "with another DrawContext!");
            sets.push(draw_call.descriptor_sets[set_index + self._frame_index]);
          }
          set_index += count;
        }
        STATE->vk.CmdBindDescriptorSets(
            self._cmd_bufs[self._frame_index], VK_PIPELINE_BIND_POINT_GRAPHICS,
            draw_call.layout, 0, sets.len(), sets.data(), 0, nullptr);
        log_trace1("Bound descriptor sets {}", sets);
      }

      STATE->vk.CmdBindPipeline(self._cmd_bufs[self._frame_index],
                                VK_PIPELINE_BIND_POINT_GRAPHICS,
                                draw_call.pipeline);
      log_trace1("Bound graphics pipeline {}", draw_call.pipeline);

      STATE->vk.CmdDrawIndexedIndirect(cmd_buf, scene._indirect_buffer._buffer,
                                       0, 1,
                                       sizeof(VkDrawIndexedIndirectCommand));
    }
  }
}

Scene::~Scene() noexcept {
  for (auto& draw_call : _draw_calls) {
    if (draw_call.layout != VK_NULL_HANDLE) {
      log_debug("Waiting for queue {}...", STATE->queue);
      assert_eq(STATE->vk.QueueWaitIdle(STATE->queue), VK_SUCCESS);

      if (draw_call.pipeline != VK_NULL_HANDLE) {
        STATE->vk.DestroyPipeline(STATE->device, draw_call.pipeline,
                                  &STATE->vk_cpu_alloc_callbacks);
        log_debug("Destroyed graphics pipeline {}", draw_call.pipeline);
      }
      STATE->vk.DestroyPipelineLayout(STATE->device, draw_call.layout,
                                      &STATE->vk_cpu_alloc_callbacks);
      log_debug("Destroyed graphics pipeline layout {}", draw_call.layout);

      STATE->vk.DestroyShaderModule(STATE->device,
                                    draw_call.fragment_shader_module,
                                    &STATE->vk_cpu_alloc_callbacks);
      log_debug("Destroyed fragment shader module {}",
                draw_call.fragment_shader_module);
      STATE->vk.DestroyShaderModule(STATE->device,
                                    draw_call.vertex_shader_module,
                                    &STATE->vk_cpu_alloc_callbacks);
      log_debug("Destroyed vertex shader module {}",
                draw_call.fragment_shader_module);
    }
  }
}

} // namespace vulkan_renderer
