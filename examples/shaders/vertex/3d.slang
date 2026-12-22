struct Output {
  float4 pos : SV_Position;
  float2 uv : TEXCOORD0;
};

struct UniformData {
  float4x4 mvp;
};

ConstantBuffer<UniformData> ubo;

[shader("vertex")]
Output main(float3 pos: POSITION, float2 uv: TEXCOORD0) {
  float4 out_pos = mul(float4(pos, 1), ubo.mvp);

  return {
    out_pos,
    uv,
  };
}
