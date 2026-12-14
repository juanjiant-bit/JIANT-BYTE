// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Juan Ignacio Antonucci (Juan Jiant)
/* (v1.9.0 round 5, the owner: "some pop-up screens flicker while you move through parameters") frame by frame, the
 * knobs and SELECT stepped across the pages (WAVE and MATH's EDIT, LFO, HOME FX SEQ SAVE GLO ENV SCL ARP), every
 * frame checked twice:
 *   drawn twice: a pixel the frame writes, then writes again another colour (a fill under a later draw, a strip
 *     blanked first): the LCD shows the first for the rest of the frame, a blink;
 *   one frame only: a pixel that changes for one frame and is back the next (rest / poster in turns, an overlay
 *     gone for a frame).
 * It found the poster's timer a ms ahead on an even ms (ui_input.c pz_ms = fm1_ms | 1: the turn's own frame at
 * rest, the next the poster, each step) and draw_frame blanking a lens page's tab row before draw_tabs drew it.
 * ANIM OFF: the pictures still. Runs from tests/run_byte_tests.sh. */
#include <stdint.h>
static void fl_px(uint32_t i, uint16_t v);
#define UI_FILL_PX_HOOK(x, y, w, h, c) do { uint32_t fl_i_, fl_j_; \
    for (fl_j_ = 0; fl_j_ < (h) && (y) + fl_j_ < 240u; fl_j_++) for (fl_i_ = 0; fl_i_ < (w) && (x) + fl_i_ < 240u; fl_i_++) \
        fl_px(((y) + fl_j_) * 240u + (x) + fl_i_, (uint16_t)(((c) >> 8) | ((c) << 8))); } while (0)
#define UI_BLIT_HOOK(x, y, w, h, p) do { uint32_t fl_i_, fl_j_; \
    for (fl_j_ = 0; fl_j_ < (h) && (y) + fl_j_ < 240u; fl_j_++) for (fl_i_ = 0; fl_i_ < (w) && (x) + fl_i_ < 240u; fl_i_++) \
        fl_px(((y) + fl_j_) * 240u + (x) + fl_i_, (p)[fl_j_ * (w) + fl_i_]); } while (0)
#define UI_GOLDEN_NO_MAIN
#include "ui_golden.c"

static uint16_t fl_last[240 * 240], s0[240 * 240], s1[240 * 240];
static uint8_t fl_n[240 * 240];
static uint32_t fl_tr, nf, bad;
static const char *ev = "", *where = "";
static void fl_px(uint32_t i, uint16_t v)
{
    if (fl_n[i] && fl_last[i] != v)                    /* written again this frame, another colour */
        fl_tr++;
    if (fl_n[i] < 255u) fl_n[i]++;
    fl_last[i] = v;
}
static void fl_frame(void)
{
    uint32_t i, rv = 0;
    memset(fl_n, 0, sizeof fl_n);
    fl_tr = 0;
    frame();
    for (i = 0; i < 240u * 240u; i++)                  /* s0 two frames ago, s1 the last, host_screen now */
        rv += s1[i] != s0[i] && host_screen[i] == s0[i];
    if (nf > 2u && (fl_tr > 40u || rv > 40u)) {        /* (a few pixels: a value's own digits) */
        printf("flicker: %s, frame %u after %s: %u px drawn twice, %u px for one frame (poster %u)\n", where, nf, ev,
               fl_tr, rv, pz_k);
        bad++;
    }
    memcpy(s0, s1, sizeof s0);
    memcpy(s1, host_screen, sizeof s1);
    nf++;
}
static void fl_turn(uint32_t role, int32_t s, const char *e)
{
    host_enc[panel.enc[role]] += s * panel.dir[role];
    ev = e;
    fl_frame();
    host_ticks += 200000u;
}
static void fl_settle(uint32_t n) { uint32_t k; ev = "nothing"; for (k = 0; k < n; k++) fl_frame(); }
int main(void)
{
    static const uint32_t SECS[] = {SEC_HOME, SEC_FX, SEC_SEQ, SEC_SAVE, SEC_GLO, SEC_ENV, SEC_SCL, SEC_ARP};
    static const char *const SN[] = {"HOME", "FX", "SEQ", "SAVE", "GLO", "ENV", "SCL", "ARP"};
    uint32_t e, k, q;
    for (e = 0; e < 2u; e++) {
        base();
        ui_prefs |= PREF_ANIM_OFF;
        engine(e ? ENGI_LOFI : ENGI_WAVE, -1);
        acid();
        where = e ? "MATH EDIT" : "WAVE EDIT";
        nf = 0;
        nav_go(SEC_EDIT, 0, 1);
        fl_settle(30);
        for (k = 0; k < 12u; k++) { fl_turn(EN_K1, 1, "KNOB 1"); fl_frame(); fl_frame(); }
        fl_settle(220);                                 /* (the poster over) */
        for (k = 0; k < 10u; k++) { fl_turn(EN_SELECT, 1, "SELECT"); fl_frame(); fl_frame(); fl_frame(); }
        for (k = 0; k < 4u; k++) { fl_turn(EN_K2, 1, "KNOB 2"); fl_frame(); fl_turn(EN_K2, 1, "KNOB 2"); fl_frame();
                                   fl_turn(EN_SELECT, 1, "SELECT"); fl_frame(); fl_frame(); }
        where = "LFO";
        nav_go(SEC_LFO, 0, 1);
        fl_settle(20);
        for (k = 0; k < 6u; k++) { fl_turn(EN_K1, 1, "KNOB 1"); fl_frame(); }
        for (k = 0; k < 4u; k++) { fl_turn(EN_SELECT, 1, "SELECT"); fl_frame(); fl_frame(); }
        for (q = 0; q < NELEM(SECS); q++) {
            where = SN[q];
            nav_go(SECS[q], 0, 1);
            fl_settle(20);
            for (k = 0; k < 4u; k++) { fl_turn(EN_K1, 1, "KNOB 1"); fl_frame(); fl_frame(); }
            for (k = 0; k < 6u; k++) { fl_turn(EN_SELECT, 1, "SELECT"); fl_frame(); fl_frame(); fl_frame(); }
            for (k = 0; k < 4u; k++) { fl_turn(EN_K2, -1, "KNOB 2"); fl_frame(); }
        }
    }
    {                                                   /* (v1.9.4) DRUM-W's PLAY (REFORMA): its knobs turned, its pads
                                                         * struck (ANIM OFF: its picture still) */
        uint8_t v[NAV_MAX];
        uint32_t n, j;
        int32_t o[2u * CTL];
        base();
        ui_prefs |= PREF_ANIM_OFF;
        engine(ENGI_DRUM, -1);
        n = nav_list(SEC_EDIT, v);
        for (j = 0; j < n; j++)
            if (nav_ch(SEC_EDIT)->e[v[j]].nm && !strcmp(nav_ch(SEC_EDIT)->e[v[j]].nm, "PLAY")) nav_go(SEC_EDIT, v[j], 1);
        where = "DRUM-W PLAY";
        nf = 0;
        fl_settle(20);
        for (k = 0; k < 8u; k++) {
            trk_note_on(TSEL, 36u + k * 2u, 120);
            for (j = 0; j < 4u; j++) mix_block(o, CTL);
            ev = "a pad struck";
            fl_frame(); fl_frame();
            fl_turn(k & 1u ? EN_K2 : EN_K1, 1, "KNOB 1 / 2"); fl_frame(); fl_frame();
        }
        fl_settle(220);
    }
    if (bad) {
        printf("flicker: %u frames with a flicker FAIL\n", bad);
        return 1;
    }
    printf("flicker: WAVE and MATH, every section, knobs and SELECT stepped frame by frame, DRUM-W's PLAY struck: no frame "
           "drawn twice, none for one frame only ok\n");
    return 0;
}
