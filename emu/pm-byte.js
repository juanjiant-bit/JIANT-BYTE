// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Juan Ignacio Antonucci (Juan Jiant)
// (pm) JIANT BYTE's adapter for the Project Manager. pm.js (what an adapter is), pm-ui.js (the panel), transfer.js (the
// backup objects, the verify, the hardware's link) and pm-api.h (the emulator's SAVE / LOAD) are JIANT FM's, copied as they
// are; everything that is BYTE's is here, so a newer pm-ui.js drops in without touching this file.
// BYTE's 6 projects and 32 user presets, on the emulator and on an FM-1 running JIANT BYTE, through the editor protocol
// (web/EDITOR_PROTOCOL.md) as the firmware answers it (editor.c, editor_backup.c):
//   projects  PROJ_LIST 95 (names, parts A..D: the panel's chips, the open one / a GEN draft: its tags), PROJ_NAME 96 (rename, live), PROJ_OP 97 (COPY / MOVE /
//             DELETE); SAVE / LOAD: the device's own SAVE > PROJECT and LOAD (pm-api.h, the emulator only); files and the
//             hardware: the backup objects (sections 40 + 4n + k, the song index 10: that project's rows)
//   presets   UP_LIST 16, UP_STORE 19 (SAVE: the selected track's sound), UP_LOAD 20, UP_ERASE 21; RENAME, COPY, MOVE,
//             files and the hardware: the 192-byte record in its bank (objects 6: 1..16, 7: 17..32). BYTE has no FM6, so
//             no patch object (id 9 is listed empty and a write of it is ignored): a preset is its record alone
// The files, as JIANT Studio reads and writes them on BYTE:
//   .b1t3   { format: "jiant-b1t3", version: 1, firmware, created, name, gen, web, backup, parts }: Studio's project
//           editor's file on BYTE (studio.js $("peexport"): format "jiant-b1t3"; its import reads file.backup, a complete
//           "felucca-backup", and its SEND restores it). gen: the generator's { genre, seed, mood, energy, form, state,
//           original } when the file is the open project (the emulator's web_gen_state), else null. web.pm.project says
//           which project of the backup the file is (a Studio file: the backup's open project, the index's cur); parts the
//           project's four sections ({ k, size, crc, data }, as Studio's project library writes them). Read too: Studio's
//           library files ("jiant-project": parts alone) and "jiant-byte-project" (the same keys)
//   .b1t3p  { format: "jiant-preset", version: 1, firmware, created, name, slot, engine, engineName, objects: [record] }:
//           record { id: 6 | 7, at, size: 192, crc, data } (base64, CRC-32 as the backup's; at: its byte offset there)
//   .b1t3b  pm.js makeBank: { format: "jiant-preset-bank", version: 1, firmware, created, name, presets: [{ slot, name,
//           objects }] }
// A preset or bank file of JIANT FM (its firmware string) is refused: the engines' numbers mean other engines there.
import * as X from "./transfer.js";
import { PMError, cleanName } from "./pm.js";

export const NSONG = 6, NPRESET = 32;
const SONG = (n, k) => 40 + 4 * n + k;
const RC_PROJ = { 1: "refused", 2: "flash", 3: "playing", 4: "occupied" };
/* the engines by number when no INFO names them (editor.c's INFO on BYTE v1.1b6) */
export const ENGINES = ["WAVE", "-", "WAVE", "MATH", "-", "WAVE", "-", "MATH", "WAVE", "-", "DRUM-W", "WAVE", "MATH", "WAVE",
  "MATH", "MATH", "WAVE", "HIVE", "FUNC"];
const b64 = (bytes) => { let s = ""; for (const b of bytes) s += String.fromCharCode(b); return btoa(s); };
const unb64 = (s) => Uint8Array.from(atob(s), (c) => c.charCodeAt(0));
const strOf = (a) => [...a].map((c) => c.charCodeAt(0) & 127);
const obj = (id, at, bytes) => ({ id, at, size: bytes.length, crc: X.bkCrc(bytes), data: b64(bytes) });
function bytesOf(o, size) {
  if (!o || typeof o.data !== "string" || !Number.isInteger(o.size) || (size != null && o.size !== size && o.size !== 0)) throw new PMError("file", "object");
  let b;
  try { b = unb64(o.data); } catch (_) { throw new PMError("file", "base64"); }
  if (b.length !== o.size || X.bkCrc(b) !== (o.crc >>> 0)) throw new PMError("file", "checksum");
  return b;
}
/* a file made by another firmware's page (JIANT FM's): its presets' engine numbers are not BYTE's */
const foreign = (fw) => typeof fw === "string" && /JIANT FM|^V\d|\bV10\./i.test(fw) && !/BYTE|B1T3/i.test(fw);

const info = new WeakMap();                            // a side's INFO (its engines' names), asked once
async function engines(side) {
  if (!info.has(side)) {
    let i = null;
    try { i = X.parseInfo(await side.request([1, []], { timeout: 1500, retries: 1 })); } catch (_) {}
    info.set(side, i);
  }
  return info.get(side)?.engines || ENGINES;
}

// ---------------------------------------------------------------------------------------------- reading a side
async function projList(side) {
  const a = await side.request([95, []], { timeout: 1500, retries: 1 });
  if (!a || a[0] || a[1] !== NSONG || a.length < 2 + 15 * NSONG) throw new PMError("noreply", "PROJ_LIST");
  return Array.from({ length: a[1] }, (_, i) => {
    const b = 2 + i * 15, parts = a[b + 1], draft = !!(a[b + 2] & 2);
    /* the generator's piece playing, nothing of it stored yet: a row of its own, "PLAYING · NOT SAVED", its SAVE at hand
       (pm-ui.js draws an unused slot as "Empty" with nothing under it; this one is the music playing) */
    if (draft && !parts) return { n: a[b], used: true, unsaved: true, parts: 0, name: "", open: true, draft: true, detail: "PLAYING · NOT SAVED" };
    return { n: a[b], used: !!parts, parts, name: String.fromCharCode(...a.slice(b + 3, b + 15).filter((c) => c)),
             open: !!(a[b + 2] & 1), draft: !!(a[b + 2] & 2), detail: [0, 1, 2, 3].map((k) => parts & (1 << k) ? "ABCD"[k] : "-").join(""),
             chips: [0, 1, 2, 3].map((k) => ({ label: "ABCD"[k], on: !!(parts & (1 << k)) })) };
  });
}
async function presetList(side) {
  const names = await engines(side), out = [];
  for (const start of [0, 16]) {
    const a = await side.request([16, [start, 16]], { timeout: 1500, retries: 1 });
    if (!a || a[0] !== start) throw new PMError("noreply", "UP_LIST");
    let p = 3;
    for (let i = 0; i < a[1]; i++) {
      const used = a[p], eng = a[p + 1]; p += 2;
      const z = a.indexOf(0, p), name = String.fromCharCode(...a.slice(p, z < 0 ? a.length : z)); p = (z < 0 ? a.length : z) + 1;
      out.push({ n: start + i, used: !!used, name: used ? name : "", engine: eng, detail: used ? names[eng] || `ENG ${eng}` : "", open: false, draft: false });
    }
  }
  return out;
}
/* the two preset banks as they are on a side (empty ones made valid) */
async function presetObjects(side) {
  const m = await X.list(side), get = async (id) => { const o = m.byId.get(id); return o && o.size ? X.getObject(side, o) : new Uint8Array(0); };
  let b6 = await get(6), b7 = await get(7);
  b6 = X.bankOk(b6) ? b6.slice() : X.emptyBank(); b7 = X.bankOk(b7) ? b7.slice() : X.emptyBank();
  return { m, b6, b7 };
}
const recAt = (k) => 8 + (k & 15) * X.UP.REC;
const bankOf = (P, k) => (k < 16 ? P.b6 : P.b7);
const recOf = (P, k) => bankOf(P, k).slice(recAt(k), recAt(k) + X.UP.REC);
function presetEntry(P, k, names) {
  const rec = recOf(P, k), p = X.presetOf(rec, names);
  if (!p) return null;
  return { slot: k, name: p.name, engine: p.engine, engineName: p.engineName, objects: [obj(6 + (k >> 4), recAt(k), rec)] };
}
/* records [{ rec, to }] into P (copies of a side's banks): the [id, bytes] to write */
function putEntries(P, list) {
  const changed = new Set();
  for (const { rec, to } of list) { bankOf(P, to).set(rec, recAt(to)); changed.add(6 + (to >> 4)); }
  return [6, 7].filter((id) => changed.has(id)).map((id) => [id, id === 6 ? P.b6 : P.b7]);
}
const recName = (rec, name) => { const r = rec.slice(); r.fill(0, 4, 16); for (let i = 0; i < name.length; i++) r[4 + i] = name.charCodeAt(i); return r; };
/* the emulator's generator (worklet.js pmServe "gen"): Studio's gen object, or null */
async function genOf(side) {
  if (!side.pm) return null;
  let r = null;
  try { r = await side.pm("gen"); } catch (_) {}
  if (!r || r[0] !== 0 || r.length < 10) return null;
  const i = r.slice(1, 10), state = r.slice(10);
  return { genre: i[1], seed: i[2], mood: i[3], energy: i[4], form: i[5], state: state.length ? state : null, original: null };
}

// ---------------------------------------------------------------------------------------------- the adapter
export const byteAdapter = {
  id: "jiant-byte", product: "JIANT BYTE", device: "BYTE",
  kinds: {
    project: { count: NSONG, ext: "b1t3", format: "jiant-b1t3", formats: ["jiant-byte-project", "jiant-project"], accept: ".b1t3,.json,application/json", nameMax: 12 },
    preset: { count: NPRESET, ext: "b1t3p", format: "jiant-preset", accept: ".b1t3p,.json,application/json", nameMax: 12 },
    bank: { ext: "b1t3b", format: "jiant-preset-bank", of: "preset", accept: ".b1t3b,.json,application/json" },
  },
  emuSide: (port) => X.emuSideFromPort(port),
  async connect(access, opt = {}) {
    const c = await X.sharedFM1(access, opt);
    if (!/BYTE|B1T3/i.test(c.info.version)) throw new PMError("notByte", c.info.version);
    info.set(c.side, c.info);
    return { side: c.side, version: c.info.version, name: c.name, bluetooth: c.bluetooth, info: c.info };
  },
  firmware: (side) => side.kind === "emu" ? `JIANT ${side.version || "BYTE"} (emulator)`.replace("JIANT JIANT", "JIANT") : side.version || "JIANT BYTE",
  caps(side) {
    const emu = side.kind === "emu";
    return { project: { save: emu, load: emu, rename: true, copy: true, move: true, remove: true, file: emu, send: true },
             preset: { save: emu, load: emu, rename: true, copy: true, move: true, remove: true, file: emu, send: true } };
  },
  list: (side, kind) => kind === "project" ? projList(side) : presetList(side),

  async save(side, kind, n, name) {
    name = cleanName(name);
    if (kind === "preset") {
      const a = await side.request([19, [n, ...strOf(name), 0]], { timeout: 4000 });
      if (a[1]) throw new PMError(a[1] === 2 ? "flash" : "refused", `preset ${n + 1}`);
      return;
    }
    if (!side.pm) throw new PMError("noSave");
    const [rc] = await side.pm("save", n, name);
    if (rc === 255) throw new PMError("noSave");
    if (rc) throw new PMError(rc === 3 ? "playing" : rc === 1 ? "refused" : "flash", `project ${n + 1}`);
  },
  async load(side, kind, n) {
    if (kind === "preset") {
      const a = await side.request([20, [n]], { timeout: 2000 });
      if (a[1]) throw new PMError("empty", `preset ${n + 1}`);
      return;
    }
    if (!side.pm) throw new PMError("noSave");
    if ((await projList(side))[n]?.unsaved) throw new PMError("isOpen", String(n + 1));   // (the piece playing: nothing to load)
    const [rc] = await side.pm("load", n);
    if (rc === 255) throw new PMError("noSave");
    if (rc === 5) throw new PMError("isOpen", String(n + 1));
    if (rc) throw new PMError(rc === 3 ? "playing" : "refused", `project ${n + 1}`);
  },
  async rename(side, kind, n, name) {
    name = cleanName(name);
    if (kind === "project") {
      const a = await side.request([96, [n, 0, ...strOf(name)]], { timeout: 3000 });
      if (a[2]) throw new PMError(RC_PROJ[a[2]] || "refused", `project ${n + 1}`);
      return;
    }
    if (!name) throw new PMError("noName");
    const P = await presetObjects(side), rec = recOf(P, n);
    if (!X.presetOf(rec)) throw new PMError("empty", `preset ${n + 1}`);
    bankOf(P, n).set(recName(rec, name), recAt(n));
    await X.writeObjects(side, [[6 + (n >> 4), bankOf(P, n)]]);
  },
  async copy(side, kind, from, to, move = false) {
    if (kind === "project") {
      const a = await side.request([97, [move ? 1 : 0, from, to, 1]], { timeout: 8000 });
      if (a[3]) throw new PMError(RC_PROJ[a[3]] || "refused", `project ${from + 1} → ${to + 1}`, { op: move ? "move" : "copy" });
      return;
    }
    const P = await presetObjects(side), rec = recOf(P, from);
    if (!X.presetOf(rec)) throw new PMError("empty", `preset ${from + 1}`);
    await X.writeObjects(side, putEntries(P, [{ rec, to }]));
    if (move) await this.remove(side, kind, from);
  },
  move(side, kind, from, to) { return this.copy(side, kind, from, to, true); },
  async remove(side, kind, n) {
    if (kind === "project") {
      const a = await side.request([97, [2, n, 0, 0]], { timeout: 8000 });
      if (a[3]) throw new PMError(RC_PROJ[a[3]] || "refused", `project ${n + 1}`, { op: "remove" });
      return;
    }
    const a = await side.request([21, [n]], { timeout: 4000 });
    if (a[1]) throw new PMError(a[1] === 2 ? "flash" : "refused", `preset ${n + 1}`);
  },

  // ------------------------------------------------------------------ files
  async exportItem(side, kind, n, onProgress) {
    const firmware = this.firmware(side), created = new Date().toISOString();
    if (kind === "preset") {
      const [e] = await this.presets(side, [n]);
      if (!e) throw new PMError("empty", `preset ${n + 1}`);
      return { format: "jiant-preset", version: 1, firmware, created, name: e.name, slot: n, engine: e.engine, engineName: e.engineName, objects: e.objects };
    }
    const list = await projList(side), p = list[n];
    if (!p || !p.parts) throw new PMError("empty", `project ${n + 1}`);   // (the piece playing unsaved: SAVE it first)
    const gen = p.open ? await genOf(side) : null;
    const backup = await X.backupFile(side, onProgress);
    backup.firmware = firmware;
    const parts = [0, 1, 2, 3].map((k) => { const o = backup.objects.find((x) => x.id === SONG(n, k)); return { k, size: o.size, crc: o.crc, data: o.data }; });
    return { format: "jiant-b1t3", version: 1, firmware, created, name: p.name, gen,
             web: { pm: { project: n, parts: p.detail } }, backup, parts };
  },
  readFile(kind, f) {
    if (kind === "preset") {
      if (!f || f.format !== "jiant-preset" || f.version !== 1 || !Array.isArray(f.objects) || f.objects.length < 1) throw new PMError("file", "not a preset");
      if (foreign(f.firmware)) throw new PMError("file", `a preset of ${f.firmware}`);
      const [ro] = f.objects;
      if (!ro || (ro.id !== 6 && ro.id !== 7)) throw new PMError("file", "record");
      const rec = bytesOf(ro, X.UP.REC), p = X.presetOf(rec);
      if (!p) throw new PMError("file", "empty record");
      return { ...f, name: p.name, rec, engine: rec[2] };
    }
    if (!f || !["jiant-b1t3", "jiant-byte-project", "jiant-project"].includes(f.format) || f.version !== 1) throw new PMError("file", "not a project");
    if (foreign(f.firmware)) throw new PMError("file", `a project of ${f.firmware}`);
    let sections = null, index = null, from = 0;
    if (f.backup) {                                    // (a .b1t3: Studio's, or this panel's)
      let a;
      try { a = X.readBackup(f.backup); } catch (e) { throw new PMError("file", e.message); }
      const by = new Map(a.objects.map((o) => [o.id, o.bytes])), idx = by.get(10);
      if (!idx || !idx.length) throw new PMError("file", "no song index");
      from = Number.isInteger(f.web?.pm?.project) ? f.web.pm.project : idx[5];
      if (!(from >= 0 && from < NSONG) || !by.has(SONG(from, 0))) throw new PMError("file", "project");
      sections = [0, 1, 2, 3].map((k) => by.get(SONG(from, k)) || new Uint8Array(0));
      index = idx;
    } else if (Array.isArray(f.parts) && f.parts.length) {   // (Studio's project library: the parts alone)
      sections = [0, 1, 2, 3].map((k) => { const o = f.parts.find((x) => x && x.k === k); return o && o.size ? bytesOf(o) : new Uint8Array(0); });
    } else throw new PMError("file", "no project in it");
    if (!sections.some((s) => s.length)) throw new PMError("file", "empty project");
    if (sections.some((s) => s.length > 3840)) throw new PMError("file", "too large");
    return { ...f, sections, index, from };
  },
  async importItem(side, kind, n, f, onProgress) {
    if (kind === "preset") return this.putPresets(side, [{ entry: f, to: n }], onProgress);
    const plan = f.sections.map((b, k) => [SONG(n, k), b]);
    if (f.index) {                                     // (its rows, scenes, sources and variations: project n's here)
      const m = await X.list(side), cur = await X.getObject(side, m.byId.get(10));
      plan.push([10, X.mergeIndex(cur, n, f.index, f.from)]);
    }
    return X.writeObjects(side, plan, onProgress);
  },

  // ------------------------------------------------------------------ banks
  async presets(side, slots) {
    const P = await presetObjects(side), names = await engines(side);
    return slots.map((k) => presetEntry(P, k, names)).filter(Boolean);
  },
  async putPresets(side, list, onProgress) {
    if (!list.length) return { written: [], verified: [] };
    const P = await presetObjects(side);
    const items = list.map(({ entry, to }) => {
      const e = entry.rec ? entry : this.readFile("preset", { format: "jiant-preset", version: 1, ...entry });
      if (!(to >= 0 && to < NPRESET)) throw new PMError("refused", `slot ${to + 1}`);
      return { rec: e.rec, to };
    });
    return X.writeObjects(side, putEntries(P, items), onProgress);
  },

  // ------------------------------------------------------------------ between two sides (the emulator and a BYTE)
  async check(src, dst, kind) {
    const hw = src.kind === "fm1" ? src : dst, emu = src.kind === "fm1" ? dst : src;
    await engines(hw);
    const i = info.get(hw);
    const fl = await X.list(hw), el = await X.list(emu);
    return X.compat(i, fl, el, dst === hw ? "to" : "from", kind);
  },
  async send(src, dst, kind, from, to, onProgress) {
    const e = await this.check(src, dst, kind);
    if (e) throw e;
    if (kind === "project") return X.transfer(src, dst, { what: "project", from, to }, onProgress);
    const [entry] = await this.presets(src, [from]);
    if (!entry) throw new PMError("empty", `preset ${from + 1}`);
    return this.putPresets(dst, [{ entry, to }], onProgress);
  },
  async sendPresets(src, dst, pairs, onProgress) {
    const e = await this.check(src, dst, "preset");
    if (e) throw e;
    const entries = await this.presets(src, pairs.map(([f]) => f)), by = new Map(entries.map((x) => [x.slot, x]));
    return this.putPresets(dst, pairs.filter(([f]) => by.has(f)).map(([f, t]) => ({ entry: by.get(f), to: t })), onProgress);
  },
};
export default byteAdapter;
