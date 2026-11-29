#pragma once

#include "vulkan-renderer/cmd_buffer.hpp"
#include "vulkan-renderer/compiler/export.hpp"
#include "vulkan-renderer/context.hpp"
#include "vulkan-renderer/render_target.hpp"
#include "vulkan-renderer/window.hpp"
#include "yacsl/containers/stack_array.hpp"
#include "yacsl/containers/vector.hpp"
#include "yacsl/math/matrix.hpp"
#include "yacsl/type_aliases.hpp"
#include <vulkan/vulkan_core.h>

namespace vulkan_renderer {

class Swapchain {
public:
  explicit Swapchain(Context& context,
                     Window&  window) noexcept VULKAN_RENDERER_API;
  ~Swapchain() noexcept VULKAN_RENDERER_API;

  Swapchain(Swapchain const&)                                  = delete;
  Swapchain(Swapchain&&)                                       = delete;
  Swapchain& operator=(this Swapchain& self, Swapchain const&) = delete;
  Swapchain& operator=(this Swapchain& self, Swapchain&&)      = delete;

  void draw_frame(this Swapchain&  self,
                  CmdBuffer const& cmd_buf) noexcept VULKAN_RENDERER_API;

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

  [[nodiscard]] auto image_count(this Swapchain const& self) noexcept {
    return self.images_.len();
  }

  [[nodiscard]] auto current_image_index(this Swapchain const& self) noexcept {
    return self.image_index_;
  }

  [[nodiscard]] auto
  current_render_target(this Swapchain const& self) noexcept {
    return RenderTarget{
        .image       = self.images_[self.image_index_],
        .image_view  = self.image_views_[self.image_index_],
        .framebuffer = self.framebuffers_[self.image_index_],
        .render_pass = self.render_pass_,
        .swapchain   = self.swapchain_,
        .size        = self.fb_size_,
    };
  }

  static constexpr yacsl::usize FRAMES_IN_FLIGHT = 2;

private:
  Context* context_;
  Window*  window_;

  VkSurfaceKHR                  surface_;
  VkFormat                      format_          = VK_FORMAT_UNDEFINED;
  VkPresentModeKHR              present_mode_    = VK_PRESENT_MODE_FIFO_KHR;
  yacsl::u32                    min_image_count_ = 0;
  VkSurfaceTransformFlagBitsKHR current_transform_ =
      VK_SURFACE_TRANSFORM_FLAG_BITS_MAX_ENUM_KHR;
  VkRenderPass render_pass_ = VK_NULL_HANDLE;

  yacsl::math::Vec2<yacsl::u32> fb_size_;

  VkSwapchainKHR                              swapchain_ = VK_NULL_HANDLE;
  yacsl::containers::Vector<VkImage, 4>       images_;
  yacsl::containers::Vector<VkImageView, 4>   image_views_;
  yacsl::containers::Vector<VkFramebuffer, 4> framebuffers_;
  yacsl::containers::Vector<VkSemaphore, 4>   render_finished_semaphores_;

  yacsl::u32 frame_index_ = 0;
  yacsl::u32 image_index_ = 0;
  yacsl::containers::StackArray<VkSemaphore, FRAMES_IN_FLIGHT>
      image_acquired_semaphores_ = {};
  yacsl::containers::StackArray<VkFence, FRAMES_IN_FLIGHT>
      render_finished_fences_ = {};

private:
  void init(this Swapchain& self) noexcept;
  void pick_format(this Swapchain& self) noexcept;
  void pick_present_mode(this Swapchain& self) noexcept;
  void create_render_pass(this Swapchain& self) noexcept;
  void create_swapchain(this Swapchain& self) noexcept;
  void create_image_views(this Swapchain& self) noexcept;
  void create_framebuffers(this Swapchain& self) noexcept;
  void acquire_image(this Swapchain& self) noexcept;

  void deinit(this Swapchain& self) noexcept;
};

} // namespace vulkan_renderer
