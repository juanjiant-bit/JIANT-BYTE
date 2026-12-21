/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Juan Ignacio Antonucci (Juan Jiant) */
/* Host test of the SMK-37's MIDI controller (firmware/src/smk_ctl.c, smk_ctl.h: docs/SMK37.md "MIDI controller"), its
 * two sides driven as the firmware drives them, on a stand-in of the HAL's state (hal/smk_input.h itself: smk_keys_test,
 * smk_map_test), its screens by the real drawing code (tests/ui_render.c's):
 *   - every one of the 37 keys a note of its own, at its velocity, let go at the pitch and on the channel it started
 *     with whatever changes meanwhile (octave, channel); a re-strike off then on; the synth gets none of them;
 *   - the pads, both layouts, their pressure; the knobs ABS and REL in three banks, the faders in two, never sent by
 *     themselves; every CC of the map used once; the buttons, PLAY / REC with MMC (whole, together) and START / STOP;
 *   - the wheels and the pedal, the old channel's let go; PANIC; the host's CCs shown, never echoed;
 *   - leaving: every note-on sent has had its note-off, the keys still down silent until let go
 *   smk_ctl_test [DIR]   DIR: the screens as PPM */
#define UI_RENDER_MAIN ui_render_main
#include "ui_render.c"
#include <stdlib.h>
#ifndef FM1_BTN_OCT_DOWN
enum { FM1_BTN_OCT_DOWN = 4, FM1_BTN_OCT_UP = 5 };
#endif
enum { SMK_BTN_KNOB_BANK = 0, SMK_BTN_FADER_BANK = 1, SMK_BTN_LEFT = 2, SMK_BTN_RIGHT = 3 };
#define FM1_OCT_BOTH (1u << FM1_BTN_OCT_DOWN | 1u << FM1_BTN_OCT_UP)
#define SMK_NLED 19u
#define SMK_NPAD 16u
#define SMK_PAD_LIT 72u
#define SMK_PAD_MID 14u
#define SMK_PED_ON 256
#define FELUCCA_SMK_TRS 0
#undef MQ
#define MQ 64u
/* the HAL's state */
static struct {
    uint32_t buttons, pressed, released, frames;
    int32_t enc[8];
    uint8_t note_vel[27], fader[4], pad_press[16];
    uint16_t wheel[2], pedal;
} t_in;
#define fm1_in t_in
#undef fm1_led
static uint8_t t_led[SMK_NLED];
#define fm1_led t_led
static uint32_t t_edges(uint32_t *r) { uint32_t p = t_in.pressed; if (r) *r = t_in.released; t_in.pressed = t_in.released = 0; return p; }
static int32_t t_enc(uint32_t e) { int32_t s = t_in.enc[e]; t_in.enc[e] = 0; return s; }
#define fm1_input_edges t_edges
#define fm1_input_note_edges() 0u
#define fm1_enc_take t_enc
static uint32_t t_eq[64], t_er, t_ew, t_pq[64], t_pr, t_pw;
static int32_t smk_extkey_take(void) { return t_er == t_ew ? -1 : (int32_t)t_eq[t_er++ % 64u]; }
static int32_t smk_pad_take(void) { return t_pr == t_pw ? -1 : (int32_t)t_pq[t_pr++ % 64u]; }
static const int8_t SMK_PK_NONE[16];
static const int8_t *smk_pad_key;
static uint32_t t_padc[16];
static void padled_flush(void) {}
static void smk_pad_rgb(uint32_t hw, uint32_t c, uint32_t l) { t_padc[hw] = c | l << 16; }
/* the rest of the firmware */
#include "../firmware/src/smk_map.h"
static struct { uint64_t sus; uint16_t out; uint8_t cal, mod, ped, sel, mo; int16_t bend; uint16_t ped0; smk_wheels_t w; } smk_kb;
static struct { uint8_t fctx; } smk;
static uint32_t n_outer, n_sus;
static void smk_outer(uint32_t k, uint32_t v) { (void)k; (void)v; n_outer++; }
static void smk_sus_end(uint32_t k) { (void)k; n_sus++; }
static uint8_t t_vel;
#undef VEL_SET
#define VEL_SET t_vel
static uint8_t t_boot, t_panic, t_trans, smk_ctl_on;
#define kb_boot_hold t_boot
#define panic_all t_panic
#define transport_req t_trans
static uint32_t t_mow, t_mor;
#define mo_w t_mow
#define mo_r t_mor
static uint32_t ev[4096], nev;
static void t_out(uint32_t p, uint32_t due) { (void)due; ev[nev++ % 4096u] = p; }
#define midi_out_event_at t_out
#include "../firmware/src/smk_ctl.c"

static int fails;
static void ck(int ok, const char *w) { printf("smk ctl: %-110s %s\n", w, ok ? "ok" : "FAIL"); fails += !ok; }
static uint32_t keys27;
/* every note-on's note-off, by channel and pitch, over all that was sent */
static int8_t kbal[16][128];
static uint32_t at;
static void tally(void)
{
    for (; at < nev; at++) {
        uint32_t p = ev[at % 4096u], s = p >> 8 & 0xF0u, c = p >> 8 & 15u, n = p >> 16 & 127u;
        if (s == 0x90u && p >> 24) kbal[c][n]++;
        else if (s == 0x80u) kbal[c][n]--;
    }
}
static int balanced(void)
{
    int i, j, ok = 1;
    tally();
    for (i = 0; i < 16; i++) for (j = 0; j < 128; j++) ok &= !kbal[i][j];
    return ok;
}
static void block(void) { t_in.frames++; smk_ctl_block(keys27, 0); if (nev > 3000u) { tally(); } }
static void run(uint32_t n) { while (n--) { fm1_ms++; smk_ctl_loop(); block(); } }
static void key(uint32_t id, uint32_t v)
{
    if (id - 5u < 27u) { if (v) { t_in.note_vel[id - 5u] = (uint8_t)v; keys27 |= 1u << (id - 5u); } else keys27 &= ~(1u << (id - 5u)); }
    else t_eq[t_ew++ % 64u] = id << 8 | v;
}
static void pad(uint32_t p, uint32_t v) { t_pq[t_pw++ % 64u] = p << 8 | v; }
static void btn(uint32_t b, int on) { if (on) { t_in.buttons |= 1u << b; t_in.pressed |= 1u << b; } else { t_in.buttons &= ~(1u << b); t_in.released |= 1u << b; } }
static void tap(uint32_t b) { btn(b, 1); run(3); btn(b, 0); run(3); }
#define LASTEV ev[(nev - 1u) % 4096u]
#define PK(st, a, b) ((st) >> 4 | (st) << 8 | (uint32_t)(a) << 16 | (uint32_t)(b) << 24)
static void shot(const char *dir, const char *nm) { char p[500]; if (!dir) return; run(700); snprintf(p, sizeof p, "%s", dir); write_ppm(p, "SMK", nm); }

int main(int argc, char **argv)
{
    const char *dir = argc > 1 ? argv[1] : 0;
    uint32_t i, k, n, ok, seen[128] = {0};
    rep = stdout; cur_name = "smk ctl";                /* (ui_render.c's layout lint: a text out of its card) */
    state(); pal(0);
    usb.config = 1;
    t_in.wheel[0] = 535; t_in.wheel[1] = 629; t_in.pedal = 985; t_in.frames = 200;
    for (i = 0; i < 4; i++) t_in.fader[i] = (uint8_t)(20 + i * 30);
    ck(smk_ctl_block(0x5u, 0) == 0x5u && !nev, "off: the keys go to the synth, nothing sent");
    keys27 = 0;
    t_in.buttons = 3u; fm1_ms = 100;
    for (i = k = 0; i < 1500u; i++) { fm1_ms++; if (smk_ctl_gesture()) { k++; n = i; } }
    ck(k == 1u && n > 950u && n < 1050u, "KNOB BANK + FADER BANK held: once, at 1 s");
    smk_ctl_enter();
    ck(t_panic == 1u && t_trans == 2u && smk_ctl_on, "in: the song stopped, every voice let go");
    run(300);
    ck(smk_ctl_on && !nev && n_outer == 10u && n_sus == 37u, "still held: stays; the faders and the wheels send nothing by themselves");
    t_in.buttons = 0; t_in.pressed = t_in.released = 0;
    shot(dir, "midi_rest");

    for (i = 0, ok = 1; i < 37u; i++) {
        n = nev; key(i, 20u + i); run(2);
        ok &= nev == n + 1u && LASTEV == PK(0x90u, 48u + i, 20u + i);
        ok &= smk_ctl_block(keys27, 0) == 0u;
    }
    ck(ok, "the 37 keys: C3 .. C6 (48..84), each at its velocity, on channel 1; the synth gets none");
    tap(FM1_BTN_OCT_UP); tap(FM1_BTN_OCT_UP);
    smk_ctl.c.set[SCT_CH] = 4;
    for (i = 0, ok = 1; i < 37u; i++) { n = nev; key(i, 0); run(2); ok &= nev == n + 1u && LASTEV == PK(0x80u, 48u + i, 0u); }
    ck(ok && balanced(), "let go after the octave and the channel changed: the note and channel each started with");
    key(0, 100); key(36, 90); run(2);
    ck(LASTEV == PK(0x94u, 108u, 90u) , "OCT +2, CH 5: the top key 108");
    key(36, 0); key(36, 80); run(2);
    ck(ev[(nev - 2u) % 4096u] == PK(0x84u, 108u, 0u) && LASTEV == PK(0x94u, 108u, 80u), "struck again: off, then on");
    key(0, 0); key(36, 0); run(2);
    btn(FM1_BTN_OCT_DOWN, 1); btn(FM1_BTN_OCT_UP, 1); run(2); btn(FM1_BTN_OCT_DOWN, 0); btn(FM1_BTN_OCT_UP, 0); run(2);
    ck(smk_ctl.c.oct == 0, "OCTAVE - and + together: octave 0");
    for (i = 0; i < 9u; i++) tap(FM1_BTN_OCT_DOWN);
    key(0, 1); run(2);
    ck(smk_ctl.c.oct == -4 && LASTEV == PK(0x94u, 0u, 1u), "the octave stops at -4 (note 0)");
    key(0, 0); smk_ctl.c.oct = 0; smk_ctl.c.set[SCT_CH] = 0; run(2);

    for (i = 0, ok = 1; i < 16u; i++) { pad(i, 100); run(1); ok &= LASTEV == PK(0x99u, 36u + i, 100u); pad(i, 0); run(1); ok &= LASTEV == PK(0x89u, 36u + i, 0u); }
    smk_ctl.c.set[SCT_PROW] = 1;
    for (i = 0; i < 16u; i++) { pad(i, 1); run(1); ok &= LASTEV == PK(0x99u, 36u + (i ^ 8u), 1u); pad(i, 0); run(1); }
    smk_ctl.c.set[SCT_PROW] = 0;
    ck(ok, "the 16 pads: 36..51 on channel 10, from the top row or from the bottom one");
    n = nev; pad(3, 90); t_in.pad_press[3] = 80; run(20);
    ok = nev == n + 1u;
    smk_ctl.c.set[SCT_PRESS] = SCT_PR_POLY; run(20); ok &= LASTEV == PK(0xA9u, 39u, 80u);
    pad(3, 0); t_in.pad_press[3] = 0; run(20);
    ok &= ev[(nev - 2u) % 4096u] == PK(0xA9u, 39u, 0u) && LASTEV == PK(0x89u, 39u, 0u);
    smk_ctl.c.set[SCT_PRESS] = 0;
    ck(ok, "their pressure: OFF nothing, POLY the pad's, back to 0 before its note ends");

    for (k = 0, ok = 1; k < SCT_KB; k++) {
        for (i = 0; i < 8u; i++) {
            fm1_ms += 200; t_in.enc[i] = 1; run(2);
            ok &= LASTEV == PK(0xB0u, sct_knob_cc(k, i), 1u);
            seen[sct_knob_cc(k, i)]++;
        }
        tap(SMK_BTN_KNOB_BANK);
    }
    ck(ok && smk_ctl.kb == 0u, "K1..K8 in KNOB BANK A B C: a CC each, 0..127 kept a bank");
    n = nev; fm1_ms += 200; t_in.enc[0] = -5; run(2); ok = nev == n + 1u && LASTEV == PK(0xB0u, 20u, 0u);
    n = nev; fm1_ms += 200; t_in.enc[0] = -5; run(2); ok &= nev == n;
    for (i = 0; i < 40u; i++) { t_in.enc[0] = 4; run(3); }
    ok &= LASTEV == PK(0xB0u, 20u, 127u);
    ck(ok, "ABS: stops at 0 and 127, nothing sent there");
    smk_ctl.c.set[SCT_KMODE] = SCT_REL;
    t_in.enc[2] = 1; run(2); ok = LASTEV == PK(0xB0u, 22u, 1u); t_in.enc[2] = -2; run(2); ok &= LASTEV == PK(0xB0u, 22u, 126u);
    smk_ctl.c.set[SCT_KMODE] = SCT_ABS;
    ck(ok, "REL: +1 is 1, -2 is 126 (two's complement)");
    for (k = 0, ok = 1; k < SCT_FB; k++) {
        for (i = 0; i < 4u; i++) {
            t_in.fader[i] = (uint8_t)(t_in.fader[i] + 7u); run(2);
            ok &= LASTEV == PK(0xB0u, SCT_FADER[k][i], t_in.fader[i]);
            seen[SCT_FADER[k][i]]++;
        }
        n = nev; tap(SMK_BTN_FADER_BANK); ok &= nev == n;
    }
    ck(ok && smk_ctl.fb == 0u, "F1..F4 in FADER BANK A B: as moved; a bank change sends nothing");
    for (i = 6, ok = 1; i < 18u; i++) {
        if (!SCT_BTN[i]) continue;
        smk_ctl.c.set[SCT_TRANS] = SCT_TR_CC;
        n = nev; btn(i, 1); run(2); ok &= nev == n + 1u && LASTEV == PK(0xB0u, SCT_BTN[i], 127u);
        btn(i, 0); run(2); ok &= nev == n + 2u && LASTEV == PK(0xB0u, SCT_BTN[i], 0u);
        seen[SCT_BTN[i]]++;
    }
    ck(ok, "the eight buttons, PLAY and REC: a CC, 127 pressed and 0 let go");
    for (i = 0, ok = 1; i < 128u; i++) ok &= seen[i] <= 1u && (!seen[i] || (i != 1u && i != 7u && i != 10u && i != 64u && i < 120u));
    ck(ok, "no CC used twice; none of modulation, volume, pan, sustain or the channel modes");
    smk_ctl.play = smk_ctl.rec = 0;
    smk_ctl.c.set[SCT_TRANS] = SCT_TR_MMC;
    n = nev; btn(16, 1); run(2);
    ok = nev == n + 3u && ev[(n + 1u) % 4096u] == 0x7F7FF004u && ev[(n + 2u) % 4096u] == 0xF7020607u;
    btn(16, 0); run(2); n = nev; btn(16, 1); run(2); ok &= ev[(n + 2u) % 4096u] == 0xF7010607u; btn(16, 0); run(2);
    ck(ok, "PLAY with MMC: F0 7F 7F 06 02 F7 whole after its CC, then STOP (01)");
    n = nev; btn(17, 1); run(2); ok = ev[(n + 2u) % 4096u] == 0xF7060607u; btn(17, 0); run(2);
    n = nev; btn(17, 1); run(2); ok &= ev[(n + 2u) % 4096u] == 0xF7070607u; btn(17, 0); run(2);
    smk_ctl.c.set[SCT_TRANS] = SCT_TR_START; btn(16, 1); run(2); ok &= LASTEV == 0xFA0Fu; btn(16, 0); run(2);
    btn(16, 1); run(2); ok &= LASTEV == 0xFC0Fu; btn(16, 0); run(2);
    smk_ctl.c.set[SCT_TRANS] = SCT_TR_MMC;
    ck(ok, "REC: MMC record on / off; START / STOP: FA, FC");
    tap(SMK_BTN_RIGHT); ok = LASTEV == PK(0xC0u, 1u, 0u); tap(SMK_BTN_LEFT); tap(SMK_BTN_LEFT); ok &= LASTEV == PK(0xC0u, 0u, 0u);
    ck(ok, "< >: PROGRAM CHANGE, never below 1");

    t_in.wheel[0] = 640; run(300); ok = (LASTEV & 0xFFFFu) == (0xE0u << 8 | 14u) && LASTEV >> 16 == (127u << 8 | 127u);
    t_in.wheel[1] = 474; run(300); ok &= LASTEV == PK(0xB0u, 1u, 127u);
    t_in.pedal = 100; run(2); ok &= LASTEV == PK(0xB0u, 64u, 127u);
    ck(ok, "PITCH up full, MOD full, the pedal");
    n = nev; smk_ctl.c.set[SCT_CH] = 1; run(1);
    ok = ev[n % 4096u] == PK(0xE0u, 0u, 64u) && ev[(n + 1u) % 4096u] == PK(0xB0u, 1u, 0u) && ev[(n + 2u) % 4096u] == PK(0xB0u, 64u, 0u) && nev == n + 6u;
    ck(ok, "the channel changed: the old one's bend, MOD and pedal let go, then sent on the new one");
    t_in.wheel[0] = 535; t_in.wheel[1] = 629; t_in.pedal = 985; smk_ctl.c.set[SCT_CH] = 0; run(300);

    n = nev; smk_ctl_in(0xB0u, 0, 21, 99); smk_ctl_in(0xB0u, 0, 29, 55); smk_ctl_in(0x90u, 9, 40, 100); run(3);
    ok = nev == n && smk_ctl.val[0][1] == 99u && smk_ctl.fv[0][1] == 55u && smk_ctl.pin[4] == 100u && t_padc[4] >> 16 == SMK_PAD_LIT;
    fm1_ms += 200; t_in.enc[1] = 1; run(2); ok &= LASTEV == PK(0xB0u, 21u, 100u);
    smk_ctl_in(0x80u, 9, 40, 0); run(2); ok &= !smk_ctl.pin[4];
    ck(ok, "the host's CC shown and gone on from, its note lights the pad; nothing echoed");
    t_mow = 60; n = nev; fm1_ms += 200; t_in.enc[1] = 1; key(12, 70); run(3); ok = nev == n + 1u && LASTEV == PK(0x90u, 60u, 70u);
    t_mow = 0; run(2); ok &= nev == n + 2u;
    ck(ok, "a host slow to read: the notes first, the knobs wait");
    key(12, 0); run(2);

    key(7, 90); key(16, 70); key(19, 100); key(0, 60); pad(0, 99); pad(9, 99); run(2);
    for (i = 0; i < 8u; i++) smk_ctl.val[0][i] = (uint8_t)(12 + i * 15);
    smk_ctl.kt[2] = fm1_ms + 600; { uint32_t v = smk_ctl.val[0][2]; fm1_ms += 200; t_in.enc[2] = 1; run(1); (void)v; }
    if (dir) { run(60); write_ppm(dir, "SMK", "midi_play"); }
    tap(11); run(2);
    ck(balanced() && LASTEV == PK(0xB9u, 123u, 0u), "BT, PANIC: every note let go, pedal up and ALL NOTES OFF on both channels");
    key(7, 0); key(16, 0); key(19, 0); key(0, 0); pad(0, 0); pad(9, 0); run(2);

    n = nev; tap(10);
    for (i = 0; i < 8u; i++) t_in.enc[i] = 100;
    fm1_ms += 200; run(2);
    for (i = 0, ok = nev == n; i < 8u; i++) ok &= smk_ctl.c.set[i] == SCT_MAX[i];
    ok &= ((t_vel ^ 2u) & 3u) == 3u;
    for (i = 0; i < 8u; i++) t_in.enc[i] = -200;
    fm1_ms += 200; run(2);
    for (i = 0; i < 8u; i++) ok &= smk_ctl.c.set[i] == 0u;
    ck(ok, "GLOBE, the setup page: K1..K8 its eight settings, stopping at their ends, nothing sent");
    for (i = 0; i < 8u; i++) smk_ctl.c.set[i] = SCT_DEF[i];
    shot(dir, "midi_setup");
    tap(10);

    srand(37);
    for (i = 0; i < 60000u; i++) {
        uint32_t r = (uint32_t)rand();
        switch (r % 9u) {
        case 0: case 1: k = r / 9u % 37u; key(k, r & 1024u ? 1u + r / 512u % 127u : 0u); break;
        case 2: pad(r / 9u % 16u, r & 1024u ? 1u + r / 512u % 127u : 0u); break;
        case 3: t_in.enc[r / 9u % 8u] += (int32_t)(r / 512u % 9u) - 4; break;
        case 4: k = r / 9u % 18u; if (k > 1u) tap(k); break;
        case 5: t_in.pad_press[r / 9u % 16u] = (uint8_t)(r / 512u % 128u); break;
        case 6: t_in.fader[r / 9u % 4u] = (uint8_t)(r / 512u % 128u); break;
        default: break;
        }
        run(1);
    }
    key(20, 100); run(2);
    ev[0] = 0; tally();
    t_in.buttons = 3u; run(1100); 
    ck(!smk_ctl_on && balanced(), "60000 random moves, then out by the same gesture with keys down: every note-on had its note-off");
    keys27 = 1u << 15; 
    ck(!(smk_ctl_block(keys27, 0) & keys27), "out: a key still down stays silent in the synth ..");
    smk_ctl_block(0, 0);
    ck(smk_ctl_block(keys27, 0) == keys27 && smk_ctl_block(keys27 | 4u, 0) == (keys27 | 4u), ".. until let go; then the synth's again");
    ck(!nspill && !nfind, "the screens: every text inside its card (ui_render.c's lint)");
    printf(fails ? "smk ctl test: %d FAILED\n" : "smk ctl test passed\n", fails);
    return fails != 0;
}
