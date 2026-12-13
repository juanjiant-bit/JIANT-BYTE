// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Juan Ignacio Antonucci (Juan Jiant)
/* (v1.9.3, the owner: "inherited rectangles, plates and tags over the top line's and the foot's words"; Juan: JIANT FM
 * Studio's screen, FM V10.9.17's vis_full) on every page the knob display covers (ui_poster.c: pz_k) whose picture lies
 * in the band (pz_fs 0: all but HOME, each engine's EDIT 1 and DRUM-W's kit), nothing but the display's own strips (the
 * top line, rows 0 .. PZ_TOP - 1, and the foot, rows PZ_FOOT .. 239: pz_frame's two blits) draws in those rows, but a
 * dim background (no channel over 30 %): the picture stays in rows PZ_TOP .. PZ_FOOT - 1, out of the title's and the
 * values' and names' rows. The pages drawn whole (pz_fs 1, the words over the picture) are counted, and must be some.
 * (v1.9.3, Juan: "the animations stuck to the top, sticking out at the sides") on a band page at rest its picture (rows
 * PZ_TOP .. PZ_FOOT - 1 of the screen) touches no column under 4 or over 235 and its rows holding 4 bright pixels or
 * more are centred on the band's middle within 8 px (ui_poster.c pz_pic).
 * Every engine's EDIT pages, DRUM-W's and its REF KIT's, a WAVE part's sections (HOME FX SEQ GLO ENV LFO SCL ARP SAVE),
 * each at rest and with KNOB 1 turned (its value large). Runs from tests/run_byte_tests.sh. */
#include <stdint.h>
static void ov_check(uint32_t x, uint32_t y, uint32_t w, uint32_t h, const uint16_t *p, uint16_t c);
#define UI_FILL_PX_HOOK(x, y, w, h, c) ov_check((x), (y), (w), (h), 0, (uint16_t)(c))
#define UI_BLIT_HOOK(x, y, w, h, p) ov_check((x), (y), (w), (h), (p), 0)
#define UI_GOLDEN_NO_MAIN
#include "ui_golden.c"

static uint32_t ov_bad, ov_pages, ov_seen, ov_full, ov_band, ov_isfull;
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
    if (pz_fs) {                                        /* (a being, the whole screen: the words over it) */
        ov_isfull = 1;
        return;
    }
    if (p && x == 0u && w == 240u && ((y == 0u && h == PZ_TOP) || (y == PZ_FOOT && y + h == 240u)))
        return;                                         /* (the display's own strips) */
    for (j = 0; j < h && y + j < 240u; j++) {
        if (y + j >= PZ_TOP && y + j < PZ_FOOT)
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
static uint32_t ov_placed;
/* the band's picture as the screen holds it: its sides clear, its middle the band's */
static void ov_place(const char *where)
{
    int32_t y, x, lo = -1, hi = -1, side = 0;
    for (y = PZ_TOP; y < PZ_FOOT; y++) {
        int32_t n = 0;
        for (x = 0; x < 240; x++)
            if (!ov_dim(host_screen[y * 240 + x])) {
                n++;
                if (x < 4 || x > 235)
                    side++;
            }
        if (n >= 4) {
            if (lo < 0) lo = y;
            hi = y;
        }
    }
    ov_placed++;
    if (side) {
        printf("overlay_rows: %s: the picture at the screen's side (%d px in columns 0 .. 3, 236 .. 239)\n", where, side);
        ov_bad++;
    } else if (lo >= 0 && (lo + hi - (PZ_TOP + PZ_FOOT - 1) > 16 || (PZ_TOP + PZ_FOOT - 1) - (lo + hi) > 16)) {
        printf("overlay_rows: %s: the picture off the band's middle (rows %d .. %d, %d px)\n", where, lo, hi,
               (lo + hi - (int32_t)(PZ_TOP + PZ_FOOT - 1)) / 2);
        ov_bad++;
    }
}
static void ov_page(const char *where)
{
    ov_where = where;
    ov_seen = 0;
    ov_isfull = 0;
    frames(300);
    if (pz_k && !pz_fs && !ui.menu && !ui.layer && !ui.msg_t)
        ov_place(where);
    turn(EN_K1, 1); frames(48);
    turn(EN_K1, -1); frames(64);
    ov_pages++;
    if (ov_isfull)
        ov_full++;
    else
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
        printf("overlay_rows: %u of %u band pages draw over the top line's or the foot's rows FAIL\n", ov_bad, ov_pages);
        return 1;
    }
    if (!ov_full || ov_band < 50u) {                    /* (both kinds seen: the rule did not drift to all or none) */
        printf("overlay_rows: %u pages whole, %u in the band: the vis_full rule lost FAIL\n", ov_full, ov_band);
        return 1;
    }
    printf("overlay_rows: %u pages, at rest and a knob turned: %u in the band (nothing but the knob display in rows 0 .. "
           "%u and %u .. 239; %u pictures clear of the sides and in the band's middle), %u whole under the words ok\n", ov_pages,
           ov_band, PZ_TOP - 1, PZ_FOOT, ov_placed, ov_full);
    return 0;
}
