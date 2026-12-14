/* sdseq.h - small Nintendo DS (SDAT) sequence player: SSEQ + SBNK + SWAR -> stereo 16 bit.
   Single header, no platform dependencies. Pack format "PWM1" is built by mkpack.py. */
#ifndef SDSEQ_H
#define SDSEQ_H
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

#define SD_RATE   24000
#define SD_MAXV   20
#define SD_MAXTR  16
#define SD_UPS    192          /* engine updates per second */

typedef struct { int16_t *pcm; int n, loopStart, loop, rate; } sd_wave;
typedef struct { sd_wave *w; int n; } sd_war;

typedef struct {
    const uint8_t *buf; size_t size;
    int nSong, nBank, nWar;
    const uint8_t *songTab, *bankTab, *warTab;
} sd_pack;

typedef struct { int t, swav, swar, note, a, d, s, r, pan; } sd_region;

typedef struct {
    int on;                 /* 0 free, 1 playing */
    int track, key;
    int type;               /* 1 pcm, 2 psg, 3 noise */
    sd_wave *w; int64_t posq; double lastSemis, lastRatio; int semisOk;
    int baseNote, duty; uint32_t lfsr; double phase;
    int state;              /* 0 attack 1 decay 2 sustain 3 release */
    int ampl, aRate, dRate, sLevel, rRate;
    int remain;             /* ticks until release, <0 = held (tie) */
    int tied;
    float velGain; int ipan;
    double sweep, sweepStep;   /* pitch sweep in 1/64 semitone */
    float lfoPhase; int lfoDelay;
    int gLq, gRq;           /* gain (Q14) at the end of the previous block */
    double step; int32_t stepq;
    int age;
} sd_voice;

typedef struct {
    int active, ended;
    int pos, wait;
    int prog, vol, expr, pan, bend, bendRange, transpose, prio;
    int noteWait, tie, portaOn, portaKey, portaTime;
    int modType, modDepth, modSpeed, modRange, modDelay;
    int ea, ed, es, er;     /* envelope overrides, -1 = instrument */
    int sweep;
    int sp; struct { int type, pos, cnt; } stk[5];
    int cond, lastVoice, lastKey;
    int blocked;
} sd_track;

typedef struct {
    sd_pack *pk; int song, bank;
    const uint8_t *sq; size_t sqSize; const uint8_t *seqData;
    const uint8_t *bnk; const uint8_t *war[4]; int warIdx[4];
    sd_war wars[64];
    sd_track tr[SD_MAXTR];
    sd_voice v[SD_MAXV];
    int16_t vars[32];
    int tempo, tempoAcc, mvol, seqVol;
    int playing, finished, muteMask;
    int accUpd;             /* sample accumulator for the 192 Hz update */
    unsigned rng;
    long ticks, updates;
    int unknownCmd[256];
    int usedVoices;
    float peak;
    int32_t *bufL, *bufR; int bufN; float lim;
    int16_t cbuf[1100]; int cPos, cN;
    long samples;
} sd_player;

/* ---------------- little helpers ---------------- */
static inline uint32_t sd_u32(const uint8_t *p) { return p[0] | (p[1] << 8) | (p[2] << 16) | ((uint32_t)p[3] << 24); }
static inline uint32_t sd_u16(const uint8_t *p) { return p[0] | (p[1] << 8); }

static float sd_dbTab[724];
static int sd_dbInit;
static void sd_initTabs(void) {
    if (sd_dbInit) return;
    for (int i = 0; i <= 723; i++) sd_dbTab[i] = powf(10.0f, -(i * 96.0f / 723.0f) / 20.0f);
    sd_dbTab[723] = 0;
    sd_dbInit = 1;
}

static int sd_open(sd_pack *pk, const uint8_t *buf, size_t size) {
    if (size < 16 || memcmp(buf, "PWM1", 4)) return 0;
    pk->buf = buf; pk->size = size;
    pk->nSong = sd_u16(buf + 4); pk->nBank = sd_u16(buf + 6); pk->nWar = sd_u16(buf + 8);
    pk->songTab = buf + 16;
    pk->bankTab = pk->songTab + 52 * pk->nSong;
    pk->warTab = pk->bankTab + 16 * pk->nBank;
    return 1;
}
static __attribute__((unused)) const char *sd_songName(const sd_pack *pk, int i) { return (const char *)(pk->songTab + 52 * i); }
static __attribute__((unused)) int sd_songCat(const sd_pack *pk, int i) { return pk->songTab[52 * i + 43]; }

/* ---------------- waves ---------------- */
static const int sd_stepTab[89] = {
    7,8,9,10,11,12,13,14,16,17,19,21,23,25,28,31,34,37,41,45,50,55,60,66,73,80,88,97,107,118,130,143,157,173,190,209,230,253,279,307,
    337,371,408,449,494,544,598,658,724,796,876,963,1060,1166,1282,1411,1552,1707,1878,2066,2272,2499,2749,3024,3327,3660,4026,
    4428,4871,5358,5894,6484,7132,7845,8630,9493,10442,11487,12635,13899,15289,16818,18500,20350,22385,24623,27086,29794,32767 };
static const int sd_idxTab[8] = { -1, -1, -1, -1, 2, 4, 6, 8 };

static sd_wave *sd_getWave(sd_player *p, int slot, int idx) {
    sd_war *W = &p->wars[slot];
    const uint8_t *f = p->war[slot];
    if (!f) return NULL;
    int n = (int)sd_u32(f + 0x38);
    if (idx < 0 || idx >= n) return NULL;
    if (!W->w) { W->w = (sd_wave *)calloc(n, sizeof(sd_wave)); W->n = n; }
    if (!W->w) return NULL;
    sd_wave *w = &W->w[idx];
    if (w->pcm) return w;
    if (w->n == -1) return NULL;
    const uint8_t *s = f + sd_u32(f + 0x3C + 4 * idx);
    int type = s[0], loop = s[1], rate = sd_u16(s + 2), ls = sd_u16(s + 6), len = (int)sd_u32(s + 8);
    const uint8_t *d = s + 12;
    int words = ls + len, cnt, lst;
    if (words <= 0 || words > (1 << 22)) { w->n = -1; return NULL; }
    int16_t *o;
    if (type == 0) { cnt = words * 4; lst = ls * 4; o = (int16_t *)malloc(sizeof(int16_t) * (cnt + 2)); if (!o) { w->n = -1; return NULL; } for (int i = 0; i < cnt; i++) o[i] = (int16_t)((int8_t)d[i] << 8); }
    else if (type == 1) { cnt = words * 2; lst = ls * 2; o = (int16_t *)malloc(sizeof(int16_t) * (cnt + 2)); if (!o) { w->n = -1; return NULL; } for (int i = 0; i < cnt; i++) o[i] = (int16_t)sd_u16(d + 2 * i); }
    else {
        cnt = (words - 1) * 8; lst = (ls - 1) * 8; if (lst < 0) lst = 0;
        o = (int16_t *)malloc(sizeof(int16_t) * (cnt + 2));
        if (!o) { w->n = -1; return NULL; }
        int pred = (int16_t)sd_u16(d), idxs = sd_u16(d + 2) & 0x7F; if (idxs > 88) idxs = 88;
        int k = 0;
        for (int b = 0; b < (words - 1) * 4; b++) {
            int by = d[4 + b];
            for (int h = 0; h < 2; h++) {
                int nib = (by >> (4 * h)) & 15, st = sd_stepTab[idxs], df = st >> 3;
                if (nib & 1) df += st >> 2;
                if (nib & 2) df += st >> 1;
                if (nib & 4) df += st;
                if (nib & 8) pred -= df; else pred += df;
                if (pred > 32767) pred = 32767;
                if (pred < -32767) pred = -32767;
                idxs += sd_idxTab[nib & 7]; if (idxs < 0) idxs = 0; if (idxs > 88) idxs = 88;
                o[k++] = (int16_t)pred;
            }
        }
    }
    if (lst >= cnt) lst = 0;
    o[cnt] = o[loop ? lst : cnt - 1]; o[cnt + 1] = o[cnt];
    w->pcm = o; w->n = cnt; w->loopStart = lst; w->loop = loop; w->rate = rate ? rate : 8000;
    return w;
}
static void sd_freeWaves(sd_player *p) {
    for (int s = 0; s < 64; s++) {
        sd_war *W = &p->wars[s];
        if (W->w) { for (int i = 0; i < W->n; i++) free(W->w[i].pcm); free(W->w); }
        W->w = NULL; W->n = 0;
    }
}

/* ---------------- bank lookup ---------------- */
static int sd_findRegion(sd_player *p, int prog, int key, sd_region *r) {
    const uint8_t *b = p->bnk; if (!b) return 0;
    int n = (int)sd_u32(b + 0x38);
    if (prog < 0 || prog >= n) return 0;
    int t = b[0x3C + 4 * prog], off = (int)sd_u16(b + 0x3D + 4 * prog);
    const uint8_t *q;
    if (t == 0) return 0;
    if (t < 16) { q = b + off; r->t = t; }
    else if (t == 16) {
        int lo = b[off], hi = b[off + 1];
        if (key < lo || key > hi) return 0;
        q = b + off + 2 + 12 * (key - lo); r->t = (int)sd_u16(q); q += 2;
    } else if (t == 17) {
        int k = 0;
        while (k < 8 && b[off + k] && key > b[off + k]) k++;
        if (k >= 8 || !b[off + k]) return 0;
        q = b + off + 8 + 12 * k; r->t = (int)sd_u16(q); q += 2;
    } else return 0;
    if (r->t < 1 || r->t > 3) return 0;
    r->swav = (int)sd_u16(q); r->swar = (int)sd_u16(q + 2); r->note = q[4];
    r->a = q[5]; r->d = q[6]; r->s = q[7]; r->r = q[8]; r->pan = q[9];
    return 1;
}

/* ---------------- envelope conversions ---------------- */
static int sd_cnvAttack(int a) {
    static const uint8_t lut[19] = { 0x00,0x01,0x05,0x0E,0x1A,0x26,0x33,0x3F,0x49,0x54,0x5C,0x64,0x6D,0x74,0x7B,0x7F,0x84,0x89,0x8F };
    if (a & 0x80) a = 0;
    if (a >= 109) return lut[127 - a];
    return 255 - a;
}
static int sd_cnvFall(int f) {
    if (f & 0x80) f = 0;
    if (f == 0x7F) return 0xFFFF;
    if (f == 0x7E) return 0x3C00;
    if (f < 0x32) return (f << 1) + 1;
    return 0x1E00 / (0x7E - f);
}
static int sd_cnvSust(int s) {
    if (s & 0x80) s = 127;
    if (s <= 0) return -92544;
    float db = 40.0f * log10f(s / 127.0f);              /* squared law */
    int u = (int)(db * 723.0f / 96.0f * 128.0f);
    return u < -92544 ? -92544 : u;
}

/* ---------------- voices ---------------- */
static void sd_voiceRelease(sd_voice *v) { if (v->on && v->state != 3) v->state = 3; }

static sd_voice *sd_allocVoice(sd_player *p, int prio) {
    sd_voice *best = NULL; int bestScore = 1 << 30;
    for (int i = 0; i < SD_MAXV; i++) {
        sd_voice *v = &p->v[i];
        if (!v->on) return v;
        int score = (v->state == 3 ? 0 : 1000000) + (v->ampl >> 7) * 100 + (1000 - (v->age < 1000 ? v->age : 1000));
        score = (v->state == 3 ? 0 : 1 << 20) + (v->state == 3 ? (v->ampl >> 7) : 0) - v->age / 8;
        (void)prio;
        if (score < bestScore) { bestScore = score; best = v; }
    }
    return best;
}

static int sd_rndRange(sd_player *p, int lo, int hi) {
    p->rng = p->rng * 1664525u + 1013904223u;
    if (hi < lo) { int t = lo; lo = hi; hi = t; }
    return lo + (int)((p->rng >> 8) % (unsigned)(hi - lo + 1));
}

static void sd_noteOn(sd_player *p, int ti, int key, int vel, int dur) {
    sd_track *t = &p->tr[ti];
    key += t->transpose; if (key < 0) key = 0; if (key > 127) key = 127;
    /* tie: continue the last note instead of retriggering */
    if (t->tie && t->lastVoice >= 0) {
        sd_voice *lv = &p->v[t->lastVoice];
        if (lv->on && lv->track == ti && lv->state != 3 && lv->tied) {
            if (t->portaOn) { lv->sweep = (t->lastKey - key) * 64.0; }
            lv->key = key; lv->remain = dur; lv->velGain = (vel / 127.0f) * (vel / 127.0f);
            t->lastKey = key; return;
        }
    }
    if (p->muteMask & (1 << ti)) { t->lastKey = key; return; }
    sd_region r;
    if (!sd_findRegion(p, t->prog, key, &r)) { t->lastKey = key; return; }
    sd_wave *w = NULL;
    if (r.t == 1) {
        if (r.swar < 0 || r.swar > 3) return;
        w = sd_getWave(p, r.swar, r.swav); if (!w) return;
    }
    sd_voice *v = sd_allocVoice(p, t->prio);
    memset(v, 0, sizeof *v);
    v->on = 1; v->track = ti; v->key = key; v->type = r.t; v->w = w; v->baseNote = r.note; v->duty = r.swav & 7;
    v->lfsr = 0x7FFF; v->state = 0; v->ampl = -92544;
    int a = t->ea >= 0 ? t->ea : r.a, d = t->ed >= 0 ? t->ed : r.d, s = t->es >= 0 ? t->es : r.s, rr = t->er >= 0 ? t->er : r.r;
    v->aRate = sd_cnvAttack(a); v->dRate = sd_cnvFall(d); v->sLevel = sd_cnvSust(s); v->rRate = sd_cnvFall(rr);
    if (v->aRate == 0) { v->ampl = 0; v->state = 1; }
    v->remain = dur; v->tied = t->tie;
    v->velGain = (vel / 127.0f) * (vel / 127.0f);
    v->ipan = r.pan;
    v->lfoDelay = t->modDelay;
    v->gLq = v->gRq = -1;
    if (t->portaOn && t->lastKey >= 0) v->sweep = (t->lastKey - key) * 64.0;
    if (t->sweep) v->sweep += t->sweep;
    if (v->sweep != 0) {
        double len;
        if (t->portaOn && t->portaTime) len = (double)t->portaTime * t->portaTime * (fabs(v->sweep) / 64.0) / 16.0 * 0.05;   /* updates */
        else len = (double)dur * (p->tempo ? 240.0 / p->tempo : 2.0);
        if (len < 1) len = 1;
        v->sweepStep = v->sweep / len;
        if (t->portaOn && t->portaTime) v->sweepStep = v->sweep / ((double)(t->portaTime * t->portaTime) * 0.5 + 1.0);
    }
    t->lastVoice = (int)(v - p->v); t->lastKey = key;
}

/* ---------------- sequence commands ---------------- */
static int sd_rdVar(const uint8_t *d, int *pos) {
    int v = 0, b;
    do { b = d[(*pos)++]; v = (v << 7) | (b & 0x7F); } while (b & 0x80);
    return v;
}

static void sd_trackReset(sd_track *t, int pos) {
    memset(t, 0, sizeof *t);
    t->active = 1; t->pos = pos; t->vol = 127; t->expr = 127; t->pan = 64; t->bendRange = 2; t->prio = 64;
    t->noteWait = 1; t->modSpeed = 16; t->modRange = 1;
    t->ea = t->ed = t->es = t->er = -1; t->lastVoice = -1; t->lastKey = -1; t->cond = 1;
}

static void sd_execTrack(sd_player *p, int ti) {
    sd_track *t = &p->tr[ti];
    const uint8_t *d = p->seqData; int lim = (int)(p->sqSize - (p->seqData - p->sq));
    int guard = 0;
    while (t->active && !t->ended && t->wait == 0 && guard++ < 2000) {
        if (t->pos < 0 || t->pos >= lim) { t->ended = 1; break; }
        int c = d[t->pos++];
        int pm = 0, plo = 0, phi = 0, skip = 0;
        while (c == 0xA0 || c == 0xA1 || c == 0xA2) {
            if (c == 0xA0) { pm = 1; }       /* range follows the command's own args */
            else if (c == 0xA1) { pm = 2; }
            else skip = !t->cond;
            if (t->pos >= lim) { t->ended = 1; return; }
            c = d[t->pos++];
        }
        /* fetch the last argument (with the modifier applied) */
#define RD8()  (t->pos < lim ? d[t->pos++] : 0)
#define RD16() (t->pos + 1 < lim ? (t->pos += 2, (int16_t)(d[t->pos - 2] | (d[t->pos - 1] << 8))) : (t->pos = lim, 0))
#define RD24() (t->pos + 2 < lim ? (t->pos += 3, d[t->pos - 3] | (d[t->pos - 2] << 8) | (d[t->pos - 1] << 16)) : (t->pos = lim, 0))
#define LASTARG(kind, rawexpr) (pm == 1 ? (plo = RD16(), phi = RD16(), sd_rndRange(p, plo, phi)) : pm == 2 ? (int)p->vars[RD8() & 31] : (int)(rawexpr))
        if (c < 0x80) {
            int vel = RD8(); if (vel > 127) vel = 127;
            int dur = LASTARG(0, sd_rdVar(d, &t->pos));
            if (!skip) {
                sd_noteOn(p, ti, c, vel, dur);
                if (t->noteWait) t->wait = dur;
            }
            continue;
        }
        switch (c) {
        case 0x80: { int dur = LASTARG(0, sd_rdVar(d, &t->pos)); if (!skip) t->wait = dur; break; }
        case 0x81: { int v = LASTARG(0, sd_rdVar(d, &t->pos)); if (!skip) t->prog = v; break; }
        case 0x93: { int tn = RD8(); int off = RD24(); if (!skip && tn < SD_MAXTR && !p->tr[tn].active) sd_trackReset(&p->tr[tn], off); break; }
        case 0x94: { int off = RD24(); if (!skip) t->pos = off; break; }
        case 0x95: { int off = RD24(); if (!skip && t->sp < 5) { t->stk[t->sp].type = 0; t->stk[t->sp].pos = t->pos; t->sp++; t->pos = off; } break; }
        case 0xFD: if (!skip) { int k = t->sp - 1; while (k >= 0 && t->stk[k].type != 0) k--; if (k >= 0) { t->pos = t->stk[k].pos; t->sp = k; } else t->ended = 1; } break;
        case 0xD4: { int cnt = LASTARG(0, RD8()); if (!skip && t->sp < 5) { t->stk[t->sp].type = 1; t->stk[t->sp].pos = t->pos; t->stk[t->sp].cnt = cnt; t->sp++; } break; }
        case 0xFC: if (!skip) {
            int k = t->sp - 1; while (k >= 0 && t->stk[k].type != 1) k--;
            if (k >= 0) {
                if (t->stk[k].cnt) { if (--t->stk[k].cnt == 0) t->sp = k; else { t->pos = t->stk[k].pos; t->sp = k + 1; } }
                else { t->pos = t->stk[k].pos; t->sp = k + 1; }
            } } break;
        case 0xFE: RD16(); break;
        case 0xFF: t->ended = 1; break;
        case 0xC0: { int v = LASTARG(0, RD8()); if (!skip) t->pan = v; break; }
        case 0xC1: { int v = LASTARG(0, RD8()); if (!skip) t->vol = v; break; }
        case 0xC2: { int v = LASTARG(0, RD8()); if (!skip) p->mvol = v; break; }
        case 0xC3: { int v = LASTARG(0, (int8_t)RD8()); if (!skip) t->transpose = v; break; }
        case 0xC4: { int v = LASTARG(0, (int8_t)RD8()); if (!skip) t->bend = v; break; }
        case 0xC5: { int v = LASTARG(0, RD8()); if (!skip) t->bendRange = v; break; }
        case 0xC6: { int v = LASTARG(0, RD8()); if (!skip) t->prio = v; break; }
        case 0xC7: { int v = LASTARG(0, RD8()); if (!skip) t->noteWait = v; break; }
        case 0xC8: { int v = LASTARG(0, RD8()); if (!skip) { t->tie = v; if (!v && t->lastVoice >= 0) { sd_voice *lv = &p->v[t->lastVoice]; if (lv->on && lv->track == ti) lv->tied = 0; } } break; }
        case 0xC9: { int v = LASTARG(0, RD8()); if (!skip) { t->portaKey = v; t->lastKey = v + t->transpose; t->portaOn = 1; } break; }
        case 0xCA: { int v = LASTARG(0, RD8()); if (!skip) t->modDepth = v; break; }
        case 0xCB: { int v = LASTARG(0, RD8()); if (!skip) t->modSpeed = v; break; }
        case 0xCC: { int v = LASTARG(0, RD8()); if (!skip) t->modType = v; break; }
        case 0xCD: { int v = LASTARG(0, RD8()); if (!skip) t->modRange = v; break; }
        case 0xCE: { int v = LASTARG(0, RD8()); if (!skip) t->portaOn = v; break; }
        case 0xCF: { int v = LASTARG(0, RD8()); if (!skip) t->portaTime = v; break; }
        case 0xD0: { int v = LASTARG(0, RD8()); if (!skip) t->ea = v; break; }
        case 0xD1: { int v = LASTARG(0, RD8()); if (!skip) t->ed = v; break; }
        case 0xD2: { int v = LASTARG(0, RD8()); if (!skip) t->es = v; break; }
        case 0xD3: { int v = LASTARG(0, RD8()); if (!skip) t->er = v; break; }
        case 0xD5: { int v = LASTARG(0, RD8()); if (!skip) t->expr = v; break; }
        case 0xD6: RD8(); break;
        case 0xE0: { int v = LASTARG(0, RD16()); if (!skip) t->modDelay = v; break; }
        case 0xE1: { int v = LASTARG(0, RD16()); if (!skip && v > 0) p->tempo = v; break; }
        case 0xE3: { int v = LASTARG(0, RD16()); if (!skip) t->sweep = v; break; }
        default:
            if (c >= 0xB0 && c <= 0xBD) {
                int var = RD8() & 31; int v = LASTARG(0, RD16());
                if (skip) break;
                int16_t *x = &p->vars[var];
                switch (c) {
                case 0xB0: *x = (int16_t)v; break; case 0xB1: *x += v; break; case 0xB2: *x -= v; break; case 0xB3: *x *= v; break;
                case 0xB4: if (v) *x /= v; break;
                case 0xB5: if (v >= 0) *x = (int16_t)(*x << v); else *x = (int16_t)(*x >> -v); break;
                case 0xB6: { int neg = v < 0; int m = neg ? -v : v; int r = sd_rndRange(p, 0, m); *x = (int16_t)(neg ? -r : r); break; }
                case 0xB8: t->cond = (*x == v); break; case 0xB9: t->cond = (*x >= v); break; case 0xBA: t->cond = (*x > v); break;
                case 0xBB: t->cond = (*x <= v); break; case 0xBC: t->cond = (*x < v); break; case 0xBD: t->cond = (*x != v); break;
                }
            } else { p->unknownCmd[c]++; t->ended = 1; }
        }
    }
}

static int sd_tick(sd_player *p) {
    int alive = 0;
    for (int i = 0; i < SD_MAXV; i++) {
        sd_voice *v = &p->v[i];
        if (v->on && v->remain > 0 && --v->remain == 0) { v->tied = 0; sd_voiceRelease(v); }
    }
    for (int i = 0; i < SD_MAXTR; i++) {
        sd_track *t = &p->tr[i];
        if (!t->active || t->ended) continue;
        if (t->wait > 0) t->wait--;
        if (t->wait == 0) sd_execTrack(p, i);
        if (!t->ended) alive++;
    }
    p->ticks++;
    return alive;
}

/* ---------------- setup ---------------- */
static void sd_stop(sd_player *p) {
    p->playing = 0;
    for (int i = 0; i < SD_MAXV; i++) p->v[i].on = 0;
    sd_freeWaves(p);
}

static int sd_start(sd_player *p, sd_pack *pk, int song) {
    sd_initTabs();
    int keepMask = p->muteMask; sd_stop(p);
    int32_t *bl = p->bufL, *br = p->bufR; int bn = p->bufN;
    memset(p, 0, sizeof *p);
    p->bufL = bl; p->bufR = br; p->bufN = bn; p->muteMask = keepMask;
    if (song < 0 || song >= pk->nSong) return 0;
    p->pk = pk; p->song = song;
    const uint8_t *sr = pk->songTab + 52 * song;
    int bank = sd_u16(sr + 40), vol = sr[42];
    uint32_t off = sd_u32(sr + 44), sz = sd_u32(sr + 48);
    p->sq = pk->buf + off; p->sqSize = sz;
    if (sz < 0x20 || memcmp(p->sq, "SSEQ", 4)) return 0;
    p->seqData = p->sq + sd_u32(p->sq + 0x18);
    const uint8_t *br2 = pk->bankTab + 16 * bank;
    p->bnk = pk->buf + sd_u32(br2); p->bank = bank;
    for (int i = 0; i < 4; i++) {
        int w = sd_u16(br2 + 8 + 2 * i);
        p->war[i] = (w < pk->nWar) ? pk->buf + sd_u32(pk->warTab + 8 * w) : NULL;
        p->warIdx[i] = w;
    }
    p->seqVol = vol; p->mvol = 127; p->tempo = 120; p->rng = 12345 + song;
    for (int i = 0; i < 32; i++) p->vars[i] = 0;
    for (int i = 0; i < SD_MAXTR; i++) p->tr[i].ended = 1;
    sd_trackReset(&p->tr[0], 0);
    p->playing = 1; p->finished = 0; p->tempoAcc = 0; p->lim = 1.0f;
    return 1;
}

/* ---------------- rendering ---------------- */

static void sd_update(sd_player *p) {
    p->tempoAcc += p->tempo;
    int alive = 1;
    while (p->tempoAcc >= 240) { p->tempoAcc -= 240; alive = sd_tick(p); }
    int act = 0;
    for (int i = 0; i < SD_MAXV; i++) {
        sd_voice *v = &p->v[i];
        if (!v->on) continue;
        act++; v->age++;
        switch (v->state) {
        case 0: v->ampl = (int)(((int64_t)v->ampl * v->aRate) / 256); if (v->ampl >= -1) { v->ampl = 0; v->state = 1; } break;
        case 1: v->ampl -= v->dRate; if (v->ampl <= v->sLevel) { v->ampl = v->sLevel; v->state = 2; } break;
        case 2: break;
        case 3: v->ampl -= v->rRate; break;
        }
        if (v->ampl <= -92544 || (v->state == 3 && v->ampl < -56000)) { v->on = 0; continue; }
    }
    p->usedVoices = act;
    if (!alive && act == 0) p->finished = 1;
}

/* run one engine update and mix n samples (integer mixing: the 3DS CPU is slow with floats) */
static void sd_mixBlock(sd_player *p, int32_t *L, int32_t *R, int n) {
    memset(L, 0, sizeof(int32_t) * n); memset(R, 0, sizeof(int32_t) * n);
    for (int vi = 0; vi < SD_MAXV; vi++) {
        sd_voice *v = &p->v[vi];
        if (!v->on) continue;
        sd_track *t = &p->tr[v->track];
        double semis = (v->key - (v->type == 1 ? v->baseNote : 69)) + t->bend * (double)t->bendRange / 128.0;
        double lfo = 0; float volMod = 1, panMod = 0;
        if (t->modDepth) {
            if (v->lfoDelay > 0) v->lfoDelay--;      /* delay counts engine updates */
            else {
                v->lfoPhase += 0.375f * t->modSpeed / SD_UPS; if (v->lfoPhase >= 1) v->lfoPhase -= 1;
                float sn = sinf(v->lfoPhase * 6.2831853f);
                float amt = sn * t->modDepth * t->modRange / 128.0f;
                if (t->modType == 0) lfo = amt; else if (t->modType == 1) volMod = 1 + amt * 0.5f; else panMod = amt * 32;
            }
        }
        if (v->sweep != 0) { v->sweep -= v->sweepStep; if ((v->sweepStep > 0 && v->sweep < 0) || (v->sweepStep < 0 && v->sweep > 0) || v->sweepStep == 0) { v->sweep = 0; } }
        semis += lfo + v->sweep / 64.0;
        if (!v->semisOk || semis != v->lastSemis) {
            v->lastRatio = pow(2.0, semis / 12.0); v->lastSemis = semis; v->semisOk = 1;
            if (v->type == 1) { v->step = v->w->rate * v->lastRatio / SD_RATE; v->stepq = (int32_t)(v->step * 65536.0); }
            else v->step = 440.0 * v->lastRatio * 8.0 / SD_RATE;
        }
        float envg = sd_dbTab[(-v->ampl) >> 7 > 723 ? 723 : (-v->ampl) >> 7];
        float tv = t->vol / 127.0f, te = t->expr / 127.0f, mv = p->mvol / 127.0f, sv = p->seqVol / 127.0f;
        float g = envg * v->velGain * tv * tv * te * te * mv * mv * sv * sv * volMod;
        int pan = (t->pan - 64) + (v->ipan - 64) + 64 + (int)panMod;
        if (pan < 0) pan = 0;
        if (pan > 127) pan = 127;
        int glq = (int)(g * (127 - pan) / 127.0f * 2.0f * 16384.0f), grq = (int)(g * pan / 127.0f * 2.0f * 16384.0f);
        if (glq > 32767) glq = 32767;
        if (grq > 32767) grq = 32767;
        if (v->gLq < 0) { v->gLq = glq; v->gRq = grq; }
        int32_t cl = v->gLq * 64, cr = v->gRq * 64, dl = ((glq - v->gLq) * 64) / n, dr = ((grq - v->gRq) * 64) / n;
        if (v->type == 1) {
            sd_wave *w = v->w; int64_t pos = v->posq; int32_t step = v->stepq;
            const int16_t *pcm = w->pcm; int64_t endq = (int64_t)w->n << 16;
            for (int i = 0; i < n; i++) {
                if (pos >= endq) {
                    if (w->loop) { int64_t span = endq - ((int64_t)w->loopStart << 16); if (span <= 0) { v->on = 0; break; } pos -= span * ((pos - ((int64_t)w->loopStart << 16)) / span); if (pos >= endq) pos = endq - 65536; }
                    else { v->on = 0; break; }
                }
                int ip = (int)(pos >> 16), fr = (int)(pos & 0xFFFF);
                int s0 = pcm[ip], s = s0 + (((pcm[ip + 1] - s0) * (fr >> 4)) >> 12);
                cl += dl; cr += dr;
                L[i] += (s * (cl >> 6)) >> 14; R[i] += (s * (cr >> 6)) >> 14;
                pos += step;
            }
            v->posq = pos;
        } else if (v->type == 2) {
            double ph = v->phase, step = v->step; int hi = (v->duty & 7) + 1;
            for (int i = 0; i < n; i++) {
                int idx = (int)ph & 7;
                int s = (idx < hi && hi < 8) ? 16384 : -16384;
                cl += dl; cr += dr; L[i] += (s * (cl >> 6)) >> 14; R[i] += (s * (cr >> 6)) >> 14;
                ph += step; if (ph >= 8) ph -= 8;
            }
            v->phase = ph;
        } else {
            double ph = v->phase, step = v->step; uint32_t lf = v->lfsr; int s = (lf & 1) ? -16384 : 16384;
            for (int i = 0; i < n; i++) {
                ph += step; while (ph >= 1) { ph -= 1; uint32_t bt = lf & 1; lf >>= 1; if (bt) lf ^= 0x6000; s = bt ? -16384 : 16384; }
                cl += dl; cr += dr; L[i] += (s * (cl >> 6)) >> 14; R[i] += (s * (cr >> 6)) >> 14;
            }
            v->phase = ph; v->lfsr = lf;
        }
        v->gLq = glq; v->gRq = grq;
    }
}

/* fill 'frames' stereo frames; returns 1 while the song is still sounding */
static int sd_render(sd_player *p, int16_t *out, int frames) {
    if (p->bufN < 512) {
        free(p->bufL); free(p->bufR); p->bufN = 512; p->bufL = (int32_t *)malloc(sizeof(int32_t) * 512); p->bufR = (int32_t *)malloc(sizeof(int32_t) * 512);
    }
    int done = 0;
    while (done < frames) {
        if (p->cPos < p->cN) {
            int k = p->cN - p->cPos; if (k > frames - done) k = frames - done;
            memcpy(out + 2 * done, p->cbuf + 2 * p->cPos, sizeof(int16_t) * 2 * k);
            p->cPos += k; done += k; continue;
        }
        if (!p->playing) { for (int i = done; i < frames; i++) out[2 * i] = out[2 * i + 1] = 0; return 0; }
        p->accUpd += SD_RATE;
        int n = p->accUpd / SD_UPS; p->accUpd -= n * SD_UPS;
        if (n > 512) n = 512;
        sd_update(p);
        sd_mixBlock(p, p->bufL, p->bufR, n);
        /* smooth limiter: never distorts, only turns the level down (fast) and back up (slowly) */
        int pk = 0;
        for (int i = 0; i < n; i++) { int a = p->bufL[i] < 0 ? -p->bufL[i] : p->bufL[i], b = p->bufR[i] < 0 ? -p->bufR[i] : p->bufR[i]; if (a > pk) pk = a; if (b > pk) pk = b; }
        float pkf = pk / 32768.0f, lim0 = p->lim, lim1 = lim0;
        if (pkf > p->peak) p->peak = pkf;
        if (pkf * lim0 > 0.9f) lim1 = 0.9f / pkf; else lim1 = lim0 + (1.0f - lim0) * 0.004f;
        p->lim = lim1;
        if (lim1 < lim0) lim0 = lim1;          /* turn down at once, so a loud block can never clip */
        float cur = lim0 * 32767.0f / 32768.0f, d = (lim1 - lim0) * 32767.0f / 32768.0f / n;
        for (int i = 0; i < n; i++) {
            cur += d;
            int li = (int)(p->bufL[i] * cur), ri = (int)(p->bufR[i] * cur);
            p->cbuf[2 * i] = (int16_t)(li > 32767 ? 32767 : li < -32768 ? -32768 : li);
            p->cbuf[2 * i + 1] = (int16_t)(ri > 32767 ? 32767 : ri < -32768 ? -32768 : ri);
        }
        p->cPos = 0; p->cN = n; p->samples += n;
        if (p->finished) p->playing = 0;
    }
    return p->playing || p->cPos < p->cN;
}
#endif
