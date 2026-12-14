# builds source/dppt_data.h (wild encounter tables for the Pokedex WHERE page) from the pret/pokeplatinum decomp
import json,os,re,sys
R='/home/claude/pret/pokeplatinum/'
SP=[l.strip() for l in open(R+'generated/species.txt') if l.strip()]
names={m['id']:m['en_US'] for m in json.load(open(R+'res/text/location_names.json'))['messages']}
LAND=[20,20,10,10,10,10,5,5,4,4,1,1]
SURF=[60,30,5,4,1]; OLD=[60,30,5,4,1]; GOOD=[40,40,15,4,1]; SUPER=[40,40,15,4,1]
CONDS=['','Swarm','Poke Radar','Ruby in GBA slot (after National Dex)','Sapphire in GBA slot (after National Dex)','Emerald in GBA slot (after National Dex)','FireRed in GBA slot (after National Dex)','LeafGreen in GBA slot (after National Dex)','Friday','Fullmoon','Trophy Garden daily','Great Marsh daily','After National Dex','Hit by Honey','Munchlax tree']
CI={c:i for i,c in enumerate(CONDS)}
METH=['Grass / cave','Surfing','Old Rod','Good Rod','Super Rod','Rock Smash','Honey tree (common)','Honey tree (rare)','Honey tree (Munchlax)','Roaming','','','Static','Gift','Gift egg','Trade','Event']
areas=['']; AI={'':0}
def area(a):
    if a not in AI: AI[a]=len(areas); areas.append(a)
    return AI[a]
def sid(s):
    if s in ('SPECIES_NONE',None): return 0
    return SP.index(s) if s in SP and SP.index(s)<=493 else 0
locs={}   # location name -> list of enc rows (sp,lo,hi,rate,method,vt,cond,area)
order=[]
def add(loc,row):
    if loc not in locs: locs[loc]=[]; order.append(loc)
    locs[loc].append(row)
def nice(s): return ' '.join(w.upper() if re.match(r'^b?\d+f$',w) else w.capitalize() for w in s.split('_'))
maps=sorted(os.listdir(R+'res/field/maps'))
for m in maps:
    p=R+'res/field/maps/%s/encounters.json'%m
    if not os.path.exists(p): continue
    try: d=json.load(open(p))
    except Exception: continue
    h=json.load(open(R+'res/field/maps/%s/header.json'%m))
    loc=names.get(h['locationName'].split('.')[-1], None) or names.get(h['locationName'],'')
    if not loc: continue
    loc=loc.replace('\u00e9','e')
    # area: map folder name minus the location slug
    slug=re.sub(r'[^a-z0-9]+','_',loc.lower()).strip('_')
    a=m[len(slug):].strip('_') if m.startswith(slug) else ''
    A=area(nice(a)) if a else 0
    rows=[]
    if d['land_rate']:
        L=d['land_encounters']
        for i,e in enumerate(L):
            s=sid(e['species']);
            if not s: continue
            tm=1 if i in(2,3) else 7
            rows.append((s,e['level'],e['level'],LAND[i],0,3|(tm<<2),0,A))
        for i,s in enumerate(d['day']):
            if sid(s): rows.append((sid(s),L[2+i]['level'],L[2+i]['level'],LAND[2+i],0,3|(2<<2),0,A))
        for i,s in enumerate(d['night']):
            if sid(s): rows.append((sid(s),L[2+i]['level'],L[2+i]['level'],LAND[2+i],0,3|(4<<2),0,A))
        for i,s in enumerate(d['swarms']):
            if sid(s): rows.append((sid(s),L[i]['level'],L[i]['level'],LAND[i],0,3|(7<<2),CI['Swarm'],A))
        for i,s in enumerate(d['radar']):
            if sid(s): sl=(4,5,10,11)[i]; rows.append((sid(s),L[sl]['level'],L[sl]['level'],LAND[sl],0,3|(7<<2),CI['Poke Radar'],A))
        for g,cn in (('ruby','Ruby'),('sapphire','Sapphire'),('emerald','Emerald'),('firered','FireRed'),('leafgreen','LeafGreen')):
            for i,s in enumerate(d[g]):
                if sid(s): rows.append((sid(s),L[8+i]['level'],L[8+i]['level'],LAND[8+i],0,3|(7<<2),CI[cn+' in GBA slot (after National Dex)'],A))
    for key,rates,meth in (('surf',SURF,1),('old_rod',OLD,2),('good_rod',GOOD,3),('super_rod',SUPER,4)):
        if d[key+'_rate']:
            for i,e in enumerate(d[key+'_encounters']):
                s=sid(e['species'])
                if s: rows.append((s,e['level_min'],e['level_max'],rates[i],meth,3|(7<<2),0,A))
    for r in rows: add(loc,r)

STAT=[(480,50,'Acuity Cavern',12),(377,30,'Rock Peak Ruins',12),(485,50,'Stark Mountain',12),(483,70,'Spear Pillar',12),(484,70,'Spear Pillar',12),
 (379,30,'Iron Ruins',12),(378,30,'Iceberg Ruins',12),(486,1,'Snowpoint Temple',12),(482,50,'Valor Cavern',12),(479,20,'Old Chateau',12),
 (487,47,'Turnback Cave',12),(442,25,'Route 209',12),(491,50,'Newmoon Island',12),(425,15,'Valley Windworks',12),(493,80,'Hall of Origin',12),
 (481,50,'Sinnoh (roams)',9),(488,50,'Sinnoh (roams)',9),
 (387,5,'Route 201',13),(390,5,'Route 201',13),(393,5,'Route 201',13),(133,20,'Hearthome City',13),(175,1,'Eterna City',14),(447,1,'Iron Island',14)]
for sp,lv,loc,m in STAT:
    add(loc,(sp,lv,lv,100,m,3|(7<<2),0,0))
# honey trees
p=R+'res/field/maps/encounters_honey_tree.json'
if os.path.exists(p):
    try:
        d=json.load(open(p)); print('honey keys',list(d.keys())[:6])
    except Exception as e: print('honey',e)
open('/tmp/enc_stats.txt','w').write('%d locations %d rows'%(len(order),sum(len(v) for v in locs.values())))
# merge identical rows (same sp,method,cond,area,time) and write
out=[]; locrows=[]
for loc in order:
    first=len(out); seen={}
    for r in locs[loc]:
        k=(r[0],r[4],r[5],r[6],r[7])
        if k in seen:
            o=out[seen[k]]; out[seen[k]]=(o[0],min(o[1],r[1]),max(o[2],r[2]),o[3]+r[3],o[4],o[5],o[6],o[7])
        else: seen[k]=len(out); out.append(r)
    locrows.append((loc,first,len(out)-first))
def cs(s): return '"'+s.replace('\\','\\\\').replace('"','\\"')+'"'
w=[]
w.append('/* Generated by gen_enc.py from pret/pokeplatinum: wild Pokemon for the Pokedex WHERE page (Platinum data) */')
w.append('#define NUM_MAPLOC %d\n#define NUM_MAPENC %d'%(len(locrows),len(out)))
w.append('static const char *const mapMethodName[17] = {%s};'%','.join(cs(x) for x in METH))
w.append('static const char *const mapAreaName[%d] = {%s};'%(len(areas),','.join(cs(x) for x in areas)))
w.append('static const char *const mapCondName[%d] = {%s};'%(len(CONDS),','.join(cs(x) for x in CONDS)))
w.append('static const MapLoc mapLoc[NUM_MAPLOC] = {\n'+',\n'.join('  {%s,0,0,0,0,%d,%d}'%(cs(n),f,c) for n,f,c in locrows)+'\n};')
w.append('static const MapEnc mapEnc[NUM_MAPENC] = {\n'+',\n'.join('  {%d,%d,%d,%d,%d,%d,%d,%d}'%r for r in out)+'\n};')
open(sys.argv[1],'w').write('\n'.join(w)+'\n')
print(len(locrows),len(out),len(areas))
