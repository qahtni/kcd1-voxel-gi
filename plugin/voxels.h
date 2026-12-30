/* ---- voxel data: blocks from svo.pak get the colour and normal they lack; colours in the file on a finer scale ---- */
static int g_albedo = 6, g_order = 7, g_thin, g_dither;
typedef BYTE (*load_t)(void *, BYTE *, int); static load_t g_load;
static volatile LONG g_filled, g_seen, g_full;

/* data: dims x,y,z, bricks, crop x,y,z, layers, 4 bytes; per brick 4 bytes + layers * x*y*z*2 bytes (4 bits per channel; channel 0 = z axis, 2 = x axis) */
static BYTE g_enc[256], g_dec[16], g_dith[16][256];   /* colour in the file: 4 bits on a square-root scale (the game cuts 8 bits to the upper 4: everything darker than 16 of 255 = most wood, earth and grass became black) */
static void colour_tables(void) { int i, k; for (i = 0; i < 16; i++) g_dec[i] = (BYTE)((i * i * 255 + 112) / 225); for (i = 0; i < 256; i++) { int b = 0; for (k = 1; k < 16; k++) if (2 * i >= g_dec[k - 1] + g_dec[k]) b = k; g_enc[i] = (BYTE)(i && !b ? 1 : b); }
    for (k = 0; k < 16; k++) for (i = 0; i < 256; i++) { int b = 0; while (b < 14 && g_dec[b + 1] <= i) b++; if (32 * (i - g_dec[b]) > (2 * k + 1) * (g_dec[b + 1] - g_dec[b])) b++; g_dith[k][i] = (BYTE)(i && !b ? 1 : b); } }   /* k = place in a fixed pattern: neighbours round differently, their average is right */
static BYTE load_voxels(void *seg, BYTE *d, int size)   /* size: the game leaves it unset at this call (whatever is in r8), so it says nothing */
{
    const BYTE *cv = *(BYTE **)(g_base + AT_CVARS); int X = d[0], Y = d[1], Z = d[2], nb = d[3], n = X * Y * Z, one = n * 2, b, x, y, z, i, a, k; BYTE *e, *o, r, alb = g_enc[g_albedo * 16], (*occ)[18][18];
    if (*(const int *)(cv + 0x804) == 0 && d[7] == 3 && nb > 1 && (e = HeapAlloc(GetProcessHeap(), 0, 12 + (SIZE_T)nb * (4 + (SIZE_T)one)))) {   /* mode 0 reads one layer a brick, whatever the header says: hand over the opacity only */
        memcpy(e, d, 12); e[7] = 1; for (o = e + 12, d += 12, b = 0; b < nb; b++, o += 4 + one, d += 4 + 3 * one) memcpy(o, d, 4 + one);
        r = g_load(seg, e, (int)(o - e)); HeapFree(GetProcessHeap(), 0, e); InterlockedIncrement(&g_full); return r; }
    if (*(const int *)(cv + 0x804) == 0 || d[7] != 1 || !n || X > 16 || Y > 16 || Z > 16) { InterlockedIncrement(d[7] == 1 ? &g_seen : &g_full); return g_load(seg, d, size); }
    e = HeapAlloc(GetProcessHeap(), 0, 12 + (SIZE_T)nb * (4 + 3 * (SIZE_T)one) + 5832); if (!e) return g_load(seg, d, size);
    memcpy(e, d, 12); e[7] = 3; o = e + 12; d += 12; occ = (void *)(e + 12 + (SIZE_T)nb * (4 + 3 * (SIZE_T)one));   /* work space behind the block: a big stack frame would need a stack probe */
    for (b = 0; b < nb; b++) {
        memcpy(o, d, 4 + one); d += 4; o += 4 + one; memset(occ, 0, 5832);
        for (i = z = 0; z < Z; z++) for (y = 0; y < Y; y++) for (x = 0; x < X; x++, i++) { BYTE m = d[i * 2] & 15; if (d[i * 2] >> 4 > m) m = d[i * 2] >> 4; if ((d[i * 2 + 1] & 15) > m) m = d[i * 2 + 1] & 15; occ[z + 1][y + 1][x + 1] = m; }
        for (i = z = 0; z < Z; z++) for (y = 0; y < Y; y++) for (x = 0; x < X; x++, i++) {       /* colour */
            o[i * 2] = occ[z + 1][y + 1][x + 1] ? (BYTE)(alb | alb << 4) : 0; o[i * 2 + 1] = occ[z + 1][y + 1][x + 1] ? (BYTE)alb : 0; }
        o += one;
        for (i = z = 0; z < Z; z++) for (y = 0; y < Y; y++) for (x = 0; x < X; x++, i++) {       /* normal: away from the filled neighbours */
            int c = occ[z + 1][y + 1][x + 1], g[3] = { 0, 0, 0 }, q[3], big = 0;
            if (!c) { o[i * 2] = o[i * 2 + 1] = 0; continue; }
            for (k = -1; k <= 1; k++) for (a = -1; a <= 1; a++) for (r = 0; r < 3; r++) { int t = r - 1, zz = z + k, yy = y + a, xx = x + t;
                if (zz < 0 || zz >= Z || yy < 0 || yy >= Y || xx < 0 || xx >= X) continue;
                { int df = c - occ[zz + 1][yy + 1][xx + 1]; g[0] += k * df; g[1] += a * df; g[2] += t * df; } }
            for (k = 0; k < 3; k++) { int v = g[k] < 0 ? -g[k] : g[k]; if (v > big) big = v; }
            if (big) for (k = 0; k < 3; k++) q[k] = (15 + 14 * g[k] / big) / 2; else { q[0] = 14; q[1] = q[2] = 8; }
            o[i * 2] = (BYTE)(q[0] | q[1] << 4); o[i * 2 + 1] = (BYTE)(q[2] | 0xf0); }
        o += one; d += one;
    }
    r = g_load(seg, e, (int)(o - e)); HeapFree(GetProcessHeap(), 0, e); InterlockedIncrement(&g_filled); return r;
}
static BYTE *pack(BYTE *d, const BYTE *v, int n, int layer)   /* memory (8 bits a channel) to file (4 bits) */
{
    if (layer == 1 && g_dither) { static const BYTE o[8] = { 0, 8, 12, 4, 14, 6, 2, 10 }; int i; for (i = 0; i < n; i++, v += 2) { const BYTE *t = g_dith[o[(i & 1) | (i >> 3 & 2) | (i >> 6 & 4)] | ((i >> 1 ^ i >> 5 ^ i >> 9) & 1)]; *d++ = (BYTE)(t[v[0]] | t[v[1]] << 4); } }
    else if (layer == 1) for (; n > 0; n--, v += 2) *d++ = (BYTE)(g_enc[v[0]] | g_enc[v[1]] << 4);
    else if (!layer && g_thin) for (; n > 0; n--, v += 2) *d++ = (BYTE)((v[0] >= g_thin && v[0] < 16 ? 1 : v[0] >> 4) | (v[1] >= g_thin && v[1] < 16 ? 0x10 : v[1] & 0xf0));   /* weak opacity (leaves): 8..15 of 255 becomes the lowest step, not 0 */
    else for (; n > 0; n--, v += 2) *d++ = (BYTE)(v[0] >> 4 | (v[1] & 0xf0));
    return d;
}
static const BYTE *unpack(BYTE *d, const BYTE *f, int n, int layer)
{   /* Behind this the loader swaps channels 0 and 2 of every voxel (17a39f5: texture format 2 = always). The shaders read opacity and normals as .zyx and colours as .rgb = the order in the file and of blocks built in the game,
       so with the swap up and sideways change places, and red and blue. Swapped here as well, the two cancel out. Mode 0 stays as the game has it. ChannelOrder: 1 opacity, 2 colour, 4 normals */
    const BYTE *cv = *(BYTE **)(g_base + AT_CVARS), *env = *(BYTE **)(g_base + g_at[A_ENV]); int i, sw = env && env[0xb7c] == 2 && *(const int *)(cv + 0x804) && g_order >> layer & 1;
    if (layer == 1) for (i = 0; i < n; i++) { d[2 * i] = g_dec[f[i] & 15]; d[2 * i + 1] = g_dec[f[i] >> 4]; } else for (i = 0; i < n; i++) { d[2 * i] = (BYTE)(f[i] << 4); d[2 * i + 1] = (BYTE)(f[i] & 0xf0); }
    if (sw) for (i = 0; i + 1 < n; i += 2) { BYTE t = d[2 * i]; d[2 * i] = d[2 * i + 2]; d[2 * i + 2] = t; }
    return f + n;
}
static void colours(int save)
{
    static const BYTE so[32] = { 0x44,0x8b,0xc7,0x8a,0x4a,0x01,0x8a,0x02,0x80,0xe1,0xf0,0xc0,0xe8,0x04,0x48,0x83,0xc2,0x02,0x0a,0xc8,0x41,0x88,0x0f,0x49,0xff,0xc7,0x49,0x83,0xe8,0x01,0x75,0xe3 };
    static const BYTE lo[29] = { 0x8b,0xd7,0x8a,0x06,0xc0,0xe0,0x04,0x88,0x01,0x48,0x8d,0x49,0x02,0x8a,0x06,0x48,0xff,0xc6,0x24,0xf0,0x88,0x41,0xff,0x48,0x83,0xea,0x01,0x75,0xe5 };
    /* save: mov r8d,edi ; mov rcx,r15 ; mov r9d,r12d ; call pack ; mov r15,rax ; mov r9,[the cvars] ; nop 8      load: mov r8d,edi ; mov rdx,rsi ; mov r9d,r14d ; call unpack ; mov rsi,rax ; mov r10,[rbp+r15*8-20h] ; nop 7 */
    BYTE sn[32] = { 0x44,0x8b,0xc7, 0x49,0x8b,0xcf, 0x45,0x8b,0xcc, 0xe8,0,0,0,0, 0x4c,0x8b,0xf8, 0x4c,0x8b,0x0d,0,0,0,0, 0x0f,0x1f,0x84,0,0,0,0,0 };
    BYTE ln[29] = { 0x44,0x8b,0xc7, 0x48,0x8b,0xd6, 0x45,0x8b,0xce, 0xe8,0,0,0,0, 0x48,0x8b,0xf0, 0x4e,0x8b,0x54,0xfd,0xe0, 0x0f,0x1f,0x80,0,0,0,0 };
    DWORD at = g_at[save ? A_PACK : A_UNPACK]; BYTE *p, *q = save ? sn : ln; void *f = save ? (void *)pack : (void *)unpack; INT32 r;
    if (!(p = jump_to(f))) return;
    r = (INT32)(p - (g_base + at + 14)); memcpy(q + 10, &r, 4);
    if (save) { r = (INT32)(AT_CVARS - (at + 24)); memcpy(sn + 20, &r, 4); put(at, so, sn, 32, "export: dark colours are kept"); } else put(at, lo, ln, 29, "colours on a square-root scale");
}
static void big_blocks(void)   /* a packed block over 32 KB is called corrupt when the file is streamed; memory is reserved by its real size, so only this check is in the way: cmp edi,8000h -> 40000h */
{
    static const BYTE old[6] = { 0x81,0xff, 0,0x80,0,0 }, now[6] = { 0x81,0xff, 0,0,4,0 }; put(g_at[A_BIGBLOCK], old, now, 6, "blocks over 32 KB");
}
