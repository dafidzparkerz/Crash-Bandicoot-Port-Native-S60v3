// Start, pad, reading the levels
#include "common.h"
#include "ns.h"
#include "globals.h"
#include "level.h"
#include "math.h"
#include "pad.h"
#include "pc/gfx/gl.h"
#include "pc/time.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "plat_api.h"
#include "psx/card.h"
#include "state.h"
extern ns_struct ns; extern eid_t insts[8]; extern page_struct texture_pages[16]; extern int done;
char g_dataPath[256]; int g_pagesRead, g_levelBytes;
int game_main();

int init() { int i; PadSetup(2); SetTicksElapsed(0); GLInit(); sranda2(); CardInit(); for (i = 1; i < 4; i++) insts[i] = EID_NONE; for (i = 0; i < 16; i++) texture_pages[i].eid = EID_NONE; ns.draw_skip_counter = 0; return SUCCESS; }
int kill() { CardKill(); return SUCCESS; }
// the pad's two bytes the other way round
uint32_t SwPadRead(int i) { unsigned b = i ? 0 : plat_buttons(); return (b & 255) << 8 | (b >> 8 & 255); }
void PadKill_(void) {}

void level_missing(char *n) { char b[340]; snprintf(b, sizeof b, "level file missing: %s\n", n); plat_log(b); exit(3); }
page *load_pages(char *name, nsd *n) {                               // the level's pages, in one block; the packed copies of the first ones before them are not needed
	FILE *f = fopen(name, "rb"); int size, i; page *m; char b[200]; if (!f) level_missing(name);
	fseek(f, 0, SEEK_END); size = ftell(f); m = malloc(n->page_count * PAGE_SIZE); if (!m) { snprintf(b, sizeof b, "no memory for %d pages\n", n->page_count); plat_log(b); exit(4); }
	i = size - (int)n->pages_offset * SECTOR_SIZE; if (i > n->page_count * PAGE_SIZE) i = n->page_count * PAGE_SIZE; if (i < 0) i = 0;
	fseek(f, n->pages_offset * SECTOR_SIZE, SEEK_SET); i = fread(m, 1, i, f); fclose(f); g_levelBytes = i;
	snprintf(b, sizeof b, "level %s: %d pages, read %d bytes, first page at %d, %d packed, file %d\n", name, n->page_count, i, (int)n->pages_offset * SECTOR_SIZE, n->compressed_page_count, size); plat_log(b);
	if (i < n->page_count * PAGE_SIZE) memset((char *)m + i, 0, n->page_count * PAGE_SIZE - i);
	for (i = 0; i < n->page_count; i++) if (m[i].magic != MAGIC_PAGE) { snprintf(b, sizeof b, "page %d: mark %x\n", i, m[i].magic); plat_log(b); if (i > 20) break; }
	state_pages(m, n->page_count, n->pages_offset * SECTOR_SIZE); return m; }
// ---- cheats of the launcher; called once per picture
int g_optCheat; int game_level(void) { return ns.ldat ? (int)ns.ldat->lid : 0; }
void cheats(void) { if (!ns.inited || !ns.ldat) return; if (g_optCheat & 1) life_count = 99 << 8; if (g_optCheat & 2 && ns.ldat->lid == LID_TITLE) levels_unlocked = 32; if (g_optCheat & 4 && health < 0x200) health = 0x200; }
int crash_run(const char *dir) { snprintf(g_dataPath, sizeof g_dataPath, "%s/", dir); game_main(); plat_log("game ended\n"); return 0; }

#ifndef PHONE
char *getenv(const char *);
#endif
// what a script finds at an address that is nothing (tools/patch.py, NUL)
unsigned *nul_zero(void) { static unsigned z[1024];
#ifndef PHONE
	if (getenv("NUL")) { extern int g_pics; printf("nul: picture %d from %p\n", g_pics, __builtin_return_address(0)); }
#endif
	 memset(z, 0, sizeof z); return z; }

#ifndef PHONE
#include "gool.h"
extern gool_handle handles[8]; char *getenv(const char *); extern int g_pics;
static void dumpObj(gool_object *o, int d) { extern char *NSEIDToString(eid_t); for (; o; o = o->sibling) { int i; gool_anim *a = o->anim_seq; gool_header *h = (gool_header *)o->global->items[0];
	printf("%*s%p type %d sub %d state %d st %x/%x/%x at %d %d %d scale %d frame %x anim %d pc %d links", d * 2, "", (void *)o, (int)h->type, (int)o->subtype, (int)o->state, o->status_a, o->status_b, o->status_c, o->trans.x >> 8, o->trans.y >> 8, o->trans.z >> 8, o->scale.x, o->anim_frame, a ? *(unsigned char *)a : -1, (int)(o->pc - (uint32_t *)o->global->items[1]));
	for (i = 0; i < 8; i++) printf(" %p", (void *)o->links[i]); printf("\n"); dumpObj(o->children, d + 1); } }
void dump_objects(void) { int i; for (i = 0; i < 8; i++) { printf("handle %d\n", i); dumpObj(handles[i].children, 1); } fflush(stdout); }
#endif
