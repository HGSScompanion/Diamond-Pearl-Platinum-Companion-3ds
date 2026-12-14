# builds dppt/romfs/cries.bin ("PWC1") from the Platinum sound data: one 8 bit wave per species 1-493.
# The species number is the number in the wave archive NAME (WAVE_ARC_PV###), not its index.
import struct,re,sys
from sdat_lib import SDAT
S=SDAT(sys.argv[1])
ents={}
for i,n in enumerate(S.names[3]):
    m=n and re.fullmatch(r'WAVE_ARC_PV(\d{3})',n)
    if not m: continue
    f=S.file(S.wa(i)); o=struct.unpack_from('<I',f,0x3C)[0]
    t,lp,rate,_,ls,ln=struct.unpack_from('<BBHHHI',f,o)
    assert t==0
    k=int(m.group(1)); sp=478 if k==519 else (k if k<=386 else k-25)   # Sinnoh cries are stored as PV(species+25)
    if 1<=sp<=493: ents[sp]=(rate,f[o+12:o+12+(ls+ln)*4])
print("missing",[i for i in range(1,494) if i not in ents])
hdr=8+12*len(ents); out=bytearray(b'PWC1'+struct.pack('<HH',len(ents),0)); data=bytearray()
for sp in sorted(ents):
    rate,d=ents[sp]; out+=struct.pack('<HHII',sp,rate,hdr+len(data),len(d)); data+=d
open(sys.argv[2],'wb').write(out+data)
print(len(ents),len(out)+len(data),max(len(e[1]) for e in ents.values()))
