# builds romfs/moves.bin ("MVD1") from pret/pokeplatinum: move stats + descriptions, ability descriptions
import json,glob,re,struct,sys
R='/home/claude/pret/pokeplatinum/'
names=open('gdppt/names.h').read()
def arr(n):
    m=re.search(r'%s\[[^\]]*\] = \{(.*?)\n\};'%n,names,re.S); return re.findall(r'"((?:[^"\\]|\\.)*)"',m.group(1))
MN=arr('moveNames'); AN=arr('abilityNames')[:124]
ALIAS={'vise grip':'vice grip','high jump kick':'hi jump kick','feint attack':'faint attack','smelling salts':'smellingsalt'}
def norm(s): return re.sub(r'[^a-z0-9]','',s.lower().replace('é','e'))
def txt(x): return re.sub(r'\s+',' ',(''.join(x) if isinstance(x,list) else x).replace('’',"'").replace('é','e').replace('♀','F').replace('♂','M')).strip()
mv={}
for f in glob.glob(R+'res/moves/*/data.json'):
    d=json.load(open(f)); mv[norm(d['name'])]=d
TYPES=['Normal','Fighting','Flying','Poison','Ground','Rock','Bug','Ghost','Steel','Fire','Water','Grass','Electric','Psychic','Ice','Dragon','Dark','???']
CL={'CLASS_PHYSICAL':0,'CLASS_SPECIAL':1,'CLASS_STATUS':2}
pool=b''; recs=b''
def addp(s):
    global pool
    o=len(pool); pool+=s.encode('ascii','replace')+b'\0'; return o
miss=[]
for i,n in enumerate(MN):
    d=mv.get(norm(ALIAS.get(n.lower(),n)))
    if i==0 or not d:
        if i: miss.append(n)
        recs+=struct.pack('<BBBBBbHI',17,2,0,0,0,0,0,addp('')); continue
    t=d['type'].replace('TYPE_','').capitalize()
    ti=TYPES.index(t) if t in TYPES else 17
    recs+=struct.pack('<BBBBBbHI',ti,CL.get(d['class'],2),min(d['power'],255),min(d['accuracy'],255),d['pp'],d['priority'],0,addp(txt(d['description'])))
print('moves',len(MN)-1,'missing',miss)
ad=json.load(open(R+'res/text/ability_descriptions.json'))['messages']
arecs=b''
for i,n in enumerate(AN):
    s=txt(ad[i]['en_US']) if i and i<len(ad) else ''
    if s==' -': s=''
    arecs+=struct.pack('<I',addp(s))
nm=len(MN); na=len(AN)
poolOff=16+12*nm+4*na
out=b'MVD1'+struct.pack('<HHI',nm,na,poolOff)+struct.pack('<I',0)+recs+arecs+pool
open(sys.argv[1],'wb').write(out); print(len(out),nm,na)
