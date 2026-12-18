// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Juan Ignacio Antonucci (Juan Jiant)
// (v1.9.7, was v1.9.0's CAPTURE) RADIO's three pages, driven as a user drives them: RADIO picked with PRESETS, EDIT
// opens PADS (the radio silent, its keys the pads); SELECT to SAMPLE (the radio heard): DIAL START LENGTH PAD on the
// knobs, START in beats; a black key plays the loop (in PAD's place), nothing stored; a white stores it in PAD, plays
// it, PAD on to the next empty one; its picture drawn as it plays; back on PADS the pad's white plays it for its
// length (ONE-SHOT) alone; STATION (BAND DIAL MODE HARM) the radio heard again
//   node web/emu/radio_capture_test.mjs build/emu/felucca.wasm
import fs from "fs";

const bytes = fs.readFileSync(process.argv[2] || "build/emu/felucca.wasm");
const B = { EDIT: 4, HOME: 6, OCTDN: 12, OCTUP: 13 };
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
const turn = (role, n, d = 40) => { for (let i = 0; i < Math.abs(n); i++) { ex.web_enc(role, Math.sign(n)); render(d); } };   // (d: slow, no acceleration)
const cap = (k) => Array.from(new Uint8Array(mem.buffer, ex.web_al_cap(k), 12));
render(3500);
for (let i = 0; i < 400 && +page().split("|")[3] !== 18; i++) { turn(EN.PRESETS, 1); render(30); }
render(1500);
check(`RADIO picked with PRESETS, its station tuned (${page()})`, +page().split("|")[3] === 18 && ex.web_al_radio(0) === 1);
tap(B.EDIT); render(600);
check(`EDIT: its first page PADS (${page()})`, page().startsWith("PADS|0|0|18"));
const q0 = rms(1500);
check(`  the radio silent there (rms ${q0.toFixed(5)}, heard ${ex.web_al_heard()})`, q0 < 0.001 && (ex.web_al_heard() & 1) === 0);
turn(EN.SELECT, 1); render(300);
check(`SELECT: SAMPLE (${page()})`, page().startsWith("SAMPLE|0|0|18"));
const q1 = rms(1500);
check(`  the radio heard (rms ${q1.toFixed(4)}, heard ${ex.web_al_heard().toString(16)})`, q1 > 0.005 && ex.web_al_heard() >> 4 === 1);
// the loop: START 3.2 (beat 10), LENGTH 1 BAR (the default), PAD 4
turn(EN.K2, -200); turn(EN.K2, 9, 200); turn(EN.K4, 3, 200); render(200);
check(`  PAD 4 (${ex.web_al_pad()})`, ex.web_al_pad() === 4);
const caps0 = ex.web_al_caps(0);
ex.web_keys(1 << 1); render(400);                               // (key 1: F#2, a black)
const pl = ex.web_al_play();
ex.web_keys(0); render(400);
check(`a black key: the loop plays in PAD 4's place (play ${pl.toString(2)}), nothing stored`, (pl & 8) !== 0 && ex.web_al_caps(0) === caps0);
ex.web_keys(1 << 2); render(300);                               // (key 2: G2, a white)
const c = cap(3);
ex.web_keys(0); render(2600);
check(`a white key: stored in PAD 4 (caps ${ex.web_al_caps(0).toString(2)})`, (ex.web_al_caps(0) & 8) !== 0 && (caps0 & 8) === 0);
check(`  its start bar 3 beat 2 (bar ${c[6] + 1}, step ${(c[7] & 15) + 1}), LENGTH 1 BAR (rsv ${c[11]})`, c[6] === 2 && (c[7] & 15) === 4 && c[11] === 5);
check(`  PAD on to the next empty one (${ex.web_al_pad()})`, ex.web_al_pad() === 5);
check(`  its picture drawn as it played (${ex.web_al_pic(3)} of 16 levels)`, ex.web_al_pic(3) >= 14);
check(`  the octave untouched (${ex.web_octave()})`, ex.web_octave() === 0);
// LENGTH 1/4 (a beat), PAD back to 4, stored again
turn(EN.K3, -2, 200); turn(EN.K4, -1, 200); render(100);
ex.web_keys(1 << 2); render(200); ex.web_keys(0); render(300);
check(`LENGTH 1/4, stored again in PAD 4: rsv ${cap(3)[11]}; PAD on (${ex.web_al_pad()})`, cap(3)[11] === 3 && ex.web_al_pad() === 5);
// back on PADS: the radio silent, the white of pad 4 (B2: key 6) plays it alone, ONE-SHOT, a beat long
turn(EN.SELECT, -1); render(1500);
check(`SELECT back: PADS (${page()}), the radio silent (heard ${ex.web_al_heard()})`, page().startsWith("PADS|") && (ex.web_al_heard() & 1) === 0);
turn(EN.K4, 5, 200);
let n = 0, on = 0;
acc = [0, 0];
ex.web_keys(1 << 6); render(30); ex.web_keys(0);
for (let i = 0; i < 200; i++) { render(10); if (ex.web_al_play() & 8) { on = 1; n++; } }
const lv = Math.sqrt(acc[0] / acc[1]), beat = 60000 / ex.web_user_bpm();
check(`  its white selected it (PAD ${ex.web_al_pad()})`, ex.web_al_pad() === 4);
check(`  its white: the chop alone ${(n * 10)} ms, a beat (${beat.toFixed(0)} ms), heard (rms ${lv.toFixed(4)})`, on && Math.abs(n * 10 + 30 - beat) < 60 && lv > 0.002);
turn(EN.SELECT, 2); render(300);
check(`SELECT: STATION (${page()}), the radio heard (${ex.web_al_heard().toString(16)})`, page().startsWith("STATION|") && ex.web_al_heard() >> 4 === 2);
tap(B.HOME); render(300);
check(`HOME: the radio silent (heard ${ex.web_al_heard()})`, (ex.web_al_heard() & 1) === 0);
console.log(`radio-capture: ${fails ? fails + " FAILED" : "all ok"}`);
process.exit(fails ? 1 : 0);
