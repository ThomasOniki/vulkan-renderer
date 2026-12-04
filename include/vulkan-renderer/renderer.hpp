#pragma once

#include "vulkan-renderer/cmd_encoder.hpp"
#include "vulkan-renderer/compiler/export.hpp"
#include "vulkan-renderer/scene.hpp"

namespace vulkan_renderer {

class Renderer {
public:
  explicit Renderer() noexcept = default;
  ~Renderer()                  = default;

  Renderer(Renderer const&)                                 = delete;
  Renderer(Renderer&&)                                      = delete;
  Renderer& operator=(this Renderer& self, Renderer const&) = delete;
  Renderer& operator=(this Renderer& self, Renderer&&)      = delete;

  Scene load_scene(this Renderer const&      self,
                   Scene::Description const& desc) noexcept VULKAN_RENDERER_API;

  void render_scene(this Renderer const& self, CmdEncoder& encoder,
                    Scene const& scene) noexcept VULKAN_RENDERER_API;
};

} // namespace vulkan_renderer
