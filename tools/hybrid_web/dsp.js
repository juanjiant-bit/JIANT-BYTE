/* SPDX-License-Identifier: GPL-3.0-only */
/* Browser audition model of src/hybrid_graph.c. Floating point is approximate. */
(function (root) {
  "use strict";
  const Q = 65536, BLOCK = 32, MAX = 12, MAX_WIRES = 48;
  const kinds = ["OSC","PM","MIX","RING","LP","HP","SAT","GAIN","Z1","SVF","NOISE","LFO","BODY"];
  const shapes = ["SINE","FM2","ODD","SAWSQ","FOLD","OSCRING","FMR","TRISY","DRIVE",
    "PULSE","STEP","BITS","FORMT","WNOISE","SINTR","SATUR"];
  const inputA = t => !["OSC","NOISE","LFO"].includes(t);
  const inputB = t => ["MIX","RING"].includes(t);
  const clamp = (x,a,b) => Math.max(a,Math.min(b,x));
  const frac = x => x-Math.floor(x);
  const q = x => Math.floor(x*Q)/Q;
  const ports = ["A","B","MOD"];
  const portAllowed = (t,p) => p==="A" ? inputA(t) : p==="B" ? inputB(t) :
    p==="MOD" && !["Z1","RING","NOISE"].includes(t);
  function upgrade(p) {
    if(!p || p.version!==1) return p;
    if(!Array.isArray(p.nodes)) throw Error("Patch antiguo inválido.");
    const wires=[], nodes=p.nodes.map((n,dst)=>{
      if(!n || !kinds.includes(n.type)) throw Error("Módulo inválido.");
      function add(src,port,required) {
        if(!Number.isInteger(src) || src < -1 || src>=p.nodes.length) throw Error("Entrada antigua inválida.");
        if(src>=0) wires.push({src,dst,port,gain:1});
        else if(required) throw Error("Entrada antigua sin conectar.");
      }
      if(inputA(n.type)) add(n.a,"A",true);
      if(inputB(n.type)) add(n.b,"B",true);
      if(n.mod!==-1) add(n.mod,"MOD",false);
      const {a,b,mod,...rest}=n;return rest;
    });
    return {version:2,name:p.name,out:p.out,nodes,wires};
  }
  function validate(original) {
    const p=upgrade(original);
    if (!p || p.version !== 2 || !Array.isArray(p.nodes) ||
        !p.nodes.length || p.nodes.length > MAX || !Number.isInteger(p.out) ||
        p.out < 0 || p.out >= p.nodes.length || !Array.isArray(p.wires) ||
        p.wires.length>MAX_WIRES) throw Error("Salida, módulos o conexiones inválidas.");
    const count=p.nodes.length, order=[], done=new Set(), seen=new Set();
    p.nodes.forEach(n=>{
      if (!n || !kinds.includes(n.type) || !shapes.includes(n.shape)) throw Error("Módulo inválido.");
      if (!Number.isInteger(n.macro) || n.macro < -1 || n.macro > 3 ||
          !Number.isInteger(n.transpose) || Math.abs(n.transpose)>24 ||
          !Number.isFinite(n.base) || n.base<0 || n.base>1 ||
          !Number.isFinite(n.depth) || Math.abs(n.depth)>1 ||
          !Number.isFinite(n.modDepth) || Math.abs(n.modDepth)>1) throw Error("Parámetros fuera de rango.");
    });
    p.wires.forEach(w=>{
      if(!w || !Number.isInteger(w.src) || !Number.isInteger(w.dst) ||
         w.src<0 || w.src>=count || w.dst<0 || w.dst>=count ||
         !ports.includes(w.port) || !portAllowed(p.nodes[w.dst].type,w.port) ||
         !Number.isFinite(w.gain) || Math.abs(w.gain)>1) throw Error("Conexión inválida.");
      const key=[w.src,w.dst,w.port].join(":");
      if(seen.has(key))throw Error("Conexión duplicada.");
      seen.add(key);
    });
    while(order.length<count) {
      const before=order.length;
      p.nodes.forEach((n,i)=>{
        if(done.has(i))return;
        if(n.type!=="Z1" && p.wires.some(w=>w.dst===i&&!done.has(w.src)))return;
        done.add(i);order.push(i);
      });
      if(order.length===before)throw Error("Ciclo sin demora. Insertá Z1 en la ruta de retorno.");
    }
    return order;
  }
  function hash(x) {
    x=Math.imul(x,0x9e3779b1); x^=x>>>15; x=Math.imul(x,0x85ebca77);
    return (x^(x>>>13))|0;
  }
  const sin = x => Math.sin(2*Math.PI*frac(x));
  const tri = x => frac(x)<.5 ? 4*frac(x)-1 : 3-4*frac(x);
  const sqr = x => frac(x)<.5 ? 1 : -1;
  function osc(shape,w,a) {
    switch(shape) {
      case "FM2": return sin(w+sin(w*2)*a*2);
      case "ODD": return sin(w)+sin(w*3)*a/3+sin(w*5)*a/5+sin(w*7)*a/7;
      case "SAWSQ": return (2*frac(w)-1)*(1-a)+(frac(w)<.5?1:-1)*a;
      case "FOLD": return sin(sin(w)*(1+a*4));
      case "OSCRING": return sin(w)*sin(w*(2+Math.floor(a*6)));
      case "FMR": return sin(w+sin(w*(1+Math.floor(a*7)))*a);
      case "TRISY": return tri(w*(1+a*7));
      case "DRIVE": return Math.tanh(clamp(sin(w)*(1+a*12),-2,2));
      case "PULSE": return (sqr(w)-sqr(w+a/2))/2;
      case "STEP": return sin(Math.floor(w*(4+a*28))/(4+a*28));
      case "BITS": return (((Math.floor(w*256)^Math.floor(a*255))&255)/128)-1;
      case "FORMT": return sin(w*(1+a*15))*(1-(2*frac(w)-1))/2;
      case "WNOISE": return (hash(Math.floor(w*(8+a*248))<<16)>>15)/Q;
      case "SINTR": return sin(w)*(1-a)+tri(w*2)*a;
      case "SATUR": return Math.tanh(clamp((sin(w)+sin(w*2+a))*(1+a*3),-2,2));
      default: return sin(w);
    }
  }
  function svfCoefficients(cut,sr) {
    const hz=30*Math.pow(16000/30,cut);
    const g=Math.tan(Math.PI*Math.min(hz,.45*sr)/sr);
    const k=2-95*7600/(127*4096), a1=1/(1+g*(g+k)), a2=g*a1, a3=g*a2;
    return [a1,a2,a3];
  }
  function svf(x,c,s) {
    const [a1,a2,a3]=c;
    const v3=x-s[1], v1=a1*s[0]+a2*v3, v2=s[1]+a2*s[0]+a3*v3;
    s[0]=clamp(2*v1-s[0],-150000/32768,150000/32768);
    s[1]=clamp(2*v2-s[1],-150000/32768,150000/32768);
    return v2;
  }
  class Engine {
    constructor(p,sr=44100,macros=[0,0,0,0]) {
      this.sr=sr; this.phase=new Float64Array(MAX); this.clock=0;
      this.low=new Float64Array(MAX); this.svf=Array.from({length:MAX},()=>[0,0]);
      this.body=Array.from({length:MAX},()=>new Int32Array(6));
      this.buf=Array.from({length:MAX},()=>new Float64Array(BLOCK));
      this.delay=Array.from({length:MAX},()=>new Float64Array(BLOCK)); this.smooth=new Float64Array(MAX);
      this.mix=Array.from({length:3},()=>new Float64Array(BLOCK)); this.zero=new Float64Array(BLOCK);
      this.setPatch(p,true,macros);
    }
    setPatch(p,reset=true,macros=[0,0,0,0]) {
      p=upgrade(p);const order=validate(p);
      this.patch=JSON.parse(JSON.stringify(p)); this.order=order;
      this.buses=Array.from({length:MAX},()=>[[],[],[]]);
      for(const w of this.patch.wires) this.buses[w.dst][ports.indexOf(w.port)].push({...w,gainQ:Math.round(w.gain*Q)});
      if(reset) {
        this.phase.fill(0); this.clock=0; this.low.fill(0); this.delay.forEach(b=>b.fill(0));
        this.svf.forEach(s=>{s[0]=s[1]=0;}); this.buf.forEach(b=>b.fill(0));
        this.body.forEach(s=>s.fill(0));
        p.nodes.forEach((n,i)=>this.smooth[i]=this.target(n,macros));
      }
    }
    target(n,m) { return clamp(n.base+(n.macro>=0?n.depth*clamp(m[n.macro]||0,0,1):0),0,1); }
    readBus(dst,port) {
      const wires=this.buses[dst][port];
      if(!wires.length)return this.zero;
      if(wires.length===1&&wires[0].gainQ===Q)return this.buf[wires[0].src];
      const out=this.mix[port];out.fill(0);
      for(const w of wires)for(let i=0;i<BLOCK;i++)out[i]+=Math.floor(this.buf[w.src][i]*w.gainQ)/Q;
      for(let i=0;i<BLOCK;i++)out[i]=clamp(out[i],-2,2);
      return out;
    }
    block(hz,macros=[0,0,0,0]) {
      const nodes=this.patch.nodes, B=this.buf;
      for(const j of this.order) {
        const n=nodes[j], out=B[j];
        if(n.type==="Z1") {out.set(this.delay[j]);continue;}
        const inputA=this.readBus(j,0), inputB=this.readBus(j,1), inputMod=this.readBus(j,2);
        let target=this.target(n,macros);
        if(this.buses[j][2].length) target=clamp(target+inputMod[0]*n.modDepth,0,1);
        const d=target-this.smooth[j];
        this.smooth[j]+=Math.abs(d)<8/Q?d:d/8;
        const a=this.smooth[j], alpha=.002+a*a*.55;
        const coeff=n.type==="SVF"?svfCoefficients(a,this.sr):null;
        if(n.type==="BODY") {
          const root=Math.floor(Math.floor(hz*4294967296/this.sr)*Math.pow(2,n.transpose/12));
          const ratios=[65536,151982,278736], decay=1-a;
          const r=32768-2-Math.floor(decay*decay*150), state=this.body[j];
          out.fill(0);
          for(let mode=0;mode<3;mode++) {
            const inc=Math.floor(root*ratios[mode]/65536);
            if(inc>0x4ccccccc)continue;
            const f=Math.round(32767*Math.sin(Math.PI*inc/4294967296))*2;
            let u=state[mode*2],v=state[mode*2+1];
            for(let i=0;i<BLOCK;i++) {
              u=clamp(u+Math.floor(f*v/32768),-16000,16000);
              v=clamp(Math.floor(v*r/32768)-Math.floor(f*u/32768)+Math.floor(inputA[i]*65536/128),-12000,12000);
              out[i]+=v*2/65536;
            }
            state[mode*2]=u;state[mode*2+1]=v;
          }
          for(let i=0;i<BLOCK;i++)out[i]=clamp(out[i],-2,2);
          continue;
        }
        const freq=n.type==="LFO" ? .05+20*a*a : hz*Math.pow(2,n.transpose/12);
        const step=Math.min(.499999999,freq/this.sr);
        for(let i=0;i<BLOCK;i++) {
          const x=inputA[i], y=inputB[i];
          let w=this.phase[j], z=0;
          if(["OSC","PM","LFO"].includes(n.type)) this.phase[j]=frac(w+step);
          switch(n.type) {
            case "OSC": z=osc(n.shape,w,a);break;
            case "LFO": z=sin(w);break;
            case "PM": z=sin(w+x*a);break;
            case "MIX": z=x*(1-a)+y*a;break;
            case "RING": z=x*y;break;
            case "GAIN": z=x*a*2;break;
            case "SAT": z=Math.tanh(clamp(x*(1+a*3),-2,2));break;
            case "LP": case "HP":
              this.low[j]=q(this.low[j]+(x-this.low[j])*alpha);
              z=n.type==="LP"?this.low[j]:x-this.low[j];break;
            case "SVF":
              z=svf(clamp(x,-32767/32768,32767/32768),coeff,this.svf[j]);break;
            case "NOISE": z=(hash((this.clock+i)<<16)>>15)/Q;break;
          }
          out[i]=q(clamp(z,-2,2));
        }
      }
      nodes.forEach((n,j)=>{if(n.type==="Z1")this.delay[j].set(this.readBus(j,0));});
      this.clock=(this.clock+BLOCK)>>>0;
      return Float32Array.from(B[this.patch.out],x=>clamp(x,-1,1));
    }
  }
  const api={Engine,validate,upgrade,kinds,shapes,inputA,inputB,portAllowed,ports,MAX,MAX_WIRES,BLOCK};
  if(typeof module!=="undefined" && module.exports) module.exports=api;
  root.HybridDSP=api;
})(typeof globalThis!=="undefined"?globalThis:this);
