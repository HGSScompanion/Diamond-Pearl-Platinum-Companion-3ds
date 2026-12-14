import sys,os,glob,json,time
sys.path.insert(0,'/home/claude/work/dppt/mp')
import world,runmap
from PIL import Image
R='/home/claude/pret/pokeplatinum/res/field/maps/'
G=json.load(open(R+'groups.json')); gid={g['id']:i for i,g in enumerate(G)}
hdr=[l.strip() for l in open('/home/claude/pret/pokeplatinum/generated/map_headers.txt') if l.strip()]
hid={h:i for i,h in enumerate(hdr)}
folders=sorted(os.path.basename(os.path.dirname(f)) for f in glob.glob(R+'*/events.json'))
part,nparts=int(sys.argv[1]),int(sys.argv[2])
S0=8; meta={}
for n,f in enumerate(folders):
    if n%nparts!=part or f in('everywhere','underground'): continue
    if os.path.exists('out8/%s.png'%f): continue
    hj=json.load(open(R+f+'/header.json')); g=gid[hj['mapGroup']]
    m=world.matrix(g); H=hid['MAP_HEADER_'+f.upper()]
    if m['heads'] is not None: cells=[(i%m['w'],i//m['w']) for i,h in enumerate(m['heads']) if h==H]
    else: cells=[(i%m['w'],i//m['w']) for i,l in enumerate(m['land']) if l!=0xFFFF]
    cells=[c for c in cells if m['land'][c[1]*m['w']+c[0]]!=0xFFFF]
    if not cells: continue
    aid=int(hj['areaData'].split('_')[-1])
    t=time.time()
    try:
        wcnt=max(c[0] for c in cells)-min(c[0] for c in cells)+1; hcnt=max(c[1] for c in cells)-min(c[1] for c in cells)+1
        S=8 if max(wcnt,hcnt)*32*8<=1024 else 4
        out,(x0,y0)=runmap.render_region(m,cells,aid,S,0)
        # blank chunks not in this header
        Image.fromarray(out).save('out8/%s.png'%f)
        json.dump(dict(x0=x0*32,y0=y0*32,w=out.shape[1]//S,h=out.shape[0]//S,S=S),open('out8/%s.json'%f,'w'))
        print(f,len(cells),round(time.time()-t,1),flush=True)
    except Exception as e:
        print('ERR',f,repr(e),flush=True)
