/* ---- screen space reflections: the game marches 4 to 32 even steps over 1.5 times the distance to the surface and blurs hits together with misses (dark rims).
 * SSR = 1: AMD's hierarchical ray march (FidelityFX SSSR) in place of SSRRaytracePS, a weighted blend in place of SSRCompositionPS, and a depth pyramid made right before the pass.
 * Everything happens around the one call of the pass on the render thread, so the switch counts from the next picture on. ---- */
#include "ssr_shaders.h"
#include "kcd_ssr.h"
#define V_SSR 200
#define SSR_SLOT 40
#define SSR_MIPS 7
static const struct { ULONGLONG key; int kind; } ST[] = { { 0xc91fc715a5ee1947ULL, 0 }, { 0x7d6b3bf4ef610e69ULL, 0 }, { 0x16efcb21eb4eaf70ULL, 0 }, { 0x004c588c4160b4caULL, 0 },
    { 0x0d5ed99a384395b1ULL, 1 }, { 0x02b06ae504988f30ULL, 1 }, { 0xf71bf9e32bf1919fULL, 1 }, { 0x9a2134a4b2e7a12dULL, 1 } };
static struct { ID3D11Device *dev; ID3D11DeviceContext *ctx; ID3D11ComputeShader *copy, *half; ID3D11Texture2D *tex; ID3D11ShaderResourceView *all, *srv[SSR_MIPS]; ID3D11UnorderedAccessView *uav[SSR_MIPS]; UINT w, h, bw, bh; int bad, said, uas; } SR;
static void ssr_free(void)
{
    int i; for (i = 0; i < SSR_MIPS; i++) { if (SR.srv[i]) ID3D11ShaderResourceView_Release(SR.srv[i]); if (SR.uav[i]) ID3D11UnorderedAccessView_Release(SR.uav[i]); SR.srv[i] = NULL; SR.uav[i] = NULL; }
    if (SR.all) ID3D11ShaderResourceView_Release(SR.all); if (SR.tex) ID3D11Texture2D_Release(SR.tex); SR.all = NULL; SR.tex = NULL; SR.w = SR.h = 0;
}
static int ssr_make(ID3D11Device *dev, UINT w, UINT h)
{
    D3D11_TEXTURE2D_DESC t; D3D11_SHADER_RESOURCE_VIEW_DESC s; D3D11_UNORDERED_ACCESS_VIEW_DESC u; HRESULT hr = S_OK; int i;
    if (SR.bad) { if (SR.dev == dev && SR.bw == w && SR.bh == h) return 0; SR.bad = 0; ssr_free(); }   /* failed at this size; another one is tried again */
    if (SR.dev != dev || !SR.half || !SR.ctx) {
        ssr_free(); if (SR.copy) ID3D11ComputeShader_Release(SR.copy); if (SR.half) ID3D11ComputeShader_Release(SR.half); if (SR.ctx) ID3D11DeviceContext_Release(SR.ctx); SR.copy = SR.half = NULL; SR.ctx = NULL; SR.dev = dev;
        ID3D11Device_GetImmediateContext(dev, &SR.ctx); hr = ID3D11Device_CreateComputeShader(dev, ssr_copy, sizeof ssr_copy, NULL, &SR.copy); if (SUCCEEDED(hr)) hr = ID3D11Device_CreateComputeShader(dev, ssr_half, sizeof ssr_half, NULL, &SR.half); }
    if (SUCCEEDED(hr) && (SR.w != w || SR.h != h)) {
        ssr_free(); memset(&t, 0, sizeof t); t.Width = (w + 63) & ~63u; t.Height = (h + 63) & ~63u; t.MipLevels = SSR_MIPS; t.ArraySize = 1; t.Format = DXGI_FORMAT_R32_FLOAT; t.SampleDesc.Count = 1; t.BindFlags = D3D11_BIND_SHADER_RESOURCE | D3D11_BIND_UNORDERED_ACCESS;
        hr = ID3D11Device_CreateTexture2D(dev, &t, NULL, &SR.tex); memset(&s, 0, sizeof s); s.Format = t.Format; s.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2D; memset(&u, 0, sizeof u); u.Format = t.Format; u.ViewDimension = D3D11_UAV_DIMENSION_TEXTURE2D;
        s.Texture2D.MipLevels = SSR_MIPS; if (SUCCEEDED(hr)) hr = ID3D11Device_CreateShaderResourceView(dev, (ID3D11Resource *)SR.tex, &s, &SR.all);
        for (i = 0; i < SSR_MIPS && SUCCEEDED(hr); i++) { s.Texture2D.MostDetailedMip = (UINT)i; s.Texture2D.MipLevels = 1; u.Texture2D.MipSlice = (UINT)i; hr = ID3D11Device_CreateShaderResourceView(dev, (ID3D11Resource *)SR.tex, &s, &SR.srv[i]); if (SUCCEEDED(hr)) hr = ID3D11Device_CreateUnorderedAccessView(dev, (ID3D11Resource *)SR.tex, &u, &SR.uav[i]); }
        if (SUCCEEDED(hr)) { SR.w = w; SR.h = h; LOG(log_s("screen space reflections: depth pyramid for "); log_u(w); log_s(" x "); log_u(h)); } }
    if (FAILED(hr) || !SR.ctx) { SR.bad = 1; SR.bw = w; SR.bh = h; LOG(log_s("screen space reflections: the game's own stay, error "); log_x((ULONG_PTR)(DWORD)hr)); return 0; }
    return 1;
}
static int ssr_pyramid(void)   /* 1 = made and bound */
{
    ID3D11ShaderResourceView *z; ID3D11Resource *res = NULL; ID3D11Device *dev = NULL;
    KcdSsrState saved; D3D11_RESOURCE_DIMENSION dim; D3D11_TEXTURE2D_DESC td; ID3D11ShaderResourceView **pp = (ID3D11ShaderResourceView **)(void *)(g_base + g_at[A_DEPTHSRV]); int ok;
    if (!g_at[A_DEPTHSRV] || !(z = *pp) || !readable((const BYTE *)z, 8) || !readable(*(const BYTE **)(void *)z, 64)) return 0;
    ID3D11ShaderResourceView_GetResource(z, &res); if (!res) return 0;
    ID3D11Resource_GetType(res, &dim); if (dim == D3D11_RESOURCE_DIMENSION_TEXTURE2D) ID3D11Texture2D_GetDesc((ID3D11Texture2D *)res, &td); ID3D11Resource_Release(res);
    if (dim != D3D11_RESOURCE_DIMENSION_TEXTURE2D || td.SampleDesc.Count != 1) return 0;
    ID3D11ShaderResourceView_GetDevice(z, &dev); if (!dev) return 0; ok = ssr_make(dev, td.Width, td.Height); ID3D11Device_Release(dev); if (!ok) return 0;
    kcd_ssr_begin(SR.ctx, &saved);
    kcd_ssr_pyramid(SR.ctx, SR.w, SR.h, SSR_MIPS, SR.copy, SR.half, z, SR.srv, SR.uav);
    if (saved.om.nuav && !SR.uas) { SR.uas = 1; LOG(log_s("screen space reflections: pixel UAVs bound")); }
    kcd_ssr_end(SR.ctx, &saved);
    ID3D11DeviceContext_PSSetShaderResources(SR.ctx, SSR_SLOT, 1, &SR.all); return 1;
}
#ifdef SSR_DUMP   /* test build only: SSRDump = N writes the finished reflection picture to a file, and the pass is timed on the graphics card */
static WCHAR g_dir[MAX_PATH + 32];
static volatile LONG g_dump; static LONG g_dumped;
static void ssr_dump(DWORD which, WCHAR ch)
{
    BYTE *t = *(BYTE **)(void *)(g_base + which); ID3D11ShaderResourceView *v; ID3D11Resource *res = NULL; ID3D11Texture2D *st = NULL; D3D11_TEXTURE2D_DESC td; D3D11_MAPPED_SUBRESOURCE m; WCHAR w[MAX_PATH + 40]; HANDLE f; DWORD n, hd[4]; int i;
    if (!t || !(v = *(ID3D11ShaderResourceView **)(void *)(t + 0xc0))) return;
    ID3D11ShaderResourceView_GetResource(v, &res); ID3D11Texture2D_GetDesc((ID3D11Texture2D *)res, &td); td.MipLevels = 1; td.ArraySize = 1; td.Usage = D3D11_USAGE_STAGING; td.BindFlags = 0; td.MiscFlags = 0; td.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
    if (SUCCEEDED(ID3D11Device_CreateTexture2D(SR.dev, &td, NULL, &st))) {
        ID3D11DeviceContext_CopySubresourceRegion(SR.ctx, (ID3D11Resource *)st, 0, 0, 0, 0, res, 0, NULL);
        if (SUCCEEDED(ID3D11DeviceContext_Map(SR.ctx, (ID3D11Resource *)st, 0, D3D11_MAP_READ, 0, &m))) {
            for (i = 0; g_dir[i]; i++) w[i] = g_dir[i]; w[i++] = '_'; w[i++] = 's'; w[i++] = 's'; w[i++] = ch; w[i++] = '.'; w[i++] = 'r'; w[i++] = 'a'; w[i++] = 'w'; w[i] = 0;
            f = CreateFileW(w, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL); hd[0] = td.Width; hd[1] = td.Height; hd[2] = (DWORD)td.Format; hd[3] = m.RowPitch;
            if (f != INVALID_HANDLE_VALUE) { WriteFile(f, hd, 16, &n, NULL); WriteFile(f, m.pData, m.RowPitch * td.Height, &n, NULL); CloseHandle(f); LOG(log_s("ssr dump "); log_u((UINT)g_dumped)); }
            ID3D11DeviceContext_Unmap(SR.ctx, (ID3D11Resource *)st, 0); }
        ID3D11Texture2D_Release(st); }
    ID3D11Resource_Release(res);
}
static volatile LONG g_hot; static LONG g_hotted; static BYTE g_new[65536];
static void ssr_load(void)   /* the ray march from KCDVoxelGI_ssr.dxbc, without a restart */
{
    WCHAR w[MAX_PATH + 40]; static const WCHAR e[] = L"_ssr.dxbc"; HANDLE f; DWORD n = 0; ID3D11PixelShader *ps = NULL; int i, k; HRESULT hr;
    for (i = 0; g_dir[i]; i++) w[i] = g_dir[i]; for (k = 0; e[k]; k++) w[i++] = e[k]; w[i] = 0;
    f = CreateFileW(w, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL); if (f == INVALID_HANDLE_VALUE) return; ReadFile(f, g_new, sizeof g_new, &n, NULL); CloseHandle(f);
    hr = g_cps(SR.dev, g_new, n, NULL, &ps); LOG(log_s("ssr shader from file, bytes "); log_u(n); log_s(", result "); log_x((ULONG_PTR)(DWORD)hr)); if (FAILED(hr)) return;
    EnterCriticalSection(&g_cs); for (i = 0; i < g_nps; i++) if (PS[i].v == V_SSR && !IsBadReadPtr(PS[i].at, 8)) { *PS[i].at = PS[i].stock; PS[i].ours = ps; } LeaveCriticalSection(&g_cs);
}
static struct { ID3D11Query *dj, *t[3]; int used; } TQ[8]; static UINT g_tq, g_tn; static ULONGLONG g_ts[2];
static void ssr_time(int k)
{
    D3D11_QUERY_DESC q = { D3D11_QUERY_TIMESTAMP, 0 }; D3D11_QUERY_DATA_TIMESTAMP_DISJOINT j; UINT64 a[3]; int i, n = (int)(g_tq & 7); if (!SR.ctx) return;
    if (k == 0) {
        if (!TQ[n].dj) { for (i = 0; i < 3; i++) ID3D11Device_CreateQuery(SR.dev, &q, &TQ[n].t[i]); q.Query = D3D11_QUERY_TIMESTAMP_DISJOINT; ID3D11Device_CreateQuery(SR.dev, &q, &TQ[n].dj); }
        if (TQ[n].used && ID3D11DeviceContext_GetData(SR.ctx, (ID3D11Asynchronous *)TQ[n].dj, &j, sizeof j, 0) == S_OK && !j.Disjoint) {
            for (i = 0; i < 3; i++) if (ID3D11DeviceContext_GetData(SR.ctx, (ID3D11Asynchronous *)TQ[n].t[i], &a[i], 8, 0) != S_OK) break;
            if (i == 3 && j.Frequency) { g_ts[0] += (a[1] - a[0]) * 1000000000ULL / j.Frequency; g_ts[1] += (a[2] - a[1]) * 1000000000ULL / j.Frequency; if (++g_tn == 200) { LOG(log_s("ssr time in ns: depth pyramid "); log_u((UINT)(g_ts[0] / 200)); log_s(", pass "); log_u((UINT)(g_ts[1] / 200)); log_s(", ours "); log_u((UINT)(g_ssr && g_on))); g_tn = 0; g_ts[0] = g_ts[1] = 0; } } }
        TQ[n].used = 1; ID3D11DeviceContext_Begin(SR.ctx, (ID3D11Asynchronous *)TQ[n].dj); }
    if (!TQ[n].dj || !TQ[n].used) return;
    ID3D11DeviceContext_End(SR.ctx, (ID3D11Asynchronous *)TQ[n].t[k]); if (k == 2) { ID3D11DeviceContext_End(SR.ctx, (ID3D11Asynchronous *)TQ[n].dj); g_tq++; }
}
#else
#define ssr_time(k) (void)0
#endif
static void *g_revz;   /* r_ReverseDepth: the ray march knows only the reversed depth the game uses by itself */
static void ssr_pass(void *a, void *b, void *c, void *d)
{
    BYTE *f = g_base + g_at[A_SSRPASS]; INT32 r; int i, on = g_ssr && g_on && !g_refused && !(g_revz && !((int (*)(void *))(*(void ***)g_revz)[2])(g_revz)), have = 0; ID3D11ShaderResourceView *none = NULL;
    if (f[27] == 0x39 && f[28] == 0x1d) { memcpy(&r, f + 29, 4); if (!*(volatile int *)(void *)(f + 33 + r)) on = 0; }   /* the pass starts with: cmp [r_SSReflections],0 */
    if (on) { EnterCriticalSection(&g_cs); for (i = 0; i < g_nps; i++) if (PS[i].v >= V_SSR && PS[i].ours) have |= 1 << (PS[i].v - V_SSR); LeaveCriticalSection(&g_cs); }
    ssr_time(0); if (on) on = have == 3 && ssr_pyramid();
    EnterCriticalSection(&g_cs); for (i = 0; i < g_nps; i++) if (PS[i].v >= V_SSR && PS[i].ours && !IsBadReadPtr(PS[i].at, 8) && (*PS[i].at == PS[i].stock || *PS[i].at == PS[i].ours)) InterlockedExchangePointer((void **)PS[i].at, on ? PS[i].ours : PS[i].stock); LeaveCriticalSection(&g_cs);
    ssr_time(1); ((void (*)(void *, void *, void *, void *))(void *)f)(a, b, c, d); ssr_time(2);
#ifdef SSR_DUMP
    if (SR.ctx && g_dump != g_dumped) { g_dumped = g_dump; ssr_dump(0x3787128, 'r'); ssr_dump(0x37873b8, '0'); }
    if (SR.ctx && g_hot != g_hotted) { g_hotted = g_hot; ssr_load(); }
#endif
    if (on) { ID3D11DeviceContext_PSSetShaderResources(SR.ctx, SSR_SLOT, 1, &none); if (!SR.said) { SR.said = 1; LOG(log_s("screen space reflections: AMD's ray march runs")); } }
}
