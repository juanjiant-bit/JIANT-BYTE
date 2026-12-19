/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Juan Ignacio Antonucci (Juan Jiant) */
/* (MUTANT, engine 21) MUTANT V8: JIANT FM's MUTANT (V10.9.41, eng_mutant.c of feature/v10.9.31-mutant, the sound the
 * owner approved: "mucho mejor"; docs: MUTANT_para_BYTE.md) brought to BYTE in place of V6 / V7 (git keeps them). The
 * yoy the way it is made: a dense source, driven lightly, through ONE resonant low pass (Q ~12) whose peak is swept
 * between a vowel's two corners, and a sample-and-hold held near 5 kHz on the note's own cycle: the peak's image
 * (R - f) moving against the peak, the two meeting at R / 2 and parting (the "contrary motion" of a clean yoi), driven
 * lightly again, its highs opened with the gesture, a clean sine sub at the note under it:
 *   SOUND  WAVE (WUB a sine bent by itself, SAW and its twin, GROWL a sine FM'd an octave up, SQUARE; neighbours
 *          mixed, the four in a ring), MORPH (inside the wave: the bend, the detune, the FM index, the width; the
 *          gesture takes it up), DRIVE (the hold's rate: 9 kHz at 16 .. ~3.3 kHz at 127; past 64 a bitcrush on the
 *          gesture), COMB (a comb tuned to the note: the wave less itself a fraction of its cycle on, 1/2 hollow .. 1/8
 *          metal with the gesture)
 *   YOY    PATTERN (STEADY every step says it; E3 E5 OFFBEAT those steps, the rest a third as loud, each step cut its
 *          last eighth), SPEED (the step: 1/2 1/4 1/8 1/8T 1/16 1/32; each step one "yoy", (1 - cos) / 2 of it),
 *          AMOUNT (how far the gesture moves the vowel, MORPH and the highs; a step's front up to 1.55x), VOWEL (the
 *          peak's two corners: YOY i-o, YAH i-a, WOW u-a, OI o-i, YEA e-a, WAH u-o, YOU i-u, EOW e-o, AYE a-i, OUI u-i)
 *   OUTPUT OTT (the part's), DIST (the part's), BRIGHT (the part's low pass), SUB (the sine's level)
 * The gesture from the note's start on the song's beats (fx.c deq_beat, Q16): the same "yoy" each step, no doubled
 * speed, no wave mutating on a hit (the owner: "parecen bytebeats random"). The matrix's SHAPE moves MORPH. State in the
 * voice's own: ph[0] the wave, ph[1] its twin, ph[2] the sub; s[0] s[1] the low pass, s[2] the note's beats, s[3] the
 * last beat, s[4] the DC blocker, s[6] the highs' low pass, s[7] the held sample (high 16) and its step (low 16). No RAM of its own, no
 * table but the shared ones (SINE_Q SVF_G TANH_Q15). Per sample 32-bit products only (core.h mul64) */
#ifndef ENGI_MUTANT
#define ENGI_MUTANT 21u
#endif
static uint32_t deq_beat;                                /* (fx.c) */
enum { MT_WUB, MT_SAW, MT_GRL, MT_SQR, MT_NW };
static const uint16_t MT_PATM[4] = {0x0000u, 0x4949u, 0x1249u, 0x4444u};   /* the 1/16 hits: none, E3 x2, E5, offbeats */
static const uint8_t MT_SPD[6] = {1, 2, 4, 6, 8, 16};  /* half cycles a beat: 1/2 1/4 1/8 1/8T 1/16 1/32 */
/* each VOWEL's peak, from (the gesture closed) to (open), as tsvf cutoffs (dsp.c: 30 Hz .. 16 kHz in 127 << 8): YOY
 * 1.6 -> 2.5 kHz (the clean references'), YAH 1.2 -> 2.6, WOW 0.7 -> 1.6, OI 2.5 -> 1.6, YEA 2.0 -> 1.2, WAH 0.9 -> 1.8,
 * YOU 2.5 -> 0.9, EOW 2.0 -> 1.1, AYE 1.3 -> 2.5, OUI 0.9 -> 2.5 kHz */
static const uint16_t MT_YP[10][2] = {{20590, 22901}, {19100, 23104}, {16309, 20590}, {22901, 20590}, {21745, 19100},
                                      {17611, 21200}, {22901, 17611}, {21745, 18650}, {19515, 22901}, {17611, 22901}};
static void mutant_note_on(track_t *t, voice_t *v)
{
    (void)t;
    if (!v->env) {                                       /* (silent: from zero; BYTE: the filters' too, a voice another
                                                         * engine left) */
        v->ph[0] = v->ph[1] = v->ph[2] = 0;
        v->s[0] = v->s[1] = v->s[4] = v->s[6] = v->s[7] = 0;
    }
    v->s[2] = 0;                                         /* (the gesture from the note's start: its beats) */
    v->s[3] = (int32_t)deq_beat;
}
static __attribute__((noinline)) int32_t mt_osc(uint32_t w, uint32_t ph, uint32_t ph2, int32_t mo)
{
    int32_t a, b;
    switch (w) {
    case MT_WUB: return sine_i(ph + (uint32_t)(sine_i(ph) * mo) * 400u);   /* (a sine bent by itself: ~2.4 rad) */
    case MT_GRL: return sine_i(ph + (uint32_t)(sine_i(ph << 1) * mo) * 420u);   /* (FM'd an octave up) */
    case MT_SQR: return (ph >> 16) < 32768u + (uint32_t)mo * 200u ? 30000 : -30000;
    default:                                             /* SAW: a saw and its twin (BYTE: falling, its fundamental
                                                         * the sub's phase: FM's rising saw cancelled the sub) */
        a = 32768 - (int32_t)(ph >> 16); b = 32768 - (int32_t)(ph2 >> 16);
        return (a + b) >> 1;
    }
}
/* the gate at the note's beat q (Q16): with a PATTERN its steps sound and the rest a third as loud, each step cut its
 * last eighth (the chop's gap); a step's front up to 1.55x over its first ~9 % (AMOUNT's share); STEADY never cut */
static __attribute__((noinline)) int32_t mt_gate(uint32_t q, uint32_t sp, uint32_t pat, int32_t am)
{
    uint32_t pos = (q >> 1) * sp, f = pos & 0xFFFFu;
    int32_t fa = f < 6144u ? (int32_t)(6144u - f) * 3 * am / 127 : 0;
    if (!pat) return 32767 + fa;
    if (f > 57344u) return 0;                            /* (the gap) */
    if (!((pat >> ((pos >> 16) & 15u)) & 1u)) return 11000;   /* (the rest a third, not silent) */
    if (fa) return 32767 + fa;
    return f < 1024u ? (int32_t)(f << 5) : 32767;        /* (a 1/64 step's attack: no click) */
}
/* the two neighbour waves mixed (fr: w1's share, /256) */
static __attribute__((noinline)) int32_t mt_mix(uint32_t w0, uint32_t w1, int32_t fr, uint32_t ph, uint32_t ph2, int32_t mo)
{
    int32_t x = mt_osc(w0, ph, ph2, mo);
    return fr ? x + ((mt_osc(w1, ph, ph2, mo) - x) * fr >> 8) : x;
}
/* the gesture at the note's beat q (Q16): its step's "yoy" if PATTERN says that step, times AMOUNT (0 .. 32767) */
static __attribute__((noinline)) int32_t mt_curve(uint32_t q, uint32_t sp, uint32_t pat, int32_t am)
{
    uint32_t pos = (q >> 1) * sp;                        /* (the steps, Q16: q x sp / 2) */
    if (pat && !((pat >> ((pos >> 16) & 15u)) & 1u)) return 0;
    return (int32_t)((uint32_t)am * ((uint32_t)(32768 - sine_i((pos << 16) + 0x40000000u)) >> 1) >> 7);
}
static void mutant_render(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    const int16_t *p = t->p;
    int32_t wv, mo = clamp(p[P_E1] + ((m->shape - (64 << 8)) >> 8), 0, 127), am = clamp(p[P_E6], 0, 127), md, dg;
    int32_t md0, wb, mb, dm, gt, dgt, gh, fr, c1;
    uint32_t pat, sp, cq, w0, w1, i, b = deq_beat, d, inc = m->inc, inc2, ds;
    int32_t dv = clamp(p[P_E2], 0, 127), drv = 4096 + dv * 240, cg = clamp(p[P_E3], 0, 127) * 2;
    int32_t sub = clamp(p[P_MORPH], 0, 127) * 122;       /* (BYTE: SUB on OUTPUT, the part's MORPH TIME slot; 127: FM's) */
    uint32_t vi = (uint32_t)clamp(p[P_E7], 0, 9);
    int32_t ic1 = v->s[0], ic2 = v->s[1], hold = v->s[6], dc = v->s[4];
    uint32_t dclk = (uint32_t)v->s[7] & 0xFFFFu;
    int32_t sh = (v->s[7] >> 16) * 2;                     /* (the held sample, 16 bits over its step's: s[7]) */
    tsvf_t f1;
    if (n > CTL) n = CTL;
    d = b - (uint32_t)v->s[3];                           /* (the song's beats this block, Q16) */
    v->s[3] = (int32_t)b;
    pat = MT_PATM[clamp(p[P_E4], 0, 3)];
    sp = MT_SPD[clamp(p[P_E5], 0, 5)];
    md0 = mt_curve((uint32_t)v->s[2], sp, pat, am);
    v->s[2] += (int32_t)d;                               /* (the note's beats, Q16) */
    md = mt_curve((uint32_t)v->s[2], sp, pat, am);
    c1 = MT_YP[vi][0] + ((MT_YP[vi][1] - MT_YP[vi][0]) * md >> 15);   /* (the peak from one corner to the other) */
    tsvf_coef_k(&f1, c1, 340);                           /* (the peak: resonant, Q ~12) */
    wb = clamp(p[P_E0], 0, 127) * (MT_NW - 1) * 256 / 127;
    wv = wb << 8;
    mb = mo; mo = md0 * 128; dm = ((md - md0) * 128) / (int32_t)(n ? n : 1u);   /* (the gesture, Q22: a ramp) */
    inc2 = inc + (inc >> 12) * (uint32_t)(2 + (mb + ((127 - mb) * md >> 15)) / 8);   /* (the twin: up to ~0.4 %) */
    /* the hold's rate R from 9 kHz (DRIVE 16) to ~3.3 kHz (127), on the note's cycle (ds steps a cycle, R / f0: its
     * images stay harmonics); under DRIVE 16 off */
    ds = dv >= 16 ? (uint32_t)(9000 - dv * 45) * 97391u / (inc | 1u) : 0u;
    ds = ds > 1024u ? 1024u : ds < 4u && ds ? 4u : ds;
    cq = dv > 64 ? (uint32_t)((dv - 64) * md >> 15) * 6u / 63u : 0u;   /* (the bitcrush: up to 6 bits off) */
    dg = 4096 + dv * 48;                                 /* (the drive after it light: the references clean) */
    gh = (127 - am) * 6 * 16;                            /* (the highs: 0 closed .. 1.5x open; AMOUNT 0 ~0.75x) */
    gh += (int32_t)((uint32_t)md * (uint32_t)(1536 * 16 - gh) >> 15);
    gt = mt_gate((uint32_t)v->s[2] - d, sp, pat, am) << 8;
    if (gt > 32767 << 8) gh += ((gt >> 8) - 32767) * 16 / 9;   /* (the front brighter: up to +2x its highs) */
    dgt = ((mt_gate((uint32_t)v->s[2], sp, pat, am) << 8) - gt) / (int32_t)(n ? n : 1u);   /* (the chop's ramp, Q23) */
    for (i = 0; i < n; i++) {
        int32_t wq = (wv >> 8) & (MT_NW * 256 - 1), mi = mb + ((127 - mb) * (mo >> 7) >> 15), x, y;
        fr = wq & 255; w0 = (uint32_t)wq >> 8; w1 = (w0 + 1u) & (MT_NW - 1u);
        x = mt_mix(w0, w1, fr, v->ph[0], v->ph[1], mi);
        if (cg) {                                        /* COMB: the wave less itself a fraction of its cycle on */
            uint32_t of = 0x80000000u - (uint32_t)(mo >> 7) * 49152u;
            x -= mt_mix(w0, w1, fr, v->ph[0] + of, v->ph[1] + of, mi) * cg >> 8;
            x >>= 1;
        }
        mo += dm;
        x = softclip(x * drv >> 12) >> 1;
        y = tsvf_lp(&f1, x, &ic1, &ic2) * 3 >> 1;         /* (the resonant low pass: its peak and the body under it) */
        if (!ds) sh = y;
        else {
            uint32_t sg = ((v->ph[0] >> 20) * ds) >> 12;  /* (the cycle's step) */
            if (sg != dclk) dclk = sg, sh = y;
        }
        y += (sh - y) * 5 >> 3;                          /* (the hold 5/8 in: its images ~-8 dB) */
        y = cq ? (y >> cq) * (1 << cq) : y;
        y = softclip(clamp(y, -200000, 200000) * dg >> 12) >> 1;
        hold += (y - hold) >> 2;                         /* (a low pass ~1.7 kHz of it: the highs over it, with the gesture) */
        y = y + ((y - hold) * (gh >> 4) >> 10);
        dc += (y - dc) >> 9; y -= dc;                    /* (BYTE: the DC out, ~14 Hz: an uneven wave's, the comb's) */
        y += sine_i(v->ph[2]) * sub >> 15;
        y = clamp(y, -40000, 40000) * (gt >> 8) >> 15; gt += dgt;   /* (the chop, the sub with it) */
        v->ph[0] += inc; v->ph[1] += inc2; v->ph[2] += inc;
        out[i] += voice_amp(y >> 1, m, i) * 2;
    }
    v->s[0] = ic1; v->s[1] = ic2; v->s[4] = dc; v->s[6] = hold;
    v->s[7] = (int32_t)(((uint32_t)(clamp(sh, -65536, 65534) >> 1) << 16) | dclk);
}
static const char *const N_MTWV[MT_NW] = {"WUB", "SAW", "GROWL", "SQUARE"};
static const char *const N_MTPAT[4] = {"STEADY", "E3", "E5", "OFFBEAT"};
static const char *const N_MTSPD[6] = {"1/2", "1/4", "1/8", "1/8T", "1/16", "1/32"};
static const char *const N_MTVW[10] = {"YOY", "YAH", "WOW", "OI", "YEA", "WAH", "YOU", "EOW", "AYE", "OUI"};
/* (the screen: ui_being.c) one cycle of the wave WAVE and MORPH make (n points, Q15) and its name */
static const char *mt_wave_now(const track_t *t, int16_t *y, uint32_t n)
{
    int32_t wq = clamp(t->p[P_E0], 0, 127) * (MT_NW - 1) * 256 / 127, mo = clamp(t->p[P_E1], 0, 127);
    uint32_t k, w0 = (uint32_t)wq >> 8, w1 = (w0 + 1u) & (MT_NW - 1u);
    for (k = 0; k < n; k++) {
        uint32_t P = (uint32_t)((k << 16) / n) << 16;
        y[k] = (int16_t)clamp(mt_mix(w0, w1, wq & 255, P, P + 0x2000000u, mo), -32767, 32767);
    }
    return N_MTWV[(wq & 255) >= 128 ? w1 : w0];
}
/* (params.c track_desc) the part's MORPH TIME slot as SUB, its filter's CUT as BRIGHT: OUTPUT's */
static const param_desc_t MUTANT_XDESC[2] = {{"SUB", F_PCT, 0, 127, 127, 0}, {"BRIGHT", F_CUTOFF, 0, 127, 127, 0}};
static __attribute__((noinline)) const param_desc_t *mt_desc(uint32_t id)
{
    return id == P_MORPH ? &MUTANT_XDESC[0] : id == P_FCUT ? &MUTANT_XDESC[1] : 0;
}
/* {WAVE, MORPH, DRIVE, COMB, PATTERN, SPEED, AMOUNT, VOWEL}, {A D S R}, fenv, mono; the sub full, BRIGHT open */
#define MT_OUT MODS(P_MORPH, 127, P_FCUT, 127)
static const preset_t MUTANT_PRESETS[] = {
    {"YOY", {42, 70, 88, 0, 0, 2, 127, 0}, {0, 64, 127, 20}, 0, 1 | TAG(BASS), FX(0, 0, 0, 0), PAT(2), MT_OUT},
    {"WUB", {0, 90, 90, 0, 0, 1, 127, 2}, {0, 64, 127, 20}, 0, 1 | TAG(BASS), FX(0, 0, 0, 0), PAT(2), MT_OUT},
    {"GROWL", {85, 90, 100, 50, 2, 4, 127, 5}, {0, 64, 127, 20}, 0, 1 | TAG(BASS), FX(0, 0, 0, 0), PAT(2), MT_OUT},
    {"RIDDIM", {127, 40, 90, 40, 3, 3, 127, 1}, {0, 64, 127, 20}, 0, 1 | TAG(BASS), FX(0, 0, 0, 0), PAT(2), MT_OUT},
    {"METAL", {42, 70, 80, 110, 0, 2, 127, 7}, {0, 64, 127, 20}, 0, 1 | TAG(BASS), FX(0, 0, 0, 0), PAT(2), MT_OUT},
    {"CRUSH", {85, 60, 124, 0, 1, 2, 127, 8}, {0, 64, 127, 20}, 0, 1 | TAG(BASS), FX(0, 0, 0, 0), PAT(2), MT_OUT},
};
static const engine_t ENG_MUTANT = {
    .name = "MUTANT",
    .page_title = {"SOUND", "YOY"},
    .edit = {
        {"WAVE", F_PCT, 0, 127, 0, 0},
        {"MORPH", F_PCT, 0, 127, 60, 0},
        {"DRIVE", F_PCT, 0, 127, 70, 0},
        {"COMB", F_PCT, 0, 127, 0, 0},
        {"PATTERN", F_ENUM, 0, 3, 0, N_MTPAT},
        {"SPEED", F_ENUM, 0, 5, 2, N_MTSPD},
        {"AMOUNT", F_PCT, 0, 127, 110, 0},
        {"VOWEL", F_ENUM, 0, 9, 0, N_MTVW},
    },
    .presets = MUTANT_PRESETS,
    .npresets = NELEM(MUTANT_PRESETS),
    .note_on = mutant_note_on,
    .render = mutant_render,
    .knob = {P_E0, P_E2, P_E5, P_E6},
};
