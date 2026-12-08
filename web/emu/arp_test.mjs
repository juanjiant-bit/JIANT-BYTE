// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Juan Ignacio Antonucci (Juan Jiant)
// (v1.5.0) the new ARP through the panel, as the web UI sends it (web_buttons, web_enc, web_keys): ARP's button opens
// ARP, again MOD; KNOB 1 MODE UP, KNOB 2 HITS (the project's settings change); three keys play an arpeggio (sound, the
// keys' LEDs moving); the button tapped twice HOLD (its LED lit, the chord kept when let go), twice again off (silence);
// OCT+ held on MOD: its layer's KNOB 2 (SRC) turns, the octave stays; OCT+ tapped: the octave up.
//   node web/emu/arp_test.mjs build/emu/felucca.wasm
import fs from "fs";

const bytes = fs.readFileSync(process.argv[2] || "build/emu/felucca.wasm");
const B = { ARP: 8, OCTDN: 12, OCTUP: 13 }, EN_K1 = 3, EN_K2 = 4;
let fails = 0;
const check = (what, ok) => { console.log(`arp: ${what.padEnd(80)} ${ok ? "ok" : "FAIL"}`); if (!ok) fails++; };
const { instance } = await WebAssembly.instantiate(bytes, {});
const ex = instance.exports;
ex._initialize();
ex.web_nor_erase();
ex.web_boot();
const mem = () => new Uint8Array(ex.memory.buffer);
const page = () => { const p = ex.web_ui_page(), m = mem(); let s = ""; for (let i = p; m[i]; i++) s += String.fromCharCode(m[i]); return s.split("|")[0]; };
let energy = 0, keysSeen = new Set();
const render = (ms) => {
  const n = Math.round(ms * 44.1);
  for (let k = 0; k < n; k += 128) {
    const c = Math.min(128, n - k);
    ex.web_render(c);
    const l = new Float32Array(ex.memory.buffer, ex.web_out_l(), c);
    for (let i = 0; i < c; i++) energy += l[i] * l[i];
    keysSeen.add(ex.web_lit_keys());
  }
};
const tap = (b) => { ex.web_buttons(1 << b); render(20); ex.web_buttons(0); render(20); };
render(3500);                                                  // (the splash over: HOME)
tap(B.ARP); render(400);
check(`ARP's button: the ARP page (${page()})`, page() === "ARP");
ex.web_enc(EN_K1, 1); render(200);
const s0 = ex.web_as_sig();
ex.web_enc(EN_K2, 5); render(200);
check("KNOB 1 MODE, KNOB 2 HITS: the settings change (the project's signature)", ex.web_as_sig() !== s0);
energy = 0; keysSeen = new Set();
ex.web_keys((1 << 7) | (1 << 11) | (1 << 14)); render(1500);
check(`three keys held: an arpeggio sounds (energy ${energy.toFixed(2)}), its notes on the keys (${keysSeen.size} pictures)`, energy > 1 && keysSeen.size > 2);
tap(B.ARP); tap(B.ARP); render(300);
check("the button tapped twice: HOLD on, its LED lit", (ex.web_lit_buttons() >> B.ARP & 1) === 1 && page() === "ARP");
ex.web_keys(0); render(300); energy = 0; render(1000);
check(`  the keys let go: the chord kept playing (energy ${energy.toFixed(2)})`, energy > 1);
tap(B.ARP); tap(B.ARP); render(1500); energy = 0; render(1000);
check(`tapped twice again: HOLD off, silence (energy ${energy.toFixed(4)})`, energy < 0.01);
render(600); tap(B.ARP); render(400);
check(`one tap: the MOD page (${page()})`, page() === "MOD");
const o0 = ex.web_octave(), s1 = ex.web_as_sig();
ex.web_buttons(1 << B.OCTUP); render(200); ex.web_enc(EN_K2, 2); render(200); ex.web_buttons(0); render(300);
check(`OCT+ held, KNOB 2: the layer's SRC turned (${s1 !== ex.web_as_sig()}), the octave kept (${o0} -> ${ex.web_octave()})`,
      ex.web_as_sig() !== s1 && ex.web_octave() === o0);
tap(B.OCTUP); render(300);
check(`OCT+ tapped: the octave up (${o0} -> ${ex.web_octave()})`, ex.web_octave() === Math.min(3, o0 + 1));
console.log(`arp: ${fails ? fails + " FAILED" : "all ok"}`);
process.exit(fails ? 1 : 0);
