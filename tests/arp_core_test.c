/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Juan Ignacio Antonucci (Juan Jiant) */
/* (v1.5.0) the harmonic euclidean ARP (firmware/src/arp_core.c, seq.c arp_step_on, mod.c arp_mod) and its timbre
 * arpeggiator (MOD):
 *  - legacy: with HITS 0 the core plays MODE 1..14 note for note as the ARP of before (its list and arp_pick, kept
 *    below as they were in v1.4.9), every OCT, ORDER, chord of 1..6 notes; ORD plays as played (the one change
 *    documented: ORD with ORDER NOTE played as UP); RND and WALK their own randomness (in the list, WALK a step a hit);
 *  - the euclid E(h, n): h hits a cycle, evenly, ROT turns it; the rests take no note; the accents; HARM INV STACK;
 *    (JIANT FM V10.8.99's core, as it is) SPIRAL SKIP MIRROR BOUNCE STAIR CHAOS TRIAD SHUFFL;
 *  - MOD: each SRC's value, AMOUNT's sign and size, AMOUNT 0 no change to any event;
 *  - the firmware: the same notes through arp_add / arp_tick (MODE 1..14), the render of ARPs of before (HITS 0, AMT 0)
 *    bit for bit what v1.4.9 rendered (its hashes recorded below, -DARP_OLD prints them on the old tree), MOD on T+D+P
 *    moving the sound, the ARP button tapped twice HOLD, the project's 'A' 'P' block back after a load, a project of
 *    before (none) the defaults, OCT 0 or less never a division by zero */
#define UI_TEST_NO_MAIN 1
#include "ui_test.c"
#include <sys/wait.h>
#include <unistd.h>
#ifdef ARP_OLD
#include "arp_core.c"                                   /* (the old tree: the core beside it, for the build) */
typedef struct { uint8_t b[8]; } arpx_t;
#endif

/* ---------------------------------------------------------------- v1.4.9's ARP (seq.c), the reference --- */
static uint32_t old_rng = 1u;
static uint32_t old_pick(uint32_t m, uint32_t i, uint32_t *list, uint32_t len, int32_t oct, uint8_t *walk)
{
    uint32_t cyc, k, w;
    if (m == 8u && len < 64u)
        list[len++] = (uint32_t)clamp((int32_t)list[0] + 12 * oct, 0, 127);
    cyc = len > 1u ? 2u * len - 2u : 1u;
    k = i % cyc;
    switch (m) {
    case 2: return len - 1u - i % len;
    case 3: return k < len ? k : cyc - k;
    case 7: return k < len ? len - 1u - k : k - (len - 1u);
    case 4: old_rng = old_rng * 1103515245u + 12345u; return (old_rng >> 16) % len;
    case 9: case 10:
        k = i % len;
        if (m == 10u) k = len - 1u - k;
        return (k & 1u) ? len - 1u - k / 2u : k / 2u;
    case 11: return len < 2u ? 0u : (k & 1u) ? len - 1u : k / 2u;
    case 12: return len < 2u ? 0u : (k & 1u) ? 1u + k / 2u : 0u;
    case 13:
        w = *walk;
        if (!i) w = 0;
        else if (w >= len) w = len - 1u;
        else if (len > 1u) { old_rng = old_rng * 1103515245u + 12345u; w = !w ? 1u : w == len - 1u ? w - 1u : (old_rng >> 20) & 1u ? w + 1u : w - 1u; }
        *walk = (uint8_t)w;
        return w;
    default: return i % len;
    }
}
/* step i of the old ARP over held[n] (as played): its notes into out (CHORD up to 4), their count */
static uint32_t old_step(uint32_t m, int32_t oct, uint32_t order, const uint8_t *held, uint32_t n, uint32_t i, uint8_t *walk, uint8_t *out)
{
    uint32_t list[64], len = 0, cnt = n, a, j, o, top = 0, c = 0;
    for (a = 0; a < cnt; a++) list[a] = held[a];
    if (!order)
        for (a = 1; a < cnt; a++)
            for (j = a; j > 0 && list[j - 1] > list[j]; j--) { uint32_t x = list[j]; list[j] = list[j - 1]; list[j - 1] = x; }
    for (o = 0; o < (uint32_t)oct; o++)
        for (a = 0; a < cnt && len < 64u; a++)
            list[len++] = (uint32_t)clamp((int32_t)list[a] + 12 * (int32_t)o, 0, 127);
    if (m == 6u) { list[0] = held[n - 1u]; len = 1; }
    if (m == 14u) {
        uint32_t oo = i % (uint32_t)oct;
        for (a = 0; a < cnt && a < 4u; a++) {
            uint32_t nt = (uint32_t)clamp((int32_t)list[a] + 12 * (int32_t)oo, 0, 127);
            if (nt == 127u && top++) continue;
            out[c++] = (uint8_t)nt;
        }
        return c;
    }
    out[0] = (uint8_t)list[old_pick(m, i, list, len, oct, walk)];
    return 1;
}

static arpc_par_t par0(uint32_t mode, uint32_t oct, uint32_t order)
{
    arpc_par_t p;
    memset(&p, 0, sizeof p);
    p.mode = (uint8_t)mode; p.oct = (uint8_t)oct; p.order = (uint8_t)order; p.steps = 16; p.gate = 64;
    return p;
}
static uint32_t lcg = 12345u;
static uint32_t rnd(uint32_t n) { lcg = lcg * 1664525u + 1013904223u; return (lcg >> 8) % n; }
static void chord(uint8_t *h, uint32_t n)                /* n notes of distinct pitch classes, as played (not sorted) */
{
    uint32_t i, j;
    for (i = 0; i < n; i++) {
        uint8_t x;
        do { x = (uint8_t)(36 + rnd(48)); for (j = 0; j < i && h[j] % 12u != x % 12u; j++) {} } while (j < i);
        h[i] = x;
    }
}

static int core_legacy(void)
{
    int bad = 0, ok = 1, ord = 1, rw = 1;
    uint32_t m, oct, order, n, trial, i, k;
    for (m = 1; m <= 14u; m++)
        for (oct = 1; oct <= 4u; oct++)
            for (order = 0; order < 2u; order++)
                for (n = 1; n <= 6u; n++)
                    for (trial = 0; trial < 6u; trial++) {
                        uint8_t h[8], o[4], walk = 0, prev = 0;
                        arpc_par_t p = par0(m, oct, order);
                        arpc_st_t s;
                        arpc_ev_t e;
                        chord(h, n);
                        arpc_start(&s, &p, 0);
                        for (i = 0; i < 70u; i++) {
                            uint32_t c = old_step(m, (int32_t)oct, order, h, n, i, &walk, o), cn = arpc_step(&s, &p, h, n, 100, &e);
                            if (m == 4u) {                       /* RND: a note of the list, its octaves */
                                int in = 0;
                                for (k = 0; k < n; k++) in |= (e.note[0] - h[k]) % 12u == 0u && e.note[0] >= h[k] && e.note[0] < h[k] + 12u * oct;
                                if (!(cn == 1u && in)) printf("  RND %u: %u\n", i, e.note[0]);
                                rw &= cn == 1u && in;
                                continue;
                            }
                            if (m == 13u) {                      /* WALK: from the bottom, a step of the list a hit */
                                uint8_t L[64];
                                uint32_t len = 0, a, b, at = 99, pa = 99;
                                {   /* the sorted list over the octaves */
                                    uint8_t srt[8];
                                    for (a = 0; a < n; a++) srt[a] = h[a];
                                    if (!order) for (a = 1; a < n; a++) for (b = a; b > 0 && srt[b - 1] > srt[b]; b--) { uint8_t x = srt[b]; srt[b] = srt[b - 1]; srt[b - 1] = x; }
                                    for (len = 0, a = 0; a < oct; a++) for (b = 0; b < n; b++) L[len++] = (uint8_t)(srt[b] + 12u * a);
                                }
                                for (a = 0; a < len; a++) { if (L[a] == e.note[0]) at = a; if (L[a] == prev) pa = a; }
                                if (!(cn == 1u && at < len && (i ? (len < 2u ? at == pa : at + 1u == pa || pa + 1u == at) : at == 0u)))
                                    printf("  WALK oct %u order %u n %u step %u: %u (at %u, before %u)\n", oct, order, n, i, e.note[0], at, pa);
                                rw &= cn == 1u && at < len && (i ? (len < 2u ? at == pa : at + 1u == pa || pa + 1u == at) : at == 0u);
                                prev = e.note[0];
                                continue;
                            }
                            if (m == 5u && !order) {             /* ORD: as played, whatever ORDER says */
                                uint8_t o2[4];
                                (void)old_step(m, (int32_t)oct, 1u, h, n, i, &walk, o2);
                                ord &= cn == 1u && e.note[0] == o2[0];
                                continue;
                            }
                            if (cn != c) { ok = 0; break; }
                            for (k = 0; k < c; k++) ok &= e.note[k] == o[k];
                            ok &= e.vel == 100u && e.gate == 64u && e.ratch == 1u && !e.acc && !e.mod;
                            if (!ok) {
                                printf("  MODE %u OCT %u ORDER %u n %u step %u: core %u (%u notes), old %u (%u)\n", m, oct, order, n, i,
                                       e.note[0], cn, o[0], c);
                                return bad + check("ARP legacy", 0);
                            }
                        }
                    }
    bad += check("core, HITS 0: MODE 1..14 (but RND, WALK) note for note as v1.4.9's ARP, OCT 1..4, ORDER, 1..6 notes", ok);
    bad += check("  ORD: as played with ORDER NOTE too (it played UP: the change documented)", ord);
    bad += check("  RND: notes of the list; WALK: from the bottom, a step up or down the list each hit", rw);
    return bad;
}

static int core_euclid(void)
{
    int bad = 0, ok = 1, rests = 1, acc = 1, rot = 1;
    uint32_t h, n, j, r;
    for (n = 1; n <= 32u; n++)
        for (h = 0; h <= n; h++) {
            arpc_par_t p = par0(1, 1, 0);
            uint32_t c = 0;
            p.hits = (uint8_t)h; p.steps = (uint8_t)n;
            for (j = 0; j < n; j++) c += arpc_hit(&p, j);
            ok &= c == (h && h < n ? h : n);
            for (r = 1; r < n && h; r++) {                /* ROT r: the same pattern r steps later */
                arpc_par_t q = p;
                q.rot = (uint8_t)r;
                for (j = 0; j < n; j++) rot &= arpc_hit(&q, (j + r) % n) == arpc_hit(&p, j);
            }
        }
    {   /* E(5,8): X . X . X X . X (the design's ex. 1), as the core plays it from the start */
        static const uint8_t W[8] = {1, 0, 1, 0, 1, 1, 0, 1}, M7[4] = {48, 51, 55, 58};
        arpc_par_t p = par0(1, 2, 0);
        arpc_st_t s;
        arpc_ev_t e;
        uint8_t got[16];
        uint32_t i, k = 0, na = 0;
        p.hits = 5; p.steps = 8;
        arpc_start(&s, &p, 0);
        for (i = 0; i < 16u; i++) {
            uint32_t c = arpc_step(&s, &p, M7, 4, 100, &e);
            ok &= c == W[i % 8u] && arpc_hit(&p, i % 8u) == W[i % 8u];
            if (c) { got[k++] = e.note[0]; na += e.acc; acc &= e.vel == (e.acc ? 116u : 100u); }
        }
        {   /* the rests take no note: the hits play C3 Eb3 G3 Bb3 C4 Eb4 G4 Bb4 C3 Eb3, the list in order */
            static const uint8_t WANT[10] = {48, 51, 55, 58, 60, 63, 67, 70, 48, 51};
            for (i = 0; i < 10u; i++) rests &= got[i] == WANT[i];
        }
        acc &= na == 6u;                                  /* (3 of 5 a cycle) */
    }
    bad += check("euclid: E(h, n) h hits a cycle (n 1..32, h 0..n; 0 or n every step), ROT turns it; E(5,8) X.X.XX.X", ok && rot);
    bad += check("  the rests take no note: each hit the next of the order (E(5,8), Cm7 over 2 octaves)", rests);
    bad += check("  the accents: half the hits (+16 velocity)", acc);
    return bad;
}

static int core_harm(void)
{
    int bad = 0, ok = 1, inv = 1, st = 1, safe = 1;
    static const uint8_t DM9[5] = {50, 53, 57, 60, 64};   /* D F A C E */
    arpc_par_t p = par0(ARPC_HARM, 3, 0);
    arpc_st_t s;
    arpc_ev_t e;
    uint8_t got[20];
    uint32_t i;
    arpc_start(&s, &p, 0);
    for (i = 0; i < 15u; i++) { arpc_step(&s, &p, DM9, 5, 100, &e); got[i] = e.note[0]; }
    {   /* pass 0 D F A C E, pass 1 F A C E D', pass 2 A C E D' F' (the design's ex. 4, OCT UP here) */
        static const uint8_t W[15] = {50, 53, 57, 60, 64, 53, 57, 60, 64, 62, 57, 60, 64, 62, 65};
        for (i = 0; i < 15u; i++) ok &= got[i] == W[i];
    }
    p = par0(ARPC_INV, 2, 0);
    arpc_start(&s, &p, 0);
    {   /* C E G over 2 octaves: C E G, E G C', G C' E', E G C' .. (the inversions up, then back down) */
        static const uint8_t CEG[3] = {60, 64, 67}, W[12] = {60, 64, 67, 64, 67, 72, 67, 72, 76, 64, 67, 72};
        for (i = 0; i < 12u; i++) { arpc_step(&s, &p, CEG, 3, 100, &e); inv &= e.note[0] == W[i]; }
    }
    p = par0(ARPC_STACK2, 1, 0);
    arpc_start(&s, &p, 0);
    {   /* two tones a hit, the second a third above it in the chord */
        static const uint8_t CEGB[4] = {60, 64, 67, 71};
        for (i = 0; i < 4u; i++) {
            arpc_step(&s, &p, CEGB, 4, 100, &e);
            st &= i < 2u ? e.n == 2u && e.note[1] == CEGB[i + 2u] : e.n == 1u;
        }
    }
    {   /* INV with notes let go mid-phrase (its pass past the fewer notes'): in range, no endless loop */
        static const uint8_t SIX[6] = {48, 52, 55, 59, 62, 65};
        p = par0(ARPC_INV, 4, 0);
        arpc_start(&s, &p, 0);
        for (i = 0; i < 200u; i++) {
            uint32_t n = i < 120u ? 6u : 2u;
            safe &= arpc_step(&s, &p, SIX, n, 100, &e) == 1u && e.note[0] >= 48u && e.note[0] <= 65u + 36u;
        }
    }
    bad += check("HARM: the chord up, each pass a tone higher (D F A C E, F A C E D', A C E D' F')", ok);
    bad += check("INV: the inversions up and back down (C E G, E G C', G C' E', E G C')", inv);
    bad += check("STACK: two tones a hit, a third apart in the chord", st);
    bad += check("  INV over notes let go: in range, always a note", safe);
    return bad;
}

/* (v1.5.0, JIANT FM V10.8.99's core) SPIRAL SKIP MIRROR BOUNCE STAIR CHAOS TRIAD SHUFFL: their figures (modes_core.txt),
 * each mode the same notes from the same seed, every note of the list (in range), notes let go mid-phrase: still a note
 * a hit, in range, no endless loop */
static int core_new(void)
{
    static const uint8_t CM7[4] = {60, 63, 67, 70}, SIX[6] = {48, 52, 55, 59, 62, 65};   /* C Eb G Bb */
    int bad = 0, fig = 1, det = 1, safe = 1, shuf = 1;
    arpc_par_t p;
    arpc_st_t s;
    arpc_ev_t e;
    uint32_t m, i, k;
    {   /* the figures: SPIRAL Eb G C Bb; SKIP over 8 (OCT 2) 0 3 6 1 4 7 2 5; MIRROR C Eb G Bb C' Bb G Eb; TRIAD C G C'
         * Eb Bb Eb' G C' G' Bb Eb' Bb'; STAIR C Eb G Bb, Eb G Bb C; BOUNCE (no accents) UPDN */
        static const uint8_t SP[4] = {63, 67, 60, 70}, SK[8] = {60, 70, 79, 63, 72, 82, 67, 75},
                             MI[8] = {60, 63, 67, 70, 72, 70, 67, 63}, TR[12] = {60, 67, 72, 63, 70, 75, 67, 72, 79, 70, 75, 82},
                             STA[8] = {60, 63, 67, 70, 63, 67, 70, 60}, BO[6] = {60, 63, 67, 70, 67, 63};
        static const struct { uint8_t mode, oct, n; const uint8_t *w; } F[] = {
            {ARPC_SPIRAL, 1, 4, SP}, {ARPC_SKIP, 2, 8, SK}, {ARPC_MIRROR, 1, 8, MI}, {ARPC_TRIAD, 1, 12, TR},
            {ARPC_STAIR, 1, 8, STA}, {ARPC_BOUNCE, 1, 6, BO}};
        for (k = 0; k < NELEM(F); k++) {
            int ok = 1;
            p = par0(F[k].mode, F[k].oct, 0);
            arpc_start(&s, &p, 0);
            for (i = 0; i < F[k].n; i++) { arpc_step(&s, &p, CM7, 4, 100, &e); ok &= e.n >= 1u && e.note[0] == F[k].w[i]; }
            if (!ok) printf("  mode %u: its figure differs\n", F[k].mode);
            fig &= ok;
        }
    }
    for (m = ARPC_SPIRAL; m <= ARPC_SHUFFL; m++) {
        uint32_t oct, n;
        for (oct = 1; oct <= 4u; oct++)
            for (n = 1; n <= 6u; n++) {
                uint8_t a[64], b[64];
                p = par0(m, oct, 0);
                arpc_start(&s, &p, 77);
                for (i = 0; i < 64u; i++) { arpc_step(&s, &p, SIX, n, 100, &e); a[i] = e.note[0]; }
                arpc_start(&s, &p, 77);
                for (i = 0; i < 64u; i++) {
                    uint32_t r = arpc_step(&s, &p, SIX, n, 100, &e);
                    b[i] = e.note[0];
                    for (k = 0; k < e.n; k++) safe &= e.note[k] >= 48u && e.note[k] <= SIX[n - 1u] + 12u * oct;
                    safe &= r == 1u && e.n >= 1u;
                }
                det &= !memcmp(a, b, sizeof a);
            }
        p = par0(m, 4, 0);                               /* notes let go mid-phrase: 6, then 3, then 1 */
        arpc_start(&s, &p, 5);
        for (i = 0; i < 300u; i++) {
            uint32_t n = i < 100u ? 6u : i < 200u ? 3u : 1u;
            safe &= arpc_step(&s, &p, SIX, n, 100, &e) == 1u && e.n >= 1u && e.note[0] >= 48u && e.note[0] <= SIX[n - 1u] + 48u;
        }
    }
    p = par0(ARPC_SHUFFL, 2, 0);                         /* SHUFFL: every note once a cycle (8 over C Eb G Bb, OCT 2) */
    arpc_start(&s, &p, 9);
    for (k = 0; k < 6u; k++) {
        uint32_t seen = 0;
        for (i = 0; i < 8u; i++) {
            arpc_step(&s, &p, CM7, 4, 100, &e);
            seen |= 1u << ((e.note[0] - 60u) % 12u == 0u ? 0u : (e.note[0] - 60u) % 12u == 3u ? 1u : (e.note[0] - 60u) % 12u == 7u ? 2u : 3u) << (e.note[0] >= 72u ? 4u : 0u);
        }
        shuf &= seen == 0xFFu;
    }
    bad += check("SPIRAL SKIP MIRROR TRIAD STAIR BOUNCE: their figures over C Eb G Bb (JIANT FM V10.8.99's core)", fig);
    bad += check("  the eight new modes: the same notes from the same seed (OCT 1..4, 1..6 notes)", det);
    bad += check("  in range, a note every hit, notes let go mid-phrase too (no endless loop)", safe);
    bad += check("  SHUFFL: every note once a cycle, a new order each", shuf);
    return bad;
}

static int core_mod(void)
{
    int bad = 0, ok = 1, zero = 1, sgn = 1, ev = 1;
    static const uint8_t M7[4] = {48, 51, 55, 58};
    uint32_t src, i, d;
    for (src = 0; src < ARPC_NSRC; src++) {
        arpc_par_t p = par0(1, 2, 0), q;
        arpc_st_t s, s2;
        arpc_ev_t e, e2;
        p.hits = 5; p.steps = 8; p.e2 = 5; p.src = (uint8_t)src; p.dest = ARPC_D_TDP; p.amt = 100;
        q = p; q.amt = -50;
        arpc_start(&s, &p, 7); arpc_start(&s2, &q, 7);
        for (i = 0; i < 32u; i++) {
            uint32_t c = arpc_step(&s, &p, M7, 4, 100, &e);
            int32_t v;
            arpc_step(&s2, &q, M7, 4, 100, &e2);
            if (!c) continue;
            switch (src) {                                /* each SRC's value at AMOUNT 100 % */
            case ARPC_S_STEP: v = (int32_t)(((i % 8u) * (255u * 9363u)) >> 16) - 127; break;   /* (a ramp over the steps) */
            case ARPC_S_ACC: v = e.acc ? 127 : 0; break;
            default: v = -999; break;
            }
            v = v == -999 ? e.mod : clamp((v * 100 * 41) >> 12, -127, 127);
            ok &= e.mod == v && s.mv == (uint8_t)(128 + e.mod);
            sgn &= e2.mod == clamp((((int32_t)e.mod * 4096 / 4100) * -50 * 41) >> 12, -127, 127) || abs(e2.mod + e.mod / 2) <= 2;
        }
        for (d = 1; d < ARPC_NDEST; d++) {               /* AMOUNT 0: every event as with no MOD */
            arpc_par_t a = par0(1, 2, 0), b;
            arpc_st_t sa, sb;
            arpc_ev_t ea, eb;
            a.hits = 5; a.steps = 8; a.src = (uint8_t)src; a.e2 = 3; b = a; b.dest = (uint8_t)d;
            arpc_start(&sa, &a, 9); arpc_start(&sb, &b, 9);
            for (i = 0; i < 24u; i++) {
                uint32_t ca = arpc_step(&sa, &a, M7, 4, 90, &ea), cb = arpc_step(&sb, &b, M7, 4, 90, &eb);
                zero &= ca == cb && ea.n == eb.n && ea.note[0] == eb.note[0] && (ea.n < 2u || ea.note[1] == eb.note[1]) && ea.vel == eb.vel &&
                        ea.gate == eb.gate && ea.ratch == eb.ratch && ea.acc == eb.acc && !eb.mod && sb.mv == 128u;
            }
        }
    }
    {   /* the event destinations: VEL GATE RATCH OCT moved by the value */
        arpc_par_t p = par0(1, 1, 0);
        arpc_st_t s;
        arpc_ev_t e;
        p.src = ARPC_S_ACC; p.hits = 4; p.steps = 8; p.amt = 100;
        p.dest = ARPC_D_RATCH; arpc_start(&s, &p, 0);
        for (i = 0; i < 8u; i++) if (arpc_step(&s, &p, M7, 4, 100, &e)) ev &= e.ratch == (e.acc ? 3u : 1u);
        p.dest = ARPC_D_OCT; arpc_start(&s, &p, 0);
        for (i = 0; i < 8u; i++) if (arpc_step(&s, &p, M7, 4, 100, &e)) ev &= e.acc ? e.note[0] >= 60u : e.note[0] < 60u;
        p.dest = ARPC_D_GATE; p.amt = -100; arpc_start(&s, &p, 0);
        for (i = 0; i < 8u; i++) if (arpc_step(&s, &p, M7, 4, 100, &e)) ev &= e.acc ? e.gate < 64u : e.gate == 64u;
    }
    bad += check("MOD: each SRC's value x AMOUNT (STEP a ramp, ACC 0 / full, E2 NOTE OCT RND), held in s.mv", ok);
    bad += check("  AMOUNT's sign: -50 % half of 100 % the other way", sgn);
    bad += check("  AMOUNT 0: every event as with no MOD, whatever SRC and DEST", zero);
    bad += check("  VEL GATE RATCH OCT on the events (ACC: x3 ratchets, an octave up, a shorter gate)", ev);
    return bad;
}

/* ------------------------------------------------------------------------------------- the firmware --- */
static int fw_plays(track_t *t, uint32_t mode, int32_t oct, uint32_t order, const uint8_t *h, uint32_t n)
{
    uint32_t i, k, c;
    uint8_t o[4], walk = 0;
    int ok = 1;
    if (t->arp_note) arp_off(t);
    t->nheld = 0; t->arp_phys = 0;
    t->p[P_AMODE] = (int16_t)mode; t->p[P_AOCT] = (int16_t)oct; t->p[P_APROB] = 127; t->p[P_AORDER] = (int16_t)order;
    for (i = 0; i < n; i++) arp_add(t, h[i]);
    for (i = 0; i < 40u; i++) {
        t->arp_pos = 0xFFFFFFF;
        arp_tick(t, CTL);
        c = old_step(mode, oct, order || mode == 5u, h, n, i, &walk, o);
        ok &= t->arp_note == o[0];
        for (k = 1; k < c; k++) ok &= t->arp_ch[k - 1u] == o[k];
    }
    return ok;
}

#define RN (FS * 2u)
static const arpx_t *r_ax;                               /* (render_hash: the new settings, 0 as before) */
static double r_side;                                   /* .. its L - R energy */
static uint32_t render_hash(uint32_t eng, uint32_t mode, int32_t oct, uint32_t order)
{
    static const uint8_t N[3] = {60, 64, 67};
    int32_t b[CTL * 2];
    uint32_t n = 0, h = 2166136261u, k, i;
    ui_power_on(); set_engine_of(&trk[0], eng); trk[0].engine = trk[0].eng_req; frame();
    for (k = 1; k < NTRK; k++) trk[k].p[P_MUTE] = 1;
    trk[0].p[P_REV] = trk[0].p[P_DLY] = trk[0].p[P_CHOR] = 0;
    song.master_q12 = 4096; song.g[G_BPM] = 120; frames(8);
    for (k = 0; k < 400u; k++) mix_block(b, CTL);
    rev_clear(); fx.rm_ph = 0; for (k = 0; k < 4u; k++) fx.rm_m[k] = fx.rm_t[k] = 0;
    rng_state = 0x1234567u; clay_rng = 1u; dx_mot_rng = 0x9E3779B9u; mod_seed = 0x2545F491u;
    trk[0].p[P_AMODE] = (int16_t)mode; trk[0].p[P_AOCT] = (int16_t)oct; trk[0].p[P_AORDER] = (int16_t)order;
    trk[0].p[P_APROB] = 127; trk[0].p[P_AGATE] = 80; trk[0].p[P_ARATE] = 2;
#ifndef ARP_OLD
    if (r_ax) trk[0].ax = *r_ax;
#endif
    for (k = 0; k < 3u; k++) arp_add(&trk[0], N[k]);
    r_side = 0;
    while (n < RN) {
        mix_block(b, CTL);
        for (i = 0; i < 2u * CTL; i++) h = (h ^ (uint32_t)b[i]) * 16777619u;
        for (i = 0; i < CTL; i++) r_side += (double)(b[2 * i] - b[2 * i + 1]) * (b[2 * i] - b[2 * i + 1]);
        n += CTL;
    }
    return h;
}
/* each render in a process of its own, from the same state (nothing a render before left: the hashes do not depend on
 * the order), its hash and L - R energy back through a pipe */
static uint32_t render_iso(uint32_t eng, uint32_t mode, int32_t oct, uint32_t order)
{
    int fd[2], st;
    struct { uint32_t h; double side; } r = {0, 0};
    pid_t p;
    fflush(stdout);
    if (pipe(fd)) return 0;
    p = fork();
    if (!p) { r.h = render_hash(eng, mode, oct, order); r.side = r_side; if (write(fd[1], &r, sizeof r) != (ssize_t)sizeof r) _exit(1); _exit(0); }
    if (read(fd[0], &r, sizeof r) != (ssize_t)sizeof r) r.h = 0;
    waitpid(p, &st, 0);
    close(fd[0]); close(fd[1]);
    r_side = r.side;
    return r.h;
}
static const struct { uint32_t eng, mode; int32_t oct; uint32_t order; } RC[] = {
    {ENGI_WAVE, 1, 2, 0}, {ENGI_WAVE, 3, 3, 1}, {ENGI_WAVE, 14, 2, 0}, {ENGI_LOFI, 2, 1, 0}, {ENGI_LOFI, 9, 2, 0},
    {ENGI_HIVE, 7, 2, 0}, {ENGI_WAVE, 8, 1, 1}, {ENGI_WAVE, 12, 4, 0}};
/* v1.4.9's renders (tests/arp_core_test.c built -DARP_OLD on its tree) */
static const uint32_t RH[NELEM(RC)] = {0xBB34770Bu, 0xE634A189u, 0xA08C2635u, 0x5113EFFFu, 0x4C047A59u, 0x060716CBu,
                                        0x32B14853u, 0xF364CB5Fu};

int main(void)
{
    int bad = 0;
    uint32_t i;
#ifdef ARP_OLD
    for (i = 0; i < NELEM(RC); i++) printf("0x%08Xu,\n", render_iso(RC[i].eng, RC[i].mode, RC[i].oct, RC[i].order));
    return 0;
#else
    bad += core_legacy();
    bad += core_euclid();
    bad += core_harm();
    bad += core_new();
    bad += core_mod();
    {
        int ok = 1;
        uint32_t m, oct, n;
        ui_power_on();
        for (m = 1; m <= 14u; m++)
            for (oct = 1; oct <= 4u; oct++)
                for (n = 1; n <= 5u; n++) {
                    uint8_t h[8];
                    if (m == 4u || m == 13u) continue;
                    chord(h, n);
                    if (!fw_plays(&trk[0], m, (int32_t)oct, m == 5u ? 0u : n & 1u, h, n)) {
                        printf("  MODE %u OCT %u n %u\n", m, oct, n);
                        ok = 0;
                    }
                }
        bad += check("firmware (arp_add, arp_tick): MODE 1..14 (but RND WALK) the notes of before, OCT, ORDER", ok);
    }
    {
        int ok = 1;
        for (i = 0; i < NELEM(RC); i++) {
            uint32_t hh = render_iso(RC[i].eng, RC[i].mode, RC[i].oct, RC[i].order);
            if (hh != RH[i]) { printf("  render %u: 0x%08X, v1.4.9 0x%08X\n", i, hh, RH[i]); ok = 0; }
        }
        bad += check("render: an ARP of before (HITS 0, AMT 0) bit for bit v1.4.9's (WAVE MATH HIVE, 8 modes)", ok);
    }
    {   /* AMT 0 whatever else is set: the same render; MOD on T+D+P: the sound moves (its pan too) */
        arpx_t x0 = {0, 8, 3, ARPC_S_RND, ARPC_D_TDP - 1u, 5, 0, 77}, x1 = {0, 8, 0, ARPC_S_STEP, ARPC_D_TDP - 1u, 0, 100, 0};
        uint32_t h0, h1;
        double s0, s1;
        r_ax = &x0; h0 = render_iso(RC[0].eng, RC[0].mode, RC[0].oct, RC[0].order); s0 = r_side;
        r_ax = &x1; h1 = render_iso(RC[0].eng, RC[0].mode, RC[0].oct, RC[0].order); s1 = r_side;
        r_ax = 0;
        bad += check("AMT 0 (SRC RND, DEST T+D+P, STEPS 8, ROT 3 set): the render bit for bit as before", h0 == RH[0]);
        bad += check("  AMT 100 % on T+D+P: the sound moves, panned per hit (L - R energy up)", h1 != h0 && s1 > s0 * 4.0 + 1e6);
        if (!(s1 > s0 * 4.0 + 1e6)) printf("  side %.3g %.3g\n", s0, s1);
    }
    {   /* (v1.5.0, the owner) the ARP button tapped twice: HOLD on, its LED lit; twice again: off; once: the next page */
        int ok;
        ui_power_on(); song.sel = 0; set_engine_of(&trk[0], ENGI_WAVE); trk[0].engine = trk[0].eng_req; frames(100);
        trk[0].p[P_AMODE] = AM_UP;
        press(B_ARP); press(B_ARP); frame();
        ok = trk[0].p[P_AHOLD] == 1 && str_eq(cur_page()->title, "ARP") && msg_is("ARP HOLD ON");
        frames(600); press(B_ARP); frames(600);
        ok &= trk[0].p[P_AHOLD] == 1 && str_eq(cur_page()->title, "MOD");
        press(B_ARP); press(B_ARP); frame();
        ok &= trk[0].p[P_AHOLD] == 0 && msg_is("ARP HOLD OFF");
        bad += check("ARP button: two taps HOLD on, two again off; one tap the other page (ARP, MOD)", ok);
    }
    {   /* OCT+ held on MOD: ROT SRC E2 SWG on the knobs; let go untouched: the octave as ever */
        int ok;
        int8_t o;
        const param_desc_t *d;
        int16_t *vp;
        ui_power_on(); song.sel = 0; set_engine_of(&trk[0], ENGI_WAVE); trk[0].engine = trk[0].eng_req; frames(100);
        press(B_ARP); frames(600); press(B_ARP); frames(100);
        o = song.octave;
        btn_down(B_OCTUP); frames(50);
        d = page_desc(cur_page(), 0, &vp); ok = d && str_eq(d->label, "ROT");
        d = page_desc(cur_page(), 1, &vp); ok &= d && str_eq(d->label, "SRC");
        d = page_desc(cur_page(), 3, &vp); ok &= d && str_eq(d->label, "SWG");
        turn(EN_K2, 2); frames(50);
        btn_up(B_OCTUP); frames(50);
        ok &= trk[0].ax.src == 2u && song.octave == o;
        d = page_desc(cur_page(), 3, &vp); ok &= d && str_eq(d->label, "AMT");
        btn_down(B_OCTUP); frames(50); btn_up(B_OCTUP); frames(50);
        ok &= song.octave == o + 1;
        bad += check("OCT+ held on ARP / MOD: ROT SRC E2 SWG (KNOB 2 SRC), no octave; tapped alone: the octave", ok);
    }
    {   /* the knobs: HITS STEPS on ARP, DEST AMT on MOD; MODE: HARM after CHORD */
        int ok;
        ui_power_on(); song.sel = 0; set_engine_of(&trk[0], ENGI_WAVE); trk[0].engine = trk[0].eng_req; frames(100);
        press(B_ARP); frames(600);
        turn(EN_K3, -8); frames(50); turn(EN_K2, 3); frames(50);
        ok = trk[0].ax.steps == 8u && trk[0].ax.hits == 3u;
        trk[0].p[P_AMODE] = AM_CHORD; turn(EN_K1, 1); frames(50);
        ok &= trk[0].p[P_AMODE] == AM_HARM;
        trk[0].p[P_AMODE] = AM_STACK; turn(EN_K1, 1); frames(50);
        ok &= trk[0].p[P_AMODE] == AM_SPIRAL;
        trk[0].p[P_AMODE] = AM_SHUFFL; turn(EN_K1, 1); frames(50);
        ok &= trk[0].p[P_AMODE] == AM_TRNS;
        trk[0].p[P_AMODE] = AM_HARM;
        turn(EN_K4, 5); frames(50);
        ok &= trk[0].p[P_AOCT] == 6;                    /* (2 DN) */
        press(B_ARP); frames(600);
        turn(EN_K4, 3); frames(50); turn(EN_K3, 11); frames(50);
        ok &= trk[0].ax.amt > 0 && trk[0].ax.dest == ARPC_D_TDP - 1u;
        bad += check("the knobs: ARP's HITS STEPS OCT (2 DN), MODE HARM after CHORD, SPIRAL after STACK, TRNS after SHUFFL; MOD's DEST (T+D+P) AMT", ok);
    }
    {   /* the project: 'A' 'P' after 'H' 'C' (the last), the main block as before (an older firmware loads it, stops
         * before the block); back after a load; a project without it (every one of before): the defaults */
        static project_store_t st;
        arpx_t x = {5, 8, 2, ARPC_S_E2, ARPC_D_TDP - 1u, 7, -60, 33};
        uint32_t n0, n1, k, at = 0;
        int ok;
        ui_power_on(); frames(50);
        project_capture(&proj_scratch); n0 = proj_packed_size(&proj_scratch);
        ok = !project_save(2);
        trk[1].ax = x;
        project_capture(&proj_scratch); n1 = proj_packed_size(&proj_scratch);
        ok &= n1 == n0 + 2u + sizeof proj_scratch.arp && !project_save(1) && proj_pack(&st, &proj_scratch);
        for (k = 68u; k + 3u < PROJ_STORE_SIZE; k++)
            if (st.raw[k] == 'H' && st.raw[k + 1u] == 'C' && st.raw[k + 2u] == 'A' && st.raw[k + 3u] == 'P') at = k;
        ok &= at && st.raw[66] == 123u && P_COUNT == 123u && !memcmp(st.raw + at + 4u + AX_N, &x, AX_N);
        memset(&trk[1].ax, 0, sizeof trk[1].ax);
        project_load(1); frames(4);
        ok &= !memcmp(&trk[1].ax, &x, sizeof x);
        project_load(2); frames(4);
        for (k = 0; k < NTRK; k++) ok &= !trk[k].ax.hits && !trk[k].ax.steps && !trk[k].ax.amt && !trk[k].ax.dest;
        bad += check("project: 'A' 'P' the last block (after 'H' 'C', np 123 as before), the settings back; none: the defaults", ok);
    }
    {   /* OCT 0 or less (an old ALIEN part's slot): no division, the notes play (one octave) */
        track_t *t = &trk[0];
        int ok = 1;
        ui_power_on();
        t->p[P_AMODE] = AM_UPDN; t->p[P_AOCT] = -3; t->p[P_APROB] = 127;
        arp_add(t, 60); arp_add(t, 64);
        for (uint32_t i = 0; i < 8u; i++) { t->arp_pos = 0xFFFFFFF; arp_tick(t, CTL); ok &= t->arp_note == 60 || t->arp_note == 64; }
        bad += check("OCT 0 or less: one octave, no division by zero", ok);
    }
    {   /* RATCH: an accented hit struck three times in its step (its gate a third's), the others once; none left on */
        track_t *t = &trk[0];
        uint32_t i, ons = 0, was = 0, steps = 0, idx;
        ui_power_on(); song.sel = 0; set_engine_of(t, ENGI_WAVE); t->engine = t->eng_req; frames(50);
        t->p[P_AMODE] = AM_UP; t->p[P_ARATE] = 0; t->p[P_APROB] = 127; t->p[P_AGATE] = 60;   /* (1/4: room for the hits) */
        t->ax.hits = 4; t->ax.steps = 8; t->ax.src = ARPC_S_ACC; t->ax.dest = ARPC_D_RATCH - 1u; t->ax.amt = 100;
        for (i = 0; i < 300u; i++) events_block(CTL);     /* (the engine's switch done: its panic before the keys) */
        arp_add(t, 60); arp_add(t, 64);
        idx = t->arp_idx;
        for (i = 0; i < 16u * div_samples(0) / CTL; i++) {
            events_block(CTL);
            if (t->arp_note && !was) ons++;
            was = t->arp_note != 0;
            if (t->arp_idx != idx) { steps++; idx = t->arp_idx; }
        }
        arp_remove(t, 60); arp_remove(t, 64);
        for (i = 0; i < 200u; i++) events_block(CTL);
        /* (16 steps: 8 hits, 4 of them accents x3: 4 x 3 + 4 = 16 strikes) */
        bad += check("RATCH (SRC ACC): the accents struck 3 times a step, the other hits once; nothing left sounding",
                     steps >= 15u && ons >= 15u && ons <= 17u && !t->arp_note);
        if (!(steps >= 15u && ons >= 15u && ons <= 17u)) printf("  steps %u strikes %u\n", steps, ons);
    }
    {   /* REC armed, MOD on PAN: a lock at each recorded note's step only where the track already had a PAN lock */
        track_t *t = &trk[0];
        uint32_t i, pan = 0, tim = 0;
        ui_power_on(); song.sel = 0; set_engine_of(t, ENGI_WAVE); t->engine = t->eng_req; frames(50);
        for (i = 0; i < NSTEP; i++) step_clear(&t->step[i]);
        t->p[P_SLEN] = 16; t->p[P_SDIV] = 2;
        t->p[P_AMODE] = AM_UP; t->p[P_ARATE] = 2; t->p[P_APROB] = 127;
        t->ax.dest = ARPC_D_TP - 1u; t->ax.amt = 100; t->ax.src = ARPC_S_STEP;
        (void)motion_set_lock(t, 15, P_PAN, 10);
        song.rec = 1; transport_req = 1; events_block(CTL);
        arp_add(t, 60); arp_add(t, 67);
        for (i = 0; i < 12u * div_samples(2) / CTL; i++) { events_block(seq_time(CTL)); if (!(i & 15u)) frame(); }
        arp_remove(t, 60); arp_remove(t, 67);
        for (i = 0; i < motion.count; i++)
            if (MOTION_TRK(&motion.event[i]) == 0u && (motion.event[i].param & MOTION_LOCK)) {
                pan += MOTION_ID(&motion.event[i]) == P_PAN;
                tim += MOTION_ID(&motion.event[i]) == P_E1;
            }
        bad += check("REC: the MOD's PAN as locks where the track had one (several), none on TIMB (it had none)", pan > 4u && !tim);
        if (!(pan > 4u && !tim)) printf("  pan %u timb %u\n", pan, tim);
    }
    printf(bad ? "arp-core: %d FAILED\n" : "arp-core: all ok\n", bad);
    return bad != 0;
#endif
}
