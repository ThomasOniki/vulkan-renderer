#include "vulkan-renderer/window.hpp"
#include "glfw.hpp"
#include "vulkan-renderer/context.hpp"
#include "yacsl/debug/assert.hpp"
#include "yacsl/debug/log.hpp"
#include "yacsl/math/matrix.hpp"

using yacsl::u32, yacsl::math::Vec2, yacsl::debug::assert_eq,
    yacsl::debug::log_debug;

namespace vulkan_renderer {

Window::Window(Vec2<u32> size, char const* title) noexcept {
  detail::glfw_retain();

  {
    handle_ =
        glfwCreateWindow(static_cast<int>(size[0]), static_cast<int>(size[0]),
                         title, nullptr, nullptr);

    yacsl::debug::assert_(handle_ != nullptr,
                          "glfwCreateWindow returned NULL!");
  }

  int width  = 0;
  int height = 0;
  glfwGetFramebufferSize(handle_, &width, &height);
  framebuffer_size_ = {static_cast<u32>(width), static_cast<u32>(height)};

  glfwSetWindowUserPointer(handle_, this);

  // NOLINTBEGIN(bugprone-easily-swappable-parameters)
  glfwSetFramebufferSizeCallback(
      handle_, [](GLFWwindow* window, int width, int height) noexcept {
        auto& self = *static_cast<Window*>(glfwGetWindowUserPointer(window));
        log_debug("The framebuffer of window {} was resized to {}x{}",
                  self.handle_, width, height);
        self.framebuffer_size_ = {
            static_cast<u32>(width),
            static_cast<u32>(height),
        };
      });
  // NOLINTEND(bugprone-easily-swappable-parameters)

  yacsl::debug::log_info(
      "Created window {} with title {?}, size {}x{}, framebuffer size {}x{}",
      handle_, title, width, height, framebuffer_size_[0],
      framebuffer_size_[1]);
}

Window::~Window() noexcept {
  glfwDestroyWindow(handle_);

  yacsl::debug::log_info("Destroyed window {}", handle_);
  detail::glfw_release();
}

bool Window::should_close(this Window const& self) noexcept {
  return glfwWindowShouldClose(self.handle_) == GLFW_TRUE;
}

void Window::update(this Window const& /*self*/) noexcept { glfwPollEvents(); }

VkSurfaceKHR Window::create_surface(this Window& self) noexcept {
  VkSurfaceKHR surface = VK_NULL_HANDLE;
  assert_eq(glfwCreateWindowSurface(CONTEXT->instance, self.handle_,
                                    &CONTEXT->vk_cpu_alloc_callbacks, &surface),
            VK_SUCCESS);
  return surface;
}

} // namespace vulkan_renderer
