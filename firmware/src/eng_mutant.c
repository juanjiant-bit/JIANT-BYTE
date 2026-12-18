/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Juan Ignacio Antonucci (Juan Jiant) */
/* (MUTANT, engine 21) MUTANT V4 HARMONIC: the approved prototype (docs/mutant/MUTANT-V4-Harmonic.html, its bass()) in
 * fixed point. A dubstep / neuro bass: eight timbre families, each sixteen frames of 24 phase-coherent harmonics, read
 * through a wavetable and moved by twelve modulation patterns; a split into low, body and air bands, the body driven,
 * the bands levelled, a sine sub under it all, a gate from the pattern. Eight macros, 0..100 (the prototype's sliders,
 * their 0.01 steps):
 *   DNA      the family, continuous: REESE GROWL TEAROUT RIDDIM NEURO SCREAM ALIEN LIQUID (two neighbours mixed)
 *   MUTATE   the frame (z) and a slight phase modulation          FORMANT  the frame, the mid band's and the post LP's corners
 *   RAGE     the body's drive, the air's, the output's            PATTERN  the movement, continuous across the twelve
 *   RATE     the movement's speed, 0.15 + 15 x RATE^2 Hz (free, not the tempo's)
 *   DEPTH    how far the pattern moves the frame and the gate     FLOW     the pattern's phase bent, its three taps apart
 * As the prototype: the oscillator an octave under the note played (440 x 2^((n - 69) / 12) / 2), no oversampling.
 * The tables (mutant_tab.h, tools/mutant/gen_mutant.py): every frame is the HTML's sum of 24 sines with the family's
 * fixed phases over its peak, so a frame is stored as its 24 amplitudes (6 KB for the 128 frames, not 32 KB of int16
 * samples) and the two points of the 128-point table a sample reads are summed when the phase reaches them (mt_pts):
 * the same table, interpolated as the HTML interpolates it. tests/mutant_test.c measures it against the HTML's output.
 * Per sample (32-bit only: the FM-1's inlined 64-bit products beside loads corrupt registers, core.h mul64): the read
 * (two families x two frames x two points), the phase modulation, the bands, the drive, the two band levellers, the DC
 * blocker, the post low-pass, the sub, the gate, the output's tanh. Every MT_SUB samples (mt_ctl): the macros' ramp,
 * the pattern's phase and its three gestures smoothed at 95 Hz, the frame z, the phase modulation's depth, the mid
 * band's corner and the gate (each ramped across the samples), the drives.
 * State: v->ph[0] the oscillator's phase, ph[1] the pattern's, ph[2] two gestures (gg | hh << 16, Q16); v->s[0..4]
 * the high-pass, low band, mid band, post low-pass and DC blocker (Q24), s[5] s[6] the bands' envelopes (Q24), s[7] the
 * gate's gesture (Q16; bit 30 the half LSB of the octave-down phase). A part: the macros' values at the block's start and end (mt_tr, 16 words), nothing more */
/* (flash) the 6 KB of amplitudes in the Bluetooth segment's data (as VOICE's dictionary and ABOUT's texts were: the
 * slot is full); read through the plain XIP window bt_hw_seg() sets at power-on, before the sound starts. Without
 * the segment (a torn install) MUTANT is silent, as the segment's other code is absent */
#define MT_AMP_AT BTAPP_RO
#include "mutant_tab.h"
#ifndef ENGI_MUTANT
#define ENGI_MUTANT 21u
#endif
#define MT_SUB 8u                                        /* samples a control step (mt_ctl) */
enum { MT_DNA, MT_MUT, MT_FOR, MT_RAGE, MT_PAT_, MT_RATE, MT_DEPTH, MT_FLOW };
static struct { int32_t a[8], b[8]; uint32_t on, b24, bi; } mt_tr[NTRK];   /* (V5.3) b24 the block's beat (Q24), bi a
                                                         * sample's (Q24 beats) */   /* the macros, Q24 (1 << 24 = 1): their smoothed values
                                                         * at the block's start (a) and the knobs' (b): within the block
                                                         * b + (a - b) (1 - c)^n, as the HTML's one-pole sample by sample */
/* (V5.2) BANK OG's voice state past v->s[]: the unison's phase, the two moving mid formants (state-variable filters'
 * low-pass and band-pass, Q24) */
static struct { uint32_t ph2; int32_t f[4]; int16_t F[2]; uint16_t gs, pad; uint32_t nb; } mt_vx[NTRK][NVOICE];   /* (V5.5)
                                                         * nb the beat its note was struck on (OG RT) */   /* (V5.3) F the
                                                         * formants' coefficients where they were, gs the gate smoothed */
/* (V5.3) BANK OG's motion on the tempo: the pattern's phase from the transport's beat (fx.c mac_tick's deq_beat, Q16; its
 * own clock at the tempo while stopped), RATE quantized to MT_DIV (cycles a beat, Q16: 1/1 1/2 1/4 1/4T 1/8 1/8T 1/16
 * 1/16T 1/32 as a wobble's note), and each pattern a euclidean rhythm of the rate on the bar's sixteen 1/16 steps:
 * on its hits the wobble m2 / 2 times as fast (MT_EUC: hits, rotation, m2; FLOW rotates it on). The phase the integral
 * of the rate over the bar, continuous through every step and bar (wrapping in Q32 turns), the same at every note */
static uint32_t deq_beat;                                /* (fx.c) */
static uint32_t beat_samples(void);                      /* (fx.c) */
static const uint32_t MT_DIV[9] = {16384, 32768, 65536, 98304, 131072, 196608, 262144, 393216, 524288};
static const uint8_t MT_EUC[12][3] MT_AMP_AT = {     /* (the Bluetooth segment's data, as MT_AMP and MT_GAIN) */
   {0, 0, 2}, {3, 0, 4}, {5, 0, 4}, {7, 0, 4}, {3, 2, 8}, {5, 1, 3},
                                      {4, 2, 4}, {5, 0, 6}, {9, 0, 4}, {3, 0, 1}, {7, 3, 8}, {11, 0, 6}};
static __attribute__((noinline)) uint32_t mt_sphase(uint32_t b24, const int32_t *mc)
{
    uint32_t st = b24 >> 22, fr = (b24 >> 6) & 0xFFFFu, s = st & 15u, j, w = 0, c, ch, k, r;
    uint32_t pi = ((uint32_t)clamp(mc[MT_PAT_], 0, 65536) * 11u + 32768u) >> 16, ri = ((uint32_t)clamp(mc[MT_RATE], 0, 65536) * 9u) >> 16;
    const uint8_t *e = MT_EUC[pi > 11u ? 11u : pi];
    c = MT_DIV[ri > 8u ? 8u : ri] >> 2;                  /* (turns a 1/16 step, Q16) */
    ch = (c * e[2]) >> 1;
    k = e[0];
    r = e[1] + (((uint32_t)clamp(mc[MT_FLOW], 0, 65536) * 15u) >> 16);
    for (j = 0; j < s; j++)
        w += (((j + r) * k) & 15u) < k ? ch : c;
    w = (w << 16) + ((((s + r) * k) & 15u) < k ? ch : c) * fr;
    return (st >> 4) * (((16u - k) * c + k * ch) << 16) + w;   /* (the bars before, then this one's) */
}
/* 2^x, x Q16 (0 .. 4), Q16 out (within 0.2 %) */
static inline uint32_t mt_exp2(int32_t x)
{
    uint32_t i = (uint32_t)x >> 16, f = (uint32_t)x & 0xFFFFu;
    return (65536u + ((f * (43028u + ((f * 22508u) >> 16))) >> 16)) << i;
}
/* a state-variable band-pass's coefficient 2 sin(pi f / fs) for f in Hz (the rate hs folded in), Q15, kept stable */
static inline int32_t mt_svc(uint32_t hz, uint32_t hs)
{
    int32_t c = sine_i((hz << hs) * 48696u) * 2;
    return c > 28000 ? 28000 : c;
}

static inline int32_t mt_m(int32_t a, uint32_t k) { return mulq16(a, k); }   /* a x k / 65536, k < 65536 (dsp.c) */
/* a x k / 65536 for k up to 2^19 (a drive, 1 .. 6): its whole part a product, the rest mulq16 */
static inline int32_t mt_mk(int32_t a, uint32_t k) { return a * (int32_t)(k >> 16) + mulq16(a, k & 0xFFFFu); }
/* x c for a signal x (Q24, |x| < 4) and c Q15 (< 1): one 32-bit product, the signal to 2^-14 (the one-poles whose
 * coefficient is no tiny one, the drives, the levels: mt_m's two products where it matters, the DC and the envelopes) */
static inline int32_t mt_p(int32_t x, int32_t c15) { return ((x >> 10) * c15) >> 5; }
/* x k for k a drive Q12 (1 .. 6, < 2^15): ((x >> 10) k) >> 2, |x| < 4 */
static inline int32_t mt_d(int32_t x, int32_t k12) { return ((x >> 10) * k12) >> 2; }
/* tanh of a Q24 value, Q15 (MT_TANH: 64 points a unit to 8, interpolated) */
static inline int32_t mt_tanh(int32_t x)
{
    uint32_t a = (uint32_t)(x < 0 ? -x : x), i = a >> 18;
    int32_t y;
    if (i >= 512u)
        y = 32767;
    else
        y = MT_TANH[i] + (((MT_TANH[i + 1u] - MT_TANH[i]) * (int32_t)((a >> 3) & 0x7FFFu)) >> 15);
    return x < 0 ? -y : y;
}
/* a band leveller's gain for its envelope e (Q24), Q15 */
static inline uint32_t mt_gain(int32_t e)
{
    uint32_t i = (uint32_t)e >> 17;
    if (e < 0) return MT_GAIN[0];
    if (i >= 160u) return MT_GAIN[160];
    return (uint32_t)(MT_GAIN[i] + (((MT_GAIN[i + 1u] - MT_GAIN[i]) * (int32_t)(((uint32_t)e >> 2) & 0x7FFFu)) >> 15));
}
/* a one-pole's coefficient for hz8 (Hz x 256, at 44.1 kHz: the caller's rate folded in), Q16 */
static inline uint32_t mt_coef(uint32_t hz8)
{
    uint32_t i = hz8 >> 16;
    if (i >= 80u) return MT_COEF[80];
    return MT_COEF[i] + (uint32_t)(((int32_t)(MT_COEF[i + 1u] - MT_COEF[i]) * (int32_t)((hz8 >> 1) & 0x7FFFu)) >> 15);
}
/* pattern k's curve at phase p (Q32 turns), Q16 */
static inline int32_t mt_curve(uint32_t k, uint32_t p)
{
    const uint16_t *c = MT_PAT + k * 64u;
    uint32_t q = p >> 26;
    int32_t a = c[q];
    return a + (((c[(q + 1u) & 63u] - a) * (int32_t)((p >> 11) & 0x7FFFu)) >> 15);
}
/* the gesture: pk (Q16, 0 .. 11) between two neighbouring patterns, at p */
static inline int32_t mt_gesture(int32_t pk, uint32_t p)
{
    uint32_t j = (uint32_t)pk >> 16, k = j < 11u ? j + 1u : 11u;
    int32_t a = mt_curve(j, p), b = mt_curve(k, p);
    return a + (((b - a) * (int32_t)((pk >> 1) & 0x7FFF)) >> 15);
}
/* point i of frames j and j + 1 (k) of family f: the 128-point table's, Q15 (sum of the 24 harmonics, each
 * sin(h i 2 pi / 128 + phi): the frame's amplitudes, the family's phases) */
static __attribute__((noinline)) void mt_pts(uint32_t f, uint32_t j, uint32_t k, uint32_t i, int32_t *y)
{
    const int16_t *aj, *ak, *ph;
    uint32_t h, x = 0;
    int32_t sj = 0, sk = 0;
    aj = MT_AMP + (f * MT_NFR + j) * MT_NH; ak = MT_AMP + (f * MT_NFR + k) * MT_NH; ph = MT_PH + f * MT_NH * 2u;
    for (h = 0; h < MT_NH; h++) {
        int32_t T;
        x = (x + i) & 127u;                              /* (h + 1) i mod 128 */
        T = (MT_SIN[x] * ph[2u * h] + MT_SIN[(x + 32u) & 127u] * ph[2u * h + 1u] + 16384) >> 15;
        sj += (aj[h] * T) >> 6;
        sk += (ak[h] * T) >> 6;
    }
    /* the sums are y x MT_AS x 32767 / 64 = y x 15728160: x 2^24 / that (1 + 4369 / 65536), Q24, rounded to Q15 */
    y[0] = (sj + mulq16(sj, 4369u) + 256) >> 9;
    y[1] = (sk + mulq16(sk, 4369u) + 256) >> 9;
}

/* (V5.5) sin(2 pi ph / 2^32) Q15 by a polynomial (the parabola 4x(1 - |x|) refined: within 0.1 %), no table read: the
 * modulators', the windows' and BANK OG's sub (the carriers keep sine_i's table, exact) */
static inline int32_t mt_psin(uint32_t ph)
{
    int32_t x = (int32_t)ph >> 16, y = (x * (32767 - (x < 0 ? -x : x))) >> 13, ay = y < 0 ? -y : y;
    return y + ((((y * ay) >> 15) - y) * 7373 >> 15);
}
/* (MUTANT V5.4) BANK OG: eight families, each a different class of waveform (the owner: DNA far wider, the families far
 * apart), each a formula of the phase at the sample (no table stored), the frame z (0 .. 1) its morph; DNA walks them
 * from the roundest to the most broken. P the phase (Q32 turns), z Q16; Q15 out, within +-1.
 *   WUB     sin(P + I sin P), I .15 .. 1.6: a sine to a soft saw     PULSE   a sine squared off at a threshold: 50 % .. 5 %
 *   SAW     a saw and its octave shifted by z (reese's raw)          YOY     sin(P + I sin 2P), I 0.5 .. 6 (FM growl)
 *   VOWEL   A E I O U's formant pair walked by z                     FOLD    a sine folded, sin(g sin P pi / 2), g 1 .. 8
 *   SYNC    a saw synced at 1 .. 8x, windowed (screech)              CRUSH   FM on a phase stepped 64 .. 4 times a cycle
 * And each its voicing (MT_OGV, mixed between neighbours as the waves are): the layer's level and family, the
 * detune, the formants, the body's drive, the air, the post low-pass, the sub */
static inline uint32_t mt_tw(int32_t x, uint32_t k) { return (uint32_t)x * k; }   /* (a phase offset, wrapping as turns) */
/* F x P for F Q12 (wrapping as turns: what a sine of it needs) */
static inline uint32_t mt_fp(uint32_t P, uint32_t f12) { return (P >> 12) * f12; }
static int32_t mt_ogp(uint32_t f, int32_t z, uint32_t P);
static __attribute__((noinline)) int32_t mt_ogp(uint32_t f, int32_t z, uint32_t P)
{
    int32_t s1, win, y, a;                               /* sin P; (1 - cos P) / 2: each read where its family needs it (V5.5:
                                                         * two table reads saved where it does not) */
    switch (f & 7u) {
    case 0:                                              /* WUB: I = .15 + 1.45 z (Q12) */
        a = 614 + ((z * 5939) >> 16);
        return sine_i(P + mt_tw((a * mt_psin(P)) >> 12, 20861u));
    case 1:                                              /* PULSE: the sine over a threshold .9 z, x6, clipped */
        y = (mt_psin(P) - ((z * 29491) >> 16)) * 6;
        return y > 28000 ? 28000 : y < -28000 ? -28000 : y;
    case 2: {                                            /* SAW: .75 saw(P) + .25 z saw(2P + z / 2) */
        int32_t b = (int32_t)(((P << 1) + ((uint32_t)z << 15)) >> 16) - 32768;
        a = (int32_t)(P >> 16) - 32768;
        return ((a * 3) >> 2) + ((b * (z >> 2)) >> 16);
    }
    case 3:                                              /* YOY: I = 0.5 + 5.5 z (Q12), the offset I sin(2P) / 2 pi */
        a = 2048 + ((z * 22528) >> 16);
        return sine_i(P + mt_tw((a * mt_psin(P << 1)) >> 12, 20861u));
    case 4: {                                            /* VOWEL: the formants of A E I O U (z the walk), in harmonics */
        static const uint8_t F1[5] = {7, 4, 2, 4, 3}, F2[5] = {11, 18, 22, 8, 6};
        uint32_t w = (uint32_t)z * 4u, k = w >> 16, q = k < 4u ? k + 1u : 4u, fr = (w >> 4) & 0xFFFu;
        uint32_t f1 = (F1[k] << 12) + ((uint32_t)(F1[q] - F1[k]) * fr), f2 = (F2[k] << 12) + (uint32_t)((int32_t)(F2[q] - F2[k]) * (int32_t)fr);
        s1 = mt_psin(P); win = (32767 - mt_psin(P + 0x40000000u)) >> 1;
        y = (sine_i(mt_fp(P, f1)) + ((sine_i(mt_fp(P, f2)) * 19661) >> 15)) >> 1;
        return ((y * win) >> 15) + ((s1 * 13107) >> 15);
    }
    case 5:                                              /* FOLD: g = 1 + 7 z (Q12): turns g s / 4 */
        a = 4096 + ((z * 28672) >> 16);
        return sine_i(mt_tw((a * mt_psin(P)) >> 12, 32768u));
    case 6: {                                            /* SYNC: R = 1 + 7 z, a saw at R P, windowed */
        uint32_t r = 4096u + (((uint32_t)z * 28672u) >> 16);
        win = (32767 - mt_psin(P + 0x40000000u)) >> 1;
        y = (int32_t)(mt_fp(P, r) >> 16) - 32768;
        return (y * win) >> 15;
    }
    default: {                                           /* CRUSH: the phase in 2^(6 - 4 z) steps, FM 3:1 on it */
        uint32_t q = P & ~((1u << (26u + (((uint32_t)z * 5u) >> 16))) - 1u);
        return sine_i(q + mt_tw(mt_psin(q * 3u) >> 2, 20861u));
    }
    }
}

/* the controls of a step: at its end (*c), from the voice's gestures smoothed there */
typedef struct {
    int32_t z, pm, cm, gt;                               /* frame Q16 (0 .. 15), PM depth (Q32 turns / 32768), mid corner
                                                          * (Q16 coefficient), gate (Q16) */
} mt_ctl_t;
typedef struct {
    uint32_t fa, fb, df;                                 /* the families, their mix (Q15) */
    int32_t drv, adrv, odrv, bias, tb;                   /* drives Q12, the body's bias Q24 and tanh(bias) Q15 */
    uint32_t cpost;                                      /* Q15 */
    int32_t airg;                                        /* (V5) the air band's level, Q15: .35 (V4) .. 1 with BRIGHT */
    int32_t lay, det, fmt, sub;                          /* (V5.4) BANK OG's voicing: the layer's level (Q15), the detune
                                                          * and the formants (Q8, 128 = x .5 / 1), the sub (Q8) */
    uint32_t pa, pb;                                     /* the layer's families */
} mt_cst_t;
/* (V5.4) BANK OG's voicing a family: the layer's level (/ 512), its family (that many on), the detune (/ 128), the
 * formants (/ 256), the body's drive, the air, the post low-pass's corner (each / 128), the sub (/ 256), the output's
 * drive (/ 64: the families' levels together) */
static const uint8_t MT_OGV[8][9] = {
    {30, 0, 100, 170, 50, 40, 55, 255, 255},                  /* WUB: round, dark, the sub full, the formants its vowel */
    {0, 0, 64, 110, 140, 70, 90, 230, 230},                   /* PULSE: hollow, dry, no layer */
    {128, 0, 255, 50, 110, 90, 95, 210, 160},                /* SAW: the reese, itself detuned wide, dark */
    {90, 1, 128, 255, 150, 128, 140, 180, 64},               /* YOY: talking, VOWEL under it */
    {80, 7, 128, 230, 120, 128, 128, 180, 72},               /* VOWEL: YOY under it */
    {60, 1, 100, 100, 200, 200, 200, 160, 150},               /* FOLD: metal, SYNC under it */
    {80, 1, 170, 60, 180, 255, 255, 140, 70},                /* SYNC: the screech, open, CRUSH under it */
    {50, 3, 80, 170, 230, 110, 105, 170, 80},                /* CRUSH: digital grit in the mids, SAW under it */
};
static void mt_ctl(const int32_t *mc, int32_t gg, int32_t hh, int32_t gate, uint32_t hs, mt_ctl_t *c)
{
    int32_t mu = mc[MT_MUT], fo = mc[MT_FOR], dp = mc[MT_DEPTH], d85 = mt_m(dp, 55705u), zn, hz;
    /* z = clamp(.12 + .55 MUTATE + .85 DEPTH (gg - .5) + .24 (FORMANT - .5)) x 15, in Q20 frames (each term exact to
     * its last bit: a frame's error is the read's), then Q16: 1.8 + 8.25 MUTATE + 12.75 DEPTH (gg - .5) + 3.6 (fo - .5) */
    zn = 1887437 + mu * 132 + ((((clamp(dp, 0, 65536) * (gg - 32768)) >> 8) * 51) >> 6) + (((fo - 32768) * 1843) >> 5);
    c->z = clamp(zn, 0, 15 << 20) >> 4;
    c->pm = (mt_m(mu, (uint32_t)(22938 + mt_m(hh, 42598u))) * 4718) >> 17;   /* MUTATE .018 (.35 + .65 hh) turns / 32768 */
    hz = 650 * 256 + 2100 * (fo >> 8) + ((500 * (((dp >> 4) * (hh >> 4)) >> 8)) >> 8);   /* 650 + 2100 fo + 500 depth hh, Hz x 256 */
    c->cm = (int32_t)mt_coef((uint32_t)hz << hs) << 8;   /* (Q24: ramped across the step) */
    c->gt = 65536 - mt_m(d85, (uint32_t)clamp(65536 - gate, 0, 65535));   /* 1 - .85 DEPTH + .85 DEPTH gate */
    if (c->gt > 65535) c->gt = 65535;
}
static void mt_const(const int32_t *mc, uint32_t hs, uint32_t og, int32_t br, mt_cst_t *k)
{
    int32_t d = clamp(mc[MT_DNA], 0, 65536) * 7, ra = clamp(mc[MT_RAGE], 0, 65536), fo = clamp(mc[MT_FOR], 0, 65536);
    k->fa = (uint32_t)d >> 16;
    if (k->fa > 7u) k->fa = 7u;
    k->fb = k->fa < 7u ? k->fa + 1u : 7u;
    k->df = (uint32_t)(d - (int32_t)(k->fa << 16)) >> 1;
    if (k->fb == k->fa) k->df = 0;
    k->fa += og; k->fb += og;                            /* (V5: BANK OG, families 8 .. 15) */
    k->drv = (65536 + 5 * ra + 8) >> 4;                  /* 1 + 5 ra, Q12 */
    k->adrv = (65536 + mt_m(ra, 78643u >> 1) * 2 + 8) >> 4;   /* 1 + 1.2 ra */
    k->odrv = (81920 + mt_m(ra, 55705u) + 8) >> 4;       /* 1.25 + .85 ra */
    k->bias = (ra * 13107) >> 10;                        /* .05 ra, Q24 */
    k->tb = mt_tanh(k->bias);
    /* (V5) BRIGHT (br 0 .. 127 << 8: the part's MORPH, slewed) opens the post low-pass up to +14 kHz and the air to 1 */
    k->cpost = (mt_coef((uint32_t)(1900 * 256 + 2600 * (fo >> 8) + (br >> 8) * 28220) << hs) + 1u) >> 1;
    k->airg = 11469 + (((br >> 8) * 21298) >> 7);
    if (og) {                                            /* (V5.4) the families' voicing, mixed as the waves are */
        const uint8_t *A = MT_OGV[k->fa & 7u], *B = MT_OGV[k->fb & 7u];
        int32_t v[9], j;
        for (j = 0; j < 9; j++)
            v[j] = A[j] + (((B[j] - A[j]) * (int32_t)k->df) >> 15);
        k->lay = v[0] * 64; k->det = v[2]; k->fmt = v[3]; k->sub = v[7];
        k->pa = og + ((k->fa + A[1]) & 7u); k->pb = og + ((k->fb + B[1]) & 7u);
        k->drv = (k->drv * v[4]) >> 7;
        k->odrv = (k->odrv * v[8]) >> 6;
        if (k->drv > 28000) k->drv = 28000;
        k->airg = (k->airg * v[5]) >> 7;
        if (k->airg > 49151) k->airg = 49151;
        k->cpost = (mt_coef(((uint32_t)(4500 * 256 + 5000 * (fo >> 8) + (br >> 8) * 28220) * (uint32_t)v[6] >> 7) << hs) + 1u) >> 1;
                                                         /* (V5.5: the top open, 4.5 .. 9.5 kHz + BRIGHT's: the reference's
                                                         * texture lives above 4 kHz) */
    }
}

/* (V5.3) BANK OG's values a step: the body's drive moved by the main gesture (x .55 .. 1.45 at DEPTH 100), the air's
 * level by the second, the formants' damping (.5 .. .3) and their mix with DEPTH, the low band's drive (1.5 .. 4 RAGE) */
static void mt_ogc(const int32_t *mc, int32_t gg, int32_t hh, const mt_cst_t *K, int32_t *c)
{
    int32_t dp = clamp(mc[MT_DEPTH], 0, 65536);
    c[0] = (K->drv * ((65536 + ((((gg - 32768) * (dp >> 4)) >> 12) * 58982 >> 16)) >> 4)) >> 12;
    c[1] = (K->airg * ((65536 + (((hh - 32768) * (dp >> 4)) >> 12)) >> 2)) >> 14;
    c[2] = 16384 - ((dp * 6554) >> 16);
    c[3] = 32768 - ((((dp * 14746) >> 16) * K->fmt) >> 8);
    c[4] = ((9830 + ((dp * 19661) >> 16)) * K->fmt) >> 8;
    c[5] = 6144 + ((clamp(mc[MT_RAGE], 0, 65536) * 10240) >> 16);
    c[6] = K->lay;                                       /* (V5.4) the layer's level, the sub's */
    c[7] = K->sub;
}
static void mutant_note_on(track_t *t, voice_t *v)
{
    /* (V5.5) OG RT: the motion from the note's beat on (the block's: within 1.5 ms), each note's rhythm from its start */
    mt_vx[(uint32_t)(t - trk) % NTRK][(uint32_t)(v - t->v) % NVOICE].nb = mt_tr[(uint32_t)(t - trk) % NTRK].b24;
    if (v->env > 0)                                      /* (V5.3) a retrigger or a steal: every state kept (voice.c keeps
                                                         * the phases), the attack from the level it is at: no click */
        return;
    v->ph[0] = v->ph[1] = v->ph[2] = 0;                  /* (the HTML: every note from 0, its gestures from 0) */
    v->s[0] = v->s[1] = v->s[2] = v->s[3] = v->s[4] = 0;
    v->s[5] = v->s[6] = 2013266;                         /* (the envelopes from .12) */
    v->s[7] = 0;
    {
        uint32_t tr = (uint32_t)(t - trk) % NTRK, vi = (uint32_t)(v - t->v) % NVOICE;
        mt_vx[tr][vi].ph2 = 0;                           /* (both voices from 0: no step at the start) */
        mt_vx[tr][vi].f[0] = mt_vx[tr][vi].f[1] = mt_vx[tr][vi].f[2] = mt_vx[tr][vi].f[3] = 0;
        mt_vx[tr][vi].F[0] = mt_vx[tr][vi].F[1] = 0;
        mt_vx[tr][vi].gs = 0;
    }
}
/* once a block and part: the last block's smoothing carried to this block's start, the knobs' values (the matrix's
 * in them: mod_begin ran) the new targets */
static void mutant_block(track_t *t)
{
    uint32_t tr = (uint32_t)(t - trk) % NTRK, k;
    for (k = 0; k < 8u; k++) {
        int32_t x = clamp(t->p[P_E0 + k], 0, 100), g = (x * 10737418 + 32) >> 6;   /* x / 100, Q24 */
        mt_tr[tr].a[k] = mt_tr[tr].on ? mt_tr[tr].b[k] + mt_m(mt_tr[tr].a[k] - mt_tr[tr].b[k], MT_MPOW[64]) : g;
        mt_tr[tr].b[k] = g;
    }
    mt_tr[tr].on = 1;
    mt_tr[tr].b24 = deq_beat << 8;
    mt_tr[tr].bi = (1u << 24) / (beat_samples() | 1u);
}
/* the macros k samples into the block (k 0 .. 64): mc Q16, RATE also Q24 (*r24: its phase's rate to 1e-6) */
static void mt_macros(uint32_t tr, uint32_t k, int32_t sh, int32_t *mc, int32_t *r24)
{
    uint32_t j;
    for (j = 0; j < 8u; j++) {
        int32_t x = mt_tr[tr].b[j] + mt_m(mt_tr[tr].a[j] - mt_tr[tr].b[j], MT_MPOW[k]);
        if (j == MT_RATE) *r24 = x;
        mc[j] = (x + 128) >> 8;
    }
    mc[MT_MUT] = clamp(mc[MT_MUT] + sh, 0, 65536);
}
/* the pattern's phase per sample: (0.15 + 15 RATE^2) / 44100 turns, Q32, RATE Q24 (to ~1e-7: the gestures' slopes reach
 * 60 a turn, a phase adrift would move every frame). Its 64-bit products in a leaf of its own, its arguments in registers
 * and no load in it (core.h mul64: the FM-1's multiply beside loads) */
static __attribute__((noinline)) uint32_t mt_minc(int32_t rate)
{
    uint64_t r = (uint64_t)(uint32_t)(rate < 0 ? 0 : rate > (1 << 24) ? 1 << 24 : rate), rr = (r * r) >> 16;   /* Q32 */
    /* 0.15 x 2^32 / 44100 = 14608.734 (x 256: 3739836); 15 / 44100 x RATE^2: rr x 1460873.06 / 2^32 (x 256) */
    return (uint32_t)((3739836u + ((rr * 1460873u) >> 24) + 128u) >> 8);
}
/* the three gestures' inputs at the pattern's phase mp: gg's, hh's (.12 + .23 FLOW later), the gate's (.04 later) */
static void mt_gest3(const int32_t *mc, uint32_t mp, int32_t *g)
{
    int32_t fl = clamp(mc[MT_FLOW], 0, 65536), pk = clamp(mc[MT_PAT_], 0, 65536) * 11;
    uint32_t w = mp + (uint32_t)(((fl * 11796) >> 16) * sine_i(mp << 1));   /* + FLOW .09 sin(2 mod) */
    g[0] = mt_gesture(pk, w);
    g[1] = mt_gesture(pk, w + 515396076u + (uint32_t)fl * 15073u);
    g[2] = mt_gesture(pk, w + 171798692u);
}

static void mutant_render(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    uint32_t tr = (uint32_t)(t - trk) % NTRK, hs = vh_sh_c[MC_CPU() & 1u], o, i, k;
    uint32_t inc = m->inc >> 1, ib = m->inc & 1u, cb = (uint32_t)v->s[7] >> 30, ph = v->ph[0], mp = v->ph[1];
    uint32_t rn = MT_RCP[n < 64u ? n : 64u], og = t->p[P_KEY] >= 1 ? MT_NFAM : 0u;   /* (V5: BANK) */
    int32_t c85 = (MT_CK[hs][0] + 1) >> 1, c260 = (MT_CK[hs][1] + 1) >> 1;   /* (Q15: mt_p) */
    uint32_t cA = MT_CK[hs][2], cR = MT_CK[hs][3], c25 = MT_CK[hs][4];
    int32_t gg = (int32_t)(v->ph[2] & 0xFFFFu), hh = (int32_t)(v->ph[2] >> 16), gate = v->s[7] & 0x1FFFF;
    int32_t pre = v->s[0], lo = v->s[1], mid = v->s[2], post = v->s[3], dc = v->s[4], e0 = v->s[5], e1 = v->s[6];
    int32_t mc[8], mp0[8], g0[3], g1[3], r0 = 0, r1 = 0, sh = (m->shape - (64 << 8)) * 129 >> 6;   /* (the matrix's SHAPE moves MUTATE, as
                                                         * WAVE's POS) */
    int32_t ya[4], yb[4];                                /* the points i, i + 1 of A's frames j, k and B's */
    uint32_t ci = 0xFFFFFFFFu, cj = 0xFFFFFFFFu, cf = 0xFFFFFFFFu;
    mt_ctl_t c0, c1;
    mt_cst_t K;
    /* (V5.2) BANK OG: the unison (a second voice of the formula 7 .. 21 cents up, MUTATE: the body's and the air's
     * movement, the low band from the first alone), the two moving mid formants, the low band saturated */
    uint32_t vi = (uint32_t)(v - t->v) % NVOICE, ph2 = mt_vx[tr][vi].ph2, inc2 = 0;
    int32_t fl1 = mt_vx[tr][vi].f[0], fb1 = mt_vx[tr][vi].f[1], fl2 = mt_vx[tr][vi].f[2], fb2 = mt_vx[tr][vi].f[3];
    int32_t F1 = mt_vx[tr][vi].F[0], F2 = mt_vx[tr][vi].F[1], dF1 = 0, dF2 = 0, y2 = 0;
    int32_t oc[8] = {0}, oc1[8], od[8] = {0};            /* (V5.3) BANK OG's step values (mt_ogc), now, at the step's end, a
                                                         * sample's ramp */
    int32_t gs = mt_vx[tr][vi].gs, cg = 590 << hs;      /* (V5.3) the gate smoothed again (~2.5 ms): its edges no clicks */
    uint32_t pa = 0, pb = 0, sb = 0;                             /* (V5.3) the layer's families (V5.4: each family's own, MT_OGV) */
    if (!bt_hw_seg())                                    /* (MT_AMP: the segment's; checked at power-on, cached) */
        return;
    if (!mt_tr[tr].on)
        mutant_block(t);
    mt_macros(tr, 0, sh, mp0, &r0);
    mt_ctl(mp0, gg, hh, gate, hs, &c0);
    if (og) {
        sb = mt_tr[tr].b24 - (t->p[P_KEY] == 2 ? mt_vx[tr][vi].nb : 0u);   /* (V5.5: OG RT from the note's beat) */
        mp = mt_sphase(sb, mp0);
        mt_const(mp0, hs, og, t->mo_cur, &K);
        mt_ogc(mp0, gg, hh, &K, oc);                     /* (the block's start: the last block's end, the same inputs) */
    }
    mt_gest3(mp0, mp, g0);
    if (og)
        inc2 = m->inc + (uint32_t)mulq16((int32_t)m->inc, ((459u + (((uint32_t)clamp(mp0[MT_MUT], 0, 65535) * 918u) >> 16)) *
                                                          (uint32_t)K.det) >> 7);   /* (V5.4: the family's detune) */
    for (o = 0; o < n; o += MT_SUB) {
        uint32_t len = n - o < MT_SUB ? n - o : MT_SUB, A = MT_CSUB[hs][len], B = MT_BSUB[hs][len];
        int32_t z, dz, pm, dpm, cm, dcm, gt, dgt, mi;
        uint32_t kk = ((o + len) * rn * 64u) >> 16, key;   /* the step's end, in samples of the block */
        mt_macros(tr, kk < 64u ? kk : 64u, sh, mc, &r1);
        mt_const(mc, hs, og, t->mo_cur, &K);
        key = K.fa | K.fb << 4 | (K.df ? 256u : 0u);
        /* the pattern's phase (the rate's mean over the step), its three gestures, each smoothed at 95 Hz exactly as a
         * one-pole sample by sample does for an input ramping across the step */
        if (og)                                          /* (V5.3) on the tempo, from the transport's beat */
            mp = mt_sphase(sb + (kk < 64u ? kk : 64u) * mt_tr[tr].bi, mc);
        else
            mp += (((mt_minc(r0) + mt_minc(r1)) >> 1) * len) << hs;
        mt_gest3(mc, mp, g1);
        gg += mt_m(g0[0] - gg, A) + mt_m(g1[0] - g0[0], B);
        hh += mt_m(g0[1] - hh, A) + mt_m(g1[1] - g0[1], B);
        gate += mt_m(g0[2] - gate, A) + mt_m(g1[2] - g0[2], B);
        gg = clamp(gg, 0, 65535); hh = clamp(hh, 0, 65535); gate = clamp(gate, 0, 65535);
        mt_ctl(mc, gg, hh, gate, hs, &c1);
        mi = (int32_t)MT_RCP[len];                       /* (the ramps across the step: x / len) */
        z = c0.z; dz = mt_m(c1.z - c0.z, (uint32_t)mi);
        pm = c0.pm; dpm = mt_m(c1.pm - c0.pm, (uint32_t)mi);
        cm = c0.cm; dcm = mt_m(c1.cm - c0.cm, (uint32_t)mi);   /* (Q16 << 8: Q24, mt_p takes cm >> 9) */
        gt = c0.gt; dgt = mt_m(c1.gt - c0.gt, (uint32_t)mi);
        if (og) {                                        /* (V5.2) the formants' corners at the step's end: 280 x 2^(3.2 u)
                                                         * Hz and 1.7 x that + 200, u = .2 + .45 FORMANT + .9 DEPTH (gg - .5)
                                                         * + .125 (hh - .5); Q 2 .. 3.3 with DEPTH */
            int32_t dp = clamp(mc[MT_DEPTH], 0, 65536), u, f;
            u = 13107 + ((clamp(mc[MT_FOR], 0, 65536) * 29491) >> 16) + ((((gg - 32768) * (dp >> 4)) >> 12) * 58982 >> 16) +
                ((hh - 32768) >> 3);
            u = clamp(u, 0, 65535);
            f = (int32_t)((280u * mt_exp2((u * 205) >> 6)) >> 16);
            dF1 = mt_m(mt_svc((uint32_t)f, hs) - F1, (uint32_t)mi);   /* (ramped across the step) */
            dF2 = mt_m(mt_svc((uint32_t)(f + (f * 45875 >> 16) + 200), hs) - F2, (uint32_t)mi);
            pa = K.pa; pb = K.pb;
            mt_ogc(mc, gg, hh, &K, oc1);                 /* (V5.3) ramped across the step from where the last ended */
            for (k = 0; k < 8u; k++)
                od[k] = mt_m(oc1[k] - oc[k], (uint32_t)mi);
        }
        for (i = 0; i < len; i++) {
            int32_t y, body, air, b0, b1, a, sum, sig, los;
            uint32_t p, ti, r, j, zf;
            int32_t sn;
            z += dz; pm += dpm; cm += dcm; gt += dgt;
            cb += ib;                                    /* (the octave down's lost bit, carried: the phase exact) */
            ph += inc + (cb >> 1);
            cb &= 1u;
            sn = og ? mt_psin(ph << 1) : sine_i(ph << 1);   /* (V5.5: OG's read once, the sub's too) */
            p = ph + (uint32_t)((pm * sn) >> 0);         /* + mu .018 sin(2 phase) (.35 + .65 hh) */
            ti = p >> 25;
            r = (p >> 11) & 0x3FFFu;                     /* (Q14) */
            j = (uint32_t)z >> 16;
            if (j > 15u) j = 15u;
            zf = j < 15u ? ((uint32_t)z >> 2) & 0x3FFFu : 0u;
            if (og) {                                    /* (V5) BANK OG: the formulas at the sample's own phase (every
                                                         * harmonic, no table's 64), at the note (V4's an octave under: the
                                                         * sub keeps it), the frame z continuous */
                int32_t zz = (int32_t)(((uint32_t)z * 4369u) >> 16), A = mt_ogp(K.fa, zz, p << 1);
                uint32_t p2;
                if (K.df) A += ((mt_ogp(K.fb, zz, p << 1) - A) * (int32_t)(K.df >> 1)) >> 14;
                y = A * 512;
                ph2 += inc2;                             /* (V5.2) the unison, at the note */
                if (oc[6] | od[6]) {                     /* (V5.5: none where the family has no layer) */
                    p2 = ph2 + (uint32_t)(pm * sn * 2);  /* (V5.5: the main voice's modulation, one read less) */
                    A = mt_ogp(pa, 65535 - zz, p2);      /* (V5.3) a layer: the family three on, its frame opposite */
                    if (K.df) A += ((mt_ogp(pb, 65535 - zz, p2) - A) * (int32_t)(K.df >> 1)) >> 14;
                    y2 = A * 512;
                } else
                    y2 = y;
                goto mt_chain;
            }
            if (ti != ci || j != cj || key != cf) {     /* the table's points the phase reached */
                uint32_t jk = j < 15u ? j + 1u : 15u, n1 = (ti + 1u) & 127u;
                int32_t q[2];
                if (ti == ((ci + 1u) & 127u) && j == cj && key == cf) {   /* one point on: the next one only */
                    ya[0] = ya[1]; ya[2] = ya[3]; yb[0] = yb[1]; yb[2] = yb[3];
                    mt_pts(K.fa, j, jk, n1, q); ya[1] = q[0]; ya[3] = q[1];
                    if (K.df) { mt_pts(K.fb, j, jk, n1, q); yb[1] = q[0]; yb[3] = q[1]; }
                } else {
                    mt_pts(K.fa, j, jk, ti, q); ya[0] = q[0]; ya[2] = q[1];
                    mt_pts(K.fa, j, jk, n1, q); ya[1] = q[0]; ya[3] = q[1];
                    if (K.df) {
                        mt_pts(K.fb, j, jk, ti, q); yb[0] = q[0]; yb[2] = q[1];
                        mt_pts(K.fb, j, jk, n1, q); yb[1] = q[0]; yb[3] = q[1];
                    }
                }
                ci = ti; cj = j; cf = key;
            }
            {   /* the HTML's read(): the points, then the frames, then the families (Q14 fractions) */
                int32_t aj = ya[0] + (((ya[1] - ya[0]) * (int32_t)r) >> 14), ak = ya[2] + (((ya[3] - ya[2]) * (int32_t)r) >> 14);
                int32_t A = aj + (((ak - aj) * (int32_t)zf) >> 14);
                if (K.df) {
                    int32_t bj = yb[0] + (((yb[1] - yb[0]) * (int32_t)r) >> 14), bk = yb[2] + (((yb[3] - yb[2]) * (int32_t)r) >> 14);
                    int32_t B = bj + (((bk - bj) * (int32_t)zf) >> 14);
                    A += ((B - A) * (int32_t)(K.df >> 1)) >> 14;
                }
                y = A * 512;                             /* Q24 */
            }
        mt_chain:
            pre += mt_p(y - pre, c85); y -= pre;         /* 85 Hz high-pass */
            lo += mt_p(y - lo, c260);                    /* the low band */
            if (og)                                      /* (V5.2) the mid and the air from both voices (the layer .4) */
                y += mt_p(y2 - pre - y, oc[6]);
            mid += mt_p(y - mid, cm >> 9);               /* the mid's corner: 650 + 2100 FORMANT + 500 DEPTH hh Hz */
            body = mid - lo;
            air = y - mid;
            if (og)
                for (k = 0; k < 8u; k++) oc[k] += od[k];
            body = (mt_tanh(mt_d(body, og ? oc[0] : K.drv) + K.bias) - K.tb) * 512;
            los = lo;
            if (og) {                                    /* (V5.2) the two formants moving in the body (Chamberlin, the
                                                         * body at half in), the low band saturated (1.5 .. 4 RAGE) */
                int32_t x = body >> 1, h;
                F1 += dF1; F2 += dF2;
                fl1 += mt_p(fb1, F1); h = x - fl1 - mt_p(fb1, oc[2]); fb1 += mt_p(h, F1);
                fl2 += mt_p(fb2, F2); h = x - fl2 - mt_p(fb2, oc[2]); fb2 += mt_p(h, F2);
                body = mt_p(body, oc[3]) + mt_p(fb1, oc[4]) + mt_p(fb2, (oc[4] * 3) >> 2);
                los = mt_tanh(mt_d(lo, oc[5])) * 384 + (lo >> 2);
            }
            air = mt_tanh(mt_d(air, K.adrv)) * (og ? oc[1] : K.airg) >> 6;   /* x .35 (V4) .. 1 (BRIGHT), Q24 */
            b0 = mt_p(los, 21299) + body;                /* low x .65 + body */

            b1 = air;
            a = b0 < 0 ? -b0 : b0;                       /* the levellers' envelopes: 45 Hz up, 5 Hz down (Q24 cR) */
            e0 += a > e0 ? mt_m(a - e0, cA) : mulq16((a - e0) * 8, cR) >> 11;
            a = b1 < 0 ? -b1 : b1;
            e1 += a > e1 ? mt_m(a - e1, cA) : mulq16((a - e1) * 8, cR) >> 11;
            sum = (((b0 >> 11) * (int32_t)mt_gain(e0)) >> 4) + (((b1 >> 11) * (int32_t)mt_gain(e1)) >> 4);
            dc += mt_m(sum - dc, c25);
            post += mt_p(sum - dc - post, (int32_t)K.cpost);
            if (og)                                      /* (V5.2) the sub .32 under, .22 at the note (V5.4: the family's;
                                                         * V5.5 the polynomial's) */
                sig = post - (post >> 2) + ((mt_psin(ph) * ((10486 * oc[7]) >> 8)) >> 6) +
                      ((sn * ((7209 * oc[7]) >> 8)) >> 6);
            else
                sig = post - (post >> 2) + ((sine_i(ph) * 14090) >> 6);   /* post x .75 + .43 sin(phase) */
            if (og) {
                gs += mt_m(gt - gs, (uint32_t)cg);
                sig = mt_m(sig, (uint32_t)gs);
            } else
                sig = mt_m(sig, (uint32_t)gt);           /* x (1 - .85 DEPTH + .85 DEPTH gate) */
            y = (mt_tanh(mt_d(sig, K.odrv)) * 25559) >> 15;   /* tanh(x (1.25 + .85 RAGE)) x .78, Q15 */
            out[o + i] += voice_amp(y, m, o + i);
        }
        c0 = c1;
        if (og)
            for (k = 0; k < 8u; k++) oc[k] = oc1[k];
        g0[0] = g1[0]; g0[1] = g1[1]; g0[2] = g1[2];
        for (k = 0; k < 8u; k++) mp0[k] = mc[k];
        r0 = r1;
    }
    v->ph[0] = ph;
    v->ph[1] = mp;
    v->ph[2] = (uint32_t)clamp(gg, 0, 65535) | (uint32_t)clamp(hh, 0, 65535) << 16;
    mt_vx[tr][vi].ph2 = ph2;
    mt_vx[tr][vi].F[0] = (int16_t)F1; mt_vx[tr][vi].F[1] = (int16_t)F2; mt_vx[tr][vi].gs = (uint16_t)clamp(gs, 0, 65535);
    mt_vx[tr][vi].f[0] = fl1; mt_vx[tr][vi].f[1] = fb1; mt_vx[tr][vi].f[2] = fl2; mt_vx[tr][vi].f[3] = fb2;
    v->s[0] = pre; v->s[1] = lo; v->s[2] = mid; v->s[3] = post; v->s[4] = dc; v->s[5] = e0; v->s[6] = e1;
    v->s[7] = (int32_t)((uint32_t)clamp(gate, 0, 65535) | cb << 30);   /* (the gate's gesture, Q16; bit 30 the phase's half LSB) */
}

/* the prototype's eight sounds (its P), on its sliders' 0.01 grid as the browser plays them; ATK 8 ms and REL ~160 ms
 * to -40 dB (its gain's 8 ms ramp, its 35 ms release), DEC SUS a held note's level */
/* (V5) the part's MORPH and TIME slots, MUTANT's BRIGHT and BANK (params.c track_desc; 0: V4 as approved) */
static const char *const MT_BANK_NM[3] = {"V4", "OG", "OG RT"};   /* (a list of pointers: params.c desc_nm. V5.5: OG RT,
                                                         * OG's motion retriggered at each note) */
static const param_desc_t MUTANT_XDESC[2] = {{"BRIGHT", F_PCT, 0, 127, 0, 0}, {"BANK", F_ENUM, 0, 2, 0, MT_BANK_NM}};
#define MT_ENV {29, 64, 127, 70}
static const preset_t MUTANT_PRESETS[] = {
    /* name, {DNA MUTATE FORMANT RAGE, PATTERN RATE DEPTH FLOW} (0..100) */
    {"REESE", {0, 35, 35, 45, 0, 25, 55, 30}, MT_ENV, 0, 1 | TAG(BASS), FX(0, 0, 0, 0), PAT(2)},
    {"GROWL", {14, 65, 65, 70, 18, 30, 85, 40}, MT_ENV, 0, 1 | TAG(BASS), FX(0, 0, 0, 0), PAT(2)},
    {"TEAROUT", {29, 85, 60, 95, 82, 45, 85, 50}, MT_ENV, 0, 1 | TAG(BASS), FX(0, 0, 0, 0), PAT(2)},
    {"RIDDIM", {43, 60, 40, 80, 9, 45, 95, 20}, MT_ENV, 0, 1 | TAG(BASS), FX(0, 0, 0, 0), PAT(2)},
    {"NEURO", {57, 80, 70, 80, 45, 30, 90, 65}, MT_ENV, 0, 1 | TAG(BASS), FX(0, 0, 0, 0), PAT(2)},
    {"SCREAM", {71, 70, 90, 85, 36, 40, 80, 40}, MT_ENV, 0, 1 | TAG(BASS), FX(0, 0, 0, 0), PAT(2)},
    {"ALIEN", {86, 80, 65, 65, 64, 40, 80, 80}, MT_ENV, 0, 1 | TAG(BASS), FX(0, 0, 0, 0), PAT(2)},
    {"LIQUID", {100, 45, 40, 40, 91, 20, 70, 55}, MT_ENV, 0, 1 | TAG(BASS), FX(0, 0, 0, 0), PAT(2)},
    /* (V5) BANK OG: the OG 140 sounds, BRIGHT open, the part's OTT deep (xp: OTT DEPTH), some DIST */
    {"OG WUB", {0, 40, 45, 45, 0, 45, 90, 20}, MT_ENV, 0, 1 | TAG(BASS), FX(10, 0, 0, 0), PAT(2), .xp = 70,
     MODS(P_KEY, 1, P_MORPH, 40)},
    {"OG PULSE", {14, 55, 40, 70, 18, 45, 95, 30}, MT_ENV, 0, 1 | TAG(BASS), FX(20, 0, 0, 0), PAT(2), .xp = 78,
     MODS(P_KEY, 1, P_MORPH, 60)},
    {"OG REESE", {29, 50, 50, 60, 0, 23, 60, 0}, MT_ENV, 0, 1 | TAG(BASS), FX(15, 0, 0, 0), PAT(2), .xp = 75,
     MODS(P_KEY, 1, P_MORPH, 70)},
    {"OG YOY", {43, 70, 60, 75, 9, 45, 95, 40}, MT_ENV, 0, 1 | TAG(BASS), FX(25, 0, 0, 0), PAT(2), .xp = 80,
     MODS(P_KEY, 1, P_MORPH, 85)},
    {"OG VOWEL", {57, 75, 55, 70, 64, 34, 90, 50}, MT_ENV, 0, 1 | TAG(BASS), FX(20, 0, 0, 0), PAT(2), .xp = 78,
     MODS(P_KEY, 1, P_MORPH, 80)},
    {"OG FOLD", {71, 65, 60, 85, 36, 45, 90, 20}, MT_ENV, 0, 1 | TAG(BASS), FX(30, 0, 0, 0), PAT(2), .xp = 80,
     MODS(P_KEY, 1, P_MORPH, 95)},
    {"OG SYNC", {86, 70, 70, 80, 45, 56, 85, 60}, MT_ENV, 0, 1 | TAG(BASS), FX(25, 0, 0, 0), PAT(2), .xp = 82,
     MODS(P_KEY, 1, P_MORPH, 100)},
    {"OG CRUSH", {100, 60, 50, 90, 91, 45, 90, 30}, MT_ENV, 0, 1 | TAG(BASS), FX(35, 0, 0, 0), PAT(2), .xp = 85,
     MODS(P_KEY, 1, P_MORPH, 100)},
};
static const engine_t ENG_MUTANT = {
    .name = "MUTANT",
    .page_title = {"MUTANT", "MOTION"},
    .edit = {
        {"DNA", F_INT, 0, 100, 40, 0},
        {"MUTATE", F_INT, 0, 100, 55, 0},
        {"FORMANT", F_INT, 0, 100, 40, 0},
        {"RAGE", F_INT, 0, 100, 65, 0},
        {"PATTERN", F_INT, 0, 100, 25, 0},
        {"RATE", F_INT, 0, 100, 35, 0},
        {"DEPTH", F_INT, 0, 100, 70, 0},
        {"FLOW", F_INT, 0, 100, 80, 0},
    },
    .presets = MUTANT_PRESETS,
    .npresets = NELEM(MUTANT_PRESETS),
    .note_on = mutant_note_on,
    .render = mutant_render,
    .block = mutant_block,
    .half = 1,                                           /* (voice_half: the increment doubled, hs the coefficients' rate) */
    .knob = {P_E0, P_E1, P_E2, P_E3},
};
