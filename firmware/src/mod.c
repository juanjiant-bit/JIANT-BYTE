/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
 * Portions Copyright (C) 2026 Juan Ignacio Antonucci (Juan Jiant) */
/* Modulation matrix: per track four slots, each SRC -> DST by AMT (-128..127: 64 = 100 %, 127 = +198 %, -128 = -200 %;
 * v1.1b2, as JIANT FM V10.8.51; was -64..63: every product below Q15 x 128 fits, the sums clamped as before), added to the fixed
 * routings (ENV DEST, LFO DEST). Runs in the audio ISR (fx.c mix_part, voice.c track_render).
 *
 * Sources, Q15:
 *   LFO   the track LFO with its FADE (as LFO DEST), bipolar
 *   ENV   the amp envelope of the voice (after the engine's own amp curve, as ENV DEST), 0..1
 *   VEL   the note-on velocity (before UNISON's level scaling), 0..1
 *   KEY   the note relative to C4, bipolar: +-64 semitones = +-1 (an octave = 0.19)
 *   RAND  a new random value per note-on (its own generator: the shared rng is not touched), bipolar
 *   MODW  MIDI CC1, AT channel aftertouch, EXPR CC11 of the track's channel (seq.c), 0..1; until a
 *         controller arrives (and after CC121 RESET ALL CONTROLLERS) MODW and AT are 0, EXPR 1
 *   STEP  (JIANT) the track's modulation sequence (LFO > MSEQ, a CV sequencer): the level of its step now (LEN steps of
 *         DIV from PLAY; stopped: where it was), 0..1, slewed by SLEW (ms_tick, once a block when a slot reads it)
 *   M1..M4 (JIANT) the project's macros (macro_v, the knobs with LFO held), 0..1: the same for every track, so a
 *         macro reaches as many destinations as the slots that name it
 * Destinations:
 *   per voice (vmod_t, like the fixed routings):
 *     PITCH  AMT 63 at a full source = +-11.8 semitones (as LFO DEST PIT)
 *     CUT    m->cutoff, SHP m->shape: AMT 63 = +-63 steps (as ENV DEST; 127: +-127); the sums are clamped to what
 *            the fixed routings can reach, so the engines see no new range
 *     AMP    a gain <= 1: AMT > 0 the source opens it (AMT 64: silent at 0, full at 1), AMT < 0 closes it
 *            (bipolar sources as 0..1, as LFO DEST AMP); several AMP slots multiply
 *   per track, once per block: PAN, DIST CHO DLY REV (the sends), RATE (LFO rate), VIB (LFO DEST PIT, the
 *     vibrato depth), E1..E8 (the engine's parameters P_E0..P_E7, named by the engine): AMT 64 at a full
 *     source = the parameter's whole range; the sum is clamped to its range
 *   the master (JIANT): CLIP and PNCH (G_CLIP, G_PUNCH, FX > MASTER), from any track's slot, AMT 64 at a full
 *     source = 0..100; the slots of all tracks add (macro_master, once an audio block)
 * A per-voice source on a per-block destination takes the latest note-on's value (VEL, KEY, RAND), ENV the
 * envelope of the latest note-on's voice (one block late, 0 when it has ended).
 *
 * Per-block destinations are modulated in place: mod_begin writes the modulated values into t->p for the
 * part's block (its render and its mix in fx.c mix_part) and mod_end puts the stored values back. Both run
 * in the audio ISR, so nothing outside it ever sees a modulated value (the UI, the editor, projects and
 * presets read and write t->p from the main loop, which the ISR preempts; TIMER5 only fills the MIDI rings),
 * and the engines read t->p as before. An engine reads its parameters in note_on (events_block) unmodulated.
 * Nothing active (every slot with SRC, DST or AMT at 0): no work, and the sound is bit-identical. */
enum { MS_OFF, MS_LFO, MS_ENV, MS_VEL, MS_KEY, MS_RAND, MS_MODW, MS_AT, MS_EXPR, MS_M1, MS_STEP = MS_M1 + 4, MS_NOISE, MS_PROX, MS_ENV2,
       MS_FOLLOW, MS_T1, MS_OCTUP = MS_T1 + NTRK, MS_OCTDN, MS_FNZ, MS_LIFE, MS_BEING, MS_FNHIT, MS_FNNOTE, MS_FNBAR, MS_RAMP, MS_N };   /* (V10.54) FOLLOW: the audio input's envelope */
/* (codex/filter2-mod, the owner: FILTER 2's modulator "on the cutoff or the pitch") F.NOISE: EDIT > FILTER 2's value
 * (voice.c fn_tick: SOFT STEP BREAK bipolar, DUST's spikes 0..1, METAL SOFT's wander), whatever its NOISE; appended (the
 * ids before it kept: projects, presets, the editor). A kit's, EXT's: 0 */
/* (FM's step-RAMP fix) RAMP: a lockless step RAMP's glide, 0..1 (seq.c ramp_src); appended */
/* (V10.7.22, the owner) OCT+ / OCT-: the expression keys as sources (seq.c kx_block), 0..1 / bipolar; a route from one on
 * the track takes it off the pitch (OCT+ no bend, OCT- no pitch vibrato) */   /* (V10.22) ENV2: ENV > ENV 2, per voice */
static volatile int16_t mod_prox;   /* (V10.14) PROX, the Bluetooth proximity: 0..32767 (bt.c bt_prox_step, the main loop; 0
                                     * with Bluetooth off or no central connected) */
static uint32_t div_samples(uint32_t div);   /* fx.c */
#define CLK_START 0xFFFFFFFFu
static uint32_t clk_pos = CLK_START, clk_step;  /* (seq.c click_tick) samples into the transport's 1/16 step, the step of
                                                 * the bar (0..15); after events_block: the block's start */
static uint32_t clk_n;                          /* (JIANT) .. the 1/16 steps since PLAY (the SLICER's and the FX layer's grid) */
static uint32_t ms_clock;        /* (JIANT) samples since PLAY on the transport's grid (fx.c mix_block; seq.c seq_start:
                                  * 0): MS_STEP's place */
enum { MD_OFF, MD_PITCH, MD_CUT, MD_SHP, MD_AMP, MD_PAN, MD_DIST, MD_CHO, MD_DLY, MD_REV, MD_RATE, MD_VIB, MD_E1,
       MD_CLIP = MD_E1 + 8, MD_PNCH, MD_DTIME, MD_DFDBK, MD_DCOL, MD_DMIX, MD_RSIZE, MD_RDAMP, MD_CRATE, MD_CDEPTH, MD_MASTER_END,
       MD_FCUT = MD_MASTER_END, MD_LEVEL, MD_LIFE, MD_X1, MD_FX1 = MD_X1 + 8, MD_N = MD_FX1 + 4 };
/* (FORM 2) MD_X1..: FORM's own beyond its eight (a FORM part's only, per block): every one of its pages' values */
/* (BYTE) DRONE CLAY's DEST knob -> the matrix's destination: every per-voice and per-track one but the master's */
static const uint8_t CLAY_MD[] = {MD_OFF, MD_PITCH, MD_FCUT, MD_SHP, MD_AMP, MD_PAN, MD_DIST, MD_CHO, MD_DLY, MD_REV, MD_RATE,
                                  MD_VIB, MD_E1, MD_E1 + 1, MD_E1 + 2, MD_E1 + 3, MD_E1 + 4, MD_E1 + 5, MD_E1 + 6, MD_E1 + 7,
                                  MD_CUT, MD_LEVEL, MD_LIFE};   /* (CUTOFF: the part's filter, every engine's; VOICE CUT: a voice's own) */
#define CLAY_ND ((int32_t)sizeof CLAY_MD)
/* (funcplay) MD_FX1..: a FUNC part's GROOVE (core.h P_FDEN ..), appended */
static const uint8_t FUNC_XDST[MD_N - MD_FX1] = {P_FDEN, P_FSWG, P_FCPX, P_FRNG};
static const uint8_t FORM_XDST[MD_FX1 - MD_X1] = {P_CAOS, P_ASWING, P_AORDER, P_AGATE, P_CVOI, P_CSTR, P_FRB, P_KEY};   /* (BYTE 0.17) the modulators' AMOUNT and DECAY */
#define MD_GAIN (MD_X1 + 6u)     /* (gainall) FORM_XDST's P_FRB: P_GAIN, a synth's GAIN (EDIT > MORE), per block */
/* (V10.7.34) LIFE (life.c), appended: the sources LIFE (the track's breath: its being's pulse, bipolar) and BEING (its being's
 * height in HOME > LIFE's water, bipolar, up +), the destination LIFE (per block: the track's LIFE, AMT 64 at a full source
 * = 100 %, on top of EDIT > VOICES 3's) */
/* (0.7.0) the FX buses' globals as destinations (a mod sequence on the delay time ..): once an audio block
 * macro_master sums every track's slots on them and fx.c reads the stored value plus that offset through GFX(k) in
 * place of song.g[] (no slot on a bus: the stored value, live for the UI's graphs and the host tests of a bus alone) */
static const uint8_t GFX_ID[8] = {G_DTIME, G_DFDBK, G_DCOLOR, G_DMIX, G_RSIZE, G_RDAMP, G_CRATE, G_CDEPTH};
enum { GF_DTIME, GF_DFDBK, GF_DCOL, GF_DMIX, GF_RSIZE, GF_RDAMP, GF_CRATE, GF_CDEPTH };
static volatile int16_t gfx_off[8];                      /* the matrix's offset on each (0: the stored value, as before) */
static inline int32_t gfx_val(uint32_t k)
{
    int32_t o = gfx_off[k], v = song.g[GFX_ID[k]];
    return o ? clamp(v + o, GP[GFX_ID[k]].min, GP[GFX_ID[k]].max) : v;
}
#define GFX(k) gfx_val(k)
static uint8_t macro_v[4];       /* (JIANT) the macros M1..M4, 0..127: the project's (project.c), LFO held turns them */
/* (JIANT BYTE, phase 6) a macro an equation: macro_f[k] 0 its knob (macro_v, as ever), 1..MAC_NF a formula of MAC_FORMS
 * run once a block (mac_eval: fx.c mix_block), p the song's position in beats (free-running while stopped), A the
 * knob's value; its output (0 .. 1) is the macro the matrix reads (macro_e). Chosen on the macro's knob turned left past
 * 0 (ui_input.c macro_turn); kept in the project's 'M' 'F' block */
static const char *const MAC_FORMS[] = {
    "tri(p/4)/2+.5",                                 /* TRI: a bar */
    "sin(p/2)/2+.5",                                 /* SIN: two beats */
    "saw(p/4)/2+.5",                                 /* RAMP: up a bar */
    "1-(p-floor(p))",                                /* DECAY: each beat */
    "p-floor(p)",                                    /* RISE: each beat */
    "sqr(p)/2+.5",                                   /* SQR: half a beat on, half off */
    "fix(\"0369\"[int(p)&3]-48)/9",                  /* STEP: four steps a bar */
    "rnd(floor(p*2))/2+.5",                          /* S&H: a new value each 1/8 */
    "rnd(floor(p/4))/2+.5",                          /* S&HBR: each bar */
    "sin(p/16)*sin(p/7)/2+.5",                       /* DRIFT: slow, never quite again */
    "fix((int(p*4)^int(p))&7)/7",                    /* BITS: the 1/16s xor the beats */
    "tri(p*4)/2+.5",                                 /* FAST: four a beat */
    "fix(int(p*2)*5%8)/7",                           /* SEQ: a line of eighths */
    "(sin(p/2)>0?1.:0.)*(1-(p-floor(p)))",           /* GATE: decays, a beat on, a beat off */
};
static const char N_MACF[] = "TRI\0SIN\0RAMP\0DECAY\0RISE\0SQR\0STEP\0S&H\0S&HBR\0DRIFT\0BITS\0FAST\0SEQ\0GATE";   /* (str_nth: a text each, no pointer each) */
#define MAC_NF (sizeof MAC_FORMS / sizeof MAC_FORMS[0])
/* (a name a macro formula: tests/macro_eq_test.c) */
static uint8_t macro_f[4];                           /* 0, or 1 + the formula of MAC_FORMS */
static uint8_t macro_e[4];                           /* the macro the matrix reads, 0..127 */
static fvm_prog_t mac_prg[4];
static fvm_ins_t mac_ins[4][20] __attribute__((section(".pool"), aligned(4)));
static uint16_t mac_id[4];
static int32_t mac_st[4][2];
static uint32_t mac_free;                            /* (stopped: beats, Q16, from the blocks) */
/* a macro's knob turned s (ui_input.c, ui_layer.c): the value as ever; turned left past 0, its equations (1..MAC_NF),
 * right back down them to the knob (0) */
static void macro_turn(uint32_t k, int32_t s, int32_t acc)
{
    k &= 3u;
    if (macro_f[k] || (macro_v[k] == 0u && s < 0)) {
        macro_f[k] = (uint8_t)(s < 0 ? (macro_f[k] < MAC_NF ? macro_f[k] + 1u : MAC_NF) : macro_f[k] - 1u);
        return;
    }
    macro_v[k] = (uint8_t)clamp(macro_v[k] + acc, 0, 127);
}
/* its card: EQ:<name> and the equation's value now, or the knob's % */
static void macro_card(uint32_t c, char *val, uint32_t cap, const char **unit, int32_t *ratio)
{
    c &= 3u;
    if (macro_f[c] && macro_f[c] <= MAC_NF) {
        val[0] = 'E', val[1] = 'Q', val[2] = ':';
        str_cpy(val + 3, str_nth(N_MACF, macro_f[c] - 1u), cap - 3u);
        *unit = "";
        *ratio = macro_e[c] * 1000 / 127;
        return;
    }
    fmt_int(val, macro_v[c] * 100 / 127);
    *unit = "%";
    *ratio = macro_v[c] * 1000 / 127;
}
static void mac_eval(uint32_t beat_q16)
{
    uint32_t k;
    for (k = 0; k < 4u; k++) {
        uint32_t f = macro_f[k];
        if (!f || f > MAC_NF) {
            macro_e[k] = macro_v[k];
            continue;
        }
        if (!mac_prg[k].ins)
            fvm_prog_init(&mac_prg[k], mac_ins[k], 20u);
        if ((void)fvm_want(3u * NTRK + k, &mac_prg[k], &mac_id[k], f, MAC_FORMS[f - 1u], 2u), mac_id[k] != f) {
            macro_e[k] = macro_v[k];                 /* (c1fault: until the main loop compiled it, fvm_serve) */
            continue;
        }
        {
            uint32_t o;
            int32_t v;
            fvm_env_t en = {{0, 0, 0, 0, 0}, {0}, mac_st[k]};
            en.u[FU_BEAT] = beat_q16;
            en.u[FU_A] = macro_v[k];
            en.u[FU_AF] = macro_v[k] * 516u;
            fvm_run(&mac_prg[k], &en, &lofi_work[MC_CPU() & 1u].s, 1u, &o);
            v = mac_prg[k].ty == FT_FIX ? (int32_t)o : (int32_t)(o & 255u) << 8;
            v = v < 0 ? 0 : v > 65536 ? 65536 : v;
            macro_e[k] = (uint8_t)((v * 127 + 32768) >> 16);
        }
    }
}
_Static_assert(N_MSRC_N == MS_N && N_MDST_N == MD_N, "N_MSRC / N_MDST == MS_* / MD_*");
_Static_assert(PS_LFO == MS_LFO && PS_ENV2 == MS_ENV2 && PS_NOISE == MS_NOISE && PS_MODW == MS_MODW && PS_RAND == MS_RAND &&
               PD_VIB == MD_VIB && PD_E1 == MD_E1 && PD_FCUT == MD_FCUT && PD_LEVEL == MD_LEVEL && PD_REV == MD_REV,
               "core.h PS_* / PD_* (a preset's MOD slots) == MS_* / MD_*");
_Static_assert(LW_DRIFT == 5, "core.h LW_*: params.c N_LWAVE6");
_Static_assert(P_M2SRC == P_M1SRC + 3 && P_M4AMT == P_M1SRC + 11 && P_M4AMT + 1 == P_FM1_ATK, "matrix slots: 3 ids each");
#define NMSLOT 4u
#define MS_VMASK ((1u << MS_ENV) | (1u << MS_VEL) | (1u << MS_KEY) | (1u << MS_RAND) | (1u << MS_ENV2))
#define MS_VOICE(s) ((MS_VMASK >> ((s) & 31u)) & 1u)   /* a value per voice: ENV VEL KEY RAND, (V10.22) ENV2 */
#define MS_BIPOLAR(s) ((s) == MS_LFO || (s) == MS_KEY || (s) == MS_RAND || (s) == MS_NOISE || (s) == MS_FNZ || \
                       ((s) >= MS_LIFE && (s) < MS_RAMP && (uint32_t)(s) - MS_FNHIT > 1u))   /* (funcmotion: FN BAR, not HIT NOTE) */

_Static_assert(MS_N <= 33 && MD_N <= 64, "matrix UI bitsets hold all IDs (ui_layer.c: the destinations in 64 bits; "
               "MS_VOICE's mask reads RAMP, 32, as OFF)");

/* the track parameter of a per-block destination (devcpu2: mod_param_q the RAM code's copy, mod_begin's; mod_param the
 * flash's, the Bluetooth segment's names too) */
static inline __attribute__((always_inline)) uint32_t mod_param_q(uint32_t d)
{
    static const uint8_t ID[MD_E1] RAM_RO(mod_id) = {[MD_PAN] = P_PAN, [MD_DIST] = P_DIST, [MD_CHO] = P_CHOR, [MD_DLY] = P_DLY,
                                      [MD_REV] = P_REV, [MD_RATE] = P_LRATE, [MD_VIB] = P_LD_PIT};
    if (d == MD_FCUT) return P_FCUT;
    if (d == MD_LEVEL) return P_LEVEL;
    if (d >= MD_X1) return d >= MD_FX1 ? FUNC_XDST[d - MD_FX1] : FORM_XDST[d - MD_X1];
    return d >= MD_E1 ? P_E0 + d - MD_E1 : ID[d];
}
static uint32_t mod_param(uint32_t d) { return mod_param_q(d); }

/* The mode's parameter range, not its engine's generic fallback descriptor. */
static const param_desc_t *mod_track_desc(const track_t *t, uint32_t id)
{
    if (id >= P_E0) {
        const engine_t *e = ENGINES[eng_idx(t->engine)];
        const param_desc_t *d = e->desc ? e->desc(t, id - P_E0) : 0;
        return d ? d : &e->edit[id - P_E0];
    }
    return &TP[id];
}

typedef struct {                 /* the part in mix_part (one at a time) */
    uint8_t on;                  /* a slot is active: track_render calls mod_voice */
    uint8_t amp;                 /* an AMP slot: the voice gain applies */
    uint8_t nv, nk;              /* voice terms, per-block parameters held */
    int32_t pit, cut, shp, gain; /* per voice, from the per-track sources (gain Q15) */
    uint8_t vsrc[NMSLOT], vdst[NMSLOT];
    int8_t vamt[NMSLOT];
    uint8_t kid[NMSLOT + 9u];    /* per-block: the parameter, its stored value (V10.7.34: and LIFE's three sends; BYTE:
                                  * DRONE CLAY's four; funcmotion: PAN, A) */
    int16_t keep[NMSLOT + 9u];
    int16_t lof;                 /* (V10.7.34) the slots on LIFE this block (0..100 more or less: life.c life_pt) */
} mod_t;
static mod_t mod_c[2];                      /* (JIANT 0.6.71) one a core: each renders its own parts at once (fx.c mix_block) */
#define MOD (mod_c[MC_CPU() & 1u])

static uint32_t mod_seed = 0x2545F491u;
static int16_t mod_rand(void)    /* RAND of a note-on: xorshift32, bipolar */
{
    mod_seed ^= mod_seed << 13;
    mod_seed ^= mod_seed >> 17;
    mod_seed ^= mod_seed << 5;
    return (int16_t)(mod_seed >> 16);
}

static int32_t mod_key(uint32_t note) { return clamp(((int32_t)note - 60) * 512, -32767, 32767); }

/* (JIANT 0.7.8) a smooth value noise, -32768..32767: a new random point every 2^lg steps of clk, eased between
 * (smoothstep); seed picks the stream. No state. DRIFT's per voice (voice.c), NOISE's per track (mod_tsrc) */
static int32_t drift_noise(uint32_t seed, uint32_t clk, uint32_t lg)   /* (0.7.9: a point every 2^lg steps, no divide) */
{
    uint32_t k = clk >> lg, f = ((clk & ((1u << lg) - 1u)) << 8) >> lg, a = (seed + k) * 2654435761u,
             b = (seed + k + 1u) * 2654435761u;
    int32_t ya, yb;
    a ^= a >> 15; a *= 2246822519u; a ^= a >> 13;
    b ^= b >> 15; b *= 2246822519u; b ^= b >> 13;
    ya = (int32_t)(a >> 16) - 32768;
    yb = (int32_t)(b >> 16) - 32768;
    f = f * f * (768u - 2u * f) >> 16;                  /* smoothstep, 0..256 */
    return ya + (((yb - ya) * (int32_t)f) >> 8);
}
static uint32_t mns_clk;         /* (0.7.8) NOISE's clock: audio blocks (macro_master) */
/* (V10.54) FOLLOW: the audio input's envelope (eng_input.c uin_l / uin_r, both inputs), 0..32767: its peak each block,
 * up at once (half the way a block), down in ~50 ms; x2 (an input rarely peaks at full scale). ain_pk: each input's peak
 * for the INPUT page's meters */
/* Each renderer publishes one peak. macro_master consumes it after the previous
 * job's join/csync and keeps the envelope immutable throughout the next block.
 * Shared-cache hardware: one writer per track; no UI meter or audio buffer. */
static int16_t track_env[NTRK];
static volatile int16_t track_pk[NTRK];
static uint8_t track_follow_mask;
static int32_t follow_step(int32_t env, int32_t peak)
{
    return env + (peak > env ? (peak - env + 1) >> 1 : -((env - peak + 31) >> 5));
}
static int32_t mod_follow, ain_fol;
static int16_t ain_pk[2];
static __attribute__((noinline)) void ain_follow(void)
{
    int32_t pl = 0, pr = 0, pk;
    uint32_t i;
    if (uin_on)
        for (i = 0; i < CTL; i++) {
            int32_t a = uin_l[i] < 0 ? -uin_l[i] : uin_l[i], b = uin_r[i] < 0 ? -uin_r[i] : uin_r[i];
            if (a > pl) pl = a;
            if (b > pr) pr = b;
        }
    pk = pl > pr ? pl : pr;
    ain_fol = follow_step(ain_fol, pk);
    mod_follow = clamp(ain_fol * 2, 0, 32767);
    ain_pk[0] = (int16_t)(pl > ain_pk[0] ? clamp(pl, 0, 32767) : ain_pk[0] - ((ain_pk[0] + 31) >> 5));
    ain_pk[1] = (int16_t)(pr > ain_pk[1] ? clamp(pr, 0, 32767) : ain_pk[1] - ((ain_pk[1] + 31) >> 5));
}

/* (V10.6z4) the expression keys' ramps (seq.c kx_block, here for OCT+ / OCT- as sources) */
#define KX_BSS __attribute__((section(".bss.kx")))   /* (out of the merged statics, as fx.c's djf: theirs keep their places) */
static volatile uint8_t kx_semi KX_BSS;            /* the bend's range, semitones (0: OFF) */
static uint16_t kx_amt[NTRK][2] KX_BSS, kx_ph[NTRK] KX_BSS;   /* the ramps (vibrato depth, bend: 0..65535), the vibrato's phase */
/* (VEL, core.h P_TVEL) a velocity as track t's sound takes it: its distance from 100 scaled by VEL / 127 (127: as
 * played; 0: 100). (V10.7.22) the matrix's VEL follows the velocity as played: seq.c tvel, vel_note; voice.c vel_sound */
static inline uint32_t tvel_of(const track_t *t, uint32_t v)
{
    return (uint32_t)(100 + ((int32_t)v - 100) * t->p[P_TVEL] / 127);
}
static void vel_note(track_t *t, uint32_t vel);   /* (seq.c) */
/* track i's bend (k 1: smoothstep of its ramp, Q12 0..4096) or vibrato's wave (k 0: a sine near enough, Q15) */
static __attribute__((noinline)) int32_t kx_shape(uint32_t i, uint32_t k)
{
    int32_t x = (kx_amt[i][1] + 8) >> 4, q = (int16_t)kx_ph[i];
    return k ? (x * x >> 12) * (3 * 4096 - 2 * x) >> 12 : q * (32768 - (q < 0 ? -q : q)) >> 13;
}
/* (V10.7.22) the sources: OCT+ the bend's curve, Q15 (OCT BEND OFF: 0), OCT- the vibrato, its depth faded in, bipolar.
 * (Out of line, as kx_shape and kx_route: new code at the image's end, the sound's code where it was) */
static __attribute__((noinline)) int32_t kx_src(const track_t *t, uint32_t s)
{
    uint32_t i = (uint32_t)(t - trk);
    return s == MS_OCTUP ? (kx_semi ? kx_shape(i, 1u) << 3 : 0) : kx_shape(i, 0u) * (kx_amt[i][0] >> 1) >> 15;
}
/* track i's slots routing OCT- (bit 0) / OCT+ (bit 1): those keys are off its pitch (seq.c kx_block) */
static __attribute__((noinline)) uint32_t kx_route(uint32_t i)
{
    const int16_t *p = &trk[i].p[P_M1SRC];
    uint32_t k, m = 0, s;
    for (k = 0; k < 12u; k += 3u)
        if ((s = (uint32_t)p[k] - MS_OCTUP) < 2u && p[k + 1u] && p[k + 2u])
            m |= 2u >> s;
    return m;
}
/* (v1.5.0) the ARP's MOD on TIMB DEC PAN CUT (arp_mod, through the LIFE hook): the parts it moves, life.c life_master's
 * mask (set by an ARP hit, seq.c arp_step_on; let go by the main loop, seq.c arp_poll, once the ARP or its AMOUNT is off) */
static volatile uint8_t arp_mr;
#include "life.c"                                       /* (V10.7.34) LIFE: what it needs is above */
static int32_t fn_src(const track_t *t);                /* (filter2-mod: voice.c, F.NOISE) */
static int32_t ramp_src(const track_t *t);              /* (seq.c: RAMP) */
/* source s of the track: the per-track ones, the per-voice ones of the latest note-on */
static int32_t mod_tsrc(const track_t *t, uint32_t s, int32_t lfo)
{
    if (s >= MS_T1) return s == MS_RAMP ? ramp_src(t) : s < MS_OCTUP ? track_env[s - MS_T1] : s == MS_FNZ ? fn_src(t) : s >= MS_FNHIT ? 0 : s >= MS_LIFE ? life_src(t, s) : kx_src(t, s);   /* (V10.7.22
                                                         * OCT+ OCT-: the keys; filter2-mod F.NOISE) */
    if ((s == MS_ENV || s == MS_ENV2) && (t->m_vi >= NVOICE || !t->v[t->m_vi].active)) return 0;
    switch (s) {
    case MS_LFO:
        return lfo;
    case MS_ENV:
        return t->m_env;
    case MS_VEL:
        return t->m_vel * 258;
    case MS_KEY:
        return mod_key(t->m_key);
    case MS_RAND:
        return t->m_rnd;
    case MS_MODW:
        return t->mw * 258;
    case MS_AT:
        return t->at * 258;
    case MS_EXPR:
        return (127 - t->ex_off) * 258;
    case MS_STEP:
        return t->ms_v;
    case MS_PROX:                                       /* (V10.14) a hand near the antenna (bt.c) */
        return mod_prox;
    case MS_NOISE:                                      /* (0.7.8) a random wander, a new point every ~46 ms, eased */
        return drift_noise((uint32_t)(t - trk) * 7919u + 0x1234u, mns_clk, 6u - (CTL_LOG2 - 5u));
    default:
        return s == MS_ENV2 ? t->m_env2 : s == MS_FOLLOW ? mod_follow : macro_e[(s - MS_M1) & 3u] * 258;   /* (V10.22 ENV2: out of the switch's run) */
    }
}

/* AMP: the gain (Q15, 0..32767) of source x (bipolar: as 0..1) at amount a */
static int32_t mod_gain(uint32_t s, int32_t x, int32_t a)
{
    int32_t u = MS_BIPOLAR(s) ? (x + 32768) >> 1 : x;
    return clamp(32767 - (a > 0 ? ((32767 - u) * a) >> 6 : (u * -a) >> 6), 0, 32767);
}

/* a per-voice destination d by source value x, amount a */
static void mod_voice_add(uint32_t s, uint32_t d, int32_t x, int32_t a, int32_t *pit, int32_t *cut, int32_t *shp,
                          int32_t *gain)
{
    if (d == MD_PITCH)
        *pit += (x * a * 3) >> 15;
    else if (d == MD_CUT)
        *cut += (x * a) >> 7;
    else if (d == MD_SHP)
        *shp += (x * a) >> 7;
    else
        *gain = mulq15(*gain, mod_gain(s, x, a));
}

/* (JIANT) MS_STEP: the level of the step now towards t->ms_v, at SLEW's pace (0: at once; 127: ~1.5 s) */
static __attribute__((noinline)) void ms_tick(track_t *t)
{
    const int16_t *p = t->p;
    uint32_t per = div_samples((uint32_t)p[P_MSDIV]), len = p[P_MSLEN] > 0 ? (uint32_t)p[P_MSLEN] : 1u;
    int32_t target = p[P_MS0 + (per ? ms_clock / per % len : 0u)] * 258, s = p[P_MSSLW];
    if (!s) {
        t->ms_v = target;
        return;
    }
    t->ms_v += ((target - t->ms_v) * (32767 / (1 + s * s / (8 * (int32_t)CTL / 32)))) >> 15;   /* (a block of 32's step: 1 / (1 + s^2 / 8)) */
}

/* before a part's block (fx.c mix_part): the per-track offsets, the per-block destinations into t->p.
 * 0 = no slot active (then nothing changed) */
/* (BYTE, as JIANT FM's port) DRONE CLAY's four slots, only when its track's CLAY is on: out of mod_begin, which every
 * part runs every block */
/* (a per-block destination id moved by x, Q15 of its range: its slot among the block's, kept to put back) */
static void clay_off(track_t *t, mod_t *mp, int32_t *off, uint32_t id, int32_t x)
{
    const param_desc_t *pd = mod_track_desc(t, id);
    uint32_t j;
    for (j = 0; j < mp->nk && mp->kid[j] != id; j++)
        ;
    if (j == mp->nk) {
        mp->kid[j] = (uint8_t)id;
        mp->keep[j] = t->p[id];
        off[j] = 0;
        mp->nk++;
    }
    off[j] += (x * (id == P_LRATE ? 127 : pd->max - pd->min)) >> 15;
}
static __attribute__((noinline)) void clay_mod(track_t *t, mod_t *mp, int32_t *off, uint32_t tr)
{
    const clay_hb_t *hb = &form_st[tr].hb;
    uint32_t k;
    if (hb->on) {                                       /* (BYTE) the HITs' bundle (seq.c clay_tick): the voice as a drum,
                                                         * any engine: its pitch and noise, its level gated, the CUTOFF */
        mp->pit += hb->pit;
        mp->amp = 1u;
        mp->gain = mulq15(mp->gain, hb->gain);
        if (hb->cut)
            clay_off(t, mp, off, mod_param(MD_FCUT), hb->cut);
    }
    if (!clay[tr][CL_RATE] && t->p[P_SUS] < 100)      /* (the owner: "any engine") a held drone held: a decaying envelope
                                                         * (a pluck's, any engine's) sustains while it is (RATE: struck) */
        clay_off(t, mp, off, P_SUS, (100 - t->p[P_SUS]) * 258);
    for (k = 0; k < 4u; k++) {                   /* (BYTE) DRONE CLAY's four: what each adds now on its DEST, as a
                                                         * slot of the whole range (seq.c clay_tick; its AMOUNT in it) */
        uint32_t d = CLAY_MD[clamp(clay[tr][CL_MF(k, 0u)], 0, CLAY_ND - 1)];
        int32_t x = clay_vk(tr, k);
        if (!d || !x)
            continue;
        if (d <= MD_AMP) {
            if (clay_is_hit(clay[tr], k) && (d == MD_PITCH || d == MD_AMP))
                continue;                               /* (a HIT's pitch and level: its bundle's) */
            mp->amp |= d == MD_AMP;
            mod_voice_add(MS_LFO, d, x, 64, &mp->pit, &mp->cut, &mp->shp, &mp->gain);
            continue;
        }
        if (d == MD_LIFE) {
            mp->lof = (int16_t)clamp(mp->lof + ((x * 100) >> 15), -100, 100);
            continue;
        }
        {   /* (the owner: "any engine, a sensible depth") a knob over its middle moved down, under it up: a
             * one-sided shape (a ramp, a hit, a gate) always has room to move it (an open CUTOFF is closed) */
            uint32_t id = mod_param(d);
            const param_desc_t *pd = mod_track_desc(t, id);
            if (id != P_LRATE && 2 * (int32_t)t->p[id] > pd->max + pd->min)
                x = -x;
            clay_off(t, mp, off, id, x);
        }
    }
}
/* (JIANT FM V10.8.89's) GLO > GLOBAL ENVELOPE (params.c genv_v) on track t, once a part's block while a knob is off its
 * middle (life.mr: life_master's mask, LIFE's routes or this): ATK DEC REL each moved by its knob's steps (their times x
 * 10000^(k/127)), SUS times that factor (GENV_F), and a DRUM-W kit's DECAY (P_E3: its hits') moved by DECAY's steps x1.5
 * (the kit's 9 octaves over 127 against ENV's 13.3: the same factor), added to what the slots move them by, put back by
 * mod_end. A parameter with no room left among the block's stays as it is. In the flash, as life_mod */
/* (v1.5.0) the parameter an ARP MOD destination k (0 TIMB, 1 DEC, 2 PAN, 3 CUT) moves on engine e (eng_idx): WAVE's POS,
 * MATH's VAR, DRUM-W's WT POS; ENV's DECAY (HIVE's, a kit's own DECAY); PAN; the part's CUTOFF. 0xFF: the voices' own (HIVE's
 * shape; MATH's and HIVE's cut), or none (ALIEN, EXT) */
static uint32_t arp_mod_id(uint32_t e, uint32_t k)
{
    if (e == ENGI_ALIEN || e == ENGI_INPUT)
        return 0xFFu;
    if (!k)
        return e == ENGI_WAVE ? P_E1 : e == ENGI_LOFI ? P_E3 : e == ENGI_DRUM ? P_E2 : 0xFFu;
    if (k == 1u)
        return e == ENGI_HIVE ? P_E0 : e == ENGI_DRUM ? P_E3 : P_DEC;
    return k == 2u ? P_PAN : e == ENGI_LOFI || e == ENGI_HIVE ? 0xFFu : P_FCUT;
}
/* (v1.5.0, the owner's "timbre arpeggiator with AMOUNT") the ARP's MOD on track t, once a part's block while arp_mr has it
 * (genv_mod, the LIFE hook: in the flash): the last hit's value (s.mv, held to the next one, AMOUNT in it) on its DEST's
 * TIMB DEC PAN CUT, up to half their range each way, added to what the slots move them by, put back by mod_end. AMOUNT 0
 * never gets here (seq.c arp_step_on): the sound bit for bit */
static __attribute__((noinline, minsize)) void arp_mod(track_t *t, int32_t *off)
{
    mod_t *const mp = &MOD;
    uint32_t b, k, j, id, e = eng_idx(t->engine);
    int32_t x = (int32_t)t->ar.s.mv - 128;
    if (!t->p[P_AMODE] || !t->ax.amt || !x)
        return;
    b = arpc_dest_bits(t->ax.dest < ARPC_NDEST - 1u ? t->ax.dest + 1u : ARPC_D_TIMB);
    for (k = 0; k < 4u; k++) {
        if (!((b >> k) & 1u))
            continue;
        if ((id = arp_mod_id(e, k)) == 0xFFu) {         /* (the voices': a Q15 of their range, half of it) */
            if (!k && e == ENGI_HIVE)
                mp->shp += x * 129;
            else if (k == 3u && (e == ENGI_LOFI || e == ENGI_HIVE))
                mp->cut += x * 129;
            continue;
        }
        for (j = 0; j < mp->nk && mp->kid[j] != id; j++)
            ;
        if (j == mp->nk) {
            if (j >= sizeof mp->kid)                    /* (no room left: as it is) */
                continue;
            mp->kid[j] = (uint8_t)id;
            mp->keep[j] = t->p[id];
            off[j] = 0;
            mp->nk++;
        }
        off[j] += x >> 1;                               /* (each a 0..127 knob, PAN -64..63: its steps) */
    }
}
static __attribute__((noinline, minsize)) void genv_mod(track_t *t, int32_t *off)
{
    mod_t *const mp = &MOD;
    uint32_t k, j, id;
    if ((life.rt >> ((uint32_t)(t - trk) % NTRK)) & 1u)
        life_mod(t, off);                               /* (LIFE's routes on it, as before) */
    if ((arp_mr >> ((uint32_t)(t - trk) % NTRK)) & 1u)
        arp_mod(t, off);                                /* (v1.5.0) the ARP's MOD */
    if (!GENV_ON)
        return;
    for (k = 0; k < 5u; k++) {
        int32_t g = genv_v[k & 3u], v = t->p[P_ATK + (k & 3u)], f = GENV_F[g < 0 ? -g : g], d = v + g;
        if (k == 2u)
            d = g > 0 ? (v * f + 32) >> 6 : (v * 64 + f / 2) / f;
        d = clamp(d, 0, 127) - v;
        if (k == 4u)
            d = t->engine == ENGI_DRUM ? genv_v[1] + (genv_v[1] >> 1) : 0;
        if (!d)
            continue;
        id = k < 4u ? P_ATK + k : P_E3;
        for (j = 0; j < mp->nk && mp->kid[j] != id; j++)
            ;
        if (j == mp->nk) {
            if (j >= sizeof mp->kid)                    /* (no room left: as it is) */
                continue;
            mp->kid[j] = (uint8_t)id;
            mp->keep[j] = t->p[id];
            off[j] = 0;
            mp->nk++;
        }
        off[j] += d;                                    /* (each a 0..127 knob: its steps) */
    }
}
static void (*const volatile LIFE_MOD)(track_t *, int32_t *) RAM_RO(life_mod) = genv_mod;   /* (mod_begin's RAM copy: its
                                                         * reach; GLOBAL ENVELOPE's, life_mod first) */
static uint8_t al_on;                                   /* (v1.4a1) eng_alien.c: bit tr, part tr's station layers on it */
static void al_mod(track_t *t, mod_t *mp, int32_t *off);   /* (eng_alien.c, in the flash) */
static void (*const volatile AL_MOD)(track_t *, mod_t *, int32_t *) RAM_RO(al_mod_p) = al_mod;
static __attribute__((noinline)) int mod_begin(track_t *t)
{
    mod_t *const mp = &MOD;                          /* (0.6.71) this core's */
    const int16_t *p = t->p;
    int32_t lfo, off[NMSLOT + 9u];
    uint32_t k, j, tr = (uint32_t)(t - trk) % NTRK, cl = clay[tr][CL_ON] != 0;
    mp->on = 0;
    math_request[(uint32_t)(t-trk)]=0;
    math_request_base[(uint32_t)(t-trk)]=(uint32_t)clamp(t->p[P_E2],0,191)|((uint32_t)clamp(t->p[P_E3],0,127)<<8);
    for (k = 0; k < NMSLOT; k++)
        if (p[P_M1SRC + 3u * k] && p[P_M1DST + 3u * k] && p[P_M1AMT + 3u * k])
            break;
    if (k == NMSLOT && !cl && !(((life.mr | al_on) >> tr) & 1u))   /* (v1.3b6) LIFE's routes on it (life.c life_master);
                                                         * GLOBAL ENVELOPE on (life.mr: every track); (v1.4a1) an ALIEN station's layer */
        return 0;
    lfo = mulq15(t->lfo_val, t->lfo_fade);              /* (the LFO of the block before: track_render ticks it) */
    for (j = k; j < NMSLOT; j++)
        if (p[P_M1SRC + 3u * j] == MS_STEP && p[P_M1AMT + 3u * j]) {
            ms_tick(t);                                 /* (once, for every slot reading it) */
            break;
        }
    mp->on = 1u;
    mp->amp = 0;
    mp->nv = mp->nk = 0;
    mp->pit = mp->cut = mp->shp = 0;
    mp->gain = 32767;
    mp->lof = 0;
    for (; k < NMSLOT; k++) {
        uint32_t s = (uint32_t)p[P_M1SRC + 3u * k], d = (uint32_t)p[P_M1DST + 3u * k];
        int32_t a = p[P_M1AMT + 3u * k], x;
        if (!s || !d || !a || s >= MS_N || d >= MD_N || (d >= MD_CLIP && d < MD_MASTER_END))   /* (the master's: macro_master) */
            continue;
        /* These engines have no voice-level CUT consumer: use their track filter. */
        if (d == MD_CUT && t->engine == ENGI_DRUM) d = MD_FCUT;
        if (d <= MD_AMP) {                              /* per voice */
            mp->amp |= d == MD_AMP;
            if (MS_VOICE(s)) {
                mp->vsrc[mp->nv] = (uint8_t)s;
                mp->vdst[mp->nv] = (uint8_t)d;
                mp->vamt[mp->nv++] = (int8_t)a;
            } else {
                mod_voice_add(s, d, mod_tsrc(t, s, lfo), a, &mp->pit, &mp->cut, &mp->shp, &mp->gain);
            }
            continue;
        }
        {                                               /* per block: AMT 64 = the whole range */
            uint32_t id = mod_param_q(d);
            const param_desc_t *pd;
            x = mod_tsrc(t, s, lfo);
            if (d == MD_LIFE) {                         /* (V10.7.34) the track's LIFE, this block (life.c life_pt) */
                mp->lof = (int16_t)clamp(mp->lof + ((((x * a) >> 6) * 100) >> 15), -100, 100);
                continue;
            }
            pd = mod_track_desc(t, id);
            if (d == MD_FX1 + 2u)                       /* (funcplay) COMPLEX, stored the other way round */
                x = -x;
            for (j = 0; j < mp->nk && mp->kid[j] != id; j++)
                ;
            if (j == mp->nk) {
                mp->kid[j] = (uint8_t)id;
                mp->keep[j] = p[id];
                off[j] = 0;
                mp->nk++;
            }
            off[j] += (((x * a) >> 6) * (id == P_LRATE ? 127 : pd->max - pd->min)) >> 15;   /* (0.6.51: RATE's free span,
                                                                                               * as before its in-time values) */
        }
    }
    if (cl)                                             /* (BYTE) DRONE CLAY's four, off the hot path (clay_mod) */
        clay_mod(t, mp, off, tr);
    if ((al_on >> tr) & 1u)                             /* (v1.4a1) ALIEN's station: its sends and MOD on the part's */
        AL_MOD(t, mp, off);
    if ((life.mr >> tr) & 1u)                           /* (v1.3b6, JIANT FM's LIFE) FILTER TIMBRE STEREO FX: after the slots
                                                         * (the matrix's LIFE on the track in mp->lof), in the flash */
        LIFE_MOD(t, off);
    for (j = 0; j < mp->nk; j++) {
        uint32_t id = mp->kid[j];
        const param_desc_t *pd = mod_track_desc(t, id);
        int32_t lo = pd->min, hi = pd->max;
        if (id == P_LRATE)                              /* (0.6.51) the LFO's RATE moved within its kind: free / in time */
            lo = mp->keep[j] < 0 ? lo : 0, hi = mp->keep[j] < 0 ? -1 : hi;
        t->p[id] = (int16_t)clamp(mp->keep[j] + off[j], lo, hi);
    }
    if(t->engine==ENGI_LOFI&&t->p[P_E1]==RW_USER)
        for(j=0;j<mp->nk;j++)if(mp->kid[j]==P_E2||mp->kid[j]==P_E3){
            math_request[(uint32_t)(t-trk)]=0x80000000u|(uint32_t)clamp(t->p[P_E2],0,191)|((uint32_t)clamp(t->p[P_E3],0,127)<<8);
            break;
        }
    return 1;
}

/* (JIANT) once an audio block, before the parts (fx.c): CLIP and PUNCH as the master plays them, the stored
 * values plus every track's slots on them (per-voice sources: the latest note-on's value; LFO: the block before) */
static void (*const volatile DLY_REV_SET)(void);         /* (fx.c: REVERSE's grains, set from flash) */
static __attribute__((noinline)) void macro_master(void)
{
    int32_t off[MD_MASTER_END - MD_CLIP] = {0};
    uint32_t i, k, any = 0, sw1 = 0;
    mns_clk++;
    DLY_REV_SET();
#if FELUCCA_SWARM
    if (ain_sw)                                         /* (SWARM: a track's SOURCE; its own block, a USB input too) */
        AIN_SWARM(CTL);
#endif
    ain_follow();
    for (i = 0; i < NTRK; i++) {
        track_env[i] = (int16_t)follow_step(track_env[i], track_pk[i]);
        track_pk[i] = 0;
    }
    track_follow_mask = 0;
    for (i = 0; i < trk_live; i++) {
        const track_t *t = &trk[i];
        if (t->engine == ENGI_INPUT && t->p[P_E0] == AIN_SW && !sw1)
            ain_tr = (uint8_t)i, sw1 = 1;               /* (SWARM: the first SWARM track's knobs and scale) */
        any |= t->engine == ENGI_INPUT;
        for (k = 0; k < NMSLOT; k++) {
            uint32_t s = (uint32_t)t->p[P_M1SRC + 3u * k], d = (uint32_t)t->p[P_M1DST + 3u * k];
            int32_t a = t->p[P_M1AMT + 3u * k], v;
            if (!s || !a || s >= MS_N || !d || d >= MD_N) continue;
            if (s - MS_T1 < NTRK) track_follow_mask |= (uint8_t)(1u << (s - MS_T1));
            if (d < MD_CLIP || d >= MD_MASTER_END) continue;
            v = (mod_tsrc(t, s, mulq15(t->lfo_val, t->lfo_fade)) * a) >> 6;   /* Q15: AMT 64 at a full source = the range */
            if (d <= MD_PNCH)
                off[d - MD_CLIP] += (v * 100) >> 15;
            else {                                      /* (0.7.0) an FX bus global: its whole range */
                const param_desc_t *pd = &GP[GFX_ID[d - MD_DTIME]];
                off[d - MD_CLIP] += (v * (d == MD_DTIME ? DT_FREE + 47 : pd->max - pd->min)) >> 15;   /* (0.8.4: TIME's
                                                         * range as it was, its free times since appended: a slot's
                                                         * depth the same) */
            }
        }
    }
    ain_any = (uint8_t)any;
    ain_sw = (uint8_t)sw1;
    life_master();                                      /* (V10.7.34) LIFE's block: the beings, who moves whom */
    clip_eff = (int16_t)clamp(song.g[G_CLIP] + off[0], 0, 100);
    pnch_eff = (int16_t)clamp(song.g[G_PUNCH] + off[1], 0, 100);
    for (k = 0; k < 8u; k++)
        gfx_off[k] = (int16_t)clamp(off[MD_DTIME - MD_CLIP + k], -32000, 32000);
}

/* after the part's block (when MOD.on): the stored values back */
static __attribute__((noinline)) void mod_end(track_t *t)
{
    mod_t *const mp = &MOD;                          /* (0.6.71) this core's */
    uint32_t j;
    for (j = 0; j < mp->nk; j++)
        t->p[mp->kid[j]] = mp->keep[j];
    mp->on = 0;
}

/* a voice's modulation (voice.c track_render, when MOD.on), onto its vmod_t m as track_render made it:
 * pitch (the increment again, with the fine factor fine as there), cutoff and shape (clamped to what the
 * fixed routings can reach), the amplitude (and v->env_out, the next block's start). env: its envelope */
static __attribute__((noinline)) void mod_voice(track_t *t, voice_t *v, vmod_t *m, int32_t fine)
{
    mod_t *const mp = &MOD;                          /* (0.6.71) this core's */
    int32_t pit = mp->pit, cut = mp->cut, shp = mp->shp, gain = mp->gain, env = m->envq15;
    uint32_t k;
    if (v == &t->v[t->m_vi]) {
        t->m_env = env;                                 /* ENV of the latest note, for per-block destinations */
        t->m_env2 = m->env2q15;                         /* (V10.22) and its ENV 2 */
    }
    {
        int32_t xv[MS_ENV2 + 1];                               /* (V10.22) the per-voice sources by number, read in the loop */
        xv[MS_ENV] = env;
        xv[MS_VEL] = v->mvel * 258;
        xv[MS_KEY] = mod_key(v->note);
        xv[MS_RAND] = v->mrnd;
        xv[MS_ENV2] = m->env2q15;
        for (k = 0; k < mp->nv; k++) {
            uint32_t s = mp->vsrc[k];
            mod_voice_add(s, mp->vdst[k], xv[s], mp->vamt[k], &pit, &cut, &shp, &gain);
        }
    }
    if (pit) {
        m->pitch16 = clamp(m->pitch16 + pit, 0, 2047);
        m->inc = pitch_inc(m->pitch16);
        if (fine)
            m->inc += (uint32_t)((int32_t)(m->inc >> 12) * fine);
    }
    m->cutoff = clamp(m->cutoff + cut, -150 * 256, 150 * 256);
    m->shape = clamp(m->shape + shp, -62 * 256, 190 * 256);
    if (mp->amp) {
        m->amp1 = mulq15(m->amp1, gain);
        v->env_out = m->amp1;
    }
}

/* a note-on of track t (voice.c trk_note_on): the per-voice sources of the latest note */
static void mod_note(track_t *t, uint32_t note, uint32_t vel)
{
    vel_note(t, vel);                               /* (V10.7.22) m_vel: the velocity as played (VEL: the sound's share) */
    t->m_key = (uint8_t)note;
    t->m_rnd = mod_rand();
}

/* a MIDI controller for track t (seq.c events_block): CC1 / CC11 / channel aftertouch; CC121 resets them */
static __attribute__((noinline)) void mod_midi(track_t *t, uint32_t st, uint32_t d1, uint32_t d2)
{
    if (st == 0xD0u) {
        t->at = (uint8_t)d1;
    } else if (st == 0xB0u) {
        if (d1 == 1u)
            t->mw = (uint8_t)d2;
        else if (d1 == 11u)
            t->ex_off = (uint8_t)(127u - d2);
        else if (d1 == 121u)
            t->mw = t->at = t->ex_off = 0;
    }
}

/* (BYTE) F.NOISE retired: FILTER 2's NOISE is gone (voice.c fn_tick: its value always 0), so a SRC turn steps over it
 * (was the value before the turn, v after); an old route on it stays, shown, until edited */
static int32_t mod_src_turn(int32_t was, int32_t v)
{
    return v == MS_FNZ && v != was ? v + (v > was ? 1 : -1) : v;
}

/* Selection policy only: stored IDs and DSP semantics never change here. */
static int mod_dst_ok(const track_t *t, uint32_t d)     /* (v1.4a1: out of the Bluetooth segment, its room) */
{
    uint32_t e = eng_idx(t->eng_req), k;
    if (d >= MD_N) return 0;
    if (d == MD_CUT) {
    }
    if (d == MD_SHP && e == ENGI_DRUM) return 0;
    if (d >= MD_FX1) return 0;                          /* (FUNC's GROOVE, DRUM-F's: retired; a stored route still drives them) */
    if (d >= MD_X1) return d == MD_GAIN && e != ENGI_DRUM;   /* (FORM's own: retired, DRONE CLAY routes the matrix's;
                                                         * gainall: its RATE B's, a synth's GAIN) */
    if (d == MD_PITCH && e == ENGI_DRUM) return 0;
    if (d >= MD_E1 && d < MD_CLIP) {
        const param_desc_t *pd = track_desc(t, P_E0 + (k = d - MD_E1));
        if (!pd->label || !pd->label[0] || pd->label[0] == '-' || pd->max - pd->min <= 1) return 0;
    }
    return 1;
}

/* Hide exact aliases and composite legacy controls from new routes. */
BTAPP_FN static int mod_dst_offer_bt(const track_t *t, uint32_t d)
{
    uint32_t e = eng_idx(t->eng_req);
    if (!mod_dst_ok(t, d)) return 0;
    return !(d == MD_CUT && e == ENGI_DRUM);
}

/* UI policy lives in the existing checked cold-code bank. Incomplete old
 * packages retain the generic selector; never call an unmatched segment. */
static int mod_dst_offer(const track_t *t, uint32_t d)
{
    return bt_hw_seg() ? mod_dst_offer_bt(t, d) : d < MD_X1;
}

/* Bounded, clamped navigation. An old unavailable route survives until edited. */
static int32_t mod_dst_turn(const track_t *t, int32_t d, int32_t steps)
{
    int32_t dir = steps > 0 ? 1 : -1, v, n;
    d = clamp(d, 0, MD_N - 1); steps = clamp(steps, -MD_N, MD_N);
    n = steps > 0 ? steps : -steps;
    while (n-- > 0) {
        for (v = d + dir; v > 0 && v < MD_N - 1 && !mod_dst_offer(t, (uint32_t)v); v += dir) ;
        if (v < 0 || v >= MD_N || !mod_dst_offer(t, (uint32_t)v)) break;
        d = v;
    }
    return d;
}

static char mod_dst_scope(const track_t *t, uint32_t d)
{
    uint32_t e = eng_idx(t->eng_req);
    if (d >= MD_CLIP && d < MD_MASTER_END) return 'M';
    if (d && d <= MD_AMP && !(d == MD_CUT && e == ENGI_DRUM)) return 'V';
    return 'T';
}

BTAPP_FN static const char *mod_dst_name_bt(const track_t *t, int32_t v)
{
    uint32_t e = eng_idx(t->eng_req), k;
    v = clamp(v, 0, MD_N - 1);
    if (!mod_dst_ok(t, (uint32_t)v)) return "N/A";
    if (v >= MD_E1 && v < MD_CLIP) return track_desc(t, P_E0 + (uint32_t)v - MD_E1)->label;
    if (v >= MD_X1) return track_desc(t, mod_param((uint32_t)v))->label;
    if (v == MD_CUT) {
        static const uint8_t CUT_ID[NENGINES] = {P_E4, P_FCUT, P_E2, P_FCUT, P_FCUT, P_E0, P_FCUT, P_FCUT,
                                                P_FCUT, P_FCUT, P_FCUT, P_E2, P_E2, P_FCUT, P_FCUT, P_FCUT, P_FCUT, P_E5, P_FCUT, P_FCUT};   /* (HIVE: BRIGHT; FUNC: the filter's) */
        if (e == ENGI_DRUM) return PN_AT(N_MDST, MD_FCUT);
        return track_desc(t, CUT_ID[e])->label;
    }
    if (v == MD_SHP) {
        static const uint8_t SHP_ID[NENGINES] = {P_MORPH, P_MORPH, P_E2, P_MORPH, P_MORPH, P_E4, P_MORPH, P_E6,
                                                P_E2, P_MORPH, P_MORPH, P_E1, P_MORPH, P_E1, P_MORPH, P_MORPH, P_E3, P_E1, P_E3, P_E3};   /* (BYTE:
                                                         * WAVE's 13 POS, eng_wave.c wave_part: SHAPE moves POS; was MIX; HIVE's 17 CROSS) */
        k = e == ENGI_LOFI && t->p[P_E1] >= RW_BYTE ? P_E3 : SHP_ID[e];   /* (FUNC 18, DRUM-F 19: B, as MATH's) */
        return track_desc(t, k)->label;
    }
    return PN_AT(N_MDST, v);
}

static const char *mod_dst_name(const track_t *t, int32_t v)
{
    return bt_hw_seg() ? mod_dst_name_bt(t, v) : PN_AT(N_MDST, clamp(v, 0, MD_N - 1));
}
