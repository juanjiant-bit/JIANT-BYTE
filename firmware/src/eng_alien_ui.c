/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Juan Ignacio Antonucci (Juan Jiant) */
/* (v1.4a1) ALIEN's panel (eng_alien.c), with the UI's drawing (ui_engvis.c includes it before vx_draw) */
/* ---- the panel (EDIT, the whole panel: ui_engvis.c vx_draw, in the second code segment): the dial's strip (the
 * stations around it by kind, the needle), the station's style, key, tempo; the song's section and chord; the voice's
 * language and its syllable; SCALE: FOLLOW; the 16 captures (the one sounding lit) */
/* (v14j, A2 XENOGLYPH: gfx_design's) a dial of sigils, the station's own script. The 28 styles' sigils on a ring that
 * the beat and STATIC warp (the tuned one lit under the needle); in it the syllable sung, written in the station's
 * script (an abugida from the language's seed: a phoneme the same glyph in its language, another language another
 * script; F1 stretches it, F2 leans it), or the chord's sigil beating with the kick; the parts as moons; the captures
 * as their stations' sigils. No RAM: all from the receiver's meters and the clock */
#define AL_ACID 0xAFE7u                                 /* (170, 255, 60) */
#define AL_VIO 0x929Fu                                  /* (150, 80, 255) */
static const uint8_t AL_VW[16] = {20, 97, 150, 73, 88, 165, 168, 0, 100, 166, 218, 0, 145, 168, 216, 218};   /* a vowel's
                                                         * four figures: strokes x0 | y0 << 2 | x1 << 4 | y1 << 6 */
/* a glyph at (gx, gy) (Q4), sz px: a consonant a stem and two or three branches off it on a 3 x 4 lattice, a vowel a
 * small closed figure; sh F2's lean, sy F1's stretch (Q8); b: drawn twice, bold */
static void al_gl(int32_t gx, int32_t gy, int32_t sz, uint32_t code, uint32_t seed, int32_t sh, int32_t sy, uint16_t c, uint32_t b)
{
    uint32_t h = al_h(code * 2654435761u ^ seed), n = 0, k, st[5];
    int32_t cw = sz * 27 >> 2, ch = (sz * 77 >> 4) * sy >> 8;
    if (code - 1u < 15u) for (k = 0; k < 4u; k++) {    /* (a stroke: x0 y0 x1 y1 a byte each, x in 16ths of a step) */
        uint32_t v = AL_VW[(h & 3u) * 4u + k];
        st[n++] = v ? (v & 3u) << 4 | (v >> 2 & 3u) << 8 | (v >> 4 & 3u) << 20 | (v >> 6) << 24 : 0u;
    }
    else {
        uint32_t x0 = h >> 3 & 3u, x1;
        int32_t l = (int32_t)(h >> 6 & 3u);
        x0 = x0 > 2u ? 1u : x0;
        x1 = (uint32_t)clamp((int32_t)x0 + (l == 1 ? 1 : l == 2 ? -1 : 0), 0, 2);
        st[n++] = x0 << 4 | (x1 << 4) << 16 | 3u << 24;
        for (k = 0; k < 2u + (h >> 9 & 1u); k++) {
            uint32_t h2 = al_h(h + k * 131u), yy = k ? 1u + h2 % 3u : (h2 & 1u) * 3u, y2;
            int32_t xs = (int32_t)(x0 << 4) + ((int32_t)x1 - (int32_t)x0) * 16 * (int32_t)yy / 3, x2;
            x2 = clamp(((xs + 8) >> 4) + ((h2 >> 3 & 1u) ? -1 : 1) * (int32_t)(1u + (h2 >> 5 & 1u)), 0, 2) << 4;
            y2 = (uint32_t)clamp((int32_t)yy + ((h2 >> 7 & 3u) == 0u ? -1 : (h2 >> 7 & 3u) == 2u), 0, 3);
            if (x2 - xs > 6 || xs - x2 > 6) st[n++] = (uint32_t)xs | yy << 8 | (uint32_t)x2 << 16 | y2 << 24;
        }
    }
    for (k = 0; k < n; k++) {
        if (!st[k]) continue;
        int32_t ya = ((int32_t)(st[k] >> 8 & 255u) * 16 - 24) * ch >> 4, yb = ((int32_t)(st[k] >> 24) * 16 - 24) * ch >> 4,
                xa = gx + (((int32_t)(st[k] & 255u) - 16) * cw >> 4) - (ya * sh >> 8), xb = gx + (((int32_t)(st[k] >> 16 & 255u) - 16) * cw >> 4) - (yb * sh >> 8);
        og_line_a(xa, gy + ya, xb, gy + yb, c, 256);
        if (b) og_line_a(xa + 12, gy + ya, xb + 12, gy + yb, c, 200);
    }
    if (h >> 14 & 1u) og_node(gx + (h >> 12 & 1u ? cw : 0), gy - (ch * 3 >> 1) - sz * 3, 1, c);   /* (a mark: a dot over or beside) */
}
/* a sigil: three or four lines over a hexagon's points and its centre, r px */
static void al_sig(int32_t cx, int32_t cy, int32_t r, uint32_t k, uint16_t c, int32_t a)
{
    uint32_t h = al_h(k * 40503u + 11u), p = h % 7u, q, j;
    for (j = 0; j < 3u + (h >> 9 & 1u); j++, p = q) {
        q = (p + 1u + al_h(h + j) % 5u) % 7u;
        og_line_a(p < 6u ? cx + (og_cos(p * 10923u) * r >> 11) : cx, p < 6u ? cy + (og_sin(p * 10923u) * r >> 11) : cy,
                  q < 6u ? cx + (og_cos(q * 10923u) * r >> 11) : cx, q < 6u ? cy + (og_sin(q * 10923u) * r >> 11) : cy, c, a);
    }
}
/* the ring's radius at angle a (Q4): r px, warped wp / 256 by two waves that turn with the clock */
static int32_t al_rr(uint32_t a, int32_t r, int32_t wp)
{
    return r * 16 + ((r * 16 * wp >> 8) * (og_sin(a * 3u + anim_fr * 200u) >> 8) * (og_sin(a * 5u - anim_fr * 110u) >> 8) >> 14);
}
/* the dial: the ring, the 28 styles' sigils, the needle; in it the syllable written, STATIC's drop-out or the chord's
 * sigil; the parts as moons (the main slot: the second segment's room) */
static const uint16_t AL_MOON[7] = {__builtin_offsetof(al_rx_t, dv[ADV_KICK].env), __builtin_offsetof(al_rx_t, dv[ADV_SNARE].env), __builtin_offsetof(al_rx_t, dv[ADV_HAT].env),
                                    __builtin_offsetof(al_rx_t, bass.env), __builtin_offsetof(al_rx_t, ch.env), __builtin_offsetof(al_rx_t, lead.env), __builtin_offsetof(al_rx_t, arp.env)};
static void al_dial(const al_gen_t *g, const al_rx_t *x, uint32_t d, uint32_t sta, const int32_t *A, uint16_t nc)
{
    uint32_t k, ang;
    int32_t xx = A[0], y = A[1], w = A[2], h = A[3], cx = (xx + w / 2) << 4, cy = (y + (h - 14) / 2 + 9) << 4, R = 38, wp,
            kick = x && x->on ? x->dv[ADV_KICK].env >> 15 : 0, px = 0, py = 0;
    char s[24];
    kick = kick > 256 ? 256 : kick;
    wp = 15 + kick / 10 + (int32_t)sta;   /* the ring: warped by the beat, torn by STATIC */
    for (k = 0; k <= 48u; k++) {
        int32_t rr = al_rr(ang = (k % 48u) * 1365u, R + 4, wp), qx = cx + (og_cos(ang) * rr >> 15), qy = cy + (og_sin(ang) * rr >> 15);
        if (k) og_line_a(px, py, qx, qy, ux_mix(T_BG, AL_VIO, 55), 256);
        px = qx; py = qy;
    }
    for (k = 0; k < 28u; k++) {                         /* the 28 styles, the tuned one under the needle */
        int32_t rr, on = k == g->sty;
        ang = (k - g->sty) * 65536u / 28u - (d % 9u) * 65536u / 252u - 0x4000u;
        rr = al_rr(ang, R - 6, wp);
        al_sig(cx + (og_cos(ang) * rr >> 15) + (sta ? (og_sin(anim_fr * 7000u + k * 9000u) * (int32_t)sta >> 13) : 0), cy + (og_sin(ang) * rr >> 15),
               on ? 5 : 3, k, on ? AL_ACID : ux_mix(T_BG, AL_VIO, 80), on ? 256 : 220);
    }
    og_line_a(cx, cy - (R + 10) * 16, cx, cy - (R - 2) * 16, nc, 256);   /* the needle (v1.4.2: grey, the radio OFF) */
    og_line_a(cx - 64, cy - (R + 10) * 16, cx + 64, cy - (R + 10) * 16, nc, 256);
    if (!x || !x->on) return;
    if (sta > 40u && x->stk == 2u) {                    /* a drop-out: the script torn */
        for (k = 0; k < 3u; k++) al_gl(cx + ((int32_t)k - 1) * 96 + (og_sin(anim_fr * 9000u + k * 5000u) * (int32_t)sta >> 13), cy + ((int32_t)k - 1) * 48, 30, 5u + k * 3u, g->seed, 0, 256, ux_mix(T_BG, AL_ACID, 40 + (int32_t)k * 25), 0);
        cv_text(xx + w / 2 - 33, y + (h - 14) / 2 + 30 - AF_X_CAP_Y, &AF_X, "SIGNAL LOST", 0xF9E7u);
    } else if (x->sg.av > 1600) {                       /* the syllable sung, written; its letters under it */
        uint32_t n = x->sg.ns ? (x->sg.ns > 4u ? 4u : x->sg.ns) : 1u, gs = n == 1u ? 30u : n == 2u ? 22u : 15u;
        int32_t sy = 205 + (x->sg.F[0] / 7 > 128 ? 128 : x->sg.F[0] / 7), sh = (x->sg.F[1] - 1500) / 12;
        og_node(cx, cy, 20 + (x->sg.av >> 13), ux_mix(T_BG, AL_VIO, 18));
        s[0] = 0;
        for (k = 0; k < n; k++) {
            uint32_t q = x->sg.seq[k] % P_N_, on = k == x->sg.cur;
            al_gl(cx + (2 * (int32_t)k - (int32_t)n + 1) * (int32_t)gs * 61 / 8, cy, (int32_t)gs, q ? q : 1u, g->seed, sh, sy, on ? 0xEFFAu : ux_mix(T_BG, AL_ACID, 70), on);
            str_cat(s, AL_PHL[q], sizeof s - str_len(s));
        }
        for (k = 0; s[k]; k++) if (s[k] >= 'a') s[k] = (char)(s[k] - 32);
        cv_text(xx + w / 2 - text_w(&AF_X, s) / 2, y + (h - 14) / 2 + 26 - AF_X_CAP_Y, &AF_X, s, 0xCFF4u);
    } else {                                            /* the chord's sigil, beating with the kick */
        og_node(cx, cy, 14 + kick / 32, ux_mix(T_BG, AL_VIO, 25));
        al_sig(cx, cy, 12 + kick / 52, 200u + x->croot, AL_ACID, 256);
    }
    for (k = 0; k < 7u; k++) {                          /* the parts as moons */
        int32_t v = *(const int32_t *)(const void *)((const uint8_t *)x + AL_MOON[k]) >> 15;
        ang = anim_fr * (63u + k * 20u) + k * 9387u;
        if (v > 12) og_node(cx + og_cos(ang) * (R - 13) / 2048, cy + og_sin(ang) * (R - 13) / 2048, 1 + (v > 256 ? 256 : v) / 100, heat_col(120 + (v > 256 ? 256 : v) / 2));
    }
}
C2_FN static void al_draw(const track_t *t, const int32_t *A)
{
    uint32_t tr = (uint32_t)(t - trk) % NTRK, k, d = (uint32_t)(t->p[P_E0] + 128) & 255u, sta = 0;
    const al_rt_t *r = &al_rt[tr];
    const al_gen_t *g = &r->g;
    const al_rx_t *x = r->rx ? &al_rx(r->rx - 1u) : 0;
    int32_t xx = A[0], y = A[1], w = A[2], h = A[3];
    char s[48];
    if (w < 120 || h < 90) return;
    str_cpy(s, t->p[P_ARATE] ? "RADIO ALIEN " : "RADIO OFF ", sizeof s);   /* (v14h, the owner's header A: one line; v1.4.2:
                                                         * RADIO OFF, the captures alone) */
    fmt_fix(s + str_len(s), 875 + (int32_t)d, 1);
    if (r->cap) {                                       /* (playing: the pad, its semitones) */
        int32_t tp = r->lv[AC_TP] + r->kt;
        str_cat(s, "  W", sizeof s - str_len(s)); fmt_cat(s, (int32_t)r->sel + 1);
        if (tp) { str_cat(s, tp > 0 ? " +" : " ", sizeof s - str_len(s)); fmt_cat(s, tp); }
    }
    cv_text(xx + 2, y + 2 - AF_X_CAP_Y, &AF_X, s, T_THEME);
    str_cpy(s, "SCALE: ", sizeof s);
    if ((scale_mask(t) & 0xFFFu) == 0xFFFu || !(scale_mask(t) & 0xFFFu)) str_cat(s, "SONG'S KEY", sizeof s - str_len(s));
    else { str_cat(s, N_NOTE[clamp(t->p[P_ROOT], 0, 11)], sizeof s - str_len(s)); str_cat(s, " ", sizeof s - str_len(s)); str_cat(s, desc_nm(&TP[P_SCALE], clamp(t->p[P_SCALE], 0, N_SCALE_N - 1)), sizeof s - str_len(s)); }
    cv_text_r(xx + w - 2, y + h - 30 - AF_X_CAP_Y, &AF_X, s, T_MID, T_BG);
    for (k = 0; k < 16u; k++) {                         /* the captures: each its station's sigil */
        int32_t bx = xx + 2 + (int32_t)k * ((w - 4) / 16), bw = (w - 4) / 16 - 2, by = y + h - 14;
        const al_gen_t *c = (const al_gen_t *)(const void *)comb_buf[tr] + k;
        uint32_t on = r->hold == k + 1u || (r->sel == k && r->cap), v = (uint32_t)al_valid(c);
        uint16_t col = v ? AL_KIND_C[c->kind % AK_N] : T_LINE;
        if (on) cv_rect(bx, by, bw, 12, r->hold == k + 1u ? 0xF800u : col);
        else if (v) cv_frame(bx, by, bw, 12, ux_mix(T_BG, AL_VIO, 80));
        else cv_rect(bx, by + 10, bw, 1, T_LINE);      /* (v1.4.3, synthesis: an empty capture a hairline) */
        if (v) al_sig((bx << 4) + bw * 8, (by << 4) + 96, 4, c->seed, on ? 0u : col, 256);
    }
    if (!r->init) return;
    cv_text(xx + 2, y + 16 - AF_X_CAP_Y, &AF_X, al_sty_name(g->sty), AL_ACID);   /* the station: its style, its kind */
    cv_text(xx + 2, y + 28 - AF_X_CAP_Y, &AF_X, AL_KIND_N[g->kind % AK_N], AL_KIND_C[g->kind % AK_N]);
    if (x && x->on && (x->sg.ns || x->sg.av)) {        /* a voice: its language; else the station's space */
        str_cpy(s, AL_LANG[g->lang[0] & 7u].nm, sizeof s);
        str_cat(s, g->lang[1] < 48u ? "-LIKE" : " INVENTED", sizeof s - str_len(s));
    } else { str_cpy(s, "REV ", sizeof s); fmt_cat(s, g->snd[0]); str_cat(s, " DLY ", sizeof s - str_len(s)); fmt_cat(s, g->snd[1]); }
    cv_text(xx + 2, y + h - 30 - AF_X_CAP_Y, &AF_X, s, x && x->on && (x->sg.ns || x->sg.av) ? HUD_YE : T_MID);
    if (x && x->on) {                                   /* the song: its section, bar, key, tempo, chord; STATIC */
        uint32_t wdw = x->steps >> 5, hh = al_hh(g->seed, wdw, 0x57A7u), ph = ((x->steps & 31u) << 5) + (x->frac >> 19);
        if ((hh & 255u) < 22u + (uint32_t)clamp(t->p[P_E2], 0, 127) / 2u) sta = ((hh >> 8 & 63u) + 20u) * (ph < 512u ? ph : 1024u - ph) >> 9;
        str_cpy(s, AL_SEC_N[SE_T(g->form[x->sec % 12u]) % SE_N], sizeof s);
        str_cat(s, " ", sizeof s - str_len(s)); fmt_cat(s, (int32_t)x->bar + 1);
        cv_text_r(xx + w - 2, y + 2 - AF_X_CAP_Y, &AF_X, s, T_TEXT, T_BG);
        str_cpy(s, NN12[x->lroot % 12u], sizeof s);
        str_cat(s, " ", sizeof s - str_len(s)); str_cat(s, x->follow ? "SCALE" : AL_MD_N[g->mode % 9u], sizeof s - str_len(s));
        str_cat(s, " \xB7 ", sizeof s - str_len(s)); fmt_cat(s, (int32_t)al_bpm(g));
        cv_text_r(xx + w - 2, y + 16 - AF_X_CAP_Y, &AF_X, s, T_MID, T_BG);
        str_cpy(s, "CHORD ", sizeof s); str_cat(s, NN12[x->croot % 12u], sizeof s - str_len(s));
        cv_text_r(xx + w - 2, y + 28 - AF_X_CAP_Y, &AF_X, s, T_MID, T_BG);
    }
    al_dial(g, x, d, sta, A, t->p[P_ARATE] ? 0xF9E7u : T_LINE);
}
