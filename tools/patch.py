#!/usr/bin/env python3
"""patch.py: build/gsrc = the decompiled game (../c1/src, untouched) with the changes the phone needs. Every change must fit exactly once."""
import os, sys, shutil, re
H = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..'); S = os.path.join(H, '../c1/src'); O = os.path.join(H, 'build/gsrc')
P = {}
def p(f, a, b): P.setdefault(f, []).append((a, b))

# --- levels: memory given back, file closed, one block of the right size
p('ns.c', '  tmp = fread(data, 1, *size, file);\n  return data;', '  tmp = fread(data, 1, *size, file);\n  fclose(file);\n  if (tmp != *size) { free(data); return (uint8_t*)ERROR_READ_FAILED; }\n  return data;')
p('ns.c', '#define NS_PATH "./"', 'extern char g_dataPath[];\n#define NS_PATH g_dataPath')
p('ns.c', '#define NS_SUBPATH "streams/"', '#define NS_SUBPATH ""')
p('ns.c', 'char ns_filename[128];', 'char ns_filename[300];')
p('ns.c', '  char filename[0x100];\n  int i, page_count;', '  char filename[300];\n  int i, page_count;')
p('ns.c', '  pagemem = (page*)NSFileReadFrom(filename, nsd->pages_offset*SECTOR_SIZE, &pagemem_size);\n  pagemem = (page*)realloc(pagemem, physical_page_count*PAGE_SIZE);\n',
          '  pagemem = load_pages(filename, nsd);\n  level_mem = pagemem;\n')
p('ns.c', '//----- (80012580) ---', 'static page *level_mem;\nextern page *load_pages(char *, nsd *);\n//----- (80012580) ---')
p('ns.c', '  free(nss->pagemem);\n', '  extern void level_gone(void);\n  level_gone();\n  free(level_mem); level_mem = 0;\n')
p('ns.c', '      tpagemem[idx] = *page;\n', '      extern void tex_page(int idx, void *page);\n      tpagemem[idx] = *page;\n      tex_page(idx, page);\n')
# --- pages are looked up by address very often
p('ns.c', '  addr_entry = (uint8_t*)entry;\n', '  addr_entry = (uint8_t*)entry;\n  if (level_mem) { uint32_t k = (uint32_t)(addr_entry - (uint8_t*)level_mem) >> 16; return k < (uint32_t)ns.physical_page_count ? &ns.physical_pages[k] : 0; }\n')
p('ns.c', '  nsd = (struct _nsd*)NSFileRead(filename, &nsd_size);\n', '  nsd = (struct _nsd*)NSFileRead(filename, &nsd_size);\n  { extern void level_missing(char *); if (ISERRORCODE(nsd)) level_missing(filename); }\n')
p('main.c', 'int main() {', 'int g_firstLevel = LID_BOOTLEVEL;\nint game_main() {')
p('main.c', '  do {\n    lid = ns.ldat->lid;', '  do {\n    { extern int popup_poll(void); if (popup_poll() && done) break; }          /* save states */\n    lid = ns.ldat->lid;')
p('main.c', '  CoreLoop(LID_BOOTLEVEL);', '  CoreLoop(g_firstLevel);')
# --- title pictures: 15 bit, only drawn anew when they change
p('title.c', 'uint32_t image_cvt[512*240];\n', 'uint32_t image_cvt[1];\nextern void title_tiles(title_struct *t, uint8_t *image, uint16_t **cluts); extern void title_dirty(void); extern void show_loading(uint8_t *img, int w, int h);\n')
p('title.c', '  GLDrawImage(&rect.dim, (uint8_t*)image_cvt, &rect.loc);\n', '  show_loading(image_data, w, h);\n')
p('title.c', '    for (i=0;i<15;i++) { /* draw the tiled splash screen image */\n', '    title_tiles(title, image, cluts);\n    if (0) for (i=0;i<15;i++) { /* draw the tiled splash screen image */\n')
p('title.c', '    GLDrawImage(&ddim, (uint8_t*)image_cvt, 0);\n', '')
p('title.c', '  w_idx = title->w_idx;\n  h_idx = title->h_idx;\n', '  w_idx = title->w_idx;\n  h_idx = title->h_idx;\n  title_dirty();\n')
# --- text went to the wrong list of pictures
p('gool.c', '  GoolTextStringTransform(obj, buf, -arg/2, font, tpag, size, prims_tail);', '  GoolTextStringTransform(obj, buf, -arg/2, font, tpag, size, ot);')
# --- renderer: ours (src/rast.c); the light's base colour with all its bits
p('pc/gfx/soft.c', '  params->back_color.r = (colors->color.r*colors->intensity.r)>>8;', '  g_back[0] = (colors->color.r*colors->intensity.r)>>8; g_back[1] = (colors->color.g*colors->intensity.g)>>8; g_back[2] = (colors->color.b*colors->intensity.b)>>8;\n  params->back_color.r = (colors->color.r*colors->intensity.r)>>8;')
p('pc/gfx/soft.c', '#define gte_divide(a,b)', 'extern int g_back[3];\n#define gte_divide(a,b)')
CUT = {'pc/gfx/soft.c': [('void SwTransformSvtx(', 'extern mat16 ms_rot;'), ('/* shaders use this to identify', None)],
       'gfx.c': [('//----- (80018B98) --------------------------------------------------------\nvoid GfxTransformFragment(gool_frag *frag, int32_t z, eid_t tpag,', '#endif\n\n//----- (80019144)')]}
# --- only subtype 0 of type 0x30 is the one main object (as at 8001BD84 of the console's program): the other three lines of the options menu never came
p('gool.c', '(entity->type == 0x30 APR08_ONLY(&& (!apr08_active || entity->subtype == 0))));', '(entity->type == 0x30 && entity->subtype == 0));')
# --- a texture page that lost its place to another one must be put into a place again when it is asked for (the console reads it again);
# c1 left it unusable: the map had no mountain after map -> main menu -> map
p('ns.c', '''    /* page contents are kept in memory on pc,
       so keep the ps for the tpage data */
''', '''    { page_struct *o = &ns.physical_pages[ps->pgid >> 1]; o->state = 4; o->ref_count = 0; ns.page_map[ps->pgid >> 1] = o; ns.page_count++; }
''')
# --- save card: the console's own code
p('gool.c', 'int CardControl(int op, int part_idx) { return 1; }', 'extern int CardControl(int op, int part_idx);')
# c1 counts from 0 behind the first file: one save on the card was none, and no file gave a random number
p('psx/card.c', '''  if (firstfile2(buf, entry) == entry) {
    for (i=0;;i++) {''', '''  i = 0;
  if (firstfile2(buf, entry) == entry) {
    for (i=1;i<15;i++) {''')
p('psx/card.c', '      partinfo->progress = file.header.header[0];', '      partinfo->progress = *(uint32_t*)&file.header;')
p('level.c', '#ifdef PSX\n  CardInvalidateFilename();\n#endif', '  { extern int CardInvalidateFilename(void); CardInvalidateFilename(); }')
p('psx/card.c', 'extern void InitCARD2(long);\nextern long StartCARD2(void);\nextern long StopCARD2(void);\n', '')
p('psx/card.c', '#include "r3000a.h"\n', '#define RMemcpy(s, d, n) memcpy(d, s, (n)*2)\n')

GOOLH = '''/* pointers below 64 KB are nothing: zeros to read, a place to write to that is forgotten */
extern uint32_t *nul_zero(void);
static inline uint32_t *NZ(void *p) { return (uint32_t)p >> 16 ? (uint32_t*)p : nul_zero(); }
static inline gool_object *OBJ(gool_object *p) { return (uint32_t)p >> 16 ? p : (gool_object*)nul_zero(); }
'''
# --- the menus' scripts follow links to objects that are not there; the console then read (and wrote) its low memory, a phone stops: nothing there = zeros
NUL = [(r'(#define G_DEREF\(x\)) \*\(x\)', r'\1 (*NZ(x))', 1),
       (r'\blink = obj->links\[link_idx\];(?!\n    if \(link\))', 'link = OBJ(obj->links[link_idx]);', 11),
       (r'&query->obj->trans\);\n  if \(\(int32_t\)dist', '&OBJ(query->obj)->trans);\n  if ((int32_t)dist', 1),
       (r'dst_obj = \(gool_object\*\)\(\*ptr\);', 'dst_obj = OBJ((gool_object*)*NZ(ptr));', 1),
       (r'\*\(ptr\)', '*NZ(ptr)', None), (r'idx = \*ptr >> 8;', 'idx = *NZ(ptr) >> 8;', 1),
       (r'src_trans = \(vec\*\)ptr;', 'src_trans = (vec*)NZ(ptr);', 2), (r'dst_trans = \(vec\*\)ptr;', 'dst_trans = (vec*)NZ(ptr);', 1),
       (r'test = \(pnt\*\)ptr;', 'test = (pnt*)NZ(ptr);', 1), (r'inout = \(vec\*\)ptr;', 'inout = (vec*)NZ(ptr);', 1),
       (r'= \*\(GoolTranslateInGop\(', '= *NZ(GoolTranslateInGop(', None), (r'= \*GoolTranslateInGop\((obj, G_OPA\(instruction\))\);', r'= *NZ(GoolTranslateInGop(\1));', 1),
       (r'vol = \*\(int\*\)GoolTranslateInGop\((obj, G_OPA\(instruction\))\);', r'vol = *(int*)NZ(GoolTranslateInGop(\1));', 1), (r'~\*\(src\)', '~*NZ(src)', 1), (r'count = \*arg;', 'count = *NZ(arg);', 1),
       (r'    return GoolTranslateGop\(obj, gop, &out_consts\);', '    return NZ(GoolTranslateGop(obj, gop, &out_consts));', 1)]

def main():
    shutil.rmtree(O + '.new', ignore_errors=True)
    shutil.copytree(S, O + '.new', ignore=shutil.ignore_patterns('ext', 'psx', 'lib')); os.makedirs(O + '.new/psx')
    for f in ('card.c', 'card.h'): shutil.copy(os.path.join(S, 'psx', f), O + '.new/psx/')
    for f, l in [(f, P.get(f, [])) for f in sorted(set(P) | set(CUT))]:
        n = os.path.join(O + '.new', f); t = open(n).read()
        for a, b in l:
            if t.count(a) != 1: sys.exit('patch: %s: %d places for %r' % (f, t.count(a), a[:70]))
            t = t.replace(a, b)
        for a, b in CUT.get(f, ()):                            # whole functions that src/ replaces
            if t.count(a) != 1 or (b and b not in t[t.index(a):]): sys.exit('patch: %s: cut %r' % (f, a[:50]))
            i = t.index(a); t = t[:i] + (t[t.index(b, i):] if b else '')
        open(n, 'w').write(t)
    n = O + '.new/gool.c'; t = open(n).read()
    for a, b, k in NUL:
        t, m = re.subn(a, b, t)
        if not m or (k and m != k): sys.exit('patch: gool.c: %d places for %s' % (m, a))
    open(n, 'w').write(t)
    for f in ('gool.c', 'cam.c', 'level.c', 'misc.c', 'pbak.c'):
        n = os.path.join(O + '.new', f); t = open(n).read(); t = re.sub(r'\bcrash->', 'OBJ(crash)->', t); open(n, 'w').write(t)
    n = O + '.new/gool.h'; t = open(n).read(); i = t.rindex('#endif'); open(n, 'w').write(t[:i] + GOOLH + t[i:])
    # keep the times of files that did not change, so that only changed units are built again
    for d, _, fs in os.walk(O + '.new'):
        for f in fs:
            a = os.path.join(d, f); b = os.path.join(O, os.path.relpath(a, O + '.new')); os.makedirs(os.path.dirname(b), exist_ok=True)
            if not os.path.exists(b) or open(a, 'rb').read() != open(b, 'rb').read(): shutil.copy(a, b)
    shutil.rmtree(O + '.new')
main()
