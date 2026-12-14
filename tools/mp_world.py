import sys,struct,json
sys.path.insert(0,'/home/claude/work/dppt/mp'); sys.path.insert(0,'/home/claude/work/dppt/t')
from narc import narc
import nsbmd,render,numpy as np
U='/mnt/user-data/uploads/3dsapp/shared/_narc/pt/'
L=narc(U+'land_data.narc'); A=narc(U+'area_data.narc'); T=narc(U+'map_tex_set.narc'); M=narc(U+'map_matrix.narc')
def matrix(k):
    d=M[k]; w,h,hh,ha,pl=d[0],d[1],d[2],d[3],d[4]; p=5+pl
    prefix=d[5:5+pl]
    heads=None; alts=None
    if hh: heads=list(struct.unpack_from('<%dH'%(w*h),d,p)); p+=2*w*h
    if ha: alts=list(d[p:p+w*h]); p+=w*h
    land=list(struct.unpack_from('<%dH'%(w*h),d,p))
    return dict(w=w,h=h,heads=heads,alts=alts,land=land)
_texcache={}
def tex_for_area(aid):
    if aid in _texcache: return _texcache[aid]
    a=struct.unpack('<4H',A[aid]); tx=nsbmd.parse(T[a[1]])['tex']
    _texcache[aid]=(tx,{})
    return _texcache[aid]
def render_chunk(land_id,aid,S=4):
    """returns HxWx4 image for a chunk (32 tiles); tile=16 units"""
    d=L[land_id]; ah,bh,ch,eh=struct.unpack_from('<4I',d,0)
    img=np.zeros((int(32*S),int(32*S),4),np.uint8)
    if ch==0: return img
    mb=d[16+ah+bh:16+ah+bh+ch]
    r=nsbmd.parse(mb); m=r['mdl'][0]; bind=render.material_bindings(mb,m)
    tx,cache=tex_for_area(aid)
    for mi,si in m['draws']:
        tn,pn=bind.get(mi,[None,None])
        key=(tn,pn)
        if key not in cache: cache[key]=render.decode_tex(tx,tn,pn) if tn in tx['tex'] else None
        tr=nsbmd.dl_tris(m['shapes'][si]['dl'],m['posscale'])
        render.raster(img,tr,cache[key],S/16.0,-256,-256)
    return img

B=narc(U+'build_model.narc'); BT=narc(U+'areabm_texset.narc'); AB=narc(U+'area_build.narc')
_bcache={}; _btx={}
def build_tex(aid):
    a=struct.unpack('<4H',A[aid]); k=a[0]
    if k not in _btx:
        _btx[k]=(nsbmd.parse(BT[k])['tex'],{}) if len(BT[k])>16 else None
    return _btx[k]
def build_model(mid):
    if mid not in _bcache:
        try:
            r=nsbmd.parse(B[mid]); _bcache[mid]=(r['mdl'][0],B[mid])
        except Exception as e: _bcache[mid]=None
    return _bcache[mid]
def render_props(img,land_id,aid,S,ox=-256,oz=-256,dx=0,dz=0):
    d=L[land_id]; ah,bh,ch,eh=struct.unpack_from('<4I',d,0)
    if bh==0: return 0
    p=16+ah; n=bh//0x30; bt=build_tex(aid); cnt=0
    if bt is None: return 0
    tx,cache=bt
    props=[]
    for i in range(n):
        mid,px,py,pz,rx,ry,rz,sx_,sy_,sz_=struct.unpack_from('<I9i',d,p+0x30*i)
        props.append((mid,px/4096.0,py/4096.0,pz/4096.0,sx_/4096.0,sy_/4096.0,sz_/4096.0))
    alltris=[]
    for mid,px,py,pz,sx_,sy_,sz_ in props:
        bm=build_model(mid)
        if bm is None: continue
        m,raw=bm
        bind=render.material_bindings(raw,m)
        for mi,si in m['draws']:
            tn,pn=bind.get(mi,[None,None]); key=(tn,pn)
            if key not in cache: cache[key]=render.decode_tex(tx,tn,pn) if tn in tx['tex'] else None
            tr=nsbmd.dl_tris(m['shapes'][si]['dl'],m['posscale'])
            tt=[tuple((v[0]*sx_+px,v[1]*sy_+py,v[2]*sz_+pz,v[3],v[4]) for v in t) for t in tr]
            alltris.append((cache[key],tt))
    # painter: sort all tris by height across props
    flat=[(t,tex) for tex,tt in alltris for t in tt]
    flat.sort(key=lambda a:a[0][0][1]+a[0][1][1]+a[0][2][1])
    for t,tex in flat: render.raster(img,[t],tex,S/16.0,ox+dx,oz+dz)
    return len(props)
