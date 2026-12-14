#!/bin/sh
# usage: pipeline.sh <game dir with gen.h names.h game_data.h main_part.c> <out main.c>
G=$1; OUT=$2
cd /home/claude/work/dppt
sh mk.sh >/dev/null 2>&1; true
python3 patch.py
python3 gen_core.py /tmp/sl4.c /tmp/core0.c
python3 - "$G" "$OUT" <<'P'
import re,sys
G,OUT=sys.argv[1],sys.argv[2]
s=open('/tmp/core0.c').read()
for nm in ('speciesNames','moveNames','abilityNames'):
    m=re.search(r'static const char \*const %s\[[^\]]*\] = \{.*?\n\};\n'%nm,s,re.S)
    assert m,nm
    s=s.replace(m.group(0),'')
# gen.h first, names.h after the includes block
i=s.index('#define VISIBLE_ROWS') if '#define VISIBLE_ROWS' in s else 0
s='#include "gen.h"\n'+s
j=s.index('typedef struct')
s=s[:j]+'#include "names.h"\n'+s[j:]
s=s.replace('#include "game_data.h"','#include "game_data.h"')
s+= '\n'+open(G+'/main_part.c').read()
import os
if os.path.exists(G+'/subs.txt'):
    for ln in open(G+'/subs.txt').read().split('\n'):
        if '=>' in ln:
            a,b=ln.split('=>',1); s=s.replace(a,b)
open(OUT,'w').write(s)
P
