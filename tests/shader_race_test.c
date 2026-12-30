/* A game thread is inside CreatePixelShader (called from the game's real code at WHGame+0x203903b) while the real plugin patches that place.
 * flight.exe PLUGIN.asi MS_PER_SHADER */
#include <windows.h>
#include <stdio.h>
static BYTE *b, *g_in; static int ms; static volatile LONG made, inside;
static LONG WINAPI f(EXCEPTION_POINTERS *e)
{
    BYTE *a = (BYTE *)e->ExceptionRecord->ExceptionAddress;
    if (a >= b && a < b + 0x39eb000) printf("CRASH %lx at WHGame+0x%llx, bytes there %02x %02x, after %ld shaders\n", e->ExceptionRecord->ExceptionCode, (unsigned long long)(a - b), a[0], a[1], made); else printf("CRASH %lx elsewhere\n", e->ExceptionRecord->ExceptionCode);
    fflush(stdout); ExitProcess(3);
}
static HRESULT slow(void *d, const void *c, SIZE_T n, void *l, void **out) { (void)d; (void)c; (void)n; (void)l; inside = 1; Sleep(ms); inside = 0; *out = (void *)0x1234; made++; return 0; }
void tramp(void *dev, const void *code, SIZE_T len, void *inst);
__asm__(".globl tramp\ntramp: mov %rbx,16(%rsp)\n mov %rbp,24(%rsp)\n mov %rsi,32(%rsp)\n push %rdi\n push %r14\n push %r15\n sub $0x30,%rsp\n mov %r9,%rdi\n mov %rdx,%r15\n mov target(%rip),%r10\n jmp *%r10\n.data\n.globl target\ntarget: .quad 0\n.text\n");
extern BYTE *target;
static DWORD WINAPI game(LPVOID x) { static void *vt[64], *dev[1]; static BYTE code[256], shader[64], inst[256]; (void)x; vt[15] = (void *)slow; dev[0] = vt; *(void **)(inst + 0x28) = shader; for (;;) { tramp(dev, code, sizeof code, inst); Sleep(1); } }
int main(int ac, char **av)
{
    int i; (void)ac; AddVectoredExceptionHandler(1, f); b = (BYTE *)LoadLibraryExA("WHGame.dll", 0, DONT_RESOLVE_DLL_REFERENCES); if (!b) return 2; target = b + 0x2039025; ms = atoi(av[2]);
    CreateThread(0, 0, game, 0, 0, 0); Sleep(100); if (!LoadLibraryA(av[1])) return 2;
    for (i = 0; i < 60; i++) Sleep(50);
    printf("no crash, %ld shaders, first byte at the place now %02x\n", made, b[0x2039033]); fflush(stdout); ExitProcess(0);
}
