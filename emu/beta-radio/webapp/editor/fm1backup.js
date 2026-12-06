// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
// Portions Copyright (C) 2026 Juan Ignacio Antonucci (Juan Jiant)
// Local, complete musical archives. Requests name whitelisted objects, never flash addresses.
// 8: the FM6 patch bank of 1.0..1.0.2 (listed empty since 1.0.3: a restore of an older archive's bank moves its patches
// into the user presets restored before it); 9: the user presets' FM6 patches (1.0.3). (JIANT BYTE: FM6 removed: the
// device lists 8 and 9 empty and ignores them on restore; an archive keeps them, empty, so its layout stays.)
// 32..34 were the user sample slots (JIANT has none): an older archive's entries for them are skipped on read.
// JIANT: 10 the song index (every song's rows and scenes), 40..71 every song's sections (40 + 4 x song + section); the
// sections of each song are restored by its number, after 2..5 (the current song's, as before).
// (V10.6p) 6 songs: 40..63 (35 objects). A device on an older JIANT lists 8 (40..71, 43 objects): its backup keeps
// them all; restored onto 6 songs, songs 7 and 8 (64..71) are refused at begin (rc 1, nothing written) and reported
// (restoreBackup's notRestored, songsNotRestored).
const BACKUP_IDS_V3 = [0, 1, 2, 3, 4, 5, 6, 7, 8, 9];                    // Felucca 1.0.3 .. JIANT 0.2, and their archives
export const BACKUP_IDS = [...BACKUP_IDS_V3, 10, ...Array.from({ length: 24 }, (_, i) => 40 + i)];
export const BACKUP_IDS_8 = [...BACKUP_IDS, ...Array.from({ length: 8 }, (_, i) => 64 + i)];   // JIANT 0.3 .. V10.6o: 8 songs
const BACKUP_RETIRED = (id) => Number.isInteger(id) && id >= 32 && id <= 34;
const BACKUP_IDS_V2 = BACKUP_IDS_V3.filter((id) => id !== 9);           // 1.0..1.0.2, and their archives
const BACKUP_IDS_V1 = BACKUP_IDS_V2.filter((id) => id !== 8);           // firmware before FM6, and its archives
const idsOf = (n) => [BACKUP_IDS_8, BACKUP_IDS, BACKUP_IDS_V3, BACKUP_IDS_V2, BACKUP_IDS_V1].find((ids) => ids.length === n) || null;
// the song numbers (1..8) of objects a restore left out (the ids of songs' sections only)
export const songsNotRestored = (ids) => [...new Set((ids || []).filter((id) => id >= 40).map((id) => ((id - 40) >> 2) + 1))];
export const BACKUP_CMD = { LIST: 65, GET: 66, PUT: 67 };
const BACKUP_CHUNK = 256;
// (v1.3b5, editor protocol 1.7) the user wavetables (web/EDITOR_PROTOCOL.md "v1.7: user wavetables"): a slot's .jwt record
// (web/wavetables/wt-core.js: a 256-byte header, then frames x 128 int8 codes) sent, listed, read back, deleted, renamed,
// moved. A backup file carries them as "wavetables" (beside "objects", version 1 still: a reader of before ignores them;
// a file of before has none). Firmware without them does not answer WT_LIST: no tables (nothing is said of it).
export const WT_CMD = { LIST: 101, BEGIN: 102, DATA: 103, END: 104, OP: 105, GET: 106 };
export const WT_SLOTS = 8, WT_HDR = 256, WT_MAXF = 32;   // (WT_SLOTS: a backup file's and the library's; a device says
                                                          // its own in WT_LIST, nslot: BYTE v1.3b5 .. v1.4b2 8, v1.4b3 on 6)
const WT_RC = { 1: "Invalid table request", 2: "The table failed its check (CRC): nothing changed", 3: "Stop playback first",
                4: "Flash write failed", 5: "The transfer went stale: send it again", 6: "That slot is empty" };
function wtCheck(rc) {
  if (!rc) return;
  const e = new Error(WT_RC[rc] || `Table error ${rc}`); e.rc = rc; throw e;
}
/* a .jwt record fit for a slot (8-bit, 1..32 frames of 128, its CRC): its id (the header's CRC-32), else throws */
export function wtRecordId(r) {
  if (!(r instanceof Uint8Array) || r.length < WT_HDR + 128 || r[0] !== 0x4a || r[1] !== 0x57 || r[2] !== 0x54 || r[3] !== 0x31 ||
      r[4] !== 1 || !r[5] || r[5] > WT_MAXF || r[6] !== 7 || r[7] !== 8 || r[9] > 1 || r.length !== WT_HDR + r[5] * 128)
    throw new Error("Not a wavetable record this firmware takes (8-bit, 1..32 frames)");
  const id = (r[24] | r[25] << 8 | r[26] << 16 | r[27] << 24) >>> 0;
  if (bkCrc(r.subarray(32)) !== id) throw new Error("Wavetable record checksum mismatch");
  return id;
}
/* WT_LIST's reply: { nslot, nsec, free, slots: [{ slot, state (0 empty, 1 a table, 2 damaged), frames, bits, enc, flags,
 * used (the music playing names it), gen, id, name }] } */
export function wtParseList(a) {
  if (a[0] !== 1) throw new Error("Unsupported wavetable protocol");
  wtCheck(a[1]);
  const n = a[2], out = { nslot: n, nsec: a[3], free: a[4], slots: [] };
  if (a.length !== 5 + n * 25) throw new Error("Incomplete wavetable list");
  for (let k = 0; k < n; k++) {
    const p = 5 + k * 25;
    out.slots.push({ slot: k, state: a[p], frames: a[p + 1], bits: a[p + 2], enc: a[p + 3], flags: a[p + 4], used: !!a[p + 5],
                     gen: a[p + 6] | a[p + 7] << 7, id: bkR32(a, p + 8), name: String.fromCharCode(...a.slice(p + 13, p + 25)).replace(/\s+$/, "") });
  }
  return out;
}
export async function wtList(request, opt = {}) {
  return wtParseList(await request([WT_CMD.LIST, []], { timeout: 2500, retries: 1, ...opt }));
}
/* slot k's record (header, then its frames), read back in 256-byte pieces and checked */
export async function wtRead(request, k, onBytes = () => {}) {
  const piece = async (off, n) => {
    const match = (r) => r[0] === k && r.length >= 7 && (() => { try { return bkR32(r, 2) === off; } catch (_) { return false; } })();
    const a = await request([WT_CMD.GET, [k, ...bkU32(off), n & 127, n >>> 7]], { timeout: 2500, retries: 2, match });
    wtCheck(a[1]);
    if (a[0] !== k || bkR32(a, 2) !== off || (a[7] | a[8] << 7) !== n) throw new Error("Unexpected wavetable reply");
    onBytes(n);
    return bkUnpack(a.slice(9), n);
  };
  const head = await piece(0, WT_HDR), nf = Math.min(head[5], WT_MAXF), r = new Uint8Array(WT_HDR + nf * 128);
  r.set(head);
  for (let off = WT_HDR; off < r.length; off += BACKUP_CHUNK) r.set(await piece(off, Math.min(BACKUP_CHUNK, r.length - off)), off);
  wtRecordId(r);
  return r;
}
/* record r into slot k: BEGIN (the transport stopped, a sector erased), DATA in 256-byte pieces, END (checked, committed);
 * its id. A failure on the way: the transfer abandoned (nothing changed but, all its slots full, that slot) */
export async function wtWrite(request, k, r, onBytes = () => {}) {
  wtRecordId(r);
  const ask = (q, o = {}) => request(q, { timeout: 4000, retries: 0, ...o });
  let a = await ask([WT_CMD.BEGIN, [k, ...bkU32(r.length), ...bkU32(bkCrc(r))]], { timeout: 6000 });
  wtCheck(a[1]);
  try {
    for (let off = 0; off < r.length; off += BACKUP_CHUNK) {
      const p = r.subarray(off, off + BACKUP_CHUNK);
      a = await ask([WT_CMD.DATA, [k, ...bkU32(off), ...bkPack(p)]]);
      wtCheck(a[1]);
      onBytes(p.length);
    }
    a = await ask([WT_CMD.END, [k]], { timeout: 6000 });
    wtCheck(a[1]);
    return bkR32(a, 2);
  } catch (e) {
    if (!e.rc || e.rc !== 2) await ask([WT_CMD.END, [k, 1]]).catch(() => {});
    throw e;
  }
}
/* op "delete" k, "rename" k to name (12 ASCII), "move" k to b (swapped with what b holds) */
export async function wtOp(request, op, k, arg) {
  const args = op === "delete" ? [0, k] : op === "rename" ? [1, k, ...String(arg || "").toUpperCase().padEnd(12, " ").slice(0, 12).split("").map((c) => {
    const v = c.charCodeAt(0); return v >= 0x20 && v < 0x7f ? v : 0x20; })] : op === "move" ? [2, k, arg] : null;
  if (!args) throw new Error(`Unknown wavetable op ${op}`);
  const a = await request([WT_CMD.OP, args], { timeout: 6000, retries: 0 });
  wtCheck(a[1]);
}
export const bkU32 = (n) => Array.from({ length: 5 }, (_, i) => (n >>> (i * 7)) & (i === 4 ? 15 : 127));
export const bkR32 = (a, off = 0) => {
  if (a.length < off + 5 || a[off + 4] > 15) throw new Error("Invalid archive number");
  return (a[off] | a[off + 1] << 7 | a[off + 2] << 14 | a[off + 3] << 21 | a[off + 4] << 28) >>> 0;
};
export function bkPack(bytes) {
  const a = [];
  for (let off = 0; off < bytes.length; off += 7) {
    const chunk = bytes.subarray(off, off + 7);
    a.push(chunk.reduce((m, b, i) => m | (b >>> 7) << i, 0), ...chunk.map((b) => b & 127));
  }
  return a;
}
export function bkUnpack(a, size) {
  const out = new Uint8Array(size); let i = 0, j = 0;
  while (j < size) {
    const n = Math.min(7, size - j), mask = a[i++];
    if (mask == null || mask >>> n) throw new Error("Invalid archive bytes");
    for (let k = 0; k < n; k++) {
      if (a[i] == null || a[i] > 127) throw new Error("Short archive chunk");
      out[j++] = a[i++] | (mask >>> k & 1) << 7;
    }
  }
  if (i !== a.length) throw new Error("Trailing archive bytes");
  return out;
}
export function bkCrc(bytes) {
  let c = 0xffffffff;
  for (const b of bytes) {
    c ^= b;
    for (let k = 0; k < 8; k++) c = c >>> 1 ^ (c & 1 ? 0xedb88320 : 0);
  }
  return (~c) >>> 0;
}
function bkCheck(rc) {
  if (rc) throw new Error(({ 1: "Invalid archive object", 2: "Archive data failed validation", 3: "Stop playback first", 4: "Flash write failed", 5: "Start a fresh backup" })[rc] || `Archive error ${rc}`);
}
export function bkManifest(a) {
  if (a[0] !== 1) throw new Error("Unsupported archive protocol");
  bkCheck(a[1]);
  if (a.length !== 3 + a[2] * 11) throw new Error("Incomplete archive manifest");
  const all = Array.from({ length: a[2] }, (_, i) => {
    const p = 3 + i * 11;
    return { id: a[p], size: bkR32(a, p + 1), crc: bkR32(a, p + 6) };
  });
  // A device on Felucca lists its user sample slots (32..34): JIANT has none, they are left out (the installer says so)
  const kept = all.filter((o) => !BACKUP_RETIRED(o.id)), ids = idsOf(kept.length);
  if (!ids) throw new Error("Incomplete archive manifest");
  kept.forEach((o, i) => {
    if (o.id !== ids[i]) throw new Error("Unexpected archive object");
    if (o.size > 3840 || (!o.size && o.crc)) throw new Error("Archive object too large");
  });
  kept.skipped = all.length - kept.length;
  return kept;
}
const bkBase64 = (bytes) => { let s = ""; for (const b of bytes) s += String.fromCharCode(b); return btoa(s); };
export function readBackup(file) {
  if (typeof file === "string") file = JSON.parse(file);
  const kept = file && Array.isArray(file.objects) ? file.objects.filter((o) => !BACKUP_RETIRED(o?.id)) : null;
  const ids = kept ? idsOf(kept.length) : null;
  if (!file || file.format !== "felucca-backup" || file.version !== 1 || !ids)
    throw new Error("Not a complete Felucca backup");
  const objects = kept.map((o, i) => {
    if (!o || o.id !== ids[i] || !Number.isInteger(o.size) || o.size < 0 || o.size > 3840 ||
        !Number.isInteger(o.crc) || o.crc < 0 || o.crc > 0xffffffff || typeof o.data !== "string" ||
        o.data.length !== 4 * Math.ceil(o.size / 3) || !/^(?:[A-Za-z0-9+/]{4})*(?:[A-Za-z0-9+/]{2}==|[A-Za-z0-9+/]{3}=)?$/.test(o.data))
      throw new Error("Invalid backup object");
    const bytes = Uint8Array.from(atob(o.data), (c) => c.charCodeAt(0));
    if (bytes.length !== o.size || bkCrc(bytes) !== o.crc) throw new Error("Backup checksum mismatch");
    return { ...o, bytes };
  });
  if (!objects[0].size || !objects[1].size) throw new Error("Backup is missing the current music or settings");
  /* (v1.3b5) the user wavetables, when the file has them (a file of before: none) */
  let wavetables;
  if (file.wavetables !== undefined) {
    if (!Array.isArray(file.wavetables) || file.wavetables.length > WT_SLOTS) throw new Error("Invalid backup wavetables");
    const seen = new Set();
    wavetables = file.wavetables.map((w) => {
      if (!w || !Number.isInteger(w.slot) || w.slot < 0 || w.slot >= WT_SLOTS || seen.has(w.slot) || typeof w.data !== "string" ||
          !/^(?:[A-Za-z0-9+/]{4})*(?:[A-Za-z0-9+/]{2}==|[A-Za-z0-9+/]{3}=)?$/.test(w.data) || w.data.length > 6000)
        throw new Error("Invalid backup wavetable");
      seen.add(w.slot);
      const bytes = Uint8Array.from(atob(w.data), (c) => c.charCodeAt(0));
      if (bytes.length !== w.size || wtRecordId(bytes) !== w.id) throw new Error("Backup wavetable checksum mismatch");
      return { ...w, bytes };
    });
  }
  return { ...file, objects, ...(wavetables ? { wavetables } : {}) };
}
/* (0.9.11) a manifest as the device lists it, every object kept: the archive of another firmware (Felucca with its user
 * samples 32..34, Skiff with its pattern bank 16..31), to restore with that firmware's own editor. Ids unique, current
 * music (0) and settings (1) there, an object at most 3840 bytes (a user sample 81920) */
export function bkManifestAll(a) {
  if (a[0] !== 1) throw new Error("Unsupported archive protocol");
  bkCheck(a[1]);
  if (a.length !== 3 + a[2] * 11) throw new Error("Incomplete archive manifest");
  const all = Array.from({ length: a[2] }, (_, i) => {
    const p = 3 + i * 11, o = { id: a[p], size: bkR32(a, p + 1), crc: bkR32(a, p + 6) };
    if (o.size > (BACKUP_RETIRED(o.id) ? 81920 : 3840) || (!o.size && o.crc)) throw new Error("Archive object too large");
    return o;
  });
  if (new Set(all.map((o) => o.id)).size !== all.length || all[0]?.id !== 0 || all[1]?.id !== 1) throw new Error("Unexpected archive object");
  all.skipped = 0;
  return all;
}
/* opt.complete: every object the device lists (another firmware's archive, bkManifestAll), not only JIANT's */
export async function captureBackup(request, firmware, onProgress = () => {}, opt = {}) {
  /* (0.9.11) longer waits and a retry (LIST and GET only read): the LIST first stops playback and packs the music */
  const manifest = (opt.complete ? bkManifestAll : bkManifest)(await request([BACKUP_CMD.LIST, []], { timeout: 8000, retries: 1 }));
  const objects = [], total = manifest.reduce((n, o) => n + o.size, 0); let done = 0;
  for (const o of manifest) {
    const bytes = new Uint8Array(o.size);
    for (let off = 0; off < o.size; off += BACKUP_CHUNK) {
      const size = Math.min(BACKUP_CHUNK, o.size - off);
      /* a late reply to an earlier try names another chunk: match skips it */
      const match = (r) => r[0] === o.id && r.length >= 7 && (() => { try { return bkR32(r, 2) === off; } catch (_) { return false; } })();
      const a = await request([BACKUP_CMD.GET, [o.id, ...bkU32(off), size & 127, size >>> 7]], { timeout: 2500, retries: 2, match });
      bkCheck(a[1]);
      if (a[0] !== o.id || bkR32(a, 2) !== off || (a[7] | a[8] << 7) !== size) throw new Error("Unexpected backup reply");
      bytes.set(bkUnpack(a.slice(9), size), off);
      done += size; onProgress(done, total);
    }
    if (bkCrc(bytes) !== o.crc) throw new Error("The device changed during backup. Try again while stopped.");
    objects.push({ ...o, data: bkBase64(bytes) });
  }
  const file = { format: "felucca-backup", version: 1, firmware, created: new Date().toISOString(), objects };
  /* (v1.3b5) the user wavetables: every slot holding one, read back whole (a firmware without them does not answer:
   * none). opt.wavetables false: left out */
  if (opt.wavetables !== false) {
    let l = null;
    try { l = await wtList(request, { timeout: 1500, retries: 0 }); } catch (_) { l = null; }
    if (l) {
      file.wavetables = [];
      const tabs = l.slots.filter((s) => s.state === 1);
      for (const s of tabs) {
        const r = await wtRead(request, s.slot);
        if (wtRecordId(r) !== s.id) throw new Error("The device changed during backup. Try again while stopped.");
        file.wavetables.push({ slot: s.slot, name: s.name, id: s.id, size: r.length, data: bkBase64(r) });
      }
    }
  }
  if (!opt.complete) readBackup(file);
  return file;
}
export async function restoreBackup(request, file, onProgress = () => {}) {
  const archive = readBackup(file); // Validate every byte before the first destructive request.
  const tabs = archive.wavetables || [];
  const total = archive.objects.reduce((n, o) => n + o.size, 0) + tabs.reduce((n, w) => n + w.size, 0); let done = 0, notRestored = [];
  const ask = async (r, o = {}) => request(r, { timeout: 4000, retries: 0, ...o });
  const put = async (args) => { const a = await ask([BACKUP_CMD.PUT, args]); bkCheck(a[2]); return a; };
  /* (v1.3b5) the user wavetables first, each into its slot (the music restored after them names them); the slots the
   * file has none for are left as they are. A firmware without them: left out, said (wavetablesNotRestored) */
  let wavetablesNotRestored = [];
  if (tabs.length) {
    let l = null;
    try { l = await wtList(request, { timeout: 1500, retries: 0 }); } catch (_) { l = null; }
    /* (v1.3b9) a device with fewer slots (JIANT FM, BYTE v1.4b3 on: 6): the file's tables past its nslot are left out,
     * said; never sent (the device refuses a slot past its own) */
    for (const w of tabs) {
      if (!l || w.slot >= l.nslot) { wavetablesNotRestored.push(w.slot); done += w.size; onProgress(done, total); }
      else await wtWrite(request, w.slot, w.bytes, (n) => { done += n; onProgress(done, total); });
    }
  }
  // Restore live music last. Other objects commit individually; a disconnect can leave a partial restore.
  for (const o of [...archive.objects.slice(2), archive.objects[1], archive.objects[0]]) {
    if (o.id >= 9) {                     // firmware before 1.0.3 does not take id 9, before JIANT 0.3 the songs (10, 40..71):
                                         // rc 1 at begin, nothing written: skip it
      const a = await ask([BACKUP_CMD.PUT, [0, o.id, ...bkU32(o.size), ...bkU32(o.crc)]]);
      if (a[2] === 1) { if (o.size) notRestored.push(o.id); done += o.size; onProgress(done, total); continue; }
      bkCheck(a[2]);
    } else await put([0, o.id, ...bkU32(o.size), ...bkU32(o.crc)]);
    try {
      for (let off = 0; off < o.size; off += BACKUP_CHUNK) {
        const chunk = o.bytes.subarray(off, off + BACKUP_CHUNK);
        await put([1, o.id, ...bkU32(off), ...bkPack(chunk)]);
        done += chunk.length; onProgress(done, total);
      }
      await put([2, o.id]);
    } catch (e) { await put([3, o.id]).catch(() => {}); throw e; }
  }
  return { ...archive, notRestored, wavetablesNotRestored };   // (V10.6p) ids with data the firmware refused (an older one's,
                                         // songs 7-8 on 6); (v1.3b5) the tables' slots a firmware without them left out
}

// Installer connection: no editor page or watcher owns this input simultaneously.
// (0.9.11) opt.retries: a request that timed out is sent again (only for requests that read); opt.match: a reply of the
// command that fails it is not this request's (a late reply to an earlier try) and is skipped
export class BackupConnection {
  constructor(input, output) {
    this.input = input; this.output = output; this.pending = null;
    input.onmidimessage = (e) => {
      const d = e.data;
      if (d.length < 6 || d[0] !== 240 || d[1] !== 125 || d[2] !== 70 || d[3] !== 76 || d.at(-1) !== 247) return;
      const p = this.pending;
      if (p?.cmd !== d[4]) return;
      const body = Array.from(d.slice(5, -1));
      if (p.match && !p.match(body)) return;
      this.pending = null; clearTimeout(p.timer); p.resolve(body);
    };
  }
  async request(r, opt = {}) {
    for (let k = 0; ; k++) {
      try { return await this.once(r, opt); }
      catch (e) {
        if (!e.timeout || k >= (opt.retries || 0) || this.closed) throw e;
        await new Promise((res) => setTimeout(res, 150 * (k + 1)));
      }
    }
  }
  once([cmd, args], opt) {
    if (this.pending || this.closed || this.input.state === "disconnected" || this.output.state === "disconnected") return Promise.reject(new Error("Backup connection closed or busy"));
    return new Promise((resolve, reject) => {
      const timer = setTimeout(() => {
        this.pending = null;
        const e = new Error("Backup timed out. Keep the FM-1 connected and stopped."); e.timeout = true; reject(e);
      }, opt.timeout || 1200);
      this.pending = { cmd, timer, resolve, reject, match: opt.match };
      try { this.output.send([240, 125, 70, 76, cmd, ...args, 247]); }
      catch (e) { clearTimeout(timer); this.pending = null; reject(e); }
    });
  }
  close() {
    this.closed = true; this.input.onmidimessage = null;
    if (this.pending) { const p = this.pending; this.pending = null; clearTimeout(p.timer); p.reject(new Error("Backup connection closed")); }
  }
}
