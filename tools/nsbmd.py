import struct
def u16(d,o): return struct.unpack_from('<H',d,o)[0]
def u32(d,o): return struct.unpack_from('<I',d,o)[0]
def s32(d,o): return struct.unpack_from('<i',d,o)[0]
def dict_parse(d,o,entry_fn=None):
    """returns (names, entries) of a NNS dictionary at offset o"""
    n=d[o+1]
    p=o+8+(n+1)*4
    esz,tot=struct.unpack_from('<HH',d,p); p+=4
    ents=[d[p+i*esz:p+(i+1)*esz] for i in range(n)]
    q=p+n*esz
    names=[d[q+16*i:q+16*i+16].split(b'\0')[0].decode('latin1') for i in range(n)]
    return names,ents
def parse(d):
    assert d[:4] in (b'BMD0',b'BTX0')
    d=d+b'\0'*256
    nb=u16(d,0xE); offs=[u32(d,0x10+4*i) for i in range(nb)]
    out={}
    for o in offs:
        tag=d[o:o+4]
        if tag==b'MDL0': out['mdl']=parse_mdl(d,o)
        elif tag==b'TEX0': out['tex']=parse_tex(d,o)
    return out
def rgb555(c): return ((c&31)<<3|(c&31)>>2, (c>>5&31)<<3|(c>>5&31)>>2, (c>>10&31)<<3|(c>>10&31)>>2)
def parse_tex(d,o):
    t={}
    texdata_sz=u16(d,o+12)*8; texinfo=u16(d,o+14); texdata=u32(d,o+20)
    c_sz=u16(d,o+28)*8; c_info=u16(d,o+30); c_data=u32(d,o+36); c_idx=u32(d,o+40)
    pal_sz=u32(d,o+48); pal_info=u32(d,o+52); pal_data=u32(d,o+56)
    names,ents=dict_parse(d,o+texinfo)
    texs={}
    for nm,e in zip(names,ents):
        param,w,h,ex=struct.unpack_from('<IHHI',e,0)[0:4] if False else (u32(e,0),0,0,0)
        # entry: u32 texImageParam, u16 width(?), u16 height(?), u32 extra
        param=u32(e,0); 
        fmt=(param>>26)&7; sw=8<<((param>>20)&7); sh=8<<((param>>23)&7)
        off=(param&0xFFFF)*8
        texs[nm]=dict(fmt=fmt,w=sw,h=sh,off=off,param=param,ent=e)
    names2,ents2=dict_parse(d,o+pal_info)
    pals={}
    for nm,e in zip(names2,ents2):
        off=u16(e,0)*8
        pals[nm]=off
    t['texnames']=names; t['palnames']=names2
    t['tex']=texs; t['pal']=pals
    t['raw']=d+b'\0'*256; t['o']=o
    t['texdata']=o+texdata; t['c_data']=o+c_data; t['c_idx']=o+c_idx; t['pal_data']=o+pal_data
    # compressed tex have their own dict? entries in same dict (fmt 5) offsets relative to c_data
    return t
def parse_mdl(d,o):
    names,offs=dict_parse(d,o+8)
    mdls=[]
    for ent in offs:
        mo=o+u32(ent,0)
        m={}
        m['sbc']=mo+u32(d,mo+4); m['matoff']=mo+u32(d,mo+8); m['shpoff']=mo+u32(d,mo+12)
        m['posscale']=s32(d,mo+0x1C)/4096.0
        nobj,nmat,nshp=d[mo+0x17],d[mo+0x18],d[mo+0x19]
        # materials
        mat=m['matoff']
        tex_bind=mat+u16(d,mat); pal_bind=mat+u16(d,mat+2)
        mn,me=dict_parse(d,mat+4)
        m['mats']=[]
        for nm,e in zip(mn,me):
            mo2=mat+u32(e,0)
            m['mats'].append(dict(name=nm,off=mo2))
        # binding dicts: entry (u32 offset, u8 count, u8 start?, u16)
        tn,te=dict_parse(d,tex_bind); pn,pe=dict_parse(d,pal_bind)
        m['texbind']=[]; 
        for nm,e in zip(tn,te):
            off,cnt,first=u16(e,0),e[2],e[3]
            m['texbind'].append((nm,mat+off,cnt,first))
        m['palbind']=[]
        for nm,e in zip(pn,pe):
            off,cnt,first=u16(e,0),e[2],e[3]
            m['palbind'].append((nm,mat+off,cnt,first))
        # shapes
        sh=m['shpoff']
        sn,se=dict_parse(d,sh)
        m['shapes']=[]
        for nm,e in zip(sn,se):
            so=sh+u32(e,0)
            flag=u32(d,so+4); dloff=so+u32(d,so+8); dlsz=u32(d,so+12)
            m['shapes'].append(dict(name=nm,dl=d[dloff:dloff+dlsz]))
        # sbc: collect (mat, shape) draws
        draws=[]; p=m['sbc']; curmat=0
        pcount={0:0,1:0,2:2,3:1,4:1,5:1,6:3,7:1,8:1,0xB:0,0xC:2,0xD:2}
        while True:
            c=d[p]; op=c&0x1F; p+=1
            if op==1: break
            if op==9:
                n=d[p+1]; p+=2+n*3; continue
            if op==4: curmat=d[p]
            if op==5: draws.append((curmat,d[p]))
            p+=pcount.get(op,0)
        m['draws']=draws
        mdls.append(m)
    return mdls

PCNT={0x00:0,0x10:1,0x11:0,0x12:1,0x13:1,0x14:1,0x15:0,0x16:16,0x17:12,0x18:16,0x19:12,0x1A:9,0x1B:3,0x1C:3,0x20:1,0x21:1,0x22:1,0x23:2,0x24:1,0x25:1,0x26:1,0x27:1,0x28:1,0x29:1,0x2A:1,0x2B:1,0x30:1,0x31:1,0x32:1,0x33:1,0x34:32,0x40:1,0x41:0,0x50:1,0x60:1,0x70:3,0x71:2,0x72:1}
def sx(v,b): 
    v&=(1<<b)-1
    return v-(1<<b) if v>>(b-1) else v
def dl_tris(dl,scale):
    """returns list of triangles, each 3 vertices (x,y,z,s,t) in world units"""
    tris=[]; p=0; n=len(dl)
    x=y=z=0.0; s=t=0.0; ptype=0; vs=[]
    def emit():
        nonlocal vs
    def addv():
        vs.append((x,y,z,s,t))
        k=len(vs)
        if ptype==0 and k%3==0: tris.append(tuple(vs[-3:]))
        elif ptype==1 and k%4==0:
            a,b,c,d=vs[-4:]; tris.append((a,b,c)); tris.append((a,c,d))
        elif ptype==2 and k>=3:
            a,b,c=vs[-3:]
            tris.append((a,b,c) if k%2==1 else (b,a,c))
        elif ptype==3 and k>=4 and k%2==0:
            a,b,c,d=vs[-4:]; tris.append((a,b,d)); tris.append((a,d,c))
    while p+4<=n:
        cmds=dl[p:p+4]; p+=4
        for c in cmds:
            if c==0 and False: continue
            cnt=PCNT.get(c)
            if cnt is None: cnt=0
            prm=[struct.unpack_from('<I',dl,p+4*i)[0] if p+4*i+4<=n else 0 for i in range(cnt)]
            p+=4*cnt
            if c==0x40: ptype=prm[0]&3; vs=[]
            elif c==0x41: vs=[]
            elif c==0x22:
                s=sx(prm[0]&0xFFFF,16)/16.0; t=sx(prm[0]>>16,16)/16.0
            elif c==0x23:
                x=sx(prm[0]&0xFFFF,16)/4096.0*scale; y=sx(prm[0]>>16,16)/4096.0*scale; z=sx(prm[1]&0xFFFF,16)/4096.0*scale; addv()
            elif c==0x24:
                x=sx(prm[0]&0x3FF,10)/64.0*scale; y=sx((prm[0]>>10)&0x3FF,10)/64.0*scale; z=sx((prm[0]>>20)&0x3FF,10)/64.0*scale; addv()
            elif c==0x25: x=sx(prm[0]&0xFFFF,16)/4096.0*scale; y=sx(prm[0]>>16,16)/4096.0*scale; addv()
            elif c==0x26: x=sx(prm[0]&0xFFFF,16)/4096.0*scale; z=sx(prm[0]>>16,16)/4096.0*scale; addv()
            elif c==0x27: y=sx(prm[0]&0xFFFF,16)/4096.0*scale; z=sx(prm[0]>>16,16)/4096.0*scale; addv()
            elif c==0x28:
                x+=sx(prm[0]&0x3FF,10)/4096.0*scale; y+=sx((prm[0]>>10)&0x3FF,10)/4096.0*scale; z+=sx((prm[0]>>20)&0x3FF,10)/4096.0*scale; addv()
    return tris
