// Rasteriser (from our CTR port): triangles with 4, 8, 15 bit textures into a 15 bit picture, for a processor without divide or float
#include "rast.h"
#define CIN static inline __attribute__((always_inline))
typedef unsigned long long u64; typedef long long s64; typedef signed short s16; typedef signed char s8;
Target T; Texture X; Stat g_gs;
static u16 s_clutMod[256];

// ---- colour arithmetic ---------------------------------------------------------------------------------------------
CIN u32 addSat(u32 b, u32 f) {
	u32 t = (b & 0x7c1f) + (f & 0x7c1f), g = (b & 0x3e0) + (f & 0x3e0), m = t & 0x8020; t |= m - (m >> 5); m = g & 0x400; g |= m - (m >> 5);
	return (t & 0x7c1f) | (g & 0x3e0);
}
CIN u32 blend(int k, u32 b, u32 f) {
	if (k == 0) return ((b & 0x7bde) >> 1) + ((f & 0x7bde) >> 1);
	if (k == 1) return addSat(b, f);
	if (k == 3) return addSat(b, (f >> 2) & 0x1ce7);
	{ u32 t = ((b & 0x7c1f) | 0x8020) - (f & 0x7c1f), g = ((b & 0x3e0) | 0x400) - (f & 0x3e0), m = t & 0x8020; t &= m - (m >> 5); m = g & 0x400; g &= m - (m >> 5);
	  return (t & 0x7c1f) | (g & 0x3e0); }
}
CIN u32 sat5(u32 v) { return v > 31 ? 31 : v; }
CIN u32 modc(u32 c, u32 r, u32 g, u32 b) {                            // r,g,b 0..255, 128 = unchanged
	return sat5(((c & 31) * r) >> 7) | sat5((((c >> 5) & 31) * g) >> 7) << 5 | sat5((((c >> 10) & 31) * b) >> 7) << 10 | (c & 0x8000);
}

// ---- spans ---------------------------------------------------------------------------------------------------------
// TM 0 none 1: 4 bit 2: 8 bit 3: 15 bit; GS gouraud; SM -1 opaque else blend mode
typedef struct { int u, v, r, g, b, du, dv, dr, dg, db; } Grad;
typedef void (*SpanFn)(u16 *d, int n, const Grad *g, u32 flat);
CIN u32 texel(int tm, const u8 *t, const u16 *cl, u32 u, u32 v) {     // u,v 16.16
	u32 o = (v >> 9) & (127 << 7);
	if (tm == 1) { u32 b = t[o + ((u >> 17) & 127)]; return cl[(b >> ((u >> 14) & 4)) & 15]; }
	if (tm == 2) return cl[t[o + ((u >> 16) & 127) + ((u >> 9) & 16384)]];
	return *(const u16 *)(t + o + ((u >> 15) & 126) + ((u >> 8) & (3 << 14)));
}
CIN void span(u16 *d, int n, const Grad *G, u32 flat, int tm, int gs, int sm) {
	int u = G->u, v = G->v, du = G->du, dv = G->dv, r = G->r, g = G->g, b = G->b, dr = G->dr, dg = G->dg, db = G->db;
	const u8 *t = X.tex; const u16 *cl = X.clut; u16 *e = d + n;
	do {
		u32 c;
		if (tm) {
			u32 uu = u, vv = v;
			c = texel(tm, t, cl, uu, vv); u += du; v += dv;
			if (c) {
				if (gs) c = modc(c, (u32)r >> 16, (u32)g >> 16, (u32)b >> 16);
				if (sm >= 0 && (c & 0x8000)) c = blend(sm, *d, c) | 0x8000;
				*d = c;
			}
		} else {
			c = gs ? ((u32)r >> 19) | ((u32)g >> 19) << 5 | ((u32)b >> 19) << 10 : flat;
			if (sm >= 0) c = blend(sm, *d, c);
			*d = c;
		}
		if (gs) { r += dr; g += dg; b += db; }
	} while (++d < e);
}
#define F(tm, gs, sm, nm) static void sp_##tm##gs##nm(u16 *d, int n, const Grad *G, u32 f) { span(d, n, G, f, tm, gs, sm); }
#define F5(tm, gs) F(tm, gs, -1, o) F(tm, gs, 0, a) F(tm, gs, 1, b) F(tm, gs, 2, c) F(tm, gs, 3, d)
F5(0,0) F5(0,1) F5(1,0) F5(1,1) F5(2,0) F5(2,1) F5(3,0) F5(3,1)
#define R5(p, tm, gs) { p##_##tm##gs##o, p##_##tm##gs##a, p##_##tm##gs##b, p##_##tm##gs##c, p##_##tm##gs##d }
static const SpanFn s_spans[4][2][5] = { { R5(sp,0,0), R5(sp,0,1) }, { R5(sp,1,0), R5(sp,1,1) }, { R5(sp,2,0), R5(sp,2,1) }, { R5(sp,3,0), R5(sp,3,1) } };

// ---- fast rows: 4 bit texture on a picture page, no texture window ---------------------------------------------------
// uv: v 8.8 high, u 8.8 low; rb: b 8.7 high, r 8.7 low; g 8.7. Colour steps never leave 0..255 inside a triangle (+ a margin, see tri).
typedef struct { int xl, xr, dl, dr, n; u16 *row; int u, v, du, dv, uy, vy, r, g, b, dr_, dg_, db_, ry, gy, by; } Rows;
typedef void (*RowFn)(Rows *w);
#if defined(__arm__)
CIN u32 us5(int v) { u32 r; __asm__("usat %0, #5, %1, asr #14" : "=r"(r) : "r"(v)); return r; }
#else
CIN u32 us5(int v) { v >>= 14; return v < 0 ? 0 : v > 31 ? 31 : v; }
#endif
CIN void rows(Rows *w, int gs, int sm, int m8) {
	const u8 *tex = X.tex; const u16 *cl = X.clut; int xl = w->xl, xr = w->xr, n = w->n, cx0 = T.x0, cx1 = T.x1; u16 *row = w->row;
	int U = w->u, V = w->v, R = w->r, Gc = w->g, B = w->b; u32 duv = ((u32)(w->dv >> 8) << 16) + (u32)(w->du >> 8), drb = ((u32)(w->db_ >> 9) << 16) + (u32)(w->dr_ >> 9); int dg = w->dg_ >> 9;
	do {
		int p0 = (xl + 0xffff) >> 16, p1 = (xr + 0xffff) >> 16;
		if (p0 < cx0) p0 = cx0;
		if (p1 > cx1) p1 = cx1;
		while (p0 < p1) {
			u16 *d = row + p0, *e; int k = p1 - p0; u32 uv, rb = 0; int g = 0;
			if (k > 64) k = 64;                                // start values are exact again every 64 pixels
			e = d + k; uv = ((u32)((V + p0 * w->dv) >> 8) << 16) + ((u32)((U + p0 * w->du) >> 8) & 0xffff);
			if (gs) { rb = ((u32)((B + p0 * w->db_) >> 9) << 16) + ((u32)((R + p0 * w->dr_) >> 9) & 0xffff); g = (Gc + p0 * w->dg_) >> 9; }
			p0 += k; g_gs.px += k;
			do {
				u32 c; if (m8) c = cl[tex[((uv >> 17) & (127 << 7)) + ((uv >> 8) & 127) + ((uv & 0x8000) >> 1)]]; else { c = tex[((uv >> 17) & (127 << 7)) + ((uv >> 9) & 127)]; if (uv & 0x100) c >>= 4; c = cl[c & 15]; } uv += duv;
				if (c) {
					u32 q = c;
					if (gs) q = us5((int)(s16)(c & 31) * (s16)rb) | us5((int)(s16)((c >> 5) & 31) * (s16)g) << 5 | us5((int)(s16)((c >> 10) & 31) * (s16)(rb >> 16)) << 10;
					if (sm >= 0 && (c & 0x8000)) q = blend(sm, *d, q);
					*d = q;
				}
				if (gs) { rb += drb; g += dg; }
			} while (++d < e);
		}
		xl += w->dl; xr += w->dr; row += FBMAXW; U += w->uy; V += w->vy; if (gs) { R += w->ry; Gc += w->gy; B += w->by; }
	} while (--n);
}
#define RF(gs, sm, nm) static void rw_##gs##nm(Rows *w) { rows(w, gs, sm, 0); } static void rx_##gs##nm(Rows *w) { rows(w, gs, sm, 1); }
RF(0,-1,o) RF(0,0,a) RF(0,1,b) RF(0,2,c) RF(0,3,d) RF(1,-1,o) RF(1,0,a) RF(1,1,b) RF(1,2,c) RF(1,3,d)
static const RowFn s_rows[2][2][5] = { { { rw_0o, rw_0a, rw_0b, rw_0c, rw_0d }, { rw_1o, rw_1a, rw_1b, rw_1c, rw_1d } }, { { rx_0o, rx_0a, rx_0b, rx_0c, rx_0d }, { rx_1o, rx_1a, rx_1b, rx_1c, rx_1d } } };
static RowFn s_rowFn;

// ---- small opaque triangles (most of them): at most 64 x 64 pixels and inside the clip, everything stepped in packed form ------------------------
// uv as in Rows, relative to column 0 of the box; gg: green 8.7 high, pixels left low (its step also counts down). xl, xr: 16.16 + 0xffff from the box' left.
typedef struct { int xl, xr; u32 uv, rb, gg; u16 *row; int dl, dr; u32 uvy, rby, ggy; int stride; u32 duv, drb, dgg; const u8 *tex; const u16 *clut; int n; } Box;
void box_0(Box *w); void box_1(Box *w); void box8_0(Box *w); void box8_1(Box *w);
typedef void (*BoxFn)(Box *w); static BoxFn s_boxFn;
#if defined(__arm__)
#define BOXROW " ldmia r0, {r1-r6}\n add r7, r0, #24\n ldmia r7, {r7-r12}\n"           /* xl xr uv rb gg row + their steps */ \
	" add r7, r1, r7\n add r8, r2, r8\n add r9, r3, r9\n add r10, r4, r10\n add r11, r5, r11\n add r12, r6, r12\n stmia r0, {r7-r12}\n mov r10, r1, asr #16\n mov r11, r2, asr #16\n cmp r10, r11\n bge 8f\n"
#define BOXEND "8: ldr r1, [r0, #68]\n subs r1, r1, #1\n str r1, [r0, #68]\n bne 1b\n ldmfd sp!, {r4-r11, pc}\n"
#define TX(uv, a, b) " uxtb " a ", " uv ", ror #8\n mov " b ", " uv ", lsr #24\n movs " a ", " a ", lsr #1\n add " b ", r8, " b ", lsl #7\n ldrb " b ", [" b ", " a "]\n"
__asm__(".text\n.arm\n.align 5\n.global box_1\n.type box_1,%function\nbox_1:\n stmfd sp!, {r4-r11, lr}\n1:" BOXROW
" add r1, r6, r10, lsl #1\n add r12, r0, #48\n mov r2, r3\n mov r3, r4\n add r4, r5, r11\n mov lr, r10\n ldmia r12, {r5-r9}\n"            /* r1 dst r2 uv r3 rb r4 gg r5 duv r6 drb r7 dgg r8 texels r9 palette */
" mla r2, lr, r5, r2\n mla r3, lr, r6, r3\n mla r4, lr, r7, r4\n"
"2:" TX("r2", "r10", "r11") " add r2, r2, r5\n movcs r11, r11, lsr #4\n andcc r11, r11, #15\n add r11, r9, r11, lsl #1\n ldrh r11, [r11]\n add r1, r1, #2\n cmp r11, #0\n beq 3f\n"
" and r10, r11, #0x1f\n and r12, r11, #0x3e0\n smulbb r10, r10, r3\n and lr, r11, #0x7c00\n smulbt r12, r12, r4\n smulbt lr, lr, r3\n usat r10, #5, r10, asr #14\n usat r12, #5, r12, asr #19\n usat lr, #5, lr, asr #24\n orr r10, r10, r12, lsl #5\n orr r10, r10, lr, lsl #10\n strh r10, [r1, #-2]\n"
"3: add r4, r4, r7\n add r3, r3, r6\n movs r10, r4, lsl #16\n bne 2b\n" BOXEND
".align 5\n.global box_0\n.type box_0,%function\nbox_0:\n stmfd sp!, {r4-r11, lr}\n1:" BOXROW
" add r1, r6, r10, lsl #1\n mov lr, r10\n sub r6, r11, r10\n ldr r5, [r0, #48]\n ldr r8, [r0, #60]\n ldr r9, [r0, #64]\n mla r2, lr, r5, r3\n"           /* r6 pixels left */
" tst r6, #1\n beq 4f\n" TX("r2", "r10", "r11") " add r2, r2, r5\n movcs r11, r11, lsr #4\n andcc r11, r11, #15\n add r11, r9, r11, lsl #1\n ldrh r11, [r11]\n sub r6, r6, #1\n cmp r11, #0\n strhne r11, [r1]\n add r1, r1, #2\n"
"4: subs r6, r6, #2\n bmi 8f\n"
"5:" TX("r2", "r10", "r11") " add r2, r2, r5\n movcs r11, r11, lsr #4\n andcc r11, r11, #15\n" TX("r2", "r10", "r12") " add r11, r9, r11, lsl #1\n add r2, r2, r5\n ldrh r11, [r11]\n movcs r12, r12, lsr #4\n andcc r12, r12, #15\n add r12, r9, r12, lsl #1\n ldrh r12, [r12]\n"
" cmp r11, #0\n strhne r11, [r1]\n cmp r12, #0\n strhne r12, [r1, #2]\n add r1, r1, #4\n subs r6, r6, #2\n bpl 5b\n" BOXEND);
// 8 bit: 256 texels a line, the right half lies 16384 further on (next texture page)
#define TX8(uv, a, b) " uxtb " a ", " uv ", ror #8\n mov " b ", " uv ", lsr #24\n tst " a ", #128\n add " b ", r8, " b ", lsl #7\n addne " b ", " b ", #0x3f80\n ldrb " b ", [" b ", " a "]\n"
__asm__(".text\n.arm\n.align 5\n.global box8_1\n.type box8_1,%function\nbox8_1:\n stmfd sp!, {r4-r11, lr}\n1:" BOXROW
" add r1, r6, r10, lsl #1\n add r12, r0, #48\n mov r2, r3\n mov r3, r4\n add r4, r5, r11\n mov lr, r10\n ldmia r12, {r5-r9}\n"            /* r1 dst r2 uv r3 rb r4 gg r5 duv r6 drb r7 dgg r8 texels r9 palette */
" mla r2, lr, r5, r2\n mla r3, lr, r6, r3\n mla r4, lr, r7, r4\n"
"2:" TX8("r2", "r10", "r11") " add r2, r2, r5\n add r11, r9, r11, lsl #1\n ldrh r11, [r11]\n add r1, r1, #2\n cmp r11, #0\n beq 3f\n"
" and r10, r11, #0x1f\n and r12, r11, #0x3e0\n smulbb r10, r10, r3\n and lr, r11, #0x7c00\n smulbt r12, r12, r4\n smulbt lr, lr, r3\n usat r10, #5, r10, asr #14\n usat r12, #5, r12, asr #19\n usat lr, #5, lr, asr #24\n orr r10, r10, r12, lsl #5\n orr r10, r10, lr, lsl #10\n strh r10, [r1, #-2]\n"
"3: add r4, r4, r7\n add r3, r3, r6\n movs r10, r4, lsl #16\n bne 2b\n" BOXEND
".align 5\n.global box8_0\n.type box8_0,%function\nbox8_0:\n stmfd sp!, {r4-r11, lr}\n1:" BOXROW
" add r1, r6, r10, lsl #1\n mov lr, r10\n sub r6, r11, r10\n ldr r5, [r0, #48]\n ldr r8, [r0, #60]\n ldr r9, [r0, #64]\n mla r2, lr, r5, r3\n"           /* r6 pixels left */
" tst r6, #1\n beq 4f\n" TX8("r2", "r10", "r11") " add r2, r2, r5\n add r11, r9, r11, lsl #1\n ldrh r11, [r11]\n sub r6, r6, #1\n cmp r11, #0\n strhne r11, [r1]\n add r1, r1, #2\n"
"4: subs r6, r6, #2\n bmi 8f\n"
"5:" TX8("r2", "r10", "r11") " add r2, r2, r5\n" TX8("r2", "r10", "r12") " add r11, r9, r11, lsl #1\n add r2, r2, r5\n ldrh r11, [r11]\n add r12, r9, r12, lsl #1\n ldrh r12, [r12]\n"
" cmp r11, #0\n strhne r11, [r1]\n cmp r12, #0\n strhne r12, [r1, #2]\n add r1, r1, #4\n subs r6, r6, #2\n bpl 5b\n" BOXEND);
#else
CIN void boxc(Box *w, int gs, int m8) { int i; do { int p0 = w->xl >> 16, p1 = w->xr >> 16; u32 uv = w->uv + p0 * w->duv, rb = w->rb + p0 * w->drb, gg = w->gg + p0 * w->dgg;
		for (i = p0; i < p1; i++, uv += w->duv, rb += w->drb, gg += w->dgg) { u32 c; if (m8) c = w->clut[w->tex[(uv >> 24) * 128 + ((uv >> 8) & 127) + (uv & 0x8000 ? 16384 : 0)]]; else { c = w->tex[(uv >> 24) * 128 + ((uv >> 9) & 127)]; c = w->clut[uv & 0x100 ? c >> 4 : c & 15]; } if (!c) continue;
			if (gs) c = us5((int)(s16)(c & 31) * (s16)rb) | us5((int)(s16)((c >> 5) & 31) * (s16)(gg >> 16)) << 5 | us5((int)(s16)((c >> 10) & 31) * (s16)(rb >> 16)) << 10; w->row[i] = c; }
		w->xl += w->dl; w->xr += w->dr; w->uv += w->uvy; w->rb += w->rby; w->gg += w->ggy; w->row = (u16 *)((char *)w->row + w->stride); } while (--w->n); }
void box_0(Box *w) { boxc(w, 0, 0); } void box_1(Box *w) { boxc(w, 1, 0); } void box8_0(Box *w) { boxc(w, 0, 1); } void box8_1(Box *w) { boxc(w, 1, 1); }
#endif

// ---- reciprocals: rcp(n) ~ 2^30 / n for 1 <= n < 2^31, as mantissa and shift ------------------------------------------
u32 s_rcp[1025];                                             // 2^30/(1024+i) << 0
static u32 s_rcpy[8193];                                            // 2^28 / n (dy in 1/16)
void rast_init(void) { int i; for (i = 0; i <= 1024; i++) s_rcp[i] = (1u << 31) / (1024 + i);
	for (i = 1; i <= 8192; i++) s_rcpy[i] = (1u << 28) / i; }

static u32 flat15(u32 c) { return ((c >> 3) & 31) | ((c >> 11) & 31) << 5 | ((c >> 19) & 31) << 10; }

// colour * texture for one colour over the whole surface: change the palette instead of every pixel
static u32 s_modKey, s_modClut; static int s_modN;
static void modPalette(u32 col) {
	int i, n = 16; const u16 *s = X.clut; u32 r = col & 255, g = (col >> 8) & 255, b = (col >> 16) & 255;
	for (i = 0; i < n; i++) { u32 c = s[i]; if (c) { c = modc(c, r, g, b); if (!c) c = 1 << 10; } s_clutMod[i] = c; }
	X.clut = s_clutMod; (void)s_modKey; (void)s_modClut; (void)s_modN;
}

CIN int gradOf(int num, u32 rc, int z) { s64 p = (s64)num * (int)rc; return (int)((u32)(p >> 32) << z | (u32)p >> (32 - z)); }          // (num * rc) >> (32 - z), z 1..31

static void tri(const Vtx *a, const Vtx *b, const Vtx *c, SpanFn fn, int tex, int gs, u32 flat) {
	const Vtx *t; int area, y, yb, yc, i; int xl, xr, dl, dr, x02, d02, d; u16 *row; Grad G, L; int neg = 0;
	if (b->y < a->y) { t = a; a = b; b = t; }
	if (c->y < a->y) { t = a; a = c; c = t; }
	if (c->y < b->y) { t = b; b = c; c = t; }
	y = (a->y + 15) >> 4; yc = (c->y + 15) >> 4; if (y < T.y0) y = T.y0;
	if (yc > T.y1) yc = T.y1;
	if (y >= yc) return;
	{ int mn = a->x < b->x ? a->x : b->x, mx = a->x > b->x ? a->x : b->x; if (c->x < mn) mn = c->x; if (c->x > mx) mx = c->x;
	  if (((mn + 15) >> 4) >= T.x1 || ((mx + 15) >> 4) <= T.x0) return; }
	area = (b->x - a->x) * (c->y - a->y) - (c->x - a->x) * (b->y - a->y);      // > 0: b is right of a-c
	if (!area) return;
	g_gs.tris++;
	if (tex || gs) {
		u32 aa = area < 0 ? -area : area; int z = __builtin_clz(aa), sh; u32 rc; int x1 = b->x - a->x, y1 = b->y - a->y, x2 = c->x - a->x, y2 = c->y - a->y;
		// 1/aa = s_rcp[mant] / 2^(31 + 21 - z) ; mant = top 11 bits
		u32 m = aa << z; rc = s_rcp[(m >> 21) - 1024]; { u32 lo = (m >> 11) & 1023, r2 = s_rcp[(m >> 21) - 1023]; rc -= ((rc - r2) * lo) >> 10; }
		sh = z; (void)neg;                                       // result 16.16 per pixel (num is in 1/16 px)
		if (area < 0) { x1 = -x1; y1 = -y1; x2 = -x2; y2 = -y2; }
#define GR(f, dxn, dyn, v0, v1, v2) { int e1 = (v1) - (v0), e2 = (v2) - (v0); L.dxn = gradOf(e1 * y2 - e2 * y1, rc, sh); L.dyn = gradOf(e2 * x1 - e1 * x2, rc, sh); }
		int gxu = 0, gyu = 0;
		(void)gxu; (void)gyu;
		if (tex) { GR(u, du, u, a->u, b->u, c->u); GR(v, dv, v, a->v, b->v, c->v); }
		if (gs) { GR(r, dr, r, a->c & 255, b->c & 255, c->c & 255); GR(g, dg, g, (a->c >> 8) & 255, (b->c >> 8) & 255, (c->c >> 8) & 255);
			GR(b, db, b, (a->c >> 16) & 255, (b->c >> 16) & 255, (c->c >> 16) & 255); }
	}
	// L.u .. L.b hold d/dy for now; value at pixel (px,py) = v0 + (px*16-ax)*dx/16 + (py*16-ay)*dy/16
#define V0(f, dxn, val) (((val) << 16) + 0x8000 - (int)(((s64)a->x * L.dxn + (s64)a->y * L.f) >> 4))
	{ int bu = tex ? V0(u, du, a->u) : 0, bv = tex ? V0(v, dv, a->v) : 0, br = 0, bg = 0, bb = 0; if (gs) { br = V0(r, dr, a->c & 255); bg = V0(g, dg, (a->c >> 8) & 255); bb = V0(b, db, (a->c >> 16) & 255); }
	int lim = 0xff0000, box = 0, bx = 0; Box k;
	G = L;
	if (s_boxFn && yc - y <= 64) { int mn = a->x < b->x ? a->x : b->x, mx = a->x > b->x ? a->x : b->x; if (c->x < mn) mn = c->x; if (c->x > mx) mx = c->x; bx = mn >> 4; box = mx - mn <= 63 * 16 && mn >= T.x0 * 16 + 16 && mx <= T.x1 * 16; }
	if (box) {
#define PK(hi, lo, s) (((u32)(((hi) + (1 << (s - 1))) >> s) << 16) + (u32)(((lo) + (1 << (s - 1))) >> s))
		k.duv = PK(L.dv, L.du, 8); k.uvy = PK(L.v, L.u, 8); k.stride = FBMAXW * 2; k.tex = X.tex; k.clut = X.clut; k.rb = k.gg = k.drb = k.dgg = k.rby = k.ggy = 0;
		if (gs) { k.drb = PK(L.db, L.dr, 9); k.rby = PK(L.b, L.r, 9); k.dgg = ((u32)((L.dg + 256) >> 9) << 16) - 1; k.ggy = (u32)((L.g + 256) >> 9) << 16; } }
	d = c->y - a->y; d02 = d > 0 && d <= 8192 ? (int)(((s64)(c->x - a->x) * s_rcpy[d]) >> 12) : 0;          // 16.16 per 1/1 line, x in 1/16 -> 16.16
	x02 = (a->x << 12) + (int)(((s64)d02 * (y * 16 - a->y)) >> 4);
	yb = (b->y + 15) >> 4; if (yb > yc) yb = yc;
	row = T.base + y * T.stride;
	for (i = 0; i < 2; i++) {
		int ye = i ? yc : yb; const Vtx *p = i ? b : a, *q = i ? c : b; int e, de;
		if (y >= ye) continue;
		d = q->y - p->y; de = d > 0 && d <= 8192 ? (int)(((s64)(q->x - p->x) * s_rcpy[d]) >> 12) : 0;
		e = (p->x << 12) + (int)(((s64)de * (y * 16 - p->y)) >> 4);
		if (area > 0) { xl = x02; dl = d02; xr = e; dr = de; } else { xl = e; dl = de; xr = x02; dr = d02; }
		if (box) { int n = ye - y; k.n = n; k.xl = xl + 0xffff - (bx << 16); k.xr = xr + 0xffff - (bx << 16); k.dl = dl; k.dr = dr; k.row = row + bx;
			{ int u = bu + bx * L.du + y * L.u, v = bv + bx * L.dv + y * L.v; k.uv = ((u32)(v >> 8) << 16) + ((u32)(u >> 8) & 0xffff); }
			if (gs) { int r = br + bx * L.dr + y * L.r, g = bg + bx * L.dg + y * L.g, b_ = bb + bx * L.db + y * L.b; k.rb = ((u32)(b_ >> 9) << 16) + ((u32)(r >> 9) & 0xffff); k.gg = (u32)(g >> 9) << 16; }
			s_boxFn(&k); x02 += d02 * n; row += n * FBMAXW; y = ye; continue; }
		if (s_rowFn) { Rows w; w.xl = xl; w.xr = xr; w.dl = dl; w.dr = dr; w.n = ye - y; w.row = row; w.du = L.du; w.dv = L.dv; w.uy = L.u; w.vy = L.v; w.u = bu + y * L.u; w.v = bv + y * L.v;
			if (gs) { w.r = br + y * L.r; w.g = bg + y * L.g; w.b = bb + y * L.b; w.dr_ = L.dr; w.dg_ = L.dg; w.db_ = L.db; w.ry = L.r; w.gy = L.g; w.by = L.b; }
			s_rowFn(&w); x02 += d02 * w.n; row += w.n * FBMAXW; y = ye; continue; }
		for (; y < ye; y++, row += T.stride, xl += dl, xr += dr) {
			int p0 = (xl + 0xffff) >> 16, p1 = (xr + 0xffff) >> 16;
			if (p0 < T.x0) p0 = T.x0;
			if (p1 > T.x1) p1 = T.x1;
			if (p0 >= p1) continue;
			if (tex) { G.u = bu + p0 * L.du + y * L.u; G.v = bv + p0 * L.dv + y * L.v; }
			if (gs) {
				int w = p1 - p0 - 1, k;
				G.r = br + p0 * L.dr + y * L.r; G.g = bg + p0 * L.dg + y * L.g; G.b = bb + p0 * L.db + y * L.b;
#define CL(f, df) k = G.f + w * G.df; if (G.f < 0) G.f = 0; else if (G.f > lim) G.f = lim; if (k < 0 || k > 0xffffff) { if (k < 0) k = 0; else k = lim; G.df = w ? (k - G.f) / w : 0; }
				CL(r, dr) CL(g, dg) CL(b, db)
			}
			g_gs.spans++; g_gs.px += p1 - p0; if (tex) g_gs.texpx += p1 - p0; if (gs) g_gs.gpx += p1 - p0;
			fn(row + p0, p1 - p0, &G, flat);
			if (gs) { G.dr = L.dr; G.dg = L.dg; G.db = L.db; }
		}
		if (area > 0) x02 = xl; else x02 = xr;
	} }
}

void rast_poly(Vtx *v, int n, int tm, int sm) {                                    // tm 0 no texture 1..3: X set; sm -1 opaque or blend mode. quad: 0 1 3, 3 2 0
	int tex = tm != 0, gs = 1, i; u32 flat = 0; SpanFn fn;
	if (((v[0].c ^ v[1].c) & 0xf8f8f8) == 0 && ((v[0].c ^ v[2].c) & 0xf8f8f8) == 0 && (n == 3 || ((v[0].c ^ v[3].c) & 0xf8f8f8) == 0)) gs = 0;
	if (tex) { if (!gs && (v[0].c & 0xf8f8f8) != 0x808080) { if (tm == 1) modPalette(v[0].c); else gs = 1; } }
	else if (!gs) flat = flat15(v[0].c);
	fn = s_spans[tm][gs][sm + 1]; s_rowFn = tm == 1 || tm == 2 ? s_rows[tm - 1][gs][sm + 1] : 0; s_boxFn = sm >= 0 || !tex || tm > 2 ? 0 : tm == 1 ? gs ? box_1 : box_0 : gs ? box8_1 : box8_0;
	if ((s_rowFn || s_boxFn) && gs) for (i = 0; i < n; i++) { u32 c = v[i].c; if ((c & 0xff) > 252) c = (c & ~0xffu) | 252; if ((c & 0xff00) > 0xfc00) c = (c & ~0xff00u) | 0xfc00; if ((c & 0xff0000) > 0xfc0000) c = (c & ~0xff0000u) | 0xfc0000; v[i].c = c; }
	tri(&v[0], &v[1], &v[n == 4 ? 3 : 2], fn, tex, gs, flat); if (n == 4) tri(&v[3], &v[2], &v[0], fn, tex, gs, flat);
}
void rast_dark(int x0, int y0, int x1, int y1, int b) { u32 c = b >> 3; u16 *r = T.base + y0 * T.stride; int x; c |= c << 5 | c << 10; for (; y0 < y1; y0++, r += T.stride) for (x = x0; x < x1; x++) r[x] = blend(2, r[x], c); }
