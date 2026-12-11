/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Juan Ignacio Antonucci (Juan Jiant) */
/* (v1.7.0) ALIEN's panel (alien_smp.c), with the UI's drawing (ui_engvis.c includes it before vx_draw), the minimal
 * look: the header (the station: its genre and number, the band; the dial's frequency), the song (its section, its bar),
 * the waveform of what the radio plays (a sample a block, xa.wav), and the 16 slots as pads: filled with a capture, lit
 * while it sounds, the selected one framed. No RAM: all from the radio's state */
/* (v1.9.0) CAPTURE: where the station plays (its bar.step, live), the song as a strip (its sections' edges, the loop
 * START .. START + LENGTH lit, the playhead), the loop's bounds large, and what a key does here: a white stores the loop
 * in SLOT, a black plays it */
C2_IN static void xa_bs(char *s, uint32_t t16) { fmt_cat(s, (int32_t)(t16 >> 4) + 1); str_cat(s, ".", 48u - str_len(s)); fmt_cat(s, (int32_t)(t16 & 15u) + 1); }
C2_IN static void xa_cdraw(const xa_in_t *r, uint32_t on, uint32_t sel, int32_t xx, int32_t y, int32_t w, int32_t h)
{
    char s[48];
    uint32_t bars = r->f.bars ? r->f.bars : 1u, s16 = (uint32_t)(xc_v[0] - 1) * 16u + (uint32_t)(xc_v[1] - 1), li = (uint32_t)clamp(xc_v[2], 0, 7), k, b = 0;
    uint32_t e16 = s16 + (1u << li), now = (r->t >> 12) % (bars * 16u);
    int32_t sx = xx + 4, sw = w - 8, sy = y + 22, x0, x1;
    if (!on) {
        cv_text(xx + 2, y + 2 - AF_X_CAP_Y, &AF_X, "RADIO OFF", T_MID);
        cv_text(xx + (w - text_w(&AF_M, "BAND ON TO CAPTURE")) / 2, y + 44 - AF_M_CAP_Y, &AF_M, "BAND ON TO CAPTURE", T_TEXT);
        return;
    }
    str_cpy(s, XA_GNAME_OF(r->gen), sizeof s); str_cat(s, " ", sizeof s - str_len(s)); fmt_cat(s, (int32_t)r->dial + 1);
    cv_text(xx + 2, y + 2 - AF_X_CAP_Y, &AF_X, s, T_THEME);
    str_cpy(s, "LIVE ", sizeof s); xa_bs(s, now);
    cv_text_r(xx + w - 2, y + 2 - AF_X_CAP_Y, &AF_X, s, T_TEXT, T_BG);
    cv_rect(sx, sy + 6, sw, 2, T_LINE);                  /* the song: its sections' edges */
    for (k = 0; k < r->f.n; k++) { cv_rect(sx + (int32_t)(b * (uint32_t)sw / bars), sy + 2, 1, 10, T_MID); b += r->f.len[k]; }
    x0 = sx + (int32_t)(s16 * (uint32_t)sw / (bars * 16u)); x1 = sx + (int32_t)(e16 * (uint32_t)sw / (bars * 16u));
    if (x1 > sx + sw) x1 = sx + sw;
    cv_rect(x0, sy, x1 - x0 > 2 ? x1 - x0 : 2, 14, T_THEME);   /* the loop */
    x0 = sx + (int32_t)(now * (uint32_t)sw / (bars * 16u));
    cv_rect(x0, sy - 3, 2, 20, T_TEXT);                  /* the playhead */
    str_cpy(s, "", sizeof s); xa_bs(s, s16); str_cat(s, " - ", sizeof s - str_len(s)); xa_bs(s, e16);
    cv_text(xx + (w - text_w(&AF_L, s)) / 2, y + 46 - AF_L_CAP_Y, &AF_L, s, T_TEXT);
    str_cpy(s, "WHITE KEY: STORE IN ", sizeof s); fmt_cat(s, (int32_t)sel + 1);
    cv_text(xx + (w - text_w(&AF_M, s)) / 2, y + 72 - AF_M_CAP_Y, &AF_M, s, T_THEME);
    cv_text(xx + (w - text_w(&AF_S, "BLACK KEY: LISTEN")) / 2, y + 92 - AF_S_CAP_Y, &AF_S, "BLACK KEY: LISTEN", T_MID);
    (void)h;
}
/* (v1.9.0) HARM: FOLLOW or FREE large; FOLLOW: the project's key it follows, both: the key the station plays in now */
C2_IN static void xa_hdraw(const track_t *t, const xa_in_t *r, uint32_t on, int32_t xx, int32_t y, int32_t w)
{
    static const char *const NN[12] C2_RO = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
    char s[48];
    const char *hv = xa.hfree ? "FREE" : "FOLLOW";
    cv_text(xx + (w - text_w(&AF_L, hv)) / 2, y + 22 - AF_L_CAP_Y, &AF_L, hv, T_THEME);
    if (xa.hfree) str_cpy(s, "EACH SONG ITS OWN KEY", sizeof s);
    else {
        str_cpy(s, "PROJECT ", sizeof s); str_cat(s, NN[clamp(t->p[P_ROOT], 0, 11)], sizeof s - str_len(s));
        str_cat(s, " ", sizeof s - str_len(s)); str_cat(s, desc_nm(&TP[P_SCALE], clamp(t->p[P_SCALE], 0, N_SCALE_N - 1)), sizeof s - str_len(s));
    }
    cv_text(xx + (w - text_w(&AF_M, s)) / 2, y + 50 - AF_M_CAP_Y, &AF_M, s, T_TEXT);
    if (on) {
        str_cpy(s, XA_GNAME_OF(r->gen), sizeof s); str_cat(s, " IN ", sizeof s - str_len(s));
        str_cat(s, NN[((uint32_t)(XA_SONGS[r->gen % XA_NS].rsv[1] >> 4) + 12u + (uint32_t)(int32_t)r->tr) % 12u], sizeof s - str_len(s));
    } else str_cpy(s, "RADIO OFF", sizeof s);
    cv_text(xx + (w - text_w(&AF_M, s)) / 2, y + 72 - AF_M_CAP_Y, &AF_M, s, on ? T_MID : T_DIM);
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
    if (cur_page()->id[0] == ID_XC0 + 3u) {             /* (v1.9.0) HARM */
        xa_hdraw(t, r, on, xx, y, w);
        return;
    }
    if (cur_page()->id[0] == ID_XC0) {                  /* (v1.9.0) CAPTURE */
        xa_cdraw(r, on, sel, xx, y, w, h);
        goto pads;
    }
    if (cur_page()->id[0] == P_E4) {                    /* (v1.7.0) CHOP: VOXEL, the selected capture's cloud */
        const xa_cap_t *c = xa_cap(tr, sel);
        uint32_t lv = (xa.play >> sel & 1u) ? (uint32_t)(uint8_t)xa.wav[xa.wi & 31u] : 0u;
        sh_voxel(xx, y, w, h - 18, xa_valid(c) ? c->sid ^ c->bar * 977u ^ c->dial : sel * 2654435761u, (int32_t)lv);
        goto pads;
    }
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
