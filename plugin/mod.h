/* ---- the common part of the mod: work every KCD1 mod has to do. The code is in kcd_*.h and addr_resolve.h; here is only what they need to know about this mod ---- */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#define COBJMACROS
#include <d3d11.h>
#define TITLE "KCDVoxelGI BETA 2"
#define KCD_INI_FILE "KCDVoxelGI.ini"
#define KCD_INI_SECTION L"VoxelGI"
#include "kcd_rt.h"
int _fltused = 0;
#include "kcd_same.h"
#include "kcd_readable.h"
#include "kcd_files.h"
#include "kcd_plugin.h"
static WCHAR g_log_path[MAX_PATH + 32]; static int g_log_open; static char g_line[400]; static DWORD g_len;
#include "kcd_log.h"
#include "kcd_log_file.h"
static CRITICAL_SECTION g_lcs;   /* main thread, worker and shader threads write */
#define LOG(...) do { EnterCriticalSection(&g_lcs); __VA_ARGS__; log_end(); LeaveCriticalSection(&g_lcs); } while (0)
#include "kcd_profile.h"
#include "kcd_image.h"
#include "kcd_patch.h"
#include "kcd_game.h"
/* places in WHGame.dll 1.9.8: offsets found at the start (kcd_addr.h, 0 = not found); the bytes there are compared before anything is written. The numbers in comments are those of the Steam file */
#include "addr_sig.h"
#define ADDR_READABLE(p, n) readable((const BYTE *)(p), (SIZE_T)(n))
#include "addr_resolve.h"
#include "kcd_addr.h"
static DWORD g_at[A_COUNT];
#define AT_MODE   g_at[A_MODE]   /* C3DEngine::LoadTISettings: cvttsd2si eax,xmm0 ; mov [rbx+804h],eax */
#define AT_STREAM g_at[A_STREAM]   /* the same for StreamVoxels, +87ch */
#define AT_CALL   g_at[A_LOADCALL]   /* CVoxelSegment::StreamAsyncOnComplete: call LoadVoxels */
#define AT_LOAD   g_at[A_LOAD]   /* CVoxelSegment::LoadVoxels(this, data, size) */
#define AT_CVARS  g_at[A_CVARS]
static const BYTE SB_MODE[10] = { 0xf2,0x0f,0x2c,0xc0,0x89,0x83,0x04,0x08,0,0 }, SB_STREAM[10] = { 0xf2,0x0f,0x2c,0xc0,0x89,0x83,0x7c,0x08,0,0 };
