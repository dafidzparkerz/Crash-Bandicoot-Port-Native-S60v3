// Checks without the game's files: our transforms against the reference (c1's soft.c), a made-up level picture, music from a made-up bank, the save card
#include "common.h"
#include "globals.h"
#include "gfx.h"
#include "level.h"
#include "slst.h"
#include "ns.h"
extern ns_struct ns;
#include "pc/gfx/gl.h"
#include "pc/gfx/soft.h"
#include "rast.h"
#include "plat_api.h"
#include "psx/card.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
extern gl_context context; extern sw_transform_struct params; extern const quad28_t uv_map[600]; extern page_struct texture_pages[16]; extern page tpagemem[16]; extern entry *cur_zone; extern rgb far_color1, far_color2; extern int32_t far_t1, far_t2; extern int g_back[3];
void tex_page(int, void *);
// ---- the reference: its polygons, uv replaced by the region number
#define SwTransformSvtx R_Svtx
#define SwTransformCvtx R_Cvtx
#define SwTransformSprite R_Sprite
#define SwTransformWorlds R_Worlds
#define SwTransformWorldsFog R_Fog
#define SwTransformWorldsRipple R_Ripple
#define SwTransformWorldsLightning R_Light
#define SwTransformWorldsDark R_Dark
#define SwTransformWorldsDark2 R_Dark2
#define SwProjectBound R_x0
#define SwSqrMagnitude2 R_x1
#define SwSqrMagnitude3 R_x2
#define SwRot R_x3
#define SwRotTrans R_x4
#define SwRotTransPers R_x5
#define SwTransposeMatrix R_x6
#define SwMulMatrix R_x7
#define SwRotMatrixYXY R_x8
#define SwRotMatrixZXY R_x9
#define SwScaleMatrix R_xa
#define SwCalcObjectMatrices R_xb
#define SwCalcObjectRotMatrix R_xc
#define SwCalcSpriteRotMatrix R_xd
#define TextureLoad R_tex
void R_xc(mat16 *, tgeo_header *, gool_vectors *, sw_transform_struct *); void R_x8(mat16 *, ang *); int R_x5(vec *, vec *, vec *, mat16 *, vec2 *, uint32_t);
static int R_tex(texinfo *t, fvec (*uv)[4]) { return *(int *)&t->rgninfo; }
#define params R_params
#include "../../c1/src/pc/gfx/soft.c"
#undef params
static unsigned long long s_now; unsigned long long plat_us(void) { return s_now; } void plat_sleep_us(unsigned u) { s_now += u; } unsigned plat_buttons(void) { return 0; } void plat_log(const char *s) { fputs(s, stdout); } int plat_quit(void) { return 0; } void snd_lock(void) {} void snd_unlock(void) {} void plat_snd_wait(void) {}
static char s_shot[100]; static unsigned char *s_last; void plat_present(const unsigned short *p, int w, int h, int st) { int x, y; FILE *f; if (!s_shot[0]) return; f = fopen(s_shot, "wb"); fprintf(f, "P6\n%d %d\n255\n", w, h); for (y = 0; y < h; y++) for (x = 0; x < w; x++) { unsigned c = p[y * st + x]; fputc((c & 31) << 3, f); fputc(((c >> 5) & 31) << 3, f); fputc(((c >> 10) & 31) << 3, f); } fclose(f); s_shot[0] = 0; }
typedef struct Prim { struct Prim *next; short x[4], y[4]; u32 c[4]; u8 uv[4][2]; const u8 *tex; const u16 *clut; u8 n, tm, semi, pad; } Prim;
static unsigned rs = 12345; static int R(int a, int b) { rs = rs * 1103515245 + 12345; return a + (int)((rs >> 8) % (unsigned)(b - a + 1)); }
#define PN(r) ((poly3i *)((u32)(r)->next & ~3u))
#define NPOLY 900
#define NVERT 600
static struct { entry e; uint8_t *more[8]; } s_ze, s_we; static char s_zh[0x400] __attribute__((aligned(8))); static char s_wh[4096] __attribute__((aligned(8))); static wgeo_polygon s_poly[NPOLY]; static wgeo_vertex s_vert[NVERT]; static struct { poly_id_list l; poly_id ids[NPOLY]; } s_ids;
static void *s_ot[2048]; static char s_mem[4 << 20]; static page s_pg;
static void rot(mat16 *m, int a, int b) { ang r; memset(&r, 0, sizeof r); r.y = a; r.x = b; R_x8(m, &r); }
static void scene(int seed, int uniform) { int i; zone_header *h = (zone_header *)s_zh; wgeo_header *w = (wgeo_header *)s_wh; u32 *ti = (u32 *)w->texinfos; mat16 m; rs = seed; s_ze.e.items[0] = (uint8_t *)h; cur_zone = &s_ze.e; h->world_count = 2; memset(&params.worlds, 0, sizeof params.worlds);
	for (i = 0; i < NVERT; i++) { s_vert[i].r = R(0, 255); s_vert[i].g = R(0, 255); s_vert[i].b = R(0, 255); { int z = R(-4000, 4000); s_vert[i].z8 = z; s_vert[i].z2 = z >> 8; s_vert[i].z3 = z >> 10; } s_vert[i].x = R(-2000, 2000); s_vert[i].y = R(-2000, 2000); s_vert[i].fx = R(0, 1); }
	for (i = 0; i < 64; i++) { rgninfo r; colinfo c; memset(&c, 0, 4); memset(&r, 0, 4); c.r = R(0, 255); c.type = R(0, 3) > 0; c.semi_trans = R(0, 3); c.clut_x = R(0, 15); c.no_cull = R(0, 1); ti[i * 2] = *(u32 *)&c; r.uv_idx = R(0, 599); r.color_mode = R(0, 1); r.segment = R(0, 3); r.offs_x = R(0, 15); r.offs_y = R(0, 15); r.clut_y = R(0, 127); ti[i * 2 + 1] = *(u32 *)&r; }
	for (i = 0; i < NPOLY; i++) { wgeo_polygon *p = &s_poly[i]; int b = R(0, NVERT - 4); p->a_idx = b; p->b_idx = uniform ? b + 1 : R(0, NVERT - 1); p->c_idx = uniform ? b + 2 : R(0, NVERT - 1); p->tinf_idx = R(0, 30) * 2; p->tpag_idx = R(0, 1); p->anim_mask = R(0, 2) ? 0 : 1; p->anim_period = R(0, 7); p->anim_phase = R(0, 31); s_ids.ids[i].poly_idx = i; s_ids.ids[i].world_idx = R(0, 1); s_ids.ids[i].flag = 0; }
	s_ids.l.len = NPOLY; w->tpag_count = 2; w->tpags[0] = 0x1001; w->tpags[1] = 0x1003; w->trans_x = 100; w->trans_y = -50; w->trans_z = 77; texture_pages[8].eid = 0x1001; texture_pages[9].eid = 0x1003; params.screen_proj = 500; params.screen.x = 3; params.screen.y = -5;
	rot(&m, R(0, 4095), R(0, 4095)); params.m_rot = m; for (i = 0; i < 2; i++) { params.worlds[i].header = w; params.worlds[i].polygons = s_poly; params.worlds[i].vertices = s_vert; params.worlds[i].texinfos = w->texinfos; params.worlds[i].trans.x = R(-3000, 3000); params.worlds[i].trans.y = R(-2000, 2000); params.worlds[i].trans.z = R(12000, 24000); params.worlds[i].tag = 3 << 16 | 12000; h->worlds[i] = params.worlds[i]; }
	params.far_color.r = 200; params.far_color.g = 90; params.far_color.b = 20; params.far_color1 = params.far_color; }
static int inRange(poly3i *r, int n) { int k; if (r->texid != -1 && ((u32)r->texid >> 22) >= 600) return 0; int a = 1, b = 1, c = 1, d = 1; for (k = 0; k < n; k++) { a &= r->verts[k].x < -257; b &= r->verts[k].x > 256; c &= r->verts[k].y < -109; d &= r->verts[k].y > 108; } return !(a | b | c | d); }
static void compare(const char *name, int near_) {                     // the same polygons at the same places of the list?
	int i, k, n = 0, ref = 0, miss = 0, extra = 0, col = 0, uv = 0, maxc = 0; double maxp = 0, sum = 0; int depth = 0;
	for (i = 0; i < 2048; i++) { poly3i *r = s_ot[i]; Prim *p = context.ot[i];
		for (;;) { while (r && (!inRange(r, r->type == 2 ? 4 : 3) || (r->verts[0].z <= near_ || r->verts[1].z <= near_ || r->verts[2].z <= near_))) r = *(poly3i **)r ? (poly3i *)(*(u32 *)r & ~3u) : 0; if (!r && !p) break; if (!r) { extra++; p = p->next; continue; } ref++; if (!p) { if (miss++ < 3 && getenv("DBG")) { printf(" miss at %d:", i); for (k = 0; k < 3; k++) printf(" %d,%d,%d", r->verts[k].x, r->verts[k].y, r->verts[k].z); printf(" flags %d tex %x\n", r->flags, r->texid); } r = *(poly3i **)r ? (poly3i *)(*(u32 *)r & ~3u) : 0; continue; }
			n++; for (k = 0; k < 3; k++) { double x = p->x[k] / 16.0 * 512 / g_optW - 256, y = p->y[k] / 16.0 * 216 / g_optH - 108, e; e = x - r->verts[k].x - .5; if (e < 0) e = -e; if (e > maxp) maxp = e; sum += e; e = y - r->verts[k].y - .5; if (e < 0) e = -e; if (e > maxp) maxp = e; sum += e;
				{ int s, q[3] = { r->colors[k].r >> 24, r->colors[k].g >> 24, r->colors[k].b >> 24 }; for (s = 0; s < 3; s++) { int d = (int)(p->c[k] >> s * 8 & 255) - q[s]; if (d < 0) d = -d; if (d > maxc) maxc = d; if (d > 2) col++; } }
				if (p->tm) { rgninfo g = *(rgninfo *)&r->texid; const vec28 *u = (const vec28 *)&uv_map[g.uv_idx]; int cm = g.color_mode; if (p->uv[k][0] != (u8)((g.offs_x << (3 - cm)) + u[k].x) || p->uv[k][1] != (u8)(g.offs_y * 4 + u[k].y) || p->tm != cm + 1) uv++; } else if (r->texid != -1) uv++; }
			r = *(poly3i **)r ? (poly3i *)(*(u32 *)r & ~3u) : 0; p = p->next; } }
	printf("%-10s reference %d, matched %d, missing %d, extra %d; place error max %.2f mean %.2f px; colours off %d (max %d); uv wrong %d\n", name, ref, n, miss, extra, maxp, sum / (n * 6 + 1), col, maxc, uv); }
static void **tail(void) { static void *t; t = s_mem; memset(s_ot, 0, sizeof s_ot); GLResetPrims(&context); return &t; }
extern void snd_render(short *, int); extern u8 *vabs[16]; extern int max_midi_voices;
static void p16(u8 *p, int v) { p[0] = v; p[1] = v >> 8; }
static void music(const char *file) {                                 // one instrument: a looped triangle wave; scale + chord with tempo change, bend, loop
	static u8 v[32 + 2048 + 512 + 512 + 64], *b = v + 32 + 2048 + 512 + 512, s[400], *p = s; int i, k; memset(v, 0, sizeof v); v[18] = 1; v[24] = 127; for (i = 0; i < 128; i++) v[32 + i * 16] = i == 5; v[32 + 5 * 16 + 1] = 127; v[32 + 5 * 16 + 4] = 64; { u8 *t = v + 32 + 2048; t[2] = 127; t[3] = 64; t[4] = 60; t[6] = 0; t[7] = 127; t[12] = 2; t[13] = 2; p16(t + 16, 0x80ff); p16(t + 18, 0x5fc8); p16(t + 22, 1); }
	p16(v + 32 + 2048 + 512 + 2, 64 / 8); b[1] = 4; b[16 + 1] = 0; b[32 + 1] = 0; b[48 + 1] = 3; for (i = 0; i < 112; i++) { int t = i % 56, a = t < 28 ? t / 2 - 7 : 21 - t / 2, l = 16 * (i / 28) + 2 + (i % 28) / 2; b[l] |= (a & 15) << (i & 1) * 4; } for (i = 0; i < 4; i++) b[i * 16] = 1;
#define E(d, a, b_, c) (*p++ = d, *p++ = a, *p++ = b_, *p++ = c)
	memcpy(p, "pQES\0\1", 6); p += 6; memcpy(p, "\0\0\1\340\7\241\40\4\2\0\0\0\0", 13); p += 13; *p++ = 0; *p++ = 0xc0; *p++ = 5; E(0, 0xb0, 7, 110); E(0, 0xb0, 99, 20); E(0, 0xb0, 6, 2);
	for (i = 0; i < 8; i++) { static const u8 sc[8] = { 60, 62, 64, 65, 67, 69, 71, 72 }; E(0, 0x90, sc[i], 100); *p++ = 0x81; *p++ = 0x70; *p++ = 0x90; *p++ = sc[i]; *p++ = 0; } E(0, 0xb0, 99, 30);
	E(0, 0x90, 60, 90); *p++ = 0; *p++ = 64; *p++ = 90; *p++ = 0; *p++ = 67; *p++ = 90; for (i = 0; i < 16; i++) E(30, 0xe0, 0, 64 + i * 3); *p++ = 0x83; *p++ = 0x60; *p++ = 0xb0; *p++ = 123; *p++ = 0; E(60, 0xff, 0x2f, 0);
	vabs[0] = v; max_midi_voices = 16; { extern void SwAudioInit(), SwMidiInit(); SwAudioInit(); SwMidiInit(); extern int16_t SwSepOpen(unsigned long *, int, int); extern void SwSepPlay(int, int, int, int); SwSepOpen((unsigned long *)s, 0, 1); SwSepPlay(0, 0, 1, 1); }
	{ FILE *f = fopen(file, "wb"); short o[512]; for (k = 0; k < 22050 * 9 / 256; k++) { snd_render(o, 256); fwrite(o, 4, 256, f); } fclose(f); } vabs[0] = 0; }
static void cardTest(const char *dir) { extern char g_dataPath[]; extern card_struct *card; int k; static uint8_t strs[2048], icon[1024]; extern int CardControl(int, int); sprintf(g_dataPath, "%s/", dir); CardInit(); CardAlloc(); (void)icon; 
	extern char *t_cardstr(void); for (k = 0; k < 15 * 41 + 12; k++) strs[k] = 0; card_str = (void *)strs; card_icon = 0;
	for (k = 0; k < 40; k++) CardUpdate(); printf("card: %d parts, flags %x\n", card->part_count, card->flags); level_count = 7; init_life_count = 5; sfx_vol = 200; mus_vol = 100; printf("write %d\n", CardControl(3, 0)); for (k = 0; k < 60; k++) CardUpdate(); printf("card: %d parts, flags %x, info %x, name '%.20s'\n", card->part_count, card->flags, card_partinfos[0], card->part_count ? card->parts[0].name : "");
	level_count = 1; printf("read %d\n", CardControl(4, 0)); for (k = 0; k < 5; k++) CardUpdate(); printf("levels %d lives %d sfx %d music %d flags %x\n", level_count, init_life_count, sfx_vol, mus_vol, card->flags); CardFree(); }
int main(int c, char **v) { int i, seed, sh; const char *out = c > 1 ? v[1] : "build/out"; char n[200]; (void)s_last; GLInit(); if (getenv("W")) g_optW = atoi(getenv("W")); if (getenv("H")) g_optH = atoi(getenv("H")); far_color1.r = 0; far_t1 = 1000; far_color2.r = 255; far_color2.g = 100; far_color2.b = 40; far_t2 = 700;
	for (i = 0; i < 65536; i++) s_pg.data[i] = (i & 511) * 3 ^ (i >> 9) * 5; for (i = 0; i < 128 * 256; i++) if ((i & 255) < 256) ((u16 *)s_pg.data)[i] = (i * 2654435761u >> 9) & 0x7fff; for (i = 8; i < 16; i++) { tpagemem[i] = s_pg; tex_page(i, &s_pg); }
	for (i = 0; i < 16; i++) params.tri_wave[i] = i * 9; params.illum.x = 200; params.illum.y = 300; params.illum.z = -100; params.shamt_add = 1; params.shamt_sub = 4; params.amb_fx0 = 0; params.amb_fx1 = 500;
	static const char *nm[6] = { "plain", "fog", "ripple", "lightning", "dark", "dark2" }; void (*mine[6])(poly_id_list *, void *, int32_t, int, void **, sw_transform_struct *); void (*ref[6])(poly_id_list *, void *, int32_t, int, void **, sw_transform_struct *) = { R_Worlds, R_Fog, R_Ripple, R_Light, R_Dark, R_Dark2 };
#undef SwTransformWorlds
#undef SwTransformWorldsFog
#undef SwTransformWorldsRipple
#undef SwTransformWorldsLightning
#undef SwTransformWorldsDark
#undef SwTransformWorldsDark2
#undef SwTransformSvtx
#undef SwTransformCvtx
#undef SwTransformSprite
	mine[0] = SwTransformWorlds; mine[1] = SwTransformWorldsFog; mine[2] = SwTransformWorldsRipple; mine[3] = SwTransformWorldsLightning; mine[4] = SwTransformWorldsDark; mine[5] = SwTransformWorldsDark2;
	for (sh = 0; sh < 6; sh++) for (seed = 1; seed < 3; seed++) { void **t; scene(seed * 77, seed == 2); if (sh == 3) { params.far_color1.r = 0; } t = tail(); ref[sh](&s_ids.l, s_ot, 0x7ff, 37, t, &params); mine[sh](&s_ids.l, context.ot, 0x7ff, 37, 0, &params); compare(nm[sh], 250); }
	{ static struct { svtx_frame f; svtx_vertex v[300]; } fr; static struct { tgeo_header h; u32 t[3 * 64]; } hd; static tgeo_polygon pl[400];
	for (seed = 1; seed < 5; seed++) { void **t; scene(seed * 991, 0); for (i = 0; i < 300 * 6; i++) ((u8 *)fr.v)[i] = R(0, 255); hd.h.poly_count = 400; for (i = 0; i < 64; i++) { memcpy(&hd.t[i * 3], (u32 *)((wgeo_header *)s_wh)->texinfos + i * 2, 4); hd.t[i * 3 + 1] = 0x1001; hd.t[i * 3 + 2] = ((u32 *)((wgeo_header *)s_wh)->texinfos)[i * 2 + 1]; if (!(hd.t[i * 3] >> 31)) ; }
		for (i = 0; i < 400; i++) { pl[i].a_idx = R(0, 299) * 6; pl[i].b_idx = R(0, 299) * 6; pl[i].c_idx = R(0, 299) * 6; pl[i].is_flat_shaded = R(0, 4) == 0; pl[i].texinfo_idx = R(0, 63) * 3; }
		for (i = 0; i < 9; i++) { params.m_light.m[i / 3][i % 3] = R(-4000, 4000); params.m_color.m[i / 3][i % 3] = R(0, 3000); } g_back[0] = params.back_color.r = 90; g_back[1] = params.back_color.g = 200; g_back[2] = params.back_color.b = 30; params.trans.x = 100; params.trans.y = 50; params.trans.z = 5000; for (i = 0; i < 9; i++) params.m_rot.m[i / 3][i % 3] *= 2;
		t = tail(); R_Svtx(&fr.f, s_ot, pl, &hd.h, seed & 1 ? 4096 : -4096, 0x7ff, t, 0, 1, &params); SwTransformSvtx(&fr.f, context.ot, pl, &hd.h, seed & 1 ? 4096 : -4096, 0x7ff, 0, 0, 1, &params); compare("lit", 250);
		t = tail(); R_Cvtx((cvtx_frame *)&fr.f, s_ot, pl, &hd.h, seed & 1 ? 4096 : -4096, 0x7ff, t, 0, seed, &params); SwTransformCvtx((cvtx_frame *)&fr.f, context.ot, pl, &hd.h, seed & 1 ? 4096 : -4096, 0x7ff, 0, 0, seed, &params); compare("coloured", 250); } }
	scene(5, 1); tail(); SwTransformWorlds(&s_ids.l, context.ot, 0x7ff, 37, 0, &params); { extern int cur_dummy; sprintf(s_shot, "%s/world.ppm", out); cur_display_flags = 0; next_display_flags = 0; cur_zone = 0; { static nsd_ldat ld; ld.lid = 9; ns.ldat = &ld; } GLUpdate(); }
	sprintf(n, "%s/music.raw", out); music(n); cardTest(out); return 0; }
