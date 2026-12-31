#include "src/plugin/kcd_voxelgi.c"
#include <stdio.h>
static void step(int i){ static ULONGLONG stamp; static int menu, seen;  if(i<0){stamp=0;menu=seen=0;memset(g_keep,0,sizeof g_keep);return;} do {
        menu |= menu_poll(); if (!menu && i % 40) continue;
        if (!(i % 40)) keep_save();
        if (ini_busy()) continue;   /* an editor is writing it: all values would read as missing */
        ps_settings();
        { ULONGLONG t = ini_stamp(); if (t && t != stamp) { ini_mark(); stamp = ini_stamp(); if (seen) menu = 1; } }
        seen = 1; if (menu) { EnterCriticalSection(&g_scs); read_settings(); LeaveCriticalSection(&g_scs); menu_sync(); InterlockedExchange(&g_change, 1); ps_settings(); menu = 0; }
} while(0); }
typedef struct{void**vt;int v;} CV; static int gi(void*c){return ((CV*)c)->v;} static void fs(void*c,const char*s){((CV*)c)->v=atoi(s);}
static void*vt[16]; static CV cv[4]; static BYTE fake[4096]; static BYTE *cvp=fake; static WCHAR P[]=L"t.ini";
static void write_ini(const char*t){ SetFileAttributesW(g_ini,FILE_ATTRIBUTE_NORMAL); DeleteFileW(g_ini); if(t){HANDLE h=CreateFileW(g_ini,GENERIC_WRITE,0,0,CREATE_ALWAYS,0,0);DWORD w;WriteFile(h,t,lstrlenA(t),&w,0);CloseHandle(h);} }
static void begin(const char*n,const char*t){ int r; printf("\n== %s\n",n); write_ini(t); ini_mark(); step(-1); g_cvready=0; read_settings(); for(r=0;r<4;r++){cv[r].vt=vt;cv[r].v=row_ini(r);g_cv[r]=&cv[r];g_cvlast[r]=cv[r].v;} g_cvready=1; step(0); }
static void run(void){int i; for(i=1;i<=80;i++){ Sleep(2); step(i);} }
static void show(const char*w){ float f; memcpy(&f,&g_want[S_LENGTH],4); printf("%-34s menu: light %d refl %d dist %d ssr %d | in force: on %d len %.0f bounces %u ssr %d refl-detail %.0f | ini: On %d Preset %d Refl %d Dist %d SSR %d\n",w,cv[0].v,cv[1].v,cv[2].v,cv[3].v,(int)g_wanton,f,g_has[4]?g_want[4]:99,(int)g_ssr,g_r.lod*16,ini(L"On",-9),ini(L"Preset",-9),ini(L"Reflections",-9),ini(L"Distance",-9),ini(L"SSR",-9)); }
#define INI "[VoxelGI]\r\nOn = 1\r\nPreset = 3\r\nReflections = 2\r\nDistance = 40\r\nSSR = 1\r\n"
int main(void){ vt[2]=gi;vt[10]=fs; InitializeCriticalSection(&g_lcs);InitializeCriticalSection(&g_cs);InitializeCriticalSection(&g_scs); GetFullPathNameW(P,MAX_PATH,g_ini,0); GetFullPathNameW(L"t.log",MAX_PATH,g_log_path,0);
 static BYTE base[8192]; g_base=base; g_at[A_CVARS]=16; *(BYTE**)(base+16)=cvp; { static void *env[16]; g_pak=env; }
 begin("A ini missing, menu: Off",NULL); show("start"); cv[0].v=0; run(); show("after Off"); 
 begin("A2 ini missing, menu: Distance 64",NULL); cv[2].v=64; run(); show("after 64"); cv[3].v=0; run(); show("then SSR 0 as well");
 begin("B F11 off, then menu: Distance 64",INI); g_wanton=0; run(); show("after F11"); cv[2].v=64; run(); show("after 64");
 begin("C ini On=0 Preset=3, F11 on, menu SSR 0","[VoxelGI]\r\nOn = 0\r\nPreset = 3\r\n"); show("start"); g_wanton=1; run(); show("after F11"); cv[3].v=0; run(); show("after SSR 0");
 begin("D read-only ini",INI); SetFileAttributesW(g_ini,FILE_ATTRIBUTE_READONLY); cv[2].v=64; cv[0].v=0; run(); show("after Off + 64");
 begin("D2 read-only, then writable again",INI); SetFileAttributesW(g_ini,FILE_ATTRIBUTE_READONLY); cv[2].v=64; run(); SetFileAttributesW(g_ini,FILE_ATTRIBUTE_NORMAL); run(); show("after 64, file free"); cv[2].v=16; run(); show("then 16");
 begin("D3 held by an editor",INI); { HANDLE h=CreateFileW(g_ini,GENERIC_READ,0,0,OPEN_EXISTING,0,0); cv[2].v=64; cv[0].v=0; run(); CloseHandle(h);} run(); show("Off + 64, editor closed");
 begin("B2 F11 off, then menu Balanced",INI); g_wanton=0; run(); cv[0].v=2; run(); show("after"); cv[0].v=0; run(); show("Off"); g_wanton=1; run(); show("F11 on");
 begin("E Distance 30, Preset 0","[VoxelGI]\r\nPreset = 0\r\nDistance = 30\r\n"); show("start"); run(); show("confirm unchanged"); cv[3].v=0; run(); show("SSR changed");
 begin("E2 Preset 0, menu Off then Performance","[VoxelGI]\r\nPreset = 0\r\nDistance = 30\r\n"); cv[0].v=0; run(); cv[0].v=1; run(); show("after");
 begin("F ReflDetail by hand","[VoxelGI]\r\nReflDetail = 4\r\nReflSharp = 5\r\n"); cv[1].v=0; run(); show("after Soft");
 begin("G console r_VoxelGI 7",INI); cv[0].v=7; run(); show("after");
 begin("H UTF-16 ini",NULL); { HANDLE h=CreateFileW(g_ini,GENERIC_WRITE,0,0,CREATE_ALWAYS,0,0);DWORD w; static const WCHAR u[]=L"\xfeff[VoxelGI]\r\nOn = 1\r\nPreset = 3\r\nDistance = 24\r\n"; WriteFile(h,u,sizeof u-2,&w,0);CloseHandle(h);} read_settings(); show("start"); 
 begin("I UTF-8 BOM","\xef\xbb\xbf" INI); show("start");
 { static const WCHAR *const V[]={L"",L"on",L"Off",L"yes ; note",L"no",L"TRUE",L"abc",L"40 m",L"-1",L" 24",L"0x10"}; unsigned q; printf("\n== J odd values, default 7\n"); begin("J",INI); for(q=0;q<sizeof V/sizeof*V;q++){ WritePrivateProfileStringW(L"VoxelGI",L"Test",V[q],g_ini); printf("  [%ls] -> %d\n",V[q],ini(L"Test",7)); } printf("  (no such key) -> %d\n",ini(L"Nothing",7)); }
 begin("K UTF-8 BOM, comment first (as shipped)","\xef\xbb\xbf; note\r\n" INI); show("start");
 begin("L plain, then saved with BOM while the game runs","[VoxelGI]\r\nPreset = 1\r\nDistance = 16\r\n"); show("start"); run(); Sleep(30); write_ini("\xef\xbb\xbf" INI); run(); show("after saving"); cv[2].v=64; run(); show("then menu 64"); { HANDLE h=CreateFileW(g_ini,GENERIC_READ,3,0,3,0,0); char b[200]; DWORD n=0,q; ReadFile(h,b,199,&n,0); CloseHandle(h); printf("file: "); for(q=0;q<n;q++) printf(b[q]=='\r'?"":b[q]=='\n'?"|":"%c",b[q]); printf("\n"); }
 begin("M form of a saved value","[VoxelGI]\r\nPreset = 1\r\nDistance=16\r\nReflections =\r\nSSR = 1 ; note\r\n"); cv[0].v=3; cv[1].v=1; cv[2].v=64; cv[3].v=0; run(); show("after"); { HANDLE h=CreateFileW(g_ini,GENERIC_READ,3,0,3,0,0); char b[300]; DWORD n=0,q; ReadFile(h,b,299,&n,0); CloseHandle(h); printf("file: "); for(q=0;q<n;q++) printf(b[q]=='\r'?"":b[q]=='\n'?"|":"%c",b[q]); printf("\n"); }
 return 0; }