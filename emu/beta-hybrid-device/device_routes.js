// SPDX-License-Identifier: GPL-3.0-only
// Visual editor for the same bounded graph used by the BYTE HYBRID renderer.
const Q = 65536;
const kinds = ["Oscilador","Fase","Mezcla","Anillo","Paso bajo","Paso alto",
  "Saturación","Ganancia","Retorno Z1","Filtro SVF","Ruido","LFO","Cuerpo"];
const shapes = ["SINE","FM2","ODD","SAWSQ","FOLD","OSCRING","FMR","TRISY",
  "DRIVE","PULSE","STEP","BITS","FORMT","WNOISE","SINTR","SATUR"];
const ports = ["A","B","MOD"];
const stories = [
  "Mezcla osciladores y procesa el resultado con un filtro y saturación.",
  "Combina armónicos y modulación de fase con filtrado.",
  "Un pulso excita un cuerpo resonante que pasa por saturación.",
  "Combina una señal con su retorno retardado.",
  "Combina oscilador, ruido y resonancia. Un LFO mueve los filtros y los retornos recirculan la señal.",
  "El ruido atraviesa filtrado, modulación en anillo y saturación."
];
const params = ["Forma","Índice de fase","Mezcla","Anillo","Corte","Corte",
  "Saturación","Ganancia","","Corte","Color","Velocidad","Duración"];
const descriptions = [
  "Genera una onda afinada a la nota.","Modula la fase de una señal con otra.",
  "Combina dos entradas con una proporción ajustable.","Multiplica las señales de A y B.",
  "Reduce las frecuencias altas.","Reduce las frecuencias bajas.",
  "Añade armónicos al saturar la señal.","Ajusta el nivel de la señal.",
  "Guarda un bloque de audio para devolverlo en el siguiente ciclo.",
  "Filtra la señal con un filtro de estado variable.","Genera ruido.",
  "Genera una onda lenta para mover parámetros.","Resuena al recibir una señal de excitación."
];
export function allowed(kind, port) {
  return port === 0 ? ![0,10,11].includes(kind) :
    port === 1 ? [2,3].includes(kind) : port === 2 && ![8,3,10].includes(kind);
}
const clone = x => JSON.parse(JSON.stringify(x));
const integer = (v,a,b) => Number.isInteger(v) && v >= a && v <= b;
export function validateGraph(g, templates) {
  if (!g || !Array.isArray(g.nodes) || !Array.isArray(g.wires) ||
      !integer(g.nodes.length,1,12) || !integer(g.out,0,g.nodes.length-1) || g.wires.length > 48)
    return "La salida o el tamaño del gráfico no es válido.";
  for (const n of g.nodes) {
    const t = templates.find(x => x.ref === n.ref);
    if (!t || t.kind !== n.kind || t.shape !== n.shape ||
        !integer(n.base,0,Q) || !integer(n.depth,-Q,Q) || !integer(n.modDepth,-Q,Q) ||
        !integer(n.transpose,-24,24) || !integer(n.macro,-1,3))
      return "Hay un módulo con parámetros inválidos.";
  }
  const seen = new Set();
  for (const w of g.wires) {
    if (!integer(w.src,0,g.nodes.length-1) || !integer(w.dst,0,g.nodes.length-1) ||
        !integer(w.port,0,2) || !integer(w.gain,-Q,Q) || !allowed(g.nodes[w.dst].kind,w.port))
      return "La entrada elegida no admite esa conexión.";
    const key = [w.src,w.dst,w.port].join("/");
    if (seen.has(key)) return "Esa conexión ya existe.";
    seen.add(key);
  }
  const done = new Set();
  while (done.size < g.nodes.length) {
    const before = done.size;
    g.nodes.forEach((n,i) => {
      if (!done.has(i) && (n.kind === 8 || !g.wires.some(w => w.dst === i && !done.has(w.src)))) done.add(i);
    });
    if (before === done.size) return "El retorno necesita un módulo Z1 para evitar un ciclo instantáneo.";
  }
  return "";
}
const el = id => document.getElementById(id);
function make(tag, text, cls) {
  const e = document.createElement(tag);
  if (text != null) e.textContent = text;
  if (cls) e.className = cls;
  return e;
}
function opt(value, text) { const e = make("option", text); e.value = value; return e; }
function btn(text, fn) { const e = make("button", text); e.type = "button"; e.onclick = fn; return e; }
function label(text, child) { const e = make("label",text); e.append(child); return e; }
function line() { return make("div",null,"hy-line"); }
function nodeName(n) { return kinds[n.kind] + (n.kind === 0 ? " · " + shapes[n.shape] : ""); }
function paramName(n) {
  if (n.kind === 0) return ({1:"Índice FM",2:"Armónicos",3:"Forma de onda",4:"Pliegue",9:"Ancho de pulso"})[n.shape] || "Forma de onda";
  return params[n.kind];
}
function storageKey(p) { return "jiant-byte-hybrid-routes-v2-" + p; }
const errors = ["","Tamaño o salida no válidos.","Módulo no válido.","Entrada incompatible.",
  "El retorno necesita un módulo Z1.","Conexión duplicada o inválida.","Parámetro inválido.","Error de programa.","Se alcanzó el límite de procesamiento."];
const colors = {audio:"#e1a5ff",mod:"#65d7d0",feedback:"#ffb86c"};
const svgNS = "http://www.w3.org/2000/svg";
function svg(tag, attrs, parent) {
  const e = document.createElementNS(svgNS,tag);
  for (const [k,v] of Object.entries(attrs)) e.setAttribute(k,v);
  if (parent) parent.append(e);
  return e;
}
function svgText(parent,x,y,text,attrs={}) {
  const t=svg("text",{x,y,fill:"#f1eafa","font-family":"system-ui,sans-serif","font-size":12,...attrs},parent);
  t.textContent=text; return t;
}
function wireColor(g,w) { return w.port === 2 ? colors.mod : g.nodes[w.dst].kind === 8 ? colors.feedback : colors.audio; }
// Small illustrative symbols describe the module type. The scope below shows actual output samples.
function icon(parent, kind, x, y, color) {
  const g=svg("g",{transform:"translate("+x+" "+y+")",stroke:color,fill:"none","stroke-width":1.7,
    "stroke-linecap":"round","stroke-linejoin":"round"},parent);
  const path = d => svg("path",{d},g);
  const circle = (cx,cy,r) => svg("circle",{cx,cy,r},g);
  switch(kind) {
    case 0: case 11: path("M0 10 C4 -3 8 -3 12 10 S20 23 24 10 S32 -3 36 10"); break;
    case 1: path("M0 10 C4 0 8 0 12 10 S20 20 24 10 S32 0 36 10"); path("M0 15 Q9 3 18 15 T36 15"); break;
    case 2: path("M0 2 L14 10 L0 18 M14 10 L36 10"); break;
    case 3: circle(18,10,9); path("M12 4 L24 16 M24 4 L12 16"); break;
    case 4: case 9: path("M0 3 L15 3 Q20 3 23 13 T36 18"); break;
    case 5: path("M0 18 Q11 18 16 8 T36 3"); break;
    case 6: path("M0 18 Q9 18 13 8 T22 2 L36 2"); break;
    case 7: path("M0 17 L36 3 M0 17 L36 17"); break;
    case 8: path("M35 15 H10 Q3 15 3 8 Q3 2 10 2 H25 M20 0 L25 2 L21 6"); break;
    case 10: path("M0 12 L4 4 L8 17 L12 1 L16 13 L20 6 L24 18 L28 3 L32 13 L36 8"); break;
    case 12: circle(18,10,9); circle(18,10,5); circle(18,10,2); break;
  }
}
export function mountHybrid({start}) {
  const factory=JSON.parse(el("hy-factory").textContent), templates=factory.templates;
  let graphs=factory.patches.map(p => clone(p)), values=factory.patches.map(() => [64,64,64,64]);
  let patch=Math.min(4,graphs.length-1), track=2, selected=0, selectedWire=-1, view="list";
  let port=null, serial=0, busy=false, active=false, analyser=null, scopeFrame=0;
  let nodeSamples=null, tapKey="", zoom="overview", routeSource=null;
  const narrow=window.matchMedia("(max-width: 660px)");
  const pending=new Map();
  for (let p=0;p<graphs.length;p++) {
    try {
      const saved=JSON.parse(localStorage.getItem(storageKey(p)) || "null");
      if (saved && !validateGraph(saved.graph,templates)) {
        graphs[p]=saved.graph;
        if (Array.isArray(saved.values) && saved.values.length===4 && saved.values.every(v=>integer(v,0,127))) values[p]=saved.values;
      }
    } catch (_) {}
  }
  const graph=()=>graphs[patch];
  const name=i=>(i+1)+" · "+nodeName(graph().nodes[i]);
  const msg=s=>{el("hy-message").textContent=s;};
  function save() {
    try { localStorage.setItem(storageKey(patch),JSON.stringify({graph:graph(),values:values[patch]})); }
    catch (_) { msg("El navegador no permite guardar cambios permanentes."); }
  }
  function request(type,data={}) {
    if (!port) return Promise.reject(Error("Activá el audio primero."));
    const id=++serial;
    return new Promise((resolve,reject)=>{
      const timer=setTimeout(()=>{pending.delete(id);reject(Error("El dispositivo no respondió."));},8000);
      pending.set(id,{resolve,reject,timer});
      port.postMessage({type,id,...data});
    });
  }
  async function sendGraph(g,p=patch) {
    const r=await request("hybrid-write",{patch:p,graph:g});
    if (r.error) throw Error(errors[r.error] || "La matriz fue rechazada.");
  }
  async function selectDevice() {
    const r=await request("hybrid-select",{track,patch});
    if (r.error) throw Error("No se pudo cargar el patch en la pista.");
    await sendGraph(graph());
    values[patch].forEach((value,slot)=>port.postMessage({type:"hybrid-value",track,slot,value}));
    tapKey="";
  }
  function availability() {
    el("hy-play").disabled=!active || busy;
    el("hy-start").disabled=!!port || busy;
    el("hy-start").textContent=active ? "Audio activo" : "Activar audio";
    el("hy-selectors").querySelectorAll("select,button").forEach(e=>{e.disabled=busy;});
  }
  async function run(fn) {
    if (busy) return;
    busy=true; availability();
    try { await fn(); }
    catch(e) { msg(e.message); }
    finally { busy=false; availability(); render(); }
  }
  async function commit(next,notice) {
    const error=validateGraph(next,templates);
    if (error) {msg(error);render();return;}
    await run(async()=>{
      if (active) await sendGraph(next);
      graphs[patch]=next;
      selected=Math.min(selected,next.nodes.length-1);
      selectedWire=-1;
      save();msg(notice+(active ? " Aplicado al audio." : " Activá audio para escucharlo."));
    });
  }
  function attach(p,ac,node) {
    port=p;
    port.addEventListener("message",e=>{
      const m=e.data || {};
      if (m.type==="hy-node-scope") {
        nodeSamples=m.samples; paintNodeScope(); return;
      }
      const w=m.type==="hybrid-reply" && pending.get(m.id);
      if (w) {clearTimeout(w.timer);pending.delete(m.id);w.resolve(m);}
    });
    if (port.start) port.start();
    if (ac && node) {
      try {
        analyser=ac.createAnalyser(); analyser.fftSize=2048; node.connect(analyser);
        drawScope();
      } catch (_) { analyser=null; }
    }
    run(async()=>{await selectDevice();active=true;msg("Audio listo. Tocá C4 o usá el teclado del dispositivo.");});
  }
  function failed() {
    active=false;port=null;analyser=null;tapKey="";nodeSamples=null;
    if (scopeFrame) cancelAnimationFrame(scopeFrame);
    availability();msg("No se pudo activar el audio. Podés seguir editando rutas.");
  }
  function paintNodeScope() {
    const canvas=el("hy-node-scope"), ctx=canvas.getContext("2d");
    if(!ctx)return;
    const w=canvas.width,h=canvas.height;
    ctx.fillStyle="#10121b";ctx.fillRect(0,0,w,h);
    ctx.strokeStyle="#303344";ctx.lineWidth=1;ctx.beginPath();
    for(let x=0;x<w;x+=40){ctx.moveTo(x,0);ctx.lineTo(x,h);}
    for(let y=0;y<=h;y+=40){ctx.moveTo(0,y);ctx.lineTo(w,y);}
    ctx.stroke();ctx.strokeStyle=colors.audio;ctx.lineWidth=2;ctx.beginPath();
    for(let x=0;x<w;x++){
      const v=nodeSamples ? nodeSamples[Math.floor(x*nodeSamples.length/w)] : 0;
      const y=h/2-Math.max(-2,Math.min(2,v))*h*.23;
      if(!x)ctx.moveTo(x,y);else ctx.lineTo(x,y);
    }
    ctx.stroke();
  }
  function syncTap() {
    el("hy-node-title").textContent="Señal · "+name(selected);
    const key=[track,patch,selected,JSON.stringify(graph().nodes[selected])].join("/");
    if(key!==tapKey){
      tapKey=key;nodeSamples=null;paintNodeScope();
      if(port && active)port.postMessage({type:"hybrid-tap",track,patch,node:selected});
    }
  }
  function drawScope() {
    const canvas=el("hy-scope"), ctx=canvas.getContext("2d");
    if (!ctx || !analyser) return;
    const samples=new Float32Array(analyser.fftSize), w=canvas.width,h=canvas.height;
    el("hy-scope-caption").textContent="Salida real del dispositivo, antes del volumen del navegador. Tocá una nota para ver la onda.";
    const draw=()=>{
      if (!analyser) return;
      scopeFrame=requestAnimationFrame(draw);
      if (document.hidden) return;
      analyser.getFloatTimeDomainData(samples);
      ctx.fillStyle="#10121b";ctx.fillRect(0,0,w,h);
      ctx.strokeStyle="#303344";ctx.lineWidth=1;
      ctx.beginPath();
      for(let x=0;x<w;x+=40){ctx.moveTo(x,0);ctx.lineTo(x,h);}
      for(let y=0;y<=h;y+=40){ctx.moveTo(0,y);ctx.lineTo(w,y);}
      ctx.stroke();ctx.strokeStyle=colors.mod;ctx.lineWidth=2;ctx.beginPath();
      for(let x=0;x<w;x++){
        const y=h/2-Math.max(-1,Math.min(1,samples[Math.floor(x*samples.length/w)]))*h*.45;
        if(!x)ctx.moveTo(x,y);else ctx.lineTo(x,y);
      }
      ctx.stroke();
    }; draw();
  }
  function selectors() {
    const box=el("hy-selectors");box.replaceChildren();
    const p=make("select"), t=make("select");
    graphs.forEach((g,i)=>p.append(opt(i,factory.patches[i].name)));
    for(let i=0;i<4;i++)t.append(opt(i,"Pista "+(i+1)));
    p.value=patch;t.value=track;
    const change=()=>run(async()=>{
      patch=+p.value;track=+t.value;selected=0;selectedWire=-1;
      if(active)await selectDevice();
      msg("Patch "+factory.patches[patch].name+" · pista "+(track+1)+".");
    });
    p.onchange=change;t.onchange=change;
    box.append(label("Patch",p),label("Pista",t),btn("Recargar en pista",()=>run(async()=>{
      if(active) {await selectDevice();msg("Patch cargado en la pista.");}
      else msg("Activá audio para cargar el patch en la pista.");
    })));
  }
  function diagram() {
    const legend=el("hy-legend");legend.replaceChildren();
    for(const [text,color] of [["Audio",colors.audio],["Modulación",colors.mod],["Retorno a Z1",colors.feedback]]) {
      const chip=make("span",text,"hy-chip");chip.style.color=color;legend.append(chip);
    }
    const zoomBox=el("hy-zoom");zoomBox.replaceChildren();
    for(const [mode,title] of [["overview","Vista general"],["detail","Tamaño legible"]]){
      const b=btn(title,()=>{zoom=mode;diagram();});
      b.className=zoom===mode?"active":"";b.setAttribute("aria-pressed",zoom===mode);zoomBox.append(b);
    }
    const box=el("hy-diagram"), previousScroll=box.scrollLeft;
    box.className="hy-scroll hy-box "+zoom;box.replaceChildren();
    const g=graph(), n=g.nodes.length, rank=Array(n).fill(0), done=new Set();
    while(done.size<n) {
      let before=done.size;
      g.nodes.forEach((node,i)=>{
        if(done.has(i))return;
        const incoming=node.kind===8 ? [] : g.wires.filter(w=>w.dst===i);
        if(incoming.every(w=>done.has(w.src))){
          rank[i]=incoming.length ? 1+Math.max(...incoming.map(w=>rank[w.src])) : 0;done.add(i);
        }
      });
      if(before===done.size)break;
    }
    const groups=Array.from({length:Math.max(...rank)+1},()=>[]);
    rank.forEach((r,i)=>groups[r].push(i));
    const W=150,H=76,DX=212,DY=104, pad=22, rows=Math.max(...groups.map(a=>a.length));
    const vertical=narrow.matches && zoom==="overview";
    const pos=Array(n);
    let width,height;
    if(vertical){
      let row=0;
      groups.forEach(a=>{
        for(let j=0;j<a.length;j++){
          pos[a[j]]={x:12+(j%2)*172,y:14+(row+Math.floor(j/2))*112};
        }
        row+=Math.ceil(a.length/2);
      });
      width=378;height=30+row*112;
    } else {
      width=pad*2+W+(groups.length-1)*DX+48;height=pad*2+rows*DY+35;
      groups.forEach((a,r)=>a.forEach((i,j)=>{pos[i]={x:pad+r*DX,y:pad+j*DY+(rows-a.length)*DY/2};}));
    }
    const canvas=svg("svg",{width,height,viewBox:"0 0 "+width+" "+height,role:"group","aria-label":"Gráfico de módulos y rutas"},box);
    const defs=svg("defs",{},canvas);
    for(const [key,color] of Object.entries(colors)){
      const mark=svg("marker",{id:"hy-arrow-"+key,viewBox:"0 0 10 10",refX:9,refY:5,markerWidth:6,markerHeight:6,orient:"auto-start-reverse"},defs);
      svg("path",{d:"M 0 0 L 10 5 L 0 10 z",fill:color},mark);
    }
    const edgeLayer=svg("g",{},canvas);
    g.wires.forEach((w,i)=>{
      const a=pos[w.src],b=pos[w.dst],feedback=g.nodes[w.dst].kind===8;
      const key=w.port===2?"mod":feedback?"feedback":"audio",color=colors[key];
      let d;
      if(vertical){
        const sx=a.x+W/2,tx=b.x+W/2,sy=a.y+H,ty=b.y;
        if(feedback || ty-sy>140 || ty<=sy){
          const lane=360-(i%3)*4;
          d="M "+sx+" "+sy+" v 10 H "+lane+" V "+(ty-10)+" H "+tx+" V "+ty;
        } else {
          const mid=(sy+ty)/2+(w.port===2?5:0);
          d="M "+sx+" "+sy+" C "+sx+" "+mid+" "+tx+" "+mid+" "+tx+" "+ty;
        }
      } else if(feedback || b.x<=a.x){
        const lane=height-8-(i%4)*7, sx=a.x+W/2,tx=b.x+W/2;
        d="M "+sx+" "+(a.y+H)+" C "+sx+" "+lane+" "+tx+" "+lane+" "+tx+" "+(b.y+H);
      } else {
        const sy=a.y+H/2,ty=b.y+(w.port===2?61:w.port===1?48:25);
        d="M "+(a.x+W)+" "+sy+" C "+(a.x+W+35)+" "+sy+" "+(b.x-35)+" "+ty+" "+b.x+" "+ty;
      }
      const highlighted=selectedWire===i || (selectedWire<0 && (w.src===selected || w.dst===selected));
      svg("path",{d,fill:"none",stroke:color,"stroke-width":highlighted?3:1.7,opacity:highlighted?1:.55,
        "stroke-dasharray":w.port===2?"5 4":"none","marker-end":"url(#hy-arrow-"+key+")"},edgeLayer);
      const hit=svg("path",{d,fill:"none",stroke:"transparent","stroke-width":12,style:"cursor:pointer"},edgeLayer);
      hit.onclick=()=>{selectedWire=i;selected=w.dst;render();};
    });
    pos.forEach((p,i)=>{
      const node=g.nodes[i], color=node.kind===11?colors.mod:node.kind===8?colors.feedback:colors.audio;
      const group=svg("g",{transform:"translate("+p.x+" "+p.y+")",class:"hy-node"+(i===selected?" selected":""),
        tabindex:0,role:"button","aria-label":name(i)+" seleccionar módulo"},canvas);
      svg("rect",{x:0,y:0,width:W,height:H,rx:9,fill:"#242038",stroke:color,"stroke-width":1.5,class:"hy-node-bg"},group);
      svgText(group,9,18,String(i+1).padStart(2,"0"),{fill:color,"font-size":11,"font-weight":700});
      icon(group,node.kind,104,6,color);
      svgText(group,9,39,kinds[node.kind],{"font-size":14,"font-weight":650});
      svgText(group,9,57,node.kind===0?shapes[node.shape]:i===g.out?"Salida final":node.kind===8?"Un bloque de demora":"Módulo",
        {fill:"#c1b6d2","font-size":11});
      if(i===g.out)svg("circle",{cx:W-9,cy:H-9,r:4,fill:colors.mod},group);
      group.onclick=()=>{selected=i;selectedWire=-1;render();};
      group.onkeydown=e=>{if(e.key==="Enter"||e.key===" "){e.preventDefault();group.onclick();}};
    });
    const out=pos[g.out];
    if(vertical) {
      svg("path",{d:"M "+(out.x+W/2)+" "+(out.y+H)+" v 17",stroke:colors.mod,"stroke-width":2,fill:"none","marker-end":"url(#hy-arrow-mod)"},canvas);
      svgText(canvas,out.x+W/2+7,out.y+H+14,"Salida",{fill:colors.mod,"font-size":10});
    } else {
      svg("path",{d:"M "+(out.x+W)+" "+(out.y+H/2)+" h 22",stroke:colors.mod,"stroke-width":2,fill:"none","marker-end":"url(#hy-arrow-mod)"},canvas);
      svgText(canvas,out.x+W+2,out.y+H/2-8,"OUT",{fill:colors.mod,"font-size":10});
    }
    box.scrollLeft=previousScroll;
    const detail=make("p",name(selected)+" · "+descriptions[g.nodes[selected].kind],"hy-note");
    box.append(detail);
    const neighbors=make("div",null,"hy-neighbors");
    g.wires.forEach((w,i)=>{
      if(w.src!==selected && w.dst!==selected)return;
      const incoming=w.dst===selected, other=incoming?w.src:w.dst;
      const title=(incoming?"Desde ":"Hacia ")+name(other)+" · "+ports[w.port];
      const b=btn(title,()=>{selected=other;selectedWire=i;render();});
      b.style.borderColor=wireColor(g,w);neighbors.append(b);
    });
    if(neighbors.childElementCount)box.append(make("strong","Conexiones de este módulo"),neighbors);
    box.append(btn("Conectar desde este módulo",()=>{
      routeSource=selected;addRoute();el("hy-add-route").scrollIntoView({behavior:"smooth",block:"nearest"});
    }));
    if(selectedWire>=0 && g.wires[selectedWire]){
      const w=g.wires[selectedWire];
      const wireBox=make("div",null,"hy-box"),gain=make("input"),value=make("span",Math.round(w.gain/Q*100)+"%");
      wireBox.append(make("p",name(w.src)+" → "+name(w.dst)+" · "+ports[w.port]));
      gain.type="range";gain.min=-100;gain.max=100;gain.value=Math.round(w.gain/Q*100);
      gain.oninput=()=>{value.textContent=gain.value+"%";};
      gain.onchange=()=>{const next=clone(graph());next.wires[selectedWire].gain=Math.round(+gain.value*Q/100);commit(next,"Ganancia actualizada.");};
      const row=line();row.append(label("Ganancia",gain),value,btn("Quitar conexión",()=>{
        const next=clone(graph());next.wires.splice(selectedWire,1);commit(next,"Conexión quitada.");
      }));wireBox.append(row);box.append(wireBox);
    }
  }
  function addRoute() {
    const box=el("hy-add-route");box.replaceChildren(make("h3","Agregar conexión"));
    const row=line(),src=make("select"),dst=make("select"),pt=make("select"),gain=make("input");
    graph().nodes.forEach((n,i)=>{src.append(opt(i,name(i)));if([0,1,2].some(p=>allowed(n.kind,p)))dst.append(opt(i,name(i)));});
    src.value=routeSource===null?selected:routeSource;routeSource=null;
    if([...dst.options].some(o=>+o.value===selected))dst.value=selected;
    const setPorts=()=>{pt.replaceChildren();if(dst.value!=="")[0,1,2].forEach(p=>{
      if(allowed(graph().nodes[+dst.value].kind,p))pt.append(opt(p,["A · audio","B · audio","MOD · modulación"][p]));
    });};dst.onchange=setPorts;setPorts();
    gain.type="number";gain.min=-100;gain.max=100;gain.value=100;gain.step=1;
    const add=btn("Agregar conexión",()=>{
      if(dst.value==="" || pt.value==="" || !gain.checkValidity()){msg("Revisá los valores de conexión.");return;}
      const next=clone(graph());next.wires.push({src:+src.value,dst:+dst.value,port:+pt.value,gain:Math.round(+gain.value*Q/100)});
      commit(next,"Conexión agregada.");
    });
    add.disabled=graph().wires.length>=48 || !dst.options.length;
    row.append(label("Desde",src),label("Hacia",dst),label("Entrada",pt),label("Ganancia (%)",gain),add);
    box.append(row);
  }
  function routeList() {
    const list=el("hy-routes");list.replaceChildren();
    graph().wires.forEach((w,i)=>{
      const row=make("div",null,"hy-route"), title=make("strong",name(w.src)+" → "+name(w.dst)+" · "+ports[w.port]);
      const slider=make("input"), val=make("span",Math.round(w.gain/Q*100)+"%");
      slider.type="range";slider.min=-100;slider.max=100;slider.value=Math.round(w.gain/Q*100);
      slider.setAttribute("aria-label","Ganancia de conexión "+(i+1));
      slider.oninput=()=>{val.textContent=slider.value+"%";};
      slider.onchange=()=>{const next=clone(graph());next.wires[i].gain=Math.round(+slider.value*Q/100);commit(next,"Ganancia actualizada.");};
      const remove=btn("Quitar",()=>{const next=clone(graph());next.wires.splice(i,1);commit(next,"Conexión quitada.");});
      row.append(title,slider,val,remove);list.append(row);
    });
    if(!graph().wires.length)list.append(make("p","No hay conexiones. Agregá una arriba."));
  }
  function matrix() {
    const box=el("hy-matrix");box.replaceChildren();
    const p=make("select");ports.forEach((v,i)=>p.append(opt(i,v)));
    const table=make("table"),head=make("tr");head.append(make("th","Desde ↓ / Hacia →"));
    graph().nodes.forEach((n,i)=>head.append(make("th",name(i))));
    const thead=make("thead");thead.append(head);table.append(thead);
    const body=make("tbody");
    graph().nodes.forEach((n,i)=>{
      const tr=make("tr");tr.append(make("th",name(i)));
      graph().nodes.forEach((d,j)=>{
        const td=make("td"),portIndex=+p.value;
        const wi=graph().wires.findIndex(w=>w.src===i&&w.dst===j&&w.port===portIndex);
        const b=btn(wi<0?"+":Math.round(graph().wires[wi].gain/Q*100)+"%",()=>{
          const next=clone(graph());
          if(wi>=0)next.wires.splice(wi,1);
          else next.wires.push({src:i,dst:j,port:portIndex,gain:Q});
          commit(next,wi>=0?"Conexión quitada.":"Conexión agregada.");
        });
        b.className=wi>=0?"on":"";b.disabled=!allowed(d.kind,portIndex);
        b.setAttribute("aria-label",name(i)+" hacia "+name(j)+" "+ports[portIndex]+(wi>=0?" quitar":" conectar"));
        td.append(b);tr.append(td);
      });body.append(tr);
    });
    table.append(body);p.onchange=()=>{const v=p.value;matrix();el("hy-matrix").querySelector("select").value=v;matrixTable(v);};
    box.append(label("Entrada de destino",p),table);
  }
  // Redraw the matrix with the selected port retained.
  function matrixTable(portIndex) {
    const box=el("hy-matrix"),p=box.querySelector("select");
    if(+portIndex===0 || !p)return;
    const table=box.querySelector("table");
    [...table.querySelectorAll("tbody tr")].forEach((tr,i)=>{
      [...tr.querySelectorAll("td")].forEach((td,j)=>{
        const wi=graph().wires.findIndex(w=>w.src===i&&w.dst===j&&w.port===+portIndex);
        const b=td.querySelector("button");b.textContent=wi<0?"+":Math.round(graph().wires[wi].gain/Q*100)+"%";
        b.className=wi>=0?"on":"";b.disabled=!allowed(graph().nodes[j].kind,+portIndex);
        b.setAttribute("aria-label",name(i)+" hacia "+name(j)+" "+ports[+portIndex]+(wi>=0?" quitar":" conectar"));
        b.onclick=()=>{const next=clone(graph());if(wi>=0)next.wires.splice(wi,1);else next.wires.push({src:i,dst:j,port:+portIndex,gain:Q});commit(next,wi>=0?"Conexión quitada.":"Conexión agregada.");};
      });
    });
  }
  function views() {
    const box=el("hy-view");box.replaceChildren();
    for(const [v,title] of [["list","Lista de rutas ("+graph().wires.length+")"],["matrix","Matriz"]]){
      const b=btn(title,()=>{view=v;render();});b.className=view===v?"active":"";b.setAttribute("aria-pressed",view===v);box.append(b);
    }
    el("hy-routes").hidden=view!=="list";el("hy-matrix").hidden=view!=="matrix";
    if(view==="list")routeList();else matrix();
  }
  function controls() {
    const box=el("hy-controls");box.replaceChildren();
    const used=new Set(graph().nodes.filter(n=>n.macro>=0&&n.depth!==0).map(n=>n.macro));
    for(const i of used){
      const targets=graph().nodes.filter(n=>n.macro===i&&n.depth!==0);
      const title=[...new Set(targets.map(paramName).filter(Boolean))].join(" + ")||"Control "+(i+1);
      const row=make("div",null,"hy-control"),slider=make("input"),val=make("span");
      slider.type="range";slider.min=0;slider.max=127;slider.value=values[patch][i];
      const update=()=>{val.textContent=Math.round(+slider.value/127*100)+"%";};update();
      slider.oninput=()=>{update();values[patch][i]=+slider.value;if(active)port.postMessage({type:"hybrid-value",track,slot:i,value:+slider.value});};
      slider.onchange=save;row.append(label(title,slider),val);box.append(row);
    }
    if(!used.size)box.append(make("p","Este patch no tiene controles asociados."));
  }
  function modules() {
    const box=el("hy-modules");box.replaceChildren();
    const choose=make("select");graph().nodes.forEach((n,i)=>choose.append(opt(i,name(i))));
    choose.value=selected;choose.onchange=()=>{selected=+choose.value;selectedWire=-1;render();};
    const wrap=make("div",null,"hy-box"),row=line(),n=graph().nodes[selected];
    const remove=btn("Quitar módulo",()=>{
      const next=clone(graph()),i=selected;
      next.nodes.splice(i,1);next.wires=next.wires.filter(w=>w.src!==i&&w.dst!==i)
        .map(w=>({...w,src:w.src>i?w.src-1:w.src,dst:w.dst>i?w.dst-1:w.dst}));
      next.out=next.out===i?0:next.out>i?next.out-1:next.out;
      commit(next,"Módulo quitado.");
    });remove.disabled=graph().nodes.length<=1;
    const out=make("select");graph().nodes.forEach((x,i)=>out.append(opt(i,name(i))));out.value=graph().out;
    out.onchange=()=>{const next=clone(graph());next.out=+out.value;commit(next,"Salida cambiada.");};
    row.append(label("Módulo seleccionado",choose),label("Salida final",out),remove);wrap.append(row,make("p",descriptions[n.kind]));
    function field(title,value,min,max,apply,unit="%"){
      const r=make("div",null,"hy-control"),s=make("input"),v=make("span",value+unit);
      s.type="range";s.min=min;s.max=max;s.value=value;
      s.oninput=()=>{v.textContent=s.value+unit;};
      s.onchange=()=>{const next=clone(graph());apply(next.nodes[selected],+s.value);commit(next,title+" actualizado.");};
      r.append(label(title,s),v);wrap.append(r);
    }
    if(![8,10].includes(n.kind)) field(paramName(n)||"Parámetro",Math.round(n.base/Q*100),0,100,(x,v)=>x.base=Math.round(v*Q/100));
    if([0,1,12].includes(n.kind))field("Transposición",n.transpose,-24,24,(x,v)=>x.transpose=v," st");
    if(allowed(n.kind,2))field("Intensidad de modulación",Math.round(n.modDepth/Q*100),-100,100,(x,v)=>x.modDepth=Math.round(v*Q/100));
    const assign=make("select");assign.append(opt(-1,"Sin control asociado"));
    for(let i=0;i<4;i++)assign.append(opt(i,"Control "+(i+1)));
    assign.value=n.macro;assign.onchange=()=>{const next=clone(graph());next.nodes[selected].macro=+assign.value;
      if(+assign.value<0)next.nodes[selected].depth=0;else if(!next.nodes[selected].depth)next.nodes[selected].depth=Q/2;
      commit(next,"Control asociado.");};
    wrap.append(label("Control asociado",assign));
    if(n.macro>=0)field("Respuesta al control",Math.round(n.depth/Q*100),-100,100,(x,v)=>x.depth=Math.round(v*Q/100));
    box.append(wrap);
    const tools=line(),add=make("select"),seen=new Set();
    templates.forEach(t=>{const key=t.kind+"/"+(t.kind===0?t.shape:0);if(!seen.has(key)){seen.add(key);add.append(opt(t.ref,nodeName(t)));}});
    const addBtn=btn("Agregar módulo",()=>{
      const t=templates.find(t=>t.ref===+add.value);if(!t)return;
      const next=clone(graph());next.nodes.push({...t,macro:-1,base:Q/2,depth:0,transpose:0,modDepth:Q/4});
      selected=next.nodes.length-1;commit(next,"Módulo agregado.");
    });addBtn.disabled=graph().nodes.length>=12;
    tools.append(label("Nuevo módulo",add),addBtn,btn("Restaurar patch",()=>{
      const next=clone(factory.patches[patch]);values[patch]=[64,64,64,64];selected=0;
      commit(next,"Patch de fábrica restaurado.").then(()=>{
        if(active)values[patch].forEach((value,slot)=>port.postMessage({type:"hybrid-value",track,slot,value}));
      });
    }));box.append(tools);
  }
  function render() {
    selectors();
    el("hy-story").textContent=factory.patches[patch].name+" · "+(stories[patch]||"");
    diagram();syncTap();addRoute();views();controls();modules();availability();
  }
  el("hy-start").onclick=()=>{msg("Activando el dispositivo…");start();};
  let playTimer=0;
  el("hy-play").onclick=()=>{
    if(!active || !port)return;
    clearTimeout(playTimer);port.postMessage({type:"keys",mask:1<<7});
    playTimer=setTimeout(()=>{if(port)port.postMessage({type:"keys",mask:0});},650);
  };
  if(narrow.addEventListener)narrow.addEventListener("change",()=>diagram());
  render();
  return {attach,failed};
}
