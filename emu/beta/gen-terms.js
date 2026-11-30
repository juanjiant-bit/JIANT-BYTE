// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Juan Ignacio Antonucci (Juan Jiant)
// (generator panel) The formula generator's five engines, term by term (func-ui.js draws them): what each term is, what
// it does in words (Rioplatense Spanish, as the approved design) and the text or the knobs it becomes. No DOM, nothing
// compiled or played here: the panel checks every text with the firmware's compiler (worklet.js formula-check) and plays
// it on the firmware (the preview instance); fitSnap() takes out terms until the compiler takes it. Node tests use it.
//   FUNC   a func{} program (func-gen.js's styles, in terms: the phrase, the progression, chords bass lead kick snare hat)
//   BYTE   a MATH bytebeat (t, 8-bit integers) of terms joined by | ^ + -, the firmware's syntax (fvm_bank.c's)
//   FLOAT  a MATH floatbeat (w the note's phase in turns, sin() in turns, t the samples)
//   WAVE   no text: the WAVE knobs (A and B, two of WAVE_BANK's 16 formulas, POS WARP AMT MIX DETUNE SUB) and the part's
//          LFO on SHP (the morph); the tables' formulas shown read-only
//   DRUM   no text: one DRUM-W pad of the kit (its tables A and B, POS, STRUCT, AMOUNT, RATIO, ENV, the body and the noise)
//   ENGINES[key]: { key, fam, label, limit, dialect, defaults(), gen(s, keep), build(terms, act), text(s, act), plain(s),
//                   win(t, s), make(s, act, sr, single), knobs(s, act) (WAVE / DRUM) }
import { rng, FUNC_STYLE_HELP, funcStyleParts, funcStyleLens } from "./func-gen.js";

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
export const INTV = { 0: "tónica", 1: "2ª menor", 2: "2ª", 3: "3ª menor", 4: "3ª mayor", 5: "4ª", 6: "tritono", 7: "5ª", 8: "6ª menor", 9: "6ª", 10: "7ª menor", 11: "7ª" };
export const SCALES = { menor: [0, 2, 3, 5, 7, 8, 10], mayor: [0, 2, 4, 5, 7, 9, 11], dórica: [0, 2, 3, 5, 7, 9, 10], frigia: [0, 1, 3, 5, 7, 8, 10], penta: [0, 3, 5, 7, 10] };
export const SCALE_NAME = { menor: "MENOR", mayor: "MAYOR", dórica: "DÓRICA", frigia: "FRIGIA", penta: "PENTA" };
const dig = (s) => String.fromCharCode(48 + s);            // (a semitone as a character: 10 is ':', 11 ';', as the firmware's tables)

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

/* ================================================================== FUNC */
export const FUNC_STYLE_NAMES = Object.keys(FUNC_STYLE_HELP);
export const FUNC_PARTS = [["chord", "ACORDES"], ["bass", "BAJO"], ["lead", "LEAD"], ["kick", "BOMBO"], ["snare", "CAJA"], ["hat", "HAT"]];
export const RUN_NAMES = ["TRIG", "PLAY", "FREE"];
const ENG_FUNC = {
  key: "FUNC", fam: "FUNC", label: "FUNC", limit: 255, dialect: "P: tiempos · n: la tecla · A: color",
  drop: ["lead", "chord", "hat", "snare", "bass", "kick"],
  defaults: () => ({ style: "GROOVE", bpm: 120, len: 32, scale: "menor", root: 0, run: 1, parts: funcStyleParts("GROOVE") }),
  gen(s, keep) {
    const P = s.params, st = P.style, L = P.len, sc = SCALES[P.scale], beat = 60 / P.bpm, terms = [];
    const r = (i) => rng(s.seed * 13 + i * 389 + 11);
    const bms = (b) => msTxt(b * beat * 1000, 1000);
    const put = (slot, f) => { if (keep[slot]) terms.push(keep[slot]); else { const t = f(r(terms.length + slot.length * 7)); if (t) terms.push(Object.assign(t, { slot })); } };
    const harm = P.parts.chord || P.parts.bass;
    put("bt", () => ({ name: "FRASE", kind: "def", d: `let bt=P%${L}`, j: `let bt=P%${L}`, id: "let bt=P", short: `una frase de ${L / 4} compases`,
      why: `bt es el tiempo dentro de la frase: cuenta tiempos y vuelve a 0 cada ${L} (${L / 4} compases, ${bms(L)} a ${P.bpm} BPM).`, mute: "Muteada: bt=P, nada vuelve a 0 (la frase no se repite).",
      pieces: [["P", "los tiempos (beats) del transporte, al tempo del proyecto"], [`%${L}`, `vuelve a 0 cada ${L} tiempos`]] }));
    if (harm) put("h", (q) => { const div = st === "AMBIENT" ? 16 : 8, pool = sc.filter((x) => x && x !== 1 && x !== 6), prog = [0, ...Array.from({ length: 3 }, () => pick(q, pool))];
      const ps = prog.map(dig).join("");
      return { name: "PROGRESIÓN", kind: "def", d: `let h="${ps}"[int(bt/${div})%4]-48`, j: `let h=tb("${ps}",int(bt/${div})%4)`, id: "let h=0", short: `una progresión ${prog.map((x) => INTV[x]).join(" → ")}`,
        why: `h es la progresión: cada ${div} tiempos (${div / 4} compases) todo lo armónico se corre ${prog.join(", ")} semitonos.`, mute: "Muteada: h=0, todo queda en la tónica.",
        pieces: [[`"${ps}"`, `una tabla de semitonos: ${prog.map((x) => `${x} (${INTV[x]})`).join(", ")}`], [`int(bt/${div})%4`, `qué casillero: avanza uno cada ${div} tiempos y da la vuelta a los 4`], ["-48", "de carácter a número ('0' vale 48)"]] }; });
    const H = terms.some((t) => t.slot === "h") ? "+h" : "";
    if (P.parts.chord) put("chord", (q) => {
      const off = st === "DUB", len = st === "AMBIENT" ? 16 : 4, oct = pick(q, [12, 24]), g = num(.3 + q() * .15);
      const age = off ? "(bt+.5)%1" : `bt%${len}`;
      return { name: "ACORDES", kind: "voz", d: `chord(n-${oct}${H},${age},A)*${g}`, short: off ? "acordes a contratiempo" : `un acorde cada ${len} tiempos`,
        why: off ? "Acordes cortos en el \"y\" de cada tiempo (el contratiempo del dub)." : `Acordes de cuatro notas, ${oct / 12 === 1 ? "una octava" : "dos octavas"} abajo de la tecla, que se vuelven a tocar cada ${len} tiempos.`,
        pieces: [[`n-${oct}${H}`, `la raíz: la tecla, ${oct} semitonos abajo${H ? ", más la progresión" : ""}`], [age, off ? "la edad arranca en cada medio tiempo: suena a contratiempo" : `la edad vuelve a 0 cada ${len} tiempos: el acorde se vuelve a tocar`], ["A", "el color: la perilla A elige el voicing"], [`*${g}`, "el volumen"]] }; });
    if (P.parts.bass) put("bass", (q) => {
      const g = num(.5 + q() * .25);
      if (st === "ACID") { const seq = Array.from({ length: 8 }, () => dig(pick(q, [0, 0, 0, sc[2], sc[4], sc[1], sc[sc.length - 1]]))).join("");
        return { name: "BAJO", kind: "voz", d: `note(n-24+"${seq}"[int(bt*4)%8]-48,bt*4%1,A)*${g}`, j: `note(n-24+tb("${seq}",int(bt*4)%8),bt*4%1,A)*${g}`, short: "un bajo acid en semicorcheas",
          why: `Bajo acid: dos octavas abajo, una nota por semicorchea (${bms(.25)}) leída de una secuencia de 8.`,
          pieces: [[`"${seq}"`, `la secuencia: 8 semitonos (${seq.split("").map((c) => c.charCodeAt(0) - 48).join(" ")})`], ["int(bt*4)%8", "avanza 4 casilleros por tiempo y da la vuelta a los 8"], ["bt*4%1", "una nota nueva cada semicorchea"]] }; }
      if (st === "BROKEN") return { name: "BAJO", kind: "voz", d: `note(n-24+(int(bt*4)^int(bt))%5*2,bt*2%1,A)*${g}`, short: "un bajo quebrado",
        why: "Bajo quebrado: la nota sale de cruzar (XOR) el contador de semicorcheas con el de tiempos.", pieces: [["int(bt*4)^int(bt)", "XOR de dos contadores: un patrón que no es escala ni arpegio"], ["%5*2", "queda en 0, 2, 4, 6 u 8 semitonos"], ["bt*2%1", "una nota cada corchea"]] };
      const half = st === "HALFTIME", age = half ? "bt%2" : "bt*2%1";
      return { name: "BAJO", kind: "voz", d: `note(n-24${H},${age},A)*${g}`, short: half ? "un bajo cada dos tiempos" : "un bajo en corcheas",
        why: `Bajo: la raíz${H ? " de la progresión" : ""} dos octavas abajo, ${half ? "una nota cada 2 tiempos" : `una nota por corchea (${bms(.5)})`}.`,
        pieces: [[`n-24${H}`, `la tecla, dos octavas abajo${H ? ", más la progresión" : ""}`], [age, half ? "la edad vuelve a 0 cada 2 tiempos" : "la edad vuelve a 0 dos veces por tiempo: corcheas"], [`*${g}`, "el volumen"]] }; });
    if (P.parts.lead) put("lead", (q) => {
      const steps = st === "ARP" ? 4 : st === "AMBIENT" ? 1 : pick(q, [1, 2]), mel = Array.from({ length: 8 }, () => dig(pick(q, sc))).join(""), g = num(.3 + q() * .15);
      return { name: "LEAD", kind: "voz", d: `note(n+"${mel}"[int(bt*${steps})%8]-48${H},bt*${steps}%1,A)*${g}`, j: `note(n+tb("${mel}",int(bt*${steps})%8)${H},bt*${steps}%1,A)*${g}`,
        short: `un lead de ${steps === 1 ? "una nota por tiempo" : steps + " notas por tiempo"}`,
        why: `Lead: una melodía de 8 notas de la escala ${P.scale}, ${steps === 1 ? "una por tiempo" : `${steps} por tiempo`}${H ? ", siguiendo la progresión" : ""}.`,
        pieces: [[`"${mel}"`, `8 notas de la escala: ${mel.split("").map((c) => INTV[c.charCodeAt(0) - 48]).join(", ")}`], [`int(bt*${steps})%8`, `avanza ${steps} por tiempo y repite a los 8`], [`bt*${steps}%1`, `la edad: una nota nueva ${steps === 1 ? "cada tiempo" : steps + " veces por tiempo"}`]] }; });
    if (P.parts.kick) put("kick", (q) => {
      const v = st === "HALFTIME" ? ["bt%2", "cada 2 tiempos"] : st === "BROKEN" ? ["bt*2%3/2", "en 3-3-2 (cada tiempo y medio)"] : st === "AMBIENT" ? ["bt%4", "una vez por compás"] : ["bt%1", "en negras (four on the floor)"];
      const g = num(.7 + q() * .15);
      return { name: "BOMBO", kind: "voz", d: `kick(${v[0]})*${g}`, short: `bombo ${v[1]}`, why: `Bombo ${v[1]}.`, pieces: [[v[0], "la edad del bombo: cuando vuelve a 0, golpea"], [`*${g}`, "el volumen"]] }; });
    if (P.parts.snare) put("snare", (q) => {
      const v = st === "HALFTIME" ? ["(bt+2)%4", "en el 3 de cada compás", "2", "4"] : st === "BROKEN" ? ["(bt+1.5)%4", "corrida medio tiempo (quebrada)", "1.5", "4"] : pick(q, [["(bt+1)%2", "en el 2 y el 4", "1", "2"], ["(bt+3)%4", "una por compás, en el 2", "3", "4"]]);
      const g = num(.35 + q() * .15);
      return { name: "CAJA", kind: "voz", d: `snare(${v[0]})*${g}`, short: `caja ${v[1]}`, why: `Caja ${v[1]}.`, pieces: [[v[0], `+${v[2]} corre el golpe; %${v[3]} lo repite cada ${v[3]} tiempos`], [`*${g}`, "el volumen"]] }; });
    if (P.parts.hat) put("hat", (q) => {
      const v = st === "DUB" || st === "AMBIENT" ? ["(bt+.5)%1", "a contratiempo"] : st === "ACID" || st === "ARP" ? ["bt*4%1", "en semicorcheas"] : ["bt*2%1", "en corcheas"];
      const g = num(.2 + q() * .15);
      return { name: "HAT", kind: "voz", d: `hat(${v[0]})*${g}`, short: `hats ${v[1]}`, why: `Hi-hat ${v[1]}.`, pieces: [[v[0], `la edad: vuelve a 0 ${v[1]}`]] }; });
    if (!terms.some((t) => t.kind === "voz")) terms.push({ slot: "nota", name: "NOTA", kind: "voz", d: "note(n,bt%1,A)*.6", short: "una nota por tiempo",
      why: "Sin partes elegidas: queda la tecla, una nota por tiempo, para que algo suene.", pieces: [["note(n,", "la tecla tal cual"], ["bt%1", "la edad vuelve a 0 cada tiempo"]] });
    s.terms = terms;
  },
  build(terms, act, field = "d") {
    const defs = terms.filter((t) => t.kind === "def"), v = terms.filter((t) => t.kind === "voz" && act(t.slot));
    const segs = [{ d: "func{" }];
    defs.forEach((t) => { segs.push({ d: act(t.slot) ? t[field] || t.d : t.id, s: t.slot }, { d: ";" }); });
    segs.push({ d: "return sat(" });
    v.forEach((t, k) => { if (k) segs.push({ d: "+" }); segs.push({ d: t[field] || t.d, s: t.slot }); });
    if (!v.length) segs.push({ d: "0" });
    segs.push({ d: ");}" });
    return segs;
  },
  /* (drawings only: what plays is the firmware) the program in JS, its instruments rough */
  make(s, act, sr) {
    const P = s.params, beat = 60 / P.bpm, sc = SCALES[P.scale], third = sc[2], sev = sc[6] != null ? sc[6] : 10;
    const defs = s.terms.filter((t) => t.kind === "def").map((t) => act(t.slot) ? t.j || t.d : t.id), v = s.terms.filter((t) => t.kind === "voz" && act(t.slot)).map((t) => t.j || t.d);
    const body = `${defs.join(";")};return sat(${v.join("+") || "0"});`;
    let T = 0, lastN = 0, seedN = 1;
    const noise = () => { seedN = (seedN * 1103515245 + 12345) >>> 0; return seedN / 2147483648 - 1; };
    const H = {
      int: Math.floor, sat, tb: (str, i) => str.charCodeAt(((i % str.length) + str.length) % str.length) - 48,
      note(m, age, c) { if (age < 0 || age > 2) return 0; const f = 440 * 2 ** ((m - 69) / 12), ph = T * f, e = Math.exp(-age * 3.2) * Math.min(1, age * 300);
        return (sin1(ph) + c * .45 * sin1(ph * 2) + c * .25 * sin1(ph * 3)) * e * .55; },
      chord(r, age, c) { if (age < 0 || age > 16) return 0; const e = Math.exp(-age * .9) * Math.min(1, age * 60); let o = 0;
        for (const iv of [0, third, 7, sev]) { const ph = T * 440 * 2 ** ((r + iv - 69) / 12); o += sin1(ph) + c * .3 * sin1(ph * 2); } return o * e * .2; },
      kick(age) { const t = age * beat; if (t < 0 || t > .6) return 0; return Math.sin(TAU * (48 * t + 150 / 28 * (1 - Math.exp(-28 * t)))) * Math.exp(-t * 7); },
      snare(age) { const t = age * beat; if (t < 0 || t > .4) return 0; return noise() * .7 * Math.exp(-t * 18) + sin1(185 * t) * .45 * Math.exp(-t * 30); },
      hat(age) { const t = age * beat; if (t < 0 || t > .15) return 0; const n = noise(), d = n - lastN; lastN = n; return d * .45 * Math.exp(-t * 60); },
    };
    let f; try { f = new Function("H", `const {note,chord,kick,snare,hat,sat,int,tb}=H;return (P,n,A)=>{${body}};`)(H); } catch (e) { f = () => 0; }
    const n = 60 + P.root;
    return (i) => { T = i / sr; const y = f(T / beat, n, .5); return isFinite(y) ? y * .8 : 0; };
  },
  win: (t, s) => t && t.kind === "def" ? 0 : (t ? 60 / s.params.bpm * 4 : 60 / s.params.bpm * 8),
  plain(s) { const P = s.params; return `${s.terms.map((t) => t.short).join(", ")}. ${P.style} en ${NOTE[P.root]} ${P.scale}, ${P.bpm} BPM, RUN ${RUN_NAMES[P.run]}.`; },
};

/* ================================================================== MATH · BYTE */
export const BYTE_OPS = ["*", "&", "|", "^", ">>", "<<", "%", "+", "-"];
export const OP_HELP = { "*": "multiplica: sube la altura", "&": "AND: máscara, recorta", "|": "OR: junta bits, engorda", "^": "XOR: cruza y da vuelta bits", ">>": "corre bits: divide por 2ⁿ, hace relojes lentos", "<<": "corre a la izquierda: ×2ⁿ", "%": "resto: cuenta y vuelve a 0", "+": "suma: mezcla", "-": "resta (y −t: rampa que baja)" };
const maskVals = (K) => { const s = new Set(); for (let x = 0; x < 256; x++) s.add(K & x); return [...s].sort((a, b) => a - b); };
const BYTE_T = {
  mel: [
    { needs: ["*", "&", ">>"], make(r, P, b) { const K = pick(r, [5, 7, 9, 10, 13, 15, 42]), S = P.rhythm; const v = maskVals(K);
      return { d: `${b.d}*(${K}&t>>${S})`, short: `una melodía que salta cada ${msTxt(2 ** S)}`,
        why: `Melodía: una sierra que cambia de altura cada ${msTxt(2 ** S)}, saltando entre ${v.length} valores.`,
        pieces: [[`t>>${S}`, `el reloj: t corrido ${S} bits cambia cada ${2 ** S} muestras (${msTxt(2 ** S)})`], [`${K}&`, `máscara ${K}: el reloj solo puede valer ${v.slice(0, 8).join(", ")}${v.length > 8 ? "…" : ""} (el 0 es un silencio)`], [`${b.d}*(`, `la sierra base (${b.why}) multiplicada por ese valor: cada valor es otra nota`]] }; } },
    { needs: ["*", "%", ">>"], make(r, P, b) { const K = pick(r, [3, 5, 6, 7, 9]), S = P.rhythm;
      return { d: `${b.d}*((t>>${S})%${K})`, short: `una escalera de ${K} notas cada ${msTxt(2 ** S)}`,
        why: `Melodía en escalera: sube ${K} escalones, uno cada ${msTxt(2 ** S)}, y vuelve a empezar.`,
        pieces: [[`(t>>${S})`, `el reloj: un paso cada ${msTxt(2 ** S)}`], [`%${K}`, `cuenta 0, 1 … ${K - 1} y vuelve a 0: ${K} notas (el 0 calla)`], [`${b.d}*`, `la sierra base (${b.why}) por el escalón`]] }; } },
    { needs: ["*", "|", "&", ">>"], make(r, P, b) { const K = pick(r, [7, 13, 15, 31]), S = P.rhythm;
      return { d: `${b.d}*((t>>${S}|t>>${S + 2})&${K})`, short: `una melodía de dos relojes (${msTxt(2 ** S)} y ${msTxt(2 ** (S + 2))})`,
        why: `Melodía de dos relojes juntos con OR: un patrón rápido (${msTxt(2 ** S)}) dentro de uno lento (${msTxt(2 ** (S + 2))}).`,
        pieces: [[`t>>${S}|t>>${S + 2}`, "dos relojes juntos (OR): el lento le cambia la frase al rápido"], [`&${K}`, `máscara ${K}: hasta ${K} veces la base, nunca más agudo`], [`${b.d}*`, `la sierra base (${b.why})`]] }; } },
    { needs: ["*", "^", "&", ">>"], make(r, P, b) { const K = pick(r, [7, 11, 15]), S = P.rhythm;
      return { d: `${b.d}*((t>>${S}^t>>${S + 3})&${K})`, short: "una melodía cruzada que tarda en repetirse",
        why: `Melodía cruzada: dos relojes con XOR dan un patrón que tarda ${msTxt(2 ** (S + 3) * 8)} en repetirse.`,
        pieces: [[`t>>${S}^t>>${S + 3}`, `XOR de un reloj de ${msTxt(2 ** S)} y otro de ${msTxt(2 ** (S + 3))}: el lento da vuelta al rápido`], [`&${K}`, `máscara ${K}: el rango de notas`], [`${b.d}*`, `la sierra base (${b.why})`]] }; } },
  ],
  bajo: [
    { needs: ["*", ">>", "&"], make(r, P) { const [k, o] = pick(r, [[3, 1], [5, 1], [2, 0], [7, 2], [3, 0]]), S = P.rhythm + 2, f = 31.25 * k / 2 ** o;
      const sw = o ? `t*${k}>>${o}` : `t*${k}`;
      return { d: `${sw}&t>>${S}`, short: `un bajo de ~${hzTxt(f)} que respira cada ${msTxt(2 ** S)}`,
        why: `Bajo: una sierra grave de ~${hzTxt(f)} que se abre y se cierra con un reloj lento.`,
        pieces: [[sw, `t×${k}${o ? "÷" + 2 ** o : ""}: una sierra de ~${hzTxt(f)} (la base t sola es 31 Hz)`], [`&t>>${S}`, `AND con un reloj de ${msTxt(2 ** S)}: le saca y le pone bits, el bajo respira en frases`]] }; } },
    { needs: ["*"], make(r) { const k = pick(r, [2, 3]), f = 31.25 * k;
      return { d: `t*${k}`, short: `un bajo fijo de ~${hzTxt(f)}`, why: `Bajo: una sierra fija de ~${hzTxt(f)}, el piso de todo.`, pieces: [[`t*${k}`, `t×${k}: la sierra base (31 Hz) ${k} veces más aguda`]] }; } },
  ],
  ritmo: [
    { needs: ["-", "&", ">>", "*"], make(r, P) { const S = P.rhythm + pick(r, [-1, 0, 1]), M = 2 ** S - 1, sh = S - 8, k = pick(r, [2, 3, 5]);
      return { d: `(-t&${M})>>${sh}&t*${k}`, short: `un golpe cada ${msTxt(2 ** S)}`,
        why: `Ritmo: un golpe cada ${msTxt(2 ** S)}, que empieza fuerte y se apaga.`,
        pieces: [[`-t&${M}`, `una rampa que baja de ${M} a 0 cada ${msTxt(2 ** S)}: la envolvente del golpe`], [`>>${sh}`, "llevada al rango 0–255"], [`&t*${k}`, `cruzada con una sierra de ~${hzTxt(31.25 * k)}: el cuerpo del golpe`]] }; } },
    { needs: ["&", ">>"], make(r, P) { const S = P.rhythm, M = 2 ** S - 1, sh = S - 8;
      return { d: `(t&${M})>>${sh}`, short: `un golpe al revés cada ${msTxt(2 ** S)}`, why: `Ritmo: una rampa que sube cada ${msTxt(2 ** S)}: un golpe al revés (crece y corta).`,
        pieces: [[`t&${M}`, `cuenta de 0 a ${M} y vuelve: ${msTxt(2 ** S)}`], [`>>${sh}`, "llevada a 0–255"]] }; } },
  ],
  tex: [
    { needs: ["*", "&", ">>"], make(r) { const k = pick(r, [5, 7, 9, 11]), c = pick(r, [5, 6, 7]);
      return { d: `t*${k}&t>>${c}`, short: "una textura metálica", why: "Textura: una sierra aguda cortada por otra lenta, suena metálica y cambia sola.",
        pieces: [[`t*${k}`, `una sierra de ~${hzTxt(31.25 * k)}`], [`&t>>${c}`, `AND con t÷${2 ** c}: deja pasar bits distintos todo el tiempo`]] }; } },
    { needs: ["*", "|", ">>"], make(r) { const c = pick(r, [4, 5, 6]);
      return { d: `t*(t>>${c}|t>>${c + 3})`, short: "una textura que sube y se ensucia", why: "Textura clásica: t por dos relojes juntos, sube y se ensucia sin repetirse.",
        pieces: [[`t>>${c}|t>>${c + 3}`, "dos relojes rápidos juntos: el multiplicador crece sin parar"], ["t*(", "t por eso: la altura sube y se pliega (overflow) una y otra vez"]] }; } },
    { needs: ["^", ">>"], make(r) { const c = pick(r, [3, 4, 5]);
      return { d: `t>>${c}^t>>${c + 2}`, short: "un zumbido grave cruzado", why: "Textura: dos sierras graves con XOR, un zumbido con forma.",
        pieces: [[`t>>${c}`, `t÷${2 ** c}: una rampa lenta`], [`^t>>${c + 2}`, "XOR con otra 4 veces más lenta: escalones que se dan vuelta"]] }; } },
    { needs: ["<<", "&", ">>"], make(r) { const c = pick(r, [6, 7, 8]);
      return { d: `t<<1&t>>${c}`, short: "un brillo una octava arriba", why: "Textura: la base al doble (una octava arriba) cortada por un reloj.",
        pieces: [["t<<1", "t corrido a la izquierda: ×2, una octava arriba"], [`&t>>${c}`, `AND con t÷${2 ** c}: la abre y la cierra`]] }; } },
  ],
};
const BYTE_SLOTS = [["mel", "MELODÍA"], ["bajo", "BAJO"], ["ritmo", "RITMO"], ["tex", "TEXTURA"], ["tex2", "TEXTURA 2"]];
const ENG_BYTE = {
  key: "BYTE", fam: "MATH", label: "BYTE", limit: 63, dialect: "t: muestras · enteros de 8 bits",
  drop: ["tex2", "bits", "tex", "giro", "ritmo", "bajo"],
  defaults: () => ({ size: 3, chaos: 1, rhythm: 11, oct: 0, note: 0, ops: ["*", "&", "|", "^", ">>", "%", "+", "-"] }),
  gen(s, keep) {
    const P = s.params, ops = new Set(P.ops), has = (...a) => a.every((o) => ops.has(o));
    let glue = ["|", "^", "+", "-"].filter((o) => ops.has(o)); s.warn = "";
    if (!glue.length) { glue = ["|"]; s.warn = "Sin | ^ + −: los términos se juntan con | igual."; }
    const b = P.oct === 0 ? { d: "t", why: "31 Hz" } : P.oct === -1 ? { d: "(t>>1)", why: "t a la mitad, una octava abajo" }
      : has("*") ? { d: `t*${2 ** P.oct}`, why: `t×${2 ** P.oct}, ${P.oct === 1 ? "una octava" : "dos octavas"} arriba` } : { d: `(t<<${P.oct})`, why: `t×${2 ** P.oct}` };
    const n = Math.min(5, P.size + (P.chaos >= 2 ? 1 : 0)), terms = [];
    BYTE_SLOTS.forEach(([slot, name], i) => {
      if (keep[slot]) { terms.push(keep[slot]); return; }
      if (i >= n) return;
      const r = rng(s.seed * 31 + i * 977 + 7), fam = slot.startsWith("tex") ? "tex" : slot;
      const opts = BYTE_T[fam].filter((T) => has(...T.needs));
      if (!opts.length) return;
      const t = pick(r, opts).make(r, P, b);
      Object.assign(t, { slot, name, kind: "voz", op: pick(r, glue) });
      terms.push(t);
    });
    if (!terms.some((t) => t.kind === "voz")) terms.unshift({ slot: "mel", name: "SIERRA", kind: "voz", d: b.d, op: "|", short: "una sierra pura", why: "Con estos operadores no sale una melodía: queda la sierra base.", pieces: [[b.d, `t solo: una sierra de 31 Hz (${b.why})`]] });
    const r = rng(s.seed * 7 + 3);
    if (keep.giro) terms.push(keep.giro); else if (P.chaos >= 1 && has("^", ">>")) { const X = P.rhythm + 3 + Math.floor(r() * 2);
      terms.push({ slot: "giro", name: "GIRO", kind: "mod", d: `^t>>${X}`, short: `todo se da vuelta cada ${msTxt(2 ** X)}`, why: `Caos: cada ${msTxt(2 ** X)} todo el resultado se da vuelta por bits (XOR): la frase cambia de color.`,
        pieces: [[`t>>${X}`, `un reloj muy lento: ${msTxt(2 ** X)}`], ["^", "XOR sobre todo lo anterior: invierte unos bits u otros según el reloj"]] }); }
    if (keep.bits) terms.push(keep.bits); else if (P.chaos >= 3 && has("&")) { const m = pick(r, [248, 240, 252, 170]);
      terms.push({ slot: "bits", name: "BITS", kind: "mod", d: `&${m}`, short: "menos bits (más sucio)", why: "Caos: se queda solo con algunos bits del resultado: más sucio, como bajar la resolución.",
        pieces: [[`&${m}`, `${m} en binario es ${m.toString(2)}: los bits en 0 se apagan siempre`]] }); }
    s.terms = terms;
  },
  build(terms, act) {
    const v = terms.filter((t) => t.kind === "voz" && act(t.slot)), m = terms.filter((t) => t.kind === "mod" && act(t.slot));
    let segs = [];
    v.forEach((t, k) => { if (k) segs.push({ d: t.op || "|" }); segs.push({ d: v.length > 1 ? `(${t.d})` : t.d, s: t.slot }); });
    if (!v.length) segs.push({ d: "128" });
    for (const t of m) segs = [{ d: "(" }, ...segs, { d: ")" }, { d: t.d, s: t.slot }];
    return segs;
  },
  make(s, act, sr) {
    const js = joinSegs(this.build(s.terms, act));
    let f; try { f = new Function("t", `return (${js})&255;`); } catch (e) { f = () => 128; }
    const k = 8000 * 2 ** (s.params.note || 0) / sr; let x1 = 0, y1 = 0;
    return (i) => { const x = (f(Math.floor(i * k)) & 255) / 127.5 - 1; const y = x - x1 + .996 * y1; x1 = x; y1 = y; return y * .8; };
  },
  win: (t) => t ? (t.slot === "giro" ? 6 : t.slot === "ritmo" ? 2 : t.slot === "bajo" ? (t.d.includes("&") ? 2 : .05) : .6) : 2.5,
  plain(s) {
    const v = s.terms.filter((t) => t.kind === "voz"), m = s.terms.filter((t) => t.kind === "mod");
    const glue = [...new Set(v.slice(1).map((t) => t.op))].map((o) => ({ "|": "| (OR, se suman los bits)", "^": "^ (XOR, se cruzan)", "+": "+ (se mezclan)", "-": "− (uno le resta al otro)" })[o]).filter(Boolean);
    return `${v.map((t) => t.short).join(", ")}${m.length ? "; " + m.map((t) => t.short).join("; ") : ""}.${glue.length ? ` Se juntan con ${glue.join(" y ")}.` : ""}`;
  },
};

/* ================================================================== MATH · FLOAT */
export const FLOAT_SCALES = { menor: [[1.2, "3ª menor (6/5)"], [1.5, "5ª (3/2)"], [2, "octava"]], mayor: [[1.25, "3ª mayor (5/4)"], [1.5, "5ª (3/2)"], [2, "octava"]], quintas: [[1.5, "5ª (3/2)"], [3, "5ª arriba de la octava"], [.75, "4ª abajo"]], armónicos: [[2, "2º armónico"], [3, "3º armónico"], [4, "4º armónico"]], campana: [[1.41, "relación inarmónica 1,41"], [2.76, "relación de campana 2,76"], [5.4, "parcial de metal 5,4"]] };
export const LFO_RATES = { lento: [32000, "0,25 Hz: un ciclo cada 4 s"], medio: [8000, "1 Hz"], rápido: [1600, "5 Hz: trémolo"] };
const ENG_FLOAT = {
  key: "FLOAT", fam: "MATH", label: "FLOAT", limit: 63, dialect: "w: fase de la nota en vueltas · t: muestras",
  drop: ["lfo", "o3", "env", "o2", "fm"],
  defaults: () => ({ osc: 2, fm: 2, env: "pulso", envLen: 11, scale: "menor", lfo: "fm", lfoRate: "lento", note: 0 }),
  gen(s, keep) {
    const P = s.params, terms = [], r = (i) => rng(s.seed * 17 + i * 131 + 5), sc = FLOAT_SCALES[P.scale]; s.warn = "";
    const put = (slot, f) => { if (keep[slot]) terms.push(keep[slot]); else { const t = f(); if (t) terms.push(Object.assign(t, { slot })); } };
    put("o1", () => ({ name: "OSC 1", kind: "voz", d: "sin(w)", short: "la nota", why: "El oscilador principal: un seno a la altura de la tecla.", pieces: [["w", "la fase de la nota: da una vuelta por ciclo"], ["sin(", "seno en vueltas: sin(w) es la nota pura"]] }));
    put("fm", () => { if (!P.fm) return null; const q = r(1), ratio = pick(q, [2, 3, 1, .5, 7]), I = [0, .5, 1.2, 2.5, 4][P.fm];
      return { name: "FM", kind: "mod", d: `sin(w*${num(ratio)})*${num(I)}`, short: `FM ${num(ratio)}:1 de índice ${num(I)}`, why: `FM: otro seno (${num(ratio)} veces la nota) empuja la fase del oscilador 1. Más índice, más armónicos.`,
        pieces: [[`sin(w*${num(ratio)})`, `el modulador: ${ratio === 1 ? "a la misma altura" : ratio < 1 ? "una octava abajo" : ratio + " veces la nota"}`], [`*${num(I)}`, `el índice: ${I < 1 ? "un poco de brillo" : I < 2 ? "brillo claro, tipo piano eléctrico" : "muy brillante, metálico"}`]] }; });
    [["o2", 0], ["o3", 1]].forEach(([slot, k]) => put(slot, () => { if (P.osc < k + 2) return null; const [ratio, nm] = sc[k + (r(2 + k)() < .3 ? 1 : 0)] || sc[k], det = P.scale === "campana" ? "" : (r(4 + k)() < .4 ? "1" : "");
      const rr = det ? ratio + .01 : ratio;
      return { name: `OSC ${k + 2}`, kind: "voz", d: `sin(w*${num(rr)})`, short: `una ${nm}`, why: `Oscilador ${k + 2}: un seno afinado a la ${nm} de la nota (escala ${P.scale}).`,
        pieces: [[`w*${num(rr)}`, `la fase ×${num(rr)}: ${nm}${det ? " un pelito desafinada (batido)" : ""}`]] }; }));
    put("env", () => { if (P.env === "sostenida") return null; const L = P.envLen, M = 2 ** L - 1;
      const E = { golpe: [`(1-(t&${M})/${M + 1}.)`, `cada ${msTxt(M + 1)} la nota vuelve a sonar fuerte y cae`, [[`t&${M}`, `cuenta de 0 a ${M}: un ciclo de ${msTxt(M + 1)}`], [`1-…/${M + 1}.`, "de 1 a 0: una caída en línea recta"]]],
        crece: [`(t&${M})/${M + 1}.`, `cada ${msTxt(M + 1)} la nota crece desde 0 y corta`, [[`t&${M}`, `cuenta de 0 a ${M}: ${msTxt(M + 1)}`], [`/${M + 1}.`, "de 0 a 1: un swell"]]],
        pulso: [`(t>>${L - 1}&1)`, `prende y apaga cada ${msTxt(2 ** (L - 1))}`, [[`t>>${L - 1}&1`, "un bit del reloj: 1 y 0 alternados, un gate"]]] }[P.env];
      return { name: "ENVOLVENTE", kind: "mod", d: E[0], short: E[1], why: `Envolvente: ${E[1]}.`, pieces: E[2] }; });
    put("lfo", () => { if (P.lfo === "ninguno") return null; const [L, txt] = LFO_RATES[P.lfoRate];
      if (P.lfo === "fm" && !terms.some((t) => t.slot === "fm")) s.warn = "Sin FM no hay índice que mover: el LFO va al volumen.";
      if (P.lfo === "fm" && !s.warn) return { name: "LFO → FM", kind: "mod", target: "fm", d: `*sin(t/${L}.)`, short: `el brillo va y viene (${txt})`, why: `LFO sobre el índice de FM: el brillo sube, baja y se da vuelta (${txt}).`, pieces: [[`sin(t/${L}.)`, `un seno lento hecho con t: ${txt}`], ["*", "multiplica el índice de FM: de −índice a +índice"]] };
      return { name: "LFO → VOL", kind: "mod", target: "vol", d: `(2+sin(t/${L}.))/3`, short: `el volumen respira (${txt})`, why: `LFO sobre el volumen: respira entre 1/3 y todo (${txt}).`, pieces: [[`sin(t/${L}.)`, `un seno lento: ${txt}`], ["(2+…)/3", "llevado de 1/3 a 1: nunca calla"]] }; });
    s.terms = terms;
  },
  build(terms, act) {
    const T = (slot) => terms.find((t) => t.slot === slot), on = (slot) => T(slot) && act(slot);
    const lfo = T("lfo"), fm = T("fm"), lfoOn = on("lfo"), voices = [];
    if (on("o1")) {
      const v = [];
      if (fm && on("fm")) { v.push({ d: "sin(w+", s: "o1" }, { d: fm.d, s: "fm" }); if (lfo && lfo.target === "fm" && lfoOn) v.push({ d: lfo.d, s: "lfo" }); v.push({ d: ")", s: "o1" }); }
      else v.push({ d: "sin(w)", s: "o1" });
      voices.push(v);
    }
    for (const sl of ["o2", "o3"]) if (on(sl)) voices.push([{ d: T(sl).d, s: sl }]);
    for (const t of terms) if (t.kind === "voz" && !/^o[123]$/.test(t.slot) && act(t.slot)) voices.push([{ d: t.d, s: t.slot }]);   // (a hand-written one)
    if (!voices.length) return [{ d: "0." }];
    const nv = voices.length, segs = [], body = voices.flatMap((v, k) => k ? [{ d: "+" }, ...v] : v);
    if (nv > 1) segs.push({ d: "(" }, ...body, { d: `)/${nv}` }); else segs.push(...body);
    if (on("env")) segs.push({ d: "*" }, { d: T("env").d, s: "env" });
    if (lfo && lfo.target === "vol" && lfoOn) segs.push({ d: "*" }, { d: lfo.d, s: "lfo" });
    return segs;
  },
  make(s, act, sr) {
    const js = joinSegs(this.build(s.terms, act));
    let f; try { f = new Function("t", "w", "sin", `return ${js};`); } catch (e) { f = () => 0; }
    const oct = 2 ** (s.params.note || 0), kt = 8000 * oct / sr, kw = 261.63 * oct / sr;
    return (i) => { const v = f(Math.floor(i * kt), i * kw, sin1); return isFinite(v) ? Math.max(-1, Math.min(1, v)) * .7 : 0; };
  },
  win: (t) => t && (t.slot === "env" || t.slot === "lfo") ? (t.slot === "lfo" ? 8 : 1.2) : (t ? .02 : 1.5),
  plain(s) { return `${s.terms.map((t) => t.short).join(", ")}. Se escucha sobre un C${4 + (s.params.note || 0)} sostenido.`; },
};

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
/* a text engine's snapshot made to fit: its limit and the firmware's compiler (check(text) -> { rc, error }, sync or
   async): unlocked terms taken out in the engine's order until it compiles. Notes say what was taken out */
export async function fitSnap(s, check) {
  const e = ENGINES[s.eng];
  if (!e.limit || isHand(s)) return s;
  s.notes = [];
  for (let k = 0; k < 12; k++) {
    const text = textOf(s), c = text.length > e.limit ? { rc: 4, error: "largo" } : await check(text);
    if (!c || !c.rc) return s;
    const slot = (e.drop || []).find((sl) => s.terms.some((t) => t.slot === sl && !t.locked));
    if (!slot) { s.notes.push(c.rc === 4 && text.length > e.limit ? `Tiene ${text.length} caracteres y el límite es ${e.limit}.` : `El compilador del BYTE no la toma: ${feEs(c)}.`); s.bad = true; return s; }
    const t = s.terms.find((x) => x.slot === slot);
    s.terms = s.terms.filter((x) => x !== t);
    s.notes.push(text.length > e.limit ? `${t.name} afuera: con él tenía ${text.length} caracteres (${s.eng === "FUNC" ? "FUNC acepta 255" : "MATH acepta 63"}).`
      : `${t.name} afuera: con él no entra en el motor (${feEs(c)}).`);
  }
  return s;
}
