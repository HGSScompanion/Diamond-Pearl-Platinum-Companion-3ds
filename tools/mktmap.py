import json,struct,re,os,glob,sys
sys.path.insert(0,'.')
exec(open('mkworld.py').read().split("m=world.matrix(0)")[0])
import numpy as np
from PIL import Image
T=json.load(open('/home/claude/pret/pokeplatinum/res/town_map/town_map_data.json'))
m=world.matrix(0); W=30
def pretty(f): return ' '.join(x.upper() if re.match(r'^\d+f$|^b\d+f$',x) else x.capitalize() for x in f.split('_'))
grid={}
for f in sorted(os.path.basename(os.path.dirname(x)) for x in glob.glob(R+'*/header.json')):
    hj=json.load(open(R+f+'/header.json'))
    if gid[hj['mapGroup']]!=0: continue
    Hh=hid.get('MAP_HEADER_'+f.upper()); mi=pn.get(pretty(f))
    if mi is None or Hh is None: continue
    for i,h in enumerate(m['heads']):
        if h==Hh and m['land'][i]!=0xFFFF: grid[i]=mi
def clean(t):
    for a,b in (('’',"'"),('‘',"'"),('é','e'),('…','...'),('♀','F'),('♂','M')): t=t.replace(a,b)
    return re.sub(r'[^\x20-\x7e]','',t)
def desc(k):
    for sec in ('landmarks','areas'):
        if k in T[sec]:
            d=T[sec][k]['description']['en_US']; return clean(' '.join(x.replace('\n',' ').strip() for x in d))
    return ''
strs=[]; sid={}
def S(s):
    if s not in sid: sid[s]=len(strs); strs.append(s)
    return sid[s]
cx0,cy0,gw,gh=1,6,28,23
secs=[0xFFFF]*(gw*gh); names=[0xFFFF]*(gw*gh); descs=[0xFFFF]*(gw*gh)
pseudo={}
for b in T['blocks']:
    x,z=b['x'],b['z']
    if not(cx0<=x<cx0+gw and cy0<=z<cy0+gh): print('out',x,z); continue
    k=b['landmark'] or b['area']; i=(z-cy0)*gw+(x-cx0)
    sec=grid.get(z*W+x)
    if sec is None:
        sec=pseudo.setdefault(k,0x8000+len(pseudo))
    secs[i]=sec; names[i]=S(pretty(k)); d=desc(k); descs[i]=S(d) if d else 0xFFFF
im=Image.open('/mnt/user-data/uploads/3dsapp/shared/_tm_g26.png').convert('RGB')
x0,y0,w,h=28,100,452,374
a=np.asarray(im)[y0:y0+h,x0:x0+w].astype(np.uint16)
rgb565=((a[...,0]>>3)<<11)|((a[...,1]>>2)<<5)|(a[...,2]>>3)
sb=b''.join(struct.pack('<H',len(x.encode()))+x.encode() for x in strs)
out=b'TMP1'+struct.pack('<HHHHHHHH',w,h,gw,gh,cx0,cy0,2,2)+struct.pack('<H',len(strs))+sb
out+=struct.pack('<%dH'%(gw*gh),*secs)+struct.pack('<%dH'%(gw*gh),*names)+struct.pack('<%dH'%(gw*gh),*descs)+rgb565.astype('<u2').tobytes()
open('/tmp/dppt_rom/tmap.bin','wb').write(out); print(len(out),len(strs),'pseudo',len(pseudo),'cells',sum(1 for s in secs if s!=0xFFFF))
