// Sound: the console's 24 voices (compressed samples, envelopes) and its music sequencer, mixed in blocks of 32 frames at 22050 Hz.
// Everything runs in the sound thread; the game's calls only change the state, under the lock. Voices 0 .. max_midi_voices-1 are the music's.
#include "common.h"
#include "ns.h"
#include <string.h>
#include "plat_api.h"
typedef unsigned char u8; typedef signed char s8; typedef unsigned short u16; typedef short s16; typedef unsigned u32; typedef long long s64;
#define BLK 32                                        // = 64 ticks of the console's sound clock
extern u8 *vabs[16]; extern int max_midi_voices;

// ---- voices ---------------------------------------------------------------------------------------------------------------
enum { OFF, ATTACK, DECAY, SUSTAIN, RELEASE };
typedef struct { const u8 *data, *cur, *loop, *end; s16 h[31]; int p1, p2; u32 pos, step; int phase, level, wait; u16 a1, a2; int vl, vr, key;       // h: 3 old samples + one line
	int seq, chan, prog, tone, note, vel; u32 age; } Voice;
static Voice s_v[24]; static int s_mvol = 127; static u32 s_age; static const short s_f0[5] = { 0, 60, 115, 98, 122 }, s_f1[5] = { 0, 0, -52, -55, -60 };
static int line(Voice *v) {                                          // next 28 samples; 0: the sample is over
	const u8 *s = v->cur; int sh, f, k0, k1, p1 = v->p1, p2 = v->p2, i; s16 *o = v->h + 3;
	v->h[0] = v->h[28]; v->h[1] = v->h[29]; v->h[2] = v->h[30];
	if (!s || s + 16 > v->end) return 0;
	sh = s[0] & 15; f = s[0] >> 4; if (f > 4) f = 4; if (sh > 12) sh = 9; k0 = s_f0[f]; k1 = s_f1[f];
	for (i = 0; i < 14; i++) { int b = s[2 + i], x = ((s16)(b << 12) >> sh) + ((p1 * k0 + p2 * k1 + 32) >> 6); if (x > 32767) x = 32767; else if (x < -32768) x = -32768; p2 = p1; p1 = x; *o++ = x;
		x = ((s16)((b & 0xf0) << 8) >> sh) + ((p1 * k0 + p2 * k1 + 32) >> 6); if (x > 32767) x = 32767; else if (x < -32768) x = -32768; p2 = p1; p1 = x; *o++ = x; }
	v->p1 = p1; v->p2 = p2; if (s[1] & 4) v->loop = s;
	if (s[1] & 1) v->cur = (s[1] & 2) && v->loop ? v->loop : v->end; else v->cur = s + 16;
	return 1; }
static void start(Voice *v) { v->cur = v->data; v->loop = 0; memset(v->h, 0, sizeof v->h); v->p1 = v->p2 = 0; v->pos = 28 << 12; v->phase = ATTACK; v->level = 0; v->wait = 1; v->key = 1; v->age = ++s_age; }
// one envelope step: how much and after how many ticks
static void envelope(Voice *v) { int n = BLK * 2, sh, st, ex, dec, cy; u32 a1 = v->a1, a2 = v->a2;
	while (n > 0 && v->phase != OFF) {
		switch (v->phase) {
		case ATTACK: sh = a1 >> 10 & 31; st = 7 - (a1 >> 8 & 3); ex = a1 >> 15; dec = 0; if ((a1 >> 8 & 127) == 127) return; break;
		case DECAY: sh = a1 >> 4 & 15; st = -8; ex = dec = 1; break;
		case SUSTAIN: sh = a2 >> 8 & 31; dec = a2 >> 14 & 1; st = dec ? -8 + (a2 >> 6 & 3) : 7 - (a2 >> 6 & 3); ex = a2 >> 15; if ((a2 >> 6 & 127) == 127 || (dec ? v->level <= 0 : v->level >= 0x7fff)) return; break;
		default: sh = a2 & 31; st = -8; ex = a2 >> 5 & 1; dec = 1; if (sh == 31) return; }
		if (v->wait > n) { v->wait -= n; return; }
		n -= v->wait; cy = sh > 11 ? 1 << (sh - 11) : 1; if (sh < 11) st <<= 11 - sh; if (ex && !dec && v->level > 0x6000) cy <<= 2; if (ex && dec) st = (st * v->level) >> 15; v->wait = cy;
		v->level += st; if (v->level > 0x7fff) v->level = 0x7fff; if (v->level < 0) v->level = 0;
		if (v->phase == ATTACK && v->level >= 0x7fff) v->phase = DECAY; else if (v->phase == DECAY && v->level <= (int)((a1 & 15) + 1) << 11) v->phase = SUSTAIN; else if (v->phase == RELEASE && v->level <= 0) v->phase = OFF; } }

static int s_mix[BLK][2]; static s16 s_gauss[256][4];
// the console's four point curve, close to a cubic spline that smooths
static void gaussInit(void) { int i, k; for (i = 0; i < 256; i++) { int t = i * 16, u = 4096 - t, t2 = t * t >> 12, t3 = t2 * t >> 12, u3 = (u * u >> 12) * u >> 12, w[4]; w[0] = u3 / 6; w[1] = (4096 * 4 - 6 * t2 + 3 * t3) / 6; w[3] = t3 / 6; w[2] = 4096 - w[0] - w[1] - w[3]; for (k = 0; k < 4; k++) s_gauss[i][k] = w[k] * 8 > 32767 ? 32767 : w[k] * 8; } }
#define LINE (28 << 12)
static void voice(Voice *v, int music) {
	int e0 = v->level, e1, i = 0, l, r, dl, dr; u32 c = v->pos, st = v->step * 2; envelope(v); e1 = v->level; if (!st) return;
	l = e0 * (v->vl >> 1) >> 6; r = e0 * (v->vr >> 1) >> 6; dl = ((e1 * (v->vl >> 1) >> 6) - l) / BLK; dr = ((e1 * (v->vr >> 1) >> 6) - r) / BLK;              // 1 << 22 = full
	for (;;) {
		while (c >= LINE) { c -= LINE; if (!line(v)) { v->phase = OFF; v->level = 0; return; } }
		{ int (*m)[2] = s_mix + i;
		if (!(l | r | dl | dr)) while (i < BLK && c < LINE) { c += st; i++; }
		else if (music) while (i < BLK && c < LINE) { const s16 *p = v->h + (c >> 12), *k = s_gauss[c >> 4 & 255]; int s = (p[0] * k[0] + p[1] * k[1] + p[2] * k[2] + p[3] * k[3]) >> 15; (*m)[0] += s * (l >> 8) >> 9; (*m)[1] += s * (r >> 8) >> 9; m++; l += dl; r += dr; c += st; i++; }
		else while (i < BLK && c < LINE) { const s16 *p = v->h + 1 + (c >> 12); int s = p[0] + ((p[1] - p[0]) * (int)(c & 4095) >> 12); (*m)[0] += s * (l >> 8) >> 9; (*m)[1] += s * (r >> 8) >> 9; m++; l += dl; r += dr; c += st; i++; } }
		if (i >= BLK) break; }
	v->pos = c; }

// ---- effects -----------------------------------------------------------------------------------------------------------------
void SwAudioInit() { static int once; snd_lock(); if (!once) { once = 1; gaussInit(); } memset(s_v, 0, sizeof s_v); snd_unlock(); }
void SwAudioKill() { snd_lock(); memset(s_v, 0, sizeof s_v); snd_unlock(); }
void SwSetMVol(uint32_t v) { s_mvol = v > 127 ? 127 : v; }
void SwLoadSample(int i, uint8_t *d, size_t n) { Voice *v = &s_v[i]; snd_lock(); v->phase = OFF; v->level = 0; v->key = 0; v->data = d; v->end = d + (n & ~15); snd_unlock(); }
void SwUnloadSample(int i) { snd_lock(); s_v[i].phase = OFF; s_v[i].data = 0; s_v[i].key = 0; snd_unlock(); }
void SwNoteOn(int i) { Voice *v = &s_v[i]; snd_lock(); if (v->data) { v->a1 = 0x000f; v->a2 = 0x1fc7; start(v); v->level = 0x7fff; v->phase = SUSTAIN; } snd_unlock(); }
void SwNoteOff(int i) { Voice *v = &s_v[i]; snd_lock(); v->key = 0; if (v->phase != OFF) { v->phase = RELEASE; v->wait = 1; } snd_unlock(); }
void SwVoiceSetVolume(int i, uint32_t l, uint32_t r) { int a = l, b = r; if (a > 0x3fff) a = 0x3fff; if (b > 0x3fff) b = 0x3fff; s_v[i].vl = a < 0 ? 0 : a; s_v[i].vr = b < 0 ? 0 : b; }
void SwVoiceSetPitch(int i, uint32_t p) { s_v[i].step = p > 0x3fff ? 0x3fff : p; }
void SwGetAllKeysStatus(uint8_t *s) { int i; for (i = 0; i < 24; i++) s[i] = !s_v[i].key ? 0 : s_v[i].phase == OFF ? 3 : 1; }
void SwVoiceSetCallback(int i, void *f) {} void SwVoiceSetGain(int i, float g) {} void SwMidiProcess(int c, float *a, float f, int l, int16_t *d) {}

// ---- music ---------------------------------------------------------------------------------------------------------------------
typedef struct { u8 prog, vol, pan, expr, sus; u8 nrpn; int bend; } Chan;
typedef struct { const u8 *data, *p, *loop; int on, paused, tpqn, tempo0, tempo, run, wait, endless, plays, vl, vr, loops, inloop; u32 acc; int fade, fstep, fleft; Chan c[16]; } Seq;           // fade: volume 16.16
static Seq s_q[4]; static int s_nseq, s_vab = -1; static u32 s_semi[12];                                          // 2^(i/12), 16.16
static u32 be(const u8 *p, int n) { u32 v = 0; while (n--) v = v << 8 | *p++; return v; }
static const u8 *vab(void) { return s_vab >= 0 ? vabs[s_vab] : 0; }
static const u8 *prog(const u8 *v, int p) { return v + 32 + p * 16; }
// tones are stored only for programs that have some
static const u8 *tone(const u8 *v, int p, int t) { int i, k = 0; for (i = 0; i < p; i++) if (v[32 + i * 16]) k++; return v + 32 + 2048 + (k * 16 + t) * 32; }
static const u8 *wave(const u8 *v, int n, int *size) { int ps = v[18] | v[19] << 8, i, o = 0; const u8 *t = v + 32 + 2048 + ps * 512, *b = t + 512; for (i = 1; i < n; i++) o += (t[i * 2] | t[i * 2 + 1] << 8) * 8; *size = (t[n * 2] | t[n * 2 + 1] << 8) * 8; return b + o; }
static void pan(int *l, int *r, int p) { if (p < 64) *r = *r * p / 63; else *l = *l * (127 - p) / 63; }
static void setVolume(Voice *v) { const u8 *b = vab(), *pr, *tn; Seq *q = &s_q[v->seq]; Chan *c = &q->c[v->chan]; int x, l, r; if (!b) return; pr = prog(b, v->prog); tn = tone(b, v->prog, v->tone);
	x = v->vel * c->vol / 127 * c->expr / 127; x = x * 0x3fff / 127; x = x * b[24] / 127; x = x * pr[1] / 127; x = x * tn[2] / 127;
	l = x * q->vl / 127; r = x * q->vr / 127; pan(&l, &r, tn[3]); pan(&l, &r, pr[4]); pan(&l, &r, c->pan); v->vl = l * l / 0x3fff; v->vr = r * r / 0x3fff; }
static void setPitch(Voice *v) { const u8 *tn = tone(vab(), v->prog, v->tone); int b = s_q[v->seq].c[v->chan].bend, n = (v->note - tn[4]) * 128 + tn[5], o; u32 p, f;
	if (b) n += b > 0 ? b * tn[13] / 64 : b * tn[12] / 64;                                                       // bend -8192 .. 8191; 1/128 half tones
	n += 128 * 12 * 10; if (n < 0) n = 0; o = n / 1536; n %= 1536; f = s_semi[n / 128]; { u32 g = n / 128 == 11 ? 131072 : s_semi[n / 128 + 1]; f += (g - f) * (n % 128) / 128; }
	p = f >> 4; p = o >= 10 ? p << (o - 10 > 3 ? 3 : o - 10) : p >> (10 - o); v->step = p > 0x3fff ? 0x3fff : p; }
static void each(int s, int ch, void (*f)(Voice *)) { int i; for (i = 0; i < max_midi_voices && i < 24; i++) { Voice *v = &s_v[i]; if (v->phase != OFF && v->seq == s && (ch < 0 || v->chan == ch)) f(v); } }
static void release(Voice *v) { v->key = 0; if (v->phase != RELEASE) { v->phase = RELEASE; v->wait = 1; } }
static void noteOff(int s, int ch, int n) { int i; for (i = 0; i < max_midi_voices && i < 24; i++) { Voice *v = &s_v[i]; if (v->phase != OFF && v->phase != RELEASE && v->seq == s && v->chan == ch && v->note == n) release(v); } }
static void noteOn(int s, int ch, int n, int vel) { const u8 *b = vab(), *pr; Chan *c = &s_q[s].c[ch]; int t, i; if (!b || c->prog > 127) return; pr = prog(b, c->prog);
	for (t = 0; t < pr[0] && t < 16; t++) { const u8 *tn = tone(b, c->prog, t), *w; Voice *v = 0; int vag = tn[22] | tn[23] << 8, size, best = 1 << 30; if (n < tn[6] || n > tn[7] || vag < 1 || vag > 254) continue; w = wave(b, vag, &size); if (size < 16) continue;
		for (i = 0; i < max_midi_voices && i < 24; i++) { Voice *o = &s_v[i]; int k; if (o->phase == OFF) { v = o; break; } k = (o->phase == RELEASE ? o->level >> 4 : 0x10000) - (int)((s_age - o->age) & 0xffff); if (k < best) { best = k; v = o; } }
		if (!v) return; memset(v, 0, sizeof *v); v->data = w; v->end = w + size; v->seq = s; v->chan = ch; v->prog = c->prog; v->tone = t; v->note = n; v->vel = vel; v->a1 = tn[16] | tn[17] << 8; v->a2 = tn[18] | tn[19] << 8; setPitch(v); setVolume(v); start(v); } }
static int varlen(Seq *q) { int v = 0, k; for (k = 0; k < 4; k++) { int b = *q->p++; v = v << 7 | (b & 127); if (!(b & 128)) break; } return v; }
static int delta(Seq *q) { if (!q->p[0] && !q->p[1] && q->p[2] == 0xff && q->p[3] == 0x2f) q->p++; return varlen(q); }
static void chanInit(Seq *q) { int i; for (i = 0; i < 16; i++) { Chan *c = &q->c[i]; memset(c, 0, sizeof *c); c->prog = i; c->vol = 127; c->pan = 64; c->expr = 127; } }
static void rewind_(Seq *q) { q->p = q->data; q->tempo = q->tempo0; q->run = 0; q->acc = 0; q->loop = 0; q->inloop = 0; q->wait = delta(q); }
static void event(int s) { Seq *q = &s_q[s]; int b = *q->p, ch, a, d; Chan *c;
	if (b == 0xff) { int m = q->p[1]; q->p += 2;
		if (m == 0x51) { a = be(q->p, 3); if (a > 0) q->tempo = a; q->p += 3; } else if (m == 0x54) q->p += 5; else if (m == 0x58) q->p += 4; else if (m == 0x59) q->p += 2;
		else { if (q->endless || --q->plays > 0) { rewind_(q); if (q->wait <= 0) q->wait = 1; } else { q->on = 0; each(s, -1, release); } return; }
		q->wait += delta(q); return; }
	if (b & 128) { q->run = b; q->p++; } b = q->run; if (!(b & 128)) { q->on = 0; return; } ch = b & 15; c = &q->c[ch]; a = *q->p++;
	switch (b >> 4) {
	case 8: q->p++; noteOff(s, ch, a); break;
	case 9: d = *q->p++; if (d) noteOn(s, ch, a, d); else noteOff(s, ch, a); break;
	case 10: q->p++; break;
	case 11: d = *q->p++; switch (a) {
		case 7: c->vol = d; each(s, ch, setVolume); break; case 10: c->pan = d; each(s, ch, setVolume); break; case 11: c->expr = d; each(s, ch, setVolume); break;
		case 6: if (c->nrpn == 20) q->loops = d; c->nrpn = 0; break;                                              // times to repeat, 0 and 127: for ever
		case 99: c->nrpn = d; if (d == 20) { q->loop = q->p; q->inloop = 0; } else if (d == 30 && q->loop) { const u8 *back = q->loop; if (q->loops == 0 || q->loops == 127 || ++q->inloop < q->loops) { q->p = back; } else { q->loop = 0; q->inloop = 0; } } break;
		case 120: case 123: each(s, ch, release); break; case 121: c->vol = 127; c->pan = 64; c->expr = 127; c->bend = 0; break; } break;
	case 12: c->prog = a; break;
	case 13: break;
	case 14: d = *q->p++; c->bend = (d << 7 | a) - 8192; each(s, ch, setPitch); break; }
	q->wait += delta(q); }
static void sequencer(void) { int s, k; for (s = 0; s < s_nseq; s++) { Seq *q = &s_q[s]; if (!q->on || q->paused) continue;
		if (q->fleft > 0) { int v; q->fade += q->fstep; if (--q->fleft == 0) q->fstep = 0; v = q->fade >> 16; v = v < 0 ? 0 : v > 127 ? 127 : v; if (v != q->vl || v != q->vr) { q->vl = q->vr = v; each(s, -1, setVolume); } }
		q->acc += 14512u * q->tpqn; k = q->tempo * 10; while (q->acc >= (u32)k) { q->acc -= k; if (--q->wait <= 0) { int g = 0; while (q->on && q->wait <= 0 && g++ < 400) event(s); } if (!q->on) break; k = q->tempo * 10; } } }
static const u8 *seqEnd(const u8 *p) { Seq t; int g, run = 0; memset(&t, 0, sizeof t); t.p = p; for (g = 0; g < 200000; g++) { int b; delta(&t); b = *t.p; if (b == 0xff) { int m = t.p[1]; t.p += 2; if (m == 0x51) t.p += 3; else if (m == 0x54) t.p += 5; else if (m == 0x58) t.p += 4; else if (m == 0x59) t.p += 2; else return t.p + 1; continue; }
		if (b & 128) { run = b; t.p++; } if (!(run & 128)) break; t.p += (run >> 4) == 12 || (run >> 4) == 13 ? 1 : 2; } return 0; }
static void quietMusic(void) { int i; for (i = 0; i < max_midi_voices && i < 24; i++) { s_v[i].phase = OFF; s_v[i].level = 0; s_v[i].data = 0; } }
void SwMidiInit() { static const u32 t[12] = { 65536, 69433, 73562, 77936, 82570, 87480, 92682, 98193, 104032, 110218, 116772, 123715 }; snd_lock(); memcpy(s_semi, t, sizeof t); memset(s_q, 0, sizeof s_q); s_nseq = 0; s_vab = -1; snd_unlock(); }
void SwMidiKill() { SwMidiInit(); }
int16_t SwSepOpen(unsigned long *sep, int vab_id, int count) { const u8 *p = (const u8 *)sep + 6; int i; snd_lock(); quietMusic(); memset(s_q, 0, sizeof s_q); s_vab = vab_id; s_nseq = 0; if (count > 4) count = 4;
	for (i = 0; i < count && p; i++) { Seq *q = &s_q[i]; q->tpqn = be(p + 2, 2); q->tempo0 = be(p + 4, 3); if (q->tempo0 <= 0) q->tempo0 = 500000; q->data = p + 13; q->vl = q->vr = 127; chanInit(q); s_nseq++; p = seqEnd(q->data); }
	snd_unlock(); return 0; }
void SwSepClose(int san) { snd_lock(); s_nseq = 0; memset(s_q, 0, sizeof s_q); quietMusic(); snd_unlock(); }
#define Q Seq *q = &s_q[n & 3]; if (n < 0 || n >= s_nseq) return; snd_lock();
void SwSepSetVol(int s, int n, uint32_t l, uint32_t r) { Q q->vl = l > 127 ? 127 : l; q->vr = r > 127 ? 127 : r; q->fleft = 0; each(n, -1, setVolume); snd_unlock(); }
void SwSepPlay(int s, int n, int mode, int loops) { Q chanInit(q); q->endless = loops == 0; q->plays = loops; q->paused = 0; rewind_(q); q->on = 1; snd_unlock(); }
void SwSepStop(int s, int n) { Q q->on = 0; each(n, -1, release); snd_unlock(); }
void SwSepPause(int s, int n) { Q q->paused = 1; each(n, -1, release); snd_unlock(); }
void SwSepReplay(int s, int n) { Q q->paused = 0; snd_unlock(); }
static void fade(Seq *q, int by, int ticks) { q->fade = q->vl << 16; q->fleft = ticks * 23; q->fstep = by * 65536 / (q->fleft ? q->fleft : 1); }
void SwSepSetCrescendo(int s, int n, uint32_t v, int t) { Q fade(q, v, t); snd_unlock(); }
void SwSepSetDecrescendo(int s, int n, uint32_t v, int t) { Q fade(q, -(int)v, t); snd_unlock(); }
// the level's memory goes: nothing may play from it
void level_gone(void) { SwAudioKill(); SwMidiInit(); }

void snd_render(short *out, int frames) { int i;
	for (; frames >= BLK; frames -= BLK, out += BLK * 2) { int mv; snd_lock(); if (g_popup) { snd_unlock(); memset(out, 0, BLK * 4); continue; } memset(s_mix, 0, sizeof s_mix); sequencer(); mv = s_mvol;
		for (i = 0; i < 24; i++) if (s_v[i].phase != OFF) voice(&s_v[i], i < max_midi_voices); snd_unlock();
		for (i = 0; i < BLK; i++) { int l = (s_mix[i][0] >> 4) * mv >> 7, r = (s_mix[i][1] >> 4) * mv >> 7;               /* >> 5 is the console level: twice as loud for the phone */ out[i * 2] = l > 32767 ? 32767 : l < -32768 ? -32768 : l; out[i * 2 + 1] = r > 32767 ? 32767 : r < -32768 ? -32768 : r; } } }
