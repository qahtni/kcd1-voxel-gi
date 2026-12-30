// KCDVoxelGI: replacement for DeferredShading@SSRRaytracePS (same inputs, outputs and registers), plus the depth pyramid at t40.
// Ray march and hit test from AMD FidelityFX SSSR (ffx_sssr.h, commit 34dcacd), changed: reversed depth only, no wave instruction (D3D11), rays go on behind thin objects, thickness grows with distance.
// Copyright (c) 2021 Advanced Micro Devices, Inc. All rights reserved. MIT licence, full text in THIRD_PARTY.md.
cbuffer PER_BATCH : register(b0)
{
	float4 g_WorldViewPos : packoffset(c0); float4 g_ScreenSize : packoffset(c1); row_major float4x4 g_mViewProjPrev : packoffset(c2);
	float4 PS_NearFarClipDist : packoffset(c6); row_major float4x4 g_mViewProj : packoffset(c8); float4 PS_HPosScale : packoffset(c12);
};
cbuffer PER_FRAME : register(b2) { float4 g_PS_ProjRatio : packoffset(c223); };
Texture2D<float4> tDepth : register(t0);  Texture2D<float4> tNormal : register(t1);  Texture2D<float4> tGloss : register(t2);
Texture2D<float4> tHdrPrev : register(t4);  SamplerState sHdrPrev : register(s4);  Texture2D<float4> tLum : register(t5);  SamplerState sLum : register(s5);
Texture2D<float> tPyramid : register(t40);
static const int MAX_MIP = 6;
#ifdef DEBUG
#define MISS(n) return float4(n, i, position.xy)
#else
#define MISS(n) return 0
#endif

// The depth buffer is reversed, but this pass gets the projection the other way round (g_PS_ProjRatio.x = f / (f - n)): convert here, from w alone for precision.
#ifdef FLAT   // test: all ground is a calm puddle
float3 FlatGround(float3 n) { return n.z > 0.7 ? float3(0, 0, 1) : n; }
#define GLOSS(x) 0.93
#else
#define FlatGround(n) n
#define GLOSS(x) x
#endif
float LinearDepth(float z) { return -g_PS_ProjRatio.y / (z + (g_PS_ProjRatio.x - 1)); }    // 0..1 of the far plane
float4 Reversed(float4 c) { c.z = (1 - g_PS_ProjRatio.x) * c.w - g_PS_ProjRatio.y * PS_NearFarClipDist.y; return c; }

bool AdvanceRay(float3 origin, float3 direction, float3 inv_direction, float2 mip_position, float2 mip_resolution_inv, float2 floor_offset, float2 uv_offset, float surface_z, bool behind, inout float3 position, inout float current_t)
{
	const float2 xy_plane = (floor(mip_position) + floor_offset) * mip_resolution_inv + uv_offset;
	float3 t = (float3(xy_plane, surface_z) - origin) * inv_direction;
	t.z = direction.z < 0 && !behind ? t.z : 3.402823466e+38;                              // no depth plane when the ray comes towards the camera or is already behind the object
	const float t_min = min(min(t.x, t.y), t.z);
	const bool above = surface_z < position.z || behind;                                   // larger = nearer to the camera
	const bool skipped = t_min != t.z && above;
	current_t = above ? t_min : current_t;
	position = origin + current_t * direction;
	return skipped;
}

float4 main(float4 pos : SV_Position, float4 tc : TEXCOORD0, float4 cam : TEXCOORD1) : SV_Target0
{
	int i = 0; float3 position = 0;
	float2 size; tDepth.GetDimensions(size.x, size.y);
	const float3 camX = ddx(cam.xyz) / ddx(tc.x), camY = ddy(cam.xyz) / ddy(tc.y);         // the view vector is linear on the screen
	const int2 px = int2(tc.xy * size + 0.25); const float2 uv = (px + 0.5) / size;
	const float z = tPyramid.Load(int3(px, 0)); if (z <= 0) MISS(1);                       // sky
	const float3 V = cam.xyz + camX * (uv.x - tc.x) + camY * (uv.y - tc.y);
	const float dist = LinearDepth(z); if (dist >= 0.999) MISS(2);
	const float3 P = V * dist, vdir = normalize(P), N = FlatGround(normalize(tNormal.Load(int3(px, 0)).xyz * 2 - 1)), R = reflect(vdir, N);
	const float smooth = GLOSS(tGloss.Load(int3(px, 0)).x), metres = dist * PS_NearFarClipDist.y;

	// the ray as a straight line in (u, v, depth)
	const float4 c0 = mul(float4(P + g_WorldViewPos.xyz, 1), g_mViewProj), cd = mul(float4(R, 0), g_mViewProj);
	const float len = cd.w < 0 ? min(1, 0.5 * c0.w / -cd.w) : max(1, 0.1 * c0.w);
	const float4 c1 = c0 + cd * len;
	const float3 origin = float3(uv, z), p0 = Reversed(c0).xyz / c0.w, p1 = Reversed(c1).xyz / c1.w;
	float3 direction = float3((p1.xy - p0.xy) * float2(0.5, -0.5) * PS_HPosScale.xy, p1.z - p0.z);
#ifdef DEBUG4   // smoothness and flatness of the surface
	return float4(smooth, N.z, tGloss.Load(int3(px, 0)).z, 1);
#endif
#ifdef DEBUG2
	{ const float2 back = (p0.xy * float2(0.5, -0.5) + 0.5) * PS_HPosScale.xy; return float4(p0.z / z, LinearDepth(z) / tDepth.Load(int3(px, 0)).x, (back - uv) * size); }
#endif
#ifdef DEBUG3
	return float4(cd.w, direction.z / z, c0.w / (dist * PS_NearFarClipDist.y), g_PS_ProjRatio.x * 1000);
#endif
	const float scale = max(abs(direction.x), abs(direction.y)); if (scale < 1e-9 || isnan(scale)) MISS(3);
	direction /= scale;
	const float3 inv_direction = direction != 0 ? 1.0 / direction : 3.402823466e+38;

	const int finest = smooth > 0.6 ? 0 : 1, most = smooth > 0.6 ? 96 : 64;
	int mip = finest; float2 res = size * pow(0.5, mip), res_inv = 1 / res;
	float2 uv_offset = 0.005 * exp2(finest) / size; uv_offset = direction.xy < 0 ? -uv_offset : uv_offset;
	const float2 floor_offset = direction.xy < 0 ? 0 : 1;
	float current_t;
	{ const float2 t = ((floor(res * origin.xy) + floor_offset) * res_inv + uv_offset - origin.xy) * inv_direction.xy; current_t = min(t.x, t.y); position = origin + current_t * direction; }

	const float thick = 0.15 + 0.02 * metres;
	[loop] while (i < most && mip >= finest)
	{
		if (any(position.xy < 0) || any(position.xy >= 1) || position.z <= 0) MISS(4);
		const float2 mp = res * position.xy;
		const float surface = tPyramid.Load(int3(mp, mip));
		bool behind = false;
		if (mip == finest && surface >= position.z)                                          // under the surface: go on when far behind it, and for the first pixels (bumps in the normal map send rays into their own surface)
			behind = (LinearDepth(position.z) - LinearDepth(surface)) * PS_NearFarClipDist.y > thick * 2 || all(abs(position.xy - uv) * size < 3);
		const bool skipped = AdvanceRay(origin, direction, inv_direction, mp, res_inv, floor_offset, uv_offset, surface, behind, position, current_t);
		const int step = skipped ? (behind ? 0 : (mip < MAX_MIP ? 1 : 0)) : -1;
		mip += step; res *= step > 0 ? 0.5 : step < 0 ? 2 : 1; res_inv *= step > 0 ? 2 : step < 0 ? 0.5 : 1;
		++i;
	}
	if (mip >= finest) MISS(5);                                                           // ran out of steps

	// is it a real hit?
	const float2 h = position.xy; if (any(h < 0) || any(h > 1) || all(abs(h - uv) < 2 / size)) MISS(6);
	const int2 hp = int2(h * size); const float hz = tPyramid.Load(int3(hp, 0)); if (hz <= 0) MISS(7);
	const float3 HN = tNormal.Load(int3(hp, 0)).xyz * 2 - 1; const float back = dot(HN, R); if (back > 0.3) MISS(8);   // from behind
	const float hd = LinearDepth(hz), away = abs(hd - LinearDepth(position.z)) * PS_NearFarClipDist.y;
	float conf = 1 - smoothstep(0, 0.15 + 0.02 * hd * PS_NearFarClipDist.y, away); conf *= conf * saturate(1 - back / 0.3);

	// colour: the previous picture at the place where that point was
	const float3 HV = cam.xyz + camX * (h.x - tc.x) + camY * (h.y - tc.y);
	const float4 q = mul(float4(HV * hd + g_WorldViewPos.xyz, 1), g_mViewProjPrev); if (q.w <= 0) MISS(9);
	const float2 pv = q.xy / q.w; if (any(pv < 0) || any(pv > 1)) MISS(10);
	const float2 fov = 0.05 * float2(size.y / size.x, 1), b0 = smoothstep(0, fov, h) * (1 - smoothstep(1 - fov, 1, h)), b1 = smoothstep(0, fov, pv) * (1 - smoothstep(1 - fov, 1, pv));
	conf *= min(b0.x * b0.y, b1.x * b1.y);
	float3 rgb = min(tHdrPrev.SampleLevel(sHdrPrev, pv * PS_HPosScale.zw, 0).rgb, tLum.SampleLevel(sLum, tc.xy, 0).x * 100);
	rgb = (asuint(rgb) & 0x7f800000) != 0x7f800000 ? rgb : 0;
#ifdef DEBUG
	return float4(100 + conf, i, away, hd * PS_NearFarClipDist.y);
#endif
	return float4(rgb * conf, conf);                                                       // weighted, so that blurring does not mix in black
}
