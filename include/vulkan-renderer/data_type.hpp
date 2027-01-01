#pragma once

#include "yacsl/containers/vector.hpp"
#include "yacsl/type_aliases.hpp"

namespace vulkan_renderer {

enum class DataType : yacsl::u8 {
  U8x1 = 1 | 0 << 5,
  U8x2 = 2 | 0 << 5,
  U8x3 = 3 | 0 << 5,
  U8x4 = 4 | 0 << 5,

  U16x1 = 2 | 1 << 5,
  U16x2 = 4 | 1 << 5,
  U16x3 = 6 | 1 << 5,
  U16x4 = 8 | 1 << 5,

  U32x1 = 4 | 2 << 5,
  U32x2 = 8 | 2 << 5,
  U32x3 = 12 | 2 << 5,
  U32x4 = 16 | 2 << 5,

  I8x1 = 1 | 3 << 5,
  I8x2 = 2 | 3 << 5,
  I8x3 = 3 | 3 << 5,
  I8x4 = 4 | 3 << 5,

  I16x1 = 2 | 4 << 5,
  I16x2 = 4 | 4 << 5,
  I16x3 = 6 | 4 << 5,
  I16x4 = 8 | 4 << 5,

  I32x1 = 4 | 5 << 5,
  I32x2 = 8 | 5 << 5,
  I32x3 = 12 | 5 << 5,
  I32x4 = 16 | 5 << 5,

  F16x1 = 2 | 6 << 5,
  F16x2 = 4 | 6 << 5,
  F16x3 = 6 | 6 << 5,
  F16x4 = 8 | 6 << 5,

  F32x1 = 4 | 7 << 5,
  F32x2 = 8 | 7 << 5,
  F32x3 = 12 | 7 << 5,
  F32x4 = 16 | 7 << 5,
};

} // namespace vulkan_renderer
