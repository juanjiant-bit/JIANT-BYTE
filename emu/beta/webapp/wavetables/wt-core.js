// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Juan Ignacio Antonucci (Juan Jiant)
//
// User wavetables, phase 1 (docs: wtconv design.md §4): the converter's pure code, the same in the browser and in node
// (web/wavetables/test_wt.mjs). No DOM, no Web Audio.
//
// - WAV in and out (PCM 8/16/24/32, float 32/64, extensible; Serum's `clm ` chunk, `smpl` loops)
// - the period (McLeod's NSDF, the median over windows), cycles, 128-point band-limited frames, phase lock,
//   DC, keys spread over 32 frames, smoothing between frames, soften (a low-pass), normalising
// - the 8-bit encodings (linear or mu-law curve, a gain per frame, the error shaped to the top harmonics) and their
//   decoder, exactly as the device will decode (design.md §4.6)
// - the .jwt record, its CRC-32
// - the device's frame reader in JS: the user frame build (8 grid frames from the stored table) and eng_wave.c's
//   wf_map / wf_mix / wf_read, integer for integer

export const N = 128;                  // points a frame (WAVE's WF_N)
export const NF = 32;                  // frames a table (one 4 KiB sector at 8 bits)
export const NH = 63;                  // harmonics kept (N / 2 - 1)
export const NAME_LEN = 12;            // the device's name length, ASCII
export const SLOTS = 8;                // U1..U8: the library's (a device lists its own, WT_LIST nslot: BYTE v1.4b3 on 6)
export const JWT_HDR = 256;            // the .jwt header (one flash page): fields, DRUM-W rows, frame gains
export const JWT_VERSION = 1;
export const ENC_LINEAR = 0, ENC_MULAW = 1;
export const MU = 7;                   // the curve's mu (ENC_MULAW): see design.md §4.6 for why so gentle
export const FL_PHASE = 1, FL_FRAMENORM = 2, FL_GAIN = 4, FL_SHAPED = 8;
export const FULL = 32512;             // a full-scale point (127 * 256): the 8-bit code 127 decoded

/* ------------------------------------------------------------------------------------------------ small things --- */
const TAU = 2 * Math.PI;
const clamp = (v, lo, hi) => (v < lo ? lo : v > hi ? hi : v);
export const nextPow2 = (n) => { let p = 1; while (p < n) p <<= 1; return p; };
/* a deterministic PRNG (mulberry32): the dither repeats, tests repeat */
export function rng(seed = 1) {
  let a = seed >>> 0;
  return () => { a = (a + 0x6d2b79f5) >>> 0; let t = a; t = Math.imul(t ^ (t >>> 15), t | 1);
    t ^= t + Math.imul(t ^ (t >>> 7), t | 61); return ((t ^ (t >>> 14)) >>> 0) / 4294967296; };
}

const CRC_T = (() => { const t = new Uint32Array(256); for (let n = 0; n < 256; n++) { let c = n;
  for (let k = 0; k < 8; k++) c = c & 1 ? 0xedb88320 ^ (c >>> 1) : c >>> 1; t[n] = c >>> 0; } return t; })();
/* zlib's CRC-32 (the firmware's st_crc32, fm1backup.js bkCrc) */
export function crc32(bytes, from = 0, to = bytes.length) {
  let c = 0xffffffff;
  for (let i = from; i < to; i++) c = CRC_T[(c ^ bytes[i]) & 0xff] ^ (c >>> 8);
  return (c ^ 0xffffffff) >>> 0;
}

/* in-place radix-2 FFT (re, im: Float64Array of a power of two); inv: the inverse, scaled 1/n */
export function fft(re, im, inv = false) {
  const n = re.length;
  for (let i = 1, j = 0; i < n; i++) {
    let b = n >> 1;
    for (; j & b; b >>= 1) j ^= b;
    j ^= b;
    if (i < j) { let t = re[i]; re[i] = re[j]; re[j] = t; t = im[i]; im[i] = im[j]; im[j] = t; }
  }
  for (let len = 2; len <= n; len <<= 1) {
    const a = (inv ? TAU : -TAU) / len, wr = Math.cos(a), wi = Math.sin(a);
    for (let i = 0; i < n; i += len) {
      let cr = 1, ci = 0;
      for (let k = 0; k < len >> 1; k++) {
        const p = i + k, q = p + (len >> 1), xr = re[q] * cr - im[q] * ci, xi = re[q] * ci + im[q] * cr;
        re[q] = re[p] - xr; im[q] = im[p] - xi; re[p] += xr; im[p] += xi;
        const t = cr * wr - ci * wi; ci = cr * wi + ci * wr; cr = t;
      }
    }
  }
  if (inv) for (let i = 0; i < n; i++) { re[i] /= n; im[i] /= n; }
}

/* ---------------------------------------------------------------------------------------------------------- WAV --- */
const fourcc = (b, o) => String.fromCharCode(b[o], b[o + 1], b[o + 2], b[o + 3]);
/* a RIFF WAVE file -> { rate, channels, bits, float, length, data (mono, Float32Array), clm (Serum's frame length, 0),
 * loop ({ start, end } of the first smpl loop, or null) }; throws on anything else */
export function parseWav(buf) {
  const b = buf instanceof Uint8Array ? buf : new Uint8Array(buf);
  const dv = new DataView(b.buffer, b.byteOffset, b.byteLength);
  if (b.length < 12 || fourcc(b, 0) !== "RIFF" || fourcc(b, 8) !== "WAVE") throw new Error("not a WAV file");
  let fmt = null, data = null, clm = 0, loop = null;
  for (let o = 12; o + 8 <= b.length;) {
    const id = fourcc(b, o), sz = dv.getUint32(o + 4, true), p = o + 8;
    if (id === "fmt ") {
      let tag = dv.getUint16(p, true);
      const bits = dv.getUint16(p + 14, true);
      if (tag === 0xfffe && sz >= 40) tag = dv.getUint16(p + 24, true);
      fmt = { tag, channels: dv.getUint16(p + 2, true), rate: dv.getUint32(p + 4, true), align: dv.getUint16(p + 12, true), bits };
    } else if (id === "data") {
      data = { off: p, len: Math.min(sz, b.length - p) };
    } else if (id === "clm ") {
      const m = /<!>\s*(\d+)/.exec(String.fromCharCode(...b.subarray(p, Math.min(p + sz, p + 64))));
      if (m) clm = +m[1];
    } else if (id === "smpl" && sz >= 36 + 24 && dv.getUint32(p + 28, true) > 0) {
      loop = { start: dv.getUint32(p + 36 + 8, true), end: dv.getUint32(p + 36 + 12, true) };
    }
    o = p + sz + (sz & 1);
  }
  if (!fmt || !data) throw new Error("WAV without fmt or data");
  const { tag, channels, bits } = fmt, bps = bits >> 3, align = fmt.align || channels * bps;
  if (!channels || !(tag === 1 && [8, 16, 24, 32].includes(bits)) && !(tag === 3 && (bits === 32 || bits === 64)))
    throw new Error(`unsupported WAV encoding (format ${tag}, ${bits} bits)`);
  const n = Math.floor(data.len / align), out = new Float32Array(n);
  for (let i = 0; i < n; i++) {
    let s = 0;
    for (let c = 0; c < channels; c++) {
      const o = data.off + i * align + c * bps;
      s += tag === 3 ? (bits === 32 ? dv.getFloat32(o, true) : dv.getFloat64(o, true))
        : bits === 8 ? (b[o] - 128) / 128 : bits === 16 ? dv.getInt16(o, true) / 32768
        : bits === 24 ? ((b[o] | b[o + 1] << 8 | b[o + 2] << 16) << 8 >> 8) / 8388608 : dv.getInt32(o, true) / 2147483648;
    }
    out[i] = s / channels;
  }
  return { rate: fmt.rate, channels, bits, float: tag === 3, length: n, data: out, clm, loop };
}

/* mono float samples -> a WAV file (16-bit PCM or 32-bit float), with Serum's clm chunk when clm > 0 */
export function makeWav(samples, rate, { bits = 32, clm = 0 } = {}) {
  const fl = bits === 32, bps = bits >> 3, dataLen = samples.length * bps;
  const clmText = clm ? `<!>${clm} 00000000 wavetable (JIANT BYTE)` : "";
  const clmLen = clmText.length + (clmText.length & 1), total = 12 + 24 + (clm ? 8 + clmLen : 0) + 8 + dataLen;
  const b = new Uint8Array(total), dv = new DataView(b.buffer);
  const put = (o, s) => { for (let i = 0; i < s.length; i++) b[o + i] = s.charCodeAt(i); };
  put(0, "RIFF"); dv.setUint32(4, total - 8, true); put(8, "WAVE");
  put(12, "fmt "); dv.setUint32(16, 16, true); dv.setUint16(20, fl ? 3 : 1, true); dv.setUint16(22, 1, true);
  dv.setUint32(24, rate, true); dv.setUint32(28, rate * bps, true); dv.setUint16(32, bps, true); dv.setUint16(34, bits, true);
  let o = 36;
  if (clm) { put(o, "clm "); dv.setUint32(o + 4, clmText.length, true); put(o + 8, clmText); o += 8 + clmLen; }
  put(o, "data"); dv.setUint32(o + 4, dataLen, true); o += 8;
  for (let i = 0; i < samples.length; i++, o += bps) {
    const v = clamp(samples[i], -1, 1);
    if (fl) dv.setFloat32(o, v, true); else dv.setInt16(o, Math.round(v * 32767), true);
  }
  return b;
}

/* -------------------------------------------------------------------------------------- the period (McLeod NSDF) --- */
/* the NSDF of x[from .. from + W) for lags 0 .. maxLag (FFT autocorrelation, the energy term by running sums) */
function nsdf(x, from, W, maxLag) {
  const M = nextPow2(2 * W), re = new Float64Array(M), im = new Float64Array(M);
  for (let i = 0; i < W; i++) re[i] = x[from + i] || 0;
  fft(re, im);
  for (let i = 0; i < M; i++) { re[i] = re[i] * re[i] + im[i] * im[i]; im[i] = 0; }
  fft(re, im, true);
  const out = new Float64Array(maxLag + 1);
  let m = 2 * re[0];
  for (let t = 0; t <= maxLag; t++) {
    if (t > 0) { const a = x[from + t - 1] || 0, c = x[from + W - t] || 0; m -= a * a + c * c; }
    out[t] = m > 1e-12 ? 2 * re[t] / m : 0;
  }
  return out;
}
/* McLeod's peak pick: the key maxima between positive-going zero crossings; the first >= k x the highest, refined
 * by a parabola: { period (fractional, samples), clarity } or null */
function mpmPick(n, minLag, k = 0.9) {
  const peaks = [];
  let t = 1;
  while (t < n.length && n[t] > 0) t++;                       // past the zero lag's lobe
  while (t < n.length) {
    while (t < n.length && n[t] <= 0) t++;
    let best = -1, bi = -1;
    while (t < n.length && n[t] > 0) { if (n[t] > best) { best = n[t]; bi = t; } t++; }
    if (bi > 0 && bi >= minLag && bi < n.length - 1) peaks.push(bi);
  }
  if (!peaks.length) return null;
  const top = Math.max(...peaks.map((i) => n[i]));
  const i = peaks.find((j) => n[j] >= k * top);
  const a = n[i - 1], b = n[i], c = n[i + 1], d = a - 2 * b + c, off = d < 0 ? 0.5 * (a - c) / d : 0;
  return { period: i + off, clarity: b - 0.25 * (a - c) * off };
}
/* the period of x[from .. to): NSDF windows (2048 at 44.1/48 kHz, 4096 above), hop W/2, the median of the windows
 * clear enough; also the track (each window's f0 and clarity, for the overlay) */
export function detectPeriod(x, rate, { from = 0, to = x.length, fmin = 30, fmax = 2000 } = {}) {
  const W = rate > 64000 ? 4096 : 2048, maxLag = Math.min(Math.floor(W * 0.6), Math.ceil(rate / fmin));
  const minLag = Math.max(2, Math.floor(rate / fmax)), track = [];
  const span = to - from;
  const starts = [];
  if (span <= W) starts.push(from);
  else for (let s = from; s + W <= to; s += W >> 1) starts.push(s);
  const Wn = Math.min(W, span);
  for (const s of starts) {
    let e = 0;
    for (let i = 0; i < Wn; i++) e += x[s + i] * x[s + i];
    if (e / Wn < 1e-7) { track.push({ at: s, f0: 0, clarity: 0 }); continue; }
    const p = mpmPick(nsdf(x, s, Wn, Math.min(maxLag, Wn - 2)), minLag);
    track.push(p ? { at: s, f0: rate / p.period, clarity: p.clarity, period: p.period } : { at: s, f0: 0, clarity: 0 });
  }
  const good = track.filter((t) => t.clarity >= 0.5).map((t) => t.period).sort((a, b) => a - b);
  const pool = good.length ? good : track.filter((t) => t.period).map((t) => t.period).sort((a, b) => a - b);
  if (!pool.length) return { period: 0, f0: 0, clarity: 0, track };
  const period = pool[pool.length >> 1];
  const clar = track.filter((t) => t.period && Math.abs(t.period - period) / period < 0.03).map((t) => t.clarity);
  return { period, f0: rate / period, clarity: clar.length ? clar.reduce((a, b) => a + b) / clar.length : 0, track };
}
const NOTES = ["C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"];
export function noteName(f0) {
  if (!(f0 > 0)) return "--";
  const m = Math.round(69 + 12 * Math.log2(f0 / 440));
  return NOTES[((m % 12) + 12) % 12] + (Math.floor(m / 12) - 1);
}

/* --------------------------------------------------------------------------------------------- cycles -> frames --- */
/* a Catmull-Rom read of x at a fractional index */
const cubic = (x, t) => {
  const i = Math.floor(t), f = t - i, g = (k) => x[clamp(i + k, 0, x.length - 1)];
  const a = g(-1), b = g(0), c = g(1), d = g(2);
  return b + 0.5 * f * (c - a + f * (2 * a - 5 * b + 4 * c - d + f * (3 * (b - c) + d - a)));
};
/* the cycles of period P in [from, to): their starts, the first at the fundamental's upward zero crossing */
export function sliceCycles(x, period, from, to) {
  if (!(period >= 2) || to - from < period) return [];
  let cr = 0, ci = 0;                                         // the fundamental's phase over the first cycle
  const P = Math.floor(period);
  for (let i = 0; i < P; i++) { const a = TAU * i / period; cr += x[from + i] * Math.cos(a); ci -= x[from + i] * Math.sin(a); }
  const ph = Math.atan2(ci, cr);                              // x ~ cos(2 pi i / P + ph): rises through zero at -pi/2
  let off = ((-Math.PI / 2 - ph) / TAU) * period;
  off = ((off % period) + period) % period;
  const out = [];
  for (let s = from + off; s + period <= to; s += period) out.push(s);
  return out;
}
/* the harmonics 0 .. NH of one cycle of x from `start`, `period` samples long (fractional): sampled at M points
 * (cubic; M >= the period, so never decimated), a DFT, scaled to amplitudes. -> { re, im } (Float64Array NH + 1) */
export function cycleHarmonics(x, start, period) {
  const M = Math.max(256, nextPow2(Math.ceil(period))), re = new Float64Array(M), im = new Float64Array(M);
  for (let i = 0; i < M; i++) re[i] = cubic(x, start + i * period / M);
  fft(re, im);
  return trimHarmonics(re, im, M);
}
/* the harmonics of a whole-sample cycle (a Serum frame, a single-cycle file): a DFT of its own length */
export function arrayHarmonics(a) {
  const L = a.length;
  if ((L & (L - 1)) === 0) { const re = Float64Array.from(a), im = new Float64Array(L); fft(re, im); return trimHarmonics(re, im, L); }
  const re = new Float64Array(NH + 1), im = new Float64Array(NH + 1);
  for (let h = 0; h <= NH && h <= L >> 1; h++) {
    let r = 0, i = 0;
    for (let n = 0; n < L; n++) { const w = TAU * h * n / L; r += a[n] * Math.cos(w); i -= a[n] * Math.sin(w); }
    re[h] = r / L; im[h] = i / L;
  }
  return { re, im };
}
function trimHarmonics(re, im, M) {
  const r = new Float64Array(NH + 1), i = new Float64Array(NH + 1);
  for (let h = 0; h <= NH && h < M >> 1; h++) { r[h] = re[h] / M; i[h] = im[h] / M; }
  return { re: r, im: i };
}
/* harmonics -> N points (the inverse DFT, h 0 .. NH) */
export function synth(H, n = N) {
  const re = new Float64Array(n), im = new Float64Array(n);
  for (let h = 0; h <= NH && h < n >> 1; h++) {
    re[h] = H.re[h] * n; im[h] = H.im[h] * n;
    if (h) { re[n - h] = H.re[h] * n; im[n - h] = -H.im[h] * n; }
  }
  fft(re, im, true);
  return re;
}
/* N points -> harmonics */
export const frameHarmonics = (f) => arrayHarmonics(f);
/* rotate so harmonic 1 sits at phase 0 (a cosine's peak at point 0): neighbouring frames do not cancel */
export function phaseLock(H) {
  const r = Math.hypot(H.re[1], H.im[1]);
  if (r < 1e-9) return H;
  const p = Math.atan2(H.im[1], H.re[1]), re = new Float64Array(NH + 1), im = new Float64Array(NH + 1);
  for (let h = 0; h <= NH; h++) {
    const c = Math.cos(h * p), s = Math.sin(h * p);
    re[h] = H.re[h] * c + H.im[h] * s; im[h] = H.im[h] * c - H.re[h] * s;
  }
  return { re, im };
}
/* soften (0..1): a gentle low-pass on the harmonics, 4th order, its corner from h 63 down to about h 10 */
export function softenGain(h, amt) {
  if (!(amt > 0)) return 1;
  const hc = 63 * Math.pow(10 / 63, amt);
  return 1 / Math.sqrt(1 + Math.pow(h / hc, 4));
}
/* the log spectrum of a cycle (h 1..32): BY CHANGE's distance */
const specOf = (H) => Array.from({ length: 32 }, (_, k) => Math.log10(1e-6 + Math.hypot(H.re[k + 1], H.im[k + 1])));
/* K cycles of `count`: EVEN (equal steps) or BY CHANGE (equal steps of the accumulated spectral change) */
export function pickCycles(count, K, pick = "even", spectra = null) {
  K = Math.min(K, count);
  if (K <= 1) return [0];
  if (pick !== "change" || !spectra) return Array.from({ length: K }, (_, k) => Math.round(k * (count - 1) / (K - 1)));
  const acc = [0];
  for (let i = 1; i < count; i++) {
    let d = 0;
    for (let k = 0; k < spectra[i].length; k++) d += (spectra[i][k] - spectra[i - 1][k]) ** 2;
    acc.push(acc[i - 1] + Math.sqrt(d) + 1e-6);
  }
  const out = [];
  for (let k = 0; k < K; k++) {
    const goal = acc[count - 1] * k / (K - 1);
    let i = 0;
    while (i < count - 1 && acc[i + 1] <= goal) i++;
    out.push(i);
  }
  return [...new Set(out)].sort((a, b) => a - b);
}

/* the table: keys (harmonics, one per picked cycle) -> NF float frames of N points, peak 1.
 * o: { removeDc, phaseLock, normalise: "table"|"frame", smooth 0..1, soften 0..1 } */
export function buildFrames(keys, o = {}) {
  const { removeDc = true, phaseLock: lock = true, normalise = "table", smooth = 0, soften = 0 } = o;
  const ks = keys.map((H0) => {
    let H = lock ? phaseLock(H0) : H0;
    const re = Float64Array.from(H.re), im = Float64Array.from(H.im);
    if (removeDc) re[0] = im[0] = 0;
    for (let h = 1; h <= NH; h++) { const g = softenGain(h, soften); re[h] *= g; im[h] *= g; }
    return synth({ re, im });
  });
  const K = ks.length, frames = [];
  for (let j = 0; j < NF; j++) {                              // the keys spread across NF frames, linearly
    const u = K > 1 ? j * (K - 1) / (NF - 1) : 0, a = Math.floor(u), b = Math.min(a + 1, K - 1), f = u - a;
    const fr = new Float64Array(N);
    for (let i = 0; i < N; i++) fr[i] = ks[a][i] * (1 - f) + ks[b][i] * f;
    frames.push(fr);
  }
  if (smooth > 0) {                                           // between frames: a [s/2, 1-s, s/2] kernel, twice
    const passes = 1 + Math.round(smooth * 3), s = smooth;
    for (let p = 0; p < passes; p++) {
      const prev = frames.map((f) => Float64Array.from(f));
      for (let j = 0; j < NF; j++) {
        const l = prev[Math.max(j - 1, 0)], r = prev[Math.min(j + 1, NF - 1)];
        for (let i = 0; i < N; i++) frames[j][i] = (1 - s) * prev[j][i] + s * 0.5 * (l[i] + r[i]);
      }
    }
  }
  if (normalise === "frame") {
    for (const f of frames) { const m = peakOf(f); if (m > 1e-9) for (let i = 0; i < N; i++) f[i] /= m; }
  } else {
    let m = 0;
    for (const f of frames) m = Math.max(m, peakOf(f));
    if (m > 1e-9) for (const f of frames) for (let i = 0; i < N; i++) f[i] /= m;
  }
  return frames;
}
const peakOf = (f) => { let m = 0; for (let i = 0; i < f.length; i++) m = Math.max(m, Math.abs(f[i])); return m; };

/* any number of N-point frames -> NF (a Serum table's 256, a single cycle's 1): picked evenly, spread linearly */
export function spreadFrames(list) {
  return buildFrames(list.map((f) => (f.re ? f : frameHarmonics(f))), { removeDc: true, phaseLock: false, normalise: "table" });
}
/* the source chain for audio: x (mono), rate, the period, a region -> { cycles, keys, frames } */
export function framesFromAudio(x, period, from, to, o = {}) {
  const starts = sliceCycles(x, period, from, to);
  if (!starts.length) return { cycles: [], picked: [], frames: null };
  const K = o.keys || NF;
  let picked;
  if (o.pick === "change") {
    const all = starts.length > 400 ? starts.filter((_, i) => i % Math.ceil(starts.length / 400) === 0) : starts;
    const specs = all.map((s) => specOf(cycleHarmonics(x, s, period)));
    picked = pickCycles(all.length, K, "change", specs).map((i) => starts.indexOf(all[i]));
  } else picked = pickCycles(starts.length, K, "even");
  const keys = picked.map((i) => cycleHarmonics(x, starts[i], period));
  return { cycles: starts, picked, frames: buildFrames(keys, o) };
}

/* the DRUM-W / wt() rows: 4 frames at A = 0, 1/3, 2/3, 1, 32 points + a guard, band-limited to 15 harmonics, int8 */
export function drumRows(frames) {
  const rows = new Int8Array(4 * 33);
  for (let r = 0; r < 4; r++) {
    const u = r * (frames.length - 1) / 3, a = Math.floor(u), b = Math.min(a + 1, frames.length - 1), f = u - a;
    const fr = new Float64Array(N);
    for (let i = 0; i < N; i++) fr[i] = frames[a][i] * (1 - f) + frames[b][i] * f;
    const H = frameHarmonics(fr), re = new Float64Array(NH + 1), im = new Float64Array(NH + 1);
    for (let h = 1; h <= 15; h++) { re[h] = H.re[h]; im[h] = H.im[h]; }
    const p = synth({ re, im }, 32);
    for (let i = 0; i < 32; i++) rows[r * 33 + i] = clamp(Math.round(p[i] * 127), -127, 127);
    rows[r * 33 + 32] = rows[r * 33];
  }
  return rows;
}

/* --------------------------------------------------------------------------------------------- 8-bit encodings --- */
/* the decode tables: code (-128..127, indexed code + 128) -> int16. LINEAR code * 256; MULAW a mu-law curve with
 * the same full scale (127 -> 32512), finer steps near zero */
export const LUT = (() => {
  const lin = new Int16Array(256), mu = new Int16Array(256);
  for (let c = -128; c < 128; c++) {
    lin[c + 128] = c * 256;
    const a = Math.min(Math.abs(c), 127) / 127, v = Math.round(FULL * (Math.pow(1 + MU, a) - 1) / MU);
    mu[c + 128] = c < 0 ? (c === -128 ? -32768 : -v) : v;
  }
  return [lin, mu];
})();
/* the device's decode of one point (design.md §4.6): LUT[code] x (g + 1) >> 8 (an arithmetic shift) */
export const decodePoint = (lut, code, g) => (lut[code + 128] * (g + 1)) >> 8;

/* the error weights over harmonics 0..64 for SHAPE: the low and mid harmonics count, the top ones little (the device's
 * linear read between points and WAVE's filter soften them there) */
export const SHAPE_W = Float64Array.from({ length: 65 }, (_, h) =>
  h === 0 ? 0.25 : h <= 20 ? 1 : h >= 64 ? 0.002 : 0.002 + 0.998 * 0.5 * (1 + Math.cos(Math.PI * (h - 20) / 44)));
const COS = new Float64Array(N * 65), SIN = new Float64Array(N * 65);
for (let n = 0; n < N; n++) for (let h = 0; h <= 64; h++) { COS[n * 65 + h] = Math.cos(TAU * h * n / N); SIN[n * 65 + h] = Math.sin(TAU * h * n / N); }

/* the nearest code to t (int16 units) through a LUT and gain g */
function nearestCode(lut, g, t) {
  let lo = -128, hi = 127;
  while (hi - lo > 1) { const m = (lo + hi) >> 1; if (decodePoint(lut, m, g) <= t) lo = m; else hi = m; }
  return Math.abs(decodePoint(lut, hi, g) - t) < Math.abs(decodePoint(lut, lo, g) - t) ? hi : lo;
}
/* the gain byte for a frame of peak p (int16 units): the smallest that still reaches p */
export const gainFor = (p) => clamp(Math.ceil(p / FULL * 256) - 1, 0, 255);

/* one frame of targets t (int16 units, Float64Array N) -> codes (Int8Array N). o: { lut, g, shape, dither, rnd } */
export function quantiseFrame(t, { lut, g = 255, shape = false, dither = false, rnd = Math.random } = {}) {
  const c = new Int8Array(N);
  if (!shape) {
    for (let n = 0; n < N; n++) {
      let v = t[n];
      if (dither) {                                           // TPDF of one local step
        const k = nearestCode(lut, g, v), step = Math.max(1, Math.abs(decodePoint(lut, clamp(k + (v >= 0 ? 1 : -1), -128, 127), g) - decodePoint(lut, k, g)));
        v += (rnd() - rnd()) * step;
      }
      c[n] = nearestCode(lut, g, v);
    }
    return c;
  }
  /* error diffusion round the cycle (first order, its noise rises to the top), twice so the wrap settles; then a
   * descent: each point one code up or down while the weighted spectral error falls */
  let e = 0;
  for (let pass = 0; pass < 2; pass++)
    for (let n = 0; n < N; n++) { const v = t[n] - e; c[n] = nearestCode(lut, g, v); e = decodePoint(lut, c[n], g) - v; }
  const er = new Float64Array(65), ei = new Float64Array(65);
  for (let n = 0; n < N; n++) {
    const d = decodePoint(lut, c[n], g) - t[n];
    for (let h = 0; h <= 64; h++) { er[h] += d * COS[n * 65 + h]; ei[h] -= d * SIN[n * 65 + h]; }
  }
  for (let it = 0; it < 12; it++) {
    let moved = 0;
    for (let n = 0; n < N; n++) {
      const cur = decodePoint(lut, c[n], g);
      let best = 0, bestK = c[n];
      for (const s of [-1, 1]) {
        const k = c[n] + s;
        if (k < -128 || k > 127) continue;
        const dd = decodePoint(lut, k, g) - cur;
        let dJ = 0;
        for (let h = 0; h <= 64; h++) {
          const cr = COS[n * 65 + h], si = SIN[n * 65 + h];
          dJ += SHAPE_W[h] * (2 * dd * (er[h] * cr - ei[h] * si) + dd * dd);
        }
        if (dJ < best - 1e-9) { best = dJ; bestK = k; }
      }
      if (bestK !== c[n]) {
        const dd = decodePoint(lut, bestK, g) - cur;
        for (let h = 0; h <= 64; h++) { er[h] += dd * COS[n * 65 + h]; ei[h] -= dd * SIN[n * 65 + h]; }
        c[n] = bestK; moved++;
      }
    }
    if (!moved) break;
  }
  return c;
}

/* the encoder presets the A/B compares; SMOOTHED is the converter's default */
export const ENCODE_PLAIN = { enc: ENC_LINEAR, gain: false, shape: false, dither: true };
export const ENCODE_SMOOTH = { enc: ENC_LINEAR, gain: true, shape: true, dither: false };
/* float frames (peak <= 1) -> { codes (Int8Array NF*N), gains (Uint8Array NF), enc, flags, decoded (Int16Array), err }
 * o: { enc, gain, shape, dither, seed } */
export function encodeTable(frames, o = {}) {
  const { enc = ENC_LINEAR, gain = true, shape = true, dither = false, seed = 1 } = o;
  const lut = LUT[enc], nf = frames.length, codes = new Int8Array(nf * N), gains = new Uint8Array(nf).fill(255);
  const rnd = rng(seed);
  for (let f = 0; f < nf; f++) {
    const t = Float64Array.from(frames[f], (v) => v * FULL);
    if (gain) gains[f] = gainFor(peakOf(t));
    codes.set(quantiseFrame(t, { lut, g: gains[f], shape, dither, rnd }), f * N);
  }
  const flags = (gain ? FL_GAIN : 0) | (shape ? FL_SHAPED : 0);
  const decoded = decodeTable({ codes, gains, enc, frames: nf });
  return { codes, gains, enc, flags, decoded, err: tableError(frames, decoded) };
}
/* the 16-bit reference: the frames rounded to int16 (the A/B's third choice) */
export function referenceTable(frames) {
  const d = new Int16Array(frames.length * N);
  frames.forEach((f, j) => { for (let i = 0; i < N; i++) d[j * N + i] = Math.round(f[i] * FULL); });
  return d;
}
/* a table's codes -> int16 frames, as the device decodes (gain 255 = none) */
export function decodeTable({ codes, gains, enc, frames: nf, bits = 8 }) {
  const out = new Int16Array(nf * N);
  if (bits === 16) { out.set(codes); return out; }
  const lut = LUT[enc] || LUT[0];
  for (let f = 0; f < nf; f++) {
    const g = gains ? gains[f] : 255;
    for (let i = 0; i < N; i++) out[f * N + i] = decodePoint(lut, codes[f * N + i], g);
  }
  return out;
}
/* the error of decoded against the float frames: { snr (dB, error under the table's RMS, all harmonics),
 * band (dB, the error in harmonics 1..20 under the table's RMS), weighted (dB, SHAPE_W) } */
export function tableError(frames, decoded) {
  let sig = 0, err = 0, band = 0, wsum = 0;
  for (let f = 0; f < frames.length; f++) {
    const d = new Float64Array(N);
    for (let i = 0; i < N; i++) { const t = frames[f][i] * FULL; sig += t * t; d[i] = decoded[f * N + i] - t; err += d[i] * d[i]; }
    const re = Float64Array.from(d), im = new Float64Array(N);
    fft(re, im);
    for (let h = 1; h <= 64; h++) {
      const p = (re[h] * re[h] + im[h] * im[h]) * (h === 64 ? 1 : 2) / N;
      if (h <= 20) band += p;
      wsum += p * SHAPE_W[h];
    }
  }
  const db = (e) => (sig > 0 ? 10 * Math.log10(Math.max(e, 1e-12) / sig) : 0);
  return { snr: -db(err), band: db(band), weighted: db(wsum), total: db(err) };
}

/* ------------------------------------------------------------------------------------------------------- .jwt --- */
/* the record (design.md §4.5): file = flash = protocol payload.
 *   0 'JWT1' | 4 version, frames, log2len (7), bits (8|16) | 8 flags, enc, rsv[2] | 12 name[12] | 24 crc32 (bytes 32..end)
 *   28 data bytes | 32 int8 dw[4][33] | 164 u8 gain[64] (255 = none) | 228 rsv[28] | 256 frames */
export function cleanName(s) {
  return String(s || "").toUpperCase().replace(/[^\x20-\x7E]/g, "").slice(0, NAME_LEN);
}
export function makeJwt({ name, frames: nf = NF, bits = 8, enc = ENC_LINEAR, flags = 0, codes, gains = null, dw }) {
  if (!(nf >= 1 && nf <= 64)) throw new Error("frames 1..64");
  const dataBytes = nf * N * (bits >> 3), b = new Uint8Array(JWT_HDR + dataBytes), dv = new DataView(b.buffer);
  b.set([0x4a, 0x57, 0x54, 0x31], 0);
  b[4] = JWT_VERSION; b[5] = nf; b[6] = 7; b[7] = bits; b[8] = flags & 0xff; b[9] = enc;
  const nm = cleanName(name).padEnd(NAME_LEN, " ");
  for (let i = 0; i < NAME_LEN; i++) b[12 + i] = nm.charCodeAt(i);
  dv.setUint32(28, dataBytes, true);
  if (dw) b.set(new Uint8Array(dw.buffer, dw.byteOffset, 132), 32);
  b.fill(255, 164, 228);
  if (gains && bits === 8) b.set(gains.subarray(0, nf), 164);
  if (bits === 8) b.set(new Uint8Array(codes.buffer, codes.byteOffset, dataBytes), JWT_HDR);
  else for (let i = 0; i < nf * N; i++) dv.setInt16(JWT_HDR + 2 * i, codes[i], true);
  dv.setUint32(24, crc32(b, 32), true);
  return b;
}
export function parseJwt(buf) {
  const b = buf instanceof Uint8Array ? buf : new Uint8Array(buf);
  if (b.length < JWT_HDR || b[0] !== 0x4a || b[1] !== 0x57 || b[2] !== 0x54 || b[3] !== 0x31) throw new Error("not a .jwt file");
  const dv = new DataView(b.buffer, b.byteOffset, b.byteLength);
  const version = b[4], nf = b[5], log2 = b[6], bits = b[7], flags = b[8], enc = b[9];
  if (version !== JWT_VERSION) throw new Error(`.jwt version ${version} is not known`);
  if (!(nf >= 1 && nf <= 64) || log2 !== 7 || (bits !== 8 && bits !== 16) || enc > ENC_MULAW) throw new Error(".jwt header out of range");
  const dataBytes = dv.getUint32(28, true);
  if (dataBytes !== nf * N * (bits >> 3) || b.length < JWT_HDR + dataBytes) throw new Error(".jwt size mismatch");
  if (crc32(b, 32, JWT_HDR + dataBytes) !== dv.getUint32(24, true)) throw new Error(".jwt CRC mismatch");
  const name = String.fromCharCode(...b.subarray(12, 24)).replace(/\s+$/, "");
  const dw = new Int8Array(b.buffer.slice(b.byteOffset + 32, b.byteOffset + 164));
  const gains = (flags & FL_GAIN) ? Uint8Array.from(b.subarray(164, 164 + nf)) : new Uint8Array(nf).fill(255);
  let codes;
  if (bits === 8) codes = new Int8Array(b.buffer.slice(b.byteOffset + JWT_HDR, b.byteOffset + JWT_HDR + dataBytes));
  else { codes = new Int16Array(nf * N); for (let i = 0; i < nf * N; i++) codes[i] = dv.getInt16(JWT_HDR + 2 * i, true); }
  return { name, frames: nf, bits, flags, enc, gains, dw, codes, crc: dv.getUint32(24, true) };
}

/* -------------------------------------------------------------------------------- Serum / single-cycle import --- */
/* a parsed WAV -> { kind: "serum"|"single", frames: [N-point Float64Array] } or null (plain audio) */
export function tableFromWav(w, fileName = "") {
  const x = w.data;
  let L = w.clm || ((/wavetable|\bwt\b|serum/i.test(fileName) && x.length % 2048 === 0 && x.length >= 2048) ? 2048 : 0);
  if (L && x.length >= L && x.length % L === 0) {
    const count = x.length / L, step = count > 256 ? Math.ceil(count / 256) : 1, list = [];
    for (let k = 0; k < count; k += step) list.push(arrayHarmonics(x.subarray(k * L, (k + 1) * L)));
    return { kind: "serum", count, frameLen: L, frames: spreadFrames(list) };
  }
  if (w.loop && w.loop.end > w.loop.start && w.loop.end - w.loop.start + 1 <= 4096 && w.loop.end < x.length)
    return { kind: "single", count: 1, frameLen: w.loop.end - w.loop.start + 1, frames: spreadFrames([arrayHarmonics(x.subarray(w.loop.start, w.loop.end + 1))]) };
  if (x.length >= 8 && x.length <= 4096)
    return { kind: "single", count: 1, frameLen: x.length, frames: spreadFrames([arrayHarmonics(x)]) };
  return null;
}
/* int16 frames -> a Serum WAV: 2048-sample frames (band-limited up from 128), 32-bit float, the clm chunk */
export function serumWav(decoded, nf = decoded.length / N) {
  const L = 2048, out = new Float32Array(nf * L);
  for (let f = 0; f < nf; f++) {
    const fr = Float64Array.from(decoded.subarray(f * N, (f + 1) * N), (v) => v / 32768);
    const p = synth(frameHarmonics(fr), L);
    out.set(p, f * L);
  }
  return makeWav(out, 44100, { bits: 32, clm: L });
}

/* ---------------------------------------------------------------------------- the device's frame reader, in JS --- */
/* (phase 3's wf_build user step, design.md §4.6) one RAM frame at POS pq (Q8, 0 .. 127 << 8) from a stored table
 * (decoded int16, nf frames): the two stored frames round it, linearly, Q12 */
export function userFrame(dec, nf, pq, out = new Int16Array(N)) {
  let s = Math.floor(clamp(pq, 0, 127 << 8) * (nf - 1) * 16 / 127);
  s = clamp(s, 0, (nf - 1) << 12);
  const i = s >> 12, fr = s & 4095, a = i * N, b = Math.min(i + 1, nf - 1) * N;
  for (let k = 0; k < N; k++) out[k] = dec[a + k] + (((dec[b + k] - dec[a + k]) * fr) >> 12);
  return out;
}
/* wave_block's grid for a user table (not linear in A: eight across the span POS moves, or one at rest):
 * { na, g0, gs, rq } as wf_t's */
export function userGrid(base, lo, hi) {
  let na, g0 = 0, gs = 0;
  if (hi > lo) { na = 8; gs = Math.trunc((hi - lo) / (na - 2)) + 1; g0 = base - Math.trunc((base - lo + gs - 1) / gs) * gs; }
  else { na = 1; g0 = base; }
  return { na, g0, gs, rq: gs ? Math.trunc(4096 * 65536 / gs) : 0 };
}
/* the 8 RAM frames (comb_buf's 1024 points) a grid draws from the stored table */
export function buildGrid(dec, nf, grid) {
  const F = new Int16Array(8 * N), tmp = new Int16Array(N);
  for (let k = 0; k < grid.na; k++) F.set(userFrame(dec, nf, grid.g0 + k * grid.gs, tmp), k * N);
  return F;
}
/* eng_wave.c wf_map: POS (Q16) -> the grid's frame (Q12) */
export function wfMap(grid, q) {
  if (!grid.gs) return 0;
  const v = Math.floor(((q >> 8) - grid.g0) * grid.rq / 65536);
  return v < 0 ? 0 : v > (grid.na - 1) << 12 ? (grid.na - 1) << 12 : v;
}
/* eng_wave.c wf_mix: two frames blended once */
export function wfMix(F, fi, d = new Int16Array(128)) {
  const r = ((fi >>> 12) & 7) * 128, q = (((fi >>> 12) + 1) & 7) * 128;
  for (let i = 0; i < 128; i++) d[i] = (F[r + i] + (((F[q + i] - F[r + i]) * (fi & 4095)) >> 12)) << 16 >> 16;
  return d;
}
/* eng_wave.c wf_read: frames F (8 x 128 int16) read at phases W (u32, a cycle 65536), the frame fi (Q12) dfi further a
 * sample (stp: the nearest frame) -> y (Int32Array: 2 x the point, as the C's uint32 read signed). Self-contained:
 * the preview's AudioWorklet takes it by its source */
export function wfRead(F, W, n, fi, dfi, stp, y) {
  let i;
  if (stp) fi += 2048;
  if (!dfi && (stp || !(fi & 4095))) {
    const r = ((((stp || !(fi & 4095)) ? fi : fi & ~4095) >>> 12) & 7) * 128;
    for (i = 0; i < n; i++) {
      const w = W[i] & 0xffff, j = w >>> 9, a = F[r + j];
      y[i] = (a + (((F[r + ((j + 1) & 127)] - a) * (w & 511)) >> 9)) * 2;
    }
    return;
  }
  if (!stp && (fi >> 12) === ((fi + dfi * (n - 1)) >> 12)) {
    const r = ((fi >>> 12) & 7) * 128, q = (((fi >>> 12) + 1) & 7) * 128;
    for (i = 0; i < n; i++, fi += dfi) {
      const w = W[i] & 0xffff, j = w >>> 9, j1 = (j + 1) & 127, x = w & 511;
      const a = F[r + j] + (((F[r + j1] - F[r + j]) * x) >> 9), c = F[q + j] + (((F[q + j1] - F[q + j]) * x) >> 9);
      y[i] = (a + (((c - a) * (fi & 4095)) >> 12)) * 2;
    }
    return;
  }
  for (i = 0; i < n; i++, fi += dfi) {
    const w = W[i] & 0xffff, j = w >>> 9, j1 = (j + 1) & 127, b = stp ? 0 : fi & 4095;
    const r = ((fi >>> 12) & 7) * 128, x = w & 511;
    let a = F[r + j] + (((F[r + j1] - F[r + j]) * x) >> 9);
    if (b) {
      const q = (((fi >>> 12) + 1) & 7) * 128, c = F[q + j] + (((F[q + j1] - F[q + j]) * x) >> 9);
      a += ((c - a) * b) >> 12;
    }
    y[i] = a * 2;
  }
}
/* wave_render_x's frame ramp for one block: POS from the last sample's p0 to p1 (Q8) -> { fa, dfa } */
export function blockRamp(grid, p0, p1, n) {
  const d = Math.trunc(((p1 - p0) * 256) / n), q0 = p0 * 256 + d, q1 = p1 * 256, k = n > 1 ? n - 1 : 1;
  const fa = wfMap(grid, q0);
  return { fa, dfa: Math.trunc((wfMap(grid, q1) - fa) / k) };
}
