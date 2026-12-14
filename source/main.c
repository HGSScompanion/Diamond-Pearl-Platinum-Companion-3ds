#include "gen.h"
#include <3ds.h>
#include <citro2d.h>
#include <stdio.h>
#include <stddef.h>
#include <math.h>
#include <stdbool.h>
#include <stdlib.h>
#include <stdarg.h>
#include <string.h>
#include <ctype.h>
#include <strings.h>
#include <time.h>
#include <sys/stat.h>
#include <3ds/services/pxidev.h>
#include <3ds/services/mcuhwc.h>
#include "version.h"

/* group: 'A','B','C' for Pokemon, 0 for items.
   level: 0 for items.
   weight: 1-100, used for encounter-rate math. */
#include "names.h"
typedef struct {
    const char *name;
    int steps;
    int level;
    char group;
    int weight;
    const char *moves;   /* Pokemon only: comma-separated move list */
    const char *held;    /* Pokemon only: held item, or NULL */
} Entry;
#define SAVE_ROOT "sdmc:"
#define SAVE_DIR  SAVE_ROOT "/3ds/dppt_companion"

static int theme = 0;
           /* 0 dark, 1 light */
static int bigText = 0;
static unsigned char *svGen = NULL, *svSto = NULL;


   /* first launch: asks whether to import the cartridge save automatically */
static int homeOpen = 0, homeRow = 0;

static int dxOpen = 0;
                                /* standalone Pokedex */
static void drawDexTop(void), drawDexBottom(void), dexInput(u32 down, u32 rep);

static float curScrW = 400; static void cryHi(int sp);


/* D-pad auto-repeat so long lists are quick to scroll. Returns the
   direction keys that should act this frame. */
static u32 repeatKeys(u32 down, u32 held) {
    static int cnt = 0;
    static u32 last = 0;
    const u32 mask = KEY_UP | KEY_DOWN | KEY_LEFT | KEY_RIGHT;
    u32 h = held & mask;
    if (h != last) { last = h; cnt = 0; return down & mask; }
    if (!h) { cnt = 0; return 0; }
    cnt++;
    if (cnt >= 18 && ((cnt - 18) % 4) == 0) return h;
    return 0;
}
#define Z_PANEL 0.20f
#define Z_ROW   0.30f
#define Z_MARK  0.45f
#define Z_FG    0.50f

static C3D_RenderTarget *topT, *botT;

static C2D_TextBuf tbuf;


static u32 cBg, cBg2, cPanel, cRow, cSel, cCursor, cRed, cRed2, cText, cDim,
           cGA, cGB, cGC, cGreen, cCyan, cGold, cDark, cLock, cOn, cInk, cHere;


#define RGB(r, g, b) C2D_Color32((r), (g), (b), 0xff)
static void initColors(void) {
    cOn  = RGB(0xf8, 0xf8, 0xf8);      /* text on red / green fills */
    cInk = RGB(0x14, 0x16, 0x1f);
    if (0) {
        cBg     = RGB(0xe9, 0xec, 0xf3);
        cBg2    = RGB(0xdf, 0xe3, 0xed);
        cPanel  = RGB(0xd2, 0xd7, 0xe4);
        cRow    = RGB(0xc4, 0xcb, 0xdc);
        cSel    = RGB(0x9f, 0xd8, 0xb8);
        cCursor = RGB(0xa9, 0xbb, 0xe8);
        cText   = RGB(0x1b, 0x1e, 0x2a);
        cDim    = RGB(0x58, 0x60, 0x78);
        cGA     = RGB(0xc0, 0x2f, 0x2f);
        cGB     = RGB(0xa8, 0x6f, 0x00);
        cGC     = RGB(0x1d, 0x86, 0x50);
        cGreen  = RGB(0x2a, 0x9d, 0x63);
        cCyan   = RGB(0x0b, 0x6a, 0xa3);
        cGold   = RGB(0x8a, 0x5f, 0x00);
        cDark   = RGB(0xb4, 0xbb, 0xcf);
        cLock   = RGB(0xb0, 0x3c, 0x3c);
        cHere   = RGB(0xf0, 0xd9, 0x8c);     /* the course you are visiting now */
    } else {
        cBg     = RGB(0x1b, 0x1e, 0x2a);
        cBg2    = RGB(0x22, 0x26, 0x36);
        cPanel  = RGB(0x25, 0x29, 0x3a);
        cRow    = RGB(0x2d, 0x32, 0x46);
        cSel    = RGB(0x3b, 0x6e, 0x5a);
        cCursor = RGB(0x4a, 0x5c, 0x96);
        cText   = RGB(0xf2, 0xf2, 0xf2);
        cDim    = RGB(0x80, 0x87, 0x9c);
        cGA     = RGB(0xff, 0x6b, 0x6b);
        cGB     = RGB(0xff, 0xd1, 0x66);
        cGC     = RGB(0x6b, 0xd4, 0x9a);
        cGreen  = RGB(0x3c, 0xb3, 0x71);
        cCyan   = RGB(0x5a, 0xc8, 0xfa);
        cGold   = RGB(0xff, 0xd7, 0x5e);
        cDark   = RGB(0x14, 0x16, 0x1f);
        cLock   = RGB(0xc2, 0x6a, 0x6a);   /* locked course / nothing unlocked has it */
        cHere   = RGB(0x6b, 0x55, 0x1f);   /* the course you are visiting now */
    }
    cRed  = RGB(0xd8, 0x2f, 0x3f);
    cRed2 = RGB(0x8e, 0x1c, 0x2b); themeApply();
}


/* ---------- text ---------- */
/* align: 0 left, 1 right (x is the right edge), 2 centered.
   maxw > 0 shrinks the text so it never gets wider than maxw. */
static float txZ = Z_FG;
                            /* depth of the text being drawn (raised for text on top of a Z_TOP panel) */
static void tx(int align, float x, float y, float s, float maxw, u32 col, const char *fmt, ...) {
    char b[200];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(b, sizeof(b), fmt, ap);
    va_end(ap);
    C2D_Text t;
    C2D_TextParse(&t, tbuf, b);
    C2D_TextOptimize(&t);
    float w, h;
    if (col == cText && y < 21) col = cOn;          /* header bars are red in both themes */
    s *= bigText == 1 ? 1.28f : bigText == 2 ? 1.20f : 1.12f;                   /* everything is a little larger than the base sizes */
    C2D_TextGetDimensions(&t, s, s, &w, &h);
    float lim = maxw;
    {                                                 /* larger text must still fit its screen */
        float room = (align == 1) ? x : (align == 2) ? 2 * (x < curScrW - x ? x : curScrW - x) : curScrW - x;
        room -= 3;
        if (room < 8) room = 8;
        if (lim <= 0 || room < lim) lim = room;
    }
    if (lim > 0 && w > lim) { s = s * lim / w; h = h * lim / w; w = lim; }
    if (align == 1) x -= w;
    else if (align == 2) x -= w / 2;
    if (y > 150.0f && y + h > 239.0f) { y = 239.0f - h; } C2D_DrawText(&t, C2D_WithColor, x, y, txZ, s, s, col);
}

#define T(x, y, s, col, ...)        tx(0, (x), (y), (s), 0, (col), __VA_ARGS__)
#define TR(x, y, s, col, ...)       tx(1, (x), (y), (s), 0, (col), __VA_ARGS__)
#define TC(x, y, s, col, ...)       tx(2, (x), (y), (s), 0, (col), __VA_ARGS__)
#define TF(x, y, s, mw, col, ...)   tx(0, (x), (y), (s), (mw), (col), __VA_ARGS__)
#define TRF(x, y, s, mw, col, ...)  tx(1, (x), (y), (s), (mw), (col), __VA_ARGS__)


static const char *dexNameOf(int sp);

static void headerBar(float h) {
    C2D_DrawRectangle(0, 0, Z_PANEL, 400, h, cRed, cRed, cRed2, cRed2);
}
#define HG_DEX       0x12B8      /* Pokedex: u32 magic, then the caught flags (0x40 bytes) */


static unsigned crc16ccitt(const unsigned char *d, size_t n) {
    unsigned top = 0xFF, bot = 0xFF;
    for (size_t i = 0; i != n; i++) {
        unsigned x = d[i] ^ top;
        x ^= x >> 4;
        top = (bot ^ (x >> 3) ^ (x << 4)) & 0xFF;
        bot = (x ^ (x << 5)) & 0xFF;
    }
    return (top << 8) | bot;
}

static unsigned long rd32(const unsigned char *p) {
    return (unsigned long)p[0] | ((unsigned long)p[1] << 8) | ((unsigned long)p[2] << 16) | ((unsigned long)p[3] << 24);
}

static unsigned rd16(const unsigned char *p) { return (unsigned)p[0] | ((unsigned)p[1] << 8); }


/* 1 if counter a is newer than b, -1 if older, 0 if equal */
static int cmpCounter(unsigned long a, unsigned long b) {
    if (a == 0xFFFFFFFFul && b != 0xFFFFFFFEul) return -1;
    if (b == 0xFFFFFFFFul && a != 0xFFFFFFFEul) return 1;
    return (a > b) - (a < b);
}

/* English names of every Generation 1-4 species */

static const char *dexNameOf(int sp) {
    return (sp >= 1 && sp <= NSPEC) ? speciesNames[sp - 1] : NULL;
}


/* ----- card SPI read (flash save chips only) ----- */
static Result spiXfer(int ir, void *cmd, u32 cmdSize, void *ans, u32 ansSize) {
    u8 t4 = pxiDevMakeTransferOption(BAUDRATE_4MHZ, BUSMODE_1BIT), t1 = pxiDevMakeTransferOption(BAUDRATE_1MHZ, BUSMODE_1BIT);
    u64 waitOp = pxiDevMakeWaitOperation(WAIT_NONE, DEASSERT_NONE, 0);
    u64 hf = 0;
    PXIDEV_SPIBuffer head = { &hf, ir ? 1U : 0U, ir ? t1 : t4, waitOp };
    PXIDEV_SPIBuffer c = { cmd, cmdSize, t4, waitOp };
    PXIDEV_SPIBuffer a = { ans, ansSize, t4, waitOp };
    PXIDEV_SPIBuffer n = { NULL, 0U, t4, waitOp };
    PXIDEV_SPIBuffer foot = { &hf, 0U, t4, waitOp };
    return PXIDEV_SPIMultiWriteRead(&head, &c, &a, &n, &n, &foot);
}


static int spiWaitIdle(int ir) {
    for (int i = 0; i != 1000; i++) {
        u8 cmd = 5, sr = 0xFF;
        if (R_FAILED(spiXfer(ir, &cmd, 1, &sr, 1))) return 0;
        if (!(sr & 1)) return 1;
    }
    return 0;
}

static int svBoxOk = 0; static int svDexOff = 0x1328, svTrOff = 0x68, svPartyOff = 0xA0; static int svNat(void);




/* --- Pokemon (PK4) --- */
typedef struct {
    int species, item, level, hp, maxhp, egg, shiny, ok;
    unsigned long exp, pid;
    int moves[4];
    char nick[24], ot[24];
    int nature, ability, friendship, iv[6], ev[6], tid, sid, ball, metLoc, metLv, gender;   /* gender: 0 male, 1 female, 2 none */
} Mon;


/* Gen 4 text -> plain ASCII (letters, digits and common punctuation; anything else becomes '?') */
static const unsigned char g4tab[0x1F0] = {0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,46,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,48,49,50,51,52,53,54,55,56,57,65,66,67,68,69,70,71,72,73,74,75,76,77,78,79,80,81,82,83,84,85,86,87,88,89,90,97,98,99,100,101,102,103,104,105,106,107,108,109,110,111,112,113,114,115,116,117,118,119,120,121,122,65,65,65,65,65,65,0,67,69,69,69,69,73,73,73,73,0,78,79,79,79,79,79,0,0,85,85,85,85,89,0,0,97,97,97,97,97,97,0,99,101,101,101,101,105,105,105,105,0,110,111,111,111,111,111,0,0,117,117,117,117,121,0,121,0,0,83,115,0,0,0,0,0,36,0,0,33,63,44,46,46,0,47,39,39,34,34,0,0,0,40,41,77,70,43,45,42,35,61,38,126,58,59,0,0,0,0,0,0,0,0,0,0,64,0,37,0,0,0,0,0,42,42,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,95,0,0,0,0,0,0}; static void g4text(const unsigned char *p, int nWords, char *out, int outN) {
    int n = 0;
    for (int i = 0; i != nWords && n < outN - 1; i++) {
        unsigned v = rd16(p + 2 * i);
        if (v == 0xFFFF || v == 0) break;
        char c = '?';
        if (v >= 0x121 && v <= 0x12A) c = (char)('0' + (v - 0x121));
        else if (v >= 0x12B && v <= 0x144) c = (char)('A' + (v - 0x12B));
        else if (v >= 0x145 && v <= 0x15E) c = (char)('a' + (v - 0x145));
        else if (v == 0x1DE) c = ' ';
        else if (v == 0x1AB) c = '!';
        else if (v == 0x1AC) c = '?';
        else if (v == 0x1AD) c = ',';
        else if (v == 0x1AE) c = '.';
        else if (v == 0x1B1) c = '/';
        else if (v == 0x1B3) c = '\'';
        else if (v == 0x1BE) c = '-';
        else if (v == 0x1BB || v == 0x246D) c = 'M';
        else if (v == 0x1BC || v == 0x246E) c = 'F';
        else if (v < 0x1F0 && g4tab[v]) c = (char)g4tab[v];
        out[n++] = c;
    }
    out[n] = 0;
}


static const char growthOf[] =
    "WWWWWWWWWMMMMMMWWWMMMMMMMMMMWWWWWWFFMMFFMMWWWMMMMMMMMMMMMSSW"
    "WWWWWWWWWWWSSWWWMMMMMMMMMMMMMSSWWWMMMMMMMSSMMMMMMMSSFMMMMMMS"
    "SMMMMMSSSSSMMMMMMMMMMSSSSSSSSSWWWWWWWWWWMMMMFFFFMSSMFFFFMMWW"
    "WWFFMWWWWFWWMMMMMWMFMMMMMMWMFFMMWSWMMMMSSFMMFSSSSMMMMSFMMMMM"
    "SFSSSSSSSSWWWWWWWWWWMMMMMMMMMWWWWWWWWMMSSSMMLLSSSEEEWWWLLFMF"
    "FWFSSSMMSSMMELWLLSSLLMMMFFFWWWWWEEELFFMMLLMMEEEEEEMWFFFFSFWM"
    "MMWWWEEESFSSSSSSSSSSSSSSSSWWWWWWWWWWWWMMWWWWWWWEEEEMMMWWMMMM"
    "MMMFLLMMFWFFFMMMMMMFWMSSSSWWSSSSMMSEESSSWMMSMMMFMMMWSMSMFMMS"
    "SSSSSSSSSSSWS";


/* experience needed for level n; g: S slow, M medium fast, F fast, W medium slow, E erratic, L fluctuating */
static long expForLevel(char g, long n) {
    long n3 = n * n * n;
    switch (g) {
    case 'F': return 4 * n3 / 5;
    case 'M': return n3;
    case 'W': return 6 * n3 / 5 - 15 * n * n + 100 * n - 140;
    case 'S': return 5 * n3 / 4;
    case 'E':
        if (n <= 50) return n3 * (100 - n) / 50;
        if (n <= 68) return n3 * (150 - n) / 100;
        if (n <= 98) return n3 * ((1911 - 10 * n) / 3) / 500;
        return n3 * (160 - n) / 100;
    default: /* L */
        if (n <= 15) return n3 * ((n + 1) / 3 + 24) / 50;
        if (n <= 35) return n3 * (n + 14) / 50;
        return n3 * (n / 2 + 32) / 50;
    }
}

static int levelFromExp(int species, unsigned long exp) {
    char g = (species >= 1 && species <= 493) ? growthOf[species - 1] : 'M';
    int lv = 1;
    for (int n = 2; n <= 100; n++) if ((long)exp >= expForLevel(g, n)) lv = n;
    return lv;
}


/* decodes a stored (136 byte) or party (236 byte) Pokemon. Returns 1 if it holds a valid Pokemon */
static int pk4Decode(const unsigned char *p, int party, Mon *m) {
    static const char *order[24] = { "ABCD","ABDC","ACBD","ACDB","ADBC","ADCB","BACD","BADC","BCAD","BCDA","BDAC","BDCA",
                                     "CABD","CADB","CBAD","CBDA","CDAB","CDBA","DABC","DACB","DBAC","DBCA","DCAB","DCBA" };
    memset(m, 0, sizeof(*m));
    unsigned long pid = rd32(p);
    unsigned cs = rd16(p + 6), sum = 0, w[64], pl[64];
    unsigned long s = cs;
    for (int i = 0; i != 64; i++) {
        s = (s * 0x41C64E6Dul + 0x6073ul) & 0xFFFFFFFFul;
        w[i] = rd16(p + 8 + 2 * i) ^ (unsigned)(s >> 16);
        sum = (sum + w[i]) & 0xFFFF;
    }
    if (sum != cs) return 0;
    int sv = (int)(((pid >> 13) & 31) % 24);
    for (int i = 0; i != 4; i++) {
        int b = order[sv][i] - 'A';
        for (int j = 0; j != 16; j++) pl[b * 16 + j] = w[i * 16 + j];
    }
    m->species = (int)pl[0];
    if (m->species < 1 || m->species > NSPEC) return 0;
    m->item = (int)pl[1];
    m->shiny = (((pl[2] ^ pl[3]) ^ (pid >> 16) ^ (pid & 0xFFFF)) & 0xFFFF) < 8;
    m->exp = (unsigned long)pl[4] | ((unsigned long)pl[5] << 16);
    for (int i = 0; i != 4; i++) m->moves[i] = (int)pl[16 + i];
    m->egg = (int)((pl[25] >> 14) & 1);              /* bit 30 of the IV word */
    unsigned char nb[22];
    for (int i = 0; i != 11; i++) { nb[2 * i] = (unsigned char)(pl[32 + i] & 255); nb[2 * i + 1] = (unsigned char)(pl[32 + i] >> 8); }
    g4text(nb, 11, m->nick, sizeof(m->nick));
    m->level = levelFromExp(m->species, m->exp);
    {   /* details, by byte offset in the PK4 structure */
        unsigned char pb[128];
        for (int i = 0; i != 64; i++) { pb[2 * i] = (unsigned char)(pl[i] & 255); pb[2 * i + 1] = (unsigned char)(pl[i] >> 8); }
        #define PB(o) pb[(o) - 8]
        m->pid = pid; m->tid = (int)pl[2]; m->sid = (int)pl[3];
        m->friendship = PB(0x14); m->ability = PB(0x15);
        for (int i = 0; i != 6; i++) m->ev[i] = PB(0x18 + i);
        unsigned long ivw = (unsigned long)pl[24] | ((unsigned long)pl[25] << 16);
        for (int i = 0; i != 6; i++) m->iv[i] = (int)((ivw >> (5 * i)) & 31);
        m->nature = (int)(pid % 25);
        m->gender = (PB(0x40) & 4) ? 2 : ((PB(0x40) >> 1) & 1);
        m->ball = PB(0x86) ? PB(0x86) : PB(0x83);
        m->metLv = PB(0x84) & 0x7F;
        int game = PB(0x5F);
        m->metLoc = (game == 7 || game == 8 || game == 12) ? (PB(0x46) | (PB(0x47) << 8)) : (PB(0x80) | (PB(0x81) << 8));
        unsigned char ob[16];
        for (int i = 0; i != 8; i++) { ob[2 * i] = (unsigned char)(pl[48 + i] & 255); ob[2 * i + 1] = (unsigned char)(pl[48 + i] >> 8); }
        g4text(ob, 8, m->ot, sizeof(m->ot));
        #undef PB
    }
    if (party) {
        unsigned long q = pid;
        unsigned x[6];
        for (int i = 0; i != 6; i++) {
            q = (q * 0x41C64E6Dul + 0x6073ul) & 0xFFFFFFFFul;
            x[i] = rd16(p + 0x88 + 2 * i) ^ (unsigned)(q >> 16);
        }
        int lv = (int)(x[2] & 255);                 /* 0x8C */
        if (lv >= 1 && lv <= 100) m->level = lv;
        m->hp = (int)x[3]; m->maxhp = (int)x[4];    /* 0x8E, 0x90 */
    }
    m->ok = 1;
    return 1;
}


/* --- rows shown on the top screen --- */
typedef struct { char l[64]; char r[32]; u32 col; int hdr, sp, shiny, mon, ic, wp, sx; } IRow;
   /* sx: Story entry number + 1 */
#define MAX_IROWS 560
static IRow ir[MAX_IROWS] __attribute__((unused));
   /* extRet: Filters / Settings were opened from Game save tools; pwRet: the Pokewalker pages were opened from Game save tools */
static int dxFromSave = 0;
   /* infoMenu: the section menu is showing; dxFromSave: Pokedex opened from the save dex */
static void dxOpenSave(void);


/* forms seen, from the Pokedex block (Unown list, 2-4 bit form fields) */
static int dexFormCount(const unsigned char *d, int ofs, int bits, int n, int is32) {
    unsigned long v = is32 ? rd32(d + ofs) : d[ofs];
    int mask = 0xFF >> (8 - bits), c = 0;
    for (int i = 0; i != n; i++) if ((int)((v >> (i * bits)) & mask) != mask) c++;
    return c;
}





typedef struct { const char *name; short x, y; unsigned char kind, region; unsigned short first, n; } MapLoc;

typedef struct { unsigned short sp; unsigned char lo, hi, rate, method, vt, cond, area; } MapEnc;
#include "game_data.h"


/* time of day for the pictures: 0 Auto (3DS clock), 1 Morning, 2 Day, 3 Evening, 4 Night */
#define TOD_FILE SAVE_DIR "/tod.cfg"
static int todSet = -1;

static void todLoad(void) {
    if (todSet >= 0) return;
    todSet = 0;
    FILE *f = fopen(TOD_FILE, "rb");
    if (f) { int c = fgetc(f); if (c >= 0 && c <= 4) todSet = c; fclose(f); }
}

/* the band in use now: 1 morning, 2 day, 3 evening, 4 night (game bands) */
static int todNow(void) {
    todLoad();
    if (todSet) return todSet;
    time_t t = time(NULL);
    struct tm *lt = localtime(&t);
    int h = lt ? lt->tm_hour : 12;
    return h >= 4 && h < 10 ? 1 : (h >= 10 && h < 18 ? 2 : (h >= 18 && h < 20 ? 3 : 4));
}


/* JEDEC id of a 512 KB / 1 MB flash save chip, or 0 if there isn't one */
static unsigned long spiProbe(int ir) {
    u8 cmd = 0x9F, id[3] = { 0, 0, 0 }, rs = 5, sr = 0xFF;
    if (!spiWaitIdle(ir)) return 0;
    if (R_FAILED(spiXfer(ir, &cmd, 1, id, 3))) return 0;
    if (R_FAILED(spiXfer(ir, &rs, 1, &sr, 1))) return 0;
    unsigned long j = ((unsigned long)id[0] << 16) | ((unsigned long)id[1] << 8) | id[2];
    if ((sr & 0xFD) != 0) return 0;
    return (j == 0x204013 || j == 0x621100 || j == 0x208013 || j == 0x204014) ? j : 0;
}


static Result spiReadSave(int ir, u32 off, u8 *buf, u32 size) {
    for (u32 pos = 0; pos < size; pos += 0x1000) {
        u32 n = size - pos < 0x1000 ? size - pos : 0x1000, a = off + pos;
        u8 cmd[4] = { 3, (u8)(a >> 16), (u8)(a >> 8), (u8)a };
        if (!spiWaitIdle(ir)) return -1;
        Result r = spiXfer(ir, cmd, 4, buf + pos, n);
        if (R_FAILED(r)) return r;
    }
    return 0;
}


/* flashes the notification LED through the rainbow three times (used when a save has been imported); silently does nothing when the LED can't be reached */
static int ledOk = -1, ledDefer = 0, ledWait = 0;
   /* ledDefer: at launch the flash waits until the app has been running a moment */
static void ledFlash(void) {
    if (ledDefer) { ledWait = 75; return; }
    if (ledOk < 0) ledOk = R_SUCCEEDED(mcuHwcInit()) ? 1 : 0;
    if (ledOk != 1) return;
    /* the pattern is 100 bytes: delay, smoothing, loopDelay, blinkSpeed, then 32 red, 32 green and 32 blue values
       (built as plain bytes so it works with every libctru version, whatever the struct is called).
       Three colour cycles of 10 steps each at a calmer pace, then dark for the last 2 steps. */
    unsigned char p[100];
    memset(p, 0, sizeof p);
    p[0] = 24; p[1] = 0x10; p[2] = 0xFF; p[3] = 0;
    for (int i = 0; i != 30; i++) {
        float h = (float)(i % 10) / 10.0f * 6.0f;          /* hue 0..6 around the colour wheel */
        int k = (int)h;
        float f = h - (float)k;
        unsigned char up = (unsigned char)(f * 255.0f), dn = (unsigned char)((1.0f - f) * 255.0f), r, g, b;
        switch (k) {
        case 0: r = 255; g = up; b = 0; break;
        case 1: r = dn; g = 255; b = 0; break;
        case 2: r = 0; g = 255; b = up; break;
        case 3: r = 0; g = dn; b = 255; break;
        case 4: r = up; g = 0; b = 255; break;
        default: r = 255; g = 0; b = dn; break;
        }
        p[4 + i] = r; p[4 + 32 + i] = g; p[4 + 64 + i] = b;
    }
    MCUHWC_SetInfoLedPattern((const void *)p);
}
#define DEX_FILE "romfs:/pokedex.bin"
#define DEXSPR_FILE "romfs:/dexspr.bin"
enum { DX_LIST_ROWS = 8, DX_ROWS = 8 }; static int dxSel = 1, dxScr = 0, dxDetail = 0, dxPage = 0, dxPgScr = 0, dxSlot = 0, dxTexSlot = -1, dxTexOk = 0;

static u8 *dxBin = NULL;

static size_t dxLen = 0;

static const char *dxErr = ""; static char ioMsg[160];

static u8 *dxSprTab = NULL;
          /* slot table of dexspr.bin: 20 bytes per slot */
static int dxNSlots = 0;

static short dxSlotFirst[(NSPEC + 2)], dxSlotN[(NSPEC + 2)], dxPre[(NSPEC + 2)];

static C3D_Tex dxTex[2];

static const char *const dxTypeName[18] = { "Normal", "Fighting", "Flying", "Poison", "Ground", "Rock", "Bug", "Ghost", "Steel", "???", "Fire", "Water", "Grass", "Electric", "Psychic", "Ice", "Dragon", "Dark" };

static const char *const dxEggName[16] = { "-", "Monster", "Water 1", "Bug", "Flying", "Field", "Fairy", "Grass", "Human-Like", "Water 3", "Mineral", "Amorphous", "Water 2", "Ditto", "Dragon", "No Eggs" };

static const char *const dxGrowName[6] = { "Medium Fast", "Erratic", "Fluctuating", "Medium Slow", "Fast", "Slow" };

static const char *const dxStatName[6] = { "HP", "Attack", "Defense", "Speed", "Sp. Atk", "Sp. Def" };

static const char *const dxCatName[3] = { "Phys", "Spec", "Status" };

static u32 dxTypeCol(int t) {
    static const unsigned char c[18][3] = { {168,168,120}, {192,48,40}, {168,144,240}, {160,64,160}, {224,192,104}, {184,160,56}, {168,184,32}, {112,88,152}, {184,184,208}, {104,160,144},
                                            {240,128,48}, {104,144,240}, {120,200,80}, {248,208,48}, {248,88,136}, {152,216,216}, {112,56,248}, {112,88,72} };
    if (t < 0 || t > 17) t = 9;
    return C2D_Color32(c[t][0], c[t][1], c[t][2], 255);
}

static u16 dxRd16(const u8 *p) { return (u16)(p[0] | (p[1] << 8)); }

static const u8 *dxRec(int sp) {
    if (!dxBin || sp < 1 || sp > NSPEC) return NULL;
    return dxBin + 10 + 4 * NSPEC + (size_t)(dxBin[10 + 4 * (sp - 1)] | (dxBin[11 + 4 * (sp - 1)] << 8) | (dxBin[12 + 4 * (sp - 1)] << 16) | ((size_t)dxBin[13 + 4 * (sp - 1)] << 24));
}

static int dxAb(const u8 *r, int a) { return a < 2 ? r[8 + a] : (r[18] >> 4) | ((r[19] >> 4) << 4); }
static const u8 *dxTmList(void) { return dxBin + (dxBin[6] | (dxBin[7] << 8) | (dxBin[8] << 16) | ((size_t)dxBin[9] << 24)); }

static const u8 *dxMoveTab(void) { return dxTmList() + 2 * NTMS; }

/* offsets inside a record */
#define DX_LVL 37
static const u8 *dxLvlMoves(const u8 *r, int *n) { *n = r[DX_LVL]; return r + DX_LVL + 1; }

static const u8 *dxEggMoves(const u8 *r, int *n) { int a; const u8 *p = dxLvlMoves(r, &a); p += 3 * a; *n = p[0]; return p + 1; }

static const u8 *dxEvos(const u8 *r, int *n) { int a, b; const u8 *p = dxEggMoves(r, &a); p += 2 * a; (void)b; *n = p[0]; return p + 1; }

static int dxSprMask = 1;   /* sprite set: 1 Platinum, 2 Diamond / Pearl (slot byte 2 holds the games a picture belongs to) */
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
static int dxLoad(void) {
    if (dxBin) return 1;
    FILE *f = fopen(DEX_FILE, "rb");
    if (!f) { dxErr = "pokedex.bin is missing from the app"; return 0; }
    fseek(f, 0, SEEK_END); long n = ftell(f); fseek(f, 0, SEEK_SET);
    u8 *b = (u8 *)malloc((size_t)n);
    size_t got = b ? fread(b, 1, (size_t)n, f) : 0; if (!b || got != (size_t)n || memcmp(b, "DPX1", 4) != 0) { snprintf(ioMsg, sizeof ioMsg, "pokedex.bin: size %ld, mem %s, read %lu, head %02X%02X%02X%02X, err %d", n, b ? "ok" : "FAIL", (unsigned long)got, b ? b[0] : 0, b ? b[1] : 0, b ? b[2] : 0, b ? b[3] : 0, errno); fclose(f); free(b); dxErr = ioMsg; return 0; }
    fclose(f);
    dxBin = b; dxLen = (size_t)n;
    memset(dxPre, 0, sizeof dxPre);
    for (int sp = 1; sp <= NSPEC; sp++) {
        int ne; const u8 *e = dxEvos(dxRec(sp), &ne);
        for (int i = 0; i != ne; i++) { int t = dxRd16(e); if (t >= 1 && t <= NSPEC && !dxPre[t]) dxPre[t] = (short)sp; e += 3 + e[2]; }
    }
    f = fopen(DEXSPR_FILE, "rb");
    memset(dxSlotFirst, 0, sizeof dxSlotFirst); memset(dxSlotN, 0, sizeof dxSlotN);
    if (f) {
        u8 hd[8];
        if (fread(hd, 1, 8, f) == 8 && !memcmp(hd, "DSP2", 4)) {
            int ns = hd[4] | (hd[5] << 8);
            u8 *t = (u8 *)malloc((size_t)ns * 20);
            if (t && fread(t, 1, (size_t)ns * 20, f) == (size_t)ns * 20) {
                dxSprTab = t; dxNSlots = ns;
                dxSprIndex();
            } else free(t);
        }
        fclose(f);
    }
    return 1;
}

static void dxFreeTex(void) {
    if (dxTexOk) { C3D_TexDelete(&dxTex[0]); C3D_TexDelete(&dxTex[1]); }
    dxTexOk = 0; dxTexSlot = -1;
}

/* build the two textures (normal, shiny) of one sprite slot */
static int dxBackView = 0;
           /* 0 front, 1 back */
static void dxLoadSprite(int slot) {
    if (slot * 2 + dxBackView == dxTexSlot) return;
    dxFreeTex();
    if (!dxSprTab || slot < 0 || slot >= dxNSlots) return;
    FILE *f = fopen(DEXSPR_FILE, "rb");
    if (!f) return;
    u32 off = (u32)(dxSprTab[slot * 20 + 14] | (dxSprTab[slot * 20 + 15] << 8) | (dxSprTab[slot * 20 + 16] << 16) | ((u32)dxSprTab[slot * 20 + 17] << 24));
    static u8 buf[6464];
    int ok = fseek(f, (long)off, SEEK_SET) == 0 && fread(buf, 1, sizeof buf, f) == sizeof buf;
    fclose(f);
    if (!ok) return;
    if (!C3D_TexInit(&dxTex[0], 128, 128, GPU_RGBA5551)) return;
    if (!C3D_TexInit(&dxTex[1], 128, 128, GPU_RGBA5551)) { C3D_TexDelete(&dxTex[0]); return; }
    for (int k = 0; k != 2; k++) {
        u16 pal[16];
        const u8 *pix4 = buf + (dxBackView ? 3200 : 0);
        for (int i = 0; i != 16; i++) {
            u16 v = dxRd16(buf + 6400 + 32 * k + 2 * i);
            pal[i] = (u16)(((v & 31) << 11) | (((v >> 5) & 31) << 6) | (((v >> 10) & 31) << 1) | 1);
        }
        u16 *dst = (u16 *)dxTex[k].data;
        memset(dst, 0, 128 * 128 * 2);
        for (int y = 0; y != 80; y++) for (int x = 0; x != 80; x++) {
            int j = y * 80 + x, v = (pix4[j >> 1] >> ((j & 1) * 4)) & 15;
            if (!v) continue;
            int m = (x & 1) | ((y & 1) << 1) | ((x & 2) << 1) | ((y & 2) << 2) | ((x & 4) << 2) | ((y & 4) << 3);
            dst[((y >> 3) * 16 + (x >> 3)) * 64 + m] = pal[v];
        }
        GSPGPU_FlushDataCache(dst, 128 * 128 * 2);
        C3D_TexSetFilter(&dxTex[k], GPU_NEAREST, GPU_NEAREST);
        C3D_TexSetWrap(&dxTex[k], GPU_CLAMP_TO_EDGE, GPU_CLAMP_TO_EDGE);
    }
    dxTexOk = 1; dxTexSlot = slot * 2 + dxBackView;
}

static void dxDrawSprite(int k, float x, float y, float z) {
    if (!dxTexOk) return;
    Tex3DS_SubTexture sub;
    sub.width = 80; sub.height = 80;
    sub.left = 0.0f; sub.right = 80.0f / 128; sub.top = 1.0f; sub.bottom = 1.0f - 80.0f / 128;
    C2D_Image img = { &dxTex[k], &sub };
    C2D_DrawImageAt(img, x, y, Z_ROW, NULL, z, z);
}

static int dxPicIdx(void) { int n = dxSlotN[dxSel] * 2; return n ? (dxSlot % n + n) % n : 0; }

static int dxSlotCur(void) { if (!dxSlotN[dxSel]) return -1; dxBackView = dxPicIdx() & 1; return dxSlotFirst[dxSel] + dxPicIdx() / 2; }

static const char *dxSlotLabel(int slot) {
    static char b[16];
    memcpy(b, dxSprTab + slot * 20 + 3, 11); b[11] = 0;
    return b[0] == 'F' && b[1] == ':' ? b + 2 : b;
}

/* version of the wild encounters: 1 HG only, 2 SS only, 3 both, 0 not wild */
static unsigned char dxVerC[(NSPEC + 2)], dxVerOk;

static const char *dxVerName(int m) {
    static char b[48];
    if (m == VALL) return "all versions";
    b[0] = 0;
    for (int i = 0; i != NVER; i++) if (m & (1 << i)) { size_t n = strlen(b); snprintf(b + n, sizeof b - n, "%s%s", n ? "/" : "", i == 0 ? VN1 : i == 1 ? VN2 : VN3); }
    return b;
}
static int dxVersion(int sp) {
    if (sp < 0 || sp > NSPEC) return 0;
    if (!dxVerOk) {                                   /* one pass over mapEnc, then a table lookup */
        for (int i = 0; i != NUM_MAPENC; i++) if (mapEnc[i].sp <= NSPEC) dxVerC[mapEnc[i].sp] |= (mapEnc[i].vt & VALL) ? (mapEnc[i].vt & VALL) : VALL;
        dxVerOk = 1;
    }
    return dxVerC[sp];
}

static int dxAct = 0, dxActId = 0, dxAux = 0, dxAuxId = 0, dxCur = 0, dxFilt = 0, dxMvType = -1, dxSave = 0;

static void dxCurFix(void);

static int dxCaught(int sp), dxSeen(int sp);

typedef struct { char l[56]; char r[40]; u32 col; short hdr, act; int id; } DxRow;

#define DX_MAXROWS 1400
static DxRow dxr[DX_MAXROWS];

static int dxN = 0;

static void dxAdd(u32 col, int hdr, const char *l, const char *fmt, ...) {
    if (dxN >= DX_MAXROWS) return;
    DxRow *r = &dxr[dxN++];
    snprintf(r->l, sizeof r->l, "%s", l);
    r->r[0] = 0;
    if (fmt) { va_list ap; va_start(ap, fmt); vsnprintf(r->r, sizeof r->r, fmt, ap); va_end(ap); }
    r->col = col; r->hdr = (short)hdr; r->act = (short)dxAct; r->id = dxActId;
    dxAct = 0; dxActId = 0;
}

static void dxMoveRow(u32 col, const char *pre, int mv) {
    char l[56];
    snprintf(l, sizeof l, "%s%s", pre, mv > 0 && mv < (NMOVE + 1) ? moveNames[mv] : "?");
    const u8 *m = dxMoveTab() + 5 * mv;
    if (mv > 0 && mv < (NMOVE + 1)) {
        char pw[8], ac[8];
        if (m[2]) snprintf(pw, sizeof pw, "%d", m[2]); else snprintf(pw, sizeof pw, "-");
        if (m[3]) snprintf(ac, sizeof ac, "%d", m[3]); else snprintf(ac, sizeof ac, "-");
        dxAct = 1; dxActId = mv;
        dxAdd(col, 0, l, "%s %s %s %s %dpp", dxTypeName[m[0] > 17 ? 9 : m[0]], dxCatName[m[1] > 2 ? 2 : m[1]], pw, ac, m[4]);
    } else dxAdd(col, 0, l, NULL);
}

static void dxFamily(int sp, int depth, int from) {
    char l[56];
    int ne; const u8 *e = dxEvos(dxRec(sp), &ne);
    snprintf(l, sizeof l, "%*s%s%s", depth * 2, "", sp == dxSel ? "> " : "", dexNameOf(sp));
    if (sp != dxSel) { dxAct = 3; dxActId = sp; }
    if (dxSave) dxAdd(sp == dxSel ? cGold : (dxCaught(sp) ? cGC : cText), 0, l, "#%03d  %s", sp, dxCaught(sp) ? "caught" : dxSeen(sp) ? "seen" : "");
    else dxAdd(sp == dxSel ? cGold : cText, 0, l, from ? "#%03d" : "#%03d", sp);
    for (int i = 0; i != ne; i++) {
        int t = dxRd16(e), n = e[2];
        char tx[48]; memcpy(tx, e + 3, n < 47 ? n : 47); tx[n < 47 ? n : 47] = 0;
        snprintf(l, sizeof l, "%*s-> %s", depth * 2 + 1, "", tx);
        dxAdd(cDim, 0, l, NULL);
        if (t >= 1 && t <= NSPEC) dxFamily(t, depth + 1, 1);
        e += 3 + n;
    }
}
#define DEXFLV_FILE "romfs:/dexflv.bin"
static u8 *dxFlv = NULL;

static int dxFlvTried = 0;

/* kind: 0 HeartGold entry, 1 SoulSilver entry, 2 move, 3 ability */
static const char *dxFlvTxt(int kind, int i) {
    static const int base[4] = { 0, (NSPEC + 1), (2 * (NSPEC + 1)), (2 * (NSPEC + 1) + NMOVE + 1) }, cnt[4] = { (NSPEC + 1), (NSPEC + 1), (NMOVE + 1), (NABIL + 1) };
    if (!dxFlvTried) {
        dxFlvTried = 1;
        FILE *f = fopen(DEXFLV_FILE, "rb");
        if (f) {
            fseek(f, 0, SEEK_END); long n = ftell(f); fseek(f, 0, SEEK_SET);
            u8 *b = (u8 *)malloc((size_t)n);
            if (b && fread(b, 1, (size_t)n, f) == (size_t)n && n > 10 + 4 * NFLV && !memcmp(b, "DFL1", 4)) dxFlv = b; else free(b);
            fclose(f);
        }
    }
    if (!dxFlv || kind < 0 || kind > 3 || i < 0 || i >= cnt[kind]) return "";
    const u8 *t = dxFlv + 10 + 4 * (base[kind] + i);
    u32 o = (u32)(t[0] | (t[1] << 8) | (t[2] << 16) | ((u32)t[3] << 24));
    return (const char *)(dxFlv + 10 + 4 * NFLV + o);
}

/* adds text broken into rows of at most w characters */
static void dxWrap(u32 col, const char *txt, int w) { w = w * 19 / 25;
    int n = (int)strlen(txt), p = 0;
    while (p < n) {
        int e = p + w;
        if (e >= n) e = n; else { while (e > p && txt[e] != ' ') e--; if (e == p) e = p + w; }
        char l[56]; int len = e - p; if (len > 55) len = 55;
        memcpy(l, txt + p, (size_t)len); l[len] = 0;
        dxAdd(col, 0, l, NULL);
        p = e; while (txt[p] == ' ') p++;
    }
}

/* who hands over a gift Pokemon and where, shown under the gift rows of the WHERE page */
static const char *dxGiftNote(int sp, const char *loc, int area) {
    const char *a = area ? mapAreaName[area] : "";
    if (!strcmp(loc, "New Bark Town")) return "Professor Elm's lab: choose one of the three Poke Balls on the table.";
    if (!strcmp(loc, "Pallet Town")) return "Professor Oak's lab: choose one of the three Poke Balls, after you beat Red.";
    if (!strcmp(loc, "Saffron City")) return "Silph Co.: the president gives you one Hoenn starter, after you beat Red and have a Kanto starter.";
    if (!strcmp(loc, "Pewter City")) return "Pewter Museum of Science: hand the matching fossil to the scientist to have it revived.";
    if (!strcmp(loc, "Celadon City")) return "Celadon Game Corner Prize Corner: trade in coins for it.";
    if (!strcmp(loc, "Violet City")) {
        if (sp == 175) return "Poke Mart: Elm's assistant gives you the Egg after you win the Zephyr Badge.";
        return "Pokemon Center: give the Ruins of Alph password to get an Egg (Mareep, Wooper or Slugma).";
    }
    if (!strcmp(loc, "Goldenrod City")) {
        if (!strcmp(a, "Bill's House")) return "Bill's house: Bill gives you Eevee.";
        if (!strcmp(a, "North Gate")) return "North Gate: an officer gives you a Spearow carrying a letter to deliver on Route 31.";
        return "Goldenrod Game Corner prize counter: trade in coins for it.";
    }
    if (!strcmp(loc, "Cianwood City")) return sp == 213 ? "Kirk's house: the Mania gives you Shuckle." : "Cianwood Pokemon Center: a visitor gives you Tentacool.";
    if (!strcmp(loc, "Mt. Mortar")) return "Lower cave: beat the Karate King and he gives you Tyrogue.";
    if (!strcmp(loc, "Dragon's Den")) return "Shrine in the den: the elder gives you a Dratini after you answer his questions.";
    return NULL;
}

/* type chart, generation IV: attacker, defender, 0 no effect / 1 not very effective / 2 super effective */
static const signed char dxChart[][3] = {
    {0,5,1},{0,8,1},{0,7,0},
    {10,10,1},{10,11,1},{10,12,2},{10,15,2},{10,6,2},{10,5,1},{10,16,1},{10,8,2},
    {11,10,2},{11,11,1},{11,12,1},{11,4,2},{11,5,2},{11,16,1},
    {13,11,2},{13,13,1},{13,12,1},{13,4,0},{13,2,2},{13,16,1},
    {12,10,1},{12,11,2},{12,12,1},{12,3,1},{12,4,2},{12,2,1},{12,6,1},{12,5,2},{12,16,1},{12,8,1},
    {15,10,1},{15,11,1},{15,12,2},{15,15,1},{15,4,2},{15,2,2},{15,16,2},{15,8,1},
    {1,0,2},{1,15,2},{1,3,1},{1,2,1},{1,14,1},{1,6,1},{1,5,2},{1,7,0},{1,17,2},{1,8,2},
    {3,12,2},{3,3,1},{3,4,1},{3,5,1},{3,7,1},{3,8,0},
    {4,10,2},{4,13,2},{4,12,1},{4,3,2},{4,2,0},{4,6,1},{4,5,2},{4,8,2},
    {2,13,1},{2,12,2},{2,1,2},{2,6,2},{2,5,1},{2,8,1},
    {14,1,2},{14,3,2},{14,14,1},{14,17,0},{14,8,1},
    {6,10,1},{6,12,2},{6,1,1},{6,3,1},{6,2,1},{6,14,2},{6,7,1},{6,17,2},{6,8,1},
    {5,10,2},{5,15,2},{5,1,1},{5,4,1},{5,2,2},{5,6,2},{5,8,1},
    {7,0,0},{7,14,2},{7,7,2},{7,17,1},{7,8,1},
    {16,16,2},{16,8,1},
    {17,1,1},{17,14,2},{17,7,2},{17,17,1},{17,8,1},
    {8,10,1},{8,11,1},{8,13,1},{8,15,2},{8,5,2},{8,8,1}
};

static int dxMul(int atk, int def) {   /* x4 scale: 0, 2 (half), 4, 8 */
    for (unsigned i = 0; i != sizeof dxChart / sizeof dxChart[0]; i++)
        if (dxChart[i][0] == atk && dxChart[i][1] == def) return dxChart[i][2] == 0 ? 0 : dxChart[i][2] == 1 ? 2 : 8;
    return 4;
}

static const unsigned char dxAtkTypes[17] = { 0, 1, 2, 3, 4, 5, 6, 7, 8, 10, 11, 12, 13, 14, 15, 16, 17 };

static int dxAbilIs(int id, const char *nm) { return id > 0 && id < 319 && !strcasecmp(abilityNames[id], nm); }

static void dxTypeRow(u32 col, const char *head, int mask) {
    char l[200]; int n = snprintf(l, sizeof l, "%s", head);
    int first = 1;
    for (int i = 0; i != 17; i++) if (mask & (1 << i)) { n += snprintf(l + n, sizeof l - (size_t)n, "%s%s", first ? "" : ", ", dxTypeName[dxAtkTypes[i]]); first = 0; }
    dxWrap(col, l, 50);
}

static void dxBuildMatch(const u8 *r) {
    int t1 = r[6] > 17 ? 9 : r[6], t2 = r[7] > 17 ? 9 : r[7];
    int g[5] = { 0, 0, 0, 0, 0 };   /* x4, x2, x1/2, x1/4, x0 */
    for (int i = 0; i != 17; i++) {
        int m = dxMul(dxAtkTypes[i], t1);
        if (t2 != t1) m = m * dxMul(dxAtkTypes[i], t2) / 4;
        if (m == 0) g[4] |= 1 << i; else if (m >= 16) g[0] |= 1 << i; else if (m == 8) g[1] |= 1 << i; else if (m == 2) g[2] |= 1 << i; else if (m == 1) g[3] |= 1 << i;
    }
    dxAdd(cGold, 1, "DAMAGE TAKEN", "%s%s%s", dxTypeName[t1], t2 != t1 ? " / " : "", t2 != t1 ? dxTypeName[t2] : "");
    static const char *const hd[5] = { "Takes x4 from", "Takes x2 from", "Takes x1/2 from", "Takes x1/4 from", "Immune to" };
    static const int ordr[5] = { 0, 1, 2, 3, 4 };
    int any = 0;
    for (int k = 0; k != 5; k++) if (g[ordr[k]]) { dxAdd(k < 2 ? cRed : k == 4 ? cCyan : cGC, 0, hd[k], NULL); dxTypeRow(cText, "  ", g[ordr[k]]); any = 1; }
    if (!any) dxAdd(cDim, 0, "Takes normal damage from everything.", NULL);
    int shown = 0;
    for (int a = 0; a != DXAB; a++) {
        int id = dxAb(r, a);
        if (!id || (a && id == r[8])) continue;
        const char *tx = NULL;
        if (dxAbilIs(id, "Levitate")) tx = "Immune to Ground moves.";
        else if (dxAbilIs(id, "Flash Fire")) tx = "Immune to Fire moves (and powers up its own).";
        else if (dxAbilIs(id, "Volt Absorb")) tx = "Immune to Electric moves (heals instead).";
        else if (dxAbilIs(id, "Motor Drive")) tx = "Immune to Electric moves (Speed up instead).";
        else if (dxAbilIs(id, "Water Absorb")) tx = "Immune to Water moves (heals instead).";
        else if (dxAbilIs(id, "Dry Skin")) tx = "Immune to Water (heals); Fire does x1.25.";
        else if (dxAbilIs(id, "Wonder Guard")) tx = "Only super effective moves can hit it.";
        else if (dxAbilIs(id, "Thick Fat")) tx = "Fire and Ice damage is halved.";
        else if (dxAbilIs(id, "Heatproof")) tx = "Fire damage is halved.";
        else if (dxAbilIs(id, "Filter") || dxAbilIs(id, "Solid Rock")) tx = "Super effective damage is x0.75.";
        if (!tx) continue;
        if (!shown) { dxAdd(cGold, 1, "ABILITY EFFECTS", NULL); shown = 1; }
        dxAct = 2; dxActId = id;
        dxAdd(cText, 0, abilityNames[id], NULL);
        dxWrap(cDim, tx, 50);
    }
}

static void dxBuildBreed(const u8 *r) {
    int g1 = r[18] & 15, g2 = r[19] & 15, root = dxSel;
    for (int g = 0; g != 8 && dxPre[root]; g++) root = dxPre[root];
    dxAdd(cGold, 1, "BREEDING", NULL);
    if (r[14] == 255) dxAdd(cText, 0, "Gender", "none"); else dxAdd(cText, 0, "Gender", "%d%% male  %d%% female", (254 - r[14]) * 1000 / 2540, r[14] * 1000 / 2540);
    dxAdd(cText, 0, "Egg groups", "%s%s%s", dxEggName[g1], g2 != g1 ? " / " : "", g2 != g1 ? dxEggName[g2] : "");
    dxAdd(cText, 0, "Egg steps to hatch", "%d", (r[15] + 1) * 255);
    if (g1 != 15) {
        dxAct = 3; dxActId = root;
        dxAdd(cText, 0, "Egg hatches as", "%s", dexNameOf(root));
    }
    { int n; dxEggMoves(r, &n); dxAdd(cText, 0, "Egg moves", "%d (see EGG, TM, HM)", n); }
    if (g1 == 15) { dxAdd(cRed, 0, "Cannot breed.", NULL); return; }
    if (g1 == 13) { dxWrap(cDim, "Ditto breeds with any Pokemon that can have eggs (except another Ditto). The baby is the other parent's species.", 50); return; }
    if (r[14] == 255) { dxAdd(cDim, 0, "Genderless: can only breed with a Ditto.", NULL); return; }
    if (r[14] == 0) dxAdd(cDim, 0, "Male only: needs a female partner or a Ditto.", NULL);
    if (r[14] == 254) dxAdd(cDim, 0, "Female only: needs a male partner or a Ditto.", NULL);
    for (int gi = 0; gi != 2; gi++) {
        int grp = gi ? g2 : g1;
        if (gi && g2 == g1) break;
        int n = 0, hdr = dxN;
        dxAdd(cCyan, 1, dxEggName[grp], NULL);
        for (int sp = 1; sp <= NSPEC; sp++) {
            const u8 *o = dxRec(sp);
            if (sp == dxSel || o[14] == 255) continue;
            if ((o[18] & 15) != grp && (o[19] & 15) != grp) continue;
            if ((o[18] & 15) == 15 || (o[18] & 15) == 13) continue;
            if (r[14] == 0 && o[14] == 0) continue;
            if (r[14] == 254 && o[14] == 254) continue;
            dxAct = 3; dxActId = sp;
            dxAdd(cText, 0, dexNameOf(sp), "#%03d", sp);
            n++;
        }
        if (hdr < dxN) snprintf(dxr[hdr].r, sizeof dxr[hdr].r, "%d Pokemon", n);
    }
}

static unsigned char dxEff[(NSPEC + 2)];

/* how a Pokemon is obtained in DPPt: 1 wild, 2 static encounter, 4 gift, 8 in-game trade, 16 roaming, 32 event (Ranger) */
static int dxWalkerHas(int sp) { (void)sp; return 0; }

static unsigned char dxHowC[(NSPEC + 2)], dxHowOk;

static int dxHowBits(int sp) {
    if (sp < 0 || sp > NSPEC) return 0;
    if (!dxHowOk) {                                   /* one pass over mapEnc and the courses, then a table lookup */
        for (int i = 0; i != NUM_MAPENC; i++) {
            int q = mapEnc[i].sp, m = mapEnc[i].method;
            if (q > NSPEC) continue;
            dxHowC[q] |= m <= 8 ? 1 : m == 9 ? 16 : (m == 10 || m == 11 || m == 12) ? 2 : (m == 13 || m == 14) ? 4 : m == 15 ? 8 : 32;
        }
        for (int q = 1; q <= NSPEC; q++) if (dxWalkerHas(q)) dxHowC[q] |= 64;
        dxHowOk = 1;
    }
    return dxHowC[sp];
}

static int dxOneTime(int sp) { return sp == 144 || sp == 145 || sp == 146 || sp == 150 || sp == 249 || sp == 250 || (sp >= 377 && sp <= 384); }

static void dxBuildOther(void);

static void dxBuildPg(void) {
    const u8 *r = dxRec(dxSel);
    if (!r) return;
    if (dxPage == 0) {
        dxAdd(cGold, 1, "POKEDEX ENTRY", NULL);
        { const char *hg = dxFlvTxt(0, dxSel), *ss = dxFlvTxt(1, dxSel);
          if (!hg[0]) dxAdd(cDim, 0, "(dexflv.bin is missing from the app)", NULL);
          else if (!strcmp(hg, ss)) dxWrap(cText, hg, 52);
          else { dxAdd(cRed, 0, "Diamond", NULL); dxWrap(cText, hg, 52); dxAdd(cGC, 0, "Pearl", NULL); dxWrap(cText, ss, 52); } }
        dxAdd(cGold, 1, "ABILITIES", NULL);
        for (int a = 0; a != DXAB; a++) {
            if (a && a < 2 && dxAb(r, a) == r[8]) continue;
            if (dxAb(r, a)) { dxAct = 2; dxActId = dxAb(r, a); dxAdd(cText, 0, abilityNames[dxAb(r, a)], a == 2 ? "hidden ability" : a ? "ability 2" : "ability 1"); }
        }
        if (!r[8] && !r[9]) dxAdd(cDim, 0, "None", NULL);
        dxAdd(cGold, 1, "BREEDING", NULL);
        if (r[14] == 255) dxAdd(cText, 0, "Gender", "none"); else dxAdd(cText, 0, "Gender", "%d%% male  %d%% female", (254 - r[14]) * 1000 / 2540, r[14] * 1000 / 2540);
        dxAdd(cText, 0, "Egg groups", "%s%s%s", dxEggName[r[18] & 15], (r[19] & 15) != (r[18] & 15) ? " / " : "", (r[19] & 15) != (r[18] & 15) ? dxEggName[r[19] & 15] : "");
        dxAdd(cText, 0, "Egg steps to hatch", "%d", (r[15] + 1) * 255);
        dxAdd(cGold, 1, "TRAINING", NULL);
        dxAdd(cText, 0, "Catch rate", "%d", r[10]);
        dxAdd(cText, 0, "Base friendship", "%d", r[16]);
        dxAdd(cText, 0, "Growth rate", "%s", dxGrowName[r[17] > 5 ? 0 : r[17]]);
        dxAdd(cText, 0, "Base experience", "%d", r[11]);
        { int ev = dxRd16(r + 12); char s[40] = ""; for (int i = 0; i != 6; i++) if ((ev >> (2 * i)) & 3) { size_t n = strlen(s); snprintf(s + n, sizeof s - n, "%s%d %s", n ? ", " : "", (ev >> (2 * i)) & 3, dxStatName[i]); }
          dxAdd(cText, 0, "EVs when beaten", "%s", s[0] ? s : "none"); }
    } else if (dxPage == 1) {
        dxBuildMatch(r);
    } else if (dxPage == 2) {
        int n; const u8 *p = dxLvlMoves(r, &n);
        dxAdd(cGold, 1, "LEVEL-UP MOVES", "%d", n);
        for (int i = 0; i != n; i++) { char pre[16]; snprintf(pre, sizeof pre, "Lv %2d  ", p[3 * i + 2]); dxMoveRow(cText, pre, dxRd16(p + 3 * i)); }
    } else if (dxPage == 3) {
        int n; const u8 *p = dxEggMoves(r, &n);
        dxAdd(cGold, 1, "EGG MOVES", "%d", n);
        for (int i = 0; i != n; i++) dxMoveRow(cText, "", dxRd16(p + 2 * i));
        if (!n) dxAdd(cDim, 0, "None", NULL);
        const u8 *tm = dxTmList();
        int c = 0;
        for (int i = 0; i != NTMS; i++) if ((r[24 + i / 8] >> (i % 8)) & 1) c++;
        dxAdd(cGold, 1, "TM / HM MOVES", "%d", c);
        for (int i = 0; i != NTMS; i++) if ((r[24 + i / 8] >> (i % 8)) & 1) {
            char pre[16];
            if (i < NTM) snprintf(pre, sizeof pre, "TM%02d  ", i + 1); else snprintf(pre, sizeof pre, "HM%02d  ", i - (NTM - 1));
            dxMoveRow(cText, pre, dxRd16(tm + 2 * i));
        }
        if (!c) dxAdd(cDim, 0, "None", NULL);
    } else if (dxPage == 4) {
        dxBuildBreed(r);
    } else if (dxPage == 5) {
        int root = dxSel;
        for (int g = 0; g != 8 && dxPre[root]; g++) root = dxPre[root];
        dxAdd(cGold, 1, "EVOLUTION FAMILY", NULL);
        dxFamily(root, 0, 0);
        int ne; dxEvos(r, &ne);
        if (!ne && !dxPre[dxSel]) dxAdd(cDim, 0, "Does not evolve.", NULL);
    } else if (dxPage == 7) {
        dxBuildOther();
    } else {
        int v = dxVersion(dxSel), hb = dxHowBits(dxSel), pre = dxPre[dxSel];
        dxAdd(cGold, 1, "HOW TO GET IT IN DPPt", v == 0 ? "" : v == 3 ? "both versions" : v == 1 ? "Diamond only" : "Pearl only");
        if (hb & 1) dxAdd(cGC, 0, "Wild: it can be caught again and again.", NULL);
        if (hb & 2) {
            dxAdd(cGold, 0, "Static encounter: one set Pokemon, not random.", NULL);
            dxAdd(cDim, 0, dxOneTime(dxSel) ? "  Usually a one-time catch: save before the battle." : "  Save first; a faint or a run may cost you the chance.", NULL);
        }
        if (hb & 4) dxAdd(cGold, 0, "Gift: handed to you, usually only once.", NULL);
        if (hb & 8) dxAdd(cGold, 0, "In-game trade: you hand over a specific Pokemon.", NULL);
        if (hb & 16) dxAdd(cGold, 0, "Roaming: it moves between routes (a chase).", NULL);
        if (hb & 32) dxAdd(cGold, 0, "Event: Pokemon Ranger or a special distribution.", NULL);
        if (hb & 64) dxAdd(cGold, 0, "Pokewalker: walk a course with it (see below).", NULL);
        if (pre) {
            int ne; const u8 *ev = dxEvos(dxRec(pre), &ne);
            char tx[48] = "";
            for (int i = 0; i != ne; i++) { if (dxRd16(ev) == dxSel) { int n = ev[2]; memcpy(tx, ev + 3, n < 47 ? (size_t)n : 47); tx[n < 47 ? n : 47] = 0; break; } ev += 3 + ev[2]; }
            char l[56]; snprintf(l, sizeof l, "%s %s", hb ? "Also evolves from" : "Must evolve from", dexNameOf(pre));
            dxAct = 3; dxActId = pre;
            dxAdd(cCyan, 0, l, "%s", tx);
        } else if (!hb) {
            int ne; const u8 *ev = dxEvos(r, &ne);
            if (ne && dxEff[dxSel] >= 12 && dxEff[dxSel] <= 19) { char l[56]; snprintf(l, sizeof l, "Breed: hatch from an Egg of %s", dexNameOf(dxRd16(ev))); dxAct = 3; dxActId = dxRd16(ev); dxAdd(cCyan, 0, l, NULL); }
        }
        int found = 0;
        for (int li = 0; li != NUM_MAPLOC; li++) {
            const MapLoc *L = &mapLoc[li];
            int any = 0;
            const char *lastGn = NULL;
            for (int i = L->first; i != L->first + L->n; i++) {
                const MapEnc *e = &mapEnc[i];
                if (e->sp != dxSel) continue;
                if (!any) { dxAdd(cCyan, 1, L->name, NULL); any = 1; }
                int ver = e->vt & VALL, tm = e->vt >> VBITS;
                char x[80] = "";
                if (tm != 7 && tm) snprintf(x, sizeof x, "%s%s%s", (tm & 1) ? "Morn " : "", (tm & 2) ? "Day " : "", (tm & 4) ? "Night " : "");
                if (e->cond) { size_t n = strlen(x); snprintf(x + n, sizeof x - n, "%s", mapCondName[e->cond]); }
                if (ver && ver != VALL) { size_t n = strlen(x); snprintf(x + n, sizeof x - n, "%s%s only", n ? " " : "", dxVerName(ver)); }
                char l[56], rt[40];
                snprintf(l, sizeof l, "%s%s%s", e->area ? mapAreaName[e->area] : "", e->area ? ": " : "", mapMethodName[e->method]);
                if (e->method >= 10) snprintf(rt, sizeof rt, e->lo == e->hi ? "Lv %d" : "Lv %d-%d", e->lo, e->hi);
                else if (e->lo == e->hi) snprintf(rt, sizeof rt, "Lv %d %d%%", e->lo, e->rate);
                else snprintf(rt, sizeof rt, "Lv %d-%d %d%%", e->lo, e->hi, e->rate);
                dxAdd(cText, 0, l, "%s", rt);
                if (x[0]) { char y[60]; snprintf(y, sizeof y, "    %s", x); dxAdd(cDim, 0, y, NULL); }
                if (e->method == 13 || e->method == 14) {
                    const char *gn = dxGiftNote(dxSel, L->name, e->area);
                    if (gn && gn != lastGn) dxWrap(cGC, gn, 50);
                    lastGn = gn;
                }
                found++;
            }
        }
        if (!found && !pre && !(dxEff[dxSel] >= 12 && dxEff[dxSel] <= 19)) {
            dxAdd(cRed, 0, "Not available in Sinnoh by itself.", NULL);
            dxAdd(cDim, 0, "See OTHER GAMES (L/R) for where else to get it.", NULL);
        }
    }
}
#define DEXOBT_FILE "romfs:/dexobt.bin"
static u8 *dxObt = NULL;

static const u8 *dxLocStr[600];

static const u8 *dxObtBody = NULL, *dxObtOff = NULL;

static int dxObtN = 0, dxSortMode = 0;

static const char *const dxGameName[5] = { "HeartGold / SoulSilver", "Emerald", "FireRed", "LeafGreen", "Event" };

static const char *const dxGameShort[5] = { "HGSS", "E", "FR", "LG", "Ev" };

static const char *const dxObtMeth[31] = { "Grass", "Grass (day)", "Grass (night)", "Swarm", "PokeRadar", "Surf", "Old Rod", "Good Rod", "Super Rod", "Rock Smash", "Honey Tree", "Trophy Garden", "Great Marsh", "", "Grass / cave", "Surfing", "Old Rod", "Good Rod", "Super Rod", "Rock Smash", "Headbutt (common)", "Headbutt (rare)", "Headbutt (secret)", "Roaming", "Poke Flute", "Squirt Bottle", "Static", "Gift", "Gift egg", "Trade", "Ranger" };

static int dxEntryEffort(int g, int m) {
    static const unsigned char mc[31] = { 0, 1, 1, 3, 3, 1, 2, 2, 2, 2, 3, 3, 2, 2, 1, 1, 2, 2, 2, 2, 2, 3, 3, 3, 3, 2, 2, 1, 2, 3, 3 };
    int base = g == 0 ? 20 : g == 4 ? 70 : 30;
    return base + mc[m > 30 ? 30 : m];
}

static const u8 *dxObtList(int sp, int *n) {
    const u8 *o = dxObtOff + 4 * (sp - 1);
    const u8 *p = dxObtBody + (o[0] | (o[1] << 8) | (o[2] << 16) | ((size_t)o[3] << 24));
    *n = p[0] | (p[1] << 8);
    return p + 2;
}

static void dxObtLoad(void) {
    FILE *f = fopen(DEXOBT_FILE, "rb");
    if (!f) return;
    fseek(f, 0, SEEK_END); long n = ftell(f); fseek(f, 0, SEEK_SET);
    u8 *b = (u8 *)malloc((size_t)n);
    if (!b || fread(b, 1, (size_t)n, f) != (size_t)n || memcmp(b, "DOB1", 4) != 0) { fclose(f); free(b); return; }
    fclose(f);
    int nl = b[4] | (b[5] << 8);
    u32 sl = (u32)(b[6] | (b[7] << 8) | (b[8] << 16) | ((u32)b[9] << 24));
    if (nl > 600) { free(b); return; }
    const u8 *p = b + 10;
    for (int i = 0; i != nl; i++) { dxLocStr[i] = p; p += 1 + p[0]; }
    dxObtOff = b + 10 + sl; dxObtBody = dxObtOff + 4 * NSPEC; dxObt = b; dxObtN = nl;
}

static void dxEffort(void) {
    for (int i = 0; i != (NSPEC + 2); i++) dxEff[i] = 255;
    for (int i = 0; i != NUM_MAPENC; i++) if (mapEnc[i].sp >= 1 && mapEnc[i].sp <= NSPEC) dxEff[mapEnc[i].sp] = 10;
    for (int sp = 1; sp <= NSPEC; sp++) if (dxEff[sp] > 11 && dxWalkerHas(sp)) dxEff[sp] = 11;
    if (dxObt) for (int sp = 1; sp <= NSPEC; sp++) {
        int n; const u8 *e = dxObtList(sp, &n);
        for (int i = 0; i != n; i++) { int ef = dxEntryEffort(e[6 * i], e[6 * i + 1]); if (ef < dxEff[sp]) dxEff[sp] = (unsigned char)ef; }
    }
    for (int pass = 0; pass != 8; pass++) {
        for (int sp = 1; sp <= NSPEC; sp++) {
            if (dxEff[sp] == 255) continue;
            int ne; const u8 *e = dxEvos(dxRec(sp), &ne);
            for (int i = 0; i != ne; i++) {
                int t = dxRd16(e);
                if (t >= 1 && t <= NSPEC) { int c = dxEff[sp] + 2 + (!strncmp((const char *)e + 3, "Trade", 5) ? 3 : 0); if (c < dxEff[t]) dxEff[t] = (unsigned char)(c > 254 ? 254 : c); }
                e += 3 + e[2];
            }
        }
        for (int sp = 1; sp <= NSPEC; sp++) {          /* a baby is bred from its evolved form */
            if (dxPre[sp]) continue;
            int ne; const u8 *e = dxEvos(dxRec(sp), &ne);
            for (int i = 0; i != ne; i++) { int t = dxRd16(e); if (t >= 1 && t <= NSPEC && dxEff[t] != 255 && dxEff[t] + 3 < dxEff[sp] && dxEff[sp] > 10) dxEff[sp] = (unsigned char)(dxEff[t] + 3); e += 3 + e[2]; }
        }
    }
}

static const char *dxEffortLabel(int e) {
    return e <= 12 ? "this game" : e <= 19 ? "this game (evolve or breed)" : e <= 29 ? "Platinum, then trade" : e <= 39 ? "GBA game, Pal Park, then trade" : e <= 69 ? "other game" : e < 255 ? "event only" : "unknown";
}

static const char *dxHowLabel(int sp) {
    int b = dxHowBits(sp), e = dxEff[sp];
    if (b & 1) return "Wild in Sinnoh";
    if (b & 2) return dxOneTime(sp) ? "Static encounter (one chance)" : "Static encounter";
    if (b & 4) return "Gift";
    if (b & 8) return "In-game trade";
    if (b & 16) return "Roaming";
    if (b & 32) return "Event (Ranger)";
    if (b & 64) return "Pokewalker course";
    if (dxPre[sp] && e <= 19) return "Must evolve";
    if (e >= 12 && e <= 19) return "Breed from an Egg";
    return dxEffortLabel(e);
}

typedef struct { int ef, g, m, lo, hi, loc; } DxSrc;

static int dxCmp0(const void *a, const void *b) { const DxSrc *x = a, *y = b; return x->g != y->g ? x->g - y->g : x->m != y->m ? x->m - y->m : x->loc - y->loc; }

static int dxCmp1(const void *a, const void *b) { const DxSrc *x = a, *y = b; return x->ef != y->ef ? x->ef - y->ef : x->g != y->g ? x->g - y->g : x->loc - y->loc; }

static void dxBuildOther(void) {
    char l[128];
    int e = dxEff[dxSel];
    dxAdd(cGold, 1, "EASIEST WAY TO GET IT", NULL);
    dxAdd(e <= 19 ? cGC : e >= 70 ? cRed : cText, 0, dxHowLabel(dxSel), NULL);
    if (dxEff[dxSel] <= 10) dxAdd(cDim, 0, "See WHERE (DPPt) for the places and how.", NULL);
    int pre = dxPre[dxSel];
    if (pre) {
        int ne; const u8 *ev = dxEvos(dxRec(pre), &ne);
        for (int i = 0; i != ne; i++) {
            if (dxRd16(ev) == dxSel) { char tx[48]; int n = ev[2]; memcpy(tx, ev + 3, n < 47 ? n : 47); tx[n < 47 ? n : 47] = 0; snprintf(l, sizeof l, "Evolve %s: %s", dexNameOf(pre), tx); dxAdd(cText, 0, l, NULL); }
            ev += 3 + ev[2];
        }
    } else {
        int ne; const u8 *ev = dxEvos(dxRec(dxSel), &ne);
        if (ne && dxEff[dxSel] > 10 && dxEff[dxSel] < 255) { int t = dxRd16(ev); snprintf(l, sizeof l, "Hatch from an Egg of %s", dexNameOf(t)); dxAdd(cText, 0, l, NULL); }
    }
    DxSrc src[200]; int ns = 0, n = 0;
    if (dxObt) {
        const u8 *p = dxObtList(dxSel, &n);
        for (int i = 0; i != n && ns < 200; i++) { src[ns].g = p[6 * i]; src[ns].m = p[6 * i + 1]; src[ns].lo = p[6 * i + 2]; src[ns].hi = p[6 * i + 3]; src[ns].loc = dxRd16(p + 6 * i + 4); src[ns].ef = dxEntryEffort(src[ns].g, src[ns].m); ns++; }
    }
    qsort(src, (size_t)ns, sizeof src[0], dxSortMode ? dxCmp1 : dxCmp0);
    dxAdd(cGold, 1, dxSortMode ? "OTHER GAMES: least effort first (X: by game)" : "OTHER GAMES: by game (X: least effort)", NULL);
    if (!ns) dxAdd(cDim, 0, "Not found in the games checked.", NULL);
    int lastg = -1;
    for (int i = 0; i != ns; i++) {
        const DxSrc *s = &src[i];
        if (!dxSortMode && s->g != lastg) { dxAdd(cCyan, 1, dxGameName[s->g], s->g == 0 ? "trade to DPPt" : s->g == 4 ? "" : "Pal Park, then trade"); lastg = s->g; }
        const u8 *loc = dxLocStr[s->loc];
        char nm[80]; memcpy(nm, loc + 1, loc[0] < 79 ? loc[0] : 79); nm[loc[0] < 79 ? loc[0] : 79] = 0;
        char rt[40];
        if (s->m == 13) rt[0] = 0;
        else if (s->lo && s->lo != s->hi) snprintf(rt, sizeof rt, "%s Lv %d-%d", dxObtMeth[s->m], s->lo, s->hi);
        else if (s->lo) snprintf(rt, sizeof rt, "%s Lv %d", dxObtMeth[s->m], s->lo);
        else snprintf(rt, sizeof rt, "%s", dxObtMeth[s->m]);
        if (dxSortMode) snprintf(l, sizeof l, "[%s] %s", dxGameShort[s->g], nm); else snprintf(l, sizeof l, "%s", nm);
        dxAdd(s->g == 4 ? cRed : cText, 0, l, "%s", rt);
    }
}

/* ================= Pokedex engine: list, filters, marks, Move Dex, Ability Dex and the save-data features ================= */
static const char *const dxPageName[8] = { "INFO", "MATCHUPS", "LEVEL UP", "EGG, TM, HM", "BREEDING", "EVOLUTION", "WHERE (DPPt)", "OTHER GAMES" };

#define DX_NP 8
/* The detail view is one list: every page is a section that A folds or unfolds. Only INFO starts open. */
static int dxFlat = 1, dxSecInit = 0;

static unsigned char dxSecOpen[DX_NP];

static void dxBuild(void) {
    dxN = 0;
    if (!dxFlat) { dxBuildPg(); dxCurFix(); return; }
    int save = dxPage;
    for (int sc = 0; sc != DX_NP; sc++) {
        int h = dxN;
        dxAct = 9; dxActId = sc;
        dxAdd(cCyan, 2, "", NULL);
        dxPage = sc; dxBuildPg();
        int cnt = dxN - h - 1;
        if (!dxSecInit) dxSecOpen[sc] = (unsigned char)(sc == 0);
        if (h < DX_MAXROWS && dxr[h].act == 9) {
            snprintf(dxr[h].l, sizeof dxr[h].l, "%s %s  (%d)", dxSecOpen[sc] ? "-" : "+", dxPageName[sc], cnt);
            snprintf(dxr[h].r, sizeof dxr[h].r, "%s", dxSecOpen[sc] ? "A: collapse" : "A: expand");
        }
        if (!dxSecOpen[sc]) dxN = h + 1;
    }
    dxSecInit = 1; dxPage = save;
    dxCurFix();
}

/* the section the cursor row belongs to */
static int dxCurSec(void) {
    for (int k = dxCur < dxN ? dxCur : dxN - 1; k >= 0; k--) if (dxr[k].act == 9 && dxr[k].hdr == 2) return dxr[k].id;
    return 0;
}

static const unsigned short *dxJoSp = dxRegPt; static int dxJoN = DX_REG_PT_N;

static int dxRegion = 0;
   /* 0 National dex, 1 regional dex */
static short dxJoNo[(NSPEC + 1)];

static int dxCount(void) { return dxRegion ? dxJoN : NSPEC; }

static int dxSpAt(int pos) { return dxRegion ? dxJoSp[pos - 1] : pos; }

static int dxPosOf(int sp) {
    if (!dxRegion) return sp;
    if (!dxJoNo[151] && !dxJoNo[1]) for (int i = 0; i != dxJoN; i++) dxJoNo[dxJoSp[i]] = (short)(i + 1);
    return dxJoNo[sp];
}

static int dxNo(int sp) { return dxRegion ? dxPosOf(sp) : sp; }

static short dxList[NSPEC + 1];

static int dxLN = 0;

static char dxTopL[8][90];

static int dxTopN = 0;

static void dxTop(const char *fmt, ...) {
    if (dxTopN >= 8) return;
    va_list ap; va_start(ap, fmt); vsnprintf(dxTopL[dxTopN++], sizeof dxTopL[0], fmt, ap); va_end(ap);
}

/* ---- marks (checklist) and settings ---- */
#define DX_MARKS SAVE_DIR "/dexmarks.cfg"
static u8 dxMark[(NSPEC + 1)];
            /* bit 0 want to catch, bit 1 on my team */
static int dxMyVer = 0;
           /* 0 either, 1 HeartGold, 2 SoulSilver */
static int dxMarksLoaded = 0;

static void dxMarksLoad(void) {
    if (dxMarksLoaded) return;
    dxMarksLoaded = 1;
    FILE *f = fopen(DX_MARKS, "rb");
    if (!f) return;
    int v = fgetc(f);
    if (v >= 0 && v <= NVER) dxMyVer = v;
    if (fread(dxMark + 1, 1, NSPEC, f) != NSPEC) memset(dxMark, 0, sizeof dxMark);
    for (int i = 0; i != (NSPEC + 1); i++) dxMark[i] &= 3;
    fclose(f);
}

static void dxMarksSave(void) {
    mkdir(SAVE_ROOT "/3ds", 0777); mkdir(SAVE_DIR, 0777); FILE *f = fopen(DX_MARKS, "wb");
    if (!f) return;
    fputc(dxMyVer, f); fwrite(dxMark + 1, 1, NSPEC, f); fclose(f);
}

static int dxCaught(int sp) { if (!svGen || sp < 1 || sp > NSPEC) return 0; int i = sp - 1; return (svGen[svDexOff + 4 + (i >> 3)] >> (i & 7)) & 1; }

static int dxSeen(int sp) { if (!svGen || sp < 1 || sp > NSPEC) return 0; int i = sp - 1; return (svGen[svDexOff + 4 + 0x40 + (i >> 3)] >> (i & 7)) & 1; }

static const char *const dxFiltName[29] = { "All", "Normal", "Fighting", "Flying", "Poison", "Ground", "Rock", "Bug", "Ghost", "Steel", "Fire", "Water", "Grass", "Electric", "Psychic", "Ice", "Dragon", "Dark",
    "Diamond exclusives", "Pearl exclusives", "Wild in Sinnoh", "Not found in Sinnoh", "Want to catch", "On my team",
    "Not caught", "Caught", "Seen, not caught", "Catchable now", "Needs evolve or trade" };

static int dxFiltCount(void) { return dxSave ? 29 : 24; }

/* is this Pokemon found in the wild of my version (any time, any place)? */
static int dxWildMine(int sp) {
    for (int i = 0; i != NUM_MAPENC; i++) {
        if (mapEnc[i].sp != sp) continue;
        int v = mapEnc[i].vt & VALL;
        if (!dxMyVer || !v || (v & (1 << (dxMyVer - 1)))) return 1;
    }
    return 0;
}

/* can it be caught right now: version, time of day, badges (Kanto after 8 badges, Surf after the Fog Badge) */
static int dxCatchNow(int sp) {
    if (!svGen) return 0;
    int jb = svGen[svTrOff + 0x1A], nb = 0;
    for (int i = 0; i != 8; i++) nb += (jb >> i) & 1;
    int band = todNow(), bit = band == 1 ? 1 : band == 4 ? 4 : 2;
    for (int li = 0; li != NUM_MAPLOC; li++) {
        const MapLoc *L = &mapLoc[li];
        if (L->region && nb < 8) continue;
        for (int i = L->first; i != L->first + L->n; i++) {
            const MapEnc *e = &mapEnc[i];
            if (e->sp != sp || e->cond) continue;
            int v = e->vt & VALL, tm = e->vt >> VBITS;
            if (dxMyVer && v && !(v & (1 << (dxMyVer - 1)))) continue;
            if (tm && tm != 7 && !(tm & bit)) continue;
            if (e->method == 1 && !((jb >> 3) & 1)) continue;
            return 1;
        }
    }
    return 0;
}

/* what a Pokemon the save has not caught needs: 0 nothing special (catch it), 1 evolve now, 2 trade-evolve now, 3 get the earlier stage first, 4 trade from the other version, 5 breed, 6 other game or event */
static int dxNeedCat(int sp) {
    if (dxCaught(sp) || dxWildMine(sp)) return 0;
    int pre = dxPre[sp];
    if (pre) {
        if (!dxCaught(pre)) return 3;
        int ne; const u8 *e = dxEvos(dxRec(pre), &ne);
        for (int i = 0; i != ne; i++) { if (dxRd16(e) == sp) return !strncmp((const char *)e + 3, "Trade", 5) ? 2 : 1; e += 3 + e[2]; }
        return 1;
    }
    if (dxVersion(sp) != 0) return 4;
    return dxEff[sp] >= 12 && dxEff[sp] <= 19 ? 5 : 6;
}

static int dxPass(int sp) {
    int f = dxFilt;
    if (f == 0) return 1;
    const u8 *r = dxRec(sp);
    if (f <= 17) { int t = dxAtkTypes[f - 1]; return r[6] == t || r[7] == t; }
    switch (f) {
        case 18: return DXEXC1(dxVersion(sp));
        case 19: return DXEXC2(dxVersion(sp));
        case 20: return dxVersion(sp) != 0;
        case 21: return dxVersion(sp) == 0;
        case 22: return dxMark[sp] & 1;
        case 23: return dxMark[sp] & 2;
        case 24: return !dxCaught(sp);
        case 25: return dxCaught(sp);
        case 26: return dxSeen(sp) && !dxCaught(sp);
        case 27: return !dxCaught(sp) && dxCatchNow(sp);
        case 28: { int c = dxNeedCat(sp); return c >= 1 && c <= 4; }
        default: return 1;
    }
}

static void dxRebuildList(void) {
    dxLN = 0;
    for (int pos = 1; pos <= dxCount(); pos++) { int sp = dxSpAt(pos); if (dxPass(sp)) dxList[dxLN++] = (short)sp; }
}

static int dxIdx(int sp) { for (int i = 0; i != dxLN; i++) if (dxList[i] == sp) return i + 1; return 0; }

static void dxListFix(void) {
    int pos = dxIdx(dxSel);
    if (!pos) { if (dxLN) { dxSel = dxList[0]; pos = 1; } else pos = 1; }
    if (pos < dxScr) dxScr = pos;
    if (pos >= dxScr + DX_LIST_ROWS) dxScr = pos - DX_LIST_ROWS + 1;
    if (dxScr < 1) dxScr = 1;
}

/* ---- navigation stack ---- */
typedef struct { short aux, id, cur, scr, sel, detail, page, pgscr, lscr, sec; } DxNav;

static DxNav dxStk[8];

static int dxSP = 0;

static void dxBuildAux(void);

static void dxPush(void) {
    if (dxSP == 8) { memmove(dxStk, dxStk + 1, 7 * sizeof dxStk[0]); dxSP = 7; }
    DxNav *n = &dxStk[dxSP++];
    n->aux = (short)dxAux; n->id = (short)dxAuxId; n->cur = (short)dxCur; n->scr = (short)dxPgScr; n->sel = (short)dxSel;
    n->detail = (short)dxDetail; n->page = (short)dxPage; n->pgscr = (short)dxPgScr; n->lscr = (short)dxScr;
    n->sec = 0; for (int i = 0; i != DX_NP; i++) n->sec = (short)(n->sec | (dxSecOpen[i] << i));
}

static void dxPop(void) {
    if (!dxSP) return;
    DxNav *n = &dxStk[--dxSP];
    dxAux = n->aux; dxAuxId = n->id; dxSel = n->sel; dxDetail = n->detail; dxPage = n->page; dxScr = n->lscr;
    dxCur = n->cur; dxPgScr = n->scr;
    for (int i = 0; i != DX_NP; i++) dxSecOpen[i] = (unsigned char)((n->sec >> i) & 1);
    dxSecInit = 1;
    if (dxAux) dxBuildAux(); else if (dxDetail) dxBuild();
}

static void dxGo(int aux, int id) { dxPush(); dxAux = aux; dxAuxId = id; dxCur = 0; dxPgScr = 0; dxBuildAux(); }

static void dxGoSp(int sp) { dxPush(); dxAux = 0; dxSel = sp; dxSlot = 0; dxDetail = 1; dxPage = 0; dxCur = 0; dxPgScr = 0; dxSecInit = 0; dxBuild(); }

static void dxApplyFilter(int f) {
    dxSP = 0; dxAux = 0; dxDetail = 0; dxFilt = f;
    dxRebuildList();
    dxScr = 1;
    if (dxLN) dxSel = dxList[0];
    dxListFix();
}

static void dxCurFix(void) {
    if (dxCur >= dxN) dxCur = dxN - 1;
    if (dxCur < 0) dxCur = 0;
    if (dxCur < dxPgScr) dxPgScr = dxCur;
    if (dxCur >= dxPgScr + (dxAux == 1 ? 7 : DX_ROWS)) dxPgScr = dxCur - (dxAux == 1 ? 6 : DX_ROWS - 1);
    int mx = dxN > (dxAux == 1 ? 7 : DX_ROWS) ? dxN - (dxAux == 1 ? 7 : DX_ROWS) : 0;
    if (dxPgScr > mx) dxPgScr = mx;
    if (dxPgScr < 0) dxPgScr = 0;
}

/* ---- party and boxes: what the save really holds ---- */
static void dxOwned(u8 *own) {
    memset(own, 0, (NSPEC + 1));
    if (!svGen) return;
    int n = svGen[svPartyOff - 4]; if (n > 6) n = 6;
    for (int i = 0; i != n; i++) { Mon m; if (pk4Decode(svGen + svPartyOff + 236 * i, 1, &m) && !m.egg && m.species >= 1 && m.species <= 493) own[m.species] = (u8)(own[m.species] < 250 ? own[m.species] + 1 : 250); }
    if (svBoxOk && svSto) for (int b = 0; b != 18; b++) for (int s = 0; s != 30; s++) { Mon m; if (pk4Decode(svSto + 4 + (b * 30 + s) * 136, 0, &m) && !m.egg && m.species >= 1 && m.species <= 493) own[m.species] = (u8)(own[m.species] < 250 ? own[m.species] + 1 : 250); }
}

/* ---- search by typing ---- */
static int dxAskText(const char *hint, char *buf, size_t n) {
    SwkbdState kb;
    swkbdInit(&kb, SWKBD_TYPE_WESTERN, 2, (int)n - 1);
    swkbdSetHintText(&kb, hint);
    swkbdSetValidation(&kb, SWKBD_NOTEMPTY_NOTBLANK, 0, 0);
    buf[0] = 0;
    return swkbdInputText(&kb, buf, n) == SWKBD_BUTTON_CONFIRM && buf[0];
}

static int dxNameMatch(const char *nm, const char *q) {   /* 2 starts with, 1 contains, 0 no */
    size_t n = strlen(q);
    if (!strncasecmp(nm, q, n)) return 2;
    for (const char *p = nm; *p; p++) if (!strncasecmp(p, q, n)) return 1;
    return 0;
}

static int dxFindSpecies(const char *q) {
    int best = 0, bs = 0;
    for (int sp = 1; sp <= NSPEC; sp++) { int m = dxNameMatch(dexNameOf(sp), q); if (m > bs) { bs = m; best = sp; if (m == 2) break; } }
    return best;
}

static void dxSearchSpecies(const char *q) {
    int sp = dxFindSpecies(q);
    if (!sp) return;
    if (!dxIdx(sp)) { dxFilt = 0; dxRebuildList(); }
    dxSel = sp; dxSlot = 0; dxScr = 1; dxListFix();
}

/* ---- move and ability ordering ---- */
static short dxMvOrd[NMOVE], dxAbOrd[NABIL];

static int dxOrdDone = 0;

static int dxCmpMv(const void *a, const void *b) { return strcasecmp(moveNames[*(const short *)a], moveNames[*(const short *)b]); }

static int dxCmpAb(const void *a, const void *b) { return strcasecmp(abilityNames[*(const short *)a], abilityNames[*(const short *)b]); }

static void dxOrdInit(void) {
    if (dxOrdDone) return;
    dxOrdDone = 1;
    for (int i = 0; i != NMOVE; i++) dxMvOrd[i] = (short)(i + 1);
    for (int i = 0; i != NABIL; i++) dxAbOrd[i] = (short)(i + 1);
    qsort(dxMvOrd, NMOVE, sizeof dxMvOrd[0], dxCmpMv);
    qsort(dxAbOrd, NABIL, sizeof dxAbOrd[0], dxCmpAb);
}

static void dxMvStats(char *o, size_t n, int mv) {
    const u8 *m = dxMoveTab() + 5 * mv;
    char pw[8], ac[8];
    if (m[2]) snprintf(pw, sizeof pw, "%d", m[2]); else snprintf(pw, sizeof pw, "-");
    if (m[3]) snprintf(ac, sizeof ac, "%d", m[3]); else snprintf(ac, sizeof ac, "-");
    snprintf(o, n, "%s %s %s %s %dpp", dxTypeName[m[0] > 17 ? 9 : m[0]], dxCatName[m[1] > 2 ? 2 : m[1]], pw, ac, m[4]);
}

/* ---- aux pages ---- */
static char dxAuxTitle[48];

static void dxBuildMenu(void) {
    snprintf(dxAuxTitle, sizeof dxAuxTitle, "POKEDEX MENU");
    int sp = dxSel;
    dxAct = 10; dxAdd(cText, 0, "Search by name", NULL);
    dxAct = 11; dxAdd(cText, 0, "Filter the list", "%s", dxFiltName[dxFilt]);
    dxAct = 12; dxAdd(cText, 0, (dxMark[sp] & 1) ? "Remove from the catch checklist" : "Add to the catch checklist", "%s", dexNameOf(sp));
    dxAct = 13; dxAdd(cText, 0, (dxMark[sp] & 2) ? "Take off my team" : "Put on my team", "%s", dexNameOf(sp));
    dxAct = 14; dxAdd(cText, 0, "Move Dex", NULL);
    dxAct = 15; dxAdd(cText, 0, "Ability Dex", NULL);
    dxAct = 16; dxAdd(cText, 0, "Catch checklist", NULL);
    dxAct = 17; dxAdd(cText, 0, "My game version", "%s", dxMyVer ? dxVerName(1 << (dxMyVer - 1)) : "not set");
    if (dxSave) {
        dxAct = 18; dxAdd(cGC, 0, "Completion", NULL);
        dxAct = 19; dxAdd(cGC, 0, "What can I catch now", NULL);
        dxAct = 20; dxAdd(cGC, 0, "Needed from trade or evolution", NULL);
        dxAct = 21; dxAdd(cGC, 0, "Living Dex guide", NULL);
    }
}

static void dxBuildFilterMenu(void) {
    snprintf(dxAuxTitle, sizeof dxAuxTitle, "FILTER");
    for (int f = 0; f != dxFiltCount(); f++) { dxAct = 40 + f; dxAdd(f == dxFilt ? cGold : cText, 0, dxFiltName[f], f == dxFilt ? "(on)" : NULL); }
}

static void dxBuildMoveList(void) {
    dxOrdInit();
    int n = 0;
    for (int i = 0; i != NMOVE; i++) {
        int mv = dxMvOrd[i];
        const u8 *m = dxMoveTab() + 5 * mv;
        if (dxMvType >= 0 && m[0] != dxMvType) continue;
        char st[40]; dxMvStats(st, sizeof st, mv);
        dxAct = 1; dxActId = mv; dxAdd(cText, 0, moveNames[mv], "%s", st);
        n++;
    }
    snprintf(dxAuxTitle, sizeof dxAuxTitle, "MOVE DEX: %s (%d)", dxMvType < 0 ? "all" : dxTypeName[dxMvType], n);
}

static void dxBuildAbilList(void) {
    dxOrdInit();
    for (int i = 0; i != NABIL; i++) { int a = dxAbOrd[i]; dxAct = 2; dxActId = a; { const char *fn = fieldNote(3, abilityNames[a]); dxAdd(fn ? cGold : cText, 0, abilityNames[a], fn ? "outside battle" : NULL); } }
    snprintf(dxAuxTitle, sizeof dxAuxTitle, "ABILITY DEX (123)");
}

static void dxBuildMoveDet(int mv) {
    if (mv < 1 || mv > NMOVE) return;
    const u8 *m = dxMoveTab() + 5 * mv;
    snprintf(dxAuxTitle, sizeof dxAuxTitle, "%s", moveNames[mv]);
    dxTopN = 0;
    dxTop("%s", moveNames[mv]);
    dxTop("Type: %s     Category: %s", dxTypeName[m[0] > 17 ? 9 : m[0]], m[1] == 0 ? "Physical" : m[1] == 1 ? "Special" : "Status");
    { char pw[8], ac[8]; if (m[2]) snprintf(pw, sizeof pw, "%d", m[2]); else snprintf(pw, sizeof pw, "-"); if (m[3]) snprintf(ac, sizeof ac, "%d", m[3]); else snprintf(ac, sizeof ac, "-");
      dxTop("Power: %s     Accuracy: %s     PP: %d", pw, ac, m[4]); }
    dxAdd(cGold, 1, "DESCRIPTION", NULL);
    dxWrap(cText, dxFlvTxt(2, mv), 52);
    const u8 *tm = dxTmList();
    int tmi = -1;
    for (int i = 0; i != NTMS; i++) if (dxRd16(tm + 2 * i) == mv) tmi = i;
    if (tmi >= 0) { char t[24]; if (tmi < NTM) snprintf(t, sizeof t, "TM%02d", tmi + 1); else snprintf(t, sizeof t, "HM%02d", tmi - (NTM - 1)); dxAdd(cText, 0, "Taught by", "%s", t); }
    for (int pass = 0; pass != 3; pass++) {
        int hdr = dxN, n = 0;
        dxAdd(cGold, 1, pass == 0 ? "LEARNED BY LEVEL UP" : pass == 1 ? "LEARNED BY TM / HM" : "LEARNED BY BREEDING (EGG MOVE)", NULL);
        for (int sp = 1; sp <= NSPEC; sp++) {
            const u8 *r = dxRec(sp);
            char rt[40] = "";
            int has = 0;
            if (pass == 0) { int c; const u8 *p = dxLvlMoves(r, &c); for (int i = 0; i != c; i++) if (dxRd16(p + 3 * i) == mv) { size_t k = strlen(rt); snprintf(rt + k, sizeof rt - k, "%sLv %d", k ? ", " : "", p[3 * i + 2]); has = 1; } }
            else if (pass == 1) { if (tmi >= 0 && ((r[24 + tmi / 8] >> (tmi % 8)) & 1)) has = 1; }
            else { int c; const u8 *p = dxEggMoves(r, &c); for (int i = 0; i != c; i++) if (dxRd16(p + 2 * i) == mv) has = 1; }
            if (!has) continue;
            char l[56]; snprintf(l, sizeof l, "#%03d  %s", sp, dexNameOf(sp));
            dxAct = 3; dxActId = sp;
            dxAdd(dxSave && dxCaught(sp) ? cGC : cText, 0, l, "%s", rt);
            n++;
        }
        if (!n) { dxN = hdr; continue; }
        snprintf(dxr[hdr].r, sizeof dxr[hdr].r, "%d", n);
    }
}

static void dxBuildAbilDet(int ab) {
    if (ab < 1 || ab > NABIL) return;
    snprintf(dxAuxTitle, sizeof dxAuxTitle, "%s", abilityNames[ab]);
    dxTopN = 0;
    dxTop("%s", abilityNames[ab]);
    dxAdd(cGold, 1, "DESCRIPTION", NULL);
    dxWrap(cText, dxFlvTxt(3, ab), 52);
    int hdr = dxN, n = 0;
    dxAdd(cGold, 1, "POKEMON WITH THIS ABILITY", NULL);
    for (int sp = 1; sp <= NSPEC; sp++) {
        const u8 *r = dxRec(sp);
        if (r[8] != ab && r[9] != ab && !(DXAB > 2 && dxAb(r, 2) == ab)) continue;
        char l[56]; snprintf(l, sizeof l, "#%03d  %s", sp, dexNameOf(sp));
        dxAct = 3; dxActId = sp;
        dxAdd(dxSave && dxCaught(sp) ? cGC : cText, 0, l, "%s", r[8] == ab && r[9] == ab ? "both" : r[8] == ab ? "ability 1" : r[9] == ab ? "ability 2" : "hidden");
        n++;
    }
    snprintf(dxr[hdr].r, sizeof dxr[hdr].r, "%d", n);
}

static void dxBuildChecklist(void) {
    snprintf(dxAuxTitle, sizeof dxAuxTitle, "CATCH CHECKLIST");
    int want = 0, done = 0;
    for (int sp = 1; sp <= NSPEC; sp++) if (dxMark[sp] & 1) { want++; if (dxCaught(sp)) done++; }
    dxTopN = 0;
    dxTop("Catch checklist");
    dxTop("%d on the list%s", want, dxSave ? "" : "");
    if (dxSave) dxTop("%d caught, %d still to find", done, want - done);
    dxTop("Add Pokemon with SELECT on the list or a page.");
    if (!want) { dxAdd(cDim, 0, "Nothing on the list yet.", NULL); dxAdd(cDim, 0, "Press SELECT on a Pokemon, then Add to the checklist.", NULL); return; }
    static u8 shown[(NSPEC + 1)];
    memset(shown, 0, sizeof shown);
    for (int li = 0; li != NUM_MAPLOC; li++) {
        const MapLoc *L = &mapLoc[li];
        int hdr = -1;
        for (int sp = 1; sp <= NSPEC; sp++) {
            if (!(dxMark[sp] & 1) || (dxSave && dxCaught(sp))) continue;
            for (int i = L->first; i != L->first + L->n; i++) {
                const MapEnc *e = &mapEnc[i];
                if (e->sp != sp) continue;
                if (hdr < 0) { hdr = dxN; dxAdd(cCyan, 1, L->name, NULL); }
                char l[56]; snprintf(l, sizeof l, "%s%s", dexNameOf(sp), ((e->vt & VALL) && (e->vt & VALL) != VALL) ? dxVerName(e->vt & VALL) : "");
                dxAct = 3; dxActId = sp;
                dxAdd(cText, 0, l, "%s", mapMethodName[e->method]);
                shown[sp] = 1;
                break;
            }
        }
    }
    int hdr = -1;
    for (int sp = 1; sp <= NSPEC; sp++) {
        if (!(dxMark[sp] & 1) || shown[sp] || (dxSave && dxCaught(sp))) continue;
        if (hdr < 0) { hdr = dxN; dxAdd(cCyan, 1, "Not found in the wild in Sinnoh", NULL); }
        dxAct = 3; dxActId = sp;
        dxAdd(cText, 0, dexNameOf(sp), "%s", dxHowLabel(sp));
    }
    if (dxSave && done) {
        dxAdd(cGold, 1, "ALREADY CAUGHT", "%d", done);
        for (int sp = 1; sp <= NSPEC; sp++) if ((dxMark[sp] & 1) && dxCaught(sp)) { dxAct = 3; dxActId = sp; dxAdd(cGC, 0, dexNameOf(sp), "caught"); }
    }
}

static void dxBuildCompletion(void) {
    snprintf(dxAuxTitle, sizeof dxAuxTitle, "COMPLETION");
    int cj = 0, sj = 0, cn = 0, sn = 0;
    for (int sp = 1; sp <= NSPEC; sp++) { int c = dxCaught(sp), s = dxSeen(sp) || c; cn += c; sn += s; }
    for (int i = 0; i != dxJoN; i++) { int sp = dxJoSp[i], c = dxCaught(sp); cj += c; sj += dxSeen(sp) || c; }
    dxTopN = 0;
    dxTop("Pokedex completion");
    if (DX_REGION_OK) dxTop("Sinnoh dex: %d / %d caught  (%d%%)", cj, dxJoN, cj * 100 / dxJoN);
    dxTop("National dex: %d / 493 caught  (%d%%)", cn, cn * 100 / NSPEC);
    if (DX_REGION_OK) dxTop("Seen: %d Sinnoh, %d National", sj, sn); else dxTop("Seen: %d National", sn);
    dxAdd(cGold, 1, "DEXES", NULL);
    if (DX_REGION_OK) dxAdd(cj == dxJoN ? cCyan : cText, 0, "Sinnoh dex", "caught %d / %d   seen %d", cj, dxJoN, sj);
    dxAdd(cn == NSPEC ? cCyan : cText, 0, "National dex", "caught %d / 493   seen %d", cn, sn);
    dxAdd(svGen && svNat() ? cCyan : cDim, 0, "National Dex mode", "%s", svGen && svNat() ? "unlocked" : "not yet");
    static const char *const rn[4] = { "Kanto", "Johto", "Hoenn", "Sinnoh" };
    static const int rs[4] = { 1, 152, 252, 387 }, re[4] = { 151, 251, 386, NSPEC };
    dxAdd(cGold, 1, "BY REGION", NULL);
    for (int r = 0; r != 4; r++) {
        int c = 0, s = 0;
        for (int sp = rs[r]; sp <= re[r]; sp++) { int cc = dxCaught(sp); c += cc; s += dxSeen(sp) || cc; }
        int tot = re[r] - rs[r] + 1;
        dxAdd(c == tot ? cCyan : cText, 0, rn[r], "caught %d / %d   seen %d", c, tot, s);
    }
    dxAdd(cGold, 1, "STILL TO DO", NULL);
    int sk = 0, nc = 0;
    for (int sp = 1; sp <= NSPEC; sp++) { if (!dxCaught(sp)) { nc++; if (dxSeen(sp)) sk++; } }
    dxAct = 40 + 24; dxAdd(cText, 0, "Not caught yet", "%d   (open list)", nc);
    dxAct = 40 + 26; dxAdd(cText, 0, "Seen but not caught", "%d   (open list)", sk);
    dxAct = 40 + 27; dxAdd(cText, 0, "Catchable now", "(open list)", NULL);
    dxAct = 40 + 28; dxAdd(cText, 0, "Needs evolution or trade", "(open list)", NULL);
    if (svGen) {
        const unsigned char *d = svGen + svDexOff + 4;
        int un = 0;
        for (int i = 0; i != 28; i++) un += d[0x104 + 4 + i] != 0xFF;
        unsigned dv = (unsigned)d[0x3F] | ((unsigned)d[0x7F] << 8);
        int deo = 0;
        for (int i = 0; i != 4; i++) deo += (int)((dv >> (i * 4)) & 15) != 15;
        dxAdd(cGold, 1, "FORMS SEEN", NULL);
        dxAdd(un >= 28 ? cCyan : cText, 0, "Unown", "%d / 28", un);
        dxAdd(deo >= 4 ? cCyan : cText, 0, "Deoxys", "%d / 4", deo);
        int f = dexFormCount(d, 0x334, 3, 6, 1);
        dxAdd(f >= 6 ? cCyan : cText, 0, "Rotom", "%d / 6", f);
        f = dexFormCount(d, 0x104 + 2, 2, 3, 0);
        dxAdd(f >= 3 ? cCyan : cText, 0, "Burmy", "%d / 3", f);
        f = dexFormCount(d, 0x104 + 3, 2, 3, 0);
        dxAdd(f >= 3 ? cCyan : cText, 0, "Wormadam", "%d / 3", f);
        f = dexFormCount(d, 0x334 + 6, 2, 3, 0);
        dxAdd(f >= 3 ? cCyan : cText, 0, "Pichu", "%d / 3", f);
    }
}

static void dxBuildNeeded(void) {
    snprintf(dxAuxTitle, sizeof dxAuxTitle, "TRADE OR EVOLVE");
    static const char *const hd[7] = { "", "READY TO EVOLVE (you have the earlier stage)", "READY TO TRADE-EVOLVE (you have the earlier stage)", "GET THE EARLIER STAGE FIRST", "TRADE FROM THE OTHER VERSION", "BREED (hatch from an Egg)", "OTHER GAMES OR EVENTS" };
    int cnt[7] = { 0 };
    for (int sp = 1; sp <= NSPEC; sp++) cnt[dxNeedCat(sp)]++;
    dxTopN = 0;
    dxTop("Needed from trade or evolution");
    dxTop("%d can evolve now, %d need a trade evolution", cnt[1], cnt[2]);
    dxTop("%d need an earlier stage, %d from the other version", cnt[3], cnt[4]);
    dxTop("%d to breed, %d from other games or events", cnt[5], cnt[6]);
    if (!dxMyVer) dxAdd(cDim, 0, "Tip: set My game version in the menu (SELECT).", NULL);
    for (int c = 1; c != 7; c++) {
        if (!cnt[c]) continue;
        dxAdd(c <= 2 ? cGC : cGold, 1, hd[c], "%d", cnt[c]);
        for (int sp = 1; sp <= NSPEC; sp++) {
            if (dxNeedCat(sp) != c) continue;
            char rt[40] = "";
            int pre = dxPre[sp];
            if (c <= 2 && pre) {
                int ne; const u8 *e = dxEvos(dxRec(pre), &ne);
                for (int i = 0; i != ne; i++) { if (dxRd16(e) == sp) { int n = e[2]; memcpy(rt, e + 3, n < 39 ? (size_t)n : 39); rt[n < 39 ? n : 39] = 0; break; } e += 3 + e[2]; }
            } else if (c == 3 && pre) snprintf(rt, sizeof rt, "needs %s", dexNameOf(pre));
            else if (c == 4) snprintf(rt, sizeof rt, "%s", dxVerName(dxVersion(sp)));
            else if (c >= 5) snprintf(rt, sizeof rt, "%s", dxHowLabel(sp));
            char l[56]; snprintf(l, sizeof l, "#%03d  %s", sp, dexNameOf(sp));
            dxAct = 3; dxActId = sp;
            dxAdd(cText, 0, l, "%s", rt);
        }
    }
    if (dxN == 0 || (dxN == 1 && !dxMyVer)) dxAdd(cCyan, 0, "Nothing needed. Everything is caught or wild.", NULL);
}

/* Living Dex: one of every Pokemon in the boxes, in National Dex order, 30 to a box */
static void dxBuildLiving(void) {
    snprintf(dxAuxTitle, sizeof dxAuxTitle, "LIVING DEX");
    u8 own[(NSPEC + 1)];
    dxOwned(own);
    int have = 0, dup = 0, regNot = 0;
    for (int sp = 1; sp <= NSPEC; sp++) { if (own[sp]) have++; if (own[sp] > 1) dup += own[sp] - 1; if (dxCaught(sp) && !own[sp]) regNot++; }
    dxTopN = 0;
    dxTop("Living Dex guide");
    dxTop("Stored in your party and boxes: %d / 493", have);
    dxTop("Still needed: %d     Spare duplicates: %d", NSPEC - have, dup);
    dxTop("Caught in the Pokedex but not stored: %d", regNot);
    dxAdd(cGold, 1, "WHAT IS A LIVING DEX", NULL);
    dxWrap(cDim, "One of every Pokemon kept in your boxes, in National Dex order. It needs 17 boxes of 30 (box 17 holds #481-#493). The plan below shows which boxes are done.", 52);
    dxAdd(cGold, 1, "BOX PLAN (A: open a box)", "%d / 493", have);
    for (int b = 0; b != 17; b++) {
        int lo = b * 30 + 1, hi = b * 30 + 30 > NSPEC ? NSPEC : b * 30 + 30, c = 0;
        for (int sp = lo; sp <= hi; sp++) c += own[sp] != 0;
        char l[56]; snprintf(l, sizeof l, "Box %d   #%03d - #%03d", b + 1, lo, hi);
        dxAct = 30; dxActId = b;
        dxAdd(c == hi - lo + 1 ? cCyan : c ? cText : cDim, 0, l, "%d / %d", c, hi - lo + 1);
    }
    /* easiest missing first */
    short ord[(NSPEC + 1)]; int n = 0;
    for (int sp = 1; sp <= NSPEC; sp++) if (!own[sp]) ord[n++] = (short)sp;
    for (int i = 1; i < n; i++) { short v = ord[i]; int j = i - 1; while (j >= 0 && (dxEff[ord[j]] > dxEff[v] || (dxEff[ord[j]] == dxEff[v] && ord[j] > v))) { ord[j + 1] = ord[j]; j--; } ord[j + 1] = v; }
    dxAdd(cGold, 1, "STILL NEEDED, EASIEST FIRST", "%d", n);
    for (int i = 0; i != n; i++) {
        int sp = ord[i];
        char l[56]; snprintf(l, sizeof l, "#%03d  %.40s", sp, (dexNameOf(sp) ? dexNameOf(sp) : "?"));
        dxAct = 3; dxActId = sp;
        dxAdd(dxCaught(sp) ? cText : cDim, 0, l, "%s", dxCaught(sp) && dxEff[sp] > 19 ? "registered, trade it back" : dxHowLabel(sp));
    }
    if (!n) dxAdd(cCyan, 0, "Living Dex complete!", NULL);
}

static void dxBuildBox(int b) {
    snprintf(dxAuxTitle, sizeof dxAuxTitle, "LIVING DEX BOX %d", b + 1);
    u8 own[(NSPEC + 1)];
    dxOwned(own);
    int lo = b * 30 + 1, hi = b * 30 + 30 > NSPEC ? NSPEC : b * 30 + 30, c = 0;
    for (int sp = lo; sp <= hi; sp++) c += own[sp] != 0;
    dxTopN = 0;
    dxTop("Living Dex: box %d", b + 1);
    dxTop("#%03d - #%03d    %d / %d stored", lo, hi, c, hi - lo + 1);
    for (int sp = lo; sp <= hi; sp++) {
        char l[56]; snprintf(l, sizeof l, "%02d  #%03d  %.28s", sp - lo + 1, sp, (dexNameOf(sp) ? dexNameOf(sp) : "?"));
        dxAct = 3; dxActId = sp;
        dxAdd(own[sp] ? cGC : cText, 0, l, "%s", own[sp] ? (own[sp] > 1 ? "stored (+spare)" : "stored") : dxCaught(sp) ? "registered only" : dxHowLabel(sp));
    }
}

static void dxBuildAux(void) {
    dxN = 0; dxTopN = 0; dxAct = 0;
    switch (dxAux) {
        case 1: dxBuildMoveList(); break;
        case 2: dxBuildMoveDet(dxAuxId); break;
        case 3: dxBuildAbilList(); break;
        case 4: dxBuildAbilDet(dxAuxId); break;
        case 5: dxBuildMenu(); break;
        case 6: dxBuildFilterMenu(); break;
        case 7: dxBuildChecklist(); break;
        case 8: dxBuildCompletion(); break;
        case 9: dxBuildNeeded(); break;
        case 10: dxBuildLiving(); break;
        case 11: dxBuildBox(dxAuxId); break;
        default: break;
    }
    dxCurFix();
}

/* ---- opening and leaving ---- */
static void dxOpenCommon(void) {
    dxOpen = 1;
    dxMarksLoad();
    dxSP = 0; dxAux = 0; dxAuxId = 0; dxCur = 0;
}

static void dxOpenScreen(void) {
    dxFromSave = 0; dxSave = 0;
    dxOpenCommon();
    if (!dxLoad()) return;
    if (!dxObt) { dxObtLoad(); dxEffort(); }
    dxDetail = 0; dxSlot = 0;
    dxRebuildList(); dxListFix();
}

static void dxOpenSave(void) {
    dxFromSave = 0; dxSave = 1;
    dxOpenCommon();
    if (!dxLoad()) return;
    if (!dxObt) { dxObtLoad(); dxEffort(); }
    dxDetail = 0; dxSlot = 0;
    dxRebuildList(); dxListFix();
}

static void drawDexAuxTop(void);

static void drawDexTop(void) {
    C2D_TargetClear(topT, cBg);
    C2D_SceneBegin(topT); curScrW = 400;
    headerBar(25);
    if (!dxBin) { T(8, 1, 0.7f, cText, "POKEDEX"); TF(8, 110, 0.36f, 384, cDim, "%s", dxErr); return; }
    if (dxAux && dxAux != 5 && dxAux != 6) { drawDexAuxTop(); return; }
    const u8 *r = dxRec(dxSel);
    T(8, 1, 0.7f, cText, "#%03d  %s", dxSel, dexNameOf(dxSel)); cryHi(dxSel);
    if (dxRegion && dxPosOf(dxSel)) TR(392, 6, 0.45f, cGold, "Sinnoh dex #%03d", dxPosOf(dxSel));
    if ((dxFromSave || dxSave) && svGen) {
        int i0 = dxSel - 1, cg = (svGen[svDexOff + 4 + (i0 >> 3)] >> (i0 & 7)) & 1, sn = (svGen[svDexOff + 4 + 0x40 + (i0 >> 3)] >> (i0 & 7)) & 1;
        TR(392, 6, 0.45f, cg ? cGC : sn ? cGold : cDim, "%s", cg ? "CAUGHT" : sn ? "SEEN" : "NOT SEEN");
    }
    int slot = dxSlotCur();
    if (slot >= 0) dxLoadSprite(slot);
    float sx = 8;
    C2D_DrawRectSolid(sx, 30, Z_PANEL, (NABIL + 1), (NABIL + 1), cPanel);
    C2D_DrawRectSolid(sx + 130, 30, Z_PANEL, (NABIL + 1), (NABIL + 1), cPanel);
    if (dxTexOk) { dxDrawSprite(0, sx + 12, 36, 1.2f); dxDrawSprite(1, sx + 142, 36, 1.2f); }
    else TC(sx + 62, 85, 0.4f, cDim, "no picture");
    TC(sx + 62, 155, 0.4f, cText, "Normal");
    TC(sx + 192, 155, 0.4f, cGold, "Shiny");
    if (slot >= 0) {
        const char *lb = dxSlotLabel(slot);
        char cap[40];
        snprintf(cap, sizeof cap, "%s%s%s", lb, lb[0] ? " - " : "", dxBackView ? "Back" : "Front");
        TC(sx + 62, 167, 0.36f, cDim, "%s", cap);
        TC(sx + 192, 167, 0.36f, cDim, "%s", cap);
        if (dxDetail) TC(sx + 128, 178, 0.34f, cDim, "Y: next picture  (%d of %d)", dxPicIdx() + 1, dxSlotN[dxSel] * 2);
        else TC(sx + 128, 178, 0.34f, cDim, "%d pictures  (open the entry to browse)", dxSlotN[dxSel] * 2);
    }
    /* types */
    float tpx = 8;
    for (int i = 0; i != 2; i++) {
        if (i && r[7] == r[6]) break;
        int t = r[6 + i] > 17 ? 9 : r[6 + i];
        C2D_DrawRectSolid(tpx, 188, Z_PANEL, 64, 16, dxTypeCol(t));
        TC(tpx + 32, 189, 0.4f, RGB(255, 255, 255), "%s", dxTypeName[t]);
        tpx += 70;
    }
    if (dxMark[dxSel]) TR(392, 190, 0.42f, cGold, "%s%s", (dxMark[dxSel] & 1) ? "WANT " : "", (dxMark[dxSel] & 2) ? "TEAM" : "");
    int v = dxVersion(dxSel);
    if (DXEXC1(v)) TF(8, 210, 0.42f, 250, cRed, "%s exclusive", VN1);
    else if (DXEXC2(v)) TF(8, 210, 0.42f, 250, cGC, "%s exclusive", VN2);
    else if (v && v != VALL) TF(8, 210, 0.42f, 250, cDim, "%s only", dxVerName(v));
    else if (v == 3) TF(8, 210, 0.4f, 250, cDim, "Wild in both versions");
    else TF(8, 210, 0.4f, 250, cDim, "Not found in the wild");
    TF(8, 224, 0.38f, 250, cGold, "How: %s", dxHowLabel(dxSel));
    /* base stats */
    int tot = 0;
    for (int i = 0; i != 6; i++) tot += r[i];
    T(268, 30, 0.4f, cGold, "BASE STATS");
    for (int i = 0; i != 6; i++) {
        float y = 50.0f + (float)i * 22;
        T(268, y, 0.36f, cDim, "%s", dxStatName[i]);
        TR(390, y, 0.4f, cText, "%d", r[i]);
        float w = (float)r[i] * 120.0f / 255.0f;
        C2D_DrawRectSolid(268, y + 14, Z_ROW, 122, 4, cPanel);
        C2D_DrawRectSolid(268, y + 14, Z_MARK, w, 4, r[i] >= 100 ? cGC : r[i] >= 60 ? cGold : cRed);
    }
    TR(390, 184, 0.4f, cText, "Total %d", tot);
}

static void dxDrawRows0(void) __attribute__((unused)); static void dxDrawRows(void) { if (dxAux != 1) { for (int i = 0; i != DX_ROWS; i++) { int k = dxPgScr + i; if (k >= dxN) break; const DxRow *r = &dxr[k]; float y = 27.0f + (float)i * 23.5f; float lm = 306, rm = 150; if (r->r[0]) { int a = (int)strlen(r->l), b = (int)strlen(r->r); lm = 304.0f * (float)a / (float)(a + b); if (lm < 40) lm = 40; rm = 304.0f - lm; } C2D_DrawRectSolid(0, y, Z_ROW, 320, 22.5f, k == dxCur ? cCursor : (r->hdr ? cDark : ((i & 1) ? cRow : cPanel))); TF(6, y + 3, 0.5f, lm, r->hdr == 2 ? cCyan : r->hdr ? cGold : r->col, "%s", r->l); if (r->r[0]) TRF(314, y + 4, 0.46f, rm, r->hdr == 2 ? cCyan : r->hdr ? cGold : cDim, "%s", r->r); } return; } C2D_DrawRectSolid(0, 27, Z_ROW, 320, 16, cDark); TF(6, 28, 0.38f, 104, cGold, "MOVE"); TF(112, 28, 0.38f, 50, cGold, "TYPE"); TF(164, 28, 0.38f, 46, cGold, "KIND"); TRF(252, 28, 0.38f, 38, cGold, "POWER"); TRF(284, 28, 0.38f, 30, cGold, "ACC"); TRF(314, 28, 0.38f, 26, cGold, "PP"); for (int i = 0; i != 7; i++) { int k = dxPgScr + i; if (k >= dxN) break; const DxRow *r = &dxr[k]; float y = 44.0f + (float)i * 24; char t[16] = "", c[16] = "", pw[8] = "", ac[8] = "", pp[8] = ""; sscanf(r->r, "%15s %15s %7s %7s %7s", t, c, pw, ac, pp); char *q = strstr(pp, "pp"); if (q) *q = 0; C2D_DrawRectSolid(0, y, Z_ROW, 320, 23, k == dxCur ? cCursor : ((i & 1) ? cRow : cPanel)); TF(6, y + 3, 0.5f, 104, r->col, "%s", r->l); TF(112, y + 4, 0.4f, 50, cDim, "%s", t); TF(164, y + 4, 0.4f, 46, cDim, "%s", c); TRF(252, y + 4, 0.46f, 38, cText, "%s", pw); TRF(284, y + 4, 0.46f, 30, cText, "%s", ac); TRF(314, y + 4, 0.46f, 26, cText, "%s", pp); } } static void dxDrawRows0(void) {
    for (int i = 0; i != 11; i++) {
        int k = dxPgScr + i;
        if (k >= dxN) break;
        const DxRow *r = &dxr[k];
        float y = 27.0f + (float)i * 17;
        C2D_DrawRectSolid(0, y, Z_ROW, 320, 16, k == dxCur ? cCursor : (r->hdr ? cDark : ((i & 1) ? cRow : cPanel)));
        TF(6, y + 1, 0.38f, r->r[0] ? 190 : 306, r->hdr == 2 ? cCyan : r->hdr ? cGold : r->col, "%s", r->l);
        if (r->r[0]) TRF(314, y + 1, 0.36f, 150, r->hdr == 2 ? cCyan : r->hdr ? cGold : cDim, "%s", r->r);
    }
}

static void dxDrawWrap(float x, float y, float sc, u32 col, const char *txt, int w, int maxl) {
    int n = (int)strlen(txt), p = 0;
    for (int k = 0; p < n && k < maxl; k++) {
        int e = p + w;
        if (e >= n) e = n; else { while (e > p && txt[e] != ' ') e--; if (e == p) e = p + w; }
        char l[100]; int len = e - p; if (len > 98) len = 98;
        memcpy(l, txt + p, (size_t)len); l[len] = 0;
        TF(x, y + (float)k * 18, sc, 376, col, "%s", l);
        p = e; while (txt[p] == ' ') p++;
    }
}

static void drawDexAuxTop(void) {
    TF(8, 1, 0.6f, 380, cText, "%s", dxAuxTitle);
    if ((dxAux == 1 || dxAux == 3) && dxN) {
        int id = dxr[dxCur].id;
        if (dxAux == 1 && id > 0 && id < (NMOVE + 1)) {
            const u8 *m = dxMoveTab() + 5 * id;
            T(12, 34, 0.7f, cGold, "%s", moveNames[id]);
            C2D_DrawRectSolid(12, 66, Z_PANEL, 64, 16, dxTypeCol(m[0] > 17 ? 9 : m[0]));
            TC(44, 67, 0.4f, RGB(255, 255, 255), "%s", dxTypeName[m[0] > 17 ? 9 : m[0]]);
            T(86, 66, 0.45f, cText, "%s", m[1] == 0 ? "Physical" : m[1] == 1 ? "Special" : "Status");
            { char pw[8], ac[8]; if (m[2]) snprintf(pw, sizeof pw, "%d", m[2]); else snprintf(pw, sizeof pw, "-"); if (m[3]) snprintf(ac, sizeof ac, "%d", m[3]); else snprintf(ac, sizeof ac, "-");
              T(12, 90, 0.45f, cText, "Power %s   Accuracy %s   PP %d", pw, ac, m[4]); }
            dxDrawWrap(12, 116, 0.45f, cDim, dxFlvTxt(2, id), 58, 4); { const char *fn = fieldNote(1, moveNames[id]); if (fn) { T(12, 178, 0.4f, cGold, "Outside battle"); dxDrawWrap(12, 192, 0.42f, cText, fn, 62, 2); } }
        } else if (dxAux == 3 && id > 0 && id < (NABIL + 1)) {
            T(12, 34, 0.7f, cGold, "%s", abilityNames[id]);
            dxDrawWrap(12, 76, 0.5f, cText, dxFlvTxt(3, id), 52, 4); { const char *fn = fieldNote(3, abilityNames[id]); if (fn) { T(12, 156, 0.4f, cGold, "Outside battle"); dxDrawWrap(12, 170, 0.42f, cText, fn, 62, 3); } }
        }
    } else for (int i = 0; i != dxTopN; i++) TF(12, 38 + (float)i * 22, i ? 0.5f : 0.65f, 376, i ? cText : cGold, "%s", dxTopL[i]);
}

static void drawDexBottom(void) {
    C2D_DrawRectSolid(0, 0, Z_PANEL, 320, 24, cRed);
    if (!dxBin) { TC(160, 3, 0.5f, cText, "POKEDEX"); TF(8, 40, 0.42f, 304, cDim, "%s", dxErr); return; }
    if (dxAux) {
        TF(6, 3, 0.5f, 308, cText, "%s", dxAuxTitle);
        dxDrawRows();
        const char *h = dxAux == 1 ? ((dxToolsRet || dxHomeRet) ? "up/down: scroll   A: open   Y: type   X: abilities   SELECT: search   B: back" : "up/down: scroll   A: open   Y: type   SELECT: search   B: back")
                      : dxAux == 3 ? ((dxToolsRet || dxHomeRet) ? "up/down: scroll   A: open   X: moves   SELECT: search   B: back" : "up/down: scroll   A: open   SELECT: search   B: back")
                      : dxAux == 5 || dxAux == 6 ? "up/down: pick   A: choose   B: back"
                      : "up/down: scroll   A: open   B: back";
        TF(6, 216, 0.34f, 308, cDim, "%s", h);
        TF(6, 228, 0.34f, 308, cDim, "%d / %d", dxN ? dxCur + 1 : 0, dxN);
        return;
    }
    if (!dxDetail) {
        TF(4, 3, 0.46f, 312, cText, "%s%s", dxRegion ? "SINNOH DEX" : "NATIONAL DEX", dxSave ? " (SAVE)" : "");
        if (dxFilt) TRF(316, 6, 0.38f, 150, cGold, "%s", dxFiltName[dxFilt]);
        if (!dxLN) TC(160, 100, 0.45f, cDim, "No Pokemon match this filter. Press Y.");
        for (int i = 0; i != 11; i++) {
            int idx = dxScr + i; if (i >= DX_LIST_ROWS) break;
            if (idx < 1 || idx > dxLN) continue;
            int sp = dxList[idx - 1];
            float y = 27.0f + (float)i * 24;
            C2D_DrawRectSolid(2, y, Z_ROW, 316, 23, sp == dxSel ? cCursor : ((i & 1) ? cRow : cPanel));
            const u8 *r = dxRec(sp);
            float nx = 8;
            if (dxSave) {
                int c = dxCaught(sp), s = dxSeen(sp);
                if (c) C2D_DrawRectSolid(9, y + 6, Z_MARK, 11, 11, cGC);
                else if (s) { C2D_DrawRectSolid(9, y + 6, Z_MARK, 11, 11, cGold); C2D_DrawRectSolid(11, y + 8, Z_MARK + 0.01f, 7, 7, sp == dxSel ? cCursor : ((i & 1) ? cRow : cPanel)); }
                else C2D_DrawRectSolid(13, y + 10, Z_MARK, 3, 3, cDim);
                nx = 26;
            }
            TF(nx, y + 2, 0.52f, 176 - (nx - 8), sp == dxSel ? cText : (dxSave && !dxCaught(sp) ? cDim : cText), "#%03d  %s", dxNo(sp), dexNameOf(sp));
            if (dxMark[sp]) TR(202, y + 3, 0.46f, cGold, "%s%s", (dxMark[sp] & 1) ? "*" : "", (dxMark[sp] & 2) ? "T" : "");
            for (int t = 0; t != 2; t++) {
                if (t && r[7] == r[6]) break;
                int ty = r[6 + t] > 17 ? 9 : r[6 + t];
                C2D_DrawRectSolid(206.0f + (float)t * 56, y + 2, Z_MARK, 54, 19, dxTypeCol(ty));
                tx(2, 233.0f + (float)t * 56, y + 4, 0.4f, 50, RGB(255, 255, 255), "%s", dxTypeName[ty]);
            }
        }
        TF(4, 226, 0.34f, 312, cDim, "A: details  X: dex  Y: filter  SELECT: menu  B: back");
        return;
    }
    int cs = dxFlat ? dxCurSec() : dxPage;
    TC(160, 3, 0.5f, cText, dxPageName[cs]);
    dxDrawRows();
    if (dxFlat) {
        TF(6, 216, 0.34f, 308, cDim, "A: open / expand  SELECT: menu%s%s  B: back", dxSlotN[dxSel] > 0 ? "  Y: pic" : "", cs == 7 ? "  X: sort" : "");
        TF(6, 228, 0.34f, 308, cDim, "up/down: scroll   left/right: +-10   L/R: section");
    } else {
        TF(6, 216, 0.34f, 308, cDim, "L/R: page  A: open  SELECT: menu%s%s  B: back", dxSlotN[dxSel] > 0 ? "  Y: pic" : "", dxPage == 7 ? "  X: sort" : "");
        TF(6, 228, 0.34f, 308, cDim, "%d / %d  %s", dxPage + 1, DX_NP, dxPageName[dxPage]);
    }
}

static void dxMenuCmd(int c) {
    int sp = dxSel;
    char q[32];
    switch (c) {
        case 10: if (dxAskText("Pokemon name", q, sizeof q)) { dxSearchSpecies(q); dxSP = 0; dxAux = 0; dxDetail = 0; } break;
        case 11: dxGo(6, 0); dxCur = dxFilt; dxCurFix(); break;
        case 12: dxMark[sp] ^= 1; dxMarksSave(); if (dxFilt == 22) { dxRebuildList(); dxListFix(); } break;
        case 13: dxMark[sp] ^= 2; dxMarksSave(); if (dxFilt == 23) { dxRebuildList(); dxListFix(); } break;
        case 14: dxGo(1, 0); break;
        case 15: dxGo(3, 0); break;
        case 16: dxGo(7, 0); break;
        case 17: dxMyVer = (dxMyVer + 1) % (NVER + 1); dxMarksSave(); dxRebuildList(); dxListFix(); break;
        case 18: dxGo(8, 0); break;
        case 19: dxApplyFilter(27); break;
        case 20: dxGo(9, 0); break;
        case 21: dxGo(10, 0); break;
        default: break;
    }
}

static void dxRowAct(void) {
    if (!dxN || dxCur < 0 || dxCur >= dxN) return;
    int a = dxr[dxCur].act, id = dxr[dxCur].id;
    if (a == 9 && dxr[dxCur].hdr == 2) {
        dxSecOpen[id] ^= 1; dxBuild();
        for (int k = 0; k != dxN; k++) if (dxr[k].act == 9 && dxr[k].hdr == 2 && dxr[k].id == id) { dxCur = k; break; }
        dxPgScr = dxCur; dxCurFix();
        return;
    }
    if (a == 1) dxGo(2, id);
    else if (a == 2) dxGo(4, id);
    else if (a == 3) dxGoSp(id);
    else if (a == 30) dxGo(11, id);
    else if (a >= 40 && a < 70) dxApplyFilter(a - 40);
    else if (a >= 10 && a <= 21) { dxPop(); dxMenuCmd(a); }
}

static void dxSecJump(int d) { int c = dxCur < 0 ? 0 : dxCur, t = -1; if (d > 0) { for (int k = c + 1; k < dxN; k++) if (dxr[k].act == 9 && dxr[k].hdr == 2) { t = k; break; } if (t < 0) for (int k = 0; k < dxN; k++) if (dxr[k].act == 9 && dxr[k].hdr == 2) { t = k; break; } } else { for (int k = c - 1; k >= 0; k--) if (dxr[k].act == 9 && dxr[k].hdr == 2) { t = k; break; } if (t < 0) for (int k = dxN - 1; k >= 0; k--) if (dxr[k].act == 9 && dxr[k].hdr == 2) { t = k; break; } } if (t >= 0) { dxCur = t; dxCurFix(); } }static void dxRowsMove(u32 rep) {
    if ((rep & KEY_DOWN) && dxN > 1 && dxCur >= dxN - 1) dxCur = -1;       /* past the last row: wrap to the top */
    if ((rep & KEY_UP) && dxN > 1 && dxCur <= 0) dxCur = dxN;              /* above the first row: wrap to the bottom */
    if (rep & KEY_DOWN) dxCur++;
    if (rep & KEY_UP) dxCur--;
    if (rep & KEY_RIGHT) dxCur += 10;
    if (rep & KEY_LEFT) dxCur -= 10;
    dxCurFix();
}

static int gOpen; static void dxLeave(void) { dxOpen = 0; if (dxSave) { dxSave = 0; gOpen = 1; } else if (dxToolsRet) { dxToolsRet = 0; dxToolsBack = 1; } else homeOpen = 1; }

static void dexInput(u32 down, u32 rep) {
    if (!dxBin) { if (down & KEY_B) dxLeave(); return; }
    if (dxAux) {
        dxRowsMove(rep);
        if (down & KEY_A) { dxRowAct(); return; }
        if (down & KEY_B) { if (dxSP) dxPop(); else if ((dxToolsRet || dxHomeRet)) { dxLeave(); } else dxAux = 0; return; }
        if ((dxToolsRet || dxHomeRet) && !dxSP && (dxAux == 1 || dxAux == 3) && (down & KEY_X)) { dxAux = dxAux == 1 ? 3 : 1; dxCur = 0; dxPgScr = 0; dxBuildAux(); return; } if (dxAux == 1 && (down & KEY_Y)) { dxMvType = dxMvType >= 17 ? -1 : dxMvType + 1; dxCur = 0; dxPgScr = 0; dxBuildAux(); return; }
        if ((dxAux == 1 || dxAux == 3) && (down & KEY_SELECT)) {
            char q[32];
            if (dxAskText(dxAux == 1 ? "Move name" : "Ability name", q, sizeof q)) {
                int best = -1, bs = 0;
                for (int k = 0; k != dxN; k++) { int m = dxNameMatch(dxr[k].l, q); if (m > bs) { bs = m; best = k; if (m == 2) break; } }
                if (best >= 0) { dxCur = best; dxCurFix(); }
            }
        }
        return;
    }
    if (!dxDetail) {
        if (down & KEY_SELECT) { dxGo(5, 0); return; }
        if (down & KEY_Y) { dxGo(6, 0); dxCur = dxFilt; dxCurFix(); return; }
        if (down & KEY_B) { dxLeave(); return; }
        if (down & KEY_X) {
            if (DX_REGION_OK) dxRegion = !dxRegion;
            dxRebuildList();
            if (!dxIdx(dxSel) && dxLN) dxSel = dxList[0];
            dxScr = 1; dxListFix();
            int p0 = dxIdx(dxSel); dxScr = p0 > DX_LIST_ROWS / 2 ? p0 - DX_LIST_ROWS / 2 : 1; dxListFix();
        }
        if (!dxLN) return;
        int prev = dxSel, pos = dxIdx(dxSel);
        if (!pos) pos = 1;
        if (rep & KEY_DOWN) pos++;
        if (rep & KEY_UP) pos--;
        if (rep & KEY_RIGHT) pos += 10;
        if (rep & KEY_LEFT) pos -= 10;


        if (pos < 1) pos = 1;
        if (pos > dxLN) pos = dxLN;
        dxSel = dxList[pos - 1];
        if (dxSel != prev) dxSlot = 0;
        if (pos < dxScr) dxScr = pos;
        if (pos >= dxScr + DX_LIST_ROWS) dxScr = pos - DX_LIST_ROWS + 1;
        if (down & KEY_A) { dxDetail = 1; dxPage = 0; dxPgScr = 0; dxCur = 0; dxSecInit = 0; dxBuild(); }
        return;
    }
    if (down & KEY_SELECT) { dxGo(5, 0); return; }
    if ((down & KEY_Y) && dxSlotN[dxSel] > 0) dxSlot++;
    int pp = dxPage, rb = 0; if (dxFlat) { if (down & KEY_R) dxSecJump(1); if (down & KEY_L) dxSecJump(-1); }
    if (!dxFlat) {


    }
    if ((down & KEY_X) && (dxFlat ? dxCurSec() == 7 : dxPage == 7)) { dxSortMode = !dxSortMode; if (!dxFlat) { dxPgScr = 0; dxCur = 0; } rb = 1; }
    if (dxPage != pp) { dxPgScr = 0; dxCur = 0; rb = 1; }
    if (rb) dxBuild();
    dxRowsMove(rep);
    if (down & KEY_A) { dxRowAct(); return; }
    if (down & KEY_B) {
        if (dxFromSave) { dxFromSave = 0; dxOpen = 0; homeOpen = 1; return; }
        if (dxSP) dxPop(); else { dxDetail = 0; dxListFix(); }
    }
}



/* ------------------------------------------------------------------ save import (DP / Pt cartridge or SD file) */
#ifndef SAVE_ROOT
#define SAVE_ROOT "sdmc:"
#endif
#undef SAVE_DIR
#define SAVE_DIR   SAVE_ROOT "/3ds/dppt_companion"
#define SV_FILE    SAVE_DIR "/cart.sav"
#define SD_IMPORT  SAVE_DIR "/import.sav"
#define AUTO_FILE  SAVE_DIR "/auto.cfg"
#define FOOT       0x14
#define SAVE_MAGIC 0x20060623ul
static const unsigned long gGen[2] = { 0xC100, 0xCF2C };       /* DP, Pt */
static const unsigned long gSto[2] = { 0x121E0, 0x121E4 };
static int autoSync = 0, firstOpen = 0, svGame = 0;            /* svGame: 0 Diamond/Pearl, 1 Platinum */
static const char *statusMsg = "";
static char syncMsg[96] = "";
static int toastT = 0; static char toastA[48] = "", toastB[64] = "";

static int sprPt = 1, sprFixed = 0;                                          /* picture set: 1 Platinum, 0 Diamond / Pearl */
static void regApply(void) {
    dxJoSp = sprPt ? dxRegPt : dxRegDp; dxJoN = sprPt ? DX_REG_PT_N : DX_REG_DP_N;
    memset(dxJoNo, 0, sizeof dxJoNo);
}
static void sprApply(void) {
    dxSprMask = sprPt ? 1 : 2; regApply();
    if (dxSprTab) { dxSprIndex(); dxFreeTex(); }
}
static int svNat(void) {
    if (!svGen) return 0;
    return svGen[svDexOff + (svGame ? 793 : 0x139)] != 0;
}
static void svSetGame(int pt) {
    svGame = pt;
    svDexOff = -1; svTrOff = pt ? 0x68 : 0x64; svPartyOff = pt ? 0xA0 : 0x98;
    if (svGen) for (unsigned long o = 0x1000; o + 4 <= gGen[pt] - FOOT - 0x40; o += 4) if (rd32(svGen + o) == 0xBEEFCAFEul) { svDexOff = (int)o; break; }
    if (svDexOff < 0) svDexOff = pt ? 0x1328 : 0x12DC;
}
/* valid footer: magic, size field, id and CRC */
static int blkOk(const unsigned char *b, unsigned long sz) {
    const unsigned char *f = b + sz - FOOT;
    if (rd32(f + 0xC) != SAVE_MAGIC || rd32(f + 8) != sz) return 0;
    return crc16ccitt(b, sz - FOOT) == rd16(f + 0x12);
}
/* 1 if block a is newer than b */
static int blkNewer(const unsigned char *a, const unsigned char *b, unsigned long sz) {
    int f = cmpCounter(rd32(a + sz - FOOT), rd32(b + sz - FOOT));
    if (f == 0) f = cmpCounter(rd32(a + sz - FOOT + 4), rd32(b + sz - FOOT + 4));
    return f;
}
/* picks the newest valid copy of one block; -1 if neither is valid */
static int blkPick(const unsigned char *a, const unsigned char *b, unsigned long sz) {
    int oa = blkOk(a, sz), ob = blkOk(b, sz);
    if (oa && ob) return blkNewer(a, b, sz) < 0 ? 1 : 0;
    return oa ? 0 : (ob ? 1 : -1);
}
/* ga/gb: the two General copies (at least 0xCF2C bytes). Returns the game (0 DP, 1 Pt), or -1 */
static int svDetect(const unsigned char *ga, const unsigned char *gb, int *copy) {
    for (int g = 0; g != 2; g++) { int p = blkPick(ga, gb, gGen[g]); if (p >= 0) { *copy = p; return g; } }
    return -1;
}
#define HOF_SZ   10928
static unsigned char *svHof = NULL;          /* Hall of Fame block (extra save, 0x20000 / 0x60000), or NULL */
static void svFreeAll(void) { free(svGen); free(svSto); free(svHof); svGen = svSto = svHof = NULL; svBoxOk = 0; }
static int hofSane(const unsigned char *h) { unsigned nx = rd32(h + 10920), tot = rd32(h + 10924); return nx < 30 && tot <= 9999 && (tot >= 30 || nx == tot); }
/* keeps copies of the chosen blocks (and stores them on the SD card) */
static void svKeep(int pt, const unsigned char *gen, const unsigned char *sto, const unsigned char *hof) {
    svFreeAll();
    svGen = (unsigned char *)malloc(gGen[pt]);
    if (!svGen) return;
    memcpy(svGen, gen, gGen[pt]);
    if (sto) { svSto = (unsigned char *)malloc(gSto[pt]); if (svSto) { memcpy(svSto, sto, gSto[pt]); svBoxOk = 1; } }
    if (hof) { svHof = (unsigned char *)malloc(HOF_SZ); if (svHof) memcpy(svHof, hof, HOF_SZ); }
    svSetGame(pt);
    sprPt = pt; sprFixed = 0; sprApply();
    mkdir(SAVE_ROOT "/3ds", 0777); mkdir(SAVE_DIR, 0777);
    FILE *f = fopen(SV_FILE, "wb");
    if (!f) return;
    unsigned char hd[8] = { 'D', 'P', 'C', '1', (unsigned char)pt, (unsigned char)svBoxOk, (unsigned char)(svHof != NULL), 0 };
    int ok = fwrite(hd, 1, 8, f) == 8 && fwrite(svGen, 1, gGen[pt], f) == gGen[pt];
    if (ok && svBoxOk) ok = fwrite(svSto, 1, gSto[pt], f) == gSto[pt];
    if (ok && svHof) ok = fwrite(svHof, 1, HOF_SZ, f) == HOF_SZ;
    fclose(f);
}
static void svLoad(void) {
    FILE *f = fopen(SV_FILE, "rb");
    if (!f) return;
    unsigned char hd[8];
    if (fread(hd, 1, 8, f) == 8 && memcmp(hd, "DPC1", 4) == 0 && hd[4] < 2) {
        int pt = hd[4];
        unsigned char *g = (unsigned char *)malloc(gGen[pt]);
        if (g && fread(g, 1, gGen[pt], f) == gGen[pt] && blkOk(g, gGen[pt])) {
            unsigned char *s = NULL;
            if (hd[5]) { s = (unsigned char *)malloc(gSto[pt]); if (s && fread(s, 1, gSto[pt], f) != gSto[pt]) { free(s); s = NULL; } }
            unsigned char *h = NULL;
            if (hd[6]) { h = (unsigned char *)malloc(HOF_SZ); if (h && fread(h, 1, HOF_SZ, f) != HOF_SZ) { free(h); h = NULL; } }
            svFreeAll();
            svGen = g; svSto = s; svHof = h; svBoxOk = s != NULL; svSetGame(pt);
            if (!sprFixed) { sprPt = pt; sprApply(); }
            g = NULL;
        }
        free(g);
    }
    fclose(f);
}
/* a / b: the full 512 KB layout is read through rd(off, buf, n); copy offsets 0 and 0x40000 */
typedef int (*SvRead)(unsigned long off, unsigned char *buf, unsigned long n, void *ctx);
static const char *svImport(SvRead rd, void *ctx) {
    unsigned char *ga = (unsigned char *)malloc(gGen[1]), *gb = (unsigned char *)malloc(gGen[1]);
    unsigned char *sa = (unsigned char *)malloc(gSto[1]), *sb = (unsigned char *)malloc(gSto[1]);
    const char *err = NULL;
    if (!ga || !gb || !sa || !sb) err = "Out of memory";
    else if (!rd(0, ga, gGen[1], ctx) || !rd(0x40000, gb, gGen[1], ctx)) err = "Read failed";
    else {
        int cp, g = svDetect(ga, gb, &cp);
        if (g < 0) err = "Not a Diamond, Pearl or Platinum save";
        else {
            const unsigned char *gen = cp ? gb : ga, *sto = NULL;
            if (rd(gGen[g], sa, gSto[g], ctx) && rd(0x40000 + gGen[g], sb, gSto[g], ctx)) {
                int p = blkPick(sa, sb, gSto[g]);
                if (p >= 0) sto = p ? sb : sa;
            }
            unsigned char *hb = (unsigned char *)malloc(2 * HOF_SZ);
            const unsigned char *hof = NULL;
            if (hb && rd(0x20000, hb, HOF_SZ, ctx) && rd(0x60000, hb + HOF_SZ, HOF_SZ, ctx)) hof = hofSane(hb) ? hb : (hofSane(hb + HOF_SZ) ? hb + HOF_SZ : NULL);
            svKeep(g, gen, sto, hof);
            free(hb);
            if (!svGen) err = "Out of memory";
            else snprintf(syncMsg, sizeof syncMsg, "Synced %s", g ? "Platinum" : "Diamond / Pearl");
        }
    }
    free(ga); free(gb); free(sa); free(sb);
    return err;
}
static int cartRd(unsigned long off, unsigned char *buf, unsigned long n, void *ctx) {
    int ir = *(int *)ctx;
    return !R_FAILED(spiReadSave(ir, (u32)off, buf, (u32)n));
}
static int fileRd(unsigned long off, unsigned char *buf, unsigned long n, void *ctx) {
    FILE *f = (FILE *)ctx;
    return fseek(f, (long)off, SEEK_SET) == 0 && fread(buf, 1, n, f) == n;
}
static void svFinish(const char *err) {
    if (err) { snprintf(syncMsg, sizeof syncMsg, "%s", err); statusMsg = syncMsg; }
    else { statusMsg = syncMsg; ledFlash(); }
}
static void syncCart(void) {
    bool in = false;
    if (R_FAILED(FSUSER_CardSlotIsInserted(&in)) || !in) { statusMsg = "No cartridge in the slot"; return; }
    FS_CardType ct;
    if (!R_FAILED(FSUSER_GetCardType(&ct)) && ct != CARD_TWL) { statusMsg = "That is a 3DS cartridge, not DS"; return; }
    if (R_FAILED(pxiDevInit())) { statusMsg = "Can't open card access"; return; }
    int ir = 1;
    unsigned long j = spiProbe(1);
    if (!j) { ir = 0; j = spiProbe(0); }
    const char *err = j ? svImport(cartRd, &ir) : "No flash save chip found";
    pxiDevExit();
    svFinish(err);
}
static void syncFile(void) {
    FILE *f = fopen(SD_IMPORT, "rb");
    if (!f) { statusMsg = "No import.sav found (see About)"; return; }
    fseek(f, 0, SEEK_END);
    long n = ftell(f);
    const char *err = n >= 0x40000 + 0xCF2C ? svImport(fileRd, f) : (n >= 0xCF2C ? NULL : "File is too small");
    if (n < 0x40000 + 0xCF2C && n >= 0xCF2C) err = "Needs a full 512 KB save file";
    fclose(f);
    svFinish(err);
}
static void autoLoad(void) {
    FILE *f = fopen(AUTO_FILE, "rb");
    autoSync = 0;
    if (!f) {
#ifndef NO_FIRST_RUN
        firstOpen = 1;
#endif
        return;
    }
    autoSync = fgetc(f) == '1';
    int c2 = fgetc(f);
    if (c2 == '0' || c2 == '1') { sprPt = c2 == '1'; sprFixed = 1; }
    fclose(f);
}
static void autoSave(void) {
    mkdir(SAVE_ROOT "/3ds", 0777); mkdir(SAVE_DIR, 0777);
    FILE *f = fopen(AUTO_FILE, "wb");
    if (!f) return;
    fputc(autoSync ? '1' : '0', f);
    if (sprFixed) fputc(sprPt ? '1' : '0', f);
    fclose(f);
}
static void startupSync(void) {
    syncCart();
    if (statusMsg == syncMsg && strncmp(syncMsg, "Synced", 6) == 0) {
        snprintf(toastA, sizeof toastA, "Cartridge save data loaded");
        snprintf(toastB, sizeof toastB, "%.63s", syncMsg);
    } else if (svGen) {
        snprintf(toastA, sizeof toastA, "Cartridge not read");
        snprintf(toastB, sizeof toastB, "Showing the last saved copy of your game data");
    }
    toastT = toastA[0] ? 360 : 0;
    if (strcmp(statusMsg, "No cartridge in the slot") == 0) statusMsg = "";
}
/* ------------------------------------------------------------------ HOME hub and main loop (Diamond, Pearl and Platinum Companion) */
static int quitReq = 0;

/* ------------------------------------------------------------------ Game save info */
#include "info_names.h"
static void ioDiag(const char *name, long n, const unsigned char *b, size_t got) {
    snprintf(ioMsg, sizeof ioMsg, "%s: size %ld, mem %s, read %lu, head %02X%02X%02X%02X, err %d", name, n, b ? "ok" : "FAIL", (unsigned long)got, b ? b[0] : 0, b ? b[1] : 0, b ? b[2] : 0, b ? b[3] : 0, errno);
}
static int svCount(int off);
#define IR_MAX 760
typedef struct { char l[96]; char r[56]; u32 col; short hdr, mon, kind; } GRow;
static GRow gr[IR_MAX];
static int ngr = 0, gSec = 0, gCur = 0, gScr = 0, gDet = 0, gBagOff = -1;
#define GSECS 10
static const char *const gSecName[GSECS] = { "TRAINER", "PARTY", "BOXES", "BAG", "EV AND IV", "RECORDS", "MAILBOX", "HALL OF FAME", "POKEDEX", "STORY" };
static void gBuildStory(void);
static void gStoryOpenGuide(void);
static int wtFromG = 0;
static int gStoryHide = 0;
static const char *const gBadge[8] = { "Coal Badge", "Forest Badge", "Cobble Badge", "Fen Badge", "Relic Badge", "Mine Badge", "Icicle Badge", "Beacon Badge" };
static void gAdd(u32 col, int hdr, int mon, const char *l, const char *fmt, ...) {
    if (ngr >= IR_MAX) return;
    GRow *r = &gr[ngr++];
    snprintf(r->l, sizeof r->l, "%s", l);
    r->r[0] = 0;
    if (fmt) { va_list ap; va_start(ap, fmt); vsnprintf(r->r, sizeof r->r, fmt, ap); va_end(ap); }
    r->col = col; r->hdr = (short)hdr; r->mon = (short)mon; r->kind = 0;
}
static void gNum(char *o, size_t n, unsigned long v) {
    char t[24]; snprintf(t, sizeof t, "%lu", v);
    size_t l = strlen(t), j = 0;
    for (size_t i = 0; i != l && j + 2 < n; i++) { if (i && (l - i) % 3 == 0) o[j++] = ','; o[j++] = t[i]; }
    o[j] = 0;
}
/* pocket layout of the Bag (items 165, key 50, TM/HM 100, mail 12, medicine 40, berries 64, balls 15, battle 30; 4 bytes each) */
static const struct { const char *name; int n; } gPocket[8] = { { "ITEMS", 165 }, { "KEY ITEMS", 50 }, { "TMs & HMs", 100 }, { "MAIL", 12 },
    { "MEDICINE", 40 }, { "BERRIES", 64 }, { "POKE BALLS", 15 }, { "BATTLE ITEMS", 30 } };
static int bagValid(int off) {
    if (off < 0x500 || off + 4 * 476 > (int)gGen[svGame] - FOOT) return 0;
    int any = 0;
    for (int i = 0; i != 476; i++) {
        unsigned id = rd16(svGen + off + 4 * i), c = rd16(svGen + off + 4 * i + 2);
        if (id > 467 || c > 999 || (id == 0) != (c == 0)) return 0;
        any |= id != 0;
    }
    return any;
}
static int bagFind(void) {
    int exp = svGame ? 0x630 : 0x624;
    if (bagValid(exp)) return exp;
    for (int d = 4; d <= 0x80; d += 4) { if (bagValid(exp + d)) return exp + d; if (bagValid(exp - d)) return exp - d; }
    return -1;
}
static const unsigned char *gMonPtr(int code) {
    if (code >= 0x100) { int b = (code - 0x100) / 30, sl = (code - 0x100) % 30; return svSto ? svSto + 4 + (b * 30 + sl) * 136 : NULL; }
    return svGen + svPartyOff + 236 * (code - 1);
}
static int gMon(int code, Mon *m) { const unsigned char *p = gMonPtr(code); return p && pk4Decode(p, code < 0x100, m); }
static void gMonName(const Mon *m, char *o, size_t n) {
    if (m->egg) snprintf(o, n, "Egg");
    else if (m->nick[0]) snprintf(o, n, "%s", m->nick);
    else snprintf(o, n, "%s", speciesNames[m->species - 1]);
}
static void gBuildTrainer(void) {
    const unsigned char *g = svGen; int t = svTrOff;
    char nm[24], b[32];
    g4text(g + t, 8, nm, sizeof nm);
    gAdd(cGold, 1, 0, "TRAINER", NULL);
    gAdd(cText, 0, 0, "Game", "%s", svGame ? "Platinum" : "Diamond / Pearl");
    gAdd(cText, 0, 0, "Name", "%s", nm);
    gAdd(cText, 0, 0, "Gender", "%s", g[t + 0x18] ? "Girl" : "Boy");
    gAdd(cText, 0, 0, "Trainer ID", "%05u", rd16(g + t + 0x10));
    gAdd(cText, 0, 0, "Secret ID", "%05u", rd16(g + t + 0x12));
    gNum(b, sizeof b, rd32(g + t + 0x14));
    gAdd(cText, 0, 0, "Money", "$%s", b);
    gAdd(cText, 0, 0, "Play time", "%u:%02u:%02u", rd16(g + t + 0x22), g[t + 0x24], g[t + 0x25]);
    int nb = 0; for (int i = 0; i != 8; i++) nb += (g[t + 0x1A] >> i) & 1;
    gAdd(cGold, 1, 0, "GYM BADGES", "%d / 8", nb);
    for (int i = 0; i != 8; i++) { int h = (g[t + 0x1A] >> i) & 1; gAdd(h ? cGC : cDim, 0, 0, gBadge[i], "%s", h ? "[x]" : "[ ]"); }
    gAdd(cGold, 1, 0, "POKEDEX", NULL);
    gAdd(cText, 0, 0, "Caught / seen", "%d / %d", svCount(4), svCount(0x44));
    gAdd(svNat() ? cCyan : cDim, 0, 0, "National Dex", "%s", svNat() ? "unlocked" : "not yet");
}
static void gBuildParty(void) {
    int n = svGen[svPartyOff - 4]; if (n > 6) n = 6;
    gAdd(cGold, 1, 0, "PARTY", "%d Pokemon   (A: details)", n);
    for (int i = 0; i != n; i++) {
        Mon m; char nm[40], l[56];
        if (!gMon(i + 1, &m)) { gAdd(cDim, 0, 0, "(unreadable)", NULL); continue; }
        gMonName(&m, nm, sizeof nm);
        snprintf(l, sizeof l, "%d. %s%s", i + 1, m.shiny ? "* " : "", nm);
        if (m.egg) gAdd(cText, 0, i + 1, l, NULL);
        else gAdd(cText, 0, i + 1, l, "Lv %d  HP %d/%d", m.level, m.hp, m.maxhp);
    }
}
static void gBuildBoxes(void) {
    if (!svBoxOk) { gAdd(cDim, 0, 0, "Boxes were not read from this save.", NULL); return; }
    int total = 0;
    for (int b = 0; b != 18; b++) {
        int first = ngr, cnt = 0;
        gAdd(cGold, 1, 0, "BOX", NULL);
        for (int sl = 0; sl != 30; sl++) {
            Mon m; char nm[40], l[56];
            if (!gMon(0x100 + b * 30 + sl, &m)) continue;
            gMonName(&m, nm, sizeof nm);
            snprintf(l, sizeof l, "%02d  %s%s", sl + 1, m.shiny ? "* " : "", nm);
            if (m.egg) gAdd(cText, 0, 0x100 + b * 30 + sl, l, NULL);
            else gAdd(cText, 0, 0x100 + b * 30 + sl, l, "Lv %d", m.level);
            cnt++;
        }
        snprintf(gr[first].l, sizeof gr[first].l, "BOX %d", b + 1);
        snprintf(gr[first].r, sizeof gr[first].r, "%d / 30", cnt);
        total += cnt;
        if (!cnt) ngr = first;
    }
    (void)total;
}
static void gBuildBag(void) {
    if (gBagOff < 0) gBagOff = bagFind();
    if (gBagOff < 0) { gAdd(cDim, 0, 0, "Bag not found in this save.", NULL); return; }
    int off = gBagOff;
    for (int p = 0; p != 8; p++) {
        int have = 0;
        for (int i = 0; i != gPocket[p].n; i++) if (rd16(svGen + off + 4 * i)) have++;
        gAdd(cGold, 1, 0, gPocket[p].name, "%d kinds", have);
        for (int i = 0; i != gPocket[p].n; i++) {
            unsigned id = rd16(svGen + off + 4 * i), c = rd16(svGen + off + 4 * i + 2);
            if (id) gAdd(cText, 0, 0, id <= 536 ? itemNames[id] : "?", "x%u", c);
        }
        off += 4 * gPocket[p].n;
    }
}
static void gBuildDetail(void) {
    Mon m; char nm[40], b[48];
    if (!gMon(gDet, &m)) { gAdd(cDim, 0, 0, "(unreadable)", NULL); return; }
    gMonName(&m, nm, sizeof nm);
    gAdd(cGold, 1, 0, nm, "%s", m.egg ? "" : speciesNames[m.species - 1]);
    if (m.egg) { gAdd(cText, 0, 0, "An egg.", NULL); return; }
    gAdd(cText, 0, 0, "Level", "%d", m.level);
    gAdd(cText, 0, 0, "Nature", "%s", natureNames[m.nature]);
    gAdd(cText, 0, 0, "Ability", "%s", m.ability > 0 && m.ability <= NABIL ? abilityNames[m.ability] : "?");
    gAdd(cText, 0, 0, "Held item", "%s", m.item > 0 && m.item <= 536 ? itemNames[m.item] : "none");
    gAdd(cText, 0, 0, "Gender", "%s", m.gender == 2 ? "none" : (m.gender ? "Female" : "Male"));
    gAdd(cText, 0, 0, "Friendship", "%d", m.friendship);
    gAdd(cText, 0, 0, "Shiny", "%s", m.shiny ? "yes" : "no");
    gAdd(cGold, 1, 0, "MOVES", NULL);
    for (int i = 0; i != 4; i++) if (m.moves[i] > 0 && m.moves[i] <= NMOVE) gAdd(cText, 0, 0, moveNames[m.moves[i]], NULL);
    static const char *const st[6] = { "HP", "Atk", "Def", "Spe", "SpA", "SpD" };
    /* stored order is HP, Atk, Def, Spe, SpA, SpD */
    gAdd(cGold, 1, 0, "IVs", NULL);
    snprintf(b, sizeof b, "%d/%d/%d", m.iv[0], m.iv[1], m.iv[2]); gAdd(cText, 0, 0, "HP / Atk / Def", "%s", b);
    snprintf(b, sizeof b, "%d/%d/%d", m.iv[4], m.iv[5], m.iv[3]); gAdd(cText, 0, 0, "SpA / SpD / Spe", "%s", b);
    gAdd(cGold, 1, 0, "EVs", NULL);
    snprintf(b, sizeof b, "%d/%d/%d", m.ev[0], m.ev[1], m.ev[2]); gAdd(cText, 0, 0, "HP / Atk / Def", "%s", b);
    snprintf(b, sizeof b, "%d/%d/%d", m.ev[4], m.ev[5], m.ev[3]); gAdd(cText, 0, 0, "SpA / SpD / Spe", "%s", b);
    (void)st;
    gAdd(cGold, 1, 0, "ORIGIN", NULL);
    gAdd(cText, 0, 0, "Original trainer", "%s", m.ot);
    gAdd(cText, 0, 0, "ID / Secret ID", "%05d / %05d", m.tid, m.sid);
    gAdd(cText, 0, 0, "Met at level", "%d", m.metLv);
}
static u32 gIvCol(int p31) {
    switch (p31) {
        case 2: return RGB(176, 206, 232);
        case 3: return RGB(150, 220, 170);
        case 4: return RGB(120, 226, 120);
        case 5: return RGB(238, 204, 104);
        case 6: return RGB(250, 150, 190);
        default: return cText;
    }
}
static void gEvIvRow(int code) {
    Mon m; char nm[40], l[96], pay[56];
    if (!gMon(code, &m) || m.egg || m.species < 1 || m.species > 493) return;
    static const int ord[6] = { 0, 1, 2, 4, 5, 3 };
    int p31 = 0, it = 0, pl = 0;
    for (int k = 0; k != 6; k++) { int v = m.iv[ord[k]]; it += v; p31 += v == 31; pl += snprintf(pay + pl, sizeof pay - (size_t)pl, "%d ", v); }
    pl += snprintf(pay + pl, sizeof pay - (size_t)pl, "|");
    for (int k = 0; k != 6; k++) pl += snprintf(pay + pl, sizeof pay - (size_t)pl, " %d", m.ev[ord[k]]);
    gMonName(&m, nm, sizeof nm);
    if (code < 0x100) snprintf(l, sizeof l, "P%d %s L%d (%d)", code, nm, m.level, it);
    else snprintf(l, sizeof l, "B%d.%d %s L%d (%d)", (code - 0x100) / 30 + 1, (code - 0x100) % 30 + 1, nm, m.level, it);
    gAdd(gIvCol(p31), 0, code, l, "%s", pay);
    gr[ngr - 1].kind = 1;
}
static void gBuildEvIv(void) {
    gAdd(cGold, 1, 0, "EV AND IV CHECKER", NULL);
    gAdd(cDim, 0, 0, "Name colour shows how many IVs are 31. A gold IV is 31, a cyan EV is 252.", NULL);
    gAdd(cDim, 0, 0, "MAX at the end of a row: 510 EVs, that Pokemon cannot earn any more.", NULL);
    gAdd(cDim, 0, 0, "", NULL); gr[ngr - 1].kind = 2;
    int n = svGen[svPartyOff - 4]; if (n > 6) n = 6;
    gAdd(cGold, 1, 0, "PARTY", NULL);
    for (int i = 0; i != n; i++) gEvIvRow(i + 1);
    if (svBoxOk) {
        gAdd(cGold, 1, 0, "PC BOXES", NULL);
        for (int b = 0; b != 18; b++) for (int sl = 0; sl != 30; sl++) gEvIvRow(0x100 + b * 30 + sl);
    }
    gAdd(cDim, 0, 0, "Name colours: 6 perfect IVs, 5, 4, 3, 2 (grey-blue); fewer is plain.", NULL);
    int tot = 0, perf = 0;
    for (int i = 0; i != ngr; i++) if (gr[i].kind == 1) { tot++; int c = 0; for (const char *q = gr[i].r; *q && *q != '|'; ) { int v = 0; while (*q == ' ') q++; while (*q >= '0' && *q <= '9') v = v * 10 + *q++ - '0'; c += v == 31; } perf += c >= 5; }
    gAdd(cGold, 1, 0, "", "%d Pokemon checked, %d with 5+ perfect IVs", tot, perf);
}
/* Game records shown in Game save info (named ones only), from the Platinum decomp: id, label. 0-70 are 32-bit counters, 71-147 are 16-bit. */
static const struct { unsigned char id; const char *name; } grecTab[] = {
    { 0, "Steps" },
    { 1, "Trainer score" },
    { 4, "Berries planted" },
    { 7, "Wild battles fought" },
    { 8, "Trainer battles fought" },
    { 9, "Caught Pokemon" },
    { 10, "Caught fish" },
    { 11, "Eggs hatched" },
    { 12, "Pokemon evolved" },
    { 15, "Battle tower challenges" },
    { 19, "Local link trades" },
    { 21, "Local link battle wins" },
    { 22, "Local link battle losses" },
    { 24, "Wi-Fi trades" },
    { 26, "Wi-Fi battle wins" },
    { 27, "Wi-Fi battle losses" },
    { 29, "Battle tower victories" },
    { 35, "Money spent" },
    { 40, "Deposited in daycare" },
    { 41, "Fainted in battle" },
    { 45, "Times mail written" },
    { 47, "Spheres buried" },
    { 48, "Watched TV" },
    { 49, "Pokemon nicknamed" },
    { 54, "Times dressed up Pokemon" },
    { 56, "Times stuck in deep mud" },
    { 57, "Times battled at battleground" },
    { 58, "Times started battle frontier challenge" },
    { 60, "Battle factory victories" },
    { 61, "Battle castle victories" },
    { 62, "Battle hall victories" },
    { 63, "Battle arcade victories" },
    { 64, "Battle factory trades" },
    { 65, "Castle points received" },
    { 68, "Battle points received" },
    { 69, "Battle points spent" },
    { 70, "Star pieces traded" },
    { 73, "Times entered hall of fame" },
    { 76, "Used splash" },
    { 78, "Used selfdestruct" },
    { 79, "Used explosion" },
    { 90, "Super contest participations" },
    { 91, "Link contest participations" },
    { 92, "Official contest wins" },
    { 93, "Link contest wins" },
    { 94, "Ribbons won" },
    { 95, "Used ineffective move" },
    { 96, "Fainted enemy mon" },
    { 97, "Attacked ally" },
    { 98, "Failed escape" },
    { 99, "Wild mon fled" },
    { 100, "Fish got away" },
    { 114, "Times signed trainer card" },
    { 115, "Pokemon received from fossil revival" },
    { 116, "Checked footprints" },
    { 117, "Honey tree pokemon encountered" },
};
#define NGREC ((int)(sizeof grecTab / sizeof grecTab[0]))
static int grecRead(unsigned char *b) {   /* Platinum game records at 0x61B0 (from the ROM save table): decode and check the stored byte sum */
    const int off = 0x61B0, sz = 0x1BC;
    if (!svGen || !svGame || off + sz > 0xCF2C) return 0;
    memcpy(b, svGen + off, (size_t)sz);
    unsigned long key = rd16(b + sz - 4) + ((unsigned long)rd16(b + sz - 2) << 16), sum = 0;
    for (int i = 4; i + 2 <= sz - 4; i += 2) {
        key = key * 1103515245UL + 24691UL; key &= 0xFFFFFFFFUL;
        unsigned x = (unsigned)((key >> 16) & 0xFFFF);
        b[i] ^= (unsigned char)x; b[i + 1] ^= (unsigned char)(x >> 8);
    }
    for (int i = 4; i != sz - 4; i++) sum += b[i];
    return (sum & 0xFFFF) == rd16(b + sz - 4);
}
static void gBuildRecords(void) {
    unsigned char b[0x1BC];
    if (!svGame) { gAdd(cDim, 0, 0, "Records are read from Platinum saves only.", NULL); return; }
    if (!grecRead(b)) { gAdd(cDim, 0, 0, "Records could not be read from this save.", NULL); return; }
    gAdd(cGold, 1, 0, "GAME RECORDS", NULL);
    for (int i = 0; i != NGREC; i++) {
        int id = grecTab[i].id;
        unsigned long v = id < 71 ? rd32(b + 4 * id) : rd16(b + 284 + 2 * (id - 71));
        char t[24]; gNum(t, sizeof t, v);
        gAdd(v ? cText : cDim, 0, 0, grecTab[i].name, "%s", t);
    }
}
static void gBuildMail(void) {
    const int off = 0x4E80;
    if (!svGame) { gAdd(cDim, 0, 0, "The mailbox is read from Platinum saves only.", NULL); return; }
    if (off + 20 * 56 > 0xCF2C) return;
    int n = 0;
    for (int i = 0; i != 20; i++) if (svGen[off + 56 * i + 7] < 12) n++;
    gAdd(cGold, 1, 0, "MAILBOX", "%d / 20 messages", n);
    for (int i = 0, k = 0; i != 20; i++) {
        const unsigned char *m = svGen + off + 56 * i;
        if (m[7] >= 12) continue;
        char nm[24], l[56];
        g4text(m + 8, 8, nm, sizeof nm);
        snprintf(l, sizeof l, "%d. %s", ++k, itemNames[137 + m[7]]);
        gAdd(cText, 0, 0, l, "from %s  (ID %05u)", nm, rd32(m) & 0xFFFF);
    }
    if (!n) gAdd(cDim, 0, 0, "No mail saved in the mailbox.", NULL);
}
/* Hall of Fame: extra save block, 30 entries x 6 Pokemon of 60 bytes, then next index and total count */
static const unsigned char *hofMon(int code) { return svHof + (code - 0x1000) / 6 * 364 + (code - 0x1000) % 6 * 60; }
static void gBuildHof(void) {
    if (!svHof) { gAdd(cDim, 0, 0, "No Hall of Fame data in this save.", NULL); gAdd(cDim, 0, 0, "Read the cartridge or a full 512 KB save again.", NULL); return; }
    unsigned nx = rd32(svHof + 10920), tot = rd32(svHof + 10924), n = tot > 30 ? 30 : tot;
    gAdd(cGold, 1, 0, "HALL OF FAME", "%u entries   (A: Pokemon details)", tot);
    if (!n) { gAdd(cDim, 0, 0, "You have not entered the Hall of Fame yet.", NULL); return; }
    for (unsigned i = 0; i != n; i++) {
        unsigned e = (nx + 30 - 1 - i) % 30;
        const unsigned char *en = svHof + e * 364;
        char l[56];
        snprintf(l, sizeof l, "Entry %u", tot - i);
        gAdd(cGold, 1, 0, l, "%04u-%02u-%02u", 2000 + rd16(en + 360), en[362], en[363]);
        for (int k = 0; k != 6; k++) {
            const unsigned char *m = en + k * 60;
            int sp = rd16(m);
            if (sp < 1 || sp > 493) break;
            char nm[24]; g4text(m + 12, 11, nm, sizeof nm);
            snprintf(l, sizeof l, "%s", nm[0] ? nm : speciesNames[sp - 1]);
            gAdd(cText, 0, 0x1000 + (int)e * 6 + k, l, "%s  Lv %d", speciesNames[sp - 1], m[2]);
        }
    }
}
static void gBuildHofDetail(void) {
    const unsigned char *m = hofMon(gDet);
    int sp = rd16(m);
    char nm[24], ot[24];
    if (sp < 1 || sp > 493) { gAdd(cDim, 0, 0, "(unreadable)", NULL); return; }
    g4text(m + 12, 11, nm, sizeof nm); g4text(m + 34, 8, ot, sizeof ot);
    gAdd(cGold, 1, 0, nm[0] ? nm : speciesNames[sp - 1], "%s", speciesNames[sp - 1]);
    gAdd(cText, 0, 0, "Level", "%d", m[2]);
    gAdd(cText, 0, 0, "Original trainer", "%s", ot);
    gAdd(cText, 0, 0, "ID / Secret ID", "%05u / %05u", (unsigned)(rd32(m + 8) & 0xFFFF), (unsigned)(rd32(m + 8) >> 16));
    unsigned long pid = rd32(m + 4);
    int shiny = ((rd32(m + 8) & 0xFFFF) ^ (rd32(m + 8) >> 16) ^ (pid >> 16) ^ (pid & 0xFFFF)) < 8;
    gAdd(cText, 0, 0, "Shiny", "%s", shiny ? "yes" : "no");
    gAdd(cGold, 1, 0, "MOVES", NULL);
    for (int i = 0; i != 4; i++) { int mv = rd16(m + 50 + 2 * i); if (mv > 0 && mv <= NMOVE) gAdd(cText, 0, 0, moveNames[mv], NULL); }
}
static void gBuild(void) {
    ngr = 0;
    if (!svGen) return;
    if (gDet >= 0x1000) gBuildHofDetail();
    else if (gDet) gBuildDetail();
    else switch (gSec) { case 0: gBuildTrainer(); break; case 1: gBuildParty(); break; case 2: gBuildBoxes(); break; case 4: gBuildEvIv(); break; case 5: gBuildRecords(); break; case 6: gBuildMail(); break; case 7: gBuildHof(); break; case 9: gBuildStory(); break; default: gBuildBag(); break; }
    if (gCur >= ngr) gCur = ngr - 1;
    if (gCur < 0) gCur = 0;
    if (gCur < gScr) gScr = gCur;
    int vis = (gSec == 4 && !gDet) ? 14 : 10;
    if (gCur >= gScr + vis) gScr = gCur - vis + 1;
    if (gScr < 0) gScr = 0;
}
static int gOpen = 0, gMenu = 1, gMenuRow = 0;
static void wtNextText(char *a, size_t na, char *b, size_t nb);
static const int gOrd[GSECS] = { 9, 0, 8, 1, 2, 3, 4, 7, 5, 6 };
static int gPos(int sec) { for (int i = 0; i != GSECS; i++) if (gOrd[i] == sec) return i; return 0; }
static void gOpenInfo(void) { gOpen = 1; gDet = 0; gMenu = 1; gMenuRow = gPos(gSec); gCur = gScr = 0; gBagOff = -1; gBuild(); }
static void drawGameTop(void) {
    C2D_TargetClear(topT, cBg);
    C2D_SceneBegin(topT); curScrW = 400;
    headerBar(25);
    if (gMenu && !gDet) {
        T(8, 1, 0.7f, cText, "GAME SAVE INFO");
        if (svGen) {
            char a[64], b[96];
            wtNextText(a, sizeof a, b, sizeof b);
            T(12, 40, 0.45f, cGold, "SUGGESTED NEXT STEP");
            TF(12, 64, 0.45f, 376, cText, "%s", a);
            TF(12, 84, 0.4f, 376, cDim, "%s", b);
            T(12, 130, 0.4f, cDim, "Pick a section on the lower screen.");
            T(12, 148, 0.4f, cDim, "Data is from the last cartridge sync.");
        } else {
            T(12, 50, 0.5f, cText, "No save data yet.");
            T(12, 72, 0.42f, cDim, "Put a cartridge in the slot, or use Settings and backup,");
            T(12, 86, 0.42f, cDim, "and turn on auto-import in Settings.");
        }
        return;
    }
    T(8, 1, 0.7f, cText, "%s", gDet ? "POKEMON" : gSecName[gSec]);
    if (!svGen) { TC(200, 100, 0.45f, cDim, "No save loaded. Use Settings and backup first."); return; }
    if (gSec == 4 && !gDet) {
        static const char *const sn[6] = { "HP", "Atk", "Def", "SpA", "SpD", "Spe" };
        for (int i = 0; i != 14 && gScr + i < ngr; i++) {
            const GRow *r = &gr[gScr + i];
            float y = 28.0f + (float)i * 15.0f;
            if (r->hdr) C2D_DrawRectSolid(0, y - 1, Z_ROW, 396, 14, cDark);
            else if (gScr + i == gCur && r->mon) C2D_DrawRectSolid(0, y - 1, Z_ROW, 396, 14, cSel);
            if (r->kind == 2) {
                TF(8, y, 0.32f, 160, cDim, "IV (31 is perfect)");
                TF(268, y, 0.3f, 100, cDim, "EV (252 per stat)");
                for (int k = 0; k != 6; k++) TR(172.0f + 15.0f * (float)(k + 1) - 2, y + 0.5f, 0.26f, cDim, "%s", sn[k]);
            } else if (r->kind == 1) {
                TF(8, y, 0.36f, 162, r->col, "%s", r->l);
                int iv[6] = { 0 }, ev[6] = { 0 };
                if (sscanf(r->r, "%d %d %d %d %d %d |%d %d %d %d %d %d", &iv[0], &iv[1], &iv[2], &iv[3], &iv[4], &iv[5], &ev[0], &ev[1], &ev[2], &ev[3], &ev[4], &ev[5]) == 12) {
                    int et = 0;
                    for (int k = 0; k != 6; k++) {
                        et += ev[k];
                        TR(172.0f + 15.0f * (float)(k + 1) - 2, y, 0.34f, iv[k] == 31 ? cGold : cDim, "%d", iv[k]);
                        TR(268.0f + 18.0f * (float)(k + 1) - 2, y, 0.34f, ev[k] >= 252 ? cCyan : (ev[k] ? cText : cDim), "%d", ev[k]);
                    }
                    if (et >= 510) TR(394, y + 1, 0.28f, cCyan, "MAX");
                }
            } else TF(8, y, 0.36f, 380, r->col, "%s", r->r[0] ? r->r : r->l);
        }
        if (ngr > 14) {
            float h = 210.0f * 14.0f / (float)ngr, y0 = 28.0f + 210.0f * (float)gScr / (float)ngr;
            C2D_DrawRectSolid(397, y0, Z_MARK, 3, h < 6 ? 6 : h, cDim);
        }
        return;
    }
    for (int i = 0; i != 10 && gScr + i < ngr; i++) {
        const GRow *r = &gr[gScr + i];
        float y = 30.0f + i * 20;
        if (gScr + i == gCur && (r->mon || r->kind == 3)) C2D_DrawRectSolid(0, y - 1, Z_ROW, 396, 20, cCursor);
        else C2D_DrawRectSolid(0, y - 1, Z_ROW, 396, 20, r->hdr ? cDark : (((gScr + i) & 1) ? cRow : cPanel));
        TF(10, y, 0.45f, 250, r->col, "%s", r->l);
        if (r->r[0]) TRF(392, y, 0.42f, 190, r->hdr ? cGold : cText, "%s", r->r);
    }
    if (ngr > 10) {
        float h = 200.0f * 10.0f / (float)ngr, y0 = 29.0f + 200.0f * (float)gScr / (float)ngr;
        C2D_DrawRectSolid(397, y0, Z_MARK, 3, h, cDim);
    }
}
static void drawGameBottom(void) {
    C2D_DrawRectSolid(0, 0, Z_PANEL, 320, 24, cRed);
    TC(160, 3, 0.5f, cText, "GAME SAVE INFO");
    if (gDet) {
        Mon m; int dsp = 0, dsh = 0;
        if (svGen && gDet >= 0x1000) { if (svHof) { dsp = rd16(hofMon(gDet)); dsh = 0; } }
        else if (svGen && gMon(gDet, &m) && !m.egg) { dsp = m.species; dsh = m.shiny; }
        if (dsp >= 1 && dsp <= 493 && dxBin && dxSlotN[dsp]) {
            dxBackView = 0; dxLoadSprite(dxSlotFirst[dsp]);
            if (dxTexOk) dxDrawSprite(dsh ? 1 : 0, 100, 60, 1.5f);
        }
        TC(160, 216, 0.34f, cDim, "B: back");
        return;
    }
    for (int r = 0; r != GSECS; r++) {
        float y = (float)(27 + r * 15);
        int on = gMenu ? r == gMenuRow : gOrd[r] == gSec;
        C2D_DrawRectSolid(2, y, Z_ROW, 316, 14, on ? (gMenu ? cCursor : cSel) : cPanel);
        TC(160, y, 0.4f, on ? cText : cDim, "%s", gSecName[gOrd[r]]);
    }
    static const char *const hint[GSECS] = { "up/down: scroll", "up/down: pick   A: details", "up/down: pick   A: details   left/right: page", "up/down: scroll   left/right: page", "up/down: scroll   left/right: page", "up/down: scroll   left/right: page", "up/down: scroll   left/right: page", "up/down: pick   A: details", "", "up/down: scroll   A: open   Y: hide finished" };
    TF(6, 184, 0.36f, 308, cText, "%s", gMenu ? "up/down: pick   A: open" : hint[gSec]);
    TF(6, 197, 0.36f, 308, cDim, gMenu ? "tap or A: open     B or START: back" : "B: back to the sections     START: home");
    TF(6, 210, 0.34f, 308, cDim, "Data is from the last cartridge sync.");
}
static void gOpenSec(int sec) {
    if (sec == 8) { gOpen = 0; dxOpen = 1; dxOpenSave(); return; }
    gSec = sec; gMenu = 0; gCur = gScr = 0; gBuild();
}
static void gameInput(u32 down, u32 rep) {
    if (gDet) { if (down & KEY_B) { gDet = 0; gBuild(); } return; }
    if (gMenu) {
        int go = 0;
        if (rep & KEY_DOWN) gMenuRow = (gMenuRow + 1) % GSECS;
        if (rep & KEY_UP) gMenuRow = (gMenuRow + GSECS - 1) % GSECS;
        if (down & KEY_A) go = 1;
        if (down & KEY_TOUCH) {
            touchPosition t; hidTouchRead(&t);
            if (t.py >= 27 && t.py < 27 + GSECS * 15) { gMenuRow = (t.py - 27) / 15; go = 1; }
        }
        if (go && (gOrd[gMenuRow] != 8 || svGen)) { gOpenSec(gOrd[gMenuRow]); return; }
        if (down & KEY_B) { gOpen = 0; homeOpen = 1; }
        return;
    }
    if (down & KEY_B) { gMenu = 1; gMenuRow = gPos(gSec); return; }
    if (rep & KEY_DOWN) { gCur = gCur + 1 < ngr ? gCur + 1 : gCur; gBuild(); }
    if (rep & KEY_UP) { gCur = gCur > 0 ? gCur - 1 : 0; gBuild(); }
    if (rep & KEY_RIGHT) { gCur = gCur + 10 < ngr ? gCur + 10 : ngr - 1; gBuild(); }
    if (rep & KEY_LEFT) { gCur = gCur >= 10 ? gCur - 10 : 0; gBuild(); }
    if ((down & KEY_A) && gCur < ngr && gr[gCur].mon) { gDet = gr[gCur].mon; gCur = gScr = 0; gBuild(); }
    if (gSec == 9) {
        if (down & KEY_Y) { gStoryHide = !gStoryHide; gCur = gScr = 0; gBuild(); }
        if ((down & KEY_A) && gCur < ngr && gr[gCur].kind == 3) { gStoryOpenGuide(); return; }
    }
}


/* ------------------------------------------------------------------ Map data (trainers, items, hidden items, doors) */
typedef struct { char l[56]; char r[40]; u32 col; short hdr, kind; int arg, x, z; } MRow;
#define MR_MAX 900
static MRow mr[MR_MAX];
static int mpPer = -1, nmr = 0, mpOpen = 0, mpMap = -1, mpCur = 0, mpScr = 0, mpTrN = 0, mpTrDet = -1, mpOutOnly = 0, mpNM = 0, mpNS = 0;
static unsigned char *mpBin = NULL;
#define MP_NSTR 6000
static const unsigned char *mpStr[MP_NSTR], *mpMapP[600], *mpTrP[500];
static int mpListN = 0, mpList[600], mpHist[8], mpHistN = 0;
static const char *mpS(int i, char *o, size_t n) { const unsigned char *p = mpStr[i]; size_t l = rd16(p) < n - 1 ? rd16(p) : n - 1; memcpy(o, p + 2, l); o[l] = 0; return o; }
static const unsigned char *mpShopP[40];
static int mpShopN = 0;
static int mpLoad(void) {
    if (mpBin) return 1;
    FILE *f = fopen("romfs:/mapdata.bin", "rb");
    if (!f) { snprintf(ioMsg, sizeof ioMsg, "mapdata.bin: cannot open, err %d", errno); return 0; }
    fseek(f, 0, SEEK_END); long n = ftell(f); fseek(f, 0, SEEK_SET);
    unsigned char *b = (unsigned char *)malloc((size_t)n);
    size_t got = b ? fread(b, 1, (size_t)n, f) : 0;
    if (!b || got != (size_t)n || memcmp(b, "MPD1", 4) != 0) { ioDiag("mapdata.bin", n, b, got); fclose(f); free(b); return 0; }
    fclose(f);
    int ns = rd16(b + 4), nm = rd16(b + 6), nt = rd16(b + 8), nsh = rd16(b + 10);
    unsigned long sb = rd32(b + 12), tb = rd32(b + 16), shb = rd32(b + 20);
    if (ns > MP_NSTR || nm > 600 || nt > 500 || nsh > 40) { free(b); return 0; }
    const unsigned char *p = b + 24;
    for (int i = 0; i != ns; i++) { mpStr[i] = p; p += 2 + rd16(p); }
    p = b + 24 + sb;
    for (int i = 0; i != nsh; i++) { mpShopP[i] = p; p += 3 + 3 * p[2]; }
    const unsigned char *to = b + 24 + sb + shb, *tbody = to + 4 * nt, *mo = tbody + tb, *mbody = mo + 4 * nm;
    for (int i = 0; i != nt; i++) mpTrP[i] = tbody + rd32(to + 4 * i);
    for (int i = 0; i != nm; i++) mpMapP[i] = mbody + rd32(mo + 4 * i);
    mpBin = b; mpNM = nm; mpNS = ns; mpTrN = nt; mpShopN = nsh;
    return 1;
}
static int mpFilt = 0;      /* in-game map: 0 all, 1 trainers, 2 items, 3 hidden items, 4 doors, 5 people */
static const char *const mpFiltName[6] = { "All", "Trainers", "Items", "Hidden items", "Doors", "People" };
static float plOx, plOy, plSc; static int plVx0, plVz0, plVw, plVh, plOk = 0;   /* last plot geometry, for touch */
static void mpMakeList(void) {
    mpListN = 0;
    for (int i = 0; i != mpNM; i++) if (!mpOutOnly || mpMapP[i][4]) mpList[mpListN++] = i;
}
static void mrAdd(u32 col, int hdr, int kind, int arg, int x, int z, const char *l, const char *fmt, ...) {
    if (nmr >= MR_MAX) return;
    MRow *r = &mr[nmr++];
    snprintf(r->l, sizeof r->l, "%s", l); r->r[0] = 0;
    if (fmt) { va_list ap; va_start(ap, fmt); vsnprintf(r->r, sizeof r->r, fmt, ap); va_end(ap); }
    r->col = col; r->hdr = (short)hdr; r->kind = (short)kind; r->arg = arg; r->x = x; r->z = z;
}
static void mpBuildMap(void) {
    nmr = 0; mpPer = -1;
    const unsigned char *m = mpMapP[mpMap];
    int nt = m[5], ni = m[6], nh = m[7], nw = m[8], np = rd16(m + 9);
    const unsigned char *p = m + 11;
    char a[56], b[56];
    if (nt && (!mpFilt || mpFilt == 1)) mrAdd(cGold, 1, 0, 0, 0, 0, "TRAINERS", "%d  (A: team)", nt);
    for (int i = 0; i != nt; i++, p += 8) {
        if (mpFilt && mpFilt != 1) continue;
        const unsigned char *t = mpTrP[rd16(p + 4)];
        mpS(rd16(t), a, sizeof a); mpS(rd16(t + 2), b, sizeof b);
        char l[120]; snprintf(l, sizeof l, "%s %s", b, a);
        mrAdd(cText, 0, 1, rd16(p + 4), rd16(p), rd16(p + 2), l, "%d Pokemon%s", t[5], t[4] ? " (double)" : "");
    }
    if (ni && (!mpFilt || mpFilt == 2)) mrAdd(cGold, 1, 0, 0, 0, 0, "ITEMS AND BERRY TREES", "%d", ni);
    for (int i = 0; i != ni; i++, p += 8) {
        if (mpFilt && mpFilt != 2) continue;
        unsigned id = rd16(p + 4);
        if (p[7] == 1) mrAdd(cGC, 0, 2, 0, rd16(p), rd16(p + 2), id <= 536 ? itemNames[id] : "?", "berry tree x%d", p[6]);
        else mrAdd(cText, 0, 2, 0, rd16(p), rd16(p + 2), id <= 536 ? itemNames[id] : "?", p[6] > 1 ? "x%d" : NULL, p[6]);
    }
    if (nh && (!mpFilt || mpFilt == 3)) mrAdd(cGold, 1, 0, 0, 0, 0, "HIDDEN ITEMS", "%d", nh);
    for (int i = 0; i != nh; i++, p += 8) {
        if (mpFilt && mpFilt != 3) continue;
        unsigned id = rd16(p + 4);
        mrAdd(cCyan, 0, 3, 0, rd16(p), rd16(p + 2), id <= 536 ? itemNames[id] : "?", p[6] > 1 ? "x%d" : NULL, p[6]);
    }
    if (nw && (!mpFilt || mpFilt == 4)) mrAdd(cGold, 1, 0, 0, 0, 0, "DOORS AND EXITS", "%d  (A: go there)", nw);
    for (int i = 0; i != nw; i++, p += 8) {
        if (mpFilt && mpFilt != 4) continue;
        int d = rd16(p + 4);
        mpS(rd16(mpMapP[d]), a, sizeof a);
        mrAdd(cText, 0, 4, d, rd16(p), rd16(p + 2), a, NULL);
    }
    if (np && (!mpFilt || mpFilt == 5)) mrAdd(cGold, 1, 0, 0, 0, 0, "PEOPLE, SIGNS AND EVENTS", "%d  (A: read)", np);
    for (int i = 0; i != np; i++, p += 24) {
        if (mpFilt && mpFilt != 5) continue;
        char sm[40] = "";
        int fl = p[6];
        if (fl & 1) snprintf(sm, sizeof sm, "gives %s", rd16(p + 14) <= 536 ? itemNames[rd16(p + 14)] : "?");
        else if (fl & 2) snprintf(sm, sizeof sm, "gives a Pokemon");
        else if (fl & 4) snprintf(sm, sizeof sm, "wild battle");
        else if (fl & 8) snprintf(sm, sizeof sm, "shop");
        else if (fl & 16) snprintf(sm, sizeof sm, "battle");
        mrAdd(cText, 0, 5, i, rd16(p), rd16(p + 2), mpS(rd16(p + 4), a, sizeof a), sm[0] ? "%s" : NULL, sm);
    }
    if (!nmr) mrAdd(cDim, 0, 0, 0, 0, 0, mpFilt ? "Nothing of this kind recorded here." : "Nothing recorded here.", NULL);
}
static void mrWrap(u32 col, const char *t) {
    size_t n = strlen(t);
    while (n && nmr < MR_MAX) {
        size_t k = n > 62 ? 62 : n;
        if (k < n) { size_t j = k; while (j > 30 && t[j] != ' ') j--; if (j > 30) k = j; }
        char l[72]; memcpy(l, t, k); l[k] = 0;
        mrAdd(col, 0, 0, 0, 0, 0, l, NULL);
        t += k; n -= k; while (n && *t == ' ') { t++; n--; }
    }
}
static void mpBuildPerson(int idx) {
    nmr = 0;
    const unsigned char *m = mpMapP[mpMap];
    int base = 11 + 8 * (m[5] + m[6] + m[7] + m[8]);
    const unsigned char *p = m + base + 24 * idx;
    char a[56], big[400];
    int fl = p[6];
    mrAdd(cGold, 1, 0, 0, rd16(p), rd16(p + 2), mpS(rd16(p + 4), a, sizeof a), NULL);
    if (fl & 1) mrAdd(cCyan, 0, 0, 0, 0, 0, "Gives", "%s%s", rd16(p + 14) <= 536 ? itemNames[rd16(p + 14)] : "?", p[16] > 1 ? " x" : "");
    if (fl & 2) { int sp = rd16(p + 18); mrAdd(cCyan, 0, 0, 0, 0, 0, "Gives a Pokemon", "%s Lv %d", sp >= 1 && sp <= NSPEC ? speciesNames[sp - 1] : "?", p[20]); }
    if (fl & 4) { int sp = rd16(p + 18); mrAdd(cRed, 0, 0, 0, 0, 0, "Wild Pokemon battle", "%s Lv %d", sp >= 1 && sp <= NSPEC ? speciesNames[sp - 1] : "?", p[20]); }
    if (fl & 16) {
        int tid = rd16(p + 22);
        if (tid < mpTrN) { const unsigned char *t = mpTrP[tid]; char b2[56]; mpS(rd16(t), a, sizeof a); mpS(rd16(t + 2), b2, sizeof b2); char l[120]; snprintf(l, sizeof l, "%s %s", b2, a); mrAdd(cRed, 0, 1, tid, 0, 0, l, "%d Pokemon", t[5]); }
    }
    if (fl & 8) {
        int sh = p[17] - 1;
        if (sh >= 0 && sh < mpShopN) {
            const unsigned char *q = mpShopP[sh];
            mrAdd(cGold, 1, 0, 0, 0, 0, "SHOP", "%s", mpS(rd16(q), a, sizeof a));
            for (int i = 0; i != q[2]; i++) { unsigned id = rd16(q + 3 + 3 * i); mrAdd(cText, 0, 0, 0, 0, 0, id <= 536 ? itemNames[id] : "?", q[5 + 3 * i] ? "after %d badges" : NULL, q[5 + 3 * i]); }
        }
    }
    for (int i = 0; i != p[7]; i++) {
        mrAdd(cGold, 1, 0, 0, 0, 0, i ? "..." : "SAYS", NULL);
        mpS(rd16(p + 8 + 2 * i), big, sizeof big);
        mrWrap(cText, big);
    }
}
static void mpBuildTrainer(void) {
    nmr = 0; mpPer = -1;
    const unsigned char *t = mpTrP[mpTrDet];
    char a[56], b[56], l[120];
    mpS(rd16(t), a, sizeof a); mpS(rd16(t + 2), b, sizeof b);
    snprintf(l, sizeof l, "%s %s", b, a);
    const unsigned char *dpp = t + 6 + 14 * t[5];
    int useDp = !sprPt && dpp[0];
    mrAdd(cGold, 1, 0, 0, 0, 0, l, "%s", useDp ? (t[4] ? "Double - Diamond/Pearl" : "Single - Diamond/Pearl") : t[4] ? "Double battle" : "Single battle");
    int cntM = useDp ? dpp[0] : t[5];
    for (int i = 0; i != cntM; i++) {
        const unsigned char *q = (useDp ? dpp + 1 : t + 6) + 14 * i;
        int sp = rd16(q);
        snprintf(l, sizeof l, "%s", sp >= 1 && sp <= NSPEC ? speciesNames[sp - 1] : "?");
        mrAdd(cText, 0, 0, 0, 0, 0, l, "Lv %d%s%s", q[2], rd16(q + 4) && rd16(q + 4) <= 536 ? "  " : "", rd16(q + 4) && rd16(q + 4) <= 536 ? itemNames[rd16(q + 4)] : "");
        char mv[56] = ""; int any = 0;
        for (int k = 0; k != 4; k++) { int id = rd16(q + 6 + 2 * k); if (id > 0 && id <= NMOVE) { size_t n = strlen(mv); snprintf(mv + n, sizeof mv - n, "%s%s", any ? ", " : "", moveNames[id]); any = 1; } }
        mrAdd(cDim, 0, 0, 0, 0, 0, any ? mv : "(moves by level)", NULL);
    }
}
static int mpFind;
static void mpFix(void) {
    if (mpFind) { if (mpCur >= nmr) mpCur = nmr - 1; } else if (mpMap < 0) { if (mpCur >= mpListN) mpCur = mpListN - 1; } else if (mpCur >= nmr) mpCur = nmr - 1;
    if (mpCur < 0) mpCur = 0;
    if (mpCur < mpScr) mpScr = mpCur;
    if (mpCur >= mpScr + 10) mpScr = mpCur - 9;
    if (mpScr < 0) mpScr = 0;
}
static int mpZoom = 1;
static float mpPanX = 0, mpPanZ = 0;     /* circle pad pan of the in-game map, in tiles from the selected point */
static void mpEnter(int map) { mpFilt = 0; mpZoom = 1; mpMap = map; mpTrDet = -1; mpCur = 0; mpScr = 0; mpBuildMap(); mpFix(); }
static int wrLoad(void);
static int mpWorld = 0, mpWorldBack = 0, mpWildOn = 0;
static void mpOpenIt(void) {
    if (!mpLoad()) { statusMsg = ioMsg; return; }
    mpOpen = 1; mpMap = -1; mpHistN = 0; mpMakeList(); mpCur = mpScr = 0;
    mpWorldBack = 0; mpWildOn = 0;
    mpWorld = wrLoad();
}

static int fnId[540]; static int mpFind = 0;
static void fnOcc(int map, int want, int *cnt, int build) {
    const unsigned char *m = mpMapP[map];
    int nt = m[5], ni = m[6], nh = m[7], nw = m[8], np = rd16(m + 9);
    const unsigned char *q = m + 11 + 8 * nt, *pp = m + 11 + 8 * (nt + ni + nh + nw);
    char a[56];
    for (int i = 0; i != ni + nh; i++, q += 8) {
        int it = rd16(q + 4);
        if (want ? it != want : 0) continue;
        if (!build && !want) { fnId[it] = 1; continue; }
        if (build) { mrAdd(i < ni ? cGold : cCyan, 0, 6, map, rd16(q), rd16(q + 2), mpS(rd16(m), a, sizeof a), "%s", i >= ni ? "hidden" : q[7] == 1 ? "berry tree" : "on the ground"); (*cnt)++; }
    }
    for (int i = 0; i != np; i++, pp += 24) {
        if (pp[6] & 1) { int it = rd16(pp + 14); if (!want) fnId[it] = 1; else if (it == want) { mrAdd(cText, 0, 6, map, rd16(pp), rd16(pp + 2), mpS(rd16(m), a, sizeof a), "gift"); (*cnt)++; } }
        if (pp[6] & 8) {
            int sh = pp[17] - 1;
            if (sh > 0 && sh < mpShopN) for (int k = 0; k != mpShopP[sh][2]; k++) { int it = rd16(mpShopP[sh] + 3 + 3 * k); if (!want) fnId[it] = 1; else if (it == want) { mrAdd(cText, 0, 6, map, rd16(pp), rd16(pp + 2), mpS(rd16(m), a, sizeof a), "sold here"); (*cnt)++; } }
        }
    }
}
static const char fnPocket[538] = "3000000000000000066666666666666666666666666666666666666111111111111133333333333333333333333333333333333333333333399999999999999999999993355555555555522222222222222222222222222222222222222222222222222222222222222223333333333333333333333333333333333333333333333333333333333333333333333333333333333333333333333333333333333333333333777777777777777777777777777777777777777777777777777777777777777777777777777777777777777777777777777744444444444444444444444444444444444444449999999999999999999999999999999999999999999999999999999999999999999999";
static void fnBuildList(void) {
    static const char *const catName[9] = { "BALLS", "BATTLE ITEMS", "BERRIES", "ITEMS", "KEY ITEMS", "MAIL", "MEDICINE", "TMs AND HMs", "OTHER" };
    memset(fnId, 0, sizeof fnId); int c = 0;
    for (int i = 0; i != mpNM; i++) fnOcc(i, 0, &c, 0);
    nmr = 0;
    for (int cat = 0; cat != 9; cat++) {
        int ids[540], n = 0;
        for (int it = 1; it <= 536; it++) if (fnId[it] && (fnPocket[it] == '9' ? 8 : fnPocket[it] - '0') == cat) {
            int k = n++;
            while (k > 0 && strcmp(itemNames[ids[k - 1]], itemNames[it]) > 0) { ids[k] = ids[k - 1]; k--; }
            ids[k] = it;
        }
        if (!n) continue;
        mrAdd(cGold, 1, 0, 0, 0, 0, catName[cat], "%d", n);
        for (int k = 0; k != n; k++) mrAdd(cText, 0, 7, ids[k], 0, 0, itemNames[ids[k]], NULL);
    }
    mpMap = -1; mpFind = 1; mpCur = mpScr = 0;
    while (mpCur < nmr - 1 && mr[mpCur].hdr) mpCur++;
    mpFix();
}
static void fnBuildPlaces(int it) {
    nmr = 0; int c = 0;
    for (int i = 0; i != mpNM; i++) fnOcc(i, it, &c, 1);
    mpFind = 2; mpCur = mpScr = 0; mpFix();
}

/* ----- map pictures (romfs:/mapimg.bin "MPI1": rendered from the game's map models) ----- */
static int mpImgS = 4, mpImgTod = -1, mpBig = 0;
static int tlOpen, tlSub, mpRetTools;
static void mpPlot(float cx, float cy, float mw, float mh, float ly);
static const char *todName(void) { static const char *const n[5] = { "auto", "morning", "day", "evening", "night" }; todLoad(); return n[todSet]; }
static void todCycle(void) {
    todLoad(); todSet = (todSet + 1) % 5;
    mkdir(SAVE_ROOT "/3ds", 0777); mkdir(SAVE_DIR, 0777);
    FILE *f = fopen(TOD_FILE, "wb"); if (f) { fputc(todSet, f); fclose(f); }
}
static C3D_Tex mpImgTex; static int mpImgOk = 0, mpImgFor = -2, mpImgW = 0, mpImgH = 0, mpImgX0 = 0, mpImgY0 = 0, mpImgTW = 0, mpImgTH = 0;
static void mpImgFree(void) { if (mpImgOk) C3D_TexDelete(&mpImgTex); mpImgOk = 0; mpImgFor = -2; }
/* time-of-day look: multipliers (per 256) for red, green, blue */
static void mpTint(int tod, int *r, int *g, int *b) {
    static const int T[5][3] = { {256,256,256}, {256,240,214}, {256,256,256}, {256,196,138}, {104,126,196} };
    *r = T[tod][0]; *g = T[tod][1]; *b = T[tod][2];
}
static int mpImgLoad(int map) {
    int tod = todNow();
    if (map == mpImgFor && tod == mpImgTod) return mpImgOk;
    mpImgFree(); mpImgFor = map; mpImgTod = tod;
    FILE *f = fopen("romfs:/mapimg.bin", "rb");
    if (!f) return 0;
    u8 hd[8]; u8 pal[768]; u8 e[16];
    int ok = fread(hd, 1, 8, f) == 8 && !memcmp(hd, "MPI1", 4) && fread(pal, 1, 768, f) == 768;
    int n = rd16(hd + 4); mpImgS = rd16(hd + 6); if (mpImgS < 1 || mpImgS > 16) mpImgS = 4;
    if (!ok || map < 0 || map >= n) { fclose(f); return 0; }
    fseek(f, 8 + 768 + 16 * map, SEEK_SET);
    if (fread(e, 1, 16, f) != 16) { fclose(f); return 0; }
    u32 off = rd32(e), sz = rd32(e + 4); int w = rd16(e + 8), h = rd16(e + 10), eS = (rd16(e + 14) & 0x8000) ? 4 : mpImgS;
    if (!sz || w < 8 || h < 8 || w > 1024 || h > 1024) { fclose(f); return 0; }
    u8 *z = (u8 *)malloc(sz);
    if (!z) { fclose(f); return 0; }
    fseek(f, (long)(8 + 768 + 16 * n + off), SEEK_SET);
    ok = fread(z, 1, sz, f) == sz; fclose(f);
    int tw = 8, th = 8; while (tw < w) tw <<= 1; while (th < h) th <<= 1;
    if (!ok || !C3D_TexInit(&mpImgTex, tw, th, GPU_RGBA5551)) { free(z); return 0; }
    u16 p5[256];
    int tr, tg, tb; mpTint(tod, &tr, &tg, &tb);
    for (int i = 0; i != 256; i++) {
        int R = pal[3 * i] * tr >> 8, G = pal[3 * i + 1] * tg >> 8, B = pal[3 * i + 2] * tb >> 8;
        p5[i] = i ? (u16)(((R >> 3) << 11) | ((G >> 3) << 6) | ((B >> 3) << 1) | 1) : 0;
    }
    u16 *dst = (u16 *)mpImgTex.data;
    memset(dst, 0, (size_t)tw * th * 2);
    int pos = 0; u32 i = 0;
    while (i < sz && pos < w * h) {
        int c = z[i++], cnt, v = -1;
        if (c < 128) cnt = c + 1; else { cnt = c - 128 + 3; if (i >= sz) break; v = z[i++]; }
        for (int k = 0; k != cnt && pos < w * h; k++, pos++) {
            int idx = v >= 0 ? v : (i < sz ? z[i++] : 0);
            if (!idx) continue;
            int x = pos % w, y = pos / w;
            int m = (x & 1) | ((y & 1) << 1) | ((x & 2) << 1) | ((y & 2) << 2) | ((x & 4) << 2) | ((y & 4) << 3);
            dst[((y >> 3) * (tw >> 3) + (x >> 3)) * 64 + m] = p5[idx];
        }
    }
    free(z);
    GSPGPU_FlushDataCache(dst, (size_t)tw * th * 2);
    C3D_TexSetFilter(&mpImgTex, GPU_LINEAR, GPU_NEAREST);
    C3D_TexSetWrap(&mpImgTex, GPU_CLAMP_TO_EDGE, GPU_CLAMP_TO_EDGE);
    mpImgS = eS; mpImgW = w; mpImgH = h; mpImgX0 = rd16(e + 12); mpImgY0 = rd16(e + 14) & 0x7FFF; mpImgTW = tw; mpImgTH = th; mpImgOk = 1;
    return 1;
}
static void mpImgDraw(float ox, float oy, float sc, int tx, int tz, int tw, int th) {
    if (!mpImgOk) return;
    Tex3DS_SubTexture sub;
    int px = tx * mpImgS, pz = tz * mpImgS, pw = tw * mpImgS, ph = th * mpImgS;
    if (px < 0) { px = 0; }
    if (pz < 0) { pz = 0; }
    if (px + pw > mpImgW) { pw = mpImgW - px; }
    if (pz + ph > mpImgH) { ph = mpImgH - pz; }
    if (pw < 1 || ph < 1) return;
    sub.width = (u16)pw; sub.height = (u16)ph;
    sub.left = (float)px / mpImgTW; sub.right = (float)(px + pw) / mpImgTW; sub.top = 1.0f - (float)pz / mpImgTH; sub.bottom = 1.0f - (float)(pz + ph) / mpImgTH;
    C2D_Image img = { &mpImgTex, &sub };
    C2D_DrawImageAt(img, ox, oy, Z_ROW + 0.05f, NULL, sc / (float)mpImgS, sc / (float)mpImgS);
}
/* ---- Town Map view: the game's simplified Sinnoh map; pick a place, A opens its in-game map ---- */
static C3D_Tex wrTex; static int wrOk = 0, wrTried = 0, wrW = 0, wrH = 0, wrGW = 0, wrGH = 0, wrOX = 0, wrOY = 0;
static unsigned char *wrBuf = NULL;
static const unsigned char *wrStr[400];
static int wrNStr = 0;
static unsigned short *wrSecG = NULL, *wrNameG = NULL, *wrDescG = NULL;
static int wrSel = -1, wrN = 0;
#define WR_MAXS 220
static unsigned short wrSecMap[WR_MAXS]; static int wrSecX[WR_MAXS], wrSecY[WR_MAXS];
static int wrLoad(void) {
    if (wrOk) return 1;
    if (wrTried) return 0;
    wrTried = 1;
    FILE *f = fopen("romfs:/tmap.bin", "rb");
    if (!f) return 0;
    fseek(f, 0, SEEK_END); long n = ftell(f); fseek(f, 0, SEEK_SET);
    if (n < 100) { fclose(f); return 0; }
    wrBuf = (unsigned char *)malloc((size_t)n);
    if (!wrBuf || fread(wrBuf, 1, (size_t)n, f) != (size_t)n || memcmp(wrBuf, "TMP1", 4)) { fclose(f); free(wrBuf); wrBuf = NULL; return 0; }
    fclose(f);
    const unsigned char *h = wrBuf + 4;
    wrW = rd16(h); wrH = rd16(h + 2); wrGW = rd16(h + 4); wrGH = rd16(h + 6); wrOX = rd16(h + 12); wrOY = rd16(h + 14);
    if (wrW < 32 || wrW > 512 || wrH < 32 || wrH > 512 || wrGW < 1 || wrGH < 1 || wrGW * wrGH > 2000) { free(wrBuf); wrBuf = NULL; return 0; }
    wrNStr = rd16(wrBuf + 20);
    const unsigned char *p = wrBuf + 22;
    for (int i = 0; i != wrNStr && i != 400; i++) { wrStr[i] = p; p += 2 + rd16(p); }
    int cells = wrGW * wrGH;
    wrSecG = (unsigned short *)malloc((size_t)cells * 6); wrNameG = wrSecG + cells; wrDescG = wrNameG + cells;
    if (!wrSecG || (size_t)(p - wrBuf) + (size_t)cells * 6 + (size_t)wrW * wrH * 2 > (size_t)n) { free(wrBuf); free(wrSecG); wrBuf = NULL; wrSecG = NULL; return 0; }
    for (int i = 0; i != cells * 3; i++) wrSecG[i] = (unsigned short)rd16(p + 2 * i);
    p += cells * 6;
    if (!C3D_TexInit(&wrTex, 512, 512, GPU_RGB565)) { free(wrBuf); free(wrSecG); wrBuf = NULL; wrSecG = NULL; return 0; }
    u16 *dst = (u16 *)wrTex.data;
    memset(dst, 0, 512u * 512u * 2u);
    for (int y = 0; y != wrH; y++) for (int x = 0; x != wrW; x++) {
        int m = (x & 1) | ((y & 1) << 1) | ((x & 2) << 1) | ((y & 2) << 2) | ((x & 4) << 2) | ((y & 4) << 3);
        const unsigned char *q = p + 2 * (y * wrW + x);
        dst[((y >> 3) * 64 + (x >> 3)) * 64 + m] = (u16)(q[0] | (q[1] << 8));
    }
    GSPGPU_FlushDataCache(dst, 512u * 512u * 2u);
    C3D_TexSetFilter(&wrTex, GPU_LINEAR, GPU_LINEAR);
    C3D_TexSetWrap(&wrTex, GPU_CLAMP_TO_EDGE, GPU_CLAMP_TO_EDGE);
    int cnt[WR_MAXS]; wrN = 0;
    for (int i = 0; i != cells; i++) {
        int m = wrSecG[i]; if (m == 0xFFFF) continue;
        int k = 0; while (k != wrN && wrSecMap[k] != m) k++;
        if (k == wrN) { if (wrN == WR_MAXS) continue; wrSecMap[k] = (unsigned short)m; wrSecX[k] = wrSecY[k] = cnt[k] = 0; wrN++; }
        wrSecX[k] += (i % wrGW) * 16 + 8; wrSecY[k] += (i / wrGW) * 16 + 8; cnt[k]++;
    }
    for (int k = 0; k != wrN; k++) { wrSecX[k] /= cnt[k]; wrSecY[k] /= cnt[k]; }
    if (wrN) { int best = 0, bd = 1 << 30; for (int k = 0; k != wrN; k++) { int dx = wrSecX[k] - wrGW * 8, dy = wrSecY[k] - wrGH * 8, d = dx * dx + dy * dy; if (d < bd) { bd = d; best = k; } } if (wrSel < 0) wrSel = wrSecMap[best]; }
    wrOk = 1;
    return 1;
}
static int wrSecOf(int sec) { for (int k = 0; k != wrN; k++) if (wrSecMap[k] == sec) return k; return 0; }
static int wrCellOf(int sec) { for (int i = 0; i != wrGW * wrGH; i++) if (wrSecG[i] == sec) return i; return -1; }
static void wrMove(int dx, int dy) {
    int c = wrSecOf(wrSel), best = -1, bs = 1 << 30;
    for (int k = 0; k != wrN; k++) {
        if (k == c) continue;
        int ax = wrSecX[k] - wrSecX[c], ay = wrSecY[k] - wrSecY[c];
        int along = dx ? ax * dx : ay * dy, perp = dx ? (ay < 0 ? -ay : ay) : (ax < 0 ? -ax : ax);
        if (along <= 0) continue;
        int sc = along + 2 * perp;
        if (sc < bs) { bs = sc; best = k; }
    }
    if (best >= 0) wrSel = wrSecMap[best];
}
static void wrStep(int dir) {
    int c = wrSecOf(wrSel), best = c, bk = 1 << 30;
    int ck = wrSecY[c] * 4096 + wrSecX[c];
    for (int k = 0; k != wrN; k++) {
        int kk = wrSecY[k] * 4096 + wrSecX[k];
        if (dir > 0 && kk > ck && kk - ck < bk) { bk = kk - ck; best = k; }
        if (dir < 0 && kk < ck && ck - kk < bk) { bk = ck - kk; best = k; }
    }
    if (best == c) { int e = 0; for (int k = 0; k != wrN; k++) { int kk = wrSecY[k] * 4096 + wrSecX[k], ek = wrSecY[e] * 4096 + wrSecX[e]; if (dir > 0 ? kk < ek : kk > ek) e = k; } best = e; }
    wrSel = wrSecMap[best];
}
static void wrText(float x, float y, float w, float sz, u32 col, const char *t, int maxLines) {
    char line[80]; int n = 0, ln = 0; const char *p = t;
    while (*p && ln < maxLines) {
        int len = 0, last = -1;
        while (p[len] && len < 56) { if (p[len] == ' ') last = len; len++; }
        if (p[len] && last > 0) len = last;
        n = len < 79 ? len : 79; memcpy(line, p, (size_t)n); line[n] = 0;
        TF(x, y + ln * (sz * 40.0f), sz, w, col, "%s", line);
        p += len; while (*p == ' ') p++;
        ln++;
    }
}
static void wrWild(const char *place, char *o, size_t n) {
    o[0] = 0;
    char key[56]; int kn = 0;
    for (const char *q = place; *q && kn < 55; q++) { char c = *q; if (c >= 'A' && c <= 'Z') c = (char)(c + 32); if ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9')) key[kn++] = c; }
    key[kn] = 0;
    if (!kn) return;
    for (int li = 0; li != NUM_MAPLOC; li++) {
        char k2[56]; int k2n = 0;
        for (const char *q = mapLoc[li].name; *q && k2n < 55; q++) { char c = *q; if (c >= 'A' && c <= 'Z') c = (char)(c + 32); if ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9')) k2[k2n++] = c; }
        k2[k2n] = 0;
        if (strcmp(k2, key) != 0 && !(k2n > 5 && strstr(key, k2)) && !(kn > 5 && strstr(k2, key))) continue;
        static unsigned char seen[NSPEC + 2];
        memset(seen, 0, sizeof seen);
        int cnt = 0, shown = 0; size_t len = 0;
        for (int i = mapLoc[li].first; i < (int)mapLoc[li].first + mapLoc[li].n && i < NUM_MAPENC; i++) {
            int sp = mapEnc[i].sp, v = mapEnc[i].vt & VALL;
            if (sp < 1 || sp > NSPEC || seen[sp]) continue;
            if (dxMyVer && v && !(v & (1 << (dxMyVer - 1)))) continue;
            seen[sp] = 1; cnt++;
            if (shown < 8) { len += (size_t)snprintf(o + len, n - len, "%s%s", shown ? ", " : "", speciesNames[sp - 1]); shown++; }
        }
        if (cnt > shown && len < n - 14) snprintf(o + len, n - len, " and %d more", cnt - shown);
        return;
    }
}
static int wrLocOf(const char *place) {
    char key[56]; int kn = 0;
    for (const char *q = place; *q && kn < 55; q++) { char c = *q; if (c >= 'A' && c <= 'Z') c = (char)(c + 32); if ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9')) key[kn++] = c; }
    key[kn] = 0;
    if (!kn) return -1;
    for (int li = 0; li != NUM_MAPLOC; li++) {
        char k2[56]; int k2n = 0;
        for (const char *q = mapLoc[li].name; *q && k2n < 55; q++) { char c = *q; if (c >= 'A' && c <= 'Z') c = (char)(c + 32); if ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9')) k2[k2n++] = c; }
        k2[k2n] = 0;
        if (!strcmp(k2, key) || (k2n > 5 && strstr(key, k2)) || (kn > 5 && strstr(k2, key))) return li;
    }
    return -1;
}
static int wlCur = 0, wlScr = 0;
static void wrBuildWild(int li) {
    nmr = 0; wlCur = wlScr = 0;
    if (li < 0) { mrAdd(cDim, 0, 0, 0, 0, 0, "No wild Pokemon recorded here.", NULL); return; }
    for (int m = 0; m != 17; m++) {
        int hdr = 0;
        for (int i = mapLoc[li].first; i < (int)mapLoc[li].first + mapLoc[li].n && i < NUM_MAPENC; i++) {
            const MapEnc *e = &mapEnc[i];
            if (e->method != m || e->sp < 1 || e->sp > NSPEC) continue;
            int v = e->vt & VALL;
            if (dxMyVer && v && !(v & (1 << (dxMyVer - 1)))) continue;
            if (!hdr) { mrAdd(cGold, 1, 0, 0, 0, 0, mapMethodName[m], NULL); hdr = 1; }
            int tm = e->vt >> VBITS;
            char l[100], x[48] = "";
            if (tm != 7 && tm) snprintf(x, sizeof x, "%s%s%s", (tm & 1) ? "Morn " : "", (tm & 2) ? "Day " : "", (tm & 4) ? "Night " : "");
            if (e->cond) { size_t n = strlen(x); snprintf(x + n, sizeof x - n, "%s", mapCondName[e->cond]); }
            snprintf(l, sizeof l, "%s%s%s%s%s%s", e->area ? mapAreaName[e->area] : "", e->area ? ": " : "", speciesNames[e->sp - 1], x[0] ? "  (" : "", x, x[0] ? ")" : "");
            if (e->method >= 10) mrAdd(cText, 0, 0, 0, 0, 0, l, e->lo == e->hi ? "Lv %d" : "Lv %d-%d", e->lo, e->hi);
            else mrAdd(cText, 0, 0, 0, 0, 0, l, e->lo == e->hi ? "Lv %d  %d%%" : "Lv %d-%d  %d%%", e->lo, e->hi, e->rate);
        }
    }
    if (!nmr) mrAdd(cDim, 0, 0, 0, 0, 0, "No wild Pokemon recorded here.", NULL);
}
static void drawWildTop(const char *place) {
    T(8, 1, 0.6f, cText, "WILD POKEMON");
    TR(392, 6, 0.4f, cDim, "%s", place);
    if (wlCur >= nmr) wlCur = nmr - 1;
    if (wlCur < 0) wlCur = 0;
    if (wlCur < wlScr) wlScr = wlCur;
    if (wlCur >= wlScr + 10) wlScr = wlCur - 9;
    for (int i = 0; i != 10 && wlScr + i < nmr; i++) {
        const MRow *r = &mr[wlScr + i]; float y = 30.0f + i * 20;
        if (wlScr + i == wlCur && !r->hdr) C2D_DrawRectSolid(2, y - 1, Z_ROW, 396, 20, cCursor);
        else if (r->hdr) C2D_DrawRectSolid(2, y - 1, Z_ROW, 396, 20, cPanel);
        TF(10, y, 0.45f, 290, r->col, "%s", r->l);
        if (r->r[0]) TRF(392, y, 0.4f, 120, r->hdr ? cGold : cText, "%s", r->r);
    }
}
static void drawWorldTop(void) {
    if (mpWildOn) { int c0 = wrSel >= 0 ? wrCellOf(wrSel) : -1; char pn[56] = ""; if (c0 >= 0 && wrNameG[c0] < wrNStr) { size_t nl = rd16(wrStr[wrNameG[c0]]); if (nl > 55) nl = 55; memcpy(pn, (const char *)wrStr[wrNameG[c0]] + 2, nl); pn[nl] = 0; } drawWildTop(pn); return; }
    T(8, 1, 0.7f, cText, "MAP DATA");
    TR(392, 6, 0.4f, cDim, "TOWN MAP");
    int c = wrSel >= 0 ? wrCellOf(wrSel) : -1;
    if (c < 0) return;
    char a[56];
    const char *nm = wrNameG[c] < wrNStr ? (const char *)wrStr[wrNameG[c]] + 2 : "";
    size_t nl = wrNameG[c] < wrNStr ? rd16(wrStr[wrNameG[c]]) : 0; if (nl > 55) nl = 55; memcpy(a, nm, nl); a[nl] = 0;
    TF(10, 34, 0.7f, 380, cGold, "%s", a);
    if (wrDescG[c] < wrNStr) { char d[260]; size_t dl = rd16(wrStr[wrDescG[c]]); if (dl > 259) dl = 259; memcpy(d, (const char *)wrStr[wrDescG[c]] + 2, dl); d[dl] = 0; wrText(12, 74, 376, 0.45f, cText, d, 3); }
    { char wl[200]; wrWild(a, wl, sizeof wl); if (wl[0]) { T(12, 132, 0.4f, cGold, "Wild Pokemon"); wrText(12, 148, 376, 0.4f, cText, wl, 2); } else T(12, 132, 0.4f, cDim, "No wild Pokemon recorded here"); }
    if (wrSel < 0x8000) {
        const unsigned char *m = mpMapP[wrSel];
        TF(12, 170, 0.45f, 376, cDim, "Trainers %d   Items %d   Hidden items %d   Doors %d", m[5], m[6], m[7], m[8]);
        TC(200, 200, 0.4f, cGC, "A: see the in-game map, with trainers, items and doors");
    } else TC(200, 200, 0.38f, cDim, "No in-game map data for this place");
}
static void drawWorldBottom(void) {
    C2D_DrawRectSolid(0, 0, Z_PANEL, 320, 24, cRed);
    TC(160, 3, 0.5f, cText, "TOWN MAP");
    float sc = 320.0f / (float)wrW; if (186.0f / (float)wrH < sc) sc = 186.0f / (float)wrH;
    float ox = (320.0f - wrW * sc) / 2, oy = 26.0f;
    Tex3DS_SubTexture sub;
    sub.width = (u16)wrW; sub.height = (u16)wrH;
    sub.left = 0.0f; sub.right = (float)wrW / 512.0f; sub.top = 1.0f; sub.bottom = 1.0f - (float)wrH / 512.0f;
    C2D_Image img = { &wrTex, &sub };
    C2D_DrawImageAt(img, ox, oy, Z_ROW - 0.05f, NULL, sc, sc);
    float cs = 16.0f * sc;
    u32 fill = C2D_Color32(255, 255, 255, 110);
    for (int i = 0; i != wrGW * wrGH; i++) {
        if (wrSecG[i] != wrSel) continue;
        float x = ox + (wrOX + (float)(i % wrGW) * 16) * sc, y = oy + (wrOY + (float)(i / wrGW) * 16) * sc;
        C2D_DrawRectSolid(x, y, Z_ROW, cs, cs, fill);
        C2D_DrawRectSolid(x, y, Z_ROW + 0.01f, cs, 1, cRed);
        C2D_DrawRectSolid(x, y + cs - 1, Z_ROW + 0.01f, cs, 1, cRed);
        C2D_DrawRectSolid(x, y, Z_ROW + 0.01f, 1, cs, cRed);
        C2D_DrawRectSolid(x + cs - 1, y, Z_ROW + 0.01f, 1, cs, cRed);
    }
    int c = wrSel >= 0 ? wrCellOf(wrSel) : -1;
    if (c >= 0 && wrNameG[c] < wrNStr) { char a[56]; size_t nl = rd16(wrStr[wrNameG[c]]); if (nl > 55) nl = 55; memcpy(a, (const char *)wrStr[wrNameG[c]] + 2, nl); a[nl] = 0; TF(6, 214, 0.42f, 308, cText, "%s", a); }
    TF(4, 227, 0.3f, 312, cDim, mpWildOn ? "up/down: scroll   B: back to the Town Map" : "D-pad: place  A: in-game map  SELECT: wild Pokemon  Y: list  X: find item");
}
static void wrInput(u32 down, u32 rep) {
    if (mpWildOn) {
        if (down & KEY_B) { mpWildOn = 0; return; }
        if (rep & KEY_DOWN) wlCur++;
        if (rep & KEY_UP) wlCur--;
        if (rep & KEY_RIGHT) wlCur += 10;
        if (rep & KEY_LEFT) wlCur -= 10;
        if (wlCur < 0) wlCur = 0;
        if (wlCur >= nmr) wlCur = nmr - 1;
        return;
    }
    if (down & KEY_SELECT) {
        int c0 = wrSel >= 0 ? wrCellOf(wrSel) : -1; char pn[56] = "";
        if (c0 >= 0 && wrNameG[c0] < wrNStr) { size_t nl = rd16(wrStr[wrNameG[c0]]); if (nl > 55) nl = 55; memcpy(pn, (const char *)wrStr[wrNameG[c0]] + 2, nl); pn[nl] = 0; }
        wrBuildWild(wrLocOf(pn)); mpWildOn = 1; return;
    }
    if (down & KEY_B) { mpOpen = 0; homeOpen = 1; return; }
    if (rep & KEY_RIGHT) wrMove(1, 0);
    if (rep & KEY_LEFT) wrMove(-1, 0);
    if (rep & KEY_DOWN) wrMove(0, 1);
    if (rep & KEY_UP) wrMove(0, -1);
    if (down & KEY_Y) { mpWorld = 0; mpMakeList(); mpCur = 0; for (int i = 0; i != mpListN; i++) if (mpList[i] == wrSel) mpCur = i; mpScr = 0; mpFix(); return; }
    if (down & KEY_X) { mpWorld = 0; fnBuildList(); return; }
    int open = down & KEY_A;
    if (down & KEY_TOUCH) {
        touchPosition t; hidTouchRead(&t);
        float sc = 320.0f / (float)wrW; if (186.0f / (float)wrH < sc) sc = 186.0f / (float)wrH;
        float ox = (320.0f - wrW * sc) / 2, oy = 26.0f, cs = 16.0f * sc;
        int cx = (int)(((float)t.px - ox) / sc - wrOX) / 16, cy = (int)(((float)t.py - oy) / sc - wrOY) / 16;
        if (cx >= 0 && cy >= 0 && cx < wrGW && cy < wrGH && wrSecG[cy * wrGW + cx] != 0xFFFF) { if (wrSecG[cy * wrGW + cx] == wrSel) open = 1; else wrSel = wrSecG[cy * wrGW + cx]; }
        (void)cs;
    }
    if (open && wrSel >= 0 && wrSel < 0x8000) { mpWorldBack = 1; mpHistN = 0; mpEnter(wrSel); }
}
static void drawMapTop(void) {
    C2D_TargetClear(topT, cBg);
    C2D_SceneBegin(topT); curScrW = 400;
    headerBar(25);
    char a[56];
    if (mpFind) {
        T(8, 1, 0.6f, cText, "%s", mpFind == 1 ? "FIND AN ITEM" : "WHERE TO FIND IT");
        TR(392, 6, 0.4f, cDim, "%d", nmr);
        if (!nmr) TC(200, 110, 0.4f, cDim, "None recorded");
        for (int i = 0; i != 10 && mpScr + i < nmr; i++) {
            const MRow *r = &mr[mpScr + i]; float y = 30.0f + i * 20;
            if (mpScr + i == mpCur) C2D_DrawRectSolid(2, y - 1, Z_ROW, 396, 20, cCursor);
            TF(10, y, 0.45f, 270, r->col, "%s", r->l);
            if (r->r[0]) TRF(392, y, 0.4f, 150, cText, "%s", r->r);
        }
        return;
    }
    if (mpMap < 0 && mpWorld) { drawWorldTop(); return; }
    if (mpMap < 0) {
        T(8, 1, 0.7f, cText, "MAP DATA");
        TR(392, 6, 0.4f, cDim, "%d maps%s", mpListN, mpOutOnly ? " (outdoors)" : "");
        for (int i = 0; i != 10 && mpScr + i < mpListN; i++) {
            int mi = mpList[mpScr + i]; const unsigned char *m = mpMapP[mi];
            float y = 30.0f + i * 20;
            if (mpScr + i == mpCur) C2D_DrawRectSolid(2, y - 1, Z_ROW, 396, 20, cCursor);
            TF(10, y, 0.45f, 250, cText, "%s", mpS(rd16(m), a, sizeof a));
            TRF(392, y, 0.36f, 140, cDim, "T%d  I%d  H%d  D%d", m[4 + 1], m[6], m[7], m[8]);
        }
        return;
    }
    T(8, 1, 0.55f, cText, "%s", mpTrDet >= 0 ? "TEAM" : mpS(rd16(mpMapP[mpMap]), a, sizeof a));
    if (mpFilt && mpTrDet < 0 && mpPer < 0) TC(290, 6, 0.4f, cGold, "Showing: %s", mpFiltName[mpFilt]);
    if (mpBig) { TR(392, 6, 0.4f, cDim, "%s", todName()); mpPlot(200, 128, 388, 188, 226); return; }
    for (int i = 0; i != 10 && mpScr + i < nmr; i++) {
        const MRow *r = &mr[mpScr + i];
        float y = 30.0f + i * 20;
        if (mpScr + i == mpCur && r->kind) C2D_DrawRectSolid(2, y - 1, Z_ROW, 396, 20, cCursor);
        else if (r->hdr) C2D_DrawRectSolid(2, y - 1, Z_ROW, 396, 20, cPanel);
        TF(10, y, 0.45f, 270, r->col, "%s", r->l);
        if (r->r[0]) TRF(392, y, 0.4f, 150, r->hdr ? cGold : cText, "%s", r->r);
    }
}
static void mpPlot(float cx, float cy, float mw, float mh, float ly) {
    plOk = 0;
    const unsigned char *m = mpMapP[mpMap];
    int nt = m[5], ni = m[6], nh = m[7], nw = m[8], np = rd16(m + 9), n8 = nt + ni + nh + nw;
    const unsigned char *p = m + 11, *pp = m + 11 + 8 * n8;
    int x0 = 99999, x1 = -1, z0 = 99999, z1 = -1;
    for (int i = 0; i != n8 + np; i++) { const unsigned char *q = i < n8 ? p + 8 * i : pp + 24 * (i - n8); int x = rd16(q), z = rd16(q + 2); if (x < x0) x0 = x; if (x > x1) x1 = x; if (z < z0) z0 = z; if (z > z1) z1 = z; }
    int hasImg = mpImgLoad(mpMap);
    if (hasImg) { x0 = mpImgX0; z0 = mpImgY0; x1 = x0 + mpImgW / mpImgS - 1; z1 = z0 + mpImgH / mpImgS - 1; }
    if (x1 < 0) { TC(cx, cy, 0.4f, cDim, "No points on this map"); return; }
    int w = x1 - x0 + 1, h = z1 - z0 + 1;
    float sc = mw / (float)w; if (mh / (float)h < sc) sc = mh / (float)h; if (sc > 24.0f) sc = 24.0f; if (sc < 1.0f) sc = 1.0f;
    sc *= (float)mpZoom;
    int vw = (int)(mw / sc), vh = (int)(mh / sc);
    if (vw > w) { vw = w; }
    if (vh > h) { vh = h; }
    if (vw < 1) { vw = 1; }
    if (vh < 1) { vh = 1; }
    int fx = x0 + w / 2, fz = z0 + h / 2;
    if (mpCur < nmr && (mr[mpCur].x || mr[mpCur].z)) { fx = mr[mpCur].x; fz = mr[mpCur].z; }
    { int bx = fx, bz = fz; fx += (int)mpPanX; fz += (int)mpPanZ;
      if (fx < x0) { fx = x0; }
      if (fx > x1) { fx = x1; }
      if (fz < z0) { fz = z0; }
      if (fz > z1) { fz = z1; }
      mpPanX = (float)(fx - bx) + (mpPanX - (float)(int)mpPanX); mpPanZ = (float)(fz - bz) + (mpPanZ - (float)(int)mpPanZ); }
    int vx0 = fx - vw / 2, vz0 = fz - vh / 2;
    if (vx0 + vw > x1 + 1) { vx0 = x1 + 1 - vw; }
    if (vx0 < x0) { vx0 = x0; }
    if (vz0 + vh > z1 + 1) { vz0 = z1 + 1 - vh; }
    if (vz0 < z0) { vz0 = z0; }
    float ox = cx - vw * sc / 2, oy = cy - vh * sc / 2;
    plOx = ox; plOy = oy; plSc = sc; plVx0 = vx0; plVz0 = vz0; plVw = vw; plVh = vh; plOk = 1;
    C2D_DrawRectSolid(ox - 4, oy - 4, Z_ROW, vw * sc + 8, vh * sc + 8, cPanel);
    if (hasImg) mpImgDraw(ox, oy, sc, vx0 - x0, vz0 - z0, vw, vh);
    for (int i = 0; i != n8 + np; i++) {
        const unsigned char *q = i < n8 ? p + 8 * i : pp + 24 * (i - n8);
        int qx = rd16(q), qz = rd16(q + 2);
        if (mpFilt && mpFilt != (i < nt ? 1 : i < nt + ni ? 2 : i < nt + ni + nh ? 3 : i < n8 ? 4 : 5)) continue;
        if (qx < vx0 || qx >= vx0 + vw || qz < vz0 || qz >= vz0 + vh) continue;
        u32 c = i < nt ? cRed : i < nt + ni ? cGold : i < nt + ni + nh ? cCyan : i < n8 ? cText : cGC;
        float sz = sc < 4 ? 4.0f : sc;
        C2D_DrawRectSolid(ox + (qx - vx0) * sc + (sc - sz) / 2, oy + (qz - vz0) * sc + (sc - sz) / 2, Z_ROW + 0.1f, sz, sz, c);
    }
    if (mpCur < nmr && (mr[mpCur].kind || mpPer >= 0) && (mr[mpCur].x || mr[mpCur].z) && mr[mpCur].x >= vx0 && mr[mpCur].x < vx0 + vw && mr[mpCur].z >= vz0 && mr[mpCur].z < vz0 + vh) {
        float sz = (sc < 4 ? 4.0f : sc) + 6.0f;
        float px = ox + (mr[mpCur].x - vx0) * sc + sc / 2, py = oy + (mr[mpCur].z - vz0) * sc + sc / 2;
        C2D_DrawRectSolid(px - sz / 2, py - sz / 2, Z_ROW + 0.2f, sz, sz, cGC);
        C2D_DrawRectSolid(px - sz / 2 + 2, py - sz / 2 + 2, Z_ROW + 0.3f, sz - 4, sz - 4, cPanel);
        C2D_DrawRectSolid(px - 2, py - 2, Z_ROW + 0.4f, 4, 4, cText);
    }
    TC(cx, ly, 0.32f, cDim, "red trainer  gold item  cyan hidden  white door  green person");
}
static void drawMapBottom(void) {
    C2D_DrawRectSolid(0, 0, Z_PANEL, 320, 24, cRed);
    if (mpFind) {
        TC(160, 3, 0.5f, cText, "ITEM FINDER");
        TC(160, 60, 0.4f, cDim, "up/down: pick   left/right: jump 10");
        TC(160, 82, 0.4f, cDim, mpFind == 1 ? "A: where is it   L/R: next category" : "A: open that map");
        TC(160, 104, 0.4f, cDim, "B: back");
        TC(160, 150, 0.34f, cDim, "TMs, HMs, balls, hidden items, gifts, shops.");
        return;
    }
    if (mpMap < 0 && mpWorld) { drawWorldBottom(); return; }
    TC(160, 3, 0.5f, cText, mpMap < 0 ? "MAPS" : "PLOT");
    if (mpMap < 0) {
        mpImgFree();
        TC(160, 60, 0.4f, cDim, "up/down: pick a map   left/right: jump 10");
        TC(160, 82, 0.4f, cDim, "A: open   Y: outdoors / all   X: find item");
        TC(160, 126, 0.4f, cDim, "SELECT: Town Map");
        TC(160, 104, 0.4f, cDim, "B: back");
        TC(160, 150, 0.34f, cDim, "T trainers  I items  H hidden items  D doors");
        TC(160, 170, 0.34f, cDim, "Platinum map data; trainer teams follow the picture set (Pictures, in Settings and backup).");
        return;
    }
    if (mpBig) {
        for (int i = 0; i != 10 && mpScr + i < nmr; i++) {
            const MRow *r = &mr[mpScr + i]; float y = 28.0f + i * 19;
            if (mpScr + i == mpCur && r->kind) C2D_DrawRectSolid(2, y - 1, Z_ROW, 316, 19, cCursor);
            else if (r->hdr) C2D_DrawRectSolid(2, y - 1, Z_ROW, 316, 19, cPanel);
            TF(6, y, 0.4f, 210, r->col, "%s", r->l);
            if (r->r[0]) TRF(314, y, 0.36f, 100, r->hdr ? cGold : cText, "%s", r->r);
        }
        TC(160, 227, 0.3f, cDim, "X: show %s  Y: back to list  L/R: zoom x%d  SELECT: time (%s)", mpFiltName[mpFilt], mpZoom, todName());
        return;
    }
    mpPlot(160, 130, 296, 200, 214);
    TC(160, 227, 0.3f, cDim, "X: show %s  Y: big picture  L/R: zoom x%d  SELECT: time (%s)", mpFiltName[mpFilt], mpZoom, todName());
}
static void mapInput(u32 down, u32 rep) {
    if (mpFind) {
        if (down & KEY_B) { if (mpFind == 2 && mpRetTools == 1) { mpRetTools = 0; mpFind = 0; mpOpen = 0; tlOpen = 1; tlSub = 6; return; } if (mpFind == 1 && mpRetTools == 2) { mpRetTools = 0; mpFind = 0; mpOpen = 0; tlOpen = 1; tlSub = 0; return; } if (mpFind == 2) fnBuildList(); else { mpFind = 0; mpMap = -1; mpMakeList(); mpCur = mpScr = 0; } return; }
        int fdir = 0;
        if (mpFind == 1 && (down & (KEY_L | KEY_R))) {
            int d = (down & KEY_R) ? 1 : -1, t = mpCur;
            if (d > 0) { while (t < nmr - 1 && !mr[t].hdr) t++; while (t < nmr - 1 && mr[t].hdr) t++; if (!mr[t].hdr) mpCur = t; }
            else { while (t > 0 && !mr[t].hdr) t--; while (t > 0 && mr[t].hdr) t--; while (t > 0 && !mr[t - 1].hdr) t--; if (!mr[t].hdr) mpCur = t; }
        }
        if (rep & KEY_DOWN) { mpCur++; fdir = 1; }
        if (rep & KEY_UP) { mpCur--; fdir = -1; }
        if (rep & KEY_RIGHT) { mpCur += 10; fdir = 1; }
        if (rep & KEY_LEFT) { mpCur -= 10; fdir = -1; }
        if (mpCur < 0) mpCur = 0;
        if (mpCur >= nmr) mpCur = nmr - 1;
        if (fdir && mpFind == 1) {
            while (mpCur >= 0 && mpCur < nmr && mr[mpCur].hdr) mpCur += fdir;
            if (mpCur < 0) { mpCur = 0; while (mpCur < nmr - 1 && mr[mpCur].hdr) mpCur++; }
            if (mpCur >= nmr) { mpCur = nmr - 1; while (mpCur > 0 && mr[mpCur].hdr) mpCur--; }
        }
        mpFix();
        if ((down & KEY_A) && nmr) {
            MRow *r = &mr[mpCur];
            if (r->kind == 7) fnBuildPlaces(r->arg);
            else if (r->kind == 6) { int mp = r->arg; mpFind = 0; mpHistN = 0; mpEnter(mp); }
        }
        return;
    }
    if (mpMap < 0 && mpWorld) { wrInput(down, rep); return; }
    if (mpMap < 0) {
        if (down & KEY_B) { mpOpen = 0; homeOpen = 1; return; }
        if (down & KEY_SELECT) { if (wrLoad()) { mpWorld = 1; if (mpListN) { int cand = mpList[mpCur < mpListN ? mpCur : 0]; if (wrN && wrSecMap[wrSecOf(cand)] == cand) wrSel = cand; } } return; }
        if (rep & KEY_DOWN) mpCur++;
        if (rep & KEY_UP) mpCur--;
        if (rep & KEY_RIGHT) mpCur += 10;
        if (rep & KEY_LEFT) mpCur -= 10;
        if (down & KEY_X) { fnBuildList(); return; }
        if (down & KEY_Y) { int cur = mpListN ? mpList[mpCur < mpListN ? mpCur : 0] : 0; mpOutOnly = !mpOutOnly; mpMakeList(); mpCur = 0; for (int i = 0; i != mpListN; i++) if (mpList[i] == cur) mpCur = i; mpScr = 0; }
        if (mpCur < 0) mpCur = 0;
        if (mpCur >= mpListN) mpCur = mpListN - 1;
        mpFix();
        if ((down & KEY_A) && mpListN) mpEnter(mpList[mpCur]);
        if (down & KEY_TOUCH) {
            touchPosition t; hidTouchRead(&t);
            (void)t;
        }
        return;
    }
    if (down & KEY_B) {
        if (mpTrDet >= 0) { int per = mpPer; mpTrDet = -1; if (per >= 0) { mpBuildPerson(per); mpPer = per; } else mpBuildMap(); mpCur = 0; mpScr = 0; mpFix(); }
        else if (mpPer >= 0) { mpBuildMap(); mpCur = 0; mpScr = 0; mpFix(); }
        else if (mpHistN) { int back = mpHist[--mpHistN]; mpEnter(back); }
        else { mpMap = -1; if (mpWorldBack) { mpWorldBack = 0; mpWorld = 1; } else mpWorld = 0; mpFix(); }
        return;
    }
    if (down & KEY_SELECT) todCycle();
    if ((down & KEY_X) && mpTrDet < 0 && mpPer < 0) { mpFilt = (mpFilt + 1) % 6; mpBuildMap(); mpCur = 0; mpScr = 0; mpFix(); }
    if ((down & KEY_TOUCH) && !mpBig && plOk && mpTrDet < 0 && mpPer < 0) {
        touchPosition t; hidTouchRead(&t);
        int tx = plVx0 + (int)(((float)t.px - plOx) / plSc), tz = plVz0 + (int)(((float)t.py - plOy) / plSc), best = -1, bd = 9;
        for (int i = 0; i != nmr; i++) {
            if (!mr[i].kind || (!mr[i].x && !mr[i].z)) continue;
            int dx = mr[i].x - tx, dz = mr[i].z - tz, d = dx * dx + dz * dz;
            if (d < bd) { bd = d; best = i; }
        }
        if (best >= 0) { mpCur = best; mpFix(); }
    }
    if (down & KEY_Y) mpBig = !mpBig;
    if (down & KEY_R) { mpZoom = mpZoom < 4 ? mpZoom + 1 : 4; }
    if (down & KEY_L) { mpZoom = mpZoom > 1 ? mpZoom - 1 : 1; }
    if (rep & KEY_DOWN) mpCur++;
    if (rep & KEY_UP) mpCur--;
    if (rep & KEY_RIGHT) mpCur += 10;
    if (rep & KEY_LEFT) mpCur -= 10;
    if (mpCur < 0) mpCur = 0;
    if (mpCur >= nmr) mpCur = nmr - 1;
    mpFix();
    if (mpTrDet < 0 && (down & KEY_A) && mpCur < nmr) {
        MRow *r = &mr[mpCur];
        if (r->kind == 5) { int per = r->arg; mpBuildPerson(per); mpPer = per; mpCur = 0; mpScr = 0; mpFix(); }
        else if (r->kind == 1) { int per = mpPer; mpTrDet = r->arg; mpBuildTrainer(); mpPer = per; mpCur = 0; mpScr = 0; mpFix(); }
        else if (r->kind == 4) { if (mpHistN < 8) mpHist[mpHistN++] = mpMap; mpEnter(r->arg); }
    }
}

/* Walkthrough chapters for Platinum (Diamond / Pearl differences are noted in the detail text). Own condensed wording. */
typedef struct { const char *t, *d; int badge; } WStep;      /* badge: 0 manual tick, 1-8 = badge bit + 1 ticks itself from the save */
typedef struct { const char *t; int first, n; } WChap;
static const WStep wStep[] = {
/* 0 Start */
{ "Choose your first Pokemon", "Turtwig, Chimchar or Piplup, taken from the briefcase early in the game with Barry nearby.", 0 },
{ "Visit Professor Rowan in Sandgem Town", "Rowan's lab gives you the Pokedex and the Poke Radar.", 0 },
{ "Get the Guidebook from your mom", "Your mom gives you a Guidebook in the Twinleaf Town house.", 0 },
{ "Reach Jubilife City", "Buy Poke Balls and Potions. The Trainers' School is here.", 0 },
{ "Get the Town Map", "Barry gives you the Town Map at the Trainers' School in Jubilife City.", 0 },
{ "Get the Old Rod", "A Fisherman in the Route 218 gate house next to Jubilife gives you the Old Rod.", 0 },
{ "Get the Good Rod", "A Fisherman on Route 209 gives you the Good Rod.", 0 },
/* 1 Oreburgh */
{ "Get HM06 Rock Smash", "A Hiker in the Oreburgh Gate gives you HM06 Rock Smash on the way to Oreburgh City.", 0 },
{ "Reach Oreburgh City", "Heal at the Pokemon Center. The Gym is a rock gym.", 0 },
{ "Collect the free Balls", "Several houses in Oreburgh City give away Poke Balls: Great Ball, Heal Ball and Dusk Ball. A Worker outside gives a Super Potion.", 0 },
{ "Beat Roark: Coal Badge", "Rock gym. Water, Grass, Fighting, Ground and Steel moves work well. Roark gives you TM76 Stealth Rock. See Map data for his team.", 1 },
/* 2 Eterna */
{ "Get the Sprayduck", "A Lass in the Flower Shop in Floaroma Town gives you the Sprayduck for watering berries.", 0 },
{ "Pass Floaroma Town", "Floaroma Meadow holds the Pokeball Works Key. Team Galactic is active at the Valley Windworks and the Works.", 0 },
{ "Clear the Valley Windworks", "Team Galactic holds the Valley Windworks building near Floaroma Town. Beat them there. A level 15 Drifloon appears outside on some days.", 0 },
{ "Get the Bicycle", "The Cycle Shop in Eterna City gives you a Bicycle for free.", 0 },
{ "Get HM01 Cut from Cynthia", "Cynthia gives you HM01 Cut in Eterna City once you have the Pokedex. Cut also lets you remove the small trees.", 0 },
{ "Clear the Team Galactic Eterna Building", "The building in Eterna City has four floors of grunts and a commander.", 0 },
{ "Get the Explorer Kit", "A man in Eterna City's Underground house gives you the Explorer Kit.", 0 },
{ "Beat Gardenia: Forest Badge", "Grass gym in Eterna City. Fire, Flying, Bug, Poison and Ice moves work well. Gardenia gives you TM86 Grass Knot.", 2 },
/* 3 Hearthome */
{ "Reach Hearthome City", "The Contest Hall, a Poke Mart and the Gym are here.", 0 },
{ "Find HM05 Defog", "Defog lies on the ground in the deepest room (room 7) of the Solaceon Ruins.", 0 },
{ "Get the Exp. Share", "A Scientist at the north gate of Route 206 Cycling Road gives you the Exp. Share.", 0 },
{ "Get the Poffin Case", "A Gentleman at the Pokemon Fan Club in Hearthome City gives you the Poffin Case.", 0 },
{ "Get an Eevee", "A Battle Girl in a Hearthome City house gives you a level 20 Eevee.", 0 },
{ "Beat Fantina: Relic Badge", "Ghost gym. Ghost and Dark moves work well. Fantina gives you TM65 Shadow Claw.", 5 },
/* 4 Veilstone */
{ "Get the Coin Case", "A Clown in a house in the south east of Veilstone City gives you the Coin Case.", 0 },
{ "Visit the Veilstone Department Store", "Six floors including TM shop. Galactic's headquarters is in the same city.", 0 },
{ "Get a Porygon", "A Pokefan in the north east house in Veilstone City gives you a level 25 Porygon.", 0 },
{ "Find HM02 Fly", "HM02 Fly lies on the ground in the Galactic Warehouse in Veilstone City.", 0 },
{ "Beat Maylene: Cobble Badge", "Fighting gym. Flying and Psychic moves work well. Maylene gives you TM60 Drain Punch.", 3 },
{ "Raid the Galactic HQ", "Team Galactic's headquarters in Veilstone City has floors 1F to 4F, a basement and the control room. Cyrus waits at the top.", 0 },
/* 5 Pastoria */
{ "Reach Pastoria City", "The Great Marsh, a Poke Mart and the Gym are here.", 0 },
{ "Collect the Macho Brace and Red Scarf", "Two houses in Pastoria City give you the Macho Brace and the Red Scarf.", 0 },
{ "Get HM03 Surf", "The elder at Celestic Town cave gives you HM03 Surf.", 0 },
{ "Get the Super Rod", "A Fisherman in the Fight Area gives you the Super Rod.", 0 },
{ "Beat Crasher Wake: Fen Badge", "Water gym. Grass and Electric moves work well. Wake gives you TM55 Brine.", 4 },
/* 6 Canalave */
{ "Get HM04 Strength", "Riley gives you HM04 Strength in Iron Island.", 0 },
{ "Get the Metal Coat", "Byron's house on Iron Island gives you a Metal Coat.", 0 },
{ "Reach Canalave City", "Canalave has a library and a harbor. The Gym is a steel gym.", 0 },
{ "Beat Byron: Mine Badge", "Steel gym. Fire, Fighting and Ground moves work well. Byron gives you TM91 Flash Cannon.", 6 },
{ "Get the Master Ball", "Cyrus hands you the Master Ball on the fourth floor of the Galactic HQ in Veilstone City at the end of that story. Save it for a legendary.", 0 },
{ "Visit the three lakes", "Lake Verity, Lake Valor and Lake Acuity each have a Galactic event. The guardians wait in caverns by the lakes.", 0 },
/* 7 Snowpoint */
{ "Beat Candice: Icicle Badge", "Ice gym in Snowpoint City. Fire, Fighting, Rock and Steel moves work well. Candice gives you TM72 Avalanche.", 7 },
/* 8 Sunyshore */
{ "Reach Sunyshore City", "A Poke Mart, the market and the Gym are here.", 0 },
{ "Get HM07 Waterfall", "A person in Sunyshore City gives you HM07 Waterfall.", 0 },
{ "Beat Volkner: Beacon Badge", "Electric gym. Ground moves work well. Volkner gives you TM57 Charge Beam.", 8 },
{ "Pick up HM08 Rock Climb", "HM08 Rock Climb lies on the ground on Route 217, the snowy route between Snowpoint City and Lake Acuity. Victory Road needs it.", 0 },
/* 9 Elite Four */
{ "Pass Victory Road", "Victory Road needs more than one HM. Check the Item finder in Map data for where the HMs lie.", 0 },
{ "Enter the Pokemon League", "All eight badges are required.", 0 },
{ "Beat the Elite Four", "Aaron, Bertha, Flint and Lucian in that order. Heal and stock up first.", 0 },
{ "Beat the Champion Cynthia", "After the battle you enter the Hall of Fame.", 0 },
/* 10 After */
{ "Complete the Pokedex of Sinnoh", "Use the Pokedex page: it shows what you still need and where to find it.", 0 },
{ "Catch the lake guardians", "Uxie, Mesprit and Azelf wait in Acuity Cavern, Valor Cavern and the third lake cavern (all level 50).", 0 },
{ "Meet Giratina", "Giratina (Altered, level 47) is in the Turnback Cave Giratina room. Rotom, Heatran (level 50, Stark Mountain), Regigigas (Snowpoint Temple) and Darkrai (Newmoon Island) are other postgame targets.", 0 },
{ "Visit the Old Chateau", "A level 20 Rotom is in a back room of the Old Chateau (Eterna Forest).", 0 },
{ "Visit the Battle Frontier", "Battle Tower, Factory, Hall, Castle and Arcade open up after the story.", 0 },
{ "Explore the postgame", "The Battle Zone and the legendary Pokemon become available after the Hall of Fame.", 0 },
};
static const WChap wChap[] = {
    { "1 Twinleaf to Jubilife", 0, 7 },
    { "2 Oreburgh City", 7, 4 },
    { "3 Floaroma and Eterna", 11, 8 },
    { "4 Hearthome City", 19, 6 },
    { "5 Veilstone City", 25, 6 },
    { "6 Pastoria City", 31, 5 },
    { "7 Canalave City", 36, 6 },
    { "8 Snowpoint City", 42, 1 },
    { "9 Sunyshore City", 43, 4 },
    { "10 Elite Four", 47, 4 },
    { "11 After the story", 51, 6 },
};
#define W_NSTEPS ((int)(sizeof wStep / sizeof wStep[0]))
#define W_NCHAP ((int)(sizeof wChap / sizeof wChap[0]))

static int wtOpen = 0, wtChap = -1, wtCur = 0, wtScr = 0;
static unsigned char wtMan[W_NSTEPS];
#define WALK_FILE SAVE_DIR "/walk.cfg"
static void wtLoad(void) {
    memset(wtMan, 0, sizeof wtMan);
    FILE *f = fopen(WALK_FILE, "rb");
    if (!f) return;
    char b[W_NSTEPS + 8]; size_t n = fread(b, 1, sizeof b, f); fclose(f);
    for (size_t i = 0; i < n && i < (size_t)W_NSTEPS; i++) wtMan[i] = b[i] == '1';
}
static void wtSave(void) {
    mkdir(SAVE_ROOT "/3ds", 0777); mkdir(SAVE_DIR, 0777);
    FILE *f = fopen(WALK_FILE, "wb");
    if (!f) return;
    for (int i = 0; i != W_NSTEPS; i++) fputc(wtMan[i] ? '1' : '0', f);
    fclose(f);
}
/* Story steps that tick themselves from a Platinum save. Flag ids come from the pokeplatinum flag list; flags start at save offset 0xFEC (after the 288 variables of the VarsFlags block at 0xDAC, found in the ROM's save table).
   Each row: step index, then up to 4 flag ids that must all be set (0 = unused). */
static const short wFlg[][5] = {
    { 5, 132, 0, 0, 0 }, { 6, 162, 0, 0, 0 }, { 7, 147, 0, 0, 0 }, { 11, 128, 0, 0, 0 }, { 14, 130, 0, 0, 0 },
    { 16, 129, 0, 0, 0 }, { 17, 121, 0, 0, 0 }, { 20, 1112, 0, 0, 0 }, { 21, 267, 0, 0, 0 }, { 22, 141, 0, 0, 0 },
    { 23, 305, 0, 0, 0 }, { 25, 188, 0, 0, 0 }, { 27, 151, 0, 0, 0 }, { 28, 1250, 0, 0, 0 }, { 30, 173, 0, 0, 0 },
    { 32, 284, 320, 0, 0 }, { 34, 107, 0, 0, 0 }, { 37, 285, 0, 0, 0 }, { 41, 186, 350, 0, 0 }, { 44, 154, 0, 0, 0 },
    { 46, 1175, 0, 0, 0 }, { 49, 176, 177, 178, 179 }, { 50, 180, 0, 0, 0 }, { 51, 171, 0, 0, 0 }, { 53, 289, 0, 0, 0 },
};
#define W_NFLG ((int)(sizeof wFlg / sizeof wFlg[0]))
#define W_FLAG_OFF 0xFEC
static int wtFlagOn(int id) { return id > 0 && id < 2912 && (svGen[W_FLAG_OFF + (id >> 3)] >> (id & 7)) & 1; }
/* 1 = this step has save-based ticking (and the loaded save is Platinum); 0 = manual only */
static int wtFlagDone(int i) {
    if (!svGen || !svGame) return 0;
    if (i == 52) return dxCaught(480) && dxCaught(481) && dxCaught(482);   /* Uxie, Mesprit, Azelf */
    for (int k = 0; k != W_NFLG; k++) {
        if (wFlg[k][0] != i) continue;
        for (int j = 1; j != 5; j++) if (wFlg[k][j] && !wtFlagOn(wFlg[k][j])) return 0;
        return 1;
    }
    return 0;
}
static int wtDone(int i) {
    if (wtMan[i]) return 1;
    int b = wStep[i].badge;
    return (b && svGen && ((svGen[svTrOff + 0x1A] >> (b - 1)) & 1)) || wtFlagDone(i);
}
static int wtChapDone(int c) { int n = 0; for (int i = 0; i != wChap[c].n; i++) n += wtDone(wChap[c].first + i); return n; }
static int wtNext(void) { for (int i = 0; i != W_NSTEPS; i++) if (!wtDone(i)) return i; return -1; }
static void wtNextText(char *a, size_t na, char *b, size_t nb) { int n = wtNext(); if (n < 0) { snprintf(a, na, "Every walkthrough step is done"); b[0] = 0; } else { snprintf(a, na, "%s", wStep[n].t); snprintf(b, nb, "%s", wStep[n].d); } }
static void gBuildStory(void) {
    char a[64], b[96];
    wtNextText(a, sizeof a, b, sizeof b);
    gAdd(cGold, 1, 0, "SUGGESTED NEXT STEP", NULL);
    gAdd(cText, 0, 0, a, NULL);
    if (b[0]) gAdd(cDim, 0, 0, b, NULL);
    gAdd(cGold, 1, 0, "GUIDES", NULL);
    gAdd(cText, 0, 0, "Full walkthrough", "A: open at your chapter");
    gr[ngr - 1].kind = 3;
    gAdd(cGold, 1, 0, "PROGRESS", NULL);
    int tot = 0, got = 0;
    for (int c = 0; c != W_NCHAP; c++) {
        int d = wtChapDone(c), n = wChap[c].n, pct = n ? d * 100 / n : 0, f = pct / 10; char bar[16];
        for (int j = 0; j != 10; j++) bar[j] = j < f ? '#' : '-';
        bar[10] = 0;
        gAdd(pct == 100 ? cGC : cText, 0, 0, wChap[c].t, "%d / %d  [%s]", d, n, bar);
        tot += n; got += d;
    }
    char h[48]; snprintf(h, sizeof h, "ALL STEPS (Y: %s finished)", gStoryHide ? "show" : "hide");
    gAdd(cGold, 1, 0, h, "%d / %d", got, tot);
    for (int c = 0; c != W_NCHAP; c++) {
        gAdd(cGold, 1, 0, wChap[c].t, "%d / %d", wtChapDone(c), wChap[c].n);
        for (int i = 0; i != wChap[c].n; i++) {
            int g = wChap[c].first + i, d = wtDone(g);
            if (gStoryHide && d) continue;
            char l[96]; snprintf(l, sizeof l, "%s %s", d ? "[x]" : "[ ]", wStep[g].t);
            gAdd(d ? cGC : cText, 0, 0, l, NULL);
        }
    }
}
static int wtCount(void) { return wtChap < 0 ? W_NCHAP : wChap[wtChap].n; }
static void wtFix(void) {
    int n = wtCount();
    if (wtCur >= n) wtCur = n - 1;
    if (wtCur < 0) wtCur = 0;
    if (wtCur < wtScr) wtScr = wtCur;
    if (wtCur >= wtScr + 8) wtScr = wtCur - 7;
    if (wtScr < 0) wtScr = 0;
}
static void wtWrap(float x, float y, float w, float sc, u32 col, const char *t) {
    size_t n = strlen(t);
    int per = (int)(w / (sc * 17.0f));
    while (n && y < 225.0f) {
        size_t k = n > (size_t)per ? (size_t)per : n;
        if (k < n) { size_t j = k; while (j > 10 && t[j] != ' ') j--; if (j > 10) k = j; }
        char l[96]; if (k > 95) k = 95; memcpy(l, t, k); l[k] = 0;
        T(x, y, sc, col, "%s", l);
        y += sc * 46.0f;
        t += k; n -= k; while (n && *t == ' ') { t++; n--; }
    }
}
static int wtDet = 0;
static void drawWalkTop(void) {
    C2D_TargetClear(topT, cBg);
    C2D_SceneBegin(topT); curScrW = 400;
    headerBar(25);
    int total = W_NSTEPS, dn = 0; for (int i = 0; i != W_NSTEPS; i++) dn += wtDone(i);
    T(8, 1, 0.6f, cText, "%s", wtChap < 0 ? "WALKTHROUGH" : wChap[wtChap].t);
    TR(392, 6, 0.4f, cDim, "%d / %d done", dn, total);
    int n = wtCount();
    for (int i = 0; i != 8 && wtScr + i < n; i++) {
        int k = wtScr + i; float y = 30.0f + i * 25;
        if (k == wtCur) C2D_DrawRectSolid(2, y - 2, Z_ROW, 396, 24, cCursor);
        if (wtChap < 0) {
            int d = wtChapDone(k);
            TF(10, y, 0.5f, 290, d == wChap[k].n ? cGC : cText, "%s", wChap[k].t);
            TRF(392, y, 0.45f, 90, d == wChap[k].n ? cGC : cDim, "%d / %d", d, wChap[k].n);
        } else {
            int g = wChap[wtChap].first + k, d = wtDone(g);
            TF(10, y, 0.5f, 330, d ? cGC : cText, "%s", wStep[g].t);
            TRF(392, y, 0.45f, 50, d ? cGC : cDim, "%s", d ? "[x]" : "[ ]");
        }
    }
}
static void drawWalkBottom(void) {
    C2D_DrawRectSolid(0, 0, Z_PANEL, 320, 24, cRed);
    TC(160, 3, 0.5f, cText, wtChap < 0 ? "PROGRESS" : "STEP");
    if (wtChap < 0) {
        int nx = wtNext();
        TC(160, 40, 0.42f, cGold, "NEXT STEP");
        if (nx < 0) TC(160, 66, 0.42f, cText, "Everything is done");
        else {
            wtWrap(12, 62, 296, 0.46f, cText, wStep[nx].t);
            wtWrap(12, 100, 296, 0.38f, cDim, wStep[nx].d);
        }
        TC(160, 190, 0.34f, cDim, svGen ? "Badges tick themselves from your save." : "No save loaded: tick steps yourself with Y.");
        TC(160, 206, 0.34f, cDim, "A: open chapter   B: back");
        return;
    }
    int g = wChap[wtChap].first + wtCur;
    wtWrap(12, 34, 296, 0.46f, cGold, wStep[g].t);
    if (wtDet) wtWrap(12, 76, 296, 0.4f, cText, wStep[g].d);
    else TC(160, 120, 0.4f, cDim, wtDone(g) ? "[x] Done" : "[ ] Not done yet");
    TC(160, 176, 0.34f, cDim, wStep[g].badge ? "Badge steps tick themselves from your save." : wtFlagDone(g) ? "Ticked from your Platinum save." : "Y: tick / untick this step (Platinum saves tick some steps themselves)");
    TC(160, 192, 0.34f, cDim, wtDet ? "up/down: next step   Y: tick   B: back to the list" : "up/down: choose   A: details   Y: tick");
    TC(160, 206, 0.34f, cDim, "left/right: chapter   B: back");
}
static void gStoryOpenGuide(void) {
    wtLoad(); wtOpen = 1; wtDet = 0; wtChap = -1; wtCur = wtScr = 0;
    int n = wtNext();
    if (n >= 0) for (int c = 0; c != W_NCHAP; c++) if (n >= wChap[c].first && n < wChap[c].first + wChap[c].n) { wtChap = c; wtCur = n - wChap[c].first; break; }
    wtFix(); wtFromG = 1; gOpen = 0; homeOpen = 0;
}
static void walkInput(u32 down, u32 rep) {
    if (down & KEY_B) { if (wtDet) wtDet = 0; else if (wtChap >= 0) { wtChap = -1; wtCur = 0; wtScr = 0; } else { wtOpen = 0; if (wtFromG) { wtFromG = 0; gOpen = 1; } else homeOpen = 1; } return; }
    if (rep & KEY_DOWN) wtCur++;
    if (rep & KEY_UP) wtCur--;
    if (down & KEY_RIGHT) { if (wtChap >= 0) { wtChap = (wtChap + 1) % W_NCHAP; wtCur = 0; wtScr = 0; wtDet = 0; } else wtCur += 8; }
    if (down & KEY_LEFT) { if (wtChap >= 0) { wtChap = (wtChap + W_NCHAP - 1) % W_NCHAP; wtCur = 0; wtScr = 0; wtDet = 0; } else wtCur -= 8; }
    wtFix();
    if (down & KEY_A) {
        if (wtChap < 0) { wtChap = wtCur; wtCur = 0; wtScr = 0; for (int i = 0; i != wChap[wtChap].n; i++) if (!wtDone(wChap[wtChap].first + i)) { wtCur = i; break; } wtFix(); }
        else wtDet = 1;
    }
    if ((down & KEY_Y) && wtChap >= 0) { int g = wChap[wtChap].first + wtCur; if (!wStep[g].badge && !wtFlagDone(g)) { wtMan[g] = !wtMan[g]; wtSave(); } }
}

/* Berry data from the Platinum item data: id, hours per stage, base yield, size (mm), firmness, drain, flavors (spicy dry sweet bitter sour), smoothness, Natural Gift type+power */
typedef struct { unsigned short id; unsigned char hrs, yld, drain, fm, sm, fl[5], ngp; unsigned short size; const char *ngt; } Berry;
static const Berry berryTab[] = {
    { 149, 3, 1, 15, 1, 25, {10,0,0,0,0}, 60, 20, "Fire" },
    { 150, 3, 1, 15, 4, 25, {0,10,0,0,0}, 60, 80, "Water" },
    { 151, 3, 1, 15, 0, 25, {0,0,10,0,0}, 60, 40, "Electric" },
    { 152, 3, 1, 15, 2, 25, {0,0,0,10,0}, 60, 32, "Grass" },
    { 153, 3, 1, 15, 4, 25, {0,0,0,0,10}, 60, 50, "Ice" },
    { 154, 4, 1, 15, 3, 20, {10,0,10,10,10}, 60, 28, "Fighting" },
    { 155, 4, 1, 15, 4, 20, {10,10,0,10,10}, 60, 35, "Poison" },
    { 156, 4, 1, 15, 2, 20, {10,10,10,0,10}, 60, 47, "Ground" },
    { 157, 12, 1, 8, 4, 20, {10,10,10,10,0}, 60, 34, "Flying" },
    { 158, 8, 1, 7, 3, 20, {0,10,10,10,10}, 60, 95, "Psychic" },
    { 159, 5, 1, 10, 1, 25, {15,0,0,0,0}, 60, 100, "Bug" },
    { 160, 5, 1, 10, 2, 25, {0,15,0,0,0}, 60, 115, "Rock" },
    { 161, 5, 1, 10, 2, 25, {0,0,15,0,0}, 60, 126, "Ghost" },
    { 162, 5, 1, 10, 4, 25, {0,0,0,15,0}, 60, 64, "Dragon" },
    { 163, 5, 1, 10, 1, 25, {0,0,0,0,15}, 60, 223, "Dark" },
    { 164, 2, 2, 35, 3, 20, {10,10,0,0,0}, 60, 120, "Steel" },
    { 165, 2, 2, 35, 1, 20, {0,10,10,0,0}, 70, 108, "Fire" },
    { 166, 2, 2, 35, 3, 20, {0,0,10,10,0}, 70, 77, "Water" },
    { 167, 2, 2, 35, 4, 20, {0,0,0,10,10}, 70, 74, "Electric" },
    { 168, 2, 2, 35, 2, 20, {10,0,0,0,10}, 70, 80, "Grass" },
    { 169, 8, 1, 8, 3, 20, {10,0,10,10,0}, 70, 135, "Ice" },
    { 170, 8, 1, 8, 2, 20, {0,10,0,10,10}, 70, 150, "Fighting" },
    { 171, 8, 1, 8, 2, 20, {10,0,10,0,10}, 70, 110, "Poison" },
    { 172, 8, 1, 8, 2, 20, {10,10,0,10,0}, 70, 162, "Ground" },
    { 173, 8, 1, 8, 1, 20, {0,10,10,0,10}, 70, 149, "Flying" },
    { 174, 8, 1, 8, 1, 30, {20,10,0,0,0}, 70, 200, "Psychic" },
    { 175, 6, 2, 10, 2, 30, {0,20,10,0,0}, 70, 75, "Bug" },
    { 176, 6, 2, 10, 2, 30, {0,0,20,10,0}, 70, 140, "Rock" },
    { 177, 6, 2, 10, 1, 30, {0,0,0,20,10}, 70, 226, "Ghost" },
    { 178, 6, 2, 10, 4, 30, {10,0,0,0,20}, 70, 285, "Dragon" },
    { 179, 15, 3, 8, 1, 35, {30,10,0,0,0}, 70, 133, "Dark" },
    { 180, 15, 3, 8, 0, 35, {0,30,10,0,0}, 70, 244, "Steel" },
    { 181, 15, 3, 8, 1, 35, {0,0,30,10,0}, 80, 250, "Fire" },
    { 182, 15, 3, 8, 2, 35, {0,0,0,30,10}, 80, 280, "Water" },
    { 183, 15, 3, 8, 0, 35, {10,0,0,0,30}, 80, 300, "Electric" },
    { 184, 18, 1, 6, 4, 30, {15,0,10,0,0}, 60, 90, "Fire" },
    { 185, 18, 1, 6, 1, 30, {0,15,0,10,0}, 60, 33, "Water" },
    { 186, 18, 1, 6, 0, 30, {0,0,15,0,10}, 60, 250, "Electric" },
    { 187, 18, 1, 6, 1, 30, {10,0,0,15,0}, 60, 156, "Grass" },
    { 188, 18, 1, 6, 3, 30, {0,10,0,0,15}, 60, 135, "Ice" },
    { 189, 18, 1, 6, 1, 30, {15,0,0,10,0}, 60, 77, "Fighting" },
    { 190, 18, 1, 6, 2, 30, {0,15,0,0,10}, 60, 90, "Poison" },
    { 191, 18, 1, 6, 1, 30, {10,0,15,0,0}, 60, 42, "Ground" },
    { 192, 18, 1, 6, 3, 30, {0,10,0,15,0}, 60, 278, "Flying" },
    { 193, 18, 1, 6, 1, 30, {0,0,10,0,15}, 60, 252, "Psychic" },
    { 194, 18, 1, 6, 0, 35, {20,0,0,0,10}, 60, 42, "Bug" },
    { 195, 18, 1, 6, 0, 35, {10,20,0,0,0}, 60, 28, "Rock" },
    { 196, 18, 1, 6, 2, 35, {0,10,20,0,0}, 60, 144, "Ghost" },
    { 197, 18, 1, 6, 1, 35, {0,0,10,20,0}, 60, 23, "Dragon" },
    { 198, 18, 1, 6, 4, 35, {0,0,0,10,20}, 60, 39, "Dark" },
    { 199, 18, 1, 6, 4, 35, {25,10,0,0,0}, 60, 265, "Steel" },
    { 200, 18, 1, 6, 0, 35, {0,25,10,0,0}, 60, 34, "Normal" },
    { 201, 24, 1, 4, 3, 40, {30,10,30,0,0}, 80, 111, "Grass" },
    { 202, 24, 1, 4, 3, 40, {0,30,10,30,0}, 80, 33, "Ice" },
    { 203, 24, 1, 4, 3, 40, {0,0,30,10,30}, 80, 95, "Fighting" },
    { 204, 24, 1, 4, 3, 40, {30,0,0,30,10}, 80, 237, "Poison" },
    { 205, 24, 1, 4, 2, 40, {10,30,0,0,30}, 80, 75, "Ground" },
    { 206, 24, 1, 4, 1, 50, {30,10,30,10,30}, 80, 97, "Flying" },
    { 207, 24, 1, 4, 4, 50, {30,10,30,10,30}, 80, 153, "Psychic" },
    { 208, 24, 1, 7, 2, 60, {40,10,0,0,0}, 80, 155, "Bug" },
    { 209, 24, 1, 7, 1, 60, {0,40,10,0,0}, 80, 41, "Rock" },
    { 210, 24, 1, 7, 4, 60, {0,0,40,10,0}, 80, 267, "Ghost" },
    { 211, 24, 1, 7, 1, 60, {0,0,0,40,10}, 80, 33, "Dragon" },
    { 212, 24, 1, 7, 0, 60, {10,0,0,0,40}, 80, 52, "Dark" },
};
#define NBERRY ((int)(sizeof berryTab / sizeof berryTab[0]))
static const char *const berryFirm[5] = { "Very soft", "Soft", "Hard", "Very hard", "Super hard" };

/* ------------------------------------------------------------------ Companion tools: Berries */
static int tlScr = 0, tlOpen = 0, tlSub = 0, tlCur = 0, brCur = 0, brScr = 0, brSort = 0, brIdx[64];
#define TOOLS_N 11
static const char *const tlName[TOOLS_N] = { "Berries", "Daily and weekly events", "Move Dex and Ability Dex", "Pokemon cries", "Music explorer", "TMs and HMs", "Progress dashboard", "Item finder", "Contests and Poffins", "Gifts and events", "Move tutors" };
static const char *const tlDesc[TOOLS_N] = { "All 64 berries: hours to grow, size, firmness, flavors, Natural Gift", "Daily gifts, berries and battles, with tick boxes that reset themselves", "Every move and ability: stats, what it does, and every Pokemon that learns or has it", "Hear the game's own cry for every Pokemon", "Play the game's music: towns, routes, battles, jingles", "All 92 TMs and 8 HMs: moves and where to find them", "Badges, Pokedex, walkthrough and the next step", "Where to find every item on the map", "Contest ranks and the best berries for each Poffin", "Gift Pokemon, Eggs, legendaries and where to get them", "Every move tutor, where it is and what it costs" };
static void brBuild(void) {
    for (int i = 0; i != NBERRY; i++) brIdx[i] = i;
    if (brSort == 1) for (int i = 1; i < NBERRY; i++) { int v = brIdx[i], j = i - 1; while (j >= 0 && berryTab[brIdx[j]].hrs > berryTab[v].hrs) { brIdx[j + 1] = brIdx[j]; j--; } brIdx[j + 1] = v; }
}
/* ---- Reference lists (Gifts and events, Move tutors): scrolling entries, details on the bottom screen ---- */
typedef struct { const char *a, *b, *c; unsigned char gm; } IlEnt;   /* a: name ('#' first = heading), b: right text, c: detail, gm: games it applies to */
static int ilKind = 0, ilCur = 0, ilScr = 0, ilN = 0;
static short ilList[600];
static int ilOver = 0;   /* 0: follow the loaded game, else 1 or 2 */
static int ilAuto(void);
static const char *ilGname(int gm);
static int ilGmask(void) { return ilOver ? ilOver : ilAuto(); }
static const IlEnt *ilTab(int *n);
static int ilIsHdr(int e) { int n; return ilTab(&n)[e].a[0] == '#'; }
static void ilBuild(void) {
    int n; const IlEnt *t = ilTab(&n); int gm = ilGmask(); ilN = 0;
    for (int i = 0; i != n; i++) if (t[i].gm & gm) {
        if (t[i].a[0] == '#') { int has = 0; for (int j = i + 1; j < n && t[j].a[0] != '#'; j++) if (t[j].gm & gm) { has = 1; break; } if (!has) continue; }
        if (ilN < 600) ilList[ilN++] = (short)i;
    }
}
static void ilFix(void) {
    if (ilCur < 0) ilCur = 0;
    if (ilCur >= ilN) ilCur = ilN - 1;
    if (ilCur < 0) ilCur = 0;
    if (ilN && ilIsHdr(ilList[ilCur])) { int k = ilCur; while (k + 1 < ilN && ilIsHdr(ilList[k])) k++; if (!ilIsHdr(ilList[k])) ilCur = k; }
    if (ilCur < ilScr) ilScr = ilCur;
    if (ilCur >= ilScr + 8) ilScr = ilCur - 7;
    if (ilCur > 0 && ilIsHdr(ilList[ilCur - 1]) && ilScr > ilCur - 1) ilScr = ilCur - 1;
    if (ilScr < 0) ilScr = 0;
}
static void ilOpen(int kind) { ilKind = kind; ilCur = ilScr = 1; ilBuild(); ilCur = 0; ilFix(); }
static void ilDrawTop(void) {
    int n; const IlEnt *t = ilTab(&n);
    T(8, 1, 0.6f, cText, "%s", ilKind ? "MOVE TUTORS" : "GIFTS AND EVENTS");
    TR(392, 6, 0.4f, cDim, "%s", ilGname(ilGmask()));
    for (int i = 0; i != 8 && ilScr + i < ilN; i++) {
        int k = ilScr + i; const IlEnt *e = &t[ilList[k]]; float y = 30.0f + i * 25;
        if (e->a[0] == '#') {
            C2D_DrawRectSolid(2, y - 1, Z_ROW, 396, 22, cDark);
            TF(10, y + 2, 0.45f, 290, cGold, "%s", e->a + 1);
            if (e->b[0]) TRF(392, y + 3, 0.38f, 100, cDim, "%s", e->b);
            continue;
        }
        if (k == ilCur) C2D_DrawRectSolid(2, y - 1, Z_ROW, 396, 22, cCursor);
        TF(14, y + 2, 0.45f, 270, cText, "%s", e->a);
        if (e->b[0]) TRF(392, y + 3, 0.4f, 120, cGold, "%s", e->b);
    }
    if (!ilN) TC(200, 100, 0.45f, cDim, "Nothing here.");
    if (ilN > 8) C2D_DrawRectSolid(397, 30.0f + 200.0f * (float)ilScr / (float)ilN, Z_MARK, 3, 200.0f * 8.0f / (float)ilN, cDim);
}
static void ilDrawBottom(void) {
    int n; const IlEnt *t = ilTab(&n);
    if (ilN) {
        const IlEnt *e = &t[ilList[ilCur]];
        TF(12, 32, 0.5f, 296, cGold, "%s", e->a);
        if (e->b[0]) TF(12, 56, 0.4f, 296, cCyan, "%s", e->b);
        if (e->c[0]) wtWrap(12, 80, 296, 0.4f, cText, e->c);
    }
    TF(4, 214, 0.32f, 312, cDim, "up/down: choose   left/right: jump 8   X: game   B: back");
}
static void ilInput(u32 down, u32 rep) {
    if (rep & KEY_DOWN) { ilCur++; if (ilCur < ilN && ilIsHdr(ilList[ilCur])) ilCur++; }
    if (rep & KEY_UP) { ilCur--; if (ilCur > 0 && ilIsHdr(ilList[ilCur])) ilCur--; }
    if (rep & KEY_RIGHT) ilCur += 8;
    if (rep & KEY_LEFT) ilCur -= 8;
    if (down & KEY_X) { ilOver = ilGmask() == 1 ? 2 : 1; ilBuild(); ilCur = 0; ilScr = 0; }
    ilFix();
}
static const IlEnt ilGiftT[] = {
    { "#First partner and gifts", "", "", 3 },
    { "Turtwig, Chimchar or Piplup", "Lv 5", "Professor Rowan's suitcase at Lake Verity. Pick one as your first partner.", 3 },
    { "Eevee", "Lv 5", "Bebe in Hearthome City gives it to you once you have the National Dex.", 1 },
    { "Eevee", "Lv 20", "Bebe in Hearthome City. You do not need the National Dex in Platinum.", 2 },
    { "Happiny (Egg)", "Lv 1", "A Hiker at the west gate of Hearthome City gives you the Egg (Diamond and Pearl only).", 1 },
    { "Togepi (Egg)", "Lv 1", "Cynthia gives you the Egg after you first beat Jupiter.", 2 },
    { "Riolu (Egg)", "Lv 1", "Riley gives you the Egg after you get through Iron Island.", 3 },
    { "Porygon", "Lv 25", "A man in a house behind the Pokemon Center in Veilstone City.", 2 },
    { "#Caught as events", "", "", 3 },
    { "Drifloon", "Lv 22", "Valley Windworks, every Friday after you first beat Mars.", 1 },
    { "Drifloon", "Lv 15", "Valley Windworks, every Friday after you first beat Mars.", 2 },
    { "Rotom", "Lv 15", "Old Chateau, at night, once you have the National Dex.", 1 },
    { "Rotom", "Lv 20", "Old Chateau, at night. No National Dex needed in Platinum.", 2 },
    { "Spiritomb", "Lv 25", "Hallowed Tower, after you place the Odd Keystone and talk to 32 people in the Underground.", 3 },
    { "#Legendary Pokemon", "", "", 3 },
    { "Uxie, Mesprit, Azelf", "Lv 50", "Lake Acuity, Lake Verity and Lake Valor. In Diamond and Pearl after Team Galactic is beaten and you face Dialga or Palkia; in Platinum after Distortion World. Mesprit roams Sinnoh after you talk to it.", 3 },
    { "Dialga or Palkia", "Lv 47", "Spear Pillar: Dialga in Diamond, Palkia in Pearl, after you beat Cyrus.", 1 },
    { "Dialga or Palkia", "Lv 70", "Spear Pillar after you enter the Hall of Fame, talk to Cynthia's Grandmother and get the Adamant Orb (Dialga) or Lustrous Orb (Palkia).", 2 },
    { "Giratina", "Lv 70", "The last room of Turnback Cave, once you have the National Dex.", 1 },
    { "Giratina", "Lv 47", "Platinum: Origin Forme in Distortion World, or Altered Forme in Turnback Cave if you did not catch the Origin Forme.", 2 },
    { "Heatran", "Lv 70", "Stark Mountain, after Buck returns the Magma Stone.", 1 },
    { "Regigigas", "Lv 70", "Snowpoint Temple. Regirock, Regice and Registeel must be in your party and you need the National Dex.", 1 },
    { "Cresselia", "Lv 50", "Fullmoon Island, after the National Dex and the Lunar Wing quest from the sailor in Canalave City. It roams afterwards.", 1 },
};
static const IlEnt ilTutT[] = {
    { "#Route 228, house", "free", "", 3 },
    { "Frenzy Plant, Blast Burn, Hydro Cannon", "free", "Starter Pokemon only. Which of the three it teaches depends on your game: Frenzy Plant in Diamond, Pearl and Platinum, Blast Burn and Hydro Cannon in Platinum.", 3 },
    { "#Route 210, house up the stairs", "free", "", 3 },
    { "Draco Meteor", "free", "Dragon-type Pokemon with maximum happiness only.", 3 },
    { "#Platinum: Route 212, house", "", "A Hiker in the middle of the route.", 2 },
    { "Air Cutter", "4 Blue, 2 Red, 2 Green shards", "Platinum: Route 212, house. Each move costs 8 shards in total.", 2 },
    { "Dive", "4 Blue, 2 Red, 2 Yellow shards", "Platinum: Route 212, house. Each move costs 8 shards in total.", 2 },
    { "Fire Punch", "6 Blue, 2 Red shards", "Platinum: Route 212, house. Each move costs 8 shards in total.", 2 },
    { "Fury Cutter", "8 Blue shards", "Platinum: Route 212, house. Each move costs 8 shards in total.", 2 },
    { "Ice Punch", "6 Blue, 2 Red shards", "Platinum: Route 212, house. Each move costs 8 shards in total.", 2 },
    { "Icy Wind", "6 Blue, 2 Green shards", "Platinum: Route 212, house. Each move costs 8 shards in total.", 2 },
    { "Knock Off", "4 Blue, 4 Red shards", "Platinum: Route 212, house. Each move costs 8 shards in total.", 2 },
    { "Ominous Wind", "6 Blue, 2 Green shards", "Platinum: Route 212, house. Each move costs 8 shards in total.", 2 },
    { "Sucker Punch", "6 Blue, 2 Yellow shards", "Platinum: Route 212, house. Each move costs 8 shards in total.", 2 },
    { "Trick", "4 Blue, 4 Yellow shards", "Platinum: Route 212, house. Each move costs 8 shards in total.", 2 },
    { "Thunderpunch", "6 Blue, 2 Red shards", "Platinum: Route 212, house. Each move costs 8 shards in total.", 2 },
    { "Vacuum Wave", "4 Blue, 2 Red, 2 Green shards", "Platinum: Route 212, house. Each move costs 8 shards in total.", 2 },
    { "Zen Headbutt", "4 Blue, 4 Yellow shards", "Platinum: Route 212, house. Each move costs 8 shards in total.", 2 },
    { "#Platinum: Snowpoint City, house", "", "A Hiker in a house in the north east of the city.", 2 },
    { "Helping Hand", "2 Red, 4 Yellow, 2 Green shards", "Platinum: Snowpoint City, house. Each move costs 8 shards in total.", 2 },
    { "Last Resort", "8 Green shards", "Platinum: Snowpoint City, house. Each move costs 8 shards in total.", 2 },
    { "Magnet Rise", "2 Blue, 4 Yellow, 2 Green shards", "Platinum: Snowpoint City, house. Each move costs 8 shards in total.", 2 },
    { "Snore", "2 Red, 4 Yellow, 2 Green shards", "Platinum: Snowpoint City, house. Each move costs 8 shards in total.", 2 },
    { "Spite", "8 Yellow shards", "Platinum: Snowpoint City, house. Each move costs 8 shards in total.", 2 },
    { "Swift", "2 Red, 2 Yellow, 4 Green shards", "Platinum: Snowpoint City, house. Each move costs 8 shards in total.", 2 },
    { "Synthesis", "2 Yellow, 6 Green shards", "Platinum: Snowpoint City, house. Each move costs 8 shards in total.", 2 },
    { "Uproar", "6 Yellow, 2 Green shards", "Platinum: Snowpoint City, house. Each move costs 8 shards in total.", 2 },
    { "#Platinum: Survival Area, house", "", "A Hiker in a house on the upper level. Rock Climb the first wall on Route 226, then go west.", 2 },
    { "Ancientpower", "6 Red, 2 Green shards", "Platinum: Survival Area, house. Each move costs 8 shards in total.", 2 },
    { "Aqua Tail", "6 Red, 2 Green shards", "Platinum: Survival Area, house. Each move costs 8 shards in total.", 2 },
    { "Bounce", "4 Red, 2 Yellow, 2 Green shards", "Platinum: Survival Area, house. Each move costs 8 shards in total.", 2 },
    { "Earth Power", "6 Red, 2 Green shards", "Platinum: Survival Area, house. Each move costs 8 shards in total.", 2 },
    { "Endeavor", "4 Red, 4 Yellow shards", "Platinum: Survival Area, house. Each move costs 8 shards in total.", 2 },
    { "Gastro Acid", "4 Red, 2 Yellow, 2 Green shards", "Platinum: Survival Area, house. Each move costs 8 shards in total.", 2 },
    { "Gunk Shot", "2 Blue, 4 Red, 2 Green shards", "Platinum: Survival Area, house. Each move costs 8 shards in total.", 2 },
    { "Heat Wave", "2 Blue, 4 Red, 2 Green shards", "Platinum: Survival Area, house. Each move costs 8 shards in total.", 2 },
    { "Iron Defense", "2 Blue, 4 Red, 2 Yellow shards", "Platinum: Survival Area, house. Each move costs 8 shards in total.", 2 },
    { "Iron Head", "6 Red, 2 Yellow shards", "Platinum: Survival Area, house. Each move costs 8 shards in total.", 2 },
    { "Mud-Slap", "4 Blue, 4 Red shards", "Platinum: Survival Area, house. Each move costs 8 shards in total.", 2 },
    { "Outrage", "6 Red, 2 Yellow shards", "Platinum: Survival Area, house. Each move costs 8 shards in total.", 2 },
    { "Rollout", "2 Blue, 4 Red, 2 Green shards", "Platinum: Survival Area, house. Each move costs 8 shards in total.", 2 },
    { "Seed Bomb", "4 Red, 4 Green shards", "Platinum: Survival Area, house. Each move costs 8 shards in total.", 2 },
    { "Signal Beam", "2 Blue, 2 Red, 2 Yellow, 2 Green shards", "Platinum: Survival Area, house. Each move costs 8 shards in total.", 2 },
    { "Superpower", "8 Red shards", "Platinum: Survival Area, house. Each move costs 8 shards in total.", 2 },
    { "Twister", "6 Red, 2 Green shards", "Platinum: Survival Area, house. Each move costs 8 shards in total.", 2 },
};
static int ilAuto(void) { return sprPt ? 2 : 1; }
static const char *ilGname(int gm) { return gm == 2 ? "Platinum" : "Diamond / Pearl"; }
static const IlEnt *ilTab(int *n) { if (ilKind) { *n = (int)(sizeof ilTutT / sizeof ilTutT[0]); return ilTutT; } *n = (int)(sizeof ilGiftT / sizeof ilGiftT[0]); return ilGiftT; }
/* ---- Daily and weekly events (Platinum scripts); ticks reset each day (all-week events) or each week (single-day events) ---- */
typedef struct { const char *name, *where, *desc; unsigned char mask; } DyEv;
#define DY_ALL 0x7F
static const DyEv dyEv[] = {
    { "Berry: Route 208 house", "Route 208, house of the Berry Master", "Talk to the Berry Master's wife once a day for a random berry (Cheri to Tamato).", DY_ALL },
    { "Berry: Floaroma flower shop", "Floaroma Town, Flower Shop", "A random berry each day: Cheri, Chesto, Pecha, Rawst or Aspear.", DY_ALL },
    { "Berry: Pastoria SW house", "Pastoria City, southwest house", "A random type-resist berry (Occa and friends) each day.", DY_ALL },
    { "Route 221 house: level of the day", "Route 221, house", "Show a Pokemon of the level the owner asks for. Rewards come in turn: Black Belt, Expert Belt, Focus Sash.", DY_ALL },
    { "Great Ball: Celestic Pokemon Center", "Celestic Town, Pokemon Center", "Talk to the person in the Pokemon Center for a free Great Ball each day.", DY_ALL },
    { "Random shard: Great Marsh", "Great Marsh, area 6 lookout house", "A Red, Blue, Yellow or Green Shard each day.", DY_ALL },
    { "Massage: Veilstone SW house", "Veilstone City, southwest house", "A free massage raises a Pokemon's friendship. Once a day.", DY_ALL },
    { "Spa treatment: Ribbon Syndicate", "Resort Area, Ribbon Syndicate 2F", "One spa treatment a day raises your party's friendship.", DY_ALL },
    { "Pokemon News Press assignment", "Solaceon Town, Pokemon News Press", "Do the day's request for a prize, such as a Poke Ball type or a Heart Scale.", DY_ALL },
    { "Lucky Number lottery", "Jubilife TV, 1F", "Check the Lucky Number once a day. Matching digits win Ultra Ball, PP Up, Exp. Share, Max Revive or Master Ball.", DY_ALL },
    { "Trophy Garden Pokemon", "Pokemon Mansion office (Route 212), Mr. Backlot", "After the National Dex, Mr. Backlot adds a Pokemon to the Trophy Garden each day.", DY_ALL },
    { "Rotom: Old Chateau TV", "Old Chateau, back middle west room", "The TV can be battled once a day (Rotom, after the Old Chateau events).", DY_ALL },
    { "Daily Pokemon Center trainers", "Snowpoint, Fight Area, Hearthome, Eterna, Resort Area, Pastoria", "Grace, Tevin and Kinsey, Lee, Roxy and Oli, Ariel and Arturo can each be battled once a day.", DY_ALL },
    { "Backdrop: Global Terminal", "Global Terminal 1F, needs a Fashion Case", "Pick up a free Pokemon Contest backdrop once a day.", DY_ALL },
    { "Julia: Smile Ribbon", "Sunyshore City, northeast house", "Julia gives a Ribbon to your lead Pokemon for the day's story. Sunday's is the Smile Ribbon.", 1 << 0 },
    { "Julia: Alert Ribbon", "Sunyshore City, northeast house", "Monday's story gives the Alert Ribbon to your lead Pokemon.", 1 << 1 },
    { "Julia: Shock Ribbon", "Sunyshore City, northeast house", "Tuesday's story gives the Shock Ribbon to your lead Pokemon.", 1 << 2 },
    { "Julia: Downcast Ribbon", "Sunyshore City, northeast house", "Wednesday's story gives the Downcast Ribbon to your lead Pokemon.", 1 << 3 },
    { "Julia: Careless Ribbon", "Sunyshore City, northeast house", "Thursday's story gives the Careless Ribbon to your lead Pokemon.", 1 << 4 },
    { "Julia: Relax Ribbon", "Sunyshore City, northeast house", "Friday's story gives the Relax Ribbon to your lead Pokemon.", 1 << 5 },
    { "Julia: Snooze Ribbon", "Sunyshore City, northeast house", "Saturday's story gives the Snooze Ribbon to your lead Pokemon.", 1 << 6 },
    { "Drifloon at Valley Windworks", "Valley Windworks, outside", "Fridays only, once the Windworks story is done: a Drifloon waits outside to be battled.", 1 << 5 },
    { "Rival battle: Survival Area", "Survival Area, your rival", "On Saturdays and Sundays your rival battles you in the Survival Area.", (1 << 0) | (1 << 6) },
};
#define DY_N ((int)(sizeof dyEv / sizeof dyEv[0]))
static const char *const dyDay[7] = { "Sunday", "Monday", "Tuesday", "Wednesday", "Thursday", "Friday", "Saturday" };
static unsigned char dyTick[DY_N];
static int dyTab = 0, dyCur = 0, dyScr = 0, dyList[DY_N], dyN = 0, dyWday = 0;
static long dyDayKey = 0, dyWeekKey = 0;
#define DY_FILE SAVE_DIR "/daily.cfg"
static void dyNow(void) {
    time_t t = time(NULL); struct tm *lt = localtime(&t);
    if (!lt) { dyWday = 0; dyDayKey = 0; dyWeekKey = 0; return; }
    dyWday = lt->tm_wday; dyDayKey = (long)(lt->tm_year + 1900) * 400 + lt->tm_yday; dyWeekKey = dyDayKey - lt->tm_wday;
}
static void dySave(void) {
    mkdir(SAVE_ROOT "/3ds", 0777); mkdir(SAVE_DIR, 0777);
    FILE *f = fopen(DY_FILE, "wb");
    if (!f) return;
    fprintf(f, "%ld %ld\n", dyDayKey, dyWeekKey);
    for (int i = 0; i != DY_N; i++) fputc(dyTick[i] ? '1' : '0', f);
    fclose(f);
}
static void dyBuild(void) {
    dyN = 0;
    for (int i = 0; i != DY_N; i++) {
        int all = dyEv[i].mask == DY_ALL;
        if (dyTab == 0 ? (dyEv[i].mask >> dyWday) & 1 : !all) dyList[dyN++] = i;
    }
    if (dyCur >= dyN) dyCur = dyN - 1;
    if (dyCur < 0) dyCur = 0;
    if (dyCur < dyScr) dyScr = dyCur;
    if (dyCur >= dyScr + 8) dyScr = dyCur - 7;
    if (dyScr < 0) dyScr = 0;
}
static int dyDet = 0, dyMenu = 1;
static void dyLoad(void) {
    dyDet = 0; dyMenu = 1;
    memset(dyTick, 0, sizeof dyTick);
    dyNow();
    FILE *f = fopen(DY_FILE, "rb");
    if (f) {
        long d = 0, w = 0; char b[DY_N + 8];
        if (fscanf(f, "%ld %ld", &d, &w) == 2 && fgetc(f) == '\n') {
            size_t n = fread(b, 1, sizeof b, f);
            for (size_t i = 0; i < n && i < (size_t)DY_N; i++) {
                int all = dyEv[i].mask == DY_ALL;
                if (b[i] == '1' && (all ? d == dyDayKey : w == dyWeekKey)) dyTick[i] = 1;
            }
        }
        fclose(f);
    }
    dyTab = 0; dyCur = dyScr = 0; dyBuild();
}
static void drawDailyTop(void) {
    if (dyDet && dyN) {
        const DyEv *e = &dyEv[dyList[dyCur]];
        T(8, 1, 0.6f, cText, "%s", dyTab == 0 ? "TODAY" : "THIS WEEK");
        TF(12, 36, 0.55f, 376, cGold, "%s", e->name);
        TF(12, 64, 0.42f, 376, cCyan, "%s", e->where);
        wtWrap(12, 94, 376, 0.45f, cText, e->desc);
        TF(12, 190, 0.45f, 376, dyTick[dyList[dyCur]] ? cGC : cDim, "%s", dyTick[dyList[dyCur]] ? "[x] Done" : "[ ] Not done yet");
        return;
    }
    T(8, 1, 0.6f, cText, "%s", dyTab == 0 ? "TODAY" : "THIS WEEK");
    TR(392, 6, 0.4f, cDim, "%s", dyDay[dyWday]);
    for (int i = 0; i != 8 && dyScr + i < dyN; i++) {
        int k = dyScr + i, e = dyList[k]; float y = 30.0f + i * 25;
        if (k == dyCur && !dyMenu) C2D_DrawRectSolid(2, y - 2, Z_ROW, 396, 24, cCursor);
        TF(10, y, 0.5f, 330, dyTick[e] ? cGC : cText, "%s", dyEv[e].name);
        if (dyTab == 1) {
            int m = dyEv[e].mask, d = 0; while (!((m >> d) & 1)) d++;
            TRF(350, y, 0.4f, 70, cDim, "%s", dyDay[d]);
        }
        TRF(392, y, 0.45f, 40, dyTick[e] ? cGC : cDim, "%s", dyTick[e] ? "[x]" : "[ ]");
    }
    if (!dyN) TC(200, 100, 0.45f, cDim, "Nothing here.");
}
static int dyLeft(int tab) { int n = 0, t = 0; for (int i = 0; i != DY_N; i++) { int all = dyEv[i].mask == DY_ALL; if (tab == 0 ? (dyEv[i].mask >> dyWday) & 1 : !all) { n++; t += dyTick[i]; } } return n - t; }
static void drawDailyBottom(void) {
    if (dyMenu) {
        C2D_DrawRectSolid(0, 27, Z_ROW, 320, 17, cDark);
        TF(8, 29, 0.4f, 300, cGold, "Events");
        static const char *const nm[2] = { "Today", "This week" };
        for (int r = 0; r != 2; r++) {
            float y = 46.0f + (float)r * 18.5f;
            C2D_DrawRectSolid(2, y, Z_ROW, 316, 17, r == dyTab ? cCursor : ((r & 1) ? cRow : cPanel));
            TF(16, y + 2, 0.4f, 200, r == dyTab ? cText : cDim, "%s", nm[r]);
            TRF(312, y + 2, 0.36f, 90, dyLeft(r) ? cGold : cGC, "%d to do", dyLeft(r));
        }
        TF(4, 214, 0.32f, 312, cDim, "up/down: page   A: read   B: back");
        TF(4, 226, 0.32f, 312, cDim, dyTab == 0 ? "Ticks clear every day" : "Ticks clear every week");
        return;
    }
    if (dyN) {
        const DyEv *e = &dyEv[dyList[dyCur]];
        TF(12, 32, 0.5f, 296, cGold, "%s", e->name);
        TF(12, 56, 0.38f, 296, cCyan, "%s", e->where);
        wtWrap(12, 80, 296, 0.4f, cText, e->desc);
    }
    TC(160, 176, 0.34f, cDim, dyTab == 0 ? "Ticks clear every day" : "Ticks clear every week");
    TC(160, 190, 0.34f, cDim, dyDet ? "Y: tick or untick" : "A: details   Y: tick");
    TC(160, 206, 0.34f, cDim, "B: back to the list of pages");
}
static void dailyInput(u32 down, u32 rep) {
    if (dyMenu) {
        if (down & KEY_B) { tlSub = 0; return; }
        if (rep & (KEY_UP | KEY_DOWN)) { dyTab = !dyTab; dyCur = dyScr = 0; dyBuild(); }
        if (down & KEY_A) dyMenu = 0;
        if (down & KEY_TOUCH) { touchPosition t; hidTouchRead(&t); if (t.py >= 46 && t.py < 46 + 2 * 18.5f) { int r = (int)((t.py - 46) / 18.5f); if (r == dyTab) dyMenu = 0; else { dyTab = r; dyCur = dyScr = 0; dyBuild(); } } }
        return;
    }
    if (dyDet) {
        if (down & KEY_B) dyDet = 0;
        if ((down & KEY_Y) && dyN) { int e = dyList[dyCur]; dyTick[e] = !dyTick[e]; dySave(); }
        return;
    }
    if (down & KEY_B) { dyMenu = 1; return; }
    if (rep & KEY_DOWN) dyCur++;
    if (rep & KEY_UP) dyCur--;
    dyBuild();
    if ((down & KEY_Y) && dyN) { int e = dyList[dyCur]; dyTick[e] = !dyTick[e]; dySave(); }
    if ((down & KEY_A) && dyN) dyDet = 1;
}
/* ---- Moves and abilities reference (romfs:/moves.bin, built from the Platinum move and ability data) ---- */
static unsigned char *mvBin = NULL;
static int mvNM = 0, mvNA = 0, mvTab = 0, mvCur = 1, mvScr = 0;
static unsigned long mvPool = 0;
static const char *const mvType[18] = { "Normal", "Fighting", "Flying", "Poison", "Ground", "Rock", "Bug", "Ghost", "Steel", "Fire", "Water", "Grass", "Electric", "Psychic", "Ice", "Dragon", "Dark", "???" };
static const char *const mvClass[3] = { "Physical", "Special", "Status" };
static int mvLoad(void) {
    if (mvBin) return 1;
    FILE *f = fopen("romfs:/moves.bin", "rb");
    if (!f) { snprintf(ioMsg, sizeof ioMsg, "moves.bin: cannot open, err %d", errno); return 0; }
    fseek(f, 0, SEEK_END); long n = ftell(f); fseek(f, 0, SEEK_SET);
    unsigned char *b = (unsigned char *)malloc((size_t)n + 1);
    size_t got = b ? fread(b, 1, (size_t)n, f) : 0;
    if (!b || got != (size_t)n || n < 16 || memcmp(b, "MVD1", 4) != 0) { ioDiag("moves.bin", n, b, got); fclose(f); free(b); return 0; }
    fclose(f);
    b[n] = 0;
    mvNM = rd16(b + 4); mvNA = rd16(b + 6); mvPool = rd32(b + 8);
    if (mvNM > NMOVE + 1 || mvNA > NABIL + 1 || 16 + 12UL * mvNM + 4UL * mvNA > mvPool || mvPool > (unsigned long)n) { free(b); return 0; }
    mvBin = b;
    return 1;
}
static int mvCount(void) { return mvTab == 0 ? mvNM - 1 : mvNA - 1; }
static const char *mvPoolStr(unsigned long o) { return (const char *)mvBin + mvPool + o; }
static const char *mvNameAt(int i) { return mvTab == 0 ? moveNames[i] : abilityNames[i]; }
static void mvFix(void) {
    int n = mvCount();
    if (mvCur < 1) mvCur = 1;
    if (mvCur > n) mvCur = n;
    if (mvCur - 1 < mvScr) mvScr = mvCur - 1;
    if (mvCur - 1 >= mvScr + 8) mvScr = mvCur - 8;
    if (mvScr < 0) mvScr = 0;
}
static void drawMvTop(void) {
    T(8, 1, 0.6f, cText, "%s", mvTab == 0 ? "MOVES" : "ABILITIES");
    if (!mvBin) { TF(8, 110, 0.36f, 304, cDim, "%s", ioMsg[0] ? ioMsg : "moves.bin is missing from this build."); return; }
    TR(392, 6, 0.4f, cDim, "%d / %d", mvCur, mvCount());
    for (int i = 0; i != 8 && mvScr + i < mvCount(); i++) {
        int id = mvScr + i + 1; float y = 30.0f + i * 25;
        if (id == mvCur) C2D_DrawRectSolid(2, y - 2, Z_ROW, 396, 24, cCursor);
        TF(10, y, 0.5f, 220, cText, "%s", mvNameAt(id));
        if (mvTab == 0) {
            const unsigned char *r = mvBin + 16 + 12 * id;
            TRF(392, y, 0.4f, 160, cDim, "%s  %d PP", mvType[r[0] < 18 ? r[0] : 17], r[4]);
        }
    }
}
static void drawMvBottom(void) {
    if (!mvBin) return;
    TF(12, 30, 0.55f, 296, cGold, "%s", mvNameAt(mvCur));
    if (mvTab == 0) {
        const unsigned char *r = mvBin + 16 + 12 * mvCur;
        char pw[16], ac[16];
        if (r[2]) snprintf(pw, sizeof pw, "%d", r[2]); else snprintf(pw, sizeof pw, "--");
        if (r[3]) snprintf(ac, sizeof ac, "%d", r[3]); else snprintf(ac, sizeof ac, "--");
        TF(12, 56, 0.42f, 296, cCyan, "%s   %s", mvType[r[0] < 18 ? r[0] : 17], mvClass[r[1] < 3 ? r[1] : 2]);
        TF(12, 76, 0.42f, 296, cText, "Power %s   Accuracy %s   PP %d", pw, ac, r[4]);
        if ((signed char)r[5]) TF(12, 94, 0.4f, 296, cText, "Priority %+d", (int)(signed char)r[5]);
        wtWrap(12, 114, 296, 0.4f, cText, mvPoolStr(rd32(r + 8)));
    } else {
        wtWrap(12, 60, 296, 0.44f, cText, mvPoolStr(rd32(mvBin + 16 + 12UL * mvNM + 4 * mvCur)));
    }
    TC(160, 190, 0.34f, cDim, "up/down: 1   left/right: 10   Y: next letter");
    TC(160, 206, 0.34f, cDim, "X: moves / abilities   B: back");
}
static void mvInput(u32 down, u32 rep) {
    if (down & KEY_B) { tlSub = 0; return; }
    if (!mvBin) return;
    if (down & KEY_X) { mvTab = !mvTab; mvCur = 1; mvScr = 0; }
    if (rep & KEY_DOWN) mvCur++;
    if (rep & KEY_UP) mvCur--;
    if (rep & KEY_RIGHT) mvCur += 10;
    if (rep & KEY_LEFT) mvCur -= 10;
    if (down & KEY_Y) {
        int n = mvCount(), c = mvNameAt(mvCur)[0];
        int k = mvCur + 1;
        while (k <= n && mvNameAt(k)[0] == c) k++;
        mvCur = k <= n ? k : 1;
    }
    mvFix();
}

/* ===================================================================
   Pokemon cries: romfs:/cries.bin holds one 8 bit wave per species (the game's own cries,
   built from Platinum's sound data). A cry plays when a Pokemon is highlighted in the Pokedex
   or the cry explorer (Companion tools). The ndsp sound service starts the first time one plays.
   =================================================================== */
#include "sdseq.h"
#define CRY_FILE "romfs:/cries.bin"
#define CRY_CFG SAVE_DIR "/cry.cfg"
typedef struct { u16 sp, rate; u32 off, len; } CryEnt;
static CryEnt cryEnt[520];
static int sfxVol = 4, musVol = 6, cryOn = 1, cryVol = 7, cryN = 0, cryWant = 0, cryLast = 0, cryReady = 0, cryAlt = 0, cryNdsp = 0;
static FILE *cryF = NULL;
static s16 *cryBuf[2] = { NULL, NULL };
static ndspWaveBuf cryWb[2];
static u32 cryMax = 0;
static int menuSong = -1;
static void cryLoadCfg(void) {
    FILE *f = fopen(CRY_CFG, "rb");
    cryOn = 1; cryVol = 7; musVol = 6; sfxVol = 4; menuSong = -1;
    if (!f) return;
    int c = fgetc(f), v = fgetc(f), m = fgetc(f), sv = fgetc(f), th = fgetc(f), bt = fgetc(f);
    if (c == '0') cryOn = 0;
    if (v >= '0' && v <= '9') cryVol = v - '0'; else if (v == 'A') cryVol = 10;
    if (m >= '0' && m <= '9') musVol = m - '0'; else if (m == 'A') musVol = 10;
    if (sv >= '0' && sv <= '9') sfxVol = sv - '0'; else if (sv == 'A') sfxVol = 10;
    if (th >= '0' && th <= '4') theme = th - '0';
    if (bt == '1') bigText = 1; else if (bt == '2') bigText = 2;
    { int ml = fgetc(f), mh = fgetc(f); menuSong = (ml >= 0 && mh >= 0 && (ml | mh)) ? ((mh << 8) | ml) - 1 : -1; if (menuSong > 1000) menuSong = -1; }
    fclose(f);
}
static void crySaveCfg(void) {
    mkdir(SAVE_ROOT "/3ds", 0777); mkdir(SAVE_DIR, 0777);
    FILE *f = fopen(CRY_CFG, "wb");
    if (f) { fputc(cryOn ? '1' : '0', f); fputc(cryVol >= 10 ? 'A' : '0' + cryVol, f); fputc(musVol >= 10 ? 'A' : '0' + musVol, f); fputc(sfxVol >= 10 ? 'A' : '0' + sfxVol, f); fputc('0' + theme, f); fputc('0' + bigText, f); fputc((menuSong + 1) & 255, f); fputc(((menuSong + 1) >> 8) & 255, f); fclose(f); }
}
static void cryMix(void) {
    float mix[12] = { 0 }; mix[0] = mix[1] = fminf(1.0f, cryVol * 0.1f);
    ndspChnSetMix(3, mix);
}
static int ndspUp(void) {
    if (cryNdsp) return 1;
    if (R_FAILED(ndspInit())) return 0;
    ndspSetOutputMode(NDSP_OUTPUT_STEREO);
    cryNdsp = 1;
    return 1;
}

/* ---------- button sounds: short synthesized blips on ndsp channel 0 (silent without the DSP firmware dump) ---------- */
#define SND_RATE 22050
enum { SND_MOVE, SND_OK, SND_BACK, NUM_SND };
static const float sndFreq[NUM_SND] = { 1250.0f, 1700.0f, 850.0f };
static const float sndLen[NUM_SND]  = { 0.022f,  0.040f,  0.040f };
static int sndOk = 0, sndStart[NUM_SND], sndCount[NUM_SND];
static s16 *sndData = NULL;
static ndspWaveBuf sndWave;
static void sndGen(void) {
    int total = sndStart[NUM_SND - 1] + sndCount[NUM_SND - 1];
    float x = (float)sfxVol / 10.0f, amp = 0.5f * x * x;
    for (int i = 0; i != NUM_SND; i++) {
        int n = sndCount[i];
        for (int j = 0; j != n; j++) {
            float t = (float)j / (float)n, env = (1.0f - t) * (1.0f - t);
            if (j < 30) env *= (float)j / 30.0f;
            float v = sinf(6.2831853f * sndFreq[i] * (float)j / SND_RATE) * env * amp;
            sndData[sndStart[i] + j] = (s16)(v * 32767.0f);
        }
    }
    DSP_FlushDataCache(sndData, (u32)total * sizeof(s16));
}
static void soundInit(void) {
    if (!ndspUp()) return;
    int total = 0;
    for (int i = 0; i != NUM_SND; i++) { sndStart[i] = total; sndCount[i] = (int)(SND_RATE * sndLen[i]); total += sndCount[i]; }
    sndData = (s16 *)linearAlloc((size_t)total * sizeof(s16));
    if (!sndData) return;
    sndGen();
    ndspChnSetInterp(0, NDSP_INTERP_LINEAR);
    ndspChnSetRate(0, SND_RATE);
    ndspChnSetFormat(0, NDSP_FORMAT_MONO_PCM16);
    float mix[12] = { 0 }; mix[0] = mix[1] = 1.0f;
    ndspChnSetMix(0, mix);
    memset(&sndWave, 0, sizeof(sndWave));
    sndOk = 1;
}
static void playSound(int which) {
    if (!sndOk || sfxVol == 0) return;
    ndspChnWaveBufClear(0);
    memset(&sndWave, 0, sizeof(sndWave));
    sndWave.data_vaddr = sndData + sndStart[which];
    sndWave.nsamples = (u32)sndCount[which];
    sndWave.looping = false;
    ndspChnWaveBufAdd(0, &sndWave);
}
static int cryInit(void) {
    if (cryReady) return cryReady > 0;
    cryReady = -1;
    cryF = fopen(CRY_FILE, "rb");
    if (!cryF) return 0;
    unsigned char h[8];
    if (fread(h, 1, 8, cryF) != 8 || memcmp(h, "PWC1", 4)) { fclose(cryF); cryF = NULL; return 0; }
    int n = h[4] | (h[5] << 8);
    if (n < 1 || n > 520) { fclose(cryF); cryF = NULL; return 0; }
    for (int i = 0; i != n; i++) {
        unsigned char e[12];
        if (fread(e, 1, 12, cryF) != 12) { fclose(cryF); cryF = NULL; return 0; }
        cryEnt[i].sp = (u16)(e[0] | (e[1] << 8)); cryEnt[i].rate = (u16)(e[2] | (e[3] << 8));
        cryEnt[i].off = (u32)(e[4] | (e[5] << 8) | (e[6] << 16) | ((u32)e[7] << 24));
        cryEnt[i].len = (u32)(e[8] | (e[9] << 8) | (e[10] << 16) | ((u32)e[11] << 24));
        if (cryEnt[i].len > cryMax) cryMax = cryEnt[i].len;
    }
    cryN = n;
    if (cryMax == 0 || cryMax > 200000) { fclose(cryF); cryF = NULL; return 0; }
    if (!ndspUp()) { fclose(cryF); cryF = NULL; return 0; }
    for (int b = 0; b != 2; b++) {
        cryBuf[b] = (s16 *)linearAlloc((size_t)cryMax * 2);
        if (!cryBuf[b]) { fclose(cryF); cryF = NULL; return 0; }
    }
    ndspChnReset(3);
    ndspChnSetInterp(3, NDSP_INTERP_LINEAR);
    ndspChnSetFormat(3, NDSP_FORMAT_MONO_PCM16);
    cryMix();
    memset(cryWb, 0, sizeof(cryWb));
    cryReady = 1;
    return 1;
}
static int cryHas(int sp) {
    if (!cryInit()) return 0;
    for (int i = 0; i != cryN; i++) if (cryEnt[i].sp == sp) return 1;
    return 0;
}
static void cryPlay(int sp) {
    if (!cryInit()) return;
    int k = -1;
    for (int i = 0; i != cryN; i++) if (cryEnt[i].sp == sp) { k = i; break; }
    if (k < 0) return;
    int b = cryAlt; cryAlt ^= 1;
    u32 len = cryEnt[k].len;
    s16 *dst = cryBuf[b];
    unsigned char tmp[4096];
    if (fseek(cryF, (long)cryEnt[k].off, SEEK_SET) != 0) return;
    u32 done = 0;
    while (done < len) {
        u32 n = len - done < sizeof(tmp) ? len - done : (u32)sizeof(tmp);
        if (fread(tmp, 1, n, cryF) != n) return;
        for (u32 i = 0; i != n; i++) dst[done + i] = (s16)((signed char)tmp[i] * 256);
        done += n;
    }
    DSP_FlushDataCache(dst, len * 2);
    ndspChnWaveBufClear(3);
    cryMix();
    ndspChnSetRate(3, (float)cryEnt[k].rate);
    memset(&cryWb[b], 0, sizeof(ndspWaveBuf));
    cryWb[b].data_vaddr = dst; cryWb[b].nsamples = len; cryWb[b].looping = false;
    ndspChnWaveBufAdd(3, &cryWb[b]);
}
static void cryHi(int sp) { if (sp > 0 && cryOn) cryWant = sp; }
static void cryFrame(void) {
    if (cryWant != cryLast) { cryLast = cryWant; if (cryWant) cryPlay(cryWant); }
    cryWant = 0;
}
static void cryExit(void) {
    if (cryReady > 0) {
        ndspChnWaveBufClear(3);
        for (int b = 0; b != 2; b++) if (cryBuf[b]) { linearFree(cryBuf[b]); cryBuf[b] = NULL; }
    }
    if (sndData) { ndspChnWaveBufClear(0); linearFree(sndData); sndData = NULL; sndOk = 0; }
    if (cryNdsp) { ndspExit(); cryNdsp = 0; }
    if (cryF) { fclose(cryF); cryF = NULL; }
    cryReady = 0;
}
static int crCur = 1, crScr = 0;
static void crFix(void) {
    if (crCur < 1) crCur = 1;
    if (crCur > 493) crCur = 493;
    if (crCur - 1 < crScr) crScr = crCur - 1;
    if (crCur - 1 >= crScr + 8) crScr = crCur - 8;
    if (crScr < 0) crScr = 0;
}
static void drawCryTop(void) {
    T(8, 1, 0.6f, cText, "POKEMON CRIES");
    TR(392, 6, 0.4f, cDim, "%d / 493", crCur);
    for (int i = 0; i != 8 && crScr + i < 493; i++) {
        int id = crScr + i + 1; float y = 30.0f + i * 25;
        if (id == crCur) C2D_DrawRectSolid(2, y - 2, Z_ROW, 396, 24, cCursor);
        TF(10, y, 0.5f, 300, cText, "#%03d  %s", id, dexNameOf(id));
    }
}
static void drawCryBottom(void) {
    TC(160, 40, 0.6f, cGold, "%s", dexNameOf(crCur));
    TC(160, 66, 0.42f, cText, "#%03d", crCur);
    if (!cryHas(crCur)) TC(160, 100, 0.42f, cDim, "%s", cryF ? "No cry stored for this Pokemon." : "cries.bin is missing from this build.");
    else TC(160, 100, 0.42f, cGreen, "Playing the cry");
    TC(160, 130, 0.42f, cText, "Auto-play in Pokedex: %s", cryOn ? "ON" : "OFF");
    TC(160, 150, 0.42f, cText, "Volume: %d / 10", cryVol);
    TC(160, 184, 0.34f, cDim, "A: play again   X: auto-play on/off   Y: volume");
    TC(160, 200, 0.34f, cDim, "up/down: 1   left/right: 10   B: back");
}
static void cryInput(u32 down, u32 rep) {
    if (down & KEY_B) { tlSub = 0; return; }
    int old = crCur;
    if (rep & KEY_DOWN) crCur++;
    if (rep & KEY_UP) crCur--;
    if (rep & KEY_RIGHT) crCur += 10;
    if (rep & KEY_LEFT) crCur -= 10;
    crFix();
    if (down & KEY_X) { cryOn = !cryOn; crySaveCfg(); }
    if (down & KEY_Y) { cryVol = (cryVol + 1) % 11; crySaveCfg(); cryLast = 0; cryWant = crCur; }
    if (crCur != old || (down & KEY_A)) { cryLast = 0; cryWant = crCur; }
}

/* ===================================================================
   MUSIC EXPLORER: plays the game's own sequenced music (Platinum SDAT data converted by
   shared/tools/mkpack_pt.py into romfs:/music.bin) through a small DS sound engine (sdseq.h).
   Mixing runs in its own thread and feeds ndsp channel 2.
   =================================================================== */
#define MUS_FILE "romfs:/music.bin"
#define MUS_FR 1024
#define MUS_NB 4
#define MUS_MAXL 1000
#define MUS_NCAT 6
static sd_pack mPk;
static sd_player *mPl = NULL;
static u8 *mBin = NULL;
static s16 *mBuf = NULL;
static ndspWaveBuf mWb[MUS_NB];
static Thread mThr = NULL;
static LightLock musLock;
static volatile int musRun = 0, musReq = -2, musEnded = 0, musPaused = 0;
static int musOk = 0, musCat = 0, musSel = 0, musScr = 0, musCur = -1, musAuto = 0;
static int musList[MUS_MAXL], nMusList = 0;
static char musMsg[160] = "";
static const char *const musCatName[MUS_NCAT] = { "All", "Songs", "Battle", "Jingles", "Alt", "Effects" };
static void musMix(void) {
    float mix[12] = { 0 }; mix[0] = mix[1] = fminf(1.0f, musVol * 0.18f);
    ndspChnSetMix(2, mix);
}
static void musBuildList(void) {
    nMusList = 0;
    for (int i = 0; i != mPk.nSong && nMusList < MUS_MAXL; i++) {
        int c = sd_songCat(&mPk, i);
        if (musCat == 0 ? c != 4 : c == musCat - 1) musList[nMusList++] = i;
    }
    if (musSel >= nMusList) musSel = nMusList ? nMusList - 1 : 0;
    if (musSel < 0) musSel = 0;
}
static void musService(void) {
    if (!musOk) return;
    LightLock_Lock(&musLock);
    if (musReq != -2) {
        int r = musReq; musReq = -2;
        ndspChnWaveBufClear(2);
        for (int i = 0; i != MUS_NB; i++) { memset(&mWb[i], 0, sizeof(ndspWaveBuf)); mWb[i].data_vaddr = mBuf + i * MUS_FR * 2; mWb[i].nsamples = MUS_FR; mWb[i].status = NDSP_WBUF_FREE; }
        if (r >= 0) { sd_start(mPl, &mPk, r); musEnded = 0; musPaused = 0; }
        else { sd_stop(mPl); musEnded = 0; }
    }
    if (mPl->playing || (mPl->cPos < mPl->cN)) {
        for (int i = 0; i != MUS_NB; i++) {
            if (mWb[i].status == NDSP_WBUF_QUEUED || mWb[i].status == NDSP_WBUF_PLAYING) continue;
            if (musPaused || musEnded) break;
            s16 *dst = mBuf + i * MUS_FR * 2;
            if (!sd_render(mPl, dst, MUS_FR)) musEnded = 1;
            DSP_FlushDataCache(dst, MUS_FR * 4);
            mWb[i].nsamples = MUS_FR; mWb[i].looping = false;
            ndspChnWaveBufAdd(2, &mWb[i]);
            break;
        }
    }
    LightLock_Unlock(&musLock);
}
static void musThread(void *arg) {
    (void)arg;
    while (musRun) { musService(); svcSleepThread(3000000LL); }
}
static void musPlay(int song) { LightLock_Lock(&musLock); musReq = song; musCur = song; LightLock_Unlock(&musLock); if (!mThr) musService(); }
static void musStopSong(void) { LightLock_Lock(&musLock); musReq = -1; musCur = -1; LightLock_Unlock(&musLock); if (!mThr) musService(); }
static void musOpenScreen(void) {
    musMsg[0] = 0;
    if (musOk) return;
    if (!ndspUp()) { snprintf(musMsg, sizeof musMsg, "No sound: needs the DSP firmware dump (DSP1)"); return; }
    FILE *f = fopen(MUS_FILE, "rb");
    if (!f) { snprintf(musMsg, sizeof musMsg, "music.bin is missing from this build"); return; }
    fseek(f, 0, SEEK_END); long sz = ftell(f); fseek(f, 0, SEEK_SET);
    mBin = (u8 *)malloc((size_t)sz);
    size_t got = mBin ? fread(mBin, 1, (size_t)sz, f) : 0;
    if (!mBin || got != (size_t)sz) { ioDiag("music.bin", sz, mBin, got); fclose(f); free(mBin); mBin = NULL; snprintf(musMsg, sizeof musMsg, "%s", ioMsg); return; }
    fclose(f);
    if (!sd_open(&mPk, mBin, (size_t)sz)) { ioDiag("music.bin", sz, mBin, got); free(mBin); mBin = NULL; snprintf(musMsg, sizeof musMsg, "%s", ioMsg); return; }
    mPl = (sd_player *)calloc(1, sizeof(sd_player));
    mBuf = (s16 *)linearAlloc((size_t)MUS_NB * MUS_FR * 4);
    if (!mPl || !mBuf) { free(mPl); mPl = NULL; if (mBuf) linearFree(mBuf); mBuf = NULL; free(mBin); mBin = NULL; snprintf(musMsg, sizeof musMsg, "Out of memory"); return; }
    LightLock_Init(&musLock);
    ndspChnReset(2);
    ndspChnSetInterp(2, NDSP_INTERP_LINEAR);
    ndspChnSetRate(2, (float)SD_RATE);
    ndspChnSetFormat(2, NDSP_FORMAT_STEREO_PCM16);
    musMix();
    for (int i = 0; i != MUS_NB; i++) { memset(&mWb[i], 0, sizeof(ndspWaveBuf)); mWb[i].data_vaddr = mBuf + i * MUS_FR * 2; mWb[i].nsamples = MUS_FR; }
    musOk = 1; musReq = -2; musEnded = 0; musPaused = 0; musCur = -1;
    musBuildList();
    musRun = 1;
    APT_SetAppCpuTimeLimit(30);
    s32 prio = 0x30; svcGetThreadPriority(&prio, CUR_THREAD_HANDLE);
    if (prio > 0x19) prio--;
    mThr = threadCreate(musThread, NULL, 32 * 1024, prio, 1, false);
    if (!mThr) mThr = threadCreate(musThread, NULL, 32 * 1024, prio, -1, false);
}
static void musCloseScreen(void) {
    if (!musOk) return;
    musRun = 0;
    if (mThr) { threadJoin(mThr, U64_MAX); threadFree(mThr); mThr = NULL; }
    ndspChnWaveBufClear(2);
    if (mPl) { sd_stop(mPl); free(mPl->bufL); free(mPl->bufR); free(mPl); mPl = NULL; }
    if (mBuf) { linearFree(mBuf); mBuf = NULL; }
    free(mBin); mBin = NULL;
    musOk = 0; musCur = -1; musReq = -2;
}
static void musAdvance(void) {
    if (!musOk || nMusList == 0) return;
    musSel = (musSel + 1) % nMusList;
    musPlay(musList[musSel]);
}
static void drawMusTop(void) {
    T(8, 1, 0.7f, cText, "MUSIC");
    if (!musOk) { TF(8, 100, 0.36f, 384, cDim, "%s", musMsg[0] ? musMsg : "Not available"); return; }
    if (musMsg[0]) TC(200, 200, 0.4f, cGold, "%s", musMsg);
    if (musCur < 0) { TC(200, 100, 0.6f, cDim, "Pick a song and press A"); return; }
    TC(200, 90, 0.7f, cGold, "%s", sd_songName(&mPk, musCur));
    int sec = (int)(mPl->samples / SD_RATE);
    const char *st = musEnded && !mPl->playing && mPl->cPos >= mPl->cN ? "Finished" : musPaused ? "Paused" : "Playing";
    TC(200, 126, 0.5f, cText, "%s   %d:%02d", st, sec / 60, sec % 60);
    TC(200, 160, 0.4f, cDim, "Volume %d / 10", musVol);
}
static void drawMusBottom(void) {
    if (!musOk) { TF(8, 40, 0.42f, 304, cDim, "%s", musMsg[0] ? musMsg : "Not available"); TF(8, 220, 0.36f, 304, cDim, "B: back"); return; }
    for (int c = 0; c != MUS_NCAT; c++) {
        C2D_DrawRectSolid(c * 53.0f + 1, 26, Z_ROW, 51, 17, c == musCat ? cCursor : cPanel);
        TC(c * 53.0f + 26, 28, 0.34f, c == musCat ? cGold : cText, "%s", musCatName[c]);
    }
    for (int r = 0; r != 8; r++) {
        int k = musScr + r; if (k >= nMusList) break;
        float y = 46.0f + r * 19;
        int id = musList[k];
        C2D_DrawRectSolid(2, y, Z_ROW, 316, 18, k == musSel ? cCursor : cPanel);
        TF(8, y + 2, 0.4f, 280, id == musCur ? cGold : cText, "%s", sd_songName(&mPk, id));
        if (id == musCur) TR(312, y + 2, 0.4f, cGreen, musPaused ? "||" : ">");
    }
    if (nMusList > 8) {
        float h = 152.0f * 8 / nMusList, y = 46.0f + 152.0f * musScr / nMusList;
        C2D_DrawRectSolid(316, y, Z_FG, 3, h, cDim);
    }
    static const char *const bn[4] = { "Play/Pause", "Stop", "Next", "Auto" };
    for (int b = 0; b != 4; b++) {
        float x = 2.0f + b * 79.5f;
        C2D_DrawRectSolid(x, 202, Z_ROW, 77, 18, cPanel);
        TC(x + 38.5f, 204, 0.4f, b == 3 && musAuto ? cGold : cText, "%s", b == 3 ? (musAuto ? "Auto ON" : "Auto off") : bn[b]);
    }
    TF(4, 224, 0.33f, 312, cDim, "A play/pause  X stop  Y auto  SELECT menu song  left/right: group");
}
static void musInput(u32 down, u32 rep) {
    if (down & KEY_B) { musCloseScreen(); tlSub = 0; return; }
    if (!musOk) return;
    if (rep & KEY_DOWN) musSel = nMusList ? (musSel + 1) % nMusList : 0;
    if (rep & KEY_UP)   musSel = nMusList ? (musSel + nMusList - 1) % nMusList : 0;
    if (down & KEY_RIGHT) { musCat = (musCat + 1) % MUS_NCAT; musSel = musScr = 0; musBuildList(); }
    if (down & KEY_LEFT) { musCat = (musCat + MUS_NCAT - 1) % MUS_NCAT; musSel = musScr = 0; musBuildList(); }
    if (down & KEY_SELECT && nMusList) {
        int id = musList[musSel];
        if (menuSong == id) { menuSong = -1; snprintf(musMsg, sizeof musMsg, "Menu music off"); }
        else { menuSong = id; snprintf(musMsg, sizeof musMsg, "Menu music: %s", sd_songName(&mPk, id)); }
        crySaveCfg();
    }
    if (down & KEY_A) {
        if (nMusList) {
            int id = musList[musSel];
            if (id == musCur && !musEnded) musPaused = !musPaused; else musPlay(id);
        }
    }
    if (down & KEY_X) musStopSong();
    if (down & KEY_Y) musAuto = !musAuto;
    if (down & KEY_TOUCH) {
        touchPosition t; hidTouchRead(&t);
        if (t.py >= 26 && t.py < 44) { int c = (int)(t.px / 53.0f); if (c >= 0 && c < MUS_NCAT) { musCat = c; musSel = musScr = 0; musBuildList(); } }
        else if (t.py >= 46 && t.py < 198) {
            int k = musScr + (t.py - 46) / 19;
            if (k < nMusList) { if (k == musSel && musList[k] != musCur) musPlay(musList[k]); musSel = k; }
        } else if (t.py >= 202 && t.py < 220) {
            int b = (int)(t.px / 79.5f);
            if (b == 0 && nMusList) { int id = musList[musSel]; if (id == musCur && !musEnded) musPaused = !musPaused; else musPlay(id); }
            else if (b == 1) musStopSong();
            else if (b == 2) musAdvance();
            else if (b == 3) musAuto = !musAuto;
        }
    }
    if (musSel < musScr) musScr = musSel;
    if (musSel >= musScr + 8) musScr = musSel - 7;
}
/* called every frame: auto-next when a song has finished */
static void musFrame(void) {
    if (!musOk) return;
    if (musAuto && musCur >= 0 && musEnded && !mPl->playing && mPl->cPos >= mPl->cN) musAdvance();
}

/* ----- TMs and HMs: every machine, its move, and where to get it (A opens the map finder) ----- */
static int tmCur = 0, tmScr = 0;
static void tmFix(void) {
    if (tmCur < 0) tmCur = 0;
    if (tmCur >= NTMS) tmCur = NTMS - 1;
    if (tmCur < tmScr) tmScr = tmCur;
    if (tmCur >= tmScr + 8) tmScr = tmCur - 7;
}
static void tmLabel(int i, char *o, size_t n) { i &= 127; if (i < NTM) snprintf(o, n, "TM%02d", i + 1); else snprintf(o, n, "HM%02d", (i - (NTM - 1)) & 15); }
/* Where each TM / HM can be had (Platinum): Game Corner and Battle Frontier prices from the game's code, shops / balls / hidden items / gifts from the map data */
static const unsigned char tmGcN[15] = { 90, 58, 75, 32, 44, 89, 10, 27, 21, 35, 24, 13, 29, 74, 68 };
static const unsigned short tmGcC[15] = { 2000, 2000, 4000, 4000, 6000, 6000, 6000, 8000, 8000, 10000, 10000, 10000, 10000, 15000, 20000 };
static const unsigned char tmBpN[15] = { 6, 73, 61, 45, 40, 31, 8, 4, 81, 30, 53, 36, 59, 71, 26 };
static const unsigned char tmBpC[15] = { 32, 32, 32, 32, 40, 40, 48, 48, 64, 64, 64, 80, 80, 80, 80 };
static unsigned char tmShop[NTMS];
static char tmRow[16][72]; static int tmRowN = 0, tmRowMore = 0, tmFor = -1;
static int tmGc(int tm) { for (int i = 0; i != 15; i++) if (tmGcN[i] == tm + 1) return tmGcC[i]; return 0; }
static int tmBp(int tm) { for (int i = 0; i != 15; i++) if (tmBpN[i] == tm + 1) return tmBpC[i]; return 0; }
static int tmRenewable(int k) { return k < NTM && (tmShop[k] || tmGc(k) || tmBp(k)); }
static void tmPrep(void) {
    tmFor = -1; memset(tmShop, 0, sizeof tmShop);
    if (!mpLoad()) return;
    for (int i = 0; i != mpNM; i++) {
        const unsigned char *m = mpMapP[i];
        int nt = m[5], ni = m[6], nh = m[7], nw = m[8], np = rd16(m + 9);
        const unsigned char *pp = m + 11 + 8 * (nt + ni + nh + nw);
        for (int j = 0; j != np; j++, pp += 24) {
            if (!(pp[6] & 8)) continue;
            int sh = pp[17] - 1;
            if (sh > 0 && sh < mpShopN) for (int k = 0; k != mpShopP[sh][2]; k++) { int it = rd16(mpShopP[sh] + 3 + 3 * k) - 328; if (it >= 0 && it < NTM) tmShop[it] = 1; }
        }
    }
}
static void tmDetail(int k) {
    tmFor = k; tmRowN = 0; tmRowMore = 0;
    if (!mpBin) return;
    int save = nmr; nmr = 0; int c = 0;
    if (k < NTM) {
        int g = tmGc(k), b = tmBp(k);
        if (g) snprintf(tmRow[tmRowN++], sizeof tmRow[0], "Game Corner prize: %d coins", g);
        if (b) snprintf(tmRow[tmRowN++], sizeof tmRow[0], "Battle Frontier: %d BP", b);
    }
    for (int i = 0; i != mpNM; i++) fnOcc(i, 328 + k, &c, 1);
    for (int i = 0; i != nmr; i++) {
        if (tmRowN >= 16) { tmRowMore++; continue; }
        const char *w = mr[i].r, *lead = !strcmp(w, "sold here") ? "Shop: " : !strcmp(w, "gift") ? "Gift: " : !strcmp(w, "hidden") ? "Hidden item: " : !strcmp(w, "berry tree") ? "Berry tree: " : "Item ball: ";
        snprintf(tmRow[tmRowN++], sizeof tmRow[0], "%s%.40s", lead, mr[i].l);
    }
    nmr = save;
}
static void drawTmTop(void) {
    T(8, 1, 0.6f, cText, "TMs AND HMs");
    TR(392, 6, 0.4f, cDim, "%d / %d", tmCur + 1, NTMS);
    if (!dxBin) { TC(200, 110, 0.42f, cDim, "pokedex.bin is missing"); return; }
    C2D_DrawRectSolid(0, 26, Z_ROW, 400, 17, cDark);
    TF(10, 27, 0.38f, 50, cGold, "TM / HM");
    TF(84, 27, 0.38f, 120, cGold, "MOVE");
    TF(196, 27, 0.38f, 80, cGold, "SOURCE");
    TRF(296, 27, 0.38f, 70, cGold, "POWER");
    TRF(354, 27, 0.38f, 70, cGold, "ACCURACY");
    TRF(392, 27, 0.38f, 40, cGold, "PP");
    for (int i = 0; i != 8 && tmScr + i < NTMS; i++) {
        int k = tmScr + i, mv = dxRd16(dxTmList() + 2 * k); float y = 46.0f + i * 23;
        char lb[8]; tmLabel(k, lb, sizeof lb);
        if (k == tmCur) C2D_DrawRectSolid(2, y - 2, Z_ROW, 396, 22, cCursor);
        TF(10, y, 0.5f, 64, cGold, "%s", lb);
        TF(84, y, 0.5f, 108, cText, "%s", mv > 0 && mv < NMOVE + 1 ? moveNames[mv] : "?");
        TF(196, y + 3, 0.36f, 74, tmRenewable(k) ? cGC : cDim, "%s", tmRenewable(k) ? "Renewable" : "Not renewable");
        if (mv > 0 && mv < NMOVE + 1) {
            const u8 *m = dxMoveTab() + 5 * mv;
            char pw[8], ac[8], pp[8];
            if (m[2]) snprintf(pw, sizeof pw, "%d", m[2]); else snprintf(pw, sizeof pw, "-");
            if (m[3]) snprintf(ac, sizeof ac, "%d", m[3]); else snprintf(ac, sizeof ac, "-");
            snprintf(pp, sizeof pp, "%d", m[4]);
            TRF(296, y, 0.45f, 60, cText, "%s", pw);
            TRF(354, y, 0.45f, 60, cText, "%s", ac);
            TRF(392, y, 0.45f, 36, cText, "%s", pp);
        }
    }
}
static void drawTmBottom(void) {
    if (!dxBin) return;
    int mv = dxRd16(dxTmList() + 2 * tmCur); char lb[8]; tmLabel(tmCur, lb, sizeof lb);
    TC(160, 30, 0.55f, cGold, "%s", lb);
    TC(160, 52, 0.5f, cText, "%s", mv > 0 && mv < NMOVE + 1 ? moveNames[mv] : "?");
    if (mv > 0 && mv < NMOVE + 1) {
        const u8 *m = dxMoveTab() + 5 * mv;
        char pw[8], ac[8];
        if (m[2]) snprintf(pw, sizeof pw, "%d", m[2]); else snprintf(pw, sizeof pw, "-");
        if (m[3]) snprintf(ac, sizeof ac, "%d", m[3]); else snprintf(ac, sizeof ac, "-");
        TC(160, 80, 0.4f, cText, "Type %s   Power %s   Accuracy %s   PP %d", dxTypeName[m[0] < 18 ? m[0] : 9], pw, ac, m[4]);
    }
    if (tmFor != tmCur) tmDetail(tmCur);
    int rn = tmRenewable(tmCur);
    TC(160, 110, 0.4f, rn ? cGC : cGold, "%s", rn ? "Renewable: you can get more copies" : "Not renewable: only the copies below");
    float y = 126.0f;
    for (int i = 0; i != tmRowN && y < 200; i++, y += 11.5f) TF(8, y, 0.34f, 304, cText, "%s", tmRow[i]);
    if (tmRowMore && y < 205) TF(8, y, 0.32f, 304, cDim, "+%d more, press A", tmRowMore);
    if (!tmRowN) TF(8, 126, 0.36f, 304, cDim, "No place recorded; press A to check the map data.");
    TC(160, 214, 0.32f, cDim, "A: map data   up/down: 1   left/right: 10   B: back");
}
static void tmInput(u32 down, u32 rep) {
    if (down & KEY_B) { tlSub = 0; return; }
    if (rep & KEY_DOWN) tmCur++;
    if (rep & KEY_UP) tmCur--;
    if (rep & KEY_RIGHT) tmCur += 10;
    if (rep & KEY_LEFT) tmCur -= 10;
    tmFix();
    if (down & KEY_A) {
        if (!mpLoad()) { statusMsg = ioMsg; return; }
        tlOpen = 0; mpOpen = 1; mpMap = -1; mpHistN = 0; mpRetTools = 1;
        fnBuildPlaces(328 + tmCur);
    }
}

/* ----- Progress dashboard: how far along you are (from your save and the walkthrough) ----- */
static void prBar(float y, const char *lb, int v, int mx, u32 col) {
    TF(14, y, 0.42f, 150, cText, "%s", lb);
    TRF(306, y, 0.42f, 120, cGold, "%d / %d", v, mx);
    C2D_DrawRectSolid(14, y + 16, Z_ROW, 292, 5, cPanel);
    if (mx > 0) C2D_DrawRectSolid(14, y + 16, Z_MARK, 292.0f * v / mx, 5, col);
}
static void drawPrTop(void) {
    T(8, 1, 0.6f, cText, "PROGRESS DASHBOARD");
    if (!svGen) { TC(200, 100, 0.5f, cDim, "No game save loaded."); TC(200, 124, 0.38f, cDim, "Settings and backup reads your cartridge."); return; }
    char nm[24]; g4text(svGen + svTrOff, 8, nm, sizeof nm);
    TC(200, 40, 0.65f, cGold, "%s", nm);
    TC(200, 68, 0.45f, cText, "Play time %u:%02u:%02u   Trainer ID %05u", (unsigned)rd16(svGen + svTrOff + 0x22), svGen[svTrOff + 0x24], svGen[svTrOff + 0x25], (unsigned)rd16(svGen + svTrOff + 0x10));
    int nx = wtNext();
    if (nx >= 0) { TF(20, 108, 0.42f, 360, cGold, "Next: %s", wStep[nx].t); TF(20, 128, 0.36f, 360, cDim, "%s", wStep[nx].d); }
    else TC(200, 108, 0.42f, cGold, "Every walkthrough step is done");
}
static void drawPrBottom(void) {
    if (!svGen) { TC(160, 100, 0.4f, cDim, "Nothing to show yet"); TC(160, 206, 0.34f, cDim, "B: back"); return; }
    int jb = svGen[svTrOff + 0x1A], nb = 0; for (int i = 0; i != 8; i++) nb += (jb >> i) & 1;
    int sc = svCount(4), ss = svCount(0x44), steps = 0; for (int i = 0; i != W_NSTEPS; i++) steps += wtDone(i);
    prBar(32, "Badges", nb, 8, cGC);
    prBar(62, "Pokedex caught", sc, 493, cGC);
    prBar(92, "Pokedex seen", ss, 493, cCyan);
    prBar(122, "Walkthrough steps", steps, W_NSTEPS, cGold);
    TC(160, 206, 0.34f, cDim, "B: back");
}

/* ----- Contests and Poffins: which berries make which Poffin (flavor -> contest condition) ----- */
static int ctCur = 0, ctScr = 0, ctN = 0, ctList[80];
static const char *const ctCond[5] = { "Cool", "Beauty", "Cute", "Smart", "Tough" };
static const char *const ctFlav[5] = { "Spicy", "Dry", "Sweet", "Sour", "Bitter" };
static const int ctFi[5] = { 0, 1, 2, 4, 3 };     /* berry flavor index (spicy dry sweet bitter sour) behind each condition */
static void ctBuild(void) {
    ctN = 0;
    int f = ctFi[ctCur];
    for (int i = 0; i != NBERRY && ctN < 80; i++) if (berryTab[i].fl[f] > 0) ctList[ctN++] = i;
    for (int i = 1; i < ctN; i++) { int v = ctList[i], j = i - 1; while (j >= 0 && (berryTab[ctList[j]].fl[f] < berryTab[v].fl[f] || (berryTab[ctList[j]].fl[f] == berryTab[v].fl[f] && berryTab[ctList[j]].sm > berryTab[v].sm))) { ctList[j + 1] = ctList[j]; j--; } ctList[j + 1] = v; }
    ctScr = 0;
}
static void drawCtTop(void) {
    T(8, 1, 0.6f, cText, "CONTESTS AND POFFINS");
    TC(200, 38, 0.5f, cGold, "Super Contests: Cool, Beauty, Cute, Smart, Tough");
    TC(200, 64, 0.4f, cText, "Ranks: Normal, Great, Ultra, Master");
    TC(200, 88, 0.4f, cText, "Rounds: Visual, Dance, Acting");
    TC(200, 122, 0.4f, cGold, "Poffins raise a condition by flavor:");
    TC(200, 144, 0.38f, cText, "Spicy: Cool    Dry: Beauty    Sweet: Cute");
    TC(200, 164, 0.38f, cText, "Sour: Smart    Bitter: Tough");
    TC(200, 196, 0.34f, cDim, "Berries below are ranked by that flavor (lowest smoothness first).");
}
static void drawCtBottom(void) {
    for (int c = 0; c != 5; c++) {
        C2D_DrawRectSolid(c * 64.0f + 1, 26, Z_ROW, 62, 17, c == ctCur ? cCursor : cPanel);
        TC(c * 64.0f + 32, 28, 0.38f, c == ctCur ? cGold : cText, "%s", ctCond[c]);
    }
    TC(160, 48, 0.36f, cDim, "%s flavor: best berries", ctFlav[ctCur]);
    for (int i = 0; i != 8 && ctScr + i < ctN; i++) {
        const Berry *b = &berryTab[ctList[ctScr + i]];
        float y = 64.0f + i * 19;
        TF(10, y, 0.4f, 150, cText, "%s", itemNames[b->id]);
        TRF(310, y, 0.38f, 150, cGold, "%d  (smooth %d)", b->fl[ctFi[ctCur]], b->sm);
    }
    TC(160, 224, 0.3f, cDim, "left/right: condition   up/down: scroll   B: back");
}
static void ctInput(u32 down, u32 rep) {
    if (down & KEY_B) { tlSub = 0; return; }
    if (down & KEY_RIGHT) { ctCur = (ctCur + 1) % 5; ctBuild(); }
    if (down & KEY_LEFT) { ctCur = (ctCur + 4) % 5; ctBuild(); }
    if ((rep & KEY_DOWN) && ctScr + 8 < ctN) ctScr++;
    if ((rep & KEY_UP) && ctScr > 0) ctScr--;
    if (down & KEY_TOUCH) { touchPosition t; hidTouchRead(&t); if (t.py >= 26 && t.py < 44) { int c = (int)(t.px / 64.0f); if (c >= 0 && c < 5) { ctCur = c; ctBuild(); } } }
}
static int tlCat = -1, tlCatSel = 0;   /* Companion tools: -1 = category menu, else the group shown */
static void toolsOpenIt(void) { tlOpen = 1; tlSub = 0; tlCur = 0; tlCat = -1; }
static const signed char tlItems[] = { 100, 0, 5, 8, 7, 9, 10, 101, 1, 6, 102, 3, 4 };
#define TL_ITEMS ((int)(sizeof tlItems / sizeof tlItems[0]))
static const char *const tlGroup[3] = { "Reference", "Your game", "Sound" };
static int tlListScr = 0;
static int tlItemOf(int tool) { for (int i = 0; i != TL_ITEMS; i++) if (tlItems[i] == tool) return i; return 1; }
static int tlCatN(int g) { int n = 0, in = 0; for (int i = 0; i != TL_ITEMS; i++) { if (tlItems[i] >= 100) in = tlItems[i] - 100 == g; else if (in) n++; } return n; }
static int tlCatFirst(int g) { int in = 0; for (int i = 0; i != TL_ITEMS; i++) { if (tlItems[i] >= 100) in = tlItems[i] - 100 == g; else if (in) return tlItems[i]; } return 0; }
static int tlGrpOf(int tool) { int g = 0; for (int i = 0; i != TL_ITEMS; i++) { if (tlItems[i] >= 100) g = tlItems[i] - 100; else if (tlItems[i] == tool) return g; } return 0; }
static void tlListDraw(void) {
    if (tlCat < 0) {
        for (int g = 0; g != 3; g++) {
            float y = 27.0f + (float)g * 18.5f;
            C2D_DrawRectSolid(2, y, Z_ROW, 316, 17, g == tlCatSel ? cCursor : ((g & 1) ? cRow : cPanel));
            TF(12, y + 2, 0.4f, 240, g == tlCatSel ? cText : cDim, "%s", tlGroup[g]);
            TRF(308, y + 2, 0.36f, 60, cDim, "%d", tlCatN(g));
        }
        TF(4, 214, 0.32f, 312, cDim, "up/down: pick a category   A: open   B: back");
        return;
    }
    int rowsN = 0;
    for (int i = 0; i != TL_ITEMS; i++) if (tlItems[i] < 100 && tlGrpOf(tlItems[i]) == tlCat) rowsN++;
    int curR = 0, rr = 0;
    for (int i = 0; i != TL_ITEMS; i++) if (tlItems[i] < 100 && tlGrpOf(tlItems[i]) == tlCat) { if (tlItems[i] == tlCur) curR = rr; rr++; }
    (void)rowsN;
    rr = 0;
    for (int i = 0; i != TL_ITEMS; i++) if (tlItems[i] < 100 && tlGrpOf(tlItems[i]) == tlCat) {
        float y = 27.0f + (float)rr * 18.5f;
        C2D_DrawRectSolid(2, y, Z_ROW, 316, 17, rr == curR ? cCursor : ((rr & 1) ? cRow : cPanel));
        TF(16, y + 2, 0.4f, 296, rr == curR ? cText : cDim, "%s", tlName[tlItems[i]]);
        rr++;
    }
    TF(4, 214, 0.32f, 312, cDim, "up/down: page   A: open   B: categories");
}
static void tlListMove(int dir) {
    int k = tlItemOf(tlCur);
    do { k = (k + dir + TL_ITEMS) % TL_ITEMS; } while (tlItems[k] >= 100 || tlGrpOf(tlItems[k]) != tlCat);
    tlCur = tlItems[k];
}
static void drawToolsTop(void) {
    C2D_TargetClear(topT, cBg);
    C2D_SceneBegin(topT); curScrW = 400;
    headerBar(25);
    if (tlSub == 0) {
        T(8, 1, 0.7f, cText, "COMPANION TOOLS");
        if (tlCat < 0) {
            C2D_DrawRectSolid(0, 27, Z_ROW, 396, 17, cDark);
            TF(8, 29, 0.42f, 380, cGold, "%s", tlGroup[tlCatSel]);
            int r = 0;
            for (int i = 0; i != TL_ITEMS; i++) if (tlItems[i] < 100 && tlGrpOf(tlItems[i]) == tlCatSel) { TF(14, 52.0f + (float)r * 22, 0.45f, 360, cText, "%s", tlName[tlItems[i]]); TF(30, 52.0f + (float)r * 22 + 12, 0.3f, 350, cDim, "%s", tlDesc[tlItems[i]]); r++; }
            return;
        }
        TC(200, 60, 0.7f, cGold, "%s", tlName[tlCur]);
        TF(20, 104, 0.42f, 360, cText, "%s", tlDesc[tlCur]);
        TC(200, 190, 0.36f, cDim, "up/down: choose a page   A: open   B: categories");
        return;
    }
    if (tlSub == 2) { drawDailyTop(); return; }
    if (tlSub == 3) { drawMvTop(); return; }
    if (tlSub == 4) { drawCryTop(); return; }
    if (tlSub == 5) { drawMusTop(); return; }
    if (tlSub == 6) { drawTmTop(); return; }
    if (tlSub == 7) { drawPrTop(); return; }
    if (tlSub == 9) { drawCtTop(); return; }
    if (tlSub == 10 || tlSub == 11) { ilDrawTop(); return; }
    T(8, 1, 0.7f, cText, "BERRIES");
    TR(392, 6, 0.4f, cDim, "%s", brSort ? "by hours" : "by item number");
    C2D_DrawRectSolid(0, 26, Z_ROW, 400, 17, cDark);
    TF(10, 27, 0.38f, 150, cGold, "BERRY");
    TRF(300, 27, 0.38f, 70, cGold, "HOURS");
    TRF(392, 27, 0.38f, 80, cGold, "FIRMNESS");
    for (int i = 0; i != 8 && brScr + i < NBERRY; i++) {
        int k = brScr + i; const Berry *b = &berryTab[brIdx[k]]; float y = 46.0f + i * 23;
        if (k == brCur) C2D_DrawRectSolid(2, y - 2, Z_ROW, 396, 22, cCursor);
        TF(10, y, 0.5f, 200, cText, "%s", itemNames[b->id]);
        TRF(300, y, 0.45f, 70, cGold, "%d", b->hrs * 4);
        TRF(392, y, 0.45f, 90, cGold, "%s", berryFirm[b->fm]);
    }
}
static void drawToolsBottom(void) {
    C2D_DrawRectSolid(0, 0, Z_PANEL, 320, 24, cRed);
    TC(160, 3, 0.5f, cText, tlSub == 11 ? "MOVE TUTORS" : tlSub == 10 ? "GIFTS AND EVENTS" : tlSub == 9 ? "CONTESTS" : tlSub == 7 ? "PROGRESS" : tlSub == 6 ? "TMs AND HMs" : tlSub == 5 ? "MUSIC EXPLORER" : tlSub == 4 ? "POKEMON CRIES" : tlSub == 3 ? "MOVES AND ABILITIES" : tlSub == 2 ? "DAILY AND WEEKLY EVENTS" : tlSub ? "BERRY DETAILS" : "COMPANION TOOLS");
    if (tlSub == 2) { drawDailyBottom(); return; }
    if (tlSub == 3) { drawMvBottom(); return; }
    if (tlSub == 4) { drawCryBottom(); return; }
    if (tlSub == 5) { drawMusBottom(); return; }
    if (tlSub == 6) { drawTmBottom(); return; }
    if (tlSub == 7) { drawPrBottom(); return; }
    if (tlSub == 9) { drawCtBottom(); return; }
    if (tlSub == 10 || tlSub == 11) { ilDrawBottom(); return; }
    if (!tlSub) { tlListDraw(); return; }
    const Berry *b = &berryTab[brIdx[brCur]];
    TC(160, 32, 0.6f, cGold, "%s", itemNames[b->id]);
    TF(14, 62, 0.42f, 292, cText, "Grows in %d hours (%d hours per stage, 4 stages)", b->hrs * 4, b->hrs);
    TF(14, 82, 0.42f, 292, cText, "Size %d.%d cm, %s", b->size / 10, b->size % 10, berryFirm[b->fm]);
    TF(14, 102, 0.42f, 292, cText, "Soil dries at rate %d (lower = needs less water)", b->drain);
    TF(14, 122, 0.42f, 292, cText, "Natural Gift: %s type, power %d", b->ngt, b->ngp);
    static const char *const fn[5] = { "Spicy", "Dry", "Sweet", "Bitter", "Sour" };
    char fl[96]; fl[0] = 0; int any = 0;
    for (int i = 0; i != 5; i++) if (b->fl[i]) { size_t l = strlen(fl); snprintf(fl + l, sizeof fl - l, "%s%s %d", any ? ", " : "", fn[i], b->fl[i]); any = 1; }
    TF(14, 142, 0.42f, 292, cCyan, "Flavors: %s", any ? fl : "none");
    TF(14, 162, 0.42f, 292, cText, "Smoothness %d (for Poffins)", b->sm);
    TC(160, 190, 0.34f, cDim, "Plant and water berries daily; a tree gives 2 to 5 berries.");
    TC(160, 206, 0.34f, cDim, "Y: sort by item number / hours   left/right: jump 8   B: back");
}
static void toolsInput0(u32 down, u32 rep) {
    if (tlSub == 0) {
        if (tlCat < 0) {
            if (rep & KEY_DOWN) tlCatSel = (tlCatSel + 1) % 3;
            if (rep & KEY_UP) tlCatSel = (tlCatSel + 2) % 3;
            int go = (down & KEY_A) ? 1 : 0;
            if (down & KEY_TOUCH) { touchPosition t; hidTouchRead(&t); if (t.py >= 27 && t.py < 27 + 3 * 18.5f) { tlCatSel = (int)((t.py - 27) / 18.5f); go = 1; } }
            if (go) { tlCat = tlCatSel; tlCur = tlCatFirst(tlCat); }
            if (down & KEY_B) { tlOpen = 0; homeOpen = 1; }
            return;
        }
        if (down & KEY_B) { tlCat = -1; return; }
        if (rep & KEY_DOWN) tlListMove(1);
        if (rep & KEY_UP) tlListMove(-1);
        if (down & KEY_A) { tlSub = tlCur + 1; brCur = brScr = 0; brBuild(); if (tlSub == 10) ilOpen(0); if (tlSub == 11) ilOpen(1); if (tlSub == 2) dyLoad(); if (tlSub == 3) { tlSub = 0; tlOpen = 0; dxOpenScreen(); dxToolsRet = 1; if (dxBin) { dxAux = 1; dxAuxId = 0; dxCur = 0; dxPgScr = 0; dxBuildAux(); } } if (tlSub == 4) { cryLoadCfg(); crFix(); cryLast = 0; cryWant = crCur; } if (tlSub == 5) { cryLoadCfg(); musOpenScreen(); } if (tlSub == 6) { dxLoad(); tmFix(); tmPrep(); } if (tlSub == 7) wtLoad(); if (tlSub == 8) { tlSub = 0; if (!mpLoad()) statusMsg = ioMsg; else { tlOpen = 0; mpOpen = 1; mpMap = -1; mpHistN = 0; mpRetTools = 2; fnBuildList(); } } if (tlSub == 9) { ctCur = 0; ctBuild(); } }
        if (down & KEY_TOUCH) {
            touchPosition t; hidTouchRead(&t);
            int k = tlListScr + (int)((t.py - 27) / 18.5f);
            { int rr = 0; for (int i = 0; i != TL_ITEMS; i++) if (tlItems[i] < 100 && tlGrpOf(tlItems[i]) == tlCat) { if (rr == (int)((t.py - 27) / 18.5f)) tlCur = tlItems[i]; rr++; } }
            (void)k;
        }
        return;
    }
    if (tlSub == 2) { dailyInput(down, rep); return; }
    if (tlSub == 3) { mvInput(down, rep); return; }
    if (tlSub == 4) { cryInput(down, rep); return; }
    if (tlSub == 5) { musInput(down, rep); return; }
    if (tlSub == 6) { tmInput(down, rep); return; }
    if (tlSub == 7) { if (down & KEY_B) tlSub = 0; return; }
    if (tlSub == 9) { ctInput(down, rep); return; }
    if (tlSub == 10 || tlSub == 11) { if (down & KEY_B) tlSub = 0; else ilInput(down, rep); return; }
    if (down & KEY_B) { tlSub = 0; return; }
    if (down & KEY_Y) { brSort = !brSort; brBuild(); brCur = brScr = 0; }
    if (rep & KEY_DOWN) brCur++;
    if (rep & KEY_UP) brCur--;
    if (rep & KEY_RIGHT) brCur += 8;
    if (rep & KEY_LEFT) brCur -= 8;
    if (brCur < 0) brCur = 0;
    if (brCur >= NBERRY) brCur = NBERRY - 1;
    if (brCur < brScr) brScr = brCur;
    if (brCur >= brScr + 8) brScr = brCur - 7;
}

static int tlHome = 0;
static void toolsInput(u32 down, u32 rep) {
    toolsInput0(down, rep);
    if (tlHome && tlOpen && tlSub == 0) { tlHome = 0; tlOpen = 0; homeOpen = 1; }
}
#define HOME_ROWS 11
#define HOME_Y0 26
#define HOME_PITCH 34
#define HOME_VIS 6
static const char *const homeName[HOME_ROWS] = { "Pokedex", "Move Dex", "Ability Dex", "Map data", "Walkthrough", "Daily and weekly events", "Music explorer", "Game save tools", "Companion tools", "Settings and backup", "Exit app" };
static const char *const homeSub[HOME_ROWS] = { "every Pokemon: stats, moves, evolutions, where to find them", "every move: type, power, who learns it", "every ability and who has it", "the whole of Sinnoh, with trainers, items, hidden items and doors", "step by step through Sinnoh, with progress tracking", "what is on today and this week (tick them off)", "the game's own songs, jingles and sound effects", "trainer, party, boxes, bag, Hall of Fame, your Pokedex", "berries, Move Dex, TMs, contests, item finder", "sound, import, export and backup", "close the app" };
static int homeScr = 0, aboutOpen = 0, saveOpen = 0, setOpen = 0, setCur = 0;
#define MARK_CSV SAVE_DIR "/dexmarks.csv"
static void marksExport(void) {
    dxMarksLoad();
    FILE *f = fopen(MARK_CSV, "w");
    if (!f) { statusMsg = "Could not write dexmarks.csv"; return; }
    fprintf(f, "number,name,want,team\n");
    int n = 0;
    for (int i = 1; i <= NSPEC; i++) if (dxMark[i] & 3) { fprintf(f, "%d,%s,%d,%d\n", i, speciesNames[i - 1], dxMark[i] & 1, (dxMark[i] >> 1) & 1); n++; }
    fclose(f);
    snprintf(toastB, sizeof toastB, "Saved %d marks to dexmarks.csv", n); statusMsg = toastB;
}
static void marksImport(void) {
    FILE *f = fopen(MARK_CSV, "r");
    if (!f) { statusMsg = "No dexmarks.csv in the app folder"; return; }
    dxMarksLoad();
    u8 nm[NSPEC + 1]; memset(nm, 0, sizeof nm);
    char ln[160]; int n = 0;
    while (fgets(ln, sizeof ln, f)) {
        int sp, w, t;
        if (sscanf(ln, "%d", &sp) != 1 || sp < 1 || sp > NSPEC) continue;
        const char *c = strrchr(ln, ',');
        if (!c) continue;
        const char *c2 = c - 1; while (c2 > ln && *c2 != ',') c2--;
        if (sscanf(c2 + 1, "%d,%d", &w, &t) != 2) continue;
        nm[sp] = (u8)((w ? 1 : 0) | (t ? 2 : 0)); n++;
    }
    fclose(f);
    memcpy(dxMark, nm, sizeof nm); dxMarksSave();
    snprintf(toastB, sizeof toastB, "Loaded %d marks from dexmarks.csv", n); statusMsg = toastB;
}
/* full copy of the cartridge save to the SD card (the cartridge itself is only read) */
static void backupCart(void) {
    bool in = false;
    if (R_FAILED(FSUSER_CardSlotIsInserted(&in)) || !in) { statusMsg = "No cartridge in the slot"; return; }
    FS_CardType ct;
    if (!R_FAILED(FSUSER_GetCardType(&ct)) && ct != CARD_TWL) { statusMsg = "That is a 3DS cartridge, not DS"; return; }
    if (R_FAILED(pxiDevInit())) { statusMsg = "Can't open card access"; return; }
    int ir = 1;
    unsigned long j = spiProbe(1);
    if (!j) { ir = 0; j = spiProbe(0); }
    unsigned char *d = j ? (unsigned char *)malloc(0x80000) : NULL;
    int ok = d != NULL;
    for (u32 o = 0; ok && o < 0x80000; o += 0x10000) ok = !R_FAILED(spiReadSave(ir, o, d + o, 0x10000));
    pxiDevExit();
    if (!j) { statusMsg = "No flash save chip found"; return; }
    if (!ok) { free(d); statusMsg = "Read failed"; return; }
    int blank = 1; for (u32 i = 0; i != 0x80000 && blank; i++) blank = d[i] == 0xFF;
    if (blank) { free(d); statusMsg = "The save chip is empty"; return; }
    mkdir(SAVE_ROOT "/3ds", 0777); mkdir(SAVE_DIR, 0777);
    time_t now = time(NULL); struct tm *tmv = localtime(&now);
    static char nm[64];
    snprintf(nm, sizeof nm, "backup_%04d%02d%02d_%02d%02d%02d.sav", tmv->tm_year + 1900, tmv->tm_mon + 1, tmv->tm_mday, tmv->tm_hour, tmv->tm_min, tmv->tm_sec);
    char path[160]; snprintf(path, sizeof path, "%s/%s", SAVE_DIR, nm);
    FILE *f = fopen(path, "wb");
    int w = f && fwrite(d, 1, 0x80000, f) == 0x80000;
    if (f) fclose(f);
    free(d);
    if (w) { snprintf(toastB, sizeof toastB, "Saved %.56s", nm); statusMsg = toastB; ledFlash(); } else statusMsg = "Could not write the backup file";
}
static void setOpenIt(void);
static void homeAct(int r) {
    switch (r) {
    case 0: dxToolsRet = 0; dxHomeRet = 0; dxOpen = 1; homeOpen = 0; dxOpenScreen(); break;
    case 1: case 2: dxToolsRet = 0; dxOpen = 1; homeOpen = 0; dxOpenScreen(); dxHomeRet = 1; if (dxBin) { dxAux = r == 1 ? 1 : 3; dxAuxId = 0; dxCur = 0; dxPgScr = 0; dxBuildAux(); } break;
    case 3: mpOpenIt(); if (mpOpen) homeOpen = 0; break;
    case 4: wtLoad(); wtOpen = 1; wtDet = 0; wtChap = -1; wtCur = wtScr = 0; homeOpen = 0; break;
    case 5: toolsOpenIt(); tlHome = 1; tlSub = 2; dyLoad(); homeOpen = 0; break;
    case 6: toolsOpenIt(); tlHome = 1; tlSub = 5; cryLoadCfg(); musOpenScreen(); homeOpen = 0; break;
    case 7: homeOpen = 0; gOpenInfo(); break;
    case 8: toolsOpenIt(); tlHome = 0; homeOpen = 0; break;
    case 9: setOpenIt(); homeOpen = 0; break;
    default: quitReq = 1; break;
    }
}
static void drawHomeTop(void) {
    C2D_TargetClear(topT, cBg);
    C2D_SceneBegin(topT); curScrW = 400;
    headerBar(25);
    T(8, 1, 0.7f, cText, "HOME");
    TR(392, 5, 0.5f, cText, "v" APP_VERSION);
    TC(200, 40, 0.75f, cGold, "Diamond, Pearl and Platinum");
    TC(200, 66, 0.75f, cGold, "Companion");
    if (svGen) {
        char nm[24]; g4text(svGen + svTrOff, 8, nm, sizeof nm);
        int jb = svGen[svTrOff + 0x1A], nb = 0; for (int i = 0; i != 8; i++) nb += (jb >> i) & 1;
        TC(200, 98, 0.55f, cText, "%s", nm);
        TC(200, 122, 0.4f, cText, "Play time %u:%02u   Badges %d / 8   Pokedex %d caught, %d seen", (unsigned)rd16(svGen + svTrOff + 0x22), svGen[svTrOff + 0x24], nb, svCount(4), svCount(0x44));
        int nx = wtNext();
        if (nx >= 0) { TF(20, 152, 0.42f, 360, cGold, "Next: %s", wStep[nx].t); TF(20, 172, 0.36f, 360, cDim, "%s", wStep[nx].d); }
        else TC(200, 152, 0.42f, cGold, "Every walkthrough step is done");
    } else {
        TC(200, 108, 0.4f, cDim, "Pokedex  -  stats  -  moves  -  where to find every Pokemon");
        TC(200, 130, 0.36f, cDim, "No game save loaded: use Settings and backup to read one.");
    }
    if (toastT > 0) {
        C2D_DrawRectSolid(40, 190, Z_ROW, 320, 40, cPanel);
        TC(200, 193, 0.42f, cGold, toastA);
        TC(200, 213, 0.34f, cDim, toastB);
    }
}
static void homeFollow(void) {
    if (homeRow < homeScr) homeScr = homeRow;
    if (homeRow >= homeScr + HOME_VIS) homeScr = homeRow - HOME_VIS + 1;
    if (homeScr < 0) homeScr = 0;
}
static void drawHomeBottom(void) {
    C2D_DrawRectSolid(0, 0, Z_PANEL, 320, 24, cRed);
    TC(160, 3, 0.5f, cText, "MENU");
    homeFollow();
    for (int v = 0; v != HOME_VIS; v++) {
        int r = homeScr + v;
        if (r >= HOME_ROWS) break;
        float y = (float)(HOME_Y0 + v * HOME_PITCH);
        C2D_DrawRectSolid(2, y, Z_ROW, 306, 32, r == homeRow ? cCursor : cPanel);
        TF(10, y + 1, 0.55f, 292, cText, "%s", homeName[r]);
        TF(10, y + 18, 0.34f, 292, cDim, "%s", homeSub[r]);
    }
    if (HOME_ROWS > HOME_VIS) {
        float h = 204.0f * (float)HOME_VIS / (float)HOME_ROWS, y0 = (float)HOME_Y0 + 204.0f * (float)homeScr / (float)HOME_ROWS;
        C2D_DrawRectSolid(313, y0, Z_MARK, 4, h, cDim);
    }
    TF(6, 224, 0.32f, 308, cGC, "%s", statusMsg);
}
static void homeInput(u32 down, u32 rep) {
    if (rep & KEY_DOWN) homeRow = (homeRow + 1) % HOME_ROWS;
    if (rep & KEY_UP)   homeRow = (homeRow + HOME_ROWS - 1) % HOME_ROWS;
    if (down & KEY_A) homeAct(homeRow);
    if (down & KEY_TOUCH) {
        touchPosition t; hidTouchRead(&t);
        if (t.py >= HOME_Y0 && t.py < HOME_Y0 + HOME_VIS * HOME_PITCH && homeScr + (t.py - HOME_Y0) / HOME_PITCH < HOME_ROWS) { homeRow = homeScr + (t.py - HOME_Y0) / HOME_PITCH; homeAct(homeRow); }
    }
}
/* ----- Save data page ----- */
static int svCount(int off) { int n = 0; if (svGen) for (int i = 0; i != 0x40; i++) for (int k = 0; k != 8; k++) if (i * 8 + k < 493 && (svGen[svDexOff + off + i] >> k) & 1) n++; return n; }
static void drawSaveTop(void) {
    C2D_TargetClear(topT, cBg);
    C2D_SceneBegin(topT); curScrW = 400;
    headerBar(25);
    T(8, 1, 0.7f, cText, "SAVE DATA");
    if (!svGen) {
        TC(200, 80, 0.5f, cGold, "No save loaded yet");
        TC(200, 110, 0.38f, cDim, "Put a Diamond, Pearl or Platinum cartridge in the slot");
        TC(200, 126, 0.38f, cDim, "and press A, or use a save file from the SD card.");
        return;
    }
    char nm[24]; g4text(svGen + svTrOff, 8, nm, sizeof nm);
    TC(200, 40, 0.6f, cGold, svGame ? "Pokemon Platinum" : "Pokemon Diamond / Pearl");
    TF(20, 78, 0.5f, 360, cText, "Trainer: %s", nm);
    TF(20, 102, 0.5f, 360, cText, "ID: %05u", (unsigned)rd16(svGen + svTrOff + 0x10));
    int jb = svGen[svTrOff + 0x1A], nb = 0; for (int i = 0; i != 8; i++) nb += (jb >> i) & 1;
    TF(20, 126, 0.5f, 360, cText, "Badges: %d / 8", nb);
    TF(20, 150, 0.5f, 360, cText, "Pokedex: %d caught, %d seen", svCount(4), svCount(0x44));
    TF(20, 174, 0.4f, 360, cDim, "%s", svBoxOk ? "Boxes loaded" : "Boxes not available");
}
static void drawSaveBottom(void) {
    C2D_DrawRectSolid(0, 0, Z_PANEL, 320, 24, cRed);
    TC(160, 3, 0.5f, cText, "SAVE DATA");
    static const char *const lb[5] = { "A: Read cartridge", "X: Import SD file (import.sav)", "Y: Auto-import at launch", "L: My Pokedex (from the save)", "R: Pictures" };
    for (int r = 0; r != 5; r++) {
        float y = (float)(30 + r * 31);
        C2D_DrawRectSolid(10, y, Z_ROW, 300, 28, cPanel);
        if (r == 4) TF(18, y + 5, 0.45f, 284, cText, "%s: %s", lb[r], sprPt ? "Platinum" : "Diamond / Pearl");
        else if (r == 2) TF(18, y + 5, 0.45f, 284, cText, "%s: %s", lb[r], autoSync ? "ON" : "OFF");
        else TF(18, y + 5, 0.45f, 284, svGen || r != 3 ? cText : cDim, "%s", lb[r]);
    }
    if (statusMsg[0]) TF(10, 188, 0.4f, 300, cGold, "%s", statusMsg);
    TC(160, 205, 0.32f, cDim, "This app never writes anything to your save.");
    TC(160, 220, 0.32f, cDim, "B: back");
}
static void saveAct(int r) {
    statusMsg = "";
    if (r == 0) syncCart();
    else if (r == 1) syncFile();
    else if (r == 4) { sprPt = !sprPt; sprFixed = 1; sprApply(); autoSave(); statusMsg = sprPt ? "Pictures: Platinum" : "Pictures: Diamond / Pearl"; }
    else if (r == 3) { if (svGen) { saveOpen = 0; dxOpen = 1; dxOpenSave(); } else statusMsg = "Read a save first"; }
    else { autoSync = !autoSync; autoSave(); statusMsg = autoSync ? "The cartridge is read when the app starts" : "Auto-import is off"; }
    if (svGen && statusMsg == syncMsg) { dxFromSave = 0; }
}
static void saveInput(u32 down) {
    if (down & KEY_B) { saveOpen = 0; homeOpen = 1; return; }
    if (down & KEY_A) saveAct(0);
    if (down & KEY_X) saveAct(1);
    if (down & KEY_Y) saveAct(2);
    if (down & KEY_TOUCH) {
        touchPosition t; hidTouchRead(&t);
        for (int r = 0; r != 5; r++) if (t.py >= 30 + r * 31 && t.py < 58 + r * 31) saveAct(r);
    }
}
/* ----- first launch: ask once about auto-import ----- */
static void drawFirstTop(void) {
    C2D_TargetClear(topT, cBg);
    C2D_SceneBegin(topT); curScrW = 400;
    headerBar(25);
    T(8, 1, 0.7f, cText, "WELCOME");
    TC(200, 44, 0.75f, cGold, "Diamond, Pearl and Platinum");
    TC(200, 72, 0.75f, cGold, "Companion");
    TC(200, 116, 0.4f, cText, "Pokedex, wild locations and your save data.");
    TC(200, 170, 0.4f, cGC, "This app never writes anything to your save.");
    TC(200, 188, 0.36f, cDim, "It only reads it.");
}
static void drawFirstBottom(void) {
    C2D_DrawRectSolid(0, 0, Z_PANEL, 320, 24, cRed);
    TC(160, 3, 0.5f, cText, "AUTO-IMPORT");
    TC(160, 36, 0.46f, cText, "Detect and import your save");
    TC(160, 56, 0.46f, cText, "automatically?");
    TC(160, 82, 0.34f, cDim, "When the app starts it reads the game cartridge");
    TC(160, 96, 0.34f, cDim, "in the slot (if there is one) and loads your save.");
    TC(160, 116, 0.34f, cGC, "Nothing is ever written to the save.");
    C2D_DrawRectSolid(10, 142, Z_ROW, 142, 40, cCursor);
    C2D_DrawRectSolid(166, 142, Z_ROW, 142, 40, cPanel);
    TC(81, 153, 0.42f, cText, "A: Yes, import");
    TC(237, 153, 0.42f, cText, "B: No, I'll do it");
    TC(160, 196, 0.34f, cDim, "You can change this any time in Settings and backup.");
}
static void firstAnswer(int yes) {
    autoSync = yes ? 1 : 0;
    autoSave();
    firstOpen = 0;
    if (yes) startupSync();
}
static void firstInput(u32 down) {
    if (down & (KEY_A | KEY_Y)) firstAnswer(1);
    else if (down & (KEY_B | KEY_X)) firstAnswer(0);
    else if (down & KEY_TOUCH) {
        touchPosition t; hidTouchRead(&t);
        if (t.py >= 142 && t.py < 182) firstAnswer(t.px < 160);
    }
}
static void drawAboutTop(void) {
    C2D_TargetClear(topT, cBg);
    C2D_SceneBegin(topT); curScrW = 400;
    headerBar(25);
    T(8, 1, 0.7f, cText, "ABOUT");
    TC(200, 40, 0.6f, cGold, "Diamond, Pearl and Platinum Companion");
    TC(200, 72, 0.4f, cText, "A Pokedex for the Sinnoh games.");
    TC(200, 94, 0.38f, cDim, "Base stats, types, abilities, moves, TM/HM, evolutions,");
    TC(200, 110, 0.38f, cDim, "breeding, sprites and wild locations for all 493 Pokemon.");
    TC(200, 140, 0.38f, cDim, "Data: Diamond, Pearl and Platinum (pret decompilations).");
    TC(200, 156, 0.34f, cDim, "SD save file: sdmc:/3ds/dppt_companion/import.sav");
    TC(200, 190, 0.36f, cDim, "This app never writes anything to a save.");
}
static void drawAboutBottom(void) {
    C2D_DrawRectSolid(0, 0, Z_PANEL, 320, 24, cRed);
    TC(160, 3, 0.5f, cText, "ABOUT");
    TC(160, 110, 0.4f, cDim, "Press B to go back");
}
static void unusedKeep(void) { (void)homeScr; (void)mvLoad; (void)tlScr; (void)wrStep; }


/* ----- Themes: the colour accent follows the game you play (Settings can pin one) ----- */
static const char *const themeNm[4] = { "Diamond", "Pearl", "Platinum", "Classic" };
static int themeEff(void) {
    if (theme >= 1 && theme <= 4) return theme - 1;
    if (dxMyVer >= 1 && dxMyVer <= 3) return dxMyVer - 1;
    if (svGen) return svGame ? 2 : 0;
    return 3;
}
static void themeApply(void) {
    switch (themeEff()) {
    case 0: cRed = RGB(0x4a, 0x78, 0xc8); cRed2 = RGB(0x2c, 0x4a, 0x8a); cCursor = RGB(0x3d, 0x68, 0xb8); break;
    case 1: cRed = RGB(0xd0, 0x68, 0x9a); cRed2 = RGB(0x8f, 0x3a, 0x63); cCursor = RGB(0x9c, 0x4a, 0x78); break;
    case 2: cRed = RGB(0x7a, 0x82, 0x94); cRed2 = RGB(0x4c, 0x52, 0x64); cCursor = RGB(0x59, 0x62, 0x7a); break;
    default: break;
    }
}
/* ----- Settings ----- */
#define SET_ROWS 14
static int setScr = 0;
static const char *const setLbl[SET_ROWS] = { "Theme", "Text size", "Sync from game cart", "Auto-import on launch", "Read import.sav from SD", "Backup cartridge save", "Export marks to CSV", "Import marks from CSV", "Pokemon cries", "Pictures", "Menu music", "Music volume", "Cry volume", "Button sound volume" };
static void setOpenIt(void) { cryLoadCfg(); setOpen = 1; setCur = 0; setScr = 0; statusMsg = ""; }
static void setVal(int r, char *o, size_t n) {
    switch (r) {
    case 0: if (theme) snprintf(o, n, "< %s >", themeNm[theme - 1]); else snprintf(o, n, "< Auto: %s >", themeNm[themeEff()]); break;
    case 1: snprintf(o, n, "< %s >", bigText == 1 ? "Large" : bigText == 2 ? "Medium" : "Normal"); break;
    case 2: snprintf(o, n, "DS cart in slot"); break;
    case 3: snprintf(o, n, "< %s >", autoSync ? "ON" : "OFF"); break;
    case 4: snprintf(o, n, "press A"); break;
    case 5: snprintf(o, n, "press A"); break;
    case 6: snprintf(o, n, "press A"); break;
    case 7: snprintf(o, n, "press A"); break;
    case 8: snprintf(o, n, "< %s >", cryOn ? "ON" : "OFF"); break;
    case 9: snprintf(o, n, "< %s >", sprPt ? "Platinum" : "Diamond/Pearl"); break;
    case 10: snprintf(o, n, "< %s >", menuSong >= 0 ? "ON" : "OFF"); break;
    case 11: snprintf(o, n, "< %d / 10 >", musVol); break;
    case 12: snprintf(o, n, "< %d / 10 >", cryVol); break;
    default: snprintf(o, n, "< %d / 10 >", sfxVol); break;
    }
}
static int setLimit(int v) { return v < 0 ? 0 : v > 10 ? 10 : v; }
static void setChange(int r, int dir) {      /* dir: +1 / -1 / 0 = A (toggle, next, open) */
    switch (r) {
    case 0: theme = (theme + (dir ? dir : 1) + 5) % 5; initColors(); crySaveCfg(); break;
    case 1: bigText = bigText == 0 ? 2 : bigText == 2 ? 1 : 0; crySaveCfg(); break;
    case 2: if (!dir) syncCart(); break;
    case 3: autoSync = !autoSync; autoSave(); statusMsg = autoSync ? "The cartridge is read when the app starts" : "Auto-import is off"; break;
    case 4: if (!dir) syncFile(); break;
    case 5: if (!dir) backupCart(); break;
    case 6: if (!dir) marksExport(); break;
    case 7: if (!dir) marksImport(); break;
    case 8: cryOn = !cryOn; crySaveCfg(); break;
    case 9: sprPt = !sprPt; sprFixed = 1; sprApply(); autoSave(); break;
    case 10: if (menuSong >= 0) { menuSong = -1; crySaveCfg(); statusMsg = "Menu music is off"; } else statusMsg = "Pick a song in Music explorer: SELECT"; break;
    case 11: musVol = setLimit(dir ? musVol + dir : (musVol + 1) % 11); crySaveCfg(); break;
    case 12: cryVol = setLimit(dir ? cryVol + dir : (cryVol + 1) % 11); crySaveCfg(); cryLast = 0; cryWant = 25; break;
    default: sfxVol = setLimit(dir ? sfxVol + dir : (sfxVol + 1) % 11); crySaveCfg(); if (sndOk) sndGen(); break;
    }
}
static void drawSetTop(void) {
    C2D_TargetClear(topT, cBg);
    C2D_SceneBegin(topT); curScrW = 400;
    headerBar(25);
    T(8, 1, 0.7f, cText, "SETTINGS AND BACKUP");
    TC(200, 32, 0.6f, cGold, "Diamond, Pearl and Platinum Companion");
    TC(200, 56, 0.38f, cText, "A companion for Pokemon Diamond, Pearl and Platinum:");
    TC(200, 72, 0.38f, cText, "Pokedex, map data, daily events, music,");
    TC(200, 88, 0.38f, cText, "walkthrough and save info.");
    TC(200, 108, 0.36f, cDim, "Read your cartridge or import a save to see your own game.");
    if (svGen) {
        char nm[24]; g4text(svGen + svTrOff, 8, nm, sizeof nm);
        int jb = svGen[svTrOff + 0x1A], nb = 0; for (int i = 0; i != 8; i++) nb += (jb >> i) & 1;
        int np = svGen[svPartyOff - 4] > 6 ? 6 : svGen[svPartyOff - 4];
        C2D_DrawRectSolid(40, 134, Z_PANEL, 320, 70, cPanel);
        TC(200, 138, 0.5f, cText, "%s  (%s)", nm, svGame ? "Platinum" : "Diamond / Pearl");
        TC(200, 160, 0.4f, cText, "Play time %u:%02u   Party %d", (unsigned)rd16(svGen + svTrOff + 0x22), svGen[svTrOff + 0x24], np);
        TC(200, 178, 0.4f, cText, "Badges %d / 8   Dex %d seen %d caught", nb, svCount(0x44), svCount(4));
    } else TC(200, 160, 0.4f, cDim, "No game save loaded yet.");
}
static void drawSetBottom(void) {
    C2D_DrawRectSolid(0, 0, Z_PANEL, 320, 24, cRed);
    TC(160, 3, 0.5f, cText, "MENU   v%s", APP_VERSION);
    if (setCur < setScr) setScr = setCur;
    if (setCur >= setScr + 8) setScr = setCur - 7;
    for (int r = setScr; r < setScr + 8 && r < SET_ROWS; r++) {
        float y = (float)(27 + (r - setScr) * 17);
        C2D_DrawRectSolid(2, y, Z_ROW, 316, 16, r == setCur ? cCursor : cPanel);
        T(10, y, 0.42f, cText, "%s", setLbl[r]);
        char v[40]; setVal(r, v, sizeof v);
        TRF(310, y, 0.4f, 190, cGold, "%s", v);
    }
    if (SET_ROWS > 8) C2D_DrawRectSolid(317, 27.0f + 136.0f * (float)setScr / (float)SET_ROWS, Z_MARK, 3, 136.0f * 8.0f / (float)SET_ROWS, cDim);
    TF(6, 172, 0.36f, 308, cGC, "%s", statusMsg);
    TF(6, 200, 0.34f, 308, cText, "up/down: pick   A or left/right: change / run   B: close");
    TF(6, 214, 0.34f, 308, cDim, "CSV file: SD card /3ds/dppt_companion/dexmarks.csv");
}
static void setInput(u32 down, u32 rep) {
    if (down & KEY_B) { setOpen = 0; homeOpen = 1; return; }
    if (rep & KEY_DOWN) setCur = (setCur + 1) % SET_ROWS;
    if (rep & KEY_UP) setCur = (setCur + SET_ROWS - 1) % SET_ROWS;
    if (down & KEY_A) setChange(setCur, 0);
    if (rep & KEY_RIGHT) setChange(setCur, 1);
    if (rep & KEY_LEFT) setChange(setCur, -1);
    if (down & KEY_TOUCH) {
        touchPosition t; hidTouchRead(&t);
        if (t.py >= 27 && t.py < 27 + 8 * 17) { setCur = setScr + (t.py - 27) / 17; setChange(setCur, 0); }
    }
}
int main(void) {
    gfxInitDefault();
    romfsInit();
    C3D_Init(C3D_DEFAULT_CMDBUF_SIZE);
    C2D_Init(C2D_DEFAULT_MAX_OBJECTS);
    C2D_Prepare();
    topT = C2D_CreateScreenTarget(GFX_TOP, GFX_LEFT);
    botT = C2D_CreateScreenTarget(GFX_BOTTOM, GFX_LEFT);
    tbuf = C2D_TextBufNew(8192);
    initColors();
    quitReq = 0; homeOpen = 1;
    wtLoad();
    cryLoadCfg();
    initColors();
    soundInit();
    autoLoad(); svLoad();
    dxSprMask = sprPt ? 1 : 2; regApply();
    if (autoSync) startupSync();
    unusedKeep();
    while (aptMainLoop()) {
        hidScanInput();
        u32 down = hidKeysDown();
        u32 rep  = repeatKeys(down, hidKeysHeld());
        { static int lastTh = -9; int k = themeEff(); if (k != lastTh) { lastTh = k; initColors(); } }
        { circlePosition cp; hidCircleRead(&cp); static int cpT = 0; cpT++;
          static int lastMpCur = -9, lastMpMap = -9;
          if (mpCur != lastMpCur || mpMap != lastMpMap) { lastMpCur = mpCur; lastMpMap = mpMap; mpPanX = mpPanZ = 0; }
          if (mpOpen && !homeOpen && mpMap >= 0 && !mpFind) {
              if (cp.dx > 15 || cp.dx < -15) mpPanX += (float)cp.dx / 156.0f * 0.8f;
              if (cp.dy > 15 || cp.dy < -15) mpPanZ -= (float)cp.dy / 156.0f * 0.8f;
          } else if (mpOpen && !homeOpen && !(mpMap < 0 && mpWorld)) { cpT = 0; }
          else if (cp.dy > 40 || cp.dy < -40 || cp.dx > 40 || cp.dx < -40) {
              if (cpT % 6 == 1) { if (cp.dy > 40) rep |= KEY_UP; if (cp.dy < -40) rep |= KEY_DOWN; if (cp.dx > 40) rep |= KEY_RIGHT; if (cp.dx < -40) rep |= KEY_LEFT; }
          } else cpT = 0; }
        if (toastT > 0) toastT--;
        if (down & KEY_B) playSound(SND_BACK);
        else if (down & (KEY_A | KEY_X | KEY_Y | KEY_L | KEY_R | KEY_SELECT | KEY_TOUCH)) playSound(SND_OK);
        else if (rep & (KEY_UP | KEY_DOWN | KEY_LEFT | KEY_RIGHT)) playSound(SND_MOVE);
        if (firstOpen) { firstInput(down); }
        else if ((down & KEY_START) && !homeOpen) { dxToolsRet = 0; dxHomeRet = 0; dxOpen = 0; dxFromSave = 0; dxSave = 0; aboutOpen = 0; saveOpen = 0; gOpen = 0; gDet = 0; mpOpen = 0; wtOpen = 0; tlOpen = 0; setOpen = 0; homeOpen = 1; }
        if (quitReq) break;
        if (firstOpen) { }
        else if (homeOpen) homeInput(down, rep);
        else if (mpOpen) mapInput(down, rep);
        else if (wtOpen) walkInput(down, rep);
        else if (tlOpen) toolsInput(down, rep);
        else if (gOpen) gameInput(down, rep);
        else if (setOpen) setInput(down, rep);
        else if (saveOpen) saveInput(down);
        else if (aboutOpen) { if (down & (KEY_B | KEY_A)) { aboutOpen = 0; homeOpen = 1; } }
        else if (dxOpen) { dexInput(down, rep); if (dxToolsBack) { dxToolsBack = 0; tlOpen = 1; tlSub = 0; } }
        C2D_TextBufClear(tbuf);
        C3D_FrameBegin(C3D_FRAME_SYNCDRAW);
        if (firstOpen) drawFirstTop();
        else if (homeOpen) drawHomeTop();
        else if (mpOpen) drawMapTop();
        else if (wtOpen) drawWalkTop();
        else if (tlOpen) drawToolsTop();
        else if (gOpen) drawGameTop();
        else if (setOpen) drawSetTop();
        else if (saveOpen) drawSaveTop();
        else if (aboutOpen) drawAboutTop();
        else drawDexTop();
        if (firstOpen) { C2D_TargetClear(botT, cBg); C2D_SceneBegin(botT); curScrW = 320; drawFirstBottom(); }
        else if (homeOpen) { C2D_TargetClear(botT, cBg); C2D_SceneBegin(botT); curScrW = 320; drawHomeBottom(); }
        else if (mpOpen) { C2D_TargetClear(botT, cBg); C2D_SceneBegin(botT); curScrW = 320; drawMapBottom(); }
        else if (wtOpen) { C2D_TargetClear(botT, cBg); C2D_SceneBegin(botT); curScrW = 320; drawWalkBottom(); }
        else if (tlOpen) { C2D_TargetClear(botT, cBg); C2D_SceneBegin(botT); curScrW = 320; drawToolsBottom(); }
        else if (gOpen) { C2D_TargetClear(botT, cBg); C2D_SceneBegin(botT); curScrW = 320; drawGameBottom(); }
        else if (setOpen) { C2D_TargetClear(botT, cBg); C2D_SceneBegin(botT); curScrW = 320; drawSetBottom(); }
        else if (saveOpen) { C2D_TargetClear(botT, cBg); C2D_SceneBegin(botT); curScrW = 320; drawSaveBottom(); }
        else if (aboutOpen) { C2D_TargetClear(botT, cBg); C2D_SceneBegin(botT); curScrW = 320; drawAboutBottom(); }
        else { C2D_TargetClear(botT, cBg2); C2D_SceneBegin(botT); curScrW = 320; drawDexBottom(); }
        C3D_FrameEnd(0);
        cryFrame();
        musFrame();
        { static int menuTry = 0;
          int onHome = homeOpen && menuSong >= 0 && musVol > 0;
          if (!homeOpen) menuTry = 0;
          if (musOk && !(tlOpen && tlSub == 5) && !onHome) musCloseScreen();
          else if (onHome && !musOk && !menuTry) { menuTry = 1; musOpenScreen(); if (musOk && menuSong < mPk.nSong) musPlay(menuSong); else if (musOk) musCloseScreen(); }
          else if (onHome && musOk && musEnded && !mPl->playing && mPl->cPos >= mPl->cN) musPlay(menuSong); }
    }
    musCloseScreen();
    cryExit();
    C2D_TextBufDelete(tbuf);
    C2D_Fini();
    C3D_Fini();
    romfsExit();
    gfxExit();
    return 0;
}
