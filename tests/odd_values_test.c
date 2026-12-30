#include "kcd_voxelgi.c"
#include <stdio.h>
static BYTE fake[4096], *cvp = fake, base[8192];
static UINT *C(int o) { return (UINT *)(fake + o); }
static void write_ini(const char *t) { HANDLE h; DWORD w; DeleteFileW(g_ini); h = CreateFileW(g_ini, GENERIC_WRITE, 0, 0, CREATE_ALWAYS, 0, 0); WriteFile(h, t, lstrlenA(t), &w, 0); CloseHandle(h); }
/* what C3DEngine::LoadTISettings does for the places used here: the level's values and our patched mode */
static void ti(void *a, void *b) { (void)a; (void)b; *C(0x854) = 1; *C(0x7b4) = 2; *(float *)C(0x838) = 35; *C(0x820) = 1; *C(0x840) = 0; if (g_mode >= 0) *C(0x804) = g_mode; else *C(0x804) = 0; }
static void level(const char *n, const char *t, int mode) { memset(fake, 0, sizeof fake); memset(g_put, 0, sizeof g_put); g_loads = 0; write_ini(t); g_mode = mode; read_settings(); g_on = g_wanton; load_ti(0, 0);
    printf("%-58s on %d mode %u LowSpecMode %u ResScaleBase %u -> divisor of the picture size %u, ConeMaxLength %.0f\n", n, g_on, *C(0x804), *C(0x854), *C(0x7b4), *C(0x854) + *C(0x7b4), *(float *)C(0x838)); }
int main(void)
{
    static WCHAR P[] = L"odd.ini"; int q; BYTE *cage;
    InitializeCriticalSection(&g_lcs); InitializeCriticalSection(&g_cs); InitializeCriticalSection(&g_scs); GetFullPathNameW(P, MAX_PATH, g_ini, 0); GetFullPathNameW(L"odd.log", MAX_PATH, g_log_path, 0);
    (void)cage; g_base = base; g_at[A_CVARS] = 16; *(BYTE **)(base + 16) = cvp;
    /* AT_TI: a jump to ti */
    { BYTE *p = VirtualAlloc(0, 8192, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE); memcpy(p, base, 64); g_base = p; *(BYTE **)(p + 16) = cvp; g_at[A_TI] = 256; p[256] = 0xff; p[257] = 0x25; memset(p + 258, 0, 4); { void *f = (void *)ti; memcpy(p + 262, &f, 8); } }
    level("shipped values", "[VoxelGI]\r\nPreset = 1\r\n", 2);
    level("[Settings] LowSpecMode = 0", "[VoxelGI]\r\nPreset = 1\r\n[Settings]\r\nLowSpecMode = 0\r\n", 2);
    level("LowSpecMode = -2, ResScaleBase = 3", "[VoxelGI]\r\nPreset = 1\r\n[Settings]\r\nLowSpecMode = -2\r\nResScaleBase = 3\r\n", 2);
    level("the same, Preset 3", "[VoxelGI]\r\nPreset = 3\r\n[Settings]\r\nLowSpecMode = 0\r\n", 2);
    level("the same, Preset 0", "[VoxelGI]\r\nPreset = 0\r\n[Settings]\r\nLowSpecMode = 0\r\n", 2);
    level("Mode = -1 in the ini", "[VoxelGI]\r\nPreset = 1\r\n", -1);
    g_refused = 1; level("a hook refused", "[VoxelGI]\r\nPreset = 1\r\n", -1); printf("menu shows light %d (should be 0)\n", row_ini(0)); g_refused = 0;
    for (q = 0; q < 6; q++) { char t[100]; refl_t r; sprintf(t, "[VoxelGI]\r\nReflections = %d\r\n", q == 5 ? -1 : q); write_ini(t); refl_read(&r); printf("Reflections = %d: finest voxels up to %.0f m, sharper by %.1f; the menu shows choice %d\n", q == 5 ? -1 : q, r.lod * 16, r.lobe, row_ini(1)); }
    { static const char *const D[] = { "0", "off", "30", "100", "-5" }; for (q = 0; q < 5; q++) { char t[100]; float f; sprintf(t, "[VoxelGI]\r\nDistance = %s\r\n", D[q]); write_ini(t); read_settings(); memcpy(&f, &g_want[S_LENGTH], 4); printf("Distance = %s: in force %.0f m, the menu shows %d m\n", D[q], f, row_ini(2)); } }
    { static const char *const D[] = { "0", "4", "9" }; for (q = 0; q < 3; q++) { char t[100]; sprintf(t, "[VoxelGI]\r\nPreset = %s\r\n", D[q]); write_ini(t); read_settings(); printf("Preset = %s: LowSpecMode set by us %d, the menu shows choice %d\n", D[q], g_has[0], row_ini(0)); } }
    return 0;
}
