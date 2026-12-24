/* SPDX-License-Identifier: GPL-3.0-only */
/* OCTO's panel: keys, buttons, knobs, MIDI, saving, the loop. Included by octo.c. */
static void param_set(uint32_t p, int32_t v)
{
    if (v < PD[p].lo) v = PD[p].lo;
    if (v > PD[p].hi) v = PD[p].hi;
    if (par[p] == v) return;
    par[p] = (int16_t)v;
    edited = 1;
    if (p == P_MODE) { uint32_t i; for (i = 0; i < NV; i++) { note_down[i] = 0; note_ov[i] = -1; } key_mask = 0; pedal = 0; }
    engine_update();
    dirty_hdr = 1;
    if (PBASE[page] >= 0 && p - (uint32_t)PBASE[page] < 4u) dirty_row = 1;
}
static int32_t knob_step(uint32_t k, uint32_t p, int32_t d)   /* slow: a cent, a point; quick: more */
{
    static uint32_t t_was[4];
    uint32_t a = (uint32_t)(d < 0 ? -d : d), dt = (fm1_ms - t_was[k]) / (a ? a : 1u);
    t_was[k] = fm1_ms;
    if (PD[p].kind == K_TUNE) return d * (dt > 110u ? 1 : dt > 65u ? 5 : dt > 38u ? 20 : dt > 20u ? 50 : 100);
    if (is_choice(p)) return d > 0 ? 1 : -1;
    return d * (dt > 45u ? 1 : dt > 22u ? 2 : 4);
}

/* ---- the notes (NOTE 4, NOTE 8) */
static void note_pitch(uint32_t v, uint32_t n)
{
    int32_t c;
    if (par[P_MODE] == 1) c = (v & 1u) ? par[P_TUNE + v] - par[P_TUNE + v - 1u] : 0;      /* the pair keeps its interval */
    else { int32_t t = par[P_TUNE + v]; c = t - (t + 50) / 100 * 100; }                       /* the voice keeps its cents */
    note_ov[v] = ((int32_t)n << 16) + cent_q16(c);
}
static void note_on(uint32_t n, uint32_t vl)
{
    uint32_t w = par[P_MODE] == 1 ? 2u : 1u, un = (store.voices == 4u ? 4u : 8u) / w, u, best = 0, i, rank = 0xFFFFFFFFu;
    for (u = 0; u < un; u++) {                          /* the same note, else a free one (the oldest, the quietest), else the oldest */
        uint32_t v = u * w, r;
        if (note_of[v] == n && (note_down[v] || vis_env[v] > 60)) r = 0;
        else if (!note_down[v]) r = 1u + (note_t[v] & 0x3FFFFFFFu);
        else r = 0x40000000u + (note_t[v] & 0x3FFFFFFFu);
        if (r < rank) { rank = r; best = v; }
    }
    note_seq++;
    for (i = 0; i < w; i++) {
        uint32_t v = best + i;
        note_of[v] = (uint8_t)n; note_down[v] = 1; note_key[v] = 1; vel[v] = (uint8_t)vl; note_t[v] = note_seq;
        note_pitch(v, n);
    }
    engine_update();
}
static void note_off(uint32_t n)
{
    uint32_t v;
    for (v = 0; v < NV; v++) if (note_down[v] && note_of[v] == n) { note_key[v] = 0; if (!pedal) { note_down[v] = 0; note_t[v] = ++note_seq; } }
    engine_gates();
}
static void pedal_set(int on)
{
    uint32_t v;
    pedal = (uint8_t)on;
    if (!on) for (v = 0; v < NV; v++) if (note_down[v] && !note_key[v]) note_down[v] = 0;
    engine_gates();
}
static void touch_caso(uint32_t v)                      /* CASO TUNE: each touch a little off */
{
    int32_t r = par[P_ARND] * par[P_ARND] * 1200 / 10000;
    caso[v] = r ? (int16_t)((int32_t)(rnd() % (uint32_t)(2 * r + 1)) - r) : 0;
}
static void silence(void)
{
    uint32_t v;
    hold_mask = 0; auto_mask = 0; midi_mask = 0; auto_on = 0; pedal = 0; press = 0;
    for (v = 0; v < NV; v++) note_down[v] = 0;
    sil_t = fm1_ms ? fm1_ms : 1u;
    engine_update();
}

/* ---- the keys as eight sensors: bit v of the masks a key stands for */
static const uint8_t K_WHITE[16] = {0, 2, 4, 6, 7, 9, 11, 12, 14, 16, 18, 19, 21, 23, 24, 26};
static uint32_t key_sens(uint32_t k)                    /* the voices under a key held (F3 .. F4) */
{
    uint32_t i;
    for (i = 0; i < 8u; i++) if (K_WHITE[i] == k) return 1u << i;
    return k == 1u ? 0x03u : k == 5u ? 0x0Cu : k == 8u ? 0x30u : k == 10u ? 0xC0u : k == 3u ? 0xFFu : 0;
}
static uint32_t key_hold(uint32_t k)                    /* the voices whose HOLD a key flips (F#4 .. G5); 0x100 all off */
{
    uint32_t i;
    for (i = 0; i < 8u; i++) if (K_WHITE[8u + i] == k) return 1u << i;
    return k == 15u ? 0x03u : k == 17u ? 0x0Cu : k == 22u ? 0x30u : k == 25u ? 0xC0u : k == 20u ? 0xFFu : k == 13u ? 0x100u : 0;
}
static void hold_flip(uint32_t m)
{
    uint32_t v;
    if (m == 0x100u) { hold_mask = 0; }
    else if ((hold_mask & m) == m) hold_mask &= (uint8_t)~m;
    else { for (v = 0; v < NV; v++) if ((m & ~hold_mask) >> v & 1u) touch_caso(v); hold_mask |= (uint8_t)m; }
    engine_update();
    dirty_hdr = 1;
}
static void key_light_apply(void)
{
    static const uint16_t NS[3] = {5000u, 1500u, 0u};
    uint32_t k;
    fm1_led_bg_ns = NS[store.light];
    for (k = 0; k < 41u; k++) fm1_led_back(k, store.light != 2u && k != BTN_PLAY);
    fm1_led_play_green(store.light != 2u, 1);
}

/* ---- the tunings (ALGORITHM): cents above voice 1, which stays where it is */
static const struct { const char *name; int16_t c[8]; } TUN[] = {
    {"UNISONO", {0, 7, -6, 11, -12, 4, 15, -9}},
    {"OTTAVE", {0, 5, 1200, 1194, 2400, 2407, 3600, 3592}},
    {"QUINTE", {0, 4, 702, 698, 1404, 1410, 2106, 2100}},
    {"QUARTE", {0, 3, 498, 494, 996, 1001, 1494, 1500}},
    {"ARMONICI", {0, 1200, 1902, 2400, 2786, 3102, 3369, 3600}},
    {"SUBARMONICI", {0, 231, 498, 814, 1200, 1698, 2400, 3600}},
    {"MINORE", {0, 6, 702, 1200, 1516, 1902, 2400, 2716}},
    {"MAGGIORE", {0, 6, 702, 1200, 1586, 1902, 2400, 2786}},
    {"SOSPESO", {0, 5, 498, 702, 1200, 1404, 1902, 2106}},
    {"SETTIMA NATURALE", {0, 702, 969, 1200, 1586, 1902, 2169, 2551}},
    {"GAMELAN", {0, 540, 675, 1200, 1215, 1743, 1880, 2415}},
    {"CAMPANA", {0, 1200, 1515, 1902, 2400, 2990, 3314, 3650}},
    {"AUREO", {0, 833, 1666, 2499, 3332, 4165, 98, 931}},
    {"TRITONO", {0, 11, 590, 612, 1200, 1213, 1790, 1808}},
    {"GRAPPOLO", {0, 55, 104, 162, 213, 266, 311, 372}},
};
#define NTUN (sizeof TUN / sizeof TUN[0])
static uint32_t tun_i;
static void tuning_set(uint32_t i)
{
    uint32_t v;
    int32_t r = par[P_TUNE];
    tun_i = i % NTUN;
    for (v = 0; v < NV; v++) { int32_t c = r + TUN[tun_i].c[v]; while (c > PD[P_TUNE].hi) c -= 1200; while (c < PD[P_TUNE].lo) c += 1200; par[P_TUNE + v] = (int16_t)c; caso[v] = 0; }
    edited = 1;
    engine_update();
    say("ACCORDO: ", TUN[tun_i].name);
    dirty_row = 1;
}

/* ---- MANI: hands that touch the voices by themselves */
static uint32_t auto_t[NV];
static void auto_step(void)
{
    uint32_t v, nv = store.voices == 4u ? 4u : 8u, d = (uint32_t)par[P_ADENS];
    static uint8_t was;
    if (!auto_on || !d) { if (auto_mask) { auto_mask = 0; engine_gates(); } was = 0; return; }
    if (!was) { was = 1; for (v = 0; v < NV; v++) auto_t[v] = fm1_ms + rnd() % (400u + v * 300u); }
    for (v = 0; v < nv; v++) {
        uint32_t len = env_ms((uint32_t)par[P_ALEN]) * 2u + 60u;
        if ((int32_t)(fm1_ms - auto_t[v]) < 0) continue;
        if (auto_mask >> v & 1u) {
            auto_mask &= (uint8_t)~(1u << v);
            auto_t[v] = fm1_ms + (len * (105u - d) / 40u + 30u) * (40u + rnd() % 120u) / 100u;
        } else {
            touch_caso(v);
            if (par[P_MODE] && note_ov[v] < 0) note_pitch(v, 57u);
            auto_mask |= (uint8_t)(1u << v);
            auto_t[v] = fm1_ms + len * (50u + rnd() % 100u) / 100u;
        }
        engine_update();
    }
}

/* ---- the presets */
static void preset_recall(uint32_t i)
{
    uint32_t k;
    int16_t mode = par[P_MODE];
    cur_preset = i % NPRESET;
    t_cur = fm1_ms ? fm1_ms : 1u;
    dirty_hdr = 1; dirty_row = 1;
    if (!pr[cur_preset].used) { edited = 1; return; }
    for (k = 0; k < NP; k++) par[k] = pr[cur_preset].p[k];
    for (k = 0; k < NV; k++) { caso[k] = 0; if (par[P_MODE] != mode) { note_down[k] = 0; note_ov[k] = -1; } else if (note_ov[k] >= 0) note_pitch(k, note_of[k]); }
    if (par[P_MODE] != mode) pedal = 0;
    if (store.keep) hold_mask = pr[cur_preset].hold;
    edited = 0;
    engine_update();
}
static const char NAME_CH[] = " ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-'";
static const char *const NAME_DICE[20] = {"POLPO", "SCOGLIO", "VENTOSA", "FONDALE", "SONAR", "CORRENTE", "INCHIOSTRO", "RELITTO", "FOSSA", "MAREA",
    "TENTACOLO", "BOA", "NEBBIA", "BATISCAFO", "SCIROCCO", "GROTTA", "SILENZIO", "RISACCA", "LANTERNA", "ANCORA"};
static void name_start(void)
{
    uint32_t i;
    memset(save_name, 0, sizeof save_name);
    if (pr[cur_preset].used) for (i = 0; i < 11u; i++) save_name[i] = pr[cur_preset].name[i];
    name_cur = 0; dirty_row = 1;
}
static void name_knob(uint32_t k, int32_t d)
{
    uint32_t n = name_len(), i;
    t_savemode = fm1_ms; dirty_row = 1;
    if (k == 0u) { int32_t c = (int32_t)name_cur + (d > 0 ? 1 : -1), mx = (int32_t)(n < 11u ? n : 10u); name_cur = (uint32_t)(c < 0 ? 0 : c > mx ? mx : c); }
    else if (k == 1u) {
        int32_t at = 0, nc = (int32_t)sizeof NAME_CH - 1;
        char ch = name_cur < n ? save_name[name_cur] : ' ';
        for (i = 0; i < (uint32_t)nc; i++) if (NAME_CH[i] == ch) at = (int32_t)i;
        save_name[name_cur] = NAME_CH[((at + d) % nc + nc) % nc];
    } else if (k == 2u) { const char *s = NAME_DICE[rnd() % 20u]; memset(save_name, 0, sizeof save_name); for (i = 0; i < 11u && s[i]; i++) save_name[i] = s[i]; name_cur = 0; }
    else if (n) { for (i = name_cur < n ? name_cur : n - 1u; i < 11u; i++) save_name[i] = save_name[i + 1u]; if (name_cur) { if (name_cur >= n) name_cur = n - 1u; } }
}
static void save_to(uint32_t dst)
{
    prec_t *r = &pr[dst];
    uint32_t k, n;
    memset(r, 0, sizeof *r);
    r->magic = PREC_MAGIC; r->ver = 1; r->np = NP; r->used = 1;
    n = name_len();
    while (n && save_name[n - 1u] == ' ') save_name[--n] = 0;
    for (k = 0; k < 11u; k++) r->name[k] = save_name[k];
    for (k = 0; k < NP; k++) r->p[k] = par[k];
    r->hold = hold_mask;
    cur_preset = dst; edited = 0;
    save_sectors |= 1u << (dst / 16u); save_pending = 1; t_save = fm1_ms; t_cur = fm1_ms ? fm1_ms : 1u;
    say(user_locked ? "NON SALVATO: BANCA GRANA" : "SALVATO: ", user_locked ? 0 : preset_name(dst));
}

/* ---- MIDI */
static int white_sensor(uint32_t n) { static const int8_t W[13] = {0, -1, 1, -1, 2, 3, -1, 4, -1, 5, -1, 6, 7}; return n >= 60u && n <= 72u ? W[n - 60u] : -1; }
static void midi_in(uint32_t st, uint32_t d1, uint32_t d2)
{
    uint32_t hi = st & 0xF0u;
    int v;
    if (st >= 0xF0u) return;
    if (store.rx && (st & 15u) != store.rx - 1u) return;
    midi_n++; midi_last = st << 16 | d1 << 8 | d2;
    if (hi == 0x90u || hi == 0x80u) {
        int on = hi == 0x90u && d2;
        if (par[P_MODE]) { if (on) note_on(d1, d2); else note_off(d1); return; }
        if (d1 >= 44u && d1 < 52u) { if (on) hold_flip(1u << (d1 - 44u)); return; }
        v = d1 >= 36u && d1 < 44u ? (int)d1 - 36 : white_sensor(d1);
        if (v < 0) return;
        if (on) { vel[v] = (uint8_t)d2; touch_caso((uint32_t)v); midi_mask |= (uint8_t)(1u << v); } else midi_mask &= (uint8_t)~(1u << v);
        engine_update();
    } else if (hi == 0xA0u) {                           /* the pressure on a key: that voice's hand */
        uint32_t k;
        if (par[P_MODE]) { for (k = 0; k < NV; k++) if (note_down[k] && note_of[k] == d1) vel[k] = (uint8_t)(d2 ? d2 : 1u); }
        else { v = d1 >= 36u && d1 < 44u ? (int)d1 - 36 : white_sensor(d1); if (v >= 0) vel[v] = (uint8_t)(d2 ? d2 : 1u); }
        engine_gates();
    } else if (hi == 0xD0u) { press = (uint8_t)d1; engine_gates(); }
    else if (hi == 0xB0u) {
        if (d1 == 1u) { press = (uint8_t)d2; engine_gates(); }
        else if (d1 == 64u) { if (par[P_MODE]) pedal_set(d2 >= 64u); else { hold_mask = d2 >= 64u ? (uint8_t)(hold_mask | midi_mask | key_mask) : 0; engine_gates(); } }
        else if (d1 == 120u || d1 == 123u) silence();
        else if ((d1 >= 20u && d1 < 20u + NP) || d1 == 84u) { uint32_t p = d1 == 84u ? P_D1 : d1 - 20u; param_set(p, PD[p].lo + ((PD[p].hi - PD[p].lo) * (int32_t)d2 + 63) / 127); }
    } else if (hi == 0xC0u && d1 < NPRESET) { pend_preset = -1; preset_recall(d1); }
}

/* ---- the editor: every preset out (21), one in (23), the end (24), as GRANA's and VIRGO's protocol; the hello (30) */
static void sx_put(uint32_t cmd, const uint8_t *b, uint32_t n)
{
    static uint8_t m[8 + 512];
    uint32_t k;
    m[0] = 0xF0; m[1] = 0x7D; m[2] = 0x47; m[3] = 0x52; m[4] = (uint8_t)cmd;
    for (k = 0; k < n; k++) m[5u + k] = b[k];
    m[5u + n] = 0xF7;
    sysex_send(m, n + 6u);
}
static void app_sysex(const uint8_t *p, uint32_t n)
{
    static uint8_t b[1 + 512];
    uint32_t i, k;
    if (!n) return;
    if (p[0] == 0x30u) { static const uint8_t id[4] = {'O', 'C', 'T', 'O'}; sx_put(0x31u, id, 4); }
    else if (p[0] == 0x21u) {
        for (i = 0; i < NPRESET; i++) {
            prec_t r = pr[i];
            const uint8_t *q = (const uint8_t *)&r;
            if (r.used) r.crc = prec_crc(&r);
            b[0] = (uint8_t)i;
            for (k = 0; k < 256u; k++) { uint8_t v = k < sizeof r ? q[k] : 0xFFu; b[1u + 2u * k] = v >> 4; b[2u + 2u * k] = v & 15u; }
            sx_put(0x22u, b, 513u);
        }
        sx_put(0x25u, b, 0);
    } else if (p[0] == 0x23u && n >= 2u + 2u * sizeof(prec_t) && p[1] < NPRESET) {
        static prec_t r;
        uint8_t *q = (uint8_t *)&r;
        for (k = 0; k < sizeof r; k++) q[k] = (uint8_t)((p[2u + 2u * k] & 15u) << 4 | (p[3u + 2u * k] & 15u));
        i = p[1];
        if (r.magic == PREC_MAGIC && r.ver == 1u && r.np == NP && r.used == 1u && r.crc == prec_crc(&r)) { prec_clamp(&r); pr[i] = r; }
        else memset(&pr[i], 0, sizeof pr[i]);
        save_sectors |= 1u << (i / 16u);
        b[0] = (uint8_t)i;
        sx_put(0x26u, b, 1);
    } else if (p[0] == 0x24u) {
        save_pending = 1; t_save = fm1_ms;
        if (!pr[cur_preset].used) cur_preset = 0;
        preset_recall(cur_preset);
        sx_put(0x25u, b, 0);
    }
}

/* ---- the loop */
static uint32_t prev_keys, intro_t0, intro = 1;
static void goto_page(uint32_t p) { page = p % NPAGE; t_touch[last_knob] = 0; dirty_hdr = 1; dirty_row = 1; }
static void app_setup(void)
{
    uint32_t k;
    presets_load();
    for (k = 0; k < NV; k++) { note_ov[k] = -1; vel[k] = 100; }
    for (k = 0; k < NP; k++) par[k] = PD[k].def;
    if (pr[cur_preset].used) preset_recall(cur_preset);
    if (!store.keep) hold_mask = 0;
    t_cur = 0;
    engine_update();
    octo_init();
    key_light_apply();
    lcd_fill(0, 0, 240, 240, 0);
    intro_t0 = fm1_ms;
}
static void intro_frame(uint32_t t)                     /* the arms open from the middle, the name under them */
{
    uint32_t v, i, g = t > 900u ? 256u : t * 256u / 900u, a = t < 700u ? 0u : t > 1100u ? 256u : (t - 700u) * 256u / 400u;
    vg_begin(240, 128, C_BG0);
    for (v = 0; v < 8u; v++) for (i = 1; i <= 14u; i++) {
        uint32_t an = v * 0x20000000u + 0x10000000u + (uint32_t)(sin_q15(t * 3000000u - i * 0x0C000000u) * (int32_t)i * 700);
        int32_t r = (int32_t)(i * g * 58u / 14u) >> 4;
        vg_disc(120 * 16 + ((sin_q15(an + 0x40000000u) * r) >> 15) * 3 / 2, 66 * 16 + ((sin_q15(an) * r) >> 15), (int32_t)(16u - i) * 7 + 16, vg_mix(0x16323C, PCOL[v >> 1], 60u + i * 13u), 230);
    }
    vg_disc(120 * 16, 66 * 16, 18 * 16, 0x1B4654, 256);
    vg_disc(113 * 16, 67 * 16, 72, 0xF4F1E4, 256); vg_disc(127 * 16, 67 * 16, 72, 0xF4F1E4, 256);
    vg_disc(113 * 16, 68 * 16, 36, 0x0A1418, 256); vg_disc(127 * 16, 68 * 16, 36, 0x0A1418, 256);
    cv_blit(0, 24);
    vg_begin(240, 70, C_BG0);
    vg_text_al(120, 36, &F_XL, "O C T O", C_TXT, a, 1);
    vg_text_al(120, 58, &F_XS, "MARIO TEXTURE   " APP_VER, C_DM, a, 1);
    cv_blit(0, 160);
}
static void led_refresh(void)
{
    uint32_t k, lit = 0;
    if (par[P_MODE] == 0) {
        uint32_t on = hold_mask | key_mask | auto_mask | midi_mask;
        for (k = 0; k < 8u; k++) { if (on >> k & 1u) lit |= 1u << K_WHITE[k]; if (hold_mask >> k & 1u) lit |= 1u << K_WHITE[8u + k]; }
        for (k = 0; k < 27u; k++) if (key_sens(k) & (key_sens(k) - 1u)) { if ((prev_keys >> k & 1u)) lit |= 1u << k; }
    } else {
        uint32_t kb = (uint32_t)(53 + OCT_SEMI);
        for (k = 0; k < NV; k++) if (note_down[k] && note_of[k] >= kb && note_of[k] < kb + 27u) lit |= 1u << (note_of[k] - kb);
    }
    for (k = 0; k < 27u; k++) fm1_led_key(KEY_LED(k), lit >> k & 1u);
    fm1_led_key(BTN_HOME, page <= PG_T2);
    fm1_led_key(BTN_SEL, page == PG_L1 || page == PG_L2);
    fm1_led_key(BTN_EDIT, page == PG_M1 || page == PG_M2);
    fm1_led_key(BTN_ENV, page == PG_TIME || page == PG_SHAPE);
    fm1_led_key(BTN_SEQ, page == PG_TOUCH || page == PG_SRC);
    fm1_led_key(BTN_LFO, page == PG_LFO);
    fm1_led_key(BTN_FX, page >= PG_DEL && page <= PG_DIST);
    fm1_led_key(BTN_ARP, page == PG_AUTO);
    fm1_led_key(BTN_GLO, page >= PG_AUD);
    fm1_led_key(BTN_REC, par[P_MODE] ? pedal : hold_mask != 0);
    fm1_led_key(BTN_PLAY, 0);
    fm1_led_play_green(auto_on && (fm1_ms >> 9 & 1u), 0);
    fm1_led_key(BTN_OCT_DOWN, store.oct < 3u);
    fm1_led_key(BTN_OCT_UP, store.oct > 3u);
    fm1_led_key(BTN_SAVE, save_mode ? (fm1_ms >> 7 & 1u) : edited);
}
static void set_knob(uint32_t k, int32_t d)
{
    if (page == PG_SYS) { if (!k) { store.voices = d > 0 ? 8u : 4u; engine_update(); } }
    else if (k == 0u) { int32_t c = store.rx + (d > 0 ? 1 : -1); store.rx = (uint8_t)(c < 0 ? 0 : c > 16 ? 16 : c); }
    else if (k == 1u) { int32_t c = store.light + (d > 0 ? 1 : -1); store.light = (uint8_t)(c < 0 ? 0 : c > 2 ? 2 : c); key_light_apply(); }
    else if (k == 2u) store.big = d > 0;
    else store.keep = d > 0;
    settings_touch();
}
static int quiet(void) { uint32_t v; for (v = 0; v < NV; v++) if (vis_env[v] > 30) return 0; return vis_lvl[0] < 200; }

static void app_step(void)
{
    static uint32_t t_pic, t_home, home_fired = 1, was_saving, t_hist, t_hdr;
    static uint8_t ksent[27];
    uint32_t keys, down, up, b, rel, k;
    uint8_t st, d1, d2;
    int32_t d;

    if (intro) {
        static uint32_t last;
        uint32_t r2, t = fm1_ms - intro_t0;
        if (fm1_input_edges(&r2) || fm1_in.notes || t >= 2200u) { intro = 0; prev_keys = fm1_in.notes; lcd_sync(); lcd_fill(0, 0, 240, 240, 0); dirty_hdr = dirty_row = 1; }
        else { if (fm1_ms - last >= 33u) { last = fm1_ms; intro_frame(t); } return; }
    }

    keys = fm1_in.notes;
    down = keys & ~prev_keys; up = prev_keys & ~keys; prev_keys = keys;
    if (par[P_MODE] == 0) {
        uint32_t m = 0;
        for (k = 0; k < 27u; k++) {
            if (keys >> k & 1u) m |= key_sens(k);
            if (down >> k & 1u) {
                uint32_t h = key_hold(k), s = key_sens(k), v;
                if (h) hold_flip(h);
                for (v = 0; v < 8u; v++) if (s >> v & 1u) { touch_caso(v); midi_send(0x90, 36u + v, 110); }
                if (h && h < 0x100u && !(h & (h - 1u))) for (v = 0; v < 8u; v++) if (h >> v & 1u) midi_send(0x90, 44u + v, 110);
            }
            if (up >> k & 1u) {
                uint32_t h = key_hold(k), s = key_sens(k), v;
                for (v = 0; v < 8u; v++) if (s >> v & 1u) midi_send(0x80, 36u + v, 0);
                if (h && h < 0x100u && !(h & (h - 1u))) for (v = 0; v < 8u; v++) if (h >> v & 1u) midi_send(0x80, 44u + v, 0);
            }
        }
        if (m != key_mask) { key_mask = (uint8_t)m; engine_update(); }
    } else {
        if (key_mask) { key_mask = 0; engine_gates(); }
        for (k = 0; k < 27u; k++) {
            if (down >> k & 1u) { ksent[k] = (uint8_t)(53 + OCT_SEMI + (int32_t)k); note_on(ksent[k], 110); midi_send(0x90, ksent[k], 110); }
            if ((up >> k & 1u) && ksent[k]) { note_off(ksent[k]); midi_send(0x80, ksent[k], 0); ksent[k] = 0; }
        }
    }

    b = fm1_input_edges(&rel);
    if (save_mode && ((b & ~(1u << BTN_SAVE)) || fm1_ms - t_savemode > 20000u)) { save_mode = 0; dirty_hdr = dirty_row = 1; b = 0; home_fired = 1; }
    if (b & (1u << BTN_HOME)) { t_home = fm1_ms; home_fired = 0; }
    if ((fm1_in.buttons >> BTN_HOME & 1u) && !home_fired && fm1_ms - t_home >= 600u) { home_fired = 1; silence(); say("SILENZIO", 0); }
    if ((rel & (1u << BTN_HOME)) && !home_fired) goto_page(page == PG_T1 ? PG_T2 : PG_T1);
    if (b & (1u << BTN_SEL)) goto_page(page == PG_L1 ? PG_L2 : PG_L1);
    if (b & (1u << BTN_EDIT)) goto_page(page == PG_M1 ? PG_M2 : PG_M1);
    if (b & (1u << BTN_ENV)) goto_page(page == PG_TIME ? PG_SHAPE : PG_TIME);
    if (b & (1u << BTN_SEQ)) goto_page(page == PG_TOUCH ? PG_SRC : PG_TOUCH);
    if (b & (1u << BTN_LFO)) goto_page(PG_LFO);
    if (b & (1u << BTN_FX)) goto_page(page == PG_DEL ? PG_DMOD : page == PG_DMOD ? PG_DIST : PG_DEL);
    if (b & (1u << BTN_ARP)) goto_page(PG_AUTO);
    if (b & (1u << BTN_GLO)) goto_page(page == PG_AUD ? PG_MIDI : page == PG_MIDI ? PG_SYS : PG_AUD);
    if (b & (1u << BTN_PLAY)) { auto_on = !auto_on; if (auto_on && !par[P_ADENS]) param_set(P_ADENS, 40); say(auto_on ? "MANI: SUONANO" : "MANI: FERME", 0); }
    if (b & (1u << BTN_REC)) {
        uint32_t all = store.voices == 4u ? 0x0Fu : 0xFFu;
        if (par[P_MODE]) { pedal_set(!pedal); say(pedal ? "HOLD: LE NOTE RESTANO" : "HOLD: SPENTO", 0); }
        else if (hold_mask) { hold_mask = 0; engine_gates(); say("HOLD: NESSUNA", 0); }
        else { hold_flip(all); say("HOLD: TUTTE", 0); }
    }
    if ((b & (1u << BTN_OCT_DOWN)) && store.oct > 0u) { store.oct--; settings_touch(); engine_update(); dirty_row = 1; }
    if ((b & (1u << BTN_OCT_UP)) && store.oct < 6u) { store.oct++; settings_touch(); engine_update(); dirty_row = 1; }
    if (b & (3u << BTN_OCT_DOWN)) { char s[8], *e = s; int32_t o = (int32_t)store.oct - 3; if (o < 0) { *e++ = '-'; o = -o; } else if (o) *e++ = '+'; cat_u(e, (uint32_t)o); say("OTTAVA ", s); }
    if (b & (1u << BTN_SAVE)) {
        if (!save_mode) { save_mode = 1; save_dest = pend_preset >= 0 ? (uint32_t)pend_preset : cur_preset; t_savehold = 0; lmsg[0] = 0; t_lmsg = 0; name_start(); }
        else if (!pr[save_dest].used) { save_mode = 0; save_to(save_dest); dirty_row = 1; }
        else t_savehold = fm1_ms ? fm1_ms : 1u;
        t_savemode = fm1_ms; dirty_hdr = 1;
    }
    if (save_mode && t_savehold) {
        if (!(fm1_in.buttons >> BTN_SAVE & 1u)) t_savehold = 0;
        else if (fm1_ms - t_savehold >= 1000u) { save_mode = 0; t_savehold = 0; save_to(save_dest); dirty_row = 1; }
        dirty_hdr = 1;
    }

    for (k = 0; k < 4u; k++)
        if ((d = fm1_enc_take(ENC_KNOB1 + k)) != 0) {
            if (save_mode) { name_knob(k, d); continue; }
            if (PBASE[page] >= 0) { uint32_t p = (uint32_t)PBASE[page] + k; if (PD[p].name[0] == '-') continue; param_set(p, par[p] + knob_step(k, p, d)); }
            else { if (set_shrt(k)[0] == '-') continue; set_knob(k, d); }
            if (last_knob != k) t_touch[last_knob] = 0;
            last_knob = k; t_touch[k] = fm1_ms ? fm1_ms : 1u; dirty_row = 1;
        }
    if ((d = fm1_enc_take(ENC_SELECT)) != 0) goto_page(page + NPAGE + (d > 0 ? 1u : NPAGE - 1u));
    if ((d = fm1_enc_take(ENC_ALGORITHM)) != 0) tuning_set(tun_i + NTUN + (d > 0 ? 1u : NTUN - 1u));
    if ((d = fm1_enc_take(ENC_PRESETS)) != 0) {
        int32_t q = ((save_mode ? (int32_t)save_dest : pend_preset >= 0 ? pend_preset : (int32_t)cur_preset) + (d > 0 ? 1 : -1) + (int32_t)NPRESET) % (int32_t)NPRESET;
        if (save_mode) { save_dest = (uint32_t)q; t_savemode = fm1_ms; t_savehold = 0; }
        else { pend_preset = q; t_pend = fm1_ms; lmsg[0] = 0; t_lmsg = 0; }
        dirty_hdr = 1;
    }
    if (pend_preset >= 0 && fm1_ms - t_pend >= 350u) { d = pend_preset; pend_preset = -1; preset_recall((uint32_t)d); }

    while (midi_get(&st, &d1, &d2)) midi_in(st, d1, d2);
#if !defined(DINGHY_HOST) && !defined(GRANA_WEB)
    fm1_app_ctx = page | (uint32_t)hold_mask << 8 | (uint32_t)par[P_MODE] << 16;   /* in the crash report */
#endif
    auto_step();
    if (sil_t && fm1_ms - sil_t > 2500u) { sil_t = 0; engine_update(); }
    if (t_lmsg && fm1_ms - t_lmsg > 1800u) { t_lmsg = 0; lmsg[0] = 0; dirty_hdr = 1; }
    {
        static uint32_t t_am, t_gv, lh, t_lh;
        if (audio_us > audio_max) audio_max = audio_us;
        if (fm1_ms - t_am > 1000u) { t_am = fm1_ms; audio_max = audio_max * 7u / 8u; if (audio_us > audio_max) audio_max = audio_us; }
        if (gov >= gov_max) { gov_max = gov; t_gv = fm1_ms; } else if (fm1_ms - t_gv > 4000u) gov_max = gov;
        if (lim_hits != lh) { lh = lim_hits; t_lh = fm1_ms; lim_seen = 1; } else if (fm1_ms - t_lh > 1500u) lim_seen = 0;
    }
    if (fm1_ms - t_hist >= 60u) { t_hist = fm1_ms; gate_hist[gate_w] = (uint8_t)(hold_mask | key_mask | auto_mask | midi_mask);
        if (par[P_MODE]) for (k = 0; k < NV; k++) if (note_down[k]) gate_hist[gate_w] |= (uint8_t)(1u << k);
        gate_w = (gate_w + 1u) % 240u; }
    led_refresh();

    /* the screen */
    {   /* the bars of the voices move, the large knob goes */
        static int pop_was = -1;
        static uint32_t sig;
        uint32_t s = 0;
        int pop = knob_pop();
        if (pop != pop_was) { pop_was = pop; dirty_row = 1; }
        for (k = 0; k < NV; k++) s = s * 13u + (uint32_t)(vis_env[k] * 11 / 32767);
        s += hold_mask * 7919u + gov_max * 3u + lim_seen + batt_state() * 101u;
        if (s != sig && fm1_ms - t_hdr > 60u) { sig = s; t_hdr = fm1_ms; dirty_hdr = 1; }
    }
    if (save_mode != was_saving) { was_saving = save_mode; dirty_row = 1; }
    if (dirty_hdr) { dirty_hdr = 0; draw_header(); }
    if (dirty_row) { dirty_row = 0; draw_row(); }
    if (fm1_ms - t_pic >= 45u) { t_pic = fm1_ms; draw_picture(); }

    /* the flash: written when nothing sounds (it stops the audio for a moment), a preset within 2.5 s anyway */
    if (save_pending && fm1_ms - t_save > 300u && (quiet() || fm1_ms - t_save > 2500u)) {
        presets_flush(); save_pending = 0;
        if (store.cur != cur_preset) { store.cur = (uint8_t)cur_preset; set_save(); t_cur = 0; }
    }
    if (((t_cur && fm1_ms - t_cur > 3000u && pr[cur_preset].used && store.cur != cur_preset) || (set_dirty && fm1_ms - t_set > 2000u)) && !save_pending &&
        (quiet() || fm1_ms - (t_cur ? t_cur : t_set) > 20000u)) {
        if (pr[cur_preset].used) store.cur = (uint8_t)cur_preset;
        set_save(); t_cur = 0; set_dirty = 0;
    }
}

#ifdef GRANA_WEB
static void web_presets_out(void) { save_sectors = 7u; presets_flush(); }
static void web_presets_in(void) { uint32_t c = cur_preset; presets_load(); cur_preset = pr[c].used ? c : 0; preset_recall(cur_preset); }
static void web_bank_changed(void) {}
static uint8_t web_nobank[16];
static uint8_t *web_bank_buf(void) { return web_nobank; }
static uint32_t web_bank_size(void) { return sizeof web_nobank; }
static uint32_t web_state(void) { return page | (uint32_t)par[P_MODE] << 5 | (uint32_t)auto_on << 7 | (uint32_t)hold_mask << 8 | cur_preset << 16; }
__attribute__((export_name("par"))) int16_t *web_par(void) { return par; }
#else
static void app_main(void)
{
    app_setup();
    for (;;) {
        platform_poll();
        app_step();
    }
}
#endif
