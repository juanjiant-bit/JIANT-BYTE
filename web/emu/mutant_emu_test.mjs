// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Juan Ignacio Antonucci (Juan Jiant)
// (MUTANT) the browser build with MUTANT V6 (engine 21), as the worklet runs it: PROGRAM CHANGE reaches each of its
// sixteen presets on part 3 (MUTANT appended last in the program order: older program numbers name what they named), a
// held key sounds (bounded, no DC), its four pages (SOUND RHYTHM SEQ OUTPUT) open, the knobs move the sound, a
// sequenced preset's timbre moves on its steps; the screens as PPM.
//   node web/emu/mutant_emu_test.mjs build/emu/felucca.wasm [OUTDIR]
import fs from "fs";
const wasmPath = process.argv[2] || "build/emu/felucca.wasm", outDir = process.argv[3];
const bytes = fs.readFileSync(wasmPath);
const B = { FX: 0, SCL: 1, ENV: 2, LFO: 3, EDIT: 4, GLO: 5, HOME: 6, SAVE: 7, ARP: 8, SEQ: 9, PLAY: 10, REC: 11 };
const EN = { SELECT: 0, ALGO: 1, PRESETS: 2, K1: 3, K2: 4, K3: 5, K4: 6 };
let fails = 0;
if (outDir) fs.mkdirSync(outDir, { recursive: true });
const check = (what, ok) => { console.log(`mutant-emu: ${what.padEnd(84)} ${ok ? "ok" : "FAIL"}`); if (!ok) fails++; };
const { instance } = await WebAssembly.instantiate(bytes, {});
const ex = instance.exports, mem = ex.memory;
ex._initialize(); ex.web_nor_erase(); ex.web_boot();
let peak = 0, s2 = 0, dc = 0, n = 0, rec = [];
const render = (ms) => {
  const N = Math.round(ms * 44.1);
  for (let k = 0; k < N; k += 128) {
    const m = Math.min(128, N - k);
    ex.web_render(m);
    const l = new Float32Array(mem.buffer, ex.web_out_l(), m);
    for (let i = 0; i < m; i++) { peak = Math.max(peak, Math.abs(l[i])); s2 += l[i] * l[i]; dc += l[i]; n++; if (rec) rec.push(l[i]); }
  }
};
const reset = () => { peak = s2 = dc = n = 0; rec = []; };
const page = () => { const p = ex.web_ui_page(); const b = new Uint8Array(mem.buffer, p, 200); let s = ""; for (let i = 0; i < 200 && b[i]; i++) s += String.fromCharCode(b[i]); return s; };
const tap = (b) => { ex.web_buttons(1 << b); render(60); ex.web_buttons(0); render(60); };
const turn = (role, k) => { for (let i = 0; i < Math.abs(k); i++) { ex.web_enc(role, Math.sign(k)); render(40); } };
const ppm = (name) => {
  if (!outDir) return;
  fs.mkdirSync(outDir, { recursive: true });
  const fb = new Uint16Array(mem.buffer, ex.web_screen(), 240 * 240), o = Buffer.alloc(15 + 240 * 240 * 3);
  o.write("P6\n240 240\n255\n");
  for (let i = 0; i < 240 * 240; i++) {
    const v = ((fb[i] & 255) << 8) | (fb[i] >> 8);     // (the panel's byte order)
    o[15 + 3 * i] = (v >> 11) << 3; o[16 + 3 * i] = ((v >> 5) & 63) << 2; o[17 + 3 * i] = (v & 31) << 3;
  }
  fs.writeFileSync(`${outDir}/${name}.ppm`, o);
};
render(3500);
turn(EN.SELECT, 2); render(100); turn(EN.K1, 2); render(300);           // part 3 (as emu_test.mjs)
const PRE = ["WUB", "RIDDIM", "REESE", "YOY", "GROWL", "VOWEL", "METAL", "TEAROUT",
  "HEAVY", "WOBBLE", "NEURO", "GRIT", "MUTATOR", "TALKER", "SHIFTER", "GLITCH"];
let base = -1;
for (let pc = 0; pc < 128 && base < 0; pc++) {                           // MUTANT's first program number
  ex.web_midi(0xC2, pc, 0); render(250);
  if (page().split("|")[3] === "21") base = pc;
}
check(`PROGRAM CHANGE ${base} on channel 3: part 3 plays MUTANT (engine 21)`, base > 0);
const rms = [], br = [];
for (let k = 0; k < PRE.length && base >= 0; k++) {
  ex.web_midi(0xC2, base + k, 0); render(400);
  reset();
  ex.web_midi(0x92, 36, 100); render(1500); ex.web_midi(0x82, 36, 0); render(10);
  const r = Math.sqrt(s2 / n), d = dc / n;
  let dd = 0;                                          // (brightness: the mean slope over the rms)
  for (let i = 1; i < rec.length; i++) dd += Math.abs(rec[i] - rec[i - 1]);
  rms.push(r);
  br.push(dd / rec.length / r);
  check(`${PRE[k].padEnd(8)} C2 held 1.5 s: rms ${r.toFixed(3)} peak ${peak.toFixed(3)} dc ${d.toFixed(4)}`, r > 0.02 && peak < 1 && Math.abs(d) < 0.01);
  if (outDir) fs.writeFileSync(`${outDir}/${PRE[k]}.f32`, Buffer.from(new Float32Array(rec).buffer));
  render(600);
}
check("the sixteen presets differ (level and brightness: 14 or more distinct)", new Set(rms.map((r, k) => r.toFixed(3) + "/" + br[k].toFixed(3))).size >= 14);   // (V7: their levels evened, brightness to 0.1 %)
{ const w = rms.slice(0, 8), lo = Math.min(...w), hi = Math.max(...w);
  check(`the eight waves through their levelled OTT within 6 dB of each other (${lo.toFixed(3)} .. ${hi.toFixed(3)})`, hi < 2 * lo); }
ex.web_midi(0xC2, base + 3, 0); render(400); ppm("home_yoy");
tap(B.EDIT); render(300);
check(`EDIT opens MUTANT's page (${page()})`, page().length > 0);
ppm("edit_mutant");
const bright = () => { let dd = 0; for (let i = 1; i < rec.length; i++) dd += Math.abs(rec[i] - rec[i - 1]); return dd / rec.length / Math.sqrt(s2 / n); };
reset(); ex.web_midi(0x92, 36, 100); render(800); const a0 = Math.sqrt(s2 / n), q0 = bright();
turn(EN.K4, -40); reset(); render(800); const a1 = Math.sqrt(s2 / n), q1 = bright();   // KNOB 4 (DRIVE) down
ex.web_midi(0x82, 36, 0); render(600);
check(`KNOB 4 (DRIVE) down changes the sound (rms ${a0.toFixed(3)} -> ${a1.toFixed(3)}, brightness ${q0.toFixed(3)} -> ${q1.toFixed(3)})`,
      Math.abs(a0 - a1) > 0.002 || Math.abs(q0 - q1) > 0.05 * q0);
ppm("edit_drive_down");
turn(EN.SELECT, -1); render(300);
const p1 = page(); turn(EN.SELECT, 1); render(300); const p2 = page(); ppm("edit_rhythm");
check(`SELECT steps to the second page, RHYTHM (${p1} -> ${p2})`, p1.startsWith("EDIT 1") && p2.startsWith("EDIT 2"));   // (EDIT 1 / 2:
                                                       // SOUND / RHYTHM on the screen, the engine's page titles)
turn(EN.SELECT, 1); render(300); const p3 = page(); ppm("edit_seq");
check(`SELECT steps on to the third, SEQ (${p3})`, p3.startsWith("SEQ"));
{   // on SEQ: a sequenced preset (MUTATOR), its timbre moved on its steps: the brightness's spread over 50 ms windows with
    // its JUMP and TONE, and with both turned to 0 (KNOB 1, 2): the sequence's share
  const mv = () => {
    reset(); ex.web_midi(0x92, 36, 100); render(2500); ex.web_midi(0x82, 36, 0); render(10);
    const W = 2205, v = [];
    for (let k = 4410; k + W < rec.length; k += W) {
      let d = 0, e = 0;
      for (let i = k + 1; i < k + W; i++) { d += Math.abs(rec[i] - rec[i - 1]); e += Math.abs(rec[i]); }
      v.push(d / (e + 1e-9));
    }
    const m = v.reduce((a, b) => a + b) / v.length;
    render(600);
    return Math.sqrt(v.reduce((a, b) => a + (b - m) * (b - m), 0) / v.length) / m;
  };
  ex.web_midi(0xC2, base + 12, 0); render(400);
  const seq = mv();
  turn(EN.K1, -130); turn(EN.K2, -130); render(200); ppm("seq_off");
  const plain = mv();
  check(`MUTATOR's timbre moves on its steps: brightness spread ${(seq * 100).toFixed(0)} % (JUMP TONE 0: ${(plain * 100).toFixed(0)} %)`, seq > 1.3 * plain);
}
turn(EN.SELECT, 1); render(300); const p4 = page(); ppm("edit_output");
check(`.. and the fourth, OUTPUT (${p4})`, p4.startsWith("OUTPUT"));
console.log(`mutant-emu: ${fails ? fails + " FAILED" : "all ok"}`);
process.exit(fails ? 1 : 0);
