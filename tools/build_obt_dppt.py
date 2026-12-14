import json,glob,re,os,struct,sys
R='/home/claude/pret/'
S={}
for l in open(R+'pokeheartgold/include/constants/species.h'):
    m=re.match(r'#define SPECIES_(\w+)\s+(\d+)\b',l)
    if m and int(m.group(2))<=493: S['SPECIES_'+m.group(1)]=int(m.group(2))
def nice(s): return ' '.join(w.capitalize() for w in s.replace('MAP_','').split('_'))
ENT={}   # (sp,game,method,loc) -> [lo,hi]
def add(sp,game,method,loc,lo,hi):
    if sp not in S: return
    k=(S[sp],game,method,loc); e=ENT.setdefault(k,[lo,hi]); e[0]=min(e[0],lo); e[1]=max(e[1],hi)
# HeartGold / SoulSilver (game 0) from the HGSS app data
src=open('/home/claude/work/p6/main_gfx.c').read()
a_=src.index('static const MapLoc mapLoc[NUM_MAPLOC] = {'); b_=src.index('};',a_)
LOC=[(m[0],int(m[5]),int(m[6])) for m in re.findall(r'\{"([^"]*)",(\d+),(\d+),(\d+),(\d+),(\d+),(\d+)\}',src[a_:b_])]
ea=src.index('static const MapEnc mapEnc[NUM_MAPENC] = {'); eb=src.index('};',ea)
ROWS=[tuple(int(x) for x in m.groups()) for m in re.finditer(r'\{(\d+),(\d+),(\d+),(\d+),(\d+),(\d+),(\d+),(\d+)\}',src[ea:eb])]
inv0={v:k for k,v in S.items()}
for name,first,n in LOC:
    for r in ROWS[first:first+n]:
        sp,lo,hi,rate,meth,vt,cond,area=r
        if sp in inv0: ENT_k=(sp,0,14+meth,name); e=ENT.setdefault(ENT_k,[lo,hi]); e[0]=min(e[0],lo); e[1]=max(e[1],hi)
# Emerald / FRLG
def gba(path,game_of):
    d=json.load(open(path))
    for g in d['wild_encounter_groups'][:1]:
        for e in g['encounters']:
            label=e['base_label']; loc=nice(e['map'])
            game=game_of(label)
            for key,meth in (('land_mons',0),('water_mons',5),('rock_smash_mons',9),('fishing_mons',6)):
                m=e.get(key)
                if not m: continue
                for i,x in enumerate(m['mons']):
                    mm=meth
                    if key=='fishing_mons': mm=6 if i<2 else 7 if i<5 else 8
                    add(x['species'],game,mm,loc,x['min_level'],x['max_level'])
gba(R+'pokeemerald/src/data/wild_encounters.json',lambda l:1)
gba(R+'pokefirered/src/data/wild_encounters.json',lambda l:2 if 'FireRed' in l else 3 if 'LeafGreen' in l else 2)
print(len(ENT))
# ---- curated one-offs (gifts, statics, events) ----
SP=lambda n: S['SPECIES_'+n]
SPEC=[('MEW',4,'Event only (no normal way)'),('CELEBI',4,'Event only (GS Ball / HGSS event)'),('JIRACHI',4,'Event only (Wishing Star / Pokemon Channel)'),
('DEOXYS',4,'Event only (Birth Island ticket in FireRed/LeafGreen/Emerald)'),
('REGIROCK',1,'Desert Ruins (Braille puzzle)'),('REGICE',1,'Island Cave (Braille puzzle)'),('REGISTEEL',1,'Ancient Tomb (Braille puzzle)'),
('PHIONE',4,'Breed from Manaphy (event only)'),('MANAPHY',4,'Event only (Pokemon Ranger / Egg)'),('DARKRAI',4,'Event only (Member Card, Newmoon Island)'),
('SHAYMIN',4,'Event only (Oak\'s Letter, Flower Paradise)'),('ARCEUS',4,'Event only (Azure Flute, Hall of Origin)'),
('FEEBAS',1,'Route 119 (fishing, only a few water tiles)'),
('TREECKO',1,'Starter, Route 101 (Prof. Birch)'),('TORCHIC',1,'Starter, Route 101 (Prof. Birch)'),('MUDKIP',1,'Starter, Route 101 (Prof. Birch)'),
('BULBASAUR',2,'Starter, Pallet Town (Prof. Oak)'),('CHARMANDER',2,'Starter, Pallet Town (Prof. Oak)'),('SQUIRTLE',2,'Starter, Pallet Town (Prof. Oak)'),
('BELDUM',1,'Gift from Steven, Mossdeep City'),('LILEEP',1,'Root Fossil, Devon Corp. (Rustboro City)'),('ANORITH',1,'Claw Fossil, Devon Corp. (Rustboro City)'),
('HITMONLEE',2,'Gift, Saffron Fighting Dojo'),('HITMONCHAN',2,'Gift, Saffron Fighting Dojo')]
for n,g,t in SPEC: ENT[(SP(n),g,13,t)]=[0,0]
# string table + records
locs=[];lid={}
def L(s):
    if s not in lid: lid[s]=len(locs); locs.append(s)
    return lid[s]
per=[[] for _ in range(494)]
for (sp,g,m,loc),(lo,hi) in ENT.items(): per[sp].append((g,m,lo,hi,L(loc)))
body=b''; offs=[]
for sp in range(1,494):
    offs.append(len(body)); es=sorted(per[sp]); body+=struct.pack('<H',len(es))
    for g,m,lo,hi,l in es: body+=struct.pack('<BBBBH',g,m,lo,hi,l)
strs=b''.join(bytes([len(s.encode())])+s.encode() for s in locs)
out=b'DOB1'+struct.pack('<HI',len(locs),len(strs))+strs+b''.join(struct.pack('<I',o) for o in offs)+body
open(sys.argv[1],'wb').write(out); print(len(out),len(locs))
