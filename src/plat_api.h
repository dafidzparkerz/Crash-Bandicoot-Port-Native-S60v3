// What the engine needs from the phone (symbian/) or the test program (pc/)
#ifndef PLAT_API_H
#define PLAT_API_H
#ifdef __cplusplus
extern "C" {
#endif
unsigned long long plat_us(void);                 // running clock
void plat_sleep_us(unsigned us);
void plat_present(const unsigned short *px, int w, int h, int stride); // picture ready, PS1 colours (xBGR 1555)
unsigned plat_buttons(void);                      // PS1 pad bits, 1 = pressed (PAD_*)
void plat_log(const char *s);
void plat_date(char *o, int cap);                 // "23.12.2026 09:15"
int plat_quit(void);                              // 1: leave the game
extern int g_optW, g_optH;                        // picture size (at most 512 x 240)
void ct_show(void *dst, int pitch, int bits, int W, int H, const unsigned short *px, int w, int h, int stride);
extern volatile int g_popup, g_touch;              // the window is open; a touched place in it (y * 320 + x of a 320 x 240 screen), else -1
extern int g_optCheat;                           // 1: 99 lives, 2: every level on the map, 4: always the mask
int crash_run(const char *dir);                   // the game; dir holds the level files (s00000xx.nsd, .nsf) and gets saves/
void snd_render(short *out, int frames);          // called by the sound thread: 22050 Hz stereo, frames a multiple of 32
void snd_lock(void); void snd_unlock(void);
void plat_snd_wait(void);                         // sound thread: let the game go on for about a millisecond
#ifdef __cplusplus
}
#endif
enum { PAD_SELECT=1, PAD_L3=2, PAD_R3=4, PAD_START=8, PAD_UP=0x10, PAD_RIGHT=0x20, PAD_DOWN=0x40, PAD_LEFT=0x80,
       PAD_L2=0x100, PAD_R2=0x200, PAD_L1=0x400, PAD_R1=0x800, PAD_TRI=0x1000, PAD_CIR=0x2000, PAD_X=0x4000, PAD_SQR=0x8000,
       PAD_STATE=0x10000 };                        // no button of the console: the save state window (u_popup.c)
#endif
