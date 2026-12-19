/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Juan Ignacio Antonucci (Juan Jiant) */
/* (v1.7.0) ALIEN's panel (alien_smp.c), with the UI's drawing (ui_engvis.c includes it before vx_draw), the minimal
 * look: the header (the station: its genre and number, the band; the dial's frequency), the song (its section, its bar),
 * the waveform of what the radio plays (a sample a block, xa.wav), and the 16 slots as pads: filled with a capture, lit
 * while it sounds, the selected one framed. No RAM: all from the radio's state */
/* (v1.9.8, the owner: "it should sample exactly the piece that sounds while you press the key") SAMPLE, a recorder:
 * the radio's last 4 bars as it played them (a column a beat, xa_hist), NOW at the right; a white held: the piece from
 * its press lit red as it grows, let go: lit in THEME, saved in that white's pad; the state large (PRESS PLAY, HOLD A
 * WHITE KEY, REC PAD n, SAVED IN PAD n) */
C2_IN static void xa_sdraw(const xa_in_t *r, uint32_t on, int32_t xx, int32_t y, int32_t w, int32_t h)
{
    char s[48], s2[40];
    const char *big, *sub;
    uint32_t bars = r->f.bars ? r->f.bars : 1u, nb = bars * 4u, now = (r->t >> 14) % nb, j, sec, sb, ws;
    int32_t sx = xx + 2, sw = w - 4, zy = y + 24, zh = 30, mid = zy + zh / 2, cw = sw / 16, hm = 0, hl = 255;
    uint16_t bc = T_TEXT;
    str_cpy(s, on ? XA_GNAME_OF(r->gen) : "RADIO", sizeof s); str_cat(s, " ", sizeof s - str_len(s));
    if (on) fmt_cat(s, (int32_t)r->dial + 1);
    cv_text(xx + 2, y + 2 - AF_X_CAP_Y, &AF_X, s, T_THEME);
    if (on && song.playing) {
        sec = xa_sec_at(&r->f, r->t >> 16, &sb);
        str_cpy(s, XA_SNAME[r->f.ty[sec] % 10u], sizeof s); str_cat(s, " ", sizeof s - str_len(s));
        fmt_cat(s, (int32_t)(now / 4u) + 1); str_cat(s, ".", sizeof s - str_len(s)); fmt_cat(s, (int32_t)(now % 4u) + 1);
    } else str_cpy(s, on ? "STOPPED" : "BAND OFF", sizeof s);
    cv_text_r(xx + w - 2, y + 2 - AF_X_CAP_Y, &AF_X, s, on && song.playing ? T_TEXT : T_MID, T_BG);
    ws = now >= 15u ? now - 15u : 0u;                   /* the last 16 beats, NOW the last column */
    for (j = 0; j < 16u; j++) { uint32_t bt = ws + j, v = bt < XA_HB && xa_hsid == r->sid ? xa_hist[bt] : 0u; if (v) { hm = (int32_t)v > hm ? (int32_t)v : hm; hl = (int32_t)v < hl ? (int32_t)v : hl; } }
    if (hm < hl + 32) hl = hm > 32 ? hm - 32 : 0;
    for (j = 0; j < 16u; j++) {
        uint32_t bt = ws + j, v = bt < XA_HB && xa_hsid == r->sid && bt <= now ? xa_hist[bt] : 0u, b16 = bt * 4u;
        int32_t h2 = zh / 2 - 1, a = v ? h2 / 5 + ((int32_t)v > hl ? (int32_t)v - hl : 0) * (h2 - h2 / 5) / (hm - hl) : 0, cx = sx + (int32_t)j * cw;
        uint16_t col = T_MID;
        if (xa_rec.on && xa_rec.sid == r->sid && b16 + 3u >= (xa_rec.t0 >> 12)) col = T_REC;   /* (recording) */
        else if (xa_flt && xa_fl && xa_fl != 0xFFu && b16 + 3u >= xa_rec.s16 && b16 < (uint32_t)xa_rec.s16 + xa_rec.len) col = T_THEME;   /* (saved) */
        if (!(bt & 3u)) {                               /* (a bar: its line, its number) */
            cv_rect(cx, zy - 2, 1, zh + 4, T_LINE);
            s[0] = 0; fmt_cat(s, (int32_t)(bt / 4u) + 1);
            cv_text(cx + 2, zy - 10 - AF_X_CAP_Y, &AF_X, s, T_DIM);
        }
        if (a) cv_rect(cx + 1, mid - a, cw - 2, 2 * a + 1, col);
        else cv_rect(cx + cw / 2, mid, 1, 1, T_LINE);
    }
    if (on && song.playing) cv_rect(sx + 16 * cw - 1, zy - 4, 2, zh + 8, T_ACCENT);   /* NOW */
    if (!on) { big = "BAND OFF"; sub = "TURN KNOB 2 (BAND)"; }
    else if (!song.playing || xa_fl == 0xFFu) { big = "PRESS PLAY"; sub = "THE RADIO PLAYS WHILE PLAY RUNS"; bc = xa_flt ? T_ACCENT : T_TEXT; }
    else if (xa_rec.on) {
        uint32_t e = ((r->sid == xa_rec.sid ? r->t : xa_rec.t0) - xa_rec.t0) >> 12;
        str_cpy(s, "REC PAD ", sizeof s); fmt_cat(s, (int32_t)xa_rec.pad + 1); big = s; bc = T_REC;
        str_cpy(s2, "LET GO TO SAVE: ", sizeof s2);  /* (its length so far: bars, beats, 16ths) */
        if (e >= 16u) { fmt_cat(s2, (int32_t)(e / 16u)); str_cat(s2, " BAR ", sizeof s2 - str_len(s2)); }
        if (e % 16u >= 4u || e < 16u) { fmt_cat(s2, (int32_t)(e % 16u / 4u)); str_cat(s2, " BEAT ", sizeof s2 - str_len(s2)); }
        if (e & 3u) { fmt_cat(s2, (int32_t)(e & 3u)); str_cat(s2, "/16", sizeof s2 - str_len(s2)); }
        sub = s2;
    } else if (xa_flt && xa_fl) {
        str_cpy(s, "SAVED IN PAD ", sizeof s); fmt_cat(s, (int32_t)xa_fl); big = s; bc = T_THEME;
        sub = "BLACK KEY: HEAR IT  /  PADS: PLAY IT";
    } else { big = "HOLD A WHITE KEY"; sub = "IT RECORDS INTO ITS PAD"; }
    cv_text(xx + (w - text_w(&AF_L, big)) / 2, y + 64 - AF_L_CAP_Y, &AF_L, big, bc);
    if (xa_rec.on && (anim_fr & 8u)) cv_rect(xx + (w - text_w(&AF_L, big)) / 2 - 12, y + 68, 8, 8, T_REC);   /* (the REC dot) */
    cv_text(xx + (w - text_w(&AF_S, sub)) / 2, y + 88 - AF_S_CAP_Y, &AF_S, sub, T_MID);
    (void)h;
}
/* (v1.9.7) a pad's picture (its levels, xa_th: their range drawn from 1/5 to whole) in x .. x + w about cy, a at most;
 * none yet: a dotted line */
C2_IN static void xa_pwave(uint32_t k, const xa_cap_t *c, int32_t x, int32_t cy, int32_t w, int32_t a, uint16_t col)
{
    uint32_t j, m = 0, lo = 255;
    int32_t bw = w / (int32_t)XA_TB;
    if (XA_THOK(k, c)) for (j = 0; j < XA_TB; j++) { uint32_t v = xa_th[k][j]; if (v) { m = v > m ? v : m; lo = v < lo ? v : lo; } }
    if (!m) { for (j = 0; j < 12u; j++) cv_rect(x + (int32_t)j * w / 12, cy, w / 24 > 1 ? w / 24 : 1, 1, col); return; }
    if (m - lo < 24u) lo = m > 24u ? m - 24u : 0u;
    for (j = 0; j < XA_TB; j++) {
        uint32_t v0 = xa_th[k][j];
        int32_t v = v0 ? a / 5 + (int32_t)((v0 > lo ? v0 - lo : 0u) * (uint32_t)(a - a / 5) / (m - lo)) : 0;
        cv_rect(x + (int32_t)j * bw, cy - v, bw > 2 ? bw - 1 : 1, 2 * v + 1, col);
    }
}
/* (v1.9.9) a pad's place in its song as START slid it: bar.beat.16th */
C2_IN static void xa_posfmt(char *s, const xa_cap_t *c, int32_t st)
{
    int32_t p = (int32_t)c->bar * 16 + (c->sv & 15) + st;
    if (p < 0) p = 0;
    fmt_int(s, p / 16 + 1); str_cat(s, ".", 12u); fmt_cat(s, p % 16 / 4 + 1); str_cat(s, ".", 12u); fmt_cat(s, p % 4 + 1);
}
/* (v1.9.9) MODS: the pad selected large: its waveform, START where it begins (the part before dimmed), REPEAT's
 * returns as lines, the FILTER's curve (LP falling, HP rising) and DRIVE's fold beside it, the values in words */
C2_IN static void xa_mdraw(uint32_t tr, uint32_t sel, int32_t xx, int32_t y, int32_t w, int32_t h)
{
    static const char *const RN[5] C2_RO = {"OFF", "1/4", "1/8", "1/16", "1/32"};
    const xa_cap_t *c = xa_cap(tr, sel);
    const xa_pm_t *pm = &xa_pm[sel];
    char s[40];
    int32_t wx = xx + 4, ww = w - 8, wy = y + 16, wh = 50, j, l16 = xa_valid(c) ? (int32_t)(xa_clen(c) >> 12) : 16;
    uint16_t col = (xa.play >> sel & 1u) ? T_ACCENT : T_THEME;
    str_cpy(s, "PAD ", sizeof s); fmt_cat(s, (int32_t)sel + 1);
    if (xa_valid(c)) { str_cat(s, "  AT ", sizeof s - str_len(s)); xa_posfmt(s + str_len(s), c, pm->st); }
    cv_text(xx + 2, y + 2 - AF_X_CAP_Y, &AF_X, s, T_TEXT);
    if (!xa_valid(c)) { cv_text(xx + (w - text_w(&AF_M, "EMPTY PAD")) / 2, y + 40 - AF_M_CAP_Y, &AF_M, "EMPTY PAD", T_MID); return; }
    s[0] = 0; fmt_cat(s, l16); str_cat(s, "/16 LONG", sizeof s - str_len(s));
    cv_text_r(xx + w - 2, y + 2 - AF_X_CAP_Y, &AF_X, s, T_MID, T_BG);
    xa_pwave(sel, c, wx, wy + wh / 2, ww, wh / 2 - 2, col);
    if (pm->rep) {                                      /* REPEAT's returns */
        int32_t pr = pm->rep == 1 ? 4 : pm->rep == 2 ? 2 : 1, x;   /* (16ths: 4 2 1, 1/32 drawn as 1) */
        for (j = pr; j < l16; j += pr) { x = wx + ww * j / l16; cv_rect(x, wy, 1, wh, T_REC); }
    }
    {                                                   /* the FILTER's curve, DRIVE's fold */
        int32_t fx = xx + 4, fy = y + 74, fw = w / 2 - 10, fh = 26, k, a = pm->flt < 0 ? -pm->flt : pm->flt;
        for (k = 0; k < fw; k += 2) {
            int32_t c0 = fw * (64 - a) / 64, v = !a ? 0 : pm->flt < 0 ? (k > c0 ? (k - c0) * fh / (fw - c0 + 1) : 0) : (k < fw - c0 ? (fw - c0 - k) * fh / (fw - c0 + 1) : 0);
            cv_rect(fx + k, fy + v, 2, 2, a ? T_THEME : T_MID);
        }
        str_cpy(s, !pm->flt ? "FILTER OFF" : pm->flt < 0 ? "LOW PASS " : "HIGH PASS ", sizeof s);
        if (pm->flt) fmt_cat(s, a);
        cv_text(fx, fy + fh + 6 - AF_X_CAP_Y, &AF_X, s, pm->flt ? T_TEXT : T_MID);
        fx = xx + w / 2 + 6;
        for (k = 0; k < fw; k += 2) {
            int32_t u = (k - fw / 2) * 32767 / (fw / 2), x = u * (8 + pm->drv) >> 3, v;
            x = x > 98304 ? 98304 : x < -98304 ? -98304 : x;
            v = pm->drv ? xa_tanh(x >> 2) : u >> 2;      /* (as xa_pmod: Q15 in, Q13 out) */
            cv_rect(fx + k, fy + fh / 2 - v * (fh / 2) / 8192, 2, 2, pm->drv ? T_THEME : T_MID);
        }
        str_cpy(s, "SAT ", sizeof s); fmt_cat(s, (int32_t)pm->drv * 100 / 127); str_cat(s, "% OTT ", sizeof s - str_len(s));
        fmt_cat(s, (int32_t)pm->ott * 100 / 127); str_cat(s, "%", sizeof s - str_len(s));
        cv_text(fx, fy + fh + 6 - AF_X_CAP_Y, &AF_X, s, pm->drv || pm->ott ? T_TEXT : T_MID);
        if (pm->rep) { str_cpy(s, "REPEAT ", sizeof s); str_cat(s, RN[pm->rep % 5u], sizeof s - str_len(s)); cv_text_r(xx + w - 2, y + 2 + 10 - AF_X_CAP_Y, &AF_X, s, T_REC, T_BG); }
    }
    (void)h;
}
/* (v1.9.9) PAD MIX: the pad selected, its LEVEL and its snares' sends as three bars */
C2_IN static void xa_xdraw(uint32_t tr, uint32_t sel, int32_t xx, int32_t y, int32_t w, int32_t h)
{
    static const char *const NM[3] C2_RO = {"LEVEL", "SNARES > REVERB", "SNARES > DELAY"};
    const xa_cap_t *c = xa_cap(tr, sel);
    const xa_pm_t *pm = &xa_pm[sel];
    char s[24];
    int32_t k, v[3];
    str_cpy(s, "PAD ", sizeof s); fmt_cat(s, (int32_t)sel + 1);
    cv_text(xx + 2, y + 2 - AF_X_CAP_Y, &AF_X, s, T_TEXT);
    if (!xa_valid(c)) { cv_text(xx + (w - text_w(&AF_M, "EMPTY PAD")) / 2, y + 40 - AF_M_CAP_Y, &AF_M, "EMPTY PAD", T_MID); return; }
    xa_pwave(sel, c, xx + 4, y + 26, w - 8, 12, (xa.play >> sel & 1u) ? T_ACCENT : T_THEME);
    v[0] = c->level & 127; v[1] = pm->snr; v[2] = pm->snd;
    for (k = 0; k < 3; k++) {
        int32_t by = y + 48 + k * 18, bw = (w - 8) * v[k] / 127;
        cv_text(xx + 4, by - AF_X_CAP_Y, &AF_X, NM[k], v[k] ? T_TEXT : T_MID);
        cv_rect(xx + 4, by + 9, w - 8, 2, T_LINE);
        if (bw) cv_rect(xx + 4, by + 8, bw, 4, k ? T_ACCENT : T_THEME);
    }
    (void)h;
}
/* (v1.9.7) PADS: the 16 captures as a 4 x 4 of pads, each its number, the key that plays it (the whites from F2) and its
 * waveform; lit while it sounds, the PAD selected framed; an empty one a cross */
C2_IN static void xa_pdraw(uint32_t tr, uint32_t sel, int32_t xx, int32_t y, int32_t w, int32_t h)
{
    static const char *const KN[16] C2_RO = {"F2", "G2", "A2", "B2", "C3", "D3", "E3", "F3", "G3", "A3", "B3", "C4", "D4", "E4", "F4", "G4"};
    int32_t cw = (w - 2) / 4, ch = (h - 2) / 4;
    uint32_t k;
    char s[4];
    for (k = 0; k < XA_NCAP; k++) {
        const xa_cap_t *c = xa_cap(tr, k);
        int32_t cx = xx + 1 + (int32_t)(k % 4u) * cw, cy = y + 1 + (int32_t)(k / 4u) * ch;
        uint32_t full = (uint32_t)xa_valid(c), lit = (xa.play >> k & 1u), sl = full && (c->bl >> 5 & 3u) == 1u ? 4u : full && (c->bl >> 5 & 3u) == 2u ? 8u : 1u, j;
        uint16_t fg = lit ? T_INK : full ? T_THEME : T_DIM;
        if (lit) cv_rect(cx + 1, cy + 1, cw - 2, ch - 2, T_THEME);
        cv_frame(cx + 1, cy + 1, cw - 2, ch - 2, k == sel ? T_TEXT : full ? T_MID : T_LINE);
        if (k == sel) cv_frame(cx, cy, cw, ch, T_TEXT);
        if (!full && !xa_caps_mask(tr) && (k / 4u == 1u || k / 4u == 2u)) continue;   /* (under the hint: the frames alone) */
        s[0] = 0; fmt_cat(s, (int32_t)k + 1);
        cv_text(cx + 4, cy + 4 - AF_X_CAP_Y, &AF_X, s, lit ? T_INK : k == sel ? T_TEXT : T_MID);
        cv_text_r(cx + cw - 4, cy + 4 - AF_X_CAP_Y, &AF_X, KN[k], lit ? T_INK : T_DIM, lit ? T_THEME : T_BG);
        if (!full) { cv_rect(cx + cw / 2 - 3, cy + ch / 2 + 3, 7, 1, T_LINE); cv_rect(cx + cw / 2, cy + ch / 2, 1, 7, T_LINE); continue; }
        xa_pwave(k, c, cx + 5, cy + ch / 2 + 4, cw - 10, ch / 2 - 7, fg);
        for (j = 1; j < sl; j++) cv_rect(cx + 5 + (int32_t)j * (cw - 10) / (int32_t)sl, cy + ch / 2 - 2, 1, ch / 2 - 1, lit ? T_INK : T_LINE);   /* (SLICES) */
    }
    if (!xa_caps_mask(tr)) {                            /* (none yet: where to fill them) */
        int32_t bw = w - 36, by = y + h / 2 - 18;
        cv_rect(xx + 18, by, bw, 36, T_BG); cv_frame(xx + 18, by, bw, 36, T_THEME);
        cv_text(xx + (w - text_w(&AF_M, "NO PADS YET")) / 2, by + 5 - AF_M_CAP_Y, &AF_M, "NO PADS YET", T_TEXT);
        cv_text(xx + (w - text_w(&AF_S, "SELECT > SAMPLE: FILL THEM")) / 2, by + 22 - AF_S_CAP_Y, &AF_S, "SELECT > SAMPLE: FILL THEM", T_THEME);
    }
}
C2_FN static void xa_draw(const track_t *t, const int32_t *A)
{
    uint32_t tr = (uint32_t)(t - trk) % NTRK, k, sb, on = xa.tr == tr && xa.band && xa_in[0].on, sel = (uint32_t)clamp(t->p[P_E4] - 1, 0, 15);
    int32_t xx = A[0], y = A[1], w = A[2], h = A[3], cy;
    char s[48];
    const xa_in_t *r = &xa_in[0];
    if (w < 120 || h < 90) return;
    str_cpy(s, XA_GNAME_OF(r->gen), sizeof s);          /* (v1.7.0) the dial turned: GLITCH, the station it reaches */
    str_cat(s, " ", sizeof s - str_len(s));
    fmt_fix(s + str_len(s), 875 + (int32_t)((t->p[P_E0] + 128) & 255), 1);
    if (sh_glitch(t, A, s)) return;
    k = XA_PG(cur_page());
    if (k == 1u) { xa_sdraw(r, on, xx, y, w, h - 16); goto pads; }   /* (v1.9.7) SAMPLE */
    if (k == 3u) { xa_pdraw(tr, sel, xx, y, w, h); return; }   /* .. PADS */
    if (k == 4u) { xa_mdraw(tr, sel, xx, y, w, h - 16); goto pads; }   /* (v1.9.9) MODS */
    if (k == 5u) { xa_xdraw(tr, sel, xx, y, w, h - 16); goto pads; }   /* .. PAD MIX */
    if (on) {
        str_cpy(s, XA_GNAME_OF(r->gen), sizeof s);   /* the station: its genre and its number on the dial */
        str_cat(s, " ", sizeof s - str_len(s)); fmt_cat(s, (int32_t)r->dial + 1);
    } else str_cpy(s, "RADIO OFF", sizeof s);
    cv_text(xx + 2, y + 2 - AF_X_CAP_Y, &AF_X, s, on ? T_THEME : T_MID);
    /* (v1.8.0, the owner: less text) the band and the frequency: the cards' (BAND, DIAL) */
    if (on) {                                           /* the song: its section and bar */
        uint32_t sec = xa_sec_at(&r->f, r->t >> 16, &sb);
        str_cpy(s, xa.tune ? "TUNING" : XA_SNAME[r->f.ty[sec] % 10u], sizeof s);
        str_cat(s, " ", sizeof s - str_len(s)); fmt_cat(s, (int32_t)(r->t >> 16) + 1);
        cv_text_r(xx + w - 2, y + 2 - AF_X_CAP_Y, &AF_X, s, T_TEXT, T_BG);
    }
    (void)cy;                                           /* (v1.7.0) TERRAIN: the radio's bands, a short history (was its peaks) */
    if (on) sh_terrain(xx, y + 26, w, h - 26 - 18);
pads:
    for (k = 0; k < XA_NCAP; k++) {                     /* the 16 slots: pads */
        int32_t bx = xx + 2 + (int32_t)k * ((w - 4) / 16), bw = (w - 4) / 16 - 2, by = y + h - 14;
        uint32_t full = xa_valid(xa_cap(tr, k)), lit = (xa.play >> k & 1u) && (anim_fr & 4u);
        if (xa_rec.on && k == xa_rec.pad && XA_PG(cur_page()) == 1u) cv_rect(bx, by, bw, 12, T_REC);   /* (v1.9.8: recording) */
        else if (lit) cv_rect(bx, by, bw, 12, T_THEME);
        else if (full) cv_rect(bx, by + 2, bw, 8, T_MID);
        else cv_rect(bx, by + 10, bw, 1, T_LINE);
        if (k == sel) cv_frame(bx - 1, by - 1, bw + 2, 14, T_TEXT);
    }
}
