/* ---- export: the per-frame voxel update (0x55c5b4) is the place where the engine's exporter may run: main thread, level complete ---- */
#define AT_FRAME g_at[A_FRAME]
#define AT_FRAMECALL g_at[A_FRAMECALL]
#define AT_EXPORT g_at[A_EXPORT]
static volatile LONG g_mload, g_mfail, g_mlate; static DWORD g_main; static int g_export, g_sized, g_hold, g_short; static volatile LONG g_exp; static WCHAR g_dir[MAX_PATH + 32]; static ULONGLONG g_expsum; static int g_expn;
static ULONG_PTR ar_none(void) { return 0; }
static int ar_update(void *self, const char *name, const void *data, UINT size, UINT method, int level)
{
    WCHAR w[2 * MAX_PATH]; const char *b = name, *q; int n, k; HANDLE h; DWORD done = 0; (void)self; (void)method; (void)level;
    for (q = name; *q; q++) if (*q == '\\' || *q == '/') b = q + 1;
    for (n = 0; g_dir[n]; n++) w[n] = g_dir[n];
    w[n++] = L'\\'; for (k = 0; b[k] && k < 100; k++) w[n++] = (WCHAR)b[k];
    w[n] = 0; h = CreateFileW(w, GENERIC_WRITE, FILE_SHARE_READ, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h != INVALID_HANDLE_VALUE) { WriteFile(h, data, size, &done, NULL); CloseHandle(h); }
    g_expsum += done; if (done == size) g_expn++; else g_short++; LOG(log_s("export: "); log_s(b); log_s(" "); log_u(done); log_s(" of "); log_u(size); log_s(" bytes, files "); log_u((ULONGLONG)g_expn); log_s(", MB "); log_u(g_expsum >> 20)); return 0;
}
static void *g_vt[64], *g_ar[4];
/* ---- export of one 256 m area: the engine builds block after block on one core; here all blocks of one tree level are built at the same time (BuildVoxels is made for more than one thread:
   the engine has two of its own), then the engine's own export finds them ready and only writes them. Creating children (and loading meshes) stays on the main thread. */
#define AT_BUILD g_at[A_BUILD]
#define AT_CHILDS g_at[A_CHILDS]
#define AT_SAVENODE g_at[A_SAVENODE]
typedef struct { void **v; int n, cap; } LIST;
static LIST g_lv; static volatile LONG g_next, g_active; static HANDLE g_go, g_done; static int g_threads, g_t[4]; static LONG g_built;
static void add(LIST *l, void *p) { if (l->n == l->cap) { int c = l->cap ? 2 * l->cap : 4096; l->v = l->v ? HeapReAlloc(GetProcessHeap(), 0, l->v, c * sizeof(void *)) : HeapAlloc(GetProcessHeap(), 0, c * sizeof(void *)); l->cap = c; } l->v[l->n++] = p; }
static void build_some(void) { LONG i; while ((i = InterlockedIncrement(&g_next) - 1) < g_lv.n) { BYTE *seg = *(BYTE **)((BYTE *)g_lv.v[i] + 0x30); if (*(volatile int *)(seg + 0xa0) == 1) ((void (*)(void *))(g_base + AT_BUILD))(seg); } }
static DWORD WINAPI builder(LPVOID a) { (void)a; for (;;) { WaitForSingleObject(g_go, INFINITE); build_some(); if (!InterlockedDecrement(&g_active)) SetEvent(g_done); } return 0; }
static void prebuild(void *root)
{
    LIST nx = { 0 }; int i, k; BYTE *cv = *(BYTE **)(g_base + AT_CVARS);
    g_lv.n = 0; add(&g_lv, root);
    while (g_lv.n) {
        for (i = 0; i < g_lv.n; i++) { BYTE *seg = *(BYTE **)((BYTE *)g_lv.v[i] + 0x30); if (seg && *(int *)(seg + 0xa0) != 2) { InterlockedIncrement((volatile LONG *)(g_base + AT_BUILDING)); *(int *)(seg + 0xa0) = 1; } }
        g_next = 0; g_active = g_threads; if (g_threads) { ResetEvent(g_done); ReleaseSemaphore(g_go, g_threads, NULL); } build_some(); if (g_threads) WaitForSingleObject(g_done, INFINITE);
        nx.n = 0;
        for (i = 0; i < g_lv.n; i++) {
            BYTE *node = g_lv.v[i], *seg = *(BYTE **)(node + 0x30), **ch; ULONG_PTR none[2] = { 0, 0 }; if (!seg) continue;
            if (*(int *)(seg + 0xa0) == 1) { ((void (*)(void *, void *, UINT))(*(void ***)seg)[3])(seg, none, 0); g_built++; }
            if (*(int *)(cv + 0x800) && *(int *)(seg + 0xa0) == 2 && (seg[0x116] || *(float *)(seg + 0x70) - *(float *)(seg + 0x64) > *(float *)(cv + 0x7a4) || *(int *)(cv + 0x8e4))) ((void (*)(void *))(g_base + AT_CHILDS))(node);
            if ((ch = *(BYTE ***)(node + 0x18))) for (k = 0; k < 8; k++) if (ch[k]) add(&nx, ch[k]); }
        { LIST t = g_lv; g_lv = nx; nx = t; }
    }
    if (nx.v) HeapFree(GetProcessHeap(), 0, nx.v);
}
static int save_tile(float *node, void *arr, int *count, void *ar)   /* instead of the call at 17b0e6b: one 256 m area */
{
    int x = (int)node[0] / 256, y = (int)node[1] / 256; if (x < g_t[0] || x > g_t[1] || y < g_t[2] || y > g_t[3]) return 0;
    if (g_threads >= 0) prebuild(node);
    return ((int (*)(void *, void *, int *, void *))(g_base + AT_SAVENODE))(node, arr, count, ar);
}
static void save_size(void)   /* CVoxelSegment::SaveVoxels makes room for one layer but writes three in modes 1 and 2: lea eax,[rdi+4] ; imul eax,[rsi+1a4h] -> with 3 * rdi */
{
    static const BYTE old[10] = { 0x8d,0x47,0x04, 0x0f,0xaf,0x86,0xa4,0x01,0,0 }, th[12] = { 0x8d,0x44,0x7f,0x04, 0x0f,0xaf,0x86,0xa4,0x01,0,0, 0xc3 };
    BYTE now[10] = { 0xe8, 0,0,0,0, 0x0f,0x1f,0x44,0,0 }, *p; INT32 r; if (!(p = emit(th, 12))) return;
    r = (INT32)(p - (g_base + g_at[A_SAVESIZE] + 5)); memcpy(now + 1, &r, 4); g_sized = put(g_at[A_SAVESIZE], old, now, 10, "export: room for three layers");
}
static UINT mesh_state(BYTE *o)   /* the export only skips meshes that are not loaded: load them here and wait (CStatObj::StartStreaming(finish now), vtable slot 1; state at +1ch: 0 no, 1 loading, 2 ready; stream at +188h) */
{
    volatile UINT *st = (volatile UINT *)(o + 0x1c);
    if (g_exp == 2 && *st != 2 && (*(UINT *)(o + 0x16c) & 2)) {
        if (GetCurrentThreadId() != g_main) { InterlockedIncrement(&g_mlate); return *st; }   /* loading works on the main thread only */
        if (*st == 0) ((void (*)(void *, ULONG_PTR, void *))(*(void ***)o)[1])(o, 1, NULL);
        if (*st == 1 && *(void **)(o + 0x188)) { void *t = *(void **)(o + 0x188); ((void (*)(void *, INT_PTR))(*(void ***)t)[8])(t, -1); }
        if (*st == 2) InterlockedIncrement(&g_mload); else InterlockedIncrement(&g_mfail); }
    return *st;
}
static void load_meshes(void)   /* 178df64: mov eax,[rcx+1ch] ; mov [rsp+74h],eax -> thunk with mesh_state(rcx) */
{
    static const BYTE old[7] = { 0x8b,0x41,0x1c, 0x89,0x44,0x24,0x74 };
    BYTE now[7] = { 0xe8, 0,0,0,0, 0x66,0x90 }, th[32] = { 0x51, 0x48,0x83,0xec,0x20, 0x48,0xb8, 0,0,0,0,0,0,0,0, 0xff,0xd0, 0x48,0x83,0xc4,0x20, 0x59, 0x89,0x44,0x24,0x7c, 0xc3 }, *p; INT32 r; void *f = (void *)mesh_state;
    memcpy(th + 7, &f, 8); if (!(p = emit(th, 32))) return;
    r = (INT32)(p - (g_base + g_at[A_MESH] + 5)); memcpy(now + 1, &r, 4); put(g_at[A_MESH], old, now, 7, "export: missing meshes are loaded");
}
static const BYTE EXPORT_ONLY[] = { A_PUTOFF, A_EXPORT, A_BUILD, A_CHILDS, A_SAVENODE, A_SAVECALL, A_SAVESIZE, A_MESH, A_PACK };   /* places that only the export needs */
static int can_export(void) { unsigned i; for (i = 0; i < sizeof EXPORT_ONLY; i++) if (!g_at[EXPORT_ONLY[i]]) return 0; return 1; }
static void export_run(void)   /* main thread, no block is being built */
{
    int i; DWORD t = GetTickCount(); g_main = GetCurrentThreadId(); g_mload = g_mfail = g_mlate = 0; g_built = 0; g_expsum = 0; g_expn = 0; g_short = 0; g_thin = ini(L"ThinUp", 8); g_dither = ini(L"Dither", 0); g_t[0] = ini(L"TileX0", 0); g_t[1] = ini(L"TileX1", 15); g_t[2] = ini(L"TileY0", 0); g_t[3] = ini(L"TileY1", 15); InterlockedExchange(&g_exp, 2); for (i = 0; i < 64; i++) g_vt[i] = (void *)ar_none;
    g_vt[3] = (void *)ar_update; g_ar[0] = g_vt; CreateDirectoryW(g_dir, NULL); LOG(log_s("export: start, mode "); log_u(*cvar(0x804)); log_s(", streaming "); log_u(*cvar(0x87c)); log_s(", meshes on demand "); log_u(*cvar(0x254)); log_s(", objects on demand "); log_u(*cvar(0x258)); log_s(", colours "); log_u(*cvar(0x880)); log_s(", KB per area "); log_u(*cvar(0x7ac)); log_s(", tries for missing meshes "); log_u(*cvar(0x7d0)); log_s(", weak opacity kept from "); log_u((ULONGLONG)g_thin); log_s(", dither "); log_u((ULONGLONG)g_dither));
    { volatile UINT *root = cvar(0x7ec); UINT was = *root; *root = 0;   /* e_svoRootless: the tree would cover the first 512 m only */
    ((void (*)(void *, void *))(g_base + AT_EXPORT))(NULL, g_ar); *root = was; }
    LOG(log_s("export: finished, seconds "); log_u((GetTickCount() - t) / 1000); log_s(", areas put off because a mesh was missing (should be 0) "); log_u(*(volatile UINT *)(g_base + g_at[A_PUTOFF])); log_s(", meshes loaded "); log_u((ULONGLONG)g_mload); log_s(", failed "); log_u((ULONGLONG)g_mfail); log_s(", too late "); log_u((ULONGLONG)g_mlate); log_s(", blocks built "); log_u((ULONGLONG)g_built); log_s(", files not complete "); log_u((ULONGLONG)g_short)); InterlockedExchange(&g_exp, 3);
}
static void export_start(void)   /* once, at the start of the game */
{
    int i; SYSTEM_INFO si; GetSystemInfo(&si); save_size(); load_meshes(); colours(1); g_threads = ini(L"Threads", -1); if (g_threads < 0) g_threads = (int)si.dwNumberOfProcessors - 3; if (g_threads > 60) g_threads = 60; if (g_threads < 0) g_threads = 0;
        if (!ini(L"Parallel", 1)) g_threads = -1;
        g_go = CreateSemaphoreW(NULL, 0, 1000, NULL); g_done = CreateEventW(NULL, TRUE, FALSE, NULL); { int n = 0; for (i = 0; i < g_threads; i++) { HANDLE th = CreateThread(NULL, 0, builder, NULL, 0, NULL); if (th) { n++; CloseHandle(th); } } if (g_threads > n) g_threads = n; }
        redirect(g_at[A_SAVECALL], AT_SAVENODE, (void *)save_tile, "export: areas and threads"); LOG(log_s("export: extra threads "); log_u((ULONGLONG)(g_threads < 0 ? 0 : g_threads)));
}
static void export_tick(int i)   /* every 50 ms on the worker */
{
        if (g_export > 0) { volatile UINT *m = cvar(0x254), *o = cvar(0x258), *t = cvar(0x880);   /* e_StreamCgf, e_StreamInstances, e_svoTI_Apply: must stand before the level load, or meshes, objects far away and texture colours are missing without a word */
            if (g_hold & 1 && m && *m) { *m = 0; LOG(log_s("export: meshes stay in memory")); } if (g_hold & 2 && o && *o) { *o = 0; LOG(log_s("export: all map objects are loaded")); } if (t && !*t && ini(L"Apply", 1)) { *t = 1; LOG(log_s("export: texture colours are kept")); }
            if (g_sized && g_loads && !(i % 20)) { int now = ini(L"ExportNow", 0); if (!g_exp && now == 1) InterlockedExchange(&g_exp, 1); if (g_exp == 3 && !now) InterlockedExchange(&g_exp, 0); } }
}
