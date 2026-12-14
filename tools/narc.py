import struct
def narc(path):
    d=open(path,'rb').read()
    p=0x10; assert d[p:p+4]==b'BTAF'
    sz,n=struct.unpack_from('<II',d,p+4); ents=[struct.unpack_from('<II',d,p+12+8*i) for i in range(n)]
    p+=sz; assert d[p:p+4]==b'BTNF'; p+=struct.unpack_from('<I',d,p+4)[0]; assert d[p:p+4]==b'GMIF'
    base=p+8
    return [d[base+s:base+e] for s,e in ents]
