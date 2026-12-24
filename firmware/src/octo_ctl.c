/* SPDX-License-Identifier: GPL-3.0-only */
/* OCTO 0.2: the controllers. Two ports (Bluetooth, USB host), each with the profile of what is on it: MIDI (as the
 * computer's), the M-VAVE SMC-Mixer, the M-VAVE SMK-25 (8 pads). Main loop only. Included by octo_panel.c.
 *
 * The SMC-Mixer's and the SMK-25's messages as GRANA knows them (grana_smc.c, grana_smk.c: Hortator's smc.c by DeadActive,
 * GPL-3.0, and Mario's own units); what they do here is OCTO's: a strip of the mixer is a voice, a pad is a voice.
 *
 * SMC-Mixer  fader n LEVEL n (picked up where the value is)   knob n the eight parameters of the page (ctl_param)
 *            MUTE n, SOLO n the voice   REC n its HOLD   the square n a page (SMC_PG)
 *            PLAY the hands   REC every HOLD   PAUSE / STOP silence   < > the pages   ^ v (track) the presets   cursor octave, tuning
 * SMK-25     pads bank A the voices, played with the pad's velocity; bank B their HOLDs
 *            keys: ORGANICO as the FM-1's own (the first octave the sensors, the second the HOLDs); NOTE 4 / 8 notes
 *            knob n the eight parameters of the page   pitch strip +-2 semitones on everything   mod strip the pressure
 *            PLAY the hands   STOP stops them, again: silence   REC every HOLD   << >> the presets   pedal HOLD */
enum { PORT_BT, PORT_USB, NPORT };
enum { CTM_MIDI, CTM_SMC, CTM_SMK };
static int ctl_out(uint32_t port, uint32_t st, uint32_t d1, uint32_t d2);   /* 1 queued (octo_ports.c) */
static struct { uint8_t link, mode; uint32_t n, last; uint8_t held[16][16]; } ctl[NPORT];

/* ---- the eight parameters of a page: its four and those of its twin */
static int32_t ctl_param_on(uint32_t pg, uint32_t i)
{
    switch (pg) {
    case PG_L1: case PG_L2: return (int32_t)(P_LVL + i);
    case PG_M1: case PG_M2: return (int32_t)(P_MOD + i);
    case PG_TIME: case PG_SHAPE: return (int32_t)(i < 4u ? P_TIME + i : P_SHARP + i - 4u);
    case PG_TOUCH: case PG_SRC: return (int32_t)(P_TOUCH + i);
    case PG_LFO: return (int32_t)(P_LFA + i);           /* the LFOs, the delay */
    case PG_DEL: case PG_DMOD: return (int32_t)(P_D1 + i);
    case PG_DIST: return (int32_t)(P_DRV + i);          /* the distortion, the hands */
    case PG_AUTO: return i == 7u ? -1 : (int32_t)(P_ADENS + i);   /* the hands, AUDIO */
    case PG_AUD: return i == 3u ? -1 : (int32_t)(i < 4u ? P_VOL + i : P_ADENS + i - 4u);
    default: return (int32_t)(P_TUNE + i);
    }
}
static void ctl_say(const char *who, uint32_t n, uint32_t p)    /* "FADER 3 LEVEL 3 40%" */
{
    char t[40], v[32], *e = cat(t, who);
    e = cat_u(e, n);
    *e++ = ' ';
    e = cat(e, PD[p].shrt);
    *e++ = ' '; *e = 0;
    value_text(p, v, 0);
    say(t, v);
}
static void ctl_show(uint32_t p, uint32_t i)            /* the parameter on the screen: this page, or its twin when the eight stay the same */
{
    uint32_t pg, k;
    if (save_mode) return;
    if (PBASE[page] < 0) { ctl_say("KNOB ", i + 1u, p); return; }
    if (!(p - (uint32_t)PBASE[page] < 4u)) {
        for (pg = 0; pg < NPAGE; pg++) if (PBASE[pg] >= 0 && p - (uint32_t)PBASE[pg] < 4u && ctl_param_on(pg, i) == (int32_t)p) break;
        if (pg == NPAGE || ctl_param_on(page, i) != ctl_param_on(pg, i) || ctl_param_on(page, i ^ 4u) != ctl_param_on(pg, i ^ 4u)) { ctl_say("KNOB ", i + 1u, p); return; }
        goto_page(pg);
    }
    k = p - (uint32_t)PBASE[page];
    if (last_knob != k) t_touch[last_knob] = 0;
    last_knob = k; t_touch[k] = fm1_ms ? fm1_ms : 1u; dirty_row = 1;
    if (!store.big) ctl_say("KNOB ", i + 1u, p);
}
/* a knob's turn: d its clicks (127 the whole of an absolute one), end -1 / 1 at its stops, rel an encoder's own clicks */
static void ctl_knob(uint32_t i, int32_t d, int32_t end, int rel)
{
    static int32_t acc[8];
    static uint32_t t_was[8], sp[8];
    static uint8_t was[8] = {255, 255, 255, 255, 255, 255, 255, 255};
    int32_t p = ctl_param_on(page, i), st;
    uint32_t dt = fm1_ms - t_was[i], a = (uint32_t)(d < 0 ? -d : d);
    if (p < 0) return;
    if (was[i] != (uint8_t)p) { was[i] = (uint8_t)p; acc[i] = 0; sp[i] = 0; }
    t_was[i] = fm1_ms;
    sp[i] = (dt >= 200u ? 0u : sp[i] * (200u - dt) / 200u) + a * 16u;   /* the speed: a leaky count (Bluetooth brings them in bunches) */
    if (PD[p].kind == K_TUNE) {                         /* slow: two cents a click; quick: up to 75 */
        if (!d) return;
        param_set((uint32_t)p, par[p] + d * (sp[i] < 48u ? 2 : sp[i] < 96u ? 10 : sp[i] < 192u ? 30 : 75));
    } else if (end) { param_set((uint32_t)p, end > 0 ? PD[p].hi : PD[p].lo); acc[i] = 0; }
    else {
        int32_t f = rel ? 1024 : (PD[p].hi - PD[p].lo) * 1024 / 127;
        if (is_choice((uint32_t)p)) f = 256;            /* four clicks a choice */
        if (!d) return;
        acc[i] += d * f;
        st = acc[i] / 1024;
        acc[i] -= st * 1024;
        if (!st) return;
        param_set((uint32_t)p, par[p] + st);
    }
    ctl_show((uint32_t)p, i);
}

/* ---- what the buttons do */
static const char *const VN[8] = {"1", "2", "3", "4", "5", "6", "7", "8"};
static void act_hands(int on)
{
    auto_on = on != 0;
    if (auto_on && !par[P_ADENS]) param_set(P_ADENS, 40);
    say(auto_on ? "MANI: SUONANO" : "MANI: FERME", 0);
}
static void act_hold_all(void)
{
    if (par[P_MODE]) { pedal_set(!pedal); say(pedal ? "HOLD: LE NOTE RESTANO" : "HOLD: SPENTO", 0); }
    else if (hold_mask) { hold_mask = 0; engine_gates(); say("HOLD: NESSUNA", 0); }
    else { hold_flip(store.voices == 4u ? 0x0Fu : 0xFFu); say("HOLD: TUTTE", 0); }
}
static void act_preset(int32_t d) { pend_preset = -1; preset_recall((cur_preset + (d > 0 ? 1u : NPRESET - 1u)) % NPRESET); }
static void act_page(int32_t d) { goto_page(page + NPAGE + (d > 0 ? 1u : NPAGE - 1u)); }
static void act_octave(int32_t d)
{
    char s[8], *e = s;
    int32_t o = (int32_t)store.oct + d;
    if (o < 0 || o > 6) o = (int32_t)store.oct;
    if (o != (int32_t)store.oct) { store.oct = (uint8_t)o; settings_touch(); engine_update(); dirty_row = 1; }
    o -= 3;
    if (o < 0) { *e++ = '-'; o = -o; } else if (o) *e++ = '+';
    cat_u(e, (uint32_t)o);
    say("OTTAVA ", s);
}
static void act_hold(uint32_t v, int on)
{
    uint32_t b = 1u << v;
    if (((hold_mask & b) != 0u) != (on != 0)) hold_flip(b);
    say(on ? "HOLD VOCE " : "LASCIA VOCE ", VN[v]);
}
static void act_mute(uint32_t v, int on)
{
    if (on) v_mute |= (uint8_t)(1u << v); else v_mute &= (uint8_t)~(1u << v);
    engine_update(); dirty_hdr = 1;
    say(on ? "MUTE VOCE " : "SUONA VOCE ", VN[v]);
}
static void act_solo(uint32_t v, int on)
{
    if (on) v_solo |= (uint8_t)(1u << v); else v_solo &= (uint8_t)~(1u << v);
    engine_update(); dirty_hdr = 1;
    say(on ? "SOLO VOCE " : "SOLO TOLTO VOCE ", VN[v]);
}

/* ---- the SMC-Mixer */
static const uint8_t SMC_PG[8] = {PG_T1, PG_M1, PG_TIME, PG_TOUCH, PG_LFO, PG_DEL, PG_DIST, PG_AUTO};
static struct {
    uint32_t lit[2], known[2];
    uint8_t lv[8], last[8], picked, seen, pend, on, heard, daw, kv[8], kseen;
} smc;
static uint32_t smc_lv(uint32_t n) { return (uint32_t)par[P_LVL + n] * 127u / 100u; }
static void smc_fresh(void)
{
    uint32_t i;
    memset(&smc, 0, sizeof smc);
    smc.pend = 0xFFu;
    for (i = 0; i < 8u; i++) smc.lv[i] = (uint8_t)smc_lv(i);
    smc.on = 1;
}
static void smc_fader(uint32_t n, uint32_t v14)
{
    uint32_t b = 1u << n, v = v14 >> 7, s, cur = smc_lv(n), crossed;
    if (cur != smc.lv[n]) { smc.lv[n] = (uint8_t)cur; smc.picked &= (uint8_t)~b; smc.pend |= (uint8_t)b; }   /* moved here */
    s = smc.lv[n];
    crossed = (smc.seen & b) && ((smc.last[n] < s) != (v < s));
    smc.last[n] = (uint8_t)v;
    smc.seen |= (uint8_t)b;
    if (!(smc.picked & b)) {                            /* soft takeover: within 2 of the value, or across it */
        if (!crossed && (v + 2u < s || v > s + 2u)) {
            char t[24], *e = cat(t, "FADER ");
            e = cat_u(e, n + 1u);
            cat(e, v < s ? ": VAI SU" : ": VAI GIU'");
            say(t, 0);
            return;
        }
        smc.picked |= (uint8_t)b;
    }
    param_set(P_LVL + n, (int32_t)((v14 * 100u + 8191u) / 16383u));
    smc.lv[n] = (uint8_t)smc_lv(n);
    smc.pend |= (uint8_t)b;
    ctl_say("FADER ", n + 1u, P_LVL + n);
}
static uint32_t smc_page_of(void)                       /* the square of the page on the screen; 8 none */
{
    uint32_t i;
    for (i = 0; i < 8u; i++) if (SMC_PG[i] == page || (page < NPAGE && PBASE[page] >= 0 && ctl_param_on(SMC_PG[i], 0) == ctl_param_on(page, 0) && ctl_param_on(SMC_PG[i], 7) == ctl_param_on(page, 7))) return i;
    return 8;
}
static void smc_button(uint32_t n)                      /* Mackie Control's notes, on the press */
{
    uint32_t k = n & 7u;
    if (n < 0x08u) { act_hold(k, !(hold_mask >> k & 1u)); return; }
    if (n < 0x10u) { act_solo(k, !(v_solo >> k & 1u)); return; }
    if (n < 0x18u) { act_mute(k, !(v_mute >> k & 1u)); return; }
    if (n < 0x20u) { goto_page(SMC_PG[k]); return; }
    switch (n) {
    case 0x5Eu: act_hands(!auto_on); break;             /* PLAY */
    case 0x5Du: silence(); say("SILENZIO", 0); break;   /* STOP */
    case 0x5Fu: act_hold_all(); break;                  /* REC */
    case 0x2Eu: case 0x5Bu: act_preset(-1); break;      /* BANK < >, << >> */
    case 0x2Fu: case 0x5Cu: act_preset(1); break;
    case 0x30u: act_page(-1); break;                    /* CHANNEL < > */
    case 0x31u: act_page(1); break;
    case 0x60u: act_octave(1); break;                   /* the cursors */
    case 0x61u: act_octave(-1); break;
    case 0x62u: tuning_set(tun_i + NTUN - 1u); break;
    case 0x63u: tuning_set(tun_i + 1u); break;
    default: break;
    }
}
static void smc_unknown(uint32_t st, uint32_t d1, uint32_t d2)
{
    static const char HX[] = "0123456789ABCDEF";
    char t[16], *e = t;
    uint32_t b[3], k;
    b[0] = st; b[1] = d1; b[2] = d2;
    for (k = 0; k < 3u; k++) { *e++ = ' '; *e++ = HX[(b[k] >> 4) & 15u]; *e++ = HX[b[k] & 15u]; }
    *e = 0;
    say("SMC ?", t);
}
static void smc_vpot(uint32_t k, uint32_t v)            /* Mackie's: bit 6 the direction, the rest the clicks */
{
    int32_t c = (int32_t)(v & 0x3Fu);
    ctl_knob(k, v & 0x40u ? -c : c, 0, 1);
}
/* In its DAW mode Mario's unit sends CCs of 7 bits (28-29/10, over Bluetooth): knobs 2..9, faders 10..17, then the
 * strips' buttons eight at a time (MUTE 14h, SOLO 1Ch, REC 24h, the square 2Ch), the transport and the arrows 34h..3Eh.
 * True Mackie Control (pitch bend faders, notes, CC 16..23 relative) is understood too: a pitch bend tells it, or a
 * value a button never has. */
static void smc_in(uint32_t pkt)
{
    uint32_t st = (pkt >> 8) & 0xFFu, ch = st & 15u, d1 = (pkt >> 16) & 0x7Fu, d2 = (pkt >> 24) & 0x7Fu, k;
    if (!smc.on) smc_fresh();
    smc.heard = 1;
    switch (st >> 4) {
    case 0xEu: smc.daw = 1; if (ch < 8u) smc_fader(ch, d2 << 7 | d1); return;
    case 0xBu:                                          /* (any channel: fader 7 comes on channel 5) */
        if (d1 >= 2u && d1 <= 15u) smc.daw = 0;
        else if ((d1 == 18u || d1 == 19u || (d1 >= 20u && d1 <= 23u && d2 && d2 != 127u))) smc.daw = 1;
        if (smc.daw && d1 >= 16u && d1 <= 23u) { smc_vpot(d1 - 16u, d2); return; }
        if (d1 >= 2u && d1 <= 9u) {                     /* endless knobs that send 0..127 */
            int32_t d;
            k = d1 - 2u;
            if (!(smc.kseen >> k & 1u)) { smc.kseen |= (uint8_t)(1u << k); smc.kv[k] = (uint8_t)d2; if (d2 && d2 != 127u) return; }
            d = (int32_t)d2 - (int32_t)smc.kv[k];
            smc.kv[k] = (uint8_t)d2;
            ctl_knob(k, d, d2 == 0u ? -1 : d2 == 127u ? 1 : 0, 0);
            return;
        }
        if (d1 >= 10u && d1 <= 17u) { smc_fader(d1 - 10u, d2 << 7 | d2); return; }
        if (d1 >= 0x14u && d1 < 0x1Cu) { act_mute(d1 - 0x14u, d2 != 0u); return; }
        if (d1 >= 0x1Cu && d1 < 0x24u) { act_solo(d1 - 0x1Cu, d2 != 0u); return; }
        if (d1 >= 0x24u && d1 < 0x2Cu) { act_hold(d1 - 0x24u, d2 != 0u); return; }
        if (d1 >= 0x2Cu && d1 < 0x34u) { if (page != SMC_PG[d1 - 0x2Cu]) goto_page(SMC_PG[d1 - 0x2Cu]); return; }
        if (d1 >= 0x34u && d1 <= 0x3Eu) {               /* on the press; PLAY, REC and cursor down are toggles on the mixer: 7F, then 00 the next press */
            if (!d2 && d1 != 0x34u && d1 != 0x36u && d1 != 0x3Cu) return;
            switch (d1) {
            case 0x34u: act_hands(!auto_on); break;
            case 0x35u: silence(); say("SILENZIO", 0); break;
            case 0x36u: act_hold_all(); break;
            case 0x37u: act_page(-1); break;
            case 0x38u: act_page(1); break;
            case 0x39u: act_preset(-1); break;
            case 0x3Au: act_preset(1); break;
            case 0x3Bu: act_octave(1); break;
            case 0x3Cu: act_octave(-1); break;
            case 0x3Du: tuning_set(tun_i + NTUN - 1u); break;
            default: tuning_set(tun_i + 1u); break;
            }
            return;
        }
        break;
    case 0x9u: case 0x8u:
        if (!ch && (d1 <= 0x31u || (d1 >= 0x5Bu && d1 <= 0x63u))) { smc.daw = 1; if ((st >> 4) == 9u && d2) smc_button(d1); return; }
        break;
    default: break;
    }
    smc_unknown(st, d1, d2);
}
static void smc_frame(uint32_t port)                    /* the LEDs and the faders' values that changed: a few a turn, once the mixer has spoken */
{
    uint32_t w[2], i, j, b, pg, budget = 4u;
    static uint32_t t;
    if (!smc.heard || fm1_ms - t < 10u) return;
    t = fm1_ms;
    for (i = 0; i < 8u; i++) {                          /* a level moved on the FM-1, or a preset: its value again, unpicked */
        uint32_t cur = smc_lv(i);
        if (cur != smc.lv[i]) { smc.lv[i] = (uint8_t)cur; smc.picked &= (uint8_t)~(1u << i); smc.pend |= (uint8_t)(1u << i); }
    }
    if (smc.daw) {
        pg = smc_page_of();
        w[0] = (uint32_t)hold_mask | (uint32_t)v_solo << 8 | (uint32_t)v_mute << 16 | (pg < 8u ? 1u << (24u + pg) : 0u);
        w[1] = (auto_on ? 2u : 1u) | (hold_mask ? 4u : 0u);     /* STOP PLAY REC: 5D 5E 5F */
        for (j = 0; j < 2u; j++) {
            uint32_t dirty = ((w[j] ^ smc.lit[j]) | ~smc.known[j]) & (j ? 7u : 0xFFFFFFFFu);
            for (i = 0; dirty && i < 32u; i++) {
                b = 1u << i;
                if (!(dirty & b)) continue;
                if (!budget-- || !ctl_out(port, 0x90u, j ? 0x5Du + i : i, (w[j] & b) ? 127u : 0u)) return;
                smc.lit[j] = (smc.lit[j] & ~b) | (w[j] & b);
                smc.known[j] |= b;
                dirty &= ~b;
            }
        }
    }
    for (i = 0; smc.pend && i < 8u; i++)
        if ((smc.pend >> i) & 1u) {
            if (!budget-- || !ctl_out(port, 0xE0u + i, smc.lv[i], smc.lv[i])) return;
            smc.pend &= (uint8_t)~(1u << i);
        }
}

/* ---- the SMK-25: M-VAVE gives no table of its defaults, so the knobs are found as they come (GRANA 1.9.5, NeckarGanga):
 * a block of eight CCs from the lowest seen (knob 1 first), the other bank the next eight; absolute or relative told by
 * the values; the transport MMC (F0 7F .. 06 cmd F7) or the SMK-25 II's SysEx (F0 35 59 10 id v F7) */
static struct {
    uint32_t keys, abs;
    uint8_t pads, sx[8], nsx, base, relc[16], kv[16], seen[2], stopped;
} smk = {.base = 0xFF};
static void smk_fresh(void) { memset(&smk, 0, sizeof smk); smk.base = 0xFF; }
/* the 25 keys in ORGANICO, from C: the first octave's whites up to the middle C the sensors 1..8, the whites after it the
 * HOLDs 1..7; the black keys the pairs, the last black of the first octave all eight, of the second no HOLD */
static uint32_t smk_sens(uint32_t k)
{
    static const uint8_t M[13] = {0x01, 0x03, 0x02, 0x0C, 0x04, 0x08, 0x30, 0x10, 0xC0, 0x20, 0xFF, 0x40, 0x80};
    return k < 13u ? M[k] : 0u;
}
static uint32_t smk_hold(uint32_t k)
{
    static const uint16_t M[12] = {0x03, 0x01, 0x0C, 0x02, 0x04, 0x30, 0x08, 0xC0, 0x10, 0x100, 0x20, 0x40};
    return k >= 13u && k < 25u ? M[k - 13u] : 0u;
}
static void smk_masks(uint32_t vl)                      /* the voices under the pads and the keys */
{
    uint32_t k, m = smk.pads, up;
    for (k = 0; k < 13u; k++) if (smk.keys >> k & 1u) m |= smk_sens(k);
    up = m & ~(uint32_t)ctl_mask;
    for (k = 0; k < NV; k++) if (up >> k & 1u) { vel[k] = (uint8_t)vl; touch_caso(k); }
    ctl_mask = (uint8_t)m;
    engine_update();
}
static void smk_key(uint32_t n, uint32_t vl)            /* vl 0: let go */
{
    uint32_t k = n == 72u ? 24u : n % 24u;
    if (par[P_MODE]) {
        if (smk.keys) { smk.keys = 0; smk_masks(100); }
        if (vl) note_on(n, vl); else note_off(n);
        return;
    }
    if (k < 13u) {
        if (vl) smk.keys |= 1u << k; else smk.keys &= ~(1u << k);
        smk_masks(vl);
    } else if (vl) hold_flip(smk_hold(k));
}
static void smk_transport(uint32_t what)                /* 1 play, 2 stop, 3 record, 4 back, 5 forward */
{
    switch (what) {
    case 1u: act_hands(1); break;
    case 2u: if (auto_on) act_hands(0); else { silence(); say("SILENZIO", 0); } break;
    case 3u: act_hold_all(); break;
    case 4u: act_preset(-1); break;
    case 5u: act_preset(1); break;
    default: break;
    }
}
static void smk_sysex(void)
{
    if (smk.nsx >= 6u && smk.sx[1] == 0x7Fu && smk.sx[3] == 0x06u) {   /* MMC: 02 play, 01 stop, 06 record, 05 rewind, 04 forward */
        uint32_t c = smk.sx[4];
        smk_transport(c == 2u || c == 3u ? 1u : c == 1u || c == 9u ? 2u : c == 6u ? 3u : c == 5u ? 4u : c == 4u ? 5u : 0u);
    } else if (smk.nsx >= 7u && smk.sx[1] == 0x35u && smk.sx[2] == 0x59u && smk.sx[5]) {
        uint32_t id = smk.sx[4];
        smk_transport(id == 0x5Eu ? 1u : id == 0x5Du ? 2u : id == 0x5Fu ? 3u : id == 0x5Bu ? 4u : id == 0x5Cu ? 5u : 0u);
    }
}
static void smk_cc(uint32_t d1, uint32_t d2)
{
    uint32_t i, k, rel;
    int32_t d;
    if (smk.base == 0xFFu || (d1 < smk.base && smk.base - d1 < 16u)) { smk.base = (uint8_t)d1; smk.seen[0] = smk.seen[1] = 0; smk.abs = 0; }
    if (d1 < smk.base || d1 >= smk.base + 16u) return;
    i = d1 - smk.base; k = i & 7u;
    /* absolute, or an encoder's steps: the last values all near 0 / 127 or near 64. A knob known absolute stays so while
     * its values change: it never sends the same value twice, an encoder does */
    if (smk.abs >> i & 1u && d2 != smk.kv[i]) smk.relc[i] = 0;
    else if ((d2 >= 1u && d2 <= 3u) || d2 >= 125u) smk.relc[i] = (uint8_t)((smk.relc[i] & 0x80u ? 0u : smk.relc[i]) < 4u ? (smk.relc[i] & 0x80u ? 0u : smk.relc[i]) + 1u : 4u);
    else if (d2 >= 61u && d2 <= 67u && d2 != 64u) smk.relc[i] = (uint8_t)(((smk.relc[i] & 0x80u ? smk.relc[i] & 0x7Fu : 0u) < 4u ? (smk.relc[i] & 0x80u ? smk.relc[i] & 0x7Fu : 0u) + 1u : 4u) | 0x80u);
    else smk.relc[i] = 0;
    rel = (smk.relc[i] & 0x7Fu) >= 3u;
    if (rel) smk.abs &= ~(1u << i);
    else if (!smk.relc[i] && d2 > 3u && d2 < 125u && (d2 < 61u || d2 > 67u)) smk.abs |= 1u << i;
    if (rel) {
        d = smk.relc[i] & 0x80u ? (int32_t)d2 - 64 : d2 < 64u ? (int32_t)d2 : (int32_t)d2 - 128;
        smk.kv[i] = (uint8_t)d2;
        ctl_knob(k, d, 0, 1);
        return;
    }
    if (smk.relc[i]) { smk.kv[i] = (uint8_t)d2; return; }   /* not told yet */
    if (!(smk.seen[i >> 3] >> k & 1u)) { smk.seen[i >> 3] |= (uint8_t)(1u << k); smk.kv[i] = (uint8_t)d2; return; }
    d = (int32_t)d2 - (int32_t)smk.kv[i];
    smk.kv[i] = (uint8_t)d2;
    ctl_knob(k, d, d2 == 0u ? -1 : d2 == 127u ? 1 : 0, 0);
}
static void smk_in(uint32_t pkt)
{
    uint32_t cin = pkt & 15u, st = (pkt >> 8) & 0xFFu, d1 = (pkt >> 16) & 0x7Fu, d2 = (pkt >> 24) & 0x7Fu, hi = st & 0xF0u, b, k;
    if (cin >= 4u && cin <= 7u) {                       /* SysEx, three bytes a packet: the transport */
        uint32_t nb = cin == 4u || cin == 7u ? 3u : cin == 6u ? 2u : 1u;
        for (k = 0; k < nb; k++) {
            b = (pkt >> (8u + 8u * k)) & 0xFFu;
            if (b == 0xF0u) smk.nsx = 0;
            if (smk.nsx < sizeof smk.sx) smk.sx[smk.nsx++] = (uint8_t)b;
            if (b == 0xF7u) { smk_sysex(); smk.nsx = 0; }
        }
        return;
    }
    if ((st & 15u) == 9u && d1 >= 36u && d1 <= 51u && hi <= 0xA0u) {   /* the pads: bank A the voices, bank B the HOLDs */
        k = d1 - 36u;
        if (hi == 0xA0u) { if (k < 8u && smk.pads >> k & 1u) { vel[k] = (uint8_t)(d2 ? d2 : 1u); engine_gates(); } }
        else if (k >= 8u) { if (hi == 0x90u && d2) { hold_flip(1u << (k - 8u)); say(hold_mask >> (k - 8u) & 1u ? "HOLD VOCE " : "LASCIA VOCE ", VN[k - 8u]); } }
        else if (hi == 0x90u && d2) { smk.pads |= (uint8_t)(1u << k); smk_masks(d2); }
        else { smk.pads &= (uint8_t)~(1u << k); smk_masks(100); }
        return;
    }
    if (hi == 0x90u || hi == 0x80u) { smk_key(d1, hi == 0x90u ? d2 : 0u); return; }
    if (hi == 0xE0u) {                                  /* the pitch strip */
        int32_t c = ((int32_t)(d2 << 7 | d1) - 8192) * 200 / 8192;
        if (c != bend_ct) { bend_ct = c; engine_update(); }
        return;
    }
    if (hi == 0xB0u && d1 >= 2u && d1 < 120u && d1 != 7u && d1 != 10u && d1 != 11u && d1 != 64u) { smk_cc(d1, d2); return; }
    midi_do(st, d1, d2);                                /* the mod strip, the pedal, the pressure, Program Change */
}

/* ---- the ports */
static void ctl_end(uint32_t mode)                      /* a profile leaves: what it held goes with it */
{
    if (mode == CTM_SMC) { smc.on = 0; if (v_mute || v_solo) { v_mute = v_solo = 0; dirty_hdr = 1; } }
    if (mode == CTM_SMK) { smk_fresh(); ctl_mask = 0; bend_ct = 0; press = 0; }
    engine_update();
}
static void ctl_notes_end(uint32_t port)
{
    uint32_t ch, n;
    for (ch = 0; ch < 16u; ch++) for (n = 0; n < 128u; n++) if (ctl[port].held[ch][n >> 3] >> (n & 7u) & 1u) {
        if (par[P_MODE]) note_off(n); else midi_do(0x80u | ch, n, 0);
    }
    memset(ctl[port].held, 0, sizeof ctl[port].held);
}
static void ctl_link(uint32_t port, uint32_t mode)      /* a controller has come (or its profile changed) */
{
    if (ctl[port].link && ctl[port].mode == mode) return;
    if (ctl[port].link) { ctl_notes_end(port); ctl_end(ctl[port].mode); }
    else ctl[port].n = 0;
    ctl[port].link = 1; ctl[port].mode = (uint8_t)mode;
    if (mode == CTM_SMC) smc_fresh();
    if (mode == CTM_SMK) smk_fresh();
    dirty_hdr = 1; if (page == PG_USB || page == PG_BT) dirty_row = 1;
}
static void ctl_lost(uint32_t port)
{
    if (!ctl[port].link) return;
    ctl[port].link = 0;
    ctl_notes_end(port);
    ctl_end(ctl[port].mode);
    dirty_hdr = 1; if (page == PG_USB || page == PG_BT) dirty_row = 1;
}
static void ctl_in(uint32_t port, uint32_t pkt)         /* a USB-MIDI packet, wherever it came from */
{
    uint32_t cin = pkt & 15u, st = (pkt >> 8) & 0xFFu, hi = st & 0xF0u, n = (pkt >> 16) & 0x7Fu;
    if (cin == 0xFu || !ctl[port].link) return;         /* (the clock: OCTO has no use for it) */
    if (cin < 4u) return;
    if (cin >= 8u) {
        if ((st >> 4) != cin) return;
        ctl[port].n++; ctl[port].last = pkt;
        if (hi == 0x90u && (pkt >> 24 & 0x7Fu)) ctl[port].held[st & 15u][n >> 3] |= (uint8_t)(1u << (n & 7u));
        else if (hi == 0x80u || hi == 0x90u) ctl[port].held[st & 15u][n >> 3] &= (uint8_t)~(1u << (n & 7u));
    }
    if (ctl[port].mode == CTM_SMK) smk_in(pkt);
    else if (cin < 8u) return;                          /* SysEx: the SMK-25's transport only */
    else if (ctl[port].mode == CTM_SMC) smc_in(pkt);
    else midi_in(st, n, (pkt >> 24) & 0x7Fu);
}
static uint32_t ctl_auto(const char *name, uint32_t set)   /* PROFILO: 0 AUTO (SMC or SMK in the name), 1 MIDI, 2 SMC, 3 SMK-25 */
{
    uint32_t i;
    if (set) return set - 1u;
    for (i = 0; name[i] && name[i + 1u] && name[i + 2u]; i++)
        if ((name[i] | 32) == 's' && (name[i + 1u] | 32) == 'm') {
            if ((name[i + 2u] | 32) == 'c') return CTM_SMC;
            if ((name[i + 2u] | 32) == 'k') return CTM_SMK;
        }
    return CTM_MIDI;
}
