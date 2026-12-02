struct VSOutput {
  float4 pos : SV_Position;
};

[shader("vertex")]
VSOutput vsmain(float2 pos: POSITION) { return { { pos, 0, 1 } }; }

[shader("fragment")]
float4 fsmain() { return { 1, 0, 0, 1 }; }
