// FL DS user interface: toolbar + playlist on top, editors on the touch screen.
#include "flds.h"
#include <stdio.h>
#include <stddef.h>
#include <math.h>

// ------------------------------------------------------------------ theme
#define C_BG       COL8(0x3a, 0x40, 0x45)
#define C_BGD      COL8(0x2b, 0x30, 0x34)
#define C_BGDD     COL8(0x21, 0x25, 0x28)
#define C_PANEL    COL8(0x46, 0x4d, 0x53)
#define C_BTN      COL8(0x5a, 0x61, 0x68)
#define C_TXT      COL8(0xd2, 0xd6, 0xda)
#define C_DIM      COL8(0x8c, 0x94, 0x9b)
#define C_DARKTXT  COL8(0x22, 0x26, 0x29)
#define C_ORANGE   COL8(0xff, 0x9e, 0x32)
#define C_GREEN    COL8(0x96, 0xe0, 0x52)
#define C_GREEND   COL8(0x2f, 0x45, 0x27)
#define C_LCD      COL8(0x15, 0x18, 0x1b)
#define C_LCDTXT   COL8(0xff, 0xae, 0x48)
#define C_STEPA    COL8(0x5c, 0x62, 0x68)
#define C_STEPB    COL8(0x72, 0x55, 0x59)
#define C_STEPON   COL8(0xdc, 0xe0, 0xe3)
#define C_NOTE     COL8(0x84, 0xd4, 0x8e)
#define C_NOTEB    COL8(0x35, 0x6e, 0x40)
#define C_GRID1    COL8(0x36, 0x3c, 0x41)
#define C_GRID2    COL8(0x2f, 0x34, 0x39)

#define E_BG     COL8(0x1b, 0x18, 0x26)
#define E_PANEL  COL8(0x29, 0x24, 0x3a)
#define E_PANEL2 COL8(0x33, 0x2d, 0x48)
#define E_LINE   COL8(0x45, 0x3d, 0x62)
#define E_ACC    COL8(0x7c, 0xf2, 0x9a)   // potion green
#define E_ACC2   COL8(0xc0, 0x84, 0xff)   // violet
#define E_TXT    COL8(0xd8, 0xd2, 0xec)
#define E_DIM    COL8(0x8a, 0x82, 0xa6)
#define E_SCR    COL8(0x11, 0x0f, 0x1a)

static const u16 PCOL[NPAT] = {
    COL8(0x5f, 0xa3, 0x6e), COL8(0x5b, 0x8b, 0xbd), COL8(0x9a, 0x6c, 0xbc), COL8(0xbd, 0x6b, 0x6b),
    COL8(0xc0, 0x96, 0x4f), COL8(0x4f, 0xab, 0xa6), COL8(0xb8, 0x6a, 0x98), COL8(0x84, 0x9a, 0x55)};

enum { T_RACK, T_PIANO, T_MIXER, T_SONG, T_SYNTH, T_COUNT };
static const char* TABN[T_COUNT] = {"RACK", "PIANO", "MIXER", "SONG", "SYNTH"};
#define TAB_W 35

enum { D_NONE, D_STEPS, D_KNOB, D_NOTE_NEW, D_NOTE_MOVE, D_NOTE_LEN, D_SCROLL, D_VEL,
       D_FADER, D_PAINT, D_ERASE, D_REPEAT, D_SKIP };

int ui_splash = 1;
static int tab = T_RACK, selCh = 0, rollLow = 52, curLen = 2, saveSlot = 0, mixSel = 0, plScroll = 0;
static int frame, toastT, nameTapCh = -1, nameTapF, confirmBtn = -1, confirmF;
static char toastMsg[48];

// drag state
static int drag, dX0, dY0, dVal0, dMin, dMax, dCh, dIdx, dStep0, dKey0, dMoved, dPaint, dTrack, dRepeat, dDownF;
static u8* dTarget;

void ui_toast(const char* s) { strncpy(toastMsg, s, sizeof toastMsg - 1); toastT = 150; }

static Clip* curClip(void) { return &song.pat[tr.pat][selCh]; }
static int clampi(int v, int a, int b) { return v < a ? a : v > b ? b : v; }
static int in(int x, int y, int rx, int ry, int rw, int rh) { return x >= rx && y >= ry && x < rx + rw && y < ry + rh; }

static void noteName(int k, char* out) {
    static const char* N[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
    k &= 127;
    sprintf(out, "%s%d", N[k % 12], k / 12 % 10);   // FL convention: C5 = 60
}
static int isBlack(int k) { int p = k % 12; return p == 1 || p == 3 || p == 6 || p == 8 || p == 10; }

static void preview(int ch, int key) { seq_trigger(ch, key, 110, 4); }

static void focusRoll(void) {
    Clip* cl = &song.pat[tr.pat][selCh];
    int lo = 127, hi = 0;
    for (int i = 0; i < cl->count; i++) { if (cl->n[i].key < lo) lo = cl->n[i].key; if (cl->n[i].key > hi) hi = cl->n[i].key; }
    int mid = cl->count ? (lo + hi) / 2 : song.ch[selCh].root;
    rollLow = clampi(mid - 9, 12, 88);
}
static void openPiano(void) { tab = T_PIANO; focusRoll(); }

static void setPattern(int p) {
    tr.pat = (p + NPAT) % NPAT;
    char b[40]; sprintf(b, "Pattern %d: %s", tr.pat + 1, song.patName[tr.pat]); ui_toast(b);
}

void ui_init(void) { tr.curStep = -1; }

// ================================================================== shared widgets
static void titleBar(int y, int h, const char* s) {
    g_vgrad(0, y, SW, h, COL8(0x5a, 0x62, 0x69), COL8(0x45, 0x4c, 0x52));
    g_hline(0, y + h - 1, SW, C_BGDD);
    g_text(3, y + (h - 7) / 2, s, C_TXT);
}

static void arrowBtn(int x, int y, int w, int h, int dir) {
    g_bevel(x, y, w, h, C_BTN, 0);
    int cx = x + w / 2, cy = y + h / 2;
    for (int i = 0; i < 3; i++) g_vline(dir < 0 ? cx - 1 + i : cx + 1 - i, cy - i, i * 2 + 1, C_TXT);
}

static void textBtn(int x, int y, int w, int h, const char* s, int on) {
    g_bevel(x, y, w, h, on ? COL8(0x7a, 0x82, 0x89) : C_BTN, on);
    g_tinyc(x, y + (h - 5) / 2, w, s, on ? C_ORANGE : C_TXT);
}

static void led(int cx, int cy, int on) {
    g_circle(cx, cy, 3, C_BGDD);
    g_circle(cx, cy, 2, on ? C_GREEN : C_GREEND);
    if (on) g_pset(cx - 1, cy - 1, COL8(0xe6, 0xff, 0xc8));
}

static void lcd(int x, int y, int w, int h, const char* s, const char* label) {
    g_fill(x, y, w, h, C_LCD);
    g_rect(x, y, w, h, COL8(0x0c, 0x0e, 0x10));
    g_hline(x, y + h, w, COL8(0x60, 0x68, 0x6e));
    int ty = label ? y + 3 : y + (h - 7) / 2;
    g_text(x + (w - g_textw(s)) / 2, ty, s, C_LCDTXT);
    if (label) g_tinyc(x, y + h - 7, w, label, COL8(0x8a, 0x6a, 0x40));
}

// ================================================================== tab bar
static void drawTabs(void) {
    g_vgrad(0, 0, SW, 14, COL8(0x33, 0x38, 0x3d), COL8(0x26, 0x2a, 0x2e));
    g_bevel(1, 1, 15, 12, tr.playing ? COL8(0x4a, 0x5a, 0x40) : C_BTN, tr.playing);
    if (tr.playing) { g_fill(6, 4, 2, 6, C_ORANGE); g_fill(10, 4, 2, 6, C_ORANGE); }
    else for (int i = 0; i < 4; i++) g_vline(6 + i, 4 + i, 7 - i * 2, C_GREEN);
    g_bevel(17, 1, 15, 12, C_BTN, 0);
    g_fill(21, 4, 7, 6, tr.playing ? C_TXT : C_DIM);
    for (int i = 0; i < T_COUNT; i++) {
        int x = 34 + i * TAB_W, on = tab == i;
        if (on) g_vgrad(x, 1, TAB_W - 2, 13, COL8(0x5e, 0x66, 0x6d), COL8(0x4a, 0x51, 0x57));
        else g_fill(x, 1, TAB_W - 2, 13, COL8(0x30, 0x35, 0x39));
        g_textc(x, 4, TAB_W - 2, TABN[i], on ? C_TXT : C_DIM);
        if (on) g_hline(x, 12, TAB_W - 2, i == T_SYNTH ? E_ACC : C_ORANGE);
    }
    // PAT / SONG switch
    g_fill(212, 1, 43, 12, C_BGDD);
    g_tiny(215, 5, "PAT", tr.songMode ? C_DIM : C_ORANGE);
    g_tiny(234, 5, "SONG", tr.songMode ? C_ORANGE : C_DIM);
    g_vline(231, 3, 8, COL8(0x44, 0x4a, 0x50));
}

// ================================================================== CHANNEL RACK
#define RK_Y0 28
#define RK_RH 19
#define RK_SX 92

static void drawRack(void) {
    g_fill(0, 14, SW, SH - 14, C_BG);
    titleBar(14, 12, "Channel rack");
    arrowBtn(84, 15, 10, 10, -1);
    g_fill(95, 15, 55, 10, C_BGDD);
    g_fill(96, 16, 3, 8, PCOL[tr.pat]);
    g_tiny(101, 18, song.patName[tr.pat], C_TXT);
    arrowBtn(151, 15, 10, 10, 1);
    textBtn(166, 15, 11, 10, "-", 0);
    char b[16]; sprintf(b, "%d", song.bpm);
    g_fill(178, 15, 30, 10, C_LCD);
    g_tinyc(178, 18, 30, b, C_LCDTXT);
    textBtn(209, 15, 11, 10, "+", 0);
    g_tiny(223, 18, "SW", C_DIM);
    g_knob(240, 20, 5, song.swing * 127 / 100, 0);

    // step position LEDs
    for (int s = 0; s < NSTEP; s++)
        g_fill(RK_SX + s * 10, 26, 9, 1, (tr.playing && tr.curStep == s) ? C_ORANGE : ((s >> 2) & 1 ? C_STEPB : C_STEPA));

    for (int c = 0; c < NCH; c++) {
        int y = RK_Y0 + c * RK_RH;
        Channel* ch = &song.ch[c];
        Clip* cl = &song.pat[tr.pat][c];
        led(6, y + 9, !ch->mute);
        g_knob(17, y + 9, 5, ch->pan, 1);
        g_knob(29, y + 9, 5, ch->vol, 0);
        int sel = c == selCh;
        g_bevel(36, y + 1, 50, 16, sel ? COL8(0x6c, 0x74, 0x7b) : C_BTN, 0);
        char nm[9]; strncpy(nm, ch->name, 8); nm[8] = 0;
        g_text(40, y + 5, nm, sel ? COL8(0xff, 0xff, 0xff) : C_TXT);
        // meter sliver on the name button
        int m = meter[c] * 14 / 127;
        if (m) g_fill(83, y + 16 - m, 2, m, C_GREEN);
        g_fill(87, y + 1, 3, 16, sel ? C_GREEN : C_BGD);
        if (ch->synth) { g_hline(38, y + 14, 44, COL8(0x7c, 0xf2, 0x9a)); g_hline(38, y + 15, 44, COL8(0x3a, 0x7a, 0x4c)); }

        if (clip_isSimple(cl, ch->root)) {
            for (int s = 0; s < NSTEP; s++) {
                int on = clip_stepOn(cl, s);
                u16 face = on ? C_STEPON : ((s >> 2) & 1 ? C_STEPB : C_STEPA);
                g_bevel(RK_SX + s * 10, y + 1, 9, 16, face, 0);
                if (!on) g_fill(RK_SX + s * 10 + 2, y + 13, 5, 2, g_shade(face, -40));
            }
        } else {
            // mini piano roll preview, like FL's channel rack
            g_fill(RK_SX, y + 1, 159, 16, COL8(0x2a, 0x36, 0x30));
            g_rect(RK_SX, y + 1, 159, 16, COL8(0x1b, 0x22, 0x1e));
            for (int s = 4; s < NSTEP; s += 4) g_vline(RK_SX + s * 10 - 1, y + 2, 14, COL8(0x33, 0x42, 0x3a));
            int lo = 127, hi = 0;
            for (int i = 0; i < cl->count; i++) { if (cl->n[i].key < lo) lo = cl->n[i].key; if (cl->n[i].key > hi) hi = cl->n[i].key; }
            int rng = hi - lo; if (rng < 1) rng = 1;
            for (int i = 0; i < cl->count; i++) {
                Note* n = &cl->n[i];
                int ny = y + 14 - (n->key - lo) * 11 / rng;
                g_fill(RK_SX + n->step * 10 + 1, ny, n->len * 10 - 2, 2, C_NOTE);
            }
        }
    }
    g_fill(0, 181, SW, 11, C_BGD);
    g_tiny(3, 184, "TAP NAME TWICE: PIANO ROLL", C_DIM);
    g_tiny(152, 184, "X/Y: PATTERN  A: PLAY", C_DIM);
}

static void knobDrag(u8* target, int mn, int mx, int x, int y) {
    drag = D_KNOB; dTarget = target; dVal0 = *target; dMin = mn; dMax = mx; dX0 = x; dY0 = y;
}

static void rackDown(int x, int y) {
    if (y < 26) {
        if (in(x, y, 84, 14, 10, 12)) setPattern(tr.pat - 1);
        else if (in(x, y, 151, 14, 10, 12)) setPattern(tr.pat + 1);
        else if (in(x, y, 164, 14, 14, 12)) { song.bpm = clampi(song.bpm - 1, 40, 250); drag = D_REPEAT; dRepeat = -1; }
        else if (in(x, y, 207, 14, 14, 12)) { song.bpm = clampi(song.bpm + 1, 40, 250); drag = D_REPEAT; dRepeat = 1; }
        else if (x >= 222) knobDrag(&song.swing, 0, 100, x, y);
        return;
    }
    int c = (y - RK_Y0) / RK_RH;
    if (c < 0 || c >= NCH) return;
    Channel* ch = &song.ch[c];
    if (x < 11) { ch->mute ^= 1; drag = D_SKIP; return; }
    if (x < 23) { knobDrag(&ch->pan, 0, 127, x, y); return; }
    if (x < 35) { knobDrag(&ch->vol, 0, 127, x, y); return; }
    if (x < 90) {
        if (c == nameTapCh && frame - nameTapF < 40 && c == selCh) { openPiano(); nameTapCh = -1; }
        else { nameTapCh = c; nameTapF = frame; }
        selCh = c;
        preview(c, ch->root);
        drag = D_SKIP;
        return;
    }
    if (x >= RK_SX) {
        Clip* cl = &song.pat[tr.pat][c];
        selCh = c;
        if (!clip_isSimple(cl, ch->root)) { openPiano(); drag = D_SKIP; return; }
        int s = clampi((x - RK_SX) / 10, 0, NSTEP - 1);
        dPaint = !clip_stepOn(cl, s);
        dCh = c; drag = D_STEPS; dStep0 = -1;
    }
}

static void rackMove(int x, int y) {
    (void)y;
    if (drag != D_STEPS) return;
    int s = (x - RK_SX) / 10;
    if (x < RK_SX || s >= NSTEP || s == dStep0) return;
    dStep0 = s;
    Clip* cl = &song.pat[tr.pat][dCh];
    int on = clip_stepOn(cl, s);
    if (dPaint && !on) { clip_add(cl, s, 1, song.ch[dCh].root, 100); if (!tr.playing) preview(dCh, song.ch[dCh].root); }
    if (!dPaint && on) for (int i = cl->count - 1; i >= 0; i--) if (cl->n[i].step == s) clip_del(cl, i);
}

// ================================================================== PIANO ROLL
#define PR_GX 24
#define PR_CW 14
#define PR_GY 32
#define PR_RH 7
#define PR_ROWS 20
#define PR_LOWMIN 12
#define PR_LOWMAX 88

static void drawPiano(void) {
    Channel* ch = &song.ch[selCh];
    Clip* cl = curClip();
    g_fill(0, 14, SW, SH - 14, C_BG);
    char t[32]; sprintf(t, "Piano roll - %s", ch->name);
    titleBar(14, 12, t);
    arrowBtn(132, 15, 10, 10, -1);
    arrowBtn(143, 15, 10, 10, 1);
    g_tiny(157, 18, "LEN", C_DIM);
    static const int L[4] = {1, 2, 4, 8};
    for (int i = 0; i < 4; i++) { char b[4]; sprintf(b, "%d", L[i]); textBtn(171 + i * 13, 15, 12, 10, b, curLen == L[i]); }
    textBtn(225, 15, 29, 10, "CLEAR", 0);

    // ruler
    g_fill(0, 26, SW, 6, C_BGDD);
    for (int s = 0; s < NSTEP; s += 4) { char b[6]; sprintf(b, "1.%d", s / 4 + 1); g_tiny(PR_GX + s * PR_CW + 1, 27, b, s ? C_DIM : C_TXT); }
    if (tr.playing && tr.curStep >= 0) {
        int px = PR_GX + tr.curStep * PR_CW;
        for (int i = 0; i < 4; i++) g_hline(px + i, 27 + i, 7 - i * 2, C_ORANGE);
    }

    // grid rows + keyboard
    for (int r = 0; r < PR_ROWS; r++) {
        int k = rollLow + PR_ROWS - 1 - r, y = PR_GY + r * PR_RH, blk = isBlack(k);
        g_fill(PR_GX, y, 224, PR_RH, blk ? C_GRID2 : C_GRID1);
        if (k % 12 == 0) g_hline(PR_GX, y + PR_RH - 1, 224, COL8(0x22, 0x26, 0x29));
        // keyboard
        if (blk) {
            g_fill(0, y, 23, PR_RH, COL8(0xe4, 0xe6, 0xe8));
            g_fill(0, y, 14, PR_RH, COL8(0x1e, 0x20, 0x22));
            g_hline(0, y + PR_RH - 1, 14, COL8(0x45, 0x48, 0x4b));
        } else {
            g_vgrad(0, y, 23, PR_RH, COL8(0xf2, 0xf3, 0xf4), COL8(0xd2, 0xd5, 0xd8));
            int pc = k % 12;
            if (pc == 0 || pc == 5) g_hline(0, y + PR_RH - 1, 23, COL8(0x8a, 0x8e, 0x92));
        }
        if (k % 12 == 0) { char b[8]; noteName(k, b); g_tiny(14, y + 1, b, COL8(0x50, 0x55, 0x5a)); }
        g_vline(23, y, PR_RH, COL8(0x18, 0x1b, 0x1d));
    }
    for (int s = 0; s <= NSTEP; s++) {
        u16 c = (s % 4 == 0) ? COL8(0x50, 0x58, 0x5f) : COL8(0x2b, 0x30, 0x34);
        if (s == 0 || s == NSTEP) c = COL8(0x6a, 0x72, 0x79);
        g_vline(PR_GX + s * PR_CW - (s == NSTEP), PR_GY, PR_ROWS * PR_RH, c);
    }
    int topK = rollLow + PR_ROWS - 1;
    // ghost notes from other tonal channels
    for (int c = 0; c < NCH; c++) {
        if (c == selCh || !chan_inst(c)->tonal) continue;
        Clip* g = &song.pat[tr.pat][c];
        for (int i = 0; i < g->count; i++) {
            Note* n = &g->n[i];
            if (n->key < rollLow || n->key > topK) continue;
            int y = PR_GY + (topK - n->key) * PR_RH;
            g_fill(PR_GX + n->step * PR_CW + 1, y + 1, n->len * PR_CW - 1, PR_RH - 1, COL8(0x4c, 0x54, 0x5a));
        }
    }
    for (int i = 0; i < cl->count; i++) {
        Note* n = &cl->n[i];
        if (n->key < rollLow || n->key > topK) continue;
        int x = PR_GX + n->step * PR_CW + 1, y = PR_GY + (topK - n->key) * PR_RH, w = n->len * PR_CW - 1;
        u16 face = g_mix(COL8(0x5c, 0x9c, 0x68), C_NOTE, n->vel * 2);
        g_fill(x, y, w, PR_RH, C_NOTEB);
        g_fill(x + 1, y + 1, w - 2, PR_RH - 2, face);
        g_hline(x + 1, y + 1, w - 2, g_shade(face, 70));
        if (w >= 13) { char b[8]; noteName(n->key, b); g_tiny(x + 2, y + 1, b, COL8(0x17, 0x3a, 0x1f)); }
    }
    if (tr.playing && tr.curStep >= 0) g_vline(PR_GX + tr.curStep * PR_CW, PR_GY, PR_ROWS * PR_RH, COL8(0xb0, 0xd8, 0x9a));

    // scrollbar
    g_fill(249, PR_GY, 7, PR_ROWS * PR_RH, C_BGDD);
    int th = 30, ty = PR_GY + (PR_LOWMAX - rollLow) * (PR_ROWS * PR_RH - th) / (PR_LOWMAX - PR_LOWMIN);
    g_bevel(249, ty, 7, th, C_BTN, 0);

    // velocity lane
    g_fill(0, 173, SW, 19, C_BGDD);
    g_hline(0, 173, SW, COL8(0x50, 0x58, 0x5f));
    g_tiny(3, 177, "VEL", C_DIM);
    for (int s = 4; s < NSTEP; s += 4) g_vline(PR_GX + s * PR_CW, 175, 16, COL8(0x2f, 0x34, 0x38));
    for (int i = 0; i < cl->count; i++) {
        Note* n = &cl->n[i];
        int h = n->vel * 15 / 127, x = PR_GX + n->step * PR_CW + 2;
        g_fill(x, 190 - h, 3, h + 1, C_NOTE);
        g_fill(x - 1, 190 - h, 5, 1, COL8(0xd6, 0xff, 0xdc));
    }
}

static int prKeyAt(int y) { return rollLow + PR_ROWS - 1 - (y - PR_GY) / PR_RH; }
static int prStepAt(int x) { return clampi((x - PR_GX) / PR_CW, 0, NSTEP - 1); }

static void pianoDown(int x, int y) {
    Clip* cl = curClip();
    if (y < 26) {
        if (in(x, y, 132, 14, 10, 12)) { selCh = (selCh + NCH - 1) % NCH; focusRoll(); }
        else if (in(x, y, 143, 14, 10, 12)) { selCh = (selCh + 1) % NCH; focusRoll(); }
        else if (x >= 171 && x < 223) { static const int L[4] = {1, 2, 4, 8}; curLen = L[clampi((x - 171) / 13, 0, 3)]; }
        else if (x >= 225) { cl->count = 0; ui_toast("Cleared"); }
        drag = D_SKIP;
        return;
    }
    if (y >= 173) { drag = D_VEL; return; }
    if (y < PR_GY || y >= PR_GY + PR_ROWS * PR_RH) return;
    if (x >= 248) { drag = D_SCROLL; return; }
    int key = prKeyAt(y);
    if (x < PR_GX) { preview(selCh, key); drag = D_SKIP; return; }
    int s = prStepAt(x);
    int idx = clip_find(cl, s, key);
    if (idx >= 0) {
        Note* n = &cl->n[idx];
        int endx = PR_GX + (n->step + n->len) * PR_CW;
        dIdx = idx; dX0 = x; dY0 = y; dStep0 = n->step; dKey0 = n->key; dMoved = 0;
        drag = (x >= endx - 4 && n->len > 1) ? D_NOTE_LEN : D_NOTE_MOVE;
        if (drag == D_NOTE_LEN) dMoved = 1;
        return;
    }
    idx = clip_add(cl, s, curLen, key, 100);
    if (idx >= 0) { dIdx = idx; drag = D_NOTE_NEW; dStep0 = s; preview(selCh, key); }
}

static void pianoMove(int x, int y) {
    Clip* cl = curClip();
    if (drag == D_SCROLL) {
        rollLow = clampi(PR_LOWMAX - (y - PR_GY - 15) * (PR_LOWMAX - PR_LOWMIN) / (PR_ROWS * PR_RH - 30), PR_LOWMIN, PR_LOWMAX);
        return;
    }
    if (drag == D_VEL) {
        if (x < PR_GX) return;
        int s = prStepAt(x), v = clampi((190 - y) * 127 / 15, 1, 127);
        for (int i = 0; i < cl->count; i++) if (cl->n[i].step == s) cl->n[i].vel = v;
        return;
    }
    if (dIdx >= cl->count) { drag = D_SKIP; return; }
    Note* n = &cl->n[dIdx];
    if (drag == D_NOTE_NEW || drag == D_NOTE_LEN) {
        int e = prStepAt(x);
        int len = clampi(e - n->step + 1, 1, NSTEP - n->step);
        if (drag == D_NOTE_NEW && len == n->len) return;
        n->len = len;
        if (drag == D_NOTE_NEW) curLen = len;
        return;
    }
    if (drag == D_NOTE_MOVE) {
        int ds = (x - dX0 + (x > dX0 ? PR_CW / 2 : -PR_CW / 2)) / PR_CW;
        int dk = (dY0 - y + (y < dY0 ? PR_RH / 2 : -PR_RH / 2)) / PR_RH;
        if (!dMoved && ds == 0 && dk == 0) return;
        int ns = clampi(dStep0 + ds, 0, NSTEP - n->len), nk = clampi(dKey0 + dk, 0, 119);
        if (ns != n->step || nk != n->key) {
            dMoved = 1;
            if (nk != n->key) preview(selCh, nk);
            n->step = ns; n->key = nk;
        }
    }
}

static void pianoUp(void) {
    if (drag == D_NOTE_MOVE && !dMoved) clip_del(curClip(), dIdx);
}

// ================================================================== MIXER
#define MX_Y 63
#define MX_H 108

static void drawMixer(void) {
    g_fill(0, 14, SW, SH - 14, COL8(0x33, 0x39, 0x3e));
    char t[32];
    if (mixSel == 0) strcpy(t, "Mixer - Master"); else sprintf(t, "Mixer - Insert %d", mixSel);
    titleBar(14, 12, t);
    for (int i = 0; i <= NCH; i++) {
        int sx = 2 + i * 28, master = i == 0;
        Channel* ch = master ? 0 : &song.ch[i - 1];
        u16 bg = master ? COL8(0x3d, 0x47, 0x52) : C_PANEL;
        if (mixSel == i) bg = g_shade(bg, 30);
        g_fill(sx, 27, 27, 165, bg);
        g_vline(sx + 26, 27, 165, COL8(0x2a, 0x2f, 0x33));
        g_vline(sx, 27, 165, g_shade(bg, 25));
        char nm[8];
        if (master) strcpy(nm, "MASTER"); else { strncpy(nm, ch->name, 6); nm[6] = 0; }
        g_tinyc(sx, 30, 27, nm, mixSel == i ? COL8(0xff, 0xff, 0xff) : C_TXT);
        g_knob(sx + 13, 44, 6, master ? 64 : ch->pan, 1);
        led(sx + 13, 57, master ? 1 : !ch->mute);
        // meters
        int lvl = meter[master ? NCH : i - 1] * MX_H / 127;
        g_fill(sx + 3, MX_Y, 9, MX_H, COL8(0x1a, 0x1d, 0x20));
        for (int yy = 0; yy < MX_H; yy += 3) {
            int on = yy < lvl;
            int t2 = yy * 256 / MX_H;
            u16 c = t2 < 150 ? COL8(0x7c, 0xd6, 0x4a) : t2 < 215 ? COL8(0xe8, 0xd8, 0x4a) : COL8(0xf0, 0x5a, 0x3c);
            if (!on) c = g_mix(COL8(0x1a, 0x1d, 0x20), c, 40);
            g_fill(sx + 4, MX_Y + MX_H - 2 - yy, 3, 2, c);
            int l2 = lvl * 9 / 10;
            u16 c2 = yy < l2 ? c : g_mix(COL8(0x1a, 0x1d, 0x20), c, 40);
            if (on && yy >= l2) c2 = g_mix(COL8(0x1a, 0x1d, 0x20), c, 40);
            g_fill(sx + 8, MX_Y + MX_H - 2 - yy, 3, 2, c2);
        }
        // fader
        int vol = master ? song.master : ch->vol;
        g_fill(sx + 18, MX_Y, 2, MX_H, COL8(0x18, 0x1b, 0x1e));
        for (int k = 0; k <= 4; k++) g_hline(sx + 15, MX_Y + k * (MX_H - 1) / 4, 2, C_DIM);
        int fy = MX_Y + MX_H - 4 - vol * (MX_H - 7) / 127;
        g_bevel(sx + 13, fy, 12, 8, COL8(0x9c, 0xa3, 0xaa), 0);
        g_hline(sx + 14, fy + 3, 10, COL8(0x30, 0x34, 0x38));
        char b[8]; sprintf(b, "%d", vol * 100 / 127);
        g_tinyc(sx, 176, 27, b, C_DIM);
        if (master) strcpy(b, "M"); else sprintf(b, "%d", i);
        g_fill(sx + 8, 183, 11, 8, C_BGDD);
        g_tinyc(sx + 8, 184, 11, b, mixSel == i ? C_ORANGE : C_DIM);
    }
}

static void mixerDown(int x, int y) {
    if (y < 27) return;
    int i = clampi((x - 2) / 28, 0, NCH);
    mixSel = i;
    if (i > 0) selCh = i - 1;
    if (y < 52) { if (i > 0) knobDrag(&song.ch[i - 1].pan, 0, 127, x, y); else drag = D_SKIP; return; }
    if (y < 61) { if (i > 0) song.ch[i - 1].mute ^= 1; drag = D_SKIP; return; }
    drag = D_FADER; dCh = i;
}

static void mixerMove(int x, int y) {
    (void)x;
    if (drag != D_FADER) return;
    int v = clampi((MX_Y + MX_H - y) * 127 / (MX_H - 7), 0, 127);
    if (dCh == 0) song.master = v; else song.ch[dCh - 1].vol = v;
}

// ================================================================== SONG (playlist editor)
#define SG_TY 49
#define SG_TH 17
#define SG_GX 30
#define SG_BW 14

static void drawSong(void) {
    g_fill(0, 14, SW, SH - 14, C_BG);
    titleBar(14, 12, "Playlist - Arrangement");
    char b[24];
    arrowBtn(198, 15, 10, 10, -1);
    sprintf(b, "%d-%d", plScroll + 1, plScroll + 16);
    g_fill(209, 15, 33, 10, C_BGDD);
    g_tinyc(209, 18, 33, b, C_TXT);
    arrowBtn(243, 15, 10, 10, 1);
    // pattern picker
    for (int p = 0; p < NPAT; p++) {
        int x = 2 + p * 31, on = tr.pat == p;
        g_fill(x, 27, 30, 12, on ? g_shade(PCOL[p], 40) : g_shade(PCOL[p], -70));
        g_fill(x, 27, 30, 3, PCOL[p]);
        if (on) g_rect(x, 27, 30, 12, COL8(0xff, 0xff, 0xff));
        char nm[8]; strncpy(nm, song.patName[p], 6); nm[6] = 0;
        g_tinyc(x, 31, 30, nm, on ? C_DARKTXT : C_TXT);
    }
    // ruler
    int len = song_length();
    g_fill(0, 41, SW, 8, C_BGDD);
    for (int b2 = 0; b2 < 16; b2++) {
        int bar = plScroll + b2, x = SG_GX + b2 * SG_BW;
        sprintf(b, "%d", bar + 1);
        g_tiny(x + 1, 42, b, bar < len ? C_TXT : C_DIM);
        if (bar < len) g_hline(x, 47, SG_BW, COL8(0x8a, 0x60, 0x30));
    }
    int pb = tr.playing && tr.songMode ? tr.curBar : tr.startBar;
    if (pb >= plScroll && pb < plScroll + 16) {
        int px = SG_GX + (pb - plScroll) * SG_BW + (tr.playing && tr.songMode ? tr.curStep * SG_BW / NSTEP : 0);
        for (int i = 0; i < 4; i++) g_hline(px - 3 + i, 42 + i, 7 - i * 2, C_ORANGE);
    }
    // tracks
    for (int t = 0; t < NTRK; t++) {
        int y = SG_TY + t * SG_TH;
        g_fill(0, y, SG_GX - 1, SG_TH - 1, C_PANEL);
        sprintf(b, "TRK %d", t + 1);
        g_tiny(3, y + 6, b, C_TXT);
        for (int b2 = 0; b2 < 16; b2++) {
            int x = SG_GX + b2 * SG_BW, bar = plScroll + b2;
            g_fill(x, y, SG_BW, SG_TH - 1, ((bar >> 2) & 1) ? C_GRID2 : C_GRID1);
            g_vline(x, y, SG_TH - 1, (bar % 4 == 0) ? COL8(0x55, 0x5d, 0x64) : COL8(0x2c, 0x31, 0x35));
            int p = song.pl[t][bar];
            if (p < 0) continue;
            g_fill(x + 1, y + 1, SG_BW - 1, SG_TH - 3, g_shade(PCOL[p], -60));
            g_fill(x + 1, y + 1, SG_BW - 1, 4, PCOL[p]);
            for (int c = 0; c < NCH; c++) {
                Clip* cl = &song.pat[p][c];
                for (int i = 0; i < cl->count; i++)
                    g_pset(x + 1 + cl->n[i].step * (SG_BW - 2) / NSTEP, y + 6 + c, g_shade(PCOL[p], 60));
            }
        }
    }
    if (tr.playing && tr.songMode && tr.curBar >= plScroll && tr.curBar < plScroll + 16) {
        int px = SG_GX + (tr.curBar - plScroll) * SG_BW + tr.curStep * SG_BW / NSTEP;
        g_vline(px, SG_TY, NTRK * SG_TH - 1, COL8(0xc8, 0xf0, 0xb0));
    }
    // file panel
    g_fill(0, 152, SW, 40, C_BGD);
    g_hline(0, 152, SW, COL8(0x55, 0x5d, 0x64));
    g_tiny(3, 160, "SLOT", C_DIM);
    for (int i = 0; i < NSLOT; i++) { sprintf(b, "%d", i + 1); textBtn(21 + i * 15, 156, 13, 12, b, saveSlot == i); }
    textBtn(85, 156, 38, 12, confirmBtn == 0 && frame - confirmF < 90 ? "SURE?" : "SAVE", 0);
    textBtn(126, 156, 38, 12, confirmBtn == 1 && frame - confirmF < 90 ? "SURE?" : "LOAD", 0);
    textBtn(167, 156, 38, 12, confirmBtn == 2 && frame - confirmF < 90 ? "SURE?" : "NEW", 0);
    textBtn(208, 156, 45, 12, confirmBtn == 3 && frame - confirmF < 90 ? "SURE?" : "DEMO", 0);
    sprintf(b, "%d bars", len);
    g_text(3, 175, song.title, C_TXT);
    g_text(130, 175, b, C_DIM);
    g_tiny(200, 177, plat_has_storage() ? "SD READY" : "NO SD CARD", plat_has_storage() ? C_GREEN : COL8(0xd0, 0x70, 0x60));
}

static void doFile(int which) {
    static Song tmp;
    if (confirmBtn != which || frame - confirmF >= 90) { confirmBtn = which; confirmF = frame; return; }
    confirmBtn = -1;
    char b[40];
    if (which == 0) {
        if (plat_save(saveSlot, &song, sizeof song) == 0) sprintf(b, "Saved to slot %d", saveSlot + 1);
        else strcpy(b, "Save failed (no SD?)");
        ui_toast(b);
    } else if (which == 1) {
        if (plat_load(saveSlot, &tmp, sizeof tmp) == 0 && !memcmp(tmp.magic, "FLDS", 4) && tmp.version == SONG_VERSION) {
            seq_stop(); song = tmp; synth_sync_all(); sprintf(b, "Loaded slot %d", saveSlot + 1);
        } else sprintf(b, "Slot %d is empty", saveSlot + 1);
        ui_toast(b);
    } else if (which == 2) { seq_stop(); song_new(); tr.songMode = 0; ui_toast("New project"); }
    else { seq_stop(); song_demo(); ui_toast("Demo loaded"); }
}

static void songDown(int x, int y) {
    if (y < 26) {
        if (in(x, y, 198, 14, 10, 12)) plScroll = 0;
        else if (in(x, y, 243, 14, 10, 12)) plScroll = 16;
        drag = D_SKIP; return;
    }
    if (y < 40) { tr.pat = clampi((x - 2) / 31, 0, NPAT - 1); drag = D_SKIP; return; }
    if (y < SG_TY) {
        if (x >= SG_GX) {
            tr.startBar = clampi(plScroll + (x - SG_GX) / SG_BW, 0, NBAR - 1);
            if (tr.playing && tr.songMode) { tr.bar = tr.startBar; tr.step = 0; }
        }
        drag = D_SKIP; return;
    }
    if (y < SG_TY + NTRK * SG_TH) {
        if (x < SG_GX) { drag = D_SKIP; return; }
        int t = (y - SG_TY) / SG_TH, bar = clampi(plScroll + (x - SG_GX) / SG_BW, 0, NBAR - 1);
        dTrack = t;
        if (song.pl[t][bar] >= 0) { song.pl[t][bar] = -1; drag = D_ERASE; }
        else { song.pl[t][bar] = tr.pat; drag = D_PAINT; }
        return;
    }
    if (in(x, y, 21, 154, 60, 16)) { saveSlot = clampi((x - 21) / 15, 0, NSLOT - 1); drag = D_SKIP; return; }
    if (y >= 154 && y < 170) {
        if (x >= 85 && x < 123) doFile(0);
        else if (x >= 126 && x < 164) doFile(1);
        else if (x >= 167 && x < 205) doFile(2);
        else if (x >= 208) doFile(3);
    }
    drag = D_SKIP;
}

static void songMove(int x, int y) {
    (void)y;
    if (drag != D_PAINT && drag != D_ERASE) return;
    if (x < SG_GX) return;
    int bar = clampi(plScroll + (x - SG_GX) / SG_BW, 0, NBAR - 1);
    song.pl[dTrack][bar] = drag == D_PAINT ? tr.pat : -1;
}

// ================================================================== TOP SCREEN
static void drawTop(void) {
    g_fill(0, 0, SW, SH, C_BG);
    // menu bar
    g_fill(0, 0, SW, 9, COL8(0x2c, 0x31, 0x35));
    g_tiny(3, 2, "FILE EDIT ADD PATTERNS VIEW OPTIONS TOOLS HELP", COL8(0xa8, 0xae, 0xb4));
    g_tiny(SW - 3 - g_tinyw("FL DS"), 2, "FL DS", C_ORANGE);
    // toolbar
    g_vgrad(0, 9, SW, 26, COL8(0x58, 0x60, 0x67), COL8(0x40, 0x47, 0x4d));
    g_hline(0, 34, SW, C_BGDD);
    g_logo(3, 12, 1);
    // PAT/SONG
    g_fill(27, 12, 25, 20, C_BGDD);
    g_circle(31, 17, 2, tr.songMode ? C_GREEND : C_GREEN);
    g_tiny(35, 15, "PAT", tr.songMode ? C_DIM : C_ORANGE);
    g_circle(31, 26, 2, tr.songMode ? C_GREEN : C_GREEND);
    g_tiny(35, 24, "SONG", tr.songMode ? C_ORANGE : C_DIM);
    // transport
    g_bevel(55, 12, 20, 20, tr.playing ? COL8(0x50, 0x5c, 0x48) : C_BTN, tr.playing);
    if (tr.playing) { g_fill(61, 17, 3, 10, C_ORANGE); g_fill(66, 17, 3, 10, C_ORANGE); }
    else for (int i = 0; i < 6; i++) g_vline(61 + i, 16 + i, 12 - i * 2, C_GREEN);
    g_bevel(77, 12, 20, 20, C_BTN, 0);
    g_fill(82, 17, 10, 10, tr.playing ? C_TXT : C_DIM);
    g_bevel(99, 12, 20, 20, C_BTN, 0);
    g_circle(109, 22, 4, COL8(0x9a, 0x4a, 0x44));
    // tempo + time
    char b[40];
    sprintf(b, "%d.000", song.bpm);
    lcd(123, 12, 48, 20, b, "TEMPO");
    int bar = tr.curStep >= 0 && tr.playing ? (tr.songMode ? tr.curBar : 0) : (tr.songMode ? tr.startBar : 0);
    int st = tr.playing && tr.curStep >= 0 ? tr.curStep : 0;
    sprintf(b, "%d:%02d:00", bar + 1, st + 1);
    lcd(174, 12, 48, 20, b, "B:S:T");
    // pattern box
    g_fill(225, 12, 29, 20, C_BGDD);
    g_fill(226, 13, 27, 4, PCOL[tr.pat]);
    char pn[8]; strncpy(pn, song.patName[tr.pat], 6); pn[6] = 0;
    g_tinyc(225, 19, 29, pn, C_TXT);
    sprintf(b, "P%d", tr.pat + 1);
    g_tinyc(225, 25, 29, b, C_DIM);

    // playlist window
    int len = song_length();
    int topScroll = 0;
    int pbar = tr.playing && tr.songMode ? tr.curBar : tr.startBar;
    if (pbar >= 16) topScroll = 16;
    g_vgrad(0, 36, SW, 10, COL8(0x5a, 0x62, 0x69), COL8(0x46, 0x4d, 0x53));
    g_tiny(3, 38, "PLAYLIST - ARRANGEMENT >", C_TXT);
    g_tiny(3 + g_tinyw("PLAYLIST - ARRANGEMENT >") + 5, 38, song.patName[tr.pat], C_ORANGE);
    g_tiny(SW - 3 - g_tinyw(tr.songMode ? "SONG MODE" : "PATTERN MODE"), 38, tr.songMode ? "SONG MODE" : "PATTERN MODE", C_DIM);
    g_fill(0, 46, SW, 8, C_BGDD);
    for (int i = 0; i < 16; i++) {
        int x = 36 + i * 13, br = topScroll + i;
        sprintf(b, "%d", br + 1);
        g_tiny(x + 1, 47, b, br < len ? C_TXT : C_DIM);
        if (br < len) g_hline(x, 52, 13, COL8(0x8a, 0x60, 0x30));
    }
    for (int t = 0; t < NTRK; t++) {
        int y = 54 + t * 20;
        g_vgrad(0, y, 35, 19, C_PANEL, g_shade(C_PANEL, -20));
        sprintf(b, "TRACK %d", t + 1);
        g_tiny(3, y + 4, b, C_TXT);
        g_circle(30, y + 13, 2, C_GREEN);
        g_hline(0, y + 19, SW, C_BGDD);
        for (int i = 0; i < 16; i++) {
            int x = 36 + i * 13, br = topScroll + i;
            g_fill(x, y, 13, 19, ((br >> 2) & 1) ? C_GRID2 : C_GRID1);
            g_vline(x, y, 19, (br % 4 == 0) ? COL8(0x55, 0x5d, 0x64) : COL8(0x2c, 0x31, 0x35));
        }
        // clips (merge consecutive bars of the same pattern)
        for (int i = 0; i < 16;) {
            int br = topScroll + i, p = song.pl[t][br];
            if (p < 0) { i++; continue; }
            int run = 1;
            while (i + run < 16 && song.pl[t][br + run] == p) run++;
            int x = 36 + i * 13, w = run * 13;
            u16 pc = PCOL[p];
            g_fill(x + 1, y + 1, w - 1, 18, g_shade(pc, -55));
            g_fill(x + 1, y + 1, w - 1, 6, pc);
            g_rect(x, y, w + 1, 20, g_shade(pc, -120));
            char nm[16]; strncpy(nm, song.patName[p], 15); nm[15] = 0;
            int maxc = (w - 3) / 4; if (maxc < (int)strlen(nm)) nm[maxc > 0 ? maxc : 0] = 0;
            g_tiny(x + 2, y + 2, nm, C_DARKTXT);
            for (int r = 0; r < run; r++)
                for (int c = 0; c < NCH; c++) {
                    Clip* cl = &song.pat[p][c];
                    for (int k = 0; k < cl->count; k++) {
                        int nx = x + 1 + r * 13 + cl->n[k].step * 12 / NSTEP;
                        int nw = cl->n[k].len * 12 / NSTEP; if (nw < 1) nw = 1;
                        g_hline(nx, y + 8 + c * 10 / NCH, nw, g_shade(pc, 80));
                    }
                }
            i += run;
        }
    }
    g_fill(244, 54, 12, 120, C_BGD);
    g_bevel(245, 56 + (topScroll ? 58 : 0), 10, 58, C_BTN, 0);
    if ((tr.songMode && (tr.playing || tr.startBar >= 0))) {
        int px = 36 + (pbar - topScroll) * 13 + (tr.playing ? tr.curStep * 13 / NSTEP : 0);
        if (px >= 36 && px < 244) {
            for (int i = 0; i < 4; i++) g_hline(px - 3 + i, 47 + i, 7 - i * 2, C_ORANGE);
            g_vline(px, 54, 120, COL8(0xd0, 0xf4, 0xbc));
        }
    }

    // hint bar + oscilloscope
    g_fill(0, 175, SW, 17, C_BGD);
    g_hline(0, 175, SW, COL8(0x55, 0x5d, 0x64));
    const char* hint;
    if (toastT > 0) hint = toastMsg;
    else if (tab == T_RACK) hint = "Tap steps to make a beat";
    else if (tab == T_PIANO) hint = "Tap to draw, drag to move";
    else if (tab == T_MIXER) hint = "Drag faders and pan knobs";
    else if (tab == T_SONG) hint = "Paint patterns into song";
    else hint = song.ch[selCh].synth ? "Elixir: twist knobs, let go" : "Load Elixir on a channel";
    g_text(4, 180, hint, toastT > 0 ? C_ORANGE : C_TXT);
    g_fill(198, 178, 55, 12, COL8(0x12, 0x15, 0x17));
    int A = meter[NCH] * 5 / 127, py = 184;
    for (int i = 0; i < 53; i++) {
        int v = isin64(i * 6 + frame * 5) * A / 127 + isin64(i * 17 + frame * 11) * A / 3 / 127;
        int ny = 184 + v;
        if (i) g_line(198 + i, py, 199 + i, ny, COL8(0x9a, 0xf0, 0x7a));
        py = ny;
    }
}

// ================================================================== ELIXIR (wavetable synth plugin)

enum { CK_KNOB, CK_CYCLE, CK_RADIO, CK_TOGGLE };
typedef struct { u8 page, kind, x, y, w, h, off, mn, mx; const char* label; } Ctl;
#define PO(f) offsetof(Patch, f)
static const Ctl CTL[] = {
    // OSC page: oscillator A / B knob rows
    {0, CK_KNOB, 16, 89, 0, 0, PO(aPos), 0, 127, "POS"},   {0, CK_KNOB, 40, 89, 0, 0, PO(aLevel), 0, 127, "LVL"},
    {0, CK_KNOB, 64, 89, 0, 0, PO(aUni), 1, 5, "UNI"},     {0, CK_KNOB, 88, 89, 0, 0, PO(aDet), 0, 4, "DET"},
    {0, CK_KNOB, 112, 89, 0, 0, PO(aSemi), 0, 48, "SEMI"},
    {0, CK_KNOB, 143, 89, 0, 0, PO(bPos), 0, 127, "POS"},  {0, CK_KNOB, 167, 89, 0, 0, PO(bLevel), 0, 127, "LVL"},
    {0, CK_KNOB, 191, 89, 0, 0, PO(bUni), 1, 5, "UNI"},    {0, CK_KNOB, 215, 89, 0, 0, PO(bDet), 0, 4, "DET"},
    {0, CK_KNOB, 239, 89, 0, 0, PO(bSemi), 0, 48, "SEMI"},
    {0, CK_CYCLE, 40, 30, 85, 8, PO(aTable), 0, NWT - 1, 0},
    {0, CK_CYCLE, 167, 30, 85, 8, PO(bTable), 0, NWT - 1, 0},
    {0, CK_TOGGLE, 131, 30, 9, 8, PO(bOn), 0, 1, 0},
    {0, CK_KNOB, 25, 141, 0, 0, PO(sub), 0, 127, "LVL"},   {0, CK_KNOB, 73, 141, 0, 0, PO(noise), 0, 127, "LVL"},
    {0, CK_RADIO, 172, 114, 16, 9, PO(fType), 0, 0, "LP"}, {0, CK_RADIO, 190, 114, 16, 9, PO(fType), 1, 1, "BP"},
    {0, CK_RADIO, 208, 114, 16, 9, PO(fType), 2, 2, "HP"},
    {0, CK_KNOB, 118, 172, 0, 0, PO(cutoff), 0, 127, "CUTOFF"}, {0, CK_KNOB, 156, 172, 0, 0, PO(res), 0, 127, "RES"},
    {0, CK_KNOB, 194, 172, 0, 0, PO(fEnv), 0, 127, "ENV"},      {0, CK_KNOB, 232, 172, 0, 0, PO(drive), 0, 127, "DRIVE"},
    // MOD page
    {1, CK_KNOB, 24, 89, 0, 0, PO(atk), 0, 127, "ATK"},  {1, CK_KNOB, 64, 89, 0, 0, PO(dec), 0, 127, "DEC"},
    {1, CK_KNOB, 104, 89, 0, 0, PO(sus), 0, 127, "SUS"},
    {1, CK_KNOB, 151, 89, 0, 0, PO(e2Atk), 0, 127, "ATK"}, {1, CK_KNOB, 191, 89, 0, 0, PO(e2Dec), 0, 127, "DEC"},
    {1, CK_KNOB, 231, 89, 0, 0, PO(fEnv), 0, 127, "AMT"},
    {1, CK_RADIO, 58, 114, 18, 9, PO(lfoShape), 0, 0, "SIN"}, {1, CK_RADIO, 78, 114, 18, 9, PO(lfoShape), 1, 1, "TRI"},
    {1, CK_RADIO, 98, 114, 18, 9, PO(lfoShape), 2, 2, "SAW"}, {1, CK_RADIO, 118, 114, 18, 9, PO(lfoShape), 3, 3, "SQR"},
    {1, CK_KNOB, 22, 172, 0, 0, PO(lfoRate), 0, 7, "RATE"}, {1, CK_KNOB, 60, 172, 0, 0, PO(lfoAmt), 0, 127, "AMT"},
    {1, CK_CYCLE, 92, 167, 92, 11, PO(lfoDest), 0, 3, 0},
    {1, CK_KNOB, 221, 134, 0, 0, PO(vol), 0, 127, "VOLUME"},
};
#define NCTL ((int)(sizeof CTL / sizeof CTL[0]))
static int synPage, synCtl = -1;
static Patch synBefore;
static const char* LFODEST[4] = {"WT POS A", "WT POS B", "CUTOFF", "PITCH"};

static u8* ctlField(const Ctl* c) { return (u8*)&song.patch[selCh] + c->off; }

static void ctlValue(const Ctl* c, char* b) {
    int v = *ctlField(c);
    if (c->off == PO(aSemi) || c->off == PO(bSemi)) sprintf(b, "%+d", v - 24);
    else if (c->off == PO(aUni) || c->off == PO(bUni)) sprintf(b, "%dV", v);
    else if (c->off == PO(cutoff)) { int hz = (int)(40.f * exp2f(v / 127.f * 8.6f)); if (hz >= 1000) sprintf(b, "%d.%dK", hz / 1000, hz % 1000 / 100); else sprintf(b, "%d", hz); }
    else if (c->off == PO(fEnv)) sprintf(b, "%+d", (v - 64) * 100 / 64);
    else if (c->off == PO(lfoRate)) { static const u8 R[8] = {1, 2, 3, 4, 6, 8, 12, 16}; sprintf(b, "%dHZ", R[v & 7] * 2); }
    else sprintf(b, "%d", c->mx == 127 ? v * 100 / 127 : v);
}

static void synthKnob(int cx, int cy, int v, int mn, int mx, int hot) {
    int val = (v - mn) * 127 / (mx - mn ? mx - mn : 1);
    // value arc
    int a1 = -24 + val * 48 / 127;
    for (int a = -24; a <= 24; a++) {
        int px = cx + isin64(a) * 9 / 127, py = cy - isin64(a + 16) * 9 / 127;
        g_pset(px, py, a <= a1 ? (hot ? COL8(0xff, 0xff, 0xff) : E_ACC) : E_LINE);
        g_pset(px, py + 1, a <= a1 ? g_shade(E_ACC, -80) : E_BG);
    }
    g_circle(cx, cy, 6, COL8(0x0e, 0x0c, 0x14));
    g_circle(cx, cy, 5, COL8(0x4a, 0x43, 0x63));
    g_circle(cx, cy - 1, 4, COL8(0x5a, 0x52, 0x78));
    g_line(cx, cy, cx + isin64(a1) * 5 / 127, cy - isin64(a1 + 16) * 5 / 127, E_TXT);
}

static void ePanel(int x, int y, int w, int h, const char* title) {
    g_fill(x, y, w, h, E_PANEL);
    g_rect(x, y, w, h, E_LINE);
    g_fill(x + 1, y + 1, w - 2, 9, E_PANEL2);
    if (title) g_tiny(x + 4, y + 3, title, E_DIM);
}

static void flask(int x, int y, int s) {   // Elixir logo: a little potion flask
    g_fill(x + 3 * s, y, 3 * s, s, E_TXT);
    g_fill(x + 3 * s, y + s, 3 * s, 3 * s, COL8(0x9a, 0x90, 0xc0));
    for (int j = 0; j < 5 * s; j++) {
        int w = 3 * s + j * 6 * s / (5 * s);
        u16 c = j < s ? COL8(0x9a, 0x90, 0xc0) : g_mix(E_ACC, COL8(0x2a, 0x9a, 0x5a), j * 256 / (5 * s));
        g_hline(x + (9 * s - w) / 2, y + 4 * s + j, w, c);
    }
    g_pset(x + 3 * s, y + 6 * s, COL8(0xff, 0xff, 0xff));
    g_pset(x + 5 * s, y + 7 * s, COL8(0xff, 0xff, 0xff));
}

static void wtDisplay(int x, int y, int w, int h, int table, int pos, int on) {
    g_fill(x, y, w, h, E_SCR);
    g_rect(x, y, w, h, COL8(0x0a, 0x09, 0x10));
    int ww = w - 36, amp = h / 5, base = y + h - amp - 4;
    const s16 (*T)[256] = WAVETABLES[table % NWT];
    int fpos = pos * 15 * 256 / 127, cur = fpos >> 8;
    for (int f = 0; f < 16; f++) {
        int ox = x + 4 + f * 2, oy = base - f * (h - 2 * amp - 8) / 15;
        u16 c = on ? (f == cur ? E_ACC : g_mix(E_SCR, E_ACC2, 70 + f * 4)) : g_mix(E_SCR, E_DIM, 60);
        int py = 0;
        for (int i = 0; i <= 40; i++) {
            int yy = oy - T[f][(i * 255) / 40] * amp / 32767;
            if (i) g_line(ox + (i - 1) * ww / 40, py, ox + i * ww / 40, yy, c);
            py = yy;
        }
    }
    if (!on) return;
    // redraw the exact (interpolated) frame on top, bright and thick
    int f0 = cur, f1 = f0 < 15 ? f0 + 1 : 15, fr = fpos & 255, py = 0;
    int ox = x + 4 + fpos * 2 / 256, oy = base - fpos * (h - 2 * amp - 8) / (15 * 256);
    for (int i = 0; i <= 40; i++) {
        int j = (i * 255) / 40;
        int v = T[f0][j] + (((T[f1][j] - T[f0][j]) * fr) >> 8);
        int yy = oy - v * amp / 32767;
        if (i) {
            g_line(ox + (i - 1) * ww / 40, py, ox + i * ww / 40, yy, COL8(0xe8, 0xff, 0xee));
            g_line(ox + (i - 1) * ww / 40, py + 1, ox + i * ww / 40, yy + 1, E_ACC);
        }
        py = yy;
    }
}

static void filterGraph(int x, int y, int w, int h, const Patch* P) {
    g_fill(x, y, w, h, E_SCR);
    for (int i = 1; i < 4; i++) g_vline(x + i * w / 4, y + 1, h - 2, COL8(0x22, 0x1e, 0x30));
    float fc = 40.f * exp2f(P->cutoff / 127.f * 8.6f), k = 2.f - 1.96f * (P->res / 127.f);
    int py = 0;
    for (int i = 0; i < w; i++) {
        float f = 20.f * exp2f(i * 9.6f / w), wv = f / fc;
        float den = sqrtf((1 - wv * wv) * (1 - wv * wv) + (wv * k) * (wv * k));
        float m = P->fType == 0 ? 1.f / den : P->fType == 1 ? wv * k / den : wv * wv / den;
        float db = 20.f * log10f(m + 1e-6f);
        int yy = y + h / 3 - (int)(db * (h / 3) / 18.f);
        if (yy < y + 1) yy = y + 1;
        if (yy > y + h - 2) yy = y + h - 2;
        g_vline(x + i, yy, y + h - 1 - yy, g_mix(E_SCR, E_ACC, 60));
        if (i) g_line(x + i - 1, py, x + i, yy, E_ACC);
        py = yy;
    }
}

static void envGraph(int x, int y, int w, int h, int atk, int dec, int sus, u16 c) {
    g_fill(x, y, w, h, E_SCR);
    int ax = x + 2 + atk * (w / 3) / 127, dx = ax + 2 + dec * (w / 3) / 127, sx = x + w - 14;
    int top = y + 3, bot = y + h - 3, sy = bot - sus * (bot - top) / 127;
    g_line(x + 2, bot, ax, top, c);
    int py = top;
    for (int i = 1; i <= 12; i++) {
        float u = 1.f - i / 12.f;
        int yy = sy - (int)((sy - top) * u * u * u);
        g_line(ax + (i - 1) * (dx - ax) / 12, py, ax + i * (dx - ax) / 12, yy, c);
        py = yy;
    }
    g_line(dx, sy, sx, sy, c);
    g_line(sx, sy, x + w - 3, bot, g_mix(E_SCR, c, 110));
    g_circle(ax, top, 1, COL8(0xff, 0xff, 0xff));
    g_circle(dx, sy, 1, COL8(0xff, 0xff, 0xff));
}

static void lfoGraph(int x, int y, int w, int h, const Patch* P) {
    g_fill(x, y, w, h, E_SCR);
    g_hline(x + 1, y + h / 2, w - 2, COL8(0x22, 0x1e, 0x30));
    int py = 0;
    for (int i = 0; i < w - 4; i++) {
        u32 ph = (u32)((u64)i * 2 * 0xFFFFFFFFu / (w - 4));
        int v;
        switch (P->lfoShape & 3) {
        case 0: v = isin64(ph >> 26) * 258; break;
        case 1: { int t = (int)(ph >> 16); v = -(t < 32768 ? t * 2 - 32768 : (65535 - t) * 2 - 32768); break; }
        case 2: v = 32767 - (int)(ph >> 16); break;
        default: v = (ph >> 31) ? -32767 : 32767;
        }
        int yy = y + h / 2 - v * (h / 2 - 3) / 32767;
        if (i) g_line(x + 1 + i, py, x + 2 + i, yy, E_ACC2);
        py = yy;
    }
    // moving dot
    int t = (frame * (1 + P->lfoRate)) % (w - 4);
    (void)t;
}

static void drawSynthEmpty(void) {
    g_vgrad(0, 14, SW, SH - 14, E_PANEL, E_BG);
    flask(110, 24, 4);
    g_textc(0, 74, SW, "Elixir", E_ACC);
    g_tinyc(0, 85, SW, "WAVETABLE SYNTH", E_DIM);
    char b[40];
    sprintf(b, "LOAD ON '%s' WITH A PRESET:", song.ch[selCh].name);
    g_tinyc(0, 100, SW, b, E_TXT);
    for (int i = 0; i < NPRESET; i++) {
        int x = 8 + (i % 3) * 81, y = 110 + (i / 3) * 18;
        g_fill(x, y, 78, 15, E_PANEL2);
        g_rect(x, y, 78, 15, E_LINE);
        g_textc(x, y + 4, 78, PRESETS[i].name, E_TXT);
    }
    g_tinyc(0, 168, SW, "SAMPLER CHANNEL - PICK ONE TO SWAP IN ELIXIR", E_DIM);
    g_tinyc(0, 178, SW, "TIP: CHANNELS CHANGE WITH THE D-PAD", E_DIM);
}

static void drawSynth(void) {
    if (!song.ch[selCh].synth) { drawSynthEmpty(); return; }
    Patch* P = &song.patch[selCh];
    g_fill(0, 14, SW, SH - 14, E_BG);
    // header / preset bar
    g_vgrad(0, 14, SW, 14, COL8(0x36, 0x2f, 0x4e), COL8(0x24, 0x1f, 0x34));
    flask(3, 15, 1);
    g_text(15, 17, "Elixir", E_ACC);
    arrowBtn(56, 16, 10, 10, -1);
    g_fill(67, 16, 96, 10, E_SCR);
    g_textc(67, 17, 96, P->name, E_TXT);
    arrowBtn(164, 16, 10, 10, 1);
    for (int i = 0; i < 2; i++) {
        int x = 180 + i * 37, on = synPage == i;
        g_fill(x, 16, 35, 10, on ? E_ACC : E_PANEL2);
        g_tinyc(x, 18, 35, i ? "MOD" : "OSC", on ? E_BG : E_DIM);
    }
    char b[16];
    if (synPage == 0) {
        for (int o = 0; o < 2; o++) {
            int px = o ? 129 : 2;
            int on = o ? P->bOn : 1;
            ePanel(px, 28, 125, 83, 0);
            if (o) { g_fill(px + 3, 30, 8, 7, COL8(0x0e, 0x0c, 0x14)); if (on) g_fill(px + 4, 31, 6, 5, E_ACC); }
            g_tiny(px + (o ? 14 : 4), 31, o ? "OSC B" : "OSC A", on ? E_TXT : E_DIM);
            g_fill(px + 38, 30, 85, 8, E_SCR);
            g_tiny(px + 41, 31, WT_NAMES[(o ? P->bTable : P->aTable) % NWT], on ? E_ACC : E_DIM);
            g_tiny(px + 117, 31, ">", E_DIM);
            wtDisplay(px + 3, 40, 119, 36, o ? P->bTable : P->aTable, o ? P->bPos : P->aPos, on);
        }
        ePanel(2, 113, 46, 78, "SUB");
        ePanel(50, 113, 46, 78, "NOISE");
        ePanel(98, 113, 156, 78, "FILTER");
        filterGraph(101, 125, 150, 34, P);
        g_fill(4, 166, 90, 22, E_PANEL2);
        g_rect(4, 166, 90, 22, E_LINE);
        for (int i = 0; i < 4; i++) g_vline(30 + i, 172 + i, 10 - i * 2, E_ACC);
        g_text(40, 173, "TEST", E_TXT);
    } else {
        ePanel(2, 28, 125, 83, "ENV 1   AMP");
        ePanel(129, 28, 125, 83, "ENV 2   FILTER");
        envGraph(5, 40, 119, 36, P->atk, P->dec, P->sus, E_ACC);
        envGraph(132, 40, 119, 36, P->e2Atk, P->e2Dec, 0, E_ACC2);
        ePanel(2, 113, 185, 78, "LFO 1");
        lfoGraph(5, 125, 179, 34, P);
        ePanel(189, 113, 65, 78, "MASTER");
        g_fill(192, 159, 59, 13, E_PANEL2); g_rect(192, 159, 59, 13, E_LINE);
        g_tinyc(192, 163, 59, "TEST", E_TXT);
        g_fill(192, 175, 59, 13, COL8(0x3a, 0x22, 0x30)); g_rect(192, 175, 59, 13, E_LINE);
        g_tinyc(192, 179, 59, "UNLOAD", COL8(0xe0, 0x9a, 0xb0));
    }
    // controls
    for (int i = 0; i < NCTL; i++) {
        const Ctl* c = &CTL[i];
        if (c->page != synPage) continue;
        int v = *ctlField(c);
        if (c->kind == CK_KNOB) {
            int dim = synPage == 0 && c->x > 128 && c->y < 100 && !P->bOn;
            synthKnob(c->x, c->y, v, c->mn, c->mx, synCtl == i);
            g_tinyc(c->x - 14, c->y + 9, 28, c->label, dim ? E_LINE : E_DIM);
            ctlValue(c, b);
            g_tinyc(c->x - 14, c->y + 15, 28, b, synCtl == i ? COL8(0xff, 0xff, 0xff) : (dim ? E_LINE : E_TXT));
        } else if (c->kind == CK_RADIO) {
            int on = v == c->mn;
            g_fill(c->x, c->y, c->w, c->h, on ? E_ACC : E_SCR);
            g_tinyc(c->x, c->y + 2, c->w, c->label, on ? E_BG : E_DIM);
        } else if (c->kind == CK_CYCLE && c->off == PO(lfoDest)) {
            g_fill(c->x, c->y, c->w, c->h, E_SCR);
            g_rect(c->x, c->y, c->w, c->h, E_LINE);
            sprintf(b, "> %s", LFODEST[v & 3]);
            g_tiny(c->x + 4, c->y + 3, b, E_ACC2);
        }
    }
    if (synth_busy) { g_fill(88, 96, 80, 16, E_SCR); g_rect(88, 96, 80, 16, E_ACC); g_textc(88, 100, 80, "Rendering", E_ACC); }
}

static void synthCommit(void) {
    if (memcmp(&synBefore, &song.patch[selCh], sizeof(Patch))) {
        synth_render(selCh);
        preview(selCh, 60);
    }
}

static void synthDown(int x, int y) {
    drag = D_SKIP;
    if (!song.ch[selCh].synth) {
        if (y >= 110 && y < 164) {
            int i = clampi((x - 8) / 81, 0, 2) + clampi((y - 110) / 18, 0, 2) * 3;
            strcpy(song.ch[selCh].name, "Elixir");
            synth_load(selCh, i);
            preview(selCh, 60);
            char b[32]; sprintf(b, "Elixir: %s", PRESETS[i].name); ui_toast(b);
        }
        return;
    }
    Patch* P = &song.patch[selCh];
    synBefore = *P;
    if (y < 28) {
        int cur = 0;
        for (int i = 0; i < NPRESET; i++) if (!strcmp(PRESETS[i].name, P->name)) cur = i;
        if (in(x, y, 54, 14, 14, 14)) { synth_load(selCh, (cur + NPRESET - 1) % NPRESET); preview(selCh, 60); }
        else if (in(x, y, 67, 14, 110, 14)) { synth_load(selCh, (cur + 1) % NPRESET); preview(selCh, 60); }
        else if (x >= 180 && x < 254) synPage = (x - 180) / 37 > 0;
        return;
    }
    if (synPage == 0 && in(x, y, 4, 166, 90, 22)) { preview(selCh, 60); return; }
    if (synPage == 1 && in(x, y, 192, 159, 59, 13)) { preview(selCh, 60); return; }
    if (synPage == 1 && in(x, y, 192, 175, 59, 13)) {
        synth_unload(selCh);
        strcpy(song.ch[selCh].name, INSTS[song.ch[selCh].inst].name);
        ui_toast("Back to the sampler");
        return;
    }
    int best = -1, bd = 1 << 30;
    for (int i = 0; i < NCTL; i++) {
        const Ctl* c = &CTL[i];
        if (c->page != synPage) continue;
        if (c->kind == CK_KNOB) {
            int dx = x - c->x, dy = y - c->y, d = dx * dx + dy * dy;
            if (d < 13 * 13 && d < bd) { bd = d; best = i; }
        } else if (in(x, y, c->x - 1, c->y - 2, c->w + 2, c->h + 4)) { best = i; bd = 0; }
    }
    if (best < 0) return;
    const Ctl* c = &CTL[best];
    u8* f = ctlField(c);
    if (c->kind == CK_KNOB) { knobDrag(f, c->mn, c->mx, x, y); synCtl = best; return; }
    if (c->kind == CK_RADIO) *f = c->mn;
    else if (c->kind == CK_TOGGLE) *f ^= 1;
    else *f = *f >= c->mx ? c->mn : *f + 1;
    synthCommit();
}

static void synthUp(void) {
    if (synCtl >= 0) { synCtl = -1; synthCommit(); }
}

// ================================================================== splash
static void drawSplash(u16* top, u16* bot) {
    g_target(top);
    g_vgrad(0, 0, SW, SH, COL8(0x3e, 0x45, 0x4b), COL8(0x1c, 0x1f, 0x22));
    g_logo(98, 24, 3);
    int w = 5 * 18 - 3;
    int x = (SW - w) / 2;
    g_textS(x + 2, 100, "FL", COL8(0x10, 0x12, 0x14), 3);
    g_textS(x, 98, "FL", COL8(0xff, 0xff, 0xff), 3);
    g_textS(x + 54 + 2, 100, "DS", COL8(0x10, 0x12, 0x14), 3);
    g_textS(x + 54, 98, "DS", C_ORANGE, 3);
    g_textc(0, 130, SW, "Pocket loop studio", C_TXT);
    g_tinyc(0, 144, SW, "VERSION " FLDS_VERSION, C_DIM);
    g_target(bot);
    g_vgrad(0, 0, SW, SH, COL8(0x33, 0x39, 0x3e), COL8(0x1c, 0x1f, 0x22));
    if ((frame / 30) & 1) g_textc(0, 60, SW, "Touch to start", COL8(0xff, 0xff, 0xff));
    g_tinyc(0, 96, SW, "START  PLAY / STOP", C_TXT);
    g_tinyc(0, 106, SW, "SELECT  PATTERN / SONG MODE", C_TXT);
    g_tinyc(0, 116, SW, "L / R  SWITCH VIEW", C_TXT);
    g_tinyc(0, 126, SW, "X / Y  NEXT / PREV PATTERN", C_TXT);
    g_tinyc(0, 136, SW, "A  PREVIEW CHANNEL", C_TXT);
    g_tinyc(0, 150, SW, "NEW: ELIXIR WAVETABLE SYNTH - SYNTH TAB", COL8(0x7c, 0xf2, 0x9a));
    g_tinyc(0, 178, SW, "FAN-MADE HOMEBREW - NOT AFFILIATED WITH IMAGE-LINE", C_DIM);
}

// ================================================================== main hooks
void ui_draw(u16* top, u16* bot) {
    if (ui_splash) { drawSplash(top, bot); return; }
    g_target(top);
    drawTop();
    g_target(bot);
    if (tab == T_RACK) drawRack();
    else if (tab == T_PIANO) drawPiano();
    else if (tab == T_MIXER) drawMixer();
    else if (tab == T_SONG) drawSong();
    else drawSynth();
    drawTabs();
}

static int wasTouching, splashRelease;

void ui_update(int down, int held, int rep, int touching, int tx, int ty) {
    frame++;
    seq_frame();
    if (toastT > 0) toastT--;
    if (ui_splash) {
        if (down || touching) { ui_splash = 0; splashRelease = 1; }
        wasTouching = touching;
        return;
    }
    (void)held;
    if (down & K_START) seq_toggle();
    if ((down & K_B) && tr.playing) seq_stop();
    if (down & K_SELECT) {
        int p = tr.playing;
        if (p) seq_stop();
        tr.songMode ^= 1;
        if (p) seq_play();
        ui_toast(tr.songMode ? "Song mode" : "Pattern mode");
    }
    if (down & K_L) { tab = (tab + T_COUNT - 1) % T_COUNT; if (tab == T_PIANO) focusRoll(); }
    if (down & K_R) { tab = (tab + 1) % T_COUNT; if (tab == T_PIANO) focusRoll(); }
    if (down & K_X) setPattern(tr.pat + 1);
    if (down & K_Y) setPattern(tr.pat - 1);
    if (down & K_A) preview(selCh, song.ch[selCh].root);
    if (tab == T_RACK) {
        if (rep & K_UP) selCh = (selCh + NCH - 1) % NCH;
        if (rep & K_DOWN) selCh = (selCh + 1) % NCH;
        if (rep & K_LEFT) song.bpm = clampi(song.bpm - 1, 40, 250);
        if (rep & K_RIGHT) song.bpm = clampi(song.bpm + 1, 40, 250);
    } else if (tab == T_PIANO) {
        if (rep & K_UP) rollLow = clampi(rollLow + 1, PR_LOWMIN, PR_LOWMAX);
        if (rep & K_DOWN) rollLow = clampi(rollLow - 1, PR_LOWMIN, PR_LOWMAX);
        if (rep & K_LEFT) { selCh = (selCh + NCH - 1) % NCH; focusRoll(); }
        if (rep & K_RIGHT) { selCh = (selCh + 1) % NCH; focusRoll(); }
    } else if (tab == T_MIXER) {
        if (rep & K_LEFT) mixSel = (mixSel + NCH) % (NCH + 1);
        if (rep & K_RIGHT) mixSel = (mixSel + 1) % (NCH + 1);
        u8* v = mixSel ? &song.ch[mixSel - 1].vol : &song.master;
        if (rep & K_UP) *v = clampi(*v + 4, 0, 127);
        if (rep & K_DOWN) *v = clampi(*v - 4, 0, 127);
    } else if (tab == T_SYNTH) {
        if (rep & K_UP) selCh = (selCh + NCH - 1) % NCH;
        if (rep & K_DOWN) selCh = (selCh + 1) % NCH;
        if (rep & K_LEFT) synPage = 0;
        if (rep & K_RIGHT) synPage = 1;
    } else {
        if (rep & K_LEFT) plScroll = 0;
        if (rep & K_RIGHT) plScroll = 16;
        if (rep & K_UP) tr.pat = (tr.pat + NPAT - 1) % NPAT;
        if (rep & K_DOWN) tr.pat = (tr.pat + 1) % NPAT;
    }

    if (splashRelease) { if (!touching) splashRelease = 0; wasTouching = touching; return; }

    if (touching && !wasTouching) {
        drag = D_NONE; dDownF = frame;
        if (ty < 14) {
            drag = D_SKIP;
            if (tx < 16) seq_toggle();
            else if (tx < 33) seq_stop();
            else if (tx >= 34 && tx < 34 + TAB_W * T_COUNT) { tab = (tx - 34) / TAB_W; if (tab == T_PIANO) focusRoll(); }
            else if (tx >= 212) {
                int p = tr.playing; if (p) seq_stop();
                tr.songMode = tx >= 232;
                if (p) seq_play();
            }
        } else if (tab == T_RACK) rackDown(tx, ty);
        else if (tab == T_PIANO) pianoDown(tx, ty);
        else if (tab == T_MIXER) mixerDown(tx, ty);
        else if (tab == T_SONG) songDown(tx, ty);
        else synthDown(tx, ty);
        if (drag == D_STEPS || drag == D_FADER || drag == D_SCROLL || drag == D_VEL) {
            if (tab == T_RACK) rackMove(tx, ty);
            else if (tab == T_MIXER) mixerMove(tx, ty);
            else if (tab == T_PIANO) pianoMove(tx, ty);
        }
    } else if (touching && wasTouching) {
        if (drag == D_KNOB) {
            int v = dVal0 + ((dY0 - ty) + (tx - dX0)) * (dMax - dMin) / 60;
            *dTarget = clampi(v, dMin, dMax);
        } else if (drag == D_REPEAT) {
            if (frame - dDownF > 20 && (frame & 3) == 0) song.bpm = clampi(song.bpm + dRepeat, 40, 250);
        } else if (tab == T_RACK) rackMove(tx, ty);
        else if (tab == T_PIANO) pianoMove(tx, ty);
        else if (tab == T_MIXER) mixerMove(tx, ty);
        else if (tab == T_SONG) songMove(tx, ty);
    } else if (!touching && wasTouching) {
        if (tab == T_PIANO) pianoUp();
        if (tab == T_SYNTH) synthUp();
        drag = D_NONE;
    }
    wasTouching = touching;
}
