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
      : _image(other._image), _view(other._view), _sampler(other._sampler) {
    other._image = VK_NULL_HANDLE;
  }
  Texture& operator=(this Texture& self, Texture&& other) noexcept {
    self._image   = other._image;
    self._view    = other._view;
    self._sampler = other._sampler;
    other._image  = VK_NULL_HANDLE;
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
    return self._image;
  }
  [[nodiscard]] auto image_view(this Texture const& self) noexcept {
    return self._view;
  }
  [[nodiscard]] auto sampler(this Texture const& self) noexcept {
    return self._sampler;
  }

private:
  VkImage        _image   = VK_NULL_HANDLE;
  VkDeviceMemory _memory  = VK_NULL_HANDLE;
  VkImageView    _view    = VK_NULL_HANDLE;
  VkSampler      _sampler = VK_NULL_HANDLE;
};

} // namespace vulkan_renderer
