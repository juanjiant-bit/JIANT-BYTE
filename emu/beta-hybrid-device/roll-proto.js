// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Juan Ignacio Antonucci (Juan Jiant)
// (piano roll) The project's sequencers through the editor protocol (web/EDITOR_PROTOCOL.md), for roll-ui.js: any side
// that answers it (the emulator's edport; a BYTE over Web MIDI). No DOM: node tests (roll_test.mjs).
//   TRACK 27         the parts: their engines, the selection
//   TRACK_DUMP 29    a part's parameters (its LEN, P_SLEN)
//   TRACK_STEP 30    a step whole (flag 2, INFO 44 01 bit 1): notes, time, accent / slide, velocity, the drum grid's hits,
//                    chance, ratchet, the lane modes, MICRO, LEN, DIV, EVERY, the components; written back the same (43 bytes)
//   SONG 33          the open project's rows (op 0); PLAY / STOP of the song (2, 3)
//   PROJECT 9        its parts A..D: which are stored (op 2), one loaded (op 0) to be edited, saved back (op 1)
export const P_SLEN = 29;                              // (core.h: the step sequencer's LEN, a common parameter)
export const LANES = ["KICK", "SNARE", "CLAP", "HAT CL", "HAT OP", "TOM", "RIM", "BELL"];
export const LANE_NOTE = [36, 38, 39, 42, 46, 45, 37, 56];
export const ENG_DRUM = 10;
export const TIME = ["NOTE", "TIE", "REST"];
export const NAMES = ["C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"];
export const noteName = (n) => `${NAMES[n % 12]}${Math.floor(n / 12) - 1}`;
const v14 = (v) => { const x = (v | 0) + 8192; return [x & 127, (x >> 7) & 127]; };
const r14 = (a, i) => (a[i] | a[i + 1] << 7) - 8192;

/* a TRACK_STEP reply (from its track byte) as a step */
export function parseStep(a) {
  if (!a || a.length < 13) throw new Error("TRACK_STEP: short reply");
  const n = Math.min(4, a[2]), hi = a[12] ?? 0;
  const s = { track: a[0], index: a[1], notes: a.slice(3, 3 + n), raw: a.slice(3, 7), time: a[7], flags: a[8], vel: a[9],
    hit: (a[10] ?? 0) | (hi & 1) << 7, acc: (a[11] ?? 0) | ((hi >> 1) & 1) << 7, chance: a[13] ?? 0, ratchet: a[14] ?? 1,
    lanes: a.length >= 23 ? a.slice(15, 23) : [0, 0, 0, 0, 0, 0, 0, 0], whole: null };
  if (a.length >= 43) {
    const w = a.slice(23, 43);
    s.whole = { micro: w[0] - 32, len: w[1], div: w[2], every: w[3], comp: [0, 1, 2, 3, 4, 5, 6, 7].map((k) => r14(w, 4 + 2 * k)) };
  }
  return s;
}
/* a step as TRACK_STEP's write (43 bytes with its whole step, 23 without) */
export function encodeStep(s) {
  const notes = s.notes.slice(0, 4), raw = [0, 1, 2, 3].map((k) => notes[k] ?? (s.raw ? s.raw[k] : 0) ?? 0);
  const out = [s.track, s.index, notes.length, ...raw.map((v) => v & 127), s.time & 3, s.flags & 3, s.vel & 127,
    s.hit & 127, s.acc & 127, (s.hit >> 7 & 1) | (s.acc >> 7 & 1) << 1, Math.max(0, Math.min(101, s.chance | 0)), Math.max(1, Math.min(4, s.ratchet | 0)),
    ...s.lanes.slice(0, 8).map((v) => v & 7)];
  if (s.whole) {
    const w = s.whole;
    out.push(Math.max(0, Math.min(63, (w.micro | 0) + 32)), Math.max(0, Math.min(15, w.len | 0)), w.div & 7, w.every & 15, ...w.comp.flatMap((v) => v14(v)));
  }
  return out;
}
export async function tracks(side) {
  const a = await side.request([27, []], { timeout: 1500, retries: 1 });
  if (!a || a.length < 2) throw new Error("TRACK: no reply");
  const out = [];
  for (let i = 0; i < a[1]; i++) { const b = 2 + i * 6; out.push({ n: i, engine: a[b], preset: a[b + 1], level: r14(a, b + 2), mute: a[b + 4], armed: a[b + 5] }); }
  return { selected: a[0], tracks: out };
}
export async function trackLen(side, t) {
  const a = await side.request([31, [t, P_SLEN]], { timeout: 1500, retries: 1 });
  return a && a[0] === t ? Math.max(1, Math.min(64, r14(a, 2))) : 16;
}
export async function readStep(side, t, i) {
  const a = await side.request([30, [t, i, 2]], { timeout: 1500, retries: 1 });
  if (!a || a[0] !== t || a[1] !== i) throw new Error(`TRACK_STEP ${t + 1}/${i + 1}: no reply`);
  return parseStep(a);
}
export async function readTrack(side, t, n = 64) {
  const steps = [];
  for (let i = 0; i < n; i++) steps.push(await readStep(side, t, i));
  return steps;
}
/* a step written: the device's step after it (a write while the song plays is refused: the step as it was) */
export async function writeStep(side, s) {
  const a = await side.request([30, encodeStep(s)], { timeout: 2000 });
  if (!a || a[0] !== s.track || a[1] !== s.index) throw new Error("TRACK_STEP write: no reply");
  return parseStep(a);
}
export async function song(side) {
  const a = await side.request([33, [0]], { timeout: 1500, retries: 1 });
  if (!a || a[0] !== 0) throw new Error("SONG: no reply");
  const count = a[2], rows = [];
  for (let i = 0; i < count; i++) rows.push({ section: a[6 + 2 * i], bars: a[7 + 2 * i] });
  return { running: !!a[3], row: a[4], left: a[5], rows };
}
export async function parts(side) {
  const used = [];
  for (let k = 0; k < 4; k++) { const a = await side.request([9, [2, k]], { timeout: 1500, retries: 1 }); used.push(!!(a && a[2])); }
  return used;
}
export async function loadPart(side, k) { const a = await side.request([9, [0, k]], { timeout: 4000 }); return !!(a && a[0] === 0); }
export async function savePart(side, k) { const a = await side.request([9, [1, k]], { timeout: 6000 }); if (!a) throw new Error("PROJECT save: no reply"); return !!a[2]; }

/* the notes a track plays as bars: [{ step, note, len (steps), vel, accent }]; a NOTE step's notes, held over the TIE
 * steps after it; a step's own LEN (n/16 of a step, its whole step) when it has one */
export function bars(steps, len) {
  const out = [];
  for (let i = 0; i < len; i++) {
    const s = steps[i];
    if (!s || s.time !== 0) continue;
    let l = 1;
    while (i + l < len && steps[i + l] && steps[i + l].time === 1) l++;
    const own = s.whole && s.whole.len && l === 1 ? s.whole.len / 16 : l;
    for (const n of s.notes) out.push({ step: i, note: n, len: own, vel: s.vel, accent: !!(s.flags & 1) });
  }
  return out;
}
