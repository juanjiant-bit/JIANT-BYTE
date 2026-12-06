// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Juan Ignacio Antonucci (Juan Jiant)
// (func panel, piano roll) The emulator page's panels in the firmware's look (the screen's HUD: black, the amber of the
// cursor and the playhead, violet label tags, the pixel font of the knob labels), sized for a phone (44 px targets, no
// sideways scroll of the page). The panels' shared CSS and a small element helper.
export const HUD_CSS = `
.hud { --h-acc:#ffc21a; --h-vio:#8f6bff; --h-line:#2a2438; --h-dim:#8c84a6; --h-red:#ff5468; --h-bg:#000; --h-fg:#f2f0f7;
  color:var(--h-fg); font:13px/1.45 "IBM Plex Mono", ui-monospace, Menlo, monospace; padding:2px 0 6px; min-width:0; }
.hud * { box-sizing:border-box; }
.hud-head { display:flex; gap:8px; align-items:center; flex-wrap:wrap; }
.hud-tab { background:var(--h-acc); color:#000; font:16px/1.3 "DotGothic16", monospace; padding:0 8px; border-radius:3px; }
.hud-lab { display:inline-block; background:var(--h-vio); color:#fff; font:12px/18px "DotGothic16", monospace; padding:0 6px; border-radius:2px; }
.hud-dim { color:var(--h-dim); font-size:12px; }
.hud-bad { color:var(--h-red); }
.hud-row { display:flex; flex-wrap:wrap; gap:6px; align-items:center; margin:8px 0; }
.hud-g2 { display:grid; grid-template-columns:repeat(2, minmax(0,1fr)); gap:6px; margin:6px 0; }
.hud-g3 { display:grid; grid-template-columns:repeat(3, minmax(0,1fr)); gap:6px; margin:6px 0; }
.hud button, .hud select { font:inherit; color:var(--h-fg); background:var(--h-bg); border:1px solid var(--h-line); border-radius:3px; min-height:44px; padding:0 10px; cursor:pointer; }
.hud select { min-height:40px; max-width:100%; }
.hud button.hot { background:var(--h-acc); color:#000; border-color:var(--h-acc); font-weight:600; }
.hud button.vio { background:var(--h-vio); color:#fff; border-color:var(--h-vio); font-weight:600; }
.hud button[aria-pressed="true"] { border-color:var(--h-acc); box-shadow:inset 0 0 0 1px var(--h-acc); }
.hud button:disabled { opacity:.35; cursor:default; }
.hud button:focus-visible, .hud select:focus-visible, .hud textarea:focus-visible { outline:2px solid var(--h-acc); outline-offset:1px; }
.hud-seg { display:flex; border:1px solid var(--h-line); border-radius:3px; overflow:hidden; }
.hud-seg button { flex:1 1 0; border:0; border-radius:0; font:14px "DotGothic16", monospace; min-height:40px; padding:0 4px; }
.hud-seg button[aria-pressed="true"] { background:var(--h-fg); color:#000; box-shadow:none; }
.hud-val { font:20px/1.2 "DotGothic16", monospace; }
.hud-scroll { overflow-x:auto; -webkit-overflow-scrolling:touch; }
`;
export function useCss(id, css) {
  if (typeof document === "undefined" || document.getElementById(id)) return;
  const st = document.createElement("style"); st.id = id; st.textContent = css; document.head.append(st);
}
export const h = (tag, attrs = {}, ...kids) => {
  const e = document.createElement(tag);
  for (const [k, v] of Object.entries(attrs)) {
    if (k.startsWith("on")) e.addEventListener(k.slice(2), v);
    else if (k === "value") e.value = v;
    else if (v === true) e.setAttribute(k, "");
    else if (v !== false && v != null) e.setAttribute(k, v);
  }
  for (const k of kids.flat()) if (k != null && k !== false) e.append(k);
  return e;
};
/* a canvas sized for its box at the device's pixel ratio: its 2D context, scaled to CSS pixels */
export function fitCanvas(c, w, hgt) {
  const d = Math.min(3, globalThis.devicePixelRatio || 1);
  w = Math.max(1, Math.round(w ?? c.clientWidth)); hgt = Math.max(1, Math.round(hgt ?? c.clientHeight));
  if (c.width !== w * d || c.height !== hgt * d) { c.width = w * d; c.height = hgt * d; }
  const x = c.getContext("2d"); x.setTransform(d, 0, 0, d, 0, 0);
  return x;
}
