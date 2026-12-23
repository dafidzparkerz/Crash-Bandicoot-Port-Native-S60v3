"""art.py : icon and launcher pictures from the game's own title screen (build/art1/bg.ppm, build/art2/t1404.ppm, t1632.ppm: 512 x 240, made with ART=1 / ART=2, see pc/main.c)"""
import struct, os
from PIL import Image, ImageDraw, ImageFilter, ImageChops
R = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..'); D = R + '/symbian/data/'
def save565(im, name):
    w, h = im.size; p = [[float(v) for v in c] for c in im.getdata()]; out = bytearray()
    for y in range(h):
        for x in range(w):
            c = p[y * w + x]; q = []
            for k, n in enumerate((31, 63, 31)):
                v = max(0, min(255, c[k])); i = int(v * n / 255 + .5); q.append(i); e = v - i * 255 / n
                for dx, dy, f in ((1, 0, 7 / 16), (-1, 1, 3 / 16), (0, 1, 5 / 16), (1, 1, 1 / 16)):
                    if 0 <= x + dx < w and y + dy < h: p[(y + dy) * w + x + dx][k] += e * f
            out += struct.pack('<H', q[0] << 11 | q[1] << 5 | q[2])
    open(D + name, 'wb').write(out)
def cut(f, box):                                            # what is not the magenta of ART=2
    im = Image.open(R + '/build/art2/' + f).convert('RGB').crop(box); a = Image.new('L', im.size); a.putdata([0 if r > 230 and g < 20 and b > 230 else 255 for r, g, b in im.getdata()]); im.putalpha(a); return im.crop(a.getbbox())
def fit(im, w):                                             # console pixels are 320/512 as wide; premultiplied, so no magenta edge
    h = round(w * im.height / (im.width * .625)); r, g, b, a = im.split(); m = [ImageChops.multiply(c, a.point(lambda v: 255 if v else 0)).resize((w, h), Image.LANCZOS) for c in (r, g, b)]; return Image.merge('RGB', m), a.resize((w, h), Image.LANCZOS)
def over(bg, lay, pos):
    rgb, a = lay; f = Image.new('RGB', bg.size); f.paste(rgb, pos); fa = Image.new('L', bg.size); fa.paste(a, pos); i = ImageChops.invert(fa); return ImageChops.add(ImageChops.multiply(bg, Image.merge('RGB', (i,) * 3)), f)
logo = cut('t1632.ppm', (0, 0, 512, 134)); him = cut('t1404.ppm', (0, 0, 512, 240)); jungle = Image.open(R + '/build/art1/bg.ppm').convert('RGB').resize((320, 240), Image.LANCZOS)
def shade(im, f):
    p = im.copy(); q = p.load(); W, H = p.size
    for y in range(H):
        for x in range(W): k = f(x / W, y / H); q[x, y] = tuple(int(v * k) for v in q[x, y])
    return p
soft = jungle.filter(ImageFilter.GaussianBlur(1.5)); s = lambda x, y: .95 - .75 * max(0, min(1, (x - .36) / .16))
bg = shade(soft, s); c = fit(him, 236); bg = over(bg, (c[0], c[1]), (-32, 240 - c[1].height)); f = shade(Image.new('RGB', bg.size, (255, 255, 255)), lambda x, y: 1 - .85 * max(0, min(1, (x - .44) / .1))); bg = ImageChops.multiply(bg, f); bg = over(bg, fit(logo, 150), (2, 8)); save565(bg, 'ui0.bin'); bg.save(R + '/build/ui0.png')
b2 = shade(jungle.filter(ImageFilter.GaussianBlur(3)), lambda x, y: .38); p = Image.new('RGB', b2.size, (14, 8, 4)); m = Image.new('L', b2.size); d = ImageDraw.Draw(m); d.rounded_rectangle((6, 36, 313, 215), 5, fill=165); b2.paste(p, (0, 0), m); d = ImageDraw.Draw(b2); d.rounded_rectangle((6, 36, 313, 215), 5, outline=(170, 90, 40)); d.line((8, 31, 200, 31), fill=(255, 190, 40)); save565(b2, 'ui1.bin'); b2.save(R + '/build/ui1.png')
rgb, a = fit(cut('t1404.ppm', (228, 26, 446, 196)), 136); a = a.convert('L'); q = Image.new('RGB', (136, 172)); q.paste(rgb, (0, 0)); z = Image.new('L', (136, 172)); z.paste(a, (0, 0)); face = (0, 0, 136, 172); rgb = Image.new('RGB', (68, 68)); a = Image.new('L', (68, 68)); k = q.crop((0, 0, 136, min(172, 172))).resize((54, 68), Image.LANCZOS); rgb.paste(k, (7, 0)); a.paste(z.resize((54, 68), Image.LANCZOS), (7, 0))
ic = Image.composite(rgb, Image.new('RGB', (68, 68)), a.point(lambda v: 255 if v > 0 else 0)); un = Image.new('RGB', (68, 68)); un.putdata([tuple(min(255, v * 255 // max(1, z)) for v in c) for c, z in zip(ic.getdata(), a.getdata())]); un.save(D + 'icon.bmp'); a.save(D + 'icon_mask.bmp')
pv = Image.new('RGB', (780, 240), (90, 90, 90)); pv.paste(bg, (0, 0)); pv.paste(b2, (320, 0)); pv.paste(Image.composite(un, Image.new('RGB', (68, 68), (40, 60, 90)), a).resize((136, 136), 0), (642, 50)); pv.save(R + '/build/art.png')
