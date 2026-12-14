import struct
class SDAT:
    def __init__(s,path):
        d=s.d=open(path,'rb').read()
        assert d[:4]==b'SDAT'
        so,ss,io,isz,fo,fsz,flo,flsz=struct.unpack_from('<8I',d,0x10)
        s.fat=[struct.unpack_from('<II',d,fo+12+16*i) for i in range(struct.unpack_from('<I',d,fo+8)[0])]
        def recs(base,k):
            off=struct.unpack_from('<I',d,base+8+4*k)[0]
            if off==0: return []
            n=struct.unpack_from('<I',d,base+off)[0]
            return [struct.unpack_from('<I',d,base+off+4+4*i)[0] for i in range(n)]
        def cstr(p):
            e=d.index(b'\0',p); return d[p:e].decode('latin1')
        s.names=[]
        for k in range(8):
            s.names.append([cstr(so+o) if o else None for o in recs(so,k)])
        s.info=[]
        for k in range(8):
            s.info.append([io+o if o else None for o in recs(io,k)])
    def file(s,i):
        o,z=s.fat[i]; return s.d[o:o+z]
    def seq(s,i):
        p=s.info[0][i]; fid,unk,bnk,vol,cpr,ppr,ply=struct.unpack_from('<HHHBBBB',s.d,p); return dict(fid=fid,bank=bnk,vol=vol,cpr=cpr,ppr=ppr,ply=ply)
    def bank(s,i):
        p=s.info[2][i]; fid,unk=struct.unpack_from('<HH',s.d,p); wa=struct.unpack_from('<4H',s.d,p+4); return fid,wa
    def wa(s,i):
        p=s.info[3][i]; return struct.unpack_from('<HH',s.d,p)[0]
if __name__=='__main__':
    S=SDAT('/tmp/m/gs.sdat')
    print([len(x) for x in S.names],[len(x) for x in S.info])
    for i,n in enumerate(S.names[0]):
        q=S.seq(i); print(i,n,q,len(S.file(q['fid'])))
