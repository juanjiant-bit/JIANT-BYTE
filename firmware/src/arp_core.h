/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Juan Ignacio Antonucci (Juan Jiant) */
/* (V10.8.98) the ARP's portable core (arp_core.c), shared in design with JIANT BYTE: a euclidean rhythm E(HITS, STEPS, ROT)
 * over the note patterns (MODE), OCT octaves UP / DN / CTR, and MOD: per hit a source x AMT, held to the next hit, on VEL GATE
 * RATCH OCT here, on TIMB DEC PAN CUT by the host. All state by pointer (arpc_st_t: 5 bytes), no statics but const tables.
 * The firmware includes it in its unity build with ARPC_API static (seq.c); the host tests compile it alone.
 * (V10.8.99) eight more modes, after STACK2 (the state as it was): SPIRAL from the middle note outward, up and down in
 * turn; SKIP the list by a stride prime to its length (every note once a cycle); MIRROR UP to the first note an octave
 * over the top, then down (no end twice); BOUNCE up and down the list, turning at its ends and on every accent; STAIR
 * UP, each cycle a note later; CHAOS a logistic map (r 3.9, nudged by the LFSR) over the list; TRIAD each note's
 * broken triad in the list (note, +2, +4: past the top an octave up, one at most); SHUFFL every note once a cycle in a new order
 * (a stride and a start the LFSR draws). Integer, no division: the cursor and PASS as before */
#ifndef ARP_CORE_H
#define ARP_CORE_H
#include <stdint.h>
#ifndef ARPC_API
#define ARPC_API
#endif
#define ARPC_MAXN 16u
#define ARPC_MAXL 64u
enum { ARPC_OFF, ARPC_UP, ARPC_DN, ARPC_UPDN, ARPC_RND, ARPC_ORD, ARPC_REPEAT, ARPC_DNUP, ARPC_UP8, ARPC_CONV,
       ARPC_DIVG, ARPC_PINKY, ARPC_THUMB, ARPC_WALK, ARPC_CHORD,
       ARPC_HARM = 24, ARPC_INV, ARPC_STACK2,
       ARPC_SPIRAL, ARPC_SKIP, ARPC_MIRROR, ARPC_BOUNCE, ARPC_STAIR, ARPC_CHAOS, ARPC_TRIAD, ARPC_SHUFFL,   /* (V10.8.99) */
       ARPC_NMODE };
enum { ARPC_OUP, ARPC_ODN, ARPC_OCTR };
enum { ARPC_S_STEP, ARPC_S_NOTE, ARPC_S_OCT, ARPC_S_ACC, ARPC_S_E2, ARPC_S_RND, ARPC_NSRC };
enum { ARPC_D_OFF, ARPC_D_TIMB, ARPC_D_DEC, ARPC_D_PAN, ARPC_D_CUT, ARPC_D_VEL, ARPC_D_GATE, ARPC_D_RATCH, ARPC_D_OCT,
       ARPC_D_TD, ARPC_D_TP, ARPC_D_DP, ARPC_D_TDP, ARPC_NDEST };
#define ARPC_DB_TIMB 1u
#define ARPC_DB_DEC 2u
#define ARPC_DB_PAN 4u
#define ARPC_DB_CUT 8u
typedef struct { uint32_t w; /* bits 0-5 step, 6-11 cycle, 12-18 cursor, 19-26 lfsr, 27-30 pass, 31 START */ uint8_t mv; } arpc_st_t;
typedef struct { uint8_t mode, order, oct, odir, hits, steps, rot, gate, src; int8_t amt; uint8_t dest, e2; } arpc_par_t;
typedef struct { uint8_t n, note[4], vel, gate, ratch, acc; int8_t mod; } arpc_ev_t;
ARPC_API void arpc_start(arpc_st_t *s, const arpc_par_t *p, uint8_t seed);
ARPC_API uint32_t arpc_step(arpc_st_t *s, const arpc_par_t *p, const uint8_t *notes, uint32_t n, uint8_t vel, arpc_ev_t *ev);
ARPC_API uint32_t arpc_dest_bits(uint32_t dest);
ARPC_API uint32_t arpc_hit(const arpc_par_t *p, uint32_t j);
#endif
