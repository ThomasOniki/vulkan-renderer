#pragma once

#include <vulkan/vulkan_core.h>

#include "vulkan-renderer/compiler/export.hpp"
#include "vulkan-renderer/render_context.hpp"
#include "yacsl/containers/stack_array.hpp"
#include "yacsl/containers/vector.hpp"
#include "yacsl/math/vector.hpp"
#include "yacsl/memory/arena.hpp"
#include "yacsl/ranges/string_view.hpp"
#include "yacsl/type_aliases.hpp"

using GLFWwindow = struct GLFWwindow;

namespace vulkan_renderer {

class Window {
public:
  explicit Window(yacsl::math::Vec2<yacsl::u32> size,
                  yacsl::ranges::StringView     title =
                      "vulkan renderer window") noexcept VULKAN_RENDERER_API;
  ~Window() noexcept VULKAN_RENDERER_API;

  Window(Window const&)                               = delete;
  Window(Window&&)                                    = delete;
  Window& operator=(this Window& self, Window const&) = delete;
  Window& operator=(this Window& self, Window&&)      = delete;

  struct RenderContextInfo {
    yacsl::u32 frames_in_flight = 2;
  };
  [[nodiscard]] RenderContext
  create_render_context(this Window& self, RenderContextInfo info = {
                                               .frames_in_flight = 2,
                                           }) noexcept VULKAN_RENDERER_API;

  [[nodiscard]] bool
  should_close(this Window const& self) noexcept VULKAN_RENDERER_API;

  [[nodiscard]] auto mouse_pos(this Window const& self) noexcept {
    return self._mouse_pos;
  }
  [[nodiscard]] yacsl::math::Vec2<yacsl::f32>
  mouse_pos_normalized(this Window const& self) noexcept {
    return {
        self._mouse_pos[0] / static_cast<yacsl::f32>(self._fb_size[0]) * 2 - 1,
        self._mouse_pos[1] / static_cast<yacsl::f32>(self._fb_size[1]) * 2 - 1,
    };
  }

  enum class Key : yacsl::u8;

  [[nodiscard]] auto key_pressed(this Window const& self, Key key) noexcept {
    return self._key_pressed[static_cast<yacsl::u32>(key)];
  }
  [[nodiscard]] auto key_pressed(this Window const& self, char key) noexcept {
    return self._key_pressed[static_cast<yacsl::u32>(key)];
  }

  [[nodiscard]] auto framebuffer_size(this Window const& self) noexcept {
    return self._fb_size;
  }
  [[nodiscard]] auto format(this Window const& self) noexcept {
    return self._format;
  }

  enum class Key : yacsl::u8 {
    LMB          = 0,
    RMB          = 1,
    MMB          = 2,
    Left         = 3,
    Right        = 4,
    Up           = 5,
    Down         = 6,
    LeftShift    = 10,
    LeftControl  = 11,
    LeftAlt      = 12,
    LeftSuper    = 13,
    RightShift   = 14,
    RightControl = 15,
    RightAlt     = 16,
    RightSuper   = 17,
    Space        = ' ',
    A            = 'A',
    B            = 'B',
    C            = 'C',
    D            = 'D',
    E            = 'E',
    F            = 'F',
    G            = 'G',
    H            = 'H',
    I            = 'I',
    J            = 'J',
    K            = 'K',
    L            = 'L',
    M            = 'M',
    N            = 'N',
    O            = 'O',
    P            = 'P',
    Q            = 'Q',
    R            = 'R',
    S            = 'S',
    T            = 'T',
    U            = 'U',
    V            = 'V',
    W            = 'W',
    X            = 'X',
    Y            = 'Y',
    Z            = 'Z',
  };

private:
  GLFWwindow*                   _window      = nullptr;
  yacsl::math::Vec2<yacsl::u32> _fb_size     = {0, 0};
  yacsl::math::Vec2<yacsl::u32> _new_fb_size = {0, 0};
  yacsl::math::Vec2<yacsl::f32> _mouse_pos   = {0, 0};

  yacsl::containers::StackArray<bool, 'Z'> _key_pressed = {};

  VkSurfaceKHR                         _surface      = VK_NULL_HANDLE;
  VkFormat                             _format       = VK_FORMAT_UNDEFINED;
  VkPresentModeKHR                     _present_mode = VK_PRESENT_MODE_FIFO_KHR;
  VkSwapchainKHR                       _swapchain    = VK_NULL_HANDLE;
  yacsl::containers::Vector32<VkImage> _images;

  RenderContext _render_context;

private:
  void create_window(this Window& self, yacsl::math::Vec2<yacsl::u32> size,
                     yacsl::ranges::StringView title) noexcept;
  void create_surface(this Window& self) noexcept;
  void pick_format(this Window& self) noexcept;
  void pick_present_mode(this Window& self) noexcept;
  void create_swapchain(this Window& self) noexcept;
  yacsl::u32 acquire_image(this Window& self,
                           VkSemaphore  acquired_semaphore) noexcept;

  void recreate_swapchain(this Window& self) noexcept;
  void destroy_swapchain(this Window& self) noexcept;
};

} // namespace vulkan_renderer
