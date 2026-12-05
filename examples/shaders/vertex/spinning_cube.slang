struct VSOutput {
  float4 pos : SV_Position;
};

struct UniformData {
  float4x4 mvp;
};

ConstantBuffer<UniformData> ubo;

[shader("vertex")]
VSOutput main(float3 pos: POSITION) { 
  float4 out_pos = mul(float4(pos, 1), ubo.mvp);

  return {
    out_pos,
  };
}
