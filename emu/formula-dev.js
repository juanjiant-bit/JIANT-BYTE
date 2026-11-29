// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Juan Ignacio Antonucci (Juan Jiant)
// (func panel) A formula onto a part of a real BYTE (or any side that answers the editor protocol: the emulator's edport
// too, as the tests use it), with the protocol's own commands (web/EDITOR_PROTOCOL.md):
//   INFO 1 (P_E0's id), TRACK_DUMP 29 (the part's engine), TRACK 27 (select), PRESET 8 (the engine: FUNC 18 or MATH 3),
//   TRACK_PARAM 31 (FUNC: FORM CUSTOM, its RUN; MATH: WAVE USER, VAR 0), LYRIC 39 (the part's program text, up to 255)
// A func{} program goes to FUNC; a bank's formula, when asked (opt.bank { float, index }: the panel's BYTE / FLOAT
// tabs), to MATH BYTE / FLOAT with that formula (WAVE BYTE / FLOAT, ALGO 4 index, VAR 0: no text written, any length);
// any other formula (up to 63 characters) to MATH's own (WAVE USER). The text is the
// person's, made ASCII first (worklet.js asciiFormula); the device compiles it and keeps its previous program when it
// does not compile (the reply's text says which one it plays). No DOM: node tests (formula_test.mjs).
const ENG_MATH = 3, ENG_FUNC = 18, RW_BYTE = 5, RW_FLOAT = 6, RW_USER = 7;
const v14 = (v) => { const x = (v | 0) + 8192; return [x & 127, (x >> 7) & 127]; };
/* INFO's numbers after the version: NENGINES, P_COUNT, G_COUNT, NSTEP, P_E0 */
export function infoNumbers(a) {
  const z = a.indexOf(0);
  if (z < 0) throw new Error("no INFO");
  return { version: String.fromCharCode(...a.slice(0, z)), nengines: a[z + 1], pcount: a[z + 2], gcount: a[z + 3], nstep: a[z + 4], pe0: a[z + 5] };
}
export async function partEngine(side, track) {
  const a = await side.request([29, [track]], { timeout: 1500, retries: 1 });
  if (!a || a[0] !== track) throw new Error("TRACK_DUMP: no reply");
  return a[1];
}
/* the part's program text (LYRIC 39 read) */
export async function partText(side, track) {
  const a = await side.request([39, [track]], { timeout: 1500, retries: 1 });
  if (!a || a[0] !== track) throw new Error("LYRIC: no reply");
  const z = a.indexOf(0, 2);
  return String.fromCharCode(...a.slice(2, z < 0 ? a.length : z));
}
/* text onto part track of side: { engine, text (as the device has it now), cut, bank } */
export async function applyOnDevice(side, track, text, run = 0, opt = {}) {
  if (/[^\x20-\x7e]/.test(text)) throw new Error("not ASCII");
  const isFunc = /^func\s*\{/.test(text), bank = !isFunc && opt.bank && opt.bank.index >= 0 ? opt.bank : null;
  if (!bank && text.length > (isFunc ? 255 : 63)) throw new Error(`up to ${isFunc ? 255 : 63} characters`);
  const I = infoNumbers(await side.request([1, []], { timeout: 1500, retries: 1 }));
  const want = isFunc ? ENG_FUNC : ENG_MATH;
  let eng = await partEngine(side, track);
  const engines = isFunc ? [ENG_FUNC] : [ENG_MATH, 7, 12, 14, 15];          // (the numbers that play as MATH)
  if (!engines.includes(eng)) {
    const sel = await side.request([27, []], { timeout: 1500 });
    await side.request([27, [track]], { timeout: 1500 });
    await side.request([8, [want, 0]], { timeout: 3000 });
    if (sel && sel[0] !== track) await side.request([27, [sel[0]]], { timeout: 1500 });   // (the selection as it was)
    eng = await partEngine(side, track);
    if (!engines.includes(eng)) throw new Error(`the part did not take ${isFunc ? "FUNC" : "MATH"}`);
  }
  const P = (k, v) => side.request([31, [track, I.pe0 + k, ...v14(v)]], { timeout: 1500 });
  if (isFunc) { await P(7, 0); await P(0, run === 2 ? 6 : run ? 5 : 4); }   // (FORM CUSTOM: its own text; RUN)
  else if (bank) {                                                          // (WAVE BYTE / FLOAT, its ALGO, no VAR)
    await P(1, bank.float ? RW_FLOAT : RW_BYTE); await P(2, 4 * (bank.index % 48)); await P(3, 0);
    return { engine: eng, cut: false, text, bank: bank.index };
  }
  else { await P(1, RW_USER); await P(3, 0); }                              // (WAVE USER, no VAR moving it)
  const a = await side.request([39, [track, ...[...text].map((c) => c.charCodeAt(0)), 0]], { timeout: 2000 });
  if (!a || a[0] !== track) throw new Error("LYRIC: no reply");
  const z = a.indexOf(0, 2);
  return { engine: eng, cut: !!a[1], text: String.fromCharCode(...a.slice(2, z < 0 ? a.length : z)) };
}
