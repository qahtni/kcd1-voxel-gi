#ifndef KCD_ADDR_H
#define KCD_ADDR_H
/* Find every place of a mod in WHGame.dll by code patterns and write the result to the log.
 * Include after the mod's generated addr_sig.h, addr_resolve.h and LOG(). kernel32 only.
 *   at      A_COUNT results as offsets in the DLL, 0 = not found
 *   votes   how many patterns must agree on a place (1 is enough for most mods)
 *   opt     A_ ids that may be missing without refusing this build of the game, or NULL
 * On the known Steam file a wrong or missing result is replaced by the known place. 1 = nothing needed is missing. */
#define ADDR_COUNT_OF_TAB (sizeof addr_tab / sizeof addr_tab[0])
static int addr_find_all(BYTE *base, DWORD *at, unsigned votes, const BYTE *opt, unsigned nopt)
{
    static struct addr_res er[ADDR_COUNT_OF_TAB]; BYTE *res[A_COUNT];
    IMAGE_NT_HEADERS64 *nt = (IMAGE_NT_HEADERS64 *)(base + ((IMAGE_DOS_HEADER *)base)->e_lfanew);
    MEMORY_BASIC_INFORMATION mi; unsigned i, j, nw, nv, ok = 0; int steam, may, missing = 0; DWORD t;
    for (i = 0; i < 100; i++) {   /* the loader may still be busy with the file; another mod may have left the page writable */
        mi.Protect = 0;
        if (VirtualQuery(base + nt->OptionalHeader.BaseOfCode, &mi, sizeof mi) && (mi.Protect & 0xf0)) break;
        Sleep(100);
    }
    steam = nt->FileHeader.TimeDateStamp == ADDR_STEAM_STAMP && nt->OptionalHeader.SizeOfImage == ADDR_STEAM_IMAGE;
    t = GetTickCount(); addr_run(base, addr_tab, ADDR_COUNT_OF_TAB, er, res, A_COUNT); t = GetTickCount() - t;
    for (i = 0; i < A_COUNT; i++) {
        for (j = nw = nv = 0; j < ADDR_COUNT_OF_TAB; j++) if (addr_tab[j].id == i) { nw++; nv += er[j].target != NULL; }
        for (j = 0, may = 0; j < nopt; j++) may |= opt[j] == i;
        at[i] = res[i] && nv >= votes ? (DWORD)(res[i] - base) : 0;
        if (steam && at[i] != addr_steam_rva[i]) { LOG(log_s("place "); log_s(addr_name[i]); log_s(": patterns say "); log_x(at[i]); log_s(", the known Steam place is used")); at[i] = addr_steam_rva[i]; }
        if (at[i]) ok++;
        else { if (!may) missing = 1; LOG(log_s("place "); log_s(addr_name[i]); log_s(": not found, matches "); log_u(nv); log_s(" of "); log_u(nw)); }
        if (at[i] && !steam) LOG(log_s("place "); log_s(addr_name[i]); log_s(" "); log_x(at[i]));
    }
    LOG(log_s("places found "); log_u(ok); log_s(" of "); log_u(A_COUNT); log_s(steam ? ", Steam file, ms " : ", another build than Steam's (GOG, Epic), ms "); log_u(t); log_s(", stamp "); log_x(nt->FileHeader.TimeDateStamp));
    if (missing) LOG(log_s("this version of the game is not supported: nothing changed"));
    return !missing;
}
#endif
