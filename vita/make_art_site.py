# LiveArea / XMB art in the look of the Better PSP site: olive bar, round "bp*" logo, lit cubes.
# run from vita/ :  python3 -I make_art_site.py
from PIL import Image, ImageDraw, ImageFont
import os
HERE=os.path.dirname(os.path.abspath(__file__))
FONT=os.path.join(HERE,'..','tools','fonts','Silkscreen-Bold.ttf')
PX=os.path.join(HERE,'..','tools','fonts','PixelifySans-Bold.ttf')
JOST=os.path.join(HERE,'..','tools','fonts','Jost-600.ttf')
OL=(184,193,58); OLD=(106,112,32); BG=(243,241,239); INK=(29,29,29)
CUBE=(208,206,201); BLUE=(111,143,201); ORG=(224,102,42); WHITE=(255,255,255)
def logo(d,cx,cy,R):
    d.ellipse((cx-R,cy-R,cx+R,cy+R),fill=WHITE,outline=OLD,width=max(2,int(R*.14)))
    f=ImageFont.truetype(FONT,int(R*.52)); d.text((cx,cy+R*.04),'bp*',font=f,fill=OLD,anchor='mm')
LIT={(2,3):BLUE,(5,2):BLUE,(7,1):BLUE,(9,3):BLUE,(12,1):BLUE,(14,0):BLUE,(0,3):ORG,(4,3):ORG,(8,3):ORG,(12,3):ORG,(11,2):ORG,(3,1):BLUE,(10,0):BLUE}
def cubes(d,x0,y0,pitch,size,cols=16,rows=4):
    for r in range(rows):
        for c in range(cols):
            col=LIT.get((c,r),CUBE); x=x0+c*pitch; y=y0+r*pitch
            d.rectangle((x,y,x+size,y+size),fill=col)
            d.rectangle((x,y,x+size,y+max(1,size//8)),fill=tuple(min(255,v+28) for v in col))
            d.rectangle((x,y+size-max(1,size//8),x+size,y+size),fill=tuple(max(0,v-40) for v in col))
def scene(W,H,mode):
    im=Image.new('RGB',(W,H),BG); d=ImageDraw.Draw(im)
    bar=int(H*.17); d.rectangle((0,0,W,bar),fill=OL); d.line((0,bar,W,bar),fill=(158,167,42),width=max(1,H//100))
    logo(d,int(bar*.9),bar//2,int(bar*.38))
    if W>=400:
        f=ImageFont.truetype(FONT,int(bar*.5)); d.text((int(bar*1.45),bar//2),'better psp network',font=f,fill=WHITE,anchor='lm')
    pitch=int(W/17.2); size=int(pitch*.82); gx=(W-(16*pitch-pitch+size))//2
    cubes(d,gx,int(H*.44),pitch,size)
    sz=int(H*.26)
    while d.textlength('PSP-Live',font=ImageFont.truetype(JOST,sz))>W*.62: sz-=1
    f=ImageFont.truetype(JOST,sz); d.text((W//2,int(H*.29)),'PSP-Live',font=f,fill=INK,anchor='mm')
    f=ImageFont.truetype(PX,int(H*.075)); d.text((W//2,int(H*.945)),'by @skerhex',font=f,fill=INK,anchor='mm')
    return im
def q(im,p):
    # the console wants 8-bit palette PNGs (a 4-bit or true-colour picture makes the install fail with 0x8010113D)
    t=im.quantize(256,method=Image.Quantize.MEDIANCUT,dither=Image.Dither.NONE)
    pal=t.getpalette()[:768]; pal+=[0]*(768-len(pal)); t.putpalette(pal); t.save(p)
# Vita
v='sce_sys/'
q(scene(840,500,0),v+'livearea/contents/bg.png')
q(scene(280,158,0),v+'livearea/contents/startup.png')
ic=Image.new('RGB',(128,128),OL); d=ImageDraw.Draw(ic); logo(d,64,64,50); q(ic,v+'icon0.png')
# PSP
pi=Image.new('RGB',(144,80),OL); d=ImageDraw.Draw(pi); logo(d,36,40,28)
f=ImageFont.truetype(JOST,22); d.text((112,40),'PSP-Live',font=f,fill=WHITE,anchor='mm') if False else (d.text((112,28),'PSP',font=f,fill=WHITE,anchor='mm'), d.text((112,52),'Live',font=f,fill=WHITE,anchor='mm')); q(pi,'../psp/ICON0.PNG')
q(scene(480,272,0),'../psp/PIC1.PNG')
