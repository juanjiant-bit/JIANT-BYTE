// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Juan Ignacio Antonucci (Juan Jiant)
// MUTANT V4 golden reference: runs the <script> of docs/mutant/MUTANT-V4-Harmonic.html unchanged, against a stub
// DOM and a stub Web Audio graph, and drives its bass() ScriptProcessor by hand. Nothing of the algorithm is copied:
// what plays here is the approved HTML's own code (banks, patterns, gesture, read, the per-sample loop).
//   node tools/mutant/v4_golden.mjs HTML OUTDIR [sr=44100]
// writes OUTDIR/v4_banks.f32 (8 x 16 x 128), v4_patterns.f32 (12 x 64) and OUTDIR/<case>.f32 renders (pre-gain bass()
// output, the ScriptProcessor's samples) for the cases in tools/mutant/cases.json, plus a manifest.
import fs from 'node:fs';
import path from 'node:path';
import vm from 'node:vm';

const [html, outdir, srArg] = process.argv.slice(2);
const SR = +(srArg || 44100);
const src = fs.readFileSync(html, 'utf8');
const script = src.slice(src.indexOf('<script>') + 8, src.lastIndexOf('</script>'));
const cases = JSON.parse(fs.readFileSync(new URL('./cases.json', import.meta.url), 'utf8'));
fs.mkdirSync(outdir, { recursive: true });

// ---- stubs
const els = new Map();
function el(id) {
  if (!els.has(id)) els.set(id, { id, value: '0', textContent: '', children: [], style: {},
    append(...c) { this.children.push(...c); }, add(o) { this.children.push(o); }, addEventListener() {},
    setPointerCapture() {} });
  return els.get(id);
}
const document = {
  getElementById: el,
  createElement: () => { const e = { value: '', textContent: '', append() {}, addEventListener() {}, setPointerCapture() {} };
    // controls(): Object.assign(input,{id,...}) then label.append(input): register the input under its id
    return new Proxy(e, { set(t, k, v) { t[k] = v; if (k === 'id') els.set(v, t); return true; } }); },
};
let procs = [];
const param = () => ({ value: 0, setValueAtTime() {}, linearRampToValueAtTime() {}, setTargetAtTime() {},
  cancelScheduledValues() {}, exponentialRampToValueAtTime() {} });
const node = (x = {}) => Object.assign({ connect(n) { return n; }, disconnect() {}, start() {}, stop() {} }, x);
class AudioContext {
  constructor() { this.sampleRate = SR; this.currentTime = 0; this.destination = node(); }
  resume() {} createGain() { return node({ gain: param() }); }
  createDynamicsCompressor() { return node({ threshold: param(), ratio: param() }); }
  createConstantSource() { return node({ offset: param() }); }
  createScriptProcessor(n) { const p = node({ bufferSize: n, onaudioprocess: null }); procs.push(p); return p; }
  createOscillator() { return node({ frequency: param() }); } createBiquadFilter() { return node({ frequency: param(), Q: param() }); }
  createWaveShaper() { return node({}); } createBuffer(c, n) { return { getChannelData: () => new Float32Array(n) }; }
  createBufferSource() { return node({}); }
}
class Option { constructor(t, v) { this.text = t; this.value = v; } }
const ctx = { document, AudioContext, Option, Math, Float32Array, Array, Map, Object, Number, setTimeout() {},
  setInterval() {}, clearInterval() {}, console };
ctx.window = ctx; ctx.globalThis = ctx;
vm.createContext(ctx);
// expose the script's lexical bindings we need (let/const stay inside the script's scope otherwise)
vm.runInContext(script + '\n;globalThis.__v4={banks,patterns,P,names,pn,macros,bass,release,curve,gesture,read};', ctx);
const V = ctx.__v4;

// ---- tables as the HTML makes them
const B = new Float32Array(8 * 2048);
V.banks.forEach((b, k) => B.set(b, k * 2048));
fs.writeFileSync(path.join(outdir, 'v4_banks.f32'), Buffer.from(B.buffer));
const PT = new Float32Array(12 * 64);
V.patterns.forEach((p, k) => PT.set(p, k * 64));
fs.writeFileSync(path.join(outdir, 'v4_patterns.f32'), Buffer.from(PT.buffer));

// ---- renders: one bass() note per case, macros as the sliders hold them (0..1), changes at given times
const manifest = [];
for (const c of cases) {
  procs = [];
  // an <input type=range step=.01> holds its value on the step grid (HTML's value sanitization): the browser plays
  // P's .143 as .14, so the approved sound is the snapped one; the firmware's macros are 0..100, that same grid
  const snap = (x) => Math.round(x * 100) / 100;
  const set = (vals) => V.macros.forEach((m, i) => { el(m).value = String(snap(vals[i])); });
  set(c.preset ? V.P[c.preset] : c.macros);
  V.bass(c.note, 'k' + c.name);
  const p = procs[0];
  const n = Math.round(c.seconds * SR), out = new Float32Array(n);
  const buf = new Float32Array(512);
  const ev = { outputBuffer: { getChannelData: () => buf } };
  for (let o = 0; o < n; o += 512) {
    for (const ch of c.changes || []) if (Math.round(ch.at * SR) >= o && Math.round(ch.at * SR) < o + 512) {
      const i = V.macros.indexOf(ch.macro); el(V.macros[i]).value = String(snap(ch.value));
    }
    p.onaudioprocess(ev);
    out.set(buf.subarray(0, Math.min(512, n - o)), o);
  }
  V.release('k' + c.name);
  fs.writeFileSync(path.join(outdir, c.name + '.f32'), Buffer.from(out.buffer));
  let pk = 0, rms = 0; for (const x of out) { pk = Math.max(pk, Math.abs(x)); rms += x * x; }
  manifest.push({ name: c.name, note: c.note, n, peak: pk, rms: Math.sqrt(rms / n),
    macros: (c.preset ? V.P[c.preset] : c.macros).map(snap), changes: (c.changes || []).map((h) => ({ ...h, value: snap(h.value) })) });
}
fs.writeFileSync(path.join(outdir, 'manifest.json'), JSON.stringify({ sr: SR, presets: V.P, names: V.names,
  patterns: V.pn, macros: V.macros, cases: manifest }, null, 1));
// the same cases as plain text for the C tests: "name note n m0..m7 nchanges" then "sample macro value" lines; a
// change applies from the start of the 512-sample block that holds it (as the ScriptProcessor reads the sliders)
const txt = [];
for (const c of manifest) {
  txt.push([c.name, c.note, c.n, ...c.macros, c.changes.length].join(' '));
  for (const ch of c.changes) txt.push([Math.floor(Math.round(ch.at * SR) / 512) * 512, V.macros.indexOf(ch.macro), ch.value].join(' '));
}
fs.writeFileSync(path.join(outdir, 'cases.txt'), txt.join('\n') + '\n');
console.log(`v4 golden: ${manifest.length} renders at ${SR} Hz -> ${outdir}`);
