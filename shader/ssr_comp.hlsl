// KCDVoxelGI: replacement for DeferredShading@SSRCompositionPS: picks the blur by smoothness (sharp from 90 % on) and takes the weight out of the colour again.
Texture2D<float4> tGloss : register(t0); Texture2D<float4> r0 : register(t1); Texture2D<float4> r1 : register(t2); Texture2D<float4> r2 : register(t3); Texture2D<float4> r3 : register(t4);
SamplerState s0 : register(s0); SamplerState s1 : register(s1); SamplerState s2 : register(s2); SamplerState s3 : register(s3); SamplerState s4 : register(s4);
float4 main(float4 pos : SV_Position, float4 tc : TEXCOORD0) : SV_Target0
{
	const float s = tGloss.Sample(s0, tc.xy).x;
	const float l = saturate((0.9 - s) * 10) + saturate((0.8 - s) * 5) + saturate((0.6 - s) / 0.6);
	const float4 a = r0.Sample(s1, tc.xy), b = r1.Sample(s2, tc.xy), c = r2.Sample(s3, tc.xy), d = r3.Sample(s4, tc.xy);
	const float4 v = l < 1 ? lerp(a, b, l) : l < 2 ? lerp(b, c, l - 1) : lerp(c, d, l - 2);
	return float4(v.a > 0.001 ? v.rgb / v.a : 0, saturate(v.a));
}
