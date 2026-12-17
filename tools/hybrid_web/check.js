// SPDX-License-Identifier: GPL-3.0-only
// Compare the WebAssembly compiler and renderer to the firmware's factory DSP.
const fs=require("fs"), crypto=require("crypto");
const create=require(process.argv[2]);
const patches=JSON.parse(fs.readFileSync(process.argv[3],"utf8"));
const expected=fs.readFileSync(process.argv[4]);
const kinds=["OSC","PM","MIX","RING","LP","HP","SAT","GAIN","Z1","SVF","NOISE","LFO","BODY"];
const shapes=["SINE","FM2","ODD","SAWSQ","FOLD","OSCRING","FMR","TRISY","DRIVE","PULSE","STEP","BITS","FORMT","WNOISE","SINTR","SATUR"];
const ports=["A","B","MOD"], q=x=>Math.round(x*65536);
(async()=>{
  const m=await create(), parts=[];
  for(const p of patches) {
    let e=m._hy_web_begin(p.nodes.length,p.out,p.wires.length);
    p.nodes.forEach((n,i)=>{e ||= m._hy_web_node(i,kinds.indexOf(n.type),shapes.indexOf(n.shape),n.macro,q(n.base),q(n.depth),n.transpose,q(n.modDepth));});
    p.wires.forEach((w,i)=>{e ||= m._hy_web_wire(i,w.src,w.dst,ports.indexOf(w.port),q(w.gain));});
    e ||= m._hy_web_compile(1,0,32768,32768,32768,32768);
    if(e)throw Error("compile "+e);
    for(let b=0;b<64;b++){
      m._hy_web_render(42852281,(b*1024)&65535,32768,32768,32768);
      const block=Buffer.alloc(128);
      for(let i=0;i<32;i++)block.writeInt32LE(m._hy_web_sample(i),i*4);
      parts.push(block);
    }
  }
  const actual=Buffer.concat(parts);
  if(!actual.equals(expected))throw Error("WASM differs from firmware reference");
  console.log("HYBRID WASM matches firmware reference:",crypto.createHash("sha256").update(actual).digest("hex"));
})().catch(e=>{console.error(e);process.exitCode=1;});
