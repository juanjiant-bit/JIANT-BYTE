/* SPDX-License-Identifier: GPL-3.0-only */
/* The palettes and the real canvas/text renderer (src/gfx.c): the family of eleven in MENU's order (JIANT BYTE: BYTE
 * the eighth; v1.4.3: look F's BLUE and GREEN after it, BLUE the default), each token the
 * stored one (JIANT's as it has been since 0.8.9), INK black, REC red, the knobs' colours and
 * every palette's text contrast, the alpha blend, the ramp cache, the fonts' metrics and the ellipsis.
 * Optional: a palette sheet (PPM). */
#include <stdint.h>
#include <stdio.h>
#include <assert.h>
#include <math.h>
#include <string.h>
#define __attribute__(x)
static void lcd_sync(void) {}
static void lcd_power(uint32_t s) { (void)s; }   /* (MENU > SCREEN OFF: lcd.c) */
static void lcd_wake_now(void) {}
static void lcd_panel(uint32_t m) { (void)m; }   /* (MENU > DISPLAY > PANEL: lcd.c) */
static void lcd_blit(uint32_t x, uint32_t y, uint32_t w, uint32_t h, const uint16_t *p)
{ (void)x; (void)y; (void)w; (void)h; (void)p; }
#include "../firmware/src/gfx.c"

#define SHEET_W 960u
#define SHEET_H (((NPALETTES + 3u) / 4u) * 124u)
static uint16_t sheet[SHEET_W * SHEET_H];
static unsigned channel(uint16_t c, unsigned n)
{ return n == 0 ? c >> 11 : n == 1 ? (c >> 5) & 63 : c & 31; }
static double luminance(uint16_t color)
{
    const double weight[] = {0.2126, 0.7152, 0.0722};
    double result = 0;
    for (unsigned c = 0; c < 3; c++) {
        double v = channel(color, c) / (c == 1 ? 63.0 : 31.0);
        result += weight[c] * (v <= 0.04045 ? v / 12.92 : pow((v + 0.055) / 1.055, 2.4));
    }
    return result;
}
static double contrast(uint16_t fg, uint16_t bg)
{
    double a = luminance(fg), b = luminance(bg);
    return a > b ? (a + 0.05) / (b + 0.05) : (b + 0.05) / (a + 0.05);
}

int main(int argc, char **argv)
{
    /* one glyph 'A': 3 px, alpha 0, 8, 15, as a byte-packed record (gfx.c ag: off 0, adv 48, bx 0, by 0, bw 3, bh 1) */
    static const uint8_t pg[5] = {0, 0, 0x23, 0x60, 0x04};
    static const uint8_t pd[] = {0x08, 0xf0};
    const aafont_t probe = {1, 1, 'A', 'A', 0, 0, pg, 0, pd, 0, 0, 0};
    double worst = 100;
    {   /* MENU > DISPLAY > COLOR: exactly these twelve, in this order; JIANT the first, (v1.4.3) BLUE the default; (v1.7.0)
         * WHITE the light one, last */
        static const char *const FAMILY[] = {"JIANT", "C64", "CONTRAST", "AMIGA", "CGA", "GAMEBOY", "ATARI", "BYTE", "BLUE",
                                             "GREEN", "NAVY", "WHITE"};
        /* JIANT's tokens as they have been since 0.8.9 (five colours and their blends): unchanged */
        static const uint16_t JIANT[12] = {0x0000, 0x0841, 0xf79d, 0xbb9f, 0xfbc0, 0xad54, 0x6b2c, 0x2965, 0x92d9, 0x1864, 0xfa49, 0x1082};
        assert(NPALETTES == 12u && UI_JIANT_INDEX == 0u && UI_BYTE_INDEX == 7u && UI_DEFAULT_INDEX == 8u &&
               sizeof UI_PALETTES / sizeof UI_PALETTES[0] == 12u && sizeof UI_PAL_LOOK == 12u);
        assert(UI_PALETTES[UI_DEFAULT_INDEX].c[0] == 0u);   /* (v1.7.0, the owner) the default's background pure black */
        for (unsigned p = 0; p < NPALETTES; p++)       /* (v1.4.3) each its look tokens: the census ramp F's two only */
            assert(UI_PAL_LOOK[p] == (p == 8u ? 1u : p == 9u ? 2u : p == 10u ? 3u : p == 11u ? 4u : 0u));
        for (unsigned p = 0; p < NPALETTES; p++) assert(!strcmp(UI_PALETTES[p].name, FAMILY[p]));
        assert(!memcmp(UI_PALETTES[UI_JIANT_INDEX].c, JIANT, sizeof JIANT));
        assert(&ux.raise - &ux.bg == 11 && &ux.grid - &ux.bg == 14);   /* (palette_set copies the stored twelve) */
    }
    for (unsigned sk = 0; sk < 1; sk++) {             /* the stored tokens as they are (V10.7.23: COLORS, the one skin) */
        for (unsigned p = 0; p < NPALETTES; p++) {
            const uint16_t *c = UI_PALETTES[p].c;
            palette_set(p);
            assert(T_BG == c[0] && T_SURF == c[1] && T_TEXT == c[2] && T_THEME == c[3] && T_ACCENT == c[4] &&
                   T_MID == c[5] && T_DIM == c[6] && T_LINE == c[7] && T_SEL == c[8] && T_TINT == c[9] && T_REC == c[10] &&
                   T_RAISE == c[11] && T_INK == (p == 11u ? 0xFFFFu : 0u) && T_K(0) == UI_KNOBS[p][0] && T_K(3) == UI_KNOBS[p][3]);
        }
    }
    for (unsigned p = 0; p < NPALETTES; p++) {
        uint16_t *tok = &ux.bg;
        palette_set(p);
        /* text and the things read on the screen; the generator checks the same (tools/gen_ui_palettes.py) */
        struct { uint16_t fg, bg; double min; } c[] = {
            {T_TEXT, T_BG, 12.0}, {T_TEXT, T_SURF, 9.0}, {T_MID, T_BG, 5.0}, {T_MID, T_SURF, 4.0},
            {T_THEME, T_BG, 4.5}, {T_THEME, T_SURF, 4.5}, {T_ACCENT, T_BG, 4.5}, {T_ACCENT, T_SURF, 4.5},
            {T_INK, T_SEL, 4.5}, {T_INK, T_THEME, 4.5}, {T_DIM, T_BG, 2.2}, {T_LINE, T_BG, 1.25}, {T_REC, T_BG, 3.0},
            {T_INK, T_KEY, 4.5}, {T_KEY, T_BG, 3.0}, {T_KEY, T_SURF, 2.5}, {T_INK, T_DIM, 1.8}, {T_INK, T_ACCENT, 4.5},
            {T_TEXT, T_RAISE, 7.0}, {T_INK, T_REC, 4.5}, {T_SEL, T_BG, 1.8},
            /* the knobs' colours (each palette its own four) on what a card's value is drawn on */
            {T_K(0), T_BG, 4.5}, {T_K(1), T_BG, 4.5}, {T_K(2), T_BG, 4.5}, {T_K(3), T_BG, 4.5},
            {T_K(0), T_SURF, 4.5}, {T_K(1), T_SURF, 4.5}, {T_K(2), T_SURF, 4.5}, {T_K(3), T_SURF, 4.5},
            {T_K(0), T_RAISE, 4.5}, {T_K(1), T_RAISE, 4.5}, {T_K(2), T_RAISE, 4.5}, {T_K(3), T_RAISE, 4.5}};
        double min = 100;
        for (unsigned i = 0; i < sizeof c / sizeof c[0]; i++) {
            double r = contrast(c[i].fg, c[i].bg);
            if (r < c[i].min) printf("%s: pairing %u contrast %.2f < %.2f\n", UI_PALETTES[p].name, i, r, c[i].min);
            assert(r >= c[i].min);
            if (r / c[i].min < min) min = r / c[i].min;
        }
        if (min < worst) worst = min;
        printf("%-7s text %.1f:1, labels %.1f:1, values %.1f:1, selection %.1f:1\n", UI_PALETTES[p].name,
               contrast(T_TEXT, T_BG), contrast(T_MID, T_BG), contrast(T_THEME, T_BG), contrast(T_INK, T_SEL));
        assert(p == 11u ? contrast(T_BG, 0) > 15.0 : contrast(T_BG, 0) < 1.4);   /* every palette dark (one coverage curve;
                                                                * C64's blue the lightest, 1.35) but (v1.7.0) WHITE */
        for (unsigned i = 0; i < 4; i++) {                     /* the four knobs apart from each other, and (JIANT's and
                                                                * CONTRAST's) from the ACCENT, the active thing (the retro
                                                                * palettes, 30c00c06: the ACCENT one of their four) */
            for (unsigned j = i + 1; j < 4; j++) assert(T_K(i) != T_K(j));
            assert(T_K(i) != T_ACCENT || (p != UI_JIANT_INDEX && strcmp(UI_PALETTES[p].name, "CONTRAST")));
        }
        {   /* JIANT's as they were (the 0.6 colours); GAMEBOY greys and the orange */
            static const uint16_t J[4] = {0x8b7f, 0xfe87, 0x5bbf, 0xfa49};
            if (p == UI_JIANT_INDEX) assert(!memcmp(UI_KNOBS[p], J, sizeof J));
        }
        /* the blend: transparent, solid and an edge between the two, on two backgrounds */
        for (unsigned b = 0; b < 2; b++) {
            uint16_t under = b ? T_SEL : T_BG, ink = b ? T_INK : T_THEME;
            cv_begin(3, 1, under);
            cv_text_on(0, 0, &probe, "A", ink, under);
            assert(swap16(cv_px[0]) == under && swap16(cv_px[2]) == ink);
            for (unsigned k = 0; k < 3; k++) {
                unsigned a = channel(under, k), z = channel(ink, k), m = channel(swap16(cv_px[1]), k);
                assert(m >= (a < z ? a : z) && m <= (a > z ? a : z));   /* no halo */
            }
        }
        assert(text_w(&AF_S, UI_PALETTES[p].name) <= 60);     /* the COLOR row's value */
        CV_BANDS(240, 124, T_BG) {                           /* (the canvas is 240 x 76 since devcpu3: the sheet in bands) */
            cv_text(4, 2, &AF_M, UI_PALETTES[p].name, T_TEXT);
            for (unsigned k = 0; k < 5; k++) cv_rect(150 + k * 16, 4, 12, 12, tok[k]);
            cv_text(4, 26, &AF_S, "LABEL", T_MID);
            cv_text(70, 22, &AF_M, "VALUE 127", T_THEME);
            cv_text(170, 22, &AF_M, "HOT", T_ACCENT);
            cv_text(4, 46, &AF_S, "INACTIVE", T_DIM);
            cv_rect(80, 44, 150, 17, T_SEL);
            cv_text_on(86, 45, &AF_S, "SELECTED ROW", T_INK, T_SEL);
            cv_rect(4, 66, 232, 1, T_LINE);
            cv_rect(4, 72, 120, 3, T_LINE);
            cv_rect(4, 72, 70, 3, T_SEL);
            cv_rect(74, 70, 1, 7, T_THEME);
            cv_text(136, 66, &AF_S, "REC", T_REC);
            cv_text(4, 82, &AF_L, "124", T_THEME);
            cv_text(80, 92, &AF_S, "Mixed case text", T_TEXT);
            cv_key_hint(80, 108, KC_OCTUP, "LOAD", 1, T_BG);          /* keycaps: available, unavailable */
            cv_key_hint(150, 108, KC_OCTDN, "BACK", 0, T_BG);
            for (unsigned y = 0; y < cv_bh; y++)
                for (unsigned x = 0; x < 240; x++) {
                    uint16_t v = swap16(cv_px[y * 240 + x]);
                    sheet[(p / 4 * 124 + (unsigned)cv_by + y) * 960 + p % 4 * 240 + x] = v;
                }
        }
    }
    /* the ramp cache follows the palette (a stale ramp would blend toward the old background) */
    palette_set(1);
    cv_begin(3, 1, T_BG); cv_text(0, 0, &probe, "A", T_THEME);
    uint16_t green = swap16(cv_px[1]);
    palette_set(3);
    cv_begin(3, 1, T_BG); cv_text(0, 0, &probe, "A", T_THEME);
    assert(swap16(cv_px[1]) != green);
    /* fonts: (v1.4.3, JIANT EAR's round fat faces) S Chakra Petch 12 px (JIANT 0.5), M Inter Black 14 px, L 20 px;
     * tabular digits; the ellipsis; L has capitals only */
    assert(AF_S.h == 16 && AF_S.asc == 12 && AF_M.h == 18 && AF_M.asc == 14 && AF_L.h == 25 && AF_L.asc == 20);
    assert(text_w(&AF_M, "0000") == text_w(&AF_M, "1111") && text_w(&AF_S, "1.25") == text_w(&AF_S, "8.75"));
    assert(glyph(&AF_S, (uint8_t)ELLIPSIS) != glyph(&AF_S, '?') && glyph(&AF_M, (uint8_t)ELLIPSIS) != glyph(&AF_M, '?'));
    assert(text_w(&AF_L, "abc") == text_w(&AF_L, "ABC"));
    {
        char b[32];
        assert(!text_fit(b, sizeof b, "KICK", &AF_S, 60) && !strcmp(b, "KICK"));
        assert(text_fit(b, sizeof b, "A VERY LONG PRESET NAME", &AF_S, 60) && text_w(&AF_S, b) <= 60);
        assert(b[strlen(b) - 1] == ELLIPSIS && b[strlen(b) - 2] != ' ');
        assert(text_fit(b, sizeof b, "WWWWWWWW", &AF_M, 1) && b[0] == ELLIPSIS && !b[1]);
    }
    if (argc > 1) {
        FILE *f = fopen(argv[1], "wb"); assert(f);
        fprintf(f, "P6\n%u %u\n255\n", (unsigned)SHEET_W, (unsigned)SHEET_H);
        for (unsigned i = 0; i < SHEET_W * SHEET_H; i++) {
            fputc(channel(sheet[i], 0) * 255 / 31, f);
            fputc(channel(sheet[i], 1) * 255 / 63, f);
            fputc(channel(sheet[i], 2) * 255 / 31, f);
        }
        fclose(f);
    }
    printf("Palettes: the family of twelve, stored tokens, contrast (worst margin x%.2f), blending, ramp cache, font metrics and ellipsis passed.\n", worst);
    return 0;
}
