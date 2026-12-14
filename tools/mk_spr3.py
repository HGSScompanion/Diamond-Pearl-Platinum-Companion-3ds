# builds romfs/dexspr.bin (DSP2) from the pret/pokeplatinum sprite PNGs
import sys,struct,os
from PIL import Image
R='/home/claude/pret/pokeplatinum/res/pokemon/'
def lst(f): return [l.strip() for l in open('/home/claude/pret/pokeplatinum/generated/'+f) if l.strip()]
SP=lst('species.txt')
def pix(f):
    im=Image.open(f).convert('P') if Image.open(f).mode!='P' else Image.open(f)
    w,h=im.size; px=im.load()
    return bytes(px[x,y] for y in range(80) for x in range(80))
def pack4(p): return bytes(p[i]|(p[i+1]<<4) for i in range(0,6400,2))
def pal(f):
    L=open(f).read().split('\n'); n=int(L[2]); out=b''
    for l in L[3:3+16]:
        r,g,b=[int(x) for x in l.split()]
        out+=struct.pack('<H',(r>>3)|((g>>3)<<5)|((b>>3)<<10))
    return out
slots=[]
def have(*p): return os.path.exists(os.path.join(*p))
for sp in range(1,494):
    d=R+SP[sp][8:].lower()+'/'
    pn=pal(d+'normal.pal') if have(d,'normal.pal') else pal(d+'forms/base/normal.pal')
    ps=pal(d+'shiny.pal') if have(d,'shiny.pal') else pal(d+'forms/base/shiny.pal')
    if have(d,'male_front.png'): mf,mb=d+'male_front.png',d+'male_back.png'
    elif have(d,'forms/base/front.png'): mf,mb=d+'forms/base/front.png',d+'forms/base/back.png'
    else: mf,mb=d+'female_front.png',d+'female_back.png'
    ff=d+'female_front.png' if have(d,'female_front.png') and mf!=d+'female_front.png' else None
    fb=d+'female_back.png' if have(d,'female_back.png') else None
    if ff:
        slots.append((sp,'Male',pack4(pix(mf)),pack4(pix(mb)),pn,ps,1)); slots.append((sp,'Female',pack4(pix(ff)),pack4(pix(fb or mb)),pn,ps,1))
    else:
        slots.append((sp,'',pack4(pix(mf)),pack4(pix(mb)),pn,ps,1))
    if have(d,'forms'):
        for fm in sorted(os.listdir(d+'forms')):
            if fm=='base' or fm=='egg' or not have(d,'forms',fm,'front.png'): continue
            fd=d+'forms/'+fm+'/'
            fpn=pal(fd+'normal.pal') if have(fd,'normal.pal') else pn
            fps=pal(fd+'shiny.pal') if have(fd,'shiny.pal') else ps
            own=have(fd,'normal.pal')
            lab={'exc':'!','que':'?'}.get(fm,fm).replace('_',' ')
            lab=('Unown '+lab.upper()) if sp==201 else lab.capitalize()
            slots.append((sp,'F:'+lab,pack4(pix(fd+'front.png')),pack4(pix(fd+'back.png')),fpn,fps,1))

# ---- Diamond/Pearl set from pokegra.narc ----
sys.path.insert(0,'/home/claude/work/dppt/t')
from narc import narc; from dec import decrypt,chardata
E=narc('/mnt/user-data/uploads/3dsapp/shared/_narc/d/pokegra.narc')
def spr(i):
    raw=decrypt(chardata(E[i]),1)
    out=bytearray(3200)
    for y in range(80):
        for x in range(0,80,2):
            j0=y*160+x; a=(raw[j0>>1])  # two pixels per byte, x even
            out[y*40+x//2]=a
    return bytes(out)
def dpal(i): return bytes(E[i][0x28:0x28+32])
dp={}
for sp in range(1,494):
    b=6*sp; pn,ps=dpal(b+4),dpal(b+5)
    def sp_(i): return spr(i) if len(E[i]) else None
    ff,mf,fb,mb=sp_(b+2),sp_(b+3),sp_(b+0),sp_(b+1)
    ff=ff or mf; mf=mf or ff; fb=fb or mb; mb=mb or fb
    if ff!=mf or fb!=mb: dp[sp]=[('Male',mf,mb,pn,ps),('Female',ff,fb,pn,ps)]
    else: dp[sp]=[('',mf,mb,pn,ps)]
# group per species: Pt-only, shared, DP-only
byp={}
for t in slots: byp.setdefault(t[0],[]).append(t)
final=[]; nsh=0; npt=0; ndp=0
for sp in sorted(byp):
    pt=byp[sp]; used=[False]*len(dp.get(sp,[]))
    ptonly=[];shared=[]
    for t in pt:
        hit=-1
        if t[1].startswith('F:'): shared.append(t); continue      # forms: same set for both games
        for k,d in enumerate(dp.get(sp,[])):
            if not used[k] and d[1]==t[2] and d[2]==t[3] and d[3]==t[4] and d[4]==t[5]: hit=k;break
        if hit>=0: used[hit]=True; shared.append((t[0],t[1],t[2],t[3],t[4],t[5],3))
        else: ptonly.append((t[0],t[1],t[2],t[3],t[4],t[5],1))
    dponly=[(sp,d[0],d[1],d[2],d[3],d[4],2) for k,d in enumerate(dp.get(sp,[])) if not used[k]]
    # forms keep hs=1 -> mark shared (3)
    shared=[(t[0],t[1],t[2],t[3],t[4],t[5],3) for t in shared]
    final+=ptonly+shared+dponly; npt+=len(ptonly); nsh+=len(shared); ndp+=len(dponly)
slots=final
print('Pt-only',npt,'shared',nsh,'DP-only',ndp)
hdr=8+len(slots)*20
blob=b'';offs=[]
for sp,lab,d,bd,pn,ps,hs in slots:
    offs.append(hdr+len(blob)); blob+=d+bd+pn+ps
out=b'DSP2'+struct.pack('<HH',len(slots),0)
for (sp,lab,d,bd,pn,ps,hs),o in zip(slots,offs):
    out+=struct.pack('<HB',sp,hs)+lab.encode()[:11].ljust(11,b'\0')+struct.pack('<I',o)+b'\0\0'
assert len(out)==8+len(slots)*20
open(sys.argv[1],'wb').write(out+blob); print(len(slots),len(out+blob))
