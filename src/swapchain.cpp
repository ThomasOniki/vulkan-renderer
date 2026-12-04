#include "vulkan-renderer/swapchain.hpp"
#include "vulkan-renderer/cmd_encoder.hpp"
#include "vulkan-renderer/context.hpp"
#include "vulkan-renderer/window.hpp"
#include "yacsl/containers/vector.hpp"
#include "yacsl/debug/assert.hpp"
#include "yacsl/debug/log.hpp"
#include "yacsl/debug/panic.hpp"
#include "yacsl/math/matrix.hpp"
#include "yacsl/memory/arena.hpp"
#include "yacsl/meta/limits.hpp"
#include "yacsl/type_aliases.hpp"
#include <vulkan/vulkan_core.h>

using yacsl::u32, yacsl::u64, yacsl::containers::Vector;
using yacsl::debug::assert_eq, yacsl::debug::panic, yacsl::debug::log_debug;
using yacsl::memory::MainArenaAllocator;

namespace vulkan_renderer {

void Swapchain::pick_format(this Swapchain& self) noexcept {
  u32 count = 0;
  assert_eq(CONTEXT->vk.GetPhysicalDeviceSurfaceFormatsKHR(
                CONTEXT->physical_device, self.surface_, &count, nullptr),
            VK_SUCCESS);
  auto formats = Vector<VkSurfaceFormatKHR>(count);
  assert_eq(
      CONTEXT->vk.GetPhysicalDeviceSurfaceFormatsKHR(
          CONTEXT->physical_device, self.surface_, &count, formats.data()),
      VK_SUCCESS);
  for (auto format : formats) {
    if (format.format == VK_FORMAT_B8G8R8A8_SRGB &&
        format.colorSpace == VK_COLOR_SPACE_SRGB_NONLINEAR_KHR) {
      self.format_ = format.format;
      return;
    }
  }
  panic("No supported surface format found!");
}

void Swapchain::pick_present_mode(this Swapchain& self) noexcept {
  u32 count = 0;
  assert_eq(CONTEXT->vk.GetPhysicalDeviceSurfacePresentModesKHR(
                CONTEXT->physical_device, self.surface_, &count, nullptr),
            VK_SUCCESS);
  auto modes = Vector<VkPresentModeKHR>(count);
  assert_eq(CONTEXT->vk.GetPhysicalDeviceSurfacePresentModesKHR(
                CONTEXT->physical_device, self.surface_, &count, modes.data()),
            VK_SUCCESS);
  for (auto mode : modes) {
    if (mode == VK_PRESENT_MODE_MAILBOX_KHR) {
      self.present_mode_ = mode;
      return;
    }
  }
}

void Swapchain::create_render_pass(this Swapchain& self) noexcept {
  VkAttachmentDescription attachment = {
      .format         = self.format_,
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
  assert_eq(CONTEXT->vk.CreateRenderPass(CONTEXT->device, &info,
                                         &CONTEXT->vk_cpu_alloc_callbacks,
                                         &self.render_pass_),
            VK_SUCCESS);

  log_debug("Created render pass {} with format {}", self.render_pass_,
            self.format_);
}

static VkImageView create_image_view(VkImage image, VkFormat format) noexcept {
  VkImageViewCreateInfo info = {
      .sType    = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO,
      .image    = image,
      .viewType = VK_IMAGE_VIEW_TYPE_2D,
      .format   = format,
      .subresourceRange =
          {
              .aspectMask = VK_IMAGE_ASPECT_COLOR_BIT,
              .levelCount = 1,
              .layerCount = 1,
          },
  };
  VkImageView image_view = VK_NULL_HANDLE;
  assert_eq(CONTEXT->vk.CreateImageView(CONTEXT->device, &info,
                                        &CONTEXT->vk_cpu_alloc_callbacks,
                                        &image_view),
            VK_SUCCESS);
  return image_view;
}

static VkFramebuffer create_framebuffer(VkRenderPass           render_pass,
                                        VkImageView            image_view,
                                        yacsl::math::Vec2<u32> size) noexcept {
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
  assert_eq(CONTEXT->vk.CreateFramebuffer(CONTEXT->device, &info,
                                          &CONTEXT->vk_cpu_alloc_callbacks,
                                          &framebuffer),
            VK_SUCCESS);
  return framebuffer;
}

void Swapchain::create_swapchain(this Swapchain& self) noexcept {
  VkSurfaceCapabilitiesKHR capabilities;
  CONTEXT->vk.GetPhysicalDeviceSurfaceCapabilitiesKHR(
      CONTEXT->physical_device, self.surface_, &capabilities);

  VkSwapchainCreateInfoKHR info = {
      .sType         = VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR,
      .surface       = self.surface_,
      .minImageCount = capabilities.minImageCount,
      .imageFormat   = self.format_,
      .imageExtent =
          {
              .width  = self.fb_size_[0],
              .height = self.fb_size_[1],
          },
      .imageArrayLayers = 1,
      .imageUsage       = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT,
      .preTransform     = capabilities.currentTransform,
      .compositeAlpha   = VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR,
      .presentMode      = self.present_mode_,
  };
  yacsl::debug::assert_eq(
      CONTEXT->vk.CreateSwapchainKHR(CONTEXT->device, &info,
                                     &CONTEXT->vk_cpu_alloc_callbacks,
                                     &self.swapchain_),
      VK_SUCCESS);

  log_debug("Created swapchain {}", self.swapchain_);

  u32 image_count = 0;
  assert_eq(CONTEXT->vk.GetSwapchainImagesKHR(CONTEXT->device, self.swapchain_,
                                              &image_count, nullptr),
            VK_SUCCESS);
  auto images = Vector<VkImage, 4>(image_count);

  assert_eq(CONTEXT->vk.GetSwapchainImagesKHR(CONTEXT->device, self.swapchain_,
                                              &image_count, images.data()),
            VK_SUCCESS);

  self.image_views_.resize(image_count);
  self.framebuffers_.resize(image_count);
  for (u32 i = 0; i < image_count; ++i) {
    self.image_views_[i]  = create_image_view(images[i], self.format_);
    self.framebuffers_[i] = create_framebuffer(
        self.render_pass_, self.image_views_[i], self.fb_size_);
  }
}

static VkSemaphore create_semaphore() noexcept {
  VkSemaphoreCreateInfo info = {
      .sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO,
  };
  VkSemaphore semaphore = VK_NULL_HANDLE;
  assert_eq(CONTEXT->vk.CreateSemaphore(CONTEXT->device, &info,
                                        &CONTEXT->vk_cpu_alloc_callbacks,
                                        &semaphore),
            VK_SUCCESS);
  return semaphore;
}

static VkFence create_fence() noexcept {
  VkFenceCreateInfo info = {
      .sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO,
      .flags = VK_FENCE_CREATE_SIGNALED_BIT,
  };
  VkFence fence = VK_NULL_HANDLE;
  assert_eq(CONTEXT->vk.CreateFence(CONTEXT->device, &info,
                                    &CONTEXT->vk_cpu_alloc_callbacks, &fence),
            VK_SUCCESS);
  return fence;
}

void Swapchain::recreate_swapchain(this Swapchain& self) noexcept {
  VkFormat old_format = self.format_;
  self.pick_format();
  self.pick_present_mode();

  if (self.format_ != old_format) {
    CONTEXT->vk.DestroyRenderPass(CONTEXT->device, self.render_pass_,
                                  &CONTEXT->vk_cpu_alloc_callbacks);
    log_debug("Destroyed render pass {}", self.render_pass_);
    self.create_render_pass();
  }

  self.destroy_swapchain();

  auto old_image_count = self.image_count();

  self.create_swapchain();

  for (; old_image_count < self.image_count(); ++old_image_count) {
    self.render_finished_semaphores_.push(create_semaphore());
  }
  for (; old_image_count > self.image_count(); --old_image_count) {
    CONTEXT->vk.DestroySemaphore(
        CONTEXT->device, self.render_finished_semaphores_[old_image_count - 1],
        &CONTEXT->vk_cpu_alloc_callbacks);
    self.render_finished_semaphores_.pop();
  }
}

void Swapchain::destroy_swapchain(this Swapchain& self) noexcept {
  log_debug("Waiting for queue {}...", CONTEXT->queue);
  CONTEXT->vk.QueueWaitIdle(CONTEXT->queue);

  for (yacsl::u32 i = 0; i < self.image_count(); ++i) {
    CONTEXT->vk.DestroyFramebuffer(CONTEXT->device, self.framebuffers_[i],
                                   &CONTEXT->vk_cpu_alloc_callbacks);
    CONTEXT->vk.DestroyImageView(CONTEXT->device, self.image_views_[i],
                                 &CONTEXT->vk_cpu_alloc_callbacks);
  }

  CONTEXT->vk.DestroySwapchainKHR(CONTEXT->device, self.swapchain_,
                                  &CONTEXT->vk_cpu_alloc_callbacks);
  log_debug("Destroyed swapchain {}", self.swapchain_);
}

Swapchain::Swapchain(Window& window) noexcept
    : window_(&window), surface_(window.create_surface()),
      fb_size_(window.framebuffer_size()) {

  for (u32 i = 0; i < FRAMES_IN_FLIGHT; ++i) {
    image_acquired_semaphores_[i] = create_semaphore();
    render_finished_fences_[i]    = create_fence();
  }

  pick_format();
  pick_present_mode();
  create_render_pass();
  create_swapchain();

  for (u32 i = 0; i < image_count(); ++i) {
    render_finished_semaphores_.push(create_semaphore());
  }
  acquire_image();
}

Swapchain::~Swapchain() noexcept {
  CONTEXT->vk.DestroyRenderPass(CONTEXT->device, render_pass_,
                                &CONTEXT->vk_cpu_alloc_callbacks);
  log_debug("Destroyed render pass {}", render_pass_);

  destroy_swapchain();

  for (VkSemaphore semaphore : render_finished_semaphores_) {
    CONTEXT->vk.DestroySemaphore(CONTEXT->device, semaphore,
                                 &CONTEXT->vk_cpu_alloc_callbacks);
  }

  for (u32 i = 0; i < FRAMES_IN_FLIGHT; ++i) {
    CONTEXT->vk.DestroyFence(CONTEXT->device, render_finished_fences_[i],
                             &CONTEXT->vk_cpu_alloc_callbacks);
    CONTEXT->vk.DestroySemaphore(CONTEXT->device, image_acquired_semaphores_[i],
                                 &CONTEXT->vk_cpu_alloc_callbacks);
  }

  CONTEXT->vk.DestroySurfaceKHR(CONTEXT->instance, surface_,
                                &CONTEXT->vk_cpu_alloc_callbacks);
}

void Swapchain::acquire_image(this Swapchain& self) noexcept {
  self.frame_index_ = (self.frame_index_ + 1) % FRAMES_IN_FLIGHT;

  u64 const no_timeout = yacsl::meta::Limits<u64>::MAX;

  assert_eq(CONTEXT->vk.WaitForFences(
                CONTEXT->device, 1,
                &self.render_finished_fences_[self.frame_index_], VK_TRUE,
                no_timeout),
            VK_SUCCESS);
  assert_eq(
      CONTEXT->vk.ResetFences(CONTEXT->device, 1,
                              &self.render_finished_fences_[self.frame_index_]),
      VK_SUCCESS);

  VkSemaphore semaphore = self.image_acquired_semaphores_[self.frame_index_];

  VkResult result = CONTEXT->vk.AcquireNextImageKHR(
      CONTEXT->device, self.swapchain_, no_timeout, semaphore, VK_NULL_HANDLE,
      &self.image_index_);

  if (result == VK_ERROR_OUT_OF_DATE_KHR) {
    self.recreate_swapchain();
    self.acquire_image();
  } else {
    assert_eq(result, VK_SUCCESS);
  }
}

void Swapchain::draw_frame(this Swapchain&   self,
                           CmdEncoder const& cmd_encoder) noexcept {
  cmd_encoder.submit({
      .wait_infoes =
          {
              {
                  .semaphore =
                      self.image_acquired_semaphores_[self.frame_index_],
                  .stage = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT,
              },
          },
      .signal_semaphore = self.render_finished_semaphores_[self.image_index_],
      .signal_fence     = self.render_finished_fences_[self.frame_index_],
  });

  VkPresentInfoKHR present_info = {
      .sType              = VK_STRUCTURE_TYPE_PRESENT_INFO_KHR,
      .waitSemaphoreCount = 1,
      .pWaitSemaphores = &self.render_finished_semaphores_[self.image_index_],
      .swapchainCount  = 1,
      .pSwapchains     = &self.swapchain_,
      .pImageIndices   = &self.image_index_,
  };
  VkResult result = CONTEXT->vk.QueuePresentKHR(CONTEXT->queue, &present_info);

  auto fb_size = self.window_->framebuffer_size();
  if (result == VK_SUBOPTIMAL_KHR || result == VK_ERROR_OUT_OF_DATE_KHR ||
      fb_size != self.fb_size_) {
    self.fb_size_ = fb_size;
    self.recreate_swapchain();
  }

  self.acquire_image();
}

} // namespace vulkan_renderer
