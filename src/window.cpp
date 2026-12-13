#include "vulkan-renderer/window.hpp"
#include "glfw.hpp"
#include "vulkan-renderer/cmd_encoder.hpp"
#include "vulkan-renderer/state.hpp"
#include "yacsl/containers/string.hpp"
#include "yacsl/containers/vector.hpp"
#include "yacsl/debug/assert.hpp"
#include "yacsl/debug/log.hpp"
#include "yacsl/debug/panic.hpp"
#include "yacsl/math/vector.hpp"
#include "yacsl/memory/arena.hpp"
#include "yacsl/meta/limits.hpp"
#include "yacsl/type_aliases.hpp"
#include <vulkan/vulkan_core.h>

using yacsl::u32, yacsl::u64, yacsl::f32, yacsl::math::Vec2,
    yacsl::containers::Vector;
using yacsl::debug::assert_eq, yacsl::debug::panic, yacsl::debug::log_debug,
    yacsl::debug::log_warning;
using yacsl::memory::MainArenaAllocator;

namespace vulkan_renderer {

void Window::create_window(this Window& self, Info info) noexcept {
  detail::glfw_retain();

  {
    self.window_ = glfwCreateWindow(
        static_cast<int>(info.size[0]), static_cast<int>(info.size[0]),
        yacsl::containers::String(info.title).c_str(), nullptr, nullptr);

    yacsl::debug::assert_(self.window_ != nullptr,
                          "glfwCreateWindow returned NULL!");
  }

  int width  = 0;
  int height = 0;
  glfwGetFramebufferSize(self.window_, &width, &height);
  self.fb_size_ =
      self.new_fb_size_ = {static_cast<u32>(width), static_cast<u32>(height)};

  glfwSetWindowUserPointer(self.window_, &self);

  // NOLINTBEGIN(bugprone-easily-swappable-parameters)
  glfwSetFramebufferSizeCallback(
      self.window_, [](GLFWwindow* window, int width, int height) noexcept {
        auto& self = *static_cast<Window*>(glfwGetWindowUserPointer(window));
        log_debug("The framebuffer of window {} was resized to {}x{}",
                  self.window_, width, height);
        self.new_fb_size_ = {
            static_cast<u32>(width),
            static_cast<u32>(height),
        };
      });

  glfwSetCursorPosCallback(self.window_, [](GLFWwindow* window, double pos_x,
                                            double pos_y) noexcept {
    auto& self = *static_cast<Window*>(glfwGetWindowUserPointer(window));
    self.mouse_pos_normalized_ = Vec2<yacsl::f32>{
        static_cast<f32>(pos_x / self.new_fb_size_[0]) * 2 - 1,
        static_cast<f32>(pos_y / self.new_fb_size_[1]) * 2 - 1,
    };
  });

  glfwSetKeyCallback(self.window_, [](GLFWwindow* window, int key,
                                      int /*scancode*/, int   action,
                                      int /*mods*/) {
    if (key > 'Z' || (key < 'A' && key != ' ')) {
      log_warning("Received event for unknown glfw key id {}", key);
      return;
    }
    auto& self = *static_cast<Window*>(glfwGetWindowUserPointer(window));
    if (action == GLFW_PRESS) {
      self.key_pressed_[static_cast<u32>(key)] = true;
    } else if (action == GLFW_RELEASE) {
      self.key_pressed_[static_cast<u32>(key)] = false;
    } else {
      log_warning("Received unknown glfw key action {}", action);
    }
  });

  glfwSetMouseButtonCallback(self.window_, [](GLFWwindow* window, int button,
                                              int action, int /*mods*/) {
    auto& self = *static_cast<Window*>(glfwGetWindowUserPointer(window));

    if (button > 3) {
      log_warning("Received mouse event for unknown glfw button id {}", button);
    }
    if (action == GLFW_PRESS) {
      self.key_pressed_[static_cast<u32>(button)] = true;
    } else if (action == GLFW_RELEASE) {
      self.key_pressed_[static_cast<u32>(button)] = false;
    } else {
      log_warning("Received unknown mouse button action {}", action);
    }
  });
  // NOLINTEND(bugprone-easily-swappable-parameters)

  yacsl::debug::log_info("Created window {} with title {?}, size {}x{}, "
                         "framebuffer size {}x{}",
                         self.window_, info.title, info.size[0], info.size[1],
                         self.fb_size_[0], self.fb_size_[1]);
}

void Window::create_surface(this Window& self) noexcept {
  assert_eq(glfwCreateWindowSurface(STATE->instance, self.window_,
                                    &STATE->vk_cpu_alloc_callbacks,
                                    &self.surface_),
            VK_SUCCESS);
}

void Window::pick_format(this Window& self) noexcept {
  u32 count = 0;
  assert_eq(STATE->vk.GetPhysicalDeviceSurfaceFormatsKHR(
                STATE->physical_device, self.surface_, &count, nullptr),
            VK_SUCCESS);
  auto formats = Vector<VkSurfaceFormatKHR>(count);
  assert_eq(STATE->vk.GetPhysicalDeviceSurfaceFormatsKHR(
                STATE->physical_device, self.surface_, &count, formats.data()),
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

void Window::pick_present_mode(this Window& self) noexcept {
  u32 count = 0;
  assert_eq(STATE->vk.GetPhysicalDeviceSurfacePresentModesKHR(
                STATE->physical_device, self.surface_, &count, nullptr),
            VK_SUCCESS);
  auto modes = Vector<VkPresentModeKHR>(count);
  assert_eq(STATE->vk.GetPhysicalDeviceSurfacePresentModesKHR(
                STATE->physical_device, self.surface_, &count, modes.data()),
            VK_SUCCESS);
  for (auto mode : modes) {
    if (mode == VK_PRESENT_MODE_MAILBOX_KHR) {
      self.present_mode_ = mode;
      return;
    }
  }
}

void Window::create_render_pass(this Window& self) noexcept {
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
  assert_eq(STATE->vk.CreateRenderPass(STATE->device, &info,
                                       &STATE->vk_cpu_alloc_callbacks,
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
  assert_eq(STATE->vk.CreateImageView(STATE->device, &info,
                                      &STATE->vk_cpu_alloc_callbacks,
                                      &image_view),
            VK_SUCCESS);
  return image_view;
}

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

void Window::create_swapchain(this Window& self) noexcept {
  VkSurfaceCapabilitiesKHR capabilities;
  STATE->vk.GetPhysicalDeviceSurfaceCapabilitiesKHR(
      STATE->physical_device, self.surface_, &capabilities);

  VkSwapchainCreateInfoKHR info = {
      .sType         = VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR,
      .surface       = self.surface_,
      .minImageCount = capabilities.minImageCount,
      .imageFormat   = self.format_,
      .imageExtent   = {.width = self.fb_size_[0], .height = self.fb_size_[1]},
      .imageArrayLayers = 1,
      .imageUsage       = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT,
      .preTransform     = capabilities.currentTransform,
      .compositeAlpha   = VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR,
      .presentMode      = self.present_mode_,
  };
  yacsl::debug::assert_eq(STATE->vk.CreateSwapchainKHR(
                              STATE->device, &info,
                              &STATE->vk_cpu_alloc_callbacks, &self.swapchain_),
                          VK_SUCCESS);

  log_debug("Created swapchain {}", self.swapchain_);

  u32 image_count = 0;
  assert_eq(STATE->vk.GetSwapchainImagesKHR(STATE->device, self.swapchain_,
                                            &image_count, nullptr),
            VK_SUCCESS);
  auto images = Vector<VkImage, 4>(image_count);

  assert_eq(STATE->vk.GetSwapchainImagesKHR(STATE->device, self.swapchain_,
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
  assert_eq(STATE->vk.CreateSemaphore(STATE->device, &info,
                                      &STATE->vk_cpu_alloc_callbacks,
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
  assert_eq(STATE->vk.CreateFence(STATE->device, &info,
                                  &STATE->vk_cpu_alloc_callbacks, &fence),
            VK_SUCCESS);
  return fence;
}

void Window::recreate_swapchain(this Window& self) noexcept {
  VkFormat old_format = self.format_;
  self.pick_format();
  self.pick_present_mode();

  self.fb_size_ = self.new_fb_size_;

  if (self.format_ != old_format) {
    STATE->vk.DestroyRenderPass(STATE->device, self.render_pass_,
                                &STATE->vk_cpu_alloc_callbacks);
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
    STATE->vk.DestroySemaphore(
        STATE->device, self.render_finished_semaphores_[old_image_count - 1],
        &STATE->vk_cpu_alloc_callbacks);
    self.render_finished_semaphores_.pop();
  }
}

void Window::destroy_swapchain(this Window& self) noexcept {
  CmdEncoder::wait_queue_idle();
  STATE->vk.QueueWaitIdle(STATE->queue);

  for (yacsl::u32 i = 0; i < self.image_count(); ++i) {
    STATE->vk.DestroyFramebuffer(STATE->device, self.framebuffers_[i],
                                 &STATE->vk_cpu_alloc_callbacks);
    STATE->vk.DestroyImageView(STATE->device, self.image_views_[i],
                               &STATE->vk_cpu_alloc_callbacks);
  }

  STATE->vk.DestroySwapchainKHR(STATE->device, self.swapchain_,
                                &STATE->vk_cpu_alloc_callbacks);
  log_debug("Destroyed swapchain {}", self.swapchain_);
}

Window::Window(Info info) noexcept
    : frames_in_flight_(info.frames_in_flight),
      image_acquired_semaphores_(info.frames_in_flight),
      render_finished_fences_(info.frames_in_flight) {
  create_window(info);
  create_surface();

  for (u32 i = 0; i < frames_in_flight_; ++i) {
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

Window::~Window() noexcept {
  STATE->vk.DestroyRenderPass(STATE->device, render_pass_,
                              &STATE->vk_cpu_alloc_callbacks);
  log_debug("Destroyed render pass {}", render_pass_);

  destroy_swapchain();

  for (VkSemaphore semaphore : render_finished_semaphores_) {
    STATE->vk.DestroySemaphore(STATE->device, semaphore,
                               &STATE->vk_cpu_alloc_callbacks);
  }

  for (u32 i = 0; i < frames_in_flight_; ++i) {
    STATE->vk.DestroyFence(STATE->device, render_finished_fences_[i],
                           &STATE->vk_cpu_alloc_callbacks);
    STATE->vk.DestroySemaphore(STATE->device, image_acquired_semaphores_[i],
                               &STATE->vk_cpu_alloc_callbacks);
  }

  STATE->vk.DestroySurfaceKHR(STATE->instance, surface_,
                              &STATE->vk_cpu_alloc_callbacks);

  glfwDestroyWindow(window_);
  yacsl::debug::log_info("Destroyed window {}", window_);
  detail::glfw_release();
}

void Window::acquire_image(this Window& self) noexcept {
  self.frame_index_ = (self.frame_index_ + 1) % self.frames_in_flight_;

  u64 no_timeout = yacsl::meta::Limits<u64>::MAX;

  assert_eq(
      STATE->vk.WaitForFences(STATE->device, 1,
                              &self.render_finished_fences_[self.frame_index_],
                              VK_TRUE, no_timeout),
      VK_SUCCESS);
  assert_eq(
      STATE->vk.ResetFences(STATE->device, 1,
                            &self.render_finished_fences_[self.frame_index_]),
      VK_SUCCESS);

  VkSemaphore semaphore = self.image_acquired_semaphores_[self.frame_index_];

  VkResult result = STATE->vk.AcquireNextImageKHR(
      STATE->device, self.swapchain_, no_timeout, semaphore, VK_NULL_HANDLE,
      &self.image_index_);

  if (result == VK_ERROR_OUT_OF_DATE_KHR) {
    self.recreate_swapchain();
    self.acquire_image();
  } else if (result != VK_SUBOPTIMAL_KHR) {
    assert_eq(result, VK_SUCCESS);
  }
}

void Window::draw_frame(this Window&      self,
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
  VkResult result = STATE->vk.QueuePresentKHR(STATE->queue, &present_info);

  if (result == VK_SUBOPTIMAL_KHR || result == VK_ERROR_OUT_OF_DATE_KHR ||
      self.new_fb_size_ != self.fb_size_) {
    self.recreate_swapchain();
  }

  self.acquire_image();

  glfwPollEvents();
}

bool Window::should_close(this Window const& self) noexcept {
  return glfwWindowShouldClose(self.window_) == GLFW_TRUE;
}

} // namespace vulkan_renderer
