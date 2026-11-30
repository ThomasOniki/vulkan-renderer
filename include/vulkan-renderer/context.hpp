#pragma once

#include "vulkan-renderer/compiler/export.hpp"
#include <vulkan/vulkan_core.h>
#include <yacsl/containers/hash_map.hpp>
#include <yacsl/memory/arena.hpp>
#include <yacsl/memory/lifetimes.hpp>

namespace vulkan_renderer {

struct ContextInitializer {
  ContextInitializer() noexcept VULKAN_RENDERER_API;
  ~ContextInitializer() noexcept VULKAN_RENDERER_API;

  ContextInitializer(ContextInitializer const&)            = delete;
  ContextInitializer(ContextInitializer&&)                 = delete;
  ContextInitializer& operator=(this ContextInitializer&,
                                ContextInitializer const&) = delete;
  ContextInitializer& operator=(this ContextInitializer&,
                                ContextInitializer&&)      = delete;
};

struct Context;

// This variable is set by ContextInitializer().
// You need to set it to the main thread's value if you use multiple threads.
// NOLINTNEXTLINE(cppcoreguidelines-avoid-non-const-global-variables)
thread_local inline constinit Context const* CONTEXT = nullptr;

} // namespace vulkan_renderer
