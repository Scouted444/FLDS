// PC simulator: runs the real FL DS UI/sequencer code and dumps screenshots.
// gcc -O2 -Iinclude source/font.c source/gfx.c source/song.c source/ui.c source/samples.c tools/sim.c -o sim
#include "flds.h"
#include <stdio.h>
#include <stdlib.h>
#define RK 150

static u16 top[SW * SH], bot[SW * SH];
static int nextId;
int plat_note_on(const Inst* I, int key, int vol, int pan) { (void)I; (void)key; (void)vol; (void)pan; return (nextId++) & 15; }
void plat_flush(const void* p, int n) { (void)p; (void)n; }
void plat_note_off(int id) { (void)id; }
void plat_lock(void) {}
void plat_unlock(void) {}
void plat_clock_start(void) {}
void plat_clock_stop(void) {}
int plat_has_storage(void) { return 1; }
int plat_save(int slot, const void* d, int n) { char p[64]; sprintf(p, "/tmp/flds_slot%d.fld", slot); FILE* f = fopen(p, "wb"); if (!f) return -1; fwrite(d, 1, n, f); fclose(f); return 0; }
int plat_load(int slot, void* d, int n) { char p[64]; sprintf(p, "/tmp/flds_slot%d.fld", slot); FILE* f = fopen(p, "rb"); if (!f) return -1; int r = fread(d, 1, n, f); fclose(f); return r == n ? 0 : -1; }

static void shot(const char* name) {
    ui_draw(top, bot);
    FILE* f = fopen(name, "wb");
    fprintf(f, "P6 %d %d 255\n", SW, SH * 2 + 8);
    for (int y = 0; y < SH * 2 + 8; y++)
        for (int x = 0; x < SW; x++) {
            u16 c = y < SH ? top[y * SW + x] : y < SH + 8 ? 0 : bot[(y - SH - 8) * SW + x];
            unsigned char px[3] = {(c & 31) << 3, ((c >> 5) & 31) << 3, ((c >> 10) & 31) << 3};
            if (y >= SH && y < SH + 8) px[0] = px[1] = px[2] = 16;
            fwrite(px, 1, 3, f);
        }
    fclose(f);
}

static void frames(int n) { for (int i = 0; i < n; i++) ui_update(0, 0, 0, 0, 0, 0); }
static void tap(int x, int y) { ui_update(0, 0, 0, 1, x, y); ui_update(0, 0, 0, 0, x, y); }
static void key(int k) { ui_update(k, k, k, 0, 0, 0); ui_update(0, 0, 0, 0, 0, 0); }

int main(void) {
    song_demo();
    ui_init();
    frames(31);
    shot("shot_0_splash.ppm");
    tap(128, 100);
    frames(200);
    shot("shot_1_rack.ppm");
    // play song to bar 9 step 6
    seq_play();
    for (int i = 0; i < 8 * 16 + 5; i++) { seq_tick(); if (i % 2) frames(1); }
    frames(2);
    shot("shot_2_playing.ppm");
    tap(40, 28 + 6 * 19 + 8); frames(3); tap(40, 28 + 6 * 19 + 8);  // double-tap Pluck
    key(K_X);
    shot("shot_3_piano_pluck.ppm");
    tap(34 + 35 * 2 + 10, 5);          // MIXER
    for (int i = 0; i < 3; i++) { seq_tick(); frames(1); }
    shot("shot_4_mixer.ppm");
    tap(34 + 35 * 3 + 10, 5);          // SONG
    shot("shot_5_song.ppm");
    seq_stop();
    tr.pat = 6; // Lead pattern
    tap(34 + 10, 5);
    shot("shot_6_rack_lead.ppm");
    // piano roll on lead
    tap(RK, 28 + 7 * 19 + 8);
    shot("shot_7_piano_lead.ppm");
    // edit test: draw a note, drag-move, delete
    Clip* L = &song.pat[6][7];
    int before = L->count;
    // draw a new note at step 1 (row 1) and drag to make it 3 long
    ui_update(0, 0, 0, 1, 24 + 14 * 1 + 3, 32 + 1 * 7 + 2);
    ui_update(0, 0, 0, 1, 24 + 14 * 3 + 3, 32 + 1 * 7 + 2);
    ui_update(0, 0, 0, 0, 0, 0);
    printf("draw: %d -> %d, len=%d key=%d\n", before, L->count, L->n[L->count-1].len, L->n[L->count-1].key);
    // move it 2 steps right, 1 row down
    int k0 = L->n[L->count-1].key;
    ui_update(0, 0, 0, 1, 24 + 14 * 1 + 5, 32 + 1 * 7 + 2);
    ui_update(0, 0, 0, 1, 24 + 14 * 3 + 5, 32 + 2 * 7 + 2);
    ui_update(0, 0, 0, 0, 0, 0);
    printf("move: step=%d key=%d (was %d) count=%d\n", L->n[L->count-1].step, L->n[L->count-1].key, k0, L->count);
    shot("shot_8_edit.ppm");
    // tap it to delete
    ui_update(0, 0, 0, 1, 24 + 14 * 3 + 5, 32 + 2 * 7 + 2);
    ui_update(0, 0, 0, 0, 0, 0);
    printf("delete: count=%d\n", L->count);
    // save/load roundtrip
    song.bpm = 99; tap(34 + 35 * 3 + 10, 5);
    tap(100, 160); tap(100, 160); song.bpm = 50; tap(140, 160); tap(140, 160);
    printf("save/load bpm=%d\n", song.bpm);
    printf("song size %d bytes\n", (int)sizeof(Song));
    // Elixir screens
    song_demo(); tr.pat = 6;
    tap(34 + 20, 5);                          // rack
    tap(50, 28 + 7 * 19 + 8);                 // select Elixir channel
    shot("shot_9_rack_elixir.ppm");
    tap(34 + 4 * 35 + 10, 5);                 // SYNTH tab
    shot("shot_10_elixir_osc.ppm");
    // twist the filter cutoff knob down and release (re-render)
    ui_update(0, 0, 0, 1, 118, 172); ui_update(0, 0, 0, 1, 118, 190); ui_update(0, 0, 0, 0, 0, 0);
    printf("cutoff now %d\n", song.patch[7].cutoff);
    tap(220, 20);                             // MOD page
    shot("shot_11_elixir_mod.ppm");
    tap(100, 20);                             // next preset
    printf("preset now %s\n", song.patch[7].name);
    ui_update(K_UP, 0, K_UP, 0, 0, 0); ui_update(0,0,0,0,0,0);  // channel 6 (sampler)
    shot("shot_12_elixir_empty.ppm");
    return 0;
}
