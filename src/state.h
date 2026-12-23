#ifndef STATE_H
#define STATE_H
enum { TW = 64, TH = 48, SLOTS = 3 };
typedef struct { unsigned magic, where, code, lid, elapsed, w, h, lo, hi, end, ofs, len, check; char date[20]; unsigned short thumb[TW * TH]; } StHead;
int state_head(int slot, StHead *h); int state_save(int slot, const unsigned short *thumb, const unsigned short *scr, int stride); int state_load(int slot);
void state_pages(void *pages, int n, int fileOffset);
void gfx_restored(const unsigned short *scr);                    // u_gfx.c: what the renderer keeps beside the state is made anew
const unsigned short *gfx_last(int *stride);                     // the picture on the screen
#endif
