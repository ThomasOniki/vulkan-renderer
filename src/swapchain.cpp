#include "vulkan-renderer/swapchain.hpp"
#include "vulkan-renderer/cmd_buffer.hpp"
#include "vulkan-renderer/context.hpp"
#include "vulkan-renderer/window.hpp"
#include "yacsl/containers/vector.hpp"
#include "yacsl/debug/assert.hpp"
#include "yacsl/debug/panic.hpp"
#include "yacsl/math/matrix.hpp"
#include "yacsl/memory/arena.hpp"
#include "yacsl/meta/limits.hpp"
#include "yacsl/type_aliases.hpp"
#include <vulkan/vulkan_core.h>

using yacsl::u32, yacsl::u64, yacsl::containers::Vector;
using yacsl::debug::assert_eq, yacsl::debug::panic;
using yacsl::memory::MainArenaAllocator;

namespace vulkan_renderer {

void Swapchain::pick_format(this Swapchain& self) noexcept {
  u32 count = 0;
  assert_eq(
      self.context_->vk().GetPhysicalDeviceSurfaceFormatsKHR(
          self.context_->physical_device(), self.surface_, &count, nullptr),
      VK_SUCCESS);
  auto formats = Vector<VkSurfaceFormatKHR>(count);
  assert_eq(self.context_->vk().GetPhysicalDeviceSurfaceFormatsKHR(
                self.context_->physical_device(), self.surface_, &count,
                formats.data()),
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
  assert_eq(
      self.context_->vk().GetPhysicalDeviceSurfacePresentModesKHR(
          self.context_->physical_device(), self.surface_, &count, nullptr),
      VK_SUCCESS);
  auto modes = Vector<VkPresentModeKHR>(count);
  assert_eq(self.context_->vk().GetPhysicalDeviceSurfacePresentModesKHR(
                self.context_->physical_device(), self.surface_, &count,
                modes.data()),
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
  assert_eq(self.context_->vk().CreateRenderPass(
                self.context_->device(), &info,
                &self.context_->vk_cpu_alloc_callbacks(), &self.render_pass_),
            VK_SUCCESS);
}

void Swapchain::create_swapchain(this Swapchain& self) noexcept {
  VkSurfaceCapabilitiesKHR capabilities;
  self.context_->vk().GetPhysicalDeviceSurfaceCapabilitiesKHR(
      self.context_->physical_device(), self.surface_, &capabilities);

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
  yacsl::debug::assert_eq(self.context_->vk().CreateSwapchainKHR(
                              self.context_->device(), &info,
                              &self.context_->vk_cpu_alloc_callbacks(),
                              &self.swapchain_),
                          VK_SUCCESS);
}

static VkImageView create_image_view(Context& context, VkImage image,
                                     VkFormat format) noexcept {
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
  assert_eq(context.vk().CreateImageView(context.device(), &info,
                                         &context.vk_cpu_alloc_callbacks(),
                                         &image_view),
            VK_SUCCESS);
  return image_view;
}

static VkFramebuffer create_framebuffer(Context&               context,
                                        VkRenderPass           render_pass,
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
  assert_eq(context.vk().CreateFramebuffer(context.device(), &info,
                                           &context.vk_cpu_alloc_callbacks(),
                                           &framebuffer),
            VK_SUCCESS);
  return framebuffer;
}

static VkSemaphore create_semaphore(Context& context) noexcept {
  VkSemaphoreCreateInfo info = {
      .sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO,
  };
  VkSemaphore semaphore = VK_NULL_HANDLE;
  assert_eq(context.vk().CreateSemaphore(context.device(), &info,
                                         &context.vk_cpu_alloc_callbacks(),
                                         &semaphore),
            VK_SUCCESS);
  return semaphore;
}

static VkFence create_fence(Context& context) noexcept {
  VkFenceCreateInfo info = {
      .sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO,
      .flags = VK_FENCE_CREATE_SIGNALED_BIT,
  };
  VkFence fence = VK_NULL_HANDLE;
  assert_eq(context.vk().CreateFence(context.device(), &info,
                                     &context.vk_cpu_alloc_callbacks(), &fence),
            VK_SUCCESS);
  return fence;
}

void Swapchain::init(this Swapchain& self) noexcept {
  self.pick_format();
  self.pick_present_mode();
  self.create_render_pass();
  self.create_swapchain();

  u32 image_count = 0;
  assert_eq(self.context_->vk().GetSwapchainImagesKHR(self.context_->device(),
                                                      self.swapchain_,
                                                      &image_count, nullptr),
            VK_SUCCESS);
  auto images = Vector<VkImage, 4>(image_count);

  assert_eq(self.context_->vk().GetSwapchainImagesKHR(
                self.context_->device(), self.swapchain_, &image_count,
                images.data()),
            VK_SUCCESS);

  self.image_views_.resize(image_count);
  self.framebuffers_.resize(image_count);
  self.render_finished_semaphores_.resize(image_count);
  for (u32 i = 0; i < image_count; ++i) {
    self.image_views_[i] =
        create_image_view(*self.context_, images[i], self.format_);
    self.framebuffers_[i] = create_framebuffer(
        *self.context_, self.render_pass_, self.image_views_[i], self.fb_size_);
    self.render_finished_semaphores_[i] = create_semaphore(*self.context_);
  }
}

void Swapchain::deinit(this Swapchain& self) noexcept {
  self.context_->vk().QueueWaitIdle(self.context_->queue());

  for (yacsl::u32 i = 0; i < self.image_count(); ++i) {
    self.context_->vk().DestroySemaphore(
        self.context_->device(), self.render_finished_semaphores_[i],
        &self.context_->vk_cpu_alloc_callbacks());
    self.context_->vk().DestroyFramebuffer(
        self.context_->device(), self.framebuffers_[i],
        &self.context_->vk_cpu_alloc_callbacks());
    self.context_->vk().DestroyImageView(
        self.context_->device(), self.image_views_[i],
        &self.context_->vk_cpu_alloc_callbacks());
  }

  self.context_->vk().DestroySwapchainKHR(
      self.context_->device(), self.swapchain_,
      &self.context_->vk_cpu_alloc_callbacks());

  self.context_->vk().DestroyRenderPass(
      self.context_->device(), self.render_pass_,
      &self.context_->vk_cpu_alloc_callbacks());
}

Swapchain::Swapchain(Context& context, Window& window) noexcept
    : context_(&context), window_(&window),
      surface_(window.create_surface(context)),
      fb_size_(window.framebuffer_size()) {

  for (u32 i = 0; i < FRAMES_IN_FLIGHT; ++i) {
    image_acquired_semaphores_[i] = create_semaphore(context);
    render_finished_fences_[i]    = create_fence(context);
  }

  init();
  acquire_image();
}

Swapchain::~Swapchain() noexcept {
  deinit();
  for (u32 i = 0; i < FRAMES_IN_FLIGHT; ++i) {
    context_->vk().DestroyFence(context_->device(), render_finished_fences_[i],
                                &context_->vk_cpu_alloc_callbacks());
    context_->vk().DestroySemaphore(context_->device(),
                                    image_acquired_semaphores_[i],
                                    &context_->vk_cpu_alloc_callbacks());
  }

  context_->vk().DestroySurfaceKHR(context_->instance(), surface_,
                                   &context_->vk_cpu_alloc_callbacks());
}

void Swapchain::acquire_image(this Swapchain& self) noexcept {
  self.frame_index_ = (self.frame_index_ + 1) % FRAMES_IN_FLIGHT;

  u64 const no_timeout = yacsl::meta::Limits<u64>::MAX;

  assert_eq(self.context_->vk().WaitForFences(
                self.context_->device(), 1,
                &self.render_finished_fences_[self.frame_index_], VK_TRUE,
                no_timeout),
            VK_SUCCESS);
  assert_eq(self.context_->vk().ResetFences(
                self.context_->device(), 1,
                &self.render_finished_fences_[self.frame_index_]),
            VK_SUCCESS);

  VkSemaphore semaphore = self.image_acquired_semaphores_[self.frame_index_];

  VkResult result = self.context_->vk().AcquireNextImageKHR(
      self.context_->device(), self.swapchain_, no_timeout, semaphore,
      VK_NULL_HANDLE, &self.image_index_);

  if (result == VK_ERROR_OUT_OF_DATE_KHR) {
    self.deinit();
    self.init();
    self.acquire_image();
  } else {
    assert_eq(result, VK_SUCCESS);
  }
}

void Swapchain::draw_frame(this Swapchain&  self,
                           CmdBuffer const& cmd_buf) noexcept {
  cmd_buf.submit({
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
  VkResult result = self.context_->vk().QueuePresentKHR(self.context_->queue(),
                                                        &present_info);

  auto fb_size = self.window_->framebuffer_size();
  if (result == VK_SUBOPTIMAL_KHR || result == VK_ERROR_OUT_OF_DATE_KHR ||
      fb_size != self.fb_size_) {
    self.deinit();
    self.fb_size_ = fb_size;
    self.init();
  }

  self.acquire_image();
}

} // namespace vulkan_renderer
