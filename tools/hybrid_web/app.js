/* SPDX-License-Identifier: GPL-3.0-only */
(function () {
  "use strict";
  const D=HybridDSP, $=id=>document.getElementById(id);
  const clone=x=>JSON.parse(JSON.stringify(x));
  const names={OSC:"Oscilador WAVE",PM:"Oscilador de fase",MIX:"Mezcla",RING:"Modulación en anillo",
    LP:"Paso bajo",HP:"Paso alto",SAT:"Saturación",GAIN:"Ganancia",Z1:"Retorno de bloque",
    SVF:"Filtro resonante",NOISE:"Ruido",LFO:"LFO",BODY:"Cuerpo resonante"};
  const params={OSC:"Forma / armónicos",PM:"Índice de fase",MIX:"Mezcla hacia B",LP:"Apertura",
    HP:"Apertura",SAT:"Saturación",GAIN:"Ganancia",SVF:"Corte",LFO:"Velocidad",BODY:"Duración"};
  const colors={A:"#56e5eb",B:"#e98bfa",MOD:"#ffcb68"};
  const hasParam=t=>Object.prototype.hasOwnProperty.call(params,t);
  const allowed=(t,p)=>D.portAllowed(t,p)&&(p!=="MOD"||hasParam(t));
  const node=(type="OSC")=>({type,shape:"SINE",base:.5,macro:-1,depth:0,transpose:0,modDepth:0});
  const el=(tag,cls,txt)=>{const e=document.createElement(tag);if(cls)e.className=cls;if(txt!=null)e.textContent=txt;return e;};
  const options=(values,sel)=>values.map(([v,l])=>'<option value="'+v+'"'+(String(v)===String(sel)?' selected':'')+'>'+l+'</option>').join("");
  const moduleOptions=()=>patch.nodes.map((n,i)=>[i,(i+1)+" · "+n.type]);
  const macros=[.5,.5,.5,.5], undo=[], redo=[];
  let patch=clone(D.upgrade(PRESETS[0])), selected=0, wireSel=-1, zoom=1, pendingSrc=-1;
  let context=null, engine=null, processor=null, audioBlock=new Float32Array(D.BLOCK), pos=D.BLOCK;
  let held=new Map(), latch=false, note=57, env=0;
  const pitchNames=["C","C♯","D","E♭","E","F","F♯","G","A♭","A","B♭","B"];
  const hz=n=>440*Math.pow(2,(n-69)/12);
  const noteText=n=>pitchNames[n%12]+(Math.floor(n/12)-1);
  function status(message,bad=false) {
    $("status").className="status"+(bad?" bad":"");$("status").textContent=message;
  }
  function pushUndo(old) {
    if(JSON.stringify(old)===JSON.stringify(patch))return;
    undo.push(old);if(undo.length>50)undo.shift();redo.length=0;historyButtons();
  }
  function historyButtons() {$("undo").disabled=!undo.length;$("redo").disabled=!redo.length;}
  function publish(reset) {
    if(engine){engine.setPatch(patch,reset,macros);if(reset){pos=D.BLOCK;env=0;}}
  }
  function commit(next,message="",reset=true) {
    try{D.validate(next);}catch(e){status(e.message,true);return false;}
    const old=clone(patch);patch=next;selected=Math.min(selected,patch.nodes.length-1);
    wireSel=-1;pendingSrc=-1;pushUndo(old);publish(reset);render();if(message)status(message);return true;
  }
  function restore(from,to) {
    if(!from.length)return;to.push(clone(patch));patch=from.pop();selected=Math.min(selected,patch.nodes.length-1);
    wireSel=-1;pendingSrc=-1;publish(true);render();status("Cambio restaurado.");
  }
  $("undo").onclick=()=>restore(undo,redo);
  $("redo").onclick=()=>restore(redo,undo);
  $("cancelWire").onclick=()=>{pendingSrc=-1;renderMap();status("Conexión cancelada.");};
  function connect(src,dst,port) {
    if(patch.wires.length>=D.MAX_WIRES){status("Límite de 48 conexiones.",true);return;}
    const existing=patch.wires.findIndex(w=>w.src===src&&w.dst===dst&&w.port===port);
    if(existing>=0){selected=dst;wireSel=existing;renderMap();renderEditor();status("Esa conexión ya existe.");return;}
    let next=clone(patch);
    next.wires.push({src,dst,port,gain:1});
    if(port==="MOD"&&!next.nodes[dst].modDepth)next.nodes[dst].modDepth=.5;
    let inserted=false;
    try{D.validate(next);}catch(e){
      if(!/Ciclo/.test(e.message)){status(e.message,true);return;}
      if(next.nodes.length>=D.MAX||patch.wires.length+2>D.MAX_WIRES) {
        status("No queda espacio para insertar Z1. Liberá un módulo o una conexión.",true);return;
      }
      next=clone(patch);const z=next.nodes.length;next.nodes.push(node("Z1"));
      next.wires.push({src,dst:z,port:"A",gain:1},{src:z,dst,port,gain:.25});
      if(port==="MOD"&&!next.nodes[dst].modDepth)next.nodes[dst].modDepth=.5;
      inserted=true;
    }
    selected=dst;commit(next,inserted?"Retorno con Z1 de un bloque y ganancia inicial del 25%.":"Conexión agregada.");
  }
  function startAudio() {
    if(!context) {
      const AC=window.AudioContext||window.webkitAudioContext;
      if(!AC){status("Este navegador no ofrece Web Audio.",true);return;}
      context=new AC();engine=new D.Engine(patch,context.sampleRate,macros);
      processor=context.createScriptProcessor(1024,0,1);
      processor.onaudioprocess=e=>{
        const data=e.outputBuffer.getChannelData(0),gate=latch||held.size>0;
        const attack=1/(.015*context.sampleRate),release=1/(.12*context.sampleRate);
        for(let i=0;i<data.length;i++){
          if(pos===D.BLOCK){audioBlock=engine.block(hz(note),macros);pos=0;}
          env=gate?Math.min(1,env+attack):Math.max(0,env-release);
          data[i]=audioBlock[pos++]*env*.7;
        }
      };
      processor.connect(context.destination);
    }
    if(context.state==="suspended")context.resume().catch(()=>{});
  }
  function setNote(n) {
    note=n;$("noteName").textContent=noteText(n)+" · "+Math.round(hz(n))+" Hz";
    document.querySelectorAll(".key").forEach(k=>k.classList.toggle("down",Number(k.dataset.note)===n&&(latch||held.size>0)));
  }
  function updateLatch() {
    $("latch").textContent=latch?"■ Soltar":"▶ Sostener";$("latch").classList.toggle("active",latch);setNote(note);
  }
  $("latch").onclick=()=>{startAudio();latch=!latch;updateLatch();};
  $("pitch").oninput=()=>{setNote(Number($("pitch").value));drawKeys();};
  const codes=["a","w","s","e","d","f","t","g","y","h","u","j"];
  function press(id,n){startAudio();held.set(id,n);setNote(n);}
  function release(id){held.delete(id);if(held.size)setNote(Array.from(held.values()).at(-1));else setNote(note);}
  function drawKeys() {
    $("keys").replaceChildren();
    for(let i=0;i<12;i++){
      const n=Math.floor(Number($("pitch").value)/12)*12+i;
      const k=el("button","key "+([1,3,6,8,10].includes(i)?"black":""),pitchNames[i]);
      k.dataset.note=n;k.title=noteText(n)+" · "+codes[i].toUpperCase();
      k.onpointerdown=e=>{e.preventDefault();k.setPointerCapture(e.pointerId);press("p"+e.pointerId,n);};
      k.onpointerup=k.onpointercancel=e=>release("p"+e.pointerId);$("keys").append(k);
    }
  }
  window.addEventListener("keydown",e=>{
    if(["INPUT","SELECT","TEXTAREA"].includes(document.activeElement?.tagName)||e.repeat)return;
    const i=codes.indexOf(e.key.toLowerCase());
    if(i>=0){e.preventDefault();press("k"+i,Math.floor(Number($("pitch").value)/12)*12+i);}
  });
  window.addEventListener("keyup",e=>{const i=codes.indexOf(e.key.toLowerCase());if(i>=0)release("k"+i);});
  window.addEventListener("blur",()=>{held.clear();latch=false;updateLatch();});
  macros.forEach((_,i)=>{
    const box=el("div","macro"),label=el("label",null,"M"+(i+1)),input=el("input"),v=el("span","value","50%");
    input.type="range";input.min=0;input.max=100;input.value=50;
    input.oninput=()=>{macros[i]=Number(input.value)/100;v.textContent=input.value+"%";};
    box.append(label,input,v);$("macros").append(box);
  });

  function renderMap() {
    const oldX=$("map").scrollLeft,oldY=$("map").scrollTop;
    const order=D.validate(patch), level=Array(patch.nodes.length).fill(0), rows={}, points=[];
    for(const i of order){
      const deps=patch.nodes[i].type==="Z1"?[]:patch.wires.filter(w=>w.dst===i).map(w=>w.src);
      level[i]=deps.length?1+Math.max(...deps.map(s=>level[s])):0;
    }
    patch.nodes.forEach((n,i)=>{const l=level[i],r=rows[l]||0;rows[l]=r+1;points[i]=[26+l*168,40+r*94];});
    const width=Math.max(350,...points.map(p=>p[0]+142));
    const baseHeight=Math.max(120,...points.map(p=>p[1]+82));
    const height=baseHeight+88;
    let paths="",hits="",cards="",ports="";
    const portY={A:15,B:31,MOD:47};
    patch.wires.forEach((w,i)=>{
      const [sx,sy]=points[w.src],[tx,ty]=points[w.dst],x1=sx+112,y1=sy+31,x2=tx,y2=ty+portY[w.port];
      let d;
      if(x2>x1+8){
        const bend=Math.max(24,(x2-x1)*.48)+(i%3-1)*5;
        d="M"+x1+" "+y1+" C"+(x1+bend)+" "+y1+" "+(x2-bend)+" "+y2+" "+x2+" "+y2;
      }else{
        const lane=baseHeight+10+(i%6)*12;
        d="M"+x1+" "+y1+" C"+(x1+28)+" "+y1+" "+(x1+28)+" "+lane+" "+(x1+12)+" "+lane+
          " L"+(x2-12)+" "+lane+" C"+(x2-30)+" "+lane+" "+(x2-28)+" "+y2+" "+x2+" "+y2;
      }
      const active=i===wireSel;
      paths+='<path d="'+d+'" fill="none" stroke="'+colors[w.port]+'" stroke-width="'+(active?4:2.2)+
        '" opacity="'+(active?1:.78)+'"'+(w.gain<0?' stroke-dasharray="5 4"':'')+'/>';
      hits+='<path class="wire-hit" data-wire="'+i+'" d="'+d+'" fill="none" stroke="transparent" stroke-width="13">'+
        '<title>'+ (w.src+1)+' → '+(w.dst+1)+' '+w.port+' · '+Math.round(w.gain*100)+'%</title></path>';
    });
    patch.nodes.forEach((n,i)=>{
      const [x,y]=points[i],stroke=i===pendingSrc?"#8ce5a1":i===selected?"#56e5eb":i===patch.out?"#8ce5a1":"#57556c";
      cards+='<g class="node" data-i="'+i+'" tabindex="0" role="button" aria-label="Editar módulo '+(i+1)+'">'+
        '<rect x="'+x+'" y="'+y+'" width="112" height="62" rx="9" fill="#242437" stroke="'+stroke+'" stroke-width="'+(i===selected?2:1)+'"/>'+
        '<text x="'+(x+10)+'" y="'+(y+20)+'" fill="#aaa6c4" font-size="11" font-family="monospace">'+String(i+1).padStart(2,"0")+(i===patch.out?" · OUT":"")+'</text>'+
        '<text x="'+(x+10)+'" y="'+(y+42)+'" fill="#f1eefb" font-size="16" font-weight="700">'+n.type+'</text></g>';
      function port(p,px,py,color,label){
        const count=patch.wires.filter(w=>w.dst===i&&w.port===p).length;
        ports+='<circle class="port" data-i="'+i+'" data-port="'+p+'" cx="'+px+'" cy="'+py+
          '" r="6" fill="'+color+'" stroke="#141421" stroke-width="1.5"><title>'+label+(p==="out"?"":" · "+count+" cables")+'</title></circle>';
      }
      port("out",x+112,y+31,"#8ce5a1","Salida "+(i+1));
      D.ports.filter(p=>allowed(n.type,p)).forEach(p=>port(p,x,y+portY[p],colors[p],p));
    });
    $("map").innerHTML='<svg xmlns="http://www.w3.org/2000/svg" width="'+Math.round(width*zoom)+'" height="'+Math.round(height*zoom)+
      '" viewBox="0 0 '+width+' '+height+'" aria-label="Mapa de conexiones">'+paths+hits+cards+ports+
      '<path class="preview" fill="none" stroke="#8ce5a1" stroke-width="2.5" stroke-dasharray="6 4" pointer-events="none"/></svg>';
    $("map").scrollLeft=oldX;$("map").scrollTop=oldY;
    const svg=$("map").querySelector("svg"),preview=svg.querySelector(".preview");let drag=null;
    svg.querySelectorAll(".node").forEach(g=>{
      const pick=()=>{selected=Number(g.dataset.i);wireSel=-1;renderMap();renderEditor();};
      g.onclick=pick;g.onkeydown=e=>{if(e.key==="Enter"||e.key===" "){e.preventDefault();pick();}};
    });
    svg.querySelectorAll(".wire-hit").forEach(p=>p.onclick=()=>{
      wireSel=Number(p.dataset.wire);selected=patch.wires[wireSel].dst;renderMap();renderEditor();
    });
    svg.querySelectorAll('[data-port="out"]').forEach(p=>p.addEventListener("pointerdown",e=>{
      if(e.button!==0)return;e.preventDefault();e.stopPropagation();
      drag={id:e.pointerId,src:Number(p.dataset.i),x:Number(p.getAttribute("cx")),y:Number(p.getAttribute("cy")),
        clientX:e.clientX,clientY:e.clientY};
      svg.setPointerCapture(e.pointerId);
    }));
    svg.addEventListener("pointermove",e=>{
      if(!drag||drag.id!==e.pointerId)return;
      const p=svg.createSVGPoint();p.x=e.clientX;p.y=e.clientY;
      const q=p.matrixTransform(svg.getScreenCTM().inverse()),b=Math.max(25,Math.abs(q.x-drag.x)*.45);
      preview.setAttribute("d","M"+drag.x+" "+drag.y+" C"+(drag.x+b)+" "+drag.y+" "+(q.x-b)+" "+q.y+" "+q.x+" "+q.y);
    });
    function end(e,cancel){
      if(!drag||drag.id!==e.pointerId)return;
      const current=drag,src=drag.src;drag=null;preview.removeAttribute("d");
      if(svg.hasPointerCapture(e.pointerId))svg.releasePointerCapture(e.pointerId);
      if(cancel)return;
      const p=document.elementFromPoint(e.clientX,e.clientY)?.closest("[data-port]");
      if(p&&svg.contains(p)&&p.dataset.port!=="out")connect(src,Number(p.dataset.i),p.dataset.port);
      else if(Math.hypot(e.clientX-current.clientX,e.clientY-current.clientY)<8){
        pendingSrc=src;renderMap();status("Salida "+(src+1)+" elegida. Tocá una entrada.");
      }
    }
    svg.querySelectorAll('[data-port]:not([data-port="out"])').forEach(p=>p.onclick=()=>{
      if(pendingSrc>=0)connect(pendingSrc,Number(p.dataset.i),p.dataset.port);
    });
    svg.addEventListener("pointerup",e=>end(e,false));svg.addEventListener("pointercancel",e=>end(e,true));
    $("zoomVal").textContent=Math.round(zoom*100)+"%";
    $("cancelWire").disabled=pendingSrc<0;
    $("fit").onclick=()=>{zoom=Math.max(.3,Math.min(1,($("map").clientWidth-4)/width));renderMap();};
  }
  $("zoomIn").onclick=()=>{zoom=Math.min(1.5,zoom+.15);renderMap();};
  $("zoomOut").onclick=()=>{zoom=Math.max(.3,zoom-.15);renderMap();};

  function renderTabs() {
    $("tabs").replaceChildren();
    patch.nodes.forEach((n,i)=>{
      const b=el("button",i===selected?"active":"",(i+1)+" · "+n.type);
      b.onclick=()=>{selected=i;wireSel=-1;renderMap();renderTabs();renderEditor();};$("tabs").append(b);
    });
  }
  function field(label,html){return '<div class="field"><label>'+label+'</label>'+html+'</div>';}
  function bindRange(id,get,set,display) {
    const input=$(id);if(!input)return;
    let before=null;
    input.oninput=()=>{
      if(!before)before=clone(patch);
      const v=Number(input.value);set(v);$(id+"Val").textContent=display?display(v):v+"%";publish(false);
    };
    input.onchange=()=>{if(before){pushUndo(before);before=null;}};
  }
  function renderEditor() {
    renderTabs();
    const n=patch.nodes[selected];if(!n)return;
    let html='<div class="row spread"><div><div class="eyebrow">Módulo '+(selected+1)+'</div><h2 id="moduleTitle"></h2></div>'+
      '<button id="remove"'+(patch.nodes.length===1?" disabled":"")+'>Quitar módulo</button></div><div class="editgrid">';
    html+=field("Tipo",'<select id="kind">'+options(D.kinds.map(t=>[t,t]),n.type)+'</select>');
    if(n.type==="OSC")html+=field("Fórmula",'<select id="shape">'+options(D.shapes.map(t=>[t,t]),n.shape)+'</select>');
    if(["OSC","PM","BODY"].includes(n.type))
      html+=field("Transposición",'<input id="transpose" type="range" min="-24" max="24" value="'+n.transpose+'"><span class="value" id="transposeVal">'+n.transpose+' st</span>');
    if(hasParam(n.type)){
      html+=field(params[n.type],'<input id="base" type="range" min="0" max="100" value="'+Math.round(n.base*100)+'"><span class="value" id="baseVal">'+Math.round(n.base*100)+'%</span>');
      html+=field("Macro",'<select id="macro">'+options([[-1,"Ninguna"],[0,"M1"],[1,"M2"],[2,"M3"],[3,"M4"]],n.macro)+'</select>');
      html+=field("Profundidad de macro",'<input id="depth" type="range" min="-100" max="100" value="'+Math.round(n.depth*100)+'"><span class="value" id="depthVal">'+Math.round(n.depth*100)+'%</span>');
      html+=field("Profundidad MOD",'<input id="modDepth" type="range" min="-100" max="100" value="'+Math.round(n.modDepth*100)+'"><span class="value" id="modDepthVal">'+Math.round(n.modDepth*100)+'%</span>');
    }
    html+='</div><div class="row spread" style="margin-top:18px"><h2>Entradas y cables</h2></div><div id="routes"></div><div id="outgoing"></div>';
    $("editor").innerHTML=html;$("moduleTitle").textContent=names[n.type];
    $("remove").onclick=()=>{
      if(patch.nodes.length===1)return;
      const next=clone(patch),gone=selected;next.nodes.splice(gone,1);
      next.wires=next.wires.filter(w=>w.src!==gone&&w.dst!==gone).map(w=>({...w,src:w.src>gone?w.src-1:w.src,dst:w.dst>gone?w.dst-1:w.dst}));
      next.out=next.out===gone?0:next.out>gone?next.out-1:next.out;
      selected=Math.max(0,Math.min(gone,next.nodes.length-1));commit(next,"Módulo y cables asociados eliminados.");
    };
    $("kind").onchange=e=>{
      const next=clone(patch);next.nodes[selected].type=e.target.value;
      const count=next.wires.length;
      next.wires=next.wires.filter(w=>w.dst!==selected||allowed(e.target.value,w.port));
      if(commit(next,count===next.wires.length?"Tipo actualizado.":"Se quitaron entradas incompatibles."))return;
      renderEditor();
    };
    if($("shape"))$("shape").onchange=e=>{const next=clone(patch);next.nodes[selected].shape=e.target.value;commit(next,"",true);};
    if($("macro"))$("macro").onchange=e=>{const next=clone(patch);next.nodes[selected].macro=Number(e.target.value);commit(next,"",false);};
    for(const id of ["base","depth","modDepth"])bindRange(id,()=>n[id],v=>{n[id]=v/100;});
    bindRange("transpose",()=>n.transpose,v=>{n.transpose=v;},v=>v+" st");
    const ports=D.ports.filter(p=>allowed(n.type,p));
    if(!ports.length)$("routes").append(el("p","help","Este módulo no tiene entradas."));
    ports.forEach(port=>{
      const section=el("div","route-section"),title=el("div","row spread");
      const label=el("strong",null,port==="MOD"?"Modulación":("Entrada "+port));label.style.color=colors[port];title.append(label);section.append(title);
      const wires=patch.wires.map((w,i)=>({w,i})).filter(x=>x.w.dst===selected&&x.w.port===port);
      if(!wires.length)section.append(el("p","help","Sin cables · silencio"));
      wires.forEach(({w,i})=>{
        const row=el("div","route-row"+(wireSel===i?" chosen":""));
        const src=el("select");src.innerHTML=options(moduleOptions(),w.src);src.setAttribute("aria-label","Origen del cable");
        src.onchange=()=>{const next=clone(patch);next.wires[i].src=Number(src.value);if(!commit(next))renderEditor();};
        const range=el("input");range.type="range";range.min=-100;range.max=100;range.value=Math.round(w.gain*100);range.setAttribute("aria-label","Ganancia del cable");
        const value=el("span","value",range.value+"%"),del=el("button","","×");del.title="Quitar cable";
        let before=null;
        range.oninput=()=>{if(!before)before=clone(patch);w.gain=Number(range.value)/100;value.textContent=range.value+"%";publish(false);};
        range.onchange=()=>{if(before){pushUndo(before);before=null;renderMap();}};
        del.onclick=()=>{const next=clone(patch);next.wires.splice(i,1);commit(next,"Cable eliminado.");};
        row.append(src,range,value,del);section.append(row);
      });
      const add=el("div","row"),src=el("select");
      src.innerHTML=options(moduleOptions(),patch.out);
      const button=el("button","","+ Conectar");button.disabled=patch.wires.length>=D.MAX_WIRES;
      button.onclick=()=>connect(Number(src.value),selected,port);
      add.append(src,button);section.append(add);$("routes").append(section);
    });
    const dests=patch.wires.filter(w=>w.src===selected);
    if(dests.length){
      $("outgoing").append(el("p","help","Salidas hacia"));
      const row=el("div","row");
      dests.forEach(w=>{const b=el("button","",(w.dst+1)+" · "+patch.nodes[w.dst].type+" / "+w.port);
        b.onclick=()=>{selected=w.dst;wireSel=patch.wires.indexOf(w);renderMap();renderEditor();};row.append(b);});
      $("outgoing").append(row);
    }
  }
  function render() {
    $("patchName").value=patch.name||"Sin nombre";
    $("output").innerHTML=options(moduleOptions(),patch.out);
    $("add").disabled=patch.nodes.length>=D.MAX;
    historyButtons();renderMap();renderEditor();
    status(patch.nodes.length+" módulos · "+patch.wires.length+" cables · salida "+(patch.out+1));
  }
  D.kinds.forEach(t=>$("newKind").append(new Option(t+" · "+names[t],t)));
  PRESETS.forEach((p,i)=>$("presets").append(new Option(p.name,i)));
  $("presets").onchange=e=>{selected=0;commit(clone(D.upgrade(PRESETS[Number(e.target.value)])),"Ejemplo cargado.");};
  $("newPatch").onclick=()=>{selected=0;if(commit({version:2,name:"Nueva voz",out:0,nodes:[node()],wires:[]},"Nueva voz."))$("presets").selectedIndex=-1;};
  $("output").onchange=e=>{const next=clone(patch);next.out=Number(e.target.value);commit(next,"Salida actualizada.",false);};
  let nameBefore=null;
  $("patchName").oninput=e=>{if(!nameBefore)nameBefore=clone(patch);patch.name=e.target.value;};
  $("patchName").onchange=()=>{if(nameBefore){pushUndo(nameBefore);nameBefore=null;}};
  $("add").onclick=()=>{
    if(patch.nodes.length>=D.MAX)return;
    const next=clone(patch),t=$("newKind").value,i=next.nodes.length,prev=next.out;
    next.nodes.push(node(t));next.out=i;
    if(allowed(t,"A")){
      if(next.wires.length>=D.MAX_WIRES){status("Límite de 48 conexiones.",true);return;}
      next.wires.push({src:prev,dst:i,port:"A",gain:1});
    }
    selected=i;commit(next,"Módulo agregado.");
  };
  $("save").onclick=()=>{
    const url=URL.createObjectURL(new Blob([JSON.stringify(patch,null,2)],{type:"application/json"}));
    const a=el("a");a.href=url;a.download="jiant-hybrid-multiruta.json";a.click();setTimeout(()=>URL.revokeObjectURL(url),1000);
  };
  $("load").onclick=()=>$("file").click();
  $("file").onchange=async e=>{
    const f=e.target.files[0];if(!f)return;
    try{
      if(f.size>100000)throw Error("Archivo demasiado grande.");
      const next=D.upgrade(JSON.parse(await f.text()));D.validate(next);
      next.name=String(next.name||"Sin nombre").slice(0,60);selected=0;commit(next,"Patch abierto.");
    }catch(err){status("No se pudo abrir: "+err.message,true);}
    e.target.value="";
  };
  drawKeys();setNote(57);render();
})();
