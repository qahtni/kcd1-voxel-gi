/* KCDVoxelGI TEST - plugin (ASI) for Kingdom Come: Deliverance (KCD1) 1.9.8, Steam, GOG and Epic: every place in WHGame.dll is found by code patterns (addr_sig.h, made by tools/addr/gen_addr.py from the Steam file).
 * Makes e_svoTI_IntegrationMode 1 and 2 usable. The shipped svo.pak holds one layer per voxel block (opacity), but in these modes the loader
 * (CVoxelSegment::LoadVoxels) reads three (opacity, colour, normal) and so takes colour and normal from whatever lies behind the block in memory.
 *   Mode         = 0..2 written over the level's own setting at load (-1 = leave)
 *   Stream       = 0: voxels are built while the game runs, with real colours; 1: from svo.pak (-1 = leave)
 *   FillMissing  = 1: blocks from the file without colour and normal get a neutral colour and a normal worked out from the opacity. 0 counts only with Stream = 0: with blocks from the file the game would crash
 *   Albedo       = 0..15 that neutral colour
 *   UpdateLight  = 1: keep the light stored in the voxels up to date all the time, 2 or more: refresh it every so many seconds, 0: never (the level's own setting: rooms
 *                  stay as bright at night as by day); live
 *   Preset       = 1 performance (default: the values chosen by hand at the arches in Rattay), 2 balanced (traced at half instead of a third of the picture's width), 3 quality (two bounces and finer light too), 0 none; live, menu row
 *   Reflections  = 0 soft (game), 1 sharp, 2 very sharp (default): sets ReflDetail and ReflSharp, unless these are 0 or more; live, menu row
 *   Distance     = reach of light and reflections in metres (default 40; 0 = the preset's 16), over the preset; live, menu row
 *   SunBounce    = 1: the sun's bounce comes from the sun shadow map as in the unchanged game (needs SunRSMInject 1, which every preset sets), 0: only from the voxels; live
 *   SkyLight     = 1: sky light has the colour and strength of the time of day as in the unchanged game, 0: from the level's environment cube map (black shade at sunrise); live
 *   On           = 0: the game's own mode 0 and values (voxels are still built while the game runs, so that switching on works); live, like the key
 *   Key          = virtual key code that switches between the game's own mode 0 and this one (122 = F11, 0 = no key)
 *   [Settings]   = e_svoTI_ settings by name, over the preset; empty = preset or the game's own value; live. The level writes most of them at every load, so they are
 *                  written again right after that (MinNodeSize and VoxelizaionLODRatio only count from the next load on)
 *   Export       = 1 (at game start): prepares the engine's own voxel export (C3DEngine::ExportSvo, unused in the released game): all meshes stay in memory (e_StreamCgf 0)
 *   ExportNow    = 1 (while the game runs, save loaded): runs it in the current mode and writes every finished area as a file into the folder KCDVoxelGI next to the
 *                  plugin. The game stands still meanwhile.
 *   ReflSpeed    = how fast reflections forget the previous picture while moving (game: 40), live
 *   ReflMin      = share of the new picture on smooth surfaces, thousandths (game: 700), live
 *   ReflCutoff   = smoothness in percent from which on a surface shows its own traced reflection (game 25, default 5), live
 *   ReflFull     = smoothness in percent from which on it does so completely (game 58, default 35), live
 *   ReflBoost    = brightness of the reflections on rough and medium surfaces, percent (game and default 100), live
 *   ReflMirror   = the same for very smooth surfaces, percent (game and default 100), live. Screen space reflections lie on top with the game's brightness
 *   ReflSky      = what reflections show beyond their reach: 0 = the level's fixed environment picture (game: glows at night and in storms), 1 = that picture, as bright as the sky is now, 2 = the plain sky colour (needs SkyLight 1), live
 *   ReflLength   = how far reflections look into the voxels, m (0 = same as the bounce light, ConeMaxLength), live
 *   ReflDetail   = up to how many metres reflections read the finest voxels, then twice as coarse for twice as far (0 = as coarse as the bounce light: 2 m voxels from about 1 m on), live
 *   ReflSharp    = narrower rays for sharper reflections, tenths of a doubling (0 = game, 10 = half the spread), live
 *   ReflEdge     = extra brightness at grazing angles on rough surfaces, percent (game and default 0), live
 *   ReflHair     = 1: hair, eyes, glass and water take the voxel reflections as they are (what the game does in mode 2: not multiplied by the material, so hair glows white), 0 (default): they keep their own, live
 *   SSR          = 1 (default): screen space reflections with AMD's ray march (longer reach, no dark rims, sharper on smooth surfaces), 0: the game's own; live
 * All changes are made in memory only. Log: KCDVoxelGI.log */
#include "mod.h"           /* the common part: shared code of all my KCD1 mods, set up for this mod */
/* the feature: what this mod adds to the game */
#include "settings.h"      /* the game's voxel light settings and when they are written */
#include "voxels.h"        /* voxel blocks and their colours */
#include "reflections.h"   /* voxel reflection shaders, with ssr.h: screen space reflections */
#include "export.h"        /* tool: writes the voxels of the whole map to files */
#include "menu.h"          /* the four menu rows */
static int quiet(int need)   /* 1 = no block is being built. Until then no new ones are started (e_svoMaxStreamRequests 0); need 0 = let it go on */
{
    static int hold; static UINT keep; volatile UINT *q = cvar(0x7a0);
    if (need && building() > 0) { if (!hold) { hold = 1; keep = *q; *q = 0; } return 0; }
    if (hold) { hold = 0; *q = keep; }
    return 1;
}
static ULONG_PTR frame(void *a, void *b, void *c, void *d)
{
    static DWORD look; DWORD now = GetTickCount();
    if (cvar(0) && g_loads) {
        if (TryEnterCriticalSection(&g_scs)) { light_tick(); if (now - look >= 2000) { look = now; if (drifted()) InterlockedExchange(&g_change, 1); } LeaveCriticalSection(&g_scs); }   /* never wait here for the ini file */
        if (g_mode > 0 && !*cvar(0x804) && (building() > 0 || (g_at[A_PUTOFF] && *(volatile int *)(g_base + g_at[A_PUTOFF] + 8) > 0))) g_dirty = 1;   /* +8: blocks sent to the graphics card in the last frame */   /* blocks made in mode 0 have no colours */
        int flip = g_change && (g_wanton != g_on || (g_on && g_mode >= 0 && (int)*cvar(0x804) != g_mode)), ok = quiet(flip || g_exp == 1);
        if (g_change && (!flip || ok)) {
            int back = g_wanton && flip; InterlockedExchange(&g_change, 0); g_on = (int)g_wanton; apply(0);
            if (back && g_dirty) { g_dirty = 0; *cvar(0x7a0) = 256; *cvar(0x79c) = 8; *cvar(0x77c) = 1; LOG(log_s("voxels are built anew")); } }   /* e_svoLoadTree */
        if (g_exp == 1 && ok) export_run();
    }
    return ((ULONG_PTR (*)(void *, void *, void *, void *))(g_base + AT_FRAME))(a, b, c, d);
}
/* places that may be missing: only the export needs the first nine (can_export), the rest are single features that stay off without them */
static const BYTE MAY_MISS[] = { A_PUTOFF, A_EXPORT, A_BUILD, A_CHILDS, A_SAVENODE, A_SAVECALL, A_SAVESIZE, A_MESH, A_PACK, A_SUNFLAG, A_FORWARD, A_SSRCALL, A_SSRPASS, A_DEPTHSRV, A_CONSOLE };
static DWORD WINAPI worker(LPVOID arg)
{
    int i, stream, built, hooks, filled = 0, menu = 0, seen = 0; LONG f = 0, se = 0, u = 0; ULONGLONG stamp = 0; (void)arg;
    for (i = 0; i < 1200 && !(g_base = (BYTE *)GetModuleHandleW(L"WHGame.dll")); i++) Sleep(50);
    if (!g_base) { LOG(log_s("WHGame.dll not loaded after 60 s: nothing changed")); return 0; }
    LOG(log_s("WHGame.dll at "); log_x((ULONG_PTR)g_base));
    image_init(g_base); if (!addr_find_all(g_base, g_at, 2, MAY_MISS, sizeof MAY_MISS)) return 0;
    ps_install(); g_mode = ini(L"Mode", 2); if (g_mode > 2) g_mode = 2; stream = ini(L"Stream", 0); g_albedo = ini(L"Albedo", 6) & 15; g_order = ini(L"ChannelOrder", 7); colour_tables(); read_settings(); g_on = (int)g_wanton;
    colours(0); big_blocks(); if (ini(L"FillMissing", 1) || stream) { g_load = (load_t)(g_base + AT_LOAD); filled = redirect(AT_CALL, AT_LOAD, (void *)load_voxels, "missing colours and normals"); }
    hooks = redirect(g_at[A_TICALL1], AT_TI, (void *)load_ti, "settings after level load"); hooks &= redirect(g_at[A_TICALL2], AT_TI, (void *)load_ti, "settings after level load (2)");
    hooks &= redirect(AT_FRAMECALL, AT_FRAME, (void *)frame, "per-frame step");
    built = stream >= 0 && set_int(AT_STREAM, SB_STREAM, stream, "streaming at level load") && !stream;
    if (!hooks || (!built && !filled)) { LOG(log_s("another mod has changed the same places: voxel lighting stays off")); g_mode = -1; g_refused = 1; }   /* the mode without the rest = wrong colours or a crash */
    if (g_mode >= 0) set_int(AT_MODE, SB_MODE, g_mode, "mode at level load");
    if (g_at[A_SSRCALL] && g_at[A_SSRPASS] && g_at[A_DEPTHSRV]) redirect(g_at[A_SSRCALL], g_at[A_SSRPASS], (void *)ssr_pass, "screen space reflections");
    g_hold = ini(L"Hold", 2); if ((g_export = can_export() ? ini(L"Export", 0) : 0) > 0 && g_mode > 0) export_start();
    for (i = 0;; i++) {
        export_tick(i);
        if (g_exp == 1 || g_exp == 2) { Sleep(200); continue; }
        Sleep(50); if (g_loads) key_tick(); menu_try();
        menu |= menu_poll(); if (!menu && i % 40) continue;
        if (!(i % 40)) keep_save();
        if (ini_busy()) continue;   /* an editor is writing it: all values would read as missing */
        ps_settings();
        { ULONGLONG t = ini_stamp(); if (t && t != stamp) { ini_mark(); stamp = ini_stamp(); if (seen) menu = 1; } }
        seen = 1; if (menu) { EnterCriticalSection(&g_scs); read_settings(); InterlockedExchange(&g_change, 1); /* before the lock is given back: drifted() would take our old values for the game's own */ LeaveCriticalSection(&g_scs); menu_sync(); InterlockedExchange(&g_change, 1); ps_settings(); menu = 0; }
        if (f != g_filled || se != g_seen || u != g_full) { f = g_filled; se = g_seen; u = g_full; LOG(log_s("voxel blocks from the file: filled up "); log_u((ULONGLONG)f); log_s(", opacity only "); log_u((ULONGLONG)se); log_s(", complete "); log_u((ULONGLONG)u)); } }
}
BOOL WINAPI DllMain(HINSTANCE self, DWORD reason, LPVOID reserved)
{
    (void)reserved;
    if (reason == DLL_PROCESS_ATTACH) {
        static WCHAR dir[MAX_PATH + 1]; HANDLE th; DisableThreadLibraryCalls(self); plugin_dir(self, dir); wcpy(g_log_path, dir, L"KCDVoxelGI.log"); InitializeCriticalSection(&g_lcs);
        if (!plugin_first(L"KCDVoxelGI")) { g_log_open = 1; LOG(log_s("a second copy of this mod was loaded (KCDVoxelGI.asi lies in two folders): this copy does nothing")); return TRUE; }   /* both would change the same places */
        plugin_pin((void *)worker);
        wcpy(g_ini, dir, L"KCDVoxelGI.ini"); wcpy(g_dir, dir, L"KCDVoxelGI"); LOG(log_s(TITLE));
        InitializeCriticalSection(&g_cs); InitializeCriticalSection(&g_scs); ini_mark(); refl_read(&g_r);
        th = CreateThread(NULL, 0, worker, NULL, 0, NULL); if (th) CloseHandle(th);
    }
    return TRUE;
}
