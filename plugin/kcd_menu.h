#ifndef KCD_MENU_H
#define KCD_MENU_H
/* Rows in Options > Advanced Graphics from a table, on top of kcd_menu_page.h. Each row is a console variable with a number (0 and above).
 * The plugin defines, before it includes this file:
 *   KCD_MENU_ROWS     name of its file with "static const row_t ROW[]" and "static int row_off(int r)" (1 = leave row r out)
 *   KCD_MENU_FROM/TO  the two nodes of the page between which the rows go; that edge must exist. One pair per mod: 813 -> 601 Far Contact Shadows, 812 -> 596 Voxel GI
 *   KCD_MENU_ID       first node id, ten per row. 1100.. Far Contact Shadows, 1200.. Voxel GI
 *   KCD_MENU_HELP     help text of the console variables
 *   KCD_INI_FILE      for the log
 * and writes row_ini() and menu_console(). Set g_pak, then call menu_install() (kcd_menu_page.h). Needs kcd_image.h, kcd_game.h, same(), LOG. */
#include "kcd_text.h"
#define KCD_STR2(x) #x
#define KCD_STR(x) KCD_STR2(x)
#define MENU_ANCHOR "nodeIn=\"" KCD_STR(KCD_MENU_TO) "\" nodeOut=\"" KCD_STR(KCD_MENU_FROM) "\""
#include "kcd_menu_page.h"
typedef struct { const char *id, *cvar, *title, *tip; const WCHAR *key; int def; struct { int v; const char *t; } o[5]; } row_t;
#include KCD_MENU_ROWS
#define NROW ((int)(sizeof ROW / sizeof ROW[0]))
static int row_ini(int r);          /* by the plugin: the value that counts now, as one of the row's choices */
static void menu_console(void *c);  /* by the plugin: the console is ready, look up more variables here */
static void *g_con, *g_cv[NROW]; static int g_cvlast[NROW]; static volatile LONG g_cvready;
static char *node(char *w, int id, const char *cls, int x, int y) { w = num(txt(w, "    <Node Id=\""), id); w = txt(txt(txt(w, "\" Class=\""), cls), "\" pos=\""); if (x < 0) { *w++ = '-'; x = -x; } w = num(w, x); *w++ = ','; if (y < 0) { *w++ = '-'; y = -y; } w = num(w, y); return txt(w, ",0\" flags=\"0\">\r\n      <Inputs "); }
static char *edge(char *w, int in, int out, const char *pin, const char *pout) { w = num(txt(w, "    <Edge nodeIn=\""), in); w = num(txt(w, "\" nodeOut=\""), out); w = txt(txt(w, "\" portIn=\""), pin); return txt(txt(txt(w, "\" portOut=\""), pout), "\" enabled=\"1\" />\r\n"); }
/* ids of row r: +0 button, +1.. choices, +5 show and +6 set the value of a reset, +7 variable, +8 show the value, +9 read the choice. An input takes one edge only, and +7 keeps the last confirmed choice: so a reset has its own two */
static char *rows_nodes(char *w)
{
    int r, k, b; for (r = 0; r < NROW; r++) { if (row_off(r)) continue; b = KCD_MENU_ID + 10 * r;
        w = txt(txt(txt(node(w, b, "UI:Functions:MainMenu:AddChoicesButton", -740, -1300 - 100 * r), "instanceID=\"-1\" buttonId=\""), ROW[r].id), "\" containerIndex=\"0\" uiText=\"");
        w = txt(txt(txt(txt(w, ROW[r].title), "\" tooltip=\""), ROW[r].tip), "\" disable=\"0\" sound=\"\" />\r\n    </Node>\r\n");
        for (k = 0; ROW[r].o[k].t; k++) { w = num(txt(node(w, b + 1 + k, "UI:Functions:MainMenu:AddChoiceOption", -440 + 150 * k, -1300 - 100 * r), "instanceID=\"-1\" choiceId=\""), ROW[r].o[k].v);
            w = txt(txt(txt(txt(txt(w, "\" buttonId=\""), ROW[r].id), "\" containerIndex=\"0\" uiText=\""), ROW[r].o[k].t), "\" tooltip=\"\" disable=\"0\" />\r\n    </Node>\r\n"); }
        for (k = 0; k < 2; k++) {
            w = txt(num(txt(txt(txt(node(w, b + 7 - k, "Debug:ConsoleVariable", 1510, 1600 + 100 * r + 2000 * k), "CVar=\""), ROW[r].cvar), "\" Value=\""), ROW[r].def), "\" />\r\n    </Node>\r\n");
            w = txt(txt(txt(node(w, b + (k ? 5 : 8), "UI:Functions:MainMenu:SetChoice", 1990, 1600 + 100 * r + 2000 * k), "instanceID=\"-1\" id=\""), ROW[r].id), "\" containerIndex=\"0\" choiceId=\"0\" />\r\n    </Node>\r\n"); }
        w = txt(txt(txt(node(w, b + 9, "UI:Functions:MainMenu:GetChoice", 760, 6000 + 100 * r), "instanceID=\"-1\" id=\""), ROW[r].id), "\" containerIndex=\"0\" />\r\n    </Node>\r\n"); }
    return w;
}
static char *rows_chain(char *w)   /* instead of KCD_MENU_FROM -> KCD_MENU_TO: our buttons and choices, one after the other, in between */
{
    int r, k, b, last = KCD_MENU_FROM; for (r = 0; r < NROW; r++) { if (row_off(r)) continue; b = KCD_MENU_ID + 10 * r; w = edge(w, b, last, "Call", "OnCall"); last = b; for (k = 0; ROW[r].o[k].t; k++) { w = edge(w, b + 1 + k, last, "Call", "OnCall"); last = b + 1 + k; } }
    return edge(w, KCD_MENU_TO, last, "Call", "OnCall");
}
static char *rows_edges(char *w)   /* 146: the page opens; 732: reset; 785: apply (the wiring of the page's other rows) */
{
    int r, b; for (r = 0; r < NROW; r++) { if (row_off(r)) continue; b = KCD_MENU_ID + 10 * r;
        w = edge(w, b + 7, 146, "Get", "OnCall"); w = edge(w, b + 8, b + 7, "Call", "CurValue"); w = edge(w, b + 8, b + 7, "choiceId", "CurValue"); w = edge(w, b + 6, 732, "Set", "onEvent"); w = edge(w, b + 5, b + 6, "Call", "CurValue"); w = edge(w, b + 5, b + 6, "choiceId", "CurValue");
        w = edge(w, b + 9, 785, "Call", "out"); w = edge(w, b + 7, b + 9, "Set", "OnCall"); w = edge(w, b + 7, b + 9, "Value", "ReturnVal"); }
    return w;
}
static char *menu_rows(const char *src, SIZE_T n, SIZE_T *out)
{
    enum { PART = 1 << 16 }; char *t = VirtualAlloc(NULL, 3 * PART, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE), *d; if (!t) return NULL;   /* new memory is 0: the texts end by themselves */
    rows_nodes(t); rows_chain(t + PART); rows_edges(t + 2 * PART);
    d = page_insert(src, n, out, MENU_ANCHOR, "Node Id=\"" KCD_STR(KCD_MENU_ID) "\"", t, t + PART, t + 2 * PART);
    VirtualFree(t, 0, MEM_RELEASE); return d;
}
static int row_has(int r, int v) { int k; for (k = 0; ROW[r].o[k].t; k++) if (ROW[r].o[k].v == v) return 1; return 0; }
static void row_set(int r, int v) { char a[12]; *num(a, v) = 0; cvar_set(g_cv[r], a); g_cvlast[r] = CVAR_INT(g_cv[r]); }
static void menu_sync(void) { int r, v; if (g_cvready) for (r = 0; r < NROW; r++) if (g_cv[r] && (v = row_ini(r)) != g_cvlast[r]) row_set(r, v); }   /* the ini file was changed by hand */
static int menu_ready(void)
{
    void *c; int r, ok = 1; if (g_cvready) return 1;
    if (!(c = console()) || !cvar_find(c, "r_ShadowsScreenSpace")) { LOG(log_s("console not found: no menu rows")); return 0; }
    g_con = c; menu_console(c);
    for (r = 0; r < NROW; r++) { if (row_off(r)) continue;
        if ((g_cv[r] = cvar_int(c, ROW[r].cvar, row_ini(r), KCD_MENU_HELP))) g_cvlast[r] = CVAR_INT(g_cv[r]); else ok = 0; }
    if (ok) InterlockedExchange(&g_cvready, 1);
    return ok;
}
static int menu_gone(void) { return !g_cvready || CONSOLE_NOW != g_con; }   /* no console yet, or none any more: the game is ending */
static void menu_told(int ok, const char *how) { LOG(log_s("graphics settings: rows "); log_s(ok ? "added (" : "NOT added ("); log_s(how); log_s(ok ? ")" : "): use " KCD_INI_FILE)); }
#endif
