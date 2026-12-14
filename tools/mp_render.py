import struct,sys
import numpy as np
import nsbmd
from nsbmd import u16,u32
def pal_colors(raw,base,n):
    return [nsbmd.rgb555(u16(raw,base+2*i)) for i in range(n)]
def decode_tex(tx,name,palname):
    t=tx['tex'][name]; raw=tx['raw']; fmt=t['fmt']; w,h=t['w'],t['h']; param=t['param']
    pb=tx['pal_data']+tx['pal'].get(palname,0) if palname is not None else None
    out=np.zeros((h,w,4),np.uint8)
    c0t=(param>>29)&1
    if fmt==5:
        base=tx['c_data']+t['off']; idxb=tx['c_idx']+t['off']//2
        pbase=tx['pal_data']+tx['pal'].get(palname,0)
        for by in range(h//4):
            for bx in range(w//4):
                blk=struct.unpack_from('<I',raw,base+4*(by*(w//4)+bx))[0]
                pi=u16(raw,idxb+2*(by*(w//4)+bx)); off=(pi&0x3FFF)*4; mode=pi>>14
                c=[nsbmd.rgb555(u16(raw,pbase+off+2*k)) for k in range(4 if mode>=2 else 2)]
                if mode==0: cols=[c[0],c[1],None,None] ; cols=[c[0],c[1],None,None]
                # build palette for mode
                if mode==0: P=[c[0],c[1],None,None]  # idx2 not available in mode0? (needs 3 colours)
                c3=[nsbmd.rgb555(u16(raw,pbase+off+2*k)) for k in range(4)]
                if mode==0: P=[c3[0],c3[1],c3[2],None]
                elif mode==1: P=[c3[0],c3[1],tuple((a+b)//2 for a,b in zip(c3[0],c3[1])),None]
                elif mode==2: P=c3
                else: P=[c3[0],c3[1],tuple((5*a+3*b)//8 for a,b in zip(c3[0],c3[1])),tuple((3*a+5*b)//8 for a,b in zip(c3[0],c3[1]))]
                for ty in range(4):
                    for tx_ in range(4):
                        v=(blk>>(2*(ty*4+tx_)))&3
                        col=P[v]
                        if col is not None: out[by*4+ty,bx*4+tx_]=(*col,255)
        return out
    data=raw[tx['texdata']+t['off']:]
    if fmt==7:
        for y in range(h):
            for x in range(w):
                c=u16(data,2*(y*w+x)); r,g,b=nsbmd.rgb555(c); out[y,x]=(r,g,b,255 if c&0x8000 else 0)
        return out
    ncol={1:32,2:4,3:16,4:256,6:8}[fmt]
    P=pal_colors(raw,pb,ncol)
    for y in range(h):
        for x in range(w):
            i=y*w+x
            if fmt==1: b=data[i]; idx=b&31; a=(b>>5)*255//7
            elif fmt==6: b=data[i]; idx=b&7; a=(b>>3)*255//31
            elif fmt==2: idx=(data[i//4]>>(2*(i%4)))&3; a=255
            elif fmt==3: idx=(data[i//2]>>(4*(i%2)))&15; a=255
            else: idx=data[i]; a=255
            if fmt in(2,3,4) and idx==0 and c0t: a=0
            out[y,x]=(*P[idx],a)
    return out
def mat_tex(m):
    """material index -> (texname, palname)"""
    d=None
    return None
def material_bindings(d,m):
    """parse binding lists: returns dict mat idx -> (tex,pal)"""
    res={}
    mat=m['matoff']
    for nm,off,cnt,first in m['texbind']:
        for k in range(cnt):
            mi=d[off+k]; res.setdefault(mi,[None,None])[0]=nm
    for nm,off,cnt,first in m['palbind']:
        for k in range(cnt):
            mi=d[off+k]; res.setdefault(mi,[None,None])[1]=nm
    return res
def raster(img,tris,tex,S,ox,oz,wrap=True):
    """img: HxWx4 uint8 canvas; tris list of (v0,v1,v2); tex: HxWx4 array or None"""
    H,W=img.shape[:2]
    th,tw=(tex.shape[:2] if tex is not None else (1,1))
    for tri in sorted(tris,key=lambda t:(t[0][1]+t[1][1]+t[2][1])):
        P=[((v[0]-ox)*S,(v[2]-oz)*S) for v in tri]
        xs=[p[0] for p in P]; ys=[p[1] for p in P]
        x0=max(int(np.floor(min(xs))),0); x1=min(int(np.ceil(max(xs))),W-1)
        y0=max(int(np.floor(min(ys))),0); y1=min(int(np.ceil(max(ys))),H-1)
        if x1<x0 or y1<y0: continue
        (ax,ay),(bx,by),(cx,cy)=P
        den=(by-cy)*(ax-cx)+(cx-bx)*(ay-cy)
        if abs(den)<1e-9: continue
        gx,gy=np.meshgrid(np.arange(x0,x1+1)+0.5,np.arange(y0,y1+1)+0.5)
        l1=((by-cy)*(gx-cx)+(cx-bx)*(gy-cy))/den
        l2=((cy-ay)*(gx-cx)+(ax-cx)*(gy-cy))/den
        l3=1-l1-l2
        eps=-0.02
        mk=(l1>=eps)&(l2>=eps)&(l3>=eps)
        if not mk.any(): continue
        if tex is None:
            img[y0:y1+1,x0:x1+1][mk]=(128,128,128,255); continue
        s=l1*tri[0][3]+l2*tri[1][3]+l3*tri[2][3]; t=l1*tri[0][4]+l2*tri[1][4]+l3*tri[2][4]
        u=np.mod(np.floor(s).astype(int),tw); v=np.mod(np.floor(t).astype(int),th)
        col=tex[v,u]
        ok=mk&(col[...,3]>=128)
        sub=img[y0:y1+1,x0:x1+1]
        sub[ok]=col[ok]
