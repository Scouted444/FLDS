// FL DS user interface: toolbar + playlist on top, editors on the touch screen.
#include "flds.h"
#include <stdio.h>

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

static const u16 PCOL[NPAT] = {
    COL8(0x5f, 0xa3, 0x6e), COL8(0x5b, 0x8b, 0xbd), COL8(0x9a, 0x6c, 0xbc), COL8(0xbd, 0x6b, 0x6b),
    COL8(0xc0, 0x96, 0x4f), COL8(0x4f, 0xab, 0xa6), COL8(0xb8, 0x6a, 0x98), COL8(0x84, 0x9a, 0x55)};

enum { T_RACK, T_PIANO, T_MIXER, T_SONG, T_COUNT };
static const char* TABN[T_COUNT] = {"RACK", "PIANO", "MIXER", "SONG"};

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
        int x = 34 + i * 44, on = tab == i;
        if (on) g_vgrad(x, 1, 42, 13, COL8(0x5e, 0x66, 0x6d), COL8(0x4a, 0x51, 0x57));
        else g_fill(x, 1, 42, 13, COL8(0x30, 0x35, 0x39));
        g_textc(x, 4, 42, TABN[i], on ? C_TXT : C_DIM);
        if (on) g_hline(x, 12, 42, C_ORANGE);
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
        if (c == selCh || !INSTS[song.ch[c].inst].tonal) continue;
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
        if (plat_load(saveSlot, &tmp, sizeof tmp) == 0 && !memcmp(tmp.magic, "FLDS", 4) && tmp.version == 1) {
            seq_stop(); song = tmp; sprintf(b, "Loaded slot %d", saveSlot + 1);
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
    else hint = "Paint patterns into song";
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
    else drawSong();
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
            else if (tx >= 34 && tx < 34 + 44 * T_COUNT) { tab = (tx - 34) / 44; if (tab == T_PIANO) focusRoll(); }
            else if (tx >= 212) {
                int p = tr.playing; if (p) seq_stop();
                tr.songMode = tx >= 232;
                if (p) seq_play();
            }
        } else if (tab == T_RACK) rackDown(tx, ty);
        else if (tab == T_PIANO) pianoDown(tx, ty);
        else if (tab == T_MIXER) mixerDown(tx, ty);
        else songDown(tx, ty);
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
        else songMove(tx, ty);
    } else if (!touching && wasTouching) {
        if (tab == T_PIANO) pianoUp();
        drag = D_NONE;
    }
    wasTouching = touching;
}
