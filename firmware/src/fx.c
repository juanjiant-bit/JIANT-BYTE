/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
 * Portions Copyright (C) 2026 Juan Ignacio Antonucci (Juan Jiant) */
/* Effects: per-track DIST insert, then sends into three
 * shared buses (chorus, tempo delay, reverb). Mono buses, stereo dry mix. */
/* (0.8.4) the delay's line: DLY_LEN samples of int16 (params.c, the one constant of its size; a power of two). It runs
 * at the full rate while TIME fits, at half or a quarter of it for times up to twice / four times as long (dly_lo):
 * the longest at full rate (DLY_LEN - DLY_EDGE) / FS, the longest of all four times that */
#ifndef FM1_OPAQUE
#define FM1_OPAQUE(v) ((void)(v))                    /* (the host: no reach to mind) */
#endif
#define CHO_LEN 2048u
static union {
    int16_t s[DLY_LEN];
    uint64_t d[DLY_LEN / 4u];            /* (cleared through it: a double word a store, dly_line_clear) */
} dly_u __attribute__((section(".pool"), aligned(4)));
#define dly_buf (dly_u.s)
_Static_assert((DLY_LEN & (DLY_LEN - 1u)) == 0u && DLY_LEN >= 16384u, "DLY_LEN: a power of two, whole 32 KB chunks");
static int16_t cho_buf[CHO_LEN] __attribute__((section(".pool"), aligned(4)));
/* A full ring of zero input proves every tap is exactly zero. Keep its
 * write/LFO/glide clocks running, but avoid the three interpolated reads. */
static uint32_t cho_zeros = CHO_LEN;
/* Control work once per block, outside the RAM-resident sample kernel. */
static __attribute__((noinline)) uint32_t cho_admit(int32_t input, uint32_t n)
{
    uint32_t run = input || cho_zeros < CHO_LEN;
    cho_zeros = input ? 0u : cho_zeros + n < CHO_LEN ? cho_zeros + n : CHO_LEN;
    return run;
}
static uint8_t room_used, dly_used; /* conservative zero-state certificates; never discard a tail */
/* (V10.7.17) ROOM's tank: a 4-line feedback delay network in one ring of RV_RING samples (the lines end to end, their
 * lengths summing to it: one write count, each line's read the next one's write), then two allpasses in a ring of
 * RV_APR after it (the same count). rev_u: SPRING's allpass chain (int32: no clamps) */
#define RV_RING 4096u
#define RV_APR 1024u
#define RV_B1 919u                                      /* the lines' bases: lengths 919 997 1061 1119 (pairwise
                                                         * coprime, their sum RV_RING) */
#define RV_B2 1916u
#define RV_B3 2977u
#define RV_AP0 577u                                     /* the allpasses' lengths: 577, 1024 - 577 = 447 */
static int16_t rev_comb[RV_RING + RV_APR] __attribute__((section(".pool"), aligned(4)));
static union {
    int16_t ap[88];                      /* (ROOM's allpasses until V10.7.17, 556 + 441, then 814 B; since in rev_comb's RV_APR.
                                          * v1.3b8: SPRING's 4 x (SP_N + 1) states only, 1452 B of the pool back for EXT) */
    int32_t sp[44];
} rev_u __attribute__((section(".pool"), aligned(4)));
_Static_assert(RV_B1 == 919u && RV_B2 == 919u + 997u && RV_B3 == RV_B2 + 1061u && RV_B3 + 1119u == RV_RING, "ROOM's ring");
#define RPRE_LEN 8192u                   /* (JIANT) the reverb's pre-delay line, at the full rate (16 KB of rev_x's 32): up to
                                         * 186 ms (PRE 100: 91 ms) */
#define SH_LEN 2048u                     /* (JIANT 0.5) SHIMMER's line (4 KB) */
#define CL_LEN 16384u                    /* .. CLOUD's, half rate: ~0.74 s (32 KB) */
/* (0.8.4) the models' own lines in one place (32 KB, was 40): the reverb runs one model at a time (a change fades the
 * old one's block out, then the new one starts from silence: fx_buses), so CLOUD's line, SHIMMER's and the pre-delay
 * (on ROOM and SPRING only) share it; rev_line_dirty says what a change must silence of it */
static union {
    int16_t cl[CL_LEN];                  /* CLOUD (4) */
    int16_t sh[SH_LEN];                  /* SHIMMER (2) */
    int16_t pre[RPRE_LEN];               /* the pre-delay (ROOM 0, SPRING 1) */
    uint64_t d[CL_LEN / 4u];             /* (cleared through it: a double word a store) */
} rev_x __attribute__((section(".pool"), aligned(4)));
#define rpre_buf (rev_x.pre)
#define shim_buf (rev_x.sh)
#define cloud_buf (rev_x.cl)
_Static_assert(sizeof rev_x == CL_LEN * 2u && CL_LEN >= SH_LEN && CL_LEN >= RPRE_LEN, "the reverb models' lines");
static int32_t rpre_out[CTL];                     /* .. the block out of it (the reverb's input) */
static struct {
    uint32_t dly_w, cho_w, cho_ph;
    int32_t dly_lp, dly_hp;              /* the delay's feedback: high cut (COLR), low cut (JIANT: HPF) */
    int32_t db_h, db_l1, db_l2;          /* (snd2) the loop's band (dly_band): its low cut (Q3), its two low-pass poles */
    uint16_t db_t;                       /* .. blocks it is held after THROW let go (0: not); */
    int16_t db_a;                        /* .. its share, 0..256 (0: out of the loop) */
    uint32_t rpre_w, rm_ph;              /* (JIANT) the pre-delay's write count (samples); the reverb modulation's phase */
    int32_t rm_m[4], rf_lp;              /* .. the combs' offsets (Q8 samples); the reverb's input filter (FILT) */
    uint32_t gr_ph, gr_sp[2];            /* .. the GRAIN delay: grain 0's phase (Q16), each grain's spray (samples) */
    int32_t gr_s[2];                     /* .. (0.6.81) each grain's PITCH (its ratio - 1, Q16), taken as it starts */
    uint32_t dl_now, dl_old, dr_now, dr_old;   /* (0.6.81) the delay's read points (left / mid, the right echo) and the
                                         * ones faded from: TIME, WIDE, PITCH turned crossfade, never a jump */
    uint16_t dl_xf, dr_xf;               /* .. the fades left (DXF_LEN .. 0 samples) */
    uint8_t gr_on, gr_old;               /* .. the GRAIN read now, and in the read faded from */
    uint8_t primed;                      /* .. set on the first block (no fade nor glide from 0 then) */
    uint8_t dr_sh, dsw, dsw_to;          /* .. (0.8.4) the line's rate, FS >> dr_sh (0 full, 1 half, 2 a quarter); a change of
                                         * it: 1 the delay fading out, 2 the line being cleared (fx_buses); the rate it goes to */
    uint16_t dsw_n, din_g;               /* .. the fade's samples left / the chunk being cleared; the input's fade-in left */
    uint32_t dw_ph, df_ph;               /* .. (0.6.86) the tape's WOW and FLUTTER phases */
    int32_t dw_m;                        /* .. the read points' offset by them now (Q8 samples) */
    int32_t dt1, dt2, rt1, rt2;          /* .. (0.6.86) the resonant TONE (delay loop) and FILT (reverb input) filters */
    int32_t cd_cur, cw_cur, dm_cur;      /* .. the chorus's DEPTH, its side's width, the delay's MIX as they are (glide) */
    uint16_t rv_w;                       /* (V10.7.17) ROOM's ring's write count (down by one a sample) */
    int32_t comb_lp[4], rvh_prev, rvh_side, rv_f, rv_hp;   /* (V10.7.56: ROOM at half the rate, its last output; FM V10.8.81:
                                                         * SIZE's room glided, Q8, the send's high-pass, Q8) */
    uint16_t rm_t[4];                    /* ROOM: each line's offset's target (the noise) */
    uint8_t rtype;                       /* the reverb model running (G_RTYPE: 0 ROOM, 1 SPRING, 0.5: 2 SHIMMER 3 RESO 4 CLOUD) */
    uint32_t sh_w, sh_ph;                /* (JIANT 0.5) SHIMMER: its line's write count, the grains' phase (Q16, 0.6.12) */
    int32_t rs_lp[4];                    /* .. RESO: the combs' loop low-passes */
    uint32_t rs_per[4];                  /* .. (0.6.5) their periods now (Q8), gliding to the chord's */
    uint8_t rs_root;                     /* .. the note FOLW last heard + 1 (0: none yet) */
    uint16_t rs_w;                       /* .. their write index (each its own line, 1024) */
    uint32_t cl_w, cl_rng;               /* .. CLOUD: its line's write count (half rate), its random numbers */
    int32_t cl_next, cl_lp, cl_half, cl_gl, cl_gr;     /* .. the samples to the next grain, the output's low-pass, the odd sample */
    int32_t cl_dc;                       /* .. (p1, main 0.9.14) its loop's DC (Q8 samples) */
    uint16_t cl_fill;                    /* .. (p1, main 0.9.16) sound written into its line since it was cleared (full-rate
                                         * samples, to 32768) */
    uint16_t sp_w;                       /* SPRING: the loop's write index (SP_MASK) */
    uint8_t sp_ns;                       /* (0.6.70) SPRING's allpass stages last block (SP_N, LOAD ECO SP_N_ECO) */
    int32_t sp_lp, sp_hp, sp_he, sp_size;   /* .. its loop low-pass, low cut (and its remainder), the loop
                                             * length (Q8, glides) */
    uint32_t sp_ph;                      /* .. the output tap's wobble */
} fx;

/* SPRING (G_RTYPE 1): one spring of a spring tank, mono like the other buses, in the ROOM's own buffers (no
 * RAM of its own): the input and the loop's return -> a low cut (~110 Hz: a spring carries little bass) ->
 * SP_N stretched first-order allpasses, (a + z^-4) / (1 + a z^-4) (after Valimaki, Parker and Abel: below
 * fs / 8 = 5.5 kHz the group delay rises with frequency, the chirp; each pass round the loop adds more of
 * it: the "boing", the drips) -> the loop's delay line (rev_comb, SP_LEN) -> back through a one-pole
 * low-pass (DAMP) and the decay gain (SIZE). The output: the spring's far end, half way along the loop
 * (the first sound 15 .. 30 ms after the send: the tank's own pre-delay; a slow wobble of a sample or two
 * on it), plus a second, quieter pickup at three quarters (a shorter spring beside it: denser). SIZE sets
 * the loop's length (30 .. 60 ms) and its decay; DAMP the loop's low-pass. The allpasses' states: 4
 * samples each (int32), in rev_u (sp). Changing the model fades the old one's block out and clears both buffers. */
#define SP_LEN 4096u                     /* the loop's line in rev_comb (4937 samples) */
#define SP_MASK (SP_LEN - 1u)
#define SP_N 10u                         /* allpass stages */
#define SP_N_ECO 4u                      /* (0.6.70) .. on LOAD ECO: the chain was most of its cost (heavier than ROOM) */
#define SP_A 2867                        /* their coefficient, Q12 (0.7: Q12 keeps (x - o) * a in 32 bits up to
                                          * |x - o| < 749000, far past any peak the chain reaches) */
_Static_assert(sizeof rev_comb / 2u >= SP_LEN && sizeof rev_u.sp / 4u == 4u * (SP_N + 1u), "SPRING in ROOM's buffers");

/* DIST: low cut -> drive (1x..8x, exponential) -> asymmetric soft clip
 * (a little bias = even harmonics) -> tone low-pass that closes with drive ->
 * make-up gain (straight into tanh over the full band, it would sound like a
 * broken digital fuzz). State per part (track_t dist_*). */
/* (JIANT) DIST TYPE (P_DTYPE): SOFT the biased tanh as before; HARD a hard clip; FOLD a triangle wavefolder (the drive
 * folds the wave back on itself: more partials as it rises); CRUSH fewer bits and a held sample (the drive takes both
 * down); RECT full-wave rectified (an octave up, fuzz), its DC taken out. Then the two-pole low-pass, TONE (P_DTONE)
 * moving it darker / brighter, and the make-up. DRIVE 0: out of the chain.
 * (0.7.8) AMP, a guitar amp: two triode stages, each a biased tanh (the first leaning one way, the second the other:
 * even and odd harmonics), a coupling high-pass between them (~110 Hz: the bias moves with the level, the amp's sag
 * and bloom), the second stage's gain rising with the drive (clean .. crunch .. lead); then a cabinet: the two-pole
 * low-pass at a speaker's corner (TONE moves it ~3 .. 7 kHz; V10.7.30: ~4.8 kHz in the middle, was ~4) and (V10.7.30,
 * dist_amp) a broad scoop of the box's mids (was a resonance at ~1.8 kHz: the honk). State: dist_dc (the coupling),
 * dist_cab_l / _b (the cabinet). (V10.7.30) FOLD a sine folder, CRUSH's rate jittered and its steps ramped (dist_xblk) */
enum { DT_SOFT, DT_HARD, DT_FOLD, DT_RECT, DT_AMP, DT_CRUSH };   /* (V10.7.33) CRUSH out of TYPE: its own stage, track_crush */
#define AMP_B1 7000                                     /* the stages' biases (Q15 into tanh) */
#define AMP_B2 (-3500)
/* (V10.7.30, the owner: "FOLD is very aggressive, in the bad sense") FOLD: a sine folder, not the triangle's corners: the
 * drive's value folded as a triangle of period 4T (T 16384), each fold's corner rounded by u (3 - u^2) / 2 (sin (pi u / 2)
 * within 2 %: no corner, so far fewer high partials), +-21845 out (the old folder's level). Shared with the picture
 * (ui_tech.c tk_dist_y). Up to 7T in: three folds and a half at the top of the drive */
static __attribute__((noinline)) int32_t dist_fold(int32_t v)
{
    int32_t u = (clamp(v, -114688, 114688) + 16384) & 65535, c;
    u = 16384 - (u < 32768 ? 32768 - u : u - 32768);   /* the triangle, -T .. T */
    c = (((u * u) >> 14) * u) >> 14;
    return ((3 * u - c) * 21845) >> 15;
}
/* (V10.7.30) FOLD's shaper, in the flash (out of the RAM code: dist_shape calls it through a register): the low cut's
 * out through a one-pole low-pass (~6 kHz: less to fold into the highs, dist_dc), x0.44 (no fold: a round saturation)
 * .. x3.9 into dist_fold. dist_hc: the type the state is of (+ 16; another: cleared). (V10.7.33) CRUSH's half is
 * crush_block's now (below track_dist) */
static uint32_t dist_rnd __attribute__((section(".bss.tape")));   /* (the jitter's and NOISE's random numbers: one for all, its
                                                         * order no matter) */
static __attribute__((noinline)) int32_t dist_shape_x(track_t *t, uint32_t type, int32_t x, int32_t g, int32_t d)
{
    (void)d;
    if (t->dist_hc != type + 16u) {
        t->dist_hc = (uint8_t)(type + 16u);
        t->dist_dc = 0;
    }
    t->dist_dc += mulq15(x - t->dist_dc, 19000);
    return dist_fold(((t->dist_dc >> 2) * ((g * 7) >> 4)) >> 10);
}
static __attribute__((noinline)) int32_t dist_shape(track_t *t, uint32_t type, int32_t x, int32_t g, int32_t d)
{
    int32_t v = ((x >> 2) * g) >> 10, a;
    switch (type) {
    case DT_HARD:
        return clamp(v, -22000, 22000);
    case DT_FOLD: {                                      /* (V10.7.30) in the flash */
        int32_t (*f)(track_t *, uint32_t, int32_t, int32_t, int32_t) = dist_shape_x;
        FM1_OPAQUE(f);
        return f(t, type, x, g, d);
    }
    case DT_RECT:
        a = x < 0 ? -x : x;
        t->dist_dc += (a - t->dist_dc) >> 9;             /* (its mean: the DC the rectifier adds) */
        return softclip((((a - t->dist_dc) >> 2) * g) >> 10);
    case DT_AMP:
        a = softclip(clamp(v + (v >> 1), -400000, 400000) + AMP_B1) - softclip(AMP_B1);   /* stage 1: x1.5 the drive */
        t->dist_dc += (a - t->dist_dc) >> 6;             /* the coupling capacitor: ~110 Hz high-pass */
        a -= t->dist_dc;
        return softclip(((a * (24 + d)) >> 4) + AMP_B2) - softclip(AMP_B2);   /* stage 2: x1.5 .. x8 */
    default:
        return softclip(v + 2400) - softclip(2400);
    }
}
/* (0.7.9) DIST AMP's block: track_dist's chain with the cabinet after the low-pass. (V10.7.30, the owner: "AMP resonates
 * too much in the mids") was a resonance at 1.8 kHz (Q 1.6, its band added at 0.6: +4.7 dB from 1.2 to 2.5 kHz, a honk);
 * now the state-variable filter at ~AMP_FC with damping 1.2 (broad), its band taken out at AMP_SC: a gentle scoop of the
 * box's mids (a tone stack's), the corner's low-pass the top as before */
#define AMP_FC 4100                                     /* f 2 sin(pi 650 / 44100), Q15 */
#define AMP_Q 19660                                     /* damping 1.2, Q14 (x 90000 fits 32 bits) */
#define AMP_SC 9000                                     /* the band's share taken out (x the damping: -3 dB at ~650 Hz) */
static __attribute__((noinline)) void dist_amp(track_t *t, int32_t *b, uint32_t n, int32_t g, int32_t d, int32_t k,
                                               int32_t mk, int32_t full, int32_t w0, int32_t dw)
{
    int32_t hp = t->dist_hp, l1 = t->dist_lp1, l2 = t->dist_lp2, cl = t->dist_cab_l, cb = t->dist_cab_b, i;
    for (i = 0; i < (int32_t)n; i++) {
        int32_t x = b[i], y, h;
        hp += (x - hp + 64) >> 7;
        x = clamp(x - hp, -230000, 230000);
        y = dist_shape(t, DT_AMP, x, g, d);
        l1 += mulq15(y - l1, k);
        l2 += mulq15(l1 - l2, k);
        h = l2 - cl - ((cb * AMP_Q) >> 14);
        cb = clamp(cb + mulq15(h, AMP_FC), -90000, 90000);
        cl = clamp(cl + mulq15(cb, AMP_FC), -90000, 90000);
        y = mulq15(l2 - mulq15(cb, AMP_SC), mk);
        b[i] = full ? y : b[i] + ((((y - b[i]) >> 2) * (w0 + dw * (i + 1))) >> 10);
    }
    t->dist_hp = hp; t->dist_lp1 = l1; t->dist_lp2 = l2; t->dist_cab_l = cl; t->dist_cab_b = cb;
}
/* (JIANT 0.6.8, the crackles turning DIST up from 0) DST 1..8 blends the dry part into the drive (it was all drive
 * at 1: the low cut and the clip at once), the blend eased a block at a time and ramped across it; at 0 out of the
 * chain once the blend is down */
static int32_t dist_w[NTRK];                            /* the blend the last block ended at, Q12 */
/* (V10.7.30) DIST page KNOB 3, NOISE (params.c dnz_v, 0..100, a track each; 0: not run). (FM V10.8.36, the owner: "the
 * distortion's NOISE only a hiss; it should modulate tone and gain") was white noise added after the drive over a
 * threshold (a hiss riding the note's loud part, nothing under it); now low-passed white noise (~1.4 kHz, dist_nlp)
 * moves the drive's gain before the shaper and the TONE's corner: sidebands round every partial at any level, nothing
 * added (silence stays silent, the level as it was). The drive's own loop with it, in the flash (dist_noise:
 * track_dist hands it the block); the formula TYPEs in dist_eq. na: the depth, 0 .. 126; the state in dist_nlp,
 * dist_rnd */
static int32_t dist_nlp[NTRK] __attribute__((section(".pool"), aligned(4)));   /* (V10.7.33: the pool, as BALANCE's) */
#define DNZ_STEP(r, nz) do { (r) ^= (r) << 13; (r) ^= (r) >> 17; (r) ^= (r) << 5; \
                             (nz) += mulq15(((int32_t)(r) >> 16) - (nz), 6000); } while (0)
/* (JIANT BYTE, phase 7) DIST's TYPE 6 .. the effect a formula: y = f(I) per sample, I the part's signal (FIX, full scale
 * 1), A DIST (0 .. 1: the amount, its blend in DIST's own), B TONE (0 .. 1), p the song's beats, T seconds; its states
 * (lp hp ph) the part's own. Each part's program compiled when its TYPE changes */
#define DT_EQ0 6u
static const char *const DIST_EQ[] = {
    "I*sin(ph(110+A*880))",                          /* RING: a ring modulator, its pitch the amount */
    "floor(I*(2+(1-A)*30))/(2+(1-A)*30)",            /* STEPS: a few levels */
    "fix(int(I*128)^int(A*127))/128",                /* XOR: the signal's bits xor the amount's */
    "I*(sqr(p*4)/2+.5)",                             /* GATE: on the 1/16 */
    "I*(1-A*(tri(p*2)/2+.5))",                       /* WOB: a tremolo on the 1/8 */
    "sin(I*(1+A*12)/4)",                             /* SFOLD: a sine fold */
    "lp(I,.02+B*.6)",                                /* LPF: TONE the cut */
    "lp(I,(tri(p/2)/2+.5)*B+.01)",                   /* LFO.F: the cut swept every two beats */
    "hp(I,.01+B*.4)",                                /* HPF */
    "I*rnd(floor(p*8))",                             /* RND: a new level each 1/32 */
    "sat(I*(1+A*20))*(1-A/2)",                       /* SAT */
};
#define DIST_NEQ (sizeof DIST_EQ / sizeof DIST_EQ[0])
static fvm_prog_t deq_prg[NTRK];
static fvm_ins_t deq_ins[NTRK][20] __attribute__((section(".pool"), aligned(4)));
static uint16_t deq_id[NTRK], deq_run[NTRK];         /* (c1fault: compiled by the main loop, fvm_serve; the state's) */
static int32_t deq_st[NTRK][2];
static uint32_t deq_beat;                            /* (the block's beat, mac_tick's) */
static __attribute__((noinline)) void dist_eq(track_t *t, int32_t *b, uint32_t n, uint32_t type, int32_t w0, int32_t dw)
{
    uint32_t ti = (uint32_t)(t - trk) % NTRK, i, o, f = type - DT_EQ0;
    lofi_work_t *wk = &lofi_work[MC_CPU() & 1u];
    uint32_t I[CTL], y[CTL];
    fvm_env_t en = {{0}, {0}, deq_st[ti]};
    if (!deq_prg[ti].ins)
        fvm_prog_init(&deq_prg[ti], deq_ins[ti], 20u);
    if ((void)fvm_want(2u * NTRK + ti, &deq_prg[ti], &deq_id[ti], type, DIST_EQ[f % DIST_NEQ], 2u | FVM_AFIX),
        deq_id[ti] != type || !deq_prg[ti].n)
        return;                                      /* (c1fault: until the main loop compiled it, dry) */
    if (deq_run[ti] != deq_id[ti]) {
        deq_run[ti] = deq_id[ti];
        deq_st[ti][0] = deq_st[ti][1] = 0;
    }
    if (n > CTL)
        n = CTL;
    en.u[FU_AF] = (uint32_t)clamp(t->p[P_DIST], 0, 127) * 516u;
    en.u[FU_BF] = (uint32_t)(clamp(t->p[P_DTONE], -64, 63) + 64) * 512u;
    en.u[FU_BEAT] = deq_beat;
    int16_t nzs[CTL];                                /* (FM V10.8.36) NOISE: the gain into the formula and its tone's
                                                      * corner moved (dist_noise's) */
    int32_t na = FELUCCA_XFX ? (dnz_v[ti] * 325) >> 8 : 0;
    for (i = 0; i < n; i++) {
        int32_t x = b[i] < -65536 ? -131072 : b[i] > 65536 ? 131072 : b[i] * 2;
        if (na) {
            uint32_t r = dist_rnd | 1u;
            int32_t nz = dist_nlp[ti];
            DNZ_STEP(r, nz);
            dist_rnd = r; dist_nlp[ti] = nz;
            nzs[i] = (int16_t)nz;
            x = clamp(x + (((x >> 4) * ((nz * na) >> 7)) >> 9), -262144, 262144);
        }
        I[i] = (uint32_t)x;
    }
    for (o = 0; o < n; o += FVM_BLK) {
        en.arr[FA_IN] = I + o;
        fvm_run(&deq_prg[ti], &en, &wk->s, n - o < FVM_BLK ? n - o : FVM_BLK, y + o);
    }
    for (i = 0; i < n; i++) {
        int32_t v = (int32_t)y[i] >> 1;
        v = v > 98304 ? 98304 : v < -98304 ? -98304 : v;
        /* Every formula distortion shares the same audible TONE stage. */
        int32_t tone=clamp(32000-t->p[P_DIST]*95+t->p[P_DTONE]*300+(na?(nzs[i]*na)>>8:0),2500,32767);
        tone >>= 2;                                  /* (rel15, as JIANT FM V10.8.72) Q13: v - lp up to 2 x 98304 times
                                                      * the corner fits 32 bits (Q15 wrapped: a click, UB) */
        t->dist_lp1 += ((v - t->dist_lp1) * tone) >> 13;
        t->dist_lp2 += ((t->dist_lp1 - t->dist_lp2) * tone) >> 13;
        v=t->dist_lp2;
        b[i] = b[i] + ((((v - b[i]) >> 2) * (w0 + dw * (int32_t)(i + 1))) >> 10);   /* (DIST's blend: its amount in) */
    }
}
/* the drive, a block: nz 0 (track_dist's, in the RAM code) as ever; nz 1 (dist_noise's, in the flash) NOISE's in its
 * loop (AMP's cabinet in that loop too: dist_amp has none) */
static inline __attribute__((always_inline)) void track_dist_b(track_t *t, int32_t *b, uint32_t n, const int nz1)
{
    int32_t d = t->p[P_DIST], i, g, k, mk, b0 = softclip(2400), w0, w1, dw, full;
    uint32_t type = (uint32_t)t->p[P_DTYPE], ti = (uint32_t)(t - trk) % NTRK;
    w0 = dist_w[ti];
    w1 = d >= 8 ? 4096 : d * 512;
    if (w1 != w0)                                       /* (half the way a block, then there) */
        w1 = w1 - w0 > 64 || w0 - w1 > 64 ? w0 + (w1 - w0) / 2 : w1;
    dist_w[ti] = w1;
    if (!w0 && !w1)
        return;                                         /* out of the chain */
    if (!w0)                                            /* in: the filters from silence, the low cut from here */
        t->dist_lp1 = t->dist_lp2 = 0, t->dist_hp = 0;
    dw = (w1 - w0) >> CTL_LOG2;
    full = w0 >= 4096 && w1 >= 4096;
    g = 4096 + d * d * 2;                                /* Q12: 1x .. ~9x, gentle at first */
    k = clamp(32000 - d * 95 + t->p[P_DTONE] * 300, 2500, 32767);   /* tone: transparent at low drive .. ~3 kHz, Q15 */
    mk = type == DT_HARD || type == DT_FOLD ? 30000 - d * 60 : 30000 - d * 120;   /* make-up */
    if (type >= DT_EQ0 && type < DT_EQ0 + DIST_NEQ) {   /* (JIANT BYTE) a formula (its NOISE in it) */
        dist_eq(t, b, n, type, w0, dw);
        return;
    }
    if (type > DT_AMP)
        type = DT_SOFT;
    if (type == DT_AMP) {                               /* the cabinet's corner: ~4.8 kHz, TONE ~3 .. 7 kHz; its make-up */
        k = clamp(16500 + t->p[P_DTONE] * 90, 10000, 22000);
        mk = 28800 - d * 84;                            /* (V10.7.30: x1.2, the level the mids' bump gave) */
        if (!w0)
            t->dist_dc = t->dist_cab_l = t->dist_cab_b = 0;
    }
    if (type == DT_AMP && !nz1) {                       /* (0.7.9) AMP: its own loop, the cabinet in it */
        dist_amp(t, b, n, g, d, k, mk, full, w0, dw);
    } else {                                            /* (0.7.9) the state in registers through the block */
        int32_t hp = t->dist_hp, l1 = t->dist_lp1, l2 = t->dist_lp2, g0 = g, k0 = k, nz = 0, na = 0;
        int32_t cl = 0, cb = 0;
        uint32_t r = 0;
        int32_t (*shp)(track_t *, uint32_t, int32_t, int32_t, int32_t) = dist_shape;
        if (nz1) {
            FM1_OPAQUE(shp);                            /* (devcpu: dist_noise in the flash, dist_shape in the RAM code
                                                         * out of a direct call's reach) */
            nz = dist_nlp[ti]; na = (dnz_v[ti] * 325) >> 8; r = dist_rnd | 1u;
            cl = t->dist_cab_l; cb = t->dist_cab_b;
        }
        for (i = 0; i < (int32_t)n; i++) {
            int32_t x = b[i], y;
            hp += (x - hp + 64) >> 7;                   /* ~55 Hz low cut: keep the bass out of the clipper */
            x = clamp(x - hp, -230000, 230000);         /* (x >> 2) * g fits 32 bits; the clip is flat out there */
            if (nz1) {                                  /* (FM V10.8.36) NOISE: the gain and the tone's corner moved */
                DNZ_STEP(r, nz);
                g = g0 + ((((g0 * na) >> 7) * nz) >> 13);
                k = clamp(k0 + ((nz * na) >> 8), 2500, 32767);
            }
            y = type == DT_SOFT && !nz1 ? softclip((((x >> 2) * g) >> 10) + 2400) - b0   /* (dist_noise: SOFT as */
                                        : shp(t, type, x, g, d);   /* dist_shape's default has it, the same) */
            l1 += mulq15(y - l1, k);                    /* two poles: tames the fizz */
            l2 += mulq15(l1 - l2, k);
            if (nz1 && type == DT_AMP) {                /* (dist_amp's cabinet) */
                int32_t h = l2 - cl - ((cb * AMP_Q) >> 14);
                cb = clamp(cb + mulq15(h, AMP_FC), -90000, 90000);
                cl = clamp(cl + mulq15(cb, AMP_FC), -90000, 90000);
                y = mulq15(l2 - mulq15(cb, AMP_SC), mk);
            } else
                y = mulq15(l2, mk);
            b[i] = full ? y : b[i] + ((((y - b[i]) >> 2) * (w0 + dw * (i + 1))) >> 10);   /* (>> 2: fits 32 bits) */
        }
        t->dist_hp = hp;
        t->dist_lp1 = l1;
        t->dist_lp2 = l2;
        if (nz1) {
            t->dist_cab_l = cl; t->dist_cab_b = cb;
            dist_nlp[ti] = nz;
            dist_rnd = r;
        }
    }
}
static __attribute__((noinline)) void dist_noise(track_t *t, int32_t *b, uint32_t n) { track_dist_b(t, b, n, 1); }
static void track_dist(track_t *t, int32_t *b, uint32_t n)
{
    if (FELUCCA_XFX && dnz_v[(uint32_t)(t - trk) % NTRK]) {   /* (V10.7.30) NOISE: (FM V10.8.36) the drive with it, in
                                                         * the flash */
        void (*f)(track_t *, int32_t *, uint32_t) = dist_noise;
        FM1_OPAQUE(f);
        f(t, b, n);
        return;
    }
    track_dist_b(t, b, n, 0);
}

/* (BYTE punchfx, the owner: "some punch-ins are not noticeable with the engines") BITS, the white punch-in, on every
 * engine (formula_perf.c pt_ops; MATH's time gets its own t ^ t >> 5 too): the part's block held a sample in PB_HOLD
 * (5.5 kHz, its images folded down) and cut to steps of a quarter of the block's peak (four a side: three bits under
 * whatever the part plays, a quiet one crushed as hard, never cut to silence), at its own level (no drive: the leveler
 * and the mix stay where they were); let go, the next block as it was. Before CRUSH (crush_block calls it), in the
 * flash: a peak, a shift and a compare a sample, only while held */
#define PB_HOLD 8u                                      /* (a block's 64 in 8 holds: no state from block to block) */
static __attribute__((noinline)) void pfx_bits(int32_t *b, uint32_t n)
{
    int32_t h = 0, pk = 1, sh;
    uint32_t i;
    for (i = 0; i < n; i++)
        pk |= b[i] < 0 ? -b[i] : b[i];                  /* (its top bit: the peak within 2x) */
    sh = 29 - __builtin_clz((uint32_t)pk);              /* (a step: the peak's top bit / 4) */
    sh = sh < 4 ? 4 : sh;
    for (i = 0; i < n; i++) {
        if (!(i % PB_HOLD))
            h = (int32_t)((uint32_t)((b[i] + (1 << (sh - 1))) >> sh) << sh);
        b[i] = h;
    }
}
/* (V10.7.33, the owner: CRUSH out of DIST's TYPE, a track's own) EDIT > VOICES 3, CRUSH (params.c cru_v, 0..127 shown as
 * 0..100 %, a track each; 0: not run, DIST on or off): what DIST TYPE CRUSH was at that DRIVE, its own state (cru_s,
 * the pool): the ~55 Hz low cut, the held samples at a rate jittered around FS 12 / (12 + CRUSH) with a ramp between
 * them and the bits 4 .. 14 off (dist_shape_x's), the two-pole low-pass that closes with it (DIST's TONE moving it, as
 * it did), the make-up, the blend in from 0 over its first 8 steps (DIST's). After DIST. Once a block, in the flash
 * (as CRUSH was: dist_shape_x), one loop; a project's DIST TYPE CRUSH loads as CRUSH at its DRIVE, DIST off
 * (project.c proj_crush_mig) */
typedef struct { int32_t hp, l1, l2, dc, hold, ph, st, w; } cru_t;
static cru_t cru_s[NTRK] __attribute__((section(".pool"), aligned(4)));
static __attribute__((noinline)) void crush_block(track_t *t, int32_t *b, uint32_t n)
{
    uint32_t ti = (uint32_t)(t - trk) % NTRK, i, r = dist_rnd | 1u;
    cru_t *c = &cru_s[ti];
    int32_t d = cru_v[ti], w0 = c->w, w1 = d >= 8 ? 4096 : d * 512, dw, g, k, mk, st0, sh;
    int32_t hp = c->hp, l1 = c->l1, l2 = c->l2, dc = c->dc, hold = c->hold, ph = c->ph, stp = c->st;
    if ((pt_ops >> PT_BITS) & 1u)                       /* (punchfx) BITS held: first, the user's CRUSH on what it
                                                         * leaves */
        pfx_bits(b, n);
    if (w1 != w0)
        w1 = w1 - w0 > 64 || w0 - w1 > 64 ? w0 + (w1 - w0) / 2 : w1;
    c->w = w1;
    if (!w0 && !w1)
        return;
    st0 = (int32_t)(786432u / (uint32_t)(12 + d));
    if (!w0)                                            /* in: from silence */
        hp = l1 = l2 = dc = hold = ph = 0, stp = st0;
    dw = (w1 - w0) >> CTL_LOG2;
    g = 4096 + d * d * 2;
    k = clamp(32000 - d * 95 + t->p[P_DTONE] * 300, 2500, 32767);
    mk = 30000 - d * 60;
    sh = 4 + d / 12;
    for (i = 0; i < n; i++) {
        int32_t x = b[i], y;
        hp += (x - hp + 64) >> 7;
        x = clamp(x - hp, -230000, 230000);
        if ((ph += stp) >= 65536) {                     /* the next sample held */
            ph &= 65535;
            dc = hold;
            hold = (int32_t)((uint32_t)((clamp(x, -131072, 131071) + (1 << (sh - 1))) >> sh) << sh);
            r ^= r << 13; r ^= r >> 17; r ^= r << 5;
            stp = clamp(st0 + (st0 >> 6) * ((int32_t)r >> 26), 1024, 65535);
            r |= 1u;
        }
        y = dc + ((((hold - dc) >> 2) * (ph >> 6)) >> 8);
        y = clamp(((y >> 2) * g) >> 10, -26000, 26000);
        l1 += mulq15(y - l1, k);
        l2 += mulq15(l1 - l2, k);
        y = mulq15(l2, mk);
        b[i] += (((y - b[i]) >> 2) * (w0 + dw * (int32_t)(i + 1u))) >> 10;   /* (full: y within 3 of 2^18) */
    }
    dist_rnd = r;
    c->hp = hp; c->l1 = l1; c->l2 = l2; c->dc = dc; c->hold = hold; c->ph = ph; c->st = stp;
}
static void track_crush(track_t *t, int32_t *b, uint32_t n)
{
    if (cru_v[(uint32_t)(t - trk) % NTRK] || cru_s[(uint32_t)(t - trk) % NTRK].w || ((pt_ops >> PT_BITS) & 1u)) {   /* (punchfx:
                                                         * BITS held, crush_block's pfx_bits) */
        void (*f)(track_t *, int32_t *, uint32_t) = crush_block;
        FM1_OPAQUE(f);
        f(t, b, n);
    }
}

/* (BYTE ott) FX > OTT, a track's two-band upward and downward compressor (params.c ott_v; after CRUSH). The split a
 * one-pole low-pass at X-OVER (low = LP, high = x - LP: the two add up to x exactly); each band's level its peak over
 * the block, followed in log2 (Q8, 256 = 6 dB) at TIME (release; the attack ENV_EXP's index - 50). (v1.1b8, the owner:
 * JIANT FM V10.8.72 / V10.8.73's extreme OTT) once a block the band's gain: pulled up toward OT_TU (-18 dBFS) at 0.97 dB
 * a dB (a -46 dBFS band +27 dB, at most +36 dB, faded out under OT_FLOOR: no hiss brought up), down over OT_TD (-22
 * dBFS) at 20:1 (near a limiter, at most -36 dB); UP/DN taking from one side; DEPTH's weight (ot_w) squared to 70, then
 * a cubic to 100. Then both bands driven together (+9 dB at the full weight) into the soft clip (dsp.c softclip: dense,
 * saturated, never a hard clip, under -0.3 dBFS). This block's bands' peaks are read first (the split run once more,
 * nothing kept: a hit after quiet not boosted by the quiet's gain; a gain going down at once, up ramped across the
 * block). DEPTH 85 .. 100 the extreme zone (ex, a smoothstep from 80; to 80 as FM V10.8.72's, bit for bit): both
 * thresholds up to 9 dB higher (the law's shape kept), the drive up to +18 dB, the half under 0 3 dB less (asymmetric:
 * even harmonics, a growl), the release a quarter of TIME faster. Applied as x + low (g_lo - 1) + high (g_hi - 1).
 * DEPTH 0: the gains ramp back to 1 over a block, then the track skips it (mix_part: not called; its state cleared,
 * the next start from the level it hears). The overload's relief (core.h load_rl): half the weight and the extreme
 * zone tripped, none from RL_WAVE1 on (the sound stays, only the effect eases). In the flash, called through a register
 * (crush's) */
#define OT_FS 4352                                      /* log2 Q8 of a part at full scale (2^17) */
#define OT_TU (OT_FS - 765)                             /* -18 dBFS: under it up */
#define OT_TD (OT_FS - 935)                             /* -22 dBFS: over it down */
#define OT_FLOOR (OT_FS - 2806)                         /* -66 dBFS */
#define OT_GUP 1531                                     /* +36 dB (log2 Q8) */
#define OT_GDN 1531                                     /* -36 dB */
#define OT_DRV 383                                      /* +9 dB: the drive into the soft clip at the full weight */
typedef struct { int32_t lp; int16_t lv[2], g[4]; } ott_t;   /* lv: the bands' levels (0: not yet heard), g their gains, the
                                                         * drive and the drive under 0 (log2 Q8; the same to DEPTH 80) */
static ott_t ott_s[NTRK] __attribute__((section(".bss.tape")));
static int32_t ott_log2(uint32_t p)                     /* log2 Q8 of p >= 1 (within ~0.1 dB) */
{
    uint32_t e = 31u - (uint32_t)__builtin_clz(p | 1u), m = ((p << (31u - e)) >> 23) & 255u;
    return (int32_t)(e * 256u + m + ((m * (256u - m) * 89u) >> 16));
}
static __attribute__((noinline)) int32_t ott_lin(int32_t q)                       /* 2^(q / 256), Q12 (q -2048 .. 1536) */
{
    int32_t f = q & 255, m = 4096 + ((f * (2689 + ((f * 1407) >> 8))) >> 8), i = q >> 8;
    return i >= 0 ? m << i : m >> -i;
}
static int32_t ot_w(int32_t d)                          /* DEPTH 0 .. 100 to its weight 0 .. 10000: squared to 70, then a
                                                         * cubic (1 - (1 - u)^3 over 70 .. 100): 30 900, 60 3600, 70 4900,
                                                         * 80 8489, 90 9812, 100 10000 */
{
    int32_t v = 100 - d;
    return d <= 70 ? d * d : 10000 - ((v * v * v * 12379) >> 16);
}
static __attribute__((noinline)) void ott_block(uint32_t ti, int32_t *b, uint32_t n)   /* (ott_v within its ranges:
                                                         * the knobs', ott_put's) */
{
    uint32_t i, k;
    ott_t *s = &ott_s[ti];
    const int16_t *v = ott_v[ti];
    int32_t dep = v[OT_DEPTH], bal = v[OT_UPDN], tm = v[OT_TIME], uw = 64 + (bal < 0 ? bal : 0), dw = bal > 0 ? 63 - bal : 64;
    int32_t g0[4], dg[4], pk[2] = {1, 1}, lp = s->lp, a = SVF_G[v[OT_XO] & 127], c, ex = dep - 80;
    a = (a << 12) / (4096 + a);                         /* the one-pole's coefficient, g / (1 + g), Q12 */
    ex = ex > 0 ? (ex * ex * (60 - 2 * ex) * 131) >> 10 : 0;   /* the extreme zone, 0 to DEPTH 80, a smoothstep to 1023
                                                         * at 100 (85 160, 90 512, 95 864) */
    dep = load_rl >= RL_WAVE1 ? 0 : ot_w(dep) >> (load_rl != 0);
    ex = dep ? ex >> (load_rl != 0) : 0;
    for (i = 0, c = lp; i < n; i++) {                   /* this block's bands' peaks first (the split as below) */
        int32_t x = clamp(b[i], -262144, 262143), h;
        c += ((x - c) * a) >> 12;
        h = x - c;
        x = c < 0 ? -c : c;
        pk[0] = x > pk[0] ? x : pk[0];
        x = h < 0 ? -h : h;
        pk[1] = x > pk[1] ? x : pk[1];
    }
    pk[0] = ott_log2((uint32_t)pk[0]);                  /* (now the peaks' log2) */
    pk[1] = ott_log2((uint32_t)pk[1]);
    for (k = 0; k < 4u; k++) {                          /* the gains: from where the last block ended to the levels' */
        int32_t L = s->lv[k & 1u], up, dn, g, l = pk[k & 1u];
        l = L > l ? L : l;                              /* (the band's level, or this block's peak over it) */
        up = OT_TU + ((ex * 3) >> 3) - l; dn = l - OT_TD - ((ex * 3) >> 3);   /* (the extreme zone: both 9 dB higher) */
        up = (up * 248) >> 8; dn = (dn * 243) >> 8;
        if (l < OT_FLOOR)
            up -= (OT_FLOOR - l) * 2;
        g = k < 2u ? (((clamp(up, 0, OT_GUP) * uw - clamp(dn, 0, OT_GDN) * dw) >> 6) * dep * 105) >> 20 :
            ((OT_DRV * dep * 105) >> 20) + ((ex * OT_DRV) >> 10) - (k & 1u ? ex >> 3 : 0);   /* (the extreme zone: the drive
                                                         * +18 dB at 100, under 0 3 dB less) */
        g = L > 0 ? g : 0;
        g0[k] = ott_lin(s->g[k]);
        dg[k] = ott_lin(g) - g0[k];
        if (dg[k] < 0 && k < 2u)                        /* (down: at once, the hit in its first sample; up: ramped) */
            g0[k] += dg[k], dg[k] = 0;
        dg[k] >>= CTL_LOG2;
        g0[k] -= 4096 * (k < 2u);
        s->g[k] = (int16_t)g;
    }
    if (dep | g0[0] | g0[1] | (g0[2] - 4096)) {
        for (i = 0; i < n; i++) {
            int32_t x = clamp(b[i], -262144, 262143), h;
            lp += ((x - lp) * a) >> 12;
            h = x - lp;
            g0[0] += dg[0];
            g0[1] += dg[1];
            g0[2] += dg[2];
            g0[3] += dg[3];
            x = clamp(b[i] + ((((lp >> 2) * (g0[0] >> 5)) + ((h >> 2) * (g0[1] >> 5))) >> 5), -262144, 262143);   /* (+36 dB
                                                         * in 32 bits) */
            b[i] = softclip((x * (g0[x < 0 ? 3 : 2] >> 2)) >> 12) << 2;   /* (the drive, x1 .. x2.8, x7.9 at 100, into
                                                         * the soft clip: Q12 >> 2, the part's 2^17 its 2^15) */
        }
    }
    if (!dep && !s->g[0] && !s->g[1] && !s->g[2]) {     /* (relieved, or DEPTH 0, back at unity: out until DEPTH again,
                                                         * from what it hears) */
        s->lp = 0;
        s->lv[0] = s->lv[1] = 0;
        return;
    }
    s->lp = lp;
    for (k = 0; k < 2u; k++) {                          /* the levels, a block's peak each, followed */
        int32_t m = pk[k], L = s->lv[k];
        L = L <= 0 ? m : L + (((m - L) * ENV_EXP[m > L ? (tm > 50 ? tm - 50 : 0) : tm - ((tm * ex) >> 12)]) >> 16);   /* (the
                                                         * extreme zone: back a quarter of TIME faster at 100) */
        s->lv[k] = (int16_t)(L < 1 ? 1 : L);
    }
}
/* (out of the RAM code's room: mix_part calls it only while DEPTH is up or its gains not yet back at 1) */
static inline __attribute__((always_inline)) int ott_on(uint32_t ti) { return ott_v[ti][OT_DEPTH] || (ott_s[ti].g[0] | ott_s[ti].g[1] | ott_s[ti].g[2]); }

/* master: peak limiter in front of the soft clipper. Fast attack (~0.1 ms),
 * ~150 ms release, threshold where tanh is still nearly linear, so chords
 * get quieter instead of crushed. */
#define LIM_T 72000                     /* (tailfix, the tail: in the master's Q17; 18000 at Q15) */
static int32_t lim_env = LIM_T;
/* (JIANT) CLIP (G_CLIP 0..100): the mix driven x1 .. x4 into the soft clip ahead of the limiter, its level kept near
 * -4 dBFS (as DRUM's DRV); 0: out of the chain. Set each block (master_begin) */
static int32_t clip_g, clip_mk;
/* the mix (dry + wet, before the MASTER knob: the same saturation at any volume) through CLIP, in place; wet
 * cleared (it is in the mix now). Its own loop, only while CLIP is on: the ISR's master loop stays as it was */
static int32_t mix_l[CTL], mix_r[CTL], wet[CTL];
/* (tailfix, as JIANT FM V10.8.87) what the DAC gets past out's Q15: the master's Q17 minus out's, x 32 (the 24-bit
 * words: audio.c adds it to out << 7), in mix_l / mix_r once the master has read them (master_run; the next block's
 * start zeroes them). 0 with USB LEVEL FIXED (MASTER after the master: usb_fixed_dac on out's Q15, as before) */
#define dac_l mix_l
#define dac_r mix_r
/* (JIANT 0.6.75) the buses run a block behind, on the second core when there is one (mix_block): what they give, kept
 * apart until the next block's mix takes it: their sides (the chorus's, the delay's, the reverbs' WIDE: left and right
 * as they were added to mix_l / mix_r), their return; the sends they work on (the block before's); their scratch */
static int32_t fx_sl[CTL], fx_wet[CTL], fxq_c[CTL], fxq_d[CTL], fxq_r[CTL], fx_tmp[CTL];
static __attribute__((noinline)) void clip_block(uint32_t n)
{
    uint32_t i;
    for (i = 0; i < n; i++) {                           /* (>> 4: the sums may be far above Q15; << 2 back; 0.6.14:
                                                         * rounded, not floored: -1 .. -15 of a tail's residue came
                                                         * out -1, x4 drive, a -96 offset with a hiss on the side
                                                         * that held it, while +1 .. +15 were 0) */
        int32_t l = (mix_l[i] + wet[i] + 8) >> 4, r = (mix_r[i] + wet[i] + 8) >> 4;
        mix_l[i] = ((softclip(l * clip_g >> 10) * clip_mk + 16384) >> 15) << 2;
        mix_r[i] = ((softclip(r * clip_g >> 10) * clip_mk + 16384) >> 15) << 2;
        wet[i] = 0;
    }
}
/* (0.9.9-snd8) the master's TAPE (FX > TAPE: tape_v, params.c, 0..100; both 0: out of the chain, not run), ahead of CLIP:
 * WOW reads the mix from a short line at a delay swinging 0 .. 2 x (a wow ~0.55 Hz and a drift, up to ~40 samples: a few
 * cents; a flutter ~7 Hz, ~3 samples), 0 at WOW 0 (no jump when it comes in), with a faint hiss; TAPE drives it x1 .. x4
 * into the soft clip with a bias (even harmonics; made up at a mix's usual level, as CLIP), loses the highs (a one-pole
 * down to ~7 kHz) and lifts the low end (a band about 60..100 Hz, up to ~+3 dB). Both knobs smoothed block to block */
#define TP_LEN 256u                                     /* (V10.27: int16, as many bytes as 128 int32) */
static struct {
    int16_t buf[2][TP_LEN];
    uint32_t w, ph_w, ph_d, ph_f;
    int32_t d, wa, lp[2], b1[2], b2[2], noise, wob, wv1, wtgt, wcnt, wrnd;   /* (V10.27) the wobble: where it drifts to, for how long */
    int32_t drv, wow;                                   /* the knobs smoothed (Q8: 0 .. 100 << 8) */
} tp __attribute__((section(".pool"), aligned(4)));
static __attribute__((noinline)) void tape_block(uint32_t n)
{
    uint32_t i, c;
    int32_t dv, wv, g, bias, mk, hf, bump, d0, d1, wa;
    dv = (clamp(tape_v[0], 0, 100) << 8) - tp.drv;
    wv = (clamp(tape_v[1], 0, 100) << 8) - tp.wow;
    tp.drv += dv > -8 && dv < 8 ? dv : dv >> 2;
    tp.wow += wv > -8 && wv < 8 ? wv : wv >> 2;
    dv = tp.drv >> 8;
    wv = tp.wow >> 8;
    g = 4096 + dv * 36864 / 100;                        /* the drive, Q12 (p9b: x10 at 100, was x4) */
    bias = dv * 1600 / 100;                             /* (Q15: the curve's offset, its DC taken back) */
    mk = (int32_t)((6000u << 15) / (uint32_t)(softclip(((6000 * g) >> 12) + bias) - softclip(bias)));
    hf = 32767 - dv * 190;                              /* the highs: a one-pole's coefficient, Q15 (p9b: darker) */
    bump = dv * 300 / 100;                              /* the head bump's gain, Q8 (p9b: more) */
    d0 = tp.d;                                          /* the delay at the block's start and end (Q8 samples) */
    tp.ph_w += 52u * n << 10;                           /* (0.55 Hz, 0.13 Hz, 7 Hz: 2^32 / 44100 a sample = 97391) */
    tp.ph_d += 13u * n << 10;
    tp.ph_f += 682u * n << 10;
    wa = wv * 64 * 256 / 100;                           /* (p9b: x1.6 the wow; with the flutter ~105 samples of TP_LEN) */
    if (!tp.wrnd) tp.wrnd = 0x2545F491;                  /* (V10.27: its own; the hiss's stays as it always played) */
    if (--tp.wcnt <= 0) {                               /* (V10.27, a tester: "WOW barely heard, make it wobble like a
                                                         * vinyl") a warped record: the delay drifts to a new place at
                                                         * random every 0.1 .. 0.5 s, smoothed (~0.2 s), up to ~130
                                                         * samples at 100: ~+-40 cents, never twice the same */
        tp.wtgt = (int32_t)((noise32(&tp.wrnd) >> 17) * (uint32_t)wv / 80u);   /* (Q8 samples: 0 .. 40960, 160 samples) */
        tp.wcnt = 70 + (int32_t)(noise32(&tp.wrnd) >> 23);
    }
    tp.wv1 += (tp.wtgt - tp.wv1) >> 5;                  /* (two one-poles: a smooth swell, no corner) */
    tp.wob += (tp.wv1 - tp.wob) >> 5;
    d1 = ((wa * (32768 - sine_i(tp.ph_w + 0x40000000u))) >> 17) + ((wa * (32768 - sine_i(tp.ph_d))) >> 18) + tp.wob +
         (((wv * 2304 / 100) * (32768 - sine_i(tp.ph_f))) >> 16);   /* (p9b: thrice the flutter; V10.27: the swing halved) */
    tp.d = d1;
    for (i = 0; i < n; i++) {
        int32_t x[2], d = d0 + (d1 - d0) * (int32_t)i / (int32_t)n, di = d >> 8, fr = d & 255;
        x[0] = (mix_l[i] + wet[i] + 2) >> 2;
        x[1] = (mix_r[i] + wet[i] + 2) >> 2;
        wet[i] = 0;
        tp.w = (tp.w + 1u) & (TP_LEN - 1u);
        for (c = 0; c < 2u; c++) {
            int32_t y = x[c], a, b;
            tp.buf[c][tp.w] = (int16_t)clamp(y >> 2, -32768, 32767);
            if (wv) {
                a = tp.buf[c][(tp.w - (uint32_t)di) & (TP_LEN - 1u)] * 4;
                b = tp.buf[c][(tp.w - (uint32_t)di - 1u) & (TP_LEN - 1u)] * 4;
                y = a + (((b - a) * fr) >> 8) + (int32_t)((noise32(&tp.noise) >> 28) - 8u) * wv / 50;
            }
            if (dv) {
                y = clamp(y, -131071, 131071);
                y = (((softclip(((y * (g >> 2)) >> 10) + bias) - softclip(bias)) >> 1) * mk) >> 14;
                tp.lp[c] += (((y - tp.lp[c]) >> 1) * hf) >> 14;
                y = tp.lp[c];
                tp.b1[c] += (y - tp.b1[c]) >> 6;            /* (~110 Hz and ~27 Hz: their difference the bump) */
                tp.b2[c] += (y - tp.b2[c]) >> 8;
                y += ((tp.b1[c] - tp.b2[c]) * bump) >> 8;
            }
            x[c] = y;
        }
        mix_l[i] = x[0] * 4;
        mix_r[i] = x[1] * 4;
    }
}
/* (p9) the master's EQ (FX > EQ, params.c eq_v): three one-pole low-passes (~200 Hz, ~1 kHz, ~4 kHz) split the mix into
 * four bands that sum back to it exactly; each band's gain - 1 added (eq_gain: -12 .. +12 dB, Q12), the gains moved to
 * their knobs a block at a time. ~10 multiplies a sample and channel; every knob at 0 (and settled): not run */
static struct { int32_t lp[2][3], g[4]; } eqs __attribute__((section(".bss.tape")));
static __attribute__((noinline)) int32_t eq_gain(int32_t db)   /* 10^(db / 20) - 1, Q12 */
{
    static const int16_t UP[13] __attribute__((section(".rodata.tape"))) =
        {0, 500, 1061, 1690, 2396, 3188, 4077, 5074, 6193, 7448, 8857, 10437, 12210};
    static const int16_t DN[13] __attribute__((section(".rodata.tape"))) =
        {0, -445, -845, -1202, -1520, -1803, -2055, -2280, -2481, -2660, -2819, -2961, -3088};
    db = clamp(db, -12, 12);
    return db >= 0 ? UP[db] : DN[-db];
}
static __attribute__((noinline)) void eq_block(uint32_t n)
{
    static const int16_t A[3] __attribute__((section(".rodata.tape"))) = {922, 4349, 14220};   /* (Q15: 1 - e^(-2 pi f / FS)) */
    int32_t g0[4], dg[4];
    uint32_t i, c, k;
    for (k = 0; k < 4u; k++) {
        g0[k] = eqs.g[k];
        dg[k] = (eq_gain(eq_v[k]) - g0[k]) / (int32_t)n;
        eqs.g[k] = g0[k] + dg[k] * (int32_t)n;
    }
    for (i = 0; i < n; i++) {
        int32_t x[2];
        x[0] = mix_l[i] + wet[i];
        x[1] = mix_r[i] + wet[i];
        wet[i] = 0;
        for (c = 0; c < 2u; c++) {
            int32_t *lp = eqs.lp[c], b0, b1, b2, b3, y = x[c];
            for (k = 0; k < 3u; k++)
                lp[k] += ((y - lp[k]) >> 3) * A[k] >> 12;
            b0 = lp[0]; b1 = lp[1] - lp[0]; b2 = lp[2] - lp[1]; b3 = y - lp[2];
            y += ((b0 >> 4) * (g0[0] + dg[0] * (int32_t)i) >> 8) + ((b1 >> 4) * (g0[1] + dg[1] * (int32_t)i) >> 8) +
                 ((b2 >> 4) * (g0[2] + dg[2] * (int32_t)i) >> 8) + ((b3 >> 4) * (g0[3] + dg[3] * (int32_t)i) >> 8);
            x[c] = y;
        }
        mix_l[i] = x[0];
        mix_r[i] = x[1];
    }
}
/* (V10.7.30, the owner: "everything gets muddy when I add tracks and it becomes a ball of mids") BALANCE (FX > BALANCE,
 * params.c bal_v, 0 off .. 100, BAL_DEF): a slow dynamic EQ just before the EQ (so the EQ stays as you set it, on top),
 * on its four bands: each side split as eq_block splits it (three one-poles: ~200 Hz, ~1 kHz, ~4 kHz; the mid alone,
 * its correction added to both, would put a sound panned hard on the other side too). The bands' level (the mean of
 * |left + right band| over every eighth sample, before any gain) followed slowly (~0.75 s: the
 * song's balance, not a hit's), in log2 (Q8), against a balanced mix's curve (BAL_T: a commercial mix's -4.5 dB /
 * octave through this split, the lows 3 dB richer and the top 1.5 dB darker, as electronic music sits); each band's
 * distance from it less their mean (only the balance between the bands, not the loudness: that is the leveler's)
 * brought back by a share, AMOUNT / 50 x BAL_R: the LO MIDS only down, twice their excess (their band to -12 dB: ~-6
 * dB at 400 Hz, where the bands' overlap leaves it: the mud), the lows a quarter (+-1.5 dB: a cut there would fill the
 * dip back), the HI MIDS half (+-2 dB), the highs half (+-3 dB); within 0.5 dB of the curve nothing. The control every
 * fourth block, the corrections gliding (~0.75 s on top of the follower: well under 1 dB of ripple at the
 * beat, no pumping), the gains held through a block, a step of at most 64 (~0.13 dB) a block. The followers held under
 * BAL_GATE (a tail, silence: the balance kept for the next sound). AMOUNT 0: the gains back to 0, then not run (the
 * mix bit for bit as without it) */
#define BAL_GATE 200                                    /* (the four bands' means summed: ~-45 dBFS) */
static struct { int32_t lp[6], g[4], e[4], c[4], s[4], tg[4]; uint8_t blk; } bal __attribute__((section(".pool"), aligned(4)));   /* (V10.7.33: the
                                                         * pool, zeroed at boot: RAM's .data + .bss as before BALANCE came in) */
static const int16_t BAL_T[4] __attribute__((section(".rodata.tape"))) = {361, 81, -92, -286};   /* the curve, log2 Q8 */
static const int16_t BAL_R[4] __attribute__((section(".rodata.tape"))) = {64, 512, 128, 128};   /* the share, Q8 */
static const int16_t BAL_LO[4] __attribute__((section(".rodata.tape"))) = {-64, -510, -85, -128};   /* its bounds */
static const int16_t BAL_HI[4] __attribute__((section(".rodata.tape"))) = {64, 0, 85, 128};
static __attribute__((noinline)) void bal_block(uint32_t n)
{
    static const int16_t A[3] __attribute__((section(".rodata.tape"))) = {922, 4349, 14220};   /* (eq_block's) */
    int32_t l0 = bal.lp[0], l1 = bal.lp[1], l2 = bal.lp[2], r0 = bal.lp[3], r1 = bal.lp[4], r2 = bal.lp[5];
    int32_t s0 = 0, s1 = 0, s2 = 0, s3 = 0, h0, h1, h2, h3, k, a0 = A[0], a1 = A[1], a2 = A[2];
    uint32_t i;
    for (k = 0; k < 6 && (uint32_t)(bal.lp[k] + 39) < 79u; k++) {}   /* the split's tails out (a state under 40: the
                                                         * ~200 Hz one-pole's floor stops a negative one there; what it
                                                         * added, ~-60 dBFS at most, goes) and a silent block: silent
                                                         * out, not run, the gains held */
    for (i = 0; k == 6 && i < n && !(mix_l[i] | mix_r[i] | wet[i]); i++) {}
    if (k == 6 && i == n) {
        memset(bal.lp, 0, sizeof bal.lp);
        return;
    }
    if (!(++bal.blk & 3u)) {                            /* the control, every fourth block: the four blocks' sums (bal.s)
                                                         * -> the band gains to reach (bal.tg: 2^correction - 1, Q12) */
        int32_t lg[4], an = 0, m = (bal.s[0] + bal.s[1] + bal.s[2] + bal.s[3]) >> CTL_LOG2;
        for (k = 0; k < 4; k++) {
            int32_t e = bal.e[k], b;
            if (m > BAL_GATE)
                bal.e[k] = e += ((bal.s[k] >> CTL_LOG2) * 8 - e) >> 7;
            e = e > 16 ? e : 16;
            b = 31 - __builtin_clz((uint32_t)e);
            lg[k] = (b << 8) + (int32_t)(((uint32_t)e << (31 - b)) >> 23 & 255u) - BAL_T[k];
            an += lg[k];
            bal.s[k] = 0;
        }
        an >>= 2;
        for (k = 0; k < 4; k++) {
            int32_t dv = lg[k] - an, c, f, x;
            dv = dv > 21 ? dv - 21 : dv < -21 ? dv + 21 : 0;   /* (0.5 dB: as good as on the curve) */
            c = clamp(-dv * BAL_R[k] * bal_v / 12800, BAL_LO[k], BAL_HI[k]) << 8;
            bal.c[k] += (c - bal.c[k]) >> 7;
            if (bal.c[k] - c < 512 && c - bal.c[k] < 512)   /* (there: exactly; AMOUNT 0 settles at 0) */
                bal.c[k] = c;
            c = bal.c[k] >> 8;                              /* (log2 Q8) */
            f = c & 255;
            x = 4096 + ((f * (2689 + ((1407 * f) >> 8))) >> 8);   /* 2^(f / 256), Q12 */
            bal.tg[k] = (c >= 0 ? x << (c >> 8) : x >> -(c >> 8)) - 4096;
        }
    }
    for (k = 0; k < 4; k++)
        bal.g[k] += clamp(bal.tg[k] - bal.g[k], -64, 64);
    h0 = bal.g[0] - bal.g[1]; h1 = bal.g[1] - bal.g[2]; h2 = bal.g[2] - bal.g[3]; h3 = bal.g[3];
    for (i = 0; i < n; i++) {                           /* (the bands' sum as x g3 + l0 (g0 - g1) + l1 (g1 - g2) + l2 (g2 - g3)) */
        int32_t xl = mix_l[i] + wet[i], xr = mix_r[i] + wet[i];
        l0 += ((xl - l0) >> 3) * a0 >> 12; l1 += ((xl - l1) >> 3) * a1 >> 12; l2 += ((xl - l2) >> 3) * a2 >> 12;
        r0 += ((xr - r0) >> 3) * a0 >> 12; r1 += ((xr - r1) >> 3) * a1 >> 12; r2 += ((xr - r2) >> 3) * a2 >> 12;
        if (!(i & 7u)) {                                /* (both sides' bands summed: the mid's, twice) */
            int32_t b0 = l0 + r0, b1 = l1 + r1 - b0, b2 = l2 + r2 - l1 - r1, b3 = xl + xr - l2 - r2;
            s0 += b0 < 0 ? -b0 : b0; s1 += b1 < 0 ? -b1 : b1; s2 += b2 < 0 ? -b2 : b2; s3 += b3 < 0 ? -b3 : b3;
        }
        mix_l[i] = xl + ((xl >> 4) * h3 >> 8) + ((l0 >> 4) * h0 >> 8) + ((l1 >> 4) * h1 >> 8) + ((l2 >> 4) * h2 >> 8);
        mix_r[i] = xr + ((xr >> 4) * h3 >> 8) + ((r0 >> 4) * h0 >> 8) + ((r1 >> 4) * h1 >> 8) + ((r2 >> 4) * h2 >> 8);
        wet[i] = 0;
    }
    bal.lp[0] = l0; bal.lp[1] = l1; bal.lp[2] = l2; bal.lp[3] = r0; bal.lp[4] = r1; bal.lp[5] = r2;
    bal.s[0] += s0 << 1; bal.s[1] += s1 << 1; bal.s[2] += s2 << 1; bal.s[3] += s3 << 1;   /* (x 2: as 32 a block) */
}
/* (0.9.1) the master DJ FILTER (G_DJF, GLO > MIXER KNOB 4): one bipolar knob on the whole mix, just before CLIP and the
 * leveler. 0: out of the chain, not run at all (the mix bit for bit as without it). Below 0 a low-pass sweeping down
 * (darker), above 0 a high-pass sweeping up (thinner): a trapezoidal SVF (A. Simper's, as dsp.c tsvf) in 64-bit products,
 * its coefficients Q28 and the mix 16 x finer in its states (tsvf's Q13 left a -31 dB floor of highs through the low-pass
 * at its far end: its integrators' steps too coarse), stereo, the cutoff on CUTOFF_HZ's log scale (LP ~15 kHz at -1 ..
 * ~70 Hz at -64; HP ~32 Hz at +1 .. ~6 kHz at +63), a mild resonance (Q 0.72 near the middle, 1.1 at the ends). The
 * cutoff glides (~6 ms) and the coefficients ramp sample by sample (no zipper); out of the chain and back, and from one
 * side to the other, a ~5.8 ms crossfade with the dry mix (no click crossing the middle) */
#define DJF_LO 17                                       /* the low-pass's far end (CUTOFF_HZ index: ~70 Hz) */
#define DJF_HI 107                                      /* the high-pass's (~6 kHz) */
#define DJF_KMAX 5689                                   /* damping (Q12) near the middle: Q 0.72 */
#define DJF_KMIN 3724                                   /* .. at the ends: Q 1.1 */
#define DJF_XB (256 / CTL)                              /* blocks of a crossfade (256 samples) */
#define DJF_SL 4                                        /* the mix << 4 in the states */
#define DJF_MAX (1 << 28)                               /* (the states' bound: far past any mix, never an overflow) */
/* v (-64..63, not 0) -> its cutoff (CUTOFF_HZ index, Q8) */
static int32_t djf_cut(int32_t v)
{
    return v < 0 ? (127 << 8) - ((127 - DJF_LO) << 8) * -v / 64 : ((DJF_HI << 8) * v) / 63;
}
/* the damping at cutoff c (Q8) of side hp: more resonant toward the far end */
static int32_t djf_k(int32_t c, int hp)
{
    int32_t e = hp ? c * 256 / (DJF_HI << 8) : ((127 << 8) - c) * 256 / ((127 - DJF_LO) << 8);
    return DJF_KMAX - (DJF_KMAX - DJF_KMIN) * clamp(e, 0, 256) / 256;
}
/* the coefficients at cutoff c (Q8 of CUTOFF_HZ's index) and damping k (Q12): a[0..2] Q28 */
static void djf_coef(int32_t *a, int32_t c, int32_t k)
{
    int32_t i = c >> 8;
    int64_t g = (int64_t)SVF_G[i] << 16, den;           /* tan(pi fc / FS), Q28, between the table's points */
    if (i < 127)
        g += (((int64_t)(SVF_G[i + 1] - SVF_G[i]) << 16) * (c & 255)) >> 8;
    den = (1 << 28) + ((g * (g + ((int64_t)k << 16))) >> 28);   /* (< 2^32 up to 16 kHz: 8.8 x 2^28) */
    a[0] = (int32_t)(((uint64_t)1 << 56) / (uint32_t)den);
    a[1] = (int32_t)((a[0] * g) >> 28);
    a[2] = (int32_t)((a[1] * g) >> 28);
}
static struct {
    int32_t ic[4];                                      /* the states: L ic1 ic2, R ic1 ic2 (the mix << DJF_SL) */
    int32_t a[3], k;                                    /* the coefficients playing (Q28), the damping (Q12) */
    int32_t cut, w;                                     /* the cutoff gliding (Q8), the filter's share (Q12, 0: dry) */
    int8_t mode;                                        /* -1 LP, 1 HP in the chain; 0 out */
} djf __attribute__((section(".bss.djf")));             /* (its own section: the merged statics the ISR reads keep their
                                                         * places, and its code with them) */
static __attribute__((noinline)) void djf_block(uint32_t n)
{
    int32_t v = song.g[G_DJF], dm = v < 0 ? -1 : v > 0 ? 1 : 0, w0, w1, dw, k, c[3], d[3];
    uint32_t i;
    if (!djf.mode) {                                    /* in: at its cutoff, the states as the mix (no step) */
        djf.mode = (int8_t)dm;
        djf.cut = djf_cut(v);
        djf.k = djf_k(djf.cut, dm > 0);
        djf_coef(djf.a, djf.cut, djf.k);
        djf.ic[0] = djf.ic[2] = 0;
        djf.ic[1] = clamp(mix_l[0] + wet[0], -DJF_MAX >> DJF_SL, DJF_MAX >> DJF_SL) << DJF_SL;
        djf.ic[3] = clamp(mix_r[0] + wet[0], -DJF_MAX >> DJF_SL, DJF_MAX >> DJF_SL) << DJF_SL;
        djf.w = 0;
    }
    w0 = djf.w;
    if (dm == djf.mode) {                               /* its side: the filter in, the cutoff toward the knob's */
        int32_t e = djf_cut(v) - djf.cut;
        djf.cut += e / (256 / (int32_t)CTL) ? e / (256 / (int32_t)CTL) : e;   /* (an eighth a block of 32: ~6 ms) */
        w1 = w0 + 4096 / DJF_XB > 4096 ? 4096 : w0 + 4096 / DJF_XB;
    } else {                                            /* the middle, or the other side: out first (then in, there) */
        w1 = w0 - 4096 / DJF_XB < 0 ? 0 : w0 - 4096 / DJF_XB;
    }
    k = djf_k(djf.cut, djf.mode > 0);
    djf_coef(c, djf.cut, k);
    for (i = 0; i < 3u; i++)                            /* (ramped across the block: a step a sample) */
        d[i] = (c[i] - djf.a[i]) / (int32_t)n;
    dw = (w1 - w0) / (int32_t)n;
    {   /* (cpu5) at rest: nothing in, its states 0, its coefficients and share where they were: 0 in, 0 out, the
         * states stay 0 (the loop below would compute exactly that): not run */
        int32_t z = djf.ic[0] | djf.ic[1] | djf.ic[2] | djf.ic[3] | (w1 - w0) | (k - djf.k) | (c[0] - djf.a[0]) |
                    (c[1] - djf.a[1]) | (c[2] - djf.a[2]);
        for (i = 0; i < n && !z; i++)
            z |= mix_l[i] | mix_r[i] | wet[i];
        if (!z) {
            djf.w = w1;
            if (!w1 && dm != djf.mode)
                djf.mode = 0;
            return;
        }
    }
    {
        int32_t a1 = djf.a[0], a2 = djf.a[1], a3 = djf.a[2], w = w0, l1 = djf.ic[0], l2 = djf.ic[1], r1 = djf.ic[2];
        int32_t r2 = djf.ic[3], kq = djf.k << 8, dk = ((k - djf.k) << 8) / (int32_t)n, hp = djf.mode > 0;
        for (i = 0; i < n; i++) {
            int32_t xl = mix_l[i] + wet[i], xr = mix_r[i] + wet[i], v1, v2, v3, yl, yr;
            int32_t sl = clamp(xl, -DJF_MAX >> DJF_SL, DJF_MAX >> DJF_SL) << DJF_SL;
            int32_t sr = clamp(xr, -DJF_MAX >> DJF_SL, DJF_MAX >> DJF_SL) << DJF_SL;
            a1 += d[0]; a2 += d[1]; a3 += d[2]; w += dw; kq += dk;
            v3 = sl - l2;
            v1 = (int32_t)(mac2_64(a1, l1, a2, v3) >> 28);
            v2 = l2 + (int32_t)(mac2_64(a2, l1, a3, v3) >> 28);
            l1 = clamp(2 * v1 - l1, -DJF_MAX, DJF_MAX);
            l2 = clamp(2 * v2 - l2, -DJF_MAX, DJF_MAX);
            yl = hp ? sl - v2 - (int32_t)(mul64(kq, v1) >> 20) : v2;
            v3 = sr - r2;
            v1 = (int32_t)(mac2_64(a1, r1, a2, v3) >> 28);
            v2 = r2 + (int32_t)(mac2_64(a2, r1, a3, v3) >> 28);
            r1 = clamp(2 * v1 - r1, -DJF_MAX, DJF_MAX);
            r2 = clamp(2 * v2 - r2, -DJF_MAX, DJF_MAX);
            yr = hp ? sr - v2 - (int32_t)(mul64(kq, v1) >> 20) : v2;
            /* the dry mix exact, plus the filter's difference by its share */
            mix_l[i] = xl + (int32_t)(mul64(clamp(yl, -DJF_MAX, DJF_MAX) - sl, w) >> (12 + DJF_SL));
            mix_r[i] = xr + (int32_t)(mul64(clamp(yr, -DJF_MAX, DJF_MAX) - sr, w) >> (12 + DJF_SL));
            wet[i] = 0;
        }
        djf.ic[0] = l1; djf.ic[1] = l2; djf.ic[2] = r1; djf.ic[3] = r2;
    }
    for (i = 0; i < 3u; i++)
        djf.a[i] = c[i];
    djf.k = k;
    djf.w = w1;
    if (!w1 && dm != djf.mode)
        djf.mode = 0;                                   /* out (the next block: in on the other side, or not at all) */
}
static __attribute__((noinline)) void master_begin(void)
{
    int32_t a = clip_eff;
    clip_g = a > 0 ? 4096 + a * 12288 / 100 : 0;
    if (clip_g)                                         /* (JIANT 0.5) made up at a mix's usual level (-15 dBFS), not near
                                                         * full scale: CLIP adds saturation, not loudness (the leveler) */
        clip_mk = (int32_t)((6000u << 15) / (uint32_t)softclip((6000 * clip_g) >> 12));
}
/* (JIANT 0.5) the LEVELER, always on: the mix (dry + wet, before the MASTER knob) followed block by block (its peak,
 * ~45 ms up, ~1.5 s down: no pumping) and brought toward LEV_T at 2:1 (the gain the square root of LEV_T / level, -9 .. +6 dB),
 * ramped across the block; the gain itself smoothed (~190 ms); below LEV_GATE (-40 dB) it eases back to unity, so a tail or silence is not
 * pumped up. The peak
 * limiter and the soft clip (master_out) after it catch what is left: quiet patches and CLIP's drive sit at one
 * loudness */
#define LEV_T 12000                                     /* (the mix's scale: Q15 at MASTER full) ~ -9 dBFS peaks: the
                                                         * limiter's headroom (0.5.1: was 16000, it limited 95 % of the time) */
#define LEV_GATE 400                                    /* -38 dB */
static int32_t lev_env, lev_g = 32768, lev_cur = 32768, lev_dg;   /* the gain now and its step a sample (master_out) */
static __attribute__((noinline)) void lev_block(uint32_t n)
{
    uint32_t i, j;
    int32_t g0 = lev_g;
    for (j = 0; j < n; j += 32u) {                      /* (ctl64) every 32 samples, as with blocks of 32: the peak of
                                                         * them, the follower, the gain (a bass note's cycle read over 64
                                                         * samples peaks higher: the leveler lifted it less); the gain
                                                         * then ramps across the whole block (master_out) */
        int32_t pk = 0, g1;
        for (i = j; i < j + 32u && i < n; i++) {
            int32_t l = mix_l[i] + wet[i], r = mix_r[i] + wet[i];
            l = l < 0 ? -l : l;
            r = r < 0 ? -r : r;
            if (l > pk) pk = l;
            if (r > pk) pk = r;
        }
        lev_env += pk > lev_env ? (pk - lev_env) >> 6 : -((lev_env - pk) >> 11);   /* (0.5.1: ~45 ms up, ~1.5 s down: it
                                                         * rides the song's loudness, not each hit; was ~1 / ~46 ms) */
        g1 = 32768;                                     /* (below the gate: back to unity, slowly) */
        if (lev_env > LEV_GATE && pk > LEV_GATE) {     /* (0.5.1: the block itself above the gate too: a tail
                                                         * dying under it is not lifted while the slow follower falls) */
            uint32_t q = ((uint32_t)LEV_T << 12) / (uint32_t)lev_env, rt = 0, b = 1u << 30;   /* LEV_T / level, Q12 */
            q <<= 8;                                    /* (Q20: its square root Q10) */
            while (b > q) b >>= 2;
            while (b) {
                if (q >= rt + b) { q -= rt + b; rt = (rt >> 1) + b; }
                else rt >>= 1;
                b >>= 2;
            }
            g1 = clamp((int32_t)rt << 5, 11500, 65536); /* Q15: x0.35 .. x2 */
        }
        lev_g += (g1 - lev_g) >> (lev_env > LEV_GATE && pk > LEV_GATE ? 8 : 5);   /* (smoothed: ~190 ms; gated, under
                                                         * -38 dB: ~25 ms back to unity, no gain left on a tail's offset) */
    }
    lev_cur = g0;                                       /* (master_out ramps it across the block, after the DC block) */
    lev_dg = (lev_g - g0) / (int32_t)n;
}
/* DUCK (G_DUCK 0..100, G_DREL its release 40 .. 600 ms): a kick (eng_drum.c duck_hit) takes the parts that are not
 * DRUM down by up to 30 dB in ~2 ms, holds them there ~25 ms, and they come back with the release, shaped as a
 * sidechain pump (the gain follows 1 - (1 - env)^2: low for longer, then a quick rise). duck_g0 / duck_g1: the gain
 * (Q15) at the block's start and end, ramped by mix_part */
static int32_t duck_env, duck_g0 = 32767, duck_g1 = 32767, duck_e0, duck_e1;
/* (v14g) each part's own DUCK depth (0: MASTER's DUCK, as before; 1 .. 101: 0 .. 100 %), the kick's page (ui_dx.c),
 * the project's 'D' 'P' */
static uint8_t duck_dp[NTRK];
static uint8_t duck_att, duck_hold;
static uint32_t duck_age = 1u << 30;                     /* (v14h) samples since the kick (CURVE's CUBE) */
static __attribute__((noinline)) void duck_block(void)
{
    int32_t dep = song.g[G_DUCK] * 31731 / 100, e;       /* (1 - 0.032: -30 dB at 100) */
    duck_age += duck_age < 1u << 30 ? CTL : 0u;
    if (duck_hit) {
        duck_age = 0;
        duck_hit = 0;
        duck_att = 1;
        duck_hold = (uint8_t)(1103u / CTL);              /* (25 ms in blocks) */
    }
    duck_g0 = duck_g1;
    if (duck_att) {
#if CTL == 32
        duck_env += (32767 - duck_env) >> 1;            /* (~2 ms) */
#else
        duck_env += ((32767 - duck_env) * 3) >> 2;      /* (the same ~2 ms in blocks of 64) */
#endif
        if (duck_env > 31000)
            duck_att = 0;
    } else if (duck_hold) {
        duck_hold--;
    } else if (duck_env) {
        duck_env = (int32_t)(((uint32_t)duck_env * dx_fall(40000u + (uint32_t)song.g[G_DREL] * 5600u)) >> 16);
    }
    e = (duck_env * (65536 - duck_env)) >> 15;           /* 1 - (1 - env)^2 */
    if (dw_crv[3]) {                                     /* (v14h) CURVE's CUBE: the gain min((t / R)^3, 1) (the owner's
                                                         * references' sidechain, ref06: 64 t^3, R 250 ms) */
        uint32_t R = dw_crv[3] * 176u;
        dep = song.g[G_DUCK] * 32767 / 100;              /* (its depth to silence, as the reference's) */
        int32_t x = duck_age >= R ? 32768 : (int32_t)((duck_age << 15) / R);
        e = x >= 32768 ? 0 : 32767 - ((((x * x) >> 15) * x) >> 15);
    }
    duck_e0 = duck_e1;
    duck_e1 = e > 32767 ? 32767 : e;
    duck_g1 = 32767 - mulq15(dep, duck_e1);
}
/* MENU > USB LEVEL FIXED (for #42: record over USB with the speaker turned down): the mix goes to master_out at the
 * full MASTER level, USB audio takes that (audio.c uac_tap), and only then does MASTER scale what the DAC gets
 * (usb_fixed_dac). MASTER (0, the default): MASTER before master_out, as always (USB follows the knob) */
static volatile uint8_t fx_usb_fixed;
/* (0.7.0) MENU > USB LEVEL past FIXED: USB audio attenuated (-6 .. -24 dB, Q12) whatever the knob does, for a phone
 * or a computer whose input clips at the full level (usb.c uac_tap reads it) */
static volatile int32_t fx_usb_gain = 4096;
#define UAC_GAIN() fx_usb_gain
static const uint8_t REV_LITE[3][5] = {{0, 1, 2, 3, 4}, {0, 1, 0, 1, 0}, {1, 1, 1, 1, 1}};   /* (0.6.29) LOAD FULL, LITE, ECO
                                                         * (voice.c sys_load): each reverb's lighter kin */
#define MASTER_FULL 4096                /* main.c: the MASTER knob's top, Q12 */
/* the MASTER pot (ADC 0..1023, smoothed in main.c) to its level, square law: 0 .. 4088 (Q12) */
static inline uint32_t master_of_pot(uint32_t k10) { return (k10 * k10) >> 8; }
static __attribute__((noinline)) void usb_fixed_dac(int32_t *out, uint32_t n)   /* audio ISR, after uac_tap */
{
    uint32_t i;
    int32_t m = (int32_t)song.master_q12;
    for (i = 0; i < 2u * n; i++)
        out[i] = (out[i] * m) >> 12;                /* (|out| <= 32767 after the soft clip: fits) */
}
static volatile uint8_t fx_lowcut;     /* settings: 1 LOWCUT 12 dB/oct ~110 Hz, 2 BASS+ (the small speaker):
                                        * 12 dB/oct ~220 Hz plus the harmonics of the bass (spk_bass) */
static int32_t lc_l1, lc_l2, lc_r1, lc_r2, dc_l, dc_r, dce_l, dce_r;

/* DC blocker (~2 Hz), always on: a leaky integrator of the input (Q6 state) subtracted from it.
 * The >> 12 step keeps its remainder (error feedback, 0..4095) and adds it to the next one, so no
 * part of the step is lost: the state follows the input exactly, down to 0 after the sound stops.
 * (A rounded step of (x - dc) / 4096 would stop moving at |x - dc| < 2048 and leave an offset of up
 * to +-31 at the output after silence.) */
static inline int32_t dc_block(int32_t x, int32_t *dc, int32_t *err)
{
    int32_t e = (x << 6) - *dc + *err, d = e >> 12;
    *err = e - (d << 12);
    *dc += d;
    return x - ((*dc + 32) >> 6);
}

static int32_t lce[4];
static inline int32_t lowcut1(int32_t x, int32_t *lc, int32_t *err, uint32_t sh)   /* x minus its one-pole low-pass */
{
    int32_t e = x - *lc + *err, d = e >> sh;
    *err = e - (d << sh);
    *lc += d;
    return x - *lc;
}

/* BASS+: what the speaker cannot play, heard through its harmonics. The bass below ~150 Hz is clipped at its
 * own envelope (a level-following trapezoid: odd harmonics), then band-passed ~220 Hz..1 kHz and added.
 * The low-pass has 4 poles (#42: with 2, the trapezoid rebuilt the 300 .. 600 Hz of the mix itself, late,
 * and cancelled up to 6 dB of it; now under 0.5 dB) */
static int32_t sb_lp1, sb_lp2, sb_lp3, sb_lp4, sb_env, sb_h1, sb_h2, sb_hl;
static inline int32_t spk_bass(int32_t m)
{
    int32_t a, t, u;
    sb_lp1 += ((m - sb_lp1) * 692) >> 15;
    sb_lp2 += ((sb_lp1 - sb_lp2) * 692) >> 15;
    sb_lp3 += ((sb_lp2 - sb_lp3) * 692) >> 15;
    sb_lp4 += ((sb_lp3 - sb_lp4) * 692) >> 15;
    a = sb_lp4 < 0 ? -sb_lp4 : sb_lp4;
    if (a > sb_env)
        sb_env += (a - sb_env) >> 2;
    else if (sb_env > 0)
        sb_env -= (sb_env >> 11) + 1;
    t = clamp(sb_lp4 * 8, -sb_env, sb_env);
    sb_h1 += (t - sb_h1) >> 5;
    u = t - sb_h1;
    sb_h2 += (u - sb_h2) >> 5;
    u -= sb_h2;
    sb_hl += (u - sb_hl) >> 3;
    return sb_hl * 3;
}

/* (tailfix, as JIANT FM V10.8.85 / V10.8.87; the owner's FM: "a tail extremely bitcrushed but faint, down to the
 * silence") the soft clip on the master's Q17: dsp.c softclip's curve, its step's ten bits interpolated whole, out in
 * Q17 too (the DAC takes 24 bits); the top a clamp (the table's last step's top, T[256] x 4 at most) */
static inline int32_t softclip17(int32_t x)
{
    int32_t a = x < 0 ? -x : x, i, y, s = x >> 31;
    if (a > 262143)
        a = 262143;
    i = a >> 10;
    y = TANH_Q15[i] * 4 + (((TANH_Q15[i + 1] - TANH_Q15[i]) * (a & 1023)) >> 8);
    return (y ^ s) - s;
}
/* (byte-cpu-light) the master's chain over a block: its state in registers the block through (was a call a sample,
 * every state loaded and stored each time; fx_lowcut, volatile, read once), the same arithmetic. pre: the level from
 * mix_l / mix_r + wet x mg (mix_block), else mix_l / mix_r as they are (perf_master) */
static __attribute__((noinline)) void master_run(int32_t *out, uint32_t n, int32_t mg, int pre)
{
    uint32_t i, lc = fx_lowcut, sh = lc == 2u ? 5u : 6u;
    int32_t dl = dc_l, dr = dc_r, el = dce_l, er = dce_r, lv = lev_cur, ldg = lev_dg, le = lim_env;
    mg >>= 2;                                           /* (tailfix: Q10, the mix's two low bits kept: no >> 2 before it) */
    for (i = 0; i < n; i++) {
        int32_t l, r, al, ar, a, e, d;
        if (pre) {                                      /* (tailfix) the chain in Q17 from the MASTER level on (was Q15:
                                                         * the mix's >> 2 and the Q15 between, the tail in steps of 4) */
            l = ((mix_l[i] + wet[i]) * mg) >> 8;
            r = ((mix_r[i] + wet[i]) * mg) >> 8;
        } else {
            l = mix_l[i] * 4;                           /* (perf_master: the FX layer's effects at Q15) */
            r = mix_r[i] * 4;
        }
        e = (l << 6) - dl + el; d = e >> 12; el = e - (d << 12); dl += d; l -= dl >> 6;   /* dc_block (tailfix: on Q17, */
        e = (r << 6) - dr + er; d = e >> 12; er = e - (d << 12); dr += d; r -= dr >> 6;   /* its 1/4 LSB of Q15 unrounded) */
        if (lc) {                                       /* two one-pole high-passes, error feedback as dc_block (the */
            int32_t b = lc == 2u ? spk_bass((l + r) >> 3) * 4 : 0;   /* rounded step stopped at |x - lc| < 32: an offset;
                                                         * BASS+ at Q15) */
            l = lowcut1(l, &lc_l1, &lce[0], sh);
            l = lowcut1(l, &lc_l2, &lce[1], sh) + b;
            r = lowcut1(r, &lc_r1, &lce[2], sh);
            r = lowcut1(r, &lc_r2, &lce[3], sh) + b;
        }
        l = (clamp(l, -1048575, 1048575) * (lv >> 5)) >> 10;   /* (JIANT 0.5) the leveler's gain (lev_block) */
        r = (clamp(r, -1048575, 1048575) * (lv >> 5)) >> 10;
        lv += ldg;
        al = l < 0 ? -l : l;
        ar = r < 0 ? -r : r;
        a = al > ar ? al : ar;
        if (a > le)
            le += (a - le) >> 2;
        else if (le > LIM_T)
            le -= ((le - LIM_T + 8192) >> 13) << 2;    /* (0.5.1: ~45 ms back, was ~90; tailfix: Q17, Q15's steps of
                                                         * (d >> 11) + 1 kept: a finer step let it back ~2x as fast) */
        if (le > LIM_T) {
            int32_t g = (int32_t)(((uint32_t)LIM_T << 15) / (uint32_t)le);   /* < 32768 */
            l = ((l >> 5) * g) >> 10;                   /* >> 5 first: |l| may be far above Q17 */
            r = ((r >> 5) * g) >> 10;
        }
        l = softclip17(l);
        r = softclip17(r);
        out[2u * i] = (l + 2) >> 2;                     /* (tailfix: out Q15, rounded: USB's, the scope's, the tests'; */
        out[2u * i + 1u] = (r + 2) >> 2;                /* the DAC's two bits more, dac_l: audio.c) */
        dac_l[i] = l * 32 - out[2u * i] * 128;
        dac_r[i] = r * 32 - out[2u * i + 1u] * 128;
    }
    dc_l = dl; dc_r = dr; dce_l = el; dce_r = er; lev_cur = lv; lim_env = le;
    if (fx_usb_fixed)                                   /* (MASTER after the master, on out's Q15: usb_fixed_dac) */
        for (i = 0; i < n; i++)
            dac_l[i] = dac_r[i] = 0;
}
/* (tailfix, as JIANT FM V10.8.87; the owner's FM: "a tail extremely bitcrushed but faint, down to the silence") The
 * DAC's words. ALNK0 runs 24-bit words (hal/fm1_audio.h); the DAC got audio.c's out << 7 (OUT_SHIFT): Q15, its 7 low
 * bits zero, rounded after the MASTER knob (digital, before the master): a tail with MASTER down fell to silence in a
 * few coarse steps. Now the master's Q17 reaches it: out << 7 plus dac_l (master_run). Called by audio.c's
 * audio_block after the click (on out's Q15, as before); in RAM (tools/build.py HOT_FNS): the ISR's loop was this */
static __attribute__((noinline)) void dac_block(int32_t *out, uint32_t n)
{
    uint32_t i;
    for (i = 0; i < n; i++) {
        out[2u * i] = out[2u * i] * (1 << 7) + dac_l[i];   /* (audio.c OUT_SHIFT) */
        out[2u * i + 1u] = out[2u * i + 1u] * (1 << 7) + dac_r[i];
    }
}
static inline void master_out(int32_t *l, int32_t *r)   /* a sample of it (tests/speaker_test.c; mix_l[0] / mix_r[0]) */
{
    int32_t o[2];
    mix_l[0] = *l; mix_r[0] = *r;
    master_run(o, 1, 0, 0);
    *l = o[0]; *r = o[1];
}

/* length of one division (N_DIV order) in samples at the song tempo */
static const uint8_t DIV_DEN[6] RAM_RO(div_den) = {1, 2, 4, 8, 3, 6};    /* original IDs stay fixed; slow rates append */
static uint32_t midi_beat_samples;                    /* zero until an external clock has a measured tempo */
/* (FM V10.8.40, a user: "the sequencer creeps ahead of the tempo"; the owner: "tracks leave each other's phase") a
 * beat a multiple of 24 samples: every division of it (2 4 8 3 6, the 24 pulses of the clock) whole, so tracks on
 * different DIVs, the click and the clock out keep one grid (were FS * 60 / BPM cut, and cut again a division). What
 * that shortens the beat by, the sequencer's time gives back: mix_block leaves a sample of it out now and then
 * (seq_time), the tempo exact over any length */
static uint32_t tempo_acc;
static __attribute__((noinline)) uint32_t beat_real(void)   /* (the beat in the DAC's samples: the DELAY's time) */
{
    return song.g[G_CLOCK] && midi_beat_samples ? midi_beat_samples : (uint32_t)FS * 60u / (uint32_t)song.g[G_BPM];
}
static __attribute__((noinline)) uint32_t beat_samples(void)
{
    uint32_t b = beat_real();
    return b - b % 24u;
}
/* a block of n of the DAC's samples in the sequencer's: FS * 60 samples are BPM beats exactly */
static __attribute__((noinline)) uint32_t seq_time(uint32_t n)
{
    if (!song.g[G_CLOCK]) {
        tempo_acc += n * ((uint32_t)FS * 60u - beat_samples() * (uint32_t)song.g[G_BPM]);
        if (tempo_acc >= (uint32_t)FS * 60u) {
            tempo_acc -= (uint32_t)FS * 60u;
            n--;
        }
    }
    return n;
}
static __attribute__((noinline)) uint32_t div_of(uint32_t quarter, uint32_t div)   /* (a division of this beat) */
{
    return div < 6u ? quarter / DIV_DEN[div] : div < 10u ? quarter << (div - 5u) : quarter / DIV_DEN[div % 6u];
}
static __attribute__((noinline)) uint32_t div_samples(uint32_t div) { return div_of(beat_samples(), div); }

#include "perform.c"                                 /* the FX hold layer's effects (the master) */
static void seq_note_on(track_t *t, uint32_t note, uint32_t vel);   /* (0.6.72: seq.c, a note MIDI OUT ALL sends) */
static void seq_note_off(track_t *t, uint32_t note);
static void clay_tick(uint32_t n);                      /* (BYTE: seq.c clay.c) DRONE CLAY, a block */
#include "pfx.c"                                   /* .. its punch-in MIDI effects (on the notes) */
#include "click.c"                                   /* the metronome's click (after the master: audio.c) */

/* (JIANT) GRAIN delay (G_DPIT / G_DSPRY not 0): the line is read by two grains of GR_LEN samples, half a grain
 * apart, each faded in and out (triangles: their sum is flat), each sweeping its read point so it plays PITCH
 * semitones up / down (as a tape pitch shifter); a grain starting again jumps back, SPRY further by a random
 * amount (up to ~190 ms). In the feedback: each repeat a further PITCH away (shimmer, falling echoes), scattered.
 * The same line (dly_buf), no RAM of its own */
#define GR_LEN 2048u
#define DXF_LOG2 10u
#define DXF_LEN (1u << DXF_LOG2)                         /* (0.6.81) a read point's crossfade: ~21 ms */
static const uint32_t GR_RATIO[25] = {32768, 34716, 36781, 38968, 41285, 43740, 46341, 49097, 52016, 55109, 58386, 61858, 65536, 69433, 73562, 77936, 82570, 87480, 92682, 98193, 104032, 110218, 116772, 123715, 131072};   /* 2^(st/12), Q16 */
/* (0.6.81) the grains' clock, a sample: a grain starting again takes its spray and the PITCH now (turned in the middle
 * of a grain, its read point jumped: a click at every step of the knob) */
/* (V10.6g) TYPE REVERSE: the grains near TIME long (46, 93 or 186 ms: a quarter of the line at most), each read
 * backwards (ratio -1: the read point goes back a sample each sample, the delay grows two), so every repeat plays the
 * last TIME of sound reversed, the two grains' triangles crossfading; SPRY as before, PITCH not. gr_inc the grains'
 * phase step (Q16), gr_len their length (FS samples): GR_LEN's otherwise, every GRAIN sound as before */
static uint32_t gr_inc = 65536u / GR_LEN, gr_len = GR_LEN;
static uint8_t gr_rev;
static void dly_grain_adv(void)
{
    uint32_t j;
    fx.gr_ph = (fx.gr_ph + gr_inc) & 0xFFFFu;
    for (j = 0; j < 2u; j++)
        if (((fx.gr_ph + j * 32768u) & 0xFFFFu) < gr_inc) {
            fx.gr_sp[j] = song.g[G_DSPRY] ? rng() % ((uint32_t)song.g[G_DSPRY] * 64u + 1u) : 0u;
            fx.gr_s[j] = gr_rev ? -131072 : (int32_t)GR_RATIO[clamp(song.g[G_DPIT], -12, 12) + 12] - 65536;
        }
}
static __attribute__((noinline)) int32_t dly_grain(uint32_t dl, uint32_t sh)   /* (0.8.4) sh: the line at FS >> sh */
{
    int32_t x = 0;
    uint32_t j, top = (DLY_LEN << sh) - (2u << sh) - gr_len * 2u;   /* (the farthest a grain starts, FS samples) */
    for (j = 0; j < 2u; j++) {
        int32_t s = fx.gr_s[j];
        uint32_t e = (gr_len * (uint32_t)(s < 0 ? -s : s)) >> 8;   /* the read point's sweep over a grain, Q8 (a
                                                         * multiple of 8: gr_len x 2^k; REVERSE's at most 8192 x 512) */
        uint32_t ph = (fx.gr_ph + j * 32768u) & 0xFFFFu, d, di, gl = dl;
        int32_t a, b, w;
        if (gl + fx.gr_sp[j] > top)                     /* (JIANT 0.5) a long TIME (the whole line): */
            gl = top - fx.gr_sp[j];                     /* room for the sweep, else the read point sat clamped (no pitch).
                                                         * (0.6.19: each grain its own: grain 0's new spray moved grain 1's
                                                         * read point in the middle of its window: a click every grain) */
        d = ((gl + fx.gr_sp[j]) << 8) + (((e >> 3) * ((s > 0 ? 65535u - ph : ph) >> 4)) >> 9);   /* Q8: up, the delay
                                                         * shrinks over the grain; down, it grows */
        d >>= sh;                                       /* (FS samples -> the line's) */
        di = d >> 8;
        if (di > DLY_LEN - 2u)
            di = DLY_LEN - 2u;
        a = dly_buf[(fx.dly_w - di) & (DLY_LEN - 1u)];
        b = dly_buf[(fx.dly_w - di - 1u) & (DLY_LEN - 1u)];
        w = (int32_t)(ph < 32768u ? ph : 65535u - ph);  /* the triangle, 0 .. 32767 */
        x += ((a + (((b - a) * (int32_t)(d & 255u)) >> 8)) * w) >> 15;
    }
    return x;
}

/* (engopt) the GRAIN delay at the full rate, its grains' constants held between their restarts (dly_grain works them
 * out again each sample, each grain): a grain's read point's base at TIME (Q8), its sweep, its way */
typedef struct { uint32_t bn[2], e3[2], up[2]; } grk_t;
static __attribute__((noinline)) void grk_set(grk_t *k, uint32_t dln)   /* (out of the RAM code) */
{
    uint32_t j, top = DLY_LEN - 2u - gr_len * 2u;
    for (j = 0; j < 2u; j++) {
        int32_t s = fx.gr_s[j];
        uint32_t sp = fx.gr_sp[j];
        k->e3[j] = ((gr_len * (uint32_t)(s < 0 ? -s : s)) >> 8) >> 3;
        k->up[j] = s > 0;
        k->bn[j] = ((dln + sp > top ? top - sp : dln) + sp) << 8;
    }
}
static __attribute__((noinline)) int32_t gr_one(uint32_t base, uint32_t e3, uint32_t up, uint32_t ph, uint32_t w)
{
    uint32_t d = base + ((e3 * ((up ? 65535u - ph : ph) >> 4)) >> 9), di = d >> 8;
    int32_t a, b, t = (int32_t)(ph < 32768u ? ph : 65535u - ph);   /* the triangle, 0 .. 32767 */
    if (di > DLY_LEN - 2u)
        di = DLY_LEN - 2u;
    a = dly_buf[(w - di) & (DLY_LEN - 1u)];
    b = dly_buf[(w - di - 1u) & (DLY_LEN - 1u)];
    return ((a + (((b - a) * (int32_t)(d & 255u)) >> 8)) * t) >> 15;
}

/* (0.6.86) the delay as an analog one (a tape, a BBD, a PT2399) feels: FEEDBK past 100 % grows into itself,
 * held by a saturation in the loop (a cubic, gain 1 for small signals, smoothly to full scale: it was a hard clip,
 * and the knob's top 84 %, so it never built up); each pass a little darker (~8 kHz, TONE lower darker still) and
 * thinner (~80 Hz, TONE higher thinner still); the read points drift by WOW (0.6 Hz, +-6 samples) and FLUTTER
 * (5.3 Hz, +-1), so each repeat bends a little further from the last. FEEDBK 0..80 as before */
static int32_t dly_fb(int32_t v)                    /* FEEDBK (0..120) -> the loop's gain, Q15: 100 = 1 */
{
    return v <= 80 ? v * 230 : v <= 100 ? 18400 + (v - 80) * 718 : 32760 + (v - 100) * 245;
}
static inline int32_t dly_sat(int32_t u)            /* Q15 in, out within +-32767 */
{   /* (0.6.89) exact up to half scale (a repeat the very copy of what came in), then a quadratic knee to full scale at
     * 1.5, flat there (the loop past 100 % grows into it and holds); it was a cubic everywhere (3.7 % off at half scale) */
    int32_t a = u < 0 ? -u : u, d;
    if (a <= 16384)
        return u;
    d = a - 16384;
    if (d > 32768) d = 32768;
    a = 16384 + d - ((d * d) >> 16);
    if (a > 32767) a = 32767;
    return u < 0 ? -a : a;
}
/* (0.9.9-snd2) DRIVE: the loop's repeat x g (1 .. 4: DRIVE 0 .. 100) into a soft clip (u - 4/27 u^3, flat from 1.5),
 * then / g: a quiet repeat comes back as it went, a loud one rounded and pressed down, a little more grit and a little
 * less level each pass (a tape driven, a BBD's input pushed). x within +-32767; g Q12, gi = 1 / g Q15. DRIVE 0: not
 * called (the loop as before, bit for bit) */
static __attribute__((noinline)) int32_t dly_drive(int32_t x, int32_t g, int32_t gi)
{
    int32_t u = (x * g) >> 12, u3;
    if (u > 49152) u = 49152;
    else if (u < -49152) u = -49152;
    u3 = (((u * u) >> 15) * (u >> 2)) >> 13;
    return mulq15(u - ((u3 * 4855) >> 15), gi);
}
/* (0.9.9-snd2) the loop's band, tape-echo style: while THROW (the FX layer's KNOB 3: the punch-in delay) sends the
 * whole mix in, and DB_HOLD blocks after (its tail), the repeat goes
 * through a low cut (~180 Hz, one pole) and a low-pass (two poles at ~4.8 kHz, closing to ~3 kHz with FEEDBK at 100 %
 * and to ~1.8 kHz over the tail's hold), mixed in by the share a: each pass loses a hat's / a snare's noise energy
 * (most of it above the low-pass) much faster than a note's (in the band), so a thrown drum loop rings out as echoes,
 * not as a wash. a 0: not run (the loop as before, bit for bit). ah / al Q15 one-pole coefficients at the line's rate */
#define DB_HOLD 8268u                    /* 12 s of blocks of 64 */
typedef struct { int32_t ah, al, a; } dband_t;
static __attribute__((noinline)) int32_t dly_band(int32_t x, const dband_t *b)
{
    int32_t h;
    fx.db_h += (((x << 3) - fx.db_h) * b->ah + 16384) >> 15;
    h = clamp(x - (fx.db_h >> 3), -32767, 32767);
    fx.db_l1 += ((h - fx.db_l1) * b->al + 16384) >> 15;
    fx.db_l2 += ((fx.db_l1 - fx.db_l2) * b->al + 16384) >> 15;
    return x + (((fx.db_l2 - x) * b->a) >> 8);
}
static uint32_t db_coef(uint32_t hz, uint32_t fse)   /* a one-pole's coefficient, w / (1 + w), Q15; hz <= 5 kHz */
{
    uint32_t w = 205887u * hz / fse;                 /* (2 pi hz / fse, Q15) */
    return (w << 15) / (32768u + w);
}
/* the block's band: from THROW (pf.td, perform.c), its hold, FEEDBK (fb Q15); sh the line's rate (0 full) */
static __attribute__((noinline)) void db_block(dband_t *b, int32_t fb, uint32_t sh)   /* (out of the RAM code: once a block) */
{
    int32_t t = 0, lp;
    if (pf.td > 0) {
        fx.db_t = DB_HOLD;
        t = 256;
    } else if (fx.db_t) {
        fx.db_t--;
        t = fx.db_t > 256u ? 256 : (int32_t)fx.db_t;   /* (its last 0.4 s: out again, slowly) */
    }
    fx.db_a = (int16_t)(t > fx.db_a + 4 ? fx.db_a + 4 : t < fx.db_a - 4 ? fx.db_a - 4 : t);
    b->a = fx.db_a;
    if (!b->a) {
        fx.db_h = fx.db_l1 = fx.db_l2 = 0;
        return;
    }
    lp = 4800 - 1800 * (fb > 32767 ? 32767 : fb) / 32767;
    if (!(pf.td > 0) && fx.db_t)
        lp -= 1200 * (int32_t)(DB_HOLD - fx.db_t) / (int32_t)DB_HOLD;
    b->ah = (int32_t)db_coef(180u, FS >> sh);
    b->al = (int32_t)db_coef((uint32_t)lp, FS >> sh);
}
/* (0.6.86) TONE / FILT resonant: one knob, the middle open; one way a low-pass sweeping down, the other a low cut
 * sweeping up, both resonant (Q 0.7 near the middle, up to qmax from a third of the way): the band at the cutoff
 * stands out, so the knob carves where the repeats / the room sit. The level evened out (x 1/Q: the peak about
 * unity, what is around it a little lower). v -64..63; lo the cutoff index (CUTOFF_HZ) at the far low-pass end, hi at
 * the far low cut end, top the low-pass's start; kmin the damping at the most resonant (Q12) */
typedef struct { tsvf_t c; int32_t k, g, hp; } tone_t;
static int tone_set(tone_t *t, int32_t v, int32_t top, int32_t lo, int32_t base, int32_t hi, int32_t kmin, int half)
{
    int32_t a = v < 0 ? -v : v;
    if (!v) return 0;
    t->k = a >= 21 ? kmin : 5793 - (5793 - kmin) * a / 21;
    t->hp = v > 0;
    tsvf_coef_k(&t->c, (v < 0 ? top - (top - lo) * a / 64 : base + (hi - base) * a / 63) << 8, t->k);
    t->g = t->k >= 4096 ? 32767 : half ? (32767 + t->k * 8) >> 1 : t->k * 8;   /* (1/Q, Q15; half: half way to it) */
    return 1;
}
static inline int32_t tone_run(const tone_t *t, int32_t in, int32_t *ic1, int32_t *ic2)
{
    int32_t v3 = in - *ic2;
    int32_t v1 = (t->c.a1 * *ic1 + t->c.a2 * v3) >> 13;
    int32_t v2 = *ic2 + ((t->c.a2 * *ic1 + t->c.a3 * v3) >> 13);
    *ic1 = clamp(2 * v1 - *ic1, -150000, 150000);
    *ic2 = clamp(2 * v2 - *ic2, -150000, 150000);
    return mulq15(t->hp ? in - v2 - ((t->k * v1) >> 12) : v2, t->g);
}
static void dly_wow_adv(uint32_t n, int32_t *m0, int32_t *dm)   /* the block's drift: from *m0, *dm a sample */
{
    int32_t m, d = song.g[G_DMOD];                      /* (0.6.86) MOD: 0 none, 20 a tape's (the default), 127 seasick */
    fx.dw_ph += (uint32_t)(0.6 * 4294967296.0 / FS) * n;
    fx.df_ph += (uint32_t)(5.3 * 4294967296.0 / FS) * n;
    m = ((osc_sine(fx.dw_ph) * d) >> 12) + ((osc_sine(fx.df_ph) * d) >> 15);   /* (Q8: WOW +-d / 3.9, FLUTTER +-d / 16 samples) */
    *m0 = fx.dw_m;
    *dm = (m - fx.dw_m) / (int32_t)n;
    fx.dw_m = *m0 + *dm * (int32_t)n;
}
/* the line buf (written at w) d samples back, plus m (Q8): on a sample exact; between two (MOD's drift) a 4-point
 * Hermite (0.6.89: the linear one was a low-pass on every pass, the repeats dulled; as DaisySP's DelayLine ReadHermite,
 * MIT) */
static __attribute__((noinline)) int32_t dly_rd_q(const int16_t *buf, uint32_t w, int32_t q)   /* (q: Q8 samples back; devcpu2: one copy, in RAM, for its dozen reads) */
{
    int32_t f = q & 255, xm1, x0, x1, x2, c1, c2, c3;
    uint32_t i = w - (uint32_t)(q >> 8);
    x0 = buf[i & (DLY_LEN - 1u)];
    if (!f)
        return x0;
    xm1 = buf[(i + 1u) & (DLY_LEN - 1u)];               /* (newer) */
    x1 = buf[(i - 1u) & (DLY_LEN - 1u)];                /* (older: further back by f) */
    x2 = buf[(i - 2u) & (DLY_LEN - 1u)];
    c1 = (x1 - xm1) >> 1;
    c2 = xm1 - ((5 * x0) >> 1) + 2 * x1 - (x2 >> 1);
    c3 = ((x2 - xm1) >> 1) + ((3 * (x0 - x1)) >> 1);
    return x0 + ((((((c3 * f) >> 8) + c2) * f >> 8) + c1) * f >> 8);
}
static inline int32_t dly_rd_of(const int16_t *buf, uint32_t w, uint32_t d, int32_t m)
{
    return dly_rd_q(buf, w, (int32_t)(d << 8) + m);
}
static inline int32_t dly_rd(uint32_t d, int32_t m) { return dly_rd_of(dly_buf, fx.dly_w, d, m); }
/* (0.8.4) the farthest back a read may sit, in the line's own samples short of its length: MOD's drift (at 127 up to
 * 4.46 samples further, dly_wow_adv), the Hermite's two older taps, one to spare. The read comes before the write, so
 * DLY_LEN back is still the oldest sample; past it the read wrapped onto the newest (until 0.8.4 at the longest TIME:
 * the input leaked into the wet, with the wow at its peak -32 dB at MOD 20, -28 at 42, -7.5 at 127: tests/delay_test.c) */
#define DLY_EDGE 8u
#define DLY_SPAN(sh) ((DLY_LEN - DLY_EDGE) << (sh))      /* the longest read at FS >> sh, FS samples */
#define DLY_MAX DLY_SPAN(2u)                             /* .. of all (a quarter rate) */
/* (V10.6g) REVERSE's grains set off the hot code (mod.c macro_master, each block, from flash: the RAM code's room):
 * near TIME long (the read point the last block took, FS samples), 46 / 93 / 186 ms (a quarter of the line at most:
 * room for the sweep, its product in 32 bits) */
static __attribute__((noinline)) void dly_rev_set(void)
{
    uint32_t dl = fx.dl_now, L;
    gr_rev = song.g[G_DTYPE] == 2;
    L = !gr_rev || dl < 2u * GR_LEN ? GR_LEN : dl < 4u * GR_LEN ? 2u * GR_LEN : 4u * GR_LEN;
    gr_inc = 65536u / L;                                /* (L a power of two: 32 16 8) */
    gr_len = L;
}
static void (*const volatile DLY_REV_SET)(void) RAM_RO(dly_rev_set) = dly_rev_set;   /* (mod.c macro_master: RAM code) */
static uint32_t delay_samples(void)
{
    uint32_t g = (uint32_t)GFX(GF_DTIME);
    uint32_t q = beat_real();                            /* (FM V10.8.40: the DELAY's time as it was, the DAC's samples) */
    uint32_t s = g < DT_FREE ? div_of(q, g) : g >= DT_DOT ? div_of(q, (0x021u >> ((g - DT_DOT) * 4u)) & 3u) * 3u / 2u
               : (uint32_t)DTIME_MS[(g - DT_FREE) % NELEM(DTIME_MS)] * 441u / 10u;   /* (JIANT 0.4: free; V10.8: 1/8D 1/16D 1/4D) */
    return s < 16u ? 16u : s > DLY_MAX ? DLY_MAX : s;
}

/* (JIANT 0.5) the combs' feedback from SIZE: 0.76 .. 0.99, the top of the knob a long tail (was 0.957 at most).
 * (V10.7.17) The network's lines are 0.83 of the old combs' lengths (1024 against 1234 on average): its loss a pass
 * taken down about as much, g' = 1 - 0.87 (1 - g) (~g^0.87), the decay a second as the combs' (T30 within ~10 %,
 * SIZE 0 .. 127); and halved (Q14: the network's products in 32 bits) */
#define RV_KG 28500                                     /* (0.87, Q15) */
#define RV_KD 166                                       /* DAMP's low-pass x 0.83 (200 before): the same darkening a second */
#define RV_IN 1740                                      /* the send in, Q15 (FM V10.8.81: 2120 x 0.82, the side added: a channel's level as before) */
static inline __attribute__((always_inline)) int32_t rev_size(void)   /* (inlined: the RAM code's reach) */
{
    int32_t g = GFX(GF_RSIZE);
    g = 25000 + g * 40 + g * g / 7;
    return (32768 - (((32768 - g) * RV_KG) >> 15)) >> 1;
}
/* A never-excited (or explicitly cleared) reverb has exactly zero buffers and filter states (room_used: the
 * certificate). With no input this block its output is exactly 0 and its states stay 0: the sample networks are not
 * run, only what moves by the block or the sample whatever the sound (the clocks below: read / write indices, the
 * LFOs' phases, SIZE's glide, CLOUD's grain scheduler and its random numbers) is advanced, so that the first input
 * finds every state as the full kernel would have left it: bit for bit the same from there on (tests/empty_fx_test.c).
 * After any input, normal rendering remains enabled for the whole tail (cpu4: ROOM alone; cpu5: every model) */
static void room_clock(uint32_t n);                    /* (below: ROOM's block, its clocks alone) */
static void (*volatile ROOM_CLOCK)(uint32_t) = room_clock;   /* (from flash: the RAM code through a register; BYTE: in .data, not
                                                         * .rodata: the sound's recorded tables where they were) */
static __attribute__((noinline)) int room_zero(const int32_t *in, uint32_t n)
{
    uint32_t i;
    if (room_used) return 0;
    for (i = 0; i < n; i++) if (in[i]) { room_used = 1; return 0; }
    ROOM_CLOCK(n);
    return 1;
}
/* (V10.8.81) ROOM's DIFF (G_RMOD): how far the lines move, Q8 samples at half the rate: 4 .. ~35 */
#define RM_DEPTH() (1024 + (song.g[G_RTYPE] ? 0 : song.g[G_RMOD] * song.g[G_RMOD] / 2))   /* (MOD is the others' own) */

/* ROOM (G_RTYPE 0), V10.7.17: a feedback delay network (was 4 parallel combs, Freeverb's: a tail of few echoes, its
 * ringing metallic, echo density ~0.6 against ~1 now). The send into four lines (signs + - + -), each line's return
 * through its damping low-pass (DAMP), the four mixed by a Householder reflection (x - sum / 2: each into all, the
 * energy kept: the echoes multiply four times a pass) and scaled by SIZE's gain back into the lines; out: the even
 * lines' returns against the odd ones' (the send's own pattern: the bass the combs had) through the two allpasses as
 * before (Freeverb's: out = buf - in). The arithmetic: every rounding symmetric (the combs' floors left a DC that
 * never died, up to ~100 LSB), the gain's product rounded to nearest (rounded, each comb alone held a residue: a buzz at
 * ~-63 dB; mixed into the other lines a residue does not hold), DAMP's low-pass rounded but taking its target within
 * 1 (its pole, up to 0.64, held a 1 for ever): the tail ends in exact 0 (tests/reverb_test.c: noise and sines, every
 * corner of SIZE and DAMP); its error against itself in floating point 17 .. 30 dB under the combs'.
 * Added to out (FM V10.8.81: MOD / WIDE in the one kernel, rev_room) */
#define RV_HALF(o) (((o) - ((o) >> 31)) >> 1)            /* o / 2 rounded towards zero */
#define RV_Q(p) (((p) + 16384) >> 15)                   /* (the gain's product rounded: see above) */
/* DAMP's low-pass, l towards o by (32768 - dk) / 32768 of the way, rounded; within 1 of o it takes o (its pole up to
 * 0.64: rounded, a residue of 1 would hold for ever) */
#define RV_DAMP(L, O)                                                                                              \
    {                                                                                                              \
        int32_t o_ = (O), d_ = L - o_, r_ = (d_ * dk + 16384) >> 15;                                               \
        if ((uint32_t)(d_ + 1) <= 2u)                                                                              \
            r_ = 0;                                                                                                \
        L = o_ + r_;                                                                                               \
    }
static inline int32_t rv_st(int32_t v) { return clamp(v, -32768, 32767); }
/* ROOM, one kernel (MOD, WIDE and SIZE's room in it): the send through two short allpasses (the diffusion: a hit
 * becomes a cloud before the room), into the 4-line network of up to RV_RING (lines 919 997 1061 1119 at half the rate:
 * 42 .. 51 ms) scaled by SIZE (fx.rv_f, Q8 128 .. 255: the room grows with the tail), each line read MOD's offset
 * nearer; out: lines 1 + 3 against 2 + 4, the side lines 1 + 2 against 3 + 4 (WIDE 0: half as much, 127: all; the two
 * sides then of different lines) */
#define RVD_RING 256u
#define RVD_AP 142u
/* ROOM's block, from flash (the RAM code's room): SIZE's room glided (fx.rv_f), the lines' ends B and output taps M,
 * each line's offset (its noise: a random target now and then, RATE how often, glided to: no period, no ring) where
 * the block ends (m1) and its step a pair (dm) */
static __attribute__((noinline)) void room_block(uint32_t *B, uint32_t *M, int32_t *m1, int32_t *dm)
{
    uint32_t k, f = 128u + (uint32_t)GFX(GF_RSIZE), depth = (uint32_t)RM_DEPTH();
    fx.rv_f = fx.rv_f < 128 ? (int32_t)f : fx.rv_f + clamp((int32_t)f - fx.rv_f, -1, 1);
    for (k = 0; k < 4u; k++) {
        uint32_t b0 = k ? B[k - 1u] : 0u;
        uint32_t bf = ((k & 2u ? RV_B3 | (RV_RING - 16u) << 16 : RV_B1 | RV_B2 << 16) >> (16u * (k & 1u))) & 0xFFFFu;   /* (FM's
                                                         * RV_BF {RV_B1, RV_B2, RV_B3, RV_RING - 16}; BYTE: immediates, no
                                                         * new table before the sound's recorded ones) */
        B[k] = (bf * (uint32_t)fx.rv_f) >> 8;
        M[k] = b0 + (((B[k] - b0) * (0x8D4A6B69u >> (8u * k) & 255u)) >> 8);
        fx.rm_ph = fx.rm_ph * 1664525u + 1013904223u;
        if ((fx.rm_ph >> 24) < 2u + (uint32_t)song.g[G_RRATE] / 4u) fx.rm_t[k] = (uint16_t)(((fx.rm_ph >> 8) & 0xFFFFu) * depth >> 16);
        if ((uint32_t)fx.rm_m[k] > 0xFFFFu) fx.rm_m[k] = 0;
        m1[k] = fx.rm_m[k] + ((fx.rm_t[k] - fx.rm_m[k]) >> 5);
        dm[k] = (m1[k] - fx.rm_m[k]) / (int32_t)(CTL / 2u);
    }
}
/* ROOM at rest (no sound in, none in it): its block's clocks as the kernel moves them (tests/empty_fx_test.c) */
static void room_clock(uint32_t n)
{
    uint32_t B[4], M[4], k;
    int32_t m1[4], dm[4];
    room_block(B, M, m1, dm);
    for (k = 0; k < 4u; k++) fx.rm_m[k] = m1[k];
    fx.rv_w = (uint16_t)(fx.rv_w - n / 2u);
}
static __attribute__((noinline)) void rev_room(const int32_t *rev_in, int32_t *out, uint32_t n, int32_t wd)
{
    uint32_t i, k, w, B[4], M[4];
    int32_t g, dk, m1[4], dm[4], pv, ps;
    int16_t *R = rev_comb, *A = rev_comb + RV_RING;
    if (room_zero(rev_in, n)) return;
    w = fx.rv_w; g = rev_size(); dk = GFX(GF_RDAMP) * RV_KD; pv = fx.rvh_prev; ps = fx.rvh_side;
    dk = (dk * dk + 16384) >> 15;
    {
        void (*f)(uint32_t *, uint32_t *, int32_t *, int32_t *) = room_block;   /* (from flash, through a register) */
        FM1_OPAQUE(f);
        f(B, M, m1, dm);
    }
    wd = 32 + (wd >> 2);                                /* (the side: WIDE 0 as loud as the mid, 127 ~5 dB over) */
    {   /* (the lines' states in locals) */
        int32_t q[4], l[4], hp = fx.rv_hp;
        for (k = 0; k < 4u; k++) { q[k] = fx.rm_m[k]; l[k] = fx.comb_lp[k]; }
        for (i = 0; i + 1u < n; i += 2u) {
            int32_t in = ((rev_in[i] + rev_in[i + 1u]) * (RV_IN / 2) + 16384) >> 15, s = 0, sd, y, o0, o1;
            in -= (hp + 128) >> 8;                          /* (V10.8.81) the send's lows out (~55 Hz: no DC, no mud ringing on) */
            hp += in * 4;                                   /* (its state Q8, rounded: at rest within 1/2, in 0 exactly) */
            w--;
            o0 = A[(w + RVD_AP) & (RVD_RING - 1u)];
            o1 = A[w & (RVD_RING - 1u)];
            A[w & (RVD_RING - 1u)] = (int16_t)rv_st(in + RV_HALF(o0));
            y = o0 - in;
            A[(w + RVD_AP) & (RVD_RING - 1u)] = (int16_t)rv_st(y + RV_HALF(o1));
            in = o1 - y;
            for (k = 0; k < 4u; k++) {
                uint32_t j = w + B[k] - ((uint32_t)(q[k] += dm[k]) >> 8);
                int32_t a = R[j & (RV_RING - 1u)], b = R[(j - 1u) & (RV_RING - 1u)], L = l[k];
                RV_DAMP(L, a + (((b - a) * (q[k] & 255)) >> 8))
                s += l[k] = L;
            }
            for (k = 0; k < 4u; k++) {
                int32_t v = RV_Q((2 * l[k] - s) * g);
                R[(w + (k ? B[k - 1u] : 0u)) & (RV_RING - 1u)] = (int16_t)rv_st(k & 1u ? v - in : v + in);
            }
            y = l[0] - l[1] + l[2] - l[3] + R[(w + M[0]) & (RV_RING - 1u)] - R[(w + M[2]) & (RV_RING - 1u)];
            sd = ((l[0] + l[1] - l[2] - l[3] + R[(w + M[1]) & (RV_RING - 1u)] - R[(w + M[3]) & (RV_RING - 1u)]) * wd) >> 5;
            o0 = RV_HALF(ps + sd);
            fx_sl[i] += o0;
            fx_sl[i + 1u] += sd;
            ps = sd;
            out[i] += RV_HALF(pv + y);
            out[i + 1u] += pv = y;
        }
        for (k = 0; k < 4u; k++) fx.comb_lp[k] = l[k];
        fx.rv_hp = hp;
    }
    fx.rvh_prev = pv;
    fx.rvh_side = ps;
    fx.rv_w = (uint16_t)w;
    for (k = 0; k < 4u; k++) fx.rm_m[k] = m1[k];
}

/* (0.6.70) SPRING's chain shortened / lengthened (LOAD): the stages coming back start silent, not with what they held */
static __attribute__((noinline)) void sp_chain(int32_t *ap, uint32_t ns)
{
    uint32_t j, k;
    for (j = 0; j < 4u; j++)
        for (k = ns + 1u; k <= SP_N; k++)
            ap[j * (SP_N + 1u) + k] = 0;
    fx.sp_ns = (uint8_t)ns;
}
/* SPRING (see the top), added to out */
/* SPRING's block: SIZE's glide, the wobble's phase, the chain's length (LOAD); returns the stages */
static uint32_t spring_block(void)
{
    uint32_t s = (uint32_t)GFX(GF_RSIZE), ns = sys_load == LOAD_ECO ? SP_N_ECO : SP_N;   /* (0.6.70) LOAD ECO: a shorter chain */
    int32_t len = (int32_t)(1323u + ((s * 1323u) >> 7)) << 8;
    if (!fx.sp_size)
        fx.sp_size = len;
    fx.sp_size += clamp(len - fx.sp_size, -(8 * (int32_t)CTL), 8 * (int32_t)CTL);   /* SIZE glides (a sample a block of 32 at most) */
    fx.sp_ph += 2u * LFO_INC[song.g[G_RMOD] ? song.g[G_RRATE] & 127 : 24];   /* the wobble: a slow sine, 1.5 samples */
    if (ns != fx.sp_ns)
        sp_chain(rev_u.sp, ns);
    return ns;
}
static __attribute__((noinline)) void rev_spring(const int32_t *rev_in, int32_t *out, uint32_t n)
{
    uint32_t i, k, s = (uint32_t)GFX(GF_RSIZE);
    int32_t g = 19661 + (int32_t)s * 85 + (int32_t)(s * s) / 16;   /* the loop's gain: 0.6 .. 0.96 (0.5: was 0.93) */
    int32_t kl = 26000 - GFX(GF_RDAMP) * 160;         /* its low-pass: ~9 kHz .. ~1.3 kHz */
    int32_t L, L2, L3, f, w;
    int16_t *ln = rev_comb;
    int32_t *ap = rev_u.sp;
    uint32_t ns = spring_block();
    L = fx.sp_size >> 8;
    w = (fx.sp_size >> 1) + ((osc_sine(fx.sp_ph) * (3 + song.g[G_RMOD] / 2)) >> 8);   /* deep (MOD: up to 66); the far end, Q8 */
    L2 = w >> 8;
    f = w & 255;
    L3 = (L * 3) >> 2;
    for (i = 0; i < n; i++) {
        uint32_t wp = fx.sp_w, j = (wp & 3u) * (SP_N + 1u);
        int32_t x = mulq15(rev_in[i], 2580), r = ln[(wp - (uint32_t)L) & SP_MASK], p, o;
        int32_t t0 = ln[(wp - (uint32_t)L2) & SP_MASK], t1 = ln[(wp - (uint32_t)L2 - 1u) & SP_MASK];
        fx.sp_lp += mulq15(r - fx.sp_lp, kl);
        o = fx.sp_lp * g;
        x += (o + ((o >> 31) & 32767)) >> 15;           /* towards 0: a loop of floors would hold an offset */
        o = x - fx.sp_hp + fx.sp_he;                    /* the low cut, its step's remainder kept (as */
        fx.sp_he = o & 63;                              /* dc_block): no dead band to hold an offset in the loop */
        fx.sp_hp += o >> 6;
        x -= fx.sp_hp;
        p = ap[j];                                      /* the chain: ap[j + k], stage k's output 4 samples ago */
        ap[j] = x;
        for (k = 1; k <= ns; k++) {                     /* (lossless: bounded by the loop's input, no clamp) */
            int32_t v = (x - ap[j + k]) * SP_A;         /* towards 0, as the loop's gain: floors would feed */
            o = ap[j + k];                              /* the loop a little offset and noise for ever */
            x = ((v + ((v >> 31) & 4095)) >> 12) + p;
            p = o;
            ap[j + k] = x;
        }
        ln[wp & SP_MASK] = (int16_t)clamp(x, -32768, 32767);
        fx.sp_w = (uint16_t)(wp + 1u);
        out[i] += (t0 + (((t1 - t0) * f) >> 8)) * 4 + ln[(wp - (uint32_t)L3) & SP_MASK] * 2;
    }
}
/* (JIANT 0.3) SPRING's WIDE, after its block: a tap a quarter along the loop against 3/4 as the side (left +,
 * right -; both older than the block, not written in it) */
static __attribute__((noinline)) void rev_spring_side(uint32_t n, int32_t wd)
{
    const int16_t *ln = rev_comb;
    uint32_t i, L = (uint32_t)fx.sp_size >> 8, L3 = (L * 3u) >> 2, wp = (uint32_t)fx.sp_w - n;
    for (i = 0; i < n; i++, wp++) {
        int32_t sd = ((ln[(wp - L3) & SP_MASK] - ln[(wp - (L >> 2)) & SP_MASK]) * 3 * wd) >> 7;
        fx_sl[i] += sd;
    }
}


/* (JIANT 0.5) three more models on the reverb send, no parameter of their own (the REVERB pages' knobs, read per model):
 *   SHIMMER (2)  ROOM with its output an octave up fed back into it (two crossfaded grains reading its own line twice
 *                as fast: a pitch shifter): each pass round the loop an octave higher, a halo of rising partials.
 *                MOD the shimmer's amount; SIZE DAMP PRE as ROOM
 *   RESO (3)     four combs tuned to the song's scale (ROOT and SCALE: its I III V VII from C3), a sympathetic string
 *                each: whatever is sent rings in the key. SIZE their sustain (to ~0.995), DAMP their brightness, MOD the
 *                voicing open (the V and VII an octave up), PRE as ever. In ROOM's comb memory
 *   CLOUD (4)    a granular cloud: the send recorded (half rate, ~0.74 s) and read by up to six grains, each from a
 *                random point of the last SIZE of it, 70 .. 380 ms long, faded in and out, at the pitch of the note or
 *                (MOD: the more, the oftener) an octave up / down or a fifth up; RATE their density, DAMP the tone,
 *                WIDE them left and right. SIZE full: FREEZE (the line stops being written: the cloud holds) */
static uint32_t scale_mask(const track_t *t);           /* seq.c */
static int32_t shim_fb[CTL];                            /* (SHIMMER's line: rev_x, at the top) */
/* (0.6.12) AIR (G_RPRE on SHIMMER and CLOUD, -24..24 st): the pitch moved, the tone with it. A semitone count as a
 * speed, Q16: 2^(st / 12) (-24 .. 36) */
static uint32_t semi_q16(int32_t st)
{
    static const uint16_t R[12] = {32768, 34716, 36781, 38968, 41285, 43740, 46341, 49097, 52016, 55109, 58386, 61858};
    int32_t o = (st + 48) / 12 - 4, k = (st + 48) % 12;   /* (an octave down, Q15: then shifted) */
    uint32_t r = (uint32_t)R[k] << 1;                   /* 2^(k / 12), Q16 */
    return o >= 0 ? r << o : r >> -o;
}
static int32_t rev_air(void)
{
    return song.g[G_RTYPE] == 2 || song.g[G_RTYPE] == 4 ? clamp(song.g[G_RPRE], -24, 24) : 0;
}
static int32_t sh_tlp;                                  /* (0.6.12) SHIMMER's tone: AIR's low-pass / its shelf */
static __attribute__((noinline)) void rev_shimmer(const int32_t *rev_in, int32_t *out, uint32_t n)
{
    int32_t in[CTL], t[CTL], amt = song.g[G_RMOD] * 190 * 128 / (fx.rv_f < 128 ? 128 : fx.rv_f);   /* Q15: up to ~0.74, less
                                                         * as SIZE grows ROOM's lines (FM V10.8.81: the loop's gain as it was) */
    int32_t air = rev_air(), st = clamp(12 + air, -12, 24), tk = air < 0 ? 32767 + air * 1150 : 9000;
    int32_t step = (int32_t)semi_q16(st) - 65536;       /* (the delay changes by 1 - speed a sample, Q16) */
    uint32_t i;
    for (i = 0; i < n; i++) {
        in[i] = rev_in[i] + mulq15(shim_fb[i], amt);
        t[i] = 0;
    }
    rev_room(in, t, n, song.g[G_RWIDE]);
    {   /* (engopt) the line's clocks and AIR's state in registers, the two grains unrolled, AIR's shelf / 3 a product (the
         * divide instruction a sample on the FM-1): bit for bit as before */
        uint32_t sw = fx.sh_w, sp = fx.sh_ph;
        int32_t tl = sh_tlp;
        int16_t *B = shim_buf;
#define SH_GRAIN(Q)                                                                                                \
    {                                                                                                              \
        uint32_t ph = ((Q) >> 16) & (SH_LEN - 1u), d = SH_LEN - 1u - ph;                                           \
        int32_t w = (int32_t)(ph < SH_LEN / 2u ? ph : SH_LEN - 1u - ph);   /* the triangles: their sum flat */      \
        int32_t f = (int32_t)(((Q) >> 8) & 255u), x0 = B[(sw - d) & (SH_LEN - 1u)], x1 = B[(sw - d + 1u) & (SH_LEN - 1u)]; \
        x += ((x0 + (((x1 - x0) * f) >> 8)) * w) >> 9;                                                            \
    }
        for (i = 0; i < n; i++) {
            int32_t x = 0, y = t[i];
            if (air) {                                  /* AIR: down a low-pass (dark), up a high shelf (air) */
                tl += mulq15(y - tl, tk);
                y = air < 0 ? tl : y + sdiv3(((y - tl) >> 3) * air);
            }
            out[i] += y;
            B[sw & (SH_LEN - 1u)] = (int16_t)clamp(y >> 1, -32768, 32767);
            SH_GRAIN(sp)                                /* two grains, the delay sliding: read at octave + AIR's speed */
            SH_GRAIN(sp + ((SH_LEN / 2u) << 16))
            sp += (uint32_t)step;
            sw++;
            shim_fb[i] = x;                             /* (into the next block's input) */
        }
#undef SH_GRAIN
        fx.sh_w = sw; fx.sh_ph = sp; sh_tlp = tl;
    }
}
#define RS_LEN 1024u                                     /* each comb's line, in rev_comb: down to ~43 Hz */
_Static_assert(sizeof rev_comb / 2u >= 4u * RS_LEN, "RESO in ROOM's buffers");
/* (JIANT 0.6.5) RESO's two knobs of its own, in the slots of PRE and DAMP (no pre-delay, a fixed tone on RESO):
 * PITCH (G_RPRE 0..14) the chord that many steps of the scale up; FOLW (G_RDAMP 0..6) OFF / T1..T6: the chord built on
 * the lowest note that track sounds (held after it stops), so it moves with the sequence. The strings glide there */
static uint32_t reso_pitch(void) { return song.g[G_RTYPE] == 3 ? (uint32_t)clamp(song.g[G_RPRE], 0, 14) : 0u; }
static uint32_t reso_folw(void) { return GFX(GF_RDAMP) >= 1 && GFX(GF_RDAMP) <= 6 ? (uint32_t)GFX(GF_RDAMP) : 0u; }
/* RESO's block: the chord (ROOT, SCALE, PITCH, FOLW) into the strings' periods, gliding (per[]) */
static void reso_block(uint32_t *per)
{
    const track_t *t = &trk[0];
    uint32_t k, mask, s, fol = reso_folw(), up = reso_pitch();
    int32_t note[4], deg = 0, nn;
    for (k = 0; k < NTRK; k++)                           /* the song's scale: the first melodic track's (they share it) */
        if (ENGINES[eng_idx(trk[k].eng_req)] != &ENG_DRUM) { t = &trk[k]; break; }
    mask = scale_mask(t) & 0xFFFu;
    if (!mask) mask = 0xFFFu;
    nn = 48 + t->p[P_ROOT];
    if (fol) {                                           /* FOLW: the lowest note the track sounds */
        const track_t *ft = &trk[fol - 1u];
        uint32_t lo = 0xFFu;
        for (k = 0; k < NVOICE; k++)
            if (ft->v[k].active && ft->v[k].gate && ft->v[k].note < lo)
                lo = ft->v[k].note;
        if (lo != 0xFFu)
            fx.rs_root = (uint8_t)(lo + 1u);
        if (fx.rs_root) {
            nn = 48 + (int32_t)(fx.rs_root - 1u) % 12;          /* (its pitch class from C3, down onto the scale) */
            for (k = 0; k < 12u && !((mask >> (uint32_t)((nn - t->p[P_ROOT] + 120) % 12)) & 1u); k++)
                nn--;
        }
    }
    for (k = 0; k < up; nn++)                            /* PITCH: that many steps of the scale up */
        if ((mask >> (uint32_t)((nn + 1 - t->p[P_ROOT] + 120) % 12)) & 1u)
            k++;
    for (k = 0, s = 0; k < 4u && s < 48u; s++, nn++)     /* the I, III, V, VII from there up */
        if ((mask >> (uint32_t)((nn - t->p[P_ROOT] + 120) % 12)) & 1u) {
            if (deg % 2 == 0)
                note[k++] = nn;
            deg++;
        }
    for (; k < 4u; k++) note[k] = note[k - 1] + 12;
    if (song.g[G_RMOD] > 64) { note[2] += 12; note[3] += 12; }   /* MOD: the voicing open */
    for (k = 0; k < 4u; k++) {
        uint32_t inc = pitch_inc((uint32_t)clamp(note[k] * 16, 0, 2047));
        per[k] = 0xFFFFFFFFu / ((inc >> 8) | 1u);          /* the period, Q8 */
        if (per[k] > (RS_LEN - 2u) << 8) per[k] = (RS_LEN - 2u) << 8;
        if (!fx.rs_per[k])
            fx.rs_per[k] = per[k];
        fx.rs_per[k] += (uint32_t)(((int32_t)per[k] - (int32_t)fx.rs_per[k]) / (192 / (int32_t)CTL));   /* (a glide, ~6 blocks of 32) */
        per[k] = fx.rs_per[k];
    }
}
static __attribute__((noinline)) void rev_reso(const int32_t *rev_in, int32_t *out, uint32_t n)
{
    uint32_t i, k, per[4];
    int32_t sz = GFX(GF_RSIZE), dk = 32767 - 60 * 200;
    int32_t fb = sz <= 100 ? 26000 + sz * 52 : clamp(31200 + (sz - 100) * 58, 0, 32740);   /* (0.5.1: the top of SIZE
                                                         * rings on for tens of seconds: 0.9992 at 127, was 0.995) */
    reso_block(per);
    for (i = 0; i < n; i++) {
        int32_t in = mulq15(rev_in[i], 3600), a = 0;
        for (k = 0; k < 4u; k++) {
            int16_t *c = rev_comb + k * RS_LEN;
            uint32_t d = per[k] >> 8, f = per[k] & 255u;
            int32_t x0 = c[(fx.rs_w - d) & (RS_LEN - 1u)], x1 = c[(fx.rs_w - d - 1u) & (RS_LEN - 1u)];
            int32_t o = x0 + (((x1 - x0) * (int32_t)f) >> 8);
            fx.rs_lp[k] = o + mulq15(fx.rs_lp[k] - o, 32767 - dk);
            c[fx.rs_w & (RS_LEN - 1u)] = (int16_t)clamp(in + mulq15(fx.rs_lp[k], fb), -32768, 32767);
            a += o;
        }
        fx.rs_w++;
        out[i] += a;
    }
}
#define CL_N 12u                                         /* (its line, CL_LEN: rev_x, at the top) */
#define CL_WMAX 320                                      /* (p1, main 0.9.14 / 0.9.16) the grains' windows summed: 1.25
                                                         * grains' worth at most (rev_cloud) */
#define CL_BACK (CL_LEN - 6000u - 1024u)                 /* .. the farthest back a grain may start (cl_spawn) */
/* (p1, main 0.9.14) CLOUD's line written through a soft knee: linear to -2.5 dBFS (bit for bit as before there), then
 * tanh up to ~-0.1 dB: a hot send rounds off like tape, never a hard clamp in the loop */
static inline int32_t rv_knee(int32_t x)
{
    int32_t a = x < 0 ? -x : x;
    if (a <= 24576)
        return x;
    a = 24576 + (softclip(clamp(a - 24576, 0, 16384) * 4) >> 2);
    return x < 0 ? -a : a;
}
static struct { uint32_t pos, inc, wk; uint16_t len, age; int16_t pl, pr; } cl_g[CL_N];   /* (V10.7.58: wk, the window's
                                                         * slope, 512 / len Q16: drawn at its birth, no divide a sample) */
static uint16_t cl_act;                                  /* (engopt) bit k: grain k sounding (its len not 0) */
static uint32_t cl_rand(void) { fx.cl_rng = fx.cl_rng * 1664525u + 1013904223u; return fx.cl_rng >> 8; }
/* CLOUD (G_RTYPE 4, JIANT 0.5, made wet in 0.5.1): a granular wash. The input and the cloud's own tail fed back
 * (SIZE: the tail ~0.09, the grains ~0.43: the wash builds on itself) are written at half rate into a 0.74 s line;
 * up to 12 overlapping
 * grains (RATE: their density; 45 .. 140 ms long, triangle windows) read it from behind the write (FM V10.8.36:
 * near it or 1 .. 3 sixteenths back, cl_spawn; the send into the network straight too), MOD of
 * them an octave up, down or a fifth up; each grain panned at random (WIDE: how far, left and right). The grains go
 * through ROOM's network (SIZE its decay, DAMP its tone; MOD chorusing it, WIDE its combs apart): the grains are not
 * heard dry, they bloom into a tail around the sound. SIZE full freezes the line (the cloud holds) */
/* a grain born (the scheduler's sample came): the next drawn, the first slot free takes its place, pitch, length and
 * pan (its random numbers drawn whether a slot is free or not: the sequence is the clock's) */
static void cl_spawn(int32_t gap, int32_t wd, uint32_t ar)
{
    static const uint32_t PITCH[4] = {65536u, 131072u, 32768u, 98184u};   /* x1, an octave up, down, a fifth up (Q16) */
    uint32_t k, cap = load_tight ? CL_N / 2u : CL_N;    /* (0.6.16: the load budget: half the grains) */
    fx.cl_next = gap / 2 + (int32_t)(cl_rand() % (uint32_t)gap);
    for (k = 0; k < cap && cl_g[k].len; k++) {}
    if (k < cap) {
        uint32_t pk = cl_rand() % 100u < (uint32_t)song.g[G_RMOD] * 3u / 4u ? 1u + cl_rand() % 3u : 0u;
        int32_t pan = (int32_t)(cl_rand() % 257u) - 128;   /* -128 .. 128, times WIDE */
        pan = pan * wd >> 7;
        uint32_t inc = (uint32_t)(umul64(PITCH[pk] >> 1, ar) >> 16), back;
        cl_g[k].len = (uint16_t)(2000u + cl_rand() % 4200u);
        if (inc > 32768u && (uint32_t)(umul64(cl_g[k].len, inc - 32768u) >> 16) > CL_BACK)   /* (p1, main 0.9.14) AIR up: */
            cl_g[k].len = (uint16_t)((CL_BACK << 16) / (inc - 32768u));   /* shorter, so that it fits behind the write
                                                         * head (past CL_BACK the span below went negative: grains read
                                                         * across the write, a click each) */
        back = inc > 32768u ? (uint32_t)(umul64(cl_g[k].len, inc - 32768u) >> 16) : 0u;   /* (faster than
                                                         * the line is written: started that much further back) */
        {   /* (FM V10.8.36, the owner: "always late, a strange delay") where it reads from: near the write head half
             * the time (the cloud starts with the note), else 1, 2 or 3 sixteenths of the tempo behind it (the repeats
             * on the grid, not anywhere in the last 0.47 s) */
            uint32_t r = cl_rand(), q = r & 7u, off = 48u + back + ((r >> 3) & 127u);
            off += ((q * q) >> 4) * (beat_real() >> 3);   /* 0 0 0 0 1 1 2 3 sixteenths (the line at half rate) */
            if (off > CL_LEN - 6000u) off = 48u + back;
            cl_g[k].pos = ((fx.cl_w >> 1) - off) << 16;
        }
        cl_g[k].inc = inc + (cl_rand() % 129u) - 64u;   /* (the line at half rate; each grain
                                                         * a few cents off: a chorused shimmer, not one pitch) */
        cl_g[k].age = 0;
        cl_g[k].wk = (512u << 16) / cl_g[k].len;
        cl_act = (uint16_t)(cl_act | 1u << k);
        cl_g[k].pl = (int16_t)(128 - pan);               /* (0 .. 256: 128 the centre) */
        cl_g[k].pr = (int16_t)(128 + pan);
    }
}
static void cl_age(void)                                 /* the grains two samples on (after their reads) */
{
    uint32_t m, k;
    for (m = cl_act; m; m &= m - 1u) {
        k = 31u - (uint32_t)__builtin_clz(m & (0u - m));
        cl_g[k].pos += cl_g[k].inc << 1;
        cl_g[k].age = (uint16_t)(cl_g[k].age + 2u);
        if (cl_g[k].age >= cl_g[k].len) { cl_g[k].len = 0; cl_act = (uint16_t)(cl_act & ~(1u << k)); }
    }
}
/* CLOUD at rest (room_used clear, no input): its line's clock, the scheduler (and its random numbers), the grains'
 * ages, the network's clocks: everything that moves with no sound, nothing read or summed (all of it exactly 0) */
static void cloud_clock(uint32_t n)
{
    uint32_t i, freeze = GFX(GF_RSIZE) >= 127 && fx.cl_fill >= 32768u, ar = semi_q16(rev_air());
    int32_t gap = 1700 - song.g[G_RRATE] * 11, wd = song.g[G_RWIDE];
    for (i = 0; i < n; i++) {
        if (!freeze) {
            fx.cl_w++;
            if (fx.cl_fill && fx.cl_fill < 32768u) fx.cl_fill++;   /* (as rev_cloud's: a silent sample counts once
                                                         * sound came) */
        }
        if (--fx.cl_next <= 0)
            cl_spawn(gap, wd, ar);
        if (!(i & 1u))
            cl_age();
    }
    ROOM_CLOCK(n);
}
static __attribute__((noinline)) void rev_cloud(const int32_t *rev_in, int32_t *out, uint32_t n)
{
    uint32_t i, k, freeze = GFX(GF_RSIZE) >= 127 && fx.cl_fill >= 32768u;   /* (p1, main 0.9.16: a FREEZE of a
                                                         * cleared line held silence, "CLOUD off at SIZE 100 %"; now the
                                                         * line first takes a line's worth of sound, ~0.74 s, then holds) */
    int32_t gap = 1700 - song.g[G_RRATE] * 11, dk = 32767 - GFX(GF_RDAMP) * 220, wd = song.g[G_RWIDE], air = rev_air();
    uint32_t ar = semi_q16(air);                         /* (0.6.12) AIR: the grains up / down, the tone with them */
    if (air < 0) dk = clamp(dk + air * 1100, 1500, 32767);
    int32_t fb = 0, fg = GFX(GF_RSIZE) * 110, g[CTL], t[CTL];   /* (0.6.14: the tail no more back into the line, was
                                                         * SIZE x24: past SIZE ~80 the loop rang on for ever, any share
                                                         * of it sustained; now it dies out: ~5 s at 110, at 126 a
                                                         * faint wash for long, nearly the FREEZE; Q15: the grains,
                                                         * ~0.43, back into the line) */
    for (i = 0; i < n; i++) {
        int32_t l = 0, r = 0, m;
        if (!freeze) {                                   /* the line: the input and the tail, two samples into one */
            int32_t x = (rev_in[i] >> 1) + mulq15(shim_fb[i], fb) + mulq15(fx.cl_lp, fg);
            fx.cl_dc += ((x << 8) - fx.cl_dc) >> 9;      /* (p1, main 0.9.14) a low cut (~14 Hz, Q8) in the loop: ROOM's */
            x -= (fx.cl_dc + 128) >> 8;                  /* floors gave it a DC that went round for ever */
            if (fx.cl_w & 1u)
                cloud_buf[(fx.cl_w >> 1) & (CL_LEN - 1u)] = (int16_t)rv_knee((fx.cl_half + x) >> 1);
            else
                fx.cl_half = x;
            fx.cl_w++;
            if (fx.cl_fill < 32768u && (fx.cl_fill || x)) fx.cl_fill++;
        }
        if (--fx.cl_next <= 0)                           /* a grain is born, in the first one free */
            cl_spawn(gap, wd, ar);
        if (!(i & 1u)) {                                 /* (0.6.12) the grains every other sample, as the line is
                                                         * written (half rate): half the work; in between, the two
                                                         * averaged (a linear step, half a sample late) */
            int32_t gl = 0, gr = 0, ws = 0;
            uint32_t gm;
            for (gm = cl_act; gm; gm &= gm - 1u) {       /* (engopt) each grain sounding read and aged in one pass */
                uint32_t L;
                k = 31u - (uint32_t)__builtin_clz(gm & (0u - gm));
                L = cl_g[k].len;
                {
                    uint32_t q = cl_g[k].pos, p = q >> 16, f = (q >> 8) & 255u, a = cl_g[k].age;
                    int32_t x0 = cloud_buf[p & (CL_LEN - 1u)], x1 = cloud_buf[(p + 1u) & (CL_LEN - 1u)];
                    int32_t x = x0 + (((x1 - x0) * (int32_t)f) >> 8), w = (int32_t)(((a < L - a ? a : L - a) * cl_g[k].wk) >> 16);
                    x = (x * w) >> 8;
                    ws += w;
                    gl += (x * cl_g[k].pl) >> 7;
                    gr += (x * cl_g[k].pr) >> 7;
                    cl_g[k].pos = q + (cl_g[k].inc << 1);
                    a += 2u;
                    cl_g[k].age = (uint16_t)a;
                    if ((uint16_t)a >= L) { cl_g[k].len = 0; cl_act = (uint16_t)(cl_act & ~(1u << k)); }
                }
            }
            if (ws > CL_WMAX) {                          /* (p1, main 0.9.14 / 0.9.16) the overlap at most CL_WMAX / 256 */
                int32_t q = (CL_WMAX << 11) / ws;        /* grains' worth: the windows' sum grows with RATE (up to 12), */
                gl = (gl * q) >> 11;                     /* and x SIZE's feedback (0.43) the loop's gain passed 1 from */
                gr = (gr * q) >> 11;                     /* RATE ~90: the line ran away into its clamps, the crackle */
            }
            l = (gl + fx.cl_gl) >> 1;
            r = (gr + fx.cl_gr) >> 1;
            fx.cl_gl = gl;
            fx.cl_gr = gr;
        } else {
            l = fx.cl_gl;
            r = fx.cl_gr;
        }
        m = (l + r) >> 1;
        fx.cl_lp = m + mulq15(fx.cl_lp - m, 32767 - dk);
        g[i] = fx.cl_lp;                                 /* (into the network; p1, main 0.9.14: at half the level it
                                                         * was, x2 at its output: 6 dB more room before ROOM's lines bend) */
        if (air > 0)                                     /* (AIR up: the grains' highs lifted) */
            g[i] += sdiv3(sdiv8((m - fx.cl_lp) * air));   /* (/ 24: a product, not the divide a sample) */
        g[i] += rev_in[i] >> 3;                          /* (FM V10.8.36) the send straight into the network too: the
                                                         * bloom starts with the note, the grains come into it */
        t[i] = 0;
        if (wd) {                                        /* the grains' own place, left and right (a side) */
            int32_t sd = ((l - r) * wd) >> 9;
            fx_sl[i] += sd;
        }
    }
    rev_room(g, t, n, wd * 2);                           /* (its side x2 as well: the network at half the level) */
    for (i = 0; i < n; i++) {
        out[i] += t[i] * 2 + ((g[i] - (rev_in[i] >> 3)) >> 1);   /* the bloom (FM V10.8.36: x2, was x3, the send in it
                                                         * too), the grains themselves under it (without the send) */
        shim_fb[i] = t[i];                               /* (the tail into the line, next block) */
    }
}
/* (cpu5) the reverb's certificate held (room_used clear) and nothing in this block: its clocks on, nothing rendered
 * (its output is exactly 0, its states stay 0: see room_clock). Returns 0 with the certificate gone */
static __attribute__((noinline)) int rev_idle(uint32_t ty, const int32_t *rev_in, uint32_t n)
{
    uint32_t i, per[4];
    if (room_used) return 0;
    for (i = 0; i < n; i++) if (rev_in[i]) { room_used = 1; return 0; }
    switch (ty) {
    case 1:                                             /* SPRING: SIZE's glide, the wobble, the loop's write index */
        spring_block();
        fx.sp_w = (uint16_t)(fx.sp_w + n);
        break;
    case 2:                                             /* SHIMMER: ROOM's clocks, its grains' phase, its line's */
        ROOM_CLOCK(n);
        fx.sh_ph += (uint32_t)((int32_t)semi_q16(clamp(12 + rev_air(), -12, 24)) - 65536) * n;
        fx.sh_w += n;
        break;
    case 3:                                             /* RESO: the chord's glide, the strings' write index */
        reso_block(per);
        fx.rs_w = (uint16_t)(fx.rs_w + n);
        break;
    case 4:
        cloud_clock(n);
        break;
    default:
        ROOM_CLOCK(n);
        break;
    }
    return 1;
}
/* the model ty's block into out */
static void rev_run(uint32_t ty, const int32_t *rev_in, int32_t *out, uint32_t n)
{
    if (!room_used && rev_idle(ty, rev_in, n))          /* (devcpu2: its certificate tested here, rev_idle in the flash) */
        return;
    switch (ty) {
    case 1:
        rev_spring(rev_in, out, n);
        if (song.g[G_RWIDE]) {                          /* (V10.7.56: from flash, through a register: the reach) */
            void (*f)(uint32_t, int32_t) = rev_spring_side;
            FM1_OPAQUE(f);
            f(n, song.g[G_RWIDE]);
        }
        break;
    case 2: rev_shimmer(rev_in, out, n); break;
    case 3: rev_reso(rev_in, out, n); break;
    case 4: rev_cloud(rev_in, out, n); break;
    default:
        rev_room(rev_in, out, n, song.g[G_RWIDE]);
        break;
    }
}

/* the reverb's buffers and states to silence (the model changed), but for the models' own lines (rev_x) */
static void rev_state_clear(void)
{
    uint32_t i;
    room_used = 0;
    for (i = 0; i < sizeof rev_comb / 2u; i++)
        rev_comb[i] = 0;
    for (i = 0; i < sizeof rev_u.ap / 2u; i++)          /* (int16: an odd count, 997 until V10.7.17, the int32 view missed one) */
        rev_u.ap[i] = 0;
    for (i = 0; i < 4u; i++)
        fx.comb_lp[i] = fx.rs_lp[i] = 0;
    fx.rvh_prev = fx.rvh_side = fx.rv_hp = 0;
    fx.sp_lp = fx.sp_hp = fx.sp_he = 0;
    for (i = 0; i < CTL; i++)                           /* (JIANT 0.5) SHIMMER's feedback, CLOUD's grains */
        shim_fb[i] = 0;
    sh_tlp = 0;
    for (i = 0; i < CL_N; i++)
        cl_g[i].len = 0;
    cl_act = 0;
    fx.cl_gl = fx.cl_gr = 0;
    fx.cl_dc = 0;
    fx.cl_fill = 0;
    fx.cl_lp = fx.cl_half = 0;                          /* (0.8.4: CLOUD's tone and odd sample too; its tone's state
                                                         * was kept, a residue back into the next CLOUD's line) */
}
/* (0.8.4) the first n samples of rev_x silenced (n a multiple of 16; four double words a pass: all of it, CLOUD's, in
 * ~7000 instructions, once in a change's block; out of line: the hot RAM code calls it) */
static __attribute__((noinline)) void rev_line_clear(uint32_t n)
{
    uint64_t *p = rev_x.d, *e = p + n / 4u;
    for (; p < e; p += 4) {
        p[0] = 0;
        p[1] = 0;
        p[2] = 0;
        p[3] = 0;
    }
}
/* (0.8.4) how much of rev_x a change from the model `from` to `to` silences: CLOUD reads all of it (what the others
 * left there, its own line from before: it was kept until 0.8.4); SHIMMER its line (as it always was); leaving
 * SHIMMER or CLOUD, the pre-delay's part, so that with any other model running it holds the pre-delay's own line or
 * silence (RESO writes none of it: after CLOUD -> RESO -> ROOM the pre-delay finds nothing of CLOUD's); between
 * ROOM, SPRING and RESO nothing, the pre-delay's line runs on as it always has */
static uint32_t rev_line_dirty(uint32_t from, uint32_t to)
{
    return to == 4u ? CL_LEN : to == 2u ? SH_LEN : from == 2u || from == 4u ? RPRE_LEN : 0u;
}
/* every buffer and state of the reverb silenced (fx_trip, the tests) */
static void rev_clear(void)
{
    rev_state_clear();
    rev_line_clear(CL_LEN);
}

/* (BYTE 0.16) a light limiter on every part, the engine's output before its LEVEL and effects: no part louder than
 * -3 dB of full scale, whatever its engine. The block's peak sets the gain (one division a block, not a sample), the
 * gain ramped across the block from the last one (no step, no click); it falls at once and rises back in ~100 ms */
#define PL_TH 23197                                     /* (-3 dBFS) */
static int32_t pl_g[NTRK];                              /* Q15; 0 = never limited (full) */
static void part_limit(uint32_t ti, int32_t *b, uint32_t n)
{
    int32_t pk = 0, g0 = pl_g[ti] ? pl_g[ti] : 32767, g1;
    for (uint32_t i = 0; i < n; i++) {
        int32_t a = b[i] < 0 ? -b[i] : b[i];
        if (a > pk) pk = a;
    }
    g1 = g0 + ((32767 - g0) >> 7);                      /* (the release: 1/128 a block, ~100 ms) */
    if (32767 - g1 < 128) g1 = 32767;                   /* (back at unity: the gain's loop off again; the >> 7 never got there) */
    if (pk > PL_TH) {
        int32_t gd = (int32_t)(((uint32_t)PL_TH << 15) / (uint32_t)pk);
        if (gd < g1) g1 = gd;
    }
    pl_g[ti] = g1;
    if (g0 >= 32767 && g1 >= 32767) return;              /* (under the threshold: nothing to do) */
    int32_t dg = (g1 - g0) / (int32_t)(n ? n : 1u), g = g0;
    for (uint32_t i = 0; i < n; i++) {
        g += dg;
        b[i] = (int32_t)(((int64_t)b[i] * g) >> 15);
    }
}
static int32_t part_buf[CTL];                            /* a part's block (mix_part); the fade of a model change */
static int32_t c1_buf[CTL];                              /* (0.6.71) the second core's part_buf (mix_part) */

/* (0.5.1) the chorus ensemble: three taps of buf (written at w), the LFO phase ph a third apart each, base delays
 * 300 / 420 / 540 samples plus the sweep (depth Q8); returns the middle (Q15 x2 at unity), *sd the left - right */
static inline int32_t cho_tap(const int16_t *buf, uint32_t w, int32_t r)
{
    uint32_t ri = (uint32_t)r >> 8;
    int32_t f = r & 255, c0 = buf[(w - ri) & (CHO_LEN - 1u)], c1 = buf[(w - ri - 1u) & (CHO_LEN - 1u)];
    return c0 + (((c1 - c0) * f) >> 8);
}
/* (0.9.9-snd2, lighter) the three read points at the LFO phase ph and depth (Q14 samples), into r: the LFO is read at a
 * segment's ends only and the read points glide between (fx_buses): a segment 64 samples below RATE 64, 16 below 96, 8
 * below 120, 4 above (the fast, deep sweeps bend most between two points): three sines a segment, not three a sample.
 * Against the old (a saw through it): -63 dB at the default, about -58 at RATE 80 .. 100, -50 at the fastest and deepest
 * (a 40 Hz sweep of 17 ms: an FM, not a chorus) (tests/delay_test.c test_chorus) */
static __attribute__((noinline)) void cho_lfo(uint32_t ph, int32_t depth, int32_t *r)   /* (out of the RAM code) */
{
    r[0] = ((300 << 8) + ((osc_sine(ph) + 32768) * depth >> 8)) << 6;   /* (Q14: the glide's step exact enough) */
    r[1] = ((420 << 8) + ((osc_sine(ph + 0x55555555u) + 32768) * depth >> 8)) << 6;
    r[2] = ((540 << 8) + ((osc_sine(ph + 0xAAAAAAAAu) + 32768) * depth >> 8)) << 6;
}
static inline int32_t cho_ens(const int16_t *buf, uint32_t w, const int32_t *r, int32_t *sd, int32_t wa, int32_t wo)
{
    int32_t a = cho_tap(buf, w, r[0] >> 6), b = cho_tap(buf, w, r[1] >> 6), c = cho_tap(buf, w, r[2] >> 6);
    *sd = a - b;
    return (a * wa + (b + c) * wo) >> 15;               /* (x2 / 3 each: the sum at x2, as the one tap was; FM V10.8.36:
                                                         * wo the other two's share, wa the first's (65535 - 2 wo): 21845
                                                         * each the ensemble, bit for bit; wo 0 (MIX 100) the first tap
                                                         * alone: one voice, a vibrato) */
}

/* process the three buses for one block; sends in, wet stereo-equal out */
/* (0.6.14) the buses' gate: their feedback (the delay's low-pass, ROOM's combs, CLOUD's grains) rounds to a small
 * signal that never reaches 0 (a limit cycle, ~-55 dB, the CLIP's drive lifting it into a hiss with nothing playing).
 * Nothing sent to them for 1.5 s and their output that small: faded to 0 in ~25 ms; anything sent opens it at once (the
 * residue is all it hides). CLOUD's FREEZE (SIZE 127) is meant to hold: never gated */
#define FXG_QUIET ((uint32_t)FS * 3u / 2u / CTL)
#define FXG_FLOOR 64
#define FXG_QUIET2 ((uint32_t)FS * 4u / CTL)         /* (and after 4 s, a residue up to ~-36 dB: RESO's strings, a
                                                       * pitched delay's; after 8 s, ~-30 dB: CLOUD's grains) */
#define FXG_FLOOR2 512
#define FXG_QUIET3 ((uint32_t)FS * 8u / CTL)
#define FXG_FLOOR3 1024
static uint32_t fxg_quiet;
static int32_t fxg_dpk;                              /* (0.6.89) the delay line's peak this block (fx_buses) */
static int32_t fxg_g = 32767;
/* (0.8.4) TIME past the quiet's 1.5 s (blocks, else 0), FEEDBK not 0; the blocks since something was sent or a repeat
 * over the floor went round the loop again: while that is within TIME, an echo is still to come back, the gate stays
 * open (a long delay's repeats come back at their level, not faded in after the gap). TIME up to 1.5 s as before */
static uint32_t fxg_hold, fxg_dact;
#define FXG_STEP (1024 * (int32_t)CTL / 32)          /* (ctl64) the gate's step a block: 1024 of 32767 a block of 32 (~25 ms) */
static uint8_t fxg_fb, fxg_dly;                      /* .. FEEDBK not 0; the delay's level over the floor (fx_rest) */
static void fx_gate(int32_t *wet, uint32_t n)
{
    int32_t pk = 0, g0 = fxg_g, d;
    uint32_t i, q;
    for (i = 0; i < n; i++) {
        int32_t a = wet[i] < 0 ? -wet[i] : wet[i];
        if (a > pk) pk = a;
    }
    int dly = fxg_dpk >= FXG_FLOOR && !fx.gr_on;       /* (0.6.89) a plain delay's tail still there: only the first floor
                                                         * (its residue: the loop's DC block keeps it under it); the
                                                         * higher ones cut a long FEEDBK tail off at 4 or 8 s */
    fxg_dly = (uint8_t)dly;
    fxg_dact = !fxg_quiet || (dly && fxg_fb) ? 0u : fxg_dact < 0xFFFFFFu ? fxg_dact + 1u : fxg_dact;
    q = fxg_hold && fxg_dact <= fxg_hold ? 0u : fxg_quiet;
    fxg_dpk = 0;
    if (((q > FXG_QUIET && pk < FXG_FLOOR) || (!dly && q > FXG_QUIET2 && pk < FXG_FLOOR2) ||
         (!dly && q > FXG_QUIET3 && pk < FXG_FLOOR3)) &&
        !(song.g[G_RTYPE] == 4 && GFX(GF_RSIZE) >= 127))
        fxg_g = g0 > FXG_STEP ? g0 - FXG_STEP : 0;
    else if (g0 < 32767 && (g0 > 0 || fxg_quiet == 0u || dly))   /* (0.6.89: or the delay growing by itself) */   /* (0.6.19) closing and the residue swells again (a pitched
                                                         * delay's feedback): back up as it went down, ~25 ms (it
                                                         * snapped open: a click); */
        fxg_g = g0 < 32767 - (fxg_quiet ? FXG_STEP : 4 * FXG_STEP) ? g0 + (fxg_quiet ? FXG_STEP : 4 * FXG_STEP) : 32767;
    else if (g0 == 0 && !(song.g[G_RTYPE] == 4 && GFX(GF_RSIZE) >= 127))   /* .. closed: it stays closed until
                                                         * something is sent (CLOUD's FREEZE: open) */
        fxg_g = 0;                                      /* (something sent: the branch above opens it) */
    else
        fxg_g = 32767;
    if (g0 == 32767 && fxg_g == 32767)
        return;
    d = (fxg_g - g0) / (int32_t)n;
    for (i = 0; i < n; i++, g0 += d)
        wet[i] = mulq15(wet[i], g0);
}
/* (0.8.4) the long delay, lighter: past what the line holds at the full rate, it runs at half the rate (up to twice
 * as long), past that at a quarter (four times), as CLOUD's line and the reverb's pre-delay do at half rate. The input
 * goes down through a half-band decimator (one stage a halving), the whole loop (the reads, MOD, the GRAIN, the
 * feedback, TONE) runs at the line's rate, and its output comes back up through the same half-band as an
 * interpolator: once each way, not every repeat, so the repeats stay copies of the first. The half-band: 55 taps,
 * 14 distinct (the even ones 0, the middle 1/2; Parks-McClellan, pass band to 9.2 kHz): down and up again flat within
 * 0.1 dB to 9.5 kHz at half rate (-1 dB 10 kHz, -3 dB 10.4 kHz), every alias and image of what is below 9.2 kHz
 * under -70 dB (the stop band from 12.85 kHz); at a quarter rate the same again, half as high (4.7 / 5 / 5.2 kHz):
 * the long ones darker, as a tape's or a BBD's. Its taps Q14, the odd ones summing to exactly 1/2 (DC through both
 * ways exact: a held repeat stays held). Cost: 14 multiplies an output each way (symmetric pairs), the loop's own
 * work / R. The first echo ~1.2 ms (half) / ~3.7 ms (quarter) late (the filters' delay), the repeats TIME apart
 * exactly. A change of the rate (TIME, the tempo, PING across a boundary) fades the
 * delay out over DSW_FADE samples, clears the line (a 32 KB chunk a block, as rev_line_clear) and starts it again
 * with the input faded in: a gap, never a click */
#define HB_N 14u                                         /* the taps' distinct values (offsets 1, 3 .. 27 from the middle) */
#define HB_H (2u * HB_N)                                 /* the history: the even-offset samples (+ the middle's, odd) */
static const int16_t HB_Q[HB_N] = {5194, -1675, 940, -607, 412, -283, 193, -129, 83, -51, 30, -16, 8, -3};   /* (sum 4096) */
/* (BYTE relief, RL_DLY) the overload's: 7 taps a side (Kaiser 7, the same middle: no step in time), flat to 7 kHz,
 * what folds -68 dB from 15 kHz (at a quarter rate half as high); sum 4096 (DC exact) */
static const int16_t HB_Q7[7] = {5117, -1460, 635, -271, 98, -25, 2};
typedef struct { int32_t e[2u * HB_H], o[2u * HB_N]; uint8_t ep, op, ph; } hbd_t;   /* (each line twice: no wrap) */
typedef struct { int32_t u[2u * HB_H]; uint8_t p; } hbi_t;
static struct {
    hbd_t d[2];                                          /* the decimator's stages: FS -> FS/2, FS/2 -> FS/4 */
    hbi_t ix[2], ir[2];                                  /* the interpolator's (the left / mid echo, the right): [1] first */
    int32_t ox[4], orr[4];                               /* the last step's output, R samples at FS */
    uint8_t k;                                           /* .. the next of them */
    uint8_t st;                                          /* .. the right echo apart (else ir idle: the left's copied) */
} dlo __attribute__((section(".pool"), aligned(4)));
static int32_t dlo_x[CTL] __attribute__((section(".pool"), aligned(4)));    /* dly_lo's block: the left / mid echo, */
static int32_t dlo_xr[CTL] __attribute__((section(".pool"), aligned(4)));   /* .. the right */
#define DSW_LOG2 7u
#define DSW_FADE (1u << DSW_LOG2)                        /* a rate change's fade out (and the input's in): 2.9 ms */
#define DLY_CLR 16384u                                   /* .. the line cleared 32 KB a block */
static inline int32_t hb_sum(const int32_t *h, const int16_t *q, uint32_t nq)   /* h[0] the newest: the pairs about
                                                         * the middle (lag 13.5); q, nq: HB_Q's 14 (BYTE relief, RL_DLY:
                                                         * HB_Q7's 7; dly_lo's block chooses) */
{
    int32_t a = 0;
    uint32_t k;
    for (k = 0; k < nq; k++)
        a += q[k] * (h[HB_N - 1u - k] + h[HB_N + k]);
    return a;
}
static __attribute__((noinline)) int hb_dec(hbd_t *s, int32_t x, int32_t *y, const int16_t *q, uint32_t nq)   /* an FS sample in; every other one a sample out */
{
    if (s->ph) {                                         /* (odd: the middle tap's line) */
        s->op = (uint8_t)(s->op ? s->op - 1u : HB_N - 1u);
        s->o[s->op] = s->o[s->op + HB_N] = x;
        s->ph = 0;
        return 0;
    }
    s->ep = (uint8_t)(s->ep ? s->ep - 1u : HB_H - 1u);
    s->e[s->ep] = s->e[s->ep + HB_H] = x;
    s->ph = 1;
    *y = (hb_sum(s->e + s->ep, q, nq) + s->o[s->op + HB_N - 1u] * 8192 + 8192) >> 14;
    return 1;
}
static __attribute__((noinline)) void hb_int(hbi_t *s, int32_t u, int32_t *y0, int32_t *y1, const int16_t *q, uint32_t nq)   /* a sample in, two out (x2 the rate) */
{
    s->p = (uint8_t)(s->p ? s->p - 1u : HB_H - 1u);
    s->u[s->p] = s->u[s->p + HB_H] = u;
    *y0 = (hb_sum(s->u + s->p, q, nq) + 4096) >> 13;
    *y1 = s->u[s->p + HB_N - 1u];
}
static inline int32_t dly_rd_sh(uint32_t d, int32_t m, uint32_t sh)   /* d (+ m, Q8) FS samples back, the line at FS >> sh */
{
    return dly_rd_q(dly_buf, fx.dly_w, ((int32_t)(d << 8) + m) >> sh);
}
/* the rate a read need (FS samples) back takes: the lowest shift it fits; toward a higher rate only once it is 1/32 inside
 * that one's reach (a tempo from an external clock wavering at a boundary: not a restart each beat) */
static uint32_t dly_stage(uint32_t need, uint32_t cur)
{
    uint32_t s = need <= DLY_SPAN(0u) ? 0u : need <= DLY_SPAN(1u) ? 1u : 2u;
    if (s == 0u && cur > 0u && need > DLY_SPAN(0u) - (DLY_SPAN(0u) >> 5))
        s = 1u;
    if (s == 1u && cur > 1u && need > DLY_SPAN(1u) - (DLY_SPAN(1u) >> 5))
        s = 2u;
    return s;
}
static void dly_lo_reset(void)
{
    memset(&dlo, 0, sizeof dlo);
    fx.dly_hp = fx.dly_lp = fx.dt1 = fx.dt2 = 0;
    fx.dl_xf = fx.dr_xf = 0;
}
static __attribute__((noinline)) void dly_line_clear(uint32_t from, uint32_t n)
{
    uint64_t *p = dly_u.d + from / 4u, *e = p + n / 4u;
    for (; p < e; p += 4) {
        p[0] = 0;
        p[1] = 0;
        p[2] = 0;
        p[3] = 0;
    }
}
typedef struct { int32_t fb, fb2, hk, dig, dton, png, wd, dg, dgi; tone_t tn; dband_t db; } dlyk_t;   /* the block's settings (fx_buses) */
/* the delay's block, when not plain at the full rate (fx_buses: dly_lo_on): into dx (the left / mid echo) and dxr (the
 * right), FS; as the full-rate loop in fx_buses, step for step (at FS: the same arithmetic) */
static __attribute__((noinline)) void dly_lo(const int32_t *dly_in, int32_t *dx, int32_t *dxr, uint32_t n,
                                             const dlyk_t *k, int32_t wm, int32_t dwm)
{
    uint32_t i, j, sh = fx.dr_sh, r = 1u << sh;
    uint32_t nq = load_rl >= RL_DLY ? 7u : HB_N;         /* (BYTE relief: the half-bands' taps) */
    const int16_t *hq = nq == HB_N ? HB_Q : HB_Q7;
    if (fx.dsw == 2u) {                                  /* (the line being cleared: silence) */
        for (i = 0; i < n; i++)
            dx[i] = dxr[i] = 0;
        return;
    }
    for (i = 0; i < n; i++) {
        int32_t u = clamp(dly_in[i] >> 1, -65535, 65535), x, xr;
        int ok = 1;
        if (fx.dsw == 2u) {                              /* (faded out within this block) */
            dx[i] = dxr[i] = 0;
            continue;
        }
        wm += dwm;
        if (fx.din_g) {                                  /* (a new line: the input faded in) */
            u = (u * (int32_t)(DSW_FADE - fx.din_g)) >> DSW_LOG2;
            fx.din_g--;
        }
        if (sh) {
            ok = hb_dec(&dlo.d[0], u, &u, hq, nq);
            if (ok && sh > 1u)
                ok = hb_dec(&dlo.d[1], u, &u, hq, nq);
        }
        if (ok) {                                        /* a step of the loop, at the line's rate */
            int32_t lf, w;
            if (fx.gr_on || (fx.dl_xf && fx.gr_old))
                for (j = 0; j < r; j++)
                    dly_grain_adv();
            x = fx.gr_on ? dly_grain(fx.dl_now, sh) : dly_rd_sh(fx.dl_now, wm, sh);
            if (fx.dl_xf) {
                int32_t xo = fx.gr_old ? dly_grain(fx.dl_old, sh) : dly_rd_sh(fx.dl_old, wm, sh);
                x += ((xo - x) * (int32_t)fx.dl_xf) >> DXF_LOG2;
                fx.dl_xf = (uint16_t)(fx.dl_xf - r);
            }
            xr = x;
            if (k->png) {
                xr = dly_rd_sh(fx.dl_now * 2u, wm, sh);
                if (fx.dl_xf) {
                    int32_t xo = dly_rd_sh(fx.dl_old * 2u, wm, sh);
                    xr += ((xo - xr) * (int32_t)fx.dl_xf) >> DXF_LOG2;
                }
            } else if (k->wd || fx.dr_xf || fx.dr_now != fx.dl_now) {
                xr = dly_rd_sh(fx.dr_now, wm, sh);
                if (fx.dr_xf) {
                    int32_t xo = dly_rd_sh(fx.dr_old, wm, sh);
                    xr += ((xo - xr) * (int32_t)fx.dr_xf) >> DXF_LOG2;
                    fx.dr_xf = (uint16_t)(fx.dr_xf - r);
                }
            }
            fx.dly_lp = x;
            { int32_t ax = x < 0 ? -x : x; if (ax > fxg_dpk) fxg_dpk = ax; }
            if (k->png) {
                int32_t ax = xr < 0 ? -xr : xr; if (ax > fxg_dpk) fxg_dpk = ax;
            }
            lf = k->png ? xr : x;
            fx.dly_hp += (((lf << 8) - fx.dly_hp) * k->hk + 16384) >> 15;
            lf -= (fx.dly_hp + 128) >> 8;
            if (k->dton) lf = tone_run(&k->tn, lf, &fx.dt1, &fx.dt2);
            lf = clamp(lf, -32767, 32767);
            if (k->db.a) lf = dly_band(lf, &k->db);        /* (snd2) the band (THROW's) */
            if (k->dg) lf = dly_drive(lf, k->dg, k->dgi);  /* (snd2) DRIVE */
            w = u + mulq15(lf, k->png ? k->fb2 : k->fb);
            dly_buf[fx.dly_w & (DLY_LEN - 1u)] = (int16_t)(k->dig ? clamp(w, -32767, 32767) : dly_sat(w));
            fx.dly_w++;
            if (k->png)
                xr = mulq15(clamp(xr, -65535, 65535), k->fb > 32767 ? 32767 : k->fb);
            if (!sh) {
                dlo.ox[0] = x;
                dlo.orr[0] = xr;
            } else {                                     /* back up to FS */
                x = clamp(x, -65535, 65535);
                xr = clamp(xr, -65535, 65535);
                int st = xr != x || k->png || k->wd || fx.dr_xf;   /* (the right its own: interpolated too; else
                                                         * the left's, a third of the work saved) */
                if (st && !dlo.st)                       /* (the right apart again: from the left's state) */
                    memcpy(dlo.ir, dlo.ix, sizeof dlo.ir);
                dlo.st = (uint8_t)st;
                if (sh == 1u) {
                    hb_int(&dlo.ix[0], x, &dlo.ox[0], &dlo.ox[1], hq, nq);
                    if (st) hb_int(&dlo.ir[0], xr, &dlo.orr[0], &dlo.orr[1], hq, nq);
                } else {
                    int32_t a, b;
                    hb_int(&dlo.ix[1], x, &a, &b, hq, nq);
                    hb_int(&dlo.ix[0], a, &dlo.ox[0], &dlo.ox[1], hq, nq);
                    hb_int(&dlo.ix[0], b, &dlo.ox[2], &dlo.ox[3], hq, nq);
                    if (st) {
                        hb_int(&dlo.ir[1], xr, &a, &b, hq, nq);
                        hb_int(&dlo.ir[0], a, &dlo.orr[0], &dlo.orr[1], hq, nq);
                        hb_int(&dlo.ir[0], b, &dlo.orr[2], &dlo.orr[3], hq, nq);
                    }
                }
                if (!st)
                    for (j = 0; j < r; j++)
                        dlo.orr[j] = dlo.ox[j];
            }
            dlo.k = 0;
        }
        j = dlo.k < r ? dlo.k : r - 1u;
        dlo.k++;
        x = dlo.ox[j];
        xr = dlo.orr[j];
        if (fx.dsw == 1u) {                              /* (a rate change: the old line faded out) */
            x = (x * (int32_t)fx.dsw_n) >> DSW_LOG2;
            xr = (xr * (int32_t)fx.dsw_n) >> DSW_LOG2;
            if (!--fx.dsw_n)
                fx.dsw = 2;                              /* .. done: silence, the line cleared from the next block */
        }
        dx[i] = x;
        dxr[i] = xr;
    }
}

/* (0.8.4) once a block (fx_buses): the line's rate for the farthest read (PING-PONG: twice TIME; WIDE: the right
 * echo's); a change of it fades the delay out (dly_lo), clears the line a chunk a block, then starts it again at the
 * new rate. *dl, *dr: TIME and the right echo's, at most what the line holds now (MOD's drift and the taps inside it:
 * DLY_EDGE). Returns whether the block is dly_lo's (not plain at the full rate) */
static __attribute__((noinline)) int dly_rate(uint32_t *dl, uint32_t *dr, uint32_t dro, int png, int gr)
{
    static const uint8_t RN[7] = {1, 1, 2, 3, 4, 3, 2}, RD[7] = {1, 2, 3, 4, 3, 2, 1};   /* (V10.49) R TIME's ratios */
    uint32_t rt = !png && !gr ? (uint32_t)clamp(song.g[G_DRTIM], 0, 6) : 0u;
    uint32_t need = png ? *dl * 2u : rt ? (*dl * RN[rt] / RD[rt] > *dl ? *dl * RN[rt] / RD[rt] : *dl) : *dl + dro, s, span;
    int fresh = 0;
    s = dly_stage(need, fx.primed ? fx.dr_sh : 0u);
    if (!fx.primed) {
        fx.dr_sh = (uint8_t)s;
        fx.dsw = 0; fx.din_g = 0;
        memset(&dlo, 0, sizeof dlo);
    } else if (fx.dsw == 2u) {                          /* clearing: a chunk this block, the last one: the new rate */
        dly_line_clear(fx.dsw_n * DLY_CLR, DLY_CLR);
        if (++fx.dsw_n >= DLY_LEN / DLY_CLR) {
            fx.dr_sh = fx.dsw_to;                       /* (the rate asked for when the change began: TIME back
                                                         * meanwhile, hysteresis holds it there, no second gap) */
            fx.dsw = 0; fx.din_g = DSW_FADE;
            dly_lo_reset();
            fresh = 1;
        }
    } else if (!fx.dsw && s != fx.dr_sh) {
        fx.dsw = 1;
        fx.dsw_n = DSW_FADE;
        fx.dsw_to = (uint8_t)s;
    }
    span = DLY_SPAN(fx.dr_sh);
    if (png && *dl > span / 2u) *dl = span / 2u;
    if (*dl > span) *dl = span;
    *dr = rt ? *dl * RN[rt] / RD[rt] : *dl + dro;      /* (V10.49) R TIME: the right echo its own time */
    if (*dr > span) *dr = span;
    if (fresh) {                                        /* (the new line: the read points where they are, no fade) */
        fx.dl_now = *dl; fx.dr_now = *dr; fx.gr_on = (uint8_t)gr;
    }
    fxg_hold = *dl > FXG_QUIET * CTL ? *dl / CTL + 2u : 0u;
    return fx.dr_sh || fx.dsw || fx.din_g;
}
/* (0.6.81) a value's step a sample from cur toward to: a quarter of the way over the block, one at least (never past) */
static int32_t fx_glide(int32_t cur, int32_t to, uint32_t n)
{
    int32_t d = to - cur, s = (d >> 2) / (int32_t)n;
    if (!s && d)
        s = d > 0 ? 1 : -1;
    if (s * (int32_t)n > d && d > 0) s = d / (int32_t)n;
    if (s * (int32_t)n < d && d < 0) s = d / (int32_t)n;
    return s;
}
/* Full-rate, mono, non-granular delay with a proven zero line and filters.
 * All other configurations conservatively keep the original processing.
 * This is not a send-level bypass: a single real input disables it until an
 * explicit FX reset, so long echoes, feedback and low-level tails survive. */
/* (cpu5) and the right echo (WIDE, PING-PONG: reads of the zero line), a read point's crossfade (between two zero
 * reads: its count on) and the line at half / a quarter rate (dly_lo: its half-band filters' states are 0 as well, the
 * line's write index on by the block's steps; a block is whole steps, so its decimation phase is where it would be).
 * Not with the GRAIN read (its clock draws the shared random numbers: run, as before) nor through a rate change
 * (the fades, the line being cleared): then run, the certificate kept */
static __attribute__((noinline)) int delay_zero(const int32_t *in, uint32_t n, uint32_t low)
{
    uint32_t i;
    if (dly_used) return 0;
    for (i = 0; i < n; i++) if (in[i]) { dly_used = 1; return 0; }
    if (fx.dsw || fx.din_g || fx.gr_on || fx.gr_old) return 0;
    for (i = 0; i < n; i++) dlo_x[i] = dlo_xr[i] = 0;
    fx.dly_w += low ? n >> fx.dr_sh : n;
    fx.dl_xf = fx.dl_xf > n ? fx.dl_xf - n : 0;
    fx.dr_xf = fx.dr_xf > n ? fx.dr_xf - n : 0;
    return 1;
}

/* (cpu5, after 0.9.14's) the buses at rest: their gate shut (fx_gate: what they give is exactly 0 until something is
 * sent), nothing sent this block, the delay's own level under the floor and its loop under 100 % (it cannot grow back),
 * no rate change under way, the reverb's model not changing, CLOUD not frozen: not run. Stopped, or a silent stretch
 * of a song, the three buses cost nothing: they were most of a stopped song's load. Their lines and states are
 * silenced over the first six blocks of the rest (a part each: the reverb's states, the delay's line a quarter at a
 * time, the reverb models' lines), and the certificates (room_used, dly_used, cho_zeros) hold from there: the next
 * send starts from silence, exactly as a never-excited bus does. What the gate hid (a residue under -55 dB, a limit
 * cycle of the feedback) is gone with it: it used to come back stepped in with the gate's reopening, a tick. What
 * moves whatever the sound keeps moving meanwhile (the chorus's LFO and the glides, the delay's WOW: the clocks). */
static uint8_t rest_ph;                                  /* the rest's clearing: 0 .. 6 (done) */
static __attribute__((noinline)) int fx_rest(int32_t *wet, uint32_t n, uint32_t cinc, int32_t cdepth, int32_t cw,
                                             int32_t dmix)
{
    uint32_t rt = (uint32_t)song.g[G_RTYPE] <= 4u ? (uint32_t)song.g[G_RTYPE] : 0u, ph = rest_ph, i;
    int32_t wm, dwm;
    if (fxg_g || fxg_dly || GFX(GF_DFDBK) >= 100 || fx.dsw || fx.din_g || (rt == 4u && GFX(GF_RSIZE) >= 127) ||
        REV_LITE[sys_load % 3u][rt] != fx.rtype) {
        rest_ph = 0;
        return 0;
    }
    for (i = 0; i < n; i++)
        wet[i] = 0;
    if (ph == 0u) {
        rev_state_clear();                              /* (room_used clear with it) */
        memset(cho_buf, 0, sizeof cho_buf);
        memset(&dlo, 0, sizeof dlo);
        fx.dt1 = fx.dt2 = fx.rt1 = fx.rt2 = 0;
        fx.dly_lp = fx.dly_hp = fx.rf_lp = fx.cl_lp = fx.cl_half = 0;
        fx.dl_xf = fx.dr_xf = 0;                        /* (a crossfade between two silent reads: nothing) */
        cho_zeros = CHO_LEN;
    } else if (ph <= 4u) {
        dly_line_clear((ph - 1u) * (DLY_LEN / 4u), DLY_LEN / 4u);
    } else if (ph == 5u) {
        rev_line_clear(CL_LEN);                         /* (the pre-delay's line too) */
        dly_used = 0;
    }
    if (ph < 6u)
        rest_ph = (uint8_t)(ph + 1u);
    fx.cho_ph += cinc * n;                              /* the clocks: as the loop would have moved them */
    fx.cd_cur += fx_glide(fx.cd_cur, cdepth, n) * (int32_t)n;
    fx.cw_cur += fx_glide(fx.cw_cur, cw, n) * (int32_t)n;
    fx.dm_cur += fx_glide(fx.dm_cur, dmix, n) * (int32_t)n;
    dly_wow_adv(n, &wm, &dwm);
    return 1;
}
/* (v1.4a2) ALIEN's choke (eng_alien.c: a capture played as a sample, let go): the FX returns to silence in ~3 ms (the
 * owner: "silence in the sends is part of its sound", every part's), then the lines cleared a slice a block (the buses not
 * run meanwhile, as fx_rest clears them), then closed until the next capture starts (or a second has passed: the other
 * parts' effects back), opened again in ~3 ms. 0 open, 1 closing, 2 clearing, 3 closed, 4 opening */
static volatile uint8_t fxc_st;
static uint8_t fxc_ph;
static uint16_t fxc_wait;
static int32_t fxc_g = 32767;
static void fx_choke_go(void) { fxc_ph = 0; fxc_st = 1; }
static void fx_choke_open(void) { if (fxc_st >= 2u) fxc_st = 4; }
static __attribute__((noinline)) int fx_choke_run(uint32_t n)   /* (fx_run_t: the buses not run while 2 or 3) */
{
    uint32_t i, ph = fxc_ph;
    if (fxc_st == 3u) {
        if (++fxc_wait > (uint16_t)(FS / CTL)) fxc_st = 4;
        for (i = 0; i < n; i++) fx_wet[i] = fx_sl[i] = 0;
        return fxc_st == 3u;
    }
    if (fxc_st != 2u) return 0;
    for (i = 0; i < n; i++) fx_wet[i] = fx_sl[i] = 0;
    if (ph == 0u) {
        rev_state_clear();
        memset(cho_buf, 0, sizeof cho_buf);
        memset(&dlo, 0, sizeof dlo);
        fx.dt1 = fx.dt2 = fx.rt1 = fx.rt2 = 0;
        fx.dly_lp = fx.dly_hp = fx.rf_lp = fx.cl_lp = fx.cl_half = 0;
        fx.dl_xf = fx.dr_xf = 0;
        cho_zeros = CHO_LEN;
        fx.cho_ph = fx.dw_ph = fx.df_ph = fx.rm_ph = fx.sp_ph = fx.gr_ph = fx.sh_ph = 0;   /* (their clocks from 0: a
                                                         * capture's tail the same each press) */
        fx.dw_m = 0;
        memset(fx.rm_m, 0, sizeof fx.rm_m); memset(fx.rm_t, 0, sizeof fx.rm_t);
        fx.cl_next = 0;
    } else if (ph <= 4u) dly_line_clear((ph - 1u) * (DLY_LEN / 4u), DLY_LEN / 4u);
    else if (ph == 5u) { rev_line_clear(CL_LEN); dly_used = 0; }
    fxc_ph = (uint8_t)(ph + 1u);
    if (ph >= 5u) { fxc_st = 3; fxc_wait = 0; }
    return 1;
}
static __attribute__((noinline)) void fx_choke_gain(uint32_t n)   /* (mix_block: the returns' gain, ramped) */
{
    uint32_t i;
    int32_t g = fxc_g;
    if (!fxc_st && g == 32767) return;
    for (i = 0; i < n; i++) {
        if (fxc_st == 1u) { g -= 253; if (g <= 0) { g = 0; fxc_st = 2; fxc_ph = 0; } }
        else if (fxc_st == 4u || !fxc_st) { g += 253; if (g >= 32767) { g = 32767; fxc_st = 0; } }
        else g = 0;
        fx_wet[i] = ((fx_wet[i] >> 4) * (g >> 4)) >> 7;           /* (|x| < 2^21: 32 bits) */
        fx_sl[i] = ((fx_sl[i] >> 4) * (g >> 4)) >> 7;
    }
    fxc_g = g;
}
/* (0.6.9) the chorus's side, 0 as before, - to mono, + ~2x; (FM V10.8.36) CHORUS MIX (params.c cho_mix, 0..100): towards
 * one voice (the other two taps' share 21845 .. 0) in the middle (the side .. 0, the glide's last steps taken: MIX 100
 * the middle alone). The side in the low 16 bits, the share in the high. In the flash (fx_buses: the RAM code's room) */
static __attribute__((noinline)) uint32_t cho_width(int32_t wd, uint32_t n)
{
    int32_t cs = song.g[G_CSTER], cw = 80 + wd / 2;
    cw = cs >= 0 ? cw + cs * 2 : (cw * (64 + cs)) >> 6;
    if (cho_mix) {
        cw -= (cw * cho_mix * 41) >> 12;
        if (fx.cw_cur - cw < (int32_t)n && cw - fx.cw_cur < (int32_t)n)
            fx.cw_cur = cw;
    }
    return (uint32_t)(21845 - ((cho_mix * 13981) >> 6)) << 16 | (uint32_t)cw;
}
/* (v1.1b7, as JIANT FM V10.8.44) FX > GATE (params.c fx_gt: the reverb's, the delay's; 0: off, the buses as they were,
 * bit for bit, nothing of it run). Each return through a gate its own input opens: open at once while what is sent is
 * over ~-36 dB, held GATE / 64 of a beat after it falls (16: a 1/16, 64: a beat, 127: two), then shut: the reverb's
 * tail (its side too) cut over ~6 ms, the delay's MIX and FEEDBK to 0 (its repeats die with it). From the flash, a
 * block at a time (through a register: fx_buses is RAM code); their state in LOWBUF (the RAM is full) */
static uint32_t gt_h[2] __attribute__((section(".lowbuf")));   /* the hold left, samples */
static int32_t gt_rg __attribute__((section(".lowbuf")));      /* the reverb's return as it is, Q16 */
static void rev_gated(uint32_t rt, const int32_t *rev_in, int32_t *wet, uint32_t n);
static void (*rev_fn)(uint32_t, const int32_t *, int32_t *, uint32_t) = rev_run;   /* (the reverb's block: rev_gated
                                                         * while its GATE is on, fx_gates sets it) */
static __attribute__((noinline)) void fx_gates(const int32_t *dly_in, const int32_t *rev_in, uint32_t n)
{
    uint32_t b, i;
    for (b = 0; b < 2u; b++) {
        const int32_t *in = b ? dly_in : rev_in;
        int32_t pk = 0;
        for (i = 0; i < n; i++) pk |= in[i] < 0 ? -in[i] : in[i];
        if (pk >= 512) gt_h[b] = (beat_real() * (uint32_t)fx_gt[b] >> 6) + 1u;
        else gt_h[b] = gt_h[b] > n ? gt_h[b] - n : 0u;
    }
    if (!gt_h[1] && fx.dm_cur < 1024) fx.dm_cur = 0;     /* (the glide's last steps) */
    if (fx_gt[1] && !gt_h[1])                           /* the delay's shut: its FEEDBK and MIX 0 through the matrix's
                                                         * offsets (GFX; macro_master writes them again every block
                                                         * before the buses; -32000 is no slot's) */
        gfx_off[GF_DFDBK] = gfx_off[GF_DMIX] = -32000;
    else if (gfx_off[GF_DMIX] == -32000)                /* (a host without macro_master: open again) */
        gfx_off[GF_DFDBK] = gfx_off[GF_DMIX] = 0;
    rev_fn = rev_gated;                                 /* (it puts rev_run back when both are 0) */
}
static __attribute__((noinline)) void rev_gated(uint32_t rt, const int32_t *rev_in, int32_t *wet, uint32_t n)
{
    int32_t g = gt_rg, g1 = gt_h[0] ? 65536 : g - (int32_t)(n << 8), d;
    uint32_t i;
    void (*run)(uint32_t, const int32_t *, int32_t *, uint32_t) = rev_run;   /* (in the RAM: through a register) */
    FM1_OPAQUE(run);
    if (!fx_gt[0]) {                                    /* (the reverb's 0: ungated; both 0, fx_gates no longer runs:
                                                         * the plain block from the next on) */
        if (!fx_gt[1]) rev_fn = run;
        g = g1 = 65536;
    }
    if (g1 < 0) g1 = 0;
    gt_rg = g1;
    if (g == 65536 && g1 == 65536) { run(rt, rev_in, wet, n); return; }
    for (i = 0; i < n; i++) { dlo_x[i] = wet[i]; dlo_xr[i] = fx_sl[i]; }
    run(rt, rev_in, wet, n);
    d = (g1 - g) / (int32_t)n;
    for (i = 0; i < n; i++) {
        g += d;
        wet[i] = dlo_x[i] + mulq16(wet[i] - dlo_x[i], (uint32_t)g);
        fx_sl[i] = dlo_xr[i] + mulq16(fx_sl[i] - dlo_xr[i], (uint32_t)g);
    }
}
static inline __attribute__((always_inline)) void fx_buses(const int32_t *cho_in, const int32_t *dly_in, const int32_t *rev_in, int32_t *wet,
                     uint32_t n)
{
    uint32_t i, dl = delay_samples(), cho_run;
    int32_t dcd, dcw, ddm, any = 0;
    {   /* (0.6.14) anything sent to the buses this block: their gate open (fx_gate) */
        int32_t ci = 0;
        for (i = 0; i < n; i++) {
            any |= cho_in[i] | dly_in[i] | rev_in[i];
            ci |= cho_in[i];
        }
        cho_run = cho_admit(ci, n);
        fxg_quiet = any ? 0u : fxg_quiet < 0xFFFFFFu ? fxg_quiet + 1u : fxg_quiet;
    }                                                   /* (0.6.19: it opens over ~6 ms, fx_gate: at once, the
                                                         * residue in the lines stepped in: a tick on the next note) */
    if (*(const uint32_t *)fx_gt) {                     /* (v1.1b7, FM V10.8.44) GATE: the holds, from the flash */
        void (*f)(const int32_t *, const int32_t *, uint32_t) = fx_gates;
        FM1_OPAQUE(f);
        f(dly_in, rev_in, n);
    }
    int32_t fb = dly_fb(GFX(GF_DFDBK)), tn = GFX(GF_DCOL) - 64;   /* (JIANT 0.4) TONE: one knob, low-pass .. open .. low cut */
    int32_t wm, dwm, dig = song.g[G_DTYPE] == 1;        /* (0.6.89: TONE in the middle: each repeat the very copy) */
    tone_t dtn, rtn;
    int dton;
    int32_t dmix = GFX(GF_DMIX) * 258;
    int32_t cdepth = GFX(GF_CDEPTH) * 6, rt;
    uint32_t cinc = LFO_INC[GFX(GF_CRATE) & 127] / CTL;
    int32_t hk = 5, wd = song.g[G_WIDTH];             /* (the loop's DC block: ~1 Hz, 0.6.89); WIDTH */
    int32_t dg = song.g[G_DDRV] > 0 ? 4096 + 123 * clamp(song.g[G_DDRV], 0, 100) : 0;   /* (snd2) DRIVE: x1 .. x4, Q12 */
    int32_t dgi = dg ? (int32_t)(134217728u / (uint32_t)dg) : 0;
    dband_t db;
    int32_t gr = !sys_load && (song.g[G_DPIT] || song.g[G_DSPRY] || gr_rev);   /* (JIANT) the GRAIN delay (LOAD
                                                         * LITE / ECO: plain); (V10.6g) REVERSE through it */
    /* (0.6.90) PING-PONG (not with the GRAIN): the line read at TIME (left) and twice TIME (right, the loop's tap), the
     * loop's gain squared, the right x FEEDBK: the repeats left, right, left .., each FEEDBK softer; TIME at most half
     * the line (0.8.4: of its longest, at a quarter rate, dly_rate); WIDE out of it */
    int32_t png = song.g[G_DPING] == 1 && !gr, fb2 = mul64_sh15(fb, fb);
    if (dig && fb > 32767) fb = 32767;                  /* (0.6.90) DIGITAL: 100 % at most, a repeat held for ever */
    if (dig && fb2 > 32767) fb2 = 32767;
    int32_t cho = sys_load != LOAD_ECO && cho_run;                /* (0.6.30) LOAD ECO: no chorus */
    int32_t cw, cwo;                                    /* (0.6.9) the chorus's side; (FM V10.8.36) its MIX (cho_width) */
    {
        uint32_t (*f)(int32_t, uint32_t) = cho_width;
        FM1_OPAQUE(f);
        cw = (int32_t)f(wd, n);
        cwo = (int32_t)((uint32_t)cw >> 16);
        cw &= 0xFFFF;
    }
#ifndef FX_REST_OFF                                     /* (tests/fx_rest_test.c: the reference without it) */
    if (!any && fx.primed && fx_rest(wet, n, cinc, cdepth, cw, dmix)) {   /* (cpu5) at rest: not run */
        fx.db_t = 0; fx.db_a = 0;                       /* (snd2: the tail gone, THROW's band with it) */
        return;
    }
#endif
    rest_ph = 0;
    uint32_t dro = wd && !png ? (beat_real() >> 3) * (uint32_t)wd / 127u : 0u, dr;   /* the right echo: up to 1/32 later (the DAC's) */
    int dly_lo_on = dly_rate(&dl, &dr, dro, png, gr);   /* (0.8.4) the line's rate; TIME within what it holds */
    fxg_fb = fb > 0;
    {   /* (0.8.4) TONE's filter at the line's rate: the same Hz an octave (14 of the table) up the table each halving */
        int32_t to = 14 * (int32_t)fx.dr_sh;
        dton = dig ? tone_set(&dtn, tn > 63 ? 63 : tn, 113 + to, 43 + to, 18 + to, 93 + to, 5793, 0)   /* (0.6.90) DIGITAL: TONE
                                                         * plain (Q 0.7) */
                   : tone_set(&dtn, tn > 63 ? 63 : tn, 113 + to, 43 + to, 18 + to, 93 + to, 2900, 1);   /* (0.6.89 half the level
                                                         * evened: the band at the cutoff above unity, the extremes
                                                         * self-oscillate) */
    }
    if (!dton) fx.dt1 = fx.dt2 = 0;   /* (8 kHz .. 250 Hz | 73 Hz .. 3 kHz, Q 1.4) */
    db_block(&db, fb, fx.dr_sh);  /* (snd2) the loop's band, THROW's */
    /* (0.6.81) a new read point (TIME, WIDE) or read (the GRAIN in or out): faded into over DXF_LEN samples from the
     * old one, the next change once that fade is done (each step of the knob jumped the read: a click) */
    if (!fx.primed) {
        fx.primed = 1;
        fx.dl_now = dl; fx.dr_now = dr; fx.gr_on = (uint8_t)gr;
        fx.cd_cur = cdepth; fx.cw_cur = cw; fx.dm_cur = dmix;
    }
    if (!fx.dl_xf && (dl != fx.dl_now || (uint32_t)gr != fx.gr_on)) {
        fx.dl_old = fx.dl_now; fx.gr_old = fx.gr_on;
        fx.dl_now = dl; fx.gr_on = (uint8_t)gr;
        fx.dl_xf = DXF_LEN;
    }
    if (!fx.dr_xf && dr != fx.dr_now) {
        fx.dr_old = fx.dr_now;
        fx.dr_now = dr;
        fx.dr_xf = DXF_LEN;
    }
    /* .. and the chorus's DEPTH, its width and the delay's MIX glide across the block (a quarter of the way) */
    dcd = fx_glide(fx.cd_cur, cdepth, n);
    dcw = fx_glide(fx.cw_cur, cw, n);
    ddm = fx_glide(fx.dm_cur, dmix, n);
    dly_wow_adv(n, &wm, &dwm);
    if (tone_set(&rtn, song.g[G_RFILT], 121, 50, 14, 79, 1600, 1)) {   /* (JIANT) the reverb's tone: FILT < 0 a low-pass (~12 kHz ..
                                                         * ~350 Hz), > 0 a low cut (~60 Hz .. ~1.5 kHz); 0.6.86 resonant (Q 2.5) */
        for (i = 0; i < n; i++)
            rpre_out[i] = tone_run(&rtn, rev_in[i], &fx.rt1, &fx.rt2);
        rev_in = rpre_out;
    } else
        fx.rt1 = fx.rt2 = 0;
    if (song.g[G_RPRE] > 0 && song.g[G_RTYPE] <= 1 && fx.rtype <= 1u) {   /* (JIANT) the reverb's pre-delay (in place;
                                                         * RESO: PITCH; 0.6.12: SHIMMER, CLOUD: AIR). (0.8.4) Its line in
                                                         * rev_x: not in a change's block from SHIMMER or CLOUD (their
                                                         * line is there until the change clears it); else the same */
        uint32_t pd = (uint32_t)song.g[G_RPRE] * 40u;   /* (ms -> samples: 4000 at 100, the times of before) */
        for (i = 0; i < n; i++) {                       /* (cf. 0.6.80) at the full rate: it was at half rate, two samples
                                                         * averaged in and read back between, no filter, so whatever was
                                                         * over 11 kHz (hats, cymbals) folded back down, inharmonic, into
                                                         * the tail (a 12 kHz tone came out of it as 10 kHz, 20 dB over
                                                         * itself): the "digital" fizz. Its line has the room since 0.8.4 */
            uint32_t w = fx.rpre_w++;
            rpre_buf[w & (RPRE_LEN - 1u)] = (int16_t)clamp((rev_in[i] + 4) >> 3, -32768, 32767);
            rpre_out[i] = rpre_buf[(w - pd) & (RPRE_LEN - 1u)] * 8;
        }
        rev_in = rpre_out;
    }
    if (delay_zero(dly_in, n, (uint32_t)dly_lo_on)) {
        dly_lo_on = 1; /* existing loop consumes an exact zero stereo block */
    } else if (dly_lo_on) {                             /* (0.8.4) the delay at half / a quarter rate, or changing its
                                                         * rate: its block first (dly_lo), the loop below takes it */
        dlyk_t k;
        k.fb = fb; k.fb2 = fb2; k.hk = hk << fx.dr_sh; k.dig = dig; k.dton = dton; k.png = png; k.wd = wd;
        k.tn = dtn; k.dg = dg; k.dgi = dgi; k.db = db;
        dly_lo(dly_in, dlo_x, dlo_xr, n, &k, wm, dwm);
    }
    int32_t cr[3], cdr[3] = {0, 0, 0};                  /* (snd2) the chorus's read points, their step a sample; */
    uint32_t clg = GFX(GF_CRATE) < 64 ? 6u : GFX(GF_CRATE) < 96 ? 4u : GFX(GF_CRATE) < 120 ? 3u : 2u;   /* .. the LFO read
                                                         * every 64 / 16 / 8 / 4 samples */
    grk_t gk;                                           /* (engopt) the grains' constants (grk_set) */
    if (fx.gr_on || (fx.dl_xf && fx.gr_old))
        grk_set(&gk, fx.dl_now);
    if (cho)
        cho_lfo(fx.cho_ph, fx.cd_cur, cr);              /* (at the sample before the block: the loop steps first) */
    for (i = 0; i < n; i++) {
        int32_t y = 0, x, side = 0, xr = 0, wr = 0;
        /* chorus (0.5.1: an ensemble): three taps of the line, ~7, 9.5 and 12 ms, each swept by the LFO a third of a
         * turn apart; the first left, the second right, the third in the middle: always stereo (WIDTH wider) */
        cho_buf[fx.cho_w & (CHO_LEN - 1u)] = (int16_t)clamp(cho_in[i] >> 1, -32768, 32767);
        fx.cho_ph += cinc;
        fx.cd_cur += dcd; fx.cw_cur += dcw; fx.dm_cur += ddm;
        if (cho) {
            int32_t sd;
            if (!(i & ((1u << clg) - 1u))) {            /* (a segment: where the LFO will be at its end) */
                int32_t ce[3];
                cho_lfo(fx.cho_ph - cinc + (cinc << clg), fx.cd_cur - dcd + dcd * (1 << clg), ce);
                cdr[0] = (ce[0] - cr[0]) >> clg; cdr[1] = (ce[1] - cr[1]) >> clg; cdr[2] = (ce[2] - cr[2]) >> clg;
            }
            cr[0] += cdr[0]; cr[1] += cdr[1]; cr[2] += cdr[2];
            y += cho_ens(cho_buf, fx.cho_w, cr, &sd, 65535 - 2 * cwo, cwo);
            sd = (sd * fx.cw_cur) >> 7;
            side += sd;
        }
        fx.cho_w++;
        if (dly_lo_on) {                                /* (0.8.4: dly_lo's, the right echo always there) */
            x = dlo_x[i];
            xr = dlo_xr[i];
            wr = 1;
        } else {
            /* delay with a low-passed (COLR) and low-cut (HPF) feedback */
            if (fx.gr_on || (fx.dl_xf && fx.gr_old)) {  /* (dly_grain_adv's clock; a grain starting again: its constants) */
                uint32_t q = (fx.gr_ph + gr_inc) & 0xFFFFu;
                if (q < gr_inc || ((q + 32768u) & 0xFFFFu) < gr_inc) {
                    dly_grain_adv();
                    grk_set(&gk, fx.dl_now);
                } else
                    fx.gr_ph = q;
            }
            wm += dwm;
            x = fx.gr_on ? gr_one(gk.bn[0], gk.e3[0], gk.up[0], fx.gr_ph, fx.dly_w) +
                               gr_one(gk.bn[1], gk.e3[1], gk.up[1], (fx.gr_ph + 32768u) & 0xFFFFu, fx.dly_w)
                         : dly_rd(fx.dl_now, wm);
            if (fx.dl_xf) {                                 /* (0.6.81) the old read point fading out */
                int32_t xo = fx.gr_old ? dly_grain(fx.dl_old, 0u) : dly_rd(fx.dl_old, wm);
                x += ((xo - x) * (int32_t)fx.dl_xf) >> DXF_LOG2;
                fx.dl_xf--;
            }
            if (png) {                                      /* (0.6.90) PING-PONG: the right, twice as far back */
                xr = dly_rd(fx.dl_now * 2u, wm);
                if (fx.dl_xf) {
                    int32_t xo = dly_rd(fx.dl_old * 2u, wm);
                    xr += ((xo - xr) * (int32_t)fx.dl_xf) >> DXF_LOG2;
                }
                wr = 2;
            } else if (wd || fx.dr_xf || fx.dr_now != fx.dl_now) {   /* (JIANT) the right echo later (0.6.81: on until it has
                                                             * faded back onto the left's, WIDE to 0 stepped; read before
                                                             * the line is written, as the left: at WIDE 0, the same sample) */
                xr = dly_rd(fx.dr_now, wm);
                if (fx.dr_xf) {
                    int32_t xo = dly_rd(fx.dr_old, wm);
                    xr += ((xo - xr) * (int32_t)fx.dr_xf) >> DXF_LOG2;
                    fx.dr_xf--;
                }
                wr = 1;
            }
            fx.dly_lp = x;                                  /* (0.6.89: no fixed low-pass in the loop; the DC block's
                                                             * state 8 bits finer below: rounded coarse, it held a DC of up
                                                             * to 364 in the loop) */
            { int32_t ax = x < 0 ? -x : x; if (ax > fxg_dpk) fxg_dpk = ax; }   /* (the delay's own level: fx_gate) */
            if (wr == 2) {                                  /* (PING-PONG: the loop from the right tap; its level, too) */
                int32_t ax = xr < 0 ? -xr : xr; if (ax > fxg_dpk) fxg_dpk = ax;
                fx.dly_hp += (((xr << 8) - fx.dly_hp) * hk + 16384) >> 15;
            } else
                fx.dly_hp += (((x << 8) - fx.dly_hp) * hk + 16384) >> 15;
            {
                int32_t lf = (wr == 2 ? xr : x) - ((fx.dly_hp + 128) >> 8), w;
                if (dton) lf = tone_run(&dtn, lf, &fx.dt1, &fx.dt2);
                lf = clamp(lf, -32767, 32767);
                if (db.a) lf = dly_band(lf, &db);           /* (snd2) the band (THROW's) */
                if (dg) lf = dly_drive(lf, dg, dgi);        /* (snd2) DRIVE */
                w = (dly_in[i] >> 1) + mulq15(lf, wr == 2 ? fb2 : fb);
                dly_buf[fx.dly_w & (DLY_LEN - 1u)] = (int16_t)(dig ? clamp(w, -32767, 32767) : dly_sat(w));   /* (DIGITAL: clean, a clip
                                                             * at full scale only) */
            }
            if (wr == 2)
                xr = mulq15(clamp(xr, -65535, 65535), fb > 32767 ? 32767 : fb);   /* (the right: one repeat later, FEEDBK softer) */
            fx.dly_w++;
        }
        if (wr) {                                       /* mid and side */
            side += mulq15(x - xr, fx.dm_cur);
            x = (x + xr) >> 1;
        }
        y += mulq15(x << 1, fx.dm_cur);
        wet[i] = y;
        if (side) {                                     /* (the side: left +, right -) */
            if (fxg_g < 32767)                          /* (0.6.14: gated as the rest, fx_gate) */
                side = mulq15(side, fxg_g);
            fx_sl[i] += side;
        }
    }
    rt = (uint32_t)song.g[G_RTYPE] <= 4u ? song.g[G_RTYPE] : 0;
    rt = REV_LITE[sys_load % 3u][rt];                   /* (0.6.29) LOAD LITE: SHIMMER, CLOUD as ROOM, RESO as SPRING; ECO:
                                                         * all SPRING */
    if (rt != fx.rtype) {                               /* the model changed: the old one's block fades out, */
        int32_t *t = fx_tmp, g = 65536, d = 65536 / (int32_t)n;   /* its buffers are cleared, the new */
        for (i = 0; i < n; i++)                                     /* one starts from silence (never two */
            t[i] = 0;                                               /* at once: 0.8.4, their lines shared) */
        rev_run(fx.rtype, rev_in, t, n);
        for (i = 0; i < n; i++, g -= d)
            wet[i] += mulq16(t[i], (uint32_t)g);
        rev_state_clear();
        rev_line_clear(rev_line_dirty(fx.rtype, rt));
        fx.rtype = (uint8_t)rt;
        fx_gate(wet, n);
        return;
    }
    rev_fn((uint32_t)rt, rev_in, wet, n);               /* (v1.1b7) rev_run, or with the reverb's GATE rev_gated */
    fx_gate(wet, n);
}

/* one block of the whole mix (shared with hostsim.c): events -> each part (with its modulation matrix)
 * -> dist -> level / pan / sends -> buses -> (the SLICER's bus) -> master; out: stereo Q15 */
static void events_block(uint32_t n);                    /* seq.c */
static int32_t send_c[CTL], send_d[CTL], send_r[CTL];   /* (mix_l mix_r wet: above, clip_block) */
/* (JIANT 0.6.71) what the second core's parts add, summed into the above after it is done (mix_block) */
static struct { int32_t l[CTL], r[CTL], c[CTL], d[CTL], rv[CTL], sl[CTL], sr[CTL]; } c1_mix;
/* (0.7.1) MENU > USB STEMS: USB audio as 8 channels, each part mono (its LEVEL, DIST and MUTE in, its PAN not: what it
 * adds to the dry mix, L + R halved) and the FX return in stereo (the DELAY, REVERB and CHORUS buses, the SLICER's
 * when it is on), all before the master (no leveler, limiter, clip or MASTER knob: the mix's own scale). The parts
 * write stem_buf as they are mixed (one core or the other: a part is one core's), the return after the buses
 * (usb.c uac_tap8). mix_skip: parts left out of the mix, a bit each (the browser build renders a part alone) */
/* (0.8.0) STEMS+IN (fx_stems 2): stem_buf[NPART] is the host's audio as the last live track mixed it, apart from the
 * track's own stem (the host moves it by the latency; usb.c uac_tap8 sends it with the input as it came) */
static int32_t stem_buf[NPART + 1][CTL], stem_fx[2][CTL];
static volatile uint8_t fx_stems, mix_skip;
/* (0.9.8) the parts that went into the SLICER's bus this block, a bit each (stem_slicer_bus): their dry sound was in
 * their stems and the SLICER's output in the FX return as well, so the eight summed had those parts twice */
static uint8_t stem_sl;
static __attribute__((noinline)) void stem_pre(int32_t *pre, const int32_t *ol, const int32_t *or_, uint32_t n)
{
    uint32_t i;
    for (i = 0; i < n; i++)
        pre[i] = ol[i] + or_[i];
}
static __attribute__((noinline)) void stem_post(uint32_t ti, const int32_t *pre, const int32_t *ol, const int32_t *or_, uint32_t n)
{
    uint32_t i;
    for (i = 0; i < n; i++)
        stem_buf[ti][i] = (ol[i] + or_[i] - pre[i]) >> 1;
}
#define UAC_STEMS() fx_stems
#define UAC_STEMS_SRC 1
/* (0.7.5) MENU > SYSTEM > USB IN+OUT: the host's audio, a block (usb.c uac_in_fill, the audio ISR before mix_block),
 * stereo Q15; uin_on: this block holds it. The last live track takes it (mix_part, uin_mix): into the dry mix with
 * its LEVEL and PAN (a balance), its CHORUS / DELAY / REVERB sends from the sum, ducked by DUCK, silenced by its MUTE
 * and the mute layer; whatever the track's own engine plays as well (its DIST and filter are not on the input) */
#define UIN_SRC 1
static __attribute__((noinline)) void uin_mix(int32_t *ol, int32_t *or_, int32_t *sc, int32_t *sd, int32_t *sr, uint32_t n,
                                              int32_t lq, int32_t dl, int32_t gl, int32_t dgl, int32_t gr, int32_t dgr,
                                              int32_t c, int32_t d, int32_t r, int32_t pm, int32_t *peak)
{
    uint32_t i;
    int32_t pk = *peak;
    for (i = 0; i < n; i++, lq += dl, gl += dgl, gr += dgr) {
        int32_t g = ((lq >> 8) * (pm >> 3)) >> 12;     /* LEVEL (Q12) x the mute layer's gain (Q15 >> 3): Q12 */
        int32_t xl = (uin_l[i] * g) >> 12, xr = (uin_r[i] * g) >> 12, m = (xl + xr) >> 1, a = m < 0 ? -m : m;
        if (a > pk)
            pk = a;
        if (c)
            sc[i] += mulq15(m, c);
        if (d)
            sd[i] += mulq15(m, d);
        if (r)
            sr[i] += mulq15(m, r);
        ol[i] += (xl * gl) >> 12;                       /* PAN: a balance (the centre: both at 4096) */
        or_[i] += (xr * gr) >> 12;
    }
    *peak = pk;
}
/* a part's level (Q12) over the block from l0 to l1, ducked: its start << 8, its step a sample in *dl (a block is
 * CTL: no divide) */
static __attribute__((noinline)) int32_t duck_ramp(int32_t l0, int32_t l1, int32_t *dl, uint32_t ti)
{
    int32_t g0 = duck_g0, g1 = duck_g1, a;
    if (duck_dp[ti]) {                                  /* (v14g) the part's own depth */
        int32_t dep = ((int32_t)duck_dp[ti] - 1) * 31731 / 100;
        g0 = 32767 - mulq15(dep, duck_e0);
        g1 = 32767 - mulq15(dep, duck_e1);
    }
    a = ((l0 * (g0 >> 3)) >> 12) << 8;
    *dl = ((((l1 * (g1 >> 3)) >> 12) << 8) - a) >> CTL_LOG2;
    return a;
}
/* (JIANT 0.6.8, the crackles turning LEVEL / PAN) each part's LEVEL (Q12 << 8) and PAN (-64..63 << 8) as the mix has
 * them: a quarter of the way to the knob's a block (~3 ms), ramped across it, never a step */
static int32_t mp_lvl[NTRK], mp_pan[NTRK];
static uint8_t mp_seen[NTRK];                             /* the part's first block: at once (0.6.71: a byte a part,
                                                          * two cores write two parts at once) */
/* (JIANT 0.6.9) AUTO PAN: the part's PAN swung by an LFO of its own, DPTH up to the whole field either way, its RATE
 * FREE (the LFO's rates) or on the tempo (BEAT: 4 bars .. 1/32, in time with the bar while playing, as X-MOD), SIN TRI
 * SAW SQR or S&H; through mp_pan's glide (no step even on SQR / S&H). Per part: the phase and the S&H value */
static uint32_t ap_ph[NTRK], ap_free[NTRK];
static int16_t ap_sh[NTRK];
static uint32_t ap_rng = 0x2545F491u;
static const uint8_t AP_SIXT[8] = {128, 64, 32, 16, 8, 4, 2, 1};   /* a cycle in 1/32 notes: 4 BARS .. 1/32 (N_APDIV) */
static __attribute__((noinline)) int32_t autopan(const track_t *t, uint32_t ti, uint32_t n)   /* the offset, pan << 8 */
{
    const int16_t *p = t->p;
    uint32_t ph, old = ap_ph[ti], w = (uint32_t)clamp(p[P_APWAVE], 0, 4);
    int32_t v;
    if (p[P_APSYNC]) {                                    /* BEAT: from the transport's grid (free while stopped) */
        uint32_t len = beat_samples() * AP_SIXT[clamp(p[P_APRATE], 0, 7)] / 8u, pos;
        if (len < 64u)
            len = 64u;
        ap_free[ti] += n;
        pos = song.playing ? ms_clock : ap_free[ti];
        ph = (pos % len) * (0xFFFFFFFFu / len);
    } else {
        ph = old + LFO_INC[p[P_APRATE] & 127] * (n / CTL);   /* (the LFO's rates: once a block, as track_lfo_tick) */
    }
    ap_ph[ti] = ph;
    switch (w) {
    case 1: v = ph < 0x80000000u ? (int32_t)(ph >> 15) - 32768 : 98303 - (int32_t)(ph >> 15); break;   /* TRI */
    case 2: v = (int32_t)(ph >> 16) - 32768; break;                                                   /* SAW */
    case 3: v = ph < 0x80000000u ? 32767 : -32767; break;                                             /* SQR */
    case 4:                                                                                             /* S&H */
        if (ph < old) {                                   /* (a new cycle: a new place) */
            ap_rng = ap_rng * 1664525u + 1013904223u;
            ap_sh[ti] = (int16_t)((int32_t)(ap_rng >> 16) - 32768);
        }
        v = ap_sh[ti];
        break;
    default: v = osc_sine(ph); break;                                                                  /* SIN */
    }
    return ((v >> 7) * clamp(p[P_APDEP], 0, 127)) >> 1;   /* (+-256 x 127 / 2: +-64 << 8 at full depth) */
}

/* (JIANT 0.6.48) a DRUM part's IMAGE and SENDs (eng_drum.c dx_sl dx_sr dx_sb), after mix_part's loop put its sum in: what
 * each side gives up (at the part's LEVEL ramp lq and PAN gains gl gr, as that loop), each bus fed by its sounds; pm0 ..
 * pm1 GLO's solo mute over the block (perform.c perf_mute: 32768 open) */
static __attribute__((noinline)) void drum_mix(int32_t *ol, int32_t *or_, uint32_t n, int32_t lq, int32_t dl, int32_t gl,
                                               int32_t dgl, int32_t gr, int32_t dgr, int32_t pm0, int32_t pm1,
                                               int32_t *const sd[3])   /* (0.6.71: this core's sends) */
{
    uint32_t i, b, on = dx_xon;
    int32_t dpm = (pm1 - pm0) / (int32_t)(n ? n : 1u), mute = pm0 != 32768 || pm1 != 32768;
    int32_t *sl = dx_sl, *sr = dx_sr, (*sb)[CTL] = dx_sb;   /* (0.7.8: this core's) */
    if (n > CTL)
        n = CTL;
    if (mute)                                           /* (the FX layer's mute: on what is taken and sent too) */
        for (i = 0; i < n; i++) {
            uint32_t g = (uint32_t)(pm0 + dpm * (int32_t)i) << 1;
            sl[i] = mulq16(sl[i], g);
            sr[i] = mulq16(sr[i], g);
            sb[0][i] = mulq16(sb[0][i], g);
            sb[1][i] = mulq16(sb[1][i], g);
            sb[2][i] = mulq16(sb[2][i], g);
        }
    if (on & 1u) {                                      /* what each side gives up, at the part's LEVEL and PAN */
        int32_t q = lq, l = gl, r = gr;
        for (i = 0; i < n; i++, q += dl, l += dgl, r += dgr) {
            ol[i] -= ((((sl[i] >> 2) * (q >> 8)) >> 10) * l) >> 12;
            or_[i] -= ((((sr[i] >> 2) * (q >> 8)) >> 10) * r) >> 12;
        }
    }
    for (b = 0; b < 3u; b++)                            /* each bus its sounds' */
        if ((on >> (b + 1u)) & 1u) {
            const int32_t *x = sb[b];
            int32_t *d = sd[b], q = lq;
            for (i = 0; i < n; i++, q += dl)
                d[i] += ((x[i] >> 2) * (q >> 8)) >> 10;
        }
}

/* A requested track follower: one peak scan, never another engine render.
 * Stereo IMAGE is included; the smoothed end-of-block LEVEL/PAN and duck gain
 * calibrate the control signal. UI meters and shared FX returns are excluded. */
static __attribute__((noinline)) void track_follow_peak(const track_t *t, const int32_t *b, uint32_t n)
{
    uint32_t ti = (uint32_t)(t - trk), i, st = ((life.fol >> ti) & 1u) ? 4u : 1u;   /* (V10.7.34: LIFE's
                                                         * own, every 4th sample) */
    int32_t pl = 0, pr = 0, level = mp_lvl[ti] >> 8, pan = mp_pan[ti] >> 8;
    for (i = 0; i < n; i += st) {
        int32_t l = b[i] - ((dx_xon & 1u) ? dx_sl[i] : 0), r = b[i] - ((dx_xon & 1u) ? dx_sr[i] : 0);
        l = l < 0 ? -l : l; r = r < 0 ? -r : r;
        if (l > pl) pl = l;
        if (r > pr) pr = r;
    }
    if (ENGINES[t->engine] != &ENG_DRUM) level = mulq15(level, duck_g1);
    pl = ((pl >> 2) * level) >> 10; pr = ((pr >> 2) * level) >> 10;
    pl = pl * (64 - (pan > 0 ? pan : 0)) >> 6;
    pr = pr * (64 + (pan < 0 ? pan : 0)) >> 6;
    track_pk[ti] = (int16_t)clamp(pl > pr ? pl : pr, 0, 32767);
}
/* mix_part's RAM copy may be out of the new helper's direct-call range. */
static void (*const volatile TRACK_FOLLOW)(const track_t *, const int32_t *, uint32_t) RAM_RO(track_follow) = track_follow_peak;
/* (JIANT FM V10.7.60, the owner) IMAGE on a part that is not POLY (one voice: nothing to place apart): a spread, the
 * part's sound through three first-order allpasses (its phase turned, a part its own corners) as a side, + left, - right:
 * wide in stereo, gone in a mono sum (L + R the dry part as it was). No delay line (the RAM): 4 words a part. Its level
 * the part's, ramped as the mix's (lq .. dl); w 0..127 */
static int32_t spr_z[NTRK][4];
static uint8_t spr_w[NTRK];
static __attribute__((noinline)) void mix_spread(uint32_t ti, const int32_t *b, int32_t *ol, int32_t *or_, uint32_t n,
                                                 int32_t lq, int32_t dl, uint32_t w)
{
    static const int16_t A[NTRK][3] = {{-26000, 9000, 22000}, {-24000, 12000, 20000}, {-28000, 6000, 24000},
                                       {-22000, 14000, 18000}, {-27000, 8000, 23000}, {-25000, 11000, 21000}};
    const int16_t *c = A[ti % NTRK];
    int32_t *z = spr_z[ti % NTRK], g0 = spr_w[ti], g1 = (int32_t)w;
    uint32_t i, k;
    spr_w[ti] = (uint8_t)w;
    for (i = 0; i < n; i++, lq += dl) {
        int32_t x = ((b[i] >> 2) * (lq >> 8)) >> 10, y = x, g = g0 + (g1 - g0) * (int32_t)i / (int32_t)n;
        for (k = 0; k < 3u; k++) {                      /* y = a x + z; z = x - a y (the allpass, Q15) */
            int32_t o = ((c[k] * y) >> 15) + z[k];
            z[k] = y - ((c[k] * o) >> 15);
            y = o;
        }
        y = (y * g) >> 8;                               /* (127: about half the dry's level as a side) */
        ol[i] += y;
        or_[i] -= y;
    }
    if (!w && !g0)
        z[0] = z[1] = z[2] = 0;
}

/* one synth part into the dry mix and the sends; a part with no voice sounding costs
 * the LFO tick and a cleared buffer only (after the DIST tail has run out) */
/* a part's LEVEL and PAN glided a block (to lvl, pan: the part's first block at once), into g: the pan's gains at the
 * block's start and their steps to its end (left, its step, right, its step), the level at its start and its step.
 * (FM V10.8.36) CHORUS MIX: the part's dry down by what it sends to the chorus (MIX 100 and the send whole: the chorus
 * alone). In the flash (mix_part: the RAM code's room) */
static __attribute__((noinline)) void mp_gains(const track_t *t, uint32_t ti, int32_t lvl, int32_t pan, int32_t *g)
{
    int32_t l0, p0, p1, gl, gr;
    if (!mp_seen[ti]) {
        mp_lvl[ti] = lvl;
        mp_pan[ti] = pan;
        mp_seen[ti] = 1;
    }
    l0 = mp_lvl[ti];
    p0 = mp_pan[ti];
    mp_lvl[ti] += (lvl - l0) >> (7 - CTL_LOG2);       /* (a quarter a block of 32: ~3 ms) */
    mp_pan[ti] += (pan - p0) >> (7 - CTL_LOG2);
    if (mp_lvl[ti] - lvl < 256 && lvl - mp_lvl[ti] < 256) mp_lvl[ti] = lvl;   /* (there: exactly) */
    if (mp_pan[ti] - pan < 64 && pan - mp_pan[ti] < 64) mp_pan[ti] = pan;
    g[4] = l0;
    g[5] = (mp_lvl[ti] - l0) >> CTL_LOG2;
    if ((duck_g0 < 32767 || duck_g1 < 32767 || ((duck_e0 | duck_e1) && duck_dp[ti])) && ENGINES[t->engine] != &ENG_DRUM && !((duck_sk >> ti) & 1u))   /* DUCK: the
                                                         * kick's (v1.1b12: here, in the flash; a FUNC part with dk() its
                                                         * own kick, not ducked) */
        g[4] = duck_ramp(l0 >> 8, mp_lvl[ti] >> 8, &g[5], ti);
    p1 = mp_pan[ti];
    gl = 4096 - (p0 > 0 ? p0 >> 2 : 0); gr = 4096 + (p0 < 0 ? p0 >> 2 : 0);   /* (pan << 8: x64 is >> 2) */
    g[0] = gl;
    g[1] = ((4096 - (p1 > 0 ? p1 >> 2 : 0)) - gl) >> CTL_LOG2;
    g[2] = gr;
    g[3] = ((4096 + (p1 < 0 ? p1 >> 2 : 0)) - gr) >> CTL_LOG2;
    if (cho_mix && t->p[P_CHOR]) {
        int32_t f = 4096 - ((cho_mix * t->p[P_CHOR] * 165) >> 9), k;
        for (k = 0; k < 4; k++) g[k] = (g[k] * f) >> 12;
    }
}
static inline __attribute__((always_inline)) void mix_part(track_t *t, uint32_t n)   /* (0.6.78: inlined in both
                                                         * copies of mix_part_m, flash and RAM) */
{
    uint32_t i, c1 = MC_CPU() & 1u;                     /* (0.6.71) on the second core: its own buffers */
    int32_t *b = c1 ? c1_buf : part_buf;
    if ((uint32_t)(t - trk) >= trk_live || ((cpu_pause >> ((uint32_t)(t - trk) % NTRK)) & 1u)) {   /* (BYTE 0.16: or paused, the
                                                         * CPU full) (0.6.18) TRACKS 4: asleep, nothing rendered. (0.6.19) Its
                                                         * voices first fade out over a block (voice_kill: they were
                                                         * cut at once, a click), its mute let go (perform.c) */
        uint32_t k, on = 0;
        for (k = 0; k < NVOICE; k++)
            if (t->v[k].active) {
                if (t->v[k].stage != 4u)
                    voice_kill(&t->v[k]);
                on = 1;
            }
        pf.mg[(uint32_t)(t - trk) % NTRK] = 32768;
        if (!on) {
            mp_seen[(uint32_t)(t - trk) % NTRK] = 0;
            return;
        }
    }
    mod_begin(t);                                       /* the matrix's per-block values into t->p (mod.c) */
    /* (0.7.5) USB IN+OUT: the host's audio came in on the last live track. (V10.56) Only in STEMS+IN now: on IN+OUT an app
     * that monitors what it records (KOALA) sent the FM-1's own output back, mixed in again: a digital feedback loop. The
     * input is heard where an INPUT track takes it (eng_input.c) */
    int uin = uin_on && fx_stems == 2u && !ain_any && (uint32_t)(t - trk) + 1u == trk_live;
    if (track_render(t, b, n)) {
        part_limit((uint32_t)(t - trk) % NTRK, b, n);
        t->tail = (uint8_t)(512u / CTL);
        xm_put((uint32_t)(t - trk), b, n);              /* (JIANT BYTE) its output for the formulas' O1 .. O6 */
    }                                                   /* (tail: blocks of DIST state to run out after the last voice) */
    else if (!uin && (!t->tail || !t->p[P_DIST] || !--t->tail)) {
        mp_seen[(uint32_t)(t - trk) % NTRK] = 0;       /* (silent: the next sound at its LEVEL and PAN) */
        if (MOD.on)
            mod_end(t);
        return;
    }
    {
        uint32_t ti = (uint32_t)(t - trk) % NTRK;
        int32_t lvl = LEVEL_Q12[t->p[P_LEVEL] & 127] << 8, pan = t->p[P_PAN] << 8, lq, dl, gl, gr, dgl, dgr;
        if (t->p[P_APDEP] > 0)                          /* (0.6.9) AUTO PAN */
            pan = clamp(pan + autopan(t, ti, n), -(64 << 8), 63 << 8);
        {                                               /* (LEVEL and PAN glided, the pan's gains: mp_gains, in the flash) */
            int32_t gg[6];
            void (*f)(const track_t *, uint32_t, int32_t, int32_t, int32_t *) = mp_gains;
            FM1_OPAQUE(f);
            f(t, ti, lvl, pan, gg);
            gl = gg[0]; dgl = gg[1]; gr = gg[2]; dgr = gg[3]; lq = gg[4]; dl = gg[5];
        }
        int32_t c = t->p[P_CHOR] * 258, d = t->p[P_DLY] * 258, r = t->p[P_REV] * 258, pk = t->peak;
        int32_t xmax = c > d ? c : d, *ol = c1 ? c1_mix.l : mix_l, *or_ = c1 ? c1_mix.r : mix_r;
        int32_t *sc = c1 ? c1_mix.c : send_c, *sd = c1 ? c1_mix.d : send_d, *sr = c1 ? c1_mix.rv : send_r;
        if (slicer_routes((uint32_t)(t - trk))) {       /* (JIANT 0.6.3) into the SLICER's bus, not the dry mix */
            ol = c1 ? c1_mix.sl : sl_l;
            or_ = c1 ? c1_mix.sr : sl_r;
        }
        xmax = 0x7FFFFFFF / ((xmax > r ? xmax : r) | 1);   /* sends: loud chords at a high LEVEL */
        int32_t pre[CTL];
        if (fx_stems)                                   /* (0.7.1) the part's stem: what it adds to the mix */
            stem_pre(pre, ol, or_, n);
        track_dist(t, b, n);
        track_crush(t, b, n);                           /* (V10.7.33) CRUSH, the track's own */
        if (ott_on(ti)) {                               /* (BYTE ott) OTT, after it (in the flash, through a register) */
            void (*f)(uint32_t, int32_t *, uint32_t) = ott_block;
            FM1_OPAQUE(f);
            f(ti, b, n);
        }
        int32_t pm0 = 32768, pm1 = 32768;               /* (0.6.48: drum_mix's; pf.mg counts only while muting) */
        if ((pf.mute >> (t - trk)) & 1u) {
            pm0 = pf.mg[ti];
            perf_mute((uint32_t)(t - trk), b, n);       /* perform.c: GLO's solo (the others muted) */
            pm1 = pf.mg[ti];
        }
        if ((mix_skip >> ti) & 1u) {                    /* (0.7.1) left out of the mix (rendered: its state runs) */
            if (MOD.on)
                mod_end(t);
            return;
        }
        int32_t lq0 = lq, gl0 = gl, gr0 = gr;           /* (0.7.5: uin_mix, the same ramps) */
        if (dx_xon)                                     /* (0.6.48) IMAGE, SENDs: from the same ramps as below (V10.49: a synth's IMAGE too) */
        {
            int32_t *const sx[3] = {sc, sd, sr};
            drum_mix(ol, or_, n, lq, dl, gl, dgl, gr, dgr, pm0, pm1, sx);
        }
        if ((track_follow_mask >> ti) & 1u) TRACK_FOLLOW(t, b, n);
        for (i = 0; i < n; i++, lq += dl, gl += dgl, gr += dgr) {
            int32_t x = (b[i] * (lq >> 10) + 512) >> 10, a = x < 0 ? -x : x;   /* (tailfix, as JIANT FM V10.8.88) the
                                                         * LEVEL Q10 on the part whole, rounded: 8 loud voices fit as with
                                                         * the pre-shift (b >> 2, LEVEL Q12) it replaces, which dropped the
                                                         * part's two low bits and floored: the tail in steps of up to 4 */
            int32_t xs = clamp(x, -xmax, xmax);         /* sends: mulq15 would overflow */
            if (a > pk)
                pk = a;
            if (c)
                sc[i] += mulq15(xs, c);
            if (d)
                sd[i] += mulq15(xs, d);
            if (r)
                sr[i] += mulq15(xs, r);
            ol[i] += (x * gl) >> 12;
            or_[i] += (x * gr) >> 12;
        }
        if (syn_spr[ti] || spr_w[ti]) {                 /* (V10.7.60) IMAGE off POLY (through a register: the RAM code's reach) */
            void (*f)(uint32_t, const int32_t *, int32_t *, int32_t *, uint32_t, int32_t, int32_t, uint32_t) = mix_spread;
            FM1_OPAQUE(f);
            f(ti, b, ol, or_, n, lq0, dl, syn_spr[ti]);
        }
        uint32_t st = ti;                               /* (0.8.0) the stem the last of the mix goes to */
        if (uin && !t->p[P_MUTE] && !((trk_hush >> ti) & 1u)) {   /* (0.7.5) the host's audio, in its stem too */
            if (fx_stems == 2u) {                       /* (0.8.0) STEMS+IN: in a stem of its own */
                stem_post(ti, pre, ol, or_, n);
                stem_pre(pre, ol, or_, n);
                st = NPART;
            }
            uin_mix(ol, or_, sc, sd, sr, n, lq0, dl, gl0, dgl, gr0, dgr, c, d, r, pm1, &pk);
        }
        t->peak = pk;
        if (fx_stems)
            stem_post(st, pre, ol, or_, n);
    }
    if (MOD.on)
        mod_end(t);                                     /* the stored values back */
}

/* (JIANT 0.5.1) DRUM-X X-MOD's LFO, a block: its cycle RATE's bars or notes of the tempo, on the transport's grid while
 * it plays (ms_clock: in time with the bar), free while stopped; dx_mot_v (eng_drum.c) the MORPH offset, +-DPTH/2 */
static uint32_t dx_mot_free, dx_mot_cyc;
static int32_t dx_mot_sh;
static __attribute__((noinline)) void dx_mot_block(uint32_t n)
{
    static const uint8_t Q8[9] = {0, 64, 32, 16, 8, 4, 2, 1, 1};   /* the cycle in 1/16 notes x 4 .. (1/32: half) */
    uint32_t r = dx_mot[XM_RATE], len, pos, ph, cyc;
    int32_t w;
    dx_mot_free += n;
    if (!r || r > 8u || !dx_mot[XM_DPTH]) {
        dx_mot_v = 0;
        return;
    }
    /* Both branches read the same block's tempo. Avoid the duplicated tempo
     * conversion at the fastest rate, preserving its exact integer period. */
    len = beat_samples();
    len = r == 8u ? len / 8u : len * Q8[r] / 4u;       /* a quarter = 4 sixteenths */
    if (len < 64u)
        len = 64u;
    pos = song.playing ? ms_clock : dx_mot_free;
    cyc = pos / len;
    ph = (uint32_t)(((uint64_t)(pos % len) << 32) / len);
    switch (dx_mot[XM_SHPE]) {
    case 1: w = ph < 0x80000000u ? (int32_t)(ph >> 15) - 32768 : 98303 - (int32_t)(ph >> 15); break;   /* TRI */
    case 2: w = (int32_t)(ph >> 16) - 32768; break;                                                   /* SAW */
    case 3: w = 32767 - (int32_t)(ph >> 16); break;                                                   /* RAMP */
    case 4:                                                                                             /* S&H */
        if (cyc != dx_mot_cyc) {
            dx_mot_rng = dx_mot_rng * 1664525u + 1013904223u;
            dx_mot_sh = (int32_t)(dx_mot_rng >> 16) - 32768;
        }
        w = dx_mot_sh;
        break;
    default: w = osc_sine(ph); break;                                                                  /* SINE */
    }
    dx_mot_cyc = cyc;
    dx_mot_v = (w * dx_mot[XM_DPTH]) >> 16;             /* (+-DPTH / 2) */
}

/* (0.9.8) MENU > USB STEMS: the SLICER as mix_block runs it (with FX ON the returns into it first), traced (slicer.c
 * sl_seg_tr) for stem_fx_block, and the parts it took noted (mix_part put them in its bus: routed, mixed, not left
 * out); out of the RAM code (mix_block calls this or its own two steps) */
static void stem_fx_block(uint32_t n);
static __attribute__((noinline)) void stem_slicer_bus(uint32_t n)
{
    uint32_t i, k;
    stem_sl = 0;
    if (slicer_on())
        for (k = 0; k < NPART; k++)
            if (song.g[G_SLT1 + k] && !((mix_skip >> k) & 1u))
                stem_sl |= (uint8_t)(1u << k);
    if (slicer_fx())                                    /* FX ON: the returns through it (kept for the FX return) */
        for (i = 0; i < n; i++) {
            sl_l[i] += wet[i];
            sl_r[i] += wet[i];
            stem_fx[0][i] = wet[i];
            wet[i] = 0;
        }
    slicer_bus_tr(sl_l, sl_r, n);
    if (slicer_on())                                    /* (into the mix, as mix_block does) */
        for (i = 0; i < n; i++) {
            mix_l[i] += sl_l[i];
            mix_r[i] += sl_r[i];
        }
    stem_fx_block(n);
}
/* (0.7.1) the stems' FX return (fx_stems): the buses' return and sides, after the SLICER. (0.9.8) The parts through the
 * SLICER (stem_sl): each its own sound as the SLICER let it through (its stem at the live gain slicer.c traced, sl_tg),
 * and what the SLICER added besides (its repeats of the whole bus: sl_tl / sl_tr) in the first one's stem, or with FX ON
 * (the returns through it too) in the FX return with the returns at that gain: every part once, the sum the mix (until
 * 0.9.7 a routed part's dry sound was in its stem and again, sliced, in the FX return) */
static __attribute__((noinline)) void stem_fx_block(uint32_t n)
{
    uint32_t i, k, kf = NPART;
    int so = slicer_on(), sfx = so && slicer_fx();
    for (k = 0; k < NPART; k++)
        if ((stem_sl >> k) & 1u) {
            if (kf == NPART)
                kf = k;
            for (i = 0; i < n; i++)
                stem_buf[k][i] = so ? mulq16(stem_buf[k][i], (uint32_t)sl_tg[i] << 1) : 0;   /* (its bus not mixed: none) */
        }
    if (so && kf < NPART && !sfx)
        for (i = 0; i < n; i++)
            stem_buf[kf][i] += (sl_tl[i] + sl_tr[i]) >> 1;
    stem_sl = 0;
    for (i = 0; i < n; i++) {
        int32_t wl = wet[i], wr = wet[i];
        if (sfx) {                                      /* (the returns went into the bus: mix_block kept them here) */
            wl = mulq16(stem_fx[0][i], (uint32_t)sl_tg[i] << 1) + sl_tl[i];
            wr = wl - sl_tl[i] + sl_tr[i];
        } else if (so && kf == NPART) {                 /* (nothing routed: whatever the SLICER still plays) */
            wl += sl_l[i];
            wr += sl_r[i];
        }
        stem_fx[0][i] = wl + fx_sl[i];
        stem_fx[1][i] = wr - fx_sl[i];
    }
}
/* the master with the FX layer's effects between its level and master_out (perform.c) */
static __attribute__((noinline)) void perf_master(int32_t *out, uint32_t n)
{
    uint32_t i;
    int32_t mg = fx_usb_fixed ? MASTER_FULL : (int32_t)song.master_q12;   /* (USB LEVEL FIXED: MASTER after) */
    for (i = 0; i < n; i++) {                           /* (tailfix: the MASTER level Q10 on the mix whole, as master_run) */
        mix_l[i] = ((mix_l[i] + wet[i]) * (mg >> 2)) >> 10;
        mix_r[i] = ((mix_r[i] + wet[i]) * (mg >> 2)) >> 10;
    }
    DSP_PAD2();                                         /* (tailfix: the recorded size, tools/audio_layout.txt) */
    perf_block(mix_l, mix_r, n);
    master_run(out, n, mg, 0);
}

/* (JIANT 0.6.71) the second core (hal/fm1_multicore.h). Each block, while core 0 renders its parts, core 1 renders
 * some synth parts of its own into its own buffers (c1_buf, c1_mix; mod.c, fm6_core.c, voice.c keep theirs a core);
 * they are added in after it is done: the same sum, the same sound as one core. The DRUM parts go together, on one core
 * or the other (DRUM-X's kit and its IMAGE / SEND buffers are one for all; 0.6.71: always core 0). The parts go to
 * whichever core has less to do, by what each took the last blocks (0.6.73: measured; was their sounding voices and
 * engines, mc_split). A core 1 that misread, faulted or did not come back is held for good: its block of those parts is
 * dropped and core 0 renders every part from the next one. REC held at power-on: core 0 alone (mc_off). MENU > ABOUT
 * says which (mc_status) */
#if FELUCCA_DUAL_CORE
#define mc_run(f, a) fm1_mc_run(f, a)
#define mc_wait() fm1_mc_wait()
#define mc_live() (fm1_mc_on != 0)
#else
#ifndef MC_HOST_ASYNC
static int mc_run(void (*f)(uint32_t), uint32_t a)      /* (the host: at once, as core 1) */
{
    if (!mc_host)
        return 0;
    mc_host_cpu = 1;
    f(a);
    mc_host_cpu = 0;
    return 1;
}
static int mc_wait(void) { return 0; }
#endif
#define mc_live() (mc_host != 0)
#endif
static volatile uint8_t mc_off;                          /* REC held at power-on: one core this session (main.c) */
static volatile int8_t mc_cur = -1;                      /* the part core 1 is in (a job given up: its matrix put back) */
static uint8_t mc_mask_last;                             /* the parts core 1 had the last block (MENU > ABOUT, tests) */
static uint32_t mc_jobs;                                 /* (0.6.72) blocks core 1 rendered parts in (console status) */
static void mix_part_m(track_t *t, uint32_t n);         /* (below) */
#define MC_FX 0x80u                                       /* (0.6.75) mc_job: the buses too */
#if FELUCCA_HOTRAM
static void fx_run0(uint32_t n);                         /* (below) */
#define fx_run fx_run0                                   /* (the tests' name for it) */
static void mix_part_m0(track_t *t, uint32_t n);         /* (below; devcpu: core 1's parts too) */
#define mix_part_c1 mix_part_m0
#else
#define mix_part_c1 mix_part_m
static void fx_run(uint32_t n);                          /* (below) */
#endif
static __attribute__((noinline)) void mc_job(uint32_t a)  /* core 1: the buses (MC_FX), the parts of mask a & 0x3F, a >> 8
                                                         * samples */
{
    uint32_t i, n = a >> 8;
    if (a & MC_FX)
        fx_run0(n);                                     /* (0.9.9-beta4) the RAM copy on this core too: its block code (the
                                                         * delay, the reverbs, the chorus) is in RAM for either core now
                                                         * (build.py HOT_FNS), out of the I-cache the engines share */
    for (i = 0; i < n; i++)
        c1_mix.l[i] = c1_mix.r[i] = c1_mix.c[i] = c1_mix.d[i] = c1_mix.rv[i] = c1_mix.sl[i] = c1_mix.sr[i] = 0;
    for (i = 0; i < NPART; i++)
        if ((a >> i) & 1u) {
            mc_cur = (int8_t)i;
            mix_part_c1(&trk[i], n);                    /* (devcpu) the RAM copy, as the buses': one copy for both cores,
                                                         * out of the I-cache (was a second, inlined in mc_job, in the flash) */
        }
    mc_cur = -1;
}
static uint32_t mc_cost(const track_t *t)               /* a part's share of the work, roughly: its voices by engine */
{
    const engine_t *e = ENGINES[t->engine];
    uint32_t k, v = 0, w = ENG_IS_MATH(e) ? math_music_cost(t) : 3u;   /* (JIANT BYTE: FM6 retired) */   /* (V10.7.36: WEST 3) */
    for (k = 0; k < NVOICE; k++)
        v += t->v[k].active;
    return v ? 1u + v * w : 0u;
}
/* (0.6.73) what each part really took, measured as it renders (on either core: TIMER4, 24 MHz), smoothed over a few
 * blocks; the split goes by it, the voices only breaking ties and starting a part that was silent (the host has no
 * clock: the voices alone) */
#if FELUCCA_DUAL_CORE
#define MC_TICKS() fm1_mc_ticks()
#define MC_VW 24u                                        /* a voice-weight unit in ticks (~1 us) */
#else
#define MC_TICKS() 0u
#define MC_VW 1u
#endif
static uint32_t mc_tk[NTRK], mc_fx_tk;                  /* (and the buses': fx_run) */
static uint32_t mc_pk[NTRK + 1u];                       /* (BYTE, CPU) the peaks: a part's (and [NTRK] the buses') dearest
                                                         * block, falling ~1/1000 a block (ABOUT: what makes PEAK) */
#define MC_PEAK(k, d) (mc_pk[k] = (d) > mc_pk[k] ? (d) : mc_pk[k] - (mc_pk[k] >> 10))
#ifndef CPU_LINES_PART
#define CPU_LINES_PART(i, v) ((void)0)                   /* (tests/cpu_lines_test.c: a part's block marked, the lines model) */
#endif
static inline __attribute__((always_inline)) void mix_part_t(track_t *t, uint32_t n)   /* mix_part, timed */
{
    uint32_t t0 = MC_TICKS(), i = (uint32_t)(t - trk) % NTRK, d;
    CPU_LINES_PART(i, 1);
    mix_part(t, n);
    CPU_LINES_PART(i, 2);
    d = MC_TICKS() - t0;
    mc_tk[i] = d > mc_tk[i] ? mc_tk[i] + ((d - mc_tk[i]) >> 1) : mc_tk[i] - ((mc_tk[i] - d) >> 3);   /* (up fast) */
    MC_PEAK(i, d);
}
static void mix_part_m(track_t *t, uint32_t n) { mix_part_t(t, n); }   /* (core 1: from the flash) */
#if FELUCCA_HOTRAM                                       /* (0.6.78) core 0's copy, in RAM (app.ld .hot_text) */
static __attribute__((noinline)) void mix_part_m0(track_t *t, uint32_t n) { mix_part_t(t, n); }
#else
#define mix_part_m0 mix_part_m
#endif
/* the parts for core 1 this block (a bit each): whichever core has less to do takes the dearest left. The DRUM parts
 * go together, as one (DRUM-X's kit and its IMAGE / SEND buffers are one for all): on one core or the other */
/* Shared rng() also supplies GRAIN on core 1. A first-three-part LFO that may draw must follow the buses there.
 * Modulated / synced rates and preset fades are conservative: their effective rate is resolved inside the part. */
static int mc_rng_part(uint32_t i)
{
    const track_t *t = &trk[i];
    uint32_t k;
    if (i >= LFO_SHARED_RNG) return 0;
    if (t->xf_on || t->p[P_LRATE] < 0) return 1;
    for (k = 0; k < NMSLOT; k++)
        if (t->p[P_M1SRC + 3u * k] && t->p[P_M1AMT + 3u * k] && t->p[P_M1DST + 3u * k] == MD_RATE)
            return 1;
    return t->lfo_ph + LFO_INC[t->p[P_LRATE] & 127] < t->lfo_ph;
}
/* LANG OFF with BREATH exactly zero never consumes or writes breath noise.
 * Note-on RNG runs before dispatch. Fades and a live matrix destination that
 * could open BREATH remain grouped, regardless of the stored zero value. */
static int mc_voice_noise(const track_t *t)
{
    uint32_t k;
    if (t->p[P_VLANG] || t->p[P_E5] || t->xf_on) return 1;
    for (k = 0; k < NMSLOT; k++)
        if (t->p[P_M1SRC + 3u*k] && t->p[P_M1AMT + 3u*k] &&
            t->p[P_M1DST + 3u*k] == MD_E1 + 5u) return 1;
    return 0;
}
/* The greedy measured-cost split keeps dependency groups together: DRUM's kit, VOICE's breath noise, AUTO PAN's
 * random stream. Shared-rng LFOs follow the buses on core 1. As in SLOOP's units_split, ownership outranks cost. */
#ifndef MC_C0                                            /* (v1.4.5) core 0's own work a block (the events, LIFE, the mix and
                                                         * the master; ~120 us on the FM-1), in mc_tk's units: 0, the buses
                                                         * on core 1 always (the host's voice-count split, as before) */
#define MC_C0 (FELUCCA_DUAL_CORE ? 120u * MC_VW : 0u)
#endif
static __attribute__((noinline)) uint32_t mc_split(uint32_t c1)   /* c1: what core 1 has already (0.6.75: the buses);
                                                         * the parts for core 1, MC_FX: the buses too */
{
    uint32_t i, j, k, c0 = 0, mask = 0, fixed = 0, cost[NPART], unit[NPART], dep[3] = {0, 0, 0}, left = 0;
    for (i = 0; i < NPART; i++) {
        const track_t *t = &trk[i];
        uint32_t bit = 1u << i;
        unit[i] = bit; cost[i] = 0;
        if (ENGINES[t->engine] == &ENG_DRUM) dep[0] |= bit;
        if (0 /* (BYTE: never) */ && mc_voice_noise(t)) dep[1] |= bit;
        if ((t->p[P_APDEP] && t->p[P_APWAVE] >= 4) || t->xf_on) dep[2] |= bit;
        if (mc_rng_part(i)) fixed |= bit;
        /* Parts put to sleep still fade: render that transition serially, including voice_kill's counters. */
        if (i >= trk_live)
            for (k = 0; k < NVOICE; k++)
                if (t->v[k].active) return ((1u << NPART) - 1u) | MC_FX;
    }
    for (k = 0; k < NELEM(dep); k++) {
        uint32_t group = 0, first = NPART;
        for (i = 0; i < NPART; i++)
            if (unit[i] & dep[k]) {
                if (first == NPART) first = i;
                group |= unit[i]; unit[i] = 0;
            }
        if (first < NPART) unit[first] = group;
    }
    for (i = 0; i < NPART; i++) {
        for (k = 0; k < NPART; k++)
            if ((unit[i] >> k) & 1u) {
                uint32_t v = mc_cost(&trk[k]);
                if (v) cost[i] += mc_tk[k] + v * MC_VW;
            }
        if (unit[i] & fixed) {
            mask |= unit[i]; c1 += cost[i];
        } else if (cost[i]) {
            left |= 1u << i;
        }
    }
#if MC_C0
    {   /* (v1.4.5, CPU) the buses (and the parts that follow them) on core 0 instead, when that leaves the busier core
         * less: one part dearer than the rest (the 101 song's 4-voice WAVE pad with LIFE, ~0.8 ms) then has core 1 to
         * itself, core 0 its own block's work (MC_C0) and the buses; was always beside core 0's work (~70 % of a block).
         * The same sound either way, as with core 1 off (fx_run0 where it was) */
        uint32_t lb = left, m1 = 0, b0 = MC_C0 + c1, b1 = 0, a0 = MC_C0, a1 = c1;
        while (lb) {
            for (j = NPART, i = 0; i < NPART; i++)
                if (((lb >> i) & 1u) && (j == NPART || cost[i] > cost[j]))
                    j = i;
            lb &= ~(1u << j);
            if (a1 < a0) { a1 += cost[j]; mask |= unit[j]; } else a0 += cost[j];   /* (as below: the buses on core 1) */
            if (b1 < b0) { b1 += cost[j]; m1 |= unit[j]; } else b0 += cost[j];     /* (the buses on core 0) */
        }
        if ((b0 > b1 ? b0 : b1) < (a0 > a1 ? a0 : a1))
            return m1;                                  /* (the parts that follow the buses with them, core 0's) */
        return mask | MC_FX;
    }
#endif
    while (left) {
        for (j = NPART, i = 0; i < NPART; i++)
            if (((left >> i) & 1u) && (j == NPART || cost[i] > cost[j]))
                j = i;
        left &= ~(1u << j);
        if (c1 < c0) {
            c1 += cost[j];
            mask |= unit[j];
        } else {
            c0 += cost[j];
        }
    }
    return mask | MC_FX;
}
/* (0.6.75) the buses, a block behind: on the sends of the block before (fxq_*), their return into fx_wet, their sides
 * into fx_sl (the right's: its negative); mix_block puts them in the mix. On core 1 while core 0 renders its parts (mc_job), else on core
 * 0 at the same place: the same sound either way (a block, 0.7 ms, later than before 0.6.75: inaudible) */
/* (0.6.76) out of range: the buses' return or side past FX_SANE, 2^20. The most they reach: ~45000 at any setting,
 * ~290000 with any word of their state (fx) wrong (their lines are 16-bit and clamped: nothing grows through the
 * feedback); core 1's known misread, 0x00200000 in a 32-bit load (a send, a sum, a spilled value), is 2^21. The bias +
 * OR: one bit test for the whole block */
#define FX_SANE (1u << 20)
static volatile uint8_t fx_bad;
static uint32_t fx_trips;                                /* (console status: fx_trips) */
static int fx_insane(uint32_t n)
{
    uint32_t i, m = 0;
    for (i = 0; i < n; i++)                             /* (the right side: -fx_sl) */
        m |= ((uint32_t)fx_wet[i] + FX_SANE) | ((uint32_t)fx_sl[i] + FX_SANE);
    return m >= 2u * FX_SANE;
}
static inline __attribute__((always_inline)) void fx_run_t(uint32_t n)
{
    uint32_t i, t0 = MC_TICKS(), d;
    for (i = 0; i < n; i++)
        fx_sl[i] = 0;
    if (!fx_choke_run(n))                               /* (v1.4a2: ALIEN's choke clearing the lines) */
        fx_buses(fxq_c, fxq_d, fxq_r, fx_wet, n);
    if (fx_insane(n))
        fx_bad = 1;                                     /* (mix_block: fx_trip) */
    d = MC_TICKS() - t0;
    mc_fx_tk = d > mc_fx_tk ? mc_fx_tk + ((d - mc_fx_tk) >> 1) : mc_fx_tk - ((mc_fx_tk - d) >> 3);
    MC_PEAK(NTRK, d);
}
#if FELUCCA_HOTRAM                                       /* (0.6.78) the copy in RAM: core 0's; 0.9.9-beta4: core 1's too */
static __attribute__((noinline)) void fx_run0(uint32_t n) { fx_run_t(n); }
#else
static void fx_run(uint32_t n) { fx_run_t(n); }         /* (from the flash) */
#define fx_run0 fx_run
#endif

static __attribute__((noinline)) void mc_join(uint32_t n)   /* core 1's parts into the mix */
{
    uint32_t i;
    for (i = 0; i < n; i++) {
        mix_l[i] += c1_mix.l[i];
        mix_r[i] += c1_mix.r[i];
        send_c[i] += c1_mix.c[i];
        send_d[i] += c1_mix.d[i];
        send_r[i] += c1_mix.rv[i];
        sl_l[i] += c1_mix.sl[i];
        sl_r[i] += c1_mix.sr[i];
    }
}
static int8_t mc_lost_at = -1;                          /* (BYTE) the part core 1 had when it was given up (ABOUT) */
static __attribute__((noinline)) void mc_lost(void)    /* core 1 given up mid-job: a part's matrix values put back */
{
    int32_t k = mc_cur;
    mc_lost_at = (int8_t)(k >= 0 && k < (int32_t)NPART ? k : 9);
    if (k >= 0 && k < (int32_t)NPART && mod_c[1].on) {
        mod_c[0] = mod_c[1];
        mod_end(&trk[k]);
    }
    mc_cur = -1;
#if FELUCCA_DUAL_CORE
    fm1_mc_bar_set();                                    /* one core until power-off (hal/fm1_multicore.h) */
#endif
}

/* (0.6.76) the buses went out of range (fx_run): their block muted, every line and state of theirs silenced (one
 * long block, once), and core 1 given up as a wrong read if it ran them: a wrong word in a reverb's or the delay's
 * state could ring for seconds or grow through the feedback; no check word can catch that */
static __attribute__((noinline)) void fx_trip(uint32_t c1, uint32_t n)
{
    uint32_t i;
    for (i = 0; i < n; i++)
        fx_wet[i] = fx_sl[i] = 0;
    for (i = 0; i < CTL; i++)
        fxq_c[i] = fxq_d[i] = fxq_r[i] = 0;
    for (i = 0; i < DLY_LEN; i++)
        dly_buf[i] = 0;
    memset(&dlo, 0, sizeof dlo);                         /* (0.8.4: the delay's half-band filters; a rate change left) */
    fx.dsw = 0; fx.din_g = 0;
    for (i = 0; i < CHO_LEN; i++)
        cho_buf[i] = 0;
    cho_zeros = CHO_LEN;
    rev_clear();                                         /* (the pre-delay's line too: rev_x) */
    fx.dt1 = fx.dt2 = fx.rt1 = fx.rt2 = 0;
    fx.dly_lp = fx.dly_hp = fx.rf_lp = fx.cl_lp = fx.cl_half = 0;
    dly_used = 0;
    rest_ph = 6;                                         /* (all of it silenced here) */
    fx_bad = 0;
    fx_trips++;
    if (c1) {
#if FELUCCA_DUAL_CORE
        fm1_mc_lost = 1u;                                /* CORES 1 (BAD READ) */
        fm1_mc_hold();
#else
        mc_host = 0;
#endif
        mc_lost();
    }
}

static const char *mc_status(void)                      /* MENU > ABOUT's line */
{
#if FELUCCA_DUAL_CORE
    static const char *const LOST[4] = {"CORES 1 (SINCE A FAULT)", "CORES 1 (BAD READ)", "CORES 1 (NO ANSWER)",
                                        "CORES 1 (FAULT)"};
    if (fm1_mc_on)
        return "CORES 2";
    if (mc_off)
        return "CORES 1 (REC AT POWER-ON)";
    if (fm1_mc_lost)
        return LOST[fm1_mc_lost & 3u];
    return fm1_mc_barred() ? LOST[0] : "CORES 1 (NO START)";
#else
    return mc_host ? "CORES 2" : "CORES 1";
#endif
}

/* (JIANT BYTE) the macros' equations (mod.c mac_eval) a block: the song's position in beats (Q16); stopped, their own
 * clock. Out of mix_block (its code in RAM, at its limit) */
static __attribute__((noinline)) void mac_tick(uint32_t n)
{
    uint32_t s16 = div_samples(2), b;
    if (song.playing && clk_pos != CLK_START)           /* (32 bits: a 1/16 under 2^16 samples; the position wraps, the
                                                         * equations are periodic) */
        b = ((uint32_t)clk_n << 16) + ((uint32_t)clk_pos << 16) / (s16 ? s16 : 1u) >> 2;
    else
        b = mac_free += (n << 16) / (beat_samples() | 1u);
    mac_eval(b);
    deq_beat = b;                                       /* (JIANT BYTE) the formula effects' p */
    xm_turn();                                          /* (JIANT BYTE) cross-mod: the parts' last block for this one */
}
static __attribute__((noinline)) void mix_block(int32_t *out, uint32_t n)   /* (0.6.71: kept out of the ISR's
                                                                               * body, as before: target_budget.py) */
{
    FVM_HOST_SERVE();                                   /* (c1fault: no compile in here; the host's main loop, and */
    FVM_AUDIO_SCOPE();                                  /* its check) */
    uint32_t i, c1m = 0, c1j = 0;
    int perf;
    int32_t mg = fx_usb_fixed ? MASTER_FULL : (int32_t)song.master_q12;   /* (USB LEVEL FIXED: MASTER after) */
    for (i = 0; i < n; i++)
        send_c[i] = send_d[i] = send_r[i] = mix_l[i] = mix_r[i] = sl_l[i] = sl_r[i] = 0;
    if (fx_stems)                                       /* (0.7.1) a part not mixed this block: a silent stem */
        memset(stem_buf, 0, sizeof stem_buf);
    {
        uint32_t sn = seq_time(n);                      /* (FM V10.8.40) the sequencer's block */
        pfx_block(sn, (perf_kill ? 0u : (perf_held | perf_latched) & PF_NOTES) | scene_pfx);   /* (V10.7.36: LIFE MAX too) */
        mac_tick(n);                                    /* (JIANT BYTE) the macros' equations (below, in flash) */
        clay_tick(n);                                   /* (BYTE) DRONE CLAY: its modulators, its drone (seq.c clay.c) */
        events_block(sn);
    }
    if (song.playing)                                   /* (JIANT) the modulation sequences' clock (mod.c): the block's end on
                                                         * the transport's grid (through tempo changes, an external clock) */
        ms_clock = clk_pos == CLK_START ? ms_clock + n : clk_n * div_samples(2) + clk_pos + n;
    macro_master();                                     /* CLIP / PNCH with the matrix (mod.c) */
    dx_mot_block(n);                                    /* (0.5.1) DRUM-X X-MOD's LFO */
    master_begin();
    duck_block();
    perf = perf_begin(n);                               /* the FX hold layer at work (perform.c) */
    { void (*f)(uint32_t)=life_formula_block; FM1_OPAQUE(f); f(trk_hush); }
    if (!mc_off && mc_live()) {                         /* (0.6.71) core 1 at its parts meanwhile; (0.6.75) and the buses */
        c1m = mc_split(mc_fx_tk + 4u * MC_VW);
        if (mc_run(mc_job, c1m | n << 8))
            c1j = 1;
        else
            c1m = 0;
    }
    if (!(c1m & MC_FX))
        fx_run0(n);                                     /* (0.6.75) the buses here: one core (v1.4.5: or core 1 at a part
                                                         * dearer than they are, mc_split) */
    for (i = 0; i < NPART; i++)
        if (!((c1m >> i) & 1u))
            mix_part_m0(&trk[i], n);
    if (c1j) {
        if (!mc_wait()) {
            if (c1m & ((1u << NPART) - 1u))
                mc_join(n);
            mc_jobs++;
        } else {
            mc_lost();                                  /* (its parts' block and the buses' dropped; one core from here) */
            for (i = 0; i < NPART; i++)
                if ((c1m >> i) & 1u) track_pk[i] = 0;
            if (c1m & MC_FX)
                for (i = 0; i < n; i++)
                    fx_wet[i] = fx_sl[i] = 0;
        }
    }
    if (fx_bad)
        fx_trip(c1j && (c1m & MC_FX), n);               /* (core 1 given up if it ran them) */
    mc_mask_last = (uint8_t)(c1m & ((1u << NPART) - 1u));
    pfx_end();                                          /* (DEC- / DEC+ back; LIFE MAX's; JIANT BYTE: CAOS MAX's. punchfx:
                                                         * its tests moved into it, in the flash: the room in the RAM code
                                                         * for track_crush's BITS test) */
    if (perf)
        perf_pre(mix_l, mix_r, sl_l, sl_r, send_d, send_r, n);   /* (THROW: the SLICER's bus too) */
    fx_choke_gain(n);                                   /* (v1.4a2) ALIEN's choke: the returns to silence */
    for (i = 0; i < n; i++) {                           /* (0.6.75) the buses' return and sides (the block before's sends); */
        wet[i] = fx_wet[i];                             /* this block's sends for the next */
        mix_l[i] += fx_sl[i];
        mix_r[i] -= fx_sl[i];                          /* (FM V10.8.81: the right side minus the left's, always) */
        fxq_c[i] = send_c[i];
        fxq_d[i] = send_d[i];
        fxq_r[i] = send_r[i];
    }
    if (fx_stems) {                                     /* (0.9.8) the same, traced: each part through it its own */
        stem_slicer_bus(n);                             /* stem; (0.7.1) and the stems' FX return (stem_fx_block) */
    } else {
        if (slicer_fx())                                /* (JIANT 0.6.3) FX ON: the returns through the SLICER */
            for (i = 0; i < n; i++) {
                sl_l[i] += wet[i];
                sl_r[i] += wet[i];
                wet[i] = 0;
            }
        slicer_bus(sl_l, sl_r, n);                      /* (its clock always; the bus when on) */
        if (slicer_on())
            for (i = 0; i < n; i++) {
                mix_l[i] += sl_l[i];
                mix_r[i] += sl_r[i];
            }
    }
    if (song.g[G_DJF] || djf.mode)                      /* (0.9.1) the DJ FILTER; centred and out: not run */
        djf_block(n);
    if (tape_v[0] || tape_v[1] || tp.drv || tp.wow) {   /* (0.9.9-snd8) TAPE; both 0 (and settled): not run */
        void (*f)(uint32_t) = tape_block;
        FM1_OPAQUE(f);                                  /* (through a register: mix_block runs from RAM, tape_block is in
                                                         * the flash past the tables, out of a direct call's reach) */
        f(n);
    }
    (void)bal_block;                                    /* (BYTE, the owner: BALANCE out, never run) */
    if (eq_v[0] || eq_v[1] || eq_v[2] || eq_v[3] || eqs.g[0] || eqs.g[1] || eqs.g[2] || eqs.g[3]) {   /* (p9) the EQ */
        void (*f)(uint32_t) = eq_block;
        FM1_OPAQUE(f);                                  /* (as tape_block: out of the RAM code's direct reach) */
        f(n);
    }
    if (clip_g)
        clip_block(n);
    lev_block(n);                                       /* (JIANT 0.5) the leveler: the loudness held */
#ifdef HOST_MASTER_TAP
    HOST_MASTER_TAP(n);                                 /* (tailfix, the hosts' tests: the master's input, mix_l + wet,
                                                         * before master_run leaves the DAC's bits in mix_l) */
#endif
    if (perf) {
        perf_master(out, n);
        return;
    }
    master_run(out, n, mg, 1);
}
