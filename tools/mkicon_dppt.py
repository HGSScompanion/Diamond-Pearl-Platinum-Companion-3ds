# original artwork: a diamond gem and a pearl on a Sinnoh blue/pink background (no game art)
from PIL import Image, ImageDraw, ImageFont, ImageFilter
import sys
def bgrad(w,h,c1,c2):
    im=Image.new('RGB',(w,h)); px=im.load()
    for y in range(h):
        for x in range(w):
            t=(x/w*0.5+y/h*0.5); px[x,y]=tuple(int(c1[i]+(c2[i]-c1[i])*t) for i in range(3))
    return im
def gem(d,cx,cy,r,base):
    pts=[(cx,cy-r),(cx+r*0.8,cy-r*0.2),(cx,cy+r),(cx-r*0.8,cy-r*0.2)]
    d.polygon(pts,fill=base)
    d.polygon([(cx,cy-r),(cx+r*0.8,cy-r*0.2),(cx,cy-r*0.2)],fill=tuple(min(255,int(c*1.25)) for c in base))
    d.polygon([(cx,cy-r),(cx-r*0.8,cy-r*0.2),(cx,cy-r*0.2)],fill=tuple(min(255,int(c*1.12)) for c in base))
    d.polygon([(cx,cy+r),(cx+r*0.8,cy-r*0.2),(cx,cy-r*0.2)],fill=tuple(int(c*0.8) for c in base))
    d.polygon([(cx,cy+r),(cx-r*0.8,cy-r*0.2),(cx,cy-r*0.2)],fill=tuple(int(c*0.95) for c in base))
    d.line(pts+[pts[0]],fill=(235,245,255),width=max(1,int(r/14)))
def pearl(d,cx,cy,r):
    d.ellipse([cx-r,cy-r,cx+r,cy+r],fill=(240,225,235))
    d.ellipse([cx-r*0.85,cy-r*0.85,cx+r*0.6,cy+r*0.6],fill=(252,243,248))
    d.ellipse([cx-r*0.6,cy-r*0.7,cx-r*0.1,cy-r*0.25],fill=(255,255,255))
    d.ellipse([cx-r,cy-r,cx+r,cy+r],outline=(205,170,195),width=max(1,int(r/12)))
def rounded(im,rad):
    m=Image.new('L',im.size,0); ImageDraw.Draw(m).rounded_rectangle([0,0,im.size[0]-1,im.size[1]-1],rad,fill=255)
    out=Image.new('RGBA',im.size,(0,0,0,0)); out.paste(im,(0,0),m); return out
S=8
# icon 48x48
w=48*S; im=bgrad(w,w,(32,60,140),(120,60,150)); d=ImageDraw.Draw(im)
gem(d,15*S,22*S,13*S,(70,150,235)); pearl(d,33*S,25*S,10*S)
f=ImageFont.truetype('/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf',9*S)
tw=d.textlength('DPPt',font=f); d.text(((w-tw)/2,36*S),'DPPt',font=f,fill=(255,255,255))
rounded(im,7*S).resize((48,48),Image.LANCZOS).save('icon.png')
# banner 256x128
W,H=256*S,128*S; b=bgrad(W,H,(28,48,120),(110,56,140)); d=ImageDraw.Draw(b)
d.rectangle([0,0,W,24*S],fill=(190,40,60))
f1=ImageFont.truetype('/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf',14*S)
d.text((8*S,4*S),'DPPtCompanion',font=f1,fill=(255,255,255))
gem(d,50*S,76*S,30*S,(70,150,235)); pearl(d,98*S,86*S,22*S)
f2=ImageFont.truetype('/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf',13*S)
f3=ImageFont.truetype('/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf',10*S)
for i,(t,c) in enumerate([('Pokedex',(255,220,90)),('Maps & guide',(255,255,255)),('Save info & tools',(120,235,170))]):
    d.text((140*S,38*S+i*20*S),t,font=f2 if i<2 else f3,fill=c)
d.text((140*S,104*S),'Sinnoh companion',font=f3,fill=(200,205,225))
b.resize((256,128),Image.LANCZOS).save('banner.png')
