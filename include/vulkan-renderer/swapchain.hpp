#pragma once

#include "vulkan-renderer/cmd_encoder.hpp"
#include "vulkan-renderer/compiler/export.hpp"
#include "vulkan-renderer/render_target.hpp"
#include "vulkan-renderer/window.hpp"
#include "yacsl/containers/ref_wrapper.hpp"
#include "yacsl/containers/vector.hpp"
#include "yacsl/type_aliases.hpp"
#include <vulkan/vulkan_core.h>

namespace vulkan_renderer {

class Swapchain {
public:
  struct Info {
    yacsl::containers::RefWrapper<Window> window;
    yacsl::u32                            frames_in_flight;
  };
  explicit Swapchain(Info info) noexcept VULKAN_RENDERER_API;
  ~Swapchain() noexcept VULKAN_RENDERER_API;

  Swapchain(Swapchain const&)                                  = delete;
  Swapchain(Swapchain&&)                                       = delete;
  Swapchain& operator=(this Swapchain& self, Swapchain const&) = delete;
  Swapchain& operator=(this Swapchain& self, Swapchain&&)      = delete;

  void draw_frame(this Swapchain&   self,
                  CmdEncoder const& cmd_encoder) noexcept VULKAN_RENDERER_API;

  [[nodiscard]] auto surface(this Swapchain const& self) noexcept {
    return self.surface_;
  }
  [[nodiscard]] auto format(this Swapchain const& self) noexcept {
    return self.format_;
  }
  [[nodiscard]] auto swapchain(this Swapchain const& self) noexcept {
    return self.swapchain_;
  }
  [[nodiscard]] auto render_pass(this Swapchain const& self) noexcept {
    return self.render_pass_;
  }

  [[nodiscard]] auto frames_in_flight(this Swapchain const& self) noexcept {
    return self.frames_in_flight_;
  }
  [[nodiscard]] auto current_frame_index(this Swapchain const& self) noexcept {
    return self.frame_index_;
  }

  [[nodiscard]] auto image_count(this Swapchain const& self) noexcept {
    return self.image_views_.len();
  }

  [[nodiscard]] auto current_image_index(this Swapchain const& self) noexcept {
    return self.image_index_;
  }

  [[nodiscard]] auto
  current_render_target(this Swapchain const& self) noexcept {
    return RenderTarget{
        .framebuffer = self.framebuffers_[self.image_index_],
        .render_pass = self.render_pass_,
        .swapchain   = self.swapchain_,
        .size        = self.fb_size_,
    };
  }

private:
  Window* window_;

  VkSurfaceKHR     surface_;
  VkFormat         format_       = VK_FORMAT_UNDEFINED;
  VkPresentModeKHR present_mode_ = VK_PRESENT_MODE_FIFO_KHR;
  VkRenderPass     render_pass_  = VK_NULL_HANDLE;

  yacsl::math::Vec2<yacsl::u32> fb_size_;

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
  void pick_format(this Swapchain& self) noexcept;
  void pick_present_mode(this Swapchain& self) noexcept;
  void create_render_pass(this Swapchain& self) noexcept;
  void create_swapchain(this Swapchain& self) noexcept;
  void acquire_image(this Swapchain& self) noexcept;

  void recreate_swapchain(this Swapchain& self) noexcept;
  void destroy_swapchain(this Swapchain& self) noexcept;
};

} // namespace vulkan_renderer
