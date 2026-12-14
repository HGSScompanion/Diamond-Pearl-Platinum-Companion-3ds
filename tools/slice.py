# slices a C file into top-level items and keeps only what the roots reach
import re,sys
def items(src):
    n=len(src); i=0; out=[]; 
    def skip_ws_comments(i):
        while i<n:
            if src[i] in ' \t\r\n': i+=1
            elif src.startswith('/*',i): j=src.find('*/',i+2); i=j+2 if j>=0 else n
            elif src.startswith('//',i): j=src.find('\n',i); i=j+1 if j>=0 else n
            else: break
        return i
    while True:
        j=skip_ws_comments(i)
        if j>=n: break
        # preserve leading comments with the item: start = i (including comment/ws before)
        start=i; i=j
        if src[i]=='#':
            k=i
            while True:
                e=src.find('\n',k)
                if e<0: e=n; break
                if src[e-1]=='\\' or (e>=2 and src[e-2:e]=='\\\r'): k=e+1; continue
                break
            out.append((start,e+1 if e<n else n,'pp')); i=min(e+1,n); continue
        depth=0; k=i; first_brace_prev=None; isfun=False
        while k<n:
            c=src[k]
            if src.startswith('/*',k): k=src.find('*/',k+2)+2; continue
            if src.startswith('//',k): k=src.find('\n',k); k=n if k<0 else k+1; continue
            if c=='"':
                k+=1
                while src[k]!='"':
                    k+=2 if src[k]=='\\' else 1
                k+=1; continue
            if c=="'":
                k+=1
                while src[k]!="'":
                    k+=2 if src[k]=='\\' else 1
                k+=1; continue
            if c=='{':
                if depth==0 and first_brace_prev is None:
                    p=k-1
                    while src[p] in ' \t\r\n': p-=1
                    first_brace_prev=src[p]; isfun=(src[p]==')')
                depth+=1
            elif c=='}':
                depth-=1
                if depth==0 and isfun: k+=1; break
            elif c==';' and depth==0: k+=1; break
            k+=1
        out.append((start,k,'fn' if isfun else 'decl')); i=k
    return out
ID=re.compile(r'[A-Za-z_]\w*')
KW=set('static const unsigned signed char short int long float double void struct enum union typedef extern inline return if else for while do switch case default break continue goto sizeof volatile register u8 u16 u32 u64 s8 s16 s32 s64 bool true false NULL'.split())
def strip(t):
    t=re.sub(r'/\*.*?\*/',' ',t,flags=re.S); t=re.sub(r'//[^\n]*',' ',t)
    t=re.sub(r'"(\\.|[^"\\])*"','""',t); t=re.sub(r"'(\\.|[^'\\])*'","''",t); return t
def defs(text,kind):
    t=strip(text).strip()
    names=set()
    if kind=='pp':
        m=re.match(r'#\s*define\s+(\w+)',t)
        if m: names.add(m.group(1))
        return names,set(ID.findall(t))
    if kind=='fn':
        h=t[:t.index('{')]
        h=h[:h.rindex('(')] if '(' in h else h
        # function name = last identifier before first '(' at depth0
        p=t.index('(') if '(' in t[:t.index('{')] else None
        m=ID.findall(t[:p]) if p is not None else []
        if m: names.add(m[-1])
        return names,set(ID.findall(t))
    # decl
    if t.startswith('typedef'):
        # enum / struct typedef: last identifier before the final ;
        m=ID.findall(t[:t.rindex(';')] if ';' in t else t)
        # last word after closing brace or last identifier
        tail=t[t.rfind('}')+1:] if '}' in t else t
        mm=ID.findall(tail)
        if mm: names.add(mm[-1])
        # struct tag
        m2=re.match(r'typedef\s+(?:struct|union|enum)\s+(\w+)',t)
        if m2: names.add(m2.group(1))
        if re.match(r'typedef\s+enum',t):
            body=t[t.index('{')+1:t.rindex('}')]
            for part in body.split(','):
                mm=ID.findall(part)
                if mm: names.add(mm[0])
        return names,set(ID.findall(t))
    if re.match(r'(static\s+)?enum\b',t) or re.match(r'enum\b',t):
        if '{' in t:
            body=t[t.index('{')+1:t.rindex('}')]
            for part in body.split(','):
                mm=ID.findall(part)
                if mm: names.add(mm[0])
            m3=re.match(r'(?:static\s+)?enum\s+(\w+)',t)
            if m3: names.add(m3.group(1))
        return names,set(ID.findall(t))
    if re.match(r'(static\s+)?(const\s+)?struct\s+\w+\s*\{',t):
        m3=re.match(r'(?:static\s+)?(?:const\s+)?struct\s+(\w+)',t); names.add(m3.group(1))
    # variable(s): split declarators at depth0 commas up to '=' ; take ident before '=' or '[' or ';' or ','
    head=t
    depth=0; cur=''; parts=[]
    for ch in head:
        if ch in '({[': depth+=1
        elif ch in ')}]': depth-=1
        if ch==',' and depth==0: parts.append(cur); cur=''
        else: cur+=ch
    parts.append(cur)
    for idx,pt in enumerate(parts):
        pt=re.split(r'=',pt,1)[0]
        if '(' in pt and '(*' not in pt: pt=pt[:pt.index('(')]
        pt=re.sub(r'\[[^\]]*\]','',pt)
        mm=ID.findall(pt)
        mm=[x for x in mm if x not in KW]
        if mm: names.add(mm[-1] if idx==0 else mm[-1])
    return names,set(ID.findall(t))
def main(srcf,roots,dropf,out):
    src=open(srcf).read(); its=items(src)
    info=[]
    for s,e,k in its:
        txt=src[s:e]
        # strip leading comment from names analysis but keep in output
        dn,us=defs(txt,k)
        info.append([s,e,k,dn,us])
    drop=set(open(dropf).read().split()) if dropf else set()
    defmap={}
    for idx,(s,e,k,dn,us) in enumerate(info):
        for n in dn: defmap.setdefault(n,[]).append(idx)
    keep=set(); stack=[]
    def need(name):
        for idx in defmap.get(name,[]):
            if idx not in keep:
                if info[idx][3]&drop: continue
                keep.add(idx); stack.append(idx)
    for r in roots: need(r)
    while stack:
        idx=stack.pop()
        for u in info[idx][4]-info[idx][3]: need(u)
        for u in info[idx][4]&info[idx][3]:  # self reference ok
            pass
    res=[]
    for idx,(s,e,k,dn,us) in enumerate(info):
        if k=='pp':
            txt=src[s:e]; t=txt.strip()
            if re.match(r'#\s*(include|pragma)',t): res.append(txt)
            elif re.match(r'#\s*(if|ifdef|ifndef|else|elif|endif|error|undef)',t): pass
            elif idx in keep: res.append(txt)
        elif idx in keep: res.append(src[s:e])
    open(out,'w').write('\n'.join(x.rstrip('\n') for x in res)+'\n')
    print('items',len(info),'kept',len(keep),'bytes',sum(len(x) for x in res))
if __name__=='__main__':
    main(sys.argv[1],sys.argv[2].split(','),sys.argv[3] if len(sys.argv)>3 else None,sys.argv[4] if len(sys.argv)>4 else '/tmp/sliced.c')
