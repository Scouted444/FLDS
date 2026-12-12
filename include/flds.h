// FL DS - a pocket loop studio for the Nintendo DS
#ifndef FLDS_H
#define FLDS_H

#ifdef ARM9
#include <nds.h>
#else
#include <stdint.h>
typedef uint8_t u8; typedef int8_t s8; typedef uint16_t u16; typedef int16_t s16;
typedef uint32_t u32; typedef int32_t s32; typedef uint64_t u64; typedef int64_t s64;
#endif
#include <string.h>

#define FLDS_VERSION "1.1"

#define SW 256
#define SH 192

#define NCH   8     // channels in the channel rack
#define NPAT  8     // patterns
#define NSTEP 16    // steps per pattern (one bar of 16ths)
#define MAXN  48    // notes per pattern per channel
#define NTRK  6     // playlist tracks
#define NBAR  32    // playlist length in bars
#define NINST 8
#define NSLOT 4     // save slots
#define NWT   6     // Elixir wavetables

// key bits (same values as libnds KEY_*)
#define K_A      0x0001
#define K_B      0x0002
#define K_SELECT 0x0004
#define K_START  0x0008
#define K_RIGHT  0x0010
#define K_LEFT   0x0020
#define K_UP     0x0040
#define K_DOWN   0x0080
#define K_R      0x0100
#define K_L      0x0200
#define K_X      0x0400
#define K_Y      0x0800

// colors (BGR555 + bitmap alpha bit)
#define COL8(r, g, b) ((u16)(((r) >> 3) | (((g) >> 3) << 5) | (((b) >> 3) << 10) | 0x8000))

typedef struct { const char* name; const s16* data; u32 len; u16 rate; u8 baseKey; u8 tonal; u32 loopStart; } Inst;
extern const Inst INSTS[NINST];
extern const s16 WAVETABLES[NWT][16][256];
extern const char* const WT_NAMES[NWT];

// ------------------------------------------------------------------ plugins
// A plugin is an instrument engine plus a block of byte-sized parameters.
// Everything is u8/char so .fdp plugin files are identical on DS, PC and web.
enum { ENG_NONE, ENG_ELIXIR, ENG_TRIO, ENG_FERRUM, ENG_TWANG, ENG_THUMP, NENG };
#define NPARAM 44
typedef struct {
    u8 engine, version;
    char name[14];
    char author[16];
    u8 p[NPARAM];
} Plugin;                                   // 76 bytes

// Elixir (wavetable) parameter layout inside Plugin.p
typedef struct {
    u8 aTable, aPos, aLevel, aSemi, aUni, aDet;          // table NWT = custom drawn wave
    u8 bOn, bTable, bPos, bLevel, bSemi, bUni, bDet;
    u8 sub, noise;
    u8 fType, cutoff, res, fEnv, drive;
    u8 atk, dec, sus, e2Atk, e2Dec;
    u8 lfoShape, lfoRate, lfoDest, lfoAmt;
    u8 vol;
} ElixirP;
typedef struct {
    u8 s1, semi1, det1, lvl1, s2, semi2, det2, lvl2, s3, semi3, det3, lvl3;
    u8 cutoff, res, fEnv, fDec, atk, dec, sus, vol;
} TrioP;
typedef struct { u8 cRatio, mRatio, mFine, index, idxDec, idxSus, feedback, tone, atk, dec, sus, vol; } FerrumP;
typedef struct { u8 bright, decay, pick, body, drive, vol; } TwangP;
typedef struct { u8 type, pitch, pEnv, pDec, decay, noise, tone, click, drive, vol; } ThumpP;

// parameter metadata (drives the DS editors and the web Plugin Maker)
enum { F_PCT, F_RAW, F_SEMI, F_BIP, F_HZ, F_CHOICE, F_UNI, F_LFOHZ, F_DET };
typedef struct { u8 off, mn, mx, def, fmt, group; const char* label; const char* const* choices; } Param;
typedef struct { const char* name; u8 page; } Group;
typedef struct {
    const char* name; const char* tag; const char* desc; u8 rgb[3];
    const Param* params; u8 nparams;
    const Group* groups; u8 ngroups, npages;
    const Plugin* presets; u8 npresets;
} Engine;
extern const Engine ENGINES[NENG];

#define FDP_SIZE (8 + (int)sizeof(Plugin) + 256)   // .fdp file: "FDPL" ver pad[3] Plugin wave[256]
int  plug_to_file(const Plugin* P, const s8* wave, u8* out);
int  plug_from_file(const u8* in, int size, Plugin* P, s8* wave);
int  eng_render(const Plugin* P, const s8* wave, s16* out, int maxLen, u32* loopStart, u16* rate, u8* tonal);
#define SYN_MAXLEN 41984

typedef struct { u8 step, len, key, vel; } Note;
typedef struct { u8 count; u8 pad[3]; Note n[MAXN]; } Clip;
typedef struct { char name[12]; u8 inst, vol, pan, mute, root, synth, pad[2]; } Channel;

typedef struct {
    char magic[4];          // "FLDS"
    u8 version, bpm, swing, master;
    char title[16];
    Channel ch[NCH];
    char patName[NPAT][12];
    Clip pat[NPAT][NCH];
    s8 pl[NTRK][NBAR];      // playlist: pattern index or -1
    Plugin plug[NCH];       // plugin per channel (used when ch.synth)
    s8 wave[NCH][256];      // custom drawn wavetable per channel
} Song;
#define SONG_VERSION 3

typedef struct {
    volatile int playing, songMode;
    volatile int step, bar;        // next step to play
    volatile int curStep, curBar;  // step currently sounding (for display)
    volatile int pat;              // selected pattern
    volatile int startBar;         // song-mode start position
} Transport;

extern Song song;
extern Transport tr;
extern volatile u8 meter[NCH + 1];

// song.c
void song_new(void);
void song_demo(void);
int  song_length(void);
int  clip_find(const Clip* c, int step, int key);
int  clip_add(Clip* c, int step, int len, int key, int vel);
void clip_del(Clip* c, int idx);
int  clip_stepOn(const Clip* c, int step);
int  clip_isSimple(const Clip* c, int root);
int  pat_isEmpty(int p);
void seq_play(void);
void seq_stop(void);
void seq_toggle(void);
void seq_tick(void);
int  seq_stepTicks(int step);
void seq_trigger(int ch, int key, int vel, int len);
void seq_killAll(void);
void seq_frame(void);   // per-frame meter decay

// synth.c
void synth_render(int ch);          // re-render one channel's plugin
void synth_sync_all(void);          // render every plugin channel (after load/new)
void synth_load(int ch, int engine, int preset);
void synth_set(int ch, const Plugin* P, const s8* wave);
void synth_unload(int ch);
void wave_preset(s8* w, int shape);
const Inst* chan_inst(int ch);
extern volatile int synth_busy;

// platform hooks
int  plat_note_on(const Inst* I, int key, int vol, int pan);
void plat_flush(const void* p, int size);
void plat_note_off(int id);
void plat_lock(void);
void plat_unlock(void);
void plat_clock_start(void);
void plat_clock_stop(void);
int  plat_save(int slot, const void* data, int size);
int  plat_load(int slot, void* data, int size);
int  plat_list_plugins(char names[][24], int max);              // *.fdp in /data/flds/plugins
int  plat_read_plugin(const char* name, void* data, int max);   // returns bytes read or -1
int  plat_write_plugin(const char* name, const void* data, int size);
int  plat_has_storage(void);

// gfx.c
extern u16* fb;
void g_target(u16* p);
void g_fill(int x, int y, int w, int h, u16 c);
void g_rect(int x, int y, int w, int h, u16 c);
void g_hline(int x, int y, int w, u16 c);
void g_vline(int x, int y, int h, u16 c);
void g_pset(int x, int y, u16 c);
void g_vgrad(int x, int y, int w, int h, u16 a, u16 b);
void g_bevel(int x, int y, int w, int h, u16 face, int pressed);
void g_circle(int cx, int cy, int r, u16 c);
void g_ring(int cx, int cy, int r, u16 c);
void g_line(int x0, int y0, int x1, int y1, u16 c);
void g_round(int x, int y, int w, int h, u16 c);
int  g_text(int x, int y, const char* s, u16 c);
int  g_textS(int x, int y, const char* s, u16 c, int scale);
void g_textc(int x, int y, int w, const char* s, u16 c);
int  g_textw(const char* s);
int  g_tiny(int x, int y, const char* s, u16 c);
void g_tinyc(int x, int y, int w, const char* s, u16 c);
int  g_tinyw(const char* s);
u16  g_mix(u16 a, u16 b, int t);  // t: 0..256
u16  g_shade(u16 c, int amt);     // amt -256..256
int  isin64(int a);               // 64-step sine * 127
void g_logo(int x, int y, int s);
void g_knob(int cx, int cy, int r, int val, int bipolar);

// ui.c
void ui_init(void);
void ui_update(int down, int held, int rep, int touching, int tx, int ty);
void ui_draw(u16* top, u16* bot);
void ui_toast(const char* s);
extern int ui_splash;

// font.c
extern const u8 FONT5x7[96][5];
const u8* tiny_glyph(char c);

#endif
