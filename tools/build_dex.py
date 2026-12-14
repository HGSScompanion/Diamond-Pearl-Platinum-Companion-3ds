# builds romfs/pokedex.bin (DPX1, same layout as the HGSS app) from the pret/pokeplatinum decomp
import json,re,struct,sys,os
R='/home/claude/pret/pokeplatinum/'
def lst(f): return [l.strip() for l in open(R+'generated/'+f) if l.strip()]
SP=lst('species.txt'); MV=lst('moves.txt'); AB=lst('abilities.txt'); IT=lst('items.txt'); TY=lst('pokemon_types.txt'); EG=lst('egg_groups.txt'); XR=lst('exp_rates.txt')
GR={}
for l in open(R+'generated/gender_ratios.txt'):
    a,b=l.split('='); GR[a.strip()]=int(b)
def nice(c,pre): return ' '.join(w.capitalize() for w in c[len(pre):].split('_'))
def dirof(s):
    return s[len('SPECIES_'):].lower()
tm=[]
for n in list(range(1,93)): tm.append(MV.index(json.load(open(R+'res/items/data/tm%02d.json'%n))['teachesMove']))
for n in range(1,9): tm.append(MV.index(json.load(open(R+'res/items/data/hm%02d.json'%n))['teachesMove']))
assert len(tm)==100,len(tm)
def evtext(e):
    m=e[0]; p=e[1] if len(e)>2 else ''
    def nm(c):
        if isinstance(c,int): return str(c)
        for pre in ('ITEM_','MOVE_','SPECIES_'):
            if c.startswith(pre): return nice(c,pre)
        return str(c)
    q=nm(p); lv=str(p)
    T={'EVO_LEVEL':'Level '+lv,'EVO_LEVEL_HAPPINESS':'High friendship','EVO_LEVEL_HAPPINESS_DAY':'Friendship, daytime','EVO_LEVEL_HAPPINESS_NIGHT':'Friendship, night',
    'EVO_TRADE':'Trade','EVO_TRADE_WITH_HELD_ITEM':'Trade holding '+q,'EVO_USE_ITEM':'Use '+q,
    'EVO_LEVEL_ATK_GT_DEF':'Level %s, Atk > Def'%lv,'EVO_LEVEL_ATK_EQ_DEF':'Level %s, Atk = Def'%lv,'EVO_LEVEL_ATK_LT_DEF':'Level %s, Atk < Def'%lv,
    'EVO_LEVEL_PID_LOW':'Level %s (personality A)'%lv,'EVO_LEVEL_PID_HIGH':'Level %s (personality B)'%lv,'EVO_LEVEL_NINJASK':'Level '+lv,'EVO_LEVEL_SHEDINJA':'Level %s, spare slot + Ball'%lv,
    'EVO_LEVEL_BEAUTY':'Beauty '+lv+'+','EVO_USE_ITEM_MALE':'Use '+q+' (male)','EVO_USE_ITEM_FEMALE':'Use '+q+' (female)',
    'EVO_LEVEL_WITH_HELD_ITEM_DAY':'Hold '+q+', day','EVO_LEVEL_WITH_HELD_ITEM_NIGHT':'Hold '+q+', night',
    'EVO_LEVEL_KNOW_MOVE':'Level up knowing '+q,'EVO_LEVEL_SPECIES_IN_PARTY':'Level up with '+q+' in party',
    'EVO_LEVEL_MALE':'Level %s (male)'%lv,'EVO_LEVEL_FEMALE':'Level %s (female)'%lv,'EVO_LEVEL_MAGNETIC_FIELD':'Level up at Mt. Coronet',
    'EVO_LEVEL_MOSS_ROCK':'Level up at Eterna Forest','EVO_LEVEL_ICE_ROCK':'Level up at Route 217'}
    return T.get(m,m)
out=[]
for sp in range(1,494):
    d=json.load(open(R+'res/pokemon/%s/data.json'%dirof(SP[sp])))
    b=d['base_stats']; r=bytearray()
    r+=bytes([b['hp'],b['attack'],b['defense'],b['speed'],b['special_attack'],b['special_defense']])
    r+=bytes([TY.index(d['types'][0]),TY.index(d['types'][1])])
    r+=bytes([AB.index(d['abilities'][0]),AB.index(d['abilities'][1])])
    r+=bytes([d['catch_rate'],d['base_exp_reward']])
    y=d['ev_yields']
    r+=struct.pack('<H',y['hp']|(y['attack']<<2)|(y['defense']<<4)|(y['speed']<<6)|(y['special_attack']<<8)|(y['special_defense']<<10))
    g=GR.get(d['gender_ratio'],255) if isinstance(d['gender_ratio'],str) else d['gender_ratio']
    r+=bytes([g])
    r+=bytes([d['hatch_cycles'],d['base_friendship'],XR.index(d['exp_rate'])])
    r+=bytes([EG.index(d['egg_groups'][0]),EG.index(d['egg_groups'][1])])
    r+=struct.pack('<HH',IT.index(d['held_items']['common']),IT.index(d['held_items']['rare']))
    bits=0
    for t in d['learnset']['by_tm']:
        n=int(t[2:]); bits|=1<<((n-1) if t[0]=='T' else 92+n-1)
    r+=bits.to_bytes(13,'little')
    L=d['learnset']['by_level']
    r+=bytes([len(L)])+b''.join(struct.pack('<HB',MV.index(m),l) for l,m in L)
    E=d['learnset'].get('egg_moves',[])
    r+=bytes([len(E)])+b''.join(struct.pack('<H',MV.index(m)) for m in E)
    V=[(SP.index(e[-1]),evtext(e)) for e in d['evolutions'] if SP.index(e[-1])<=493]
    r+=bytes([len(V)])
    for t,tx in V: r+=struct.pack('<HB',t,len(tx))+tx.encode()
    out.append(bytes(r))
mv=bytearray()
cls={'CLASS_PHYSICAL':0,'CLASS_SPECIAL':1,'CLASS_STATUS':2}
for i in range(468):
    if i==0 or i>=len(MV) or MV[i].endswith('NONE'): mv+=bytes(5); continue
    j=json.load(open(R+'res/moves/%s/data.json'%MV[i][len('MOVE_'):].lower()))
    mv+=bytes([TY.index(j['type']),cls[j['class']],j['power'],j['accuracy'],j['pp']])
hdr=b'DPX1'+struct.pack('<H',493)
tab=b''; body=b''
for r in out: tab+=struct.pack('<I',len(body)); body+=r
tmt=b''.join(struct.pack('<H',m) for m in tm)
base=len(hdr)+4+len(tab)
fin=hdr+struct.pack('<I',base+len(body))+tab+body+tmt+bytes(mv)
open(sys.argv[1],'wb').write(fin); print(len(fin),len(tm))
