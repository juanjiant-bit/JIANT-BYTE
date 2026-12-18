/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Juan Ignacio Antonucci (Juan Jiant) */
/* (v1.7.0) ALIEN's panel (alien_smp.c), with the UI's drawing (ui_engvis.c includes it before vx_draw), the minimal
 * look: the header (the station: its genre and number, the band; the dial's frequency), the song (its section, its bar),
 * the waveform of what the radio plays (a sample a block, xa.wav), and the 16 slots as pads: filled with a capture, lit
 * while it sounds, the selected one framed. No RAM: all from the radio's state */
/* (v1.9.7) SAMPLE: the song as a strip of its sections (the loop and the playhead on it), under it the loop's place
 * zoomed (8 bars, 16 for a loop past 4): its waveform as the radio played it (a peak a beat, xa_hist; not heard yet a
 * dot), the bars, the sections' names, the loop framed; the loop's bounds large, and what the keys do here: a white
 * saves the loop in PAD (PAD on to the next empty one), a black plays it */
C2_IN static void xa_sdraw(const xa_in_t *r, uint32_t on, uint32_t sel, int32_t xx, int32_t y, int32_t w, int32_t h)
{
    char s[48];
    uint32_t bars = r->f.bars ? r->f.bars : 1u, nb = bars * 4u, li = (uint32_t)clamp(xc_v[2], 0, 7), k, b = 0, b0, l16, lb, now, wb, ws, j;
    int32_t sx = xx + 2, sw = w - 4, oy = y + 12, zy = y + 30, zh = 28, mid = zy + zh / 2, cw, x0, x1, px;
    if (!on) {
        cv_text(xx + (w - text_w(&AF_L, "RADIO OFF")) / 2, y + 30 - AF_L_CAP_Y, &AF_L, "RADIO OFF", T_MID);
        cv_text(xx + (w - text_w(&AF_M, "BAND ON: STATION PAGE")) / 2, y + 62 - AF_M_CAP_Y, &AF_M, "BAND ON: STATION PAGE", T_TEXT);
        return;
    }
    b0 = (uint32_t)clamp(xc_v[0] - 1, 0, (int32_t)nb - 1); l16 = 1u << li; lb = (l16 + 3u) / 4u; now = (r->t >> 14) % nb;
    str_cpy(s, XA_GNAME_OF(r->gen), sizeof s); str_cat(s, " ", sizeof s - str_len(s)); fmt_cat(s, (int32_t)r->dial + 1);
    cv_text(xx + 2, y + 2 - AF_X_CAP_Y, &AF_X, s, T_THEME);
    str_cpy(s, "NOW ", sizeof s); fmt_cat(s, (int32_t)(now / 4u) + 1); str_cat(s, ".", sizeof s - str_len(s)); fmt_cat(s, (int32_t)(now % 4u) + 1);
    cv_text_r(xx + w - 2, y + 2 - AF_X_CAP_Y, &AF_X, s, T_TEXT, T_BG);
    wb = lb > 16u ? 64u : 32u; if (wb > nb) wb = nb;    /* the zoom: its beats, its first (on a bar, the loop in its middle) */
    ws = b0 + lb / 2u > wb / 2u ? (b0 + lb / 2u - wb / 2u) & ~3u : 0u;
    if (ws + wb > nb) ws = nb - wb;
    for (k = 0; k < r->f.n; k++) {                      /* the strip: the sections, every other one lighter */
        int32_t ex = sx + (int32_t)(b * (uint32_t)sw / bars), ew = (int32_t)(r->f.len[k] * (uint32_t)sw / bars);
        cv_rect(ex, oy, ew > 1 ? ew - 1 : 1, 5, b <= now / 4u && now / 4u < b + r->f.len[k] ? T_TEXT : (k & 1u) ? T_LINE : T_MID);
        b += r->f.len[k];
    }
    x0 = sx + (int32_t)(ws * (uint32_t)sw / nb); x1 = sx + (int32_t)((ws + wb) * (uint32_t)sw / nb);
    cv_rect(x0, oy + 7, x1 - x0 > 1 ? x1 - x0 : 1, 1, T_MID);   /* .. the zoom's place on it, the loop's, the playhead */
    cv_line(x0, oy + 7, xx + 2, zy - 1, T_LINE); cv_line(x1, oy + 7, xx + w - 3, zy - 1, T_LINE);
    x0 = sx + (int32_t)(b0 * (uint32_t)sw / nb);
    cv_rect(x0, oy - 2, (int32_t)(lb * (uint32_t)sw / nb) > 2 ? (int32_t)(lb * (uint32_t)sw / nb) : 2, 9, T_THEME);
    cv_rect(sx + (int32_t)(now * (uint32_t)sw / nb), oy - 3, 1, 11, T_ACCENT);
    cw = sw / (int32_t)wb;
    {   uint32_t hm = 0, hl = 255;                      /* (the zoom's levels: their range from 1/5 to whole) */
        for (j = 0; j < wb; j++) { uint32_t bt = ws + j, v = bt < XA_HB && xa_hsid == r->sid ? xa_hist[bt] : 0u; if (v) { hm = v > hm ? v : hm; hl = v < hl ? v : hl; } }
        if (hm < hl + 32u) hl = hm > 32u ? hm - 32u : 0u;
        b = hm; k = hl;
    }
    for (j = 0; j < wb; j++) {                          /* the zoom: a column a beat */
        uint32_t bt = ws + j, v = bt < XA_HB && xa_hsid == r->sid ? xa_hist[bt] : 0u, in = bt * 4u + 3u >= b0 * 4u && bt * 4u < b0 * 4u + l16;
        int32_t h2 = zh / 2 - 1, a = v ? h2 / 5 + (int32_t)((v > k ? v - k : 0u) * (uint32_t)(h2 - h2 / 5) / (b - k)) : 0, cx = sx + (int32_t)j * cw;
        if (!(bt & 3u)) cv_rect(cx, zy - 2, 1, zh + 4, T_LINE);   /* (a bar) */
        if (a) cv_rect(cx + 1, mid - a, cw > 2 ? cw - 1 : 1, 2 * a + 1, in ? T_THEME : T_MID);
        else cv_rect(cx + cw / 2, mid, 1, 1, T_MID);
    }
    for (k = 0, b = 0; k < r->f.n; k++, b += r->f.len[k - 1u]) {   /* .. the sections' names where they start in it */
        uint32_t sb = b * 4u < ws ? ws : b * 4u;
        if (sb >= ws + wb || (b + r->f.len[k]) * 4u <= ws) continue;
        px = sx + (int32_t)(sb - ws) * cw;
        cv_rect(px, zy - 9, 1, zh + 11, T_TEXT);
        if (px + text_w(&AF_X, XA_SNAME[r->f.ty[k] % 10u]) < sx + sw) cv_text(px + 2, zy - 9 - AF_X_CAP_Y, &AF_X, XA_SNAME[r->f.ty[k] % 10u], T_TEXT);
    }
    x0 = sx + (int32_t)((b0 * 4u - ws * 4u) * (uint32_t)cw / 4u); x1 = x0 + (int32_t)(l16 * (uint32_t)cw / 4u);
    if (x1 - x0 < 3) x1 = x0 + 3;
    if (x1 > sx + sw) x1 = sx + sw;
    cv_frame(x0, zy - 2, x1 - x0 + 1, zh + 4, T_TEXT);  /* the loop */
    if (now >= ws && now < ws + wb) cv_rect(sx + (int32_t)(now - ws) * cw + (int32_t)((r->t >> 12) & 3u) * cw / 4, zy - 4, 2, zh + 8, T_ACCENT);
    str_cpy(s, "", sizeof s);
    fmt_cat(s, (int32_t)(b0 / 4u) + 1); str_cat(s, ".", sizeof s - str_len(s)); fmt_cat(s, (int32_t)(b0 % 4u) + 1);
    str_cat(s, " - ", sizeof s - str_len(s));
    k = b0 * 4u + l16;                                  /* (its end, in 16ths: a 1/16's, a 1/8's its 16th too) */
    fmt_cat(s, (int32_t)(k / 16u) + 1); str_cat(s, ".", sizeof s - str_len(s)); fmt_cat(s, (int32_t)(k % 16u / 4u) + 1);
    if (k & 3u) { str_cat(s, ".", sizeof s - str_len(s)); fmt_cat(s, (int32_t)(k & 3u) + 1); }
    px = text_w(&AF_L, s) + 6 + text_w(&AF_M, XA_N_CL[li]);
    cv_text(xx + (w - px) / 2, y + 68 - AF_L_CAP_Y, &AF_L, s, T_TEXT);
    cv_text(xx + (w + px) / 2 - text_w(&AF_M, XA_N_CL[li]), y + 72 - AF_M_CAP_Y, &AF_M, XA_N_CL[li], T_MID);
    if (xa_flt && xa_fl) { str_cpy(s, "SAVED IN PAD ", sizeof s); fmt_cat(s, (int32_t)xa_fl); }
    else { str_cpy(s, "WHITE KEY: SAVE IN PAD ", sizeof s); fmt_cat(s, (int32_t)sel + 1); }
    cv_text(xx + (w - text_w(&AF_M, s)) / 2, y + 92 - AF_M_CAP_Y, &AF_M, s, T_THEME);
    cv_text(xx + (w - text_w(&AF_S, "BLACK KEY: LISTEN")) / 2, y + 108 - AF_S_CAP_Y, &AF_S, "BLACK KEY: LISTEN", T_MID);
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
    if (k == 1u) { xa_sdraw(r, on, sel, xx, y, w, h - 16); goto pads; }   /* (v1.9.7) SAMPLE */
    if (k == 3u) { xa_pdraw(tr, sel, xx, y, w, h); return; }   /* .. PADS */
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
        if (lit) cv_rect(bx, by, bw, 12, T_THEME);
        else if (full) cv_rect(bx, by + 2, bw, 8, T_MID);
        else cv_rect(bx, by + 10, bw, 1, T_LINE);
        if (k == sel) cv_frame(bx - 1, by - 1, bw + 2, 14, T_TEXT);
    }
}
