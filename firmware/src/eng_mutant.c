/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Juan Ignacio Antonucci (Juan Jiant) */
/* (MUTANT, engine 21) MUTANT V6: a dubstep / neuro bass from eight classes of waveform, moved on the tempo by twelve
 * euclidean rhythms that also sequence its timbre: every note a sequence of waves, vowels and drive, repeatable and
 * generative. (V4 HARMONIC, the first prototype's port, retired in V6 at the owner's choice: git keeps it, up to V5.5.)
 * Four pages (the owner's names: what each does):
 *   SOUND    WAVE (the waveform: WUB PULSE SAW YOY VOWEL FOLD SYNC CRUSH, neighbours mixed), MORPH (inside the wave),
 *            VOWEL (the mid's formants and corner), DRIVE (the body's, the air's, the output's saturation)
 *   RHYTHM   PATTERN (twelve euclidean rhythms on the bar's sixteen 1/16 steps: on their hits the wobble faster, and
 *            the timbre's steps), SPEED (the wobble on the tempo: 1/1 .. 1/32), AMOUNT (how far the motion moves),
 *            SHIFT (the rhythm rotated, the curve bent)
 *   SEQ      JUMP (how far the wave jumps on the rhythm's steps), TONE (how far MORPH VOWEL DRIVE move there), CHAOS
 *            (more steps, a sequence over 1, 2 or 4 bars), RETRIG (OFF: the motion on the song's beat; ON: from each note)
 *   OUTPUT   OTT (the part's, levelled), DIST (the part's), BRIGHT (the part's low-pass), SUB
 * The sequence is a hash of the note, the pattern and the step (and the bar, with CHAOS): the same note plays the same
 * sequence every time, another note another one. Each step's offsets glide in ~4 ms (no click).
 * Per sample (32-bit only: the FM-1's inlined 64-bit products beside loads corrupt registers, core.h mul64): the wave
 * and its layer (a second family, detuned, its frame opposite), the bands (85 Hz high-pass, 260 Hz low band, the mid's
 * corner), the body driven and two formants moving in it, the low band saturated, two band levellers, the DC blocker,
 * the post low-pass, the sub, the gate, the output's tanh. Every MT_SUB samples (the control step): the macros' ramp,
 * the sequence's offsets, the motion's phase from the beat and its three gestures smoothed at 95 Hz, the frame, the
 * gate and the step's values (each ramped across the samples).
 * State: v->ph[0] the oscillator's phase (an octave under the note: the sub's; the waves at the note), ph[2] two
 * gestures (gg | hh << 16, Q16), ph[1] the layer's phase; v->s[0..4] the high-pass, low band, mid band, post
 * low-pass, DC blocker (Q24), s[5] the bands' envelopes (Q14 each, V7), s[6] the drive's DC blocker (V7), s[7] the gate's gesture (Q16, bits 0..16), the gate
 * smoothed (Q13, bits 17..29), the phase's half LSB (bit 30); mt_vx the rest. A part:
 * mt_tr. */
/* (flash) the tables read by the sound alone in the Bluetooth segment's data (the app slot is full); read through the
 * plain XIP window bt_hw_seg() sets at power-on, before the sound starts. Without the segment MUTANT is silent */
#define MT_RO BTAPP_RO
#include "mutant_tab.h"
#ifndef ENGI_MUTANT
#define ENGI_MUTANT 21u
#endif
#define MT_SUB 8u                                        /* samples a control step */
enum { MT_WAVE, MT_MORPH, MT_VOWEL, MT_DRIVE, MT_PATN, MT_SPEED, MT_AMT, MT_SHIFT };
static struct { int32_t a[8], b[8]; uint32_t on, b24, bi; } mt_tr[NTRK];   /* the macros, Q24: their smoothed values at
                                                         * the block's start (a) and the knobs' (b), within the block
                                                         * b + (a - b) (1 - c)^n; b24 the block's beat (Q24), bi a sample's */
/* a voice's state past v->s[] (32 B, as V5.5's: the RAM's layout kept): the beat its note was struck on (RETRIG), the
 * formants' filters (low-pass, band-pass, Q24) and coefficients, the sequence's offsets now (WAVE MORPH VOWEL DRIVE,
 * Q16). The layer's phase is v->ph[1] (voice.c keeps it through a retrigger), the gate smoothed s[7]'s bits 17..29 */
static struct { uint32_t nb; int32_t f[4]; int16_t F[2], so[4]; } mt_vx[NTRK][NVOICE];
/* the motion on the tempo: the phase from the transport's beat (fx.c mac_tick's deq_beat, Q16; its own clock at the
 * tempo while stopped; from the note's beat with RETRIG), SPEED in nine steps (MT_DIV, cycles a beat, Q16: 1/1 1/2 1/4
 * 1/4T 1/8 1/8T 1/16 1/16T 1/32 as a wobble's note), each pattern a euclidean rhythm on the bar's sixteen 1/16 steps:
 * on its hits the wobble m2 / 2 times as fast (MT_EUC: hits, rotation, m2; SHIFT rotates it on). The phase is the
 * rate's integral over the bar, continuous through every step and bar (wrapping in Q32 turns) */
static uint32_t deq_beat;                                /* (fx.c) */
static uint32_t beat_samples(void);                      /* (fx.c) */
static const uint32_t MT_DIV[9] = {16384, 32768, 65536, 98304, 131072, 196608, 262144, 393216, 524288};
static const uint8_t MT_EUC[12][3] MT_RO = {{0, 0, 2}, {3, 0, 4}, {5, 0, 4}, {7, 0, 4}, {3, 2, 8}, {5, 1, 3},
                                            {4, 2, 4}, {5, 0, 6}, {9, 0, 4}, {3, 0, 1}, {7, 3, 8}, {11, 0, 6}};
static inline uint32_t mt_pidx(const int32_t *mc)       /* the pattern, 0 .. 11 */
{
    uint32_t pi = ((uint32_t)clamp(mc[MT_PATN], 0, 65536) * 11u + 32768u) >> 16;
    return pi > 11u ? 11u : pi;
}
static __attribute__((noinline)) uint32_t mt_sphase(uint32_t b24, const int32_t *mc)
{
    uint32_t st = b24 >> 22, fr = (b24 >> 6) & 0xFFFFu, s = st & 15u, j, w = 0, c, ch, k, r;
    uint32_t ri = ((uint32_t)clamp(mc[MT_SPEED], 0, 65536) * 9u) >> 16;
    const uint8_t *e = MT_EUC[mt_pidx(mc)];
    c = MT_DIV[ri > 8u ? 8u : ri] >> 2;                  /* (turns a 1/16 step, Q16) */
    ch = (c * e[2]) >> 1;
    k = e[0];
    r = e[1] + (((uint32_t)clamp(mc[MT_SHIFT], 0, 65536) * 15u) >> 16);
    for (j = 0; j < s; j++)
        w += (((j + r) * k) & 15u) < k ? ch : c;
    w = (w << 16) + ((((s + r) * k) & 15u) < k ? ch : c) * fr;
    return (st >> 4) * (((16u - k) * c + k * ch) << 16) + w;   /* (the bars before, then this one's) */
}
/* the sequence at beat b24 (the motion's: RETRIG's from the note): the step's targets for WAVE MORPH VOWEL DRIVE (Q16
 * offsets). On the rhythm's steps (the pattern's euclidean hits; the steady one's: the quarters) and, with CHAOS, on
 * others as well: WAVE +- JUMP / 2, MORPH and VOWEL +- TONE / 2, DRIVE + TONE / 2, each a byte of the step's hash (the
 * note, the pattern, the step; the bar too with CHAOS: a sequence 1, 2 or 4 bars long). Elsewhere 0: the sound's own */
static __attribute__((noinline)) void mt_seq(const track_t *t, uint32_t note, uint32_t b24, const int32_t *mc, int32_t *o)
{
    uint32_t st = b24 >> 22, s = st & 15u, pi = mt_pidx(mc), k = MT_EUC[pi][0], r, h, ch, lp;
    int32_t jm = clamp(t->p[P_DXIMG], 0, 127), tn = clamp(t->p[P_LRTRG], 0, 127);
    ch = 127u - (uint32_t)clamp(t->p[P_WRDEP], 0, 127);   /* (CHAOS: stored inverted, 127 = 0 %) */
    r = MT_EUC[pi][1] + (((uint32_t)clamp(mc[MT_SHIFT], 0, 65536) * 15u) >> 16);
    if (!k) k = 4u, r = 0u;
    lp = ch < 43u ? 0u : ch < 86u ? 1u : 3u;
    h = note * 0x9E3779B1u ^ pi * 0x85EBCA6Bu ^ ((st >> 4) & lp) * 0xC2B2AE35u ^ s * 0x27D4EB2Fu;
    h ^= h >> 15; h *= 0x2C1B3C6Du; h ^= h >> 12; h *= 0x297A2D39u; h ^= h >> 15;
    if ((((s + r) * k) & 15u) >= k && (h & 255u) >= ch) {
        o[0] = o[1] = o[2] = o[3] = 0;
        return;
    }
    o[0] = (int8_t)(h >> 8) * jm * 2;
    o[1] = (int8_t)(h >> 16) * tn * 2;
    o[2] = (int8_t)(h >> 24) * tn * 2;
    o[3] = (int32_t)((h >> 1) & 127u) * tn * 4;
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
/* (V5.5) sin(2 pi ph / 2^32) Q15 by a polynomial (the parabola 4x(1 - |x|) refined: within 0.1 %), no table read: the
 * modulators', the windows' and BANK OG's sub (the carriers keep sine_i's table, exact) */
static inline __attribute__((always_inline)) int32_t mt_psin(uint32_t ph)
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
static inline __attribute__((always_inline)) uint32_t mt_tw(int32_t x, uint32_t k) { return (uint32_t)x * k; }   /* (a phase offset, wrapping as turns) */
/* F x P for F Q12 (wrapping as turns: what a sine of it needs) */
static inline __attribute__((always_inline)) uint32_t mt_fp(uint32_t P, uint32_t f12) { return (P >> 12) * f12; }
/* (MUTANT V7, the owner: "thin, harsh: aliasing") a step's band-limited correction (polyBLEP): t the phase within
 * the period of the jumps (Q16), dt its increment a sample (Q16), rd 2^30 / dt; Q15, for a jump of 2 (a saw's): the
 * naive wave minus this, h / 2 x this for a jump h */
static inline __attribute__((always_inline)) int32_t mt_blep(uint32_t t, uint32_t dt, uint32_t rd)
{
    int32_t x;
    if (t < dt) {
        x = (int32_t)((t * rd) >> 14);                   /* t / dt, Q16 */
        return (2 * x - (((x >> 1) * (x >> 1)) >> 14) - 65536) >> 1;
    }
    if (t > 65536u - dt) {
        x = (int32_t)(((65536u - t) * rd) >> 14);
        return (65536 - 2 * x + (((x >> 1) * (x >> 1)) >> 14)) >> 1;
    }
    return 0;
}
/* (V7) sine_i inlined: mt_ogp in the second code segment, out of a call's reach of the slot's or the RAM's copy */
static inline __attribute__((always_inline)) int32_t mt_sin(uint32_t ph)
{
    uint32_t i = ph >> 22, k = i & 255u, m = i & 256u ? 256u - k : k;
    int32_t a = SINE_Q[m], b = SINE_Q[i & 256u ? m - 1u : m + 1u], s = -(int32_t)((i >> 9) & 1u);
    a = (a ^ s) - s;
    b = (b ^ s) - s;
    return a + (((b - a) * (int32_t)((ph >> 7) & 0x7FFFu)) >> 15);
}
/* the wave of family f, frame z, at phase P (Q32 turns); dt (Q16) and rd its increment a sample and 2^30 / dt for
 * the band-limited jumps (dt 0: the naive wave, the screen's) */
static int32_t mt_ogp(uint32_t f, int32_t z, uint32_t P, uint32_t dt, uint32_t rd);
/* (V7, the flash: the app slot full) in the second code segment: the render and the screen ask bt_hw_seg() first */
C2_FN static int32_t mt_ogp(uint32_t f, int32_t z, uint32_t P, uint32_t dt, uint32_t rd)
{
    int32_t s1, win, y, a;                               /* sin P; (1 - cos P) / 2: each read where its family needs it (V5.5:
                                                         * two table reads saved where it does not) */
    switch (f & 7u) {
    case 0:                                              /* WUB: I = .15 + 1.45 z (Q12) */
        a = 614 + ((z * 5939) >> 16);
        return mt_sin(P + mt_tw((a * mt_psin(P)) >> 12, 20861u));
    case 1: {                                            /* PULSE: the sine over a threshold .9 z, x6, its corners rounded
                                                         * (V7: s - s^3 / 6.75 to 1.5, x .85: no hard clip's fizz) */
        y = (mt_psin(P) - ((z * 29491) >> 16)) * 6;
        y = y > 49152 ? 49152 : y < -49152 ? -49152 : y;
        a = (((y >> 1) * (y >> 1)) >> 13) * (y >> 3) >> 12;   /* y^3, Q15 */
        return ((y - ((a * 4855) >> 15)) * 27853) >> 15;
    }
    case 2: {                                            /* SAW: .75 saw(P) + .25 z saw(2P + z / 2), band-limited (V7) */
        uint32_t tb = ((P << 1) + ((uint32_t)z << 15)) >> 16, ta = P >> 16;
        int32_t b = (int32_t)tb - 32768;
        a = (int32_t)ta - 32768;
        if (dt) {
            a -= mt_blep(ta, dt, rd);
            b -= mt_blep(tb, dt << 1, rd >> 1);
        }
        return ((a * 3) >> 2) + ((b * (z >> 2)) >> 16);
    }
    case 3:                                              /* YOY: I = 0.5 + 5.5 z (Q12), the offset I sin(2P) / 2 pi */
        a = 2048 + ((z * 22528) >> 16);
        return mt_sin(P + mt_tw((a * mt_psin(P << 1)) >> 12, 20861u));
    case 4: {                                            /* VOWEL: the formants of A E I O U (z the walk), in harmonics */
        static const uint8_t F1[5] = {7, 4, 2, 4, 3}, F2[5] = {11, 18, 22, 8, 6};
        uint32_t w = (uint32_t)z * 4u, k = w >> 16, q = k < 4u ? k + 1u : 4u, fr = (w >> 4) & 0xFFFu;
        uint32_t f1 = (F1[k] << 12) + ((uint32_t)(F1[q] - F1[k]) * fr), f2 = (F2[k] << 12) + (uint32_t)((int32_t)(F2[q] - F2[k]) * (int32_t)fr);
        s1 = mt_psin(P); win = (32767 - mt_psin(P + 0x40000000u)) >> 1;
        y = (mt_sin(mt_fp(P, f1)) + ((mt_sin(mt_fp(P, f2)) * 19661) >> 15)) >> 1;
        return ((y * win) >> 15) + ((s1 * 13107) >> 15);
    }
    case 5:                                              /* FOLD: g = 1 + 7 z (Q12): turns g s / 4 */
        a = 4096 + ((z * 28672) >> 16);
        return mt_sin(mt_tw((a * mt_psin(P)) >> 12, 32768u));
    case 6: {                                            /* SYNC: R = 1 + 7 z, a saw at R P, windowed (its master's reset
                                                         * at the window's zero); the slave's jumps band-limited (V7) */
        uint32_t r = 4096u + (((uint32_t)z * 28672u) >> 16), ts = mt_fp(P, r) >> 16;
        win = (32767 - mt_psin(P + 0x40000000u)) >> 1;
        y = (int32_t)ts - 32768;
        if (dt) {
            uint32_t ds = (dt * r) >> 12;                /* (rd / R: R's reciprocal, MT_RCP: 65536 / (R x 8)) */
            if (ds < 32768u)
                y -= mt_blep(ts, ds, (rd >> 13) * MT_RCP[r >> 9]);
        }
        return (y * win) >> 15;
    }
    default: {                                           /* CRUSH: the phase in 2^(6 - 4 z) steps, FM 3:1 on it; the steps
                                                         * band-limited (V7: each jump its height, the steps' either side) */
        uint32_t e = ((uint32_t)z * 5u) >> 16, st = 1u << (26u + e), q = P & ~(st - 1u), u, ds;
        y = mt_sin(q + mt_tw(mt_psin(q * 3u) >> 2, 20861u));
        if (dt && (ds = dt << (6u - e)) < 32768u) {
            u = (P >> (10u + e)) & 0xFFFFu;              /* (the phase within the step, Q16) */
            if (u < ds) {
                uint32_t q0 = q - st;
                a = y - mt_sin(q0 + mt_tw(mt_psin(q0 * 3u) >> 2, 20861u));
                y += (a * mt_blep(u, ds, rd >> (6u - e))) >> 16;
            } else if (u > 65536u - ds) {
                uint32_t q1 = q + st;
                a = mt_sin(q1 + mt_tw(mt_psin(q1 * 3u) >> 2, 20861u)) - y;
                y += (a * mt_blep(u, ds, rd >> (6u - e))) >> 16;
            }
        }
        return y;
    }
    }
}

/* the controls of a step: at its end (*c), from the voice's gestures smoothed there */
typedef struct {
    int32_t z, pm, cm, gt;                               /* frame Q16 (0 .. 15), PM depth (Q32 turns / 32768), mid corner
                                                          * (Q16 coefficient), gate (Q16) */
} mt_ctl_t;
typedef struct {
    uint32_t fa, fb, df;                                 /* the waves, their mix (Q15) */
    int32_t drv, adrv, odrv, bias, tb;                   /* drives Q12, the body's bias Q24 and tanh(bias) Q15 */
    uint32_t cpost;                                      /* Q15 */
    int32_t airg;                                        /* the air band's level, Q15 */
    int32_t lay, det, fmt, sub;                          /* the voicing: the layer's level (Q15), the detune and the
                                                          * formants (Q8), the sub (Q8, x SUB) */
    uint32_t pa, pb;                                     /* the layer's waves */
} mt_cst_t;
/* each wave's voicing: the layer's level (/ 512), its wave (that many on), the detune (/ 128), the formants (/ 256), the
 * body's drive, the air, the post low-pass's corner (each / 128), the sub (/ 256), the output's drive (/ 64: the waves'
 * levels together) */
static const uint8_t MT_OGV[8][9] = {                   /* (V7, the owner: "more yoy": every wave's formants up) */
    {30, 0, 100, 230, 50, 26, 35, 255, 255},                  /* WUB: round, dark, the sub full, the formants its vowel */
    {0, 0, 64, 220, 140, 53, 67, 230, 230},                   /* PULSE: hollow, dry, no layer */
    {128, 0, 255, 170, 110, 74, 77, 210, 110},               /* SAW: the reese, itself detuned wide, dark */
    {90, 1, 128, 255, 150, 117, 140, 180, 64},               /* YOY: talking, VOWEL under it */
    {80, 7, 128, 255, 120, 113, 128, 180, 72},               /* VOWEL: YOY under it */
    {60, 1, 100, 180, 200, 200, 200, 160, 150},               /* FOLD: metal, SYNC under it */
    {80, 1, 170, 150, 180, 255, 255, 140, 70},               /* SYNC: the screech, open, CRUSH under it */
    {50, 3, 80, 200, 230, 110, 105, 170, 80},                /* CRUSH: digital grit in the mids, SAW under it */
};
static void mt_ctl(const int32_t *mc, int32_t gg, int32_t hh, int32_t gate, uint32_t hs, mt_ctl_t *c)
{
    int32_t mu = mc[MT_MORPH], fo = mc[MT_VOWEL], dp = mc[MT_AMT], d85 = mt_m(dp, 36045u), zn, hz;
    /* the frame: 1.8 + 8.25 MORPH + 12.75 AMOUNT (gg - .5) + 3.6 (VOWEL - .5), of 15, Q20 then Q16 */
    zn = 1887437 + mu * 132 + ((((clamp(dp, 0, 65536) * (gg - 32768)) >> 8) * 51) >> 6) + (((fo - 32768) * 1843) >> 5);
    c->z = clamp(zn, 0, 15 << 20) >> 4;
    c->pm = (mt_m(mu, (uint32_t)(22938 + mt_m(hh, 42598u))) * 4718) >> 17;   /* MORPH .018 (.35 + .65 hh) turns / 32768 */
    hz = 650 * 256 + 2100 * (fo >> 8) + ((500 * (((dp >> 4) * (hh >> 4)) >> 8)) >> 8);   /* 650 + 2100 fo + 500 dp hh Hz x 256 */
    c->cm = (int32_t)mt_coef((uint32_t)hz << hs) << 8;   /* (Q24: ramped across the step) */
    c->gt = 65536 - mt_m(d85, (uint32_t)clamp(65536 - gate, 0, 65535));   /* 1 - .55 AMOUNT + .55 AMOUNT gate (V7: .85
                                                         * chopped the mids: the wobble the formants' and the drive's) */
    if (c->gt > 65535) c->gt = 65535;
}
/* the step's constants: the waves (WAVE x 7, two neighbours), the drives (DRIVE), the voicing (the waves' MT_OGV mixed);
 * su the SUB knob (0 .. 127, slewed) */
static void mt_const(const int32_t *mc, uint32_t hs, int32_t su, mt_cst_t *k)
{
    int32_t d = clamp(mc[MT_WAVE], 0, 65536) * 7, ra = clamp(mc[MT_DRIVE], 0, 65536), fo = clamp(mc[MT_VOWEL], 0, 65536), v[9], j;
    const uint8_t *A, *B;
    k->fa = (uint32_t)d >> 16;
    if (k->fa > 7u) k->fa = 7u;
    k->fb = k->fa < 7u ? k->fa + 1u : 7u;
    k->df = (uint32_t)(d - (int32_t)(k->fa << 16)) >> 1;
    if (k->fb == k->fa) k->df = 0;
    A = MT_OGV[k->fa]; B = MT_OGV[k->fb];
    for (j = 0; j < 9; j++)
        v[j] = A[j] + (((B[j] - A[j]) * (int32_t)k->df) >> 15);
    k->drv = (((65536 + 5 * ra + 8) >> 4) * v[4]) >> 7;  /* (1 + 5 DRIVE) x the wave's, Q12 */
    if (k->drv > 28000) k->drv = 28000;
    k->adrv = (65536 + mt_m(ra, 78643u >> 1) * 2 + 8) >> 4;   /* 1 + 1.2 DRIVE */
    k->odrv = ((((81920 + mt_m(ra, 55705u) + 8) >> 4)) * v[8]) >> 6;   /* (1.25 + .85 DRIVE) x the wave's */
    k->bias = (ra * 13107) >> 10;                        /* .05 DRIVE, Q24 */
    k->tb = mt_tanh(k->bias);
    k->airg = ((11469 + ((100 * 21298) >> 7)) * v[5]) >> 7;   /* (the air at BRIGHT 100 of V5: BRIGHT now the part's
                                                         * low-pass) x the wave's */
    if (k->airg > 49151) k->airg = 49151;
    k->cpost = (mt_coef(((uint32_t)(4500 * 256 + 5000 * (fo >> 8) + 100 * 28220) * (uint32_t)v[6] >> 7) << hs) + 1u) >> 1;
    k->lay = v[0] * 64; k->det = v[2]; k->fmt = v[3]; k->sub = (v[7] * su) >> 7;
    k->pa = (k->fa + A[1]) & 7u; k->pb = (k->fb + B[1]) & 7u;
}
/* the step's values (ramped): the body's drive moved by the main gesture (x .55 .. 1.45 at AMOUNT 100), the air's level
 * by the second, the formants' damping (.5 .. .3) and their mix, the low band's drive (1.5 .. 4 DRIVE), the layer's and
 * the sub's levels */
static void mt_ogc(const int32_t *mc, int32_t gg, int32_t hh, const mt_cst_t *K, int32_t *c)
{
    int32_t dp = clamp(mc[MT_AMT], 0, 65536);
    c[0] = (K->drv * ((65536 + ((((gg - 32768) * (dp >> 4)) >> 12) * 58982 >> 16)) >> 4)) >> 12;
    c[1] = (K->airg * ((65536 + (((hh - 32768) * (dp >> 4)) >> 12)) >> 2)) >> 14;
    c[2] = 11469 - ((dp * 5734) >> 16);                 /* (V7, the owner: "more yoy": the formants sharper, .35 .. .18) */
    c[3] = 32768 - ((((dp * 21299) >> 16) * K->fmt) >> 8);   /* (V7: the dry body to .35, the formants to 1.2) */
    c[4] = ((14746 + ((dp * 24576) >> 16)) * K->fmt) >> 8;
    c[5] = 6144 + ((clamp(mc[MT_DRIVE], 0, 65536) * 10240) >> 16);
    c[6] = K->lay;
    c[7] = K->sub;
#if defined(MT_TEST_FREEZE) || defined(MT_TEST_NOLAY)
    c[6] = 0;
#endif
}
static void mutant_note_on(track_t *t, voice_t *v)
{
    uint32_t tr = (uint32_t)(t - trk) % NTRK, vi = (uint32_t)(v - t->v) % NVOICE;
    mt_vx[tr][vi].nb = mt_tr[tr].b24;                    /* (RETRIG: the motion from the note's beat, the block's: 1.5 ms) */
    if (v->env > 0)                                      /* a retrigger or a steal: every state kept (voice.c keeps the
                                                         * phases), the attack from the level it is at: no click */
        return;
    v->ph[0] = v->ph[1] = v->ph[2] = 0;
    v->s[0] = v->s[1] = v->s[2] = v->s[3] = v->s[4] = 0;
    v->s[5] = (int32_t)(1966u | 1966u << 16);            /* (the envelopes from .12, Q14 each: V7) */
    v->s[6] = 0;
    v->s[7] = 0;
    memset(&mt_vx[tr][vi], 0, sizeof mt_vx[tr][vi]);
    mt_vx[tr][vi].nb = mt_tr[tr].b24;
}
/* once a block and part: the last block's smoothing carried to this block's start, the knobs' values (the matrix's
 * in them: mod_begin ran) the new targets; the block's beat */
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
/* the macros k samples into the block (k 0 .. 64), Q16, the matrix's SHAPE on MORPH, the sequence's offsets (so) on
 * the first four */
static void mt_macros(uint32_t tr, uint32_t k, int32_t sh, const int16_t *so, int32_t *mc)
{
    uint32_t j;
    for (j = 0; j < 8u; j++)
        mc[j] = (mt_tr[tr].b[j] + mt_m(mt_tr[tr].a[j] - mt_tr[tr].b[j], MT_MPOW[k]) + 128) >> 8;
    mc[MT_MORPH] += sh;
    for (j = 0; j < 4u; j++)
        mc[j] = clamp(mc[j] + so[j], 0, 65536);
}
/* the three gestures' inputs at the motion's phase mp: gg's, hh's (.12 + .23 SHIFT later), the gate's (.04 later) */
static void mt_gest3(const int32_t *mc, uint32_t mp, int32_t *g)
{
    int32_t fl = clamp(mc[MT_SHIFT], 0, 65536), pk = clamp(mc[MT_PATN], 0, 65536) * 11;
    uint32_t w = mp + (uint32_t)(((fl * 11796) >> 16) * mt_psin(mp << 1));   /* + SHIFT .09 sin(2 mod) */
    g[0] = mt_gesture(pk, w);
    g[1] = mt_gesture(pk, w + 515396076u + (uint32_t)fl * 15073u);
    g[2] = mt_gesture(pk, w + 171798692u);
#ifdef MT_TEST_FREEZE                                    /* (tests: the motion held, the wave alone measured) */
    g[0] = g[1] = 32768; g[2] = 65535;
#endif
}

static void mutant_render(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    uint32_t tr = (uint32_t)(t - trk) % NTRK, hs = vh_sh_c[MC_CPU() & 1u], vi = (uint32_t)(v - t->v) % NVOICE, o, i, k;
    uint32_t inc = m->inc >> 1, ib = m->inc & 1u, cb = (uint32_t)v->s[7] >> 30, ph = v->ph[0], mp, sb, inc2, pa, pb;
    uint32_t rn = MT_RCP[n < 64u ? n : 64u], bdt = (m->inc >> 16) | 1u, brd = (1u << 30) / bdt;   /* (V7: the waves'
                                                         * increment a sample, Q16 of a cycle, for their band-limited jumps) */
    int32_t c85 = (MT_CK[hs][0] + 1) >> 1, c260 = (MT_CK[hs][1] + 1) >> 1;   /* (Q15: mt_p) */
    uint32_t cA = MT_CK[hs][2], cR = MT_CK[hs][3], c25 = MT_CK[hs][4];
    int32_t gg = (int32_t)(v->ph[2] & 0xFFFFu), hh = (int32_t)(v->ph[2] >> 16), gate = v->s[7] & 0x1FFFF;
    int32_t pre = v->s[0], lo = v->s[1], mid = v->s[2], post = v->s[3], dc = v->s[4], dc2 = v->s[6];
    int32_t e0 = (int32_t)((uint32_t)v->s[5] & 0xFFFFu) << 10, e1 = (int32_t)((uint32_t)v->s[5] >> 16) << 10;
    int32_t mc[8], mp0[8], g0[3], g1[3], sh = (m->shape - (64 << 8)) * 129 >> 6, su = t->mo_cur >> 8;   /* (the matrix's
                                                         * SHAPE moves MORPH; SUB the part's MORPH slot, slewed) */
    uint32_t ph2 = v->ph[1], cs = (2914u << hs) > 65535u ? 65535u : 2914u << hs;   /* (the sequence's glide, ~4 ms) */
    int32_t fl1 = mt_vx[tr][vi].f[0], fb1 = mt_vx[tr][vi].f[1], fl2 = mt_vx[tr][vi].f[2], fb2 = mt_vx[tr][vi].f[3];
    int32_t F1 = mt_vx[tr][vi].F[0], F2 = mt_vx[tr][vi].F[1], dF1 = 0, dF2 = 0, y2;
    int32_t oc[8], oc1[8], od[8] = {0}, tg[4];           /* the step's values (mt_ogc) now, at its end, a sample's ramp */
    int32_t gs = (int32_t)(((uint32_t)v->s[7] >> 17) & 0x1FFFu) << 3, cg = 590 << hs;   /* the gate smoothed again (~2.5 ms):
                                                         * its edges no clicks */
    int16_t *so = mt_vx[tr][vi].so;
    int32_t zs = -1;                                     /* (V7: the frame smoothed; the block's start: its own) */
    mt_ctl_t c0, c1;
    mt_cst_t K;
    if (!bt_hw_seg())                                    /* (the tables: the segment's; checked at power-on, cached) */
        return;
    if (!mt_tr[tr].on)
        mutant_block(t);
    sb = mt_tr[tr].b24 - (t->p[P_KEY] ? mt_vx[tr][vi].nb : 0u);   /* RETRIG ON: from the note's beat */
    mt_macros(tr, 0, sh, so, mp0);
    mt_ctl(mp0, gg, hh, gate, hs, &c0);
    mp = mt_sphase(sb, mp0);
    mt_const(mp0, hs, su, &K);
    mt_ogc(mp0, gg, hh, &K, oc);                         /* (the block's start: the last block's end, the same inputs) */
    pa = K.pa; pb = K.pb;
    mt_gest3(mp0, mp, g0);
    inc2 = m->inc + (uint32_t)mulq16((int32_t)m->inc, ((459u + (((uint32_t)clamp(mp0[MT_MORPH], 0, 65535) * 918u) >> 16)) *
                                                      (uint32_t)K.det) >> 7);   /* (the layer 7 .. 21 cents up, the wave's) */
    for (o = 0; o < n; o += MT_SUB) {
        uint32_t len = n - o < MT_SUB ? n - o : MT_SUB, A = MT_CSUB[hs][len], B = MT_BSUB[hs][len];
        uint32_t kk = ((o + len) * rn * 64u) >> 16, bb;   /* the step's end, in samples of the block */
        int32_t z, dz, pm, dpm, cm, dcm, gt, dgt, mi, dp, u, f;
        if (kk > 64u) kk = 64u;
        bb = sb + kk * mt_tr[tr].bi;
        mt_macros(tr, kk, sh, so, mc);
        mt_seq(t, v->note, bb, mc, tg);                  /* the sequence: its offsets glide to the step's targets */
        for (k = 0; k < 4u; k++)
            so[k] = (int16_t)clamp(so[k] + mt_m(tg[k] - so[k], cs), -32767, 32767);
        mt_macros(tr, kk, sh, so, mc);                   /* (the macros again, with the offsets where they are now) */
        mt_const(mc, hs, su, &K);
        mp = mt_sphase(bb, mc);
        mt_gest3(mc, mp, g1);
        gg += mt_m(g0[0] - gg, A) + mt_m(g1[0] - g0[0], B);
        hh += mt_m(g0[1] - hh, A) + mt_m(g1[1] - g0[1], B);
        gate += mt_m(g0[2] - gate, A) + mt_m(g1[2] - g0[2], B);
        gg = clamp(gg, 0, 65535); hh = clamp(hh, 0, 65535); gate = clamp(gate, 0, 65535);
        mt_ctl(mc, gg, hh, gate, hs, &c1);
        mi = (int32_t)MT_RCP[len];                       /* (the ramps across the step: x / len) */
        z = c0.z; dz = mt_m(c1.z - c0.z, (uint32_t)mi);
        if (zs < 0) zs = z;
        pm = c0.pm; dpm = mt_m(c1.pm - c0.pm, (uint32_t)mi);
        cm = c0.cm; dcm = mt_m(c1.cm - c0.cm, (uint32_t)mi);   /* (Q16 << 8: Q24, mt_p takes cm >> 9) */
        gt = c0.gt; dgt = mt_m(c1.gt - c0.gt, (uint32_t)mi);
        /* the formants' corners at the step's end: 280 x 2^(3.2 u) Hz and 1.7 x that + 200, u = .2 + .45 VOWEL + .9 AMOUNT
         * (gg - .5) + .125 (hh - .5) */
        dp = clamp(mc[MT_AMT], 0, 65536);
        u = 13107 + ((clamp(mc[MT_VOWEL], 0, 65536) * 29491) >> 16) + ((((gg - 32768) * (dp >> 4)) >> 12) * 85197 >> 16) +
            ((hh - 32768) >> 3);   /* (V7: the motion 1.3 x AMOUNT: the yoy) */
        u = clamp(u, 0, 65535);
        f = (int32_t)((280u * mt_exp2((u * 205) >> 6)) >> 16);
        dF1 = mt_m(mt_svc((uint32_t)f, hs) - F1, (uint32_t)mi);
        dF2 = mt_m(mt_svc((uint32_t)(f + (f * 45875 >> 16) + 200), hs) - F2, (uint32_t)mi);
        pa = K.pa; pb = K.pb;
        mt_ogc(mc, gg, hh, &K, oc1);
        for (k = 0; k < 8u; k++)
            od[k] = mt_m(oc1[k] - oc[k], (uint32_t)mi);
        for (i = 0; i < len; i++) {
            int32_t y, body, air, b0, b1, a, sum, sig, los, sn, zz, x, h, Y, g1;
            uint32_t p;
            z += dz; pm += dpm; cm += dcm; gt += dgt;
            for (k = 0; k < 8u; k++) oc[k] += od[k];
            F1 += dF1; F2 += dF2;
            cb += ib;                                    /* (the octave down's lost bit, carried: the phase exact) */
            ph += inc + (cb >> 1);
            cb &= 1u;
            sn = mt_psin(ph << 1);                       /* (the note's sine: the modulation's, the sub's) */
            p = ph + (uint32_t)(pm * sn);                /* + MORPH .018 sin(2 phase) (.35 + .65 hh) */
            zs += (z - zs) >> 2;                         /* (V7) the frame smoothed a sample (~1.9 kHz): the steps'
                                                         * ramps no corners (their images' fizz) */
            zz = (int32_t)(((uint32_t)zs * 4369u) >> 16);
            Y = mt_ogp(K.fa, zz, p << 1, bdt, brd);                /* the wave at the note, its frame */
            if (K.df) Y += ((mt_ogp(K.fb, zz, p << 1, bdt, brd) - Y) * (int32_t)(K.df >> 1)) >> 14;
            y = Y * 512;                                 /* Q24 */
            ph2 += inc2;                                 /* the layer: another wave, detuned, its frame opposite */
            if (oc[6] | od[6]) {
                uint32_t p2 = ph2 + (uint32_t)(pm * sn * 2);
                Y = mt_ogp(pa, 65535 - zz, p2, bdt, brd);
                if (K.df) Y += ((mt_ogp(pb, 65535 - zz, p2, bdt, brd) - Y) * (int32_t)(K.df >> 1)) >> 14;
                y2 = Y * 512;
            } else
                y2 = y;
            pre += mt_p(y - pre, c85); y -= pre;         /* 85 Hz high-pass */
            lo += mt_p(y - lo, c260);                    /* the low band (the wave's alone) */
            y += mt_p(y2 - pre - y, oc[6]);              /* the mid and the air with the layer */
            mid += mt_p(y - mid, cm >> 9);               /* the mid's corner: 650 + 2100 VOWEL + 500 AMOUNT hh Hz */
            body = mid - lo;
            air = y - mid;
            body = (mt_tanh(mt_d(body, oc[0]) + K.bias) - K.tb) * 512;
            x = body >> 1;                               /* the two formants moving in the body (Chamberlin) */
            fl1 += mt_p(fb1, F1); h = x - fl1 - mt_p(fb1, oc[2]); fb1 += mt_p(h, F1);
            fl2 += mt_p(fb2, F2); h = x - fl2 - mt_p(fb2, oc[2]); fb2 += mt_p(h, F2);
            body = mt_p(body, oc[3]) + mt_p(fb1, oc[4]) + mt_p(fb2, (oc[4] * 3) >> 2);
            los = mt_tanh(mt_d(lo, oc[5])) * 384 + (lo >> 2);   /* the low band saturated */
            air = mt_tanh(mt_d(air, K.adrv)) * oc[1] >> 6;
            b0 = mt_p(los, 21299) + body;                /* low x .65 + body */
            b1 = air;
            a = b0 < 0 ? -b0 : b0;                       /* the levellers' envelopes: 45 Hz up, 5 Hz down (Q24 cR) */
            e0 += a > e0 ? mt_m(a - e0, cA) : mulq16((a - e0) * 8, cR) >> 11;
            a = b1 < 0 ? -b1 : b1;
            e1 += a > e1 ? mt_m(a - e1, cA) : mulq16((a - e1) * 8, cR) >> 11;
            g1 = (int32_t)mt_gain(e1);
            b0 = clamp(b0, -(1 << 27), 1 << 27);          /* (V7: the formants' peaks to +-8: no product wraps) */
            sum = (((b0 >> 12) * (int32_t)mt_gain(e0)) >> 3) + (((b1 >> 12) * g1) >> 3);
            sum = clamp(sum, -(1 << 26), 1 << 26);         /* (V7: +-4, the one-poles' products in 32 bits) */
            dc += mt_m(sum - dc, c25);
            post += (((sum - dc - post) >> 11) * (int32_t)K.cpost) >> 4;   /* (mt_p's, to +-8) */
            /* (V7, the owner: "thin, cheap") the mids alone gated and driven, then their DC out (25 Hz: the drive's
             * of an uneven wave; s[6]); the sub beside them clean: a sine at the note (.26, x SUB), no octave under,
             * never in the drive nor the gate (no sub pumping the mids' saturation) */
            gs += mt_m(gt - gs, (uint32_t)cg);
            sig = mt_m(post - (post >> 2), (uint32_t)gs);   /* x (1 - .55 AMOUNT + .55 AMOUNT gate) */
            x = mt_tanh(mt_d(sig, K.odrv)) << 9;         /* (Q24) */
            dc2 += mt_m(x - dc2, c25);
            y = (((x - dc2) >> 9) * 24248 >> 15) + ((sn * ((8520 * oc[7]) >> 8)) >> 15);   /* tanh x .74, the sub .26 */
            y = y > 32767 ? 32767 : y < -32767 ? -32767 : y;   /* (the extremes' DC swing: bounded) */
#ifdef MT_TEST_RAW
            y = Y >> 1;
#endif
            out[o + i] += voice_amp(y, m, o + i);
        }
        c0 = c1;
        for (k = 0; k < 8u; k++) oc[k] = oc1[k];
        g0[0] = g1[0]; g0[1] = g1[1]; g0[2] = g1[2];
    }
    v->ph[0] = ph;
    v->ph[2] = (uint32_t)clamp(gg, 0, 65535) | (uint32_t)clamp(hh, 0, 65535) << 16;
    v->ph[1] = ph2;
    mt_vx[tr][vi].F[0] = (int16_t)F1; mt_vx[tr][vi].F[1] = (int16_t)F2;
    mt_vx[tr][vi].f[0] = fl1; mt_vx[tr][vi].f[1] = fb1; mt_vx[tr][vi].f[2] = fl2; mt_vx[tr][vi].f[3] = fb2;
    v->s[0] = pre; v->s[1] = lo; v->s[2] = mid; v->s[3] = post; v->s[4] = dc; v->s[6] = dc2;
    v->s[5] = (int32_t)((uint32_t)clamp(e0, 0, 65535 << 10) >> 10 | ((uint32_t)clamp(e1, 0, 65535 << 10) >> 10) << 16);   /* (V7:
                                                         * both envelopes in one, Q14: s[6] the drive's DC blocker) */
    v->s[7] = (int32_t)((uint32_t)clamp(gate, 0, 65535) | ((uint32_t)clamp(gs, 0, 65535) >> 3) << 17 | cb << 30);
}

/* (the screen: ui_being.c) the wave sounding now, one cycle of n points (Q15) and its name: the part's last voice
 * still sounding (its sequence's offsets, its gestures' frame), else the knobs' sound. Read by the interface: the
 * formulas only (no table of the segment's) */
static const char *const MT_WNAME[8] = {"WUB", "PULSE", "SAW", "YOY", "VOWEL", "FOLD", "SYNC", "CRUSH"};
static const char *mt_wave_now(const track_t *t, int16_t *y, uint32_t n)
{
    uint32_t tr = (uint32_t)(t - trk) % NTRK, k, fa, fb, df;
    int32_t mc[8], z, gg = 32768, d;
    int16_t none[4] = {0, 0, 0, 0};
    const int16_t *so = none;
    if (!bt_hw_seg()) {                                  /* (V7: mt_ogp in the second code segment) */
        for (k = 0; k < n; k++) y[k] = 0;
        return MT_WNAME[0];
    }
    for (k = 0; k < NVOICE; k++)
        if (t->v[k].active && t->v[k].env > 0) {
            so = mt_vx[tr][k].so;
            gg = (int32_t)(t->v[k].ph[2] & 0xFFFFu);
        }
    for (k = 0; k < 8u; k++)
        mc[k] = clamp((int32_t)(mt_tr[tr].b[k] >> 8) + (k < 4u ? so[k] : 0), 0, 65536);
    d = mc[MT_WAVE] * 7;
    fa = (uint32_t)d >> 16; if (fa > 7u) fa = 7u;
    fb = fa < 7u ? fa + 1u : 7u;
    df = fb == fa ? 0u : (uint32_t)(d - (int32_t)(fa << 16)) >> 1;
    z = clamp(1887437 + mc[MT_MORPH] * 132 + ((((mc[MT_AMT] * (gg - 32768)) >> 8) * 51) >> 6) +
              (((mc[MT_VOWEL] - 32768) * 1843) >> 5), 0, 15 << 20) >> 4;
    z = (int32_t)(((uint32_t)z * 4369u) >> 16);
    for (k = 0; k < n; k++) {
        uint32_t P = (uint32_t)((k << 16) / n) << 16;
        int32_t Y = mt_ogp(fa, z, P, 0, 0);
        if (df) Y += ((mt_ogp(fb, z, P, 0, 0) - Y) * (int32_t)(df >> 1)) >> 14;
        y[k] = (int16_t)clamp(Y, -32767, 32767);
    }
    return MT_WNAME[df >= 16384u ? fb : fa];
}

/* the part's MORPH TIME slots and three a MUTANT part never read otherwise (params.c track_desc): SUB, RETRIG, JUMP,
 * TONE, CHAOS (127 = 0 %, as the slot holds in a store of before), and the part's filter's CUT as BRIGHT */
static const char *const MT_RT_NM[2] = {"OFF", "ON"};   /* (a list of pointers: params.c desc_nm) */
static const param_desc_t MUTANT_XDESC[6] = {{"SUB", F_PCT, 0, 127, 127, 0}, {"RETRIG", F_ENUM, 0, 1, 0, MT_RT_NM},
                                             {"JUMP", F_PCT, 0, 127, 0, 0}, {"TONE", F_PCT, 0, 127, 0, 0},
                                             {"CHAOS", F_PCTINV, 0, 127, 127, 0}, {"BRIGHT", F_CUTOFF, 0, 127, 127, 0}};
static __attribute__((noinline)) const param_desc_t *mt_desc(uint32_t id)
{
    static const uint8_t I[6] = {P_MORPH, P_KEY, P_DXIMG, P_LRTRG, P_WRDEP, P_FCUT};
    uint32_t k;
    for (k = 0; k < 6u; k++)
        if (id == I[k])
            return &MUTANT_XDESC[k];
    return 0;
}
#define MT_ENV {29, 64, 127, 70}
/* name, {WAVE MORPH VOWEL DRIVE, PATTERN SPEED AMOUNT SHIFT} (0..100), ATK DEC SUS REL, the part's DIST, OTT (xp);
 * RETRIG SUB JUMP TONE CHAOS BRIGHT (MT_SEQ; BRIGHT open: the part's filter off, no cost, each wave its own
 * corner) */
#define MT_SEQ(rt, su, jm, tn, ch, br) MODS(P_KEY, rt, P_MORPH, su, P_DXIMG, jm, P_LRTRG, tn, P_WRDEP, 127 - (ch), P_FCUT, br)
/* (V7, the owner: "thin and cheap, harsh", toward dubstep / riddim) each sound designed to a spectrum: the sub at the
 * note, the mids' octaves falling ~3 dB each to the top (tests/ tools: the octaves measured at A1 and E2); the part's
 * DIST off (the engine's drives band-limited), its OTT moderate. The sequence (JUMP TONE: the generative) off but in
 * the last four (MUTATE), each note there its own run. (The owner: "more yoy": the formants of every wave up, their
 * motion with AMOUNT 1.3 x, sharper; each preset its vowel swinging an octave or more on the wobble) */
static const preset_t MUTANT_PRESETS[] = {
    {"WUB", {6, 39, 75, 100, 0, 23, 93, 20}, MT_ENV, 0, 1 | TAG(BASS), FX(0, 0, 0, 0), PAT(2), .xp = 55, MT_SEQ(0, 58, 0, 0, 0, 127)},
    {"RIDDIM", {21, 48, 70, 38, 55, 45, 97, 0}, MT_ENV, 0, 1 | TAG(BASS), FX(0, 0, 0, 0), PAT(2), .xp = 55, MT_SEQ(0, 127, 0, 0, 0, 127)},
    {"REESE", {26, 63, 92, 73, 0, 0, 55, 0}, MT_ENV, 0, 1 | TAG(BASS), FX(0, 0, 0, 0), PAT(2), .xp = 55, MT_SEQ(0, 125, 0, 0, 0, 127)},
    {"YOY", {45, 79, 86, 96, 0, 34, 96, 20}, MT_ENV, 0, 1 | TAG(BASS), FX(0, 0, 0, 0), PAT(2), .xp = 55, MT_SEQ(0, 127, 0, 0, 0, 127)},
    {"GROWL", {38, 43, 69, 79, 9, 45, 75, 40}, MT_ENV, 0, 1 | TAG(BASS), FX(0, 0, 0, 0), PAT(2), .xp = 55, MT_SEQ(0, 46, 0, 0, 0, 127)},
    {"VOWEL", {59, 64, 79, 100, 64, 45, 80, 50}, MT_ENV, 0, 1 | TAG(BASS), FX(0, 0, 0, 0), PAT(2), .xp = 55, MT_SEQ(0, 88, 0, 0, 0, 127)},
    {"METAL", {76, 0, 64, 100, 36, 56, 100, 20}, MT_ENV, 0, 1 | TAG(BASS), FX(0, 0, 0, 0), PAT(2), .xp = 55, MT_SEQ(0, 71, 0, 0, 0, 127)},
    {"TEAROUT", {86, 97, 90, 92, 45, 67, 91, 60}, MT_ENV, 0, 1 | TAG(BASS), FX(0, 0, 0, 0), PAT(2), .xp = 55, MT_SEQ(0, 84, 0, 0, 0, 127)},
    {"HEAVY", {27, 69, 36, 100, 18, 56, 91, 10}, MT_ENV, 0, 1 | TAG(BASS), FX(0, 0, 0, 0), PAT(2), .xp = 55, MT_SEQ(0, 127, 0, 0, 0, 127)},
    {"WOBBLE", {14, 39, 69, 100, 0, 23, 94, 30}, MT_ENV, 0, 1 | TAG(BASS), FX(0, 0, 0, 0), PAT(2), .xp = 55, MT_SEQ(0, 50, 0, 0, 0, 127)},
    {"NEURO", {31, 51, 93, 76, 27, 67, 41, 40}, MT_ENV, 0, 1 | TAG(BASS), FX(0, 0, 0, 0), PAT(2), .xp = 55, MT_SEQ(0, 67, 0, 0, 0, 127)},
    {"GRIT", {98, 49, 79, 75, 82, 45, 71, 30}, MT_ENV, 0, 1 | TAG(BASS), FX(0, 0, 0, 0), PAT(2), .xp = 55, MT_SEQ(0, 97, 0, 0, 0, 127)},
    /* MUTATE: the sequence on, each note its run of waves, vowels and drive */
    {"MUTATOR", {40, 0, 100, 100, 18, 45, 60, 30}, MT_ENV, 0, 1 | TAG(BASS), FX(0, 0, 0, 0), PAT(2), .xp = 55, MT_SEQ(1, 40, 90, 70, 0, 127)},
    {"TALKER", {57, 98, 75, 100, 9, 45, 75, 40}, MT_ENV, 0, 1 | TAG(BASS), FX(0, 0, 0, 0), PAT(2), .xp = 55, MT_SEQ(1, 42, 25, 80, 30, 127)},
    {"SHIFTER", {20, 67, 69, 83, 27, 45, 94, 20}, MT_ENV, 0, 1 | TAG(BASS), FX(0, 0, 0, 0), PAT(2), .xp = 55, MT_SEQ(0, 124, 90, 40, 50, 127)},
    {"GLITCH", {96, 30, 76, 100, 73, 67, 54, 30}, MT_ENV, 0, 1 | TAG(BASS), FX(0, 0, 0, 0), PAT(2), .xp = 55, MT_SEQ(1, 90, 70, 60, 90, 127)},
};
static const engine_t ENG_MUTANT = {
    .name = "MUTANT",
    .page_title = {"SOUND", "RHYTHM"},
    .edit = {
        {"WAVE", F_INT, 0, 100, 43, 0},
        {"MORPH", F_INT, 0, 100, 60, 0},
        {"VOWEL", F_INT, 0, 100, 55, 0},
        {"DRIVE", F_INT, 0, 100, 70, 0},
        {"PATTERN", F_INT, 0, 100, 18, 0},
        {"SPEED", F_INT, 0, 100, 45, 0},
        {"AMOUNT", F_INT, 0, 100, 85, 0},
        {"SHIFT", F_INT, 0, 100, 30, 0},
    },
    .presets = MUTANT_PRESETS,
    .npresets = NELEM(MUTANT_PRESETS),
    .note_on = mutant_note_on,
    .render = mutant_render,
    .block = mutant_block,
    .half = 1,                                           /* (voice_half: the increment doubled, hs the coefficients' rate) */
    .knob = {P_E0, P_E1, P_E2, P_E3},
};
