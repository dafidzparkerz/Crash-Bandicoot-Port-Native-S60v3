// the console's save card calls, done by src/u_card.c
#define SwCARD 1
#define HwCARD 2
#define EvSpIOE 0
#define EvSpERROR 1
#define EvSpTIMOUT 2
#define EvSpNEW 3
#define EvMdNOINTR 0
#define open cd_open
#define read cd_read
#define write cd_write
#define close cd_close
#define erase cd_erase
#define format cd_format
#define nextfile cd_next
#define VSync(n) ((void)0)
#define EnterCriticalSection() ((void)0)
#define ExitCriticalSection() ((void)0)
#define EnableEvent(e) ((void)0)
#define InitCARD2(n) ((void)0)
#define StartCARD2() ((void)0)
#define StopCARD2() ((void)0)
#define _bu_init() ((void)0)
#define _new_card() ((void)0)
#define bzero(p, n) memset(p, 0, n)
int cd_open(const char *, int); int cd_read(int, void *, int); int cd_write(int, const void *, int); int cd_close(int); int cd_erase(const char *); int cd_format(const char *); struct DIRENTRY *cd_next(struct DIRENTRY *);
long OpenEvent(int cls, int spec, int mode, void *f); int TestEvent(long e); int _card_info(int); int _card_load(int); int _card_clear(int); int _card_read(int, int, unsigned char *);
