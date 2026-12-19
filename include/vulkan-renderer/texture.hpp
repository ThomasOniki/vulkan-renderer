#pragma once

#include "vulkan-renderer/compiler/export.hpp"
#include "yacsl/containers/string.hpp"
#include "yacsl/image/color_space.hpp"
#include "yacsl/image/decode.hpp"
#include <vulkan/vulkan_core.h>

namespace vulkan_renderer {

class Texture {
public:
  Texture() noexcept = default;
  Texture(yacsl::image::Decoded decoded,
          VkFormat              format) noexcept VULKAN_RENDERER_API;
  ~Texture() noexcept VULKAN_RENDERER_API;

  Texture(Texture&& other) noexcept
      : image_(other.image_), view_(other.view_), sampler_(other.sampler_) {
    other.image_ = VK_NULL_HANDLE;
  }
  Texture& operator=(this Texture& self, Texture&& other) noexcept {
    self.image_   = other.image_;
    self.view_    = other.view_;
    self.sampler_ = other.sampler_;
    other.image_  = VK_NULL_HANDLE;
    return self;
  }

  Texture(Texture const&)                           = delete;
  Texture& operator=(this Texture&, Texture const&) = delete;

  Texture(char const* path, VkFormat format) noexcept
      : Texture(yacsl::image::decode(path, yacsl::image::Format::BGRA_U8,
                                     yacsl::image::ColorSpace::sRGB)
                    .value(),
                format) {}
  Texture(yacsl::containers::String path, VkFormat format) noexcept
      : Texture(path.c_str(), format) {}

  [[nodiscard]] auto image(this Texture const& self) noexcept {
    return self.image_;
  }
  [[nodiscard]] auto image_view(this Texture const& self) noexcept {
    return self.view_;
  }
  [[nodiscard]] auto sampler(this Texture const& self) noexcept {
    return self.sampler_;
  }

private:
  VkImage        image_   = VK_NULL_HANDLE;
  VkDeviceMemory memory_  = VK_NULL_HANDLE;
  VkImageView    view_    = VK_NULL_HANDLE;
  VkSampler      sampler_ = VK_NULL_HANDLE;
};

} // namespace vulkan_renderer
