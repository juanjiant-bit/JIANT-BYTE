/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Juan Ignacio Antonucci (Juan Jiant)
 * JIANT (FELUCCA TONIC): EDIT > SOUND and SOUND 2, a sound of the DRUM-X kit (docs/TONIC-DRUMX.md). */
/* Shown in the EDIT family on a DRUM track (ui.c page_visible). They edit the section's kit
 * (drumx_voice.c dx_kit, saved with the section: project.c FUNA):
 *   SOUND    LANE (the sound: BD .. CB; a key struck on the track picks its lane too), SIDE (patch A or B), PTCH, PMOD
 *   SOUND 2  DCAY, NOIS, COLR, MODE (the oscillator's wave, the noise filter, SNAP: 32 combinations; V10.7.8 the
 *            filter GR, the guiro's scrape: PMOD its SCRAPE, the stroke's length)
 *   SOUND 3  (JIANT 0.4) LANE again, PMOD's mode (DECAY LONG NOISE SINE), DRIVE (OFF / ON), the wave alone
 * The values are the side's; the MORPH plays between the two (EDIT 2 MRPH). The panel shows the kit's specimen
 * with the sound's organ singled out (ui_plates.c graph_p_drum: the iris, its node lit). */
static uint8_t dx_ui_seen = 0xFFu;                   /* the last key note followed */
#define DX_LANE_ABBR (DRUM_AB + 1)                       /* (eumel, flash: eng_drum.c's table) */

/* a key struck on the track (seq.c key_on: last_note) picks the sound it plays */
static void dx_follow(void)
{
    if (last_note != dx_ui_seen) {
        if (dx_ui_seen != 0xFFu)                     /* (the first look only takes note of it) */
            dx_ui_lane = (uint8_t)drum_note_lane(TSEL,last_note);
        dx_ui_seen = last_note;
    }
}


/* (JIANT 0.6.54) the pages, the whole kit first, then a sound: KIT (EDIT 1), KIT 2 (EDIT 2), KIT 3 (TONE's BP and FEEDBK,
 * IMAGE: dx_kit3_*), X-MOD, FILTER, LEVELS; then SOUND 1..4, KNOB 1 the sound on each:
 *   SOUND    LANE SIDE PITCH PMOD          SOUND 3  LANE MODE PM.TYPE DRIVE
 *   SOUND 2  LANE DECAY NOISE COLOR        SOUND 4  LANE LAYER FEEDBK SEND (the bus and how much on one knob) */
static void dw_knob(uint32_t pn, uint32_t k, int32_t s);
static void dw_cards(uint32_t pn);
static void dx_lane_turn(int32_t s) { dx_ui_lane = (uint8_t)clamp((int32_t)dx_ui_lane + (s > 0 ? 1 : -1), 0, 7); }
/* KNOB k (0..3) turned s on a SOUND page or X-MOD */
static __attribute__((noinline)) void dx_knob(const page_t *pg, uint32_t k, int32_t s)
{
    uint32_t pn = dx_pagen(pg);
    if (pn >= 20u || !BYTE_DX_OLD) { dw_knob(pn, k, s); return; }   /* (DRUM-W's own pages; KIT LFO in no chain) */
    if (pn == 4u) {                                     /* (JIANT 0.5.1) KIT LFO: the kit's, not a sound's */
        static const uint8_t MX[4] = {8, 127, 4, 127};
        int32_t v0 = dx_mot[k & 3u];
        dx_mot[k & 3u] = (uint8_t)clamp(v0 + (MX[k & 3u] > 8 ? accel(EN_K1 + k, s, 127) : (s > 0 ? 1 : -1)), 0, MX[k & 3u]);
    }
}
/* KIT 3 (the whole kit): KNOB 1 BP, 2 FEEDBK (TONE's, dx_tone), (0.7.9) 3 HANDS (the CLAP's, dx_hands), (0.9.9-snd1)
 * 4 GLUE (the bus's, eng_drum.c dx_glue: KIT 3's free knob) */
static __attribute__((unused)) void dx_kit3_knob(uint32_t k, int32_t s)   /* (KIT 3, KIT 4: in no chain, ui.c BYTE_DX_OLD) */
{
    if(cur_page()->title[4]=='4') {                    /* KIT 4: KNOB 1 the KEY MAP (V10.6o: KNOB 1's ACOUST gone; codex/
                                                         * coherence: was KNOB 2) */
        if(!k) TSEL->p[P_DKEYMODE]=(int16_t)clamp(TSEL->p[P_DKEYMODE]+(s>0?1:-1),0,9);   /* (V10.6r) 2..9: OCT -1 a lane's chromatic run */
        return;
    }
    uint32_t bp = DX_TONE_BP(dx_tone), fb = DX_TONE_FB(dx_tone);
    if (k == 0u) bp = (uint32_t)clamp((int32_t)bp + (s > 0 ? 1 : -1), 0, 15);
    else if (k == 2u) dx_hands = (uint8_t)clamp((int32_t)dx_hands + (s > 0 ? 1 : -1), 0, 15);
    else dx_glue = (uint8_t)clamp((int32_t)dx_glue + (s > 0 ? 1 : -1), 0, 15);
    dx_tone = (uint8_t)(bp | fb << 4);
}

/* the four cards of a SOUND page or X-MOD */
static void dx_cards(const page_t *pg)
{
    uint32_t pn = dx_pagen(pg);
    char val[12];
    dx_follow();
    if (pn >= 20u || !BYTE_DX_OLD) { dw_cards(pn); return; }   /* (DRUM-W's own pages; KIT LFO in no chain) */
    {                                                   /* (JIANT 0.5.1) KIT LFO */
        static const char RT[] = "OFF\0" "4BAR\0" "2BAR\0" "1BAR\0" "1/2\0" "1/4\0" "1/8\0" "1/16\0" "1/32";   /* (str_nth: a text each, no pointer each) */
        static const char SH[] = "SINE\0TRI\0SAW\0RAMP\0S&H";   /* (str_nth: a text each, no pointer each) */
        gauge_column(0, "RATE", str_nth(RT, dx_mot[XM_RATE] % 9u), dx_mot[XM_RATE] ? VAL(0u) : T_DIM, dx_mot[XM_RATE] * 125);
        fmt_int(val, dx_mot[XM_DPTH]);
        gauge_column(1, "DEPTH", val, dx_mot[XM_DPTH] ? VAL(1u) : T_DIM, dx_mot[XM_DPTH] * 1000 / 127);
        hot_gauge_column(2, "SHAPE", str_nth(SH, dx_mot[XM_SHPE] % 5u), dx_mot[XM_SHPE] * 250);
        fmt_int(val, dx_mot[XM_RAND]);
        gauge_column(3, "RAND", val, dx_mot[XM_RAND] ? VAL(3u) : T_DIM, dx_mot[XM_RAND] * 1000 / 127);
    }
}
/* what the cards and the panel show changed */
static uint32_t dx_sig(void)
{
    const dx_lane_t *L = &dx_kit[dx_ui_lane & 7u];
    uint32_t h = (uint32_t)dx_ui_lane * 31u + dx_ui_side * 977u + L->mode * 131u, i;
    h ^= (uint32_t)dx_mot[0] << 24 ^ (uint32_t)dx_mot[1] << 16 ^ (uint32_t)dx_mot[2] << 8 ^ dx_mot[3];   /* (X-MOD) */
    h = (h ^ (uint32_t)TSEL->p[P_DKEYMODE] << 24 ^ dx_tone ^ (uint32_t)dx_hands << 8 ^ (uint32_t)dx_glue << 12) * 2654435761u;   /* (TONE, HANDS, GLUE) */
    for (i = 0; i < DV_NLANE; i++)                      /* (0.6.48) the SENDs, (0.6.49) the LAYERs */
        h = (h ^ dx_snd[i] ^ (uint32_t)dx_lay[i] << 8) * 16777619u;
    for (i = 0; i < DXP_N; i++)
        h = (h ^ (uint32_t)L->a[i] << 8 ^ L->b[i]) * 16777619u;
    for (i = 0; i < sizeof(dw_lane_t); i++)                /* (DRUM-W) the pad's tables and motion */
        h = (h ^ ((const uint8_t *)&dw_kit[dx_ui_lane & 7u])[i]) * 16777619u;
    return h;
}



/* (V10.6z6) EDIT > SWARM, SWARM 2 on a SWARM track (eng_input.c sw_sv): KNOB 1 SIDE (FAR / NEAR, as SOUND's A / B), then
 * the side's values: RATE MOVE TONE, NOISE MOD; SWARM 2's KNOB 4 NOW, where the morph is (0 FAR .. 128 NEAR), named by
 * what gives it (PROX, AIR, SELF: none). In the second code segment (v1.3b7; was the Bluetooth segment's, now full):
 * its pages are a SWARM track's; without the segments they show nothing and turn nothing (sw_ui_knob, sw_ui_cards) */
static uint8_t sw_ui_side SW_POOL;
C2_FN static void sw_ui_knob_bt(const page_t *pg, uint32_t k, int32_t s)
{
    uint32_t q = pg->title[5] == ' ' ? 3u : 0u;
    if (k == 0u)
        sw_ui_side = s > 0;
    else if (k + q - 1u < SWS_N)
        sw_sv_put(TSEL, sw_ui_side, k + q - 1u, sw_sv(TSEL, sw_ui_side, k + q - 1u) + accel(EN_K1 + k, s, 127));
}
C2_FN static void sw_ui_cards_bt(const page_t *pg)
{
    static const char LB[] = "RATE\0MOVE\0TONE\0NOISE\0MOD\0SELF\0AIR\0PROX";   /* (str_nth: a text each, no pointer each) */
    uint32_t q = pg->title[5] == ' ' ? 3u : 0u, c, i;
    char val[8];
    hot_gauge_column(0, "SIDE", sw_ui_side ? "NEAR" : "FAR", sw_ui_side ? 1000 : 0);
    for (c = 1; c < 4u; c++) {                          /* (RATE as the note, 1/1 .. 1/32; NOW the morph, by its source) */
        int32_t v = (i = c + q - 1u) < SWS_N ? sw_sv(TSEL, sw_ui_side, i) : sm.mq;
        val[0] = '1', val[1] = '/';
        fmt_int(val + (i ? 0 : 2), i ? v : 1 << ((uint32_t)v * 6u >> 7));
        hot_gauge_column(c, str_nth(LB, i < SWS_N ? i : 5u + sm.src % 3u), val, v * 1000 / 128);
    }
}
static __attribute__((noinline)) void sw_ui_knob(const page_t *pg, uint32_t k, int32_t s) { if (bt_hw_seg()) sw_ui_knob_bt(pg, k, s); }
static __attribute__((noinline)) void sw_ui_cards(const page_t *pg) { if (bt_hw_seg()) sw_ui_cards_bt(pg); }

/* (DRUM-W) the panel of WAVE A .. NOISE: pad A's table as its four frames stacked in depth, the frame it plays now lit
 * where it is (the hit's place, live, or its POS at rest) and the SCAN's way under it; B's frame beside it with the
 * STRUCT joining them; the eight pads below, the one edited framed, the ones sounding lit */
static void dw_wave_line(const int16_t *m, int32_t x, int32_t y, int32_t w, int32_t a, uint16_t c, int32_t th)
{
    int32_t k, px = x, py = y - (m[0] * a >> 15);
    for (k = 1; k <= (int32_t)DW_N; k++) {
        int32_t nx = x + k * w / (int32_t)DW_N, ny = y - (m[k] * a >> 15);
        if (th > 1) cv_line_t(px, py, nx, ny, c, th);
        else cv_line(px, py, nx, ny, c);
        px = nx; py = ny;
    }
}
/* (DRUM-W) MOD ENV's or MOD LFO's shape in a box (x, y, 66 x 34), lit to where the hit is */
static void dw_mod_box(const dw_lane_t *D, int lfo, int32_t x, int32_t y, int32_t on)
{
    int32_t k, px = 0, py = 0, w = 64, h = 30, idle = lfo ? !D->lrate || D->ldep == 64 : D->eamt == 64;   /* (shown whole, dim when it does nothing) */
    cv_rect(x, y, 66, 34, T_SURF);
    for (k = 0; k <= w; k++) {
        int32_t vq;
        if (lfo) {                                       /* two turns of the shape */
            uint32_t ph = (uint32_t)k * (0x80000000u / (uint32_t)w) * 4u;
            switch (D->lshp) {
            case DWL_SINE: vq = sine_i(ph); break;
            case DWL_SQR: vq = ph < 0x80000000u ? 32767 : -32767; break;
            case DWL_RAMP: vq = (int32_t)(ph >> 16) - 32768; break;
            case DWL_SH: vq = (int32_t)(fvm_hash((ph >> 29) * 977u + 7u + (uint32_t)(k >= w / 2) * 131u) >> 17) - 32768; break;
            default: vq = (int32_t)(ph >> 15); vq = vq < 65536 ? vq - 32768 : 98303 - vq; break;
            }
            vq = D->ldep < 64 ? -vq : vq;
        } else {                                         /* ATTACK then DECAY, their times on a log scale */
            int32_t ta = D->eatk * w / 254, td = w - ta, e;
            if (k < ta) e = k * 32767 / (ta ? ta : 1);
            else { int32_t x2 = (k - ta) * 65535 / (td ? td : 1); x2 = x2 * 127 / (D->edec + 16); x2 = x2 > 65535 ? 65535 : x2; e = (int32_t)(((65535u - (uint32_t)x2) * (65535u - (uint32_t)x2)) >> 17); }
            vq = D->eamt < 64 ? -e : e;
        }
        {
            int32_t nx = x + 1 + k, ny = y + 17 - (vq * h / 2 >> 15);
            if (k) cv_line(px, py, nx, ny, idle ? T_DIM : heat_col(on ? 230 : 160));
            px = nx; py = ny;
        }
    }
    cv_line(x + 1, y + 17, x + 65, y + 17, ux_mix(T_SURF, T_DIM, 60));
}
static const char DW_PADS[] = "KICK\0SNARE\0CLAP\0HAT C\0HAT O\0TOM\0RIM\0BELL";   /* (v1.1b5: packed, str_nth) */
static const char *dw_tname(uint32_t ta) { return ta >= DW_REF ? str_nth(N_DWREF, ta - DW_REF) : wt_tname(ta); }   /* (v1.8.1: REF's voices) */
#define DW_PAD(k) str_nth(DW_PADS, (unsigned)(k))
static const char DW_LPS[] __attribute__((aligned(4))) = "WT POS\0MORPH\0DECAY\0STRIKE\0ATTACK\0FOLD\0GAIN\0CUTOFF";   /* (PLAY's, COLOR's:
                                                         * the kit's, DW_PL DW_CO) */
#define DW_LP(k) str_nth(DW_LPS, (unsigned)(k))
static const uint8_t DW_PL[4] = {P_E2, P_E0, P_E3, P_E5}, DW_CO[4] = {P_E1, P_E6, P_E7, P_FCUT};
static uint32_t dw_side(void);
static void dw_panel(void)
{
    uint32_t ln = dx_ui_lane & 7u, k, pn = dx_pagen(cur_page());
    const dw_lane_t *D = &dw_kit[ln];
    int16_t m[DW_N + 1u];
    int32_t top = (int32_t)(DW_FR - 1u) * 256, lv = dw_live[ln], on = (lv & 0x8000) != 0, p0 = D->pos * top / 127;
    int32_t sp = on ? (lv & 0x7FFF) : p0;
    int32_t se = D->edst == DWD_POSA || D->edst == DWD_POS ? clamp(p0 + ((int32_t)D->eamt - 64) * 12, 0, top) : p0;
    int32_t H = (int32_t)graph_h(), ex = clamp(H - 122, 0, 40), x0 = 8, y0 = 84 + ex, dx = 10, dy = 12 + ex / 7, w = 104, a = 12 + ex / 7;
    int32_t py = H - 17;                                 /* (v1.9.3: the panel's height, rows 24 .. 173: the pads at its
                                                         * foot, the frames and B taller over them) */
    cv_text(6, 4 - AF_S_CAP_Y, &AF_S, DW_PAD(ln), T_ACCENT);
    cv_text(60, 4 - AF_S_CAP_Y, &AF_S, dw_tname(D->ta), T_TEXT);
    if (D->ta >= DW_REF) {                               /* (v1.8.1) a REF pad: the radio's voice, its song, its TUNE DECAY
                                                         * COLOR (the patch sounding's, 64 as written) */
        const dx_lane_t *L = &dx_kit[ln];
        const uint8_t *v = dw_side() ? L->b : L->a;
        static const uint8_t PI[3] = {DXP_PITCH, DXP_DECAY, DXP_COLOR};
        uint32_t r = D->ta - DW_REF;
        char val[8];
        int32_t yc = (py - 14) / 2 + 8;                  /* (v1.9.3: the block centred over the pads) */
        cv_text(8, yc - 20 - AF_S_CAP_Y, &AF_S, "RADIO VOICE", T_DIM);
        cv_text(8, yc - 4 - AF_L_CAP_Y, &AF_L, r < 4u ? "REF06" : r < 7u ? "REF01" : "REF02", on ? heat_col(235) : T_THEME);
        for (k = 0; k < 3u; k++) {
            int32_t x = (int32_t)v[PI[k]] - 64, y = yc - 32 + (int32_t)k * 24;
            cv_text(150, y + 2 - AF_S_CAP_Y, &AF_S, str_nth("TUNE\0DECAY\0COLOR", k), T_DIM);
            fmt_int(val, x);
            cv_text_r(232, y - AF_M_CAP_Y, &AF_M, val, x ? T_ACCENT : T_TEXT, T_BG);
        }
    } else {
        for (k = DW_FR; k-- > 0;) {                          /* the frames, the far one first */
            int32_t ox = x0 + (int32_t)k * dx, oy = y0 - (int32_t)k * dy;
            dw_frame(m, D->ta, (int32_t)k * 256);
            dw_wave_line(m, ox, oy, w, a, ux_mix(T_BG, heat_col(60 + (int32_t)k * 40), 55), 1);   /* (thermal: the far frames hotter) */
        }
        {                                                    /* the ENV's way on POS, then where it plays */
            int32_t xa = x0 + p0 * dx / 256, ya = y0 - p0 * dy / 256, xb = x0 + se * dx / 256, yb = y0 - se * dy / 256;
            int32_t xs = x0 + sp * dx / 256, ys = y0 - sp * dy / 256;
            cv_line_t(xa + w + 6, ya, xb + w + 6, yb, ux_mix(T_BG, T_THEME, 50), 2);
            dw_frame(m, D->ta, sp);
            dw_wave_line(m, xs, ys, w, a + 2, heat_col(on ? 235 : 170), 2);
            cv_rect(xs + w + 4, ys - 2, 5, 5, heat_col(on ? 245 : 170));
        }
        if (pn == 23u) {                                    /* MOVE: the modulators */
            cv_text(160, 4 - AF_S_CAP_Y, &AF_S, str_nth(N_DWD, D->edst % DWD_N), T_ACCENT);
            dw_mod_box(D, 0, 160, 16 + ex / 4, on);
            cv_text(160, 54 + ex / 2 - AF_S_CAP_Y, &AF_S, str_nth(N_DWD, D->ldst % DWD_N), T_ACCENT);
            dw_mod_box(D, 1, 160, 66 + ex * 3 / 4, on);
        } else if (D->bamt) {                                /* B, at its place, by the STRUCT */
            int32_t bp = clamp(D->bpos * top / 127 + (on ? sp - p0 : 0), 0, top), bh = 34 + ex;
            cv_text(160, 22 - AF_S_CAP_Y, &AF_S, str_nth(N_DWS, D->str % DWS_N), T_ACCENT);
            cv_text(160, 36 - AF_S_CAP_Y, &AF_S, wt_tname(D->tb), T_TEXT);
            cv_rect(160, 48, 74, bh, T_SURF);
            dw_frame(m, D->tb, bp);
            dw_wave_line(m, 165, 48 + bh / 2, 64, (15 * D->bamt / 127 + 2) * bh / 34, heat_col(90 + D->bamt), 1);
        } else
            cv_text(160, 36 - AF_S_CAP_Y, &AF_S, "B OFF", T_DIM);
    }
    for (k = 0; k < 8u; k++) {                           /* the pads (v1.9.3, the owner: no boxes; the one edited
                                                         * underlined, the ones sounding hot, their names in B) */
        int32_t px = 6 + (int32_t)k * 29, s2 = (dw_live[k] & 0x8000) != 0;
        cv_text(px + 13 - (int32_t)text_w(&AF_B, DX_LANE_ABBR[k]) / 2, py - AF_B_CAP_Y, &AF_B, DX_LANE_ABBR[k],
                s2 ? heat_col(235) : k == ln ? T_TEXT : T_DIM);
        if (k == ln && !gfx_zb) cv_rect(px + 3, py + 13, 20, 2, T_ACCENT);
    }
}

/* ---- (DRUM-W, its own UI) eight pages, four knobs each, the pad by its key or KNOB 1:
 *   PLAY   FEEDBK MORPH DECAY STRIKE (the kit, to play)   BODY   PAD PITCH SWEEP DECAY
 *   WAVE   PAD TABLE A POS TABLE B                        NOISE  PAD NOISE CUTOFF TYPE
 *   SHAPE  PAD STRUCT AMOUNT RATIO                        COLOR  ATTACK FOLD GAIN CUTOFF (the kit's)
 *   MOVE   PAD ENV DECAY LFO                              MIX    PAD LEVEL STEREO METAL
 * BODY and NOISE edit the patch sounding: A with MORPH under the middle, B over it */
enum { DWP_PLAY = 20, DWP_WAVE, DWP_SHAPE, DWP_MOVE, DWP_BODY, DWP_NOISE, DWP_COLOR, DWP_MIX, DWP_SEND, DWP_SNARE, DWP_KICK, DWP_CURVE };
static uint8_t dw_dkp;                               /* (v14g) the KICK page's PART (whose DUCK depth) */
static const char N_DWB[] = "OFF\0CHO\0DLY\0REV";   /* (v1.2 SEND) a pad's bus (eng_drum.c DXS_BUS) */
static const uint8_t DW_TYPE[10][2] = {{DWN_WHITE, DXF_HP}, {DWN_WHITE, DXF_BP}, {DWN_WHITE, DXF_LP}, {DWN_PINK, DXF_BP}, {DWN_PINK, DXF_LP},
                                       {DWN_BROWN, DXF_LP}, {DWN_VIOLET, DXF_HP}, {DWN_VIOLET, DXF_BP}, {DWN_RESON, DXF_BP}, {DWN_RESON, DXF_HP}};
static const char N_DWTY[] = "WHT HP\0WHT BP\0WHT LP\0PNK BP\0PNK LP\0BRN LP\0VIO HP\0VIO BP\0RES BP\0RES HP";   /* (str_nth: a text each, no pointer each) */
static uint32_t dw_side(void) { return TSEL->p[P_E0] >= 64; }   /* (the patch sounding) */
static uint32_t dw_type_ix(const dx_lane_t *L, const dw_lane_t *D)
{
    uint32_t f = (L->mode >> 2) & 3u, k;
    for (k = 0; k < 10u; k++) if (DW_TYPE[k][0] == D->noise && DW_TYPE[k][1] == (f > 2u ? DXF_BP : f)) return k;
    return 0;
}
static void dw_knob(uint32_t pn, uint32_t k, int32_t s)
{
    dx_lane_t *L = &dx_kit[dx_ui_lane & 7u];
    dw_lane_t *D = &dw_kit[dx_ui_lane & 7u];
    uint8_t *v = dw_side() ? L->b : L->a;
    int32_t st = s > 0 ? 1 : -1, ac = accel(EN_K1 + k, s, 127);
    int16_t *p = TSEL->p;
    if (pn == DWP_PLAY || pn == DWP_COLOR) {            /* (the kit's: the engine's own) */
        uint32_t id = (pn == DWP_PLAY ? DW_PL : DW_CO)[k & 3u];
        p[id] = (int16_t)clamp(p[id] + ac, 0, 127);
        return;
    }
    if (pn == DWP_SNARE) {                              /* (v1.4b2) the SNARE's layer, the kit's: BODY TUNE WIRES LENGTH */
        int32_t x = k == 1u && !dw_snr[1] ? 64 : dw_snr[k & 3u];   /* (TUNE: 1 .. 127, 64 the pad's pitch; 0 stored: 64) */
        dw_snr[k & 3u] = (uint8_t)clamp(x + ac, k == 1u ? 1 : 0, 127);
        return;
    }
    if (pn == DWP_CURVE) {                              /* (v14h) SWEEP SNAP METAL CUBE, the kit's */
        dw_crv[k & 3u] = (uint8_t)clamp((int32_t)dw_crv[k & 3u] + ac, 0, 127);
        return;
    }
    if (pn == DWP_KICK) {                               /* (v14g) CLICK DRIVE, the kit's; PART and its DUCK (0: MASTER's) */
        if (k < 2u) dw_kck[k] = (uint8_t)clamp((int32_t)dw_kck[k] + ac, 0, 127);
        else if (k == 2u) dw_dkp = (uint8_t)clamp((int32_t)dw_dkp + st, 0, NTRK - 1);
        else duck_dp[dw_dkp % NTRK] = (uint8_t)clamp((int32_t)duck_dp[dw_dkp % NTRK] + ac, 0, 101);
        return;
    }
    if (k == 0u) { dx_lane_turn(s); return; }           /* KNOB 1: the pad */
    if (D->ta >= DW_REF && (pn == DWP_SHAPE || pn == DWP_MOVE)) return;   /* (v1.8.1: a REF pad has no tables) */
    if (D->ta >= DW_REF && (pn != DWP_WAVE || k != 1u) && (pn == DWP_WAVE || pn == DWP_BODY || pn == DWP_NOISE)) {   /* (v1.8.1) a REF pad:
                                                         * TUNE (PITCH) DECAY COLOR, both patches; SWEEP NOISE TYPE none */
        uint32_t x = pn == DWP_WAVE ? (k == 2u ? DXP_PITCH : DXP_COLOR) : pn == DWP_BODY ? (k == 2u ? DXP_N : k == 1u ? DXP_PITCH : DXP_DECAY)
                                    : k == 2u ? DXP_COLOR : DXP_N;
        if (x < DXP_N) L->a[x] = L->b[x] = (uint8_t)clamp(v[x] + ac, 0, 127);
        return;
    }
    switch (pn * 4u + k) {
    case DWP_WAVE * 4u + 1u: {                          /* TABLE A: the tables, then (v1.8.1) REF's voices */
        int32_t i = D->ta < DW_NTU ? D->ta : D->ta >= DW_REF ? (int32_t)(DW_NTU + D->ta - DW_REF) : (int32_t)DW_NTU - 1;
        i = clamp(i + st, 0, (int32_t)(DW_NTU + DW_NREF) - 1);
        D->ta = (uint8_t)(i < (int32_t)DW_NTU ? i : (int32_t)(DW_REF - DW_NTU) + i);
        break;
    }
    case DWP_WAVE * 4u + 2u: D->pos = (uint8_t)clamp((int32_t)D->pos + ac, 0, 127); break;
    case DWP_WAVE * 4u + 3u: D->tb = (uint8_t)clamp((int32_t)D->tb + st, 0, DW_NTU - 1); break;
    case DWP_SHAPE * 4u + 1u: D->str = (uint8_t)clamp((int32_t)D->str + st, 0, DWS_N - 1); break;
    case DWP_SHAPE * 4u + 2u: D->bamt = (uint8_t)clamp((int32_t)D->bamt + ac, 0, 127); break;
    case DWP_SHAPE * 4u + 3u: D->ratio = (uint8_t)clamp((int32_t)D->ratio + st, 0, (int32_t)DW_NRAT - 1); break;
    case DWP_MOVE * 4u + 1u: D->eamt = (uint8_t)clamp((int32_t)D->eamt + ac, 0, 127); break;
    case DWP_MOVE * 4u + 2u: D->edec = (uint8_t)clamp((int32_t)D->edec + ac, 0, 127); break;
    case DWP_MOVE * 4u + 3u:                            /* LFO: its depth (a rate given the first time) */
        D->ldep = (uint8_t)clamp((int32_t)D->ldep + ac, 0, 127);
        if (!D->lrate && D->ldep != 64u) D->lrate = 60;
        break;
    case DWP_BODY * 4u + 1u: v[DXP_PITCH] = (uint8_t)clamp(v[DXP_PITCH] + ac, 0, 127); break;
    case DWP_BODY * 4u + 2u: v[DXP_PMOD] = (uint8_t)clamp(v[DXP_PMOD] + ac, 0, 127); break;
    case DWP_BODY * 4u + 3u: v[DXP_DECAY] = (uint8_t)clamp(v[DXP_DECAY] + ac, 0, 127); break;
    case DWP_NOISE * 4u + 1u: v[DXP_NOISE] = (uint8_t)clamp(v[DXP_NOISE] + ac, 0, 127); break;
    case DWP_NOISE * 4u + 2u: v[DXP_COLOR] = (uint8_t)clamp(v[DXP_COLOR] + ac, 0, 127); break;
    case DWP_NOISE * 4u + 3u: {
        uint32_t ix = (uint32_t)clamp((int32_t)dw_type_ix(L, D) + st, 0, 9);
        D->noise = DW_TYPE[ix][0];
        L->mode = (uint8_t)((L->mode & ~0x0Cu) | (uint32_t)DW_TYPE[ix][1] << 2);
        break;
    }
    case DWP_MIX * 4u + 1u: p[P_LN0 + (dx_ui_lane & 7u)] = (int16_t)clamp(p[P_LN0 + (dx_ui_lane & 7u)] + ac, 0, 127); break;
    case DWP_MIX * 4u + 2u: p[P_DXIMG] = (int16_t)clamp(p[P_DXIMG] + ac, 0, 127); break;
    case DWP_SEND * 4u + 1u: {                          /* (v1.2) BUS: OFF CHO DLY REV, the amount kept */
        uint32_t sn = dx_snd[dx_ui_lane & 7u], b = (uint32_t)clamp((int32_t)DXS_BUS(sn) + st, 0, 3);
        dx_snd[dx_ui_lane & 7u] = (uint8_t)(b << 6 | (b ? (DXS_AMT(sn) ? (uint32_t)DXS_AMT(sn) : 24u) : 0u));
        break;
    }
    case DWP_SEND * 4u + 2u: {                          /* .. AMOUNT 0..63 (turned on OFF: into the REVERB) */
        uint32_t sn = dx_snd[dx_ui_lane & 7u], b = DXS_BUS(sn) ? DXS_BUS(sn) : 3u;
        dx_snd[dx_ui_lane & 7u] = (uint8_t)(b << 6 | (uint32_t)clamp(DXS_AMT(sn) + ac, 0, 63));
        break;
    }
    case DWP_SEND * 4u + 3u: dw_ktone = (int8_t)clamp((int32_t)dw_ktone + ac, -64, 63); break;   /* (v1.2) the kit's TONE */
    case DWP_MIX * 4u + 3u: dx_tone = (uint8_t)((dx_tone & 0xF0u) | (uint32_t)clamp((int32_t)DX_TONE_BP(dx_tone) + st, 0, 15)); break;
    }
}
static void dw_cards(uint32_t pn)
{
    const dx_lane_t *L = &dx_kit[dx_ui_lane & 7u];
    const dw_lane_t *D = &dw_kit[dx_ui_lane & 7u];
    const uint8_t *v = dw_side() ? L->b : L->a;
    const int16_t *p = TSEL->p;
    char val[12], ln[8];
    uint32_t sd = (pn == DWP_BODY || pn == DWP_NOISE);
    if (pn == DWP_PLAY || pn == DWP_COLOR) {
        uint32_t c;
        for (c = 0; c < 4u; c++) {
            uint32_t id = (pn == DWP_PLAY ? DW_PL : DW_CO)[c];
            fmt_int(val, p[id]);
            hot_gauge_column(c, DW_LP(c + (pn == DWP_PLAY ? 0u : 4u)), val, p[id] * 1000 / 127);
        }
        return;
    }
    if (pn == DWP_CURVE) {                              /* (v14h) the references' laws (0: the pad's own, OFF) */
        static const char NM[] = "SWEEP\0SNAP\0METAL\0CUBE";
        uint32_t c;
        for (c = 0; c < 4u; c++) {
            fmt_int(val, dw_crv[c]);
            gauge_column(c, str_nth(NM, c), dw_crv[c] ? val : "OFF", dw_crv[c] ? VAL(c) : T_DIM, dw_crv[c] * 1000 / 127);
        }
        return;
    }
    if (pn == DWP_KICK) {                               /* (v14g) CLICK DRIVE PART DUCK */
        uint32_t d = duck_dp[dw_dkp % NTRK];
        fmt_int(val, dw_kck[0]); gauge_column(0, "CLICK", dw_kck[0] ? val : "OFF", dw_kck[0] ? VAL(0u) : T_DIM, dw_kck[0] * 1000 / 127);
        fmt_int(val, dw_kck[1]); gauge_column(1, "DRIVE", dw_kck[1] ? val : "OFF", dw_kck[1] ? VAL(1u) : T_DIM, dw_kck[1] * 1000 / 127);
        val[0] = 'T'; val[1] = (char)('1' + dw_dkp % NTRK); val[2] = 0; hot_gauge_column(2, "PART", val, (int32_t)(dw_dkp % NTRK) * 200);
        fmt_int(val, (int32_t)d - 1); gauge_column(3, "DUCK", d ? val : "MASTER", d ? VAL(3u) : T_DIM, d ? ((int32_t)d - 1) * 10 : 0);
        return;
    }
    if (pn == DWP_SNARE) {                              /* (v1.4b2) BODY TUNE WIRES LENGTH (0 0: the pad as it was) */
        uint32_t c;
        for (c = 0; c < 4u; c++) {
            int32_t x = dw_snr[c];
            if (c == 1u) x = (x ? x : 64) - 64;
            fmt_int(val, x);
            gauge_column(c, str_nth("BODY\0TUNE\0WIRES\0LENGTH", c), (c & 1u) || dw_snr[c] ? val : "OFF",
                         (c & 1u) || dw_snr[c] ? VAL(c) : T_DIM, (c == 1u ? x + 64 : x) * 1000 / 127);
        }
        return;
    }
    str_cpy(ln, DX_LANE_ABBR[dx_ui_lane & 7u], sizeof ln);
    if (sd && D->ta < DW_REF) { ln[2] = ' '; ln[3] = dw_side() ? 'B' : 'A'; ln[4] = 0; }   /* (BODY, NOISE: the patch edited) */
    hot_gauge_column(0, "PAD", ln, (int32_t)(dx_ui_lane & 7u) * 1000 / 7);
    if (D->ta >= DW_REF && (pn == DWP_WAVE || pn == DWP_BODY || pn == DWP_NOISE || pn == DWP_SHAPE || pn == DWP_MOVE)) {
        /* (v1.8.1) a REF pad: its VOICE, TUNE DECAY COLOR (64 as the radio's: 0), the tables' knobs none */
        static const uint8_t RC[5][3] = {{DXP_N + 1u, DXP_PITCH, DXP_COLOR}, {DXP_N, DXP_N, DXP_N}, {DXP_N, DXP_N, DXP_N},
                                         {DXP_PITCH, DXP_N, DXP_DECAY}, {DXP_N, DXP_COLOR, DXP_N}};
        uint32_t c;
        for (c = 1; c < 4u; c++) {
            uint32_t x = RC[pn - DWP_WAVE][c - 1u];
            if (x == DXP_N + 1u)
                hot_gauge_column(c, "VOICE", dw_tname(D->ta), (int32_t)(DW_NTU + D->ta - DW_REF) * 1000 / (int32_t)(DW_NTU + DW_NREF - 1u));
            else if (x < DXP_N) {
                fmt_int(val, (int32_t)v[x] - 64);
                hot_gauge_column(c, x == DXP_PITCH ? "TUNE" : x == DXP_DECAY ? "DECAY" : "COLOR", val, v[x] * 1000 / 127);
            } else
                gauge_column(c, "", "", T_DIM, 0);
        }
        return;
    }
    switch (pn) {
    case DWP_WAVE:
        hot_gauge_column(1, "TABLE A", wt_tname(D->ta), (int32_t)(D->ta < DW_NTU ? D->ta : DW_NTU - 1u) * 1000 / (DW_NTU - 1));
        fmt_int(val, D->pos); hot_gauge_column(2, "POS", val, D->pos * 1000 / 127);
        hot_gauge_column(3, "TABLE B", wt_tname(D->tb), (int32_t)(D->tb < DW_NTU ? D->tb : DW_NTU - 1u) * 1000 / (DW_NTU - 1));
        break;
    case DWP_SHAPE:
        hot_gauge_column(1, "STRUCT", str_nth(N_DWS, D->str % DWS_N), (int32_t)(D->str % DWS_N) * 250);
        fmt_int(val, D->bamt); gauge_column(2, "AMOUNT", D->bamt ? val : "OFF", D->bamt ? VAL(2u) : T_DIM, D->bamt * 1000 / 127);
        hot_gauge_column(3, "RATIO", str_nth(N_DWR, D->ratio % DW_NRAT), (int32_t)(D->ratio % DW_NRAT) * 1000 / (int32_t)(DW_NRAT - 1u));
        break;
    case DWP_MOVE:
        fmt_int(val, (int32_t)D->eamt - 64); hot_gauge_column(1, "ENV", val, D->eamt * 1000 / 127);
        fmt_int(val, D->edec); hot_gauge_column(2, "DECAY", val, D->edec * 1000 / 127);
        fmt_int(val, (int32_t)D->ldep - 64); hot_gauge_column(3, "LFO", D->lrate ? val : "OFF", D->ldep * 1000 / 127);
        break;
    case DWP_BODY:
        fmt_int(val, v[DXP_PITCH]); hot_gauge_column(1, "PITCH", val, v[DXP_PITCH] * 1000 / 127);
        fmt_int(val, v[DXP_PMOD]); hot_gauge_column(2, "SWEEP", val, v[DXP_PMOD] * 1000 / 127);
        fmt_int(val, v[DXP_DECAY]); hot_gauge_column(3, "DECAY", val, v[DXP_DECAY] * 1000 / 127);
        break;
    case DWP_NOISE:
        fmt_int(val, v[DXP_NOISE]); hot_gauge_column(1, "NOISE", val, v[DXP_NOISE] * 1000 / 127);
        fmt_int(val, v[DXP_COLOR]); hot_gauge_column(2, "CUTOFF", val, v[DXP_COLOR] * 1000 / 127);
        hot_gauge_column(3, "TYPE", str_nth(N_DWTY, dw_type_ix(L, D)), (int32_t)dw_type_ix(L, D) * 111);
        break;
    case DWP_SEND: {                                    /* (v1.2) the pad's SEND: BUS, AMOUNT, the kit's TONE */
        uint32_t sn = dx_snd[dx_ui_lane & 7u], b = DXS_BUS(sn);
        hot_gauge_column(1, "BUS", str_nth(N_DWB, b), (int32_t)b * 333);
        fmt_int(val, b ? DXS_AMT(sn) * 100 / 63 : 0);
        gauge_column(2, "AMOUNT", b ? val : "OFF", b ? VAL(2u) : T_DIM, b ? DXS_AMT(sn) * 1000 / 63 : 0);
        fmt_int(val, (int32_t)dw_ktone + 64); hot_gauge_column(3, "TONE", val, ((int32_t)dw_ktone + 64) * 1000 / 127);   /* (v1.2: the
                                                         * kit's TONE, dw_ktone, the project's 'D' 'B') */
        break;
    }
    default:                                            /* MIX */
        fmt_int(val, p[P_LN0 + (dx_ui_lane & 7u)]); hot_gauge_column(1, "LEVEL", val, p[P_LN0 + (dx_ui_lane & 7u)] * 1000 / 127);
        fmt_int(val, p[P_DXIMG]); hot_gauge_column(2, "STEREO", val, p[P_DXIMG] * 1000 / 127);
        fmt_int(val, (int32_t)DX_TONE_BP(dx_tone)); gauge_column(3, "METAL", DX_TONE_BP(dx_tone) ? val : "OFF", DX_TONE_BP(dx_tone) ? VAL(3u) : T_DIM, (int32_t)DX_TONE_BP(dx_tone) * 1000 / 15);
        break;
    }
}
/* the pad's frame playing (or at its POS), A (and B by the STRUCT when b): m[DW_N + 1] */
static void dw_frame_now(uint32_t ln, int16_t *m)
{
    const dw_lane_t *D = &dw_kit[ln];
    int32_t top = (int32_t)(DW_FR - 1u) * 256, lv = dw_live[ln];
    dw_frame(m, D->ta, (lv & 0x8000) ? (lv & 0x7FFF) : D->pos * top / 127);
}
/* (BYTE v1.1b6, the owner's mock-up drumw12.html G3X "ALAMBRE AZUL TERMICO") PLAY: the kit seen from the front in wire,
 * the whole page (ui.c dw_full): the KICK rings, SNARE and TOM wire drums, the HATs two discs (the open one lifts), RIM
 * and BELL flat discs on their stands, the CLAP two wire hands that close with a burst. At rest all blue; a hit heats
 * the piece on the thermal ramp (heat_col: by its glow, half and its velocity by its LEVEL, ~0.9 a 15 ms tick after),
 * inflates it (a spring with overshoot) and pushes each vertex of its outline its own way (an LCG's bytes; the same
 * spring: rubber). The hits: drum_kit's ages (eng_drum.c, read here: nothing added to the audio); the four knobs as
 * tags at its foot. The springs are their clock and a table (DW_SPR): a hit's state a few bytes, no vertex kept */
static uint8_t dw_e[8], dw_ag[8], dw_t[8], dw_sd[8], dw_tk;
static const int8_t DW_SPR[40] = {0, 49, 86, 103, 94, 63, 15, -37, -81, -105, -104, -77, -31, 24, 73, 106, 112, 91, 47, -9, -63,
                                  -103, -118, -104, -64, -8, 51, 99, 123, 116, 82, 26, -37, -91, -124, -127, -98, -45, 20, 81};
                                                        /* (.905^n sin(n / 2) / 0.9^n: times the glow, falling 0.9 a tick, the
                                                         * mock-up's springs, a 15 ms tick) */
static void dw_glow(void)                             /* (once a tick, the first band: the hits read, the glows fall) */
{
    const drum_lane_t *L = drum_kit[song.sel % NTRK];
    uint32_t k, i, e, n = (uint8_t)(anim_fr - dw_tk);
    dw_tk = (uint8_t)anim_fr;
    for (k = 0; n && k < 8u; k++, L++) {
        uint32_t h = (128u + L->x.sv) * (uint32_t)(TSEL->p[P_LN0 + k] + 128) >> 8;
        for (e = dw_e[k], i = n < 40u ? n : 40u; i--;) e = e * 230u >> 8;
        if (L->age < dw_ag[k]) {                         /* a hit: the springs kicked from rest, a new shape's seed */
            e = h > e ? h : e;
            dw_t[k] = (uint8_t)(anim_fr - 1u);
            dw_sd[k] = (uint8_t)((anim_fr * 8u + k) * 1664525u + 1013904223u >> 24);
        }
        dw_ag[k] = L->age; dw_e[k] = (uint8_t)e;
    }
}
/* pad k's spring now times m / 8, not under lo; 256 + it: its size (Q8) */
static int32_t dw_inf(uint32_t k, int32_t m, int32_t lo)
{
    uint32_t n = (uint8_t)(anim_fr - dw_t[k]);
    int32_t s = (n < 40u ? DW_SPR[n] * dw_e[k] >> 7 : 0) * m >> 3;
    return 256 + (s > lo ? s : lo);
}
/* an outline: an ellipse (R, ry: Q8 px) round (x, y), its 16 vertices' stretch (d: Q8, 256 as drawn) */
typedef struct { int32_t x, y, R, ry, d[16]; } dw_el_t;
/* the stretch of pad k, g / 256 the mock-up's 0.55 per unit of push: the LCG's bytes from the hit's seed, -0.4 .. 0.6
 * each, times the spring */
static void dw_def(uint32_t k, int32_t *d, int32_t g)
{
    uint32_t r = dw_sd[k] * 2654435761u, j;
    int32_t s = dw_inf(k, 7, -999) - 256;
    for (j = 0; j < 16u; j++) {
        r = r * 1664525u + 1013904223u;
        d[j] = 256 + ((((int32_t)(r >> 24) - 102) * s >> 6) * g >> 8);
        d[j] = d[j] < 24 ? 24 : d[j];
    }
}
/* (v1.8.1, the owner: RADIO's look, "bring it to DRUM-W") its colour: at rest its own on the heat ramp, as RADIO's TERRAIN
 * (KICK, BELL .. : DW_HUE; the KICK's rings inwards along it: m / 64), a hit lights it towards TEXT from lo by its glow */
static const uint8_t DW_HUE[8] = {0, 205, 150, 50, 80, 235, 115, 175};
static uint16_t dw_hot(uint32_t k, int32_t lo, int32_t m)
{
    uint16_t c = heat_col(DW_HUE[k] + (64 - m) * 2);
    return dw_e[k] > 10u ? ux_mix(c, T_TEXT, (lo + (int32_t)dw_e[k] * (256 - lo) / 255) * 70 >> 8) : c;
}
/* its point at angle a (65536 a turn), stretched as vertex j */
static void dw_pt(const dw_el_t *e, int32_t *p, uint32_t a, uint32_t j)
{
    p[0] = e->x + ((og_cos(a) * e->R >> 15) * e->d[j & 15u] >> 16);
    p[1] = e->y + ((og_sin(a) * e->ry >> 15) * e->d[j & 15u] >> 16);
}
/* m & 255 segments of it, th thick, from angle 0 over a turn (m bit 16: half a turn, its lower half), vertex j stretched
 * as j + (m >> 8 & 255) */
static void dw_ring(const dw_el_t *e, uint32_t m, uint16_t c, int32_t th)
{
    int32_t p[4], h = e->ry >> 6;
    uint32_t j, n = m & 255u;
    if (e->y + h < cv_by || e->y - h >= cv_by + (int32_t)cv_bh)
        return;                                          /* (none of it in this band: a stretch is under 4) */
    for (j = 0; j <= n; j++) {
        dw_pt(e, p + 2, (j << (m >> 16 ? 15 : 16)) / n, j + (m >> 8));
        if (j)
            cv_line_t(p[0], p[1], p[2], p[3], c, th);
        p[0] = p[2]; p[1] = p[3];
    }
}
/* the pieces (pad, x, y, radius, height: 0 a disc): HAT C, HAT O, BELL, RIM, TOM, SNARE; the stands (x, top) */
static const uint8_t DW_CY[30] = {3, 30, 38, 24, 0, 4, 30, 50, 24, 0, 7, 210, 28, 24, 0, 6, 196, 80, 16, 0, 5, 154, 50, 20, 16,
                                  1, 70, 80, 24, 14};
static const uint8_t DW_ST[6] = {30, 210, 196, 42, 32, 84};
/* a hand in wire (x2: the palm, four fingers, the thumb, as segments) */
static const int8_t DW_HAND[44] = {-8, 28, -20, -4, -20, -4, -20, -32, -20, -32, 8, -36, 8, -36, 12, 0, 12, 0, 4, 28, 4, 28,
                                   -8, 28, -18, -34, -20, -54, -10, -33, -11, -58, -2, -33, -2, -58, 6, -32, 8, -54, 10, -8,
                                   26, -24};
/* the pieces' names (pad, x: centred under it in AF_X, the capitals' top) */
static const char DW_NMS[] = "KICK\0SNARE\0CLAP\0HAT\0TOM\0RIM\0" "BELL";
#if UI_LEGIBLE                                          /* (v1.8.1: KICK higher, the knobs' tags bigger; v1.9.3: KICK in its rings) */
static const uint8_t DW_NM[21] = {0, 109, 121, 1, 53, 103, 2, 95, 49, 3, 20, 61, 5, 143, 73, 6, 187, 93, 7, 198, 43};
#else
static const uint8_t DW_NM[21] = {0, 109, 121, 1, 53, 103, 2, 95, 49, 3, 20, 61, 5, 143, 73, 6, 187, 93, 7, 198, 43};
#endif
/* (v1.9.3, the owner: the kit between the top line and the foot, rows 24 .. 173, centred, whole) the scene drawn at
 * dw_s / 256 its size round x 120 (172 rows into the panel's height) */
static int32_t dw_s;
static int32_t dw_x(int32_t x) { return 120 + ((x - 120) * dw_s >> 8); }
static int32_t dw_y(int32_t y) { return 1 + (y * dw_s >> 8); }
static void dw_play_panel(void)
{
    int32_t k, j, f, I, th;
    uint32_t a;
    dw_el_t e;
    uint16_t c;
    char v[8];
    dw_s = pz_k ? ((int32_t)graph_h() - 2) * 256 / 172 : 256;
    dw_s = dw_s > 256 ? 256 : dw_s;
    dw_glow();
    for (k = 0; k < 3; k++)                              /* the stands: the HATs', BELL's, RIM's */
        cv_line(dw_x(DW_ST[k]), dw_y(DW_ST[k + 3]), dw_x(DW_ST[k]), dw_y(168), UX_LIGHT() ? T_LINE : 0x110Fu);
    f = dw_e[0];
    I = dw_inf(0, 38, -100) * dw_s >> 8;
    e.x = dw_x(120); e.y = dw_y(124);
    for (k = 46; k > 8; k -= 10) {                       /* KICK: four rings round (120, 124) */
        e.R = e.ry = k * I;
        dw_def(0, e.d, 232 * k / 46);
        dw_ring(&e, 32u, dw_hot(0, 77, k * 64 / 46), k == 46 ? 2 + f / 85 : 1);
    }
    for (k = 0; k < 30; k += 5) {                        /* the drums and discs (mock-up cylX): the rim's lower half, the
                                                         * sides (the outer two whole), the head filled and outlined */
        uint32_t p = DW_CY[k];
        int32_t H, q[4];
        uint16_t fc;
        f = dw_e[p]; I = dw_inf(p, 42, -108) * dw_s >> 8; th = 1 + f / 102; c = dw_hot(p, 77, 64);
        e.x = dw_x(DW_CY[k + 1]); e.R = DW_CY[k + 3] * I; e.ry = e.R * 82 >> 8;
        H = DW_CY[k + 4] ? DW_CY[k + 4] * I >> 8 : 2;
        e.y = dw_y(DW_CY[k + 2]) + H - (p == 4u ? (dw_inf(4, 30, 0) - 256) * 10 >> 8 : 0);
        dw_def(p, e.d, 256);
        dw_ring(&e, 1u << 16 | 3u << 8 | 24u, c, th);   /* (24 segments, its lower half, from vertex 3) */
        for (j = 0; j <= 6; j++) {
            a = (uint32_t)j * 32768u / 6u;
            dw_pt(&e, q + 2, a, (uint32_t)j * 2u + 3u);
            e.y -= H;
            dw_pt(&e, q, a, (uint32_t)j * 2u);
            e.y += H;
            cv_line_t(q[0], q[1], q[2], q[3], j % 6 ? ux_mix(T_BG, c, 45) : c, th);
        }
        e.y -= H;
        q[0] = e.R; q[1] = e.ry;
        if (f > 10)                                      /* the head, hot: filled (its outline 3 px apart, inwards) */
            for (fc = ux_mix(T_BG, dw_hot(p, 51, 64), 35 + f / 5); e.R > 0; e.R -= 768, e.ry = e.R * 82 >> 8)
                dw_ring(&e, 24u, fc, 1);
        e.R = q[0]; e.ry = q[1];
        dw_ring(&e, 24u, c, th);
    }
    {                                                    /* CLAP (mock-up clap): the hands close on the hit, a burst */
        int32_t cl = dw_e[2] * 358 >> 8, g, i, tw, co, si, cx = dw_x(108);
        f = dw_e[2]; I = dw_inf(2, 36, 0) * dw_s >> 8; th = 1 + f / 102; c = dw_hot(2, 77, 64);
        cl = cl > 256 ? 256 : cl;
        g = (16 * (256 - cl) + 512) >> 7;                /* the gap, x2 */
        tw = cl * 90 / 256 - 90;                         /* the turn: -0.35 rad open .. 0 closed (Q8, as a shear) */
        for (k = -1; k < 2; k += 2)                      /* (the right hand mirrored) */
            for (j = 0; j < 44; j += 4) {
                int32_t p[4];
                for (i = 0; i < 4; i += 2) {
                    int32_t x = DW_HAND[j + i], y = DW_HAND[j + i + 1];
                    p[i] = cx + (k * (g - x + (y * tw >> 8)) * I >> 9);
                    p[i + 1] = dw_y(30) + ((y + (x * tw >> 8)) * I >> 9);
                }
                cv_line_t(p[0], p[1], p[2], p[3], c, th);
            }
        if (f > 64) {                                    /* the burst: ten rays from (0, -10), pushed by the springs */
            dw_def(2, e.d, 465);
            tw = dw_y(30) - 10 * I / 256;
            for (j = 0; j < 10; j++) {
                int32_t dd = e.d[j] - 256, r = (14 + 30 * f * (256 + dd) / 65280) * dw_s >> 8, r0 = 14 * dw_s >> 8;
                a = (uint32_t)(j * 6554 + dd * 20);
                co = og_cos(a) * I >> 8; si = og_sin(a) * I >> 8;
                cv_line_t(cx + (co * r0 >> 15), tw + (si * r0 >> 15), cx + (co * r >> 15), tw + (si * r >> 15),
                          dw_hot(2, 154, 64), 1);
            }
        }
    }
    for (k = 0; k < 21; k += 3) {                        /* the names, lit while they sound */
        uint32_t p = DW_NM[k], on = dw_e[p] > 76u;
        cv_text_on(dw_x(DW_NM[k + 1]), dw_y(DW_NM[k + 2]) - AF_X_CAP_Y, &AF_X, str_nth(DW_NMS, (uint32_t)k / 3u),
                   on ? T_TEXT : heat_col(DW_HUE[p]), T_BG);
    }
    if (pz_k)                                            /* (v1.9.4: the knobs the knob display's strip, ui_poster.c
                                                         * pz_knobs: no plates of their own) */
        return;
#if UI_LEGIBLE                                           /* (v1.8.1, the owner: "everything as big as possible") the
                                                         * knobs' tags in B, their values in M */
    cv_rect(0, 171, 240, 30, T_BG);                      /* (the pieces swollen: under the knobs, cut) */
    for (k = 0; k < 4; k++) {                            /* the knobs: FEEDBK MORPH DECAY STRIKE */
        int32_t x = 4 + k * 59, hot = ui.hot_t && ui.hot_col == (uint32_t)k;
        uint16_t bg = hot ? HUD_YE : T_THEME;
        const char *lp = DW_LP(k);
        cv_rect(x, 172, text_w(&AF_B, lp) + 4, 14, bg);
        cv_text_on(x + 2, 174 - AF_B_CAP_Y, &AF_B, lp, hot ? 0x0000u : T_INK, bg);
        fmt_int(v, TSEL->p[DW_PL[k]]);
        cv_text_on(x + 2, 189 - AF_M_CAP_Y, &AF_M, v, T_TEXT, T_BG);
    }
#else
    cv_rect(0, 176, 240, 25, T_BG);                      /* (the pieces swollen: under the knobs, cut) */
    for (k = 0; k < 4; k++) {                            /* the knobs: FEEDBK MORPH DECAY STRIKE */
        int32_t x = 4 + k * 59, hot = ui.hot_t && ui.hot_col == (uint32_t)k;
        hud_tag(x, 176, DW_LP(k), hot ? 0x0000u : T_TEXT, hot ? TRK_COL[song.sel % 6u] : HUD_BL);
        fmt_int(v, TSEL->p[DW_PL[k]]);
        cv_text_on(x + 2, 190 - AF_S_CAP_Y, &AF_S, v, T_TEXT, T_BG);
    }
#endif
}
/* SHAPE: one turn of A and B joined by the STRUCT, as the voice joins them (B at its RATIO) */
static void dw_shape_box(const dw_lane_t *D, int32_t x, int32_t y, int32_t h)
{
    int16_t ma[DW_N + 1u], mb[DW_N + 1u];
    int32_t top = (int32_t)(DW_FR - 1u) * 256, g = D->bamt * 258, i, px = 0, py = 0;
    uint32_t rq = DW_RAT[D->ratio % DW_NRAT];
    dw_frame_now((uint32_t)(D - dw_kit), ma);
    dw_frame(mb, D->tb, D->bpos * top / 127);
    cv_rect(x, y, 74, h, T_SURF);
    for (i = 0; i <= 70; i++) {
        uint32_t ph = (uint32_t)i * (0xFFFFFFFFu / 70u), p2 = (uint32_t)(((uint64_t)ph * rq) >> 12);
        int32_t a = DW_RD(ma, ph), b = DW_RD(mb, p2), o, bg = mulq15(b, g), z;
        switch (D->str) {
        case DWS_FM: o = DW_RD(ma, ph + ((uint32_t)bg << 17)); break;
        case DWS_RING: o = a + mulq15(clamp(mulq15(a, b) * 2, -32767, 32767) - a, g); break;
        case DWS_SYNC: o = a + mulq15(DW_RD(mb, (uint32_t)(((uint64_t)ph * rq) >> 12) & 0xFFFFFFFFu) - a, g); break;
        case DWS_FOLD: z = clamp(a + bg * 2, -5 * 16384, 5 * 16384);
            z = z > 16384 ? 32768 - z : z < -16384 ? -32768 - z : z; z = z > 16384 ? 32768 - z : z < -16384 ? -32768 - z : z; o = z * 2; break;
        default: o = a + bg; break;
        }
        o = clamp(o, -32767, 32767);
        { int32_t nx = x + 2 + i, ny = y + h / 2 - o * (h / 2 - 4) / 32768; if (i) cv_line_t(px, py, nx, ny, heat_col(140 + D->bamt), 2); px = nx; py = ny; }
    }
}
/* (v1.9.3, the owner: each page's picture as large as rows 24 .. 173 hold) a row of the panels drawn for 106 rows, in
 * the panel's height (never smaller) */
static int32_t dw_sy;
static int32_t dw_ry(int32_t y) { return y * dw_sy >> 8; }
/* BODY: the hit's pitch over 400 ms (its SWEEP falling to PITCH) hot, its level under it */
static void dw_body_panel(const dx_lane_t *L, const uint8_t *v)
{
    int32_t i, px = 0, py = 0, qx = 0, qy = 0;
    uint32_t ta = dx_tau(v[DXP_DECAY]), tp = clamp((int32_t)(ta / ((dx_ui_lane & 7u) ? 8u : 6u)), 1000, (dx_ui_lane & 7u) ? 25000 : 40000);
    (void)L;
    cv_text(6, 4 - AF_S_CAP_Y, &AF_S, DW_PAD(dx_ui_lane & 7u), heat_col(220));
    cv_text(150, 4 - AF_S_CAP_Y, &AF_S, "PITCH  LEVEL", T_DIM);
    cv_rect(6, dw_ry(16), 228, dw_ry(100) - dw_ry(16), T_SURF);
    for (i = 0; i <= 226; i++) {
        uint32_t us = (uint32_t)i * 400000u / 226u;
        int32_t ep = (int32_t)(dx_pow2((uint32_t)clamp(4096 * 16 - (int32_t)((uint64_t)us * 4096u * 1443u / 1000u / (tp | 1u)), 0, 4096 * 16)) >> 16);   /* e^(-t/tp), Q16 */
        int32_t ea = (int32_t)(dx_pow2((uint32_t)clamp(4096 * 16 - (int32_t)((uint64_t)us * 4096u * 1443u / 1000u / (ta | 1u)), 0, 4096 * 16)) >> 16);
        int32_t semi = v[DXP_PITCH] * 12 / 16 + ((v[DXP_PMOD] * 6 * ep) >> 16) / 16;   /* (semitones above the bottom) */
        int32_t ny = dw_ry(96 - clamp(semi, 0, 120) * 76 / 120), ly = dw_ry(96 - (ea * 70 >> 16));
        if (i) { cv_line_t(px, py, 7 + i, ny, heat_col(120 + (ep >> 9)), 2); cv_line(qx, qy, 7 + i, ly, ux_mix(T_SURF, T_DIM, 70)); }
        px = 7 + i; py = ny; qx = 7 + i; qy = ly;
    }
}
/* NOISE: the filter's shape at its CUTOFF over the band (LP, BP, HP), the colour's tilt under it */
static void dw_noise_panel(const dx_lane_t *L, const dw_lane_t *D, const uint8_t *v)
{
    int32_t i, px = 0, py = 0, f = (L->mode >> 2) & 3u, c = v[DXP_COLOR] * 226 / 127;
    static const int8_t TILT[5] = {0, -10, -20, 12, 0};
    cv_text(6, 4 - AF_S_CAP_Y, &AF_S, str_nth(N_DWN, D->noise % 5u), heat_col(220));
    cv_rect(6, dw_ry(16), 228, dw_ry(100) - dw_ry(16), T_SURF);
    for (i = 0; i <= 226; i++) {
        int32_t d = (i - c) * 3, r = f == DXF_LP ? (d < 0 ? 0 : d) : f == DXF_HP ? (d > 0 ? 0 : -d) : (d < 0 ? -d : d) * (D->noise == DWN_RESON ? 1 : 2) / 2;
        int32_t ny = 30 + clamp(r, 0, 60) + TILT[D->noise % 5u] * (i - 113) / 226 - (D->noise == DWN_RESON && i > c - 6 && i < c + 6 ? 14 : 0);
        ny = clamp(ny, 18, 98);
        ny = dw_ry(ny);
        if (i) cv_line_t(px, py, 7 + i, ny, heat_col(230 - clamp(r, 0, 60) * 2), 2);
        px = 7 + i; py = ny;
    }
    cv_line(7 + c, dw_ry(18), 7 + c, dw_ry(98), heat_col(200));
}
/* COLOR: the kit's FOLD and GAIN (into the bus's knee) as the curve a hit goes through (in -> out) */
static void dw_color_panel(void)
{
    int32_t i, px = 0, py = 0, fold = TSEL->p[P_E6], drv = TSEL->p[P_E7];
    int32_t y0 = dw_ry(14), yh = dw_ry(102) - y0, ym = y0 + yh / 2, w = dw_sy > 256 ? 108 : 56;   /* (v1.9.3: as
                                                         * large as the panel's rows, centred) */
    cv_text(6, 4 - AF_S_CAP_Y, &AF_S, "FOLD > GAIN", heat_col(220));
    cv_rect(120 - w - 2, y0, 2 * w + 4, yh, T_SURF);
    cv_line(120 - w - 2, ym, 120 + w + 2, ym, ux_mix(T_SURF, T_DIM, 60));
    for (i = 0; i <= 2 * w; i++) {
        int32_t x = (i - w) * 32760 / w, g = 16 + ((fold * fold * 5) >> 10), z = clamp((x * g) >> 4, -5 * 16384, 5 * 16384), a;
        for (a = 0; a < 3; a++) z = z > 16384 ? 32768 - z : z < -16384 ? -32768 - z : z;
        if (drv) z = softclip(z * (128 + drv * 3) >> 7);   /* (x1 .. x4 into the knee) */
        { int32_t nx = 120 - w + i, ny = clamp(ym - z * (yh / 2 - 4) / (dw_sy > 256 ? 16384 : 32768), y0 + 2, y0 + yh - 2); if (i) cv_line_t(px, py, nx, ny, heat_col(100 + fold + drv / 2), 2); px = nx; py = ny; }
    }
}
/* MIX: the eight levels hot as they are, the pad edited framed, the STEREO's spread under them */
static void dw_mix_panel(uint32_t snd)                  /* (v1.2: snd, SEND's: each pad's amount, by its bus) */
{
    uint32_t k;
    int32_t bt = 6, bb = (int32_t)graph_h() - 22;         /* (v1.9.3: the bars from the panel's top to over their names, B) */
    bb = bb < 94 ? 94 : bb;
    for (k = 0; k < 8u; k++) {
        uint32_t sn = dx_snd[k], b = DXS_BUS(sn);
        int32_t x = 6 + (int32_t)k * 29, lv = snd ? (b ? DXS_AMT(sn) * 2 : 0) : TSEL->p[P_LN0 + k], h = lv * (bb - bt - 4) / 127, on = (dw_live[k] & 0x8000) != 0;
        cv_rect(x, bt, 24, bb - bt, T_SURF);
        cv_rect(x + 2, bb - 2 - h, 20, h, snd ? (b == 3u ? heat_col(on ? 250 : 200) : b == 2u ? ux_mix(T_SURF, T_THEME, on ? 100 : 75) : heat_col(on ? 160 : 110)) : heat_col(on ? 245 : 60 + lv));
        if (snd && b) cv_text(x + 8, bt + 4 - AF_S_CAP_Y, &AF_S, str_nth("C\0D\0R", b - 1u), T_TEXT);
        if (k == (dx_ui_lane & 7u)) cv_frame(x, bt, 24, bb - bt, heat_col(220));
        cv_text(x + 12 - (int32_t)text_w(&AF_B, DX_LANE_ABBR[k]) / 2, bb + 6 - AF_B_CAP_Y, &AF_B, DX_LANE_ABBR[k], k == (dx_ui_lane & 7u) ? T_TEXT : T_DIM);
    }
}
static void dw_panel2(uint32_t pn)
{
    const dx_lane_t *L = &dx_kit[dx_ui_lane & 7u];
    const dw_lane_t *D = &dw_kit[dx_ui_lane & 7u];
    const uint8_t *v = dw_side() ? L->b : L->a;
    if (D->ta >= DW_REF && pn >= DWP_WAVE && pn <= DWP_NOISE) pn = DWP_WAVE;   /* (v1.8.1) a REF pad: the radio's voice */
    dw_sy = (int32_t)graph_h() * 256 / 110;
    dw_sy = dw_sy < 256 ? 256 : dw_sy;
    switch (pn) {
    case DWP_PLAY: dw_play_panel(); break;
    case DWP_BODY: dw_body_panel(L, v); break;
    case DWP_NOISE: dw_noise_panel(L, D, v); break;
    case DWP_COLOR: dw_color_panel(); break;
    case DWP_MIX: case DWP_SEND: case DWP_KICK: case DWP_CURVE: dw_mix_panel(pn == DWP_SEND); break;
    case DWP_SNARE: {                                   /* (v1.4b2) the snare's head: its body's ring, its wires' fizz */
        uint32_t k, w = dw_snr[2], b = dw_snr[0], on = (dw_live[1] & 0x8000) != 0;
        cv_rect(6, dw_ry(12), 228, dw_ry(94) - dw_ry(12), T_SURF);
        for (k = 0; k < 16u; k++) {
            int32_t hb = dw_ry((int32_t)(b * (16u - k) * (16u - k) / 410u)), hw = dw_ry((int32_t)(w * (16u - k / 2u) / 26u));
            cv_rect(10 + (int32_t)k * 7, dw_ry(92) - hb, 5, hb, heat_col(on ? 240 : 150));
            cv_rect(122 + (int32_t)k * 7, dw_ry(92) - hw, 5, hw, ux_mix(T_SURF, T_THEME, on ? 100 : 70));
        }
        break;
    }
    default:
        dw_panel();                                     /* WAVE SHAPE MOVE: the table in depth */
        if (pn == DWP_SHAPE) {
            int32_t H = (int32_t)graph_h(), bh = 64 + clamp(H - 122, 0, 40);
            cv_rect(160, 14, 76, bh + 20, T_BG); cv_text(160, 22 - AF_S_CAP_Y, &AF_S, str_nth(N_DWS, D->str % DWS_N), heat_col(220)); dw_shape_box(D, 160, 32, bh);
        }
        break;
    }
}
