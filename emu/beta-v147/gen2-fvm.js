// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Juan Ignacio Antonucci (Juan Jiant)
// (generator v2) A port of the firmware's fvm (firmware/src/fvm.c, fvm_func_compile.c, fvm_func_run.c, fvm_music.c) to
// JS: the same parser, types and folding, the same instructions and limits (64 instructions, stack 12, 32 bytes of
// tables, 160 nodes, 2 states, 6 locals, 2 fn, 8 music voices, 255 characters a func), the same Q16.16 arithmetic
// sample by sample (checked sample-exact against the firmware's own compiler on 414 programs). What it is for here: the
// generator's own arithmetic (the instruction budget a part costs, the FUNC tiers) and the offline metrics (the
// listening pick, "10 seguidos"). What is HEARD is never this: ESCUCHAR is the firmware in the preview instance
// (worklet.js gen-preview), and every text the panel keeps is checked by the firmware's compiler (formula-check).
export const FVM = (() => {
  "use strict";
  const FS = 44100, MAXINS = 64, DEPTH = 12, MAXSTATE = 8, POOL = 32, MAXNODE = 160, PH_K = Math.floor(4294967296 / FS);
  const FE = ["OK", "SYNTAX", "NAME", "ARGS", "LONG", "DEEP", "TREE", "POOL", "STATE", "EMPTY"];
  const FT_INT = 0, FT_FIX = 1;
  const FA = { T: 0, W: 1, TS: 2, X: 3, XF: 4, O1: 5, IN: 11, BEAT: 12 };
  const FU = { A: 0, B: 1, C: 2, D: 3, AF: 4, BF: 5, CF: 6, DF: 7, NOTE: 8, VEL: 9, STEP: 10, BEAT: 11, HZ: 12, BPS: 13 };
  /* ---- tables (tools/gen_tables.py) */
  const SINE_Q = Array.from({ length: 257 }, (_, i) => Math.round(32767 * Math.sin(2 * Math.PI * i / 1024)));
  const TANH = Array.from({ length: 257 }, (_, i) => Math.trunc(32767 * Math.tanh(i / 256 * 2)));
  const PINC = Array.from({ length: 2048 }, (_, p) => Math.min(Math.floor(440 * 2 ** ((p / 16 - 69) / 12) / FS * 4294967296), 0x7FFFFFFF));
  const pitchInc = (p) => PINC[p & 2047];
  function sineI(ph) {
    ph >>>= 0; const i = ph >>> 22, k = i & 255, m = (i & 256) ? 256 - k : k;
    let a = SINE_Q[m], b = SINE_Q[(i & 256) ? m - 1 : m + 1]; const s = (i >>> 9) & 1;
    if (s) { a = -a; b = -b; }
    return a + (((b - a) * ((ph >>> 7) & 0x7FFF)) >> 15);
  }
  function softclip(x) { const a = x < 0 ? -x : x, i = a >> 8; let y; if (i >= 256) y = TANH[256]; else y = TANH[i] + (((TANH[i + 1] - TANH[i]) * (a & 255)) >> 8); return x < 0 ? -y : y; }
  const mulq15 = (a, b) => Math.floor(a * b / 32768);
  function hash(h) { h = Math.imul(h >>> 0, 0x9E3779B1) >>> 0; h = (h ^ (h >>> 15)) >>> 0; h = Math.imul(h, 0x85EBCA77) >>> 0; return (h ^ (h >>> 13)) >>> 0; }
  const EU = [[3, 8], [5, 8], [2, 8], [3, 16], [5, 16], [7, 16], [9, 16], [4, 16], [11, 16], [5, 12], [7, 12], [4, 12], [3, 6], [2, 6], [6, 16], [13, 16]];
  function eu(s, seed) {
    s >>>= 0; const h = hash((Math.imul(seed >>> 0, 0x9E3779B1) + Math.imul(s >>> 6, 0x85EBCA77)) >>> 0), g = [0, 0];
    for (let i = 0; i < 2; i++) { const e = (h >>> (i * 8)) & 15, k = EU[e][0], n = EU[e][1], r = (h >>> (16 + i * 4)) & 15; g[i] = (((s + r) * k) % n) < k ? 1 : 0; }
    switch (h >>> 30) { case 0: return g[0] | g[1]; case 1: return (g[0] & g[1]) | ((s & 15) === 0 ? 1 : 0); case 2: return g[0] ^ g[1]; default: return (s >>> 4) & 1 ? g[1] : g[0]; }
  }
  /* exact (int64 a * int64 b) >> 16, low 32 bits */
  function mulf(a, b) { a |= 0; b |= 0; const ah = a >> 16, al = a & 0xFFFF; const x = ah * b + Math.floor(al * b / 65536); return Number(x - Math.floor(x / 4294967296) * 4294967296) >>> 0; }
  const I = (v) => v | 0, U = (v) => v >>> 0;
  /* ---- operators: [name, fn] in fvm.c's order */
  const OPS2 = [
    ["ADD", (a, b) => U(a + b)], ["SUB", (a, b) => U(a - b)], ["MUL", (a, b) => U(Math.imul(a, b))],
    ["DIVU", (a, b) => b ? U(Math.floor(a / b)) : 0], ["MODU", (a, b) => b ? U(a % b) : 0],
    ["AND", (a, b) => U(a & b)], ["OR", (a, b) => U(a | b)], ["XOR", (a, b) => U(a ^ b)], ["SHL", (a, b) => U(a << (b & 31))], ["SHR", (a, b) => a >>> (b & 31)],
    ["LTU", (a, b) => +(a < b)], ["LEU", (a, b) => +(a <= b)], ["GTU", (a, b) => +(a > b)], ["GEU", (a, b) => +(a >= b)], ["EQ", (a, b) => +(a === b)], ["NE", (a, b) => +(a !== b)],
    ["LTS", (a, b) => +(I(a) < I(b))], ["LES", (a, b) => +(I(a) <= I(b))], ["GTS", (a, b) => +(I(a) > I(b))], ["GES", (a, b) => +(I(a) >= I(b))],
    ["LAND", (a, b) => +(!!a && !!b)], ["LOR", (a, b) => +(!!a || !!b)],
    ["MINU", (a, b) => a < b ? a : b], ["MAXU", (a, b) => a > b ? a : b], ["MINS", (a, b) => I(a) < I(b) ? a : b], ["MAXS", (a, b) => I(a) > I(b) ? a : b],
    ["MULF", (a, b) => mulf(a, b)], ["MULIF", (a, b) => U(Math.imul(a, b))],
    ["DIVF", (a, b) => I(b) ? U(Math.trunc(I(a) * 65536 / I(b))) : 0],
    ["DIVFI", (a, b) => (I(b) && I(b) !== -1) ? U(Math.trunc(I(a) / I(b))) : (I(b) ? U(-I(a)) : 0)],
    ["MODF", (a, b) => (I(b) && I(b) !== -1) ? U(I(a) % I(b)) : 0],
    ["EU", (a, b) => eu(a, b)]];
  const OPS1 = [
    ["NEG", (a) => U(-I(a))], ["NOT", (a) => U(~a)], ["LNOT", (a) => +!a], ["ITOF", (a) => U(a << 16)], ["FTOI", (a) => U(I(a) >> 16)],
    ["ABS", (a) => I(a) < 0 ? U(-I(a)) : a], ["FLOOR", (a) => U(a & 0xFFFF0000)],
    ["SINI", (a) => U((sineI(U(a << 24)) + 32768) >> 8)], ["SINF", (a) => U(sineI(U(a << 16)) * 2)],
    ["TRII", (a) => (a & 128) ? 255 - ((a & 127) << 1) : (a & 127) << 1],
    ["TRIF", (a) => (a & 0x8000) ? U(196608 - 4 * (a & 0xFFFF)) : U(4 * (a & 0xFFFF) - 65536)],
    ["SAWI", (a) => a & 255], ["SAWF", (a) => U(2 * (a & 0xFFFF) - 65536)],
    ["SQRI", (a) => (a & 128) ? 0 : 255], ["SQRF", (a) => (a & 0x8000) ? U(-65536) : 65536],
    ["RNDI", (a) => hash(a)], ["RNDF", (a) => U(I(hash(a)) >> 15)],
    ["SAT", (a) => U(softclip(I(a) >> 1) * 2)]];
  const O = {}; let k0 = 0;
  OPS2.forEach(([n]) => O[n] = k0++); O.NBIN = k0++;
  OPS1.forEach(([n]) => O[n] = k0++); O.NUN = k0++;
  ["PUSH", "SEL", "TAB", "PH", "LP", "HP", "SAVE", "MUSIC", "LIB"].forEach((n) => O[n] = k0++);
  const F2 = OPS2.map((x) => x[1]), F1 = OPS1.map((x) => x[1]);
  const isBin = (o) => o < O.NBIN, isUn = (o) => o > O.NBIN && o < O.NUN;
  const op2 = (o, a, b) => F2[o](a >>> 0, b >>> 0), op1 = (o, a) => F1[o - O.NBIN - 1](a >>> 0);
  const NK = { NUM: 0, ARR: 1, UNI: 2, OP1: 3, OP2: 4, SEL: 5, TAB: 6, ST: 7, LOCAL: 8, STATE: 9, ARG: 10, CALL: 11, MUSIC: 12, LIB: 13 };
  /* (v1.1b12) FUNC's library (firmware/src/fvm_lib.c FVM_LIB, its order the ids): name, arguments (F FIX, I INT, S a string
   * in the text), state words, INT result. Compiled as the firmware does (the instruction budget, the 16 state words);
   * the machine below gives 0 for them: what is heard is the firmware's */
  const LIB = [["nw", "F", 0], ["sw", "F", 0], ["pl", "FF", 0], ["ss", "FF", 0], ["hm", "FI", 0], ["fm", "FFF", 0], ["fo", "FF", 0],
    ["cr", "FF", 0], ["ev", "FFF", 0], ["du", "FFF", 0], ["pe", "FFF", 0], ["ag", "IF", 0], ["hx", "II", 0, 1], ["sq", "SF", 0],
    ["sx", "SF", 0], ["cd", "II", 0], ["hz", "F", 0], ["rf", "FFF", 2], ["rh", "FFF", 2], ["rb", "FFF", 2], ["sl", "FF", 1],
    ["ds", "FF", 2], ["th", "F", 0], ["at", "F", 0], ["ks", "FFF", 1], ["dl", "FFF", 1], ["wt", "IFF", 0],
    /* (B2) y (a name: the last result, the voice's word 15), tw fb lg lz (its fourth N: a number of the text, Q8.8) ca */
    ["y", "", 0], ["tw", "F", 1, 1], ["fb", "FI", 0], ["lg", "F", 1], ["lz", "FFFN", 3], ["ca", "II", 2, 1],
    /* (DUCK) dk(a): a, a kick of MASTER > DUCK at each new hit; its part not ducked */
    ["dk", "F", 1],
    /* (SWARM) bt(i) a device's closeness (bt(): the nearest), bn() how many, bh(i) a device's own number */
    ["bt", "I", 1], ["bn", "", 0, 1], ["bh", "I", 0]];
  const LIB_FULL = new Set(["y", "tw", "fb", "ca"]);   /* (fvm_lib.c flag 16: the full rate) */
  const libFind = (nm) => LIB.findIndex((x) => x[0] === nm);
  const FM = { STK: 0, IMM: 1, UNI: 2, ARR: 3, LOCAL: 4, STATE: 5 };
  const VARS = [["t", NK.ARR, FT_INT, FA.T], ["w", NK.ARR, FT_FIX, FA.W], ["T", NK.ARR, FT_FIX, FA.TS], ["x", NK.ARR, FT_INT, FA.X], ["X", NK.ARR, FT_FIX, FA.XF],
    ["a", NK.UNI, FT_INT, FU.A], ["b", NK.UNI, FT_INT, FU.B], ["c", NK.UNI, FT_INT, FU.C], ["d", NK.UNI, FT_INT, FU.D],
    ["A", NK.UNI, FT_FIX, FU.AF], ["B", NK.UNI, FT_FIX, FU.BF], ["C", NK.UNI, FT_FIX, FU.CF], ["D", NK.UNI, FT_FIX, FU.DF],
    ["n", NK.UNI, FT_INT, FU.NOTE], ["v", NK.UNI, FT_INT, FU.VEL], ["s", NK.UNI, FT_INT, FU.STEP],
    ["P", NK.ARR, FT_FIX, FA.BEAT], ["p", NK.UNI, FT_FIX, FU.BEAT], ["freq", NK.UNI, FT_FIX, FU.HZ],
    ["O1", NK.ARR, FT_FIX, 5], ["O2", NK.ARR, FT_FIX, 6], ["O3", NK.ARR, FT_FIX, 7], ["O4", NK.ARR, FT_FIX, 8], ["O5", NK.ARR, FT_FIX, 9], ["O6", NK.ARR, FT_FIX, 10],
    ["I", NK.ARR, FT_FIX, FA.IN], ["w3", NK.ARR, FT_FIX, FA.XF], ["w5", NK.ARR, FT_FIX, FA.IN], ["wd", NK.ARR, FT_FIX, FA.X]];
  const FC = ["sin", "cos", "tri", "saw", "sqr", "abs", "min", "max", "floor", "int", "fix", "rnd", "sat", "clip", "ph", "lp", "hp", "eu", "note", "chord", "kick", "snare", "hat"];
  const NARGS = [1, 1, 1, 1, 1, 1, 2, 2, 1, 1, 1, 1, 1, 1, 1, 2, 2, 2, 3, 3, 1, 1, 1];
  const FC_NOTE = 18, FC_KICK = 20;
  const TK = { ADD: 1, SUB: 2, MUL: 3, DIV: 4, MOD: 5, AND: 6, OR: 7, XOR: 8, SHL: 9, SHR: 10, LT: 11, LE: 12, GT: 13, GE: 14, EQ: 15, NE: 16, LAND: 17, LOR: 18, MIN: 19, MAX: 20 };
  const BINS = [["*", 0, TK.MUL], ["/", 0, TK.DIV], ["%", 0, TK.MOD], ["+", 1, TK.ADD], ["-", 1, TK.SUB], ["<<", 2, TK.SHL], [">>", 2, TK.SHR],
    ["<=", 3, TK.LE], [">=", 3, TK.GE], ["<", 3, TK.LT], [">", 3, TK.GT], ["==", 4, TK.EQ], ["!=", 4, TK.NE], ["&", 5, TK.AND], ["^", 6, TK.XOR], ["|", 7, TK.OR], ["&&", 8, TK.LAND], ["||", 9, TK.LOR]];
  const OPI = [0, O.ADD, O.SUB, O.MUL, O.DIVU, O.MODU, 0, 0, 0, 0, 0, O.LTU, O.LEU, O.GTU, O.GEU, O.EQ, O.NE, 0, 0, O.MINU, O.MAXU];
  const OPF = [0, O.ADD, O.SUB, O.MULF, O.DIVF, O.MODF, 0, 0, 0, 0, 0, O.LTS, O.LES, O.GTS, O.GES, O.EQ, O.NE, 0, 0, O.MINS, O.MAXS];
  const COMMUT = new Set([O.ADD, O.MUL, O.AND, O.OR, O.XOR, O.EQ, O.NE, O.LAND, O.LOR, O.MINU, O.MAXU, O.MINS, O.MAXS, O.MULF]);
  const MIRROR = { [O.LTU]: O.GTU, [O.GTU]: O.LTU, [O.LEU]: O.GEU, [O.GEU]: O.LEU, [O.LTS]: O.GTS, [O.GTS]: O.LTS, [O.LES]: O.GES, [O.GES]: O.LES };
  const mirror = (o) => MIRROR[o] != null ? MIRROR[o] : COMMUT.has(o) ? o : O.NBIN;
  const isal = (ch) => (ch >= 97 && ch <= 122) || (ch >= 65 && ch <= 90) || ch === 95, isdg = (ch) => ch >= 48 && ch <= 57;
  const RESERVED = ["sr", "PI", "let", "state", "return", "fn", "func"];

  function compile(src) {
    const s = String(src), len = s.length;
    const c = { i: 0, nd: [], err: 0, pos: 0, sp: 0, maxsp: 0, nb: 0, nlocal: 0, nfn: 0, in_fn: 0, gen_depth: 0, call_depth: 0, parse_depth: 0, binding: [], fn: [], bat_i: -1, bat_k: -1 };
    const p = { ins: [], n: 0, nstate: 0, npool: 0, pool: [], func: 0, ty: 0, lib: 0 };
    const fail = (code) => { if (!c.err) { c.err = code; c.pos = c.i; } };
    const ch = () => c.i < len ? s.charCodeAt(c.i) & 255 : 0;
    const ws = () => { while (c.i < len && " \t\n\r".includes(s[c.i])) c.i++; };
    const ND = (x) => c.nd[x];
    function nw(kind, op, ty, a, b, cc, v) { if (c.nd.length >= MAXNODE) { fail(6); return 0; } c.nd.push({ kind, op, ty, a, b, c: cc, v: v >>> 0 }); return c.nd.length - 1; }
    const num = (ty, v) => nw(NK.NUM, 0, ty, 0, 0, 0, v);
    const un = (op, a, ty) => ND(a).kind === NK.NUM ? num(ty, op1(op, ND(a).v)) : nw(NK.OP1, op, ty, a, 0, 0, 0);
    const tofix = (a) => ND(a).ty === FT_FIX ? a : un(O.ITOF, a, FT_FIX);
    const toint = (a) => ND(a).ty === FT_INT ? a : un(O.FTOI, a, FT_INT);
    const bin = (op, a, b, ty) => ND(a).kind === NK.NUM && ND(b).kind === NK.NUM ? num(ty, op2(op, ND(a).v, ND(b).v)) : nw(NK.OP2, op, ty, a, b, 0, 0);
    function binop(tk, a, b) {
      const ii = ND(a).ty === FT_INT && ND(b).ty === FT_INT;
      switch (tk) {
        case TK.AND: return bin(O.AND, toint(a), toint(b), FT_INT); case TK.OR: return bin(O.OR, toint(a), toint(b), FT_INT);
        case TK.XOR: return bin(O.XOR, toint(a), toint(b), FT_INT); case TK.SHL: return bin(O.SHL, toint(a), toint(b), FT_INT);
        case TK.SHR: return bin(O.SHR, toint(a), toint(b), FT_INT); case TK.LAND: return bin(O.LAND, a, b, FT_INT); case TK.LOR: return bin(O.LOR, a, b, FT_INT);
      }
      if (ii) return bin(OPI[tk], a, b, FT_INT);
      if (tk === TK.MUL && ND(a).ty !== ND(b).ty) { if (ND(a).ty === FT_FIX) { const x = a; a = b; b = x; } return bin(O.MULIF, a, b, FT_FIX); }
      if (tk === TK.DIV && ND(a).ty === FT_FIX && ND(b).ty === FT_INT) return bin(O.DIVFI, a, b, FT_FIX);
      a = tofix(a); b = tofix(b);
      return bin(OPF[tk], a, b, tk >= TK.LT && tk <= TK.NE ? FT_INT : FT_FIX);
    }
    function eat(t) {
      ws(); let k = 0; while (k < t.length && c.i + k < len && s[c.i + k] === t[k]) k++;
      if (k < t.length) return 0;
      if (t.length === 1 && c.i + 1 < len) { const n = s[c.i + 1];
        if ((t === "<" || t === ">") && (n === t || n === "=")) return 0; if ((t === "&" || t === "|") && n === t) return 0; if ((t === "=" || t === "!") && n === "=") return 0; }
      c.i += k; return 1;
    }
    function number() {
      let v = 0, fr = 0, sc = 1, isf = 0;
      if (ch() === 48 && c.i + 1 < len && (s[c.i + 1] === "x" || s[c.i + 1] === "X")) {
        c.i += 2; for (;;) { const q = ch(); let d; if (isdg(q)) d = q - 48; else if (q >= 97 && q <= 102) d = q - 87; else if (q >= 65 && q <= 70) d = q - 55; else break; v = (v * 16 + d) >>> 0; c.i++; }
      } else {
        while (isdg(ch())) { v = (Math.imul(v, 10) + ch() - 48) >>> 0; c.i++; }
        if (ch() === 46) { isf = 1; c.i++; while (isdg(ch())) { if (sc < 100000000) { fr = fr * 10 + ch() - 48; sc *= 10; } c.i++; } }
      }
      while (ch() === 117 || ch() === 85) c.i++;
      if (isf) return num(FT_FIX, (((v << 16) >>> 0) + Math.floor((fr * 65536 + Math.floor(sc / 2)) / sc)) >>> 0);
      return num(FT_INT, v);
    }
    function call(id, ar) {
      const a = ar[0], b = ar[1], fx = ND(a) && ND(a).ty === FT_FIX;
      if (id >= FC_NOTE) {
        if (!p.func) { fail(2); return 0; }
        return nw(NK.MUSIC, O.MUSIC, FT_FIX, id < FC_KICK ? toint(a) : tofix(a), id < FC_KICK ? tofix(b) : 0, id < FC_KICK ? tofix(ar[2]) : 0, id - FC_NOTE);
      }
      switch (FC[id]) {
        case "sin": return fx ? un(O.SINF, a, FT_FIX) : un(O.SINI, a, FT_INT);
        case "cos": return fx ? un(O.SINF, bin(O.ADD, a, num(FT_FIX, 16384), FT_FIX), FT_FIX) : un(O.SINI, bin(O.ADD, a, num(FT_INT, 64), FT_INT), FT_INT);
        case "tri": return fx ? un(O.TRIF, a, FT_FIX) : un(O.TRII, a, FT_INT);
        case "saw": return fx ? un(O.SAWF, a, FT_FIX) : un(O.SAWI, a, FT_INT);
        case "sqr": return fx ? un(O.SQRF, a, FT_FIX) : un(O.SQRI, a, FT_INT);
        case "abs": return un(O.ABS, a, ND(a).ty);
        case "min": return binop(TK.MIN, a, b); case "max": return binop(TK.MAX, a, b);
        case "floor": return fx ? un(O.FLOOR, a, FT_FIX) : a;
        case "int": return toint(a); case "fix": return tofix(a);
        case "rnd": return fx ? un(O.RNDF, a, FT_FIX) : un(O.RNDI, a, FT_INT);
        case "sat": return un(O.SAT, tofix(a), FT_FIX);
        case "clip": return bin(O.MAXS, bin(O.MINS, tofix(a), num(FT_FIX, 65536), FT_FIX), num(FT_FIX, 0xFFFF0000), FT_FIX);
        case "ph": return nw(NK.ST, O.PH, FT_FIX, tofix(a), 0, 0, 0);
        case "eu": return bin(O.EU, toint(a), toint(b), FT_INT);
        default: return nw(NK.ST, FC[id] === "lp" ? O.LP : O.HP, FT_FIX, tofix(a), tofix(b), 0, 0);
      }
    }
    function libCall(id) {                             /* (fvm.c fvm_lib_call) its '(' taken */
      const L = LIB[id], x = [0, 0, 0]; let na = 0, v = 0, ar = L[1];
      ws(); if (L[0] === "bt" && ch() === 41) { x[0] = num(FT_INT, 0xFFFFFFFF); na = 1; ar = ""; }   /* (bt(): the nearest) */
      for (let k = 0; k < ar.length; k++) {
        if (k && !eat(",")) { fail(3); return 0; }
        ws();
        if (L[1][k] === "N") {
          const r = cond(); if (c.err) return 0;
          if (ND(r).kind !== NK.NUM) { fail(3); return 0; }
          v = (ND(r).ty === FT_FIX ? ND(r).v >> 8 : ND(r).v << 8) & 0xFFFF; continue;
        }
        if (L[1][k] === "S") {
          const q = ch(); if (q !== 34 && q !== 39) { fail(3); return 0; }
          const s0 = ++c.i; while (c.i < len && (s.charCodeAt(c.i) & 255) !== q) c.i++;
          if (c.i >= len || c.i === s0 || s0 > 255) { fail(1); return 0; }
          v = s0 | ((c.i - s0) << 8); c.i++; continue;
        }
        const r = cond(); if (c.err) return 0;
        x[na++] = L[1][k] === "F" ? tofix(r) : toint(r);
      }
      if (!eat(")")) { fail(3); return 0; }
      return nw(NK.LIB, id, L[3] ? FT_INT : FT_FIX, x[0], x[1], x[2], (v | (na << 16)) >>> 0);
    }
    function primary() {
      ws(); const q = ch();
      if (isdg(q) || (q === 46 && c.i + 1 < len && isdg(s.charCodeAt(c.i + 1)))) return number();
      if (q === 40) { c.i++; const k = expr(); if (!eat(")")) fail(1); return k; }
      if (q === 34 || q === 39) {
        const st = p.npool; let L = 0; c.i++;
        while (c.i < len && (s.charCodeAt(c.i) & 255) !== q) { if (p.npool >= POOL) { fail(7); return 0; } p.pool[p.npool++] = s.charCodeAt(c.i++) & 255; L++; }
        if (ch() !== q || !L || L > 255) { fail(1); return 0; }
        c.i++; let at = st;
        for (let k0 = 0; k0 + L <= st; k0++) { let j = 0; while (j < L && p.pool[k0 + j] === p.pool[st + j]) j++; if (j === L) { p.npool = st; p.pool.length = st; at = k0; break; } }
        if (!eat("[")) { fail(1); return 0; }
        const ix = toint(expr()); if (!eat("]")) fail(1);
        if (c.err) return 0;
        if (ND(ix).kind === NK.NUM) return num(FT_INT, p.pool[at + ND(ix).v % L]);
        return nw(NK.TAB, O.TAB, FT_INT, ix, 0, 0, (at << 8) | L);
      }
      if (isal(q)) {
        const s0 = c.i; while (isal(ch()) || isdg(ch())) c.i++;
        const n = c.i - s0; if (n >= 8) { fail(2); return 0; }
        const nm = s.slice(s0, c.i); ws();
        if (ch() === 40) {
          const ar = [0, 0, 0]; let na = 0; c.i++;
          const k = FC.indexOf(nm);
          if (k < 0) {
            const fn = c.fn.findIndex((f, j) => j < c.nfn && f.name === nm);
            if (fn < 0 && p.func && libFind(nm) >= 0) return libCall(libFind(nm));
            if (fn < 0) { c.i = s0; fail(2); return 0; }
            const arg = tofix(cond()); if (!eat(")")) { fail(3); return 0; }
            return nw(NK.CALL, 0, ND(c.fn[fn].root).ty, arg, c.fn[fn].root, 0, 0);
          }
          if (!eat(")")) { do { if (na >= 3) { fail(3); return 0; } ar[na++] = cond(); } while (eat(",")); if (!eat(")")) fail(1); }
          if (c.err) return 0;
          if (na !== NARGS[k]) { fail(3); return 0; }
          return call(k, ar);
        }
        if (c.in_fn && c.fn[c.nfn] && nm === c.fn[c.nfn].arg) return nw(NK.ARG, 0, FT_FIX, 0, 0, 0, 0);
        for (let k = 0; k < c.nb; k++) if (c.binding[k].name === nm) return nw(c.binding[k].kind, 0, c.binding[k].ty, 0, 0, 0, c.binding[k].slot);
        if (nm === "sr") return num(FT_INT, FS);
        if (p.func && nm === "y") return nw(NK.LIB, libFind("y"), FT_FIX, 0, 0, 0, 0);
        if (nm === "PI") return num(FT_FIX, 205887);
        for (const V of VARS) if (V[0] === nm) return nw(V[1], 0, V[2], 0, 0, 0, V[3]);
        c.i = s0; fail(2); return 0;
      }
      fail(1); return 0;
    }
    function unaryInner() {
      if (c.err) return 0;
      if (eat("-")) { const a = unary(); return un(O.NEG, a, ND(a).ty); }
      if (eat("+")) return unary();
      if (eat("~")) return un(O.NOT, toint(unary()), FT_INT);
      if (eat("!")) return un(O.LNOT, unary(), FT_INT);
      return primary();
    }
    function unary() { if (c.parse_depth >= 16) { fail(5); return 0; } c.parse_depth++; const r = unaryInner(); c.parse_depth--; return r; }
    function binat() {
      ws(); if (c.bat_i === c.i) return c.bat_k;
      c.bat_i = c.i; c.bat_k = -1;
      const a = s[c.i], b = c.i + 1 < len ? s[c.i + 1] : "";
      if (a === ">" && b === ">" && c.i + 2 < len && s[c.i + 2] === ">") return c.bat_k = BINS.length;
      for (let k = 0; k < BINS.length; k++) {
        const t = BINS[k][0]; if (t[0] !== a) continue;
        if (t.length > 1) { if (t[1] === b) return c.bat_k = k; continue; }
        if ((a === "<" || a === ">") && (b === a || b === "=")) continue;
        if ((a === "&" || a === "|") && b === a) continue;
        if ((a === "=" || a === "!") && b === "=") continue;
        return c.bat_k = k;
      }
      return -1;
    }
    function level(lv) {
      let a = lv ? level(lv - 1) : unary();
      for (;;) {
        if (c.err) return 0;
        const k = binat();
        if (k === BINS.length && lv === 2) { c.i += 3; a = binop(TK.SHR, a, level(1)); }
        else if (k >= 0 && k < BINS.length && BINS[k][1] === lv) { c.i += BINS[k][0].length; a = binop(BINS[k][2], a, lv ? level(lv - 1) : unary()); }
        else return a;
      }
    }
    function cond() {
      const q = level(9); if (c.err || !eat("?")) return q;
      let x = expr(); if (!eat(":")) { fail(1); return 0; }
      let y = cond(); if (c.err) return 0;
      if (ND(x).ty !== ND(y).ty) { x = tofix(x); y = tofix(y); }
      if (ND(q).kind === NK.NUM) return ND(q).v ? x : y;
      return nw(NK.SEL, O.SEL, ND(x).ty, q, x, y, 0);
    }
    function expr() { let a = cond(); while (!c.err && eat(",")) a = cond(); return a; }
    /* ---- the tree to instructions */
    function emit(op, md, k, sl) { if (p.ins.length >= MAXINS) { fail(4); return; } p.ins.push({ op, md, k: k >>> 0, sl }); }
    const pushSp = (d) => { c.sp += d; if (c.sp > c.maxsp) c.maxsp = c.sp; };
    function leaf(n) { return n.kind === NK.NUM ? FM.IMM : n.kind === NK.UNI ? FM.UNI : n.kind === NK.ARR ? FM.ARR : n.kind === NK.LOCAL ? FM.LOCAL : n.kind === NK.STATE ? FM.STATE : FM.STK; }
    function gen(x) { if (c.gen_depth >= 24) { fail(5); return; } c.gen_depth++; genInner(x); c.gen_depth--; }
    function genInner(x) {
      const n = ND(x); if (c.err) return;
      switch (n.kind) {
        case NK.MUSIC: gen(n.a); if (n.v < 2) { gen(n.b); gen(n.c); } emit(O.MUSIC, FM.IMM, n.v, 0); if (n.v < 2) pushSp(-2); return;
        case NK.LIB: {
          const na = n.v >>> 16, y = LIB[n.op][0] === "y"; let st = LIB[n.op][2], so = p.lib ? (p.lib & 31) - 1 : 0;
          if (na > 0) gen(n.a); if (na > 1) gen(n.b); if (na > 2) gen(n.c);
          if (so + st > 16) { fail(8); return; }
          if (y) { so = 15; st = 0; }
          emit(O.LIB, FM.STATE, (n.op | (so << 8) | ((n.v & 0xFFFF) << 16)) >>> 0, na);
          p.lib = (p.lib & ~31) | (y ? 0x80 | ((p.lib & 31) || 1) : 1 + so + st); pushSp(1 - na); return;
        }
        case NK.ARG: if (!c.call_depth) { fail(2); return; } emit(O.PUSH, FM.LOCAL, 5 + c.call_depth, 0); pushSp(1); return;
        case NK.CALL: if (c.call_depth >= 4) { fail(5); return; } gen(n.a); emit(O.SAVE, FM.LOCAL, 6 + c.call_depth, 0); pushSp(-1); c.call_depth++; gen(n.b); c.call_depth--; return;
        case NK.NUM: case NK.UNI: case NK.LOCAL: case NK.STATE: case NK.ARR: emit(O.PUSH, leaf(n), n.v, 0); pushSp(1); return;
        case NK.OP1: gen(n.a); emit(n.op, FM.STK, 0, 0); return;
        case NK.TAB: gen(n.a); emit(O.TAB, FM.STK, n.v, 0); return;
        case NK.SEL: gen(n.a); gen(n.b); gen(n.c); emit(O.SEL, FM.STK, 0, 0); pushSp(-2); return;
        case NK.ST: {
          if (p.nstate >= MAXSTATE) { fail(8); return; }
          gen(n.a);
          if (n.op === O.PH) { emit(O.PH, FM.STK, 0, p.nstate++); return; }
          const md = leaf(ND(n.b)); if (md === FM.STK) { gen(n.b); pushSp(-1); }
          emit(n.op, md, ND(n.b).v, p.nstate++); return;
        }
        case NK.OP2: {
          let op = n.op, l = n.a, r = n.b; const ml = leaf(ND(l)); let md = leaf(ND(r));
          if (md === FM.STK && ml !== FM.STK && mirror(op) !== O.NBIN) { op = mirror(op); r = n.a; l = n.b; md = leaf(ND(r)); }
          gen(l); if (md === FM.STK) { gen(r); pushSp(-1); }
          emit(op, md, md === FM.STK ? 0 : ND(r).v, 0); return;
        }
      }
    }
    function ident() { ws(); if (!isal(ch())) { fail(2); return null; } let n = ""; while (isal(ch()) || isdg(ch())) { if (n.length >= 7) { fail(2); return null; } n += s[c.i++]; } ws(); return n; }
    function word(w) { const old = c.i; if (!eat(w)) return 0; if (isal(ch()) || isdg(ch())) { c.i = old; return 0; } return 1; }
    function freeName(nm) {
      for (let k = 0; k < c.nb; k++) if (c.binding[k].name === nm) return 0;
      for (let k = 0; k < c.nfn; k++) if (c.fn[k].name === nm) return 0;
      if (VARS.some((V) => V[0] === nm) || FC.includes(nm) || libFind(nm) >= 0) return 0;
      return !RESERVED.includes(nm);
    }
    function funcParse() {
      let result = 0;
      if (!eat("{")) { fail(1); return 0; }
      while (!c.err) {
        if (word("return")) { result = tofix(expr()); if (!eat(";") || !eat("}")) fail(1); return result; }
        if (word("fn")) {
          let nm; if (c.nfn >= 2 || !(nm = ident()) || !freeName(nm)) { fail(2); break; }
          c.fn[c.nfn] = { name: nm, arg: "", root: 0 };
          let ag; if (!eat("(") || !(ag = ident()) || !freeName(ag) || !eat(")") || !eat("=")) { fail(1); break; }
          c.fn[c.nfn].arg = ag; c.in_fn = 1; const root = expr(); c.in_fn = 0;
          if (!eat(";")) { fail(1); break; }
          c.fn[c.nfn++].root = root; continue;
        }
        const state = word("state"), local = !state && word("let");
        const nm = ident(); if (!nm) break;
        let k;
        if (state || local) {
          if (c.nb >= 8 || !freeName(nm) || (local && c.nlocal >= 6)) { fail(2); break; }
          k = c.nb++; c.binding[k] = { name: nm, kind: state ? NK.STATE : NK.LOCAL, slot: 0, ty: FT_INT };
          if (state) {
            if (p.nstate >= 2) { fail(8); break; }
            c.binding[k].slot = p.nstate++; c.binding[k].ty = FT_FIX;
            if (eat("=")) { const r0 = expr(); if (ND(r0).kind !== NK.NUM || ND(r0).v) { fail(8); break; } }
            if (!eat(";")) fail(1);
            continue;
          }
          c.binding[k].slot = c.nlocal++; c.nb--;
        } else {
          for (k = 0; k < c.nb; k++) if (c.binding[k].name === nm) break;
          if (k === c.nb) { fail(2); break; }
        }
        if (!eat("=")) { fail(1); break; }
        let root = expr();
        if (local) { c.nb++; c.binding[k].ty = ND(root).ty; }
        else root = c.binding[k].ty === FT_FIX ? tofix(root) : toint(root);
        if (!eat(";")) { fail(1); break; }
        gen(root); emit(O.SAVE, c.binding[k].kind === NK.STATE ? FM.STATE : FM.LOCAL, c.binding[k].slot, 0); pushSp(-1);
      }
      return result;
    }
    /* ---- the program */
    ws();
    let root = 0;
    if (c.i >= len) c.err = 9;
    else {
      if (eat("func")) {
        p.func = 1; let nesting = 0, unaryN = 0, ternary = 0;
        if (len > 255) fail(4);
        for (let j = c.i; j < len && !c.err; j++) {
          const z = s[j]; if (z === "(") { if (++nesting > 12) fail(5); } else if (z === ")" && nesting) nesting--;
          unaryN = "!~-+".includes(z) ? unaryN + 1 : 0;
          if (unaryN > 12 || (z === "?" && ++ternary > 8)) fail(5);
        }
        root = c.err ? 0 : funcParse();
      } else root = expr();
      ws();
      if (!c.err && c.i < len) fail(1);
      if (!c.err) { p.ty = ND(root).ty; gen(root); }
      if (!c.err && c.maxsp > DEPTH) fail(5);
    }
    let voices = 0;
    if (!c.err && p.func) { for (const x of p.ins) if (x.op === O.MUSIC) voices += x.k === 1 ? 4 : 1; if (voices > 8) { c.err = 4; c.pos = len; } }
    if (!c.err && p.func && (p.lib & 0x80) && (p.lib & 31) > 16) { c.err = 8; c.pos = len; }   /* (B2: y's word the 16th) */
    if (!c.err && p.func && (p.lib & 31)) {           /* (fvm.c fvm_func_nloc) a library program: no user state, its locals
                                                         * above the stack's deepest within FVM_DEPTH */
      let nloc = 0, bad = false;
      for (const x of p.ins) { if (x.md === FM.STATE && x.op !== O.LIB) bad = true; if (x.md === FM.LOCAL && x.k + 1 > nloc) nloc = x.k + 1; }
      if (bad || c.maxsp + nloc > DEPTH) { c.err = 8; c.pos = len; }
    }
    if (!c.err && p.func) {                              /* (B2, fvm.c) the full rate: t's bits, or y tw fb ca */
      let rt = 0, bo = 0, lf = 0;
      for (const x of p.ins) {
        rt |= x.md === FM.ARR && x.k === 0;
        bo |= (x.op >= O.AND && x.op <= O.SHR) || x.op === O.NOT;
        lf |= x.op === O.LIB && LIB_FULL.has(LIB[x.k & 63][0]);
      }
      if ((rt && bo) || lf) p.lib |= 0x40;
    }
    const ok = !c.err;
    return { rc: c.err, err: FE[c.err], pos: c.pos, n: ok ? p.ins.length : 0, depth: c.maxsp, nstate: p.nstate, npool: p.npool, ty: p.ty, func: p.func, lib: p.lib,
      nodes: c.nd.length, nlocal: c.nlocal, voices, chars: len, ins: ok ? p.ins : [], pool: p.pool.slice() };
  }

  /* ---- the machine: one sample (fvm_func_run's loop; MATH's block machine gives the same values) */
  function music(kind, x, y, z, e) {
    const tick = e.t >>> 0; const age = I(kind < 2 ? y : x); let env, signal = 0;
    const envf = (age, dur) => {
      if (age < 0 || age >= dur) return 0;
      const a = age, up = a < 1024 ? a * 32 : 32767, shift = dur > 65536 ? 2 : 0; let down;
      if (!(dur & (dur - 1))) down = Math.floor(((dur - a) >>> shift) * 32767 / (dur >>> shift));
      else if (dur === 24576 && !shift) down = Math.floor((((dur - a) * 32767) >>> 13) / 3);
      else down = Math.floor(((dur - a) >>> shift) * 32767 / (dur >>> shift));
      return Math.floor(up * down / 32768);
    };
    const tone = (note, color) => {
      const inc = pitchInc(Math.max(0, Math.min(127, note)) * 16), ph = Math.imul(inc, tick) >>> 0;
      const a = sineI(ph), b = inc < 0x20000000 ? sineI(Math.imul(ph, 2) >>> 0) : 0, c3 = inc < 0x15555555 ? sineI(Math.imul(ph, 3) >>> 0) : 0;
      color = Math.max(0, Math.min(65536, color));
      return Math.trunc((a * 3 + mulq15(b + Math.trunc(c3 / 2), color >> 1)) / 5);
    };
    if (kind === 0) { env = envf(age, 65536); signal = tone(I(x), I(z)); }
    else if (kind === 1) {
      env = envf(age, 262144); let root = Math.max(0, Math.min(103, I(x))); const color = Math.max(0, Math.min(65536, I(z)));
      const third = color < 32768 ? 3 : 4, top = color > 49152 ? 10 : 12; if (color >= 32768) root = Math.min(115, root + 12);
      signal = Math.trunc((tone(root, 0) + tone(root + third, 0) + tone(root + 7, 0) + tone(root + top, 0)) / 4);
    } else {
      const dur = kind === 2 ? 32768 : kind === 3 ? 24576 : 8192;
      env = envf(age, dur); if (!env) return 0;
      const samples = Math.floor((age >>> 0) * (e.bps || 22050) / 65536) >>> 0;
      const noise = (hash((tick + kind * 977) >>> 0) >>> 16) - 32768;
      if (kind === 2) {
        let phase = Math.imul(samples, pitchInc(33 * 16)) >>> 0; const d = samples + 900;
        if (d < 65536) { const q1 = Math.floor(176947200 / d), r1 = 176947200 - q1 * d, t = (r1 * 65536) >>> 0, q2 = Math.floor(t / d); phase = (phase - ((q1 * 65536 + q2 + (t !== q2 * d ? 1 : 0)) >>> 0)) >>> 0; }
        else phase = (phase + Math.floor(samples * 3 * 4294967296 / d)) >>> 0;
        signal = sineI(phase);
      } else if (kind === 3) signal = Math.trunc(noise * 3 / 5) + Math.trunc(sineI(Math.imul(samples, pitchInc(54 * 16)) >>> 0) / 3);
      else signal = Math.trunc(noise / 2);
    }
    return (mulq15(signal, env) * 2) >>> 0;
  }
  /* a program to run: run(e) one sample; e: { arr: [..] per FA, u: [..] per FU, t (the music's tick) }, state kept inside */
  function machine(prog) {
    const ins = prog.ins, pool = prog.pool, n = ins.length, stack = new Array(16).fill(0), local = new Array(10).fill(0), state = new Int32Array(8);
    const run = (e) => {
      let sp = 0;
      for (let pc = 0; pc < n; pc++) {
        const x = ins[pc], op = x.op; let b = x.k, a;
        if (op === O.LIB) { sp -= x.sl - 1; stack[sp - 1] = 0; continue; }   /* (the library: the firmware's) */
        if (op === O.SAVE) { a = stack[--sp]; if (x.md === FM.STATE) state[b] = a | 0; else local[b] = a; continue; }
        if (x.md === FM.ARR) b = e.arr[b] ? e.arr[b] : 0; else if (x.md === FM.UNI) b = e.u[b] >>> 0; else if (x.md === FM.LOCAL) b = local[b]; else if (x.md === FM.STATE) b = state[b] >>> 0;
        if (op === O.PUSH) { stack[sp++] = b >>> 0; continue; }
        if (isBin(op) || op === O.LP || op === O.HP) { if (x.md === FM.STK) b = stack[--sp]; }
        a = stack[sp - 1];
        if (isBin(op)) { stack[sp - 1] = op2(op, a, b); continue; }
        if (isUn(op)) { stack[sp - 1] = op1(op, a); continue; }
        switch (op) {
          case O.MUSIC: { let z = 0, y = 0; if (x.k < 2) { z = stack[--sp]; y = stack[--sp]; } stack[sp - 1] = music(x.k, stack[sp - 1], y, z, e); break; }
          case O.SEL: { const yy = stack[--sp], xx = stack[--sp]; stack[sp - 1] = stack[sp - 1] ? xx : yy; break; }
          case O.TAB: stack[sp - 1] = pool[(x.k >>> 8) + a % (x.k & 255)]; break;
          case O.PH: { const si = x.sl & 7; let q = state[si] >>> 0; q = (q + Math.floor(I(a) * PH_K / 65536)) >>> 0; state[si] = q | 0; stack[sp - 1] = q >>> 16; break; }
          case O.LP: case O.HP: { const si = x.sl & 7; let y = state[si]; const k = Math.max(0, Math.min(65536, I(b))); y = (y + Math.floor(((I(a) - y) | 0) * k / 65536)) | 0; state[si] = y; stack[sp - 1] = op === O.LP ? y >>> 0 : (a - y) >>> 0; break; }
        }
      }
      return sp ? stack[0] >>> 0 : 0;
    };
    run.reset = () => { state.fill(0); local.fill(0); };
    return run;
  }
  return { compile, machine, FT_INT, FT_FIX, FA, FU, FE, FS, sineI, hash, pitchInc };
})();
