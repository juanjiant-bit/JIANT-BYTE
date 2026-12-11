// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
// Portions Copyright (C) 2026 Juan Ignacio Antonucci (Juan Jiant)
// The browser build (build/emu/felucca.wasm, web/emu/felucca_web.c) in Node, as the worklet runs it. After X0X's
// tests/host/emu_test.mjs (charlesvestal/fm1-x0x, GPL-3.0).
//   node web/emu/emu_test.mjs build/emu/felucca.wasm [NATIVE.f32]
// Checks: it boots (splash, then HOME on the screen, the HOME LED; the power-on LED sweep under the splash, over by
// 1 s), a held key sounds and lights its LED, PLAY
// starts the sequencer (PLAY's green LED), a user preset saved from the panel (SAVE, OCT+, OCT+) reaches the flash,
// and the flash sectors kept as the page keeps them bring it back in a fresh instance; the same gestures twice
// give the same audio (deterministic), with NATIVE.f32 (web/emu/native_check.c) the native build's, bit for bit.
// (v1.3b7) EXT: AUDIO IN through the worklet's input and the test signal, SWARM with the simulated swarm.
// Then the cost: 1 s of a heavy song (WAVE, FLOAT, BYTE chords, DRUM) against real time (BENCH_MAX, default 0.5:
// fails above half of real time on this machine).
import fs from "fs";
import { storeSectors, restoreSectors } from "./worklet.js";

const wasmPath = process.argv[2] || "build/emu/felucca.wasm", nativePath = process.argv[3];
const bytes = fs.readFileSync(wasmPath);
const B = { FX: 0, SCL: 1, ENV: 2, LFO: 3, EDIT: 4, GLO: 5, HOME: 6, SAVE: 7, ARP: 8, SEQ: 9, PLAY: 10, REC: 11, OCTDN: 12, OCTUP: 13 };
const EN = { SELECT: 0, ALGO: 1, PRESETS: 2, K1: 3, K2: 4, K3: 5, K4: 6 };
let fails = 0;
const check = (what, ok) => { console.log(`emu: ${what.padEnd(76)} ${ok ? "ok" : "FAIL"}`); if (!ok) fails++; };

async function device(saved) {
  const { instance } = await WebAssembly.instantiate(bytes, {});
  const ex = instance.exports, mem = ex.memory;
  ex._initialize();
  ex.web_nor_erase();
  if (saved) restoreSectors(new Uint8Array(mem.buffer, ex.web_nor(), ex.web_nor_size()), saved);
  ex.web_boot();
  const d = { ex, mem, peak: 0, sig: 0, rec: false, frames: 0, kept: [] };
  d.render = (ms) => {
    const n = Math.round(ms * 44.1);
    for (let k = 0; k < n; k += 128) {
      const m = Math.min(128, n - k);
      ex.web_render(m);
      const l = new Float32Array(mem.buffer, ex.web_out_l(), m), r = new Float32Array(mem.buffer, ex.web_out_r(), m);
      for (let i = 0; i < m; i++) {
        d.peak = Math.max(d.peak, Math.abs(l[i]), Math.abs(r[i]));
        if (d.rec) {
          d.sig = (d.sig * 31 + Math.round(l[i] * 32768) + 7 * Math.round(r[i] * 32768)) % 1000000007;
          d.kept.push(l[i], r[i]);
        }
      }
      d.frames += m;
    }
  };
  d.tap = (b) => { ex.web_buttons(1 << b); d.render(60); ex.web_buttons(0); d.render(60); };
  d.turn = (role, n) => { for (let i = 0; i < Math.abs(n); i++) { ex.web_enc(role, Math.sign(n)); d.render(40); } };
  Object.defineProperty(d, "samples", { get: () => new Float32Array(d.kept) });
  d.screen = () => new Uint16Array(mem.buffer, ex.web_screen(), 240 * 240).slice();
  return d;
}
const colours = (fb) => new Set(fb).size;

// ---- boot, keys, screen, LEDs
const a = await device(null);
a.render(200);
const splash = colours(a.screen());
{ // the power-on LED sweep (hal/fm1_led_anim.h) under the splash: at 200 ms its head on the middle of the keyboard, the
  // keys it passed glowing (DIM HI), the ones ahead dark, the buttons not yet; the UI's LEDs untouched until it ends
  const p = a.ex.web_anim_levels(), lv = p ? Array.from(new Uint8Array(a.mem.buffer, p, 41)) : [];
  const keys = lv.slice(14), head = keys.indexOf(Math.max(...keys.map((q) => q & 127)) | 128);
  check(`power-on LED sweep: at 200 ms the head on key ${head}, glow behind, dark ahead, buttons dark`,
        lv.length === 41 && head >= 8 && head <= 18 && keys.slice(0, head - 6).every((q) => q === 128) &&
        keys.slice(head + 3).every((q) => q === 0) && lv.slice(0, 14).every((q) => q === 0) &&
        a.ex.web_lit_keys() === 0 && a.ex.web_lit_buttons() === 0);
}
a.render(800);
check("  over by 1 s (~0.70 s)", a.ex.web_anim_levels() === 0);
a.render(2400);                                               // (JIANT 0.5: the signature written, then held: ~2.8 s)
const home = a.screen();
check(`boots: the splash, then HOME (${colours(home)} colours), the HOME LED lit`,
      splash > 1 && colours(home) > 4 && (a.ex.web_lit_buttons() >> B.HOME & 1) === 1);
check("silent at rest", a.peak === 0);
// (JIANT BYTE) part 1 is FORM in SONG (it plays with the transport, not the keys): HOME's TRACKS page (SELECT 2)
// and its KNOB 1 two tracks on select part 3 (WAVE) for the keys
a.turn(EN.SELECT, 2);
a.render(100);
a.turn(EN.K1, 2);
a.render(200);
a.peak = 0;
a.ex.web_keys(1 << 7);                                        // C4
a.render(300);
const keyLit = (a.ex.web_lit_keys() >> 7) & 1;
a.ex.web_keys(0);
a.render(400);
check(`a key sounds (peak ${a.peak.toFixed(3)}) and lights its LED`, a.peak > 0.01 && keyLit === 1);
a.render(1500);
a.peak = 0;
a.ex.web_midi(0x92, 64, 100);                                  // Web MIDI: E4 on channel 3 (part 3, WAVE)
a.render(300);
a.ex.web_midi(0x82, 64, 0);
a.render(300);
check(`a MIDI note in (USB-MIDI's queue) sounds (peak ${a.peak.toFixed(3)})`, a.peak > 0.01);
const draws = a.ex.web_screen_draws();
a.turn(EN.K1, 3);
check("KNOB 1 redraws the screen", a.ex.web_screen_draws() > draws);
a.tap(B.PLAY);
a.render(1000);
check("PLAY: the sequencer runs, PLAY's green LED", a.ex.web_playing() === 1 && (a.ex.web_lit_buttons() >> 14 & 1) === 1);
a.tap(B.PLAY);
a.render(300);
check("PLAY again stops it", a.ex.web_playing() === 0);
a.ex.web_buttons(1 << B.FX);                                  // #119: FX held, its map: the effects breathe
a.render(800);
const brK = a.ex.web_breath_keys(), brB = a.ex.web_breath_buttons(), litK = a.ex.web_lit_keys();
a.ex.web_buttons(0);
a.render(300);
const lockedK = a.ex.web_breath_keys();                      // (0.6.44: held open, nothing played, let go: locked open)
a.tap(B.FX);                                                 // .. FX again: unlocked
a.render(300);
check("FX held: its button and the effects' keys breathe, none lit; let go: locked open; FX again: nothing",
      lockedK !== 0 &&
      (brB >> B.FX & 1) === 1 && brK !== 0 && (brK & litK) === 0 && litK === 0 &&
      a.ex.web_breath_keys() === 0 && a.ex.web_breath_buttons() === 0);
{ // the page's breathing peaks against the firmware's (hal/fm1_input.h FM1_LED_BREATH_PK / _LO, /256 of lit): the
  // colour at 50 % between the dark and the lit one by the LED's share, gamma-encoded (sRGB), within 0.06
  const html = fs.readFileSync(new URL("./index.html", import.meta.url), "utf8");
  const hal = fs.readFileSync(new URL("../../firmware/hal/fm1_input.h", import.meta.url), "utf8");
  const pk = (n) => +hal.match(new RegExp(`#define ${n} (\\d+)u`))[1] / 256;
  const srgb = (x) => x <= 0.0031308 ? 12.92 * x : 1.055 * x ** (1 / 2.4) - 0.055;
  const red = (c) => parseInt(c.slice(1, 3), 16);
  const share = (name, lit) => {                        // (the red channel: the peak's share of dark .. lit)
    const m = html.match(new RegExp(`@keyframes ${name} \\{ 0%, 100% \\{ fill: (#[0-9a-f]{6}); \\} 50% \\{ fill: (#[0-9a-f]{6})`));
    return (red(m[2]) - red(m[1])) / (lit - red(m[1]));
  };
  const hi = srgb(pk("FM1_LED_BREATH_PK")), lo = srgb(pk("FM1_LED_BREATH_PK_LO")), litBtn = 0xff, litSlit = 0xec;
  const got = [share("breath-btn", litBtn), share("breath-slit", litSlit), share("breath-btn-lo", litBtn), share("breath-slit-lo", litSlit)];
  check(`the page's breath peaks ${got.map((x) => x.toFixed(2)).join(" ")} ~ ${hi.toFixed(2)} (HI) ${lo.toFixed(2)} (LO)`,
        Math.abs(got[0] - hi) <= 0.06 && Math.abs(got[1] - hi) <= 0.06 && Math.abs(got[2] - lo) <= 0.06 &&
        Math.abs(got[3] - lo) <= 0.06);
}

// ---- a user preset saved from the panel, kept across a fresh instance
const w0 = a.ex.web_flash_writes_count();
// SAVE first opens PROJECTS, then PART SLOTS, then USER. Return HOME so
// SAVE arms the remembered USER page, as on the current hardware firmware.
a.tap(B.SAVE);
a.tap(B.SAVE);
a.tap(B.SAVE);
a.tap(B.HOME);
a.tap(B.SAVE);
a.tap(B.OCTUP);
a.tap(B.OCTUP);
a.render(200);
const saved = storeSectors(new Uint8Array(a.mem.buffer, a.ex.web_nor(), a.ex.web_nor_size()));
check(`SAVE USER, OCT+, OCT+: user preset 1 written (${Object.keys(saved).length} sectors kept)`,
      a.ex.web_test_user_preset(0) === 1 && a.ex.web_flash_writes_count() > w0 && Object.keys(saved).length > 0);
const kept = JSON.parse(JSON.stringify(Object.fromEntries(     // as the page keeps them (base64 in localStorage)
  Object.entries(saved).map(([k, v]) => [k, Buffer.from(v).toString("base64")]))));
const b = await device(Object.fromEntries(Object.entries(kept).map(([k, v]) => [k, new Uint8Array(Buffer.from(v, "base64"))])));
b.render(600);
const c = await device(null);
c.render(600);
check("a fresh instance with the kept sectors has it; one without does not",
      b.ex.web_test_user_preset(0) === 1 && c.ex.web_test_user_preset(0) === 0);

{ // (eqfix) FX > EQ, its last page: the four bands' curve (ui_tech.c tech_eq) drawn, and drawn again as a band is
  // turned in silence (graph_signature: eq_v is outside song.g; the curve stayed flat until the page was left)
  const d = await device(null);
  d.render(2900);
  d.tap(B.FX);
  d.turn(EN.SELECT, 24);                                     // (the last page: EQ; SELECT stops there)
  d.render(400);
  const curve = (x) => {                                     // column x: the curve's row (its topmost bright pixel, 62..171;
    const fb = d.screen();                                   // the drift's dim dots and the knobs' marks not counted)
    for (let y = 62; y <= 171; y++) {                       // (v1.9.0 at rest: the panel 50 .. 171 (ui.c PZ_GY), its page dots above 62)
      const v = fb[y * 240 + x], w = (v & 255) << 8 | v >> 8;
      if (Math.max((w >> 11 & 31) * 8, (w >> 5 & 63) * 4, (w & 31) * 8) >= 200) return y;
    }
    return -1;
  };
  const at = () => [curve(20), curve(200)];                  // (LOW's shelf, HIGH's)
  const pcurve = (x) => {                                    // (v1.9.0) a knob turned: the poster, the panel halved at
    const fb = d.screen(), px = 64 + Math.floor(x * 176 / 240);   // x 64 .. 239, rows 0 .. 60 (ui_poster.c pz_send)
    for (let y = 0; y <= 60; y++) {
      const v = fb[y * 240 + px], w = (v & 255) << 8 | v >> 8;
      if (Math.max((w >> 11 & 31) * 8, (w >> 5 & 63) * 4, (w & 31) * 8) >= 200) return y;
    }
    return -1;
  };
  const pat = () => [pcurve(20), pcurve(200)];
  const flat = at();
  d.turn(EN.K1, 5);                                          // LOW +5 dB, nothing sounding: the poster
  d.render(400);
  const half = pat();
  d.turn(EN.K1, 5);                                          // +10: the poster up all along, its visual drawn again
  d.render(400);
  const turned = pat(), peak = d.peak;
  d.render(3400);                                            // (the poster over: the page at rest, the curve full size)
  const rest = at();
  d.turn(EN.SELECT, -1); d.render(300); d.turn(EN.SELECT, 1); d.render(400);
  d.turn(EN.K1, 1); d.render(200); d.turn(EN.K1, -1); d.render(400);
  const fresh = pat();                                       // (the page drawn anew, the poster again: as it should be)
  check(`FX > EQ: the curve (rows ${flat}), LOW +5, +10 in silence lift its left (poster ${half}, ${turned}; at rest ` +
        `${rest}) as a fresh page (${fresh})`,
        peak === 0 && flat[0] > 0 && flat[0] === flat[1] && half[0] > 0 && half[0] < half[1] &&
        turned[0] < half[0] && turned[1] === half[1] && turned[0] === fresh[0] && turned[1] === fresh[1] &&
        rest[0] < rest[1] - 20 && rest[1] === flat[1]);
}

// ---- deterministic: the same gestures, the same samples
async function song() {
  const d = await device(null);
  d.render(2900);                                   // (past the splash: ~2.8 s)
  d.ex.web_test_heavy();
  d.tap(B.PLAY);
  d.rec = true;
  d.render(2000);
  return d;
}
const s1 = await song(), s2 = await song();
check(`the heavy song plays (peak ${s1.peak.toFixed(3)}), twice the same samples`, s1.peak > 0.05 && s1.sig === s2.sig);
if (nativePath) {                                             // web/emu/native_check.c: the same song, built with cc
  const nat = new Float32Array(new Uint8Array(fs.readFileSync(nativePath)).buffer);
  const web = s1.samples;
  let diff = nat.length === web.length ? 0 : Infinity;
  for (let i = 0; i < web.length && diff === 0; i++) if (nat[i] !== web[i]) diff = i + 1;
  check(`the same song from the native build (cc): ${web.length / 2} frames, ${diff === 0 ? "bit for bit" : "differs at " + diff}`, diff === 0);
}

// ---- the cost: 1 s of the heavy song against real time (the best of 3, after 2 s to settle)
let best = Infinity;
s1.rec = false;
for (let i = 0; i < 3; i++) {
  const t0 = performance.now();
  s1.render(1000);
  best = Math.min(best, performance.now() - t0);
}
const ratio = best / 1000, max = +(process.env.BENCH_MAX || 0.5);
check(`1 s of the heavy song (WAVE FLOAT BYTE chords + FLOAT KIT) in ${best.toFixed(1)} ms: ${(ratio * 100).toFixed(1)} % of real time`, ratio < max);
/* ---- (v1.2 studiofix) JIANT Studio's recorder, RECORD > "JIANT emulator · stems (8 channels)": index.html's jiantEmu.tap
   asks the worklet for { type: "tap", on } and gets "tap-chunk"s { at, planes: T1..T6, FX L, FX R, midi }. JIANT FM's
   published emulator has neither (its page has no tap, its worklet ignores the message), so Studio records nothing
   there ("The published emulator does not give stems"). This page keeps the contract: the worklet run as the browser
   runs it (its processor, the port mocked), a piece played, the chunks' parts sounding and summing to what is heard */
{
  const page = fs.readFileSync(new URL("./index.html", import.meta.url), "utf8");
  check("the page: jiantEmu.tap asks the worklet ({ type: \"tap\" }) and hands its \"tap-chunk\"s on",
        /tap: \(f\) =>/.test(page) && /postMessage\(\{ type: "tap", on: true \}\)/.test(page) && /m\.type === "tap-chunk"\) tapListeners\.forEach/.test(page));
  let Proc = null;
  const posted = [];
  globalThis.currentTime = 0;
  globalThis.AudioWorkletProcessor = class { constructor() { this.port = { postMessage: (m) => posted.push(m), onmessage: null }; } };
  globalThis.registerProcessor = (name, c) => { if (name === "felucca") Proc = c; };
  await import("./worklet.js?studio-tap");
  const w = new Proc();
  await w.onMessage({ type: "load", wasm: bytes, sectors: {}, master: 1023 });
  const ex = w.ex;
  ex.web_test_alien(); for (let k = 0; k < 40; k++) w.process([], [[new Float32Array(128), new Float32Array(128)]]);
  ex.web_alien_write(0, 1, 5);                           // (v1.4.2) ALIEN WRITE, a LOOP, then PLAY
  const out = [[new Float32Array(128), new Float32Array(128)]];
  for (let k = 0; k < 40; k++) w.process([], out);
  ex.web_play(1);
  await w.onMessage({ type: "tap", on: true });
  const mixL = [];
  for (let k = 0; k < 44100 * 2 / 128; k++) { w.process([], out); mixL.push(...out[0][0]); }
  await w.onMessage({ type: "tap", on: false });
  const ack = posted.find((m) => m.type === "tap"), chunks = posted.filter((m) => m.type === "tap-chunk");
  const n = chunks.reduce((s, c) => s + c.planes[0].length, 0);
  const pk = (a) => a.reduce((m, v) => Math.max(m, Math.abs(v)), 0);
  const live = Array.from({ length: 8 }, (_, c) => Math.max(...chunks.map((ch) => pk(ch.planes[c]))));
  check(`the worklet's tap: on (stems ${ack && ack.stems}), ${chunks.length} chunks of 8 planes, ${n} samples in order`,
        ack && ack.on && ack.stems && chunks.length >= 15 && chunks.every((c, i) => c.planes.length === 8 && (!i || c.at === chunks[i - 1].at + chunks[i - 1].planes[0].length)));
  check(`.. the parts sound (T1..T6 peaks ${live.slice(0, 6).map((v) => v.toFixed(2)).join(" ")}) while the piece plays`,
        live.slice(0, 6).filter((v) => v > 0.01).length >= 2 && pk(mixL) > 0.01);
}
/* ---- (v1.3b7) EXT through the worklet as the page runs it: AUDIO IN from the page's input (the node's input: a microphone
   or line in, extInSet), the firmware's test signal, nothing without one; SWARM with the simulated swarm (bt_sim.h) */
{
  let Proc = null;
  globalThis.currentTime = 0;
  globalThis.AudioWorkletProcessor = class { constructor() { this.port = { postMessage: () => {}, onmessage: null }; } };
  globalThis.registerProcessor = (name, c) => { if (name === "felucca") Proc = c; };
  await import("./worklet.js?ext");
  const w = new Proc();
  await w.onMessage({ type: "load", wasm: bytes, sectors: {}, master: 1023 });
  const ex = w.ex, out = [[new Float32Array(128), new Float32Array(128)]];
  const sine = (f, k) => Float32Array.from({ length: 128 }, (_, i) => 0.25 * Math.sin(2 * Math.PI * f * (k * 128 + i) / 44100));
  const run = (quanta, feed) => {
    let pk = 0;
    for (let k = 0; k < quanta; k++) {
      w.process(feed ? [[sine(440, k), sine(660, k)]] : [], out);
      for (const v of out[0][0]) pk = Math.max(pk, Math.abs(v));
    }
    return pk;
  };
  run(1100);                                             // (past the splash: ~3.2 s)
  ex.web_test_ext(0);                                    // IN 1, THRU
  await w.onMessage({ type: "audio-in", mode: 0 });
  const off = run(200, true);
  await w.onMessage({ type: "audio-in", mode: 1 });
  run(20, true);
  const page = run(300, true);
  await w.onMessage({ type: "audio-in", mode: 2 });
  const test = run(300);
  await w.onMessage({ type: "audio-in", mode: 0 });
  check(`EXT IN 1: the page's input (peak ${page.toFixed(3)}), the test signal (${test.toFixed(3)}), none off (${off.toFixed(4)})`,
        page > 0.02 && test > 0.02 && off < 0.001);
  ex.web_test_ext(9);                                    // SWARM
  await w.onMessage({ type: "bt-sim", on: true, seed: 1, hand: -1 });
  const sw = run(1200), nd = ex.web_swarm_devices();
  check(`EXT SWARM with the simulated swarm: ${nd} devices heard, it plays (peak ${sw.toFixed(3)})`, nd >= 2 && sw > 0.02);
  await w.onMessage({ type: "bt-sim", on: false, seed: 1 });
}
{ // (v14h) DRUM-W's EDIT: every one of its pages reachable by SELECT, in order, and SEND editable (a guard for the 11)
  const d = await device(null);
  d.render(3000);
  const where = () => { const u = new Uint8Array(d.mem.buffer, d.ex.web_ui_page(), 64); let s = ""; for (const c of u) { if (!c) break; s += String.fromCharCode(c); } return s.split("|"); };
  d.turn(EN.SELECT, 2); d.render(100); d.turn(EN.K1, 1); d.render(200);      // HOME > TRACKS: part 2, DRUM-W
  d.tap(B.EDIT); d.render(200);
  const want = ["PLAY", "WAVE", "SHAPE", "MOVE", "BODY", "NOISE", "COLOR", "MIX", "SEND", "SNARE", "KICK", "CURVE"], seen = [];
  for (let i = 0; i < want.length + 2; i++) { const t = where()[0]; if (seen[seen.length - 1] !== t) seen.push(t); d.turn(EN.SELECT, 1); }
  check(`DRUM-W EDIT: every page by SELECT (${seen.join(" ")})`, where()[3] === "10" && seen.join(" ") === want.join(" "));
  d.turn(EN.SELECT, -3); d.render(100);
  const snd = () => Array.from(new Uint8Array(d.mem.buffer, d.ex.web_dx_snd(), 8)).join(",");
  const s0 = snd(); d.turn(EN.K2, 2); d.turn(EN.K3, 10); d.render(200);
  check(`DRUM-W EDIT > SEND: BUS and AMOUNT edit the pad's send (${s0} -> ${snd()})`, where()[0] === "SEND" && snd() !== s0);
  d.turn(EN.SELECT, 3); d.render(100);
  const crv = () => Array.from(new Uint8Array(d.mem.buffer, d.ex.web_dw_crv(), 4)).join(",");
  const c0 = crv(); d.turn(EN.K1, 5); d.render(200);
  check(`DRUM-W EDIT > CURVE: SWEEP edits (${c0} -> ${crv()})`, where()[0] === "CURVE" && crv() !== c0);
}
console.log(fails ? `emu: ${fails} FAILED` : "emu: all ok");
process.exit(fails ? 1 : 0);
