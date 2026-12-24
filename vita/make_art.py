from PIL import Image, ImageDraw, ImageFont, ImageFilter, ImageChops
F='/usr/share/fonts/truetype/google-fonts/Poppins-Bold.ttf'
def vinyl(S,cx,cy,R):
    im=Image.new('RGBA',(S,S),(0,0,0,0)); d=ImageDraw.Draw(im)
    d.ellipse((cx-R,cy-R,cx+R,cy+R),fill=(14,14,18,255))
    for i in range(18):
        r=R*(0.96-i*0.0225); c=(60,38,18,255) if i%2 else (30,22,16,255)
        d.ellipse((cx-r,cy-r,cx+r,cy+r),outline=c,width=max(1,int(R*0.012)))
    sh=Image.new('RGBA',(S,S),(0,0,0,0)); sd=ImageDraw.Draw(sh)
    for a0 in (200,20): sd.pieslice((cx-R*.96,cy-R*.96,cx+R*.96,cy+R*.96),a0-14,a0+14,fill=(255,255,255,30))
    im=Image.alpha_composite(im,sh); d=ImageDraw.Draw(im)
    rl=R*0.40; d.ellipse((cx-rl,cy-rl,cx+rl,cy+rl),fill=(255,159,67,255))
    rl2=R*0.37; d.ellipse((cx-rl2,cy-rl2,cx+rl2,cy+rl2),fill=(255,176,92,255))
    rh=R*0.05; d.ellipse((cx-rh,cy-rh,cx+rh,cy+rh),fill=(24,20,24,255))
    for k,h in enumerate([.10,.18,.26,.18,.10]):
        x=cx+(k-2)*R*0.075; d.rounded_rectangle((x-R*0.02,cy-R*h*0.6-R*0.12,x+R*0.02,cy+R*h*0.6-R*0.12),radius=R*0.02,fill=(60,34,12,255))
    return im
def arm(im,x0,y0,x1,y1,w):
    d=ImageDraw.Draw(im)
    d.ellipse((x0-w*2.4,y0-w*2.4,x0+w*2.4,y0+w*2.4),fill=(70,74,92,255),outline=(150,156,180,255),width=int(w*.5))
    d.ellipse((x0-w*1.1,y0-w*1.1,x0+w*1.1,y0+w*1.1),fill=(190,196,215,255))
    ex,ey=x0-(x0-x1)*0.18,y0+(y1-y0)*0.92
    d.line([(x0,y0),(ex,ey),(x1,y1)],fill=(225,228,240,255),width=int(w),joint='curve')
    d.line([(x0,y0),(ex,ey),(x1,y1)],fill=(120,126,150,255),width=int(w*.35),joint='curve')
    d.rounded_rectangle((x1-w*1.2,y1-w*0.9,x1+w*1.2,y1+w*1.4),radius=w*0.5,fill=(255,159,67,255),outline=(60,34,12,255),width=int(w*.3))
def bgfill(W,H,c0,c1,glow=None):
    im=Image.new('RGB',(W,H)); px=im.load()
    for y in range(H):
        for x in range(W):
            t=x/W*0.35+y/H*0.65; px[x,y]=tuple(int(c0[i]+(c1[i]-c0[i])*t) for i in range(3))
    if glow:
        g=Image.new('RGB',(W,H)); gd=ImageDraw.Draw(g); gx,gy,gr,gc=glow
        gd.ellipse((gx-gr,gy-gr,gx+gr,gy+gr),fill=gc); im=ImageChops.add(im,g.filter(ImageFilter.GaussianBlur(gr*0.5)))
    return im
def fit(d,t,w,s):
    while d.textlength(t,font=ImageFont.truetype(F,s))>w: s-=2
    return ImageFont.truetype(F,s)
def save_p(im,p): im.convert('RGB').quantize(256,method=Image.Quantize.MEDIANCUT,dither=Image.Dither.FLOYDSTEINBERG).save(p,optimize=True)
def shadowed(base,v,pos,blur,off,a=120):
    sh=Image.new('RGBA',v.size,(0,0,0,0)); sh.paste((0,0,0,a),(0,0),v.split()[3]); sh=sh.filter(ImageFilter.GaussianBlur(blur))
    base.alpha_composite(sh,(pos[0]+off,pos[1]+off)); base.alpha_composite(v,pos)
# icon
S=512
b=bgfill(S,S,(30,36,74),(8,10,26),glow=(S*.5,S*.45,S*.45,(70,40,10))).convert('RGBA')
shadowed(b,vinyl(S,int(S*.47),int(S*.46),int(S*.36)),(0,0),S*.015,int(S*.02))
arm(b,S*.86,S*.15,S*.60,S*.52,S*.028)
d=ImageDraw.Draw(b); f=fit(d,'PSP-Live',S*.86,int(S*.19)); d.text(((S-d.textlength('PSP-Live',font=f))/2,S*.80),'PSP-Live',font=f,fill='white')
save_p(b.resize((128,128),Image.LANCZOS),'sce_sys/icon0.png'); b.resize((128,128),Image.LANCZOS).convert('RGB').save('/tmp/icon_preview.png')
# background
W,H=1680,1000
b=bgfill(W,H,(34,40,84),(8,10,26),glow=(W*.70,H*.5,H*.55,(80,46,12))).convert('RGBA')
R=int(H*.37); cx=int(W*.70); ox=cx-H//2
shadowed(b,vinyl(H,H//2,H//2,R),(ox,0),14,18)
arm(b,cx+R*1.02,H*.13,cx+R*.62,H*.44,H*.02)
d=ImageDraw.Draw(b); f1=fit(d,'PSP-Live',W*.38,int(H*.26)); d.text((W*.07,H*.28),'PSP-Live',font=f1,fill='white')
d.text((W*.075,H*.56),'make beats on your PS Vita',font=ImageFont.truetype(F,int(H*.052)),fill=(255,176,92,255))
d.text((W*.075,H*.66),'by @skerhex',font=ImageFont.truetype(F,int(H*.04)),fill=(170,178,210,255))
b=b.resize((840,500),Image.LANCZOS); save_p(b,'sce_sys/livearea/contents/bg.png'); b.convert('RGB').save('/tmp/bg_preview.png')
# startup
W,H=840,474
s=bgfill(W,H,(34,40,84),(8,10,26),glow=(W*.2,H*.5,H*.6,(80,46,12))).convert('RGBA')
s.alpha_composite(vinyl(H,H//2,H//2,int(H*.42)),(int(W*.03),0))
d=ImageDraw.Draw(s); f=fit(d,'PSP-Live',W*.5,int(H*.3)); d.text((W*.46,H*.28),'PSP-Live',font=f,fill='white')
d.text((W*.465,H*.64),'by @skerhex',font=ImageFont.truetype(F,int(H*.085)),fill=(255,176,92,255))
s=s.resize((280,158),Image.LANCZOS); save_p(s,'sce_sys/livearea/contents/startup.png'); s.convert('RGB').save('/tmp/startup_preview.png')
