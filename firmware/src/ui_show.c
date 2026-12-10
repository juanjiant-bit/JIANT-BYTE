/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Juan Ignacio Antonucci (Juan Jiant) */
/* (v1.7.0 "more show", the owner's mock-ups W/uishow) the panel's seven pictures, all drawn by the UI loop from what the
 * screen already reads (the scope's ring, the voices' and the kit's ages, the radio's state): nothing in the audio path.
 *   COLLIDER  HOME > SCOPE on a DRUM part: each hit an event, tracks out of the vertex, calorimeter blocks, the detector
 *   ORBIT     ARP: the pattern's notes as planets on trails round the root, the sun; LFO: its satellite, the sun inside
 *   TERRAIN   MATH's panel, ALIEN's RADIO: 16 bands x 12 looks of the scope's ring as a wire mesh, rainbow by height
 *   PHOSPHOR  the scopes (HOME > SCOPE, the pages without a picture): the trace with its last five, on a green grid
 *   GLITCH    ALIEN: the dial turned, ~0.5 s of a character mosaic and colour bands, TUNING and the station
 *   VOXEL     ALIEN's CHOP: the selected capture as a chroma-split dot cloud
 *   TUNNEL    SEQ's roll: a vector tunnel behind the notes, stepping with the playhead
 * The load: under ui.c's ui_hold the details thin (sh_lod 1: fewer trails, rows, glyphs; 2 or ANIM OFF: still, the
 * least); the panel's own pace (draw_graph) slows them too. State: sh (~400 B), one buffer shared by the pictures that
 * keep a history (PHOSPHOR's traces, TERRAIN's rows): the one on screen claims it. Included by ui_graph.c */
#define SH_RGB(r, g, b) ((uint16_t)(((r) >> 3) << 11 | ((g) >> 2) << 5 | (b) >> 3))
#define SH_YE sh_c(SH_RGB(255, 210, 60))                /* (a light palette, WHITE: each a shade darker, sh_c) */
#define SH_OR sh_c(SH_RGB(255, 140, 40))
#define SH_RED sh_c(SH_RGB(230, 60, 40))
#define SH_GRN sh_c(SH_RGB(120, 255, 170))
#define SH_CY sh_c(SH_RGB(60, 230, 220))
#define SH_NI __attribute__((noinline))
enum { SHK_NONE, SHK_PHOS, SHK_TERR };
static struct {
    union { int8_t ph[6][56]; uint8_t tr[12][16]; } b;  /* PHOSPHOR's traces / TERRAIN's rows (the newest at at - 1) */
    uint32_t ms, ev_ms[8], evt, gl_ms, vage;            /* the buffer's last look; the events' times, their count; GLITCH's
                                                         * start; the newest voice seen */
    uint8_t kind, at, n, ev_s[8], ev_l[8], lage[8], gl_tr, gl_ok;   /* .. its user, next row, rows; the events' seeds,
                                                         * lanes; the kit's ages seen; GLITCH's part, a dial seen (2: turning) */
    int16_t gl_dial;                                    /* .. the dial seen */
} sh __attribute__((aligned(4)));
static const uint16_t SH_RAIN[7] = {SH_RGB(110, 40, 255), SH_RGB(40, 120, 255), SH_RGB(0, 220, 230), SH_RGB(60, 240, 120),
                                    SH_RGB(250, 230, 60), SH_RGB(255, 120, 30), SH_RGB(255, 40, 40)};
static SH_NI uint16_t sh_c(uint16_t c) { return UX_LIGHT() ? ux_mix(c, 0, 45) : c; }   /* (read on white too) */
static SH_NI uint16_t sh_rain(int32_t v)                /* the new palette's ramp, violet .. red (v 0 .. 256) */
{
    int32_t k;
    v = v < 0 ? 0 : v > 255 ? 255 : v;
    k = v * 6 / 256;
    return sh_c(ux_mix(SH_RAIN[k], SH_RAIN[k + 1], (v * 6 - k * 256) * 100 / 256));
}
static uint16_t sh_fade(uint16_t c, int32_t pct) { return ux_mix(T_BG, c, pct < 0 ? 0 : pct > 100 ? 100 : pct); }
static uint32_t sh_h(uint32_t x) { x ^= x >> 15; x *= 0x2C1B3C6Du; x ^= x >> 12; x *= 0x297A2D39u; return x ^ (x >> 15); }
static uint32_t sh_lod(void) { return ANIM_OFF() || ui_hold > 1u ? 2u : ui_hold ? 1u : 0u; }
static void sh_claim(uint32_t k)
{
    if (sh.kind != k) { memset(&sh.b, 0, sizeof sh.b); sh.kind = (uint8_t)k; sh.at = sh.n = 0; sh.ms = fm1_ms - 1000u; }
}
static SH_NI void sh_ell(int32_t cx, int32_t cy, int32_t rx, int32_t ry, uint16_t c, uint32_t n)
{
    uint32_t i;
    int32_t px = cx + rx, py = cy;
    for (i = 1; i <= n; i++) {
        uint32_t a = i * 65536u / n;
        int32_t x = cx + (og_cos(a) * rx >> 15), y = cy + (og_sin(a) * ry >> 15);
        cv_line(px, py, x, y, c);
        px = x; py = y;
    }
}

/* ----------------------------------------------------------------------------------------- COLLIDER --- */
static SH_NI void sh_events(void)                       /* (the frame's first band) the hits since the last look */
{
    const track_t *t = TSEL;
    uint32_t i, l = 8u;
    if (trk_eng(t) == ENGI_DRUM) {
        const drum_lane_t *K = drum_kit_of(t);
        for (i = 0; K && i < 8u; i++) {
            if (K[i].age < sh.lage[i]) l = i;
            sh.lage[i] = K[i].age;
            if (l == i) { sh.ev_ms[sh.evt & 7u] = fm1_ms; sh.ev_s[sh.evt & 7u] = (uint8_t)sh_h(sh.evt + i); sh.ev_l[sh.evt++ & 7u] = (uint8_t)i; }
        }
        return;
    }
    for (i = 0; i < NVOICE; i++)
        if (t->v[i].active && t->v[i].age > sh.vage) {
            sh.vage = t->v[i].age;
            sh.ev_ms[sh.evt & 7u] = fm1_ms; sh.ev_s[sh.evt & 7u] = (uint8_t)sh_h(sh.evt); sh.ev_l[sh.evt++ & 7u] = (uint8_t)(t->v[i].note % 8u);
        }
}
static SH_NI void sh_collider(int32_t x, int32_t y, int32_t w, int32_t h)
{
    static const char *const LN[4] = {"TR", "KI", "SN", "HH"};
    uint32_t e, k, lod = sh_lod(), now = fm1_ms;
    int32_t cx = x + w / 2, cy = y + h / 2 + 6, r = h * 46 / 100, i;
    char b[24];
    if (!cv_band) sh_events();
    for (k = 0; k < 3u; k++) {                          /* the detector: three wire ellipses, its two end caps */
        int32_t rr = r * (int32_t)(3u - k) / 3;
        sh_ell(cx, cy, rr * 16 / 10, rr, ux_mix(T_BG, SH_RGB(40, 90, 255), 45 + (int32_t)k * 25), lod ? 24u : 40u);
    }
    cv_rect(cx - w * 2 / 5, cy - r, 1, 2 * r, sh_fade(SH_RGB(40, 90, 255), 50));
    cv_rect(cx + w * 2 / 5, cy - r, 1, 2 * r, sh_fade(SH_RGB(40, 90, 255), 50));
    for (e = 0; e < 8u; e++) {                          /* each event under 0.5 s: its tracks, curling, aging out */
        uint32_t a = now - sh.ev_ms[e], s = sh.ev_s[e], nt = lod ? 2u : 3u + s % 4u;
        if (a >= 500u || e >= sh.evt) continue;
        for (k = 0; k < nt; k++) {
            uint32_t q = sh_h(s * 977u + k * 131u + e), ang = q & 0xFFFFu, L = 12u + (q >> 24) % 34u, n;
            int32_t cu = (int32_t)(q >> 16 & 127u) - 64, px = cx << 8, py = cy << 8, fade = 100 - (int32_t)a / 6;
            uint16_t c = sh_fade(sh.ev_l[e] == 1u && k & 1u ? SH_OR : SH_YE, fade);
            n = a >= 120u ? L : L * a / 120u;
            for (i = 0; i < (int32_t)n; i++) {          /* (a faint line, dotted bright over it) */
                int32_t ox = px >> 8, oy = py >> 8;
                px += og_cos(ang) * 3 >> 7;
                py += og_sin(ang) * 3 * 62 / 100 >> 7;
                ang += (uint32_t)(cu * 12);
                cv_line(ox, oy, px >> 8, py >> 8, sh_fade(c, 55));
                if (!(i & 1)) cv_rect(px >> 8, py >> 8, 2, 1, c);
            }
            if (L > 34u && n == L)                      /* reached the calorimeter: its block */
                cv_rect((px >> 8) - 4, (py >> 8) - 2, 9, 5, sh_fade(SH_RED, fade + 20));
        }
    }
    str_cpy(b, "RUN ", sizeof b); fmt_cat(b, (int32_t)song.sel + 1); str_cat(b, "  EVT ", sizeof b - str_len(b));
    fmt_cat(b, (int32_t)(clk_n % 10000u));
    cv_text(x + 4, y + 2 - AF_X_CAP_Y, &AF_X, b, SH_YE);
    str_cpy(b, "BAR ", sizeof b); fmt_cat(b, (int32_t)(clk_n / 16u + 1u)); str_cat(b, ".", 2); fmt_cat(b, (int32_t)(clk_n / 4u % 4u + 1u));
    cv_text(x + 4, y + 13 - AF_X_CAP_Y, &AF_X, b, SH_YE);
    for (k = 0; k < 4u; k++) {                          /* the lanes struck in the last 0.2 s lit */
        uint32_t lit = 0;
        for (e = 0; e < 8u && e < sh.evt; e++) lit |= now - sh.ev_ms[e] < 200u && (k ? sh.ev_l[e] == k - 1u : 1u);
        cv_text(x + w - 80 + (int32_t)k * 19, y + 2 - AF_X_CAP_Y, &AF_X, LN[k], lit ? SH_RED : T_DIM);
    }
}

/* ----------------------------------------------------------------------------------------- PHOSPHOR --- */
static SH_NI void sh_phosphor(int32_t x0, int32_t pw, int32_t cy, int32_t a)
{
    int16_t *snap = mscr.snap;
    uint32_t i, k, trig = 0, lod = sh_lod(), nold = lod ? (lod > 1u ? 0u : 2u) : 5u;
    int32_t peak = 1500, x, py = cy, g = sh_fade(SH_GRN, 16);
    sh_claim(SHK_PHOS);
    for (i = 0; i < SCOPE_N; i++) {
        if (!cv_band) snap[i] = scope_buf[(scope_w + i) & (SCOPE_N - 1u)];
        if (snap[i] > peak) peak = snap[i]; else if (-snap[i] > peak) peak = -snap[i];
    }
    for (i = 1; i < SCOPE_N - 240u; i++)
        if (snap[i - 1] < 0 && snap[i] >= 0) { trig = i; break; }
    if (!cv_band && fm1_ms - sh.ms >= 45u) {            /* a look kept each 45 ms: the persistence */
        sh.ms = fm1_ms;
        for (i = 0; i < 56u; i++) sh.b.ph[sh.at][i] = (int8_t)(snap[trig + i * (uint32_t)pw / 56u] * 127 / peak);
        sh.at = (uint8_t)((sh.at + 1u) % 6u);
        if (sh.n < 6u) sh.n++;
    }
    for (x = 0; x <= pw; x += 22) cv_rect(x0 + x, cy - a, 1, 2 * a + 1, (uint16_t)g);
    for (k = 0; k <= 4u; k++) cv_rect(x0, cy - a + (int32_t)k * a / 2, pw, 1, (uint16_t)g);
    for (k = nold; k >= 1u; k--) {                      /* the older looks, fainter */
        const int8_t *p = sh.b.ph[(sh.at + 6u - 1u - k) % 6u];
        uint16_t c = sh_fade(SH_GRN, 70 - (int32_t)k * 12);
        if (k >= sh.n) continue;
        for (i = 1; i < 56u; i++)
            cv_line(x0 + (int32_t)(i - 1u) * pw / 56, cy - p[i - 1] * a / 127, x0 + (int32_t)i * pw / 56, cy - p[i] * a / 127, c);
    }
    for (x = 0; x < pw; x++) {                          /* now: bright, 2 px */
        int32_t y = cy - snap[trig + (uint32_t)x] * a / peak;
        if (x) cv_line_t(x0 + x - 1, py, x0 + x, y, SH_GRN, 2);
        py = y;
    }
}

/* ------------------------------------------------------------------------------------------ TERRAIN --- */
static const uint8_t SH_ST[17] = {1, 2, 3, 4, 5, 7, 9, 12, 16, 21, 28, 37, 49, 65, 86, 114, 150};
static SH_NI void sh_bands(uint8_t *o)                  /* 16 bands of the scope's ring: the rise of the mean step between
                                                         * samples s apart, s on a geometric ladder (high .. low) */
{
    uint32_t k, i, w = scope_w;
    int32_t d[17];
    for (k = 0; k < 17u; k++) {
        int32_t s = 0, st = SH_ST[k];
        for (i = 160u; i < SCOPE_N; i += 4u) {
            int32_t v = scope_buf[(w + i) & (SCOPE_N - 1u)] - scope_buf[(w + i - (uint32_t)st) & (SCOPE_N - 1u)];
            s += v < 0 ? -v : v;
        }
        d[k] = s / 88;
    }
    for (k = 0; k < 16u; k++) {
        int32_t v = d[k + 1] - d[k];
        v = v < 0 ? 0 : v;
        if (v > 8) {                                    /* (~8 px an octave of it: 45 .. 1400 and up, 0 .. 40) */
            int32_t l = 31 - __builtin_clz((uint32_t)v);
            v = l * 8 + ((v >> (l - 3)) & 7) - 44;
        } else v = 0;
        o[15u - k] = (uint8_t)(v < 0 ? 0 : v > 40 ? 40 : v);
    }
}
static SH_NI void sh_terrain(int32_t x, int32_t y, int32_t w, int32_t h)
{
    uint32_t lod = sh_lod(), j, i, step = lod ? 2u : 1u;
    int32_t dx = (w - 44) / 16, ex = 5, ey = (h - 54) / 11, bx = x + 8, by = y + h - 6, px = 0, py = 0;
    sh_claim(SHK_TERR);
    if (!cv_band && (fm1_ms - sh.ms >= (lod ? 140u : 70u) || !sh.n) && (lod < 2u || !sh.n)) {
        sh.ms = fm1_ms;
        sh_bands(sh.b.tr[sh.at]);
        if (!sh.n) for (i = 1; i < 12u; i++) memcpy(sh.b.tr[i], sh.b.tr[0], 16u);   /* (the first look: the whole field) */
        sh.at = (uint8_t)((sh.at + 1u) % 12u);
        sh.n = 12u;
    }
    if (ey < 2) ey = 2;
    for (j = 12u; j-- > 0u;) {                          /* back to front: the oldest look the farthest */
        const uint8_t *r = sh.b.tr[(sh.at + 12u - 1u - j) % 12u], *f = j ? sh.b.tr[(sh.at + 12u - j) % 12u] : 0;
        if (j % step || j >= sh.n) continue;
        for (i = 0; i < 16u; i++) {
            int32_t hx = bx + (int32_t)i * dx + (int32_t)j * ex, hy = by - (int32_t)j * ey - (int32_t)i - r[i] * h / 120;
            uint16_t c = sh_rain(r[i] * 6 + 10);
            if (i) cv_line_t(px, py, hx, hy, c, j ? 1 : 2);
            if (f && j >= step)                         /* the depth's line to the look in front */
                cv_line(hx, hy, hx - ex * (int32_t)step, by - (int32_t)(j - step) * ey - (int32_t)i - f[i] * h / 120, sh_fade(c, 70));
            px = hx; py = hy;
        }
    }
    for (i = 0; i < 30u; i++)                           /* the side scale */
        cv_rect(x + w - 6, y + h - 10 - (int32_t)i * (h - 28) / 30, 4, (h - 28) / 30 + 1, sh_rain((int32_t)i * 256 / 30));
    for (i = 0; i < 4u; i++) cv_rect(x + w - 12, y + 18 + (int32_t)i * (h - 28) / 3, 4, 1, T_DIM);
    cv_text(x + 4, y + 2 - AF_X_CAP_Y, &AF_X, lod ? "SPECTRUM  T-0..1.7 S" : "SPECTRUM  T-0..0.8 S", T_MID);
}

/* ------------------------------------------------------------------------------------------- ORBIT --- */
/* ARP: cols steps (cn a note, cv its note, ca accented), now the step playing (-1: stopped); held: n notes nn; hdr E(h,n) ROT */
static SH_NI void sh_orbit(const uint8_t *cn, const uint8_t *cv, const uint8_t *ca, uint32_t cols, int32_t now,
                           uint32_t lo, uint32_t hi, const uint8_t *nn, uint32_t n, const char *hdr)
{
    uint32_t i, k, lod = sh_lod(), tr = lod ? 1u : 3u;
    int32_t sx = 26, sy = 66, x0 = 50, span = 176, ly = sy, lx = sx;
    char b[40];
    for (i = 0; !lod && i < 40u; i++) {                 /* the stars */
        uint32_t q = sh_h(i * 7919u);
        cv_pset(6 + (int32_t)(q % 228u), 14 + (int32_t)(q >> 8) % 110, T_DIM);
    }
    for (k = tr; k-- > 0u;) {                           /* the trails: this cycle, the two before (fainter, lower) */
        int32_t py = sy, pxx = x0, yy = sy;
        for (i = 0; i < cols; i++) {
            int32_t xx = x0 + (int32_t)i * span / (int32_t)(cols > 1u ? cols - 1u : 1u), age, pct, s;
            if (cn[i]) yy = 112 - (int32_t)((cv[i] - lo) * 84u / (hi > lo ? hi - lo : 1u)) + (int32_t)k * 7;
            age = now >= 0 ? ((now - (int32_t)i) % (int32_t)cols + (int32_t)cols) % (int32_t)cols : (int32_t)(cols - i);
            pct = (100 - age * 75 / (int32_t)cols) / (int32_t)(k + 1u);
            if (i) for (s = 1; s <= 4; s++) {           /* a hop: the chord dipped by an arc */
                int32_t ax = pxx + (xx - pxx) * s / 4, ay = py + (yy - py) * s / 4 - (og_sin((uint32_t)s * 8192u) * (4 + 3 * ca[i]) >> 15);
                int32_t bxx = pxx + (xx - pxx) * (s - 1) / 4, byy = py + (yy - py) * (s - 1) / 4 - (og_sin((uint32_t)(s - 1) * 8192u) * (4 + 3 * ca[i]) >> 15);
                cv_line(bxx, byy, ax, ay, sh_fade(HUD_BL, pct));
            }
            if (!k && cn[i]) {
                if (now == (int32_t)i) { lx = xx; ly = yy; }
                og_node(xx << 4, yy << 4, now == (int32_t)i ? 3 : ca[i] ? 2 : 1, now == (int32_t)i ? HUD_YE : sh_fade(T_TEXT, pct));
            }
            pxx = xx; py = yy;
        }
    }
    cv_line(sx, sy, lx, ly, SH_OR);                     /* the sun, its ray to the planet playing */
    og_node(sx << 4, sy << 4, 7, sh_c(SH_RGB(255, 180, 60)));
    for (k = 0; k < n && k < 3u; k++)                   /* the keys held: moons over it */
        sh_ell(sx, 50 - (int32_t)k * 10, 4, 4, T_TEXT, 12u);
    str_cpy(b, hdr, sizeof b);
    for (k = 0; k < n && k < 4u; k++) {
        str_cat(b, " ", sizeof b - str_len(b));
        str_cat(b, N_NOTE[nn[k] % 12u], sizeof b - str_len(b));
        fmt_cat(b, (int32_t)nn[k] / 12 - 1);
    }
    cv_text(6, 4 - AF_X_CAP_Y, &AF_X, b, HUD_BL);
}

/* ------------------------------------------------------------------------------------------- GLITCH --- */
/* ALIEN's panel A {x, y, w, h}: 1 while the dial turned (0.5 s) its picture drawn */
static SH_NI int sh_glitch(const track_t *t, const int32_t *A, const char *stn)
{
    static const char CH[] = "2#%@&=?/<>*+0XO";
    uint32_t tr = (uint32_t)(t - trk), row, col, fr = ANIM_OFF() ? 0u : anim_fr / 2u, lod = sh_lod();
    int32_t x = A[0], y = A[1], w = A[2], bx, by;
    if (!cv_band && (!sh.gl_ok || sh.gl_dial != t->p[P_E0] || sh.gl_tr != tr)) {
        uint32_t turn = sh.gl_ok && sh.gl_tr == tr && !ANIM_OFF();
        if (turn) sh.gl_ms = fm1_ms;
        sh.gl_dial = t->p[P_E0]; sh.gl_tr = (uint8_t)tr; sh.gl_ok = (uint8_t)(turn ? 2u : sh.gl_ok == 2u ? 2u : 1u);
    }
    if (sh.gl_ok < 2u || fm1_ms - sh.gl_ms >= 500u) { if (!cv_band && sh.gl_ok) sh.gl_ok = 1; return 0; }
    for (row = 0; row < 14u; row++) {
        uint32_t q = sh_h(row * 2654435761u + fr), band = q % 4u == 0u;
        for (col = 0; col < 36u; col += lod ? 2u : 1u) {
            uint32_t r = sh_h(q + col * 40503u);
            uint16_t c = sh_c(SH_RAIN[r % 7u]);
            int32_t cx = x + 2 + (int32_t)col * (w - 4) / 36, cy = y + 2 + (int32_t)row * 9;
            char s[2] = {CH[r >> 8 & 15u], 0};
            if (band) cv_rect(cx, cy, (w - 4) / 36 + 1, 8, sh_fade(c, 70));
            else if ((r >> 16) % 100u < 55u) cv_text(cx, cy - AF_X_CAP_Y, &AF_X, s, c);
        }
    }
    bx = x + w / 2 - 80; by = y + 46;
    cv_rect(bx, by, 160, 38, T_BG);
    cv_frame(bx, by, 160, 38, SH_RED);
    cv_text(bx + 12, by + 5 - AF_M_CAP_Y, &AF_M, "TUNING...", SH_RED);
    cv_text(bx + 12, by + 24 - AF_X_CAP_Y, &AF_X, stn, T_TEXT);
    return 1;
}

/* -------------------------------------------------------------------------------------------- VOXEL --- */
/* the capture's cloud (its seed: the station, the bar; lv: its level now, 0 silent) over A {x, y, w, h} */
static SH_NI void sh_voxel(int32_t x, int32_t y, int32_t w, int32_t h, uint32_t seed, int32_t lv)
{
    int32_t i, j, cx = x + w / 2, cy = y + h / 2;
    uint32_t rot = ANIM_OFF() ? 0u : anim_fr * 300u, lod = sh_lod();
    for (j = 0; j < 11; j += lod ? 2 : 1)
        for (i = 0; i < 14; i++) {
            int32_t r2 = (i - 7) * (i - 7) + (j - 5) * (j - 5) * 3 / 2, g = 256 * 22 / (22 + r2);
            int32_t amp = g * (128 + (og_sin((uint32_t)(i * 10430 + j * 17730) + seed + rot) >> 8)) >> 8, ww, px, py;
            uint32_t q = sh_h(seed + (uint32_t)(j * 14 + i));
            amp = amp * (160 + lv) >> 8;
            if ((int32_t)(q & 255u) > 96 + amp) continue;
            ww = 1 + amp * 4 / 256;
            px = cx + (i - 7) * 11 * w / 240 + (j - 5) * 3;
            py = cy + (j - 5) * (h - 8) / 12 - (i - 7) * 2;
            cv_rect(px - ww - 2, py, 2, 3, sh_c(SH_RGB(255, 40, 40)));
            cv_rect(px - ww, py, 2 * ww, 3, amp > 128 ? T_TEXT : sh_c(SH_RGB(0, 230, 230)));
            cv_rect(px + ww, py, 2, 3, SH_RGB(40, 60, 255));
        }
}

/* ------------------------------------------------------------------------------------------- TUNNEL --- */
/* behind SEQ's roll (x, y, w, h): rings coming nearer a step at a time (st: the step playing, -1 stopped) */
static const uint8_t SH_TS[11] = {255, 213, 177, 147, 123, 102, 85, 71, 59, 49, 41};
static SH_NI void sh_tunnel(int32_t x, int32_t y, int32_t w, int32_t h, int32_t st)
{
    int32_t k, cx = x + w / 2, cy = y + h / 2, u = st < 0 ? 0 : (st & 3) * 64;
    uint32_t lod = sh_lod();
    for (k = 0; k < 10; k += lod ? 2 : 1) {
        int32_t s = SH_TS[k] - ((SH_TS[k] - SH_TS[k + 1]) * u >> 8), rw = (w / 2) * s >> 8, rh = (h / 2) * s >> 8;
        int32_t off = og_sin((uint32_t)(k * 3900 + (st < 0 ? 0 : st) * 2000)) * 5 >> 15;
        cv_frame(cx - rw + off, cy - rh, 2 * rw, 2 * rh, sh_fade(SH_CY, 30 - k * 2));
    }
    for (k = -2; k <= 2; k++)                           /* the floor's lines to the vanishing point */
        if (k) cv_line(cx + k * w / 4, y + h - 1, cx + k * w / 40, cy + h / 10, sh_fade(SH_CY, 22));
}

/* ------------------------------------------------------------------------------------------- POSTER --- */
/* (v1.7.0, the owner: "la palabra grande grande") the page's one word, huge and faint behind its picture: ALIEN's
 * station (its genre), an engine page's sound, HOME the part's sound, any other page its name */
static void sound_name(const track_t *t, char *b);   /* (ui_draw.c) */
static SH_NI void sh_poster(const page_t *pg, const track_t *t)
{
    char b[24];
    uint32_t i;
    if (trk_engp(t) == &ENG_RADIO && xa_in[0].on && xa.tr == (uint32_t)(t - trk) && !ui.home)
        str_cpy(b, XA_GNAME_OF(xa_in[0].gen), sizeof b);
    else if (ui.home || pg->scope == SC_ENGINE)
        sound_name(t, b);
    else
        str_cpy(b, pg->title, sizeof b);
    for (i = 0; b[i]; i++)                              /* (one word: up to the first blank, ASCII capitals) */
        if (b[i] == ' ' && i >= 3u) { b[i] = 0; break; }
    if (b[0])
        cv_poster(4, (int32_t)cv_h / 2, 232, b, ux_mix(T_BG, T_THEME, 18));
}
