#ifndef KCD_PATCH_H
#define KCD_PATCH_H
/* Checked and logged code changes on top of kcd_code.h: put (any length), flag8 (a switch), redirect (a call), set_int. Places are offsets from g_base.
 * The old bytes are compared first; nothing is written over other code. Define g_base before; needs memcpy, same() and LOG. */
#include "kcd_code.h"
#ifndef KCD_HOOK_DIFFERS
#define KCD_HOOK_DIFFERS(name, rva) (void)0
#endif
#include "kcd_hook.h"   /* kcd_code_write_if */
static __attribute__((unused)) void flag8(DWORD at, const BYTE *old, const BYTE *now, int on, const char *what)   /* eight bytes that change back and forth while the game runs */
{
    const BYTE *want = on ? now : old, *is = on ? old : now;
    if (!at || !same(g_base + at, is, 8)) return;   /* already so, or other code */
    if (kcd_code_write_if(g_base + at, want, is, 8)) LOG(log_s(what); log_s(on ? ": on" : ": off")); else LOG(log_s(what); log_s(": cannot write"));
}
static __attribute__((unused)) int put(DWORD at, const BYTE *old, const BYTE *now, int n, const char *what)
{
    BYTE *p = g_base + at; MEMORY_BASIC_INFORMATION mi; int i;
    for (i = 0; i < 100; i++) { mi.Protect = 0; if (VirtualQuery(p, &mi, sizeof mi) && mi.State == MEM_COMMIT && (mi.Protect & 0xf0)) break; Sleep(100); }
    if (!same(p, old, n)) { LOG(log_s(what); log_s(": other bytes than expected, left alone")); return 0; }
    if (!kcd_code_write_if(p, now, old, n)) { LOG(log_s(what); log_s(": cannot write")); return 0; }
    LOG(log_s(what); log_s(": done")); return 1;
}
static __attribute__((unused)) int redirect(DWORD call, DWORD target, void *fn, const char *what)   /* call target -> call fn, over a jump within reach */
{
    BYTE old[5] = { 0xe8 }, now[5] = { 0xe8 }, *p; INT32 r = (INT32)(target - (call + 5)); memcpy(old + 1, &r, 4);
    if (!(p = jump_to(fn))) { LOG(log_s(what); log_s(": no memory near the game code")); return 0; }
    r = (INT32)(p - (g_base + call + 5)); memcpy(now + 1, &r, 4); return put(call, old, now, 5, what);
}
static __attribute__((unused)) int set_int(DWORD at, const BYTE *old, int v, const char *what)
{   /* mov dword [rbx+off], v : 10 bytes, like the two instructions there */
    BYTE n[10] = { 0xc7, 0x83 }; memcpy(n + 2, old + 6, 4); memcpy(n + 6, &v, 4); return put(at, old, n, 10, what);
}
#endif
