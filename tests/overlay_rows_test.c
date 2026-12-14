// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Juan Ignacio Antonucci (Juan Jiant)
/* (v1.9.3, the owner: "inherited rectangles, plates and tags over the top line's and the foot's words"; v1.9.4, Juan:
 * "the parameters at the top, the animations a little lower without touching the edge") on every page the knob display
 * covers (ui_poster.c: pz_k), all of them with their picture under the knobs now (HOME, each engine's EDIT 1 and
 * DRUM-W's kit too), nothing but the display's own strip (the top line and the knobs' values over their names, rows
 * 0 .. PZ_PIC - 1: pz_frame's blits) draws in those rows, but a dim background (no channel over 30 %): the picture stays
 * in rows PZ_PIC .. 239, out of the title's and the knobs' rows. The picture (rows PZ_PIC .. 239 of the screen) touches
 * none of the outer 3 px (columns 0 .. 2 and 237 .. 239, rows 237 .. 239), at rest and with KNOB 1 turned (its column
 * grown); at rest its rows holding 4 bright pixels or more are centred on its area's middle within 8 px (ui_poster.c
 * pz_pic). Every engine's EDIT pages, DRUM-W's and its REF KIT's, a WAVE part's sections (HOME FX SEQ GLO ENV LFO SCL
 * ARP SAVE), each at rest and with KNOB 1 turned. Runs from tests/run_byte_tests.sh. */
#include <stdint.h>
static void ov_check(uint32_t x, uint32_t y, uint32_t w, uint32_t h, const uint16_t *p, uint16_t c);
#define UI_FILL_PX_HOOK(x, y, w, h, c) ov_check((x), (y), (w), (h), 0, (uint16_t)(c))
#define UI_BLIT_HOOK(x, y, w, h, p) ov_check((x), (y), (w), (h), (p), 0)
#define UI_GOLDEN_NO_MAIN
#include "ui_golden.c"

static uint32_t ov_bad, ov_pages, ov_seen, ov_band, ov_strip;
static const char *ov_where = "";
static char ov_first[160];
static int ov_dim(uint16_t be)                          /* (a blit's pixel: as the panel takes it, bytes swapped) */
{
    uint16_t c = (uint16_t)((be >> 8) | (be << 8));
    return (c >> 11) * 10u <= 31u * 3u && ((c >> 5) & 63u) * 10u <= 63u * 3u && (c & 31u) * 10u <= 31u * 3u;
}
static void ov_check(uint32_t x, uint32_t y, uint32_t w, uint32_t h, const uint16_t *p, uint16_t c)
{
    uint32_t i, j, n = 0;
    if (!pz_k || ui.menu || ui.layer)
        return;
    if (p && x == 0u && w == 240u && y + h <= PZ_PIC) {  /* (the display's own strip, in its bands) */
        ov_strip++;
        return;
    }
    for (j = 0; j < h && y + j < 240u; j++) {
        if (y + j >= PZ_PIC)
            continue;
        for (i = 0; i < w && x + i < 240u; i++)
            n += !ov_dim(p ? p[j * w + i] : (uint16_t)((c >> 8) | (c << 8)));
    }
    if (n) {
        if (!ov_seen++)
            snprintf(ov_first, sizeof ov_first, "%s: a %s at (%u, %u) %u x %u, %u px bright", ov_where, p ? "blit" : "fill",
                     x, y, w, h, n);
    }
}
static uint32_t ov_placed, ov_edges;
/* the picture as the screen holds it: clear of the outer 3 px; mid: its middle the area's too */
static void ov_place(const char *where, int mid)
{
    int32_t y, x, lo = -1, hi = -1, edge = 0, c2 = (int32_t)PZ_PIC + 239;
    for (y = PZ_PIC; y < 240; y++) {
        int32_t n = 0;
        for (x = 0; x < 240; x++)
            if (!ov_dim(host_screen[y * 240 + x])) {
                n++;
                if (x < 3 || x > 236 || y > 236)
                    edge++;
            }
        if (n >= 4) {
            if (lo < 0) lo = y;
            hi = y;
        }
    }
    ov_edges++;
    if (edge) {
        printf("overlay_rows: %s: the picture at the screen's edge (%d px in its outer 3 px)\n", where, edge);
        ov_bad++;
        return;
    }
    if (!mid)
        return;
    ov_placed++;
    if (lo >= 0 && (lo + hi - c2 > 16 || c2 - (lo + hi) > 16)) {
        printf("overlay_rows: %s: the picture off its area's middle (rows %d .. %d, %d px)\n", where, lo, hi,
               (lo + hi - c2) / 2);
        ov_bad++;
    }
}
static void ov_page(const char *where)
{
    ov_where = where;
    ov_seen = 0;
    frames(300);
    if (pz_k && !ui.menu && !ui.layer && !ui.msg_t)
        ov_place(where, 1);
    turn(EN_K1, 1); frames(48);
    if (pz_k == 2u && !ui.menu && !ui.layer)
        ov_place(where, 0);
    turn(EN_K1, -1); frames(64);
    ov_pages++;
    if (pz_k)
        ov_band++;
    if (ov_seen) {
        printf("overlay_rows: %s\n", ov_first);
        ov_bad++;
    }
}
static void ov_sec(uint32_t sec, const char *pre)
{
    uint8_t v[NAV_MAX];
    uint32_t n = nav_list(sec, v), k;
    const ch_t *c = nav_ch(sec);
    for (k = 0; k < n; k++) {
        const nv_t *e = &c->e[v[k]];
        char nm[96];
        snprintf(nm, sizeof nm, "%s %s %s", pre, str_nth(SEC_NAME, sec), e->nm ? e->nm : e->t ? e->t : "?");
        nav_go(sec, v[k], 1);
        ov_page(nm);
    }
}
int main(void)
{
    uint32_t i, s;
    for (i = 0; i < NELEM(ENGS); i++) {
        base();
        engine(ENGS[i].e, ENGS[i].e1);
        acid();
        ov_sec(SEC_EDIT, ENGS[i].nm);
    }
    base(); engine(ENGI_DRUM, -1); apply_preset(DXK_REF); frames(100); ui.msg_t = 0;
    ov_sec(SEC_EDIT, "drum REF");
    base(); engine(ENGI_HIVE, -1); acid();
    ov_sec(SEC_SCL, "hive");
    base(); engine(ENGI_WAVE, -1); acid();
    for (s = 0; s < SEC_N; s++)
        if (s != SEC_EDIT)
            ov_sec(s, "wave");
    if (ov_bad) {
        printf("overlay_rows: %u of %u pages draw over the top line's or the knobs' rows, or at the edge FAIL\n", ov_bad,
               ov_pages);
        return 1;
    }
    if (ov_band < 150u || ov_placed < 100u || !ov_strip) {   /* (the display seen: the rule did not drift to none) */
        printf("overlay_rows: %u pages under the knob display, %u placed, %u strips: the display lost FAIL\n", ov_band,
               ov_placed, ov_strip);
        return 1;
    }
    printf("overlay_rows: %u pages, at rest and a knob turned: %u under the knob display (nothing but its strip in rows "
           "0 .. %u; %u pictures clear of the outer 3 px, %u in their area's middle) ok\n", ov_pages, ov_band,
           PZ_PIC - 1, ov_edges, ov_placed);
    return 0;
}
