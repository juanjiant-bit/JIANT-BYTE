/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Juan Ignacio Antonucci (Juan Jiant) */
/* (0.8.5) HOME's lens (ui_lens.c): its panels in the lens's panel (240 x 140 at y 84), as the approved mock-up
 * (lente_sistema.html, HOME) drew ECO. Included by ui_graph.c after ui_being.c. The beings are JIANT's own (ui_being.c:
 * the same genomes, isotherms, nuclei, the same swelling, exciting and swimming with each track's sound, graph_ecosys's
 * maths); the mock-up gave the chrome around them.
 *   MACROS (V10.7.24: was ECO's picture, ECO and BEING gone) the six tracks' beings swimming free over the whole panel,
 *          each by itself (wandering, bouncing off the walls, a hit kicking it on, swelling with its sound), its number
 *          under it; the selected one larger, its number in the theme's colour (no ring, no grid, no names). The
 *          cytoplasm's granules drift behind them. (0.9.7, the approved variant A "Hoy con carita") each being today's
 *          (the spiky outline of its species, the same spikes as it sounds) in three isotherms, coloured by its own level
 *          (quiet cyan and blue .. loud red, orange, yellow), and where its nuclei were a small face: two eyes that shut on
 *          a hit, a mouth that opens with the level; muted, asleep (a dim outline, its eyes shut). MUTATE: when a mutation
 *          lands the being looks up, its number lights white and one ring in the accent opens. At the top left the
 *          macros' routes counted, a macro turned: where it goes ("M1 T1 CUT+40 .."); LATCH / HOLD LFO at the right
 *   SCOPE  (V10.7.24) the mix's oscilloscope over the whole panel (ui_graph.c graph_scope)
 *   TRACKS (V10.7.34, the owner) every track playing a lane, one under another (graph_tracks)
 * Nothing in the audio path: the parts' peaks and the scope the UI already reads. */
#define ECO_N NTRK
static const int16_t ECO_PX[ECO_N] = {44, 120, 196, 64, 146, 206}, ECO_PY[ECO_N] = {34, 28, 40, 84, 78, 86};   /* (where they
                                                         * start, as 0.8.4's HOME) */
static struct {
    int32_t en[ECO_N], pen[ECO_N];                      /* each track's level now (0..256, slewed); (codex/anim) where it
                                                         * was a step before (Q8 px, y << 16 | x: eco_at) */
    int32_t sx[ECO_N], sy[ECO_N], vx[ECO_N], vy[ECO_N];   /* the swim: where it is in the panel and its speed, Q8 px */
    int32_t r[ECO_N];                                   /* its radius now (Q4 px: swollen, pulsing) */
    uint32_t tm[ECO_N];                                 /* each being's time (it runs with its sound) */
    uint32_t f0;                                        /* (codex/anim) the swim's last step (ui.c anim_fr ticks) */
    uint8_t init, top;                                  /* (top: unused since V10.7.23, AIR gone: the RAM's layout kept) */
} eco;
/* (0.9.7, variant A) each being's face and colours, worked out once a drawn frame by eco_step for eco_being: its three
 * isotherms' colours by its level (c0 outer .. c2), its last hit's time (fm1_ms, low 16 bits: the eyes shut 0.1 s), its face's EF_*
 * (fl); init: the hits' times set. (Sized as the 0.9.6 critters were, in their place: the RAM's layout and so the sound
 * code's addressing as they were; EH_N the beings' room, ECO_N used) */
#define EH_N 36u
static struct {
    uint16_t c0[EH_N], c1[EH_N], c2[EH_N], ms[EH_N];
    uint8_t fl[EH_N];
    uint8_t init;
} eco_fc;
enum { EF_SHUT = 1, EF_SLEEP = 2, EF_UP = 4 };
#define eco_ft (eco_fc.ms[ECO_N])                       /* (codex/anim, in the room left: the levels' last look, ticks) */          /* (0.9.7) the face's: eyes shut (a hit), asleep, looking up */
static int eco_off(uint32_t c) { return trk[c].p[P_MUTE] || c >= trk_live; }   /* (muted, or asleep: TRACKS 4) */
static const genome_t *eco_genome(uint32_t c)
{
    uint32_t e = trk_eng(&trk[c]);
    return e == ENGI_DRUM ? &LANE_G_HOME : &GENOME[EGEN[e]];
}
/* track c's features: its genome, its HOME knobs, excited by its level k-fold (ui_being.c) */
static void eco_feat(uint32_t c, bfeat_t *f, int32_t k)
{
    uint8_t ids[4];
    uint32_t v, e = trk_eng(&trk[c]);
    for (v = 0; v < 4u; v++) ids[v] = (uint8_t)ENGINES[e]->knob[v];
    bg_feat(&trk[c], eco_genome(c), ids, f);
    bg_excite(f, eco.en[c], k);
}
/* (JIANT 0.5, as 0.8.4's HOME: graph_ecosys's life) the beings once a drawn frame (dt frames since the last): each
 * track's level (the part's peak, slewed: a hit at once, a quick fall), its time, its size (it pulses, and swells up to
 * ~2.2 x; the selected one larger), its swim over the whole panel (wandering, bouncing off the walls, a hit kicking it
 * on up to ~7 x). Still with ANIM OFF */
/* (0.8.9) the beings' water: the panel; its floor, the numbers' line under it */
static int32_t eco_bot(void) { return (int32_t)graph_h() - 18; }
/* (codex/anim) the swim in fixed steps of ECO_STEP ticks (~11 a second, each its ticks one by one, the wander from the
 * clock's tick: the same path whatever the frame rate), drawn a step behind, between the last two (eco_at): a game's
 * fixed physics and its drawn frames in between. The levels, the size and the faces each drawn frame, by the ticks gone */
#define ECO_STEP 6u
static void eco_at(uint32_t c, int32_t *x, int32_t *y)   /* where being c is drawn now (Q8 px) */
{
    int32_t a = (int32_t)(anim_at - eco.f0 * ANIM_TICK) * 256 / (int32_t)(ECO_STEP * ANIM_TICK);
    a = clamp(a, 0, 256);
    int32_t qx = eco.pen[c] & 0xFFFF, qy = (int32_t)((uint32_t)eco.pen[c] >> 16);
    *x = qx + ((eco.sx[c] - qx) * a >> 8);
    *y = qy + ((eco.sy[c] - qy) * a >> 8);
}
/* .. the swim's steps due, each its ticks (its own: the code before the sound's in the flash the size it was) */
static __attribute__((noinline)) void eco_swim(uint32_t now, int32_t bot)
{
    uint32_t c, k, n;
    if (now - eco.f0 > 4u * ECO_STEP)                   /* (a pause: on from here, no jump) */
        eco.f0 = now - ECO_STEP;
    for (n = eco.f0; now - n >= ECO_STEP; n += ECO_STEP)   /* the swim's steps due, each its ticks */
        for (c = 0; c < ECO_N; c++) {
            int32_t rad = (c == song.sel ? 17 : 12) * (272 + eco.en[c] * 5 / 4) >> 8, sp = 256 + eco.en[c] * 6;   /* (its
                                                         * radius at its breath's fullest: the walls the same whatever
                                                         * frame the step is worked out in) */
            eco.pen[c] = (int32_t)((uint32_t)eco.sy[c] << 16 | (uint32_t)eco.sx[c]);
            for (k = n; k < n + ECO_STEP; k++) {        /* swimming in the panel, bouncing off its walls, wandering */
                eco.vx[c] += bg_sin(k * 211u + c * 16000u) >> 12;
                eco.vy[c] += bg_sin(k * 157u + c * 23000u) >> 12;
                eco.vx[c] = clamp(eco.vx[c], -140, 140);
                eco.vy[c] = clamp(eco.vy[c], -110, 110);
                eco.sx[c] += eco.vx[c] * sp >> 8;
                eco.sy[c] += eco.vy[c] * sp >> 8;
                if (eco.sx[c] < (rad + 8) << 8) { eco.sx[c] = (rad + 8) << 8; eco.vx[c] = -eco.vx[c]; }
                if (eco.sx[c] > (232 - rad) << 8) { eco.sx[c] = (232 - rad) << 8; eco.vx[c] = -eco.vx[c]; }
                if (eco.sy[c] < (rad + 4) << 8) { eco.sy[c] = (rad + 4) << 8; eco.vy[c] = -eco.vy[c]; }
                if (eco.sy[c] > (bot - rad) << 8) { eco.sy[c] = (bot - rad) << 8; eco.vy[c] = -eco.vy[c]; }
            }
        }
    eco.f0 = n;
}
static uint32_t eco_step(void)
{
    uint32_t c, k, now = anim_fr, dt = (uint16_t)((uint16_t)now - eco_ft);
    int32_t bot = eco_bot();                            /* (the panel's floor, the number's line under it: 0.8.4's 104 of
                                                         * 122, the lens's 140 its 122) */
    if (!eco.init) {
        eco.init = 1;
        for (c = 0; c < ECO_N; c++) {
            eco.sx[c] = ECO_PX[c] << 8; eco.sy[c] = ECO_PY[c] << 8;
            eco.pen[c] = (int32_t)((uint32_t)eco.sy[c] << 16 | (uint32_t)eco.sx[c]);
            eco.vx[c] = (c & 1u) ? 90 : -110; eco.vy[c] = (c & 2u) ? 70 : -60;
        }
        eco.f0 = now;
    }
    if (dt > 16u) dt = 16u;                             /* (held under load, ui.c ui_hold, or ANIM OFF: the clock still) */
    for (c = 0; c < ECO_N; c++) {
        track_t *t = &trk[c];
        int32_t v = t->peak * 256 / 7000, r = (c == song.sel ? 17 : 12) * 16, pen = eco.en[c];
        if (v > 256) v = 256;
        if (dt) {                                       /* (once a frame: a redraw in the same frame draws the same) */
            t->peak = 0;
            for (k = 0; k < (((now >> 1) - (eco_ft >> 1)) & 0x7FFFu) && k < 8u; k++)   /* (the fall: a step each two ticks, as
                                                         * the frames drawn at full pace) */
                eco.en[c] = v > eco.en[c] ? v : eco.en[c] + (v - eco.en[c]) / 4;
            if (eco.en[c] - pen > 48)                   /* (0.9.7) a hit: the face's eyes shut for 0.1 s */
                eco_fc.ms[c] = (uint16_t)fm1_ms;
        }
        if (!eco_fc.init || (uint16_t)((uint16_t)fm1_ms - eco_fc.ms[c]) > 1000u)   /* (none yet, or long ago: kept so, the
                                                         * 16 bits never wrapping round to a hit) */
            eco_fc.ms[c] = (uint16_t)(fm1_ms - 1000u);
        {   /* (0.9.7) its isotherms' colours: cyan / blue quiet .. red, orange, yellow loud; the inner ones warmer */
            int32_t h = 23 + eco.en[c] * 118 / 256, st = 38 + eco.en[c] * 13 / 256;
            eco_fc.c0[c] = vk_heat(h);
            eco_fc.c1[c] = vk_heat(h + st);
            eco_fc.c2[c] = vk_heat(h + 2 * st);
        }
        eco_fc.fl[c] = (uint8_t)((((uint16_t)((uint16_t)fm1_ms - eco_fc.ms[c]) < 100u && eco.en[c] > 77 ? EF_SHUT : 0u)));
        if (eco.en[c] > 2) eco.tm[c] += dt * (uint32_t)(200 + eco.en[c] * 5);
        else eco.tm[c] += dt * 60u;                     /* (silent: it still breathes, slowly) */
        r = r * (256 + eco.en[c] * 5 / 4 + (bg_sin(eco.tm[c] / 3u) >> 11)) / 256;
        eco.r[c] = r;
    }
    eco_ft = (uint16_t)now;
    eco_swim(now, bot);
    eco_fc.init = 1;
    return dt;
}
/* (0.9.7, variant A) a small ellipse (Q4: centre, radii at least 0.6 px) in ten lines */
static void eco_ell(int32_t cx, int32_t cy, int32_t rx, int32_t ry, uint16_t c)
{
    uint32_t i;
    rx = rx < 10 ? 10 : rx;
    ry = ry < 10 ? 10 : ry;
    for (i = 0; i <= 10u; i++) {
        uint32_t a = i * 65536u / 10u;
        pl_pt(i, 10u, cx + ((rx * og_cos(a)) >> 15), cy + ((ry * og_sin(a)) >> 15), c, 256);
    }
}
/* .. the face (the mock-up's, the bichos'): at (cx, cy) Q4 of a being of radius r Q4, scaled k (Q8); its mouth open e (0..256),
 * its eyes shut (a hit) or asleep (muted), looking up (MUTATE) */
static void eco_face(int32_t cx, int32_t cy, int32_t r, int32_t k, int32_t e, uint32_t fl)
{
    int32_t rk = r * k >> 8, s = rk >= 19 * 16 ? 3 : 2, ex = rk * 77 >> 8, d;
    int32_t ey = cy - (rk * 31 >> 8), my, mo;
    uint16_t ec = (fl & EF_SLEEP) ? T_DIM : vk_heat(248);
    if (ex < 40) ex = 40;                               /* (2.5 px apart at least) */
    if (fl & EF_UP)                                     /* (MUTATE: it looks up) */
        ey -= rk * 31 >> 8 > 24 ? rk * 31 >> 8 : 24;
    for (d = -1; d <= 1; d += 2) {
        int32_t X = (cx + d * ex + 8) >> 4, Y = (ey + 8) >> 4;
        if (fl & (EF_SHUT | EF_SLEEP))
            cv_rect(X - (s + 1) / 2, Y, s + 1, 1, ec);
        else
            cv_rect(X - s / 2, Y - s / 2, s, s, ec);
    }
    my = ey + (rk * 92 >> 8 > 56 ? rk * 92 >> 8 : 56);
    mo = (e * 333 >> 8 > 256 ? 256 : e * 333 >> 8) * (rk * 97 >> 8) >> 8;   /* (its level x 1.3, at most the whole) */
    if (fl & EF_SLEEP)
        cv_rect(((cx + 8) >> 4) - 1, (my + 8) >> 4, 3, 1, ec);
    else if (fl & EF_UP)
        eco_ell(cx, my + 16, 22, 26, vk_heat(200));
    else if (mo > 21)
        eco_ell(cx, my + mo / 2 - 8, (rk * 26 >> 8) + (mo * 72 >> 8) > 24 ? (rk * 26 >> 8) + (mo * 72 >> 8) : 24, mo / 2, vk_heat(200));
    else {
        int32_t w = ((rk * 31 >> 8) + 8) >> 4;
        if (w < 1) w = 1;
        cv_rect(((cx + 8) >> 4) - w, (my + 8) >> 4, 2 * w + 1, 1, vk_heat(200));
    }
}
/* track c's being at (cx, cy) Q4, radius rq Q4, as HOME draws it (the most excited): (0.9.7, variant A) three isotherms by
 * its own level (outer: its species' spikes), its face; muted: asleep, a dim outline without spikes, its eyes shut. A
 * mutation just landed (mut_flash): it looks up, a ring in the accent opens round it */
static void eco_being(uint32_t c, int32_t cx, int32_t cy, int32_t rq)
{
#if FELUCCA_PIXEL
    if (1) {                                            /* (JIANT BYTE) the part's own being, born from its formula */
        int32_t en = eco.en[c];
        ub_being_at(&trk[c], cx >> 4, cy >> 4, (rq + rq * en * 30 / 65536) >> 4, en, eco_off(c));
        return;
    }
#endif
    static const int16_t SC[3] = {256, 179, 113};
    const genome_t *g = eco_genome(c);
    bfeat_t f;
    int32_t en = eco.en[c], rr = rq + rq * en * 30 / 65536, i;
    uint32_t t = eco.tm[c] + c * 20000u;
    if (eco_off(c)) {
        bfeat_t a = {0, 0, 40, 3, 1, 0, 0, 0};
        uint16_t dc = T_DIM;
        bg_nv_in = 40;
        bg_outline(g, &a, cx, cy, rq, 0, eco.tm[c], dc);
        bg_nv_in = 0;
        eco_face(cx, cy, rq, 230, 0, EF_SLEEP);
        return;
    }
    uint16_t col[3] = {eco_fc.c0[c], eco_fc.c1[c], eco_fc.c2[c]};
    eco_feat(c, &f, 4);
    bg_nv_in = 40;                                      /* (the inner two: 40 vertices) */
    for (i = 0; i < 3; i++)                             /* (their colours by its level: eco_step) */
        bg_outline(g, &f, cx, cy, rr * SC[i] >> 8, !i, t, col[i]);
    bg_nv_in = 0;
    eco_face(cx, cy, rr, 159, en, eco_fc.fl[c]);
}

/* (0.8.5) a gauge, as the mock-up's: an arc of 270 degrees (from 7:30, clockwise) round (cx, cy) px, radius r, w px
 * thick, the value f (0..1000) in vc over the track tc; antialiased lines (og_line), 24 a turn */
static void lz_arc(int32_t cx, int32_t cy, int32_t r, int32_t w, int32_t f, uint16_t tc, uint16_t vc)
{
    int32_t k, i;
    for (k = 0; k < w; k++) {
        int32_t rr = (r - k) * 16, px = 0, py = 0;
        for (i = 0; i <= 18; i++) {                     /* (18 segments over 270 degrees) */
            uint32_t a = 0x6000u + (uint32_t)i * 0xC000u / 18u;   /* (from 135 degrees, y down) */
            int32_t x = cx * 16 + (og_cos(a) * rr >> 15), y = cy * 16 + (og_sin(a) * rr >> 15);
            if (i)
                og_line(px, py, x, y, i * 1000 <= f * 18 ? vc : tc);
            px = x;
            py = y;
        }
    }
}

/* ------------------------------------------------------------------------------------------------ the panels --- */
static uint32_t routes_count(void)                      /* the MOD slots whose SRC is a macro, every track */
{
    uint32_t i, k, n = 0;
    for (i = 0; i < NTRK; i++)
        for (k = 0; k < 4u; k++) {
            const int16_t *p = &trk[i].p[P_M1SRC + 3u * k];
            n += p[0] >= MS_M1 && p[0] < MS_M1 + 4 && p[1] && p[2];
        }
    return n;
}
/* ECO: 0.8.4's HOME (graph_ecosys) in the lens's panel: the cytoplasm's granules drifting, the six beings swimming free
 * over the whole panel (0.9.7: variant A, eco_being), each with its number under it (the selected one larger, its number in
 * the theme's colour; a mutation landed, white) */
static void eco_water(int32_t bot, uint32_t still)       /* the cytoplasm: granules drifting (MACROS, LIFE) */
{
    uint32_t k;
    for (k = 0; k < 22u; k++) {                         /* the cytoplasm: granules drifting */
        uint32_t h = k * 2654435761u;
        int32_t gx = 10 + (int32_t)((h >> 8) % 220u + anim_fr * (1u + (h >> 28)) / 6u) % 220;   /* (still: where they were) */
        int32_t gy = 6 + (int32_t)(((h >> 16) % (uint32_t)(bot + 6)) + (still ? 0 : (uint32_t)(bg_sin((uint32_t)(anim_fr * 300u + h)) >> 13))) %
                         (uint32_t)(bot + 6);
        cv_rect(gx, gy, 1 + (int32_t)(h >> 31), 1 + (int32_t)(h >> 31), ux_mix(T_SURF, T_THEME, 22 + (int32_t)(h >> 29) * 4));
    }
}
#if FELUCCA_PIXEL
/* (BYTE, the owner's references: the satellites' HUD) ORBIT: the sphere a wireframe turning (its latitudes, its
 * meridians; the far side faint), each track a satellite on its own orbit (inclined its own way), running with its
 * sound (eco.tm), its size its level; the orbit dotted, its last stretch a trail in the track's colour; a leader to its
 * tag (its number, its engine, in its colour); the selected one bracketed; muted, dim */
#define OB_BL 0x29FFu
static int32_t ob_cx, ob_cy, ob_r;
static uint32_t ob_rot;
static int ob_pt(uint32_t la, uint32_t lo, int32_t *x, int32_t *y)   /* a point of the sphere (turns): 1 on the near side */
{
    int32_t cl = bg_sin(la + 0x4000u), X = cl * bg_sin(lo + ob_rot) >> 15, Z = cl * bg_sin(lo + ob_rot + 0x4000u) >> 15, Y = bg_sin(la);
    int32_t ct = 30556, st = 11250;                    /* (its tilt: 0.35 rad) */
    int32_t y2 = (Y * ct - Z * st) >> 15, z2 = (Y * st + Z * ct) >> 15;
    *x = ob_cx + (X * ob_r >> 15);
    *y = ob_cy - (y2 * ob_r >> 15);
    return z2 > 0;
}
static void ob_orbit(uint32_t c, uint32_t a, int32_t *x, int32_t *y)   /* track c's orbit at angle a (turns) */
{
    uint32_t inc = 2400u + c * 1500u, r2 = ob_rot * 3u / 10u;
    int32_t rk = ob_r * (282 + (int32_t)c * 12) >> 8, X = rk * bg_sin(a + 0x4000u) >> 15, S = rk * bg_sin(a) >> 15;
    int32_t yy = S * bg_sin(inc) >> 15, z = S * bg_sin(inc + 0x4000u) >> 15;
    *x = ob_cx + ((X * bg_sin(r2 + 0x4000u) - z * bg_sin(r2)) >> 15);
    *y = ob_cy - yy + (z >> 2);
}
static void ob_sphere(int32_t bot, uint32_t still)
{
    uint32_t i, k;
    int32_t x, y, px = 0, py = 0, f, pf = 0;
    ob_cx = 82; ob_cy = bot / 2 + 9; ob_r = bot * 23 / 50;   /* (visgen, the owner: larger, the panel's height) */
    ob_rot = still ? 0u : anim_fr * 90u;
    for (k = 0; k < 5u; k++)                            /* the latitudes: -60 .. 60 */
        for (i = 0; i <= 24u; i++) {
            f = ob_pt((uint32_t)((int32_t)k - 2) * 5461u, i * 2731u, &x, &y);
            if (i) cv_line(px, py, x, y, ux_mix(T_BG, OB_BL, f && pf ? 75 : 28));
            px = x; py = y; pf = f;
        }
    for (k = 0; k < 6u; k++)                            /* the meridians */
        for (i = 0; i <= 24u; i++) {
            f = ob_pt(i * 2731u, k * 5461u, &x, &y);
            if (i) cv_line(px, py, x, y, ux_mix(T_BG, OB_BL, f && pf ? 60 : 22));
            px = x; py = y; pf = f;
        }
    for (i = 0; i < 48u; i += 2) {                      /* its rim, dotted */
        x = ob_cx + (ob_r * bg_sin(i * 1365u + 0x4000u) >> 15); y = ob_cy + (ob_r * bg_sin(i * 1365u) >> 15);
        cv_rect(x, y, 1, 1, T_DIM);
    }
}
static uint32_t ob_ang(uint32_t c) { return eco.tm[c] / 2u + anim_fr * (40u + c * 9u) + c * 10923u; }
static void ob_sat(uint32_t c, int32_t x, int32_t y, int32_t bot)
{
    uint32_t i, a = ob_ang(c);
    int off = eco_off(c), sel = c == song.sel;
    uint16_t tc = off ? T_DIM : TRK_COL[c % 6u];
    int32_t px = 0, py = 0, qx, qy, s = 3 + eco.en[c] / 40, tx, ty;
    char tg[12];
    for (i = 0; i <= 32u; i++) {                        /* its orbit, dotted; the last eighth its trail */
        ob_orbit(c, a - 0x2000u + i * 2048u, &qx, &qy);
        if (i && (i & 1u)) cv_line(px, py, qx, qy, ux_mix(T_BG, tc, 30));
        px = qx; py = qy;
    }
    for (i = 0, px = x, py = y; i < 8u; i++) {          /* the trail */
        ob_orbit(c, a - (i + 1u) * 900u, &qx, &qy);
        cv_line(px, py, qx, qy, ux_mix(T_BG, tc, 90 - (int32_t)i * 10));
        px = qx; py = qy;
    }
    cv_rect(x - s / 2, y - s / 2, s + 1, s + 1, tc);
    if (sel) {                                          /* (the selected: bracketed) */
        int32_t b = s / 2 + 4;
        cv_rect(x - b, y - b, 3, 1, T_TEXT); cv_rect(x - b, y - b, 1, 3, T_TEXT);
        cv_rect(x + b - 2, y - b, 3, 1, T_TEXT); cv_rect(x + b, y - b, 1, 3, T_TEXT);
        cv_rect(x - b, y + b, 3, 1, T_TEXT); cv_rect(x - b, y + b - 2, 1, 3, T_TEXT);
        cv_rect(x + b - 2, y + b, 3, 1, T_TEXT); cv_rect(x + b, y + b - 2, 1, 3, T_TEXT);
    }
    tg[0] = (char)('1' + c); tg[1] = ' '; str_cpy(tg + 2, ENGINES[trk_eng(&trk[c])]->name, 10);
    tx = 166; ty = 12 + (int32_t)c * 12;               /* (the tags a column: a leader from each, bent) */
    (void)bot;
    cv_line(x, y, tx - 12, ty + 5, ux_mix(T_BG, tc, 55));
    cv_line(tx - 12, ty + 5, tx, ty + 5, ux_mix(T_BG, tc, 55));
    hud_tag(tx, ty, tg, (c % 6u) >= 4u && !off ? 0xFFFFu : 0x0000u, tc);
}
#endif
/* (V10.7.34) and LIFE (lf 1; life.c): the beings where the sound has them (its swim: agitated loud, calm in silence; its
 * breath their size), and between them who moves whom, a line from the one that moves to the one moved, thicker as it moves
 * it more (its weight x its sound now), a dot near the one moved: (v1.3b6, JIANT FM's) the ring's (each track moved most by
 * the one before it: FILTER STEREO FX), and TIMBRE's exchange between the notes sounding together; all 0: no lines, OFF.
 * Its name large, ON / OFF under it, as FM's */
static int32_t life_wt(uint32_t c, uint32_t j)        /* (v1.3b6) how much j moves c: the ring's or TIMBRE's exchange */
{
    return life.rt && life.prv[c] == j ? 8192 : life.w[c][j];
}
static void graph_eco(uint32_t lf)
{
    uint32_t c, j, links = 0, still = ANIM_OFF() != 0;
    int32_t bx[ECO_N], by[ECO_N], bot = eco_bot(), lo;
    (void)eco_step();                                   /* (the swim, once a frame) */
    (void)bg_energy();                                  /* (the output's level kept as it was read: once a frame) */
    char b[48];
#if FELUCCA_PIXEL
    ob_sphere(bot, still);                             /* (BYTE) ORBIT: the sphere */
#else
    eco_water(bot, still);
#endif
    for (c = 0; c < ECO_N; c++) {
        eco_at(c, &bx[c], &by[c]);                      /* (codex/anim: between its last two steps) */
        bx[c] >>= 4;
        by[c] >>= 4;
#if FELUCCA_PIXEL
        {   /* (BYTE) each on its orbit */
            int32_t x, y;
            ob_orbit(c, ob_ang(c), &x, &y);
            bx[c] = x << 4; by[c] = y << 4;
            continue;
        }
#endif
        if (lf && life.init) {                          /* LIFE may not have received its first audio block yet */
            bx[c] = (12 + ((life.bx[c] * 216) >> 16)) << 4;
            by[c] = (8 + ((life.by[c] * (bot - 16)) >> 16)) << 4;
        }

    }
    for (c = 0, j = 1500; c < ECO_N * ECO_N && lf; c++)   /* (LIFE) the strongest link: the faint ones (a third of it) not
                                                         * drawn, the picture kept readable */
        if (c / ECO_N != c % ECO_N) {
            int32_t st = (life_wt(c / ECO_N, c % ECO_N) * life.en[c % ECO_N]) >> 15;
            j = st / 3 > (int32_t)j ? (uint32_t)(st / 3) : j;
        }
    for (c = 0, lo = (int32_t)j; c < ECO_N && lf && life.on; c++)   /* (LIFE) the lines first, under the beings */
        for (j = 0; j < ECO_N; j++) {
            int32_t st = j == c || eco_off(c) || eco_off(j) ? 0 : (life_wt(c, j) * life.en[j]) >> 15, k;
            uint16_t col = ux_mix(T_THEME, T_ACCENT, st >> 7 < 100 ? st >> 7 : 100);
            if (st < lo)
                continue;
            for (k = 0; k < 3 && st > lo + k * 6000; k++)   /* (1 .. 3 px thick: stronger, thicker) */
#if FELUCCA_PIXEL
                cv_line((bx[j] >> 4) + k, by[j] >> 4, (bx[c] >> 4) + k, by[c] >> 4, col);   /* (pixel lines) */
#else
                og_line(bx[j] + k * 16, by[j], bx[c] + k * 16, by[c], col);
#endif
            links++;
            cv_rect(((bx[c] * 3 + bx[j]) >> 6) - 1, ((by[c] * 3 + by[j]) >> 6) - 1, 3, 3, col);   /* (a dot near the one
                                                         * moved: which way) */
        }
    for (c = 0; c < ECO_N; c++) {
        int32_t r = lf ? eco.r[c] * (256 + life.breath[c] / 1024) / 256 : eco.r[c], rad = r >> 4, px = bx[c] >> 4,
                py = by[c] >> 4, ny;
        char num[2] = {(char)('1' + c), 0};
#if FELUCCA_PIXEL
        (void)r; (void)rad; (void)ny; (void)num;
        ob_sat(c, px, py, bot);
        if (0)
#else
        eco_being(c, bx[c], by[c], r);
        ny = clamp(py + rad / 2 + 4, 4, bot);
        if (px < 150 || ny < bot - 30)                  /* (V10.7.33: not under the tempo's corner) */
#endif
            cv_text_in(px - 30, ny, 60, &AF_S, num, c == song.sel ? T_THEME : eco_off(c) ? T_DIM : T_TEXT, T_SURF);
    }
    if (lf) {                                           /* (LIFE) its state, the lines counted */
        page_big("LIFE", life.on ? "ON" : "OFF");       /* (bigtext, as JIANT FM V10.8.64) its name large, its state under */
        fmt_int(b, (int32_t)links);
        str_cat(b, links == 1u ? " LINK" : " LINKS", 7);
    } else if (ui.hot_t && ui.hot_col < 4u) {           /* MACROS: a macro turned, where it goes ("M2 T1 CUT+40 T3 ..",
                                                         * the MACRO layer's list); else the routes counted; LATCH */
        b[0] = 'M';
        b[1] = (char)('1' + ui.hot_col);
        b[2] = ' ';
        if (!macro_routes(ui.hot_col, b + 3, sizeof b - 3u))
            str_cpy(b + 3, "NO ROUTE", sizeof b - 3u);
    } else {
        fmt_int(b, (int32_t)routes_count());
        str_cat(b, " ROUTES", 8);
    }
    if (!lf)
        page_big("MACROS", b);                          /* (bigtext) its name large, the routes (a macro turned: where it
                                                         * goes) under */
    if (lf)
        cv_text_r(234, 2, &AF_X, b, links ? T_ACCENT : T_DIM, T_SURF);
    else
        cv_text_r(234, 2, &AF_X, mac_latch ? "LATCH" : "HOLD LFO", mac_latch ? T_ACCENT : T_TEXT, T_SURF);
    fmt_int(b, song.g[G_BPM]);                          /* (V10.7.33, the owner) the tempo large: HOME held + PRESETS */
#if FELUCCA_PIXEL
    cv_text_r(210, bot - 14, &AF_L, b, ui.bpm_t ? T_ACCENT : T_TEXT, T_SURF);
    cv_text_r(234, bot + 2, &AF_X, "BPM", T_TEXT, T_SURF);
#else
    cv_text_r(210, bot - 22, &AF_L, b, ui.bpm_t ? T_ACCENT : T_TEXT, T_SURF);
    cv_text_r(234, bot - 2, &AF_X, "BPM", T_TEXT, T_SURF);
#endif
}
/* (V10.7.34, the owner) TRACKS: each track playing (TRACKS 4: four) a lane, one under another, its pattern as a
 * timeline: its steps in their notes' heat (lz_note, as the roll's and the bars'; a kit's hits, or a step of hits
 * alone, a block the lane's height), the step playing an ACCENT line (each lane its own step: one line down the lanes when their lengths agree), its
 * number and engine at the left. A lane glows and its meter rises with its level (eco.en: MACROS' reading of the peaks,
 * eco_step); muted, or out of GLO's solo, dim; a solo held framed ACCENT, the selected one THEME. Mute and solo are GLO's
 * keys, as on MIXER (its help line at the foot) */
static int tk_off(uint32_t c) { return eco_off(c) || (perf_solo && !((perf_solo >> c) & 1u)); }
static const char *help_find(uint32_t k);               /* (ui_draw.c) */
/* what TRACKS shows changed: the mutes, the solo, the selection, the selected track's steps and length (SEQ held's tools
 * and knobs); playing or sounding (a level not yet fallen): every other frame, as MACROS */
static uint32_t tracks_sig(void)
{
    uint32_t c, h = perf_solo * 977u + song.sel * 31u + trk_live + (uint32_t)TSEL->p[P_SLEN] * 7919u, live = song.playing;
    for (c = 0; c < NTRK; c++) {
        live |= trk[c].peak > 0 || eco.en[c] > 3;
        h += (uint32_t)trk[c].p[P_MUTE] << (c + 20u);
    }
    return (h ^ steps_hash(TSEL)) + (live ? anim_fr / 2u * 2654435761u : 0u);
}
static __attribute__((noinline)) void graph_tracks(void)
{
    uint32_t n = trk_live ? trk_live : 1u, c, i;
    int32_t rh = ((int32_t)graph_h() - 22) / (int32_t)n;
    (void)eco_step();                                   /* (the levels, once a frame) */
    for (c = 0; c < n; c++) {
        const track_t *t = &trk[c];
        uint32_t len = (uint32_t)clamp(t->p[P_SLEN], 1, NSTEP), ph = song.playing ? seq_src(t, t->seq_idx) : NSTEP;
        int32_t y = 2 + (int32_t)c * rh, h = rh - 3, nh = h - 6, en = eco.en[c], lo, hi, dr = drum_track(t),
                ty = y + (h - 9) / 2, sw = 164 / (int32_t)len;
        int off = tk_off(c), so = (perf_solo >> c) & 1u, sel = c == song.sel;
        uint16_t hc = heat_col(48 + en * 200 / 256);
        char b[3] = {'T', (char)('1' + c), 0};
        card_line(66, y, 170, h, 3, so ? T_ACCENT : sel ? T_THEME : off ? T_DIM : T_RAISE, 1 + (sel | so));
        if (!off && en > 3) {                           /* (its level: the lane glows, the meter at its left rises) */
            cv_rect(68, y + 2, 166, h - 4, ux_mix(T_BG, hc, en * 30 / 256));
            cv_rect(62, y + h - 1 - (h - 1) * en / 256, 2, (h - 1) * en / 256 + 1, hc);
        }
        cv_text(4, ty, &AF_X, b, off ? T_DIM : sel ? TRK_COL[c % 6u] : ux_mix(T_BG, TRK_COL[c % 6u], 70));
        cv_clip_text(19, ty, &AF_X, ENGINES[trk_eng(t)]->name, off ? T_DIM : T_TEXT, T_SURF, 42);
        pat_range(t, &lo, &hi);
        for (i = 0; i < len; i++) {                     /* (a note its pitch's height and heat; a kit's hit the lane's) */
            const step_t *st = &seq_steps(t)[i];
            int bk = dr || !st->n;
            if (step_on(st))
                cv_rect(69 + (int32_t)i * 164 / (int32_t)len, bk ? y + 3 : y + 1 + nh - ((int32_t)st->note[0] - lo) * (nh - 2) / (hi - lo),
                        sw > 2 ? sw - 1 : 1, bk ? nh : 2,
                        off ? T_DIM : lz_note(st, (st->flags & SF_ACCENT) != 0u, bk ? -1 : st->note[0]));
        }
        if (ph < len)                                   /* the playhead */
            cv_rect(69 + (int32_t)ph * 164 / (int32_t)len, y + 2, 1, h - 4, off ? T_DIM : T_ACCENT);
        if (ott_v[c][OT_DEPTH]) {                       /* (BYTE ott) its OTT on: a tag at the lane's end */
            cv_text(214, ty, &AF_X, "OTT", off ? T_DIM : HUD_YE);
        }
    }
    cv_clip_text(4, (int32_t)graph_h() - 14, &AF_X, help_find(254u), T_TEXT, T_SURF, 232);   /* (the help line's words) */
}
/* (V10.7.24) HOME's panel: MACROS the beings (graph_eco), SCOPE the mix's oscilloscope over the whole panel (ui_graph.c
 * graph_scope, as hot as it is loud); (V10.7.34) LIFE graph_eco's, TRACKS its lanes */
#if !FELUCCA_VIS
/* (v14j, the owner) HOME > EYES, in VIS's place: three of BYTE's own pictures in turn, a new one every 2 bars while the
 * song plays (every ~8 s stopped): HOME's globe (the tracks its satellites, each as loud as it sounds), WAVE's squares
 * (CENSUS: the first MATH part's formula, else one of the bank's, its time running faster the louder the tracks) and
 * WAVE's orbit (PHASE ORBIT: the first WAVE part's, else one of its tables), both in the heat of the tracks' levels. The knobs: SCOPE's. The main loop's; 2 B of RAM */
static uint8_t ey_bar, ey_ls;
static void graph_eyes(void)
{
    uint32_t c, lv = 0, fix, src;
    int32_t bot = eco_bot(), x, y;
    const track_t *tw = trk;
    const char *sm = 0, *sw = 0;
    gq_work_t *w = ub_ws();
    (void)eco_step();                                   /* (the tracks' levels and orbits, once a frame, as MACROS') */
    if (song.playing) {                                 /* (a bar: the 1/16 click count wrapped) */
        ey_bar = (uint8_t)(ey_bar + (clk_step < ey_ls));
        ey_ls = (uint8_t)clk_step;
    }
    src = (song.playing ? ey_bar >> 1 : anim_fr >> 9) % 3u;
    for (c = 0; c < trk_live; c++) {                    /* (the tracks' levels; the first MATH formula, the first WAVE) */
        const track_t *t = &trk[c];
        lv += eco_off(c) ? 0u : (uint32_t)track_env[c] >> 7;
        if (!sm && ENG_IS_MATH(trk_engp(t))) sm = ub_text(t, &fix);
        if (!sw && trk_engp(t) == &ENG_WAVE && (sw = ub_text(t, &fix)) != 0) tw = t;
    }
    lv = lv > 256u ? 256u : lv;
    if (src && ub_compile(w, src == 1u ? (sm ? sm : fvm_bank(0, 3u)) : sw ? sw : wave_text(40))) {
        uint16_t col = heat_col(60 + (int32_t)lv * 190 / 256);
        if (src == 1u) hud_census(w, 4, bot / 2 - 48, anim_fr * (16u + lv), col);
        else hud_wave(tw, w, 4, 2, 232, bot, col);
        return;
    }
    ob_sphere(bot, 0);                                  /* (the globe, its satellites) */
    for (c = 0; c < ECO_N; c++) { ob_orbit(c, ob_ang(c), &x, &y); ob_sat(c, x, y, bot); }
}
#endif
static void graph_home_lz(void)
{
    if (home_vis())
        return;                                         /* (visgen) VIS: the whole screen (ui_vis.c; behind a dialog: none) */
    if (home_level() == 1u)
        graph_scope(ACC);
    else if (home_level() == 4u)
        graph_tracks();
#if !FELUCCA_VIS
    else if (home_level() == 5u)
        graph_eyes();                                   /* (v14j) EYES */
#endif
    else
        graph_eco(home_level() == 3u);
}
