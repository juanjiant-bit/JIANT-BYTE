/* SPDX-License-Identifier: GPL-3.0-only */
const KINDS = HybridDSP.kinds, SHAPES = HybridDSP.shapes, PORTS = HybridDSP.ports;
const Q = 65536, fixed = x => Math.round(x * Q);
const originalValidate = HybridDSP.validate;
let playingMacros = [0.5,0.5,0.5,0.5];
function preparePatch(p, reset, check) {
  p = HybridDSP.upgrade(p);
  let err = Module._hy_web_begin(p.nodes.length, p.out, p.wires.length);
  for (let i=0; !err && i<p.nodes.length; ++i) {
    const n=p.nodes[i];
    err=Module._hy_web_node(i,KINDS.indexOf(n.type),SHAPES.indexOf(n.shape),n.macro,
      fixed(n.base),fixed(n.depth),n.transpose,fixed(n.modDepth));
  }
  for (let i=0; !err && i<p.wires.length; ++i) {
    const w=p.wires[i];
    err=Module._hy_web_wire(i,w.src,w.dst,PORTS.indexOf(w.port),fixed(w.gain));
  }
  if (!err) err=Module._hy_web_compile(reset?1:0,check?1:0,...playingMacros.map(fixed));
  if (err) throw Error(["","Tamaño inválido","Módulo inválido","Entrada inválida",
    "Ciclo sin Z1","Conexión inválida","Macro inválida","Error de compilación FVM",
    "El patch excede el presupuesto de instrucciones FVM"][err] || "Patch inválido");
}
HybridDSP.validate = p => { const order=originalValidate(p); preparePatch(p,false,true); return order; };
HybridDSP.Engine = class {
  constructor(p, sr, macros) {
    if (sr !== 44100) throw Error("Se requiere audio a 44100 Hz.");
    this.sr=sr; this.out=new Float32Array(32); playingMacros=macros; this.setPatch(p,true,macros);
  }
  setPatch(p,reset=true,macros=playingMacros) {
    originalValidate(p); playingMacros=macros; preparePatch(p,reset,false);
  }
  block(hz,macros=playingMacros) {
    playingMacros=macros;
    const inc=Math.min(0x7fffffff,Math.floor(hz*4294967296/44100));
    Module._hy_web_render(inc,...macros.map(fixed));
    for(let i=0;i<32;i++)this.out[i]=Module._hy_web_sample(i)/65536;
    return this.out;
  }
};
