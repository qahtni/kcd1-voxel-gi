// KCDVoxelGI: depth pyramid for the screen space reflections. The game's depth is reversed (near = 1, far = 0): every level keeps the nearest, i.e. the largest value.
// The base is padded to a multiple of 64, so that a texel always covers exactly 2 x 2 texels of the level below; the padding is 0 = far.
Texture2D<float> src : register(t0); RWTexture2D<float> dst : register(u0);
[numthreads(8, 8, 1)] void copy_cs(uint3 id : SV_DispatchThreadID) { dst[id.xy] = src.Load(int3(id.xy, 0)); }
[numthreads(8, 8, 1)] void half_cs(uint3 id : SV_DispatchThreadID)
{
	const int2 p = id.xy * 2;
	dst[id.xy] = max(max(src.Load(int3(p, 0)), src.Load(int3(p + int2(1, 0), 0))), max(src.Load(int3(p + int2(0, 1), 0)), src.Load(int3(p + int2(1, 1), 0))));
}
