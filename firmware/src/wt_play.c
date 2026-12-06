/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Juan Ignacio Antonucci (Juan Jiant) */
/* (v1.3b5) User wavetables, the sound's side: the tables JIANT Studio's converter made (web/wavetables, the .jwt record)
 * and sent to the FM-1 (wt_store.c, the editor's WT_* commands), played by WAVE (A = U1 .. U6, after the 16 formulas),
 * DRUM-W's pads (TABLE A / B = U1 .. U6) and FUNC's wt(16 .. 21). (v1.4b3) Six slots, as JIANT FM (v1.3b5 .. v1.4b2:
 * eight): the directory keeps its eight entries (its format, the projects' ids, DRUM-W's rows as they were), U7 and U8
 * never hold a table any more, and a project naming one shows "U7 ?" and plays its formula, as a missing table does.
 *
 * Where they are (hal/fm1_flash.h): the frames of slot k in one 4 KiB sector of 0xD2000 .. 0xD7FFF (sectors 2 .. 7 of
 * 0xD0000: 0 and 1 the second code segment's since v1.4b3; 32 frames x 128 points, int8 codes), its 256-byte .jwt header (name, frame gains, encoding, the DRUM-W rows, the CRC-32) in the
 * directory (0xDA000 / 0xDB000, A/B: wt_store.c). Both read in place through the plain XIP window (as the Bluetooth
 * segment is), never copied: there is no RAM for a table. The mirror below (wt_m) says where; the main loop alone
 * changes it (wt_store.c), with the interrupts off and core 1 parked (irq_save), and never while a sector it names is
 * erased: a table is written into a free sector, and an overwritten one is let go first (wt_m.ok).
 *
 * The decoder (web/wavetables/wt-device.h, the converter's preview decodes the same): a code c of frame f is
 *     v = LUT[c] x (gain[f] + 1) >> 8          LUT: enc 0 LINEAR c x 256, enc 1 MULAW (mu 7, 127 -> 32512)
 * run at frame-build time only: WAVE's eight RAM frames (the part's COMB line, eng_wave.c wf_build: one frame a block)
 * are made from the two stored frames round each grid position (wt_uframe), read per sample exactly as the formulas'
 * frames are (wf_read). Where WAVE has no frames (COMB METAL HIVE on the line, CAOS, QUANT, the white punch-ins, the
 * few blocks the frames take), wt_uread reads the stored frames directly. A slot missing, damaged, being rewritten or
 * not the table the music was saved with (wt_m.ok) plays its formula: U3 the third formula (A's value 18 % 16, as the
 * code always read it), and says "U3 ?".
 * GEN and the randomisers never pick a user table (params.c desc_rmax). */
#define WT_NS 8u                                         /* the directory's entries (its format: v1.3b5's U1 .. U8) */
#define WT_NU 6u                                         /* (v1.4b3) the slots that hold a table: U1 .. U6 */
#define WT_S0 2u                                         /* (v1.4b3) the first sector a table may take (0, 1: seg2's) */
#define WT_U0 16u                                        /* WAVE A's first user value (after the 16 formulas) */
#define WT_HDR 256u                                      /* a .jwt header: one flash page */
#define WT_N 128u                                        /* points a frame (WAVE's WF_N) */
#define WT_MAXF 32u                                      /* frames a table: one 4 KiB sector of int8 codes */
#define WT_DATA 0xD0000u                                 /* the tables' sectors (8 in the format; 2 .. 7 used: WT_S0) */
#define WT_DIR 0xDA000u                                  /* the directory, A (B 0xDB000) */
#define WT_META (WT_NS * WT_HDR)                         /* in its payload: the 8 headers, then sec[8] gen[8] ers[8] */
#define WT_DIRLEN (WT_META + 64u)
#define WT_H_GAIN 164u                                   /* a header's frame gains (.jwt) */
#define WT_H_DW 32u                                      /* .. its DRUM-W rows, int8 [4][33] */
#ifndef WT_XIP
#ifdef WT_HOST
static const uint8_t *wt_host_nor;                       /* (a host build without a simulated NOR: nothing is played) */
#define WT_XIP(off) (wt_host_nor + (off))
#else
#include "fm1_xip.h"
#define WT_XIP(off) ((const uint8_t *)FM1_XIP(off))     /* (the plain window: fl_plain_window_init, bt_hw_seg) */
#endif
#endif
typedef struct {
    uint32_t dir;                                        /* the directory's payload in flash (its 8 headers) */
    uint32_t crc[WT_NS];                                 /* each table's id: its .jwt CRC-32 */
    uint32_t want[WT_NS];                                /* the music's: the id it was saved with (0: any) */
    uint16_t gen[WT_NS];                                 /* each slot's generation (a new table: + 1) */
    uint8_t sec[WT_NS], nf[WT_NS], enc[WT_NS], gf[WT_NS];   /* its sector, frames, encoding, gains on */
    uint8_t has, ok, bad;                                /* bit k: holds a good table; may play it; holds a damaged one */
    uint8_t dwg;                                         /* DRUM-W's rows copied for .. (bit k: wt_dw_take) */
} wt_mirror_t;
static wt_mirror_t wt_m __attribute__((section(".pool"), aligned(4)));
static int16_t wt_mu[128] __attribute__((section(".pool"), aligned(4)));   /* MULAW's codes 0 .. 127 (RAM: the audio reads it) */

/* a code decoded (g1: the frame's gain + 1) */
static inline int32_t wt_dec(int32_t c, uint32_t enc, uint32_t g1)
{
    int32_t v = !enc ? c * 256 : c >= 0 ? wt_mu[c] : c == -128 ? -32768 : -wt_mu[-c];
    return (v * (int32_t)g1) >> 8;
}
static inline uint32_t wt_g1(uint32_t k, uint32_t f)     /* frame f's gain + 1 (no gains: x 1) */
{
    return wt_m.gf[k] ? (uint32_t)WT_XIP(wt_m.dir + k * WT_HDR + WT_H_GAIN)[f] + 1u : 256u;
}
/* (WAVE, wave_block) the user table's grid: eight frames across the span POS moves (six with B's two), one at rest:
 * frame k at POS g0 + k gs (Q8), as the formulas that are not linear in A (web/wavetables/wt-core.js userGrid) */
static inline uint32_t wt_grid(int32_t base, int32_t lo, int32_t hi, uint32_t nb, int32_t *g0, int32_t *gs)
{
    uint32_t na;
    if (hi <= lo) {
        *g0 = base, *gs = 0;
        return 1u;
    }
    na = nb ? 6u : 8u;
    *gs = (hi - lo) / (int32_t)(na - 2u) + 1;
    *g0 = base - (base - lo + *gs - 1) / *gs * *gs;
    return na;
}
/* (WAVE, wf_build: once a block, one part's) slot k's frame at POS pq (Q8, 0 .. 127 << 8) into out[128]: the two
 * stored frames round it, decoded and joined linearly (Q12), bit for bit wt-core.js userFrame */
static __attribute__((noinline)) void wt_uframe(uint32_t k, int32_t pq, int16_t *out)
{
    uint32_t nf = wt_m.nf[k], enc = wt_m.enc[k], p = (uint32_t)(pq < 0 ? 0 : pq > (127 << 8) ? (127 << 8) : pq);
    uint32_t s = p * (nf - 1u) * 16u / 127u, i = s >> 12, j = i + 1u < nf ? i + 1u : i, ga = wt_g1(k, i), gb = wt_g1(k, j), n;
    int32_t fr = (int32_t)(s & 4095u);
    const int8_t *a = (const int8_t *)WT_XIP(WT_DATA + wt_m.sec[k] * 4096u) + i * WT_N, *b = a + (j - i) * WT_N;
    for (n = 0; n < WT_N; n++) {
        int32_t x = wt_dec(a[n], enc, ga), y = wt_dec(b[n], enc, gb);
        out[n] = (int16_t)(x + (((y - x) * fr) >> 12));
    }
}
/* a flash function called from the RAM code placed lowest (.hot_text.lo: the flash's end is past its call's reach),
 * through a pointer the compiler cannot fold back (as hal/fm1_flash.h FL_FAR) */
static inline void *wt_far(void *p) { void *volatile q = p; return q; }
#define WT_FAR(fn) ((__typeof__(&fn))wt_far((void *)&fn))
/* (WAVE, wave_part: no frames) slot k read straight from flash: n samples at phases W (a turn 65536), POS pos[i] (FIX,
 * 0 .. 127 x 516: CAOS moves it a sample) -> y (2 x the point, as wf_read's); between two points and two stored frames */
static __attribute__((noinline)) void wt_uread(uint32_t k, const uint32_t *W, const uint32_t *pos, uint32_t n, uint32_t *y)
{
    uint32_t nf = wt_m.nf[k], enc = wt_m.enc[k], i, last = 0xFFFFFFFFu, ga = 256u, gb = 256u;
    const int8_t *d = (const int8_t *)WT_XIP(WT_DATA + wt_m.sec[k] * 4096u), *a = d, *b = d;
    int32_t fr = 0;
    for (i = 0; i < n; i++) {
        uint32_t ps = pos[i] * 8129u >> 22, w = W[i] & 0xFFFFu, j = w >> 9, j1 = (j + 1u) & (WT_N - 1u);
        int32_t x = (int32_t)(w & 511u), u, v;
        if (ps != last) {                                /* (POS moved: its two frames) */
            uint32_t s = ps * (nf - 1u) * 4096u / 127u, f0 = s >> 12, f1 = f0 + 1u < nf ? f0 + 1u : f0;
            last = ps, fr = (int32_t)(s & 4095u);
            a = d + f0 * WT_N, b = d + f1 * WT_N, ga = wt_g1(k, f0), gb = wt_g1(k, f1);
        }
        u = wt_dec(a[j], enc, ga);
        u += ((wt_dec(a[j1], enc, ga) - u) * x) >> 9;
        v = wt_dec(b[j], enc, gb);
        v += ((wt_dec(b[j1], enc, gb) - v) * x) >> 9;
        y[i] = (uint32_t)((u + (((v - u) * fr) >> 12)) * 2);
    }
}

#ifndef WT_PURE                                          /* (web/wavetables/test_wt.mjs builds the reader above alone) */
/* WAVE A's user table: its slot + 1 when part p's A names one it may play (1 .. 6), else 0 (a formula, or U_k missing:
 * the formula p[P_E0] % 16) */
static inline __attribute__((always_inline)) uint32_t wt_ua(const int16_t *p)
{
    uint32_t a = (uint32_t)p[P_E0] - WT_U0;
    return a < WT_NU && (wt_m.ok >> a & 1u) ? a + 1u : 0u;
}
/* the frames' key bits of a user table (eng_wave.c wave_block: bits 25 .. 30, beside A B, the layout, the warp): which
 * slot and its generation, so a table rewritten is drawn again */
static inline uint32_t wt_ukey(uint32_t us) { return us ? (8u | (us - 1u)) << 25 | (uint32_t)(wt_m.gen[us - 1u] & 3u) << 29 : 0u; }

/* MULAW's table, from the flash (the second code segment's: wt_store.c reads it, as it sets the mirror) into the RAM the
 * audio reads */
C2_RO static const int16_t WT_MU[128] = {
    0, 77, 155, 234, 314, 396, 479, 564, 650, 737, 826, 917, 1008, 1102, 1197, 1293, 1391, 1491, 1592, 1695, 1800, 1906,
    2014, 2124, 2236, 2349, 2465, 2582, 2701, 2823, 2946, 3071, 3199, 3328, 3460, 3594, 3730, 3868, 4008, 4151, 4296, 4444,
    4594, 4747, 4902, 5059, 5219, 5382, 5548, 5716, 5887, 6061, 6238, 6417, 6600, 6785, 6974, 7166, 7361, 7559, 7761, 7965,
    8174, 8385, 8600, 8819, 9041, 9267, 9497, 9730, 9967, 10209, 10454, 10703, 10957, 11214, 11476, 11742, 12013, 12288,
    12567, 12851, 13140, 13434, 13732, 14035, 14344, 14657, 14976, 15300, 15629, 15964, 16304, 16650, 17001, 17359, 17722,
    18091, 18466, 18848, 19236, 19630, 20031, 20438, 20852, 21273, 21701, 22136, 22578, 23027, 23484, 23948, 24421, 24900,
    25388, 25884, 26388, 26900, 27421, 27950, 28488, 29035, 29591, 30156, 30731, 31315, 31909, 32512};   /* round(32512 x
                                                         * (8^(c / 127) - 1) / 7): wt-core.js LUT[1], checked by test_wt */
/* the music may play slot k: it holds a good table, the one the music was saved with (or the music names none) */
static void wt_recalc(void)
{
    uint32_t k, ok = 0;
    for (k = 0; k < WT_NS; k++)
        if ((wt_m.has >> k & 1u) && (!wt_m.want[k] || wt_m.want[k] == wt_m.crc[k]))
            ok |= 1u << k;
    wt_m.ok = (uint8_t)ok;
}
/* slot k into mirror m as the directory at dir (its payload) holds it, in sector sec, generation gen; good: its frames
 * checked (wt_store.c wt_scan; the tests) */
C2_IN static void wt_mirror_slot(wt_mirror_t *m, uint32_t dir, uint32_t k, uint32_t sec, uint32_t gen, int good)
{
    const uint8_t *h = WT_XIP(dir + k * WT_HDR);
    uint32_t b = 1u << k;
    if (!wt_mu[127])
        memcpy(wt_mu, WT_MU, sizeof wt_mu);
    m->dir = dir;
    m->sec[k] = (uint8_t)sec;
    m->gen[k] = (uint16_t)gen;
    m->nf[k] = h[5];
    m->enc[k] = h[9];
    m->gf[k] = (uint8_t)(h[8] >> 2 & 1u);
    m->crc[k] = (uint32_t)h[24] | (uint32_t)h[25] << 8 | (uint32_t)h[26] << 16 | (uint32_t)h[27] << 24;
    m->has = (uint8_t)(good ? m->has | b : m->has & ~b);
    m->bad = (uint8_t)(sec < WT_NS && !good ? m->bad | b : m->bad & ~b);
}
/* (project.c) the music's ids: what it was saved with (a project's 'W' 'T'), for its user tables only */
static uint32_t wt_used(void);
static void wt_want_set(const uint32_t *id)
{
    uint32_t k;
    for (k = 0; k < WT_NS; k++)
        wt_m.want[k] = id ? id[k] : 0u;
    wt_recalc();
}
static void wt_want_get(uint32_t *id)                    /* .. as it is now: a table there its id, else what was asked */
{
    uint32_t k, u = wt_used();
    for (k = 0; k < WT_NS; k++)
        id[k] = !(u >> k & 1u) ? 0u : (wt_m.has >> k & 1u) ? wt_m.crc[k] : wt_m.want[k];
}
/* slot k's name (12 characters, its trailing spaces cut) into s (13 bytes): "" when it is empty */
static void wt_name(uint32_t k, char *s)
{
    uint32_t i, n = 0;
    s[0] = 0;
    if (k >= WT_NU || !wt_m.dir || (!(wt_m.has >> k & 1u) && !(wt_m.bad >> k & 1u)))
        return;
    for (i = 0; i < 12u; i++) {
        uint8_t c = WT_XIP(wt_m.dir + k * WT_HDR + 12u)[i];
        s[i] = (char)(c >= 0x20u && c < 0x7Fu ? c : ' ');
        if (s[i] != ' ')
            n = i + 1u;
    }
    s[n] = 0;
}
/* the value's text a user table shows, at most w characters: its name (U3 without one), "U3 ?" when it cannot play */
static void wt_label(uint32_t k, char *val, uint32_t w)
{
    char nm[13];
    uint32_t i = 0;
    wt_name(k, nm);
    if (k < WT_NU && (wt_m.ok >> k & 1u) && nm[0]) {
        for (; nm[i] && i < w; i++) val[i] = nm[i];
        val[i] = 0;
        return;
    }
    val[0] = 'U'; val[1] = (char)('1' + k % WT_NS); val[2] = 0;
    if (!(k < WT_NU && (wt_m.ok >> k & 1u)) && w >= 4u) val[2] = ' ', val[3] = '?', val[4] = 0;
}
static const char WT_UNM[] = "U1\0U2\0U3\0U4\0U5\0U6\0U7\0U8";   /* (the editor's DESC: params.c desc_nm; U7 U8 a
                                                         * project of v1.3's may name) */
/* (DRUM-W's TABLE A / B, ui_dx.c) table v's name: a formula's, or a user table's (wt_label) */
static const char *wt_tname(uint32_t v)
{
    static char s[8] __attribute__((section(".pool"), aligned(4)));
    if (v < WT_U0)
        return str_nth((const char *)N_WAVEF, v);
    wt_label(v - WT_U0, s, 6u);
    return s;
}
/* (DRUM-W, the main loop: drumx_voice.c dw_poll_ws) slot k's 132 bytes of rows (int8 [4][33]) in flash, 0 when it may not
 * play; *g its generation */
static const int8_t *wt_dw_rows(uint32_t k)
{
    return k < WT_NU && (wt_m.ok >> k & 1u) ? (const int8_t *)WT_XIP(wt_m.dir + k * WT_HDR + WT_H_DW) : 0;
}
#endif
