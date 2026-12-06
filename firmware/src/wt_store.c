/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Juan Ignacio Antonucci (Juan Jiant) */
/* (v1.3b5) User wavetables, the storage (FELUCCA_FLASH): the directory and the tables' sectors, written by the main loop
 * alone, for the editor's WT_* commands (editor_wt.c) with the transport stopped; read at power-on (wt_boot). Cold code:
 * the second code segment's (C2_IN / C2_FN; wt_boot's caller, persist_boot, a gate: tools/build.py C2_GATES).
 *   0xD0000 .. 0xD7FFF  8 sectors of frames, a table each (32 x 128 int8 codes at most: the .jwt record past its header);
 *                       (v1.4b3) sectors 2 .. 7 only (0xD2000 ..): 0 and 1 are the second code segment's now
 *   0xDA000 / 0xDB000   the directory, A/B: a commit record as storage.c's (type OBJ_WTDIR, not an st_load object),
 *                       then its payload (from offset 256): the 8 slots' .jwt headers (256 B each: 0 an empty slot), then
 *                       sec[8] (the slot's sector, 0xFF none), gen[8] (u16 LE, + 1 at each change of the slot), ers[8]
 *                       (u32 LE, each sector's erases: a new table goes into the free one erased least)
 * (v1.4b3) Six slots, U1 .. U6, in sectors 2 .. 7 (WT_NU, WT_S0): the format stays v1.3b5's eight entries, so v1.3
 * reads this directory as one with fewer tables (a downgrade needs nothing). What v1.3 left that this firmware cannot
 * hold, a table in U7 or U8 or in sector 0 or 1, is dropped from the directory at the first power-on (wt_boot,
 * wt_meta_get): the update loader has already written the bigger segment over sectors 0 and 1 by then (it runs before
 * this app ever does), so a table there cannot be moved, only let go; its project shows "U3 ?" (Studio keeps the .jwt
 * to send again). The drop is one directory commit, A/B as any: a power cut leaves the old directory, dropped again at
 * the next power-on; nothing is read from sectors 0 and 1, ever.
 * The directory is the only truth: a sector no slot names is free, whatever it holds (an old song 7 / 8 of an older
 * JIANT, a table let go, a transfer cut short). A new table goes into a free sector and becomes the slot's only when the
 * new directory is committed (its record written last, as storage.c's): a power cut leaves the old table or the new one.
 * All 6 slots full, a slot's table rewritten is rewritten in its own sector: let go first (wt_m), a power cut loses that
 * one table (its .jwt is still in Studio), whose data then fails its CRC at power-on ("U3 ?"). */
#define OBJ_WTDIR 65u                                    /* the directory's commit records (an object of none: st_load
                                                          * never takes it, nothing else writes 0xDA000 .. 0xDBFFF) */
_Static_assert(OBJ_WTDIR >= OBJ_COUNT && OBJ_WTDIR != OBJ_FM6VB && WT_DIRLEN <= ST_PAYLOAD_MAX, "the tables' directory");
_Static_assert(WT_DATA == FL_SAMPLES + FL_SAMPLES_SIZE / 2u && WT_DATA + WT_NS * ST_SECTOR == 0xD8000u &&
               WT_NS - WT_S0 == WT_NU && WT_NU <= WT_NS && WT_DIR == 0xDA000u && WT_MAXF * WT_N == ST_SECTOR,
               "user wavetables: the reserve's second half, 0xDA000; (v1.4b3) a sector for each of the six slots");
#ifdef FL_STORE_OK
_Static_assert(WT_DATA + WT_S0 * ST_SECTOR == FL_SEG2_HI && FL_STORE_OK(WT_DATA + WT_S0 * ST_SECTOR, WT_NU * ST_SECTOR) &&
               FL_STORE_OK(WT_DIR, 2u * ST_SECTOR) && !FL_STORE_OK(WT_DATA + WT_S0 * ST_SECTOR - 1u, 2u) &&
               !FL_STORE_OK(WT_DATA, 1u) && !FL_STORE_OK(WT_DATA + ST_SECTOR, 1u),
               "the tables in the app's store, the second code segment (v1.4b3: their old sectors 0, 1) out of it");
#endif
#define WT_DIRSEC(c) (WT_DIR + (c) * ST_SECTOR)
static struct {
    uint32_t size, crc, pos, ms, usb, dseq;              /* a transfer: the record's size, CRC, bytes in, its last request,
                                                          * the USB's resets then; the directory's sequence */
    uint8_t slot, sec, on, inpl, gen, dc;                /* its slot, sector, on, in place; the staging's generation; the
                                                          * directory's current copy (0 A, 1 B, 2 none) */
} wt_x __attribute__((section(".pool"), aligned(4)));
C2_IN static uint32_t wt_le32(const uint8_t *p) { return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24; }
/* the directory's current payload, its meta (0: none yet) */
C2_IN static const uint8_t *wt_meta(void) { return wt_x.dc < 2u ? WT_XIP(WT_DIRSEC(wt_x.dc) + ST_PAYLOAD_OFF + WT_META) : 0; }
C2_IN static uint32_t wt_msec(uint32_t k) { const uint8_t *m = wt_meta(); return m ? m[k] : 0xFFu; }
C2_IN static uint32_t wt_mgen(uint32_t k) { const uint8_t *m = wt_meta(); return m ? (uint32_t)m[8u + 2u * k] | (uint32_t)m[9u + 2u * k] << 8 : 0u; }
C2_IN static uint32_t wt_mers(uint32_t s) { const uint8_t *m = wt_meta(); return m ? wt_le32(m + 24u + 4u * s) : 0u; }
/* (v1.4b3) a sector a table may be in (2 .. 7); slot k holds one this firmware keeps (U1 .. U6, in such a sector) */
C2_IN static int wt_sok(uint32_t s) { return s >= WT_S0 && s < WT_NS; }
C2_IN static int wt_live(uint32_t k) { return k < WT_NU && wt_sok(wt_msec(k)); }
/* a .jwt header h fit for a slot, its frames d (0: through its sector s) of the CRC its header says: 1 */
C2_IN static int wt_valid(const uint8_t *h, const uint8_t *d)
{
    uint32_t nf = h[5];
    if (h[0] != 'J' || h[1] != 'W' || h[2] != 'T' || h[3] != '1' || h[4] != 1u || !nf || nf > WT_MAXF || h[6] != 7u ||
        h[7] != 8u || h[9] > 1u || wt_le32(h + 28) != nf * WT_N)
        return 0;
    return ~st_crc32_add(st_crc32_add(0xFFFFFFFFu, h + 32, WT_HDR - 32u), d, nf * WT_N) == wt_le32(h + 24);
}
/* the directory copy c's commit record valid and its payload's CRC (read in place): 0 */
C2_IN static int wt_dir_ok(uint32_t c, st_hdr_t *h)
{
    if (st_read(WT_DIRSEC(c), h, sizeof *h) || h->magic != ST_MAGIC || h->type != OBJ_WTDIR || h->slot != c ||
        h->len != WT_DIRLEN || h->hcrc != st_crc32(h, sizeof *h - 4u))
        return -1;
    return st_crc32(WT_XIP(WT_DIRSEC(c) + ST_PAYLOAD_OFF), WT_DIRLEN) == h->crc ? 0 : -1;
}
/* the mirror (wt_play.c) from the current directory, every table's frames checked against its CRC; swapped in with the
 * interrupts off and core 1 parked (the audio reads it); the music's ids kept */
C2_IN static void wt_scan(void)
{
    wt_mirror_t m = wt_m;
    uint32_t k, f, dir = WT_DIRSEC(wt_x.dc) + ST_PAYLOAD_OFF;
    m.has = m.bad = 0;
    m.dir = 0;
    for (k = 0; k < WT_NU && wt_x.dc < 2u; k++) {      /* (v1.4b3: U7, U8 and sectors 0, 1 never read) */
        uint32_t s = wt_msec(k);
        const uint8_t *h = WT_XIP(dir + k * WT_HDR);
        if (!wt_sok(s))
            continue;
        wt_mirror_slot(&m, dir, k, s, wt_mgen(k), wt_valid(h, WT_XIP(WT_DATA + s * ST_SECTOR)));
    }
    for (k = 0, f = 0; k < WT_NS; k++)                   /* (DRUM-W's rows: a slot changed taken again) */
        if ((m.has & wt_m.has) >> k & 1u && m.sec[k] == wt_m.sec[k] && m.gen[k] == wt_m.gen[k])
            f |= 1u << k;
    m.dwg = (uint8_t)(wt_m.dwg & f);
    f = irq_save();
    wt_m = m;
    wt_recalc();
    irq_restore(f);
}
/* the new directory into the copy that is not the current one: slot ka's header ea, kb's eb (RAM; 0: empty; ka, kb
 * 0xFF: none), the others as they are, the meta mt (64 B, RAM); its record last, read back; then the mirror. 0, or the
 * driver's error */
C2_IN static int wt_commit(uint32_t ka, const uint8_t *ea, uint32_t kb, const uint8_t *eb, const uint8_t *mt)
{
    uint32_t c = wt_x.dc == 0u ? 1u : 0u, base = WT_DIRSEC(c), p, crc = 0xFFFFFFFFu;
    const uint8_t *cur = wt_x.dc < 2u ? WT_XIP(WT_DIRSEC(wt_x.dc) + ST_PAYLOAD_OFF) : 0;
    st_hdr_t h, chk;
    int rc;
    if ((rc = st_erase(base)) != 0)
        return rc;
    for (p = 0; p <= WT_NS; p++) {
        uint32_t n = p < WT_NS ? WT_HDR : WT_DIRLEN - WT_META;
        const uint8_t *s = p == WT_NS ? mt : p == ka ? ea : p == kb ? eb : cur && wt_sok(mt[p]) ? cur + p * WT_HDR : 0;
        if (s) memcpy(st_buf, s, n); else memset(st_buf, 0, n);   /* (the driver wants RAM sources) */
        crc = st_crc32_add(crc, st_buf, n);
        if ((rc = st_prog(base + ST_PAYLOAD_OFF + p * WT_HDR, st_buf, n)) != 0)
            return rc;
    }
    h.magic = ST_MAGIC;
    h.type = (uint16_t)OBJ_WTDIR;
    h.slot = (uint16_t)c;
    h.seq = wt_x.dseq + 1u;
    h.len = WT_DIRLEN;
    h.crc = ~crc;
    h.rsv[0] = h.rsv[1] = 0xFFFFFFFFu;
    h.hcrc = st_crc32(&h, sizeof h - 4u);
    if ((rc = st_prog(base, &h, sizeof h)) != 0)          /* the commit record, last */
        return rc;
    if (wt_dir_ok(c, &chk) || memcmp(&chk, &h, sizeof h))
        return -7;                                       /* (a part that did not take it: the old copy stays current) */
    wt_x.dc = (uint8_t)c;
    wt_x.dseq = h.seq;
    wt_scan();
    return 0;
}
C2_IN static void wt_meta_gen(uint8_t *mt, uint32_t k)    /* slot k changed */
{
    uint32_t g = (uint32_t)mt[8u + 2u * k] | (uint32_t)mt[9u + 2u * k] << 8;
    g = (g + 1u) & 0xFFFFu;
    mt[8u + 2u * k] = (uint8_t)g; mt[9u + 2u * k] = (uint8_t)(g >> 8);
}
/* the meta as it is, into mt (64 B): sec, gen, ers; (v1.4b3) a slot this firmware cannot keep (U7, U8; sector 0 or 1:
 * the second code segment's) let go in it (its sector 0xFF, its generation + 1, so its header is written as empty by
 * the next commit, whichever it is): the entries let go */
C2_IN static uint32_t wt_meta_get(uint8_t *mt)
{
    const uint8_t *m = wt_meta();
    uint32_t k, n = 0;
    if (m)
        memcpy(mt, m, 64u);
    else {
        memset(mt, 0, 64u);
        memset(mt, 0xFF, WT_NS);
    }
    for (k = 0; k < WT_NS; k++)
        if (mt[k] != 0xFFu && (k >= WT_NU || !wt_sok(mt[k]))) {
            mt[k] = 0xFFu;
            wt_meta_gen(mt, k);
            n++;
        }
    return n;
}
/* (power-on, persist_boot: the plain window set by bt_hw_seg) the newest valid directory, then the mirror; (v1.4b3)
 * what v1.3 left in U7, U8 or sectors 0, 1 dropped from it (one commit; a power cut: the next power-on again) */
C2_FN static void wt_boot(void)
{
    st_hdr_t a, b;
    uint8_t mt[64];
    int va = wt_dir_ok(0, &a) == 0, vb = wt_dir_ok(1, &b) == 0;
    wt_x.dc = vb && (!va || (b.seq != a.seq && b.seq - a.seq < 0x80000000u)) ? 1u : va ? 0u : 2u;
    wt_x.dseq = wt_x.dc == 1u ? b.seq : wt_x.dc == 0u ? a.seq : 0u;
    wt_x.on = 0;
    if (wt_x.dc < 2u && wt_meta_get(mt) && !wt_commit(0xFFu, 0, 0xFFu, 0, mt))
        return;                                          /* (wt_commit scanned the new one) */
    wt_scan();
}

/* ---- a table in: begin (a sector erased), data (programmed as it comes, the header staged), end (checked, committed) */
/* begin slot k's record of size bytes (256 + frames x 128) and CRC-32 crc: rc 0, 1 arguments, 4 the flash */
C2_IN static uint32_t wt_begin(uint32_t k, uint32_t size, uint32_t crc)
{
    uint32_t s, best = WT_NS, used = 0, f;
    if (k >= WT_NU || size <= WT_HDR || size > WT_HDR + WT_MAXF * WT_N || (size - WT_HDR) % WT_N)
        return 1;
    for (s = 0; s < WT_NS; s++)                          /* (every sector the directory names: one it still names for a
                                                          * slot let go, its drop not committed, is not taken either) */
        if (wt_msec(s) < WT_NS)
            used |= 1u << wt_msec(s);
    for (s = WT_S0; s < WT_NS; s++)                      /* a free sector (2 .. 7), the one erased least */
        if (!(used >> s & 1u) && (best == WT_NS || wt_mers(s) < wt_mers(best)))
            best = s;
    wt_x.inpl = best == WT_NS;
    if (wt_x.inpl) {                                     /* (all six full: the slot's own sector, let go first) */
        best = wt_msec(k);
        if (!wt_sok(best))
            return 1;
        f = irq_save();
        wt_m.has = (uint8_t)(wt_m.has & ~(1u << k));
        wt_recalc();
        irq_restore(f);
    }
    wt_x.on = 0;
    if (st_erase(WT_DATA + best * ST_SECTOR))
        return 4;
    wt_x.slot = (uint8_t)k;
    wt_x.sec = (uint8_t)best;
    wt_x.size = size;
    wt_x.crc = crc;
    wt_x.pos = 0;
    wt_x.gen = ++proj_wire_gen;                         /* (the header staged in proj_wire: a backup's copy there is stale) */
    wt_x.on = 1;
    return 0;
}
/* n bytes d (RAM) at offset off of the record: 0, 1 not the next ones, 4 the flash, 5 no transfer */
C2_IN static uint32_t wt_data(uint32_t k, uint32_t off, const uint8_t *d, uint32_t n)
{
    if (!wt_x.on || k != wt_x.slot || wt_x.gen != proj_wire_gen)
        return 5;
    if (off != wt_x.pos || !n || n > wt_x.size - off)
        return 1;
    while (n) {
        uint32_t c;
        if (off < WT_HDR) {                              /* the header: staged, written with the directory */
            c = WT_HDR - off < n ? WT_HDR - off : n;
            memcpy(proj_wire_u.raw + off, d, c);
        } else {
            c = n;
            if (st_prog(WT_DATA + wt_x.sec * ST_SECTOR + off - WT_HDR, d, c)) {
                wt_x.on = 0;
                return 4;
            }
        }
        off += c, d += c, n -= c;
    }
    wt_x.pos = off;
    return 0;
}
/* the record whole and right: the slot's in the directory. rc 0, 2 its CRC or header wrong (nothing changes), 4 the
 * flash, 5 no transfer; *id its id (the header's CRC) */
C2_IN static uint32_t wt_end(uint32_t k, uint32_t *id)
{
    const uint8_t *h = proj_wire_u.raw, *d = WT_XIP(WT_DATA + wt_x.sec * ST_SECTOR);
    uint8_t mt[64];
    uint32_t i;
    if (!wt_x.on || k != wt_x.slot || wt_x.gen != proj_wire_gen)
        return 5;
    wt_x.on = 0;
    if (wt_x.pos != wt_x.size || h[5] * WT_N + WT_HDR != wt_x.size ||
        ~st_crc32_add(st_crc32_add(0xFFFFFFFFu, h, WT_HDR), d, wt_x.size - WT_HDR) != wt_x.crc || !wt_valid(h, d))
        return 2;
    for (i = 12; i < 24u; i++)                           /* (the name: the device's font) */
        if (proj_wire_u.raw[i] < 0x20u || proj_wire_u.raw[i] > 0x7Eu)
            proj_wire_u.raw[i] = ' ';
    wt_meta_get(mt);
    mt[k] = wt_x.sec;
    wt_meta_gen(mt, k);
    {
        uint32_t e = wt_le32(mt + 24u + 4u * wt_x.sec) + 1u;
        mt[24u + 4u * wt_x.sec] = (uint8_t)e; mt[25u + 4u * wt_x.sec] = (uint8_t)(e >> 8);
        mt[26u + 4u * wt_x.sec] = (uint8_t)(e >> 16); mt[27u + 4u * wt_x.sec] = (uint8_t)(e >> 24);
    }
    if (wt_commit(k, h, 0xFFu, 0, mt))
        return 4;
    *id = wt_le32(h + 24);
    {   /* (the music now plays this one: what it expects there) */
        uint32_t f = irq_save();
        if (wt_m.want[k]) wt_m.want[k] = *id;
        wt_recalc();
        irq_restore(f);
    }
    return 0;
}
/* op 0 DELETE slot a, 1 RENAME a to name (12 ASCII), 2 MOVE a to b (swapped with what b holds): rc 0, 1 arguments, 4
 * the flash, 6 an empty slot */
C2_IN static uint32_t wt_op(uint32_t op, uint32_t a, uint32_t b, const uint8_t *name)
{
    uint8_t mt[64], *ea = proj_wire_u.raw, *eb = proj_wire_u.raw + WT_HDR;
    const uint8_t *cur = wt_x.dc < 2u ? WT_XIP(WT_DIRSEC(wt_x.dc) + ST_PAYLOAD_OFF) : 0;
    uint32_t i;
    if (op > 2u || a >= WT_NU || (op == 2u && (b >= WT_NU || b == a)))
        return 1;
    if (!wt_live(a) && (op < 2u || !wt_live(b)))
        return 6;
    wt_x.on = 0;
    proj_wire_gen++;                                     /* (proj_wire's staging used: a backup's copy there stale) */
    wt_meta_get(mt);
    wt_meta_gen(mt, a);
    if (op == 0u) {                                      /* (its sector free: erased when a table needs it) */
        mt[a] = 0xFFu;
        return wt_commit(a, 0, 0xFFu, 0, mt) ? 4u : 0u;
    }
    if (op == 1u) {
        memcpy(ea, cur + a * WT_HDR, WT_HDR);
        for (i = 0; i < 12u; i++)
            ea[12u + i] = name[i] >= 0x20u && name[i] <= 0x7Eu ? name[i] : ' ';
        return wt_commit(a, ea, 0xFFu, 0, mt) ? 4u : 0u;
    }
    if (wt_live(b)) memcpy(ea, cur + b * WT_HDR, WT_HDR);
    if (wt_live(a)) memcpy(eb, cur + a * WT_HDR, WT_HDR);
    i = mt[a]; mt[a] = mt[b]; mt[b] = (uint8_t)i;
    wt_meta_gen(mt, b);
    return wt_commit(a, wt_sok(mt[a]) ? ea : 0, b, wt_sok(mt[b]) ? eb : 0, mt) ? 4u : 0u;
}
/* slot k's record (header, then its frames) as stored: its size (0: none), p at byte off (in place) */
C2_IN static uint32_t wt_record(uint32_t k, uint32_t off, const uint8_t **p)
{
    uint32_t s = k < WT_NU ? wt_msec(k) : 0xFFu, size;
    const uint8_t *h;
    if (!wt_sok(s))
        return 0;
    h = WT_XIP(WT_DIRSEC(wt_x.dc) + ST_PAYLOAD_OFF + k * WT_HDR);
    size = WT_HDR + (h[5] > WT_MAXF ? WT_MAXF : h[5]) * WT_N;
    *p = off < WT_HDR ? h + off : WT_XIP(WT_DATA + s * ST_SECTOR + off - WT_HDR);
    return size;
}
