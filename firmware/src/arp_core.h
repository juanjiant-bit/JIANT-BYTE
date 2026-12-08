/* SPDX-License-Identifier: GPL-3.0-only */
/* arp_core: the harmonic euclidean arpeggiator, a portable core for JIANT BYTE and JIANT FM (design prototype).
 *
 * Event level only: the host calls arpc_step() once per arp step (its RATE's grid, its swing, its transport or a free
 * clock: the host's, as both firmwares already keep it in arp_pos). No statics, no globals, no float, no division
 * (the only "division" is a 33-byte reciprocal table), no allocation. All state comes by pointer from the caller:
 *   arpc_st_t   5 bytes  (FM / BYTE: the old track_t.arp_idx (4) + arp_walk (1), same places)
 *   arpc_par_t 12 bytes  decoded by the host from its parameters each step (on the stack, not stored)
 * Input: the notes to play (held keys, latched or not, plus the harmony's 7th / 9th if the host adds them), in the
 * order they were played. Output: one event (0..4 notes, velocity, gate, ratchet, a modulation value). */
#ifndef ARP_CORE_H
#define ARP_CORE_H
#include <stdint.h>

#define ARPC_MAXN 16u                      /* notes in */
#define ARPC_MAXL 64u                      /* notes over the octaves (16 x 4) */

/* MODE: the order. 1..14 the legacy ARP's values (same numbers, same meaning: an old song's MODE plays the same),
 * 17.. appended. (BYTE's TRNS 15 and the formula modes 16.. stay the host's: arpc_step is not called for them) */
enum { ARPC_OFF, ARPC_UP, ARPC_DN, ARPC_UPDN, ARPC_RND, ARPC_ORD, ARPC_REPEAT, ARPC_DNUP, ARPC_UP8, ARPC_CONV,
       ARPC_DIVG, ARPC_PINKY, ARPC_THUMB, ARPC_WALK, ARPC_CHORD,
       ARPC_HARM = 24,                     /* harmonic walk: the chord up, each pass one tone higher (inversions climb) */
       ARPC_INV,                           /* each pass the chord's next inversion, the bottom tone an octave up */
       ARPC_STACK2,                        /* two tones a hit: a tone and the one a third above it in the chord */
       ARPC_NMODE };
/* OCT's direction (the octave spread) */
enum { ARPC_OUP, ARPC_ODN, ARPC_OCTR };   /* low to high, high to low, centred (0, +1, -1, +2) */
/* MOD SRC: what moves per hit */
enum { ARPC_S_STEP, ARPC_S_NOTE, ARPC_S_OCT, ARPC_S_ACC, ARPC_S_E2, ARPC_S_RND, ARPC_NSRC };
/* MOD DEST: one knob, one to three destinations. Event level (the core applies them): VEL GATE RATCH OCT.
 * Block level (the host applies ev->mod, held from hit to hit, through its LIFE / matrix offsets): TIMB DEC PAN CUT */
enum { ARPC_D_OFF, ARPC_D_TIMB, ARPC_D_DEC, ARPC_D_PAN, ARPC_D_CUT, ARPC_D_VEL, ARPC_D_GATE, ARPC_D_RATCH, ARPC_D_OCT,
       ARPC_D_TD, ARPC_D_TP, ARPC_D_DP, ARPC_D_TDP, ARPC_NDEST };
#define ARPC_DB_TIMB 1u                    /* arpc_dest_bits(): the block-level destinations a DEST names */
#define ARPC_DB_DEC 2u
#define ARPC_DB_PAN 4u
#define ARPC_DB_CUT 8u

typedef struct {
    uint32_t w;      /* packed: bits 0-5 j (pattern step 0..63), 6-11 r (euclid remainder), 12-18 k (cursor in the
                      * expanded list / cycle, 0..127), 19-26 lfsr (8 bits, never 0), 27-30 pass (0..15), 31 START */
    uint8_t mv;      /* the last hit's modulation, 128 + mod (block destinations read it between hits) */
} arpc_st_t;

typedef struct {
    uint8_t mode;    /* ARPC_* */
    uint8_t order;   /* 0 low to high, 1 as played (MODE ORD: as played always) */
    uint8_t oct;     /* 1..4 octaves */
    uint8_t odir;    /* ARPC_OUP .. */
    uint8_t hits;    /* 0 (or >= steps): every step a hit, the legacy ARP */
    uint8_t steps;   /* 1..32 */
    uint8_t rot;     /* 0..steps-1 */
    uint8_t gate;    /* 1..127 of the step */
    uint8_t src;     /* ARPC_S_* */
    int8_t amt;      /* -100..100 (%) */
    uint8_t dest;    /* ARPC_D_* */
    uint8_t e2;      /* the second euclid's hits over 2 x steps (SRC E2) */
} arpc_par_t;

typedef struct {
    uint8_t n;       /* notes this hit (0: a rest) */
    uint8_t note[4];
    uint8_t vel;     /* 1..127 */
    uint8_t gate;    /* 1..127 of the step (the host: arp_off = period * gate >> 7) */
    uint8_t ratch;   /* 1..3 hits in the step */
    uint8_t acc;     /* 1: an accent hit (the accents' euclid) */
    int8_t mod;      /* -127..127, after AMOUNT (the block destinations') */
} arpc_ev_t;

void arpc_start(arpc_st_t *s, const arpc_par_t *p, uint8_t seed);   /* a new chord (first key) or PLAY */
/* one step: notes[n] as played (n <= ARPC_MAXN), vel the keys'. Returns ev->n (0: a rest or nothing held) */
uint32_t arpc_step(arpc_st_t *s, const arpc_par_t *p, const uint8_t *notes, uint32_t n, uint8_t vel, arpc_ev_t *ev);
uint32_t arpc_dest_bits(uint32_t dest);  /* the block destinations (ARPC_DB_*) of a DEST */
uint32_t arpc_hit(const arpc_par_t *p, uint32_t j);   /* the pattern's step j a hit (the screen's ring; no state) */
#endif
