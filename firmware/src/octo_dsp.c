/* SPDX-License-Identifier: GPL-3.0-only */
/* OCTO's sound. Included by octo.c. Integers only: phases 2^32 a turn, levels Q15, envelopes Q30.
 *
 *   eight free generators in four pairs. Each: a triangle bent toward a square (FORMA), an envelope slow as a hand on
 *   a metal plate (TEMPO), a level, an amount of modulation. What a pair receives (SORGENTE): each other, the pair
 *   beside, the double LFO, the whole instrument. What it does with it (INCROCIO): FM, ring, or bit logic (XOR of
 *   8-bit words). A total feedback bends every pitch with the sum of all.
 *   two delays that feed each other, their times moved by the LFO or by the sound itself; a distortion after them.
 *
 * Every 32 frames (a tick) the slow things move: envelopes, drift, vibrato, the delays' targets. */
#define NV 8u
#define NPR 4u
#define TICK 32u

VAI static inline int32_t log2_q16(uint32_t x)                 /* log2 x, Q16; x > 0 */
{
    int32_t n = 31;
    uint32_t i, f;
    if (!x) return -(32 << 16);
    while (!(x & 0x80000000u)) { x <<= 1; n--; }
    i = (x >> 23) & 255u;
    f = (x >> 15) & 255u;
    return (n << 16) + (int32_t)(LOG2_T[i] + (((LOG2_T[i + 1u] - LOG2_T[i]) * f) >> 8));
}
VAI static inline uint32_t exp2_q16(int32_t y)                 /* 2^(y / 65536), Q16 */
{
    int32_t i = y >> 16;
    uint32_t f = (uint32_t)y & 0xFFFFu, k = f >> 8, r = f & 255u, m;
    m = EXP2_T[k] + (((EXP2_T[k + 1u] - EXP2_T[k]) * r) >> 8);
    if (i >= 15) return 0xFFFFFFFFu;
    if (i >= 0) return m << i;
    if (i <= -31) return 0;
    return m >> (-i);
}
VAI static inline int32_t sin_q15(uint32_t ph)
{
    uint32_t i = ph >> 22, f = (ph >> 6) & 0xFFFFu;
    int32_t a = SIN_T[i], b = SIN_T[i + 1u];
    return a + (((b - a) * (int32_t)f) >> 16);
}
VAI static inline int32_t clampi(int32_t x, int32_t m) { return x > m ? m : x < -m ? -m : x; }
VAI static inline int32_t mul15(int32_t a, int32_t b) { return (int32_t)(((int64_t)a * b) >> 15); }
VAI static inline int32_t tri15(uint32_t ph)                   /* a triangle, +-32767 */
{
    int32_t t = (int32_t)(ph >> 15);
    if (t > 65535) t = 131071 - t;
    return t - 32768 + (t < 32768);
}
/* 1.5 x - 0.5 x^3 for |x| <= 1, then flat: slope 1.5 at 0 */
VAI static inline int32_t bend15(int32_t x)
{
    x = clampi(x, 32767);
    return ((49152 - ((x * x) >> 16)) * x) >> 15;
}
/* the same with slope 1: straight for soft sounds, +-1 from +-1.5 on */
VAI static inline int32_t soft15(int32_t x) { return bend15(clampi(x, 65536) * 2 / 3); }
#define INC_A4 42852281u                                       /* 440 Hz at 44100 */
VAI static inline int32_t inc_of(int32_t note_q16)             /* a note (MIDI, Q16) -> phase step a frame */
{
    return (int32_t)(((uint64_t)INC_A4 * exp2_q16((note_q16 - (69 << 16)) / 12)) >> 16);
}

enum { TC_FM, TC_RING, TC_LOGIC };
enum { SR_PART, SR_NEXT, SR_LFO, SR_ALL };

/* ---- what the knobs ask (written by the main loop, whole words) */
static struct {
    int32_t note[NV];                              /* Q16 semitones */
    int32_t lvl[NV], mod[NV];                      /* Q15 */
    int32_t sharp[NPR];
    uint8_t touch[NPR], src[NPR];
    int32_t ka[NPR], kr[NPR];                      /* a tick's step toward the target, Q24 */
    uint32_t lfo_inc[2];
    uint8_t lfo_join, dself;
    int32_t vib, drift;                            /* Q16 semitones */
    int32_t dt14[2], dm[2], dfb, dx, dmix;         /* the delays: times Q14 frames, depths Q15 */
    int32_t drv, dbias, dmk, dwet, tone, tfb;
    int32_t vol, wide;
    uint8_t voices;                                /* 4 or 8 */
} eng;
static volatile int32_t v_gate[NV];                /* the hand's pressure on each sensor, Q15 (0: off) */

static struct { uint32_t ph; int32_t inc, env, envd, amp, raw, out; uint32_t dph; int32_t mdc; } vo[NV];
static uint32_t lf_ph[2];
static int32_t lf_now, sum_now, sum_dc;
#define DL_N 65536u
static int16_t dl[2][DL_N] POOL;                   /* two lines of 1.48 s */
static uint32_t dl_w;
static int32_t dl_t[2], dl_swing, dl_dirt[2];
static int32_t tn[2], dc_[2], lim_env;
static uint32_t gov, gov_calm, audio_us, lim_hits;
static int32_t amp_shed[NV];

/* ---- what the screen looks at */
static int8_t scope[2][256];
static volatile uint32_t scope_w;
static volatile int32_t vis_lfo, vis_env[NV], vis_lvl[2];

VFAST static void octo_tick(void)
{
    uint32_t v;
    int32_t vib = mul15(lf_now, eng.vib);
    for (v = 0; v < NV; v++) {
        uint32_t p = v >> 1;
        int32_t tgt = v < eng.voices ? v_gate[v] << 15 : 0, e = vo[v].env, k, dr, d;
        k = tgt > e ? eng.ka[p] : eng.kr[p];
        d = (int32_t)(((int64_t)(tgt - e) * k) >> 24);
        if (d < 64 && d > -64) d = tgt > e ? 64 : -64;   /* (it always arrives) */
        if ((tgt == 0 && e < (1 << 15)) || (tgt - e < 65 && tgt - e > -65)) { vo[v].env = tgt; vo[v].envd = 0; }   /* (under -90 dB: the end) */
        else vo[v].envd = d / (int32_t)TICK;
        vis_env[v] = vo[v].env >> 15;
        vo[v].dph += 97391u * (3u + v);            /* the drift: each its own slow wander */
        dr = (sin_q15(vo[v].dph) * 5 + sin_q15(vo[v].dph * 3u + v * 0x23456789u) * 3) >> 3;
        vo[v].inc = inc_of(eng.note[v] + mul15(dr, eng.drift) + vib);
        amp_shed[v] = gov >= 2u && v >= 4u ? 0 : eng.lvl[v];
    }
    {   /* the delays' times: moved by the LFO, or by the sound */
        int32_t by = eng.dself ? clampi(dl_dirt[0] + dl_dirt[1], 32767) : lf_now;
        dl_swing += ((by - dl_swing) * 410) >> 15;
    }
    vis_lfo = lf_now;
}

VFAST static void octo_audio(int32_t *out, uint32_t n)
{
    static uint32_t tick;
    static uint32_t sc_d;
    uint32_t t0 = VTICKS(), i, v, over = gov == 0u;
    int32_t pl = 0;
    for (i = 0; i < n; i++) {
        int32_t po[NPR], l, r, a, b, tap[2], dry[2], y[2], src_all;
        uint32_t c;
        if (!(tick++ & (TICK - 1u))) octo_tick();
        /* the double LFO */
        lf_ph[0] += eng.lfo_inc[0]; lf_ph[1] += eng.lfo_inc[1];
        a = tri15(lf_ph[0]); b = tri15(lf_ph[1]);
        lf_now = eng.lfo_join == 0u ? (a + b) >> 1 : eng.lfo_join == 1u ? (a * b) >> 15 : ((lf_ph[0] ^ lf_ph[1]) >> 31 ? 26000 : -26000);
        src_all = sum_now;
        for (v = 0; v < NPR; v++) po[v] = 0;
        for (v = 0; v < NV; v++) {
            uint32_t p = v >> 1, ph;
            int32_t e = vo[v].env, src, m, step, x, fm, sh;
            if ((!e && !vo[v].envd) || (gov >= 2u && v >= 4u && !vo[v].amp)) { vo[v].raw = vo[v].out = 0; continue; }
            e += vo[v].envd; vo[v].env = e;
            vo[v].amp += ((amp_shed[v] - vo[v].amp) * 32 + (amp_shed[v] > vo[v].amp ? 32767 : 0)) >> 15;
            m = eng.mod[v];
            switch (eng.src[p]) {
            case SR_PART: src = vo[v ^ 1u].raw; break;
            case SR_NEXT: { uint32_t o = (p ^ 1u) << 1; src = ((vo[o].raw + vo[o + 1u].raw) * 5) >> 3; } break;
            case SR_LFO:  src = lf_now; break;
            default:      src = src_all; break;
            }
            if (eng.touch[p] == TC_FM && eng.src[p] != SR_LFO) {      /* its middle kept at zero (3 Hz): two voices that stop each other start again */
                vo[v].mdc += src - (vo[v].mdc >> 11);
                src -= vo[v].mdc >> 11;
            }
            src = clampi(src, 32767);
            fm = (src_all * (eng.tfb >> 2)) >> 15;                    /* Q13 */
            if (eng.touch[p] == TC_FM) fm += (src * (((((m * m) >> 15) * 7) >> 2))) >> 15;
            step = vo[v].inc + (int32_t)(((int64_t)vo[v].inc * fm) >> 13);
            ph = vo[v].ph; sh = eng.sharp[p];
            {   /* two steps a frame: the hard FM stays cleaner */
                int32_t g = 6144 + ((sh * 14) >> 3), t;               /* Q12 */
                if (over) {
                    ph += (uint32_t)(step >> 1);
                    t = tri15(ph);
                    x = t + (((((bend15(clampi((t >> 3) * (g >> 4) >> 5, 32767)) * 13) >> 4) - t) * (sh >> 1)) >> 14);
                    ph += (uint32_t)(step - (step >> 1));
                    t = tri15(ph);
                    x = (x + t + (((((bend15(clampi((t >> 3) * (g >> 4) >> 5, 32767)) * 13) >> 4) - t) * (sh >> 1)) >> 14)) >> 1;
                } else {
                    ph += (uint32_t)step;
                    t = tri15(ph);
                    x = t + (((((bend15(clampi((t >> 3) * (g >> 4) >> 5, 32767)) * 13) >> 4) - t) * (sh >> 1)) >> 14);
                }
            }
            vo[v].ph = ph;
            vo[v].raw = (x * (e >> 15)) >> 15;
            if (eng.touch[p] == TC_RING) {
                int32_t rm = (x * src) >> 15;
                x = ((x * (32767 - ((m * 7) >> 3))) >> 15) + ((((rm * m) >> 15) * 13) >> 3);   /* (an eighth stays: with TUTTI alone it would fall silent for good) */
            } else if (eng.touch[p] == TC_LOGIC) {
                int32_t q = ((src >> 8) * m) >> 15;
                x = (((x >> 8) ^ q) * 256 * ((32767 - (m >> 2)) >> 7)) >> 8;
            }
            x = (x * (e >> 15)) >> 15;
            vo[v].out = x;
            po[p] += (x * vo[v].amp) >> 15;
        }
        {   /* the sum, for the feedbacks: its middle kept at zero */
            int32_t s = ((po[0] + po[1] + po[2] + po[3]) * 13) >> 5;
            sum_dc += (s - (sum_dc >> 10));
            sum_now = soft15(s - (sum_dc >> 10));
        }
        /* the pairs across the stereo field (LARGHEZZA) */
        {
            int32_t mid = ((po[0] + po[1] + po[2] + po[3]) * 13) >> 6, sd;
            sd = (13 * (po[0] - po[1]) + 5 * (po[2] - po[3])) >> 6;   /* 1 far left, 2 far right, 3 and 4 nearer */
            sd = mul15(sd, eng.wide);
            dry[0] = mid + sd; dry[1] = mid - sd;
        }
        /* the double delay */
        for (c = 0; c < 2u; c++) {
            int32_t tg = eng.dt14[c] + mul15(mul15(eng.dt14[c], eng.dm[c]), dl_swing), w, f, s0, s1;
            uint32_t at;
            if (tg < (48 << 14)) tg = 48 << 14;
            if (tg > (65400 << 14)) tg = 65400 << 14;
            dl_t[c] += (tg - dl_t[c]) >> 12;
            w = dl_t[c] >> 14; f = dl_t[c] & 16383;
            at = dl_w - (uint32_t)w;
            s0 = dl[c][at & (DL_N - 1u)]; s1 = dl[c][(at - 1u) & (DL_N - 1u)];
            tap[c] = s0 + (((s1 - s0) * f) >> 14);
        }
        for (c = 0; c < 2u; c++) {
            int32_t x, d;
            dl_dirt[c] = soft15(dry[c] + ((((tap[c] * (32767 - eng.dx)) >> 15) + ((tap[c ^ 1u] * eng.dx) >> 15)) * (eng.dfb >> 3) >> 12));
            x = dry[c] + ((tap[c] * eng.dmix) >> 15) - ((((dry[c] * 3) >> 3) * eng.dmix) >> 15);
            /* the distortion, off centre, darkened after */
            d = (int32_t)(((int64_t)x * eng.drv) >> 12) + eng.dbias;
            d = (soft15(d) * eng.dmk) >> 15;
            tn[c] += mul15(d - tn[c], eng.tone);
            x += mul15(tn[c] - x, eng.dwet);
            dc_[c] += x - (dc_[c] >> 10);
            y[c] = x - (dc_[c] >> 10);
        }
        dl[0][dl_w & (DL_N - 1u)] = (int16_t)dl_dirt[0];
        dl[1][dl_w & (DL_N - 1u)] = (int16_t)dl_dirt[1];
        dl_w++;
        l = mul15(y[0], eng.vol); r = mul15(y[1], eng.vol);
        {   /* a limiter at -1 dB: instant attack, 120 ms release */
            int32_t al = l < 0 ? -l : l, ar = r < 0 ? -r : r, pk = al > ar ? al : ar;
            if (pk > lim_env) lim_env = pk; else lim_env -= (lim_env >> 12) + 1;
            if (lim_env < 0) lim_env = 0;
            if (lim_env > 29205) {
                int32_t g = (int32_t)(29205u * 32768u / (uint32_t)lim_env);
                l = mul15(l, g); r = mul15(r, g);
                lim_hits++;
            }
            if (pk > pl) pl = pk;
        }
        l = clampi(l, 32767); r = clampi(r, 32767);
        out[2u * i] = l; out[2u * i + 1u] = r;
        if (!(sc_d++ & 1u)) { uint32_t w = scope_w & 255u; scope[0][w] = (int8_t)(l >> 8); scope[1][w] = (int8_t)(r >> 8); scope_w++; }
    }
    vis_lvl[0] = pl;
    audio_us = (VTICKS() - t0) / FM1_TICKS_PER_US;
    {   /* the governor: over 78 % of the block's time one step a frame, then the voices 5..8 fade; back after 0.7 s under 55 % */
        uint32_t lim = n * 1000u / 44u, pc = audio_us * 100u / (lim ? lim : 1u);
        static uint32_t wait;
        if (wait) wait--;
        if (pc > 78u && !wait) { if (gov < 2u) gov++; gov_calm = 0; wait = 12u; }
        else if (pc < 55u) { if (++gov_calm > 120u) { if (gov) gov--; gov_calm = 0; } }
        else gov_calm = 0;
    }
}
static void octo_init(void)
{
    uint32_t v;
    for (v = 0; v < NV; v++) { vo[v].ph = v * 0x1E7B1234u; vo[v].dph = v * 0x5EB851EBu; }
    dl_t[0] = eng.dt14[0]; dl_t[1] = eng.dt14[1];
}
