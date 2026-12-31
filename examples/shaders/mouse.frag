layout(binding = 0) uniform UBO {
  vec2 mouse_pos;
  bool mouse_pressed;
} ubo;

layout(location = 0) out vec4 out_color;

void main() {
  out_color = ubo.mouse_pressed ? vec4(1, 0, 0, 1) : vec4(1, 1, 1, 1);
}
