#ifndef RAST_H
#define RAST_H
typedef unsigned int u32; typedef unsigned short u16; typedef unsigned char u8;
#define FBMAXW 512
#define FBMAXH 240
typedef struct { int x, y, u, v; u32 c; } Vtx;                        // x, y in 1/16 pixel, colour 0xbbggrr (128 = the texture's own colour)
typedef struct { u16 *base; int stride, x0, y0, x1, y1; } Target;
typedef struct { const u8 *tex; const u16 *clut; } Texture;             // tex: one block of 128 lines of 128 bytes, the next blocks follow
typedef struct { unsigned tris, px, texpx, gpx, spans, polys, verts; } Stat;
extern Target T; extern Texture X; extern Stat g_gs; extern u32 s_rcp[1025];
void rast_init(void); void rast_poly(Vtx *v, int n, int tm, int sm); void rast_dark(int x0, int y0, int x1, int y1, int b);
#endif
