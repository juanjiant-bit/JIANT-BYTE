// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Juan Ignacio Antonucci (Juan Jiant)
// (generator panel) GENERADOR: the emulator page's formula panel, one generator a formula engine (FUNC, MATH BYTE,
// MATH FLOAT, WAVE, DRUM-W), after the designs Juan approved (phone first: one column, the actions in a bar at the
// bottom; two columns on a wide screen). The words are Rioplatense Spanish, as the designs'.
//   GENERAR     (generator v2, gen2-core.js) FUNC by sections: TIMBRE per part (11 timbres, envelope, filter, WILD),
//               RITMO, MELODÍA, ARMONÍA, a die per row and per section and FIJAR; 12 candidates fitted into the 64
//               instructions by tiers (never a part left out while a tier is left), the best three heard (offline, the
//               JS port of the fvm) and the one farthest from the recent ones kept. MATH BYTE (7 families) and FLOAT (8)
//               within MATH USER's 63 characters. CAOS 0..100, VARIAR 0..100 %, MORPH A <-> B, "10 seguidos" (the
//               diversity check, measured offline). The formula colored term by term, its instruction budget drawn,
//               "En criollo", a card a term (SOLO / MUTE / FIJAR / OTRO). Every text kept is checked by the firmware's
//               compiler (worklet.js formula-check). WAVE and DRUM-W as before (gen-terms.js), knobs not text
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
//   env: { ask(msg) -> reply, preview() -> { analyser, ask }, edSide() -> the editor protocol's side (presets, projects),
//          random() (optional: 0..1, the seeds' source; a test gives a fixed one) }
import { HUD_CSS, useCss, h, fitCanvas } from "./hud.js";
import * as G from "./gen-terms.js";
import { FUNCLIB, FUNCLIB_FAMS, FUNCLIB_EXAMPLES } from "./funclib-help.js";   // (v1.1b12) FUNC's library (tools/gen_funclib_help.py)
const { GEN, FVM } = G;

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
.gp-tabs { display:grid; grid-template-columns:repeat(4, minmax(0,1fr)); gap:4px; margin-bottom:10px; }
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
.gp-lib { border:1px solid var(--line); border-radius:4px; padding:6px 8px; background:#000; font-size:12px; }
.gp-lib h4 { margin:6px 0 2px; font-size:11px; letter-spacing:.1em; color:var(--th); }
.gp-lib button { display:grid; grid-template-columns:minmax(0,1fr) auto; gap:2px 8px; width:100%; text-align:left; background:transparent; border:0; border-bottom:1px dashed var(--line); padding:3px 0; cursor:pointer; }
.gp-lib small { grid-column:1/3; color:var(--dim); }
.gp-lib em { font-style:normal; color:var(--dim); font-size:11px; }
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
.gp-btn.gen { display:flex; flex-direction:column; align-items:center; justify-content:center; gap:0; line-height:1.15; }
.gp-btn.gen span { display:inline-flex; align-items:center; gap:8px; }
.gp-btn.gen small { font-size:11px; font-weight:400; letter-spacing:0; opacity:.8; }
.gp-die { width:20px; height:20px; flex:0 0 auto; display:inline-block; vertical-align:middle; }
.gp-caos { display:grid; grid-template-columns:auto minmax(0,1fr) auto; gap:10px; align-items:center; margin-top:8px; }
.gp-caos b { font:14px "DotGothic16", monospace; color:var(--th); }
.gp-caos output { font:14px "DotGothic16", monospace; min-width:72px; text-align:right; }
.gp-meter2 { display:flex; flex-wrap:wrap; gap:4px 12px; font-size:12px; color:var(--dim); margin-top:6px; }
.gp-meter2 span b { color:var(--ink); font-weight:600; }
.gp-meter2 .bad b { color:var(--ac); }
.gp-budget { display:grid; grid-template-columns:repeat(32, minmax(0,1fr)); gap:2px; margin-top:8px; }
.gp-budget i { height:12px; border-radius:1px; background:var(--raise); border:1px solid var(--line); }
.gp-legend { display:flex; flex-wrap:wrap; gap:4px 12px; font-size:12px; margin-top:6px; }
.gp-legend span { display:inline-flex; align-items:center; gap:5px; }
.gp-legend i { width:10px; height:10px; border-radius:1px; display:inline-block; }
.gp-sec { border:1px solid var(--line); border-radius:6px; padding:10px; background:#000; }
.gp-sec.locked { border-color:var(--ac); box-shadow:inset 3px 0 0 var(--ac); }
.gp-sech { display:flex; align-items:center; gap:6px; margin-bottom:8px; flex-wrap:wrap; }
.gp-sech .gp-tag { margin-right:auto; }
.gp-sbtn { min-height:40px; min-width:40px; padding:0 10px; border:1px solid var(--line); background:var(--raise); border-radius:4px; font-weight:600; font-size:12px; letter-spacing:.05em; display:inline-flex; align-items:center; gap:6px; }
.gp-sbtn.dice { border-color:var(--th); color:var(--th); }
.gp-sbtn[aria-pressed=true] { background:var(--ac); border-color:var(--ac); color:#000; }
.gp-sbtn:disabled { opacity:.35; cursor:default; }
.gp-row { display:grid; grid-template-columns:minmax(0,1fr) 40px; gap:6px; align-items:start; padding:6px 0; border-top:1px solid var(--line); }
.gp-row .gp-lab { margin-bottom:4px; }
.gp-row .gp-lab b { font-size:13px; }
.gp-row .gp-lab output { font:12px "IBM Plex Mono", monospace; white-space:normal; text-align:right; }
.gp-mini { width:40px; height:40px; border:1px solid var(--line); background:var(--raise); border-radius:4px; display:grid; place-items:center; padding:0; color:var(--th); }
.gp-mini:disabled { opacity:.35; }
.gp-opts button.d { font:13px "DotGothic16", monospace; }
.gp-opts button.wild { border-style:dashed; }
.gp-tims { display:grid; grid-template-columns:repeat(4, minmax(0,1fr)); gap:5px; }
.gp-tims button { min-height:52px; padding:3px 2px; border:1px solid var(--line); background:#000; border-radius:4px; display:flex; flex-direction:column; align-items:center; gap:2px; }
.gp-tims canvas { width:100%; height:24px; display:block; }
.gp-tims span { font:12px/1 "DotGothic16", monospace; }
.gp-tims button[aria-pressed=true] { border-color:var(--th); box-shadow:inset 0 0 0 1px var(--th); }
.gp-tims button[aria-pressed=true] span { color:var(--th); }
.gp-ptabs { display:grid; grid-template-columns:repeat(4, minmax(0,1fr)); gap:4px; margin-bottom:8px; }
.gp-ptabs button { min-height:44px; border:1px solid var(--line); background:var(--raise); border-radius:4px; font:13px "DotGothic16", monospace; display:flex; flex-direction:column; align-items:center; justify-content:center; gap:2px; padding:2px; }
.gp-ptabs button small { font:10px/1 "IBM Plex Mono", monospace; color:var(--dim); }
.gp-ptabs button[aria-pressed=true] { border-color:var(--th); color:var(--th); box-shadow:inset 0 -3px 0 var(--th); }
.gp-ptabs button.offp { opacity:.55; }
.gp-ptabs button.lk { border-color:var(--ac); }
.gp-wildlab { display:flex; justify-content:space-between; font-size:11px; color:var(--dim); margin-top:-6px; }
.gp-roll { width:100%; height:46px; display:block; background:#000; border:1px solid var(--line); border-radius:3px; margin-top:6px; }
.gp-step { display:inline-flex; align-items:center; border:1px solid var(--line); border-radius:4px; overflow:hidden; }
.gp-step button { min-width:40px; min-height:40px; border:0; background:var(--raise); font-weight:700; }
.gp-step output { min-width:48px; text-align:center; font:14px "DotGothic16", monospace; }
.gp-kn { display:flex; gap:8px; flex-wrap:wrap; }
.gp-vm { display:grid; gap:10px; }
.gp-slot { display:grid; grid-template-columns:36px minmax(0,1fr) auto; gap:8px; align-items:center; border:1px solid var(--line); border-radius:4px; padding:6px 8px; background:#000; }
.gp-slot b { font:20px "DotGothic16", monospace; color:var(--th); text-align:center; }
.gp-slot span { font-size:12px; white-space:nowrap; overflow:hidden; text-overflow:ellipsis; color:var(--dim); }
.gp-slot span em { font-style:normal; color:var(--ink); }
.gp-mrange { display:grid; grid-template-columns:28px minmax(0,1fr) 28px; align-items:center; gap:6px; }
.gp-mrange b { font:16px "DotGothic16", monospace; text-align:center; color:var(--th); }
.gp-ten { display:grid; grid-template-columns:repeat(2, minmax(0,1fr)); gap:8px; margin-top:8px; }
@container (min-width: 560px) { .gp-ten { grid-template-columns:repeat(5, minmax(0,1fr)); } }
.gp-tc { border:1px solid var(--line); border-radius:4px; background:#000; padding:6px; text-align:left; display:grid; gap:4px; min-height:44px; }
.gp-tc canvas { width:100%; height:54px; display:block; border-radius:2px; background:#05040a; }
.gp-tc .tn { display:flex; justify-content:space-between; gap:6px; align-items:baseline; }
.gp-tc .tn b { font:14px "DotGothic16", monospace; color:var(--th); }
.gp-tc .tn span { font-size:11px; white-space:nowrap; overflow:hidden; text-overflow:ellipsis; }
.gp-tc dl { display:grid; grid-template-columns:auto minmax(0,1fr); gap:0 6px; margin:0; font-size:11px; line-height:1.35; }
.gp-tc dt { color:var(--dim); } .gp-tc dd { margin:0; white-space:nowrap; overflow:hidden; text-overflow:ellipsis; }
.gp-tc.near { border-color:var(--ac); }
.gp-tc.cur { box-shadow:inset 0 0 0 1px var(--th); }
.gp-verdict { font-size:13px; margin:8px 0 0; padding:8px 10px; border-left:3px solid #39ff6a; background:var(--raise); }
.gp-verdict.bad { border-left-color:var(--ac); }
.gp-matrix { display:grid; grid-template-columns:repeat(11, minmax(0,1fr)); gap:1px; margin-top:8px; max-width:250px; font-size:10px; text-align:center; }
.gp-matrix i { aspect-ratio:1; display:block; border-radius:1px; }
.gp-matrix span { color:var(--dim); font-family:"DotGothic16", monospace; }
.gp-strip { position:fixed; left:0; right:0; top:0; z-index:40; display:grid; grid-template-columns:48px minmax(0,1fr) auto; gap:8px; align-items:center;
  padding:calc(6px + env(safe-area-inset-top, 0px)) 16px 6px; background:rgba(0,0,0,.94); border-bottom:1px solid var(--line); backdrop-filter:blur(6px); }
.gp-strip[hidden] { display:none; }
.gp-strip .gp-btn { min-height:44px; }
.gp-strip span { white-space:nowrap; overflow:hidden; text-overflow:ellipsis; }
@container (min-width: 860px) { .gp-strip { display:none; } }
@container (max-width: 600px) { .gp-btn.gen small { display:none; } }
@container (max-width: 400px) { .gp-pads { grid-template-columns:repeat(4, minmax(0,1fr)); } }
@container (max-width: 380px) { .gp-tabs button b { font-size:13px; } .gp-formula { font-size:14px; } .gp-bar .gp-btn { font-size:13px; } }
`;
/* (every .gp-* rule under .gp: the page's own ".stems button" (white) loses to them) */
const CSS = RAW_CSS.replace(/(^|[,{}]\s*)\.gp-/gm, "$1.gp .gp-");
const COLS = ["#39FF6A", "#FF2BD6", "#3FE0FF", "#FFC21A", "#A98BFF", "#FF8A3D", "#9DFFE0", "#FF6B8B"];
const ENG_OF_TAB = { FUNC: "FUNC", BYTE: "MATH", FLOAT: "MATH", WAVE: "WAVE", DRUM: "DRUM-W" };
const STORE = "jiant-byte-gen-v3", STORE_V2 = "jiant-byte-gen-v2", STORE_V1 = "jiant-byte-gen-v1";   // (v3: Phase D, the library's families;
                                                         // v2 and v1, the generators before: their WAVE and DRUM-W kept)
const SEEDS = { FUNC: 31, BYTE: 77, FLOAT: 913, WAVE: 5, DRUM: 3 };
const TH = .2;                                          // ("10 seguidos": two clearly different at this distance or more)

export function mountFunc(root, env) {
  useCss("hud-css", HUD_CSS); useCss("gp-css", CSS);
  for (const ev of ["keydown", "keyup"]) root.addEventListener(ev, (e) => { e.stopPropagation(); if (ev === "keydown" && e.key === "Escape" && S.sheetOpen) closeSheet(); });   // (the page's keys play the emulator)
  const S = { on: false, eng: "BYTE", track: -1, tap: "solo", sel: null, playing: false, favs: [], ms: {}, hist: {}, parts: [], bpm: 120,
              busy: false, prev: null, dev: null, edit: false, applied: {}, checks: new Map(),
              part: "lead", vary: 30, morph: {}, ten: {}, recent: { FUNC: [], BYTE: [], FLOAT: [] }, recentF: { FUNC: [], BYTE: [], FLOAT: [] } };
  const $ = {};
  const el = h;
  /* (SWARM) bt() bn() bh() without a radio: the firmware's simulated swarm (web/emu/bt_sim.h) in both instances (the
     page's and ESCUCHAR's), three devices drifting near and far; the slider holds the first one (the hand over the antenna) */
  function btSwarm() {
    const on = el("input", { type: "checkbox", "data-bt-sim": "", "aria-label": "Enjambre Bluetooth simulado" });
    const hand = el("input", { type: "range", min: "-1", max: "100", value: "-1", "data-bt-hand": "", "aria-label": "Cercanía del primero (-1: deriva)" });
    const info = el("small", { "data-bt-info": "" }, "apagado: bt() bn() bh() dan 0");
    const send = async () => {
      const m = { type: "bt-sim", on: on.checked, seed: 1, hand: +hand.value < 0 ? -1 : Math.round(+hand.value * 327.67) };
      const r = await env.ask(m).catch(() => null);
      if (S.prev) await S.prev.ask(m).catch(() => {});
      info.textContent = !on.checked ? "apagado: bt() bn() bh() dan 0" : r && r.dev ? `${r.dev[4] >>> 16} cerca · el más cercano ${Math.round((r.dev[4] & 0xFFFF) / 327.67)} %${+hand.value < 0 ? "" : " (mano)"}` : "encendido";
    };
    on.onchange = send; hand.oninput = send;
    return el("div", { class: "gp-bt" }, el("h4", {}, "ENJAMBRE BT (SIMULADO)"), el("label", {}, on, " encendido"), el("label", {}, "mano ", hand), info);
  }
  const btn = (cls, label, fn, attrs = {}) => el("button", { type: "button", class: cls, onclick: (e) => run(() => fn(e)), ...attrs }, ...[].concat(label));
  const rnd = () => (((env.random || Math.random)() * 1e9) >>> 0) || 1;   // (a seed: the test gives env.random a fixed series)
  let UIDN = Date.now() % 1e8;
  const newId = () => ++UIDN;
  const v2 = () => S.eng === "FUNC" || S.eng === "BYTE" || S.eng === "FLOAT";

  // ------------------------------------------------------------------ the page
  $.dest = el("button", { class: "gp-dest", type: "button", "aria-label": "Pista de destino", "data-act": "dest", onclick: () => pickTrack() });
  $.tabs = el("nav", { class: "gp-tabs", "aria-label": "Motor" });
  $.scope = el("canvas", { class: "gp-scope", "aria-label": "Osciloscopio" });
  $.play = btn("gp-btn ol", "▶ ESCUCHAR", () => togglePlay(), { "data-act": "play" });
  $.gen = btn("gp-btn th gen", "GENERAR", () => generate(), { "data-act": "gen" });
  $.back = btn("gp-btn", "◀", () => histMove(-1), { "aria-label": "Atrás en el historial", "data-act": "back" });
  $.fwd = btn("gp-btn", "▶", () => histMove(1), { "aria-label": "Adelante en el historial", "data-act": "fwd" });
  $.star = btn("gp-btn gp-star", "★", () => toggleFav(), { "aria-label": "Favorito", "data-act": "star" });
  $.hpos = el("div", { class: "gp-pos" });
  $.caosOut = el("output", {});
  $.caos = el("input", { type: "range", min: 0, max: 100, step: 1, "aria-label": "CAOS: empuja todo de suave a radical", "data-range": "CAOS",
    oninput: (e) => { $.caosOut.textContent = caosTxt(+e.target.value); }, onchange: (e) => run(() => setCaos(+e.target.value)) });
  $.caosRow = el("div", { class: "gp-caos" }, el("b", {}, "CAOS"), $.caos, $.caosOut);
  $.dialect = el("span", { class: "gp-dim" });
  $.formula = el("p", { class: "gp-formula", "data-formula": "" });
  $.meter = el("div", { class: "gp-meter" });
  $.budget = el("div", { "data-budget": "" });
  $.tapmode = el("div", { class: "gp-seg3", role: "group", "aria-label": "Qué hace tocar un término" });
  $.plain = el("div", { class: "gp-plain", role: "status" });
  $.editBox = el("div", { class: "gp-edit" });
  $.terms = el("div", { class: "gp-terms" });
  $.tcount = el("span", { class: "gp-dim" });
  $.ctl = el("div", { class: "gp-ctl" });
  $.ctlhint = el("span", { class: "gp-dim" });
  $.vm = el("section", { class: "gp-card", "aria-label": "Variar y morph" });
  $.ten = el("section", { class: "gp-card", "aria-label": "Diez seguidos" });
  $.favs = el("div", { class: "gp-favs" });
  $.favn = el("span", { class: "gp-dim" });
  $.apply = btn("gp-btn th", "APLICAR", () => apply(), { "data-act": "apply" });
  $.send = btn("gp-btn", "ENVIAR", () => send(), { "data-act": "send" });
  $.save = btn("gp-btn", "GUARDAR", () => save(), { "data-act": "save" });
  $.pan = el("div", { class: "gp-pan", role: "dialog", "aria-modal": "true" });
  $.sheet = el("div", { class: "gp-sheet", hidden: true, onclick: (e) => { if (e.target === $.sheet) closeSheet(); } }, $.pan);
  $.toast = el("div", { class: "gp-toast", role: "status" });
  $.sPlay = btn("gp-btn ol", "▶", () => togglePlay(), { "aria-label": "Escuchar" });
  $.sInfo = el("span", { class: "gp-dim" });
  $.sGen = btn("gp-btn th", "GENERAR", () => generate(), { "aria-label": "Generar" });
  $.strip = el("div", { class: "gp-strip", hidden: true }, $.sPlay, $.sInfo, $.sGen);
  $.player = el("section", { class: "gp-card", "aria-label": "Escuchar y generar" }, $.scope, el("div", { class: "gp-play" }, $.play, $.gen),
    el("div", { class: "gp-hist" }, $.back, $.hpos, $.fwd, $.star), $.caosRow);
  $.ctlCard = el("section", { class: "gp-card", "aria-label": "Cómo se genera" }, el("div", { class: "gp-h" }, el("span", { class: "gp-tag" }, "CÓMO SE GENERA"), $.ctlhint), $.ctl);
  const body = el("div", { class: "gp" },
    el("header", { class: "gp-top" }, el("div", { class: "gp-brand" }, "GENERADOR", el("small", {}, "JIANT BYTE · fórmulas")), $.dest),
    $.tabs,
    el("div", { class: "gp-cols" },
      el("div", { class: "gp-col" },
        $.player,
        el("section", { class: "gp-card", "aria-label": "La fórmula" }, el("div", { class: "gp-h" }, el("span", { class: "gp-tag" }, "LA FÓRMULA"), $.dialect),
          $.formula, $.meter, $.budget, el("div", { class: "gp-taprow" }, el("span", { class: "gp-dim" }, "Tocar un término:"), $.tapmode), $.plain, $.editBox),
        el("section", { class: "gp-card", "aria-label": "Términos" }, el("div", { class: "gp-h" }, el("span", { class: "gp-tag" }, "TÉRMINO POR TÉRMINO"), $.tcount), $.terms)),
      el("div", { class: "gp-col" },
        $.ctlCard, $.vm, $.ten,
        el("section", { class: "gp-card", "aria-label": "Favoritos" }, el("div", { class: "gp-h" }, el("span", { class: "gp-tag ac" }, "★ FAVORITOS"), $.favn), $.favs))),
    el("div", { class: "gp-bar" }, el("div", { class: "in" }, $.apply, $.send, $.save)),
    $.strip, $.sheet, $.toast);
  root.append(body);
  /* (phone) the player out of view while the panel is: a slim strip on top keeps ESCUCHAR and GENERAR at hand */
  if (typeof IntersectionObserver !== "undefined") {
    const vis = { player: true, panel: false };
    const io = new IntersectionObserver((es) => { for (const e of es) { if (e.target === $.player) vis.player = e.isIntersecting || e.boundingClientRect.top > 0; else vis.panel = e.isIntersecting; }
      $.strip.hidden = vis.player || !vis.panel || !v2(); });
    io.observe($.player); io.observe(body);
  }

  // ------------------------------------------------------------------ state: the history, the favorites (this browser)
  const H = () => S.hist[S.eng];
  const cur = () => { const hh = H(); return hh.list[hh.i]; };
  const E = () => G.engOf(cur());
  const msOf = () => { const s = cur(), k = s.eng === "DRUM" ? "DRUM:" + s.params.pad : s.eng; return S.ms[k] || (S.ms[k] = {}); };
  const act = () => G.actFn(cur().terms, msOf());
  const T = () => S.parts[S.track] || { engineName: "", detail: "", kind: 0 };
  function pushSnap(s) { const hh = S.hist[s.eng]; hh.list = hh.list.slice(0, hh.i + 1); hh.list.push(s); if (hh.list.length > 30) hh.list.shift(); hh.i = hh.list.length - 1; persist(); }
  function replaceSnap(s) { const hh = S.hist[s.eng]; hh.list[hh.i] = s; persist(); }
  /* a FUNC snapshot from a plan (gen2-core.js's params): its terms fitted (tiers) */
  function makeFunc(P, how) { const s = { id: newId(), eng: "FUNC", seed: 0, params: P, how, terms: [], notes: [] }; G.ENGINES.FUNC.derive(s); return s; }
  /* a MATH snapshot: a family made with a seed (keep: the locked terms, __fam the family), or one made already (g) */
  function makeMath(eng, P, seed, keep = {}, how = "", avoid = []) { const s = { id: newId(), eng, seed, params: { ...P }, how, avoid, terms: [], notes: [] }; G.ENGINES[eng].gen(s, keep); return s; }
  function mathSnap(eng, P, g, how, seed = 0) { const s = { id: newId(), eng, seed, params: { ...P }, how, terms: [], notes: [] }; G.ENGINES[eng].set(s, g); return s; }
  /* what GENERAR remembers to move away from: the plan's signature (FUNC) or the family, and what was heard */
  function remember(s, f) { const r = S.recent[s.eng]; if (!r || G.isHand(s)) return; r.push(s.eng === "FUNC" ? GEN.sig(s.params) : s.fam); if (r.length > 12) r.shift(); if (f) { const q = S.recentF[s.eng]; q.push(f); if (q.length > 9) q.shift(); } }
  function initSnap(k) {
    const e = G.ENGINES[k], s = { id: newId(), eng: k, seed: SEEDS[k], params: e.defaults(), terms: [], notes: [], how: "el ejemplo" };
    if (k === "DRUM" && S.kit) { s.params.pads = S.kit.map(G.padFromArray); s.params.factory = S.factory.map(G.padFromArray); }
    if (k === "FUNC") { s.params.bpm = S.bpm || 120; s.params.caos = 30; }
    if (k === "WAVE" || k === "DRUM") e.derive(s); else e.gen(s, {});
    return s;
  }
  /* a stored snapshot this generator can take (v1's FUNC, BYTE and FLOAT were another generator's: not) */
  const takes = (s, k) => s && s.eng === k && Array.isArray(s.terms) && (s.hand || k === "WAVE" || k === "DRUM" || (k === "FUNC" ? !!(s.params && s.params.timbre && s.params.ritmo) : !!(s.params && Array.isArray(s.params.fams) && s.fam)));
  const readStore = (k) => { try { return JSON.parse(globalThis.localStorage?.getItem(k) || "null"); } catch (_) { return null; } };
  function load() {
    const d = readStore(STORE), d1 = d ? null : readStore(STORE_V2) || readStore(STORE_V1);
    for (const [k] of G.TABS) {
      const hh = (d && d.hist && d.hist[k]) || (d1 && (k === "WAVE" || k === "DRUM") && d1.hist && d1.hist[k]);
      S.hist[k] = hh && Array.isArray(hh.list) && hh.list.length && hh.list.every((s) => takes(s, k)) ? { list: hh.list, i: Math.max(0, Math.min(hh.i | 0, hh.list.length - 1)) } : { list: [initSnap(k)], i: 0 };
    }
    const dd = d || d1;
    S.favs = dd && Array.isArray(dd.favs) ? dd.favs.filter((f) => f && f.snap && G.ENGINES[f.eng] && takes(f.snap, f.eng)) : [];
    if (dd && G.ENGINES[dd.eng] && G.TABS.some(([k]) => k === dd.eng)) S.eng = dd.eng;   // (v1.4a1: FUNC retired, its tab gone)
    if (dd && ["solo", "mute", "lock"].includes(dd.tap)) S.tap = dd.tap;
    if (dd && dd.track >= 0 && dd.track < 6) S.track = dd.track;
    if (d && d.vary >= 0 && d.vary <= 100) S.vary = d.vary;
  }
  let saveT = 0;
  function persist() {
    clearTimeout(saveT);
    saveT = setTimeout(() => {
      try { globalThis.localStorage?.setItem(STORE, JSON.stringify({ hist: S.hist, favs: S.favs.slice(0, 40), eng: S.eng, tap: S.tap, track: S.track, vary: S.vary })); } catch (_) {}
    }, 200);
  }

  // ------------------------------------------------------------------ the firmware: checks, the parts
  async function check(text) {
    if (S.checks.has(text)) return S.checks.get(text);
    if (!S.on) {                                       // (the emulator off: the port's word until attach() asks the firmware's)
      const c = FVM.compile(text);
      return { rc: c.rc, error: c.err, func: c.func, float: !c.rc && c.ty === FVM.FT_FIX ? 1 : 0, states: c.nstate, offline: true };
    }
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
  const SECS = Object.keys(GEN.SECTIONS);
  const lockedTerms = (c) => Object.fromEntries(c.terms.filter((t) => t.locked).map((t) => [t.slot, G.clone(t)]));
  /* GENERAR. FUNC: 12 candidates (the locked sections, rows and parts kept), each fitted by tiers, the best three heard
     for 1.5 s and the farthest from the recent ones kept. MATH: candidates of the marked families, each heard, the
     farthest kept. Then the firmware's compiler: a text it refused would be drawn again (it never is: the port is its
     twin). WAVE, DRUM-W: their generators, as before */
  async function generate() {
    const c = cur(), eng = S.eng;
    if (!v2()) {
      const n = G.snapNew(eng, rnd(), G.clone(c.params), G.keepMap(c));
      await fit(n);
      pushSnap(n); const kept = c.terms.filter((t) => t.locked).length;
      toast(kept ? `Generado: ${kept} término${kept > 1 ? "s" : ""} fijo${kept > 1 ? "s" : ""} quedaron igual` : "Generado");
      refresh(true); return;
    }
    let s = null, feat = null;
    for (let k = 0; k < 4 && (!s || s.bad); k++) {
      if (eng === "FUNC") {
        const b = GEN.generateFuncNovel(c.params, rnd(), SECS, S.recent.FUNC.slice(-9), S.recentF.FUNC);
        s = makeFunc({ ...b.P, run: c.params.run ?? 1 }, "GENERAR"); feat = b.feat;
      } else {
        const keep = G.isHand(c) ? {} : lockedTerms(c);
        if (!G.isHand(c) && (c.params.famLock || Object.keys(keep).length)) keep.__fam = c.fam;
        const b = GEN.genMathNovel(eng, c.params, rnd(), keep, S.recent[eng].slice(-4), S.recentF[eng]);
        s = mathSnap(eng, c.params, b.g, "GENERAR"); feat = b.f;
      }
      await fit(s);
    }
    if (s.bad) { toast("No salió una que el BYTE tome: probá de nuevo", true); return; }
    pushSnap(s); remember(s, feat);
    if (eng === "FUNC") { const lk = SECS.filter((k) => s.params.locks[k]); toast(lk.length ? `Generado: ${lk.map((k) => GEN.SECTIONS[k]).join(", ")} fijo${lk.length > 1 ? "s" : ""}` : "Generado: todo de nuevo"); }
    else toast(`Generado: ${G.ENGINES[eng].famOf(s)}`);
    refresh(true);
  }
  /* a section's die: n candidates of that section only (its locked rows kept), the rest as it is */
  async function diceSection(sec) {
    const c = cur();
    if (c.params.locks[sec]) { toast(`${GEN.SECTIONS[sec]} está fijo: soltalo para tirar`, true); return; }
    let s = null;
    for (let k = 0; k < 4 && (!s || s.bad); k++) { const b = GEN.generateFunc(c.params, rnd(), [sec], S.recent.FUNC.slice(-6), 8); s = makeFunc(b.P, "dado " + GEN.SECTIONS[sec].toLowerCase()); await fit(s); }
    if (s.bad) { toast("No salió uno que el BYTE tome: probá de nuevo", true); return; }
    pushSnap(s); remember(s);
    toast(`Otro ${GEN.SECTIONS[sec].toLowerCase()}; el resto quedó igual`); refresh(true);
  }
  /* a row's die: that row only (key "*": the whole part of TIMBRE) */
  async function diceRow(sec, key, part) {
    const c = cur(), P = G.clone(c.params), r = GEN.rng(rnd()), w = P.caos / 100;
    if (P.locks[sec]) { toast(`${GEN.SECTIONS[sec]} está fijo`, true); return; }
    if (sec === "timbre") {
      if ((P.partLocks || {})[part]) { toast(`${G.PNAME[part]} está fijo`, true); return; }
      if (key === "*") { const on = P.timbre[part].on; P.timbre[part] = GEN.rollTimbrePart(r, w, part, P.timbre[part]); P.timbre[part].on = on; }
      else { const old = P.timbre[part][key]; for (let k = 0; k < 8 && P.timbre[part][key] === old; k++) P.timbre[part][key] = key === "wild" ? GEN.ROWS.timbre.wild(r, w) : key === "kit" ? GEN.ROWS.timbre.kit(r, w) : GEN.ROWS.timbre[key](r, w, part); }
    } else { const old = P[sec][key]; for (let k = 0; k < 8 && P[sec][key] === old; k++) P[sec][key] = GEN.ROWS[sec][key](r, w); }
    const s = makeFunc(P, "dado"); await fit(s);
    if (s.bad) { toast("Ese dado no entró: probá de nuevo", true); return; }
    pushSnap(s); refresh(true);
  }
  /* a control changed by hand: the same place in the history */
  async function setP(fn, how = "a mano") {
    const c = cur(); if (G.isHand(c)) return;
    const P = G.clone(c.params); fn(P);
    const s = makeFunc(P, how); await fit(s);
    replaceSnap(s); refresh(true);
  }
  async function setMathP(fn) {
    const c = cur(); if (G.isHand(c)) return;
    const P = { ...c.params }; fn(P);
    const keep = lockedTerms(c); if (P.famLock) keep.__fam = c.fam;
    const s = makeMath(c.eng, P, c.seed, keep, "a mano"); await fit(s);
    replaceSnap(s); refresh(true);
  }
  function caosTxt(v) { return v < 25 ? `suave ${v}` : v < 60 ? `medio ${v}` : v < 85 ? `fuerte ${v}` : `WILD ${v}`; }
  async function setCaos(v) {
    if (G.isHand(cur())) { toast("Escrita a mano: CAOS empuja lo que genere de ahora en más", true); return; }
    if (S.eng === "FUNC") await setP((P) => { P.caos = v; }, "CAOS"); else await setMathP((P) => { P.caos = v; });
    toast(`CAOS ${v}: empuja lo que tiren los dados de ahora en más`);
  }
  /* OTRO on a term. FUNC: a part's whole TIMBRE (its die), a definition's section; MATH: that slot made again from the
     same family, the rest as it is; WAVE, DRUM-W: as before */
  async function regenOne(slot) {
    const c = cur();
    if (S.eng === "FUNC") { const t = c.terms.find((x) => x.slot === slot); if (!t) return; if (t.kind === "voz") await diceRow("timbre", "*", slot); else await diceSection(t.sec); return; }
    if (S.eng === "BYTE" || S.eng === "FLOAT") {
      const name = (c.terms.find((t) => t.slot === slot) || { name: slot }).name.toLowerCase();
      for (let k = 0; k < 4; k++) {
        const r = GEN.regenMathTerm(S.eng, { fam: c.fam, P: c.params, terms: c.terms, text: G.textOf(c) }, slot, rnd());
        if (!r) break;
        const n = { ...G.clone(c), id: newId(), terms: r.terms.map((t) => ({ ...t, short: t.short || t.name.toLowerCase() })), how: "OTRO " + name, notes: [] };
        await fit(n);
        if (!n.bad) { pushSnap(n); toast(`Otro ${name}; el resto quedó igual`); refresh(true); return; }
      }
      toast("No salió otro que entre: probá de nuevo", true); return;
    }
    const keep = G.keepMap(c, Object.fromEntries(c.terms.filter((t) => t.slot !== slot).map((t) => [t.slot, 1])));
    let n = null;
    for (let k = 0; k < 40 && (!n || n.notes.length); k++) { n = G.snapNew(S.eng, rnd(), G.clone(c.params), keep); await fit(n); }   // (one that fits as it is: OTRO changes one term only)
    const name = (c.terms.find((t) => t.slot === slot) || { name: slot }).name.toLowerCase();
    if (!n || n.notes.length) { toast(`No entró otro ${name} sin tocar el resto: probá GENERAR o sacá un término`); return; }   // (never one that dropped another term)
    pushSnap(n); toast(`Otro ${name}; el resto quedó igual`); refresh(true);
  }
  function histMove(d) { const hh = H(), i = hh.i + d; if (i < 0 || i >= hh.list.length) return; hh.i = i; S.sel = null; persist(); refresh(true); }

  // ------------------------------------------------------------------ VARIAR (0..100 %) and MORPH A <-> B
  /* FUNC: each unlocked row drawn again with the chance of the percentage (numbers moved part of the way); MATH: each
     unlocked term remade with that chance, the numbers of the others nudged by it */
  async function vary() {
    const c = cur(), amt = S.vary / 100;
    if (S.eng === "FUNC") {
      if (G.isHand(c)) { toast("Escrita a mano: VARIAR necesita una del generador", true); return; }
      let s = null;
      for (let k = 0; k < 4 && (!s || s.bad); k++) { s = makeFunc(GEN.varyFunc(c.params, amt, rnd()), `VARIAR ${S.vary} %`); await fit(s); }
      if (s.bad) { toast("No salió una variación que entre: probá de nuevo", true); return; }
      pushSnap(s);
    } else {
      const text0 = G.textOf(c), snap = { fam: c.fam, P: c.params, terms: c.terms, text: text0 };
      let best = null;
      for (let k = 0; k < 10 && !best; k++) {
        const r = GEN.rng(rnd());
        let terms = c.terms.map((t) => t.locked ? t : r() < amt * .6 ? null : { ...t, d: GEN.varyMathText(t.d, amt, rnd()) });
        terms = terms.map((t, i) => t || ((G.isHand(c) ? null : GEN.regenMathTerm(S.eng, snap, c.terms[i].slot, rnd())) || { terms: c.terms }).terms[i]);
        const n = { ...G.clone(c), id: newId(), terms: G.clone(terms), how: `VARIAR ${S.vary} %`, notes: [] };
        if (G.textOf(n) === text0 && amt > 0) continue;
        await fit(n);
        if (!n.bad) best = n;
      }
      if (!best) { toast("No salió una variación que compile: probá de nuevo", true); return; }
      pushSnap(best);
    }
    toast(`Variada ${S.vary} %`); refresh(true);
  }
  /* the MORPH slots of the tab: A the one playing when first seen, B one generated from it (as the design's example) */
  function morphOf(eng) {
    if (!S.morph[eng]) {
      const a = G.clone(cur()), M = S.morph[eng] = { A: G.isHand(a) && eng === "FUNC" ? null : a, B: null, m: 0 };
      if (M.A && !G.isHand(M.A)) {
        if (eng === "FUNC") M.B = makeFunc({ ...GEN.generateFunc(M.A.params, rnd(), SECS, [GEN.sig(M.A.params)], 12).P, run: M.A.params.run ?? 1 }, "B de ejemplo");
        else M.B = makeMath(eng, M.A.params, rnd(), {}, "B de ejemplo", [M.A.fam]);
      }
    }
    return S.morph[eng];
  }
  /* MORPH at m (0 A .. 1 B). FUNC: every row from A or B by its own threshold, the numbers in between; MATH: the same
     shape, the numbers in between, else the terms crossed (within the 63 characters). commit: the firmware's word */
  async function morphAt(m, commit) {
    const M = morphOf(S.eng); if (!M || !M.A || !M.B) return;
    M.m = m;
    const pc = Math.round(m * 100);
    let s;
    if (S.eng === "FUNC") s = makeFunc(GEN.morphFunc(M.A.params, M.B.params, m), `MORPH ${pc} % de A a B`);
    else {
      const r = GEN.morphMath(S.eng, { text: G.textOf(M.A), terms: M.A.terms }, { text: G.textOf(M.B), terms: M.B.terms }, m, 63);
      const base = G.clone(m < .5 ? M.A : M.B);
      s = { ...base, id: newId(), hand: false, how: `MORPH ${pc} %: ${r.how}`, notes: [], terms: r.terms ? G.clone(r.terms) : [{ slot: "m", name: "MORPH", kind: "voz", d: r.text, op: "|", short: "morph", why: "Las dos fórmulas tienen la misma forma: cada número va de A a B.", pieces: [] }] };
      if (m <= .02 || m >= .98) s = { ...G.clone(m < .5 ? M.A : M.B), id: newId(), how: `MORPH ${pc} %` };
    }
    if (commit) await fit(s);
    const c = cur();
    if (c.how && /^MORPH/.test(c.how)) replaceSnap(s); else pushSnap(s);
    if (commit && s.bad) toast("Ese punto del MORPH no lo toma el BYTE: movelo un poco", true);
    refresh(commit);
  }
  /* "10 seguidos": ten GENERAR in a row as the button makes them (the CAOS and the locks of now), each heard 3 s
     (offline: the JS port of the fvm) and measured; their distances two by two */
  async function tenInARow() {
    const eng = S.eng; if (!v2()) return null;
    const box = S.ten[eng] = { items: [], running: true }; drawTen();
    let P = cur().params; const recent = S.recent[eng].slice(-9), recentF = S.recentF[eng].slice(-9);
    for (let i = 0; i < 10; i++) {
      let s;
      if (eng === "FUNC") { const b = GEN.generateFuncNovel(P, rnd(), SECS, recent.slice(-9), recentF.slice(-9)); P = { ...b.P, run: cur().params.run ?? 1 }; s = makeFunc(P, `10 seguidos #${i + 1}`); recent.push(b.sg); recentF.push(b.feat); }
      else { const b = GEN.genMathNovel(eng, P, rnd(), {}, recent.slice(-4), recentF.slice(-9)); s = mathSnap(eng, P, b.g, `10 seguidos #${i + 1}`); recent.push(s.fam); recentF.push(b.f); }
      await new Promise((r) => setTimeout(r, 0));
      const text = G.textOf(s), f = GEN.features(GEN.render(text, 3, eng === "FUNC" ? { bpm: s.params.bpm, note: 60 + s.params.root } : { bpm: 120, note: 60 }) || new Float32Array(2048));
      f.fam = eng === "FUNC" ? GEN.sig(s.params).split("|")[0] : s.fam;
      box.items.push({ s, f, text });
      if (S.eng === eng) drawTen();
    }
    box.running = false;
    const n = box.items.length, D = Array.from({ length: n }, () => new Array(n).fill(0));
    for (let i = 0; i < n; i++) for (let j = i + 1; j < n; j++) D[i][j] = D[j][i] = GEN.distance(box.items[i].f, box.items[j].f).d;
    box.D = D;
    if (S.eng === eng) drawTen();
    return box;
  }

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
  function drawPlay() { $.play.textContent = S.playing ? "■ PARAR" : "▶ ESCUCHAR"; $.play.setAttribute("aria-pressed", String(S.playing)); $.sPlay.textContent = S.playing ? "■" : "▶"; $.sPlay.setAttribute("aria-pressed", String(S.playing)); }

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
      const s = cur(), e = E(), secs = e.win(null, s), fn = e.make(s, act(), 8000, false, secs);
      drawEnvelope(cv, fn, fn ? secs : 0, 8000, "#ffc21a");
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
  /* the die (drawn: no emoji font needed) */
  function die(n = 5) {
    const d = globalThis.document;
    if (!d || !d.createElementNS) return null;
    const NS = "http://www.w3.org/2000/svg", sv = d.createElementNS(NS, "svg");
    sv.setAttribute("viewBox", "0 0 20 20"); sv.setAttribute("class", "gp-die"); sv.setAttribute("aria-hidden", "true");
    const r = d.createElementNS(NS, "rect"); for (const [k, v] of Object.entries({ x: 1.5, y: 1.5, width: 17, height: 17, rx: 3.5, fill: "none", stroke: "currentColor", "stroke-width": 1.6 })) r.setAttribute(k, v); sv.append(r);
    const P = { 1: [[10, 10]], 2: [[6, 6], [14, 14]], 3: [[6, 6], [10, 10], [14, 14]], 4: [[6, 6], [14, 6], [6, 14], [14, 14]], 5: [[6, 6], [14, 6], [10, 10], [6, 14], [14, 14]], 6: [[6, 5.5], [14, 5.5], [6, 10], [14, 10], [6, 14.5], [14, 14.5]] }[n] || [];
    for (const [x, y] of P) { const c = d.createElementNS(NS, "circle"); c.setAttribute("cx", x); c.setAttribute("cy", y); c.setAttribute("r", 1.7); c.setAttribute("fill", "currentColor"); sv.append(c); }
    return sv;
  }
  /* the instructions a part costs: the program with and without it (the firmware counts the same way; the port's count) */
  function costs(s) {
    const full = FVM.compile(G.textOf(s)), out = [];
    if (s.eng !== "FUNC" || G.isHand(s)) return { full, out: [{ slot: "all", n: full.n }] };
    let rest = full.n;
    for (const t of s.terms.filter((x) => x.kind === "voz")) { const c = FVM.compile(G.textOf(s, (sl) => sl !== t.slot)); const n = c.rc ? 0 : Math.max(0, full.n - c.n); out.push({ slot: t.slot, n }); rest -= n; }
    out.unshift({ slot: "defs", n: Math.max(0, rest) });
    return { full, out };
  }
  /* the meter (characters, instructions, tables, states, voices, locals, stack) and the 64 cells of the budget */
  function drawMeter(s, text) {
    const c = FVM.compile(text), item = (lab, v, max, bad) => el("span", { class: bad ? "bad" : "" }, `${lab} `, el("b", {}, `${v}/${max}`));
    $.meter.setAttribute("class", "gp-meter2");
    if (S.eng === "FUNC") $.meter.replaceChildren(item("car.", text.length, 255, text.length > 255), item("instr.", c.n, 64, !!c.rc), item("tablas", c.npool, 32), item("estados", c.nstate, 2), item("voces", c.voices, 8), item("locales", c.nlocal, 6), item("pila", c.depth, 12));
    else $.meter.replaceChildren(el("span", { class: text.length > 63 ? "bad" : "" }, "MATH USER ", el("b", {}, `${text.length}/63`)), item("instr.", c.n, 64, !!c.rc), item("tablas", c.npool, 32), item("estados", c.nstate, 2, c.nstate > 2), item("pila", c.depth, 12), el("span", {}, S.eng === "BYTE" ? "INT" : "FIX"));
    if (c.rc) $.meter.append(el("span", { class: "bad" }, el("b", {}, `no compila: ${c.err}`)));
    const k = costs(s), grid = el("div", { class: "gp-budget", role: "img", "aria-label": `Presupuesto: ${c.n} de 64 instrucciones` }), leg = el("div", { class: "gp-legend" });
    let i = 0; const fill = (n, col) => { for (let j = 0; j < n && i < 64; j++, i++) grid.append(el("i", { style: `background:${col};border-color:${col}` })); };
    if (S.eng === "FUNC" && !G.isHand(s)) for (const x of k.out) { const col = x.slot === "defs" ? "#8c84a6" : termColor(s, x.slot); fill(x.n, col); leg.append(el("span", {}, el("i", { style: `background:${col}` }), `${x.slot === "defs" ? "relojes y tablas" : G.PNAME[x.slot]} ${x.n}`)); }
    else { fill(c.n, "#ffc21a"); leg.append(el("span", {}, el("i", { style: "background:#ffc21a" }), `la fórmula ${c.n}`)); }
    while (i < 64) { grid.append(el("i")); i++; }
    leg.append(el("span", { class: "gp-dim" }, `libres ${Math.max(0, 64 - c.n)}`));
    $.budget.replaceChildren(grid, leg);
    $.sInfo.textContent = `${S.eng} · ${G.isHand(s) ? "a mano" : E().famOf(s)} · ${text.length} car. · ${c.n}/64`;
  }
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
    if (e.limit) drawMeter(s, text);
    else { $.meter.setAttribute("class", "gp-meter"); $.meter.replaceChildren(el("span", {}, S.eng === "WAVE" ? "WAVE: 16 tablas, 128 puntos, hasta 8 cuadros" : `DRUM-W · pad ${s.params.pad}`), el("span", {}, "perillas, no texto")); $.budget.replaceChildren(); }
    const notes = [...(s.notes || [])];
    if (s.warn) notes.push(s.warn);
    if (e.limit && text.length > e.limit) notes.push(`Tiene ${text.length} caracteres y ${S.eng === "FUNC" ? "FUNC acepta 255" : "MATH USER acepta 63"}: así no se puede aplicar. Sacá ${S.eng === "FUNC" ? "una parte" : "un término"} o aplicá solo lo que suena.`);
    if (S.eng === "WAVE" || S.eng === "DRUM") notes.push(S.eng === "WAVE" ? "WAVE no lee texto: A y B son dos de las 16 fórmulas de su banco (WAVE_BANK), elegidas con perillas. Las fórmulas de arriba son las del firmware, de solo lectura: el generador elige tablas y perillas, no escribe."
      : "Un pad de DRUM-W toca dos de las mismas 16 fórmulas de WAVE (su TABLE A y B son números de 0 a 15): el generador elige tablas y perillas del pad, no escribe texto.");
    if (S.eng === "DRUM") notes.push("ENVIAR no está en DRUM-W: ningún comando del USB llega al kit (vive en el proyecto). Para llevarlo al BYTE: APLICAR, GUARDAR el proyecto y pasarlo entero con «BYTE ⇄ emulator» (más abajo en la página).");
    if (s.how && !G.isHand(s)) notes.push(`Viene de: ${s.how}.`);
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
    /* (v1.1b12, the owner's mock-up) FUNC's library beside the text: a call's name and ( written at the cursor */
    const lib = S.eng !== "FUNC" ? el("span", {}) : el("details", { class: "gp-lib", "data-lib": "" }, el("summary", {}, `LIBRERÍA FUNC (${FUNCLIB.length})`),
      ...FUNCLIB_FAMS.flatMap((f) => [el("h4", {}, f), ...FUNCLIB.filter((c) => c.fam === f).map((c) =>
        btn("", [el("span", {}, c.sig), el("em", {}, `${c.cost}c${c.state ? ` · ${c.state} st` : ""}${c.line ? " · línea" : ""}`), el("small", {}, c.help)],
          () => { const a = ta.selectionStart ?? ta.value.length; ta.value = ta.value.slice(0, a) + c.name + (c.sig === c.name ? "" : "(") + ta.value.slice(ta.selectionEnd ?? a); ta.focus && ta.focus(); },
          { "data-call": c.name }))]),
      el("h4", {}, "EJEMPLOS · DEFINITIVA (87 BPM, RUN PLAY)"),
      ...FUNCLIB_EXAMPLES.map((x) => btn("", [el("span", {}, x.name), el("small", {}, x.text.slice(0, 60) + "…")], () => { ta.value = x.text; }, { "data-example": x.name })),
      btSwarm());
    $.editBox.replaceChildren(ta, err, lib, el("div", { class: "gp-g2" },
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
    if (S.tap === "lock") run(() => toggleLock(slot)); else toggleMs(slot, S.tap);
    const card = root.querySelector(`[data-slot="${slot}"]`); if (card && card.scrollIntoView) card.scrollIntoView({ block: "nearest", behavior: "smooth" });
  }
  function toggleMs(slot, k) {
    const s = cur(), t = s.terms.find((x) => x.slot === slot), ms = msOf(), m = ms[slot] || (ms[slot] = {});
    if (!t) return;
    if (k === "mute" && t.kind === "def" && t.mute === "") { toast(S.eng === "DRUM" ? `${t.name} es la salida: no se mutea` : `${t.name} define algo que usan los otros: no se mutea ni suena solo`, true); return; }
    if (k === "solo" && t.kind === "def") { toast(`${t.name} define algo que usan los otros: no suena solo. Probá MUTE.`, true); return; }
    m[k] = !m[k]; if (m[k]) m[k === "solo" ? "mute" : "solo"] = false;
    toast(m[k] ? `${k === "solo" ? "SOLO" : "MUTE"} ${t.name}${k === "mute" && t.mute ? " · " + t.mute : ""}` : `${t.name} vuelve a sonar con todo`);
    refresh(false);
  }
  /* FIJAR on a term. FUNC: a part's term locks the part (its TIMBRE), a definition's its section; the others the term */
  async function toggleLock(slot) {
    const c = cur(), t = c.terms.find((x) => x.slot === slot); if (!t) return;
    if (S.eng === "FUNC" && !G.isHand(c)) {
      if (t.kind === "voz") { await setP((P) => { P.partLocks = P.partLocks || {}; P.partLocks[slot] = !P.partLocks[slot]; }); toast(cur().params.partLocks[slot] ? `${G.PNAME[slot]} fijo: los dados no lo tocan` : `${G.PNAME[slot]} suelto`); }
      else { const sec = t.sec; await setP((P) => { P.locks[sec] = !P.locks[sec]; }); toast(cur().params.locks[sec] ? `${GEN.SECTIONS[sec]} fijo` : `${GEN.SECTIONS[sec]} suelto`); }
      return;
    }
    t.locked = !t.locked; persist(); toast(t.locked ? `${t.name} fijo: GENERAR no lo toca` : `${t.name} suelto`); drawFormula(); drawTerms();
  }
  function drawTerms() {
    const s = cur(), e = E(), ms = msOf(), a = act();
    $.tcount.textContent = `${s.terms.length} término${s.terms.length === 1 ? "" : "s"} · ${s.terms.filter((t) => t.locked).length} fijos`;
    $.terms.replaceChildren(...s.terms.map((t) => {
      const col = termColor(s, t.slot), m = ms[t.slot] || {}, cv = el("canvas", { "aria-hidden": "true" });
      const card = el("article", { class: `gp-term${a(t.slot) ? "" : " off"}${S.sel === t.slot ? " sel" : ""}`, "data-slot": t.slot, style: `--c:${col}` },
        el("div", { class: "gp-tt" }, el("div", { class: "gp-nm" }, t.name, el("small", {}, { voz: "suena", mod: "modifica", def: "define" }[t.kind])), cv),
        el("code", {}, G.shown(t)), el("p", { class: "gp-why" }, t.why),
        el("ul", { class: "gp-pieces" }, (t.pieces || []).map(([c, w]) => el("li", {}, el("code", {}, c), el("span", {}, w)))),
        el("div", { class: "gp-tbtn" },
          el("button", { type: "button", "data-term": "solo", "aria-pressed": String(!!m.solo), disabled: t.kind === "def" || G.isHand(s), onclick: () => { S.sel = t.slot; toggleMs(t.slot, "solo"); } }, "SOLO"),
          el("button", { type: "button", class: "mu", "data-term": "mute", "aria-pressed": String(!!m.mute), disabled: (t.kind === "def" && t.mute === "") || G.isHand(s), onclick: () => { S.sel = t.slot; toggleMs(t.slot, "mute"); } }, "MUTE"),
          el("button", { type: "button", "data-term": "lock", "aria-pressed": String(!!t.locked), disabled: G.isHand(s), onclick: () => run(() => toggleLock(t.slot)) }, t.locked ? "FIJO" : "FIJAR"),
          el("button", { type: "button", "data-term": "other", disabled: !!t.locked || G.isHand(s), onclick: () => run(() => regenOne(t.slot)) }, "OTRO")));
      requestAnimationFrame(() => {
        const sr = S.eng === "FLOAT" || S.eng === "WAVE" ? 22050 : 6000, solo = G.actFn(s.terms, { [t.slot]: { solo: true } }), secs = e.win(t, s);
        const fn = t.kind === "def" && S.eng !== "DRUM" ? null : e.make(s, t.kind === "def" ? G.all : solo, sr, S.eng === "DRUM", secs);
        drawEnvelope(cv, fn, fn ? secs : 0, sr, col);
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
  /* ---- generator v2's controls: the sections (FUNC), the families (MATH) */
  const isCode = (x) => /^[A-Z0-9 /+.:#&-]+$/.test(x);
  const pct = (v) => `${Math.round(v * 100)} %`;
  /* a row of choices: [value, name, help]; o.wildFrom: from there on, the wild ones (dashed); o.multi: several */
  function chips(lab, list, val, onPick, o = {}) {
    return el("div", { class: "gp-opts" + (o.multi ? " multi" : ""), role: "group", "aria-label": lab }, list.map(([v, n, help], i) => el("button", { type: "button",
      class: (isCode(String(n)) ? "d" : "") + (o.wildFrom != null && i >= o.wildFrom ? " wild" : ""), title: help || null, "aria-pressed": String(o.multi ? val.includes(v) : val === v),
      "data-opt": `${lab}:${v}`, onclick: () => run(() => onPick(v)) }, String(n))));
  }
  const miniDie = (label, key, fn, n = 3) => el("button", { type: "button", class: "gp-mini", "aria-label": `Dado: ${label.toLowerCase()}`, title: `Dado: ${label.toLowerCase()}`, "data-rowdie": key, onclick: () => run(fn) }, die(n) || "⚂");
  /* a row: its label and what it is now, its choices, a help line, its own die */
  function row(label, out, content, onDie, help, key) {
    return el("div", { class: "gp-row", "data-row": key || label }, el("div", {}, el("div", { class: "gp-lab" }, el("b", {}, label), out != null ? el("output", {}, out) : null), content, help ? el("p", { class: "gp-help" }, help) : null),
      onDie ? miniDie(label, key || label, onDie, (label.length % 6) + 1) : el("span", {}));
  }
  function range(lab, v, min, max, step, fmt, onEnd) {
    const o = el("output", {}, fmt(v));
    return [el("input", { type: "range", min, max, step, value: v, "aria-label": lab, "data-range": lab, oninput: (e) => { o.textContent = fmt(+e.target.value); }, onchange: (e) => run(() => onEnd(+e.target.value)) }), o];
  }
  function stepper(lab, v, lo, hi, on) {
    return el("span", { class: "gp-step" }, el("button", { type: "button", "aria-label": `${lab} menos`, "data-step": `${lab}-`, onclick: () => run(() => on(Math.max(lo, v - 1))) }, "−"),
      el("output", {}, `${lab} ${v}`), el("button", { type: "button", "aria-label": `${lab} más`, "data-step": `${lab}+`, onclick: () => run(() => on(Math.min(hi, v + 1))) }, "+"));
  }
  /* a section's card: its tag, its die, FIJAR */
  function secCard(sec, title, sub, kids) {
    const P = cur().params, locked = !!P.locks[sec];
    return el("section", { class: "gp-sec" + (locked ? " locked" : ""), "aria-label": title, "data-sec": sec },
      el("div", { class: "gp-sech" }, el("span", { class: "gp-tag" }, title),
        el("button", { type: "button", class: "gp-sbtn dice", disabled: locked || null, "data-dice": sec, "aria-label": `Dado de ${title}`, onclick: () => run(() => diceSection(sec)) }, die(5), title),
        el("button", { type: "button", class: "gp-sbtn", "aria-pressed": String(locked), "data-lock": sec, onclick: () => run(() => setP((Q) => { Q.locks[sec] = !Q.locks[sec]; })) }, locked ? "FIJO" : "FIJAR")),
      sub ? el("p", { class: "gp-help", style: "margin:-2px 0 6px" }, sub) : null, ...kids);
  }
  /* the timbres drawn: one cycle, brightness .7, mid WILD (JS of the same shape as the text the generator writes) */
  const fr1 = (x) => x - Math.floor(x), S1 = (x) => Math.sin(2 * Math.PI * x), SAW1 = (x) => 2 * fr1(x) - 1, SQR1 = (x) => fr1(x) < .5 ? 1 : -1;
  const TSHAPE = { SENO: (x) => S1(x + S1(x) * .98), PULSO: (x) => (SQR1(x) - SQR1(x + .355)) * .6, SAW: (x) => (S1(x) + SAW1(x) * .7) * .7, SUPER: (x) => (SAW1(x) + SAW1(x * 1.01 + .3) + SAW1(x * .99 + .6)) * .4,
    FM: (x) => S1(x + S1(x * 3) * 2.5), RUIDO: (x) => S1(x + (Math.sin(x * 9137.3) * 43758.5 % 1) * .5), FOLD: (x) => S1(S1(x) * 4), RING: (x) => S1(x) * S1(x * 5.3), SYNC: (x) => S1(fr1(x) * 3.4), CRUSH: (x) => Math.floor(S1(x) * 3) / 3, "S&H": (x) => SAW1(Math.floor(fr1(x) * 6) / 6) };
  function drawTim(cv, f, col) { const w = cv.clientWidth || 60, hh = cv.clientHeight || 24, x = fitCanvas(cv, w, hh); x.clearRect(0, 0, w, hh); x.strokeStyle = col; x.lineWidth = 1.4; x.beginPath(); for (let i = 0; i <= 64; i++) { const v = f(i / 64), px = i / 64 * w, py = hh / 2 - Math.max(-1, Math.min(1, v)) * (hh / 2 - 2); i ? x.lineTo(px, py) : x.moveTo(px, py); } x.stroke(); }
  const wildFmt = (v) => v < .25 ? `suave ${pct(v)}` : v < .6 ? `medio ${pct(v)}` : v < .85 ? `fuerte ${pct(v)}` : `WILD ${pct(v)}`;
  function timbreCard() {
    const s = cur(), P = s.params, p = S.part, Tp = P.timbre[p], locked = !!(P.partLocks || {})[p], built = s.terms.find((t) => t.slot === p);
    const tabs = el("div", { class: "gp-ptabs", role: "group", "aria-label": "Parte" }, GEN.PARTS.map(([k, n]) => el("button", { type: "button", class: (P.timbre[k].on ? "" : "offp") + ((P.partLocks || {})[k] ? " lk" : ""),
      "aria-pressed": String(S.part === k), "data-part": k, onclick: () => { S.part = k; drawCtl(); } }, n, el("small", {}, P.timbre[k].on ? (P.timbre[k].tim || P.timbre[k].kit) : "calla"))));
    const head = el("div", { class: "gp-sech", style: "margin:4px 0 0" },
      el("button", { type: "button", class: "gp-sbtn", "aria-pressed": String(!Tp.on), "data-parton": p, onclick: () => run(() => setP((Q) => { Q.timbre[p].on = !Q.timbre[p].on; })) }, Tp.on ? "SUENA" : "CALLADA"),
      el("button", { type: "button", class: "gp-sbtn dice", disabled: locked || P.locks.timbre || null, "data-partdie": p, onclick: () => run(() => diceRow("timbre", "*", p)) }, die(4), G.PNAME[p]),
      el("button", { type: "button", class: "gp-sbtn", "aria-pressed": String(locked), "data-partlock": p, onclick: () => run(() => setP((Q) => { Q.partLocks = Q.partLocks || {}; Q.partLocks[p] = !Q.partLocks[p]; })) }, locked ? "FIJA" : "FIJAR PARTE"),
      el("span", { class: "gp-dim", style: "margin-left:auto" }, !Tp.on ? "no suena" : built ? (built.ph ? "fase propia (ph)" : p === "drums" || p === "acordes" ? "helpers" : "note()") : "afuera"));
    const rows = [], die1 = (key) => () => diceRow("timbre", key, p);
    if (p === "drums") rows.push(row("KIT", Tp.kit, chips("KIT", GEN.KITS.map(([k, hh]) => [k, k, hh]), Tp.kit, (v) => setP((Q) => { Q.timbre.drums.kit = v; })), die1("kit"), Object.fromEntries(GEN.KITS)[Tp.kit], "timbre:kit"));
    else {
      const list = p === "acordes" ? GEN.CHORD_TIMS : GEN.TIMBRES.map((t) => t[0]);
      const grid = el("div", { class: "gp-tims", role: "group", "aria-label": "Timbre" }, list.map((k) => {
        const cv = el("canvas", { "aria-hidden": "true" });
        requestAnimationFrame(() => drawTim(cv, TSHAPE[k], Tp.tim === k ? "#ffc21a" : "#5d5675"));
        return el("button", { type: "button", "aria-pressed": String(Tp.tim === k), title: G.TIMB[k][2], "data-opt": `TIMBRE:${k}`, onclick: () => run(() => setP((Q) => { Q.timbre[p].tim = k; })) }, cv, el("span", {}, k));
      }));
      rows.push(row("TIMBRE", G.TIMB[Tp.tim][1], grid, die1("tim"), G.TIMB[Tp.tim][2] + (p !== "acordes" && built && !built.ph ? " · sin fase libre: sale con note()" : ""), "timbre:tim"));
      rows.push(row("ENVOLVENTE", G.ENVTXT[Tp.env], chips("ENVOLVENTE", GEN.ENVS.map(([k, hh]) => [k, k, hh]), Tp.env, (v) => setP((Q) => { Q.timbre[p].env = v; })), die1("env"), null, "timbre:env"));
      if (p !== "acordes") rows.push(row("FILTRO", G.FILTXT[Tp.filt], chips("FILTRO", GEN.FILTS.map(([k, hh]) => [k, k, hh]), Tp.filt, (v) => setP((Q) => { Q.timbre[p].filt = v; })), die1("filt"), Tp.filt === "LP" ? "Usa uno de los 2 estados: si las dos partes tienen fase propia, queda como BARRIDO." : null, "timbre:filt"));
    }
    const [rg, o] = range("WILD", Tp.wild, 0, 1, .01, wildFmt, (v) => setP((Q) => { Q.timbre[p].wild = v; }));
    rows.push(row("WILD", o, el("div", {}, rg, el("div", { class: "gp-wildlab" }, el("span", {}, "suave"), el("span", {}, "radical"))), die1("wild"), "Lleva cada número del timbre de un extremo al otro: índice de FM, pliegues, niveles, desafinación.", "timbre:wild"));
    return secCard("timbre", "TIMBRE", "Por parte: el timbre de verdad, su envolvente y su filtro.", [tabs, head, ...rows]);
  }
  const EUC = new Map();
  function evalEu(st, seed) { const k = st + ":" + seed; if (!EUC.has(k)) { const c = FVM.compile(`eu(${st},${seed})`); EUC.set(k, c.rc ? 0 : FVM.machine(c)({ arr: [], u: [], t: 0 })); } return !!EUC.get(k); }
  /* RITMO: a bar of 16 steps, what each part plays (the same formulas the text has) */
  function rhythmGrid(P) {
    const R = P.ritmo, cv = el("canvas", { class: "gp-roll", style: "height:78px", "aria-label": "Un compás: qué paso toca cada parte" });
    requestAnimationFrame(() => {
      const w = cv.clientWidth || 300, hh = cv.clientHeight || 78, x = fitCanvas(cv, w, hh), rows = [["LEAD", P.melodia.rate], ["BAJO", P.armonia.brate], ["BOMBO"], ["CAJA"], ["HATS"]], rh = hh / rows.length, cw = (w - 46) / 16;
      x.clearRect(0, 0, w, hh); x.font = "10px 'DotGothic16', monospace";
      const gate = (q, salt) => { switch (R.pat) { case "EUCLID": return (q * R.k) % R.n < Math.min(R.k, R.n - 1); case "SINCOPA": return ((q + 1 + (salt + R.seed) % 3) * R.k) % R.n < Math.min(R.k, R.n - 1); case "DENSO": return (FVM.hash((q + R.seed + salt) >>> 0) & 255) < Math.round(R.dens * 256); case "POLI3": return salt ? true : q % 3 < 1; case "POLI5": return salt ? true : (q * 5) % 8 < 5; default: return true; } };
      rows.forEach(([n, rate], ri) => {
        x.fillStyle = "#8c84a6"; x.fillText(n, 2, ri * rh + rh / 2 + 4);
        for (let st = 0; st < 16; st++) {
          let on = false;
          if (rate) { const sp = 4 / rate; if (st % sp === 0) on = gate(Math.floor(st / sp), ri); }
          else if (n === "BOMBO") on = { "4X4": st % 4 === 0, "MEDIO": st % 8 === 0, "3-3-2": st % 6 === 0, "EU": st % 2 === 0 && evalEu(st >> 1, R.seed), "EUK": st % 2 === 0 && ((st >> 1) * R.k) % R.n < Math.min(R.k, R.n - 1) }[R.kick];
          else if (n === "CAJA") on = { "2Y4": st === 4 || st === 12, "EN3": st === 8, "EU": st % 2 === 0 && evalEu(st >> 1, R.seed + 3), "REDOBLE": st > 11, "NO": false }[R.snare];
          else on = { "8VOS": st % 2 === 0, "CONTRA": st % 4 === 2, "16VOS": true, "AZAR": (FVM.hash((st + R.seed) >>> 0) & 3) < 1 + Math.round(R.dens * 2), "NO": false }[R.hat];
          x.fillStyle = on ? (ri < 2 ? "#ffc21a" : "#8f6bff") : "#1a1526";
          x.fillRect(46 + st * cw + 1, ri * rh + 2, Math.max(2, cw - 2), rh - 4);
        }
      });
    });
    return cv;
  }
  function ritmoCard() {
    const P = cur().params, R = P.ritmo, dr = (key) => () => diceRow("ritmo", key);
    const kn = el("div", { class: "gp-kn" }, stepper("k", R.k, 1, 15, (v) => setP((Q) => { Q.ritmo.k = v; })), stepper("n", R.n, 4, 16, (v) => setP((Q) => { Q.ritmo.n = v; })));
    const [drg, dout] = range("DENSIDAD", R.dens, .1, 1, .05, pct, (v) => setP((Q) => { Q.ritmo.dens = v; }));
    const [srg, sout] = range("SWING", R.swing, 0, .6, .05, (v) => v ? pct(v) : "recto", (v) => setP((Q) => { Q.ritmo.swing = v; }));
    return secCard("ritmo", "RITMO", null, [rhythmGrid(P),
      row("PATRÓN", G.rhythmTxt(R), chips("PATRÓN", GEN.PATS.map(([k, hh]) => [k, k, hh]), R.pat, (v) => setP((Q) => { Q.ritmo.pat = v; }), { wildFrom: 3 }), dr("pat"), "Qué pasos tocan el lead y el bajo.", "ritmo:pat"),
      row("EUCLID K/N", `${R.k} en ${R.n}`, kn, dr("k"), "k golpes repartidos en n pasos: (paso*k)%n<k.", "ritmo:k"),
      row("DENSIDAD", dout, drg, dr("dens"), null, "ritmo:dens"),
      row("SWING", sout, srg, dr("swing"), "Atrasa la semicorchea del medio de cada corchea, para todo el programa.", "ritmo:swing"),
      row("BOMBO", R.kick, chips("BOMBO", GEN.KICKS.map(([k, hh]) => [k, k, hh]), R.kick, (v) => setP((Q) => { Q.ritmo.kick = v; }), { wildFrom: 2 }), dr("kick"), null, "ritmo:kick"),
      row("CAJA", R.snare, chips("CAJA", GEN.SNARES.map(([k, hh]) => [k, k, hh]), R.snare, (v) => setP((Q) => { Q.ritmo.snare = v; }), { wildFrom: 3 }), dr("snare"), null, "ritmo:snare"),
      row("HATS", R.hat, chips("HATS", GEN.HATS.map(([k, hh]) => [k, k, hh]), R.hat, (v) => setP((Q) => { Q.ritmo.hat = v; }), { wildFrom: 4 }), dr("hat"), null, "ritmo:hat")]);
  }
  function pianoRoll(P) {
    const cv = el("canvas", { class: "gp-roll", "aria-label": "Las notas de la tabla del lead" });
    requestAnimationFrame(() => {
      const w = cv.clientWidth || 300, hh = cv.clientHeight || 46, x = fitCanvas(cv, w, hh), notes = GEN.melodyNotes(P.melodia, .5), n = notes.length, cw = w / n, top = 22;
      x.clearRect(0, 0, w, hh);
      notes.forEach((v, i) => { const y = hh - 4 - v / top * (hh - 10); x.fillStyle = "#ffc21a"; x.fillRect(i * cw + 2, y, cw - 4, 5); x.fillStyle = "#8c84a6"; x.font = "10px 'IBM Plex Mono', monospace"; if (cw > 30) x.fillText(G.NOTE[(v + P.root) % 12], i * cw + 3, Math.max(10, y - 3)); });
    });
    return cv;
  }
  function melodiaCard() {
    const P = cur().params, M = P.melodia, dm = (key) => () => diceRow("melodia", key);
    return secCard("melodia", "MELODÍA", "El lead: de qué notas, en qué orden, cada cuánto.", [
      row("ESCALA", M.escala, chips("ESCALA", GEN.SCALE_ORDER.map((k) => [k, k]), M.escala, (v) => setP((Q) => { Q.melodia.escala = v; }), { wildFrom: 8 }), dm("escala"), GEN.SCALES[M.escala].map((x) => G.NOTE[(x + P.root) % 12]).join(" "), "melodia:escala"),
      row("ARPEGIO", M.arp, chips("ARPEGIO", GEN.ARPS.map(([k, hh]) => [k, k, hh]), M.arp, (v) => setP((Q) => { Q.melodia.arp = v; }), { wildFrom: 5 }), dm("arp"), Object.fromEntries(GEN.ARPS)[M.arp], "melodia:arp"),
      row("NOTAS", `${M.largo} pasos`, pianoRoll(P), dm("notas"), "El dado de acá tira otras notas con la misma lógica.", "melodia:notas"),
      row("LARGO DEL PATRÓN", `${M.largo} notas`, chips("LARGO", [3, 4, 5, 6, 7, 8].map((k) => [k, String(k)]), M.largo, (v) => setP((Q) => { Q.melodia.largo = v; })), dm("largo"), "3, 5, 6 o 7 contra el compás de 4: polimetría.", "melodia:largo"),
      row("OCTAVAS", M.oct === 1 ? "una" : "dos", chips("OCTAVAS", [[1, "1"], [2, "2"]], M.oct, (v) => setP((Q) => { Q.melodia.oct = v; })), dm("oct"), null, "melodia:oct"),
      row("NOTAS POR TIEMPO", G.RATETXT[M.rate], chips("NOTAS POR TIEMPO", GEN.RATES.map(([k]) => [k, k === .5 ? "1/2" : String(k)]), M.rate, (v) => setP((Q) => { Q.melodia.rate = v; })), dm("rate"), null, "melodia:rate"),
      row("PREGUNTA Y RESPUESTA", M.cyr ? "sí" : "no", chips("PREGUNTA", [[0, "NO"], [1, "SÍ"]], M.cyr, (v) => setP((Q) => { Q.melodia.cyr = v; })), dm("cyr"), "El compás impar pregunta, el par responde con la frase al revés.", "melodia:cyr")]);
  }
  function armoniaCard() {
    const P = cur().params, A = P.armonia, semis = GEN.progSemis(A.prog, P.melodia.escala), da = (key) => () => diceRow("armonia", key);
    const [trg, tout] = range("TEMPO", P.bpm, 70, 170, 1, (v) => `${v} BPM`, (v) => setP((Q) => { Q.bpm = v; }));
    return secCard("armonia", "ARMONÍA", "La progresión y el bajo que la toca.", [
      row("PROGRESIÓN", semis.map((x) => G.NOTE[(x + P.root) % 12]).join(" → "), chips("PROGRESIÓN", GEN.PROGS.map(([k, n]) => [k, n]), A.prog, (v) => setP((Q) => { Q.armonia.prog = v; }), { wildFrom: 7 }), da("prog"), null, "armonia:prog"),
      row("CAMBIA CADA", `${A.cada} tiempos`, chips("CAMBIA CADA", [[2, "2"], [4, "4"], [8, "8"]], A.cada, (v) => setP((Q) => { Q.armonia.cada = v; })), da("cada"), "La frase dura cuatro acordes.", "armonia:cada"),
      row("BAJO", (GEN.BASSES.find((b) => b[0] === A.bajo) || GEN.BASSES[0])[1], chips("BAJO", GEN.BASSES.map(([k, hh]) => [k, k, hh]), A.bajo, (v) => setP((Q) => { Q.armonia.bajo = v; }), { wildFrom: 4 }), da("bajo"), null, "armonia:bajo"),
      row("BAJO: NOTAS POR TIEMPO", G.RATETXT[A.brate], chips("BAJO POR TIEMPO", [[1, "1"], [2, "2"], [4, "4"]], A.brate, (v) => setP((Q) => { Q.armonia.brate = v; })), da("brate"), null, "armonia:brate"),
      row("TÓNICA (la tecla n)", G.NOTE[P.root], chips("TÓNICA (la tecla n)", G.NOTE.map((n, i) => [i, n]), P.root, (v) => setP((Q) => { Q.root = v; })), null, `Al aplicar: ROOT ${rootOf(P.root) >= 0 ? "+" : ""}${rootOf(P.root)} (PLAY y FREE tocan desde C4 más ROOT).`, "armonia:root"),
      row("TEMPO", tout, trg, null, `Para escuchar (el emulador de ESCUCHAR corre a este tempo). Al aplicar manda el del proyecto: ${S.bpm} BPM.`, "armonia:bpm")]);
  }
  function mathCard() {
    const s = cur(), P = s.params, F = G.FAMS[s.eng], fam = F.find((f) => f[0] === s.fam) || F[0];
    const newOne = async (keep, how, avoid) => { let n = null; for (let k = 0; k < 4 && (!n || n.bad); k++) { n = makeMath(s.eng, P, rnd(), keep, how, avoid); await fit(n); } if (n.bad) { toast("No salió una que el BYTE tome: probá de nuevo", true); return; } pushSnap(n); remember(n); refresh(true); };
    return el("section", { class: "gp-sec", "aria-label": "Familia", "data-sec": "familia" },
      el("div", { class: "gp-sech" }, el("span", { class: "gp-tag" }, "FAMILIA"),
        el("button", { type: "button", class: "gp-sbtn dice", "data-dice": "same", onclick: () => run(() => newOne({ __fam: s.fam }, "dado: otra de " + fam[1].toLowerCase())) }, die(3), "OTRA ASÍ"),
        el("button", { type: "button", class: "gp-sbtn dice", "data-dice": "other", onclick: () => run(() => newOne({}, "dado: otra familia", [s.fam, ...S.recent[s.eng].slice(-2)])) }, die(6), "OTRA FAMILIA"),
        el("button", { type: "button", class: "gp-sbtn", "aria-pressed": String(!!P.famLock), "data-lock": "familia", onclick: () => run(() => setMathP((Q) => { Q.famLock = !Q.famLock; })) }, P.famLock ? "FIJA" : "FIJAR")),
      el("p", { class: "gp-help", style: "margin:-2px 0 6px" }, "Familias de verdad distintas, no variaciones de una. GENERAR elige entre las marcadas y no repite las últimas."),
      row("FAMILIAS", `${P.fams.length} de ${F.length}`, el("div", { class: "gp-opts multi", role: "group", "aria-label": "Familias" }, F.map(([k, n, hh]) => el("button", { type: "button", title: hh, "aria-pressed": String(P.fams.includes(k)), "data-fam": k,
        onclick: () => run(() => setMathP((Q) => { Q.fams = Q.fams.includes(k) ? (Q.fams.length > 1 ? Q.fams.filter((x) => x !== k) : Q.fams) : [...Q.fams, k]; })) }, n))), null, `Ahora: ${fam[1]} · ${fam[2]}.`, "familias"),
      row("LÍMITE", "63: MATH USER", el("p", { class: "gp-help", style: "margin:0" }, "MATH USER toma hasta 63 caracteres: todo lo que sale de acá entra en el BYTE tal cual (y si es una del banco, va a su banco)."), null, null, "limite"),
      row("NOTA DEL PREVIEW", ["C3", "C4", "C5"][(P.note || 0) + 1], chips("NOTA DEL PREVIEW", [[-1, "C3"], [0, "C4"], [1, "C5"]], P.note || 0, async (v) => { const c = cur(); c.params.note = v; persist(); refresh(true); }), null, s.eng === "BYTE" ? "En el BYTE la tecla decide la velocidad de t: una octava arriba, el doble de rápido (ritmo incluido)." : null, "nota"));
  }
  function drawCtl() {
    const s = cur(), P = s.params;
    $.ctlCard.hidden = false;
    if (G.isHand(s)) {
      $.ctlhint.textContent = "a mano";
      $.ctl.replaceChildren(el("p", { class: "gp-help" }, "Esta fórmula está escrita a mano: GENERAR vuelve a armar una con estas perillas, desde la última generada."),
        btn("gp-btn ol", "VOLVER AL GENERADOR", () => generate()));
      return;
    }
    if (S.eng === "FUNC") {
      $.ctlhint.textContent = "un dado por fila y por sección";
      $.ctl.replaceChildren(timbreCard(), ritmoCard(), melodiaCard(), armoniaCard(),
        grp(opt("RUN al aplicar", P.run ?? 1, [[0, "TRIG"], [1, "PLAY"], [2, "FREE"]], async (v) => { cur().params.run = v; persist(); drawCtl(); drawBar(); }, ["TRIG: corre desde cada nota (instrumentos, texturas).", "PLAY: sigue al transporte, una voz por pista: la pieza entera.", "FREE: corre sola, con su reloj."][P.run ?? 1])));
    } else if (S.eng === "BYTE" || S.eng === "FLOAT") {
      $.ctlhint.textContent = S.eng === "BYTE" ? "t corre a 8 kHz en C4" : "sobre una nota sostenida";
      $.ctl.replaceChildren(mathCard());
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

  // ------------------------------------------------------------------ the VARIAR / MORPH card and "10 seguidos"
  function drawVm() {
    if (!v2()) { $.vm.hidden = true; return; }
    $.vm.hidden = false;
    const s = cur(), M = morphOf(S.eng), handF = S.eng === "FUNC" && G.isHand(s);
    const vo = el("output", { style: "font:14px 'DotGothic16', monospace; min-width:52px; text-align:right" }, `${S.vary} %`);
    const vb = btn("gp-btn th", `VARIAR ${S.vary} %`, () => vary(), { style: "width:100%", "data-act": "vary", disabled: handF || null });
    const vr = el("input", { type: "range", min: 0, max: 100, step: 5, value: S.vary, "aria-label": "Cuánto variar", "data-range": "VARIAR",
      oninput: (e) => { S.vary = +e.target.value; vo.textContent = `${S.vary} %`; vb.textContent = `VARIAR ${S.vary} %`; }, onchange: () => persist() });
    const desc = (x) => x ? (x.eng === "FUNC" ? `${GEN.sig(x.params).split("|")[0]} · ${GEN.PARTS.filter(([p]) => x.params.timbre[p].on).map(([p]) => p).join(" ")}` : G.isHand(x) ? "a mano" : G.ENGINES[x.eng].famOf(x)) : "vacío";
    const slotEl = (k) => { const x = M[k]; return el("div", { class: "gp-slot" }, el("b", {}, k), el("span", {}, el("em", {}, desc(x)), x ? ` ${G.textOf(x).slice(0, 48)}…` : ""),
      el("button", { type: "button", class: "gp-sbtn", "data-morph": k, disabled: handF || null, onclick: () => { M[k] = G.clone(cur()); M[k].id = newId(); M.m = 0; toast(`${k} ← la que suena`); drawVm(); } }, `${k} ← ESTA`)); };
    const pc = Math.round((M.m || 0) * 100), mo = el("output", { style: "font:14px 'DotGothic16', monospace" }, `${pc} %`);
    const mr = el("input", { type: "range", min: 0, max: 100, step: 1, value: pc, "aria-label": "Morph de A a B", "data-range": "MORPH", disabled: !(M.A && M.B) || null,
      oninput: (e) => { mo.textContent = `${e.target.value} %`; morphAt(+e.target.value / 100, false); }, onchange: (e) => run(() => morphAt(+e.target.value / 100, true)) });
    $.vm.replaceChildren(el("div", { class: "gp-h" }, el("span", { class: "gp-tag" }, "VARIAR"), el("span", { class: "gp-dim" }, "0–20 % matices · 40–70 % otra versión · 100 % casi otra")),
      el("div", { class: "gp-caos" }, el("b", {}, "%"), vr, vo), vb,
      el("div", { class: "gp-h", style: "margin-top:14px" }, el("span", { class: "gp-tag" }, "MORPH A–B"), mo),
      el("div", { class: "gp-vm" }, slotEl("A"), slotEl("B"), el("div", { class: "gp-mrange" }, el("b", {}, "A"), mr, el("b", {}, "B")),
        el("p", { class: "gp-help", style: "margin:0" }, S.eng === "FUNC" ? "Cada fila de las secciones viene de A o de B según dónde esté la perilla; los números (WILD, swing, CAOS) pasan por el medio." : "Si las dos tienen la misma forma, cada número va de A a B; si no, se cruzan sus términos (siempre dentro de los 63 caracteres).")));
  }
  function drawSpec(cv, spec) {
    const w = cv.clientWidth || 100, hh = cv.clientHeight || 54, x = fitCanvas(cv, w, hh); x.fillStyle = "#05040a"; x.fillRect(0, 0, w, hh); if (!spec || !spec.length) return;
    let mx = 1e-9; for (const c of spec) for (const v of c) mx = Math.max(mx, v);
    const cw = w / spec.length, bh = hh / 48;
    spec.forEach((col, i) => col.forEach((v, b) => { const a = Math.pow(v / mx, .45); if (a < .05) return; x.fillStyle = `rgba(255,194,26,${a.toFixed(3)})`; x.fillRect(i * cw, hh - (b + 1) * bh, Math.ceil(cw), Math.ceil(bh)); }));
  }
  const comma = (x) => String(x).replace(".", ",");
  function drawTen() {
    if (!v2()) { $.ten.hidden = true; return; }
    $.ten.hidden = false;
    const Tn = S.ten[S.eng];
    $.ten.replaceChildren(el("div", { class: "gp-h" }, el("span", { class: "gp-tag ac" }, "10 SEGUIDOS"),
      el("button", { type: "button", class: "gp-btn ol", "data-act": "ten", disabled: (Tn && Tn.running) || null, onclick: () => tenInARow().catch((e) => toast(`Error: ${e && e.message || e}`, true)) }, die(6), Tn && Tn.running ? ` generando ${Tn.items.length}/10…` : " PROBAR 10 GENERAR")),
      el("p", { class: "gp-help", style: "margin-top:0" }, `La prueba de aceptación: 10 GENERAR seguidos, como el botón (con el CAOS y lo fijo de ahora), escuchados 3 s cada uno (fuera de línea, con la copia del fvm en JS). Distancia de 0 a 1: brillo (centroide espectral), golpes por segundo, notas que suenan, ruido y la familia de timbre. Claramente distintas: todas las parejas a ${comma(TH)} o más.`));
    if (!Tn || !Tn.items.length) { $.ten.append(el("p", { class: "gp-dim" }, "Todavía no se probó en este motor.")); return; }
    const grid = el("div", { class: "gp-ten" });
    Tn.items.forEach((it, i) => {
      const near = Tn.D ? Math.min(...Tn.D[i].filter((_, j) => j !== i)) : null, nj = Tn.D ? Tn.D[i].indexOf(near) : -1, cv = el("canvas", { "aria-hidden": "true" });
      grid.append(el("button", { type: "button", class: "gp-tc" + (near != null && near < TH ? " near" : "") + (cur().id === it.s.id ? " cur" : ""), "data-ten": i,
        onclick: () => run(async () => { const n = G.clone(it.s); await fit(n); if (n.bad) { toast("Esa no la toma el BYTE", true); return; } pushSnap(n); refresh(true); if (!S.playing && S.on) await togglePlay(); }) },
        el("div", { class: "tn" }, el("b", {}, `#${i + 1}`), el("span", {}, it.f.fam)), cv,
        el("dl", {}, el("dt", {}, "brillo"), el("dd", {}, `${Math.round(it.f.centroid)} Hz`), el("dt", {}, "golpes"), el("dd", {}, `${comma(it.f.onsets.toFixed(1))}/s`),
          el("dt", {}, "notas"), el("dd", {}, it.f.pcs.length ? it.f.pcs.map((k) => G.NOTE[k]).join(" ") : "—"),
          el("dt", {}, "parecida"), el("dd", {}, near == null ? "…" : `#${nj + 1} a ${comma(near.toFixed(2))}`))));
      requestAnimationFrame(() => drawSpec(cv, it.f.spec));
    });
    $.ten.append(grid);
    if (Tn.D) {
      const pairs = []; for (let i = 0; i < 10; i++) for (let j = i + 1; j < 10; j++) pairs.push(Tn.D[i][j]);
      const mn = Math.min(...pairs), bad = pairs.filter((d) => d < TH).length, mean = pairs.reduce((a, b) => a + b, 0) / pairs.length, fams = new Set(Tn.items.map((x) => x.f.fam)).size;
      $.ten.append(el("p", { class: "gp-verdict" + (bad ? " bad" : ""), "data-verdict": bad ? "bad" : "ok" }, bad ? `${bad} de 45 parejas quedaron cerca (menos de ${comma(TH)}). La más parecida a ${comma(mn.toFixed(2))}.` : `Las 10 son claramente distintas: la pareja más parecida está a ${comma(mn.toFixed(2))} (media ${comma(mean.toFixed(2))}), ${fams} familias de timbre distintas.`));
      const mx = el("div", { class: "gp-matrix", role: "img", "aria-label": "Distancias entre las 10" }, el("span", {}));
      for (let j = 0; j < 10; j++) mx.append(el("span", {}, String(j + 1)));
      for (let i = 0; i < 10; i++) { mx.append(el("span", {}, String(i + 1))); for (let j = 0; j < 10; j++) { const d = Tn.D[i][j], a = i === j ? 0 : Math.min(1, d); mx.append(el("i", { title: i === j ? "" : `#${i + 1} y #${j + 1}: ${d.toFixed(2)}`, style: `background:${i === j ? "transparent" : d < TH ? "#ff5468" : `color-mix(in srgb, #ffc21a ${Math.round(15 + a * 85)}%, #120f1a)`}` })); } }
      $.ten.append(el("div", { class: "gp-h", style: "margin-top:10px;margin-bottom:0" }, el("span", { class: "gp-dim" }, "Distancias (más claro, más distinto; rojo: cerca)")), mx);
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
      const name = G.isHand(s) ? `A MANO ${n}` : v2() ? `${E().famOf(s)} ${n}` : S.eng === "DRUM" ? `${s.params.pad} ${n}` : `${G.WAVE_NAMES[s.params.cfg.A]}/${G.WAVE_NAMES[s.params.cfg.B]}`;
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
    const name0 = (S.eng === "FUNC" ? (G.isHand(s) ? "FUNC" : `${E().famOf(s)} GEN`) : S.eng === "DRUM" ? `KIT ${s.params.pad}` : S.eng === "WAVE" ? `${G.WAVE_NAMES[s.params.cfg.A]} ${G.WAVE_NAMES[s.params.cfg.B]}` : `${S.eng} GEN`).slice(0, 12);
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
    $.caosRow.hidden = !v2();
    if (v2()) { const cv = G.isHand(s) ? 30 : s.params.caos ?? 30; $.caos.value = cv; $.caosOut.textContent = caosTxt(cv); }
    $.gen.replaceChildren(el("span", {}, die(5), "GENERAR"), el("small", {}, S.eng === "FUNC" ? "dado en todo lo suelto" : v2() ? "otra familia o la misma" : "con estas perillas"));
    $.sGen.replaceChildren(die(5) || "", "GENERAR");
    drawFormula(); drawTerms(); drawHist(); drawBar();
    if (all) { drawCtl(); drawVm(); drawTen(); } else if (S.eng === "WAVE") requestAnimationFrame(drawTable3d);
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
    /* (tests) what the buttons do, awaited: the "10 seguidos" check, MORPH at a point, VARIAR */
    tenInARow, morphAt: (m) => run(() => morphAt(m, true)), morphOf,
  };
}
