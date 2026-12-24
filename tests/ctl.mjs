// the controllers' profiles (octo_ctl.c), on the firmware compiled to WebAssembly
import fs from 'fs';
const { instance } = await WebAssembly.instantiate(fs.readFileSync('web/octo.wasm'), {});
const e = instance.exports; e.init();
let ms = 0; const run = (n = 4) => { for (let i = 0; i < n; i++) { ms += 6; e.step(ms); e.audio(); } }; run(500);
const par = (i) => new Int16Array(e.memory.buffer, e.par(), 64)[i];
const m = () => { const w = e.masks() >>> 0; return { hold: w & 255, ctl: w >> 8 & 255, mute: w >> 16 & 255, solo: w >>> 24 }; };
const page = () => e.state() & 31, hands = () => e.state() >> 7 & 1, preset = () => e.state() >> 16 & 255;
const sent = () => { const n = e.ctl_nsent(), b = new Uint32Array(e.memory.buffer, e.ctl_sent(), 64); return [...b.slice(0, Math.min(n, 64))]; };
let bad = 0; const ok = (c, t) => { console.log(c ? 'ok  ' : 'NO  ', t); if (!c) { bad++; process.exitCode = 1; } };
const BT = 0, USB = 1, MIDI = 0, SMC = 1, SMK = 2;
const tx = (port, st, a, b, n = 2) => { e.ctl_in(port, (st >> 4 | st << 8 | a << 16 | b << 24) >>> 0); run(n); };
const TUNE = 0, LEVEL = 8, MOD = 16, FORMA = 24, TEMPO = 36;
const PG = { T1: 0, T2: 1, L1: 2, M1: 4, M2: 5, TIME: 6, TOUCH: 8, LFO: 10, DEL: 11, DIST: 13, AUTO: 14, AUD: 15, MIDI: 16, USB: 17, BT: 18, SYS: 19 };
const goto = (p) => { while (page() !== p) { e.enc(0, 1); run(); } };

console.log('--- SMC-Mixer, CC mode (USB)');
e.ctl_link(USB, SMC); run(20);
const l0 = par(LEVEL); tx(USB, 0xB0, 10, 0); ok(par(LEVEL) === l0, 'fader 1 far from the value: nothing');
for (let v = 0; v <= 127; v += 3) tx(USB, 0xB0, 10, v); ok(par(LEVEL) === 99 || par(LEVEL) === 100, 'fader 1 picked up, to the top: ' + par(LEVEL));
tx(USB, 0xB0, 10, 127); ok(par(LEVEL) === 100, 'its end is 100');
for (let v = 0; v <= 127; v++) tx(USB, 0xB4, 16, v); ok(par(LEVEL + 6) === 100, 'fader 7 (channel 5) is LEVEL 7');
tx(USB, 0xB0, 0x14, 127); ok(m().mute === 1, 'MUTE 1'); tx(USB, 0xB0, 0x14, 0); ok(m().mute === 0, 'MUTE 1 off');
tx(USB, 0xB0, 0x1B, 127); ok(m().mute === 128, 'MUTE 8'); tx(USB, 0xB0, 0x1B, 0);
tx(USB, 0xB0, 0x1E, 127); ok(m().solo === 4, 'SOLO 3'); tx(USB, 0xB0, 0x1E, 0);
const h0 = m().hold; tx(USB, 0xB0, 0x28, 127); ok(m().hold === (h0 | 16), 'REC 5: HOLD 5'); tx(USB, 0xB0, 0x28, 0); ok(m().hold === (h0 & ~16), 'and off');
tx(USB, 0xB0, 0x2D, 127); tx(USB, 0xB0, 0x2D, 0); ok(page() === PG.M1, 'square 2: MOD');
tx(USB, 0xB0, 3 + 4, 60); const mo = par(MOD + 5); for (let v = 61; v <= 90; v++) tx(USB, 0xB0, 7, v, 10); ok(page() === PG.M2 && par(MOD + 5) > mo + 20, `knob 6: MOD 6 ${mo} -> ${par(MOD + 5)}, page 5-8`);
tx(USB, 0xB0, 0x2C, 127); ok(page() === PG.T1, 'square 1: TUNE');
tx(USB, 0xB0, 4, 64, 60); let t = par(TUNE + 2); for (let v = 65; v < 75; v++) tx(USB, 0xB0, 4, v, 60); ok(par(TUNE + 2) - t === 20, 'knob 3 slowly, ten clicks: +20 cents: ' + (par(TUNE + 2) - t));
t = par(TUNE + 2); for (let v = 73; v > 13; v--) tx(USB, 0xB0, 4, v, 1); ok(t - par(TUNE + 2) > 2500, 'quickly, sixty clicks: ' + (par(TUNE + 2) - t));
t = par(TUNE + 2); tx(USB, 0xB0, 4, 0, 60); ok(par(TUNE + 2) >= Math.max(400, t - 13 * 75), 'TUNE does not jump to its end at the knob\'s stop');
tx(USB, 0xB0, 0x34, 127); ok(hands() === 1, 'PLAY'); tx(USB, 0xB0, 0x34, 0); ok(hands() === 0, 'PLAY again (00)');
let p = preset(); tx(USB, 0xB0, 0x3A, 127); tx(USB, 0xB0, 0x3A, 0); ok(preset() === p + 1, 'preset after');
tx(USB, 0xB0, 0x38, 127); tx(USB, 0xB0, 0x38, 0); ok(page() === PG.T2, 'page after');
sent(); run(40); e.midi(0xC0, 3, 0); run(60); const s1 = sent().filter((x) => (x >> 16 & 0xF0) === 0xE0); ok(s1.length > 0 && s1.every((x) => x >>> 24 === USB), 'a preset: the faders\' new values to the mixer: ' + s1.length);
tx(USB, 0xB0, 0x35, 127); ok(m().hold === 0, 'PAUSE: silence');
tx(USB, 0xB0, 0x15, 127); e.ctl_lost(USB); run(); ok(m().mute === 0, 'gone: no MUTE left behind');

console.log('--- SMC-Mixer, Mackie Control (Bluetooth)');
e.ctl_link(BT, SMC); run(20); sent();
for (let v = 0; v < 128; v += 2) tx(BT, 0xE1, 0, v); ok(par(LEVEL + 1) >= 98, 'fader 2 by pitch bend: ' + par(LEVEL + 1));
run(200); ok(sent().some((x) => (x >> 16 & 0xFF) === 0x90 && x >>> 24 === BT), 'the LEDs are sent');
tx(BT, 0x90, 0x11, 127); tx(BT, 0x90, 0x11, 0); ok(m().mute === 2, 'MUTE 2'); run(30); ok(sent().some((x) => (x & 0xFFFFFF) === 0x90117F), 'its LED'); tx(BT, 0x90, 0x11, 127);
tx(BT, 0x90, 0x19, 127); ok(page() === PG.M1, 'SELECT 2: MOD'); const mm = par(MOD); for (let i = 0; i < 5; i++) tx(BT, 0xB0, 16, mm > 50 ? 0x41 : 1); ok(Math.abs(par(MOD) - mm) === 5, 'V-pot 1, five clicks');
tx(BT, 0x90, 0x5E, 127); ok(hands() === 1, 'PLAY'); tx(BT, 0x90, 0x5D, 127); ok(hands() === 0, 'STOP'); e.ctl_lost(BT); run();

console.log('--- SMK-25');
e.midi(0xB0, 82, 0); run(); e.ctl_link(BT, SMK); run(20);
for (let i = 0; i < 8; i++) { tx(BT, 0x99, 36 + i, 90); if (m().ctl !== 1 << i) ok(false, 'pad ' + (i + 1)); tx(BT, 0x89, 36 + i, 0); } ok(m().ctl === 0, 'pads A 1-8: the voices, and off');
tx(BT, 0x99, 44, 90); tx(BT, 0x89, 44, 0); tx(BT, 0x99, 51, 90); ok(m().hold === 0x81, 'pads B 1 and 8: HOLD'); tx(BT, 0x99, 44, 90); tx(BT, 0x99, 51, 90); ok(m().hold === 0, 'and off');
const W = [48, 50, 52, 53, 55, 57, 59, 60]; ok(W.every((n, i) => { tx(BT, 0x90, n, 80); const r = m().ctl === 1 << i; tx(BT, 0x80, n, 0); return r && m().ctl === 0; }), 'keys C3..C4 white: voices 1-8');
tx(BT, 0x90, 48, 80); tx(BT, 0x90, 49, 80); tx(BT, 0x80, 49, 0); ok(m().ctl === 1, 'C with C#, C# let go: voice 1 stays'); tx(BT, 0x80, 48, 0);
[62, 64, 65, 67, 69, 71, 72].forEach((n) => { tx(BT, 0x90, n, 80); tx(BT, 0x80, n, 0); }); ok(m().hold === 0x7F, 'keys D4..C5 white: HOLD 1-7'); tx(BT, 0x90, 70, 80); ok(m().hold === 0, 'A#4: no HOLD');
goto(PG.M1); [70, 71, 72, 73, 74, 75, 76, 77].forEach((c, i) => { tx(BT, 0xB0, c, 40 + i); tx(BT, 0xB0, c, 50 + i); }); e.midi(0xB0, 40, 20); run(); const a5 = par(MOD + 4); for (let v = 55; v < 85; v++) tx(BT, 0xB0, 74, v); ok(par(MOD + 4) > a5 + 18, `knob 5 absolute: MOD 5 ${a5} -> ${par(MOD + 4)}`); tx(BT, 0xB0, 74, 127); ok(par(MOD + 4) === 100, 'its end');
e.ctl_lost(BT); e.ctl_link(BT, SMK); goto(PG.M1); e.midi(0xB0, 36, 60); run(); const r1 = par(MOD); for (let i = 0; i < 12; i++) tx(BT, 0xB0, 30, 1); ok([9, 10].includes(par(MOD) - r1), 'knob 1 relative, twelve clicks (two to tell): ' + (par(MOD) - r1));
const mmc = (c) => { [[0x4, 0xF0, 0x7F, 0x7F], [0x7, 0x06, c, 0xF7]].forEach(([k, a, b, d]) => e.ctl_in(BT, (k | a << 8 | b << 16 | d << 24) >>> 0)); run(); };
mmc(2); ok(hands() === 1, 'MMC play'); mmc(1); ok(hands() === 0, 'MMC stop'); mmc(6); ok(m().hold === 255, 'MMC record: every HOLD'); mmc(1); ok(m().hold === 0, 'stop again: silence'); p = preset(); mmc(4); ok(preset() === (p + 1) % 48, 'MMC forward: preset');
tx(BT, 0x99, 38, 90); e.ctl_lost(BT); run(); ok(m().ctl === 0, 'gone with a pad down: nothing stays');
console.log('--- both, and MIDI'); e.ctl_link(BT, SMK); e.ctl_link(USB, SMC); run(20); tx(BT, 0x99, 37, 90); tx(USB, 0xB0, 0x16, 127); ok(m().ctl === 2 && m().mute === 4, 'SMK-25 on Bluetooth, SMC-Mixer on USB'); e.ctl_lost(USB); run(); ok(m().ctl === 2 && m().mute === 0, 'one goes, the other stays'); e.ctl_lost(BT); run();
e.ctl_link(USB, MIDI); tx(USB, 0x90, 36, 90); ok((e.state(), true), 'MIDI'); tx(USB, 0xB0, 28, 64); ok(par(LEVEL) === 50, 'MIDI: CC 28 is LEVEL 1'); e.ctl_lost(USB); run(300);
for (const q of [PG.USB, PG.BT, PG.SYS]) { goto(q); ok(page() === q, 'page ' + q); }
// a storm: whatever comes, nothing breaks
let r = 1; const rnd = (n) => { r = (r * 1103515245 + 12345) >>> 0; return (r >>> 8) % n; };
for (let i = 0; i < 60000; i++) { const o = rnd(400); if (o === 0) e.ctl_lost(rnd(2)); else if (o < 4) e.ctl_link(rnd(2), rnd(3)); else e.ctl_in(rnd(2), ((rnd(12) + 4) | rnd(256) << 8 | rnd(128) << 16 | rnd(128) << 24) >>> 0); if (!(i % 7)) run(1); }
e.ctl_lost(0); e.ctl_lost(1); run(3000); ok(m().ctl === 0 && m().mute === 0 && m().solo === 0, '60000 messages at random');
console.log(bad ? `${bad} NO` : 'tutto ok');
