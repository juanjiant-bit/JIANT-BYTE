/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Juan Ignacio Antonucci (Juan Jiant) */
/* (MUTANT) MUTANT V6 (firmware/src/eng_mutant.c):
 *   voices     every preset through the part's voices (trk_note_on, track_render): sounding, bounded, no DC
 *   extremes   every macro and SEQ value at 0 and full, notes 0 .. 127: bounded (run under UBSan too)
 *   tempo      the motion's phase continuous through every step and bar, each bar's cycles exact
 *   retrigger  a note struck while the last sounds: no step
 *   RETRIG     the motion from each note's start
 *   sequence   repeatable (a note twice the same samples), another note another sequence, CHAOS more steps, JUMP
 *              and TONE 0 none, the glide bounded
 *   screen     the wave mt_wave_now draws: bounded, named
 *   cc -O2 -Ibuild/gen -Ifirmware/src -Itests -o build/mutant_test tests/mutant_test.c -lm && build/mutant_test */
#include <stdarg.h>
#define main hostsim_main
#include "hostsim.c"
#undef main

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
/* a preset's note through the voices for nb blocks into y (int32 samples) */
static void play(uint32_t p, uint32_t note, uint32_t nb, int32_t *y, void (*tweak)(track_t *))
{
    track_t *t = &trk[0];
    static int32_t blk[CTL];
    uint32_t b, bs = beat_samples();
    memset(trk, 0, sizeof trk);
    host_tracks_init();
    host_preset(t, ENGI_MUTANT, p);
    t->p[P_DIST] = t->p[P_CHOR] = t->p[P_DLY] = t->p[P_REV] = 0;
    if (tweak) tweak(t);
    deq_beat = 0;
    memset(mt_tr, 0, sizeof mt_tr);
    trk_note_on(t, (int)note, 100);
    for (b = 0; b < nb; b++) {
        track_render(t, blk, CTL);
        deq_beat += (CTL << 16) / bs;
        memcpy(y + b * CTL, blk, sizeof blk);
    }
}
static void seq_full(track_t *t) { t->p[P_DXIMG] = 127; t->p[P_LRTRG] = 127; t->p[P_WRDEP] = 0; }

int main(int argc, char **argv)
{
    (void)argc; (void)argv;
    memset(trk, 0, sizeof trk);
    host_tracks_init();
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
    {   /* extremes: every macro 0 and 100, the SEQ values 0 and full, the notes 0 .. 127 */
        static const int16_t X[4][8] = {{0, 0, 0, 0, 0, 0, 0, 0}, {100, 100, 100, 100, 100, 100, 100, 100},
                                        {0, 100, 0, 100, 0, 100, 0, 100}, {100, 0, 100, 0, 100, 0, 100, 0}};
        int32_t pk = 0, bad = 0;
        uint32_t x, note, b, k, sq;
        for (sq = 0; sq < 2u; sq++)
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
                t->p[P_KEY] = (int16_t)sq; t->mo_cur = (uint16_t)((x & 1u ? 127 : 0) << 8);
                t->p[P_DXIMG] = t->p[P_LRTRG] = (int16_t)(sq ? 127 : 0); t->p[P_WRDEP] = (int16_t)(sq ? 0 : 127);
                v->note = (uint8_t)note;
                mutant_note_on(t, v);
                for (b = 0; b < 200u; b++) {
                    mutant_block(t);
                    memset(blk, 0, sizeof blk);
                    mutant_render(t, v, blk, CTL, &m);
                    deq_beat += 900u;
                    for (k = 0; k < CTL; k++) {
                        int32_t a = blk[k] < 0 ? -blk[k] : blk[k];
                        if (a > pk) pk = a;
                        if (a > 32767) bad++;
                    }
                }
            }
        ok(!bad && pk > 1000, "extremes: macros 0 / 100, SEQ off / full, notes 0..127, peak %d (bounded)", pk);
    }
    {   /* the motion on the tempo (mt_sphase): continuous through every step and bar (each pattern, rate and
         * rotation, the phase's step a sample never past the fastest rate's), each rate's cycles a bar exact, a pattern's
         * euclidean hits as many as its spec */
        int32_t mc[8] = {0};
        uint32_t pi, ri, fl, bad = 0, badbar = 0, bs = 44100u * 60u / 140u, bi = (1u << 24) / bs;
        for (pi = 0; pi < 12u; pi++)
            for (ri = 0; ri < 9u; ri++)
                for (fl = 0; fl < 3u; fl++) {
                    uint32_t b = 0, q = 0, p0, x, k, cyc;
                    double mx = (double)MT_DIV[ri] / 65536.0 * 4.0 / bs * 4294967296.0 * 1.05 + 4096;   /* (turns a sample, Q32) */
                    mc[MT_PATN] = (int32_t)((pi * 65536u + 5u) / 11u); mc[MT_SPEED] = (int32_t)((ri * 65536u + 32768u) / 9u);
                    mc[MT_SHIFT] = (int32_t)(fl * 30000u);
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
        ok(!bad && !badbar, "on the tempo: 12 patterns x 9 rates x 3 rotations, the phase continuous (%u jumps), a bar's cycles exact (%u off)", bad, badbar);
    }
    {   /* (V5.3) a note struck again while the last one sounds (a mono riff's): no step, the states kept (a plain sound, a sequenced one) */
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
            host_preset(t, ENGI_MUTANT, bank ? 12u : 0u);   /* (WUB; MUTATOR: its sequence on) */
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
        ok(worst < 2.5, "a retrigger (WUB, MUTATOR): no step at the new note (its block's worst curvature %.2f x the held note's)", worst);
    }
    {   /* (V5.5) RETRIG ON: the motion from each note's start (two notes struck on different points of the bar move alike;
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
                host_preset(t, ENGI_MUTANT, 3u);        /* (YOY) */
                t->p[P_KEY] = (int16_t)(m ? 0 : 1);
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
        ok(cr[0] > 0.97 && cr[1] < cr[0] - 0.1, "RETRIG ON: two notes on different beats move alike (%.3f), OFF on the tempo apart (%.3f)", cr[0], cr[1]);
    }
    {   /* the sequence: repeatable (a note twice: the same samples), another note another one, CHAOS more steps, JUMP
         * and TONE 0 none */
        static int32_t a[300 * CTL], b2[300 * CTL];
        int32_t mc[8] = {0}, o[4], q[4];
        uint32_t s, dif = 0, act0 = 0, act1 = 0, nz = 0, same;
        track_t *t = &trk[0];
        {   /* (the engine's own output: the part's voices add their own randomness, DRIFT, HUMAN) */
            uint32_t r, bk;
            for (r = 0; r < 2u; r++) {
                voice_t *v = &t->v[0];
                vmod_t m;
                int32_t *y = r ? b2 : a;
                host_preset(t, ENGI_MUTANT, 12u);
                memset(&m, 0, sizeof m);
                memset(mt_tr, 0, sizeof mt_tr);
                memset(v, 0, sizeof *v);
                m.inc = pitch_inc(36u * 16u); m.amp0 = m.amp1 = 32767; m.shape = 64 << 8;
                v->note = 36; deq_beat = 0;
                mutant_note_on(t, v);
                for (bk = 0; bk < 300u; bk++) {
                    mutant_block(t);
                    memset(y + bk * CTL, 0, CTL * sizeof *y);
                    mutant_render(t, v, y + bk * CTL, CTL, &m);
                    deq_beat += 900u;
                }
            }
            same = !memcmp(a, b2, sizeof a);
            ok(same, "sequence: MUTATOR's note 36 twice, the engine's same samples (repeatable)");
        }
        host_preset(t, ENGI_MUTANT, 12u);
        mc[MT_PATN] = 65536 * 2 / 11; mc[MT_SHIFT] = 0;
        for (s = 0; s < 64u; s++) {                      /* (four bars of 1/16 steps) */
            mt_seq(t, 36u, s << 22, mc, o); mt_seq(t, 38u, s << 22, mc, q);
            if (o[0] != q[0] || o[1] != q[1]) dif++;
            if (o[0] | o[1] | o[2] | o[3]) nz++;
        }
        t->p[P_WRDEP] = 127;                             /* CHAOS 0 */
        for (s = 0; s < 64u; s++) { mt_seq(t, 36u, s << 22, mc, o); act0 += (o[0] | o[1] | o[2] | o[3]) != 0; }
        t->p[P_WRDEP] = 0;                               /* CHAOS 100 % */
        for (s = 0; s < 64u; s++) { mt_seq(t, 36u, s << 22, mc, o); act1 += (o[0] | o[1] | o[2] | o[3]) != 0; }
        ok(dif >= 10u && nz >= 16u && act1 > act0 + 10u,
           "sequence: notes 36 / 38 differ on %u of 64 steps, %u steps move, CHAOS 0 -> 100 %%: %u -> %u", dif, nz, act0, act1);
        t->p[P_DXIMG] = t->p[P_LRTRG] = 0;
        for (s = 0, nz = 0; s < 64u; s++) { mt_seq(t, 36u, s << 22, mc, o); nz += (o[0] | o[1] | o[2] | o[3]) != 0; }
        ok(!nz, "sequence: JUMP and TONE 0, no offset on any step");
    }
    {   /* the sequence's glide: JUMP TONE and CHAOS full, the worst curvature at a step's change against a held plain
         * sound's (no click at the jumps) */
        static int32_t a[600 * CTL], c[600 * CTL];
        double wa = 0, wc = 1;
        uint32_t i;
        play(14u, 36u, 600u, a, seq_full);
        play(14u, 36u, 600u, c, 0);
        for (i = 3; i < 600u * CTL; i++) {
            double da = fabs((double)a[i] - 2.0 * a[i - 1] + a[i - 2]), dc = fabs((double)c[i] - 2.0 * c[i - 1] + c[i - 2]);
            if (i > 40u * CTL && da > wa) wa = da;
            if (i > 40u * CTL && dc > wc) wc = dc;
        }
        ok(wa < 3.0 * wc, "sequence: SHIFTER at JUMP TONE CHAOS full, worst curvature %.2f x its sound's own", wa / wc);
    }
    {   /* the screen's wave: one cycle, bounded, named, for every WAVE */
        int16_t y[48];
        int32_t mx = 0, w;
        const char *nm = 0;
        uint32_t k, good = 1;
        track_t *t = &trk[0];
        host_preset(t, ENGI_MUTANT, 0u);
        for (w = 0; w <= 100; w += 5) {
            int32_t pk = 0;
            t->p[P_E0] = (int16_t)w;
            mutant_block(t);
            nm = mt_wave_now(t, y, 48u);
            for (k = 0; k < 48u; k++) if (abs(y[k]) > pk) pk = abs(y[k]);
            if (!nm || !nm[0] || pk < 2000) good = 0;
            if (pk > mx) mx = pk;
        }
        ok(good && mx <= 32767, "screen: the wave's cycle for WAVE 0..100 named and drawn (peak %d)", mx);
    }
    printf("mutant: %s\n", fails ? "FAILED" : "all ok");
    return fails != 0;
}
