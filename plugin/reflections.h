/* ---- reflections while moving: DemosaicPS and UpScalePS throw the previous picture away once a point has moved 1/40 of the screen (40.0 in the code) and keep at most
 * 1 - 0.7 * smoothness of it. The known shaders get other numbers; ReflSpeed and ReflMin (thousandths) can be changed while the game runs. ---- */
#include "kcd_dxbc.h"
static const struct { ULONGLONG key; WORD speed[2], min; } PV[] = {
    { 0xf8253a4578b397a5ULL, { 8008, 8640 }, 8152 },   /* demosaicps_a597b378453a25f8 */
    { 0xba6ff8bb758dd691ULL, { 8016, 8648 }, 8160 },   /* demosaicps_91d68d75bbf86fba */
    { 0xc00a8451d7956be6ULL, { 5996, 0 }, 6120 },   /* upscaleps_e66b95d751840ac0 */
    { 0xa5ffb5f7279c9608ULL, { 6008, 0 }, 6132 },   /* upscaleps_08969c27f7b5ffa5 */
};
#define g_cps(dev, ...) ID3D11Device_CreatePixelShader(dev, __VA_ARGS__)
#include "refl_ps.h"   /* our own last reflection pass (shader/refl_upscale.hlsl), used for the two upscaleps above */
/* conetraceps variants of the reflection pass: they read the ray length from cb0[reg].y, the same value as the bounce light. ReflLength writes a number in its place. */
static const struct { ULONGLONG key; DWORD reg; } CT[] = { { 0x5517cfe1a791613eULL, 36 }, { 0x0fc623386a307759ULL, 36 }, { 0x250c1f923e424babULL, 37 }, { 0xd452d18116c49439ULL, 36 }, { 0x35781098d6b0d843ULL, 36 } };
#define V_CONE 100
typedef struct { float speed, min, a, b, rough, less, edge, len, sky, lod, lobe; } refl_t;
static const refl_t RSTOCK = { 40, .7f, 3, -.75f, 1, 0, 0, 0, 0, 0, 0 };
static CRITICAL_SECTION g_cs; static refl_t g_r = { 40, .7f, 3, -.75f, 1, 0, 0, 0, 0, 0, 0 };
static int refl_same(const refl_t *x, const refl_t *y) { const UINT *p = (const UINT *)x, *q = (const UINT *)y; unsigned i; for (i = 0; i < sizeof *x / 4; i++) if (p[i] != q[i]) return 0; return 1; }
typedef struct { ID3D11PixelShader **at, *stock, *ours; ID3D11Device *dev; const BYTE *code; DWORD len; int v; } ps_t;
static ps_t PS[64]; static int g_nps; static struct { BYTE *code; DWORD len; } g_code[256];   /* one copy of the game's code for each kind of shader */
/* operand cb0[reg].y or .x (3 dwords) -> the number (2 dwords), the freed dword becomes a nop after the instruction: all sizes stay the same. Returns the number of places. */
static int cone_len(BYTE *b, DWORD len, DWORD comp, DWORD reg, float v)
{
    DWORD n = *(DWORD *)(b + 28), i, o, *t, end, k, j, ln, op; int hits = 0;
    for (i = 0; i < n && 36 + i * 4 <= len; i++) {
        o = *(DWORD *)(b + 32 + i * 4); if (o + 16 > len || (*(DWORD *)(b + o) != 0x58454853 && *(DWORD *)(b + o) != 0x52444853)) continue;
        t = (DWORD *)(b + o + 8); end = t[1]; if (o + 8 + (ULONGLONG)end * 4 > len) return 0;
        for (j = 2; j < end; j += ln) {
            op = t[j] & 0x7ff; ln = op == 0x35 ? t[j + 1] : t[j] >> 24 & 0x7f; if (!ln || j + ln > end) return hits;
            if (op == 0x35 || (op >= 0x58 && op <= 0x6a)) continue;
            for (k = 1; k + 2 < ln; k++) if (t[j + k] == comp && !t[j + k + 1] && t[j + k + 2] == reg) {
                t[j + k] = 0x4001; memcpy(&t[j + k + 1], &v, 4); for (op = k + 2; op + 1 < ln; op++) t[j + op] = t[j + op + 1];
                t[j + ln - 1] = 0x0100003a; t[j] = (t[j] & ~0x7f000000u) | (ln - 1) << 24; hits++; break; }
        }
    }
    return hits;
}
/* environment picture times cb0[30].wwww (fixed) -> times cb0[16].wwww (green of the present sky colour). Only the variant with the picture has this place, exactly once. */
static int cone_sky(BYTE *b, DWORD len)
{
    DWORD i, at = 0, n = 0; for (i = 32; i + 12 <= len; i += 4) if (*(DWORD *)(b + i) == 0x208ff6 && !*(DWORD *)(b + i + 4) && *(DWORD *)(b + i + 8) == 30) { at = i; n++; }
    if (n == 1) *(DWORD *)(b + at + 8) = 16;
    return n == 1;
}
/* The spread of the rays is exp2(10 * smoothness + 1), the voxel size comes from spread * 0.0001 + cb0[reg].x. A steeper 10 = sharper rays, a higher 0.0001 = finer voxels, both only on
   smooth surfaces: on rough walls fine voxels put cold patches of sky light (seen through the opposite arch, Rattay). "lod" is reached at 60 % smoothness. Each place exactly once. */
static float pow2(float x) { int n = (int)x; float f = x - (float)n, r = 1 + f * (.6951f + f * (.2276f + f * .0773f)); while (n-- > 0) r *= 2; return r; }
static int cone_smooth(BYTE *b, DWORD len, DWORD reg, float lod, float steep)
{
    DWORD i, a = 0, na = 0, c = 0, nc = 0; float v;
    for (i = 32; i + 20 <= len; i += 4) { const DWORD *q = (const DWORD *)(b + i); if (q[0] != 0x4001) continue;
        if (q[1] == 0x41200000 && q[2] == 0x4001 && q[3] == 0x3f800000) { a = i + 4; na++; }
        if (q[1] == 0x38d1b717 && q[2] == 0x20800a && !q[3] && q[4] == reg) { c = i + 4; nc++; } }
    if (na != 1 || nc != 1) return 0;
    v = 10 + steep; memcpy(b + a, &v, 4); if (lod > 0) { v = lod / pow2(.6f * v + 1); memcpy(b + c, &v, 4); }
    return 1;
}
static ID3D11PixelShader *ssr_shader(const ps_t *s);
static ID3D11PixelShader *ps_build(const ps_t *s, const refl_t *r)   /* our version of a shader; needs no lock */
{
    int own = s->v >= 2 && s->v < V_CONE, k; DWORD len = own ? sizeof refl_ps : s->len; BYTE *b; ID3D11PixelShader *ps = NULL; HRESULT hr;
    if (s->v >= 200) return ssr_shader(s);
    if (!(b = HeapAlloc(GetProcessHeap(), 0, len))) return NULL;
    if (own) { static const WORD at[7] = { RP_SPEED, RP_MIN, RP_CUT_A, RP_CUT_B, RP_ROUGH, RP_DELTA, RP_EDGE }; memcpy(b, refl_ps, len); for (k = 0; k < 7; k++) memcpy(b + at[k], (const float *)r + k, 4); }
    else if (s->v >= V_CONE) {
        DWORD reg = CT[s->v - V_CONE].reg; memcpy(b, s->code, len); k = r->len > 0 ? cone_len(b, len, 0x20801a, reg, r->len) : 0;
        if (r->len > 0 && k < 5) { HeapFree(GetProcessHeap(), 0, b); LOG(log_s("ray shader: only "); log_u((ULONGLONG)k); log_s(" places, left alone")); return NULL; }
        if ((r->lod > 0 || r->lobe > 0) && !cone_smooth(b, len, reg, r->lod, r->lobe)) LOG(log_s("ray shader: places of voxel size and ray spread not found"));
        if (r->sky == 1 && reg == 37 && !cone_sky(b, len)) LOG(log_s("ray shader: place of the environment picture not found")); }
    else { memcpy(b, s->code, len); for (k = 0; k < 2; k++) if (PV[s->v].speed[k]) memcpy(b + PV[s->v].speed[k], &r->speed, 4); memcpy(b + PV[s->v].min, &r->min, 4); }
    dxbc_sum(b, len); hr = g_cps(s->dev, b, len, NULL, &ps); HeapFree(GetProcessHeap(), 0, b);
    if (FAILED(hr)) { LOG(log_s("reflection shader refused "); log_x((ULONG_PTR)(DWORD)hr)); return NULL; }
    return ps;
}
static int ps_live(const ps_t *s) { return !IsBadReadPtr(s->at, 8) && (*s->at == s->stock || (s->ours && *s->at == s->ours)); }   /* the game still has it (both pointers are held by us, so their addresses are not used again) */
static void ps_swap(ps_t *s, ID3D11PixelShader *ps)   /* inside g_cs. ssr_pass puts its two in place itself. The one before stays alive, the render thread may just be using it */
{
    if (!ps) return;
    if (s->v >= 200) { if (s->ours) ID3D11PixelShader_Release(ps); else s->ours = ps; return; }
    if (!ps_live(s)) { ID3D11PixelShader_Release(ps); return; }
    ID3D11PixelShader_AddRef(ps); InterlockedExchangePointer((void **)s->at, ps); s->ours = ps;   /* one reference is the game's: it releases what stands there */
}
static unsigned ssr_kind(ULONGLONG key);   /* 0 = none, else 200 + kind */
static HRESULT STDMETHODCALLTYPE hook_cps(ID3D11Device *dev, const void *code, SIZE_T len, ID3D11ClassLinkage *l, ID3D11PixelShader **out)
{
    HRESULT hr = g_cps(dev, code, len, l, out); ULONGLONG key; unsigned v; int i;
    if (FAILED(hr) || !out || !*out || !code || len < 32) return hr;
    memcpy(&key, (const BYTE *)code + 4, 8); for (v = 0; v < sizeof PV / sizeof PV[0] && PV[v].key != key; v++) ;
    if (v == sizeof PV / sizeof PV[0]) { for (v = 0; v < sizeof CT / sizeof CT[0] && CT[v].key != key; v++) ; if (v == sizeof CT / sizeof CT[0]) { v = ssr_kind(key); if (!v) return hr; } else v += V_CONE; }
    EnterCriticalSection(&g_cs); for (i = 0; i < g_nps && PS[i].at != out; i++) ;
    if (i == 64) for (i = 0; i < 64 && ps_live(&PS[i]); i++) ;   /* the place of one the game has thrown away */
    if (!g_code[v].code && (g_code[v].code = HeapAlloc(GetProcessHeap(), 0, len))) { memcpy(g_code[v].code, code, len); g_code[v].len = (DWORD)len; }
    if (i < 64 && g_code[v].code && g_code[v].len == len) {
        ID3D11PixelShader_AddRef(*out); PS[i].at = out; PS[i].stock = *out; PS[i].ours = NULL; PS[i].dev = dev; PS[i].v = (int)v; PS[i].len = (DWORD)len; PS[i].code = g_code[v].code; if (i == g_nps) g_nps++;
        LOG(log_s("reflection shader "); log_x((ULONG_PTR)key)); if (v >= 200 || !refl_same(&g_r, &RSTOCK)) ps_swap(&PS[i], ps_build(&PS[i], &g_r)); }
    else LOG(log_s("reflection shader left alone, too many: "); log_x((ULONG_PTR)key));
    LeaveCriticalSection(&g_cs); return hr;
}
#include "ssr.h"
static unsigned ssr_kind(ULONGLONG key) { unsigned i; for (i = 0; i < sizeof ST / sizeof ST[0]; i++) if (ST[i].key == key) return V_SSR + (unsigned)ST[i].kind; return 0; }
static ID3D11PixelShader *ssr_shader(const ps_t *s)   /* put in place by ssr_pass */
{
    int comp = s->v == V_SSR + 1; HRESULT hr; ID3D11PixelShader *ps = NULL; if (s->ours) return NULL;
    hr = g_cps(s->dev, comp ? ssr_comp : ssr_trace, comp ? sizeof ssr_comp : sizeof ssr_trace, NULL, &ps);
    if (FAILED(hr)) { LOG(log_s("screen space reflection shader refused "); log_x((ULONG_PTR)(DWORD)hr)); return NULL; }
    ID3D11PixelShader_AddRef(ps); return ps;   /* one for us, one for the game, which releases what stands in its place */
}
static void refl_read(refl_t *r)
{
    float lo = (float)ini(L"ReflCutoff", 5), hi = (float)ini(L"ReflFull", 35), m = (float)ini(L"ReflMirror", 100) / 100;
    *r = RSTOCK; r->speed = (float)ini(L"ReflSpeed", 40); r->min = (float)ini(L"ReflMin", 700) / 1000.0f; if (hi < lo + 1) hi = lo + 1;
    if (lo != 25 || hi != 58) { r->a = 100 / (hi - lo); r->b = -lo / (hi - lo); }
    r->rough = (float)ini(L"ReflBoost", 100) / 100; r->less = m - r->rough; r->edge = (float)ini(L"ReflEdge", 0) / 100; r->len = (float)ini(L"ReflLength", 0); r->sky = (float)ini(L"ReflSky", 1); 
    { static const BYTE D[3] = { 0, 16, 32 }, S[3] = { 0, 17, 33 }; int q = ini(L"Reflections", 2), d = ini(L"ReflDetail", -1), k = ini(L"ReflSharp", -1); if (q < 0 || q > 2) q = 2; r->lod = (float)(d < 0 ? D[q] : d) / 16; r->lobe = (float)(k < 0 ? S[q] : k) / 10; }
}
static void ps_settings(void)
{
    refl_t r; int i; refl_read(&r); if (refl_same(&r, &g_r)) return;
    static ps_t now[64]; int n; ID3D11PixelShader *ps;   /* made outside the lock: the render thread needs it twice per picture */
    EnterCriticalSection(&g_cs); g_r = r; n = g_nps; memcpy(now, PS, sizeof now); LeaveCriticalSection(&g_cs);
    for (i = 0; i < n; i++) if (now[i].v < 200 && (ps = ps_build(&now[i], &r))) {
        EnterCriticalSection(&g_cs); if (PS[i].at == now[i].at && PS[i].stock == now[i].stock) ps_swap(&PS[i], ps); else ID3D11PixelShader_Release(ps); LeaveCriticalSection(&g_cs); }
    LOG(log_s("reflections: new values, shaders "); log_u((ULONGLONG)g_nps));
}
static void ps_install(void)   /* the one place where the engine creates pixel shaders (203902f..2039044): add rax,8 ; mov r10,[rcx] ; mov [rsp+20h],rax ; call [r10+78h] ; jmp. Until TEST 8 this was a hook in the D3D11 table, made with a second device: that hangs the game on Proton at the first level load */
{
    static const BYTE old[12] = { 0x4c,0x8b,0x11, 0x48,0x89,0x44,0x24,0x20, 0x41,0xff,0x52,0x78 };
    BYTE now[12] = { 0x48,0x89,0x44,0x24,0x20, 0x66,0x90, 0xe8,0,0,0,0 }, *p; void *f = (void *)hook_cps; INT32 r;
    if (!ini(L"Shaders", 1)) { LOG(log_s("reflection shaders: left alone")); return; }
    if (!(p = jump_to(f))) return;
    r = (INT32)(p - (g_base + g_at[A_CREATEPS] + 12)); memcpy(now + 8, &r, 4);   /* our call ends where the game's ended: a thread that is inside it right now comes back to whole code */
    put(g_at[A_CREATEPS], old, now, 12, "reflection shaders");
}
