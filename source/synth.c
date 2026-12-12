// FL DS plugin host + instrument engines.
//
// The DS can't run synth engines live on every voice, so each plugin "bounces"
// its sound into a sample whenever you change it. Sustaining engines (Elixir,
// Trio, Ferrum) render an attack/decay section followed by a seamless loop:
// every oscillator runs at a whole number of cycles per loop (LOOP samples),
// so the sustain repeats perfectly and notes can be held forever. One-shot
// engines (Twang, Thump) render the whole sound. The DS sound hardware then
// plays the result at any pitch.
//
// This file has no DS-specific code: the same engines run on the PC tools and,
// compiled to WebAssembly, in the web Plugin Maker.
#include "flds.h"
#include <math.h>
#include <stdlib.h>
#include <stddef.h>

#define SR      16744          // render rate: key 60 = 128 cycles per loop
#define SR_DRUM 32768
#define LOOP    8192
#define WARM    1024
#define MAXDEC  32768
#define BASEK   128
#define BLK     16

volatile int synth_busy;

// ================================================================== shared DSP
typedef struct { s32 ic1, ic2, A1, A2, A3, kq; int type; } Svf;
static void svfSet(Svf* f, float fc, float res, int sr, int type) {
    if (fc > sr * 0.45f) fc = sr * 0.45f;
    if (fc < 20) fc = 20;
    float k = 2.f - 1.96f * res;
    float g = tanf(3.14159265f * fc / sr);
    float a1 = 1.f / (1.f + g * (g + k)), a2 = g * a1, a3 = g * a2;
    f->A1 = (s32)(a1 * 65536); f->A2 = (s32)(a2 * 65536); f->A3 = (s32)(a3 * 65536);
    f->kq = (s32)(k * 65536); f->type = type;
}
static inline s32 svfRun(Svf* f, s32 v0) {
    s32 v3 = v0 - f->ic2;
    s32 v1 = (s32)(((s64)f->A1 * f->ic1 + (s64)f->A2 * v3) >> 16);
    s32 v2 = f->ic2 + (s32)(((s64)f->A2 * f->ic1 + (s64)f->A3 * v3) >> 16);
    f->ic1 = 2 * v1 - f->ic1;
    f->ic2 = 2 * v2 - f->ic2;
    return f->type == 0 ? v2 : f->type == 1 ? v1 : v0 - (s32)(((s64)f->kq * v1) >> 16) - v2;
}
static inline s32 softClip(s32 v0, int drv) {   // y = 1.5v - 0.5v^3/K^2, multiplies only
    const s32 K = 40000;
    v0 = (s32)(((s64)v0 * drv) >> 7);
    if (v0 > K) v0 = K; else if (v0 < -K) v0 = -K;
    s32 sq = (s32)((u32)(v0 * v0) >> 15);
    s32 q16 = (s32)(((s64)sq * 87961) >> 16);
    return (3 * v0 - (s32)(((s64)v0 * q16) >> 16)) / 2;
}
static float tsec(int v, float mx) { float u = v / 127.f; return u * u * mx; }
static float envADS(int atk, int dec, int sus, float t) {
    float a = tsec(atk, 0.6f), d = tsec(dec, 1.3f), s = sus / 127.f;
    if (t < a) return t / a;
    t -= a;
    if (t >= d) return s;
    float u = 1.f - t / d;
    return s + (1.f - s) * u * u * u;
}
static int settleLen(float secs) {
    int D = ((int)((secs + 0.02f) * SR) + 1023) & ~1023;
    return D < 1024 ? 1024 : D > MAXDEC ? MAXDEC : D;
}
static u32 rng = 22222;
static inline int noise16(void) { rng = rng * 1103515245u + 12345u; return (int)(rng >> 16) - 32768; }

// renders accumulate into s32, then get normalized into the s16 sample
static s32* acc;
static int accCap;
static int ensureAcc(int n) {
    if (n <= accCap) return 1;
    free(acc);
    acc = (s32*)malloc(n * sizeof(s32));
    accCap = acc ? n : 0;
    return acc != 0;
}
static void finalize(s16* out, int n, int vol) {
    s32 peak = 1;
    for (int i = 0; i < n; i++) { s32 a = acc[i] < 0 ? -acc[i] : acc[i]; if (a > peak) peak = a; }
    s32 target = 29000 * vol / 127;
    s64 gain = ((s64)target << 16) / peak;
    for (int i = 0; i < n; i++) {
        s32 v = (s32)((acc[i] * gain) >> 16);
        out[i] = v > 32767 ? 32767 : v < -32767 ? -32767 : v;
    }
}

// wavetable oscillator with up to 5 unison voices
static const s8 UNI[6][5] = {{0}, {0}, {-1, 1}, {-1, 0, 1}, {-2, -1, 1, 2}, {-2, -1, 0, 1, 2}};
static const u16 UNIGAIN[6] = {256, 256, 181, 148, 128, 114};
typedef struct { u32 ph[5]; u32 inc[5]; int n; } Osc;
static int semiCycles(int semi) { return (int)(BASEK * powf(2.f, semi / 12.f) + 0.5f); }
static void oscInit(Osc* o, int cycles, int uni, int det, u32 seed) {
    o->n = uni < 1 ? 1 : uni > 5 ? 5 : uni;
    for (int i = 0; i < o->n; i++) {
        int c = cycles + UNI[o->n][i] * det;
        if (c < 1) c = 1;
        o->inc[i] = (u32)c << 19;                 // 2^32 / LOOP
        o->ph[i] = o->n > 1 ? seed * (i + 1) * 0x9E3779B1u : 0;
    }
}
static inline int oscRun(Osc* o, const s16* fr, s32 pm) {
    int a = 0;
    for (int i = 0; i < o->n; i++) {
        u32 p = o->ph[i] + (u32)pm;
        int idx = p >> 24, f = (p >> 16) & 255;
        int x = fr[idx], y = fr[(idx + 1) & 255];
        a += x + (((y - x) * f) >> 8);
        o->ph[i] += o->inc[i];
    }
    return (a * UNIGAIN[o->n]) >> 8;
}

// custom drawn wavetable: band-limit the drawing and sweep its brightness over 16 frames
static s16 customTab[16][256];
static void buildCustom(const s8* w) {
    static float cs[256], sn[256];
    static int init;
    if (!init) { for (int i = 0; i < 256; i++) { cs[i] = cosf(6.2831853f * i / 256); sn[i] = sinf(6.2831853f * i / 256); } init = 1; }
    float re[29], im[29];
    for (int h = 1; h <= 28; h++) {
        float r = 0, m = 0;
        for (int i = 0; i < 256; i++) { int k = (h * i) & 255; r += w[i] * cs[k]; m += w[i] * sn[k]; }
        re[h] = r; im[h] = m;
    }
    for (int f = 0; f < 16; f++) {
        int hm = 1 + f * 27 / 15;
        float buf[256], pk = 1e-3f;
        for (int i = 0; i < 256; i++) {
            float v = 0;
            for (int h = 1; h <= hm; h++) { int k = (h * i) & 255; v += re[h] * cs[k] + im[h] * sn[k]; }
            buf[i] = v; if (fabsf(v) > pk) pk = fabsf(v);
        }
        for (int i = 0; i < 256; i++) customTab[f][i] = (s16)(buf[i] / pk * 31000);
    }
}
typedef const s16 (*Table)[256];
static Table tableFor(int t) { return t >= NWT ? (Table)customTab : WAVETABLES[t]; }
static void buildFrame(s16* out, Table T, int posQ8) {
    int f0 = posQ8 >> 8, fr = posQ8 & 255, f1 = f0 < 15 ? f0 + 1 : 15;
    for (int i = 0; i < 256; i++) out[i] = T[f0][i] + (((T[f1][i] - T[f0][i]) * fr) >> 8);
}
static int lfoVal(int shape, u32 ph) {
    switch (shape & 3) {
    case 0: return WAVETABLES[0][0][ph >> 24];
    case 1: { int t = (int)(ph >> 16); int v = t < 32768 ? t * 2 - 32768 : (65535 - t) * 2 - 32768; return -v; }
    case 2: return 32767 - (int)(ph >> 16);
    default: return (ph >> 31) ? -32767 : 32767;
    }
}
static const u8 LFOCYC[8] = {1, 2, 3, 4, 6, 8, 12, 16};

// ================================================================== ELIXIR (wavetable)
static s16 frameA[256], frameB[256];
static int renderElixir(const ElixirP* P, const s8* wave, s16* out, u32* loopStart) {
    if (P->aTable >= NWT || (P->bOn && P->bTable >= NWT)) buildCustom(wave);
    float a = tsec(P->atk, 0.6f) + tsec(P->dec, 1.3f), b = tsec(P->e2Atk, 0.6f) + tsec(P->e2Dec, 1.3f) + 0.01f;
    int D = settleLen(a > b ? a : b), total = D + WARM + LOOP;
    if (!ensureAcc(total)) return 0;
    Osc A, B, Sub;
    oscInit(&A, semiCycles(P->aSemi - 24), P->aUni, P->aDet, 0x1234567u);
    oscInit(&B, semiCycles(P->bSemi - 24), P->bUni, P->bDet, 0x7654321u);
    oscInit(&Sub, BASEK / 2, 1, 0, 0);
    u32 lfoPh = 0, lfoInc = (u32)LFOCYC[P->lfoRate & 7] << 19;
    rng = 22222;
    Svf F = {0};
    int lastA = -1, lastB = -1;
    Table TA = tableFor(P->aTable), TB = tableFor(P->bTable);
    float lfoAmt = P->lfoAmt / 127.f, baseOct = P->cutoff / 127.f * 8.6f, envOct = (P->fEnv - 64) / 64.f * 6.f;
    int drv = 128 + P->drive * 4;
    s32 ampPrev = (s32)(envADS(P->atk, P->dec, P->sus, 0) * 32767);
    for (int n0 = 0; n0 < total; n0 += BLK) {
        float t = (float)(n0 + BLK) / SR;
        float l = lfoVal(P->lfoShape, lfoPh) / 32767.f * lfoAmt;
        int pa = P->aPos * 15 * 256 / 127, pb = P->bPos * 15 * 256 / 127;
        if (P->lfoDest == 0) pa += (int)(l * 15 * 128);
        if (P->lfoDest == 1) pb += (int)(l * 15 * 128);
        pa = pa < 0 ? 0 : pa > 3840 ? 3840 : pa;
        pb = pb < 0 ? 0 : pb > 3840 ? 3840 : pb;
        if (pa != lastA) { buildFrame(frameA, TA, pa); lastA = pa; }
        if (P->bOn && pb != lastB) { buildFrame(frameB, TB, pb); lastB = pb; }
        float e2 = envADS(P->e2Atk, P->e2Dec, 0, t);
        svfSet(&F, 40.f * exp2f(baseOct + envOct * e2 + (P->lfoDest == 2 ? l * 4.f : 0)), P->res / 127.f, SR, P->fType % 3);
        s32 pm = P->lfoDest == 3 ? (s32)(l * 0.35f * 2147483647.f) : 0;
        s32 ampNext = (s32)(envADS(P->atk, P->dec, P->sus, t) * 32767);
        for (int j = 0; j < BLK && n0 + j < total; j++) {
            int x = (oscRun(&A, frameA, pm) * P->aLevel) >> 7;
            if (P->bOn) x += (oscRun(&B, frameB, pm) * P->bLevel) >> 7;
            if (P->sub) x += (oscRun(&Sub, WAVETABLES[0][0], 0) * P->sub) >> 7;
            if (P->noise) x += noise16() * P->noise >> 8;
            s32 y = svfRun(&F, softClip(x, drv));
            s32 amp = ampPrev + (ampNext - ampPrev) * j / BLK;
            acc[n0 + j] = (s32)(((s64)y * amp) >> 15);
        }
        ampPrev = ampNext;
        lfoPh += lfoInc * BLK;
    }
    finalize(out, total, P->vol);
    *loopStart = D + WARM;
    return total;
}

// ================================================================== TRIO (3-oscillator analog)
static int renderTrio(const TrioP* P, s16* out, u32* loopStart) {
    float a = tsec(P->atk, 0.6f) + tsec(P->dec, 1.3f), b = tsec(P->fDec, 1.3f) + 0.01f;
    int D = settleLen(a > b ? a : b), total = D + WARM + LOOP;
    if (!ensureAcc(total)) return 0;
    static const u8 FRAME[4] = {0, 5, 10, 15};
    const u8* osc[3] = {&P->s1, &P->s2, &P->s3};      // each: shape, semi, det, lvl
    Osc O[3];
    const s16* fr[3];
    int lvl[3], isNoise[3];
    for (int i = 0; i < 3; i++) {
        const u8* q = osc[i];
        oscInit(&O[i], semiCycles(q[1] - 24) + (q[2] - 4), 1, 0, 0);
        O[i].ph[0] = (u32)i * 0x55555555u;
        int s = q[0] % 6;
        isNoise[i] = s == 5;
        fr[i] = s == 4 ? WAVETABLES[2][10] : WAVETABLES[0][FRAME[s < 4 ? s : 0]];
        lvl[i] = q[3];
    }
    rng = 4321;
    Svf F = {0};
    float baseOct = P->cutoff / 127.f * 8.6f, envOct = (P->fEnv - 64) / 64.f * 6.f;
    s32 ampPrev = (s32)(envADS(P->atk, P->dec, P->sus, 0) * 32767);
    for (int n0 = 0; n0 < total; n0 += BLK) {
        float t = (float)(n0 + BLK) / SR;
        svfSet(&F, 40.f * exp2f(baseOct + envOct * envADS(0, P->fDec, 0, t)), P->res / 127.f, SR, 0);
        s32 ampNext = (s32)(envADS(P->atk, P->dec, P->sus, t) * 32767);
        for (int j = 0; j < BLK && n0 + j < total; j++) {
            int x = 0;
            for (int i = 0; i < 3; i++) {
                if (!lvl[i]) continue;
                int v = isNoise[i] ? noise16() / 2 : oscRun(&O[i], fr[i], 0);
                x += (v * lvl[i]) >> 7;
            }
            s32 y = svfRun(&F, softClip(x * 2 / 3, 128));
            s32 amp = ampPrev + (ampNext - ampPrev) * j / BLK;
            acc[n0 + j] = (s32)(((s64)y * amp) >> 15);
        }
        ampPrev = ampNext;
    }
    finalize(out, total, P->vol);
    *loopStart = D + WARM;
    return total;
}

// ================================================================== FERRUM (2-operator FM)
static const u8 FMR2[16] = {1, 2, 3, 4, 5, 6, 7, 8, 10, 12, 14, 16, 18, 20, 24, 28};   // ratio x2
static int renderFerrum(const FerrumP* P, s16* out, u32* loopStart) {
    float a = tsec(P->atk, 0.6f) + tsec(P->dec, 1.3f), b = tsec(P->idxDec, 1.3f);
    int D = settleLen(a > b ? a : b), total = D + WARM + LOOP;
    if (!ensureAcc(total)) return 0;
    u32 cInc = (u32)(64 * FMR2[P->cRatio & 15]) << 19;
    int mc = 64 * FMR2[P->mRatio & 15] + (P->mFine - 4);
    if (mc < 1) mc = 1;
    u32 mInc = (u32)mc << 19, cPh = 0, mPh = 0;
    const s16* sine = WAVETABLES[0][0];
    s32 prevM = 0, toneY = 0;
    float imax = P->index / 127.f * 9.f;
    s32 fb = P->feedback * 180;
    s32 toneA = (s32)(65536 * (1.f - expf(-6.2831853f * (300.f * exp2f(P->tone / 127.f * 5.f)) / SR)));
    s32 ampPrev = (s32)(envADS(P->atk, P->dec, P->sus, 0) * 32767);
    for (int n0 = 0; n0 < total; n0 += BLK) {
        float t = (float)(n0 + BLK) / SR;
        float I = imax * envADS(0, P->idxDec, P->idxSus, t);
        s32 iq = (s32)(I / 6.2831853f * 65536);        // phase cycles per full-scale mod, Q16
        s32 ampNext = (s32)(envADS(P->atk, P->dec, P->sus, t) * 32767);
        for (int j = 0; j < BLK && n0 + j < total; j++) {
            u32 mp = mPh + (u32)((s32)(((s64)prevM * fb) >> 8) << 2);
            int idx = mp >> 24, f = (mp >> 16) & 255;
            s32 m = sine[idx] + (((sine[(idx + 1) & 255] - sine[idx]) * f) >> 8);
            prevM = m;
            u32 cp = cPh + (u32)(((s64)m * iq) << 1);
            idx = cp >> 24; f = (cp >> 16) & 255;
            s32 c = sine[idx] + (((sine[(idx + 1) & 255] - sine[idx]) * f) >> 8);
            toneY += (s32)(((s64)(c - toneY) * toneA) >> 16);
            mPh += mInc; cPh += cInc;
            s32 amp = ampPrev + (ampNext - ampPrev) * j / BLK;
            acc[n0 + j] = (s32)(((s64)toneY * amp) >> 15);
        }
        ampPrev = ampNext;
    }
    finalize(out, total, P->vol);
    *loopStart = D + WARM;
    return total;
}

// ================================================================== TWANG (plucked string)
static int renderTwang(const TwangP* P, s16* out) {
    const int N = 64;                                  // string period at key 60
    float g = 0.982f + 0.0177f * powf(P->decay / 127.f, 0.5f);
    int total = 8192 + (int)(P->decay / 127.f * 24576);
    if (!ensureAcc(total)) return 0;
    s32 line[64];
    rng = 777;
    // excitation: noise softened by brightness, comb-filtered by the pick position
    s32 lp = 0, la = 4000 + P->bright * 480;
    int pk = 1 + P->pick * (N / 2 - 1) / 127;
    for (int i = 0; i < N; i++) { lp += (s32)(((s64)(noise16() - lp) * la) >> 16); line[i] = lp; }
    for (int i = N - 1; i >= pk; i--) line[i] -= line[i - pk] / 2;
    s32 G = (s32)(g * 65536), damp = 20000 + P->bright * 330;
    s32 prev = 0;
    Svf body = {0};
    svfSet(&body, 420.f, 0.7f, SR, 1);
    int drv = 128 + P->drive * 4;
    for (int n = 0; n < total; n++) {
        int i = n % N;
        s32 cur = line[i];
        s32 f = prev + (s32)(((s64)(cur - prev) * damp) >> 16);   // loss filter
        prev = cur;
        line[i] = (s32)(((s64)f * G) >> 16);
        s32 y = cur + (svfRun(&body, cur) * P->body >> 7);
        if (n < 64) y = y * n / 64;
        acc[n] = softClip(y, drv);
    }
    for (int n = total - 512; n < total; n++) acc[n] = acc[n] * (total - n) / 512;
    finalize(out, total, P->vol);
    return total;
}

// ================================================================== THUMP (drum synth)
static int renderThump(const ThumpP* P, s16* out) {
    int type = P->type % 6;   // kick snare tom hat clap zap
    float f0 = 30.f * exp2f(P->pitch / 127.f * 5.f);
    float dec = 0.03f + tsec(P->decay, 0.9f);
    float pDec = 0.004f + tsec(P->pDec, 0.25f), pAmt = P->pEnv / 127.f * 8.f;
    int total = (int)((dec * 4.f + 0.02f) * SR_DRUM);
    if (total > 32768) total = 32768;
    if (total < 2048) total = 2048;
    if (!ensureAcc(total)) return 0;
    float bodyLvl = type == 3 ? 0.f : type == 4 ? 0.1f : 1.f;
    float nLvl = P->noise / 127.f * (type == 0 || type == 5 ? 0.4f : 1.2f);
    if (type == 3 || type == 4) nLvl = 1.f;
    Svf nf = {0};
    float nfc = 400.f * exp2f(P->tone / 127.f * 5.f);
    svfSet(&nf, type == 3 ? nfc * 2.f : nfc, 0.3f, SR_DRUM, type == 3 ? 2 : 1);
    rng = 31337;
    float ph = 0;
    int drv = 128 + P->drive * 5;
    for (int n = 0; n < total; n++) {
        float t = (float)n / SR_DRUM;
        float f = f0 * (1.f + pAmt * expf(-t / pDec));
        ph += f / SR_DRUM;
        if (ph >= 1.f) ph -= 1.f;
        float body = WAVETABLES[0][0][(int)(ph * 256) & 255] / 32767.f * expf(-t / dec) * bodyLvl;
        float ne;
        if (type == 4) {   // clap: three quick bursts and a tail
            ne = 0;
            for (int k = 0; k < 3; k++) {
                float o = k * 0.011f;
                if (t >= o) { float e = expf(-(t - o) / (k < 2 ? 0.006f : dec * 0.7f)); if (e > ne) ne = e; }
            }
        } else ne = expf(-t / (type == 3 ? dec * 0.5f : dec * 0.8f));
        float nz = svfRun(&nf, noise16()) / 32767.f * ne * nLvl;
        float click = n < SR_DRUM / 500 ? (P->click / 127.f) * (1.f - (float)n / (SR_DRUM / 500)) * (noise16() / 32767.f) : 0;
        acc[n] = softClip((s32)((body + nz + click) * 26000), drv);
    }
    for (int n = total - 256; n < total; n++) acc[n] = acc[n] * (total - n) / 256;
    finalize(out, total, P->vol);
    return total;
}

// ================================================================== engine dispatch
int eng_render(const Plugin* P, const s8* wave, s16* out, int maxLen, u32* loopStart, u16* rate, u8* tonal) {
    (void)maxLen;
    *loopStart = 0; *rate = SR; *tonal = 1;
    switch (P->engine) {
    case ENG_ELIXIR: return renderElixir((const ElixirP*)P->p, wave, out, loopStart);
    case ENG_TRIO:   return renderTrio((const TrioP*)P->p, out, loopStart);
    case ENG_FERRUM: return renderFerrum((const FerrumP*)P->p, out, loopStart);
    case ENG_TWANG:  return renderTwang((const TwangP*)P->p, out);
    case ENG_THUMP:  *rate = SR_DRUM; *tonal = 0; return renderThump((const ThumpP*)P->p, out);
    }
    return 0;
}

// ================================================================== channels
typedef struct { s16* buf[2]; Inst inst[2]; int cur; } SynthCh;
static SynthCh sc[NCH];

const Inst* chan_inst(int ch) {
    if (song.ch[ch].synth && sc[ch].buf[0] && sc[ch].inst[sc[ch].cur].data) return &sc[ch].inst[sc[ch].cur];
    return &INSTS[song.ch[ch].inst];
}

void synth_render(int ch) {
    SynthCh* S = &sc[ch];
    if (!S->buf[0]) {
        S->buf[0] = (s16*)malloc(SYN_MAXLEN * 2);
        S->buf[1] = (s16*)malloc(SYN_MAXLEN * 2);
        if (!S->buf[0] || !S->buf[1]) { free(S->buf[0]); free(S->buf[1]); S->buf[0] = S->buf[1] = 0; return; }
        S->cur = 1;
    }
    synth_busy = 1;
    int nb = !S->cur;
    u32 ls; u16 rate; u8 tonal;
    int len = eng_render(&song.plug[ch], song.wave[ch], S->buf[nb], SYN_MAXLEN, &ls, &rate, &tonal);
    if (len > 0) {
        len &= ~1; ls &= ~1u;
        plat_flush(S->buf[nb], len * 2);
        Inst* I = &S->inst[nb];
        I->name = ENGINES[song.plug[ch].engine].name;
        I->data = S->buf[nb];
        I->len = len;
        I->rate = rate;
        I->baseKey = 60;
        I->tonal = tonal;
        I->loopStart = ls;
        plat_lock();
        S->cur = nb;
        plat_unlock();
    }
    synth_busy = 0;
}

void wave_preset(s8* w, int shape) {
    for (int i = 0; i < 256; i++) {
        int v;
        switch (shape) {
        case 0: v = WAVETABLES[0][0][i] >> 8; break;                         // sine
        case 1: v = 127 - i; break;                                           // saw
        case 2: v = i < 128 ? 110 : -110; break;                              // square
        default: v = i < 64 ? i * 2 : i < 192 ? 256 - i * 2 : i * 2 - 512;    // triangle
        }
        w[i] = v > 127 ? 127 : v < -127 ? -127 : v;
    }
}

void synth_set(int ch, const Plugin* P, const s8* wave) {
    song.plug[ch] = *P;
    if (wave) memcpy(song.wave[ch], wave, 256);
    song.ch[ch].synth = 1;
    synth_render(ch);
}

void synth_load(int ch, int engine, int preset) {
    const Engine* E = &ENGINES[engine];
    if (!E->npresets) return;
    synth_set(ch, &E->presets[preset % E->npresets], 0);
}

void synth_unload(int ch) { song.ch[ch].synth = 0; }

void synth_sync_all(void) {
    for (int c = 0; c < NCH; c++) if (song.ch[c].synth) synth_render(c);
}

// ================================================================== .fdp plugin files
int plug_to_file(const Plugin* P, const s8* wave, u8* out) {
    memcpy(out, "FDPL", 4);
    out[4] = 1; out[5] = out[6] = out[7] = 0;
    memcpy(out + 8, P, sizeof(Plugin));
    if (wave) memcpy(out + 8 + sizeof(Plugin), wave, 256);
    else memset(out + 8 + sizeof(Plugin), 0, 256);
    return FDP_SIZE;
}

int plug_from_file(const u8* in, int size, Plugin* P, s8* wave) {
    if (size < 8 + (int)sizeof(Plugin) || memcmp(in, "FDPL", 4) || in[4] != 1) return -1;
    memcpy(P, in + 8, sizeof(Plugin));
    P->name[13] = 0; P->author[15] = 0;
    if (P->engine == ENG_NONE || P->engine >= NENG) return -1;
    if (wave) { if (size >= FDP_SIZE) memcpy(wave, in + 8 + sizeof(Plugin), 256); else wave_preset(wave, 1); }
    return 0;
}

// ================================================================== metadata + presets
static const char* const WT_CHOICES[NWT + 1] = {"Basic Shapes", "Harmonix", "PWM", "Vowel", "Fold", "Sync", "Custom"};
static const char* const FTYPE[3] = {"LP", "BP", "HP"};
static const char* const LFOSH[4] = {"Sine", "Tri", "Saw", "Square"};
static const char* const LFODST[4] = {"WT Pos A", "WT Pos B", "Cutoff", "Pitch"};
static const char* const ONOFF[2] = {"Off", "On"};
static const char* const SHAPES[6] = {"Sine", "Tri", "Saw", "Square", "Pulse", "Noise"};
static const char* const RATIOS[16] = {"0.5", "1", "1.5", "2", "2.5", "3", "3.5", "4", "5", "6", "7", "8", "9", "10", "12", "14"};
static const char* const DRUMS[6] = {"Kick", "Snare", "Tom", "Hat", "Clap", "Zap"};

#define EO(f) offsetof(ElixirP, f)
static const Group G_EL[] = {{"OSC A", 0}, {"OSC B", 0}, {"SUB / NOISE", 0}, {"FILTER", 0}, {"AMP ENV", 1}, {"FILTER ENV", 1}, {"LFO", 1}, {"MASTER", 1}};
static const Param P_EL[] = {
    {EO(aTable), 0, NWT, 0, F_CHOICE, 0, "TABLE", WT_CHOICES}, {EO(aPos), 0, 127, 0, F_PCT, 0, "POS", 0},
    {EO(aLevel), 0, 127, 110, F_PCT, 0, "LVL", 0}, {EO(aUni), 1, 5, 1, F_UNI, 0, "UNI", 0},
    {EO(aDet), 0, 4, 0, F_RAW, 0, "DET", 0}, {EO(aSemi), 0, 48, 24, F_SEMI, 0, "SEMI", 0},
    {EO(bOn), 0, 1, 0, F_CHOICE, 1, "ON", ONOFF}, {EO(bTable), 0, NWT, 0, F_CHOICE, 1, "TABLE", WT_CHOICES},
    {EO(bPos), 0, 127, 0, F_PCT, 1, "POS", 0}, {EO(bLevel), 0, 127, 80, F_PCT, 1, "LVL", 0},
    {EO(bUni), 1, 5, 1, F_UNI, 1, "UNI", 0}, {EO(bDet), 0, 4, 0, F_RAW, 1, "DET", 0},
    {EO(bSemi), 0, 48, 24, F_SEMI, 1, "SEMI", 0},
    {EO(sub), 0, 127, 0, F_PCT, 2, "SUB", 0}, {EO(noise), 0, 127, 0, F_PCT, 2, "NOISE", 0},
    {EO(fType), 0, 2, 0, F_CHOICE, 3, "TYPE", FTYPE}, {EO(cutoff), 0, 127, 127, F_HZ, 3, "CUTOFF", 0},
    {EO(res), 0, 127, 0, F_PCT, 3, "RES", 0}, {EO(fEnv), 0, 127, 64, F_BIP, 3, "ENV", 0},
    {EO(drive), 0, 127, 0, F_PCT, 3, "DRIVE", 0},
    {EO(atk), 0, 127, 0, F_PCT, 4, "ATK", 0}, {EO(dec), 0, 127, 30, F_PCT, 4, "DEC", 0}, {EO(sus), 0, 127, 127, F_PCT, 4, "SUS", 0},
    {EO(e2Atk), 0, 127, 0, F_PCT, 5, "ATK", 0}, {EO(e2Dec), 0, 127, 30, F_PCT, 5, "DEC", 0},
    {EO(lfoShape), 0, 3, 0, F_CHOICE, 6, "SHAPE", LFOSH}, {EO(lfoRate), 0, 7, 0, F_LFOHZ, 6, "RATE", 0},
    {EO(lfoDest), 0, 3, 0, F_CHOICE, 6, "DEST", LFODST}, {EO(lfoAmt), 0, 127, 0, F_PCT, 6, "AMT", 0},
    {EO(vol), 0, 127, 110, F_PCT, 7, "VOLUME", 0},
};
#define PL(e, nm, ...) {e, 1, nm, "FL DS", {__VA_ARGS__}}
static const Plugin PR_EL[] = {
    //                             aTb aPos aLv aSm aU aD  bOn bTb bPos bLv bSm bU bD  sub nse  fT cut res fEnv drv  atk dec sus e2A e2D  lSh lRt lDs lAm  vol
    PL(ENG_ELIXIR, "Init",         0,  0,  110, 24, 1, 0,  0,  0,  0,  80, 24, 1, 0,  0,  0,   0, 127, 0, 64, 0,   0, 30, 127, 0, 30,  0, 0, 0, 0,  110),
    PL(ENG_ELIXIR, "Supersaw",     0,  85, 110, 24, 5, 2,  1,  0,  85, 55, 36, 3, 1,  20, 0,   0, 100, 20, 70, 10, 2, 40, 112, 0, 40,  0, 0, 0, 0,  115),
    PL(ENG_ELIXIR, "Glass Pluck",  1,  70, 110, 24, 3, 1,  1,  2,  40, 45, 36, 1, 0,  0,  4,   0, 52, 45, 112, 0,  0, 46, 0,   0, 28,  0, 0, 0, 0,  120),
    PL(ENG_ELIXIR, "Growl Bass",   5,  60, 120, 12, 1, 0,  1,  4,  70, 60, 12, 1, 0,  95, 0,   0, 62, 70, 72, 80, 0, 20, 127, 0, 20,  0, 2, 0, 100, 120),
    PL(ENG_ELIXIR, "Wobble",       0,  85, 110, 12, 3, 1,  0,  0,  0,  80, 24, 1, 0,  90, 0,   0, 34, 85, 64, 40, 0, 20, 127, 0, 20,  0, 1, 2, 110, 120),
    PL(ENG_ELIXIR, "Vowel Pad",    3,  40, 100, 24, 5, 1,  1,  3,  90, 70, 31, 3, 1,  0,  6,   0, 88, 25, 64, 0,  70, 80, 100, 0, 40, 1, 0, 0, 60,  110),
    PL(ENG_ELIXIR, "Reese",        0,  85, 110, 12, 5, 1,  1,  0,  85, 90, 12, 2, 2,  85, 0,   0, 50, 35, 64, 50, 0, 20, 127, 0, 20,  0, 0, 0, 0,  120),
    PL(ENG_ELIXIR, "Digital Keys", 4,  50, 110, 24, 2, 1,  1,  1,  30, 50, 36, 1, 0,  0,  0,   0, 70, 30, 96, 10, 0, 60, 40, 0, 45,  0, 3, 3, 14,  115),
    PL(ENG_ELIXIR, "Chip Lead",    2,  25, 110, 24, 1, 0,  1,  2,  70, 40, 36, 1, 0,  0,  0,   0, 120, 0, 64, 0,  0, 30, 110, 0, 30,  1, 3, 1, 90,  105),
    PL(ENG_ELIXIR, "Hand Drawn",   NWT, 127, 110, 24, 3, 1, 0, 0, 0,  80, 24, 1, 0,  40, 0,   0, 96, 30, 80, 0,  0, 40, 100, 0, 35,  0, 1, 0, 70,  110),
};

#define TO(f) offsetof(TrioP, f)
static const Group G_TR[] = {{"OSC 1", 0}, {"OSC 2", 0}, {"OSC 3", 1}, {"FILTER", 1}, {"AMP", 1}};
static const Param P_TR[] = {
    {TO(s1), 0, 5, 2, F_CHOICE, 0, "WAVE", SHAPES}, {TO(semi1), 0, 48, 24, F_SEMI, 0, "SEMI", 0}, {TO(det1), 0, 8, 4, F_DET, 0, "FINE", 0}, {TO(lvl1), 0, 127, 110, F_PCT, 0, "LVL", 0},
    {TO(s2), 0, 5, 2, F_CHOICE, 1, "WAVE", SHAPES}, {TO(semi2), 0, 48, 24, F_SEMI, 1, "SEMI", 0}, {TO(det2), 0, 8, 5, F_DET, 1, "FINE", 0}, {TO(lvl2), 0, 127, 90, F_PCT, 1, "LVL", 0},
    {TO(s3), 0, 5, 3, F_CHOICE, 2, "WAVE", SHAPES}, {TO(semi3), 0, 48, 12, F_SEMI, 2, "SEMI", 0}, {TO(det3), 0, 8, 4, F_DET, 2, "FINE", 0}, {TO(lvl3), 0, 127, 60, F_PCT, 2, "LVL", 0},
    {TO(cutoff), 0, 127, 90, F_HZ, 3, "CUTOFF", 0}, {TO(res), 0, 127, 20, F_PCT, 3, "RES", 0}, {TO(fEnv), 0, 127, 80, F_BIP, 3, "ENV", 0}, {TO(fDec), 0, 127, 40, F_PCT, 3, "DEC", 0},
    {TO(atk), 0, 127, 0, F_PCT, 4, "ATK", 0}, {TO(dec), 0, 127, 40, F_PCT, 4, "DEC", 0}, {TO(sus), 0, 127, 100, F_PCT, 4, "SUS", 0}, {TO(vol), 0, 127, 110, F_PCT, 4, "VOL", 0},
};
static const Plugin PR_TR[] = {
    //                           s1 sm1 d1 l1   s2 sm2 d2 l2   s3 sm3 d3 l3  cut res fEnv fDec atk dec sus vol
    PL(ENG_TRIO, "Init",         2, 24, 4, 110, 2, 24, 4, 0,   2, 24, 4, 0,  127, 0, 64, 30,  0, 30, 127, 110),
    PL(ENG_TRIO, "Fat Lead",     2, 24, 4, 110, 2, 24, 6, 100, 3, 12, 4, 60, 95, 25, 80, 40,  1, 40, 110, 110),
    PL(ENG_TRIO, "Analog Bass",  2, 12, 4, 120, 3, 12, 5, 80,  0, 0, 4, 90,  55, 40, 100, 25, 0, 25, 110, 120),
    PL(ENG_TRIO, "Brass",        2, 24, 3, 110, 2, 24, 5, 110, 2, 36, 4, 40, 60, 15, 110, 55, 20, 60, 100, 110),
    PL(ENG_TRIO, "Organ",        0, 24, 4, 110, 0, 36, 4, 80,  0, 43, 4, 60, 127, 0, 64, 10,  2, 10, 127, 105),
    PL(ENG_TRIO, "Square Pluck", 3, 24, 4, 110, 4, 36, 4, 60,  5, 24, 4, 8,  40, 50, 120, 30, 0, 45, 0,   120),
    PL(ENG_TRIO, "Soft Pad",     1, 24, 3, 100, 2, 24, 5, 70,  1, 36, 4, 50, 70, 10, 70, 80,  80, 80, 110, 105),
};

#define FO(f) offsetof(FerrumP, f)
static const Group G_FM[] = {{"CARRIER", 0}, {"MODULATOR", 0}, {"MOD ENV", 1}, {"AMP", 1}};
static const Param P_FM[] = {
    {FO(cRatio), 0, 15, 1, F_CHOICE, 0, "RATIO", RATIOS}, {FO(tone), 0, 127, 100, F_PCT, 0, "TONE", 0},
    {FO(mRatio), 0, 15, 3, F_CHOICE, 1, "RATIO", RATIOS}, {FO(mFine), 0, 8, 4, F_DET, 1, "FINE", 0},
    {FO(index), 0, 127, 50, F_PCT, 1, "DEPTH", 0}, {FO(feedback), 0, 127, 0, F_PCT, 1, "FEEDBK", 0},
    {FO(idxDec), 0, 127, 50, F_PCT, 2, "DECAY", 0}, {FO(idxSus), 0, 127, 30, F_PCT, 2, "SUS", 0},
    {FO(atk), 0, 127, 0, F_PCT, 3, "ATK", 0}, {FO(dec), 0, 127, 50, F_PCT, 3, "DEC", 0}, {FO(sus), 0, 127, 90, F_PCT, 3, "SUS", 0}, {FO(vol), 0, 127, 110, F_PCT, 3, "VOL", 0},
};
static const Plugin PR_FM[] = {
    //                             cR mR mF idx iDc iSu fb tone atk dec sus vol
    PL(ENG_FERRUM, "Init",         1, 1, 4, 40, 50, 30, 0,  110, 0, 40, 110, 110),
    PL(ENG_FERRUM, "E. Piano",     1, 13, 4, 55, 55, 8,  0,  90,  0, 70, 40, 115),
    PL(ENG_FERRUM, "Bell",         1, 8, 6, 80, 85, 10, 0,  120, 0, 100, 0, 115),
    PL(ENG_FERRUM, "FM Bass",      1, 1, 4, 85, 35, 25, 40, 70,  0, 30, 110, 120),
    PL(ENG_FERRUM, "Metal Hit",    1, 10, 7, 120, 40, 0, 90, 127, 0, 60, 0, 115),
    PL(ENG_FERRUM, "Glass Keys",   3, 15, 4, 50, 60, 15, 10, 127, 0, 65, 30, 110),
    PL(ENG_FERRUM, "Growl",        1, 3, 5, 100, 20, 70, 60, 80,  0, 20, 120, 115),
};

#define WO(f) offsetof(TwangP, f)
static const Group G_TW[] = {{"STRING", 0}, {"TONE", 0}};
static const Param P_TW[] = {
    {WO(bright), 0, 127, 80, F_PCT, 0, "BRIGHT", 0}, {WO(decay), 0, 127, 80, F_PCT, 0, "DECAY", 0},
    {WO(pick), 0, 127, 40, F_PCT, 0, "PICK", 0}, {WO(body), 0, 127, 40, F_PCT, 1, "BODY", 0},
    {WO(drive), 0, 127, 0, F_PCT, 1, "DRIVE", 0}, {WO(vol), 0, 127, 115, F_PCT, 1, "VOL", 0},
};
static const Plugin PR_TW[] = {
    PL(ENG_TWANG, "Nylon",       50, 80, 40, 60, 0, 115),
    PL(ENG_TWANG, "Steel",       110, 100, 20, 30, 0, 115),
    PL(ENG_TWANG, "Harp",        70, 110, 64, 50, 0, 115),
    PL(ENG_TWANG, "Koto",        100, 60, 10, 20, 20, 115),
    PL(ENG_TWANG, "Muted",       30, 20, 40, 40, 0, 120),
    PL(ENG_TWANG, "Fuzz Guitar", 90, 90, 30, 20, 110, 110),
};

#define HO(f) offsetof(ThumpP, f)
static const Group G_TH[] = {{"DRUM", 0}, {"BODY", 0}, {"NOISE", 1}, {"OUT", 1}};
static const Param P_TH[] = {
    {HO(type), 0, 5, 0, F_CHOICE, 0, "TYPE", DRUMS}, {HO(click), 0, 127, 40, F_PCT, 0, "CLICK", 0},
    {HO(pitch), 0, 127, 30, F_PCT, 1, "PITCH", 0}, {HO(pEnv), 0, 127, 60, F_PCT, 1, "P.ENV", 0},
    {HO(pDec), 0, 127, 40, F_PCT, 1, "P.DEC", 0}, {HO(decay), 0, 127, 60, F_PCT, 1, "DECAY", 0},
    {HO(noise), 0, 127, 0, F_PCT, 2, "NOISE", 0}, {HO(tone), 0, 127, 64, F_PCT, 2, "TONE", 0},
    {HO(drive), 0, 127, 20, F_PCT, 3, "DRIVE", 0}, {HO(vol), 0, 127, 120, F_PCT, 3, "VOL", 0},
};
static const Plugin PR_TH[] = {
    //                           type pit pEnv pDec dec noise tone click drv vol
    PL(ENG_THUMP, "808 Kick",    0, 22, 50, 45, 85, 0, 40, 30, 20, 120),
    PL(ENG_THUMP, "Punch Kick",  0, 30, 75, 30, 55, 10, 60, 90, 60, 120),
    PL(ENG_THUMP, "Snare",       1, 60, 30, 20, 50, 90, 70, 40, 30, 115),
    PL(ENG_THUMP, "Tom",         2, 50, 40, 45, 65, 10, 50, 20, 10, 115),
    PL(ENG_THUMP, "Hat",         3, 60, 0, 0, 25, 127, 90, 0, 0, 95),
    PL(ENG_THUMP, "Open Hat",    3, 60, 0, 0, 60, 127, 85, 0, 0, 90),
    PL(ENG_THUMP, "Clap",        4, 60, 0, 0, 55, 127, 60, 0, 20, 110),
    PL(ENG_THUMP, "Laser Zap",   5, 70, 127, 50, 45, 0, 64, 0, 40, 110),
};

#define N(a) (u8)(sizeof(a) / sizeof(a[0]))
const Engine ENGINES[NENG] = {
    {"None", "", "", {0, 0, 0}, 0, 0, 0, 0, 0, 0, 0},
    {"Elixir", "WAVETABLE", "Two wavetable oscillators with unison, a filter, envelopes and an LFO. Draw your own wavetable!",
     {0x7c, 0xf2, 0x9a}, P_EL, N(P_EL), G_EL, N(G_EL), 2, PR_EL, N(PR_EL)},
    {"Trio", "3x OSC", "Three classic analog-style oscillators into a resonant low-pass filter.",
     {0xff, 0xb0, 0x4a}, P_TR, N(P_TR), G_TR, N(G_TR), 2, PR_TR, N(PR_TR)},
    {"Ferrum", "FM", "Two-operator FM synthesis: bells, e-pianos, metallic hits and growls.",
     {0x6a, 0xc8, 0xff}, P_FM, N(P_FM), G_FM, N(G_FM), 2, PR_FM, N(PR_FM)},
    {"Twang", "STRING", "A physically modelled plucked string: guitar, harp, koto.",
     {0xff, 0x7a, 0x8a}, P_TW, N(P_TW), G_TW, N(G_TW), 1, PR_TW, N(PR_TW)},
    {"Thump", "DRUMS", "Synthesizes kicks, snares, toms, hats, claps and zaps from scratch.",
     {0xc9, 0x8b, 0xff}, P_TH, N(P_TH), G_TH, N(G_TH), 2, PR_TH, N(PR_TH)},
};
