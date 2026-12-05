RWStructuredBuffer<uint32_t> ssbo;

[shader("compute")]
void main(uint32_t3 tid : SV_DispatchThreadID) {
  ssbo[tid.x] = ssbo[tid.x] * 2;
}
