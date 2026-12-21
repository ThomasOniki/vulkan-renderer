#pragma once

#include "vulkan-renderer/compiler/export.hpp"
#include "yacsl/containers/result.hpp"
#include "yacsl/fs/path.hpp"
#include "yacsl/image/color_space.hpp"
#include "yacsl/image/decode.hpp"
#include <vulkan/vulkan_core.h>

namespace vulkan_renderer {

class Texture {
public:
  Texture() noexcept = default;
  Texture(yacsl::image::Decoded decoded,
          VkFormat              format) noexcept VULKAN_RENDERER_API;
  ~Texture() noexcept { deinit(); }

  Texture(Texture&& other) noexcept
      : _image(other._image), _memory(other._memory), _view(other._view),
        _sampler(other._sampler) {
    other._image = VK_NULL_HANDLE;
  }
  Texture& operator=(this Texture& self, Texture&& other) noexcept {
    self.deinit();
    self._image   = other._image;
    self._memory  = other._memory;
    self._view    = other._view;
    self._sampler = other._sampler;
    other._image  = VK_NULL_HANDLE;
    return self;
  }

  Texture(Texture const&)                           = delete;
  Texture& operator=(this Texture&, Texture const&) = delete;

  static yacsl::containers::Result<Texture, yacsl::image::DecodeError>
  open_file(yacsl::fs::Path const& path, VkFormat format) noexcept {
    auto decoded = yacsl::image::decode(path, yacsl::image::Format::BGRA_U8,
                                        yacsl::image::ColorSpace::sRGB);
    if (decoded.is_error()) {
      return decoded.error_unchecked();
    }
    return Texture(decoded.value_unchecked(), format);
  }

public:
  VkImage        _image   = VK_NULL_HANDLE;
  VkDeviceMemory _memory  = VK_NULL_HANDLE;
  VkImageView    _view    = VK_NULL_HANDLE;
  VkSampler      _sampler = VK_NULL_HANDLE;

private:
  void deinit(this Texture& self) noexcept VULKAN_RENDERER_API;
};

} // namespace vulkan_renderer
