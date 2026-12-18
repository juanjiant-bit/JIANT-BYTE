/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Juan Ignacio Antonucci (Juan Jiant) */
/* (MUTANT) MUTANT V4 HARMONIC (firmware/src/eng_mutant.c) against the approved prototype's own output
 * (docs/mutant/MUTANT-V4-Harmonic.html, rendered by tools/mutant/v4_golden.mjs into build/mutant/golden):
 *   reference  tests/mutant_ref.h (the HTML's bass() in double) equals the HTML's samples
 *   tables     the 128-point frames rebuilt from MT_AMP (mt_pts) against the HTML's banks
 *   fidelity   every case (the eight presets, notes, extremes, the twelve patterns, sweeps of each macro) rendered by
 *              mutant_render against the HTML: SNR, and the level
 *   voices     every preset through the part's voices (trk_note_on, track_render): sounding, bounded, no DC
 *   extremes   every macro at 0 and 100, notes 0 .. 127: bounded (run under UBSan by run_byte_tests.sh's sanitizer pass)
 *   half       at half the rate (voice_half) close to the full rate
 *   cc -O2 -Ibuild/gen -Ifirmware/src -Itests -o build/mutant_test tests/mutant_test.c -lm && build/mutant_test
 * MUTANT_WAV=DIR writes each case's render and the HTML's as WAV files (listening) */
#include <stdarg.h>
#define main hostsim_main
#include "hostsim.c"
#undef main
#include "mutant_ref.h"
#include "mutant_cases.h"

static int fails;
static void ok(int c, const char *fmt, ...)
{
    va_list ap;
    char b[300];
    va_start(ap, fmt);
    vsnprintf(b, sizeof b, fmt, ap);
    va_end(ap);
    printf("mutant: %-96s %s\n", b, c ? "ok" : "FAIL");
    if (!c)
        fails++;
}
static void wav(const char *dir, const char *name, const float *x, int n)
{
    char p[300];
    FILE *f;
    int i;
    uint32_t d = (uint32_t)n * 2u, v;
    snprintf(p, sizeof p, "%s/%s.wav", dir, name);
    if (!(f = fopen(p, "wb"))) return;
    fwrite("RIFF", 1, 4, f); v = 36 + d; fwrite(&v, 4, 1, f); fwrite("WAVEfmt ", 1, 8, f);
    v = 16; fwrite(&v, 4, 1, f);
    { uint16_t h[2] = {1, 1}; fwrite(h, 2, 2, f); }
    v = FS; fwrite(&v, 4, 1, f); v = FS * 2; fwrite(&v, 4, 1, f);
    { uint16_t h[2] = {2, 16}; fwrite(h, 2, 2, f); }
    fwrite("data", 1, 4, f); fwrite(&d, 4, 1, f);
    for (i = 0; i < n; i++) {
        float y = x[i] * 32767.f;
        int16_t s = (int16_t)(y > 32767 ? 32767 : y < -32767 ? -32767 : y);
        fwrite(&s, 2, 1, f);
    }
    fclose(f);
}

/* one case through mutant_render alone (no ADSR: amp 1.0), the macros set block by block as the case sets them */
static double out_gain;                                  /* voice_amp's scale at amp 1.0 */
static void mt_case(const mcase_t *c, float *y, uint32_t hs)
{
    track_t *t = &trk[0];
    voice_t *v = &t->v[0];
    vmod_t m;
    static int32_t blk[CTL];
    int s, k;
    double tg[8];
    memset(&m, 0, sizeof m);
    memset(mt_tr, 0, sizeof mt_tr);
    /* the note's exact increment (the HTML's f in double): the engine measured, not the pitch table's last bit (its
     * floor, ~3e-7 of the frequency, adds ~1e-5 turns over two seconds, -56 dB against a float prototype) */
    m.inc = (uint32_t)llround(440.0 * pow(2, (c->note - 69) / 12.0) / FS * 4294967296.0);
    m.pitch16 = c->note * 16;
    m.amp0 = m.amp1 = 32767;
    m.shape = 64 << 8;
    m.cutoff = 127 << 8;
    mutant_note_on(t, v);
    for (k = 0; k < 8; k++)                              /* (the knobs as the note found them: the HTML's smoothing starts
                                                          * there, the case's first change on top) */
        t->p[P_E0 + k] = (int16_t)lround(c->mac[k] * 100);
    mutant_block(t);
    for (s = 0; s < c->n; s += CTL) {
        mc_targets(c, s, tg);
        for (k = 0; k < 8; k++)
            t->p[P_E0 + k] = (int16_t)lround(tg[k] * 100);
        mutant_block(t);
        memset(blk, 0, sizeof blk);
        if (hs) {                                        /* (as voice_half: half the samples at the doubled increment) */
            int32_t hb[CTL / 2];
            vmod_t h = m;
            memset(hb, 0, sizeof hb);
            h.inc <<= 1;
            vh_sh_c[MC_CPU() & 1u] = 1;
            mutant_render(t, v, hb, CTL / 2u, &h);
            vh_sh_c[MC_CPU() & 1u] = 0;
            for (k = 0; k < CTL / 2; k++) blk[2 * k] = blk[2 * k + 1] = hb[k];
        } else
            mutant_render(t, v, blk, CTL, &m);
        for (k = 0; k < CTL && s + k < c->n; k++)
            y[s + k] = (float)(blk[k] / out_gain);
    }
}
static double snr(const float *a, const float *g, int n)
{
    double se = 0, ss = 0;
    int i;
    for (i = 0; i < n; i++) se += (a[i] - g[i]) * (double)(a[i] - g[i]), ss += g[i] * (double)g[i];
    return 10 * log10(ss / (se + 1e-30));
}
static double rms(const float *a, int n)
{
    double s = 0;
    int i;
    for (i = 0; i < n; i++) s += a[i] * (double)a[i];
    return sqrt(s / n);
}

int main(int argc, char **argv)
{
    const char *wd = getenv("MUTANT_WAV");
    int ci, i;
    double worst = 1e9, sum = 0;
    (void)argc; (void)argv;
    if (getenv("MUTANT_GOLDEN")) mc_dir = getenv("MUTANT_GOLDEN");
    mc_load();
    memset(trk, 0, sizeof trk);
    host_tracks_init();
    {   /* voice_amp at amp 1.0 */
        vmod_t m;
        memset(&m, 0, sizeof m);
        m.amp0 = m.amp1 = 32767;
        out_gain = voice_amp(32767, &m, 0) / 32767.0 * 32767.0;
    }
    {   /* the double reference is the HTML */
        double w = 0;
        for (ci = 0; ci < mc_n; ci++) {
            const mcase_t *c = &mc_case[ci];
            float *g = mc_golden(c);
            mref_t r;
            double t[8];
            memset(&r, 0, sizeof r);
            mref_init(&r, mc_bank, mc_pat, FS, c->note, c->mac);
            for (i = 0; i < c->n; i++) {
                mc_targets(c, i, t);
                double d = fabs((float)mref_tick(&r, t) - g[i]);
                if (d > w) w = d;
            }
            free(g);
        }
        ok(w < 1e-6, "reference: the HTML's bass() in double, every case, worst %.2g", w);
    }
    {   /* the tables: MT_AMP's frames against the HTML's banks */
        double se = 0, ss = 0;
        uint32_t f, j, k;
        for (f = 0; f < 8u; f++)
            for (j = 0; j < 16u; j++)
                for (k = 0; k < 128u; k++) {
                    int32_t q[2];
                    double x = mc_bank[(f * 16 + j) * 128 + k];
                    mt_pts(f, j, j < 15u ? j + 1u : 15u, k, q);
                    se += (q[0] / 32768.0 - x) * (q[0] / 32768.0 - x);
                    ss += x * x;
                }
        ok(10 * log10(ss / se) > 78, "tables: 128 frames from 24 amplitudes each, %.1f dB against the HTML's banks",
           10 * log10(ss / se));
    }
    for (ci = 0; ci < mc_n; ci++) {                      /* fidelity */
        const mcase_t *c = &mc_case[ci];
        float *g = mc_golden(c), *y = malloc(sizeof(float) * (size_t)c->n);
        double s, lv;
        mt_case(c, y, 0);
        s = snr(y, g, c->n);
        lv = 20 * log10(rms(y, c->n) / rms(g, c->n));
        sum += s;
        if (s < worst) worst = s;
        ok(s > 40 && fabs(lv) < 0.1, "fidelity %-14s %5.1f dB SNR, level %+.3f dB", c->name, s, lv);
        if (wd) {
            char nm[80];
            snprintf(nm, sizeof nm, "%s_c", c->name); wav(wd, nm, y, c->n);
            snprintf(nm, sizeof nm, "%s_html", c->name); wav(wd, nm, g, c->n);
        }
        if (!strcmp(c->name, "p_growl") || !strcmp(c->name, "sweep_pattern")) {   /* half the rate */
            float *h = malloc(sizeof(float) * (size_t)c->n);
            mt_case(c, h, 1);
            ok(snr(h, g, c->n) > 6, "half rate %-14s %5.1f dB SNR against the HTML", c->name, snr(h, g, c->n));
            free(h);
        }
        free(g); free(y);
    }
    ok(worst > 40, "fidelity: %d cases, mean %.1f dB, worst %.1f dB", mc_n, sum / mc_n, worst);
    {   /* every preset through the part's voices */
        uint32_t p;
        for (p = 0; p < ENG_MUTANT.npresets; p++) {
            track_t *t = &trk[0];
            static int32_t blk[CTL];
            double s2 = 0, dc = 0;
            int32_t pk = 0;
            uint32_t b, k;
            memset(trk, 0, sizeof trk);
            host_tracks_init();
            host_preset(t, ENGI_MUTANT, p);
            t->p[P_DIST] = t->p[P_CHOR] = t->p[P_DLY] = t->p[P_REV] = 0;
            trk_note_on(t, 36, 100);
            for (b = 0; b < FS / CTL; b++) {
                track_render(t, blk, CTL);
                for (k = 0; k < CTL; k++) {
                    int32_t a = blk[k] < 0 ? -blk[k] : blk[k];
                    if (a > pk) pk = a;
                    s2 += (double)blk[k] * blk[k];
                    dc += blk[k];
                }
            }
            s2 = sqrt(s2 / FS);
            dc /= FS;
            ok(eng_idx(t->eng_req) == ENGI_MUTANT && s2 > 1500 && pk < 32768 && fabs(dc) < s2 * 0.05,
               "preset %-8s through the voices: rms %6.0f peak %6d dc %+.0f", ENG_MUTANT.presets[p].name, s2, pk, dc);
        }
    }
    {   /* extremes: every macro 0 and 100, the notes 0 .. 127 */
        static const int16_t X[4][8] = {{0, 0, 0, 0, 0, 0, 0, 0}, {100, 100, 100, 100, 100, 100, 100, 100},
                                        {0, 100, 0, 100, 0, 100, 0, 100}, {100, 0, 100, 0, 100, 0, 100, 0}};
        int32_t pk = 0, bad = 0;
        uint32_t x, note, b, k, bk;
        for (bk = 0; bk < 2u; bk++)                      /* (V5) BANK V4, then OG with BRIGHT open */
        for (x = 0; x < 4u; x++)
            for (note = 0; note < 128u; note += 7u) {
                track_t *t = &trk[0];
                voice_t *v = &t->v[0];
                vmod_t m;
                static int32_t blk[CTL];
                memset(&m, 0, sizeof m);
                memset(mt_tr, 0, sizeof mt_tr);
                m.inc = pitch_inc(note * 16u); m.amp0 = m.amp1 = 32767; m.shape = (x & 1u ? 127 : 0) << 8;
                for (k = 0; k < 8u; k++) t->p[P_E0 + k] = X[x][k];
                t->p[P_KEY] = (int16_t)bk; t->mo_cur = (uint16_t)(bk ? 127 << 8 : 0);
                mutant_note_on(t, v);
                for (b = 0; b < 200u; b++) {
                    mutant_block(t);
                    memset(blk, 0, sizeof blk);
                    mutant_render(t, v, blk, CTL, &m);
                    for (k = 0; k < CTL; k++) {
                        int32_t a = blk[k] < 0 ? -blk[k] : blk[k];
                        if (a > pk) pk = a;
                        if (a > 32767) bad++;
                    }
                }
            }
        ok(!bad && pk > 1000, "extremes: BANK V4 and OG, macros 0 / 100, notes 0..127, peak %d (bounded)", pk);
    }
    {   /* (V5.3) BANK OG's motion on the tempo (mt_sphase): continuous through every step and bar (each pattern, rate and
         * rotation, the phase's step a sample never past the fastest rate's), each rate's cycles a bar exact, a pattern's
         * euclidean hits as many as its spec */
        int32_t mc[8] = {0};
        uint32_t pi, ri, fl, bad = 0, badbar = 0, bs = 44100u * 60u / 140u, bi = (1u << 24) / bs;
        for (pi = 0; pi < 12u; pi++)
            for (ri = 0; ri < 9u; ri++)
                for (fl = 0; fl < 3u; fl++) {
                    uint32_t b = 0, q = 0, p0, x, k, cyc;
                    double mx = (double)MT_DIV[ri] / 65536.0 * 4.0 / bs * 4294967296.0 * 1.05 + 4096;   /* (turns a sample, Q32) */
                    mc[MT_PAT_] = (int32_t)((pi * 65536u + 5u) / 11u); mc[MT_RATE] = (int32_t)((ri * 65536u + 32768u) / 9u);
                    mc[MT_FLOW] = (int32_t)(fl * 30000u);
                    p0 = mt_sphase(0, mc);
                    for (x = 0; x < bs * 9u; x++) {      /* (two bars and a beat) */
                        uint32_t p1 = mt_sphase(b + bi, mc);
                        int32_t d = (int32_t)(p1 - p0);
                        if ((double)(d < 0 ? -d : d) > mx) bad++;
                        p0 = p1; b += bi;
                    }
                    (void)q;
                    k = MT_EUC[pi][0];
                    cyc = (16u - k) * (MT_DIV[ri] >> 2) + k * (((MT_DIV[ri] >> 2) * MT_EUC[pi][2]) >> 1);   /* (Q16 turns a bar) */
                    if ((uint32_t)(mt_sphase(4u << 24, mc) - mt_sphase(0, mc)) != (cyc << 16)) badbar++;
                }
        ok(!bad && !badbar, "OG on the tempo: 12 patterns x 9 rates x 3 rotations, the phase continuous (%u jumps), a bar's cycles exact (%u off)", bad, badbar);
    }
    {   /* (V5.3) a note struck again while the last one sounds (a mono riff's): no step, the states kept (both banks) */
        uint32_t bank, b, k;
        double worst = 0;
        for (bank = 0; bank < 2u; bank++) {
            track_t *t = &trk[0];
            static int32_t blk[CTL];
            int32_t last = 0, d1 = 0;
            double r2 = 0, jmax = 0, omax = 1;
            uint32_t nr = 0;
            memset(trk, 0, sizeof trk);
            host_tracks_init();
            host_preset(t, ENGI_MUTANT, bank ? 8u : 2u);
            t->p[P_DIST] = t->p[P_CHOR] = t->p[P_DLY] = t->p[P_REV] = 0;
            trk_note_on(t, 36, 100);
            for (b = 0; b < 600u; b++) {
                if (b % 100u == 83u) trk_note_off(t, 36);   /* (released, struck again 23 ms later: the voice still sounding) */
                if (b % 100u == 99u) trk_note_on(t, 36, 100);
                track_render(t, blk, CTL);
                for (k = 0; k < CTL; k++) {
                    int32_t d = blk[k] - last, dd = d - d1;
                    if (b > 20u) {
                        r2 += (double)dd * dd; nr++;
                        if (b % 100u == 99u && fabs(dd) > jmax) jmax = fabs(dd);
                        if (b % 100u > 20u && b % 100u < 80u && fabs(dd) > omax) omax = fabs(dd);   /* (the held note's own) */
                    }
                    d1 = d; last = blk[k];
                }
            }
            (void)r2; (void)nr;
            if (jmax / omax > worst) worst = jmax / omax;
        }
        ok(worst < 2.5, "a retrigger (TEAROUT, OG WUB): no step at the new note (its block's worst curvature %.2f x the held note's)", worst);
    }
    {   /* (V5.5) OG RT: the motion from each note's start (two notes struck on different points of the bar move alike;
         * OG on the tempo: they do not) */
        double cr[2];
        uint32_t m;
        for (m = 0; m < 2u; m++) {
            static double env[2][300];
            static int32_t blk[CTL];
            track_t *t = &trk[0];
            uint32_t n, b, k, bs = beat_samples();
            double sa = 0, sb2 = 0, sab = 0, ma = 0, mb = 0;
            for (n = 0; n < 2u; n++) {
                memset(trk, 0, sizeof trk);
                host_tracks_init();
                host_preset(t, ENGI_MUTANT, 11u);       /* (OG YOY) */
                t->p[P_KEY] = (int16_t)(m ? 1 : 2);
                t->p[P_DIST] = t->p[P_CHOR] = t->p[P_DLY] = t->p[P_REV] = 0;
                deq_beat = 0;
                for (b = 0; b < (n ? 37u : 10u) + 300u; b++) {
                    if (b == (n ? 37u : 10u)) trk_note_on(t, 36, 100);
                    track_render(t, blk, CTL);
                    deq_beat += (CTL << 16) / bs;
                    if (b >= (n ? 37u : 10u)) {
                        double e = 0;
                        for (k = 0; k < CTL; k++) e += (double)blk[k] * blk[k];
                        env[n][b - (n ? 37u : 10u)] = sqrt(e / CTL);
                    }
                }
            }
            for (k = 20; k < 300u; k++) { ma += env[0][k]; mb += env[1][k]; }
            ma /= 280; mb /= 280;
            for (k = 20; k < 300u; k++) { sa += (env[0][k] - ma) * (env[0][k] - ma); sb2 += (env[1][k] - mb) * (env[1][k] - mb); sab += (env[0][k] - ma) * (env[1][k] - mb); }
            cr[m] = sab / sqrt(sa * sb2 + 1e-9);
        }
        ok(cr[0] > 0.97 && cr[1] < cr[0] - 0.1, "OG RT: two notes on different beats move alike (%.3f), OG on the tempo apart (%.3f)", cr[0], cr[1]);
    }
    printf("mutant: %s\n", fails ? "FAILED" : "all ok");
    return fails != 0;
}
