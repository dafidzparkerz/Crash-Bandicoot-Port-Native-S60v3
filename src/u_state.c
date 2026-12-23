// Save states: everything the game knows (its variables and its memory) in one file per slot.
// The game's memory is one fixed block and its variables have fixed places, so all addresses stay right in a later run; only the program's code may lie elsewhere (reloc).
// The level's pages are read from the level file again, the state holds just the blocks of them that the game has changed.
#include "common.h"
#include "ns.h"
#include "pc/gfx/gl.h"
#include "pc/time.h"
#include <stdio.h>
#include <string.h>
#include "plat_api.h"
#include "sys_api.h"
#include "state.h"
typedef unsigned char u8; typedef unsigned short u16; typedef unsigned u32;
extern char __start_st_data[], __stop_st_data[], __start_st_bss[], __stop_st_bss[]; extern const u32 g_buildId;
#ifdef PHONE
extern char st_c0[], st_c1[];
#endif
extern ns_struct ns; extern page tpagemem[16]; extern u8 image[]; extern page_struct texture_pages[16]; extern gl_context context; extern char g_dataPath[]; extern int g_optW, g_optH;

// ---- the game's memory -------------------------------------------------------------------------------------------------
enum { MAXPG = 113, ASIZE = MAXPG * 65536 + 0x100000, HD = 16 };         // the biggest level has 113 pages
static u8 s_mem[ASIZE] __attribute__((aligned(32)));
typedef struct { u32 size, used, pad[2]; } Blk;                          // size with this header; the blocks fill the memory without gaps
#pragma clang section bss = "st_bss"
static int s_memOk; static u8 *s_pg; static int s_npg; static u32 s_pgOfs;       // the level's pages, how many, where in the file
#pragma clang section bss = ""
int g_memPeak;
void *c_malloc(size_t n) {
	Blk *b; u32 z = (n + HD + 15) & ~15u; if (!s_memOk) { s_memOk = 1; b = (Blk *)s_mem; b->size = ASIZE; b->used = 0; }
	for (b = (Blk *)s_mem; (u8 *)b < s_mem + ASIZE; b = (Blk *)((u8 *)b + b->size)) { if (b->used) continue;
		for (;;) { Blk *q = (Blk *)((u8 *)b + b->size); if ((u8 *)q >= s_mem + ASIZE || q->used) break; b->size += q->size; }
		if (b->size < z) continue;
		if (b->size - z >= 64) { Blk *q = (Blk *)((u8 *)b + z); q->size = b->size - z; q->used = 0; b->size = z; } b->used = 1; { int e = (u8 *)b + b->size - s_mem; if (e > g_memPeak) g_memPeak = e; } return b + 1; }
	{ char t[80]; snprintf(t, sizeof t, "no memory for %u bytes\n", (u32)n); plat_log(t); } return 0; }
void *c_calloc(size_t a, size_t b) { void *p = c_malloc(a * b); if (p) memset(p, 0, a * b); return p; }
void c_free(void *p) { if (p) ((Blk *)p - 1)->used = 0; }
void *c_realloc(void *p, size_t n) { Blk *b = (Blk *)p - 1; void *q; u32 o; if (!p) return c_malloc(n); o = b->size - HD; if (n <= o) return p; q = c_malloc(n); if (q) { memcpy(q, p, o); c_free(p); } return q; }
static int memEnd(void) { Blk *b; int e = 0; for (b = (Blk *)s_mem; (u8 *)b < s_mem + ASIZE; b = (Blk *)((u8 *)b + b->size)) { if (b->used) e = (u8 *)b + b->size - s_mem; else if (e == (u8 *)b - s_mem) e += HD; } return e > ASIZE ? ASIZE : e; }

// ---- the level's pages: which 512 byte blocks are not as in the file ----------------------------------------------------
enum { BL = 512, NBL = MAXPG * 128 }; static u32 s_sum[NBL];
static u32 sum(const void *p, int n) { const u32 *s = p; u32 a = 0x9e3779b9, b = 0; for (n >>= 4; n; n--, s += 4) { a = (a ^ s[0]) * 0x01000193; b += a ^ s[1]; a = (a << 7 | a >> 25) + s[2]; b = (b << 11 | b >> 21) ^ s[3] ^ a; } return (a ^ b * 0x85ebca6b) + b; }
void state_pages(void *pages, int n, int ofs) { int i; s_pg = pages; s_npg = n > MAXPG ? MAXPG : n; s_pgOfs = ofs; for (i = 0; i < s_npg * 128; i++) s_sum[i] = sum(s_pg + i * BL, BL); }

// ---- packing: runs and repeats up to 64 KB back ---------------------------------------------------------------------------
static u8 *lz_len(u8 *o, u32 n) { for (; n >= 255; n -= 255) *o++ = 255; *o++ = n; return o; }
#define RD(p) (*(const u32 __attribute__((aligned(1))) *)(p))
static u32 rd4(const u8 *p) { return p[0] | p[1] << 8 | p[2] << 16 | (u32)p[3] << 24; }
int lz_pack(const u8 *s, int n, u8 *out) {
	static int h[4096]; const u8 *lit = s, *p = s, *e = s + n; u8 *o = out; int miss = 0; memset(h, 0xff, sizeof h);
	while (p + 8 < e) { u32 v = rd4(p); int k = (v * 2654435761u) >> 20, c = h[k]; const u8 *q = s + c; h[k] = p - s;
		if (c < 0 || p - q > 65535 || rd4(q) != v) { p += 1 + (miss++ >> 6); continue; }
		{ const u8 *a = p + 4, *b = q + 4; u32 l = p - lit, m; u8 *t = o++; while (a < e && *a == *b) a++, b++; m = a - p - 4;
			*t = (l > 14 ? 15 : l) << 4 | (m > 14 ? 15 : m); if (l > 14) o = lz_len(o, l - 15); memcpy(o, lit, l); o += l; *o++ = p - q; *o++ = (p - q) >> 8; if (m > 14) o = lz_len(o, m - 15); p = lit = a; miss = 0; } }
	{ u32 l = e - lit; *o++ = (l > 14 ? 15 : l) << 4; if (l > 14) o = lz_len(o, l - 15); memcpy(o, lit, l); o += l; } return o - out; }
int lz_unpack(const u8 *s, int n, u8 *out, int cap) {                    // 1 = exactly cap bytes came out
	const u8 *e = s + n; u8 *o = out, *oe = out + cap;
	while (s < e) { u32 t = *s++, l = t >> 4, m = t & 15, d; if (l == 15) { u32 c; do { if (s >= e) return 0; c = *s++; l += c; } while (c == 255); }
		if (l > (u32)(e - s) || l > (u32)(oe - o)) return 0; memcpy(o, s, l); o += l; s += l; if (s >= e) break; if (e - s < 2) return 0; d = s[0] | s[1] << 8; s += 2;
		if (m == 15) { u32 c; do { if (s >= e) return 0; c = *s++; m += c; } while (c == 255); } m += 4; if (!d || d > (u32)(o - out) || m > (u32)(oe - o)) return 0;
		if (d >= m) { memcpy(o, o - d, m); o += m; } else while (m--) { *o = o[-(int)d]; o++; } }
	return o == oe; }

// ---- files ---------------------------------------------------------------------------------------------------------------
#define MAGIC 0x31535243
static void path(char *o, int slot, const char *x) { sprintf(o, slot < 0 ? "%sstates" : "%sstates/slot%d%s", g_dataPath, slot + 1, x); }
static u32 where(void) { u32 v[6]; v[0] = (u32)__start_st_data; v[1] = (u32)__start_st_bss; v[2] = (u32)s_mem; v[3] = __stop_st_bss - __start_st_bss; v[4] = (u32)&context; v[5] = 0; v[5] = sizeof(StHead); { u32 a = g_buildId; int i; for (i = 0; i < 6; i++) a = (a ^ v[i]) * 0x01000193, a ^= a >> 15; return a; } }
#ifdef PHONE
#define CODE ((u32)st_c0)
#else
#define CODE 0u
#endif
int state_head(int slot, StHead *h) {                                    // 0 empty, 1 fits, 2 made by another version of the program
	char p[320]; int f, z, ok; path(p, slot, ""); if (p_stat(p, &z) != 1) { char t[320]; path(t, slot, ".tmp"); if (p_stat(t, &z) != 1) return 0; f = p_open(t, 0); if (f < 0) return 0; ok = p_read(f, 0, h, sizeof *h) == sizeof *h && h->magic == MAGIC && (int)(sizeof *h + h->len) == z; p_close(f); if (!ok || p_rename(t, p)) return 0; }      // power went off between the two steps
	f = p_open(p, 0); if (f < 0) return 0; ok = p_read(f, 0, h, sizeof *h) == sizeof *h && h->magic == MAGIC; p_close(f); return !ok ? 2 : h->where == where() ? 1 : 2; }

static u8 *s_o; static void put(const void *p, int n) { int k = n > 0 ? lz_pack(p, n, s_o + 8) : 0; ((u32 *)s_o)[0] = n; ((u32 *)s_o)[1] = k; s_o += 8 + ((k + 3) & ~3); }
int state_save(int slot, const u16 *thumb, const u16 *scr, int st) {
	static StHead h; static u8 bits[NBL / 8]; char a[320], b[320]; int i, n = 0, nb = s_npg * 128, end = memEnd(), lo = s_pg - s_mem, hi = lo + s_npg * 65536, cap, f, ok; u8 *buf, *t; u32 el = GetTicksElapsed(); extern u16 g_stScr[];
	memset(bits, 0, sizeof bits); for (i = 0; i < nb; i++) if (sum(s_pg + i * BL, BL) != s_sum[i]) { bits[i >> 3] |= 1 << (i & 7); n++; }
	for (i = 0; i < g_optH; i++) memcpy(g_stScr + i * g_optW, scr + i * st, g_optW * 2);
	cap = (__stop_st_data - __start_st_data) + (__stop_st_bss - __start_st_bss) + end - (hi - lo) + n * BL + sizeof bits + g_optW * g_optH * 2; cap += cap / 200 + 4096;
	buf = p_alloc(cap); if (!buf) return -1; t = p_alloc(n * BL + 4); if (!t) { p_free(buf); return -1; }
	for (i = n = 0; i < nb; i++) if (bits[i >> 3] >> (i & 7) & 1) memcpy(t + n++ * BL, s_pg + i * BL, BL);
	s_o = buf; put(__start_st_data, __stop_st_data - __start_st_data); put(__start_st_bss, __stop_st_bss - __start_st_bss); put(s_mem, lo); put(s_mem + hi, end - hi); put(bits, nb / 8); put(t, n * BL); put(g_stScr, g_optW * g_optH * 2); p_free(t);
	memset(&h, 0, sizeof h); h.magic = MAGIC; h.where = where(); h.code = CODE; h.lid = ns.ldat->lid; h.elapsed = el; h.w = g_optW; h.h = g_optH; h.lo = lo; h.hi = hi; h.end = end; h.ofs = s_pgOfs; h.len = s_o - buf; h.check = sum(buf, h.len); plat_date(h.date, sizeof h.date); memcpy(h.thumb, thumb, sizeof h.thumb);
	path(a, -1, ""); p_mkdir(a); path(a, slot, ".tmp"); path(b, slot, ""); f = p_open(a, 1); ok = 0; if (f >= 0) { ok = p_write(f, 0, &h, sizeof h) == sizeof h && p_write(f, sizeof h, buf, h.len) == (int)h.len; p_close(f); } p_free(buf);
	if (!ok) { p_remove(a); return -2; } p_remove(b); if (p_rename(a, b)) return -2;
	{ char m[120]; snprintf(m, sizeof m, "state %d saved: level %x, %d blocks changed, %d bytes\n", slot + 1, h.lid, n, h.len); plat_log(m); } return 0; }

static void shift(char *a, char *b, u32 from, u32 len, u32 by) { u32 *p = (u32 *)a; for (; (char *)p < b; p++) if (*p - from < len) *p += by; }
static u8 *get(u8 *s, void *d, int n) { u32 r = ((u32 *)s)[0], k = ((u32 *)s)[1]; return r == (u32)n && (!n || lz_unpack(s + 8, k, d, n)) ? s + 8 + ((k + 3) & ~3) : 0; }
static int readLevel(int f, int from, int to) { int o = from * BL, n = (to - from) * BL, r = p_read(f, s_pgOfs + o, s_pg + o, n); if (r < 0) return 0; if (r < n) memset(s_pg + o + r, 0, n - r); return 1; }
int state_load(int slot) {                                               // 0 good; < 0: nothing was changed; the game must not go on when the level file cannot be read any more (exit)
	static StHead h; static u8 bits[NBL / 8]; char p[320]; int f, i, j, n = 0, nb, z, same, r, bad = 0; u8 *buf, *s, *t; u32 lid = ns.ldat->lid; extern u16 g_stScr[]; u8 *oldPg = s_pg; int oldN = s_npg;
	r = state_head(slot, &h); if (r != 1) return r ? -4 : -3; path(p, slot, ""); f = p_open(p, 0); if (f < 0) return -3; z = p_size(f); if (z != (int)(sizeof h + h.len)) { p_close(f); return -3; }
	buf = p_alloc(h.len); if (!buf) { p_close(f); return -1; } r = p_read(f, sizeof h, buf, h.len); p_close(f); if (r != (int)h.len || sum(buf, h.len) != h.check) { p_free(buf); return -3; }
	sprintf(p, "%ss%07x.nsf", g_dataPath, h.lid); f = p_open(p, 0); if (f < 0) { p_free(buf); return -3; }
	for (s = buf, i = 0; i < 5; i++) s += 8 + ((((u32 *)s)[1] + 3) & ~3); n = ((u32 *)s)[0]; t = p_alloc(n + 4); if (!t) { p_close(f); p_free(buf); return -1; }
	s = get(buf, __start_st_data, __stop_st_data - __start_st_data); if (s) s = get(s, __start_st_bss, __stop_st_bss - __start_st_bss);
	if (s) { same = h.lid == lid && oldPg == s_pg && oldN == s_npg; nb = s_npg * 128; s = get(s, s_mem, h.lo); } if (s) s = get(s, s_mem + h.hi, h.end - h.hi); if (s) s = get(s, bits, nb / 8); if (s) s = get(s, t, n); if (!s) { plat_log("state does not unpack\n"); p_exit(5); }
	if (h.code != CODE) {                                                /* the program lies elsewhere than when this was saved */
#ifdef PHONE
		u32 c = st_c1 - st_c0, by = CODE - h.code; shift(__start_st_data, __stop_st_data, h.code, c, by); shift(__start_st_bss, (char *)tpagemem < __start_st_bss ? __stop_st_bss : (char *)tpagemem, h.code, c, by); shift((char *)(tpagemem + 16), __stop_st_bss, h.code, c, by);
#endif
	}
	if (!same) { bad = !readLevel(f, 0, nb); if (!bad) state_pages(s_pg, s_npg, s_pgOfs); }
	else for (i = 0; i < nb && !bad; i = j + 1) { for (j = i; j < nb && !(bits[j >> 3] >> (j & 7) & 1) && sum(s_pg + j * BL, BL) != s_sum[j]; j++) ; if (j > i) bad = !readLevel(f, i, j); }
	p_close(f); if (bad) { plat_log("the level file cannot be read\n"); p_exit(3); }
	for (i = n = 0; i < nb; i++) if (bits[i >> 3] >> (i & 7) & 1) memcpy(s_pg + i * BL, t + n++ * BL, BL);
	if (h.w == (u32)g_optW && h.h == (u32)g_optH && get(s, g_stScr, h.w * h.h * 2)) gfx_restored(g_stScr); else gfx_restored(0);
	p_free(t); p_free(buf); SetTicksElapsed(h.elapsed); { char m[100]; snprintf(m, sizeof m, "state %d loaded: level %x (was %x)\n", slot + 1, h.lid, lid); plat_log(m); } return 0; }
