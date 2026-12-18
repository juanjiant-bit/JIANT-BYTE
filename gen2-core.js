// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Juan Ignacio Antonucci (Juan Jiant)
// (generator v2) The generator Juan approved (the gen2 mock): FUNC by sections (TIMBRE per part: 11 timbres, envelope,
// filter, WILD; RITMO; MELODÍA; ARMONÍA), each with its dice and its locks, fitted into the engine's 64 instructions by
// tiers (a part goes down a tier before it is ever left out), 12 candidates a GENERAR and the best three heard; MATH by
// families (BYTE 7, FLOAT 8); VARIAR 0..100 % and MORPH A <-> B; the measures of "10 seguidos" (centroid, onsets, pitch
// classes, noisiness, the timbre's family). No DOM: the node tests use it. Its compiler and renderer are gen2-fvm.js's
// (a port of the firmware's fvm): the budget and the offline metrics only; what is heard is the firmware itself.
import { FVM } from "./gen2-fvm.js";
export const GEN = (() => {
  "use strict";
  const FV = FVM;
  /* ---- random */
  function rng(seed) { let a = seed >>> 0 || 1; return () => { a = (a + 0x6D2B79F5) >>> 0; let t = a; t = Math.imul(t ^ (t >>> 15), t | 1); t ^= t + Math.imul(t ^ (t >>> 7), t | 61); return ((t ^ (t >>> 14)) >>> 0) / 4294967296; }; }
  const pick = (r, a) => a[Math.floor(r() * a.length) % a.length];
  const wpick = (r, a, w) => { const s = w.reduce((x, y) => x + y, 0); let q = r() * s; for (let i = 0; i < a.length; i++) { q -= w[i]; if (q <= 0) return a[i]; } return a[a.length - 1]; };
  const clone = (o) => JSON.parse(JSON.stringify(o));
  const clamp = (v, lo, hi) => Math.max(lo, Math.min(hi, v));
  const num = (v) => { let s = String(+(+v).toFixed(2)); if (!s.includes(".")) s += ".0"; return s.replace(/^0\./, ".").replace(/^-0\./, "-."); };   /* always FIX */
  const nint = (v) => String(Math.round(v));
  const hashStr = (s) => { let h = 2166136261; for (const ch of String(s)) h = Math.imul(h ^ ch.charCodeAt(0), 16777619) >>> 0; return h; };
  /* a choice drawn by how wild: w 0..1 (the part's WILD plus the global CAOS); list ordered soft -> wild */
  const wildPick = (r, list, w) => { const n = list.length, c = clamp(w, 0, 1) * (n - 1); return list[clamp(Math.round(c + (r() - .5) * Math.max(1.5, n * .55)), 0, n - 1)]; };
  const lerp = (a, b, t) => a + (b - a) * t;

  /* ==================================================================== theory */
  const SCALES = { "menor": [0, 2, 3, 5, 7, 8, 10], "mayor": [0, 2, 4, 5, 7, 9, 11], "penta m": [0, 3, 5, 7, 10], "penta M": [0, 2, 4, 7, 9], "dórica": [0, 2, 3, 5, 7, 9, 10],
    "mixolidia": [0, 2, 4, 5, 7, 9, 10], "frigia": [0, 1, 3, 5, 7, 8, 10], "lidia": [0, 2, 4, 6, 7, 9, 11], "blues": [0, 3, 5, 6, 7, 10], "húngara": [0, 2, 3, 6, 7, 8, 11],
    "tonos": [0, 2, 4, 6, 8, 10], "cromática": [0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11] };
  const SCALE_ORDER = Object.keys(SCALES);
  const JI = [1, 16 / 15, 10 / 9, 6 / 5, 5 / 4, 4 / 3, 45 / 32, 3 / 2, 8 / 5, 5 / 3, 16 / 9, 15 / 8];
  const RDEN = 36;   /* a ratio table's character: ratio x 36 ('$' the root, 'H' the octave, 'x' a 6th above it) */
  function ratioCode(semi) { const o = Math.floor(semi / 12), k = ((semi % 12) + 12) % 12; let c = Math.round(RDEN * JI[k] * 2 ** o); if (c === 34 || c === 39 || c === 92) c++; return clamp(c, 33, 126); }
  const ratioChar = (semi) => String.fromCharCode(ratioCode(semi));
  const semiChar = (x) => { let c = 48 + x; if (c === 92) c = 91; return String.fromCharCode(clamp(c, 35, 126)); };
  const NOTE = ["C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"];
  const INTV = ["tónica", "2ª m", "2ª", "3ª m", "3ª", "4ª", "tritono", "5ª", "6ª m", "6ª", "7ª m", "7ª", "8va"];
  const ivName = (x) => x >= 12 ? `${INTV[x % 12]}+8va` : INTV[x];
  /* progressions, soft -> wild: degrees of the scale ("deg") or plain semitones */
  const PROGS = [
    ["pedal", "pedal: un acorde", { semis: [0, 0, 0, 0] }],
    ["I-V-vi-IV", "I–V–vi–IV (pop)", { deg: [0, 4, 5, 3] }],
    ["i-VI-III-VII", "i–VI–III–VII (épica menor)", { deg: [0, 5, 2, 6] }],
    ["ii-V-I-vi", "ii–V–I–vi (jazz)", { deg: [1, 4, 0, 5] }],
    ["modal", "vamp modal i–IV", { deg: [0, 3, 0, 3] }],
    ["andaluza", "andaluza i–bVII–bVI–V", { semis: [0, 10, 8, 7] }],
    ["cuartas", "ciclo de cuartas", { semis: [0, 5, 10, 3] }],
    ["frigio", "frigio i–bII", { semis: [0, 1, 0, 1] }],
    ["cromática", "cromática 0–1–2–1", { semis: [0, 1, 2, 1] }],
    ["aumentada", "terceras mayores 0–4–8", { semis: [0, 4, 8, 4] }],
    ["tritono", "tritono 0–6", { semis: [0, 6, 0, 6] }]];
  const progSemis = (key, scale) => { const p = PROGS.find((x) => x[0] === key)[2], sc = SCALES[scale]; if (p.semis) return p.semis.slice(); return p.deg.map((d) => sc[d % sc.length] + 12 * Math.floor(d / sc.length)).map((x) => x % 12); };

  /* ==================================================================== FUNC: what the sections hold */
  const TIMBRES = [ /* soft -> wild; ph: needs its own phase (a ph() state); H: done on the note()/chord() helpers too */
    ["SENO", "seno", "un seno; el filtro le suma su propio armónico (auto-FM)", 1],
    ["PULSO", "pulso PWM", "cuadrada de ancho variable: el filtro mueve el ancho (PWM)", 0],
    ["SAW", "sierra", "sierra; el filtro la lleva de seno a sierra", 0],
    ["SUPER", "supersaw", "tres sierras desafinadas en Hz fijos: batido ancho", 0],
    ["FM", "FM", "un seno que empuja la fase de otro: relación e índice", 0],
    ["RUIDO", "ruido", "ruido metido en la fase: soplo, aire", 1],
    ["FOLD", "wavefold", "el seno plegado sobre sí mismo: más plegado, más armónicos", 1],
    ["RING", "ring mod", "por un seno de frecuencia fija: inarmónico, campana", 1],
    ["SYNC", "hard sync", "un seno reiniciado a la altura de la nota: el filtro barre la relación", 0],
    ["CRUSH", "bitcrush", "pocos niveles de amplitud: escalones", 1],
    ["S&H", "sample&hold", "la fase en escalones: lo-fi, digital", 0],
    /* (Phase D, v3) the library's: a plucked string on the part's line, a fold moved by chaos */
    ["KS", "cuerda", "Karplus-Strong: un golpe de ruido que suena como cuerda (la línea de la parte)", 0],
    ["CAOS", "caos", "un atractor de Lorenz pliega el seno: nunca se repite igual", 0]];
  const TIM_KEYS = TIMBRES.map((x) => x[0]);
  const TIM_H = new Set(TIMBRES.filter((x) => x[3]).map((x) => x[0]));
  const CHORD_TIMS = ["SENO", "RUIDO", "FOLD", "RING", "CRUSH", "SAW"];   /* chords: chord() and a shaper (SAW: drive) */
  const ENVS = [["PLUCK", "pluck: golpe y caída"], ["GATE", "gate: abre y corta"], ["PAD", "pad: crece y se apaga"]];
  const FILTS = [["ABIERTO", "abierto"], ["CERRADO", "cerrado (oscuro)"], ["BARRIDO", "barrido por la envolvente"], ["LFO", "LFO lento"], ["LP", "LP real de un polo (usa un estado)"]];
  const KITS = [["ACUSTICO", "los helpers tal cual"], ["8BIT", "cuantizados a pocos niveles"], ["FOLD", "plegados: saturan y brillan"], ["METAL", "por una cuadrada: metálicos"]];
  const PATS = [["RECTO", "todos los pasos"], ["EUCLID", "euclideano k/n"], ["DENSO", "densidad al azar (fija)"], ["SINCOPA", "euclideano corrido"], ["POLI3", "polirritmo 3:4"], ["POLI5", "polirritmo 5:8"],
    ["CA", "autómata celular (reglas 30, 90, 110): un paso por célula"]];
  const KICKS = [["4X4", "en negras"], ["MEDIO", "cada dos tiempos"], ["EU", "eu(): dos euclideanos al azar"], ["3-3-2", "cada tiempo y medio"], ["EUK", "euclideano k/n en corcheas"]];
  const SNARES = [["NO", "sin caja"], ["2Y4", "en 2 y 4"], ["EN3", "en el 3 (halftime)"], ["EU", "eu() al azar"], ["REDOBLE", "redoble al final del compás"]];
  const HATS = [["NO", "sin hats"], ["8VOS", "corcheas"], ["CONTRA", "a contratiempo"], ["16VOS", "semicorcheas"], ["AZAR", "semicorcheas al azar"]];
  const ARPS = [["ESCALA", "pasos de la escala"], ["SUBE", "sube"], ["BAJA", "baja"], ["PENDULO", "sube y baja"], ["ACORDE", "notas del acorde (sigue la armonía)"], ["AZAR", "al azar"], ["SALTOS", "saltos grandes"]];
  const BASSES = [["RAIZ", "la raíz", [0]], ["OCTAVAS", "raíz y octava", [0, 12]], ["QUINTA", "raíz, quinta, octava", [0, 7, 12, 7]], ["CAMINA", "camina por la escala", null], ["ACID", "acid: octavas en semicorcheas", [0, 0, 12, 0, 10, 0, 7, 12]], ["ARPEG", "arpegio del acorde", [0, 3, 7, 10]]];
  const RATES = [[.5, "1 cada 2 tiempos"], [1, "1 por tiempo"], [2, "corcheas"], [4, "semicorcheas"]];
  const PARTS = [["bajo", "BAJO"], ["lead", "LEAD"], ["acordes", "ACORDES"], ["drums", "BATERIA"]];

  /* the rows a section's dice draws, each its own: (r, w) -> value. w: how wild (0..1) */
  const ROWS = {
    timbre: {
      tim: (r, w, part) => part === "acordes" ? wildPick(r, CHORD_TIMS, w) : wildPick(r, TIM_KEYS, w),
      env: (r, w, part) => part === "acordes" ? wpick(r, ["PAD", "PLUCK", "GATE"], [3, 2, 2]) : part === "bajo" ? wpick(r, ["PLUCK", "GATE", "PAD"], [3, 3, 1]) : wpick(r, ["PLUCK", "GATE", "PAD"], [3, 2, 2]),
      filt: (r, w) => wpick(r, ["ABIERTO", "CERRADO", "BARRIDO", "LFO", "LP"], [2, 1.5, 3, 2.5, 1]),
      wild: (r, w) => clamp(w * .85 + r() * .3, 0, 1),
      kit: (r, w) => wildPick(r, ["ACUSTICO", "ACUSTICO", "8BIT", "FOLD", "METAL"], w),
    },
    ritmo: {
      pat: (r, w) => wildPick(r, ["RECTO", "EUCLID", "SINCOPA", "DENSO", "POLI3", "POLI5", "CA"], w),
      k: (r, w) => pick(r, [3, 5, 7, 9, 11]), n: (r) => pick(r, [8, 12, 16]), dens: (r, w) => +(.35 + r() * .5).toFixed(2),
      swing: (r, w) => r() < .45 ? 0 : +(pick(r, [.2, .3, .4, .5])).toFixed(2),
      kick: (r, w) => wildPick(r, ["4X4", "4X4", "MEDIO", "EU", "EUK", "3-3-2"], w),
      snare: (r, w) => wildPick(r, ["2Y4", "2Y4", "EN3", "NO", "EU", "REDOBLE"], w),
      hat: (r, w) => wildPick(r, ["8VOS", "CONTRA", "16VOS", "AZAR", "NO"], w * .8 + r() * .2),
      seed: (r) => 1 + Math.floor(r() * 250),
    },
    melodia: {
      escala: (r, w) => wildPick(r, SCALE_ORDER, w),
      arp: (r, w) => wildPick(r, ["ESCALA", "SUBE", "PENDULO", "ACORDE", "BAJA", "AZAR", "SALTOS"], w),
      oct: (r, w) => r() < .35 + w * .4 ? 2 : 1,
      largo: (r, w) => wildPick(r, [8, 4, 6, 8, 3, 5, 7], w),
      rate: (r, w) => wpick(r, [.5, 1, 2, 4], [1, 2, 3, 3 + w * 3]),
      cyr: (r) => r() < .35 ? 1 : 0,
      notas: (r) => 1 + Math.floor(r() * 1e6),
    },
    armonia: {
      prog: (r, w) => wildPick(r, PROGS.map((p) => p[0]), w),
      cada: (r) => pick(r, [2, 4, 4, 8]),
      bajo: (r, w) => wildPick(r, ["RAIZ", "OCTAVAS", "QUINTA", "CAMINA", "ARPEG", "ACID"], w),
      brate: (r, w) => wpick(r, [1, 2, 4], [1, 3, 1.5 + w * 2]),
    },
  };
  const SECTIONS = { timbre: "TIMBRE", ritmo: "RITMO", melodia: "MELODIA", armonia: "ARMONIA" };

  function rollTimbrePart(r, w, part, cur) {
    if (part === "drums") return { on: cur ? cur.on : true, kit: ROWS.timbre.kit(r, w), wild: ROWS.timbre.wild(r, w) };
    return { on: cur ? cur.on : true, tim: ROWS.timbre.tim(r, w, part), env: ROWS.timbre.env(r, w, part), filt: ROWS.timbre.filt(r, w), wild: ROWS.timbre.wild(r, w) };
  }
  /* the arrangement: which parts play (a character of its own: bass and drums, an ambient pair, the four) */
  const ARRS = [[["bajo", "drums", "lead"], 30], [["bajo", "drums", "acordes"], 15], [["lead", "acordes"], 10], [["bajo", "lead", "acordes"], 10], [["drums", "lead"], 10], [["bajo", "lead", "acordes", "drums"], 12], [["bajo", "drums"], 8], [["acordes", "drums"], 5]];
  function rollArr(r, cur, locks) {
    const a = wpick(r, ARRS.map((x) => x[0]), ARRS.map((x) => x[1]));
    const on = {}; for (const [p] of PARTS) on[p] = locks[p] && cur[p] ? cur[p].on : a.includes(p);
    if (!Object.values(on).some(Boolean)) on.lead = true;
    return on;
  }
  function rollSection(sec, r, w, cur = {}, locks = {}) {
    if (sec === "timbre") { const on = rollArr(r, cur, locks), o = {}; for (const [p] of PARTS) { o[p] = locks[p] ? cur[p] : rollTimbrePart(r, clamp(w + (r() - .5) * .3, 0, 1), p, cur[p]); if (!locks[p]) o[p].on = on[p]; } return o; }
    const o = {}; for (const [k, f] of Object.entries(ROWS[sec])) o[k] = locks[k] && cur[k] != null ? cur[k] : f(r, w);
    return o;
  }
  function funcDefaults() {
    return { caos: 25, bpm: 120, root: 0, locks: {}, rowLocks: {},
      timbre: { bajo: { on: true, tim: "PULSO", env: "PLUCK", filt: "BARRIDO", wild: .3 }, lead: { on: true, tim: "FM", env: "PLUCK", filt: "LFO", wild: .35 },
        acordes: { on: false, tim: "FOLD", env: "PAD", filt: "ABIERTO", wild: .2 }, drums: { on: true, kit: "ACUSTICO", wild: .2 } },
      ritmo: { pat: "EUCLID", k: 5, n: 8, dens: .6, swing: .3, kick: "4X4", snare: "2Y4", hat: "CONTRA", seed: 17 },
      melodia: { escala: "dórica", arp: "PENDULO", oct: 2, largo: 8, rate: 2, cyr: 1, notas: 4021 },
      armonia: { prog: "i-VI-III-VII", cada: 4, bajo: "QUINTA", brate: 2 } };
  }

  /* ==================================================================== FUNC: the program, built from the sections */
  /* the melody: semitones over the key (or over the chord's root for ACORDE), within oct octaves */
  function melodyNotes(M, w) {
    const r = rng(M.notas * 7 + 3), sc = SCALES[M.escala] || SCALES.menor, L = M.largo, span = M.oct * 12;
    const pool = []; for (let o = 0; o < 3; o++) for (const x of sc) { const v = x + 12 * o; if (v <= Math.min(span, 21)) pool.push(v); }
    const chordT = [0, sc[2 % sc.length] || 3, sc[4 % sc.length] || 7, 12, (sc[2 % sc.length] || 3) + 12, (sc[4 % sc.length] || 7) + 12].filter((v) => v <= span + 7);
    const out = [];
    switch (M.arp) {
      case "SUBE": for (let i = 0; i < L; i++) out.push(pool[Math.floor(i * (pool.length - 1) / Math.max(1, L - 1))]); break;
      case "BAJA": for (let i = 0; i < L; i++) out.push(pool[pool.length - 1 - Math.floor(i * (pool.length - 1) / Math.max(1, L - 1))]); break;
      case "PENDULO": { const h = Math.ceil(L / 2); for (let i = 0; i < L; i++) { const j = i < h ? i : L - i; out.push(pool[Math.floor(j * (pool.length - 1) / Math.max(1, h))]); } break; }
      case "ACORDE": for (let i = 0; i < L; i++) out.push(chordT[(i * (1 + Math.floor(r() * 2))) % chordT.length]); break;
      case "AZAR": for (let i = 0; i < L; i++) out.push(pick(r, pool)); break;
      case "SALTOS": for (let i = 0; i < L; i++) out.push(i % 2 ? pick(r, pool.slice(-Math.ceil(pool.length / 2))) : pick(r, pool.slice(0, Math.ceil(pool.length / 3)))); break;
      default: { let j = Math.floor(r() * Math.min(4, pool.length)); for (let i = 0; i < L; i++) { out.push(pool[j]); j = clamp(j + pick(r, [-2, -1, -1, 1, 1, 2, 0]), 0, pool.length - 1); } }
    }
    /* (the walk's first note on a strong degree: the phrase sits) */
    if (M.arp !== "AZAR" && M.arp !== "SALTOS" && out.length) out[0] = M.arp === "BAJA" ? out[0] : out[0] % 12 === 0 ? out[0] : 0;
    return out.map((v) => clamp(v, 0, 21));
  }
  function bassNotes(H, M) {
    const sc = SCALES[M.escala] || SCALES.menor, b = BASSES.find((x) => x[0] === H.bajo) || BASSES[0];
    if (b[2]) return b[0] === "ARPEG" ? [0, sc[2 % sc.length], sc[4 % sc.length], 12] : b[2].slice();
    return [0, sc[1], sc[2], sc[3 % sc.length], sc[4 % sc.length], sc[3 % sc.length], sc[2], sc[1]];
  }
  const ageOf = (rate) => rate === 4 ? "bq*4%1" : rate === 2 ? "bq*2%1" : rate === 1 ? "bq%1" : "bq/2%1";
  const stepOf = (rate) => rate === 4 ? "st" : rate === 2 ? "(st>>1)" : rate === 1 ? "(st>>2)" : "(st>>3)";
  const log2 = (x) => Math.round(Math.log2(x));

  /* a rhythm gate on a step index q (INT 0/1): RITMO's pattern; "" none */
  function gateOf(Rt, q, salt = 0) {
    switch (Rt.pat) {
      case "EUCLID": return `(${q}*${Rt.k}%${Rt.n}<${Math.min(Rt.k, Rt.n - 1)})`;
      case "SINCOPA": return `((${q}+${1 + (salt + Rt.seed) % 3})*${Rt.k}%${Rt.n}<${Math.min(Rt.k, Rt.n - 1)})`;
      case "DENSO": return `(rnd(${q}+${Rt.seed + salt})&255<${Math.round(Rt.dens * 256)})`;
      case "POLI3": return salt ? "" : `(${q}%3<1)`;
      case "POLI5": return salt ? "" : `(${q}*5%8<5)`;
      case "CA": return `ca(${[30, 90, 110][(Rt.seed + salt) % 3]},${q}+${(Rt.seed * 7 + salt) & 31})`;
      default: return "";
    }
  }
  /* a timbre on a phase x (ph) with brightness b; wild w 0..1 */
  function oscOf(tim, x, b, w) {
    const k = (lo, hi) => num(lerp(lo, hi, w)), cb = /^[.\d]+$/.test(b), bv = cb ? parseFloat(b) : 0;
    const bk = (lo, hi) => cb ? num(bv * lerp(lo, hi, w)) : `${b}*${k(lo, hi)}`;
    switch (tim) {
      case "SENO": return `sin(${x}+sin(${x})*${bk(.4, 2.5)})`;
      case "SAW": return cb && bv > .7 ? `saw(${x})` : `(sin(${x})+saw(${x})*${b})`;
      case "PULSO": return cb ? `(sqr(${x})-sqr(${x}+${num(bv * .45 + .04)}))*.6` : `(sqr(${x})-sqr(${x}+${b}*.45+.04))*.6`;
      case "SUPER": return `(saw(${x})+saw(${x}+T*${k(.4, 4)})+saw(${x}-T*${k(.7, 6)}))*.4`;
      case "FM": return `sin(${x}+sin(${x}*${Math.round(lerp(1, 7, w)) + (w > .5 ? 0 : 1)})*${bk(1, 7)})`;
      case "RUIDO": return `sin(${x}+rnd(T)*${bk(.15, 1.2)})`;
      case "FOLD": return `sin(sin(${x})*${cb ? num(1 + bv * lerp(1.5, 9, w)) : `(1+${b}*${k(1.5, 9)})`})`;
      case "RING": return `sin(${x})*sin(T*${Math.round(lerp(90, 1900, w))})`;
      case "SYNC": return `sin(${x}*${cb ? num(1 + bv * lerp(1.5, 7, w)) : `(1+${b}*${k(1.5, 7)})`})`;
      case "CRUSH": { const q = Math.round(lerp(6, 2, w)); return `floor(sin(${x})*${q})/${q}`; }
      case "S&H": { const q = Math.round(lerp(12, 3, w)); return `saw(floor(${x}*${q})/${q})`; }
    }
    return `sin(${x})`;
  }
  /* (Phase D, v3) a timbre from the library on a note m (MIDI, an expression), brightness b, wild w; age a's text (KS's
     strike). No phase state of its own (FUNC's library programs take no ph() lp() state): nw() reads the voice's t */
  function libOsc(tim, m, b, w, age) {
    const k = (lo, hi) => num(lerp(lo, hi, w)), cb = /^[.\d]+$/.test(b), bv = cb ? parseFloat(b) : 0;
    const bk = (lo, hi) => cb ? num(bv * lerp(lo, hi, w)) : `${b}*${k(lo, hi)}`;
    switch (tim) {
      case "SENO": return `fm(${m},1,${bk(.3, 2)})`;
      case "SAW": return `sw(${m})`;
      case "PULSO": return cb ? `pl(${m},${num(bv * .45 + .05)})` : `pl(${m},${b}*.45+.05)`;
      case "SUPER": return `ss(${m},${k(.08, .4)})`;
      case "FM": return `fm(${m},${Math.round(lerp(1, 7, w)) + (w > .5 ? 0 : 1)},${bk(1, 6)})`;
      case "RUIDO": return `sin(nw(${m})+rnd(T)*${bk(.15, 1.2)})`;
      case "FOLD": return `fo(sin(nw(${m})),${cb ? num(1 + bv * lerp(1.5, 7, w)) : `1+${b}*${k(1.5, 7)}`})`;
      case "RING": return `sin(nw(${m}))*sin(nw(${m}+${Math.round(lerp(5, 31, w))}.3))`;
      case "SYNC": return `sin(nw(${m})*${cb ? num(1 + bv * lerp(1.5, 7, w)) : `(1+${b}*${k(1.5, 7)})`})`;
      case "CRUSH": return `cr(sin(nw(${m})),${Math.round(lerp(6, 2, w))})`;
      case "S&H": return `ds(sw(${m}),${Math.round(lerp(4000, 900, w))})`;
      case "KS": return `ks(rnd(T)*(${age}<.03),${m},${num(lerp(.996, .985, w))})*1.5`;
      case "CAOS": return `fo(sin(nw(${m})),1+(lz(.04,10,28,2.667)+1)*${bk(1, 4)})`;
    }
    return `sin(nw(${m}))`;
  }
  /* a shaper on a helper's output y (note() / chord()): the timbres that do not need a phase */
  function shapeOf(tim, y, w) {
    const k = (lo, hi) => num(lerp(lo, hi, w));
    switch (tim) {
      case "FOLD": return `sin(${y}*${k(2, 9)})`;
      case "RING": return `${y}*sin(T*${Math.round(lerp(90, 1900, w))})`;
      case "RUIDO": return `${y}*(1+rnd(T)*${k(.4, 2)})`;
      case "CRUSH": return `floor(${y}*${Math.round(lerp(8, 2, w))})/${Math.round(lerp(8, 2, w))}`;
      case "SAW": case "PULSO": case "SUPER": case "FM": case "SYNC": case "S&H": return `sat(${y}*${k(3, 9)})`;
    }
    return y;
  }
  /* the brightness: FILTRO; e the envelope's text (for BARRIDO) */
  function brightOf(filt, e, w) {
    switch (filt) {
      case "CERRADO": return num(lerp(.25, .4, w));
      case "BARRIDO": return e;
      case "LFO": return `(tri(bq/${pick(rng(Math.round(w * 97)), [2, 4, 8])})*.4+.6)`;
      default: return num(lerp(.8, 1, w));
    }
  }
  function envOf(env, age, w, rate) {
    switch (env) {
      case "GATE": return `(${age}<${num(lerp(.7, .35, w))})`;
      case "PAD": return `sin(${age}*.5)`;
      default: return `(1-${age})`;
    }
  }
  /* everything the program will be, before the budget: which parts as what */
  function plan(P) {
    const T = P.timbre, ca = P.caos / 100;
    const W = (p) => clamp((T[p].wild || 0) * .75 + ca * .5, 0, 1);
    const pl = { parts: {}, W };
    for (const [p] of PARTS) if (T[p] && T[p].on) pl.parts[p] = { tier: 0 };
    return pl;
  }
  /* a part's text at its tier; ctx says what the skeleton gives (g, h, the swing) and the states used */
  function partText(p, P, tier, ctx) {
    const T = P.timbre[p], Rt = P.ritmo, M = P.melodia, Hm = P.armonia, w = ctx.W(p);
    if (p === "drums") {
      if (tier >= 5) return null;
      const els = [], wd = w;
      const kk = { "4X4": "kick(bq%1)", "MEDIO": "kick(bq%2)", "3-3-2": "kick(bq*2%3/2)", "EU": `kick(bq*2%1/2)*eu(st>>1,${Rt.seed})`, "EUK": `kick(bq*2%1/2)*((st>>1)*${Rt.k}%${Rt.n}<${Math.min(Rt.k, Rt.n - 1)})` }[tier >= 3 && /EU/.test(Rt.kick) ? "4X4" : Rt.kick] || "kick(bq%1)";
      els.push(["kick", kk]);
      if (tier < 4) {
        const hh = { "8VOS": "hat(bq*2%1)", "CONTRA": "hat((bq+.5)%1)", "16VOS": "hat(bq*4%1/4)", "AZAR": `hat(bq*4%1/4)*(rnd(st+${Rt.seed})&3<${1 + Math.round(Rt.dens * 2)})` }[tier >= 2 && Rt.hat === "AZAR" ? "16VOS" : Rt.hat];
        if (hh) els.push(["hat", `${hh}*${num(.35 + wd * .15)}`]);
      }
      if (tier < 3) {
        const ss = { "2Y4": "snare((bq+1)%2)", "EN3": "snare((bq+2)%4)", "EU": `snare(bq*2%1/2)*eu(st>>1,${Rt.seed + 3})`, "REDOBLE": "snare(bq*4%1/4)*(st%16>11)" }[tier >= 2 && /EU|REDOBLE/.test(Rt.snare) ? "2Y4" : Rt.snare];
        if (ss) els.push(["snare", `${ss}*${num(.6)}`]);
      }
      let d = els.map((e) => e[1]).join("+");
      if (tier === 0 && T.kit !== "ACUSTICO") {
        const y = els.length > 1 ? `(${d})` : d;
        d = { "8BIT": `floor(${y}*${Math.round(lerp(5, 2, wd))})/${Math.round(lerp(5, 2, wd))}`, "FOLD": `sin(${y}*${num(lerp(1.5, 5, wd))})`, "METAL": `${y}*sqr(T*${Math.round(lerp(300, 1400, wd))})` }[T.kit];
      } else if (els.length > 1) d = `(${d})`;
      return { d, music: els.length, note: tier ? ["", "", "sin el carácter del kit", "sin caja", "solo bombo"][Math.min(tier, 4)] : "", els: els.map((e) => e[0]) };
    }
    if (p === "acordes") {
      if (tier >= 2) return null;
      const cada = Hm.cada, color = /mayor|lidia|mixolidia|penta M/.test(M.escala) ? .6 : .3;
      const col = num(w > .7 ? (color > .5 ? .8 : .45) : color);
      let age, gate = "";
      if (T.env === "PAD") age = cada === 2 ? "bq%2*2" : cada === 4 ? "bq%4" : "bq%8/2";
      else if (T.env === "PLUCK") age = "(bq+.5)%1*2";
      else { age = "bq*2%1/2"; if (tier === 0) gate = gateOf(Rt, "(st>>1)", 1); }
      let y = `chord(n-60+h,${age},${col})`;
      if (tier === 0 && T.tim !== "SENO") y = shapeOf(T.tim, y, w);
      const vol = num(T.tim === "SENO" ? .9 : .7);
      return { d: `${y}${gate ? "*" + gate : ""}*${vol}`, music: 4, needsH: true, note: tier ? "sin su timbre (chord() solo)" : "" };
    }
    /* bajo / lead */
    const isLead = p === "lead";
    if (tier >= 4) return null;
    const rate = isLead ? M.rate : Hm.brate;
    const notes = isLead ? melodyNotes(M, w) : bassNotes(Hm, M);
    const follow = !isLead || M.arp === "ACORDE";
    let q = stepOf(rate);
    if (isLead && M.cyr && tier < 2) q = `(${q}^(st>>4&1)*7)`;
    const idx = notes.length > 1 ? `[${q}]` : null;   /* (the table's own modulo: FO_TAB reads index % length) */
    const age = ageOf(rate);
    const gate = tier < 2 ? gateOf(Rt, stepOf(rate), isLead ? 0 : 1) : "";
    const wantPh = tier < 3 && ctx.phLeft > 0;
    const vol = num(isLead ? .5 : .65);
    if (wantPh) {                                     /* (Phase D, v3) the library's oscillator on the note (was ph()) */
      ctx.phLeft--;
      const tab = notes.map((v) => semiChar(v)).join("");
      const off = isLead ? (follow ? "n-96+h" : "n-48") : "n-120+h";
      const m = idx ? `${off}+"${tab}"${idx}` : `${off}+${tab.charCodeAt(0)}`;
      const e = envOf(T.env, age, w, rate);
      const useLp = T.filt === "LP" && tier === 0 && ctx.stLeft > 0;
      if (useLp) ctx.stLeft--;
      const b = tier >= 1 && T.filt !== "ABIERTO" ? num(.6) : useLp ? num(.9) : brightOf(T.filt === "LP" ? "BARRIDO" : T.filt, e, w);
      let tim = T.tim;
      if (tim === "KS") { if (ctx.ksUsed) tim = "SAW"; else ctx.ksUsed = true; }   /* (one line a part: one string) */
      let osc = libOsc(tim, m, b, w, age);
      if (useLp) osc = `rf(${osc},${e}*${Math.round(lerp(1500, 5000, w))}+${isLead ? 300 : 80},.5)`;
      const d = `${osc}*${e}${gate ? "*" + gate : ""}`;
      return { d, fnDef: "", ph: true, needsH: follow, music: 0, env: e, note: tier === 1 && T.filt !== "ABIERTO" ? "filtro fijo (presupuesto)" : tier === 2 ? "sin el patrón de ritmo" : "", tab, notes };
    }
    /* helper path: note() with a shaper */
    const tab = notes.map((v) => semiChar(v)).join("");
    const off = isLead ? (follow ? "n-96+h" : "n-48") : "n-120+h";
    const m = idx ? `${off}+"${tab}"${idx}` : `${off}+${tab.charCodeAt(0)}`;
    const ha = T.env === "GATE" ? `${age}*.15` : T.env === "PAD" ? `${age}*.5` : `${age}*${rate >= 4 ? 1 : 2}`;
    let y = `note(${m},${ha},${num(T.filt === "CERRADO" ? .1 : .8)})`;
    if (tier < 3) y = shapeOf(T.tim, y, w);
    const subst = !TIM_H.has(T.tim) && tier < 3 ? `${T.tim} sin estado libre: note() con drive` : "";
    return { d: `${y}${gate ? "*" + gate : ""}*${num(isLead ? .8 : .95)}`, music: 1, needsH: true, note: tier === 3 ? "note() sin timbre (presupuesto)" : subst, tab, notes };
  }
  /* the program from the sections at given tiers; act(slot) false: muted (SOLO / MUTE) */
  function assemble(P, tiers, act = () => true) {
    const pl = plan(P), phParts = ["lead", "bajo"].filter((p) => pl.parts[p] && (tiers[p] || 0) < 3).length;
    const ctx = { W: pl.W, phLeft: 2, stLeft: 2, fnLeft: 2, ksUsed: false, swing: P.ritmo.swing > 0 && (tiers.swing || 0) === 0 };
    const parts = {}, order = ["lead", "bajo", "acordes", "drums"];
    for (const p of order) if (pl.parts[p]) { const t = partText(p, P, tiers[p] || 0, ctx); if (t) parts[p] = t; }
    const H = P.armonia, M = P.melodia, semis = progSemis(H.prog, M.escala), cs = log2(H.cada * 4);
    const L = H.cada * 4;
    const terms = [];
    terms.push({ slot: "bq", kind: "def", d: ctx.swing ? `let bq=P%${L}-sin(P*2%1*.5)*${num(P.ritmo.swing / 4)}` : `let bq=P%${L}`, id: `let bq=P%${L}` });
    terms.push({ slot: "st", kind: "def", d: "let st=int(bq*4)", id: "let st=int(bq*4)" });   /* (dropped below when one use) */
    const useH = Object.entries(parts).some(([k, t]) => t.needsH && act(k)), useG = Object.entries(parts).some(([k, t]) => t.needsG && act(k));
    if (useH) terms.push({ slot: "h", kind: "def", d: `let h="${semis.map(semiChar).join("")}"[st>>${cs}]`, id: "let h=48" });
    if (useG) terms.push({ slot: "g", kind: "def", d: `let g="${semis.map(ratioChar).join("")}"[st>>${cs}]`, id: "let g=36" });
    /* an envelope used twice or more (BARRIDO, two parts at one rate): a local, computed once */
    const envs = {}; for (const p of order) if (parts[p] && parts[p].env && act(p)) { const t = parts[p], n = (t.d + (t.fnDef || "")).split(t.env).length - 1; envs[t.env] = (envs[t.env] || 0) + n; }
    const names = ["e", "f"]; let ni = 0;
    for (const [E, n] of Object.entries(envs)) if (n >= 2 && ni < names.length && /^\(1-|^sin\(|^\(bq/.test(E)) {
      const nm = names[ni++];
      terms.push({ slot: "env" + nm, kind: "def", d: `let ${nm}=${E}`, id: `let ${nm}=1.0` });
      for (const p of order) if (parts[p]) { parts[p].d = parts[p].d.split(E).join(nm); if (parts[p].fnDef) parts[p].fnDef = parts[p].fnDef.split(E).join(nm); }
    }
    for (const p of order) if (parts[p]) terms.push({ slot: p, kind: "voz", d: parts[p].d, fnDef: parts[p].fnDef || "", info: parts[p] });
    return { terms: optimize(terms, act), parts, ctx };
  }
  /* a local costs its definition (its own instructions and a SAVE) and a PUSH where used; written in place, its instructions
     each time. Each of st, h, g, e, f tried both ways: the cheaper, as the firmware counts (the same text otherwise) */
  const ST_IN = [[/\(st>>1\)/g, "int(bq*2)"], [/\(st>>2\)/g, "int(bq)"], [/\(st>>3\)/g, "int(bq/2)"], [/\bst>>3\b/g, "int(bq/2)"], [/\bst>>4\b/g, "int(bq/4)"], [/\bst>>5\b/g, "int(bq/8)"], [/\bst\b/g, "int(bq*4)"]];
  function inlineLocal(terms, slot) {
    const k = terms.findIndex((t) => t.slot === slot); if (k < 0) return null;
    const def = terms[k], name = def.d.match(/^let (\w+)=/)[1], expr = def.d.slice(def.d.indexOf("=") + 1);
    const sub = (x) => { if (!x) return x; if (slot === "st") { for (const [re, r] of ST_IN) x = x.replace(re, r); return x; } return x.replace(new RegExp(`\\b${name}\\b(?!\\()`, "g"), /^[\w.]+$/.test(expr) || /^"[^"]*"\[[^\]]*\]$/.test(expr) ? expr : `(${expr})`); };
    return terms.filter((t, i) => i !== k).map((t) => t.slot === "bq" ? t : { ...t, d: t.kind === "def" ? t.d.split("=")[0] + "=" + sub(t.d.slice(t.d.indexOf("=") + 1)) : sub(t.d), fnDef: sub(t.fnDef) });
  }
  function optimize(terms, act) {
    const cost = (ts) => { const c = FV.compile(join(textOfTerms(ts, act))); return c.rc ? 999 + c.n : c.n; };
    let best = terms, bc = cost(terms);
    for (const slot of ["enve", "envf", "g", "h", "st"]) { const t = inlineLocal(best, slot); if (!t) continue; const c = cost(t); if (c <= bc) { best = t; bc = c; } }
    return best;
  }
  function textOfTerms(terms, act = () => true) {
    const defs = terms.filter((t) => t.kind === "def"), v = terms.filter((t) => t.kind === "voz" && act(t.slot));
    const segs = [{ d: "func{" }];
    defs.forEach((t) => segs.push({ d: act(t.slot) ? t.d : t.id, s: t.slot }, { d: ";" }));
    for (const t of terms) if (t.kind === "voz" && act(t.slot) && t.fnDef) segs.push({ d: t.fnDef, s: t.slot });
    segs.push({ d: "return sat(" });
    v.forEach((t, k) => { if (k) segs.push({ d: "+" }); segs.push({ d: t.d, s: t.slot }); });
    if (!v.length) segs.push({ d: "0" });
    segs.push({ d: ");}" });
    return segs;
  }
  const join = (segs) => segs.map((g) => g.d).join("");
  /* the budget: the program as built must compile (64 instructions, 12 of stack, 32 bytes of tables, 2 states, 8 music voices,
     6 locals, 255 characters). Not by dropping parts: each part goes down a tier (its filter fixed, its rhythm gate, its
     phase given back, a drum less) in this order, and only when every tier is spent a part is left out */
  const DEGRADE = [["drums", 1], ["lead", 1], ["bajo", 1], ["acordes", 1], ["drums", 2], ["lead", 2], ["bajo", 2], ["swing", 1], ["drums", 3], ["drums", 4], ["bajo", 3], ["lead", 3],
    ["acordes", 2], ["drums", 5], ["bajo", 4], ["lead", 4]];
  function fitFunc(P) {
    const tiers = {}; let i = 0, steps = 0, last;
    const can = ([p, t]) => p === "swing" ? P.ritmo.swing > 0 && !tiers.swing : !!(P.timbre[p] && P.timbre[p].on && (tiers[p] || 0) < t);
    for (;;) {
      const a = assemble(P, tiers), text = join(textOfTerms(a.terms)), c = FV.compile(text);
      last = { a, text, c, tiers: { ...tiers }, steps };
      if (!c.rc) break;
      while (i < DEGRADE.length && !can(DEGRADE[i])) i++;
      if (i >= DEGRADE.length) break;
      tiers[DEGRADE[i][0]] = DEGRADE[i][1]; i++; steps++;
    }
    const want = PARTS.filter(([p]) => P.timbre[p] && P.timbre[p].on).map(([p]) => p);
    last.dropped = want.filter((p) => !last.a.parts[p]);
    return last;
  }

  /* how much a fit cost the program its character: a part left out, a timbre given back to note(), a gate, a filter */
  function damage(f) { let d = f.dropped.length * 10; for (const [p, t] of Object.entries(f.tiers)) d += p === "swing" ? 1.5 : (p === "lead" || p === "bajo") ? [0, 1, 2, 6, 10][t] : p === "drums" ? [0, .5, 1, 2, 3, 10][t] : [0, 1, 10][t]; return d; }
  /* GENERAR / a section's dice: n candidates drawn (the locked sections and rows kept), each fitted; the least damaged wins,
     and among the undamaged the one farthest from the recent ones (prev: their plans) */
  function protag(P) { const T = P.timbre; for (const p of ["lead", "bajo", "acordes"]) if (T[p].on) return T[p].tim; return "DRUMS"; }
  function sig(P) { const T = P.timbre; return [protag(P), PARTS.map(([p]) => T[p].on ? 1 : 0).join(""), T.drums.on ? T.drums.kit : "-", P.ritmo.pat, P.ritmo.kick, P.melodia.escala, P.melodia.arp, P.armonia.prog, P.melodia.rate, P.ritmo.hat].join("|"); }
  function sigDist(a, b) { const x = a.split("|"), y = b.split("|"), W = [2.2, 1.5, .8, .6, .6, .5, .5, .6, .6, .4]; let d = 0; for (let i = 0; i < x.length; i++) d += x[i] !== y[i] ? W[i] : 0; return d; }
  /* the same, then the best three heard for 1.5 s: the one farthest (measured) from the recent ones */
  function generateFuncNovel(P0, seed, sections, prev = [], recentF = [], tries = 12) {
    const all = generateFunc(P0, seed, sections, prev, tries, true), lo = all[0].dmg;
    let best = null;
    for (const c of all.filter((x) => x.dmg <= lo + 1).slice(0, 3)) {
      const f = features(render(c.f.text, 1.5, { bpm: c.P.bpm, note: 60 + c.P.root }) || new Float32Array(2048)); f.fam = c.sg.split("|")[0];
      const nov = f.loud < .02 ? -1 : recentF.length ? Math.min(...recentF.map((q) => distance(f, q).d)) : 1;
      if (!best || nov - c.dmg * .05 > best.nov - best.dmg * .05) best = { ...c, feat: f, nov };
    }
    return best;
  }
  function generateFunc(P0, seed, sections = Object.keys(SECTIONS), prev = [], tries = 12, list = false) {
    let best = null; const cands = [];
    for (let k = 0; k < tries; k++) {
      const r = rng((seed + k * 7919) * 2654435761 + 11), P = clone(P0), w = P.caos / 100;
      for (const sec of sections) if (!P.locks[sec]) P[sec] = rollSection(sec, r, clamp(w + (r() - .5) * .25, 0, 1), P[sec], sec === "timbre" ? (P.partLocks || {}) : (P.rowLocks[sec] || {}));
      const f = fitFunc(P), dmg = damage(f), sg = sig(P), nov = prev.length ? Math.min(...prev.map((q) => sigDist(sg, q))) : 5;
      /* the protagonist's timbre and the arrangement again soon: a penalty of their own */
      const x = sg.split("|"), rep = prev.reduce((a, q, i) => { const y = q.split("|"), near = i >= prev.length - 4; return a + (y[0] === x[0] ? (near ? 4 : 2) : 0) + (y[1] === x[1] && y[0] === x[0] ? 2 : 0) + (y[3] === x[3] && y[9] === x[9] ? .6 : 0); }, 0);
      const score = dmg * 2.5 - nov * 1.2 + rep;
      const c = { P, f, score, dmg, nov, sg }; cands.push(c);
      if (!best || score < best.score) best = c;
    }
    return list ? cands.sort((a, b) => a.score - b.score) : best;
  }

  /* ==================================================================== MATH: families */
  const BYTE_FAM = [
    ["SIERP", "Sierpinski / XOR", "bits cruzados de t: triángulos que se repiten en todas las escalas"],
    ["MELO", "melódica con tabla", "una tabla de notas leída con un reloj: escala de verdad"],
    ["POKEY", "POKEY", "cuadradas de ancho que se mueve y un bajo de bits enmascarados, como el chip de Atari"],
    ["FMI", "FM entera", "sin() de bytes empujando otra fase: campanas de 8 bits"],
    ["ECO", "eco por t corrido", "la misma fórmula un poco antes, a la mitad: un eco hecho de tiempo"],
    ["DRONE", "drone", "sierras lentas que se cruzan: un colchón que cambia solo"],
    ["PERC", "percusiva", "golpes con envolvente hecha de t: ritmo antes que nota"]];
  const FLOAT_FAM = [
    ["FM", "FM", "dos senos: relación e índice, con envolvente"],
    ["ADIT", "aditiva", "armónicos sumados con pesos: órgano, flauta, campana"],
    ["MELOF", "melódica con tabla", "la fase de la nota por una tabla de razones: una melodía en FLOAT"],
    ["SYNCF", "hard sync", "un seno reiniciado en cada ciclo de la nota: barridos de formante"],
    ["PM", "modulación de fase", "sin(cos(x)+4x): la fase empujada por su propio coseno, capas que brillan"],
    ["XORB", "bajo XOR", "la fase hecha byte y cruzada con XOR (la definitiva): un bajo áspero de bits"],
    ["DRONEF", "drone", "senos casi iguales que baten, lentos"],
    ["FOLDF", "wavefold / caos", "el seno plegado por un reloj: de suave a roto"]];
  /* a MATH term: { slot, name, kind voz|mod, d (a voice's text, or a mod's text with # for what it wraps), op (how a voice joins) } */
  const V = (slot, name, d, op, why, pieces) => ({ slot, name, kind: "voz", d, op, why, pieces: pieces || [] });
  const Md = (slot, name, d, why, pieces) => ({ slot, name, kind: "mod", d, why, pieces: pieces || [] });
  const sh = (r, lo, hi) => lo + Math.floor(r() * (hi - lo + 1));
  const SC_B = () => [SCALES.menor, SCALES["penta m"], SCALES.dórica, SCALES.mayor, SCALES.frigia, SCALES["penta M"], SCALES.húngara];
  /* a table of notes as multipliers of t: char - 32 = 16 x 2^(semitone/12) (16 the root) */
  const multTab = (notes) => notes.map((v) => { let c = Math.round(16 * 2 ** (v / 12)) + 32; if (c === 34 || c === 39 || c === 92) c++; return String.fromCharCode(clamp(c, 35, 126)); }).join("");
  function byteFamily(fam, r, w) {
    const R = sh(r, 10, 13) - Math.round(w * 1.5), T = [];
    switch (fam) {
      case "SIERP": {
        const a = sh(r, 4, 10), b = a + sh(r, 1, 6), k = pick(r, [1, 2, 3, 4, 5, 7, 9]);
        T.push(V("x", "XOR", pick(r, [`t*${k}&t>>${a}`, `(t^t>>${a})*${k}`, `t*(t>>${a}&t>>${b})`, `t&t>>${a}|t*${k}>>${Math.max(1, b - 3)}`, `(t*${k}&t>>${a})^t>>${b}`, `t*${k}&t>>${a}^t>>${b}`]), "|", "Bits de t cruzados entre sí: el patrón de Sierpinski, el mismo dibujo a todas las escalas."));
        if (w > .3 || r() < .5) T.push(V("y", "TRIÁNGULO", `t*${pick(r, [3, 5, 7, 11])}&t>>${b}`, pick(r, ["|", "^", "+"]), "Otro triángulo de bits, más agudo, que entra y sale."));
        if (w > .5 || r() < .25) T.push(Md("g", "GIRO", `(#)^t>>${R + 3}`, "Cada tanto todo se da vuelta por bits: la frase cambia de color."));
        break; }
      case "POKEY": {
        const k = pick(r, [1, 2, 3, 4]), a = sh(r, 9, 11), amp = pick(r, [96, 128, 64]);
        T.push(V("p", "PULSO", `((t*${k}&255)<(t>>${R - 3}&255))*${amp}`, "|", "Una cuadrada cuyo ancho sigue un reloj lento: PWM de 8 bits."));
        T.push(V("b", "POLY", pick(r, [`t>>${sh(r, 1, 3)}&(t>>${a}|t>>${a + 2})&${pick(r, [63, 127])}`, `(t>>${sh(r, 1, 3)})*(t>>${a}&3|1)&${pick(r, [63, 127])}`]), pick(r, ["|", "+"]), "Un bajo de bits enmascarados por otros bits: el polinomio del chip."));
        break; }
      case "ECO": {
        const k = pick(r, [1, 2, 3, 5]), a = sh(r, 4, 9), D = pick(r, [2048, 4096, 3072]);
        T.push(V("e", "ECO", pick(r, [`(t*${k}&t>>${a})+((t-${D})*${k}&(t-${D})>>${a})/2`, `(t*${k}>>${a}^t>>${a + 3})+((t-${D})*${k}>>${a}^(t-${D})>>${a + 3})/2`]), "|", `La misma fórmula ${D} muestras antes, a la mitad: un eco hecho corriendo t.`));
        break; }
      case "MELO": case "CHIP": {
        const sc = pick(r, SC_B()), L = pick(r, [4, 8]), pool = sc.concat(sc.map((x) => x + 12)).slice(0, fam === "CHIP" ? 12 : 9);
        const notes = Array.from({ length: L }, (_, i) => i === 0 ? 0 : pick(r, pool)), tab = multTab(notes), o = pick(r, [3, 4, 5]), Rm = fam === "CHIP" ? R - sh(r, 1, 3) : R;
        if (fam === "MELO") {
          T.push(V("m", "MELODÍA", pick(r, [`t*("${tab}"[t>>${Rm}&${L - 1}]-32)>>${o}`, `sin(t*("${tab}"[t>>${Rm}&${L - 1}]-32)>>${o})`, `t*("${tab}"[t>>${Rm}&${L - 1}]-32)>>${o}&t>>${Rm - 4}`]), "|", `Una tabla de ${L} notas (la escala, x16 la tónica) leída cada ${2 ** Rm} muestras.`));
          if (r() < .75) T.push(V("b", "BAJO", pick(r, [`t>>${pick(r, [2, 3])}&t>>${Rm + 2}`, `t*"${tab}"[t>>${Rm + 3}&${L - 1}]>>${o + 3}`, `t>>${pick(r, [1, 2])}`]), pick(r, ["|", "+"]), "Un bajo: la misma tabla más lenta, o una sierra que respira."));
          if (w > .45 || r() < .3) T.push(Md("e", "ENVOLVENTE", `(#)&-t>>${Rm - 6}`, "Cada nota arranca fuerte y se apaga: la máscara baja con el reloj."));
        } else {
          T.push(V("a", "ARPEGIO", `t*("${tab}"[t>>${Rm}&${L - 1}]-32)>>${o}&${pick(r, [128, 64])}`, "|", `Una cuadrada que arpegia ${L} notas cada ${2 ** Rm} muestras: el sonido de una consola.`));
          T.push(V("q", "BAJO", `t>>${pick(r, [1, 2, 3])}&${pick(r, [64, 32])}`, pick(r, ["|", "+"]), "Una cuadrada grave."));
          if (r() < .5 + w * .4) T.push(V("n", "RUIDO", `rnd(t>>${pick(r, [2, 3])})&(t>>${R + 1}&1)*${pick(r, [31, 63])}`, "+", "Un ruido en golpes: la batería de la consola."));
        }
        break; }
      case "FMI": {
        const c = pick(r, [1, 2, 3, 4, 6, 8]), m = pick(r, [3, 5, 7, 9, 11]), ix = sh(r, 0, 3);
        T.push(V("f", "FM", pick(r, [`sin(t*${c}+(sin(t*${m}>>${sh(r, 0, 2)})>>${ix})*(t>>${R}&${pick(r, [3, 7, 15])}))`, `sin(t*${c}+sin(t*${m}>>${sh(r, 1, 3)})*(t>>${R - 2}&3))`, `sin(t*${c})*sin(t*${m}>>${sh(r, 1, 3)})>>8`]), "|", "Un seno de 8 bits empujando (o multiplicando) a otro: el índice cambia con un reloj."));
        if (r() < .6) T.push(V("s", "SUB", `t>>${sh(r, 1, 4)}`, pick(r, ["+", "|", "^"]), "Una sierra grave para el peso."));
        break; }
      case "DRONE": {
        const a = sh(r, 2, 6);
        T.push(V("d", "DRONE", pick(r, [`t>>${a}^t>>${a + 1}|t>>${a + 3}`, `(t*2&t>>${a + 2})+(t*3&t>>${a + 3})`, `t>>${a}&t>>${a + 1}^t>>${a + 5}`, `(t>>${a}|t>>${a + 2})&t>>${a + 7}^t>>${a + 1}`, `t*${pick(r, [2, 3])}>>${a}^t>>${a + 4}`]), "|", "Sierras lentas cruzadas: un colchón grave que no se repite enseguida."));
        if (r() < .7) T.push(V("o", "OCTAVA", `t>>${Math.max(1, a - 1)}&t>>${R + 1}`, pick(r, ["+", "^"]), "Una octava arriba que aparece y desaparece."));
        break; }
      default: {
        const S = R + sh(r, 0, 2), M = 2 ** S - 1;
        T.push(V("k", "GOLPE", pick(r, [`(-t&${M})>>${S - 8}&t*${pick(r, [1, 2, 3])}`, `(-t&${M})>>${S - 8}&sin(t>>${pick(r, [1, 2])})`, `(-t&${M})>>${S - 8}&t>>${pick(r, [1, 2])}`]), "|", `Un golpe cada ${2 ** S} muestras que empieza fuerte y se apaga.`));
        if (r() < .8) T.push(V("h", "CONTRA", `(t&${2 ** (S - 1) - 1})>>${S - 9}&rnd(t)`, pick(r, ["|", "^"]), "Ruido en el contratiempo: un hat de bits."));
        if (w > .4 || r() < .3) T.push(Md("p", "POLI", `(#)*(t>>${S}%3>0)`, "Calla uno de cada tres golpes: polirritmo 3 contra 2."));
      }
    }
    return T;
  }
  function floatFamily(fam, r, w) {
    const T = [], L = sh(r, 11, 13) - Math.round(w * 1.5), env = () => `(1-(t&${2 ** L - 1})/${2 ** L}.)`;
    switch (fam) {
      case "FM": {
        const R = pick(r, w > .5 ? [1.41, 2.76, 3.5, 7, 1.5] : [2, 3, 1, .5, 4]), I = num(lerp(.6, 6, w) * (.6 + r() * .9));
        const ws = R === 1 ? "w" : Number.isInteger(R) ? "w*" + R : "w*" + num(R);
        T.push(V("f", "FM", pick(r, [`sin(w+sin(${ws})*${I}*${env()})`, `sin(w+sin(${ws})*${I}*(1+sin(t/${pick(r, [2000, 6000])}.))/2)`, `sin(w*2+sin(${ws})*${I})*${env()}`]), "+", `FM ${num(R)}:1, índice ${I}: con golpe, con LFO o fijo.`));
        if (r() < .5) T.push(V("s", "SUB", "sin(w/2)*.5", "+", "Un seno una octava abajo."));
        break; }
      case "ADIT": {
        const H = pick(r, [[1, 2, 3], [1, 3, 5, 7], [1, 2, 4, 8], [1, 2.76, 5.4], [1, 1.5, 2, 3], [2, 3, 5]]), g = H.map((h, i) => num(1 / (i + 1 + r() * 1.5)));
        T.push(V("a", "ARMÓNICOS", H.map((h, i) => `sin(w${h === 1 ? "" : "*" + (Number.isInteger(h) ? h : num(h))})*${g[i]}`).join("+"), "+", `Armónicos ${H.join(", ")} sumados: ${H[1] === 2.76 ? "campana" : H[1] === 3 ? "hueco, de clarinete" : H[1] === 1.5 ? "quintas, órgano de tubos" : "órgano"}.`));
        T.push(pick(r, [Md("v", "TRÉMOLO", `(#)*(1.5+sin(t/${pick(r, [400, 800, 1600])}.))/2.5`, "El volumen tiembla."), Md("e", "GOLPE", `(#)*${env()}`, "Cada tanto vuelve a sonar fuerte y cae.")]));
        break; }
      case "MELOF": {
        const sc = pick(r, [SCALES.menor, SCALES["penta m"], SCALES.dórica, SCALES.mayor, SCALES.frigia]), N = pick(r, [4, 8]), o = pick(r, [36, 18, 72]);
        const tab = Array.from({ length: N }, (_, i) => i === 0 ? 0 : pick(r, sc.concat([12]))).map(ratioChar).join("");
        T.push(V("m", "MELODÍA", pick(r, [`sin(w*"${tab}"[t>>${L}&${N - 1}]/${o})`, `sin(w*"${tab}"[t>>${L}&${N - 1}]/${o}+sin(w)*.6)`, `tri(w*"${tab}"[t>>${L}&${N - 1}]/${o})`]), "+", `Una tabla de ${N} razones (x36: $ la tónica, H la octava) leída cada ${2 ** L} muestras.`));
        if (r() < .75) T.push(Md("e", "GOLPE", `(#)*${env()}`, "Cada nota cae en línea recta."));
        break; }
      case "SYNCF": {
        T.push(V("y", "SYNC", pick(r, [`sin(w%1*(2+(t>>${L - 1}&7)))`, `sin(w%1*(2.5+sin(t/${pick(r, [3000, 9000])}.)*1.5))`, `saw(w%1*(1.5+(t>>${L}&3)))*.6`]), "+", "La fase de la nota (w%1) por una relación que se mueve: el ciclo se reinicia, barrido de formante."));
        if (r() < .5) T.push(Md("e", "GOLPE", `(#)*${env()}`, "Golpe y caída."));
        break; }
      case "PM": {
        const a = pick(r, [1, 2, 3, .5]), b = pick(r, [4, 3, 2, 5]);
        T.push(V("p", "PM", pick(r, [`sin(cos(w*${num(a)})+w*${b})*.6`, `sin(cos(w*${num(a)})*${num(lerp(1, 3, w))}+w*${b})*${env()}`]), "+", `La fase de la nota empujada por su propio coseno (${num(a)}:${b}): capas que brillan sin filtro.`));
        if (r() < .5) T.push(V("s", "SUB", "sin(w/2)*.5", "+", "Un seno una octava abajo."));
        break; }
      case "XORB": {
        const x = pick(r, [153, 85, 170, 51]);
        T.push(V("x", "XOR", `fix(int(w%1*256)^${x})/384`, "+", `La fase de la nota hecha byte y cruzada con ${x}: un bajo de bits, áspero.`));
        T.push(V("s", "SUB", "sin(w*.5)*.6", "+", "Un seno una octava abajo, el peso."));
        if (r() < .5) T.push(Md("e", "GOLPE", `(#)*${env()}`, "Golpe y caída."));
        break; }
      case "DRONEF": {
        const d = num(1 + .002 + r() * .01 + w * .03), I2 = pick(r, [1.5, 2, .5, 1.2, 3]);
        T.push(V("d", "DRONE", `sin(w)+sin(w*${d})+sin(w*${num(I2 * 1.003)})*.5`, "+", `Tres senos casi iguales (${d}) y un intervalo: baten lento.`));
        T.push(Md("v", "RESPIRA", `(#)*(2+sin(t/${pick(r, [6000, 12000, 24000])}.))/4`, "Un LFO muy lento sobre el volumen."));
        break; }
      default: {
        T.push(V("f", "FOLD", pick(r, [`sin(sin(w)*(1+(t>>${L - 1}&${pick(r, w > .5 ? [15, 31] : [3, 7])})))`, `sin(sin(w)*(3+sin(t/${pick(r, [2000, 5000])}.)*${pick(r, [2, 6])}))`]), "+", "El seno plegado más o menos según un reloj: de suave a roto."));
        if (r() < .5 + w * .3) T.push(V("r", "RING", `sin(w*${pick(r, [3, 5, 7])})*sin(t/${pick(r, [7, 13, 21])}.)`, "+", "Un armónico por un seno lento: ring."));
      }
    }
    return T;
  }
  /* MATH text: voices joined (BYTE by their ops, FLOAT summed and divided), mods wrapping */
  function mathSegs(eng, terms, act = () => true) {
    const v = terms.filter((t) => t.kind === "voz" && act(t.slot)), m = terms.filter((t) => t.kind === "mod" && act(t.slot));
    let segs = [];
    if (eng === "BYTE") v.forEach((t, k) => { if (k) segs.push({ d: t.op || "|" }); segs.push({ d: v.length > 1 ? `(${t.d})` : t.d, s: t.slot }); });
    else { v.forEach((t, k) => { if (k) segs.push({ d: "+" }); segs.push({ d: t.d, s: t.slot }); }); if (v.length > 1) segs = [{ d: "(" }, ...segs, { d: `)/${v.length}` }]; }
    if (!v.length) segs.push({ d: eng === "BYTE" ? "128" : "0." });
    for (const t of m) { const [a, b] = t.d.split("#"); segs = [{ d: a, s: t.slot }, ...segs, { d: b, s: t.slot }]; }
    return segs;
  }
  const mathLimits = (text) => ({ bank: text.length <= 63, user: text.length <= 255 });
  /* a MATH formula: a family (P.fams the chosen ones; avoid: the recent ones, for GENERAR to move), its terms (keep: the
     locked ones), within 63 characters (a bank's) or 255 (USER) and the compiler */
  function genMath(eng, P, seed, keep = {}, avoid = []) {
    const all = (eng === "BYTE" ? BYTE_FAM : FLOAT_FAM).map((f) => f[0]), fams = all.filter((f) => P.fams.includes(f));
    const r = rng(seed * 2654435761 + 7), w = P.caos / 100, lim = P.bank ? 63 : 255;
    const pool = fams.length ? fams : [all[0]], fresh = pool.filter((f) => !avoid.includes(f));
    const fam = keep.__fam || pick(r, fresh.length ? fresh : pool);
    const make = (f, rr) => eng === "BYTE" ? byteFamily(f, rr, w) : floatFamily(f, rr, w);
    let terms = null, text = "";
    for (let tries = 0; tries < 16; tries++) {
      const rr = rng(seed * 977 + tries * 131 + 1);
      terms = make(fam, rr).map((t) => keep[t.slot] && keep[t.slot].locked ? keep[t.slot] : t);
      /* USER (255): at times a voice of another family on top, a hybrid */
      if (!P.bank && rr() < .35 + w * .45) { const f2 = pick(rr, pool.filter((x) => x !== fam).concat(all.filter((x) => x !== fam)).slice(0, 4)), v2 = make(f2, rr).find((t) => t.kind === "voz");
        if (v2) terms.splice(terms.findIndex((t) => t.kind === "mod") < 0 ? terms.length : terms.findIndex((t) => t.kind === "mod"), 0, { ...v2, slot: "h" + v2.slot, name: v2.name + " (" + f2 + ")" }); }
      if (tries > 10) terms = terms.filter((t) => t.kind === "voz").slice(0, 1);
      text = join(mathSegs(eng, terms));
      if (!FV.compile(text).rc && text.length <= lim) break;
    }
    return { fam, terms, text };
  }
  /* GENERAR for MATH: a few candidates (the families rotated), each heard for 1.5 s; the one farthest from the recent ones
     (their measured features) wins; a near-silent one never */
  function genMathNovel(eng, P, seed, keep = {}, avoid = [], recentF = [], n = 10) {
    let best = null;
    for (let k = 0; k < n; k++) {
      const g = genMath(eng, P, seed + k * 7919, keep, avoid.concat(best ? [best.g.fam] : []));
      const f = features(render(g.text, 1.5, {}) || new Float32Array(2048)); f.fam = g.fam;
      const nov = f.loud < .02 ? -1 : recentF.length ? Math.min(...recentF.map((q) => distance(f, q).d)) : 1;
      if (!best || nov > best.nov) best = { g, f, nov };
      if (keep.__fam && k >= 2) break;
    }
    return best;
  }
  /* OTRO on one MATH term: the same family made again, that slot taken from it */
  function regenMathTerm(eng, snap, slot, seed) {
    for (let k = 0; k < 12; k++) {
      const rr = rng(seed * 31 + k * 7 + 3), made = eng === "BYTE" ? byteFamily(snap.fam, rr, snap.P.caos / 100) : floatFamily(snap.fam, rr, snap.P.caos / 100);
      const nt = made.find((t) => t.slot === slot); if (!nt) continue;
      const terms = snap.terms.map((t) => t.slot === slot ? nt : t), text = join(mathSegs(eng, terms));
      if (!FV.compile(text).rc && text.length <= (snap.P.bank ? 63 : 255) && text !== snap.text) return { terms, text };
    }
    return null;
  }

  /* ==================================================================== VARIAR (0..1) and MORPH */
  function varySection(P, sec, amt, seed) {
    const r = rng(seed * 31 + 5), w = clamp(P.caos / 100 + amt * .3, 0, 1);
    if (sec === "timbre") { for (const [p] of PARTS) { if (P.locks.timbre) break; if ((P.partLocks || {})[p]) continue; const cur = P.timbre[p], nw = rollTimbrePart(r, w, p, cur); for (const k of Object.keys(nw)) if (k !== "on" && r() < amt) cur[k] = k === "wild" ? clamp(cur[k] + (nw[k] - cur[k]) * amt, 0, 1) : nw[k]; } return; }
    if (P.locks[sec]) return;
    for (const [k, f] of Object.entries(ROWS[sec])) { if ((P.rowLocks[sec] || {})[k]) continue; if (r() < amt * (k === "notas" ? 1.4 : 1)) P[sec][k] = typeof P[sec][k] === "number" && k !== "notas" && k !== "seed" && !Number.isInteger(P[sec][k]) ? +lerp(P[sec][k], f(r, w), amt).toFixed(2) : f(r, w); }
  }
  function varyFunc(P0, amt, seed) { const P = clone(P0); for (const s of Object.keys(SECTIONS)) varySection(P, s, amt, seed + hashStr(s)); return P; }
  /* MATH: each unlocked term remade with probability amt; the numbers of the others nudged by amt */
  function varyMathText(text, amt, seed) {
    const r = rng(seed * 40503 + 7);
    let out = String(text).replace(/"([^"]{2,16})"/g, (m, d) => { const a = d.split(""); for (let i = 0; i < a.length; i++) if (r() < amt * .8) { const j = Math.floor(r() * a.length); [a[i], a[j]] = [a[j], a[i]]; } return `"${a.join("")}"`; });
    out = out.split(/("[^"]*")/).map((seg, i) => i % 2 ? seg : seg.replace(/(\d*\.\d+|\d+)/g, (m, _x, off, all) => {
      if (/[A-Za-z_]$/.test(all.slice(0, off))) return m;
      if (r() > amt) return m;
      const v = parseFloat(m);
      if (m.includes(".")) return num(clamp(v * (1 + (r() - .5) * 1.6 * amt), .01, 99)).replace(/\.0$/, ".");
      if (v === 0) return m;
      const prev = all.slice(Math.max(0, off - 2), off);
      if (/>>|<<$/.test(prev)) return String(clamp(v + (r() < .5 ? -1 : 1) * Math.max(1, Math.round(amt * 2)), 1, 18));
      if (v > 255) return String(Math.max(1, Math.round(v * (1 + (r() - .5) * amt))));
      return String(Math.max(1, v + (r() < .5 ? -1 : 1) * Math.max(1, Math.round(v * amt * .5))));
    })).join("");
    if (r() < amt) out = out.replace(/([^|&^])([|^])([^|&^])/, (m, a, o, b) => a + (o === "|" ? "^" : "|") + b);
    return out;
  }
  /* MORPH a FUNC: every row from A or from B by its own threshold (m 0..1); numbers in between */
  function morphFunc(A, B, m) {
    if (m <= 0) return clone(A); if (m >= 1) return clone(B);   /* (the ends exactly A and B: no number rounded on the way) */
    const P = clone(A), th = (key) => (hashStr(key) % 1000) / 1000;
    for (const sec of ["ritmo", "melodia", "armonia"]) for (const k of Object.keys(A[sec])) {
      const a = A[sec][k], b = B[sec][k];
      if (typeof a === "number" && typeof b === "number" && !["notas", "seed", "k", "n", "largo", "cada", "oct", "cyr", "rate", "brate"].includes(k)) P[sec][k] = +lerp(a, b, m).toFixed(2);
      else P[sec][k] = m > th(sec + k) * .9 + .05 ? b : a;
    }
    for (const [p] of PARTS) for (const k of Object.keys(A.timbre[p])) {
      const a = A.timbre[p][k], b = B.timbre[p][k];
      P.timbre[p][k] = typeof a === "number" ? +lerp(a, b, m).toFixed(2) : (m > th(p + k) * .9 + .05 ? b : a);
    }
    P.caos = Math.round(lerp(A.caos, B.caos, m)); P.bpm = Math.round(lerp(A.bpm, B.bpm, m));
    return P;
  }
  /* MORPH two MATH texts: the same shape (the numbers apart): the numbers in between; otherwise the terms crossed */
  function morphMath(eng, a, b, m, lim = 255) {
    const ta = a.text, tb = b.text, re = /(\d*\.\d+|\d+)/g, sa = ta.replace(re, "#"), sb = tb.replace(re, "#");
    if (m <= .02) return { text: ta, how: "A", terms: a.terms }; if (m >= .98) return { text: tb, how: "B", terms: b.terms };
    if (sa === sb) {
      const na = ta.match(re), nb = tb.match(re); let i = 0;
      const text = ta.replace(re, (x) => { const u = parseFloat(na[i]), v = parseFloat(nb[i]); i++; return x.includes(".") ? num(lerp(u, v, m)) : String(Math.round(lerp(u, v, m))); });
      if (text.length <= lim && !FV.compile(text).rc) return { text, how: "misma forma: los números en el medio", terms: null };
    }
    const va = a.terms.filter((t) => t.kind === "voz"), vb = b.terms.filter((t) => t.kind === "voz"), ma = a.terms.filter((t) => t.kind === "mod"), mb = b.terms.filter((t) => t.kind === "mod");
    const na = Math.round((1 - m) * va.length), nb = Math.round(m * vb.length);
    const A = va.slice(0, Math.max(1, na)).map((t) => ({ ...t, slot: "A" + t.slot })), B = vb.slice(0, Math.max(1, nb)).map((t) => ({ ...t, slot: "B" + t.slot }));
    let mods = (m < .5 ? ma : mb).slice(0, 1).map((t) => ({ ...t, slot: (m < .5 ? "A" : "B") + t.slot }));
    /* (the panel's MATH: within 63 characters) the mod given up first, then the longest voice of the side with more */
    for (;;) {
      const terms = [...A, ...B, ...mods], text = join(mathSegs(eng, terms));
      if (text.length <= lim && !FV.compile(text).rc) return { text, how: `cruza ${A.length + B.length} términos: ${A.length} de A, ${B.length} de B`, terms };
      if (mods.length) { mods = []; continue; }
      const side = A.length > B.length ? A : B.length > A.length ? B : null;
      if (!side) { if (A.length > 1) { A.sort((x, y) => x.d.length - y.d.length).pop(); continue; } if (B.length > 1) { B.sort((x, y) => x.d.length - y.d.length).pop(); continue; } break; }
      side.sort((x, y) => x.d.length - y.d.length).pop();
    }
    /* two voices that do not fit together: the nearer one, whole */
    return m < .5 ? { text: ta, how: "A (cruzadas no entran)", terms: a.terms } : { text: tb, how: "B (cruzadas no entran)", terms: b.terms };
  }


  /* ==================================================================== render and measure */
  /* a text played, 22 050 samples a second out: FUNC as the firmware runs it, at 44.1 kHz (t one a sample, the transport's
     beats in P), every other sample kept (a program with state, ph() lp() hp(), is stepped through the odd ones too: its
     phase and filters as the device's; the emulator's ph(440) measures 440 Hz). MATH with t at 8 kHz (C4) */
  function voice(text, opt = {}) {
    const c = FV.compile(text); if (c.rc) return null;
    const run = FV.machine(c), rate = 22050, e = { arr: [], u: new Array(16).fill(0), t: 0 }, bpm = opt.bpm || 120, note = opt.note != null ? opt.note : 60;
    const hz = 440 * 2 ** ((note - 69) / 12);
    for (let k = 0; k < 4; k++) { e.u[k] = 128; e.u[4 + k] = 32768; }
    e.u[8] = note; e.u[9] = 100; e.u[12] = Math.floor(hz * 65536); e.u[13] = Math.floor(44100 * 60 / bpm); e.bps = e.u[13];
    const isF = !!c.func, tr = 8000 * 2 ** ((note - 60) / 12), FR = 44100, st = c.nstate > 0;
    const at = (j) => { e.arr[0] = j >>> 0; e.arr[1] = Math.floor(((j * hz / FR) % 1) * 65536) >>> 0; e.arr[2] = Math.floor(j * 65536 / FR) >>> 0; e.arr[12] = Math.floor(j * 65536 * bpm / 60 / FR) & 0x7fffffff; e.t = j >>> 0; };
    return { c, rate, isInt: c.ty === FV.FT_INT, next(i) {
      let v;
      if (isF) { at(i * 2); v = run(e); if (st) { at(i * 2 + 1); run(e); } }
      else { const tf = i * tr / rate, t = Math.floor(tf); e.arr[0] = t >>> 0; e.arr[1] = Math.floor(tf * 2048) >>> 0; e.arr[2] = Math.floor(i * 65536 / rate) >>> 0; e.t = t >>> 0; v = run(e); }
      if (c.ty === FV.FT_INT) return ((v & 255) - 128) / 128;
      const s = (v | 0) >> 1; return Math.max(-32767, Math.min(32767, s)) / 32768;
    } };
  }
  function render(text, secs, opt) {
    const vc = voice(text, opt); if (!vc) return null;
    const n = Math.floor(secs * vc.rate), out = new Float32Array(n); let x1 = 0, y1 = 0;
    for (let i = 0; i < n; i++) { let x = vc.next(i); if (vc.isInt) { const y = x - x1 + .995 * y1; x1 = x; y1 = y; x = y; } out[i] = x; }
    return out;
  }
  /* a small FFT */
  function fft(re, im) { const n = re.length; for (let i = 1, j = 0; i < n; i++) { let b = n >> 1; for (; j & b; b >>= 1) j ^= b; j ^= b; if (i < j) { [re[i], re[j]] = [re[j], re[i]]; [im[i], im[j]] = [im[j], im[i]]; } }
    for (let len = 2; len <= n; len <<= 1) { const a = -2 * Math.PI / len, wr = Math.cos(a), wi = Math.sin(a); for (let i = 0; i < n; i += len) { let cr = 1, ci = 0; for (let j = 0; j < len / 2; j++) { const ur = re[i + j], ui = im[i + j], vr = re[i + j + len / 2] * cr - im[i + j + len / 2] * ci, vi = re[i + j + len / 2] * ci + im[i + j + len / 2] * cr; re[i + j] = ur + vr; im[i + j] = ui + vi; re[i + j + len / 2] = ur - vr; im[i + j + len / 2] = ui - vi; const t = cr * wr - ci * wi; ci = cr * wi + ci * wr; cr = t; } } } }
  /* the features: spectral centroid (Hz), onsets a second (spectral flux peaks), the pitch classes heard (chroma), loudness,
     and the spectrogram (for the thumbnail) */
  function features(buf, rate = 22050) {
    const N = 1024, hop = 512, frames = Math.max(1, Math.floor((buf.length - N) / hop)), win = Float32Array.from({ length: N }, (_, i) => .5 - .5 * Math.cos(2 * Math.PI * i / N));
    let cSum = 0, eSum = 0, prev = null, flSum = 0, flN = 0, lowSum = 0; const flux = [], chroma = new Float64Array(12), spec = [], rms = [];
    for (let f = 0; f < frames; f++) {
      const re = new Float64Array(N), im = new Float64Array(N); let e2 = 0;
      for (let i = 0; i < N; i++) { const v = buf[f * hop + i] || 0; re[i] = v * win[i]; e2 += v * v; }
      fft(re, im); const mag = new Float64Array(N / 2); let num_ = 0, den = 0;
      for (let k = 1; k < N / 2; k++) { mag[k] = Math.hypot(re[k], im[k]); const hz = k * rate / N; num_ += hz * mag[k]; den += mag[k];
        if (hz > 50 && hz < 2000 && mag[k] > 0) { const pc = ((Math.round(12 * Math.log2(hz / 261.6256)) % 12) + 12) % 12; chroma[pc] += mag[k] * mag[k]; } }
      const r = Math.sqrt(e2 / N); rms.push(r);
      if (den > 1e-6 && r > .01) { cSum += num_ / den * r; eSum += r; let lg = 0, ar = 0, lo = 0; for (let k = 2; k < N / 2; k++) { lg += Math.log(mag[k] + 1e-9); ar += mag[k]; if (k * rate / N < 250) lo += mag[k]; } flSum += Math.exp(lg / (N / 2 - 2)) / (ar / (N / 2 - 2) + 1e-12) * r; lowSum += lo / (ar + 1e-12) * r; flN += r; }
      if (prev) { let fl = 0; for (let k = 1; k < N / 2; k++) fl += Math.max(0, mag[k] - prev[k]); flux.push(fl); } prev = mag;
      if (f % 2 === 0) { const col = new Float32Array(48); for (let b = 0; b < 48; b++) { const k0 = Math.floor(2 ** (b / 48 * 9) * 1.2), k1 = Math.max(k0 + 1, Math.floor(2 ** ((b + 1) / 48 * 9) * 1.2)); let m = 0; for (let k = k0; k < k1 && k < N / 2; k++) m = Math.max(m, mag[k]); col[b] = m; } spec.push(col); }
    }
    /* onsets: flux peaks over a moving median */
    let onsets = 0; for (let i = 2; i < flux.length - 1; i++) { const loc = flux.slice(Math.max(0, i - 8), i + 1).sort((a, b) => a - b), med = loc[Math.floor(loc.length / 2)]; if (flux[i] > med * 1.6 + 1.5 && flux[i] >= flux[i - 1] && flux[i] >= flux[i + 1]) onsets++; }
    const cmax = Math.max(...chroma), pcs = []; for (let k = 0; k < 12; k++) if (cmax > 0 && chroma[k] > cmax * .35) pcs.push(k);
    const loud = rms.reduce((a, b) => a + b, 0) / Math.max(1, rms.length);
    return { centroid: eSum ? cSum / eSum : 0, onsets: onsets / (buf.length / rate), pcs, loud, spec, flat: flN ? flSum / flN : 0, low: flN ? lowSum / flN : 0 };
  }
  /* how far apart two (0 the same .. ~1 very different): timbre (centroid in octaves), rhythm (onsets, log), notes (Jaccard of
     the pitch classes), family (the generator's own label) */
  function distance(a, b) {
    const dc = Math.min(1, Math.abs(Math.log2((a.centroid + 50) / (b.centroid + 50))) / 1.5);
    const dr = Math.min(1, Math.abs(Math.log2((a.onsets + 1) / (b.onsets + 1))) / 1.5);
    const u = new Set([...a.pcs, ...b.pcs]), inter = a.pcs.filter((x) => b.pcs.includes(x)).length, dp = u.size ? 1 - inter / u.size : 0;
    const df = a.fam === b.fam ? 0 : 1;
    const dn = Math.min(1, Math.abs(Math.sqrt(a.flat) - Math.sqrt(b.flat)) * 3 + Math.abs(a.low - b.low) * 1.5);
    return { d: .25 * dc + .2 * dr + .15 * dp + .2 * df + .2 * dn, dc, dr, dp, df, dn };
  }
  return { rng, pick, clone, clamp, num, hashStr, SCALES, SCALE_ORDER, PROGS, JI, ratioChar, semiChar, NOTE, INTV, ivName, progSemis,
    TIMBRES, TIM_H, CHORD_TIMS, ENVS, FILTS, KITS, PATS, KICKS, SNARES, HATS, ARPS, BASSES, RATES, PARTS, ROWS, SECTIONS,
    rollSection, rollTimbrePart, funcDefaults, generateFunc, generateFuncNovel, damage, sig, sigDist, ARRS, melodyNotes, bassNotes, assemble, textOfTerms, join, fitFunc, DEGRADE,
    BYTE_FAM, FLOAT_FAM, byteFamily, floatFamily, mathSegs, genMath, genMathNovel, regenMathTerm, mathLimits,
    varyFunc, varySection, varyMathText, morphFunc, morphMath, voice, render, features, distance };
})();
