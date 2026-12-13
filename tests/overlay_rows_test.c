// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Juan Ignacio Antonucci (Juan Jiant)
/* (v1.9.3, the owner: "inherited rectangles, plates and tags over the numbers"; JIANT FM V10.9.07's cards and, "more
 * like FM's latest", its header, tabs and foot) on every page the knob display covers (ui_poster.c: pz_k), nothing but
 * the display's own strips draws outside the picture's rows (PZ_PIC .. PZ_FOOT - 1): the header (rows 0 .. PZ_TOP - 1:
 * draw_head's blit, its BPM's rolling columns too), the group tabs (LT_Y, LT_H: draw_tabs), the cards (PZ_CS .. PZ_PIC
 * - 1) and the foot (PZ_FOOT .. 239: the steps, the page's name), each pz_frame's blit; a dim background allowed.
 * And the cards drawn on every such page (their strip sent at least once). Every engine's EDIT pages, DRUM-W's and its
 * REF KIT's, HIVE's SCL, a WAVE part's sections (HOME FX SEQ GLO ENV LFO SCL ARP SAVE), each at rest and with KNOB 1
 * turned. Runs from tests/run_byte_tests.sh. */
#include <stdint.h>
static void ov_check(uint32_t x, uint32_t y, uint32_t w, uint32_t h, const uint16_t *p, uint16_t c);
#define UI_FILL_PX_HOOK(x, y, w, h, c) ov_check((x), (y), (w), (h), 0, (uint16_t)(c))
#define UI_BLIT_HOOK(x, y, w, h, p) ov_check((x), (y), (w), (h), (p), 0)
#define UI_GOLDEN_NO_MAIN
#include "ui_golden.c"

static uint32_t ov_bad, ov_pages, ov_seen, ov_cards;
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
    if (p && x == 0u && w == 240u && y == PZ_CS && y + h == PZ_PIC)
        ov_cards++;
    if (p && y == 0u && h == PZ_TOP)
        return;                                         /* (the header, whole or its BPM's columns) */
    if (p && x == 0u && w == 240u && ((y == LT_Y && h == LT_H) || (y == PZ_CS && y + h == PZ_PIC) ||
                                      (y == PZ_FOOT && y + h == 240u)))
        return;                                         /* (the display's own strips) */
    if (!p && y >= LT_Y && y + h <= LT_Y + LT_H)        /* (draw_tabs' marks: more groups at that side) */
        return;
    for (j = 0; j < h && y + j < 240u; j++) {
        if (y + j >= PZ_PIC && y + j < PZ_FOOT)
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
static void ov_page(const char *where)
{
    ov_where = where;
    ov_seen = 0;
    ov_cards = 0;
    ui.force = 1;
    frames(300);
    turn(EN_K1, 1); frames(48);
    turn(EN_K1, -1); frames(64);
    ov_pages++;
    if (ov_seen) {
        printf("overlay_rows: %s\n", ov_first);
        ov_bad++;
    } else if (!ov_cards && pz_k) {
        printf("overlay_rows: %s: no cards drawn\n", where);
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
        printf("overlay_rows: %u of %u pages draw over the top line's, the tabs', the cards' or the foot's rows FAIL\n",
               ov_bad, ov_pages);
        return 1;
    }
    printf("overlay_rows: %u pages, at rest and a knob turned: the cards drawn, nothing but the knob display in rows 0 .. "
           "%u and %u .. 239 ok\n", ov_pages, PZ_PIC - 1u, PZ_FOOT);
    return 0;
}
