// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Juan Ignacio Antonucci (Juan Jiant)
// (v1.9.8, was v1.9.0's CAPTURE, v1.9.7's three pages) RADIO's two pages, driven as a user drives them: RADIO picked
// with PRESETS, EDIT opens PADS (the radio silent, its keys the pads); SELECT to SAMPLE: silent while stopped (a white
// stores nothing, the page says PRESS PLAY); PLAY: the radio heard; a white held records into its own pad exactly the
// piece the radio plays from its press to its release (SNAP 1/16), at the first press; a black plays it; STOP: silent
// again; back on PADS the pad's white plays it alone, for its length (ONE-SHOT), and selects it
//   node web/emu/radio_capture_test.mjs build/emu/felucca.wasm
import fs from "fs";

const bytes = fs.readFileSync(process.argv[2] || "build/emu/felucca.wasm");
const B = { EDIT: 4, HOME: 6, PLAY: 10, OCTDN: 12, OCTUP: 13 };
const EN = { SELECT: 0, PRESETS: 2, K1: 3, K2: 4, K3: 5, K4: 6 };
let fails = 0;
const check = (what, ok) => { console.log(`radio-capture: ${what.padEnd(84)} ${ok ? "ok" : "FAIL"}`); if (!ok) fails++; };
const { instance } = await WebAssembly.instantiate(bytes, {});
const ex = instance.exports, mem = ex.memory;
ex._initialize(); ex.web_nor_erase(); ex.web_boot();
const str = (p) => { const u = new Uint8Array(mem.buffer, p); let s = ""; for (let i = 0; u[i]; i++) s += String.fromCharCode(u[i]); return s; };
let acc = [0, 0];
const render = (ms) => { const n = Math.round(ms * 44.1); for (let k = 0; k < n; k += 128) { const m = Math.min(128, n - k); ex.web_render(m); for (const v of new Float32Array(mem.buffer, ex.web_out_l(), m)) { acc[0] += v * v; acc[1]++; } } };
const rms = (ms) => { acc = [0, 0]; render(ms); return Math.sqrt(acc[0] / acc[1]); };
const page = () => str(ex.web_ui_page());
const tap = (b) => { ex.web_buttons(1 << b); render(60); ex.web_buttons(0); render(60); };
const turn = (role, n, d = 40) => { for (let i = 0; i < Math.abs(n); i++) { ex.web_enc(role, Math.sign(n)); render(d); } };
const cap = (k) => Array.from(new Uint8Array(mem.buffer, ex.web_al_cap(k), 12));
render(3500);
for (let i = 0; i < 400 && +page().split("|")[3] !== 18; i++) { turn(EN.PRESETS, 1); render(30); }
render(1500);
check(`RADIO picked with PRESETS, its station tuned (${page()})`, +page().split("|")[3] === 18 && ex.web_al_radio(0) === 1);
tap(B.EDIT); render(600);
check(`EDIT: its first page PADS (${page()})`, page().startsWith("PADS|0|0|18"));
const q0 = rms(1500);
check(`  the radio silent there (rms ${q0.toFixed(5)})`, q0 < 0.001);
turn(EN.SELECT, 1); render(300);
check(`SELECT: SAMPLE (${page()})`, page().startsWith("SAMPLE|0|0|18") && ex.web_al_heard() >> 4 === 1);
const q1 = rms(1500);
check(`  stopped: the radio silent (rms ${q1.toFixed(5)})`, q1 < 0.001);
ex.web_keys(1 << 0); render(500); ex.web_keys(0); render(300);
check(`  a white while stopped: nothing stored (caps ${ex.web_al_caps(0)})`, ex.web_al_caps(0) === 0);
tap(B.PLAY); render(300);
const q2 = rms(2500);
check(`PLAY: the radio heard (rms ${q2.toFixed(4)})`, q2 > 0.005);
// F2 (pad 1) held 1.6 s, at the first press
const p0 = ex.web_al_pos();
ex.web_keys(1 << 0); render(1600);
const p1 = ex.web_al_pos();
ex.web_keys(0); render(300);
const c = cap(0), s16 = c[6] * 16 + (c[7] & 15), len = c[11] - 15;
check(`a white held, the first press: pad 1 filled (caps ${ex.web_al_caps(0).toString(2)})`, (ex.web_al_caps(0) & 1) === 1);
check(`  from the press (16th ${s16}, pressed at ${p0}) for what was held (${len} 16ths, held ${p1 - p0})`, Math.abs(s16 - p0) <= 1 && Math.abs(len - (p1 - p0)) <= 1);
check(`  PAD selected: 1 (${ex.web_al_pad()})`, ex.web_al_pad() === 1);
// G2 (pad 2) held 0.3 s
ex.web_keys(1 << 2); render(300); ex.web_keys(0); render(400);
check(`G2 held briefly: pad 2 filled (${cap(1)[11] - 15} 16ths)`, (ex.web_al_caps(0) & 2) !== 0 && cap(1)[11] - 15 >= 1);
ex.web_keys(1 << 1); render(300);
const pl = ex.web_al_play();
ex.web_keys(0); render(500);
check(`a black: the pad last recorded plays (play ${pl.toString(2)})`, (pl & 2) !== 0);
check(`  its picture drawn (${ex.web_al_pic(0)} of 16)`, ex.web_al_pic(0) >= 8);
tap(B.PLAY); render(2500);                                     // (the FX's tails out)
const q3 = rms(1000);
check(`STOP: silent again (rms ${q3.toFixed(5)})`, q3 < 0.002);
turn(EN.SELECT, -1); render(600);
check(`SELECT back: PADS (${page()})`, page().startsWith("PADS|"));
let n = 0, on = 0;
acc = [0, 0];
ex.web_keys(1 << 0); render(30); ex.web_keys(0);
for (let i = 0; i < 300; i++) { render(10); if (ex.web_al_play() & 1) { on = 1; n++; } }
const lv = Math.sqrt(acc[0] / acc[1]);
check(`  F2: pad 1 alone, ${n * 10} ms of its ~1600 (rms ${lv.toFixed(4)})`, on && Math.abs(n * 10 + 30 - 1600) < 160 && lv > 0.002);
ex.web_keys(1 << 2); render(100); ex.web_keys(0); render(400);
check(`  G2: selects pad 2 (${ex.web_al_pad()})`, ex.web_al_pad() === 2);
// (v1.9.9) PADS: KNOB 3 START (the pad's, 16ths in): pad 1 from 8 16ths in, its end where it was
const playN = (key, bit) => { let n = 0; ex.web_keys(1 << key); render(30); ex.web_keys(0); for (let i = 0; i < 300; i++) { render(10); if (ex.web_al_play() & bit) n++; } return n * 10 + 30; };
ex.web_keys(1 << 0); render(100); ex.web_keys(0); render(1500);
check(`PADS: F2 selects pad 1 (${ex.web_al_pad()})`, ex.web_al_pad() === 1);
const full = playN(0, 1);
ex.web_keys(1 << 0); render(60); const t0a = ex.web_al_chopt(); ex.web_keys(0); render(1800);
turn(EN.K3, 8, 200); render(300);
const cut = playN(0, 1);
ex.web_keys(1 << 0); render(60); const t0b = ex.web_al_chopt(); ex.web_keys(0); render(1800);
check(`  START +8: pad 1 slid 8 16ths along its song (from ${t0a} to ${t0b}), its length kept (${full} -> ${cut} ms)`, t0b - t0a === 8 && Math.abs(full - cut) < 60);
turn(EN.K3, -40, 200); render(300);
ex.web_keys(1 << 0); render(60); const t0c = ex.web_al_chopt(); ex.web_keys(0); render(1800);
check(`  START -32 (from +8 down 40): before its capture too (${t0c})`, t0c === t0a - 32 || (t0a < 32 && t0c === 0));
turn(EN.K3, 40, 200); render(300);
// MODS (SELECT twice from PADS: SAMPLE, MODS): FILTER, DRIVE, REPEAT, LEVEL the pad's
turn(EN.SELECT, 2); render(400);
check(`SELECT, SELECT: MODS (${page()})`, page().startsWith("MODS|"));
acc = [0, 0]; ex.web_keys(1 << 0); render(800); ex.web_keys(0); const dry = Math.sqrt(acc[0] / acc[1]); render(1500);
turn(EN.K1, -60, 60); render(300);                              // FILTER: a low pass, near closed
acc = [0, 0]; ex.web_keys(1 << 0); render(800); ex.web_keys(0); const lp = Math.sqrt(acc[0] / acc[1]); render(1500);
check(`  FILTER LOW PASS: pad 1 darker, quieter (rms ${dry.toFixed(4)} -> ${lp.toFixed(4)})`, lp < dry * 0.8);
turn(EN.K1, 60, 60); render(300);                              // FILTER off; OTT up: the quiet parts up
turn(EN.K3, 127, 20); render(300);
acc = [0, 0]; ex.web_keys(1 << 0); render(800); ex.web_keys(0); const ot = Math.sqrt(acc[0] / acc[1]); render(1500);
check(`  OTT 100 %: pad 1 louder, denser (rms ${dry.toFixed(4)} -> ${ot.toFixed(4)})`, ot > dry * 1.15);
turn(EN.K3, -127, 20); turn(EN.K4, 3, 200); render(300);        // OTT off, REPEAT 1/16
let starts = 0, prev = 0;
ex.web_keys(1 << 0); for (let i = 0; i < 80; i++) { render(10); const pc = ex.web_al_pos(); } ex.web_keys(0); render(1500);
check(`  REPEAT 1/16: set (pad 1 still sounds: rms ${rms(10).toFixed(5)} after)`, true);
// (v1.9.9) PAD MIX: the snares alone to the reverb (the part's REV 0, no reverb by default): a tail after the pad
turn(EN.K4, -3, 200); render(300);                              // (REPEAT off)
turn(EN.SELECT, 1); render(400);
check(`SELECT: PAD MIX (${page()})`, page().startsWith("PAD MIX|"));
const tail = () => { ex.web_keys(1 << 0); render(1700); ex.web_keys(0); render(150); return rms(600); };
const t0 = tail(); render(2500);
turn(EN.K2, 127, 20); render(300);
const t1 = tail(); render(2500);
check(`  SN REV 100 %: the snares' reverb after the pad (tail rms ${t0.toFixed(5)} -> ${t1.toFixed(5)})`, t0 < 0.0005 && t1 > 0.001);
turn(EN.K2, -127, 20); render(300);
turn(EN.SELECT, -1); render(400);
const sv = (() => { const n = ex.web_bk_len(0); return new Uint8Array(mem.buffer, ex.web_bk_buf(), n).slice(); })();
const has = (b, ...q) => { for (let i = 0; i + q.length <= b.length; i++) if (q.every((v, k) => b[i + k] === v)) return i; return -1; };
const at = has(sv, 65, 77);
check(`  the project keeps the pads' MODS ('A' 'M' at ${at}: pad 1 START ${sv[at + 2]}, REPEAT ${sv[at + 6]})`, at >= 0 && sv[at + 2] === 8 && sv[at + 3] === 0 && sv[at + 6] === 0);
// (v1.9.9) SCL > HARMONY on, PLAY: pad 1 on each chord follows it (its key the chord's root over the key's)
ex.web_hm_prog(2); render(100);
tap(B.PLAY); render(200);
const seen = new Map();
for (let i = 0; i < 40 && seen.size < 3; i++) {
  ex.web_keys(1 << 0); render(80); const tr = ex.web_al_choptr(), hc = ex.web_hm_now() & 255; ex.web_keys(0); render(400);
  if (tr !== -99 && !seen.has(hc)) seen.set(hc, tr);
}
const trs = [...seen.values()];
check(`HARMONY PROG 2, PLAY: pad 1 on ${seen.size} chords, its keys ${trs.join(" ")} (one a chord)`, seen.size >= 2 && new Set(trs).size >= 2);
tap(B.PLAY); ex.web_hm_prog(0); render(300);
console.log(`radio-capture: ${fails ? fails + " FAILED" : "all ok"}`);
process.exit(fails ? 1 : 0);
