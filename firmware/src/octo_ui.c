/* SPDX-License-Identifier: GPL-3.0-only */
/* OCTO's screen: 240 x 240. A header (22 px), the picture (128 px), the four knobs in the FM-1's row (90 px).
 * The first six pages show the animal itself: an arm a voice, its tip above (or under) its knob. Included by octo.c. */
#define HDR_H 22
#define VIS_H 128
#define ROW_Y 150
#define ROW_H 90
#define C_TXT 0xF2F6F4
#define C_DM 0x7F929A
#define C_FAINT 0x3C4C54
#define C_BG0 0x060A0E
#define C_BG1 0x071319
#define C_WARN 0xFF5A4A
static const uint32_t PCOL[4] = {0xFF7D5C, 0xFFC94D, 0x3FE0C0, 0xA98CFF};   /* the pairs: coral, yolk, water, ink */

enum { PG_T1, PG_T2, PG_L1, PG_L2, PG_M1, PG_M2, PG_TIME, PG_SHAPE, PG_TOUCH, PG_SRC, PG_LFO, PG_DEL, PG_DMOD, PG_DIST, PG_AUTO, PG_AUD, PG_MIDI, PG_USB, PG_BT, PG_SYS, NPAGE };
static const char *const PAGE[NPAGE] = {"TUNE 1-4", "TUNE 5-8", "LEVEL 1-4", "LEVEL 5-8", "MOD 1-4", "MOD 5-8", "TEMPO", "FORMA", "INCROCIO", "SORGENTE",
    "LFO", "DELAY", "MOD DELAY", "DISTORSIONE", "MANI", "AUDIO", "MIDI", "USB", "BLUETOOTH", "SISTEMA"};
static const int8_t PBASE[NPAGE] = {0, 4, 8, 12, 16, 20, P_TIME, P_SHARP, P_TOUCH, P_SRC, P_LFA, P_D1, P_DM1, P_DRV, P_ADENS, P_VOL, -1, -1, -1, -1};
static uint32_t page, dirty_hdr, dirty_row, t_touch[4], last_knob, audio_max, gov_max, lim_seen;
static uint32_t save_mode, save_dest, t_savemode, t_savehold, name_cur;
static int32_t pend_preset = -1;
static uint32_t t_pend, t_lmsg;
static char save_name[13], lmsg[40];
static uint8_t gate_hist[240];
static uint32_t gate_w;

/* 0.2: the controllers' ports (octo_ports.c) */
static void port_text(uint32_t k, char *s, int full);
static uint32_t port_mark_of(uint32_t p);
static void draw_usb(void);
static void draw_bt(void);
#define IS_PORT (page == PG_USB || page == PG_BT)

static void say(const char *a, const char *b)
{
    char *e = cat(lmsg, a);
    if (b) cat(e, b);
    t_lmsg = fm1_ms ? fm1_ms : 1u;
    dirty_hdr = 1;
}
static uint32_t pair_of_knob(uint32_t k)               /* the colour of a knob on this page */
{
    if (page <= PG_M2) return PCOL[(k + (page & 1u) * 4u) >> 1];
    if (page <= PG_SRC) return PCOL[k];
    return 0x8FD6E8;
}

/* ---- the header */
static const uint16_t BATT_T[3] = {531, 561, 591};     /* M-VAVE's own thresholds on the ADC, from Felucca */
static uint32_t batt_level(void)
{
    static uint32_t lv;
    uint32_t r = batt_raw, up = 1, dn = 1, k;
    if (!r) return lv ? lv : 4u;
    for (k = 0; k < 3u; k++) { if (r >= BATT_T[k] + 4u) up = k + 2u; if (r + 4u >= BATT_T[k]) dn = k + 2u; }
    if (!lv) { lv = r >= BATT_T[2] ? 4u : r >= BATT_T[1] ? 3u : r >= BATT_T[0] ? 2u : 1u; return lv; }
    if (up > lv) lv = up; else if (dn < lv) lv = dn;
    return lv;
}
static uint32_t batt_state(void)
{
    uint32_t lv = batt_level(), u = batt_usb() ? 1u : 0u;
    return lv | u << 3 | (!u && lv == 1u ? (fm1_ms >> 9 & 1u) << 4 : 0u);
}
static void draw_batt(int32_t x, int32_t y)
{
    uint32_t st = batt_state(), lv = st & 7u, k, oc = 0x6C7E88;
    vg_rect(x, y, 20, 1, oc, 256); vg_rect(x, y + 9, 20, 1, oc, 256);
    vg_rect(x, y + 1, 1, 8, oc, 256); vg_rect(x + 19, y + 1, 1, 8, oc, 256);
    vg_rect(x + 20, y + 3, 2, 4, oc, 256);
    if (st & 8u) {
        uint32_t c = 0x5CE08A;
        vg_line((x + 11) * 16, (y + 1) * 16 + 8, (x + 7) * 16, (y + 5) * 16 + 8, c, 256);
        vg_line((x + 7) * 16, (y + 5) * 16 + 8, (x + 12) * 16, (y + 4) * 16 + 8, c, 256);
        vg_line((x + 12) * 16, (y + 4) * 16 + 8, (x + 8) * 16, (y + 8) * 16 + 8, c, 256);
        return;
    }
    for (k = 0; k < lv; k++) {
        uint32_t c = lv >= 3u ? 0x5CE08A : lv == 2u ? 0xFFB35C : C_WARN;
        if (lv == 1u && !(st & 16u)) c = 0x5A2A2A;
        vg_rect(x + 2 + (int32_t)k * 4, y + 2, 3, 6, c, 256);
    }
}
static void draw_header(void)
{
    char s[40], *e;
    uint32_t v;
    vg_begin(240, HDR_H, 0x081218);
    vg_rect(0, HDR_H - 1, 240, 1, 0x16272F, 256);
    if (lmsg[0]) {
        vg_clip(0, 0, 164, HDR_H);
        vg_text(6, 15, &F_SM, lmsg, 0xFFC94D, 256);
        vg_noclip();
    } else if (save_mode) {
        e = cat_u(cat(s, "SALVA IN "), save_dest + 1u);
        cat(e, pr[save_dest].used ? (t_savehold ? "  TIENI..." : "  TIENI SAVE") : "  VUOTO");
        vg_text(6, 15, &F_SM, s, pr[save_dest].used ? C_WARN : 0xFFC94D, 256);
        if (t_savehold) { uint32_t w = (fm1_ms - t_savehold) * 156u / 1000u; vg_rect(6, 18, (int32_t)(w > 156u ? 156u : w), 2, C_WARN, 256); }
    } else {
        uint32_t pi = pend_preset >= 0 ? (uint32_t)pend_preset : cur_preset;
        int32_t x = 6, pw = vg_text_w(&F_XS, PAGE[page]);
        e = cat_u(s, pi + 1u); *e++ = ' '; *e = 0;
        x = vg_text(x, 16, &F_SM, s, C_DM, 256);
        vg_clip(0, 0, 160 - pw, HDR_H);
        x = vg_text(x, 16, &F_SM, preset_name(pi), pend_preset >= 0 ? C_DM : C_TXT, 256);
        if (edited && pend_preset < 0) vg_disc((x + 4) * 16, 9 * 16, 32, 0xFFC94D, 256);
        vg_noclip();
        vg_text_al(164, 15, &F_XS, PAGE[page], pair_of_knob(0), 256, 2);
    }
    for (v = 0; v < NV; v++) {                          /* the eight voices */
        int32_t x = 171 + (int32_t)v * 5;
        vg_rect(x, 5, 3, 11, 0x1D2C34, 256);
        { int32_t h = vis_env[v] * 11 / 32767; if (h) vg_rect(x, 16 - h, 3, h, (v_mute >> v & 1u) || (v_solo && !(v_solo >> v & 1u)) ? 0x4A5A62 : PCOL[v >> 1], 256); }
        if (hold_mask >> v & 1u) vg_rect(x, 17, 3, 2, C_TXT, 256);
    }
    if (gov_max || lim_seen) vg_rect(171, 2, 38, 1, gov_max ? 0xFFB35C : C_WARN, 256);
    draw_batt(214, 4);
    for (v = 0; v < 2u; v++) {                          /* under the battery: Bluetooth, USB: dim waiting, bright with a controller */
        uint32_t m = port_mark_of(v);
        if (m) vg_rect(214 + (int32_t)v * 11, 16, 9, 3, m == 2u ? (v ? 0x5CE08A : 0x5AB4FF) : 0x3A4C56, 256);
    }
    cv_blit(0, 0);
}

/* ---- the knobs */
static const char *const LIGHTN[3] = {"PIENA", "MEZZA", "SPENTA"};
static const char *const PORTN[2][4] = {{"PORTA USB", "PROFILO", "ALL'AVVIO", "-"}, {"BLUETOOTH", "CONTROLLER", "PROFILO", "ALL'AVVIO"}};
static const char *const PORTS_[2][4] = {{"PORTA", "PROFILO", "AVVIO", "-"}, {"ACCESO", "CHI", "PROFILO", "AVVIO"}};
static const char *set_name(uint32_t k) { if (IS_PORT) return PORTN[page == PG_BT][k]; static const char *const N[2][4] = {{"CANALE", "LUCE TASTI", "INGRANDISCI", "HOLD PRESET"}, {"VOCI", "-", "-", "-"}}; return N[page == PG_SYS][k]; }
static const char *set_shrt(uint32_t k) { if (IS_PORT) return PORTS_[page == PG_BT][k]; static const char *const N[2][4] = {{"CANALE", "LUCE", "GRANDE", "HOLD PR."}, {"VOCI", "-", "-", "-"}}; return N[page == PG_SYS][k]; }
static void set_text(uint32_t k, char *s, int full)
{
    *s = 0;
    if (IS_PORT) { port_text(k, s, full); return; }
    if (page == PG_SYS) { if (!k) cat_u(s, store.voices); return; }
    if (k == 0u) { if (store.rx) cat_u(s, store.rx); else cat(s, "TUTTI"); }
    else if (k == 1u) cat(s, LIGHTN[store.light]);
    else cat(s, (k == 2u ? store.big : store.keep) ? "SI" : "NO");
}
static void arc_knob(int32_t cx, int32_t cy, int32_t r, int32_t w, uint32_t p, uint32_t col)
{
    uint32_t top = (uint32_t)(PD[p].hi - PD[p].lo), v = (uint32_t)(par[p] - PD[p].lo), len;
    if (!top) return;
    vg_arc(cx, cy, r, w, 384, 768, 0x1A2A32, 256);
    len = v * 768u / top;
    vg_arc(cx, cy, r, w, 384, len ? len : 6u, col, 256);
    { uint32_t a = (384u + len) << 22; int32_t rr = r * 5 / 8; vg_disc(cx + ((sin_q15(a + 0x40000000u) * rr) >> 15), cy + ((sin_q15(a) * rr) >> 15), w * 5 / 8, C_TXT, 256); }
}
static void choice_dots(int32_t cx, int32_t cy, uint32_t n, uint32_t at, uint32_t col, int32_t step)
{
    uint32_t i;
    for (i = 0; i < n; i++) {
        int32_t x = cx + ((int32_t)i * 2 - (int32_t)(n - 1u)) * step / 2;
        vg_disc(x * 16, cy * 16, i == at ? 80 : 40, i == at ? col : 0x2C3E47, 256);
    }
}
static int is_choice(uint32_t p) { return PD[p].hi - PD[p].lo <= 3 && PD[p].hi > PD[p].lo; }
static int knob_pop(void)                               /* the knob just turned, shown large; -1 none */
{
    return store.big && t_touch[last_knob] && fm1_ms - t_touch[last_knob] < 1300u ? (int)last_knob : -1;
}
static uint32_t name_len(void) { uint32_t n = 0; while (save_name[n]) n++; return n; }
static void draw_row(void)
{
    int32_t k;
    int pop = knob_pop();
    char s[40];
    vg_begin(240, ROW_H, 0x060C10);
    vg_rect(0, 0, 240, 1, 0x13232A, 256);
    if (save_mode) {                                    /* the name: KNOB 1 cursor, 2 letter, 3 dice, 4 delete */
        uint32_t i, n = name_len();
        static const char *const L[4] = {"CURSORE", "LETTERA", "DADO", "CANCELLA"};
        for (i = 0; i < 11u; i++) {
            char c[2] = {i < n ? save_name[i] : 0, 0};
            int32_t x = 10 + (int32_t)i * 20;
            if (i == name_cur) vg_rect(x, 14, 19, 28, 0x24404C, 256);
            vg_rect(x + 2, 42, 15, 1, 0x35505C, 256);
            vg_text_al(x + 9, 36, &F_TI, c, C_TXT, 256, 1);
        }
        for (k = 0; k < 4; k++) vg_text_al(30 + k * 60, 72, &F_XS, L[k], C_DM, 256, 1);
        cv_blit(0, ROW_Y);
        return;
    }
    if (pop >= 0) {
        uint32_t col = pair_of_knob((uint32_t)pop);
        const char *nm;
        const aafont_t *f;
        if (PBASE[page] >= 0) {
            uint32_t p = (uint32_t)PBASE[page] + (uint32_t)pop;
            nm = PD[p].name; value_text(p, s, 1);
            if (is_choice(p)) choice_dots(120, 78, (uint32_t)PD[p].hi + 1u, (uint32_t)par[p], col, 16);
            else {
                int32_t w = (par[p] - PD[p].lo) * 200 / (PD[p].hi - PD[p].lo);
                vg_rect(20, 76, 200, 4, 0x1A2A32, 256); vg_rect(20, 76, w, 4, col, 256); vg_disc((20 + w) * 16, 78 * 16, 88, C_TXT, 256);
            }
        } else { nm = set_name((uint32_t)pop); set_text((uint32_t)pop, s, 1); }
        vg_rect(30 + pop * 60 - 12, 1, 24, 3, col, 256);
        vg_text_al(120, 22, &F_SM, nm, col, 256, 1);
        f = vg_text_w(&F_XL, s) <= 226 ? &F_XL : &F_MD;
        vg_text_al(120, f == &F_XL ? 58 : 52, f, s, C_TXT, 256, 1);
        cv_blit(0, ROW_Y);
        return;
    }
    for (k = 0; k < 4; k++) {
        int32_t cx = 30 + k * 60;
        uint32_t col = pair_of_knob((uint32_t)k);
        if (k) vg_rect(k * 60, 12, 1, 66, 0x101C22, 256);
        if (PBASE[page] >= 0) {
            uint32_t p = (uint32_t)PBASE[page] + (uint32_t)k;
            if (PD[p].name[0] == '-') continue;
            vg_text_al(cx, 15, &F_XS, PD[p].shrt, C_DM, 256, 1);
            if (is_choice(p)) choice_dots(cx, 43, (uint32_t)PD[p].hi + 1u, (uint32_t)par[p], col, 13);
            else arc_knob(cx * 16, 44 * 16, 18 * 16, 64, p, col);
            value_text(p, s, 0);
        } else {
            if (set_shrt((uint32_t)k)[0] == '-') continue;
            vg_text_al(cx, 15, &F_XS, set_shrt((uint32_t)k), C_DM, 256, 1);
            vg_ring(cx * 16, 44 * 16, 15 * 16, 40, 0x24404C, 256);
            set_text((uint32_t)k, s, 0);
        }
        vg_text_al(cx, 80, vg_text_w(&F_SM, s) <= 56 ? &F_SM : &F_XS, s, C_TXT, 256, 1);
    }
    cv_blit(0, ROW_Y);
}

/* ---- the pictures */
static void bg(void) { vg_vgrad(0, 0, 240, VIS_H, C_BG0, C_BG1); }
static void scope_curve(int32_t x0, int32_t w, int32_t mid, int32_t amp, uint32_t c, uint32_t a, int ch)
{
    static int16_t ys[240];
    uint32_t st = scope_w - 256u, i, j;
    for (j = 0; j < 14u; j++) if (scope[0][(st + j) & 255u] <= 0 && scope[0][(st + j + 1u) & 255u] > 0) break;   /* a steady start */
    st += j;
    for (i = 0; i < (uint32_t)w; i++) {
        uint32_t at = (st + i * 240u / (uint32_t)w) & 255u;
        int32_t v = ch == 2 ? (scope[0][at] + scope[1][at]) / 2 : scope[ch][at];
        ys[i] = (int16_t)(mid * 16 - v * amp * 16 / 128);
    }
    vg_curve(x0, ys, w, c, a, 0);
}
static void draw_animal(void)
{
    static const int16_t TX[4] = {-90, -31, 31, 90}, TY[4] = {-32, -47, -47, -32};
    static uint32_t blink;
    uint32_t v, t = fm1_ms, sel = page & 1u;
    int32_t cx = 120 * 16, cy = 64 * 16, i, look = 0, loud = 0, pulse;
    bg();
    scope_curve(0, 240, 64, 46, 0x1E5160, 150, 2);
    for (v = 0; v < NV; v++) {
        int32_t up = v < 4u ? 1 : -1, c = (int32_t)(v & 3u), dx = TX[c] * 16, dy = TY[c] * 16 * up;
        int32_t e = vis_env[v], lv = par[P_LVL + v], md = par[P_MOD + v], tu = (par[P_TUNE + v] + OCT_SEMI * 100) / 100, x, y, len = 150 + lv;   /* /256 */
        uint32_t on = e > 60, seln = (v >> 2) == sel, col = PCOL[v >> 1], a, ph = t * (uint32_t)(26000 + tu * 420) + v * 0x31234567u;
        int32_t dead = store.voices == 4u && v >= 4u;
        a = (seln ? 120u : 64u) + (uint32_t)(e >> 7) / (seln ? 2u : 3u);
        if (dead) a = 24;
        if (a > 256u) a = 256u;
        if (e > loud) { loud = e; look = c * 2 - 3; }
        x = dx * len >> 8; y = dy * len >> 8;
        for (i = 1; i <= 15; i++) {                     /* from the body to the tip */
            int32_t f = i * 17, w, px, py, r;           /* /255 */
            w = sin_q15(ph - (uint32_t)i * (uint32_t)(60 + tu * 3) * 1800000u);   /* the wave runs out along the arm; higher notes ripple more */
            w = w * (34 + (e * 60 >> 15)) >> 8;
            if (md) w += sin_q15(ph * 3u + (uint32_t)i * 0x30000000u) * (md * (4 + (e * 14 >> 15)) / 40) >> 10;
            w = w * f >> 13;                            /* Q4 */
            px = cx + (x * f >> 8) + (w * dy >> 11);
            py = cy + (y * f >> 8) - (w * dx >> 11) * 2 / 3;
            r = (16 - i) * 6 + 26;
            vg_disc(px, py, r, vg_mix(0x16323C, col, (uint32_t)(70 + i * 12)), a);
            if (seln && (i & 1) && i > 3) vg_disc(px, py, r / 3, vg_mix(col, 0xFFFFFF, 140), a >> 1);
            if (i == 15) {
                char s[3] = {(char)('1' + v), 0, 0};
                if (on && !dead) vg_glow(px, py, 6 + (e * 9 >> 15), col, 90u + (uint32_t)(e >> 8));
                if (hold_mask >> v & 1u) vg_ring(px, py, 7 * 16, 20, C_TXT, 220);
                vg_text_al(px / 16, py / 16 + (up > 0 ? -9 : 18), &F_SM, s, seln ? C_TXT : C_DM, seln ? 256u : 150u, 1);
            }
        }
    }
    /* the body breathes with the level; the eyes look to the loudest arm */
    pulse = vis_lvl[0] >> 11;
    vg_glow(cx, cy, 34, 0x2E8CA0, 70u + (uint32_t)pulse * 5u);
    vg_disc(cx, cy, (17 * 16) + pulse * 2, 0x1B4654, 256);
    vg_disc(cx - 40, cy - 60, 9 * 16, 0x2A6474, 160);
    if (!(rnd() % 90u)) blink = t + 140u;
    for (i = -1; i <= 1; i += 2) {
        int32_t ex = cx + i * 7 * 16, ey = cy + 16;
        if ((int32_t)(blink - t) > 0) { vg_rect(ex / 16 - 4, ey / 16, 8, 1, 0x0A1A20, 256); continue; }
        vg_disc(ex, ey, 72, 0xF4F1E4, 256);
        vg_disc(ex + look * 10, ey + (loud ? 0 : 14), 36, 0x0A1418, 256);
    }
}
static void col_frame(int32_t k, const char *t) { if (k) vg_rect(k * 60, 14, 1, 100, 0x12222A, 256); vg_text_al(30 + k * 60, 13, &F_XS, t, PCOL[k], 256, 1); }
static const char *const PRN[4] = {"1-2", "3-4", "5-6", "7-8"};
static void draw_time(void)
{
    static int16_t ys[52];
    int32_t k, i;
    bg();
    for (k = 0; k < 4; k++) {
        int32_t t = par[P_TIME + k], ka = 3 + t * 30 / 100, j;
        col_frame(k, PRN[k]);
        for (i = 0; i < 52; i++) {
            int32_t y;
            if (i < 26) y = 256 - (int32_t)(exp2_q16(-(i * 65536 * 4 / ka)) >> 8);
            else y = (256 - (int32_t)(exp2_q16(-(26 * 65536 * 4 / ka)) >> 8)) * (int32_t)(exp2_q16(-(((i - 26) * 1024 / ka) * 128)) >> 8) >> 8;
            ys[i] = (int16_t)((108 * 16) - y * 84 / 16);
        }
        vg_fill_under(4 + k * 60, ys, 52, 108, 24, PCOL[k], 90, 10);
        vg_curve(4 + k * 60, ys, 52, PCOL[k], 256, 0);
        for (j = 0; j < 2; j++) { int32_t e = vis_env[k * 2 + j]; vg_disc((20 + k * 60 + j * 20) * 16, (108 - e * 84 / 32767) * 16, 64, C_TXT, e > 60 ? 256u : 60u); }
    }
}
static void draw_shape(void)
{
    static int16_t ys[52];
    int32_t k, i;
    bg();
    for (k = 0; k < 4; k++) {
        int32_t sh = eng.sharp[k], g = 6144 + ((sh * 14) >> 3);
        col_frame(k, PRN[k]);
        vg_rect(4 + k * 60, 66, 52, 1, 0x1A2E37, 256);
        for (i = 0; i < 52; i++) {
            int32_t t = tri15((uint32_t)i * 123000000u + fm1_ms * 900000u), x;
            x = t + (((((bend15(clampi((t >> 3) * (g >> 4) >> 5, 32767)) * 13) >> 4) - t) * (sh >> 1)) >> 14);
            ys[i] = (int16_t)(66 * 16 - (x * 38 >> 11));
        }
        vg_curve(4 + k * 60, ys, 52, PCOL[k], 256, 60);
    }
}
static void draw_graph(void)                            /* INCROCIO, SORGENTE: who modulates whom, and how */
{
    int32_t k, i;
    bg();
    vg_text_al(120, 12, &F_XS, "LFO", C_DM, 256, 1);
    vg_text_al(120, 124, &F_XS, "TUTTI", C_DM, 256, 1);
    { static int16_t ys[200]; for (i = 0; i < 200; i++) ys[i] = (int16_t)(20 * 16 - (tri15((uint32_t)i * 60000000u + fm1_ms * 2000000u) >> 11)); vg_curve(20, ys, 200, C_FAINT, 256, 0); }
    vg_rect(20, 111, 200, 2, C_FAINT, 256);
    for (k = 0; k < 4; k++) {
        int32_t cx = 30 + k * 60, m = (par[P_MOD + k * 2] + par[P_MOD + k * 2 + 1]) / 2;
        uint32_t s = (uint32_t)par[P_SRC + k], c = PCOL[k], a = 70u + (uint32_t)m * 18u / 10u;
        if (s == SR_PART) { vg_ring(cx * 16, 58 * 16, 13 * 16, 20 + m / 3, c, a); }
        else if (s == SR_NEXT) { int32_t ox = 30 + (k ^ 1) * 60, d = ox > cx ? 1 : -1; vg_beam((ox - d * 24) * 16, (60 + (k & 1) * 10 - 5) * 16, (cx + d * 24) * 16, (60 + (k & 1) * 10 - 5) * 16, c, c, a);
            vg_disc((cx + d * 25) * 16, (60 + (k & 1) * 10 - 5) * 16, 48, c, 256); }
        else if (s == SR_LFO) { vg_beam(cx * 16, 24 * 16, cx * 16, 44 * 16, c, c, a); vg_disc(cx * 16, 45 * 16, 48, c, 256); }
        else { vg_beam(cx * 16, 111 * 16, cx * 16, 92 * 16, c, c, a); vg_disc(cx * 16, 91 * 16, 48, c, 256); }
        for (i = 0; i < 2; i++) {
            int32_t x = cx - 13 + i * 26, e = vis_env[k * 2 + i];
            char n[2] = {(char)('1' + k * 2 + i), 0};
            if (e > 60) vg_glow(x * 16, 58 * 16, 14, c, (uint32_t)(e >> 7));
            vg_disc(x * 16, 58 * 16, 9 * 16, vg_mix(0x14262E, c, 60u + (uint32_t)(e >> 8)), 256);
            vg_text_al(x, 62, &F_SM, n, C_TXT, 256, 1);
        }
        vg_text_al(cx, 84, &F_SM, TOUCHN[par[P_TOUCH + k]], c, 256, 1);
    }
}
static void draw_lfo(void)
{
    static int16_t ys[208];
    int32_t i, r;
    static const char *const L[3] = {"A", "B", "="};
    bg();
    for (r = 0; r < 3; r++) {
        int32_t mid = r < 2 ? 20 + r * 30 : 96, h = r < 2 ? 10 : 24;
        for (i = 0; i < 208; i++) {                     /* the last four seconds up to now, whatever the speed: a period under 6 px reads as a band */
            uint32_t back = (uint32_t)(207 - i) * 512u, pa = lf_ph[0] - eng.lfo_inc[0] * back, pb = lf_ph[1] - eng.lfo_inc[1] * back;
            int32_t a = tri15(pa), b = tri15(pb), v;
            v = r == 0 ? a : r == 1 ? b : eng.lfo_join == 0u ? (a + b) / 2 : eng.lfo_join == 1u ? (a * b) >> 15 : ((pa ^ pb) >> 31 ? 26000 : -26000);
            ys[i] = (int16_t)(mid * 16 - (v * h >> 11));
        }
        vg_text(6, mid + 4, &F_SM, L[r], C_DM, 256);
        vg_curve(24, ys, 208, r < 2 ? 0x5C8C9C : 0x8FE6F8, 256, r < 2 ? 0 : 50);
        vg_disc(231 * 16, ys[207], 56, C_TXT, 256);
    }
}
static void draw_delay(void)
{
    int32_t c, n;
    bg();
    for (c = 0; c < 2; c++) {
        int32_t y = c ? 114 : 58, ms = dl_t[c] / 722534, x, h = 40 * par[P_DMIX] / 100 + 4;
        char s[16];
        vg_text(6, y - 40, &F_XS, c ? "2" : "1", C_DM, 256);
        cat_ms(s, (uint32_t)ms);
        vg_text_al(234, y - 40, &F_XS, s, 0x8FD6E8, 256, 2);
        vg_rect(4, y, 232, 1, 0x1C3640, 256);
        vg_rect(8, y - 42, 3, 42, C_TXT, 256);
        for (n = 1; n < 24; n++) {
            x = 8 + n * ms * 226 / 3000;
            if (x > 234 || h < 1) break;
            vg_rect(x, y - h, 3, h, vg_mix(0x24505E, c ? 0xA98CFF : 0x3FE0C0, (uint32_t)(h * 5 > 256 ? 256 : h * 5 + 40)), 256);
            h = h * (par[P_DFB] > 100 ? 100 : par[P_DFB]) / 100;
            if (ms < 40) n += 1;
        }
        if (par[P_DM1 + c]) { int32_t w = (dl_swing >> 7) * par[P_DM1 + c] / 100 * 226 / 256; vg_disc((8 + ms * 226 / 3000 + w / 6) * 16, y * 16, 64, 0xFFC94D, 256); }
    }
}
static void draw_dist(void)
{
    static int16_t ys[100];
    int32_t i;
    bg();
    vg_rect(10, 64, 100, 1, 0x1C3640, 256); vg_rect(60, 14, 1, 100, 0x1C3640, 256);
    for (i = 0; i < 100; i++) {
        int32_t x = (i - 50) * 655, d = (soft15((int32_t)(((int64_t)x * eng.drv) >> 12) + eng.dbias) * eng.dmk) >> 15;
        d = x + mul15(d - x, eng.dwet);
        ys[i] = (int16_t)(64 * 16 - (d * 48 >> 11));
    }
    vg_curve(10, ys, 100, 0xFF7D5C, 256, 70);
    scope_curve(124, 110, 64, 48, 0x8FE6F8, 256, 2);
    if (par[P_TFB]) { vg_ring(179 * 16, 64 * 16, 40 * 16, 10 + par[P_TFB] / 3, 0xA98CFF, 40u + (uint32_t)par[P_TFB]); }
}
static void draw_auto(void)
{
    uint32_t v, i;
    bg();
    for (v = 0; v < NV; v++) {
        int32_t y = 9 + (int32_t)v * 14;
        char s[2] = {(char)('1' + v), 0};
        vg_text(6, y + 9, &F_XS, s, C_DM, 256);
        vg_rect(18, y + 5, 216, 1, 0x14262E, 256);
        for (i = 0; i < 216u; i++) if (gate_hist[(gate_w + 24u + i) % 240u] >> v & 1u) vg_rect(18 + (int32_t)i, y + 1, 1, 9, PCOL[v >> 1], 90u + i * 3u / 4u);
    }
}
static void draw_audio(void)
{
    uint32_t i, st = scope_w;
    bg();
    for (i = 0; i < 240u; i++) {                        /* the stereo field: mid up, side across */
        int32_t l = scope[0][(st + i) & 255u], r = scope[1][(st + i) & 255u];
        int32_t x = 120 + (l - r) * 3 / 4, y = 64 - (l + r) * 7 / 16;
        vg_add(x, y, 0x8FE6F8, 220); vg_add(x + 1, y, 0x8FE6F8, 90); vg_add(x, y + 1, 0x8FE6F8, 90);
    }
    vg_text(8, 12, &F_XS, "S", C_DM, 256); vg_text(226, 12, &F_XS, "D", C_DM, 256);
    { int32_t h = vis_lvl[0] * 100 / 32767; vg_rect(8, 18, 4, 100, 0x14262E, 256); vg_rect(8, 118 - h, 4, h, h > 88 ? C_WARN : 0x3FE0C0, 256); }
    vg_text_al(120, 124, &F_XS, par[P_MODE] == 0 ? "TASTI: OTTO SENSORI E I LORO HOLD" : par[P_MODE] == 1 ? "TASTI: 4 NOTE, UNA COPPIA CIASCUNA" : "TASTI: 8 NOTE, UNA VOCE CIASCUNA", C_DM, 256, 1);
}
static uint32_t midi_n, midi_last;
static void line(int32_t y, const char *a, const char *b, uint32_t c) { vg_text(12, y, &F_SM, a, C_DM, 256); vg_text_al(228, y, &F_SM, b, c, 256, 2); }
static void hex2(char *e, uint32_t v) { e[0] = "0123456789ABCDEF"[v >> 4 & 15u]; e[1] = "0123456789ABCDEF"[v & 15u]; e[2] = 0; }
static void draw_midi(void)
{
    char s[40], *e;
    bg();
    if (midi_n) { hex2(s, midi_last >> 16); s[2] = ' '; e = cat_u(s + 3, midi_last >> 8 & 127u); *e++ = ' '; cat_u(e, midi_last & 127u); } else cat(s, "NIENTE");
    line(18, "ULTIMO MESSAGGIO", s, C_TXT);
    line(37, "NOTE 36-43", "VOCI 1-8", 0x3FE0C0);
    line(54, "NOTE 44-51", "HOLD 1-8", 0x3FE0C0);
    line(71, "BIANCHE DA 60", "VOCI 1-8", 0x3FE0C0);
    line(88, "CC 20-83", "I PARAMETRI", 0x3FE0C0);
    line(105, "CC 64, 1", "HOLD, PRESSIONE", 0x3FE0C0);
    line(122, "PC 1-48", "I PRESET", 0x3FE0C0);
}
static void draw_sys(void)
{
    char s[40], *e;
    uint32_t i, n = 0;
    bg();
    e = cat_dec(s, audio_us / 10u, 2); e = cat(e, " ms   PICCO "); e = cat_dec(e, audio_max / 10u, 2); cat(e, " / 5,8");
    line(18, "CPU", s, audio_max > 4500u ? C_WARN : C_TXT);
    { static const char *const G[3] = {"RIPOSO", "SCALA 1", "SCALA 2"}; line(36, "GOVERNATORE", G[gov_max > 2u ? 2u : gov_max], gov_max ? 0xFFB35C : C_TXT); }
    e = cat_u(s, batt_raw); cat(e, batt_usb() ? "   USB" : "");
    line(54, "BATTERIA", s, C_TXT);
#if defined(DINGHY_HOST) || defined(GRANA_WEB)
    cat(s, "SIMULATORE");
#else
    e = cat(s, flash_id == 0x856014u ? "PUYA" : flash_id == 0xB36014u ? "UC25" : "FLASH ?");
#endif
    line(72, "MEMORIA FLASH", s, C_TXT);
    for (i = 0; i < NPRESET; i++) if (!pr[i].used) n++;
    if (user_locked) cat(s, "OCCUPATA DA GRANA"); else cat(cat_u(s, n), " LIBERI DI 48");
    line(90, "PRESET", s, user_locked ? C_WARN : C_TXT);
    line(108, "OCTO", APP_VER, 0xFFC94D);
    vg_text_al(120, 124, &F_XS, "MARIO TEXTURE", C_FAINT, 256, 1);
}
static void draw_picture(void)
{
    vg_begin(240, VIS_H, C_BG0);
    switch (page) {
    case PG_TIME: draw_time(); break;
    case PG_SHAPE: draw_shape(); break;
    case PG_TOUCH: case PG_SRC: draw_graph(); break;
    case PG_LFO: draw_lfo(); break;
    case PG_DEL: case PG_DMOD: draw_delay(); break;
    case PG_DIST: draw_dist(); break;
    case PG_AUTO: draw_auto(); break;
    case PG_AUD: draw_audio(); break;
    case PG_MIDI: draw_midi(); break;
    case PG_USB: draw_usb(); break;
    case PG_BT: draw_bt(); break;
    case PG_SYS: draw_sys(); break;
    default: draw_animal(); break;
    }
    cv_blit(0, HDR_H);
}
