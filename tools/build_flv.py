# builds romfs/dexflv.bin (DFL1): entries (slot 1 and 2), move and ability descriptions, from pret/pokeplatinum
import json,struct,re,sys
R='/home/claude/pret/pokeplatinum/'
def lst(f): return [l.strip() for l in open(R+'generated/'+f) if l.strip()]
SP=lst('species.txt'); MV=lst('moves.txt')
def txt(v):
    if v is None: return ''
    if isinstance(v,list): v=''.join(v)
    v=v.replace('\\n',' ').replace('\n',' ')
    v=re.sub(r'\s+',' ',v).strip()
    for a,b in (('’',"'"),('‘',"'"),('“','"'),('”','"'),('é','e'),('É','E'),('♂','(m)'),('♀','(f)'),('…','...'),('—','-'),('–','-'),('×','x')):
        v=v.replace(a,b)
    v=v.replace('Pokémon','Pokemon').replace('POKéMON','POKEMON')
    return v.encode('ascii','replace').decode()
ent=['']*494
for sp in range(1,494):
    d=json.load(open(R+'res/pokemon/%s/data.json'%SP[sp][8:].lower()))
    ent[sp]=txt(d['pokedex_data']['en']['entry_text'])
mv=['']*468
for i in range(1,468):
    j=json.load(open(R+'res/moves/%s/data.json'%MV[i][5:].lower())); mv[i]=txt(j['description'])
ab=[txt(m['en_US']) for m in json.load(open(R+'res/text/ability_descriptions.json'))['messages']][:124]
ab+=['']*(124-len(ab))
body=bytearray();offs=[]
for lst_,n in ((ent,494),(ent,494),(mv,468),(ab,124)):
    for i in range(n):
        offs.append(len(body)); body+=(lst_[i] if i<len(lst_) else '').encode()+b'\0'
hd=b'DFL1'+struct.pack('<HHH',494,468,124)
tab=b''.join(struct.pack('<I',o) for o in offs)
open(sys.argv[1],'wb').write(hd+tab+body)
print(len(hd+tab+body),len(offs)); print(ent[25],'|',mv[100],'|',ab[2])
