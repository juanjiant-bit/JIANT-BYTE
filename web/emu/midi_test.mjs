// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Juan Ignacio Antonucci (Juan Jiant)
// (the song's MIDI, after JIANT FM's) The offline render's MIDI (web/emu/stems.js with notes-api.h) in Node:
//   node web/emu/midi_test.mjs build/emu/felucca.wasm
// A device makes a piece ((v1.4.2) web_alien_write: ALIEN WRITE's SONG, a song with rows; was web_gen), its objects come
// out as a backup holds them, and the song is rendered once (the MIX only) with its notes. Checks: every track's notes on
// its channel, each note-on with its note-off, every note-on on a sequencer step at the song's tempo (within one I2S
// half; swing's late odd steps, a ratchet's half step), some part playing in each of the rows' bars, the first note
// where the music starts, each part's first note where its stem sounds; the sound
// the same with and without the notes kept; the same notes twice; the MIDI files (SONG.mid type 1, a tempo track then
// one per track; T<k>.mid type 0) parsed back to the same notes at the right ticks; the ZIP's entries; held notes ended
// at the end, struck-again notes, stray note-offs.
import fs from "fs";
import { renderStems, renderPass, deviceFromBackup, pairNotes, unzipStore, PPQ } from "./stems.js";

const bytes = fs.readFileSync(process.argv[2] || "build/emu/felucca.wasm");
let fails = 0;
const check = (what, ok) => { console.log(`midi: ${what.padEnd(100)} ${ok ? "ok" : "FAIL"}`); if (!ok) fails++; };

/* ------------------------------------------------------------------ pairNotes on made-up notes */
{
  const on = (t, n, v = 100, k = 1) => ({ t, track: k, data: [0x90 | (k - 1), n, v] }), off = (t, n, k = 1) => ({ t, track: k, data: [0x80 | (k - 1), n, 0] });
  const p = pairNotes([on(10, 60), off(5, 61), on(20, 60), off(30, 60), on(40, 62, 90, 3), on(150, 64)], 100);
  const s = p.map((e) => `${e.t}:${e.data[0].toString(16)}:${e.data[1]}`).join(" ");
  check(`pairNotes: struck again ends first, stray off dropped, held to the end, none from the end (${s})`,
        s === "10:90:60 20:80:60 20:90:60 30:80:60 40:92:62 100:82:62");
}

/* ------------------------------------------------------------------ the piece */
async function pieceBackup() {
  const { instance } = await WebAssembly.instantiate(bytes, {});
  const ex = instance.exports, mem = ex.memory;
  ex._initialize(); ex.web_nor_erase(); ex.web_master(1023); ex.web_seed(77); ex.web_boot();
  ex.web_render(4096);
  ex.web_test_alien(); for (let k = 0; k < 400; k++) ex.web_render(128);
  ex.web_alien_write(0, 0, 5);                         // (v1.4.2) ALIEN WRITE: a song with rows
  for (let k = 0; k < 20; k++) ex.web_render(1024);
  const objects = [];
  for (const id of [10, 40, 41, 42, 43, 0]) {
    const n = ex.web_bk_len(id);
    if (n) objects.push({ id, bytes: new Uint8Array(mem.buffer, ex.web_bk_buf(), n).slice() });
  }
  return { objects, notes: !!ex.web_notes };
}
const bk = await pieceBackup();
check("this build keeps the notes (notes-api.h: web_notes, web_ring_lag)", bk.notes);
if (!bk.notes) { console.log("MIDI TESTS FAILED"); process.exit(1); }

const opts = { mode: "song", song: 0, tail: 1, stems: [] };
const t0 = Date.now(), out = await renderStems(bytes, bk, opts), dt = (Date.now() - t0) / 1000;
const n = Math.round(out.seconds * out.rate), midi = out.midi, beat = out.tempo[0]?.beat, bpm = out.tempo[0]?.bpm;
const ons = midi.filter((e) => (e.data[0] & 0xF0) === 0x90), offs = midi.filter((e) => (e.data[0] & 0xF0) === 0x80);
const per = [1, 2, 3, 4, 5, 6].map((k) => ons.filter((e) => e.track === k).length);
check(`song 1: ${(n / out.rate).toFixed(1)} s in ${dt.toFixed(1)} s, ${ons.length} note-ons, per track ${per.join(" / ")}, ` +
      `${bpm} BPM (${out.tempo.length} tempo)`, ons.length > 50 && per.filter(Boolean).length >= 3 && beat === 60 * 44100 / bpm && out.rate === 44100);
check("every event on its track's channel (1..6), inside the render, in time order",
      midi.every((e, i) => (e.data[0] & 15) === e.track - 1 && e.track >= 1 && e.track <= 6 && e.t >= 0 && e.t <= n && (!i || e.t >= midi[i - 1].t)));
{
  let ok = ons.length === offs.length;
  const open = new Map();
  for (const e of midi) {
    const key = e.track * 128 + e.data[1], on = (e.data[0] & 0xF0) === 0x90;
    if (on) { ok &&= !open.has(key) && e.data[2] > 0; open.set(key, e.t); } else { ok &&= open.has(key) && e.t >= open.get(key); open.delete(key); }
  }
  check(`each note-on with its note-off (${ons.length} pairs), none left sounding`, ok && open.size === 0);
}
{ /* (v1.4.2) the steps: ALIEN WRITE writes its notes on the steps (no MICRO), so every note-on is on one, from the first
     note at the song's tempo, within one I2S half: an eighth note (an even step, which swing does not move), an odd step
     (swing: up to 100 / 250 of a step late, seq_fit.c; one delay a track), or a ratchet's second hit (eng_alien.c's
     glitch, alien_write.c glane_rat x2: the same note again half its step after one on a step). Was: half of them on the
     eighths and the first track in 3/4 of the bars (GEN's kick); ALIEN's rows mute the roles the radio's arrangement has
     out (al_layers: the intro's chords alone, the drop's chords out by DENSITY), so: some part in every bar */
  const first = ons[0].t, g = beat / 4, tol = 128, kind = { eighth: 0, odd: 0, ratchet: 0, off: 0 }, swung = new Map(), onStep = new Set();
  const offs8 = (e) => { const x = e.t - first, k = Math.round(x / (2 * g)); return { k, d: x - k * 2 * g }; };
  for (const e of ons) {
    const { d } = offs8(e), x = e.t - first - Math.floor((e.t - first + tol) / (2 * g)) * 2 * g;
    if (Math.abs(d) <= tol) { kind.eighth++; onStep.add(e); continue; }
    if (x >= g - tol && x <= g * 1.4 + tol) {            /* an odd step, swung or straight */
      kind.odd++; onStep.add(e);
      const w = swung.get(e.track) || []; w.push(x - g); swung.set(e.track, w); continue;
    }
    const prev = ons.find((o) => o.track === e.track && o.data[1] === e.data[1] && onStep.has(o) && e.t - o.t >= 0.3 * g - tol && e.t - o.t <= 0.7 * g + tol);
    if (prev) kind.ratchet++; else { kind.off++; if (kind.off <= 3) console.log(`midi:   off the steps: T${e.track} note ${e.data[1]} at ${e.t} (${(e.t - first) / g} steps)`); }
  }
  const spread = [...swung.values()].map((w) => Math.max(...w) - Math.min(...w)), swingOk = spread.every((v) => v <= 2 * tol);
  const songBars = Math.round((n - out.rate) / (4 * beat)), bars = new Set(ons.map((e) => Math.floor((e.t - first + tol) / (4 * beat))));
  { /* (v1.4.3) a bar some part sounds in: a note struck there or held into it (ALIEN's long pads: struck every two bars) */
    const held = new Map();
    for (const e of midi) {
      const key = e.track * 128 + e.data[1];
      if ((e.data[0] & 0xF0) === 0x90) held.set(key, e.t);
      else if (held.has(key)) {
        for (let b = Math.floor((held.get(key) - first + tol) / (4 * beat)); b * 4 * beat + first < e.t - tol; b++) bars.add(b);
        held.delete(key);
      }
    }
  }
  check(`the note-ons on the steps: ${ons.length - kind.off} of ${ons.length} (eighths ${kind.eighth}, odd steps ${kind.odd}, ` +
        `ratchets ${kind.ratchet}) within ${tol} samples, one swing a track; some part sounds in ${bars.size} of ${songBars} bars`,
        kind.off === 0 && swingOk && kind.eighth >= ons.length / 4 && bars.size === songBars);
  const mix = unzipStore(out.zip).find((f) => f.name === "MIX.wav").data, dv = new DataView(mix.buffer, mix.byteOffset);
  let audible = -1;
  for (let i = 0; i < (mix.length - 44) / 4 && audible < 0; i++) if (Math.abs(dv.getInt16(44 + 4 * i, true)) > 4) audible = i;   // (v1.4.3:
  // -78 dBFS, was -54: ALIEN WRITE's SOUND ALIEN pads (MORPH PAD, HIVE) start with an attack of a few ms; the note on time)
  check(`the first note-on (${first}) where the music starts (${audible}), within 128 samples`, audible >= 0 && Math.abs(audible - first) <= 128);
}
{ /* (BYTE) each part alone: its first note-on where its stem starts to sound (the stem of a fresh device, the others
     left out: fx.c mix_skip), within one I2S half */
  const rows = [];
  let ok = true;
  for (let k = 1; k <= 6; k++) {
    const mine = ons.filter((e) => e.track === k);
    if (!mine.length) continue;
    const p = renderPass(await deviceFromBackup(bytes, bk), 63 & ~(1 << (k - 1)), { ...opts, maxFrames: mine[0].t + 4 * 44100 });
    let audible = -1;
    for (let i = 0; i < p.l.length && audible < 0; i++) if (Math.abs(p.l[i]) > 4 / 32768 || Math.abs(p.r[i]) > 4 / 32768) audible = i;
    rows.push(`T${k} ${mine[0].t}/${audible}`);
    ok &&= audible >= 0 && Math.abs(audible - mine[0].t) <= 128;
  }
  check(`each part's first note-on where its stem sounds, within 128 samples (note/sound: ${rows.join(", ")})`, ok && rows.length >= 3);
}
{ /* the notes do not change the sound; the same notes again */
  const a = renderPass(await deviceFromBackup(bytes, bk), 0, { ...opts, capture: true });
  const b = renderPass(await deviceFromBackup(bytes, bk), 0, { ...opts, capture: false });
  let same = a.l.length === b.l.length && !b.midi;
  for (let i = 0; same && i < a.l.length; i++) same = a.l[i] === b.l[i] && a.r[i] === b.r[i];
  check("the sound with the notes kept is the sound without them, sample for sample", same);
  const again = pairNotes(a.midi, a.l.length);
  check("the same notes again from a fresh device", JSON.stringify(again) === JSON.stringify(midi));
}

/* ------------------------------------------------------------------ the files */
function readSMF(u8) {
  const dv = new DataView(u8.buffer, u8.byteOffset, u8.byteLength), tag = (o) => String.fromCharCode(...u8.subarray(o, o + 4));
  if (tag(0) !== "MThd" || dv.getUint32(4) !== 6) throw new Error("no MThd");
  const f = { format: dv.getUint16(8), ntrk: dv.getUint16(10), ppq: dv.getUint16(12), tracks: [] };
  let o = 14;
  for (let k = 0; k < f.ntrk; k++) {
    if (tag(o) !== "MTrk") throw new Error("no MTrk " + k);
    const len = dv.getUint32(o + 4), end = o + 8 + len, evs = [];
    let p = o + 8, tick = 0, ended = false;
    const vlq = () => { let v = 0, b; do { b = u8[p++]; v = (v << 7) | (b & 127); } while (b & 128); return v; };
    while (p < end) {
      tick += vlq();
      const st = u8[p++];
      if (st === 0xFF) { const type = u8[p++], l = vlq(); evs.push({ tick, meta: type, data: [...u8.subarray(p, p + l)] }); p += l; if (type === 0x2F) ended = true; }
      else if ((st & 0xF0) === 0x80 || (st & 0xF0) === 0x90) { evs.push({ tick, st, note: u8[p], vel: u8[p + 1] }); p += 2; }
      else throw new Error(`event ${st.toString(16)} in track ${k}`);
    }
    if (p !== end || !ended) throw new Error("track " + k + " not ended where its length says");
    f.tracks.push(evs);
    o = end;
  }
  if (o !== u8.length) throw new Error("bytes after the last track");
  return f;
}
const files = unzipStore(out.zip), names = files.map((f) => f.name);
const want = [1, 2, 3, 4, 5, 6].filter((k) => per[k - 1]).map((k) => `T${k}.mid`);
check(`the ZIP: MIX.wav, SONG.mid, ${want.join(" ")}, no part WAVs (stems: [])`,
      names.includes("MIX.wav") && names.includes("SONG.mid") && want.every((x) => names.includes(x)) && !names.some((x) => /^T\d\.wav$/.test(x)) &&
      names.filter((x) => x.endsWith(".mid")).length === want.length + 1);
try {
  const song = readSMF(files.find((f) => f.name === "SONG.mid").data), us = Math.round(beat * 1e6 / out.rate);
  const tempo = song.tracks[0].find((e) => e.meta === 0x51), usIn = tempo && (tempo.data[0] << 16 | tempo.data[1] << 8 | tempo.data[2]);
  check(`SONG.mid: type 1, PPQ ${PPQ}, ${song.ntrk} tracks (tempo + T1..T${song.ntrk - 1}), tempo ${usIn} us a beat (${(60e6 / usIn).toFixed(2)} BPM)`,
        song.format === 1 && song.ppq === PPQ && song.ntrk >= 5 && usIn === us && song.tracks[0].every((e) => e.meta));
  let same = true, tickOk = true;
  for (let k = 1; k < song.ntrk; k++) {
    const mine = midi.filter((e) => e.track === k), theirs = song.tracks[k].filter((e) => e.st !== undefined);
    same &&= mine.length === theirs.length;
    for (let i = 0; same && i < mine.length; i++) {
      same &&= theirs[i].st === mine[i].data[0] && theirs[i].note === mine[i].data[1] && theirs[i].vel === mine[i].data[2];
      tickOk &&= theirs[i].tick === Math.round(mine[i].t * PPQ / beat);   // (one tempo: ticks = samples x PPQ / beat)
    }
  }
  check("SONG.mid: each track's notes as captured, in order, at round(samples x PPQ / beat) ticks", same && tickOk);
  let tk = true;
  for (const x of want) {
    const f = readSMF(files.find((y) => y.name === x).data), k = +x[1], notes = f.tracks[0].filter((e) => e.st !== undefined);
    tk &&= f.format === 0 && f.ntrk === 1 && f.ppq === PPQ && notes.length === midi.filter((e) => e.track === k).length &&
           f.tracks[0].some((e) => e.meta === 0x51) && notes.every((e) => (e.st & 15) === k - 1);
  }
  check(`${want.join(" ")}: type 0, one track each, the tempo and that track's notes`, tk);
} catch (e) { check("the MIDI files parse: " + e.message, false); }
{ /* a loop of the live section with its stems: the parts' WAVs, MIDI too */
  const o = await renderStems(bytes, bk, { mode: "loop", bars: 2, tail: 0.5 });
  const nm = unzipStore(o.zip).map((f) => f.name);
  check(`loop: the parts' WAVs, MIX.wav and the MIDI (${nm.join(" ")})`, nm.some((x) => /^T\d\.wav$/.test(x)) && nm.includes("SONG.mid") && o.midi.length > 0);
}
console.log(fails ? `MIDI TESTS FAILED (${fails})` : "midi: all ok");
process.exit(fails ? 1 : 0);
