# usage: python3 nds_extract.py <rom.nds> <path/inside/rom> <out file>   (reads only, writes the output file)
import sys,struct
rom,path,out=sys.argv[1:4]
f=open(rom,'rb')
f.seek(0x40); fnt_off,fnt_size,fat_off,fat_size=struct.unpack('<IIII',f.read(16))
f.seek(fnt_off); fnt=f.read(fnt_size)
f.seek(fat_off); fat=f.read(fat_size)
def walk(dirid,parts):
    base=0xF000+0 if False else None
    off,first,parent=struct.unpack_from('<IHH',fnt,(dirid&0xFFF)*8)
    fid=first
    while True:
        l=fnt[off]; off+=1
        if l==0: return None
        isd=l&0x80; l&=0x7F
        name=fnt[off:off+l].decode('latin1'); off+=l
        if isd:
            did=struct.unpack_from('<H',fnt,off)[0]; off+=2
            if name==parts[0]:
                if len(parts)==1: return None
                return walk(did,parts[1:])
        else:
            if name==parts[0] and len(parts)==1: return fid
            fid+=1
fid=walk(0xF000,path.split('/'))
assert fid is not None,'not found'
s,e=struct.unpack_from('<II',fat,fid*8)
f.seek(s); open(out,'wb').write(f.read(e-s)); print('wrote',out,e-s)
