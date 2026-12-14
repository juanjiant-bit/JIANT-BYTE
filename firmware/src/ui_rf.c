/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Juan Ignacio Antonucci (Juan Jiant) */
/* (v1.9.4, Juan's pick of the mock-ups: CONSTELACION, take 6 "REFORMA") DRUM-W's PLAY: the kit seen from the front,
 * each pad a cloud of points in its shape (the crash top left, the ride top right, the hi-hat left, two toms over the
 * kick, the snare front left, the floor tom right, the kick in the middle; a drum a turning sphere, a cymbal a lens),
 * all of them joined by links (each a hue gradient from piece to piece), the hue wheel once round the kit. A hit
 * reforms its pad's cloud into what sounds: a drum its waveform, left to right with the rainbow along it (the pad's own
 * table frame now, its PITCH the cycles, its PMOD the pitch's drop, its DECAY the envelope, its NOISE the noise), a hat
 * or cymbal the hit's velocity in hex (7F, 4C ..); then the shape lets go, falls and its points spring back to their
 * cloud. Packets run along its links, a burnt pixel scar marks where it landed and fades; the clouds pulse with the beat.
 * The picture only (the title and the knobs are the knob display's). Stateless per point: each point is where its
 * pad's last hit and the clock put it (a few bytes a pad, the old kit's: dw_e dw_ag dw_t dw_sd dw_tk dw_s); the hits
 * drum_kit's ages and velocities (eng_drum.c, read here once a tick: nothing added to the audio) */
static uint8_t dw_e[8], dw_ag[8], dw_t[8], dw_sd[8], dw_tk;   /* ticks since the hit (255: idle), the age last read, its
                                                         * velocity (0: never hit), its seed (bit 7: its age still); the
                                                         * beat's pulse */
static int32_t dw_s;                                    /* the tick last read */
/* once a tick (the first band): the hits read, the clocks moved, the pulse latched (the bands of a frame alike) */
static inline __attribute__((always_inline)) void dw_glow(void)
{
    const drum_lane_t *L = drum_kit[song.sel % NTRK];
    uint32_t k, n = anim_fr - (uint32_t)dw_s, e, bl;
    if (!n)
        return;
    dw_s = (int32_t)anim_fr;
    for (k = 0; k < 8u; k++, L++) {
        e = dw_e[k] + (n < 255u ? n : 255u);
        if (n < 9u && (L->age < dw_ag[k] || (dw_sd[k] >> 7 && L->age != dw_ag[k]))) {   /* a hit (its age from 0 again,
                                                         * or a still one moving: its voice had ended; after a while
                                                         * away only looked at): its clock from 0, its velocity, a scar */
            e = 0;
            dw_t[k] = (uint8_t)(L->x.sv ? L->x.sv : 127u);
            dw_sd[k] = (uint8_t)((anim_fr * 8u + k) * 1664525u + 1013904223u >> 25);
        }
        dw_sd[k] = (uint8_t)((dw_sd[k] & 127u) | (L->age == dw_ag[k]) << 7);   /* (bit 7: its age still) */
        dw_ag[k] = L->age;
        dw_e[k] = (uint8_t)(e < 255u ? e : 255u);
    }
    bl = 2646000u / (uint32_t)song.g[G_BPM];            /* (the beat in samples, a block's 64; BPM 40 .. 240, as fx.c
                                                         * beat_real divides) */
    e = song.playing ? song.tick * 64u % bl * 16u / 2750u : 999u;   /* (since the beat, 1/16 of 62 ms) */
    dw_tk = (uint8_t)(e < 128u ? (255u >> (e >> 4)) * (32u - (e & 15u)) >> 5 : 0u);   /* (e^(-t / 90 ms)) */
}
/* the pads (BD SD CP CH OH TM RS CB): x, y, rx, ry (a cymbal ry < rx / 2: a lens), its points, its shape's hold (ticks),
 * its wave's width (0: the hex number) and height */
static const uint8_t RF_KIT[64] = {126, 107, 38, 35, 140, 28, 124, 28,   66, 94, 21, 20, 70, 20, 62, 20,
                                   150, 38, 15, 14, 45, 15, 46, 15,     30, 55, 17, 4, 45, 8, 0, 0,
                                   60, 10, 26, 6, 70, 33, 0, 0,         104, 40, 16, 15, 45, 15, 46, 15,
                                   194, 96, 21, 20, 70, 17, 60, 20,     196, 16, 28, 6, 70, 20, 0, 0};
static const uint8_t RF_HUE[8] = {160, 192, 64, 224, 0, 32, 128, 96};   /* (clockwise from the crash: OH TM CP CB RS BD SD CH) */
static const uint8_t RF_LNK[12] = {0x43, 0x45, 0x52, 0x27, 0x76, 0x31, 0x10, 0x06, 0x50, 0x20, 0x15, 0x47};   /* the links */
static const uint8_t RF_FLY[12] = {10, 34, 65, 97, 128, 156, 180, 200, 216, 229, 240, 248};   /* to the shape (k 420, c 34) */
static const int8_t RF_S[48] = {127, 125, 120, 113, 103, 92, 81, 69, 57, 45, 35, 24, 15, 7, 0, -5, -10, -14, -16, -18, -19,
                                -19, -19, -18, -17, -16, -14, -12, -10, -9, -7, -5, -4, -2, -1, 0, 1, 2, 2, 2, 3, 3, 3, 3, 3,
                                3, 2, 2};               /* back home from the shape, 2 ticks a step (k 34, c 6); its slope a push's way
                                                         * (the fall, a packet's nudge: rf_push) */
static const uint16_t RF_HEX[16] = {0x7B6F, 0x2C97, 0x73E7, 0x73CF, 0x5BC9, 0x79CF, 0x79EF, 0x7249, 0x7BEF, 0x7BCF, 0x7BED,
                                    0x6BAE, 0x7927, 0x6B6E, 0x79E7, 0x79E4};   /* 0 .. F, 3 x 5, the top row's bits high */
static const uint16_t RF_PRI[7] = {0xFA08, 0xFFE8, 0x47E8, 0x47FF, 0x421F, 0xFA1F, 0xFA08};   /* the hue wheel's sixths, a
                                                         * little white (the blues seen) */
static uint16_t rf_col(uint32_t h, int32_t v)           /* the hue wheel (256 a turn) at v / 256 of its brightness over the
                                                         * background (on WHITE: over the ink, read there) */
{
    uint32_t s = (h & 255u) * 6u;
    uint16_t c = ux_mix(RF_PRI[s >> 8], RF_PRI[(s >> 8) + 1u], (int32_t)(s & 255u) * 100 >> 8);
    return v > 255 ? c : ux_mix(UX_LIGHT() ? T_TEXT : T_BG, c, (v < 0 ? 0 : v) * 100 >> 8);   /* (on WHITE: from the ink) */
}
static uint32_t rf_el(uint32_t k) { return dw_t[k] ? dw_e[k] : 255u; }   /* ticks since pad k's hit (255: none) */
static int32_t rf_env(uint32_t k)                       /* its glow, Q8 (its velocity, gone over 0.6 s) */
{
    uint32_t el = rf_el(k);
    return el < 40u ? (int32_t)((40u - el) * dw_t[k] / 20u) : 0;
}
static int32_t rf_push(uint32_t t)                      /* a push's way (0 .. 127 .. 0, then back a little) */
{
    t >>= 1;
    return t && t < 47u ? (RF_S[t - 1u] - RF_S[t + 1u]) * 21 >> 2 : 0;
}
static __attribute__((noinline)) int32_t rf_sin(uint32_t a) { return og_sin(a); }   /* (65536 a turn) */
static __attribute__((noinline)) void rf_draw(void)
{
    int16_t m[DW_N + 1u];
    uint8_t cl[30];
    int32_t k, j, i, s, nud;
    for (i = 0; i < 12; i++) {                          /* the links, a hue gradient; a hit's packets along them */
        uint32_t la = RF_LNK[i] >> 4, lb = RF_LNK[i] & 15u;
        const uint8_t *A = RF_KIT + la * 8u, *B = RF_KIT + lb * 8u;
        int32_t ha = RF_HUE[la], d = ((RF_HUE[lb] - ha + 128) & 255) - 128, a = rf_env(la), e = rf_env(lb);
        a = 41 + dw_tk * 15 / 255 + (a > e ? a : e) * 115 / 256;
        for (j = 0; j < 10; j++)
            cv_line(A[0] + (B[0] - A[0]) * j / 10, A[1] + (B[1] - A[1]) * j / 10, A[0] + (B[0] - A[0]) * (j + 1) / 10,
                    A[1] + (B[1] - A[1]) * (j + 1) / 10, rf_col((uint32_t)(ha + d * (2 * j + 1) / 20), a));
        for (j = 0; j < 4; j++) {                       /* (from the end hit: its head, bright, then its trail) */
            const uint8_t *P = j & 1 ? B : A, *Q = j & 1 ? A : B;
            uint32_t el = rf_el(j & 1 ? lb : la), q = (uint32_t)j >> 1;
            s = (int32_t)(el * 256u / 20u) - (int32_t)q * 30;
            s = s < 0 ? 0 : s;
            e = (int32_t)(ha + d * (j & 1 ? 256 - s : s) / 256);
            if (el < 20u)
                cv_rect(P[0] + (Q[0] - P[0]) * s / 256 - !q, P[1] + (Q[1] - P[1]) * s / 256 - !q, 3 - 2 * (int32_t)q,
                        3 - 2 * (int32_t)q, rf_col((uint32_t)e, q ? 150 : 256));
        }
    }
    for (k = 0; k < 8; k++) {                           /* the clouds */
        const uint8_t *G = RF_KIT + k * 8;
        uint32_t el = rf_el((uint32_t)k), n = G[4], hx = !G[6], nl = 0, a;
        int32_t rx, ry, w = G[6], cx = G[0] - w / 2, cyc = 0, sw = 0, kd = 0, nz = 0, sh = 0, e, q, q2;
        nud = 0;
        for (i = 0; i < 12; i++)                        /* (a packet arrived: pushed out) */
            if ((RF_LNK[i] >> 4) == (uint32_t)k || (RF_LNK[i] & 15u) == (uint32_t)k) {
                uint32_t o = (RF_LNK[i] >> 4 ^ RF_LNK[i] ^ (uint32_t)k) & 15u, eo = rf_el(o);
                if (eo >= 20u && eo < 255u)
                    nud += rf_push(eo - 20u) * dw_t[o] / 127;
            }
        s = 256 + dw_tk * 10 / 255 + nud * 36 / 127;
        rx = G[2] * s; ry = G[3] * s;
        if (G[3] * 2 < G[2])
            ry = ry * 282 >> 8;
        if (el < 160u) {                                /* the shape it takes */
            const dx_lane_t *X = &dx_kit[k];
            sh = 1;
            if (hx) {                                   /* the velocity in hex: its lit cells, left to right */
                uint32_t hv = (uint32_t)RF_HEX[dw_t[k] >> 4] << 16 | RF_HEX[dw_t[k] & 15u], c, r;
                for (c = 0; c < 7u; c++)
                    for (r = 0; r < 5u; r++)
                        if (c != 3u && (hv >> (16u * (c < 3u) + 14u - r * 3u - c % 4u) & 1u))
                            cl[nl++] = (uint8_t)(c << 4 | r);
                cx = G[0] - 10;
            } else {                                    /* the pad's waveform: its frame now, its PITCH PMOD DECAY NOISE */
                dw_frame_now((uint32_t)k, m);
                cyc = 512 + X->a[DXP_PITCH] * 1280 / 127;
                sw = X->a[DXP_PMOD] * 230 / 127;
                kd = 256 + (127 - X->a[DXP_DECAY]) * 1024 / 127;
                nz = X->a[DXP_NOISE] * 3 / 4;
            }
            w = hx ? 21 : w;
            cx = cx < 4 ? 4 : cx > 236 - w ? 236 - w : cx;
        }
        a = anim_fr * 245u + (uint32_t)G[0] * 10431u;
        e = G[3] * 11 / 8 + 3;                          /* (its rows: none in this band, none drawn) */
        e = sh && G[7] + 4 > e ? G[7] + 4 : sh && e < 12 ? 12 : e;
        if (G[1] + e + 15 * sh < cv_by || G[1] - e >= cv_by + (int32_t)cv_bh)
            continue;
        q = 65536 / (int32_t)n; q2 = 32767 * 256 / (int32_t)(n - 1u);
        for (j = 0; j < (int32_t)n; j++) {
            int32_t yu = 32768 - ((2 * j + 1) * q >> 1), r, ca, sa, px, py, dp, b = 0, f = 0,
                    rk = j * q >> 8, v;
            uint32_t th = (uint32_t)j * 25033u + a, hsh = ((uint32_t)j * 2654435761u ^ (uint32_t)k) * 2246822519u;
            r = (int32_t)(isqrt32((1u << 30) - (uint32_t)(yu * yu)) >> 7);   /* (the sphere's radius there, Q8) */
            ca = rf_sin(th + 0x4000u) * r >> 8; sa = rf_sin(th) * r >> 8;
            px = G[0] * 256 + (ca * rx >> 15);
            if (G[3] * 2 < G[2]) { py = G[1] * 256 + (sa * ry >> 15); dp = yu; }
            else { py = G[1] * 256 + (yu * ry >> 15); dp = sa; }
            v = 150 + ((dp + 32768) * 106 >> 16);
            if (sh) {
                int32_t d = rk * (hx ? 2 : 7) >> 8, t = (int32_t)el - d, tx, ty;
                if (t > (int32_t)G[5]) {                /* let go: back home, falling first */
                    t -= G[5];
                    b = t < 96 ? RF_S[t >> 1] * 2 : 0;
                    f = rf_push((uint32_t)t);
                } else if (t > 0)
                    b = t <= 12 ? RF_FLY[t - 1] : 256;
                if (b) {
                    if (hx) {
                        uint32_t c = cl[(uint32_t)j * nl / n], o = (uint32_t)j * 7u % 9u;
                        tx = (cx + (int32_t)(c >> 4) * 3 + (int32_t)(o % 3u)) * 256;
                        ty = (G[1] - 7 + (int32_t)(c & 15u) * 3 + (int32_t)(o / 3u)) * 256;
                    } else {
                        int32_t u = j * q2 >> 8, qq = u - (sw * (u * u >> 15) >> 9), e, sm;
                        uint32_t ph = (uint32_t)(cyc * qq >> 7) << 16;
                        sm = DW_RD(m, ph);
                        sm = (sm * (127 - nz) + ((int32_t)(hsh >> 16) - 32768) * nz) / 127;
                        e = kd * u >> 15;
                        e = e * 369 >> 8;
                        e = e >> 8 > 8 ? 0 : (256 >> (e >> 8)) * (512 - (e & 255)) >> 9;
                        tx = cx * 256 + (u * w >> 7);
                        ty = G[1] * 256 - ((G[7] * sm >> 7) * e >> 8);
                    }
                    px += (tx - px) * b >> 8;
                    py += (ty - py) * b >> 8;
                }
                px += ((int32_t)(hsh >> 8 & 7u) - 4) * f * 2;
                py += (7 + (int32_t)(hsh & 7u)) * f * 2;
            }
            b = b < 0 ? 0 : b;
            v = v > b ? v : b;
            px >>= 8; py >>= 8;
            py = py < 3 ? 3 : py > 150 ? 150 : py;
            cv_rect(px, py, 1 + (b > 128), 1 + (b > 128), rf_col(RF_HUE[k] + (uint32_t)(b * rk * 235 >> 16), v));
        }
    }
    for (k = 0; k < 8; k++) {                           /* the scars, fading; the names, lit by the hits */
        const uint8_t *G = RF_KIT + k * 8;
        int32_t e = rf_env((uint32_t)k), el = (int32_t)rf_el((uint32_t)k), x = G[0] + (((dw_sd[k] & 15) - 8) * G[2] >> 4),
                y = G[1] + (((dw_sd[k] >> 3 & 14) - 7) * G[3] >> 4) - 1;
        const char *nm = DX_LANE_ABBR[k];
        for (i = 0; i < 3 && el < 255; i++)
            cv_rect(x + i, y, 1, 3, ux_mix(T_BG, el < 8 ? T_TEXT : (uint16_t)(0xF800u >> (i * 5 + (i > 1))), (255 - el) * 100 / 255));
        cv_text_on(G[0] - text_w(&AF_X, nm) / 2, G[1] + G[3] + 3 - AF_X_CAP_Y, &AF_X, nm,
                   rf_col(RF_HUE[k], 115 + e * 140 / 256), T_BG);
    }
}
static void dw_play_panel(void)
{
    int32_t k;
    char v[8];
    dw_glow();
    rf_draw();
    if (pz_k)                                           /* (the knobs the knob display's strip, ui_poster.c pz_knobs) */
        return;
    cv_rect(0, 171, 240, 30, T_BG);                     /* (MENU > LARGE: the knobs at its foot, their names in B, THEME,
                                                         * the one turned yellow, their values in M) */
    for (k = 0; k < 4; k++) {
        fmt_int(v, TSEL->p[DW_PL[k]]);
        cv_text_on(6 + k * 59, 174 - AF_B_CAP_Y, &AF_B, DW_LP(k), ui.hot_t && ui.hot_col == (uint32_t)k ? HUD_YE : T_THEME, T_BG);
        cv_text_on(6 + k * 59, 189 - AF_M_CAP_Y, &AF_M, v, T_TEXT, T_BG);
    }
}
