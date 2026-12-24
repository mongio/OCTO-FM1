/* SPDX-License-Identifier: GPL-3.0-only */
/* OCTO 0.2: the two ways a controller reaches the FM-1, and their pages under GLO. Included by octo_panel.c.
 *
 * BLUETOOTH  the FM-1 as a BLE-MIDI central, one controller at a time: GRANA's glue (grana_bt.c), on Optimist's stack
 *            (w0ts/optimist, src/ble/, GPL-3.0-only OR MPL-2.0), its way around it after fm1-dock's HX (joakimeriksson).
 *            The radio starts the first time BLUETOOTH is ON, never before, and only with the unit's stored trims.
 * USB        the port as a host (usbhost/): one USB-MIDI controller, alone or behind a hub. The FM-1 gives no 5 V: a
 *            powered hub or adapter does. While it is a host the computer does not see the FM-1. */
#if !defined(GRANA_WEB) && !defined(DINGHY_HOST)
#define PORTS_HW 1
#else
#define PORTS_HW 0
#endif
static const char *const PROFN[4] = {"AUTO", "MIDI", "SMC", "SMK-25"};
static const char *const PROFL[4] = {"DAL NOME", "MIDI", "SMC-MIXER", "SMK-25"};
static const char *const MODEN2[3] = {"MIDI", "SMC-MIXER", "SMK-25"};
static void hex_msg(char *e, uint32_t pk)               /* "B0 02 7F" */
{
    uint32_t k;
    for (k = 1; k < 4u; k++) { hex2(e, pk >> (8u * k) & 255u); e += 2; *e++ = k < 3u ? ' ' : 0; }
}

#if PORTS_HW
/* ================================================================ Bluetooth */
#define BLE_DEVICE_NAME "OCTO"
#define FELUCCA_BLE_CENTRAL 1
#define RING_PUBLISH_BT() __asm__ volatile("" ::: "memory")
static struct { uint8_t flat; } dualcfg;                /* (Optimist's second-core test switch: not here) */
#include "ble/ble_stack.c"
#include "ble/ble_vm.c"
#define BTQ 64u
static uint32_t bt_in_q[BTQ], bt_out_q[BTQ], bt_out_ms[BTQ];
static volatile uint32_t bti_w, bti_r, bto_w, bto_r;
static volatile uint8_t bt_out_on, bt_gone;
static uint8_t bt_was_conn, bt_up, bt_rf_src, bt_held_boot, bt_kept_new, bt_attached;
static struct ble_rf_trims bt_use;
enum { BTS_OFF, BTS_NOCAL, BTS_HELD, BTS_IDLE, BTS_SCAN, BTS_CONNECTING, BTS_LINK, BTS_LOST };
static const char *const BT_STN[8] = {"SPENTO", "NO CALIBRAZIONE", "FERMO (AVVIO FALLITO)", "ACCESO", "CERCO", "COLLEGO...", "COLLEGATO", "PERSO"};
static uint8_t bt_scan_on, bt_rescan, bt_rescan_at, bt_lost;
static uint32_t bt_scan_t0, bt_try_t0, bt_wait_t0, bt_seen_gen;
static struct ble_scan_tab bt_found;
static uint8_t bt_sel;                                  /* DISPOSITIVO: the row the knob points at */
static uint8_t bt_fail, bt_fail_code, bt_tries, bt_was_cs;
enum { BTF_NONE, BTF_TIMEOUT = 0xF0u };

BLE_API void ble_app_state(void)                        /* the BLE interrupts, or the main loop with them held */
{
    uint8_t c = (uint8_t)ble_connected();
    bt_out_on = (uint8_t)ble_midi_ready();
    if (!bt_out_on) bto_r = bto_w;
    if (bt_was_conn && !c) bt_gone = 1;
    bt_was_conn = c;
}
BLE_API int ble_app_midi_peek(uint32_t *pkt, uint32_t *t_ms)
{
    if (bto_r == bto_w) return 0;
    RING_PUBLISH_BT();
    *pkt = bt_out_q[bto_r % BTQ];
    *t_ms = bt_out_ms[bto_r % BTQ];
    return 1;
}
BLE_API void ble_app_midi_pop(void) { RING_PUBLISH_BT(); bto_r++; }
BLE_API void ble_app_bond(const uint8_t rand[8], uint16_t ediv, const uint8_t ltk[16]) { (void)rand, (void)ediv, (void)ltk; }
BLE_API void ble_app_peer_id(const uint8_t irk[16], const uint8_t addr[6], uint8_t addr_rand) { (void)irk, (void)addr, (void)addr_rand; }
BLE_API void ble_app_central_keys(const struct ble_keys *k) { (void)k; }   /* (the SMC-Mixer refuses a kept bond: paired again each time, as GRANA 1.4.4) */
BLE_API void ble_app_midi_in(uint32_t pkt, uint16_t ts, uint16_t last_ts)
{
    uint32_t cin = pkt & 15u;
    (void)ts, (void)last_ts;
    if (cin < 4u || cin > 0xEu) return;
    if (bti_w - bti_r >= BTQ) return;
    bt_in_q[bti_w % BTQ] = pkt;
    RING_PUBLISH_BT();
    bti_w++;
}
static int bt_vm_rd(void *ctx, uint32_t off, uint8_t *dst, uint32_t n) { (void)ctx; return flash_ok ? st_read(off, dst, n) : -1; }

static void bt_boot(void)                               /* the first turn of the loop: the trims, the two vectors, masked. Nothing of the radio */
{
    struct ble_vm_info info;
    struct ble_rf_trims vm;
    int complete, save;
    uint32_t f;
    complete = ble_vm_scan(bt_vm_rd, 0, &info, &vm, 0, 0);
    bt_rf_src = (uint8_t)ble_rf_choose(complete, &vm, info.area, store.bt_kept + 8, &bt_use, &save);
    if (save) bt_kept_new = 1;
    f = irq_save();
    fm1_guard_unlock_top();                             /* the vectors: the write limit over the table */
    ble_hw_wl82_attach();
    fm1_guard_lock_top();
    irq_restore(f);
    bt_attached = 1;
    bt_held_boot = (uint8_t)(store.bt_auto && bt_rf_src != BLE_RF_NONE && !ble_boot_radio(1, bootguard.failed, 1));
}
static int bt_radio_start(void)                         /* the first ON: the radio, the baseband, the stack */
{
    uint8_t a[6], rnd_a;
    uint32_t i, f;
    if (bt_up) return 1;
    if (bt_rf_src == BLE_RF_NONE || bt_held_boot || !bt_attached) return 0;
    rnd_a = ble_hw_addr(a);
    if (rnd_a && store.bt_kept[6] == 0xA5u && (store.bt_kept[5] >> 6) == 3u) {
        for (i = 0; i < 6u; i++) a[i] = store.bt_kept[i];
    } else if (rnd_a) {
        for (i = 0; i < 6u; i++) store.bt_kept[i] = a[i];
        store.bt_kept[6] = 0xA5u;
        bt_kept_new = 1;
    }
    f = irq_save();
    ble_init(a, rnd_a);
    ble_rf_copy_get(store.bt_kept + 8, &bt_use);
    ble_hw_wl82_start(&bt_use);
    ble_enable(1);                                      /* advertising too: a computer or a tablet may connect to OCTO */
    irq_restore(f);
    fm1_ble_irqs_hold(0);
    bt_up = 1;
    return 1;
}
static uint8_t bt_on;
static uint32_t bt_state(void)
{
    uint8_t cs;
    if (!bt_on) return BTS_OFF;
    if (!bt_up) return bt_rf_src == BLE_RF_NONE ? BTS_NOCAL : BTS_HELD;
    if (ble_connected()) return BTS_LINK;
    if (bt_scan_on) return BTS_SCAN;
    cs = ble_central_state();
    if (cs == BLE_CS_CONNECTING || cs == BLE_CS_SETUP) return BTS_CONNECTING;
    return bt_lost ? BTS_LOST : BTS_IDLE;
}
static void bt_set(uint32_t on)
{
    on = on ? 1u : 0u;
    if (on == bt_on) return;
    bt_on = (uint8_t)on;
    if (on && !bt_radio_start()) return;
    if (!bt_up) return;
    fm1_ble_irqs_hold(1);
    if (!on) { ble_ll_scan(0); ble_central_cancel(); bt_scan_on = 0; }
    ble_enable((int)on);
    fm1_ble_irqs_hold(0);
    bt_lost = 0;
    if (!on) { ctl_lost(PORT_BT); bti_r = bti_w; }
}
static void bt_scan(int on)
{
    if (!bt_up) return;
    fm1_ble_irqs_hold(1);
    if (on && ble_central_state() == BLE_CS_CONNECTING) ble_central_cancel();
    ble_ll_scan(on);
    fm1_ble_irqs_hold(0);
    bt_scan_on = (uint8_t)(on != 0);
    if (on) { ble_scan_clear(&bt_found); bt_scan_t0 = fm1_ms; }
}
static void bt_cancel(void) { fm1_ble_irqs_hold(1); ble_central_cancel(); fm1_ble_irqs_hold(0); }
static void bt_connect(void)                            /* to the remembered one */
{
    struct ble_peer p;
    uint32_t i;
    memset(&p, 0, sizeof p);
    for (i = 0; i < 6u; i++) p.addr[i] = store.bt_dev_addr[i];
    p.addr_rand = store.bt_dev_rand;
    fm1_ble_irqs_hold(1);
    (void)ble_central_connect(&p);
    bt_tries++;
    fm1_ble_irqs_hold(0);
    bt_try_t0 = fm1_ms ? fm1_ms : 1u;
}
static void bt_step(void)
{
    static uint32_t was = 0xFFu;
    uint32_t st;
    if (!bt_on || !bt_up) { was = 0xFFu; return; }
    if (bt_gone) {                                      /* what it held goes with it */
        bt_gone = 0;
        ctl_lost(PORT_BT);
        if (!ble_connected()) bti_r = bti_w;
        bt_lost = 1;
        bt_wait_t0 = fm1_ms ? fm1_ms : 1u;
    }
    if (ble_connected()) ctl_link(PORT_BT, ctl_auto(store.bt_dev_ok ? store.bt_dev_name : "", store.bt_mode));
    while (bti_r != bti_w) {
        uint32_t pkt;
        RING_PUBLISH_BT();
        pkt = bt_in_q[bti_r % BTQ];
        RING_PUBLISH_BT();
        bti_r++;
        ctl_in(PORT_BT, pkt);
    }
    if (bt_scan_on) {                                   /* the reports into the list, 10 s */
        uint8_t pdu[2 + 37], idx[BLE_SCAN_N];
        uint16_t rssi;
        uint32_t n, nf, i, j;
        while ((n = ble_ll_scan_take(pdu, &rssi)) != 0u) ble_scan_add(&bt_found, pdu, n, rssi, fm1_ms);
        ble_scan_age(&bt_found, fm1_ms);
        if (bt_found.gen != bt_seen_gen) { bt_seen_gen = bt_found.gen; if (page == PG_BT) dirty_row = 1; }
        if (bt_rescan && fm1_ms - bt_scan_t0 > 6000u) {   /* the remembered one by its name: its address now */
            nf = ble_scan_list(&bt_found, idx);
            bt_scan(0);
            bt_rescan = 0;
            for (i = 0; i < nf; i++) {
                const struct ble_found *f = &bt_found.e[idx[i]];
                for (j = 0; j < BLE_NAME_MAX && f->name[j] == store.bt_dev_name[j] && f->name[j]; j++) {}
                if (store.bt_dev_name[0] && f->name[j] == store.bt_dev_name[j]) {
                    for (j = 0; j < 6u; j++) store.bt_dev_addr[j] = f->addr[j];
                    store.bt_dev_rand = f->addr_rand;
                    settings_touch();
                    break;
                }
            }
            bt_wait_t0 = 0;
        } else if (!bt_rescan && fm1_ms - bt_scan_t0 > 10000u) {
            nf = ble_scan_list(&bt_found, idx);
            bt_scan(0);
            if (page == PG_BT) dirty_row = 1;
            say(nf ? "SCEGLI E PREMI OCT+" : "NESSUNO TROVATO", 0);
            if (nf && page == PG_BT) bt_sel = 1;
        }
    }
    st = bt_state();
    if (st == BTS_LINK) {
        bt_try_t0 = 0; bt_lost = 0;
        if (bt_tries) { bt_tries = 0; bt_rescan_at = 0; bt_fail = BTF_NONE; }
    } else if (store.bt_dev_ok && !bt_scan_on) {        /* the remembered controller: 8 s, a pause of 2 s, again */
        uint8_t cs = ble_central_state();
        if (cs == BLE_CS_CONNECTING && bt_try_t0 && fm1_ms - bt_try_t0 > 8000u) {
            bt_cancel();
            bt_try_t0 = 0; bt_wait_t0 = fm1_ms ? fm1_ms : 1u;
            bt_fail = BTF_TIMEOUT; bt_fail_code = 0;
        } else if (cs == BLE_CS_IDLE && bt_was_cs != BLE_CS_IDLE) {   /* an attempt ended without a link: why */
            uint8_t f = ble_central_fail();
            if (f != BLE_CF_NONE || bt_fail != BTF_TIMEOUT) { bt_fail = f ? f : BLE_CF_LOST; bt_fail_code = ble_central_code(); }
            bt_wait_t0 = fm1_ms ? fm1_ms : 1u;
        } else if (cs == BLE_CS_IDLE && (!bt_wait_t0 || fm1_ms - bt_wait_t0 > 2000u)) {
            if (bt_tries >= 3u && bt_tries != bt_rescan_at) {   /* not answering where it was: look for its name */
                bt_rescan_at = bt_tries; bt_rescan = 1; bt_scan(1);
            } else { bt_connect(); bt_wait_t0 = 0; }
        }
        bt_was_cs = ble_central_state();
    }
    if (st != was) { was = st; dirty_hdr = 1; if (page == PG_BT) dirty_row = 1; }
}
static uint32_t bt_nrows(void) { uint8_t idx[BLE_SCAN_N]; return 1u + ble_scan_list(&bt_found, idx) + 2u; }
static void bt_row_text(uint32_t r, char *s)            /* DISPOSITIVO: the remembered one, those found, CERCA, DIMENTICA */
{
    uint8_t idx[BLE_SCAN_N];
    uint32_t n = ble_scan_list(&bt_found, idx), i;
    if (r == 0u) {
        if (!store.bt_dev_ok) { cat(s, "NESSUNO"); return; }
        for (i = 0; i < BLE_NAME_MAX && store.bt_dev_name[i]; i++) s[i] = store.bt_dev_name[i];
        s[i] = 0;
        if (!i) cat(s, "SENZA NOME");
    } else if (r - 1u < n) {
        const struct ble_found *f = &bt_found.e[idx[r - 1u]];
        cat(cat(s, f->midi ? "" : "? "), f->name[0] ? f->name : "SENZA NOME");
    } else cat(s, r - 1u == n ? "CERCA" : "DIMENTICA");
}
static void bt_confirm(void)                            /* OCT+ on the BLUETOOTH page */
{
    uint8_t idx[BLE_SCAN_N];
    uint32_t n = ble_scan_list(&bt_found, idx), i;
    if (!bt_on) { bt_set(1); dirty_row = 1; if (!bt_up) return; if (bt_sel == 0u && !store.bt_dev_ok) { bt_rescan = 0; bt_scan(1); } return; }
    if (!bt_up) return;
    if (bt_sel == 0u) {
        if (!store.bt_dev_ok) { bt_rescan = 0; bt_scan(1); }   /* nobody yet: look around */
        else if (!ble_connected()) { if (bt_scan_on) bt_scan(0); bt_rescan = 0; bt_wait_t0 = 0; bt_try_t0 = 0; }
    } else if (bt_sel - 1u < n) {                       /* a found one: remembered, connected to */
        const struct ble_found *f = &bt_found.e[idx[bt_sel - 1u]];
        for (i = 0; i < 6u; i++) store.bt_dev_addr[i] = f->addr[i];
        store.bt_dev_rand = f->addr_rand;
        for (i = 0; i <= BLE_NAME_MAX; i++) store.bt_dev_name[i] = f->name[i];
        store.bt_dev_ok = 1;
        bt_fail = BTF_NONE; bt_tries = 0; bt_rescan_at = 0;
        settings_touch();
        if (bt_scan_on) bt_scan(0);
        if (ble_connected()) bt_cancel();
        bt_wait_t0 = 0; bt_try_t0 = 0; bt_sel = 0;
    } else if (bt_sel - 1u == n) { bt_rescan = 0; bt_scan(1); }
    else {
        store.bt_dev_ok = 0; store.bt_dev_name[0] = 0;
        bt_fail = BTF_NONE; bt_tries = 0; bt_rescan_at = 0;
        settings_touch();
        if (bt_scan_on) bt_scan(0);
        bt_cancel();
        bt_sel = 0;
        say("DIMENTICATO", 0);
    }
    dirty_row = 1;
}
static const char *bt_why(void)
{
    switch (bt_fail) {
    case BTF_TIMEOUT: return "NON RISPONDE";
    case BLE_CF_NO_MIDI: return "NIENTE MIDI";
    case BLE_CF_PAIRING: return "ABBINAMENTO";
    case BLE_CF_AUTH: case BLE_CF_NEED_MITM: return "VUOLE UN CODICE";
    case BLE_CF_GATT: return "ERRORE GATT";
    case BLE_CF_KEY: return "CHIAVE";
    default: return bt_fail_code == 0x3Eu ? "NESSUN LINK" : "LINK PERSO";
    }
}

/* ================================================================ USB */
static uint8_t us_state;                                /* what the host said last: UH_MSG_* */
static uint8_t us_want;
static void us_set(uint32_t host)
{
    us_want = host != 0;
    if (!host) ctl_lost(PORT_USB);
    usb_host_switch(host);
    uhi_r = uhi_w;
}
static void us_step(void)
{
    uint32_t m = usb_host_message();
    if (m) {
        us_state = (uint8_t)m; dirty_hdr = 1; if (page == PG_USB) dirty_row = 1;
        if (m == UH_MSG_MIDI) say("USB: ", usb_host_name()[0] ? usb_host_name() : "CONTROLLER");
        else if (m == UH_MSG_LOST) say("USB: SCOLLEGATO", 0);
    }
    if (!usb_host_connected()) { ctl_lost(PORT_USB); uhi_r = uhi_w; return; }
    ctl_link(PORT_USB, ctl_auto(usb_host_name(), store.usb_mode));
    while (uhi_r != uhi_w) {
        uint32_t pkt;
        RING_PUBLISH();
        pkt = uh_in_q[uhi_r % UHQ];
        RING_PUBLISH();
        uhi_r++;
        ctl_in(PORT_USB, pkt);
    }
}
static int ctl_out(uint32_t port, uint32_t st, uint32_t d1, uint32_t d2)
{
    uint32_t pkt = (st >> 4) | st << 8 | (d1 & 0x7Fu) << 16 | (d2 & 0x7Fu) << 24;
    if (port == PORT_BT) {
        if (!bt_out_on || bto_w - bto_r >= BTQ - 2u) return 0;
        bt_out_q[bto_w % BTQ] = pkt;
        bt_out_ms[bto_w % BTQ] = fm1_ms;
        RING_PUBLISH_BT();
        bto_w++;
        return 1;
    }
    if (!uh.on || !uh.run) return 0;
    if (!uh.out_mps) return 1;                          /* (it has no way in: nothing to say) */
    {
        uint32_t f = irq_save();
        int ok = midi_out_try(pkt);
        irq_restore(f);
        return ok;
    }
}
static void ports_step(void)
{
    static uint8_t inited;
    if (!inited) { inited = 1; bt_boot(); if (store.bt_auto) bt_set(1); if (store.usb_auto) us_set(1); }
    bt_step();
    us_step();
    if (ctl[PORT_BT].link && ctl[PORT_BT].mode == CTM_SMC) smc_frame(PORT_BT);
    else if (ctl[PORT_USB].link && ctl[PORT_USB].mode == CTM_SMC) smc_frame(PORT_USB);
    if (bt_kept_new) { bt_kept_new = 0; settings_touch(); }
}
static uint32_t ports_mark(void) { return (bt_on ? 1u : 0u) | (us_want ? 4u : 0u); }
#else
/* in the simulator the pages are there to look at; a test (or the page's Web MIDI) plays a controller's part */
static uint8_t bt_on, us_want, bt_sel;
static uint32_t sim_out[64], sim_nout;
static int ctl_out(uint32_t port, uint32_t st, uint32_t d1, uint32_t d2) { sim_out[sim_nout++ & 63u] = port << 24 | st << 16 | d1 << 8 | d2; return 1; }
static void bt_set(uint32_t on) { bt_on = on != 0; if (!on) ctl_lost(PORT_BT); }
static void us_set(uint32_t on) { us_want = on != 0; if (!on) ctl_lost(PORT_USB); }
static uint32_t bt_nrows(void) { return 3; }
static void bt_row_text(uint32_t r, char *s) { cat(s, r == 0u ? "NESSUNO" : r == 1u ? "CERCA" : "DIMENTICA"); }
static void bt_confirm(void) { say("SOLO SULL'FM-1 VERO", 0); }
static void ports_step(void)
{
    uint32_t i;
    for (i = 0; i < NPORT; i++) if (ctl[i].link && ctl[i].mode == CTM_SMC) { smc_frame(i); break; }
}
static uint32_t ports_mark(void) { return (bt_on ? 1u : 0u) | (us_want ? 4u : 0u); }
#ifdef GRANA_WEB
WEB_EXPORT("ctl_link") void web_ctl_link(uint32_t port, uint32_t mode) { ctl_link(port % NPORT, mode % 3u); }
WEB_EXPORT("ctl_lost") void web_ctl_lost(uint32_t port) { ctl_lost(port % NPORT); }
WEB_EXPORT("ctl_in") void web_ctl_in(uint32_t port, uint32_t pkt) { ctl_in(port % NPORT, pkt); }
WEB_EXPORT("ctl_sent") uint32_t *web_ctl_sent(void) { return sim_out; }
WEB_EXPORT("ctl_nsent") uint32_t web_ctl_nsent(void) { uint32_t n = sim_nout; sim_nout = 0; return n; }
WEB_EXPORT("masks") uint32_t web_masks(void) { return (uint32_t)hold_mask | (uint32_t)ctl_mask << 8 | (uint32_t)v_mute << 16 | (uint32_t)v_solo << 24; }
#endif
#endif

/* ================================================================ the pages: USB K1 PORTA, K2 PROFILO, K3 ALL'AVVIO
 *                                          BLUETOOTH K1, K2 DISPOSITIVO (OCT+ acts), K3 PROFILO, K4 ALL'AVVIO */
static uint32_t port_mark_of(uint32_t p) { return ctl[p].link ? 2u : ports_mark() >> (2u * p) & 1u; }
static void port_text(uint32_t k, char *s, int full)
{
    if (page == PG_USB) {
        if (k == 0u) cat(s, us_want ? (full ? "CONTROLLER" : "CONTR.") : (full ? "COMPUTER" : "COMP."));
        else if (k == 1u) cat(s, (full ? PROFL : PROFN)[store.usb_mode & 3u]);
        else cat(s, store.usb_auto ? "SI" : "NO");
    } else if (k == 0u) cat(s, bt_on ? "SI" : "NO");
    else if (k == 1u) {
        char t[32];
        t[0] = 0; bt_row_text(bt_sel, t);
        if (!full) { uint32_t i; for (i = 0; t[i]; i++) if (i == 7u) { t[i] = 0; break; } }
        cat(s, t);
    } else if (k == 2u) cat(s, (full ? PROFL : PROFN)[store.bt_mode & 3u]);
    else cat(s, store.bt_auto ? "SI" : "NO");
}
static uint8_t step3(uint8_t v, int32_t d) { int32_t m = (int32_t)v + (d > 0 ? 1 : -1); return (uint8_t)(m < 0 ? 0 : m > 3 ? 3 : m); }
static void port_knob(uint32_t k, int32_t d)
{
    if (page == PG_USB) {
        if (k == 0u) { if ((d > 0) != (us_want != 0)) us_set(d > 0); return; }
        if (k == 1u) store.usb_mode = step3(store.usb_mode, d); else store.usb_auto = d > 0;
    } else {
        if (k == 0u) { bt_set(d > 0); return; }
        if (k == 1u) { int32_t r = (int32_t)bt_sel + (d > 0 ? 1 : -1), n = (int32_t)bt_nrows(); bt_sel = (uint8_t)(r < 0 ? 0 : r >= n ? n - 1 : r); return; }
        if (k == 2u) store.bt_mode = step3(store.bt_mode, d); else store.bt_auto = d > 0;
    }
    settings_touch();
}
static void port_last(int32_t y, uint32_t p)
{
    char s[40], *e = s;
    if (!ctl[p].n) { line(y, "MESSAGGI", "NIENTE", C_DM); return; }
    e = cat_u(e, ctl[p].n); e = cat(e, "   "); hex_msg(e, ctl[p].last);
    line(y, "MESSAGGI", s, C_TXT);
}
static void draw_usb(void)
{
    const char *st = "COMPUTER";
    uint32_t c = C_TXT;
    bg();
#if PORTS_HW
    if (us_want) {
        st = usb_host_connected() ? "COLLEGATO" : us_state == UH_MSG_NOMIDI ? "NON E' MIDI" : us_state == UH_MSG_LOW ? "TROPPO LENTO" : us_state == UH_MSG_LOST ? "SCOLLEGATO" : "ASPETTO";
        c = usb_host_connected() ? 0x5CE08A : 0xFFC94D;
    }
    line(18, "PORTA USB", st, c);
    line(38, "CONTROLLER", usb_host_name()[0] ? usb_host_name() : "-", C_TXT);
#else
    line(18, "PORTA USB", us_want ? "SIMULATORE" : st, c);
    line(38, "CONTROLLER", "-", C_TXT);
#endif
    line(58, "PROFILO", ctl[PORT_USB].link ? MODEN2[ctl[PORT_USB].mode] : "-", 0x3FE0C0);
    port_last(78, PORT_USB);
    if (us_want) { vg_text_al(120, 102, &F_XS, "SERVE UN HUB USB ALIMENTATO", C_DM, 256, 1); vg_text_al(120, 117, &F_XS, "IL COMPUTER ORA NON VEDE L'FM-1", C_DM, 256, 1); }
    else { vg_text_al(120, 102, &F_XS, "KNOB 1: CONTROLLER PER SMC-MIXER,", C_DM, 256, 1); vg_text_al(120, 117, &F_XS, "SMK-25 E ALTRI USB-MIDI", C_DM, 256, 1); }
}
static void draw_bt(void)
{
    char t[32];
    bg();
    t[0] = 0;
#if PORTS_HW
    {
        char s[40], *e;
        uint32_t st = bt_state();
        e = cat(s, st == BTS_SCAN && bt_rescan ? "LO CERCO..." : BT_STN[st]);
        if (st == BTS_SCAN && !bt_rescan) { *e++ = ' '; cat_u(e, bt_nrows() - 3u); }
        line(18, "BLUETOOTH", s, st == BTS_LINK ? 0x5CE08A : st == BTS_NOCAL || st == BTS_HELD ? C_WARN : C_TXT);
        if (st == BTS_LINK && !bt_out_on) line(98, "MIDI", "NON PRONTO", 0xFFC94D);
        else if (bt_fail && st != BTS_LINK && st != BTS_OFF) { e = cat(s, bt_why()); if (bt_fail_code) { *e++ = ' '; hex2(e, bt_fail_code); e += 2; } if (bt_tries > 1u) { e = cat(e, " X"); cat_u(e, bt_tries); } line(98, "ULTIMA PROVA", s, 0xFFC94D); }
    }
#else
    line(18, "BLUETOOTH", "SIMULATORE", C_TXT);
#endif
    bt_row_text(0, t);
    line(38, "CONTROLLER", t, C_TXT);
    line(58, "PROFILO", ctl[PORT_BT].link ? MODEN2[ctl[PORT_BT].mode] : "-", 0x3FE0C0);
    port_last(78, PORT_BT);
    vg_text_al(120, 119, &F_XS, !bt_on ? "KNOB 1 O OCT+ LO ACCENDE" : bt_sel ? "OCT+: FA QUELLO CHE DICE KNOB 2" : "KNOB 2 SCEGLIE, OCT+ CONFERMA", C_DM, 256, 1);
}
