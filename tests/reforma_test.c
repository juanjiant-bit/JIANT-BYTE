// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Juan Ignacio Antonucci (Juan Jiant)
/* (v1.9.4, Juan's pick: CONSTELACION "REFORMA", ui_rf.c) DRUM-W's PLAY drawn by the firmware's own code on the host
 * (tests/ui_test.c's stubs), its pads struck as the keys strike them (trk_note_on, the audio's blocks between the
 * frames: the hits drum_kit's own ages), on the factory kit and on the REF KIT:
 *   each pad struck alone: seen by the picture (its clock from 0, its velocity), its cloud reformed (the picture with
 *     the hit against the same tick without it: many pixels apart), nothing of it in the knob display's rows (0 ..
 *     85) nor in the screen's outer 3 px, the picture not moved (its place on its area, ui_poster.c pz_off, the same);
 *   a hat's shape its velocity in hex (7F and 4C apart), a drum's its voice's (its PITCH moved: another wave);
 *   4 s later every pad idle and the picture the same as never struck, pixel for pixel; ANIM OFF still.
 *   reforma_test DIR [n]: also DIR/fNNN.ppm, a beat played on the factory kit (n frames, 16 ms each; tools: the GIF)
 * Runs from tests/run_byte_tests.sh. */
#include <stdint.h>
#define UI_GOLDEN_NO_MAIN
#include "ui_golden.c"

static uint32_t rf_bad;
static uint16_t rf_a[240 * 240], rf_b[240 * 240];
static void rf_fail(const char *what) { printf("reforma: %s FAIL\n", what); rf_bad++; }
static void rf_snap(uint16_t *to)                       /* the frame drawn whole (as ui_golden's capture) */
{
    uint32_t i;
    for (i = 0; i < 240u * 240u; i++) host_screen[i] = 0;
    dc_stale = 1;
    ui.force = 1;
    ui_draw();
    memcpy(to, host_screen, sizeof rf_a);
}
static uint32_t rf_note(uint32_t lane)                  /* a note striking pad lane on the selected part */
{
    uint32_t n;
    for (n = 24; n < 100u; n++)
        if (drum_note_lane(TSEL, n) == lane) return n;
    return 36;
}
static void rf_blocks(uint32_t n) { int32_t o[2u * CTL]; while (n--) mix_block(o, CTL); }
static void rf_frame(void) { rf_blocks(11); frame(); }   /* (16 ms: 11 blocks of 64 samples) */
static void rf_hit(uint32_t lane, uint32_t vel)
{
    trk_note_on(TSEL, rf_note(lane), vel);
    rf_blocks(2);
}
static uint32_t rf_diff(uint32_t y0, uint32_t y1)       /* pixels apart in rows y0 .. y1 - 1 */
{
    uint32_t i, n = 0;
    for (i = y0 * 240u; i < y1 * 240u; i++) n += rf_a[i] != rf_b[i];
    return n;
}
static uint32_t rf_edge(const uint16_t *s)              /* bright pixels in the outer 3 px of the picture's rows */
{
    uint32_t x, y, n = 0;
    for (y = PZ_PIC; y < 240u; y++)
        for (x = 0; x < 240u; x++)
            if ((x < 3u || x > 236u || y > 236u)) {
                uint16_t c = swap16(s[y * 240u + x]);
                n += (c >> 11) * 10u > 31u * 3u || ((c >> 5) & 63u) * 10u > 63u * 3u || (c & 31u) * 10u > 31u * 3u;
            }
    return n;
}
static void rf_play_page(void)
{
    uint8_t v[NAV_MAX];
    uint32_t n = nav_list(SEC_EDIT, v), k;
    const ch_t *c = nav_ch(SEC_EDIT);
    for (k = 0; k < n; k++) {
        const nv_t *e = &c->e[v[k]];
        const char *nm = e->nm ? e->nm : e->t ? e->t : "";
        if (!strcmp(nm, "PLAY")) { nav_go(SEC_EDIT, v[k], 1); frames(300); return; }
    }
    rf_fail("DRUM-W's PLAY page not found");
}
static void rf_kit(const char *kit)
{
    static const uint8_t VEL[8] = {127, 110, 100, 127, 76, 90, 120, 127};
    uint32_t k, i, hits = 0, moved = 0;
    int32_t off;
    char w[96];
    memset(dw_t, 0, sizeof dw_t);                       /* (a kit of its own: the last one's hits forgotten) */
    rf_play_page();
    if (cur_page()->graph != GR_DXSND || cur_page()->title[0] != 'P' || !pz_k) { rf_fail("not on PLAY under the knobs"); return; }
    for (k = 0; k < 8u; k++)
        if (rf_el(k) != 255u) { snprintf(w, sizeof w, "%s: pad %u not idle before its hit", kit, k); rf_fail(w); }
    for (i = 0; i < 20u; i++) rf_frame();
    off = pz_off;
    for (k = 0; k < 8u; k++) {
        uint8_t t0;
        uint32_t d, e;
        rf_hit(k, VEL[k]);
        for (i = 0; i < (k == 3u ? 5u : 10u); i++) rf_frame();   /* (into its shape: a closed hat's is short) */
        if (rf_el(k) > 20u || dw_t[k] != VEL[k]) {
            snprintf(w, sizeof w, "%s: pad %u's hit not seen (%u ticks, velocity %u)", kit, k, rf_el(k), dw_t[k]); rf_fail(w); continue;
        }
        hits++;
        rf_snap(rf_a);
        moved += pz_off != off;
        t0 = dw_t[k]; dw_t[k] = 0;                      /* the same tick, never struck */
        rf_snap(rf_b);
        dw_t[k] = t0;
        d = rf_diff(PZ_PIC, 240); e = rf_diff(0, PZ_PIC);
        if (d < 60u || e) { snprintf(w, sizeof w, "%s: pad %u's cloud not reformed (%u px apart; %u in the knobs' rows)", kit, k, d, e); rf_fail(w); }
        if (rf_edge(rf_a)) { snprintf(w, sizeof w, "%s: pad %u's shape at the screen's edge", kit, k); rf_fail(w); }
        printf("reforma: %s pad %s struck (%u): %u px of its shape\n", kit, DX_LANE_ABBR[k], VEL[k], d);
        for (i = 0; i < 60u; i++) rf_frame();
        if (pz_off != off) printf("reforma: %s pad %u: the picture moved %d\n", kit, k, pz_off - off), moved++;
    }
    if (moved) { snprintf(w, sizeof w, "%s: the picture moved on its area (%u)", kit, moved); rf_fail(w); }
    for (i = 0; i < 260u; i++) rf_frame();             /* (4 s on) */
    for (k = 0; k < 8u; k++)
        if (rf_el(k) != 255u) { snprintf(w, sizeof w, "%s: pad %u not idle 4 s on", kit, k); rf_fail(w); }
    rf_snap(rf_a);
    memset(dw_t, 0, sizeof dw_t);
    rf_snap(rf_b);
    if (rf_diff(0, 240)) { snprintf(w, sizeof w, "%s: idle not as never struck (%u px)", kit, rf_diff(0, 240)); rf_fail(w); }
    if (hits == 8u) printf("reforma: %s: 8 pads struck, reformed, back to idle ok\n", kit);
}
static void rf_hex(void)                                /* a hat's shape: its velocity's two figures */
{
    uint32_t i, d;
    rf_hit(4, 127); for (i = 0; i < 12u; i++) rf_frame();
    rf_snap(rf_a);
    dw_t[4] = 0x4C;
    rf_snap(rf_b);
    d = rf_diff(PZ_PIC, 240);
    if (d < 20u) rf_fail("OH: 7F and 4C alike");
    else printf("reforma: OH 7F against 4C: %u px apart ok\n", d);
}
static void rf_voice(void)                              /* a drum's shape: its voice's own (PITCH moved) */
{
    uint32_t i, d;
    uint8_t p = dx_kit[0].a[DXP_PITCH];
    for (i = 0; i < 300u; i++) rf_frame();
    rf_hit(0, 127); for (i = 0; i < 14u; i++) rf_frame();
    rf_snap(rf_a);
    dx_kit[0].a[DXP_PITCH] = (uint8_t)(p < 64u ? p + 60u : p - 60u);
    rf_snap(rf_b);
    dx_kit[0].a[DXP_PITCH] = p;
    d = rf_diff(PZ_PIC, 240);
    if (d < 20u) rf_fail("BD: its PITCH not in its wave");
    else printf("reforma: BD's wave its PITCH's: %u px apart ok\n", d);
}
static void rf_still(void)                              /* ANIM OFF: struck or not, the picture stands */
{
    uint32_t i;
    ui_prefs |= PREF_ANIM_OFF;
    for (i = 0; i < 4u; i++) rf_frame();
    rf_snap(rf_a);
    rf_hit(1, 127); for (i = 0; i < 6u; i++) rf_frame();
    rf_snap(rf_b);
    ui_prefs &= ~PREF_ANIM_OFF;
    if (rf_diff(0, 240)) rf_fail("ANIM OFF: the picture moved");
    else printf("reforma: ANIM OFF still ok\n");
}
static void rf_movie(const char *dir, uint32_t nf)      /* a beat on the factory kit: kick, snare, hats, a fill */
{
    uint32_t f, i;
    char p[600];
    for (f = 0; f < nf; f++) {
        uint32_t s = f % 250u, st = s * 16u / 125u;   /* (120 BPM: a 16th each 125 ms, 2 bars over 4 s) */
        if (s * 16u % 125u < 16u) {
            if (st % 4u == 0u) rf_hit(st % 8u == 0u ? 0 : 1, st % 8u == 0u ? 127 : 112);
            if (st % 2u == 0u) rf_hit(3, st % 4u == 0u ? 127 : 76);
            if (st == 0u) rf_hit(4, 127);
            if (st == 6u || st == 22u) rf_hit(7, 100);
            if (st == 26u) rf_hit(5, 120);
            if (st == 27u) rf_hit(2, 110);
            if (st == 29u) rf_hit(6, 118);
        }
        song.tick = s * 11u;                            /* (the beat's pulse: the transport's blocks) */
        rf_frame();
        snprintf(p, sizeof p, "%s/f%03u.ppm", dir, f);
        {
            FILE *o = fopen(p, "wb");
            if (!o) { perror(p); exit(2); }
            fprintf(o, "P6\n240 240\n255\n");
            for (i = 0; i < 240u * 240u; i++) {
                uint16_t c = swap16(host_screen[i]);
                uint8_t b[3] = {(uint8_t)((c >> 11) * 255u / 31u), (uint8_t)(((c >> 5) & 63u) * 255u / 63u), (uint8_t)((c & 31u) * 255u / 31u)};
                fwrite(b, 1, 3, o);
            }
            fclose(o);
        }
    }
}
int main(int argc, char **argv)
{
    base(); engine(ENGI_DRUM, -1);
    if (argc > 1) {
        rf_play_page();
        track_defaults_steps(TSEL);
        song.playing = 1;
        rf_movie(argv[1], argc > 2 ? (uint32_t)atoi(argv[2]) : 250u);
        return 0;
    }
    rf_kit("factory");
    rf_hex();
    rf_voice();
    rf_still();
    base(); engine(ENGI_DRUM, -1); apply_preset(DXK_REF); frames(100); ui.msg_t = 0;
    rf_kit("REF KIT");
    if (rf_bad) {
        printf("reforma: %u checks failed FAIL\n", rf_bad);
        return 1;
    }
    printf("reforma: DRUM-W's PLAY, every pad struck on both kits: its cloud reformed in its area, the picture in place, "
           "back to idle as never struck, ANIM OFF still ok\n");
    return 0;
}
