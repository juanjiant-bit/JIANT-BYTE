// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Juan Ignacio Antonucci (Juan Jiant)
// (the emulator page's bar, after JIANT FM's emu-bar.js) Record and export from the emulator's own page (index.html),
// with the pieces the page already has, nothing of them done again here:
//   ● REC                 the page's recorder tap (window.jiantEmu.tap, worklet.js tapBlock: the stems as MENU > USB STEMS
//                         sends them, T1..T6 and the FX return, and the output as it plays): on stop, a WAV of the output
//                         and a ZIP of the stems (stems.js wavStereo, zipStore)
//   CANCIÓN → STEMS / AUDIO / MIDI
//                         the song (1..6, or the live section as an 8-bar loop) rendered offline from the emulator's own
//                         music (transfer.js backupFile over the page's editor channel, edport): stems.js in a Worker.
//                         STEMS: its ZIP (T1..T6.wav, MIX.wav, T1..T6.mid, SONG.mid); AUDIO: MIX.wav alone (the parts not
//                         rendered); MIDI: SONG.mid (type 1, a track for each part)
//   EXPORTAR PROYECTO     the open project as the Project Manager exports it (pm-byte.js exportItem: a .b1t3 Studio and
//                         the Project Manager open); nothing saved yet: the whole emulator as a .b1t3 with its backup
// The words in Spanish, short. Usage: const bar = mountBar(document.getElementById("emubar"), window.jiantEmu);
// bar.attach(node) once it is on.
import { wavStereo, zipStore, unzipStore } from "./stems.js";
import * as X from "./transfer.js";
import { byteAdapter } from "./pm-byte.js";
import { fileName, stamp } from "./pm.js";

const t = {
  bar: "Grabar y exportar", rec: "REC", recSub: "WAV / STEMS", song: "CANCIÓN", live: "VIVO (8 compases)", songSel: "CANCIÓN: la canción a renderizar",
  stems: "STEMS", audio: "AUDIO", midi: "MIDI", exp: "EXPORTAR PROYECTO", stemsA: "STEMS: los stems de la canción (ZIP: WAV y MIDI)",
  audioA: "AUDIO: la canción en un WAV", midiA: "MIDI: el MIDI de la canción (SONG.mid)", recA: "REC: grabar lo que suena (WAV y stems)",
  expA: "EXPORTAR PROYECTO (.b1t3, se abre en JIANT Studio)", off: "Prendé el emulador primero.", recOn: "Grabando… tocá ● REC otra vez para parar.",
  recDone: (s) => `Grabado ${s}. Descargar:`, wav: "WAV", zip: "STEMS (ZIP)", reading: (p) => `Leyendo la música del emulador… ${p} %`,
  rendering: (s, n, x) => `Renderizando ${x} (${s + 1} / ${n})…`, done: (f) => `Listo: ${f}.`, noMidi: "Este emulador no informa sus notas (sin MIDI).",
  saving: "Exportando el proyecto…", busy: "Ocupado: de a una cosa.", fail: (e) => `No se pudo: ${e}.`, again: "Descargar otra vez:", nothing: "No se grabó nada.",
};
const RATE = 44100, WHO = "JIANT-BYTE";
const mmss = (s) => `${String(Math.floor(s / 60)).padStart(2, "0")}:${String(Math.floor(s % 60)).padStart(2, "0")}`;
const when = () => new Date().toISOString().slice(0, 19).replace(/[T:]/g, "-");

export function mountBar(root, emu) {
  let node = null, side = null, busy = false, rec = null;
  const h = (tag, attrs = {}, ...kids) => {
    const e = document.createElement(tag);
    for (const [k, v] of Object.entries(attrs)) if (v != null) e.setAttribute(k, v);
    e.append(...kids.filter((k) => k != null));
    return e;
  };
  const hb = (id, icon, label, sub, aria, cls = "") =>
    h("button", { type: "button", class: "hb " + cls, id, "aria-label": aria }, h("i", { "aria-hidden": "true" }, icon), h("b", {}, label), sub ? h("small", {}, sub) : null);
  const recB = hb("emurec", "●", t.rec, t.recSub, t.recA, "rec");
  const sel = h("select", { id: "emusong", "aria-label": t.songSel },
    ...[0, 1, 2, 3, 4, 5].map((n) => h("option", { value: String(n) }, String(n + 1))), h("option", { value: "live" }, t.live));
  const stemsB = hb("emustems", "▤", t.stems, "ZIP", t.stemsA), audioB = hb("emuaudio", "♪", t.audio, "WAV", t.audioA), midiB = hb("emumidi", "♫", t.midi, ".mid", t.midiA);
  const expB = hb("emuexport", "⇩", t.exp, ".b1t3", t.expA);
  const stat = h("p", { class: "emustat", role: "status", "aria-live": "polite" });
  root.setAttribute("role", "toolbar");
  root.setAttribute("aria-label", t.bar);
  root.setAttribute("lang", "es");
  root.replaceChildren(recB,
    h("div", { class: "emusong", role: "group", "aria-label": t.song },
      h("label", { class: "hb sel", for: "emusong" }, h("span", {}, t.song), sel), h("span", { class: "arrow", "aria-hidden": "true" }, "→"), stemsB, audioB, midiB),
    expB, stat);
  const say = (text, links = []) => { stat.replaceChildren(text, ...links.flatMap((l) => [" ", l])); };
  const link = (blob, name, label) => h("a", { href: URL.createObjectURL(blob), download: name }, label || name);
  const download = (blob, name) => { const a = link(blob, name); document.body.append(a); a.click(); a.remove(); return name; };
  const setBusy = (on) => { busy = on; for (const b of [stemsB, audioB, midiB, expB]) b.disabled = on; root.setAttribute("aria-busy", on ? "true" : "false"); };
  const need = () => {
    if (!node || !side) { say(t.off); return false; }
    if (busy) { say(t.busy); return false; }
    return true;
  };

  /* ------------------------------------------------------------------ ● REC: the tap's output and stems */
  recB.addEventListener("click", () => {
    if (rec) { stopRec(); return; }
    if (!node || !emu || !emu.tap) { say(t.off); return; }
    const R = { planes: Array.from({ length: 8 }, () => []), mix: [[], []], n: 0, untap: null, ending: false };
    R.untap = emu.tap((m) => {
      if (!m.planes) return;
      m.planes.forEach((p, c) => R.planes[c] && R.planes[c].push(p));
      if (m.mix) { R.mix[0].push(m.mix[0]); R.mix[1].push(m.mix[1]); }
      R.n += m.planes[0].length;
      recB.querySelector("small").textContent = mmss(R.n / RATE);
    });
    if (!R.untap) { say(t.off); return; }
    rec = R;
    recB.classList.add("on");
    recB.setAttribute("aria-pressed", "true");
    recB.querySelector("small").textContent = "00:00";
    say(t.recOn);
  });
  recB.setAttribute("aria-pressed", "false");
  const join = (list) => { const n = list.reduce((a, b) => a + b.length, 0), o = new Float32Array(n); let p = 0; for (const b of list) { o.set(b, p); p += b.length; } return o; };
  function stopRec() {
    const R = rec;
    if (!R || R.ending) return;
    R.ending = true;
    setTimeout(() => {                                         // (the tap posts every ~93 ms: its last chunk first)
      R.untap();
      rec = null;
      recB.classList.remove("on");
      recB.setAttribute("aria-pressed", "false");
      recB.querySelector("small").textContent = t.recSub;
      if (!R.n) { say(t.nothing); return; }
      const name = `${WHO}-rec-${when()}`, files = [];
      const mixL = join(R.mix[0]), mixR = join(R.mix[1]), wav = new Blob([wavStereo(mixL, mixR)], { type: "audio/wav" });
      for (let k = 0; k < 6; k++) {                            // T1..T6 (mono, written on both sides), silent ones left out
        const p = join(R.planes[k]);
        if (p.some((v) => Math.abs(v) > 1 / 32768)) files.push({ name: `T${k + 1}.wav`, data: wavStereo(p, p) });
      }
      const fl = join(R.planes[6]), fr = join(R.planes[7]);
      if (fl.some((v) => Math.abs(v) > 1 / 32768) || fr.some((v) => Math.abs(v) > 1 / 32768)) files.push({ name: "FX.wav", data: wavStereo(fl, fr) });
      if (mixL.length) files.push({ name: "MIX.wav", data: wavStereo(mixL, mixR) });
      const zip = new Blob([zipStore(files)], { type: "application/zip" });
      say(t.recDone(mmss(R.n / RATE)), [link(wav, name + ".wav", t.wav), link(zip, name + "-stems.zip", t.zip)]);
    }, 160);
  }

  /* ------------------------------------------------------------------ the song, offline (stems.js in a Worker) */
  async function song(kind) {
    if (!need()) return;
    setBusy(true);
    const v = sel.value, opts = v === "live" ? { mode: "loop", bars: 8 } : { mode: "song", song: +v };
    if (kind !== "stems") opts.stems = [];                     // (AUDIO, MIDI: the MIX pass alone, which keeps the notes)
    const base = `${WHO}-${v === "live" ? "live" : "song" + (+v + 1)}`;
    try {
      const archive = await X.backupFile(side, (done, total) => say(t.reading(Math.round(done / Math.max(1, total) * 100))));
      const backup = X.readBackup(archive);
      const wasm = await (await fetch("felucca.wasm")).arrayBuffer();
      const out = await new Promise((res, rej) => {
        const w = new Worker(new URL("./stems.js", import.meta.url), { type: "module" });
        w.onmessage = (e) => {
          const m = e.data;
          if (m.type === "progress") say(t.rendering(m.step, m.steps, m.text));
          else { w.terminate(); m.type === "done" ? res(m) : rej(new Error(m.message)); }
        };
        w.onerror = (e) => { w.terminate(); rej(new Error(e.message || "stems.js")); };
        w.postMessage({ wasm, backup, opts }, [wasm]);
      });
      const files = unzipStore(new Uint8Array(out.zip)), get = (n) => files.find((f) => f.name === n);
      let blob, name;
      if (kind === "stems") { blob = new Blob([out.zip], { type: "application/zip" }); name = `${base}-stems.zip`; }
      else if (kind === "audio") { blob = new Blob([get("MIX.wav").data], { type: "audio/wav" }); name = `${base}.wav`; }
      else {
        if (!out.midiOk || !get("SONG.mid")) { say(t.noMidi); return; }
        blob = new Blob([get("SONG.mid").data], { type: "audio/midi" }); name = `${base}.mid`;
      }
      download(blob, name);
      say(t.done(name), [h("span", {}, t.again), link(blob, name)]);
    } catch (e) {
      say(t.fail(e && e.message || e));
    } finally { setBusy(false); }
  }
  stemsB.addEventListener("click", () => song("stems"));
  audioB.addEventListener("click", () => song("audio"));
  midiB.addEventListener("click", () => song("midi"));

  /* ------------------------------------------------------------------ EXPORTAR PROYECTO */
  expB.addEventListener("click", async () => {
    if (!need()) return;
    setBusy(true);
    say(t.saving);
    try {
      const list = await byteAdapter.list(side, "project"), p = list.find((x) => x.open && x.used && x.parts && !x.draft);
      let file, name;
      const progress = (done, total) => say(t.reading(Math.round(done / Math.max(1, total) * 100)));
      if (p) { file = await byteAdapter.exportItem(side, "project", p.n, progress); name = fileName(byteAdapter, "project", p.n, p.name); }
      else {                                                   // (nothing saved: what plays, the whole emulator's backup in a .b1t3)
        const firmware = byteAdapter.firmware(side), backup = await X.backupFile(side, progress);
        backup.firmware = firmware;
        file = { format: "jiant-b1t3", version: 1, firmware, created: new Date().toISOString(), name: "", gen: null, web: {}, backup };
        name = `${WHO}-project-${stamp()}.b1t3`;
      }
      const blob = new Blob([JSON.stringify(file)], { type: "application/json" });
      download(blob, name);
      say(t.done(name), [h("span", {}, t.again), link(blob, name)]);
    } catch (e) {
      say(t.fail(e && e.message || e));
    } finally { setBusy(false); }
  });

  return {
    attach(n) {
      node = n;
      const ch = new MessageChannel();
      side = byteAdapter.emuSide(ch.port1);
      n.port.postMessage({ type: "edport", port: ch.port2 }, [ch.port2]);
      say("");
    },
  };
}
