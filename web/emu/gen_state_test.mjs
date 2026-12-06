// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Juan Ignacio Antonucci (Juan Jiant)
// (v1.1b2) The generator's regenerations, in the browser build (web/emu/felucca_web.c):
//   node web/emu/gen_state_test.mjs build/emu/felucca.wasm
// web_gen_cmd 5: one track made again, every other track and the tempo as they were; web_gen_cmd 6: one section made
// again, the other sections byte for byte; a salt given twice (on another device: the same piece), the same result.
// (The generator's whole state, web_gen_state / web_gen_set_state, retired with GEN's RADIO, MOOD and EXPLORE.)
import fs from "fs";

const wasmPath = process.argv[2] || "build/emu/felucca.wasm";
const bytes = fs.readFileSync(wasmPath);
let fails = 0;
const check = (what, ok) => { console.log(`gen_state: ${what.padEnd(84)} ${ok ? "ok" : "FAIL"}`); if (!ok) fails++; };
const same = (a, b) => a.length === b.length && a.every((v, i) => v === b[i]);

async function device() {
  const { instance } = await WebAssembly.instantiate(bytes, {});
  const ex = instance.exports;
  ex._initialize(); ex.web_nor_erase(); ex.web_master(1023); ex.web_seed(5); ex.web_boot();
  ex.web_render(4096);
  const mem = () => ex.memory.buffer;
  const d = {
    ex,
    render(n = 10) { for (let k = 0; k < n; k++) ex.web_render(1024); },
    slot(k) { const n = ex.web_bk_len(40 + k); return n ? Array.from(new Uint8Array(mem(), ex.web_bk_buf(), n)) : []; },
    slots() { return [0, 1, 2, 3].map((k) => d.slot(k)); },
    req(cmd, args) {                                   // an editor request (editor-api.h): its reply's payload
      const f = [0xF0, 0x7D, 0x46, 0x4C, cmd, ...args, 0xF7];
      new Uint8Array(mem(), ex.web_sysex_buf(), f.length).set(f);
      ex.web_sysex(f.length);
      let out = null;
      for (let n; (n = ex.web_sysex_out());) {
        const m = Array.from(new Uint8Array(mem(), ex.web_sysex_msg(), n));
        if (m[4] === cmd && !out) out = m.slice(5, -1);
      }
      return out;
    },
    track(t) {                                         // a track as the editor reads it: its sound, then its 64 steps
      const r = [...d.req(29, [t])];
      for (let i = 0; i < 64; i++) r.push(...d.req(30, [t, i]));
      return r;
    },
    bpm() { return ex.web_user_bpm(); },
  };
  return d;
}

{ /* a SONG piece, its tracks and sections made again */
  const b = await device();
  b.ex.web_gen(6, 1234, 70, 2);                        // TECHNO, seed 1234, ENERGY 70, SONG
  b.render();
  check("the piece has its sections (A..D stored)", b.slots().filter((s) => s.length).length >= 3);
  const gi = () => Array.from(new Int32Array(b.ex.memory.buffer, b.ex.web_gen_info(), 9));
  check("web_gen_info: the genre (index 5), [0] and [3] (RADIO, MOOD: retired) 0", gi()[1] === 5 && gi()[0] === 0 && gi()[3] === 0);
  const x = await device();
  x.ex.web_gen(x.ex.web_gen_count() + 1, 77, 50, 0);   // (EXPLORE's old number)
  check("web_gen past the genres (EXPLORE's old number): RANDOM",
        new Int32Array(x.ex.memory.buffer, x.ex.web_gen_info(), 9)[1] === -2);
  x.ex.web_gen_cmd(2, -1);
  check("web_gen_cmd 2 -1 (EXPLORE's): RANDOM", new Int32Array(x.ex.memory.buffer, x.ex.web_gen_info(), 9)[1] === -2);

  /* cmd 5: track 1 made again (salt 7), the rest as it was */
  const before = [0, 1, 2, 3].map((t) => b.track(t)), bpm = b.bpm();
  b.ex.web_gen_cmd(5, 1 | 7 << 4);
  b.render();
  const after = [0, 1, 2, 3].map((t) => b.track(t));
  const info = Array.from(new Int32Array(b.ex.memory.buffer, b.ex.web_gen_info(), 9));
  check("web_gen_cmd 5 track 1: track 1 new", !same(before[1], after[1]));
  check("  tracks 0, 2, 3 as they were, the tempo too", [0, 2, 3].every((t) => same(before[t], after[t])) && b.bpm() === bpm);
  check("  web_gen_info()[8]: the salt used (7)", info[8] === 7);
  const c = await device();
  c.ex.web_gen(6, 1234, 70, 2); c.render();
  c.ex.web_gen_cmd(5, 1 | 7 << 4); c.render();
  check("  the same salt on another device: the same track", same(c.track(1), after[1]) && same(c.slot(0), b.slot(0)));
  c.ex.web_gen_cmd(5, 1); c.render();
  const n1 = Array.from(new Int32Array(c.ex.memory.buffer, c.ex.web_gen_info(), 9))[8];
  check("  salt 0: a new one each time (not 0, not 7)", n1 !== 0 && n1 !== 7);

  /* cmd 6: section C made again, A B D byte for byte */
  const s0 = b.slots(), tA = [0, 1, 2, 3].map((t) => b.track(t));
  b.ex.web_gen_cmd(6, 2 | 9 << 4);
  b.render();
  const s1 = b.slots();
  check("web_gen_cmd 6 section C: C new", s0[2].length && !same(s0[2], s1[2]));
  check("  A, B and D byte for byte, A live as it was, the tempo too",
        [0, 1, 3].every((k) => same(s0[k], s1[k])) && [0, 1, 2, 3].every((t) => same(tA[t], b.track(t))) && b.bpm() === bpm);
  b.ex.web_gen_cmd(6, 0 | 9 << 4);
  b.render();
  const s2 = b.slots();
  check("web_gen_cmd 6 section A: the whole piece again (every stored section new), the tempo kept",
        [0, 1, 2, 3].filter((k) => s1[k].length).every((k) => !same(s1[k], s2[k])) && b.bpm() === bpm);
  check("the retired state entries gone (web_gen_state, web_gen_set_state)", !b.ex.web_gen_state && !b.ex.web_gen_set_state);
}

console.log(fails ? `gen_state: ${fails} FAILED` : "gen_state: all ok");
process.exit(fails ? 1 : 0);
