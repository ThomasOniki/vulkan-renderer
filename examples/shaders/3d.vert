layout(location = 0) in vec3 pos;
layout(location = 1) in vec3 normal;
layout(location = 2) in vec2 uv;

layout(location = 0) out vec3 frag_world_pos;
layout(location = 1) out vec3 frag_cam_pos;
layout(location = 2) out vec3 frag_normal;
layout(location = 3) out vec2 frag_uv;

layout(binding = 0) uniform UBO {
  mat4 view;
  mat4 projection;
	vec3 cam_pos;
} ubo;

void main() {
  gl_Position = vec4(pos, 1) * ubo.view * ubo.projection;
	frag_world_pos = pos;
	frag_cam_pos = ubo.cam_pos;
	frag_normal = normal;
  frag_uv = uv;
}
