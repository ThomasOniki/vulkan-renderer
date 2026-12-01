[shader("vertex")]
float4 vsmain(float2 pos : POSITION) {
  return {pos, 0, 0};
}

[shader("fragment")]
float4 fsmain() {
  return {1, 0, 0, 1};
}
