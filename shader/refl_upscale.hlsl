// KCDVoxelGI: replacement for Total_Illumination@UpScalePS, specular pass (same inputs, outputs and registers as the game's compiled shader).
// New: K_CUT (from which smoothness on a surface shows its own traced reflection) and K_BOOST (brighter on rough and medium surfaces, more at grazing angles; mirrors stay near the
// game's level, because screen space reflections with the game's brightness lie on top of them). The numbers below are placeholders that the plugin overwrites.
cbuffer PER_BATCH : register(b0)
{
	float4 PS_NearFarClipDist;
	row_major float3x4 SVO_ReprojectionMatrix;
	float4 PS_ScreenSize;
	float4 SVO_TargetResScale;
	float4 SVO_SrcPixSize;
};
Texture2D<float4> tDepth : register(t4);    SamplerState sDepth : register(s4);
Texture2D<float4> tGB2 : register(t7);      SamplerState sGB2 : register(s7);
Texture2D<float4> tVel : register(t8);      SamplerState sVel : register(s8);
Texture2D<float4> tPrev : register(t9);     SamplerState sPrev : register(s9);
Texture2D<float4> tAldMin : register(t10);  SamplerState sAldMin : register(s10);
Texture2D<float4> tRgbMin : register(t11);  SamplerState sRgbMin : register(s11);
Texture2D<float4> tAldMax : register(t12);  SamplerState sAldMax : register(s12);
Texture2D<float4> tRgbMax : register(t13);  SamplerState sRgbMax : register(s13);
Texture2D<float4> tGB0 : register(t14);     SamplerState sGB0 : register(s14);
Texture2D<float4> tDiff : register(t15);    SamplerState sDiff : register(s15);

static const float TWO_BITS = 3 + 255.0 / 256;
static const float K_SPEED = 40.1015625, K_MIN = 0.7001953125;            // game: 40, 0.7
static const float K_CUT_A = 3.0009765625, K_CUT_B = -0.7509765625;       // game: 3, -0.75
static const float K_ROUGH = 1.0029296875, K_MIRROR_LESS_ROUGH = 0.0048828125, K_EDGE = 0.0068359375;   // game: 1, 0, 0

struct VO { float4 pos : SV_Position; float4 tc : TEXCOORD0; float4 cam : TEXCOORD1; };
struct PO { float4 c0 : SV_Target0; float4 c1 : SV_Target1; float4 c2 : SV_Target2; float4 c3 : SV_Target3; };

PO main(VO IN)
{
	PO OUT = (PO)0;
	const float2 uv = IN.tc.xy;
	const float depth = tDepth.Sample(sDepth, uv).x;
	const float4 g0 = tGB0.Sample(sGB0, uv);
	const bool leaf = floor(g0.w * TWO_BITS) == 1;                          // leaves, grass, thin cloth (transmittance model): the game's values, otherwise bushes turn grey
	const float3 N = normalize(g0.xyz * 2 - 1), V = normalize(IN.cam.xyz), R = reflect(V, N);

	float3 rgb = 0; float4 ald = 0; float sum = 0, avs = 0;
	// 3 x 3 traced pixels, per axis (1-f)/2, 1/2, f/2: averages of two neighbours, blended by distance. The traced picture has a dot pattern two pixels wide, which only such pairs
	// cancel; the game's four equal samples cancel it too, but show every traced pixel as a block.
	const float2 sp = uv / SVO_SrcPixSize.xy, si = floor(sp), sf = sp - si;
	[loop] for (int x = -1; x <= 1; x++) [loop] for (int y = -1; y <= 1; y++)
	{
		const float2 tc = (si + float2(x, y) + 0.5) * SVO_SrcPixSize.xy;
		const float4 r0 = tRgbMin.SampleLevel(sRgbMin, tc, 0), a0 = tAldMin.SampleLevel(sAldMin, tc, 0), r1 = tRgbMax.SampleLevel(sRgbMax, tc, 0), a1 = tAldMax.SampleLevel(sAldMax, tc, 0);
		const float f = saturate((depth - r0.w) / max(r1.w - r0.w, 0.0001));
		const float4 r = lerp(r0, r1, f), a = lerp(a0, a1, f);
		const float len = length(a.xyz);
		const float dotT = lerp(0.25, saturate(dot(normalize(a.xyz), R) - 0.35), saturate(len / max(0.0001, a.w) * 8)) + 0.001;
		const float depT = saturate((0.12 - abs(1 - depth / r.w)) * 4) + 0.001;
		const float w = depT * dotT * (x == 0 ? 1 : x < 0 ? 1 - sf.x : sf.x) * (y == 0 ? 1 : y < 0 ? 1 - sf.y : sf.y);
		rgb += r.xyz * w; ald += a * w; avs += tGB2.Sample(sGB2, tc).x * w; sum += w;
	}
	if (sum) { rgb /= sum; ald /= sum; avs /= sum; }

	const float dirI = length(ald.xyz), s = tGB2.Sample(sGB2, uv).x;
	const float3 H = normalize(normalize(ald.xyz) - V);
	const float inten = dirI * pow(saturate(dot(N, H)), exp2(12 * s + 0.5)) + max(0, ald.w - dirI);
	const float3 spec = lerp(rgb * inten, rgb * ald.w, s * s);
	const float3 diff = tDiff.SampleLevel(sDiff, uv, 0).xyz;

	const float own = leaf ? saturate(s * 3 - 0.75) : saturate(s * K_CUT_A + K_CUT_B);
	const float edge = pow(saturate(1 - abs(dot(V, N))), 4);
	float boost = K_ROUGH + saturate(s * 2.5 - 1.25) * K_MIRROR_LESS_ROUGH;     // rough value up to 50 % smoothness, mirror value from 90 %
	boost = leaf ? 1 : boost + edge * (1 - s) * K_EDGE;
	float4 res = float4(lerp(diff, spec, own) * lerp(1, boost, own), depth);

	// previous picture
	const float4 p = float4(uv, 1, 1 / depth);
	float2 pv; { const float q = dot(SVO_ReprojectionMatrix[2], p); pv = float2(dot(SVO_ReprojectionMatrix[0], p), dot(SVO_ReprojectionMatrix[1], p)) / q; }
	const float2 v = tVel.Sample(sVel, uv).xy;
	if (v.x != 0) { const float2 d = v - 0.498039, m = (d * 2) * (d * 2); pv = uv + m * (d > 0 ? 1.0 : -1.0); }
	const float4 prev = tPrev.SampleLevel(sPrev, pv, 0);
	float b = SVO_TargetResScale.z * 0.25 + SVO_TargetResScale.w;
	const float mv = min(length(pv - uv) * K_SPEED, 1);
	b = min(max(lerp(b, 1, mv), saturate(avs) * K_MIN), 1);
	b += saturate(abs(depth - prev.w) * PS_NearFarClipDist.y - 0.25);
	b += (pv.x < 0 || pv.x > 1 || pv.y < 0 || pv.y > 1) ? 0.25 : 0;
	b = min(b, 1);
	const float df = dot(abs(1 - res.xyz / prev.xyz), 0.33);
	if (df > 0) b += (1 - b) * min(df * 3, 1);
	OUT.c0 = min(max(lerp(prev, res, b), 0), 8);
	return OUT;
}
