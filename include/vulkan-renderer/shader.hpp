#pragma once

#include <vulkan/vulkan_core.h>

#include "vulkan-renderer/compiler/export.hpp"
#include "yacsl/containers/result.hpp"
#include "yacsl/containers/vector.hpp"
#include "yacsl/debug/log.hpp"
#include "yacsl/fs/common.hpp"
#include "yacsl/fs/file.hpp"
#include "yacsl/fs/path.hpp"
#include "yacsl/ranges/slice.hpp"
#include "yacsl/type_aliases.hpp"

namespace vulkan_renderer {

enum class ShaderKind : yacsl::u8 {
  Auto,
  Vertex,
  Fragment,
  Compute,
};

class Shader {
public:
  enum class Error : yacsl::u8 {
    FileOpenFailed,
    ParseError,
    LinkError,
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

  static yacsl::containers::Result<Shader, Error>
  compile(yacsl::ranges::StringView glsl,
          ShaderKind                kind) noexcept VULKAN_RENDERER_API;

  static yacsl::containers::Result<Shader, Error>
  open_file(yacsl::fs::Path const& path,
            ShaderKind             kind = ShaderKind::Auto) noexcept {
    auto file = yacsl::fs::File::open(path, yacsl::fs::OpenFlags::Read);
    if (file.is_error()) {
      return Error::FileOpenFailed;
    }
    if (kind == ShaderKind::Auto) {
      if (path.extension() == "vert") {
        kind = ShaderKind::Vertex;
      } else if (path.extension() == "frag") {
        kind = ShaderKind::Fragment;
      } else if (path.extension() == "comp") {
        kind = ShaderKind::Compute;
      }
    }
    auto res = compile(file.value_unchecked().read_chars().view(), kind);
    if (res.is_error()) {
      yacsl::debug::log_error("Failed to compile shader {?}!", path.view());
    }
    return res;
  }

public:
  VkShaderModule _handle = VK_NULL_HANDLE;

private:
  void deinit(this Shader& self) noexcept VULKAN_RENDERER_API;
};

} // namespace vulkan_renderer
