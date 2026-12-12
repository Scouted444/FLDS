// Software 2D renderer for 256x192 16-bit framebuffers.
#include "flds.h"

u16* fb;
void g_target(u16* p) { fb = p; }

static const s8 SIN64[64] = {0,12,25,37,49,60,71,81,90,98,106,112,117,122,125,126,127,126,125,122,117,112,106,98,90,81,71,60,49,37,25,12,0,-12,-25,-37,-49,-60,-71,-81,-90,-98,-106,-112,-117,-122,-125,-126,-127,-126,-125,-122,-117,-112,-106,-98,-90,-81,-71,-60,-49,-37,-25,-12};
int isin64(int a) { return SIN64[a & 63]; }

void g_pset(int x, int y, u16 c) {
    if ((unsigned)x < SW && (unsigned)y < SH) fb[y * SW + x] = c;
}

void g_fill(int x, int y, int w, int h, u16 c) {
    if (x < 0) { w += x; x = 0; }
    if (y < 0) { h += y; y = 0; }
    if (x + w > SW) w = SW - x;
    if (y + h > SH) h = SH - y;
    if (w <= 0 || h <= 0) return;
    for (int j = 0; j < h; j++) {
        u16* p = fb + (y + j) * SW + x;
        for (int i = 0; i < w; i++) p[i] = c;
    }
}

void g_hline(int x, int y, int w, u16 c) { g_fill(x, y, w, 1, c); }
void g_vline(int x, int y, int h, u16 c) { g_fill(x, y, 1, h, c); }

void g_rect(int x, int y, int w, int h, u16 c) {
    g_hline(x, y, w, c); g_hline(x, y + h - 1, w, c);
    g_vline(x, y, h, c); g_vline(x + w - 1, y, h, c);
}

u16 g_mix(u16 a, u16 b, int t) {
    int ar = a & 31, ag = (a >> 5) & 31, ab = (a >> 10) & 31;
    int br = b & 31, bg = (b >> 5) & 31, bb = (b >> 10) & 31;
    int r = ar + (((br - ar) * t) >> 8), g = ag + (((bg - ag) * t) >> 8), bl = ab + (((bb - ab) * t) >> 8);
    return (u16)(r | (g << 5) | (bl << 10) | 0x8000);
}

u16 g_shade(u16 c, int amt) {
    return amt >= 0 ? g_mix(c, COL8(255, 255, 255), amt) : g_mix(c, COL8(0, 0, 0), -amt);
}

void g_vgrad(int x, int y, int w, int h, u16 a, u16 b) {
    for (int j = 0; j < h; j++) g_hline(x, y + j, w, g_mix(a, b, h > 1 ? j * 256 / (h - 1) : 0));
}

void g_bevel(int x, int y, int w, int h, u16 face, int pressed) {
    u16 hi = g_shade(face, 50), lo = g_shade(face, -90);
    g_vgrad(x, y, w, h, pressed ? g_shade(face, -30) : g_shade(face, 18), pressed ? face : g_shade(face, -18));
    g_hline(x, y, w, pressed ? lo : hi);
    g_vline(x, y, h, pressed ? lo : hi);
    g_hline(x, y + h - 1, w, pressed ? hi : lo);
    g_vline(x + w - 1, y, h, pressed ? hi : lo);
}

void g_round(int x, int y, int w, int h, u16 c) {
    g_fill(x + 1, y, w - 2, h, c);
    g_vline(x, y + 1, h - 2, c);
    g_vline(x + w - 1, y + 1, h - 2, c);
}

void g_circle(int cx, int cy, int r, u16 c) {
    for (int dy = -r; dy <= r; dy++)
        for (int dx = -r; dx <= r; dx++)
            if (dx * dx + dy * dy <= r * r + r / 2) g_pset(cx + dx, cy + dy, c);
}

void g_ring(int cx, int cy, int r, u16 c) {
    for (int dy = -r; dy <= r; dy++)
        for (int dx = -r; dx <= r; dx++) {
            int d = dx * dx + dy * dy;
            if (d <= r * r + r / 2 && d >= (r - 1) * (r - 1) + (r - 1) / 2) g_pset(cx + dx, cy + dy, c);
        }
}

void g_line(int x0, int y0, int x1, int y1, u16 c) {
    int dx = x1 > x0 ? x1 - x0 : x0 - x1, sx = x0 < x1 ? 1 : -1;
    int dy = -(y1 > y0 ? y1 - y0 : y0 - y1), sy = y0 < y1 ? 1 : -1;
    int err = dx + dy;
    for (;;) {
        g_pset(x0, y0, c);
        if (x0 == x1 && y0 == y1) break;
        int e2 = 2 * err;
        if (e2 >= dy) { err += dy; x0 += sx; }
        if (e2 <= dx) { err += dx; y0 += sy; }
    }
}

int g_textS(int x, int y, const char* s, u16 c, int sc) {
    for (; *s; s++) {
        int ch = (u8)*s;
        if (ch < 32 || ch > 127) ch = '?';
        const u8* g = FONT5x7[ch - 32];
        for (int col = 0; col < 5; col++)
            for (int row = 0; row < 8; row++)
                if (g[col] & (1 << row)) {
                    if (sc == 1) g_pset(x + col, y + row, c);
                    else g_fill(x + col * sc, y + row * sc, sc, sc, c);
                }
        x += 6 * sc;
    }
    return x;
}
int g_text(int x, int y, const char* s, u16 c) { return g_textS(x, y, s, c, 1); }
int g_textw(const char* s) { return (int)strlen(s) * 6 - 1; }
void g_textc(int x, int y, int w, const char* s, u16 c) { g_text(x + (w - g_textw(s)) / 2, y, s, c); }

int g_tiny(int x, int y, const char* s, u16 c) {
    for (; *s; s++) {
        const u8* g = tiny_glyph(*s);
        for (int r = 0; r < 5; r++)
            for (int b = 0; b < 3; b++)
                if (g[r] & (4 >> b)) g_pset(x + b, y + r, c);
        x += 4;
    }
    return x;
}
int g_tinyw(const char* s) { return (int)strlen(s) * 4 - 1; }
void g_tinyc(int x, int y, int w, const char* s, u16 c) { g_tiny(x + (w - g_tinyw(s)) / 2, y, s, c); }

// FL DS logo: rounded orange tile with an equalizer. Base size 20x20.
void g_logo(int x, int y, int s) {
    int W = 20 * s;
    for (int j = 0; j < W; j++) {
        u16 c = g_mix(COL8(255, 190, 70), COL8(240, 100, 20), j * 256 / W);
        int inset = 0;
        int r = 3 * s;
        if (j < r) inset = r - j; else if (j >= W - r) inset = j - (W - r - 1);
        inset = inset * inset / (r ? r : 1) / 2;
        g_hline(x + inset, y + j, W - inset * 2, c);
    }
    static const u8 H[4] = {7, 12, 9, 14};
    for (int i = 0; i < 4; i++) {
        int bx = x + (3 + i * 4) * s, bh = H[i] * s;
        g_fill(bx, y + 17 * s - bh, 2 * s, bh, COL8(255, 255, 255));
        g_fill(bx + 2 * s, y + 17 * s - bh + s, s > 1 ? s / 2 : 1, bh - s, COL8(200, 80, 10));
    }
}

// rotary knob. val 0..127. bipolar: arc from center.
void g_knob(int cx, int cy, int r, int val, int bipolar) {
    g_circle(cx, cy + 1, r, COL8(20, 23, 26));
    g_circle(cx, cy, r, COL8(92, 99, 106));
    g_circle(cx, cy, r - 1, COL8(70, 76, 82));
    g_ring(cx, cy, r, COL8(40, 44, 48));
    // angle: -135deg .. +135deg; 64 steps/turn. 0 = up
    int a = -24 + val * 48 / 127;
    int sx = isin64(a), cy2 = -isin64(a + 16);
    g_line(cx, cy, cx + sx * (r - 1) / 127, cy + cy2 * (r - 1) / 127, COL8(230, 232, 235));
    (void)bipolar;
}
