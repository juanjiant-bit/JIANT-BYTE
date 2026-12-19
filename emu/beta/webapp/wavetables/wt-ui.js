// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Juan Ignacio Antonucci (Juan Jiant)
//
// JIANT Studio, WAVETABLES: the page (index.html). The work is wt-core.js's; here: the source (a file, a drop, the
// microphone, a table), the controls, the drawings, the library (IndexedDB, 8 slots), the files out, and the preview:
// an AudioWorklet running wt-core.js's copy of WAVE's frame reader (the 8 grid frames built from the stored table,
// eng_wave.c's wf_map / wf_read), so what plays here is what the FM-1 will play.

import * as C from "./wt-core.js";

const $ = (id) => document.getElementById(id);

/* ---------------------------------------------------------------------------------------------------- words --- */
const EN = {
  nHome: "Home", nInstall: "Install", nEditor: "Editor", nScreen: "Screen", nEmu: "Emulator", nRec: "Record", nWt: "Wavetables",
  nPorts: "Other devices", tEmu: "Emulator", bConnect: "Connect", devNone: "Not connected", bRefresh: "Refresh", tUse: "In use",
  devHint: "Sending stops playback (a short gap while the flash is written). A slot a project uses: projects saved with another table there show \"U3 ?\" and play its formula.",
  devFm1: "ON THE FM-1", devEmu: "IN THE EMULATOR", devOk: "{n} · {v}", devTalk: "Connecting…", devOld: "{v}: this firmware has no user wavetables (BYTE v1.3b5 or later)",
  devNoMidi: "No MIDI with SysEx here: {e}", devNoFm1: "No FM-1 answered: connect it by USB (or pair it), then Connect.",
  devNoEmu: "No emulator answered: open the emulator (Studio › Emulator) in another tab and switch it ON.", devEmuOff: "The emulator is open but OFF: switch it ON.",
  sending: "Sending to {s}… {p}%", sent: "{n} is in {s} ({w}).", reading: "Reading {s}… {p}%", got: "{s} read from the {w}: loaded here.",
  devDel: "Delete {s} ({n}) on the {w}?", devDeleted: "{s} deleted on the {w}.", devRenamed: "Renamed on the {w}.", devMoved: "Moved on the {w}.",
  devRep: "{s} on the {w} holds {n}: replace it?", devInUse: "the music playing uses it", damaged: "DAMAGED", get: "GET", yes: "yes",
  wFm1: "FM-1", wEmu: "emulator", devErr: "{w}: {e}", devNoSlot: "The {w} has {n} slots (U1..U{n}): {s} stays in this library. Move it to U1..U{n} first.",
  eyebrow: "WAV to wavetable, in this browser",
  lede: "Turn any recording into a wavetable for WAVE, DRUM-W and FUNC's wt(). Nothing is uploaded to a server: the sound stays on this computer. Save your tables here, export them, and send them to the FM-1 or the emulator (its slots: U1..U6; this library keeps 8).",
  hSource: "Source", bLoad: "Load WAV", bRec: "Record mic", bStop: "Stop", bImport: "Import table", bDemo: "Demo sound",
  srcHint: "also: Serum .wav (2048 frames), single-cycle .wav, .jwt. Or drop a file here.",
  sPitch: "Pitch", sPeriod: "Period", sClarity: "Clarity", sRegion: "Region", sCycles: "Cycles",
  regionHint: "Drag across the waveform to choose the region; drag its edges to move them.",
  hSlice: "Slice", cCycle: "Cycle", vManual: "MANUAL", cLength: "Length", cSamples: "samples", cKeys: "Cycles taken", cFormat: "Format",
  vFormat: "32 x 8-BIT · 1 SLOT", cPick: "Pick", vEven: "EVEN", vChange: "BY CHANGE", cDc: "Remove DC", cLock: "Phase lock",
  cNorm: "Normalise", vTable: "TABLE", vFrame: "FRAME", cSmooth: "Smooth", cSoften: "Soften", cCurve: "8-bit curve", vLinear: "LINEAR",
  cGain: "Gain per frame", cShape: "Shape the error", cDither: "Dither", qErr: "8-bit error", qBand: "h1-20", qPlain: "plain 8-bit h1-20",
  hPreview: "Preview", p32: "32 frames", pLfo: "POS LFO", pRate: "Rate", pHarm: "Harmonics 1..32", pRows: "DRUM-W / wt() rows",
  pListen: "Listen to", vPlain: "PLAIN 8-BIT", vSmooth: "SMOOTHED", vRef: "16-BIT REF", pThrough: "Play through", vJs: "JS PREVIEW",
  vEmuWave: "EMULATOR WAVE", keysHint: "Keys A..K on this computer (Z X: octave), or MIDI", bMidi: "MIDI in",
  readerOk: "JS copy of WAVE's frame reader: the same 8 frames, the same bilinear read as the FM-1.",
  hOut: "Name, slot, save", cName: "Name", cSlot: "Slot", tSlot: "Slot", tName: "Name", tFormat: "Format", tSize: "Size",
  slotWarn: "Projects will name the slot: moving a table to another slot changes what projects that use it play. WAVE and DRUM-W reach U1..U6 (BYTE v1.4b3 on: six slots; a project that names U7 or U8 shows \"U7 ?\" and plays its formula).",
  bSave: "Save to library", bSendFm: "Send to FM-1", bSendEmu: "Send to emulator", bJwt: "Export .jwt", bWav: "Export .wav (Serum)",
  foot: "JIANT BYTE · free software (GPL-3.0) for the M-VAVE FM-1",
  frame: "FRAME", frameN: "FRAME {n} (NEIGHBOURS FAINT)", found: "{a} found, {b} taken", empty: "empty", free: "free", replace: "replace",
  lib: "LIBRARY {n} / 8 · IN THIS BROWSER", libMem: "LIBRARY {n} / 8 · THIS PAGE ONLY",
  noStore: "This browser keeps no storage here (a private window?): the library lasts until you close the page.",
  saved: "Saved in {s}.", loaded: "{s} loaded.", deleted: "{s} deleted.", renamed: "Renamed.", moved: "Moved.",
  confirmDel: "Delete {s} ({n}) from this browser's library?", confirmRep: "Replace {s} ({n})?", askName: "New name (12 characters):",
  noPitch: "No clear pitch here: choose MANUAL and type the cycle length, or another region.",
  badFile: "Could not read {f}: {e}", recNo: "No microphone: {e}", recOn: "Recording… (up to 10 s)",
  demo: "DEMO: SUNG AH TO OH (SYNTHESISED)", stored: "A stored table: shown and played as stored.",
  serum: "SERUM TABLE · {n} FRAMES OF {l}", single: "SINGLE CYCLE · {l} SAMPLES", jwt: ".JWT · {n} FRAMES · {b}-BIT",
  midiOn: "{n} input(s)", midiNo: "No MIDI here: {e}", nothing: "Load a sound first.", kb: "KB",
  fmtGain: "gain", fmtShaped: "shaped", fmtMu: "mu-law", up: "Up", down: "Down", ren: "REN", del: "DEL",
};
const ES = {
  nHome: "Inicio", nInstall: "Instalar", nEditor: "Editor", nScreen: "Pantalla", nEmu: "Emulador", nRec: "Grabar", nWt: "Wavetables",
  nPorts: "Otros equipos", tEmu: "Emulador", bConnect: "Conectar", devNone: "Sin conectar", bRefresh: "Actualizar", tUse: "En uso",
  devHint: "Mandar para la reproducción (un corte breve mientras se escribe la flash). Una ranura que usa un proyecto: los proyectos guardados con otra tabla ahí muestran \"U3 ?\" y tocan su fórmula.",
  devFm1: "EN EL FM-1", devEmu: "EN EL EMULADOR", devOk: "{n} · {v}", devTalk: "Conectando…", devOld: "{v}: este firmware no tiene wavetables de usuario (BYTE v1.3b5 o posterior)",
  devNoMidi: "No hay MIDI con SysEx acá: {e}", devNoFm1: "Ningún FM-1 respondió: conectalo por USB (o emparejalo) y tocá Conectar.",
  devNoEmu: "Ningún emulador respondió: abrí el emulador (Studio › Emulador) en otra pestaña y encendelo.", devEmuOff: "El emulador está abierto pero APAGADO: encendelo.",
  sending: "Mandando a {s}… {p}%", sent: "{n} está en {s} ({w}).", reading: "Leyendo {s}… {p}%", got: "{s} leída del {w}: cargada acá.",
  devDel: "¿Borrar {s} ({n}) en el {w}?", devDeleted: "{s} borrada en el {w}.", devRenamed: "Nombre cambiado en el {w}.", devMoved: "Movida en el {w}.",
  devRep: "{s} en el {w} tiene {n}: ¿reemplazarla?", devInUse: "la música que suena la usa", damaged: "DAÑADA", get: "TRAER", yes: "sí",
  wFm1: "FM-1", wEmu: "emulador", devErr: "{w}: {e}", devNoSlot: "El {w} tiene {n} ranuras (U1..U{n}): {s} queda en esta biblioteca. Movela antes a U1..U{n}.",
  eyebrow: "De WAV a wavetable, en este navegador",
  lede: "Convertí cualquier grabación en una wavetable para WAVE, DRUM-W y wt() de FUNC. No se sube nada a ningún servidor: el sonido se queda en esta compu. Guardá tus tablas acá, exportalas y mandalas al FM-1 o al emulador (sus ranuras: U1..U6; esta biblioteca guarda 8).",
  hSource: "Fuente", bLoad: "Cargar WAV", bRec: "Grabar mic", bStop: "Parar", bImport: "Importar tabla", bDemo: "Sonido de prueba",
  srcHint: "también: .wav de Serum (cuadros de 2048), .wav de un ciclo, .jwt. O soltá un archivo acá.",
  sPitch: "Altura", sPeriod: "Período", sClarity: "Claridad", sRegion: "Región", sCycles: "Ciclos",
  regionHint: "Arrastrá sobre la onda para elegir la región; arrastrá sus bordes para moverlos.",
  hSlice: "Cortar", cCycle: "Ciclo", vManual: "MANUAL", cLength: "Largo", cSamples: "muestras", cKeys: "Ciclos tomados", cFormat: "Formato",
  vFormat: "32 x 8 BITS · 1 RANURA", cPick: "Elegir", vEven: "PAREJO", vChange: "POR CAMBIO", cDc: "Quitar DC", cLock: "Fijar fase",
  cNorm: "Normalizar", vTable: "TABLA", vFrame: "CUADRO", cSmooth: "Suavizar", cSoften: "Ablandar", cCurve: "Curva 8 bits", vLinear: "LINEAL",
  cGain: "Ganancia por cuadro", cShape: "Moldear el error", cDither: "Dither", qErr: "error 8 bits", qBand: "a1-20", qPlain: "8 bits simple a1-20",
  hPreview: "Escuchar", p32: "32 cuadros", pLfo: "LFO de POS", pRate: "Vel.", pHarm: "Armónicos 1..32", pRows: "Filas de DRUM-W / wt()",
  pListen: "Escuchar", vPlain: "8 BITS SIMPLE", vSmooth: "SUAVIZADO", vRef: "REF. 16 BITS", pThrough: "Tocar con", vJs: "VISTA JS",
  vEmuWave: "WAVE DEL EMULADOR", keysHint: "Teclas A..K de esta compu (Z X: octava), o MIDI", bMidi: "Entrada MIDI",
  readerOk: "Copia en JS del lector de cuadros de WAVE: los mismos 8 cuadros y la misma lectura bilineal que el FM-1.",
  hOut: "Nombre, ranura, guardar", cName: "Nombre", cSlot: "Ranura", tSlot: "Ranura", tName: "Nombre", tFormat: "Formato", tSize: "Tamaño",
  slotWarn: "Los proyectos nombran la ranura: mover una tabla a otra ranura cambia lo que suenan los proyectos que la usan. WAVE y DRUM-W llegan a U1..U6 (desde BYTE v1.4b3: seis ranuras; un proyecto que nombra U7 o U8 muestra \"U7 ?\" y toca su fórmula).",
  bSave: "Guardar en la biblioteca", bSendFm: "Mandar al FM-1", bSendEmu: "Mandar al emulador", bJwt: "Exportar .jwt", bWav: "Exportar .wav (Serum)",
  foot: "JIANT BYTE · software libre (GPL-3.0) para el M-VAVE FM-1",
  frame: "CUADRO", frameN: "CUADRO {n} (VECINOS TENUES)", found: "{a} encontrados, {b} tomados", empty: "vacía", free: "libre", replace: "reemplazar",
  lib: "BIBLIOTECA {n} / 8 · EN ESTE NAVEGADOR", libMem: "BIBLIOTECA {n} / 8 · SOLO ESTA PÁGINA",
  noStore: "Este navegador no guarda nada acá (¿ventana privada?): la biblioteca dura hasta que cierres la página.",
  saved: "Guardada en {s}.", loaded: "{s} cargada.", deleted: "{s} borrada.", renamed: "Nombre cambiado.", moved: "Movida.",
  confirmDel: "¿Borrar {s} ({n}) de la biblioteca de este navegador?", confirmRep: "¿Reemplazar {s} ({n})?", askName: "Nombre nuevo (12 caracteres):",
  noPitch: "Acá no hay una altura clara: elegí MANUAL y escribí el largo del ciclo, u otra región.",
  badFile: "No se pudo leer {f}: {e}", recNo: "Sin micrófono: {e}", recOn: "Grabando… (hasta 10 s)",
  demo: "PRUEBA: AH CANTADA A OH (SINTETIZADA)", stored: "Una tabla guardada: se muestra y suena tal como está.",
  serum: "TABLA DE SERUM · {n} CUADROS DE {l}", single: "UN CICLO · {l} MUESTRAS", jwt: ".JWT · {n} CUADROS · {b} BITS",
  midiOn: "{n} entrada(s)", midiNo: "Sin MIDI acá: {e}", nothing: "Primero cargá un sonido.", kb: "KB",
  fmtGain: "ganancia", fmtShaped: "moldeado", fmtMu: "mu-law", up: "Subir", down: "Bajar", ren: "NOM", del: "BOR",
};
let lang = "en";
const t = (k, v = {}) => String((lang === "es" ? ES : EN)[k] ?? EN[k] ?? k).replace(/\{(\w+)\}/g, (_, x) => v[x] ?? "");
function setLang(l) {
  lang = l === "es" ? "es" : "en";
  document.documentElement.lang = lang;
  document.querySelectorAll("[data-t]").forEach((e) => { e.textContent = t(e.dataset.t); });
  document.querySelectorAll(".langs button").forEach((b) => b.setAttribute("aria-pressed", String(b.dataset.lang === lang)));
  try { localStorage.setItem("jb-lang", lang); } catch (_) { /* no storage */ }
  $("recbtn").textContent = rec ? t("bStop") : t("bRec");
  renderAll();
}

/* --------------------------------------------------------------------------------------------------- state --- */
const S = {
  src: null,            // { kind: "audio"|"table"|"jwt", name, chip, x, rate, frames (table), jwt (parsed) }
  region: [0, 0],       // samples
  det: null,            // detectPeriod's
  cycle: "auto", manual: 400, keys: 32, pick: "even",
  dc: true, lock: true, norm: "table", smooth: 25, soften: 0,
  curve: 0, gain: true, shape: true, dither: false,
  frames: null, cycles: [], picked: [],
  enc: null, plain: null, ref: null, dw: null,
  listen: "smooth", pos: 57, lfo: 0, lfoRate: 10,
  lib: new Map(), store: "idb", slot: 0,
};
let rec = null;

/* ------------------------------------------------------------------------------------------- the processing --- */
function period() { return S.cycle === "manual" ? Math.max(8, +S.manual || 0) : S.det ? S.det.period : 0; }
function detect() {
  const s = S.src;
  if (!s || s.kind !== "audio") { S.det = null; return; }
  S.det = C.detectPeriod(s.x, s.rate, { from: S.region[0], to: S.region[1] });
  if (S.cycle === "auto" && S.det.period) { S.manual = Math.round(S.det.period * 10) / 10; $("manlen").value = S.manual; }
}
function process() {
  const s = S.src;
  S.frames = null; S.cycles = []; S.picked = [];
  if (!s) return;
  const o = { removeDc: S.dc, phaseLock: S.lock, normalise: S.norm, smooth: S.smooth / 100, soften: S.soften / 100, keys: S.keys, pick: S.pick };
  if (s.kind === "audio") {
    const P = period();
    if (P >= 8) {
      const r = C.framesFromAudio(s.x, P, S.region[0], S.region[1], o);
      S.frames = r.frames; S.cycles = r.cycles; S.picked = r.picked;
    }
  } else if (s.kind === "table") {
    S.frames = C.buildFrames(s.frames.map(C.frameHarmonics), o);
  } else if (s.kind === "jwt") {
    const d = C.decodeTable(s.jwt);
    S.frames = Array.from({ length: s.jwt.frames }, (_, j) => Float64Array.from(d.subarray(j * C.N, (j + 1) * C.N), (v) => v / C.FULL));
  }
  encode();
}
function encode() {
  S.enc = S.plain = S.ref = S.dw = null;
  if (!S.frames) return;
  const s = S.src;
  if (s.kind === "jwt") {
    const j = s.jwt, dec = C.decodeTable(j);
    S.enc = { codes: j.codes, gains: j.gains, enc: j.enc, flags: j.flags, decoded: dec, bits: j.bits, err: null, nf: j.frames };
    S.plain = S.ref = S.enc; S.dw = j.dw;
  } else {
    S.enc = C.encodeTable(S.frames, { enc: S.curve, gain: S.gain, shape: S.shape, dither: S.dither });
    S.enc.nf = C.NF;
    S.plain = C.encodeTable(S.frames, { ...C.ENCODE_PLAIN, dither: true });
    S.ref = { decoded: C.referenceTable(S.frames) };
    S.dw = C.drumRows(S.frames);
  }
  sendTable();
}
let pending = 0;
function recompute(what = "process") {
  clearTimeout(pending);
  pending = setTimeout(() => {
    if (what === "detect") detect();
    if (what === "encode") encode(); else process();
    renderAll();
  }, 40);
}

/* ------------------------------------------------------------------------------------------------ sources --- */
function setAudio(name, x, rate, chip) {
  S.src = { kind: "audio", name, x, rate, chip };
  const a = Math.floor(x.length * 0.1), b = Math.ceil(x.length * 0.9);
  S.region = x.length / rate > 0.4 ? [a, b] : [0, x.length];
  detect();
  if (!S.det.period && S.cycle === "auto") say(t("noPitch"), true); else say("");
  const nm = C.cleanName(name.replace(/\.[^.]*$/, "").replace(/[_-]+/g, " "));
  if (nm) $("name").value = nm;
  process(); renderAll();
}
function setTable(name, frames, chip, x = null, rate = 44100) {
  S.src = { kind: "table", name, frames, chip, x, rate };
  S.region = [0, x ? x.length : 0];
  S.det = null;
  $("name").value = C.cleanName(name.replace(/\.[^.]*$/, "").replace(/[_-]+/g, " ")) || $("name").value;
  say(""); process(); renderAll();
}
function setJwt(name, j) {
  S.src = { kind: "jwt", name, jwt: j, chip: t("jwt", { n: j.frames, b: j.bits }) + " · " + j.name };
  S.det = null; S.region = [0, 0];
  $("name").value = j.name;
  say(t("stored")); process(); renderAll();
}
async function openFile(file, asTable = false) {
  const buf = new Uint8Array(await file.arrayBuffer());
  try {
    if (/\.jwt$/i.test(file.name) || (buf[0] === 0x4a && buf[1] === 0x57 && buf[2] === 0x54 && buf[3] === 0x31)) { setJwt(file.name, C.parseJwt(buf)); return; }
    let w = null;
    try { w = C.parseWav(buf); } catch (e) { if (asTable) throw e; }
    if (w) {
      const tb = C.tableFromWav(w, file.name);
      const info = `${file.name.toUpperCase()} · ${(w.rate / 1000).toFixed(1)} KHZ · ${w.float ? "FLOAT" : w.bits + "-BIT"}${w.channels > 1 ? " · STEREO" : ""} · ${(w.length / w.rate).toFixed(2)} S`;
      if (tb) setTable(file.name, tb.frames, (tb.kind === "serum" ? t("serum", { n: tb.count, l: tb.frameLen }) : t("single", { l: tb.frameLen })) + " · " + file.name.toUpperCase(), w.data, w.rate);
      else setAudio(file.name, w.data, w.rate, info);
      return;
    }
    const ac = new (window.AudioContext || window.webkitAudioContext)();
    const ab = await ac.decodeAudioData(buf.buffer.slice(0));
    ac.close();
    const x = new Float32Array(ab.length);
    for (let c = 0; c < ab.numberOfChannels; c++) { const d = ab.getChannelData(c); for (let i = 0; i < x.length; i++) x[i] += d[i] / ab.numberOfChannels; }
    setAudio(file.name, x, ab.sampleRate, `${file.name.toUpperCase()} · ${(ab.sampleRate / 1000).toFixed(1)} KHZ · ${(ab.length / ab.sampleRate).toFixed(2)} S`);
  } catch (e) { say(t("badFile", { f: file.name, e: e.message || e }), true); }
}
/* the demo: a sung AH turning to OH at 110.3 Hz (the mock's), synthesised */
function demo() {
  const rate = 44100, n = Math.round(rate * 2.4), x = new Float32Array(n), f0 = 110.3, TAU = 2 * Math.PI;
  const amps = new Float64Array(60);
  let ph = 0;
  for (let i = 0; i < n; i++) {
    const tt = i / rate, u = Math.min(1, tt / 2.2), vib = 1 + 0.004 * Math.sin(TAU * 5.2 * tt);
    ph += f0 * vib / rate;
    if ((i & 63) === 0) {
      const F1 = 730 * (1 - u) + 470 * u, F2 = 1090 * (1 - u) + 820 * u, F3 = 2440 * (1 - u) + 2400 * u;
      for (let h = 1; h < 60; h++) { const f = h * f0; amps[h] = Math.exp(-(((f - F1) / 110) ** 2)) + 0.55 * Math.exp(-(((f - F2) / 140) ** 2)) + 0.18 * Math.exp(-(((f - F3) / 200) ** 2)) + 0.12 / h; }
    }
    let s = 0;
    for (let h = 1; h < 60; h++) s += amps[h] * Math.sin(TAU * h * ph + 0.37 * h * h);
    const env = Math.min(1, tt / 0.08) * Math.min(1, (2.4 - tt) / 0.12);
    x[i] = 0.22 * s * env;
  }
  setAudio("VOX AH", x, rate, t("demo") + " · 44.1 KHZ · 2.40 S");
}

/* the microphone: a worklet that hands blocks back, up to 10 s */
async function recToggle() {
  if (rec) { rec.stop(); return; }
  try {
    const stream = await navigator.mediaDevices.getUserMedia({ audio: { echoCancellation: false, noiseSuppression: false, autoGainControl: false } });
    const ac = new (window.AudioContext || window.webkitAudioContext)();
    const code = `class R extends AudioWorkletProcessor{process(i){const c=i[0];if(c&&c[0])this.port.postMessage(c[0].slice(0));return true}}registerProcessor("wt-rec",R);`;
    const url = URL.createObjectURL(new Blob([code], { type: "text/javascript" }));
    await ac.audioWorklet.addModule(url);
    URL.revokeObjectURL(url);
    const src = ac.createMediaStreamSource(stream), node = new AudioWorkletNode(ac, "wt-rec"), chunks = [];
    let n = 0;
    const max = ac.sampleRate * 10;
    src.connect(node);
    rec = {
      stop() {
        node.port.onmessage = null; src.disconnect(); stream.getTracks().forEach((tr) => tr.stop()); ac.close();
        rec = null; $("recbtn").textContent = t("bRec"); $("recbtn").classList.remove("rec"); $("recmeter").hidden = true;
        const x = new Float32Array(n);
        let o = 0;
        for (const c of chunks) { x.set(c.subarray(0, Math.min(c.length, n - o)), o); o += c.length; }
        if (n > ac.sampleRate * 0.1) setAudio("MIC", x, ac.sampleRate, `MIC · ${(ac.sampleRate / 1000).toFixed(1)} KHZ · ${(n / ac.sampleRate).toFixed(2)} S`);
      },
    };
    node.port.onmessage = (e) => {
      const c = e.data;
      chunks.push(c); n += c.length;
      let p = 0;
      for (let i = 0; i < c.length; i++) p = Math.max(p, Math.abs(c[i]));
      $("recbar").style.width = `${Math.min(100, p * 100)}%`;
      $("rectime").textContent = `${(n / ac.sampleRate).toFixed(1)} s`;
      if (n >= max) rec && rec.stop();
    };
    $("recbtn").textContent = t("bStop"); $("recbtn").classList.add("rec"); $("recmeter").hidden = false;
    say(t("recOn"));
  } catch (e) { say(t("recNo", { e: e.message || e }), true); }
}

/* ------------------------------------------------------------------------------------------------- drawing --- */
const HEAT = ["#ff3b3b", "#ff7a1a", "#ffb21a", "#a77bff"];
function heat(u) {
  const k = Math.min(2.999, Math.max(0, u * 3)), i = Math.floor(k), f = k - i;
  const p = (h) => [1, 3, 5].map((o) => parseInt(h.slice(o, o + 2), 16));
  const a = p(HEAT[i]), b = p(HEAT[i + 1]);
  return `rgb(${a.map((v, j) => Math.round(v + (b[j] - v) * f)).join(",")})`;
}
function ctxOf(cv) {
  const r = cv.getBoundingClientRect(), dpr = Math.min(2, window.devicePixelRatio || 1);
  const w = Math.max(10, Math.round(r.width)), h = Math.max(10, Math.round(r.height));
  if (cv.width !== w * dpr || cv.height !== h * dpr) { cv.width = w * dpr; cv.height = h * dpr; }
  const g = cv.getContext("2d");
  g.setTransform(dpr, 0, 0, dpr, 0, 0);
  g.clearRect(0, 0, w, h);
  return { g, w, h };
}
const css = (v) => getComputedStyle(document.documentElement).getPropertyValue(v).trim();
/* the overview: the waveform (min/max columns), the region, the cycles taken, the time axis */
function drawOverview() {
  const { g, w, h } = ctxOf($("ov"));
  const s = S.src, mid = (h - 22) / 2, amp = mid - 4;
  g.strokeStyle = css("--axis"); g.lineWidth = 1;
  g.beginPath(); g.moveTo(0, h - 20.5); g.lineTo(w, h - 20.5); g.stroke();
  let x = null, rate = 44100;
  if (s && s.x) { x = s.x; rate = s.rate; }
  else if (s && s.kind === "jwt") { x = Float32Array.from(S.enc.decoded, (v) => v / 32768); rate = 128 * 10; }
  if (!x || !x.length) return;
  const n = x.length, cols = Math.floor(w);
  const r0 = S.region[0] / n * w, r1 = S.region[1] / n * w, hasRegion = s.kind === "audio";
  if (hasRegion) { g.fillStyle = "rgba(167,123,255,.13)"; g.fillRect(r0, 0, r1 - r0, h - 21); }
  g.fillStyle = "rgba(201,180,255,.85)";
  for (let c = 0; c < cols; c++) {
    const a = Math.floor(c * n / cols), b = Math.max(a + 1, Math.floor((c + 1) * n / cols));
    let lo = 1, hi = -1;
    for (let i = a; i < b; i += Math.max(1, (b - a) >> 6)) { const v = x[i]; if (v < lo) lo = v; if (v > hi) hi = v; }
    g.fillRect(c, mid - hi * amp, 1, Math.max(1, (hi - lo) * amp));
  }
  if (hasRegion) {
    g.strokeStyle = css("--warn"); g.lineWidth = 1.5;
    for (const k of S.picked) { const p = S.cycles[k] / n * w; g.beginPath(); g.moveTo(p, h - 31); g.lineTo(p, h - 21); g.stroke(); }
    g.strokeStyle = css("--acc"); g.lineWidth = 2; g.fillStyle = css("--acc");
    for (const p of [r0, r1]) { g.beginPath(); g.moveTo(p, 0); g.lineTo(p, h - 21); g.stroke(); g.fillRect(p - 4, mid - 10, 8, 20); }
    if (S.det && S.det.track.length > 1) {                    // the pitch track: clarity as a faint line on top
      g.strokeStyle = "rgba(107,255,158,.55)"; g.lineWidth = 1; g.beginPath();
      S.det.track.forEach((tr, i) => { const p = (tr.at + 1024) / n * w, y = 2 + (1 - tr.clarity) * 14; i ? g.lineTo(p, y) : g.moveTo(p, y); });
      g.stroke();
    }
  }
  g.fillStyle = css("--dim"); g.font = `10px ${css("--body")}`;
  const dur = n / rate, step = [0.01, 0.02, 0.05, 0.1, 0.2, 0.5, 1, 2, 5, 10, 30, 60].find((st) => st / dur * w >= 56) || 60;
  for (let tt = 0; tt <= dur + 1e-9; tt += step) {
    const p = tt / dur * w;
    if (p > w - 24) break;
    g.fillText(`${tt.toFixed(step < 0.1 ? 2 : step < 1 ? 1 : 0)}s`, p + 2, h - 6);
  }
}
const curTable = () => (S.listen === "plain" ? S.plain : S.listen === "ref" ? S.ref : S.enc);
const nfOf = () => (S.enc && S.enc.nf) || C.NF;
/* the frame POS shows: the stored frame nearest (as FRAMES = STEP would), and POS as a stored-frame position */
const posFrame = () => (S.pos / 127) * (nfOf() - 1);
function drawStack() {
  const { g, w, h } = ctxOf($("stack"));
  if (!S.enc) return;
  const dec = S.enc.decoded, nf = nfOf(), sel = Math.round(posFrame());
  const dx = w * 0.42 / nf, dy = -h * 0.42 / nf, fw = w * 0.5, fh = h * 0.42, x0 = w * 0.04, y0 = h * 0.62;
  for (let f = nf - 1; f >= 0; f--) {
    const ox = x0 + f * dx, oy = y0 + f * dy;
    g.beginPath();
    for (let i = 0; i <= C.N; i++) {
      const v = dec[f * C.N + (i % C.N)] / 32768, px = ox + i / C.N * fw, py = oy - v * fh * 0.5;
      i ? g.lineTo(px, py) : g.moveTo(px, py);
    }
    g.lineTo(ox + fw, oy + fh * 0.5); g.lineTo(ox, oy + fh * 0.5); g.closePath();
    g.fillStyle = "#000"; g.fill();
    g.beginPath();
    for (let i = 0; i <= C.N; i++) {
      const v = dec[f * C.N + (i % C.N)] / 32768, px = ox + i / C.N * fw, py = oy - v * fh * 0.5;
      i ? g.lineTo(px, py) : g.moveTo(px, py);
    }
    g.strokeStyle = f === sel ? "#f2f0f7" : heat(f / (nf - 1 || 1)); g.lineWidth = f === sel ? 2.4 : 1.2; g.stroke();
  }
}
function drawFrame() {
  const { g, w, h } = ctxOf($("frame"));
  g.strokeStyle = css("--grid"); g.lineWidth = 1;
  for (let k = 1; k < 4; k++) { g.beginPath(); g.moveTo(k * w / 4, 0); g.lineTo(k * w / 4, h); g.stroke(); }
  g.strokeStyle = css("--axis"); g.beginPath(); g.moveTo(0, h / 2); g.lineTo(w, h / 2); g.stroke();
  const tb = curTable();
  if (!tb) return;
  const dec = tb.decoded, nf = nfOf(), sel = Math.round(posFrame());
  const line = (f, style, lw) => {
    g.beginPath();
    for (let i = 0; i < C.N; i++) { const px = 6 + i / (C.N - 1) * (w - 12), py = h / 2 - dec[f * C.N + i] / 32768 * (h / 2 - 8); i ? g.lineTo(px, py) : g.moveTo(px, py); }
    g.strokeStyle = style; g.lineWidth = lw; g.stroke();
  };
  for (const f of [sel - 1, sel + 1]) if (f >= 0 && f < nf) line(f, "rgba(167,123,255,.35)", 1.2);
  line(sel, "#f2f0f7", 2.2);
  const hc = ctxOf($("harm"));
  const H = C.frameHarmonics(Float64Array.from(dec.subarray(sel * C.N, (sel + 1) * C.N), (v) => v / 32768));
  const mags = Array.from({ length: 32 }, (_, k) => Math.hypot(H.re[k + 1], H.im[k + 1]));
  const top = Math.max(1e-6, ...mags), bw = hc.w / 32;
  mags.forEach((m, k) => {
    const db = Math.max(0, 1 + 20 * Math.log10(m / top) / 54), bh = db * (hc.h - 4);
    hc.g.fillStyle = heat(k / 40); hc.g.fillRect(k * bw + 1, hc.h - bh, bw - 2, bh);
  });
}
function drawRows() {
  for (let r = 0; r < 4; r++) {
    const { g, w, h } = ctxOf($(`dw${r}`));
    if (!S.dw) continue;
    g.beginPath();
    for (let i = 0; i <= 32; i++) { const px = 4 + i / 32 * (w - 8), py = h / 2 - S.dw[r * 33 + i] / 128 * (h / 2 - 4); i ? g.lineTo(px, py) : g.moveTo(px, py); }
    g.strokeStyle = "#ff7a1a"; g.lineWidth = 1.6; g.stroke();
  }
}
function thumb(cv, dec, nf) {
  const { g, w, h } = ctxOf(cv);
  for (let f = nf - 1; f >= 0; f -= Math.max(1, nf >> 3)) {
    g.beginPath();
    for (let i = 0; i < C.N; i += 2) { const px = 4 + f * (w * 0.3 / nf) + i / C.N * w * 0.6, py = h * 0.7 - f * (h * 0.4 / nf) - dec[f * C.N + i] / 32768 * h * 0.28; i ? g.lineTo(px, py) : g.moveTo(px, py); }
    g.strokeStyle = heat(f / (nf - 1 || 1)); g.lineWidth = 1; g.stroke();
  }
}

/* ------------------------------------------------------------------------------------------------- render --- */
const fmtDb = (v) => (Number.isFinite(v) ? `${v.toFixed(1)} DB` : "--");
function renderStats() {
  const s = S.src, d = S.det;
  const audio = s && s.kind === "audio";
  $("sPitch").textContent = audio && d && d.f0 ? `${C.noteName(d.f0)} ${d.f0.toFixed(1)} HZ` : "--";
  $("sPeriod").textContent = audio ? `${period().toFixed(1)} SMP${S.cycle === "manual" ? " (M)" : ""}` : "--";
  $("sClarity").textContent = audio && d ? d.clarity.toFixed(2) : "--";
  $("sRegion").textContent = audio ? `${(S.region[0] / s.rate).toFixed(2)} - ${(S.region[1] / s.rate).toFixed(2)} S` : "--";
  $("sCycles").textContent = audio ? t("found", { a: S.cycles.length, b: S.picked.length }).toUpperCase() : "--";
  $("srcchip").textContent = s ? s.chip : "—";
  $("srcchip").title = s ? s.chip : "";
  const stored = s && s.kind === "jwt";
  $("slicefs").disabled = !audio;
  $("procfs").disabled = stored;
  $("manlab").hidden = S.cycle !== "manual";
  const e = S.enc && S.enc.err, p = S.plain && S.plain.err;
  $("qerr").textContent = e ? fmtDb(e.total) : "--";
  $("qband").textContent = e ? fmtDb(e.band) : "--";
  $("qplain").textContent = p && !stored ? fmtDb(p.band) : "--";
}
function renderPos() {
  const nf = nfOf(), f = Math.round(posFrame());
  $("posv").textContent = `${Math.round(S.pos / 127 * 100)}% · ${t("frame")} ${f}`;
  $("framelab").textContent = t("frameN", { n: f });
  $("lfov").textContent = `${S.lfo}%`;
  $("lforv").textContent = `${(S.lfoRate / 10).toFixed(1)} Hz`;
  $("smoothv").textContent = `${S.smooth}%`;
  $("softenv").textContent = `${S.soften}%`;
  void nf;
}
function fmtOf(j) {
  const bits = j.bits || 8;
  return `${j.frames} x ${bits}-bit` + (j.flags & C.FL_GAIN ? ` · ${t("fmtGain")}` : "") + (j.flags & C.FL_SHAPED ? ` · ${t("fmtShaped")}` : "") + (j.enc === C.ENC_MULAW ? ` · ${t("fmtMu")}` : "");
}
function renderLib() {
  const used = [...S.lib.keys()].length;
  $("libchip").textContent = t(S.store === "idb" ? "lib" : "libMem", { n: used });
  $("secs").innerHTML = "";
  for (let i = 0; i < C.SLOTS; i++) { const b = document.createElement("i"); if (S.lib.has(i)) b.className = "u"; $("secs").append(b); }
  $("secs").append(` ${used} / ${C.SLOTS}`);
  const sel = $("slot");
  sel.innerHTML = "";
  for (let i = 0; i < C.SLOTS; i++) {
    const o = document.createElement("option"), e = S.lib.get(i);
    o.value = i; o.textContent = `U${i + 1} (${e ? t("replace") + ": " + e.name : t("free")})`;
    sel.append(o);
  }
  sel.value = S.slot;
  const tb = $("slots");
  tb.innerHTML = "";
  for (let i = 0; i < C.SLOTS; i++) {
    const e = S.lib.get(i), tr = document.createElement("tr");
    tr.className = (e ? "used" : "empty") + (i === S.slot ? " tgt" : "");
    if (!e) { tr.innerHTML = `<td class="u">U${i + 1}</td><td class="th"></td><td class="dim">${t("empty")}</td><td class="fmt"></td><td class="fmt"></td><td></td>`; tb.append(tr); tr.onclick = () => { S.slot = i; renderLib(); }; continue; }
    let j = null;
    try { j = C.parseJwt(e.jwt); } catch (_) { /* a bad record shows its name only */ }
    tr.innerHTML = `<td class="u">U${i + 1}</td><td class="th"><canvas></canvas></td><td class="nm"></td><td class="fmt dim"></td><td class="fmt dim"></td><td class="act"></td>`;
    tr.querySelector(".nm").textContent = e.name;
    tr.querySelectorAll(".fmt")[0].textContent = j ? fmtOf(j) : "?";
    tr.querySelectorAll(".fmt")[1].textContent = `${(e.jwt.length / 1024).toFixed(1)} ${t("kb")}`;
    const act = tr.querySelector(".act");
    const btn = (label, title, fn, cls = "") => { const b = document.createElement("button"); b.type = "button"; b.textContent = label; b.title = title; if (cls) b.className = cls; b.onclick = (ev) => { ev.stopPropagation(); fn(); }; act.append(b); return b; };
    btn("↑", t("up"), () => libSwap(i, i - 1)).disabled = i === 0;
    btn("↓", t("down"), () => libSwap(i, i + 1)).disabled = i === C.SLOTS - 1;
    btn(t("ren"), t("ren"), () => libRename(i));
    btn(".JWT", ".jwt", () => download(e.jwt, `${fileBase(e.name)}.jwt`, "application/octet-stream"));
    btn(t("del"), t("del"), () => libDelete(i), "del");
    tr.onclick = () => { S.slot = i; if (j) { setJwt(e.name, j); S.src.chip = `U${i + 1} · ` + S.src.chip; renderAll(); say(t("loaded", { s: `U${i + 1}` })); } };
    tb.append(tr);
    if (j) requestAnimationFrame(() => thumb(tr.querySelector("canvas"), C.decodeTable(j), j.frames));
  }
}
function renderSegs() {
  const set = (id, v) => $(id).querySelectorAll("button").forEach((b) => b.setAttribute("aria-pressed", String(b.dataset.v === String(v))));
  set("cycleseg", S.cycle); set("keyseg", S.keys); set("pickseg", S.pick); set("normseg", S.norm); set("curveseg", S.curve); set("abseg", S.listen);
}
function renderAll() {
  renderSegs(); renderStats(); renderPos();
  drawOverview(); drawStack(); drawFrame(); drawRows();
  renderLib(); renderDev();
}
function say(msg, err = false) { $("status").textContent = msg; $("status").classList.toggle("err", err); }

/* ------------------------------------------------------------------------------------------------ library --- */
let db = null;
function idb() {
  return new Promise((res, rej) => {
    try {
      const r = indexedDB.open("jiant-wavetables", 1);
      r.onupgradeneeded = () => r.result.createObjectStore("slots", { keyPath: "slot" });
      r.onsuccess = () => res(r.result);
      r.onerror = () => rej(r.error);
    } catch (e) { rej(e); }
  });
}
function tx(mode, fn) {
  return new Promise((res, rej) => {
    try {
      const x = db.transaction("slots", mode), st = x.objectStore("slots"), out = fn(st);
      x.oncomplete = () => res(out && out.result); x.onerror = () => rej(x.error); x.onabort = () => rej(x.error);
    } catch (e) { rej(e); }
  });
}
async function libOpen() {
  try {
    db = await idb();
    const all = await tx("readonly", (st) => st.getAll());
    for (const e of all || []) if (e.slot >= 0 && e.slot < C.SLOTS && e.jwt) S.lib.set(e.slot, { name: e.name, jwt: new Uint8Array(e.jwt) });
    S.store = "idb";
  } catch (_) { db = null; S.store = "mem"; say(t("noStore")); }
  const free = [...Array(C.SLOTS).keys()].find((i) => !S.lib.has(i));
  S.slot = free ?? 0;
}
async function libPut(slot, e) {
  S.lib.set(slot, e);
  if (db) try { await tx("readwrite", (st) => st.put({ slot, name: e.name, jwt: e.jwt })); } catch (_) { S.store = "mem"; say(t("noStore"), true); }
}
async function libDel(slot) {
  S.lib.delete(slot);
  if (db) try { await tx("readwrite", (st) => st.delete(slot)); } catch (_) { S.store = "mem"; }
}
async function libSwap(a, b) {
  if (b < 0 || b >= C.SLOTS) return;
  const ea = S.lib.get(a), eb = S.lib.get(b);
  if (ea) await libPut(b, ea); else await libDel(b);
  if (eb) await libPut(a, eb); else await libDel(a);
  if (S.slot === a) S.slot = b; else if (S.slot === b) S.slot = a;
  say(t("moved")); renderLib();
}
async function libRename(i) {
  const e = S.lib.get(i);
  const nm = C.cleanName(prompt(t("askName"), e.name) || "");
  if (!nm) return;
  const j = C.parseJwt(e.jwt);
  await libPut(i, { name: nm, jwt: C.makeJwt({ ...j, name: nm }) });
  say(t("renamed")); renderLib();
}
async function libDelete(i) {
  const e = S.lib.get(i);
  if (!confirm(t("confirmDel", { s: `U${i + 1}`, n: e.name }))) return;
  await libDel(i);
  say(t("deleted", { s: `U${i + 1}` })); renderLib();
}

/* -------------------------------------------------------------------------------------------------- output --- */
function currentJwt() {
  if (!S.enc) return null;
  const name = C.cleanName($("name").value) || "TABLE";
  if (S.src.kind === "jwt") { const j = S.src.jwt; return C.makeJwt({ ...j, name }); }
  const flags = S.enc.flags | (S.lock ? C.FL_PHASE : 0) | (S.norm === "frame" ? C.FL_FRAMENORM : 0);
  return C.makeJwt({ name, frames: C.NF, bits: 8, enc: S.enc.enc, flags, codes: S.enc.codes, gains: S.enc.gains, dw: S.dw });
}
const fileBase = (n) => (n || "table").trim().toLowerCase().replace(/[^a-z0-9]+/g, "-").replace(/^-|-$/g, "") || "table";
function download(bytes, name, type) {
  const url = URL.createObjectURL(new Blob([bytes], { type }));
  const a = document.createElement("a");
  a.href = url; a.download = name; document.body.append(a); a.click(); a.remove();
  setTimeout(() => URL.revokeObjectURL(url), 2000);
}

/* ------------------------------------------------------------------------- the FM-1 and the emulator (v1.3b5) --- */
/* the device's user wavetables (editor protocol 1.7, web/EDITOR_PROTOCOL.md: WT_LIST .. WT_GET) through fm1backup.js's
 * helpers (wtList, wtWrite, wtRead, wtOp): the FM-1 over Web MIDI (transfer.js's connection: its port, its INFO, one
 * request at a time), or the emulator open in another tab of this site (its channel "jiant-wt", emu/index.html) */
const BK = await import("./fm1backup.js").catch(() => import("../fm1backup.js"));
const D = { target: "fm1", side: null, list: null, busy: false, name: "", version: "", stat: ["devNone", {}], on: false };
const where = () => t(D.target === "emu" ? "wEmu" : "wFm1");
function emuSide(timeout = 5000) {
  const ch = new BroadcastChannel("jiant-wt"), wait = new Map();
  let id = 0;
  ch.onmessage = (e) => { const m = e.data || {}, w = wait.get(m.id); if (m.type === "rep" && w) { wait.delete(m.id); clearTimeout(w.tm); w.done(m); } };
  return {
    kind: "emu",
    close: () => ch.close(),
    request: ([cmd, args], o = {}) => new Promise((res, rej) => {
      const k = ++id, tm = setTimeout(() => { wait.delete(k); const e = new Error(t("devNoEmu")); e.timeout = true; rej(e); }, Math.max(o.timeout || 0, timeout));
      wait.set(k, { tm, done: (m) => (m.reply ? res(m.reply) : rej(new Error(m.error === "off" ? t("devEmuOff") : m.error || t("devNoEmu")))) });
      ch.postMessage({ type: "req", id: k, req: [cmd, ...args] });
    }),
  };
}
async function connect(target = D.target) {
  if (D.side) { try { D.side.close?.(); } catch (_) {} }
  D.side = null; D.list = null; D.target = target;
  devSay("devTalk");
  if (target === "emu") {
    const side = emuSide();
    const info = await side.request([1, []], { timeout: 3000 });
    D.version = String.fromCharCode(...info.slice(0, Math.max(0, info.indexOf(0)))) || "WEB"; D.name = t("wEmu");
    D.side = side;
  } else {
    let access;
    try { access = await navigator.requestMIDIAccess({ sysex: true }); } catch (e) { throw new Error(t("devNoMidi", { e: e.message || e })); }
    const X = await import("../../emu/transfer.js").catch(() => import("../emu/transfer.js"));
    let c;
    try { c = await X.sharedFM1(access, { fresh: true }); } catch (_) { throw new Error(t("devNoFm1")); }
    D.side = c.side; D.version = c.info.version; D.name = c.name;
  }
  try { D.list = await BK.wtList(D.side.request); }
  catch (e) { const s = D.side; D.side = null; try { s.close?.(); } catch (_) {} throw new Error(t("devOld", { v: D.version })); }
  devSay("devOk", { n: D.name, v: D.version }, true);
}
async function devList() { D.list = await BK.wtList(D.side.request); renderDev(); }
function devSay(k, v = {}, on = false) { D.stat = [k, v]; D.on = on; renderDev(); }
async function devJob(fn) {
  if (D.busy) return;
  D.busy = true; renderDev();
  try { await fn(); }
  catch (e) { say(t("devErr", { w: where(), e: e.message || e }), true); if (!D.side) devSay("devNone"); }
  finally { D.busy = false; renderDev(); }
}
async function ensure(target) {
  if (!D.side || D.target !== target) await connect(target);
}
async function sendTo(target) {
  const b = currentJwt();
  if (!b) { say(t("nothing"), true); return; }
  await devJob(async () => {
    await ensure(target);
    const s = `U${S.slot + 1}`, cur = D.list && D.list.slots[S.slot];
    /* (BYTE v1.4b3, JIANT FM) a device with fewer slots than this library (6 of 8): U7, U8 stay here */
    if (D.list && S.slot >= D.list.nslot) { say(t("devNoSlot", { w: where(), n: D.list.nslot, s }), true); return; }
    if (cur && cur.state && !confirm(t("devRep", { s, w: where(), n: cur.name || s }))) return;
    let done = 0;
    await BK.wtWrite(D.side.request, S.slot, b, (n) => { done += n; say(t("sending", { s, p: Math.round(done * 100 / b.length) })); });
    await devList();
    say(t("sent", { n: C.cleanName($("name").value) || "TABLE", s, w: where() }));
  });
}
function renderDev() {
  const box = $("devwrap"), l = D.list;
  $("devstat").textContent = t(D.stat[0], D.stat[1]);
  $("devled").className = "led" + (D.on && D.side ? "" : " off");
  $("tgtseg").querySelectorAll("button").forEach((b) => { b.setAttribute("aria-pressed", String(b.dataset.v === D.target)); b.disabled = D.busy; });
  for (const id of ["devbtn", "sendfm", "sendemu", "devrefresh"]) $(id).disabled = D.busy;
  box.hidden = !D.side || !l;
  if (box.hidden) return;
  $("devtitle").textContent = t(D.target === "emu" ? "devEmu" : "devFm1");
  $("devsecs").textContent = `${l.nsec - l.free} / ${l.nsec}`;
  const tb = $("devslots");
  tb.innerHTML = "";
  for (const s of l.slots) {
    const tr = document.createElement("tr"), u = `U${s.slot + 1}`;
    tr.className = (s.state ? "used" : "empty") + (s.state === 2 ? " bad" : "") + (s.slot === S.slot ? " tgt" : "");
    tr.innerHTML = `<td class="u">${u}</td><td class="nm"></td><td class="fmt dim"></td><td class="fmt dim"></td><td class="act"></td>`;
    tr.querySelector(".nm").textContent = !s.state ? t("empty") : s.state === 2 ? `${s.name || u} · ${t("damaged")}` : s.name || u;
    tr.querySelectorAll(".fmt")[0].textContent = s.state ? fmtOf({ frames: s.frames, bits: s.bits, flags: s.flags, enc: s.enc }) : "";
    tr.querySelectorAll(".fmt")[1].textContent = s.used ? t("yes") : "";
    if (s.used) tr.title = t("devInUse");
    const act = tr.querySelector(".act");
    const btn = (label, title, fn, cls = "") => { const b = document.createElement("button"); b.type = "button"; b.textContent = label; b.title = title; b.disabled = D.busy; if (cls) b.className = cls; b.onclick = (ev) => { ev.stopPropagation(); fn(); }; act.append(b); return b; };
    const other = (k) => l.slots[k];
    btn("↑", t("up"), () => devJob(async () => { await BK.wtOp(D.side.request, "move", s.slot, s.slot - 1); if (S.slot === s.slot) S.slot--; await devList(); say(t("devMoved", { w: where() })); })).disabled = D.busy || s.slot === 0 || (!s.state && !other(s.slot - 1).state);
    btn("↓", t("down"), () => devJob(async () => { await BK.wtOp(D.side.request, "move", s.slot, s.slot + 1); if (S.slot === s.slot) S.slot++; await devList(); say(t("devMoved", { w: where() })); })).disabled = D.busy || s.slot === l.nslot - 1 || (!s.state && !other(s.slot + 1).state);
    if (s.state) {
      btn(t("get"), t("get"), () => devJob(async () => {
        let done = 0;
        const r = await BK.wtRead(D.side.request, s.slot, (n) => { done += n; say(t("reading", { s: u, p: Math.round(done * 100 / (256 + s.frames * 128)) })); });
        const j = C.parseJwt(r);
        setJwt(j.name || u, j); S.src.chip = `${u} · ${t(D.target === "emu" ? "wEmu" : "wFm1")} · ` + S.src.chip;
        $("name").value = j.name; renderAll(); say(t("got", { s: u, w: where() }));
      })).disabled = D.busy || s.state !== 1;
      btn(t("ren"), t("ren"), () => {
        const nm = C.cleanName(prompt(t("askName"), s.name) || "");
        if (nm) devJob(async () => { await BK.wtOp(D.side.request, "rename", s.slot, nm); await devList(); say(t("devRenamed", { w: where() })); });
      });
      btn(t("del"), t("del"), () => {
        if (confirm(t("devDel", { s: u, n: s.name || u, w: where() })))
          devJob(async () => { await BK.wtOp(D.side.request, "delete", s.slot); await devList(); say(t("devDeleted", { s: u, w: where() })); });
      }, "del");
    }
    tr.onclick = () => { S.slot = s.slot; renderLib(); renderDev(); };
    tb.append(tr);
  }
}

/* ---------------------------------------------------------------------------------------- the preview synth --- */
/* the worklet: wt-core.js's userFrame / userGrid / buildGrid / wfMap / wfRead / blockRamp, by their source; a block of
 * 32 samples (FVM_BLK) at a time as wave_render_x: POS from the last sample's to this one's, the grid frames rebuilt
 * when the span POS moves through changes (wave_block's grid: one frame at rest, eight across an LFO's span) */
function workletSource() {
  const fns = [C.userFrame, C.userGrid, C.buildGrid, C.wfMap, C.wfRead, C.blockRamp].map((f) => f.toString()).join("\n");
  return `const N = 128; const clamp = (v, lo, hi) => (v < lo ? lo : v > hi ? hi : v);
${fns}
class WtVoice extends AudioWorkletProcessor {
  constructor() {
    super();
    this.dec = null; this.nf = 32; this.base = 0; this.depth = 0; this.rate = 1; this.lfo = 0;
    this.grid = null; this.F = null; this.key = ""; this.voices = [];
    this.W = new Uint32Array(32); this.y = new Int32Array(32);
    this.port.onmessage = (e) => {
      const m = e.data;
      if (m.type === "table") { this.dec = m.dec; this.nf = m.nf; this.key = ""; }
      else if (m.type === "pos") { this.base = m.base; this.depth = m.depth; this.rate = m.rate; }
      else if (m.type === "on") { this.voices = this.voices.filter((v) => v.note !== m.note); if (this.voices.length > 7) this.voices.shift();
        this.voices.push({ note: m.note, ph: 0, inc: Math.round(440 * Math.pow(2, (m.note - 69) / 12) / sampleRate * 4294967296) >>> 0, env: 0, rel: false, p0: -1 }); }
      else if (m.type === "off") { for (const v of this.voices) if (v.note === m.note) v.rel = true; }
      else if (m.type === "alloff") { for (const v of this.voices) v.rel = true; }
    };
  }
  process(_, outputs) {
    const out = outputs[0][0], n = out.length;
    out.fill(0);
    if (!this.dec || !this.voices.length) { if (outputs[0][1]) outputs[0][1].set(out); return true; }
    for (let o = 0; o < n; o += 32) {
      const k = Math.min(32, n - o);
      const span = this.depth * (127 << 8), lo = clamp(this.base - span, 0, 127 << 8), hi = clamp(this.base + span, 0, 127 << 8);
      const key = this.base + ":" + lo + ":" + hi;
      if (key !== this.key) { this.grid = userGrid(this.base, lo, hi); this.F = buildGrid(this.dec, this.nf, this.grid); this.key = key; }
      this.lfo += 2 * Math.PI * this.rate * k / sampleRate;
      const p1 = clamp(Math.round(this.base + span * Math.sin(this.lfo)), 0, 127 << 8);
      for (const v of this.voices) {
        for (let i = 0; i < k; i++) { this.W[i] = v.ph >>> 16; v.ph = (v.ph + v.inc) >>> 0; }
        const p0 = v.p0 < 0 ? p1 : v.p0;
        const r = blockRamp(this.grid, p0, p1, k);
        wfRead(this.F, this.W, k, r.fa, r.dfa, 0, this.y);
        v.p0 = p1;
        for (let i = 0; i < k; i++) {
          v.env = v.rel ? Math.max(0, v.env - 1 / (0.12 * sampleRate)) : Math.min(1, v.env + 1 / (0.004 * sampleRate));
          out[o + i] += this.y[i] / 65536 * 0.22 * v.env;
        }
      }
    }
    this.voices = this.voices.filter((v) => !(v.rel && v.env <= 0));
    if (outputs[0][1]) outputs[0][1].set(out);
    return true;
  }
}
registerProcessor("wt-voice", WtVoice);`;
}
let ac = null, node = null, starting = null;
async function audio() {
  if (node) { if (ac.state !== "running") await ac.resume(); return node; }
  if (starting) return starting;
  starting = (async () => {
    ac = new (window.AudioContext || window.webkitAudioContext)();
    const url = URL.createObjectURL(new Blob([workletSource()], { type: "text/javascript" }));
    await ac.audioWorklet.addModule(url);
    URL.revokeObjectURL(url);
    node = new AudioWorkletNode(ac, "wt-voice", { outputChannelCount: [2] });
    node.onprocessorerror = () => say("preview: the audio processor stopped", true);
    node.connect(ac.destination);
    sendTable(); sendPos();
    return node;
  })();
  return starting;
}
function sendTable() {
  if (!node) return;
  const tb = curTable();
  if (tb) node.port.postMessage({ type: "table", dec: Int16Array.from(tb.decoded), nf: nfOf() });
}
function sendPos() { if (node) node.port.postMessage({ type: "pos", base: S.pos << 8, depth: S.lfo / 100 / 2, rate: S.lfoRate / 10 }); }
const held = new Set();
async function noteOn(n) { if (!S.enc) { say(t("nothing"), true); return; } held.add(n); (await audio()).port.postMessage({ type: "on", note: n }); }
function noteOff(n) { held.delete(n); if (node) node.port.postMessage({ type: "off", note: n }); }
let octave = 0;
const KEYS = "awsedftgyhujk", keyNote = new Map();

/* ------------------------------------------------------------------------------------------------- wiring --- */
function seg(id, fn) {
  $(id).addEventListener("click", (e) => { const b = e.target.closest("button[data-v]"); if (b && !b.disabled) { fn(b.dataset.v); renderSegs(); } });
}
function wire() {
  document.querySelectorAll(".langs button").forEach((b) => { b.onclick = () => setLang(b.dataset.lang); });
  $("loadbtn").onclick = () => $("loadfile").click();
  $("importbtn").onclick = () => $("importfile").click();
  $("loadfile").onchange = (e) => { const f = e.target.files[0]; if (f) openFile(f); e.target.value = ""; };
  $("importfile").onchange = (e) => { const f = e.target.files[0]; if (f) openFile(f, true); e.target.value = ""; };
  $("recbtn").onclick = recToggle;
  $("demobtn").onclick = demo;
  addEventListener("dragover", (e) => { e.preventDefault(); document.body.classList.add("drag"); });
  addEventListener("dragleave", (e) => { if (!e.relatedTarget) document.body.classList.remove("drag"); });
  addEventListener("drop", (e) => { e.preventDefault(); document.body.classList.remove("drag"); const f = e.dataTransfer && e.dataTransfer.files[0]; if (f) openFile(f); });

  /* the region: drag its edges, or drag a new one */
  const ov = $("ov");
  let drag = null;
  const at = (e) => { const r = ov.getBoundingClientRect(); return Math.max(0, Math.min(1, (e.clientX - r.left) / r.width)); };
  ov.addEventListener("pointerdown", (e) => {
    const s = S.src;
    if (!s || s.kind !== "audio") return;
    const n = s.x.length, u = at(e) * n, w = ov.getBoundingClientRect().width, tol = 10 / w * n;
    if (Math.abs(u - S.region[0]) < tol) drag = { edge: 0 };
    else if (Math.abs(u - S.region[1]) < tol) drag = { edge: 1 };
    else { drag = { edge: 1, from: u }; S.region = [u, u]; }
    ov.setPointerCapture(e.pointerId);
  });
  ov.addEventListener("pointermove", (e) => {
    if (!drag) return;
    const n = S.src.x.length, u = Math.round(at(e) * n);
    if (drag.from !== undefined) S.region = [Math.min(drag.from, u), Math.max(drag.from, u)].map(Math.round);
    else { const r = [...S.region]; r[drag.edge] = u; S.region = [Math.min(r[0], r[1]), Math.max(r[0], r[1])]; }
    drawOverview(); renderStats();
  });
  const end = () => {
    if (!drag) return;
    drag = null;
    const s = S.src, min = Math.min(s.x.length, Math.max(2048, Math.ceil(period() * 2)));
    if (S.region[1] - S.region[0] < min) { const c = (S.region[0] + S.region[1]) / 2; S.region = [Math.max(0, Math.round(c - min / 2)), Math.min(s.x.length, Math.round(c + min / 2))]; }
    detect();
    if (!S.det.period && S.cycle === "auto") say(t("noPitch"), true); else say("");
    recompute();
  };
  ov.addEventListener("pointerup", end); ov.addEventListener("pointercancel", end);

  seg("cycleseg", (v) => { S.cycle = v; if (v === "auto") detect(); recompute(); });
  $("manlen").onchange = () => { S.manual = Math.max(8, Math.min(8192, +$("manlen").value || 400)); $("manlen").value = S.manual; recompute(); };
  seg("keyseg", (v) => { S.keys = +v; recompute(); });
  seg("pickseg", (v) => { S.pick = v; recompute(); });
  seg("normseg", (v) => { S.norm = v; recompute(); });
  seg("curveseg", (v) => { S.curve = +v; recompute("encode"); });
  seg("abseg", (v) => { S.listen = v; sendTable(); drawFrame(); });
  for (const [id, k] of [["dc", "dc"], ["lock", "lock"]]) $(id).onchange = () => { S[k] = $(id).checked; recompute(); };
  for (const [id, k] of [["gain", "gain"], ["shape", "shape"], ["dither", "dither"]]) $(id).onchange = () => { S[k] = $(id).checked; recompute("encode"); };
  for (const id of ["smooth", "soften"]) $(id).oninput = () => { S[id] = +$(id).value; renderPos(); recompute(); };
  $("pos").oninput = () => { S.pos = +$("pos").value; renderPos(); drawStack(); drawFrame(); sendPos(); };
  $("lfo").oninput = () => { S.lfo = +$("lfo").value; renderPos(); sendPos(); };
  $("lfor").oninput = () => { S.lfoRate = +$("lfor").value; renderPos(); sendPos(); };

  const pb = $("playbtn");
  pb.addEventListener("pointerdown", (e) => { pb.setPointerCapture(e.pointerId); noteOn(48 + 12 * octave); });
  for (const ev of ["pointerup", "pointercancel"]) pb.addEventListener(ev, () => noteOff(48 + 12 * octave));
  addEventListener("keydown", (e) => {
    if (e.repeat || e.metaKey || e.ctrlKey || e.altKey || /^(INPUT|SELECT|TEXTAREA)$/.test(document.activeElement && document.activeElement.tagName)) return;
    const k = e.key.toLowerCase();
    if (k === "z" || k === "x") { octave = Math.max(-3, Math.min(3, octave + (k === "z" ? -1 : 1))); pb.textContent = `▶ C${3 + octave}`; return; }
    const i = KEYS.indexOf(k);
    if (i >= 0) { e.preventDefault(); const n = 48 + 12 * octave + i; keyNote.set(k, n); noteOn(n); }
  });
  addEventListener("keyup", (e) => { const k = e.key.toLowerCase(); if (keyNote.has(k)) { noteOff(keyNote.get(k)); keyNote.delete(k); } });
  addEventListener("blur", () => { held.clear(); if (node) node.port.postMessage({ type: "alloff" }); });
  $("midibtn").onclick = async () => {
    try {
      const m = await navigator.requestMIDIAccess();
      const hook = () => { let c = 0; m.inputs.forEach((inp) => { c++; inp.onmidimessage = (ev) => { const [st, d1, d2] = ev.data, ty = st & 0xf0; if (ty === 0x90 && d2) noteOn(d1); else if (ty === 0x80 || (ty === 0x90 && !d2)) noteOff(d1); }; }); $("midistat").textContent = t("midiOn", { n: c }); };
      m.onstatechange = hook; hook();
    } catch (e) { $("midistat").textContent = t("midiNo", { e: e.message || e }); }
  };

  $("name").oninput = () => { const v = C.cleanName($("name").value); if (v !== $("name").value) $("name").value = v; };
  $("slot").onchange = () => { S.slot = +$("slot").value; renderLib(); };
  $("savebtn").onclick = async () => {
    const b = currentJwt();
    if (!b) { say(t("nothing"), true); return; }
    const e = S.lib.get(S.slot), name = C.cleanName($("name").value) || "TABLE";
    if (e && !confirm(t("confirmRep", { s: `U${S.slot + 1}`, n: e.name }))) return;
    await libPut(S.slot, { name, jwt: b });
    say(t("saved", { s: `U${S.slot + 1}` })); renderLib();
  };
  $("sendfm").onclick = () => sendTo("fm1");
  $("sendemu").onclick = () => sendTo("emu");
  $("devbtn").onclick = () => devJob(() => connect(D.target));
  $("devrefresh").onclick = () => devJob(devList);
  seg("tgtseg", (v) => { if (D.busy || v === D.target) return; if (D.side) { try { D.side.close?.(); } catch (_) {} } D.side = null; D.list = null; D.target = v; devSay("devNone"); });
  $("jwtbtn").onclick = () => { const b = currentJwt(); if (b) download(b, `${fileBase($("name").value)}.jwt`, "application/octet-stream"); else say(t("nothing"), true); };
  $("wavbtn").onclick = () => { if (!S.enc) { say(t("nothing"), true); return; } download(C.serumWav(S.enc.decoded, nfOf()), `${fileBase($("name").value)}.wav`, "audio/wav"); };
  let rz = 0;
  addEventListener("resize", () => { cancelAnimationFrame(rz); rz = requestAnimationFrame(renderAll); });
}

/* ---------------------------------------------------------------------------------------------------- start --- */
(async function start() {
  try { if (window.top !== window || new URLSearchParams(location.search).has("embed")) document.body.classList.add("embedded"); } catch (_) { document.body.classList.add("embedded"); }
  let l = "en";
  try { const q = new URLSearchParams(location.search).get("lang"); l = q || localStorage.getItem("jb-lang") || ((navigator.language || "").startsWith("es") ? "es" : "en"); } catch (_) { /* no storage */ }
  wire();
  await libOpen();
  lang = l === "es" ? "es" : "en";
  demo();
  setLang(lang);
  if (S.store !== "idb") say(t("noStore"));
})();
