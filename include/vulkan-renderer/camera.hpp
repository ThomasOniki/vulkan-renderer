#pragma once

#include "vulkan-renderer/window.hpp"
#include "yacsl/math/matrix.hpp"
#include "yacsl/math/transformations.hpp"
#include "yacsl/math/vector.hpp"
#include "yacsl/time/timer.hpp"
#include "yacsl/type_aliases.hpp"

namespace vulkan_renderer {

class Camera {
public:
  struct FlyOpts {
    Window::Key left_key;
    Window::Key right_key;
    Window::Key up_key;
    Window::Key down_key;
    Window::Key forward_key;
    Window::Key backward_key;
  };

  void fly(this Camera& self, FlyOpts opts) noexcept {
    using yacsl::f32;
    auto motion =
        yacsl::math::rotate_y(-self.y_dir) *
        yacsl::math::Vec4<f32>{
            static_cast<f32>(self.input_window->key_pressed(opts.right_key)) -
                static_cast<f32>(self.input_window->key_pressed(opts.left_key)),
            static_cast<f32>(self.input_window->key_pressed(opts.up_key)) -
                static_cast<f32>(self.input_window->key_pressed(opts.down_key)),
            static_cast<f32>(self.input_window->key_pressed(opts.forward_key)) -
                static_cast<f32>(
                    self.input_window->key_pressed(opts.backward_key)),
            1,
        } *
        self._delta_timer.get().to_secs_f32();
    self._delta_timer.start();
    self.position[0] += motion[0];
    self.position[1] += motion[1];
    self.position[2] += motion[2];

    if (self.input_window->key_pressed(Window::Key::LMB)) {
      auto mouse_motion =
          self.input_window->mouse_pos_normalized() - self._last_mouse_pos;
      self.y_dir += mouse_motion[0];
      self.x_dir += mouse_motion[1];
    }

    self._last_mouse_pos = self.input_window->mouse_pos_normalized();
  }

  [[nodiscard]] constexpr yacsl::math::Mat4<yacsl::f32>
  matrix(this Camera                             self,
         yacsl::math::ProjectionOpts<yacsl::f32> opts) noexcept {
    return yacsl::math::project(opts) * yacsl::math::rotate_x(self.x_dir) *
           yacsl::math::rotate_y(self.y_dir) *
           // vulkan has -Y up for some reason
           yacsl::math::scale(
               yacsl::math::Vec3<yacsl::f32>{1.0F, -1.0F, 1.0F}) *
           yacsl::math::translate(-self.position);
  }

public:
  Window*                       input_window = nullptr;
  yacsl::math::Vec3<yacsl::f32> position;
  yacsl::f32                    y_dir = 0.0F;
  yacsl::f32                    x_dir = 0.0F;

private:
  yacsl::math::Vec2<yacsl::f32> _last_mouse_pos;
  yacsl::time::Timer            _delta_timer;
};

} // namespace vulkan_renderer
