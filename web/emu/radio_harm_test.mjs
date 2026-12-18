// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Juan Ignacio Antonucci (Juan Jiant)
// (v1.9.0; v1.9.7 on STATION's KNOB 4) RADIO's HARM, driven as a user drives it: RADIO picked with PRESETS; HARM FOLLOW by default, the station in
// the project's key (SCL: ROOT D, SCALE MIN): the fewest of its notes out of the scale, its tonic on the ROOT where
// that costs none; ROOT moved: the station moves with it; EDIT, SELECT to HARM, KNOB 1: FREE (each play its song's
// own keys); saved: 'A' 'H' 1 1 the project's last, loaded on a fresh device FREE; FOLLOW: no chunk, a project of
// before (none) loads FOLLOW
//   node web/emu/radio_harm_test.mjs build/emu/felucca.wasm
import fs from "fs";

const bytes = fs.readFileSync(process.argv[2] || "build/emu/felucca.wasm");
const B = { SCL: 1, EDIT: 4, HOME: 6 };
const EN = { SELECT: 0, PRESETS: 2, K1: 3, K2: 4, K3: 5, K4: 6 };
const TRS = [0, 2, -2, 3, -3, 5, -5, 1];
let fails = 0;
const check = (what, ok) => { console.log(`radio-harm: ${what.padEnd(88)} ${ok ? "ok" : "FAIL"}`); if (!ok) fails++; };
async function device() {
    const { instance } = await WebAssembly.instantiate(bytes, {});
    const ex = instance.exports, mem = ex.memory;
    ex._initialize(); ex.web_nor_erase(); ex.web_boot();
    const d = { ex, mem };
    d.str = (p) => { const u = new Uint8Array(mem.buffer, p); let s = ""; for (let i = 0; u[i]; i++) s += String.fromCharCode(u[i]); return s; };
    d.render = (ms) => { const n = Math.round(ms * 44.1); for (let k = 0; k < n; k += 128) ex.web_render(Math.min(128, n - k)); };
    d.page = () => d.str(ex.web_ui_page());
    d.tap = (b) => { ex.web_buttons(1 << b); d.render(60); ex.web_buttons(0); d.render(60); };
    d.turn = (role, n) => { for (let i = 0; i < Math.abs(n); i++) { ex.web_enc(role, Math.sign(n)); d.render(40); } };
    d.render(3500);
    return d;
}
const out = (m, u, sc) => { let r = ((m << u) | (m >> (12 - u))) & 0xFFF & ~sc, n = 0; for (; r; r &= r - 1) n++; return n; };
const d = await device(), ex = d.ex;
for (let i = 0; i < 400 && +d.page().split("|")[3] !== 18; i++) { d.turn(EN.PRESETS, 1); d.render(30); }
d.render(1500);
check(`RADIO picked with PRESETS, HARM FOLLOW by default (${d.page()})`, +d.page().split("|")[3] === 18 && (ex.web_al_harm() & 1) === 0);
d.tap(B.SCL);
d.turn(EN.K1, -12); d.turn(EN.K1, 2); d.turn(EN.K2, -16); d.turn(EN.K2, 2); d.render(300);
const fit = () => {
    const h = ex.web_al_harm(), key = h >> 8, sc = key & 0xFFF, root = key >> 12, t = ex.web_al_tr(), tr = (t << 24) >> 24, g = t >> 8;
    const s = ex.web_al_song(g), m = s & 0xFFF, ton = (s >> 12) & 15, u = (tr + 12) % 12;
    let best = 12; for (let v = 0; v < 12; v++) best = Math.min(best, out(m, v, sc));
    let tonOk = true; for (let v = 0; v < 12; v++) if (out(m, v, sc) === best && (ton + v) % 12 === root) tonOk = (ton + u) % 12 === root;
    return { root, sc, tr, g, o: out(m, u, sc), best, tonOk };
};
let f = fit();
check(`SCL ROOT D, SCALE MIN: the station follows (song ${f.g}, tr ${f.tr}, ${f.o} out, the fewest ${f.best})`, f.root === 2 && f.sc === 0x6B5 && f.o === f.best && f.tonOk);
d.turn(EN.K1, 3); d.render(300);
const f2 = fit();
check(`ROOT F: the station moves with it (tr ${f.tr} -> ${f2.tr}), its tonic on the ROOT where that costs none`, f2.root === 5 && f2.o === f2.best && f2.tonOk && f2.tr !== f.tr);
d.tap(B.EDIT);
for (let i = 0; i < 8 && !d.page().startsWith("STATION"); i++) d.turn(EN.SELECT, 1);
check(`EDIT, SELECT: the STATION page, its KNOB 4 HARM (${d.page()})`, d.page().startsWith("STATION|0|0|18"));
d.turn(EN.K4, 1); d.render(300);
const fr = ex.web_al_tr(), trf = (fr << 24) >> 24, sf = ex.web_al_song(fr >> 8);
check(`KNOB 4: FREE (key ${ex.web_al_harm() >> 8}), the play one of its song's keys (tr ${trf})`, (ex.web_al_harm() & 1) === 1 && (ex.web_al_harm() >> 8) === 0 && TRS.some((v, k) => v === trf && ((sf >> 16) >> k & 1)));
const save = () => { const n = ex.web_bk_len(0); return new Uint8Array(d.mem.buffer, ex.web_bk_buf(), n).slice(); };
const has = (b, ...s) => { for (let i = 0; i + s.length <= b.length; i++) if (s.every((v, k) => b[i + k] === v)) return true; return false; };
const pFree = save();
check(`saved FREE: 'A' 'H' 1 1 in the project`, has(pFree, 65, 72, 1, 1));
const d2 = await device();
new Uint8Array(d2.mem.buffer, d2.ex.web_bk_buf(), pFree.length).set(pFree);
const r2 = d2.ex.web_bk_put(0, pFree.length); d2.render(400);
check(`loaded on a fresh device (${r2}): HARM FREE`, r2 === 0 && (d2.ex.web_al_harm() & 1) === 1);
d.turn(EN.K4, -1); d.render(300);
const pFol = save();
check(`FOLLOW again: saved without the chunk`, (ex.web_al_harm() & 1) === 0 && !has(pFol, 65, 72, 1));
new Uint8Array(d2.mem.buffer, d2.ex.web_bk_buf(), pFol.length).set(pFol);
const r3 = d2.ex.web_bk_put(0, pFol.length); d2.render(400);
check(`a project without it (as every one before) loads FOLLOW on a device left FREE (${r3})`, r3 === 0 && (d2.ex.web_al_harm() & 1) === 0);
console.log(`radio-harm: ${fails ? fails + " FAILED" : "all ok"}`);
process.exit(fails ? 1 : 0);
