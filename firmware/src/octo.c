/* SPDX-License-Identifier: GPL-3.0-only */
/* OCTO: a drone synthesizer of eight free voices for the M-VAVE FM-1. Mario Texture's.
 * Built on VIRGO and GRANA (Mario Texture), Dinghy (zvenson), Felucca's platform (Leo Kuroshita, Hugelton Instruments).
 *
 *   keys           ORGANICO: the white keys F3..F4 are the eight sensors, G4..G5 their HOLDs; the black keys between two
 *                  whites are the pair. NOTE 4: a note plays a pair; NOTE 8: a note plays a voice.
 *   HOME TUNE   SEL LEVEL   EDIT MOD      an encoder a voice, 1-4 and 5-8 (the button again)
 *   ENV TEMPO, FORMA    SEQ INCROCIO, SORGENTE      an encoder a pair
 *   LFO LFO     FX DELAY, DELAY MOD, DISTORSIONE     ARP DERIVE     GLO AUDIO, MIDI, USB, BLUETOOTH, SISTEMA
 *   PLAY the hands that play by themselves     REC every HOLD on / off     HOME held: silence
 *   ALGORITHM the tunings     PRESETS, SAVE 48 presets     SELECT the pages     OCT- OCT+ the octave
 * Integers only (no FPU, no libgcc). */
#define APP_NAME "OCTO"
#define CV_MAX (240u * 128u)
#define USER_AT 0x000DC000u                             /* the presets and settings: the last 16 KiB before the update's staging. GRANA's
                                                         * user bank grows from 0x9B000 and seldom comes here (user_free below looks) */
#define USER_LEN 0x4000u
#include "platform.c"
#if defined(DINGHY_HOST) || defined(GRANA_WEB)
static uint32_t batt_raw = 640;
static int batt_usb(void) { return 0; }
#endif
#if !defined(DINGHY_HOST) && !defined(GRANA_WEB)
#define VFAST __attribute__((section(".fast_text")))    /* the audio's code runs from RAM */
#define VTAB __attribute__((section(".fast_rodata")))
#define VTICKS() fm1_ticks_ai()
#define VAI __attribute__((always_inline))
#define POOL __attribute__((section(".pool")))
#else
#define VTICKS() fm1_ticks()
#define VAI
#define VFAST
#define VTAB
#define POOL
#endif
#include "octo_tables.h"
#include "vgfx.c"
#include "octo_dsp.c"

/* ---- the parameters */
enum { P_TUNE = 0, P_LVL = 8, P_MOD = 16, P_SHARP = 24, P_TOUCH = 28, P_SRC = 32, P_TIME = 36,
       P_LFA = 40, P_LFB, P_LFJ, P_VIB,
       P_D1, P_D2, P_DFB, P_DMIX,
       P_DM1, P_DM2, P_DMS, P_DX,
       P_DRV, P_DWET, P_TONE, P_TFB,
       P_ADENS, P_ALEN, P_ARND, P_DRIFT,
       P_VOL, P_WIDE, P_MODE, P_SPARE,
       NP };
enum { K_TUNE, K_PCT, K_TOUCH, K_SRC, K_TIME, K_LFO, K_JOIN, K_DT, K_BI, K_DMS, K_MODE, K_ARATE, K_ALEN, K_CENT, K_VIB, K_TFB };
typedef struct { const char *name, *shrt; int16_t lo, hi, def; uint8_t kind; } pdef_t;
#define V8(n, s, lo, hi, d, k) {n " 1", s " 1", lo, hi, d, k}, {n " 2", s " 2", lo, hi, d, k}, {n " 3", s " 3", lo, hi, d, k}, {n " 4", s " 4", lo, hi, d, k}, \
                               {n " 5", s " 5", lo, hi, d, k}, {n " 6", s " 6", lo, hi, d, k}, {n " 7", s " 7", lo, hi, d, k}, {n " 8", s " 8", lo, hi, d, k}
#define V4(n, s, lo, hi, d, k) {n " 1-2", s " 1-2", lo, hi, d, k}, {n " 3-4", s " 3-4", lo, hi, d, k}, {n " 5-6", s " 5-6", lo, hi, d, k}, {n " 7-8", s " 7-8", lo, hi, d, k}
static const pdef_t PD[NP] = {
    V8("TUNE", "TUNE", 400, 10000, 4500, K_TUNE),
    V8("LEVEL", "LEVEL", 0, 100, 70, K_PCT),
    V8("MOD", "MOD", 0, 100, 0, K_PCT),
    V4("FORMA", "FORMA", 0, 100, 20, K_PCT),
    V4("INCROCIO", "INCR", 0, 2, 0, K_TOUCH),
    V4("SORGENTE", "SORG", 0, 3, 0, K_SRC),
    V4("TEMPO", "TEMPO", 0, 100, 55, K_TIME),
    {"LFO A", "LFO A", 0, 100, 30, K_LFO}, {"LFO B", "LFO B", 0, 100, 36, K_LFO}, {"UNIONE", "UNIONE", 0, 2, 0, K_JOIN}, {"VIBRATO", "VIBR", 0, 100, 0, K_VIB},
    {"DELAY 1", "DELAY 1", 0, 100, 62, K_DT}, {"DELAY 2", "DELAY 2", 0, 100, 74, K_DT}, {"RITORNO", "RIT", 0, 120, 40, K_PCT}, {"MIX DELAY", "MIX", 0, 100, 35, K_PCT},
    {"MOD DELAY 1", "MOD D1", 0, 100, 0, K_PCT}, {"MOD DELAY 2", "MOD D2", 0, 100, 0, K_PCT}, {"CHI MUOVE", "CHI", 0, 1, 0, K_DMS}, {"SCAMBIO", "SCAMBIO", 0, 100, 40, K_PCT},
    {"DRIVE", "DRIVE", 0, 100, 25, K_PCT}, {"MIX DRIVE", "MIX", 0, 100, 20, K_PCT}, {"TONO", "TONO", 0, 100, 60, K_PCT}, {"RETROAZIONE", "RETRO", 0, 100, 0, K_TFB},
    {"MANI", "MANI", 0, 100, 40, K_ARATE}, {"DURATA", "DURATA", 0, 100, 50, K_ALEN}, {"CASO TUNE", "CASO", 0, 100, 0, K_CENT}, {"DERIVA", "DERIVA", 0, 100, 25, K_CENT},
    {"VOLUME", "VOLUME", 0, 100, 70, K_PCT}, {"LARGHEZZA", "LARGH", 0, 100, 60, K_PCT}, {"TASTI", "TASTI", 0, 2, 0, K_MODE}, {"-", "-", 0, 0, 0, K_PCT},
};
static int16_t par[NP];
static uint8_t edited;

/* ---- the settings (not in the presets) */
#define SET_VER 1u
#define SET_MAGIC 0x5443544Fu                           /* "OTCT" */
#define SET_OLD 16u                                     /* 0.1's settings: the first 16 bytes of these */
static struct {
    uint8_t ver, cur, oct, rx, light, big, keep, voices, autop, usb_mode, usb_auto, bt_mode, bt_auto, bt_dev_ok, bt_dev_rand, rs;
    uint8_t bt_dev_addr[6];                             /* 0.2: the controller remembered, the radio's trims as stock left them */
    char bt_dev_name[22];
    uint8_t bt_kept[112], rs2[36];
} store;
static uint32_t set_dirty, t_set;
static void settings_touch(void) { set_dirty = 1; t_set = fm1_ms; }
#define OCT_SEMI ((int32_t)store.oct * 12 - 36)

/* ---- who holds each voice */
static uint8_t hold_mask, key_mask, auto_mask, midi_mask, auto_on;
static uint8_t ctl_mask, v_mute, v_solo;                /* 0.2, the controllers: their hands; MUTE and SOLO (not saved) */
static int32_t bend_ct;                                 /* the pitch strip, cents */
static uint8_t vel[NV], press = 0;                      /* velocity 1..127; the channel's pressure */
static int32_t note_ov[NV];                             /* NOTE modes: the voice's note, Q16; else -1 */
static uint8_t note_of[NV], note_key[NV], note_down[NV], pedal;
static uint32_t note_t[NV], note_seq;
static int16_t caso[NV];                                /* CASO TUNE: this touch's cents */

static int32_t cent_q16(int32_t c) { return c * 16384 / 25; }
static uint32_t log_hz16(uint32_t v, uint32_t lo16, uint32_t oct10)   /* lo (Hz/16... Q4) up by oct10 tenths of octave over 0..100 */
{
    return (uint32_t)(((uint64_t)lo16 * exp2_q16((int32_t)(v * oct10 * 6554u / 100u))) >> 16);
}
static uint32_t lfo_mhz(uint32_t v) { return log_hz16(v, 20u, 125u); }       /* 0.02 .. 116 Hz, in mHz */
static uint32_t dt_ms(uint32_t v) { return log_hz16(v, 4u * 16u, 85u) / 16u; }   /* 4 .. 1448 ms */
static uint32_t env_ms(uint32_t v) { return log_hz16(v, 48u, 132u) / 16u; }  /* 3 ms .. 28 s */

static uint32_t sil_t;                                  /* SILENZIO: the delays let their echoes go for a moment */
static void engine_gates(void)
{
    uint32_t v;
    uint32_t on = hold_mask | key_mask | auto_mask | midi_mask | ctl_mask;
    for (v = 0; v < NV; v++) {
        int32_t g = 0;
        if (par[P_MODE]) { if (note_down[v]) g = 12000 + vel[v] * 163; }
        if (on >> v & 1u) { g = (hold_mask | key_mask | auto_mask) >> v & 1u ? 32767 : 12000 + vel[v] * 163; }
        if (g && press) { g += press * 80; }
        v_gate[v] = g > 32767 ? 32767 : g;
    }
}
static void engine_update(void)
{
    uint32_t v, p;
    for (v = 0; v < NV; v++) {
        int32_t c = par[P_TUNE + v] + caso[v], n;
        if (par[P_MODE] && note_ov[v] >= 0) n = note_ov[v];
        else n = cent_q16(c) + (OCT_SEMI << 16);
        if (bend_ct) n += cent_q16(bend_ct);
        if (n < 0) n = 0;
        if (n > (130 << 16)) n = 130 << 16;
        eng.note[v] = n;
        eng.lvl[v] = (v_mute >> v & 1u) || (v_solo && !(v_solo >> v & 1u)) ? 0 : par[P_LVL + v] * par[P_LVL + v] * 32767 / 10000;
        eng.mod[v] = par[P_MOD + v] * 32767 / 100;
    }
    for (p = 0; p < NPR; p++) {
        uint32_t ms = env_ms((uint32_t)par[P_TIME + p]);
        eng.sharp[p] = par[P_SHARP + p] * 32767 / 100;
        eng.touch[p] = (uint8_t)par[P_TOUCH + p]; eng.src[p] = (uint8_t)par[P_SRC + p];
        /* a tick is 0.7256 ms: k = 1 - e^-(tick / tau), tau = ms / 3; the release twice as long */
        eng.ka[p] = (int32_t)(36520000u / (ms + 1u)); if (eng.ka[p] > 8000000) eng.ka[p] = 8000000;
        eng.kr[p] = (int32_t)(18260000u / (ms + 1u)); if (eng.kr[p] > 6000000) eng.kr[p] = 6000000;
        if (eng.ka[p] < 1) eng.ka[p] = 1;
        if (eng.kr[p] < 1) eng.kr[p] = 1;
    }
    for (p = 0; p < 2u; p++) {
        eng.lfo_inc[p] = (uint32_t)(((uint64_t)lfo_mhz((uint32_t)par[P_LFA + p]) * 99729u) >> 10);
        eng.dt14[p] = (int32_t)(dt_ms((uint32_t)par[P_D1 + p]) * 722534u);      /* ms * 44.1 * 2^14 */
        eng.dm[p] = par[P_DM1 + p] * par[P_DM1 + p] * 32767 / 10000;
    }
    eng.lfo_join = (uint8_t)par[P_LFJ];
    eng.vib = par[P_VIB] * par[P_VIB] * 393216 / 10000;                          /* up to six semitones */
    eng.drift = par[P_DRIFT] * par[P_DRIFT] * 98304 / 10000;                     /* up to a semitone and a half */
    eng.dself = (uint8_t)par[P_DMS];
    eng.dfb = sil_t ? 0 : par[P_DFB] * 32767 / 100; eng.dmix = par[P_DMIX] * 32767 / 100; eng.dx = par[P_DX] * 32767 / 100;
    eng.drv = 4096 + par[P_DRV] * par[P_DRV] * 10;                               /* x1 .. x25.4 */
    eng.dbias = par[P_DRV] * 49;
    eng.dmk = 24576 - par[P_DRV] * 98;
    eng.dwet = par[P_DWET] * 32767 / 100;
    {   /* TONO: 250 Hz .. 16 kHz, one pole: 1 - e^(-2 pi f / fs) */
        uint32_t a = log_hz16((uint32_t)par[P_TONE], 250u, 60u) * 13471u / 1000u;   /* 2 pi / fs / ln 2, Q16 */
        eng.tone = 32767 - (int32_t)(exp2_q16(-(int32_t)a) >> 1);
        if (eng.tone < 200) eng.tone = 200;
    }
    eng.tfb = par[P_TFB] * par[P_TFB] * 32767 / 10000;
    eng.vol = par[P_VOL] * par[P_VOL] * 64000 / 10000;
    eng.wide = par[P_WIDE] * 32767 / 100;
    eng.voices = store.voices == 4u ? 4u : 8u;
    engine_gates();
}
VFAST static void app_audio(int32_t *out, uint32_t n) { octo_audio(out, n); }

/* ---- text */
static char *cat(char *e, const char *s) { while (*s) *e++ = *s++; *e = 0; return e; }
static char *cat_u(char *e, uint32_t v)
{
    char b[12]; uint32_t n = 0;
    do { b[n++] = (char)('0' + v % 10u); v /= 10u; } while (v);
    while (n) *e++ = b[--n];
    *e = 0; return e;
}
static char *cat_dec(char *e, uint32_t v, uint32_t d)   /* v / 10^d */
{
    uint32_t q = 1, k;
    for (k = 0; k < d; k++) q *= 10u;
    e = cat_u(e, v / q);
    if (d) { *e++ = ','; v %= q; for (k = 0; k < d; k++) { q /= 10u; *e++ = (char)('0' + v / q % 10u); } *e = 0; }
    return e;
}
static char *cat_ms(char *e, uint32_t ms) { if (ms < 1000u) return cat(cat_u(e, ms), " ms"); return cat(cat_dec(e, ms < 10000u ? ms / 10u : ms / 100u, ms < 10000u ? 2u : 1u), " s"); }
static const char NN[12][3] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
static char *cat_note(char *e, int32_t c)              /* cents to "A2 -13" */
{
    int32_t n = (c + 50) / 100, d = c - n * 100;
    e = cat(e, NN[n % 12]);
    e = cat_u(e, (uint32_t)(n / 12 > 0 ? n / 12 - 1 : 0));
    if (d) { *e++ = ' '; *e++ = d > 0 ? '+' : '-'; e = cat_u(e, (uint32_t)(d > 0 ? d : -d)); }
    *e = 0; return e;
}
static uint32_t cent_hz100(int32_t c)                  /* hundredths of a Hz */
{
    return (uint32_t)(((uint64_t)44000u * exp2_q16((cent_q16(c) - (69 << 16)) / 12)) >> 16);
}
static const char *const TOUCHN[3] = {"FM", "RING", "LOGICA"};
static const char *const SRCN[4] = {"COPPIA", "VICINA", "LFO", "TUTTI"};
static const char *const JOINN[3] = {"SOMMA", "PRODOTTO", "LOGICA"};
static const char *const MODEN[3] = {"ORGANICO", "NOTE 4", "NOTE 8"};
static const char *const DMSN[2] = {"LFO", "IL SUONO"};
static void value_text(uint32_t p, char *s, int full)
{
    int32_t v = par[p];
    char *e = s;
    switch (PD[p].kind) {
    case K_TUNE: v += OCT_SEMI * 100; if (v < 0) v = 0;
        if (full) { e = cat_note(e, v); e = cat(e, "  "); { uint32_t h = cent_hz100(v); e = h < 100000u ? cat_dec(e, h, 2) : cat_dec(e, h / 10u, 1); } cat(e, " Hz"); }
        else cat_note(e, v);
        break;
    case K_TOUCH: cat(e, TOUCHN[v]); break;
    case K_SRC: cat(e, SRCN[v]); break;
    case K_JOIN: cat(e, full || v != 1 ? JOINN[v] : "PROD"); break;
    case K_MODE: cat(e, full || v ? MODEN[v] : "ORGAN"); break;
    case K_DMS: cat(e, full || !v ? DMSN[v] : "SUONO"); break;
    case K_TIME: case K_ALEN: cat_ms(e, p == P_ALEN ? env_ms((uint32_t)v) * 2u + 60u : env_ms((uint32_t)v)); break;
    case K_LFO: { uint32_t m = lfo_mhz((uint32_t)v); e = m < 1000u ? cat_dec(e, m / 10u, 2) : m < 10000u ? cat_dec(e, m / 100u, 1) : cat_u(e, m / 1000u); cat(e, full ? " Hz" : "Hz"); } break;
    case K_DT: cat_ms(e, dt_ms((uint32_t)v)); break;
    case K_CENT: { uint32_t c = p == P_DRIFT ? (uint32_t)(v * v) * 150u / 10000u : (uint32_t)(v * v) * 1200u / 10000u; if (c || !v) e = cat_u(e, c); else e = cat(e, "<1"); cat(e, full ? " cent" : " c"); } break;
    case K_VIB: { uint32_t c = (uint32_t)(v * v) * 600u / 10000u; e = cat_u(e, c); cat(e, full ? " cent" : " c"); } break;
    case K_ARATE: if (!v) cat(e, "FERME"); else { cat(cat_u(e, (uint32_t)v), "%"); } break;
    default: cat(cat_u(e, (uint32_t)v), "%"); break;
    }
}

/* ---- the presets: 48 of 256 bytes, then a sector of settings */
#define NPRESET 48u
#define PREC_SIZE 256u
#define PREC_MAGIC 0x4Fu
typedef struct { uint8_t magic, ver, np, used; char name[12]; int16_t p[NP]; uint8_t hold, pad[3]; uint32_t crc; } prec_t;
static prec_t pr[NPRESET];
static uint32_t cur_preset, save_sectors, save_pending, t_save, t_cur, user_locked;
static uint32_t crc_of(const uint8_t *p, uint32_t n)
{
    uint32_t c = 0xFFFFFFFFu, k;
    while (n--) { c ^= *p++; for (k = 0; k < 8u; k++) c = c & 1u ? (c >> 1) ^ 0xEDB88320u : c >> 1; }
    return ~c;
}
static uint32_t prec_crc(const prec_t *r) { return crc_of((const uint8_t *)r, sizeof *r - 4u); }

#define H(n) ((n) * 100)
typedef struct { const char *name; int16_t t[8]; uint8_t l[8], m[8], sh[4], tc[4], sr[4], tm[4], fx[24], hold; } fact_t;
/*  fx: LFA LFB LFJ VIB | D1 D2 DFB DMIX | DM1 DM2 DMS DX | DRV DWET TONE TFB | ADENS ALEN ARND DRIFT | VOL WIDE MODE - */
static const fact_t FACT[] = {
    {"ABISSO", {2900, 2907, 3600, 3611, 4100, 4095, 4800, 5312}, {80, 80, 70, 70, 55, 55, 45, 40}, {32, 26, 41, 29, 44, 36, 29, 51}, {47, 42, 32, 27}, {0, 0, 0, 0}, {0, 1, 0, 3}, {72, 72, 70, 75},
     {28, 33, 0, 0, 74, 82, 55, 45, 12, 18, 0, 50, 44, 55, 60, 0, 45, 72, 0, 35, 70, 65, 0, 0}, 0x07},
    {"PRIMO TOCCO", {3300, 3302, 4000, 3998, 4500, 4507, 5200, 5196}, {75, 75, 70, 70, 65, 65, 60, 60}, {0, 0, 0, 0, 0, 0, 0, 0}, {42, 42, 32, 32}, {0, 0, 0, 0}, {0, 0, 0, 0}, {52, 52, 52, 52},
     {30, 36, 0, 0, 62, 74, 40, 30, 0, 0, 0, 40, 34, 40, 72, 0, 40, 50, 0, 20, 70, 60, 0, 0}, 0},
    {"BRACCIA", {3100, 3112, 3800, 4333, 5016, 5500, 6217, 6950}, {70, 70, 65, 60, 55, 50, 42, 36}, {65, 58, 75, 55, 70, 80, 58, 90}, {52, 67, 37, 47}, {0, 0, 0, 0}, {0, 1, 1, 3}, {60, 64, 58, 66},
     {41, 47, 1, 0, 70, 79, 62, 40, 20, 26, 1, 60, 54, 60, 67, 12, 55, 60, 15, 40, 66, 75, 0, 0}, 0x15},
    {"ANELLI", {3850, 4550, 4100, 5230, 4700, 5987, 3400, 5121}, {70, 70, 70, 70, 65, 65, 75, 60}, {100, 87, 100, 100, 100, 100, 87, 100}, {27, 32, 27, 37}, {1, 1, 1, 1}, {0, 0, 1, 0}, {48, 55, 60, 52},
     {35, 52, 1, 5, 66, 78, 58, 45, 10, 6, 0, 50, 36, 45, 77, 0, 60, 45, 10, 25, 72, 70, 0, 0}, 0x03},
    {"CIRCUITO", {2400, 3105, 3600, 4310, 4210, 5520, 4801, 6040}, {70, 70, 62, 62, 55, 55, 50, 50}, {100, 58, 100, 80, 87, 100, 65, 100}, {62, 47, 82, 52}, {2, 2, 2, 2}, {0, 1, 2, 0}, {25, 30, 20, 35},
     {55, 63, 2, 0, 48, 57, 50, 35, 8, 14, 0, 35, 59, 65, 70, 0, 70, 30, 25, 10, 64, 80, 0, 0}, 0x05},
    {"MAREA LENTA", {3600, 4300, 4800, 5200, 5500, 6000, 6400, 6700}, {75, 65, 60, 58, 52, 46, 42, 36}, {12, 14, 17, 12, 19, 17, 22, 24}, {16, 13, 8, 8}, {0, 0, 0, 0}, {2, 2, 2, 2}, {80, 82, 78, 84},
     {18, 24, 0, 6, 80, 90, 60, 50, 8, 12, 0, 70, 21, 20, 62, 0, 65, 78, 0, 22, 72, 80, 0, 0}, 0x0F},
    {"MOTORI", {2100, 2109, 2400, 2392, 2807, 2795, 3310, 3300}, {80, 80, 75, 75, 65, 65, 55, 55}, {51, 44, 58, 55, 65, 61, 72, 70}, {100, 92, 100, 97}, {0, 0, 0, 0}, {2, 0, 2, 0}, {58, 62, 55, 60},
     {62, 66, 0, 0, 30, 41, 60, 35, 20, 25, 0, 50, 74, 80, 54, 10, 45, 60, 5, 45, 60, 65, 0, 0}, 0x05},
    {"FANTASMI", {5700, 5731, 6400, 6388, 6900, 6957, 7600, 7560}, {50, 50, 46, 46, 42, 42, 38, 38}, {80, 70, 87, 75, 94, 84, 100, 90}, {22, 22, 27, 22}, {0, 1, 0, 1}, {0, 0, 1, 1}, {70, 74, 76, 78},
     {38, 29, 1, 14, 76, 86, 78, 65, 25, 32, 1, 80, 32, 37, 57, 0, 50, 66, 30, 55, 74, 100, 0, 0}, 0x11},
    {"CAMPANE SUB", {4800, 6731, 5500, 7514, 6000, 8269, 3600, 6217}, {65, 30, 60, 28, 55, 26, 78, 30}, {54, 0, 50, 0, 48, 0, 46, 0}, {8, 8, 8, 8}, {0, 0, 0, 0}, {0, 0, 0, 0}, {38, 42, 45, 50},
     {30, 36, 0, 0, 68, 80, 55, 45, 0, 5, 0, 60, 18, 20, 82, 0, 62, 40, 0, 8, 74, 75, 0, 0}, 0},
    {"RETROAZIONE", {2700, 3414, 3933, 4650, 4900, 5611, 6100, 6800}, {75, 70, 65, 60, 50, 48, 40, 36}, {58, 72, 87, 65, 100, 80, 94, 100}, {57, 52, 67, 72}, {0, 1, 0, 2}, {3, 3, 3, 3}, {55, 60, 50, 58},
     {44, 58, 1, 0, 52, 71, 70, 45, 30, 40, 1, 70, 64, 70, 62, 45, 55, 52, 20, 50, 58, 80, 0, 0}, 0x05},
    {"DISTORTO", {2850, 2862, 3550, 3561, 4050, 4038, 4750, 4766}, {80, 80, 72, 72, 60, 60, 55, 55}, {29, 36, 44, 32, 41, 51, 58, 44}, {72, 82, 62, 77}, {0, 0, 1, 0}, {0, 1, 0, 0}, {45, 50, 55, 48},
     {33, 48, 0, 0, 58, 69, 50, 35, 10, 0, 0, 40, 99, 100, 67, 8, 45, 55, 0, 30, 50, 65, 0, 0}, 0x03},
    {"SCIAME", {5200, 5213, 5188, 5229, 5171, 5246, 5154, 5262}, {52, 52, 52, 52, 52, 52, 52, 52}, {22, 26, 29, 23, 32, 28, 35, 30}, {37, 32, 42, 34}, {0, 0, 0, 0}, {1, 1, 1, 1}, {66, 66, 66, 66},
     {50, 57, 0, 8, 22, 28, 45, 40, 35, 45, 0, 60, 39, 45, 64, 0, 60, 58, 12, 60, 68, 100, 0, 0}, 0x55},
    {"COPPIE NOTE", {4800, 4807, 4800, 5500, 4800, 6000, 4800, 6012}, {75, 60, 75, 45, 75, 40, 75, 38}, {29, 22, 29, 26, 32, 23, 29, 29}, {47, 47, 47, 47}, {0, 0, 0, 0}, {0, 0, 0, 0}, {40, 40, 40, 40},
     {40, 46, 0, 4, 64, 75, 42, 35, 0, 0, 0, 50, 39, 45, 72, 0, 40, 50, 0, 15, 70, 70, 1, 0}, 0},
    {"OTTO NOTE", {4800, 4805, 4796, 4803, 4794, 4807, 4798, 4802}, {68, 68, 68, 68, 68, 68, 68, 68}, {17, 17, 17, 17, 17, 17, 17, 17}, {57, 57, 57, 57}, {0, 0, 0, 0}, {2, 2, 2, 2}, {45, 45, 45, 45},
     {52, 44, 0, 3, 60, 71, 38, 30, 0, 0, 0, 40, 39, 45, 67, 0, 40, 50, 0, 12, 68, 60, 2, 0}, 0},
    {"RELITTO", {2200, 3127, 2950, 4418, 3700, 5333, 4444, 6666}, {80, 50, 72, 45, 64, 40, 55, 30}, {87, 44, 100, 51, 100, 58, 100, 65}, {42, 57, 52, 82}, {1, 2, 0, 1}, {1, 0, 3, 2}, {74, 70, 78, 66},
     {12, 21, 1, 2, 84, 97, 82, 60, 28, 16, 1, 90, 62, 63, 52, 18, 50, 80, 35, 70, 62, 90, 0, 0}, 0x05},
    {"RESPIRO", {3600, 3607, 4300, 4295, 4800, 4811, 5100, 5088}, {75, 70, 66, 62, 58, 54, 50, 46}, {30, 0, 30, 0, 30, 0, 30, 0}, {20, 20, 14, 14}, {0, 0, 0, 0}, {2, 2, 2, 2}, {68, 70, 72, 74},
     {33, 26, 0, 3, 72, 83, 58, 50, 14, 10, 0, 55, 28, 28, 62, 0, 80, 62, 0, 28, 72, 75, 0, 0}, 0},
};
#define NFACT (sizeof FACT / sizeof FACT[0])
static void prec_factory(uint32_t i)
{
    prec_t *r = &pr[i];
    uint32_t k;
    memset(r, 0, sizeof *r);
    if (i >= NFACT) return;
    r->magic = PREC_MAGIC; r->ver = 1; r->np = NP; r->used = 1;
    for (k = 0; k < 11u && FACT[i].name[k]; k++) r->name[k] = FACT[i].name[k];
    for (k = 0; k < 8u; k++) { r->p[P_TUNE + k] = FACT[i].t[k]; r->p[P_LVL + k] = FACT[i].l[k]; r->p[P_MOD + k] = FACT[i].m[k]; }
    for (k = 0; k < 4u; k++) { r->p[P_SHARP + k] = FACT[i].sh[k]; r->p[P_TOUCH + k] = FACT[i].tc[k]; r->p[P_SRC + k] = FACT[i].sr[k]; r->p[P_TIME + k] = FACT[i].tm[k]; }
    for (k = 0; k < 24u; k++) r->p[P_LFA + k] = FACT[i].fx[k];
    r->hold = FACT[i].hold;
}
static void prec_clamp(prec_t *r)
{
    uint32_t k;
    r->name[11] = 0;
    for (k = 0; k < NP; k++) { if (r->p[k] < PD[k].lo) r->p[k] = PD[k].lo; if (r->p[k] > PD[k].hi) r->p[k] = PD[k].hi; }
}
#define SET_OFF 0x3000u
#define EMPTY_MARK 0xE5u                                /* a place emptied on purpose: its factory preset does not come back */
static void user_look(void)                             /* GRANA's user bank so long that it reaches these sectors: leave them alone */
{
    uint32_t h[2] = {0, 0};
    user_locked = 0;
    if (!flash_peek(0x9B000u, h, sizeof h) && h[0] == 0x424E5247u && h[1] > 260u * 1024u && h[1] <= 276u * 1024u) user_locked = 1;
}
static void presets_load(void)
{
    uint32_t i, h[3];
    user_look();
    for (i = 0; i < NPRESET; i++) {
        prec_t *r = &pr[i];
        if (user_locked || user_read(i * PREC_SIZE, r, sizeof *r) || r->magic != PREC_MAGIC || r->ver != 1u || r->np != NP || r->crc != prec_crc(r)) { prec_factory(i); continue; }
        if (r->used == EMPTY_MARK) { memset(r, 0, sizeof *r); continue; }
        prec_clamp(r);
    }
    memset(&store, 0, sizeof store);
    if (user_locked || user_read(SET_OFF, h, sizeof h) || h[0] != SET_MAGIC || (h[1] != sizeof store && h[1] != SET_OLD) || user_read(SET_OFF + 12u, &store, h[1]) ||
        crc_of((const uint8_t *)&store, h[1]) != h[2] || store.ver != SET_VER) {
        memset(&store, 0, sizeof store);
        store.ver = SET_VER; store.oct = 3; store.big = 1; store.voices = 8;
    }
    if (store.oct > 6u) store.oct = 3;
    if (store.rx > 16u) store.rx = 0;
    if (store.light > 2u) store.light = 0;
    store.bt_mode &= 3u; store.usb_mode &= 3u; store.bt_dev_name[21] = 0;
    cur_preset = store.cur % NPRESET;
    if (!pr[cur_preset].used) cur_preset = 0;
}
static void presets_flush(void)
{
    uint32_t s, j;
    for (s = 0; s < 3u; s++) {
        if (!(save_sectors >> s & 1u) || user_locked || user_erase(s * 4096u)) continue;
        for (j = s * 16u; j < s * 16u + 16u; j++) {
            prec_t r = pr[j];
            if (!r.used && j >= NFACT) continue;
            r.magic = PREC_MAGIC; r.ver = 1; r.np = NP;
            if (!r.used) r.used = EMPTY_MARK;
            r.crc = prec_crc(&r);
            user_write(j * PREC_SIZE, &r, sizeof r);
        }
    }
    save_sectors = 0;
}
static void set_save(void)
{
    uint32_t h[3];
    if (user_locked) return;
    store.ver = SET_VER;
    h[0] = SET_MAGIC; h[1] = sizeof store; h[2] = crc_of((const uint8_t *)&store, sizeof store);
    if (user_erase(SET_OFF)) return;
    user_write(SET_OFF, h, sizeof h);
    user_write(SET_OFF + 12u, &store, sizeof store);
}
static const char *preset_name(uint32_t i) { return pr[i].used ? (pr[i].name[0] ? pr[i].name : "SENZA NOME") : "VUOTO"; }

static uint32_t rnd_s = 0x2545F491u;
static uint32_t rnd(void) { rnd_s ^= rnd_s << 13; rnd_s ^= rnd_s >> 17; rnd_s ^= rnd_s << 5; return rnd_s; }

#include "octo_ui.c"
#include "octo_panel.c"
