// Elixir - FL DS's wavetable synth plugin.
//
// The DS can't run a full wavetable synth live on every voice, so Elixir
// "bounces" each patch into a sample: an attack/decay section followed by a
// seamless sustain loop. The hardware then plays that sample at any pitch and
// loops it for as long as the note is held.
//
// To make the loop seamless, every oscillator, unison voice and LFO runs at an
// exact whole number of cycles per loop (L = 8192 samples), so the sustain
// section repeats perfectly.
#include "flds.h"
#include <math.h>
#include <stdlib.h>

#define SR      16744          // render rate: C5 (key 60) = 128 cycles per loop
#define LOOP    8192
#define WARM    1024
#define MAXDEC  32768
#define MAXLEN  (MAXDEC + WARM + LOOP)
#define BASEK   128            // cycles per loop for the root note
#define BLK     16

volatile int synth_busy;

typedef struct { s16* buf[2]; Inst inst[2]; int cur; } SynthCh;
static SynthCh sc[NCH];

const Patch PRESETS[NPRESET] = {
    //  name          aTb aPos aLv aSm aU aD  bOn bTb bPos bLv bSm bU bD  sub nse  fT cut res fEnv drv  atk dec sus e2A e2D  lSh lRt lDs lAm  vol
    {"Init",          0,  0,  110, 24, 1, 0,  0,  0,  0,  80, 24, 1, 0,  0,  0,   0, 127, 0, 64, 0,   0, 30, 127, 0, 30,  0, 0, 0, 0,  110, {0}},
    {"Supersaw",      0,  85, 110, 24, 5, 2,  1,  0,  85, 55, 36, 3, 1,  20, 0,   0, 100, 20, 70, 10, 2, 40, 112, 0, 40,  0, 0, 0, 0,  115, {0}},
    {"Glass Pluck",   1,  70, 110, 24, 3, 1,  1,  2,  40, 45, 36, 1, 0,  0,  4,   0, 52, 45, 112, 0,  0, 46, 0,   0, 28,  0, 0, 0, 0,  120, {0}},
    {"Growl Bass",    5,  60, 120, 12, 1, 0,  1,  4,  70, 60, 12, 1, 0,  95, 0,   0, 62, 70, 72, 80, 0, 20, 127, 0, 20,  0, 2, 0, 100, 120, {0}},
    {"Wobble",        0,  85, 110, 12, 3, 1,  0,  0,  0,  80, 24, 1, 0,  90, 0,   0, 34, 85, 64, 40, 0, 20, 127, 0, 20,  0, 1, 2, 110, 120, {0}},
    {"Vowel Pad",     3,  40, 100, 24, 5, 1,  1,  3,  90, 70, 31, 3, 1,  0,  6,   0, 88, 25, 64, 0,  70, 80, 100, 0, 40, 1, 0, 0, 60,  110, {0}},
    {"Reese",         0,  85, 110, 12, 5, 1,  1,  0,  85, 90, 12, 2, 2,  85, 0,   0, 50, 35, 64, 50, 0, 20, 127, 0, 20,  0, 0, 0, 0,  120, {0}},
    {"Digital Keys",  4,  50, 110, 24, 2, 1,  1,  1,  30, 50, 36, 1, 0,  0,  0,   0, 70, 30, 96, 10, 0, 60, 40, 0, 45,  0, 3, 3, 14,  115, {0}},
    {"Chip Lead",     2,  25, 110, 24, 1, 0,  1,  2,  70, 40, 36, 1, 0,  0,  0,   0, 120, 0, 64, 0,  0, 30, 110, 0, 30,  1, 3, 1, 90,  105, {0}},
};

// unison offsets (in "cycles per loop" steps) for 1..5 voices
static const s8 UNI[6][5] = {{0}, {0}, {-1, 1}, {-1, 0, 1}, {-2, -1, 1, 2}, {-2, -1, 0, 1, 2}};
static const u16 UNIGAIN[6] = {256, 256, 181, 148, 128, 114};
static const u8 LFOCYC[8] = {1, 2, 3, 4, 6, 8, 12, 16};   // cycles per loop (~2 Hz steps at C5)

const Inst* chan_inst(int ch) {
    if (song.ch[ch].synth && sc[ch].buf[0]) return &sc[ch].inst[sc[ch].cur];
    return &INSTS[song.ch[ch].inst];
}

static int semiCycles(int semi) { return (int)(BASEK * powf(2.f, semi / 12.f) + 0.5f); }

static void buildFrame(s16* out, int table, int posQ8) {   // posQ8: 0..15*256
    int f0 = posQ8 >> 8, fr = posQ8 & 255, f1 = f0 < 15 ? f0 + 1 : 15;
    const s16* a = WAVETABLES[table][f0];
    const s16* b = WAVETABLES[table][f1];
    for (int i = 0; i < 256; i++) out[i] = a[i] + (((b[i] - a[i]) * fr) >> 8);
}

static int lfoVal(int shape, u32 ph) {   // -32767..32767
    switch (shape) {
    case 0: return WAVETABLES[0][0][ph >> 24];
    case 1: { int t = (int)(ph >> 16); int v = t < 32768 ? t * 2 - 32768 : (65535 - t) * 2 - 32768; return -v; }
    case 2: return 32767 - (int)(ph >> 16);
    default: return (ph >> 31) ? -32767 : 32767;
    }
}

typedef struct { u32 ph[5]; u32 inc[5]; int n; } Osc;
static void oscInit(Osc* o, int semi, int uni, int det, u32 seed) {
    int k = semiCycles(semi - 24);
    o->n = uni < 1 ? 1 : uni > 5 ? 5 : uni;
    for (int i = 0; i < o->n; i++) {
        int c = k + UNI[o->n][i] * det;
        if (c < 1) c = 1;
        o->inc[i] = (u32)c << 19;                 // 2^32 / LOOP
        o->ph[i] = o->n > 1 ? seed * (i + 1) * 0x9E3779B1u : 0;
    }
}
static inline int oscRun(Osc* o, const s16* fr, s32 pm) {
    int acc = 0;
    for (int i = 0; i < o->n; i++) {
        u32 p = o->ph[i] + (u32)pm;
        int idx = p >> 24, f = (p >> 16) & 255;
        int a = fr[idx], b = fr[(idx + 1) & 255];
        acc += a + (((b - a) * f) >> 8);
        o->ph[i] += o->inc[i];
    }
    return (acc * UNIGAIN[o->n]) >> 8;
}

static float envAmp(const Patch* P, float t) {
    float a = (P->atk / 127.f) * (P->atk / 127.f) * 0.6f, d = (P->dec / 127.f) * (P->dec / 127.f) * 1.3f;
    float s = P->sus / 127.f;
    if (t < a) return t / a;
    t -= a;
    if (t >= d) return s;
    float u = 1.f - t / d;
    return s + (1.f - s) * u * u * u;
}
static float env2(const Patch* P, float t) {
    float a = (P->e2Atk / 127.f) * (P->e2Atk / 127.f) * 0.6f, d = (P->e2Dec / 127.f) * (P->e2Dec / 127.f) * 1.3f + 0.01f;
    if (t < a) return t / a;
    t -= a;
    if (t >= d) return 0;
    float u = 1.f - t / d;
    return u * u * u;
}

static s16 frameA[256], frameB[256];

void synth_render(int ch) {
    SynthCh* S = &sc[ch];
    const Patch* P = &song.patch[ch];
    if (!S->buf[0]) {
        S->buf[0] = (s16*)malloc(MAXLEN * 2);
        S->buf[1] = (s16*)malloc(MAXLEN * 2);
        if (!S->buf[0] || !S->buf[1]) { free(S->buf[0]); free(S->buf[1]); S->buf[0] = S->buf[1] = 0; return; }
        S->cur = 1;
    }
    synth_busy = 1;
    int nb = !S->cur;
    s16* out = S->buf[nb];

    float a = (P->atk / 127.f) * (P->atk / 127.f) * 0.6f, d = (P->dec / 127.f) * (P->dec / 127.f) * 1.3f;
    float e2a = (P->e2Atk / 127.f) * (P->e2Atk / 127.f) * 0.6f, e2d = (P->e2Dec / 127.f) * (P->e2Dec / 127.f) * 1.3f + 0.01f;
    float settle = (a + d > e2a + e2d ? a + d : e2a + e2d) + 0.02f;
    int D = ((int)(settle * SR) + 1023) & ~1023;
    if (D < 1024) D = 1024;
    if (D > MAXDEC) D = MAXDEC;
    int total = D + WARM + LOOP;

    Osc A, B, Sub;
    oscInit(&A, P->aSemi, P->aUni, P->aDet, 0x1234567u);
    oscInit(&B, P->bSemi, P->bUni, P->bDet, 0x7654321u);
    oscInit(&Sub, 12, 1, 0, 0);
    u32 lfoPh = 0, lfoInc = (u32)LFOCYC[P->lfoRate & 7] << 19;
    u32 noise = 22222;
    s32 ic1 = 0, ic2 = 0;
    int lastPosA = -1, lastPosB = -1;
    const s16* sine = WAVETABLES[0][0];
    float lfoAmt = P->lfoAmt / 127.f;
    float baseOct = P->cutoff / 127.f * 8.6f;
    float envOct = (P->fEnv - 64) / 64.f * 6.f;
    float k = 2.f - 1.96f * (P->res / 127.f);
    s32 kq = (s32)(k * 65536);
    int drv = 128 + P->drive * 4;
    s32 peak = 1;
    s32 ampPrev = (s32)(envAmp(P, 0) * 32767);

    for (int n0 = 0; n0 < total; n0 += BLK) {
        float t = (float)(n0 + BLK) / SR;
        // LFO (block rate, sampled at block start)
        int lv = lfoVal(P->lfoShape & 3, lfoPh);
        float l = lv / 32767.f * lfoAmt;
        // wavetable positions
        int pa = P->aPos * 15 * 256 / 127, pb = P->bPos * 15 * 256 / 127;
        if (P->lfoDest == 0) pa += (int)(l * 15 * 128);
        if (P->lfoDest == 1) pb += (int)(l * 15 * 128);
        pa = pa < 0 ? 0 : pa > 15 * 256 ? 15 * 256 : pa;
        pb = pb < 0 ? 0 : pb > 15 * 256 ? 15 * 256 : pb;
        if (pa != lastPosA) { buildFrame(frameA, P->aTable % NWT, pa); lastPosA = pa; }
        if (P->bOn && pb != lastPosB) { buildFrame(frameB, P->bTable % NWT, pb); lastPosB = pb; }
        // filter coefficients
        float oct = baseOct + envOct * env2(P, t) + (P->lfoDest == 2 ? l * 4.f : 0);
        float fc = 40.f * exp2f(oct);
        if (fc > SR * 0.45f) fc = SR * 0.45f;
        if (fc < 20) fc = 20;
        float g = tanf(3.14159265f * fc / SR);
        float a1 = 1.f / (1.f + g * (g + k)), a2 = g * a1, a3 = g * a2;
        s32 A1 = (s32)(a1 * 65536), A2 = (s32)(a2 * 65536), A3 = (s32)(a3 * 65536);
        s32 pm = P->lfoDest == 3 ? (s32)(l * 0.35f * 2147483647.f) : 0;
        s32 ampNext = (s32)(envAmp(P, t) * 32767);

        for (int j = 0; j < BLK && n0 + j < total; j++) {
            int n = n0 + j;
            int x = (oscRun(&A, frameA, pm) * P->aLevel) >> 7;
            if (P->bOn) x += (oscRun(&B, frameB, pm) * P->bLevel) >> 7;
            if (P->sub) x += (oscRun(&Sub, sine, 0) * P->sub) >> 7;
            if (P->noise) { noise = noise * 1103515245u + 12345u; x += ((int)(noise >> 16) - 32768) * P->noise >> 8; }
            // drive + cubic soft clip
            s32 v0 = (x * drv) >> 7;
            const s32 K = 40000;
            if (v0 > K) v0 = K; else if (v0 < -K) v0 = -K;
            {   // y = 1.5v - 0.5v^3/K^2, using multiplies only (the DS has no fast divide)
                s32 sq = (s32)((u32)(v0 * v0) >> 15);                 // v^2 / 2^15
                s32 q16 = (s32)(((s64)sq * 87961) >> 16);           // (v/K)^2 in Q16
                v0 = (3 * v0 - (s32)(((s64)v0 * q16) >> 16)) / 2;
            }
            // TPT state-variable filter (fixed point)
            s32 v3 = v0 - ic2;
            s32 v1 = (s32)(((s64)A1 * ic1 + (s64)A2 * v3) >> 16);
            s32 v2 = ic2 + (s32)(((s64)A2 * ic1 + (s64)A3 * v3) >> 16);
            ic1 = 2 * v1 - ic1;
            ic2 = 2 * v2 - ic2;
            s32 y = P->fType == 0 ? v2 : P->fType == 1 ? v1 : v0 - (s32)(((s64)kq * v1) >> 16) - v2;
            s32 amp = ampPrev + (ampNext - ampPrev) * j / BLK;
            y = (s32)(((s64)y * amp) >> 15);
            if (y > 524000) y = 524000; else if (y < -524000) y = -524000;
            if ((y < 0 ? -y : y) > peak) peak = y < 0 ? -y : y;
            out[n] = (s16)(y >> 4);   // temp storage; normalized below
        }
        ampPrev = ampNext;
        lfoPh += lfoInc * BLK;
    }
    // normalize: temp samples are y>>4, peak is in y units
    s32 target = 29000 * P->vol / 127;
    s32 gain = (s32)(((s64)target << 16) / ((peak >> 4) + 1));
    for (int n = 0; n < total; n++) {
        s32 v = (s32)(((s64)out[n] * gain) >> 16);
        out[n] = v > 32767 ? 32767 : v < -32767 ? -32767 : v;
    }
    plat_flush(out, total * 2);

    Inst* I = &S->inst[nb];
    I->name = "Elixir";
    I->data = out;
    I->len = total;
    I->rate = SR;
    I->baseKey = 60;
    I->tonal = 1;
    I->loopStart = D + WARM;
    plat_lock();
    S->cur = nb;
    plat_unlock();
    synth_busy = 0;
}

void synth_load(int ch, int preset) {
    song.patch[ch] = PRESETS[preset % NPRESET];
    song.ch[ch].synth = 1;
    synth_render(ch);
}

void synth_unload(int ch) { song.ch[ch].synth = 0; }

void synth_sync_all(void) {
    for (int c = 0; c < NCH; c++) if (song.ch[c].synth) synth_render(c);
}
