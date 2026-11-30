// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Juan Ignacio Antonucci (Juan Jiant)
// (generator panel) The formula generator's five engines, term by term (func-ui.js draws them): what each term is, what
// it does in words (Rioplatense Spanish, as the approved designs) and the text or the knobs it becomes. No DOM, nothing
// played here: the panel checks every text with the firmware's compiler (worklet.js formula-check) and plays it on the
// firmware (the preview instance). Node tests use it.
//   FUNC   (generator v2, gen2-core.js) a func{} program by sections: TIMBRE per part, RITMO, MELODÍA, ARMONÍA, fitted
//          into the engine's 64 instructions by tiers
//   BYTE   (generator v2) a MATH bytebeat (t, 8-bit integers) of one of seven families, up to 63 characters
//   FLOAT  (generator v2) a MATH floatbeat (w the note's phase in turns, t the samples) of one of eight families
//   WAVE   no text: the WAVE knobs (A and B, two of WAVE_BANK's 16 formulas, POS WARP AMT MIX DETUNE SUB) and the part's
//          LFO on SHP (the morph); the tables' formulas shown read-only
//   DRUM   no text: one DRUM-W pad of the kit (its tables A and B, POS, STRUCT, AMOUNT, RATIO, ENV, the body and the noise)
//   ENGINES[key]: { key, fam, label, limit, dialect, defaults(), gen(s, keep), derive(s) (FUNC, WAVE, DRUM), build(terms,
//                   act), plain(s), win(t, s), make(s, act, sr, single, secs), knobs(s, act) (WAVE / DRUM), famOf(s) }
import { rng } from "./func-gen.js";
import { GEN } from "./gen2-core.js";
import { FVM } from "./gen2-fvm.js";
export { GEN, FVM };

const pick = (r, a) => a[Math.floor(r() * a.length) % a.length];
export const clone = (o) => JSON.parse(JSON.stringify(o));
const TAU = Math.PI * 2;
const fr = (x) => x - Math.floor(x);
const sin1 = (x) => Math.sin(TAU * x);
const tri1 = (x) => 1 - 4 * Math.abs(fr(x + .25) - .5);
const saw1 = (x) => 2 * fr(x) - 1;
const sqr1 = (x) => fr(x) < .5 ? 1 : -1;
const sat = (x) => Math.tanh(x);
const hash = (n) => fr(Math.sin(n * 12.9898 + 78.233) * 43758.5453) * 2 - 1;
export const num = (v) => String(+(+v).toFixed(2)).replace(/^0\./, ".").replace(/^-0\./, "-.");
const comma = (s) => String(s).replace(".", ",");
export const msTxt = (samples, rate = 8000) => { const v = samples / rate * 1000; return v >= 1000 ? `${comma((v / 1000).toFixed(v >= 10000 ? 0 : 1))} s` : `${Math.round(v)} ms`; };
export const hzTxt = (f) => f >= 100 ? `${Math.round(f)} Hz` : `${comma(f.toFixed(1))} Hz`;
const pct = (v, top = 127) => `${Math.round(v / top * 100)} %`;
export const NOTE = ["C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"];

/* ================================================================== WAVE_BANK: the 16 formulas of WAVE and DRUM-W */
/* (firmware/src/eng_wave.c WAVE_BANK, as written: shown read-only; drawn here with JS of the same shape) */
export const WAVE_NAMES = ["SINE", "FM2", "FMR", "TRISY", "SAWSQ", "DRIVE", "RING", "FOLD", "ODD", "PULSE", "STEP", "BITS", "FORMT", "NOISE", "SINTR", "SATUR"];
export const WAVE_BANK = ["sin(w)", "sin(w+sin(w*2)*A*2)", "sin(w+sin(w*(1+floor(A*7)))*A)", "tri(w*(1+A*7))", "saw(w)*(1-A)+sqr(w)*A",
  "sat(sin(w)*(1+A*12))", "sin(w)*sin(w*(2+floor(A*6)))", "sin(sin(w)*(1+A*4))", "sin(w)+sin(w*3)*A/3+sin(w*5)*A/5+sin(w*7)*A/7",
  "(sqr(w)-sqr(w+A/2))/2", "sin(floor(w*(4+A*28))/(4+A*28))", "fix((int(w*256)^int(A*255))&255)/128-1", "sin(w*(1+A*15))*(1-saw(w))/2",
  "rnd(floor(w*(8+A*248)))", "sin(w)*(1-A)+tri(w*2)*A", "sat((sin(w)+sin(w*2+A))*(1+A*3))"];
export const WAVE_POS = ["nada: un seno puro", "el índice de un modulador 2:1: más brillo", "suben la relación y el índice: de suave a metálico",
  "un triángulo sincronizado hacia arriba", "de sierra a cuadrada", "cuánto se satura el seno", "con qué parcial se anilla", "cuántas veces se pliega",
  "crecen los parciales impares (hacia cuadrada)", "el ancho del pulso", "menos escalones hacia abajo", "el byte de la fase XOR el de POS",
  "un seno sincronizado en una ventana: formante", "un ciclo de ruido, más fino hacia arriba", "de seno a un triángulo una octava arriba", "dos parciales en fase, más saturados"];
const SHAPE_F = [
  (x) => sin1(x), (x, p) => sin1(x + sin1(x * 2) * p * 2), (x, p) => sin1(x + sin1(x * (1 + Math.floor(p * 7))) * p), (x, p) => tri1(x * (1 + p * 7)),
  (x, p) => saw1(x) * (1 - p) + sqr1(x) * p, (x, p) => sat(sin1(x) * (1 + p * 12)), (x, p) => sin1(x) * sin1(x * (2 + Math.floor(p * 6))),
  (x, p) => sin1(sin1(x) * (1 + p * 4)), (x, p) => (sin1(x) + sin1(x * 3) * p / 3 + sin1(x * 5) * p / 5 + sin1(x * 7) * p / 7) * .9,
  (x, p) => (sqr1(x) - sqr1(x + p / 2)) / 2, (x, p) => { const s = 4 + p * 28; return sin1(Math.floor(x * s) / s); },
  (x, p) => ((((fr(x) * 256) | 0) ^ ((p * 255) | 0)) & 255) / 128 - 1, (x, p) => sin1(x * (1 + p * 15)) * (1 - saw1(x)) / 2,
  (x, p) => hash(Math.floor(fr(x) * (8 + p * 248))), (x, p) => sin1(x) * (1 - p) + tri1(x * 2) * p, (x, p) => sat((sin1(x) + sin1(x * 2 + p)) * (1 + p * 3))];
export const shape = (f, x, p) => SHAPE_F[f & 15](fr(x), Math.max(0, Math.min(1, p)));

/* ================================================================== solo / mute */
/* what sounds: a muted term never; a "def" always (it defines what the others use); a voice soloed: only the soloed
   voices (mods likewise among mods) */
export function actFn(terms, ms) {
  const soloed = (k) => terms.some((t) => t.kind === k && ms[t.slot] && ms[t.slot].solo);
  const sv = soloed("voz"), sm = soloed("mod");
  return (slot) => {
    const t = terms.find((x) => x.slot === slot); if (!t) return false;
    const m = ms[slot] || {};
    if (m.mute) return false;
    if (t.kind === "def") return true;
    return (t.kind === "voz" ? sv : sm) ? !!m.solo : true;
  };
}
export const all = () => true;
const joinSegs = (segs) => segs.map((g) => g.d).join("");

/* ================================================================== FUNC (generator v2: by sections) */
/* the snapshot's params are gen2-core.js's FUNC plan (caos bpm root, the sections timbre ritmo melodia armonia, the
   locks: locks a section, rowLocks a row, partLocks a part) plus run (RUN al aplicar). Its terms come from the plan,
   fitted into the 64 instructions (GEN.fitFunc: tiers, never a part left out while a tier is left) */
export const RUN_NAMES = ["TRIG", "PLAY", "FREE"];
export const TIMB = Object.fromEntries(GEN.TIMBRES.map((t) => [t[0], t]));
export const PNAME = Object.fromEntries(GEN.PARTS);
export const ENVTXT = { PLUCK: "pluck (golpe y caída)", GATE: "gate (abre y corta)", PAD: "pad (crece y se apaga)" };
export const FILTXT = { ABIERTO: "abierto", CERRADO: "cerrado, oscuro", BARRIDO: "barrido por la envolvente", LFO: "movido por un LFO lento", LP: "LP de un polo de verdad" };
export const RATETXT = { .5: "una nota cada 2 tiempos", 1: "una nota por tiempo", 2: "corcheas", 4: "semicorcheas" };
const pctTxt = (v) => `${Math.round(v * 100)} %`;
export const progOf = (P) => GEN.PROGS.find((x) => x[0] === P.armonia.prog) || GEN.PROGS[0];
export function rhythmTxt(R) { return { RECTO: "en todos los pasos", EUCLID: `euclideano ${R.k}/${R.n}`, SINCOPA: `euclideano ${R.k}/${R.n} corrido (síncopa)`, DENSO: `densidad ${pctTxt(R.dens)} (al azar, fija)`, POLI3: "en 3 contra 4", POLI5: "5 contra 8" }[R.pat] || R.pat; }
export const funcDefaults = () => ({ ...GEN.funcDefaults(), run: 1, partLocks: {} });
function partWhy(p, P, info) {
  const T = P.timbre[p], M = P.melodia, H = P.armonia, R = P.ritmo;
  if (p === "drums") { const K = Object.fromEntries(GEN.KICKS), Sn = Object.fromEntries(GEN.SNARES), Ht = Object.fromEntries(GEN.HATS), kit = Object.fromEntries(GEN.KITS);
    return `Bombo ${K[R.kick]}${info.els.includes("snare") ? `, caja ${Sn[R.snare]}` : ""}${info.els.includes("hat") ? `, hats ${Ht[R.hat]}` : ""}. Kit ${T.kit}: ${kit[T.kit]}.`; }
  if (p === "acordes") return `Acordes de cuatro notas (chord()) sobre ${progOf(P)[1]}; ${ENVTXT[T.env]}${T.tim !== "SENO" ? `; timbre ${T.tim}: ${TIMB[T.tim][2]}` : ""}.`;
  const lead = p === "lead", t = TIMB[T.tim];
  const core = info.ph ? `${t[0]}: ${t[2]}` : `note() (sin fase propia: ${info.note || "presupuesto"})`;
  const seq = lead ? `${RATETXT[M.rate]} de la escala ${M.escala}, arpegio ${M.arp.toLowerCase()} de ${M.largo} notas${M.cyr ? "; el compás siguiente responde al revés" : ""}` : `${RATETXT[H.brate]}, ${(GEN.BASSES.find((b) => b[0] === H.bajo) || GEN.BASSES[0])[1]} de cada acorde`;
  return `${core}. Envolvente ${ENVTXT[T.env]}, filtro ${FILTXT[T.filt]}. ${seq}${R.pat !== "RECTO" ? `, ${rhythmTxt(R)}` : ""}.`;
}
/* the pieces of a part's text, explained (only those that are there) */
function partPieces(p, P, t) {
  const d = t.d + (t.fnDef || ""), info = t.info, out = [], has = (x) => x && d.includes(x);
  if (p === "drums") { for (const m of d.matchAll(/(kick|snare|hat)\([^()]*(?:\([^()]*\))*[^()]*\)/g)) out.push([m[0], { kick: "el bombo: su edad en tiempos vuelve a 0 y golpea", snare: "la caja", hat: "el hi-hat" }[m[1]]]); if (has("eu(")) out.push(["eu(", "eu(): el patrón de acción del firmware, dos euclideanos al azar combinados"]); if (has("floor(")) out.push(["floor(", "8BIT: pocos niveles"]); if (has("sqr(T*")) out.push(["sqr(T*", "METAL: por una cuadrada fija"]); return out; }
  if (info.tab) out.push([`"${info.tab}"`, `${info.notes.length} notas: ${info.notes.map(GEN.ivName).join(", ")}${info.ph ? " (razón x36: $ la tónica, H la octava)" : " (semitonos, '0' la tónica)"}`]);
  if (has("ph(")) out.push(["ph(", `la fase propia de la parte (un estado de 2): freq × la razón / ${p === "lead" ? 36 : 144}${has("*g") ? " × la armonía (g)" : ""}`]);
  if (t.fnDef) out.push([t.fnDef.split("=")[0], "fn: el timbre escrito una vez, z la fase (ph() corre una sola vez)"]);
  if (has("note(")) out.push(["note(", "el helper del firmware: altura en semitonos, edad, color"]);
  if (has("chord(")) out.push(["chord(n-60+h", "la raíz: la tecla una octava abajo más la armonía (h)"]);
  for (const g of ["*e", "*f"]) if (d.includes(g)) out.push([g.slice(1), "la envolvente compartida (una local)"]);
  const gm = d.match(/\((?:\(st>>\d\)|st|\(int\(bt\*4\)>>\d\)|int\(bt\*4\))[^()]*(?:%\d+<\d+|&255<\d+)\)|\(rnd\([^)]*\)&255<\d+\)/);
  if (gm) out.push([gm[0], `el ritmo: ${rhythmTxt(P.ritmo)}`]);
  if (has("lp(")) out.push(["lp(", "el LP de un polo: su corte sigue a la envolvente (usa un estado)"]);
  if (has("tri(bt/")) out.push(["tri(bt/", "el LFO: un triángulo en tiempos"]);
  return out;
}
const DEFNAME = { bt: "FRASE", st: "PASO", h: "ARMONÍA", g: "ARMONÍA (razones)", enve: "ENVOLVENTE", envf: "ENVOLVENTE 2" };
/* the fitted program's terms as the panel shows them: { slot, kind def|voz, d id fnDef (what GEN.textOfTerms joins),
   name, sec, show, short, why, pieces, locked } */
function funcTermsOf(P, f) {
  const H = P.armonia, semis = GEN.progSemis(H.prog, P.melodia.escala), L = H.cada * 4;
  return f.a.terms.map((t) => {
    if (t.kind === "def") {
      const base = { slot: t.slot, kind: "def", d: t.d, id: t.id, name: DEFNAME[t.slot] || t.slot.toUpperCase(), mute: "", show: t.d };
      if (t.slot === "bt") return { ...base, sec: "armonia", short: `una frase de ${L} tiempos`, why: `bt cuenta los tiempos y vuelve a 0 cada ${L} (${L / 4} compases: cuatro acordes de ${H.cada} tiempos).${t.d.includes("sin(") ? ` El swing corre las semicorcheas del medio de cada corchea (${pctTxt(P.ritmo.swing)}).` : ""}`, pieces: [["P%" + L, "los tiempos del transporte, en una frase"], ...(t.d.includes("sin(") ? [["sin(P*2%1*.5)", "el swing: una curva por corchea que atrasa su mitad"]] : [])] };
      if (t.slot === "st") return { ...base, sec: "ritmo", short: "la semicorchea", why: "st es la semicorchea dentro de la frase: el reloj de las tablas y de los patrones.", pieces: [["int(bt*4)", "cuatro pasos por tiempo"]] };
      if (t.slot === "h" || t.slot === "g") { const tb = t.d.match(/"[^"]*"/), adv = t.d.match(/st>>\d/);
        return { ...base, sec: "armonia", short: progOf(P)[1], why: `${progOf(P)[1]}: cada ${H.cada} tiempos todo lo armónico se corre ${semis.join(", ")} semitonos${t.slot === "g" ? " (como razones, para las partes con fase propia)" : ""}.`, pieces: [...(tb ? [[tb[0], semis.map((x) => `${NOTE[(x + P.root) % 12]}`).join(" → ")]] : []), [adv ? adv[0] : "[…]", `avanza uno cada ${H.cada} tiempos`]] }; }
      return { ...base, sec: "timbre", short: "una envolvente compartida", why: "Una envolvente que usan dos partes (o el filtro y el volumen): se calcula una vez.", pieces: [[t.d.split("=")[1], "de 1 a 0 en cada nota"]] };
    }
    const tim = t.slot === "drums" ? P.timbre.drums.kit : P.timbre[t.slot].tim, info = t.info;
    return { slot: t.slot, kind: "voz", d: t.d, fnDef: t.fnDef || "", show: (t.fnDef ? t.fnDef + " " : "") + t.d, name: `${PNAME[t.slot]} · ${tim}`, sec: "timbre",
      locked: !!(P.partLocks || {})[t.slot], short: `${PNAME[t.slot].toLowerCase()} ${tim.toLowerCase()}`, ph: !!info.ph,
      why: partWhy(t.slot, P, info) + (info.note ? ` (${info.note}.)` : ""), pieces: partPieces(t.slot, P, t) };
  });
}
const TIER_TXT = { lead: ["", "filtro fijo", "sin patrón de ritmo", "note() en vez de su fase", "afuera"], bajo: ["", "filtro fijo", "sin patrón de ritmo", "note() en vez de su fase", "afuera"], acordes: ["", "sin su timbre", "afuera"], drums: ["", "sin el carácter del kit", "patrones simples", "sin caja", "solo bombo", "afuera"] };
/* a snapshot's render for the drawings (the scope at rest, the term cards): the JS port; what plays is the firmware */
function renderMake(text, secs, opt, sr) {
  const buf = text ? GEN.render(text, Math.max(.02, secs || 1), opt) : null;
  if (!buf) return null;
  const k = 22050 / sr;
  return (i) => { const v = buf[Math.floor(i * k)]; return v == null ? 0 : v * 1.4; };
}
const ENG_FUNC = {
  key: "FUNC", fam: "FUNC", label: "FUNC", limit: 255, dialect: "P: tiempos · n, freq: la tecla · ph() lp(): estados",
  defaults: funcDefaults,
  /* a first snapshot: the plan generated from the defaults with the snapshot's seed */
  gen(s) { s.params = { ...GEN.generateFunc(s.params, s.seed, Object.keys(GEN.SECTIONS), [], 12).P, run: s.params.run ?? 1 }; this.derive(s); },
  derive(s) {
    const P = s.params; P.partLocks = P.partLocks || {}; P.locks = P.locks || {}; P.rowLocks = P.rowLocks || {};
    const f = GEN.fitFunc(P);
    s.fit = { tiers: f.tiers, dropped: f.dropped, steps: f.steps, n: f.c.n };
    s.terms = funcTermsOf(P, f);
    for (const t of s.terms) if (t.kind === "def") t.locked = !!P.locks[t.sec];
    const tiers = Object.entries(f.tiers).map(([p, t]) => p === "swing" ? "sin swing" : `${PNAME[p] || p}: ${TIER_TXT[p][t]}`);
    s.notes = [];
    if (tiers.length) s.notes.push(`Para entrar en 64 instrucciones bajó: ${tiers.join(", ")}.`);
    if (f.dropped.length) s.notes.push(`Quedó afuera: ${f.dropped.map((p) => PNAME[p]).join(", ")}.`);
    s.warn = "";
  },
  build: (terms, act) => GEN.textOfTerms(terms, act),
  make(s, act, sr, single, secs) { return renderMake(joinSegs(this.build(s.terms, act)), secs, { bpm: s.params.bpm, note: 60 + s.params.root }, sr); },
  win: (t, s) => t && t.kind === "def" ? 0 : (t ? 60 / s.params.bpm * 4 : 60 / s.params.bpm * 8),
  plain(s) {
    const P = s.params, bits = [];
    for (const t of s.terms) if (t.kind === "voz") { const p = t.slot, T = P.timbre[p];
      bits.push(`${PNAME[p]} ${p === "drums" ? `kit ${T.kit.toLowerCase()}, bombo ${P.ritmo.kick.toLowerCase()}` : `${(t.ph || p === "acordes" ? T.tim : "note()").toLowerCase()} ${T.env.toLowerCase()}${p === "lead" ? `, ${P.melodia.arp.toLowerCase()} en ${RATETXT[P.melodia.rate]}` : p === "bajo" ? `, ${P.armonia.bajo.toLowerCase()}` : ""}`}`); }
    return `${bits.join(" · ")}. En ${NOTE[P.root]} ${P.melodia.escala}, ${progOf(P)[1]}, ${P.bpm} BPM, RUN ${RUN_NAMES[P.run ?? 1]}.`;
  },
  famOf: (s) => GEN.sig(s.params).split("|")[0],
};

/* ================================================================== MATH · BYTE and FLOAT (generator v2: by families) */
/* params { fams (the families GENERAR picks from), caos, famLock, note (the preview's octave), bank: true (63 characters:
   MATH USER's own text takes no more, formula-api.h web_math_apply) }; the snapshot's fam and terms (voz: a voice and
   how it joins, mod: a wrap with # for what it wraps) */
export const FAMS = { BYTE: GEN.BYTE_FAM, FLOAT: GEN.FLOAT_FAM };
const famName = (eng, k) => (FAMS[eng].find((f) => f[0] === k) || [k, k])[1];
function mathEngine(eng) {
  return {
    key: eng, fam: "MATH", label: eng, limit: 63, dialect: eng === "BYTE" ? "t: muestras · enteros de 8 bits" : "w: fase de la nota en vueltas · t: muestras",
    defaults: () => ({ fams: FAMS[eng].map((f) => f[0]), caos: 30, famLock: false, note: 0, bank: true }),
    gen(s, keep = {}) { s.params.bank = true; const g = GEN.genMath(eng, s.params, s.seed, keep, s.avoid || []); delete s.avoid; this.set(s, g); },
    set(s, g) { s.fam = g.fam; s.terms = g.terms.map((t) => ({ ...clone(t), short: t.name.toLowerCase(), locked: !!t.locked })); s.notes = []; s.warn = ""; },
    build: (terms, act) => GEN.mathSegs(eng, terms, act),
    make(s, act, sr, single, secs) { return renderMake(joinSegs(this.build(s.terms, act)), secs, { note: 60 + 12 * (s.params.note || 0) }, sr); },
    win: (t) => t ? (t.kind === "mod" ? 2 : 1.2) : 2.5,
    plain(s) {
      const f = FAMS[eng].find((x) => x[0] === s.fam), v = s.terms.filter((t) => t.kind === "voz"), m = s.terms.filter((t) => t.kind === "mod");
      return `${f ? f[1] : s.fam}: ${f ? f[2] : ""}. ${v.map((t) => t.why).join(" ")} ${m.map((t) => t.why).join(" ")} ${eng === "BYTE" ? "t corre a 8 kHz en C4." : "Sobre una nota sostenida (w la fase en vueltas)."}`.replace(/\s+/g, " ").trim();
    },
    famOf: (s) => famName(eng, s.fam),
  };
}
const ENG_BYTE = mathEngine("BYTE"), ENG_FLOAT = mathEngine("FLOAT");
/* a term as the cards show it (a mod's # is what it wraps) */
export const shown = (t) => t.show || (t.kind === "mod" && t.d.includes("#") ? t.d.replace("#", "…") : t.d);

/* ================================================================== WAVE: the knobs, not a text */
export const WARP_NAMES = ["OFF", "SYNC", "BEND", "MIRROR", "QUANT", "FM", "SMEAR", "SKEW", "SHEPRD", "DISPRS"];
const WARP_HELP = ["la fase sin tocar", "la fase corre más rápido (×1 a ×8) y se reinicia con la nota: sync", "la fase se curva: la mitad del ciclo se corre",
  "la fase va y vuelve: la tabla se lee de ida y vuelta", "la fase en escalones (de 64 a 4 por ciclo): lo-fi", "B empuja la fase de A: FM entre tablas",
  "el nivel de cada armónico se corre a los de arriba (espectro)", "los armónicos estirados hacia arriba (espectro)", "los cuadros suben una octava en ronda: POS sin fin",
  "cada armónico se atrasa: un chirp por ciclo"];
const WARP_D = ["x=w", "x=w*(1+AMT*7)%1", "x=bend(w,.5-AMT*.45)", "x=mirror(w,1-AMT/2)", "x=int(w*S)/S", "x=w+b*AMT", "spec:smear(AMT)", "spec:skew(AMT)", "spec:shepard(AMT)", "spec:disperse(AMT)"];
/* the LFO's 128 rates (tools/gen_tables.py: 0.05 .. 40 Hz) */
export const lfoHz = (v) => 0.05 * 800 ** (v / 127);
export const lfoVal = (hz) => Math.max(0, Math.min(127, Math.round(127 * Math.log(hz / 0.05) / Math.log(800))));
export const MORPH_RATES = [0, .1, .25, .5, 1, 3];
/* the phase bent as eng_wave.c wave_warp (k 0..127); FM: b into A's phase; the spectral ones not drawn */
function warpX(mode, k, w, b) {
  const x = fr(w), a = k / 127;
  switch (mode) {
    case 1: return fr(x * (1 + a * 7));
    case 2: { const m = .5 - a * .45; return x < m ? x * .5 / m : .5 + (x - m) * .5 / (1 - m); }
    case 3: { const m = 1 - a * .5; return x < m ? x / m : (1 - x) / (1 - m); }
    case 4: { const s = 64 - Math.round(a * 60); return Math.floor(x * s) / s; }
    case 5: return x + b * a / 3;
  }
  return x;
}
const P_LRATE = 9, P_LWAVE = 10, P_LFADE = 12, P_LD_SHP = 15;   // (core.h's order: common parameters only grow before P_E0)
export const WAVE_PARAM_IDS = { P_LRATE, P_LWAVE, P_LFADE, P_LD_SHP };
function waveTerms(c) {
  const T = [], hz = c.rate, d = c.depth / 127, p = c.pos / 127;
  T.push({ slot: "mov", name: "MORPH (POS)", kind: "mod", d: hz ? `P=${num(p)}+${num(d)}*sin(T*${num(hz)})` : `P=${num(p)}`, short: hz ? `POS va y viene ±${Math.round(d * 100)} % a ${comma(num(hz))} Hz` : `POS quieto en ${pct(c.pos)}`,
    why: hz ? `El morph: el LFO de la pista mueve POS (LFO → SHP) entre ${Math.round(Math.max(0, p - d) * 100)} % y ${Math.round(Math.min(1, p + d) * 100)} %, y la tabla cambia de cuadro sin redibujar nada.` : "POS quieto: la tabla no se mueve. Subí el MORPH para recorrerla.",
    mute: "Muteado: POS quieto (LFO → SHP en 0).",
    pieces: [[`P=${num(p)}`, "POS: dónde estás en la tabla (la variable A de la fórmula)"], ...(hz ? [[`sin(T*${num(hz)})`, `el LFO de la pista a ${comma(num(hz))} Hz (su RATE) llevado a SHP: ±${c.depth}`]] : [])] });
  if (c.warp) { const dd = WARP_D[c.warp].replace("AMT", num(c.amt / 127));
    T.push({ slot: "warp", name: `WARP ${WARP_NAMES[c.warp]}`, kind: "mod", d: dd, short: `la fase con ${WARP_NAMES[c.warp]}`, why: `WARP ${WARP_NAMES[c.warp]}: ${WARP_HELP[c.warp]}. AMT ${pct(c.amt)}.`, mute: "Muteado: WARP OFF.", pieces: [[dd, WARP_HELP[c.warp]]] }); }
  T.push({ slot: "A", name: `A · ${WAVE_NAMES[c.A]}`, kind: "voz", d: `a=${WAVE_BANK[c.A]}`, short: `A es ${WAVE_NAMES[c.A]}`, why: `Tabla A, ${WAVE_NAMES[c.A]}: POS mueve ${WAVE_POS[c.A]}.`,
    pieces: [[WAVE_BANK[c.A], "la fórmula de la tabla A, como está en el firmware (de solo lectura)"], ["A", `en la fórmula A es POS: ${WAVE_POS[c.A]}`]] });
  T.push({ slot: "B", name: `B · ${WAVE_NAMES[c.B]}`, kind: "voz", d: `b=${WAVE_BANK[c.B]}`, short: `B es ${WAVE_NAMES[c.B]}`, why: `Tabla B, ${WAVE_NAMES[c.B]}: POS mueve ${WAVE_POS[c.B]}.`,
    pieces: [[WAVE_BANK[c.B], "la fórmula de la tabla B"], ["A", WAVE_POS[c.B]]] });
  T.push({ slot: "mix", name: "MIX", kind: "mod", d: `o=a+(b-a)*${num(c.mix / 127)}`, short: `${100 - Math.round(c.mix / 1.27)} % A y ${Math.round(c.mix / 1.27)} % B`, why: `MIX: de A a B. Ahora ${100 - Math.round(c.mix / 1.27)} % de A y ${Math.round(c.mix / 1.27)} % de B.`, mute: "Muteado: solo A.", pieces: [[`(b-a)*${num(c.mix / 127)}`, "cuánto de B entra"]] });
  if (c.sub) T.push({ slot: "sub", name: "SUB", kind: "voz", d: `+sin(w/2)*${num(c.sub / 127)}`, short: "un sub una octava abajo", why: `SUB: un seno una octava abajo, para el peso (${pct(c.sub)}).`, pieces: [["sin(w/2)", "la mitad de la fase: una octava abajo"]] });
  if (c.det) T.push({ slot: "det", name: "DETUNE", kind: "mod", d: `voces=3·±${num(c.det / 127)}`, short: "tres voces desafinadas", why: `DETUNE: la nota en tres voces abiertas alrededor de la tecla (${pct(c.det)}): más ancho.`, mute: "Muteado: una voz.", pieces: [[`±${num(c.det / 127)}`, "cuánto se abren las voces"]] });
  return T;
}
const ENG_WAVE = {
  key: "WAVE", fam: "WAVE", label: "WAVE", limit: 0, dialect: "cómo dibuja WAVE la tabla (no se escribe: se eligen las perillas)",
  defaults: () => ({ note: -1, char: "musical", cfg: { A: 1, B: 4, pos: 44, warp: 1, amt: 38, mix: 38, det: 0, sub: 50, rate: .25, depth: 38 } }),
  gen(s, keep) {
    const c = s.params.cfg, r = rng(s.seed * 23 + 9), ch = s.params.char || "musical";
    const shp = ch === "raro" ? WAVE_NAMES.map((_, i) => i) : ch === "sucio" ? [5, 7, 11, 6, 2, 13, 15, 10] : [0, 1, 4, 3, 8, 9, 14, 12, 15];
    if (!keep.A) c.A = pick(r, shp);
    if (!keep.B) c.B = pick(r, shp);
    if (!keep.mov) { c.pos = Math.round((r() * .8 + .1) * 127); c.rate = pick(r, MORPH_RATES); c.depth = Math.round((r() * .4 + .1) * 127); c.depth = Math.min(63, c.depth); }
    if (!keep.warp) { c.warp = pick(r, ch === "musical" ? [0, 0, 1, 2, 3] : ch === "sucio" ? [0, 1, 2, 3, 4, 5] : WARP_NAMES.map((_, i) => i)); c.amt = Math.round((r() * .7 + .1) * 127); }
    if (!keep.mix) c.mix = Math.round(r() * 127);
    if (!keep.sub) c.sub = r() < .5 ? 50 : 0;
    if (!keep.det) c.det = ch === "musical" ? 0 : r() < .3 ? Math.round(r() * 40) : 0;
    this.derive(s);
  },
  derive(s) { const old = Object.fromEntries((s.terms || []).map((t) => [t.slot, t.locked])); s.terms = waveTerms(s.params.cfg); s.terms.forEach((t) => t.locked = !!old[t.slot]); s.warn = ""; },
  build(terms) { const segs = []; terms.forEach((t, k) => { if (k && t.slot !== "sub") segs.push({ d: "; " }); segs.push({ d: t.d, s: t.slot }); }); return segs; },
  /* the knobs as the part takes them, solo / mute folded in (what ESCUCHAR plays and APLICAR "lo que suena" sets) */
  knobs(s, act = all) {
    const c = s.params.cfg, aOn = act("A"), bOn = act("B"), mOn = act("mix") || !aOn;
    const mix = !aOn && bOn ? 127 : !bOn ? 0 : mOn ? c.mix : 0;
    const movOn = act("mov") && c.rate > 0;
    return { engine: 13, e: [c.A, c.pos, act("warp") ? c.warp : 0, c.amt, c.B, mix, act("det") ? c.det : 0, act("sub") ? c.sub : 0],
             common: movOn ? [[P_LRATE, lfoVal(c.rate)], [P_LWAVE, 0], [P_LFADE, 0], [P_LD_SHP, c.depth]] : [[P_LD_SHP, 0]] };
  },
  table(c, p, act = all, n = 128) {
    const out = new Float32Array(n);
    for (let i = 0; i < n; i++) { const w = i / n; let b = shape(c.B, w, p); const x = act("warp") ? warpX(c.warp, c.amt, w, b) : w; const a = shape(c.A, x, p); if (act("warp") && c.warp !== 5) b = shape(c.B, x, p);
      const aa = act("A") ? a : null, bb = act("B") ? b : null; const m = act("mix") ? c.mix / 127 : 0;
      out[i] = aa != null && bb != null ? aa + (bb - aa) * m : aa != null ? aa : bb != null ? bb : 0; }
    return out;
  },
  make(s, act, sr) {
    const c = s.params.cfg, f0 = 261.63 * 2 ** (s.params.note || 0), d = c.depth / 127;
    return (i) => { const T = i / sr, w = T * f0; const p = act("mov") && c.rate ? Math.max(0, Math.min(1, c.pos / 127 + d * Math.sin(TAU * c.rate * T))) : c.pos / 127;
      let b = shape(c.B, w, p); const x = act("warp") ? warpX(c.warp, c.amt, w, b) : fr(w); const a = shape(c.A, x, p); if (act("warp") && c.warp !== 5) b = shape(c.B, x, p);
      const aOn = act("A"), bOn = act("B"), m = act("mix") ? c.mix / 127 : 0;
      let o = aOn && bOn ? a + (b - a) * m : aOn ? a : bOn ? b : 0;
      if (c.sub && act("sub")) o += Math.sin(TAU * w / 2) * c.sub / 127;
      return o * .45; };
  },
  win: (t) => t && t.slot === "mov" ? 8 : .012,
  plain(s) { return `${s.terms.map((t) => t.short).join(", ")}. WAVE dibuja esto una vez en 128 puntos, en hasta 8 cuadros a lo largo de POS, y todas las voces lo leen.`; },
};

/* ================================================================== DRUM-W: a pad of the kit, not a text */
export const PADS = ["BD", "SD", "CP", "CH", "OH", "TM", "RS", "CB"];
export const PAD_NOTE = [36, 38, 39, 42, 46, 45, 37, 49];   // (eng_drum.c DRUM_GM: each lane's own note)
export const PAD_NAME = { BD: "bombo", SD: "caja", CP: "palma", CH: "hat cerrado", OH: "hat abierto", TM: "tom", RS: "rim", CB: "cencerro" };
export const PAD_PAT = { BD: [0, 4, 8, 12], SD: [4, 12], CP: [4, 12], CH: [0, 2, 4, 6, 8, 10, 12, 14], OH: [2, 6, 10, 14], TM: [10, 13, 14], RS: [3, 7, 11, 15], CB: [2, 5, 10, 13] };
export const STRUCTS = [["MIX", "s=a*(1-AMT)+b*AMT", "A y B mezclados"], ["FM", "a=A(x+b*AMT,p)", "B empuja la fase de A (FM)"], ["RING", "s=a*(1-AMT+b*AMT)", "A por B: anillado, metálico"], ["SYNC", "a=A(x*(1+AMT*R)%1,p)", "A se reinicia más rápido: sync"], ["FOLD", "s=fold(a+b*AMT*4)", "A más B, plegado: más armónicos"]];
export const RATIOS = [[.5, "1/2"], [1, "1"], [1.41, "1,41"], [1.5, "1,5"], [2, "2"], [2.76, "2,76"], [3, "3"], [3.5, "3,5"], [4, "4"], [5.4, "5,4"], [7, "7"], [8, "8"]];
/* ui_dx.c DW_TYPE: the noise's colour (drumx_voice.c DWN_*) and DRUM-X's filter (DXF_*: LP 0, BP 1, HP 2) */
export const NOISE_TYPES = [["WHT HP", 0, 2], ["WHT BP", 0, 1], ["WHT LP", 0, 0], ["PNK BP", 1, 1], ["PNK LP", 1, 0], ["BRN LP", 2, 0], ["VIO HP", 3, 2], ["VIO BP", 3, 1], ["RES BP", 4, 1], ["RES HP", 4, 2]];
const FILT = ["pasabajos (oscuro)", "pasabanda (un pico, la caja)", "pasaaltos (brillo, los hats)"];
/* the firmware's units (drumx_voice.c): PITCH MIDI 24 + 3/4 a step; DECAY tau 3 ms .. 1.5 s; PMOD up to +4 octaves;
   COLOR the noise's cutoff 30 Hz .. 16 kHz */
export const DESTS = ["POS A", "POS B", "POS AB", "B AMT", "PITCH", "NOISE"];
export const dwHz = (v) => 440 * 2 ** ((24 + v * .75 - 69) / 12);
export const dwMs = (v) => 3 * 2 ** (v * 9 / 127);
export const dwCut = (v) => 30 * (16000 / 30) ** (v / 127);
export const dwOct = (v) => v / 127 * 4;
/* a pad as web_dw_pad's int32[31] (formula-api.h) <-> its fields */
const DW_KEYS = ["ta", "tb", "pos", "bpos", "str", "ratio", "bamt", "eatk", "edec", "eamt", "edst", "lrate", "lshp", "ldep", "ldst", "vel", "noise", "tick", "tlev", "gain"];
export function padFromArray(a) {
  const c = {}; DW_KEYS.forEach((k, i) => c[k] = a[i] | 0);
  c.mode = a[20] | 0; c.a = Array.from(a.slice(21, 26), (x) => x | 0); c.b = Array.from(a.slice(26, 31), (x) => x | 0);
  const f = (c.mode >> 2) & 3, ty = NOISE_TYPES.findIndex(([, n, ff]) => n === c.noise && ff === (f > 2 ? 1 : f));
  c.type = ty < 0 ? 0 : ty;
  return c;
}
export function padToArray(c) {
  const a = DW_KEYS.map((k) => c[k] | 0), [, n, f] = NOISE_TYPES[c.type] || NOISE_TYPES[0];
  a[16] = n;
  a.push((c.mode & ~0x0C) | f << 2, ...c.a, ...c.b);
  return a;
}
/* (no emulator yet: the factory kit's dw_lane_t, drumx_voice.c DW_DEF_KIT; the patches a plain middle) */
const DW_DEF = [[1, 0, 0, 0, 1, 0, 24, 0, 14, 108, 3, 0, 0, 64, 0, 72, 2, 6, 40, 92], [2, 13, 2, 60, 0, 4, 50, 0, 40, 98, 2, 0, 0, 64, 0, 84, 0, 4, 63, 70],
  [13, 11, 16, 60, 2, 5, 70, 0, 30, 88, 0, 90, 4, 76, 1, 64, 1, 0, 0, 110], [11, 13, 127, 100, 2, 10, 90, 0, 12, 48, 2, 0, 0, 64, 0, 90, 3, 5, 47, 64],
  [11, 9, 122, 90, 2, 9, 80, 10, 70, 58, 2, 70, 0, 72, 1, 90, 3, 5, 31, 64], [1, 0, 0, 0, 0, 0, 0, 0, 20, 80, 0, 0, 0, 64, 0, 72, 2, 6, 31, 104],
  [9, 6, 110, 70, 0, 6, 40, 0, 12, 64, 0, 0, 0, 64, 0, 80, 4, 1, 47, 64], [0, 2, 0, 50, 1, 5, 70, 0, 60, 30, 3, 40, 1, 70, 1, 72, 0, 3, 31, 48]];
const DX_DEF = [[40, 60, 60, 4, 40], [60, 30, 50, 60, 70], [70, 20, 45, 100, 60], [90, 0, 20, 110, 110], [90, 0, 55, 110, 110], [50, 40, 60, 5, 40], [80, 10, 20, 30, 80], [85, 0, 55, 0, 70]];
export const defaultKit = () => DW_DEF.map((d, i) => padFromArray([...d, [0, 4, 4, 8, 8, 0, 4, 4][i], ...DX_DEF[i], ...DX_DEF[i]]));
function drumTerms(pad, c) {
  const P = c.a, hz = dwHz(P[0]), oc = dwOct(P[1]), tau = dwMs(P[2]), nz = P[3], cut = dwCut(P[4]);
  const [stN, stD, stH] = STRUCTS[c.str], amt = c.bamt / 127, rat = RATIOS[c.ratio], ty = NOISE_TYPES[c.type], env = (c.eamt - 64) / 63;
  const la = ["SD", "CP"].includes(pad) ? "la" : "el";
  return [
    { slot: "body", name: "CUERPO", kind: "mod", d: `f=${Math.round(hz)}*2^(${num(oc)}*e)`, short: `${hzTxt(hz)}${P[1] ? ` con barrido de ${comma(num(oc))} oct.` : ""}`,
      why: `El cuerpo: ${la} ${PAD_NAME[pad]} suena a ${hzTxt(hz)}${P[1] ? ` y arranca ${comma(num(oc))} octavas más agudo (el "tuc" del golpe)` : ""}.`, mute: "Muteado: sin barrido (PMOD 0), afinación fija.",
      pieces: [[`${Math.round(hz)}`, `PITCH ${P[0]}: la afinación`], [`2^(${num(oc)}*e)`, `SWEEP (PMOD ${P[1]}): cuánto más agudo arranca`]] },
    { slot: "env", name: `ENV → ${DESTS[c.edst] || "POS"}`, kind: "mod", d: `p=${num(c.pos / 127)}${env >= 0 ? "+" : ""}${num(env)}*env`, short: env ? `el golpe mueve ${DESTS[c.edst]} ${env > 0 ? "+" : "−"}${Math.round(Math.abs(env) * 100)} %` : "la tabla quieta",
      why: env ? `Al golpe la envolvente del pad mueve ${DESTS[c.edst]} ${Math.round(Math.abs(env) * 100)} % y vuelve con su DECAY (${c.edec}): el ataque suena distinto que la cola.` : "ENV en el medio (64): el golpe no mueve nada.", mute: "Muteado: ENV en 64, nada se mueve con el golpe.",
      pieces: [[`p=${num(c.pos / 127)}`, "POS de reposo"], [`${num(env)}*env`, "ENV: el salto de POS al golpe (64 es nada)"]] },
    { slot: "A", name: `A · ${WAVE_NAMES[c.ta]}`, kind: "voz", d: `a=${WAVE_BANK[c.ta]}`, short: `A ${WAVE_NAMES[c.ta]}`, why: `Tabla A, ${WAVE_NAMES[c.ta]}: POS mueve ${WAVE_POS[c.ta]}.`,
      pieces: [[WAVE_BANK[c.ta], "su fórmula (la de WAVE, de solo lectura)"]] },
    { slot: "B", name: `B · ${WAVE_NAMES[c.tb]}`, kind: "voz", d: `b=${WAVE_BANK[c.tb]}`, short: `B ${WAVE_NAMES[c.tb]} ×${rat[1]}`, why: `Tabla B, ${WAVE_NAMES[c.tb]}, a ${rat[1]} veces la altura de A.`,
      pieces: [[WAVE_BANK[c.tb], "su fórmula"], [`×${rat[1]}`, "RATIO: B a esa relación de A (de 1/2 a 8)"]] },
    { slot: "st", name: `STRUCT ${stN}`, kind: "mod", d: stD.replace("AMT", num(amt)).replace("R", num(rat[0])), short: `unidos por ${stN}`, why: `STRUCT ${stN}: ${stH}. AMOUNT ${pct(c.bamt)}.`, mute: "Muteado: A y B mezclados mitad y mitad.",
      pieces: [[stD.replace("AMT", num(amt)).replace("R", num(rat[0])), stH]] },
    { slot: "noise", name: "RUIDO", kind: "voz", d: `n=${ty[0].replace(" ", "_")}(${Math.round(cut)})*${num(nz / 127)}`, short: nz ? `ruido ${ty[0]} ${pct(nz)}` : "sin ruido",
      why: nz ? `Ruido filtrado ${FILT[ty[2]]} a ${hzTxt(cut)}, ${pct(nz)} de la mezcla.` : "Sin ruido.", pieces: [[ty[0], "TYPE: el color del ruido y su filtro"], [`${Math.round(cut)}`, "CUTOFF (COLOR)"]] },
    { slot: "out", name: "SALIDA", kind: "def", d: `out=(s+n)*e^(-T/${Math.round(tau)}ms)`, short: `dura ~${Math.round(tau * 4)} ms`, why: `La envolvente de volumen: el golpe cae con una constante de ${Math.round(tau)} ms (DECAY ${P[2]}).`, mute: "",
      pieces: [[`e^(-T/${Math.round(tau)}ms)`, "DECAY del cuerpo"]] },
  ];
}
const ENG_DRUM = {
  key: "DRUM", fam: "DRUM-W", label: "DRUM-W", limit: 0, dialect: "un pad: dos tablas A y B unidas por una estructura",
  defaults: () => ({ pad: "SD", bpm: 120, char: "limpio", pads: defaultKit(), factory: defaultKit() }),
  gen(s, keep) {
    const pi = PADS.indexOf(s.params.pad), c = s.params.pads[pi], d = s.params.factory[pi], r = rng(s.seed * 41 + pi), ch = s.params.char;
    const wild = ch === "raro" ? 1 : ch === "sucio" ? .6 : .25, cl = (v) => Math.max(0, Math.min(127, Math.round(v)));
    const mv = (v, k) => cl(v + (r() * 2 - 1) * wild * k * 64);
    const pool = ch === "limpio" ? [0, 1, 3, 9, 14, 13, d.ta, d.tb] : WAVE_NAMES.map((_, i) => i);
    const both = (k, v) => { c.a[k] = v; c.b[k] = v; };
    if (!keep.A) { c.ta = r() < .4 ? d.ta : pick(r, pool); c.pos = mv(d.pos, .8); }
    if (!keep.B) { c.tb = r() < .4 ? d.tb : pick(r, pool); c.ratio = pick(r, ch === "limpio" ? [0, 1, 2, 3, 4, 6] : RATIOS.map((_, i) => i)); }
    if (!keep.st) { c.str = r() < .5 ? d.str : Math.floor(r() * STRUCTS.length); c.bamt = mv(d.bamt, 1); }
    if (!keep.env) { c.eamt = mv(d.eamt, .8); c.edec = mv(d.edec, .6); }
    if (!keep.body) { both(0, mv(d.a[0], .3)); both(1, mv(d.a[1], .5)); }
    if (!keep.noise) { both(3, mv(d.a[3], .8)); c.type = r() < .6 ? d.type : Math.floor(r() * NOISE_TYPES.length); both(4, mv(d.a[4], .8)); }
    if (!keep.out) both(2, mv(d.a[2], .4));
    this.derive(s);
  },
  derive(s) { const old = Object.fromEntries((s.terms || []).map((t) => [t.slot, t.locked])); const pi = PADS.indexOf(s.params.pad);
    s.terms = drumTerms(s.params.pad, s.params.pads[pi]); s.terms.forEach((t) => t.locked = !!old[t.slot]); s.warn = ""; },
  build(terms) { const segs = []; terms.forEach((t, k) => { if (k) segs.push({ d: "; " }); segs.push({ d: t.d, s: t.slot }); }); return segs; },
  /* the pad as web_dw_pad writes it, solo / mute folded in */
  knobs(s, act = all) {
    const pi = PADS.indexOf(s.params.pad), c = clone(s.params.pads[pi]);
    const both = (k, v) => { c.a[k] = v; c.b[k] = v; };
    if (!act("body")) both(1, 0);
    if (!act("env")) c.eamt = 64;
    if (!act("st")) { c.str = 0; c.bamt = 64; }
    if (!act("A") && act("B")) { c.str = 0; c.bamt = 127; }
    else if (!act("B")) { if (c.str === 0 || !act("st")) c.bamt = 0; else c.bamt = 0; }
    if (!act("noise")) both(3, 0);
    else if (!act("A") && !act("B")) both(3, 127);
    return { engine: 10, pad: pi, note: PAD_NOTE[pi], arr: padToArray(c) };
  },
  make(s, act, sr, single) {
    const pi = PADS.indexOf(s.params.pad), c = s.params.pads[pi], step = 60 / s.params.bpm / 4 * sr, pat = PAD_PAT[s.params.pad];
    const pitch = dwHz(c.a[0]), oc = dwOct(c.a[1]), dec = dwMs(c.a[2]) / 1000, nz = c.a[3] / 127, cut = dwCut(c.a[4]), env = (c.eamt - 64) / 63;
    const amt = c.bamt / 127, ratio = RATIOS[c.ratio][0], nt = NOISE_TYPES[c.type][2];
    let ph = 0, lp = 0, bp1 = 0, bp2 = 0, sd = 7;
    const rnd = () => { sd = (sd * 1103515245 + 12345) >>> 0; return sd / 2147483648 - 1; };
    const k = 1 - Math.exp(-TAU * Math.min(cut, sr / 3) / sr);
    const hits = pat.slice();
    return (i) => {
      let age;
      if (single) age = i;
      else { const st = Math.floor(i / step), bar = Math.floor(st / 16), inBar = st % 16; let h = -1; for (const x of hits) if (x <= inBar) h = x; const hs = h >= 0 ? bar * 16 + h : (bar - 1) * 16 + hits[hits.length - 1]; age = i - hs * step; }
      const T = age / sr; if (T > dec * 6 + .05) return 0;
      if (T * sr < 1) ph = 0;
      const f = pitch * (act("body") ? 2 ** (oc * Math.exp(-T * 30)) : 1); ph += f / sr;
      const p = Math.max(0, Math.min(1, c.pos / 127 + (act("env") ? env * Math.exp(-T / .05) : 0)));
      const aOn = act("A"), bOn = act("B"), stOn = act("st");
      const b = bOn ? shape(c.tb, ph * ratio, p) : 0;
      let s2;
      if (!stOn) s2 = ((aOn ? shape(c.ta, ph, p) : 0) + b) * .5;
      else if (c.str === 1) s2 = aOn ? shape(c.ta, ph + b * amt, p) : b * amt;
      else if (c.str === 3) s2 = aOn ? shape(c.ta, fr(ph) * (1 + amt * ratio), p) : b;
      else { const a = aOn ? shape(c.ta, ph, p) : 0;
        s2 = c.str === 0 ? a * (1 - amt) + b * amt : c.str === 2 ? (aOn ? a * (1 - amt + b * amt) : b) : Math.sin(Math.PI / 2 * (a + b * amt * 4)); }
      let n = 0;
      if (act("noise") && nz) { const w = rnd(); lp += k * (w - lp); if (nt === 0) n = lp; else if (nt === 2) n = w - lp; else { bp1 += k * (w - bp1); bp2 += k * (bp1 - bp2); n = (bp1 - bp2) * 3; } n *= nz * Math.exp(-T / Math.max(.01, dec * .7)); }
      return (s2 * Math.exp(-T / Math.max(.01, dec)) * (1 - nz * .5) + n) * .8 * Math.min(1, T * sr / 8);
    };
  },
  win: (t, s) => (t && t.slot !== "out") ? Math.min(.6, dwMs(s.params.pads[PADS.indexOf(s.params.pad)].a[2]) / 1000 * 3 + .02) : 2,
  plain(s) { const pad = s.params.pad; return `${["SD", "CP"].includes(pad) ? "la " : "el "}${PAD_NAME[pad]} (${pad}): ${s.terms.map((t) => t.short).join(", ")}. Se escucha en su patrón, ${s.params.bpm} BPM.`; },
};

/* ================================================================== written by hand (EDITAR / LEER): one term, no story */
export function handTerms(text, eng) {
  return [{ slot: "mano", name: "A MANO", kind: "voz", d: text, short: "una fórmula escrita a mano", why: `Escrita a mano (o leída de una pista): no sale del generador, así que no hay explicación término a término. ${eng === "FUNC" ? "Un programa func{ … }." : "Una fórmula de MATH."}`, pieces: [] }];
}
const HAND = { build: (terms) => [{ d: terms[0].d, s: "mano" }], make: () => null, plain: () => "una fórmula escrita a mano (sin la historia de cada término).", win: () => 0 };

export const ENGINES = { FUNC: ENG_FUNC, BYTE: ENG_BYTE, FLOAT: ENG_FLOAT, WAVE: ENG_WAVE, DRUM: ENG_DRUM };
export const TABS = [["FUNC", "programa", "FUNC"], ["BYTE", "MATH", "BYTE"], ["FLOAT", "MATH", "FLOAT"], ["WAVE", "tabla", "WAVE"], ["DRUM", "pad", "DRUM-W"]];
export const isHand = (s) => !!(s && s.hand);
/* the engine's own functions for a snapshot (a hand-written one: one term, no drawings) */
export const engOf = (s) => isHand(s) ? { ...ENGINES[s.eng], ...HAND } : ENGINES[s.eng];
export const segsOf = (s, act = all) => engOf(s).build(s.terms, act);
export const textOf = (s, act = all) => joinSegs(segsOf(s, act));

/* a new snapshot: the engine's generator with a seed, the locked terms (keep) kept */
let UID = Date.now() % 100000;
export function snapNew(key, seed, params, keep = {}) {
  const s = { id: ++UID, eng: key, seed, params, terms: [], notes: [] };
  ENGINES[key].gen(s, keep);
  for (const t of s.terms) if (keep[t.slot] && keep[t.slot].locked) t.locked = true;
  return s;
}
export function keepMap(s, extra = {}) { const k = {}; for (const t of s.terms) if (t.locked || extra[t.slot]) k[t.slot] = clone(t); return k; }

/* the compiler's refusals (fvm.c FE_*) in words */
const FE_ES = ["", "sintaxis", "un nombre que no conoce", "argumentos", "demasiado largo para el motor (64 instrucciones)", "demasiado anidada",
  "demasiado compleja", "tabla llena", "más de dos estados", "vacía"];
const feEs = (c) => FE_ES[c.rc] || c.error || "no compila";
/* what the firmware's compiler says of a text for an engine: "" it takes it, else why not (check(text) -> { rc, error,
   float, func, states }: worklet.js checkFormula) */
export function refusal(eng, text, c) {
  const lim = ENGINES[eng].limit;
  if (text.length > lim) return `Tiene ${text.length} caracteres y ${eng === "FUNC" ? "FUNC acepta 255" : "MATH USER acepta 63"}.`;
  if (!c || c.rc) return `El compilador del BYTE no la toma: ${c ? feEs(c) : "sin respuesta"}.`;
  if (eng === "FUNC" ? !c.func : c.func) return eng === "FUNC" ? "No es un programa func{ … }." : "Es un programa func{ … }: va en FUNC.";
  if (eng === "BYTE" && c.float) return "Es FIX (floatbeat): va en FLOAT.";
  if (eng === "FLOAT" && !c.float) return "Es INT (bytebeat): va en BYTE.";
  if (eng !== "FUNC" && c.states > 2) return "MATH USER toma hasta dos estados (ph lp hp).";
  return "";
}
/* a text engine's snapshot checked by the firmware's compiler (sync or async check): s.bad and a note when refused. (The
   generators fit their texts themselves: FUNC by tiers, MATH within 63; this is the firmware's word on it) */
export async function fitSnap(s, check) {
  const e = ENGINES[s.eng];
  if (!e.limit || isHand(s)) return s;
  const text = textOf(s), c = text.length > e.limit ? null : await check(text), why = refusal(s.eng, text, c);
  s.notes = (s.notes || []).filter((n) => !/^El compilador|^Tiene \d+ caracteres|^No es un programa|^Es (un programa|FIX|INT)|^MATH USER toma/.test(n));
  s.bad = !!why;
  if (why) s.notes.push(why);
  return s;
}
