#pragma once

#include <vulkan/vulkan_core.h>

#include "vulkan-renderer/bind_group.hpp"
#include "vulkan-renderer/compiler/export.hpp"
#include "vulkan-renderer/scene.hpp"
#include "vulkan-renderer/uniform_buffer.hpp"
#include "yacsl/containers/function.hpp"
#include "yacsl/containers/vector.hpp"
#include "yacsl/fs/common.hpp"
#include "yacsl/image/color_space.hpp"
#include "yacsl/math/vector.hpp"
#include "yacsl/memory/arena.hpp"
#include "yacsl/memory/lifetimes.hpp"
#include "yacsl/ranges/integer_range.hpp"
#include "yacsl/ranges/slice.hpp"
#include "yacsl/type_aliases.hpp"

namespace vulkan_renderer {

class Material;
class GPUBuffer;

class RenderContext {
public:
  RenderContext() noexcept = default;

  struct PresentInfo {
    VkSemaphore wait_semaphore;
    yacsl::u32  image_index;
  };
  using PresentCallback = yacsl::containers::Function<void(PresentInfo)>;

  struct UpdateInfo {
    yacsl::u32 frame_index;
  };
  struct UpdatedInfo {
    yacsl::u32                                      image_index = 0;
    yacsl::ranges::Slice<VkImage const, yacsl::u32> images;
    yacsl::math::Vec2<yacsl::u32>                   size;
    VkFormat    format                   = VK_FORMAT_UNDEFINED;
    VkSemaphore image_acquired_semaphore = VK_NULL_HANDLE;
  };

  using UpdateCallback = yacsl::containers::Function<UpdatedInfo(UpdateInfo)>;

  using DeinitCallback = yacsl::containers::Function<void()>;

  struct InitInfo {
    PresentCallback present;
    UpdateCallback  update;
    DeinitCallback  deinit;
    yacsl::u32      frames_in_flight = 0;
  };

  explicit RenderContext(InitInfo info) noexcept VULKAN_RENDERER_API;
  ~RenderContext() noexcept { deinit(); }

  void clear(this RenderContext&                                 self,
             yacsl::image::Color<yacsl::image::Format::RGBA_F32> color) noexcept
      VULKAN_RENDERER_API;

  [[nodiscard]] Scene
  load_scene(this RenderContext const& self,
             Scene::Description const& desc) noexcept VULKAN_RENDERER_API;

  enum class LoadGLTFError : yacsl::u8 {
    NotGLB,
    FileOpenFailed,
    FileTooLarge,
    FileTruncated,
    InvalidHeader,
    UnsupportedVersion,
    InvalidJSON,
    InvalidContents,
    UnsupportedContents,
  };

  [[nodiscard]] yacsl::containers::Result<yacsl::containers::Vector<Scene>,
                                          LoadGLTFError>
  load_gltf(this RenderContext&    self,
            yacsl::fs::Path const& path) noexcept VULKAN_RENDERER_API;

  [[nodiscard]] UniformBuffer
  create_ubo(this RenderContext const& self,
             yacsl::usize              size) noexcept VULKAN_RENDERER_API;

  [[nodiscard]] BindGroup create_bind_group(
      this RenderContext&           self,
      BindGroup::Description const& desc) noexcept VULKAN_RENDERER_API;

  void write_to(this RenderContext const& self, UniformBuffer const& ubo,
                yacsl::ranges::Slice<yacsl::u8 const> data) noexcept
      VULKAN_RENDERER_API;

  void draw_frame(this RenderContext& self) noexcept VULKAN_RENDERER_API;

  void render_scene(this RenderContext const& self,
                    Scene const& scene) noexcept VULKAN_RENDERER_API;

  void render_scenes(this RenderContext const&         self,
                     yacsl::ranges::Slice<Scene const> scenes) noexcept {
    for (auto const& scene : scenes) {
      self.render_scene(scene);
    }
  }

  void bind_index_buffer(this RenderContext const&               self,
                         GPUBuffer const&                        buffer,
                         yacsl::ranges::IntegerRange<yacsl::u64> range,
                         VkIndexType type) noexcept VULKAN_RENDERER_API;
  void
  bind_vertex_buffer(this RenderContext const& self, GPUBuffer const& buffer,
                     yacsl::ranges::IntegerRange<yacsl::u64> range) noexcept
      VULKAN_RENDERER_API;

  void bind(this RenderContext const& self,
            Material&                 material) noexcept VULKAN_RENDERER_API;

  struct Draw {
    yacsl::ranges::IntegerRange<yacsl::u32> vertices;
    yacsl::ranges::IntegerRange<yacsl::u32> instances = {0, 1};
  };
  void draw(this RenderContext const& self,
            Draw                      draw) noexcept VULKAN_RENDERER_API;

  struct IndexedDraw {
    yacsl::ranges::IntegerRange<yacsl::u32> indices;
    yacsl::ranges::IntegerRange<yacsl::u32> instances  = {0, 1};
    yacsl::i32                              vbo_offset = 0;
  };
  void draw_indexed(this RenderContext const& self,
                    IndexedDraw draw) noexcept VULKAN_RENDERER_API;

  void draw_indexed_indirect(
      this RenderContext const& self, GPUBuffer const& indirect_buffer,
      yacsl::ranges::IntegerRange<yacsl::u32> draws,
      yacsl::u32 stride = sizeof(VkDrawIndexedIndirectCommand)) noexcept
      VULKAN_RENDERER_API;

  RenderContext(RenderContext&& other) noexcept
      : _format(other._format), _render_pass(other._render_pass),
        _frame_index(other._frame_index),
        _cmd_bufs(yacsl::memory::move(other._cmd_bufs)),
        _image_index(other._image_index),
        _images(yacsl::memory::move(other._images)),
        _present(yacsl::memory::move(other._present)),
        _update(yacsl::memory::move(other._update)),
        _deinit(yacsl::memory::move(other._deinit)) {
    other._render_pass = VK_NULL_HANDLE;
  }

  RenderContext& operator=(this RenderContext& self,
                           RenderContext&&     other) noexcept {
    self.deinit();
    self._format       = other._format;
    self._render_pass  = other._render_pass;
    self._frame_index  = other._frame_index;
    self._cmd_bufs     = yacsl::memory::move(other._cmd_bufs);
    self._image_index  = other._image_index;
    self._images       = yacsl::memory::move(other._images);
    self._present      = yacsl::memory::move(other._present);
    self._update       = yacsl::memory::move(other._update);
    self._deinit       = yacsl::memory::move(other._deinit);
    other._render_pass = VK_NULL_HANDLE;
    return self;
  }

  RenderContext(RenderContext const&) noexcept            = delete;
  RenderContext& operator=(this RenderContext&,
                           RenderContext const&) noexcept = delete;

private:
  VkFormat                      _format      = VK_FORMAT_UNDEFINED;
  yacsl::math::Vec2<yacsl::u32> _size        = {0, 0};
  VkRenderPass                  _render_pass = VK_NULL_HANDLE;

  yacsl::u32                                   _frame_index = 0;
  yacsl::containers::Vector32<VkCommandBuffer> _cmd_bufs;
  yacsl::containers::Vector32<VkFence>         _render_finished_fences;

  struct Image {
    VkImage       image       = VK_NULL_HANDLE;
    VkImageView   view        = VK_NULL_HANDLE;
    VkFramebuffer framebuffer = VK_NULL_HANDLE;
  };
  yacsl::u32                               _image_index = 0;
  yacsl::containers::Vector32<Image>       _images;
  yacsl::containers::Vector32<VkSemaphore> _render_finished_semaphores;

  PresentCallback _present;
  UpdateCallback  _update;
  DeinitCallback  _deinit;

  VkSemaphore _image_acquired_semaphore = VK_NULL_HANDLE;

private:
  void deinit(this RenderContext& self) noexcept VULKAN_RENDERER_API;
};

} // namespace vulkan_renderer
