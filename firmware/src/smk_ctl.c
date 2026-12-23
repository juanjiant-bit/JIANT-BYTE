/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Juan Ignacio Antonucci (Juan Jiant) */
/* (SMK-37, BOARD_SMK37 only; included by smk.c, docs/SMK37.md "MIDI controller") The SMK-37 as a MIDI controller and
 * nothing else: the synth stopped and silent, deaf to MIDI, every control sending MIDI over USB and out of the TRS jack.
 *   IN / OUT  KNOB BANK + FADER BANK held 1 s; or KNOB BANK held at power-on; a FELUCCA_SMK_CTL=1 build starts in it
 *   37 KEYS   notes at their velocity (CH, C3..C6, OCTAVE -/+); PITCH, MOD (CC1), the pedal (CC64)
 *   16 PADS   notes at their velocity (their own channel, 10; from 36), their pressure if asked
 *   K1..K8    CC, KNOB BANK A B C; F1..F4 CC, FADER BANK A B (smk_ctl.h); < > PROGRAM CHANGE
 *   PLAY REC  CC 118 / 119 with MMC over USB, or START / STOP; the eight buttons ARP .. SEQ CC 80..83, 85..88
 *   BT        PANIC; GLOBE the setup page (K1..K8)
 * From the host: a CC of a knob or a fader moves the number shown (a DAW's feedback, so ABS never jumps), a note on the
 * pads' channel lights its pad. Two sides: smk_ctl_block, the keys' block's (the audio interrupt: the one place that
 * sends, midi_out_event_at's one producer), and smk_ctl_loop, the main loop's (knobs, buttons, faders, the screen),
 * which hands its messages over in smk_ctl.q. */
static void smk_ctl_tx(uint32_t st, uint32_t d1, uint32_t d2);
#define SCT_TX(st, d1, d2) smk_ctl_tx((st), (d1), (d2))
#include "smk_ctl.h"
#ifndef FELUCCA_SMK_CTL
#define FELUCCA_SMK_CTL 0                               /* 1: the MIDI CONTROLLER package: power-on starts in it */
#endif
#define SCT_Q 64u
static struct {
    sct_t c;
    volatile uint8_t was, panic, midi;                  /* the block's: in it; PANIC asked; something came in or went out */
    uint32_t skip;                                      /* the 27 keys down as the mode changed: not played until let go */
    uint8_t wch, tick;                                  /* the wheels' channel; the pads' pressure every 8th block */
    volatile uint8_t pin[16];                           /* the pads the host lights (its note-ons' velocity) */
    volatile uint32_t last;                             /* the last message sent, for the screen (st | d1 << 8 | d2 << 16) */
    uint32_t q[SCT_Q];
    volatile uint8_t qw, qr;
    /* the main loop's */
    volatile uint8_t val[SCT_KB][8], fv[SCT_FB][4];     /* the values as sent (or as the host sent them back) */
    uint32_t kt[8];                                     /* each knob's last detent (ms) */
    uint8_t fr[4], fseen;                               /* the faders as read; read once */
    uint8_t kb, fb, page, play, rec, prog, gest, clear;
    uint32_t t_gest, held, drawn[24], t_draw, full;
} smk_ctl __attribute__((section(".pool"), aligned(4)));

/* ------------------------------------------------------ the audio side --- */
static void smk_ctl_tx(uint32_t st, uint32_t d1, uint32_t d2)
{
    midi_out_event_at((st >> 4) | st << 8 | (d1 & 127u) << 16 | (d2 & 127u) << 24, 0);
    smk_ctl.last = st | (d1 & 127u) << 8 | (d2 & 127u) << 16;
}
/* the main loop's messages: whole packets (an MMC's two together), a few a block, never into the last places of the
 * USB ring or half of the jack's queue: those are the notes' */
static void smk_ctl_drain(void)
{
    uint32_t n = 0;
    while (smk_ctl.qr != smk_ctl.qw && n < 6u) {
        uint32_t p = smk_ctl.q[smk_ctl.qr % SCT_Q];
        if (mo_w - mo_r > MQ - 24u && usb.config && !usb.suspended)
            break;
#if FELUCCA_SMK_TRS
        if ((uint16_t)(smk_mo.w - smk_mo.r) > SMK_MQ / 2u && !smk_mo.fault)
            break;
#endif
        smk_ctl.qr++;
        n++;
        midi_out_event_at(p, 0);
        if ((p & 15u) - 8u < 7u)
            smk_ctl.last = p >> 8;
        else if ((p & 15u) == 4u && smk_ctl.qr != smk_ctl.qw)   /* (SysEx: its end right after it) */
            midi_out_event_at(smk_ctl.q[smk_ctl.qr++ % SCT_Q], 0);
    }
}
static void smk_ctl_wheels_off(void)
{
    uint32_t ch = smk_ctl.wch;
    if (smk_kb.bend) smk_ctl_tx(0xE0u | ch, 0, 64);
    if (smk_kb.mod) smk_ctl_tx(0xB0u | ch, 1, 0);
    if (smk_kb.ped) smk_ctl_tx(0xB0u | ch, 64, 0);
    smk_kb.bend = 0;
    smk_kb.mod = smk_kb.ped = 0;
}
/* smk_kb_block's step while the mode is on (and once as it goes on or off): the 27 keys the synth may have (none) */
static __attribute__((noinline)) uint32_t smk_ctl_block(uint32_t cur, uint32_t rt)
{
    static uint32_t prev;
    uint32_t ch, k, on = smk_ctl_on;
    int32_t e;
    if (!on && !smk_ctl.was) {                          /* (off: the keys down as it went off, until let go) */
        smk_ctl.skip &= cur | rt;
        return cur & ~smk_ctl.skip;
    }
    if (on != smk_ctl.was) {
        smk_ctl.was = (uint8_t)on;
        if (on) {                                       /* in: what the synth's keys, wheels and pedal hold let go */
            smk_kb.ped = 0;
            for (k = 27u; k < SMK_KEYS; k++)
                smk_outer(k, 0);
            for (k = 0; k < SMK_KEYS; k++)
                smk_sus_end(k);
            smk_kb.bend = 0;
            smk_kb.mod = 0;
            smk_ctl.wch = smk_ctl.c.set[SCT_CH];
#if FELUCCA_SMK_TRS
            smk_kb.mo = 0xFFu;                          /* (the jack on, whatever MIDI OUT says) */
            smk_mo_enable(1);
#endif
        } else {                                        /* out: everything sounding out there let go */
            sct_release(&smk_ctl.c);
            smk_ctl_wheels_off();
            smk_kb.sel = (uint8_t)(song.sel % NTRK + 1u);
#if FELUCCA_SMK_TRS
            smk_kb.mo = 0;
#endif
        }
        smk_ctl.skip = cur | rt;
        while (smk_extkey_take() >= 0) {}
        while (smk_pad_take() >= 0) {}
        prev = cur;
        return 0;
    }
    if (smk_ctl.panic) {
        smk_ctl.panic = 0;
        sct_release(&smk_ctl.c);
        smk_ctl_wheels_off();
        for (k = 0; k < 2u; k++) {
            ch = smk_ctl.c.set[k ? SCT_PCH : SCT_CH];
            smk_ctl_tx(0xB0u | ch, 64, 0);
            smk_ctl_tx(0xB0u | ch, 123, 0);
        }
    }
    smk_ctl.skip &= cur | rt;
    for (k = 0; k < 27u; k++) {
        uint32_t b = 1u << k;
        if (((cur ^ prev) & b) && !(smk_ctl.skip & b) && !kb_boot_hold)
            sct_key(&smk_ctl.c, k + SMK_KB_F3, cur & b ? fm1_in.note_vel[k] : 0u);
    }
    prev = cur;
    while ((e = smk_extkey_take()) >= 0)
        if (!kb_boot_hold || !(e & 127))
            sct_key(&smk_ctl.c, ((uint32_t)e >> 8) & 63u, (uint32_t)e & 127u);
    while ((e = smk_pad_take()) >= 0)
        if (!kb_boot_hold || !(e & 127))
            sct_pad(&smk_ctl.c, ((uint32_t)e >> 8) & 15u, (uint32_t)e & 127u);
    if (!(++smk_ctl.tick & 7u))
        for (k = 0; k < 16u; k++)
            sct_press(&smk_ctl.c, k, fm1_in.pad_press[k]);
    if (!smk_kb.cal) {                                  /* (the rests, as smk_kb_block) */
        if (fm1_in.frames < 64u)
            return 0;
        smk_kb.ped0 = fm1_in.pedal;
        smk_kb.cal = 1;
    }
    ch = smk_ctl.c.set[SCT_CH];
    if (ch != smk_ctl.wch) {                            /* another channel: the old one's wheels let go */
        smk_ctl_wheels_off();
        smk_ctl.wch = (uint8_t)ch;
    }
    smk_wheels_feed(&smk_kb.w, fm1_in.wheel[0], fm1_in.wheel[1]);
    {
        int32_t b = smk_bend14(&smk_kb.w, fm1_in.wheel[0]), d = b - smk_kb.bend, pd = (int32_t)fm1_in.pedal - smk_kb.ped0;
        uint32_t m = smk_mod7(&smk_kb.w, fm1_in.wheel[1]), p = pd > SMK_PED_ON || -pd > SMK_PED_ON;
        if (d && (b == 0 || b == 8191 || b == -8192 || d > 63 || d < -63)) {
            uint32_t v = (uint32_t)(b + 8192);
            smk_ctl_tx(0xE0u | ch, v & 127u, v >> 7);
            smk_kb.bend = (int16_t)b;
        }
        if (m != smk_kb.mod && (m == 0u || m == 127u || m > smk_kb.mod + 1u || m + 1u < smk_kb.mod)) {
            smk_ctl_tx(0xB0u | ch, 1, m);
            smk_kb.mod = (uint8_t)m;
        }
        if (p != smk_kb.ped) {
            smk_ctl_tx(0xB0u | ch, 64, p ? 127u : 0u);
            smk_kb.ped = (uint8_t)p;
        }
    }
    smk_ctl_drain();
    return 0;
}
/* seq.c events_block: MIDI in while the mode is on, instead of the synth */
static __attribute__((noinline)) void smk_ctl_in(uint32_t st, uint32_t ch, uint32_t d1, uint32_t d2)
{
    uint32_t i, k;
    if (st == 0xB0u && ch == smk_ctl.c.set[SCT_CH]) {
        for (k = 0; k < SCT_KB; k++)
            if (d1 - SCT_KNOB[k] < 8u)
                smk_ctl.val[k][d1 - SCT_KNOB[k]] = (uint8_t)d2;
        for (k = 0; k < SCT_FB; k++)
            for (i = 0; i < 4u; i++)
                if (d1 == SCT_FADER[k][i])
                    smk_ctl.fv[k][i] = (uint8_t)d2;
    } else if ((st == 0x90u || st == 0x80u) && ch == smk_ctl.c.set[SCT_PCH]) {
        i = d1 - smk_ctl.c.set[SCT_PBASE];
        if (i < 16u)                                    /* (sct_pad_place is its own inverse) */
            smk_ctl.pin[sct_pad_place(&smk_ctl.c, i)] = st == 0x90u ? (uint8_t)d2 : 0u;
    }
}

/* --------------------------------------------------- the main loop's side --- */
static int smk_ctl_put(uint32_t p)                      /* 0: no room (the caller keeps what it had) */
{
    uint8_t w = smk_ctl.qw;
    if ((uint8_t)(w - smk_ctl.qr) >= SCT_Q - 2u)
        return 0;
    smk_ctl.q[w % SCT_Q] = p;
    RING_PUBLISH();
    smk_ctl.qw = (uint8_t)(w + 1u);
    return 1;
}
static int smk_ctl_msg(uint32_t st, uint32_t d1, uint32_t d2)
{
    st |= smk_ctl.c.set[SCT_CH];
    return smk_ctl_put(st >> 4 | st << 8 | d1 << 16 | d2 << 24);
}
static void smk_ctl_mmc(uint32_t cmd)                   /* F0 7F 7F 06 cmd F7 (2 PLAY, 1 STOP, 6 REC, 7 REC OFF) */
{
    uint8_t w = smk_ctl.qw;
    if ((uint8_t)(w - smk_ctl.qr) >= SCT_Q - 4u)
        return;
    smk_ctl.q[w % SCT_Q] = 0x7F7FF004u;                 /* (published together: the block takes both or none) */
    smk_ctl.q[(w + 1u) % SCT_Q] = 0xF7000607u | cmd << 16;
    RING_PUBLISH();
    smk_ctl.qw = (uint8_t)(w + 2u);
}
/* the gesture: KNOB BANK + FADER BANK held 1 s; 1 once */
static int smk_ctl_gesture(void)
{
    const uint32_t B = 1u << SMK_BTN_KNOB_BANK | 1u << SMK_BTN_FADER_BANK;
    if ((fm1_in.buttons & B) != B) {
        smk_ctl.gest = 0;
        return 0;
    }
    if (!smk_ctl.gest) {
        smk_ctl.gest = 1;
        smk_ctl.t_gest = fm1_ms;
    }
    if (smk_ctl.gest == 1u && fm1_ms - smk_ctl.t_gest >= 1000u) {
        smk_ctl.gest = 2;
        return 1;
    }
    return 0;
}
static void smk_ctl_enter(void)
{
    uint32_t i;
    if (!smk_ctl.full) {                                /* (the first time: the defaults; then as it was left) */
        for (i = 0; i < SCT_NSET; i++)
            smk_ctl.c.set[i] = SCT_DEF[i];
        smk_ctl.c.set[SCT_VEL] = (uint8_t)((VEL_SET ^ 2u) & 3u);
    }
    smk_ctl.full = 1;
    smk_ctl.fseen = smk_ctl.page = smk_ctl.play = smk_ctl.rec = 0;
    for (i = 0; i < 16u; i++)
        smk_ctl.pin[i] = 0;
    transport_req = 2;                                  /* the song stopped, every voice let go */
    panic_all = 1;
    smk_pad_key = SMK_PK_NONE;                          /* the pads through their queue: the block's */
    (void)fm1_input_edges(0);
    for (i = 0; i < 8u; i++)
        (void)fm1_enc_take(i);
    smk_ctl.clear = 1;                                  /* (the screen: the loop's first pass, after the synth's last) */
    smk_ctl_on = 1;
}
static void smk_ctl_leave(void)
{
    uint32_t i;
    smk_ctl_on = 0;
    (void)fm1_input_edges(0);
    (void)fm1_input_note_edges();
    for (i = 0; i < 8u; i++)
        (void)fm1_enc_take(i);
    smk.fctx = 0;                                       /* (the faders picked up again) */
    lcd_fill(0, 0, 240, 240, T_BG);
    scrn.idle = fm1_ms;
    ui.force = 1;
}
C2_FN static void smk_ctl_input(void)
{
    uint32_t rel, pr = fm1_input_edges(&rel), k, i;
    int32_t s;
    (void)fm1_input_note_edges();
#define SCT_HIT(b) ((pr >> (b)) & 1u)
    if (SCT_HIT(SMK_BTN_KNOB_BANK) && !((fm1_in.buttons >> SMK_BTN_FADER_BANK) & 1u))
        smk_ctl.kb = (uint8_t)((smk_ctl.kb + 1u) % SCT_KB);
    if (SCT_HIT(SMK_BTN_FADER_BANK) && !((fm1_in.buttons >> SMK_BTN_KNOB_BANK) & 1u))
        smk_ctl.fb = (uint8_t)((smk_ctl.fb + 1u) % SCT_FB);
    if ((fm1_in.buttons & FM1_OCT_BOTH) == FM1_OCT_BOTH) {
        if (pr & FM1_OCT_BOTH)
            smk_ctl.c.oct = 0;                          /* (both: back to 0) */
    } else {
        s = (int32_t)SCT_HIT(FM1_BTN_OCT_UP) - (int32_t)SCT_HIT(FM1_BTN_OCT_DOWN);
        smk_ctl.c.oct = (int8_t)clamp(smk_ctl.c.oct + s, -4, 4);
    }
    s = (int32_t)SCT_HIT(SMK_BTN_RIGHT) - (int32_t)SCT_HIT(SMK_BTN_LEFT);
    if (s) {
        smk_ctl.prog = (uint8_t)clamp(smk_ctl.prog + s, 0, 127);
        smk_ctl_msg(0xC0u, smk_ctl.prog, 0);
    }
    if (SCT_HIT(10))                                    /* GLOBE */
        smk_ctl.page ^= 1u;
    if (SCT_HIT(11)) {                                  /* BT */
        smk_ctl.panic = 1;
        smk_ctl.play = smk_ctl.rec = 0;
        for (i = 0; i < 16u; i++)
            smk_ctl.pin[i] = 0;
    }
    for (k = 6; k < 18u; k++)
        if (SCT_BTN[k] && (((pr | rel) >> k) & 1u)) {
            if (SCT_HIT(k))
                smk_ctl_msg(0xB0u, SCT_BTN[k], 127);
            if ((rel >> k) & 1u)
                smk_ctl_msg(0xB0u, SCT_BTN[k], 0);
        }
    if (SCT_HIT(16)) {                                  /* SEQ PLAY */
        smk_ctl.play ^= 1u;
        if (!smk_ctl.play)
            smk_ctl.rec = 0;
        if (smk_ctl.c.set[SCT_TRANS] == SCT_TR_MMC)
            smk_ctl_mmc(smk_ctl.play ? 2u : 1u);
        else if (smk_ctl.c.set[SCT_TRANS] == SCT_TR_START)
            smk_ctl_put(smk_ctl.play ? 0xFA0Fu : 0xFC0Fu);
    }
    if (SCT_HIT(17)) {                                  /* SEQ REC */
        smk_ctl.rec ^= 1u;
        if (smk_ctl.c.set[SCT_TRANS] == SCT_TR_MMC)
            smk_ctl_mmc(smk_ctl.rec ? 6u : 7u);
    }
#undef SCT_HIT
    for (k = 0; k < 8u; k++) {
        uint32_t v, n, dt = fm1_ms - smk_ctl.kt[k];
        if (!(s = fm1_enc_take(k)))
            continue;
        smk_ctl.kt[k] = fm1_ms;
        if (smk_ctl.page) {                             /* the setup page: K1..K8 its eight settings */
            int32_t x = clamp(smk_ctl.c.set[k] + (k == SCT_PBASE && dt < 45u ? 4 * s : s), 0, SCT_MAX[k]);
            if (k == SCT_VEL)
                VEL_SET = (uint8_t)((VEL_SET & ~3u) | (((uint32_t)x ^ 2u) & 3u));   /* (vel_poll: the HAL's curve) */
            smk_ctl.c.set[k] = (uint8_t)x;
            continue;
        }
        v = smk_ctl.val[smk_ctl.kb][k];
        n = sct_turn(v, s, dt);
        if (smk_ctl.c.set[SCT_KMODE] == SCT_REL)
            smk_ctl_msg(0xB0u, sct_knob_cc(smk_ctl.kb, k), sct_rel(s));
        else if (n == v || !smk_ctl_msg(0xB0u, sct_knob_cc(smk_ctl.kb, k), n))
            continue;
        smk_ctl.val[smk_ctl.kb][k] = (uint8_t)n;
    }
    if (fm1_in.frames >= 128u) {                        /* (their filters settled) moved: sent; never by itself */
        for (k = 0; k < 4u; k++) {
            uint32_t v = fm1_in.fader[k];
            if (smk_ctl.fseen && v != smk_ctl.fr[k]) {
                if (!smk_ctl_msg(0xB0u, SCT_FADER[smk_ctl.fb][k], v))
                    continue;
                smk_ctl.fv[smk_ctl.fb][k] = (uint8_t)v;
            }
            smk_ctl.fr[k] = (uint8_t)v;
        }
        smk_ctl.fseen = 1;
    }
}
C2_FN static void smk_ctl_leds(void)
{
    uint32_t i, blink = (fm1_ms / 250u) & 1u;
    for (i = 0; i < SMK_NLED; i++)
        fm1_led[i] = i < 18u && ((fm1_in.buttons >> i) & 1u);
    fm1_led[SMK_BTN_KNOB_BANK] = smk_ctl.kb == 1u || (smk_ctl.kb == 2u && blink);   /* A dark, B lit, C blinking */
    fm1_led[SMK_BTN_FADER_BANK] = smk_ctl.fb;
    fm1_led[FM1_BTN_OCT_DOWN] |= smk_ctl.c.oct < 0;
    fm1_led[FM1_BTN_OCT_UP] |= smk_ctl.c.oct > 0;
    fm1_led[10] = smk_ctl.page;
    fm1_led[16] = smk_ctl.play;
    fm1_led[17] = smk_ctl.rec;
    for (i = 0; i < 16u; i++) {                         /* the pads: a colour a row of four, hit bright, the host's too */
        uint32_t hit = smk_ctl.c.pn[i] | smk_ctl.pin[i];
        smk_pad_rgb(i, hit ? 0xFFFFu : T_K(sct_pad_place(&smk_ctl.c, i) / 4u), hit ? SMK_PAD_LIT : SMK_PAD_MID / 2u);
    }
    padled_flush();
}

/* -------------------------------------------------------------- the screen --- */
#define SCT_CW 60                                       /* a card's width: four a row */
C2_FN static void smk_ctl_name(char *b, uint32_t n)           /* a note's name, C3 = 48 (as the keybed's first key) */
{
    static const char N[] = "C\0C#\0D\0D#\0E\0F\0F#\0G\0G#\0A\0A#\0B";
    str_cpy(b, str_nth(N, n % 12u), 4);
    fmt_int(b + str_len(b), (int32_t)(n / 12u) - 1);
}
C2_FN static void smk_ctl_setval(char *b, uint32_t k)
{
    static const char T[] = "ABS\0REL\0" "+MMC\0CC\0START\0" "OFF\0SOFT\0NORM\0HARD\0" "OFF\0POLY\0CHAN\0" "TOP\0LOW";
    static const uint8_t AT[SCT_NSET] = {0, 0, 0, 2, 5, 0, 9, 12};
    uint32_t v = smk_ctl.c.set[k];
    if (k <= SCT_PCH)
        fmt_int(b, (int32_t)v + 1);
    else if (k == SCT_PBASE)
        smk_ctl_name(b, v);
    else
        str_cpy(b, str_nth(T, AT[k] + v), 8);
}
C2_FN static void smk_ctl_card(uint32_t i, uint32_t x, uint32_t y, uint32_t h, const char *nm, const char *v, uint32_t at, uint16_t c)
{
    uint32_t hot = i < 8u && fm1_ms - smk_ctl.kt[i] < 600u;
    cv_begin(SCT_CW - 4u, h, T_BG);
    cv_rrect(0, 0, SCT_CW - 4, (int32_t)h, 4, hot ? T_RAISE : T_SURF, T_BG);
    cv_text_in(0, 2, SCT_CW - 4, &AF_S, nm, T_MID, hot ? T_RAISE : T_SURF);
    cv_text_in(0, 17, SCT_CW - 4, &AF_M, v, hot ? T_TEXT : c, hot ? T_RAISE : T_SURF);
    if (at <= 127u) {                                   /* the value's bar */
        cv_rect(6, (int32_t)h - 7, 44, 3, T_LINE);
        cv_rect(6, (int32_t)h - 7, (int32_t)(at * 44u + 63u) / 127, 3, c);
    }
    cv_blit(x + 2u, y);
}
C2_FN static uint32_t smk_ctl_sig(uint32_t i, uint32_t v)     /* 1: region i's picture is another one now (v: what it shows) */
{
    if (smk_ctl.drawn[i] == v + 1u)
        return 0;
    smk_ctl.drawn[i] = v + 1u;
    return 1;
}
/* region i of the screen, drawn if what it shows changed: one a pass, so the knobs are read between them */
C2_FN static int smk_ctl_draw(uint32_t i)
{
    static const char SETN[] = "KEYS CH\0PADS CH\0KNOBS\0PLAY REC\0VELOCITY\0PAD 1\0PRESS\0PADS 1-8";
    char b[24];
    uint32_t k, v;
    if (i < 8u) {                                       /* K1..K8, or the setup's eight */
        uint32_t hot = fm1_ms - smk_ctl.kt[i] < 600u;
        v = smk_ctl.page ? smk_ctl.c.set[i] : smk_ctl.val[smk_ctl.kb][i];
        if (!smk_ctl_sig(i, v | smk_ctl.kb << 8 | (uint32_t)smk_ctl.page << 12 | hot << 13 | (uint32_t)smk_ctl.c.set[SCT_KMODE] << 14))
            return 0;
        if (smk_ctl.page) {
            char w[8];
            smk_ctl_setval(w, i);
            smk_ctl_card(i, i % 4u * SCT_CW, 28u + i / 4u * 50u, 46, str_nth(SETN, i), w, 255, T_K(i));
        } else {
            char w[8];
            str_cpy(b, "CC ", sizeof b);
            fmt_int(b + 3, (int32_t)sct_knob_cc(smk_ctl.kb, i));
            if (smk_ctl.c.set[SCT_KMODE] == SCT_REL)
                str_cpy(w, "+/-", sizeof w);
            else
                fmt_int(w, (int32_t)v);
            smk_ctl_card(i, i % 4u * SCT_CW, 28u + i / 4u * 50u, 46, b, w, smk_ctl.c.set[SCT_KMODE] == SCT_REL ? 255u : v, T_K(i));
        }
        return 1;
    }
    if (i < 12u) {                                      /* F1..F4 */
        k = i - 8u;
        v = smk_ctl.fv[smk_ctl.fb][k];
        if (!smk_ctl_sig(i, v | (uint32_t)smk_ctl.fb << 8))
            return 0;
        cv_begin(52, 22, T_BG);
        cv_rect(0, 18, 52, 3, T_LINE);
        cv_rect(0, 18, (int32_t)(v * 52u + 63u) / 127, 3, T_THEME);
        str_cpy(b, "CC", sizeof b);
        fmt_int(b + 2, SCT_FADER[smk_ctl.fb][k]);
        cv_text(0, 0, &AF_S, b, T_DIM);
        fmt_int(b, (int32_t)v);
        cv_text_r(52, 0, &AF_S, b, T_TEXT, T_BG);
        cv_blit(k * SCT_CW + 4u, 130);
        return 1;
    }
    if (i == 12u) {                                     /* the header */
        uint32_t u = usb.config && !usb.suspended, left = 0;
        if (smk_ctl.gest == 1u)
            left = fm1_ms - smk_ctl.t_gest > 300u;
        v = smk_ctl.c.set[SCT_CH] | (uint32_t)(smk_ctl.c.oct + 8) << 4 | smk_ctl.kb << 8 | u << 10 | (uint32_t)smk_ctl.page << 11 |
            left << 12 | (uint32_t)ui.uboot << 13;
        if (!smk_ctl_sig(i, v))
            return 0;
        cv_begin(240, 24, T_BG);
        cv_rect(0, 22, 240, 1, T_LINE);
        if (ui.uboot || left) {
            if (ui.uboot) {
                str_cpy(b, "UPDATE MODE IN ", sizeof b);
                fmt_int(b + str_len(b), ui.uboot);
            } else
                str_cpy(b, "HOLD: JIANT BYTE", sizeof b);
            cv_text_in(0, 3, 240, &AF_S, b, T_ACCENT, T_BG);
        } else {
            str_cpy(b, smk_ctl.page ? "MIDI SETUP" : "MIDI ", sizeof b);
            if (!smk_ctl.page) {
                b[5] = (char)('A' + smk_ctl.kb);
                b[6] = 0;
            }
            cv_text(4, 3, &AF_S, b, T_THEME);
            str_cpy(b, "CH ", sizeof b);
            fmt_int(b + 3, smk_ctl.c.set[SCT_CH] + 1);
            cv_text(98, 3, &AF_S, b, T_TEXT);
            str_cpy(b, smk_ctl.c.oct > 0 ? "OCT +" : "OCT ", sizeof b);
            fmt_int(b + str_len(b), smk_ctl.c.oct);
            cv_text(144, 3, &AF_S, b, smk_ctl.c.oct ? T_ACCENT : T_MID);
            cv_text_r(236, 3, &AF_S, u ? "USB" : "TRS", u ? T_THEME : T_MID, T_BG);
        }
        cv_blit(0, 0);
        return 1;
    }
    if (i == 13u) {                                     /* the keybed, its keys down */
        uint32_t lo = 0, hi = 0, x = 8, n;
        for (k = 0; k < SMK_KEYS; k++)
            if (smk_ctl.c.kn[k]) { if (k < 32u) lo |= 1u << k; else hi |= 1u << (k - 32u); }
        if (!smk_ctl_sig(i, (lo * 31u) ^ hi << 27 ^ hi))
            return 0;
        cv_begin(240, 28, T_BG);
#define SCT_BLACK(n) ((0x54Au >> ((n) % 12u)) & 1u)     /* C# D# F# G# A# */
        for (k = 0; k < SMK_KEYS; k++)                  /* 22 white keys of 10 px, the black ones over them */
            if (!SCT_BLACK(k)) {
                cv_rect((int32_t)x, 0, 9, 27, smk_ctl.c.kn[k] ? T_ACCENT : T_MID);
                x += 10u + (k % 12u == 11u);
            }
        x = 8;
        for (k = 0; k < SMK_KEYS; k++) {
            n = SCT_BLACK(k);
            if (n)
                cv_rect((int32_t)x - 4, 0, 7, 17, smk_ctl.c.kn[k] ? T_ACCENT : T_BG);
            else
                x += 10u + (k % 12u == 11u);
        }
        cv_blit(0, 158);
        return 1;
    }
    if (i == 14u) {                                     /* the pads, as they lie */
        for (v = k = 0; k < 16u; k++)
            v |= (uint32_t)((smk_ctl.c.pn[k] | smk_ctl.pin[k]) != 0u) << k;
        if (!smk_ctl_sig(i, v | (uint32_t)smk_ctl.c.set[SCT_PROW] << 16))
            return 0;
        cv_begin(240, 26, T_BG);
        for (k = 0; k < 16u; k++)
            cv_rrect((int32_t)(k & 7u) * 30 + 2, k < 8u ? 0 : 14, 26, 11, 3,
                     (v >> k) & 1u ? 0xFFFFu : ux_mix(T_BG, T_K(sct_pad_place(&smk_ctl.c, k) / 4u), 55), T_BG);
        cv_blit(0, 190);
        return 1;
    }
    if (i == 15u) {                                     /* the last message out */
        uint32_t l = smk_ctl.last, st = l & 0xF0u, d1 = (l >> 8) & 127u, d2 = (l >> 16) & 127u;
        if (!smk_ctl_sig(i, l))
            return 0;
        b[0] = 0;
        if (st == 0x90u || st == 0x80u || st == 0xA0u) {
            str_cpy(b, st == 0x90u ? "NOTE " : st == 0x80u ? "OFF " : "PRESS ", sizeof b);
            smk_ctl_name(b + str_len(b), d1);
        } else if (st == 0xB0u) {
            str_cpy(b, "CC ", sizeof b);
            fmt_int(b + 3, (int32_t)d1);
        } else if (st == 0xC0u) {
            str_cpy(b, "PROGRAM ", sizeof b);
            d2 = d1 + 1u;
        } else if (st == 0xD0u) {
            str_cpy(b, "PRESSURE ", sizeof b);
            d2 = d1;
        } else if (st == 0xE0u)
            str_cpy(b, "BEND", sizeof b);
        cv_begin(240, 20, T_BG);
        if (l) {
            cv_text(4, 2, &AF_S, b, T_TEXT);
            if (st == 0xE0u)
                fmt_int(b, (int32_t)(d1 | d2 << 7) - 8192);
            else
                fmt_int(b, (int32_t)d2);
            if (st != 0x80u)
                cv_text(112, 2, &AF_S, b, T_THEME);
            str_cpy(b, "CH ", sizeof b);
            fmt_int(b + 3, (int32_t)(l & 15u) + 1);
            cv_text_r(236, 2, &AF_S, b, T_MID, T_BG);
        } else
            cv_text_in(0, 2, 240, &AF_S, "KNOB + FADER BANK 1 SEC: EXIT", T_MID, T_BG);
        cv_blit(0, 220);
        return 1;
    }
    return 0;
}
/* the main loop, instead of the synth's screens: 1 while the mode is on (main.c) */
C2_FN static int smk_ctl_loop(void)
{
    static uint32_t at;
    uint32_t n;
    if (!smk_ctl_on)
        return 0;
    if (smk_ctl.clear) {
        smk_ctl.clear = 0;
        lcd_fill(0, 0, 240, 240, T_BG);
        for (n = 0; n < 24u; n++)
            smk_ctl.drawn[n] = 0;
    }
    smk_ctl_input();
    if (smk_ctl_gesture()) {
        smk_ctl_leave();
        return 0;
    }
    if (fm1_ms != smk_ctl.t_draw) {
        smk_ctl.t_draw = fm1_ms;
        smk_ctl_leds();
        for (n = 0; n < 16u; n++) {
            at = (at + 1u) & 15u;
            if (smk_ctl_draw(at))
                break;
        }
    }
    return 1;
}
/* (v1.9.6, flash) the main loop's way in: the controller's controls and screen are in the second code segment
 * (C2_FN above), run only once bt_hw_seg() said it is this build's (tools/build.py C2_GATES_SMK); a segment not this
 * build's leaves the mode (the synth's screen says FLASH PART MISSING) */
static __attribute__((noinline)) int smk_ctl_run(void)
{
    if (!smk_ctl_on)
        return 0;
    if (!bt_hw_seg()) {
        smk_ctl_leave();
        return 0;
    }
    return smk_ctl_loop();
}
/* the power-on (main.c, after the splash): in it at once; KNOB BANK held swaps what the build starts as */
static void smk_ctl_boot(void)
{
    if ((fm1_in.buttons >> SMK_BTN_FADER_BANK) & 1u) {   /* (V10.9.56) FADER BANK held at power-on: USB-MIDI alone */
        usb_out = 4u;                                  /* (MENU > SYSTEM > USB > MIDI; RAM only, as every setting here) */
        usb_serial_apply();
    }
    if ((FELUCCA_SMK_CTL != 0) != (int)((fm1_in.buttons >> SMK_BTN_KNOB_BANK) & 1u)) {
        smk_ctl.gest = 2;
        smk_ctl_enter();
    }
}
