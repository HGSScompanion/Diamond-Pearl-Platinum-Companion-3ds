# DPPt wild data for the Pokedex WHERE page: Platinum from pokeplatinum json, Diamond and Pearl from the pokediamond tables.
import json,os,re,struct,sys
exec(open('gen_enc.py').read().split("maps=sorted(os.listdir")[0])   # shared tables/helpers (R, SP, names, LAND..., CONDS, add())
PD='/home/claude/pret/pokediamond/'
VD,VP,VPT=1,2,4
def norm(s): return re.sub(r'[^a-z0-9]','',s.lower().replace('é','e'))
known={norm(v):v.replace('é','e') for v in names.values()}
rows={}      # loc -> list of (ver, sp, lo, hi, rate, method, tm, cond, area)
order2=[]
def addv(loc,r):
    if loc not in rows: rows[loc]=[]; order2.append(loc)
    rows[loc].append(r)
# ---- Platinum (from the decomp json) ----
for m in sorted(os.listdir(R+'res/field/maps')):
    p=R+'res/field/maps/%s/encounters.json'%m
    if not os.path.exists(p): continue
    try: d=json.load(open(p))
    except Exception: continue
    h=json.load(open(R+'res/field/maps/%s/header.json'%m))
    loc=names.get(h['locationName'].split('.')[-1],'') or names.get(h['locationName'],'')
    if not loc: continue
    loc=loc.replace('é','e')
    slug=re.sub(r'[^a-z0-9]+','_',loc.lower()).strip('_')
    a=m[len(slug):].strip('_') if m.startswith(slug) else ''
    A=area(nice(a)) if a else 0
    if d['land_rate']:
        L=d['land_encounters']
        for i,e in enumerate(L):
            s=sid(e['species'])
            if s: addv(loc,(VPT,s,e['level'],e['level'],LAND[i],0,1 if i in(2,3) else 7,0,A))
        for i,s in enumerate(d['day']):
            if sid(s): addv(loc,(VPT,sid(s),L[2+i]['level'],L[2+i]['level'],LAND[2+i],0,2,0,A))
        for i,s in enumerate(d['night']):
            if sid(s): addv(loc,(VPT,sid(s),L[2+i]['level'],L[2+i]['level'],LAND[2+i],0,4,0,A))
        for i,s in enumerate(d['swarms']):
            if sid(s): addv(loc,(VPT,sid(s),L[i]['level'],L[i]['level'],LAND[i],0,7,CI['Swarm'],A))
        for i,s in enumerate(d['radar']):
            if sid(s): sl=(4,5,10,11)[i]; addv(loc,(VPT,sid(s),L[sl]['level'],L[sl]['level'],LAND[sl],0,7,CI['Poke Radar'],A))
        for g,cn in (('ruby','Ruby'),('sapphire','Sapphire'),('emerald','Emerald'),('firered','FireRed'),('leafgreen','LeafGreen')):
            for i,s in enumerate(d[g]):
                if sid(s): addv(loc,(VPT,sid(s),L[8+i]['level'],L[8+i]['level'],LAND[8+i],0,7,CI[cn+' in GBA slot (after National Dex)'],A))
    for key,rates,meth in (('surf',SURF,1),('old_rod',OLD,2),('good_rod',GOOD,3),('super_rod',SUPER,4)):
        if d[key+'_rate']:
            for i,e in enumerate(d[key+'_encounters']):
                s=sid(e['species'])
                if s: addv(loc,(VPT,s,e['level_min'],e['level_max'],rates[i],meth,7,0,A))
# ---- Diamond / Pearl ----
src=open(PD+'arm9/src/map_header.c').read()
hdrs=[]
for m_ in re.finditer(r'\{\s*([^{}]*?)\s*\},\s*//\s*(MAP_\w+)',src):
    g=re.sub(r'ENCDATA\(NARC_d_enc_data_narc_(\d+)_bin,\s*NARC_p_enc_data_narc_(\d+)_bin\)',r'\1|\2',m_.group(1))
    f=[x.strip() for x in g.split(',')]
    if len(f)>=11: hdrs.append((f[8],f[10],m_.group(2)))
def parse(b):
    I=lambda o:struct.unpack_from('<I',b,o)[0]
    out=[]
    rate=I(0); land=[(I(4+8*i),I(8+8*i)) for i in range(12)]
    sw=[I(100+4*i) for i in range(2)]; dy=[I(108+4*i) for i in range(2)]; ni=[I(116+4*i) for i in range(2)]; rd=[I(124+4*i) for i in range(4)]
    ga={}; o=164
    for g in ('ruby','sapphire','emerald','firered','leafgreen'): ga[g]=[I(o+4*i) for i in range(2)]; o+=8
    def water(o):
        return I(o),[(b[o+4+8*i],b[o+5+8*i],I(o+8+8*i)) for i in range(5)]
    wat=[water(204+44*k) for k in range(5)]
    return rate,land,sw,dy,ni,rd,ga,wat
for ver,dn in ((VD,'d_enc_data'),(VP,'p_enc_data')):
    for bank,sec,mn in hdrs:
        if bank in('0xFFFF','0') and bank=='0xFFFF': continue
        if '|' not in bank: continue
        bi=int(bank.split('|')[0 if ver==VD else 1])
        fp=PD+'files/fielddata/encountdata/%s/narc_%04d.bin'%(dn,bi)
        if not os.path.exists(fp): continue
        nme=sec.replace('MAPSEC_','')
        loc=known.get(norm(nme)) or ' '.join(w.capitalize() for w in nme.split('_'))
        a=''
        b=open(fp,'rb').read()
        if len(b)<424: continue
        rate,land,sw,dy,ni,rd,ga,wat=parse(b)
        if rate:
            for i,(lv,s) in enumerate(land):
                if 1<=s<=493: addv(loc,(ver,s,lv,lv,LAND[i],0,1 if i in(2,3) else 7,0,0))
            for i,s in enumerate(dy):
                if 1<=s<=493: addv(loc,(ver,s,land[2+i][0],land[2+i][0],LAND[2+i],0,2,0,0))
            for i,s in enumerate(ni):
                if 1<=s<=493: addv(loc,(ver,s,land[2+i][0],land[2+i][0],LAND[2+i],0,4,0,0))
            for i,s in enumerate(sw):
                if 1<=s<=493: addv(loc,(ver,s,land[i][0],land[i][0],LAND[i],0,7,CI['Swarm'],0))
            for i,s in enumerate(rd):
                if 1<=s<=493: sl=(4,5,10,11)[i]; addv(loc,(ver,s,land[sl][0],land[sl][0],LAND[sl],0,7,CI['Poke Radar'],0))
            for g,cn in (('ruby','Ruby'),('sapphire','Sapphire'),('emerald','Emerald'),('firered','FireRed'),('leafgreen','LeafGreen')):
                for i,s in enumerate(ga[g]):
                    if 1<=s<=493: addv(loc,(ver,s,land[8+i][0],land[8+i][0],LAND[8+i],0,7,CI[cn+' in GBA slot (after National Dex)'],0))
        for k,(meth,rates) in ((0,(1,SURF)),(2,(2,OLD)),(3,(3,GOOD)),(4,(4,SUPER))):
            wr,sl=wat[k]
            if wr:
                for i,(mx,mn_,s) in enumerate(sl):
                    if 1<=s<=493: addv(loc,(ver,s,mn_,mx,rates[i],meth,7,0,0))
# ---- extras (all versions): statics, gifts, roamers, honey trees ----
STAT=[(480,50,'Acuity Cavern',12),(377,30,'Rock Peak Ruins',12),(485,50,'Stark Mountain',12),(483,70,'Spear Pillar',12),(484,70,'Spear Pillar',12),
 (379,30,'Iron Ruins',12),(378,30,'Iceberg Ruins',12),(486,1,'Snowpoint Temple',12),(482,50,'Valor Cavern',12),(479,20,'Old Chateau',12),
 (487,47,'Turnback Cave',12),(442,25,'Route 209',12),(491,50,'Newmoon Island',12),(425,15,'Valley Windworks',12),(493,80,'Hall of Origin',12),
 (481,50,'Sinnoh (roams)',9),(488,50,'Sinnoh (roams)',9),
 (387,5,'Route 201',13),(390,5,'Route 201',13),(393,5,'Route 201',13),(133,20,'Hearthome City',13),(175,1,'Eterna City',14),(447,1,'Iron Island',14)]
for sp,lv,loc,m in STAT: addv(loc,(VPT,sp,lv,lv,100,m,7,0,0))
hd=json.load(open(R+'res/field/maps/encounters_honey_tree.json'))
HR={'common':(6,[20,20,20,20,10,10]),'uncommon':(7,[20,20,20,20,10,10]),'rare':(8,[1]*6)}
for k,(m,rt) in HR.items():
    for i,s in enumerate(hd[k]):
        if sid(s): addv('Honey tree',(VD|VP|VPT,sid(s),5,15,rt[i],m,7,0,0))
# merge identical rows across versions, then rows with same key within a version
loc_out=[]; out=[]
for loc in order2:
    first=len(out); seen={}
    for ver,s,lo,hi,rate,meth,tm,cond,ar in rows[loc]:
        k=(s,meth,tm,cond,ar)
        # same slot repeating inside a version: widen levels, add rates
        kk=(ver,)+k
        if kk in seen:
            o=out[seen[kk]]; out[seen[kk]]=[o[0],min(o[1],lo),max(o[2],hi),min(100,o[3]+rate)]+o[4:]
        else: seen[kk]=len(out); out.append([s,lo,hi,rate,meth,ver,tm,cond,ar])
    # merge versions that have identical rows
    mg={}; res=[]
    for r in out[first:]:
        key=(r[0],r[1],r[2],r[3],r[4],r[6],r[7],r[8])
        if key in mg: res[mg[key]][5]|=r[5]
        else: mg[key]=len(res); res.append(r)
    del out[first:]; out.extend(res)
    loc_out.append((loc,first,len(out)-first))
def cs(s): return '"'+s.replace('\\','\\\\').replace('"','\\"')+'"'
w=['/* Generated by gen_enc2.py: Platinum (pokeplatinum) + Diamond/Pearl (pokediamond) wild data for the Pokedex WHERE page. Version bits: 1 Diamond, 2 Pearl, 4 Platinum */']
w.append('#define NUM_MAPLOC %d\n#define NUM_MAPENC %d'%(len(loc_out),len(out)))
w.append('static const char *const mapMethodName[17] = {%s};'%','.join(cs(x) for x in METH))
w.append('static const char *const mapAreaName[%d] = {%s};'%(len(areas),','.join(cs(x) for x in areas)))
w.append('static const char *const mapCondName[%d] = {%s};'%(len(CONDS),','.join(cs(x) for x in CONDS)))
w.append('static const MapLoc mapLoc[NUM_MAPLOC] = {\n'+',\n'.join('  {%s,0,0,0,0,%d,%d}'%(cs(n),f,c) for n,f,c in loc_out if c)+'\n};')
# drop empty locations
loc_out=[x for x in loc_out if x[2]]
w[-1]='static const MapLoc mapLoc[NUM_MAPLOC] = {\n'+',\n'.join('  {%s,0,0,0,0,%d,%d}'%(cs(n),f,c) for n,f,c in loc_out)+'\n};'
w[1]='#define NUM_MAPLOC %d\n#define NUM_MAPENC %d'%(len(loc_out),len(out))
w.append('static const MapEnc mapEnc[NUM_MAPENC] = {\n'+',\n'.join('  {%d,%d,%d,%d,%d,%d,%d,%d}'%(r[0],r[1],r[2],r[3],r[4],r[5]|(r[6]<<3),r[7],r[8]) for r in out)+'\n};')
open(sys.argv[1],'w').write('\n'.join(w)+'\n')
print(len(loc_out),len(out),len(hdrs))
