// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Juan Ignacio Antonucci (Juan Jiant)
// (v141; v1.8.0 RADIO, the formula radio as a sampler) its keys through the panel's button path, as the web UI sends
// them (web_buttons / web_keys): OCT+ held + a white captures the station where it plays, OCT- held + a white erases
// the capture, neither moves the keys' octave; a white with a capture plays its chop; OCT- alone still moves the octave;
// a PROGRAM CHANGE away leaves nothing sounding.
//   node web/emu/alien_keys_test.mjs build/emu/felucca.wasm
import fs from "fs";

const bytes = fs.readFileSync(process.argv[2] || "build/emu/felucca.wasm");
const B = { OCTDN: 12, OCTUP: 13 };
let fails = 0;
const check = (what, ok) => { console.log(`alien-keys: ${what.padEnd(76)} ${ok ? "ok" : "FAIL"}`); if (!ok) fails++; };
const { instance } = await WebAssembly.instantiate(bytes, {});
const ex = instance.exports;
ex._initialize();
ex.web_nor_erase();
ex.web_boot();
const render = (ms) => { const n = Math.round(ms * 44.1); for (let k = 0; k < n; k += 128) ex.web_render(Math.min(128, n - k)); };
render(3500);                                                  // (the splash over)
ex.web_test_alien();
render(1500);
const W1 = 0;                                                  // (key 0: F3, the first white)
const gesture = (oct) => {                                     // OCT held, W1 pressed and let go, then OCT let go
  ex.web_buttons(1 << oct); render(120);
  ex.web_keys(1 << W1); render(120);
  ex.web_keys(0); render(120);
  ex.web_buttons(0); render(300);
};
const o0 = ex.web_octave();
check(`RADIO part selected, its station playing, W1 empty (caps ${ex.web_al_caps(0)})`, ex.web_al_radio(0) === 1 && (ex.web_al_caps(0) & 1) === 0);
const sig0 = ex.web_as_sig();
gesture(B.OCTUP);
check(`OCT+ held + W1: W1 captured (caps ${ex.web_al_caps(0)})`, (ex.web_al_caps(0) & 1) === 1);
check("  the autosave sees it (MENU > RESTORE LAST: kept over a power-off)", ex.web_as_sig() !== sig0);
check(`  the octave as it was (${o0} -> ${ex.web_octave()})`, ex.web_octave() === o0);
gesture(B.OCTDN);
check(`OCT- held + W1: W1 erased (caps ${ex.web_al_caps(0)})`, (ex.web_al_caps(0) & 1) === 0);
check(`  the octave as it was (${o0} -> ${ex.web_octave()})`, ex.web_octave() === o0);
gesture(B.OCTUP);
check(`OCT+ held + W1 again: W1 captured (caps ${ex.web_al_caps(0)})`, (ex.web_al_caps(0) & 1) === 1);
// (v141) the FM-1's main loop draws a frame for tens of ms, and ui_input does not run meanwhile; the keys are the audio
// block's (seq.c keyboard_block). OCT- held and a white pressed inside one such frame:
{
  const o1 = ex.web_octave();
  ex.web_ui_busy(60); ex.web_buttons(1 << B.OCTDN); render(10); ex.web_keys(1 << W1); render(150);
  ex.web_keys(0); render(120); ex.web_buttons(0); render(300);
  check(`OCT- + W1 inside a long UI frame: W1 erased (caps ${ex.web_al_caps(0)})`, (ex.web_al_caps(0) & 1) === 0);
  check(`  the octave as it was (${o1} -> ${ex.web_octave()})`, ex.web_octave() === o1);
}
gesture(B.OCTUP);
ex.web_keys(1 << W1); render(200);
check(`W1 pressed (a capture there): its chop sounds (play ${ex.web_al_play()})`, (ex.web_al_play() & 1) === 1);
ex.web_keys(0); render(300);
ex.web_buttons(1 << B.OCTDN); render(120); ex.web_buttons(0); render(200);
check(`OCT- alone: the octave down (${o0} -> ${ex.web_octave()})`, ex.web_octave() === Math.max(-3, o0 - 1));
// (v1.5.1, a user: "when I change to another preset from ALIEN it's stuck on notes from ALIEN") the radio playing, a
// PROGRAM CHANGE into another engine's sound (WAVE's first): nothing of the radio held on it, quiet with no key
const rms = (ms) => { const n = Math.round(ms * 44.1); let s = 0, c = 0; for (let k = 0; k < n; k += 128) { const m = Math.min(128, n - k); ex.web_render(m); for (const v of new Float32Array(ex.memory.buffer, ex.web_out_l(), m)) { s += v * v; c++; } } return Math.sqrt(s / c); };
render(1500);
ex.web_keys(1 << W1);                                          // (v1.9.8: the radio heard only on SAMPLE with PLAY: a chop held)
const r0 = rms(500);
ex.web_midi(0xC0, 0, 0); render(200); ex.web_keys(0); render(2800);
const r1 = rms(1000);
check(`RADIO -> another engine (PROGRAM CHANGE): quiet (rms ${r0.toFixed(4)} -> ${r1.toFixed(5)})`, r0 > 0.002 && r1 < 0.0005);
console.log(`alien-keys: ${fails ? fails + " FAILED" : "all ok"}`);
process.exit(fails ? 1 : 0);
