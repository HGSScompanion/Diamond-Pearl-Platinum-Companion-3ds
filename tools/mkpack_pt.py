# builds dppt/romfs/music.bin ("PWM1") from Platinum's SDAT: python3 mkpack_pt.py pl_sound_data.sdat out.bin
import struct,sys,re
from sdat_lib import SDAT
S=SDAT(sys.argv[1])
N={'TITLE00':'Title Screen','TITLE01':'Title Screen 2','OPENING':'Opening','OPENING2':'Opening 2','GYM':'Gym','FS':'Poke Mart','PC_01':'Pokemon Center','PC_02':'Pokemon Center 2',
'BICYCLE':'Bicycle','PL_BICYCLE':'Bicycle (Platinum)','NAMINORI':'Surfing','SHINKA':'Evolution','KOUKAN':'Trade','POCKETCH':'Poketch','BLD_GAME':'Game Corner','BLD_CON':'Contest Hall',
'BLD_GTC':'Global Terminal','BLD_TV':'TV Station','BLD_ENDING':'Ending','BLD_DENDO':'Legend Hall','BLD_LEGEND':'Legend Event','D_LEAGUE':'Pokemon League','D_CROAD':'Victory Road','D_ICE':'Ice Cavern',
'D_SAFARI':'Great Marsh','D_LAKE':'Lake','D_MOUNT1':'Mountain 1','D_MOUNT2':'Mountain 2','D_AGITO':'Galactic Hideout','D_GINLOBBY':'Galactic Lobby','D_SECRET':'Secret Place','D_UNKNOWN':'Unknown Ruins',
'D_HARDMT':'Hard Mountain','D_KOUEN':'Park','POKEPARK':'Pokepark','KENKYUJO':'Laboratory','HATANIGE':'Escape','TANKOU':'Mine','BF_TOWWER':'Battle Tower','BF_FACT':'Battle Factory',
'FIGHT0101':'Fight Intro','BA_POKE':'Wild Battle','BA_TRAIN':'Trainer Battle','BA_GYM':'Gym Leader Battle','BA_GINGA':'Galactic Grunt Battle','BA_GINGA3':'Galactic Boss Battle','BA_AKAGI':'Cyrus Battle',
'BA_CHANP':'Champion Battle','BA_RIVAL':'Rival Battle','BA_TENNO':'Elite Four Battle','BA_TOWER':'Battle Tower Battle','BA_DPOKE1':'Legendary Battle 1','BA_DPOKE2':'Legendary Battle 2',
'BA_SECRET1':'Secret Battle 1','BA_SECRET2':'Secret Battle 2','WINPOKE':'Victory: Wild','WINTRAIN':'Victory: Trainer','WINTGYM':'Victory: Gym Leader','WINCHAMP':'Victory: Champion',
'WINGINGA':'Victory: Galactic','WINAKAGI':'Victory: Cyrus','WINTENNO':'Victory: Elite Four','PL_BA_GIRA':'Giratina Battle','PL_BA_BRAIN':'Frontier Brain Battle','PL_WINBRAIN':'Victory: Frontier Brain',
'PL_BA_REGI':'Regi Battle','PL_D_GIRATINA':'Distortion World','PL_EV_GIRA':'Giratina Appears','PL_EV_GIRA2':'Giratina Appears 2','PL_BF_ROULETTE':'Battle Roulette','PL_BF_STAGE':'Battle Arcade',
'PL_BF_CASTLE':'Battle Castle','PL_BF_CASTLE02':'Battle Castle 2','PL_BF_FACTORY':'Battle Factory (Platinum)','PL_WIFITOWER':'Wi-Fi Tower','PL_PIANO':'Piano','PL_AUDIO':'Audio',
'PL_EYEBRAIN':'Eyes: Frontier Brain','PL_HANDSOME':'Looker','PL_GURUGURU':'Spinning Game','PL_WIFIGAME':'Wi-Fi Game','PL_WIFIUNION':'Union Room','PL_WIFIPARADE':'Wi-Fi Parade',
'WIFILOBBY':'Wi-Fi Lobby','FUE':'Poke Flute','AUS':'Aus','KUSAGASA':'Tall Grass','GONIN':'Five Members','TSURETEKE':'Come Along','THE_RIV':'Rival Appears','THE_BOY':'Boy Appears',
'THE_GIRL':'Girl Appears','THE_AKAGI':'Cyrus Appears','EV_LEGEND':'Legend Event','EV_DENDO1':'Legend Hall 1','BLD_EV_DENDO2':'Legend Hall 2','CO_DRESS':'Contest Dress-up','CO_KEKKA':'Contest Results',
'CO_FANFA':'Contest Fanfare','CON_TEST':'Contest','REPORT':'Save Report','PRESENT':'Present','TV_HOUSOU':'TV Broadcast','TV_END':'TV Sign-off','SLOT':'Slot Machine','SLOT_ATARI':'Slot Hit',
'SLOT_OOATARI':'Slot Jackpot','PL_PTHAIFU':'Platinum Hall','PL_DMY10':'Platinum Extra','PL_TOWN02':'Platinum Town 2','PL_DON2':'Platinum Don','PL_FRO':'Platinum Frontier','PL_POINTGET3':'Points Get',
'PL_WINMINI2':'Minigame Win','PL_MTKAKKO':'Mt. Coronet: Kakko','PL_MTKASHI':'Mt. Coronet: Kashi','PL_MTKAWA':'Mt. Coronet: Kawa','PL_MTTAKMA':'Mt. Coronet: Takuma','PL_MTUTSUK':'Mt. Coronet: Utsuk',
'AIF_FIELD':'Ambient: Field','AIF_DUNGEON':'Ambient: Dungeon','AIF_BATTLE':'Ambient: Battle','ASA':'Morning Jingle','BADGE':'Badge Get','WAZA':'Move Learned','ACCE':'Accessory Get',
'WASURE':'Forget Move','KINOMI':'Berry Get','KINOMI1':'Berry Get 1','KINOMI2':'Berry Get 2','FANFA1':'Fanfare: Level Up','FANFA2':'Fanfare 2','FANFA3':'Fanfare 3','FANFA4':'Fanfare 4','FANFA5':'Fanfare: Item','FANFA6':'Fanfare 6'}
def display(nm):
    s=nm[4:]
    if s.startswith('SE_'):
        return 'Effect '+s[3:].replace('PL_','').replace('_',' '),4
    if s in N:
        d=N[s]
    else:
        m=re.fullmatch(r'(TOWN|CITY|ROAD_[A-Z]+|ROAD_SNOW|ROAD_BZ[AB])(\d*)_([DN])',s)
        if m:
            base={'TOWN':'Town','CITY':'City'}.get(m.group(1)) or ('Route '+m.group(1)[5:].title())
            d=(base+' '+m.group(2)).strip()+(' (day)' if m.group(3)=='D' else ' (night)')
        elif re.fullmatch(r'D_\d\d',s): d='Dungeon '+s[2:]
        elif re.fullmatch(r'EYE_.*',s): d='Eyes: '+s[4:].title()
        else: d=s.replace('_',' ').title()
    if s.startswith(('BA_','WIN','PL_BA_','PL_WIN','FIGHT','EYE_')) or s=='PL_EYEBRAIN': c=1
    elif s.startswith(('FANFA','CO_FANFA')) or s in ('BADGE','WAZA','ACCE','WASURE','ASA','KINOMI','KINOMI1','KINOMI2','POCKETCH','GONIN','PL_POINTGET3','PL_WINMINI2','SLOT_ATARI','SLOT_OOATARI','TV_END'): c=2
    elif s.endswith('_N') or s.startswith('AIF_') or s.startswith('PL_'): c=3
    else: c=0
    if s.startswith('PL_BA_') or s.startswith('PL_WIN'): c=1
    if s.startswith('PL_EYE'): c=1
    return d,c
songs=[]
for i,nm in enumerate(S.names[0]):
    if S.info[0][i] is None or nm is None: continue
    if 'DUMMY' in nm or 'SILENCE' in nm or nm.startswith('SEQ_PV') or nm=='SEQ_BGM_END' or 'TEST' in nm or nm.startswith('SEQ_DMY') or 'CITY10_' in nm: continue
    q=S.seq(i); d,c=display(nm); songs.append((i,nm,d,c,q))
war_ids={};wars=[];banks={};bl=[]
def war(w):
    if w not in war_ids: war_ids[w]=len(wars); wars.append(w)
    return war_ids[w]
def bank(b):
    if b not in banks:
        fid,wa=S.bank(b); banks[b]=len(bl); bl.append((fid,[war(S.wa(w)) if w!=0xFFFF else 0xFFFF for w in wa]))
    return banks[b]
srec=[(d,c,bank(q['bank']),q['vol'],q['fid']) for i,nm,d,c,q in songs]
blob=bytearray()
def add(data):
    off=len(blob); blob.extend(data)
    while len(blob)%4: blob.append(0)
    return off
sd=[(add(S.file(f)),len(S.file(f))) for d,c,b,v,f in srec]
bd=[(add(S.file(f)),len(S.file(f))) for f,w in bl]
wd=[(add(S.file(w)),len(S.file(w))) for w in wars]
hdr=16+len(srec)*52+len(bl)*16+len(wars)*8
out=bytearray(b'PWM1'+struct.pack('<HHHH',len(srec),len(bl),len(wars),0)+b'\0'*4)
for (d,c,b,v,fid),(o,z) in zip(srec,sd): out+=d.encode()[:39].ljust(40,b'\0')+struct.pack('<HBBII',b,v,c,hdr+o,z)
for (fid,w),(o,z) in zip(bl,bd): out+=struct.pack('<II',hdr+o,z)+struct.pack('<4H',*(w+[0xFFFF]*(4-len(w)))[:4])
for o,z in wd: out+=struct.pack('<II',hdr+o,z)
assert len(out)==hdr
open(sys.argv[2],'wb').write(out+blob)
from collections import Counter
print(len(srec),len(bl),len(wars),len(out)+len(blob),Counter(c for d,c,*_ in srec))
