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

// Exercise the actual full-device graph editor, including fan-out, summing,
// a rejected zero-delay cycle, and an accepted delayed feedback path.
const read = (p,s,i,f) => e.web_hybrid_read(p,s,i,f);
function factory(p) {
  return {
    out:read(p,0,0,1),
    nodes:Array.from({length:read(p,0,0,0)},(_,i)=>({
      ref:read(p,1,i,0), macro:read(p,1,i,3), base:read(p,1,i,4),
      depth:read(p,1,i,5), transpose:read(p,1,i,6), modDepth:read(p,1,i,7)
    })),
    wires:Array.from({length:read(p,0,0,2)},(_,i)=>({
      src:read(p,2,i,0),dst:read(p,2,i,1),port:read(p,2,i,2),gain:read(p,2,i,3)
    }))
  };
}
function write(p,g) {
  let err=e.web_hybrid_begin(g.nodes.length,g.out,g.wires.length);
  for(let i=0;!err&&i<g.nodes.length;i++){
    const n=g.nodes[i];err=e.web_hybrid_node(i,n.ref,n.base,n.depth,n.transpose,n.modDepth,n.macro);
  }
  for(let i=0;!err&&i<g.wires.length;i++){
    const w=g.wires[i];err=e.web_hybrid_wire(i,w.src,w.dst,w.port,w.gain);
  }
  return err || e.web_hybrid_commit(p);
}
const g=factory(0), rev=read(0,0,0,3);
assert.equal(write(0,{...g,wires:[...g.wires,{src:4,dst:2,port:0,gain:1000}]}),4);
assert.equal(read(0,0,0,3),rev);
const z=g.nodes.length;
const feedback={...g,nodes:[...g.nodes,{ref:3*12+1,macro:-1,base:32768,depth:0,transpose:0,modDepth:0}],
  wires:[...g.wires,{src:4,dst:z,port:0,gain:65536},{src:z,dst:2,port:0,gain:8192}]};
assert.equal(write(0,feedback),0);
assert.equal(read(0,0,0,0),g.nodes.length+1);
assert.equal(read(0,0,0,2),g.wires.length+2);
assert.equal(e.web_hybrid_select(2,0),1);
render(80);e.web_keys(1<<7);
assert.ok(render(300,true).peak>0.0001,"edited feedback graph is silent");
e.web_keys(0);render(300);
assert.equal(e.web_hybrid_reset(0),1);
assert.equal(read(0,0,0,0),g.nodes.length);
console.log("Full device routing matrix, cycle validation, feedback and reset passed");

// The browser-only probe must observe actual samples from the requested part and node.
assert.equal(e.web_hybrid_select(2,0),1);
e.web_hybrid_tap(2,0,0);
render(80);e.web_keys(1<<7);render(250);
assert.ok(e.web_hybrid_tap_seq()>0,"selected module was not observed");
const tap=new Int32Array(e.memory.buffer,e.web_hybrid_tap_samples(),e.web_hybrid_tap_size());
assert.ok(tap.some(x=>x!==0),"selected oscillator has no samples");
e.web_keys(0);render(300);
e.web_hybrid_tap(99,0,0);
assert.equal(e.web_hybrid_tap_seq(),0);
console.log("Selected module signal tap passed");
