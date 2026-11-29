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
//   APPLY      onto the emulator's part as the GENERATE tab asks (worklet.js applyAs): a func{} to FUNC with its RUN; on
//              BYTE / FLOAT a bank's formula to MATH BYTE / FLOAT (that formula, its own mode); any other to MATH USER
//              (its own text: a bytebeat, or with decimals / sin() a floatbeat); a notice when the part's engine or mode
//              changes, or the text is not the tab's kind. SEND the same onto the same part of a real BYTE over Web
//              MIDI (formula-dev.js; the link shared with the project manager)
//   GENERATE   per tab, the tab the person chose (a part tapped never changes it): FUNC func-gen.js (styles) and the
//              firmware's FORM recipes; BYTE / FLOAT the banks; MATH MATH USER's own generator (fvm_invent: TONAL its
//              floatbeats in tune, CLASSIC the bytebeat families, WILD the operator trees). NEXT a new one, VARY the
//              one there moved within the tab's kind (FUNC: func-gen.js funcVary; the others fvm_move, which keeps a
//              bytebeat a bytebeat, a floatbeat a floatbeat); a text of another kind there: a new one of the tab's.
//              Each checked by the compiler before it is shown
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
const BANDS = ["CALM", "MID", "WILD"];                      // (fvm_invent's CAOS bands: 20 64 106)
const BAND_NAMES = { CALM: "TONAL · floatbeats in tune", MID: "CLASSIC · bytebeats", WILD: "WILD · operator trees" };
const RUNS = [["0", "NOTE · a key"], ["1", "PLAY · the transport"], ["2", "FREE · always"]];

export function mountFunc(root, env) {
  useCss("hud-css", HUD_CSS); useCss("fu-css", CSS);
  for (const ev of ["keydown", "keyup"]) root.addEventListener(ev, (e) => e.stopPropagation());   // (the page's keys play the emulator)
  const midi = typeof navigator !== "undefined" && !!navigator.requestMIDIAccess;
  const S = { on: false, tracks: [], sel: 0, gen: "FUNC", style: { FUNC: "ANY", BYTE: "BANK", FLOAT: "BANK", MATH: "CALM" }, seed: (Date.now() % 9973) + 1,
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
    h("p", { class: "hud-dim" }, "func{ … } (up to 255 characters) plays as FUNC: P beats, n the note, w its phase, A–D the knobs, note() chord() kick() snare() hat(). Anything else (up to 63) plays as MATH USER: t the time, a bytebeat or, with decimals or sin(), a floatbeat; a bank's formula from BYTE / FLOAT plays as MATH BYTE / FLOAT. The tab chosen below is the one APPLY plays in. ",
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
    const s = ta.value, func = /^\s*func\s*\{/.test(s), c = S.check, bank = bankOf(c);
    const max = func ? 255 : bank ? Math.max(63, s.length) : 63;
    const what = !s.trim() ? "" : func ? "FUNC program" : bank ? `MATH ${bank.name} · bank formula ${bank.index + 1}` :
      c && !c.rc ? (c.float ? "MATH · FIX floatbeat" : "MATH · INT bytebeat") : "MATH formula";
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
    genSeg.replaceChildren(...GEN.map((g) => h("button", { type: "button", "aria-pressed": String(S.gen === g), "data-gen": g, onclick: () => { S.gen = g; drawGen(); drawMeter(); } }, g)));
    const opts = S.gen === "FUNC" ? [...FUNC_STYLES.map((s) => [s, `style: ${s}`]), ...S.forms.map(([i, n]) => [`FORM${i}`, `recipe: ${n}`])]
      : S.gen === "MATH" ? BANDS.map((b) => [b, BAND_NAMES[b]]) : [["BANK", "the bank"], ["VARY", "the bank, varied"]];
    styleSel.replaceChildren(...opts.map(([v, n]) => h("option", { value: v, selected: S.style[S.gen] === v }, n)));
    styleSel.onchange = () => { S.style[S.gen] = styleSel.value; };
  }
  /* the bank formula the checked text is, as the tab asks it (BYTE / FLOAT; another tab: the one there is, if one) */
  function bankOf(c) {
    if (!c || c.rc || c.text !== asciiText(ta.value)) return null;
    const b = c.bankByte ?? -1, f = c.bankFloat ?? -1;
    const pick = S.gen === "FLOAT" ? (f >= 0 ? 1 : b >= 0 ? 0 : -1) : S.gen === "BYTE" ? (b >= 0 ? 0 : f >= 0 ? 1 : -1)
      : ta.value.trim().length > 63 ? (b >= 0 ? 0 : f >= 0 ? 1 : -1) : -1;
    return pick < 0 ? null : { float: pick, index: pick ? f : b, name: pick ? "FLOAT" : "BYTE" };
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
    await read();                     // (the GENERATE tab stays the person's: a part's kind never changes it)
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
    const r = await env.ask({ type: "formula-apply", track: S.sel, text, run: +runSel.value, mode: S.gen });
    if (r.error) { showError(r); say(`Not applied: ${r.error}. T${S.sel + 1} plays what it played.`, "bad"); return; }
    ta.value = r.text; S.check = null;
    S.tracks[S.sel] = { ...S.tracks[S.sel], ...r, text: r.partText ?? r.text };
    const notes = applyNotes(S.gen, r);
    say(`Applied to T${S.sel + 1} (${r.engineName} ${r.kindName}${r.kind === 1 ? ", " + ["NOTE: play a key", "PLAY: press PLAY", "FREE: it plays"][r.run] : ": play a key"}).${notes.map((n) => " " + n).join("")} Save the project to keep it.`, "good");
    await list(); changed();
  }

  /* what APPLY changed of the part, and a text not of the tab's kind: short, in the status line */
  function applyNotes(tab, r) {
    const out = [], w = r.was, now = `${r.engineName} ${r.kindName}`;
    if (w && w.engineName !== r.engineName) out.push(`Engine ${w.engineName || "—"} → ${r.engineName}.`);
    else if (w && w.kindName !== r.kindName) out.push(`Mode ${w.kindName || "—"} → ${r.kindName}.`);
    const kind = r.kind === 1 ? "FUNC" : r.kind === 2 || (r.kind === 4 && !r.float) ? "BYTE" : "FLOAT";
    if (tab === "FUNC" && kind !== "FUNC") out.push(`Not a func{ … } program: it plays as ${now}.`);
    else if (tab !== "FUNC" && kind === "FUNC") out.push(`A func{ … } program: it plays as FUNC, not ${tab}.`);
    else if ((tab === "BYTE" || tab === "FLOAT") && kind !== tab) out.push(kind === "FLOAT" ? "Decimals or sin(): it plays as a floatbeat." : "No decimals or sin(): it plays as a bytebeat.");
    return out;
  }

  // ------------------------------------------------------------------ the preview (its own emulator, its own output)
  let raf = 0;
  async function togglePreview() {
    if (S.playing) { await stopPreview(); return; }
    const text = ta.value;
    if (!text.trim()) { say("Nothing to preview.", "bad"); return; }
    say("Preview: starting its own instance…");
    S.prev = S.prev || await env.preview();
    const r = await S.prev.ask({ type: "preview", text, note: 60, mode: S.gen });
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
  /* the kind a text is: FUNC (a func{}), BYTE (an INT bytebeat), FLOAT (a FIX floatbeat), "" (none, or it does not compile) */
  async function kindOf(text) {
    if (!text) return "";
    const c = await env.ask({ type: "formula-check", text });
    return c.rc ? "" : c.func ? "FUNC" : c.float ? "FLOAT" : "BYTE";
  }
  async function generate(vary) {
    const g = S.gen, st = S.style[g], cur = ta.value.trim();
    let text = null, label = "", other = "";
    if (vary && cur) {                // (VARY within the tab's kind: a text of another kind there, a new one of the tab's)
      const k = await kindOf(cur);
      const fits = g === "FUNC" ? k === "FUNC" : g === "MATH" ? k === "BYTE" || k === "FLOAT" : k === g;
      if (!fits) { other = k || "not compiling"; vary = false; }
      else if (g !== "FUNC" && cur.length > 63) vary = false;   // (a bank's long text: fvm_move takes 63; another of the bank)
    }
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
        text = r.text && !r.rc ? r.text : null;
        label = `MATH USER's generator, ${BAND_NAMES[st].split(" ·")[0]}, seed ${seed % 192}: ${r.float ? "a floatbeat" : "a bytebeat"}`;
      } else {
        const i = seed % 48, r = await env.ask({ type: "formula-gen", engine: "bank", float: g === "FLOAT" ? 1 : 0, index: i });
        text = r.text; label = `${g} bank ${i + 1}`;
        if (text && st === "VARY") { const m = await env.ask({ type: "formula-gen", engine: "move", text, seed, vary: 10 + (seed % 30) }); if (m.text && !m.rc) { text = m.text; label += ", varied"; } }
      }
    }
    if (!text) { say("Nothing new came out: try again.", "bad"); return; }
    ta.value = text; S.check = null; changed();
    if (other) label += ` (a new one: the text there was ${other === "FUNC" ? "a func{}" : other}, not ${g})`;
    say(`${g}: ${label}.${S.playing ? "" : ` PREVIEW to hear it, APPLY to put it on T${S.sel + 1}.`}`, "good");
    if (S.playing) { const r = await S.prev.ask({ type: "preview", text, note: 60, mode: S.gen }); if (r.error) say(`Preview: ${r.error}`, "bad"); }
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
    const chk = await env.ask({ type: "formula-check", text }).catch(() => null);
    const b = chk ? (S.check = { ...chk, text }, bankOf(S.check)) : null;
    const r = await D.applyOnDevice(c.side, S.sel, text, +runSel.value, { bank: b });
    if (b) { say(`Sent to the BYTE's T${S.sel + 1}: MATH ${b.name}, bank formula ${b.index + 1}.`, "good"); return; }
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
