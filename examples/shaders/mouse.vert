layout(binding = 0) uniform UBO {
  vec2 mouse_pos;
  bool mouse_pressed;
} ubo;

layout(location = 0) in vec2 pos;

void main() {
  gl_Position = vec4(
    pos.x + ubo.mouse_pos.x,
    pos.y + ubo.mouse_pos.y,
    0,
    1
	);
}
