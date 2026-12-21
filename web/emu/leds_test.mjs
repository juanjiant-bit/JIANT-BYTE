// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Juan Ignacio Antonucci (Juan Jiant)
// (v1.9.3, the owner: "the emulator doesn't show the key LEDs' animations the device shows") the levels the firmware
// gives the key LEDs (ui_input.c ui_leds; hal/fm1_input.h) as the page gets them: MENU > LEDS DIM HI (the default) on a
// DRUM track's STEP grid, the steps glow, each beat start of the page (1 5 9 13 without a hit) a steady level brighter
// (fm1_led_hi), the device's, which the page never had (web_hi_keys, worklet.js's ninth level, index.html's .hi);
// a beat with a hit lit instead; the worklet hands the level on; the page draws it brighter than the glow, a key lit
// over it lit
//   node web/emu/leds_test.mjs build/emu/felucca.wasm
import fs from "fs";

const bytes = fs.readFileSync(process.argv[2] || "build/emu/felucca.wasm");
const B = { SEQ: 9 };
const EN = { SELECT: 0, ALGO: 1 };
let fails = 0;
const check = (what, ok) => { console.log(`leds: ${what.padEnd(96)} ${ok ? "ok" : "FAIL"}`); if (!ok) fails++; };
const { instance } = await WebAssembly.instantiate(bytes, {});
const ex = instance.exports, mem = ex.memory;
ex._initialize(); ex.web_nor_erase(); ex.web_boot();
const str = (p) => { const u = new Uint8Array(mem.buffer, p); let s = ""; for (let i = 0; u[i]; i++) s += String.fromCharCode(u[i]); return s; };
const render = (ms) => { const n = Math.round(ms * 44.1); for (let k = 0; k < n; k += 128) ex.web_render(Math.min(128, n - k)); };
const tap = (b) => { ex.web_buttons(1 << b); render(60); ex.web_buttons(0); render(60); };
const turn = (role, n) => { for (let i = 0; i < Math.abs(n); i++) { ex.web_enc(role, Math.sign(n)); render(40); } };
const bits = (m) => { let n = 0; for (; m; m &= m - 1) n++; return n; };
render(3500);
check("the wasm hands DIM HI's brighter level on (web_hi_keys)", typeof ex.web_hi_keys === "function");
tap(B.SEQ); render(200); turn(EN.SELECT, -12); render(300);
let hi = 0, mid = 0, lit = 0, page = "";
for (let t = 0; t < 6 && !hi; t++) {                     // (the tracks in turn: the DRUM part's STEP is its grid)
  page = str(ex.web_ui_page());
  hi = ex.web_hi_keys(); mid = ex.web_mid_keys(); lit = ex.web_lit_keys();
  if (!hi) { turn(EN.ALGO, 1); render(300); }
}
check(`a DRUM track's STEP grid (${page}): its empty beat starts at the brighter level (${bits(hi)} keys)`,
      page.startsWith("STEP|") && bits(hi) >= 2 && bits(hi) <= 4);
check("  over the glow (at the mid level too), never a key lit", (hi & ~mid) === 0 && (hi & lit) === 0);
render(2000);
check("  steady: the same keys two seconds on", ex.web_hi_keys() === hi);
const wk = fs.readFileSync(new URL("./worklet.js", import.meta.url), "utf8");
const page_ = fs.readFileSync(new URL("./index.html", import.meta.url), "utf8");
check("the worklet hands it to the page (its ninth LED level)", /ex\.web_hi_keys \? ex\.web_hi_keys\(\) : 0\]/.test(wk));
check("the page draws it (drawLights' hiK: .hi, brighter than .mid, a lit key lit)",
      /midK = 0, hiK = 0\]/.test(page_) && /classList\.toggle\("hi", !!\(hiK & \(1 << i\)\)\)/.test(page_) &&
      /\.hi:not\(\.lit\) \.slit \{ fill: #c4c4c8; \}/.test(page_) && /\.mid \.slit \{ fill: #a99bc0; \}/.test(page_));
console.log(`leds: ${fails ? fails + " FAILED" : "all ok"}`);
process.exit(fails ? 1 : 0);
