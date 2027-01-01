#include "vulkan-renderer/window.hpp"

#include <vulkan/vulkan_core.h>

#include "common.hpp"
#include "glfw.hpp"
#include "vulkan-renderer/compute_context.hpp"
#include "vulkan-renderer/state.hpp"
#include "yacsl/containers/string.hpp"
#include "yacsl/containers/vector.hpp"
#include "yacsl/debug/assert.hpp"
#include "yacsl/debug/log.hpp"
#include "yacsl/debug/panic.hpp"
#include "yacsl/math/vector.hpp"
#include "yacsl/meta/limits.hpp"
#include "yacsl/ranges/slice.hpp"
#include "yacsl/type_aliases.hpp"

using yacsl::u32, yacsl::u64, yacsl::f32, yacsl::math::Vec2,
    yacsl::containers::Vector;
using yacsl::debug::assert_eq, yacsl::debug::panic, yacsl::debug::log_debug,
    yacsl::debug::log_warning, yacsl::debug::log_trace1;

namespace vulkan_renderer {

void Window::create_window(this Window&                  self,
                           yacsl::math::Vec2<yacsl::u32> size,
                           yacsl::ranges::StringView     title) noexcept {
  detail::glfw_retain();

  {
    self._window = glfwCreateWindow(
        static_cast<int>(size[0]), static_cast<int>(size[0]),
        yacsl::containers::String(title).c_str(), nullptr, nullptr);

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
    u32 key_index = 0;
    if ((key >= GLFW_KEY_A && key <= GLFW_KEY_Z) || key == ' ') {
      key_index = static_cast<u32>(key);
    } else if (key >= GLFW_KEY_LEFT_SHIFT && key <= GLFW_KEY_RIGHT_SUPER) {
      key_index = static_cast<u32>(key - GLFW_KEY_LEFT_SHIFT) + 10;
    } else {
      log_warning("Received event for unknown glfw key id {}", key);
      return;
    }
    auto& self = *static_cast<Window*>(glfwGetWindowUserPointer(window));
    if (action == GLFW_PRESS) {
      self._key_pressed[key_index] = true;
    } else if (action == GLFW_RELEASE) {
      self._key_pressed[key_index] = false;
    } else if (action != GLFW_REPEAT) {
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
                         self._window, title, size[0], size[1],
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
  self._images.resize(image_count);

  assert_eq(STATE->vk.GetSwapchainImagesKHR(STATE->device, self._swapchain,
                                            &image_count, self._images.data()),
            VK_SUCCESS);
}

void Window::recreate_swapchain(this Window& self) noexcept {
  self.pick_format();
  self.pick_present_mode();

  self._fb_size = self._new_fb_size;

  self.destroy_swapchain();
  self.create_swapchain();
}

void Window::destroy_swapchain(this Window& self) noexcept {
  ComputeContext::wait_queue_idle();
  STATE->vk.QueueWaitIdle(STATE->queue);

  STATE->vk.DestroySwapchainKHR(STATE->device, self._swapchain,
                                &STATE->vk_cpu_alloc_callbacks);
  log_debug("Destroyed swapchain {}", self._swapchain);
}

Window::Window(yacsl::math::Vec2<yacsl::u32> size,
               yacsl::ranges::StringView     title) noexcept {
  create_window(size, title);
  create_surface();

  pick_format();
  pick_present_mode();
  create_swapchain();
}

Window::~Window() noexcept {
  destroy_swapchain();

  STATE->vk.DestroySurfaceKHR(STATE->instance, _surface,
                              &STATE->vk_cpu_alloc_callbacks);

  glfwDestroyWindow(_window);
  yacsl::debug::log_info("Destroyed window {}", _window);
  detail::glfw_release();
}

RenderContext Window::create_render_context(this Window&      self,
                                            RenderContextInfo info) noexcept {
  auto acquired_semaphores =
      yacsl::containers::Vector32<VkSemaphore>(info.frames_in_flight);

  for (auto& semaphore : acquired_semaphores) {
    semaphore = create_semaphore();
  }

  auto present = [&self](RenderContext::PresentInfo present_info) {
    VkPresentInfoKHR vk_present_info = {
        .sType              = VK_STRUCTURE_TYPE_PRESENT_INFO_KHR,
        .waitSemaphoreCount = 1,
        .pWaitSemaphores    = &present_info.wait_semaphore,
        .swapchainCount     = 1,
        .pSwapchains        = &self._swapchain,
        .pImageIndices      = &present_info.image_index,
    };
    VkResult result = STATE->vk.QueuePresentKHR(STATE->queue, &vk_present_info);
    log_trace1("Presented image #{} with wait semaphore {}",
               present_info.image_index, vk_present_info.pWaitSemaphores[0]);

    if (result == VK_SUBOPTIMAL_KHR || result == VK_ERROR_OUT_OF_DATE_KHR ||
        self._new_fb_size != self._fb_size) {
      self.recreate_swapchain();
    } else {
      assert_eq(result, VK_SUCCESS);
    }
  };

  auto update = [&self,
                 acquired_semaphores](RenderContext::UpdateInfo update_info) {
    glfwPollEvents();

    return RenderContext::UpdatedInfo{
        .image_index =
            self.acquire_image(acquired_semaphores[update_info.frame_index]),
        .images = self._images.slice(),
        .size   = self._fb_size,
        .format = self._format,
        .image_acquired_semaphore =
            acquired_semaphores[update_info.frame_index],
    };
  };

  auto deinit = [acquired_semaphores] {
    for (VkSemaphore semaphore : acquired_semaphores) {
      STATE->vk.DestroySemaphore(STATE->device, semaphore,
                                 &STATE->vk_cpu_alloc_callbacks);
    }
  };

  return RenderContext({
      .present          = present,
      .update           = update,
      .deinit           = deinit,
      .frames_in_flight = info.frames_in_flight,
  });
}

u32 Window::acquire_image(this Window& self,
                          VkSemaphore  acquired_semaphore) noexcept {
  u64 no_timeout = yacsl::meta::Limits<u64>::MAX;

  u32      image_index = 0;
  VkResult result      = STATE->vk.AcquireNextImageKHR(
      STATE->device, self._swapchain, no_timeout, acquired_semaphore,
      VK_NULL_HANDLE, &image_index);
  if (result == VK_ERROR_OUT_OF_DATE_KHR) {
    self.recreate_swapchain();
    return self.acquire_image(acquired_semaphore);
  }
  if (result != VK_SUBOPTIMAL_KHR) {
    assert_eq(result, VK_SUCCESS);
  }

  log_trace1("Acquired image #{} with semaphore {}", image_index,
             acquired_semaphore);

  return image_index;
}

bool Window::should_close(this Window const& self) noexcept {
  return glfwWindowShouldClose(self._window) == GLFW_TRUE;
}

} // namespace vulkan_renderer
