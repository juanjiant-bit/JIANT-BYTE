// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Juan Ignacio Antonucci (Juan Jiant)
// (func panel) FUNC · compose music from equations: the emulator page's formula panel, in the screen's look, for a phone
// as much as for a computer.
//   PARTS      the six parts, the ones that play a formula lit with their engine (FUNC; MATH BYTE / FLOAT, the bank's;
//              MATH USER, its own text; WAVE, its table's, read only); a tap reads one into the editor
//   the text   no autocorrect, no capitals, no suggestions (a phone's keyboard filled it with words); what a keyboard
//              still puts in (smart quotes, dashes, a no-break space) made ASCII before it goes (worklet.js asciiFormula);
//              checked as it is typed by the firmware's compiler (the error's place shown); a row of the symbols a phone
//              hides
//   PREVIEW    the formula heard alone, before it is applied, in a second emulator of its own (worklet.js "preview": a
//              func{} FREE, any other on a held C4), its own output and oscilloscope: what plays is not touched
//   APPLY      onto the emulator's part (a func{} to FUNC with its RUN, any other to MATH USER); SEND onto the same part
//              of a real BYTE over Web MIDI (formula-dev.js; the link shared with the project manager)
//   GENERATE   per engine: FUNC func-gen.js (styles) and the firmware's FORM recipes; BYTE / FLOAT the banks; MATH the
//              firmware's own generator (fvm_invent, CAOS bands); NEXT a new one, VARY the one there moved (FUNC:
//              func-gen.js funcVary; the others fvm_move), each checked by the compiler before it is shown
//   const f = mountFunc(detailsElement, env);  f.attach();   env: { ask(msg) -> reply, preview() -> { node, analyser } }
import { HUD_CSS, useCss, h, fitCanvas } from "./hud.js";
import { FUNC_STYLES, funcProgram, funcVary } from "./func-gen.js";

const CSS = `
.fu-parts { display:grid; grid-template-columns:repeat(3, minmax(0,1fr)); gap:6px; margin:6px 0 10px; }
.fu-parts button { text-align:left; padding:5px 7px; min-height:58px; min-width:0; }
.fu-parts b { font:16px/1.1 "DotGothic16", monospace; display:block; }
.fu-parts small { display:block; font-size:11px; color:var(--h-dim); white-space:nowrap; overflow:hidden; text-overflow:ellipsis; }
.fu-parts small.k { color:var(--h-acc); }
.fu-parts button.none { opacity:.45; }
.fu-code { width:100%; min-height:128px; resize:vertical; background:#000; color:#fff; border:1px solid var(--h-vio); border-radius:3px;
  padding:10px; font:15px/1.5 "IBM Plex Mono", ui-monospace, monospace; caret-color:var(--h-acc); -webkit-text-size-adjust:100%; }
.fu-meter { display:flex; justify-content:space-between; gap:8px; font-size:11px; color:var(--h-dim); margin-top:2px; }
.fu-err { font:12px/1.4 "IBM Plex Mono", monospace; color:var(--h-red); white-space:pre; overflow-x:auto; margin:2px 0 0; min-height:0; }
.fu-keys { display:grid; grid-template-columns:repeat(10, minmax(0,1fr)); gap:4px; margin:6px 0; }
.fu-keys button { min-height:38px; padding:0; font:15px "IBM Plex Mono", monospace; background:#15121f; border-color:#15121f; }
.fu-keys button.w2 { grid-column:span 2; font-size:13px; }
.fu-scope { width:100%; height:96px; display:block; background:#000; border:1px solid var(--h-line); border-radius:3px; }
.fu-h4 { margin:12px 0 4px; font:14px "DotGothic16", monospace; color:var(--h-acc); letter-spacing:.04em; }
.fu-gen { display:grid; grid-template-columns:minmax(0,1.2fr) minmax(0,1fr) minmax(0,1fr); gap:6px; margin:6px 0; }
.fu-status { font-size:12px; color:var(--h-dim); margin:6px 0 0; min-height:1.4em; }
.fu-status.bad { color:var(--h-red); }
.fu-status.good { color:var(--h-fg); }
`;
const KEYS = ["(", ")", "{", "}", ";", "*", "+", "-", "/", "%", "<", ">", "&", "|", "^", "=", '"', "[", "]", ".", "t", "w", "P", "A", "B", "C", "D", "sin(", "⌫"];
const GEN = ["FUNC", "BYTE", "FLOAT", "MATH"];
const BANDS = ["CALM", "MID", "WILD"];
const RUNS = [["0", "NOTE · a key"], ["1", "PLAY · the transport"], ["2", "FREE · always"]];

export function mountFunc(root, env) {
  useCss("hud-css", HUD_CSS); useCss("fu-css", CSS);
  for (const ev of ["keydown", "keyup"]) root.addEventListener(ev, (e) => e.stopPropagation());   // (the page's keys play the emulator)
  const midi = typeof navigator !== "undefined" && !!navigator.requestMIDIAccess;
  const S = { on: false, tracks: [], sel: 0, gen: "FUNC", style: { FUNC: "ANY", BYTE: "BANK", FLOAT: "BANK", MATH: "MID" }, seed: (Date.now() % 9973) + 1,
              forms: [], playing: false, prev: null, hw: null, busy: false, check: null, run: 0 };
  const body = h("div", { class: "hud" });
  const ta = h("textarea", { class: "fu-code", rows: "6", spellcheck: "false", autocomplete: "off", autocorrect: "off", autocapitalize: "off",
    inputmode: "text", enterkeyhint: "done", "data-gramm": "false", "aria-label": "Formula", placeholder: "func{return note(n,P%1,A)*.7;}   or   t*(t>>5|t>>8)" });
  const meter = h("div", { class: "fu-meter" }), err = h("pre", { class: "fu-err", role: "alert" });
  const scope = h("canvas", { class: "fu-scope", "aria-label": "Oscilloscope of the preview" });
  const status = h("p", { class: "fu-status", role: "status" });
  const parts = h("div", { class: "fu-parts", role: "group", "aria-label": "Parts" });
  const runSel = h("select", { "aria-label": "RUN (FUNC)" }, RUNS.map(([v, n]) => h("option", { value: v }, n)));
  const styleSel = h("select", { "aria-label": "Style" });
  const genSeg = h("div", { class: "hud-seg", role: "group", "aria-label": "Engine" });
  const btn = (label, fn, cls = "", act = "") => h("button", { type: "button", class: cls, "data-act": act, onclick: () => run(fn) }, label);
  const bPrev = btn("▶ PREVIEW", () => togglePreview(), "hot", "preview"), bApply = btn("APPLY", () => apply(), "vio", "apply");
  const bRead = btn("READ", () => read(), "", "read"), bSend = midi ? btn("SEND → BYTE", () => send(), "", "send") : null;
  const bNext = btn("NEXT", () => generate(false), "hot", "next"), bVary = btn("VARY", () => generate(true), "", "vary");

  body.append(
    h("div", { class: "hud-head" }, h("span", { class: "hud-lab" }, "PARTS"), h("span", { class: "hud-dim" }, "lit: the ones playing a formula · tap one to read it")),
    parts, ta, meter, err,
    h("div", { class: "fu-keys", "aria-label": "Symbols" }, KEYS.map((k) => h("button", { type: "button", class: k.length > 1 && k !== "⌫" ? "w2" : "", tabindex: "-1",
      onpointerdown: (e) => e.preventDefault(), onclick: () => insert(k) }, k))),
    scope,
    h("div", { class: "hud-g2" }, bPrev, bApply, bRead, h("label", { class: "hud-dim", style: "display:flex;flex-direction:column;gap:2px" }, "RUN (FUNC)", runSel)),
    bSend ? h("div", { class: "hud-g2" }, bSend, h("span", { class: "hud-dim", "data-hw": "" }, "a BYTE over USB: not connected")) : null,
    status,
    h("div", { class: "fu-h4" }, "GENERATE"), genSeg,
    h("div", { class: "fu-gen" }, styleSel, bNext, bVary),
    h("p", { class: "hud-dim" }, "func{ … } (up to 255 characters) plays as FUNC: P beats, n the note, w its phase, A–D the knobs, note() chord() kick() snare() hat(). Anything else (up to 63) plays as MATH: t the time, a bytebeat or, with decimals or sin(), a floatbeat. ",
      h("a", { href: "https://github.com/juanjiant-bit/JIANT-BYTE/blob/main/docs/funcbeat.md", target: "_blank", rel: "noopener" }, "The language")));
  root.append(body);

  // ------------------------------------------------------------------ drawing
  const T = () => S.tracks[S.sel] || { kind: 0, engineName: "", kindName: "", text: "", max: 255 };
  function drawParts() {
    parts.replaceChildren(...[0, 1, 2, 3, 4, 5].map((i) => {
      const t = S.tracks[i], f = t && t.kind;
      return h("button", { type: "button", class: f ? "f" : "none", "aria-pressed": String(S.sel === i), "data-track": i, onclick: () => run(() => pickPart(i)) },
        h("b", {}, `T${i + 1}`), h("small", { class: f ? "k" : "" }, t ? (f ? `${t.engineName} · ${t.kindName}${t.kind === 1 ? " · " + ["NOTE", "PLAY", "FREE"][t.run] : ""}` : t.engineName || "—") : "—"),
        h("small", {}, t ? (f ? t.text || "(its own formula)" : "no formula") : ""));
    }));
  }
  function drawMeter() {
    const s = ta.value, func = /^\s*func\s*\{/.test(s), max = func ? 255 : 63, c = S.check;
    const what = !s.trim() ? "" : func ? "FUNC program" : c && !c.rc ? (c.float ? "MATH · FIX floatbeat" : "MATH · INT bytebeat") : "MATH formula";
    meter.replaceChildren(h("span", {}, what), h("span", { class: s.length > max ? "hud-bad" : "" }, `${s.length} / ${max}`));
    if (c && c.rc && s.trim()) {
      const p = Math.max(0, Math.min(c.pos, c.text.length)), a = Math.max(0, p - 24);
      err.textContent = `${c.error}\n${c.text.slice(a, p + 24)}\n${" ".repeat(p - a)}^`;
    } else err.textContent = "";
    const t = T();
    bApply.textContent = `APPLY → T${S.sel + 1}`;
    bRead.textContent = `READ T${S.sel + 1}`;
    if (bSend) bSend.textContent = `SEND → BYTE T${S.sel + 1}`;
    runSel.disabled = !func;
    bPrev.textContent = S.playing ? "■ STOP" : "▶ PREVIEW";
    bPrev.setAttribute("aria-pressed", String(S.playing));
    for (const b of [bPrev, bApply, bRead, bNext, bVary]) b.disabled = !S.on || S.busy;
    if (bSend) bSend.disabled = !S.on || S.busy || !s.trim();
    void t;
  }
  function drawGen() {
    genSeg.replaceChildren(...GEN.map((g) => h("button", { type: "button", "aria-pressed": String(S.gen === g), "data-gen": g, onclick: () => { S.gen = g; drawGen(); } }, g)));
    const opts = S.gen === "FUNC" ? [...FUNC_STYLES.map((s) => [s, `style: ${s}`]), ...S.forms.map(([i, n]) => [`FORM${i}`, `recipe: ${n}`])]
      : S.gen === "MATH" ? BANDS.map((b) => [b, `chaos: ${b}`]) : [["BANK", "the bank"], ["VARY", "the bank, varied"]];
    styleSel.replaceChildren(...opts.map(([v, n]) => h("option", { value: v, selected: S.style[S.gen] === v }, n)));
    styleSel.onchange = () => { S.style[S.gen] = styleSel.value; };
  }
  const say = (m, kind = "") => { status.textContent = m; status.className = "fu-status " + kind; };
  function render() { drawParts(); drawMeter(); }

  // ------------------------------------------------------------------ the text
  function insert(k) {
    const s = ta.value, a = ta.selectionStart ?? s.length, b = ta.selectionEnd ?? s.length;
    if (k === "⌫") { const from = a === b ? Math.max(0, a - 1) : a; ta.value = s.slice(0, from) + s.slice(b); ta.setSelectionRange(from, from); }
    else { ta.value = s.slice(0, a) + k + s.slice(b); ta.setSelectionRange(a + k.length, a + k.length); }
    changed();
  }
  let checkT = 0;
  function changed() {
    drawMeter();
    clearTimeout(checkT);
    checkT = setTimeout(async () => {
      if (!S.on || !ta.value.trim()) { S.check = null; drawMeter(); return; }
      const text = ta.value;
      try { const c = await env.ask({ type: "formula-check", text }); if (ta.value === text) { S.check = { ...c, text: asciiText(text) }; drawMeter(); } } catch (_) {}
    }, 250);
  }
  ta.addEventListener("input", changed);
  /* (the same as worklet.js asciiFormula: what a keyboard puts in, made ASCII; the worklet does it again) */
  const asciiText = (s) => String(s || "").normalize("NFKC").replace(/[‘’‚‛′´`]/g, "'").replace(/[“”„‟″«»]/g, '"')
    .replace(/[‐-―−]/g, "-").replace(/…/g, "...").replace(/[×∗⋅]/g, "*").replace(/÷/g, "/")
    .replace(/[​-‍⁠﻿]/g, "").replace(/[\s  -   　]+/g, " ").trim();
  function showError(r) {
    S.check = { rc: 1, pos: r.pos, error: r.error, text: r.text || asciiText(ta.value) };
    if (r.text && r.text !== ta.value) ta.value = r.text;      // (what was compiled: its place is in this text)
    if (document.activeElement === ta && r.pos >= 0) ta.setSelectionRange(r.pos, Math.min(ta.value.length, r.pos + 1));
    drawMeter();
  }

  // ------------------------------------------------------------------ the emulator's parts
  async function list() {
    const r = await env.ask({ type: "formulas" });
    S.tracks = r.tracks || [];
    render();
  }
  async function pickPart(i) {
    S.sel = i;
    await read();
    const t = T();
    S.gen = t.kind === 1 ? "FUNC" : t.kind === 3 || (t.kind === 4 && t.float) ? "FLOAT" : t.kind === 2 ? "BYTE" : t.kind === 4 ? "MATH" : S.gen;
    drawGen();
  }
  async function read() {
    const r = await env.ask({ type: "func-get", track: S.sel });
    S.tracks[S.sel] = { ...S.tracks[S.sel], ...r, text: r.partText ?? r.text };
    const t = T();
    if (!t.kind) { say(`T${S.sel + 1} plays ${t.engineName || "no formula engine"}: no formula. APPLY makes it play the text here.`); render(); return; }
    ta.value = t.text; S.check = null;
    if (t.kind === 1) { runSel.value = String(Math.max(0, t.run)); S.run = Math.max(0, t.run); }
    say(t.kind === 5 ? `T${S.sel + 1}: WAVE's table formula (read only). APPLY makes T${S.sel + 1} play it as MATH.` :
        t.kind === 2 || t.kind === 3 ? `T${S.sel + 1}: MATH ${t.kindName}, bank formula ${t.bank + 1}. Edit it and APPLY: it becomes the part's own (USER).` :
        `T${S.sel + 1}: ${t.engineName} ${t.kindName} read.`);
    render(); changed();
  }
  async function apply() {
    const text = ta.value;
    if (!text.trim()) { say("Write or generate a formula first.", "bad"); return; }
    const r = await env.ask({ type: "formula-apply", track: S.sel, text, run: +runSel.value });
    if (r.error) { showError(r); say(`Not applied: ${r.error}. T${S.sel + 1} plays what it played.`, "bad"); return; }
    ta.value = r.text; S.check = null;
    S.tracks[S.sel] = { ...S.tracks[S.sel], ...r, text: r.partText ?? r.text };
    say(`Applied to T${S.sel + 1} (${r.engineName} ${r.kindName}${r.kind === 1 ? ", " + ["NOTE: play a key", "PLAY: press PLAY", "FREE: it plays"][r.run] : ": play a key"}). Save the project to keep it.`, "good");
    await list();
  }

  // ------------------------------------------------------------------ the preview (its own emulator, its own output)
  let raf = 0;
  async function togglePreview() {
    if (S.playing) { await stopPreview(); return; }
    const text = ta.value;
    if (!text.trim()) { say("Nothing to preview.", "bad"); return; }
    say("Preview: starting its own instance…");
    S.prev = S.prev || await env.preview();
    const r = await S.prev.ask({ type: "preview", text, note: 60 });
    if (r.error) { showError(r); say(`Preview: ${r.error}.`, "bad"); return; }
    S.playing = true; say(`Preview: ${/^\s*func/.test(r.text) ? "FUNC, FREE" : "MATH on a held C4"} — alone; what plays is not touched.`, "good");
    drawMeter(); scopeLoop();
  }
  async function stopPreview() {
    S.playing = false; drawMeter();
    if (S.prev) await S.prev.ask({ type: "preview", stop: true }).catch(() => {});
    say("Preview stopped.");
  }
  function scopeLoop() {
    cancelAnimationFrame(raf);
    const a = S.prev && S.prev.analyser, buf = a ? new Float32Array(a.fftSize) : null;
    const draw = () => {
      const x = fitCanvas(scope), w = scope.clientWidth, hh = scope.clientHeight;
      x.fillStyle = "#000"; x.fillRect(0, 0, w, hh);
      x.fillStyle = "#2a2438"; for (let i = 1; i < 4; i++) x.fillRect(0, Math.round(hh * i / 4), w, 1);
      if (a && S.playing) {
        a.getFloatTimeDomainData(buf);
        let z = 0; for (let i = 1; i < buf.length / 2; i++) if (buf[i - 1] < 0 && buf[i] >= 0) { z = i; break; }   // (a rising zero: steady)
        const n = Math.min(buf.length - z, 1024);
        x.strokeStyle = "#ffc21a"; x.lineWidth = 2; x.shadowColor = "#ffc21a"; x.shadowBlur = 6; x.beginPath();
        for (let i = 0; i < n; i++) { const px = i / (n - 1) * w, py = hh / 2 - Math.max(-1, Math.min(1, buf[z + i] * 2.2)) * (hh / 2 - 3); i ? x.lineTo(px, py) : x.moveTo(px, py); }
        x.stroke(); x.shadowBlur = 0;
        raf = requestAnimationFrame(draw);
      } else { x.fillStyle = "#8c84a6"; x.font = "12px 'IBM Plex Mono', monospace"; x.fillText("PREVIEW draws the formula here", 8, hh / 2 + 4); }
    };
    draw();
  }

  // ------------------------------------------------------------------ the generators
  async function checked(text) { const c = await env.ask({ type: "formula-check", text }); return c.rc ? null : text; }
  async function generate(vary) {
    const g = S.gen, st = S.style[g], cur = ta.value.trim();
    let text = null, label = "";
    for (let k = 0; k < 8 && !text; k++) {
      const seed = ++S.seed;
      if (g === "FUNC") {
        if (vary && /^func\s*\{/.test(cur)) { text = await checked(funcVary(cur, seed, 0.35)); label = "varied"; }
        else if (st.startsWith("FORM")) {
          const r = await env.ask({ type: "formula-gen", engine: "form", index: +st.slice(4) });
          text = vary || k ? await checked(funcVary(r.text, seed, 0.25)) : r.text; label = `recipe ${r.name}${vary || k ? ", varied" : ""}`;
        } else { text = await checked(funcProgram(seed, st)); label = `style ${st}, seed ${seed}`; }
      } else if (vary && cur && !/^func/.test(cur)) {
        const r = await env.ask({ type: "formula-gen", engine: "move", text: cur, seed, vary: 6 + (seed % 40) });
        text = r.text && r.text !== cur && !r.rc ? r.text : null; label = "varied (the firmware's VAR)";
      } else if (g === "MATH") {
        const r = await env.ask({ type: "formula-gen", engine: "byte", seed: seed % 192, band: BANDS.indexOf(st) });
        text = r.text && !r.rc ? r.text : null; label = `the firmware's generator, seed ${seed % 192}, ${st}`;
      } else {
        const i = seed % 48, r = await env.ask({ type: "formula-gen", engine: "bank", float: g === "FLOAT" ? 1 : 0, index: i });
        text = r.text; label = `${g} bank ${i + 1}`;
        if (text && st === "VARY") { const m = await env.ask({ type: "formula-gen", engine: "move", text, seed, vary: 10 + (seed % 30) }); if (m.text && !m.rc) { text = m.text; label += ", varied"; } }
      }
    }
    if (!text) { say("Nothing new came out: try again.", "bad"); return; }
    ta.value = text; S.check = null; changed();
    say(`${g}: ${label}.${S.playing ? "" : " PREVIEW to hear it, APPLY to keep it."}`, "good");
    if (S.playing) { const r = await S.prev.ask({ type: "preview", text, note: 60 }); if (r.error) say(`Preview: ${r.error}`, "bad"); }
  }

  // ------------------------------------------------------------------ a real BYTE (Web MIDI)
  async function send() {
    const text = asciiText(ta.value);
    say("Looking for a BYTE…");
    const [X, D] = await Promise.all([import("./transfer.js"), import("./formula-dev.js")]);
    if (!S.access) S.access = await navigator.requestMIDIAccess({ sysex: true });
    const c = await X.sharedFM1(S.access);
    if (!/BYTE|B1T3/i.test(c.info.version)) throw new Error(`that device runs ${c.info.version}, not JIANT BYTE`);
    const hw = root.querySelector("[data-hw]"); if (hw) hw.textContent = `${c.info.version}${c.bluetooth ? " (Bluetooth)" : ""}`;
    const r = await D.applyOnDevice(c.side, S.sel, text, +runSel.value);
    say(r.text === text ? `Sent to the BYTE's T${S.sel + 1}: it plays it (if it compiles there; a bad one keeps its previous program).` : `Sent, but the BYTE has "${r.text.slice(0, 40)}…"${r.cut ? " (cut)" : ""}.`, r.text === text ? "good" : "bad");
  }

  // ------------------------------------------------------------------ running
  async function run(fn) {
    if (S.busy) return;
    S.busy = true; drawMeter();
    try { await fn(); }
    catch (e) { say(`Error: ${e && e.message || e}`, "bad"); console.warn("JIANT FUNC panel:", e); }
    finally { S.busy = false; drawMeter(); }
  }
  async function forms() {
    const out = [];
    for (let i = 1; i < 24; i++) {
      const r = await env.ask({ type: "formula-gen", engine: "form", index: i });
      if (!r.text) break;
      out.push([i, r.name]);
    }
    S.forms = out; drawGen();
  }
  runSel.addEventListener("change", () => { S.run = +runSel.value; });
  drawGen(); render(); scopeLoop();
  say("Switch the emulator on, then tap a part.");
  return {
    attach() {
      S.on = true;
      run(async () => { await list(); await forms(); await pickPart(S.tracks.findIndex((t) => t.kind === 1 || t.kind === 4) >= 0 ? S.tracks.findIndex((t) => t.kind === 1 || t.kind === 4) : 0); });
    },
    refresh: () => run(list),
    state: S,
  };
}
