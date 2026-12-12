// Offline renderer: plays the demo song through the real FL DS sequencer and
// mixes the instruments roughly the way the DS sound hardware does.
// gcc -O2 -Iinclude source/song.c source/samples.c tools/render_wav.c -lm -o render && ./render demo.wav
#include "flds.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>

#define OUT_RATE 32768
typedef struct { int on, vol, pan; const Inst* I; double pos, inc; } V;
static V v[16];
static int rr;
static float *mixL, *mixR;
static long cur, total;

void plat_flush(const void* p, int n) { (void)p; (void)n; }
int plat_note_on(const Inst* I, int key, int vol, int pan) {
    double f = I->rate * pow(2.0, (key - I->baseKey) / 12.0);
    if (f > 65535) f = 65535;
    int ch = -1;
    for (int i = 0; i < 16 && ch < 0; i++) { int c = (rr + i) & 15; if (!v[c].on) ch = c; }
    if (ch < 0) ch = rr;
    rr = (ch + 1) & 15;
    v[ch] = (V){1, vol, pan, I, 0, f / OUT_RATE};
    return ch;
}
void plat_note_off(int id) { if (id >= 0 && id < 16) v[id].on = 0; }
void plat_lock(void) {}
void plat_unlock(void) {}
void plat_clock_start(void) {}
void plat_clock_stop(void) {}
int plat_has_storage(void) { return 0; }
int plat_save(int s, const void* d, int n) { (void)s; (void)d; (void)n; return -1; }
int plat_load(int s, void* d, int n) { (void)s; (void)d; (void)n; return -1; }
int plat_list_plugins(char n[][24], int m) { (void)n; (void)m; return 0; }
int plat_read_plugin(const char* n, void* d, int m) { (void)n; (void)d; (void)m; return -1; }
int plat_write_plugin(const char* n, const void* d, int s) { (void)n; (void)d; (void)s; return -1; }

static void render(long n) {
    for (long i = 0; i < n && cur < total; i++, cur++) {
        float l = 0, r = 0;
        for (int c = 0; c < 16; c++) {
            if (!v[c].on) continue;
            const Inst* I = v[c].I;
            long p = (long)v[c].pos;
            if (p + 1 >= (long)I->len) {
                if (!I->loopStart) { v[c].on = 0; continue; }
                v[c].pos -= I->len - I->loopStart; p = (long)v[c].pos;   // sustain loop
            }
            double fr = v[c].pos - p;
            float s = (float)(I->data[p] * (1 - fr) + I->data[p + 1] * fr) / 32768.f;
            s *= v[c].vol / 127.f;
            l += s * (127 - v[c].pan) / 127.f;
            r += s * v[c].pan / 127.f;
            v[c].pos += v[c].inc;
        }
        mixL[cur] = l * 0.5f; mixR[cur] = r * 0.5f;
    }
}

int main(int argc, char** argv) {
    song_demo();
    int loops = song_length() * NSTEP;
    total = OUT_RATE * 40;
    mixL = calloc(total, sizeof(float)); mixR = calloc(total, sizeof(float));
    seq_play();
    double acc = 0;
    for (int i = 0; i < loops; i++) {
        double secs = seq_stepTicks(tr.curStep) / 32728.5;
        acc += secs * OUT_RATE;
        long n = (long)acc; acc -= n;
        render(n);
        if (i < loops - 1) seq_tick();
    }
    render(OUT_RATE * 2);
    long len = cur;
    float peak = 0;
    for (long i = 0; i < len; i++) { if (fabsf(mixL[i]) > peak) peak = fabsf(mixL[i]); if (fabsf(mixR[i]) > peak) peak = fabsf(mixR[i]); }
    printf("length %.1fs peak %.2f\n", (double)len / OUT_RATE, peak);
    float g = peak > 0.95f ? 0.95f / peak : 1;
    FILE* f = fopen(argc > 1 ? argv[1] : "demo.wav", "wb");
    int dataBytes = (int)len * 4;
    int hdr[] = {0x46464952, 36 + dataBytes, 0x45564157, 0x20746d66, 16, 0x00020001, OUT_RATE, OUT_RATE * 4, 0x00100004, 0x61746164, dataBytes};
    fwrite(hdr, 4, 11, f);
    for (long i = 0; i < len; i++) {
        short s[2] = {(short)(mixL[i] * g * 32767), (short)(mixR[i] * g * 32767)};
        fwrite(s, 2, 2, f);
    }
    fclose(f);
    return 0;
}
