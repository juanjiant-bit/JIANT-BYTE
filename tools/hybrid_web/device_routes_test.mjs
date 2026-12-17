// SPDX-License-Identifier: GPL-3.0-only
import assert from "node:assert/strict";
import fs from "node:fs";
import {allowed,validateGraph} from "./device_routes.js";
const dir="tools/hybrid_patches/";
const read=f=>JSON.parse(fs.readFileSync(dir+f,"utf8"));
const kinds="OSC PM MIX RING LP HP SAT GAIN Z1 SVF NOISE LFO BODY".split(" ");
const shapes="SINE FM2 ODD SAWSQ FOLD OSCRING FMR TRISY DRIVE PULSE STEP BITS FORMT WNOISE SINTR SATUR".split(" ");
const ports=["A","B","MOD"], Q=65536, templates=[];
const graphs=read("manifest.json").map((entry,p)=>{
  const g=read(entry.file);
  const nodes=g.nodes.map((n,i)=>{
    const t={ref:p*12+i,kind:kinds.indexOf(n.type),shape:shapes.indexOf(n.shape)};
    templates.push(t);
    return {...t,base:Math.round(n.base*Q),depth:Math.round(n.depth*Q),
      transpose:n.transpose,modDepth:Math.round(n.modDepth*Q),macro:n.macro};
  });
  return {out:g.out,nodes,wires:g.wires.map(w=>({...w,port:ports.indexOf(w.port),gain:Math.round(w.gain*Q)}))};
});
for(const [i,g] of graphs.entries())assert.equal(validateGraph(g,templates),"","factory "+i);
assert.equal(allowed(0,0),false);
assert.equal(allowed(2,1),true);
assert.equal(allowed(3,2),false);
const g=graphs[0], clone=x=>JSON.parse(JSON.stringify(x));
let bad=clone(g);bad.wires.push({...bad.wires[0]});
assert.match(validateGraph(bad,templates),/existe/);
bad=clone(g);bad.wires.push({src:4,dst:2,port:0,gain:1000});
assert.match(validateGraph(bad,templates),/Z1/);
const feedback=clone(g), z=feedback.nodes.length;
feedback.nodes.push({...graphs[3].nodes[1]});
feedback.wires.push({src:4,dst:z,port:0,gain:Q},{src:z,dst:2,port:0,gain:8192});
assert.equal(validateGraph(feedback,templates),"");
console.log("Visual routing validation passed for all factory patches and feedback");
