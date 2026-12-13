struct UniformData {
  float32_t2 mouse_pos;
  bool       mouse_pressed;
};
ConstantBuffer<UniformData> ubo;

[shader("fragment")]
float4 main() {
  return ubo.mouse_pressed ? float4(1, 0, 0, 1) : float4(1, 1, 1, 1);
}
