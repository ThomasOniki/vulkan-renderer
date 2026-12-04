struct VSOutput {
  float4 pos : SV_Position;
};

[shader("vertex")]
VSOutput main(float2 pos: POSITION) { return { { pos, 0, 1 } }; }

