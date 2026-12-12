// WebAssembly bridge for the web Plugin Maker / Store.
// Compiles the exact same engines the DS uses (source/synth.c), so a preview
// in the browser sounds like the DS.
#include "flds.h"
#include <stdio.h>
#include <emscripten/emscripten.h>

// synth.c references these from the rest of FL DS; the web build only renders.
Song song;
Transport tr;
void plat_flush(const void* p, int n) { (void)p; (void)n; }
void plat_lock(void) {}
void plat_unlock(void) {}

static s16 out[SYN_MAXLEN];
static u8 plug[sizeof(Plugin)];
static s8 wave[256];
static u8 file[FDP_SIZE];
static u32 lastLoop; static u16 lastRate; static u8 lastTonal;
static char json[96 * 1024];

EMSCRIPTEN_KEEPALIVE u8* api_plugin_buf(void) { return plug; }
EMSCRIPTEN_KEEPALIVE s8* api_wave_buf(void) { return wave; }
EMSCRIPTEN_KEEPALIVE u8* api_file_buf(void) { return file; }
EMSCRIPTEN_KEEPALIVE int api_plugin_size(void) { return sizeof(Plugin); }
EMSCRIPTEN_KEEPALIVE int api_file_size(void) { return FDP_SIZE; }
EMSCRIPTEN_KEEPALIVE s16* api_out_buf(void) { return out; }
EMSCRIPTEN_KEEPALIVE int api_loop(void) { return lastLoop; }
EMSCRIPTEN_KEEPALIVE int api_rate(void) { return lastRate; }
EMSCRIPTEN_KEEPALIVE int api_tonal(void) { return lastTonal; }

EMSCRIPTEN_KEEPALIVE int api_render(void) {
    return eng_render((const Plugin*)plug, wave, out, SYN_MAXLEN, &lastLoop, &lastRate, &lastTonal);
}
EMSCRIPTEN_KEEPALIVE int api_to_file(void) { return plug_to_file((const Plugin*)plug, wave, file); }
EMSCRIPTEN_KEEPALIVE int api_from_file(int size) { return plug_from_file(file, size, (Plugin*)plug, wave); }
EMSCRIPTEN_KEEPALIVE void api_wave_preset(int shape) { wave_preset(wave, shape); }

static int js(char* p, const char* s) {   // JSON string
    int n = 0; p[n++] = '"';
    for (; *s; s++) { if (*s == '"' || *s == '\\') p[n++] = '\\'; p[n++] = *s; }
    p[n++] = '"'; return n;
}
// metadata for every engine as JSON: params, groups and presets
EMSCRIPTEN_KEEPALIVE const char* api_meta(void) {
    char* p = json;
    p += sprintf(p, "{\"nwt\":%d,\"nparam\":%d,\"engines\":[", NWT, NPARAM);
    for (int e = 1; e < NENG; e++) {
        const Engine* E = &ENGINES[e];
        if (e > 1) *p++ = ',';
        p += sprintf(p, "{\"id\":%d,\"name\":", e); p += js(p, E->name);
        p += sprintf(p, ",\"tag\":"); p += js(p, E->tag);
        p += sprintf(p, ",\"desc\":"); p += js(p, E->desc);
        p += sprintf(p, ",\"color\":\"#%02x%02x%02x\",\"pages\":%d,\"groups\":[", E->rgb[0], E->rgb[1], E->rgb[2], E->npages);
        for (int g = 0; g < E->ngroups; g++) { if (g) *p++ = ','; p += sprintf(p, "{\"name\":"); p += js(p, E->groups[g].name); p += sprintf(p, ",\"page\":%d}", E->groups[g].page); }
        p += sprintf(p, "],\"params\":[");
        for (int i = 0; i < E->nparams; i++) {
            const Param* q = &E->params[i];
            if (i) *p++ = ',';
            p += sprintf(p, "{\"off\":%d,\"min\":%d,\"max\":%d,\"def\":%d,\"fmt\":%d,\"group\":%d,\"label\":", q->off, q->mn, q->mx, q->def, q->fmt, q->group);
            p += js(p, q->label);
            if (q->choices) {
                p += sprintf(p, ",\"choices\":[");
                for (int c = 0; c <= q->mx; c++) { if (c) *p++ = ','; p += js(p, q->choices[c]); }
                *p++ = ']';
            }
            *p++ = '}';
        }
        p += sprintf(p, "],\"presets\":[");
        for (int k = 0; k < E->npresets; k++) {
            const Plugin* P = &E->presets[k];
            if (k) *p++ = ',';
            p += sprintf(p, "{\"name\":"); p += js(p, P->name);
            p += sprintf(p, ",\"p\":[");
            for (int i = 0; i < NPARAM; i++) p += sprintf(p, i ? ",%d" : "%d", P->p[i]);
            p += sprintf(p, "]}");
        }
        p += sprintf(p, "]}");
    }
    p += sprintf(p, "]}");
    return json;
}
