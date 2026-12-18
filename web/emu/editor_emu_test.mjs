// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Juan Ignacio Antonucci (Juan Jiant)
// The web editor (web/editor.html: its protocol section, PROTO-BEGIN .. PROTO-END) against the firmware itself: the
// emulator (felucca.wasm with editor-api.h, firmware/src/editor.c) behind a Web MIDI port pair, as the FM-1 is over USB.
//   node web/emu/editor_emu_test.mjs build/emu/felucca.wasm
// Checks what the editor reads and writes on the current firmware: INFO (the port found, the layout and the engine names
// its generated tables are for, JIANT Studio's special ids), every parameter's DESC, NAMES, DUMP, PRESET, SET / GET,
// the device's own EDIT pages of each engine and FX's (BYTE_EDIT_PAGES, BYTE_FX_PAGES: each id named by DESC as the
// device's page shows it, written and read back; a special id through TRACK_PARAM), the steps (STEP_SET / STEP_GET),
// TRACK, WATCH and a knob turned on the device pushed back (CHANGED).
import fs from "node:fs";
import vm from "node:vm";

const wasmPath = process.argv[2] || "build/emu/felucca.wasm";
const html = fs.readFileSync(new URL("../editor.html", import.meta.url), "utf8");
const proto = html.slice(html.indexOf("/*PROTO-BEGIN*/"), html.indexOf("/*PROTO-END*/"));
const E = vm.runInNewContext(proto + `
;({ parse, req, CMD, openEditorMidi, startWatch, BYTE_LAYOUT, BYTE_ENG_NAMES, BYTE_ENG_ORDER, BYTE_EDIT_PAGES, BYTE_FX_PAGES })`,
{ setTimeout, clearTimeout, setInterval, clearInterval, console });

let fails = 0;
const check = (what, ok) => { console.log(`editor-emu: ${what.padEnd(86)} ${ok ? "ok" : "FAIL"}`); if (!ok) fails++; };

/* the FM-1: the firmware booted, its clock run in steps of 10 ms; its replies and pushes to the input port's listener */
const { instance } = await WebAssembly.instantiate(fs.readFileSync(wasmPath), {});
const ex = instance.exports;
ex._initialize();
ex.web_nor_erase();
ex.web_boot();
const run = (ms) => { for (let n = Math.round(ms * 44.1); n > 0; n -= 128) ex.web_render(Math.min(128, n)); };
run(3500);
const input = { id: "in", name: "JIANT BYTE", type: "input", state: "connected", onmidimessage: null, open: async () => {}, close: async () => {} };
const drain = () => {
  for (let n; (n = ex.web_sysex_out());) {
    const m = new Uint8Array(ex.memory.buffer, ex.web_sysex_msg(), n).slice();
    setTimeout(() => input.onmidimessage && input.onmidimessage({ data: m }), 0);
  }
};
const output = { id: "out", name: "JIANT BYTE", type: "output", state: "connected", open: async () => {}, close: async () => {},
  send: (d) => { new Uint8Array(ex.memory.buffer, ex.web_sysex_buf(), d.length).set(d); ex.web_sysex(d.length); drain(); } };
const clock = setInterval(() => { run(10); ex.web_editor_poll(); drain(); }, 10);
const access = { inputs: new Map([["in", input]]), outputs: new Map([["out", output]]) };

const pushes = [];
const { link, info } = await E.openEditorMidi(access, { onPush: (f) => pushes.push(f) });
const rq = (r, o) => link.request(r, o);
check(`INFO: ${info.version}, found on the port as the editor finds it`, /^JIANT BYTE /.test(info.version));
check("INFO: the layout and engine numbers the editor's generated tables are for (BYTE_LAYOUT, BYTE_ENG_NAMES)",
      info.pcount === E.BYTE_LAYOUT.pcount && info.pe0 === E.BYTE_LAYOUT.pe0 && info.gcount === E.BYTE_LAYOUT.gcount &&
      info.nengines === E.BYTE_LAYOUT.nengines && info.engines.join() === E.BYTE_ENG_NAMES.join());
check("INFO: JIANT Studio's tag 44 with the special ids (bit 4), six tracks, 64 steps",
      (info.studio & 16) === 16 && info.ntrk === 6 && info.nstep === 64);

let named = 0;
for (let i = 0; i < info.pcount; i++) if (E.parse[E.CMD.DESC](await rq(E.req.desc(0, i))).label) named++;
for (let i = 0; i < info.gcount; i++) if (E.parse[E.CMD.DESC](await rq(E.req.desc(1, i))).label) named++;
check(`DESC: all ${info.pcount} track and ${info.gcount} global parameters named`, named === info.pcount + info.gcount);

/* an id of a generated page: its DESC (scope 2: a special id) and its value (TRACK_PARAM for a special one) */
const descOf = async (s, id) => E.parse[E.CMD.DESC](await rq(id >= 128 ? E.req.desc(2, id - 128) : E.req.desc(s, id)));
const visible = (d) => d && d.label && d.label !== "-" && d.max > d.min;
const write = async (s, id, v) => (id >= 128 ? E.parse[E.CMD.TRACK_PARAM](await rq(E.req.trackParam(64, id - 128, v))).value
  : E.parse[E.CMD.SET](await rq(E.req.set(s, id, v))).value);
const read = async (s, id) => (id >= 128 ? E.parse[E.CMD.TRACK_PARAM](await rq(E.req.trackParam(64, id - 128))).value
  : E.parse[E.CMD.GET](await rq(E.req.get(s, id))).value);

/* each engine: its factory sounds (NAMES), loaded (PRESET), its pages' parameters as the device shows them */
const LABELS = { 17: { BODY: "MATERIAL,DECAY,BRIGHT,STIFF", STRIKE: "SOURCE,FORMULA,GRAIN,LENGTH", TOUCH: "PLACE,SPREAD,BITE,VAR" },
  13: { UNISON: "VOICES,WIDTH,BLEND,DETUNE" }, 18: { GROOVE: "DENSITY,SWING,COMPLEX,RANGE" } };
for (const e of E.BYTE_ENG_ORDER) {
  const name = info.engines[e];
  const names = E.parse[E.CMD.NAMES](await rq(E.req.names(e))).names;
  const p = E.parse[E.CMD.PRESET](await rq(E.req.preset(e, names.length - 1)));
  const dump = E.parse[E.CMD.DUMP](await rq(E.req.dump()), info);
  check(`${name}: ${names.length} presets, the last loaded (PRESET, DUMP)`, names.length > 0 && p.engine === e &&
        p.preset === names.length - 1 && dump.engine === e && dump.preset === names.length - 1);
  await rq(E.req.preset(e, 0));
  const pages = E.BYTE_EDIT_PAGES[e] || [];
  let ids = 0, bad = [], rt = [];
  for (const [, title, s, a] of pages) {
    const labels = [];
    for (const id of a) {
      if (id < 0) continue;
      const d = await descOf(s, id);
      labels.push(d.label);
      ids++;
      if (!visible(d)) { bad.push(`${title}:${id}`); continue; }
      const was = await read(s, id), v = was === d.max ? d.min : Math.min(d.max, was + 1);
      if (await write(s, id, v) !== v || await read(s, id) !== v) rt.push(`${title}:${d.label}`);
      await write(s, id, was);
    }
    const want = LABELS[e] && LABELS[e][title];
    if (want) check(`${name}: ${title} is ${want} on the device (DESC of the page's ids)`, labels.join() === want);
  }
  if (ids) check(`${name}: its ${pages.length} pages' ${ids} values named, each written and read back`, !bad.length && !rt.length);
  else check(`${name}: no page of its own the protocol reaches (the editor keeps EDIT 1 / EDIT 2)`, name === "DRUM-W");
  if (bad.length || rt.length) console.log("   ", bad.join(" "), rt.join(" "));
}

/* FX's pages: the track's and the global ones, OTT GATE TAPE EQ among them */
{
  let bad = [], specials = 0;
  for (const [, title, s, a] of E.BYTE_FX_PAGES)
    for (const id of a) {
      if (id < 0) continue;
      const d = await descOf(s, id);
      if (!visible(d)) bad.push(`${title}:${id}`);
      if (id >= 128) specials++;
    }
  check(`FX: ${E.BYTE_FX_PAGES.length} pages named (${specials} special ids: OTT, GATE, CHORUS MIX, TAPE, EQ, NOISE)`,
        !bad.length && specials >= 12 && E.BYTE_FX_PAGES.some((p) => p[1] === "OTT") && E.BYTE_FX_PAGES.some((p) => p[1] === "EQ"));
  const t2 = E.parse[E.CMD.TRACK_PARAM](await rq(E.req.trackParam(65, 0x50, 70)));
  const t1 = E.parse[E.CMD.TRACK_PARAM](await rq(E.req.trackParam(64, 0x50)));
  check(`FX > OTT: T2's DEPTH 70 through TRACK_PARAM 65, T1's untouched (${t2.value}, ${t1.value})`, t2.value === 70 && t1.value === 0);
}

/* the steps and the tracks */
{
  const st = { n: 3, notes: [60, 64, 67, 0], time: 0, flags: 1, vel: 100, hit: 0, acc: 0, chance: 75, ratchet: 2 };
  const w = E.parse[E.CMD.STEP_SET](await rq(E.req.stepSet(5, st)));
  const r = E.parse[E.CMD.STEP_GET](await rq(E.req.stepGet(5, !!info.laneModes)));
  check("SEQ: a step written (C4 E4 G4, accent, chance 75, ratchet 2) and read back", [w, r].every((x) => x.n === 3 &&
        x.notes.slice(0, 3).join() === "60,64,67" && x.time === 0 && (x.flags & 1) && x.vel === 100 && x.chance === 75 && x.ratchet === 2));
  const sel = E.parse[E.CMD.TRACK](await rq(E.req.track(2))).sel;
  const other = E.parse[E.CMD.STEP_GET](await rq(E.req.stepGet(5)));
  await rq(E.req.track(0));
  check("TRACK: T3 selected, its own step 5 (not T1's)", sel === 2 && !(other.n === 3 && other.chance === 75));
}

/* live: WATCH, then KNOB 1 turned on the device's EDIT page: the editor hears it (CHANGED) */
{
  const on = await E.startWatch(rq);
  pushes.length = 0;
  ex.web_buttons(1 << 4); run(60); ex.web_buttons(0); run(60);
  for (let k = 0; k < 4; k++) { ex.web_enc(3, 1); run(40); }
  await new Promise((r) => setTimeout(r, 300));
  const ch = pushes.filter((f) => f.cmd === E.CMD.CHANGED).map((f) => E.parse[E.CMD.CHANGED](f.a));
  check(`WATCH ${on}: a knob turned on the device comes back as CHANGED (${ch.length})`, on === 3 && ch.length > 0);
}

/* (v1.3b5, protocol 1.7) the user wavetables through the firmware's own editor_wt.c and wt_store.c, with Studio's
 * converter's helpers (fm1backup.js wtList / wtWrite / wtRead / wtOp) and a .jwt the converter makes (wt-core.js) */
{
  const BK = await import("../fm1backup.js"), C = await import("../wavetables/wt-core.js");
  const frames = Array.from({ length: 32 }, (_, j) => Float64Array.from({ length: 128 }, (_, i) => 0.7 * Math.sin(2 * Math.PI * i / 128 * (1 + j / 16))));
  const e = C.encodeTable(frames, C.ENCODE_SMOOTH);
  const jwt = C.makeJwt({ name: "EMU VOWEL", frames: 32, enc: e.enc, flags: e.flags, codes: e.codes, gains: e.gains, dw: C.drumRows(frames) });
  const l0 = await BK.wtList(rq);
  check("WT_LIST: 6 slots (v1.4b3, as JIANT FM), 6 free sectors, all empty", l0.nslot === 6 && l0.nsec === 6 && l0.free === 6 &&
        l0.slots.length === 6 && l0.slots.every((s) => !s.state));
  const id = await BK.wtWrite(rq, 2, jwt);
  const l1 = await BK.wtList(rq);
  check("WT_BEGIN / DATA / END: a converter's table into U3, its id its CRC", id === C.parseJwt(jwt).crc && l1.slots[2].state === 1 &&
        l1.slots[2].name === "EMU VOWEL" && l1.slots[2].frames === 32 && l1.free === 5);
  const back = await BK.wtRead(rq, 2);
  check("WT_GET: the 4,352-byte record rebuilt byte for byte (header from the directory, codes from their sector)",
        back.length === 4352 && back.every((v, i) => v === jwt[i]));
  await BK.wtOp(rq, "rename", 2, "AH OH");
  await BK.wtOp(rq, "move", 2, 5);
  const l2 = await BK.wtList(rq);
  check("WT_OP: RENAME then MOVE U3 -> U6 (its id kept)", !l2.slots[2].state && l2.slots[5].name === "AH OH" && l2.slots[5].id === id);
  let rc7 = 0, rc8 = 0;
  try { await BK.wtOp(rq, "move", 5, 6); } catch (err) { rc7 = err.rc || -1; }
  try { await BK.wtWrite(rq, 7, jwt); } catch (err) { rc8 = err.rc || -1; }
  check("U7 / U8 (v1.4b3): a MOVE there and a send refused (rc 1), U6 as it was", rc7 === 1 && rc8 === 1 &&
        (await BK.wtList(rq)).slots[5].id === id);
  const bad = jwt.slice(); bad[300] ^= 1;
  let rc2 = 0;
  try { await BK.wtWrite(rq, 0, bad); } catch (err) { rc2 = err.rc || -1; }
  const nor = new Uint8Array(ex.memory.buffer, ex.web_nor(), ex.web_nor_size());
  check("a record that fails its CRC is not sent; the emulator's flash holds the table at 0xD2000.. / 0xDA000 (0xD0000 .. 0xD1FFF: seg2's)",
        rc2 === -1 && nor.subarray(0xD2000, 0xD8000).some((v) => v !== 0xff) && nor.subarray(0xDA000, 0xDC000).some((v) => v !== 0xff) &&
        nor.subarray(0xD0000, 0xD2000).every((v) => v === 0xff));
  await BK.wtOp(rq, "delete", 5);
  check("WT_OP DELETE: empty again", (await BK.wtList(rq)).slots.every((s) => !s.state));
}

clearInterval(clock);
link.close();
console.log(fails ? `editor-emu: ${fails} FAILED` : "editor-emu: all ok");
process.exit(fails ? 1 : 0);
