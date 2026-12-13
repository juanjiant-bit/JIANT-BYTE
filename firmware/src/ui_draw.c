/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
 * Portions Copyright (C) 2026 Juan Ignacio Antonucci (Juan Jiant) */
/* Felucca UI drawing: the header, the four knob cards, the footer (steps + engine / preset / page)
 * and the frame; the panel between the cards and the footer is ui_graph.c. The layout:
 * (V10.7.23) the knobs' cards outlined in their value's colour on BG, no box; panels on BG,
 * rounded corners, no rules, colours from the theme tokens only (gfx.c T_*). Type: S (12 px) labels,
 * M (15 px) values and the header, L (28 px) big numerals. (JIANT 0.6.56: S Chakra Petch, M IBM Plex Mono, L Michroma 18 px;
 * the JIANT palette's boxes square with HUD corners, gfx.c cv_rrect). A card value too wide for M is set in S;
 * free text (names, messages) is ellipsised at its size. */
static void draw_menu(void);
static int name_on(void);                              /* NAME (ui_name.c) */
static uint64_t lock_held(void);                       /* parameter locks: the steps held on STEP (ui_input.c) */
static void name_draw(void);
static void fill_around(const int16_t (*r)[4], uint32_t n);   /* (0.9.0) BG round a screen's strips */

/* --------------------------------------------------------- drawing --- */
#define COL_W CARD_W                                  /* a card: 57 x 44 at x 3 + 59 c, y 28 */
#define COL_H CARD_H

static int32_t batt_level(void)                         /* thresholds 531 / 561 / 591 on ADC ch3 */
{
    return song.batt_raw >= 591 ? 3 : song.batt_raw >= 561 ? 2 : song.batt_raw >= 531 ? 1 : 0;
}
/* A USB host powers us; there is no separate charger status line.
 * 4 means external power (a steady bolt inside the battery), otherwise its level. */
static int32_t batt_shown(void)
{
    if (usb.config && !usb.suspended)
        return 4;
    return batt_level();
}

#define HEAD_MID 11                                    /* (0.8.5) the header's middle row: its ink centred on it (the
                                                        * rule at 22) */
/* REC: filled, the selected track armed; outlined, another track armed. (0.8.5, the mock-up's skin) a dot, 9 px, its
 * ink centred on the header's row 11 in a 16 px cell at x (x + 3 .. x + 11) */
static void draw_rec_mark(int32_t x, uint16_t bg)
{
    if (!song.rec)
        return;
    int ring = !((song.rec >> song.sel) & 1u);
    cv_rrect(x + 3, HEAD_MID - 4, 9, 9, 4, T_REC, bg);
    if (ring)
        cv_rrect(x + 5, HEAD_MID - 2, 5, 5, 2, bg, T_REC);
}

/* (JIANT 0.5) the load: how much of the audio's time the sound takes now (audio.c song.cpu_q8, averaged).
 * (as JIANT FM V10.8.45, the owner: "the little purple bar a small number, clearer") its per cent, 0 .. 99, in THEME
 * left of the battery where the five bars were; the number shown follows the load once it is 3 away (no flicker) */
static uint32_t head_load(void)
{
    static uint8_t shown;
    uint32_t p = (song.cpu_q8 * 100u) >> 8;
    if (p > 99u) p = 99u;
    if (p > shown + 2u || p + 2u < shown || !p) shown = (uint8_t)p;
    return shown;
}
#define HEAD_LOAD_X 200                                /* the load's number: 200 .. 218 */
static void draw_load(int32_t x)
{
    char b[12];
    fmt_int(b, (int32_t)head_load());
#if UI_LEGIBLE
    if (pz_k)                                          /* (v1.9.3, the cards' pages: JIANT FM's, X) */
        cv_text_r(x + 19, HEAD_MID - AF_X_CAP_H / 2 - AF_X_CAP_Y, &AF_X, b, T_THEME, T_BG);
    else
        cv_text_r(x + 19, HEAD_MID - AF_B_CAP_H / 2 - AF_B_CAP_Y, &AF_B, b, T_THEME, T_BG);
#else
    cv_text_r(x + 19, HEAD_MID - AF_X_CAP_H / 2 - AF_X_CAP_Y, &AF_X, b, T_THEME, T_BG);
#endif
}
static void draw_battery(int32_t bx)
{
    int32_t lvl = batt_shown();
    uint16_t c = lvl == 4 ? T_THEME : lvl == 1 ? T_ACCENT : T_MID;
    cv_frame(bx, HEAD_MID - 4, 13, 9, c);
    if (lvl)
        cv_rect(bx + 2, HEAD_MID - 2, lvl >= 3 ? 9 : lvl * 3, 5, c);
}

/* ---------------------------------------------------- rolling digits --- */
/* A number that changes rolls its changed digits like a slot machine; only the drawing: the value, the gauge,
 * the hot colour and the sound change at once. Up: the old digit leaves upward and the new one comes from below;
 * down: the reverse. ROLL_FRAMES UI frames (ui.frame, ~135 ms) on an integer ease-out (ROLL_EASE: cubic, over
 * half-way in a quarter of the time, no overshoot); the ones digit first, each place one frame later, all ending
 * together on a frame equal to the static render. Clipped to the value strip, which alone is redrawn while it
 * rolls (a card: rows ROLL_Y.., the header: the BPM's columns). Characters other than digits never roll.
 * A change during a roll retargets it: it restarts from the value it was going to. Shown at once (no roll):
 * a change within ROLL_SNAP frames of the last one (a fast turn reads better as plain numbers), another
 * shape (length, sign, a non-digit, a name or an enum, a value set in S), another label or unit, a track /
 * engine / palette change (ui.roll[].sig), ui.force (a page change), a card's first draw; MENU > ANIM OFF (#46). */
#define ROLL_FRAMES 9u
#define ROLL_SNAP 3u                                    /* frames (~45 ms) */
#define ROLL_BPM 4u                                     /* ui.roll[]: the four cards, then the header BPM */
#define ROLL_Y (lz_on() ? 14 : 18)                      /* a card's value strip: rows 18..34, its figures (21..31) in the middle, */
#define ROLL_H 17                                       /* the label (MONO's chip: to row 17) above it, the gauge (39) below;
                                                         * (0.8.5) a lens page's card (38 tall): rows 14..30, the figures
                                                         * 17..27, the gauge at 33) */
#define CARD_VY (ROLL_Y - 1)                            /* the value's line (M) */
#define CARD_XY 2                                       /* (0.8.5) a lens card's label (AF_X): its line, capitals rows 3..11 */
#define CARD_BG T_BG                                    /* (V10.7.23, the owner) a card: no fill, on the background, its shape a
                                                         * line in its value's colour (card_line) */
/* (V10.7.23) a card's shape outlined lw px in c, its inside BG. (v1.4.3, look F) a census box: square, 1 px (lw 2: the
 * knob just turned, a second inside it); r is the old corners' and unused */
static void card_line(int32_t x, int32_t y, int32_t w, int32_t h, int32_t r, uint16_t c, int32_t lw)
{
    (void)r;
    frame_draw(x, y, w, h, c, FRF_HOT | FRF_FILL);
    if (lw > 1)
        cv_frame(x + 1, y + 1, w - 2, h - 2, c);
}
static const uint8_t ROLL_EASE[17] = {0, 45, 84, 118, 147, 172, 193, 210, 223, 234, 242, 247, 251, 253, 254, 255, 255};

static int roll_digit(char c) { return c >= '0' && c <= '9'; }
/* +1 / -1: b rolls in from a (same length, digits where a has digits, the rest equal and one of + - .),
 * the sign of b - a; 0: b is shown at once */
static int roll_dir(const char *a, const char *b)
{
    uint32_t i;
    int d = 0, neg = 0;
    for (i = 0; a[i] || b[i]; i++) {
        if (i + 1u >= sizeof ui.roll[0].from || roll_digit(a[i]) != roll_digit(b[i]))
            return 0;
        if (!roll_digit(a[i]) && (a[i] != b[i] || (a[i] != '-' && a[i] != '+' && a[i] != '.')))
            return 0;
        neg |= a[i] == '-';
        if (!d && a[i] != b[i])
            d = b[i] > a[i] ? 1 : -1;
    }
    return neg ? -d : d;
}
/* field k now shows b instead of a: roll (a retarget mid-roll), or snap */
static void roll_note(uint32_t k, const char *a, const char *b, int snap)
{
    uint32_t el = (uint8_t)(ui.frame - ui.roll[k].t0);
    int d = roll_dir(a, b);
    ui.roll[k].t0 = (uint8_t)ui.frame;
    ui.roll[k].from[0] = 0;
    if (snap || !d || el < ROLL_SNAP || ANIM_SNAP())
        return;
    str_cpy(ui.roll[k].from, a, sizeof ui.roll[k].from);
    ui.roll[k].dir = (int8_t)d;
}
/* s (M) at x, y with field k's roll: each character at its pen in s (the digits are tabular and never kerned,
 * so the old value has the same pens); a rolling digit has moved o of the strip's h rows (ROLL_EASE, one frame
 * later per place from the right), clipped to the strip. The roll's last frame clears it: the static text. */
static int32_t roll_text(uint32_t k, int32_t x, int32_t y, const char *s, uint16_t fg, const aafont_t *f)   /* (f: M, the
                                                         * header's BPM too; V, a card's number) */
{
    uint32_t e = (uint8_t)(ui.frame - ui.roll[k].t0) + 1u, i, p = 0;
    const char *a = ui.roll[k].from;
    int32_t cy = k < ROLL_BPM ? ROLL_Y : 0, h = k < ROLL_BPM ? ROLL_H : HEAD_RULE_Y;   /* (above the header's rule) */
    uint16_t bg = k < ROLL_BPM ? CARD_BG : T_BG;
    char t[8], ch[2] = {0, 0};
    if (e >= ROLL_FRAMES)
        ui.roll[k].from[0] = 0;
    if (!a[0])
        return cv_text_on(x, y, f, s, fg, bg);
    str_cpy(t, s, sizeof t);
    for (i = 0; s[i]; i++)
        p += (uint32_t)roll_digit(s[i]);
    cv_cy0 = (int16_t)(cy + cv_oy);                     /* the strip (the static characters lie inside it) */
    cv_cy1 = (int16_t)(cy + cv_oy + h);
    cv_scroll = 1;                                      /* (the lint: rolling digits are cut on purpose) */
    for (i = 0; s[i]; i++) {
        int32_t px, ny = y;
        t[i] = 0;
        px = x + text_w(f, t);                          /* (its pen: no digit kerns) */
        t[i] = s[i];
        p -= (uint32_t)roll_digit(s[i]);
        if (s[i] != a[i]) {                             /* p: the places right of it */
            int32_t o = 0, dir = ui.roll[k].dir;
            if (e > p)                                  /* (e < ROLL_FRAMES: the LUT index stays in 1..16) */
                o = (int32_t)((ROLL_EASE[((e - p) * 32u / (ROLL_FRAMES - p) + 1u) >> 1] * (uint32_t)h + 128u) >> 8);
            ch[0] = a[i];
            cv_text_on(px, y - dir * o, f, ch, fg, bg);
            ny = y + dir * (h - o);
        }
        ch[0] = s[i];
        cv_text_on(px, ny, f, ch, fg, bg);
    }
    cv_cy0 = 0;
    cv_cy1 = (int16_t)cv_h;
    cv_scroll = 0;
    return x + text_w(f, s);
}

/* the header (y 0..24). (0.8.5) The approved mock-up's skin: one quiet line over a LINE rule at row 22,
 *   left    (0.8.9, the skins' mock-up: the 0.6 colours) the selected track's number in an ACCENT box (4..16), the play
 *           state (x 22: stopped a MID square, playing a THEME triangle, counting in the accent) and the BPM large, in M
 *           (THEME; the knob turning it: the accent) from x 35, then BPM LOCK's lock and the REC mark (a dot: filled the
 *           selected track armed, a ring another)
 *   centre  what the page is of, centred on x 120 (MID): "T1 . ANALOG ACID" (the track, its engine and sound), on the
 *           project's pages (SAVE, TOOLS, GLOBAL; V10.7.32: not HOME's song pages) "P1 NAME" (the project), on FX "T1"
 *           (the accent)
 *   right   the octave ("OCT +2"), or the song row while a song plays (the disc and its number), ending at 196; the load
 *           (five bars 200..218) and the battery (222..234)
 * A message or a layer's label replaces the centre and the octave, centred on x 120, up to 158 px; while the BPM is
 * being changed (a SELECT turn: bpm_t) or in the GLO layer the BPM stays and the message goes right of it (over the
 * right slot). Every element's ink centred on row 11 (HEAD_MID; ui_test.c test_head_centres): S's capitals rows 7..15 */
#define HEAD_SY (HEAD_MID - AF_S_CAP_H / 2 - AF_S_CAP_Y)
#define HEAD_XY (HEAD_MID - AF_X_CAP_H / 2 - AF_X_CAP_Y)   /* (0.8.5) the centre's words in AF_X: capitals rows 8..14 */
#define HEAD_MY CAP_IN(M, H_HEAD)                      /* (the menu's and the calibration's own headers: M) */
#define HEAD_BMY (HEAD_MID - AF_M_CAP_H / 2 - AF_M_CAP_Y)   /* (0.8.9) the BPM in M: capitals rows 6..16 */
#define HEAD_TK_X 4                                    /* (0.8.9) the track's box: 4 .. 16, rows 5 .. 17 */
#define HEAD_TR_X 22                                   /* the play state's ink: 22 .. 29 */
#define HEAD_BPM_X 35                                  /* the BPM's pen */
#define HEAD_BAT_X 222                                 /* the battery's outline: 222 .. 234 */
#define HEAD_GRP_R 196                                 /* the octave / song row ends here */
#define HEAD_MSG_W 158                                 /* a message centred on x 120: 41..199 */
#define HEAD_GAP 5                                     /* ink to ink: the BPM -> the lock -> the REC mark */
/* the BPM's pen and ink (b), the play state's ink (mx0 .. mx1), the BPM's rolling strip (sx0 .. sx1): placed by as many
 * 0s as the BPM has digits (tabular figures), so nothing moves while the tempo changes */
typedef struct { int32_t bx, b[4], mx0, mx1, sx0, sx1; } head_geo_t;
static void head_geo(head_geo_t *g, const char *bpm)
{
    char z[8] = "0000000";
    z[str_len(bpm) < 7u ? str_len(bpm) : 7u] = 0;
    g->bx = HEAD_BPM_X;
    text_ink(&AF_M, z, g->b);
    g->mx0 = HEAD_TR_X;
    g->mx1 = HEAD_TR_X + 8;
    g->sx0 = g->mx1 + 1;
    g->sx1 = g->bx + g->b[2] + 2;
}
static void head_transport(void)
{
    int32_t r;
    uint16_t c = seq_counting() ? T_ACCENT : song.playing ? T_THEME : T_MID;
    if (!song.playing && !seq_counting()) {
        cv_rect(HEAD_TR_X, HEAD_MID - 4, 8, 9, c);
        return;
    }
    for (r = 0; r < 11; r++)                            /* (0.8.9) a triangle, 8 x 11, pointing right */
        cv_rect(HEAD_TR_X, HEAD_MID - 5 + r, 1 + (5 - (r < 5 ? 5 - r : r - 5)) * 7 / 5, 1, c);
}
static void sound_name(const track_t *t, char *b);
/* the centre's words (b holds 40) and their colour */
/* (BYTE, the owner: "each track its own colour, the thermal palette's: 1 yellow 2 orange 3 red 4 magenta 5 violet 6 blue";
 * the top bar: TRACK N / its engine, upper case, in its colour) */
static uint8_t head_trk;                               /* (the title a track's: its bar) */
#if UI_LEGIBLE
static char head_full[20] __attribute__((section(".pool"), aligned(4)));   /* (v1.8.1) the header's name where it is cut, else "" */
#endif
static uint16_t head_title(char *b)
{
    head_trk = 0;
    const page_t *pg = cur_page();
    int glob = ui.home || ly_drawn() || song_pg(ui.page) || pg->graph == GR_SLOTS || pg->graph == GR_TOOLS ||
               pg->fam == FAM_GLO || pg->fam == FAM_TRK || pg->fam == FAM_SAVE;   /* (as JIANT FM V10.8.10: the track's bar on its pages only;
                                                         * HOME, the layers, GLO, SAVE, the song's: the project) */   /* (V10.7.32:
                                                         * the song's pages HOME's, its header) */
    if (ui.menu) {                                      /* (0.8.5) the menu: "MENU . DISPLAY", "ABOUT / CREDITS" */
        str_cpy(b, ui.menu == 2 ? "ABOUT / CREDITS" : "MENU \xB7 ", 40);
        if ((ui.menu | 2u) == 3u)
            str_cat(b, MTAB_NAME[MI_TAB[ui.menu_sel % MI_COUNT]], 16);
        return T_TEXT;
    }
    b[0] = 'T';
    b[1] = (char)('1' + song.sel % NTRK);
    b[2] = 0;
    if (glob) {
        char nm[16];
        b[0] = 'P';
        fmt_int(b + 1, (int32_t)song_cur + 1);
        if (graph_project_used(0) && graph_project_name(0)[0])   /* (0.8.5) the project's name: its section A's (as the */
            str_cpy(nm, graph_project_name(0), sizeof nm);        /* library's), else the slot's last loaded / saved */
        else
            project_cur_name(nm);
        str_cat(b, " ", 2);
        str_cat(b, nm[0] ? nm : "NO NAME", 16);
        return T_TEXT;
    }
    str_cpy(b, "TRACK ", 40);                          /* (BYTE) TRACK N / ENGINE, on every track page (FX, SEQ, EDIT ..) */
    b[6] = (char)('1' + song.sel % NTRK); b[7] = 0;
    str_cpy(b + 7, " / ", 4);
    str_cpy(b + 10, trk_engp(TSEL)->name, 12);
    head_trk = 1;
    return TRK_COL[song.sel % NTRK];
}
/* a message / a layer's label at x, or centred on x 120 (x < 0), at most maxw px with its
 * icon (ui.c MSG_NOFILE: the accent's) */
static void head_msg(int32_t x, int32_t maxw)
{
    const char *m = ui.msg_t ? ui.msg : layer_head();
    int icon = m[0] == MSG_NOFILE[0];
    int32_t iw = icon ? text_w(&AF_X, "!") + KH_GAP : 0;
    /* (0.8.9) a message or a layer's name ("[GLO] SET", "[FX] LATCH") in plain words, AF_X as the header's centre
     * (was S with a keycap, Felucca's): a message TEXT, a layer THEME */
    if (x < 0)
        x = 120 - HALF_UP(iw + (text_w(&AF_X, m + icon) < maxw - iw ? text_w(&AF_X, m + icon) : maxw - iw));
    if (icon) {                                       /* (0.8.5: no icons; "!" in the accent) */
        GFX_HOOK_ALIGN(0, 0, 0, HEAD_RULE_Y, AL_V, "header text on its middle");
        x = cv_text(x, HEAD_XY, &AF_X, "!", T_ACCENT) + KH_GAP;
    }
    GFX_HOOK_ALIGN(0, 0, 0, HEAD_RULE_Y, AL_V, "header text on its middle");
    cv_free_text(x, HEAD_XY, &AF_X, m + icon, ui.msg_t ? T_TEXT : T_THEME, T_BG, maxw - iw);
}
/* the octave, or the song row while a song plays, its right end at HEAD_GRP_R; its left end */
static int32_t head_group(void)
{
    char b[8];
    int32_t x, x0;
    if (chain.running) {
        fmt_int(b, (int32_t)chain.row + 1);
        x0 = x = HEAD_GRP_R - (12 + 3 + text_w(&AF_S, b));
        cv_rrect(x + 1, HEAD_MID - 5, 10, 10, -5, T_MID, T_BG);   /* SONG: the disc (drawn, 0.8.5) */
        cv_rect(x + 5, HEAD_MID - 1, 2, 2, T_BG);
        x += 12 + 3;
    } else {
        str_cpy(b, song.octave > 0 ? "+" : "", sizeof b);
        fmt_cat(b, song.octave);
#if UI_LEGIBLE
#define HG_F AF_B                                      /* (v1.8.1) OCT in B, its number in M */
#define HG_Y (HEAD_MID - AF_B_CAP_H / 2 - AF_B_CAP_Y)
#define HG_V AF_M
#define HG_VY HEAD_BMY
#else
#define HG_F AF_S
#define HG_Y HEAD_SY
#define HG_V AF_S
#define HG_VY HEAD_SY
#endif
        if (pz_k) {                                    /* (v1.9.3 the cards' pages: JIANT FM's, S, OCT MID) */
            x0 = x = HEAD_GRP_R - (text_w(&AF_S, "OCT") + 4 + text_w(&AF_S, b));
            x = cv_text(x, HEAD_SY, &AF_S, "OCT", T_MID) + 4;
            cv_text(x, HEAD_SY, &AF_S, b, T_THEME);
            return x0;
        }
        x0 = x = HEAD_GRP_R - (text_w(&HG_F, "OCT") + 4 + text_w(&HG_V, b));
        GFX_HOOK_ALIGN(0, 0, 0, HEAD_RULE_Y, AL_V, "header text on its middle");
        x = cv_text(x, HG_Y, &HG_F, "OCT", T_TEXT) + 4;
    }
    GFX_HOOK_ALIGN(0, 0, 0, HEAD_RULE_Y, AL_V, "header text on its middle");
    cv_text(x, chain.running ? HEAD_SY : HG_VY, chain.running ? &AF_S : &HG_V, b, T_THEME);
    return x0;
}
static void draw_head(void)
{
    char b[16], ttl[40];
    head_geo_t g;
    uint16_t tc = head_title(ttl);
    uint32_t rec = (song.rec >> song.sel) & 1u ? 2u : song.rec != 0u;   /* 2 the selected track armed, 1 another */
    uint32_t sig = (uint32_t)song.playing * 3u + rec * 5u + (uint32_t)(song.octave + 8) * 11u + song.sel * 13131u +
                   (ui.msg_t ? str_hash(7u, ui.msg) : ui.layer * 7919u) + (uint32_t)song.g[G_BPM] * 101u + (ui.bpm_t != 0) * 31u +
                   (uint32_t)seq_counting() * 7u + (ui_prefs & PREF_BPM_LOCK) * 4099u +
                   (uint32_t)batt_shown() * 7777u + (chain.running ? (chain.row + 1u) * 104729u : 0u) +
                   head_load() * 0x9E3779B1u + str_hash(tc, ttl) * 3u;
    int msg = (ui.msg_t && !(pz_k && toast_on())) || ly_drawn();   /* (v1.9.3 the cards' pages: a toast on the foot) */
    int centre = !msg || ui.bpm_t || ui.layer == LAYER_GLO;   /* the BPM being changed: it stays, the message right */
    int32_t lx, r = HEAD_LOAD_X - 6;
    if (song.g[G_BPM] != ui.roll_bpm) {
        char a[8];
        fmt_int(a, ui.roll_bpm);
        fmt_int(b, song.g[G_BPM]);
        roll_note(ROLL_BPM, a, b, ui.force);
        ui.roll_bpm = song.g[G_BPM];
    } else if (ui.force) {
        ui.roll[ROLL_BPM].from[0] = 0;
    }
    fmt_int(b, song.g[G_BPM]);
    head_geo(&g, b);
    if (!ui.force && sig == ui.head_sig) {
        if (ui.roll[ROLL_BPM].from[0]) {               /* rolling: the BPM's strip only (the rule under it again) */
            cv_begin((uint32_t)(g.sx1 - g.sx0), H_HEAD, T_BG);
            roll_text(ROLL_BPM, g.bx - g.sx0, HEAD_BMY, b, ui.bpm_t ? T_ACCENT : T_THEME, &AF_M);
            if (pz_k)                                  /* (the rule under it again) */
                cv_rect(0, HEAD_RULE_Y, g.sx1 - g.sx0, 1, T_LINE);
            cv_blit((uint32_t)g.sx0, Y_HEAD);
        }
        return;
    }
    ui.head_sig = sig;
#if UI_LEGIBLE
    head_full[0] = 0;
#endif
    cv_begin(240, H_HEAD, T_BG);
    if (!ui.menu) {                                     /* (0.8.9) the track's box, as the 0.6 had it */
        char n[2] = {(char)('1' + song.sel % NTRK), 0};
        uint16_t bc = pz_k ? TRK_COL[song.sel % 6u] : T_THEME;   /* (v1.9.3 the cards' pages: JIANT FM V10.8.94's ball,
                                                         * the track's colour) */
        disc(HEAD_TK_X + 6, HEAD_MID, 7, bc, T_BG);   /* (v1.4.3 EAR's ball; minimal: THEME, its number says the track) */
        GFX_HOOK_ALIGN(HEAD_TK_X, HEAD_MID - 6, HEAD_TK_X + 13, HEAD_MID + 7, AL_HV, "header track number in its box");
        cv_text_in(HEAD_TK_X, HEAD_XY, 13, &AF_X, n, pz_k ? TRK_INK(song.sel) : T_INK, bc);
    }
    head_transport();
    if (!ui.roll[ROLL_BPM].from[0])
        GFX_HOOK_ALIGN(0, 0, 0, HEAD_RULE_Y, AL_V, "header text on its middle");
    roll_text(ROLL_BPM, g.bx, HEAD_BMY, b, ui.bpm_t ? T_ACCENT : T_THEME, &AF_M);
    lx = g.bx + g.b[2];                                /* the right end of the BPM's ink (and what follows it) */
    if (ui_prefs & PREF_BPM_LOCK) {                    /* BPM LOCK ON (#58): the lock right of the BPM */
        int32_t x = lx + HEAD_GAP;                     /* (0.8.5: drawn) a shackle over a body, 8 x 10 */
        cv_rect(x + 2, HEAD_MID - 5, 4, 1, T_MID);
        cv_rect(x + 1, HEAD_MID - 4, 1, 3, T_MID);
        cv_rect(x + 6, HEAD_MID - 4, 1, 3, T_MID);
        cv_rect(x, HEAD_MID - 1, 8, 6, T_MID);
        lx += HEAD_GAP + 8;
    }
    if (song.rec) {                                    /* REC: its dot (x + 3 .. x + 11 of its cell) */
        draw_rec_mark(lx + HEAD_GAP - 3, T_BG);
        lx += HEAD_GAP + 9;
    }
    if (!msg && (chain.running || song.octave))
        r = head_group() - 6;
    if (!msg && pz_k) {                                /* (v1.9.3) the cards' pages: JIANT FM V10.9.07's centre, the
                                                         * words small (X) and quiet (MID) on x 120 */
        int32_t w = text_w(&AF_X, ttl), x = 120 - HALF_UP(w), l = lx + 8;
        if (x + w > r) x = r - w;
        if (x < l) x = l;
        GFX_HOOK_ALIGN(0, 0, 0, HEAD_RULE_Y, AL_V, "header text on its middle");
        cv_clip_text(x, HEAD_XY, &AF_X, ttl, T_MID, T_BG, r - x);   /* (cut where it must: the foot names the page) */
    } else if (!msg) {                                 /* the centre's words on x 120, between the BPM and the right
                                                         * (v1.9.0: the poster's at rest under the header, larger) */
#if UI_LEGIBLE                                         /* (v1.8.1, the owner: "everything as big as possible") the
                                                         * engine alone (the ball says the track), or the project's
                                                         * name without its number, in M, TEXT; where it is cut, the
                                                         * footer says it whole (draw_crumbs: head_full) */
        const aafont_t *hf = &AF_M;
        const char *t = head_trk ? ttl + 10 : ttl;
        if (!head_trk && t[0] == 'P') { while (*t && *t != ' ') t++; if (*t) t++; }
#define HEAD_CY (HEAD_MID - AF_M_CAP_H / 2 - AF_M_CAP_Y)
#else
        const aafont_t *hf = &AF_X;
        const char *t = ttl;
#define HEAD_CY HEAD_XY
#endif
        int32_t w = text_w(hf, t), x = 120 - HALF_UP(w), l = lx + 8;
        if (x + w > r) x = r - w;
        if (x < l) x = l;
#if UI_LEGIBLE
        if (x + w > r) {                               /* cut: what fits, no dots; the whole on the footer */
            str_cpy(head_full, t, sizeof head_full);
            cv_clip_text(x, HEAD_CY, hf, t, T_TEXT, T_BG, r - x);
        } else
#endif
        {
        GFX_HOOK_ALIGN(0, 0, 0, HEAD_RULE_Y, AL_V, "header text on its middle");
        cv_free_text(x, HEAD_CY, hf, t, UI_LEGIBLE ? T_TEXT : head_trk ? T_MID : tc, T_BG, r - x);   /* (v1.4.3, synthesis: the words quiet, the
                                                         * track's colour its ball's and its tab's; was the owner's bar) */
        }
    } else if (centre) {                               /* right of the BPM, over the right slot */
        int32_t x = lx + 9 > 142 ? lx + 9 : 142;
        head_msg(x, 236 - x);
    } else {                                           /* centred on x 120, clear of the BPM and the REC mark */
        head_msg(-1, lx + 8 > 120 - HEAD_MSG_W / 2 ? 2 * (120 - (lx + 8)) : HEAD_MSG_W);
    }
    if (!(msg && centre)) {
        draw_battery(HEAD_BAT_X);
        draw_load(HEAD_LOAD_X);
    }
    /* (v1.4.3, synthesis) no rule, no boxes: the header's words on the black; (v1.9.3) the cards' pages: JIANT FM
     * V10.9.07's rule under it, LINE */
    if (pz_k)
        cv_rect(0, HEAD_RULE_Y, 240, 1, T_LINE);
    cv_blit(0, Y_HEAD);
}
/* full redraw: the strips (header, cards, panel, footer) cover the rest; only the BG between them is filled.
 * (0.8.5, the mock-up's skin) the cards RAISE boxes: no dividers between them (LINE: its rules) */
static void draw_frame(void)
{
    uint32_t i, ch = card_h(), gy = graph_y(), gh = graph_h(), cy = card_y(), fy = foot_y();   /* (MENU > LARGE: tall
                                                         * cards, a strip; 0.8.5 a lens page: the mock-up's) */
    uint32_t t0 = lz_on() && !dw_full() ? LT_Y + LT_H : H_HEAD;   /* (round 5: a lens page's tab row left to draw_tabs at
                                                         * the frame's end, not blanked first: it blinked a page change) */
    lcd_fill(0, t0, 240, cy - t0, T_BG);
    if (t0 != H_HEAD)
        lcd_fill(0, H_HEAD, 240, LT_Y - H_HEAD, T_BG);
    lcd_fill(0, cy + ch, 240, gy - cy - ch, T_BG);
    lcd_fill(0, gy + gh, 240, fy - gy - gh, T_BG);
    lcd_fill(0, cy, (uint32_t)CARD_X(0), ch, T_BG);
    for (i = 0; i < 4u; i++)                            /* right of each card */
        lcd_fill((uint32_t)(CARD_X(i) + CARD_W), cy, i < 3u ? (uint32_t)(CARD_X(i + 1u) - CARD_X(i) - CARD_W) :
                 240u - (uint32_t)(CARD_X(i) + CARD_W), ch, T_BG);
}

/* MOTION on the cards (#63: values that move on their own): the selected track's motion-driven parameters
 * (motion.c motion_mask: PLAY ON and an event for the id), once per draw_columns; card_mot_next is set just
 * before a draw_column of a track parameter (card_mot_of) and taken by it; card_mot: the cards drawn with it. */
static uint32_t card_mot_mask[(P_COUNT + 31u) / 32u];
static uint8_t card_mot_next, card_mot;
static void card_mot_of(const int16_t *vp)
{
    uintptr_t id = ((uintptr_t)vp - (uintptr_t)TSEL->p) / sizeof *vp;   /* (not the track's: huge) */
    card_mot_next = (uint8_t)(id < P_COUNT && ((card_mot_mask[id / 32u] >> (id % 32u)) & 1u));
}

/* MENU > LARGE, a tall card (ui.c LK_TALL; 57 x LG_CARD_H): which knob it is (a "K1" pill in M, the keycap's colours,
 * the accent while it turns, DIM when the knob does nothing here) and the icon at the right of it; the label in M
 * centred (S when M is too wide); the value centred in L, its figures twice the height of M (M, then S, when L is too
 * wide or the sparse L face lacks a glyph: gen_aa_font.py L_CHARS); the unit (S) centred under it; the gauge. The
 * value snaps (no rolling digits). MONO, the knob just turned: the label inverted as on the small cards. */
#ifndef LARGE_HOOK
#define LARGE_HOOK(s, why) ((void)0)                    /* host: a tall card's value and its face (0 L, 1 M: a glyph not
                                                         * in L, 2 M: L too wide, 3 S) */
#endif
#define LG_MY 4                                         /* the K pill: rows 4..21 */
#define LG_MH 18
#define LG_LY 24                                        /* the label's line: M capitals rows 28..38 */
#define LG_VB 49                                        /* the value's band: L capitals rows 49..69 */
#define LG_UY 73                                        /* the unit's line (S capitals rows 76..84) */
#define LG_GY 92                                        /* the gauge, 3 px */
/* a card's gauge and value: (0.8.5, the mock-up) the gauge THEME, the value TEXT; only the knob just turned (T_ACCENT)
 * stands out. (0.9.5, as the 0.6.36 had it) JIANT (thermal): each card's colour its value as heat, violet low .. cream
 * high, the gauge in it and the value lifted a fifth toward the text (so the cold end reads); a bipolar parameter (its
 * range across 0) by its distance from the centre, cold in the middle */
static uint8_t card_bip;                                /* the card being drawn: a bipolar parameter (ratio_of) */
static uint8_t card_free_next;                          /* (0.8.5) the next draw_column's value is a name: free text */
static uint8_t card_arm_next;                           /* (0.8.5) the next draw_column is an action armed (OCT+ does it):
                                                         * the card TINT, its label THEME, as the mock-up's */
/* (v1.4.3, look F) MENU > LARGE: not four tall cards but one band 234 px wide, "equally beautiful but simpler and
 * everything big": the knob in focus (the one last turned, else K1) a big box, its label in M, its value in the biggest
 * face it fits (L, V, M, S), its unit, a big census gauge; the other three beside it, a treemap of rows each as tall as its
 * value's share. The cards drawn store what they show (draw_column, lgc); the band is drawn once a frame after them
 * (lg_flush), only when one changed. On the list pages (a 38 px band) the rows are a line each. */
/* (v1.4.3, JIANT EAR's knobs fused with look F) a knob as a ball, its colour the knob's, with a satellite on a dotted
 * orbit from 135 to 405 degrees at its value (ratio 0..1000; < 0: the ball alone) */
static void knob_ball(int32_t cx, int32_t cy, int32_t r, int32_t ratio, uint16_t c, uint16_t sat)
{
    int32_t o = r + (r > 6 ? 5 : 3), k;
    disc(cx, cy, r, c, T_BG);
    if (ratio < 0)
        return;
    for (k = 0; k <= 12; k++) {                         /* the orbit, dotted */
        uint32_t a = 0x6000u + (uint32_t)k * 4096u;
        cv_pset0(cx + (o * og_cos(a) >> 15), cy + (o * og_sin(a) >> 15), T_LINE);
    }
    k = clamp(ratio, 0, 1000);
    disc(cx + (o * og_cos(0x6000u + (uint32_t)k * 49152u / 1000u) >> 15),
         cy + (o * og_sin(0x6000u + (uint32_t)k * 49152u / 1000u) >> 15), r > 6 ? 3 : 1, sat, T_BG);
}
static struct { char l[12], v[16], u[8]; int16_t r; uint16_t vc; int8_t kid; } lgc[4] __attribute__((aligned(4)));
static uint8_t lg_focus, lg_dirty;
static uint32_t large_band(uint32_t kind)               /* 1: the cards drawn as the band */
{
    return kind == LK_TALL || (kind == LK_LABEL && lz_on() && !ui.layer && !ui.menu && !name_on());
}
static __attribute__((noinline)) const aafont_t *lg_face(const char *v, int32_t room)   /* the biggest face that has v and fits it in room */
{
    if (large_face_has(v) && ink_w(&AF_L, v) <= room) return &AF_L;
    if (face_has(&AF_V, v) && ink_w(&AF_V, v) <= room) return &AF_V;
    return ink_w(&AF_M, v) <= room ? &AF_M : &AF_S;
}
static int32_t lg_cap_y(const aafont_t *f)              /* a face's capitals' first row in its line */
{
    return f == &AF_L ? AF_L_CAP_Y : f == &AF_V ? AF_V_CAP_Y : f == &AF_M ? AF_M_CAP_Y : f == &AF_F ? AF_F_CAP_Y : AF_S_CAP_Y;
}
static void lg_flush(void)
{
    int32_t H = (int32_t)card_h(), W = 234, tall = H > 60, BW = tall ? 150 : 118, k, n = 0;
    uint32_t f = lg_focus & 3u;
    int16_t ry[4];
    uint8_t wt[3];
    if (!lg_dirty)
        return;
    lg_dirty = 0;
    for (k = 0; k < 4; k++)                             /* (a row as tall as its value's share: the treemap) */
        if ((uint32_t)k != f)
            wt[n++] = (uint8_t)(2 + clamp(lgc[k].r, 0, 1000) / 125);
    treemap_split(wt, 3, 0, H, tall ? 18 : 10, tall ? 6 : 2, ry);
    CV_BANDS((uint32_t)W, (uint32_t)H, T_BG) {
        const aafont_t *vf;
        int32_t vy, vx, fh = (int32_t)(ui.hot_t && ui.hot_col == f), uw;
        uint16_t vcol = lgc[f].vc == T_DIM ? T_DIM : fh ? T_ACCENT : lgc[f].vc;
        /* the knob in focus: no box; its label, its ball, one huge value, its line (hot: the bands) */
        cv_text(tall ? 4 : 2, tall ? 4 : 3, tall ? &AF_M : &AF_F, lgc[f].l, fh ? T_ACCENT : T_MID);
        if (tall)
            knob_ball(BW - 18, 17, 9, lgc[f].vc == T_DIM ? -1 : lgc[f].r, fh ? T_ACCENT : lgc[f].vc == T_DIM ? T_DIM : T_THEME,
                      T_TEXT);
        vy = tall ? 40 : 15;
        if (lgc[f].kid >= 0)
            cv_keycap(tall ? 4 : 2, vy, (uint32_t)lgc[f].kid, vcol == T_ACCENT || vcol == T_DIM ? vcol : T_KEY, T_INK, T_BG);
        else if (lgc[f].v[0]) {
            uw = lgc[f].u[0] ? text_w(&AF_S, lgc[f].u) + 3 : 0;
            vf = tall ? lg_face(lgc[f].v, BW - 8 - uw) : ink_w(&AF_M, lgc[f].v) <= BW - 6 - uw ? &AF_M : &AF_S;
            LARGE_HOOK(lgc[f].v, vf == &AF_L ? 0 : !large_face_has(lgc[f].v) ? 1 : vf == &AF_S ? 3 : 2);
            if (fh)                                     /* (the HUD: misregistered while it turns) */
                chroma_ghosts(tall ? 4 : 2, vy - lg_cap_y(vf), vf, lgc[f].v);
            vx = cv_text(tall ? 4 : 2, vy - lg_cap_y(vf), vf, lgc[f].v, vcol);
            if (uw)
                cv_text(vx + 3, vy + (vf == &AF_L ? AF_L_CAP_H : vf == &AF_V ? AF_V_CAP_H : AF_M_CAP_H) - AF_S_CAP_H - AF_S_CAP_Y,
                        &AF_S, lgc[f].u, T_TEXT);
        }
        if (!tall)                                      /* (minimal: the ball says the value; the short band its line) */
            gauge_draw(2, H - 5, BW - 8, 2, lgc[f].r, 0u, 0);
        /* the other three, beside it: rows, their label and value, nothing round them */
        n = 0;
        for (k = 0; k < 4; k++) {
            int32_t x0 = BW + 8, w = W - x0, y0, h;
            uint16_t rc = lgc[k].vc == T_DIM ? T_DIM : T_TEXT;
            const char *v = lgc[k].kid >= 0 ? KC[lgc[k].kid].label : lgc[k].v;
            if ((uint32_t)k == f)
                continue;
            y0 = ry[n]; h = ry[n + 1] - (tall ? 6 : 2) - y0; n++;
            if (tall && h >= 26) {                      /* its label small, the value in M under it */
                cv_text(x0, y0 + 1, &AF_F, lgc[k].l, T_MID);
                cv_text_fit(x0, y0 + 11 - AF_M_CAP_Y, ink_w(&AF_M, v) <= w ? &AF_M : &AF_S, v, rc, T_BG, w);
            } else {                                    /* one line: the label left, the value right */
                const aafont_t *rf = tall && ink_w(&AF_M, v) <= w - 40 ? &AF_M : &AF_F;
                cv_text(x0, y0 + HALF_UP(h - AF_F_CAP_H) - AF_F_CAP_Y, &AF_F, lgc[k].l, T_MID);
                cv_text_r(W - 1, y0 + HALF_UP(h - (rf == &AF_M ? AF_M_CAP_H : AF_F_CAP_H)) - lg_cap_y(rf), rf, v, rc, T_BG);
            }
        }
        cv_blit(3, card_y());
    }
}
static struct { int16_t r; uint8_t b; char l[12], v[16]; } ly_card[4];   /* (b: bipolar) */
/* (0.9.1) GLO > MIXER KNOB 4, the DJ FILTER (fx.c djf_block): its value as "OFF", or the cutoff ("800", "1.2k", "12k")
 * with its side for unit ("LP" / "HP"); its card draws the response (djf_curve) where the gauge would be */
#define DJF_NOCURVE 0x7FFF
static int16_t card_curve_next __attribute__((section(".bss.djf")));   /* the next draw_column's card: the curve of G_DJF
                                                         * value card_curve_next - 256 (0: none; its own section: fx.c djf) */
static void djf_format(int32_t v, char *val, const char **unit)
{
    int32_t c = djf_cut(v), i = c >> 8, h;
    if (!v) {
        str_cpy(val, "OFF", 8);
        *unit = "";
        return;
    }
    h = CUTOFF_HZ[i] + (i < 127 ? ((CUTOFF_HZ[i + 1] - CUTOFF_HZ[i]) * (c & 255)) >> 8 : 0);
    if (h < 1000)
        fmt_int(val, h);
    else if (h < 10000)
        fmt_fix(val, h / 100, 1);
    else
        fmt_int(val, h / 1000);
    if (h >= 1000)
        str_cat(val, "k", 2);
    *unit = v < 0 ? "LP" : "HP";
}
/* the response of G_DJF value v drawn w px wide from (x, y): rows rows (5 or 6), 0 dB on the second (the bump above it),
 * 12 dB / oct (2 px an octave of CUTOFF_HZ's scale) down to the last row; flat at 0 dB when off. The unity line under it
 * in tc */
static void djf_curve(int32_t x, int32_t y, int32_t w, int32_t rows, int32_t v, uint16_t vc, uint16_t tc)
{
    int32_t c = v ? djf_cut(v) : 0, py = y + 1, i;
    int32_t bump = v && djf_k(c, v > 0) < (DJF_KMAX + DJF_KMIN) / 2;   /* (Q past ~0.9: the peak a row up) */
    cv_rect(x, y + 1, w, 1, tc);
    for (i = 0; i < w; i++) {
        int32_t f = i * (127 << 8) / (w - 1), d = (v < 0 ? f - c : c - f) / 256, cy;   /* (octaves below / above: 14 idx) */
        cy = !v || d < -3 ? y + 1 : d > 0 ? y + 1 + clamp(d / 7, 0, rows - 2) : y + 1 - (bump && d >= -3);
        if (i)
            cv_rect(x + i, cy < py ? cy : py, 1, (cy < py ? py - cy : cy - py) + 1, vc);
        else
            cv_rect(x, cy, 1, 1, vc);
        py = cy;
    }
}
static uint8_t pz_cap __attribute__((section(".pool.pz"), aligned(4)));                                  /* (v1.9.0) 1: draw_columns only says what the cards hold */
static void pz_card(uint32_t c, const char *l, const char *v, const char *u, uint16_t vc, int32_t kid, int32_t r);
static void draw_column(uint32_t c, const char *label, const char *val, const char *unit, uint16_t vc,
                        int32_t ratio, uint32_t icon)
{
    if (pz_cap) {                                       /* (v1.9.0) the poster's: what the card says, drawn by ui_poster.c */
        uint32_t kn;
        card_bip = (uint8_t)(ratio >= 0 && ratio == ratio_last.r && ratio_last.bip);   /* (its heat: from the middle) */
        card_mot_next = (uint8_t)(card_mot_next || card_arm_next);   /* (its name THEME: MOTION drives it, armed) */
        pz_card(c, label, val, unit, vc, kc_tag(val, &kn), ratio);
        ratio_last.bip = 0;
        fmt_named = card_mot_next = card_arm_next = card_free_next = 0;
        card_curve_next = 0;
        return;
    }
    card_bip = (uint8_t)(ratio >= 0 && ratio == ratio_last.r && ratio_last.bip);   /* (its ratio from RATIO: bipolar?) */
    ratio_last.bip = 0;
    if (ly_drawn() && c < 4u) {
        ly_card[c].r = (int16_t)ratio;
        ly_card[c].b = card_bip;
        str_cpy(ly_card[c].l, label, sizeof ly_card[c].l);
        str_cpy(ly_card[c].v, val, sizeof ly_card[c].v);
        str_cat(ly_card[c].v, unit, sizeof ly_card[c].v - str_len(ly_card[c].v));
    }
    char key[56];
    int hot = c == ui.hot_col && ui.hot_t, named = fmt_named, mot = card_mot_next && label[0], strip, snap;
    int arm = card_arm_next, free = card_free_next, lz = (int)lz_on();
    int32_t curve = card_curve_next ? card_curve_next - 256 : DJF_NOCURVE;
    card_curve_next = 0;
    uint32_t kind = large_kind(), band = large_band(kind);   /* MENU > LARGE: the band (lg_flush), or the label in M */
    uint8_t sig;
    uint16_t lc = hot ? T_ACCENT : arm || mot ? T_THEME : T_MID, cb = T_BG;
    int32_t x, room = COL_W - 8, ch = (int32_t)card_h(), ry = ROLL_Y, ph;
    const aafont_t *vf = &AF_M;
    uint32_t n, kn;
    int ball = 0;                                       /* (the knob's ball drawn: it says the value) */
    int32_t kid = kc_tag(val, &kn);
    /* (v1.4.3, look F with JIANT EAR's knobs; synthesis) no box: its label small (the pixel mono on a lens page), MID; its
     * knob a ball in the corner, its satellite at the value; the value big, TEXT (the knob just turned ACCENT, a state
     * DIM); under it a hairline at the value, and only while the knob turns Silbermann's bands (they slide with the
     * frames, still with MENU > ANIM OFF) */
    if (vc == T_THEME || (vc == T_ACCENT && !hot && kid < 0))
        vc = hot ? T_ACCENT : T_TEXT;
    ph = hot && !ANIM_OFF() ? (int32_t)(ui.frame & 63u) : 0;
    fmt_named = 0;                                      /* (params.c: a name, for this card only) */
    card_mot_next = 0;                                  /* (the same: MOTION, this card only) */
    card_arm_next = card_free_next = 0;
    card_mot = (uint8_t)((card_mot & ~(1u << c)) | (uint32_t)mot << c);
    if (str_eq(unit, label))
        unit = "";                                      /* "BPM 124 BPM", "USB OFF USB": the label says it */
    (void)icon;                                         /* (0.8.5, the mock-up: no icons on the cards) */
    str_cpy(key, label, 12);                            /* cache key: texts + colour + gauge */
    str_cat(key, "|", 2);
    str_cat(key, val, 14);
    str_cat(key, "|", 2);
    str_cat(key, unit, 8);
    n = str_len(key);
    /* every RGB565 bit: status colours can change with identical text */
    key[n] = (char)('A' + (vc & 15u));
    key[n + 1] = (char)('A' + ((vc >> 4) & 15u));
    key[n + 2] = (char)('A' + ((vc >> 8) & 15u));
    key[n + 3] = (char)('A' + (vc >> 12));
    key[n + 4] = (char)(' ' + (ratio < 0 ? 0 : 1 + clamp(ratio, 0, 1000) * (COL_W - 10) / 1000));   /* (the gauge's px) */
    key[n + 5] = (char)('!' + arm + 2 * lz);
    key[n + 6] = (char)('0' + hot + 2 * mot + 4 * (int)kind);
    key[n + 7] = (char)('A' + (ph & 15));               /* (the bands' slide while it turns) */
    key[n + 8] = (char)('A' + (ph >> 4));
    key[n + 9] = 'A';
    key[n + 10] = 'A';
    key[n + 11] = 'A';
    key[n + 12] = (char)(curve == DJF_NOCURVE ? '#' : 0x80 | ((curve + 64) & 127));   /* (0.9.1) the DJ FILTER's curve */
    key[n + 13] = 0;
    {
        int32_t uw = unit[0] ? text_w(&AF_S, unit) + 3 : 0;
        if (face_has(&AF_V, val) && val[0] && text_w(&AF_V, val) + uw <= room)   /* a number: in V (capitals 14 px) where it
                                                         * and its unit fit the card; else M (11), else S (9) */
            vf = &AF_V;
        else if (text_w(vf, val) + uw > room)
            vf = &AF_S;
        room -= uw;
    }
    sig = (uint8_t)str_hash(str_hash(song.sel + TSEL->eng_req * 4u + ux.gen * 64u + (uint32_t)lz * 16u, label), unit);
    snap = ui.force || sig != ui.roll[c].sig;           /* what the value is of: label, unit, track, engine, palette */
    if (band)
        ui.roll[c].from[0] = 0;                         /* (the band: no rolling digits) */
    strip = !snap && str_eq(key, ui.col[c]);
    if (strip && !ui.roll[c].from[0])
        return;
    if (strip) {                                        /* rolling: the value strip only, the box's sides with it */
        cv_begin(COL_W, ROLL_H, cb);
        cv_oy = -ry;
    } else {
        char ov[16];                                    /* the value drawn before (in the cache key) */
        const char *k = ui.col[c];
        uint32_t i = 0;
        while (*k && *k != '|')
            k++;
        while (*k && k[1] && k[1] != '|' && i + 1u < sizeof ov)
            ov[i++] = *++k;
        ov[i] = 0;
        ui.roll[c].sig = sig;
        if (!str_eq(ov, val))
            roll_note(c, ov, val, snap || named || vf == &AF_S || kid >= 0 || band);
        else if (snap)
            ui.roll[c].from[0] = 0;
        str_cpy(ui.col[c], key, sizeof ui.col[c]);
        if (band && c < 4u) {                           /* MENU > LARGE: what it shows, for the band */
            str_cpy(lgc[c].l, label, sizeof lgc[c].l);
            str_cpy(lgc[c].v, val, sizeof lgc[c].v);
            str_cpy(lgc[c].u, unit, sizeof lgc[c].u);
            lgc[c].r = (int16_t)(curve != DJF_NOCURVE ? -1 : ratio);
            lgc[c].vc = vc;
            lgc[c].kid = (int8_t)kid;
            if (hot)
                lg_focus = (uint8_t)c;
            lg_dirty = 1;
            return;
        }
        cv_begin(COL_W, (uint32_t)ch, T_BG);            /* (synthesis: no box; whitespace sets the cards apart) */
    }
    if (label[0] || val[0]) {
        cv_scroll = (uint8_t)strip;                     /* (0.9.0) rolling: the label again where it reaches into the value's
                                                         * strip, clipped to it */
        if (label[0]) {
            /* the label: a lens page's the pixel mono (capitals rows 4..9), else S; MENU > LARGE on a list page or a
             * layer: the same. A parameter MOTION drives, an armed action: THEME */
#if UI_LEGIBLE
            /* (v1.8.1, the owner: "everything as big as possible") B, bold, capitals rows 2 .. 11, INK; a label B
             * cannot hold whole: S (capitals rows 2 .. 10), never smaller */
            const aafont_t *lf = text_w(&AF_B, label) <= COL_W - 6 ? &AF_B : &AF_S;
            int32_t ly = 2 - (lf == &AF_B ? AF_B_CAP_Y : AF_S_CAP_Y);
            int kt = lz && text_w(lf, label) <= COL_W - 24;
            if (lc == T_MID) lc = T_TEXT;
#else
            const aafont_t *lf = lz ? &AF_F : &AF_S;
            int32_t ly = lf == &AF_F ? 3 : 1;
            int kt = lf == &AF_F && text_w(lf, label) <= COL_W - 24;
#endif   /* (its knob's ball where the label leaves room) */
            ball = kt && !(vc == T_DIM || curve != DJF_NOCURVE || ratio < 0);
            cv_text_fit(4, ly, lf, label, lc, cb, COL_W - 6 - (kt ? 18 : 0));
            if (kt && !strip && vc != T_DIM)            /* (v1.4.3, JIANT EAR's) its knob a ball in the box's corner, its
                                                         * satellite at the value (minimal: none on a knob that does
                                                         * nothing here) */
                knob_ball(COL_W - 10, 7, 3, vc == T_DIM || curve != DJF_NOCURVE ? -1 : ratio,
                          hot ? T_ACCENT : vc == T_DIM ? T_DIM : T_THEME, T_TEXT);
        }
        cv_scroll = 0;
        if (kid >= 0)                                   /* "[OCT+]": the keycap (accent: it would act; DIM: it would not) */
            x = cv_keycap(5, ry + 2, (uint32_t)kid, vc == T_ACCENT || vc == T_DIM ? vc : T_KEY, T_INK, cb);
        else if (vf != &AF_S) {                         /* (M: its capitals rows ry + 3 .. 13; V: its figures ry .. ry + 15,
                                                         * inside the strip that rolls; its unit a row lower, on its line) */
            if (!ui.roll[c].from[0] && val[0] && vf == &AF_M)
                GFX_HOOK_ALIGN(0, ry, COL_W, ry + ROLL_H, AL_V, "card value in its roll window");
            if (hot && !strip && vc != T_DIM)           /* (v1.4.3, the HUD: the knob turning, its value misregistered) */
                chroma_ghosts(5, vf == &AF_V ? ry - AF_V_CAP_Y + 1 : ry - 1, vf, val);
            x = roll_text(c, 5, vf == &AF_V ? ry - AF_V_CAP_Y + 1 : ry - 1, val, vc, vf);
        } else if (free)                                /* (a name: ellipsised where it must be) */
            x = cv_free_text(5, ry + 2, vf, val, vc, cb, room);
        else
            x = cv_text_fit(5, ry + 2, vf, val, vc, cb, room);
        if (unit[0]) {
            int32_t uy = vf == &AF_V ? ry - AF_V_CAP_Y + 1 + AF_V.asc - AF_S.asc : ry + 2;
            GFX_HOOK_ALIGN(0, 0, 0, uy + AF_S.asc, AL_B, "card unit on its value's baseline");
            cv_text_on(x + 3, uy, &AF_S, unit, T_TEXT, cb);   /* on the value's baseline (S) */
        }
        if (!strip && curve != DJF_NOCURVE)             /* (0.9.1) the DJ FILTER: its response */
            djf_curve(5, ch - 8, COL_W - 10, 6, curve, vc == T_DIM ? T_DIM : curve ? T_THEME : T_MID, T_LINE);
        else if (!strip && ratio >= 0 && !ball && vc != T_DIM)   /* the gauge, a hairline, where no ball says the value
                                                         * (minimal) */
            gauge_draw(4, ch - 3, COL_W - 8, 2, vc == T_DIM ? 0 : ratio, 0u, 0);
    }
    cv_oy = 0;
    cv_blit((uint32_t)CARD_X(c), card_y() + (strip ? (uint32_t)ry : 0u));
}

/* Gauge cards without units share their constant renderer arguments. */
static __attribute__((noinline)) void gauge_column(uint32_t c, const char *label, const char *value, uint16_t color, int32_t ratio)
{
    draw_column(c, label, value, "", color, ratio, ICON_NONE);
}

static __attribute__((noinline)) void hot_gauge_column(uint32_t c, const char *label, const char *value, int32_t ratio)
{
    gauge_column(c, label, value, VAL(c), ratio);
}

static __attribute__((noinline)) void unit_column(uint32_t c, const char *label, const char *value, const char *unit, uint16_t color)
{
    draw_column(c, label, value, unit, color, -1, ICON_NONE);
}

static __attribute__((noinline)) void hot_unit_column(uint32_t c, const char *label, const char *value, const char *unit)
{
    unit_column(c, label, value, unit, VAL(c));
}

/* Cards without units or a gauge share argument setup. Icons are unused by draw_column. */
static __attribute__((noinline)) void text_column(uint32_t c, const char *label, const char *value, uint16_t color)
{
    gauge_column(c, label, value, color, -1);
}

static __attribute__((noinline)) void hot_text_column(uint32_t c, const char *label, const char *value)
{
    text_column(c, label, value, VAL(c));
}
/* Shared empty card: keep the renderer and all of its state-reset behavior. */
static __attribute__((noinline)) void empty_column(uint32_t c)
{
    text_column(c, "", "", T_THEME);
}

/* an action's column (act_cols): picked, the OCT+ keycap (accent while it would do something); else "--" */
static void draw_act_column(uint32_t c, const char *label, uint16_t vc, uint32_t icon)   /* icon: ICON_AUTO = by label */
{
    int picked = act_col() == c + 1u;
    card_arm_next = (uint8_t)picked;                    /* (0.8.5, the mock-up: the armed card TINT, OCT+ its value) */
    text_column(c, label, picked ? "OCT+" : "", picked ? (act_ready() ? T_TEXT : T_DIM) : vc);
}

/* action pages: the footer's first row says what OCT+ and OCT- do ("OCT+ LOAD   OCT- BACK") */
static void foot_hint(char *a, char *b)
{
    uint32_t c = act_col();
    str_cpy(a, "OCT+ ", 8);
    str_cpy(a + 5, c ? act_name(c - 1u) : "--", 8);
    str_cpy(b, ui.act && cur_page()->graph != GR_PATS ? "OCT- CANCEL" : "OCT- BACK", 16);
}

/* the sound's name on the track: a user preset or the engine's preset (b holds 16) */
static void sound_name(const track_t *t, char *b)
{
    const engine_t *e = trk_engp(t);
    b[0] = 0;
    if (user_of(t) < UP_SLOTS)
        up_name(user_of(t), b);
    else if (e->npresets)
        str_cpy(b, e->presets[t->preset % e->npresets].name, 16);
}

/* (0.9.2, rule 6) the tabs on top, as the approved mock-up (navegacion.html): the section's groups (the menu's tabs, a
 * layer's MAP KNOBS STATE, a dialog's three), the one shown lit, under each name a dot a page (the page shown: its dot
 * marked). COLORS: n rounded tabs (r 4) in a row, x 4 .. 236, 2 apart (three: 76 wide at x 4 + 78 l, as 0.8.5's), y 26,
 * 13 tall; the group shown THEME with INK text, the others RAISE with MID; the name (its short form where it does not
 * fit) centred, capitals rows 29..35; the dots on row 37, 2 x 1, 4 apart (INK on the lit tab, the others a mix; DIM on the
 * rest). Drawn when what it shows changes */
#define LT_W 76
#define LT_X(l) (4 + (int32_t)(l) * 78)
#define TAB_X(i, n) (4 + (int32_t)(i) * 234 / (int32_t)(n))   /* tab i of n (COLORS): from here, TAB_X(i + 1) - 2 wide */
static void tabs_paint(uint32_t n, uint32_t lv, const char *const *nm, const char *const *tab, const uint8_t *cnt, uint32_t at)
{
    uint32_t l, d, tr = song.sel % 6u;
    int16_t tx[13];
    uint8_t wt[12];
    /* (v1.4.3, look F with JIANT EAR's tabs; synthesis) the groups' names, the one shown a pill in its track's colour
     * (a track's page; else THEME), its name INK; under them one treemap bar, each group's segment as wide as its pages */
    uint16_t lit = T_THEME, ink = T_INK;               /* (minimal: black, blue, one accent: the pill THEME on every page) */
    (void)tr;
    cv_begin(240, LT_H, T_BG);
    (void)d; (void)at;
    if (pz_k) {                                         /* (v1.9.3, the cards' pages: JIANT FM V10.9.07's tabs) spread
                                                         * evenly, their names X, MID; the one shown a pill round its name
                                                         * and its dots, THEME, its words INK; a dot a page under each */
        for (l = 0; l < n; l++) {
            int32_t x = TAB_X(l, n), w = TAB_X(l + 1u, n) - 2 - x, nd = cnt ? cnt[l] : 0, dx = x + HALF_UP(w - (nd * 4 - 2));
            const char *s = nm[l];
            uint16_t bg = l == lv ? lit : T_BG;
            if (tab && tab[l] && text_w(&AF_X, s) > w - 8)
                s = tab[l];
            if (l == lv) {
                int32_t pw = text_w(&AF_X, s) + 14;
                if (pw < nd * 4 + 10)
                    pw = nd * 4 + 10;
                if (pw > w)
                    pw = w;
                pill(x + HALF_UP(w - pw), 0, pw, LT_H, bg, T_BG);
            }
            GFX_HOOK_ALIGN(x, 0, x + w, LT_H, AL_HV, "group tab name centred in its tab");
            cv_text_in(x, CAP_IN(X, LT_H), w, &AF_X, s, l == lv ? ink : T_MID, bg);
            for (d = 0; d < (uint32_t)nd; d++)
                cv_rect(dx + (int32_t)d * 4, LT_H - 2, 2, 1, l != lv ? T_DIM : d == at ? ink : ux_mix(lit, ink, 40));
        }
        cv_blit(0, LT_Y);
        return;
    }
#if UI_LEGIBLE
    if (n && !(ui_prefs & PREF_LARGE) && !pz_k) {       /* (legible) TITLE: the group shown alone, in M; a dot a group */
        int32_t dx = 236 - (int32_t)(n - 1u) * 8 - 12;
        cv_text(4, CAP_IN(M, LT_H), &AF_M, nm[lv], T_TEXT);
        for (l = 0; l < n; l++) {
            if (l == lv)
                pill(dx + (int32_t)l * 8 - 1, LT_H / 2 - 3, 12, 6, lit, T_BG);
            else
                disc(dx + (int32_t)l * 8 + (l > lv ? 6 : 0) + 2, LT_H / 2, 2, T_TEXT, T_BG);
        }
        cv_blit(0, LT_Y);
        return;
    }
#endif
    if ((ui_prefs & PREF_LARGE) && n) {                 /* MENU > LARGE: the group shown alone, big; where it is, n/N */
        char pos[8];
        fmt_frac(pos, (int32_t)lv + 1, (int32_t)n);
        disc(6, LT_H / 2, 4, lit, T_BG);
        cv_text(16, CAP_IN(M, LT_H), &AF_M, nm[lv], T_TEXT);
        cv_text_r(236, CAP_IN(F, LT_H), &AF_F, pos, T_DIM, T_BG);
        cv_blit(0, LT_Y);
        return;
    }
    for (l = 0; l < n && l < 12u; l++)
        wt[l] = (uint8_t)(cnt ? cnt[l] + 1u : 1u);
    treemap_split(wt, n, 2, 236, 26, 2, tx);
    for (l = 0; l < n; l++) {
        int32_t x = tx[l], w = tx[l + 1u] - 2 - x;
        const char *s = nm[l];
#if UI_LEGIBLE
        if (tab && tab[l] && text_w(&AF_B, s) > w - 4)  /* (legible) bold, INK */
            s = tab[l];
        if (l == lv)
            pill(x, 0, w, LT_H - 1, lit, T_BG);
        cv_text_in(x, CAP_IN(B, LT_H - 1), w, &AF_B, s, l == lv ? ink : T_TEXT, l == lv ? lit : T_BG);
#else
        if (tab && tab[l] && text_w(&AF_F, s) > w - 6)  /* (2 px clear at either side) */
            s = tab[l];
        if (l == lv)
            pill(x, 0, w, LT_H - 2, lit, T_BG);
        GFX_HOOK_ALIGN(x, 0, x + w, LT_H - 2, AL_HV, "group tab name centred in its tab");
        cv_text_in(x, CAP_IN(F, LT_H - 2), w, &AF_F, s, l == lv ? ink : T_MID, l == lv ? lit : T_BG);
#endif
    }
    cv_blit(0, LT_Y);
}
/* what the tabs show (lz_on): the groups' names (short forms), each one's pages, the one lit, its page; how many */
static uint32_t tabs_now(const char **nm, const char **tab, uint8_t *cnt, uint32_t *lv, uint32_t *at)
{
    uint32_t f = lz_fam(), n, k, i, m;
    uint8_t gi[12];
    if (f == LZ_MENU) {                                 /* the menu: its four tabs, a dot a row */
        for (k = 0; k < MTAB_COUNT; k++) {
            nm[k] = MTAB_NAME[k];
            tab[k] = 0;
            cnt[k] = (uint8_t)mtab_rows(k);
        }
        *lv = menu_tab();
        *at = ui.menu_sel - mtab_first(*lv);
        return MTAB_COUNT;
    }
    if (f == LZ_LAYER) {                                /* a layer: its views (ALGORITHM), no dots */
        for (k = 0; k < 3u; k++) {
            nm[k] = str_nth(LAYER_LV, k);
            tab[k] = 0;
            cnt[k] = 0;
        }
        *lv = ui.lylv % 3u;
        *at = 0;
        return 3;
    }
    n = nav_groups(cnt, gi, lv, at, &i, &m);
    for (k = 0; k < n; k++) {
        nm[k] = nav_group_name(gi[k]);
        tab[k] = nav_group_tab(gi[k]);
    }
    return n;
}
/* the tabs shown: at most TAB_SHOWN, wide enough for their words in the labels' face (SEQ's and FX's eight were 27 px
 * each); with more groups, the five round the one lit */
#define TAB_SHOWN 5u
static uint32_t tab_first(uint32_t n, uint32_t lv)
{
    return n <= TAB_SHOWN ? 0u : lv < 2u ? 0u : lv + 3u > n ? n - TAB_SHOWN : lv - 2u;
}
static void draw_tabs(void)
{
    static uint32_t drawn;
    const char *nm[12], *tab[12];
    uint8_t cnt[12];
    uint32_t lv, at, n = tabs_now(nm, tab, cnt, &lv, &at), k,
             sig = (lv + 1u) * 2654435761u + at * 40503u + ux.gen * 977u + lz_fam() * 131u + 1u +
                   n * 7919u + (song.sel + 1u) * 101u * (head_trk + 1u);
    for (k = 0; k < n; k++)
        sig = (sig ^ str_hash(cnt[k], nm[k])) * 16777619u;
    if ((dw_full() && !pz_k) || (!ui.force && sig == drawn))   /* (v1.9.3: the cards' pages, JIANT FM's row: every
                                                         * group, the one shown a pill) */
        return;
    drawn = sig;
    k = ui_prefs & PREF_LARGE ? 0u : tab_first(n, lv);   /* (more than TAB_SHOWN groups: those round the one lit; LARGE:
                                                         * the one lit alone, of all) */
    tabs_paint(n > TAB_SHOWN && !(ui_prefs & PREF_LARGE) ? TAB_SHOWN : n, lv - k, nm + k, tab + k, cnt + k, at);
    if (n > TAB_SHOWN && !(ui_prefs & PREF_LARGE) && !pz_k) {                       /* .. and a mark at the side where more lie
                                                         * (v1.9.3 the cards' pages: none, the foot says n/N) */
        if (k)
            lcd_fill(0, LT_Y + 4, 2, 6, T_DIM);
        if (k + TAB_SHOWN < n)
            lcd_fill(238, LT_Y + 4, 2, 6, T_DIM);
    }
}
/* (0.9.2, rule 6) the footer's breadcrumb, as the mock-up's: small, DIM, from x 6, its parts apart by " . ": SECTION .
 * GROUP . page ("FX . DELAY . DLY 2"; the menu "MENU . DISPLAY . COLOR", a layer "FX . MAP"), the group THEME, the page
 * TEXT (`last`: a flash TEXT; the DRUM grid with ACC held: ACCENT, "ACCENT"); its place n/N in the chain at the right */
static const char FAM_CRUMB[] = "HOME\0ENV\0LFO\0FX\0SCL\0EDIT\0GLO\0SAVE\0ARP\0SEQ\0GLO";   /* (str_nth: a text each, no pointer each) */
static __attribute__((noinline)) void foot_crumbs(char *b, uint32_t n)   /* b holds n (48) */
{
    char ti[24];
    uint32_t f;
    if (!lz_on() && ui.home) {
        str_cpy(b, "HOME", n);
        return;
    }
    if (!lz_on()) {
        page_title(ti);
        str_cpy(b, str_nth(FAM_CRUMB, cur_page()->fam % FAM_COUNT), n);
        str_cat(b, " \xB7 ", 4);
        str_cat(b, ti, 20);
        return;
    }
    f = lz_fam();
    if (f == LZ_MENU) {
        str_cpy(b, "MENU \xB7 ", n);
        str_cat(b, MTAB_NAME[menu_tab()], 12);
        str_cat(b, " \xB7 ", 4);
        str_cat(b, str_nth(MI_NAME, ui.menu_sel % MI_COUNT), 16);
        return;
    }
    if (f == LZ_LAYER) {
        str_cpy(b, str_nth(LAYER_NM, ui.layer % LAYER_N), n);
        str_cat(b, " \xB7 ", 4);
        str_cat(b, str_nth(LAYER_LV, ui.lylv % 3u), 8);
        return;
    }
    {
        uint8_t cnt[12], gi[12];
        uint32_t g, p, i, m;
        (void)nav_groups(cnt, gi, &g, &p, &i, &m);
        str_cpy(b, str_nth(SEC_NAME, nav_sec()), n);
        str_cat(b, " \xB7 ", 4);
        str_cat(b, nav_group_name(gi[g]), 12);
        str_cat(b, " \xB7 ", 4);
        if (grid_on() && black_held(GK_ACC))
            str_cpy(ti, "ACCENT", sizeof ti);
        else
            str_cpy(ti, nav_page_name(), sizeof ti);
        str_cat(b, ti, n - str_len(b));
    }
}
#define CRUMB_Y 3                                       /* (0.8.5) a lens footer's breadcrumb (AF_X): capitals rows 4..12 */
/* the page's place in its chain at the footer's right, "6/16" (the menu: the row among all; a layer: its view) */
static int32_t crumb_count(char *b)
{
    uint32_t k, n;
    b[0] = 0;
    if (!lz_on())
        return 0;
    if (lz_fam() == LZ_MENU) {
        k = ui.menu_sel % MI_COUNT;
        n = MI_COUNT;
    } else if (lz_fam() == LZ_LAYER) {
        k = ui.lylv % 3u;
        n = 3;
    } else {
        uint8_t cnt[12], gi[12];
        uint32_t g, p;
        (void)nav_groups(cnt, gi, &g, &p, &k, &n);
    }
    if (n < 2u)
        return 0;
    fmt_frac(b, (int32_t)k + 1, (int32_t)n);
    return text_w(UI_LEGIBLE ? &AF_B : &AF_X, b);
}
/* (0.9.9-seq2g: the 0.6's footer back, as the owner asked) the 16 steps of the bar the cursor is in, on every page: a step
 * with a note (DRUM: any lane hitting there) a lit bar (THEME; accented ACCENT), an empty one a stub (a tie MID), under
 * them the step sounding (TEXT; it moves a step at a time: a function of the step, never of the frame) and in SEQ the
 * step edited (ACCENT, over it); the bars of the pattern as tiny 3 x 3 dots at the strip's right end (the one shown TEXT,
 * the one playing THEME when it is another). The normal footer: row 1, x 12 .. 228 as 0.6's (the dots in a column at
 * x 233); a lens footer (one row of 15 px): a compact strip before the breadcrumb, which shortens to the page's name */
static uint32_t foot_ph(const track_t *t, uint32_t *len)
{
    *len = t->p[P_SLEN] > 0 ? (uint32_t)t->p[P_SLEN] : 1u;
    return song.playing ? seq_src(t, t->seq_idx) : 0xFFu;
}
static uint32_t foot_strip_sig(void)
{
    const track_t *t = TSEL;
    uint32_t len, ph = foot_ph(t, &len), bk = ui.bank;
    return steps_hash(t) + (len * 131u + bk) * 2654435761u + (ph / 16u == bk ? ph % 16u + 1u : 0u) * 40503u +
           (ph < len ? ph / 16u + 1u : 0u) * 977u + (song.seq_mode ? ui.cursor + 1u : 0u) * 3001u;
}
static int32_t foot_strip(int32_t x0, int32_t y, int lens)
{
    const track_t *t = TSEL;
    uint32_t len, ph = foot_ph(t, &len), nb = (len + 15u) / 16u, i;
    int32_t w = lens ? 4 : 9, hb = lens ? 7 : 11, my = lens ? y + 9 : y + 13, x = x0;
    for (i = 0; i < 16u; i++) {
        uint32_t si = ui.bank * 16u + i;
        const step_t *st = &seq_steps(t)[si];
        x = lens ? x0 + (int32_t)i * 5 + (int32_t)(i / 4u) * 2 : 12 + (int32_t)i * 13 + (int32_t)(i / 4u) * 4;
        if (si >= len)
            continue;
        if (step_on(st))
            cv_rect(x, y, w, hb, (st->flags & SF_ACCENT) || st->acc ? T_ACCENT : T_THEME);
        else
            cv_rect(x, y + hb - 3, w, 3, st->time == ST_TIE ? T_MID : T_RAISE);
        if (song.seq_mode && si == ui.cursor)
            cv_rect(x, my, w, 2, T_ACCENT);
        else if (si == ph)
            cv_rect(x, my, w, 2, T_TEXT);
    }
    x += w + 4;
    for (i = 0; nb > 1u && i < nb; i++) {
        uint16_t c = i == ui.bank ? T_TEXT : ph < len && i == ph / 16u ? T_THEME : T_RAISE;
        if (lens)
            cv_rect(x + (int32_t)i * 4, y + 2, 3, 3, c);
        else
            cv_rect(233, y + (int32_t)i * 4, 3, 3, c);
    }
    return lens ? x + (nb > 1u ? (int32_t)nb * 4 + 3 : 0) : x;
}
/* (0.9.9-seq2h) SEQ's clipboard holding n steps: "[n]" at the footer's right, before the count (ui_input.c cp_copy) */
static int clip_tag(char *b)
{
    if (!clip.n || ui.home || ui.menu || !song.seq_mode)
        return 0;
    b[0] = '[';
    fmt_int(b + 1, clip.n);
    str_cat(b, "]", 2);
    return 1;
}
/* (V10.7.33, the owner) HELP (HOME + OCT+, ui.c ui_help): a line in the footer's place saying what the page's own keys do;
 * an action page its OCT+ / OCT- (foot_hint); else its picture's (GR_*), HOME's MACROS (250) and LIVE MIX (251), (v1.6.0: ALIEN WRITE's card, 252, gone),
 * LIFE (253), TRACKS (254: GLO's mute and solo keys, as MIXER's; its panel shows the line too),
 * or its section's (100 + SEC_*); none: the breadcrumb. One string, the lines one after another */
static const uint8_t HELP_K[] = {250, 251, 253, 254, GR_BROWSE, GR_FOCUS, GR_ROLL, GR_COMP, GR_EUCLID, GR_SHAPE, GR_PUNCH, GR_TRK, 100u + SEC_EDIT, 100u + SEC_SEQ, 100u + SEC_FX, 100u + SEC_GLO, 100u + SEC_LFO, 100u + SEC_SCL};
#define HELP_S_TEXT "HOME+SELECT DICE  HOME+PRESETS BPM\0" \
    "HOME+PRESETS BPM  HOME+SELECT RADIO\0" \
    "ALL 0 OFF  LINES: WHO MOVES WHOM\0" \
    "GLO+BLACK KEYS MUTE  GLO+WHITE SOLO\0" \
    "OCT+ LOAD  OCT- CLOSE  REC FAVORITE\0" \
    "PICK A KNOB AND WHAT MOVES IT\0" \
    "REC: KEYS WRITE  SEQ+PRESETS STEP\0" \
    "KEYS PICK THE STEP  SEQ+PRESETS STEP\0" \
    "OCT+ NEW  OCT- THE ONE BEFORE\0" \
    "OCT- NUDGE ALL  OCT+ THE STEP\0" \
    "KEYS TOGGLE STEPS  BLACK 1-4: ROW\0" \
    "GLO+BLACK KEYS MUTE  GLO+SELECT BPM\0" \
    "EDIT+SELECT DICE  EDIT+PRESETS ENGINE\0" \
    "SEQ+SELECT DICE  SEQ+PRESETS STEP\0" \
    "FX+SELECT DICE  HOLD FX: PERFORM KEYS\0" \
    "GLO+SELECT BPM  +F4 TAP  +G4 UNDO\0" \
    "LFO+SELECT DICE  HOLD LFO: MACROS\0" \
    "SCL+A KEY: ROOT\0"
#include "text_z.h"
static const char *help_find(uint32_t k)
{
    const char *s = HELP_S;
    uint32_t i;
    for (i = 0; i < sizeof HELP_K; i++, s += str_len(s) + 1u)
        if (HELP_K[i] == k)
            return s;
    return 0;
}
static int help_line(char *b)                           /* 1: b (48) holds the page's help */
{
    const char *s;
    if (!(ui_help & 1u))
        return 0;
    if (act_cols()) {
        char c[16];
        foot_hint(b, c);
        str_cat(b, "  ", 3);
        str_cat(b, c, 16);
        return 1;
    }
    s = help_find(ui.home ? 250u + home_level() : PAGES[ui.page].graph);
    if (!s)
        s = help_find(100u + nav_sec());
    if (s)
        str_cpy(b, s, 48);
    return s != 0;
}
static __attribute__((noinline)) void draw_crumbs(int32_t y, uint16_t fg, uint16_t last)
{
    char cnt[8], ct[8];
    int32_t cw = crumb_count(cnt), mx = cw ? 234 - cw - 8 : 234;
    char b[48];
    uint32_t i, k = 0;
    int32_t x, x0;
#if UI_LEGIBLE                                         /* (v1.8.1) a lens footer in B, its capitals rows 2 .. 11 (its
                                                         * descenders inside the 15 rows) */
    const aafont_t *f = lz_on() ? &AF_B : &AF_S;
#define LZF AF_B
#define LZF_DY (AF_X_CAP_Y - AF_B_CAP_Y - 2)
    if (lz_on())
        y += LZF_DY;
#else
    const aafont_t *f = lz_on() ? &AF_X : &AF_S;        /* (0.8.5: a lens page, the mock-up's small mono) */
#define LZF AF_X
#endif
    if (help_line(b)) {                                 /* (V10.7.33) HELP on: the page's keys */
        GFX_HOOK_ALIGN(0, y + AF_X_CAP_Y, 0, y + AF_X_CAP_Y + AF_X_CAP_H, AL_V, "footer help on its line");
        cv_clip_text(6, y, &AF_X, b, T_THEME, T_BG, 228);
        return;
    }
    x0 = f == &LZF ? 6 : 8;                            /* (minimal: a lens footer the page's name alone; seq2g's steps
                                                         * strip gone, SEQ's pages show the steps) */
    foot_crumbs(b, sizeof b);
    for (i = 0; b[i]; i++)                              /* (the last part: after the last dot) */
        if ((uint8_t)b[i] == 0xB7u)
            k = i + 2u;
    if (k > str_len(b))
        k = 0;
    if (f == &LZF)
        GFX_HOOK_ALIGN(0, y + (UI_LEGIBLE ? AF_B_CAP_Y : AF_X_CAP_Y), 0, y + (UI_LEGIBLE ? AF_B_CAP_Y + AF_B_CAP_H : AF_X_CAP_Y + AF_X_CAP_H), AL_V, "footer breadcrumb on its line");
    else
        GFX_HOOK_ALIGN(0, y + AF_S_CAP_Y, 0, y + AF_S_CAP_Y + AF_S_CAP_H, AL_V, "footer breadcrumb on its line");
    if (cw)
    {
        if (f == &LZF) {                                /* (minimal: the page's place, plain, quiet) */
            cv_text_r(234, y, f, cnt, T_DIM, T_BG);
        } else
            cv_text_r(234, y, f, cnt, fg, T_BG);
    }
    if (clip_tag(ct))
        mx = cv_text_r(mx, y, f, ct, T_THEME, T_BG) - 6;   /* (seq2h) the clipboard's [n] */
#if UI_LEGIBLE
    if (f == &LZF && head_full[0]) {                    /* (v1.8.1, the owner) the header's name cut there: whole here */
        cv_free_text(x0, y, f, head_full, T_TEXT, T_BG, mx - x0);
        return;
    }
#endif
    if (f == &LZF && k) {                              /* (seq2g) a lens footer: the page's name alone after the steps
                                                         * (TEXT, as `last` if that is not DIM) */
        /* (BYTE, the owner's MIGAS) no box: a mark in the track's colour, the section dim, the page in TEXT */
        uint16_t tc = head_trk ? TRK_COL[song.sel % 6u] : T_THEME;
        int32_t xs = x0;                                /* (minimal: the page's name alone, no section before it) */
        (void)tc;
        cv_free_text(xs, y, f, b + k, last == fg ? T_TEXT : last, T_BG, mx - xs);
        return;
    }
    if (last == fg || !k) {
        cv_free_text(x0, y, f, b, fg, T_BG, mx - x0);
        return;
    }
    {
        char c = b[k];
        b[k] = 0;
        x = cv_text_on(x0, y, f, b, fg, T_BG);
        b[k] = c;
        cv_free_text(x, y, f, b + k, last, T_BG, mx - x);
    }
}
/* (bigtext, as JIANT FM V10.8.65 knob_line) the knob just turned said whole on the footer a moment, its page's name first:
 * "LFO RATE 1.24 HZ", "GLOBAL BPM 121 BPM", HOME > LIFE "LIFE STEREO 40 %" (its label alone where it is the page's name;
 * the cards keep their short labels); not while a step is held, the menu or a dialog is open; 0: none */
static __attribute__((noinline)) int knob_line(char *s)
{
    const param_desc_t *d;
    int16_t *vp = 0;
    const char *u = "", *lb;
    uint32_t c = ui.hot_col & 3u, n;
    if (!ui.hot_t || ui.menu || dlg_on() || lock_held())
        return 0;
    if (ui.home) {
        if (!home_life())
            return 0;
        d = &LIFE_DESC, vp = &life_v[c], lb = LIFE_NM[c];
    } else if (!(d = page_desc(cur_page(), c, &vp)) || !vp || !(lb = d->label))
        return 0;
    str_cpy(s, nav_page_name(), 24);
    n = str_len(s);
    if (!str_eq(s, lb)) {
        s[n++] = ' ';
        str_cpy(s + n, lb, 12);
        n = str_len(s);
    }
    s[n++] = ' ';
    param_format(d, *vp, s + n, &u);
    n = str_len(s);
    if (u && u[0] && n + str_len(u) < 44u) {
        s[n++] = ' ';
        str_cpy(s + n, u, 8);
    }
    return 1;
}
static void draw_foot(void)
{
    char s[48], ti[20], kl[64];
    int kon = knob_line(kl);
    const track_t *t = TSEL;
    uint32_t sig;
    int lz = (int)lz_on(), accw = grid_on() && black_held(GK_ACC);
    int32_t ry = lz ? CRUMB_Y + LZ_FOOT_Y - (int32_t)foot_y() : 19;   /* the breadcrumb's line (a lens page: the footer is it) */
    foot_crumbs(s, sizeof s);
    if (ui.home)
        str_cpy(ti, "HOME", sizeof ti);
    else
        page_title(ti);
    sig = str_hash(0x9E3779B9u, s) + str_hash(7u, ti) + (uint32_t)lz * 104729u + foot_strip_sig() +   /* (seq2g) the steps */
          (ui_help & 1u) * 7919u + ui.home * 31u;   /* (V10.7.33: HELP, HOME's own) */
    if (act_cols() && !lz) {                           /* the hint, and whether OCT+ would act */
        char ha[16], hb[16];
        foot_hint(ha, hb);
        sig += str_hash(str_hash(act_ready() ? 7u : 3u, ha), hb);
    }
    sig += (uint32_t)accw * 977u + (uint32_t)clip.n * 7919u;   /* (seq2h) the clipboard's [n] */
    sig += kon ? str_hash(0x4B4Eu, kl) : 0u;           /* (bigtext) the knob's line */
#if UI_LEGIBLE
    sig += str_hash(0x46u, head_full) * 5u;             /* (v1.8.1) the header's name, whole */
#endif
    if (!ui.force && sig == ui.foot_sig)
        return;
    ui.foot_sig = sig;
    cv_begin(240, foot_h(), T_BG);
    if (lz) {
        ;                                             /* (0.8.5) a lens page: the breadcrumb alone, as the mock-up */
    } else if (act_cols()) {                          /* row 1: the OCT+ / OCT- hint in place of the steps */
        char ha[16], hb[16];
        khint_t kh[2];
        foot_hint(ha, hb);                            /* "OCT+ LOAD", "OCT- BACK": keycaps and their words */
        kh[0] = (khint_t){KC_OCTUP, ha + 5};
        kh[1] = (khint_t){KC_OCTDN, hb + 5};
        cv_key_row(8, 232, 2, kh, 2, act_ready() ? 3u : 2u, T_BG);
    } else {                                          /* row 1: the cursor's bar, 16 steps in 4 groups (seq2g, 0.6's) */
        if ((ui.bank + 1u) * 16u <= (uint32_t)t->p[P_SLEN])
            GFX_HOOK_ALIGN(0, 0, 240, 0, AL_H | AL_CELLS | AL_N(16), "footer step bars centred");
        (void)foot_strip(12, 1, 0);
    }
    if (kon)                                          /* (bigtext) the knob just turned, with its page's name */
#if UI_LEGIBLE
        cv_free_text(lz ? 6 : 8, lz ? ry + LZF_DY : ry, lz ? &AF_B : &AF_X, kl, T_TEXT, T_BG, 226);
#else
        cv_free_text(8, ry, &AF_X, kl, T_TEXT, T_BG, 226);
#endif
    else
        draw_crumbs(ry, T_TEXT, accw ? T_ACCENT : T_TEXT);   /* (0.8.5) row 2: the breadcrumb (the track's engine and
                                                         * sound: the header's centre) */
    cv_blit(0, foot_y());
}
/* the EDIT layer's cards (ui_layer.c; 0.9.9-seq2f): ENG, No. (the engine's sounds: PRESETS' list, ui.c eng_list_pos),
 * FAV (PRESETS' KNOB 3 marks it), an empty card. KNOB 1..4 are MOMENTARY there (ui_layer.c mom_knob); SELECT the dice */
static void engine_columns(void)
{
    uint32_t total, cur = eng_list_pos(&total), e = trk_eng(TSEL);
    char val[8], u[8];
    fmt_int(val, (int32_t)cur + 1);
    str_cpy(u, "/", 8);
    fmt_int(u + 1, (int32_t)total);
    if (cur + 1u >= 100u && total >= 100u) u[0] = 0;
    draw_column(0, "ENG", ENGINES[e]->name, "", VAL(0u), (int32_t)eng_rank(e) * 1000 / (NENG_SHOWN > 1 ? NENG_SHOWN - 1 : 1),
                engine_icon(ENGINES[e]->name));
    draw_column(1, "No.", val, u, VAL(1u), total > 1u ? (int32_t)(cur * 1000u / (total - 1u)) : 0, ICON_NONE);
    hot_text_column(2, "FAV", preset_favorite() ? "ON" : "OFF");
    empty_column(3);
}
/* (0.9.9-seq2d / seq2f) the step components' cards: GLO > COMPS / COMPS 2, SEQ > COMP / COMP 2. (gen3) Its own function,
 * out of draw_columns: new code lands past the pinned sound (tools/build.py), draw_columns' run before it stays as long */
/* (gen3) KNOB 4's card: ARP's ORDER DOWN UP-DN as DN UD, the RATE beside them (here: comp_vname's code pinned in its run,
 * its ORD ui_input.c ENT_ORD's twin, one table) */
static void comp_value(const step_t *s, uint32_t a, uint32_t v, char *lb, char *val, char *un)
{
    comp_vname(TSEL, s, a, v, lb, val, un);
    if (a == CA_ARP && (val[0] == 'D' || val[2] == '-'))
        val[1] = val[0] == 'D' ? 'N' : 'D', val[2] = 0;
}
static __attribute__((noinline)) void comp_columns(void)
{
    char val[12];
    {                                                   /* (seq2d) the cursor step's C1 / C2: ACTION LENGTH COND VALUE */
        const step_t *cs = &TSEL->step[ui.cursor];
        uint32_t a = comp_view(), k = comp_slot(), c = CO_COND(k ? cs->comp2 : cs->comp), l = cs->clen[k & 1u];
        char lb[10], un[8];
        text_column(0, k ? "ACTION 2" : "ACTION", str_nth(CA_NAMES, a), a ? VAL(0u) : T_DIM);
        if (a) {
            fmt_int(val, (int32_t)(l < CL_MAX ? l + 1u : 1u));
            hot_unit_column(1, "LENGTH", val, a == CA_RAMP && (comp_arg(cs) & CV_RAMP_BARS) ? "BAR" : "ST");
        } else
            text_column(1, "LENGTH", "-", T_DIM);
        if (a) {
            cond_name(c, cs->cnm[k & 1u], val);
            /* (gen3) MONO / POLY the label (it took the value's room as its unit: "AL..", "!1.."), the condition whole */
            text_column(2, CO_COND(cs->comp2) == CC_ELSE && CO_ACT(cs->comp2) ? "MONO" : CO_ACT(cs->comp) && CO_ACT(cs->comp2) ?
                        "POLY" : "COND", val, c ? VAL(2u) : T_DIM);
            comp_value(cs, a, comp_arg(cs), lb, val, un);
            unit_column(3, lb, val, un, lb[0] ? VAL(3u) : T_DIM);
        } else {
            text_column(2, "COND", "", T_DIM);
            empty_column(3);
        }
        return;
    }
}
/* (V10.30, flash) a parameter's card: its value formatted, its gauge (d's ratio of v) */
static void pf_column(uint32_t c, const char *label, const param_desc_t *d, int32_t v, uint16_t col, uint32_t icon)
{
    char val[12];
    const char *unit;
    param_format(d, v, val, &unit);
    draw_column(c, label, val, unit, col, RATIO(d, v), icon);
}
static void draw_columns(void)
{
    uint32_t c;
    char val[12];
    const char *unit;
    if (dw_full() && !pz_cap)                           /* (DRUM-W's PLAY: its knobs at the kit's foot; v1.9.3 the cards) */
        return;
    (void)motion_mask(song.sel, card_mot_mask);       /* (PLAY OFF: no scan) */
    if (home_macros()) {                                /* (0.8.5) HOME's MACROS: M1..M4, 0..100 % (V10.7.24: dim without a
                                                         * route, as the MACRO layer's) */
        static const char *const M[4] = {"M1", "M2", "M3", "M4"};
        for (c = 0; c < 4u; c++) {
            const char *un;
            int32_t ra;
            macro_card(c, val, sizeof val, &un, &ra);   /* (JIANT BYTE: an equation's name and value) */
            draw_column(c, M[c], val, un, macro_routes(c, 0, 0) ? VAL(c) : T_DIM, ra, ICON_MIX);
        }
        return;
    }
    if (home_life()) {                                  /* (V10.7.34) HOME's LIFE; (v1.3b6) JIANT FM's FILTER TIMBRE STEREO FX
                                                         * (life.c), a knob at 0 dim (it does nothing) */
        for (c = 0; c < 4u; c++) {
            fmt_int(val, life_v[c]);
            draw_column(c, LIFE_NM[c], val, "%", !life_v[c] ? T_DIM : VAL(c), life_v[c] * 10,
                        c == 0u ? ICON_CUTOFF : c == 1u ? ICON_SHAPE : c == 2u ? ICON_PAN : ICON_REVERB);
        }
        return;
    }
#if FELUCCA_VIS
    if (home_vis()) {                                   /* (visgen) HOME > VIS: MIX DEFORM PALETTE REACT (ui_vis.c) */
        vis_cols(val);
        return;
    }
#endif
    if (home_tracks()) {                                /* (V10.7.34) HOME > TRACKS: the track (KNOB 1), its LEVEL PAN REV */
        const track_t *t = TSEL;
        val[0] = 'T'; val[1] = (char)('1' + song.sel % NTRK); val[2] = 0;
        hot_text_column(0, "TRACK", val);
        for (c = 1; c < 4u; c++) {
            const param_desc_t *d = &TP[TK_ID[c]];
            card_mot_of(&t->p[TK_ID[c]]);
            pf_column(c, d->label, d, t->p[TK_ID[c]], c == 1u && t->p[P_MUTE] ? T_DIM : VAL(c), param_icon(d, t->p[TK_ID[c]]));
        }
        return;
    }
    if (ui.home) {                                      /* (V10.7.24) HOME's SCOPE: FILTER SPACE DRIVE DUCK (ui.c HS_ID) */
        int32_t sp = home_space();
        djf_format(song.g[G_DJF], val, &unit);
        card_mot_next = (uint8_t)motion_djf_any();
        card_curve_next = (int16_t)(song.g[G_DJF] + 256);
        draw_column(0, "FILTER", val, unit, VAL(0u), RATIO(&GP[G_DJF], song.g[G_DJF]), ICON_AUTO);
        fmt_int(val, sp * 100 / 127);
        draw_column(1, "SPACE", val, "%", VAL(1u), sp * 1000 / 127, ICON_REVERB);
        for (c = 2; c < 4u; c++) {
            const param_desc_t *d = &GP[HS_ID[c]];
            param_format(d, song.g[HS_ID[c]], val, &unit);
            draw_column(c, c == 2u ? "CLIP" : "DUCK", val, unit, VAL(c), RATIO(d, song.g[HS_ID[c]]), c == 2u ? ICON_DRIVE : ICON_LEVEL);
        }
        return;
    }
    if (cur_page()->graph == GR_SWARM) {               /* (V10.6z6) EDIT > SWARM, SWARM 2 (ui_dx.c) */
        sw_ui_cards(cur_page());                       /* (behind bt_hw_seg(): the second segment's) */
        return;
    }
    if (cur_page()->graph == GR_FOCUS) {               /* (0.8.5) EDIT > FOCUS: PARAM, its value, SRC, AMT */
        uint32_t k = focus_k();
        int32_t j = focus_slot(k);
        int16_t *vp = &TSEL->p[P_E0 + k];
        const param_desc_t *d = track_desc(TSEL, P_E0 + k);
        param_format(d, *vp, val, &unit);
        hot_gauge_column(0, "KNOB", d->label, (int32_t)k * 1000 / 7);
        card_mot_of(vp);
        draw_column(1, d->label, val, unit, VAL(1u), RATIO(d, enum_rank(d, *vp)), ICON_NONE);
        text_column(2, "SRC", j < 0 ? "OFF" : PN_AT(N_MSRC, clamp(TSEL->p[P_M1SRC + 3u * (uint32_t)j], 0, MS_N - 1)), j < 0 ? T_DIM : VAL(2u));
        if (j < 0)
            text_column(3, "AMT", "--", T_DIM);
        else {
            const param_desc_t *da = track_desc(TSEL, P_M1AMT + 3u * (uint32_t)j);
            int16_t a = TSEL->p[P_M1AMT + 3u * (uint32_t)j];
            pf_column(3, "AMT", da, a, a ? VAL(3u) : T_DIM, ICON_NONE);
        }
        return;
    }
    if (STAGE_PAGE(cur_page())) {               /* (0.8.5) ENV > STAGE: the stage, its value (codex/coherence: LOOP
                                                         * on ENV DEST alone) */
        uint32_t id = P_ATK + (ui.stage & 3u);
        int16_t *vp = &TSEL->p[id];
        hot_gauge_column(0, "STAGE", TP[id].label, (int32_t)(ui.stage & 3u) * 1000 / 3);
        card_mot_of(vp);
        pf_column(1, TP[id].label, &TP[id], *vp, VAL(1u), ICON_NONE);
        empty_column(2);
        text_column(3, "", "", T_DIM);
        return;
    }
    if (cur_page()->graph == GR_DXSND) {               /* EDIT > SOUND (ui_dx.c) */
        dx_cards(cur_page());
        return;
    }
    if (SONG_PARTS(cur_page())) {                      /* (V10.7.32) PARTS (CLIPS' grid): TRACK (ALL: the parts' heads), PART,
                                                         * the part's ROW in the song, the STATE (LOCK JAM OVER) */
        uint32_t s = ui.part & 3u, r = ui.song_row;
        if (ui.part & PART_CELL) { val[0] = 'T'; val[1] = (char)('1' + song.sel % NTRK); val[2] = 0; }
        else str_cpy(val, "ALL", sizeof val);
        hot_text_column(0, "TRACK", val);
        val[0] = (char)('A' + s); val[1] = 0;
        text_column(1, "PART", val, VAL(1u));
        if (r < chain_config.count && chain_config.row[r].slot == s) fmt_frac(val, (int32_t)r + 1, (int32_t)chain_config.count);
        else str_cpy(val, "--", sizeof val);
        text_column(2, "ROW", val, val[0] != '-' ? VAL(2u) : T_DIM);
        text_column(3, "STATE", str_nth("LOCK\0JAM\0OVER\0OVER \x85", live.pst + (live.pst == PST_OVER && fm1_ms - pst_t < 800u)), VAL(3u));   /* (OVER: a
                                                         * mark as it stores, song_main.c pst_store) */
        return;
    }
    if (SONG_TRK(cur_page())) {                        /* (V10.6o) TIMELINE: ROW, PART, BARS, the ALGORITHM track's VAR */
        uint32_t row = ui.song_row < chain_config.count ? ui.song_row : chain_config.count - 1u, v;
        if (!chain_config.count) {
            hot_text_column(0, "ROW", "--");
            empty_column(1); empty_column(2); empty_column(3);
            return;
        }
        fmt_frac(val, (int32_t)row + 1, (int32_t)chain_config.count);
        hot_text_column(0, "ROW", val);
        val[0] = (char)('A' + (chain_config.row[row].slot & 3u)); val[1] = 0;
        text_column(1, "PART", val, VAL(1u));
        fmt_int(val, chain_config.row[row].bars);
        text_column(2, "BARS", val, VAL(2u));
        v = row_var(row, song.sel % NTRK);
        val[0] = 'T'; val[1] = (char)('1' + song.sel % NTRK); str_cpy(val + 2, " VAR", 5);
        text_column(3, val, str_nth(RV_NAME, v < RV_N ? v : 0), v ? VAL(3u) : T_DIM);
        return;
    }
    if (cur_page()->graph == GR_SONG) {
        uint32_t row = ui.song_row < CHAIN_ROWS ? ui.song_row : CHAIN_ROWS - 1u;
        int used = row < chain_config.count;
        if (ui.song_row >= song_end_row()) {            /* (0.6.22) the song's END: STOP / x2 .. x8 / LOOP */
            uint32_t e = SONG_END(&chain_config);
            hot_text_column(0, "ROW", "END");
            if (e == SONG_FOREVER) str_cpy(val, "LOOP", sizeof val);
            else if (e >= 2u) { val[0] = 'x'; fmt_int(val + 1, (int32_t)e); }
            else str_cpy(val, "STOP", sizeof val);
            hot_text_column(1, "END", val);
            empty_column(2);
            empty_column(3);
            return;
        }
        if (row == chain_config.count) str_cpy(val, "ADD", sizeof val);
        else {                                          /* (0.8.5, the mock-up: "2/6") */
            fmt_frac(val, (int32_t)row + 1, (int32_t)chain_config.count);
        }
        hot_text_column(0, "ROW", val);
        if (used) { val[0] = (char)('A' + chain_config.row[row].slot); val[1] = 0; }
        else str_cpy(val, "--", sizeof val);
        text_column(1, "PART", val, used ? VAL(1u) : T_DIM);
        if (used) fmt_int(val, chain_config.row[row].bars);
        else str_cpy(val, "--", sizeof val);
        text_column(2, "BARS", val, used ? VAL(2u) : T_DIM);
        text_column(3, "SCENE", used && song_idx.scene[song_cur][row].on ? "ON" : "--", used && song_idx.scene[song_cur][row].on ? VAL(3u) : T_DIM);   /* (JIANT) */
        return;
    }
    if (cur_page()->graph == GR_SHAPE) {               /* (0.6.85) STRETCH REPEAT NUDGE; (0.6.92) ROTATE, done on the turn */
        int32_t k = shp_k(), r = (int32_t)shp_rep(), ofs = TSEL->p[P_SOFS];
        val[0] = k > 0 ? 'x' : '/';
        fmt_int(val + 1, k > 0 ? k : -k);
        gauge_column(0, "STRETCH", val, k != 1 ? VAL(0u) : T_DIM, (int32_t)shp_i * 1000 / 14);
        if (r == 1) str_cpy(val, "OFF", sizeof val);
        else if (r) { val[0] = 'x'; fmt_int(val + 1, r); }
        else str_cpy(val, "TO 64", sizeof val);
        gauge_column(1, "REPEAT", val, r != 1 ? VAL(1u) : T_DIM, (int32_t)shp_r * 1000 / 8);
        if (ndg_step == 2u) {                            /* (V10.7.4) the cursor step moved by steps */
            val[0] = 'S'; fmt_int(val + 1, (int32_t)(ui.cursor % NSTEP) + 1);
            text_column(2, "NUDGE", val, T_REC);
        } else if (ndg_step) {                           /* (V10.25) red: the cursor step's MICRO (64ths) */
            int32_t m = ST_MICRO(&TSEL->step[ui.cursor % NSTEP]);
            val[0] = m > 0 ? '+' : 0;
            fmt_int(val + (m > 0), m);
            text_column(2, "NUDGE", val, T_REC);
        } else
            text_column(2, "NUDGE", "< >", T_THEME);   /* blue: the whole sequence by steps */
        val[0] = ofs > 0 ? '+' : 0;
        fmt_int(val + (ofs > 0), ofs);
        card_mot_of(&TSEL->p[P_SOFS]);
        draw_column(3, "ROTATE", val, "ST", ofs ? VAL(3u) : T_DIM, (ofs + 32) * 1000 / 64, ICON_ORDER);
        return;
    }
    if (cur_page()->graph == GR_FUGUE) {               /* (0.6.52) HEAD RATE DIR INTERVAL */
        const fg_set_t *f = &fg_set[song.sel % NTRK][fg_ui % FG_HEADS];
        fmt_int(val, (int32_t)(fg_ui % FG_HEADS) + 2);
        hot_gauge_column(0, "HEAD", val, (int32_t)(fg_ui % FG_HEADS) * 500);
        gauge_column(1, "RATE", str_nth(N_FGRATE, f->rate % FG_NRATE), f->rate ? VAL(1u) : T_DIM, (int32_t)f->rate * 1000 / (FG_NRATE - 1));
        gauge_column(2, "DIR", N_FGDIR[f->dir & 3u], f->rate ? VAL(2u) : T_DIM, (int32_t)(f->dir & 3u) * 333);
        val[0] = f->ivl > 0 ? '+' : 0;
        fmt_int(val + (f->ivl > 0), f->ivl);
        draw_column(3, "INTVL", val, "DEG", f->rate ? VAL(3u) : T_DIM, (int32_t)(f->ivl + 14) * 1000 / 28, ICON_PITCH);
        return;
    }
    if (cur_page()->graph == GR_GCOMP || cur_page()->graph == GR_COMP) {
        comp_columns();
        return;
    }
    if (cur_page()->graph == GR_PUNCH) {               /* (BYTE) GLO > PUNCH SEQ: ROW, its EFFECT, LEN, RES */
        uint32_t r = psq_row % PSQ_ROWS;
        fmt_int(val, (int32_t)r + 1);
        hot_text_column(0, "ROW", val);
        hot_text_column(1, "EFFECT", str_nth(PSQ_NM, psq.fx[r] % PSQ_NFX));
        fmt_int(val, clamp(psq.len, 4, 16));
        hot_unit_column(2, "LEN", val, "ST");
        hot_text_column(3, "RES", PSQ_RESN[psq.res & 3u]);
        return;
    }
    if (cur_page()->graph == GR_CHANCE) {              /* STEP CHANCE RATCH: the cursor step's, of all of it */
        const step_t *cs = &TSEL->step[ui.cursor];
        int rplays = cs->time == ST_NOTE && (cs->n || cs->hit);   /* RATCH does nothing on a REST, a TIE, empty: DIM */
        fmt_int(val, (int32_t)ui.cursor + 1);
        hot_text_column(0, "STEP", val);
        fmt_int(val, (int32_t)step_chance(&TSEL->step[ui.cursor]));
        hot_unit_column(1, "CHANCE", val, "%");   /* the die */
        val[0] = 'x';                                  /* x1 .. x4 */
        val[1] = (char)('0' + step_ratchet(&TSEL->step[ui.cursor]));
        val[2] = 0;
        text_column(2, "RATCHET", val, rplays ? VAL(2u) : T_DIM);
        empty_column(3);
        return;
    }
    if (cur_page()->graph == GR_EVENTS) {              /* LOCKS (ui_events.c): ROW STEP PARAM VALUE; (V10.7.32) its top
                                                         * row: ROW ALL, PLAY (KNOB 2), how many LOCK, how many REC */
        const track_t *t = TSEL;
        uint8_t idx[MOTION_MAX];
        uint32_t n = ev_rows(idx), r = ev_row(n), step, id;
        int16_t v;
        char nm[12];
        const param_desc_t *d;
        if (ui.ev_top) {
            uint32_t nl = motion_lock_count(t);
            hot_text_column(0, "ROW", "ALL");
            text_column(1, "PLAY", motion_enabled(t) ? "ON" : "OFF", VAL(1u));
            fmt_int(val, (int32_t)nl);
            text_column(2, "LOCK", val, nl ? T_TEXT : T_DIM);
            fmt_int(val, (int32_t)(n - nl));
            text_column(3, "REC", val, n - nl ? T_TEXT : T_DIM);
            return;
        }
        if (r < n) {
            const motion_event_t *e = &motion.event[idx[r]];
            fmt_frac(val, (int32_t)r + 1, (int32_t)n);
            step = MOTION_STEP(e);
            id = MOTION_ID(e);
            v = MOTION_VAL(e);
        } else {
            ev_fix();
            str_cpy(val, "ADD", sizeof val);
            step = ui.ev_step;
            id = ui.ev_id;
            v = id < P_COUNT ? motion_base_value(t, id) : 0;
        }
        hot_text_column(0, "ROW", val);
        fmt_int(val, (int32_t)step + 1);
        text_column(1, "STEP", val, r < n || step < (uint32_t)t->p[P_SLEN] ? VAL(1u) : T_DIM);
        if ((id >= P_COUNT && id != MOT_DJF) || !ev_id_ok(t, id)) {
            text_column(2, "PARAM", "--", T_DIM);
            text_column(3, "VALUE", "--", T_DIM);
            return;
        }
        ev_name(t, id, nm);
        hot_text_column(2, "PARAM", nm);
        d = track_desc(t, id);
        param_format(d, v, val, &unit);
        draw_column(3, r == n ? "VALUE" : (motion.event[idx[r]].param & MOTION_LOCK) ? "LOCK" : MOTION_RAMP(&motion.event[idx[r]]) ? "RAMP" : "REC", val, unit,
                    r < n ? VAL(3u) : T_DIM, RATIO(d, enum_rank(d, v)), param_icon(d, v));
        return;
    }
    if (cur_page()->graph == GR_TOOLS) {                 /* (V10.24) KNOB 1 the scope, KNOB 2 the action; OCT+ held */
        static const char *const SC[5] = {"PROJECT", "TRACK", "SOUND", "SONG", "SYSTEM"};
        static const char *const AC[6] = {"CLEAR", "CLEAR", "INIT", "DEL ROW", "CLEAR", "CPU"};
        uint32_t a = ui.act ? ui.act - 1u : 0u;
        text_column(0, "TARGET", ui.act ? SC[TL_SC[a]] : "--", ui.act ? VAL(0u) : T_DIM);   /* (codex/coherence: was SCOPE,
                                                         * MENU's oscilloscope) */
        text_column(1, "ACTION", ui.act ? AC[a] : "--", ui.act ? VAL(1u) : T_DIM);
        empty_column(2);
        text_column(3, "DO", "OCT+", ui.act && act_ready() ? T_ACCENT : T_DIM);
        return;
    }
    if (cur_page()->scope == SC_TRK) {                 /* LEVEL PAN MUTE of the selected track, the tempo */
        const track_t *t = TSEL;
        uint32_t lvl = trk_level(song.sel);
        param_format(&TP[P_LEVEL], (int32_t)lvl, val, &unit);   /* (0: OFF) */
        card_mot_of(&TSEL->p[P_LEVEL]);
        draw_column(0, "LEVEL", val, unit, lvl && !t->p[P_MUTE] ? VAL(0u) : T_DIM, (int32_t)lvl * 1000 / 127, ICON_AUTO);
        card_mot_of(&TSEL->p[P_PAN]);
        pf_column(1, "PAN", &TP[P_PAN], t->p[P_PAN], VAL(1u), param_icon(&TP[P_PAN], t->p[P_PAN]));
        pf_column(2, "MUTE", &TP[P_MUTE], t->p[P_MUTE], t->p[P_MUTE] ? T_ACCENT : VAL(2u), ICON_AUTO);   /* (codex/coherence: was
                                                         * REV, SENDS' beside it) */
        pf_column(3, GP[G_SWING].label, &GP[G_SWING], song.g[G_SWING], VAL(3u), ICON_AUTO);   /* (V10.7.33) KNOB 4 G.SWING (the
                                                         * tempo: HOME held + PRESETS, HOME > MACROS shows it) */
        return;
    }
    if (cur_page()->graph == GR_BROWSE) {              /* (V10.7.33) PRESETS' list: TRACK, the engine picked, SOURCE, TYPE */
        uint32_t total, k, e = preset_at(pl_at(&total), &k);
        val[0] = 'T';
        val[1] = (char)('1' + song.sel % NTRK);
        val[2] = 0;
        hot_text_column(0, "TRACK", val);
        hot_text_column(1, "ENG", !total ? "--" : e == NENGINES ? "USER" : ENGINES[e]->name);
        hot_text_column(2, "SOURCE", N_PLSRC[pl_src()]);
        hot_text_column(3, "TYPE", pl_src() == 1u ? "--" : pl_cat() ? N_LIST[pl_cat() + 2u] : N_LIST[0]);
        return;
    }
    if (cur_page()->graph == GR_PATS) {                  /* PAT, then LOAD (a GO button) */
        uint32_t n = pat_count(), k = pat_pick();
        char tag[4], nm[13];
        pat_label(k, tag, nm);
        hot_gauge_column(0, "PAT", tag, (int32_t)k * 1000 / (int32_t)(n > 1u ? n - 1u : 1u));
        draw_act_column(1, "LOAD", T_THEME, ICON_AUTO);
        empty_column(2);
        empty_column(3);
        return;
    }
    if(cur_page()->graph==GR_TRACKGEN) {trackgen_cards();return;}
    if (SPLIT_PAGE(cur_page())) {
        static const char *const labels[8] = {"SPLIT", "LOW TRK", "HIGH TRK", "KEY CUT", "LOW OCT", "HIGH OCT", "MIDI CH", "MIDI CUT"};
        for (uint32_t c = 0; c < 4; c++) {
            uint32_t x = (cur_page()->graph == GR_SPLIT2 ? 4u : 0u) + c, f = split_field(c);
            int32_t v = split_value(f) + (f == 1u || f == 2u || f == 3u || f == 6u);
            fmt_int(val, v);
            hot_text_column(c, labels[x], f ? val : split_cfg[0] ? "ON" : "OFF");
        }
        return;
    }
    if (FIT_PAGE(cur_page())) {                        /* (codex/coherence) RHYTHM: SPAN FIT (LEN DIV: LENGTH's) */
        fmt_int(val, (int32_t)fit_span(TSEL));
        hot_gauge_column(0, "SPAN", val, (int32_t)(fit_span(TSEL) - 1u) * 1000 / 63);
        hot_text_column(1, "FIT", TSEL->seq_fit & 128u ? "ON" : "OFF");
        empty_column(2);
        empty_column(3);
        return;
    }
    if (cur_page()->graph == GR_SLOTS) {                 /* (0.6.12) PROJECT, PART A-D, then LOAD ERASE SAVE (as USER) */
        uint32_t k = (uint32_t)song.g[G_SLOT] - 1u;
        int used = graph_project_used(k);
        if (save_level() == SV_PROJ) {                   /* (0.8.5) SAVE > PROJECT's PART SLOTS: PART, its NAME */
            val[0] = (char)('A' + (k & 3u)); val[1] = 0;
            hot_gauge_column(0, "PART", val, (int32_t)(k & 3u) * 1000 / 3);
            draw_act_column(2, "ERASE", used ? T_THEME : T_DIM, ICON_AUTO);   /* (V10.17; the name: the card) */
        } else {
            fmt_int(val, (int32_t)song_save_target + 1);
            hot_gauge_column(0, "PROJECT", val, (int32_t)song_save_target * 1000 / (int32_t)(NSONG - 1u));
            draw_act_column(2, "ERASE", T_THEME, ICON_AUTO);
        }
        draw_act_column(1, "LOAD", used || (save_level() == SV_LIB && (song_draft || song_save_target != song_cur)) ? T_THEME : T_DIM, ICON_AUTO);
        draw_act_column(3, "SAVE", T_THEME, ICON_AUTO);
        return;
    }
    if (cur_page()->graph == GR_USER) {                  /* SLOT, then three GO buttons */
        int used = up_used(ui.uslot);
        up_slot_label(val, ui.uslot);
        hot_gauge_column(0, "SLOT", val, (int32_t)ui.uslot * 1000 / (int32_t)(UP_SLOTS - 1u));
        draw_act_column(1, "LOAD", used ? T_THEME : T_DIM, ICON_AUTO);
        draw_act_column(2, "ERASE", used ? T_THEME : T_DIM, ICON_AUTO);
        draw_act_column(3, "SAVE", T_THEME, ICON_AUTO);
        return;
    }
    if (cur_page()->graph == GR_SLPIT) {                 /* (JIANT 0.6.3) STEP, its PIT, LEN, QNT */
        uint32_t id = G_SLP0 + (sl_ui_step & 15u);
        fmt_int(val, (int32_t)sl_ui_step + 1);
        draw_column(0, "STEP", val, "/16", sl_ui_step < (uint32_t)song.g[G_SLPLEN] ? VAL(0u) : T_DIM,
                    (int32_t)sl_ui_step * 1000 / 15, ICON_AUTO);
        pf_column(1, "PITCH", &GP[id], song.g[id], song.g[id] ? VAL(1u) : T_DIM, ICON_AUTO);
        pf_column(2, "LEN", &GP[G_SLPLEN], song.g[G_SLPLEN], VAL(2u), ICON_AUTO);
        param_format(&GP[G_SLPQ], song.g[G_SLPQ], val, &unit);
        hot_unit_column(3, "QUANT", val, unit);
        return;
    }
    if (cur_page()->graph == GR_MSEQ) {                  /* (JIANT) STEP, its LVL, LEN, SLEW */
        const track_t *t = TSEL;
        uint32_t id = P_MS0 + (ms_ui_step & 15u);
        fmt_int(val, (int32_t)ms_ui_step + 1);
        draw_column(0, "STEP", val, "/16", ms_ui_step < (uint32_t)t->p[P_MSLEN] ? VAL(0u) : T_DIM,
                    (int32_t)ms_ui_step * 1000 / 15, ICON_AUTO);
        uint32_t ws = cur_page()->fam == FAM_EDIT;      /* (waveframes) WAVE's WSEQ: the lane's levels as frames */
        pf_column(1, ws ? "FRAME" : "LEVEL", &TP[id], t->p[id], VAL(1u), ICON_LEVEL);
        pf_column(2, "LEN", &TP[P_MSLEN], t->p[P_MSLEN], VAL(2u), ICON_AUTO);
        pf_column(3, ws ? "GLIDE" : "SLEW", &TP[P_MSSLW], t->p[P_MSSLW], t->p[P_MSSLW] ? VAL(3u) : T_DIM, ICON_GLIDE);
        return;
    }
    if (cur_page()->graph == GR_MOD) {                   /* SLOT, then that slot's SRC DST AMT */
        const track_t *t = TSEL;
        uint32_t id = P_M1SRC + 3u * mod_ui_slot;
        int32_t s = t->p[id], d = t->p[id + 1u], a = t->p[id + 2u];
        fmt_int(val, (int32_t)mod_ui_slot + 1);
        draw_column(0, "SLOT", val, "/4", VAL(0u), (int32_t)mod_ui_slot * 1000 / 3, mod_src_icon(MS_OFF));   /* (the mod icon) */
        text_column(1, "SRC", PN_AT(N_MSRC, clamp(s, 0, MS_N - 1)), s ? VAL(1u) : T_DIM);
        text_column(2, mod_dst_scope(t, d) == 'M' ? "MASTER" : mod_dst_scope(t, d) == 'V' ? "VOICE" : "TRACK", mod_dst_name(t, d), d ? VAL(2u) : T_DIM);
        pf_column(3, "AMT", &TP[id + 2u], a, a ? VAL(3u) : T_DIM, mod_src_icon(MS_OFF));
        return;
    }
    if (cur_page()->graph == GR_ROLL && lock_held()) {   /* a step held: what KNOB 1..4 lock (ui_input.c lock_turn) */
        uint64_t held = lock_held();
        uint32_t st = 0;
        while (!((held >> st) & 1u))
            st++;                                       /* (the first step held: its values) */
        for (c = 0; c < 4u; c++) {
            uint32_t id = lock_id(c);
            const param_desc_t *d;
            int16_t v;
            int on;
            if (id == 0xFFu) {
                empty_column(c);
                continue;
            }
            d = track_desc(TSEL, id);
            on = motion_lock_get(TSEL, st, id, &v);
            if (!on)
                v = motion_base_value(TSEL, id);      /* not locked: the sound's own, DIM */
            param_format(d, v, val, &unit);
            draw_column(c, d->label, val, unit, on ? VAL(c) : T_DIM, RATIO(d, enum_rank(d, v)), param_icon(d, v));
        }
        return;
    }
    if (cur_page()->scope == SC_STEP && kit_grid(TSEL)) {   /* the grid: STEP LANE HIT ACC */
        const step_t *st = &seq_steps(TSEL)[ui.cursor];
        uint32_t b = 1u << ui.lane, on = (step_lanes_of(TSEL,st) & b) != 0u, ac = (step_accents_of(TSEL,st) & b) != 0u;
        char sn[8], sl[8];
        fmt_int(sn, (int32_t)ui.cursor + 1);
        str_cpy(sl, "/", 8);
        fmt_int(sl + 1, TSEL->p[P_SLEN]);
        hot_unit_column(0, "STEP", sn, sl);
        hot_text_column(1, "LANE", drum_lane_name(TSEL, ui.lane));
        text_column(2, "HIT", str_nth(GRID_HIT, grid_hit_of(st, ui.lane)), on ? VAL(2u) : T_DIM);   /* (0.8.5: its mode) */
        text_column(3, "ACC", ac ? "ON" : "--", ac ? VAL(3u) : T_DIM);
        return;
    }
    if (cur_page()->scope == SC_STEP && cur_page()->id[0] == 4u) {   /* (0.6.81) SEQ > NOTE: FOCUS PITCH MOVE; (0.6.92) MICRO
                                                         * (the step off the grid, 0.6.88's TIMING; on a kit: STEP and MICRO) */
        const step_t *st = &seq_steps(TSEL)[ui.cursor];
        uint32_t kit = kit_grid(TSEL), on = st->time == ST_NOTE && (kit ? st->hit != 0u : st->n != 0u);
        uint32_t f = on && !kit && ui.pr_focus <= st->n ? ui.pr_focus : 0u;
        int32_t m = ST_MICRO(st);
        char fo[8], pn[8], sn[8], mo[10];
        if (!f) str_cpy(fo, on && !kit && st->n > 1u ? "CHORD" : "ALL", 8);
        else { str_cpy(fo, "NOTE ", 8); fmt_int(fo + 5, (int32_t)f); }
        if (on && !kit) note_name(pn, st->note[f ? f - 1u : 0u]); else str_cpy(pn, "--", 8);
        fmt_int(sn, (int32_t)ui.cursor + 1);
        if (!m) str_cpy(mo, on ? "GRID" : "--", sizeof mo);
        else { mo[0] = m < 0 ? '-' : '+'; fmt_int(mo + 1, m < 0 ? -m : m); str_cat(mo, "/64", 4); }   /* (0.9.1) */
        if (kit) hot_text_column(0, "STEP", sn);
        else text_column(0, "FOCUS", fo, on ? VAL(0u) : T_DIM);
        text_column(1, "PITCH", pn, on && !kit ? VAL(1u) : T_DIM);
        unit_column(2, "MOVE", kit ? "--" : sn, kit ? "" : "<>", on && !kit ? VAL(2u) : T_DIM);
        gauge_column(3, "MICRO", mo, on && m ? VAL(3u) : T_DIM, on ? (m - MICRO_MIN) * 1000 / (MICRO_MAX - MICRO_MIN) : -1);
        return;
    }
    if (cur_page()->scope == SC_STEP) {
        static const char TIME_N[] = "NOTE\0TIE\0REST";   /* (str_nth: a text each, no pointer each) */
        const step_t *st = &seq_steps(TSEL)[ui.cursor];
        char u[8];
        uint32_t cnt = st->n, first = st->note[0], l;
        for (l = NLANE; l-- > 0;)                         /* (lane hits count as their notes) */
            if ((st->hit >> l) & 1u) {
                cnt++;
                if (!st->n)
                    first = DRUM_LANE_NOTE[l];
            }
        if (cnt) {
            note_name(val, first);
            u[0] = 0;
            if (cnt > 1) {
                str_cpy(u, "+", 8);
                fmt_int(u + 1, (int32_t)cnt - 1);
            }
        } else {
            str_cpy(val, "--", 12);
            u[0] = 0;
        }
        {
            static const char FLAG_N[] = "-\0" "ACC\0SLD\0" "A+S";   /* (str_nth: a text each, no pointer each) */
            char sn[8], sl[8], tv[8];
            uint32_t nl = st->time == ST_NOTE && st->n ? note_len(TSEL, ui.cursor, (uint32_t)clamp(TSEL->p[P_SLEN], 1, NSTEP)) : 1u;
            fmt_int(sn, (int32_t)ui.cursor + 1);
            str_cpy(sl, "/", 8);
            fmt_int(sl + 1, TSEL->p[P_SLEN]);
            if (nl > 1u) fmt_int(tv, (int32_t)nl);            /* (0.8.4) a NOTE's length: 3 ST (NOTE: one step) */
            else str_cpy(tv, str_nth(TIME_N, st->time % 3u), sizeof tv);
            hot_unit_column(0, "STEP", sn, sl);
            unit_column(1, "NOTE", val, u, step_on(st) ? VAL(1u) : T_DIM);
            hot_unit_column(2, "TIME", tv, nl > 1u ? "ST" : "");
            {   /* (V10.8) VEL, past 127 the flags */
                uint32_t f = (st->flags & SF_ACCENT ? 1u : 0u) | (st->flags & SF_SLIDE ? 2u : 0u);
                char vv[8];
                if (f) str_cpy(vv, str_nth(FLAG_N, f), sizeof vv); else fmt_int(vv, st->vel ? st->vel : 96);
                hot_text_column(3, "VEL", vv);
            }
        }
        return;
    }
    for (c = 0; c < 4u; c++) {
        static const char *const BUS_CARD[4] = {"DLY", "REV", "CHO", "SLC"};   /* (codex/coherence) FX > BUSES: each card its
                                                         * bus (DLY MIX, REV SIZE, CHO DEPTH, SLC DEPTH), as the tabs */
        int16_t *vp;
        const param_desc_t *d = page_desc(cur_page(), c, &vp);
        if (c == 0u && BAR_PAGE(cur_page())) {          /* (0.9.2) SEQ > BAR: KNOB 1 the bar ("2/4") */
            uint32_t nb = ((uint32_t)clamp(TSEL->p[P_SLEN], 1, NSTEP) + 15u) / 16u;
            char u[4] = "/1";
            fmt_int(val, (int32_t)ui.bank + 1);
            u[1] = (char)('0' + nb);
            draw_column(0, "BAR", val, u, VAL(0u), nb > 1u ? (int32_t)ui.bank * 1000 / (int32_t)(nb - 1u) : 0, ICON_X_PATTERN);
            continue;
        }
        if (!d || !d->label || d->label[0] == '-') {
            empty_column(c);
            continue;
        }
        if (cur_page()->id[c] == G_MIDI && cur_page()->scope == SC_GLOBAL) {
            if (c == 2u) {                               /* (V10.37) KNOB 3: Bluetooth (MENU > SYSTEM > BT) */
                str_cpy(val, bt_vname(bt_get()), 12);
                unit_column(c, "BT", val, "", T_THEME);
                continue;
            }
            if (c) {                                     /* (0.9.9-snd8) SYSTEM 2's KNOB 2: the TRS messages come in */
                fmt_int(val, (int32_t)(um.msgs % 10000u));
                unit_column(c, "TRS IN", val, "MSG", T_THEME);
                continue;
            }
            str_cpy(val, !usb.up ? "OFF" : usb.config ? "MIDI" : usb.setups ? "ENUM" : usb.sof_seen ? "BUS" : "WAIT", 12);
            unit = "USB";
            unit_column(c, "USB", val, unit, T_THEME);
            continue;
        }
        if ((act_cols() >> c) & 1u) {
            draw_act_column(c, d->label, T_THEME, ICON_AUTO);
            continue;
        }
        if (cur_page()->id[c] == G_INFO && cur_page()->scope == SC_GLOBAL) {
            fmt_int(val, (int32_t)(song.cpu_q8 * 100u / 256u));
            unit = "%";
        } else {
            param_format(d, *vp, val, &unit);
            if (sys_load && cur_page()->scope == SC_GLOBAL &&   /* (0.6.29) LOAD LITE / ECO swaps it while it sounds */
                ((cur_page()->id[c] == G_RTYPE && REV_LITE[sys_load % 3u][*vp <= 4 ? *vp : 0] != *vp) ||
                 ((cur_page()->id[c] == G_DPIT || cur_page()->id[c] == G_DSPRY) && *vp)))
                unit = N_LOAD[LOAD_ECO - sys_load % 3u];
            if (sys_load == LOAD_ECO && cur_page()->scope == SC_TRACK && cur_page()->id[c] == P_CHOR && *vp)
                unit = "ECO";                           /* (0.6.30) no chorus: the send goes nowhere */
        }
        card_mot_of(vp);                                /* (a global: never) */
        draw_column(c, cur_page()->graph == GR_BUSES ? BUS_CARD[c] : d->label, val, unit, vp == &lphase_ui && TSEL->p[P_LPHASE] < 0 ? T_DIM : VAL(c), d->fmt == F_ENUM && d->max < 2 ? -1 : RATIO(d, enum_rank(d, *vp)),
                    param_icon(d, *vp));
    }
}


/* The power-on splash (main.c fm1_main, web/emu felucca_web.c): BYTE's ORBIT, below. Over SPL_WRITE + SPL_HOLD ms
 * (splash_write, main.c's splash loop; MENU > ANIM OFF: its last frame at once). In the saved palette (settings_init
 * before it). (UI phase 1: JIANT FM's logo, ui_signature.h and its pen, and the splash that wrote it, gone: the pixel
 * build drew ORBIT since JIANT BYTE; the logo's points are in assets/ui-art/signature/ for the FM tools) */
#define SPL_WRITE 800u                              /* ms: the signature written (was 900; 0.6.51: 600 -> 800) */
#define SPL_HOLD 2000u                              /* .. then shown whole, before the UI (was 1100; 0.6.51: 500 -> 900; the owner: the version readable, 2000) */
static const char *const SPLASH_LINES[] = {FELUCCA_VERSION, "by Juan Jiant"};
static uint8_t spl_anim;                            /* main.c: 1 = the splash to be played (splash_write) */
/* (JIANT BYTE, the owner's ORBIT) the power-on: HOME's sphere assembled point by point as it turns, the six tracks'
 * satellites flying in to their orbit (dotted) in their colours, the yellow reticle closing on it, JIANT BYTE typed
 * under it with a yellow cursor, then the version and the name in a yellow tag. Drawn in two strips of 120 rows.
 * ms: the time since the start (ANIM OFF: the last frame) */
#define SPL_END (SPL_WRITE + SPL_HOLD)
static int32_t spl_ease(int32_t t0, int32_t len, uint32_t ms)   /* 0..1024: a cubic ease-out from t0 over len ms */
{
    int32_t u = clamp(((int32_t)ms - t0) * 1024 / len, 0, 1024), v = 1024 - u;
    return 1024 - (int32_t)((int64_t)v * v * v >> 20);
}
static void pz_spl(uint32_t ms);                    /* (round 2, ui_poster.c) the splash the whole screen, with the segment */
static void spl_frame(uint32_t ms, uint32_t moving)
{
    enum { CX = 120, CY = 96, R = 52, NP = 160 };
    int32_t y0, i, rr = R + 18, n = NP * spl_ease(0, 800, ms) >> 10;
    uint32_t ph = ms * 73u / 1000u * 159u;                 /* (a turn in ~5.6 s: 65536 a turn) */
    (void)moving;
    if (ly_en_ok) {                                         /* (the segment checked and this build's: main.c) */
        pz_spl(ms);
        lcd_sync();
        return;
    }
    for (y0 = 0; y0 < 240; y0 += 120) CV_BANDS(240, 120, T_BG) {   /* (devcpu3: each in two bands) */
        cv_oy = -y0;
        for (i = 0; i < NP; i++) {                       /* the sphere: a Fibonacci lattice, the near side bright */
            int32_t z = 1024 - (2 * i + 1) * 1024 / NP, rxy = (int32_t)form_isqrt((uint32_t)(1048576 - z * z));
            uint32_t lo = (uint32_t)i * 25033u + ph;
            int32_t x = R * rxy / 1024 * og_cos(lo) >> 15, d = og_sin(lo), y = -R * z / 1024 * 92 / 100;
            if (i >= n) continue;
            if (d > 0) cv_rect(CX + x, CY + y, 2, 2, T_MID);
            else cv_pset(CX + x, CY + y, ux_mix(T_BG, T_MID, 45));
        }
        for (i = 0; i < 64; i += 2)                      /* the orbit, dotted */
            cv_pset(CX + (rr * og_cos((uint32_t)i * 1024u) >> 15), CY + (rr * 35 / 100 * og_sin((uint32_t)i * 1024u) >> 15), T_DIM);
        for (i = 0; i < 6; i++) {                        /* the six, flying in */
            int32_t p = spl_ease(500 + i * 70, 600, ms), r = rr + (1024 - p) * 120 / 1024;
            uint32_t a = (uint32_t)i * 65536u / 6u + ph * 14u / 10u;
            if (p <= 0) continue;
            cv_rect(CX + (r * og_cos(a) >> 15) - 2, CY + (r * 35 / 100 * og_sin(a) >> 15) - 2, 5, 5, TRK_COL[i]);
        }
        {   /* the reticle, closing */
            int32_t q = spl_ease(1100, 300, ms), sz = 70 - 30 * q / 1024, k;
            if (q > 0)
                for (k = 0; k < 4; k++) {
                    int32_t sx = k & 1 ? 1 : -1, sy = k & 2 ? 1 : -1, x = CX + sx * sz, y = CY + sy * sz;
                    cv_rect(sx < 0 ? x : x - 7, y, 8, 1, HUD_YE);
                    cv_rect(x, sy < 0 ? y : y - 7, 1, 8, HUD_YE);
                }
        }
        if (y0) {
            static const char NM[] = "JIANT BYTE";
            char b[12];
            int32_t nc = (int32_t)(sizeof NM - 1) * spl_ease(1150, 400, ms) / 1024, w = text_w(&AF_L, NM), x = (240 - w) / 2, k;
            for (k = 0; k < nc; k++) b[k] = NM[k];
            b[nc] = 0;
            if (nc) cv_text(x, 170 - AF_L_CAP_Y, &AF_L, b, T_TEXT);
            if (ms >= 1150u && nc < (int32_t)sizeof NM - 1)
                cv_rect(x + (nc ? text_w(&AF_L, b) : 0) + 2, 168, 3, AF_L_CAP_H + 4, HUD_YE);
            if (ms >= 1500u) {                           /* the version, the name: a yellow tag */
                char t[40];
                str_cpy(t, SPLASH_LINES[0], sizeof t);
                str_cat(t, " \xB7 ", sizeof t - str_len(t));
                str_cat(t, SPLASH_LINES[1], sizeof t - str_len(t));
                w = text_w(&AF_X, t) + 6;
                cv_rect((240 - w) / 2, 200, w, 12, HUD_YE);
                cv_text_on((240 - w) / 2 + 3, 201 + 1 - AF_X_CAP_Y, &AF_X, t, 0x0000u, HUD_YE);
            }
        }
        cv_oy = 0;
        cv_blit(0, (uint32_t)y0);
    }
    lcd_sync();
}
static void draw_splash(void)
{
    spl_frame(spl_anim && !(ui_prefs & PREF_ANIM_OFF) ? 0u : SPL_END, 0);
}
static void splash_write(uint32_t ms)
{
    if (!spl_anim || (ui_prefs & PREF_ANIM_OFF))
        return;
    spl_frame(ms < SPL_END ? ms : SPL_END, 1);
}

/* UPDATE MODE countdown (main.c: OCT- + OCT+ held): over everything, the menu and the dialogs too */
static void draw_uboot(void)
{
    static uint8_t shown;
    char d[4] = {(char)('0' + ui.uboot % 10u), 0, 0, 0};
    if (!ui.force && shown == ui.uboot)
        return;
    shown = ui.uboot;
    lcd_fill(0, H_HEAD, 240, 240 - H_HEAD, T_BG);
    ui.head_sig = ~0u;
    draw_text_box(0, 76, 240, &AF_M, "UPDATE MODE IN", T_TEXT, 1);
    draw_text_box(0, 102, 240, &AF_L, d, T_THEME, 1);
    {   /* the two keycaps held, and what letting go does */
        int32_t w = kc_w(KC_OCTDN) + 3 + kh_ink(KC_OCTUP, "LET GO TO CANCEL"), x = HALF_UP(240 - w);
        cv_begin(240, KC_H + 2, T_BG);
        GFX_HOOK_ALIGN(0, 0, 240, 0, AL_H | AL_N(3), "update-mode keys centred");
        x = cv_keycap(x, 1, KC_OCTDN, T_KEY, T_INK, T_BG) + 3;
        cv_key_hint(x, 1, KC_OCTUP, "LET GO TO CANCEL", 1, T_BG);
        cv_blit(0, 149);
        lcd_sync();
    }
    ui.force = 0;
}

/* (V10.7.22) the Bluetooth segment missing or another build's (ui.c seg_missing; GEN, the songs' saving, Bluetooth, USB
 * HOST need it): what to do, over the screen. At power-on (main.c: ui.segbox, full: the header down, a key or a knob
 * goes on) and on GEN instead of its cards (between its tabs and its foot) */
static void seg_screen(uint32_t full)
{
    lcd_fill(0, full ? H_HEAD : 42u, 240, full ? 240u - H_HEAD : LZ_FOOT_Y - 42u, T_BG);
    draw_text_box(0, 64, 240, &AF_S, SEG_MISS, T_ACCENT, 1);
    draw_text_box(0, 98, 240, &AF_S, "REINSTALL WITH THE", T_TEXT, 1);
    draw_text_box(0, 114, 240, &AF_S, "JIANT WEB INSTALLER:", T_TEXT, 1);
    draw_text_box(0, 140, 240, &AF_S, "juanjiant-bit.github.io", T_THEME, 1);   /* (v1.4.1: BYTE's installer, was JIANT */
    draw_text_box(0, 156, 240, &AF_S, "/JIANT-BYTE", T_THEME, 1);                /* FM's site) */
    if (full)
        draw_text_box(0, 190, 240, &AF_S, "ANY KEY: CONTINUE", T_TEXT, 1);
}

/* the count-in (seq.c, MENU > COUNT-IN; 1.1, Discussion #131): over the page until the sequencer starts. Its bar's four
 * beats counted down, 4 3 2 1, in four cells (the beat now filled THEME, those gone dim), with 2 BARS which bar it is;
 * PLAY stops it. Drawn again on each beat (seq.c's state; the header stays live) */
#define CI_Y 88                                       /* the cells: 4 x 48 px, 8 px apart, 72 tall */
#define CI_H 72
static __attribute__((noinline)) void draw_countin(void)
{
    static uint32_t shown;
    uint32_t total = cin_total, e = total - cin_left, j, sig = total * 64u + e + 1u;
    char sub[16];
    int full = ui.force || shown / 64u != total;       /* (0.9.0) a beat: its cells and the bar only (was the whole screen) */
    if (!ui.force && shown == sig)
        return;
    shown = sig;
    if (full) {                                       /* (round what it draws, not under it too) */
        const int16_t R[5][4] = {{0, 44, 240, AF_M.h}, {0, 66, 240, AF_S.h}, {12, CI_Y, 216, CI_H},
                                 {0, CI_Y + CI_H + 14, 240, AF_S.h}, {0, 206, 240, KC_H + 2}};
        fill_around(R, 5);
        ui.head_sig = ~0u;
        draw_text_box(0, 44, 240, &AF_M, "COUNT-IN", T_TEXT, 1);
    }
    if (total > 4u) {
        str_cpy(sub, "BAR 1 OF 2", sizeof sub);
        sub[4] = (char)('1' + e / 4u % 9u);
        sub[9] = (char)('0' + total / 4u % 10u);
    } else
        str_cpy(sub, "1 BAR", sizeof sub);
    draw_text_box(0, 66, 240, &AF_S, sub, T_TEXT, 1);
    cv_begin(216, CI_H, T_BG);
    for (j = 0; j < 4u; j++) {
        int32_t x = (int32_t)j * 56;
        char d[2] = {(char)('4' - j), 0};
        int now = j == e % 4u, gone = j < e % 4u;
        uint16_t fill = now ? T_THEME : T_SURF;
        cv_rrect(x, 0, 48, CI_H, 8, fill, T_BG);
        GFX_HOOK_ALIGN(x, 0, x + 48, CI_H, AL_HV, "count-in beat centred in its cell");
        cv_text_in(x, CAP_IN(L, CI_H), 48, &AF_L, d, now ? T_INK : gone ? T_DIM : T_TEXT, fill);
    }
    cv_blit(12, CI_Y);
    if (!full) {
        ui.force = 0;
        return;
    }
    draw_text_box(0, CI_Y + CI_H + 14, 240, &AF_S, "RECORDING STARTS AFTER 1", T_TEXT, 1);
    {   /* PLAY stops it */
        int32_t x = HALF_UP(240 - kh_ink(KC_PLAY, "STOP"));
        cv_begin(240, KC_H + 2, T_BG);
        GFX_HOOK_ALIGN(0, 0, 240, 0, AL_H | AL_N(2), "count-in key centred");
        cv_key_hint(x, 1, KC_PLAY, "STOP", 1, T_BG);
        cv_blit(0, 206);
        lcd_sync();
    }
    ui.force = 0;
}

/* the OCT- / OCT+ dialog: what it does (ui.confirm, ui.confirm_trk) on two lines, on a surface */
#define DLG_X 16
#define DLG_Y 62
#define DLG_W 208
#define DLG_H 116
static void confirm_text(char *a, char *b)
{
    uint32_t k = ui.confirm_trk;
    b[0] = 0;
    switch (ui.confirm) {
    case CF_CLEAR_TRK:
        str_cpy(a, "CLEAR TRACK 1?", 24);
        a[12] = (char)('1' + k % NTRK);
        break;
    case CF_OVR_SONG:
        str_cpy(a, "OVERWRITE PROJECT ", 24);
        fmt_cat(a, (int32_t)k + 1);
        str_cat(a, "?", 2);
        str_cpy(b, "NEXT: K3 SONG OR LOOP", 24);      /* (on the NAME screen that follows) */
        break;
    case CF_OVR_PROJ:
        str_cpy(a, "OVERWRITE PROJECT A?", 24);
        a[18] = (char)('A' + (k & 3u));
        if (!project_name(k & 3u, b) || !b[0])          /* the project's name, else what SONG plays from it */
            str_cpy(b, "SONG PATTERN CHANGES", 24);
        break;
    case CF_DEL_ROW:
        str_cpy(a, "DELETE SONG ROW?", 24);
        break;
    case CF_CLEAR_SONG:
        str_cpy(a, "CLEAR SONG ORDER?", 24);
        break;
    case CF_INIT_SOUND:
        str_cpy(a, drum_track(TSEL) ? "INIT SOUND + KIT?" : "INITIALIZE SOUND?", 24);
        break;
    case CF_CLEAR_ALL:
        str_cpy(a, "CLEAR ALL SEQUENCES?", 24);
        break;
    case CF_CPU_TEST:                                /* (0.6.83) SAVE > TOOLS 6 */
        str_cpy(a, "BUILD CPU TEST SONG?", 24);
        str_cpy(b, "UNDO AFTER: GLO + G4", 24);
        break;
    case CF_INIT_SYS:                                /* (0.6.40) SAVE > TOOLS; (V10.7.22) CLEAR PROJECT, MENU > INIT */
        str_cpy(a, "CLEAR PROJECT?", 24);
        str_cpy(b, "THE SAVED ONE STAYS", 24);
        break;
    case CF_DICE_SOUND:                              /* (0.6.65) EDIT + SELECT: heard already */
    case CF_DICE_SEQ:                                /* (0.6.67) SEQ / LFO / FX + SELECT */
    case CF_DICE_LFO:
    case CF_DICE_FX:
        str_cpy(a, ui.confirm == CF_DICE_SEQ ? "KEEP DICED SEQ?" : ui.confirm == CF_DICE_LFO ? "KEEP DICED LFO?" :
                   ui.confirm == CF_DICE_FX ? "KEEP DICED FX?" : drum_track(TSEL) ? "KEEP DICED KIT?" : "KEEP DICED SOUND?", 24);
        str_cpy(b, "SELECT: DICE AGAIN", 24);
        break;
    case CF_RECALL_SOUND:
        str_cpy(a, drum_track(TSEL) ? "RECALL SOUND + KIT?" : "RECALL SAVED SOUND?", 24);
        break;
    case CF_CLEAR_MOTION:
        str_cpy(a, "CLEAR T1 LOCKS + REC?", 24); a[7] = (char)('1' + k % NTRK);   /* (V10.7.32: LOCKS' CLEAR ALL) */
        break;
    case CF_OVR_USER:
        str_cpy(a, "OVERWRITE ", 24);
        up_slot_label(a + str_len(a), k);
        str_cat(a, "?", 2);
        up_name(k, b);                               /* the sound stored there */
        break;
    case CF_ERASE_SONG:
        str_cpy(a, "ERASE PROJECT ", 24); fmt_cat(a, (int32_t)k + 1); str_cat(a, "?", 2);
        str_cpy(b, "ALL A-D + ARRANGEMENT", 24);
        break;
    case CF_ERASE_SECT:                              /* (V10.17) SAVE > PART SLOTS > ERASE */
        str_cpy(a, "ERASE PART A?", 24);
        a[11] = (char)('A' + (k & 3u));
        str_cpy(b, graph_project_used(k & 3u) && graph_project_name(k & 3u)[0] ? graph_project_name(k & 3u) :
                   "THE SLOT GOES EMPTY", 24);
        break;
    case CF_ERASE_USER:
        str_cpy(a, "ERASE ", 24);
        up_slot_label(a + str_len(a), k);
        str_cat(a, "?", 2);
        up_name(k, b);
        break;
    case CF_LOAD_PAT: {
        char tag[4];
        str_cpy(a, "REPLACE T1 SEQUENCE?", 24);
        a[9] = (char)('1' + k % NTRK);
        pat_label(pat_pick(), tag, b);               /* with the pattern picked */
        break;
    }
    default:
        str_cpy(a, "CLEAR T1 SEQUENCE?", 24);     /* the header (T1..T4) is hidden */
        a[7] = (char)('1' + k % NTRK);
        break;
    }
}
/* (0.8.5) the dialogs as the approved mock-up (NOTICE . DICE . NAME): their tabs under the header, the breadcrumb at the
 * foot. NOTICE (the OCT- / OCT+ questions): a RAISE card under a THEME rule, "?" in the accent, the question, the detail,
 * two buttons (OCT- NO, OCT+ YES in the accent, underlined). DICE (KEEP DICED ...?): the part's cards, BEFORE and NOW
 * side by side (dice_panel, ui_input.c), the question in a strip with its two buttons. No icons */
static void dice_panel(void);                            /* (ui_input.c: what the dice had, what it has) */
/* (0.9.0) BG under the header everywhere but in the n rectangles {x, y, w, h} the screen is about to draw (a dialog's, NAME's
 * strips): a band at a time between their edges, the gaps across it (was all of it filled, then drawn over: ~1.7 screens) */
static void fill_around(const int16_t (*r)[4], uint32_t n)
{
    int32_t ys[2 + 2 * 8], ny = 0, i, j, k;
    ys[ny++] = H_HEAD;
    ys[ny++] = 240;
    for (i = 0; i < (int32_t)n && i < 8; i++) {
        ys[ny++] = r[i][1];
        ys[ny++] = r[i][1] + r[i][3];
    }
    for (i = 1; i < ny; i++)                            /* (sorted: a few) */
        for (j = i; j > 0 && ys[j - 1] > ys[j]; j--)
            k = ys[j], ys[j] = ys[j - 1], ys[j - 1] = k;
    for (i = 0; i + 1 < ny; i++) {
        int32_t y0 = ys[i] < H_HEAD ? H_HEAD : ys[i], y1 = ys[i + 1] > 240 ? 240 : ys[i + 1], x = 0;
        if (y1 <= y0)
            continue;
        for (;;) {                                      /* from x: the next rectangle covering the band, the gap before it */
            int32_t nx = 240, ne = 240;
            for (j = 0; j < (int32_t)n; j++)
                if (r[j][1] <= y0 && r[j][1] + r[j][3] >= y1 && r[j][0] + r[j][2] > x && r[j][0] < nx)
                    nx = r[j][0] < x ? x : r[j][0], ne = r[j][0] + r[j][2];
            if (nx > x)
                lcd_fill((uint32_t)x, (uint32_t)y0, (uint32_t)(nx - x), (uint32_t)(y1 - y0), T_BG);
            if (nx >= 240)
                break;
            x = ne;
        }
    }
}
#define DLG_TAB_H LT_H                                  /* the dialogs' tabs (tabs_paint) */
#define DLG_PY (LT_Y + LT_H)                             /* (v1.4.3) NOTICE: the panel under the tabs, to the footer */
#define DLG_PH (LZ_FOOT_Y - DLG_PY)
static void dlg_tabs(uint32_t lv)
{
    static const char *const DN[3] = {"NOTICE", "DICE", "NAME"};
    tabs_paint(3, lv, DN, 0, 0, 0);                     /* (0.8.9: in the skin's tabs) */
}
static void dlg_crumb(const char *a, const char *b)     /* "SAVE . NOTICE . CONFIRM": the section, the dialog's kind THEME,
                                                         * what it asks TEXT (0.9.2: was "LENTE") */
{
    int32_t x;
    cv_begin(240, LZ_FOOT_H, T_BG);
    x = cv_text(6, CRUMB_Y, &AF_X, str_nth(SEC_NAME, nav_sec()), T_TEXT);
    x = cv_text(x, CRUMB_Y, &AF_X, " \xB7 ", T_TEXT);
    x = cv_text(x, CRUMB_Y, &AF_X, a, T_THEME);
    x = cv_text(x, CRUMB_Y, &AF_X, " \xB7 ", T_TEXT);
    cv_text(x, CRUMB_Y, &AF_X, b, T_TEXT);
    cv_blit(0, LZ_FOOT_Y);
}
/* a dialog's card: (v1.4.3, look F) a census plate, a box in a box under its corner labels, a heat strip under the
 * question (a strip: a box); what lies under its words */
static uint16_t dlg_card(int32_t x, int32_t y, int32_t w, int32_t h)
{
    return frame_draw(x, y, w, h, T_LINE, FRF_FILL);
}
/* (v1.4.3, JIANT EAR's keys; synthesis) an answer h tall (odd): the one that acts (YES) an ACCENT pill, its words INK;
 * the other its words alone: its key small, its word in the face given */
static void dlg_button(int32_t x, int32_t y, int32_t w, int32_t h, const char *k, const char *a, int yes, uint16_t under,
                       const aafont_t *af)
{
    int32_t px = yes ? h / 2 : 0;
    if (yes)
        pill(x, y, w, h, T_ACCENT, under), under = T_ACCENT;
    cv_text_on(x + px, y + 4, &AF_F, k, yes ? T_INK : T_DIM, under);
    cv_text_on(x + px, y + 14 - lg_cap_y(af), af, a, yes ? T_INK : T_TEXT, under);
}
static void draw_confirm(void)
{
    char a[24], b[24];
    const aafont_t *tf = &AF_M;
    int dk = ui.confirm >= CF_DICE_SOUND && ui.confirm <= CF_DICE_FX;
    confirm_text(a, b);
    if (dk)
        lcd_fill(0, H_HEAD, 240, 240 - H_HEAD, T_BG);   /* (DICE: BEFORE / NOW fill the screen, its box) */
    /* (0.9.5) NOTICE: its tabs, its card and the breadcrumb alone, the page live round them (ui_draw_page, dlg_holes; 0.9.0
     * .. 0.9.4: BG round them, the page gone) */
    ui.head_sig = ~0u;
    dlg_tabs(dk ? 1u : 0u);
    if (dk) {                                         /* DICE: the part, BEFORE / NOW, the question in a strip */
        static const char *const PART[4] = {"SOUND", "SEQ", "LFO", "FX"};
        uint32_t pk = (uint32_t)(ui.confirm - CF_DICE_SOUND) & 3u;
        dice_panel();
        uint16_t cb, kb = T_SURF;
        cv_begin(240, 30, T_BG);
        cb = dlg_card(4, 0, 232, 30);
        cv_text_on(10, 7 - AF_S_CAP_Y, &AF_S, a, T_TEXT, cb);
        cv_text_on(10, 20 - AF_X_CAP_Y, &AF_X, b, T_TEXT, cb);
        cv_rrect(140, 3, 48, 25, 3, T_SURF, cb);
        cv_rrect(192, 3, 40, 25, 3, T_SURF, cb);
        cv_text_in(140, 5 - AF_X_CAP_Y, 48, &AF_X, "OCT-", T_TEXT, kb);   /* (the labels' face: two lines of 9 px, CANCEL 44 wide) */
        cv_text_in(140, 16 - AF_X_CAP_Y, 48, &AF_X, "CANCEL", T_TEXT, kb);
        cv_text_in(192, 5 - AF_X_CAP_Y, 40, &AF_X, "OCT+", T_TEXT, kb);
        cv_text_in(192, 16 - AF_X_CAP_Y, 40, &AF_X, "OK", T_ACCENT, kb);
        cv_blit(0, 194);
        dlg_crumb("DICE", drum_track(TSEL) && pk == 0u ? "KIT" : PART[pk]);
        return;
    }
    /* (v1.4.3, synthesis) NOTICE: the whole panel under the tabs, no card round it: the question, the detail, the two
     * answers; MENU > LARGE: the question in two big lines, the answers big */
    {
        int lg = (ui_prefs & PREF_LARGE) != 0;
        const char *no = "NO";
        char l2[24];
        l2[0] = 0;
        if (lg) {
            int32_t i, sp = -1;
            for (i = 0; a[i]; i++)
                if (a[i] == ' ') sp = i;
            if (i && a[i - 1] == '?') a[i - 1] = 0;
            if (sp > 0 && ink_w(&AF_L, a) > 224) { str_cpy(l2, a + sp + 1, sizeof l2); a[sp] = 0; }
            tf = lg_face(a, 224);
        } else if (text_w(tf, a) > 224)
            tf = &AF_S;
        CV_BANDS(240, DLG_PH, T_BG) {                 /* (devcpu3: in bands) */
            GFX_HOOK_ALIGN(0, 0, 240, 0, AL_H, "dialog question centred");
            cv_text_in(0, (lg ? 24 : 34) - lg_cap_y(tf), 240, tf, a, T_TEXT, T_BG);
            if (l2[0])
                cv_text_in(0, 50 - lg_cap_y(lg_face(l2, 224)), 240, lg_face(l2, 224), l2, T_TEXT, T_BG);
            if (b[0] && !lg) {
                char f[32];
                text_fit(f, sizeof f, b, &AF_S, 224);      /* a name: free text */
                GFX_HOOK_ALIGN(0, 0, 240, 0, AL_H, "dialog detail centred");
                cv_text_flags(ink_in(&AF_S, f, 240), 58, &AF_S, f, T_MID, T_BG, 8u | (f[str_len(f) - 1u] == ELLIPSIS));
            }
            dlg_button(16, lg ? 112 : 124, 80, lg ? 47 : 35, "OCT-", no, 0, T_BG, lg ? lg_face(no, 76) : &AF_M);
            dlg_button(100, lg ? 112 : 124, 124, lg ? 47 : 35, "OCT+", "YES", 1, T_BG, lg ? &AF_L : &AF_M);
            cv_blit(0, DLG_PY);
        }
    }
    dlg_crumb("NOTICE", "CONFIRM");
}


/* a frame's timers: the second message (ui_notices) after the first, the BPM's and the knob's highlights */
static __attribute__((noinline)) void ui_timers(void)
{
    if (ui.msg_t && !--ui.msg_t && ui.msg2[0]) {
        str_cpy(ui.msg, ui.msg2, sizeof ui.msg);
        ui.msg2[0] = 0;
        ui.msg_t = 60;
    }
    if (ui.bpm_t)
        ui.bpm_t--;
    if (ui.hot_t)
        ui.hot_t--;
}
/* (0.8.5) the end of a lens screen drawn outside the page path (GEN): the second message, the timers, the footer and the
 * tabs */
static void lz_frame_end(void)
{
    ui_timers();
    if (pf_on)
        page_flash_draw();
    if (!pf_on)
        draw_foot();
    draw_tabs();
    ui.force = 0;
}
#include "ui_poster.c"                                  /* (v1.9.0) the owner's pick: VISUAL FIRST at rest, the poster turning */
static void ui_draw_page(uint32_t counting);
static void ui_draw(void)
{
    static uint8_t counting;
    ui.frame++;
    anim_sync();                                        /* (codex/anim) the animation's clock, the detail (ui.c) */
    if (counting != (uint8_t)seq_counting()) {          /* a count-in began or ended: the page drawn again after it */
        counting = (uint8_t)seq_counting();
        ui.force = 1;
    }
    if (!scr_frame())                                   /* MENU > SCREEN OFF: dark (or waking), nothing drawn */
        return;
#if FELUCCA_VIS
    if (vis_screen(counting)) {                         /* (visgen) MENU > SAVER, HOME > VIS: the visual, the whole screen */
        ui_timers();                                    /* (a toast meanwhile: its time runs, unseen) */
        return;
    }
#endif
    anim_st.non = 1;                                     /* (codex/anim: the lens's entries worked out once, ui_lens.c) */
    anim_st.nkey = 0;
    ui_draw_page(counting);
    anim_st.non = 0;
    scr_shown();
}
static void hint_tick(void);                            /* (ui_layer.c) */
static uint8_t dlg_behind;                              /* (0.9.5) the page being drawn round a NOTICE */
/* (0.9.5) a NOTICE (the OCT- / OCT+ questions) over the page: its tabs, its card, its breadcrumb the screen's holes (gfx.c
 * scr_holes), the page drawn round them as ever (DICE's BEFORE / NOW are the whole screen; over the menu, NAME, UPDATE MODE:
 * as before) */
static int dlg_notice(void)
{
    return dlg_on() && !(ui.confirm >= CF_DICE_SOUND && ui.confirm <= CF_DICE_FX) && !ui.uboot && !ui.menu && !name_on();
}
static void ui_draw_body(uint32_t counting);
static void ui_draw_page(uint32_t counting)
{
    if (dlg_notice()) {
        const int16_t R[3][4] = {{0, LT_Y, 240, (int16_t)DLG_TAB_H}, {0, DLG_PY, 240, DLG_PH}, {0, LZ_FOOT_Y, 240, LZ_FOOT_H}};
        uint8_t f = ui.force;
        hint_tick();
        scr_holes(R, 3);
        dlg_behind = 1;
        ui_draw_body(counting);
        dlg_behind = 0;
        scr_holes(R, 0);
        if (f) {                                        /* (the page first: the box drawn over it, the lint's order too) */
            draw_confirm();
            ui.head_sig = ~0u;
        }
        return;
    }
    hint_tick();
    ui_draw_body(counting);
}
/* (v1.9.3) the cards' pages: their words (ui_poster.c pz_frame), the group tabs between the top line and the cards */
static __attribute__((noinline)) void pz_draw(void)
{
    draw_head();                                        /* (JIANT FM V10.9.07's status line: ball, transport, BPM, the
                                                         * engine small, the load, the battery) */
    pz_frame();
    if (lz_on())
        draw_tabs();
}
static void ui_draw_body(uint32_t counting)
{
    pz_mode(counting);                                  /* (v1.9.0) the poster's mode: 0 the page's own layout */
    gfx_big = 0;                                        /* (v1.9.3: every path from plain words; pz_frame sets its own) */
    if (ux_dw_look(!ui.home && !ui.menu && !name_on() && trk_eng(TSEL) == ENGI_DRUM)) {   /* (v1.8.1) DRUM-W: violet */
        ui.force = 1;
        ui.head_sig = ~0u;
    }
    if (ui.hint_pg && ui.hint_pg != (ui.home ? 255u : ui.page + 1u)) {   /* (0.9.0) a layer's hint: its own page's only */
        ui.hint_pg = 0;
        ui.msg_t = 0;
        ui.msg2[0] = 0;
    }
    if (ui.uboot) {
        draw_uboot();
        draw_head();
        return;
    }
    if (ui.segbox) {                                    /* (V10.7.22) the power-on's BLUETOOTH PART MISSING */
        if (ui.force)
            seg_screen(1);
        ui.force = 0;
        draw_head();
        return;
    }
    if (ui.menu) {
        draw_menu();
        ui.force = 0;
        return;
    }
    if (counting && !dlg_on() && !name_on()) {          /* the count-in: over the page (and a layer) */
        draw_countin();
        draw_head();
        return;
    }
    if (dlg_on() && !dlg_behind) {                      /* the OCT- / OCT+ dialog (NOTICE: over the page, ui_draw_page) */
        if (ui.force) {
            draw_confirm();
            ui.force = 0;
        }
        draw_head();                                    /* recording remains visible over confirmations */
        return;
    }
    if (name_on()) {                                    /* NAME: a user preset's or a project's (ui_name.c) */
        name_draw();
        return;
    }
    if (ly_drawn() || mac_latch) {                      /* a layer's map over the page (ui_layer.c); (JIANT 0.4) the MACRO
                                                         * layer latched: its cards (no layer open) */
        uint8_t hm = !ui.layer;
        static uint8_t hm_was;
        if (hm != hm_was)
            ui.force = 1, hm_was = hm;
        if (hm)
            ui.layer = LAYER_MACRO;
        if (ui.force)
            draw_frame();
        draw_head();
        draw_layer();
        if (hm)
            ui.layer = 0;
        ui_timers();
        ui.force = 0;
        return;
    }
    if (!ui.home && !page_visible(ui.page)) {          /* an OP page of a track that is not DIGITAL (without
                                                         * FELUCCA_FM4: any track): EDIT's first */
        ui.page = (uint8_t)edit_first();
        page_entered();
    }
    cursor_fix();
    felucca_dbg.stage = 3;
    if (pz_k)                                           /* (v1.9.3) JIANT FM's cards: the top line, the tabs, the cards,
                                                         * the foot */
        pz_draw();
    else {
        if (ui.force)
            draw_frame();
        draw_head();
        felucca_dbg.stage = 4;
        draw_columns();
        lg_flush();                                     /* (v1.4.3) MENU > LARGE's band, once its cards are known */
    }
    felucca_dbg.stage = 5;
    draw_graph();
    if (big_t) {                                        /* (V10.7.33) the step large (SEQ held + PRESETS) */
        if (--big_t) {
            draw_text_box(40, graph_y() + graph_h() / 2u - 20u, 160, &AF_L, big_s, T_THEME, 1);
            if (big_s2[0])                              /* (v1.4.8) HOME's idea: its tempo and key under it */
                draw_text_box(0, graph_y() + graph_h() / 2u + 14u, 240, &AF_S, big_s2, T_TEXT, 1);
        } else
            ui.graph_sig = ~0u;
    }
    ui_timers();                                        /* (the second message: ui_notices) */
    felucca_dbg.stage = 6;
    if (pz_k) {                                         /* (the poster says the page's name itself) */
        gfx_big = 0;                                    /* (round 2: the panel at rest or live, over) */
        pf_on = 0;
        ui.force = 0;
        return;
    }
    if (pf_on)                                          /* (0.6.61) the page's name for a moment; (0.6.64) over the
                                                         * footer, which says the same: the header, the cards and
                                                         * the graph stay in sight */
        page_flash_draw();
    if (!pf_on)                                         /* (its end: the footer back at once) */
        draw_foot();
    if (lz_on())                                        /* (0.8.5) a lens page: the level's tabs on top */
        draw_tabs();
    ui.force = 0;
}


