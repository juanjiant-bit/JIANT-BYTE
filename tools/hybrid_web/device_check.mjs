// SPDX-License-Identifier: GPL-3.0-only
import assert from "node:assert/strict";
import fs from "node:fs";

const { instance } = await WebAssembly.instantiate(fs.readFileSync("build/emu/felucca.wasm"), {});
const e = instance.exports;
e._initialize(); e.web_nor_erase(); e.web_master(700); e.web_boot();
function render(ms, measure = false) {
  let peak = 0, sum = 0;
  const frames = Math.round(ms * 44.1);
  for (let i = 0; i < frames; i += 128) {
    const n = Math.min(128, frames - i);
    e.web_render(n);
    if (measure) {
      const l = new Float32Array(e.memory.buffer, e.web_out_l(), n);
      const r = new Float32Array(e.memory.buffer, e.web_out_r(), n);
      for (let k = 0; k < n; ++k) {
        assert.ok(Number.isFinite(l[k]) && Number.isFinite(r[k]));
        peak = Math.max(peak, Math.abs(l[k]), Math.abs(r[k]));
        sum += l[k] * l[k] + r[k] * r[k];
      }
    }
  }
  return { peak, sum };
}
render(3500);
assert.equal(e.web_hybrid_select(99, 0), 0);
assert.equal(e.web_hybrid_select(2, 6), 0);
for (let patch = 0; patch < 6; ++patch) {
  assert.equal(e.web_hybrid_select(2, patch), 1);
  const state = e.web_hybrid_state() >>> 0;
  assert.equal(state & 255, 2);
  assert.equal((state >>> 8) & 255, 21);
  assert.equal((state >>> 16) & 255, patch);
  render(80);
  e.web_keys(1 << 7);
  const sound = render(350, true);
  e.web_keys(0); render(300);
  assert.ok(sound.peak > 0.0001, `patch ${patch} is silent (peak ${sound.peak})`);
  console.log(`HYBRID patch ${patch}: peak ${sound.peak.toFixed(5)}`);
}
console.log("Full device HYBRID emulator checks passed");
