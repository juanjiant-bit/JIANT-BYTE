// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Juan Ignacio Antonucci (Juan Jiant)
// (generator panel) GENERADOR: the emulator page's formula panel, one generator a formula engine (FUNC, MATH BYTE,
// MATH FLOAT, WAVE, DRUM-W), after the design Juan approved (phone first: one column, the actions in a bar at the
// bottom; two columns on a wide screen). The words are Rioplatense Spanish, as the design's.
//   GENERAR     gen-terms.js's generator for the tab, with explicit controls; the formula colored term by term, "En
//               criollo", a card a term (what it does, a mini waveform, SOLO / MUTE / FIJAR / OTRO). Every text is
//               checked by the firmware's compiler (worklet.js formula-check): terms taken out until it compiles
//   ESCUCHAR    the firmware itself, in the preview's own instance (worklet.js gen-preview): FUNC FREE, MATH on a held
//               note, WAVE's knobs on a held note, a DRUM-W pad in its pattern; SOLO / MUTE rebuild what plays (the
//               text with the terms that sound; WAVE / DRUM-W the knobs that do it)
//   historial   back / forward and ★ favorites, kept in this browser (localStorage)
//   APLICAR     onto the destination part (the project's parts, as they are): FUNC to FUNC CUSTOM with its RUN and
//               ROOT; BYTE / FLOAT to MATH USER (a bank formula, typed or read, to its own bank mode); WAVE and DRUM-W
//               their knobs (they take no text). A notice when the part's engine or mode changes
//   ENVIAR      the same onto a real BYTE over Web MIDI (formula-dev.js: LYRIC for a text, TRACK_PARAM for WAVE); DRUM-W's
//               kit has no command that reaches it: not sent
//   GUARDAR     the emulator's user presets (UP_STORE) for MATH and WAVE; FUNC and DRUM-W into the project (the presets
//               keep neither a FUNC program nor the kit)
//   const f = mountFunc(detailsElement, env);  f.attach();
//   env: { ask(msg) -> reply, preview() -> { analyser, ask }, edSide() -> the editor protocol's side (presets, projects) }
import { HUD_CSS, useCss, h, fitCanvas } from "./hud.js";
import * as G from "./gen-terms.js";
import { FUNC_STYLE_HELP, funcStyleParts, funcStyleLens } from "./func-gen.js";

const RAW_CSS = `
.gp { --th:#ffc21a; --ac:#ff5468; --vio:#8f6bff; --surf:#07060b; --raise:#120f1a; --line:#2a2438; --dim:#8c84a6; --ink:#f2f0f7;
  color:var(--ink); font:14px/1.5 "IBM Plex Mono", ui-monospace, Menlo, monospace; container-type:inline-size; min-width:0; }
.gp * { box-sizing:border-box; min-width:0; }
.gp button, .gp input, .gp textarea { font:inherit; color:inherit; }
.gp button { cursor:pointer; -webkit-tap-highlight-color:transparent; }
.gp :focus-visible { outline:2px solid var(--th); outline-offset:1px; }
.gp-top { display:flex; align-items:center; gap:10px; justify-content:space-between; margin:6px 0 10px; }
.gp-brand { font:700 15px/1.1 "IBM Plex Mono", monospace; letter-spacing:.06em; color:var(--th); }
.gp-brand small { display:block; font:11px "IBM Plex Mono", monospace; color:var(--dim); letter-spacing:0; }
.gp-dest { display:flex; align-items:center; gap:8px; min-height:44px; padding:4px 10px; border:1px solid var(--line); background:var(--surf); border-radius:4px; text-align:left; }
.gp-dest b { font:16px/1 "DotGothic16", monospace; color:var(--th); }
.gp-dest span { font-size:11px; line-height:1.25; }
.gp-dest span i { display:block; font-style:normal; color:var(--dim); }
.gp-dest.warn { border-color:var(--ac); } .gp-dest.warn span i { color:var(--ac); }
.gp-tabs { display:grid; grid-template-columns:repeat(5, minmax(0,1fr)); gap:4px; margin-bottom:10px; }
.gp-tabs button { min-height:52px; padding:4px 2px; background:var(--surf); border:1px solid var(--line); border-radius:4px; display:flex; flex-direction:column; align-items:center; justify-content:center; gap:1px; }
.gp-tabs button small { font:10px/1 "IBM Plex Mono", monospace; color:var(--dim); }
.gp-tabs button b { font:15px/1.1 "DotGothic16", monospace; letter-spacing:.02em; }
.gp-tabs button[aria-pressed=true] { background:var(--th); border-color:var(--th); color:#000; }
.gp-tabs button[aria-pressed=true] small { color:#3d2c00; }
.gp-cols { display:grid; gap:12px; }
@container (min-width: 860px) { .gp-cols { grid-template-columns:minmax(0,1.15fr) minmax(0,1fr); align-items:start; } }
.gp-col { display:grid; gap:12px; }
.gp-card { background:var(--surf); border:1px solid var(--line); border-radius:6px; padding:12px; }
.gp-h { display:flex; align-items:center; justify-content:space-between; gap:8px; margin:0 0 8px; }
.gp-h .gp-dim { text-align:right; line-height:1.3; }
.gp-tag { display:inline-block; font:13px/20px "DotGothic16", monospace; background:var(--vio); color:#fff; padding:0 7px; border-radius:2px; letter-spacing:.03em; white-space:nowrap; flex:0 0 auto; }
.gp-tag.ac { background:var(--ac); color:#000; }
.gp-dim { color:var(--dim); font-size:12px; }
.gp-scope { width:100%; height:92px; display:block; background:#000; border:1px solid var(--line); border-radius:4px; }
.gp-play { display:grid; grid-template-columns:minmax(0,1fr) minmax(0,1.25fr); gap:8px; margin-top:8px; }
.gp-btn { min-height:48px; border-radius:4px; border:1px solid var(--line); background:var(--raise); font-weight:600; font-size:15px; letter-spacing:.04em; padding:0 10px; }
.gp-btn.th { background:var(--th); border-color:var(--th); color:#000; }
.gp-btn.ol { border-color:var(--th); color:var(--th); background:transparent; }
.gp-btn:disabled { opacity:.35; cursor:default; }
.gp-btn[aria-pressed=true] { border-color:var(--ac); color:var(--ac); }
.gp-hist { display:grid; grid-template-columns:48px minmax(0,1fr) 48px 48px; gap:6px; margin-top:6px; align-items:center; }
.gp-hist .gp-btn { font-size:18px; padding:0; }
.gp-pos { text-align:center; font-size:12px; color:var(--dim); line-height:1.3; }
.gp-pos b { display:block; font:14px "DotGothic16", monospace; color:var(--ink); }
.gp-star[aria-pressed=true] { background:var(--ac); border-color:var(--ac); color:#000 !important; }
.gp-formula { font:15px/2 "IBM Plex Mono", monospace; word-break:break-all; background:#000; border:1px solid var(--line); border-radius:4px; padding:8px 10px; margin:0; }
.gp-formula .seg { padding:3px 1px; border-bottom:2px solid currentColor; cursor:pointer; border-radius:2px; }
.gp-formula .seg.off { opacity:.3; text-decoration:line-through; }
.gp-formula .seg.solo { background:color-mix(in srgb, currentColor 22%, transparent); }
.gp-formula .seg.lock { border-bottom-style:double; border-bottom-width:4px; }
.gp-formula .seg.sel { outline:1px solid currentColor; outline-offset:1px; }
.gp-formula .glue { color:#7d7890; }
.gp-meter { display:flex; justify-content:space-between; gap:8px; font-size:12px; color:var(--dim); margin-top:4px; }
.gp-meter .bad { color:var(--ac); font-weight:600; }
.gp-taprow { display:flex; align-items:center; gap:8px; margin-top:8px; flex-wrap:wrap; }
.gp-seg3 { display:flex; border:1px solid var(--line); border-radius:4px; overflow:hidden; flex:1 1 200px; }
.gp-seg3 button { flex:1 1 0; min-height:40px; border:0; background:transparent; font-weight:600; font-size:13px; letter-spacing:.04em; border-left:1px solid var(--line); }
.gp-seg3 button:first-child { border-left:0; }
.gp-seg3 button[aria-pressed=true] { background:var(--ink); color:#000; }
.gp-plain { margin:10px 0 0; padding:8px 10px; border-left:3px solid var(--th); background:var(--raise); font-size:13px; }
.gp-plain b { color:var(--th); font-weight:600; }
.gp-note { font-size:12px; color:var(--dim); margin:6px 0 0; }
.gp-note.ac { color:var(--ac); }
.gp-edit { display:grid; gap:6px; margin-top:8px; }
.gp-edit textarea { width:100%; min-height:96px; resize:vertical; background:#000; color:#fff; border:1px solid var(--vio); border-radius:3px; padding:8px; font:14px/1.5 "IBM Plex Mono", monospace; }
.gp-g2 { display:grid; grid-template-columns:repeat(2, minmax(0,1fr)); gap:6px; }
.gp-terms { display:grid; gap:8px; }
.gp-term { border:1px solid var(--line); border-left:4px solid var(--c); border-radius:4px; padding:8px 10px 10px; background:#000; scroll-margin:80px; }
.gp-term.sel { box-shadow:0 0 0 1px var(--c); }
.gp-term.off { opacity:.55; }
.gp-tt { display:grid; grid-template-columns:minmax(0,1fr) 96px; gap:8px; align-items:center; }
.gp-nm { font-weight:600; font-size:14px; color:var(--c); letter-spacing:.03em; }
.gp-nm small { font-size:11px; color:var(--dim); margin-left:6px; letter-spacing:0; font-weight:400; }
.gp-term canvas { width:96px; height:30px; display:block; background:#05040a; border:1px solid var(--line); border-radius:2px; }
.gp-term code { display:block; font:13px/1.45 "IBM Plex Mono", monospace; color:var(--c); word-break:break-all; margin:4px 0 2px; }
.gp-why { margin:2px 0 4px; font-size:13px; }
.gp-pieces { list-style:none; margin:4px 0 6px; padding:0; display:grid; gap:3px; }
.gp-pieces li { display:grid; grid-template-columns:auto minmax(0,1fr); gap:8px; font-size:12px; line-height:1.4; }
.gp-pieces code { align-self:start; display:inline; margin:0; color:var(--c); background:var(--raise); padding:0 4px; border-radius:2px; font-size:12px; white-space:nowrap; max-width:44vw; overflow:hidden; text-overflow:ellipsis; }
.gp-tbtn { display:grid; grid-template-columns:repeat(4, minmax(0,1fr)); gap:6px; }
.gp-tbtn button { min-height:40px; border:1px solid var(--line); background:var(--raise); border-radius:4px; font-weight:600; font-size:12px; letter-spacing:.05em; }
.gp-tbtn button[aria-pressed=true] { background:var(--c); border-color:var(--c); color:#000; }
.gp-tbtn button.mu[aria-pressed=true] { background:#000; color:var(--ac); border-color:var(--ac); }
.gp-tbtn button:disabled { opacity:.3; }
.gp-ctl { display:grid; gap:12px; }
.gp-grp { border-top:1px solid var(--line); padding-top:10px; display:grid; gap:8px; }
.gp-grp:first-child { border-top:0; padding-top:0; }
.gp-lab { display:flex; justify-content:space-between; gap:8px; align-items:baseline; margin-bottom:5px; }
.gp-lab b { font-weight:600; font-size:14px; color:var(--th); letter-spacing:.04em; }
.gp-lab output { font:14px "DotGothic16", monospace; white-space:nowrap; }
.gp-help { font-size:12px; color:var(--dim); margin:4px 0 0; }
.gp-opts { display:flex; flex-wrap:wrap; gap:5px; }
.gp-opts button { min-height:40px; min-width:40px; padding:0 11px; border:1px solid var(--line); background:var(--raise); border-radius:4px; font-weight:600; font-size:13px; letter-spacing:.03em; }
.gp-opts button[aria-pressed=true] { background:var(--th); border-color:var(--th); color:#000; }
.gp-opts.multi button[aria-pressed=true] { background:transparent; color:var(--th); border-color:var(--th); box-shadow:inset 0 0 0 1px var(--th); }
.gp-opts.ops button { font-size:15px; min-width:48px; }
.gp input[type=range] { width:100%; height:40px; accent-color:var(--th); margin:0; }
.gp-tgrid { display:grid; grid-template-columns:repeat(4, minmax(0,1fr)); gap:5px; }
.gp-tgrid button { min-height:50px; padding:3px 2px 2px; border:1px solid var(--line); background:#000; border-radius:4px; display:flex; flex-direction:column; align-items:center; gap:1px; }
.gp-tgrid canvas { width:100%; height:22px; display:block; }
.gp-tgrid span { font:12px/1 "DotGothic16", monospace; }
.gp-tgrid button[aria-pressed=true] { border-color:var(--th); box-shadow:inset 0 0 0 1px var(--th); }
.gp-tgrid button[aria-pressed=true] span { color:var(--th); }
.gp-tgrid.b button[aria-pressed=true] { border-color:var(--ac); box-shadow:inset 0 0 0 1px var(--ac); }
.gp-tgrid.b button[aria-pressed=true] span { color:var(--ac); }
.gp-t3d { width:100%; height:150px; display:block; background:#000; border:1px solid var(--line); border-radius:4px; }
.gp-pads { display:grid; grid-template-columns:repeat(8, minmax(0,1fr)); gap:4px; }
.gp-pads button { min-height:46px; border:1px solid var(--line); background:var(--raise); border-radius:4px; font:14px "DotGothic16", monospace; padding:0; }
.gp-pads button[aria-pressed=true] { background:var(--th); color:#000; border-color:var(--th); }
.gp-favs { display:flex; gap:6px; overflow-x:auto; padding-bottom:2px; scrollbar-width:thin; }
.gp-favs button { flex:0 0 auto; max-width:220px; min-height:44px; text-align:left; padding:4px 10px; border:1px solid var(--line); background:#000; border-radius:4px; font-size:12px; line-height:1.3; }
.gp-favs button b { display:block; font-weight:600; font-size:12px; color:var(--ac); letter-spacing:.04em; }
.gp-favs button span { display:block; white-space:nowrap; overflow:hidden; text-overflow:ellipsis; color:var(--dim); }
.gp-bar { position:sticky; bottom:0; z-index:5; margin:12px -12px -6px; background:rgba(0,0,0,.94); border-top:1px solid var(--line);
  padding:8px 12px calc(8px + env(safe-area-inset-bottom, 0px)); backdrop-filter:blur(6px); }
.gp-bar .in { display:grid; grid-template-columns:minmax(0,1.4fr) minmax(0,1fr) minmax(0,1fr); gap:6px; }
.gp-bar .gp-btn { min-height:52px; line-height:1.1; font-size:14px; }
.gp-bar .gp-btn small { display:block; font-size:11px; font-weight:400; letter-spacing:0; opacity:.8; }
.gp-sheet { position:fixed; inset:0; z-index:50; background:rgba(0,0,0,.7); display:flex; align-items:flex-end; justify-content:center; }
.gp-sheet[hidden] { display:none; }
.gp-pan { width:min(560px, 100%); background:var(--surf); border:1px solid var(--line); border-bottom:0; border-radius:10px 10px 0 0; padding:16px 16px calc(16px + env(safe-area-inset-bottom, 0px)); max-height:88vh; overflow:auto; }
.gp-pan h3 { font-weight:700; font-size:19px; line-height:1.2; margin:0 0 8px; color:var(--th); }
.gp-pan h3.ac { color:var(--ac); }
.gp-pan p { margin:0 0 10px; font-size:13px; }
.gp-acts { display:grid; gap:6px; margin-top:12px; }
.gp-trk { display:grid; grid-template-columns:repeat(2, minmax(0,1fr)); gap:6px; }
.gp-trk button { min-height:58px; text-align:left; padding:6px 10px; border:1px solid var(--line); background:#000; border-radius:4px; }
.gp-trk button b { font:17px "DotGothic16", monospace; color:var(--th); margin-right:6px; }
.gp-trk button small { display:block; font-size:11px; color:var(--dim); }
.gp-trk button[aria-pressed=true] { border-color:var(--th); box-shadow:inset 0 0 0 1px var(--th); }
.gp-pan input[type=text] { width:100%; min-height:46px; background:#000; border:1px solid var(--line); border-radius:4px; padding:0 10px; font:18px "DotGothic16", monospace; color:var(--th); text-transform:uppercase; letter-spacing:.05em; }
.gp-slots { display:grid; grid-template-columns:repeat(4, minmax(0,1fr)); gap:5px; max-height:220px; overflow:auto; }
.gp-slots button { min-height:44px; padding:2px 4px; border:1px solid var(--line); background:#000; border-radius:4px; font-size:11px; line-height:1.2; text-align:left; }
.gp-slots button b { display:block; font:13px "DotGothic16", monospace; }
.gp-slots button span { display:block; white-space:nowrap; overflow:hidden; text-overflow:ellipsis; color:var(--dim); }
.gp-slots button[aria-pressed=true] { border-color:var(--th); box-shadow:inset 0 0 0 1px var(--th); }
.gp-kv { display:grid; grid-template-columns:auto minmax(0,1fr); gap:4px 10px; font-size:12px; margin:8px 0; }
.gp-kv dt { color:var(--dim); } .gp-kv dd { margin:0; }
.gp-toast { position:fixed; left:50%; transform:translateX(-50%); bottom:calc(84px + env(safe-area-inset-bottom, 0px)); z-index:60; background:var(--ink); color:#000;
  font:600 13px/1.35 "IBM Plex Mono", monospace; padding:9px 14px; border-radius:4px; max-width:min(92vw, 520px); box-shadow:0 4px 18px rgba(0,0,0,.6); opacity:0; pointer-events:none; transition:opacity .2s; }
.gp-toast.on { opacity:1; } .gp-toast.ac { background:var(--ac); }
@media (prefers-reduced-motion: reduce) { .gp-toast { transition:none; } }
@container (max-width: 380px) { .gp-tabs button b { font-size:13px; } .gp-formula { font-size:14px; } .gp-bar .gp-btn { font-size:13px; } }
`;
/* (every .gp-* rule under .gp: the page's own ".stems button" (white) loses to them) */
const CSS = RAW_CSS.replace(/(^|[,{}]\s*)\.gp-/gm, "$1.gp .gp-");
const COLS = ["#39FF6A", "#FF2BD6", "#3FE0FF", "#FFC21A", "#A98BFF", "#FF8A3D", "#9DFFE0", "#FF6B8B"];
const ENG_OF_TAB = { FUNC: "FUNC", BYTE: "MATH", FLOAT: "MATH", WAVE: "WAVE", DRUM: "DRUM-W" };
const STORE = "jiant-byte-gen-v1";
const SEEDS = { FUNC: 4021, BYTE: 77, FLOAT: 913, WAVE: 5, DRUM: 3 };

export function mountFunc(root, env) {
  useCss("hud-css", HUD_CSS); useCss("gp-css", CSS);
  for (const ev of ["keydown", "keyup"]) root.addEventListener(ev, (e) => { e.stopPropagation(); if (ev === "keydown" && e.key === "Escape" && S.sheetOpen) closeSheet(); });   // (the page's keys play the emulator)
  const S = { on: false, eng: "FUNC", track: -1, tap: "solo", sel: null, playing: false, favs: [], ms: {}, hist: {}, parts: [], bpm: 120,
              busy: false, prev: null, dev: null, edit: false, applied: {}, checks: new Map() };
  const $ = {};
  const el = h;
  const btn = (cls, label, fn, attrs = {}) => el("button", { type: "button", class: cls, onclick: (e) => run(() => fn(e)), ...attrs }, ...[].concat(label));

  // ------------------------------------------------------------------ the page
  $.dest = el("button", { class: "gp-dest", type: "button", "aria-label": "Pista de destino", "data-act": "dest", onclick: () => pickTrack() });
  $.tabs = el("nav", { class: "gp-tabs", "aria-label": "Motor" });
  $.scope = el("canvas", { class: "gp-scope", "aria-label": "Osciloscopio" });
  $.play = btn("gp-btn ol", "▶ ESCUCHAR", () => togglePlay(), { "data-act": "play" });
  $.gen = btn("gp-btn th", "GENERAR", () => generate(), { "data-act": "gen" });
  $.back = btn("gp-btn", "◀", () => histMove(-1), { "aria-label": "Atrás en el historial", "data-act": "back" });
  $.fwd = btn("gp-btn", "▶", () => histMove(1), { "aria-label": "Adelante en el historial", "data-act": "fwd" });
  $.star = btn("gp-btn gp-star", "★", () => toggleFav(), { "aria-label": "Favorito", "data-act": "star" });
  $.hpos = el("div", { class: "gp-pos" });
  $.dialect = el("span", { class: "gp-dim" });
  $.formula = el("p", { class: "gp-formula", "data-formula": "" });
  $.meter = el("div", { class: "gp-meter" });
  $.tapmode = el("div", { class: "gp-seg3", role: "group", "aria-label": "Qué hace tocar un término" });
  $.plain = el("div", { class: "gp-plain", role: "status" });
  $.editBox = el("div", { class: "gp-edit" });
  $.terms = el("div", { class: "gp-terms" });
  $.tcount = el("span", { class: "gp-dim" });
  $.ctl = el("div", { class: "gp-ctl" });
  $.ctlhint = el("span", { class: "gp-dim" });
  $.favs = el("div", { class: "gp-favs" });
  $.favn = el("span", { class: "gp-dim" });
  $.apply = btn("gp-btn th", "APLICAR", () => apply(), { "data-act": "apply" });
  $.send = btn("gp-btn", "ENVIAR", () => send(), { "data-act": "send" });
  $.save = btn("gp-btn", "GUARDAR", () => save(), { "data-act": "save" });
  $.pan = el("div", { class: "gp-pan", role: "dialog", "aria-modal": "true" });
  $.sheet = el("div", { class: "gp-sheet", hidden: true, onclick: (e) => { if (e.target === $.sheet) closeSheet(); } }, $.pan);
  $.toast = el("div", { class: "gp-toast", role: "status" });
  const body = el("div", { class: "gp" },
    el("header", { class: "gp-top" }, el("div", { class: "gp-brand" }, "GENERADOR", el("small", {}, "JIANT BYTE · fórmulas")), $.dest),
    $.tabs,
    el("div", { class: "gp-cols" },
      el("div", { class: "gp-col" },
        el("section", { class: "gp-card", "aria-label": "Escuchar y generar" }, $.scope, el("div", { class: "gp-play" }, $.play, $.gen),
          el("div", { class: "gp-hist" }, $.back, $.hpos, $.fwd, $.star)),
        el("section", { class: "gp-card", "aria-label": "La fórmula" }, el("div", { class: "gp-h" }, el("span", { class: "gp-tag" }, "LA FÓRMULA"), $.dialect),
          $.formula, $.meter, el("div", { class: "gp-taprow" }, el("span", { class: "gp-dim" }, "Tocar un término:"), $.tapmode), $.plain, $.editBox),
        el("section", { class: "gp-card", "aria-label": "Términos" }, el("div", { class: "gp-h" }, el("span", { class: "gp-tag" }, "TÉRMINO POR TÉRMINO"), $.tcount), $.terms)),
      el("div", { class: "gp-col" },
        el("section", { class: "gp-card", "aria-label": "Cómo se genera" }, el("div", { class: "gp-h" }, el("span", { class: "gp-tag" }, "CÓMO SE GENERA"), $.ctlhint), $.ctl),
        el("section", { class: "gp-card", "aria-label": "Favoritos" }, el("div", { class: "gp-h" }, el("span", { class: "gp-tag ac" }, "★ FAVORITOS"), $.favn), $.favs))),
    el("div", { class: "gp-bar" }, el("div", { class: "in" }, $.apply, $.send, $.save)),
    $.sheet, $.toast);
  root.append(body);

  // ------------------------------------------------------------------ state: the history, the favorites (this browser)
  const H = () => S.hist[S.eng];
  const cur = () => { const hh = H(); return hh.list[hh.i]; };
  const E = () => G.engOf(cur());
  const msOf = () => { const s = cur(), k = s.eng === "DRUM" ? "DRUM:" + s.params.pad : s.eng; return S.ms[k] || (S.ms[k] = {}); };
  const act = () => G.actFn(cur().terms, msOf());
  const T = () => S.parts[S.track] || { engineName: "", detail: "", kind: 0 };
  function pushSnap(s) { const hh = H(); hh.list = hh.list.slice(0, hh.i + 1); hh.list.push(s); if (hh.list.length > 30) hh.list.shift(); hh.i = hh.list.length - 1; persist(); }
  function initSnap(k) {
    const e = G.ENGINES[k], s = { id: Date.now() % 1e6 + k.length, eng: k, seed: SEEDS[k], params: e.defaults(), terms: [], notes: [] };
    if (k === "DRUM" && S.kit) { s.params.pads = S.kit.map(G.padFromArray); s.params.factory = S.factory.map(G.padFromArray); }
    if (k === "FUNC") s.params.bpm = S.bpm || 120;
    if (k === "WAVE" || k === "DRUM") e.derive(s); else e.gen(s, {});
    return s;
  }
  function load() {
    let d = null;
    try { d = JSON.parse(globalThis.localStorage?.getItem(STORE) || "null"); } catch (_) { d = null; }
    for (const [k] of G.TABS) {
      const hh = d && d.hist && d.hist[k];
      S.hist[k] = hh && Array.isArray(hh.list) && hh.list.length && hh.list.every((s) => s && s.eng === k && Array.isArray(s.terms)) ? { list: hh.list, i: Math.min(hh.i | 0, hh.list.length - 1) } : { list: [initSnap(k)], i: 0 };
    }
    S.favs = d && Array.isArray(d.favs) ? d.favs.filter((f) => f && f.snap && G.ENGINES[f.eng]) : [];
    if (d && G.ENGINES[d.eng]) S.eng = d.eng;
    if (d && ["solo", "mute", "lock"].includes(d.tap)) S.tap = d.tap;
    if (d && d.track >= 0 && d.track < 6) S.track = d.track;
  }
  let saveT = 0;
  function persist() {
    clearTimeout(saveT);
    saveT = setTimeout(() => {
      try { globalThis.localStorage?.setItem(STORE, JSON.stringify({ hist: S.hist, favs: S.favs.slice(0, 40), eng: S.eng, tap: S.tap, track: S.track })); } catch (_) {}
    }, 200);
  }

  // ------------------------------------------------------------------ the firmware: checks, the parts
  async function check(text) {
    if (S.checks.has(text)) return S.checks.get(text);
    if (!S.on) return { rc: 0 };
    const c = await env.ask({ type: "formula-check", text });
    if (S.checks.size > 300) S.checks.clear();
    S.checks.set(text, c);
    return c;
  }
  const fit = (s) => G.fitSnap(s, check);
  async function loadParts() {
    const r = await env.ask({ type: "gen-parts" });
    S.parts = r.tracks || []; S.bpm = r.bpm || S.bpm;
    if (r.kit) { S.kit = r.kit; S.factory = r.factory; }
  }

  // ------------------------------------------------------------------ generating
  async function generate() {
    const c = cur(), seed = (Math.random() * 1e9) | 0, n = G.snapNew(S.eng, seed, G.clone(c.params), G.keepMap(c));
    await fit(n);
    pushSnap(n); const kept = c.terms.filter((t) => t.locked).length;
    toast(kept ? `Generado: ${kept} término${kept > 1 ? "s" : ""} fijo${kept > 1 ? "s" : ""} quedaron igual` : "Generado");
    refresh(true);
  }
  async function regenOne(slot) {
    const c = cur(), keep = G.keepMap(c, Object.fromEntries(c.terms.filter((t) => t.slot !== slot).map((t) => [t.slot, 1])));
    let n = null;
    for (let k = 0; k < 40 && (!n || n.notes.length); k++) { n = G.snapNew(S.eng, (Math.random() * 1e9) | 0, G.clone(c.params), keep); await fit(n); }   // (one that fits as it is: OTRO changes one term only)
    const name = (c.terms.find((t) => t.slot === slot) || { name: slot }).name.toLowerCase();
    if (!n || n.notes.length) { toast(`No entró otro ${name} sin tocar el resto: probá GENERAR o sacá un término`); return; }   // (never one that dropped another term)
    pushSnap(n); toast(`Otro ${name}; el resto quedó igual`); refresh(true);
  }
  /* a control changed: the same seed, the same place in the history */
  async function regenSame() {
    const hh = H(), c = cur();
    if (G.isHand(c)) return;
    const n = G.snapNew(S.eng, c.seed, c.params, G.keepMap(c));
    await fit(n);
    hh.list[hh.i] = n; persist(); refresh(false);
  }
  function histMove(d) { const hh = H(), i = hh.i + d; if (i < 0 || i >= hh.list.length) return; hh.i = i; S.sel = null; persist(); refresh(true); }

  // ------------------------------------------------------------------ ESCUCHAR: the firmware in the preview's instance
  function heardMsg(full = false) {
    const s = cur(), a = full ? G.all : act();
    if (s.eng === "WAVE" || s.eng === "DRUM") {
      const k = G.ENGINES[s.eng].knobs(s, a);
      const note = s.eng === "DRUM" ? k.note : 60 + 12 * (s.params.note || 0);
      return { knobs: k, note, steps: s.eng === "DRUM" ? G.PAD_PAT[s.params.pad] : undefined, bpm: s.eng === "DRUM" ? S.bpm : undefined };
    }
    const text = G.textOf(s, a), m = { text, mode: s.eng === "FUNC" ? "FUNC" : s.eng, note: 60 + 12 * (s.params.note || 0) };
    if (s.eng === "FUNC" && !G.isHand(s)) { m.bpm = s.params.bpm; m.root = rootOf(s.params.root); }
    return m;
  }
  const rootOf = (r) => r > 6 ? r - 12 : r;
  async function togglePlay() {
    if (S.playing) { S.playing = false; drawPlay(); if (S.prev) await S.prev.ask({ type: "gen-preview", stop: true }).catch(() => {}); scopeLoop(); return; }
    if (!S.on) { toast("Prendé el emulador primero (Switch on).", true); return; }
    toast("Escuchar: arrancando su propio emulador…");
    S.prev = S.prev || await env.preview();
    S.playing = true; drawPlay();
    await previewNow();
    scopeLoop();
  }
  let pvT = 0, pvBusy = false;
  async function previewNow() {
    if (!S.playing || !S.prev) return;
    const r = await S.prev.ask({ type: "gen-preview", ...heardMsg() });
    if (r && r.error) toast(`No suena: ${r.error}`, true);
  }
  function previewSoon() {
    if (!S.playing) return;
    clearTimeout(pvT);
    pvT = setTimeout(async () => { if (pvBusy) return previewSoon(); pvBusy = true; try { await previewNow(); } catch (_) {} pvBusy = false; }, 120);
  }
  function drawPlay() { $.play.textContent = S.playing ? "■ PARAR" : "▶ ESCUCHAR"; $.play.setAttribute("aria-pressed", String(S.playing)); }

  // ------------------------------------------------------------------ drawing
  function drawEnvelope(cv, fn, secs, sr, col) {
    const w = cv.clientWidth || 96, hh = cv.clientHeight || 30, x = fitCanvas(cv, w, hh);
    x.fillStyle = "#000"; x.fillRect(0, 0, w, hh);
    x.fillStyle = "#1a1626"; x.fillRect(0, Math.round(hh / 2), w, 1);
    if (!fn || !secs) { x.fillStyle = "#8c84a6"; x.font = "11px 'IBM Plex Mono', monospace"; x.fillText(fn ? "" : "solo define", 6, hh / 2 - 4); return; }
    const N = Math.max(64, Math.floor(secs * sr)), per = N / w, step = Math.max(1, Math.floor(per / 24));
    x.fillStyle = col; x.strokeStyle = col;
    if (per < 2) { x.lineWidth = 1.5; x.beginPath(); for (let i = 0; i < N; i++) { const y = hh / 2 - Math.max(-1, Math.min(1, fn(i))) * (hh / 2 - 2); const px = i / (N - 1) * w; i ? x.lineTo(px, y) : x.moveTo(px, y); } x.stroke(); return; }
    for (let c = 0; c < w; c++) { let lo = 1, hi = -1; for (let i = Math.floor(c * per); i < Math.floor((c + 1) * per); i += step) { const v = fn(i); if (v < lo) lo = v; if (v > hi) hi = v; } if (hi < lo) continue; lo = Math.max(-1, lo); hi = Math.min(1, hi); x.fillRect(c, hh / 2 - hi * (hh / 2 - 2), 1, Math.max(1, (hi - lo) * (hh / 2 - 2))); }
  }
  function label(cv, t, col = "#8c84a6") { const x = cv.getContext("2d"); x.font = "11px 'IBM Plex Mono', monospace"; x.fillStyle = "rgba(0,0,0,.6)"; const w = (x.measureText ? x.measureText(t).width : 100) || 100; x.fillRect(4, 4, w + 8, 16); x.fillStyle = col; x.fillText(t, 8, 16); }
  let raf = 0;
  function scopeLoop() {
    cancelAnimationFrame(raf);
    const cv = $.scope, a = S.prev && S.prev.analyser;
    if (!S.playing || !a) {
      const s = cur(), e = E(), fn = e.make(s, act(), 8000);
      drawEnvelope(cv, fn, fn ? e.win(null, s) : 0, 8000, "#ffc21a");
      label(cv, fn ? "vista de la fórmula · ESCUCHAR para el firmware" : "ESCUCHAR para oírla en el firmware");
      return;
    }
    const buf = new Float32Array(a.fftSize);
    const tick = () => {
      const w = cv.clientWidth, hh = cv.clientHeight, x = fitCanvas(cv, w, hh);
      x.fillStyle = "#000"; x.fillRect(0, 0, w, hh);
      x.fillStyle = "#1a1626"; for (let i = 1; i < 4; i++) x.fillRect(0, Math.round(hh * i / 4), w, 1);
      a.getFloatTimeDomainData(buf);
      let z = 0; for (let i = 1; i < buf.length / 2; i++) if (buf[i - 1] < 0 && buf[i] >= 0) { z = i; break; }
      const n = Math.min(buf.length - z, 1024);
      x.strokeStyle = "#ffc21a"; x.lineWidth = 2; x.shadowColor = "#ffc21a"; x.shadowBlur = 6; x.beginPath();
      for (let i = 0; i < n; i++) { const px = i / (n - 1) * w, py = hh / 2 - Math.max(-1, Math.min(1, buf[z + i] * 2.2)) * (hh / 2 - 3); i ? x.lineTo(px, py) : x.moveTo(px, py); }
      x.stroke(); x.shadowBlur = 0;
      const m = msOf(), so = Object.entries(m).filter(([, v]) => v.solo).map(([k]) => nameOf(k)), mu = Object.entries(m).filter(([, v]) => v.mute).map(([k]) => nameOf(k));
      label(cv, so.length || mu.length ? (so.length ? "SOLO " + so.join(" + ") : "") + (mu.length ? (so.length ? " · " : "") + "MUTE " + mu.join(", ") : "") : "el firmware, en vivo", so.length || mu.length ? "#ff5468" : "#8c84a6");
      if (S.eng === "WAVE") drawTable3d();
      raf = requestAnimationFrame(tick);
    };
    tick();
  }
  const nameOf = (slot) => { const t = cur().terms.find((x) => x.slot === slot); return t ? t.name : slot; };
  function drawShape(cv, f, p, col) {
    const w = cv.clientWidth || 60, hh = cv.clientHeight || 22, x = fitCanvas(cv, w, hh);
    x.clearRect(0, 0, w, hh); x.strokeStyle = col; x.lineWidth = 1.4; x.beginPath();
    for (let i = 0; i <= 48; i++) { const v = G.shape(f, i / 48, p); const px = i / 48 * w, py = hh / 2 - Math.max(-1, Math.min(1, v)) * (hh / 2 - 2); i ? x.lineTo(px, py) : x.moveTo(px, py); }
    x.stroke();
  }
  function drawTable3d() {
    const cv = $.t3d; if (!cv || S.eng !== "WAVE") return;
    const s = cur(), c = s.params.cfg, w = cv.clientWidth, hh = cv.clientHeight, x = fitCanvas(cv, w, hh), a = act();
    x.fillStyle = "#000"; x.fillRect(0, 0, w, hh);
    const p = c.pos / 127, F = 8, dx = w * .22 / F, dy = hh * .5 / F, ww = w * .74, h2 = hh * .2;
    for (let f = F - 1; f >= 0; f--) {
      const pp = f / (F - 1), tb = G.ENGINES.WAVE.table(c, pp, a, 96), ox = 6 + f * dx, oy = hh - h2 - 10 - f * dy;
      const near = Math.abs(pp - p) < .5 / (F - 1);
      x.strokeStyle = near ? "#ffc21a" : "rgba(255,194,26,.28)"; x.lineWidth = near ? 2 : 1; x.beginPath();
      for (let i = 0; i < tb.length; i++) { const px = ox + i / (tb.length - 1) * ww, py = oy - Math.max(-1, Math.min(1, tb[i])) * h2; i ? x.lineTo(px, py) : x.moveTo(px, py); }
      x.stroke();
    }
    x.fillStyle = "#f2f0f7"; x.font = "11px 'IBM Plex Mono', monospace"; x.fillText(`POS ${Math.round(p * 100)} % · 8 cuadros × 128 puntos`, 8, 14);
  }

  // ------------------------------------------------------------------ the formula and its terms
  const termColor = (s, slot) => { const i = s.terms.findIndex((t) => t.slot === slot); return COLS[(i < 0 ? 0 : i) % COLS.length]; };
  function drawFormula() {
    const s = cur(), e = E(), ms = msOf(), a = act(), segs = G.segsOf(s);
    $.formula.replaceChildren(...segs.map((g) => {
      if (!g.s) return el("span", { class: "glue" }, g.d);
      const m = ms[g.s] || {}, t = s.terms.find((x) => x.slot === g.s);
      return el("span", { class: `seg${a(g.s) ? "" : " off"}${m.solo ? " solo" : ""}${t && t.locked ? " lock" : ""}${S.sel === g.s ? " sel" : ""}`, style: `color:${termColor(s, g.s)}`,
        role: "button", tabindex: "0", "data-seg": g.s, "aria-label": `${t ? t.name : g.s}: ${t ? t.short : ""}`,
        onclick: () => tapTerm(g.s), onkeydown: (ev) => { if (ev.key === "Enter" || ev.key === " ") { ev.preventDefault(); tapTerm(g.s); } } }, g.d);
    }));
    const text = G.textOf(s);
    $.dialect.textContent = e.dialect;
    if (e.limit) {
      const over = text.length > e.limit;
      $.meter.replaceChildren(el("span", {}, S.eng === "FUNC" ? "FUNC · programa" : `MATH · USER · ${S.eng === "BYTE" ? "INT bytebeat" : "FIX floatbeat"}`), el("span", { class: over ? "bad" : "" }, `${text.length} / ${e.limit}${over ? " · se pasa" : ""}`));
    } else $.meter.replaceChildren(el("span", {}, S.eng === "WAVE" ? "WAVE: 16 tablas, 128 puntos, hasta 8 cuadros" : `DRUM-W · pad ${s.params.pad}`), el("span", {}, "perillas, no texto"));
    const notes = [...(s.notes || [])];
    if (s.warn) notes.push(s.warn);
    if (e.limit && text.length > e.limit) notes.push(`Tiene ${text.length} caracteres y ${S.eng === "FUNC" ? "FUNC acepta 255" : "MATH acepta 63"}: así no se puede aplicar. Sacá ${S.eng === "FUNC" ? "una parte" : "un término (menos osciladores, sin LFO)"} o aplicá solo lo que suena.`);
    if (S.eng === "WAVE" || S.eng === "DRUM") notes.push(S.eng === "WAVE" ? "WAVE no lee texto: A y B son dos de las 16 fórmulas de su banco (WAVE_BANK), elegidas con perillas. Las fórmulas de arriba son las del firmware, de solo lectura: el generador elige tablas y perillas, no escribe."
      : "Un pad de DRUM-W toca dos de las mismas 16 fórmulas de WAVE (su TABLE A y B son números de 0 a 15): el generador elige tablas y perillas del pad, no escribe texto.");
    if (S.eng === "DRUM") notes.push("ENVIAR no está en DRUM-W: ningún comando del USB llega al kit (vive en el proyecto). Para llevarlo al BYTE: APLICAR, GUARDAR el proyecto y pasarlo entero con «BYTE ⇄ emulator» (más abajo en la página).");
    $.plain.replaceChildren(el("b", {}, "En criollo: "), e.plain(s), ...notes.map((n, i) => el("div", { class: "gp-note" + (i < (s.notes || []).length + (s.warn ? 1 : 0) || /no se puede|ENVIAR/.test(n) ? " ac" : "") }, n)));
    $.tapmode.replaceChildren(...[["solo", "SOLO"], ["mute", "MUTE"], ["lock", "FIJAR"]].map(([k, n]) => el("button", { type: "button", "aria-pressed": String(S.tap === k), "data-tap": k, onclick: () => { S.tap = k; persist(); drawFormula(); } }, n)));
    drawEdit();
  }
  /* EDITAR (FUNC, BYTE, FLOAT): the text by hand, or LEER a part's; checked by the compiler, then a snapshot of one term */
  function drawEdit() {
    const s = cur(), tr = S.track, t = T();
    if (S.eng === "WAVE" || S.eng === "DRUM") {
      $.editBox.replaceChildren(el("div", { class: "gp-g2" }, btn("gp-btn", `LEER T${tr + 1}`, () => readPart(), { "data-act": "read", disabled: !S.on || (S.eng === "WAVE" ? t.engineName !== "WAVE" : !S.kit) })));
      return;
    }
    if (!S.edit) {
      $.editBox.replaceChildren(el("div", { class: "gp-g2" }, btn("gp-btn", "EDITAR A MANO", () => { S.edit = true; drawEdit(); }, { "data-act": "edit" }),
        btn("gp-btn", `LEER T${tr + 1}`, () => readPart(), { "data-act": "read", disabled: !S.on || !t.kind || t.kind === 5 })));
      return;
    }
    const ta = el("textarea", { spellcheck: "false", autocomplete: "off", autocorrect: "off", autocapitalize: "off", "aria-label": "Fórmula a mano", "data-edit": "" });
    ta.value = G.textOf(s);
    const err = el("p", { class: "gp-note ac", role: "alert" });
    $.editBox.replaceChildren(ta, err, el("div", { class: "gp-g2" },
      btn("gp-btn th", "USAR ESTE TEXTO", async () => {
        const text = ta.value.trim(), c = await check(text);
        if (c.rc) { err.textContent = `No compila: ${c.error}.`; return; }
        if (S.eng === "FUNC" ? !c.func : c.func) { err.textContent = S.eng === "FUNC" ? "No es un programa func{ … }: eso va en MATH." : "Es un programa func{ … }: va en la pestaña FUNC."; return; }
        handSnap(text, "a mano"); S.edit = false;
      }, { "data-act": "use" }),
      btn("gp-btn", "CANCELAR", () => { S.edit = false; drawEdit(); })));
  }
  function handSnap(text, how) {
    const c = cur(), s = { id: Date.now() % 1e9, eng: S.eng, seed: c.seed, params: G.clone(c.params), hand: true, terms: G.handTerms(text, S.eng), notes: [] };
    pushSnap(s); toast(`Fórmula ${how}: sin explicación por término`); refresh(true);
  }
  async function readPart() {
    await loadParts();
    const t = T(), s = cur();
    if (S.eng === "WAVE") {
      const r = await env.ask({ type: "gen-parts" }), p = r.tracks[S.track];
      if (p.engineName !== "WAVE" || !p.knobs) { toast(`T${S.track + 1} no toca WAVE`, true); return; }
      const n = G.clone(s); n.id = Date.now() % 1e9; n.hand = false;
      Object.assign(n.params.cfg, p.knobs); G.ENGINES.WAVE.derive(n); n.notes = [`Leído de T${S.track + 1}.`];
      pushSnap(n); toast(`WAVE de T${S.track + 1} leído`); refresh(true); return;
    }
    if (S.eng === "DRUM") {
      const n = G.clone(s); n.id = Date.now() % 1e9; n.params.pads = S.kit.map(G.padFromArray); G.ENGINES.DRUM.derive(n); n.notes = ["El kit leído del proyecto."];
      pushSnap(n); toast("Kit leído del proyecto"); refresh(true); return;
    }
    if (!t.kind || t.kind === 5) { toast(`T${S.track + 1} no toca una fórmula`, true); return; }
    const isF = t.kind === 1;
    if (isF !== (S.eng === "FUNC")) { toast(isF ? `T${S.track + 1} toca FUNC: leela en la pestaña FUNC` : `T${S.track + 1} toca MATH: leela en BYTE o FLOAT`, true); return; }
    handSnap(t.text, `leída de T${S.track + 1}`);
  }
  function tapTerm(slot) {
    S.sel = slot;
    if (S.tap === "lock") toggleLock(slot); else toggleMs(slot, S.tap);
    const card = root.querySelector(`[data-slot="${slot}"]`); if (card && card.scrollIntoView) card.scrollIntoView({ block: "nearest", behavior: "smooth" });
  }
  function toggleMs(slot, k) {
    const s = cur(), t = s.terms.find((x) => x.slot === slot), ms = msOf(), m = ms[slot] || (ms[slot] = {});
    if (!t) return;
    if (k === "mute" && t.kind === "def" && t.mute === "") { toast(`${t.name} es la salida: no se mutea`, true); return; }
    if (k === "solo" && t.kind === "def") { toast(`${t.name} define algo que usan los otros: no suena solo. Probá MUTE.`, true); return; }
    m[k] = !m[k]; if (m[k]) m[k === "solo" ? "mute" : "solo"] = false;
    toast(m[k] ? `${k === "solo" ? "SOLO" : "MUTE"} ${t.name}${k === "mute" && t.mute ? " · " + t.mute : ""}` : `${t.name} vuelve a sonar con todo`);
    refresh(false);
  }
  function toggleLock(slot) { const t = cur().terms.find((x) => x.slot === slot); if (!t) return; t.locked = !t.locked; persist(); toast(t.locked ? `${t.name} fijo: GENERAR no lo toca` : `${t.name} suelto`); drawFormula(); drawTerms(); }
  function drawTerms() {
    const s = cur(), e = E(), ms = msOf(), a = act();
    $.tcount.textContent = `${s.terms.length} término${s.terms.length === 1 ? "" : "s"} · ${s.terms.filter((t) => t.locked).length} fijos`;
    $.terms.replaceChildren(...s.terms.map((t) => {
      const col = termColor(s, t.slot), m = ms[t.slot] || {}, cv = el("canvas", { "aria-hidden": "true" });
      const card = el("article", { class: `gp-term${a(t.slot) ? "" : " off"}${S.sel === t.slot ? " sel" : ""}`, "data-slot": t.slot, style: `--c:${col}` },
        el("div", { class: "gp-tt" }, el("div", { class: "gp-nm" }, t.name, el("small", {}, { voz: "suena", mod: "modifica", def: "define" }[t.kind])), cv),
        el("code", {}, t.d), el("p", { class: "gp-why" }, t.why),
        el("ul", { class: "gp-pieces" }, (t.pieces || []).map(([c, w]) => el("li", {}, el("code", {}, c), el("span", {}, w)))),
        el("div", { class: "gp-tbtn" },
          el("button", { type: "button", "data-term": "solo", "aria-pressed": String(!!m.solo), disabled: t.kind === "def" || G.isHand(s), onclick: () => { S.sel = t.slot; toggleMs(t.slot, "solo"); } }, "SOLO"),
          el("button", { type: "button", class: "mu", "data-term": "mute", "aria-pressed": String(!!m.mute), disabled: (t.kind === "def" && t.mute === "") || G.isHand(s), onclick: () => { S.sel = t.slot; toggleMs(t.slot, "mute"); } }, "MUTE"),
          el("button", { type: "button", "data-term": "lock", "aria-pressed": String(!!t.locked), disabled: G.isHand(s), onclick: () => toggleLock(t.slot) }, t.locked ? "FIJO" : "FIJAR"),
          el("button", { type: "button", "data-term": "other", disabled: !!t.locked || G.isHand(s), onclick: () => run(() => regenOne(t.slot)) }, "OTRO")));
      requestAnimationFrame(() => {
        const sr = S.eng === "FLOAT" || S.eng === "WAVE" ? 22050 : 6000, solo = G.actFn(s.terms, { [t.slot]: { solo: true } });
        const fn = t.kind === "def" && S.eng !== "DRUM" ? null : e.make(s, t.kind === "def" ? G.all : solo, sr, S.eng === "DRUM");
        drawEnvelope(cv, fn, fn ? e.win(t, s) : 0, sr, col);
      });
      return card;
    }));
  }

  // ------------------------------------------------------------------ the controls of each engine
  const grp = (...k) => el("div", { class: "gp-grp" }, ...k);
  function opt(lab, value, choices, onPick, help, out, cls = "") {
    return el("div", {}, el("div", { class: "gp-lab" }, el("b", {}, lab), out ? el("output", {}, out) : null),
      el("div", { class: "gp-opts " + cls, role: "group", "aria-label": lab }, choices.map(([v, n]) => el("button", { type: "button", "aria-pressed": String(value === v), "data-opt": `${lab}:${v}`, onclick: () => run(() => onPick(v)) }, n))),
      help ? el("p", { class: "gp-help" }, help) : null);
  }
  function slider(lab, v, min, max, step, fmt, onIn, help) {
    const o = el("output", {}, fmt(v));
    const i = el("input", { type: "range", min, max, step, value: v, "aria-label": lab, "data-range": lab,
      oninput: (e) => { o.textContent = fmt(+e.target.value); onIn(+e.target.value, false); }, onchange: (e) => run(() => onIn(+e.target.value, true)) });
    return el("div", {}, el("div", { class: "gp-lab" }, el("b", {}, lab), o), i, help ? el("p", { class: "gp-help" }, help) : null);
  }
  function tgrid(sel, p, onPick, cls = "") {
    return el("div", { class: "gp-tgrid " + cls, role: "group" }, G.WAVE_NAMES.map((n, f) => {
      const cv = el("canvas", { "aria-hidden": "true" });
      requestAnimationFrame(() => drawShape(cv, f, p, sel === f ? (cls ? "#ff5468" : "#ffc21a") : "#5d5675"));
      return el("button", { type: "button", "aria-pressed": String(sel === f), "data-table": `${cls || "a"}:${f}`, onclick: () => run(() => onPick(f)), title: G.WAVE_POS[f] }, cv, el("span", {}, n));
    }));
  }
  function drawCtl() {
    const s = cur(), P = s.params;
    const set = async (k, v) => { P[k] = v; await regenSame(); drawCtl(); };
    if (G.isHand(s)) {
      $.ctlhint.textContent = "a mano";
      $.ctl.replaceChildren(el("p", { class: "gp-help" }, "Esta fórmula está escrita a mano: GENERAR vuelve a armar una con estas perillas, desde la última generada."),
        btn("gp-btn ol", "VOLVER AL GENERADOR", () => generate()));
      return;
    }
    if (S.eng === "FUNC") {
      $.ctlhint.textContent = "cada cambio rearma el programa";
      $.ctl.replaceChildren(
        grp(opt("ESTILO", P.style, G.FUNC_STYLE_NAMES.map((k) => [k, k]), async (v) => { P.style = v; P.parts = funcStyleParts(v); if (!funcStyleLens(v).includes(P.len)) P.len = funcStyleLens(v)[0]; await regenSame(); drawCtl(); }, `${FUNC_STYLE_HELP[P.style]}. Elegir un estilo prende sus partes.`)),
        grp(el("div", { class: "gp-lab" }, el("b", {}, "PARTES"), el("output", {}, `${G.FUNC_PARTS.filter(([k]) => P.parts[k]).length} de 6`)),
          el("div", { class: "gp-opts multi", role: "group", "aria-label": "Partes" }, G.FUNC_PARTS.map(([k, n]) => el("button", { type: "button", "aria-pressed": String(!!P.parts[k]), "data-opt": `PARTES:${k}`, onclick: () => run(async () => { P.parts[k] = !P.parts[k]; await regenSame(); drawCtl(); }) }, n))),
          el("p", { class: "gp-help" }, "Las que van a estar. Las que fijaste en los términos no cambian aunque regeneres. El motor toma 64 instrucciones: si no entra, se saca una parte (te avisa).")),
        grp(slider("TEMPO", P.bpm, 70, 170, 1, (v) => `${v} BPM`, async (v, end) => { P.bpm = v; if (end) await regenSame(); }, `Para escuchar (el emulador de ESCUCHAR corre a este tempo). Al aplicar manda el del proyecto: ${S.bpm} BPM.`),
          opt("LARGO DE LA FRASE", P.len, [[16, "16 t · 4 comp"], [32, "32 t · 8 comp"], [64, "64 t · 16 comp"]], (v) => set("len", v))),
        grp(opt("ESCALA", P.scale, Object.keys(G.SCALES).map((k) => [k, G.SCALE_NAME[k]]), (v) => set("scale", v), `Las tablas de notas salen de acá: ${G.SCALES[P.scale].map((x) => G.INTV[x]).join(", ")}.`),
          opt("TÓNICA (la tecla n)", P.root, G.NOTE.map((n, i) => [i, n]), (v) => set("root", v), `Al aplicar: ROOT ${rootOf(P.root) >= 0 ? "+" : ""}${rootOf(P.root)} (PLAY y FREE tocan desde C4 más ROOT).`)),
        grp(opt("RUN al aplicar", P.run, [[0, "TRIG"], [1, "PLAY"], [2, "FREE"]], async (v) => { P.run = v; persist(); drawCtl(); drawBar(); }, ["TRIG: corre desde cada nota (instrumentos, texturas).", "PLAY: sigue al transporte, una voz por pista: la pieza entera.", "FREE: corre sola, con su reloj."][P.run])));
    } else if (S.eng === "BYTE") {
      $.ctlhint.textContent = "t corre a 8 kHz en C4";
      $.ctl.replaceChildren(
        grp(slider("TAMAÑO", P.size, 1, 4, 1, (v) => ["", "1 · melodía", "2 · + bajo", "3 · + ritmo", "4 · + textura"][v], async (v, end) => { P.size = v; if (end) await regenSame(); }, "Cuántos términos que suenan.")),
        grp(slider("CAOS", P.chaos, 0, 3, 1, (v) => ["0 · limpio", "1 · con giro", "2 · + textura", "3 · + bits"][v], async (v, end) => { P.chaos = v; if (end) await regenSame(); }, "Agrega un XOR lento que da vuelta todo, otra textura y una máscara de bits.")),
        grp(slider("RITMO", P.rhythm, 9, 14, 1, (v) => `t>>${v} · ${G.msTxt(2 ** v)}`, async (v, end) => { P.rhythm = v; if (end) await regenSame(); }, "El reloj principal: cada cuánto cambia la nota. Los otros relojes salen de este (×4, ×8).")),
        grp(opt("OCTAVA", P.oct, [[-1, "−1"], [0, "0"], [1, "+1"], [2, "+2"]], (v) => set("oct", v), "Multiplica la t de la melodía: t, t*2, t*4 o t>>1.")),
        grp(el("div", { class: "gp-lab" }, el("b", {}, "OPERADORES PERMITIDOS"), el("output", {}, `${P.ops.length} de ${G.BYTE_OPS.length}`)),
          el("div", { class: "gp-opts multi ops", role: "group", "aria-label": "Operadores" }, G.BYTE_OPS.map((o) => el("button", { type: "button", "aria-pressed": String(P.ops.includes(o)), title: G.OP_HELP[o], "data-opt": `OPS:${o}`,
            onclick: () => run(async () => { P.ops = P.ops.includes(o) ? P.ops.filter((x) => x !== o) : [...P.ops, o]; await regenSame(); drawCtl(); }) }, o === "-" ? "−" : o))),
          el("ul", { class: "gp-pieces" }, G.BYTE_OPS.filter((o) => P.ops.includes(o)).map((o) => el("li", {}, el("code", { style: "color:#ffc21a" }, o), el("span", {}, G.OP_HELP[o]))))),
        grp(opt("NOTA DEL PREVIEW", P.note || 0, [[-1, "C3"], [0, "C4"], [1, "C5"]], (v) => set("note", v), "En el BYTE la tecla decide la velocidad de t: una octava arriba, el doble de rápido (ritmo incluido).")));
    } else if (S.eng === "FLOAT") {
      $.ctlhint.textContent = "sobre una nota sostenida";
      $.ctl.replaceChildren(
        grp(opt("OSCILADORES", P.osc, [[1, "1"], [2, "2"], [3, "3"]], (v) => set("osc", v), "Senos sumados; el 2 y el 3 se afinan con la escala.")),
        grp(opt("FM", P.fm, [[0, "NO"], [1, "SUAVE"], [2, "CLARO"], [3, "FUERTE"], [4, "METAL"]], (v) => set("fm", v), "Un seno que empuja la fase del oscilador 1: el índice da los armónicos.")),
        grp(opt("ENVOLVENTE", P.env, [["sostenida", "SOSTENIDA"], ["golpe", "GOLPE"], ["crece", "CRECE"], ["pulso", "PULSO"]], (v) => set("env", v)),
          P.env !== "sostenida" ? slider("CICLO", P.envLen, 9, 14, 1, (v) => `${2 ** v} muestras · ${G.msTxt(2 ** v)}`, async (v, end) => { P.envLen = v; if (end) await regenSame(); }, "Cada cuánto se repite, hecha con t (la nota sostenida igual rearma).") : null),
        grp(opt("ESCALA / INTERVALOS", P.scale, Object.keys(G.FLOAT_SCALES).map((k) => [k, k.toUpperCase()]), (v) => set("scale", v), G.FLOAT_SCALES[P.scale].map((x) => x[1]).join(" · "))),
        grp(opt("LFO", P.lfo, [["ninguno", "NO"], ["fm", "→ FM"], ["vol", "→ VOLUMEN"]], (v) => set("lfo", v)),
          P.lfo !== "ninguno" ? opt("VELOCIDAD", P.lfoRate, Object.keys(G.LFO_RATES).map((k) => [k, k.toUpperCase()]), (v) => set("lfoRate", v), G.LFO_RATES[P.lfoRate][1]) : null),
        grp(opt("NOTA DEL PREVIEW", P.note || 0, [[-1, "C3"], [0, "C4"], [1, "C5"]], (v) => set("note", v))));
    } else if (S.eng === "WAVE") {
      $.ctlhint.textContent = "las perillas de WAVE, en vivo";
      const c = P.cfg, ed = (k, v, end = true) => { c[k] = v; G.ENGINES.WAVE.derive(s); persist(); refresh(false); if (end) drawCtl(); };
      $.t3d = el("canvas", { class: "gp-t3d", "aria-label": "La tabla: 8 cuadros a lo largo de POS" });
      $.ctl.replaceChildren($.t3d,
        grp(el("div", { class: "gp-lab" }, el("b", {}, "TABLA A"), el("output", {}, G.WAVE_NAMES[c.A])), tgrid(c.A, c.pos / 127, (n) => ed("A", n)), el("p", { class: "gp-help" }, `POS mueve ${G.WAVE_POS[c.A]}.`)),
        grp(slider("POS", c.pos, 0, 127, 1, (v) => `${Math.round(v / 1.27)} %`, (v, end) => ed("pos", v, end), "Dónde estás en la tabla: la A de la fórmula. El SHP de la matriz la mueve.")),
        grp(opt("WARP", c.warp, G.WARP_NAMES.map((k, i) => [i, k]), (v) => ed("warp", v), "Cómo se dobla la fase antes de leer la tabla. SMEAR, SKEW, SHEPRD y DISPRS tocan el espectro de los cuadros (el dibujo no los muestra)."),
          c.warp ? slider("AMT", c.amt, 0, 127, 1, (v) => `${Math.round(v / 1.27)} %`, (v, end) => ed("amt", v, end)) : null),
        grp(el("div", { class: "gp-lab" }, el("b", {}, "TABLA B"), el("output", {}, G.WAVE_NAMES[c.B])), tgrid(c.B, c.pos / 127, (n) => ed("B", n), "b")),
        grp(slider("MIX (de A a B)", c.mix, 0, 127, 1, (v) => `${100 - Math.round(v / 1.27)}/${Math.round(v / 1.27)}`, (v, end) => ed("mix", v, end))),
        grp(el("div", { class: "gp-lab" }, el("b", {}, "MORPH: qué mueve POS")),
          opt("VELOCIDAD", c.rate, G.MORPH_RATES.map((r) => [r, r ? `${String(r).replace(/^0\./, ".")} Hz` : "QUIETO"]), (v) => ed("rate", v), "El LFO de la pista sobre SHP (LFO → SHP): la tabla cambia de cuadro sin redibujarse. Usa el RATE del LFO de la pista."),
          c.rate ? slider("RECORRIDO", c.depth, 0, 63, 1, (v) => `±${Math.round(v / 1.27)} %`, (v, end) => ed("depth", v, end)) : null),
        grp(slider("SUB", c.sub, 0, 127, 1, (v) => v ? `${Math.round(v / 1.27)} %` : "NO", (v, end) => ed("sub", v, end), "Un seno una octava abajo."),
          slider("DETUNE", c.det, 0, 127, 1, (v) => v ? `${Math.round(v / 1.27)} %` : "UNA VOZ", (v, end) => ed("det", v, end), "Tres voces abiertas alrededor de la nota."),
          opt("CARÁCTER DE GENERAR", P.char || "musical", [["musical", "MUSICAL"], ["sucio", "SUCIO"], ["raro", "RARO"]], async (v) => { P.char = v; persist(); drawCtl(); }, "Qué tablas y warps elige GENERAR."),
          opt("NOTA DEL PREVIEW", P.note ?? -1, [[-1, "C3"], [0, "C4"], [1, "C5"]], async (v) => { P.note = v; persist(); previewSoon(); drawCtl(); })));
      requestAnimationFrame(drawTable3d);
    } else if (S.eng === "DRUM") {
      $.ctlhint.textContent = "un pad del kit del proyecto";
      const pi = G.PADS.indexOf(P.pad), c = P.pads[pi], both = (k, v) => { c.a[k] = v; c.b[k] = v; };
      const ed = (k, v, end = true) => { if (typeof k === "number") both(k, v); else c[k] = v; G.ENGINES.DRUM.derive(s); persist(); refresh(false); if (end) drawCtl(); };
      $.ctl.replaceChildren(
        grp(el("div", { class: "gp-lab" }, el("b", {}, "PAD"), el("output", {}, G.PAD_NAME[P.pad])),
          el("div", { class: "gp-pads", role: "group", "aria-label": "Pad" }, G.PADS.map((p) => el("button", { type: "button", "aria-pressed": String(P.pad === p), "data-pad": p, onclick: () => { P.pad = p; G.ENGINES.DRUM.derive(s); persist(); S.sel = null; refresh(true); } }, p))),
          el("p", { class: "gp-help" }, "El kit es uno solo y lo comparten todas las pistas DRUM-W.")),
        grp(el("div", { class: "gp-lab" }, el("b", {}, "TABLE A"), el("output", {}, G.WAVE_NAMES[c.ta])), tgrid(c.ta, c.pos / 127, (n) => ed("ta", n)),
          slider("POS", c.pos, 0, 127, 1, (v) => `${Math.round(v / 1.27)} %`, (v, end) => ed("pos", v, end))),
        grp(el("div", { class: "gp-lab" }, el("b", {}, "TABLE B"), el("output", {}, G.WAVE_NAMES[c.tb])), tgrid(c.tb, c.pos / 127, (n) => ed("tb", n), "b"),
          opt("RATIO", c.ratio, G.RATIOS.map(([, n], i) => [i, n]), (v) => ed("ratio", v))),
        grp(opt("STRUCT", c.str, G.STRUCTS.map(([n], i) => [i, n]), (v) => ed("str", v), G.STRUCTS[c.str][2]),
          slider("AMOUNT", c.bamt, 0, 127, 1, (v) => `${Math.round(v / 1.27)} %`, (v, end) => ed("bamt", v, end))),
        grp(slider(`ENV → ${G.DESTS[c.edst]}`, c.eamt, 0, 127, 1, (v) => v === 64 ? "NADA" : `${v > 64 ? "+" : "−"}${Math.round(Math.abs(v - 64) / .63)} %`, (v, end) => ed("eamt", v, end), "Cuánto mueve el golpe (64 es nada)."),
          slider("DECAY DEL ENV", c.edec, 0, 127, 1, (v) => `${Math.round(v / 1.27)} %`, (v, end) => ed("edec", v, end))),
        grp(slider("PITCH", c.a[0], 0, 127, 1, (v) => G.hzTxt(G.dwHz(v)), (v, end) => ed(0, v, end)),
          slider("SWEEP", c.a[1], 0, 127, 1, (v) => v ? `+${G.num(G.dwOct(v)).replace(".", ",")} oct.` : "NO", (v, end) => ed(1, v, end)),
          slider("DECAY", c.a[2], 0, 127, 1, (v) => `${Math.round(G.dwMs(v))} ms`, (v, end) => ed(2, v, end))),
        grp(slider("NOISE", c.a[3], 0, 127, 1, (v) => `${Math.round(v / 1.27)} %`, (v, end) => ed(3, v, end)),
          opt("TYPE", c.type, G.NOISE_TYPES.map(([n], i) => [i, n]), (v) => ed("type", v)),
          slider("CUTOFF", c.a[4], 0, 127, 1, (v) => G.hzTxt(G.dwCut(v)), (v, end) => ed(4, v, end)),
          el("p", { class: "gp-help" }, "BODY y NOISE van a los dos lados del pad (A y B), así MORPH no lo cambia.")),
        grp(opt("CARÁCTER DE GENERAR", P.char, [["limpio", "LIMPIO"], ["sucio", "SUCIO"], ["raro", "RARO"]], async (v) => { P.char = v; persist(); drawCtl(); }, "Cuánto se aleja GENERAR del pad de fábrica."),
          btn("gp-btn ol", `${P.pad} DE FÁBRICA`, () => { P.pads[pi] = G.clone(P.factory[pi]); G.ENGINES.DRUM.derive(s); persist(); refresh(true); toast(`${P.pad} vuelve al de fábrica`); })));
    }
  }

  // ------------------------------------------------------------------ favorites, the header, the bar
  function drawHist() {
    const hh = H(), s = cur();
    $.hpos.replaceChildren(el("b", {}, `${hh.i + 1} / ${hh.list.length}`), "historial");
    $.back.disabled = hh.i <= 0 || S.busy; $.fwd.disabled = hh.i >= hh.list.length - 1 || S.busy;
    const fav = S.favs.some((f) => f.id === s.id); $.star.setAttribute("aria-pressed", String(fav)); $.star.setAttribute("aria-label", fav ? "Sacar de favoritos" : "Agregar a favoritos");
    const list = S.favs.filter((f) => f.eng === S.eng);
    $.favn.textContent = list.length ? `${list.length} en ${G.TABS.find((t) => t[0] === S.eng)[2]}` : "";
    $.favs.replaceChildren(...(list.length ? list.map((f) => el("button", { type: "button", "data-fav": f.id, onclick: () => { const n = G.clone(f.snap); pushSnap(n); toast(`Favorito ${f.name}`); refresh(true); } }, el("b", {}, "★ " + f.name), el("span", {}, f.text)))
      : [el("p", { class: "gp-dim", style: "margin:0" }, "Tocá ★ para guardar la que te guste acá (queda en este navegador); tocala para volver a ella.")]));
  }
  function toggleFav() {
    const s = cur(), i = S.favs.findIndex((f) => f.id === s.id);
    if (i >= 0) { S.favs.splice(i, 1); toast("Sacado de favoritos"); }
    else { const n = S.favs.filter((f) => f.eng === S.eng).length + 1;
      const name = S.eng === "FUNC" ? `${s.params.style} ${n}` : S.eng === "DRUM" ? `${s.params.pad} ${n}` : S.eng === "WAVE" ? `${G.WAVE_NAMES[s.params.cfg.A]}/${G.WAVE_NAMES[s.params.cfg.B]}` : `${S.eng} ${n}`;
      S.favs.unshift({ id: s.id, eng: S.eng, name, text: G.textOf(s), snap: G.clone(s) }); toast(`★ ${name} en favoritos`); }
    persist(); drawHist();
  }
  /* what APLICAR changes of the destination part: { kind: "engine" | "mode", text } or null */
  function change(t = T()) {
    const want = ENG_OF_TAB[S.eng], n = S.track + 1;
    if (!t.engineName) return null;
    if (t.engineName !== want) return { kind: "engine", text: `T${n} toca ${t.engineName}${t.detail ? " (" + t.detail + ")" : ""}. Al aplicar pasa a ${want}${S.eng === "BYTE" || S.eng === "FLOAT" ? " con WAVE en USER" : S.eng === "FUNC" ? " (FORM CUSTOM)" : ""}: su sonido de ${t.engineName} se reemplaza; sus notas, pasos y efectos quedan.` };
    if ((S.eng === "BYTE" || S.eng === "FLOAT") && t.kind !== 4) return { kind: "mode", text: `T${n} toca MATH ${t.detail || t.kindName}. Al aplicar, WAVE pasa de ${t.kindName || "su modo"} a USER con este texto propio (VAR en 0: nada lo muta). El banco sigue ahí: WAVE → ${t.kindName || "BYTE"} lo vuelve a elegir.` };
    if (S.eng === "FUNC" && t.kind === 1 && t.form > 0) return { kind: "mode", text: `T${n} toca la receta ${t.detail.split(" ·")[0]}. Al aplicar, FORM pasa a CUSTOM con este programa y RUN a ${G.RUN_NAMES[cur().params.run ?? 1]}. La receta no se pierde: FORM la vuelve a elegir.` };
    return null;
  }
  function drawDest() {
    const t = T(), c = change(t);
    $.dest.setAttribute("class", "gp-dest" + (c && c.kind === "engine" ? " warn" : ""));
    $.dest.replaceChildren(el("b", {}, `T${S.track + 1}`), el("span", {}, `${t.engineName || "—"}${t.detail ? " · " + t.detail : ""}`, el("i", {}, c ? (c.kind === "engine" ? "cambia de motor" : "cambia de modo") : "destino")));
  }
  function drawBar() {
    const s = cur(), n = S.track + 1;
    $.apply.replaceChildren(`APLICAR → T${n}`, el("small", {}, S.eng === "FUNC" ? `FUNC · RUN ${G.RUN_NAMES[s.params.run ?? 1]}` : S.eng === "DRUM" ? `pad ${s.params.pad} del kit` : ENG_OF_TAB[S.eng] + (S.eng === "WAVE" ? " · perillas" : " · USER")));
    $.send.replaceChildren("ENVIAR", el("small", {}, S.eng === "DRUM" ? "no por USB" : S.dev ? `BYTE · T${n}` : "BYTE · USB"));
    $.send.disabled = S.eng === "DRUM" || S.busy;
    $.send.setAttribute("title", S.eng === "DRUM" ? "El kit de DRUM-W no viaja por USB: ningún comando llega al kit." : "Al BYTE por USB (Web MIDI)");
    $.save.replaceChildren("GUARDAR", el("small", {}, S.eng === "FUNC" || S.eng === "DRUM" ? "en el proyecto" : "en preset"));
    $.apply.disabled = !S.on || S.busy; $.save.disabled = !S.on || S.busy || !env.edSide; $.gen.disabled = S.busy;
    drawDest();
  }
  function drawTabs() {
    $.tabs.replaceChildren(...G.TABS.map(([k, sm, b]) => el("button", { type: "button", "aria-pressed": String(S.eng === k), "data-tab": k, onclick: () => { S.eng = k; S.sel = null; S.edit = false; persist(); refresh(true); drawTabs(); } }, el("small", {}, sm), el("b", {}, b))));
  }

  // ------------------------------------------------------------------ sheets and notices
  let TT = 0;
  function toast(m, ac) { S.lastToast = m; $.toast.textContent = m; $.toast.setAttribute("class", "gp-toast on" + (ac ? " ac" : "")); clearTimeout(TT); TT = setTimeout(() => $.toast.setAttribute("class", "gp-toast"), 2600); }
  function sheet(...kids) { $.pan.replaceChildren(...kids.filter((k) => k != null && k !== false)); $.sheet.hidden = false; $.sheet.removeAttribute?.("hidden"); S.sheetOpen = true;
    const f = $.pan.querySelector?.("button,input"); if (f && f.focus) f.focus(); }
  function closeSheet() { $.sheet.hidden = true; $.sheet.setAttribute("hidden", ""); S.sheetOpen = false; }
  globalThis.document?.addEventListener?.("keydown", (e) => { if (e.key === "Escape" && S.sheetOpen) closeSheet(); });
  const kv = (...pairs) => el("dl", { class: "gp-kv" }, pairs.flatMap(([k, v]) => [el("dt", {}, k), el("dd", {}, v)]));
  function pickTrack() {
    sheet(el("h3", {}, "¿A qué pista?"), el("p", {}, "APLICAR, ENVIAR y GUARDAR van a esta pista. Las que tocan otro motor cambian de motor al aplicar (te avisa antes)."),
      el("div", { class: "gp-trk" }, [0, 1, 2, 3, 4, 5].map((i) => { const t = S.parts[i] || {};
        return el("button", { type: "button", "aria-pressed": String(S.track === i), "data-track": i, onclick: () => { S.track = i; S.edit = false; persist(); closeSheet(); drawBar(); drawEdit(); } },
          el("b", {}, `T${i + 1}`), t.engineName || "—", el("small", {}, (t.detail || "") + (t.engineName && t.engineName !== ENG_OF_TAB[S.eng] ? " · cambia de motor" : ""))); })),
      el("div", { class: "gp-acts" }, el("button", { class: "gp-btn", type: "button", onclick: closeSheet }, "CERRAR")));
  }
  const heardVariant = () => Object.values(msOf()).some((m) => m.solo || m.mute);
  /* the two texts (or knobs) APLICAR / ENVIAR can take: the whole formula, what sounds now */
  function versions() {
    const s = cur(), e = E(), full = G.textOf(s), heard = G.textOf(s, act()), variant = heardVariant();
    return { s, e, full, heard, variant, over: (x) => !!e.limit && x.length > e.limit };
  }
  function choiceSheet(title, warn, intro, what, doIt, label = "APLICAR") {
    const { e, full, heard, variant, over } = versions(), knobsOnly = !e.limit, choices = [];
    if (variant) {
      choices.push(el("button", { class: "gp-btn th", type: "button", "data-choice": "heard", disabled: over(heard), onclick: () => run(() => doIt(false)) }, knobsOnly ? `${label} LO QUE SUENA` : `${label} LO QUE SUENA (${heard.length} car.)`));
      choices.push(el("button", { class: "gp-btn", type: "button", "data-choice": "full", disabled: over(full), onclick: () => run(() => doIt(true)) }, knobsOnly ? `${label} TODO` : `${label} LA FÓRMULA ENTERA (${full.length} car.)`));
    } else choices.push(el("button", { class: "gp-btn th", type: "button", "data-choice": "full", disabled: over(full), onclick: () => run(() => doIt(true)) }, warn ? `${label} IGUAL` : label));
    sheet(el("h3", { class: warn && warn.kind === "engine" ? "ac" : "" }, title), warn ? el("p", {}, warn.text) : null, ...intro,
      variant ? el("p", {}, "Tenés términos en SOLO o MUTE. Podés llevar solo lo que estás escuchando.") : null,
      over(full) ? el("p", { class: "gp-note ac" }, `La fórmula entera tiene ${full.length} caracteres y el límite es ${e.limit}.`) : null,
      what, el("div", { class: "gp-acts" }, ...choices, el("button", { class: "gp-btn", type: "button", onclick: closeSheet }, "CANCELAR")));
  }
  const queda = (s) => S.eng === "WAVE" ? `A ${G.WAVE_NAMES[s.params.cfg.A]}, B ${G.WAVE_NAMES[s.params.cfg.B]}, POS, WARP, AMT, MIX, DETUNE, SUB${s.params.cfg.rate ? ", y el LFO de la pista → SHP (su RATE cambia)" : ""}`
    : S.eng === "DRUM" ? `el pad ${s.params.pad}: tablas, STRUCT, ENV, BODY, NOISE` : S.eng === "FUNC" ? `FUNC CUSTOM con el programa de arriba, RUN ${G.RUN_NAMES[s.params.run ?? 1]}${G.isHand(s) ? "" : `, ROOT ${rootOf(s.params.root)}`}` : `${ENG_OF_TAB[S.eng]} USER con el texto de arriba`;
  /* APLICAR onto the emulator's part: { ok, r } */
  async function applyNow(full) {
    const s = cur(), msg = heardMsg(full), t = S.track;
    const q = msg.knobs ? { type: "gen-apply", track: t, knobs: msg.knobs } : { type: "gen-apply", track: t, text: msg.text, mode: S.eng === "FUNC" ? "FUNC" : S.eng, run: S.eng === "FUNC" ? s.params.run ?? 1 : null, root: msg.root };
    const r = await env.ask(q);
    if (!r.applied) { toast(`No se aplicó: ${r.error}. T${t + 1} sigue como estaba.`, true); return { ok: false, r }; }
    S.applied[t] = s.id;
    await loadParts();
    return { ok: true, r };
  }
  async function apply() {
    if (!S.on) { toast("Prendé el emulador primero (Switch on).", true); return; }
    const { s, full, variant, over } = versions(), c = change();
    const doIt = async (whole) => {
      const { ok } = await applyNow(whole);
      closeSheet();
      if (ok) toast(`Aplicado a T${S.track + 1}${c ? (c.kind === "engine" ? `: ahora es ${ENG_OF_TAB[S.eng]}` : ": cambió de modo") : ""}. Guardá el proyecto para conservarlo.`);
      refresh(false);
    };
    if (!c && !variant && !over(full)) { await doIt(true); return; }
    choiceSheet(c ? (c.kind === "engine" ? "Cambia el motor de la pista" : "Cambia el modo de la pista") : "¿Qué aplicás?", c,
      [S.eng === "DRUM" ? el("p", {}, "El kit es uno solo y lo comparten todas las pistas DRUM-W: este pad cambia en todas.") : null],
      kv(["pista", `T${S.track + 1} · ${T().engineName || "—"}${T().detail ? " · " + T().detail : ""}`], ["queda", queda(s)]), doIt);
  }
  /* ENVIAR: a real BYTE over Web MIDI (formula-dev.js; the link the project manager shares) */
  async function connect() {
    const [X] = await Promise.all([import("./transfer.js")]);
    if (!S.access) S.access = await navigator.requestMIDIAccess({ sysex: true });
    const c = await X.sharedFM1(S.access);
    if (!/BYTE|B1T3/i.test(c.info.version)) throw new Error(`ese aparato tiene ${c.info.version}, no JIANT BYTE`);
    S.dev = { side: c.side, version: c.info.version, bt: c.bluetooth };
    drawBar();
  }
  async function send() {
    if (S.eng === "DRUM") { toast("El kit de DRUM-W no viaja por USB.", true); return; }
    const n = S.track + 1, text = S.eng !== "WAVE";
    const how = text ? "como texto (LYRIC): el BYTE lo compila; si no compila, sigue con el que tenía" : "como perillas (TRACK_PARAM): no hay texto que compilar";
    if (!S.dev) {
      const midi = typeof navigator !== "undefined" && !!navigator.requestMIDIAccess;
      sheet(el("h3", {}, "ENVIAR al BYTE"),
        el("p", {}, midi ? "Conectá el BYTE por USB (o Bluetooth MIDI) y dale permiso al navegador. Es la misma conexión que usa el administrador de proyectos." : "Este navegador no tiene Web MIDI: ENVIAR necesita Chrome o Edge (en el teléfono, Chrome de Android)."),
        kv(["estado", "no conectado"], ["va a", `T${n} del BYTE, ${how}`]),
        el("div", { class: "gp-acts" }, midi ? el("button", { class: "gp-btn th", type: "button", "data-act": "connect", onclick: (ev) => run(async () => { ev.target.textContent = "Buscando el BYTE…"; ev.target.disabled = true;
          try { await connect(); await send(); } catch (e) { closeSheet(); toast(`No se conectó: ${e && e.message || e}`, true); } }) }, "CONECTAR") : null,
          el("button", { class: "gp-btn", type: "button", onclick: closeSheet }, "CANCELAR")));
      return;
    }
    const D = await import("./formula-dev.js");
    const doIt = async (whole) => {
      const s = cur(), msg = heardMsg(whole);
      try {
        if (msg.knobs) { await D.applyKnobsOnDevice(S.dev.side, S.track, msg.knobs); closeSheet(); toast(`El BYTE tiene las perillas de WAVE en T${n}`); return; }
        const chk = await check(msg.text), bk = S.eng === "FLOAT" ? chk.bankFloat : S.eng === "BYTE" ? chk.bankByte : -1;
        const r = await D.applyOnDevice(S.dev.side, S.track, msg.text, S.eng === "FUNC" ? s.params.run ?? 1 : 0, { bank: bk >= 0 ? { float: S.eng === "FLOAT" ? 1 : 0, index: bk } : null, root: S.eng === "FUNC" && !G.isHand(s) ? rootOf(s.params.root) : null });
        closeSheet();
        toast(r.bank != null ? `En el BYTE, T${n}: banco ${r.bank + 1}` : r.text === msg.text ? `Enviado a T${n} del BYTE: lo toca si compila (si no, sigue con el que tenía)` : `Enviado, pero el BYTE tiene "${r.text.slice(0, 40)}…"`, r.text !== msg.text && r.bank == null);
      } catch (e) { closeSheet(); toast(`No se envió: ${e && e.message || e}`, true); }
    };
    choiceSheet("ENVIAR al BYTE", null, [kv(["conectado", `${S.dev.version}${S.dev.bt ? " (Bluetooth)" : " (USB)"}`], ["pista", `T${n} del BYTE (no la del emulador)`], ["cómo", how]),
      el("p", { class: "gp-note" }, "Si en el BYTE esa pista toca otro motor, se cambia como al aplicar acá."),
      el("button", { class: "gp-btn", type: "button", onclick: () => { S.dev = null; closeSheet(); drawBar(); } }, "DESCONECTAR")], null, doIt, "ENVIAR");
  }
  /* GUARDAR: MATH and WAVE in a user preset (UP_STORE: the part's sound); FUNC and DRUM-W in the project */
  async function save() {
    if (!S.on || !env.edSide) { toast("GUARDAR necesita el emulador prendido.", true); return; }
    const side = S.side || (S.side = env.edSide());
    const s = cur(), proj = S.eng === "FUNC" || S.eng === "DRUM";
    const name0 = (S.eng === "FUNC" ? s.params.style || "FUNC" : S.eng === "DRUM" ? `KIT ${s.params.pad}` : S.eng === "WAVE" ? `${G.WAVE_NAMES[s.params.cfg.A]} ${G.WAVE_NAMES[s.params.cfg.B]}` : `${S.eng} GEN`).slice(0, 12);
    const inp = el("input", { type: "text", value: name0, maxlength: "12", "aria-label": proj ? "Nombre del proyecto" : "Nombre del preset", autocapitalize: "characters", autocomplete: "off", spellcheck: "false", "data-name": "" });
    let list = [], slot = 0;
    if (proj) {
      const a = await side.request([95, []], { timeout: 2000 });
      const N = a[1] || 0;
      list = Array.from({ length: N }, (_, i) => { const b = 2 + i * 15; return { n: a[b], used: !!a[b + 1], open: !!(a[b + 2] & 1), name: String.fromCharCode(...a.slice(b + 3, b + 15).filter((c) => c)) }; });
      const o = list.find((p) => p.open && p.used); slot = o ? o.n : (list.find((p) => !p.used) || list[0] || { n: 0 }).n;
      if (o && o.name) inp.value = o.name;
    } else {
      for (const start of [0, 16]) {
        const a = await side.request([16, [start, 16]], { timeout: 2000 });
        let p = 3;
        for (let i = 0; i < a[1]; i++) { const used = a[p]; p += 2; const z = a.indexOf(0, p), nm = String.fromCharCode(...a.slice(p, z < 0 ? a.length : z)); p = (z < 0 ? a.length : z) + 1; list.push({ n: start + i, used: !!used, name: used ? nm : "" }); }
      }
      slot = (list.find((p) => !p.used) || list[0] || { n: 0 }).n;
    }
    const slots = el("div", { class: "gp-slots", role: "group", "aria-label": "Lugar" });
    const drawSlots = () => slots.replaceChildren(...list.map((p) => el("button", { type: "button", "aria-pressed": String(slot === p.n), "data-slot-n": p.n, onclick: () => { slot = p.n; drawSlots(); } },
      el("b", {}, `${proj ? "P" : "U"}${String(p.n + 1).padStart(2, "0")}${p.used ? " ●" : ""}`), el("span", {}, p.used ? p.name || "(sin nombre)" : "vacío"))));
    drawSlots();
    const caveat = S.eng === "FUNC" ? "Los presets de usuario no guardan programas FUNC (el BYTE mismo dice FUNC: SAVE THE PROJECT): el programa vive en el proyecto. Se aplica a la pista y se guarda el proyecto entero."
      : S.eng === "DRUM" ? "El kit se guarda con el proyecto, no con los presets de usuario (lo comparten todas las pistas DRUM-W). Se aplica el pad y se guarda el proyecto entero."
      : S.eng === "WAVE" ? "WAVE se guarda entero en el preset: tablas, POS, WARP, AMT, MIX, DETUNE, SUB y el LFO de la pista (el morph)."
      : "El preset guarda las perillas de MATH (WAVE USER, SEED, VAR, CAOS) pero no el texto propio: el texto vive en el proyecto. Para no perderlo, guardá también el proyecto.";
    const doSave = async (asProject) => {
      if (S.applied[S.track] !== s.id || heardVariant()) { const { ok } = await applyNow(true); if (!ok) return; }
      const nm = (inp.value || name0).toUpperCase().replace(/[^\x20-\x7e]/g, "").slice(0, 12);
      let rc;
      if (asProject) {
        if (!side.pm) throw new Error("este emulador no guarda proyectos");
        const target = proj ? slot : ((list.find((p) => p.open) || {}).n ?? 0);
        [rc] = await side.pm("save", target, nm);
        closeSheet(); toast(rc ? `No se guardó el proyecto (${rc === 3 ? "pará el transporte" : "error " + rc})` : `Proyecto guardado en P${String(target + 1).padStart(2, "0")} · ${nm}`, !!rc);
      } else {
        const sel = await side.request([27, []], { timeout: 1500 });
        await side.request([27, [S.track]], { timeout: 1500 });
        const a = await side.request([19, [slot, ...[...nm].map((c) => c.charCodeAt(0)), 0]], { timeout: 4000 });
        if (sel && sel[0] !== S.track) await side.request([27, [sel[0]]], { timeout: 1500 });
        rc = a && a[1];
        const was = list.find((p) => p.n === slot);
        closeSheet(); toast(rc ? `No se guardó (${rc === 2 ? "la flash" : "rechazado"})` : `Guardado en U${String(slot + 1).padStart(2, "0")} · ${nm}${was && was.used ? " (reemplazó el anterior)" : ""}`, !!rc);
      }
    };
    if (proj && !list.length) { toast("Este emulador no lista proyectos.", true); return; }
    sheet(el("h3", {}, proj ? "GUARDAR en el proyecto" : "GUARDAR en preset"), el("p", { class: proj || S.eng !== "WAVE" ? "gp-note ac" : "" }, caveat),
      el("div", { class: "gp-lab" }, el("b", {}, "NOMBRE")), inp,
      el("div", { class: "gp-lab", style: "margin-top:10px" }, el("b", {}, "LUGAR"), el("output", {}, "● ocupado")), slots,
      el("p", { class: "gp-note" }, `Lo que se guarda es lo que toca T${S.track + 1} del emulador${S.applied[S.track] === s.id ? "" : ": primero se aplica esta"}.`),
      el("div", { class: "gp-acts" }, el("button", { class: "gp-btn th", type: "button", "data-choice": "save", onclick: () => run(() => doSave(proj)) }, "GUARDAR"),
        !proj && S.eng !== "WAVE" ? el("button", { class: "gp-btn", type: "button", "data-choice": "save-project", onclick: () => run(() => doSave(true)) }, "GUARDAR EL PROYECTO (con el texto)") : null,
        el("button", { class: "gp-btn", type: "button", onclick: closeSheet }, "CANCELAR")));
  }

  // ------------------------------------------------------------------ putting it together
  function refresh(all) {
    const s = cur(), ms = msOf();
    for (const k of Object.keys(ms)) if (!s.terms.some((t) => t.slot === k)) delete ms[k];
    drawFormula(); drawTerms(); drawHist(); drawBar();
    if (all) drawCtl(); else if (S.eng === "WAVE") requestAnimationFrame(drawTable3d);
    previewSoon();
    scopeLoop();
  }
  async function run(fn) {
    if (S.busy) return;
    S.busy = true; drawBar();
    try { await fn(); }
    catch (e) { toast(`Error: ${e && e.message || e}`, true); console.warn("JIANT generador:", e); }
    finally { S.busy = false; drawBar(); drawHist(); }
  }
  $.formula.addEventListener("keydown", (e) => e.stopPropagation());
  load();
  if (S.track < 0) S.track = 0;
  drawTabs(); refresh(true); drawPlay();
  return {
    attach() {
      S.on = true;
      run(async () => {
        await loadParts();
        if (S.track < 0 || !S.parts[S.track]) S.track = Math.max(0, S.parts.findIndex((t) => t.engineName === ENG_OF_TAB[S.eng]));
        /* the snapshots made before the emulator was on: DRUM-W from the project's kit, FUNC at its tempo, every text fitted */
        for (const [k] of G.TABS) {
          const hh = S.hist[k];
          if (hh.list.length === 1 && !hh.fresh) {
            const s0 = hh.list[0];
            if (k === "DRUM" && S.kit && !s0.fromKit) { s0.params.pads = S.kit.map(G.padFromArray); s0.params.factory = S.factory.map(G.padFromArray); s0.fromKit = true; G.ENGINES.DRUM.derive(s0); }
          }
          for (const s of hh.list) if (!G.isHand(s) && G.ENGINES[k].limit) await fit(s);
        }
        persist(); refresh(true);
      });
    },
    refresh: () => run(async () => { await loadParts(); refresh(false); }),
    state: S,
    cur,
  };
}
