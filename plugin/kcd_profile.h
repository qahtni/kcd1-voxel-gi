#ifndef KCD_PROFILE_H
#define KCD_PROFILE_H
/* Settings through the Windows ini functions. The plugin defines KCD_INI_FILE ("KCDExample.ini") and KCD_INI_SECTION (L"Example"), sets g_ini to the
 * full path and provides LOG. For free text files with Key = Value lines and no section see the other helpers. */
#include "kcd_text.h"
static WCHAR g_ini[MAX_PATH + 32];
static struct { const WCHAR *key; int v; } g_keep[8];   /* menu choices that could not be written to the ini file: they count until the game ends */
static __attribute__((unused)) int wsame(const WCHAR *a, const WCHAR *b) { while (*a && *a == *b) { a++; b++; } return *a == *b; }
static __attribute__((unused)) int number(const WCHAR *t, int isf, UINT *out)
{
    float v = 0, d = 1; int neg = 0, any = 0;
    while (*t == L' ' || *t == L'\t') t++;
    if (*t == L'-') { neg = 1; t++; } else if (*t == L'+') t++;
    for (; *t >= L'0' && *t <= L'9'; t++, any = 1) v = v * 10 + (float)(*t - L'0');
    if (*t == L'.' || *t == L',') for (t++; *t >= L'0' && *t <= L'9'; t++, any = 1) v += (float)(*t - L'0') * (d /= 10);
    if (!any) return 0;
    if (v > 1e9f) v = 1e9f;
    if (neg) v = -v;
    if (isf) memcpy(out, &v, 4); else *out = (UINT)(int)v;
    return 1;
}
static int ini(const WCHAR *k, int def)   /* a value that is no number: on, yes, true = 1; off, no, false = 0; anything else or nothing = the default (GetPrivateProfileInt makes 0 of all of them) */
{
    static const WCHAR *const word[] = { L"off", L"on", L"no", L"yes", L"false", L"true" }; WCHAR t[64], *q; UINT v; int i;
    for (i = 0; i < 8 && g_keep[i].key; i++) if (wsame(g_keep[i].key, k)) return g_keep[i].v;
    GetPrivateProfileStringW(KCD_INI_SECTION, k, L"", t, 64, g_ini); if (number(t, 0, &v)) return (int)v;
    for (q = t; *q && *q != L' ' && *q != L'\t' && *q != L';'; q++) if (*q >= L'A' && *q <= L'Z') *q += 32;
    *q = 0; for (i = 0; i < 6; i++) if (wsame(t, word[i])) return i & 1;
    return def;
}

/* ---- the file itself ---- */
static __attribute__((unused)) void ini_mark(void)   /* saved as "UTF-8 with BOM" and the section in the first line: Windows does not know the section then (wine does). The three marks become an empty line */
{
    static const BYTE line[3] = { ' ', '\r', '\n' }; BYTE b[4]; DWORD n = 0; HANDLE h = CreateFileW(g_ini, GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL); if (h == INVALID_HANDLE_VALUE) return;
    if (ReadFile(h, b, 4, &n, NULL) && n == 4 && b[0] == 0xef && b[1] == 0xbb && b[2] == 0xbf && b[3] == '[' && !SetFilePointer(h, 0, NULL, FILE_BEGIN)) WriteFile(h, line, 3, &n, NULL);
    CloseHandle(h);
}
static __attribute__((unused)) ULONGLONG ini_stamp(void)   /* the time of the file itself, also when a mod manager put a link here */
{
    HANDLE h = CreateFileW(g_ini, FILE_READ_ATTRIBUTES, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL, OPEN_EXISTING, 0, NULL); FILETIME f; ULONGLONG t = 0;
    if (h != INVALID_HANDLE_VALUE) { if (GetFileTime(h, NULL, NULL, &f)) t = (ULONGLONG)f.dwHighDateTime << 32 | f.dwLowDateTime; CloseHandle(h); }
    return t;
}
static __attribute__((unused)) int ini_busy(void)
{
    HANDLE h = CreateFileW(g_ini, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL, OPEN_EXISTING, 0, NULL); if (h != INVALID_HANDLE_VALUE) { CloseHandle(h); return 0; }
    return GetLastError() == ERROR_SHARING_VIOLATION;
}
/* ---- writing ---- */
static __attribute__((unused)) int ini_save(const WCHAR *key, int v)   /* Windows keeps "Key " and puts the value right behind the "=": the blank of a line that has a value already is ours to write */
{
    WCHAR t[14]; char a[12]; int i, n = GetPrivateProfileStringW(KCD_INI_SECTION, key, L"", t, 14, g_ini) > 0; t[0] = L' ';
    *num(a, v) = 0; for (i = 0; a[i]; i++) t[n + i] = (WCHAR)a[i];
    t[n + i] = 0; return WritePrivateProfileStringW(KCD_INI_SECTION, key, t, g_ini) != 0;
}
static __attribute__((unused)) void ini_put(const WCHAR *key, int v)   /* file read-only or held by an editor: the choice still counts, and keep_save tries again */
{
    int i; for (i = 0; i < 7 && g_keep[i].key && !wsame(g_keep[i].key, key); i++) ;
    if (g_keep[i].key) { g_keep[i].v = v; return; }
    if (!ini_save(key, v)) { g_keep[i].v = v; g_keep[i].key = key; LOG(log_s(KCD_INI_FILE " cannot be written: the choice counts until the game ends")); }
}
static __attribute__((unused)) void keep_save(void) { int n; for (n = 0; n < 8 && g_keep[n].key; n++) ; while (n-- > 0) if (ini_save(g_keep[n].key, g_keep[n].v)) { g_keep[n].key = NULL; LOG(log_s(KCD_INI_FILE ": choice saved now")); } else break; }
#endif
