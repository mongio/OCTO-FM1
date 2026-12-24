// the presets through the SysEx protocol, on the firmware compiled to WebAssembly
import fs from 'fs';
const { instance } = await WebAssembly.instantiate(fs.readFileSync('web/octo.wasm'), {});
const e = instance.exports, M = () => new Uint8Array(e.memory.buffer); e.init();
let ms = 0; const run = (n) => { for (let i = 0; i < n; i++) { ms += 6; e.step(ms); e.audio(); } }; run(500);
const say = (b) => { const f = [0x7D, 0x47, 0x52, ...b]; M().set(f, e.sx_in()); e.sx_feed(f.length); const n = e.sx_out_len(); return M().slice(e.sx_out(), e.sx_out() + n); };
const ok = (c, t) => { console.log(c ? 'ok  ' : 'NO  ', t); if (!c) process.exitCode = 1; };
ok(String.fromCharCode(...say([0x30]).slice(5, 9)) === 'OCTO', 'hello');
const all = say([0x21]), L = 519; const recs = []; for (let i = 0; i < 48; i++) recs.push(all.slice(i * L, i * L + L));
ok(all.length === 48 * L + 6 && recs.every((r, i) => r[4] === 0x22 && r[5] === i && r[518] === 0xF7), '48 presets out');
const a = say([0x23, 30, ...recs[4].slice(6, 518)]); ok(a[4] === 0x26 && a[5] === 30, 'preset 5 into place 31');
say([0x23, 2, ...new Array(512).fill(15)]); say([0x24]); run(700);
const b = say([0x21]); ok(b.slice(30 * L + 6, 30 * L + 518).every((v, i) => v === recs[4][6 + i]), 'it is there, byte for byte');
const bad = recs[5].slice(6, 518); bad[60] ^= 1; say([0x23, 31, ...bad]); const c = say([0x21]); ok(c[31 * L + 6] === 0, 'a damaged one is refused');
const store = M().slice(e.store(), e.store() + e.store_len());
const w2 = (await WebAssembly.instantiate(fs.readFileSync('web/octo.wasm'), {})).instance.exports; new Uint8Array(w2.memory.buffer).set(store, w2.store()); w2.init();
new Uint8Array(w2.memory.buffer).set([0x7D, 0x47, 0x52, 0x21], w2.sx_in()); w2.sx_feed(4); w2.sx_out_len(); const d = new Uint8Array(w2.memory.buffer).slice(w2.sx_out(), w2.sx_out() + 48 * L);
ok(d[30 * L + 11] === recs[4][11] && d[30 * L + 6] === 4, 'after a restart place 31 is still there'); ok(d[2 * L + 6] === 0, 'the factory preset emptied stays empty');
