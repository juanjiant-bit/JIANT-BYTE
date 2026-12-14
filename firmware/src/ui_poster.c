/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Juan Ignacio Antonucci (Juan Jiant) */
/* (v1.9.3, the owner's decision, "option A": JIANT FM's knob display; Juan, "like FM's latest": as FM Studio's emulator
 * shows it, FM V10.9.15's ui_draw.c draw_vis_over / vis_name) the value pages, included by ui_draw.c; (v1.9.4, Juan:
 * "the parameters at the top, the animations a little lower without touching the edge, the parameter turned grows in
 * its place and the others shrink in theirs") from the top:
 *   the top line (rows 0 .. PZ_TOP - 1): the page's group on the right in T (JIANT FM's title face, Michroma, scaled to
 *   its 13 px capitals), THEME; the engine's name left of it in T (the project's pages: the page's) where room is left,
 *   else M cut, else none; between them the track and the BPM small (S, THEME playing, MID stopped);
 *   the knobs' strip (rows PZ_TOP .. PZ_PIC - 1, pz_knobs): the four knobs side by side, each its value (L scaled,
 *   its unit small after it) over its name (B spaced, else S, else cut), the knob last turned's name THEME, the others
 *   MID. At rest the four columns 60 px each; a knob turned (pz_k 2, PZ_MS after the last turn) its column widens in
 *   place to PZ_WH px, its value and name larger, the other three narrow to PZ_WL px, their words smaller, all four in
 *   the 240 px row; the widths glide there and back (pz_frame; MENU > ANIM OFF: at once);
 *   the picture (rows PZ_PIC .. 239, pz_pic): every page's, HOME's, each engine's EDIT 1 and DRUM-W's kit too (no
 *   picture is a mere background, none lies under a word), 7/8 its size, in the middle of its area, PZ_EM px clear of
 *   the screen's bottom and sides and 3 px under the knobs; a toast and a held key's banner over it.
 * The lists, grids and editors (SAVE, SEQ's roll and grid but STEP, the menu, the layers, the dialogs, NAME) and MENU >
 * LARGE keep their own layout. The large words are L (Inter Tight) scaled from its cells, bilinear (pz_text). Drawn in
 * the Bluetooth segment (BTAPP_FN); without it (a torn install) the pages keep
 * their own layout */
#define PZ_MS 3000u                                     /* the knob turned large this long after the last turn */
#define PZ_Q 256                                        /* pz_text's scale: L's capitals, 16 px */
#define PZ_SM 256
#define PZ_TQ 208                                       /* the top line's group: capitals 13 px (FM: Michroma 18's) */
#define PZ_WR 60                                        /* (v1.9.4) a knob's column at rest, px */
#define PZ_WH 108                                       /* .. the knob turned's */
#define PZ_WL 44                                        /* .. the other three's then (PZ_WH + 3 PZ_WL: the row) */
#define PZ_VY 60                                        /* the values' capitals' foot, the screen's row */
#define PZ_NY 79                                        /* the names' */
#define PZ_RAM __attribute__((section(".pool.pz"), aligned(4)))   /* (after the pool: the sound's RAM where it was) */
static uint32_t pz_ms PZ_RAM, pz_key PZ_RAM;   /* (pz_sig: ui.c) */
static uint32_t pz_wt PZ_RAM, pz_ssig PZ_RAM;         /* (v1.9.4) the widths' last step, the strip's signature */
static int16_t pz_w[4] PZ_RAM;                          /* the knobs' columns' widths, 1/16 px (0: set at once) */
static uint8_t pz_tf PZ_RAM;                            /* (v1.9.3) 1: pz_text in T, JIANT FM's title face (Michroma) */
static struct { char l[12], v[16], u[8]; uint16_t vc; } pz_c[4] PZ_RAM;

BTAPP_FN static void pz_card(uint32_t c, const char *l, const char *v, const char *u, uint16_t vc, int32_t kid)
{
    if (c >= 4u)
        return;
    str_cpy(pz_c[c].l, l, sizeof pz_c[c].l);
    str_cpy(pz_c[c].v, kid >= 0 ? KC[kid].label : v, sizeof pz_c[c].v);
    str_cpy(pz_c[c].u, str_eq(u, l) ? "" : u, sizeof pz_c[c].u);
    pz_c[c].vc = vc == T_DIM ? T_DIM : T_TEXT;
    str_cpy(ui.col[c], l, 12);                          /* (the card's key as draw_column keeps it: what the tests read) */
    str_cat(ui.col[c], "|", 2);
    str_cat(ui.col[c], v, 14);
    str_cat(ui.col[c], "|", 2);
    str_cat(ui.col[c], pz_c[c].u, 8);
}

/* the mode of this frame (ui.c pz_k): (v1.9.3, the owner: "the whole system") every page whose knobs edit its
 * parameters; not under MENU > LARGE, the menu, a layer's map, a dialog, NAME, the count-in, the power-on's boxes */
/* (v1.9.2: the page's tests in the Bluetooth segment, out of the app slot; pz_mode calls it once bt_hw_seg() said so) */
BTAPP_FN static uint32_t pz_mode_k(uint32_t counting)
{
    if (ui.uboot || ui.segbox || ui.menu || counting || dlg_on() || name_on() || ly_drawn() || mac_latch ||
        (ui_prefs & PREF_LARGE) || (!ui.home && !page_visible(ui.page)))
        return 0;
    return pz_ms && fm1_ms - pz_ms + 1u <= PZ_MS ? 2u : 1u;   /* (round 5: ui_input.c sets pz_ms = fm1_ms | 1, a ms ahead
                                                         * on an even ms: the turn's own frame came out at rest, the
                                                         * next as the poster, a flicker each step) */
}
static __attribute__((noinline)) void pz_mode(uint32_t counting)
{
    uint32_t key = ui.page + ui.home * 997u + ui.hlv * 7919u, k;
    if (key != pz_key)                                  /* (a new page: at rest, its columns at once) */
        pz_key = key, pz_ms = 0, pz_w[0] = 0;
    k = bt_hw_seg() ? pz_mode_k(counting) : 0u;
    if (k != pz_k) {                                    /* (v1.9.4: at rest <-> a knob turned, the strip alone) */
        if (!k || !pz_k) {
            ui.force = 1;
            ui.head_sig = ui.graph_sig = ~0u;
            pz_w[0] = 0;
        }
        pz_k = (uint8_t)k;
    }
}

/* ------------------------------------------------------------------------------------ scaled words --- */
BTAPP_FN static const aafont_t *pz_face(uint32_t c, int32_t *ch, int32_t *cy)   /* L, else V (figures), else M */
{
    if (pz_tf && glyph_at(&AF_T, c) >= 0) { *ch = AF_T_CAP_H; *cy = AF_T_CAP_Y; return &AF_T; }   /* (the title: FM's) */
    if (glyph_at(&AF_L, c) >= 0) { *ch = AF_L_CAP_H; *cy = AF_L_CAP_Y; return &AF_L; }
    if (glyph_at(&AF_V, c) >= 0) { *ch = AF_V_CAP_H; *cy = AF_V_CAP_Y; return &AF_V; }
    *ch = AF_M_CAP_H; *cy = AF_M_CAP_Y;
    return &AF_M;
}
/* s with its capitals q / 16 px tall (PZ_Q: L's own), their top row at y; up: turned a quarter left, reading upwards
 * from (x, y), the capitals' top at column x. fg == bg: measured only. Its advance in px */
BTAPP_FN static int32_t pz_text(int32_t x, int32_t y, const char *s, int32_t q, uint16_t fg, uint16_t bg, int up)
{
    uint8_t zb[ZB_W * ZB_W], *zb0 = gfx_zb;             /* (gfx_zb as it was after: a panel's words left out round it) */
    const uint16_t *rv = fg != bg ? ramp(fg, bg) : 0;
    int32_t pen = 0;                                    /* 1/256 px */
    uint32_t prev = 0;
    const aafont_t *pf = 0;
    const char *s0 = s;
    (void)s0;
    y += cv_oy;                                         /* (v1.9.3: as the canvas's own text, its offset) */
    for (; *s; s++) {
        int32_t ch, cy, sc, kc, i, j, i0, j0, i1, j1, ox, oy;
        uint32_t c = fold(&AF_L, (uint8_t)*s), k;
        const aafont_t *f = pz_face(c, &ch, &cy);
        aag_t g = ag(f, glyph(f, c));
        sc = q * 16 / ch;                               /* a cell of the face: sc / 256 px */
        kc = sc < 256 ? 256 : sc > 1024 ? 1024 : sc;    /* (the contrast: as much as it is enlarged) */
        if (f == pf)
            pen += kern(f, prev, c) * sc / 16;
        pf = f;
        prev = c;
        if (rv && g.bw) {
            for (k = 0; k < ZB_W * ZB_W; k++)
                zb[k] = 0;
            gfx_zb = zb;
            if (f->hc)
                cv_alpha_hc(0, 0, g.bw, g.bh, f->data + g.off, f->hc, rv);
            else
                cv_alpha(0, 0, g.bw, g.bh, f->data + g.off, rv);
            gfx_zb = zb0;
            ox = pen + g.bx * sc;                       /* the cells' corner, 1/256 px from the pen and the capitals' top */
            oy = (g.by - f->rise - cy) * sc;
            i0 = (ox >> 8) - 1; i1 = ((ox + g.bw * sc) >> 8) + 1;
            j0 = (oy >> 8) - 1; j1 = ((oy + g.bh * sc) >> 8) + 1;
            for (j = j0; j <= j1; j++)
                for (i = i0; i <= i1; i++) {            /* the pixel's centre in the cells (1/256), bilinear */
                    int32_t u = ((i * 256 + 128 - ox) * 256) / sc - 128, v = ((j * 256 + 128 - oy) * 256) / sc - 128;
                    int32_t cx = u >> 8, cyy = v >> 8, fx = u & 255, fy = v & 255, a, b, d, e, w;
                    uint16_t *p;
#define PZ_AT(X, Y) ((uint32_t)(X) < g.bw && (uint32_t)(Y) < g.bh ? (int32_t)zb[(Y) * (int32_t)ZB_W + (X)] : 0)
                    a = PZ_AT(cx, cyy); b = PZ_AT(cx + 1, cyy); d = PZ_AT(cx, cyy + 1); e = PZ_AT(cx + 1, cyy + 1);
#undef PZ_AT
                    w = ((a * (256 - fx) + b * fx) * (256 - fy) + (d * (256 - fx) + e * fx) * fy) >> 8;
                    w = (1920 + (w - 1920) * kc / 256 + 128) >> 8;   /* (enlarged: the edge kept a pixel wide) */
                    if (w <= 0)
                        continue;
                    p = up ? cv_at(x + j, y - i) : cv_at(x + i, y + j);
                    if (p)
                        *p = rv[w > 15 ? 15 : w];
                }
        }
        pen += (int32_t)g.adv * sc / 16;
    }
    if (GFX_HOOKS && rv && pen > 0)                     /* (the host's checks: where the words landed) */
        GFX_HOOK_TEXT(up ? x : x, up ? y - ((pen + 128) >> 8) : y, up ? x + q / 16 : x + ((pen + 128) >> 8),
                      up ? y : y + q / 16, s0, 40u);   /* (free text, redrawn whole on a change of look) */
    return (pen + 128) >> 8;
}
/* the largest scale (qmax .. qmin) at which s is at most w px */
BTAPP_FN static int32_t pz_fit(const char *s, int32_t w, int32_t qmax, int32_t qmin)
{
    int32_t tw = pz_text(0, 0, s, qmax, 0, 0, 0), q = tw > w ? qmax * w / tw : qmax;
    while (q > qmin && pz_text(0, 0, s, q, 0, 0, 0) > w)
        q -= 8;
    return q < qmin ? qmin : q;
}
/* s in lines of at most w px (cut between words), from y, lh apart; the first line in fg, the rest in f2 (on bg); up:
 * read upwards from (x, y), the lines lh apart to the right. Its lines */
BTAPP_FN static uint32_t pz_wrap(int32_t x, int32_t y, int32_t w, const char *s, int32_t q, int32_t lh, uint16_t fg,
                                 uint16_t f2, uint16_t bg, int draw, int up)
{
    char b[40];
    uint32_t n = 0, k;
    while (*s) {
        uint32_t cut = 0;
        while (*s == ' ')
            s++;
        for (k = 0; s[k] && k + 1u < sizeof b; k++) {   /* the most words that fit */
            b[k] = s[k];
            b[k + 1u] = 0;
            if (s[k + 1u] == ' ' || !s[k + 1u]) {
                if (cut && pz_text(0, 0, b, q, 0, 0, 0) > w)
                    break;
                cut = k + 1u;
            }
        }
        if (!cut)
            break;
        b[cut] = 0;
        if (draw)
            pz_text(up ? x + (int32_t)n * lh : x, up ? y : y + (int32_t)n * lh, b, q, n ? f2 : fg, bg, up);
        n++;
        s += cut;
    }
    return n;
}

/* ----------------------------------------------------------------------------------------- the words --- */
/* (FM V10.9.15 vis_name, the owner: "bulkier, spaced, read from further away") s at x, its capitals' foot at y: B (FM's
 * M, Inter Tight) spaced 2 where it fits mw, else S spaced 2, 1, 0, else S cut */
BTAPP_FN static void pz_name(int32_t x, int32_t y, const char *s, uint16_t fg, int32_t mw)
{
    const aafont_t *f = &AF_B;
    char ch[2] = {0, 0}, t[24];
    int32_t sp = 2, n = (int32_t)str_len(s) - 1;
    if (text_w(f, s) + sp * n > mw)
        f = &AF_S;
    if (text_w(f, s) + sp * n > mw)
        sp = 1;
    if (text_w(f, s) + sp * n > mw)
        sp = 0;                                         /* (a long toast: S as the pill had it, before cutting) */
    if (text_w(f, s) + sp * n > mw) {
        text_fit(t, sizeof t, s, &AF_S, mw);
        cv_text(x, y - AF_S_CAP_H - AF_S_CAP_Y, &AF_S, t, fg);
        return;
    }
    y -= f == &AF_B ? AF_B_CAP_H + AF_B_CAP_Y : AF_S_CAP_H + AF_S_CAP_Y;
    if (!sp) {                                          /* (unspaced: whole, its kerning) */
        cv_text_flags(x, y, f, s, fg, cv_bg, 16u);
        return;
    }
    for (; *s; s++) {                                   /* (16: over a picture its cells redraw, on purpose: the host's
                                                         * checks) */
        ch[0] = *s;
        x = cv_text_flags(x, y, f, ch, fg, cv_bg, 16u) + sp;
    }
}
/* (v1.9.4) the knobs' strip (rows PZ_TOP .. PZ_PIC - 1): the four columns side by side, their widths pz_w's (the row's
 * 240 px shared in their proportions), each its value over its name: the value L scaled to 16 px in a column at rest,
 * larger as it widens (30 px at PZ_WH), smaller as it narrows (B under 11 px), its unit small after it where it fits;
 * the name B spaced (S, cut: pz_name), 13 px in a widened column; the knob last turned's name THEME */
BTAPP_FN static void pz_knobs(void)
{
    int32_t sw = pz_w[0] + pz_w[1] + pz_w[2] + pz_w[3], acc = 0, c;
    uint32_t h = ui.hot_col & 3u;
    char t[16];
    if (sw <= 0)
        return;
    for (c = 0; c < 4; c++) {
        int32_t x0 = 240 * acc / sw, x1, wc, x, tw, q, qv, uw, vw;
        const char *v = pz_c[c].v, *u = pz_c[c].u;
        const aafont_t *uf;
        acc += pz_w[c];
        x1 = 240 * acc / sw;
        wc = x1 - x0;
        x = x0 + (wc / 10 < 6 ? wc / 10 : 6);
        tw = x1 - 2 - x;
        if (!pz_c[c].l[0])
            continue;
        q = 160 + (wc - PZ_WR) * 48 / (PZ_WH - PZ_WR);  /* the name: B's 10 px at rest, 13 px at PZ_WH */
        if (q > 176 && pz_text(0, 0, pz_c[c].l, q = q > 208 ? 208 : q, 0, 0, 0) <= tw)
            pz_text(x, PZ_NY - q / 16, pz_c[c].l, q, c == (int32_t)h ? T_THEME : T_MID, T_BG, 0);
        else
            pz_name(x, PZ_NY, pz_c[c].l, c == (int32_t)h ? T_THEME : T_MID, tw);
        qv = wc * PZ_Q / PZ_WR;                         /* the value: 16 px at rest, in proportion to its column */
        if (qv > 480)
            qv = 480;
        uf = wc > 90 ? &AF_M : &AF_S;
        uw = u[0] ? text_w(uf, u) + 3 : 0;
        if (uw * 2 > tw)                                /* (no room: its unit left out) */
            uw = 0;
        vw = qv > 176 ? pz_text(0, 0, v, q = pz_fit(v, tw - uw, qv, qv * 13 / 16 > 176 ? qv * 13 / 16 : 176), 0, 0, 0) :
             9999;                                      /* (the value a little smaller for its unit, else alone) */
        if (vw > tw - uw && uw) {
            uw = 0;
            vw = qv > 176 ? pz_text(0, 0, v, q = pz_fit(v, tw, qv, 176), 0, 0, 0) : 9999;
        }
        if (vw <= tw - uw)
            pz_text(x, PZ_VY - q / 16, v, q, pz_c[c].vc, T_BG, 0);
        else {                                          /* (narrow, or long: B, cut where it must) */
            text_fit(t, sizeof t, v, &AF_B, tw - uw);
            vw = cv_text(x, PZ_VY - AF_B_CAP_H - AF_B_CAP_Y, &AF_B, t, pz_c[c].vc) - x;
        }
        if (uw)
            cv_text(x + vw + 3, PZ_VY - (uf == &AF_M ? AF_M_CAP_H + AF_M_CAP_Y : AF_S_CAP_H + AF_S_CAP_Y), uf, u,
                    pz_k == 2u && c == (int32_t)h ? T_THEME : T_MID);
    }
}
/* the top line and the knobs' strip (pz_frame's band, the screen's rows 0 .. PZ_PIC - 1). JIANT FM V10.9.15's
 * draw_vis_over (FM Studio's screen): the top line the group's name on the right, large, light (T, THEME), the engine's
 * name left of it where room is left (else M, else none), between them the track and the BPM small (S) */
BTAPP_FN static void pz_over(void)
{
    int32_t x, w, oo = cv_oy;
    uint8_t gb = gfx_big;
    char t[24];
    gfx_big = 0;
    cv_oy = 0;
    if (cv_by < (int32_t)PZ_TOP) {                      /* the top line */
        const page_t *pg = cur_page();
        const char *g = "";
        if (lz_on()) {                                  /* the page's group, THEME, on the right (HOME's too, as FM's) */
            uint8_t cnt[12], gi[12];
            uint32_t lv, at, i, m;
            nav_groups(cnt, gi, &lv, &at, &i, &m);
            g = nav_group_name(gi[lv]);
        }
        pz_tf = 1;                                      /* (FM's L: Michroma, thin and wide, T scaled to its 13 px) */
        x = 233 - pz_text(0, 0, g, PZ_TQ, 0, 0, 0);
        pz_text(x, 18 - PZ_TQ / 16, g, PZ_TQ, T_THEME, cv_bg, 0);
        if (!ui.home && pg->fam != FAM_GLO && pg->fam != FAM_TRK && pg->fam != FAM_SAVE)
            str_cpy(t, trk_engp(TSEL)->name, sizeof t);   /* the engine's name; the project's pages: the page's */
        else
            str_cpy(t, lz_on() ? nav_page_name() : pg->title, sizeof t);
        if (x - 18 < 48 || str_eq(t, g))                /* (FM: no room, no engine's name) */
            w = 8;
        else if (pz_text(0, 0, t, PZ_TQ, 0, 0, 0) <= x - 18)   /* (FM: in L too, TEXT) */
            w = 8 + pz_text(8, 18 - PZ_TQ / 16, t, PZ_TQ, T_TEXT, cv_bg, 0);
        else {                                          /* (else M, cut) */
            text_fit(t, sizeof t, t, &AF_M, x - 18);
            w = cv_text(8, 18 - AF_M_CAP_Y - AF_M_CAP_H, &AF_M, t, T_TEXT);
        }
        pz_tf = 0;
        t[0] = (char)('1' + song.sel % NTRK);           /* the track and the BPM, small, a dot between them */
        t[1] = ' ';
        t[2] = ' ';
        fmt_int(t + 3, song.g[G_BPM]);
        if (w + 10 + text_w(&AF_S, t) <= x - 10) {
            x = w + (x - w - text_w(&AF_S, t)) / 2;
            cv_text(x, 18 - AF_S_CAP_H - AF_S_CAP_Y, &AF_S, t, song.playing ? T_THEME : T_MID);
            cv_rect(x + text_w(&AF_S, "1") + 2, 18 - AF_S_CAP_H / 2 - 1, 2, 2, song.playing ? T_THEME : T_MID);
        }
    }
    if (cv_by + (int32_t)cv_bh > (int32_t)PZ_TOP)       /* the knobs */
        pz_knobs();
    cv_oy = oo;
    gfx_big = gb;
}
/* this frame's words (the picture: draw_graph, after): the cards' words kept; the top line and the knobs' strip drawn
 * when they changed. (v1.9.4) The columns' widths a step toward theirs each frame: about a quarter of the way each
 * 16 ms (MENU > ANIM OFF, a new page: at once) */
static __attribute__((noinline)) void pz_frame(void)
{
    uint32_t k, h = ui.hot_col & 3u, dt = fm1_ms - pz_wt, sig = ux.gen * 3u, ss, now = !pz_w[0] || ANIM_OFF() || dt > 400u;
    for (k = 0; k < 4u; k++)
        pz_c[k].l[0] = pz_c[k].v[0] = pz_c[k].u[0] = 0;
    pz_cap = 1;                                         /* the cards: what they say */
    draw_columns();
    pz_cap = 0;
    for (k = 0; k < 4u; k++)
        sig = str_hash(str_hash(str_hash(sig * 31u + pz_c[k].vc, pz_c[k].l), pz_c[k].v), pz_c[k].u);
    pz_wt = fm1_ms;
    ss = sig + pz_k * 7u + h * 131u + song.playing * 5u + song.sel * 313u + (uint32_t)song.g[G_BPM] * 101u;
    for (k = 0; k < 4u; k++) {
        int32_t to = 16 * (pz_k == 2u ? k == h ? PZ_WH : PZ_WL : PZ_WR), d = to - pz_w[k], m;
        if (now)
            m = d;
        else {
            m = d * (int32_t)(dt > 64u ? 64u : dt) / 64;
            if (!m && d)
                m = d > 16 ? 16 : d < -16 ? -16 : d;
        }
        pz_w[k] = (int16_t)(pz_w[k] + m);
        ss = ss * 33u + (uint32_t)pz_w[k];
    }
    if (ui.force || ss != pz_ssig) {
        CV_BANDS(240, PZ_PIC, T_BG) {
            pz_over();
            cv_blit(0, 0);
        }
    }
    pz_ssig = ss;
    pz_sig = sig;
    gfx_big = 1;                                        /* (round 2) the panel's own layout where it has one */
}

/* ------------------------------------------------------------------------------- the picture, placed --- */
/* (v1.9.3, Juan: "some animations are stuck against the top of the screen with room below, and in general I would make
 * them a little smaller, so they do not stick out at the sides") the knob display's picture (ui_graph.c graph_pic) drawn
 * at its size into a band of the canvas, then set 7/8 its size (PZ_S, bilinear) about the screen's middle column (x 0 ..
 * 239 -> 15 .. 224: a margin at either side) and moved up or down so that what it draws sits in the middle of its area
 * (v1.9.4: rows PZ_PIC .. 239, under the knobs; its first 3 rows and its last PZ_EM kept clear: no edge touched). Its
 * middle is the rows holding 4 pixels or more unlike the background (the drift's grains and a thin line's single pixels
 * left out), measured on each frame drawn: the next one moved by it when it is more than 2 px off (a new page: looked at
 * first, then drawn; v1.9.4: DRUM-W's PLAY placed on that first look only, its clouds reforming inside it). A toast
 * and a held key's banner over it at their size */
#define PZ_S 224                                        /* the picture's scale, 1/256: 7/8 */
#define PZ_DB 64u                                       /* the screen's rows a band: its source (64 * 256 / 224 + 3) in
                                                         * the canvas's 76 */
static int32_t pz_off PZ_RAM, pz_okey PZ_RAM;           /* the picture's top row on its area (source row 0), its page */
BTAPP_FN static int pz_far(uint16_t p)                  /* a canvas pixel unlike the background: a channel 30 % off */
{
    uint32_t a = swap16(p), b = T_BG, d;
    d = (a >> 11) > (b >> 11) ? (a >> 11) - (b >> 11) : (b >> 11) - (a >> 11);
    if (d * 10u > 31u * 3u) return 1;
    d = ((a >> 5) & 63u) > ((b >> 5) & 63u) ? ((a >> 5) & 63u) - ((b >> 5) & 63u) : ((b >> 5) & 63u) - ((a >> 5) & 63u);
    if (d * 10u > 63u * 3u) return 1;
    d = (a & 31u) > (b & 31u) ? (a & 31u) - (b & 31u) : (b & 31u) - (a & 31u);
    return d * 10u > 31u * 3u;
}
BTAPP_FN static uint32_t pz_lerp(uint32_t a, uint32_t b, uint32_t w)   /* two RGB565 (spread: 0x07E0F81F), w 0 .. 32 */
{
    return (a * (32u - w) + b * w) >> 5 & 0x07E0F81Fu;
}
BTAPP_FN static uint32_t pz_src(int32_t x, int32_t y, uint32_t rs, uint32_t re)   /* a source pixel, spread (else the
                                                         * background) */
{
    uint32_t p = (uint32_t)x < 240u && (uint32_t)y >= rs && (uint32_t)y < re ? swap16(cv_px[(uint32_t)(y - (int32_t)rs) * 240u +
                                                                                            (uint32_t)x]) : T_BG;
    return (p | p << 16) & 0x07E0F81Fu;
}
BTAPP_FN static void pz_pic(const page_t *pg, const track_t *t, uint16_t c)
{
    uint32_t H = graph_h(), y0 = graph_y(), key = ui.page + ui.home * 997u + ui.hlv * 7919u + song.sel * 131u;
    int32_t dc = ((int32_t)H + 3 - (int32_t)PZ_EM) / 2, pass, meas, fix = pg->graph == GR_DXSND && pg->title[0] == 'P';
    uint16_t row[240];
    if (key != pz_okey) {                               /* (a new page: its picture's middle where the area's is) */
        fix = 0;
        pz_okey = key;
        pz_off = ((int32_t)H - (int32_t)H * PZ_S / 256) / 2;
    }
    meas = ui.force;                                    /* (a new page: looked at once first, then drawn: each pixel
                                                         * sent once a frame) */
    for (pass = 0; pass < 2; pass++) {
        int32_t lo = 9999, hi = -1, d0, j, jj, c0, x;
        uint32_t k = 0, i;
        for (d0 = 0; d0 < (int32_t)H; d0 += (int32_t)PZ_DB, k++) {
            int32_t n = (int32_t)H - d0 < (int32_t)PZ_DB ? (int32_t)H - d0 : (int32_t)PZ_DB;
            int32_t rs = (d0 - pz_off) * 256 / PZ_S - 1, re = (d0 + n - 1 - pz_off) * 256 / PZ_S + 2;
            uint16_t bg = swap16(T_BG);
            if (rs < 0) rs = 0;
            if (re > (int32_t)H) re = (int32_t)H;
            if (re < rs) re = rs;
            lcd_sync();                                 /* (the last blit may still read cv_px) */
            cv_band = (uint8_t)(k + (uint32_t)meas);    /* (looked at: not band 0, the host's checks see the drawing) */
            if (!k && !meas)
                GFX_HOOK_BEGIN();
            cv_w = 240u;
            cv_h = H;
            cv_by = rs;
            cv_bh = (uint32_t)(re - rs);
            cv_cy0 = 0;
            cv_cy1 = (int16_t)H;
            cv_bg = T_BG;
            cv_ntxt = 0;
            for (i = 0; i < 240u * cv_bh; i++)
                cv_px[i] = bg;
            if (re > rs)
                graph_pic(pg, t, c);                    /* (at its size: its rows rs .. re - 1) */
            for (c0 = -1, j = 0; j < n; j++)            /* (in place: the rows whose source lies above them first, from
                                                         * the last up, then the rest down: no source row overwritten
                                                         * before it is read) */
                if ((((d0 + j - pz_off) * 65536 / PZ_S) >> 8) - rs < j)
                    c0 = j;
            for (jj = 0; jj < n; jj++) {                /* the band's screen rows from them, 7/8, bilinear */
                int32_t sy, yy, many = 0;
                j = jj <= c0 ? c0 - jj : jj;
                sy = (d0 + j - pz_off) * 65536 / PZ_S;
                yy = sy >> 8;
                uint32_t fy = ((uint32_t)sy & 255u) >> 3;
                for (x = 0; x < 240; x++) {
                    int32_t sx = (x - 120) * 65536 / PZ_S + 120 * 256, xx = sx >> 8;
                    uint32_t fx = ((uint32_t)sx & 255u) >> 3, p;
                    p = pz_lerp(pz_lerp(pz_src(xx, yy, (uint32_t)rs, (uint32_t)re), pz_src(xx + 1, yy, (uint32_t)rs, (uint32_t)re), fx),
                                pz_lerp(pz_src(xx, yy + 1, (uint32_t)rs, (uint32_t)re), pz_src(xx + 1, yy + 1, (uint32_t)rs, (uint32_t)re), fx), fy);
                    row[x] = swap16((uint16_t)(p | p >> 16));
                    many += pz_far(row[x]);
                }
                if (d0 + j < 3 || d0 + j >= (int32_t)(H - PZ_EM))   /* (v1.9.4: the area's edges clear) */
                    for (x = 0, many = 0; x < 240; x++)
                        row[x] = bg;
                for (x = 0; x < 240; x++)               /* (a row's own copy first: its source may be this row) */
                    cv_px[(uint32_t)j * 240u + (uint32_t)x] = row[x];
                if (many >= 4) {
                    if (d0 + j < lo) lo = d0 + j;
                    if (d0 + j > hi) hi = d0 + j;
                }
            }
            if (meas)                                   /* (a new page's first look: measured, not sent) */
                continue;
            cv_by = d0;                                 /* the words: on the screen's rows */
            cv_bh = (uint32_t)n;
            hold_banner();
            if (toast_on())
                toast_pill();
            else
                toast_at[0] = toast_at[2] = 0;
            panel_send(y0);
        }
        if (hi >= 0 && !fix && (dc - (lo + hi) / 2 > 2 || (lo + hi) / 2 - dc > 2)) {   /* (DRUM-W's PLAY: placed on
                                                         * its first look, its points moving inside it) */
            pz_off += dc - (lo + hi) / 2;               /* (the next frame in the middle; a new page: this one) */
            if (pz_off > (int32_t)H / 2) pz_off = (int32_t)H / 2;
            if (pz_off < -(int32_t)H / 2) pz_off = -(int32_t)H / 2;
        }
        if (!meas)
            break;
        meas = 0;
    }
}

/* ------------------------------------------------------------------------------------- the splash --- */
/* (round 2, the owner: "the boot animation must fill the whole screen") ui_draw.c spl_frame's ORBIT at the screen's
 * size: the sphere assembled point by point as it turns (R 76, 260 points), the six tracks' satellites flying in to
 * their dotted orbit, the yellow reticle closing on it, JIANT BYTE typed large under it with a yellow cursor, then the
 * version in a yellow tag (16 px), the name under it (14 px). The whole screen a strip, in bands. ms: since the start */
BTAPP_FN static int32_t pz_isqrt(uint32_t v)            /* (isqrt32 is out of the segment's call reach) */
{
    uint32_t r = 0, b = 1u << 30;
    while (b > v)
        b >>= 2;
    for (; b; b >>= 2) {
        if (v >= r + b) {
            v -= r + b;
            r = (r >> 1) + b;
        } else
            r >>= 1;
    }
    return (int32_t)r;
}
BTAPP_FN static void pz_spl(uint32_t ms)
{
    enum { CX = 120, CY = 92, R = 74, NP = 260, TY = 170, TQ = 416 };
    static const char NM[] = "JIANT BYTE";
    int32_t i, rr = R + 26, n = NP * spl_ease(0, 800, ms) >> 10;
    uint32_t ph = ms * 73u / 1000u * 159u;
    CV_BANDS(240, 240, T_BG) {
        cv_oy = 0;
        for (i = 0; i < n; i++) {                       /* the sphere: a Fibonacci lattice, the near side bright */
            int32_t z = 1024 - (2 * i + 1) * 1024 / NP, rxy = pz_isqrt((uint32_t)(1048576 - z * z));
            uint32_t lo = (uint32_t)i * 25033u + ph;
            int32_t x = R * rxy / 1024 * og_cos(lo) >> 15, d = og_sin(lo), y = -R * z / 1024 * 92 / 100;
            if (d > 0) cv_rect(CX + x - 1, CY + y - 1, 3, 3, T_MID);
            else cv_rect(CX + x, CY + y, 2, 2, ux_mix(T_BG, T_MID, 45));
        }
        for (i = 0; i < 96; i += 2)                     /* the orbit, dotted */
            cv_rect(CX + (rr * og_cos((uint32_t)i * 683u) >> 15), CY + (rr * 35 / 100 * og_sin((uint32_t)i * 683u) >> 15),
                    2, 2, T_DIM);
        for (i = 0; i < 6; i++) {                       /* the six, flying in */
            int32_t p = spl_ease(500 + i * 70, 600, ms), r = rr + (1024 - p) * 170 / 1024;
            uint32_t a = (uint32_t)i * 65536u / 6u + ph * 14u / 10u;
            if (p <= 0) continue;
            cv_rect(CX + (r * og_cos(a) >> 15) - 3, CY + (r * 35 / 100 * og_sin(a) >> 15) - 3, 7, 7, TRK_COL[i]);
        }
        {   /* the reticle, closing */
            int32_t q = spl_ease(1100, 300, ms), sz = 104 - 18 * q / 1024, k;
            if (q > 0)
                for (k = 0; k < 4; k++) {
                    int32_t sx = k & 1 ? 1 : -1, sy = k & 2 ? 1 : -1, x = CX + sx * sz, y = CY + sy * (sz * 80 / 100);
                    cv_rect(sx < 0 ? x : x - 11, y, 12, 2, HUD_YE);
                    cv_rect(x, sy < 0 ? y : y - 11, 2, 12, HUD_YE);
                }
        }
        {   /* JIANT BYTE typed, large; the version and the name in a yellow tag */
            char b[12];
            int32_t nc = (int32_t)(sizeof NM - 1) * spl_ease(1150, 400, ms) / 1024, w = pz_text(0, 0, NM, TQ, 0, 0, 0);
            int32_t x = (240 - w) / 2, k;
            for (k = 0; k < nc; k++) b[k] = NM[k];
            b[nc] = 0;
            if (nc) pz_text(x, TY, b, TQ, T_TEXT, T_BG, 0);
            if (ms >= 1150u && nc < (int32_t)sizeof NM - 1)
                cv_rect(x + (nc ? pz_text(0, 0, b, TQ, 0, 0, 0) : 0) + 3, TY - 2, 4, TQ / 16 + 4, HUD_YE);
            if (ms >= 1500u) {                           /* the version in its tag (16 px), the name under it (14 px) */
                int32_t q = pz_fit(SPLASH_LINES[0], 220, PZ_SM, 208);
                w = pz_text(0, 0, SPLASH_LINES[0], q, 0, 0, 0) + 12;
                cv_rect((240 - w) / 2, 199, w, 21, HUD_YE);
                pz_text((240 - w) / 2 + 6, 202 + (PZ_SM - q) / 32, SPLASH_LINES[0], q, 0x0000u, HUD_YE, 0);
                w = pz_text(0, 0, SPLASH_LINES[1], 224, 0, 0, 0);
                pz_text((240 - w) / 2, 224, SPLASH_LINES[1], 224, T_TEXT, T_BG, 0);
            }
        }
        cv_blit(0, 0);
    }
}

/* ------------------------------------------------------------------------- FX at rest, the panel full --- */
/* (round 2, the owner: "FX SENDS: the four bars are cramped at the top, the drive curve and its tag float in empty space;
 * FX DELAY: the tunnel is small") a lens FX page at rest (ui_lzfx.c graph_fx_lz, gfx_big set: pz_frame) its picture
 * over the whole panel (x 6 .. 233, y 14 .. 137 under the page's dots): SENDS four columns of cells, each its name on
 * its tag, its level and its percent (16 px) under it, the drive curve on its own page; DIST its curve 120 px with its
 * type and TONE beside it, centred; AUTO PAN and the modules' pictures (DELAY's tunnel, REVERB, CHORUS, SLICER, MASTER,
 * EQ) in the whole panel. BUSES, OTT and GATE as they were. In the second code segment, called from the Bluetooth one */
/* a tag: s on a plate (bg), its capitals q / 16 px (at most w px wide, smaller to 13 px, never cut). Its width */
C2_IN static int32_t pz_tag(int32_t x, int32_t y, const char *s, int32_t w, uint16_t fg, uint16_t bg)
{
    int32_t q = pz_fit(s, w - 8, PZ_SM, 208), tw = pz_text(0, 0, s, q, 0, 0, 0) + 8;
    cv_rect(x, y, tw, q / 16 + 6, bg);
    pz_text(x + 4, y + 3, s, q, fg, bg, 0);
    return tw;
}
C2_IN static void pz_fx_sends(const track_t *t)
{
    static const char N[4][5] C2_RO = {"DIST", "CHOR", "DLY", "REV"};
    int32_t i, r;
    for (i = 0; i < 4; i++) {                           /* (v1.9.3, JIANT FM V10.9.07's: the names small over the
                                                         * columns, the levels the cards') */
        int32_t x = 8 + i * 57, cw = 49, v = t->p[P_DIST + i], on = v * 16 / 127, ly = 124 - v * 80 / 127;
        cv_text(x, 14 - AF_X_CAP_Y, &AF_X, N[i], T_MID);
        for (r = 0; r < 16; r++)
            cv_rect(x, 120 - r * 5, cw, 4, r < on ? FXG_H(51 + r * 205 / 16) : T_LINE);
        cv_rect(x - 2, ly, cw + 4, 2, HUD_YE);
    }
}
C2_IN static void pz_fx_dist(const track_t *t)
{
    int32_t d = t->p[P_DIST], s = 120, x = 60, y = 14;   /* (v1.9.3, JIANT FM V10.9.07's pages: the curve alone, its
                                                         * type and TONE the cards') */
    uint32_t type = (uint32_t)clamp(t->p[P_DTYPE], 0, N_DTYPE_N - 1);
    if (type >= DT_EQ0 && type < DT_EQ0 + DIST_NEQ) {   /* (the EQ types: their text, as the page's own) */
        fxg_dist(t, 8, 16, 224, 120);
        return;
    }
    if (type > DT_AMP)
        type = DT_SOFT;
    fxg_curve(type, x, y, s, d, fxg_en() ? s / 2 + clamp(bg_energy(), 0, 256) * (s / 2) / 256 : -1, 1);
}
C2_IN static int pz_fx_rest_c2(const track_t *t, const page_t *pg)
{
    uint32_t lv = fx_level();
    if (lv == FXL_TRACK) {
        int32_t k = fx_trk_k(ui.page);
        char tn[3] = {'T', (char)('1' + song.sel % NTRK), 0};
        if (k == 3)                                     /* (OTT: its two bands, the whole panel already) */
            return 0;
        fx_dots(4, (uint32_t)k, k == 0 ? "FX" : PAGES[ui.page].title, tn);
        if (k == 0) pz_fx_sends(t);
        else if (k == 1) pz_fx_dist(t);
        else fxg_pan(t, 8, 16, 224, 120);
        return 1;
    }
    if (lv == FXL_BUSES)
        return 0;
    {
        uint32_t m = fx_mod_of(ui.page), k = fx_mod_k(ui.page);
        if (m == 1u && k == 2u)                         /* (GATE as it was) */
            return 0;
        fx_dots(fx_mod_n(m), k, FX_MOD[m], pg->title);
        if (m == 0u) {                                  /* DELAY: the tunnel under its tag, the tag 16 px over its own */
            char b[24];
            const char *u;
            int32_t n, ea = 1000, fb = song.g[G_DFDBK];
            for (n = 0; n < 14 && ea > 40; n++)         /* (the echoes heard: ui_lzfx.c fxg_delay's count) */
                ea = ea * (fb > 127 ? 127 : fb) / 127;
            {                                           /* (its own small tag and plate left out: gfx_zb) */
                uint8_t nw[ZB_W * ZB_W];
                gfx_zb = nw;
#if GFX_HOOKS
                cv_ghost = 1;
#endif
                fxg_mod(m, 6, 22, 228, 116);
#if GFX_HOOKS
                cv_ghost = 0;
#endif
                gfx_zb = 0;
            }
            (void)u;                                    /* (v1.9.3: its TIME the card's; the echoes heard) */
            b[0] = 0;
            fmt_cat(b, n);
            str_cat(b, n == 1 ? " ECHO" : " ECHOES", 8);
            pz_tag(6, 12, b, 228, T_TEXT, HUD_BL);
        } else if (m == 3u && pg->graph != GR_SLPIT) {  /* SLICER: its cells under its words, the words 16 px; the tracks
                                                         * in it at the right when they fit whole, else left out */
            char b[32], r[8];
            const char *u;
            uint32_t i, n = 0, mode = (uint32_t)song.g[G_SLMODE];
            int32_t lw, rw;
            uint8_t nw[ZB_W * ZB_W];
            gfx_zb = nw;
#if GFX_HOOKS
            cv_ghost = 1;
#endif
            fxg_slicer(6, 22, 228, 116);
#if GFX_HOOKS
            cv_ghost = 0;
#endif
            gfx_zb = 0;
            (void)mode; (void)r; (void)u;               /* (v1.9.3, JIANT FM V10.9.07's pages: MODE PAT RATE the
                                                         * cards'; the tracks it takes, right) */
            lw = 0;
            for (i = 0; i < NTRK && n + 4u < sizeof b; i++)
                if (song.g[G_SLT1 + i]) { b[n++] = 'T'; b[n++] = (char)('1' + i); b[n++] = ' '; }
            if (n) n--;
            b[n] = 0;
            if (!n) str_cpy(b, "NONE", sizeof b);
            if (song.g[G_SLFX]) str_cat(b, " +FX", 5);
            rw = pz_text(0, 0, b, PZ_SM, 0, 0, 0);
            if (6 + lw + 12 + rw <= 234)
                pz_text(234 - rw, 14, b, PZ_SM, T_MID, T_BG, 0);
        } else
            fxg_mod(m, 6, 14, 228, pg->id[0] == ID_EQ0 ? 112 : 124);   /* (EQ: its bands' names under it) */
    }
    return 1;
}
BTAPP_FN static int pz_fx_rest(const track_t *t, const page_t *pg)
{
    gfx_big = 2;                                        /* (the pictures' own words as B: gfx.c GFX_BIG) */
    return pz_fx_rest_c2(t, pg);
}

/* ----------------------------------------------------------------------- the pages at rest (round 3) --- */
/* ENV, ENV 2 at rest (round 4, the owner: "taller, more concentrated"; round 5: "bring back the thermal trail"):
 * graph_adsr's shape from the page's four knobs over the panel's height, its trail behind it as graph_adsr draws it,
 * six ghosts each a step up and right, hot (orange) near the curve to cool (violet) far, fainter back; no values (the
 * big one says the knob, and they ran into each other at the corners) */
C2_IN static void pz_env(const track_t *t, const page_t *pg)
{
    enum { NG = 6, GX = 7, GY = 5 };
    int32_t a = 4 + t->p[pg->id[0]] * 34 / 127, d = 6 + t->p[pg->id[1]] * 34 / 127, r = 6 + t->p[pg->id[3]] * 40 / 127;
    int32_t sus = t->p[pg->id[2]] * 1000 / 127, sl, n, i, k, e, py = 0, h = (int32_t)cv_h, bot = h - 6;
    int32_t H = h - 12 - NG * GY, x0 = 8, W = 224 - NG * GX;
    uint16_t tc = TRK_COL[(uint32_t)(t - trk) % 6u];
    sl = 150 - a - d - r;
    if (sl < 8) sl = 8;
    n = a + d + sl + r;
    for (i = 0; i <= n; i += 3) cv_pset(x0 + i * W / n, bot + 3, T_LINE);
    for (k = NG; k >= 0; k--) {                         /* the far ghost first, the curve last */
        int32_t ox = k * GX, oy = -k * GY, g = k ? 118 - k * 7 : 127;
        uint16_t lc = k ? ux_mix(T_BG, sh_rain(236 - k * 34), 96 - k * 9) : tc;   /* (sh_rain: red, orange .. violet) */
        for (i = 0, e = 32768; i <= n; i++) {
            int32_t lv, y, x = x0 + ox + i * W / n;
            if (i <= a) lv = i * 1000 / (a ? a : 1);
            else if (i <= a + d) { e = (e * (32768 - 150733 / d)) >> 15; lv = sus + ((1000 - sus) * e >> 15); }
            else if (i <= a + d + sl) { lv = sus; e = 32768; }
            else { e = (e * (32768 - 150733 / r)) >> 15; lv = sus * e >> 15; }
            y = bot + oy - lv * H / 1000 * g / 127;
            if (i) cv_line_t(x0 + ox + (i - 1) * W / n, py, x, y, lc, k ? 1 : 3);
            py = y;
        }
    }
}
/* GLO > PORTS at rest (ui_tech.c tech_ports's, in B): the three ports as boxes over the panel, each its name 16 px, its
 * state, its IN and OUT lights a row each (side by side at B they ran past the boxes); PROX under them */
static uint32_t pz_sp[3] PZ_RAM;
static uint8_t pz_lit[4] PZ_RAM;
C2_IN static void pz_ports(void)
{
    static const char N[3][4] C2_RO = {"USB", "TRS", "BT"}, W[3][5] C2_RO = {"IN", "OUT", "PROX"};
    static const char ST[3][5] C2_RO = {"OFF", "MIDI", "WAIT"};
    uint32_t i, b = (uint32_t)bt_get();
    cv_oy = 0;                                          /* (pz_text's rows are the strip's) */
    if (mi_w != pz_sp[0]) { pz_lit[midi_in_source[(mi_w - 1u) % MQ] == 2u ? 2 : 0] = 6; pz_sp[0] = mi_w; }   /* (its
                                                         * lights as tech_ports's, their own count: tech_ports out of
                                                         * this segment's calls, its place in the slot as it was) */
    if (mo_w != pz_sp[1]) { pz_lit[1] = 6; pz_sp[1] = mo_w; }
    if (um.msgs != pz_sp[2]) { pz_lit[2] = 6; pz_sp[2] = um.msgs; }
    for (i = 0; i < 3u; i++) {
        int32_t x = 6 + (int32_t)i * 77, on = i == 0u ? usb.up : i == 1u ? 1 : b != 0u;
        uint32_t li = i == 1u ? 2u : 0u;
        cv_frame(x, 4, 73, 110, on ? T_THEME : T_LINE);
        pz_text(x + 6, 12, N[i], PZ_SM, T_TEXT, T_BG, 0);
        cv_clip_text(x + 6, 42 - AF_X_CAP_Y, &AF_X, i == 0u ? ST[!usb.up ? 0 : usb.config ? 1 : 2] : i == 1u ? W[0] :
                     bt_vname(b), T_TEXT, cv_bg, 62);
        cv_rect(x + 6, 70, 10, 10, (i == 2u ? b == 2u && pz_lit[0] : pz_lit[li]) ? heat_col(200) : T_RAISE);
        cv_text(x + 20, 70 - AF_X_CAP_Y, &AF_X, W[0], T_TEXT);
        if (i != 1u) {
            cv_rect(x + 6, 92, 10, 10, (i == 2u ? b == 2u : 1) && pz_lit[1] ? heat_col(120) : T_RAISE);
            cv_text(x + 20, 92 - AF_X_CAP_Y, &AF_X, W[1], T_TEXT);
        }
    }
    if (b >= 2u) {
        cv_text(6, 122 - AF_X_CAP_Y, &AF_X, W[2], T_TEXT);
        cv_rect(52, 124, 182, 6, T_RAISE);
        cv_rect(52, 124, mod_prox * 182 / 32767, 6, heat_col(64 + mod_prox / 200));
    }
    for (i = 0; i < 3u; i++)
        if (pz_lit[i]) pz_lit[i]--;
}
/* EDIT > PLAY / ALLOC at rest (round 4, the owner: "a few big voice bars, 4/8 big, POLY and GLIDE big labels, no 1-8
 * digits"): its count large at the left, its mode and GLIDE 16 px under it, the voices as tall bars at the right (as
 * many as it may sound), each its level now on the thermal ramp */
C2_IN static void pz_voice(const track_t *t, const page_t *pg)
{
    uint32_t i, nv = trk_nvoice(t) ? trk_nvoice(t) : NVOICE, active = 0;
    int32_t h = (int32_t)cv_h, bw, x0 = 60;
    char b[24];
    (void)pg;
    for (i = 0; i < NVOICE; i++) active += t->v[i].active && t->v[i].stage != 4u;
    fmt_int(b, (int32_t)active); str_cat(b, "/", 2); fmt_cat(b, (int32_t)nv);
    cv_text(8, 8 - AF_X_CAP_Y, &AF_X, b, T_MID);       /* (v1.9.3, JIANT FM V10.9.07's pages: the voices sounding small;
                                                         * the mode and GLIDE the cards') */
    bw = (234 - x0) / (int32_t)nv;
    for (i = 0; i < nv; i++) {
        int32_t lv = 0, bh, x = x0 + (int32_t)i * bw;
        if (t->v[i].stage && t->v[i].stage < 4u)
            lv = (int32_t)(((int64_t)t->v[i].env * 1000) >> 24);
        bh = lv * (h - 16) / 1000;
        cv_rect(x, 8, bw - 4, h - 16, T_RAISE);
        if (bh > 0)
            cv_rect(x, h - 8 - bh, bw - 4, bh, heat_col(60 + lv * 190 / 1000));
    }
}
/* EDIT > FILTER at rest (round 4, the owner: "much more attractive"): ed_resp's response over the panel, a thick curve
 * in the track's colour, the area under it filled, fading down; the decades and unity fine and faint; the cutoff a line
 * and a glowing node, the resonance's peak a node; its type on a 16 px tag. No small words */
C2_IN static void pz_filter(const track_t *t, const page_t *pg)
{
    int16_t *vp;
    const param_desc_t *d;
    int32_t r[4], k, x, py = 0, xc, h = (int32_t)cv_h, top = 26, bot = h - 6, yc, ypk = 999, xpk = 0;
    uint32_t ty = ft_of(t->p);
    uint16_t tc = TRK_COL[(uint32_t)(t - trk) % 6u];
    for (k = 0; k < 4; k++) {
        d = page_desc(pg, (uint32_t)k, &vp);
        r[k] = d ? clamp(RATIO(d, enum_rank(d, *vp)), 0, 1000) : 0;
    }
    xc = 10 + r[1] * 216 / 1000;
#define PZ_FY(y) (top + ((y) - 8) * (bot - top) / 96)
#define PZ_FX(x) (4 + ((x) - 10) * 232 / 216)
    for (k = 0; k < 3; k++)                             /* the decades, unity: fine, faint */
        for (x = top; x < bot; x += 4) cv_pset(PZ_FX(64 + k * 54), x, T_LINE);
    for (x = 4; x < 236; x += 4) cv_pset(x, PZ_FY(62), T_LINE);
    for (x = 10; x <= 226; x++) {
        int32_t y = PZ_FY(ed_resp(ty, x, xc, r[2])), sx = PZ_FX(x), sx1 = PZ_FX(x + 1), c, yy, nc = (bot - y) / 6 + 1;
        for (yy = y + 2, c = 0; yy < bot; yy += 6, c++)  /* under it: filled, fading down */
            cv_rect(sx, yy, sx1 - sx > 0 ? sx1 - sx : 1, yy + 6 < bot ? 6 : bot - yy, ux_mix(T_BG, tc, 46 - c * 46 / nc));
        if (y < ypk) { ypk = y; xpk = sx; }
        if (x > 10)
            cv_line_t(PZ_FX(x - 1), py, sx, y, tc, 3);
        py = y;
    }
    yc = PZ_FY(ed_resp(ty, xc, xc, r[2]));
    cv_rect(PZ_FX(xc), top, 1, bot - top, ux_mix(T_BG, HUD_YE, 45));   /* the cutoff: a line, a glowing node */
    cv_rect(PZ_FX(xc) - 5, yc - 5, 11, 11, ux_mix(T_BG, HUD_YE, 25));
    cv_rect(PZ_FX(xc) - 3, yc - 3, 7, 7, ux_mix(T_BG, HUD_YE, 60));
    cv_rect(PZ_FX(xc) - 1, yc - 1, 3, 3, HUD_YE);
    if (r[2] > 80 && ypk < 999) {                       /* the resonance's peak */
        cv_rect(xpk - 3, ypk - 3, 7, 7, ux_mix(T_BG, T_TEXT, 50));
        cv_rect(xpk - 1, ypk - 1, 3, 3, T_TEXT);
    }
#undef PZ_FY
#undef PZ_FX
    {                                                   /* (its type at the top right: the live poster's tab is at the left) */
        const char *tn = PN_AT(N_FTYPE, ty);
        int32_t q = pz_fit(tn, 112, PZ_SM, 208);
        pz_tag(234 - pz_text(0, 0, tn, q, 0, 0, 0) - 8, 2, tn, 120, TRK_INK((uint32_t)(t - trk)), tc);
    }
}
/* WAVE's sound pages at rest (round 4, the owner: the orbit filling the area, the words and the MIX scope gone):
 * ui_byte.c hud_wave's PHASE ORBIT alone, centred, as large as the panel holds: POS's neighbours faint, its own in the
 * rainbow, the satellite running it. 0: no formula (the page's own) */
C2_IN static int pz_orbit(const track_t *t)
{
    enum { NP = 64u };
    uint32_t tq[NP], i, k, fix = 0, pos = (uint32_t)clamp(t->p[P_E1], 0, 127), si = anim_fr % NP;
    uint8_t v[NP];
    int32_t h = (int32_t)cv_h, R = h / 2 - 5, cx = 120, cy = h / 2;
    const char *s = ub_text(t, &fix);
    gq_work_t *w = ub_ws();
    if (!s || !ub_compile(w, s))
        return 0;
    for (i = 0; i < 64u; i += 2u)
        cv_pset(cx + (R * og_cos(i * 1024u) >> 15), cy + (R * og_sin(i * 1024u) >> 15), T_DIM);
    cv_rect(cx - R - 6, cy, 2 * R + 13, 1, T_SURF);
    cv_rect(cx, cy - R - 6, 1, 2 * R + 13, T_SURF);
    for (k = 0; k < 3u; k++) {
        int32_t pp = clamp((int32_t)pos + (k == 0u ? -24 : k == 1u ? 24 : 0), 0, 127), px = 0, py = 0;
        for (i = 0; i < NP; i++) tq[i] = i * 8192u / NP;
        memset(w->st, 0, sizeof w->st);
        ub_run(w, tq, NP, (uint32_t)pp * 516u, v);
        for (i = 0; i <= NP; i++) {
            int32_t xx = cx + ((int32_t)v[i % NP] - 128) * R / 128, yy = cy - ((int32_t)v[(i + NP / 4u) % NP] - 128) * R / 128;
            if (i) cv_line_t(px, py, xx, yy, k == 2u ? sh_rain(128 + (cy - yy) * 128 / R) : ux_mix(T_BG, HUD_BL, 50), k == 2u ? 3 : 1);
            px = xx; py = yy;
        }
        if (k == 2u) {
            int32_t sx = cx + ((int32_t)v[si] - 128) * R / 128, sy = cy - ((int32_t)v[(si + NP / 4u) % NP] - 128) * R / 128;
            cv_rect(sx - 3, sy - 3, 7, 7, HUD_YE);
        }
    }
    return 1;
}
/* EDIT > FOCUS at rest (round 4, the owner: "a 2x4 grid of fewer, bigger cells, no tiny text"): the knob picked, its
 * name and value 16 px and larger, its bar thick on the thermal ramp (a MOD's reach over it in the track's colour); the
 * eight as two rows of four cells, each its name 16 px (13 at least) and its value a bar, the one picked filled */
C2_IN static void pz_focus(const track_t *t)
{
    uint32_t k = focus_k(), i, tr = (uint32_t)(t - trk) % 6u;
    int32_t j = focus_slot(k), r, fill, px;
    const param_desc_t *d = track_desc(t, P_E0 + k);
    uint16_t tc = TRK_COL[tr], ink = TRK_INK(tr);
    /* (v1.9.3, JIANT FM V10.9.07's pages: the knob picked, its name and value, the cards'; its bar here) */
    r = clamp(RATIO(d, enum_rank(d, t->p[P_E0 + k])), 0, 1000);
    fill = r * 220 / 1000;
    for (px = 0; px < 220; px += 2)
        if (px < fill) cv_rect(10 + px, 26, 2, 16, heat_col(px * 256 / 220));
        else if (!(px % 6)) cv_rect(10 + px, 33, 1, 2, T_LINE);
    cv_rect(9 + fill, 21, 3, 26, HUD_YE);
    if (j >= 0) {
        const param_desc_t *da = track_desc(t, P_M1AMT + 3u * (uint32_t)j);
        int32_t am = t->p[P_M1AMT + 3u * (uint32_t)j], sp = (am < 0 ? -am : am) * 220 / (da->max > 0 ? 2 * da->max : 1);
        int32_t x0 = clamp(fill - sp, 0, 220), x1 = clamp(fill + sp, 0, 220);
        cv_rect(10 + x0, 46, x1 - x0 + 1, 4, tc);
    }
    for (i = 0; i < 8u; i++) {
        const param_desc_t *di = track_desc(t, P_E0 + i);
        int32_t x = 4 + (int32_t)(i & 3u) * 59, y = 64 + (int32_t)(i >> 2) * 38;
        uint16_t bg = i == k ? tc : T_RAISE;
        r = di ? clamp(RATIO(di, enum_rank(di, t->p[P_E0 + i])), 0, 1000) : 0;
        cv_rect(x, y, 56, 32, bg);
        if (di && di->label && di->label[0] != '-')
            pz_text(x + 3, y + 5, di->label, pz_fit(di->label, 50, PZ_SM, 160), i == k ? ink : T_TEXT, bg, 0);   /* (160: B's
                                                         * capitals' 10 px at the least) */
        cv_rect(x + 4, y + 25, 48 * r / 1000 + 1, 3, i == k ? ink : heat_col(r * 256 / 1000));
    }
}
/* (round 3, the owner: every rest page as FX's: the picture over the panel, every word B or larger, nothing floating) a
 * lens page at rest or on the live poster (ui_graph.c draw_graph, gfx_big set): its words promoted to B (gfx.c
 * GFX_BIG), its family's picture as the lens draws it, or its own layout here. 0: the page's own path (promoted too) */
C2_IN static int pz_lz_rest_c2(const track_t *t, const page_t *pg)
{
    if (!ui.home && pg->id[0] == G_MIDI && pg->id[1] == G_MIDI) {   /* (GLO > PORTS: ui_tech.c tech_graph's G_MIDI) */
        pz_ports();
        return 1;
    }
    if (ui.home || !lz_on())                            /* (HOME, the pages without a lens: their own path, its words B;
                                                         * v1.9.3 HOME > TRACKS its own words) */
        return ui.home && ui.hlv == 3u ? 0 : 2;
    switch (lz_fam()) {
    case LZ_FX:
        cv_oy = 0;
        if (!pz_fx_rest_c2(t, pg))
            graph_fx_lz(t, pg);
        return 1;
    case LZ_EDIT:
        cv_oy = 0;
        if (pg->id[0] == P_VOICE || pg->id[0] == P_ALLOC) {
            pz_voice(t, pg);
            return 1;
        }
        if (pg->id[0] == P_FTYPE) {
            pz_filter(t, pg);
            return 1;
        }
        if (pg->graph == GR_FOCUS) {
            pz_focus(t);
            return 1;
        }
        if (trk_engp(t) == &ENG_WAVE && pg->graph != GR_SWARM && (pg->scope == SC_ENGINE ||
            (pg->fam == FAM_EDIT && pg->graph == GR_NONE)) && pz_orbit(t))
            return 1;
        return graph_edit_lz(t, pg) ? 1 : 2;           /* (2: DRUM-W's pages, its own path, its words B too) */
    case LZ_ENV:
        cv_oy = 0;
        if (pg->graph == GR_ADSR) {
            pz_env(t, pg);
            return 1;
        }
        return graph_env_lz(t, pg) ? 1 : 2;
    case LZ_MOD: cv_oy = 0; return graph_mod_lz(t, pg);
    case LZ_KEY: cv_oy = 0; return graph_key_lz(t, pg);
    case LZ_GLO:
        if (pg->id[0] != G_TRKS)
            return 2;
        cv_oy = 0;
        graph_system();
        return 1;
    default:                                            /* (v1.9.3: SEQ's, SAVE's, the lists' and grids' pages under the
                                                         * words: their own path, their words as they were) */
        return 0;
    }
}
BTAPP_FN static int pz_lz_rest(const track_t *t, const page_t *pg)
{
    int r;
    gfx_big = 2;                                        /* (the panel's own words as B: gfx.c GFX_BIG) */
    r = pz_lz_rest_c2(t, pg);
    if (r == 1)
        return 1;
    if (!r)
        gfx_big = 1;                                    /* (a page not laid out here: its words as they were) */
    return 0;
}
/* ------------------------------------------------------------------------- RADIO's CAPTURE, HARM --- */
/* (v1.9.0, alien_smp_ui.c xa_draw) RADIO's CAPTURE at rest and on the live poster: the station and where it plays 16 px
 * (right of the tab when live), the song as a strip (its sections' edges, the loop START .. START + LENGTH lit, the
 * playhead), the loop's bounds large, what a key does 16 px: a white stores the loop in SLOT, a black plays it */
BTAPP_FN static void pz_bs(char *s, uint32_t t16) { fmt_cat(s, (int32_t)(t16 >> 4) + 1); str_cat(s, ".", 48u - str_len(s)); fmt_cat(s, (int32_t)(t16 & 15u) + 1); }
BTAPP_FN static void pz_xcap(const xa_in_t *r, uint32_t on, uint32_t sel, int32_t xx, int32_t y, int32_t w)
{
    char s[48];
    uint32_t bars = r->f.bars ? r->f.bars : 1u, s16 = (uint32_t)(xc_v[0] - 1) * 16u + (uint32_t)(xc_v[1] - 1), li = (uint32_t)clamp(xc_v[2], 0, 7), k, b = 0;
    uint32_t e16 = s16 + (1u << li), now = (r->t >> 12) % (bars * 16u);
    int32_t lx = xx + 4, sw = xx + w - 4 - lx, sy = y + 24, x0, x1;
    if (!on) {
        pz_text(lx, y + 4, "RADIO OFF", PZ_Q, T_MID, T_BG, 0);
        pz_text(xx + (w - pz_text(0, 0, "BAND ON TO CAPTURE", PZ_Q, 0, 0, 0)) / 2, y + 50, "BAND ON TO CAPTURE", PZ_Q, T_TEXT, T_BG, 0);
        return;
    }
    str_cpy(s, XA_GNAME_OF(r->gen), sizeof s); str_cat(s, " ", sizeof s - str_len(s)); fmt_cat(s, (int32_t)r->dial + 1);
    pz_text(lx, y + 4, s, PZ_Q, T_THEME, T_BG, 0);
    str_cpy(s, "LIVE ", sizeof s); pz_bs(s, now);
    pz_text(xx + w - 4 - pz_text(0, 0, s, PZ_Q, 0, 0, 0), y + 4, s, PZ_Q, T_TEXT, T_BG, 0);
    cv_rect(lx, sy + 6, sw, 2, T_LINE);                 /* the song: its sections' edges */
    for (k = 0; k < r->f.n; k++) { cv_rect(lx + (int32_t)(b * (uint32_t)sw / bars), sy + 2, 1, 10, T_MID); b += r->f.len[k]; }
    x0 = lx + (int32_t)(s16 * (uint32_t)sw / (bars * 16u)); x1 = lx + (int32_t)(e16 * (uint32_t)sw / (bars * 16u));
    if (x1 > lx + sw) x1 = lx + sw;
    cv_rect(x0, sy, x1 - x0 > 2 ? x1 - x0 : 2, 14, T_THEME);   /* the loop */
    cv_rect(lx + (int32_t)(now * (uint32_t)sw / (bars * 16u)), sy - 3, 2, 20, T_TEXT);   /* the playhead */
    str_cpy(s, "", sizeof s); pz_bs(s, s16); str_cat(s, " - ", sizeof s - str_len(s)); pz_bs(s, e16);
    k = (uint32_t)pz_fit(s, w - 16, 512, PZ_Q);
    pz_text(xx + (w - pz_text(0, 0, s, (int32_t)k, 0, 0, 0)) / 2, y + 46, s, (int32_t)k, T_TEXT, T_BG, 0);
    str_cpy(s, "WHITE: STORE IN ", sizeof s); fmt_cat(s, (int32_t)sel + 1);
    pz_text(xx + (w - pz_text(0, 0, s, PZ_Q, 0, 0, 0)) / 2, y + 84, s, PZ_Q, T_THEME, T_BG, 0);
    pz_text(xx + (w - pz_text(0, 0, "BLACK: LISTEN", PZ_Q, 0, 0, 0)) / 2, y + 104, "BLACK: LISTEN", PZ_Q, T_MID, T_BG, 0);
}
/* (v1.9.0) RADIO's HARM (in the second segment; its words through the Bluetooth one's pz_text, as pz_voice's): FOLLOW or FREE large, then 16 px the key it follows (the project's ROOT and SCALE) or that each
 * song keeps its own, and the key the station plays in now */
C2_IN static void pz_xharm(const track_t *t, const xa_in_t *r, uint32_t on, int32_t xx, int32_t y, int32_t w)
{
    static const char NN[] C2_RO = "C C#D D#E F F#G G#A A#B ";
    char s[48], n[3];
    int32_t q;                                          /* (v1.9.3, JIANT FM V10.9.07's pages: FOLLOW / FREE the card's) */
    uint32_t i;
    if (xa.hfree) str_cpy(s, "EACH SONG ITS OWN KEY", sizeof s);
    else {
        i = (uint32_t)clamp(t->p[P_ROOT], 0, 11) * 2u; n[0] = NN[i]; n[1] = NN[i + 1u] == ' ' ? 0 : NN[i + 1u]; n[2] = 0;
        str_cpy(s, "PROJECT ", sizeof s); str_cat(s, n, sizeof s - str_len(s));
        str_cat(s, " ", sizeof s - str_len(s)); str_cat(s, desc_nm(&TP[P_SCALE], clamp(t->p[P_SCALE], 0, N_SCALE_N - 1)), sizeof s - str_len(s));
    }
    q = pz_fit(s, w - 8, 320, 208);
    pz_text(xx + (w - pz_text(0, 0, s, q, 0, 0, 0)) / 2, y + 74, s, q, T_TEXT, T_BG, 0);
    if (on) {
        i = ((uint32_t)(XA_SONGS[r->gen % XA_NS].rsv[1] >> 4) + 12u + (uint32_t)(int32_t)r->tr) % 12u * 2u;
        n[0] = NN[i]; n[1] = NN[i + 1u] == ' ' ? 0 : NN[i + 1u]; n[2] = 0;
        str_cpy(s, XA_GNAME_OF(r->gen), sizeof s); str_cat(s, " IN ", sizeof s - str_len(s)); str_cat(s, n, sizeof s - str_len(s));
    } else str_cpy(s, "RADIO OFF", sizeof s);
    q = pz_fit(s, w - 8, 320, 208);
    pz_text(xx + (w - pz_text(0, 0, s, q, 0, 0, 0)) / 2, y + 104, s, q, on ? T_MID : T_DIM, T_BG, 0);
}
/* -------------------------------------------------------------------------------- SAVE (round 4) --- */
/* (round 4, the owner: "too many tiny things": fewer, bigger) SAVE's lens panels, drawn here when the segment is this
 * build's (ui_graph.c draw_graph; else ui_lzsave.c's): USER a page of eight slots as large tiles (4 x 2, the page the
 * slot picked is on, its dots under them); PRESETS the engine as one line, then four rows of names 16 px; PROJECTS the
 * library's projects as cards, the number large, the name, its four sections as strips (no lettered boxes) */
C2_IN static void pz_sv_user(void)
{
    uint32_t k, pg = ui.uslot / 8u, np = (UP_SLOTS + 7u) / 8u, h = cv_h;
    int32_t th = ((int32_t)h - 16) / 2 - 4;
    for (k = pg * 8u; k < pg * 8u + 8u && k < UP_SLOTS; k++) {
        uint32_t i = k - pg * 8u;
        int32_t x = 4 + (int32_t)(i % 4u) * 59, y = 2 + (int32_t)(i / 4u) * (th + 4), q;
        int sel = k == ui.uslot, used = up_used(k);
        uint16_t bg = sel ? T_TINT : T_RAISE;
        char b[13];
        cv_rect(x, y, 56, th, bg);
        if (sel) {
            cv_frame(x, y, 56, th, T_THEME);
            cv_frame(x + 1, y + 1, 54, th - 2, T_THEME);
        }
        up_slot_label(b, k);
        pz_text(x + 5, y + 5, b, PZ_SM, sel ? T_THEME : used ? T_TEXT : T_DIM, bg, 0);
        if (used) {
            up_name(k, b);                              /* (whole: a line, else two, B's size at the least) */
            q = pz_fit(b, 48, 224, 160);
            if (pz_text(0, 0, b, q, 0, 0, 0) <= 48)
                pz_text(x + 5, y + th - 5 - q / 16, b, q, T_TEXT, bg, 0);
            else
                pz_wrap(x + 5, y + th - 28, 48, b, 160, 13, T_TEXT, T_TEXT, bg, 1, 0);
        }
    }
    for (k = 0; k < np; k++)                            /* the pages: a dot each, the one shown wide */
        cv_rect(120 - (int32_t)np * 9 + (int32_t)k * 18 + (k == pg ? 0 : 3), (int32_t)h - 9, k == pg ? 14 : 8, 4,
                k == pg ? T_THEME : T_LINE);
}
C2_IN static void pz_sv_presets(void)
{
    uint32_t total, now = preset_pos(&total), cur = pl_at(&total), e, k, i, first, rows, he;
    int32_t rh = 26, y0 = 28, w;
    char b[24];
    he = total ? preset_at(cur, &k) : TSEL->eng_req;
    str_cpy(b, he < NENGINES ? ENGINES[he]->name : "USER", 12);
    str_cat(b, " \xB7 ", 4);
    fmt_cat(b, (int32_t)total);
    w = pz_text(6, 4, b, PZ_SM, T_THEME, T_BG, 0);
    cv_rect(6, 23, 228, 1, T_LINE);
    (void)w;
    if (!total) {
        pz_text(6, y0 + 8, "NO FAVORITES", PZ_SM, T_TEXT, T_BG, 0);
        return;
    }
    rows = ((uint32_t)cv_h - (uint32_t)y0) / (uint32_t)rh;
    first = cur < rows / 2u ? 0u : cur - rows / 2u;
    if (total > rows && first + rows > total)
        first = total - rows;
    for (i = first; i < total && i < first + rows; i++) {
        int32_t y = y0 + (int32_t)(i - first) * rh, q;
        int sel = i == cur;
        uint16_t bg = sel ? T_TINT : T_BG;
        char nm[13];
        const char *en;
        e = preset_at(i, &k);
        if (e == NENGINES) { up_name(k, nm); en = "USER"; }
        else { str_cpy(nm, ENGINES[e]->presets[k].name, sizeof nm); en = ENGINES[e]->name; }
        if (sel)
            cv_rect(2, y, 236, rh - 2, bg);
        if (i == now)
            cv_rect(4, y + 6, 4, rh - 14, T_ACCENT);
        q = pz_fit(nm, e != TSEL->eng_req ? 150 : 200, 288, 208);
        pz_text(12, y + (rh - 2 - q / 16) / 2, nm, q, T_TEXT, bg, 0);
        if (e != TSEL->eng_req)
            pz_text(234 - pz_text(0, 0, en, 176, 0, 0, 0), y + (rh - 2 - 11) / 2, en, 176, T_MID, bg, 0);
        else if (favorite_has(e, k))
            pz_text(222, y + (rh - 2 - 16) / 2, "*", PZ_SM, T_ACCENT, bg, 0);
    }
}
C2_IN static void pz_sv_lib(void)
{
    uint32_t i, j;
    int32_t h = (int32_t)cv_h, ch = (h - 6) / 2 - 2;
    for (i = 0; i < NSONG && i < 6u; i++) {
        int32_t x = 4 + (int32_t)(i % 3u) * 78, y = 2 + (int32_t)(i / 3u) * (ch + 4), q;
        int cur = i == song_cur && !song_draft, pick = i == song_save_target;
        uint16_t bg = pick ? T_TINT : T_RAISE;
        char b[4], nm[13];
        cv_rect(x, y, 74, ch, bg);
        if (pick) {
            cv_frame(x, y, 74, ch, T_THEME);
            cv_frame(x + 1, y + 1, 72, ch - 2, T_THEME);
        }
        fmt_int(b, (int32_t)i + 1);
        pz_text(x + 6, y + 5, b, 320, cur ? T_THEME : T_TEXT, bg, 0);
        if (cur)
            str_cpy(nm, graph_project_used(0) ? graph_project_name(0) : "", sizeof nm);
        else
            str_cpy(nm, lib.name[i], sizeof nm);
        if (!nm[0] && (cur ? graph_project_used(0) : (lib.mask[i] & 1u)))
            str_cpy(nm, "USED", sizeof nm);
        q = pz_fit(nm[0] ? nm : "--", 64, 224, 160);     /* (whole: a line, else two) */
        if (pz_text(0, 0, nm[0] ? nm : "--", q, 0, 0, 0) <= 64)
            pz_text(x + 6, y + ch - 17 - q / 16, nm[0] ? nm : "--", q, nm[0] ? T_TEXT : T_DIM, bg, 0);
        else
            pz_wrap(x + 6, y + 29, 64, nm, 160, 13, T_TEXT, T_TEXT, bg, 1, 0);
        for (j = 0; j < 4u; j++) {                      /* its four sections: strips (no letters) */
            int used = cur ? graph_project_used(j) : (int)((lib.mask[i] >> j) & 1u);
            cv_rect(x + 6 + (int32_t)j * 16, y + ch - 10, 14, 5, used ? T_THEME : T_LINE);   /* (THEME: lz_sec's
                                                         * colours' code is pinned in the slot) */
        }
    }
}
C2_IN static int pz_save_c2(const page_t *pg)
{
    if (pg->graph == GR_TOOLS || SONG_TRK(pg) || SONG_PARTS(pg) || pg->graph == GR_SONG)
        return 0;
    if (pg->graph == GR_SLOTS) {
        if (save_level() == SV_PROJ)
            return 0;
        pz_sv_lib();
        return 1;
    }
    if (pg->graph == GR_USER) {
        pz_sv_user();
        return 1;
    }
    pz_sv_presets();
    return 1;
}
BTAPP_FN static int pz_save(const page_t *pg) { return pz_save_c2(pg); }
