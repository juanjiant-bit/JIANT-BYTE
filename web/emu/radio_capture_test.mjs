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
console.log(`radio-capture: ${fails ? fails + " FAILED" : "all ok"}`);
process.exit(fails ? 1 : 0);
