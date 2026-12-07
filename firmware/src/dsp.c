/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
 * Portions Copyright (C) 2026 Juan Ignacio Antonucci (Juan Jiant) */
/* Shared DSP building blocks for the Felucca engines (all fixed point).
 * Voice output convention: add sample * amp to out[], where a full-scale
 * oscillator at amp = 1.0 (Q15 32767) contributes VOICE_FS. */
#define VOICE_FS 24000           /* per-voice level: one voice peaks near -6 dBFS before the master */

static inline int32_t mulq15(int32_t a, int32_t b) { return (a * b) >> 15; }
/* (engopt) x / 3 as C rounds it (towards zero), exact for every int32, as one 32x32 -> 64 product: the FM-1's clang
 * makes a constant's division its divide instruction (iterative), outside tools/build.py DIV_FNS */
static inline int32_t sdiv8(int32_t x) { return (x + ((x >> 31) & 7)) >> 3; }   /* (x / 8 towards zero) */
static inline int32_t sdiv3(int32_t x) { return (int32_t)(((int64_t)x * 0x55555556) >> 32) + (int32_t)((uint32_t)x >> 31); }
/* a * k / 65536 without 64-bit: a up to 2^31, k Q16 */
static inline int32_t mulq16(int32_t a, uint32_t k)
{
    return (int32_t)(((a >> 16) * (int32_t)k) + (int32_t)(((uint32_t)(a & 0xFFFF) * k) >> 16));
}
static inline int32_t clamp(int32_t v, int32_t lo, int32_t hi) { return v < lo ? lo : v > hi ? hi : v; }

/* sine, linearly interpolated between the 1024 table points (plain lookup: THD -55 dB); (devcpu) the points from their
 * first quarter (SINE_Q, in RAM: gen_tables.py), mirrored: the same values as the whole table's, bit for bit */
static inline int32_t sine_i(uint32_t ph)
{
    uint32_t i = ph >> 22, k = i & 255u, m = i & 256u ? 256u - k : k;
    int32_t a = SINE_Q[m], b = SINE_Q[i & 256u ? m - 1u : m + 1u], s = -(int32_t)((i >> 9) & 1u);
    a = (a ^ s) - s;
    b = (b ^ s) - s;
    return a + (((b - a) * (int32_t)((ph >> 7) & 0x7FFFu)) >> 15);
}
#define osc_sine sine_i                                  /* (funcbank, flash: one copy, not a second) */



static inline int32_t osc_tri(uint32_t ph)
{
    int32_t s = (int32_t)(ph >> 15);                 /* 0..131071 */
    return s < 65536 ? s - 32768 : 98303 - s;
}

/* tanh(x / 32768) * 32767, linearly interpolated (a plain lookup gives
 * 256-unit steps, audible on quiet signals) */
static inline int32_t softclip(int32_t x)
{
    int32_t a = x < 0 ? -x : x, i = a >> 8, y;
    if (i >= 256)
        y = TANH_Q15[256];                           /* continuous with the table */
    else
        y = TANH_Q15[i] + (((TANH_Q15[i + 1] - TANH_Q15[i]) * (a & 255)) >> 8);
    return x < 0 ? -y : y;
}

/* xorshift32 */
static inline uint32_t noise32(int32_t *st)
{
    uint32_t s = (uint32_t)*st;
    s ^= s << 13;
    s ^= s >> 17;
    s ^= s << 5;
    *st = (int32_t)s;
    return s;
}

/* Trapezoidal SVF (A. Simper), unconditionally stable. Coefficients per
 * block in Q13; signals stay within +-150000 so products fit in 32 bits. */
typedef struct { int32_t a1, a2, a3; } tsvf_t;
static inline void tsvf_coef_k(tsvf_t *c, int32_t cut, int32_t k)   /* cut: 0..127 << 8, k: damping Q12 */
{
    int32_t i, g, den;
    cut = clamp(cut, 0, 127 << 8);
    i = cut >> 8;
    g = SVF_G[i];
    if (i < 127)                                       /* between table points: sweeps without 128 steps */
        g += ((SVF_G[i + 1] - g) * (cut & 255)) >> 8;
    den = 4096 + ((g * (g + k)) >> 12);
    c->a1 = (int32_t)((4096u << 13) / (uint32_t)den);
    c->a2 = (c->a1 * g) >> 12;
    c->a3 = (c->a2 * g) >> 12;
}
static inline void tsvf_coef(tsvf_t *c, int32_t cut, int32_t reso)   /* reso 0..127: damping 2.0 .. ~0.15 */
{
    tsvf_coef_k(c, cut, 8192 - reso * 7600 / 127);
}

static inline int32_t tsvf_lp(const tsvf_t *c, int32_t in, int32_t *ic1, int32_t *ic2)
{
    int32_t v3 = in - *ic2;
    int32_t v1 = (c->a1 * *ic1 + c->a2 * v3) >> 13;
    int32_t v2 = *ic2 + ((c->a2 * *ic1 + c->a3 * v3) >> 13);
    *ic1 = clamp(2 * v1 - *ic1, -150000, 150000);
    *ic2 = clamp(2 * v2 - *ic2, -150000, 150000);
    return v2;
}

/* amplitude ramp over the block. Blocks are always CTL long, so x / CTL is a
 * shift (rounded towards zero, as a division); the compiler at -Os keeps
 * even constant divisions as a hardware divide, once per sample and voice */
#define CTL_LOG2 6
#if (1 << CTL_LOG2) != CTL
#error "CTL_LOG2 does not match CTL"
#endif
static inline int32_t amp_at(const vmod_t *m, uint32_t i)
{
    int32_t x = (m->amp1 - m->amp0) * (int32_t)i;
    return m->amp0 + ((x + ((x >> 31) & (CTL - 1))) >> CTL_LOG2);
}

/* a voice's sample s (Q15) at the amplitude ramp's sample i, scaled to the voice level (VOICE_FS);
 * engines whose signal peaks near half scale add it << 1. (tailfix, as JIANT FM V10.8.88: the bitcrushed tail) One
 * truncation, not two: the product s x amp (< 2^31, as mulq15's was) >> 9, then x VOICE_FS / 64 (375) >> 15, the same
 * instructions (mulq15 twice dropped its 15 low bits in the middle: a second error ~0.7 LSB, the tail ~2 dB grainier) */
#if VOICE_FS % 64
#error "voice_amp: VOICE_FS / 64 must be whole"
#endif
static inline int32_t voice_amp(int32_t s, const vmod_t *m, uint32_t i)
{
    return (((s * amp_at(m, i)) >> 9) * (VOICE_FS >> 6)) >> 15;
}
/* (tailfix) hal/fm1_cc.h's fm1_pad2 where it is included (the device), nothing on the hosts: a pinned function kept at
 * its recorded size (tools/audio_layout.txt), out of its loops */
#ifdef FM1_INLINE
#define DSP_PAD2() fm1_pad2()
#else
#define DSP_PAD2() ((void)0)
#endif
/* (tailfix, as JIANT FM V10.8.88) voice_amp(s, m, i) << 1 with its low bit: x 2 in the last shift (DRUM-W's hits) */
static inline int32_t voice_amp2(int32_t s, const vmod_t *m, uint32_t i)
{
    return (((s * amp_at(m, i)) >> 9) * (VOICE_FS >> 6)) >> 14;
}

/* linear up to k, then a soft knee: only the peaks above k saturate (|y| - k must stay < 2^30) */
static inline int32_t soft_knee(int32_t y, int32_t k)
{
    int32_t a = y < 0 ? -y : y;
    if (a <= k)
        return y;
    a = k + (softclip((a - k) * 2) >> 1);
    return y < 0 ? -a : a;
}

/* (v14h, the owner's formula references' clip) atan(1.2 x) / 1.2, x Q15: soft, never past +-1.31 (a polynomial atan
 * under 1, pi/2 - atan(1/y) over it: 0.1 % off) */
static __attribute__((noinline)) int32_t atan_clp(int32_t x)
{
    int32_t y = x + x / 5, a = y < 0 ? -y : y, r = a > 32768 ? (int32_t)((1u << 30) / (uint32_t)a) : a, f;
    f = ((25736 * r) >> 15) + ((((r * (32768 - r)) >> 15) * (8018 + ((2173 * r) >> 15))) >> 15);
    if (a > 32768) f = 51472 - f;
    f = (f * 27307) >> 15;
    return y < 0 ? -f : f;
}

/* phase increment of pitch16 (1/16 semitone) plus ct cents: whole 1/16 semitones from the table,
 * the rest (and fine, in 1/4096) as a factor (1 ct = 2.367 / 4096) */
static inline uint32_t cents_inc(int32_t pitch16, int32_t ct, int32_t fine)
{
    int32_t d16 = ct * 16 / 100, rem = ct * 16 - d16 * 100;          /* rem: 1/1600 semitone */
    uint32_t inc = pitch_inc(clamp(pitch16 + d16, 0, 2047));
    return inc + (uint32_t)((int32_t)(inc >> 12) * (rem * 2367 / 16000 + fine));
}
