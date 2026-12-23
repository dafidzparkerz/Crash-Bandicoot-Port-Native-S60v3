// ARM side of the emulator test: system calls are SVCs answered by run.c
#include "../src/sys_api.h"
#include "../src/plat_api.h"
#define STUB(n, k) __asm__(".text\n.align 2\n.arm\n.global " #n "\n.type " #n ",%function\n" #n ":\n svc #" #k "\n bx lr\n")
STUB(p_open, 1); STUB(p_read, 2); STUB(p_write, 3); STUB(p_size, 4); STUB(p_close, 5); STUB(p_remove, 6); STUB(p_rename, 7); STUB(p_mkdir, 8); STUB(p_stat, 9); STUB(p_list, 10); STUB(p_exit, 11);
STUB(plat_us, 20); STUB(e_sleep, 21); STUB(e_present, 22); STUB(plat_buttons, 23); STUB(plat_log, 24); STUB(t_opt, 25);
void plat_date(char *o, int cap) { const char *s = "23.12.2026 09:15"; while (cap-- > 1 && *s) *o++ = *s++; *o = 0; } int plat_quit(void) { return 0; } int t_opt(int k); void snd_lock(void) {} void snd_unlock(void) {} void plat_snd_wait(void) {}
void e_present(const unsigned short *, int, int, int); void e_sleep(unsigned); static void sound(void) { static short b[512]; static unsigned long long n; unsigned long long t = plat_us(); while (n < t) { snd_render(b, 256); n += 11610; } }
void plat_present(const unsigned short *p, int w, int h, int st) { sound(); e_present(p, w, h, st); } void plat_sleep_us(unsigned u) { e_sleep(u); sound(); }
static unsigned s_top = 0x1f000000; void *p_alloc(unsigned n) { unsigned p = s_top; s_top += (n + 4 + 15) & ~15; *(unsigned *)p = n; return (void *)(p + 8); } void p_free(void *p) { unsigned a = (unsigned)p - 8, n = *(unsigned *)a; if (a + ((n + 4 + 15) & ~15) == s_top) s_top = a; }
extern int g_firstLevel; int crash_run(const char *);
void t_main(void) { g_firstLevel = t_opt(2) ? t_opt(2) : 0x19; g_optW = t_opt(0); g_optH = t_opt(1); p_exit(crash_run("/d")); }
