/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Juan Ignacio Antonucci (Juan Jiant) */
/* (0.8.5) the lens panels of ENV, LFO . MOD, SCL . ARP and GLO (ui_lens.c), as the approved mock-up's; included by
 * ui_graph.c after ui_lzedit.c (ed_cap, ed_chip). The canvas is the lens's panel (240 x 140, x 4..236).
 *   ENV  TRACKS: the six tracks' envelopes as tiles (the selected one tinted, its live level a dot; DEST: the three
 *        amounts under each); ENV keeps graph_adsr / the DEST columns; STAGE: the envelope with the stage picked
 *        shaded, the stage's own curve large under it, its time */
/* track t's envelope in the box (x, y, w, h): attack straight, decay and release as three bends, sustain flat */
static void env_mini(const track_t *t, int32_t x, int32_t y, int32_t w, int32_t h, uint16_t c, int32_t th)
{
    int32_t a = 2 + t->p[P_ATK] * (w / 4) / 127, d = 3 + t->p[P_DEC] * (w / 4) / 127, r = 3 + t->p[P_REL] * (w / 4) / 127;
    int32_t s = t->p[P_SUS] * h / 127, b = y + h, x1 = x + a, x3 = x + w - r, k, px = x1, py = y;
    cv_line_t(x, b, x1, y, c, th);
    for (k = 1; k <= 4; k++) {                          /* (1/2, 3/4, 7/8, 15/16 of the way) */
        int32_t xx = x1 + d * k / 4, yy = b - s - (h - s) / (1 << k);
        cv_line_t(px, py, xx, yy, c, th);
        px = xx;
        py = yy;
    }
    cv_line_t(px, py, x3, b - s, c, th);
    px = x3;
    py = b - s;
    for (k = 1; k <= 4; k++) {
        int32_t xx = x3 + r * k / 4, yy = b - (k == 4 ? 0 : s / (1 << k));
        cv_line_t(px, py, xx, yy, c, th);
        px = xx;
        py = yy;
    }
}
static int32_t env_now(const track_t *t)                /* the loudest voice's level now, 0..1000 (-1: none) */
{
    int32_t lv = -1;
    uint32_t i;
    for (i = 0; i < NVOICE; i++)
        if (t->v[i].stage && t->v[i].stage < 4u)
            lv = clamp((int32_t)(((int64_t)t->v[i].env * 1000) >> 24), lv, 1000);
    return lv;
}
static void graph_env_tracks(int dest)
{
    uint32_t c, k;
    for (c = 0; c < NTRK; c++) {
        const track_t *t = &trk[c];
        int32_t x = 4 + (int32_t)(c % 3u) * 78, y = 2 + (int32_t)(c / 3u) * 68, sel = c == song.sel, lv;
        uint16_t bg = sel ? T_TINT : T_RAISE, ink = c >= trk_live ? T_DIM : sel ? T_THEME : T_TEXT;
        char n[3] = {'T', (char)('1' + c), 0};
        cv_rect(x, y, 76, 66, bg);
        if (sel) {
            cv_rect(x, y, 76, 1, T_THEME); cv_rect(x, y + 65, 76, 1, T_THEME);
            cv_rect(x, y, 1, 66, T_THEME); cv_rect(x + 75, y, 1, 66, T_THEME);
        }
        cv_text(x + 4, y + 4 - AF_X_CAP_Y, &AF_X, n, ink);
        cv_clip_text(x + 22, y + 4 - AF_X_CAP_Y, &AF_X, trk_engp(t)->name, c >= trk_live ? T_DIM : T_TEXT, bg, 50);
        env_mini(t, x + 5, y + 16, 66, dest ? 34 : 44, c >= trk_live ? T_DIM : heat_col(150), sel ? 2 : 1);
        if (!dest && (lv = env_now(t)) >= 0)
            og_node((x + 70) * 16, (y + 60 - lv * 44 / 1000) * 16, 2, T_TEXT);
        for (k = 0; dest && k < 3u; k++) {              /* FILTER PITCH SHAPE: a bar each from the middle */
            int32_t v = t->p[P_ED_FLT + k], w = v * 34 / 128;
            cv_rect(x + 5, y + 54 + (int32_t)k * 4, 66, 1, T_LINE);
            cv_rect(w < 0 ? x + 38 + w : x + 38, y + 53 + (int32_t)k * 4, w < 0 ? -w : w ? w : 1, 3,
                    k == 0u ? T_THEME : k == 1u ? T_ACCENT : T_MID);
        }
    }
}
static void graph_stage(const track_t *t)
{
    static const char *const SN[4] = {"ATTACK", "DECAY", "SUSTAIN", "RELEASE"};
    uint32_t sg = ui.stage & 3u, id = P_ATK + sg;
    int32_t a = 2 + t->p[P_ATK] * 56 / 127, d = 3 + t->p[P_DEC] * 56 / 127, r = 3 + t->p[P_REL] * 56 / 127;
    int32_t x0 = 10, x1 = x0 + a, x2 = x1 + d, x3 = 226 - r, sx[5] = {x0, x1, x2, x3, 226}, x, py = 0;
    int32_t s = t->p[P_SUS] * 1000 / 127, v = t->p[id] * 1000 / 127;
    const char *u = "";
    char b[24];
    cv_rect(sx[sg], 4, sx[sg + 1u] - sx[sg], 40, T_TINT);   /* the stage picked, on the whole envelope */
    env_mini(t, 10, 6, 216, 36, T_MID, 1);
    for (x = 0; x <= 216; x++) {                        /* its own shape, large: up, down to SUS, held, down to 0 */
        int32_t q = x * 1000 / 216, e = 1000 - (int32_t)((int64_t)(1000 - q) * (1000 - q) * (1000 - q) / 1000000), y;
        y = sg == 0u ? q : sg == 1u ? 1000 - (1000 - s) * e / 1000 : sg == 2u ? s : s - s * e / 1000;
        if (sg == 0u)                                   /* (ATK: slow or fast as it is) */
            y = 1000 - (int32_t)((int64_t)(1000 - q) * (1000 - q) / 1000) * (1000 - v / 2) / 1000 - (1000 - q) * v / 2000;
        y = 122 - y * 66 / 1000;
        if (x)
            cv_line_t(10 + x - 1, py, 10 + x, y, heat_y(y, 56, 122, T_THEME), 2);
        py = y;
    }
    cv_rect(10, 124, 217, 1, T_RAISE);
    ed_cap(10, 50, SN[sg], T_THEME);
    param_format(&TP[id], t->p[id], b, &u);
    str_cat(b, u, 24 - str_len(b));
    cv_text_r(226, 50 - AF_X_CAP_Y, &AF_X, b, T_TEXT, T_SURF);
    cv_text(10, 128 - AF_X_CAP_Y, &AF_X, "0", T_TEXT);
    cv_text_r(226, 128 - AF_X_CAP_Y, &AF_X, sg == 2u ? "HELD" : b, T_TEXT, T_SURF);
}
/* the lens's panel for ENV's page pg (1), else 0 (its own) */
static int graph_env_lz(const track_t *t, const page_t *pg)
{
    if (STAGE_PAGE(pg))
        graph_stage(t);
    else if (FELUCCA_ENVX && pd_level() == 0u)       /* (V10.7.32: TRACKS out, core.h) */
        graph_env_tracks(pg->id[0] != P_ATK);
    else
        return 0;
    return 1;
}

/* LFO . MOD  MOD: the matrix as a net, the sources down the left (those a slot reads lit), a curve from each slot's
 *            source to its box D1..D4 on the right (DEST, AMT as a bar), the slot KNOB 1 picked framed, a pulse
 *            running along its curve; LFO: graph_lfo under "RATE . WAVE"; LFO DEST: the LFO small on the left, the four
 *            amounts as rows, each lit by what it sends now; MSEQ, MSEQ 2: graph_mseq under its caption */
static void graph_mod_net(const track_t *t)
{
    uint32_t k;
    for (k = 0; k < NMSLOT; k++) {
        const int16_t *p = &t->p[P_M1SRC + 3u * k];
        int32_t y = 4 + (int32_t)k * 33, on = p[0] && p[1], sel = k == mod_ui_slot, sy = y + 11, w;
        uint16_t bg = sel ? T_TINT : T_RAISE, lc = sel ? T_THEME : on ? T_MID : T_DIM;
        char b[16];
        const char *u = "";
        cv_text(6, sy - AF_X_CAP_Y, &AF_X, PN_AT(N_MSRC, clamp(p[0], 0, MS_N - 1)), on ? T_TEXT : T_DIM);
        if (on) {
            cv_rect(58, sy, 100, 1, lc);
            if (sel && !ANIM_OFF())
                og_node((58 + (int32_t)(anim_fr * 3u % 100u)) * 16, sy * 16, 2, T_TEXT);
        } else
            cv_text(124, y + 9 - AF_X_CAP_Y, &AF_X, "----", T_DIM);
        cv_rect(160, y, 72, 26, bg);
        if (sel) {
            cv_rect(160, y, 72, 1, T_THEME); cv_rect(160, y + 25, 72, 1, T_THEME);
            cv_rect(160, y, 1, 26, T_THEME); cv_rect(231, y, 1, 26, T_THEME);
        }
        b[0] = 'D'; b[1] = (char)('1' + k); b[2] = ' '; b[3] = 0;
        str_cpy(b + 3, on ? mod_dst_name(t, p[1]) : "OFF", 13);
        cv_clip_text(165, y + 5 - AF_X_CAP_Y, &AF_X, b, on ? T_TEXT : T_DIM, bg, 64);
        param_format(&TP[P_M1AMT], p[2], b, &u);
        w = p[2] * 30 / 128;
        cv_rect(166, y + 17, 60, 2, T_LINE);
        if (on && w)
            cv_rect(w < 0 ? 196 + w : 196, y + 16, w < 0 ? -w : w, 4, p[2] < 0 ? T_ACCENT : T_THEME);
    }
}
static void lfo_cap(const track_t *t, int32_t x, int32_t y, int mode)   /* "1.18Hz . SIN" (mode: ". FREE" / ". TRIG") */
{
    const char *u = "";
    char b[32], w[12];
    if (mode && pz_k)                                   /* (v1.9.3, JIANT FM V10.9.07's pages: LFO's cards say it) */
        return;
    param_format(&TP[P_LRATE], t->p[P_LRATE], b, &u);
    str_cat(b, u, 32 - str_len(b));
    str_cat(b, " \xB7 ", 32 - str_len(b));
    param_format(&TP[P_LWAVE], t->p[P_LWAVE], w, &u);
    str_cat(b, w, 32 - str_len(b));
    if (mode)                                           /* (0.9.18) LFO, LFO 2: MODE too (LFO DEST: no room) */
        str_cat(b, t->p[P_LPHASE] < 0 ? " \xB7 FREE" : " \xB7 TRIG", 32 - str_len(b));
    ed_cap(x, y, b, T_TEXT);
}
static __attribute__((noinline)) void graph_lfodest(const track_t *t, const page_t *pg)
{
    int32_t x, py = 0, src = mulq15(t->lfo_val, t->lfo_fade), k;
    uint32_t span = 0xFFFFFFFFu / 40u, ph = t->lfo_ph - 20u * span;
    lfo_cap(t, 10, 6, 0);
    cv_rect(10, 70, 80, 1, T_RAISE);
    for (x = 0; x < 80; x++) {                          /* (two cycles, the phase now a third in) */
        int32_t y = 70 - lfo_wave((track_t *)t, ph + (uint32_t)x * span) * 44 / 32768;
        if (x)
            cv_line_t(10 + x - 1, py, 10 + x, y, T_THEME, 2);
        py = y;
    }
    cv_rect(30, 22, 1, 96, T_MID);
    og_node(30 * 16, (70 - src * 44 / 32768) * 16, 3, T_TEXT);
    for (k = 0; k < 4; k++) {                           /* the amounts, lit by the LFO now */
        int16_t *vp;
        const param_desc_t *d = page_desc(pg, (uint32_t)k, &vp);
        int32_t y = 8 + k * 32, w = *vp * 46 / 100, live = w * src / 32767;
        const char *u = "";
        char b[16];
        if (!d)
            continue;
        cv_rect(100, y, 132, 26, T_RAISE);
        ed_cap(105, y + 4, d->label, T_TEXT);
        param_format(d, *vp, b, &u);
        str_cat(b, u, 16 - str_len(b));
        cv_text_r(228, y + 4 - AF_X_CAP_Y, &AF_X, b, T_TEXT, T_RAISE);
        cv_rect(106, y + 17, 120, 2, T_LINE);
        if (w)
            cv_rect(w < 0 ? 166 + w : 166, y + 16, w < 0 ? -w : w, 4, ux_mix(T_RAISE, T_THEME, 45));
        if (live)
            cv_rect(live < 0 ? 166 + live : 166, y + 16, live < 0 ? -live : live, 4, heat_col(110 + (live < 0 ? -live : live) * 3));
    }
}
static void mseq_cap(const track_t *t, const page_t *pg)
{
    const char *u = "";
    char b[24];
    if (pg->id[0] == P_MSDIV) {                         /* MSEQ 2: "DIV 1/16" */
        str_cpy(b, "DIV ", 24);
        param_format(&TP[P_MSDIV], t->p[P_MSDIV], b + 4, &u);
        ed_cap(10, 6, b, T_ACCENT);
    } else
        ed_cap(10, 6, "MOD SRC: STEP", T_TEXT);
    str_cpy(b, "LEN ", 24);
    fmt_int(b + 4, t->p[P_MSLEN]);
    cv_text_r(228, 6 - AF_X_CAP_Y, &AF_X, b, T_TEXT, T_SURF);
}
/* the lens's panel for LFO . MOD's page pg (1), else 0 (its own) */
static int graph_mod_lz(const track_t *t, const page_t *pg)
{
    if (pg->graph == GR_MOD)
        graph_mod_net(t);
    else if (pg->graph == GR_LFO) {
        lfo_cap(t, 10, 6, 1);
        cv_oy = GOY + 12;
        graph_lfo(t, T_THEME);
    } else if (pg->id[0] == P_LD_PIT)
        graph_lfodest(t, pg);
    else if (pg->graph == GR_MSEQ || pg->id[0] == P_MSDIV) {
        mseq_cap(t, pg);
        cv_oy = GOY + 12;
        graph_mseq(t, T_THEME);
    } else
        return 0;
    return 1;
}

/* SCL . ARP  KEY: the twelve notes round a circle (C on top), the scale's lit and joined, ROOT in the accent, its name
 *            and the scale's in the middle; the scale on a keyboard under it. CHORD: the
 *            chord each degree of the key plays now (chord_build, as a key would), I..VII. ARP / ARP 2: "MODE . RATE .
 *            OCT" and the pattern it plays over a triad (OFF: "ARP OFF") */
/* (V10.6i) a note's colour: each of the twelve its own heat, C coldest .. B hottest (the user's pick B: the same note
 * the same colour on KEY, CHORD, ARP, SCENE); other palettes their theme */
static uint16_t note_col(uint32_t n)
{
    return heat_col(40 + (int32_t)(n % 12u) * 200 / 11);
}
/* (BYTE, the owner's SPHERE + READING) the scale on a wireframe sphere's equator, turning: its notes as tags where
 * they face us (ROOT in the track's colour, the one sounding yellow), the far side dots; at the right large: the note
 * sounding, the scale, a cell a degree */
BTAPP_FN static void graph_key(const track_t *t, const page_t *pg)   /* (BYTE, flash: in the segment) */
{
    const char *const *NN = N_NOTE;                   /* (eumel, flash: params.c's) */
    uint32_t mask = scale_mask(t), i, k, rt = (uint32_t)clamp(t->p[P_ROOT], 0, 11), now = last_note % 12u, nd = 0, age = 0;
    uint32_t rot = ANIM_OFF() ? 0u : anim_fr * 60u;
    int32_t H = (int32_t)graph_h(), cx = 70, cy = H / 2, R = 62, Rs = R * 80 / 100, y0 = (H - 80) / 2;   /* (v1.9.3, the owner:
                                                         * the sphere and its reading centred in rows 24 .. 173, the notes'
                                                         * tags round it, off its wires) */
    uint16_t tc = TRK_COL[(uint32_t)(t - trk) % 6u];
    const char *u = "";
    char b[16];
    (void)pg;
    for (i = 0; i < NVOICE; i++)                        /* (the note sounding: the newest voice's, else the last key's) */
        if (t->v[i].active && t->v[i].age >= age) { age = t->v[i].age; now = t->v[i].note % 12u; }
    for (k = 0; k < 3u; k++) {                          /* the sphere: three latitudes */
        int32_t sl = k == 1u ? 0 : k ? 9000 : -9000, cl = og_cos((uint32_t)(sl < 0 ? -sl : sl)), px = 0, py = 0;
        for (i = 0; i <= 40u; i++) {
            uint32_t a2 = i * 65536u / 40u;
            int32_t x = cx + (og_cos(a2) * Rs >> 15) * cl / 32768, y = cy + (og_sin((uint32_t)sl) * Rs / 32768) * 55 / 100 + ((og_sin(a2) * Rs >> 15) * cl / 32768) * 45 / 100;
            if (i) cv_line(px, py, x, y, k == 1u ? 0x2A6Fu : 0x1A4Bu);
            px = x; py = y;
        }
    }
    for (i = 0; i < 12u; i++) {                         /* the notes round its equator */
        uint32_t deg = (i + 12u - rt) % 12u, in = mask >> deg & 1u, a2 = i * 65536u / 12u + rot;
        int32_t x = cx + (og_cos(a2) * R >> 15), y = cy + (og_sin(a2) * R >> 15) * 76 / 100, front = og_sin(a2) > 0;
        if (!in) continue;
        if (front) {
            uint16_t bg = i == now ? HUD_YE : deg == 0u ? tc : HUD_BL;
            hud_tag(x - (text_w(&AF_X, NN[i]) + 4) / 2, y - 6, NN[i], i == now || deg == 0u ? 0x0000u : T_TEXT, bg);
        } else
            cv_rect(x - 1, y - 1, 3, 3, T_DIM);
    }
    cv_text(148, y0 - AF_X_CAP_Y + 1, &AF_X, "NOW", T_DIM);   /* the reading */
    cv_text(148, y0 + 12 - AF_L_CAP_Y, &AF_L, NN[now], mask >> ((now + 12u - rt) % 12u) & 1u ? HUD_YE : T_MID);
    str_cpy(b, NN[rt], sizeof b);
    str_cat(b, " ", 2);
    param_format(&TP[P_SCALE], t->p[P_SCALE], b + str_len(b), &u);
    cv_free_text(148, y0 + 40 - AF_M_CAP_Y, &AF_M, b, T_TEXT, cv_bg, 88);
    for (i = 0; i < 12u; i++) nd += mask >> i & 1u;
    fmt_int(b, (int32_t)nd);
    str_cat(b, " NOTES", 8);
    cv_text(148, y0 + 60 - AF_X_CAP_Y, &AF_X, b, T_DIM);
    for (i = 0, k = 0; i < 12u; i++) {                  /* a cell a degree: the root, the one sounding */
        if (!(mask >> i & 1u)) continue;
        cv_rect(148 + (int32_t)k * (88 / (int32_t)(nd ? nd : 1)), y0 + 74, 88 / (int32_t)(nd ? nd : 1) - 2, 6, (rt + i) % 12u == now ? HUD_YE : i == 0u ? tc : T_LINE);
        k++;
    }
}
/* (BYTE, JIANT FM V10.8.20's table) a chord's name from its notes (pn[0] the root): long "D MIN ADD9", short the quality
 * alone "MIN9" */
BTAPP_FN static void chord_label(const uint8_t *pn, uint32_t n, char *o, int lng)   /* (v1.5.0: the segment's) */
{
    static const char LQ[12][10] BTAPP_RO = {" DIM7", " HALF-DIM", " DIM", " AUG", " SUS4", " SUS2", " MIN7", " MIN MAJ7", " MIN", " MAJ7",
                                    " 7", " MAJ"};
    static const char SQ[15][5] BTAPP_RO = {"DIM7", "M7B5", "DIM", "AUG", "SUS4", "SUS2", "MIN7", "MIN", "MIN", "MAJ7", "7", "MAJ",
                                   "MIN9", "MAJ9", "9"};   /* (the last three: 6, 9, 10 with a ninth) */
    uint32_t m = 0, k, q;
    int mi, dim, aug, s4, s2, b7, M7, six, nine, d7;
    for (k = 1; k < n && k < 8u; k++) m |= 1u << (((uint32_t)pn[k] + 120u - pn[0]) % 12u);
    mi = (m >> 3 & 1) && !(m >> 4 & 1); dim = mi && (m >> 6 & 1) && !(m >> 7 & 1); aug = (m >> 4 & 1) && (m >> 8 & 1) && !(m >> 7 & 1);
    s4 = !(m >> 3 & 1) && !(m >> 4 & 1) && (m >> 5 & 1); s2 = !(m >> 3 & 1) && !(m >> 4 & 1) && !s4 && (m >> 2 & 1);
    b7 = m >> 10 & 1; M7 = m >> 11 & 1; six = (m >> 9 & 1) && !dim; nine = (m >> 2 & 1) && !s2; d7 = dim && (m >> 9 & 1);
    q = dim ? (d7 ? 0u : b7 ? 1u : 2u) : aug ? 3u : s4 ? 4u : s2 ? 5u : mi ? (b7 ? 6u : M7 ? 7u : 8u) : M7 ? 9u : b7 ? 10u : 11u;
    if (lng) {
        str_cpy(o, N_NOTE[pn[0] % 12u], 24);   /* (eumel, flash: params.c's names) */
        str_cat(o, LQ[q], 24);
        if (six && !d7) str_cat(o, " 6", 24);
        if (nine) str_cat(o, b7 || M7 ? " 9" : " ADD9", 24);
        return;
    }
    str_cpy(o, SQ[nine && (q == 6u || q == 9u || q == 10u) ? (q == 6u ? 12u : q == 9u ? 13u : 14u) : q], 12);
    if (six && !d7) str_cat(o, "6", 12);
    if (nine && !b7 && !M7) str_cpy(o, mi ? "MI+9" : dim ? "DIM+9" : "ADD9", 12);
}
/* (BYTE) note k of a chord: its interval over the root on a key (R 3 5 7 9 ..) */
BTAPP_FN static void chord_ivl(int32_t x, int32_t y, const uint8_t *pn, uint32_t k)
{
    static const char *const IV[12] BTAPP_RO = {"R", "-9", "9", "-3", "3", "4", "-5", "5", "#5", "6", "-7", "7"};
    const char *s = k ? IV[((uint32_t)pn[k] + 120u - pn[0]) % 12u] : "R";
    cv_text(x + (13 - text_w(&AF_X, s)) / 2, y - AF_X_CAP_Y, &AF_X, s, 0x0000u);
}
BTAPP_FN static void graph_chord(const track_t *t)   /* (v1.5.0: the Bluetooth segment's, as graph_key) */
{
    static const char *const RN[7] BTAPP_RO = {"I", "II", "III", "IV", "V", "VI", "VII"};
    uint32_t mask = scale_mask(t), deg[12], c = 0, i, d, rt = (uint32_t)clamp(t->p[P_ROOT], 0, 11);
    const char *u = "";
    char b[48], v[12];
    for (i = 0; i < 12u; i++)
        if (mask >> i & 1u && c < 7u)
            deg[c++] = i;
    if (t->p[P_CHRD]) {
        param_format(&CHORD_DESC[0], t->p[P_CHRD], b, &u);
        str_cat(b, " \xB7 ", 48 - str_len(b));
        param_format(&CHORD_DESC[1], t->p[P_CVOI], v, &u);
        str_cat(b, v, 48 - str_len(b));
    } else
        str_cpy(b, "CHORD OFF \xB7 ONE NOTE A KEY", 48);
    if (drum_track(t))                                   /* (as JIANT FM V10.8.20) where a chord never sounds */
        str_cpy(b, "DRUM TRACK \xB7 CHORDS PLAY ON SYNTH TRACKS", 48);
    else if (t->p[P_CHRD] && (t->p[P_VOICE] & 3) != V_POLY)
        str_cpy(b, "NOT POLY \xB7 CHORDS NEED EDIT > PLAY > POLY", 48);
    {   /* (BYTE, the owner: "the graph does not change with the chord") the chord the last key plays named whole, large
         * (yellow while it sounds); under it its type and voicing; its notes on two octaves of keys, each with its
         * interval (the root in the track's colour); the scale's seven degrees as tags, each with its chord's short name,
         * the one playing yellow */
        uint16_t tc = TRK_COL[(uint32_t)(t - trk) % 6u];
        uint32_t key = last_note, kd = (key + 12u - rt) % 12u, pd = 99u, snd = 0, k, n;
        uint8_t pn[8];
        char nm[24];
        for (k = 0; k < NVOICE; k++) snd |= t->v[k].active && t->v[k].gate;
        for (d = 0; d < c; d++) if (deg[d] == kd) pd = d;
        n = t->p[P_CHRD] ? chord_peek(t, key, pn) : 0u;
        if (t->p[P_CHRD]) chord_label(pn, n, nm, 1); else str_cpy(nm, pz_k ? "" : "OFF", sizeof nm);   /* (v1.9.3: OFF
                                                         * the card's) */
        cv_text(10, 4 - AF_L_CAP_Y + 1, &AF_L, nm, snd ? HUD_YE : t->p[P_CHRD] ? tc : T_DIM);
        cv_free_text(10, 26 - AF_X_CAP_Y + 1, &AF_X, b, T_MID, cv_bg, 220);
        {   /* the keys: two octaves from the C under its lowest note */
            static const uint8_t WK[7] = {0, 2, 4, 5, 7, 9, 11};
            static const int8_t BX[5] = {0, 1, 3, 4, 5};
            static const uint8_t BK[5] = {1, 3, 6, 8, 10};
            uint32_t lo = n ? pn[0] : key, base = lo / 12u * 12u, on[25] = {0}, oct, w;
            for (k = 0; k < n && k < 8u; k++) {
                uint32_t r = (uint32_t)pn[k] - base;
                while (r >= 24u) r -= 12u;
                on[r] = k + 1u;
            }
            for (oct = 0; oct < 2u; oct++)
                for (w = 0; w < 7u; w++) {
                    uint32_t r = oct * 12u + WK[w], h = on[r];
                    int32_t x = 8 + (int32_t)(oct * 7u + w) * 16;
                    cv_rect(x, 40, 15, 52, h ? (h == 1u ? tc : snd ? HUD_YE : T_TEXT) : T_RAISE);
                    if (h) chord_ivl(x + 1, 80, pn, h - 1u);
                }
            for (oct = 0; oct < 2u; oct++)
                for (w = 0; w < 5u; w++) {
                    uint32_t r = oct * 12u + BK[w], h = on[r];
                    int32_t x = 8 + (int32_t)(oct * 7u + (uint32_t)BX[w]) * 16 + 10;
                    cv_rect(x, 40, 11, 32, h ? (h == 1u ? tc : snd ? HUD_YE : T_TEXT) : T_BG);
                    if (h) chord_ivl(x - 1, 60, pn, h - 1u);
                }
        }
        for (d = 0; d < c; d++) {                       /* the degrees: their numeral, their chord's short name */
            uint8_t nt[8];
            int32_t x = 8 + (int32_t)d * 32;
            uint32_t m = t->p[P_CHRD] ? chord_peek(t, 48u + rt + deg[d], nt) : 0u, on = d == pd;
            uint16_t bg = on ? HUD_YE : d == 0u ? tc : HUD_BL;
            char sn[12];
            hud_tag(x, 100, RN[d], on || d == 0u ? 0x0000u : T_TEXT, bg);
            if (m) { chord_label(nt, m, sn, 0); cv_text(x, 116 - AF_X_CAP_Y, &AF_X, sn, on ? HUD_YE : T_TEXT); }
        }
    }
}
/* (v1.5.0, the approved mock-ups) ARP: the euclid's ring (its hits, the accents larger, the step playing yellow, E(h,n) and
 * ROT inside) and the notes of two cycles (one past 16 steps) as the core plays them over the keys held (none: a Cm7),
 * stems from the floor, rests a dot; MOD: each destination's value a hit (TIMBRE DECAY PAN CUTOFF, or the event's one), up
 * or down from its line, the layer's ROT SRC E2 SWG under them; OCT+ held: the layer's chip lit. The core run on the
 * stack, from the start (arp_core.c: nothing of the ISR's state touched) */
BTAPP_FN static void graph_arp(const track_t *t, const page_t *pg)   /* (the Bluetooth segment's, as graph_key) */
{
    static const uint8_t M7[4] BTAPP_RO = {48, 51, 55, 58};
    static const char DN[4][7] BTAPP_RO = {"TIMBRE", "DECAY", "PAN", "CUTOFF"};
    uint8_t nn[16], cn[32], ca[32], cv[32];
    int8_t cm[32];
    arpc_par_t par;
    arpc_st_t st;
    arpc_ev_t ev;
    uint32_t i, k, n = 0, md = (uint32_t)t->p[P_AMODE], ns, cols, lo = 127, hi = 0, mod = pg->id[0] == P_ARATE;
    uint32_t play = md && t->nheld, now = play ? t->arp_idx : ~0u, db;
    int32_t h = (int32_t)graph_h(), x, y;
    const char *u = "";
    char b[24], v[12];
    if (md == AM_TRNS || (md >= AM_EQ0 && md < AM_EQ0 + ARP_NEQ)) {
        param_format(&TP[P_AMODE], t->p[P_AMODE], v, &u);
        cv_text_in(4, 50 - AF_M_CAP_Y, 232, &AF_M, v, T_TEXT, T_SURF);
        cv_text_in(4, 70 - AF_X_CAP_Y, 232, &AF_X, md == AM_TRNS ? "THE KEY TRANSPOSES THE SEQUENCE" :
                   "A FORMULA PICKS THE NOTES", T_TEXT, T_SURF);
        return;
    }
    for (i = 0; i < t->nheld && i < 16u; i++)
        nn[n++] = t->held[i];
    if (!n)
        for (; n < 4u; n++) nn[n] = M7[n];
    arp_par(t, &par);
    if (!md)                                            /* (v1.9.2, the owner: OFF no empty panel) the order KNOB 1 picks
                                                         * first, its notes a ghost (below) */
        par.mode = 1;
    ns = par.steps;
    cols = ns <= 16u ? 2u * ns : ns;
    arpc_start(&st, &par, t->ax.seed);
    for (i = 0; i < cols; i++) {
        cn[i] = (uint8_t)arpc_step(&st, &par, nn, n, 100, &ev);
        ca[i] = ev.acc; cv[i] = ev.note[0]; cm[i] = ev.mod;
        if (cn[i] && ev.note[0] < lo) lo = ev.note[0];
        if (cn[i] && ev.note[0] > hi) hi = ev.note[0];
    }
    if (hi < lo) lo = hi = 60;
    x = (int32_t)(122u / cols);                         /* (a column's width) */
    if (!md) {                                          /* OFF: that order's two cycles over a Cm7 as a staircase, ghosted,
                                                         * filling the panel; what KNOB 1 picks over it */
        int32_t cw = 232 / (int32_t)cols, top = 30, bh = h - top - 6;
        for (i = 0; i < cols; i++) {
            int32_t vh = cn[i] ? 10 + (int32_t)(cv[i] - lo) * (bh - 10) / (int32_t)(hi - lo + 1u) : 0;
            if (vh) {
                cv_rect(4 + (int32_t)i * cw, top + bh - vh, cw - 2, vh, ux_mix(T_THEME, T_BG, 80));
                cv_rect(4 + (int32_t)i * cw, top + bh - vh, cw - 2, 3, ux_mix(T_THEME, T_BG, ca[i] ? 20 : 50));
            }
        }
        param_format(&TP[P_AMODE], 1, v, &u);
        str_cpy(b, mod ? "ARP OFF" : "KNOB 1: ", sizeof b);   /* (MOD: KNOB 1 its RATE) */
        if (!mod) str_cat(b, v, sizeof b);
        cv_text_in(4, 8 - AF_M_CAP_Y, 232, &AF_M, b, T_MID, T_SURF);
        return;
    }
    if (!mod) {                                         /* ARP: (v1.7.0 ORBIT, ui_show.c) the notes as planets round the sun */
        int32_t hh = par.hits && par.hits < ns ? par.hits : (int32_t)ns;
        b[0] = 'E'; b[1] = '('; fmt_int(b + 2, hh); str_cat(b, ",", sizeof b); fmt_int(v, (int32_t)ns); str_cat(b, v, sizeof b);
        str_cat(b, ") ROT ", sizeof b); fmt_int(v, par.rot % ns); str_cat(b, v, sizeof b);
        sh_orbit(cn, cv, ca, cols, now != ~0u ? (int32_t)(now % cols) : -1, lo, hi, nn, t->nheld ? n : 0u, b);
        (void)x; (void)y;
        if (t->nheld) {                                 /* what the keys hold: its chord's name */
            uint8_t s[16];
            for (i = 0; i < n; i++) s[i] = nn[i];
            for (i = 1; i < n; i++)
                for (k = i; k > 0 && s[k - 1] > s[k]; k--) { uint8_t q = s[k]; s[k] = s[k - 1]; s[k - 1] = q; }
            str_cpy(b, N_NOTE[s[0] % 12u], sizeof b);
            if (n > 2u) { chord_label(s, n, v, 0); str_cat(b, " ", sizeof b); str_cat(b, v, sizeof b); }
            str_cat(b, " HELD", sizeof b);
        } else
            str_cpy(b, "NO KEYS: C MIN7", sizeof b);
        cv_text(6, h - 12 - AF_X_CAP_Y, &AF_X, b, T_TEXT);
        cv_text_r(232, h - 12 - AF_X_CAP_Y, &AF_X, t->p[P_AHOLD] ? "HOLD ON" : "HOLD OFF", t->p[P_AHOLD] ? HUD_YE : T_DIM, cv_bg);
        return;
    }
    /* MOD: the destinations' lines */
    k = par.dest;
    db = arpc_dest_bits(k);
    {
        uint32_t row[3], nr = 0, r;
        for (i = 0; i < 4u && nr < 3u; i++)
            if ((db >> i) & 1u) row[nr++] = i;
        if (!nr) row[nr++] = 4u + k;                     /* (VEL GATE RATCH OCT: the event's own, one line) */
        for (r = 0; r < nr; r++) {
            int32_t y0 = 26 + (int32_t)r * (nr > 2u ? 36 : nr > 1u ? 46 : 52) + (nr == 1u ? 24 : 0);
            const char *nm = row[r] < 4u ? DN[row[r]] : PN_AT(N_ADEST, k - 1u);
            cv_text(6, y0 - 16 - AF_X_CAP_Y, &AF_X, nm, T_TEXT);
            cv_rect(50, y0, 182, 1, T_LINE);
            for (i = 0; i < cols; i++) {
                int32_t px = 54 + (int32_t)i * (176 / (int32_t)cols) + 2, d = par.amt ? cm[i] * 14 / 127 : 0;
                uint16_t c = now != ~0u && now % cols == i ? T_TEXT : T_K(r);   /* (the hit playing white) */
                if (!cn[i]) { cv_rect(px, y0, 1, 1, T_DIM); continue; }
                if (d > 0) cv_rect(px, y0 - d, 1, d, c); else if (d < 0) cv_rect(px, y0, 1, -d, c);
                og_node(px << 4, (y0 - d) << 4, 2, c);
            }
        }
    }
    {                                                   /* the layer (OCT+ held: its knobs), its chip lit while held */
        uint32_t lit = eu_hold != 0u;
        uint16_t bg = lit ? HUD_YE : T_RAISE;
        cv_rect(6, h - 22, 40, 14, bg);
        cv_text_in(6, h - 18 - AF_X_CAP_Y, 40, &AF_X, "OCT+", lit ? 0x0000u : T_TEXT, bg);
        str_cpy(b, "ROT ", sizeof b); fmt_int(v, par.rot % ns); str_cat(b, v, sizeof b);
        str_cat(b, " SRC ", sizeof b); str_cat(b, PN_AT(N_ASRC, par.src), sizeof b);
        cv_text(52, h - 18 - AF_X_CAP_Y, &AF_X, b, T_TEXT);
        str_cpy(b, "E2 ", sizeof b); fmt_int(v, par.e2); str_cat(b, v, sizeof b);
        str_cat(b, " SWG ", sizeof b); fmt_int(v, t->p[P_ASWING]); str_cat(b, v, sizeof b);
        cv_text_r(232, h - 18 - AF_X_CAP_Y, &AF_X, b, T_TEXT, cv_bg);
    }
}
/* (BYTE, the owner) a chord of SCL > HARMONY's as EXTENS plays it (seq.c hm_pick), five letters at most: its root, "-"
 * minor (a suspension: none), "M" its major seventh, its top extension (7 9 11 13, #11 its 11; 2 an add9), "+" altered */
BTAPP_FN static __attribute__((noinline)) void hm_name(const track_t *t, uint32_t i, char *b)   /* (v1.9.2: the segment's, as graph_harm) */
{
    int32_t iv[5], a[2], r, th, top = 0;
    uint32_t n = hm_pick(t, i, a, &th, iv, &r), c = HM_COL(hm_x[i]), s7 = 0, k;
    const char *q = N_NOTE[(uint32_t)r % 12u];
    char *p = b;
    for (k = 0; k < n; k++) { s7 |= a[k] < 12; if (a[k] > top) top = a[k]; }
    while (*q) *p++ = *q++;
    if (th == 3) *p++ = '-';
    if (s7 && iv[1] == 11) *p++ = 'M';
    k = !top ? 0u : !s7 ? 2u : c == 2u || top < 12 ? 7u : top >= 20 ? 13u : top >= 17 ? 11u : 9u;
    if (k > 9u) *p++ = '1';
    if (k) *p++ = (char)('0' + k % 10u);
    if (c == 2u && n) *p++ = '+';                      /* (altered) */
    *p = 0;
    b[5] = 0;
}
/* (BYTE, JIANT FM V10.7.70 / V10.8.14's design) SCL > HARMONY: the progression's name; a card a chord, in the key of
 * the track picked (a kit: the next melodic one's): its name as EXTENS plays it (hm_name: large when it is short), its
 * degree ("b" a chromatic root); the one playing yellow, a bar under them where the progression is; OFF: the key's first
 * four dim, the hint */
BTAPP_FN static void graph_harm(const track_t *t)   /* (in the segment, as graph_key) */
{
    static const char *const RN[7] = {"I", "II", "III", "IV", "V", "VI", "VII"};
    uint32_t i, m, np = 0, n = hm_n ? hm_n : 4u, now = song.playing && hm_n ? hm_now() : 9u, rt;
    int32_t w = 224 / (int32_t)n;
    uint8_t pc[12];
    char b[8];
    while (drum_track(t) && t < trk + NTRK - 1) t++;
    rt = (uint32_t)clamp(t->p[P_ROOT], 0, 11);
    m = scale_mask(t) & 0xFFFu;
    if (__builtin_popcount(m) != 7) m = 0xAB5u;         /* (no mode of seven: the major scale's chords, as hm_move) */
    for (i = 0; i < 12u; i++) if ((m >> i) & 1u) pc[np++] = (uint8_t)i;
    ed_cap(10, 6, PN_AT(N_HPROG, (uint32_t)song.g[G_HPROG] % N_HPROG_N), hm_n ? HUD_YE : T_DIM);
    for (i = 0; i < n; i++) {
        int32_t x = 8 + (int32_t)i * w;
        uint32_t d = (uint32_t)(hm_n ? hm_dg[i] : (int32_t)i) % 7u, on = i == now, l;
        uint16_t bg = on ? HUD_YE : hm_n ? T_RAISE : T_SURF, ink = on ? 0x0000u : hm_n ? T_TEXT : T_DIM;
        cv_rect(x, 18, w - 6, 70, bg);
        if (hm_n) hm_name(t, i, b);
        else {
            str_cpy(b, N_NOTE[(rt + pc[d]) % 12u], 4);
            if ((pc[(d + 2u) % 7u] + 12u - pc[d]) % 12u == 3u) str_cat(b, "-", 2);   /* (its third minor) */
        }
        l = str_len(b) > 3u;
        cv_text_in(x, (l ? 33 - AF_M_CAP_Y : 32 - AF_L_CAP_Y), w - 6, l ? &AF_M : &AF_L, b, ink, bg);
        b[0] = 'b'; str_cpy(b + 1, RN[d], 5);
        cv_text_in(x, 68 - AF_X_CAP_Y, w - 6, &AF_X, b + !(hm_n && (hm_x[i] & 3u)), on ? 0x0000u : d ? HUD_BL : TRK_COL[(uint32_t)(t - trk) % 6u], bg);
    }
    cv_rect(8, 94, 218, 3, T_RAISE);
    if (now < n) cv_rect(8, 94, 218 * (int32_t)(now + 1u) / (int32_t)n, 3, HUD_YE);
    cv_text_in(4, 108 - AF_X_CAP_Y, 232, &AF_X, hm_n ? "EVERY MELODIC TRACK FOLLOWS" : "KNOB 1 PICKS A PROGRESSION",
               hm_n ? T_DIM : T_TEXT, cv_bg);
}
/* the lens's panel for SCL . ARP's page pg (1), else 0 */
static int graph_key_lz(const track_t *t, const page_t *pg)
{
    uint32_t seg = bt_hw_seg();                         /* (KEY's and HARMONY's in the Bluetooth segment: without it, the
                                                         * default picture) */
    if (pg->graph == GR_SCALE && seg)
        graph_key(t, pg);
    else if (pg->id[0] == P_CHRD && seg)
        graph_chord(t);
    else if (pg->graph == GR_HARM && seg)               /* (BYTE) SCL > HARMONY */
        graph_harm(t);
    else if (pg->fam == FAM_ARP && seg)                 /* (v1.5.0) ARP, MOD */
        graph_arp(t, pg);
    else
        return 0;
    return 1;
}

/* GLO  MIX: the six strips (draw_tracks, track_col6; SENDS: the four sends as bars); GLOBAL keeps its bar of sixteenths;
 *      SYSTEM: the tracks that play as chips, LOAD's three settings (the one set lit), MIDI's route, the CPU load over
 *      the last seconds as a line */
static __attribute__((noinline)) void graph_system(void)
{
    static const char *const LD[3] = {"ECO", "LITE", "FULL"};
    static uint8_t cpu[56], cpu_at;
    static uint32_t cpu_ms;
    uint32_t c, k, ld = 3;
    int32_t py = 0;
    const char *u = "";
    char b[24];
    int16_t *vp;
    const param_desc_t *dl = page_desc(cur_page(), 1, &vp);   /* (LOAD, as its card names it) */
    if (dl) {
        param_format(dl, *vp, b, &u);
        for (k = 0; k < 3u; k++)
            if (str_eq(b, LD[k]))
                ld = k;
    }
    for (c = 0; c < NTRK; c++) {
        char n[3] = {'T', (char)('1' + c), 0};
        uint16_t bg = c < trk_live ? T_THEME : T_RAISE;
        cv_rect(8 + (int32_t)c * 22, 8, 20, 16, bg);
        cv_text_in(8 + (int32_t)c * 22, 12 - AF_X_CAP_Y, 20, &AF_X, n, c < trk_live ? T_INK : T_DIM, bg);
    }
    fmt_int(b, (int32_t)trk_live);
    str_cat(b, " TRACKS PLAY", 24 - str_len(b));
    ed_cap(144, 13, b, T_TEXT);
    for (k = 0; k < 3u; k++) {
        uint16_t bg = k == ld ? T_THEME : T_RAISE;
        cv_rect(8 + (int32_t)k * 40, 34, 38, 14, bg);
        cv_text_in(8 + (int32_t)k * 40, 38 - AF_X_CAP_Y, 38, &AF_X, LD[k], k == ld ? T_INK : T_TEXT, bg);
    }
    param_format(&GP[G_ROUTE], song.g[G_ROUTE], b + 5, &u);
    b[0] = 'M'; b[1] = 'I'; b[2] = 'D'; b[3] = 'I'; b[4] = ' ';
    ed_cap(134, 38, b, T_TEXT);
    if (fm1_ms - cpu_ms >= 250u) {                      /* (a sample each quarter second) */
        cpu_ms = fm1_ms;
        cpu[cpu_at++ % 56u] = (uint8_t)clamp((int32_t)(song.cpu_q8 * 100u / 256u), 0, 100);
    }
    for (k = 0; k < 56u; k++) {
        int32_t y = 126 - cpu[(cpu_at + k) % 56u] * 56 / 100;
        if (k)
            cv_line_t(8 + (int32_t)(k - 1u) * 4, py, 8 + (int32_t)k * 4, y, T_THEME, 2);
        py = y;
    }
    cv_rect(8, 127, 224, 1, T_RAISE);
    str_cpy(b, "CPU ", 24);
    fmt_int(b + 4, (int32_t)(song.cpu_q8 * 100u / 256u));
    str_cat(b, "%", 2);
    cv_text_r(230, 62 - AF_X_CAP_Y, &AF_X, b, T_TEXT, T_SURF);
}

