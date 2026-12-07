// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Juan Ignacio Antonucci (Juan Jiant)
// (v1.4.8) HOME's mini generator through the panel's button path, as the web UI sends it (web_buttons): on HOME, OCT+
// held throws an idea (the music changes, the octave does not), again another, OCT- held the one before exactly (the
// autosave's signature of the music the same), again the music before the ideas; OCT+ tapped moves the octave.
//   node web/emu/minigen_test.mjs build/emu/felucca.wasm
import fs from "fs";

const bytes = fs.readFileSync(process.argv[2] || "build/emu/felucca.wasm");
const B = { OCTDN: 12, OCTUP: 13 };
let fails = 0;
const check = (what, ok) => { console.log(`minigen: ${what.padEnd(76)} ${ok ? "ok" : "FAIL"}`); if (!ok) fails++; };
const { instance } = await WebAssembly.instantiate(bytes, {});
const ex = instance.exports;
ex._initialize();
ex.web_nor_erase();
ex.web_boot();
const render = (ms) => { const n = Math.round(ms * 44.1); for (let k = 0; k < n; k += 128) ex.web_render(Math.min(128, n - k)); };
const held = (b, ms) => { ex.web_buttons(1 << b); render(ms); ex.web_buttons(0); render(300); };
render(3500);                                                  // (the splash over: HOME)
const o0 = ex.web_octave(), s0 = ex.web_as_sig();
held(B.OCTUP, 800);
const s1 = ex.web_as_sig();
check("HOME, OCT+ held: an idea on the tracks", s1 !== s0);
check(`  the octave as it was (${o0} -> ${ex.web_octave()})`, ex.web_octave() === o0);
held(B.OCTUP, 800);
const s2 = ex.web_as_sig();
check("OCT+ held again: another idea", s2 !== s1 && s2 !== s0);
held(B.OCTDN, 800);
check("OCT- held: the idea before, exactly", ex.web_as_sig() === s1);
held(B.OCTDN, 800);
check("OCT- held again: the music before the ideas", ex.web_as_sig() === s0);
check(`  the octave as it was (${o0} -> ${ex.web_octave()})`, ex.web_octave() === o0);
held(B.OCTUP, 100);
check(`OCT+ tapped: the octave up (${o0} -> ${ex.web_octave()}), no idea`, ex.web_octave() === Math.min(3, o0 + 1) && ex.web_as_sig() === s0);
held(B.OCTDN, 100);
check(`OCT- tapped: the octave back (${ex.web_octave()})`, ex.web_octave() === o0);
console.log(`minigen: ${fails ? fails + " FAILED" : "all ok"}`);
process.exit(fails ? 1 : 0);
