/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Juan Ignacio Antonucci (Juan Jiant) */
/* (v1.7.0) ALIEN's panel (alien_smp.c), with the UI's drawing (ui_engvis.c includes it before vx_draw), the minimal
 * look: the header (the station: its genre and number, the band; the dial's frequency), the song (its section, its bar),
 * the waveform of what the radio plays (a sample a block, xa.wav), and the 16 slots as pads: filled with a capture, lit
 * while it sounds, the selected one framed. No RAM: all from the radio's state */
C2_FN static void xa_draw(const track_t *t, const int32_t *A)
{
    uint32_t tr = (uint32_t)(t - trk) % NTRK, k, sb, on = xa.tr == tr && xa.band && xa_in[0].on, sel = (uint32_t)clamp(t->p[P_E4] - 1, 0, 15);
    int32_t xx = A[0], y = A[1], w = A[2], h = A[3], cy;
    char s[48];
    const xa_in_t *r = &xa_in[0];
    if (w < 120 || h < 90) return;
    if (on) {
        str_cpy(s, XA_GNAME[r->gen % (XA_NG + 1u)], sizeof s);   /* the station: its genre and its number on the dial */
        str_cat(s, " ", sizeof s - str_len(s)); fmt_cat(s, (int32_t)r->dial + 1);
    } else str_cpy(s, "RADIO OFF", sizeof s);
    cv_text(xx + 2, y + 2 - AF_X_CAP_Y, &AF_X, s, on ? T_THEME : T_MID);
    str_cpy(s, XA_BNAME[clamp(t->p[P_E1], 0, 7)], sizeof s);
    str_cat(s, " ", sizeof s - str_len(s));
    fmt_fix(s + str_len(s), 875 + (int32_t)((t->p[P_E0] + 128) & 255), 1);
    cv_text(xx + 2, y + 16 - AF_X_CAP_Y, &AF_X, s, T_MID);
    if (on) {                                           /* the song: its section and bar */
        uint32_t sec = xa_sec_at(&r->f, r->t >> 16, &sb);
        str_cpy(s, xa.tune ? "TUNING" : XA_SNAME[r->f.ty[sec] % 10u], sizeof s);
        str_cat(s, " ", sizeof s - str_len(s)); fmt_cat(s, (int32_t)(r->t >> 16) + 1);
        cv_text_r(xx + w - 2, y + 2 - AF_X_CAP_Y, &AF_X, s, T_TEXT, T_BG);
        str_cpy(s, "SONG ", sizeof s); fmt_cat(s, (int32_t)r->song + 1);
        cv_text_r(xx + w - 2, y + 16 - AF_X_CAP_Y, &AF_X, s, T_MID, T_BG);
    }
    cy = y + 32 + (h - 32 - 20) / 2;                    /* the waveform: the radio's last 32 peaks (~0.7 s), mirrored */
    for (k = 0; k < 32u; k++) {
        int32_t bx = xx + 4 + (int32_t)k * (w - 8) / 32, a = on ? (int32_t)xa.wav[(xa.wi + 1u + k) & 31u] * (h - 64) / 2 / 128 : 0;
        cv_rect(bx, cy - a, (w - 8) / 32 - 1, 2 * a + 1, k == 31u ? T_TEXT : T_THEME);
    }
    for (k = 0; k < XA_NCAP; k++) {                     /* the 16 slots: pads */
        int32_t bx = xx + 2 + (int32_t)k * ((w - 4) / 16), bw = (w - 4) / 16 - 2, by = y + h - 14;
        uint32_t full = xa_valid(xa_cap(tr, k)), lit = (xa.play >> k & 1u) && (anim_fr & 4u);
        if (lit) cv_rect(bx, by, bw, 12, T_THEME);
        else if (full) cv_rect(bx, by + 2, bw, 8, T_MID);
        else cv_rect(bx, by + 10, bw, 1, T_LINE);
        if (k == sel) cv_frame(bx - 1, by - 1, bw + 2, 14, T_TEXT);
    }
}
