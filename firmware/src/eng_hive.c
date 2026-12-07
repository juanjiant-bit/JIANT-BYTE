/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Juan Ignacio Antonucci (Juan Jiant) */
/* (BYTE 0.17; v1.1b9 the strings; v1.4.4 the owner: "Me gusta la hive nueva", hive_research's CUERPO) HIVE: a body that
 * something BYTE makes strikes or blows. The source (SOURCE): a MATH formula (B01..B48, as MATH runs them: the FVM, at GRAIN's rate), the
 * other parts (TRACK: their sound of the block before, xm_buf, as the formulas read O1..O6: the song plays it) or a pad
 * of the DRUM-W kit (PAD: dx_run_fx, the kit's own). The body (MATERIAL): twelve modes, DRUM-W's two-mode snare head
 * made twelve, each a resonator at its ratio of the note (BAR BELL SKIN PLATE GLASS WOOD; BYTES: the ratios the
 * formula's own bytes), or the strings (STRNG: the four strings of HIVE before, tuned by TUNE, the keys held, the
 * source theirs). Four pages, the signal's way:
 *   BODY    MATERIAL, DECAY (E1: T60 30 ms .. 30 s, the material's own; STRNG: as before, 101..127 SELF), BRIGHT (E6:
 *           the upper modes' decay and the strike's hardness; STRNG: TONE), STIFF (E4: the modes stretched; STRNG: as
 *           before)
 *   STRIKE  SOURCE, FORMULA / LISTEN / PAD (the source's pick), GRAIN (E3: the formula's rate 500 Hz .. 122 kHz; TRACK:
 *           LEVEL, its input; PAD: PITCH), LENGTH (E5: the strike 0.5 ms .. 120 ms; 96..127 BLOW: the source on while
 *           the key is held, louder up the knob)
 *   TOUCH   PLACE (E7: where it is struck, its nodes quieter), SPREAD (E2: the modes detuned; STRNG: SWARM), BITE (E8:
 *           the body driven into a saturation; STRNG: inside the loop), TUNE (STRNG: the strings' intervals) or VAR
 *           (the formula's variable, BYTES' instrument)
 *   MOTION  the track's LFO RATE, LFO DEST SHAPE (SPREAD), LFO DEST FILTER (BRIGHT), ENV DEST FILTER (BRIGHT)
 * A body each voice (up to HV_NB), the part's COMB line its memory (voice.c comb_buf: the modes' states, each body's
 * PAD), at 22 kHz (the output read between its samples); the modes past 6.6 kHz left out. Each mode a "magic circle"
 * (a += f b, b = r b - f a), its products' remainders carried (no dead band: a tail as long as DECAY says), its decay
 * per sample (short) or per block in Q30 (long: no step), its input clamped (no overflow). The strings (STRNG) are the
 * part's (one set, the keys held tune them: the first key, the newest), in the same line, the source's from the first
 * voice sounding, the voices' highest level theirs.
 * Memory (no RAM of its own): the COMB line (2 KB) and the part's DRUM-X kit row (eng_drum.c drum_kit, 896 B: hv_st_t,
 * the knobs as heard, the strings' state and source); each voice's source in its own state (voice_t s[]). Both rows
 * cleared when the part's voices end and when the engine changes, as each owner expects them.
 * A project, a user sound of before (no 'H' 'C' / UP_HC_MARK: HIVE's strings, its knobs as they were) is converted as
 * it loads (hv_convert: STRNG, its STRIKE a formula, BOW the BLOW, HOLD the part's DRONE, BLOOM its delay's send). */
#define HV_N 4u
#define HV_LINE COMB_LEN                                 /* (the line the strings share) */
#define HV_MAGIC 0x48495643u
#define HV_GAIN 8192                                     /* the strings' level (Q12: x 2) */
#define HV_NM 12u                                        /* a body's modes */
#define HV_NB 4u                                         /* bodies: one a voice (ENG_HIVE.poly) */
#define HV_FMAX 644245094u                               /* a mode's highest: 6.6 kHz, 0.3 of the body's rate (a 44.1 kHz
                                                          * phase step: its circle's swing at most x 1.7) */
#define HV_LIM 12000                                     /* a mode's b while it is driven (its a: x 1.7 at most, 3.2 at
                                                          * worst; x f: < 2^31) */
enum { HM_BAR, HM_BELL, HM_SKIN, HM_PLATE, HM_GLASS, HM_WOOD, HM_BYTES, HM_STRING, HM_N };
enum { HX_MATH, HX_TRACKS, HX_PAD, HX_N };
/* the materials' modes: each one's place above the note (1/16 semitone: 192 an octave) */
static const int16_t HV_RR[HM_BYTES][HV_NM] = {
    {0, 281, 467, 607, 718, 810, 889, 959, 1021, 1077, 1128, 1174},   /* BAR: a free bar (1 2.76 5.40 8.93 ..) */
    {-192, 0, 47, 113, 192, 255, 271, 305, 395, 469, 531, 583},     /* BELL: the hum, the strike, the tierce .. */
    {0, 129, 210, 230, 270, 297, 318, 347, 355, 359, 388, 394},       /* SKIN: a membrane (1 1.59 2.14 ..) */
    {0, 95, 192, 223, 288, 319, 356, 384, 392, 415, 446, 467},        /* PLATE */
    {0, 233, 401, 524, 620, 700, 768, 828, 883, 932, 977, 1018},      /* GLASS: a bowl (1 2.32 4.25 6.63 ..) */
    {0, 114, 257, 383, 447, 527, 573, 614, 669, 708, 763, 828},       /* WOOD */
};
/* each material: its decay (log2 of DECAY's time, Q4), how much faster its upper modes die (Q6 octaves of time an octave
 * up), its own spread (1/16 st) */
static const int8_t HV_MP[HM_BYTES + 1u][3] = {
    {0, 38, 0}, {16, 19, 2}, {-16, 58, 0}, {8, 26, 3}, {24, 10, 4}, {-16, 64, 0}, {0, 32, 1}};
static const int8_t HV_SPD[HV_NM] = {0, 40, -56, 23, -31, 61, -12, 47, -64, 9, -44, 33};   /* SPREAD's share a mode */
typedef struct {                                         /* a source (a voice's s[], the strings' hv_st_t) */
    uint32_t t;                                          /* the formula's time, Q8 */
    uint32_t tt;                                         /* 44.1 kHz samples since the touch */
    int32_t env;                                         /* the strike's level (Q15) */
    int32_t lp, dc;                                      /* BRIGHT's low-pass, the DC out */
    int32_t xh;                                          /* the byte held, bipolar (Q14) .. */
    uint32_t ti;                                         /* .. at the formula's time ti */
    uint16_t vel;                                        /* the touch's velocity */
} hv_ex_t;
_Static_assert(sizeof(hv_ex_t) <= sizeof(((voice_t *)0)->s), "HIVE: a voice's source in its state");
#define HV_FC 32u
typedef struct {                                         /* the formula's bytes at b .. b + HV_FC - 1 (hv_look) */
    uint32_t b;
    uint16_t k;                                          /* .. its formula and VAR (+1; 0: none) */
    uint8_t v[HV_FC];
    uint8_t pad[2];
} hv_fc_t;
typedef struct {                                         /* a body (the COMB line: HV_NB of them) */
    int32_t a[HV_NM], b[HV_NM];                          /* each mode's two states */
    uint16_t ea[HV_NM], eb[HV_NM];                       /* .. their products' remainders */
    uint16_t f[HV_NM], r[HV_NM], g[HV_NM], g2[HV_NM];    /* .. its coefficients (Q15: the circle's f, the decay a
                                                          * sample, the strike's and the blow's gains) */
    int32_t A[HV_NM];                                    /* .. its decay a block (Q30; 0: a sample's, r) */
    int16_t rq[HV_NM];                                   /* BYTES' places, from the formula's bytes */
    uint8_t lev[HV_NM];                                  /* each mode's level (the screen) */
    uint32_t key;                                        /* the coefficients' inputs (none changed: kept) */
    uint16_t rk;                                         /* BYTES' formula and VAR (+1) */
    uint8_t nm, ph;                                      /* the modes in use; the output's place between two samples */
    int32_t y0, y1;                                      /* the output's last two samples */
    int32_t dc;                                          /* its DC (BITE's, of a lopsided swing: out, ~3 Hz) */
    dx_voice_t xv;                                       /* PAD's hit */
    hv_fc_t fc;                                          /* its formula's bytes */
} hv_bd_t;
_Static_assert(HV_NB * sizeof(hv_bd_t) <= sizeof comb_buf[0] && sizeof(hv_bd_t) % 4u == 0u, "HIVE: its bodies in the COMB line");
typedef struct {
    uint32_t magic;                                      /* HV_MAGIC: the rows are HIVE's (else cleared at the next use) */
    uint16_t base[HV_N], cap[HV_N], w[HV_N];             /* (STRNG) each string's place in the line, its length, its write */
    int16_t o[HV_N];                                     /* .. its last sample read (its partner's SWARM) */
    int32_t lp[HV_N], dc[HV_N], ge[HV_N];                /* .. its loop's low-pass and high-pass (Q8 finer), its gain's
                                                          * rounding (Q15) */
    int32_t per[HV_N];                                   /* .. its loop's length now, Q8 samples (glided to the note's) */
    int32_t ap[HV_N][2];                                 /* .. STIFF's two allpasses */
    int16_t cav[HV_N];                                   /* .. their coefficient as the last block ended (ramped) */
    uint8_t sh, ph, n1, n2;                              /* the strings' rate FS >> sh; the output's place between two of
                                                          * their samples; the pairs' notes (n2 0: both from n1) */
    uint8_t lay, duck, tn, kind;                         /* laid out; blocks of a relayout's dip; the note touched; the
                                                          * line's use (1 the strings, 2 the bodies, 0 none yet) */
    uint8_t nk, own, smon, rl;                           /* the keys held at the last block; the voice playing the strings;
                                                          * sm set; (BYTE relief) the bodies at six modes */
    int32_t y0, y1, amp;                                 /* the strings' last two samples, their level as the block ended */
    int16_t sm[8];                                       /* E1..E8 as heard (Q8: each a block a quarter of the way to its
                                                          * knob, the matrix's moves too: no zipper) */
    int16_t lv[HV_N + 2u];                               /* the strings' levels (SWARM's depth, the screen) */
    hv_ex_t ex;                                          /* the strings' source */
    dx_voice_t xv;                                       /* .. its PAD */
    hv_fc_t fc[2];                                       /* .. its formula's bytes (PLACE's a little earlier) */
    uint32_t ck;                                         /* (STRNG) the loops' values below for these notes and knobs */
    int32_t cgk[HV_N], ckh[HV_N], cca[HV_N], cT[HV_N];   /* .. each string's gain, high-pass, allpasses, length (hv_prep) */
} hv_st_t;
_Static_assert(sizeof(hv_st_t) % 4u == 0u && sizeof(hv_st_t) <= sizeof drum_kit[0], "HIVE: its state in a kit row");
static hv_st_t *hv_of(uint32_t tr) { return (hv_st_t *)(void *)drum_kit[tr % NTRK]; }
static hv_bd_t *hv_bd(uint32_t tr, uint32_t k) { return (hv_bd_t *)(void *)comb_buf[tr % NTRK] + (k & (HV_NB - 1u)); }
static void hv_clear(uint32_t tr)
{
    memset(drum_kit[tr % NTRK], 0, sizeof drum_kit[0]);
    memset(comb_buf[tr % NTRK], 0, sizeof comb_buf[0]);
    wf[tr % NTRK].key = 0;                               /* (waveframes) a WAVE part's frames there, gone */
    wf[tr % NTRK].use = 0;
}
static hv_st_t *hv_get(uint32_t tr)
{
    hv_st_t *s = hv_of(tr);
    if (s->magic != HV_MAGIC) {
        hv_clear(tr);
        s->magic = HV_MAGIC;
        s->sh = 1;
        s->own = 0xFFu;
    }
    return s;
}

/* N_HVPAIR (TUNE): core.h PNE. The four strings in cents from the root: the first pair's root and partner, the
 * second's (two keys: the second pair from the newest, its partner as far above it) */
static const int16_t HV_PAIR[8][HV_N] = {
    {0, 702, 1200, 1404},                                /* 5+9: root, fifth, octave, ninth */
    {0, 0, 1200, 1200},                                  /* UNI: two unisons an octave apart (SWARM beats them) */
    {0, 702, 500, 1700},                                 /* 4+8: root, fifth; the fourth and its octave */
    {0, 1200, 702, 1902},                                /* OCT: root, octave; fifth, twelfth */
    {0, 300, 700, 1000},                                 /* MIN7 */
    {0, 400, 700, 1100},                                 /* MAJ7 */
    {0, 600, 1100, 1700},                                /* TRI: the tritones, a howl */
    {0, 702, -1200, -498},                               /* SUB: the second pair an octave down */
};
static const int8_t HV_DT[HV_N] = {0, 64, -38, 51};     /* SWARM's detune, each string's share (Q6) */
/* the knobs past E1..E8 (params.c track_desc: in slots a HIVE part has free, core.h P_HVMAT ..), their names by the
 * source (FORMULA LISTEN PAD) and the material (TUNE VAR) */
static const param_desc_t HV_XD[7] = {
    {"MATERIAL", F_ENUM, 0, HM_N - 1, 0, N_HVMAT},
    {"SOURCE", F_ENUM, 0, HX_N - 1, 0, N_HVSRC},
    {"FORMULA", F_INT, 0, 47, 0, (const char *const *)N_BYTE},
    {"LISTEN", F_ENUM, 0, 7, 0, N_HVLIS},
    {"PAD", F_ENUM, 0, 7, 0, N_HVPAD},
    {"TUNE", F_ENUM, 0, 7, 0, N_HVPAIR},
    {"VAR", F_INT, 0, 7, 0, 0},
};
static const param_desc_t *hv_desc(const track_t *t, uint32_t id)
{
    if (id == P_HVMAT) return &HV_XD[0];
    if (id == P_HVSRC) return &HV_XD[1];
    if (id == P_HVSEL) {
        if (!N_FLOAT[0])                                 /* (the formulas' names, as MATH's) */
            lofi_names();
        return &HV_XD[2 + (uint32_t)clamp(t->p[P_HVSRC], 0, HX_N - 1)];
    }
    if (id == P_HVTUN) return &HV_XD[t->p[P_HVMAT] == HM_STRING ? 5 : 6];
    return 0;
}
/* GRAIN's name by the source: TRACK's LEVEL, PAD's PITCH (engine_t.desc) */
static const param_desc_t HV_ED[2] = {{"LEVEL", F_PCT, 0, 127, 70, 0}, {"PITCH", F_PCT, 0, 127, 70, 0}};
static const param_desc_t *hive_desc(const struct track *t, uint32_t k)
{
    uint32_t s = (uint32_t)clamp(t->p[P_HVSRC], 0, HX_N - 1);
    return k == 2u && s ? &HV_ED[s - 1u] : 0;
}

static const uint16_t HV_EXP16[16] = {4096, 4277, 4467, 4664, 4871, 5087, 5312, 5547,
                                      5793, 6049, 6317, 6597, 6889, 7194, 7512, 7845};   /* 2^(i/16), Q12 */
/* 2^(x / 4096) x 4096 for -65536 <= x < 65536 (Q12 octaves: the table between its sixteenths) */
static int32_t hv_exp2(int32_t x)
{
    int32_t i = (x >> 8) & 15, f = x & 255, oc = x >> 12;
    int32_t a = HV_EXP16[i], b = i == 15 ? 8192 : HV_EXP16[i + 1];
    a += ((b - a) * f) >> 8;
    return oc >= 0 ? a << oc : a >> -oc;
}
/* 2^-y in Q30, y Q24 octaves: under a sixteenth of an octave 1 - a + a^2 / 2 (a = y ln 2: a slow decay exact), else
 * the table's */
static __attribute__((noinline)) int32_t hv_q30(uint32_t y)
{
    if (y < (1u << 20)) {
        int32_t a = (int32_t)(((y >> 4) * 22713u) >> 11), a16 = a >> 8;
        return (1 << 30) - (a << 6) + ((a16 * a16) >> 3);
    }
    return y >= (15u << 24) ? 0 : hv_exp2(-(int32_t)(y >> 12)) << 18;
}

/* (v1.1b9) the saturation, the strings' and the bodies': z - 1.31 z^5, flat from |z| 0.625 (0.5): straight while it
 * decays, bending only near the top */
static inline int32_t hv_sat5(int32_t z)
{
    int32_t z2;
    z = z > 20480 ? 20480 : z < -20480 ? -20480 : z;
    z2 = (z * z) >> 15;
    return z - (((((z2 * z2) >> 15) * z) >> 15) * 42958 >> 15);
}

/* ------------------------------------------------------------------------------------------------ the source --- */
typedef struct {                                         /* a block's source (hv_sprep) */
    uint32_t tinc;                                       /* the formula's time a 44.1 kHz sample, Q8 */
    int32_t kd;                                          /* the strike's fall a sample (Q16, at 44.1 kHz) */
    int32_t sl;                                          /* the strike's level (Q15) */
    int32_t bl;                                          /* the blow's (Q15; 0 none) */
    int32_t la;                                          /* BRIGHT's low-pass (Q15; 32768 none) */
    int32_t lvl;                                         /* TRACK's level (Q16) */
    int32_t pd, pn;                                      /* (STRNG) PLACE: the strike less itself pd formula steps later,
                                                          * x pn (Q15) */
    uint32_t mask;                                       /* TRACK's parts */
    uint8_t src, sel, var;
    int16_t ptune;                                       /* PAD's pitch (1/16 st) */
} hv_xs_t;
/* the parts a TRACK source hears: ALL, DRUMS, T1..T6, never itself, never a HIVE part that hears the others (no loop) */
static uint32_t hv_hears(uint32_t tr, uint32_t sel)
{
    uint32_t k, m = 0;
    for (k = 0; k < NTRK; k++) {
        const track_t *o = &trk[k];
        if (k == tr || (eng_idx(o->eng_req) == ENGI_HIVE && o->p[P_HVSRC] == HX_TRACKS))
            continue;
        if (sel == 0u || (sel == 1u && eng_idx(o->eng_req) == ENGI_DRUM) || sel == k + 2u)
            m |= 1u << k;
    }
    return m;
}
/* the block's source from the knobs as heard (sm: GRAIN E3, LENGTH E5, BRIGHT E6) and the touch */
static __attribute__((noinline)) void hv_sprep(const track_t *t, const voice_t *v, const int16_t *sm, int32_t cut, hv_xs_t *S,
                                                uint32_t str)
{
    int32_t g = sm[2] >> 8, len = sm[4] >> 8, br = clamp((sm[5] + cut) >> 8, 0, 127), sl;
    S->src = (uint8_t)clamp(t->p[P_HVSRC], 0, HX_N - 1);
    S->sel = (uint8_t)clamp(t->p[P_HVSEL], 0, S->src ? 7 : 47);
    S->var = (uint8_t)(str ? 5 : 1 + 2 * clamp(t->p[P_HVTUN], 0, 7));
    /* GRAIN: 8 kHz x 2^((GRAIN - 64) / 16), 500 Hz .. 122 kHz */
    S->tinc = (uint32_t)((hv_exp2((g - 64) << 8) * 47) >> 12) + 1u;
    S->ptune = (int16_t)((g - 64) * 6);
    S->lvl = g * g * 4;
    /* LENGTH: the strike's time 0.5 ms x 2^(LENGTH / 12) (96.. BLOW: its 48's, fading, the blow up the knob), its level
     * its energy's whatever its length (x 2^(-LENGTH / 24)), the velocity squared */
    sl = len > 95 ? 48 : len;
    S->kd = (int32_t)(2972u * (uint32_t)hv_exp2(-(sl << 12) / 12) >> 12) + 1;   /* (1 / (22 x 2^(L/12)) a sample, Q16) */
    S->sl = S->src != HX_MATH || str ? 32767 : hv_exp2(-((sl << 12) / 24)) << 3;   /* (the strings, a pad, the parts: as
                                                          * they are, whatever its length) */
    S->sl = (S->sl * (int32_t)(v->vel * v->vel) / (127 * 127));
    if (len > 95)                                        /* (BLOW: the strike fading out as the blow comes in, 127 a blow alone) */
        S->sl = S->sl * (127 - len) / 31;
    S->bl = len > 95 && v->gate ? (len - 92) * (len - 92) * 24 : 0;   /* (96: ~1/64, 127: 1) */
    if (str && S->src == HX_MATH)                        /* (the strings: a bow's, into the loop) */
        S->bl >>= 6;
    S->pd = S->pn = 0;
    /* BRIGHT: the source's low-pass, 0.08 (felt) .. 1 (steel) a sample (the strings 0.3 .. 1: their TONE the rest) */
    S->la = (str ? 9830 : 2622) + ((br * br * (str ? 22937 : 30145)) >> 14);
    S->mask = S->src == HX_TRACKS ? hv_hears((uint32_t)(t - trk) % NTRK, S->sel) & xm_live : 0u;   /* (the parts written) */
}
static void hv_touch(hv_ex_t *e, const track_t *t, uint32_t vel)
{
    uint32_t f = (uint32_t)clamp(t->p[P_HVSEL], 0, 47);
    e->t = (f < 32u ? (uint32_t)BYTE_T0[f] << 17 : 0u);  /* (the formula where it moves, as MATH's: lofi.c BYTE_T0) */
    e->ti = 0xFFFFFFFFu;
    e->tt = 0;
    e->env = 32767;
    e->vel = (uint16_t)vel;
}
/* the part's formula (MATH's BYTE f: FORMULA, BYTES' own B14 when the source is another) */
static inline uint32_t hv_form(const track_t *t)
{
    return t->p[P_HVSRC] == HX_MATH ? (uint32_t)clamp(t->p[P_HVSEL], 0, 47) : 13u;
}
/* the formula's bytes at the n times tw (in place), as MATH plays them: its text compiled by the main loop (fvm_want, the
 * part's slot A: a part is one engine at a time), run a block at once; 0: none yet (128s, the middle), 2: the formula
 * asked for */
static __attribute__((noinline)) uint32_t hv_fvm(const track_t *t, uint32_t *tw, uint32_t n, uint32_t a)
{
    uint32_t tr = (uint32_t)(t - trk) % NTRK, f = hv_form(t), i;
    const fvm_prog_t *(*w)(uint32_t, fvm_prog_t *, uint16_t *, uint32_t, const char *, uint32_t) = fvm_want;
    void (*r)(const fvm_prog_t *, fvm_env_t *, lofi_work_t *, uint32_t, uint32_t *) = lofi_run;   /* (the RAM code's: through
                                                          * a register, past a call's reach) */
    FM1_OPAQUE(w);
    FM1_OPAQUE(r);
    const fvm_prog_t *pg = w(tr, lofi_slot(tr), &lofi_prg_id[tr], 1u + f, FVM_ABANK(f), LOFI_NSTATE);
    if (!pg->n) {
        for (i = 0; i < n; i++) tw[i] = 128u;
        return 0;
    }
    if (n) {
        int32_t st[FVM_MAXSTATE] = {0};
        fvm_env_t en = {{tw, 0, 0, 0, 0}, {0}, st};
        en.u[FU_A] = a;
        r(pg, &en, &lofi_work[MC_CPU() & 1u], n, tw);
    }
    return 1u + (lofi_prg_id[tr] == 1u + f);            /* (2: the one asked for; 1: the one before it, while it compiles) */
}
/* the same at the n times tw (rising) through C: while the formula steps slower than the samples, HV_FC steps in a row
 * run at once and kept (a run's cost spread over them: a slow GRAIN, a few steps a block) */
static __attribute__((noinline)) uint32_t hv_look(const track_t *t, hv_fc_t *C, uint32_t *tw, uint32_t n, uint32_t a)
{
    uint32_t i, k = (hv_form(t) << 4 | a) + 1u, r = 2u, w[HV_FC];
    if (n && tw[n - 1u] - tw[0] >= HV_FC)
        return hv_fvm(t, tw, n, a);
    if (n && (C->k != k || tw[0] - C->b >= HV_FC || tw[n - 1u] - C->b >= HV_FC)) {
        for (i = 0; i < HV_FC; i++)
            w[i] = tw[0] + i;
        r = hv_fvm(t, w, HV_FC, a);
        C->b = tw[0];
        C->k = (uint16_t)(r == 2u ? k : 0u);             /* (another's or none: again at the next) */
        for (i = 0; i < HV_FC; i++)
            C->v[i] = (uint8_t)w[i];
    }
    for (i = 0; i < n; i++)
        tw[i] = C->v[tw[i] - C->b];
    return r;
}
/* the source's ni samples at FS >> sh: X the strike's, W the blow's (Q14..15); returns bit 0: X sounds, bit 1: W */
static __attribute__((noinline)) uint32_t hv_src(const track_t *t, hv_ex_t *e, dx_voice_t *xv, hv_fc_t *C, const hv_xs_t *S,
                                                 int16_t *X, int16_t *W, uint32_t ni, uint32_t sh)
{
    int32_t y44[CTL + 4u], env = e->env, lp = e->lp, dc = e->dc, kd = S->kd << sh, sl = S->sl, bl = S->bl, x, z;
    uint32_t j, fl = 0, n = ni << sh, ne = 0, *tw = (uint32_t *)y44, tp[CTL];
    if ((env < 16 && !bl) || (S->src == HX_TRACKS && !S->mask)) {   /* (nothing struck, nothing blown, none heard: silence,
                                                          * nothing run) */
        e->tt += n;
        e->env = 0;
        return 0;
    }
    if (S->src == HX_PAD) {                              /* a pad of the kit, as DRUM-W plays it (the part's own state) */
        uint32_t c = MC_CPU() & 1u, q = dw_spt[c];
        if (e->tt == 0u) {
            xv->sv = (uint8_t)(e->vel ? e->vel : 127u);
            dx_trigger(xv);
        }
        if (xv->live || xv->trig) {
            dw_spt[c] = (uint8_t)((uint32_t)(t - trk) % NTRK);   /* (its SNARE layer's, CURVE's state: this part's) */
            y44[1] = 0;                                  /* (at the body's rate, as at 44.1 kHz: its pitch an octave down,
                                                          * its decay an octave longer for each halving; half the work) */
            void (*f)(const dx_lane_t *, dx_voice_t *, int32_t, int32_t, int32_t, int32_t, int32_t, int32_t, int32_t, int32_t *,
                      uint32_t, int32_t) = dx_run_fx;   /* (the RAM code's: through a register, past a call's reach) */
            FM1_OPAQUE(f);
            f(&dx_kit[S->sel & 7u], xv, 0, S->ptune - 192 * (int32_t)sh, 14 * (int32_t)sh, dw_ktone, 0, 0, 0, y44, ni < 2u ? 2u : ni, 0);
            dw_spt[c] = (uint8_t)q;
        } else
            memset(y44, 0, sizeof y44);
    } else if (S->src == HX_TRACKS) {                    /* the parts heard, their block before */
        uint32_t k, i, off = vo_off_c[MC_CPU() & 1u];
        memset(y44, 0, sizeof y44);
        for (k = 0; k < NTRK; k++)
            if ((S->mask >> k) & 1u)
                for (i = 0; i < n && off + i < CTL; i++)
                    y44[i] += xm_buf[xm_cur][k][off + i] >> 2;
    }
    if (S->src == HX_MATH) {                             /* the formula's new steps this block, run at once */
        uint32_t tm = e->t, la = e->ti, ti;
        for (j = 0; j < ni; j++)
            if ((ti = (tm += S->tinc << sh) >> 8) != la)
                tw[ne++] = la = ti;
        for (j = 0; j < ne; j++)
            tp[j] = tw[j] - (uint32_t)S->pd;
        j = hv_look(t, C, tw, ne, S->var);
        if (j < 2u && (!j || !e->tt))                    /* (its formula not compiled yet: the touch waits for it, a
                                                          * block or two; a touch's sound on, the one before till then) */
            return 0;
        if (S->pd)                                       /* (STRNG) PLACE: less itself a little later */
            hv_look(t, C + 1, tp, ne, S->var);
        ne = 0;
    }
    for (j = 0; j < ni; j++) {
        if (S->src == HX_MATH) {                         /* the formula at its rate, its byte held between its steps */
            uint32_t ti = (e->t += S->tinc << sh) >> 8;
            if (ti != e->ti) {
                e->ti = ti;
                x = ((int32_t)(tw[ne] & 255u) - 128) << 7;
                if (S->pd) {
                    x = (((x - (((int32_t)(tp[ne] & 255u) - 128) << 7)) >> 1) * S->pn) >> 15;
                    x = clamp(x, -16384, 16383);
                }
                ne++;
                e->xh = x;
            }
            x = e->xh;
        } else if (S->src == HX_PAD) {
            x = clamp(y44[j] >> 2, -16384, 16383);
        } else {                                          /* (a mean over its 2^sh samples) */
            uint32_t q, i0 = j << sh;
            for (x = 0, q = 0; q < (1u << sh); q++) x += y44[i0 + q];
            x >>= sh;
            x = clamp((clamp(x, -65536, 65535) * (S->lvl >> 2)) >> 12, -16384, 16383);
        }
        z = x - (dc >> 8);                               /* the DC out (~25 Hz at 22 kHz) */
        dc += z;
        lp += ((z - lp) * S->la) >> 15;                  /* BRIGHT */
        X[j] = (int16_t)((lp * ((env * sl) >> 15)) >> 15);
        W[j] = (int16_t)((lp * bl) >> 15);
        env -= ((env * kd) >> 16) + 1;
        env = env < 0 ? 0 : env;
    }
    e->env = env < 16 ? 0 : env;
    e->lp = lp; e->dc = dc;
    e->tt += n;
    fl = (env > 0 || e->env) ? 1u : 0u;
    return fl | (bl ? 2u : 0u);
}

/* up to 44.1 kHz: a line between the samples Y (at FS >> sh, their level in them), a new one every 2^sh from the place
 * *ph between two (its last two samples yy) */
static __attribute__((noinline)) void hv_up(int32_t *out, uint32_t n, const int32_t *Y, uint32_t sh, uint8_t *php, int32_t *yy)
{
    uint32_t i, j = 0, ph = *php & ((1u << sh) - 1u);
    int32_t y0 = yy[0], y1 = yy[1];
    for (i = 0; i < n; i++) {
        if (!ph) {
            y0 = y1;
            y1 = Y[j++];
        }
        out[i] += y0 + (((y1 - y0) * (int32_t)(ph + 1u)) >> sh);
        ph = (ph + 1u) & ((1u << sh) - 1u);
    }
    yy[0] = y0; yy[1] = y1; *php = (uint8_t)ph;
}

/* ------------------------------------------------------------------------------------------------ the bodies --- */
/* a body's coefficients for the note (m) and the knobs as heard: each mode's place (the material's, STIFF stretching
 * it, SPREAD moving it), its circle (f), its decay (DECAY, the material's, BRIGHT's tilt), its gains (PLACE, the
 * fundamental leading, its swing at its frequency made up; the blow's x its decay's sqrt: as loud at any DECAY), kept
 * while none of them changes */
static __attribute__((noinline)) void hv_coef(const track_t *t, const vmod_t *m, const hv_st_t *s, hv_bd_t *d, uint32_t ni)
{
    uint32_t mat = (uint32_t)clamp(t->p[P_HVMAT], 0, HM_BYTES), k, key, n = 0;
    int32_t dec = s->sm[0] >> 6, sp = clamp(s->sm[1] + m->shape - (64 << 8), 0, 127 << 8) >> 6, st = s->sm[3] >> 8;
    int32_t br = s->sm[5] >> 8, pl = s->sm[6] >> 8, L0, h, sum = 0, gs;   /* (a quarter of a knob's step: none changed, kept;
                                                          * the matrix's CUT and the LFO's FILTER BRIGHT's strike, hv_sprep) */
    const int16_t *R = mat < HM_BYTES ? HV_RR[mat] : d->rq;
    const int8_t *MP = HV_MP[mat];
    if (mat == HM_BYTES) {                               /* BYTES: twelve of the formula's bytes, a stride apart, each a mode
                                                          * in its quarter of an octave (0 .. 3 octaves up): the formula its
                                                          * own instrument */
        uint32_t va = (uint32_t)clamp(t->p[P_HVTUN], 0, 7), rk = (hv_form(t) << 3 | va) + 1u, tw[HV_NM];
        if (d->rk != rk) {
            for (k = 0; k < HV_NM; k++)
                tw[k] = k * 977u + 40000u + va * 7919u;
            d->rk = hv_fvm(t, tw, HV_NM, 1u + 2u * va) == 2u ? (uint16_t)rk : 0u;   /* (not compiled yet: again a block on) */
            for (k = 1; k < HV_NM; k++)
                d->rq[k] = (int16_t)(k * 48u + ((tw[k] & 255u) * 47u >> 8));
            d->key = 0;
        }
    }
    key = (uint32_t)m->pitch16 * 2654435761u ^ (uint32_t)m->fine * 40503u ^ (uint32_t)(dec ^ sp << 7 ^ st << 15 ^ br << 3 ^ pl << 22) ^
          mat << 28 ^ ni << 24 ^ (uint32_t)(load_rl >= RL_HIVE) << 31;
    if (key == d->key && d->nm)
        return;
    d->key = key;
    /* DECAY: T60 30 ms x 2^(DECAY / 12.5) x the material's; BRIGHT's tilt: the material's slope, x 1.67 (0) .. x 0.34
     * (127) */
    L0 = -20730 + ((dec * 41943) >> 9) + MP[0] * 256;
    h = MP[1] * (160 - br) / 96;
    for (k = 0; k < HV_NM; k++) {
        int32_t rr = R[k], p16 = m->pitch16 + rr + ((st * rr * rr) >> 18) + ((((sp >> 2) + MP[2] * 8) * HV_SPD[k]) >> 9), E, Lk, gk, c;
        uint32_t inc, f;
        if (k >= 6u && load_rl >= RL_HIVE)               /* (BYTE relief) six modes */
            break;
        inc = pitch_inc((uint32_t)clamp(p16, 0, 2047));
        inc += (uint32_t)((int32_t)(inc >> 12) * m->fine);
        if (inc > HV_FMAX || p16 > 2047)
            break;
        if (inc < (1u << 26)) {                          /* (a low mode: 2 x sin, exact) */
            f = ((inc >> 10) * 25736u) >> 18;
            f -= (((f * f) >> 16) * f >> 16) / 6u;
        } else
            f = (uint32_t)sine_i(inc) * 2u;
        d->f[k] = (uint16_t)f;
        Lk = L0 - ((h * (rr > 0 ? rr : 0) * 21) >> 6);   /* (Q12 octaves: rr / 192 x 4096) */
        Lk = clamp(Lk, -40000, 40000);
        E = (int32_t)(mul64(hv_exp2(-Lk), 7583) >> 12);   /* (Q24 octaves a sample: 9.97 / (T60 x 22050)) */
        if (E >= 12100) {                                /* short: a sample's (b x r: 2^-2E) */
            d->r[k] = (uint16_t)((hv_q30((uint32_t)E * 2u) + 16384) >> 15);
            d->A[k] = 0;
        } else {                                         /* long: a block's, finer */
            d->r[k] = 32768u;
            d->A[k] = hv_q30((uint32_t)E * ni);
        }
        c = sine_i(inc + 0x40000000u);                   /* (its swing at f: x 1 / cos(w / 2)) */
        gk = sine_i((k + 1u) * (1966u + (((uint32_t)pl * 14418u) >> 7)) * 65536u);   /* PLACE: sin(pi (k + 1) x) */
        gk = (gk < 0 ? -gk : gk) + 1638;
        gk = (gk * (hv_exp2(-((rr * 683) >> 6)) >> 1)) >> 11;   /* (the fundamental leading: x 1 / sqrt(ratio)) */
        gk = (gk * c) >> 15;
        d->g[k] = (uint16_t)clamp(gk, 0, 65535);
        d->g2[k] = (uint16_t)clamp((hv_exp2(-Lk >> 1) * 2600) >> 12, 0, 32767);   /* (sqrt(E): steady at any DECAY) */
        sum += gk;
        n++;
    }
    for (; k < HV_NM; k++) {                             /* (the modes left out: silent) */
        d->a[k] = d->b[k] = 0;
        d->lev[k] = 0;
    }
    d->nm = (uint8_t)n;
    gs = sum > 0 ? (int32_t)((22000u << 12) / (uint32_t)sum) : 0;   /* (their gains to one sum) */
    for (k = 0; k < n; k++) {
        d->g[k] = (uint16_t)clamp((d->g[k] * gs) >> 12, 0, 32767);
        d->g2[k] = (uint16_t)((d->g[k] * d->g2[k]) >> 15);
    }
}
/* the modes over ni samples into Y (their b's), struck by X (fl 1) and blown by W (fl 2): a loop for each case (ringing:
 * the products' remainders carried, a long decay's r 1: no product; driven: no remainders, the source in, b clamped:
 * its swing in range) */
#define HV_RING(R) for (j = 0; j < ni; j++) { q = f * b + ea; a += q >> 15; ea = q & 32767; q = f * a + eb; b = R - (q >> 15); \
                                               eb = q & 32767; Y[j] += b; }
#define HV_DRIVE(R, IN) for (j = 0; j < ni; j++) { a += (f * b) >> 15; b = R - ((f * a) >> 15) + (IN); \
                                                   if ((uint32_t)(b + HV_LIM) > 2u * HV_LIM) b = b < 0 ? -HV_LIM : HV_LIM; Y[j] += b; }
static __attribute__((noinline)) void hv_modes(hv_bd_t *d, const int16_t *X, const int16_t *W, int32_t *Y, uint32_t ni, uint32_t fl)
{
    uint32_t k, j;
    for (k = 0; k < d->nm; k++) {
        int32_t a = d->a[k], b = d->b[k], f = d->f[k], r = d->r[k], ea = d->ea[k], eb = d->eb[k], q, lv;
        if (!fl) {
            if (!(a | b))
                continue;
            if (r == 32768)
                HV_RING(b)
            else
                HV_RING(((b * r) >> 15))
        } else if (fl == 3u) {
            int32_t gx = d->g[k], gw = d->g2[k];
            HV_DRIVE(((b * r) >> 15), (X[j] * gx + W[j] * gw) >> 15)
        } else {
            const int16_t *P = fl & 1u ? X : W;
            int32_t g = fl & 1u ? d->g[k] : d->g2[k];
            HV_DRIVE(((b * r) >> 15), (P[j] * g) >> 15)
        }
        if (d->A[k]) {                                   /* (a long decay: the block's, on the states with their remainders) */
            int32_t z = (int32_t)(mul64(a * 32768 + ea, d->A[k]) >> 30);
            a = z >> 15; ea = z & 32767;
            z = (int32_t)(mul64(b * 32768 + eb, d->A[k]) >> 30);
            b = z >> 15; eb = z & 32767;
        }
        lv = (a < 0 ? -a : a) + (b < 0 ? -b : b);
        if (lv < 3 && !fl)                               /* (rung out: nothing more to run) */
            a = b = ea = eb = 0;
        d->a[k] = a; d->b[k] = b; d->ea[k] = (uint16_t)ea; d->eb[k] = (uint16_t)eb;
        d->lev[k] = (uint8_t)(lv > 65535 ? 255 : lv >> 8);
    }
}
#undef HV_RING
#undef HV_DRIVE
/* ------------------------------------------------------------------------------------------------ the strings --- */
typedef struct {                                         /* a block's values (hv_prep) */
    int32_t a, dg, idg, og;
    int32_t gk[HV_N], kh[HV_N], xk[HV_N], ca[HV_N], p0[HV_N];   /* each string's loop gain, high-pass, SWARM's crossing,
                                                          * STIFF's allpasses, its length's step a sample */
} hv_blk_t;

/* the four strings' periods, Q8 at 22 kHz, from the notes, TUNE and SWARM's detune (dt: 1/4096 of a semitone) */
static __attribute__((noinline)) void hv_periods(const track_t *t, const voice_t *v, const vmod_t *m, const hv_st_t *s, uint32_t *P, int32_t dt)
{
    const int16_t *C = HV_PAIR[(uint32_t)clamp(t->p[P_HVTUN], 0, 7)];
    int32_t p1 = m->pitch16 + ((int32_t)s->n1 - (int32_t)v->note) * 16, p2 = p1, c2 = C[2];
    uint32_t k;
    if (s->n2) {
        p2 = m->pitch16 + ((int32_t)s->n2 - (int32_t)v->note) * 16;
        c2 = 0;
    }
    for (k = 0; k < HV_N; k++) {
        uint32_t inc = cents_inc(k < 2u ? p1 : p2, k < 2u ? C[k] : k == 2u ? c2 : c2 + C[3] - C[2], m->fine + ((dt * HV_DT[k]) >> 6));
        P[k] = 0xFFFFFFFFu / ((inc >> 7) | 1u);
        if (P[k] < (4u << 8))
            P[k] = 4u << 8;                              /* (at most ~5.5 kHz) */
    }
}
static uint32_t hv_req(uint32_t p) { return (p >> 8) + (p >> 11) + 4u; }   /* a string's room: SWARM's swing, the read */
/* the rate and the layout for periods P (Q8 at 22 kHz; out: at the rate chosen, an octave up where none fits) */
static __attribute__((noinline)) void hv_layout(hv_st_t *s, uint32_t *P)
{
    uint32_t k, sh = 2, sum = 0, req[HV_N], fit = 1, b = 0;
    for (k = 0; k < HV_N; k++)                           /* 11 kHz; 22 kHz when a string passes ~2.2 kHz (10 samples) */
        if (P[k] < (10u << 8)) sh = 1;
    for (k = 0; k < HV_N; k++) {
        P[k] >>= sh - 1u;
        sum += hv_req(P[k]);
    }
    while (sum > HV_LINE - HV_N) {                       /* (too low even at 11 kHz: the longest an octave up) */
        uint32_t j = 0;
        for (k = 1; k < HV_N; k++)
            if (P[k] > P[j]) j = k;
        sum -= hv_req(P[j]);
        P[j] >>= 1;
        sum += hv_req(P[j]);
    }
    for (k = 0; k < HV_N; k++) {
        req[k] = hv_req(P[k]);
        fit &= req[k] <= s->cap[k];
    }
    if (s->lay && sh == s->sh && fit)
        return;
    for (k = 0; k < HV_N; k++) {                         /* the spare room shared by length: a glide, a bend fit */
        uint32_t c = req[k] + (HV_LINE - HV_N - sum) * req[k] / sum;
        s->base[k] = (uint16_t)b;
        s->cap[k] = (uint16_t)c;
        s->w[k] = (uint16_t)(s->w[k] % c);
        b += c + 1u;                                     /* (and its guard: the line's first sample again) */
        s->per[k] = 0;                                   /* (the new length at once) */
    }
    if (s->lay)
        s->duck = 3;                                     /* (the lines' old contents in new places: a dip) */
    s->sh = (uint8_t)sh;
    s->lay = 1;
}
/* the block's values from the knobs as heard (the matrix's SHAPE on SWARM, its CUT on TONE) */
static __attribute__((noinline)) void hv_prep(const track_t *t, const voice_t *v, const vmod_t *m, hv_st_t *s, hv_blk_t *B, hv_xs_t *S)
{
    uint32_t P[HV_N], k, sh;
    int32_t dec, sw, st, tn, bi, q, mp, bx;
    dec = s->sm[0]; st = s->sm[3]; bi = s->sm[7];
    sw = clamp(s->sm[1] + m->shape - (64 << 8), 0, 127 << 8);
    tn = clamp(s->sm[5] + m->cutoff, 0, 127 << 8);
    hv_periods(t, v, m, s, P, ((sw > (63 << 8) ? 63 << 8 : sw) * 115) >> 16);   /* (SWARM 0..63: +-12 cents) */
    hv_layout(s, P);
    sh = s->sh;
    /* TONE: the loop's one pole a = 0.12 (velvet: a few partials) .. 1 (wire), 2^(-3.06 (1 - TONE)) */
    q = 32768 - (hv_exp2(-(((32512 - tn) * 12533) >> 15)) << 3);
    B->a = 32768 - q;
    /* DECAY: T60 0.08 s x 2^(DECAY / 12.5), a round of the loop 2^-(9.97 x its period / T60): mp the period's weight
     * (Q16 x 0.18); SELF above 100: x 1 .. 1.03, the saturation holds it (the key let go: the ADSR's release ends it) */
    mp = (hv_exp2(16384 - ((dec * 41943) >> 15)) * 741) >> 12;
    /* BITE: the saturation inside the loop, driven x 1 .. 8 and back (its small signal x 1: DECAY kept); SELF: driven x 4
     * at least, pushed 3 % more at the top; the strings' level made up after them (og) */
    {
        int32_t b = bi >> 8, ds = (dec >> 6) - 384, db = 256 + ((b * b * 7 * 256) >> 14);
        ds = 256 + 24 * (ds < 0 ? 0 : ds > 32 ? 32 : ds);
        bx = (b * b * 125) >> 11;
        B->dg = db > ds ? db : ds;
        B->idg = (1 << 20) / B->dg;
        B->og = HV_GAIN + (B->dg - ds) * 8;
    }
    /* each string: STIFF's two allpasses; the loop's loss and delay at its note w = 2 pi / P: the low-pass's, the
     * high-pass's, the read's between two samples; the gain made up (at most x 2), the length less the delays (in tune) */
    {
        int32_t dd0 = 256 + (int32_t)((((uint32_t)st * (uint32_t)st >> 12) * 244u) >> 14);
        int32_t a2 = B->a * B->a >> 15, cr = sw - (64 << 8), dep = cr > 0 ? cr * cr >> 16 : 0, T, lim;
        uint32_t key = (P[0] * 2654435761u ^ P[1] * 40503u ^ P[2] * 9973u ^ P[3] * 131u ^ (uint32_t)dec << 7 ^ (uint32_t)tn << 13 ^
                        (uint32_t)st << 19 ^ (uint32_t)(bi >> 8) << 25 ^ sh << 31) | 1u;
        if (key != s->ck)                                /* (none changed: kept, no square roots, no divisions) */
#pragma clang loop unroll(disable)
        for (s->ck = key, k = 0; k < HV_N; k++) {
            int32_t dd = dd0, lmd = (int32_t)P[k] / 6, u = 26353664 / (int32_t)P[k], cl, c2, mm, S2, g, E, f, cs, y, kh;
            T = (int32_t)P[k];
            cs = sine_i((uint32_t)u * 41722u + 0x40000000u);   /* (cos w: w = 2u, as a phase) */
            S2 = (32768 - cs) >> 1;                      /* (sin^2 (w / 2)) */
            if (dec > (100 << 8))
                g = 32768 + (((dec - (100 << 8)) * 36) >> 8) + bx;
            else {
                E = (((((int32_t)P[k] << sh) >> 6) * mp) >> 4);   /* (Q20 octaves a round) */
                if (E < 65536) {
                    int32_t yy = E * 1420 >> 16;         /* (2^-E = e^-y, y = E ln 2 small: 1 - y + y^2 / 2) */
                    g = 32768 - yy + (yy * yy >> 16);
                } else
                    g = E >= (15 << 20) ? 0 : hv_exp2(-(E >> 8)) << 3;
            }
            cl = ((a2 + (q * S2 >> 13)) << 12) / a2;     /* (Q12: the low-pass's loss^-2) */
            cl = cl > 16384 ? 16384 : cl;
            mm = 2294 + (((cl - 4096 + (S2 >> 3)) * 10813) >> 12);
            mm = mm < 2294 ? 2294 : mm > 24576 ? 24576 : mm;
            kh = (u * mm) >> 15;
            y = (q * (int32_t)isqrt32((1u << 30) - (uint32_t)(cs * cs))) >> 15;
            y = (y << 15) / (y + 32768 - ((q * cs) >> 15));
            y = ((y * 51472) >> 15) - (((((y * (32768 - y)) >> 15) * (32768 - 2 * y)) >> 15) * 24805 >> 15);
            T -= ((y << 7) - (mm << 6)) / u;             /* (its delay there; the high-pass's lead, ~m / 2 rad) */
            if (dd > lmd) dd = lmd < 256 ? 256 : lmd;
            s->cca[k] = (int32_t)(((256 - dd) * 32768) / (256 + dd));
            {
                int32_t d2 = ((dd * dd) >> 16) - 1, p2 = (int32_t)((P[k] >> 8) * (P[k] >> 8)) + 1;
                T -= 2 * (int32_t)(((uint32_t)dd << 12) / (uint32_t)(4096 + 11305 * d2 / p2));
            }
            T = T < (2 << 8) ? 2 << 8 : T;
            f = T & 255;
            c2 = (cl << 12) / ((32768 - ((4 * f * (256 - f) * S2) >> 16)) >> 3);
            c2 = c2 > 16384 ? 16384 : c2;
            c2 = (c2 * (4096 + (((((mm * mm) >> 15) * (32768 - S2)) >> 15 << 10) / (32768 - kh)))) >> 12;
            g = (g * (int32_t)isqrt32((uint32_t)c2 << 12)) >> 12;
            s->cgk[k] = (g * (32768 - (kh >> 1))) >> 15;
            s->ckh[k] = kh;
            s->cT[k] = T;
        }
        for (k = 0; k < HV_N; k++) {
            B->gk[k] = s->cgk[k];
            B->kh[k] = s->ckh[k];
            B->ca[k] = s->cca[k];
            T = s->cT[k];
            lim = ((int32_t)s->cap[k] - (s->cap[k] >> 3) - 3) << 8;
            if (T > lim) T = lim;
            if (!s->per[k] || s->per[k] > lim)
                s->per[k] = T;
            {                                            /* (a new note glides there: 3 % a block at most) */
                int32_t d = T - s->per[k], stp = (s->per[k] >> 5) + 64;
                if (d < (32 >> sh) && d > -(32 >> sh)) s->per[k] = T, d = 0;
                B->p0[k] = (d > stp ? stp : d < -stp ? -stp : d) / (int32_t)(64u >> sh);
            }
            {                                            /* SWARM 64..127: the partner's output moves the length */
                int32_t x = s->per[k] * dep / (s->lv[k ^ 1u] < 64 ? 64 : s->lv[k ^ 1u]), l;
                l = ((int32_t)s->cap[k] << 8) - s->per[k] - (8 << 8);
                l = l > s->per[k] >> 1 ? s->per[k] >> 1 : l < 0 ? 0 : l;
                x = ((x > 145000 ? 145000 : x) * 14746) >> 15;
                B->xk[k] = x > l ? l : x;
            }
        }
    }
    /* PLACE (a formula's strike): itself less d later, d 6 % .. 50 % of the root string (in its steps), its root's level
     * kept (x 2 at most) */
    if (S->src == HX_MATH) {
        int32_t fr = 1966 + (int32_t)(((uint32_t)(s->sm[6] >> 8) * 14418u) >> 7), sn = (4 * fr * (32768 - fr)) >> 15;
        S->pd = (int32_t)(((((P[0] << sh) >> 8) * (uint32_t)fr) >> 15) * S->tinc >> 8) + 1;
        S->pn = (1 << 29) / (sn < 8192 ? 8192 : sn);
    }
}
#define HV_NI (CTL / 2u + 1u)
#define HV_SB 8u
/* one string over m samples: read (its length moved by its partner's outputs pm), heard into mx, its outputs into om;
 * low-pass, high-pass, its gain, its input in, STIFF's allpasses, BITE into the saturation and back, write */
static __attribute__((noinline)) void hv_str(hv_st_t *s, int16_t *L, uint32_t k, const int16_t *pm, int16_t *om,
                                             const int16_t *in, uint32_t m, const hv_blk_t *B, int32_t *mx)
{
    int16_t *b = L + s->base[k];
    int32_t c = s->cap[k], w = s->w[k], l = s->lp[k], dc = s->dc[k], p = s->per[k], x = B->xk[k], g = B->gk[k] - 32768;
    int32_t a = B->a, kh = B->kh[k], dg = B->dg, idg = B->idg, ge = s->ge[k];
    int32_t o = s->o[k], n = (int32_t)m, ca = s->cav[k], s1 = s->ap[k][0], s2 = s->ap[k][1];
    int32_t cst = (B->ca[k] - ca) / (int32_t)m, ps = B->p0[k];
    while (n > 0) {                                      /* (up to the line's end, then from its start: no wrap a sample) */
        int32_t e = c - w < n ? c - w : n, j;
        for (j = 0; j < e; j++) {
            int32_t r = ((w + j) << 8) - p - ((pm[j] * x) >> 15), i0, z, h, q;
            if (r < 0) r += c << 8;
            i0 = r >> 8;
            o = b[i0] + (((b[i0 + 1] - b[i0]) * (r & 255)) >> 8);
            om[j] = (int16_t)o;
            mx[j] += o;
            p += ps;
            l += ((o - (l >> 8)) * a) >> 7;
            h = (l >> 8) - (dc >> 8);
            dc += (h * kh) >> 7;
            q = h * g + ge;
            ge = q & 32767;
            z = h + (q >> 15) + in[j];
            if (ca | cst) {
                int32_t y = ((ca * z) >> 15) + s1;
                s1 = z - ((ca * y) >> 15);
                z = ((ca * y) >> 15) + s2;
                s2 = y - ((ca * z) >> 15);
                ca += cst;
            } else {
                int32_t y = s1;
                s1 = z;
                z = s2;
                s2 = y;
            }
            b[w + j] = (int16_t)((hv_sat5((z * dg) >> 8) * idg) >> 12);
        }
        pm += e; om += e; in += e; mx += e; n -= e;
        w += e;
        if (w == c) w = 0;
        b[c] = b[0];
    }
    s->per[k] = p; s->w[k] = (uint16_t)w; s->lp[k] = l; s->o[k] = (int16_t)o; s->dc[k] = dc; s->ge[k] = ge;
    s->ap[k][0] = s1; s->ap[k][1] = s2; s->cav[k] = (int16_t)B->ca[k];
}
/* the strings' ni samples into Y (their mix x og): the source into each (the second pair's the first's, over), each pair over the block
 * (a pair's two strings sample by sample: each reads its partner) */
static __attribute__((noinline)) void hv_run(hv_st_t *s, int16_t *L, int32_t *Y, uint32_t ni, const hv_blk_t *B, const int16_t *X,
                                             const int16_t *W, uint32_t fl)
{
    uint32_t j, k, j0;
    int16_t in[HV_N][HV_NI];
    int16_t mo[HV_N][HV_SB + HV_NI];
    int32_t mx[HV_NI], og = B->og;
    for (j = 0; j < ni; j++) {
        int32_t x = (fl & 1u ? X[j] : 0) + (fl & 2u ? W[j] : 0), xp = j ? (fl & 1u ? X[j - 1u] : 0) + (fl & 2u ? W[j - 1u] : 0) : x;
        in[0][j] = (int16_t)x; in[1][j] = (int16_t)xp; in[2][j] = (int16_t)-xp; in[3][j] = (int16_t)-x;
        mx[j] = 0;
    }
    for (k = 0; k < HV_N; k++)
        for (j = 0; j < HV_SB; j++) mo[k][j] = s->o[k];
    for (j0 = 0; j0 < ni; j0 += HV_SB) {
        uint32_t m = ni - j0 < HV_SB ? ni - j0 : HV_SB;
        for (k = 0; k < HV_N; k++)
            hv_str(s, L, k, mo[k ^ 1u] + (k & 1u) * HV_SB + j0, mo[k] + HV_SB + j0, in[k] + j0, m, B, mx + j0);
    }
    for (j = 0; j < ni; j++)
        Y[j] = ((mx[j] >> 1) * og) >> 11;
    for (k = 0; k < HV_N; k++) {                         /* (the strings' levels, rough: SWARM, the screen) */
        int32_t v = (s->o[k] + L[s->base[k] + (s->cap[k] >> 1)]) >> 1;
        s->lv[k] = (int16_t)((s->lv[k] * 7 + (v < 0 ? -v : v)) >> 3);
    }
}
/* the strings' notes: the first key held the first pair, the newest the second */
static __attribute__((noinline)) void hv_notes(const track_t *t, const voice_t *v, hv_st_t *s)
{
    if (t->nmono >= 2u && t->nmono <= 7u) {
        s->n1 = t->mono_stack[0];
        s->n2 = t->mono_stack[t->nmono - 1u];
    } else if (t->nmono == 1u && v->gate) {              /* one key: both from it (a key of the two held: they stay) */
        uint32_t k = t->mono_stack[0];
        if (!(s->n2 && (k == s->n1 || k == s->n2))) {
            s->n1 = (uint8_t)k;
            s->n2 = 0;
        }
    }
    if (!s->n1)
        s->n1 = v->note;
    if (s->n2 == s->n1)
        s->n2 = 0;
    if (v->note != s->tn) {                              /* a key more (LEGATO): a touch; a key let go: none */
        if (t->nmono > s->nk)
            hv_touch(&s->ex, t, v->vel);
        s->tn = v->note;
    }
    s->nk = t->nmono;
}
/* ------------------------------------------------------------------------------------------------ the engine --- */
static void hive_note_on(track_t *t, voice_t *v)
{
    hv_st_t *s = hv_get((uint32_t)(t - trk));
    if (t->p[P_HVMAT] == HM_STRING) {
        if (!t->nmono || t->nmono > 7u) {                /* (POLY: the note both pairs'; MONO: hv_notes, the keys) */
            s->n1 = v->note;
            s->n2 = 0;
        }
        s->tn = v->note;
        hv_touch(&s->ex, t, v->vel);
        return;
    }
    if (!v->env_out) {                                   /* (a new voice: its body from rest; one sounding: struck again) */
        hv_bd_t *d = hv_bd((uint32_t)(t - trk), (uint32_t)(v - t->v));
        memset(d, 0, sizeof *d);
    }
    memset(v->s, 0, sizeof v->s);
    hv_touch((hv_ex_t *)(void *)v->s, t, v->vel);
}
/* the knobs as heard (a quarter of the way a block); the line's use (the strings', the bodies': a change clears it) */
static __attribute__((noinline)) void hv_knobs(const track_t *t, hv_st_t *s)
{
    uint32_t i, kind = t->p[P_HVMAT] == HM_STRING ? 1u : 2u;
    for (i = 0; i < 8u; i++) {
        int32_t g = clamp(t->p[P_E0 + i], 0, 127) << 8, d = g - s->sm[i];
        s->sm[i] = (int16_t)(!s->smon || (d < 64 && d > -64) ? g : s->sm[i] + (d >> 2));
    }
    s->smon = 1;
    if (kind != s->kind) {                               /* (the other use of the line: from rest) */
        memset(comb_buf[(uint32_t)(t - trk) % NTRK], 0, sizeof comb_buf[0]);
        s->lay = 0;
        s->kind = (uint8_t)kind;
        s->y0 = s->y1 = 0;
    }
}
/* a voice's block: a body's (its own: its source, its modes at 22 kHz, BITE) or the strings' (the part's: by the voice
 * that plays them, the first sounding, their level the voices' highest; the others' keys tune them, their touches
 * strike them); the level at their rate, up to 44.1 kHz */
static void hive_render(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    uint32_t tr = (uint32_t)(t - trk) % NTRK, sh = 1u, ph, i0, ni, fl, k, j, str;
    hv_st_t *s = hv_get(tr);
    hv_bd_t *d = hv_bd(tr, (uint32_t)(v - t->v));
    hv_blk_t B;
    hv_xs_t S;
    int16_t X[HV_NI], W[HV_NI];
    int32_t Y[HV_NI], a0 = m->amp0, a1 = m->amp1, ast, gain = 32768, bi, dg, og;
    uint8_t *php = &d->ph;
    int32_t *yy = &d->y0;
    if (n > CTL)
        n = CTL;
    if (!s->smon)                                        /* (a note from inside the block: the knobs now) */
        hv_knobs(t, s);
    str = s->kind == 1u;
    if (str) {
        if (s->own == 0xFFu)
            s->own = (uint8_t)(v - t->v);
        if ((uint32_t)(v - t->v) != s->own)
            goto end;
        for (k = 0; k < NVOICE; k++)                     /* (the voices' highest: the others' of the block before) */
            if (&t->v[k] != v && t->v[k].active && t->v[k].env_out > a1)
                a1 = t->v[k].env_out;
        a0 = s->amp;
        hv_notes(t, v, s);
    }
    hv_sprep(t, v, s->sm, m->cutoff, &S, str);
    if (str) {
        hv_prep(t, v, m, s, &B, &S);                     /* (the rate and the layout first: i0 from them) */
        sh = s->sh;
        php = &s->ph;
        yy = &s->y0;
        if (s->duck)                                     /* (a relayout: a dip) */
            gain = (int32_t)(4u - s->duck--) * 8192;
    }
    ph = *php & ((1u << sh) - 1u);
    i0 = ph ? (1u << sh) - ph : 0u;                      /* (the first new sample at i0, then every 2^sh) */
    ni = i0 < n ? 1u + ((n - 1u - i0) >> sh) : 0u;
    if (!str)
        hv_coef(t, m, s, d, ni);
    fl = hv_src(t, str ? &s->ex : (hv_ex_t *)(void *)v->s, str ? &s->xv : &d->xv, str ? s->fc : &d->fc, &S, X, W, ni, sh);
    if (str)
        hv_run(s, comb_buf[tr], Y, ni, &B, X, W, fl);
    else {
        memset(Y, 0, ni * sizeof Y[0]);
        hv_modes(d, X, W, Y, ni, fl);
    }
    /* BITE (a body's): driven x 1 .. 8 into the saturation, x 1 .. 1.5 after it (louder, denser); else the knee; the
     * level, the ramp at the sample (x VOICE_FS, a relayout's dip) */
    bi = str ? 0 : s->sm[7] >> 8;
    dg = 256 + ((bi * bi * 7 * 256) >> 14);
    og = 4096 + (dg - 256) * 8 / 7;
    a0 = mulq15(mulq15(a0, VOICE_FS), gain);
    ast = mulq15(mulq15(a1, VOICE_FS), gain) - a0;
    for (j = 0; j < ni; j++) {
        int32_t z = bi ? (hv_sat5((Y[j] * dg) >> 8) * og) >> 12 : soft_knee(Y[j], 24000);
        if (!str) {
            z -= d->dc >> 10;
            d->dc += z;
        }
        Y[j] = mulq15(z, a0 + ((ast * (int32_t)(i0 + (j << sh))) >> CTL_LOG2));
    }
    hv_up(out, n, Y, sh, php, yy);
    if (str)
        s->amp = s->amp + (((a1 - s->amp) * (int32_t)n) >> CTL_LOG2);
    else
        s->rl = (uint8_t)(load_rl >= RL_HIVE);
end:
    if (t->xf_on && t->xf == 1u && eng_idx(t->eng_req) != ENGI_HIVE)
        hv_clear(tr);                                    /* (the engine's last block: the rows back to their owners) */
}
/* the loudness the body's own: velocity is the touch's strength (the ADSR still shapes it) */
static int32_t hive_amp(track_t *t, voice_t *v, int32_t adsr)
{
    (void)t;
    return v->vel ? clamp(adsr * 127 / v->vel, 0, 32767) : adsr;
}
/* a block of the part, sounding or not: TRACK's parts asked for (fx.c xm_put); nothing sounding: the rows cleared (DRUM-X's
 * kit and the COMB find theirs); the knobs as heard (a quarter of the way a block); the line's use (the strings', the
 * bodies': a change clears it); the voice that plays the strings */
static void hive_block(track_t *t)
{
    uint32_t tr = (uint32_t)(t - trk) % NTRK, i, any = 0;
    hv_st_t *s = hv_of(tr);
    if (t->p[P_HVSRC] == HX_TRACKS)
        xm_want |= (uint8_t)hv_hears(tr, (uint32_t)clamp(t->p[P_HVSEL], 0, 7));
    if (t->p[P_HVSRC] == HX_MATH || t->p[P_HVMAT] == HM_BYTES)   /* (the formula asked for ahead of a note: compiled by then) */
        (void)hv_fvm(t, 0, 0, 0);
    if (s->magic != HV_MAGIC)
        return;
    for (i = 0; i < NVOICE; i++)
        any |= t->v[i].active;
    if (!any) {
        hv_clear(tr);
        return;
    }
    hv_knobs(t, s);
    if (s->own >= NVOICE || !t->v[s->own].active) {      /* (the strings: the first voice sounding plays them) */
        s->own = 0xFFu;
        for (i = 0; i < NVOICE && s->own == 0xFFu; i++)
            if (t->v[i].active) s->own = (uint8_t)i;
    }
}

/* (v1.4.4) a HIVE part's knobs of before (HIVE's strings, v1.1b9 .. v1.4.3: a project without 'H' 'C', a user sound
 * without UP_HC_MARK) -> today's: STRNG, its TUNE, the strings' knobs where they were (DECAY SWARM STIFF TONE PLACE BITE:
 * E1 E2 E4 E6 E7 E8), its STRIKE a formula of MATH at a GRAIN and a LENGTH (PULSE RAIN NONE: blown, their rhythm the
 * formula's), BOW the BLOW, HOLD the part's DRONE, BLOOM its delay's send (TIME: the delay's own). p: the part's values
 * (P_COUNT), changed in place; returns its factory sound's number pr as today's nearest one's (its name). The second
 * segment's (a project's or a sound's load: proj_hive_in, up_load ask bt_hw_seg() first) */
C2_RO static const uint8_t HV_OLDPR[12] = {5, 3, 6, 2, 5, 4, 5, 6, 5, 9, 6, 4};
C2_RO static const uint8_t HV_CV[8][3] = {
    /* formula, GRAIN, LENGTH */
    {1, 70, 34},                                         /* PLUCK: B02's burst, a string's few periods */
    {9, 84, 46},                                         /* GRIT: B10's */
    {5, 120, 4},                                         /* KNOCK: a short loud click (B06: every partial) */
    {5, 120, 30},                                        /* NOISE */
    {7, 40, 60},                                         /* FELT: B08, smooth, slow */
    {1, 70, 104},                                        /* PULSE: B02's pluck, then a little of it blown (the drone alive) */
    {6, 24, 110},                                        /* RAIN: blown by B07's grains */
    {5, 96, 122},                                        /* NONE: only the bow (B06: a noise blowing, a little struck) */
};
C2_FN static uint32_t hv_convert(int16_t *p, uint32_t pr)
{
    uint32_t st = (uint32_t)clamp(p[P_HVTCH], 0, 7), bow = (uint32_t)clamp(p[P_E4], 0, 127);
    int32_t bloom = clamp(p[P_E2], 0, 127);
    p[P_HVTUN] = (int16_t)clamp(p[P_HVPAIR], 0, 7);      /* (TUNE first: MATERIAL takes its slot) */
    if (p[P_HVHOLD] > 0)
        p[P_VOICE] = V_DRONE;
    p[P_HVMAT] = HM_STRING;
    p[P_HVSRC] = HX_MATH;
    p[P_HVSEL] = HV_CV[st][0];
    p[P_E2] = HV_CV[st][1];
    bow = bow ? (bow > 30u ? 96u + (bow - 30u) * 20u / 97u : 96u) : 0u;
    p[P_E4] = (int16_t)(bow > HV_CV[st][2] ? bow : HV_CV[st][2]);   /* (a bow and a blown STRIKE: the more) */
    if (p[P_DLY] < bloom * 3 / 8)
        p[P_DLY] = (int16_t)(bloom * 3 / 8);
    return pr < NELEM(HV_OLDPR) ? HV_OLDPR[pr] : pr;
}

/* a preset's lists (MATERIAL SOURCE FORMULA / LISTEN / PAD, TUNE / VAR; SOURCE before its pick) and MOTION (RATE, the
 * LFO's SHAPE and FILTER, ENV's FILTER) in its MODS (each 0 left out: BAR MATH B01 5+9) */
static const preset_t HIVE_PRESETS[] = {
    /* name, {DECAY SPREAD GRAIN STIFF, LENGTH BRIGHT PLACE BITE}, {ATK DEC SUS REL} */
    /* GAMELAN: a struck bar, B15's burst (IDM, ambient) */
    {"GAMELAN", {70, 6, 76, 0, 20, 96, 28, 0}, {0, 64, 127, 90}, 0, TAG(BELL), FX(0, 0, 25, 35), PAT(3),
     MODS(P_HVSEL, 14, MMOD(1, PS_VEL, PD_E(5), 24))},
    /* MARIMBA: wood, a soft mallet */
    {"MARIMBA", {66, 0, 60, 0, 30, 54, 22, 0}, {0, 64, 127, 70}, 0, TAG(PLUCK), FX(0, 0, 15, 25), PAT(3),
     MODS(P_HVMAT, HM_WOOD, P_HVSEL, 16, MMOD(1, PS_VEL, PD_E(5), 30))},
    /* CAMPANA: a bell, a hard knock, long */
    {"CAMPANA", {88, 10, 110, 4, 8, 100, 40, 0}, {0, 64, 127, 110}, 0, TAG(BELL), FX(0, 0, 10, 45), PAT(3),
     MODS(P_HVMAT, HM_BELL, P_HVSEL, 5)},
    /* VIDRIO: a glass bowl blown by B08, ENV 2 swelling it (ambient, drone) */
    {"VIDRIO", {100, 20, 40, 0, 112, 110, 30, 0}, {50, 64, 127, 100}, 0, TAG(PAD), FX(0, 20, 0, 50), PAT(5),
     MODS(P_HVMAT, HM_GLASS, P_HVSEL, 7, P_LRATE, 18, P_LD_SHP, 14, MMOD(1, PS_ENV2, PD_E(4), 14), P_E2ATK, 90, P_E2SUS, 110)},
    /* SIMPATIA: the strings the song plays (TRACK, ALL): hold a chord, the kick and the hats come out in it */
    {"SIMPATIA", {104, 20, 80, 6, 127, 80, 30, 14}, {20, 64, 127, 90}, 1 | TAG(PAD), FX(0, 0, 0, 40), PAT(5),
     MODS(P_HVMAT, HM_STRING, P_HVSRC, HX_TRACKS, P_LRATE, 10, P_LD_FLT, 10)},
    /* ARCO: the strings bowed by a noisy formula, a drone held (DRONE: STOP lets it go) */
    {"ARCO", {108, 16, 96, 8, 116, 74, 24, 20}, {30, 64, 127, 90}, 1 | TAG(PAD), FX(0, 0, 0, 45), PAT(5),
     MODS(P_HVMAT, HM_STRING, P_HVSEL, 5, P_VOICE, V_DRONE, P_LRATE, 16, P_LD_SHP, 16)},
    /* KOTO: the strings plucked by B02 */
    {"KOTO", {55, 4, 70, 8, 34, 96, 18, 0}, {0, 64, 127, 50}, 1 | TAG(PLUCK), FX(0, 0, 20, 30), PAT(3),
     MODS(P_HVMAT, HM_STRING, P_HVSEL, 1, P_HVTUN, 3, MMOD(1, PS_VEL, PD_E(5), 20))},
    /* PIEL 808: a skin struck by the kit's KICK, BITE: a tuned boom (dubstep, gabber) */
    {"PIEL 808", {54, 0, 64, 0, 40, 70, 10, 70}, {0, 64, 127, 50}, 1 | TAG(BASS), FX(10, 0, 0, 10), PAT(2),
     MODS(P_HVMAT, HM_SKIN, P_HVSRC, HX_PAD)},
    /* BAJO CUERPO: a skin blown by B04, low, the LFO on BRIGHT: a body that wobbles (dubstep) */
    {"BAJO CUERPO", {80, 10, 54, 10, 116, 50, 16, 60}, {4, 64, 127, 30}, 1 | TAG(BASS), FX(20, 0, 0, 0), PAT(2),
     MODS(P_HVMAT, HM_SKIN, P_HVSEL, 3, P_LRATE, 60, P_LD_FLT, 40)},
    /* METAL ROTO: a plate struck by B46, stretched, driven (breakcore, IDM) */
    {"METAL ROTO", {60, 40, 92, 60, 14, 116, 40, 64}, {0, 64, 127, 60}, 0, TAG(FX), FX(10, 0, 20, 20), PAT(4),
     MODS(P_HVMAT, HM_PLATE, P_HVSEL, 45, MMOD(1, PS_RAND, PD_E(1), 30))},
    /* CHAPA: a bar struck by the kit's SNARE, all BITE (gabber, industrial) */
    {"CHAPA", {46, 30, 64, 40, 50, 120, 46, 110}, {0, 64, 127, 40}, 0, TAG(DRUM), FX(20, 0, 10, 15), PAT(4),
     MODS(P_HVSRC, HX_PAD, P_HVSEL, 1)},
    /* BYTES: the body the formula's own bytes (B17, VAR 3): each formula an instrument (IDM, breakcore) */
    {"BYTES", {72, 8, 80, 20, 18, 100, 34, 60}, {0, 64, 127, 70}, 0, TAG(FX), FX(0, 0, 25, 30), PAT(4),
     MODS(P_HVMAT, HM_BYTES, P_HVSEL, 16, P_HVTUN, 3)},
};

static const engine_t ENG_HIVE = {
    .name = "HIVE",
    .page_title = {"BODY", "STRIKE"},                    /* (TOUCH and MOTION the third and fourth, params.c) */
    .edit = {
        {"DECAY", F_PCT, 0, 127, 106, 0},                /* (the defaults HIVE's before: a project stores what is not) */
        {"SPREAD", F_PCT, 0, 127, 18, 0},
        {"GRAIN", F_PCT, 0, 127, 70, 0},
        {"STIFF", F_PCT, 0, 127, 10, 0},
        {"LENGTH", F_PCT, 0, 127, 0, 0},
        {"BRIGHT", F_PCT, 0, 127, 70, 0},
        {"PLACE", F_PCT, 0, 127, 20, 0},
        {"BITE", F_PCT, 0, 127, 10, 0},
    },
    .presets = HIVE_PRESETS,
    .npresets = NELEM(HIVE_PRESETS),
    .poly = HV_NB,                                       /* (a body a voice; the strings the part's) */
    .note_on = hive_note_on,
    .render = hive_render,
    .amp = hive_amp,
    .desc = hive_desc,
    .block = hive_block,
    .knob = {P_HVMAT, P_E0, P_E5, P_E6},                 /* (HOME: MATERIAL DECAY BRIGHT PLACE) */
};
