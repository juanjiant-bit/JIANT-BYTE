/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Juan Ignacio Antonucci (Juan Jiant) */
/* (SMK-37, BOARD_SMK37 only; docs/SMK37.md "MIDI controller") The MIDI controller's rules: what each control sends. No
 * HAL and no screen, so tests/smk_ctl_test.c checks them on the host (every control a number of its own, every note-on
 * its note-off on the channel and at the pitch it started with). smk_ctl.c is the rest.
 *   CC numbers: only ones MIDI leaves undefined (knobs, faders, PLAY, REC) or as general-purpose switches (80..83), so
 *   nothing a synth or a DAW does by itself with a CC (volume, pan, sustain ...) happens by turning a knob */
#pragma once
#include <stdint.h>
#include "smk_map.h"

#define SCT_KB 3u                                       /* KNOB BANK: A B C (8 knobs each) */
#define SCT_FB 2u                                       /* FADER BANK: A B (4 faders each) */
static const uint8_t SCT_KNOB[SCT_KB] = {20, 102, 110};  /* a bank's first CC, K1..K8 the next ones */
static const uint8_t SCT_FADER[SCT_FB][4] = {{28, 29, 30, 31}, {3, 9, 14, 15}};
static inline uint32_t sct_knob_cc(uint32_t bank, uint32_t k) { return SCT_KNOB[bank % SCT_KB] + (k & 7u); }
/* button id (hal/smk_input.h: 6 ARP .. 17 SEQ REC) -> its CC: 127 pressed, 0 let go; 0 none (the controller's own) */
static const uint8_t SCT_BTN[18] = {0, 0, 0, 0, 0, 0, 80, 81, 82, 83, 0, 0, 85, 86, 87, 88, 118, 119};

enum { SCT_ABS, SCT_REL };                              /* KNOBS: 0..127 kept here; or +1 / -1 (two's complement) */
enum { SCT_TR_MMC, SCT_TR_CC, SCT_TR_START };           /* PLAY / REC: the CC and MMC (USB), the CC, the CC and START / STOP */
enum { SCT_PR_OFF, SCT_PR_POLY, SCT_PR_CHAN };          /* PRESS: the pads' pressure */
enum { SCT_CH, SCT_PCH, SCT_KMODE, SCT_TRANS, SCT_VEL, SCT_PBASE, SCT_PRESS, SCT_PROW, SCT_NSET };
static const uint8_t SCT_MAX[SCT_NSET] = {15, 15, 1, 2, 3, 112, 2, 1};
static const uint8_t SCT_DEF[SCT_NSET] = {0, 9, SCT_ABS, SCT_TR_MMC, 2, 36, SCT_PR_OFF, 0};   /* CH 1, the pads CH 10
                                                         * from C1 (36, the GM kick), VELOCITY NORMAL */

typedef struct {
    uint8_t set[SCT_NSET];                              /* the setup page (SCT_*) */
    int8_t oct;                                         /* the keys', -4..4 */
    uint8_t kn[SMK_KEYS], kc[SMK_KEYS];                 /* a key's note sounding + 1 (0 none), its channel */
    uint8_t pn[16], pc[16];                             /* the pads' */
    uint8_t pp[16];                                     /* the pads' pressure as sent */
} sct_t;
#ifndef SCT_TX
#error "SCT_TX(st, d1, d2): a channel message out"
#endif

static inline uint32_t sct_key_note(uint32_t id, int32_t oct) { return smk_key_note(id, oct); }   /* C3 (48) + id + 12 oct */
/* hardware pad hw (0..7 the top row, left to right; 8..15 the bottom): its place, 0..15. PAD 1: TOP, 1..8 the top row
 * (the board's own numbers), or BOTTOM, 1..8 the bottom one (as the drum pads of a DAW are drawn) */
static inline uint32_t sct_pad_place(const sct_t *c, uint32_t hw) { return (c->set[SCT_PROW] ? hw ^ 8u : hw) & 15u; }

/* (either direction off: a key struck again first lets its note go) */
static void sct_key(sct_t *c, uint32_t id, uint32_t vel)
{
    if (id >= SMK_KEYS)
        return;
    if (c->kn[id]) {
        SCT_TX(0x80u | c->kc[id], c->kn[id] - 1u, 0u);
        c->kn[id] = 0;
    }
    if (vel) {
        c->kn[id] = (uint8_t)(sct_key_note(id, c->oct) + 1u);
        c->kc[id] = c->set[SCT_CH] & 15u;
        SCT_TX(0x90u | c->kc[id], c->kn[id] - 1u, vel & 127u);
    }
}
static void sct_pad(sct_t *c, uint32_t hw, uint32_t vel)
{
    hw &= 15u;
    if (c->pn[hw]) {
        if (c->pp[hw])                                  /* (its pressure back to 0 before it ends) */
            c->set[SCT_PRESS] == SCT_PR_CHAN ? SCT_TX(0xD0u | c->pc[hw], 0u, 0u) : SCT_TX(0xA0u | c->pc[hw], c->pn[hw] - 1u, 0u);
        SCT_TX(0x80u | c->pc[hw], c->pn[hw] - 1u, 0u);
        c->pn[hw] = c->pp[hw] = 0;
    }
    if (vel) {
        c->pn[hw] = (uint8_t)(c->set[SCT_PBASE] + sct_pad_place(c, hw) + 1u);
        c->pc[hw] = c->set[SCT_PCH] & 15u;
        SCT_TX(0x90u | c->pc[hw], c->pn[hw] - 1u, vel & 127u);
    }
}
/* a held pad's pressure (0..127), sent when it has moved by 3 or reached an end */
static void sct_press(sct_t *c, uint32_t hw, uint32_t v)
{
    int32_t d = (int32_t)v - c->pp[hw];
    if (!c->set[SCT_PRESS] || !c->pn[hw] || !d || (d < 3 && d > -3 && v != 0u && v != 127u))
        return;
    c->pp[hw] = (uint8_t)v;
    if (c->set[SCT_PRESS] == SCT_PR_CHAN)
        SCT_TX(0xD0u | c->pc[hw], v, 0u);
    else
        SCT_TX(0xA0u | c->pc[hw], c->pn[hw] - 1u, v);
}
/* every note this has sounding let go (a panic, the mode left) */
static void sct_release(sct_t *c)
{
    uint32_t i;
    for (i = 0; i < SMK_KEYS; i++)
        sct_key(c, i, 0);
    for (i = 0; i < 16u; i++)
        sct_pad(c, i, 0);
}
/* a knob's s detents, ms after its last one: ABS, the new value of v; quicker turns go further */
static inline uint32_t sct_turn(uint32_t v, int32_t s, uint32_t ms)
{
    int32_t x = (int32_t)v + s * (ms < 20u ? 5 : ms < 45u ? 3 : ms < 80u ? 2 : 1);
    return (uint32_t)(x < 0 ? 0 : x > 127 ? 127 : x);
}
static inline uint32_t sct_rel(int32_t s) { return (uint32_t)(s > 63 ? 63 : s < -63 ? -63 : s) & 127u; }
