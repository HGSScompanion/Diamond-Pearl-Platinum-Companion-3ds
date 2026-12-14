import re,sys
src=open(sys.argv[1]).read().split('\n')
MAP={'493':'NSPEC','494':'(NSPEC + 1)','495':'(NSPEC + 2)','467':'NMOVE','468':'(NMOVE + 1)','123':'NABIL','124':'(NABIL + 1)','1580':'NFLV','988':'(2 * (NSPEC + 1))','1456':'(2 * (NSPEC + 1) + NMOVE + 1)'}
skip=re.compile(r'^\s*(P\(|I\(|\{|static const unsigned short dxJoSp|static const char growthOf|    "|\s*\d)|growthOf|pk4Decode|rd16|mkpk')
out=[]
tok=re.compile(r'"(?:\\.|[^"\\])*"|\'(?:\\.|[^\'\\])*\'|/\*.*?\*/|\b\d+\b')
for ln in src:
    if skip.search(ln) and not ln.startswith('static const char *const'):
        out.append(ln); continue
    def f(m):
        t=m.group(0)
        return MAP.get(t,t) if t[0].isdigit() else t
    out.append(tok.sub(f,ln))
s='\n'.join(out)
# TM/HM
s=s.replace('dxList[500]','dxList[NSPEC + 1]')
s=s.replace('i != 100; i++','i != NTMS; i++').replace('dxTmList() + 200','dxTmList() + 2 * NTMS')
s=s.replace('i < 92','i < NTM').replace('i - 91','i - (NTM - 1)').replace('tmi < 92','tmi < NTM').replace('tmi - 91','tmi - (NTM - 1)')

# hidden abilities (Gen V): stored in the unused high nibbles of the two egg-group bytes
s=s.replace('for (int a = 0; a != 2; a++) {\n            if (a && r[8 + a] == r[8]) continue;\n            if (r[8 + a]) { dxAct = 2; dxActId = r[8 + a]; dxAdd(cText, 0, abilityNames[r[8 + a]], a ? "ability 2" : "ability 1"); }',
 'for (int a = 0; a != DXAB; a++) {\n            if (a && a < 2 && dxAb(r, a) == r[8]) continue;\n            if (dxAb(r, a)) { dxAct = 2; dxActId = dxAb(r, a); dxAdd(cText, 0, abilityNames[dxAb(r, a)], a == 2 ? "hidden ability" : a ? "ability 2" : "ability 1"); }')
s=s.replace('for (int a = 0; a != 2; a++) {\n        int id = r[8 + a];','for (int a = 0; a != DXAB; a++) {\n        int id = dxAb(r, a);')
s=s.replace('if (r[8] != ab && r[9] != ab) continue;','if (r[8] != ab && r[9] != ab && !(DXAB > 2 && dxAb(r, 2) == ab)) continue;')
s=s.replace('"%s", r[8] == ab && r[9] == ab ? "both" : r[8] == ab ? "ability 1" : "ability 2");','"%s", r[8] == ab && r[9] == ab ? "both" : r[8] == ab ? "ability 1" : r[9] == ab ? "ability 2" : "hidden");')
s=s.replace('r[19] != r[18]','(r[19] & 15) != (r[18] & 15)')
s=s.replace('static const u8 *dxTmList(void)','static int dxAb(const u8 *r, int a) { return a < 2 ? r[8 + a] : (r[18] >> 4) | ((r[19] >> 4) << 4); }\nstatic const u8 *dxTmList(void)')
open(sys.argv[2],'w').write(s)
# ---- versions: any number of game versions (bits), see gen.h ----
s=open(sys.argv[2]).read()
def rep(a,b):
    global s
    assert a in s,a[:70]
    s=s.replace(a,b)
rep('mapEnc[i].vt & 3 ? (mapEnc[i].vt & 3) : 3','(mapEnc[i].vt & VALL) ? (mapEnc[i].vt & VALL) : VALL')
rep('int ver = e->vt & 3, tm = e->vt >> 2;','int ver = e->vt & VALL, tm = e->vt >> VBITS;')
rep('if (ver && ver != 3) { size_t n = strlen(x); snprintf(x + n, sizeof x - n, "%s%s only", n ? " " : "", ver == 1 ? "HG" : "SS"); }','if (ver && ver != VALL) { size_t n = strlen(x); snprintf(x + n, sizeof x - n, "%s%s only", n ? " " : "", dxVerName(ver)); }')
rep('int v = mapEnc[i].vt & 3;\n        if (!dxMyVer || !v || v == dxMyVer) return 1;','int v = mapEnc[i].vt & VALL;\n        if (!dxMyVer || !v || (v & (1 << (dxMyVer - 1)))) return 1;')
rep('int v = e->vt & 3, tm = e->vt >> 2;\n            if (dxMyVer && v && v != dxMyVer) continue;','int v = e->vt & VALL, tm = e->vt >> VBITS;\n            if (dxMyVer && v && !(v & (1 << (dxMyVer - 1)))) continue;')
rep('(e->vt & 3) == 1 ? " (HG)" : (e->vt & 3) == 2 ? " (SS)" : ""','((e->vt & VALL) && (e->vt & VALL) != VALL) ? dxVerName(e->vt & VALL) : ""')
rep('dxVersion(sp) == 1 ? "Diamond only" : "Pearl only"','dxVerName(dxVersion(sp))')
rep('if (v >= 0 && v <= 2) dxMyVer = v;','if (v >= 0 && v <= NVER) dxMyVer = v;')
rep('case 17: dxMyVer = (dxMyVer + 1) % 3;','case 17: dxMyVer = (dxMyVer + 1) % (NVER + 1);')
rep('case 18: return dxVersion(sp) == 1;','case 18: return DXEXC1(dxVersion(sp));')
rep('case 19: return dxVersion(sp) == 2;','case 19: return DXEXC2(dxVersion(sp));')
rep('dxMyVer == 1 ? "Diamond" : dxMyVer == 2 ? "Pearl" : "not set"','dxMyVer ? dxVerName(1 << (dxMyVer - 1)) : "not set"')
rep('if (v == 1) TF(8, 210, 0.42f, 250, cRed, "Diamond exclusive");\n    else if (v == 2) TF(8, 210, 0.42f, 250, cGC, "Pearl exclusive");','if (DXEXC1(v)) TF(8, 210, 0.42f, 250, cRed, "%s exclusive", VN1);\n    else if (DXEXC2(v)) TF(8, 210, 0.42f, 250, cGC, "%s exclusive", VN2);\n    else if (v && v != VALL) TF(8, 210, 0.42f, 250, cDim, "%s only", dxVerName(v));')
rep('static int dxVersion(int sp) {','''static const char *dxVerName(int m) {
    static char b[48];
    if (m == VALL) return "all versions";
    b[0] = 0;
    for (int i = 0; i != NVER; i++) if (m & (1 << i)) { size_t n = strlen(b); snprintf(b + n, sizeof b - n, "%s%s", n ? "/" : "", i == 0 ? VN1 : i == 1 ? VN2 : VN3); }
    return b;
}
static int dxVersion(int sp) {''')
open(sys.argv[2],'w').write(s)
