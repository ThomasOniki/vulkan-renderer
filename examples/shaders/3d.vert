layout(location = 0) in vec3 pos;
layout(location = 1) in vec2 uv;

layout(location = 0) out vec2 frag_uv;

layout(binding = 0) uniform UBO {
  mat4 view;
  mat4 projection;
} ubo;

void main() {
  gl_Position = vec4(pos, 1) * (ubo.view * ubo.projection);
  frag_uv = uv;
}
