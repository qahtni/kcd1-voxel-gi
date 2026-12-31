#ifndef KCD_HOOK_H
#define KCD_HOOK_H
/* Hooks in the game's code by name: a call site, the entry of a function, or plain bytes. kernel32 only.
 * Before it: memcpy and memset (kcd_rt.h or your own), and KCD_HOOK_DIFFERS(name, rva), run when the bytes in the game
 * are not the expected ones (write a log line there).
 *   kcd_hooks_open(base, near)   once, before the first hook; near = an address in the DLL that the new code must reach
 *   kcd_hook_call / _entry / kcd_patch   0 = nothing changed
 * Asking again for a name only points the hook to the new function (dev builds that reload their code): count kcd_hook_gen up, ask for
 * all hooks again, then kcd_hooks_sweep() puts the original bytes back where nobody asked. A plugin without reloading never needs that. */
#include "kcd_guard.h"
#include "kcd_same.h"
#include "kcd_near.h"
#include "kcd_le32.h"
#define KCD_STUB 32           /* stub: prefix (<= 16) + jmp [rip+x], target slot at +24 (8-aligned: re-pointed in one write) */
#define KCD_STUB_PAGE 0x1000  /* one page: 128 stubs, a function entry takes two */
#ifndef KCD_HOOK_MAX
#define KCD_HOOK_MAX 64
#endif
typedef struct { char name[28]; ULONG_PTR rva; int len, live, gen, kind; BYTE orig[16]; BYTE *stub, *tramp; } KcdHook;
static KcdHook kcd_hook_tab[KCD_HOOK_MAX]; static int kcd_nhooks, kcd_hook_gen, kcd_stub_used;
static BYTE *kcd_hook_base, *kcd_stub_page; static CRITICAL_SECTION kcd_hook_cs;

/* Overwrite code that the game's threads may run right now, while other mods may patch the same page.
 * Up to 8 bytes inside one cache line go in with one write, the bytes behind them stay. Otherwise a thread that comes by waits in a jump to itself until
 * the rest is in. Not covered: a thread that stands between two of the overwritten instructions at that moment; install hooks early, before the
 * code runs often, or where the first instruction covers the jump. The page stays writable: locking it again could take it away from another mod's write. 0 = nothing changed.
 * orig (may be NULL): write only while these bytes are still there, so a hook another mod sets at the same moment is not lost. */
static int kcd_code_write_if(BYTE *site, const BYTE *buf, const BYTE *orig, int len)
{
    DWORD old; int i, ok = 1; volatile BYTE *p = site;
    if (len < 1 || !VirtualProtect(site, (SIZE_T)(len < 8 ? 8 : len), PAGE_EXECUTE_READWRITE, &old)) return 0;
    guard_on(site, (SIZE_T)(len < 8 ? 8 : len));   /* a page that is locked again under our hands does not crash us */
    if (len <= 8 && ((ULONG_PTR)site & 63) <= 56) {
        volatile LONG64 *q = (volatile LONG64 *)(void *)site; LONG64 was, now;
        do { was = *q; if (orig && !same((const BYTE *)&was, orig, (SIZE_T)len)) { ok = 0; break; } now = was; memcpy(&now, buf, (SIZE_T)len); } while (InterlockedCompareExchange64(q, now, was) != was);
    } else if (orig && !same(site, orig, (SIZE_T)len)) ok = 0;
    else if (len >= 3) {
        __atomic_exchange_n((volatile SHORT *)(void *)site, (SHORT)0xFEEB, __ATOMIC_SEQ_CST); FlushInstructionCache(GetCurrentProcess(), site, 2); Sleep(2);
        for (i = 2; i < len; i++) p[i] = buf[i];
        FlushInstructionCache(GetCurrentProcess(), site, (SIZE_T)len);
        __atomic_exchange_n((volatile SHORT *)(void *)site, (SHORT)(buf[0] | buf[1] << 8), __ATOMIC_SEQ_CST);
    } else for (i = 0; i < len; i++) p[i] = buf[i];
    guard_off();
    FlushInstructionCache(GetCurrentProcess(), site, (SIZE_T)len);
    return ok;
}
static int kcd_code_write(BYTE *site, const BYTE *buf, int len) { return kcd_code_write_if(site, buf, NULL, len); }
static __attribute__((unused)) int kcd_hooks_open(BYTE *base, const BYTE *near_to)
{
    DWORD old; BYTE *p;
    if (kcd_stub_page) return 1;
    p = alloc_near(near_to);
    if (!p) return 0;
    if (!VirtualProtect(p, KCD_STUB_PAGE, PAGE_EXECUTE_READWRITE, &old)) { VirtualFree(p, 0, MEM_RELEASE); return 0; }
    InitializeCriticalSection(&kcd_hook_cs); kcd_hook_base = base; kcd_stub_page = p;
    return 1;
}
static BYTE *kcd_stub_take(void)
{
    BYTE *r;
    if (!kcd_stub_page || kcd_stub_used + KCD_STUB > KCD_STUB_PAGE) return NULL;
    r = kcd_stub_page + kcd_stub_used; kcd_stub_used += KCD_STUB; return r;
}
static int kcd_name_is(const char *a, const char *b) { while (*a && *a == *b) { a++; b++; } return *a == *b; }
static KcdHook *kcd_hook_find(const char *name, ULONG_PTR rva, int kind)
{
    int i; KcdHook *h;
    for (i = 0; i < kcd_nhooks; i++) if (kcd_name_is(kcd_hook_tab[i].name, name)) {
        h = &kcd_hook_tab[i];
        if (h->live && (h->rva != rva || h->kind != kind)) { kcd_code_write(kcd_hook_base + h->rva, h->orig, h->len); h->live = 0; }   /* same name, moved */
        return h;
    }
    if (kcd_nhooks >= KCD_HOOK_MAX) return NULL;
    h = &kcd_hook_tab[kcd_nhooks++]; memset(h, 0, sizeof *h);
    for (i = 0; name[i] && i < 27; i++) h->name[i] = name[i];
    return h;
}
/* kind 0 call site, 1 function entry, 2 byte patch */
static int kcd_hook_any(int kind, const char *name, ULONG_PTR rva, const BYTE *orig, int len, void *fn, const BYTE *prefix, int plen, void **tramp)
{
    KcdHook *h; BYTE buf[16], *site = kcd_hook_base + rva; int i, ok = 0;
    if (!kcd_stub_page || len < (kind == 2 ? 1 : 5) || len > 16 || plen < 0 || plen > 16) return 0;
    EnterCriticalSection(&kcd_hook_cs);
    h = kcd_hook_find(name, rva, kind);
    if (!h) goto out;
    if (h->live) {                                    /* installed before: re-point only */
        if (kind == 2) { if (!same(site, fn, (SIZE_T)len)) kcd_code_write(site, (const BYTE *)fn, len); }
        else InterlockedExchangePointer((void **)(h->stub + 24), fn);
        if (tramp) *tramp = h->tramp;
        h->gen = kcd_hook_gen; ok = 1; goto out;
    }
    if (!same(site, orig, (SIZE_T)len)) { KCD_HOOK_DIFFERS(name, rva); goto out; }
    h->rva = rva; h->len = len; h->kind = kind; memcpy(h->orig, orig, (SIZE_T)len);
    if (kind == 2) { if (!kcd_code_write(site, (const BYTE *)fn, len)) goto out; h->live = 1; h->gen = kcd_hook_gen; ok = 1; goto out; }
    if (!h->stub && !(h->stub = kcd_stub_take())) goto out;
    if (plen) memcpy(h->stub, prefix, (SIZE_T)plen);
    h->stub[plen] = 0xFF; h->stub[plen + 1] = 0x25; put32(h->stub + plen + 2, 24 - (plen + 6)); *(void **)(h->stub + 24) = fn;
    if (kind == 1) {                                  /* the way to the original: its first bytes + jmp [rip] back, set before the game can reach the hook */
        if (!h->tramp && !(h->tramp = kcd_stub_take())) goto out;
        memcpy(h->tramp, orig, (SIZE_T)len); h->tramp[len] = 0xFF; h->tramp[len + 1] = 0x25; put32(h->tramp + len + 2, 0); *(void **)(h->tramp + len + 6) = site + len;
        if (tramp) *tramp = h->tramp;
    }
    {   /* the distance counts from the place in the game, not from buf */
        INT64 rel = (INT64)(ULONG_PTR)h->stub - (INT64)(ULONG_PTR)(site + 5);
        if (rel > 0x7fffffffLL || rel < -0x7fffffffLL - 1) goto out;
        buf[0] = kind == 1 ? 0xE9 : 0xE8; put32(buf + 1, rel);
    }
    for (i = 5; i < len; i++) buf[i] = 0x90;
    if (!kcd_code_write_if(site, buf, orig, len)) goto out;
    h->live = 1; h->gen = kcd_hook_gen; ok = 1;
out:
    LeaveCriticalSection(&kcd_hook_cs);
    return ok;
}
/* `len` bytes at rva (must equal orig) become `call stub` + nops; the stub runs `prefix` (plen bytes of position-independent code, may be NULL) and jumps to fn. */
static __attribute__((unused)) int kcd_hook_call(const char *name, ULONG_PTR rva, const BYTE *orig, int len, void *fn, const BYTE *prefix, int plen) { return kcd_hook_any(0, name, rva, orig, len, fn, prefix, plen, NULL); }
/* `len` bytes of whole, position-independent instructions at rva become `jmp stub` + nops; *tramp = the original function. */
static __attribute__((unused)) int kcd_hook_entry(const char *name, ULONG_PTR rva, const BYTE *orig, int len, void *fn, void **tramp) { return kcd_hook_any(1, name, rva, orig, len, fn, NULL, 0, tramp); }
static __attribute__((unused)) int kcd_patch(const char *name, ULONG_PTR rva, const BYTE *orig, const BYTE *bytes, int len) { return kcd_hook_any(2, name, rva, orig, len, (void *)bytes, NULL, 0, NULL); }
/* put the original bytes back wherever the current generation did not ask for the hook; returns how many */
static __attribute__((unused)) int kcd_hooks_sweep(void)
{
    int i, n = 0; KcdHook *h;
    EnterCriticalSection(&kcd_hook_cs);
    for (i = 0; i < kcd_nhooks; i++) { h = &kcd_hook_tab[i]; if (h->live && h->gen != kcd_hook_gen) { kcd_code_write(kcd_hook_base + h->rva, h->orig, h->len); h->live = 0; n++; } }
    LeaveCriticalSection(&kcd_hook_cs);
    return n;
}
static __attribute__((unused)) int kcd_hooks_live(void) { int i, n = 0; for (i = 0; i < kcd_nhooks; i++) n += kcd_hook_tab[i].live; return n; }
#endif
