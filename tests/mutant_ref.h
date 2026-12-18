/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Juan Ignacio Antonucci (Juan Jiant) */
/* MUTANT V4 HARMONIC: the approved prototype's bass() (docs/mutant/MUTANT-V4-Harmonic.html), line for line in double
 * precision, as the host's reference. Not firmware: tests/mutant_test.c checks it against the HTML's own output
 * (tools/mutant/v4_golden.mjs) and the fixed-point engine (firmware/src/eng_mutant.c) against it. The tables are passed
 * in (the HTML's float banks, or the firmware's quantized ones: the quantization study). */
#include <math.h>
#include <stdint.h>

typedef struct {
    const float *bank;           /* 8 x 16 x 128 (family, frame, sample) */
    const float *pat;            /* 12 x 64 */
    double sr;
    int nfr;                     /* frames a family (16: V4; 8: a smaller table, z scaled) */
    double f;                    /* the oscillator's frequency (the HTML: 440 * 2^((note - 69) / 12) / 2) */
    double phase, mod, pre, low, mid, post, dc, env[2], smooth[8], gg, hh, gate;
} mref_t;

static double mr_cl(double x, double a, double b) { return x < a ? a : x > b ? b : x; }
static double mr_mix(double a, double b, double t) { return a + (b - a) * t; }
static double mr_frac(double x) { return x - floor(x); }
static double mr_sin(double x) { return sin(2 * M_PI * x); }
static double mr_curve(const mref_t *r, int k, double p)
{
    double q = mr_frac(p) * 64;
    int i = (int)q;
    return mr_mix(r->pat[k * 64 + i], r->pat[k * 64 + ((i + 1) & 63)], q - i);
}
static double mr_gesture(const mref_t *r, double k, double p)
{
    int j = (int)k;
    return mr_mix(mr_curve(r, j, p), mr_curve(r, j + 1 < 11 ? j + 1 : 11, p), k - j);
}
static double mr_read(const float *b, double z, double p, int nfr)
{
    double q = mr_frac(p) * 128, zc = mr_cl(z * (nfr - 1) / 15.0, 0, nfr - 1), r;
    int i = (int)q, n = (i + 1) & 127, j = (int)zc, k = j + 1 < nfr - 1 ? j + 1 : nfr - 1;
    r = q - i;
    return mr_mix(mr_mix(b[j * 128 + i], b[j * 128 + n], r), mr_mix(b[k * 128 + i], b[k * 128 + n], r), zc - j);
}
static double mr_coef(double sr, double hz) { return 1 - exp(-2 * M_PI * hz / sr); }

static void mref_init(mref_t *r, const float *bank, const float *pat, double sr, int note, const double mac[8])
{
    int k;
    r->bank = bank; r->pat = pat; r->sr = sr; r->nfr = r->nfr == 8 ? 8 : 16;
    r->f = 440 * pow(2, (note - 69) / 12.0) / 2;
    r->phase = r->mod = r->pre = r->low = r->mid = r->post = r->dc = 0;
    r->env[0] = r->env[1] = .12;
    for (k = 0; k < 8; k++) r->smooth[k] = mac[k];
    r->gg = r->hh = r->gate = 0;
}
/* one sample; target: the eight macros 0..1 (DNA MUTATE FORMANT RAGE PATTERN RATE DEPTH FLOW) */
static double mref_tick(mref_t *r, const double target[8])
{
    double sr = r->sr, cpre = mr_coef(sr, 85), clow = mr_coef(sr, 260), cenvA = mr_coef(sr, 45), cenvR = mr_coef(sr, 5),
           cm = mr_coef(sr, 95);
    int k, b, j, kk;
    for (k = 0; k < 8; k++) r->smooth[k] += (target[k] - r->smooth[k]) * cm;
    double dna = r->smooth[0], mu = r->smooth[1], fo = r->smooth[2], ra = r->smooth[3], pat = r->smooth[4],
           rate = r->smooth[5], depth = r->smooth[6], flow = r->smooth[7];
    r->phase = mr_frac(r->phase + r->f / sr);
    r->mod = mr_frac(r->mod + (.15 + rate * rate * 15) / sr);
    double m = mr_frac(r->mod + flow * .09 * mr_sin(r->mod * 2)), pk = pat * 11;
    r->gg += (mr_gesture(r, pk, m) - r->gg) * cm;
    r->hh += (mr_gesture(r, pk, m + .12 + flow * .23) - r->hh) * cm;
    r->gate += (mr_gesture(r, pk, m + .04) - r->gate) * cm;
    double d = dna * 7;
    j = (int)d; kk = j + 1 < 7 ? j + 1 : 7;
    double z = mr_cl(.12 + mu * .55 + depth * (r->gg - .5) * .85 + (fo - .5) * .24, 0, 1) * 15;
    double p = r->phase + mu * .018 * mr_sin(r->phase * 2) * (.35 + .65 * r->hh);
    double y = mr_mix(mr_read(r->bank + j * 128 * r->nfr, z, p, r->nfr), mr_read(r->bank + kk * 128 * r->nfr, z, p, r->nfr), d - j);
    r->pre += (y - r->pre) * cpre; y -= r->pre;
    r->low += (y - r->low) * clow;
    r->mid += (y - r->mid) * mr_coef(sr, 650 + fo * 2100 + depth * r->hh * 500);
    double body = r->mid - r->low, air = y - r->mid, drive = 1 + ra * 5;
    body = tanh(body * drive + .05 * ra) - tanh(.05 * ra);
    air = tanh(air * (1 + ra * 1.2)) * .35;
    double bands[2] = {r->low * .65 + body, air}, sum = 0;
    for (b = 0; b < 2; b++) {
        double mm = fabs(bands[b]);
        r->env[b] += (mm - r->env[b]) * (mm > r->env[b] ? cenvA : cenvR);
        sum += bands[b] * mr_cl(pow(.25 / (r->env[b] > .08 ? r->env[b] : .08), .38), .55, 1.55);
    }
    r->dc += (sum - r->dc) * mr_coef(sr, 25);
    r->post += (sum - r->dc - r->post) * mr_coef(sr, 1900 + fo * 2600);
    double sub = mr_sin(r->phase) * .43;
    double signal = (r->post * .75 + sub) * (1 - depth * .85 + depth * .85 * r->gate);
    return tanh(signal * (1.25 + ra * .85)) * .78;
}
