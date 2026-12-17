// SPDX-License-Identifier: GPL-3.0-only
// Full-device HYBRID editor. All edits are compiled and rendered by the device WASM.
const ONE = 65536;
const kinds = ["Oscilador", "Fase", "Mezcla", "Anillo", "Paso bajo", "Paso alto",
  "Saturación", "Ganancia", "Retorno Z1", "Filtro SVF", "Ruido", "LFO", "Cuerpo"];
const shapes = ["SINE","FM2","ODD","SAWSQ","FOLD","RING","FMR","TRISY","DRIVE",
  "PULSE","STEP","BITS","FORMT","NOISE","SINTR","SATUR"];
const ports = ["A", "B", "MOD"];
const patches = ["BAJO","VIDRIO","CUERPO","RETORNO","RAMAS","RUIDO"];
const stories = [
  "Oscilador con FM y seno mezclados, filtro resonante y saturación.",
  "Armónicos impares, modulación de fase, filtro resonante y saturación.",
  "Un pulso excita un cuerpo resonante que pasa por saturación.",
  "Un oscilador se mezcla con el retorno Z1 y atraviesa un filtro.",
  "Oscilador, ruido, cuerpo resonante y filtros se cruzan con un LFO y retornos Z1.",
  "Ruido filtrado por un LFO, modulación en anillo y saturación."
];
const controlNames = [
  ["Índice FM","Corte del filtro","Saturación"],
  ["Índice de fase","Corte del filtro","Saturación"],
  ["Duración del cuerpo","Saturación"],
  ["Mezcla del retorno","Forma del oscilador","Corte del filtro"],
  ["Índice FM","Corte del filtro","Duración del cuerpo","Saturación"],
  ["Saturación"]
];
const explanations = [
  ["Más intensidad de modulación del oscilador FM.","Abre o cierra el filtro resonante.","Aumenta el carácter no lineal de la salida."],
  ["Controla la profundidad de modulación de fase.","Abre o cierra el filtro resonante.","Aumenta la saturación."],
  ["Alarga o acorta la resonancia del cuerpo.","Aumenta la saturación."],
  ["Cambia la proporción entre la señal directa y el retorno.","Desplaza la forma de sierra hacia cuadrada.","Abre o cierra el filtro resonante."],
  ["Aumenta la modulación del oscilador FM.","Abre o cierra el filtro resonante.","Alarga o acorta la resonancia.","Aumenta la saturación."],
  ["Aumenta la saturación de la señal modulada."]
];
const paramNames = ["Forma o índice", "Índice de fase", "Mezcla hacia B", "", "Corte", "Corte",
  "Saturación", "Ganancia", "", "Corte", "", "Velocidad", "Duración"];
const errors = ["", "Tamaño o salida inválida", "Módulo inválido", "Entrada incompatible",
  "Ciclo sin retardo. Agregá un Z1 en el retorno.", "Conexión duplicada o inválida"];
const allowed = (kind, port) => port === 0 ? ![0,10,11].includes(kind)
  : port === 1 ? [2,3].includes(kind) : ![8,3,10].includes(kind);
const nodeLabel = n => kinds[n.kind] + (n.kind === 0 ? " · " + shapes[n.shape] : "");
const paramLabel = n => n.kind === 0 ? ({
  1:"Índice FM",2:"Armónicos",3:"Forma de onda",7:"Pliegue",9:"Ancho de pulso"
})[n.shape] || "Forma o índice" : paramNames[n.kind];
const copy = x => JSON.parse(JSON.stringify(x));
const el = id => document.getElementById(id);
const make = (tag, text, cls) => {
  const e = document.createElement(tag);
  if (text != null) e.textContent = text;
  if (cls) e.className = cls;
  return e;
};
function option(value, text) { const o = make("option", text); o.value = value; return o; }
function button(text, fn) { const b = make("button", text); b.type = "button"; b.onclick = fn; return b; }
function line() { return make("div", null, "hy-line"); }
function label(text, child) { const l = make("label", text + " "); l.append(child); return l; }
function storageKey(p) { return "jiant-byte-hybrid-matrix-v1-" + p; }
export function mountHybrid(port) {
  let graph = null, patch = 0, track = 2, selected = 0, portIndex = 0, wireIndex = -1;
  let templates = [], busy = false, serial = 0;
  const pending = new Map(), restored = new Set();
  const message = s => { el("hy-message").textContent = s; };
  function request(type, data = {}) {
    const id = ++serial;
    return new Promise((resolve, reject) => {
      const timer = setTimeout(() => { pending.delete(id); reject(Error("El emulador no respondió.")); }, 8000);
      pending.set(id, {resolve, reject, timer});
      port.postMessage({type, id, ...data});
    });
  }
  port.addEventListener("message", e => {
    const m = e.data || {};
    if (m.type === "hybrid-reply") {
      const w = pending.get(m.id);
      if (w) { clearTimeout(w.timer); pending.delete(m.id); w.resolve(m); }
    }
    if (m.type === "hybrid-selected" && m.ok) {
      patch = +el("hy-patch").value; track = +el("hy-part").value;
      selected = 0; wireIndex = -1;
      load().catch(e => message(e.message));
    }
  });
  async function read() {
    const r = await request("hybrid-read", {patch, track});
    if (!r.data) throw Error(r.error || "No se pudo leer el patch.");
    graph = {out:r.data.out, nodes:r.data.nodes, wires:r.data.wires};
    templates = r.data.templates;
    return r.data;
  }
  async function send(g) {
    const r = await request("hybrid-write", {patch, graph:g});
    if (r.error) throw Error(errors[r.error] || "La matriz no es válida.");
  }
  async function load() {
    busy = true;
    try {
      if (!restored.has(patch)) {
        restored.add(patch);
        try {
          const saved = JSON.parse(localStorage.getItem(storageKey(patch)) || "null");
          if (saved) await send(saved);
        } catch (_) { message("No se pudo restaurar la matriz guardada."); }
      }
      const data = await read();
      render(data.values);
      message("Matriz activa en " + patches[patch] + ". Seleccioná una entrada para conectar.");
    } finally { busy = false; }
  }
  async function commit(next, text) {
    if (busy) return;
    busy = true;
    try {
      await send(next);
      graph = next;
      try { localStorage.setItem(storageKey(patch), JSON.stringify(next)); } catch (_) {}
      selected = Math.min(selected, graph.nodes.length - 1);
      render();
      message(text || "Cambio aplicado al audio.");
    } catch (e) { message(e.message); render(); }
    finally { busy = false; }
  }
  function controls(values) {
    const box = el("hy-controls"); box.replaceChildren();
    box.append(make("h3", "Controles de sonido"));
    const used = new Set(graph.nodes.filter(n => n.macro >= 0 && n.depth !== 0).map(n => n.macro));
    controlNames[patch].forEach((name, i) => {
      if (!used.has(i)) return;
      const row = make("div", null, "hy-control"), slider = make("input"), val = make("span");
      slider.type = "range"; slider.min = 0; slider.max = 127; slider.value = values?.[i] ?? 64;
      val.textContent = Math.round(+slider.value / 127 * 100) + "%";
      slider.oninput = () => {
        val.textContent = Math.round(+slider.value / 127 * 100) + "%";
        port.postMessage({type:"hybrid-value", track, slot:i, value:+slider.value});
      };
      const nameEl = label(name, slider);
      nameEl.title = explanations[patch][i];
      row.append(nameEl, val);
      const desc = make("small", explanations[patch][i]);
      const wrap = make("div"); wrap.append(row, desc); box.append(wrap);
    });
  }
  function matrix() {
    const box = el("hy-matrix"); box.replaceChildren();
    const table = make("table"), head = make("thead"), hr = make("tr");
    hr.append(make("th", "Salida ↓ / Entrada →"));
    graph.nodes.forEach((n,i) => {
      const th = make("th", (i+1) + " · " + nodeLabel(n)); th.scope = "col"; hr.append(th);
    });
    head.append(hr); table.append(head);
    const body = make("tbody");
    graph.nodes.forEach((src,si) => {
      const tr = make("tr"), th = make("th", (si+1) + " · " + nodeLabel(src));
      th.scope = "row"; tr.append(th);
      graph.nodes.forEach((dst,di) => {
        const td = make("td"), wi = graph.wires.findIndex(w => w.src === si && w.dst === di && w.port === portIndex);
        const b = button(wi < 0 ? "·" : Math.round(graph.wires[wi].gain / ONE * 100) + "%", () => {
          if (wi >= 0) { wireIndex = wi; selected = di; matrix(); wireEditor(); nodeEditor(); return; }
          const next = copy(graph);
          next.wires.push({src:si, dst:di, port:portIndex, gain:ONE});
          selected = di; wireIndex = next.wires.length - 1;
          commit(next, "Conexión agregada.");
        });
        b.className = (wi >= 0 ? "on" : "") + (wi >= 0 && wi === wireIndex ? " chosen" : "");
        b.disabled = !allowed(dst.kind, portIndex);
        b.title = "Salida " + (si+1) + " a entrada " + (di+1) + " " + ports[portIndex];
        b.setAttribute("aria-label", b.title + (wi >= 0 ? ", conectada" : ", sin conexión"));
        td.append(b); tr.append(td);
      });
      body.append(tr);
    });
    table.append(body); box.append(table);
  }
  function wireEditor() {
    const box = el("hy-wire-edit"); box.replaceChildren();
    if (wireIndex < 0 || wireIndex >= graph.wires.length) {
      box.append(make("small", "Tocá una celda conectada para ajustar su ganancia o quitarla.")); return;
    }
    const w = graph.wires[wireIndex], wrap = make("div", null, "hy-box");
    wrap.append(make("strong", "Conexión " + (w.src+1) + " → " + (w.dst+1) + " · " + ports[w.port]));
    const slider = make("input"), value = make("span", Math.round(w.gain / ONE * 100) + "%");
    slider.type = "range"; slider.min = -100; slider.max = 100; slider.value = Math.round(w.gain / ONE * 100);
    slider.oninput = () => { value.textContent = slider.value + "%"; };
    slider.onchange = () => {
      const next = copy(graph); next.wires[wireIndex].gain = Math.round(+slider.value / 100 * ONE);
      commit(next, "Ganancia de conexión aplicada.");
    };
    const row = line(); row.append(label("Ganancia", slider), value,
      button("Quitar conexión", () => {
        const next = copy(graph); next.wires.splice(wireIndex, 1); wireIndex = -1; commit(next, "Conexión quitada.");
      }));
    wrap.append(row); box.append(wrap);
  }
  function newNode(t) {
    return {ref:t.ref, kind:t.kind, shape:t.shape, macro:-1, base:ONE/2, depth:0, transpose:0, modDepth:ONE/4};
  }
  function nodeEditor() {
    const box = el("hy-node-edit"); box.replaceChildren();
    const wrap = make("div", null, "hy-box"), n = graph.nodes[selected];
    wrap.append(make("h3", "Parámetros del módulo"));
    const row = line(), choose = make("select");
    graph.nodes.forEach((x,i) => choose.append(option(i, (i+1) + " · " + nodeLabel(x))));
    choose.value = selected; choose.onchange = () => { selected = +choose.value; nodeEditor(); };
    row.append(label("Módulo", choose));
    const remove = button("Quitar módulo", () => {
      if (graph.nodes.length <= 1) return;
      const next = copy(graph); next.nodes.splice(selected, 1);
      next.wires = next.wires.filter(w => w.src !== selected && w.dst !== selected)
        .map(w => ({...w, src:w.src > selected ? w.src-1 : w.src, dst:w.dst > selected ? w.dst-1 : w.dst}));
      next.out = next.out === selected ? Math.max(0, selected-1) : next.out > selected ? next.out-1 : next.out;
      selected = Math.max(0, selected-1); wireIndex = -1; commit(next, "Módulo quitado.");
    });
    remove.disabled = graph.nodes.length <= 1; row.append(remove); wrap.append(row);
    const field = (name, val, min, max, step, apply, format = x => x) => {
      const r = make("div", null, "hy-control"), input = make("input"), v = make("span", format(val));
      input.type = "range"; input.min = min; input.max = max; input.step = step; input.value = val;
      input.oninput = () => { v.textContent = format(+input.value); };
      input.onchange = () => { const next = copy(graph); apply(next.nodes[selected], +input.value); commit(next, name + " aplicado."); };
      r.append(label(name, input), v); wrap.append(r);
    };
    if (paramLabel(n)) field(paramLabel(n), Math.round(n.base/ONE*100), 0, 100, 1,
      (a,v) => { a.base = Math.round(v/100*ONE); }, v => v + "%");
    if ([0,1,12].includes(n.kind)) field("Transposición", n.transpose, -24, 24, 1,
      (a,v) => { a.transpose = v; }, v => v + " st");
    if (allowed(n.kind, 2)) field("Intensidad de modulación", Math.round(n.modDepth/ONE*100), -100, 100, 1,
      (a,v) => { a.modDepth = Math.round(v/100*ONE); }, v => v + "%");
    const link = make("select"); link.append(option(-1, "Sin asignar"));
    controlNames[patch].forEach((name,i) => link.append(option(i, name)));
    link.value = n.macro;
    link.onchange = () => {
      const next = copy(graph); next.nodes[selected].macro = +link.value;
      if (+link.value < 0) next.nodes[selected].depth = 0;
      else if (!next.nodes[selected].depth) next.nodes[selected].depth = ONE/2;
      commit(next, "Control asignado.");
    };
    const rr = line(); rr.append(label("Control asociado", link)); wrap.append(rr);
    if (n.macro >= 0) field("Respuesta al control", Math.round(n.depth/ONE*100), -100, 100, 1,
      (a,v) => { a.depth = Math.round(v/100*ONE); }, v => v + "%");
    box.append(wrap);
  }
  function tools() {
    const box = el("hy-route-tools"); box.replaceChildren();
    const r = line(), portSel = make("select");
    ports.forEach((p,i) => portSel.append(option(i, p)));
    portSel.value = portIndex;
    portSel.onchange = () => { portIndex = +portSel.value; wireIndex = -1; matrix(); wireEditor(); };
    const out = make("select");
    graph.nodes.forEach((n,i) => out.append(option(i, (i+1) + " · " + nodeLabel(n))));
    out.value = graph.out; out.onchange = () => { const next = copy(graph); next.out = +out.value; commit(next, "Salida cambiada."); };
    r.append(label("Entrada de destino", portSel), label("Salida final", out)); box.append(r);
    const addRow = line(), add = make("select"), seen = new Set();
    templates.forEach(t => {
      const key = t.kind + "/" + (t.kind === 0 ? t.shape : 0);
      if (seen.has(key)) return; seen.add(key);
      add.append(option(t.ref, nodeLabel(t)));
    });
    const addBtn = button("Agregar módulo", () => {
      const t = templates.find(x => x.ref === +add.value);
      if (!t || graph.nodes.length >= 12) return;
      const next = copy(graph); next.nodes.push(newNode(t)); selected = next.nodes.length-1; wireIndex = -1;
      commit(next, "Módulo agregado.");
    });
    addBtn.disabled = graph.nodes.length >= 12;
    addRow.append(add, addBtn, button("Restaurar patch", async () => {
      if (busy) return;
      try {
        const r = await request("hybrid-reset", {patch});
        if (r.error) throw Error("No se pudo restaurar.");
        localStorage.removeItem(storageKey(patch)); selected = 0; wireIndex = -1;
        const d = await read(); render(d.values); message("Patch de fábrica restaurado.");
      } catch(e) { message(e.message); }
    }));
    box.append(addRow);
  }
  let lastValues = null;
  function render(values) {
    if (!graph) return;
    if (values) lastValues = values;
    el("hy-story").textContent = patches[patch] + " combina " + stories[patch] +
      " Editá las conexiones abajo. A y B llevan señal de audio, MOD modula el parámetro.";
    controls(lastValues); tools(); matrix(); wireEditor(); nodeEditor();
  }
}
