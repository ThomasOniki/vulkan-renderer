#pragma once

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

  void next_image(this Swapchain& self) noexcept VULKAN_RENDERER_API;

  void present(this Swapchain const& self) noexcept VULKAN_RENDERER_API;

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
  [[nodiscard]] auto
  current_image_available_semaphore(this Swapchain const& self) noexcept {
    return self.image_acquired_semaphores_[self.frame_index_];
  }
  [[nodiscard]] auto
  current_render_finished_semaphore(this Swapchain const& self) noexcept {
    return self.render_finished_semaphores_[self.image_index_];
  }
  [[nodiscard]] auto
  current_render_finished_fence(this Swapchain const& self) noexcept {
    return self.render_finished_fences_[self.frame_index_];
  }

  static constexpr yacsl::usize FRAMES_IN_FLIGHT = 2;

private:
  Context*       context_;
  VkSurfaceKHR   surface_;
  VkFormat       format_;
  VkSwapchainKHR swapchain_   = VK_NULL_HANDLE;
  VkRenderPass   render_pass_ = VK_NULL_HANDLE;

  yacsl::math::Vec2<yacsl::u32> fb_size_;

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
};

} // namespace vulkan_renderer
