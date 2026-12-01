#!/usr/bin/env python3
"""Regenerate the placeholder artwork. Pillow is only needed for this optional tool."""
from pathlib import Path
from PIL import Image, ImageDraw, ImageFont
ROOT = Path(__file__).resolve().parents[1]

def font(size):
    try: return ImageFont.truetype('DejaVuSans-Bold.ttf', size)
    except OSError: return ImageFont.load_default(size=size)

def art(path, size, label, sub=None):
    w,h=size; im=Image.new('RGB',size,'#121c2b'); d=ImageDraw.Draw(im)
    for y in range(h):
        t=y/max(h-1,1); d.line((0,y,w,y),fill=(int(17+12*t),int(26+18*t),int(42+20*t)))
    for i in range(-h,w, max(12,w//14)):
        d.line((i,0,i+h,h),fill='#293a50',width=1)
    r=min(w,h)//5; cx=w//2; cy=int(h*(.37 if sub else .5))
    d.rounded_rectangle((cx-r,cy-r,cx+r,cy+r),radius=max(4,r//4),fill='#152b40',outline='#55d2c1',width=max(2,r//12))
    d.text((cx,cy),'DG',font=font(max(12,int(r*.82))),fill='#dff9f5',anchor='mm')
    if sub:
        d.text((cx,int(h*.70)),label,font=font(max(12,int(h*.078))),fill='#f2f7ff',anchor='mm')
        d.text((cx,int(h*.82)),sub,font=font(max(9,int(h*.037))),fill='#92c5cd',anchor='mm')
    im.quantize(colors=128,method=Image.Quantize.MEDIANCUT).save(ROOT/path,optimize=True)

if __name__=='__main__':
    art('sce_sys/icon0.png',(128,128),'DG')
    art('sce_sys/pic0.png',(960,544),'DAVILKUS GAMES','NATIVE PS VITA  /  DEVELOPMENT BUILD')
    art('sce_sys/livearea/contents/bg.png',(840,500),'DAVILKUS GAMES','VITA DEVELOPMENT TEMPLATE')
    art('sce_sys/livearea/contents/startup.png',(280,158),'GAME TEMPLATE','DEVELOPMENT BUILD')
