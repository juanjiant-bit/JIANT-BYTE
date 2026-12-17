// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
// Copyright (C) 2026 Charles Vestal (X0X)
// Portions Copyright (C) 2026 Juan Ignacio Antonucci (Juan Jiant)
// Felucca in an AudioWorklet: felucca.wasm is the whole FM-1 firmware against a simulated FM-1
// (web/emu/felucca_web.c). Each render quantum asks it for 128 frames, which runs the device's clock forward;
// between quanta the page's input goes in and, about 30 times a second (4 when the page is hidden), the screen,
// the lights and any changed flash go out. After X0X's web/emu/worklet.js (charlesvestal/fm1-x0x, GPL-3.0).

// The flash the page keeps: storage.c's areas (projects, user presets and their FM6 patches, the songs
// 0x97000..0xDFFFF; the autosave 0xE5000..0xE6FFF (1.2); the settings and the second FM6 copy
// 0xFC000..0xFFFFF), only the sectors that hold something (an erased sector is all 0xFF). {offset: bytes}
export const STORE_AREAS = [[0x97000, 0xE0000], [0xE5000, 0xE7000], [0xFC000, 0x100000]];
export function storeSectors(nor) {
  const out = {};
  for (const [a, b] of STORE_AREAS)
    for (let off = a; off < b; off += 4096) {
      const s = nor.subarray(off, off + 4096);
      if (s.some((v) => v !== 0xFF)) out[off] = s.slice();
    }
  return out;
}
export function restoreSectors(nor, sectors) {
  for (const [k, v] of Object.entries(sectors || {})) {
    const off = +k, b = v instanceof Uint8Array ? v : new Uint8Array(v);
    if (STORE_AREAS.some(([a, e]) => off >= a && off + 4096 <= e && off % 4096 === 0) && b.length === 4096)
      nor.set(b, off);
  }
}

export const HOLD_MS = 24;

/* (pm, as JIANT FM's worklet) the editor protocol's requests into the emulator (editor-api.h web_ed: the firmware's own
 * editor.c): a request [cmd, ...args] (7-bit bytes) in, the device's reply [...] out, null when it sends none. The page's
 * panels (the project manager pm-ui.js / pm-byte.js, the FUNC panel, the piano roll) talk to it over a MessagePort of
 * their own ("edport"), so the page's own messages stay as they are. A flash write goes out with the next frame's
 * sectors, as a save on the device does. */
export function edServe(ex, req) {
  if (!ex.web_ed || !Array.isArray(req) || !req.length || req.length > 400) return null;
  new Uint8Array(ex.memory.buffer, ex.web_ed_buf(), req.length).set(req.map((v) => v & 255));
  const n = ex.web_ed(req.length);
  return n ? Array.from(new Uint8Array(ex.memory.buffer, ex.web_ed_reply(), n)) : null;
}
/* (pm) the project manager's device actions the editor protocol has no command for (pm-api.h): { pm: "save", n, name }
 * (SAVE > PROJECT n of the music playing), { pm: "load", n } (PROJECT n opened), { pm: "cur" }: the reply [rc] (pm-api.h's
 * codes; "cur": [the open project | 128 for a generator draft]), [255] when this build has neither. (BYTE) { pm: "gen" }:
 * the generator's info (web_gen_info), [255] without it: [rc 0, ...9 info] */
export function pmServe(ex, q) {
  if (q.pm === "cur") return ex.web_pm_cur ? [ex.web_pm_cur() & 255] : ex.web_song_cur ? [ex.web_song_cur() & 127] : [255];
  if (q.pm === "load") return ex.web_pm_load ? [ex.web_pm_load(q.n >>> 0)] : [255];
  if (q.pm === "save") {
    if (!ex.web_pm_save) return [255];
    const nm = new Uint8Array(ex.memory.buffer, ex.web_pm_name(), 13), s = String(q.name || "").slice(0, 12);
    nm.fill(0);
    for (let i = 0; i < s.length; i++) nm[i] = s.charCodeAt(i) & 127;
    return [ex.web_pm_save(q.n >>> 0)];
  }
  if (q.pm === "gen") {
    if (!ex.web_gen_info) return [255];
    return [0, ...Array.from(new Int32Array(ex.memory.buffer, ex.web_gen_info(), 9))];
  }
  return [255];
}
/* (func panel) a formula as the firmware takes it: printable ASCII on one line. A phone's keyboard puts in what looks the
 * same and is not (smart quotes, dashes, a no-break space, an ellipsis, full-width signs, CR LF): those made ASCII,
 * anything else left for the compiler to point at */
export function asciiFormula(s) {
  return String(s || "").normalize("NFKC")
    .replace(/[‘’‚‛′´`]/g, "'").replace(/[“”„‟″«»]/g, '"')
    .replace(/[‐-―−]/g, "-").replace(/…/g, "...").replace(/[×∗⋅]/g, "*").replace(/÷/g, "/")
    .replace(/[​-‍⁠﻿]/g, "").replace(/[\s  -   　]+/g, " ");
}
export const FE_NAMES = ["", "Syntax", "Unknown name", "Arguments", "Too long", "Too deep", "Too complex", "Table full",
  "More than two states (or a state set to non-zero)", "Empty"];
const ENGINE_NAMES = { 3: "MATH", 7: "MATH", 12: "MATH", 14: "MATH", 15: "MATH", 10: "DRUM-W", 17: "HIVE", 18: "FUNC" };
export const engineName = (e) => ENGINE_NAMES[e] || ([0, 2, 5, 8, 11, 13, 16].includes(e) ? "WAVE" : `ENG ${e}`);
export const KIND_NAMES = ["", "FUNC", "BYTE", "FLOAT", "USER", "WAVE"];
const cstr = (ex, p, max = 256) => { const b = new Uint8Array(ex.memory.buffer, p, max); let s = ""; for (let i = 0; i < max && b[i]; i++) s += String.fromCharCode(b[i]); return s; };
const putText = (ex, s) => { const b = new Uint8Array(ex.memory.buffer, ex.web_func_buffer(), 256); b.fill(0); for (let i = 0; i < s.length && i < 255; i++) b[i] = s.charCodeAt(i); };
/* part t's formula (formula-api.h web_formula): { track, engine, engineName, kind, kindName, float, run, form, bank, max, text } */
export function formulaOf(ex, t) {
  if (!ex.web_formula) {
    const text = ex.web_func_get ? cstr(ex, ex.web_func_get(t)) : "";
    return { track: t, engine: -1, engineName: "", kind: 1, kindName: "FUNC", float: 1, run: ex.web_func_mode ? ex.web_func_mode(t, -1) : 0, form: 0, bank: -1, max: 255, text };
  }
  const o = Array.from(new Int32Array(ex.memory.buffer, ex.web_formula(t), 8));
  const kindName = o[1] === 4 ? (o[2] ? "USER FLOAT" : "USER BYTE") : KIND_NAMES[o[1]] || "";
  return { track: t, engine: o[0], engineName: engineName(o[0]), kind: o[1], kindName, float: o[2], run: o[3], form: o[4], bank: o[5], max: o[6],
           text: cstr(ex, ex.web_formula_text()) };
}
/* a text checked (formula-api.h web_fvm_check): { rc, pos, float, func, states, length, error } */
export function checkFormula(ex, text) {
  putText(ex, text);
  if (!ex.web_fvm_check) return { rc: 0, pos: 0, error: "" };
  const o = new Int32Array(ex.memory.buffer, ex.web_fvm_check(), 6);
  return { rc: o[0], pos: o[1], float: o[2], func: o[3], states: o[4], length: o[5], error: o[0] ? `${FE_NAMES[o[0]] || "Compile error"} at ${o[1] + 1}` : "" };
}
/* part t given a formula: a func{} program to FUNC (web_func_apply, RUN run), any other to MATH USER (web_math_apply).
 * { applied, error, pos, text } */
export function applyFormula(ex, t, raw, run = null) {
  const text = asciiFormula(raw).trim();
  const isFunc = /^func\s*\{/.test(text);
  const max = isFunc ? 255 : 63;
  if (!text) return { applied: false, error: "Empty", pos: 0, text };
  if (text.length > max) return { applied: false, error: `Up to ${max} characters (${text.length})`, pos: max, text };
  if (/[^\x20-\x7e]/.test(text)) { const pos = text.search(/[^\x20-\x7e]/); return { applied: false, error: `Not ASCII at ${pos + 1}`, pos, text }; }
  if (!isFunc && !ex.web_math_apply) return { applied: false, error: "This emulator takes only func{} programs", pos: 0, text };
  putText(ex, text);
  const rc = isFunc ? ex.web_func_apply(t) : ex.web_math_apply(t);
  const pos = ex.web_func_error_pos();
  if (rc) return { applied: false, error: `${FE_NAMES[rc] || "Compile error"} at ${pos + 1}`, pos, text };
  if (isFunc && run != null && ex.web_func_mode) ex.web_func_mode(t, run | 0);
  return { applied: true, error: "", pos: -1, text };
}
/* the bank formula a text is (BYTE's f 0, FLOAT's f 1): its index 0..47, -1 none */
export function bankIndex(ex, text, flt) {
  if (!ex.web_fvm_bank) return -1;
  const s = asciiFormula(text).trim();
  for (let i = 0; i < 48; i++) { ex.web_fvm_bank(flt ? 1 : 0, i); if (asciiFormula(cstr(ex, ex.web_func_buffer())).trim() === s) return i; }
  return -1;
}
/* (func panel) part t given a formula as the panel's tab asks (mode FUNC, BYTE, FLOAT or MATH): a func{} to FUNC; a
 * bank's text on BYTE / FLOAT (or one longer than USER's 63, which only its bank plays) to MATH BYTE / FLOAT with that
 * bank formula (web_math_bank); any other to MATH USER (its own text: a bytebeat or, FIX, a floatbeat).
 * { applied, error, pos, text, bank } */
export function applyAs(ex, t, raw, run = null, mode = "") {
  const text = asciiFormula(raw).trim();
  if (text && !/^func\s*\{/.test(text) && ex.web_math_bank) {
    const long = text.length > 63;
    const order = mode === "FLOAT" ? (long ? [1, 0] : [1]) : mode === "BYTE" ? (long ? [0, 1] : [0]) : long ? [0, 1] : [];
    for (const f of order) {
      const i = bankIndex(ex, text, f);
      if (i >= 0 && !ex.web_math_bank(t, f, i)) return { applied: true, error: "", pos: -1, text, bank: i, bankFloat: f };
    }
  }
  return { ...applyFormula(ex, t, raw, run), bank: -1 };
}
/* (generator panel, func-ui.js) WAVE and DRUM-W take knobs, not a text: part t given WAVE's knobs ({ engine 13, e: the
 * eight P_E0.. values, common: [[id, value]] (the LFO on SHP) }) or a DRUM-W pad ({ engine 10, pad, arr: web_dw_pad's
 * int32[31] }), the part switched to the engine first when it plays another (as ENGINE does: its preset 0, then these).
 * { applied, error, values (as the part has them after) } */
export function applyKnobs(ex, t, k) {
  if (!ex.web_trk_param || !ex.web_trk_engine) return { applied: false, error: "This emulator takes no knobs" };
  if (ex.web_trk_engine(t, k.engine) !== k.engine) return { applied: false, error: "the part did not take the engine" };
  const e0 = ex.web_p_e0(), values = {};
  (k.e || []).forEach((v, i) => { values[e0 + i] = ex.web_trk_param(t, e0 + i, v | 0, 1); });
  for (const [id, v] of k.common || []) values[id] = ex.web_trk_param(t, id, v | 0, 1);
  if (k.arr && ex.web_dw_pad) {
    new Int32Array(ex.memory.buffer, ex.web_dw_pad(k.pad & 7, 0), 32).set(k.arr.slice(0, 31).map((v) => v | 0));
    values.pad = Array.from(new Int32Array(ex.memory.buffer, ex.web_dw_pad(k.pad & 7, 1), 31));
  }
  return { applied: true, error: "", values };
}
/* DRUM-W's kit as it is (op 0) or the factory's pads with the kit's patches (op 2): eight int32[31] */
export const dwKit = (ex, op = 0) => ex.web_dw_pad ? Array.from({ length: 8 }, (_, p) => Array.from(new Int32Array(ex.memory.buffer, ex.web_dw_pad(p, op), 31))) : null;
const RUNS = ["TRIG", "PLAY", "FREE"];
/* (generator panel) every part as the destination list shows it: its formula (formulaOf), a word of what it plays (FUNC's
 * recipe or CUSTOM and RUN, MATH's bank or USER, WAVE's tables), FUNC's ROOT; the part selected and the tempo */
export function partsOf(ex) {
  const n = ex.web_trk_live ? ex.web_trk_live() : 6, tracks = [], e0 = ex.web_p_e0 ? ex.web_p_e0() : -1;
  const P = (t, k) => e0 >= 0 ? ex.web_trk_param(t, e0 + k, 0, 0) : 0;
  for (let t = 0; t < 6; t++) {
    const f = { ...formulaOf(ex, t), live: t < n };
    let det = "";
    if (f.kind === 1) {
      let form = "CUSTOM";
      if (f.form > 0 && ex.web_func_form) { ex.web_func_form(f.form); form = cstr(ex, ex.web_formula_text()) || `FORM ${f.form}`; }
      det = `${form} · RUN ${RUNS[f.run] || "TRIG"}`; f.root = P(t, 6);
    } else if (f.kind === 2 || f.kind === 3) det = `${f.kindName} · banco ${f.kindName[0]}${String(f.bank + 1).padStart(2, "0")}`;
    else if (f.kind === 4) det = `USER · ${f.float ? "FIX" : "INT"} · texto propio`;
    else if (f.engineName === "WAVE" && e0 >= 0) {
      det = `${WAVE_TABLES[P(t, 0) & 15]}/${WAVE_TABLES[P(t, 4) & 15]}`;
      const shp = ex.web_trk_param(t, 15, 0, 0), lr = ex.web_trk_param(t, 9, 0, 0);   // (P_LD_SHP, P_LRATE: the morph)
      f.knobs = { A: P(t, 0) & 15, pos: P(t, 1), warp: P(t, 2), amt: P(t, 3), B: P(t, 4) & 15, mix: P(t, 5), det: P(t, 6), sub: P(t, 7),
                  rate: shp > 0 ? +(0.05 * 800 ** (Math.max(0, lr) / 127)).toFixed(3) : 0, depth: Math.max(0, Math.min(63, shp)) };
    }
    else if (f.engineName === "DRUM-W") det = "el kit";
    tracks.push({ ...f, detail: det });
  }
  return { tracks, bpm: ex.web_bpm ? ex.web_bpm(0) : 120, playing: ex.web_playing() };
}
const WAVE_TABLES = ["SINE", "FM2", "FMR", "TRISY", "SAWSQ", "DRIVE", "RING", "FOLD", "ODD", "PULSE", "STEP", "BITS", "FORMT", "NOISE", "SINTR", "SATUR"];
export function edVersion(ex) {
  if (!ex.web_version) return "";
  const m = new Uint8Array(ex.memory.buffer, ex.web_version(), 64), z = m.indexOf(0);
  return String.fromCharCode(...m.subarray(0, z < 0 ? 64 : z));
}

if (typeof registerProcessor === "function") {
  const clock = globalThis.performance ? () => globalThis.performance.now() : () => Date.now();
  /* (studio) the editor's replies and pushes waiting in the device (editor-api.h), each a whole F0..F7 message */
function sysexOut(ex) {
  const out = [];
  for (let n, k = 0; k < 64 && (n = ex.web_sysex_out()); k++) out.push(Array.from(new Uint8Array(ex.memory.buffer, ex.web_sysex_msg(), n)));
  return out;
}
class Felucca extends AudioWorkletProcessor {
    constructor() {
      super();
      this.ex = null;
      this.sentDraws = -1;
      this.sentWrites = -1;
      this.sentLeds = "";
      this.lastFrame = 0;
      this.period = 1 / 30;
      this.busy = 0;
      this.frames = 0;
      this.queue = [];                                // button / key changes, each held >= HOLD_MS of device time
      this.nextOk = 0;
      this.port.onmessage = (e) => this.onMessage(e.data);
    }

    async onMessage(m) {
      if (m.type === "load") {
        try {
          const { instance } = await WebAssembly.instantiate(m.wasm, {});
          const ex = instance.exports;
          ex._initialize();
          ex.web_nor_erase();
          restoreSectors(new Uint8Array(ex.memory.buffer, ex.web_nor(), ex.web_nor_size()), m.sectors);
          ex.web_master(m.master ?? 700);
          if (ex.web_seed) ex.web_seed((Math.random() * 4294967296) >>> 0);   // (JIANT 0.4) this session's macros
          ex.web_boot();
          this.ex = ex;
          this.preview = !!m.preview;                  // (func panel) a second instance: the preview's alone, silent
          this.idle = this.preview;                    // until a formula is given, no screen, no flash, no LEDs out
          this.boot = this.preview ? 97020 : 0;        // (its splash run through, four quanta a quantum: ~0.6 s)
          this.sentWrites = ex.web_flash_writes_count();
          this.port.postMessage({ type: "ready", rate: ex.web_sample_rate() });
        } catch (err) {
          this.port.postMessage({ type: "error", message: String(err && err.message || err) });
        }
        return;
      }
      const ex = this.ex;
      if (!ex) return;
      /* (func panel, func-ui.js) the parts' formulas: read, applied (FUNC or MATH USER), checked, made, previewed. Every
         reply says what it answers (id) and, for a part, its formula as it is after (the text that plays) */
      if (m.type === "func-get" || m.type === "func-apply" || m.type === "formula-apply") {
        if (!ex.web_func_get) { this.port.postMessage({ type: "func-result", id: m.id, error: "This engine does not support FUNC." }); return; }
        const track = Math.max(0, Math.min(5, m.track | 0));
        let r = { applied: false, error: "", pos: -1 }, was = null;
        if (m.type !== "func-get") { was = formulaOf(ex, track); r = applyAs(ex, track, m.text, m.run == null ? null : +m.run, m.mode || ""); }
        const f = formulaOf(ex, track);
        /* a failed apply keeps the person's text (normalised), not the part's: the error's place is in it; was: the
           part before (its engine and kind: the panel says when they change) */
        this.port.postMessage({ type: "func-result", id: m.id, ...f, text: r.error ? r.text : f.text, partText: f.text,
          applied: r.applied, error: r.error, pos: r.pos, bank: r.bank ?? -1,
          was: was && { engine: was.engine, engineName: was.engineName, kind: was.kind, kindName: was.kindName } });
        return;
      }
      if (m.type === "formulas") {                 // (func panel) every part: its engine and the formula it plays
        const n = ex.web_trk_live ? ex.web_trk_live() : 6, tracks = [];
        for (let t = 0; t < 6; t++) tracks.push({ ...formulaOf(ex, t), live: t < n });
        this.port.postMessage({ type: "formulas", id: m.id, tracks, playing: ex.web_playing() });
        return;
      }
      if (m.type === "audio-in") {                 // (v1.3b7) EXT's AUDIO IN: 0 off, 1 the page's input, 2 the test signal
        this.inMode = m.mode | 0;
        if (ex.web_in_mode) ex.web_in_mode(this.inMode);
        return;
      }
      if (m.type === "bt-sim") {                   // (SWARM) the simulated swarm, both instances alike (bt_sim.h)
        if (ex.web_bt_sim) ex.web_bt_sim(m.on ? 1 : 0, m.seed >>> 0, m.hand == null ? -1 : m.hand | 0);
        const dev = []; for (let i = 0; i < 5; i++) dev.push(ex.web_bt_read ? ex.web_bt_read(i) : 0);
        this.port.postMessage({ type: "bt-sim", id: m.id, dev });
        return;
      }
      if (m.type === "formula-check") {
        const text = asciiFormula(m.text).trim(), func = /^func\s*\{/.test(text);   // (and the bank formula it is, if one)
        const bankByte = func ? -1 : bankIndex(ex, text, 0), bankFloat = func ? -1 : bankIndex(ex, text, 1);
        this.port.postMessage({ type: "formula-check", id: m.id, ...checkFormula(ex, text), bankByte, bankFloat });
        return;
      }
      if (m.type === "formula-gen") {             // (func panel) the firmware's own generators and banks
        let text = "", name = "", error = "";
        if (!ex.web_fvm_invent) error = "This emulator has no generator.";
        else if (m.engine === "byte") { ex.web_fvm_invent(m.seed >>> 0, m.band | 0); text = cstr(ex, ex.web_func_buffer()); }
        else if (m.engine === "move") { putText(ex, asciiFormula(m.text).trim().slice(0, 63)); ex.web_fvm_move(m.seed >>> 0, m.vary | 0); text = cstr(ex, ex.web_func_buffer()); }
        else if (m.engine === "bank") { ex.web_fvm_bank(m.float ? 1 : 0, m.index | 0); text = cstr(ex, ex.web_func_buffer()); }
        else if (m.engine === "form") { ex.web_func_form(m.index | 0); text = cstr(ex, ex.web_func_buffer()); name = cstr(ex, ex.web_formula_text()); }
        this.port.postMessage({ type: "formula-gen", id: m.id, text, name, error, ...(text ? checkFormula(ex, text) : {}) });
        return;
      }
      if (m.type === "preview") {                  // (func panel) the preview instance: one formula alone, a func{} on
        let r = { applied: false, error: "" };     // part 1 (FREE: its own clock), MATH's on part 2 (a held note): never
        if (this.note != null) { ex.web_midi(0x81, this.note, 0); this.note = null; }   // one part switched between them
        if (ex.web_func_mode) ex.web_func_mode(0, 0);
        if (m.stop) { this.idle = true; this.port.postMessage({ type: "preview", id: m.id, stopped: true }); return; }
        const isFunc = /^func\s*\{/.test(asciiFormula(m.text).trim());
        if (ex.web_mix_skip) ex.web_mix_skip(isFunc ? 0x3E : 0x3D);   // (the other parts left out of the mix)
        r = applyAs(ex, isFunc ? 0 : 1, m.text, 2, m.mode || "");   // (a bank's text in its own mode, as APPLY plays it)
        if (r.applied && !isFunc) { this.note = (m.note | 0) || 60; ex.web_midi(0x91, this.note, 100); }
        this.idle = !r.applied;
        this.port.postMessage({ type: "preview", id: m.id, ...r });
        return;
      }
      if (m.type === "gen-parts") { this.port.postMessage({ type: "gen-parts", id: m.id, ...partsOf(ex), kit: dwKit(ex, 0), factory: dwKit(ex, 2) }); return; }
      if (m.type === "gen-apply") {                // (generator panel) APLICAR: a text (FUNC, MATH) or knobs (WAVE, DRUM-W)
        const track = Math.max(0, Math.min(5, m.track | 0)), was = formulaOf(ex, track);
        let r;
        if (m.knobs) r = applyKnobs(ex, track, m.knobs);
        else {
          r = applyAs(ex, track, m.text, m.run == null ? null : +m.run, m.mode || "");
          if (r.applied && m.root != null && ex.web_trk_param && /^func\s*\{/.test(r.text)) ex.web_trk_param(track, ex.web_p_e0() + 6, m.root | 0, 1);
        }
        const now = partsOf(ex).tracks[track];
        this.port.postMessage({ type: "gen-apply", id: m.id, ...r, part: now, was: { engineName: was.engineName, kind: was.kind, kindName: was.kindName } });
        return;
      }
      if (m.type === "gen-preview") {              // (generator panel) ESCUCHAR: the firmware alone in the preview instance:
        const r = this.genPreview(ex, m);          // FUNC FREE on part 1, MATH on part 2 (a held note), WAVE on part 4 (a
        this.port.postMessage({ type: "gen-preview", id: m.id, ...r });   // held note), a DRUM-W pad on part 3 (its pattern)
        return;
      }
      if (m.type === "buttons" || m.type === "keys") this.queue.push(m);
      else if (m.type === "hybrid-select") {
        const ok = !!ex.web_hybrid_select(m.track >>> 0, m.patch >>> 0);
        this.port.postMessage({ type: "hybrid-reply", id: m.id, error: ok ? 0 : 1 });
      }
      else if (m.type === "hybrid-read") {
        const get = (s, i, f) => ex.web_hybrid_read(m.patch >>> 0, s, i, f);
        const count = get(0, 0, 0), wires = get(0, 0, 2);
        if (count < 1 || count > 12 || wires < 0 || wires > 48) {
          this.port.postMessage({ type: "hybrid-reply", id: m.id, error: "Patch inválido" });
        } else {
          const nodes = Array.from({length: count}, (_, i) => ({
            ref: get(1,i,0), kind: get(1,i,1), shape: get(1,i,2), macro: get(1,i,3),
            base: get(1,i,4), depth: get(1,i,5), transpose: get(1,i,6), modDepth: get(1,i,7)
          }));
          const links = Array.from({length: wires}, (_, i) => ({
            src: get(2,i,0), dst: get(2,i,1), port: get(2,i,2), gain: get(2,i,3)
          }));
          const templates = [];
          for (let i = 0; i < 72; i++) {
            const kind = get(3,i,0);
            if (kind >= 0) templates.push({ref:i, kind, shape:get(3,i,1)});
          }
          const values = Array.from({length:4}, (_, i) => ex.web_hybrid_value(m.track >>> 0, i, -1));
          this.port.postMessage({type:"hybrid-reply", id:m.id,
            data:{count, out:get(0,0,1), revision:get(0,0,3), nodes, wires:links, templates, values}});
        }
      }
      else if (m.type === "hybrid-write") {
        const g = m.graph;
        let err = ex.web_hybrid_begin(g.nodes.length, g.out, g.wires.length);
        for (let i = 0; !err && i < g.nodes.length; i++) {
          const n = g.nodes[i];
          err = ex.web_hybrid_node(i, n.ref, n.base, n.depth, n.transpose, n.modDepth, n.macro);
        }
        for (let i = 0; !err && i < g.wires.length; i++) {
          const w = g.wires[i];
          err = ex.web_hybrid_wire(i, w.src, w.dst, w.port, w.gain);
        }
        if (!err) err = ex.web_hybrid_commit(m.patch >>> 0);
        this.port.postMessage({type:"hybrid-reply", id:m.id, error:err});
      }
      else if (m.type === "hybrid-reset") {
        const ok = ex.web_hybrid_reset(m.patch >>> 0);
        this.port.postMessage({type:"hybrid-reply", id:m.id, error:ok ? 0 : 1});
      }
      else if (m.type === "hybrid-tap") {
        ex.web_hybrid_tap(m.track >>> 0, m.patch >>> 0, m.node >>> 0);
        this.hyTapSeq = 0;
      }
      else if (m.type === "hybrid-value") {
        ex.web_hybrid_value(m.track >>> 0, m.slot >>> 0, m.value | 0);
      }
      else if (m.type === "enc") ex.web_enc(m.role, m.n | 0);
      else if (m.type === "master") ex.web_master(m.value | 0);
      else if (m.type === "midi") ex.web_midi(m.data[0] | 0, m.data[1] | 0, m.data[2] | 0);
      else if (m.type === "tap") {                 // (studio) the stems and MIDI OUT to JIANT Studio's recorder
        const on = !!m.on && !!ex.web_stems;
        if (ex.web_stems) ex.web_stems(on ? 1 : 0);
        if (ex.web_midi_tap) ex.web_midi_tap(on ? 1 : 0);
        this.tap = on ? { planes: Array.from({ length: 8 }, () => new Float32Array(4096)), mix: [new Float32Array(4096), new Float32Array(4096)], n: 0, at: this.pos, midi: [] } : null;
        this.port.postMessage({ type: "tap", on, stems: !!ex.web_stems });
      }
      else if (m.type === "sysex") {               // (studio) the web editor's frame (editor-api.h): its replies at once
        if (!ex.web_sysex || !Array.isArray(m.data) || m.data.length > 640) return;
        new Uint8Array(ex.memory.buffer, ex.web_sysex_buf(), m.data.length).set(m.data.map((v) => v & 255));
        ex.web_sysex(m.data.length);
        const out = sysexOut(ex);
        if (out.length) this.port.postMessage({ type: "sysex", msgs: out });
      }
      else if (m.type === "edport" && m.port) {        // (pm) a panel's own channel to the editor protocol
        const port = m.port;
        port.onmessage = (e) => {
          const q = e.data || {}, x = this.ex;
          let reply = null, error = "";
          try { reply = !x ? null : q.pm ? pmServe(x, q) : edServe(x, q.req); } catch (err) { error = String(err && err.message || err); }
          port.postMessage({ seq: q.seq, reply, error, version: x ? edVersion(x) : "" });
          if (x) this.sentDraws = -1;                   // (the screen after a write, at once)
        };
        port.postMessage({ seq: 0, reply: null, version: edVersion(ex) });
      }
      else if (m.type === "visible") this.period = m.on ? 1 / 30 : 1 / 4;
      else if (m.type === "vis") {                 // (visgen) JIANT Studio's VIS: the song's recipe inputs, the music now
        if (!ex.web_vis_info) { this.port.postMessage({ type: "vis", id: m.id, error: "This engine has no VIS." }); return; }
        const o = new Int32Array(ex.memory.buffer, ex.web_vis_info(), 21);
        const info = { seed: o[0], recipe: o[1], genre: o[2], energy: o[3], engines: o[4], section: o[5], palette: o[6],
          mix: o[7], deform: o[8], react: o[9], levels: Array.from(o.subarray(10, 16)), hits: o[16], root: o[17],
          quality: o[18], step: o[19], playing: o[20] };
        this.port.postMessage({ type: "vis", id: m.id, info });
      }
      else if (m.type === "gen") {                 // (studio) the generator: a command (cmd a number), then its info
        if (!ex.web_gen_info) { this.port.postMessage({ type: "gen", id: m.id, error: "This engine has no GEN for the page." }); return; }
        let rc;
        if (m.cmd === 10) rc = ex.web_gen_resound ? ex.web_gen_resound(m.arg >>> 0) : null;   // (v1.1b5) RESOUND (arg: a seed
        else if (m.cmd === 11) rc = ex.web_gen_resound_undo ? ex.web_gen_resound_undo() : null;   // 0..9999), 11 its undo
        else if (typeof m.cmd === "number") ex.web_gen_cmd(m.cmd >>> 0, m.arg | 0);
        const o = new Int32Array(ex.memory.buffer, ex.web_gen_info(), 9);
        const info = { genre: o[1], seed: o[2], energy: o[4], form: o[5], playing: o[7], salt: o[8] };
        const state = null;                        // (the generator's whole state retired with RADIO, MOOD and EXPLORE)
        let genres;
        if (m.genres) {
          genres = [];
          for (let i = 0, p; (p = ex.web_gen_genre(i)); i++) {
            const b = new Uint8Array(ex.memory.buffer, p, 32); let t = "";
            for (let j = 0; j < 32 && b[j]; j++) t += String.fromCharCode(b[j]);
            genres.push(t);
          }
        }
        const rs = ex.web_gen_resound_seed ? ex.web_gen_resound_seed() >>> 0 : 0xFFFFFFFF;   // (v1.1b5) the last RESOUND's seed
        this.port.postMessage({ type: "gen", id: m.id, info, genres, state, rc, resound: !!ex.web_gen_resound,
          rs: rs === 0xFFFFFFFF ? null : rs });
      }
    }

    /* (generator panel) the preview instance given what ESCUCHAR plays; a text keeps its held note when it stays on the
       same part (solo / mute changing it: no new attack); { applied, error, text } */
    genPreview(ex, m) {
      const off = () => { if (this.held) { ex.web_midi(0x80 | this.held.ch, this.held.note, 0); this.held = null; } };
      if (this.pat) { if (this.pat.on) ex.web_midi(0x80 | this.pat.ch, this.pat.note, 0); this.pat = null; }
      if (m.stop) { off(); this.idle = true; return { stopped: true }; }
      if (m.bpm && ex.web_bpm) ex.web_bpm(m.bpm | 0);
      let part, r;
      if (m.knobs) {
        part = m.knobs.engine === 10 ? 2 : 3;
        r = applyKnobs(ex, part, m.knobs);
      } else {
        part = /^func\s*\{/.test(asciiFormula(m.text).trim()) ? 0 : 1;
        if (part === 0 && ex.web_func_mode) ex.web_func_mode(0, 0);
        r = applyAs(ex, part, m.text, 2, m.mode || "");
        if (r.applied && part === 0 && m.root != null && ex.web_trk_param) ex.web_trk_param(0, ex.web_p_e0() + 6, m.root | 0, 1);
      }
      if (ex.web_mix_skip) ex.web_mix_skip(0x3F & ~(1 << part));
      const note = (m.note | 0) || 60;
      if (!r.applied) { off(); this.idle = true; return r; }
      if (m.knobs && m.knobs.engine === 10) {       // (a pad in its pattern: its note on the steps, the tempo's 1/16s)
        off();
        const steps = m.steps || [0, 4, 8, 12], len = Math.max(64, Math.round(ex.web_sample_rate() * 15 / ((m.bpm | 0) || 120)));
        this.pat = { ch: part, note, steps, len, k: 0, next: 0, at: 0, on: false };
      } else if (part !== 0 && !(this.held && this.held.ch === part && this.held.note === note)) {
        off(); ex.web_midi(0x90 | part, note, 100); this.held = { ch: part, note };
      } else if (part === 0) off();
      this.idle = false;
      return { ...r, part };
    }
    patTick(ex, n) {                                 // (the pad's pattern: note on at its steps, off half a step after)
      const P = this.pat;
      while (P.at + n > P.next) {
        if (P.on && P.next >= P.offAt) { ex.web_midi(0x80 | P.ch, P.note, 0); P.on = false; }
        if (P.steps.includes(P.k % 16)) { if (P.on) ex.web_midi(0x80 | P.ch, P.note, 0); ex.web_midi(0x90 | P.ch, P.note, 110); P.on = true; P.offAt = P.next + P.len / 2; }
        P.k++; P.next += P.len;
      }
      if (P.on && P.at + n > P.offAt) { ex.web_midi(0x80 | P.ch, P.note, 0); P.on = false; }
      P.at += n;
    }

    publish() {
      const ex = this.ex, mem = ex.memory.buffer;
      const msg = { type: "frame" };
      const leds = [ex.web_lit_buttons(), ex.web_lit_keys(), ex.web_dim_buttons(), ex.web_dim_keys(), ex.web_dim_level(),
                    ex.web_breath_buttons(), ex.web_breath_keys(), ex.web_mid_keys ? ex.web_mid_keys() : 0,
                    ex.web_hi_keys ? ex.web_hi_keys() : 0];   // (v1.9.3: DIM HI's brighter level, fm1_led_hi)
      const an = ex.web_anim_levels ? ex.web_anim_levels() : 0;   // the power-on sweep: each LED's level
      const anim = an ? Array.from(new Uint8Array(mem, an, 41)) : null;
      const key = leds.join(",") + (anim ? ";" + anim.join(",") : "");
      if (key !== this.sentLeds) {
        this.sentLeds = key;
        msg.leds = leds;
        msg.anim = anim;
      }
      if (this.frames >= 44100) {                     // the share of real time spent running the device
        msg.load = this.busy / (this.frames / 44.1);
        this.busy = this.frames = 0;
      }
      const transfer = [];
      const draws = ex.web_screen_draws();
      if (draws !== this.sentDraws) {
        this.sentDraws = draws;
        msg.fb = new Uint16Array(mem, ex.web_screen(), 240 * 240).slice();
        transfer.push(msg.fb.buffer);
      }
      const writes = ex.web_flash_writes_count();
      if (writes !== this.sentWrites) {               // a save is done within one main-loop pass: whole here
        this.sentWrites = writes;
        msg.sectors = storeSectors(new Uint8Array(mem, ex.web_nor(), ex.web_nor_size()));
      }
      if (ex.web_editor_poll) {                       // (studio) the editor's live pushes (WATCH), in the same message
        ex.web_editor_poll();
        const out = sysexOut(ex);
        if (out.length) msg.sysex = out;
      }
      if (ex.web_play_state) {                        // (piano roll) the playhead: the step of each part, the part, the row
        const ps = Array.from(new Int32Array(mem, ex.web_play_state(), 10)), k = ps.join(",");
        if (k !== this.sentPlay) { this.sentPlay = k; msg.play = { playing: !!ps[0], part: ps[1], song: !!ps[2], row: ps[3], steps: ps.slice(4) }; }
      }
      if (msg.leds || msg.fb || msg.sectors || msg.sysex || msg.play || msg.load !== undefined) this.port.postMessage(msg, transfer);
    }

    // A click's down and up can arrive within one render quantum, but the FM-1's contacts never close for less than
    // its debounce, and the UI reads them once a frame: each change of the buttons or the keys stays HOLD_MS of the
    // device's time before the next one goes in (a tap: down for a frame and more, then up).
    input() {
      const ex = this.ex, now = ex.web_now_ms();
      while (this.queue.length && now - this.nextOk >= 0) {
        const m = this.queue.shift();
        if (m.type === "buttons") ex.web_buttons(m.mask >>> 0);
        else ex.web_keys(m.mask >>> 0);
        this.nextOk = now + HOLD_MS;
      }
    }

    /* (studio) a block's stems (web_stem_out: T1..T6, FX L, FX R) and the MIDI OUT packets it sent (each at its sample),
       posted about every 93 ms: { at: the first sample's number, planes, midi: [{ at, data }], mix: [L, R] (the output
       as it plays, after the master: the emulator page's ● REC) } */
    tapBlock(ex, n) {
      const T = this.tap;
      for (let c = 0; c < 8; c++) T.planes[c].set(new Float32Array(ex.memory.buffer, ex.web_stem_out(c), n), T.n);
      T.mix[0].set(new Float32Array(ex.memory.buffer, ex.web_out_l(), n), T.n);
      T.mix[1].set(new Float32Array(ex.memory.buffer, ex.web_out_r(), n), T.n);
      for (let p; ex.web_midi_take && (p = ex.web_midi_take()) !== 0;) {
        const cin = p & 15, len = cin === 0xC || cin === 0xD ? 2 : cin >= 0x8 && cin <= 0xE ? 3 : cin === 0xF ? 1 : 0;
        if (len) T.midi.push({ at: this.pos, data: [(p >>> 8) & 255, (p >>> 16) & 255, (p >>> 24) & 255].slice(0, len) });
      }
      T.n += n;
      if (T.n + 128 > 4096) {
        const planes = T.planes.map((pl) => pl.slice(0, T.n)), mix = T.mix.map((pl) => pl.slice(0, T.n));
        this.port.postMessage({ type: "tap-chunk", at: T.at, planes, midi: T.midi, mix }, [...planes, ...mix].map((pl) => pl.buffer));
        T.n = 0; T.at = this.pos + n; T.midi = [];
      }
    }

    process(inputs, outputs) {
      const ex = this.ex;
      if (!ex) return true;
      if (this.queue.length) this.input();
      const out = outputs[0], n = out[0].length;
      if (this.boot > 0) {                             // (the preview's power-on, silent, a few quanta at a time)
        for (let k = 0; k < 4 && this.boot > 0; k++, this.boot -= 128) ex.web_render(128);
        for (const ch of out) ch.fill(0);
        return true;
      }
      if (this.idle) { for (const ch of out) ch.fill(0); return true; }   // (the preview stopped: nothing run, silence)
      const t0 = clock();
      if (this.pat) this.patTick(ex, n);
      const inp = inputs && inputs[0];             // (v1.3b7) AUDIO IN: the page's microphone or line input, for EXT
      if (this.inMode === 1 && inp && inp.length && ex.web_in_push) {
        new Float32Array(ex.memory.buffer, ex.web_in_l(), n).set(inp[0].subarray(0, n));
        new Float32Array(ex.memory.buffer, ex.web_in_r(), n).set((inp[1] || inp[0]).subarray(0, n));
        ex.web_in_push(n);
      }
      ex.web_render(n);
      if (ex.web_hybrid_tap_seq && currentTime - (this.hyTapTime || 0) >= 0.05) {
        const seq = ex.web_hybrid_tap_seq();
        if (seq && seq !== this.hyTapSeq) {
          this.hyTapSeq = seq; this.hyTapTime = currentTime;
          const size = ex.web_hybrid_tap_size(), pos = ex.web_hybrid_tap_pos();
          const raw = new Int32Array(ex.memory.buffer, ex.web_hybrid_tap_samples(), size);
          const samples = new Float32Array(size);
          for (let i = 0; i < size; i++) samples[i] = raw[(pos + i) % size] / 65536;
          this.port.postMessage({type:"hy-node-scope", samples}, [samples.buffer]);
        }
      }
      if (this.tap) this.tapBlock(ex, n);
      this.pos = (this.pos || 0) + n;
      this.busy += clock() - t0;
      this.frames += n;
      out[0].set(new Float32Array(ex.memory.buffer, ex.web_out_l(), n));
      if (out[1]) out[1].set(new Float32Array(ex.memory.buffer, ex.web_out_r(), n));
      if (!this.preview && currentTime - this.lastFrame >= this.period) {
        this.lastFrame = currentTime;
        this.publish();
      }
      return true;
    }
  }
  registerProcessor("felucca", Felucca);
}
