// Saves: the console's own save card code (psx/card.c) with a card made of one 8 KB file per save in <data>/saves
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "sys_api.h"
#include "plat_api.h"
#include "psx/card.h"
typedef unsigned char u8;
extern char g_dataPath[];
#define SZ 8192
static struct { char name[24]; u8 *buf; int pos, dirty; } s_f[4];
static char s_ev[2][4]; static char s_list[2048]; static int s_pos, s_len;
static void path(char *o, const char *n, const char *x) { sprintf(o, "%ssaves/%s%s", g_dataPath, n, x); }
static const char *base(const char *n) { return strncmp(n, "bu00:", 5) ? n : n + 5; }
long OpenEvent(int c, int s, int m, void *f) { return (c - 1) * 4 + s; }
int TestEvent(long e) { int v = s_ev[e >> 2][e & 3]; s_ev[e >> 2][e & 3] = 0; return v; }
int _card_info(int c) { s_ev[0][0] = 1; return 1; } int _card_load(int c) { s_ev[0][0] = 1; return 1; } int _card_clear(int c) { s_ev[1][0] = 1; return 1; }
int _card_read(int c, int b, u8 *p) { memset(p, 0, 128); p[0] = 'M'; p[1] = 'C'; p[127] = 'M' ^ 'C'; s_ev[1][0] = 1; return 1; }
static int put(const char *name, const u8 *b) {                       // written whole beside the old one, then exchanged
	char t[320], n[320]; int h, ok; path(t, name, ".tmp"); path(n, name, ""); { char d[320]; path(d, "", ""); d[strlen(d) - 1] = 0; p_mkdir(d); }
	h = p_open(t, 1); if (h < 0) return 0; ok = p_write(h, 0, b, SZ) == SZ; p_close(h); if (!ok) { p_remove(t); return 0; } p_remove(n); return p_rename(t, n) == 0; }
int cd_open(const char *n, int fl) {
	char p[320]; int i, h, z; n = base(n); for (i = 0; i < 4 && s_f[i].buf; i++) ; if (i == 4 || !*n || strlen(n) > 20) return -1; path(p, n, "");
	if (fl & 0x200) { u8 *b; int r; if (p_stat(p, &z) == 1) return -1; b = calloc(1, SZ); if (!b) return -1; r = put(n, b); if (!r) { free(b); return -1; } s_f[i].buf = b; }
	else { h = p_open(p, 0); if (h < 0) return -1; s_f[i].buf = calloc(1, SZ); if (!s_f[i].buf) { p_close(h); return -1; } z = p_read(h, 0, s_f[i].buf, SZ); p_close(h); if (z <= 0) { free(s_f[i].buf); s_f[i].buf = 0; return -1; } }
	strcpy(s_f[i].name, n); s_f[i].pos = s_f[i].dirty = 0; return i; }
int cd_read(int f, void *b, int n) { if (s_f[f].pos + n > SZ) return -1; memcpy(b, s_f[f].buf + s_f[f].pos, n); s_f[f].pos += n; return n; }
int cd_write(int f, const void *b, int n) { if (s_f[f].pos + n > SZ) return -1; memcpy(s_f[f].buf + s_f[f].pos, b, n); s_f[f].pos += n; s_f[f].dirty = 1; return n; }
int cd_close(int f) { if (f < 0 || f > 3 || !s_f[f].buf) return -1; if (s_f[f].dirty && !put(s_f[f].name, s_f[f].buf)) plat_log("save not written\n"); free(s_f[f].buf); s_f[f].buf = 0; return f; }
int cd_erase(const char *n) { char p[320]; path(p, base(n), ""); return p_remove(p) == 0; }
int cd_format(const char *n) { return 1; }
struct DIRENTRY *cd_next(struct DIRENTRY *e) {
	while (s_pos < s_len) { char *n = s_list + s_pos, p[320]; int l = strlen(n), z = 0; s_pos += l + 1; if (!l || l > 20 || strchr(n, '.')) continue; path(p, n, ""); if (p_stat(p, &z) != 1 || z < 1024) continue;
		memset(e, 0, sizeof *e); memcpy(e->name, n, l); e->size = SZ; return e; }
	return 0; }
struct DIRENTRY *firstfile2(const char *n, struct DIRENTRY *e) {
	char d[320], a[320], b[320]; int k, z; path(d, "", ""); d[strlen(d) - 1] = 0; s_pos = 0; s_len = p_stat(d, &z) == 2 ? p_list(d, s_list, sizeof s_list) : 0; if (s_len < 0) s_len = 0;
	for (k = 0; k < s_len; k += strlen(s_list + k) + 1) { char *t = strchr(s_list + k, '.'); if (t && !strcmp(t, ".tmp")) { char nm[32]; int l = t - (s_list + k); if (l > 20) continue; memcpy(nm, s_list + k, l); nm[l] = 0; path(a, nm, ".tmp"); path(b, nm, "");      // power went off between the two steps
		if (p_stat(b, &z) != 1 && p_stat(a, &z) == 1 && z == SZ && p_rename(a, b) == 0) *t = 0; } }
	return cd_next(e); }
#include "psx/card.c"
