struct UniformData {
  float32_t2 mouse_pos;
  bool       mouse_pressed;
};
ConstantBuffer<UniformData> ubo;

struct Output {
  float4 pos : SV_Position;
};

[shader("vertex")]
Output main(float32_t2 pos: POSITION) {
  return {
    pos.x + ubo.mouse_pos.x,
    pos.y + ubo.mouse_pos.y,
    0,
    1,
  };
}
