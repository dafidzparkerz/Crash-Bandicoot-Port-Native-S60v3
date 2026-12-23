#!/usr/bin/env python3
"""font.py <out.h>: the letters of the save state window, 4 bit smoothed, from Liberation Sans (free licence)"""
import sys
from PIL import Image, ImageDraw, ImageFont
D='/usr/share/fonts/truetype/liberation2/'; out=['// made by tools/font.py: letters 32..126, width, then rows of 4 bit coverage']
for name,file,size in (('s','LiberationSans-Bold.ttf',10),('m','LiberationSans-Bold.ttf',12),('b','LiberationSans-Bold.ttf',14)):
    f=ImageFont.truetype(D+file,size); a,d=f.getmetrics(); h=a+d; data=[]; off=[]; w=[]
    for c in range(32,127):
        cw=max(1,round(f.getlength(chr(c)))); im=Image.new('L',(cw+2,h)); ImageDraw.Draw(im).text((0,0),chr(c),255,font=f); W=cw+2
        off.append(len(data)); w.append(cw); px=list(im.getdata()); 
        for y in range(h):
            r=px[y*W:(y+1)*W]; r+= [0]*(W%2)
            data+=[(r[i]>>4)|(r[i+1]>>4)<<4 for i in range(0,len(r),2)]
    out+=[f'static const unsigned char f_{name}_d[] = {{{",".join(map(str,data))}}};',f'static const unsigned short f_{name}_o[95] = {{{",".join(map(str,off))}}};',f'static const unsigned char f_{name}_w[95] = {{{",".join(map(str,w))}}};',f'enum {{ F_{name.upper()}_H = {h} }};']
open(sys.argv[1],'w').write('\n'.join(out)+'\n')
