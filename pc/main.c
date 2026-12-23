// Test program: runs without a window. crashpc <data dir> <script> <out dir>
// script lines:  <vblank> <buttons hex> hold   |   <vblank> shot <name>   |   <vblank> end
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "../src/plat_api.h"
static struct { int t; unsigned b; char shot[32]; int end; } ev[512]; static int nev, cur; static unsigned btn; static unsigned long long now, real0; static const char *out; static char want[32];
static unsigned long long rt(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec * 1000000ull + t.tv_nsec / 1000; }
#define frames g_pics
int frames;
unsigned long long plat_us(void) { return now; }
void plat_log(const char *s) { fputs(s, stdout); fflush(stdout); }
int plat_quit(void) { return 0; }
static FILE *wav; static long wn; void snd_lock(void) {} void snd_unlock(void) {} void plat_snd_wait(void) {} static int ft;
static void sound(void) { static short b[64 * 16]; while ((unsigned long long)wn * 1000000 / 22050 < now) { snd_render(b, 512); if (wav) fwrite(b, 4, 512, wav); wn += 512; } }
static void step(void) { sound(); int vb = (int)(now / 16718);
	while (cur < nev && ev[cur].t <= vb) { if (ev[cur].end) { printf("end: %d pictures, %.1f s real\n", frames, (rt() - real0) / 1e6); fflush(stdout); if (wav) fclose(wav); exit(0); } if (ev[cur].shot[0]) { strcpy(want, ev[cur].shot); } else btn = ev[cur].b; cur++; } }
void plat_sleep_us(unsigned us) { now += us; step(); }
unsigned plat_buttons(void) { return btn; }
void plat_present(const unsigned short *p, int w, int h, int st) { extern int g_dbgX; extern int g_dbgY; int had = g_dbgX >= 0 || !getenv("PT"); g_dbgX = -1; frames++; { static unsigned long long l; unsigned long long n = rt(); if (getenv("SLOW") && l && n - l > atoi(getenv("SLOW"))) printf("slow: picture %d, %d us\n", frames, (int)(n - l)); l = n; } { static unsigned long long l; if (getenv("SLOW") && l && now - l > 60000) printf("gap: picture %d, %d ms, vb %d\n", frames, (int)(now - l) / 1000, (int)(now / 16718)); l = now; } now += 1000 + ft; step(); { extern void dump_objects(void); if (getenv("OBJ") && frames >= atoi(getenv("OBJ")) && frames < atoi(getenv("OBJ")) + 30 && printf("--- %d\n", frames)) dump_objects(); } if (want[0] && !had) sscanf(getenv("PT"), "%d,%d", &g_dbgX, &g_dbgY); 
	if (want[0] && had) { char n[256]; FILE *f; int x, y; snprintf(n, sizeof n, "%s/%s.ppm", out, want); f = fopen(n, "wb"); fprintf(f, "P6\n%d %d\n255\n", w, h);
		for (y = 0; y < h; y++) for (x = 0; x < w; x++) { unsigned c = p[y * st + x]; fputc((c & 31) << 3, f); fputc(((c >> 5) & 31) << 3, f); fputc(((c >> 10) & 31) << 3, f); }
		fclose(f); printf("shot %s at vb %d\n", want, (int)(now / 16718)); want[0] = 0; } }
int main(int c, char **v) { char l[128]; FILE *f; if (c < 4) return 1; out = v[3]; f = fopen(v[2], "r"); if (!f) return 2;
	if (getenv("W")) g_optW = atoi(getenv("W")); if (getenv("H")) g_optH = atoi(getenv("H"));
	while (fgets(l, sizeof l, f)) { char a[32] = "", b[32] = ""; int t; if (sscanf(l, "%d %31s %31s", &t, a, b) < 2) continue; ev[nev].t = t; if (!strcmp(a, "shot")) strcpy(ev[nev].shot, b); else if (!strcmp(a, "end")) ev[nev].end = 1; else ev[nev].b = strtoul(a, 0, 16); nev++; }
	if (getenv("FT")) ft = atoi(getenv("FT")); if (getenv("WAV")) wav = fopen(getenv("WAV"), "wb"); real0 = rt(); { extern int g_art; if (getenv("ART")) g_art = atoi(getenv("ART")); } if (getenv("CHEAT")) g_optCheat = atoi(getenv("CHEAT")); { extern int g_firstLevel; if (getenv("LEV")) g_firstLevel = strtol(getenv("LEV"), 0, 16); } return crash_run(v[1]); }
