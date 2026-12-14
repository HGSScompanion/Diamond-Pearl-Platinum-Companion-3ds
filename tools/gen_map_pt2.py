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

TXT={}
for f in glob.glob(R+'res/text/*.json'):
    try: d=json.load(open(f))
    except Exception: continue
    for m in d.get('messages',[]) if isinstance(d,dict) else []:
        t=m.get('en_US')
        if t is None: continue
        if isinstance(t,list): t=''.join(t)
        TXT[m['id']]=t
def msgtext(t):
    t=t.replace('\r',' / ').replace('\x0c',' / ').replace('\n',' ').replace('\x0b',' ')
    t=re.sub(r'\{[^}]*\}','[..]',t)
    t=re.sub(r'\s+',' ',t).strip(' /')
    return clean(t)
MART={}; SPEC=[]
mi=open(R+'include/data/mart_items.h').read()
def arr(name):
    m=re.search(r'const u16 %s\[\] = \{(.*?)\};'%name,mi,re.S)
    return [IT.get(x.strip(),0) for x in m.group(1).split(',') if x.strip().startswith('ITEM_')] if m else []
sid=lst('mart_specialties_id.txt')
tab=re.search(r'PokeMartSpecialties\[\] = \{(.*?)\};',mi,re.S).group(1)
SPECL={}
for m in re.finditer(r'\[(MART_SPECIALTIES_ID_\w+)\]\s*=\s*(\w+)',tab): SPECL[m.group(1)]=arr(m.group(2))
COMMON=[(IT[m.group(1)],int(m.group(2),16)) for m in re.finditer(r'\{ (ITEM_\w+), (0x\w+) \}',mi.split('PokeMartCommonItems')[1].split('};')[0])]
SHOPS=[('Poke Mart',[(i,b) for i,b in COMMON])]   # shop 0 = common stock (item, badges needed)
SHOPID={}
def shop_for(kind,arg):
    k=(kind,arg)
    if k in SHOPID: return SHOPID[k]
    if kind=='common': SHOPID[k]=0; return 0
    items=SPECL.get(arg,[])
    SHOPID[k]=len(SHOPS); SHOPS.append((arg[19:].replace('_',' ').title(),[(i,0) for i in items])); return SHOPID[k]
def gfxname(g):
    g=g.replace('OBJ_EVENT_GFX_','').replace('_',' ').title()
    return g
def parse_scripts(path):
    labs={};cur=None
    if not os.path.exists(path): return labs
    for ln in open(path).read().split('\n'):
        m=re.match(r'^(\w+):',ln)
        if m: cur=m.group(1);labs[cur]=[];continue
        if cur and ln.startswith((' ','\t')) and ln.strip(): labs[cur].append(ln.strip())
    return labs
def analyze(labs,start):
    res={'msgs':[],'items':[],'mons':[],'tr':[],'shop':None,'static':None}
    seen=set(); stack=[start]; n=0; v4=None
    def walk(l):
        nonlocal n,v4
        if l in seen or l not in labs or n>80: return
        seen.add(l); n+=1
        for ln in labs[l]:
            p=ln.replace(',',' ').split()
            c=p[0]; a=p[1:]
            if c in('Message','NPCMessage','EventMessage','MessageVar') and a and a[0] in TXT and a[0] not in res['msgs']: res['msgs'].append(a[0])
            elif c=='SetVar' and len(a)>=2 and a[0]=='VAR_0x8004' and a[1] in IT: v4=a[1]
            elif c=='SetVar' and len(a)>=2 and a[0]=='VAR_0x8005' and a[1].isdigit() and v4:
                if (v4,int(a[1])) not in res['items']: res['items'].append((v4,int(a[1])))
            elif c=='AddItem' and a and a[0] in IT:
                if (a[0],1) not in res['items']: res['items'].append((a[0],1))
            elif c=='GivePokemon' and a and a[0] in SP: res['mons'].append((a[0],int(a[1]) if a[1].isdigit() else 0))
            elif c in('StartLegendaryBattle','StartWildBattle') and a and a[0] in SP: res['static']=(a[0],int(a[1]) if a[1].isdigit() else 0)
            elif c=='StartTrainerBattle':
                for x in a:
                    if x.startswith('TRAINER_') and x not in res['tr']: res['tr'].append(x)
            elif c.startswith('PokeMartCommon'): res['shop']=('common',None)
            elif c.startswith('PokeMartSpecialties') and a and a[0].startswith('MART_SPECIALTIES_ID_'): res['shop']=('spec',a[0])
            for x in a:
                if x in labs and (c.startswith(('GoTo','Call')) or c in('GoTo','Call')) and c!='CallCommonScript': walk(x)
    walk(start); return res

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
BER=[]
for _m in re.finditer(r'\.berryItemID = (ITEM_\w+), \.yield = (\d+)',open(R+'include/data/berry_init.h').read()): BER.append((_m.group(1),int(_m.group(2))))
import re as _re
TIDS=open(R+'generated/trainers.txt').read().split()
DPT=json.load(open('/home/claude/pret/pokediamond/files/poketool/trainer/trdata.json'))['trdata']
def dpparty(cid,name):
    try: i=TIDS.index(cid)
    except ValueError: return []
    if i==0 or i>=len(DPT): return []
    t=DPT[i]
    if _re.sub(r'^\{TRNAME\}','',t['name'])!=name: return []
    out=[]
    for p in t['party']:
        mv=[MV.get(x,0) for x in (p.get('moves') or [])][:4]; mv+=[0]*(4-len(mv))
        it=p.get('item'); out.append((SP.get(p['species'],0),min(p['level'],255),0,IT.get(it,0) if it and it not in('ITEM_NONE',) else 0,mv))
    return out
def trainer(cid):
    k=cid[8:].lower()
    if k in TR: return TR[k]
    d=json.load(open(R+'res/trainers/data/%s.json'%k))
    party=[]
    for p in d['party']:
        mv=[MV.get(x,0) for x in (p.get('moves') or [])][:4]; mv+= [0]*(4-len(mv))
        party.append((SP.get(p['species'],0),min(p['level'],255),p.get('form',0) or 0,IT.get(p['item'],0) if p.get('item') else 0,mv))
    TR[k]=len(trl); trl.append((S(d['name']),S(clsname(d['class'])),1 if d['double_battle'] else 0,party,dpparty(cid,d['name']))); return TR[k]
maps=[]
nmiss=0
LABS={}; EVC={}
for f in folders:
    ev=json.load(open(R+'res/field/maps/%s/events.json'%f))
    hd=json.load(open(R+'res/field/maps/%s/header.json'%f))
    trs=[];its=[];his=[];wps=[];ppl=[]
    labs=LABS.setdefault(f,parse_scripts(R+'res/field/maps/%s/scripts.s'%f))
    for o in ev.get('object_events',[]):
        if 'clone' in o and 'trainer' not in o and 'script' not in o: continue
        t=o.get('trainer')
        if t and o.get('trainer_type')!='TRAINER_TYPE_NONE':
            trs.append((o['x'],o['z'],trainer(t['id']),t.get('sight_range',0),1 if o.get('hidden_flag','0')!='0' else 0))
        elif 'berry_tree' in o and o['berry_tree']<len(BER):
            bi,by=BER[o['berry_tree']]; its.append((o['x'],o['z'],IT.get(bi,0),by,1))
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
    def person(x,z,gfx,script,labs_):
        r=analyze(labs_,script) if script in labs_ else None
        if not r: return
        flags=0; item=0; qty=0; sh=0; sp=0; lv=0; tid=0xFFFF
        if r['items']: flags|=1; item=IT.get(r['items'][0][0],0); qty=r['items'][0][1]
        if r['mons']: flags|=2; sp=SP.get(r['mons'][0][0],0); lv=r['mons'][0][1]
        elif r['static']: flags|=4; sp=SP.get(r['static'][0],0); lv=r['static'][1]
        if r['shop']: flags|=8; sh=shop_for(*r['shop'])+1
        for tname in r['tr']:
            k=tname[8:].lower()
            if os.path.exists(R+'res/trainers/data/%s.json'%k): tid=trainer(tname); flags|=16; break
        msgs=[S(msgtext(TXT[m])) for m in r['msgs'][:3]]
        if not (msgs or flags): return
        ppl.append((x,z,S(gfx),flags,msgs,item,qty,sh,sp,lv,tid))
    for o in ev.get('object_events',[]):
        if o.get('trainer_type') not in (None,'TRAINER_TYPE_NONE') and o.get('trainer'): continue
        if o.get('graphics_id')=='OBJ_EVENT_GFX_POKEBALL' and o.get('script','') in VI: continue
        sc=o.get('script'); lb=labs
        if 'clone' in o:
            cf=o['clone']['map'][11:].lower()
            if cf not in fidx: continue
            cev=EVC.setdefault(cf,json.load(open(R+'res/field/maps/%s/events.json'%cf)))
            tgt=[q for q in cev.get('object_events',[]) if q.get('id')==o['clone']['id']]
            if not tgt: continue
            sc=tgt[0].get('script'); lb=LABS.setdefault(cf,parse_scripts(R+'res/field/maps/%s/scripts.s'%cf))
        if sc: person(o['x'],o['z'],gfxname(o.get('graphics_id','')),sc,lb)
    for b in ev.get('bg_events',[]):
        if b.get('script'): person(b['x'],b['z'],'Sign / object',b['script'],labs)
    if not(trs or its or his or wps or ppl): continue
    name=loc.get(hd.get('locationName','').split('.')[-1],'') if False else loc.get(hd.get('locationName',''),'')
    maps.append((f,S(pretty(f)),S(name),1 if hd.get('mapType')=='MAP_TYPE_OUTDOORS' else 0,trs,its,his,wps,ppl))
# remap warp dest ids to the kept list
keep={m[0]:i for i,m in enumerate(maps)}
out_maps=[]
for f,n,l,o,trs,its,his,wps,ppl in maps:
    w2=[(x,z,keep[folders[d]],a,b) for x,z,d,a,b in wps if folders[d] in keep]
    out_maps.append((n,l,o,trs,its,his,w2,ppl))
print('maps',len(out_maps),'trainers',len(trl),'hidden missing',nmiss)
trb=b''
for n,c,db,party,dpp in trl:
    trb+=struct.pack('<HHBB',n,c,db,len(party))
    for sp,lv,fm,item,mv in party: trb+=struct.pack('<HBBH4H',sp,lv,fm,item,*mv)
    trb+=struct.pack('<B',len(dpp))
    for sp,lv,fm,item,mv in dpp: trb+=struct.pack('<HBBH4H',sp,lv,fm,item,*mv)
shopnames=[S(n) for n,_ in SHOPS]
sb=b''.join(struct.pack('<H',len(x.encode()))+x.encode() for x in strs)
shb=b''
for (name,items),ni in zip(SHOPS,shopnames):
    shb+=struct.pack('<HB',ni,len(items))+b''.join(struct.pack('<HB',i,b) for i,b in items)
mb=[];offs=[];q=0
for n,l,o,trs,its,his,wps,ppl in out_maps:
    b=struct.pack('<HHBBBBBH',n,l,o,len(trs),len(its),len(his),len(wps),len(ppl))
    for x,z,t,sg,h in trs: b+=struct.pack('<HHHBB',x,z,t,sg,h)
    for x,z,i,qq,r in its+his: b+=struct.pack('<HHHBB',x,z,i,qq,r)
    for x,z,d,a,bb in wps: b+=struct.pack('<HHHBB',x,z,d,a,bb)
    for x,z,g,fl,msgs,item,qty,sh,sp,lv,tid in ppl:
        m3=(msgs+[0xFFFF]*3)[:3]
        b+=struct.pack('<HHHBB3HHBBHBBH',x,z,g,fl,len(msgs),*m3,item,qty,sh,sp,lv,0,tid)
    offs.append(q); q+=len(b); mb.append(b)
troffs=[];q=0
for n,c,db,party,dpp in trl: troffs.append(q); q+=7+14*(len(party)+len(dpp))
hdr=b'MPD1'+struct.pack('<HHHHIII',len(strs),len(out_maps),len(trl),len(SHOPS),len(sb),len(trb),len(shb))
out=hdr+sb+shb+b''.join(struct.pack('<I',o) for o in troffs)+trb+b''.join(struct.pack('<I',o) for o in offs)+b''.join(mb)
open(sys.argv[1],'wb').write(out); print(len(out),'strings',len(strs),'shops',len(SHOPS))
