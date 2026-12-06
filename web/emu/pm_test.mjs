// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Juan Ignacio Antonucci (Juan Jiant)
// (pm) JIANT BYTE's Project Manager (pm-byte.js with JIANT FM's pm.js, pm-ui.js, transfer.js and pm-api.h) on the firmware
// itself: the emulator (felucca.wasm with pm-api.h) and a second instance as the BYTE behind a mocked Web MIDI
// (fm1mock.mjs, JIANT FM's):
//   node web/emu/pm_test.mjs build/emu/felucca.wasm
// Checks: list, SAVE, LOAD, RENAME, COPY, MOVE, DELETE of projects and presets; .b1t3 / .b1t3p / .b1t3b written and read
// back (byte-exact); JIANT Studio's reader taking the .b1t3 (format "jiant-b1t3", file.backup a complete backup); a bank's
// chosen presets into chosen slots; SEND TO / GET FROM the BYTE for a project, a preset and a bank; a JIANT FM preset
// file refused.
import fs from "fs";
import * as X from "./transfer.js";
import * as PM from "./pm.js";
import B from "./pm-byte.js";
import { wasmDevice, midiAccess } from "./fm1mock.mjs";
import { edServe, edVersion, pmServe } from "./worklet.js";

const WASM = process.argv[2] || "build/emu/felucca.wasm";
let fails = 0;
const check = (what, ok) => { console.log(`pm: ${what.padEnd(96)} ${ok ? "ok" : "FAIL"}`); if (!ok) fails++; };
const same = (a, b) => !!a && !!b && a.length === b.length && a.every((v, i) => v === b[i]);
const rejects = async (p) => { try { await p; return null; } catch (e) { return e; } };
const viaJSON = (o) => JSON.parse(JSON.stringify(o));

async function boot(seed) {
  const { instance } = await WebAssembly.instantiate(fs.readFileSync(WASM), {});
  const ex = instance.exports;
  ex._initialize(); ex.web_nor_erase(); ex.web_seed(seed); ex.web_boot();
  for (let n = 0; n < 97020; n += 128) ex.web_render(128);
  return ex;
}
const tick = (ex, ms = 50) => { for (let n = 0; n < ms * 44.1; n += 128) ex.web_render(128); };

const emu = await boot(123), hwEx = await boot(456);
const E = X.emuSideFromExports(emu, edServe, edVersion(emu), pmServe);
{
  const L0 = await B.list(E, "project"), d = L0[0];
  check(`the generated piece at boot: project 1 "${d.detail}" (OPEN, GEN), not "Empty"`, d.used && d.unsaved && d.open && d.draft && d.detail === "PLAYING · NOT SAVED" && !d.name);
  const ld = await rejects(B.load(E, "project", 0)), xd = await rejects(B.exportItem(E, "project", 0));
  check(`.. LOAD refused (${ld && ld.code}: the piece kept), DOWNLOAD says empty (${xd && xd.code})`, ld && ld.code === "isOpen" && xd && xd.code === "empty");
}
{ /* (v1.2 studiofix) "when I try to save my projects I get an index error": BYTE boots into a draft and writes no song
     index; on a flash that never held one, SAVE said SAVE INDEX ERROR and DELETE failed (rc 2). The firmware's own path
     (song_save.c song_saved_index), no emulator workaround: a fresh device, DELETE first, then SAVE */
  const fx = await boot(77), F = X.emuSideFromExports(fx, edServe, edVersion(fx), pmServe);
  const nor = () => new Uint8Array(fx.memory.buffer, fx.web_nor(), fx.web_nor_size());
  const noIdx = nor().subarray(0xD8000, 0xDA000).every((b) => b === 0xFF);
  const del = await F.request([97, [2, 4, 0, 0]], { timeout: 2000 });
  check(`a fresh flash (no song index${noIdx ? "" : "?"}), the boot draft: DELETE project 5 done (rc ${del[3]}; was 2)`, noIdx && del[3] === 0);
  const sv = await rejects(B.save(F, "project", 2, "first"));
  const FL = await B.list(F, "project");
  check(`.. SAVE into project 3 (was SAVE INDEX ERROR): "${FL[2].name}" ${FL[2].detail}, the index in the flash`,
    !sv && FL[2].used && FL[2].name === "FIRST" && !nor().subarray(0xD8000, 0xDA000).every((b) => b === 0xFF));
}
check(`the emulator answers INFO as ${edVersion(emu)}; PROJ_LIST lists 6 projects`, /BYTE/.test(edVersion(emu)) && (await B.list(E, "project")).length === 6);

// ---------------------------------------------------------------------------------------------- projects
await B.save(E, "project", 1, "dub night");
let L = await B.list(E, "project");
check(`SAVE (the generator's draft at boot): project 2 "${L[1].name}" parts ${L[1].detail}; the draft still open`, L[1].used && L[1].name === "DUB NIGHT" && !L[1].open && L[0].draft);
check(`list(): parts as the panel's chips (${L[1].chips.map((c) => c.on ? c.label : "-").join("")}), the draft's GEN tag on project 1`,
  L[1].chips.length === 4 && L[1].chips[0].on && !L[1].chips[1].on && L[0].open && L[0].draft);
const inDraft = await rejects(B.copy(E, "project", 1, 2));
check(`COPY refused while a draft is the workspace (${inDraft && inDraft.code})`, inDraft && inDraft.code === "refused");
await B.load(E, "project", 1);
L = await B.list(E, "project");
check("LOAD project 2: the open one, no draft", L[1].open && !L.some((p) => p.draft));
await B.rename(E, "project", 1, "Night Two");
L = await B.list(E, "project");
check(`RENAME: "${L[1].name}"`, L[1].name === "NIGHT TWO");
await B.copy(E, "project", 1, 2);
await B.move(E, "project", 2, 3);
L = await B.list(E, "project");
check(`COPY 2 -> 3, MOVE 3 -> 4: 3 empty, 4 "${L[3].name}"`, !L[2].used && L[3].used && L[3].name === "NIGHT TWO");
const toOpen = await rejects(B.move(E, "project", 1, 4));
check(`MOVE of the open project refused (${toOpen && toOpen.code})`, toOpen && toOpen.code === "refused");
await B.remove(E, "project", 3);
L = await B.list(E, "project");
check("DELETE project 4", !L[3].used);

const file = viaJSON(await B.exportItem(E, "project", 1));
const name = PM.fileName(B, "project", 1, file.name);
// (v1.4.2) GEN retired: the file's gen key kept (Studio reads it), its state null (no generator state on BYTE any more)
check(`DOWNLOAD: ${name}: "${file.format}" v${file.version}, firmware "${file.firmware}", gen ${file.gen ? "seed " + file.gen.seed + ", state " + JSON.stringify(file.gen.state) : "none"}`,
  name === "JIANT-BYTE-project-2-NIGHT_TWO.b1t3" && file.format === "jiant-b1t3" && file.version === 1 && /BYTE/.test(file.firmware) &&
  "gen" in file && (file.gen === null || file.gen.state === null) && file.web.pm.project === 1 && file.parts.length === 4);
let studioOk = false;
try { const a = X.readBackup(file.backup); studioOk = a.objects.some((o) => o.id === 44 && o.size) && a.objects.some((o) => o.id === 10); } catch (_) {}
check("JIANT Studio's import (readBackup(file.backup)) takes it: a complete backup with the project and the index", studioOk);
const parsed = PM.parseFile(B, JSON.stringify(file), "project");
await B.importItem(E, "project", 4, parsed.file);
{
  const m = await X.list(E), a = [];
  for (let k = 0; k < 4; k++) a.push(same(await X.getObject(E, m.byId.get(40 + 4 * 4 + k)), await X.getObject(E, m.byId.get(40 + 4 + k))) || (!m.byId.get(40 + 16 + k).size && !m.byId.get(44 + k).size));
  L = await B.list(E, "project");
  check(`IMPORT into project 5: its four parts byte for byte as project 2's, "${L[4].name}"`, a.every(Boolean) && L[4].name === "NIGHT TWO");
}
await B.load(E, "project", 4);
L = await B.list(E, "project");
check("LOAD project 5: the open one now", L[4].open && !L[1].open);
const wrong = await rejects(Promise.resolve().then(() => PM.parseFile(B, JSON.stringify(file), "preset")));
check(`a project file in the preset list: "${wrong && wrong.code}"`, wrong && wrong.code === "wrongKind");

// ---------------------------------------------------------------------------------------------- presets
edServe(emu, [27, 2]);                                 // (TRACK 3 selected: its sound stored)
await B.save(E, "preset", 0, "byte pad");
await B.save(E, "preset", 17, "other");
let P = await B.list(E, "preset");
check(`SAVE: preset 1 "${P[0].name}" (${P[0].detail}), preset 18 "${P[17].name}"`, P[0].used && P[0].name === "BYTE PAD" && P[17].used);
await B.rename(E, "preset", 0, "pad one");
await B.copy(E, "preset", 0, 20);
await B.move(E, "preset", 17, 5);
P = await B.list(E, "preset");
check(`RENAME, COPY 1 -> 21, MOVE 18 -> 6: "${P[0].name}", "${P[20].name}", "${P[5].name}", 18 empty`, P[0].name === "PAD ONE" && P[20].name === "PAD ONE" && P[5].name === "OTHER" && !P[17].used);
await B.load(E, "preset", 0);
const pf = viaJSON(await B.exportItem(E, "preset", 0));
check(`DOWNLOAD preset: ${PM.fileName(B, "preset", 0, pf.name)}: one record object, no FM6 patch`, pf.format === "jiant-preset" && pf.objects.length === 1 && pf.objects[0].size === 192);
await B.importItem(E, "preset", 9, PM.parseFile(B, JSON.stringify(pf), "preset").file);
P = await B.list(E, "preset");
check(`IMPORT preset into 10: "${P[9].name}"`, P[9].name === "PAD ONE");
await B.remove(E, "preset", 20);
P = await B.list(E, "preset");
check("DELETE preset 21", !P[20].used);
const fmPreset = { ...pf, firmware: "JIANT FM V10.8.73" };
const fmErr = await rejects(Promise.resolve().then(() => PM.parseFile(B, JSON.stringify(fmPreset), "preset")));
check(`a JIANT FM preset file refused (${fmErr && fmErr.detail})`, fmErr && fmErr.code === "file");
const entries = await B.presets(E, [0, 5, 9]);
const bank = viaJSON(PM.makeBank(B, B.firmware(E), "MY BANK", entries));
const rb = PM.parseFile(B, JSON.stringify(bank), "bank").file;
const plan = PM.bankPlan(rb, { 0: 30, 5: -1, 9: 31 });
await B.putPresets(E, plan);
P = await B.list(E, "preset");
check(`BANK ${PM.fileName(B, "bank", 0, "MY BANK")}: 3 presets, 2 chosen into 31, 32`, rb.presets.length === 3 && P[30].name === "PAD ONE" && P[31].name === "PAD ONE" && plan.length === 2);
const twice = await rejects(Promise.resolve().then(() => PM.bankPlan(rb, { 0: 3, 5: 3 })));
check("two presets of a bank into one slot refused", twice && twice.code === "twice");

// ---------------------------------------------------------------------------------------------- the BYTE over Web MIDI
const dev = wasmDevice(hwEx, edServe, "JIANT BYTE v1.1b6");
const access = midiAccess(dev, { name: "JIANT", manufacturer: "JIANT" });
const c = await B.connect(access);
const H = c.side;
check(`CONNECT: ${c.version} on "${c.name}"`, /BYTE/.test(c.version) && H.kind === "fm1");
await B.send(E, H, "project", 1, 2);
let HL = await B.list(H, "project");
check(`SEND project 2 to the BYTE's 3: "${HL[2].name}" ${HL[2].detail}`, HL[2].used && HL[2].name === "NIGHT TWO");
await B.send(H, E, "project", 2, 5);
L = await B.list(E, "project");
check(`GET it back into project 6: "${L[5].name}"`, L[5].used && L[5].name === "NIGHT TWO");
await B.send(E, H, "preset", 0, 7);
let HP = await B.list(H, "preset");
check(`SEND preset 1 to the BYTE's 8: "${HP[7].name}"`, HP[7].name === "PAD ONE");
await B.sendPresets(E, H, [[5, 12], [9, 13]]);
HP = await B.list(H, "preset");
check(`SEND a bank (6 -> 13, 10 -> 14): "${HP[12].name}", "${HP[13].name}"`, HP[12].name === "OTHER" && HP[13].name === "PAD ONE");
await B.sendPresets(H, E, [[12, 25]]);
P = await B.list(E, "preset");
check(`GET a bank (13 -> 26): "${P[25].name}"`, P[25].name === "OTHER");
const fmAccess = midiAccess(wasmDevice(hwEx, edServe, "JIANT FM V10.8.73"), { name: "JIANT FM" });
const notByte = await rejects(B.connect(fmAccess, { fresh: true }));
check(`a JIANT FM answering refused (${notByte && notByte.code})`, notByte && notByte.code === "notByte");
tick(emu);
console.log(fails ? `pm: ${fails} FAILED` : "pm: all passed");
process.exit(fails ? 1 : 0);
