import struct
d=open('arm9d.bin','rb').read(); base=0x02000000; t=0xee700
names="SYSTEM PLAYER PARTY BAG VARS_FLAGS POKETCH FIELD_PLAYER_STATE POKEDEX DAYCARE PAL_PAD MISC FIELD_OVERWORLD_STATE UNDERGROUND REGULATION_BATTLES IMAGE_CLIPS MAILBOX POFFINS RECORD_MIXED_RNG JOURNAL TRAINER_CASE GAME_RECORDS SEAL_CASE CHATOT FRONTIER RIBBONS ENCOUNTERS GLOBAL_TRADE TV_BROADCAST RANKINGS WIFI_LIST WIFI_HISTORY MYSTERY_GIFT PAL_PARK_TRANSFER LINK_CONTEST_RECORDS UNLOCKED_EASY_CHAT_WORDS EMAIL WIFI_PLAZA_QUESTIONS PC_BOXES".split()
def h(o): return struct.unpack_from('<H',d,o)[0]
def emu(fn):
    o=(fn-base)&~1; r={}; 
    for _ in range(12):
        i=h(o); o+=2
        if i==0x4770: return r.get(0)
        if i>>11==4: # movs rd,#imm
            r[(i>>8)&7]=i&255
        elif i>>11==0: # lsls rd,rm,#imm5
            rd=i&7; rm=(i>>3)&7; r[rd]=(r.get(rm,0)<<((i>>6)&31))&0xffffffff
        elif i>>11==9: # ldr rd,[pc,#imm8*4]
            rd=(i>>8)&7; a=((o-2)&~3)+4+(i&255)*4; r[rd]=struct.unpack_from('<I',d,a)[0]
        elif i>>9==0x0E: # adds rd,rn,#imm3 (0001110)
            r[i&7]=r.get((i>>3)&7,0)+((i>>6)&7)
        elif i>>11==6: # adds rd,#imm8
            rd=(i>>8)&7; r[rd]=r.get(rd,0)+(i&255)
        else: return None
    return None
loc=0; out=[]
for k in range(40):
    a=struct.unpack_from('<4I',d,t+16*k)
    if a[0]!=k: break
    names.append('E%d'%k) if k>=len(names) else None
    s=emu(a[2])
    if s is None: print('cannot',k,names[k],hex(a[2]),hex(h((a[2]-base)&~1)),hex(h(((a[2]-base)&~1)+2))); break
    body=s+(4-s%4)+4
    out.append((names[k],a[1],loc,s,body)); loc+=body
    if struct.unpack_from('<4I',d,t+16*(k+1))[1]!=a[1]: loc+=0x14
for o in out: print('%-24s blk%d loc=0x%05X size=0x%X body=0x%X'%o)
