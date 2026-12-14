# builds mapdata.bin ("MPD1") from pret/pokeplatinum: events, trainers, items, hidden items, warps
import json,glob,os,re,struct,sys
R='/home/claude/pret/pokeplatinum/'
def lst(f): return [l.strip() for l in open(R+'generated/'+f) if l.strip()]
SP={n:i for i,n in enumerate(lst('species.txt'))}
IT={n:i for i,n in enumerate(lst('items.txt'))}
MV={n:i for i,n in enumerate(lst('moves.txt'))}
CLS=lst('trainer_classes.txt')
cn=json.load(open(R+'res/text/trainer_class_names.json'))['messages']
def clsname(c):
    try: return cn[CLS.index(c)]['en_US']
    except Exception: return c
loc={m['id']:m['en_US'] for m in json.load(open(R+'res/text/location_names.json'))['messages']}
def clean(t): 
    for a,b in (('’',"'"),('‘',"'"),('é','e'),('♀','(F)'),('♂','(M)'),('…','...')): t=t.replace(a,b)
    t=re.sub(r'[^\x20-\x7e]','',t); return t
# visible item scripts: label -> (item, qty)
VI={}
cur=None; it=None; q=1
for ln in open(R+'res/field/scripts/visible_items.s'):
    m=re.match(r'^(VisibleItems_\w+):',ln)
    if m: cur=m.group(1); it=None; q=1; continue
    m=re.match(r'\s+SetVar VAR_0x8008, (ITEM_\w+)',ln)
    if m and cur: it=m.group(1)
    m=re.match(r'\s+SetVar VAR_0x8009, (\d+)',ln)
    if m and cur: q=int(m.group(1)); 
    if cur and it and re.match(r'\s+GoTo VisibleItems_TryGiveItem',ln): VI[cur]=(it,q); cur=None
# hidden items: flag -> (item, qty, range)
HI={}
for m in re.finditer(r'HIDDEN_ITEM_ENTRY\((ITEM_\w+),\s*(\d+),\s*(\d+),\s*(FLAG_\w+)\)',open(R+'include/data/field/hidden_items.h').read()):
    HI[m.group(4)]=(m.group(1),int(m.group(2)),int(m.group(3)))
strs=[]; sid={}
def S(s):
    s=clean(s)
    if s not in sid: sid[s]=len(strs); strs.append(s)
    return sid[s]
def pretty(f):
    w=f.split('_'); out=[]
    for x in w:
        if re.match(r'^\d+f$|^b\d+f$',x): out.append(x.upper())
        else: out.append(x.capitalize())
    return ' '.join(out)
folders=sorted(os.path.basename(os.path.dirname(f)) for f in glob.glob(R+'res/field/maps/*/events.json'))
fidx={f:i for i,f in enumerate(folders)}
TR={}; trl=[]
def trainer(cid):
    k=cid[8:].lower()
    if k in TR: return TR[k]
    d=json.load(open(R+'res/trainers/data/%s.json'%k))
    party=[]
    for p in d['party']:
        mv=[MV.get(x,0) for x in (p.get('moves') or [])][:4]; mv+= [0]*(4-len(mv))
        party.append((SP.get(p['species'],0),min(p['level'],255),p.get('form',0) or 0,IT.get(p['item'],0) if p.get('item') else 0,mv))
    TR[k]=len(trl); trl.append((S(d['name']),S(clsname(d['class'])),1 if d['double_battle'] else 0,party)); return TR[k]
maps=[]
nmiss=0
for f in folders:
    ev=json.load(open(R+'res/field/maps/%s/events.json'%f))
    hd=json.load(open(R+'res/field/maps/%s/header.json'%f))
    trs=[];its=[];his=[];wps=[]
    for o in ev.get('object_events',[]):
        if 'clone' in o and 'trainer' not in o and 'script' not in o: continue
        t=o.get('trainer')
        if t and o.get('trainer_type')!='TRAINER_TYPE_NONE':
            trs.append((o['x'],o['z'],trainer(t['id']),t.get('sight_range',0),1 if o.get('hidden_flag','0')!='0' else 0))
        elif o.get('graphics_id')=='OBJ_EVENT_GFX_POKEBALL' and o.get('script','') in VI:
            i,qq=VI[o['script']]; its.append((o['x'],o['z'],IT.get(i,0),qq,0))
    for b in ev.get('bg_events',[]):
        h=b.get('hidden_item')
        if h and h in HI:
            i,qq,rg=HI[h]; his.append((b['x'],b['z'],IT.get(i,0),qq,rg))
        elif h: nmiss+=1
    for w in ev.get('warp_events',[]):
        d=w['dest_header_id'][11:].lower()
        if d in fidx: wps.append((w['x'],w['z'],fidx[d],0,0))
    if not(trs or its or his or wps): continue
    name=loc.get(hd.get('locationName','').split('.')[-1],'') if False else loc.get(hd.get('locationName',''),'')
    maps.append((f,S(pretty(f)),S(name),1 if hd.get('mapType')=='MAP_TYPE_OUTDOORS' else 0,trs,its,his,wps))
# remap warp dest ids to the kept list
keep={m[0]:i for i,m in enumerate(maps)}
out_maps=[]
for f,n,l,o,trs,its,his,wps in maps:
    w2=[(x,z,keep[folders[d]],a,b) for x,z,d,a,b in wps if folders[d] in keep]
    out_maps.append((n,l,o,trs,its,his,w2))
print('maps',len(out_maps),'trainers',len(trl),'hidden missing',nmiss)
body=b''
for n,l,o,trs,its,his,wps in out_maps:
    body+=struct.pack('<HHBBBBB',n,l,o,len(trs),len(its),len(his),len(wps))
    for x,z,t,s,h in trs: body+=struct.pack('<HHHBB',x,z,t,s,h)
    for x,z,i,q,r in its+his: body+=struct.pack('<HHHBB',x,z,i,q,r)
    for x,z,d,a,b in wps: body+=struct.pack('<HHHBB',x,z,d,a,b)
trb=b''
for n,c,db,party in trl:
    trb+=struct.pack('<HHBB',n,c,db,len(party))
    for sp,lv,fm,item,mv in party: trb+=struct.pack('<HBBH4H',sp,lv,fm,item,*mv)
sb=b''.join(struct.pack('<B',len(s.encode()))+s.encode() for s in [x[:255] for x in strs])
# layout: MPD1, u16 nStr, u16 nMaps, u16 nTr, u32 strBytes, u32 trBytes, strings, trainers, map offsets(u32 x nMaps), maps
offs=[];p=0
# need per-map offsets: recompute
mb=[];
for n,l,o,trs,its,his,wps in out_maps:
    b=struct.pack('<HHBBBBB',n,l,o,len(trs),len(its),len(his),len(wps))
    for x,z,t,s,h in trs: b+=struct.pack('<HHHBB',x,z,t,s,h)
    for x,z,i,q,r in its+his: b+=struct.pack('<HHHBB',x,z,i,q,r)
    for x,z,d,a,bb in wps: b+=struct.pack('<HHHBB',x,z,d,a,bb)
    offs.append(sum(len(x) for x in mb)); mb.append(b)
hdr=b'MPD1'+struct.pack('<HHHII',len(strs),len(out_maps),len(trl),len(sb),len(trb))
# trainer offsets table
troffs=[];q=0
for n,c,db,party in trl: troffs.append(q); q+=6+14*len(party)
out=hdr+sb+b''.join(struct.pack('<I',o) for o in troffs)+trb+b''.join(struct.pack('<I',o) for o in offs)+b''.join(mb)
open(sys.argv[1],'wb').write(out); print(len(out))
