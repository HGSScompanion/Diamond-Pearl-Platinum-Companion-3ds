import re
s=open('/tmp/sl2.c').read()
def sub(a,b):
    global s
    assert a in s,a[:70]
    s=s.replace(a,b)
s=re.sub(r'static int dxWalkerHas\(int sp\) \{.*?\n\}\n','static int dxWalkerHas(int sp) { (void)sp; return 0; }\n',s,count=1,flags=re.S)
s=re.sub(r'        \{\n            const char \*nm = dexNameOf\(dxSel\);\n            for \(int c = 0; nm && c != NUM_COURSES;.*?found\+\+;\n            \}\n        \}\n','',s,count=1,flags=re.S)
sub('static void dxLeave(void) { dxOpen = 0; if (dxSave) { dxSave = 0; infoOpen = 1; } else homeOpen = 1; }','static void dxLeave(void) { dxOpen = 0; dxSave = 0; homeOpen = 1; }')
sub('if (dxFromSave) { dxFromSave = 0; dxOpen = 0; infoOpen = 1; return; }','if (dxFromSave) { dxFromSave = 0; dxOpen = 0; homeOpen = 1; return; }')
# text: games
for a,b in (('HOW TO GET IT IN HGSS','HOW TO GET IT IN DPPt'),('Wild in HGSS','Wild in Sinnoh'),('Not found in HGSS','Not found in Sinnoh'),('WHERE (HGSS)','WHERE (DPPt)'),
            ('Not found in the wild in HGSS','Not found in the wild in Sinnoh'),('Not available in HGSS by itself.','Not available in Sinnoh by itself.'),
            ('See WHERE (HGSS)','See WHERE (DPPt)'),('trade to HGSS','trade to DPPt'),('how a Pokemon is obtained in HGSS','how a Pokemon is obtained in DPPt'),
            ('HeartGold exclusives','Diamond exclusives'),('SoulSilver exclusives','Pearl exclusives'),
            ('HeartGold only','Diamond only'),('SoulSilver only','Pearl only'),('HeartGold exclusive','Diamond exclusive'),('SoulSilver exclusive','Pearl exclusive'),
            ('"HeartGold"','"Diamond"'),('"SoulSilver"','"Pearl"')):
    s=s.replace(a,b)
open('/tmp/sl3.c','w').write(s)
s=open('/tmp/sl3.c').read()
s=s.replace('dxRegion = !dxRegion;','if (DX_REGION_OK) dxRegion = !dxRegion;')
s=re.sub(r'#include "(pokemon|stroll|sprites\d|itemall|townmap|dungeon\w?|wallpaper|items)_t3x.h"\n','',s)
for h in ('sprite_index.h','music_bin.h','sdseq.h'):
    s=re.sub(r'#include [<"][^>"\n]*%s[>"]\n'%re.escape(h),'',s)
s=s.replace('/* generated from PokeAPI encounter data (HeartGold / SoulSilver) */','')
s=s.replace('static void dxOpenAt(int sp), dxOpenSave(void);','static void dxOpenSave(void);')
old_loop="for (int i = 0; i != ns; i++) { int sp = t[i * 20] | (t[i * 20 + 1] << 8); if (sp < 1 || sp > 493) continue; if (!dxSlotN[sp]) dxSlotFirst[sp] = (short)i; dxSlotN[sp]++; }"
assert old_loop in s
s=s.replace(old_loop,"dxSprIndex();")
fn="""static int dxSprMask = 1;   /* sprite set: 1 Platinum, 2 Diamond / Pearl (slot byte 2 holds the games a picture belongs to) */
static void dxSprIndex(void) {
    memset(dxSlotFirst, 0, sizeof dxSlotFirst); memset(dxSlotN, 0, sizeof dxSlotN);
    for (int i = 0; i != dxNSlots; i++) {
        if (!(dxSprTab[i * 20 + 2] & dxSprMask)) continue;
        int sp = dxSprTab[i * 20] | (dxSprTab[i * 20 + 1] << 8);
        if (sp < 1 || sp > NSPEC) continue;
        if (!dxSlotN[sp]) dxSlotFirst[sp] = (short)i;
        dxSlotN[sp]++;
    }
}
"""
s=s.replace("static int dxLoad(void) {",fn+"static int dxLoad(void) {",1)
for a,b in (('static int infoMenu = 0, infoMenuRow = 0, dxFromSave = 0;','static int dxFromSave = 0;'),('static int infoOpen = 0;',''),('static int homeOpen = 0, homeRow = 0, menuHome = 0;','static int homeOpen = 0, homeRow = 0;')):
    if a in s: s=s.replace(a,b)
s=re.sub(r'static const unsigned short dxJoSp\[256\] = \{[^}]*\};','static const unsigned short *dxJoSp = dxRegPt; static int dxJoN = DX_REG_PT_N;',s,count=1)
for a,b in (('dxRegion ? 256 : 493','dxRegion ? dxJoN : 493'),('i != 256; i++) dxJoNo[','i != dxJoN; i++) dxJoNo['),
  ('for (int i = 0; i != 256; i++) { int sp = dxJoSp[i]','for (int i = 0; i != dxJoN; i++) { int sp = dxJoSp[i]'),
  ('    dxTop("HGSS (Johto) dex: %d / 256 caught  (%d%%)", cj, cj * 100 / 256);','    if (DX_REGION_OK) dxTop("Sinnoh dex: %d / %d caught  (%d%%)", cj, dxJoN, cj * 100 / dxJoN);'),
  ('    dxTop("Seen: %d Johto, %d National", sj, sn);','    if (DX_REGION_OK) dxTop("Seen: %d Sinnoh, %d National", sj, sn); else dxTop("Seen: %d National", sn);'),
  ('    dxAdd(cj == 256 ? cCyan : cText, 0, "HGSS (Johto) dex", "caught %d / 256   seen %d", cj, sj);','    if (DX_REGION_OK) dxAdd(cj == dxJoN ? cCyan : cText, 0, "Sinnoh dex", "caught %d / %d   seen %d", cj, dxJoN, sj);'),
  ('"HGSS dex #%03d"','"Sinnoh dex #%03d"'),('"HGSS DEX"','"SINNOH DEX"'),('/* 0 National dex, 1 HGSS (Johto) dex */','/* 0 National dex, 1 regional dex */')):
    assert a in s,a
    s=s.replace(a,b)
open('/tmp/sl4.c','w').write(s)
