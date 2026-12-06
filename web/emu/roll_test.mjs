// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Juan Ignacio Antonucci (Juan Jiant)
// (piano roll) roll-proto.js on the firmware itself (felucca.wasm's editor protocol, as the page's edport answers it):
//   node web/emu/roll_test.mjs build/emu/felucca.wasm
// (v1.4.2) A piece ALIEN WRITE wrote (SONG) read whole (six parts, their LEN, the song's rows, the parts stored), a note added and its step read
// back byte for byte (the whole step: MICRO, LEN kept), a drum lane's hit toggled, LEN written, the part saved and loaded.
import fs from "fs";
import * as R from "./roll-proto.js";
import { edServe } from "./worklet.js";

let fails = 0;
const check = (what, ok) => { console.log(`roll: ${what.padEnd(92)} ${ok ? "ok" : "FAIL"}`); if (!ok) fails++; };
const { instance } = await WebAssembly.instantiate(fs.readFileSync(process.argv[2] || "build/emu/felucca.wasm"), {});
const ex = instance.exports;
ex._initialize(); ex.web_nor_erase(); ex.web_seed(5); ex.web_boot();
const run = (n) => { for (let k = 0; k < n; k += 128) ex.web_render(128); };
run(97020); ex.web_test_alien(); run(51200);
const aw = ex.web_alien_write(0, 0, 5); run(20480);   // (v1.4.2) ALIEN WRITE (SONG) writes the piece: GEN retired
const side = { request: async ([c, a]) => edServe(ex, [c, ...a]) };

const T = await R.tracks(side);
check(`TRACK: ${T.tracks.length} parts, engines ${T.tracks.map((t) => t.engine).join(" ")}`, T.tracks.length === 6);
const all = [];
for (let t = 0; t < 6; t++) { const n = await R.trackLen(side, t); all.push({ n, steps: await R.readTrack(side, t, 64) }); }
const notes = all.map((a) => R.bars(a.steps, a.n).length), hits = all.map((a) => a.steps.filter((s) => s.hit).length);
check(`the piece read (ALIEN WRITE ${aw}): LEN ${all.map((a) => a.n).join(" ")}; notes ${notes.join(" ")}; drum steps ${hits.join(" ")}`, aw === 0 && notes.some((n) => n > 0) && hits.some((n) => n > 0) && all.every((a) => a.steps.every((s) => s.whole)));
const song = await R.song(side), used = await R.parts(side);
check(`SONG: ${song.rows.length} rows (${song.rows.map((r) => "ABCD"[r.section] + r.bars).join(" ")}); parts stored ${used.map(Number).join("")}`, song.rows.length > 0 && used[0]);

const mel = all.findIndex((a, t) => T.tracks[t].engine !== R.ENG_DRUM && notes[t] > 0);   // (v1.4.2) a written part (T1 the radio)
const s = structuredClone(all[mel].steps[5]);
s.time = 0; s.notes = [60, 64]; s.vel = 99; s.flags = 1; s.chance = 80; s.whole.micro = -8; s.whole.len = 6;
const back = await R.writeStep(side, s), again = await R.readStep(side, mel, 5);
check(`a step written on T${mel + 1}: C4 E4, VEL 99, ACC, CHANCE 80, MICRO -8, LEN 6/16; read back the same`,
  JSON.stringify(R.encodeStep(again)) === JSON.stringify(R.encodeStep(back)) && again.notes.join() === "60,64" && again.vel === 99 &&
  again.chance === 80 && again.whole.micro === -8 && again.whole.len === 6 && (again.flags & 1));
const b = R.bars([again], 1)[0];
check(`bars(): its own LEN as the bar's length (${b && b.len})`, b && b.len === 6 / 16);

const dr = T.tracks.findIndex((t) => t.engine === R.ENG_DRUM);
if (dr >= 0) {
  const d = structuredClone(all[dr].steps[3]); const had = d.hit & 4;
  d.hit ^= 4; d.acc &= d.hit; if (d.hit) d.time = 0; if (!d.vel) d.vel = 100;
  const db = await R.writeStep(side, d);
  check(`T${dr + 1} DRUM-W: CLAP on step 4 ${had ? "off" : "on"}`, (db.hit & 4) !== had);
}
const v = 32 + 8192; await side.request([31, [mel, R.P_SLEN, v & 127, v >> 7]]);
check(`LEN of T${mel + 1} written: ${await R.trackLen(side, mel)}`, (await R.trackLen(side, mel)) === 32);
check("SAVE PART A (PROJECT 9 op 1)", await R.savePart(side, 0));
await R.loadPart(side, 1); await R.loadPart(side, 0); run(4410);
const kept = await R.readStep(side, mel, 5);
check("part B loaded, then A again: the step as saved", kept.notes.join() === "60,64" && kept.whole.micro === -8);
// the playhead (felucca_web.c web_play_state, published by worklet.js): the steps move while the transport plays
const ps = () => Array.from(new Int32Array(ex.memory.buffer, ex.web_play_state(), 10));
ex.web_play(1); run(4410); const p1 = ps(); run(22050); const p2 = ps();
ex.web_play(0); run(4410); const p3 = ps();
check(`web_play_state: playing ${p1[0]}, part ${p1[1]}, steps ${p1.slice(4).join(" ")} -> ${p2.slice(4).join(" ")}; stopped ${p3[0]}`,
  p1[0] === 1 && p2[0] === 1 && p2.slice(4).some((v, i) => v !== p1[4 + i]) && p3[0] === 0 && p1.slice(4).every((v) => v >= 0 && v < 64));
console.log(fails ? `roll: ${fails} FAILED` : "roll: all passed");
process.exit(fails ? 1 : 0);
