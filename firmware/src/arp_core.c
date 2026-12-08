/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Juan Ignacio Antonucci (Juan Jiant) */
/* From the BYTE session's design (2026-12-07), with its 2-page change applied: only MODE ORD keeps the played order. */
#include "arp_core.h"
#define AC_Q(w) ((w) & 63u)
#define AC_CYC(w) (((w) >> 6) & 63u)
#define AC_K(w) (((w) >> 12) & 127u)
#define AC_RND(w) (((w) >> 19) & 255u)
#define AC_PASS(w) (((w) >> 27) & 15u)
#define ARPC_START 0x80000000u
#define AC_PACK(q, c, k, r, p) ((uint32_t)(q) | (uint32_t)(c) << 6 | (uint32_t)(k) << 12 | (uint32_t)(r) << 19 | ((uint32_t)(p) & 15u) << 27)
/* (FM: no table, the sound's constants stay where they were) BYTE's RCP[n], ceil(65536 / n) (RCP[1] 65535), by shifts and
 * subtractions: no division */
static uint32_t ac_rcp(uint32_t n)
{
    uint32_t x = 65535u + n, q = 0, b;
    if (n <= 1u) return 65535u;
    for (b = 1u << 15; b; b >>= 1)
        if (x >= n * b) { x -= n * b; q |= b; }
    return q;
}
#define AC_RCP(n) ac_rcp(n)
static uint32_t ac_div(uint32_t x, uint32_t n) { uint32_t q = n > 1u ? (x * AC_RCP(n)) >> 16 : x; return q * n > x ? q - 1u : q; }
static uint32_t ac_mod(uint32_t x, uint32_t n) { return x - ac_div(x, n) * n; }
static uint32_t ac_eu(uint32_t q, uint32_t h, uint32_t n) { return h && ac_mod(q * h, n) < h; }
static uint32_t ac_lfsr(uint32_t r) { return (r >> 1) ^ (-(r & 1u) & 0xB8u); }
static int32_t ac_clamp(int32_t x, int32_t lo, int32_t hi) { return x < lo ? lo : x > hi ? hi : x; }
static uint32_t ac_steps(const arpc_par_t *p) { return p->steps < 1u ? 1u : p->steps > 32u ? 32u : p->steps; }
static uint32_t ac_legacy(const arpc_par_t *p) { return !p->hits || p->hits >= ac_steps(p); }
ARPC_API uint32_t arpc_hit(const arpc_par_t *p, uint32_t j) { uint32_t n = ac_steps(p); return ac_legacy(p) || ac_eu(ac_mod(j + n - ac_mod(p->rot, n), n), p->hits, n); }
ARPC_API uint32_t arpc_dest_bits(uint32_t d) { return d - 1u < 4u ? 1u << (d - 1u) : d - 9u < 4u ? (0x7653u >> ((d - 9u) * 4u)) & 15u : 0u; }   /* (TIMB DEC PAN CUT, TD TP DP TDP) */
ARPC_API void arpc_start(arpc_st_t *s, const arpc_par_t *p, uint8_t seed) { uint32_t n = ac_steps(p); s->w = ARPC_START | AC_PACK(ac_mod(n - ac_mod(p->rot, n), n), 0, 0, seed ? seed : 0x5Au, 0); s->mv = 128; }
static uint32_t ac_cyc(uint32_t m, uint32_t len, uint32_t n)
{
    if (m == ARPC_UPDN || m == ARPC_DNUP || m == ARPC_MIRROR) return len > 1u ? 2u * len - 2u : 1u;
    if (m == ARPC_PINKY || m == ARPC_THUMB) return len > 1u ? 2u * len - 2u : 1u;
    if (m == ARPC_HARM || m == ARPC_INV) return n;
    if (m == ARPC_TRIAD) return 3u * len;
    if (m == ARPC_CHAOS) return 128u;                  /* (its cursor the map's value, 1 .. 127) */
    return len;
}
/* (V10.8.99) SKIP's and SHUFFL's stride: the first of 2 3 5 7 11 (from the i-th, i < 5) under len that does not divide
 * it, prime: coprime to len, every note once in len steps; 1 (UP) when none (len 1, 2) */
static uint32_t ac_stride(uint32_t len, uint32_t i)
{
    uint32_t c, p;
    for (c = 0; c < 5u; c++, i++) {
        p = (0xB7532u >> ((i >= 5u ? i - 5u : i) * 4u)) & 15u;
        if (p < len && ac_mod(len, p)) return p;
    }
    return 1u;
}
/* (FM: no note list, flash) note j of the list BYTE's core builds: the notes a (n) over oc octaves, each octave o shifted
 * UP o, DN oc - 1 - o, CTR 0 +1 -1 +2; j = n x oc: UP+8's, the first an octave over the top (its octave in *o) */
static uint32_t ac_at(const uint8_t *a, uint32_t n, uint32_t oc, uint32_t dir, uint32_t j, uint32_t *o)
{
    uint32_t k = 0;
    int32_t sh;
    while (j >= n) { j -= n; k++; }
    *o = k;
    sh = k >= oc ? (int32_t)oc : dir == ARPC_ODN ? (int32_t)(oc - 1u - k) :
         dir == ARPC_OCTR ? ((k & 1u) ? (int32_t)((k + 1u) >> 1) : -(int32_t)(k >> 1)) : (int32_t)k;
    return (uint32_t)ac_clamp((int32_t)a[j] + 12 * sh, 0, 127);
}
ARPC_API uint32_t arpc_step(arpc_st_t *s, const arpc_par_t *p, const uint8_t *notes, uint32_t n, uint8_t vel, arpc_ev_t *ev)
{
    uint8_t a[ARPC_MAXN];
    uint32_t w = s->w, q = AC_Q(w), cy = AC_CYC(w), k = AC_K(w), rnd = AC_RND(w), pass = AC_PASS(w);
    uint32_t ns = ac_steps(p), oc = p->oct < 1u ? 1u : p->oct > 4u ? 4u : p->oct, len, i, j, m = p->mode, src = p->src;
    uint32_t hit, acc, cl, ix = 0, tone, octi, up = 0;
    int32_t v, mod;
    ev->n = 0; ev->vel = vel; ev->gate = p->gate ? p->gate : 64u; ev->ratch = 1; ev->acc = 0; ev->mod = 0;
    if (!n || !m) return 0;
    if (n > ARPC_MAXN) n = ARPC_MAXN;
    if (!rnd) rnd = 0x5Au;
    hit = ac_legacy(p) || ac_eu(q, p->hits, ns);
    acc = hit && !ac_legacy(p) && ac_eu(q ? ac_div((q - 1u) * p->hits, ns) + 1u : 0u, (p->hits + 1u) >> 1, p->hits);
    for (i = 0; i < n; i++) a[i] = notes[i];
    if (!p->order && m != ARPC_ORD && m != ARPC_REPEAT)   /* (ORD: as played, whatever ORDER says) */
        for (i = 1; i < n; i++)
            for (j = i; j > 0 && a[j - 1] > a[j]; j--) { uint8_t x = a[j]; a[j] = a[j - 1]; a[j - 1] = x; }
    if (m == ARPC_REPEAT) { a[0] = a[n - 1u]; oc = 1; n = 1; }   /* (the last played, alone) */
    len = n * oc + (m == ARPC_UP8 || m == ARPC_MIRROR);   /* (MIRROR: UPDN over UP+8's list) */
    if (hit) {
        cl = ac_cyc(m, len, n);
        if (k >= cl) k = 0;
        if ((m == ARPC_INV && pass >= (n > 1u ? 2u * n - 2u : 1u)) || (m == ARPC_HARM && pass + n > len))
            pass = 0;                                   /* (fewer notes held mid-phrase: a pass out of range) */
        rnd = ac_lfsr(rnd);
        switch (m) {
        case ARPC_DN: ix = len - 1u - k; break;
        case ARPC_UPDN: case ARPC_MIRROR: ix = k < len ? k : cl - k; break;
        case ARPC_DNUP: ix = k < len ? len - 1u - k : k - (len - 1u); break;
        case ARPC_RND: ix = (rnd * len) >> 8; break;
        case ARPC_CONV: case ARPC_DIVG: j = m == ARPC_DIVG ? len - 1u - k : k; ix = (j & 1u) ? len - 1u - (j >> 1) : j >> 1; break;
        case ARPC_PINKY: ix = len < 2u ? 0u : (k & 1u) ? len - 1u : k >> 1; break;
        case ARPC_THUMB: ix = len < 2u ? 0u : (k & 1u) ? 1u + (k >> 1) : 0u; break;
        case ARPC_HARM: ix = pass + k; while (ix >= len) ix -= n; break;
        case ARPC_INV: ix = (pass < n ? pass : 2u * n - 2u - pass) + k; while (ix >= len) ix -= n; break;
        case ARPC_SPIRAL: j = (len - 1u) >> 1; ix = (k & 1u) ? j + ((k + 1u) >> 1) : j - (k >> 1); break;
        case ARPC_SKIP: ix = ac_mod(k * ac_stride(len, 0), len); break;
        case ARPC_SHUFFL: ix = ac_mod(k * ac_stride(len, pass >> 2) + pass, len); break;
        case ARPC_STAIR: ix = pass + k; while (ix >= len) ix -= len; break;   /* (fewer notes held: PASS past them) */
        case ARPC_CHAOS:                            /* (x' = 3.9 x (1 - x) on 0 .. 127, the LFSR's bit in) */
            j = k ? k : (rnd | 1u) & 127u;
            j = ((j * (128u - j) * 499u) >> 14) ^ (rnd & 1u);
            k = j ? j : (rnd | 1u) & 127u;
            ix = (k * len) >> 7;
            break;
        case ARPC_TRIAD:                            /* (k: the note k / 3, its third k % 3) */
            j = ac_div(k, 3u);
            ix = j + 2u * (k - 3u * j);
            while (ix >= len) { ix -= len; up = 1; }   /* (past the top: an octave up, one at most) */
            break;
        default: ix = k; break;                     /* (UP ORD REPEAT UP+8 WALK STACK2 BOUNCE) */
        }
        if (ix >= len) ix = len - 1u;
        j = ac_at(a, n, oc, p->odir, ix, &octi);
        tone = ix - octi * n;
        if (m == ARPC_CHORD) {
            for (i = 0; i < n && i < 4u; i++) ev->note[i] = (uint8_t)ac_clamp((int32_t)a[i] + 12 * (int32_t)(pass < oc ? pass : 0), 0, 127);
            ev->n = (uint8_t)(n < 4u ? n : 4u);
        } else {
            ev->note[0] = (uint8_t)(up ? ac_clamp((int32_t)j + 12 * (int32_t)up, 0, 127) : (int32_t)j);
            ev->n = 1;
            if (m == ARPC_STACK2 && ix + 2u < len) ev->note[ev->n++] = (uint8_t)ac_at(a, n, oc, p->odir, ix + 2u, &i);
        }
        if (src <= ARPC_S_OCT) {                    /* (STEP NOTE OCT: 0 .. their last, -127 .. 128) */
            uint32_t x = src == ARPC_S_STEP ? q : src == ARPC_S_NOTE ? tone : octi, d = (src == ARPC_S_STEP ? ns : src == ARPC_S_NOTE ? n : oc) - 1u;
            v = d ? (int32_t)((x * (255u * AC_RCP(d))) >> 16) - 127 : src == ARPC_S_OCT ? -127 : 0;
        } else
            v = src == ARPC_S_ACC ? (acc ? 127 : 0) : src == ARPC_S_E2 ? (ac_eu(q + ((cy & 1u) ? ns : 0u), p->e2, 2u * ns) ? 127 : 0) : (int32_t)rnd - 128;
        mod = ac_clamp((v * p->amt * 41) >> 12, -127, 127);
        ev->mod = (int8_t)mod;
        ev->acc = (uint8_t)acc;
        v = (int32_t)vel + (acc ? 16 : 0);
        if (p->dest == ARPC_D_VEL) v += mod >> 1;
        else if (p->dest == ARPC_D_GATE) ev->gate = (uint8_t)ac_clamp((int32_t)ev->gate + (((int32_t)ev->gate * mod) >> 7), 1, 127);
        else if (p->dest == ARPC_D_RATCH) ev->ratch = (uint8_t)(mod > 90 ? 3 : mod > 40 ? 2 : 1);
        else if (p->dest == ARPC_D_OCT && (mod > 63 || mod < -63))
            for (i = 0; i < ev->n; i++) ev->note[i] = (uint8_t)ac_clamp((int32_t)ev->note[i] + (mod > 63 ? 12 : -12), 0, 127);
        ev->vel = (uint8_t)ac_clamp(v, 1, 127);
        s->mv = (uint8_t)(128 + mod);
        if (m == ARPC_WALK)
            k = len < 2u ? 0u : !ix ? 1u : ix == len - 1u ? ix - 1u : (rnd & 1u) ? ix + 1u : ix - 1u;
        else if (m == ARPC_CHORD) { if (++pass >= oc) pass = 0; }
        else if (m == ARPC_BOUNCE) {                /* (PASS bit 0: down; an accent turns it, an end too) */
            j = (pass & 1u) ^ acc;
            if (len < 2u) j = 0;
            else if (j ? !ix : ix + 1u >= len) j ^= 1u;
            k = len < 2u ? 0u : j ? ix - 1u : ix + 1u;
            pass = j;
        } else if (m == ARPC_CHAOS) {}              /* (k: the map's value) */
        else if (++k >= cl) {
            k = 0;
            if (m == ARPC_STAIR && (++pass >= len || pass >= 16u)) pass = 0;
            if (m == ARPC_SHUFFL) pass = rnd & 15u;
            if (m == ARPC_HARM && ++pass + n > len) pass = 0;
            if (m == ARPC_INV && ++pass >= (n > 1u ? 2u * n - 2u : 1u)) pass = 0;
        }
    }
    if (++q >= ns) { q = 0; cy = (cy + 1u) & 63u; }
    s->w = AC_PACK(q, cy, k, rnd, pass);
    return ev->n;
}
