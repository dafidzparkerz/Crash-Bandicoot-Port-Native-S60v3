#!/usr/bin/env python3
"""extract.py <disc.bin> <out dir>: the level files (S0..S3/S00000xx.NSD/.NSF) of the user's own Crash Bandicoot disc, as s00000xx.nsd / .nsf"""
import sys, os, struct
f = open(sys.argv[1], 'rb'); out = sys.argv[2]
def sec(n): f.seek(n * 2352 + 24); return f.read(2048)
def walk(lba, size, path):
    data = b''.join(sec(lba + i) for i in range((size + 2047) // 2048)); o = 0
    while o < len(data):
        n = data[o]
        if n == 0: o = (o // 2048 + 1) * 2048; continue
        r = data[o:o + n]; o += n; l, = struct.unpack_from('<I', r, 2); s, = struct.unpack_from('<I', r, 10); name = r[33:33 + r[32]]
        if name in (b'\0', b'\1'): continue
        name = name.decode().split(';')[0]
        if r[25] & 2: yield from walk(l, s, path + [name])
        else: yield path + [name], l, s
p = sec(16); assert p[1:6] == b'CD001', 'not a raw disc image'
os.makedirs(out, exist_ok=True); n = t = 0
for name, l, s in walk(*struct.unpack_from('<I4xI', p, 158), []):
    if not name[-1].endswith(('.NSD', '.NSF')): continue
    with open(os.path.join(out, name[-1].lower()), 'wb') as g:
        for i in range((s + 2047) // 2048): g.write(sec(l + i)[:min(2048, s - i * 2048)])
    n += 1; t += s
print(n, 'files,', t >> 20, 'MB')
