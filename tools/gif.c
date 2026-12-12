// Records an animated demo of FL DS (frames as PPM) by driving the real UI code.
// gcc -O2 -Iinclude source/font.c source/gfx.c source/song.c source/ui.c source/samples.c tools/gif.c -o gif && ./gif outdir
#include "flds.h"
#include <stdio.h>

static u16 top[SW * SH], bot[SW * SH];
static int nid;
int plat_note_on(const Inst* a, int b, int c, int d) { (void)a; (void)b; (void)c; (void)d; return (nid++) & 15; }
void plat_flush(const void* p, int n) { (void)p; (void)n; }
void plat_note_off(int id) { (void)id; }
void plat_lock(void) {}
void plat_unlock(void) {}
void plat_clock_start(void) {}
void plat_clock_stop(void) {}
int plat_has_storage(void) { return 1; }
int plat_save(int s, const void* d, int n) { (void)s; (void)d; (void)n; return 0; }
int plat_load(int s, void* d, int n) { (void)s; (void)d; (void)n; return -1; }

static const char* dir;
static int shotN;
static FILE* taps;

static void dump(void) {
    char p[256]; sprintf(p, "%s/f%04d.ppm", dir, shotN++);
    FILE* f = fopen(p, "wb");
    fprintf(f, "P6 %d %d 255\n", SW, SH * 2);
    for (int y = 0; y < SH * 2; y++)
        for (int x = 0; x < SW; x++) {
            u16 c = y < SH ? top[y * SW + x] : bot[(y - SH) * SW + x];
            unsigned char px[3] = {(c & 31) << 3, ((c >> 5) & 31) << 3, ((c >> 10) & 31) << 3};
            fwrite(px, 1, 3, f);
        }
    fclose(f);
}

typedef struct { int frame, x, y, hold, dy; } Tap;
static const Tap SCRIPT[] = {
    {45, 128, 100, 2},                       // dismiss splash
    {90, 92 + 4 * 10 + 4, 28 + 4 * 19 + 8, 3},   // snare steps
    {108, 92 + 12 * 10 + 4, 28 + 4 * 19 + 8, 3},
    {126, 92 + 15 * 10 + 4, 28 + 4 * 19 + 8, 3},
    {150, 50, 28 + 6 * 19 + 8, 3},          // select Pluck
    {200, 34 + 35 + 15, 6, 3},              // PIANO tab
    {250, 24 + 14 * 8 + 6, 32 + 4 * 7 + 3, 3},   // draw a note
    {350, 34 + 70 + 15, 6, 3},              // MIXER tab
    {385, 2 + 7 * 28 + 18, 120, 12, -3},    // drag pluck fader
    {470, 34 + 105 + 15, 6, 3},             // SONG tab
    {550, 34 + 20, 6, 3},                   // back to RACK
    {575, 50, 28 + 7 * 19 + 8, 3},          // select the Elixir channel
    {610, 34 + 140 + 15, 6, 3},             // SYNTH tab
    {660, 16, 89, 16, -2},                  // sweep osc A wavetable position
    {700, 118, 172, 16, 2},                 // pull the filter cutoff down
    {750, 220, 20, 3},                      // MOD page
    {790, 60, 172, 14, -2},                 // LFO amount
};

int main(int argc, char** argv) {
    dir = argc > 1 ? argv[1] : ".";
    char tp[256]; sprintf(tp, "%s/taps.txt", dir); taps = fopen(tp, "w");
    song_demo();
    ui_init();
    tr.pat = 0;
    tr.startBar = 8;
    double acc = 0;
    int nTaps = sizeof SCRIPT / sizeof SCRIPT[0], ti = 0, holdLeft = 0, tx = 0, ty = 0;
    for (int f = 0; f < 850; f++) {
        if (f == 60) { seq_play(); acc = 0; }
        if (f == 195) tr.pat = 1;   // show the Am chord pattern in the piano roll
        if (ti < nTaps && SCRIPT[ti].frame == f) { tx = SCRIPT[ti].x; ty = SCRIPT[ti].y; holdLeft = SCRIPT[ti].hold; ti++; }
        int touching = holdLeft > 0;
        static int curDy, t0;
        if (ti > 0 && SCRIPT[ti - 1].frame == f) { curDy = SCRIPT[ti - 1].dy; t0 = f; }
        int dy = touching ? (f - t0) * curDy : 0;
        ui_update(0, 0, 0, touching, tx, ty + dy);
        if (holdLeft > 0) holdLeft--;
        if (tr.playing) {
            acc += 32728.5 / 60.0;
            while (acc >= seq_stepTicks(tr.curStep)) { acc -= seq_stepTicks(tr.curStep); seq_tick(); }
        }
        if (f % 3 == 0) {
            ui_draw(top, bot);
            dump();
            fprintf(taps, "%d %d %d\n", touching, tx, ty + dy);
        }
    }
    fclose(taps);
    return 0;
}
