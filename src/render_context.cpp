#include "vulkan-renderer/render_context.hpp"

#include "common.hpp"
#include "vulkan-renderer/gpu_buffer.hpp"
#include "vulkan-renderer/material.hpp"
#include "vulkan-renderer/state.hpp"
#include "yacsl/containers/stack_array.hpp"
#include "yacsl/debug/assert.hpp"
#include "yacsl/debug/log.hpp"
#include "yacsl/math/arithmetic.hpp"
#include "yacsl/math/vector.hpp"
#include "yacsl/meta/limits.hpp"

using yacsl::u32, yacsl::math::Vec2, yacsl::containers::StackArray;
using yacsl::debug::assert_eq, yacsl::debug::log_debug,
    yacsl::debug::log_trace1;

namespace vulkan_renderer {

static VkFramebuffer create_framebuffer(VkRenderPass render_pass,
                                        VkImageView  image_view,
                                        Vec2<u32>    size) noexcept {
  VkFramebufferCreateInfo info = {
      .sType           = VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO,
      .renderPass      = render_pass,
      .attachmentCount = 1,
      .pAttachments    = &image_view,
      .width           = size[0],
      .height          = size[1],
      .layers          = 1,
  };
  VkFramebuffer framebuffer = VK_NULL_HANDLE;
  assert_eq(STATE->vk.CreateFramebuffer(STATE->device, &info,
                                        &STATE->vk_cpu_alloc_callbacks,
                                        &framebuffer),
            VK_SUCCESS);
  return framebuffer;
}

static VkRenderPass create_render_pass(VkFormat format) noexcept {
  VkAttachmentDescription attachment = {
      .format         = format,
      .samples        = VK_SAMPLE_COUNT_1_BIT,
      .loadOp         = VK_ATTACHMENT_LOAD_OP_CLEAR,
      .storeOp        = VK_ATTACHMENT_STORE_OP_STORE,
      .stencilLoadOp  = VK_ATTACHMENT_LOAD_OP_DONT_CARE,
      .stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE,
      .initialLayout  = VK_IMAGE_LAYOUT_UNDEFINED,
      .finalLayout    = VK_IMAGE_LAYOUT_PRESENT_SRC_KHR,
  };

  VkAttachmentReference attachment_ref = {
      .attachment = 0,
      .layout     = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
  };
  VkSubpassDescription subpass = {
      .pipelineBindPoint    = VK_PIPELINE_BIND_POINT_GRAPHICS,
      .colorAttachmentCount = 1,
      .pColorAttachments    = &attachment_ref,
  };
  VkSubpassDependency subpass_dep = {
      .srcSubpass    = VK_SUBPASS_EXTERNAL,
      .dstSubpass    = 0,
      .srcStageMask  = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT,
      .dstStageMask  = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT,
      .srcAccessMask = 0,
      .dstAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT,
  };

  VkRenderPassCreateInfo info = {
      .sType           = VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO,
      .attachmentCount = 1,
      .pAttachments    = &attachment,
      .subpassCount    = 1,
      .pSubpasses      = &subpass,
      .dependencyCount = 1,
      .pDependencies   = &subpass_dep,
  };
  VkRenderPass render_pass = VK_NULL_HANDLE;
  assert_eq(STATE->vk.CreateRenderPass(STATE->device, &info,
                                       &STATE->vk_cpu_alloc_callbacks,
                                       &render_pass),
            VK_SUCCESS);

  log_debug("Created render pass {} with format {}", render_pass, format);

  return render_pass;
}

RenderContext::RenderContext(InitInfo info) noexcept
    : _cmd_bufs(info.frames_in_flight),
      _present(yacsl::memory::move(info.present)),
      _update(yacsl::memory::move(info.update)),
      _deinit(yacsl::memory::move(info.deinit)) {
  VkCommandBufferAllocateInfo alloc_info = {
      .sType              = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO,
      .commandPool        = STATE->cmd_pool,
      .level              = VK_COMMAND_BUFFER_LEVEL_PRIMARY,
      .commandBufferCount = _cmd_bufs.len(),
  };
  assert_eq(STATE->vk.AllocateCommandBuffers(STATE->device, &alloc_info,
                                             _cmd_bufs.data()),
            VK_SUCCESS);
  log_debug("Allocated command buffers {}", _cmd_bufs);

  _render_finished_fences.resize(_cmd_bufs.len());
  _render_finished_fences[0] = create_fence(0);
  for (auto& fence : _render_finished_fences.slice().without_prefix(1)) {
    fence = create_fence(VK_FENCE_CREATE_SIGNALED_BIT);
  }

  auto updated_info = _update(UpdateInfo{.frame_index = _frame_index});
  _format           = updated_info.format;
  _size             = updated_info.size;
  _render_pass      = create_render_pass(updated_info.format);

  _image_index              = updated_info.image_index;
  _image_acquired_semaphore = updated_info.image_acquired_semaphore;
  _images.reserve(updated_info.images.len());
  _render_finished_semaphores.reserve(updated_info.images.len());
  for (VkImage image : updated_info.images) {
    VkImageView   view = create_image_view(image, _format);
    VkFramebuffer fbo  = create_framebuffer(_render_pass, view, _size);
    log_debug("Created view {} and framebuffer {} for image {}", view, fbo,
              image);
    _images.push(Image{
        .image       = image,
        .view        = view,
        .framebuffer = fbo,
    });
    _render_finished_semaphores.push(create_semaphore());
  }
}

UniformBuffer RenderContext::create_ubo(this RenderContext const& self,
                                        yacsl::usize size) noexcept {
  auto align = yacsl::math::max(STATE->device_info.buffer_map_flush_align,
                                STATE->device_info.ubo_align);
  auto section_size =
      yacsl::math::round_up_to_multiple(static_cast<VkDeviceSize>(size), align);

  auto [buf, mem] = create_buffer({
      .usage          = VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT,
      .size           = section_size * self._cmd_bufs.len(),
      .mem_type_index = STATE->device_info.mappable_memory_type_index,
  });
  void* mapped    = nullptr;
  assert_eq(
      STATE->vk.MapMemory(STATE->device, mem, 0, VK_WHOLE_SIZE, 0, &mapped),
      VK_SUCCESS);

  return {section_size, buf, mem, mapped};
}

BindGroup
RenderContext::create_bind_group(this RenderContext&           self,
                                 BindGroup::Description const& desc) noexcept {
  return vulkan_renderer::create_bind_group(
      desc, desc.ubos.len() > 0 ? self._cmd_bufs.len() : 1);
}

void RenderContext::write_to(
    this RenderContext const& self, UniformBuffer const& ubo,
    yacsl::ranges::Slice<yacsl::u8 const> data) noexcept {
  yacsl::memory::copy(data, static_cast<yacsl::u8*>(ubo._mapped) +
                                ubo._section_size * self._frame_index);
}

void RenderContext::draw_frame(this RenderContext& self) noexcept {
  STATE->vk.CmdEndRenderPass(self._cmd_bufs[self._frame_index]);
  log_trace1("Ended render pass");

  assert_eq(STATE->vk.EndCommandBuffer(self._cmd_bufs[self._frame_index]),
            VK_SUCCESS);
  log_trace1("Ended recording {}", self._cmd_bufs[self._frame_index]);

  VkPipelineStageFlags stage_mask =
      VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
  VkSubmitInfo submit_info = {
      .sType                = VK_STRUCTURE_TYPE_SUBMIT_INFO,
      .waitSemaphoreCount   = 1,
      .pWaitSemaphores      = &self._image_acquired_semaphore,
      .pWaitDstStageMask    = &stage_mask,
      .commandBufferCount   = 1,
      .pCommandBuffers      = &self._cmd_bufs[self._frame_index],
      .signalSemaphoreCount = 1,
      .pSignalSemaphores = &self._render_finished_semaphores[self._image_index],
  };
  assert_eq(
      STATE->vk.QueueSubmit(STATE->queue, 1, &submit_info,
                            self._render_finished_fences[self._frame_index]),
      VK_SUCCESS);
  log_trace1("Submitted {} with wait semphore {}, signal semaphore {}",
             self._cmd_bufs[self._frame_index], submit_info.pWaitSemaphores[0],
             submit_info.pSignalSemaphores[0]);

  self._present({
      .wait_semaphore = self._render_finished_semaphores[self._image_index],
      .image_index    = self._image_index,
  });

  log_trace1("Presented frame #{}", self._frame_index);

  self._frame_index = (self._frame_index + 1) % self._cmd_bufs.len();

  assert_eq(
      STATE->vk.WaitForFences(STATE->device, 1,
                              &self._render_finished_fences[self._frame_index],
                              VK_FALSE, yacsl::meta::Limits<yacsl::u64>::MAX),
      VK_SUCCESS);
  assert_eq(
      STATE->vk.ResetFences(STATE->device, 1,
                            &self._render_finished_fences[self._frame_index]),
      VK_SUCCESS);

  log_trace1("Waited for fence #{} ({})", self._frame_index,
             self._render_finished_fences[self._frame_index]);

  UpdatedInfo update_info = self._update({
      .frame_index = self._frame_index,
  });

  self._image_index              = update_info.image_index;
  self._image_acquired_semaphore = update_info.image_acquired_semaphore;

  if (self._images.len() != update_info.images.len()) {
    self._images.resize(update_info.images.len());
  } else {
    bool images_eq = true;
    for (u32 i = 0; i < self._images.len(); ++i) {
      if (self._images[i].image != update_info.images[i]) {
        images_eq = false;
        break;
      }
    }
    if (images_eq) {
      return;
    }
  }

  self._size = update_info.size;

  if (self._format != update_info.format) {
    self._format = update_info.format;

    if (self._render_pass != VK_NULL_HANDLE) {
      STATE->vk.DestroyRenderPass(STATE->device, self._render_pass,
                                  &STATE->vk_cpu_alloc_callbacks);
      log_debug("Destroyed render pass {}", self._render_pass);
    }
    self._render_pass = create_render_pass(self._format);
  }

  for (Image image : self._images) {
    STATE->vk.DestroyFramebuffer(STATE->device, image.framebuffer,
                                 &STATE->vk_cpu_alloc_callbacks);
    STATE->vk.DestroyImageView(STATE->device, image.view,
                               &STATE->vk_cpu_alloc_callbacks);
    log_debug("Destroyed framebuffer {} and image view {}", image.framebuffer,
              image.view);
  }
  self._images.clear();

  for (VkImage image : update_info.images) {
    VkImageView   view = create_image_view(image, self._format);
    VkFramebuffer fbo =
        create_framebuffer(self._render_pass, view, update_info.size);
    log_debug("Created view {} and framebuffer {} for image {}", view, fbo,
              image);
    self._images.push(Image{
        .image       = image,
        .view        = view,
        .framebuffer = fbo,
    });
  }

  while (self._render_finished_semaphores.len() < update_info.images.len()) {
    self._render_finished_semaphores.push(create_semaphore());
  }
  while (self._render_finished_semaphores.len() > update_info.images.len()) {
    STATE->vk.DestroySemaphore(STATE->device,
                               self._render_finished_semaphores.pop(),
                               &STATE->vk_cpu_alloc_callbacks);
  }
}

void RenderContext::clear(
    this RenderContext&                                 self,
    yacsl::image::Color<yacsl::image::Format::RGBA_F32> color) noexcept {
  VkCommandBufferBeginInfo begin_info = {
      .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO,
  };
  assert_eq(STATE->vk.BeginCommandBuffer(self._cmd_bufs[self._frame_index],
                                         &begin_info),
            VK_SUCCESS);
  log_trace1("Began recording {}", self._cmd_bufs[self._frame_index]);

  VkClearValue clear_value = {
      .color = {.float32 = {color.r, color.g, color.b, color.a}},
  };

  VkRenderPassBeginInfo pass_info = {
      .sType       = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO,
      .renderPass  = self._render_pass,
      .framebuffer = self._images[self._image_index].framebuffer,
      .renderArea =
          {
              .offset = {.x = 0, .y = 0},
              .extent = {.width = self._size[0], .height = self._size[1]},
          },
      .clearValueCount = 1,
      .pClearValues    = &clear_value,
  };

  STATE->vk.CmdBeginRenderPass(self._cmd_bufs[self._frame_index], &pass_info,
                               VK_SUBPASS_CONTENTS_INLINE);
  log_trace1("Began render pass {} with framebuffer {}", self._render_pass,
             pass_info.framebuffer);

  VkViewport viewport = {
      .x        = 0,
      .y        = 0,
      .width    = static_cast<float>(self._size[0]),
      .height   = static_cast<float>(self._size[1]),
      .minDepth = 0,
      .maxDepth = 1,
  };
  STATE->vk.CmdSetViewport(self._cmd_bufs[self._frame_index], 0, 1, &viewport);

  VkRect2D scissor = {
      .offset = {.x = 0, .y = 0},
      .extent = {.width = self._size[0], .height = self._size[1]},
  };
  STATE->vk.CmdSetScissor(self._cmd_bufs[self._frame_index], 0, 1, &scissor);
}

void RenderContext::bind(this RenderContext const& self,
                         Material&                 material) noexcept {
  material.update_render_pass(self._render_pass);

  yacsl::containers::Vector32<VkDescriptorSet> sets;
  yacsl::u32                                   set_index = 0;

  if (material._descriptor_sets.len() > 0) {
    for (yacsl::u32 count : material._descriptor_set_instance_counts) {
      if (count == 1) {
        sets.push(material._descriptor_sets[set_index]);
      } else {
        yacsl::debug::assert_eq_unchecked(
            count, self._cmd_bufs.len(),
            "Tried to bind material that references a BindGroup created "
            "with another DrawContext!");
        sets.push(material._descriptor_sets[set_index + self._frame_index]);
      }
      set_index += count;
    }
    STATE->vk.CmdBindDescriptorSets(
        self._cmd_bufs[self._frame_index], VK_PIPELINE_BIND_POINT_GRAPHICS,
        material._layout, 0, sets.len(), sets.data(), 0, nullptr);
    log_trace1("Bound descriptor sets {}", sets);
  }

  STATE->vk.CmdBindPipeline(self._cmd_bufs[self._frame_index],
                            VK_PIPELINE_BIND_POINT_GRAPHICS,
                            material._pipeline);
  log_trace1("Bound graphics pipeline {}", material._pipeline);
}

void RenderContext::bind_index_buffer(
    this RenderContext const& self, GPUBuffer const& buffer,
    yacsl::ranges::IntegerRange<yacsl::u64> range, VkIndexType type) noexcept {
  STATE->vk.CmdBindIndexBuffer(self._cmd_bufs[self._frame_index],
                               buffer._buffer, range.begin(), type);
  log_trace1("Bound bytes [{}, {}) of index buffer {}", *range.begin(),
             *range.end(), buffer._buffer);
}

void RenderContext::bind_vertex_buffer(
    this RenderContext const& self, GPUBuffer const& buffer,
    yacsl::ranges::IntegerRange<yacsl::u64> range) noexcept {
  StackArray<VkBuffer, 1>     handles = {buffer._buffer};
  StackArray<VkDeviceSize, 1> offsets = {range.begin()};
  STATE->vk.CmdBindVertexBuffers(self._cmd_bufs[self._frame_index], 0,
                                 handles.len(), handles.data(), offsets.data());
  log_trace1("Bound bytes [{}, {}) of vertex buffer {}", *range.begin(),
             *range.end(), buffer._buffer);
}

void RenderContext::draw(this RenderContext const& self, Draw draw) noexcept {
  STATE->vk.CmdDraw(self._cmd_bufs[self._frame_index], draw.vertices.len(),
                    draw.instances.len(), draw.vertices.begin(),
                    draw.instances.begin());
  log_trace1("Drew with vertices [{}, {}), instances [{}, {})",
             *draw.vertices.begin(), *draw.vertices.end(),
             *draw.instances.begin(), *draw.instances.end());
}

void RenderContext::draw_indexed(this RenderContext const& self,
                                 IndexedDraw               draw) noexcept {
  STATE->vk.CmdDrawIndexed(self._cmd_bufs[self._frame_index],
                           draw.indices.len(), draw.instances.len(),
                           draw.indices.begin(), draw.vbo_offset,
                           draw.instances.begin());
  log_trace1(
      "Drew indexed with indices [{}, {}), instances [{}, {}), VBO offset {}",
      *draw.indices.begin(), *draw.indices.end(), *draw.instances.begin(),
      *draw.instances.end(), draw.vbo_offset);
}

void RenderContext::draw_indexed_indirect(
    this RenderContext const& self, GPUBuffer const& indirect_buffer,
    yacsl::ranges::IntegerRange<yacsl::u32> draws, yacsl::u32 stride) noexcept {
  STATE->vk.CmdDrawIndexedIndirect(self._cmd_bufs[self._frame_index],
                                   indirect_buffer._buffer, draws.begin(),
                                   draws.len(), stride);
  log_trace1("Drew indexed with indirect buffer {}, draws [{}, {}), stride {}",
             indirect_buffer._buffer, *draws.begin(), *draws.end(), stride);
}

void RenderContext::deinit(this RenderContext& self) noexcept {
  if (self._render_pass != VK_NULL_HANDLE) {
    log_debug("Waiting for queue {}...", STATE->queue);
    assert_eq(STATE->vk.QueueWaitIdle(STATE->queue), VK_SUCCESS);

    for (VkSemaphore semaphore : self._render_finished_semaphores) {
      STATE->vk.DestroySemaphore(STATE->device, semaphore,
                                 &STATE->vk_cpu_alloc_callbacks);
    }

    for (auto image : self._images) {
      STATE->vk.DestroyImageView(STATE->device, image.view,
                                 &STATE->vk_cpu_alloc_callbacks);
      STATE->vk.DestroyFramebuffer(STATE->device, image.framebuffer,
                                   &STATE->vk_cpu_alloc_callbacks);
    }

    STATE->vk.DestroyRenderPass(STATE->device, self._render_pass,
                                &STATE->vk_cpu_alloc_callbacks);
    log_debug("Destroyed render pass {}", self._render_pass);

    STATE->vk.FreeCommandBuffers(STATE->device, STATE->cmd_pool,
                                 self._cmd_bufs.len(), self._cmd_bufs.data());
    log_debug("Freed command buffers {}", self._cmd_bufs);

    for (VkFence fence : self._render_finished_fences) {
      STATE->vk.DestroyFence(STATE->device, fence,
                             &STATE->vk_cpu_alloc_callbacks);
    }

    self._deinit();
  }
}

} // namespace vulkan_renderer
