// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Juan Ignacio Antonucci (Juan Jiant)
// (piano roll) SEQ · piano roll: every sequencer of the open project in the firmware's SEQ look, for a phone as much as
// a computer. The six parts of the part being played (A..D: which one, loaded from the project; SAVE PART writes it
// back), each its steps as a roll (a DRUM-W part as its eight lanes), the song's rows above. A tap on an empty cell
// adds a note to that step (a lane's hit on a drum part), on a note selects it, on the selected note removes it; the
// step's inspector below (TIME, VEL, CHANCE, µTIME, its own LEN, ACCENT, SLIDE, the note up and down). Everything read
// and written with the editor protocol (roll-proto.js: TRACK_STEP with the whole step, SONG, PROJECT, TRACK_PARAM LEN),
// as JIANT Studio does: through the emulator's edport here.
//   const r = mountRoll(detailsElement, env);  r.attach(node);   env: { edSide(node) -> side, transport(on) }
import { HUD_CSS, useCss, h, fitCanvas } from "./hud.js";
import * as R from "./roll-proto.js";

const CSS = `
.ro-song { display:flex; gap:3px; overflow-x:auto; padding:4px 0 8px; min-height:30px; }
.ro-song span { flex:none; font:13px/20px "DotGothic16", monospace; background:#15121f; border-bottom:3px solid var(--h-vio); padding:0 6px; border-radius:2px; }
.ro-song span.on { background:var(--h-acc); color:#000; border-color:#000; }
.ro-tabs { display:flex; gap:4px; overflow-x:auto; margin:4px 0; }
.ro-tabs button { flex:none; font:14px/1.1 "DotGothic16", monospace; min-height:42px; padding:0 9px; }
.ro-tabs button small { display:block; font:10px "IBM Plex Mono", monospace; color:var(--h-dim); }
.ro-tabs button[aria-pressed="true"] { background:var(--h-acc); color:#000; border-color:var(--h-acc); box-shadow:none; }
.ro-tabs button[aria-pressed="true"] small { color:#000; }
.ro-tabs button.empty { opacity:.45; }
.ro-roll { position:relative; display:grid; grid-template-columns:38px minmax(0,1fr); border:1px solid var(--h-line); border-radius:3px; height:min(56vh, 400px); overflow:hidden; background:#000; }
.ro-keys { width:38px; height:100%; display:block; border-right:1px solid var(--h-line); }
.ro-grid { overflow:auto; position:relative; touch-action:pan-x pan-y; -webkit-overflow-scrolling:touch; overscroll-behavior:contain; }
.ro-grid canvas { display:block; }
.ro-ph { position:absolute; top:0; left:0; width:0; pointer-events:none; background:rgba(255,194,26,.22); box-shadow:inset 2px 0 0 var(--h-acc); display:none; }
.ro-empty { position:absolute; left:46px; right:8px; top:40%; padding:10px 12px; background:rgba(11,9,18,.92); border:1px solid var(--h-vio);
  border-radius:3px; font-size:12px; line-height:1.45; color:var(--h-fg); pointer-events:none; }
.ro-empty b { color:var(--h-acc); font:14px "DotGothic16", monospace; display:block; }
.ro-velw { display:grid; grid-template-columns:38px minmax(0,1fr); border:1px solid var(--h-line); border-top:0; border-radius:0 0 3px 3px; }
.ro-vel { overflow:hidden; height:46px; }
.ro-vel canvas { display:block; }
.ro-insp { display:grid; grid-template-columns:repeat(3, minmax(0,1fr)); gap:6px; margin:8px 0; }
.ro-insp > div { background:#000; border:1px solid var(--h-line); border-radius:3px; padding:4px 6px; min-width:0; }
.ro-insp .pm { display:flex; gap:4px; margin-top:4px; }
.ro-insp .pm button { flex:1; min-height:36px; padding:0; }
.ro-insp .hud-seg button { font-size:12px; min-height:36px; }
.ro-insp .hud-val { white-space:nowrap; overflow:hidden; text-overflow:ellipsis; }
.ro-status { font-size:12px; color:var(--h-dim); margin:6px 0; min-height:1.4em; }
.ro-status.bad { color:var(--h-red); }
`;
const ROW = 16, KEYW = 38;

export function mountRoll(root, env) {
  useCss("hud-css", HUD_CSS); useCss("ro-css", CSS);
  for (const ev of ["keydown", "keyup"]) root.addEventListener(ev, (e) => e.stopPropagation());
  const S = { side: null, engines: [], tracks: [], t: 0, steps: {}, len: {}, part: 0, partsUsed: [false, false, false, false], song: null,
              sel: null, cw: (globalThis.innerWidth || 1000) <= 480 ? 22 : 26, ph: null, follow: true, lo: 36, hi: 84, busy: false, playing: false };
  const body = h("div", { class: "hud" });
  const songEl = h("div", { class: "ro-song", "aria-label": "Song rows" }), partTabs = h("div", { class: "ro-tabs", role: "group", "aria-label": "Part" });
  const trkTabs = h("div", { class: "ro-tabs", role: "group", "aria-label": "Track" });
  const keys = h("canvas", { class: "ro-keys" }), grid = h("div", { class: "ro-grid" }), cv = h("canvas", { "aria-label": "Piano roll" });
  const velBox = h("div", { class: "ro-vel" }), velCv = h("canvas", { "aria-label": "Velocity" });
  const phEl = h("div", { class: "ro-ph", "aria-hidden": "true" });
  const emptyEl = h("div", { class: "ro-empty", role: "note", hidden: true }, h("b", {}, "NO NOTES"),
    "Nothing in this part yet: generate a piece (HOME > GEN, OCT+; or RADIO) or load a project (the project manager below), then READ.");
  const insp = h("div", { class: "ro-insp" }), status = h("p", { class: "ro-status", role: "status" });
  const lenVal = h("span", { class: "hud-val" }, "--");
  grid.append(cv, phEl); velBox.append(velCv);
  const btn = (label, fn, cls = "", act = "") => h("button", { type: "button", class: cls, "data-act": act, onclick: () => run(fn) }, label);
  const bPlay = btn("▶ PLAY", () => transport(), "hot", "play");
  body.append(
    h("div", { class: "hud-head" }, h("span", { class: "hud-lab" }, "SONG"), h("span", { class: "hud-dim" }, "the open project's rows: part · bars")),
    songEl,
    h("div", { class: "hud-head" }, h("span", { class: "hud-lab" }, "PART"), h("span", { class: "hud-dim" }, "the one playing; another is loaded to edit it")),
    partTabs, trkTabs,
    h("div", { class: "ro-roll" }, keys, grid, emptyEl),
    h("div", { class: "ro-velw" }, h("span", { class: "hud-dim", style: "font-size:10px;padding:2px" }, "VEL"), velBox),
    insp, status,
    h("div", { class: "hud-g3" },
      h("div", { style: "display:flex;flex-direction:column;align-items:center;justify-content:center;border:1px solid var(--h-line);border-radius:3px" }, h("span", { class: "hud-lab" }, "LEN"), lenVal),
      btn("LEN −", () => setLen(-1), "", "len-"), btn("LEN +", () => setLen(1), "", "len+")),
    h("div", { class: "hud-g3" }, btn("ZOOM −", () => zoom(-1), "", "zoom-"), btn("ZOOM +", () => zoom(1), "", "zoom+"), btn("READ", () => readAll(), "", "read")),
    h("div", { class: "hud-g2" }, btn("SAVE PART", () => savePart(), "vio", "save"), bPlay),
    h("p", { class: "hud-dim" }, "Tap an empty cell: a note there (on a drum part, that lane's hit). Tap a note: select it; again: remove it. A tie holds the note before it. Steps are not written while the song plays (STOP first). SAVE PART keeps the part in the project."));
  root.append(body);

  const say = (m, kind = "") => { status.textContent = m; status.className = "ro-status " + kind; };
  const drum = () => S.tracks[S.t]?.engine === R.ENG_DRUM;
  const steps = () => S.steps[S.t] || [];
  const L = () => S.len[S.t] || 16;
  const RH = () => drum() ? 32 : ROW;            // (a drum part: its eight lanes taller)
  const rows = () => drum() ? R.LANES.length : S.hi - S.lo + 1;
  const rowOf = (note) => S.hi - note;

  // ------------------------------------------------------------------ drawing
  function drawTabs() {
    partTabs.replaceChildren(...[0, 1, 2, 3].map((k) => h("button", { type: "button", "aria-pressed": String(S.part === k), class: S.partsUsed[k] ? "" : "empty", "data-part": k,
      onclick: () => run(() => loadPart(k)) }, "ABCD"[k], h("small", {}, S.partsUsed[k] ? "stored" : "empty"))));
    trkTabs.replaceChildren(...S.tracks.map((t, i) => h("button", { type: "button", "aria-pressed": String(S.t === i), "data-track": i,
      onclick: () => run(() => pickTrack(i)) }, `T${i + 1}`, h("small", {}, S.engines[t.engine] || `ENG ${t.engine}`))));
    songEl.replaceChildren(...(S.song?.rows.length ? S.song.rows.map((r, i) => h("span", { class: S.song.running && S.song.row === i ? "on" : "" }, `${"ABCD"[r.section] || "?"}·${r.bars}`))
      : [h("span", {}, "LOOP · no rows")]));
    bPlay.textContent = S.playing ? "■ STOP" : "▶ PLAY";
    lenVal.textContent = String(L());
  }
  function draw() {
    const n = L(), cw = S.cw, nr = rows(), W = n * cw, H = nr * RH();
    cv.style.width = W + "px"; cv.style.height = H + "px";
    const x = fitCanvas(cv, W, H), st = steps(), isDrum = drum();
    for (let r = 0; r < nr; r++) {
      const note = S.hi - r, black = !isDrum && R.NAMES[note % 12].includes("#");
      x.fillStyle = black ? "#0d0b14" : "#000"; x.fillRect(0, r * RH(), W, RH());
      x.fillStyle = !isDrum && note % 12 === 0 ? "#241f33" : "#15121d"; x.fillRect(0, r * RH() + RH() - 1, W, 1);
    }
    for (let s = 0; s <= n; s++) { x.fillStyle = s % 16 === 0 ? "#6d5aa8" : s % 4 === 0 ? "#2e2842" : "#17141f"; x.fillRect(s * cw, 0, 1, H); }
    if (S.sel) { x.fillStyle = "rgba(255,194,26,.13)"; x.fillRect(S.sel.step * cw, 0, cw, H); }
    x.shadowColor = "#ffc21a";
    if (isDrum) {
      for (let s = 0; s < n; s++) { const p = st[s]; if (!p) continue;
        for (let l = 0; l < 8; l++) if (p.hit >> l & 1) {
          const sel = S.sel && S.sel.step === s && S.sel.lane === l;
          x.shadowBlur = 6; x.fillStyle = sel ? "#fff" : p.acc >> l & 1 ? "#ffc21a" : "#c9952a";
          x.fillRect(s * cw + 3, l * RH() + 3, cw - 6, RH() - 6);
        } }
      /* the notes a drum step plays besides its hits: on the lane they strike, hollow */
      x.shadowBlur = 0; x.strokeStyle = "#ffc21a";
      for (const b of R.bars(st, n)) { const l = laneOf(b.note); x.strokeRect(b.step * cw + 3.5, l * RH() + 3.5, cw - 7, RH() - 7); }
    } else {
      for (const b of R.bars(st, n)) {
        const r = rowOf(b.note); if (r < 0 || r >= nr) continue;
        const sel = S.sel && S.sel.step === b.step && S.sel.note === b.note;
        x.shadowBlur = 6; x.fillStyle = sel ? "#fff" : b.accent ? "#ffd86b" : "#ffc21a";
        x.globalAlpha = sel ? 1 : 0.55 + 0.45 * (b.vel || 96) / 127;
        x.fillRect(b.step * cw + 1, r * RH() + 2, Math.max(4, b.len * cw - 2), RH() - 4);
        x.globalAlpha = 1;
      }
      x.shadowBlur = 0;
    }
    drawKeys(); drawVel(); drawEmpty(); drawPh();
  }
  /* no note in any part read: the hint over the roll */
  function drawEmpty() {
    const any = S.tracks.some((_, t) => S.steps[t] && S.steps[t].slice(0, S.len[t] || 16).some((p) => (p.time === 0 && p.notes.length) || p.hit));
    emptyEl.hidden = !S.tracks.length || any;
  }
  /* the playhead: the selected part's step while it plays (web_play_state, published with the frames), kept in view */
  function drawPh() {
    const p = S.ph, on = p && p.playing && (p.part < 0 || p.part === S.part || !S.partsUsed[p.part]);
    if (!on) { phEl.style.display = "none"; return; }
    const st = p.steps[S.t] ?? 0, x = (st % L()) * S.cw;
    Object.assign(phEl.style, { display: "block", left: x + "px", width: S.cw + "px", height: rows() * RH() + "px" });
    if (S.follow && (x < grid.scrollLeft || x + S.cw > grid.scrollLeft + grid.clientWidth)) grid.scrollLeft = Math.max(0, x - S.cw * 2);
  }
  /* what plays (index.html onPlay): the playhead; the song's part changed: that part read (the steps TRACK_STEP reads
     are the part playing), its row lit */
  let rereading = false;
  async function onPlay(p) {
    const was = S.ph; S.ph = p;
    if (!!p.playing !== S.playing) { S.playing = !!p.playing; drawTabs(); }
    if (S.song && (p.row !== was?.row || p.song !== was?.song)) { S.song.running = p.song; S.song.row = p.row; drawTabs(); }
    if (p.playing && p.part >= 0 && p.part !== S.part && S.side && !rereading && !S.busy) {
      rereading = true; S.part = p.part;
      try { await run(readSteps); } finally { rereading = false; }
      return;
    }
    drawPh();
  }
  function laneOf(n) { const i = R.LANE_NOTE.indexOf(n); if (i >= 0) return i; const m = 36 + ((n - 36) % 12 + 12) % 12; const j = R.LANE_NOTE.indexOf(m); return j >= 0 ? j : 7; }
  function drawKeys() {
    const H = grid.clientHeight, x = fitCanvas(keys, KEYW, H), top = grid.scrollTop, isDrum = drum();
    x.fillStyle = "#000"; x.fillRect(0, 0, KEYW, H);
    x.font = "10px 'IBM Plex Mono', monospace"; x.textBaseline = "middle";
    for (let r = 0; r < rows(); r++) {
      const y = r * RH() - top; if (y < -RH() || y > H) continue;
      if (isDrum) { x.fillStyle = "#c9c2dc"; x.fillText(R.LANES[r].slice(0, 5), 2, y + RH() / 2); continue; }
      const note = S.hi - r, black = R.NAMES[note % 12].includes("#");
      x.fillStyle = black ? "#15121f" : "#000"; x.fillRect(0, y, KEYW, RH());
      if (black) { x.fillStyle = "#2a2438"; x.fillRect(KEYW - 12, y + 3, 12, RH() - 6); }
      if (note % 12 === 0 || note % 12 === 5 || note % 12 === 9) { x.fillStyle = note % 12 === 0 ? "#f2f0f7" : "#8c84a6"; x.fillText(R.noteName(note), 2, y + RH() / 2); }
      x.fillStyle = "#15121d"; x.fillRect(0, y + RH() - 1, KEYW, 1);
    }
  }
  function drawVel() {
    const n = L(), W = n * S.cw, x = fitCanvas(velCv, W, 46), st = steps();
    velCv.style.width = W + "px"; velCv.style.height = "46px";
    x.fillStyle = "#000"; x.fillRect(0, 0, W, 46);
    for (let s = 0; s < n; s++) {
      const p = st[s]; if (!p || p.time !== 0 || (!p.notes.length && !p.hit)) continue;
      const v = p.vel || 96, hh = 40 * v / 127, sel = S.sel && S.sel.step === s;
      x.fillStyle = sel ? "#ffc21a" : "#8f6bff"; x.fillRect(s * S.cw + S.cw / 2 - 3, 44 - hh, 6, hh);
    }
    velBox.scrollLeft = grid.scrollLeft;
  }
  grid.addEventListener("scroll", () => { drawKeys(); velBox.scrollLeft = grid.scrollLeft; }, { passive: true });

  function drawInsp() {
    const p = S.sel && steps()[S.sel.step];
    const box = (lab, val, minus, plus, act) => h("div", {}, h("span", { class: "hud-lab" }, lab), h("div", { class: "hud-val" }, val),
      minus ? h("div", { class: "pm" }, h("button", { type: "button", "data-act": act + "-", disabled: !p, onclick: () => run(minus) }, "−"), h("button", { type: "button", "data-act": act + "+", disabled: !p, onclick: () => run(plus) }, "+")) : null);
    if (!p) { insp.replaceChildren(box("STEP", "--"), box("NOTE", "--"), box("TIME", "--")); return; }
    const w = p.whole || { micro: 0, len: 0 };
    const noteTxt = drum() ? R.LANES[S.sel.lane ?? 0] + (p.notes.length ? " +" + p.notes.map(R.noteName).join(" ") : "") : p.notes.map(R.noteName).join(" ") || "--";
    insp.replaceChildren(
      box("STEP", `${S.sel.step + 1}/${L()}`, () => moveSel(-1), () => moveSel(1), "step"),
      drum() ? box("LANE", noteTxt) : box("NOTE", noteTxt, () => shift(-1), () => shift(1), "note"),
      h("div", {}, h("span", { class: "hud-lab" }, "TIME"), h("div", { class: "hud-seg", style: "margin-top:4px" }, R.TIME.map((t, i) => h("button", { type: "button", "aria-pressed": String(p.time === i), "data-time": i, onclick: () => run(() => edit((q) => { q.time = i; })) }, t)))),
      box("VEL", String(p.vel || 96), () => edit((q) => { q.vel = Math.max(1, (q.vel || 96) - 8); }), () => edit((q) => { q.vel = Math.min(127, (q.vel || 96) + 8); }), "vel"),
      box("CHANCE", p.chance === 101 ? "NEVER" : `${p.chance || 100}%`, () => edit((q) => { q.chance = Math.max(0, (q.chance || 100) - 10); }), () => edit((q) => { q.chance = Math.min(100, (q.chance || 0) + 10); }), "chance"),
      box("µTIME", `${w.micro > 0 ? "+" : ""}${w.micro}`, () => edit((q) => { if (q.whole) q.whole.micro = Math.max(-32, q.whole.micro - 4); }), () => edit((q) => { if (q.whole) q.whole.micro = Math.min(31, q.whole.micro + 4); }), "micro"),
      box("STEP LEN", w.len ? `${w.len}/16` : "GATE", () => edit((q) => { if (q.whole) q.whole.len = Math.max(0, q.whole.len - 2); }), () => edit((q) => { if (q.whole) q.whole.len = Math.min(15, q.whole.len + 2); }), "slen"),
      h("div", {}, h("span", { class: "hud-lab" }, "ACC · SLIDE"), h("div", { class: "pm" },
        h("button", { type: "button", "aria-pressed": String(!!(p.flags & 1)), "data-act": "acc", onclick: () => run(() => edit((q) => { q.flags ^= 1; if (drum()) q.acc ^= q.hit & (1 << (S.sel.lane ?? 0)); })) }, "ACC"),
        h("button", { type: "button", "aria-pressed": String(!!(p.flags & 2)), "data-act": "slide", onclick: () => run(() => edit((q) => { q.flags ^= 2; })) }, "SLIDE"))),
      h("div", {}, h("span", { class: "hud-lab" }, "STEP"), h("div", { class: "pm" }, h("button", { type: "button", "data-act": "clear", onclick: () => run(() => edit((q) => { q.notes = []; q.time = 2; q.hit = 0; q.acc = 0; })) }, "CLEAR"))));
  }
  function renderAll() { drawTabs(); draw(); drawInsp(); }

  // ------------------------------------------------------------------ editing
  async function edit(fn) {
    const p = S.sel && steps()[S.sel.step];
    if (!p) return;
    const q = structuredClone(p);
    fn(q);
    const back = await R.writeStep(S.side, q);
    steps()[S.sel.step] = back;
    const same = JSON.stringify(R.encodeStep(back)) === JSON.stringify(R.encodeStep({ ...q, raw: back.raw }));
    if (!same) say(S.playing ? "Not written: the song is playing (STOP first)." : "The device kept part of it as it was.", "bad"); else say("");
    renderAll();
  }
  async function shift(d) {
    const p = steps()[S.sel.step], n = S.sel.note, to = n + d;
    if (!p || to < 0 || to > 127 || p.notes.includes(to)) return;
    await edit((q) => { q.notes = q.notes.map((v) => v === n ? to : v); });
    S.sel.note = to; if (to > S.hi) S.hi = to; if (to < S.lo) S.lo = to; renderAll();
  }
  function moveSel(d) { const s = (S.sel.step + d + L()) % L(), p = steps()[s]; S.sel = { step: s, note: p?.notes[0], lane: S.sel.lane }; renderAll(); }
  async function tap(px, py) {
    const s = Math.floor(px / S.cw), r = Math.floor(py / RH()), p = steps()[s];
    if (!p || s >= L() || r < 0 || r >= rows()) return;
    if (drum()) {
      const bit = 1 << r, on = !!(p.hit & bit);
      if (on && !(S.sel && S.sel.step === s && S.sel.lane === r)) { S.sel = { step: s, lane: r }; renderAll(); return; }
      S.sel = { step: s, lane: r };
      await edit((q) => { q.hit ^= bit; q.acc &= q.hit; if (q.hit && q.time !== 0) { q.time = 0; q.notes = []; } if (!q.vel) q.vel = 100; });
      return;
    }
    const note = S.hi - r;
    /* a note there, or a tied note reaching there: select; the selected again: remove */
    const hit = R.bars(steps(), L()).find((b) => b.note === note && s >= b.step && s < b.step + Math.max(1, Math.ceil(b.len)));
    if (hit) {
      if (S.sel && S.sel.step === hit.step && S.sel.note === note) {
        S.sel = { step: hit.step };
        await edit((q) => { q.notes = q.notes.filter((v) => v !== note); if (!q.notes.length && !q.hit) q.time = 2; });
      } else { S.sel = { step: hit.step, note }; renderAll(); }
      return;
    }
    if (p.time === 0 && p.notes.length >= 4) { say("Four notes on that step already.", "bad"); return; }
    S.sel = { step: s, note };
    await edit((q) => { if (q.time !== 0) { q.notes = []; q.time = 0; } q.notes = [...q.notes, note]; if (!q.vel) q.vel = 100; });
  }
  /* a tap: a pointer down and up within a few pixels (a drag scrolls the roll) */
  let down = null;
  grid.addEventListener("pointerdown", (e) => { down = { x: e.clientX, y: e.clientY, t: Date.now() }; });
  grid.addEventListener("pointerup", (e) => {
    if (!down || Math.hypot(e.clientX - down.x, e.clientY - down.y) > 8 || Date.now() - down.t > 600) { down = null; return; }
    down = null;
    const b = cv.getBoundingClientRect();
    run(() => tap(e.clientX - b.left, e.clientY - b.top));
  });

  // ------------------------------------------------------------------ reading, the parts, the transport
  async function readTrack(t) {
    S.len[t] = await R.trackLen(S.side, t);
    S.steps[t] = await R.readTrack(S.side, t, 64);
  }
  function fitRange() {
    if (drum()) return;
    const ns = R.bars(steps(), L()).map((b) => b.note);
    const lo = ns.length ? Math.min(...ns) : 48, hi = ns.length ? Math.max(...ns) : 72;
    S.lo = Math.max(0, Math.min(36, lo - 5)); S.hi = Math.min(127, Math.max(84, hi + 5));
  }
  function center() {
    if (drum()) { grid.scrollTop = 0; return; }
    const ns = R.bars(steps(), L()).map((b) => b.note), mid = ns.length ? (Math.min(...ns) + Math.max(...ns)) / 2 : 60;
    grid.scrollTop = Math.max(0, rowOf(Math.round(mid)) * RH() - grid.clientHeight / 2);
  }
  async function pickTrack(i) {
    S.t = i; S.sel = null;
    if (!S.steps[i]) await readTrack(i);
    fitRange(); renderAll(); center();
  }
  async function readSteps() {
    for (let t = 0; t < S.tracks.length; t++) await readTrack(t);
    renderAll();
  }
  async function readAll() {
    say("Reading…");
    const T = await R.tracks(S.side);
    S.tracks = T.tracks;
    if (!S.engines.length) {
      const X = await import("./transfer.js");
      try { S.engines = X.parseInfo(await S.side.request([1, []], { timeout: 1500 })).engines; } catch (_) {}
    }
    S.song = await R.song(S.side); S.playing = S.song.running || S.playing;
    S.partsUsed = await R.parts(S.side);
    S.steps = {}; S.len = {};
    for (let t = 0; t < S.tracks.length; t++) await readTrack(t);
    fitRange(); renderAll(); center();
    say(`${S.tracks.length} parts read: ${S.tracks.map((t, i) => `T${i + 1} ${R.bars(S.steps[i], S.len[i]).length + S.steps[i].slice(0, S.len[i]).reduce((n, s) => n + bitCount(s.hit), 0)}`).join(" · ")} notes`);
  }
  const bitCount = (v) => { let n = 0; for (; v; v &= v - 1) n++; return n; };
  async function loadPart(k) {
    if (k === S.part && S.steps[S.t]) return;
    if (!S.partsUsed[k]) { say(`Part ${"ABCD"[k]} is empty: SAVE PART stores what is here as ${"ABCD"[k]}.`); S.part = k; drawTabs(); return; }
    if (!(await R.loadPart(S.side, k))) throw new Error("PROJECT load: no reply");
    S.part = k; await readAll(); say(`Part ${"ABCD"[k]} loaded: it plays now.`);
  }
  async function savePart() {
    const used = await R.savePart(S.side, S.part);
    S.partsUsed[S.part] = used; drawTabs();
    say(used ? `Saved as part ${"ABCD"[S.part]} of the open project.` : "Not saved.", used ? "" : "bad");
  }
  async function setLen(d) {
    const n = Math.max(1, Math.min(64, L() + d));
    const v = n + 8192, a = await S.side.request([31, [S.t, R.P_SLEN, v & 127, v >> 7]], { timeout: 1500 });
    S.len[S.t] = a ? (a[2] | a[3] << 7) - 8192 : L(); renderAll();
  }
  function zoom(d) { S.cw = Math.max(14, Math.min(48, S.cw + d * 6)); draw(); }
  async function transport() {
    S.playing = !S.playing;
    await env.transport(S.playing);
    try { S.song = await R.song(S.side); } catch (_) {}
    drawTabs();
  }
  async function run(fn) {
    if (S.busy || !S.side) { if (!S.side) say("Switch the emulator on first.", "bad"); return; }
    S.busy = true;
    try { await fn(); } catch (e) { say(`Error: ${e && e.message || e}`, "bad"); console.warn("JIANT piano roll:", e); }
    finally { S.busy = false; }
  }
  addEventListener("resize", () => { if (S.side) draw(); });
  renderAll(); say("Switch the emulator on, then open this panel.");
  return {
    attach(node) {
      S.side = env.edSide(node);
      if (env.onPlay && !S.unplay) S.unplay = env.onPlay((p) => { onPlay(p); });
      setTimeout(() => run(readAll), 300);
    },
    refresh: () => run(readAll),
    state: S,
  };
}
