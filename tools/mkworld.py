import struct,json,glob,os,re,sys
sys.path.insert(0,'.')
import world
import numpy as np
from PIL import Image
R='/home/claude/pret/pokeplatinum/res/field/maps/'
G=json.load(open(R+'groups.json')); gid={g['id']:i for i,g in enumerate(G)}
hdr=[l.strip() for l in open('/home/claude/pret/pokeplatinum/generated/map_headers.txt') if l.strip()]
hid={h:i for i,h in enumerate(hdr)}
b=open('/tmp/dppt_rom/mapdata.bin','rb').read()
ns,nm,nt,nsh,sl,tl,shl=struct.unpack_from('<HHHHIII',b,4)
p=24; strs=[]; e=p+sl
while p<e:
    n=struct.unpack_from('<H',b,p)[0]; strs.append(b[p+2:p+2+n].decode()); p+=2+n
sb=24+sl+shl; tbody=sb+4*nt; mo=tbody+tl; mbody=mo+4*nm
pn={}
for i in range(nm):
    o=struct.unpack_from('<I',b,mo+4*i)[0]; n,l=struct.unpack_from('<HH',b,mbody+o); pn[strs[n]]=i
def pretty(f): return ' '.join(x.upper() if re.match(r'^\d+f$|^b\d+f$',x) else x.capitalize() for x in f.split('_'))
m=world.matrix(0); W,H=m['w'],m['h']; print(W,H,m['heads'] is not None)
grid=[0xFFFF]*(W*H)
S=1; wp=W*32*S
canvas=np.zeros((H*32*S,W*32*S,4),np.float32)
cnt=0
for f in sorted(os.path.basename(os.path.dirname(x)) for x in glob.glob(R+'*/header.json')):
    hj=json.load(open(R+f+'/header.json'))
    if gid[hj['mapGroup']]!=0 or not os.path.exists('out/%s.png'%f): continue
    j=json.load(open('out/%s.json'%f)); im=np.asarray(Image.open('out/%s.png'%f).convert('RGBA')).astype(np.float32)
    h4,w4=im.shape[:2]; k=h4//j['h']
    # area downscale premultiplied
    a=im[...,3:4]/255.0; pm=np.concatenate([im[...,:3]*a,im[...,3:4]],2)
    pm=pm.reshape(j['h']*S,k//S,j['w']*S,k//S,4).mean((1,3))
    x0,y0=j['x0']*S,j['y0']*S; hh,ww=pm.shape[:2]
    dst=canvas[y0:y0+hh,x0:x0+ww]; al=pm[...,3:4]/255.0
    # source over
    dst[...,:3]=pm[...,:3]+dst[...,:3]*(1-al); dst[...,3:4]=np.maximum(dst[...,3:4],pm[...,3:4])
    cnt+=1
    Hh=hid.get('MAP_HEADER_'+f.upper())
    if f in [pretty_f for pretty_f in []]: pass
    mi=pn.get(pretty(f))
    if mi is not None and m['heads'] is not None and Hh is not None:
        for i,h in enumerate(m['heads']):
            if h==Hh and m['land'][i]!=0xFFFF: grid[i]=mi
print('pasted',cnt,'cells',sum(1 for g in grid if g!=0xFFFF))
rgb=canvas[...,:3].copy(); a=canvas[...,3:4]/255.0
bg=np.array([40,70,110],np.float32)
rgb=rgb+bg*(1-a)
rgb=np.clip(rgb,0,255).astype(np.uint8)
Image.fromarray(rgb).save('world.png')
r,g,bb=[rgb[...,i].astype(np.uint16) for i in range(3)]
rgb565=((r>>3)<<11)|((g>>2)<<5)|(bb>>3)
al=canvas[...,3]>0
ys,xs=np.where(al); cx0,cx1,cy0,cy1=xs.min()//32,xs.max()//32,ys.min()//32,ys.max()//32
gw,gh=cx1-cx0+1,cy1-cy0+1; print('bbox',cx0,cy0,gw,gh)
sub=rgb565[cy0*32:(cy1+1)*32,cx0*32:(cx1+1)*32]
g2=[grid[(cy0+y)*W+cx0+x] for y in range(gh) for x in range(gw)]
out=b'WRL1'+struct.pack('<HHHHHH',gw*32,gh*32,gw,gh,cx0,cy0)+struct.pack('<%dH'%(gw*gh),*g2)+sub.astype('<u2').tobytes()
open('/tmp/dppt_rom/world.bin','wb').write(out); print(len(out))
