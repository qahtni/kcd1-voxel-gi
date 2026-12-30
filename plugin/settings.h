/* ---- settings: C3DEngine::LoadTISettings puts the level's values into the cvars; ours go in right behind it, and again whenever the ini changes ---- */
#define AT_TI g_at[A_TI]
typedef struct { const WCHAR *name; WORD at; BYTE isf; const char *preset[3]; } set_t;
static const set_t SET[] = {
    { L"LowSpecMode", 0x854, 0, { "3", "2", "2" } }, { L"ConeMaxLength", 0x838, 1, { "16", "16", "16" } }, { L"DiffuseConeWidth", 0x834, 1, { "32", "32", "12" } },
    { L"RsmConeMaxLength", 0x8e8, 1, { "6", "6", "12" } }, { L"NumberOfBounces", 0x820, 0, { "1", "1", "2" } },
    { L"ResScaleBase", 0x7b4, 0, { "0", "0", "0" } }, { L"HalfresKernel", 0x858, 0, { 0 } }, { L"SunRSMInject", 0x874, 0, { "1", "1", "1" } }, { L"Reflect_Vox_Max", 0x8f8, 0, { 0 } },
    { L"InjectionMultiplier", 0x808, 1, { 0 } }, { L"Saturation", 0x824, 1, { 0 } }, { L"PropagationBooster", 0x828, 1, { 0 } }, { L"DiffuseAmplifier", 0x81c, 1, { 0 } },
    { L"DiffuseBias", 0x82c, 1, { 0 } }, { L"SkyColorMultiplier", 0x80c, 1, { 0 } }, { L"EmissiveMultiplier", 0x7c4, 1, { 0 } }, { L"PointLightsMultiplier", 0x7c0, 1, { 0 } },
    { L"SpecularAmplifier", 0x83c, 1, { 0 } }, { L"Specular_Sev", 0x90c, 1, { 0 } }, { L"SSDepthTrace", 0x878, 1, { 0 } }, { L"TemporalFilteringBase", 0x920, 1, { 0 } },
    { L"MinNodeSize", 0x84c, 1, { 0 } }, { L"VoxelizaionLODRatio", 0x860, 1, { 0 } },
};
#define S_SPEC 0     /* LowSpecMode, ConeMaxLength, ResScaleBase in the table */
#define S_LENGTH 1
#define S_RES 5
#define NSET ((int)(sizeof SET / sizeof SET[0]))
static UINT g_want[NSET], g_orig[NSET]; static BYTE g_has[NSET], g_put[NSET];
static int g_refused;   /* a hook is missing: nothing of ours is switched on, whatever menu, key and ini say */
static int g_on = 1, g_mode = 2, g_light = 1, g_light0, g_key; static volatile LONG g_wanton = 1, g_change; static volatile LONG g_loads; static CRITICAL_SECTION g_scs;
static volatile UINT *cvar(DWORD at) { BYTE *cv = *(BYTE *volatile *)(g_base + AT_CVARS); return cv ? (volatile UINT *)(cv + at) : NULL; }
/* The game reads the sun's bounce from the sun shadow map (sharp, true colours) only in mode 0: cmp dword [rbx+mode],0 ; jne no. In mode 2 the voxels alone carry it, and under arches they lose nearly all of it.
   SunBounce = 1: that test becomes "is this the diffuse pass": test r8b,r8b ; je no. Eight bytes on an eight byte boundary = one write, so it can change while the game runs. Needs the shadow map, which mode 2 draws with SunRSMInject = 1. */
static void sun_bounce(int on)
{
    static const BYTE old[8] = { 0x39,0xb3,0xd0,0x17,0,0, 0x0f,0x85 }, now[8] = { 0x45,0x84,0xc0, 0x0f,0x1f,0, 0x0f,0x84 };
    flag8(g_at[A_SUNFLAG], old, now, on, "sun bounce from the shadow map");
}
/* Sky light in mode 2 comes from the level's environment cube map, which is nearly black early in the morning and at night, so shade outdoors turned black. Mode 0 takes the sky colour of the time of day.
   SkyLight = 1: cmp dword [rcx+mode],0 ; je no cube map  becomes  test r8b,r8b ; jne no cube map (r8b = diffuse pass). Reflections keep the cube map. */
static void sky_light(int on)   /* 0 = game, 1 = bounce light with the sky colour, 2 = reflections too */
{
    static const BYTE old[8] = { 0x39,0xb1,0xd0,0x17,0,0, 0x0f,0x84 }, now[8] = { 0x45,0x84,0xc0, 0x0f,0x1f,0, 0x0f,0x85 };
    static const BYTE lead[9] = { 0x48,0x39,0xb1,0x54,0x05,0,0, 0x0f,0x85 }; static DWORD at; const BYTE *s = g_base + g_at[A_SUNFLAG], *p; INT32 r; int i;
    if (!g_at[A_SUNFLAG]) return;
    if (!at) for (p = s - 16; p > s - 320 && !at; p--) {   /* a little above the sun's place in the same function: cmp [rcx+554h],rsi ; jne there */
        for (i = 0; i < 9 && p[i] == lead[i]; i++) { }
        if (i == 9) { memcpy(&r, p + 9, 4); at = (DWORD)(p + 13 + r - g_base); for (i = 0; i < 6; i++) if (g_base[at + i] != old[i]) { at = 0; break; } } }
    if (!at) { LOG(log_s("sky light: place not found")); return; }
    { static const BYTE all[8] = { 0x39,0xc0, 0x0f,0x1f,0x40,0, 0x0f,0x84 }; static int is; const BYTE *b[3] = { old, now, all };   /* cmp eax,eax ; je */
      if (on != is) { flag8(at, b[is], b[on], 1, on == 2 ? "sky light of the time of day, reflections too" : on ? "sky light of the time of day" : "sky light as in the game"); if (g_base[at] == b[on][0] && g_base[at + 1] == b[on][1]) is = on; } }
}
/* Hair, eyes, glass and water are drawn by forward shaders. They get the mode as a number in PB_SvoParams4.y (the deferred shaders do not read it) and in mode 2 add the voxel reflections without multiplying them by the
   material's reflectance: glowing hair. ReflHair = 0: that number is 1 in mode 2 too (same bounce light, their own reflections): cmp eax,edi ; jle one  becomes  cmp eax,edi ; nop ; jmp one. Mode 0 does not come here. */
static void forward_own(int on)
{
    BYTE old[8] = { 0x3b,0xc7, 0x0f,0x8e }, now[8] = { 0x3b,0xc7, 0x90,0xe9 };
    const BYTE *s = g_base + g_at[A_FORWARD]; INT32 r; DWORD at;   /* there: mov eax,[rbx+mode] ; test eax,eax ; jne to the place */
    if (!g_at[A_FORWARD]) return;
    if (s[0] != 0x8b || s[6] != 0x85 || s[7] != 0xc0 || s[8] != 0x0f || s[9] != 0x85) { LOG(log_s("hair: other code, not changed")); return; }
    memcpy(&r, s + 10, 4); at = (DWORD)(s + 14 + r - g_base);
    if (!readable(g_base + at, 8)) return;
    memcpy(old + 4, g_base + at + 4, 4); memcpy(now + 4, old + 4, 4);
    flag8(at, old, now, on, "hair, eyes, glass and water keep their own reflections");
}
static volatile LONG g_ssr;
#ifdef SSR_DUMP
static volatile LONG g_dump, g_hot;
#endif
static void read_settings(void)
{
    static int on = -1; WCHAR w[32]; int i, k, p = ini(L"Preset", 1); if (p < 0 || p > 3) p = 1;
    for (i = 0; i < NSET; i++) {
        const char *q = p >= 1 && p <= 3 ? SET[i].preset[p - 1] : NULL;
        GetPrivateProfileStringW(L"Settings", SET[i].name, L"", w, 32, g_ini); g_has[i] = (BYTE)number(w, SET[i].isf, &g_want[i]);
        if (!g_has[i] && q) { for (k = 0; q[k]; k++) w[k] = (WCHAR)q[k]; w[k] = 0; g_has[i] = (BYTE)number(w, SET[i].isf, &g_want[i]); k = 0; } else k = g_has[i];
        if (i == S_LENGTH && !k && (k = ini(L"Distance", 40)) > 0) { float m = (float)k; memcpy(&g_want[i], &m, 4); g_has[i] = 1; } }
    g_light = ini(L"UpdateLight", 1); g_key = ini(L"Key", 122); if ((k = ini(L"On", 1) != 0) != on) { on = k; g_wanton = k; }   /* only when the file says something new: the key must hold when another line changes */
    sun_bounce(ini(L"SunBounce", 1)); sky_light(!ini(L"SkyLight", 1) ? 0 : ini(L"ReflSky", 1) == 2 ? 2 : 1); forward_own(!ini(L"ReflHair", 0)); g_ssr = ini(L"SSR", 1);
#ifdef SSR_DUMP
    g_dump = ini(L"SSRDump", 0); g_hot = ini(L"SSRLoad", 0);
#endif
   
}
#define AT_BUILDING g_at[A_BUILDING]   /* voxel blocks being built or loaded right now */
static int building(void) { return *(volatile int *)(g_base + AT_BUILDING); }
static UINT g_bounce; static int g_dirty;   /* the bounces mode 0 cannot have; blocks without colours are in memory */
static void apply(int loaded)   /* main thread only: the mode must not change while a block is being built (its layers are made by mode) */
{
    int i, n = 0; volatile UINT *v; EnterCriticalSection(&g_scs);
    if (!cvar(0)) { LeaveCriticalSection(&g_scs); return; }
    if (loaded) g_bounce = 0; else if (g_on && g_bounce) { *cvar(0x820) = g_bounce; g_bounce = 0; }
    if (g_on && g_mode >= 0) *cvar(0x804) = (UINT)g_mode;   /* on: the mode first, off: the mode last. KCDDLSS (another thread) keeps its GIFullRes values off these settings while the mode is above 0 */
    if (g_on && !g_refused) {   /* the game divides the picture size by the sum of these two and does not check for 0 */
        int k = 0, low = 0; for (i = 0; i < 2; i++) { int s = i ? S_RES : S_SPEC, x = (int)(g_has[s] ? g_want[s] : g_put[s] ? g_orig[s] : *cvar(SET[s].at)); k += x; if (!i) low = x < 0; }   /* below 0 crashes too: a second divisor is ResScaleAir + LowSpecMode */
        if (low || k < 1 || k > 16) { g_want[S_SPEC] = 3; g_want[S_RES] = 0; g_has[S_SPEC] = g_has[S_RES] = 1; LOG(log_s("LowSpecMode + ResScaleBase must be 1 to 16, LowSpecMode not below 0: 3 + 0 used")); } }
    for (i = 0; i < NSET; i++) { v = cvar(SET[i].at);
        if (!g_put[i]) g_orig[i] = *v;   /* the game's own value */
        if (g_on && !g_refused && g_has[i]) { if (*v != g_want[i]) n++; *v = g_want[i]; g_put[i] = 1; } else if (g_put[i]) { if (*v != g_orig[i]) n++; *v = g_orig[i]; g_put[i] = 0; } }
    if (loaded) g_light0 = (int)*cvar(0x840);
    if (g_mode >= 0 && !g_on) *cvar(0x804) = 0;
    if (!g_on) { *cvar(0x840) = (UINT)g_light0; if ((int)*cvar(0x820) > 1) { g_bounce = *cvar(0x820); *cvar(0x820) = 1; } }   /* mode 0 has one bounce at most; the level load saw mode 2 */
    LeaveCriticalSection(&g_scs);
    LOG(log_s(loaded ? "level loaded: " : g_on ? "settings: " : "switched off, mode 0: "); log_u((ULONGLONG)n); log_s(" values changed"));
}
static int drifted(void)   /* Options > Apply (and other mods) write the game's own values over ours without a level load: 1 = write ours again */
{
    static int times; int i, n = 0; volatile UINT *v;
    if (!g_on || g_change || !cvar(0) || times > 50) return 0;
    for (i = 0; i < NSET; i++) if (g_put[i] && *(v = cvar(SET[i].at)) != g_want[i]) { g_orig[i] = *v; n++; }
    if (g_mode >= 0 && (int)*cvar(0x804) != g_mode) n++;
    if (n) { LOG(log_s("settings changed from outside: "); log_u((ULONGLONG)n); log_s(++times > 50 ? ", too often: left alone from now on" : ", written again")); if (times > 50) n = 0; }
    return n;
}
static void light_tick(void)   /* every frame: the game does one full refresh each time UpdateLighting goes from 0 to 1 */
{
    static DWORD next, off; static int init; DWORD now = GetTickCount(); volatile UINT *u = cvar(0x840), *m = cvar(0x804);
    if (!init) { next = off = now; init = 1; }
    if (!g_on || !u || (int)*m <= 0) return;
    if (g_light == 1) { if (!*u) *u = 1; }
    else if (g_light >= 2) { if (*u) { if ((LONG)(now - off) >= 0) *u = 0; } else if ((LONG)(now - next) >= 0) { *u = 1; off = now + 200; next = now + (DWORD)g_light * 1000; } }
    else if (*u != (UINT)g_light0) *u = (UINT)g_light0;
}
static void load_ti(void *a, void *b)
{
    int i; EnterCriticalSection(&g_scs);   /* the game's own values back first, so what stands there afterwards is the game's or the level's */
    if (cvar(0)) { for (i = 0; i < NSET; i++) if (g_put[i]) { *cvar(SET[i].at) = g_orig[i]; g_put[i] = 0; } if (g_loads) *cvar(0x840) = (UINT)g_light0; }   /* the level does not write UpdateLighting */
    ((void (*)(void *, void *))(g_base + AT_TI))(a, b); apply(1); g_dirty = !g_on && g_mode > 0;   /* the whole level is built inside one per-frame step, frame() cannot see it */
    LeaveCriticalSection(&g_scs); InterlockedIncrement(&g_loads);
}
static void key_tick(void)
{
    static int down; DWORD pid = 0; int d; if (g_key <= 0 || g_key > 255) return;
    d = (GetAsyncKeyState(g_key) & 0x8000) != 0; if (d && !down) { GetWindowThreadProcessId(GetForegroundWindow(), &pid); if (pid == GetCurrentProcessId()) { g_wanton = !g_wanton; InterlockedExchange(&g_change, 1); } }
    down = d;
}
