// Song model, demo project and the step sequencer.
#include "flds.h"

Song song;
Transport tr;
volatile u8 meter[NCH + 1];

// ------------------------------------------------------------------ clips
int clip_find(const Clip* c, int step, int key) {
    for (int i = c->count - 1; i >= 0; i--) {
        const Note* n = &c->n[i];
        if (n->key == key && step >= n->step && step < n->step + n->len) return i;
    }
    return -1;
}

int clip_add(Clip* c, int step, int len, int key, int vel) {
    if (c->count >= MAXN) return -1;
    if (step < 0 || step >= NSTEP) return -1;
    if (len < 1) len = 1;
    if (step + len > NSTEP) len = NSTEP - step;
    Note* n = &c->n[c->count];
    n->step = step; n->len = len; n->key = key; n->vel = vel;
    return c->count++;
}

void clip_del(Clip* c, int idx) {
    if (idx < 0 || idx >= c->count) return;
    for (int i = idx; i < c->count - 1; i++) c->n[i] = c->n[i + 1];
    c->count--;
}

int clip_stepOn(const Clip* c, int step) {
    for (int i = 0; i < c->count; i++) if (c->n[i].step == step) return 1;
    return 0;
}

int clip_isSimple(const Clip* c, int root) {
    for (int i = 0; i < c->count; i++)
        if (c->n[i].key != root || c->n[i].len != 1) return 0;
    return 1;
}

int pat_isEmpty(int p) {
    for (int c = 0; c < NCH; c++) if (song.pat[p][c].count) return 0;
    return 1;
}

int song_length(void) {
    int len = 0;
    for (int t = 0; t < NTRK; t++)
        for (int b = 0; b < NBAR; b++)
            if (song.pl[t][b] >= 0 && b + 1 > len) len = b + 1;
    return len ? len : 1;
}

// ------------------------------------------------------------------ project
static void setch(int i, const char* nm, int inst, int vol, int pan, int root) {
    Channel* c = &song.ch[i];
    memset(c, 0, sizeof *c);
    strncpy(c->name, nm, sizeof c->name - 1);
    c->inst = inst; c->vol = vol; c->pan = pan; c->root = root;
}

void song_new(void) {
    memset(&song, 0, sizeof song);
    memcpy(song.magic, "FLDS", 4);
    song.version = SONG_VERSION;
    song.bpm = 130;
    song.swing = 0;
    song.master = 110;
    strcpy(song.title, "Untitled");
    setch(0, "Kick", 0, 110, 64, 60);
    setch(1, "Clap", 1, 96, 64, 60);
    setch(2, "Hat", 2, 80, 56, 60);
    setch(3, "OpenHat", 3, 72, 72, 60);
    setch(4, "Snare", 4, 92, 64, 60);
    setch(5, "Bass", 5, 108, 64, 45);
    setch(6, "Pluck", 6, 84, 64, 60);
    setch(7, "Lead", 7, 80, 64, 72);
    for (int p = 0; p < NPAT; p++) {
        song.patName[p][0] = 'P'; song.patName[p][1] = 'a'; song.patName[p][2] = 't';
        song.patName[p][3] = ' '; song.patName[p][4] = '1' + p; song.patName[p][5] = 0;
    }
    memset(song.pl, -1, sizeof song.pl);
    for (int c = 0; c < NCH; c++) { song.plug[c] = ENGINES[ENG_ELIXIR].presets[0]; wave_preset(song.wave[c], 1); }
    tr.pat = 0; tr.startBar = 0;
}

static void steps(int p, int ch, const char* s, int vel) {   // "x...x...", X = accent
    for (int i = 0; i < NSTEP && s[i]; i++)
        if (s[i] == 'x' || s[i] == 'X' || s[i] == 'o')
            clip_add(&song.pat[p][ch], i, 1, song.ch[ch].root, s[i] == 'X' ? 127 : s[i] == 'o' ? vel * 2 / 3 : vel);
}
static void chord(int p, int ch, int step, int len, int a, int b, int c, int vel) {
    clip_add(&song.pat[p][ch], step, len, a, vel);
    clip_add(&song.pat[p][ch], step, len, b, vel);
    clip_add(&song.pat[p][ch], step, len, c, vel);
}
static void bassline(int p, int root) {
    static const u8 st[5] = {0, 3, 6, 10, 14}, ln[5] = {2, 2, 3, 3, 2};
    static const s8 oc[5] = {0, 0, 12, 0, 12};
    for (int i = 0; i < 5; i++) clip_add(&song.pat[p][5], st[i], ln[i], root + oc[i], i ? 100 : 120);
}
static void stabs(int p, int a, int b, int c) {
    static const u8 st[5] = {0, 3, 6, 10, 13}, ln[5] = {3, 3, 3, 3, 3};
    for (int i = 0; i < 5; i++) chord(p, 6, st[i], ln[i], a, b, c, i == 0 ? 110 : 90);
}

void song_demo(void) {
    song_new();
    strcpy(song.title, "Pocket Anthem");
    song.bpm = 128;
    song.swing = 8;
    static const char* names[NPAT] = {"Beat", "Am", "F", "C", "G", "Fill", "Lead", "Intro"};
    for (int p = 0; p < NPAT; p++) strcpy(song.patName[p], names[p]);
    // P1 Beat
    steps(0, 0, "x...x...x...x...", 118);
    steps(0, 1, "....x.......x...", 100);
    steps(0, 2, "o.o.o.o.o.o.o.ox", 90);
    steps(0, 3, "..x...x...x...x.", 88);
    // chord patterns (bass + pluck stabs)
    bassline(1, 45); stabs(1, 57, 60, 64);   // Am
    bassline(2, 41); stabs(2, 57, 60, 65);   // F
    bassline(3, 48); stabs(3, 55, 60, 64);   // C
    bassline(4, 43); stabs(4, 55, 59, 62);   // G
    // P6 Fill
    steps(5, 0, "x.......x.......", 118);
    steps(5, 4, "........xoxoxxXX", 96);
    // P7 Lead motif (A minor pentatonic)
    {
        static const u8 st[8] = {0, 3, 4, 6, 10, 11, 12, 15}, ln[8] = {2, 1, 2, 3, 1, 1, 3, 1};
        static const u8 ky[8] = {76, 74, 72, 69, 72, 74, 76, 79};
        for (int i = 0; i < 8; i++) clip_add(&song.pat[6][7], st[i], ln[i], ky[i], i == 0 || i == 6 ? 118 : 96);
    }
    // P8 Intro hats
    steps(7, 2, "o.x.o.x.o.x.o.xX", 80);
    steps(7, 3, "..............x.", 70);
    // arrangement
    for (int b = 0; b < 16; b++) {
        song.pl[0][b] = b < 4 ? 7 : 0;
        song.pl[1][b] = 1 + (b & 3);
        if (b >= 8 && b < 15) song.pl[2][b] = 6;
    }
    song.pl[0][0] = 7;
    song.pl[3][7] = 5; song.pl[3][15] = 5;
    // the lead is played by Elixir, the wavetable synth plugin
    strcpy(song.ch[7].name, "Elixir");
    song.ch[7].vol = 74;
    synth_load(7, ENG_ELIXIR, 1);
    tr.songMode = 1;
}

// ------------------------------------------------------------------ sequencer
typedef struct { int id, left, ch, frames; } Voice;
static Voice vc[16];
static int vcNext;

static void trigger(int ch, int key, int vel, int len);
void seq_trigger(int ch, int key, int vel, int len) { plat_lock(); trigger(ch, key, vel, len); plat_unlock(); }

static void trigger(int ch, int key, int vel, int len) {
    Channel* C = &song.ch[ch];
    int vol = vel * C->vol / 127 * song.master / 127;
    if (vol > 127) vol = 127;
    // closed hat chokes open hat
    if (C->inst == 2 && !C->synth)
        for (int i = 0; i < 16; i++)
            if (vc[i].id >= 0 && vc[i].ch >= 0 && song.ch[vc[i].ch].inst == 3 && !song.ch[vc[i].ch].synth) { plat_note_off(vc[i].id); vc[i].id = -1; }
    const Inst* I = chan_inst(ch);
    int id = plat_note_on(I, key, vol, C->pan);
    if (id < 0) return;
    for (int i = 0; i < 16; i++) if (vc[i].id == id) vc[i].id = -1;   // hw channel got reused
    Voice* v = &vc[vcNext]; vcNext = (vcNext + 1) & 15;
    v->id = id; v->ch = ch; v->left = I->tonal ? len : 0;
    // previews (and anything while stopped) release on a frame timer, since synth notes sustain
    v->frames = tr.playing ? 0 : (I->loopStart ? 24 : 0);
    int m = vol + 20; if (m > 127) m = 127;
    if (meter[ch] < m) meter[ch] = m;
    if (meter[NCH] < m) meter[NCH] = m;
}

void seq_killAll(void) {
    plat_lock();
    for (int i = 0; i < 16; i++) { if (vc[i].id >= 0) plat_note_off(vc[i].id); vc[i].id = -1; vc[i].left = 0; vc[i].frames = 0; }
    plat_unlock();
}

static void tick(void);
void seq_tick(void) { plat_lock(); tick(); plat_unlock(); }

static void tick(void) {
    if (!tr.playing) return;
    for (int i = 0; i < 16; i++)
        if (vc[i].id >= 0 && vc[i].left > 0 && --vc[i].left == 0) { plat_note_off(vc[i].id); vc[i].id = -1; }

    int pats[NTRK], np = 0;
    if (tr.songMode) {
        for (int t = 0; t < NTRK; t++) {
            int p = song.pl[t][tr.bar], dup = 0;
            if (p < 0) continue;
            for (int k = 0; k < np; k++) if (pats[k] == p) dup = 1;
            if (!dup) pats[np++] = p;
        }
    } else pats[np++] = tr.pat;

    for (int k = 0; k < np; k++)
        for (int c = 0; c < NCH; c++) {
            if (song.ch[c].mute) continue;
            Clip* cl = &song.pat[pats[k]][c];
            for (int i = 0; i < cl->count; i++)
                if (cl->n[i].step == tr.step) trigger(c, cl->n[i].key, cl->n[i].vel, cl->n[i].len);
        }

    tr.curStep = tr.step; tr.curBar = tr.bar;
    if (++tr.step >= NSTEP) {
        tr.step = 0;
        if (tr.songMode && ++tr.bar >= song_length()) tr.bar = 0;
    }
}

int seq_stepTicks(int step) {
    int base = 32728 * 15 / (song.bpm ? song.bpm : 120);
    int d = base * song.swing / 300;
    return (step & 1) ? base - d : base + d;
}

void seq_play(void) {
    if (tr.playing) return;
    seq_killAll();
    tr.step = 0;
    tr.bar = tr.songMode ? tr.startBar : 0;
    if (tr.bar >= song_length()) tr.bar = 0;
    tr.playing = 1;
    seq_tick();
    plat_clock_start();
}

void seq_stop(void) {
    tr.playing = 0;
    plat_clock_stop();
    seq_killAll();
    tr.curStep = -1;
    tr.curBar = tr.songMode ? tr.startBar : 0;
}

void seq_toggle(void) { if (tr.playing) seq_stop(); else seq_play(); }

void seq_frame(void) {
    for (int i = 0; i <= NCH; i++) meter[i] = meter[i] > 4 ? meter[i] - 4 : 0;
    plat_lock();
    for (int i = 0; i < 16; i++)
        if (vc[i].id >= 0 && vc[i].frames > 0 && --vc[i].frames == 0) { plat_note_off(vc[i].id); vc[i].id = -1; }
    // a held synth note (looping) keeps the meter alive
    for (int i = 0; i < 16; i++)
        if (vc[i].id >= 0 && vc[i].left > 0 && song.ch[vc[i].ch].synth && meter[vc[i].ch] < 70) meter[vc[i].ch] = 70;
    plat_unlock();
}
