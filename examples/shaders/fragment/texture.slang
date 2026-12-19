[[vk_binding(1)]]
Sampler2D sampler;

[shader("fragment")]
float4 main(float2 uv: TEXCOORD0) { return sampler.Sample(uv); }
