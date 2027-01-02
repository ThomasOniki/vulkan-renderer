layout(binding = 1) uniform sampler2D tex_sampler;

layout(location = 0) in vec3 frag_world_pos;
layout(location = 1) in vec3 frag_cam_pos;
layout(location = 2) in vec3 frag_normal;
layout(location = 3) in vec2 frag_uv;

layout(location = 0) out vec4 out_color;

void main() {
	vec3 light_pos = vec3(2, 10, -5);
	vec3 towards_light = normalize(light_pos - frag_world_pos);

	float ambient = 0.1F;
  float diffuse = max(dot(towards_light, frag_normal), 0);

	vec3 towards_cam = normalize(frag_cam_pos - frag_world_pos);
	vec3 reflection = reflect(-towards_light, frag_normal);
	float specular = pow(max(dot(towards_cam, reflection), 0), 8) * 0.5F;

	out_color = texture(tex_sampler, frag_uv) * (ambient + diffuse + specular);
}
