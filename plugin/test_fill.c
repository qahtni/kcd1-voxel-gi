#define DllMain PluginMain
#define memcpy my_memcpy
#define memset my_memset
#include "kcd_voxelgi.c"
#undef memcpy
#undef memset
#include <stdio.h>
#include <stdlib.h>
static int bad, seen; static long long col, up, side, down;
static BYTE chk(void *s, BYTE *d, int size) { int n = d[0]*d[1]*d[2], nb = d[3], b, i; (void)s; seen++;
  if (d[7] != 3 || size != 12 + nb*(4+3*n*2)) bad++;
  for (b = 0; b < nb; b++) { BYTE *o = d + 12 + b*(4+6*n) + 4, *c = o + 2*n, *q = c + 2*n; for (i = 0; i < n; i++) { int f = o[2*i] || (o[2*i+1] & 15); if (f != (c[2*i] != 0) || f != ((q[2*i+1] >> 4) == 15)) bad++; if (f) { col++; int z = q[2*i] & 15; if (z >= 12) up++; else if (z <= 3) down++; else side++; } } }
  return 1; }
int main(int c, char **v) { FILE *f; BYTE *cv = calloc(1, 0x1000), *m = malloc(1 << 16); int len; *(int *)(cv + 0x804) = 2; g_base = VirtualAlloc(0, 0x3800000, MEM_RESERVE|MEM_COMMIT, PAGE_READWRITE); *(BYTE **)(g_base + AT_CVARS) = cv; g_load = chk;
  (void)c; colour_tables(); f = fopen(v[1], "rb"); while (fread(&len, 4, 1, f) == 1) { fread(m, 1, len, f); load_voxels(0, m, seen % 3 ? 0 : -len); }
  printf("blocks %d bad %d filled voxels %lld: normal up %lld side %lld down %lld\n", seen, bad, col, up, side, down); return bad; }
