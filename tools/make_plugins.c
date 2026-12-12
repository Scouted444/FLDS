// Writes the plugin store pack: plugins/*.fdp + plugins/index.json.
// gcc -O2 -Iinclude source/synth.c source/samples.c tools/make_plugins.c -lm -o make_plugins && ./make_plugins plugins
#include "flds.h"
#include <stdio.h>
#include <math.h>

Song song;
Transport tr;
void plat_flush(const void* p, int n) { (void)p; (void)n; }
void plat_lock(void) {}
void plat_unlock(void) {}

#define PL(e, nm, au, ...) {e, 1, nm, au, {__VA_ARGS__}}
typedef struct { Plugin p; int wave; const char* desc; } Item;   // wave: -1 none, 0-3 preset shape, 10+ special

// Original sounds for the store (on top of the built-in presets)
static const Item EXTRA[] = {
    //                                                     aTb aPos aLv aSm aU aD  bOn bTb bPos bLv bSm bU bD  sub nse  fT cut res fEnv drv  atk dec sus e2A e2D  lSh lRt lDs lAm  vol
    {PL(ENG_ELIXIR, "Neon Arp", "FL DS",                   1,  95, 110, 24, 3, 1,  1,  0,  60, 50, 36, 1, 0,  0,  0,   0, 60, 50, 110, 0, 0, 38, 20,  0, 30,  0, 0, 0, 0,  115), -1, "Bright, bouncy arpeggio pluck"},
    {PL(ENG_ELIXIR, "Formant Wob", "FL DS",                3,  50, 115, 12, 2, 1,  0,  0,  0,  80, 24, 1, 0,  80, 0,   0, 80, 40, 64, 60, 0, 20, 127, 0, 20,  1, 2, 0, 120, 120), -1, "Talking wobble bass"},
    {PL(ENG_ELIXIR, "Fold Lead", "FL DS",                  4,  80, 110, 24, 3, 1,  1,  4,  30, 60, 36, 1, 0,  0,  0,   0, 90, 30, 70, 40, 2, 40, 110, 0, 40,  0, 4, 3, 10,  110), -1, "Gritty wave-folded lead with vibrato"},
    {PL(ENG_ELIXIR, "Squiggle Bass", "FL DS",              NWT, 127, 120, 12, 1, 0, 0, 0, 0,  80, 24, 1, 0,  90, 0,   0, 70, 55, 85, 70, 0, 25, 120, 0, 25,  0, 0, 0, 0,  120), 10, "Bass built from a hand-drawn wavetable"},
    {PL(ENG_ELIXIR, "Dream Pad", "FL DS",                  5,  30, 100, 24, 5, 1,  1,  3,  60, 70, 36, 5, 1,  0,  8,   0, 75, 20, 64, 0,  90, 90, 110, 0, 40, 0, 0, 0, 70,  105), -1, "Slow, shimmering pad"},
    //                                                   s1 sm1 d1 l1   s2 sm2 d2 l2   s3 sm3 d3 l3  cut res fEnv fDec atk dec sus vol
    {PL(ENG_TRIO, "Pulse Pad", "FL DS",                  4, 24, 3, 100, 4, 24, 6, 90,  0, 12, 4, 50, 65, 15, 70, 90,  85, 90, 110, 105), -1, "Warm detuned pulse pad"},
    {PL(ENG_TRIO, "Acid Line", "FL DS",                  2, 12, 4, 120, 0, 0, 4, 0,    0, 0, 4, 0,   30, 110, 115, 30, 0, 30, 100, 115), -1, "Squelchy resonant bass line"},
    {PL(ENG_TRIO, "Hoover", "FL DS",                     2, 24, 0, 110, 2, 24, 8, 110, 4, 12, 4, 80, 85, 20, 80, 60,  10, 60, 115, 110), -1, "Wide, detuned rave lead"},
    //                                                     cR mR mF idx iDc iSu fb tone atk dec sus vol
    {PL(ENG_FERRUM, "Tubular Bell", "FL DS",               1, 10, 5, 90, 100, 15, 0, 110, 0, 110, 0, 115), -1, "Long, ringing tubular bell"},
    {PL(ENG_FERRUM, "Wood Block", "FL DS",                 3, 14, 4, 70, 12, 0, 20, 100, 0, 14, 0, 120), -1, "Short percussive knock"},
    {PL(ENG_FERRUM, "Rhodes-ish", "FL DS",                 1, 1, 5, 45, 60, 12, 10, 85, 0, 80, 50, 115), -1, "Soft electric-piano keys"},
    //                                                bright dec pick body drv vol
    {PL(ENG_TWANG, "Banjo", "FL DS",                   120, 50, 15, 10, 10, 115), -1, "Bright, snappy banjo pluck"},
    {PL(ENG_TWANG, "Bass Pluck", "FL DS",              40, 70, 50, 80, 20, 120), -1, "Round plucked bass (play it low)"},
    //                                                type pit pEnv pDec dec noise tone click drv vol
    {PL(ENG_THUMP, "Trap Kick", "FL DS",                0, 18, 60, 55, 110, 0, 40, 60, 50, 120), -1, "Long booming 808-style kick"},
    {PL(ENG_THUMP, "Rim Shot", "FL DS",                 2, 110, 20, 10, 12, 60, 110, 90, 40, 110), -1, "Tight, clicky rim"},
    {PL(ENG_THUMP, "Tight Snare", "FL DS",              1, 75, 25, 15, 30, 110, 90, 60, 50, 115), -1, "Short punchy snare"},
    {PL(ENG_THUMP, "Shaker", "FL DS",                   3, 60, 0, 0, 14, 127, 110, 0, 0, 90), -1, "Short bright shaker"},
};

static void special(s8* w, int kind) {
    if (kind < 10) { wave_preset(w, kind); return; }
    for (int i = 0; i < 256; i++) {   // "squiggle": saw with a wobbly notch
        float t = i / 256.f;
        float v = (1.f - 2.f * t) * 0.8f + 0.35f * sinf(t * 6.2831853f * 5) * (t > 0.3f && t < 0.7f);
        w[i] = (s8)(v * 120);
    }
}

static void fname(const char* nm, char* out) {
    int j = 0;
    for (int i = 0; nm[i]; i++) {
        char c = nm[i];
        if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9')) out[j++] = c;
        else if (c == ' ' && j && out[j - 1] != '_') out[j++] = '_';
    }
    strcpy(out + j, ".fdp");
}

static void jstr(FILE* f, const char* s) {
    fputc('"', f);
    for (; *s; s++) { if (*s == '"' || *s == '\\') fputc('\\', f); fputc(*s, f); }
    fputc('"', f);
}

int main(int argc, char** argv) {
    const char* dir = argc > 1 ? argv[1] : "plugins";
    char path[256];
    sprintf(path, "%s/index.json", dir);
    FILE* idx = fopen(path, "w");
    if (!idx) { perror(path); return 1; }
    fprintf(idx, "[\n");
    int first = 1, count = 0;
    u8 file[FDP_SIZE];
    s8 w[256];
    // built-in presets first, then the extras
    for (int pass = 0; pass < 2; pass++) {
        int n = pass ? (int)(sizeof EXTRA / sizeof EXTRA[0]) : 0;
        if (!pass) for (int e = 1; e < NENG; e++) n += ENGINES[e].npresets;
        for (int k = 0, e = 1, pi = 0; k < n; k++) {
            const Plugin* P;
            const char* desc;
            int wk;
            if (pass) { P = &EXTRA[k].p; wk = EXTRA[k].wave; desc = EXTRA[k].desc; }
            else {
                while (pi >= ENGINES[e].npresets) { e++; pi = 0; }
                P = &ENGINES[e].presets[pi++];
                wk = P->engine == ENG_ELIXIR ? 1 : -1;
                desc = "Built into FL DS";
            }
            if (wk >= 0) special(w, wk); else memset(w, 0, 256);
            int sz = plug_to_file(P, wk >= 0 ? w : 0, file);
            char fn[32]; fname(P->name, fn);
            char pre[48];
            sprintf(pre, "%s_%s", ENGINES[P->engine].name, fn);
            sprintf(path, "%s/%s", dir, pre);
            FILE* f = fopen(path, "wb"); fwrite(file, 1, sz, f); fclose(f);
            fprintf(idx, "%s  {\"file\":", first ? "" : ",\n");
            jstr(idx, pre);
            fprintf(idx, ",\"name\":"); jstr(idx, P->name);
            fprintf(idx, ",\"engine\":"); jstr(idx, ENGINES[P->engine].name);
            fprintf(idx, ",\"author\":"); jstr(idx, P->author);
            fprintf(idx, ",\"desc\":"); jstr(idx, desc);
            fprintf(idx, ",\"builtin\":%s}", pass ? "false" : "true");
            first = 0; count++;
        }
    }
    fprintf(idx, "\n]\n");
    fclose(idx);
    printf("wrote %d plugins to %s\n", count, dir);
    return 0;
}
