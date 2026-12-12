/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Juan Ignacio Antonucci (Juan Jiant) */
/* (v1.7.0) ALIEN's panel (alien_smp.c), with the UI's drawing (ui_engvis.c includes it before vx_draw), the minimal
 * look: the header (the station: its genre and number, the band; the dial's frequency), the song (its section, its bar),
 * the waveform of what the radio plays (a sample a block, xa.wav), and the 16 slots as pads: filled with a capture, lit
 * while it sounds, the selected one framed. No RAM: all from the radio's state */
/* (v1.9.0) CAPTURE (where the station plays, the song as a strip with the loop lit, the loop's bounds large, what a key
 * does here) and HARM (FOLLOW or FREE large, the key followed, the station's), every word 16 px or larger: ui_poster.c
 * pz_xcap (the Bluetooth segment), pz_xharm (the second); this runs only once bt_hw_seg() said both are this build's */
BTAPP_FN static void pz_xcap(const xa_in_t *r, uint32_t on, uint32_t sel, int32_t xx, int32_t y, int32_t w);
C2_IN static void pz_xharm(const track_t *t, const xa_in_t *r, uint32_t on, int32_t xx, int32_t y, int32_t w);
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
        pz_xharm(t, r, on, xx, y, w);
        return;
    }
    if (cur_page()->id[0] == ID_XC0) {                  /* (v1.9.0) CAPTURE */
        pz_xcap(r, on, sel, xx, y, w);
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
        int32_t bx = xx + 2 + (int32_t)k * ((w - 4) / 16), bw = (w - 4) / 16 - 2, by = (pz_k && pz_fs ? 160 : y + h) - 14;   /* (v1.9.3:
                                                         * over the foot's words) */
        uint32_t full = xa_valid(xa_cap(tr, k)), lit = (xa.play >> k & 1u) && (anim_fr & 4u);
        if (lit) cv_rect(bx, by, bw, 12, T_THEME);
        else if (full) cv_rect(bx, by + 2, bw, 8, T_MID);
        else cv_rect(bx, by + 10, bw, 1, T_LINE);
        if (k == sel) cv_frame(bx - 1, by - 1, bw + 2, 14, T_TEXT);
    }
}
