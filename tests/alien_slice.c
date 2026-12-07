/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Juan Ignacio Antonucci (Juan Jiant) */
/* (v14d, the owner's "nothing sounds like its name") ALIEN's vertical slice on the host: three stations played by the
 * system's own engines (DRUM-W's kit with the SNARE layer, WAVE's factory tables, HIVE's bodies) and ALIEN's choir,
 * through the parts' sends, the FX and the master as a project plays them. A listening prototype: the stations'
 * patterns are written here; inside the ALIEN part they would drive the same voices.
 *   cc -std=gnu99 -O2 -w -Ibuild/gen -Ifirmware/src -Itests tests/alien_slice.c -lm -o build/alien_slice
 *   build/alien_slice breakcore|ambient|choir SEC OUT.raw   (16-bit stereo 44.1 kHz) */
#define UI_TEST_NO_MAIN 1
#include <stdio.h>
static unsigned als_mute;
#define AL_MUTE als_mute
#include "ui_test.c"
#include <math.h>

static FILE *slf;
static void kit06(uint32_t k, int kp, int sweep, int snap, int metal, int lvl);
static void law_part(uint32_t k, int warp, int lvl, int rev, int dly, int pan_);
static void pad_part(uint32_t k, int lvl, int cut_);

static double slclk;                                       /* samples rendered */
static void blocks(uint32_t n)
{
    int32_t o[CTL * 2];
    uint32_t i, k;
    for (k = 0; k < n; k++) {
        host_ticks += CTL * 24000000u / FS;
        if (!(k & 3u)) math_poll();
        if (getenv("SL_NOLEV")) { lev_env = 0; lev_g = 32768; }
        if (getenv("SL_DDBG2") && slclk > 44100 * 12 && slclk < 44100 * 12 + 44100 * 0.4 && !(k & 1u)) fprintf(stderr, "%.0f e1 %d env %d att %u hold %u age %u rel %d\n", slclk, duck_e1, duck_env, duck_att, duck_hold, duck_age, song.g[G_DREL]);
        if (getenv("SL_DDBG") && slclk > 44100 * 4 && slclk < 44100 * 4 + 44100 * 0.3) fprintf(stderr, "%.0f g1 %d e1 %d age %u crv %d duck %d\n", slclk, duck_g1, duck_e1, duck_age, dw_crv[3], song.g[G_DUCK]);   /* (v14h: an element measured as it leaves its part) */
        mix_block(o, CTL);
        for (i = 0; i < 2u * CTL; i++) { int16_t s = (int16_t)clamp(o[i], -32768, 32767); fwrite(&s, 2, 1, slf); }
        slclk += CTL;
    }
}
/* (v14e) the cuts: the whole mix to silence (the references stop dead 5 .. 22 times a minute), the music going on */
static double cut_at[64], cut_len[64];
static uint32_t ncut;
static uint16_t mgain = 4096;
static void cut(double at, double len) { if (ncut < 64u) { cut_at[ncut] = at; cut_len[ncut] = len; ncut++; } }
static void until(double at)
{
    while (slclk + CTL <= at) {
        uint32_t k, c = 0;
        for (k = 0; k < ncut; k++) c |= slclk >= cut_at[k] * FS && slclk < (cut_at[k] + cut_len[k]) * FS;
        song.master_q12 = c ? 0 : mgain;
        if (getenv("SL_SOLO")) mix_skip = (uint8_t)(~(uint32_t)atoi(getenv("SL_SOLO")) & 63u);   /* (v14h: a part alone, the rest rendered, not mixed) */
        blocks(1);
    }
}
static void part(uint32_t k, uint32_t e, uint32_t pi, int lvl, int rev, int dly, int cut)
{
    track_t *t = &trk[k];
    if (e == ENGI_DRUM) { host_drums(t); host_preset(t, ENGI_DRUM, pi); dx_kit_load(pi); } else host_preset(t, e, pi);
    t->p[P_MUTE] = 0; t->p[P_LEVEL] = (int16_t)lvl; t->p[P_REV] = (int16_t)rev; t->p[P_DLY] = (int16_t)dly;
    t->p[P_DIST] = 0; t->p[P_CHOR] = 0;
    if (cut >= 0) t->p[P_FCUT] = (int16_t)cut;
}
static void clean(void)
{
    uint32_t k;
    ui_power_on(); song.sel = 0;
    for (k = 0; k < NTRK; k++) { trk[k].p[P_MUTE] = 1; trk[k].p[P_REV] = trk[k].p[P_DLY] = trk[k].p[P_CHOR] = 0; }
    song.master_q12 = 4096; mgain = 4096; ncut = 0;
    memset(dw_crv, 0, sizeof dw_crv);                    /* (v14h) no CURVE law unless a station sets one */
}
static void on(uint32_t k, int n, int v) { trk_note_on(&trk[k], n, v); }
static void off(uint32_t k, int n) { trk_note_off(&trk[k], n); }
static uint32_t k808;                                    /* (v14f breakcore: the 808 layer's part + 1) */
static uint32_t hh(uint32_t x) { x ^= x >> 16; x *= 0x7FEB352Du; x ^= x >> 15; x *= 0x846CA68Bu; return x ^ (x >> 16); }

/* ---- BREAKCORE: the amen break on DRUM-W's BREAKS kit (the SNARE layer on), chopped; an 808 under it, a pad over */
enum { K = 1, S = 2, G = 4, H = 8, O = 16, T = 32, R = 64 };   /* kick snare ghost hat open-hat tom rim */
static const uint8_t AMEN[32] = {K | H, H, K | H, H, S | H, H, H, S | G,  H, S | G, K | H, K, S | H, H, H, S | G,
                                 K | H, H, K | H, H, S | H, H, H, S | G,  H, S | G, K | H, H, G | H, S, O, S | G};
static void drum(uint32_t m, int pit, int vs)
{
    trk[0].pfx_pit = (int16_t)pit;
    if ((m & K) && getenv("SL_KLOG")) fprintf(stderr, "K %.0f\n", slclk);
    if (m & K) { off(0, 36); on(0, 36, 118); if (k808) { off(k808 - 1u, 28); on(k808 - 1u, 28, 120); } }
    if (m & S) { off(0, 38); on(0, 38, clamp(112 + vs, 30, 127)); }
    if (m & G) { off(0, 38); on(0, 38, 46); }
    if (m & H) { off(0, 42); on(0, 42, 58 + (int)(hh((uint32_t)slclk) % 20u)); }
    if (m & O) { off(0, 46); on(0, 46, 70); }
    if (m & T) { off(0, 45); on(0, 45, 100); }
    if (m & R) { off(0, 37); on(0, 37, 80); }
}
static void breakcore(double sec)
{
    static const int ROOT[4] = {29, 25, 32, 27};         /* F Db Ab Eb (the 808's, an octave under the kit) */
    static const int PAD[4][4] = {{53, 56, 60, 65}, {49, 53, 56, 60}, {51, 56, 60, 63}, {51, 55, 58, 63}};
    const double bpm = 174, st = FS * 60.0 / bpm / 4.0;
    uint32_t s, total = (uint32_t)(sec * FS / st), u, pk = 99;
    clean();
    part(0, ENGI_DRUM, 8, 108, 8, 0, -1);                                      /* BREAKS (the SNARE layer the kit's: BODY 58 WIRES 66) */
    part(1, ENGI_WAVE, 11, 112, 0, 0, -1);               /* 808 BOOM */
    part(2, ENGI_WAVE, 14, 46, 70, 0, 52);               /* MORPH PAD, dark, in the room */
    part(3, ENGI_WAVE, 7, 52, 60, 40, 70);               /* FORMANT: the vocal chop */
    trk[1].p[P_VOICE] = V_LEGATO;
    for (s = 0; s < total; s++) {
        uint32_t bar = s / 16u, ph = s % 32u, unit = s / 32u, m = AMEN[ph], chopped = bar >= 10u && bar < 30u, pos = s % 128u;
        int pit = 0, vs = 0;
        until(s * st);
        if (bar < 2u) m = 0;                             /* the pad and the sub first */
        else if (bar >= 10u && bar < 12u) m = (ph % 8u == 0u) ? K : 0;   /* the breakdown: a kick, the chop over the pad */
        else if (chopped) {
            uint32_t sl = ph / 4u, hsh = hh(unit * 7919u + 3u), src = (hsh >> (sl * 3u)) & 7u;
            static const uint8_t PERM[8][8] = {{0, 1, 2, 3, 4, 5, 6, 7}, {0, 1, 0, 3, 4, 5, 4, 7}, {0, 2, 1, 3, 6, 5, 2, 7},
                                               {0, 1, 2, 2, 4, 1, 6, 6}, {4, 1, 2, 3, 0, 5, 6, 3}, {0, 0, 2, 3, 4, 4, 2, 7},
                                               {0, 3, 2, 1, 4, 7, 6, 5}, {0, 1, 6, 3, 4, 1, 2, 7}};
            m = AMEN[PERM[(hsh >> 24) & 7u][sl] * 4u + ph % 4u];
            if (pos >= 120u) {                           /* the phrase's end: a snare roll, 32nds, rising */
                m = S; vs = -60 + (int)(pos - 120u) * 9; pit = ((int)(pos - 120u) - 6) * 16;
            } else if ((src == 5u || src == 6u) && (ph % 4u) == 0u && (m & S)) { pit = -16 * 7; }   /* a pitched-down hit */
            if (src == 3u && ph % 8u == 4u) {           /* a stutter: the slice's first hit again in 32nds */
                drum(m, pit, vs); until(s * st + st / 2); drum(m & (K | S) ? m & (K | S) : S, pit, vs - 30); m = 0;
            }
        }
        if (m) drum(m, pit, vs);
        if (pos >= 120u && chopped) { until(s * st + st / 2); drum(S, pit + 8, vs + 4); }   /* (the roll's 32nds) */
        if (s % 32u == 0u) {                             /* every two bars: the 808 and the pad move */
            uint32_t c = (unit) % 4u, k;
            if (pk != 99u) { off(1, ROOT[pk]); for (k = 0; k < 4u; k++) off(2, PAD[pk][k]); }
            on(1, ROOT[c], 120);
            for (k = 0; k < 4u; k++) on(2, PAD[c][k], 70);
            pk = c;
        } else if (bar >= 2u && (s % 32u == 10u || s % 32u == 26u) && !(bar >= 10u && bar < 12u)) {
            off(1, ROOT[pk]); on(1, ROOT[pk] + (s % 32u == 26u ? 12 : 0), 110);   /* (the 808 re-struck with the kick) */
        }
        if (bar >= 10u && bar < 12u && (s % 8u == 3u || s % 16u == 14u)) {   /* the vocal chop: short formant stabs */
            int n = PAD[pk][(s / 8u) % 4u] + 12;
            on(3, n, 90); until(s * st + st * 0.8); off(3, n);
        }
    }
    until(total * st + FS);
}

/* ---- AMBIENT DRONE: HIVE's bowed cello and abyss under WAVE's sweep pad, low-passed, a long room; a distant formant */
static void ambient(double sec)
{
    static const int DR[3][2] = {{38, 45}, {36, 43}, {34, 41}}, PD[3][4] = {{50, 57, 60, 64}, {48, 55, 59, 62}, {46, 53, 57, 62}};
    uint32_t c, k, prev = 99;
    double at;
    clean();
    part(0, ENGI_HIVE, 5, 104, 70, 0, 90);               /* ARCO, bowed (v1.4.4: CHELO's place) */
    part(1, ENGI_WAVE, 13, 100, 90, 0, 80);              /* SWEEP PAD */
    part(2, ENGI_HIVE, 3, 84, 90, 0, 70);                /* VIDRIO (v1.4.4: ABISMO's place) */
    part(3, ENGI_WAVE, 7, 70, 110, 50, 72);              /* FORMANT, far */
    for (k = 0; k < NTRK; k++) trk[k].p[P_SUS] = 127;
    for (c = 0, at = 0; at < sec - 4.0; c++, at += 10.0) {
        uint32_t i = c % 3u;
        until(at * FS);
        if (prev != 99u) { off(0, DR[prev][0]); off(2, DR[prev][1] - 12); for (k = 0; k < 4u; k++) off(1, PD[prev][k]); }
        on(0, DR[i][0], 96); on(2, DR[i][1] - 12, 100);
        for (k = 0; k < 4u; k++) on(1, PD[i][k], 64);
        if (c % 2u == 1u) { until((at + 4.0) * FS); on(3, PD[i][2] + 12, 60); until((at + 6.5) * FS); off(3, PD[i][2] + 12); }
        prev = i;
    }
    until(sec * FS - 3.0 * FS);
    off(0, DR[prev][0]); off(2, DR[prev][1] - 12); for (k = 0; k < 4u; k++) off(1, PD[prev][k]);
    until(sec * FS);
}

/* ---- CHOIR: ALIEN's choir alone (every section a chorus, the choir on), over HIVE's tanpura, in the room */
static void choir(double sec, uint32_t dial)
{
    uint32_t k;
    clean();
    select_engine(ENGI_ALIEN); frame();
    trk[0].p[P_MUTE] = 0;
    trk[0].p[P_E0] = (int16_t)((int)dial - 128); trk[0].p[P_E1] = 30; trk[0].p[P_E3] = 120; trk[0].p[P_E7] = 100;
    trk[0].p[P_REV] = 70;
    {   /* (v1.4.7: the radio's song sets the project's FX, eng_alien.c al_fx_f; this reference keeps power-on's) */
        int16_t g0[G_COUNT];
        memcpy(g0, song.g, sizeof g0);
        math_poll(); blocks(8);
        memcpy(song.g, g0, sizeof g0); fx_gt[0] = fx_gt[1] = 0;
    }
    for (k = 0; k < al_rt[0].g.nsec; k++) al_rt[0].g.form[k] = (uint8_t)((al_rt[0].g.form[k] & ~15u) | SE_CHORUS);
    al_rt[0].g.fl2 |= F2_CHOIR;
    als_mute = 1u | 2u | 4u | 8u;                         /* (the choir and the voice: S) */
    part(1, ENGI_HIVE, 5, 60, 60, 0, 50);                /* ARCO, a drone under it (v1.4.4: TANPURA's place) */
    trk[1].p[P_SUS] = 127;
    on(1, 36 + (int)al_rt[0].g.root % 12, 80);
    if (getenv("SL_DBG")) { trk[1].p[P_MUTE] = 1; for (k = 0; k < 40u; k++) { until(slclk + FS); al_ch_t *c = &AL_CH(&al_rx(al_rt[0].rx ? al_rt[0].rx - 1u : 0u)); printf("t %u rx %u n %u env %d tenv %d inc %u sec %u lay %x\n", k, al_rt[0].rx, c->n, c->env, c->tenv, c->inc[0], al_rx(0).sec, al_rx(0).lay); } }
    until(sec * FS);
}

/* ======== v14e: the four stations rebuilt against the owner's references (alien_design/ref_analysis.md) ======== */
static void pan(uint32_t k, int p) { trk[k].p[P_PAN] = (int16_t)p; }
static void hit(uint32_t lane, int v) { static const uint8_t N[8] = {36, 38, 39, 42, 46, 45, 37, 56}; if (!lane && getenv("SL_KLOG")) fprintf(stderr, "K %.0f\n", slclk); off(0, N[lane]); on(0, N[lane], clamp(v, 1, 127)); }
static void note(uint32_t k, int *held, int n, int v) { if (*held >= 0) off(k, *held); if (n >= 0) on(k, n, v); *held = n; }

/* (v14f) the kicks, as measured on the references (ref_analysis.md "Kicks"): DRUM-W's kick lane set per station;
 * breakcore's a punchy click over a deep 808 layer (WAVE 808 BOOM on part 5, E1, struck with it) */
static void kick_lane(int pitch, int pmod, int decay, int noise)
{
    dx_lane_t *L = &dx_kit[DV_KICK];
    L->a[DXP_PITCH] = L->b[DXP_PITCH] = (uint8_t)pitch; L->a[DXP_PMOD] = L->b[DXP_PMOD] = (uint8_t)pmod;
    L->a[DXP_DECAY] = L->b[DXP_DECAY] = (uint8_t)decay; L->a[DXP_NOISE] = L->b[DXP_NOISE] = (uint8_t)noise;
}
static int kclick[3] = {8, 0, 0}, kdrive[3] = {0, 80, 0};   /* (v14g: the KICK page's CLICK and DRIVE per station) */
static void kick_kd(uint32_t w) { uint8_t k[2]; k[0] = (uint8_t)(getenv("SL_V14F") ? 0 : kclick[w]); k[1] = (uint8_t)(getenv("SL_V14F") ? 0 : kdrive[w]); dw_kck_set(k); }
static void kick_sweep(int pitch, int len, int drive)   /* (v14h) one swept sine (CURVE's SWEEP), no layer, no CLICK */
{
    uint8_t c[4] = {(uint8_t)len, 0, 0, 0}, k[2] = {0, (uint8_t)drive};
    kick_lane(pitch, 0, 90, 0); dw_crv_set(c); dw_kck_set(k);
}
static void kick_breakcore(void)
{
    if (!getenv("SL_V14G")) { uint8_t k[2] = {0, 0}; kick_lane(8, 24, 100, 70); dw_kck_set(k); k808 = 0; return; }   /* (v14h: the pad
                                                         * itself one sine now: long, low, its own click; no 808 layer, no CLICK
                                                         * chirp: no second tone beating with it) */
    kick_lane(12, 20, 70, 92); part(5, ENGI_WAVE, 11, 127, 0, 0, -1); k808 = 6; kick_kd(0);
}
static void kick_gabber(void) { kick_lane(10, 127, getenv("SL_V14F") ? 66 : 92, getenv("SL_V14F") ? 127 : 0); trk[0].p[P_DIST] = getenv("SL_V14F") ? 60 : 30; kick_kd(1); }
static void kick_idm(void) { kick_lane(18, 30, 50, 110); kick_kd(2); }
static void sidechain(int depth, int rel, uint32_t keep)   /* (the firmware's DUCK: G_DUCK G_DREL; keep: parts left alone) */
{
    song.g[G_DUCK] = (int16_t)depth; song.g[G_DREL] = (int16_t)rel; duck_sk = (uint8_t)keep;
    memset(duck_dp, 0, sizeof duck_dp);
}
static void duck_parts(int rel, const int8_t *dp)        /* (v14g) each part's own depth (-1: none) */ /* (v14h, the long-note rule: a held sub 100, to silence at each kick) */
{
    uint32_t k;
    if (getenv("SL_V14F")) return;
    song.g[G_DUCK] = 0; song.g[G_DREL] = (int16_t)rel; duck_sk = 0;
    for (k = 0; k < NTRK; k++) duck_dp[k] = (uint8_t)(dp[k] < 0 ? 0 : dp[k] + 1);
}

/* BREAKCORE: ~162 BPM, the amen and a half-time break on BREAKS (the SNARE layer), the sub carrying a moving line (an
 * octave's leaps, glides), a reese over it, sections of very different density, a stop at many phrase ends */
static void breakcore2(double sec)
{
    static const int BL[16] = {32, 44, 39, 27, 35, 47, 30, 42, 32, 37, 44, 25, 35, 30, 39, 34};   /* G# minor, half-bar notes */
    static const uint8_t HALF[16] = {K | H, 0, H, 0, H, 0, H, K, S | H, 0, H, 0, H, K, H, G};
    const double bpm = 162, st = FS * 60.0 / bpm / 4.0;
    uint32_t s, total = (uint32_t)(sec * FS / st);
    int hb = -1, hr = -1, hp[4] = {-1, -1, -1, -1};
    clean(); k808 = 0;
    mgain = 3400;
    part(0, ENGI_DRUM, 8, 127, 12, 0, -1); trk[0].p[P_DXIMG] = 100;
    dx_snd[DV_SNARE] = (uint8_t)(3u << 6 | 22u);
    part(1, ENGI_WAVE, 4, 98, 0, 0, 40); trk[1].p[P_VOICE] = V_LEGATO; trk[1].p[P_GLIDE] = 18;   /* SUB BASS */
    if (getenv("SL_V14E") == 0) { static const int8_t DP[6] = {-1, 100, 50, 50, 40, -1}; kick_breakcore(); sidechain(30, 10, 1u << 5); duck_parts(25, DP); }
    part(2, ENGI_WAVE, 8, 38, 0, 0, 50); trk[2].p[P_VOICE] = V_LEGATO; trk[2].p[P_CHOR] = 40;   /* REESE */
    part(3, ENGI_WAVE, 14, 36, 80, 0, 56); pan(3, -40); trk[3].p[P_CHOR] = 60;   /* MORPH PAD */
    part(4, ENGI_WAVE, 7, 50, 60, 40, 70); pan(4, 25);                  /* FORMANT chops */
    for (s = 0; s < 64u; s++) if (hh(s * 31u + 7u) % 100u < 55u) cut(((s + 1u) * 32u - (hh(s) & 1u ? 4u : 2u)) * st / FS, (hh(s) & 1u ? 4 : 2) * st / FS);
    for (s = 0; s < total; s++) {
        uint32_t bar = s / 16u, ph = s % 32u, sect = bar < 4u ? 0u : bar < 12u ? 1u : bar < 16u ? 2u : bar < 28u ? 3u : 4u, m = 0;
        int pit = 0, vs = 0;
        until(s * st);
        if (sect == 0u || sect == 4u) m = HALF[s % 16u];
        else if (sect == 1u) m = AMEN[ph];
        else if (sect == 2u) m = (s % 16u == 0u) ? K : 0;
        else {
            uint32_t sl = ph / 4u, hsh = hh((s / 32u) * 7919u + 3u);
            static const uint8_t PERM[4][8] = {{0, 1, 0, 3, 4, 5, 4, 7}, {0, 2, 1, 3, 6, 5, 2, 7}, {4, 1, 2, 3, 0, 5, 6, 3}, {0, 0, 2, 3, 4, 4, 2, 7}};
            m = AMEN[PERM[hsh & 3u][sl] * 4u + ph % 4u];
            if (s % 64u >= 56u) { m = S; vs = -50 + (int)(s % 64u - 56u) * 8; pit = ((int)(s % 64u) - 60) * 12; }
            else if (((hsh >> (sl * 2u)) & 3u) == 1u && (m & S)) pit = -16 * 5;
        }
        if (m) drum(m, pit, vs);
        if (sect == 3u && (s % 64u >= 56u || ((hh(s) & 15u) == 3u && (m & (K | S))))) { until(s * st + st / 2); drum(m ? m & (K | S | G) : S, pit, vs - 20); }
        if (s % 8u == 0u) {                               /* the sub's line, half a bar a note; the reese with it */
            int n = BL[(s / 8u) % 16u];
            note(1, &hb, sect == 2u ? -1 : n - 12 * (n > 40), 127);
            note(2, &hr, sect == 3u ? n + 12 : -1, 90);
        }
        if (s % 64u == 0u) {                              /* the pad: G#m, E, B, F# over four bars */
            static const int PC[4][4] = {{56, 59, 63, 68}, {52, 56, 59, 64}, {54, 59, 63, 66}, {54, 58, 61, 66}};
            uint32_t c = (s / 64u) % 4u, k;
            for (k = 0; k < 4u; k++) note(3, &hp[k], sect == 1u ? -1 : PC[c][k], 70);
        }
        if (sect == 2u && (s % 8u == 3u || s % 16u == 14u)) { int n = 68 + (int)(hh(s) % 3u) * 3; on(4, n, 92); until(s * st + st * 0.7); off(4, n); }
    }
    until(total * st + FS / 2);
}

/* GABBER: 180 BPM, a long distorted kick on every beat (INDUSTRIAL's kick, its decay long, the part's DIST high), the
 * open hat on the off-beats, a supersaw riff; the first 8 s low-passed (no low end), long stops */
static void gabber2(double sec)
{
    static const int RIFF[16] = {56, -1, 56, 59, -1, 56, 63, -1, 56, -1, 61, 59, -1, 56, 54, -1};
    const double bpm = 180, st = FS * 60.0 / bpm / 4.0;
    uint32_t s, total = (uint32_t)(sec * FS / st), l;
    int hr = -1;
    clean();
    mgain = 1500;
    if (getenv("SL_V14E")) { part(0, ENGI_DRUM, 4, 104, 6, 0, 20); trk[0].p[P_DIST] = 80; }
    else { static const int8_t DP[6] = {-1, 60, 100, -1, -1, -1}; part(0, ENGI_DRUM, 1, 116, 6, 0, 20); kick_gabber(); sidechain(40, 0, 0); duck_parts(15, DP); }
    part(2, ENGI_WAVE, 4, 127, 0, 0, -1);                /* SUB BASS under the kick */
    if (getenv("SL_V14E")) for (l = 0; l < 2u; l++) { dx_kit[DV_KICK].a[DXP_DECAY] = dx_kit[DV_KICK].b[DXP_DECAY] = 96; dx_kit[DV_KICK].a[DXP_PITCH] = dx_kit[DV_KICK].b[DXP_PITCH] = 6; }
    part(1, ENGI_WAVE, 17, 84, 30, 0, 127); trk[1].p[P_VOICE] = V_LEGATO; trk[1].p[P_DIST] = 60;   /* SUPERSAW */
    cut(24.6, 0.8); cut(32.0, 0.5); cut(40.4, 1.9); cut(50.2, 0.6);
    for (s = 0; s < total; s++) {
        double t = s * st / FS;
        uint32_t beat = s % 4u == 0u, sect = t < 8.5 ? 0u : t < 24.0 ? 1u : t < 33.0 ? 2u : 3u;
        until(s * st);
        trk[0].p[P_FCUT] = (int16_t)(sect ? 127 : 20 + (int)(t * 6));
        if (beat) hit(0, 124);
        if (s % 64u == 0u) { off(2, 33); off(2, 32); if (sect && sect != 2u) on(2, getenv("SL_V14E") ? 32 : 33, 127); }   /* (v14f: A, the kick's tail) */
        if (s % 4u == 2u && sect) hit(4, 104);
        if (sect >= 2u && s % 8u == 4u) hit(2, 100);
        if (sect == 3u && s % 32u >= 28u) hit(1, 70 + (int)(s % 4u) * 15);   /* (a roll into the next phrase) */
        if (sect != 2u && RIFF[s % 16u] >= 0) note(1, &hr, RIFF[s % 16u] + (s % 64u >= 32u ? 2 : 0), 100);
        else if (RIFF[s % 16u] < 0 || sect == 2u) note(1, &hr, -1, 0);
    }
    until(total * st + FS / 2);
}

/* IDM: ~82 BPM (16ths at 164), broken beats with ghosts and 32nd/64th ratchets on a 909, an acid line moving, FM bell
 * fragments through the delay, glass chords in some sections; sections of very different weight; many stops */
static void idm2(double sec)
{
    static const int AB[8] = {45, 48, 43, 52, 41, 47, 45, 40};   /* A minor */
    const double bpm = 82, st = FS * 60.0 / bpm / 4.0;
    uint32_t s, total = (uint32_t)(sec * FS / st);
    int ha = -1, hbl = -1, hp[3] = {-1, -1, -1};
    clean();
    mgain = 6800;
    part(0, ENGI_DRUM, 1, 112, 14, 6, -1); pan(0, -10);  /* 909 CLUB */
    if (!getenv("SL_V14E")) { static const int8_t DP[6] = {-1, 80, 50, 70, -1, -1}; kick_idm(); sidechain(30, 8, 0); duck_parts(37, DP); }
    part(1, ENGI_WAVE, 9, 92, 0, 0, 70); trk[1].p[P_VOICE] = V_LEGATO; trk[1].p[P_GLIDE] = 10;   /* ACID BASS */
    part(2, ENGI_WAVE, 6, 60, 40, 60, 90); pan(2, 55);   /* FM BELL */
    part(3, ENGI_WAVE, 15, 52, 90, 0, 64); pan(3, -55); trk[3].p[P_CHOR] = 70;   /* GLASS PAD */
    for (s = 0; s < 40u; s++) if (hh(s * 13u + 1u) % 100u < 50u) { double at = (s + 1u) * 1.25 - 0.3 - (hh(s) % 5u) * 0.1; cut(at, 0.25 + (hh(s + 9u) % 6u) * 0.1); }
    for (s = 0; s < total; s++) {
        uint32_t bar = s / 16u, sect = (bar / 4u) % 3u, h = hh(s * 2654435761u ^ bar * 97u), k;
        until(s * st);
        if (s % 32u == 0u) { static const int PC[3][3] = {{57, 60, 64}, {55, 59, 62}, {53, 57, 60}}; for (k = 0; k < 3u; k++) note(3, &hp[k], sect == 0u ? -1 : PC[(s / 32u) % 3u][k], 64); }
        if (sect == 1u && bar % 4u < 3u) {             /* (the quiet section: the bell and the pad alone, far) */
            if ((h >> 12) % 4u == 0u) note(2, &hbl, 69 + (int)((h >> 16) % 5u) * 3, 96);
            continue;
        }
        if (s % 16u == 0u || (s % 16u == 10u && sect != 1u) || (h % 9u == 0u && sect == 2u)) hit(0, 120);
        if (s % 16u == 8u || (s % 16u == 14u && sect == 2u)) hit(1, 116);
        else if (h % 5u == 0u) hit(1, 34 + (int)(h % 20u));   /* ghosts */
        if (sect != 1u && (s % 2u == 0u || h % 3u == 0u)) hit(3, 40 + (int)(h % 40u));
        if (h % 11u == 0u || (sect == 2u && s % 16u == 15u)) {   /* ratchets: 3 or 7 hits inside the step (32nds / 64ths) */
            uint32_t r = h % 4u ? 3u : 5u, j;
            for (j = 1; j <= r; j++) { until(s * st + st * j / (r + 1u)); hit(h % 4u ? 6 : 1, 50 + (int)j * 8); }
        }
        if (s % 2u == 0u && sect != 1u) note(1, &ha, (h % 3u) ? AB[(s / 8u + (h >> 8) % 3u) % 8u] - 12 + (int)((h >> 4) % 2u) * 12 : -1, 100);
        if (sect == 1u && s % 4u == 0u) note(1, &ha, AB[(s / 16u) % 8u] - 12, 110);
        if ((h >> 12) % 7u == 0u) { note(2, &hbl, 69 + (int)((h >> 16) % 5u) * 3, 80); }
        (void)k;
    }
    until(total * st + FS / 2);
}

/* DRONE AMBIENT: E minor; HIVE's cello and the fifths drone wide apart, glass pad in chorus and a long room, a sub E
 * from 40 s on (the second part), a far formant; quiet (-20 LUFS), its silences */
static void drone2(double sec)
{
    static const int CH[4][4] = {{52, 55, 59, 64}, {48, 55, 59, 64}, {45, 52, 57, 60}, {47, 54, 59, 62}};
    uint32_t c, k;
    int hc = -1, hq = -1, hs = -1, hp[4] = {-1, -1, -1, -1};
    double at;
    clean();
    mgain = 2300;
    part(0, ENGI_HIVE, 5, 100, 40, 0, 96); pan(0, -64); trk[0].p[P_CHOR] = 80;   /* ARCO (v1.4.4: CHELO's place) */
    part(1, ENGI_HIVE, 3, 96, 40, 0, 100); pan(1, 63); trk[1].p[P_CHOR] = 80;    /* VIDRIO (v1.4.4: DRONE QUINTA's) */
    part(2, ENGI_WAVE, 15, 70, 110, 0, 84); trk[2].p[P_CHOR] = 70;   /* GLASS PAD */
    part(3, ENGI_WAVE, 4, 110, 10, 0, -1);                /* SUB BASS */
    part(4, ENGI_WAVE, 7, 56, 120, 60, 72); pan(4, -30);   /* FORMANT, far */
    for (k = 0; k < NTRK; k++) trk[k].p[P_SUS] = 127;
    if (!getenv("SL_V14H")) {                              /* (v14i, the owner: the drone's width) ref02's: every tonal part into
                                                         * a delay whose right echo is half the left's, fed back, and the
                                                         * chorus wide (L / R corr 0.39, the reference 0.29, v14h 0.88); a sine
                                                         * an octave under the chord all along (its 60 - 150 Hz) */
        int dv[6] = {60, 70, 63, 1, 70, 100};
        if (getenv("SL_DW")) sscanf(getenv("SL_DW"), "%d,%d,%d,%d,%d,%d", &dv[0], &dv[1], &dv[2], &dv[3], &dv[4], &dv[5]);
        for (k = 0; k < 5u; k++) { trk[k].p[P_DLY] = (int16_t)(k == 3u ? 0 : dv[0]); trk[k].p[P_CHOR] = (int16_t)(k == 3u ? 0 : dv[1]); }
        song.g[G_CSTER] = (int16_t)dv[2]; song.g[G_DRTIM] = (int16_t)dv[3]; song.g[G_DFDBK] = (int16_t)dv[4]; song.g[G_DTIME] = 0; song.g[G_DMIX] = (int16_t)dv[5];
        law_part(3, 0, getenv("SL_SUBL") ? atoi(getenv("SL_SUBL")) : 70, 0, 0, 0);   /* (the sub a sine, wide its partner) */
        { trk[3].p[P_E0] = 0; trk[3].p[P_SUS] = 127; trk[3].p[P_ATK] = 60; trk[3].p[P_REL] = 90; }
    }
    cut(4.4, 0.25); cut(6.4, 0.5); cut(8.1, 0.7); cut(38.8, 0.8); cut(39.9, 0.4); cut(48.4, 0.3); cut(49.9, 0.6);
    for (c = 0, at = 0; at < sec - 3.0; c++, at += 8.0) {
        uint32_t i = c % 4u;
        until(at * FS);
        note(0, &hc, at < 40.0 ? CH[i][0] - 12 : -1, 92);
        note(1, &hq, CH[i][1] - 12, 90);
        for (k = 0; k < 4u; k++) note(2, &hp[k], CH[i][k] + (at >= 40.0 ? 12 : 0), 60);
        note(3, &hs, at >= 40.0 || !getenv("SL_V14H") ? (at >= 40.0 ? 28 : CH[i][0] - (getenv("SL_SUBO") ? atoi(getenv("SL_SUBO")) : 12)) : -1, 110);
        if (c % 2u == 1u) { until((at + 3.0) * FS); on(4, CH[i][2] + 12, 60); until((at + 5.5) * FS); off(4, CH[i][2] + 12); }
    }
    until(sec * FS);
}

/* (v14f) our kicks only, one station's after another: breakcore (click + 808), gabber, IDM; 8 hits each, 0.5 s apart */
static void kicks(uint32_t which)
{
    uint32_t w, k;
    clean(); k808 = 0;
    for (w = 0; w < 3u; w++) {
        if (which < 3u && w != which) continue;
        part(0, ENGI_DRUM, w == 2u ? 1u : w == 1u ? 1u : 8u, 116, 0, 0, -1);
        if (getenv("SL_CLICK")) kclick[w] = atoi(getenv("SL_CLICK"));
        if (getenv("SL_DRIVE")) kdrive[w] = atoi(getenv("SL_DRIVE"));
        if (w == 0u) kick_breakcore(); else if (w == 1u) kick_gabber(); else kick_idm();
        for (k = 0; k < 8u; k++) { until(slclk + 0.5 * FS); drum(K, 0, 0); }
        until(slclk + 1.0 * FS);
        if (k808) { trk[k808 - 1u].p[P_MUTE] = 1; k808 = 0; }
        trk[0].p[P_DIST] = 0;
    }
}

/* ======== v14h: the formula references' techniques as the system's own (alien_design/formula_ref_analysis.md) ======== */
/* ref06-style: 87 BPM, the reference's triggers (a 16th grid; the kick each beat, the hats on the three 16ths after it,
 * the second one open, the snare on 2 and 4), its bass line and lead as notes; DRUM-W's CURVE (SWEEP SNAP METAL CUBE)
 * and WAVE's XOR3 / OCT3 laws. el: k s h b l d (kick snare hat bass lead duck) */
static const char R6B[] = "aaaaaaaaaaaaaaa6666666666668888833333333555555556666666666688888";
static const char R6L[] = "aaaahaaff88dd6655555haaff88ddihaaaaahaaff88dd6655555h88aaaaaaaaa";
static const char R6G[] = "0000110101010101000011010101011100001101010101010000110100000000";
static int b36(char c) { return c <= '9' ? c - '0' : (c | 32) - 'a' + 10; }
static int r6_crv[4] = {64, 127, 127, 62};
static void r6_env(void) { if (getenv("SL_CRV")) sscanf(getenv("SL_CRV"), "%d,%d,%d,%d", &r6_crv[0], &r6_crv[1], &r6_crv[2], &r6_crv[3]); }
static void r6_kit(uint32_t k)                           /* part k: DRUM-W, its CURVE laws on, the pads' own off */
{
    dx_lane_t *L = &dx_kit[DV_KICK];
    uint8_t c[4], z[4] = {0, 0, 0, 0};
    uint32_t l;
    part(k, ENGI_DRUM, 0, 120, 0, 0, 127);
    L->a[DXP_PITCH] = L->b[DXP_PITCH] = 7; L->a[DXP_PMOD] = L->b[DXP_PMOD] = 0;   /* (45 Hz: the law's end) */
    for (l = 0; l < 8u; l++) { dx_kit[l].a[DXP_DECAY] = dx_kit[l].b[DXP_DECAY] = l < 5u ? 90 : dx_kit[l].a[DXP_DECAY]; trk[k].p[P_LN0 + l] = l < 2u ? 64 : 90; }   /* (-12 / -6 dB: the reference's balance, under the master) */
    r6_env();
    for (l = 0; l < 4u; l++) c[l] = (uint8_t)r6_crv[l];
    if (getenv("SL_KP")) L->a[DXP_PITCH] = L->b[DXP_PITCH] = (uint8_t)atoi(getenv("SL_KP"));
    dw_snr_set(z); { uint8_t kk[2] = {0, (uint8_t)(getenv("SL_DRIVE") ? atoi(getenv("SL_DRIVE")) : 0)}; dw_kck_set(kk); }
    dw_crv_set(c);
    memset(dx_snd, 0, sizeof dx_snd); memset(dx_lay, 0, sizeof dx_lay);   /* (no pad's own send or layer: the reference's dry) */
}
static void ref06(double sec, const char *el)
{
    const double bpm = 87, st = FS * 60.0 / bpm / 4.0;
    uint32_t s, total = (uint32_t)(sec * FS / st);
    int hb = -1, hl = -1, dk = strchr(el, 'd') != 0;
    clean();
    song.g[G_BPM] = 87; song.g[G_TUNE] = 42; if (getenv("SL_DRY")) song.g[G_PUNCH] = song.g[G_CLIP] = 0;              /* (the reference's 379 Hz A: 0.415 of a semitone over ours) */
    mgain = 4096;
    r6_kit(0);
    part(1, ENGI_WAVE, 0, 100, 0, 0, 127); trk[1].p[P_E2] = WW_XOR3; trk[1].p[P_E3] = 0;
    trk[1].p[P_ATK] = 0; trk[1].p[P_DEC] = 127; trk[1].p[P_SUS] = 127; trk[1].p[P_REL] = 4; trk[1].p[P_VOICE] = V_MONO;
    part(2, ENGI_WAVE, 0, 110, 0, 0, 127); trk[2].p[P_E2] = WW_OCT3; trk[2].p[P_E3] = 0;
    trk[2].p[P_ATK] = 0; trk[2].p[P_DEC] = 127; trk[2].p[P_SUS] = 127; trk[2].p[P_REL] = 4; trk[2].p[P_VOICE] = V_LEGATO; trk[2].p[P_GLIDE] = 0; trk[1].p[P_GLIDE] = 0;
    { uint32_t k; for (k = 1; k < 3u; k++) { { uint32_t q; for (q = 0; q < 12u; q++) trk[k].p[P_M1SRC + q] = 0; } trk[k].p[P_DRIFT] = 0; trk[k].p[P_LD_PIT] = 0; trk[k].p[P_ED_PIT] = 0; trk[k].p[P_ED_FLT] = 0; trk[k].p[P_LD_FLT] = 0; trk[k].p[P_LD_AMP] = 0; trk[k].p[P_DXIMG] = 0; } }
    if (strchr(el, 'x')) {                               /* (the space: the lead into ROOM, DELAY, CHORUS; the 8-tap 4 MB line
                                                          * of the reference is past the device) */
        trk[2].p[P_REV] = 127; trk[2].p[P_DLY] = 90; trk[2].p[P_CHOR] = 80;
        if (getenv("SL_SND")) { int a, b, c; sscanf(getenv("SL_SND"), "%d,%d,%d", &a, &b, &c); trk[2].p[P_REV] = (int16_t)a; trk[2].p[P_DLY] = (int16_t)b; trk[2].p[P_CHOR] = (int16_t)c; }
    }
    if (getenv("SL_LN") && *getenv("SL_LN")) { int a, b, c; sscanf(getenv("SL_LN"), "%d,%d,%d", &a, &b, &c); trk[0].p[P_LN0] = (int16_t)a; trk[0].p[P_LN1] = (int16_t)b; trk[0].p[P_LN3] = trk[0].p[P_LN4] = (int16_t)c; }
    if (getenv("SL_LVL")) { int a, b, c; sscanf(getenv("SL_LVL"), "%d,%d,%d", &a, &b, &c); trk[0].p[P_LEVEL] = (int16_t)a; trk[1].p[P_LEVEL] = (int16_t)b; trk[2].p[P_LEVEL] = (int16_t)c; }
    if (dk) { song.g[G_DUCK] = 100; song.g[G_DREL] = 0; duck_sk = 0; memset(duck_dp, 0, sizeof duck_dp); }
    else { song.g[G_DUCK] = 0; dw_crv[3] = 0; }
    if (!strchr(el, 'b') && !strchr(el, 'B')) trk[1].p[P_MUTE] = 1;
    if (!strchr(el, 'l')) trk[2].p[P_MUTE] = 1;
    for (s = 0; s < total; s++) {
        uint32_t E = s, q = E & 3u;
        until(s * st);
        if (strchr(el, 'k') && q == 0u) hit(0, 127);
        else if (dk && q == 0u) { trk[0].p[P_LN0] = 0; hit(0, 127); }   /* (the duck alone: a silent kick its key) */
        if (strchr(el, 'h') && q) hit(q == 2u ? 4 : 3, 127);
        if (strchr(el, 's') && (E & 7u) == 4u) hit(1, 127);
        { int n = strchr(el, 'B') ? 28 : b36(R6B[E & 63u]) + 18;                 /* (the bass: a note a run of one letter, its 16ths its own) */
          if (n != hb) note(1, &hb, n, 120); }
        if (getenv("SL_DBG") && s == 41u) { uint32_t q; for (q = 0; q < 4u; q++) fprintf(stderr, "mod %u: src %d amt %d dst %d\n", q, trk[2].p[P_M1SRC + q * 3u], trk[2].p[P_M1AMT + q * 3u], trk[2].p[P_M1DST + q * 3u]); fprintf(stderr, "key %d glide %d\n", trk[2].p[P_KEY], trk[2].p[P_GLIDE]); }
        if (getenv("SL_DBG") && s == 40u) fprintf(stderr, "punch %d clip %d glue %d tone %d\n", pnch_eff, clip_eff, dx_glue, dx_tone);
        if (!(E & 1u)) {                                 /* (the lead: its pitch every 8th, struck again only on the gate) */
            int n = b36(R6L[(E / 2u) & 63u]) + 54;
            if (R6G[(E / 2u) & 63u] == '1') { note(2, &hl, -1, 0); note(2, &hl, n, 120); }
            else if (hl >= 0 && n != hl) { on(2, n, 120); off(2, hl); hl = n; }   /* (legato: no new start) */
        }
        if (getenv("SL_DBG") && !(E & 1u) && E < 40u) { uint32_t q; for (q = 0; q < NVOICE; q++) if (trk[2].v[q].active) fprintf(stderr, "E%u n%d v%u note %u p16 %d cur %d gate %u\n", E, hl, q, trk[2].v[q].note, trk[2].v[q].pitch16, trk[2].v[q].pitch_cur, trk[2].v[q].gate); }
    }
    until(total * st);
}
/* ======== v14i: ref01 and ref02 ported element by element (their techniques, our engines; nothing of theirs in the
 * firmware). el: the elements (ref01: a arp + its echo, b bass, h hat, k kick, s snare; ref02: m mel, c chords, b bass,
 * k kick, h hat, s snare, d its half-time duck) ======== */
static const char R1A[] = "6DIK6DIL6DIK4BGI29EG29EG29EG4BGI", R1B[] = "IILLBBEG";
static int r1kpm = 20, r1l[6] = {100, 127, 127, 56, 76, 75}, r1h = 3, r1v[12] = {110, 127, 100, 50, 6, 7, 90, 40, 2, 0, 6, 127};          /* (SL_R1: tuning knobs, the analysis') */
static void ref01(double sec, const char *el)
{
    const double st = FS * 16384.0 / 1.45 / 48000.0 / 2.0;   /* (a 16th: the reference's half step, 127.4 BPM) */
    uint32_t s, total = (uint32_t)(sec * FS / st);
    int ha = -1, hb = -1;
    if (getenv("SL_R1")) sscanf(getenv("SL_R1"), "%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d", &r1v[0], &r1v[1], &r1v[2], &r1v[3], &r1v[4], &r1v[5], &r1v[6], &r1v[7], &r1v[8], &r1v[9], &r1v[10], &r1v[11]);
    clean();
    song.g[G_BPM] = 127; song.g[G_TUNE] = getenv("SL_T0") ? 0 : -12;   /* (its A 218.5 Hz) */
    mgain = 4096; if (getenv("SL_DRY")) song.g[G_PUNCH] = song.g[G_CLIP] = 0;
    if (!getenv("SL_NOKIT")) kit06(0, 0, r1v[2], r1v[9], 0, 120);   /* kick: CURVE SWEEP (the cube-root chirp's family) */
    { dx_lane_t *L = &dx_kit[DV_KICK]; L->a[DXP_PITCH] = L->b[DXP_PITCH] = (uint8_t)r1v[10]; L->a[DXP_DECAY] = L->b[DXP_DECAY] = 110;
      L->a[DXP_PMOD] = L->b[DXP_PMOD] = (uint8_t)(getenv("SL_KPM") ? atoi(getenv("SL_KPM")) : r1kpm); }
    { int hl = 3, hn = 30, hc = 64; if (getenv("SL_HAT")) sscanf(getenv("SL_HAT"), "%d,%d,%d", &hl, &hn, &hc); r1h = hl;
      dx_kit[hl].a[DXP_DECAY] = dx_kit[hl].b[DXP_DECAY] = (uint8_t)r1v[7]; dx_kit[hl].a[DXP_NOISE] = dx_kit[hl].b[DXP_NOISE] = (uint8_t)hn; dx_kit[hl].a[DXP_COLOR] = dx_kit[hl].b[DXP_COLOR] = (uint8_t)hc; }   /* hat: noise, a 16th's (1 - x)^4 */
    dx_kit[r1v[5]].a[DXP_DECAY] = dx_kit[r1v[5]].b[DXP_DECAY] = (uint8_t)r1v[6];   /* snare: the glitch's noise, two 8ths */
    trk[0].p[P_LN0] = 110; trk[0].p[P_LN1] = 60; trk[0].p[P_LN3] = 70;
    law_part(1, 0, 104, 0, getenv("SL_NODLY") ? 0 : 90, 0);   /* arp: two saws +-0.5 % (its stereo detune), the echo a dotted 8th */
    trk[1].p[P_E0] = 4; trk[1].p[P_E1] = 0; trk[1].p[P_E6] = (int16_t)r1v[4]; trk[1].p[P_MORPH] = (int16_t)r1v[8]; trk[1].p[P_DXIMG] = 127;
    trk[1].p[P_DEC] = (int16_t)r1v[0]; trk[1].p[P_SUS] = 0; trk[1].p[P_REL] = 30; trk[1].p[P_FCUT] = (int16_t)r1v[1]; trk[1].p[P_VOICE] = V_MONO;
    song.g[G_DTIME] = 45; song.g[G_DFDBK] = 58; song.g[G_DMIX] = 127; song.g[G_DCOLOR] = 64; song.g[G_DTYPE] = 1;   /* (346 ms; its 1/2 1/3 1/4 taps) */
    law_part(2, 0, 112, 0, 0, 0);                          /* bass: the saw an octave and a sub, swelling over the beat (a duck to
                                                         * silence, its recovery the whole beat), chopped each 16th */
    trk[2].p[P_E0] = 4; trk[2].p[P_E1] = 0; trk[2].p[P_E6] = 6; trk[2].p[P_E7] = (int16_t)r1v[11]; trk[2].p[P_FCUT] = 127; trk[2].p[P_VOICE] = V_MONO;
    trk[2].p[P_LRATE] = -10; trk[2].p[P_LWAVE] = 2; trk[2].p[P_LD_AMP] = (int16_t)r1v[3];
    { int8_t dp[NTRK] = {-1, -1, 100, -1, -1, -1}; duck_parts(r1l[5], dp); }
    dw_crv[3] = 0;
    if (getenv("SL_LV")) sscanf(getenv("SL_LV"), "%d,%d,%d,%d,%d,%d", &r1l[0], &r1l[1], &r1l[2], &r1l[3], &r1l[4], &r1l[5]);
    trk[1].p[P_LEVEL] = (int16_t)r1l[0]; trk[2].p[P_LEVEL] = (int16_t)r1l[1]; trk[0].p[P_LN0] = (int16_t)r1l[2];
    trk[0].p[P_LN0 + r1h] = (int16_t)r1l[3]; trk[0].p[P_LN0 + r1v[5]] = (int16_t)r1l[4];
    if (getenv("SL_LV")) duck_parts(r1l[5], (const int8_t[NTRK]){-1, -1, 100, -1, -1, -1});
    if (!strchr(el, 'a')) trk[1].p[P_MUTE] = 1;
    if (!strchr(el, 'b')) trk[2].p[P_MUTE] = 1;
    for (s = 0; s < total; s++) {
        uint32_t step = s / 2u, half = s & 1u;
        until(s * st);
        if (!half && !(step & 1u) && strchr(el, 'k')) hit(0, 127);
        else if (!half && !(step & 1u) && !getenv("SL_NOKEY")) { trk[0].p[P_LN0] = 0; hit(0, 127); }   /* (the duck's key, silent) */
        if (strchr(el, 'h')) hit((uint32_t)r1h, 110);
        if (!half && (step & 3u) == 2u && strchr(el, 's')) hit((uint32_t)r1v[5], 100);
        if (!half) {
            int n = b36(R1A[step % 32u]) + 51;
            note(1, &ha, n, (step >> 5) & 1u ? 127 : 110);
            if (!(step & 3u)) note(2, &hb, b36(R1B[(step / 4u) & 7u]) + 27, 120);
        }
    }
    until(total * st);
}
/* ref02: 120 BPM, C minor; its time in 8ths (T). Kick a quarter, the hats each 8th, the snare beats 2 and 4 every other
 * bar; the mel, chords and bass ducked half-time ((the 8th's phase)^2 on the even 8ths: the CUBE law, per part); every
 * tonal part into two delays a channel of different lengths (DELAY's R TIME), the drums dry */
static int r2kpm = 40, r2l[8] = {120, 127, 84, 108, 0, 80, 100, 62};  /* (SL_R2: kit, mel, chords, bass levels; kick DRIVE; .. ; CUBE) */
static void ref02(double sec, const char *el)
{
    static const int MEL[16] = {-1, 12, -1, 15, -1, 12, -1, 17, -1, 12, -1, 19, -1, 12, -1, 22};   /* (-1: G, 7 or 8) */
    const double st = FS * 60.0 / 120.0 / 4.0;
    uint32_t s, total = (uint32_t)(sec * FS / st), k;
    int hm = -1, hb = -1, hc[7] = {-1, -1, -1, -1, -1, -1, -1};
    if (getenv("SL_R2")) sscanf(getenv("SL_R2"), "%d,%d,%d,%d,%d,%d,%d,%d", &r2l[0], &r2l[1], &r2l[2], &r2l[3], &r2l[4], &r2l[5], &r2l[6], &r2l[7]);
    clean();
    song.g[G_BPM] = 120; mgain = 4096; if (getenv("SL_DRY")) song.g[G_PUNCH] = song.g[G_CLIP] = 0;
    kit06(0, 7, 90, r2l[5], 127, r2l[0]);
    dx_kit[1].a[DXP_DECAY] = dx_kit[1].b[DXP_DECAY] = (uint8_t)r2l[6];
    trk[0].p[P_LN3] = trk[0].p[P_LN4] = 127;                     /* SWEEP (1000 -> 50 Hz), SNAP, METAL: the reference's own laws */
    { uint8_t kk[2] = {0, (uint8_t)r2l[4]}; dw_kck_set(kk); }   /* (tan(sin): a hard clip) */
    dx_kit[DV_KICK].a[DXP_PMOD] = dx_kit[DV_KICK].b[DXP_PMOD] = (uint8_t)(getenv("SL_KPM") ? atoi(getenv("SL_KPM")) : r2kpm);
    law_part(1, 11, r2l[1], 40, 110, 0);                   /* mel: BITS (its saw crushed to 17 steps), the taps a delay */
    trk[1].p[P_E0] = 11; trk[1].p[P_E1] = 64; trk[1].p[P_E2] = 0; trk[1].p[P_DEC] = 70; trk[1].p[P_SUS] = 40; trk[1].p[P_REL] = 50;
    trk[1].p[P_FCUT] = 100; trk[1].p[P_FRES] = 60; trk[1].p[P_DIST] = 40; trk[1].p[P_VOICE] = V_MONO;
    pad_part(2, r2l[2], 110);                               /* chords: detuned saws (and sines: the table's POS), dark */
    trk[2].p[P_REV] = 40; trk[2].p[P_DLY] = 100; trk[2].p[P_FRES] = 50; trk[2].p[P_DIST] = 40;
    law_part(3, 0, r2l[3], 0, 90, 0);                      /* bass: two saws (C1, C2 detuned), a resonant low-pass */
    trk[3].p[P_E0] = 4; trk[3].p[P_E1] = 0; trk[3].p[P_E6] = 8; trk[3].p[P_E7] = 127; trk[3].p[P_FCUT] = 70; trk[3].p[P_FRES] = 80;
    trk[3].p[P_DIST] = 50; trk[3].p[P_VOICE] = V_MONO;
    song.g[G_DTIME] = 0; song.g[G_DFDBK] = 70; song.g[G_DMIX] = 110; song.g[G_DRTIM] = 4; song.g[G_DTYPE] = 0;   /* (1/4, the right x4/3) */
    { int8_t dp[NTRK] = {-1, 100, 100, 100, -1, -1}; duck_parts(30, dp); }
    dw_crv[3] = (uint8_t)r2l[7];
    for (k = 1; k < 4u; k++) { trk[k].p[P_DLY] = 127; trk[k].p[P_CHOR] = 127; }   /* (the width: the right echo half the
                                                         * left's, the chorus wide: L / R corr 0.25, the reference's 0.16) */
    song.g[G_CSTER] = 63; song.g[G_DRTIM] = 1; song.g[G_DFDBK] = 80;
    if (getenv("SL_WD")) {                                 /* (analysis: the width's knobs) */
        int dl, ch, ping, cst, rt, fb; sscanf(getenv("SL_WD"), "%d,%d,%d,%d,%d,%d", &dl, &ch, &ping, &cst, &rt, &fb);
        for (k = 1; k < 4u; k++) { trk[k].p[P_DLY] = (int16_t)dl; trk[k].p[P_CHOR] = (int16_t)ch; }
        song.g[G_DPING] = (int16_t)ping; song.g[G_CSTER] = (int16_t)cst; song.g[G_DRTIM] = (int16_t)rt; song.g[G_DFDBK] = (int16_t)fb;
    }
    if (!strchr(el, 'm')) trk[1].p[P_MUTE] = 1;
    if (!strchr(el, 'c')) trk[2].p[P_MUTE] = 1;
    if (!strchr(el, 'b')) trk[3].p[P_MUTE] = 1;
    if (!strchr(el, 'd')) { memset(duck_dp, 0, sizeof duck_dp); dw_crv[3] = 0; }
    for (s = 0; s < total; s++) {
        uint32_t T = s / 2u, half = s & 1u, G = (T >> 4) & 1u ? 8u : 7u;
        until(s * st);
        if (!half && !(T & 1u)) { if (strchr(el, 'k')) hit(0, 127); else { trk[0].p[P_LN0] = 0; hit(0, 127); } }
        if (!half && strchr(el, 'h')) hit(3, 120);
        if (!half && (T & 3u) == 2u && strchr(el, 's')) hit(1, 120);
        if (!half) {
            int n = MEL[T & 15u] < 0 ? (int)G : MEL[T & 15u];
            note(1, &hm, 48 + n, 110);
        }
        if (!half && !(T & 15u)) {                         /* (every two bars: the bass, the chord) */
            static const int CT[4] = {3, 3, 5, 7};
            int r = (T >> 4) & 1u ? 8 : 12;
            note(3, &hb, 24 + r, 120);
            for (k = 0; k < 7u; k++) {                    /* (G1 C2 Eb2 under, G2 C3 Eb3, G3 C4 Eb4: its 7 + 2 voices) */
                static const int V[7] = {-1, 36, -2, -13, 48, -14, 60};
                int v = V[k] == -1 ? 19 + (int)G : V[k] == -2 ? 36 + CT[(T >> 2) & 3u] : V[k] == -13 ? 31 + (int)G : V[k] == -14 ? 48 + CT[(T >> 2) & 3u] : V[k];
                note(2, &hc[k], v, 80);
            }
        }
    }
    until(total * st);
}
/* ref03 (a batch): its plucked strings (a noise burst averaged round a short line, a second apart, four strings, one an
 * octave down every 4 s) into two cross-fed lines of R/2 and R/3: HIVE's KOTO strings, DELAY 1/2 s with the right 2/3 */
static int r3v[6] = {1, 100, 40, 25, 100, 0};
static void ref03ks(double sec)
{
    uint32_t s, k;
    int hs[4] = {-1, -1, -1, -1};
    if (getenv("SL_R3")) sscanf(getenv("SL_R3"), "%d,%d,%d,%d,%d,%d", &r3v[0], &r3v[1], &r3v[2], &r3v[3], &r3v[4], &r3v[5]);
    clean();
    song.g[G_BPM] = 120; mgain = 4096; song.g[G_TUNE] = 30;
    for (k = 0; k < 4u; k++) { part(k, ENGI_HIVE, (uint32_t)r3v[0], k == 3u ? 70 : r3v[1], 0, r3v[2], -1); trk[k].p[P_SUS] = 127; }
    song.g[G_DTIME] = 6; song.g[G_DRTIM] = 2; song.g[G_DFDBK] = r3v[3]; song.g[G_DMIX] = r3v[4]; song.g[G_DPING] = (int16_t)r3v[5];   /* (1/2: 1 s .. at 120: R/2; x2/3) */
    song.g[G_DTIME] = 47; song.g[G_DRTIM] = 2;            /* (441 ms ~ R/2, the right x2/3 ~ R/3) */
    for (s = 0; s < (uint32_t)sec * 3u; s++) {             /* (a third of a second a tick: string 0 1 2 in turn) */
        uint32_t q = s % 3u, sec4 = s / 12u;
        until(s * FS / 3.0);
        note(q, &hs[q], (q == 0u ? (sec4 & 1u ? 62 : 60) : q == 1u ? 70 : 63) - 12, 110);
        if (!(s % 12u)) note(3, &hs[3], (sec4 % 3u == 0u ? 48 : sec4 % 3u == 1u ? 45 : 42) - 12, 100);
    }
    until(sec * FS);
}
/* (v14h, the owner: "the kicks with FM sound bad") every factory kit's kick, four hits each, 0.6 s apart, a second
 * between kits (DRUM_PRESETS' order) */
static void kitkicks(void)
{
    uint32_t k, h;
    clean();
    for (k = 0; k < NELEM(DRUM_PRESETS); k++) {
        part(0, ENGI_DRUM, k, 116, 0, 0, 127);
        memset(dx_snd, 0, sizeof dx_snd);
        if (getenv("SL_SWEEP")) { uint8_t c[4] = {64, 0, 0, 0}; dw_crv_set(c); }
        for (h = 0; h < 4u; h++) { until(slclk + 0.6 * FS); hit(0, 120); }
        until(slclk + 1.0 * FS);
    }
}
/* (v14h) an ALIEN station alone (its own composer): DIAL, AL_MUTE from SL_MUTE (1 drums 2 bass 4 chords 8 lead 16 voice) */
static void alien(double sec, uint32_t dial)
{
    clean();
    select_engine(ENGI_ALIEN); frame();
    trk[0].p[P_MUTE] = 0;
    trk[0].p[P_E0] = (int16_t)((int)dial - 128);
    trk[0].p[P_REV] = 0; trk[0].p[P_DLY] = 0; trk[0].p[P_CHOR] = 0;
    if (getenv("SL_ACH")) trk[0].p[P_CHOR] = (int16_t)atoi(getenv("SL_ACH"));
    trk[0].p[P_E5] = 0;                                  /* (DRIFT 0: the station's song again, no zap: one style measured) */
    math_poll(); blocks(8);
    als_mute = getenv("SL_MUTE") ? (unsigned)atoi(getenv("SL_MUTE")) : 0u;
    if (getenv("SL_ALOG")) {                             /* (analysis: the station's flags, its cuts) */
        double t; uint32_t cuts = 0, pc = 0;
        for (t = 0; t < sec; t += 0.01) { until(t * FS); if (al_rt[0].rx) { const al_rx_t *x = &al_rx(al_rt[0].rx - 1u); cuts += x->cut && !pc; pc = x->cut; } }
        fprintf(stderr, "sty %s fl2 %02x hat %u gl %u cuts %u\n", al_sty_name(al_rt[0].g.sty), al_rt[0].g.fl2, al_rt[0].g.hat, al_rt[0].rx ? al_rx(al_rt[0].rx - 1u).gl : 0, cuts);
    }
    until(sec * FS);
}
/* ======== v14h (the owner: "IDM very weak", "breakcore faster, many more cuts"): built from the ref06 ports ======== */
/* a step's events, played in time order (micro-timing: ghosts and rolls off the grid) */
typedef struct { double at; int8_t part, lane; int16_t n, v; } sev_t;
static sev_t sq[96];
static uint32_t nsq;
static void sev(double at, int part, int lane, int n, int v) { if (nsq < 96u) { sq[nsq].at = at; sq[nsq].part = (int8_t)part; sq[nsq].lane = (int8_t)lane; sq[nsq].n = (int16_t)n; sq[nsq].v = (int16_t)v; nsq++; } }
static int held3[NTRK][6];
static void sev_play(void)
{
    uint32_t i, j;
    for (i = 1; i < nsq; i++) for (j = i; j > 0 && sq[j].at < sq[j - 1].at; j--) { sev_t t = sq[j]; sq[j] = sq[j - 1]; sq[j - 1] = t; }
    for (i = 0; i < nsq; i++) {
        until(sq[i].at);
        if (sq[i].lane >= 0) hit((uint32_t)sq[i].lane, sq[i].v);
        else note((uint32_t)sq[i].part, &held3[sq[i].part][-1 - sq[i].lane], sq[i].n, sq[i].v);
    }
    nsq = 0;
}
static double rnd01(uint32_t h) { return (double)(hh(h) & 0xFFFFu) / 65536.0; }
/* the ref06 kit: DRUM-W with CURVE's laws (one swept sine kick, the subtractive snare, the six-square hats) */
static void kit06(uint32_t k, int kp, int sweep, int snap, int metal, int lvl)
{
    uint8_t c[4] = {(uint8_t)sweep, (uint8_t)snap, (uint8_t)metal, 0}, z[4] = {0, 0, 0, 0}, kk[2] = {0, 0};
    uint32_t l;
    part(k, ENGI_DRUM, 0, lvl, 0, 0, 127);
    kick_lane(kp, 0, 90, 0);
    for (l = 1; l < 5u; l++) dx_kit[l].a[DXP_DECAY] = dx_kit[l].b[DXP_DECAY] = 90;
    trk[k].p[P_LN0] = 100; trk[k].p[P_LN1] = 96; trk[k].p[P_LN3] = trk[k].p[P_LN4] = 84;
    dw_snr_set(z); dw_kck_set(kk); dw_crv_set(c);
    memset(dx_snd, 0, sizeof dx_snd); memset(dx_lay, 0, sizeof dx_lay);
}
static void law_part(uint32_t k, int warp, int lvl, int rev, int dly, int pan_)   /* WAVE: XOR3 / OCT3 or a plain saw (warp 0) */
{
    uint32_t q;
    part(k, ENGI_WAVE, 0, lvl, rev, dly, 127);
    trk[k].p[P_E2] = (int16_t)warp; trk[k].p[P_E3] = 0;
    trk[k].p[P_ATK] = 0; trk[k].p[P_DEC] = 127; trk[k].p[P_SUS] = 127; trk[k].p[P_REL] = 8; trk[k].p[P_GLIDE] = 0;
    for (q = 0; q < 12u; q++) trk[k].p[P_M1SRC + q] = 0;
    trk[k].p[P_DRIFT] = 0; trk[k].p[P_LD_PIT] = 0; trk[k].p[P_ED_PIT] = 0; trk[k].p[P_ED_FLT] = 0; trk[k].p[P_DXIMG] = 0;
    pan(k, pan_);
}
static void pad_part(uint32_t k, int lvl, int cut_)   /* a detuned saw chord (ref02's), dark, far: ROOM, CHORUS */
{
    law_part(k, 0, lvl, 118, 30, 0);
    trk[k].p[P_E0] = 4; trk[k].p[P_E1] = 0; trk[k].p[P_E6] = 45;   /* (SAWSQ at POS 0: a saw; three voices +-) */
    trk[k].p[P_ATK] = 70; trk[k].p[P_REL] = 90; trk[k].p[P_FCUT] = (int16_t)cut_; trk[k].p[P_CHOR] = 70;
    trk[k].p[P_VOICE] = V_POLY;
}
/* IDM: ~172 (16ths), A minor; ghosts, ratchets, long extended chords far away, a question and its answer, cuts, glitches
 * under the drums. mask (SL_EL): k drums, p pads, c call-response, b bass, g cuts and glitches (all: "kpcbg") */
static void idm3(double sec)
{
    static const int CH[4][5] = {{57, 60, 64, 67, 71}, {53, 57, 64, 67, 71}, {50, 57, 60, 64, 65}, {52, 57, 59, 62, 64}};   /* Am9 Fmaj9#11 Dm9 E7sus4 */
    static const int SC[7] = {0, 2, 3, 5, 7, 8, 10};   /* A minor */
    const char *el = getenv("SL_EL") ? getenv("SL_EL") : "kpcbg";
    const double bpm = 172, st = FS * 60.0 / bpm / 4.0;
    uint32_t s, total = (uint32_t)(sec * FS / st), k;
    int dk = strchr(el, 'k') != 0, dp = strchr(el, 'p') != 0, dc = strchr(el, 'c') != 0, db = strchr(el, 'b') != 0, dg = strchr(el, 'g') != 0;
    clean(); memset(held3, -1, sizeof held3); nsq = 0;
    song.g[G_BPM] = 172 / 2;
    mgain = getenv("SL_MG") ? atoi(getenv("SL_MG")) : 9000;
    kit06(0, 16, 22, 120, 120, dk ? 118 : 0);
    law_part(1, WW_XOR3, db ? 112 : 0, 0, 0, 0); trk[1].p[P_VOICE] = V_MONO;
    pad_part(2, dp ? 52 : 0, 54); pan(2, -20);
    law_part(3, WW_OCT3, dc ? 64 : 0, 70, 45, -35); trk[3].p[P_VOICE] = V_MONO;   /* the question: high, bit-octave squares */
    law_part(4, 0, dc ? 62 : 0, 80, 55, 40); trk[4].p[P_E0] = 1; trk[4].p[P_E1] = 45; trk[4].p[P_VOICE] = V_MONO;   /* the answer: an FM2 bell, lower */
    trk[4].p[P_DEC] = 70; trk[4].p[P_SUS] = 40;
    { static const int8_t DP[6] = {-1, 75, 45, 30, 30, -1}; sidechain(0, 0, 0); duck_parts(40, DP); }   /* (the long-note rule: the
                                                         * chords a far pad, ducked mildly, slowly; the bass hard) */
    if (dg) for (s = 0; s < 80u; s++) if (hh(s * 977u + 5u) % 100u < 42u) {   /* the cuts: whole-mix stops at phrase edges */
        double at = (s * 8u + 8u - (hh(s) % 3u)) * st / FS * 2.0 - 0.02;
        cut(at, (1 + hh(s + 3u) % 4u) * st / FS);
    }
    for (s = 0; s < total; s++) {
        uint32_t bar = s / 16u, b16 = s % 16u, ph = bar / 8u, sect = ph % 3u, h = hh(s * 2654435761u + 77u);
        double t0 = s * st;
        int dense = sect != 1u, rep = dg && (b16 >= 12u) && (hh(bar * 31u) % 4u == 0u);   /* (a beat repeat at the bar's end) */
        if (dk && dense) {
            uint32_t pat = rep ? (s - 4u) % 16u : b16;   /* (the repeat: the beat before, again) */
            uint32_t hp = hh((s - b16 + pat) * 2654435761u + 77u);
            static const uint8_t KP[16] = {1, 0, 0, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0, 0, 0};
            if (KP[pat] || (hp % 13u == 0u && pat % 2u == 0u)) sev(t0, 0, 0, 0, 118);
            if (pat == 4u || pat == 12u) sev(t0, 0, 1, 0, rep ? 96 : 120);
            else if (hp % 100u < 38u) sev(t0 + (rnd01(hp) - 0.3) * 0.009 * FS, 0, 1, 0, 14 + (int)(hp % 30u));   /* ghosts: quiet, late or early */
            sev(t0 + (pat & 1u ? 0.004 * FS * rnd01(hp >> 3) : 0), 0, pat == 14u && hp % 3u == 0u ? 4 : 3, 0,
                pat % 4u == 0u ? 70 : pat % 2u == 0u ? 46 : 24 + (int)(hp % 18u));   /* hats: the beat loud, the 16ths soft, a swing */
            if (hp % 100u < 30u) sev(t0 + st / 2.0, 0, 3, 0, 18 + (int)(hp % 14u));   /* 32nd hats */
            if (hp % 23u == 0u || (dg && b16 == 15u && bar % 2u)) {   /* ratchets: 64ths, rising or falling */
                uint32_t j, r = hp % 3u ? 4u : 6u, ln = hp % 2u ? 1u : 3u;
                for (j = 1; j < r; j++) sev(t0 + st * j / r, 0, (int)ln, 0, 20 + (int)(j * (hp % 2u ? 14u : 8u)));
            }
        } else if (dk && b16 % 4u == 0u) sev(t0, 0, 3, 0, 26);   /* (the quiet section: a hat ticking) */
        if (db && b16 % 2u == 0u && dense) {             /* the bass: 8ths on the chord's root and fifth, rests, octaves */
            uint32_t c = (bar / 2u) % 4u;
            int n = CH[c][0] - 24 + ((h >> 5) % 4u == 0u ? 7 : 0) + ((h >> 9) % 5u == 0u ? 12 : 0);
            sev(t0, 1, -1, (h % 5u) ? n : -1, 110);
        } else if (db && !dense && b16 == 0u) sev(t0, 1, -1, -1, 0);
        if (dp && s % 32u == 0u) {                       /* the chords: two bars each, long, far */
            uint32_t c = (s / 32u) % 4u;
            for (k = 0; k < 5u; k++) sev(t0 + k * 0.012 * FS, 2, -1 - (int)k, CH[c][k], 64);
        }
        if (dc && s % 32u == 0u) {                       /* the call (bar 1, high, open: ends off the tonic) and the answer
                                                          * (bar 2, lower, a fourth down, home) */
            uint32_t m = hh((s / 32u) * 131u + 9u), j;
            static const uint8_t RH[4][6] = {{0, 3, 6, 8, 10, 12}, {0, 2, 4, 7, 10, 13}, {0, 3, 5, 8, 11, 12}, {0, 4, 6, 7, 10, 12}};
            const uint8_t *r = RH[m % 4u];
            int deg = 4 + (int)(m % 3u);
            for (j = 0; j < 6u; j++) {
                int dq = deg + (int)((m >> (j * 3u)) % 5u) - 2, dans;
                if (j == 5u) dq = 1 + (int)(m % 2u) * 2;     /* (the question ends on the 2nd or the 4th) */
                dans = j == 5u ? 0 : dq - 3;                 /* (the answer: the same shape a fourth lower, ending home) */
                sev(t0 + r[j] * st, 3, -1, 69 + 12 * (dq / 7) + SC[(dq % 7 + 7) % 7], 110);
                sev(t0 + (16u + r[j]) * st, 4, -1, 57 + 12 * ((dans + 70) / 7 - 10) + SC[((dans % 7) + 7) % 7], 100);
            }
            sev(t0 + 14.0 * st, 3, -1, -1, 0);
            sev(t0 + 31.0 * st, 4, -1, -1, 0);
        }
        if (dg && h % 61u == 0u && dense) {              /* glitches under the drums: a crush burst on the drums, a stutter */
            cru_v[0] = 60; sev_play(); until(t0 + st * 2.0); cru_v[0] = 0;
        }
        if (dg && dense && b16 == 8u && hh(bar * 7u + 1u) % 5u == 0u) {   /* a buffer-like stutter: the hit in 32nds, softer */
            uint32_t j;
            for (j = 0; j < 4u; j++) sev(t0 + j * st / 2.0, 0, 1, 0, 70 - (int)j * 12);
        }
        sev_play();
    }
    until(total * st + FS / 2);
}
/* BREAKCORE: ~190, G# minor; chopped amen re-sequenced every bar, snare rushes in 64ths, a sub moving (the long-note
 * rule: to silence at the kick), many cuts: stops, gaps, beat repeats, a tape-stop drop, hard switches */
static void breakcore3(double sec)
{
    static const int BL[16] = {32, 32, 39, 27, 35, 35, 30, 42, 32, 37, 44, 25, 35, 30, 39, 34};
    const char *el = getenv("SL_EL") ? getenv("SL_EL") : "kbpg";
    const double bpm = 190, st = FS * 60.0 / bpm / 4.0;
    uint32_t s, total = (uint32_t)(sec * FS / st);
    int dk = strchr(el, 'k') != 0, db = strchr(el, 'b') != 0, dp = strchr(el, 'p') != 0, dg = strchr(el, 'g') != 0;
    clean(); memset(held3, -1, sizeof held3); nsq = 0; k808 = 0;
    song.g[G_BPM] = 95;
    mgain = 3600;
    part(0, ENGI_DRUM, 8, dk ? 127 : 0, 10, 0, -1); trk[0].p[P_DXIMG] = 30;   /* BREAKS: its kick one sine now */
    { uint8_t k[2] = {0, 0}, c[4] = {0, 110, 0, 0}; kick_lane(8, 24, 96, 70); dw_kck_set(k); dw_crv_set(c); }   /* (the snare: SNAP) */
    law_part(1, WW_XOR3, db ? 100 : 0, 0, 0, 0); trk[1].p[P_VOICE] = V_MONO;
    pad_part(2, dp ? 50 : 0, 52); pan(2, 30);
    { static const int8_t DP[6] = {-1, 100, 50, -1, -1, -1}; sidechain(0, 0, 0); duck_parts(22, DP); }
    if (dg) for (s = 0; s < 120u; s++) {                 /* the cuts: a stop at most phrase ends, gaps inside them */
        uint32_t x = hh(s * 613u + 11u);
        double at = (s + 1u) * 16u * st / FS;
        if (x % 100u < 45u) cut(at - (1 + x % 4u) * st / FS, (1 + x % 4u) * st / FS);
        if ((x >> 8) % 100u < 12u) cut(at - 8.0 * st / FS, (1 + (x >> 12) % 2u) * st / FS);
    }
    for (s = 0; s < total; s++) {
        uint32_t bar = s / 16u, ph = s % 32u, b16 = s % 16u, sect = (bar / 4u) % 4u, h = hh(bar * 7919u + 3u), m = 0;
        double t0 = s * st;
        int pit = 0, vs = 0;
        until(t0);
        if (dg && sect == 2u && bar % 4u == 3u && b16 >= 8u) {   /* the tape-stop drop: the break slowing, pitch diving */
            pit = -(int)(b16 - 7u) * 40; mgain = (uint16_t)(3600 - (b16 - 7u) * 400);
            if (b16 % 2u) { m = AMEN[(ph - (b16 - 8u)) % 32u] & (K | S); drum(m, pit, -20); }
            if (b16 == 15u) mgain = 3600;
            goto bass;
        }
        if ((bar / 4u) % 6u == 5u) m = 0;               /* (a breakdown: the sub and the pad alone, quiet) */
        else if (sect == 3u && bar % 2u) m = (b16 % 4u == 0u) ? K : (b16 % 4u == 2u ? H : 0);   /* (a hard switch: a half-time bar) */
        else {
            uint32_t sl = ph / 4u, src = (h >> ((sl * 3u) % 27u)) & 7u;   /* the re-sequenced slices, new every bar */
            m = AMEN[(src * 4u + ph % 4u) % 32u];
            if (dg && b16 >= 12u && (h & 3u) == 1u) m = AMEN[(src * 4u + (b16 - 4u) % 4u) % 32u];   /* a beat repeat */
        }
        if (b16 >= 12u && (h >> 4) % 3u == 0u) { m = S; vs = -60 + (int)(b16 - 12u) * 16; pit = ((int)b16 - 13) * 18; }   /* a snare rush */
        if (m && dk) drum(m, pit, vs);
        if (dk && b16 >= 12u && (h >> 4) % 3u == 0u) {   /* .. in 32nds and 64ths */
            uint32_t j, r = b16 >= 14u ? 4u : 2u;
            for (j = 1; j < r; j++) { until(t0 + st * j / r); drum(S, pit + (int)j * 6, vs + (int)j * 6); }
        } else if (dk && (h >> 7) % 5u == 0u && b16 % 4u == 3u) { until(t0 + st / 2.0); drum(G, 0, 0); }
        bass:
        if (db && s % 4u == 0u) {                        /* the sub: a moving line, a note a beat, held */
            int n = BL[(s / 8u) % 16u] - 12 * (BL[(s / 8u) % 16u] > 40) - 12 + (s % 8u == 4u && (h & 1u) ? 12 : 0);
            static int hb3 = -1;
            if (s == 0u) hb3 = -1;
            note(1, &hb3, sect == 3u && bar % 2u ? -1 : n, 120);
        }
        if (dp && s % 64u == 0u) {
            static const int PC[4][4] = {{56, 59, 63, 70}, {52, 56, 59, 66}, {54, 59, 63, 68}, {54, 58, 61, 68}};
            uint32_t c = (s / 64u) % 4u, kk;
            static int hp[4] = {-1, -1, -1, -1};
            for (kk = 0; kk < 4u; kk++) note(2, &hp[kk], PC[c][kk], 60);
        }
    }
    until(total * st + FS / 2);
}
/* (v14h, the owner's gesture, a prototype on the engine: the keys' path, no UI) the radio; OCT+ + pad 1 = REC (the
 * capture taken at the press: a tap on an empty white); the pad played at 0 -12 -5 +7 +12 (MUSIC: al_tp), each let go
 * (the choke, the radio back between); OCT- + pad = ERASE (SHIFT + white's path) */
static void capdemo(uint32_t dial)
{
    static const int TP[5] = {0, -12, -5, 7, 12};
    uint32_t i, tr = 0;
    double at;
    clean();
    select_engine(ENGI_ALIEN); frame();
    trk[0].p[P_MUTE] = 0; trk[0].p[P_E0] = (int16_t)((int)dial - 128);
    trk[0].p[P_REV] = 30; trk[0].p[P_DLY] = 0; trk[0].p[P_CHOR] = 0;
    math_poll(); blocks(8);
    until(6.0 * FS);                                     /* the radio */
    al_kb(0, &trk[tr], 1); until(slclk + 0.05 * FS); al_kb(0, &trk[tr], 0);   /* REC into pad 1 */
    fprintf(stderr, "REC pad 1 at %.2f s\n", slclk / FS);
    until(slclk + 2.0 * FS);
    for (i = 0, at = slclk; i < 5u; i++) {
        al_tp = (int8_t)TP[i];
        al_kb(0, &trk[tr], 1);
        fprintf(stderr, "PLAY pad 1 %+d at %.2f s\n", TP[i], slclk / FS);
        until(slclk + 4.0 * FS);
        al_kb(0, &trk[tr], 0);
        until(slclk + 0.35 * FS);
    }
    al_tp = 0;
    al_rt[tr].shift = 1; al_kb(0, &trk[tr], 1); until(slclk + 0.05 * FS); al_kb(0, &trk[tr], 0); al_rt[tr].shift = 0;   /* ERASE */
    fprintf(stderr, "ERASE pad 1 at %.2f s\n", slclk / FS);
    until(slclk + 3.0 * FS);
    (void)at;
}
/* (v14h, the owner: "sequence ALIEN like any synth") 4 captures taken from the radio into pads 1-4, then a phrase: each
 * step a pad with its START (bars into the capture), SPEED (the clock's rate), TRANSPOSE, BEND (semitones a 16th while
 * held): the engine's own state, not audio */
static void capseq(void)
{
    static const uint8_t PADK[4] = {0, 2, 4, 5};        /* (whites: C D E F) */
    static const struct { uint8_t pad, start; int8_t tp, bend; uint16_t speed; uint8_t len; } SQ[] = {
        {0, 0, 0, 0, 256, 8}, {1, 1, -5, 0, 256, 4}, {2, 0, 7, 0, 320, 4}, {0, 2, 0, -1, 256, 8},
        {3, 0, -12, 0, 192, 8}, {1, 0, 0, 1, 256, 4}, {2, 3, 12, 0, 256, 4}, {0, 0, -7, 0, 256, 8},
        {3, 1, 0, 0, 384, 4}, {1, 2, 5, -1, 256, 4}, {2, 0, 0, 0, 160, 8}, {0, 1, 12, -2, 256, 8},
    };
    static const uint16_t DIALS[4] = {200, 200, 90, 140};
    const double st = FS * 60.0 / 120.0 / 4.0;
    uint32_t i, tr = 0, j;
    clean();
    select_engine(ENGI_ALIEN); frame();
    trk[0].p[P_MUTE] = 0; trk[0].p[P_REV] = 30;
    for (i = 0; i < 4u; i++) {                           /* REC: the radio at a dial, a pad tapped (OCT+ + pad) */
        trk[0].p[P_E0] = (int16_t)((int)DIALS[i] - 128);
        math_poll(); until(slclk + (i ? 3.0 : 5.0) * FS);
        al_kb(PADK[i], &trk[tr], 1); until(slclk + 0.03 * FS); al_kb(PADK[i], &trk[tr], 0);
        fprintf(stderr, "REC pad %u at %.2f s (dial %u)\n", i + 1u, slclk / FS, DIALS[i]);
    }
    until(slclk + 1.0 * FS);
    for (j = 0; j < 2u; j++)
        for (i = 0; i < NELEM(SQ); i++) {
            uint32_t k = key_place(PADK[SQ[i].pad]), s;
            al_gen_t *c = al_cap(tr, k);
            uint8_t pos0 = c->pos;
            double t0 = slclk;
            c->pos = (uint8_t)((pos0 & 0xF0u) | ((pos0 + SQ[i].start) & 15u));   /* START: bars in */
            c->sum = al_sum(c);
            al_tp = SQ[i].tp;
            al_kb(PADK[SQ[i].pad], &trk[tr], 1);
            for (s = 0; s < SQ[i].len; s++) {
                until(t0 + (s + 1u) * st);
                if (al_rt[tr].rx && !al_rt[tr].start && SQ[i].speed != 256u && s == 0u)   /* SPEED: the clock's rate */
                    al_rx(al_rt[tr].rx - 1u).inc = al_rx(al_rt[tr].rx - 1u).inc * SQ[i].speed / 256u;
                if (SQ[i].bend) al_tp = (int8_t)(al_tp + SQ[i].bend);   /* BEND: a semitone a 16th */
            }
            al_kb(PADK[SQ[i].pad], &trk[tr], 0);
            c->pos = pos0; c->sum = al_sum(c);
        }
    al_tp = 0;
    until(slclk + 1.5 * FS);
}
/* (v14h, the firmware's capture design) the same phrase driven by the engine itself: 4 captures RECorded with the gesture
 * (OCT+ held + a white: eng_alien.c al_kb), then a 64-step pattern on the part, each pad a step's note (36 + the pad,
 * SLICE) held by ties, its START SPEED TRANSP BEND as the step's p-locks (motion records: P_AHOLD P_AOCT P_ASWING P_AGATE
 * on ALIEN), the transport playing: what the device does, no test hand on the engine */
static void capseqe(void)
{
    static const uint8_t PADK[4] = {0, 2, 4, 6};        /* (the first four whites: W1 .. W4) */
    static const struct { uint8_t pad, start; int8_t tp, bend, speed; uint8_t len; } SQ[] = {
        {0, 0, 0, 0, 0, 8}, {1, 1, -5, 0, 0, 4}, {2, 0, 7, 0, 1, 4}, {0, 2, 0, -8, 0, 8},
        {3, 0, -12, 0, -1, 8}, {1, 0, 0, 4, 0, 4}, {2, 3, 12, 0, 0, 4}, {0, 0, -7, 0, 0, 8},
        {3, 1, 0, 0, 3, 4}, {1, 2, 5, -12, 0, 4}, {2, 0, 0, 0, -3, 4}, {0, 1, 12, -24, 0, 4},
    };
    uint16_t DIALS[4];
    track_t *t = &trk[0];
    uint32_t i, s = 0, j, nl = 0, d = 37;
    clean();
    select_engine(ENGI_ALIEN); frame();
    t->p[P_MUTE] = 0; t->p[P_REV] = 30;
    for (i = 0; i < 4u; d += 23u) {                      /* (four songs: stations of kind SONG or SUNG SONG at the knobs) */
        al_gen_t g;
        al_gen(&g, al_dkn(t) & ~255u | (d & 255u), 0);
        if (g.kind == AK_MUSIC || g.kind == AK_VOXMUS) DIALS[i++] = (uint16_t)(d & 255u);
    }
    for (i = 0; i < 4u; i++) {                           /* REC: the radio at a dial, OCT+ held + a pad */
        t->p[P_E0] = (int16_t)((int)DIALS[i] - 128);
        math_poll(); until(slclk + (i ? 3.0 : 5.0) * FS);
        al_octh = 2; al_kb(PADK[i], t, 1); until(slclk + 0.03 * FS); al_kb(PADK[i], t, 0); al_octh = 0;
        fprintf(stderr, "REC W%u at %.2f s (dial %u)\n", key_place(PADK[i]) + 1u, slclk / FS, DIALS[i]);
    }
    for (i = 0; i < NELEM(SQ); i++) {                    /* the pattern: a pad a note, held by ties; its locks */
        step_t *sp = &t->step[s];
        sp->note[0] = (uint8_t)(36u + key_place(PADK[SQ[i].pad])); sp->n = 1; sp->time = ST_NOTE; sp->vel = 100;
        for (j = 1; j < SQ[i].len; j++) { t->step[s + j].n = 0; t->step[s + j].time = ST_TIE; }
        if (SQ[i].start) nl += !motion_set_lock(t, s, P_AHOLD, SQ[i].start);
        if (SQ[i].speed) nl += !motion_set_lock(t, s, P_AOCT, (int16_t)(SQ[i].speed + 1));
        if (SQ[i].tp) nl += !motion_set_lock(t, s, P_ASWING, SQ[i].tp);
        if (SQ[i].bend) nl += !motion_set_lock(t, s, P_AGATE, (int16_t)(64 - SQ[i].bend));
        s += SQ[i].len;
    }
    t->p[P_SLEN] = (int16_t)s; t->p[P_SGATE] = 120;
    fprintf(stderr, "pattern: %u steps, %u p-locks (of the 64 motion records)\n", s, nl);
    song.g[G_BPM] = 120;
    until(slclk + 1.0 * FS);
    seq_start();
    for (j = 0; j < 2u * s; j++) {                       /* (the pattern twice) */
        const al_rt_t *r = &al_rt[0];
        until(slclk + FS * 60.0 / 120.0 / 4.0);
        if (getenv("SL_CAPLOG") && r->rx)
            fprintf(stderr, "step %2u cap %u W%u START %d SPEED %d TRANSP %+d BEND %+d: voices at %+d, steps %u\n", j % s, r->cap,
                    r->sel + 1u, r->lv[0], r->lv[1] - 1, r->lv[2], 64 - r->lv[3], al_rx(r->rx - 1u).tpa, al_rx(r->rx - 1u).stp);
        if (getenv("SL_CAPLOG") && r->rx) fprintf(stderr, "   kind %u lay %02x bass %u/%u lead %u ch %u\n", r->g.kind, al_rx(r->rx - 1u).lay, al_rx(r->rx - 1u).bass.inc, al_rx(r->rx - 1u).bass.stage, al_rx(r->rx - 1u).lead.inc, al_rx(r->rx - 1u).ch.inc[0]);
    }
    seq_stop();
    until(slclk + 1.5 * FS);
}
/* (v14h) the capture pages and the panel's header, as the device draws them (PPM, 240 x 240): argv[3]'s directory */
static void capscreens(const char *dir)
{
    track_t *t = &trk[0];
    clean();
    select_engine(ENGI_ALIEN); frame();
    t->p[P_MUTE] = 0;                                    /* (104.7 MHZ: 875 + d = 1047) */
    t->p[P_E0] = (int16_t)(1047 - 875 - 128);
    math_poll(); blocks(400);
    al_octh = 2; al_kb(0, t, 1); blocks(2); al_kb(0, t, 0); al_octh = 0; blocks(4);   /* REC W1 */
    al_kb(0, t, 1); blocks(8); math_poll(); blocks(8);   /* W1 held */
    t->p[P_ASWING] = 7; t->p[P_AOCT] = 2; t->p[P_AGATE] = 62; t->p[P_APROB] = 127 - (3 << 5 | 12); math_poll(); blocks(40);
    nav_put(SEC_EDIT, "EDIT 1"); frame(); screen_save(dir, "alien_radio_header_A");
    nav_put(SEC_EDIT, "CAPTURA"); frame(); screen_save(dir, "alien_captura");
    nav_put(SEC_EDIT, "CAP EDIT"); frame(); screen_save(dir, "alien_cap_edit");
    al_kb(0, t, 0); blocks(8);
}
static void capa2(const char *dir)                      /* (v14j: A2 XENOGLYPH, sung, STATIC) */
{
    track_t *t = &trk[0];
    uint32_t k;
    clean();
    select_engine(ENGI_ALIEN); frame();
    t->p[P_MUTE] = 0; t->p[P_E0] = (int16_t)(59 - 128); t->p[P_E3] = 100;
    math_poll(); blocks(400);
    for (k = 0; k < 20000u; k++) {
        const al_rx_t *x = al_rt[0].rx ? &al_rx(al_rt[0].rx - 1u) : 0;
        blocks(1);
        if (x && x->sg.av > 6000 && x->sg.ns >= 2u) break;
    }
    nav_put(SEC_EDIT, "EDIT 1"); frame(); screen_save(dir, "alien_a2_sung");
    for (k = 0; k < 400000u; k++) {
        const al_rx_t *x = al_rt[0].rx ? &al_rx(al_rt[0].rx - 1u) : 0;
        blocks(1);
        if (x && x->stk == 2u && (x->steps & 31u) == 15u && (al_hh(al_rt[0].g.seed, x->steps >> 5, 0x57A7u) >> 8 & 63u) > 30u) break;
    }
    fprintf(stderr, "static search %u\n", k); frame(); screen_save(dir, "alien_a2_static");
    t->p[P_E0] = (int16_t)(137 - 128); math_poll(); blocks(600); frame(); screen_save(dir, "alien_a2_breakcore");
}
static void caphome(const char *dir)                    /* (v14i: HOME's globe, the GEN song playing) */
{
    clean();
    part(0, ENGI_HIVE, 4, 104, 70, 0, 90); part(1, ENGI_WAVE, 13, 100, 90, 0, 80);
    on(0, 48, 110); on(1, 60, 100); blocks(200);
    nav_put(SEC_HOME, "MACROS"); frame(); blocks(20); frame(); screen_save(dir, "home_globe");
    {                                                   /* (v14j) EYES: each source in turn, a new one every 2 bars */
        uint32_t k, n = 0, seen = 0, last = 9;
        nav_put(SEC_HOME, "EYES"); transport_req = 1; ui_input(); frame();
        for (k = 0; k < 6000u && n < 3u; k++) {
            uint32_t s2;
            blocks(4); frame();
            s2 = ey_bar >> 1 & 0xFFu;
            s2 %= 3u;
            if (s2 != last && !(seen >> s2 & 1u)) {
                char nm[24]; snprintf(nm, sizeof nm, "home_eyes_%u", s2); screen_save(dir, nm);
                fprintf(stderr, "eyes: source %u at bar %u (step %u)\n", s2, ey_bar, clk_step);
                seen |= 1u << s2; n++;
            }
            last = s2;
        }
        fprintf(stderr, "eyes: %u sources seen\n", n);
    }
}
static void caph2(const char *dir)                      /* (v14j: H2 FILAMENTS) */
{
    clean();
    part(0, ENGI_HIVE, 4, 104, 70, 0, 90);
    select_engine(ENGI_HIVE); frame();
    on(0, 48, 110); blocks(300); on(0, 55, 100); blocks(12);
    nav_put(SEC_EDIT, "COLONY"); frame(); screen_save(dir, "hive_h2_colony");
    blocks(30); nav_put(SEC_EDIT, "STRING"); frame(); screen_save(dir, "hive_h2_string");
    trk[0].p[P_E4] = 90; trk[0].p[P_E7] = 100; on(0, 60, 127); blocks(6);
    nav_put(SEC_EDIT, "TOUCH"); frame(); screen_save(dir, "hive_h2_touch");
}
static void wtest(int n, int e0)                         /* (analysis: one WAVE note, its spectrum) */
{
    clean();
    law_part(1, 0, 104, 0, 0, 0);
    trk[1].p[P_E0] = (int16_t)e0; trk[1].p[P_E1] = 0; trk[1].p[P_VOICE] = V_MONO;
    if (getenv("SL_WP")) { int a, b; sscanf(getenv("SL_WP"), "%d,%d", &a, &b); trk[1].p[a] = (int16_t)b; }
    if (getenv("SL_A1")) { int q = atoi(getenv("SL_A1")); if (q & 1) { trk[1].p[P_DEC] = 64; trk[1].p[P_SUS] = 0; trk[1].p[P_REL] = 30; } if (q & 2) trk[1].p[P_DXIMG] = 127; if (q & 4) trk[1].p[P_E6] = 12; if (q & 8) trk[1].p[P_FCUT] = 127; }
    if (getenv("SL_DK")) { int8_t dp[NTRK] = {-1, -1, 100, -1, -1, -1}; duck_parts(100, dp); }
    if (getenv("SL_BPM")) song.g[G_BPM] = 127;
    if (getenv("SL_RT")) { int h = -1; double at; for (at = 0; at < 4.0; at += 0.2354) { until(at * FS); note(1, &h, n + (getenv("SL_RT")[0] == '2' ? ((int)(at / 0.2354) & 1) * 7 : 0), 110); } note(1, &h, -1, 0); until(4.5 * FS); return; }
    on(1, n, 110); until(4.0 * FS); off(1, n); until(4.5 * FS);
}
static void findsty(void)                               /* (analysis: each dial's style and kind at ALIEN's default knobs) */
{
    uint32_t d;
    clean(); select_engine(ENGI_ALIEN); frame();
    for (d = 0; d < 256u; d++) {
        al_gen_t g;
        al_gen(&g, (al_dkn(&trk[0]) & ~255u) | d, 0);
        printf("%u %s %s %u\n", d, al_sty_name(g.sty), AL_KIND_N[g.kind % AK_N], g.bpm);
    }
}
int main(int argc, char **argv)
{
    double sec;
    if (argc < 4) return 1;
    sec = atof(argv[2]);
    slf = fopen(argv[3], "wb");
    if (!strcmp(argv[1], "breakcore")) breakcore(sec);
    else if (!strcmp(argv[1], "ambient")) ambient(sec);
    else if (!strcmp(argv[1], "choir")) choir(sec, argc > 4 ? (uint32_t)atoi(argv[4]) : 22u);
    else if (!strcmp(argv[1], "breakcore2")) breakcore2(sec);
    else if (!strcmp(argv[1], "gabber2")) gabber2(sec);
    else if (!strcmp(argv[1], "idm2")) idm2(sec);
    else if (!strcmp(argv[1], "drone2")) drone2(sec);
    else if (!strcmp(argv[1], "kicks")) kicks(argc > 4 ? (uint32_t)atoi(argv[4]) : 9u);
    else if (!strcmp(argv[1], "kitkicks")) kitkicks();
    else if (!strcmp(argv[1], "alien")) alien(sec, argc > 4 ? (uint32_t)atoi(argv[4]) : 64u);
    else if (!strcmp(argv[1], "idm3")) idm3(sec);
    else if (!strcmp(argv[1], "breakcore3")) breakcore3(sec);
    else if (!strcmp(argv[1], "capdemo")) capdemo(argc > 4 ? (uint32_t)atoi(argv[4]) : 200u);
    else if (!strcmp(argv[1], "capseq")) capseq();
    else if (!strcmp(argv[1], "capseqe")) capseqe();
    else if (!strcmp(argv[1], "capscreens")) { slf = fopen("/dev/null", "wb"); capscreens(argv[4]); }
    else if (!strcmp(argv[1], "r06")) ref06(sec, argc > 4 ? argv[4] : "kshbl");
    else if (!strcmp(argv[1], "capa2")) { slf = fopen("/dev/null", "wb"); capa2(argv[4]); }
    else if (!strcmp(argv[1], "caphome")) { slf = fopen("/dev/null", "wb"); caphome(argv[4]); }
    else if (!strcmp(argv[1], "caph2")) { slf = fopen("/dev/null", "wb"); caph2(argv[4]); }
    else if (!strcmp(argv[1], "wtest")) wtest(atoi(argv[4]), atoi(argv[5]));
    else if (!strcmp(argv[1], "r03ks")) ref03ks(sec);
    else if (!strcmp(argv[1], "findsty")) findsty();
    else if (!strcmp(argv[1], "r01")) ref01(sec, argc > 4 ? argv[4] : "abhks");
    else if (!strcmp(argv[1], "r02")) ref02(sec, argc > 4 ? argv[4] : "mcbkhsd");
    fclose(slf);
    return 0;
}
