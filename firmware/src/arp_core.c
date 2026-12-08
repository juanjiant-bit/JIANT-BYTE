/* SPDX-License-Identifier: GPL-3.0-only */
/* arp_core: the harmonic euclidean arpeggiator (arp_core.h; BYTE v1.5.0, the design's core: its statics and macros
 * prefixed arpc_ / ARPC_ for a single-unit build, INV's pass kept in range when notes are let go). Integer only, no division, no statics, no globals:
 * everything through the caller's arpc_st_t (5 bytes) and arpc_par_t. Called once an arp step (event level). */
#include "arp_core.h"
#ifndef ARPC_FN
#define ARPC_FN                                     /* (a host's attribute for the core's functions: BYTE's minsize) */
#endif

#define ARPC_F_Q(w) ((w) & 63u)                          /* the pattern's step, rotated (0..steps-1) */
#define ARPC_F_CYC(w) (((w) >> 6) & 63u)                 /* the pattern's cycles (wraps) */
#define ARPC_F_K(w) (((w) >> 12) & 127u)                 /* the cursor */
#define ARPC_F_RND(w) (((w) >> 19) & 255u)
#define ARPC_F_PASS(w) (((w) >> 27) & 15u)
#define ARPC_START 0x80000000u
#define ARPC_PACK(q, c, k, r, p) ((uint32_t)(q) | (uint32_t)(c) << 6 | (uint32_t)(k) << 12 | (uint32_t)(r) << 19 | ((uint32_t)(p) & 15u) << 27)

/* x mod n (n 1..64, x < 4096) by a reciprocal: no division instruction (FM's rule) */
static const uint16_t ARPC_RCP[65] = {0,     65535, 32768, 21846, 16384, 13108, 10923, 9363, 8192, 7282, 6554, 5958, 5462,
                                 5042,  4682,  4370,  4096,  3856,  3641,  3450,  3277, 3121, 2979, 2850, 2731, 2622,
                                 2521,  2428,  2341,  2260,  2185,  2115,  2048,  1986, 1928, 1873, 1821, 1772, 1725,
                                 1681,  1639,  1599,  1561,  1525,  1490,  1457,  1425, 1395, 1366, 1338, 1311, 1286,
                                 1261,  1237,  1214,  1192,  1171,  1150,  1130,  1111, 1093, 1075, 1058, 1041, 1024};
ARPC_FN static uint32_t arpc_div(uint32_t x, uint32_t n)      /* x / n (x < 4096): ARPC_RCP rounds up, so q is exact or one over */
{
    uint32_t q = n > 1u ? (x * ARPC_RCP[n]) >> 16 : x;
    return q * n > x ? q - 1u : q;
}
ARPC_FN static uint32_t arpc_mod(uint32_t x, uint32_t n) { return x - arpc_div(x, n) * n; }
/* the euclid E(h, n) at step q (rotation already in q): the even spread, as ui_euclid.c eu_hit */
ARPC_FN static uint32_t arpc_eu(uint32_t q, uint32_t h, uint32_t n) { return h && arpc_mod(q * h, n) < h; }
ARPC_FN static uint32_t arpc_lfsr(uint32_t r) { return (r >> 1) ^ (-(r & 1u) & 0xB8u); }   /* 8-bit Galois, 255 states */
ARPC_FN static int32_t arpc_clamp(int32_t x, int32_t lo, int32_t hi) { return x < lo ? lo : x > hi ? hi : x; }
ARPC_FN static uint32_t arpc_steps(const arpc_par_t *p) { return p->steps < 1u ? 1u : p->steps > 32u ? 32u : p->steps; }
ARPC_FN static uint32_t arpc_legacy(const arpc_par_t *p) { return !p->hits || p->hits >= arpc_steps(p); }

ARPC_FN uint32_t arpc_hit(const arpc_par_t *p, uint32_t j)
{
    uint32_t n = arpc_steps(p);
    return arpc_legacy(p) || arpc_eu(arpc_mod(j + n - arpc_mod(p->rot, n), n), p->hits, n);
}
ARPC_FN uint32_t arpc_dest_bits(uint32_t d)
{
    static const uint8_t B[ARPC_NDEST] = {0, 1, 2, 4, 8, 0, 0, 0, 0, 3, 5, 6, 7};
    return d < ARPC_NDEST ? B[d] : 0u;
}
ARPC_FN void arpc_start(arpc_st_t *s, const arpc_par_t *p, uint8_t seed)
{
    uint32_t n = arpc_steps(p);
    s->w = ARPC_START | ARPC_PACK(arpc_mod(n - arpc_mod(p->rot, n), n), 0, 0, seed ? seed : 0x5Au, 0);
    s->mv = 128;
}

/* the cycle the cursor runs over: len notes */
ARPC_FN static uint32_t arpc_cyc(uint32_t m, uint32_t len, uint32_t n)
{
    if (m == ARPC_UPDN || m == ARPC_DNUP) return len > 1u ? 2u * len - 2u : 1u;
    if (m == ARPC_PINKY || m == ARPC_THUMB) return len > 1u ? 2u * len - 2u : 1u;
    if (m == ARPC_HARM || m == ARPC_INV) return n;  /* a pass: the chord's tones */
    return len;
}

ARPC_FN uint32_t arpc_step(arpc_st_t *s, const arpc_par_t *p, const uint8_t *notes, uint32_t n, uint8_t vel, arpc_ev_t *ev)
{
    uint8_t a[ARPC_MAXN], L[ARPC_MAXL + 1];
    uint32_t w = s->w, q = ARPC_F_Q(w), cy = ARPC_F_CYC(w), k = ARPC_F_K(w), rnd = ARPC_F_RND(w), pass = ARPC_F_PASS(w);
    uint32_t ns = arpc_steps(p), oc = p->oct < 1u ? 1u : p->oct > 4u ? 4u : p->oct, len = 0, i, j, o, m = p->mode;
    uint32_t hit, acc, cl, ix = 0, tone, octi;
    int32_t v, mod;
    ev->n = 0; ev->vel = vel; ev->gate = p->gate ? p->gate : 64u; ev->ratch = 1; ev->acc = 0; ev->mod = 0;
    if (!n || !m) return 0;
    if (n > ARPC_MAXN) n = ARPC_MAXN;
    if (!rnd) rnd = 0x5Au;
    /* the rhythm */
    hit = arpc_legacy(p) || arpc_eu(q, p->hits, ns);
    /* the accents: half the hits, spread as a euclid over the hits (the hits before q: (q - 1) h / n + 1) */
    acc = hit && !arpc_legacy(p) && arpc_eu(q ? arpc_div((q - 1u) * p->hits, ns) + 1u : 0u, (p->hits + 1u) >> 1, p->hits);
    /* the notes: as played or low to high, over the octaves */
    for (i = 0; i < n; i++) a[i] = notes[i];
    if (!p->order && m != ARPC_ORD && m != ARPC_REPEAT)   /* (ORD: as played, whatever ORDER says) */
        for (i = 1; i < n; i++)
            for (j = i; j > 0 && a[j - 1] > a[j]; j--) { uint8_t x = a[j]; a[j] = a[j - 1]; a[j - 1] = x; }
    if (m == ARPC_REPEAT) { L[0] = a[n - 1u]; len = 1; oc = 1; n = 1; }
    else
        for (o = 0; o < oc; o++) {
            int32_t sh = p->odir == ARPC_ODN ? (int32_t)(oc - 1u - o) :
                         p->odir == ARPC_OCTR ? ((o & 1u) ? (int32_t)((o + 1u) >> 1) : -(int32_t)(o >> 1)) : (int32_t)o;
            for (i = 0; i < n; i++) L[len++] = (uint8_t)arpc_clamp((int32_t)a[i] + 12 * sh, 0, 127);
        }
    if (m == ARPC_UP8) L[len++] = (uint8_t)arpc_clamp((int32_t)a[0] + 12 * (int32_t)oc, 0, 127);
    if (hit) {
        cl = arpc_cyc(m, len, n);
        if (k >= cl) k = 0;                         /* (notes let go: the cursor back in) */
        if ((m == ARPC_INV && pass >= (n > 1u ? 2u * n - 2u : 1u)) || (m == ARPC_HARM && pass + n > len))
            pass = 0;                               /* (fewer notes now, or another mode's pass: INV's from the top) */
        rnd = arpc_lfsr(rnd);
        switch (m) {
        case ARPC_DN: ix = len - 1u - k; break;
        case ARPC_UPDN: ix = k < len ? k : cl - k; break;
        case ARPC_DNUP: ix = k < len ? len - 1u - k : k - (len - 1u); break;
        case ARPC_RND: ix = (rnd * len) >> 8; break;
        case ARPC_CONV: case ARPC_DIVG: j = m == ARPC_DIVG ? len - 1u - k : k; ix = (j & 1u) ? len - 1u - (j >> 1) : j >> 1; break;
        case ARPC_PINKY: ix = len < 2u ? 0u : (k & 1u) ? len - 1u : k >> 1; break;
        case ARPC_THUMB: ix = len < 2u ? 0u : (k & 1u) ? 1u + (k >> 1) : 0u; break;
        case ARPC_WALK: ix = k; break;              /* (k: where it stands) */
        case ARPC_HARM: ix = pass + k; while (ix >= len) ix -= n; break;
        case ARPC_INV: ix = (pass < n ? pass : 2u * n - 2u - pass) + k; while (ix >= len) ix -= n; break;
        default: ix = k; break;                     /* UP ORD REPEAT UP8 CHORD STACK2 */
        }
        if (ix >= len) ix = len - 1u;
        for (tone = ix, octi = 0; tone >= n && n; tone -= n) octi++;   /* (no division: <= 4 passes) */
        if (m == ARPC_CHORD) {                      /* the chord (its first four), an octave up each hit through OCT */
            for (i = 0; i < n && i < 4u; i++) ev->note[i] = (uint8_t)arpc_clamp((int32_t)a[i] + 12 * (int32_t)(pass < oc ? pass : 0), 0, 127);
            ev->n = (uint8_t)(n < 4u ? n : 4u);
        } else {
            ev->note[0] = L[ix];
            ev->n = 1;
            if (m == ARPC_STACK2 && ix + 2u < len) ev->note[ev->n++] = L[ix + 2u];
        }
        /* the modulation: the source's value, times AMOUNT */
        switch (p->src) {
        case ARPC_S_STEP: v = ns > 1u ? (int32_t)((q * (255u * ARPC_RCP[ns - 1u])) >> 16) - 127 : 0; break;
        case ARPC_S_NOTE: v = n > 1u ? (int32_t)((tone * (255u * ARPC_RCP[n - 1u])) >> 16) - 127 : 0; break;
        case ARPC_S_OCT: v = oc > 1u ? (int32_t)((octi * (255u * ARPC_RCP[oc - 1u])) >> 16) - 127 : -127; break;
        case ARPC_S_ACC: v = acc ? 127 : 0; break;  /* (the gates: 0 or full, AMOUNT's sign the way) */
        case ARPC_S_E2: v = arpc_eu(q + ((cy & 1u) ? ns : 0u), p->e2, 2u * ns) ? 127 : 0; break;
        default: v = (int32_t)rnd - 128; break;
        }
        mod = arpc_clamp((v * p->amt * 41) >> 12, -127, 127);   /* (AMOUNT %: x 41 / 4096 ~ / 100) */
        ev->mod = (int8_t)mod;
        ev->acc = (uint8_t)acc;
        v = (int32_t)vel + (acc ? 16 : 0);
        switch (p->dest) {                          /* the event-level destinations */
        case ARPC_D_VEL: v += mod >> 1; break;
        case ARPC_D_GATE: ev->gate = (uint8_t)arpc_clamp((int32_t)ev->gate + (((int32_t)ev->gate * mod) >> 7), 1, 127); break;
        case ARPC_D_RATCH: ev->ratch = (uint8_t)(mod > 90 ? 3 : mod > 40 ? 2 : 1); break;
        case ARPC_D_OCT:
            for (i = 0; i < ev->n; i++) ev->note[i] = (uint8_t)arpc_clamp((int32_t)ev->note[i] + (mod > 63 ? 12 : mod < -63 ? -12 : 0), 0, 127);
            break;
        default: break;
        }
        ev->vel = (uint8_t)arpc_clamp(v, 1, 127);
        s->mv = (uint8_t)(128 + mod);
        /* the cursor on: a pass done moves HARM / INV / CHORD / WALK's place */
        if (m == ARPC_WALK)                         /* a step up or down the list, off its ends */
            k = len < 2u ? 0u : !ix ? 1u : ix == len - 1u ? ix - 1u : (rnd & 1u) ? ix + 1u : ix - 1u;
        else if (m == ARPC_CHORD) { if (++pass >= oc) pass = 0; }   /* (an octave up each hit, through OCT) */
        else if (++k >= cl) {                       /* a pass done: HARM one tone higher, INV the next inversion */
            k = 0;
            if (m == ARPC_HARM && ++pass + n > len) pass = 0;
            if (m == ARPC_INV && ++pass >= (n > 1u ? 2u * n - 2u : 1u)) pass = 0;
        }
    }
    if (++q >= ns) {                                /* the pattern on */
        q = 0;
        cy = (cy + 1u) & 63u;
    }
    s->w = ARPC_PACK(q, cy, k, rnd, pass);
    return ev->n;
}
#undef ARPC_F_Q
#undef ARPC_F_CYC
#undef ARPC_F_K
#undef ARPC_F_RND
#undef ARPC_F_PASS
#undef ARPC_PACK
