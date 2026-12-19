/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Juan Ignacio Antonucci (Juan Jiant) */
/* (MUTANT) MUTANT V8 (firmware/src/eng_mutant.c, JIANT FM's V10.9.41):
 *   voices     every preset through the part's voices (trk_note_on, track_render): sounding, bounded, no DC
 *   extremes   every knob at 0 and full, notes 0 .. 127: bounded (run under UBSan too)
 *   yoy        the peak moves on each step: at the step's middle the 2 .. 4 kHz band over its edges' (YOY open
 *              2.5 kHz, closed 1.6); AMOUNT 0 still
 *   the note   the gesture from the note's start: a note struck on another beat the same samples
 *   PATTERN    E3: its gaps (each step's last eighth) silent, the rest a third; STEADY never silent
 *   SUB        the sine under it: the fundamental's energy with SUB 127 over SUB 0
 *   TALK       (V9) the formants at the vowels': EE closed (F2 2 .. 2.6 kHz over 0.8 .. 1.2 kHz), OH open (the reverse);
 *              ATTACK T: a burst over 4 kHz in the note's first 10 ms; W: the onset's first 20 ms darker than Y's
 *   shapes     (V10) WOW open at its step's start (2..4 kHz there x its middle's), RISE closed there; DROP an octave
 *              under the note (its half harmonics); STUTTER four gaps a step
 *   screen     the wave mt_wave_now draws: bounded, named
 *   cc -O2 -Ibuild/gen -Ifirmware/src -Itests -o build/mutant_test tests/mutant_test.c -lm && build/mutant_test */
#include <stdarg.h>
#include <math.h>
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
#define NB 700u                                          /* blocks: ~1 s */
static int32_t Y[NB * CTL];
/* a preset's note through the voices for nb blocks into y, the song's beat from b0 (Q16) */
static void play(uint32_t p, uint32_t note, uint32_t nb, int32_t *y, void (*tweak)(track_t *), uint32_t b0)
{
    track_t *t = &trk[0];
    static int32_t blk[CTL];
    uint32_t b, bs;
    memset(trk, 0, sizeof trk);
    host_tracks_init();
    host_preset(t, ENGI_MUTANT, p);
    bs = beat_samples();
    t->p[P_DIST] = t->p[P_CHOR] = t->p[P_DLY] = t->p[P_REV] = 0;
    if (tweak) tweak(t);
    deq_beat = b0;
    trk_note_on(t, (int)note, 100);
    for (b = 0; b < nb; b++) {
        memset(blk, 0, sizeof blk);
        track_render(t, blk, CTL);
        deq_beat += (CTL << 16) / bs;
        memcpy(y + b * CTL, blk, sizeof blk);
    }
}
static double rms(const int32_t *y, uint32_t a, uint32_t b)
{
    double s = 0;
    uint32_t i;
    for (i = a; i < b; i++) s += (double)y[i] * y[i];
    return sqrt(s / (b - a ? b - a : 1));
}
/* the energy of y[a..a+n) between f0 and f1 Hz (a direct DFT on a Hann window, every 4 Hz) */
static double band(const int32_t *y, uint32_t a, uint32_t n, double f0, double f1)
{
    double e = 0, f;
    uint32_t i;
    for (f = f0; f < f1; f += 4.0) {
        double re = 0, im = 0, w = 2 * M_PI * f / 44100.0;
        for (i = 0; i < n; i++) {
            double h = 0.5 - 0.5 * cos(2 * M_PI * i / n), x = y[a + i] * h;
            re += x * cos(w * i); im -= x * sin(w * i);
        }
        e += re * re + im * im;
    }
    return e;
}
static int32_t kn[8];
static void knobs(track_t *t) { uint32_t k; for (k = 0; k < 8u; k++) if (kn[k] >= 0) t->p[P_E0 + k] = (int16_t)kn[k]; }
static void sub0(track_t *t) { t->p[P_MORPH] = 0; }
static void am0(track_t *t) { t->p[P_E6] = 0; t->p[P_E0] = 0; }   /* (WUB: no twin beating) */
static void pat_e3(track_t *t) { t->p[P_E4] = 1; t->p[P_E5] = 1; }
static void sh_base(track_t *t) { t->p[P_MORPH] = 0; t->p[P_E0] = 0; t->p[P_E5] = 0; t->p[P_E6] = 127; t->p[P_E2] = 0; }
static void sh_wow(track_t *t) { sh_base(t); t->p[P_E4] = 4; }
static void sh_rise(track_t *t) { sh_base(t); t->p[P_E4] = 7; }
static void sh_stut(track_t *t) { sh_base(t); t->p[P_E4] = 6; }
static void sh_drop(track_t *t) { sh_base(t); t->p[P_E0] = 127; t->p[P_E6] = 0; t->p[P_E1] = 100; }
static void talk_base(track_t *t) { t->p[P_MORPH] = 0; t->p[P_E0] = 0; t->p[P_E7] = 0; t->p[P_E4] = 0; t->p[P_KEY] = 0; }
static void talk_closed(track_t *t) { talk_base(t); t->p[P_E6] = 0; }
static void talk_open(track_t *t) { talk_base(t); t->p[P_E6] = 127; t->p[P_E5] = 0; }   /* (1/2: a slow yoy, its middle at 0.5 s) */
static void talk_t(track_t *t) { talk_base(t); t->p[P_E6] = 0; t->p[P_KEY] = 1; }
static void talk_off(track_t *t) { talk_base(t); t->p[P_E6] = 0; }
static void talk_w(track_t *t) { talk_base(t); t->p[P_E6] = 0; t->p[P_KEY] = 4; }
static void talk_y(track_t *t) { talk_base(t); t->p[P_E6] = 0; t->p[P_KEY] = 5; }

int main(int argc, char **argv)
{
    uint32_t p, k, i;
    (void)argc; (void)argv;
    {   /* every preset through the part's voices */
        for (p = 0; p < ENG_MUTANT.npresets; p++) {
            double dc = 0, r;
            int32_t pk = 0;
            play(p, 36u, NB, Y, 0, 0);
            for (i = 4410; i < NB * CTL; i++) { dc += Y[i]; if (abs(Y[i]) > pk) pk = abs(Y[i]); }
            dc /= NB * CTL - 4410; r = rms(Y, 4410, NB * CTL);
            ok(r > 2000 && pk < 2000000 && fabs(dc) < r * 0.05, "voices: %-6s sounds (rms %.0f), bounded (peak %d), no DC (%.0f)",
               ENG_MUTANT.presets[p].name, r, pk, dc);
        }
    }
    {   /* extremes */
        static const int32_t V[2] = {0, 127};
        int bad = 0;
        uint32_t c, nt;
        for (c = 0; c < 256u; c += 17u)
            for (nt = 0; nt < 128u; nt += 21u) {
                int32_t pk = 0;
                for (k = 0; k < 8u; k++) kn[k] = V[(c >> k) & 1u];
                kn[4] = kn[4] ? 7 : 0; kn[5] = kn[5] ? 5 : 0; kn[7] = kn[7] ? 13 : 0;   /* (V10: RISE, UHI) */
                play(0, nt, 120u, Y, knobs, 0);
                for (i = 0; i < 120u * CTL; i++) if (abs(Y[i]) > pk) pk = abs(Y[i]);
                if (pk >= 2000000) bad++;
            }
        ok(!bad, "extremes: every knob at 0 and full, notes 0 .. 127: bounded (%d over)", bad);
    }
    {   /* the yoy: YOY STEADY 1/8 (two steps a beat at 120: 11025 samples), the middle's 2..4 kHz over the edges' */
        uint32_t st = 11025u, s, n = 2048u;
        double mid = 0, edge = 0, mid0 = 0, edge0 = 0;
        play(0, 36u, NB, Y, 0, 0);
        for (s = 1; s < 3u; s++) {
            mid += band(Y, s * st + st / 2 - n / 2, n, 2000, 4000);
            edge += band(Y, s * st - n / 2, n, 2000, 4000);
        }
        ok(mid > 2.0 * edge, "yoy: the peak open at the step's middle (2..4 kHz x%.1f its edges', 2 or more)", mid / (edge + 1));
        play(0, 36u, NB, Y, am0, 0);
        for (s = 1; s < 3u; s++) {
            mid0 += band(Y, s * st + st / 2 - n / 2, n, 2000, 4000);
            edge0 += band(Y, s * st - n / 2, n, 2000, 4000);
        }
        ok(mid0 < 1.3 * edge0 && edge0 < 1.3 * mid0, "yoy: AMOUNT 0 (on WUB) still (middle / edge %.2f)", mid0 / (edge0 + 1));
    }
    {   /* the gesture from the note's start: the same note on another beat, the same samples */
        static int32_t Z[200u * CTL];
        int same = 1;
        play(0, 36u, 200u, Y, 0, 0);
        play(0, 36u, 200u, Z, 0, 0x2A000u);
        for (i = 0; i < 200u * CTL; i++) if (Y[i] != Z[i]) { same = 0; break; }
        ok(same, "the note: struck on another beat (2.63 beats on), the same samples");
    }
    {   /* PATTERN E3 at 1/4 (a step a beat: 22050 samples): each step's last eighth silent, the rest a third */
        uint32_t st = 22050u, s;
        double g = 0, on = 0;
        play(0, 36u, NB, Y, pat_e3, 0);
        for (s = 0; s < 1u; s++) {
            g += rms(Y, s * st + st * 15 / 16 - 400, s * st + st * 15 / 16 + 400);
            on += rms(Y, s * st + st / 2 - 2000, s * st + st / 2 + 2000);
        }
        ok(g < on * 0.02, "PATTERN: E3's gap silent (%.0f against %.0f)", g, on);
        play(0, 36u, NB, Y, 0, 0);
        ok(rms(Y, 11025u * 15 / 16 + 11025u - 400, 11025u * 15 / 16 + 11025u + 400) > 1000, "PATTERN: STEADY never silent");
    }
    {   /* SUB */
        double a, b;
        play(0, 36u, 300u, Y, 0, 0);
        a = band(Y, 8192, 8192, 60, 72);
        play(0, 36u, 300u, Y, sub0, 0);
        b = band(Y, 8192, 8192, 60, 72);
        ok(a > 2.0 * b, "SUB: the note's fundamental with SUB 127 x%.1f SUB 0's (2 or more)", a / (b + 1));
    }
    {   /* (V9) TALK: TALKER (YOY: EE closed, OH open), SUB 0, WUB under it (no twin) */
        static void (*tw)(track_t *);
        double e2, e1, o2, o1, a0, a1;
        uint32_t tp = 6u;
        play(tp, 36u, 120u, Y, 0, 0);
        (void)tw;
        for (p = 0; p < ENG_MUTANT.npresets; p++) if (!strcmp(ENG_MUTANT.presets[p].name, "TALKER")) tp = p;
        play(tp, 36u, 300u, Y, talk_closed, 0);
        e2 = band(Y, 8192, 4096, 2000, 2600); e1 = band(Y, 8192, 4096, 800, 1200);
        play(tp, 36u, 500u, Y, talk_open, 0);           /* (the step's middle: 0.5 s) */
        o2 = band(Y, 20000, 4096, 2000, 2600); o1 = band(Y, 20000, 4096, 800, 1200);
        ok(e2 / (e1 + 1) > 2 * (o2 / (o1 + 1)), "TALK: the vowel moves: 2..2.6 kHz over 0.8..1.2 kHz, EE closed x%.1f OH open's (2 or more)",
           (e2 / (e1 + 1)) / (o2 / (o1 + 1) + 1e-9));
        play(tp, 36u, 40u, Y, talk_t, 0); a1 = band(Y, 0, 441, 4000, 8000);
        play(tp, 36u, 40u, Y, talk_off, 0); a0 = band(Y, 0, 441, 4000, 8000);
        ok(a1 > 3 * a0, "TALK: ATTACK T a burst over 4 kHz in the first 10 ms (x%.1f OFF's)", a1 / (a0 + 1));
        play(tp, 36u, 40u, Y, talk_w, 0); a0 = band(Y, 220, 882, 1800, 3000) / (band(Y, 220, 882, 450, 800) + 1);
        play(tp, 36u, 40u, Y, talk_y, 0); a1 = band(Y, 220, 882, 1800, 3000) / (band(Y, 220, 882, 450, 800) + 1);
        ok(a1 > 2 * a0, "TALK: the onset's mouth: Y's 2..3 kHz over 0.45..0.8 x%.1f W's in its first 25 ms", a1 / (a0 + 1e-12));
    }
    {   /* (V10) the shapes: 1/2 (a step: 1 s), FILTER YOY, WAVE WUB (no twin) */
        double s0, s1, h, f;
        uint32_t g, gaps = 0;
        play(0, 36u, 700u, Y, sh_wow, 0);
        s0 = band(Y, 2048, 2048, 2000, 4000); s1 = band(Y, 22050 - 1024, 2048, 2000, 4000);
        play(0, 36u, 700u, Y, sh_rise, 0);
        h = band(Y, 2048, 2048, 2000, 4000); f = band(Y, 44100 - 4096, 2048, 2000, 4000);
        ok(s0 > 1.5 * s1 && f > 1.5 * h, "shapes: WOW open at its start (x%.1f its middle), RISE open at its end (x%.1f its start)", s0 / (s1 + 1), f / (h + 1));
        play(0, 36u, 700u, Y, sh_drop, 0);
        h = band(Y, 8192, 8192, 30, 36); f = band(Y, 8192, 8192, 60, 72);
        ok(h > 0.1 * f, "shapes: DROP an octave under the note (32.7 Hz x%.2f the note's 65.4)", h / (f + 1));
        play(0, 36u, 700u, Y, sh_stut, 0);
        for (g = 0; g < 4u; g++) if (rms(Y, g * 11025u + 10400u, g * 11025u + 10800u) < 50) gaps++;
        ok(gaps == 4u, "shapes: STUTTER at 1/2: four gaps in its step (%u)", gaps);
    }
    {   /* the screen */
        static int16_t w[96];
        const char *nm;
        int good = 1;
        trk[0].p[P_E0] = 0;
        for (k = 0; k <= 127u; k += 9u) {
            trk[0].p[P_E0] = (int16_t)k; trk[0].p[P_E1] = (int16_t)(127u - k);
            nm = mt_wave_now(&trk[0], w, 96u);
            if (!nm || !nm[0]) good = 0;
        }
        ok(good, "screen: the wave drawn, named");
    }
    printf("mutant: %s\n", fails ? "FAILED" : "all ok");
    return fails ? 1 : 0;
}
