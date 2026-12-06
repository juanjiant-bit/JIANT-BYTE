// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Juan Ignacio Antonucci (Juan Jiant)
// (v141) ALIEN's capture gestures through the panel's button path, as the web UI sends them (web_buttons / web_keys,
// the "[" "]" keys and the OCT buttons): OCT+ held + W1 records W1, OCT- held + W1 erases it, and neither moves the
// keys' octave; OCT- alone still moves it.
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
render(1500);                                                  // (the radio tuned, playing)
const W1 = 0;                                                  // (key 0: F3, the first white)
const gesture = (oct) => {                                     // OCT held, W1 pressed and let go, then OCT let go
  ex.web_buttons(1 << oct); render(120);
  ex.web_keys(1 << W1); render(120);
  ex.web_keys(0); render(120);
  ex.web_buttons(0); render(300);
};
const o0 = ex.web_octave(), sig0 = ex.web_as_sig();
check(`ALIEN part selected, W1 empty (caps ${ex.web_al_caps(0)})`, (ex.web_al_caps(0) & 1) === 0);
gesture(B.OCTUP);
check(`OCT+ held + W1: W1 recorded (caps ${ex.web_al_caps(0)})`, (ex.web_al_caps(0) & 1) === 1);
check(`  the octave as it was (${o0} -> ${ex.web_octave()})`, ex.web_octave() === o0);
check("  the autosave sees it (MENU > RESTORE LAST: kept over a power-off)", ex.web_as_sig() !== sig0);
const sig1 = ex.web_as_sig();
gesture(B.OCTDN);
check("  the autosave sees the erase too", ex.web_as_sig() !== sig1);
{ const a = ex.web_as_sig(); render(2000); check("  and is quiet while the radio plays on (nothing else in the lines)", ex.web_as_sig() === a); }
check(`OCT- held + W1: W1 erased (caps ${ex.web_al_caps(0)})`, (ex.web_al_caps(0) & 1) === 0);
check(`  the octave as it was (${o0} -> ${ex.web_octave()})`, ex.web_octave() === o0);
gesture(B.OCTUP);
ex.web_buttons(1 << B.OCTDN); render(120); ex.web_keys(1 << W1); render(40); ex.web_buttons(0); render(120); ex.web_keys(0); render(300);
check(`OCT- let go before W1: W1 erased all the same (caps ${ex.web_al_caps(0)})`, (ex.web_al_caps(0) & 1) === 0);
check(`  the octave as it was (${o0} -> ${ex.web_octave()})`, ex.web_octave() === o0);
// (v141) the FM-1's main loop draws a frame for tens of ms (ALIEN's dial animates), and ui_input does not run meanwhile;
// the keys are the audio block's (seq.c keyboard_block). OCT held and a white pressed inside one such frame:
for (const [oct, nm, want] of [[B.OCTUP, "OCT+", 1], [B.OCTDN, "OCT-", 0]]) {
  if (want === 0) { gesture(B.OCTUP); }
  else { gesture(B.OCTDN); }
  const o1 = ex.web_octave();
  ex.web_ui_busy(60); ex.web_buttons(1 << oct); render(10); ex.web_keys(1 << W1); render(150);
  ex.web_keys(0); render(120); ex.web_buttons(0); render(300);
  check(`${nm} + W1 inside a long UI frame: W1 ${want ? "recorded" : "erased"} (caps ${ex.web_al_caps(0)})`, (ex.web_al_caps(0) & 1) === want);
  check(`  the octave as it was (${o1} -> ${ex.web_octave()})`, ex.web_octave() === o1);
}
// (v1.4.2) SHIFT + EVOLVE (keys 25 and 13, the blacks' last and C#4's neighbour): RADIO OFF, then ON again
const shiftKey = (k) => { ex.web_keys(1 << 25); render(60); ex.web_keys((1 << 25) | (1 << k)); render(120); ex.web_keys(1 << 25); render(60); ex.web_keys(0); render(200); };
shiftKey(13);
check(`SHIFT + EVOLVE: RADIO OFF (${ex.web_al_radio(0)})`, ex.web_al_radio(0) === 0);
shiftKey(13);
check(`SHIFT + EVOLVE again: RADIO ON (${ex.web_al_radio(0)})`, ex.web_al_radio(0) === 1);
ex.web_buttons(1 << B.OCTDN); render(120); ex.web_buttons(0); render(200);
check(`OCT- alone: the octave down (${o0} -> ${ex.web_octave()})`, ex.web_octave() === Math.max(-3, o0 - 1));
console.log(`alien-keys: ${fails ? fails + " FAILED" : "all ok"}`);
process.exit(fails ? 1 : 0);
