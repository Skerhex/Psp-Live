# Flat, minimal LiveArea art in the look of the app itself: grey, dark text, orange record.
from PIL import Image, ImageDraw, ImageFont
F='/usr/share/fonts/truetype/google-fonts/Poppins-Bold.ttf'
GREY=(156,156,156); INK=(20,20,20); ORANGE=(255,159,67); DARK=(196,116,40)
def record(d,cx,cy,R):
    d.ellipse((cx-R,cy-R,cx+R,cy+R),fill=ORANGE)
    for i in range(1,8):
        r=R*(1-i*0.075); d.ellipse((cx-r,cy-r,cx+r,cy+r),outline=DARK,width=max(1,int(R*0.012)))
    rl=R*0.34; d.ellipse((cx-rl,cy-rl,cx+rl,cy+rl),fill=(200,200,200),outline=ORANGE,width=int(R*.03))
    rh=R*0.04; d.ellipse((cx-rh,cy-rh,cx+rh,cy+rh),fill=INK)
def arm(d,x0,y0,x1,y1,w):
    d.line([(x0,y0),(x0-w*3,y0+(y1-y0)*.9),(x1,y1)],fill=(70,70,70),width=int(w),joint='curve')
    d.ellipse((x0-w*1.6,y0-w*1.6,x0+w*1.6,y0+w*1.6),fill=(70,70,70)); d.ellipse((x0-w*.7,y0-w*.7,x0+w*.7,y0+w*.7),fill=(190,190,190))
    d.rounded_rectangle((x1-w*1.1,y1-w*.7,x1+w*1.1,y1+w*1.0),radius=w*.4,fill=INK)
def save(im,p): im.convert('RGB').quantize(256,method=Image.Quantize.MEDIANCUT,dither=Image.Dither.NONE).save(p,optimize=True)
def fit(d,t,w,s):
    while d.textlength(t,font=ImageFont.truetype(F,s))>w: s-=2
    return ImageFont.truetype(F,s)
def scene(W,H,title_h,rec_r,rec_c):
    im=Image.new('RGB',(W,H),GREY); d=ImageDraw.Draw(im)
    f=fit(d,'PSP-Live',W*.7,int(title_h)); tw=d.textlength('PSP-Live',font=f); d.text(((W-tw)/2,H*.06),'PSP-Live',font=f,fill=INK)
    record(d,rec_c[0],rec_c[1],rec_r); arm(d,rec_c[0]+rec_r*1.0,rec_c[1]-rec_r*0.95,rec_c[0]+rec_r*.55,rec_c[1]-rec_r*.05,rec_r*.045)
    return im
K=2
W,H=840*K,500*K
b=scene(W,H,H*.2,H*.27,(W//2,int(H*.68))).resize((840,500),Image.LANCZOS); save(b,'sce_sys/livearea/contents/bg.png'); b.save('/tmp/bg_min.png')
W,H=280*3,158*3
s=scene(W,H,H*.22,H*.24,(W//2,int(H*.66))).resize((280,158),Image.LANCZOS); save(s,'sce_sys/livearea/contents/startup.png'); s.save('/tmp/st_min.png')
