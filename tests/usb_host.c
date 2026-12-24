/* SPDX-License-Identifier: GPL-3.0-only */
/* The USB host (firmware/src/usbhost/usb_host.c) against a model of the port: a controller alone or behind a hub, slow
 * to answer, not MIDI, unplugged and plugged again. The model checks addresses, resets and the hub's requests.
 *   cc -g -fsanitize=address,undefined -o build/host/usb_host tests/usb_host.c && build/host/usb_host */
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#define FELUCCA_USB_HOST 1
#define FELUCCA_USB_HOST_NAME 1
#define RING_PUBLISH() ((void)0)
enum { S_FADDR = 0, S_POWER = 1, S_INTRTX1E = 7, S_INTRTX2E, S_INTRRX1E, S_INTRRX2E, S_INTRUSBE, S_INDEX = 14, S_TXMAXP = 16, S_CSR0 = 17, S_TXCSR1 = 17,
       S_TXCSR2 = 18, S_RXMAXP = 19, S_RXCSR1 = 20, S_RXCSR2 = 21, S_COUNT0 = 22, S_RXCOUNT1 = 22, S_RXCOUNT2 = 23 };
static uint32_t fm1_ms;
static uint8_t ep0buf[68], ep1tx[64], *rxbuf;
#define MQ 64u
static uint32_t midi_out_q[MQ], mo_w, mo_r, midi_links, usb_retry_ms;
static uint8_t midi_usb_lost;
static struct { uint8_t detached, up, config, suspended, timeouts, sx_on; } usb;
static int midi_enqueue(uint32_t p, uint32_t s) { (void)p; (void)s; return 1; }
#define UHQ 128u
static uint32_t uh_in_q[UHQ], uhi_w, uhi_r;
#define UH_IN_ROOM() (UHQ - (uhi_w - uhi_r) >= 16u)
#define UH_IN_HOOK(p) do { uh_in_q[uhi_w % UHQ] = (p); uhi_w++; } while (0)
static void model_tick(void);
static void fm1_wdt_feed(void) { static uint32_t n; if (++n % 20u == 0u) { fm1_ms++; model_tick(); } }

/* ---- descriptors */
static const uint8_t CFG_MIDI[] = {9,2,101,0,2,1,0,0x80,50, 9,4,0,0,0,1,1,0,0, 9,0x24,1,0,1,9,0,1,1, 9,4,1,0,2,1,3,0,0, 7,0x24,1,0,1,65,0,
    6,0x24,2,1,1,0, 6,0x24,2,2,2,0, 9,0x24,3,1,3,1,2,1,0, 9,0x24,3,2,4,1,1,1,0, 9,5,2,2,64,0,0,0,0, 5,0x25,1,1,1, 9,5,0x81,2,64,0,0,0,0, 5,0x25,1,1,3};
static const uint8_t CFG_KEYB[] = {9,2,34,0,1,1,0,0xA0,50, 9,4,0,0,1,3,1,1,0, 9,0x21,0x11,1,0,1,0x22,63,0, 7,5,0x81,3,8,0,10};
static const uint8_t CFG_HUB[] = {9,2,25,0,1,1,0,0xE0,50, 9,4,0,0,1,9,0,0,0, 7,5,0x81,3,1,0,255};
typedef struct { const uint8_t *cfg; uint32_t cfgn; const char *name; uint8_t cls; int deaf; uint8_t addr, conf, isdef; uint32_t since; } dev_t_;
static dev_t_ root, port[4];                    /* root: what is in the FM-1 (a hub has port[]) */
static int root_in, is_hub, on[4]; static uint16_t pst[4], pch[4];
static uint32_t t_reset; static int resets, badaddr;
static uint32_t inq[256], inw, inr, outgot;     /* what the controller plays; what it was told */

/* ---- the SIE */
static uint8_t reg[32], idx, faddr, csr0, count0, rxcsr, txcsr, power; static uint32_t rxn; static uint8_t resp[600]; static uint32_t respn, respat; static int stall;
static dev_t_ *who(uint8_t a, uint8_t rt, uint8_t rq)
{
    dev_t_ *d = 0; int i, n = 0;
    (void)rt; (void)rq;
    if (!root_in) return 0;
    if (root.addr == a && root.isdef) { d = &root; n++; }
    if (is_hub && root.conf) for (i = 0; i < 4; i++) if (on[i] && (pst[i] & 2) && port[i].isdef && port[i].addr == a) { d = &port[i]; n++; }
    if (n > 1) { printf("NO   two devices at address %u\n", a); badaddr++; }
    return d;
}
static void answer(const void *p, uint32_t n, uint32_t len) { respn = n < len ? n : len; memcpy(resp, p, respn); }
static void setup(void)
{
    uint8_t rt = ep0buf[0], rq = ep0buf[1]; uint32_t val = ep0buf[2] | ep0buf[3] << 8, ix = ep0buf[4] | ep0buf[5] << 8, len = ep0buf[6] | ep0buf[7] << 8;
    dev_t_ *d = who(faddr, rt, rq);
    respn = respat = 0; stall = 0;
    if (!d || d->deaf > 0 || fm1_ms - d->since < 5u) { if (d && d->deaf > 0) d->deaf--; csr0 = 0x10; return; }   /* no answer */
    csr0 = 0;
    if (rt == 0x80 && rq == 6) {
        uint8_t b[64] = {18, 1, 0x10, 1, d->cls, 0, 0, 64, 0x34, 0x12, 1, 0, 0, 1, 1, 2, 0, 1};
        if (val >> 8 == 1) answer(b, 18, len);
        else if (val >> 8 == 2) answer(d->cfg, d->cfgn, len);
        else if (val == 0x300) { uint8_t l[4] = {4, 3, 9, 4}; answer(l, 4, len); }
        else if (val == 0x302) { uint32_t k, n = strlen(d->name); b[0] = 2 + 2 * n; b[1] = 3; for (k = 0; k < n; k++) { b[2 + 2 * k] = d->name[k]; b[3 + 2 * k] = 0; } answer(b, b[0], len); }
        else stall = 1;
    } else if (rt == 0 && rq == 5) { d->addr = (uint8_t)val; }
    else if (rt == 0 && rq == 9) d->conf = (uint8_t)val;
    else if (d == &root && is_hub) {
        uint32_t p = ix - 1;
        if (rt == 0xA0) { uint8_t h[9] = {9, 0x29, 4, 0, 0, 50, 0, 0, 0xFF}; answer(h, 9, len); return; }
        if (p > 3) { stall = 1; return; }
        if (rt == 0xA3) { uint8_t b[4] = {pst[p], pst[p] >> 8, pch[p], pch[p] >> 8}; answer(b, 4, len); }
        else if (rt == 0x23 && rq == 3 && val == 8) { pst[p] |= 0x100; if (on[p]) { pst[p] |= 1; pch[p] |= 1; } }
        else if (rt == 0x23 && rq == 3 && val == 4) { if (on[p]) { pst[p] |= 2; pch[p] |= 16; port[p].addr = 0; port[p].conf = 0; port[p].isdef = 1; port[p].since = fm1_ms; } }
        else if (rt == 0x23 && rq == 1 && val == 1) { pst[p] &= ~2; port[p].isdef = 0; }
        else if (rt == 0x23 && rq == 1 && val >= 16) pch[p] &= ~(1 << (val - 16));
        else stall = 1;
    } else stall = 1;
}
static uint8_t sie_rd(uint32_t r)
{
    if (r == 15) return root_in ? 0x5D : 0x19;
    if (idx == 0) { if (r == S_CSR0) return csr0; if (r == S_COUNT0) return count0; }
    if (idx == 1) { if (r == S_TXCSR1) return txcsr; if (r == S_RXCSR1) return rxcsr; if (r == S_RXCOUNT1) return (uint8_t)rxn; if (r == S_RXCOUNT2) return 0; }
    return reg[r];
}
static void sie_wr(uint32_t r, uint32_t v)
{
    uint32_t i;
    if (r == S_INDEX) { idx = v; return; }
    if (r == S_FADDR) { faddr = v; return; }
    if (r == S_POWER) { if ((power & 8) && !(v & 8)) { resets++; if (root_in) { root.addr = root.conf = 0; root.isdef = 1; root.since = fm1_ms; for (i = 0; i < 4; i++) { pst[i] = 0; pch[i] = 0; port[i].isdef = 0; } } } power = v; return; }
    if (idx == 0 && r == S_CSR0) {
        if (v == 0x0A) setup();
        else if (v == 0x20) { if (stall) { csr0 = 4; return; } count0 = respn - respat > 64 ? 64 : respn - respat; memcpy(ep0buf, resp + respat, count0); respat += count0; csr0 = 1; }
        else if (v == 0x60) { csr0 = stall ? 4 : 1; count0 = 0; }
        else csr0 = 0;
        return;
    }
    if (idx == 1 && r == S_RXCSR1) { rxcsr = v & 0x20; return; }
    if (idx == 1 && r == S_TXCSR1) { txcsr = 0; if (v == 1) outgot++; return; }
    reg[r & 31] = v;
}
static void model_tick(void)                    /* the controller answers an IN when it has something; gone, errors */
{
    dev_t_ *d;
    if (!(rxcsr & 0x20)) return;
    d = who(faddr, 0, 0);
    if (!d) { rxcsr |= 4; return; }
    if (inr != inw) { rxn = 0; while (inr != inw && rxn < 64) { uint32_t p = inq[inr++ % 256]; memcpy(rxbuf + rxn, &p, 4); rxn += 4; } rxcsr = 1; }
}
static void fm1_usb_reset(void) {} static void fm1_usb_off(void) {}
static void fm1_usb_host_attach(void *p) { (void)p; idx = 0; rxcsr = 0; }
static void fm1_usb_ep_enable(uint32_t m) { (void)m; }
static void fm1_usb_ep0_send(const void *p, uint32_t n) { (void)p; (void)n; }
static void fm1_usb_rx_sync(void) {}
static void fm1_usb_ep_rxbuf(uint32_t n, void *p) { (void)n; rxbuf = p; }
static void fm1_usb_ep_txbuf(uint32_t n, void *p) { (void)n; (void)p; }
static void fm1_usb_ep_send(uint32_t n, const void *p, uint32_t k) { (void)n; (void)p; (void)k; }
static uint32_t fm1_usb_line(void) { return root_in ? 2 : 0; }
#include "../firmware/src/usbhost/usb_host.c"

static int bad;
static void ok(int c, const char *t) { printf("%s  %s (%u ms, %d reset)\n", c ? "ok  " : "NO  ", t, fm1_ms, resets); if (!c) bad++; }
static void run(uint32_t ms) { uint32_t e = fm1_ms + ms, last = 0; while ((int32_t)(fm1_ms - e) < 0) { usb_host_task(fm1_ms); if (uh.run && fm1_ms != last) { last = fm1_ms; uh_poll(); uh_poll(); } fm1_wdt_feed(); } }
static dev_t_ mk(const uint8_t *c, uint32_t n, const char *nm, uint8_t cls) { dev_t_ d = {c, n, nm, cls, 0, 0, 0, 0, 0}; return d; }
#define MIDI(n) mk(CFG_MIDI, sizeof CFG_MIDI, n, 0)
static void plug(int p, dev_t_ d) { port[p] = d; on[p] = 1; if (pst[p] & 0x100) { pst[p] |= 1; pch[p] |= 1; } }
static void unplug(int p) { on[p] = 0; pst[p] &= ~3; pch[p] |= 1; port[p].isdef = 0; }
static void play(uint32_t p) { inq[inw++ % 256] = p; }
static void hub(void) { root = mk(CFG_HUB, sizeof CFG_HUB, "HUB", 9); is_hub = 1; root_in = 1; }
static void gone(void) { root_in = 0; is_hub = 0; memset(on, 0, sizeof on); run(1500); }
int main(void)
{
    usb_host_switch(1); run(500); ok(uh.on && !uh.run, "a host, nobody there");
    root = MIDI("SMC-Mixer"); root_in = 1; run(1500); ok(uh.run && !strcmp(usb_host_name(), "SMC-Mixer"), "a controller alone");
    play(0x7F0AB00B); play(0x7F7FF004); play(0x00F70607); run(20); ok(uhi_w == 3 && uh_in_q[0] == 0x7F0AB00B && uh_in_q[1] == 0x7F7FF004, "its messages, SysEx too");
    midi_out_q[mo_w++ % MQ] = 0x7F119009; run(20); ok(outgot == 1 && mo_r == mo_w, "a message to it");
    gone(); ok(!uh.run, "unplugged");
    hub(); run(1500); ok(!uh.run, "an empty hub");
    plug(2, MIDI("SMK-25 V2")); run(2500); ok(uh.run && !strcmp(usb_host_name(), "SMK-25 V2"), "the SMK-25 into the hub's port 3");
    play(0x5A249909); run(20); ok(uhi_w == 4, "a pad");
    unplug(2); run(1500); ok(!uh.run, "pulled out of the hub");
    plug(1, MIDI("SMC-Mixer")); run(4000); ok(uh.run && !strcmp(usb_host_name(), "SMC-Mixer"), "the mixer into port 2");
    gone();
    hub(); on[0] = 1; port[0] = mk(CFG_KEYB, sizeof CFG_KEYB, "Keyboard", 0); on[1] = 1; port[1] = MIDI("SMK-25"); port[1].deaf = 2; run(6000);
    ok(uh.run && !strcmp(usb_host_name(), "SMK-25"), "a hub with a keyboard and a slow SMK-25"); gone();
    { int r0 = resets; hub(); on[3] = 1; port[3] = mk(CFG_MIDI, sizeof CFG_MIDI, "X", 0); port[3].deaf = 1000; run(8000); ok(!uh.run && resets - r0 == 1, "one that never answers: the hub is not reset over and over");
      plug(0, MIDI("SMC-Mixer")); run(4000); ok(uh.run, "and another plugged in later still comes"); gone(); }
    root = MIDI("Slow"); root.deaf = 3; root_in = 1; run(6000); ok(uh.run, "alone and slow to answer"); 
    usb_host_switch(0); run(50); ok(!uh.on && !uh.run, "back to the computer"); usb_host_switch(1); run(2500); ok(uh.run, "and again a host");
    ok(!badaddr, "never two devices at one address");
    puts(bad ? "NO" : "tutto ok"); return bad != 0;
}
