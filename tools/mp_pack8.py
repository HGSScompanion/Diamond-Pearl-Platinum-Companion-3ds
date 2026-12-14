import sys,os,json,struct,random
from PIL import Image
import numpy as np
os.chdir('/home/claude/work/dppt/mp')
folders=open('/tmp/mapfolders.txt').read().split('\n')
# global palette from a sample
random.seed(1)
tiles=[]
for f in folders:
    p='out8/%s.png'%f
    if not os.path.exists(p): continue
    im=np.array(Image.open(p).convert('RGBA'))
    px=im[im[...,3]>=128][:,:3]
    if len(px): tiles.append(px[np.random.RandomState(len(tiles)).choice(len(px),min(len(px),4000),replace=False)])
samp=np.concatenate(tiles).astype(np.uint8)
n=len(samp); side=int(n**0.5)+1
canvas=np.zeros((side,side,3),np.uint8); canvas.reshape(-1,3)[:n]=samp
qi=Image.fromarray(canvas).quantize(255,method=Image.MEDIANCUT,dither=Image.NONE)
pal=qi.getpalette()[:255*3]
palimg=Image.new('P',(1,1)); palimg.putpalette(pal+[0]*(768-len(pal)))
pal_arr=np.array(pal).reshape(-1,3).astype(int)
def rle(b):
    out=bytearray(); i=0; n=len(b)
    while i<n:
        j=i
        while j<n and j-i<130 and b[j]==b[i]: j+=1
        if j-i>=3: out+=bytes([128+(j-i-3)])+bytes([b[i]]); i=j
        else:
            k=i; 
            while k<n and k-i<128:
                if k+2<n and b[k]==b[k+1]==b[k+2]: break
                k+=1
            if k==i: k=i+1
            out+=bytes([k-i-1])+bytes(b[i:k]); i=k
    return bytes(out)
data=b''; ent=[]
for f in folders:
    p='out8/%s.png'%f
    if not os.path.exists(p): ent.append((0,0,0,0,0,0)); continue
    im=Image.open(p).convert('RGBA'); a=np.array(im)
    rgb=a[...,:3].astype(int)
    # nearest palette index via chunked distance
    flat=rgb.reshape(-1,3)
    uq,inv=np.unique(flat,axis=0,return_inverse=True)
    d=((uq[:,None,:]-pal_arr[None,:,:])**2).sum(2); uidx=(d.argmin(1)+1).astype(np.uint8)
    idx=uidx[inv.reshape(-1)]
    idx[a[...,3].reshape(-1)<128]=0
    meta=json.load(open('out8/%s.json'%f))
    z=rle(idx.tobytes())
    ent.append((len(data),len(z),im.width,im.height,meta['x0'],meta['y0']|(0x8000 if meta.get('S',8)==4 else 0))); data+=z
hdr=b'MPI1'+struct.pack('<HH',len(folders),8)
palb=bytes([0,0,0])+bytes(pal)+bytes(3*(255-len(pal)//3))
table=b''.join(struct.pack('<IIHHHH',*e) for e in ent)
out=hdr+palb[:768]+table
base=len(out)
open('/tmp/mapimg8.bin','wb').write(out+data); print(len(out)+len(data),'bytes',len(folders))
