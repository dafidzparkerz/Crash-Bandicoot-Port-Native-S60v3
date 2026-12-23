// Crash Bandicoot: from the game's worlds, objects and texts to a sorted list of polygons (the console's GTE work), and the list to the picture
#include "common.h"
#include "globals.h"
#include "gfx.h"
#include "level.h"
#include "slst.h"
#include "audio.h"
#include "pbak.h"
#include "title.h"
#include "pc/time.h"
#include "pc/gfx/gl.h"
#include "pc/gfx/soft.h"
#include "rast.h"
#include "plat_api.h"
#include "psx/card.h"
#include <string.h>
#include <stdlib.h>
#define CIN static inline __attribute__((always_inline))
typedef long long s64; typedef signed short s16;

#pragma clang section bss = "st_bss"
gl_context context;
#pragma clang section bss = ""
int g_back[3]; int g_optW = 320, g_optH = 240; unsigned g_prims, g_primsMax;
extern ns_struct ns; extern entry *cur_zone; extern int paused, draw_count, pause_status; extern rgb8 sky_color, next_sky_color; extern pbak_frame *cur_pbak_frame;
extern const quad28_t uv_map[600]; extern page_struct texture_pages[16]; extern page tpagemem[16]; extern sw_transform_struct params; extern lid_t cur_lid;
extern uint32_t screen_proj;
extern rgb far_color1, far_color2; extern int32_t far_t1, far_t2;

static u16 s_fb[2][FBMAXW * FBMAXH]; static int s_cur;
static u8 s_tex[8 * 65536 + 4096] __attribute__((aligned(32)));

// ---- texture pages: the page's four blocks (128 bytes wide) one after the other ---------------------------------------
void tex_page(int idx, void *pg) {
	const u8 *s = pg; u8 *d = s_tex + (idx & 7) * 65536; int b, y;
	for (b = 0; b < 4; b++) for (y = 0; y < 128; y++, d += 128) memcpy(d, s + y * 512 + b * 128, 128);
}
static int pageOf(eid_t tpag) {
	static int last; entry_ref r; eid_t e; int i; r.eid = tpag; e = r.is_eid ? tpag : r.value ? r.en->eid : 0;
	if (texture_pages[last + 8].eid == e) return last;
	for (i = 0; i < 8; i++) if (texture_pages[i + 8].eid == e) { last = i; return i; }
	return -1;
}

// ---- polygon list ----------------------------------------------------------------------------------------------------
typedef struct Prim { struct Prim *next; s16 x[4], y[4]; u32 c[4]; u8 uv[4][2]; const u8 *tex; const u16 *clut; u8 n, tm, semi, pad; } Prim;
#define NPRIM 5000
static Prim s_prim[NPRIM]; static int s_np;
CIN Prim *newPrim(void) { return s_np < NPRIM ? &s_prim[s_np++] : 0; }
CIN void link_(void *ot, int z, Prim *p) { p->next = ((Prim **)ot)[z]; ((Prim **)ot)[z] = p; }
CIN u32 w32(const void *p) { return *(const u32 *)p; }

// colour word: r g b, clut_x 4 bits, no_cull, semi 2 bits, textured; region word: offs_y 5 bits, -, clut_y 7, offs_x 5, segment 2, mode 2, uv_idx 10
#define C_TEX(c) ((c) >> 31)
#define C_SEMI(c) ((c) >> 29 & 3)
#define C_NOCULL(c) ((c) >> 28 & 1)
// world polygon
#define P_PHASE(a, b) ((a) & 31)
#define P_PAGE(a, b) ((a) >> 5 & 7)
#define P_T(a, b) ((a) >> 8 & 0xfff)
#define P_C(a, b) ((a) >> 20)
#define P_MASK(a, b) ((b) >> 1 & 15)
#define P_PER(a, b) ((b) >> 5 & 7)
#define P_B(a, b) ((b) >> 8 & 0xfff)
#define P_A(a, b) ((b) >> 20)
CIN int setTex(Prim *p, u32 col, u32 rgn, int page, int n) {
	int cm = (rgn >> 20) & 3, uv = rgn >> 22, i, ox, oy; const vec28 *q; if (page < 0 || cm > 2) return 0;
	if (uv >= 600) return 0; q = (const vec28 *)&uv_map[uv];
	ox = ((rgn >> 13) & 31) << (3 - cm); oy = (rgn & 31) * 4;
	for (i = 0; i < n; i++) { p->uv[i][0] = ox + q[i].x; p->uv[i][1] = oy + q[i].y; }
	p->tex = s_tex + page * 65536 + ((rgn >> 18) & 3) * 16384; p->clut = (const u16 *)&tpagemem[page + 8] + (col >> 24 & 15) * 16 + ((rgn >> 6) & 127) * 256; p->tm = cm + 1; return 1;
}

// ---- projection: as the console does it, in 1/16 pixels of our picture ---------------------------------------------------
static int s_kx, s_ky, s_ox, s_oy, s_lx0, s_lx1, s_ly0, s_ly1, s_zmin, s_W16, s_H16;
static void setProj(void) {
	int sx = params.screen.x, sy = params.screen.y; s_kx = params.screen_proj * g_optW / 32; s_ky = params.screen_proj * 16 * g_optH / 216;
	s_ox = (sx + 256) * g_optW / 32; s_oy = (sy + 108) * 16 * g_optH / 216; s_lx0 = -768 * g_optW / 32; s_lx1 = 1280 * g_optW / 32; s_ly0 = -916 * 16 * g_optH / 216; s_ly1 = 1132 * 16 * g_optH / 216;
	if (s_ly0 < -32000) s_ly0 = -32000; if (s_ly1 > 32000) s_ly1 = 32000;
	s_zmin = params.screen_proj / 2; if (s_zmin < 4) s_zmin = 4; s_W16 = g_optW * 16; s_H16 = g_optH * 16;
}
typedef struct { u32 key; s16 x, y; int z; u32 c; int lr, lg, lb; } Vc;
// 1: visible for the console (it drops polygons with points nearer than half the screen distance or far outside)
CIN int project(int x, int y, int z, Vc *o) {
	int k, sx, sy; u32 m; int rc; u32 i;
	if ((s16)x != x || (s16)y != y || (u32)z > 0xffff || z <= s_zmin) return 0;
	k = __builtin_clz(z); m = (u32)z << k; i = (m >> 21) - 1024; rc = (int)(s_rcp[i] - (((s_rcp[i] - s_rcp[i + 1]) * ((m >> 11) & 1023)) >> 10)) << 9;
	sx = (int)(((s64)(x * s_kx) * rc) >> 32) >> (29 - k); sy = (int)(((s64)(y * s_ky) * rc) >> 32) >> (29 - k);
	sx += s_ox; sy += s_oy; if (sx < s_lx0 || sx >= s_lx1 || sy < s_ly0 || sy >= s_ly1) return 0;
	o->x = sx; o->y = sy; o->z = z; return 1;
}
typedef struct { int a, b, c, d, e, f, g, h, i, x, y, z; } M;
static void setM(M *o, const mat16 *m, const vec *t) { o->a = m->m[0][0]; o->b = m->m[0][1]; o->c = m->m[0][2]; o->d = m->m[1][0]; o->e = m->m[1][1]; o->f = m->m[1][2]; o->g = m->m[2][0]; o->h = m->m[2][1]; o->i = m->m[2][2]; o->x = t->x; o->y = t->y; o->z = t->z; }
CIN int transform(const M *m, int x, int y, int z, Vc *o) {
	return project(((m->a * x + m->b * y + m->c * z) >> 12) + m->x, ((m->d * x + m->e * y + m->f * z) >> 12) + m->y, ((m->g * x + m->h * y + m->i * z) >> 12) + m->z, o); }
CIN int outside(const Vc *a, const Vc *b, const Vc *c) {
	return (a->x < 0 && b->x < 0 && c->x < 0) || (a->y < 0 && b->y < 0 && c->y < 0) || (a->x >= s_W16 && b->x >= s_W16 && c->x >= s_W16) || (a->y >= s_H16 && b->y >= s_H16 && c->y >= s_H16); }

// ---- worlds -----------------------------------------------------------------------------------------------------------
enum { SH_NONE, SH_FOG, SH_RIPPLE, SH_LIGHT, SH_DARK, SH_DARK2 };
#define NVC 256
static Vc s_vc[NVC];
CIN int clamp255(int v) { return v < 0 ? 0 : v > 255 ? 255 : v; }
CIN u32 toward(u32 c, int r, int g, int b, int t) {                    // t 0..4096
	int cr = c & 255, cg = (c >> 8) & 255, cb = (c >> 16) & 255;
	return clamp255(cr + (((r - cr) * t) >> 12)) | clamp255(cg + (((g - cg) * t) >> 12)) << 8 | clamp255(cb + (((b - cb) * t) >> 12)) << 16; }
static void worlds(poly_id_list *list, void *ot, int far, int anim, int sh) {
	static M mt[8]; static int pg[8][8]; static const wgeo_vertex *vp[8]; static const u32 *pp[8], *tp[8]; static int wfar[8], wsh[8], iv[8][3];
	const u16 *ids = (const u16 *)list->ids; int i, k, minz = 0x7ff, nw = ((zone_header *)cur_zone->items[0])->world_count; u32 done = 0; int fr = params.far_color.r, fg = params.far_color.g, fb = params.far_color.b;
	if (nw > 8) nw = 8; for (i = 0; i < NVC; i++) s_vc[i].key = ~0u;
	setProj();
	for (i = list->len - 1; i >= 0; i--) {
		poly_id id = list->ids[i]; int w = id.world_idx; const u32 *q; u32 w0, w1, col, rgn; Vc *v[3]; int idx[3], zs, z; Prim *p; (void)ids;
		if (!(done >> w & 1)) { zone_world *wd = &params.worlds[w]; done |= 1u << w; if (w >= nw || !wd->header) { vp[w] = 0; continue; }
			setM(&mt[w], &params.m_rot, &wd->trans); for (k = 0; k < 8; k++) pg[w][k] = k < (int)wd->header->tpag_count ? pageOf(wd->header->tpags[k]) : -1;
			vp[w] = wd->vertices; pp[w] = (const u32 *)wd->polygons; tp[w] = (const u32 *)wd->texinfos; wfar[w] = wd->tag & 0xffff; wsh[w] = wd->tag >> 16;
			iv[w][0] = wd->header->trans_x - params.illum.x; iv[w][1] = wd->header->trans_y - params.illum.y; iv[w][2] = wd->header->trans_z - params.illum.z; }
		if (!vp[w]) continue;
		q = pp[w] + id.poly_idx * 2; w0 = q[0]; w1 = q[1];
		idx[0] = P_A(w0, w1); idx[1] = P_B(w0, w1); idx[2] = P_C(w0, w1);
		for (k = 0; k < 3; k++) {
			u32 key = (u32)w << 12 | idx[k]; Vc *c = &s_vc[(idx[k] ^ w * 37) & (NVC - 1)];
			if (k && c == v[0] || k == 2 && c == v[1]) { if (c->key != key) { static Vc spare[2]; c = &spare[k - 1]; c->key = ~0u; } }      // two points of this polygon in one place
			v[k] = c; if (c->key != key) {
				const u32 *vv = (const u32 *)(vp[w] + idx[k]); u32 a = vv[0], b = vv[1]; int x = (s16)(b & 0xfff8), y = (s16)(b >> 16 & 0xfff8), zz = (s16)((a >> 24 << 3) | ((b & 6) << 10) | ((b >> 3) & 0xe000)), fx = b & 1;
				c->key = key; g_gs.verts++; a &= 0xffffff;
				if (sh == SH_RIPPLE && fx) y += params.tri_wave[((x >> 3) + (y >> 3)) & 15];
				if (!transform(&mt[w], x, y, zz, c)) { c->z = -1; continue; }
				if (sh == SH_LIGHT || sh == SH_DARK) { if (fx) a = toward(a, far_color2.r, far_color2.g, far_color2.b, far_t2); else if (far_t1) a = toward(a, far_color1.r, far_color1.g, far_color1.b, far_t1); }
				if ((sh == SH_FOG || sh == SH_DARK) && c->z > wfar[w]) { int t = (c->z - wfar[w]) << (wsh[w] & 15); if (t > 4096) t = 4096; a = toward(a, fr, fg, fb, t); }
				if (sh == SH_DARK2) { int s = abs(x + iv[w][0]) + abs(y + iv[w][1]) + abs(zz + iv[w][2]); s += (s >> (params.shamt_add & 31)) - (s >> (params.shamt_sub & 31)); s += fx ? (int)params.amb_fx1 : (int)params.amb_fx0; if (s < 0) s = 0; if (s > 4095) s = 4095; a = toward(a, fr, fg, fb, s); }
				c->c = a; }
		}
		if (v[0]->z < 0 || v[1]->z < 0 || v[2]->z < 0) continue;
		zs = v[0]->z + v[1]->z + v[2]->z; z = far - (zs >> 5); if (z < 0) z = 0; if (z > 0x7ff) z = 0x7ff; if (z < minz) minz = z; else z = minz;
		if (outside(v[0], v[1], v[2])) continue;
		if (!(p = newPrim())) return;
		{ const u32 *ti = tp[w] + P_T(w0, w1); col = ti[0]; p->tm = 0; p->semi = C_SEMI(col); p->n = 3;
		if (C_TEX(col)) { int mask = P_MASK(w0, w1); rgn = ti[1 + (mask ? (P_PHASE(w0, w1) + (anim >> P_PER(w0, w1))) & (mask << 1 | 1) : 0)]; if (!setTex(p, col, rgn, pg[w][P_PAGE(w0, w1)], 3)) { s_np--; continue; } } }
		for (k = 0; k < 3; k++) { p->x[k] = v[k]->x; p->y[k] = v[k]->y; p->c[k] = v[k]->c; }
		link_(ot, z, p);
	}
}
#define W(n, s) void SwTransformWorlds##n(poly_id_list *l, void *ot, int32_t far, int anim, void **tail, sw_transform_struct *p) { worlds(l, ot, far, anim, s); }
W(, SH_NONE) W(Fog, SH_FOG) W(Ripple, SH_RIPPLE) W(Lightning, SH_LIGHT) W(Dark, SH_DARK) W(Dark2, SH_DARK2)

// ---- objects -----------------------------------------------------------------------------------------------------------
CIN int lim15(int v) { return v < 0 ? 0 : v > 0x7fff ? 0x7fff : v; }
CIN int side(const Vc *a, const Vc *b, const Vc *c) { s64 d = (s64)(b->x - a->x) * (c->y - a->y) - (s64)(c->x - a->x) * (b->y - a->y); return d > 0 ? 1 : d < 0 ? -1 : 0; }
#define NOV 512
static Vc s_ov[NOV];
static void object(const svtx_frame *f, void *ot, const tgeo_polygon *polys, tgeo_header *h, int cull, int far, int lit, int shamt) {       // lit: vertices with normals, else with colours
	const u8 *vb = (const u8 *)f->vertices; const u32 *ti0 = (const u32 *)h->texinfos; int n = h->poly_count, i, k, adj, z; M m; int fx = f->x - 128, fy = f->y - 128, fz = f->z - 128; const int16_t (*lm)[3] = (const int16_t (*)[3])params.m_light.m, (*cm)[3] = (const int16_t (*)[3])params.m_color.m;
	setProj(); setM(&m, &params.m_rot, &params.trans); for (i = 0; i < NOV; i++) s_ov[i].key = ~0u;
	for (i = 0; i < n; i++) {
		const tgeo_polygon *q = &polys[i]; const u32 *ti = ti0 + q->texinfo_idx; u32 col = ti[0]; const u16 *off = &q->a_idx; Vc *v[3]; static Vc spare[2]; int s, bad = 0; Prim *p;
		for (k = 0; k < 3 && !bad; k++) {
			u32 o = off[k]; Vc *c = &s_ov[(o >> 1) * 0xaaab & (NOV - 1)]; if (k && c == v[0] || k == 2 && c == v[1]) { if (c->key != o) { c = &spare[k - 1]; c->key = ~0u; } }
			v[k] = c; if (c->key != o) { const u8 *b = vb + o; c->key = o; c->lr = -1 << 30; g_gs.verts++; if (!transform(&m, (fx + b[0]) * 4, (fy + b[1]) * 4, (fz + b[2]) * 4, c)) c->z = -1; }
			bad = c->z < 0; }
		if (bad) continue;
		adj = 0; s = side(v[0], v[1], v[2]);
		if (s == 0 || (s ^ cull) < 0) { if (!C_NOCULL(col)) continue; if (!lit) adj = 12; }
		if (outside(v[0], v[1], v[2])) continue;
		if (!(p = newPrim())) return;
		p->n = 3; p->tm = 0; p->semi = C_SEMI(col);
		if (C_TEX(col)) { if (!setTex(p, col, ti[2], pageOf(ti[1]), 3)) { s_np--; continue; } }
		if (lit) {
			if (q->is_flat_shaded) p->c[0] = p->c[1] = p->c[2] = col & 0xffffff;
			else { int ir = col & 255, ig = col >> 8 & 255, ib = col >> 16 & 255;
				for (k = 0; k < 3; k++) { Vc *c = v[k];
					if (c->lr == -1 << 30) { const signed char *b = (const signed char *)vb + off[k]; int nx = b[3], ny = b[4], nz = b[5];                      // (normal * 256 * matrix) >> 12
						int a = lim15((lm[0][0] * nx + lm[0][1] * ny + lm[0][2] * nz) >> 4), d = lim15((lm[1][0] * nx + lm[1][1] * ny + lm[1][2] * nz) >> 4), e = lim15((lm[2][0] * nx + lm[2][1] * ny + lm[2][2] * nz) >> 4);
#define CC(j) lim15(g_back[j] + (int)(((s64)cm[j][0] * a + (s64)cm[j][1] * d + (s64)cm[j][2] * e) >> 12))
						c->lr = CC(0); c->lg = CC(1); c->lb = CC(2); }
					{ int r = (ir * c->lr) >> 12, g = (ig * c->lg) >> 12, b = (ib * c->lb) >> 12; p->c[k] = (r > 255 ? 255 : r) | (g > 255 ? 255 : g) << 8 | (b > 255 ? 255 : b) << 16; } } }
		} else { int t1 = (signed char)col, t2 = (signed char)(col >> 8), t3 = (signed char)(col >> 16);
#define CV(t, u) ((t) >= 0 ? (t) * (u) * 32 >> (shamt + 12) : ((128 + (t)) * 255 + (-(t) - 1) * (u)) * 32 >> (shamt + 12))
			for (k = 0; k < 3; k++) { const u8 *b = vb + off[k]; p->c[k] = clamp255(CV(t1, b[3])) | clamp255(CV(t2, b[4])) << 8 | clamp255(CV(t3, b[5])) << 16; } }
		if (lit) { int a = v[0]->z, b = a; for (k = 1; k < 3; k++) { if (v[k]->z < a) a = v[k]->z; if (v[k]->z > b) b = v[k]->z; } z = 3 * (a + b) / 2; } else z = v[0]->z + v[1]->z + v[2]->z;
		z = far - (z >> 5) - adj; if (z < 0) z = 0; if (z > 0x7ff) z = 0x7ff;
		for (k = 0; k < 3; k++) { p->x[k] = v[k]->x; p->y[k] = v[k]->y; }
		link_(ot, z, p);
	}
}
void SwTransformSvtx(svtx_frame *f, void *ot, tgeo_polygon *pl, tgeo_header *h, int32_t cull, uint32_t far, void **t, rect28 *r, int flag, sw_transform_struct *p) { object(f, ot, pl, h, cull, far, 1, 0); }
void SwTransformCvtx(cvtx_frame *f, void *ot, tgeo_polygon *pl, tgeo_header *h, int32_t cull, uint32_t far, void **t, rect28 *r, int shamt, sw_transform_struct *p) { object((svtx_frame *)f, ot, pl, h, cull, far, 0, shamt); }

// flat pictures: corners 0 left bottom 1 right bottom 2 left top 3 right top
static void quadp(void *ot, int x1, int y1, int x2, int y2, const texinfo2 *info, eid_t tpag, int far, const rgb16 *vc) {
	M m; Vc v[4]; int i, z; Prim *p; u32 col = w32(info), rgn = ((const u32 *)info)[1];
	setProj(); setM(&m, &params.m_rot, &params.trans);
	if (!transform(&m, x1, y2, 0, &v[0]) || !transform(&m, x2, y2, 0, &v[1]) || !transform(&m, x1, y1, 0, &v[2]) || !transform(&m, x2, y1, 0, &v[3])) return;
	if (outside(&v[0], &v[1], &v[2]) && outside(&v[1], &v[2], &v[3])) return;
	if (!(p = newPrim())) return; p->n = 4; p->semi = C_SEMI(col); if (!setTex(p, col, rgn, pageOf(tpag), 4)) { s_np--; return; }
	for (i = 0; i < 4; i++) { p->x[i] = v[i].x; p->y[i] = v[i].y; p->c[i] = vc ? clamp255((int)(col & 255) * (s16)vc[i].r >> 8) | clamp255((int)(col >> 8 & 255) * (s16)vc[i].g >> 8) << 8 | clamp255((int)(col >> 16 & 255) * (s16)vc[i].b >> 8) << 16 : col & 0xffffff; }
	z = far - ((v[0].z + v[1].z + v[2].z) >> 5); if (z < 0) z = 0; if (z > 0x7ff) z = 0x7ff; link_(ot, z, p);
}
void SwTransformSprite(void *ot, texinfo2 *info, eid_t tpag, int size, uint32_t far, void **t, rect28 *r, sw_transform_struct *p) { quadp(ot, -size, -size, size, size, info, tpag, far, 0); }
void GfxTransformFragment(gool_frag *f, int32_t z, eid_t tpag, bound2 *b, void *ot) { quadp(ot, b->p1.x, b->p1.y, b->p2.x, b->p2.y, &f->texinfo, tpag, z + 0x800 - screen_proj / 2, 0); }
#ifndef PHONE
int g_art;                                                        // 1: no text, 2: no title picture either (for tools/art.py)
#else
#define g_art 0
#endif
void GfxTransformFontChar(gool_object *obj, gool_glyph *g, int32_t z, eid_t tpag, bound2 *b, void *ot, int gouraud) { if (g_art) return; quadp(ot, b->p1.x, b->p1.y, b->p2.x, b->p2.y, &g->texinfo, tpag, z + 0x800 - screen_proj / 2, gouraud ? obj->vert_colors : 0); }

// ---- pictures and names of the saves on the load screen --------------------------------------------------------------------
static void vram(int op, int page, int block, int x, int y, u8 *b, int w, int h) { int r; u8 *a = tpagemem[page + 8].data + y * 512 + block * 128 + x, *t = s_tex + page * 65536 + block * 16384 + y * 128 + x; if (x + w > 128 || y + h > 128) return; for (r = 0; r < h; r++, a += 512, t += 128, b += w) if (op == 1) { memcpy(a, b, w); memcpy(t, b, w); } else memcpy(b, a, w); }
void sub_8001A850(int op, uint8_t *icon, int idx, uint8_t *clut, uint8_t *image) {                 // 1 save's picture to the texture page, 2 back
	const gool_anim *an = (const gool_anim *)icon; const u32 *w; int page; u32 col, rgn; if (!icon) return;
	if (an->type == 2) w = (const u32 *)(icon + 8 * (idx >> 8) + 8); else if (an->type == 5) w = (const u32 *)(icon + 16 * (idx >> 8) + 12); else return;
	col = w[0]; rgn = w[1]; if ((page = pageOf(an->eid)) < 0) return;
	if (clut) { int k = (col >> 24 & 15) * 32; vram(op, page, k >> 7, k & 127, rgn >> 6 & 127, clut, 32, 1); }
	if (image) { int cm = rgn >> 20 & 3; const vec28 *q = (const vec28 *)&uv_map[(rgn >> 22) % 600]; vram(op, page, rgn >> 18 & 3, (rgn >> 13 & 31) * 4, (rgn & 31) * 4, image, ((q[1].x + 1) << cm) >> 1, q[2].y + 1); } }
void sub_8001A754(char *dst, int id, char *src, int len) { char *s = dst + 12; int j; for (id >>= 8; id > 0; ) if (!*s++) id--;         // the id-th text of the list gets a new content
	for (j = 0; j < len && src[j]; j++) { char c = src[j] & 127; s[j] = c < ' ' ? ' ' : c == '{' ? '(' : c == '}' ? ')' : c == '~' ? '{' : c == '%' ? '}' : c; } for (; j < len; j++) s[j] = ' '; }

// ---- the picture --------------------------------------------------------------------------------------------------------
static int s_over = -1; static u16 s_pic[FBMAXW * FBMAXH]; static int s_picOk, s_picW, s_picH, s_usePic;
static void fill(int y0, int y1, u32 c) { int y, x; if (y1 > g_optH) y1 = g_optH; if (y0 < 0) y0 = 0; c |= c << 16; for (y = y0; y < y1; y++) { u32 *d = (u32 *)(T.base + y * FBMAXW); for (x = (g_optW + 1) / 2; x > 0; x--) *d++ = c; } }
CIN u32 c15(rgb8 c) { return c.r >> 3 | (c.g >> 3) << 5 | (c.b >> 3) << 10; }
static void target(void) { T.base = s_fb[s_cur]; T.stride = FBMAXW; T.x0 = T.y0 = 0; T.x1 = g_optW; T.y1 = g_optH; }
void title_dirty(void) { s_picOk = 0; }
void title_tiles(title_struct *t, uint8_t *image, uint16_t **cl) {      // 32 x 15 tiles of 16 x 16; kept until the title code loads other tiles
	int x, y; s_usePic = 1; if (s_picOk && s_picW == g_optW && s_picH == g_optH) return; s_picOk = 1; s_picW = g_optW; s_picH = g_optH;
	for (y = 0; y < g_optH; y++) { int sy = y * 216 / g_optH + 12; u16 *d = s_pic + y * FBMAXW;
		for (x = 0; x < g_optW; x++) { int sx = x * 512 / g_optW; const tileinfo *c = &t->tileinfos[(sy >> 4) + (sx >> 4) * 16]; const u16 *p = cl[c->clut_idx % 480]; d[x] = p ? p[image[((c->y + (sy & 15)) & 255) * 1024 + ((c->x + (sx & 15)) & 1023)]] & 0x7fff : 0; } }
}
void show_loading(uint8_t *img, int w, int h) {
	const u16 *pal = (const u16 *)img; int x, y, x0 = 256 - w / 2, y0 = 108 - h / 2; target(); fill(0, g_optH, 0);
	for (y = 0; y < g_optH; y++) { int sy = y * 216 / g_optH - y0; if (sy < 0 || sy >= h) continue; for (x = 0; x < g_optW; x++) { int sx = x * 512 / g_optW - x0; if (sx >= 0 && sx < w) T.base[y * FBMAXW + x] = pal[img[512 + sy * w + sx]] & 0x7fff; } }
	plat_present(T.base, g_optW, g_optH, FBMAXW); s_cur ^= 1;
}
#ifndef PHONE
int g_dbgX = -1, g_dbgY; int printf(const char *, ...);           // tests: which polygons cover this point
static void dbg(int z, const Prim *p) { int k, x0 = 99999, x1 = -99999, y0 = 99999, y1 = -99999; for (k = 0; k < p->n; k++) { if (p->x[k] < x0) x0 = p->x[k]; if (p->x[k] > x1) x1 = p->x[k]; if (p->y[k] < y0) y0 = p->y[k]; if (p->y[k] > y1) y1 = p->y[k]; }
	if (g_dbgX * 16 < x0 || g_dbgX * 16 > x1 || g_dbgY * 16 < y0 || g_dbgY * 16 > y1) return; printf("z %d n %d tm %d semi %d col %06x %06x %06x box %d,%d %d,%d uv", z, p->n, p->tm, p->semi, p->c[0], p->c[1], p->c[2], x0 / 16, y0 / 16, x1 / 16, y1 / 16); for (k = 0; k < p->n; k++) printf(" %d,%d", p->uv[k][0], p->uv[k][1]); if (p->tm == 1) { printf(" clut"); for (k = 0; k < 16; k++) printf(" %04x", p->clut[k]); } printf("\n"); }
#endif
static void drawList(void **ot) {
	int i, k; for (i = 0; i < 2048; i++) { Prim *p = ot[i]; for (; p; p = p->next) { Vtx v[4];
		for (k = 0; k < p->n; k++) { v[k].x = p->x[k]; v[k].y = p->y[k]; v[k].c = p->c[k]; v[k].u = p->uv[k][0]; v[k].v = p->uv[k][1]; }
		
#ifndef PHONE
		if (g_dbgX >= 0) dbg(i, p);
#endif
		X.tex = p->tex; X.clut = p->clut; rast_poly(v, p->n, p->tm, p->semi == 3 ? -1 : p->semi); } }
}
// save states (u_state.c)
const u16 *gfx_last(int *st) { *st = FBMAXW; return s_fb[s_cur ^ 1]; }
void gfx_restored(const u16 *p) { int i, y; for (i = 0; i < 8; i++) tex_page(i + 8, &tpagemem[i + 8]); s_picOk = s_usePic = 0; s_over = -1; s_np = 0; GLResetOT(context.ot, 2048); if (p) for (y = 0; y < g_optH; y++) memcpy(s_fb[s_cur ^ 1] + y * FBMAXW, p + y * g_optW, g_optW * 2); }
int GLInit() { rast_init(); return SUCCESS; }
int GLSetupPrims() { GLResetPrims(&context); if (cur_lid == LID_TITLE || cur_lid == LID_BONUSTAWNA1 || cur_lid == LID_BONUSBRIO || cur_lid == LID_LEVELEND || cur_lid == LID_BONUSTAWNA2 || cur_lid == LID_BONUSCORTEX) CardAlloc(); return SUCCESS; }
int GLKill() { CardFree(); GLResetPrims(&context); s_picOk = s_usePic = 0; return SUCCESS; }
void GLResetPrims(gl_context *gc) { if ((unsigned)s_np > g_primsMax) g_primsMax = s_np; g_prims = s_np; s_np = 0; GLResetOT(gc->ot, 2048); }
void GLResetOT(void *ot, int len) { memset(ot, 0, len * 4); }
void **GLGetPrimsTail() { return &context.prims_tail; }
void GLDrawOverlay(int b) { s_over = b; }
void GLClear() { s_usePic = 0; }                                      // drawing starts in GLUpdate
static ticks_t s_base; static unsigned long long s_us0;
ticks_t GetTicksMonotonic() { if (!s_us0) s_us0 = plat_us(); return (ticks_t)((plat_us() - s_us0) * 1000 / 963765); }
void SetTicksElapsed(ticks_t t) { s_base = GetTicksMonotonic() - t; }
ticks_t GetTicksElapsed() { return GetTicksMonotonic() - s_base; }
static int roundTicks(int t) { return t < 0 ? 34 : t < 19 ? 17 : t < 36 ? 34 : t; }          // the console's pictures last 34, 51, 68.. ticks; ours any time from 34 on
extern int done; int g_frames, g_usDraw, g_usGame, g_usWait;
void cheats(void);
void GLUpdate() {
	cheats();
	static const u8 adj[19] = { 12, 25, 38, 51, 64, 77, 91, 105, 120, 135, 151, 167, 185, 203, 225, 255, 255, 255, 255 };
	zone_header *h = cur_zone && !ISERRORCODE(cur_zone) ? (zone_header *)cur_zone->items[0] : 0; int t, clear = cur_display_flags; static unsigned long long u0; unsigned long long u1 = plat_us(), u2, u3;
	sky_color = next_sky_color; if (!paused && (cur_display_flags & 0x1000)) draw_count++;
	if (fade_counter) {
		if (fade_counter < -2) { fade_counter += fade_step; s_over = fade_counter + 256; if (fade_counter == 0 && !(cur_display_flags & 0x200000)) fade_counter = -2; }
		else if (fade_counter < 0) { s_over = 256; fade_counter = -1; } else { fade_counter -= fade_step; s_over = fade_counter; } }
	AudioUpdate();
	if (ns.draw_skip_counter > 0) ns.draw_skip_counter--;
	if (ns.draw_skip_counter == 0) {
		memset(&g_gs, 0, sizeof g_gs); target();
		if (g_art & 2) { int y; for (y = 0; y < FBMAXW * g_optH; y++) T.base[y] = 0x7c1f; } else if (s_usePic) { int y; for (y = 0; y < g_optH; y++) memcpy(T.base + y * FBMAXW, s_pic + y * FBMAXW, g_optW * 2); }
		else if (clear & 0x80000) memcpy(s_fb[s_cur], s_fb[s_cur ^ 1], FBMAXW * g_optH * 2);                  // the last picture stays
		else if ((clear & 0x2000) && h) { int fh = (int)(h->sky_color_fill_height > 216 ? 216 : h->sky_color_fill_height) * g_optH / 216; fill(0, fh, c15(sky_color)); fill(fh, g_optH, c15(h->ground_color)); } else fill(0, g_optH, 0);
		drawList(context.ot);
		if (s_over > 0) { int k = s_over >> 4; if (k > 18) k = 18; if (adj[k] >= 248) fill(0, g_optH, 0); else rast_dark(0, 0, g_optW, g_optH, adj[k]); }
	}
	s_over = -1; u2 = plat_us(); t = GetTicksElapsed(); context.sync_stamp = t; ticks_cur_frame = pbak_state == 0 ? t - context.draw_stamp : 17;
	while (!done && (unsigned)(t = GetTicksElapsed()) - context.draw_stamp < 34) { int r = 34 - (t - context.draw_stamp); plat_sleep_us(r > 34 ? 1000 : r > 1 ? (r - 1) * 960 : 500); }
	if (cur_display_flags & 0x100000) { CardUpdate(); SetTicksElapsed(context.draw_stamp + 34); }        // save card work: time stands still
	if (pbak_state == 2) SetTicksElapsed(cur_pbak_frame->ticks_elapsed);
	t = GetTicksElapsed(); context.ticks_per_frame = roundTicks(t - context.draw_stamp); context.draw_stamp = t; u3 = plat_us();
	if (ns.draw_skip_counter == 0) { plat_present(T.base, g_optW, g_optH, FBMAXW); s_cur ^= 1; }
	GLResetPrims(&context); cur_display_flags = next_display_flags; g_frames++; g_usGame = u0 ? (int)(u1 - u0) : 0; g_usDraw = (int)(u2 - u1); g_usWait = (int)(u3 - u2); u0 = plat_us();
	if (plat_quit()) done = 1;
}
