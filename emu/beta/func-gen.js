// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Juan Ignacio Antonucci (Juan Jiant)
// (func panel) FUNC's own generator: func{} programs made from a seed and a style, in the language the firmware compiles
// (docs/funcbeat.md: note chord kick snare hat, P the beats, n the note, A..D the controls, tables of digits, at most 255
// characters, two states). Nothing here compiles or plays: the panel checks each candidate with the firmware's own
// compiler (formula-api.h web_fvm_check) and keeps the first that compiles. MATH's (BYTE, FLOAT, USER) generators are the
// firmware's (fvm_gen.c fvm_invent / fvm_move, the banks): worklet.js "formula-gen". No DOM: node tests.
//   funcProgram(seed, style)   a func{} text; style one of FUNC_STYLES ("ANY": any of them)
//   funcVary(text, seed, amt)  the same program moved: its numbers nudged, its digit tables reshuffled (amt 0..1)
export const FUNC_STYLES = ["ANY", "GROOVE", "ACID", "DUB", "HALFTIME", "ARP", "AMBIENT", "BROKEN"];

/* a small deterministic random (mulberry32) */
export function rng(seed) {
  let a = seed >>> 0 || 1;
  return () => { a = (a + 0x6D2B79F5) >>> 0; let t = a; t = Math.imul(t ^ (t >>> 15), t | 1); t ^= t + Math.imul(t ^ (t >>> 7), t | 61); return ((t ^ (t >>> 14)) >>> 0) / 4294967296; };
}
const pick = (r, a) => a[Math.floor(r() * a.length) % a.length];
const digits = (r, n, set = "0123457") => Array.from({ length: n }, () => pick(r, set)).join("");
const num = (r, lo, hi, dp = 2) => String(+(lo + r() * (hi - lo)).toFixed(dp)).replace(/^0\./, ".");

/* the parts a program is made of: a beat (b: its bar in beats), a bass, a lead, chords; each an expression of bt */
const KICKS = [(r) => `kick(bt%1)`, (r) => `kick(bt%${pick(r, ["2", "1.5", ".75"])})`, (r) => `kick(bt*${pick(r, ["2", "4"])}%${pick(r, ["3", "5"])}/${pick(r, ["2", "4"])})`];
const SNARES = [(r) => `snare((bt+1)%2)`, (r) => `snare((bt+1)%(2-B))`, (r) => `snare((bt+${pick(r, ["1", "3"])})%4)`];
const HATS = [(r) => `hat(bt*${pick(r, ["2", "4"])}%1)`, (r) => `hat(bt*(2+int(C*3)*2)%1)`, (r) => `hat((bt*4+${pick(r, ["1", "2"])})%2/2)`];
const STYLE = {
  GROOVE: { len: [32, 64], tempoPart: 1, bass: true, lead: true, chords: true, drums: [1, 1, 1] },
  ACID: { len: [16, 32], bass: true, acid: true, lead: false, chords: false, drums: [1, 0.6, 1] },
  DUB: { len: [32, 64], bass: true, lead: false, chords: true, drums: [1, 1, 0.3], dub: true },
  HALFTIME: { len: [32], bass: true, lead: true, chords: false, drums: [1, 1, 1], half: true },
  ARP: { len: [16, 32], bass: false, lead: true, chords: true, drums: [0.6, 0.3, 1], arp: true },
  AMBIENT: { len: [64], bass: false, lead: true, chords: true, drums: [0, 0, 0.3], slow: true },
  BROKEN: { len: [32], bass: true, lead: false, chords: false, drums: [1, 1, 1], broken: true },
};

export function funcProgram(seed, style = "ANY") {
  const r = rng(seed * 2654435761 + 1);
  const name = style === "ANY" || !STYLE[style] ? pick(r, Object.keys(STYLE)) : style, S = STYLE[name];
  const L = pick(r, S.len), parts = [], lets = [`let bt=P%${L}`];
  const div = S.slow ? 16 : 8;
  if (S.chords || S.bass) lets.push(`let h="${digits(r, 4, S.dub ? "0357" : "0257")}"[int(bt/${div})%4]-48`);
  const full = S.chords && S.bass && S.lead;          // (all four: one of chords or lead, the VM's 64 instructions)
  const chords = S.chords && !(full && r() < 0.5), lead = S.lead && !(full && chords);
  if (chords) parts.push(`chord(n-${pick(r, ["12", "24"])}+h,bt%${S.slow ? 16 : 4},A)*${num(r, .3, .5)}`);
  if (S.bass) {
    if (S.acid) parts.push(`note(n-24+"${digits(r, 8, "0003571")}"[int(bt*4)%8]-48,bt*4%1,A*.6+${num(r, .2, .4)})*${num(r, .5, .8)}`);
    else if (S.broken) parts.push(`note(n-24+(int(bt*4)^int(bt))%${pick(r, ["5", "7"])}*${pick(r, ["2", "3"])},bt*2%1,A)*${num(r, .5, .8)}`);
    else parts.push(`note(n-24+h,bt*${S.half ? 1 : 2}%1,A)*${num(r, .5, .8)}`);
  }
  if (lead) {
    const steps = S.arp ? 4 : S.slow ? 1 : pick(r, [1, 2]);
    parts.push(`note(n+"${digits(r, 8, "0245779")}"[int(bt*${steps})%8]-48${S.chords || S.bass ? "+h" : ""},bt*${steps}%1,A)*${num(r, .3, .5)}`);
  }
  const drums = [];
  const [pk, ps, ph] = S.drums;
  if (r() < pk) drums.push(`${(S.half ? KICKS[1] : S.broken ? KICKS[2] : pick(r, KICKS))(r)}*${num(r, .6, .85)}`);
  if (r() < ps) drums.push(`${(S.half ? () => "snare((bt+2)%4)" : pick(r, SNARES))(r)}*${num(r, .35, .55)}`);
  if (r() < ph) drums.push(`${pick(r, HATS)(r)}*${num(r, .3, .6)}`);
  if (drums.length) {
    const gate = r() < 0.5 ? `(bt>${pick(r, ["4", "8"])})*` : "";
    parts.push(`${gate}(${drums.join("+")})`);
  }
  if (!parts.length) parts.push("note(n,bt%1,A)*.6");
  let text = `func{${lets.join(";")};return sat(${parts.join("+")});}`;
  if (text.length > 255) text = `func{${lets.slice(0, 2).join(";")};return sat(${parts.slice(0, 2).join("+")});}`;
  return text.length > 255 ? "func{return sat(note(n,P%1,A)*.7+kick(P%1)*.7);}" : text;
}

/* (generator panel) the styles as the panel's controls: what each one's parts are (func-gen's STYLE: the drums a style
 * plays at all are on) and its phrase lengths */
export const FUNC_STYLE_HELP = { GROOVE: "groove: bajo en corcheas, acordes, lead", ACID: "acid: bajo en semicorcheas con secuencia",
  DUB: "dub: acordes a contratiempo, hats suaves", HALFTIME: "halftime: caja en el 3, todo a la mitad", ARP: "arpegio: lead de cuatro notas por tiempo",
  AMBIENT: "ambient: acordes largos, sin bombo", BROKEN: "broken: bajo quebrado con XOR" };
export function funcStyleParts(style) {
  const S = STYLE[style] || STYLE.GROOVE;
  return { chord: !!S.chords, bass: !!S.bass, lead: !!S.lead, kick: S.drums[0] > 0, snare: S.drums[1] > 0, hat: S.drums[2] > 0 };
}
export const funcStyleLens = (style) => (STYLE[style] || STYLE.GROOVE).len;

/* a program moved: some of its numbers nudged (a constant times 0.5..2, an integer by ±1), some of its digit tables
 * reshuffled; amt 0..1 how much. The strings and the names stay */
export function funcVary(text, seed, amt = 0.3) {
  const r = rng(seed * 40503 + 7);
  let out = String(text).replace(/"([0-9]{2,16})"/g, (m, d) => {
    if (r() > amt + 0.2) return m;
    const a = d.split("");
    for (let i = 0; i < a.length; i++) if (r() < amt) { const j = Math.floor(r() * a.length); [a[i], a[j]] = [a[j], a[i]]; }
    if (r() < amt) a[Math.floor(r() * a.length)] = pick(r, "0123457");
    return `"${a.join("")}"`;
  });
  /* numbers outside strings: split by the strings, nudge in the rest */
  out = out.split(/("[^"]*")/).map((seg, i) => i % 2 ? seg : seg.replace(/(\d*\.\d+|\d+)/g, (m, _x, off, all) => {
    if (/[A-Za-z_]$/.test(all.slice(0, off))) return m;            // (part of a name: t2, x1)
    if (r() > amt) return m;
    const v = parseFloat(m);
    if (m.includes(".")) return String(+(Math.min(9.99, Math.max(0.01, v * (0.6 + r() * 0.9)))).toFixed(2)).replace(/^0\./, ".");
    if (v === 0 || v > 8 || /[%\[]\s*$/.test(all.slice(0, off))) return m;   // (offsets, table sizes kept)
    return String(Math.max(1, v + (r() < 0.5 ? -1 : 1)));
  })).join("");
  return out.length <= 255 ? out : text;
}
