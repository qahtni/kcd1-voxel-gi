/* ---- menu rows in Options > Advanced Graphics: what our four rows mean. The page, the hooks and the console variables are in kcd_menu.h (shared) ---- */
#define KCD_MENU_ROWS "menu_rows.h"
#define KCD_MENU_FROM 812   /* last choice of Shading -> Shadows */
#define KCD_MENU_TO 596
#define KCD_MENU_ID 1200
#define KCD_MENU_HELP "Voxel GI mod, see KCDVoxelGI.ini"
#include "kcd_menu.h"
static void menu_console(void *c) { g_revz = cvar_find(c, "r_ReverseDepth"); }
static int row_ini(int r)   /* what counts now, as one of the row's choices */
{
    int v; if (r == 0) { v = ini(L"Preset", 1); return !g_wanton || g_refused ? 0 : v < 1 || v > 3 ? 1 : v; }
    v = ini(ROW[r].key, ROW[r].def);
    if (r == 2) { int k, d, b = 0, best = 1 << 30; for (k = 0; ROW[r].o[k].t; k++) { d = v - ROW[r].o[k].v; if (d < 0) d = -d; if (d < best && d >= 0) { best = d; b = ROW[r].o[k].v; } } return b; }   /* any distance works in the ini: the nearest choice is shown */
    return row_has(r, v) ? v : ROW[r].def;
}
static int menu_poll(void)   /* every 50 ms: 1 = a row was changed in the menu and written to the ini file */
{
    int r, v, n = 0; if (menu_gone()) return 0;
    for (r = 0; r < NROW; r++) if (g_cv[r] && (v = CVAR_INT(g_cv[r])) != g_cvlast[r]) {
        if (!row_has(r, v)) { row_set(r, row_ini(r)); continue; }   /* typed into the console */
        g_cvlast[r] = v; n = 1; LOG(log_s("graphics settings: "); log_s(ROW[r].title); log_s(" "); log_u((ULONGLONG)v));
        if (r == 0) { g_wanton = v != 0; ini_put(L"On", v != 0); } if (r || v) ini_put(ROW[r].key, v); }
    if (!n && (v = row_ini(0)) != g_cvlast[0]) row_set(0, v);   /* the key */
    return n;
}
static void menu_try(void)   /* every 50 ms until it is done */
{
    static const char cls[] = ".?AVCXmlUtils@@"; static int done; static void **vt; static DWORD t0; if (done) return;
    if (!g_at[A_CONSOLE] || !g_text) { done = 1; LOG(log_s("console not found: no menu rows, use " KCD_INI_FILE)); return; }
    if (!t0) { t0 = GetTickCount() | 1; vt = class_table(cls, sizeof cls); }
    if (vt && (in_text(vt[1]) || in_text(vt[2])) && GetTickCount() - t0 < 3000 && GetModuleHandleW(L"KCDFarContactShadows.asi")) return;   /* its versions up to 2.1 give up their row when somebody was here first */
    done = 1; g_pak = (void **)(void *)(g_base + g_at[A_CONSOLE] - 0x58); menu_install("use " KCD_INI_FILE);   /* gEnv->pCryPak lies 58h before gEnv->pConsole */
}
