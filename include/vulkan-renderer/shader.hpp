#pragma once

#include <vulkan/vulkan_core.h>

#include "vulkan-renderer/compiler/export.hpp"
#include "yacsl/containers/result.hpp"
#include "yacsl/containers/vector.hpp"
#include "yacsl/fs/common.hpp"
#include "yacsl/fs/file.hpp"
#include "yacsl/ranges/slice.hpp"
#include "yacsl/type_aliases.hpp"
#include "yacsl/fs/path.hpp"

namespace vulkan_renderer {

class Shader {
public:
  enum class CreateError : yacsl::u8 {
    FileOpenFailed,
    InvalidShader,
  };

  Shader() noexcept = default;
  ~Shader() noexcept { deinit(); }

  Shader(Shader const&)                        = delete;
  auto& operator=(this Shader&, Shader const&) = delete;

  Shader(Shader&& other) noexcept : _handle(other._handle) {
    other._handle = VK_NULL_HANDLE;
  }
  auto& operator=(this Shader& self, Shader&& other) noexcept {
    self.deinit();
    self._handle  = other._handle;
    other._handle = VK_NULL_HANDLE;
    return self;
  }

  explicit Shader(yacsl::ranges::Slice<yacsl::u8 const> code) noexcept
      VULKAN_RENDERER_API;

  static yacsl::containers::Result<Shader, yacsl::fs::OpenError>
  open_file(yacsl::fs::Path const& path) noexcept {
    auto file = yacsl::fs::File::open(path, yacsl::fs::OpenFlags::Read);
    if (file.is_error()) {
      return file.error_unchecked();
    }
    return Shader(file.value_unchecked().read().slice());
  }

public:
  VkShaderModule _handle = VK_NULL_HANDLE;

private:
  void deinit(this Shader& self) noexcept VULKAN_RENDERER_API;
};

} // namespace vulkan_renderer
