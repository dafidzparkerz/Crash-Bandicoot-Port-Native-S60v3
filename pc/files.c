// the file calls for the PC
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <fcntl.h>
#include <unistd.h>
#include <dirent.h>
#include <sys/stat.h>
#include "../src/sys_api.h"
#include <time.h>
void plat_date(char *o, int cap) { time_t t = time(0); strftime(o, cap, "%d.%m.%Y %H:%M", localtime(&t)); }
int p_open(const char *p, int m) { return open(p, m == 0 ? O_RDONLY : m == 1 ? O_RDWR | O_CREAT | O_TRUNC : O_RDWR | O_CREAT, 0644); } int p_read(int h, int o, void *b, int n) { return pread(h, b, n, o); } int p_write(int h, int o, const void *b, int n) { return pwrite(h, b, n, o); }
int p_size(int h) { struct stat s; return fstat(h, &s) ? 0 : s.st_size; } void p_close(int h) { close(h); } int p_remove(const char *p) { return remove(p); } int p_rename(const char *a, const char *b) { return rename(a, b); } int p_mkdir(const char *p) { return mkdir(p, 0755); }
int p_stat(const char *p, int *z) { struct stat s; if (stat(p, &s)) return 0; *z = s.st_size; return S_ISDIR(s.st_mode) ? 2 : 1; }
int p_list(const char *d, char *o, int cap) { DIR *h = opendir(d); struct dirent *e; int n = 0, l; if (!h) return 0; while ((e = readdir(h))) if (e->d_name[0] != '.' && n + (l = strlen(e->d_name) + 1) <= cap) { memcpy(o + n, e->d_name, l); n += l; } closedir(h); return n; }
#include <signal.h>
#include <ucontext.h>
static void crash(int s, siginfo_t *i, void *u) { ucontext_t *c = u; unsigned *b = (unsigned *)c->uc_mcontext.gregs[REG_EBP]; int k; char t[64]; sprintf(t, "CRASH %d at %x addr %p\n", s, (unsigned)c->uc_mcontext.gregs[REG_EIP], i->si_addr); write(1, t, strlen(t)); { unsigned *sp = (unsigned *)c->uc_mcontext.gregs[REG_ESP]; for (k = 0; k < 60; k++) { sprintf(t, "%x ", sp[k]); write(1, t, strlen(t)); } } _exit(9); }
__attribute__((constructor)) static void hook(void) { struct sigaction a; memset(&a, 0, sizeof a); a.sa_sigaction = crash; a.sa_flags = SA_SIGINFO; sigaction(SIGSEGV, &a, 0); sigaction(SIGFPE, &a, 0); sigaction(SIGBUS, &a, 0); sigaction(SIGILL, &a, 0); sigaction(SIGTRAP, &a, 0); setvbuf(stdout, 0, _IONBF, 0); }
// for builds with -fsanitize=alignment,null : each place once
struct ubLoc { const char *f; unsigned l, c; }; struct ubD { struct ubLoc s; void *t; unsigned char al, kind; };
void __ubsan_handle_type_mismatch_v1(struct ubD *d, unsigned p) { if (d->s.c == ~0u) return; printf("UB %s:%u ptr %x align %d kind %d\n", d->s.f, d->s.l, p, 1 << d->al, d->kind); d->s.c = ~0u; }
void *p_alloc(unsigned n) { return malloc(n); } void p_free(void *p) { free(p); } void p_exit(int c) { printf("exit %d\n", c); fflush(stdout); exit(c); }
