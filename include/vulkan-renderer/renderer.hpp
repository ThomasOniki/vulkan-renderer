#pragma once

#include "vulkan-renderer/compiler/export.hpp"
#include "vulkan-renderer/gpu_scene.hpp"
#include "vulkan-renderer/render_pass_encoder.hpp"
#include "vulkan-renderer/scene_desc.hpp"

namespace vulkan_renderer {

class Renderer {
public:
  explicit Renderer() noexcept = default;
  ~Renderer()                  = default;

  Renderer(Renderer const&)                                 = delete;
  Renderer(Renderer&&)                                      = delete;
  Renderer& operator=(this Renderer& self, Renderer const&) = delete;
  Renderer& operator=(this Renderer& self, Renderer&&)      = delete;

  GPUScene load_scene(this Renderer const& self,
                      SceneDesc const&     desc) noexcept VULKAN_RENDERER_API;

  void render_scene(this Renderer const& self, RenderPassEncoder& encoder,
                    GPUScene const& scene) noexcept VULKAN_RENDERER_API;
};

} // namespace vulkan_renderer
