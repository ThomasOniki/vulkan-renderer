#pragma once

#include "vulkan-renderer/cmd_encoder.hpp"
#include "vulkan-renderer/compiler/export.hpp"
#include "vulkan-renderer/render_target.hpp"
#include "yacsl/containers/stack_array.hpp"
#include "yacsl/containers/vector.hpp"
#include "yacsl/math/vector.hpp"
#include "yacsl/ranges/string_view.hpp"
#include "yacsl/type_aliases.hpp"
#include <vulkan/vulkan_core.h>

using GLFWwindow = struct GLFWwindow;

namespace vulkan_renderer {

class Window {
public:
  struct Info {
    yacsl::math::Vec2<yacsl::u32> size             = {800, 800};
    yacsl::ranges::StringView     title            = "vulkan renderer window";
    yacsl::u32                    frames_in_flight = 2;
  };
  explicit Window(Info info) noexcept VULKAN_RENDERER_API;
  ~Window() noexcept VULKAN_RENDERER_API;

  Window(Window const&)                               = delete;
  Window(Window&&)                                    = delete;
  Window& operator=(this Window& self, Window const&) = delete;
  Window& operator=(this Window& self, Window&&)      = delete;

  void draw_frame(this Window&      self,
                  CmdEncoder const& cmd_encoder) noexcept VULKAN_RENDERER_API;

  [[nodiscard]] bool
  should_close(this Window const& self) noexcept VULKAN_RENDERER_API;

  [[nodiscard]] auto mouse_pos(this Window const& self) noexcept {
    return self.mouse_pos_;
  }
  [[nodiscard]] yacsl::math::Vec2<yacsl::f32>
  mouse_pos_normalized(this Window const& self) noexcept {
    return {
        self.mouse_pos_[0] / static_cast<yacsl::f32>(self.fb_size_[0]) * 2 - 1,
        self.mouse_pos_[1] / static_cast<yacsl::f32>(self.fb_size_[1]) * 2 - 1,
    };
  }

  enum class Key : yacsl::u8;

  [[nodiscard]] auto key_pressed(this Window const& self, Key key) noexcept {
    return self.key_pressed_[static_cast<yacsl::u32>(key)];
  }
  [[nodiscard]] auto key_pressed(this Window const& self, char key) noexcept {
    return self.key_pressed_[static_cast<yacsl::u32>(key)];
  }

  [[nodiscard]] auto framebuffer_size(this Window const& self) noexcept {
    return self.fb_size_;
  }
  [[nodiscard]] auto surface(this Window const& self) noexcept {
    return self.surface_;
  }
  [[nodiscard]] auto format(this Window const& self) noexcept {
    return self.format_;
  }
  [[nodiscard]] auto swapchain(this Window const& self) noexcept {
    return self.swapchain_;
  }
  [[nodiscard]] auto render_pass(this Window const& self) noexcept {
    return self.render_pass_;
  }

  [[nodiscard]] auto frames_in_flight(this Window const& self) noexcept {
    return self.frames_in_flight_;
  }
  [[nodiscard]] auto current_frame_index(this Window const& self) noexcept {
    return self.frame_index_;
  }

  [[nodiscard]] auto image_count(this Window const& self) noexcept {
    return self.image_views_.len();
  }

  [[nodiscard]] auto current_image_index(this Window const& self) noexcept {
    return self.image_index_;
  }

  [[nodiscard]] auto current_render_target(this Window const& self) noexcept {
    return RenderTarget{
        .framebuffer = self.framebuffers_[self.image_index_],
        .render_pass = self.render_pass_,
        .swapchain   = self.swapchain_,
        .size        = self.fb_size_,
    };
  }

  enum class Key : yacsl::u8 {
    LMB   = 0,
    RMB   = 1,
    MMB   = 2,
    Left  = 3,
    Right = 4,
    Up    = 5,
    Down  = 6,
    Space = ' ',
    A     = 'A',
    B     = 'B',
    C     = 'C',
    D     = 'D',
    E     = 'E',
    F     = 'F',
    G     = 'G',
    H     = 'H',
    I     = 'I',
    J     = 'J',
    K     = 'K',
    L     = 'L',
    M     = 'M',
    N     = 'N',
    O     = 'O',
    P     = 'P',
    Q     = 'Q',
    R     = 'R',
    S     = 'S',
    T     = 'T',
    U     = 'U',
    V     = 'V',
    W     = 'W',
    X     = 'X',
    Y     = 'Y',
    Z     = 'Z',
  };

private:
  GLFWwindow*                   window_      = nullptr;
  yacsl::math::Vec2<yacsl::u32> fb_size_     = {0, 0};
  yacsl::math::Vec2<yacsl::u32> new_fb_size_ = {0, 0};
  yacsl::math::Vec2<yacsl::f32> mouse_pos_   = {0, 0};

  yacsl::containers::StackArray<bool, 'Z'> key_pressed_ = {};

  VkSurfaceKHR     surface_      = VK_NULL_HANDLE;
  VkFormat         format_       = VK_FORMAT_UNDEFINED;
  VkPresentModeKHR present_mode_ = VK_PRESENT_MODE_FIFO_KHR;
  VkRenderPass     render_pass_  = VK_NULL_HANDLE;

  yacsl::u32                                frames_in_flight_ = 0;
  yacsl::u32                                frame_index_      = 0;
  yacsl::containers::Vector<VkSemaphore, 2> image_acquired_semaphores_;
  yacsl::containers::Vector<VkFence, 2>     render_finished_fences_;

  VkSwapchainKHR swapchain_ = VK_NULL_HANDLE;

  yacsl::u32                                  image_index_ = 0;
  yacsl::containers::Vector<VkImageView, 4>   image_views_;
  yacsl::containers::Vector<VkFramebuffer, 4> framebuffers_;
  yacsl::containers::Vector<VkSemaphore, 4>   render_finished_semaphores_;

private:
  void create_window(this Window& self, Info info) noexcept;
  void create_surface(this Window& self) noexcept;
  void pick_format(this Window& self) noexcept;
  void pick_present_mode(this Window& self) noexcept;
  void create_render_pass(this Window& self) noexcept;
  void create_swapchain(this Window& self) noexcept;
  void acquire_image(this Window& self) noexcept;

  void recreate_swapchain(this Window& self) noexcept;
  void destroy_swapchain(this Window& self) noexcept;
};

} // namespace vulkan_renderer
