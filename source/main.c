// FL DS - Nintendo DS platform layer (video, input, sound, timer, SD card).
#ifdef ARM9
#include <nds.h>
#include <fat.h>
#include <stdio.h>
#include <sys/stat.h>
#include <dirent.h>
#include "flds.h"
#include <strings.h>

static u16 backTop[SW * SH] __attribute__((aligned(32)));
static u16 backBot[SW * SH] __attribute__((aligned(32)));
static int fatOK;

// 2^(i/12) in 16.16 fixed point
static const u32 SEMI[12] = {65536, 69433, 73562, 77936, 82570, 87480, 92682, 98193, 104032, 110218, 116772, 123715};

// ---- sound: calico's asynchronous sound driver with our own channel allocator.
// (The legacy soundPlaySample() blocks while it asks the ARM7 for a free channel,
// which is not safe from the sequencer thread at audio rate.)
static RMutex seqLock;
static volatile u32 nowFrame;
static u32 chanEnd[16];
static int rr;

void plat_lock(void) { rmutexLock(&seqLock); }
void plat_unlock(void) { rmutexUnlock(&seqLock); }

void plat_flush(const void* p, int size) { DC_FlushRange(p, size); }

int plat_note_on(const Inst* I, int key, int vol, int pan) {
    if (vol <= 0) return -1;
    int d = key - I->baseKey;
    int oct = d >= 0 ? d / 12 : -((11 - d) / 12);
    int semi = d - oct * 12;
    u32 f = (I->rate * SEMI[semi]) >> 16;
    if (oct > 0) f <<= oct; else f >>= -oct;
    if (f > 65535) f = 65535;
    if (f < 1000) f = 1000;
    u32 now = nowFrame, dur = I->loopStart ? 0x7fffffff : I->len * 60 / f + 2;
    int ch = -1;
    for (int i = 0; i < 16 && ch < 0; i++) { int c = (rr + i) & 15; if ((s32)(chanEnd[c] - now) <= 0) ch = c; }
    if (ch < 0) {  // steal the voice that ends soonest
        ch = 0;
        for (int c = 1; c < 16; c++) if ((s32)(chanEnd[c] - chanEnd[ch]) < 0) ch = c;
        soundStop(1u << ch);
    }
    rr = (ch + 1) & 15;
    chanEnd[ch] = now + dur;
    if (I->loopStart)   // Elixir: attack/decay, then loop the sustain section until note-off
        soundPreparePcm(ch | SOUND_START, vol * 16, pan, soundTimerFromHz(f), SoundMode_Repeat,
                        SoundFmt_Pcm16, I->data, I->loopStart / 2, (I->len - I->loopStart) / 2);
    else
        soundPreparePcm(ch | SOUND_START, vol * 16, pan, soundTimerFromHz(f), SoundMode_OneShot,
                        SoundFmt_Pcm16, I->data, 0, I->len / 2);
    return ch;
}

void plat_note_off(int id) {
    if (id < 0 || id > 15) return;
    soundStop(1u << id);
    chanEnd[id] = nowFrame;
}

// ---- clock: hardware timer 0 wakes a high-priority sequencer thread every 16th note
static Thread seqThread;
static u8 seqStack[4096] __attribute__((aligned(8)));
static void clockIRQ(void) {}

static int seqThreadMain(void* arg) {
    (void)arg;
    for (;;) {
        threadIrqWait(true, IRQ_TIMER0);
        if (!tr.playing) continue;
        seq_tick();
        TIMER_DATA(0) = (u16)(65536 - seq_stepTicks(tr.step));
    }
    return 0;
}

void plat_clock_start(void) {
    timerStart(0, ClockDivider_1024, (u16)(65536 - seq_stepTicks(tr.curStep)), clockIRQ);
    TIMER_DATA(0) = (u16)(65536 - seq_stepTicks(tr.step));
}

void plat_clock_stop(void) { timerStop(0); }

int plat_has_storage(void) { return fatOK; }

static void slotPath(int slot, char* out) { sprintf(out, "/data/flds/song%d.fld", slot + 1); }

int plat_save(int slot, const void* data, int size) {
    if (!fatOK) return -1;
    mkdir("/data", 0777);
    mkdir("/data/flds", 0777);
    char p[48]; slotPath(slot, p);
    FILE* f = fopen(p, "wb");
    if (!f) return -1;
    int ok = fwrite(data, 1, size, f) == (size_t)size;
    fclose(f);
    return ok ? 0 : -1;
}

int plat_load(int slot, void* data, int size) {
    if (!fatOK) return -1;
    char p[48]; slotPath(slot, p);
    FILE* f = fopen(p, "rb");
    if (!f) return -1;
    int ok = fread(data, 1, size, f) == (size_t)size;
    fclose(f);
    return ok ? 0 : -1;
}

// ---- plugin files: /data/flds/plugins/*.fdp
#define PLUGDIR "/data/flds/plugins"
static int extFdp(const char* n) {
    int l = strlen(n);
    return l > 4 && (!strcmp(n + l - 4, ".fdp") || !strcmp(n + l - 4, ".FDP"));
}
int plat_list_plugins(char names[][24], int max) {
    if (!fatOK) return 0;
    DIR* d = opendir(PLUGDIR);
    if (!d) return 0;
    int n = 0;
    struct dirent* e;
    while ((e = readdir(d)) && n < max) {
        if (!extFdp(e->d_name) || strlen(e->d_name) > 23) continue;
        strcpy(names[n++], e->d_name);
    }
    closedir(d);
    // alphabetical
    for (int i = 1; i < n; i++)
        for (int j = i; j > 0 && strcasecmp(names[j - 1], names[j]) > 0; j--) {
            char t[24]; strcpy(t, names[j]); strcpy(names[j], names[j - 1]); strcpy(names[j - 1], t);
        }
    return n;
}
int plat_read_plugin(const char* name, void* data, int max) {
    if (!fatOK) return -1;
    char p[64]; snprintf(p, sizeof p, PLUGDIR "/%s", name);
    FILE* f = fopen(p, "rb");
    if (!f) return -1;
    int n = fread(data, 1, max, f);
    fclose(f);
    return n;
}
int plat_write_plugin(const char* name, const void* data, int size) {
    if (!fatOK) return -1;
    mkdir("/data", 0777); mkdir("/data/flds", 0777); mkdir(PLUGDIR, 0777);
    char p[64]; snprintf(p, sizeof p, PLUGDIR "/%s", name);
    FILE* f = fopen(p, "wb");
    if (!f) return -1;
    int ok = fwrite(data, 1, size, f) == (size_t)size;
    fclose(f);
    return ok ? 0 : -1;
}

int main(void) {
    videoSetMode(MODE_5_2D);
    videoSetModeSub(MODE_5_2D);
    vramSetBankA(VRAM_A_MAIN_BG);
    vramSetBankC(VRAM_C_SUB_BG);
    int bgM = bgInit(3, BgType_Bmp16, BgSize_B16_256x256, 0, 0);
    int bgS = bgInitSub(3, BgType_Bmp16, BgSize_B16_256x256, 0, 0);
    u16* vTop = bgGetGfxPtr(bgM);
    u16* vBot = bgGetGfxPtr(bgS);
    lcdMainOnTop();

    soundInit();
    soundPowerOn();
    soundSetMixerVolume(127);
    threadPrepare(&seqThread, seqThreadMain, NULL, &seqStack[sizeof seqStack], MAIN_THREAD_PRIO - 8);
    threadStart(&seqThread);
    fatOK = fatInitDefault();
    // show the splash while the demo's synth patches render
    ui_draw(backTop, backBot);
    DC_FlushRange(backTop, sizeof backTop);
    DC_FlushRange(backBot, sizeof backBot);
    dmaCopyWords(3, backTop, vTop, sizeof backTop);
    dmaCopyWords(3, backBot, vBot, sizeof backBot);
    song_demo();
    ui_init();
    keysSetRepeat(18, 4);

    while (1) {
        nowFrame++;
        scanKeys();
        int down = keysDown(), held = keysHeld(), rep = keysDownRepeat();
        touchPosition tp;
        touchRead(&tp);
        ui_update(down, held, rep, (held & KEY_TOUCH) != 0, tp.px, tp.py);
        ui_draw(backTop, backBot);
        DC_FlushRange(backTop, sizeof backTop);
        DC_FlushRange(backBot, sizeof backBot);
        swiWaitForVBlank();
        dmaCopyWords(3, backTop, vTop, sizeof backTop);
        dmaCopyWords(3, backBot, vBot, sizeof backBot);
    }
}
#endif
