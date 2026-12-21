#include "vulkan-renderer/window.hpp"

#include <vulkan/vulkan_core.h>

#include "glfw.hpp"
#include "image_view.hpp"
#include "vulkan-renderer/cmd_encoder.hpp"
#include "vulkan-renderer/state.hpp"
#include "yacsl/containers/string.hpp"
#include "yacsl/containers/vector.hpp"
#include "yacsl/debug/assert.hpp"
#include "yacsl/debug/log.hpp"
#include "yacsl/debug/panic.hpp"
#include "yacsl/math/vector.hpp"
#include "yacsl/meta/limits.hpp"
#include "yacsl/type_aliases.hpp"
#include "yacsl/ranges/slice.hpp"

namespace yacsl::memory {
class MainArenaAllocator;
}  // namespace yacsl::memory

using yacsl::u32, yacsl::u64, yacsl::f32, yacsl::math::Vec2,
    yacsl::containers::Vector;
using yacsl::debug::assert_eq, yacsl::debug::panic, yacsl::debug::log_debug,
    yacsl::debug::log_warning;
using yacsl::memory::MainArenaAllocator;

namespace vulkan_renderer {

void Window::create_window(this Window& self, Info info) noexcept {
  detail::glfw_retain();

  {
    self._window = glfwCreateWindow(
        static_cast<int>(info.size[0]), static_cast<int>(info.size[0]),
        yacsl::containers::String(info.title).c_str(), nullptr, nullptr);

    yacsl::debug::assert_(self._window != nullptr,
                          "glfwCreateWindow returned NULL!");
  }

  int width  = 0;
  int height = 0;
  glfwGetFramebufferSize(self._window, &width, &height);
  self._fb_size =
      self._new_fb_size = {static_cast<u32>(width), static_cast<u32>(height)};

  glfwSetWindowUserPointer(self._window, &self);

  // NOLINTBEGIN(bugprone-easily-swappable-parameters)
  glfwSetFramebufferSizeCallback(
      self._window, [](GLFWwindow* window, int width, int height) noexcept {
        auto& self = *static_cast<Window*>(glfwGetWindowUserPointer(window));
        log_debug("The framebuffer of window {} was resized to {}x{}",
                  self._window, width, height);
        self._new_fb_size = {
            static_cast<u32>(width),
            static_cast<u32>(height),
        };
      });

  glfwSetCursorPosCallback(self._window, [](GLFWwindow* window, double pos_x,
                                            double pos_y) noexcept {
    auto& self      = *static_cast<Window*>(glfwGetWindowUserPointer(window));
    self._mouse_pos = Vec2<yacsl::f32>{
        static_cast<f32>(pos_x),
        static_cast<f32>(pos_y),
    };
  });

  glfwSetKeyCallback(self._window, [](GLFWwindow* window, int key,
                                      int /*scancode*/, int   action,
                                      int /*mods*/) {
    if (key > 'Z' || (key < 'A' && key != ' ')) {
      log_warning("Received event for unknown glfw key id {}", key);
      return;
    }
    auto& self = *static_cast<Window*>(glfwGetWindowUserPointer(window));
    if (action == GLFW_PRESS) {
      self._key_pressed[static_cast<u32>(key)] = true;
    } else if (action == GLFW_RELEASE) {
      self._key_pressed[static_cast<u32>(key)] = false;
    } else {
      log_warning("Received unknown glfw key action {}", action);
    }
  });

  glfwSetMouseButtonCallback(self._window, [](GLFWwindow* window, int button,
                                              int action, int /*mods*/) {
    auto& self = *static_cast<Window*>(glfwGetWindowUserPointer(window));

    if (button > 3) {
      log_warning("Received mouse event for unknown glfw button id {}", button);
    }
    if (action == GLFW_PRESS) {
      self._key_pressed[static_cast<u32>(button)] = true;
    } else if (action == GLFW_RELEASE) {
      self._key_pressed[static_cast<u32>(button)] = false;
    } else {
      log_warning("Received unknown mouse button action {}", action);
    }
  });
  // NOLINTEND(bugprone-easily-swappable-parameters)

  yacsl::debug::log_info("Created window {} with title {?}, size {}x{}, "
                         "framebuffer size {}x{}",
                         self._window, info.title, info.size[0], info.size[1],
                         self._fb_size[0], self._fb_size[1]);
}

void Window::create_surface(this Window& self) noexcept {
  assert_eq(glfwCreateWindowSurface(STATE->instance, self._window,
                                    &STATE->vk_cpu_alloc_callbacks,
                                    &self._surface),
            VK_SUCCESS);
}

void Window::pick_format(this Window& self) noexcept {
  u32 count = 0;
  assert_eq(STATE->vk.GetPhysicalDeviceSurfaceFormatsKHR(
                STATE->physical_device, self._surface, &count, nullptr),
            VK_SUCCESS);
  auto formats = Vector<VkSurfaceFormatKHR>(count);
  assert_eq(STATE->vk.GetPhysicalDeviceSurfaceFormatsKHR(
                STATE->physical_device, self._surface, &count, formats.data()),
            VK_SUCCESS);
  for (auto format : formats) {
    if (format.format == VK_FORMAT_B8G8R8A8_SRGB &&
        format.colorSpace == VK_COLOR_SPACE_SRGB_NONLINEAR_KHR) {
      self._format = format.format;
      return;
    }
  }
  panic("No supported surface format found!");
}

void Window::pick_present_mode(this Window& self) noexcept {
  u32 count = 0;
  assert_eq(STATE->vk.GetPhysicalDeviceSurfacePresentModesKHR(
                STATE->physical_device, self._surface, &count, nullptr),
            VK_SUCCESS);
  auto modes = Vector<VkPresentModeKHR>(count);
  assert_eq(STATE->vk.GetPhysicalDeviceSurfacePresentModesKHR(
                STATE->physical_device, self._surface, &count, modes.data()),
            VK_SUCCESS);
  for (auto mode : modes) {
    if (mode == VK_PRESENT_MODE_MAILBOX_KHR) {
      self._present_mode = mode;
      return;
    }
  }
}

void Window::create_render_pass(this Window& self) noexcept {
  VkAttachmentDescription attachment = {
      .format         = self._format,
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
                                       &self._render_pass),
            VK_SUCCESS);

  log_debug("Created render pass {} with format {}", self._render_pass,
            self._format);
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
      STATE->physical_device, self._surface, &capabilities);

  VkSwapchainCreateInfoKHR info = {
      .sType         = VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR,
      .surface       = self._surface,
      .minImageCount = capabilities.minImageCount,
      .imageFormat   = self._format,
      .imageExtent   = {.width = self._fb_size[0], .height = self._fb_size[1]},
      .imageArrayLayers = 1,
      .imageUsage       = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT,
      .preTransform     = capabilities.currentTransform,
      .compositeAlpha   = VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR,
      .presentMode      = self._present_mode,
  };
  yacsl::debug::assert_eq(STATE->vk.CreateSwapchainKHR(
                              STATE->device, &info,
                              &STATE->vk_cpu_alloc_callbacks, &self._swapchain),
                          VK_SUCCESS);

  log_debug("Created swapchain {}", self._swapchain);

  u32 image_count = 0;
  assert_eq(STATE->vk.GetSwapchainImagesKHR(STATE->device, self._swapchain,
                                            &image_count, nullptr),
            VK_SUCCESS);
  auto images = Vector<VkImage, 4>(image_count);

  assert_eq(STATE->vk.GetSwapchainImagesKHR(STATE->device, self._swapchain,
                                            &image_count, images.data()),
            VK_SUCCESS);

  self._image_views.resize(image_count);
  self._framebuffers.resize(image_count);
  for (u32 i = 0; i < image_count; ++i) {
    self._image_views[i]  = create_image_view(images[i], self._format);
    self._framebuffers[i] = create_framebuffer(
        self._render_pass, self._image_views[i], self._fb_size);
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
  VkFormat old_format = self._format;
  self.pick_format();
  self.pick_present_mode();

  self._fb_size = self._new_fb_size;

  if (self._format != old_format) {
    STATE->vk.DestroyRenderPass(STATE->device, self._render_pass,
                                &STATE->vk_cpu_alloc_callbacks);
    log_debug("Destroyed render pass {}", self._render_pass);
    self.create_render_pass();
  }

  self.destroy_swapchain();

  auto old_image_count = self.image_count();

  self.create_swapchain();

  for (; old_image_count < self.image_count(); ++old_image_count) {
    self._render_finished_semaphores.push(create_semaphore());
  }
  for (; old_image_count > self.image_count(); --old_image_count) {
    STATE->vk.DestroySemaphore(
        STATE->device, self._render_finished_semaphores[old_image_count - 1],
        &STATE->vk_cpu_alloc_callbacks);
    self._render_finished_semaphores.pop();
  }
}

void Window::destroy_swapchain(this Window& self) noexcept {
  CmdEncoder::wait_queue_idle();
  STATE->vk.QueueWaitIdle(STATE->queue);

  for (yacsl::u32 i = 0; i < self.image_count(); ++i) {
    STATE->vk.DestroyFramebuffer(STATE->device, self._framebuffers[i],
                                 &STATE->vk_cpu_alloc_callbacks);
    STATE->vk.DestroyImageView(STATE->device, self._image_views[i],
                               &STATE->vk_cpu_alloc_callbacks);
  }

  STATE->vk.DestroySwapchainKHR(STATE->device, self._swapchain,
                                &STATE->vk_cpu_alloc_callbacks);
  log_debug("Destroyed swapchain {}", self._swapchain);
}

Window::Window(Info info) noexcept
    : _frames_in_flight(info.frames_in_flight),
      _image_acquired_semaphores(info.frames_in_flight),
      _render_finished_fences(info.frames_in_flight) {
  create_window(info);
  create_surface();

  for (u32 i = 0; i < _frames_in_flight; ++i) {
    _image_acquired_semaphores[i] = create_semaphore();
    _render_finished_fences[i]    = create_fence();
  }

  pick_format();
  pick_present_mode();
  create_render_pass();
  create_swapchain();

  for (u32 i = 0; i < image_count(); ++i) {
    _render_finished_semaphores.push(create_semaphore());
  }
  acquire_image();
}

Window::~Window() noexcept {
  STATE->vk.DestroyRenderPass(STATE->device, _render_pass,
                              &STATE->vk_cpu_alloc_callbacks);
  log_debug("Destroyed render pass {}", _render_pass);

  destroy_swapchain();

  for (VkSemaphore semaphore : _render_finished_semaphores) {
    STATE->vk.DestroySemaphore(STATE->device, semaphore,
                               &STATE->vk_cpu_alloc_callbacks);
  }

  for (u32 i = 0; i < _frames_in_flight; ++i) {
    STATE->vk.DestroyFence(STATE->device, _render_finished_fences[i],
                           &STATE->vk_cpu_alloc_callbacks);
    STATE->vk.DestroySemaphore(STATE->device, _image_acquired_semaphores[i],
                               &STATE->vk_cpu_alloc_callbacks);
  }

  STATE->vk.DestroySurfaceKHR(STATE->instance, _surface,
                              &STATE->vk_cpu_alloc_callbacks);

  glfwDestroyWindow(_window);
  yacsl::debug::log_info("Destroyed window {}", _window);
  detail::glfw_release();
}

void Window::acquire_image(this Window& self) noexcept {
  self._frame_index = (self._frame_index + 1) % self._frames_in_flight;

  u64 no_timeout = yacsl::meta::Limits<u64>::MAX;

  assert_eq(
      STATE->vk.WaitForFences(STATE->device, 1,
                              &self._render_finished_fences[self._frame_index],
                              VK_TRUE, no_timeout),
      VK_SUCCESS);
  assert_eq(
      STATE->vk.ResetFences(STATE->device, 1,
                            &self._render_finished_fences[self._frame_index]),
      VK_SUCCESS);

  VkSemaphore semaphore = self._image_acquired_semaphores[self._frame_index];

  VkResult result = STATE->vk.AcquireNextImageKHR(
      STATE->device, self._swapchain, no_timeout, semaphore, VK_NULL_HANDLE,
      &self._image_index);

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
                      self._image_acquired_semaphores[self._frame_index],
                  .stage = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT,
              },
          },
      .signal_semaphore = self._render_finished_semaphores[self._image_index],
      .signal_fence     = self._render_finished_fences[self._frame_index],
  });

  VkPresentInfoKHR present_info = {
      .sType              = VK_STRUCTURE_TYPE_PRESENT_INFO_KHR,
      .waitSemaphoreCount = 1,
      .pWaitSemaphores = &self._render_finished_semaphores[self._image_index],
      .swapchainCount  = 1,
      .pSwapchains     = &self._swapchain,
      .pImageIndices   = &self._image_index,
  };
  VkResult result = STATE->vk.QueuePresentKHR(STATE->queue, &present_info);

  if (result == VK_SUBOPTIMAL_KHR || result == VK_ERROR_OUT_OF_DATE_KHR ||
      self._new_fb_size != self._fb_size) {
    self.recreate_swapchain();
  }

  self.acquire_image();

  glfwPollEvents();
}

bool Window::should_close(this Window const& self) noexcept {
  return glfwWindowShouldClose(self._window) == GLFW_TRUE;
}

} // namespace vulkan_renderer
