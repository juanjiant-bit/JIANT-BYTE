/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Juan Ignacio Antonucci (Juan Jiant) */
/* (v1.6.0, the owner: "ALIEN radio B") the radio's COMPOSER and its main-loop work (eng_alien.c: the part, the keys, the
 * captures, the static). Included by ui_input.c after gen.c: the song knowledge is GEN's (gen_pick: the key's mode, the
 * progression, the plan; gen_role: the drums' maps, the bass against the kick, the pads' voicings, the arp, the lead's
 * motifs; gen_sound, gen_mix, gen_ott), one copy. What it adds: the STYLE table (a GEN genre and what the style changes of
 * it, its keys, an engine and preset a role, its laws, its FX, its form) and the LOOP FORM: four sections of four bars
 * written from one plan (A intro, B groove, C break, D drop: the same seed, other energy, the drop developed, the break
 * on the predominant), rows over them (ARRANGE's: mutes, DRUM-W's groups, FILL / VAR at the phrases' ends). And the
 * radio's own rules on GEN's parts: the drum bars repeating (bar 3 bar 1's, bar 4 bar 2's with its fill), the lead's
 * two-bar unit (a call, its answer) heard again and developed, every note in the key (the styles that want it), the
 * kick on the key's root, a sidechain the references' depth, the parts' note-ons a sixty-fourth of a step apart (the
 * engines' work spread over blocks), BREAKCORE's amen chopped (rb_break). All from (style, seed): a capture is 4 B.
 * The composer runs in the second code segment (C2: rb_make behind bt_hw_seg(), al_main the gate) */

enum { RB_AMB, RB_DUB, RB_DEEP, RB_TECHNO, RB_GABBER, RB_BRK, RB_IDM, RB_HIPHOP };   /* the dial's ring */
enum { RE_GEN, RE_WAVE, RE_MATH, RE_HIVE };              /* a role's engine: GEN's recipe, or this engine's preset */
#define RS(e, p) (uint8_t)((e) << 5 | (p))
enum { RF_CLUB, RF_BEAT, RF_BREAK, RF_AMB };            /* the forms (rb_rows) */
#define RL_KICKLAW 1u                                   /* the kick on the key's root, the CUBE sidechain, the parts' depths */
#define RL_CURVE 4u                                     /* .. and v1.4.7's CURVE: the swept kick, SNAP, METAL (the club
                                                         * styles': ~56 us a block in the lines model, a kit's every block) */
#define RL_GABBER 2u                                    /* .. the kick driven (DRUM-W KICK's DRIVE) */
#define RF_CHROM 8u                                     /* the notes off the key kept (IDM's) */
#define RF_AMEN 16u                                     /* the drums the amen chopped (rb_break) */
#define RF_SUB 32u                                      /* the bass a sub (rb_sub) */
#define RF_DYAD 64u                                     /* the chords two voices (HIP HOP's keys: the CPU's room) */
typedef struct {
    uint8_t gi, bpm_lo, bpm_hi, swing, human;           /* GEN's genre it starts from; the tempo, the feel */
    uint8_t drum, kitp, fills, ghosts;                  /* the map (DM_NONE: none), DRUM-W's factory kit, the fill, ghosts */
    uint8_t ba[3], prog[3], cbars, pads, voic, arp, lead;
    uint8_t amt[GP_N];                                  /* DRUMS BASS CHORDS ARP LEAD (0: the part sleeps) */
    uint8_t snd[RL_N];                                  /* a role's sound (RS(engine, preset)); 0: GEN's recipe */
    uint8_t law, form, spec, fx;                        /* fx: rb_fx's class */
    uint8_t scale[4], key[4];                           /* its modes; its keys (pitch classes: the bass's root under 60 Hz) */
    uint8_t duck[3], blo;                               /* the sidechain (% : the bass, the pads, the rest); the bass's lowest */
    uint8_t kl, km;                                     /* the kick: SWEEP's length, its rate (DRUM-W PMOD: the sub's share) */
    int8_t eq[4];                                       /* the master's EQ (FX > EQ: LOW LO MID HI MID HIGH, dB) */
    uint8_t bl, pl;                                     /* the bass's and the pads' LEVEL (0: GEN's mix) */
} rb_sty_t;
#define A5(d, b, c, a, l) {d, b, c, a, l}
#define R6(b, p, l, a) {0, b, p, l, a, 0}               /* (the roles' sounds: drums, bass, pads, lead, arp, texture) */
enum { FXC_AMB, FXC_DUB, FXC_HEAVY, FXC_CUT, FXC_CLUB };
static const rb_sty_t RB_STY[8] C2_RO = {
    /* AMBIENT 60 .. 72: no drums, a pedal, sus pads struck (no swell from silence), glass, a sparse bell */
    {15, 60, 72, 0, 20, DM_NONE, 2, FL_NONE, 0, {BA_PEDAL, BA_PEDAL, BA_FIFTHS}, {PR_SUS, PR_DREAM, PR_ONE}, 4, CS_HOLD, VM_SUS,
     AP_GLASS, LD_SPARSE, A5(0, 70, 95, 40, 35), R6(RS(RE_WAVE, 4), RS(RE_WAVE, 14), RS(RE_MATH, 3), RS(RE_MATH, 10)), 0, RF_AMB, 0, FXC_AMB,
     {SC_MAJ, SC_DOR, SC_LYD, SC_MAJ}, {4, 5, 7, 9}, {0, 0, 0}, 36, 0, 0, {-2, 2, 6, 4}, 0, 0},
    /* DUB TECHNO: the chord stab (MATH) into the delay and a big room, a sub on the offbeat, hats only */
    {0, 118, 122, 0, 0, DM_TECHNO, 6, FL_NONE, 0, {BA_MT1, BA_OFFBEAT, BA_MT2}, {PR_MSTAB, PR_I_IV, PR_ONE}, 4, CS_DUB, VM_PLANE,
     AP_PULSE, LD_NONE, A5(95, 80, 90, 0, 0), R6(RS(RE_WAVE, 4), RS(RE_MATH, 5), 0, 0), RL_KICKLAW | RL_CURVE, RF_CLUB, 0, FXC_DUB,
     {SC_MIN, SC_DOR, SC_MIN, SC_MIN}, {5, 7, 9, 10}, {30, 22, 12}, 28, 64, 30, {-2, 0, 6, 4}, 0, 120},
    /* DEEP HOUSE: the four, a walking sub, ninths on FM keys, a sparse chime; in its key */
    {4, 120, 124, 35, 20, DM_DEEP, 2, FL_DROP, 1, {BA_DEEPWALK, BA_OFFBEAT, BA_UKG}, {PR_I_IV, PR_I_VI, PR_MSTAB}, 2, CS_STAB, VM_RICH,
     AP_UPDOWN, LD_SPARSE, A5(90, 80, 80, 0, 35), R6(RS(RE_WAVE, 11), RS(RE_MATH, 5), RS(RE_MATH, 3), 0), RL_KICKLAW | RL_CURVE, RF_CLUB, 0, FXC_CLUB,
     {SC_MIN, SC_DOR, SC_DOR, SC_MIN}, {5, 7, 8, 9}, {30, 22, 12}, 28, 80, 40, {-2, 0, 6, 4}, 110, 120},
    /* TECHNO: the four on the floor, the rolling sixteenth bass (MATH) between the kicks, one stab moving, an ostinato
     * (no arp: four parts, the CPU's room) */
    {0, 130, 134, 0, 0, DM_TECHNO, 7, FL_ROLL, 0, {BA_PSY, BA_ROLL16, BA_MT1}, {PR_ONE, PR_PHRY, PR_I_VII}, 4, CS_STAB, VM_SUS,
     AP_PULSE, LD_OSTINATO, A5(100, 85, 40, 0, 25), R6(RS(RE_MATH, 4), RS(RE_MATH, 5), RS(RE_MATH, 6), 0), RL_KICKLAW | RL_CURVE, RF_CLUB, 0, FXC_CLUB,
     {SC_MIN, SC_PHRY, SC_MIN, SC_DOR}, {5, 7, 9, 10}, {30, 22, 12}, 28, 64, 40, {0, 0, 3, 2}, 92, 0},
    /* GABBER 180 .. 195: the distorted deep kick every beat (the bass), a minor riff (MATH), stabs */
    {1, 180, 195, 0, 0, DM_HARD, 4, FL_KICK16, 0, {BA_OFFBEAT, BA_PSY, BA_OFFBEAT}, {PR_AEOL, PR_ANDAL, PR_ONE}, 2, CS_STAB, VM_POWER,
     AP_OCTAVES, LD_OSTINATO, A5(100, 35, 50, 0, 70), R6(RS(RE_WAVE, 11), RS(RE_MATH, 5), RS(RE_MATH, 6), 0), RL_KICKLAW | RL_CURVE | RL_GABBER, RF_CLUB, 0, FXC_HEAVY,
     {SC_MIN, SC_HARM, SC_PHRY, SC_MIN}, {6, 7, 9, 10}, {30, 22, 12}, 28, 127, 100, {0, 0, 4, 2}, 0, 0},
    /* BREAKCORE 172 .. 188: the amen chopped (32nds, ratchets, rolls, cuts, a half-time drop), a deep long kick on the
     * root, a sub reese, a dark pad, a hook stuttered; driven, a short room */
    {12, 172, 188, 0, 0, DM_AMEN, 8, FL_ROLL, 3, {BA_DNB, BA_WOBBLE, BA_JUNGLE}, {PR_AEOL, PR_I_VI, PR_EPIC}, 2, CS_HOLD, VM_PAD,
     AP_UPDOWN, LD_HOOK, A5(100, 90, 60, 0, 55), R6(RS(RE_WAVE, 8), RS(RE_MATH, 5), RS(RE_MATH, 6), 0), RL_KICKLAW,
     RF_BREAK, 0, FXC_HEAVY, {SC_MIN, SC_MIN, SC_HARM, SC_PHRY}, {5, 6, 7, 9}, {45, 26, 14}, 28, 127, 100, {0, 0, 0, 0}, 0, 0},
    /* IDM 160 .. 176: an amen edited (ratchets, ghosts, stutters; the kit's own kick), an 808 sub, ninths, a bell motif
     * (no arp: the CPU's room) */
    {13, 160, 176, 0, 10, DM_AMEN, 8, FL_ROLL, 3, {BA_ACID, BA_ANGULAR, BA_JUNGLE}, {PR_MINOR4, PR_IDM2, PR_DEEPVI}, 2, CS_SPARSE, VM_RICH,
     AP_CYCLE5, LD_MOTIF, A5(95, 70, 55, 0, 50), R6(RS(RE_WAVE, 11), RS(RE_MATH, 5), RS(RE_MATH, 3), 0), RL_KICKLAW, RF_BREAK, 3, FXC_CUT,
     {SC_MIN, SC_DOR, SC_PHRY, SC_MIN}, {4, 7, 9, 10}, {30, 20, 10}, 28, 127, 110, {0, 0, 0, 0}, 127, 0},
    /* HIP HOP 86 .. 94: the break's kit swung (its own kick), a dusty 808 sub, soul chords, a sparse bell */
    {19, 86, 94, 30, 45, DM_BOOMBAP, 9, FL_HAT, 2, {BA_DUST, BA_DEEPWALK, BA_DUST}, {PR_NSOUL, PR_NSOUL2, PR_I_IV}, 2, CS_HOLD, VM_RICH,
     AP_BROKEN, LD_SPARSE, A5(95, 90, 75, 0, 45), R6(RS(RE_WAVE, 11), RS(RE_MATH, 5), RS(RE_MATH, 3), 0), RL_KICKLAW, RF_BEAT, 0, FXC_CLUB,
     {SC_MIN, SC_DOR, SC_MIN, SC_DOR}, {4, 5, 7, 9}, {26, 18, 10}, 28, 110, 80, {-2, 2, 8, 8}, 0, 120},
};
#undef A5
#undef R6
static const char RB_NM[8][11] = {"AMBIENT", "DUB TECHNO", "DEEP HOUSE", "TECHNO", "GABBER", "BREAKCORE", "IDM", "HIP HOP"};
static const char *rb_name(uint32_t s) { return RB_NM[s % 8u]; }
static const uint8_t RB_FLAGS[8] = {0, 0, 0, 0, 0, RF_AMEN | RF_SUB, RF_CHROM, 0};

/* ------------------------------------------------------------------------------------------- the song's state --- */
enum { SK_A, SK_B, SK_C, SK_D };                        /* intro, groove, break, drop */
static uint8_t rb_mot[32][3] __attribute__((section(".bss.minigen")));   /* the groove's lead, bars 1-2 (note, time, vel):
                                                         * the drop's call (and the intro's) */

/* the style's GEN genre: GENRE[gi] with what the style changes */
C2_IN static void rb_genre(const rb_sty_t *S)
{
    uint32_t k;
    gmut = GENRE[S->gi];
    gmut.bpm_lo = S->bpm_lo; gmut.bpm_hi = S->bpm_hi; gmut.swing = S->swing; gmut.human = S->human;
    gmut.drum = S->drum; gmut.fills = S->fills; gmut.ghosts = S->ghosts;
    gmut.drum_pct = S->drum == DM_NONE ? 0 : 100;
    for (k = 0; k < 3u; k++) { gmut.bass[k] = S->ba[k]; gmut.prog[k] = S->prog[k]; }
    for (k = 0; k < 4u; k++) gmut.scale[k] = S->scale[k];
    gmut.bass_lo = S->blo;
    gmut.cbars = S->cbars; gmut.pads = S->pads; gmut.voicing = S->voic;
    gmut.arp[0] = gmut.arp[1] = S->arp; gmut.lead = S->lead;
    for (k = 0; k < GP_N; k++) gmut.amt[k] = S->amt[k];
    gmut.spec = (uint8_t)((gmut.spec & ~(GSP_EDIT(3) | GSP_WOW)) | S->spec);
}
/* a role's sound: GEN's recipe for the genre (the envelope by the role, the filter, the LFO, the drive), then the style's
 * engine and preset where it names one (its own envelope and filter) */
C2_IN static void rb_sound(track_t *t, uint32_t r, uint32_t code)
{
    const ggenre_t *g = gs.g;
    uint32_t e = code >> 5;
    gen_sound(t, r, r == RL_BASS ? g->snd[GP_BASS] : r == RL_PAD ? g->snd[GP_CHORDS] : r == RL_LEAD ? g->snd[GP_LEAD] :
                    r == RL_ARP ? g->snd[GP_ARP] : g->tex);
    if (!code) return;
    set_engine_of(t, e == RE_HIVE ? ENGI_HIVE : e == RE_MATH ? ENGI_LOFI : ENGI_WAVE);
    apply_preset_to(t, code & 31u);
    t->p[P_LEVEL] = (int16_t)(e != RE_WAVE ? 112 : r == RL_BASS ? 96 : 104);   /* (gen_sound's trims, gen_mix reads them) */
    if (r == RL_BASS) {                                 /* (the references' long sub: held, mono, under 60 Hz) */
        t->p[P_VOICE] = V_MONO; t->p[P_TVEL] = 96; t->p[P_SUS] = 100; t->p[P_REL] = 36;
    }
    if (r == RL_PAD && t->p[P_ATK] > 24) t->p[P_ATK] = 24;   /* (the chord struck: its transient on the downbeat) */
}
/* (v1.6.1, the owner: "every station the same drum kit and synth in other patterns: four sounds, no radio, not even
 * one artist's records") each station its own palette, an artist: its kit of four the style's, each role's sound of
 * four (WAVE MATH HIVE; the first the style's own), then its own design (rb_design): the envelope, the filter, the
 * drive, the place, the sends. The pools kept to sounds of the style's cost (no unison stacks) and without the struck
 * high partials (MATH BELL, FM BELL, CHIME, CAMPANA: the chirps) */
#define W_(p) RS(RE_WAVE, p)
#define M_(p) RS(RE_MATH, p)
#define H_(p) RS(RE_HIVE, p)
static const uint8_t RB_KITS[8][4] C2_RO = {{2, 2, 2, 2}, {6, 7, 3, 1}, {2, 1, 3, 10}, {7, 1, 4, 0}, {4, 7, 1, 2}, {8, 9, 5, 3},
                                         {8, 11, 3, 4}, {9, 3, 5, 2}};
static const uint8_t RB_POOL[8][4][4] C2_RO = {       /* [style][bass pad lead arp][4]: the role's own engine's presets
                                                         * (one engine's code a role: the lines model's worst block),
                                                         * each measured without chirps */
    {{W_(4), W_(19), W_(11), W_(8)}, {W_(14), W_(2), W_(16), W_(5)}, {M_(3), M_(10), M_(8), M_(6)}, {M_(10), M_(3), M_(8), M_(2)}},
    {{W_(4), W_(11), W_(8), W_(19)}, {M_(5), M_(3), M_(2), M_(8)}, {0, 0, 0, 0}, {0, 0, 0, 0}},
    {{W_(11), W_(8), W_(9), W_(19)}, {M_(5), M_(3), M_(2), M_(8)}, {M_(3), M_(10), M_(8), M_(6)}, {0, 0, 0, 0}},
    {{M_(4), M_(2), M_(4), M_(8)}, {M_(5), M_(3), M_(2), M_(8)}, {M_(6), M_(8), M_(10), M_(3)}, {0, 0, 0, 0}},
    {{W_(11), W_(10), W_(8), W_(12)}, {M_(5), M_(2), M_(3), M_(8)}, {M_(6), M_(8), M_(10), M_(3)}, {0, 0, 0, 0}},
    {{W_(8), W_(12), W_(10), W_(11)}, {M_(5), M_(3), M_(2), M_(8)}, {M_(6), M_(8), M_(3), M_(10)}, {0, 0, 0, 0}},
    {{W_(11), W_(8), W_(19), W_(9)}, {M_(5), M_(3), M_(2), M_(8)}, {M_(3), M_(10), M_(8), M_(6)}, {0, 0, 0, 0}},
    {{W_(11), W_(8), W_(19), W_(9)}, {M_(5), M_(3), M_(2), M_(8)}, {M_(3), M_(10), M_(8), M_(6)}, {0, 0, 0, 0}}};
#undef W_
#undef M_
#undef H_
/* the station's design on a role's sound: x its own draw (the same station, the same sound) */
C2_IN static void rb_design(track_t *t, uint32_t r, uint32_t x)
{
    int32_t d = (int32_t)(x & 31u) - 16, e = (int32_t)(x >> 5 & 31u) - 16;
    t->p[P_DEC] = (int16_t)clamp(t->p[P_DEC] - (d & 15), 4, 127);   /* (shorter, never longer: the voices' overlap, the CPU) */
    t->p[P_REL] = (int16_t)clamp(t->p[P_REL] - (e & 7), 2, 127);
    t->p[P_FCUT] = (int16_t)clamp(t->p[P_FCUT] + (int32_t)(x >> 10 & 15u) - 10, 30, 127);
    t->p[P_FRES] = (int16_t)clamp(t->p[P_FRES] + (int32_t)(x >> 14 & 7u), 0, 90);
    if (r == RL_BASS) return;                           /* (the sub kept: mono, centred, dry) */
    if (r == RL_PAD && t->p[P_ATK] > 24) t->p[P_ATK] = 24;
    if (x >> 18 & 1u) t->p[P_DIST] = (int16_t)clamp(t->p[P_DIST] + (int32_t)(x >> 19 & 31u), 0, 60);
    t->p[P_PAN] = (int16_t)clamp(t->p[P_PAN] + (int32_t)(x >> 24 & 63u) - 32, -64, 64);
    t->p[P_REV] = (int16_t)clamp(t->p[P_REV] + e, 0, 110);
    t->p[P_DLY] = (int16_t)clamp(t->p[P_DLY] + d, 0, 100);
}
/* the kit: DRUM-W's factory kit (its lanes, layers, sends, snare), the kick in front */
C2_IN static void rb_kit(track_t *t, uint32_t kp)
{
    set_engine_of(t, ENGI_DRUM); apply_preset_to(t, kp); dx_kit_load(kp);
    t->p[P_LN0] = 127; t->p[P_LN1] = 108; t->p[P_LN2] = 110; t->p[P_LN3] = 98; t->p[P_LN4] = 104; t->p[P_LN6] = t->p[P_LN7] = 100;
}
/* (alien_write.c aw_ports, v1.4.7) the references' laws on the kit: SWEEP's one sine down to the key's root (PITCH: 3/4
 * of a semitone a step over C1), SNAP, METAL, the CUBE sidechain (R a third of a beat); gabber's DRIVE; the parts' depth
 * under the kick (the references' -2 .. -6 dB in the mids) */
C2_IN static void rb_laws(const rb_sty_t *S, uint32_t bpm, uint32_t root)
{
    uint8_t c[4] = {S->kl, 100, 110, 0}, kk[2] = {0, 0};
    if (!(S->law & RL_CURVE)) c[0] = c[1] = c[2] = 0;   /* (the amen styles: the kit's own kick, the CPU's room) */
    uint32_t k, p = (root % 12u < 4u ? root % 12u + 12u : root % 12u) * 4u / 3u;   /* (E1 .. D#2: the sub's) */
    if (!(S->law & RL_KICKLAW)) return;
    memset(duck_dp, 0, sizeof duck_dp);
    song.g[G_DUCK] = 0;
    c[3] = (uint8_t)clamp(5011 / (int32_t)bpm, 22, 62);
    kk[1] = (uint8_t)(S->law & RL_GABBER ? 80u : 0u);
    dx_kit[DV_KICK].a[DXP_PITCH] = dx_kit[DV_KICK].b[DXP_PITCH] = (uint8_t)p;
    dx_kit[DV_KICK].a[DXP_PMOD] = dx_kit[DV_KICK].b[DXP_PMOD] = S->km;
    song.g[G_DREL] = 30;
    dw_crv_set(c); dw_kck_set(kk);
    for (k = 0; k < NTRK; k++) {
        uint32_t r = gs.role[k];
        if (r >= RL_N || r == RL_DRUM) continue;
        duck_dp[k] = (uint8_t)(1u + S->duck[r == RL_BASS ? 0 : r == RL_PAD ? 1 : 2]);
    }
}
/* the song's FX (v1.4.7's al_fx by class): the reverb's model and size, damping, pre-delay, width; the delay's time,
 * feedback, mix, type, ping-pong, drive; the master's CLIP; FX GATE (the chopped styles' reverb and delay cut on the
 * beat); a little of it the seed's */
C2_IN static void rb_fx(const rb_sty_t *S, uint32_t h)
{
    static const uint8_t FX[5][14] C2_RO = {             /* type size damp pre width; time x2 fb mix type ping drive; clip gate */
        {4, 104, 40, 30, 70, 0, 6, 70, 80, 0, 1, 0, 0, 0},
        {0, 96, 70, 10, 60, 4, 1, 88, 100, 0, 1, 30, 10, 0},   /* (DUB: a ROOM, not the SPRING: its block the
                                                         * lines model's 2 % over 60) */
        {0, 36, 70, 0, 30, 2, 5, 30, 60, 1, 0, 70, 60, 0},
        {3, 76, 55, 0, 70, 2, 5, 52, 90, 1, 1, 10, 20, 24},
        {0, 64, 60, 8, 50, 1, 4, 40, 85, 0, 0, 0, 0, 0}};
    const uint8_t *X = FX[S->fx % 5u];
    int32_t vr = (int32_t)(h & 15u) - 8;
    song.g[G_RTYPE] = (int16_t)(S->fx == FXC_AMB && (h & 16u) ? 2 : X[0]);
    song.g[G_RSIZE] = (int16_t)clamp((int32_t)X[1] + vr, 0, 127);
    song.g[G_RDAMP] = (int16_t)clamp((int32_t)X[2] - vr, 0, 127);
    song.g[G_RPRE] = (int16_t)X[3]; song.g[G_RWIDE] = (int16_t)X[4];
    song.g[G_DTIME] = (int16_t)X[5 + (h >> 6 & 1u)];
    song.g[G_DFDBK] = (int16_t)clamp((int32_t)X[7] + vr, 0, 110);
    song.g[G_DMIX] = (int16_t)X[8]; song.g[G_DTYPE] = (int16_t)X[9]; song.g[G_DPING] = (int16_t)X[10];
    song.g[G_DDRV] = (int16_t)X[11]; song.g[G_CLIP] = (int16_t)X[12];
    fx_gt[0] = (int16_t)X[13]; fx_gt[1] = (int16_t)(X[13] / 2u);
    song.g[G_WIDTH] = (int16_t)(S->fx <= FXC_DUB ? 110 : 40 + (h >> 8 & 31u));
}
/* ------------------------------------------------------------------------------------------ the radio's rules --- */
/* the drums' bars repeating: bar 3 bar 1's, bar 4 bar 2's (the phrase's end, eight bars: the rows' FILL) */
C2_IN static void rb_drep(track_t *t)
{
    memcpy(&t->step[32], &t->step[0], 32u * sizeof t->step[0]);
}
/* (BREAKCORE) the amen (two bars of sixteenths: the kick, the snare and its ghosts, the ride) chopped: each bar eight
 * slices of an eighth re-sequenced (the seed's choice of the cuts), bar 3 bar 1's, bar 4 bar 2's; the drop with 32nd
 * ratchets on the snare and the ride, a stutter (the beat repeated) at bar 2's end, a snare roll into the phrase's end;
 * the break half time (the kick on one, the snare on three), its end a reverse swell of ghosts and a cut; the intro the
 * plain break */
static const char RB_AMEN[3][33] C2_RO = {
    "X.X.......XX....X.X.......X.....",                 /* the kick */
    "....X..5.5..X..5....X..5.5..X..6",                 /* the snare (its ghosts) */
    "7.6.7.6.7.6.7.6.7.6.7.6.7.6.X.6."};               /* the ride */
static const uint8_t RB_CHOP[8][8] C2_RO = {
    {0, 1, 2, 3, 4, 5, 6, 7}, {8, 9, 10, 11, 12, 13, 14, 15}, {0, 1, 2, 3, 0, 1, 6, 7}, {0, 1, 4, 5, 2, 3, 6, 7},
    {0, 1, 2, 11, 4, 5, 14, 15}, {8, 9, 2, 3, 12, 13, 6, 7}, {0, 3, 2, 1, 4, 7, 6, 5}, {0, 1, 6, 3, 4, 5, 6, 7}};
C2_IN static uint32_t rb_lv(char c) { return c == 'X' ? 124u : c >= '1' && c <= '9' ? 40u + (uint32_t)(c - '0') * 8u : 0u; }
C2_IN static void rb_slice(track_t *t, uint32_t at, uint32_t src)   /* source eighth src at step at */
{
    uint32_t j, l;
    static const uint8_t LN[3] C2_RO = {DV_KICK, DV_SNARE, DV_HATC};
    for (j = 0; j < 2u; j++)
        for (l = 0; l < 3u; l++) {
            uint32_t v = rb_lv(RB_AMEN[l][(src * 2u + j) % 32u]);
            if (v) gdrum_hit(t, at + j, LN[l], (int32_t)v, v >= 120u);
        }
}
C2_IN static void rb_break(track_t *t, uint32_t sk, uint32_t h)
{
    uint32_t b, i, p1 = sk == SK_A ? 0u : h % 8u, p2 = sk == SK_A ? 1u : (h >> 3) % 8u;
    gclear_all(t);
    if (sk == SK_C) {                                   /* half time: the kick on one, the snare on three, the ride on 8ths */
        for (b = 0; b < 4u; b++) {
            uint32_t o = b * 16u;
            gdrum_hit(t, o, DV_KICK, 124, 1); gdrum_hit(t, o + 8u, DV_SNARE, 120, 1);
            if (b & 1u) gdrum_hit(t, o + 11u, DV_KICK, 96, 0);
            for (i = 0; i < 16u; i += 4u) gdrum_hit(t, o + i, DV_HATC, i ? 60 : 80, 0);
        }
        for (i = 0; i < 4u; i++) {                      /* the end: a reverse swell (ghosts rising), cut short */
            gdrum_hit(t, 59u + i, DV_SNARE, 40 + (int32_t)i * 22, 0);
            step_set_lmode(&t->step[59u + i], DV_SNARE, i == 3u ? LM_SHORT : LM_X2);
        }
        return;
    }
    if (p2 == p1) p2 = (p2 + 1u) % 8u;
    for (b = 0; b < 2u; b++)
        for (i = 0; i < 8u; i++) rb_slice(t, b * 16u + i * 2u, RB_CHOP[b ? p2 : p1][i]);
    if (sk == SK_D) {                                   /* the drop: 32nds on the snare's and the ride's places, a stutter */
        for (i = 0; i < 32u; i++) {
            step_t *s = &t->step[i];
            uint32_t q = (h >> (i % 16u)) & 3u;
            if ((s->hit >> DV_SNARE & 1u) && !(s->acc >> DV_SNARE & 1u) && q == 0u) step_set_lmode(s, DV_SNARE, LM_X2);
            else if ((s->hit >> DV_HATC & 1u) && q == 1u && (i & 3u) == 2u) step_set_lmode(s, DV_HATC, LM_X4);
        }
        for (i = 26u; i < 32u; i++) { t->step[i] = t->step[24u + (i & 1u)]; }   /* (bar 2's last beat and a half: the
                                                         * beat repeated, a sampler's stutter) */
    }
    rb_drep(t);
    for (i = 60u; i < 64u && sk == SK_D; i++) {         /* the drop's end: a snare roll, 32nds rising */
        gdrum_hit(t, i, DV_SNARE, 70 + (int32_t)(i - 60u) * 16, i == 63u);
        step_set_lmode(&t->step[i], DV_SNARE, LM_X2);
    }
}
/* the lead's two-bar unit (a call, its answer: GEN's motif) heard twice in the groove and the intro; the drop the same
 * call and answer, then its own two bars (developed: gs.sec's); the groove's kept for them (rb_mot) */
C2_IN static void rb_lead(track_t *t, uint32_t sk)
{
    uint32_t i;
    if (sk == SK_B)
        for (i = 0; i < 32u; i++) { rb_mot[i][0] = t->step[i].note[0]; rb_mot[i][1] = (uint8_t)(t->step[i].time | (t->step[i].n ? 4u : 0u)); rb_mot[i][2] = t->step[i].vel; }
    else if (sk != SK_C && (rb_mot[0][1] | rb_mot[4][1] | rb_mot[8][1]) != 0u)
        for (i = 0; i < 32u; i++) {
            step_t *s = &t->step[i];
            gclear(s);
            s->time = (uint8_t)(rb_mot[i][1] & 3u);
            if (rb_mot[i][1] & 4u) { s->n = 1; s->note[0] = rb_mot[i][0]; s->vel = rb_mot[i][2]; }
        }
    if (sk != SK_D) memcpy(&t->step[32], &t->step[0], 32u * sizeof t->step[0]);
    else if (t->step[32].time == ST_TIE && t->step[31].time == ST_REST) t->step[32].time = ST_REST;
}
/* every note in the key (a chord tone, a passing one off it: down a semitone, else up) */
C2_IN static void rb_snap(track_t *t, uint32_t len)
{
    uint32_t i, j, m = scale_mask(t) & 0xFFFu, r = (uint32_t)clamp(t->p[P_ROOT], 0, 11);
    for (i = 0; i < len; i++)
        for (j = 0; j < t->step[i].n && j < 4u && t->step[i].time == ST_NOTE; j++) {
            uint32_t n = t->step[i].note[j], pc = (n + 12u - r) % 12u;
            if (m >> pc & 1u) continue;
            t->step[i].note[j] = (uint8_t)(m >> ((pc + 11u) % 12u) & 1u ? n - 1u : n + 1u);
        }
}
/* (BREAKCORE) the bass a sub: every note over hi an octave down (the references' 70 % of the mix under 60 Hz) */
C2_IN static void rb_sub(track_t *t, uint32_t len, uint32_t hi)
{
    uint32_t i;
    for (i = 0; i < len; i++)
        if (t->step[i].time == ST_NOTE && t->step[i].n) while (t->step[i].note[0] > hi) t->step[i].note[0] = (uint8_t)(t->step[i].note[0] - 12u);
}
/* the note-ons of the parts a 64th of a step apart (the engines' note-on work in other blocks than the drums'): the
 * bass 2, the pads 5, the lead 3, the arp 4 */
C2_IN static void rb_spread(track_t *t, uint32_t r, uint32_t len)
{
    static const uint8_t OFF[RL_N] C2_RO = {0, 2, 5, 3, 4, 4};
    uint32_t i;
    for (i = 0; i < len && OFF[r]; i++)
        if (t->step[i].time == ST_NOTE) {               /* (late by OFF at least: a humanised push never back on the step) */
            int32_t m = ST_MICRO(&t->step[i]) + OFF[r];
            ST_MICRO_SET(&t->step[i], clamp(m < OFF[r] ? OFF[r] : m, MICRO_MIN, MICRO_MAX));
        }
}
/* ------------------------------------------------------------------------------------------------ the sections --- */
/* section kind sk's parts: the plan (the break on the predominant: the progression from its second chord; a one-chord
 * loop's break on its fourth / sixth degree), the energy, each part's development (gs.sec); the drums first (the bass
 * reads their kick), then the radio's rules */
C2_IN static void rb_section(const rb_sty_t *S, uint32_t sk, uint32_t e0, uint32_t len, uint32_t fl, uint32_t h)
{
    static const int8_t EN[4] C2_RO = {-20, 0, -30, 20};
    uint32_t r, k, rot = 0;
    uint8_t pdeg0 = gs.pdeg[0], pq0 = gs.pq[0], pn0 = gs.pn;
    gs.energy = (uint32_t)clamp((int32_t)e0 + EN[sk], 10, 100);
    for (k = 0; k < GP_N; k++) {
        int32_t a = S->amt[k];
        if (a) a = clamp(a + ((int32_t)gs.energy - 50) / 2, 10, 100);
        if (sk == SK_C && k == GP_DRUMS && a) a = a * 6 / 10;
        gs.amt[k] = (uint32_t)a;
    }
    gs.sec = (uint8_t)(sk == SK_D ? 1u : sk == SK_C ? 2u : 0u);
    gs.song = 1; gs.drum_fill = 0; gs.reg = (int8_t)(sk == SK_D ? 5 : 0);
    if (sk == SK_C) {
        if (gs.pn > 1u) rot = 1;
        else {
            gs.pn = 2; gs.pdeg[1] = (uint8_t)(gminor() ? 5u : 3u); gs.pq[1] = gs.pq[0]; gs.pdeg[0] = (uint8_t)(gminor() ? 3u : 5u);
            { gch_t c = {0, 0, gs.pdeg[0], 0, 0}; if (!gtriad_ok(&c)) gs.pdeg[0] = 0; }
            { gch_t c = {0, 0, gs.pdeg[1], 0, 0}; if (!gtriad_ok(&c)) gs.pdeg[1] = 0; }
        }
    }
    gs.len = len;
    gplan(rot);
    gs.nvo = gs.navo = 0;                               /* (each section voiced from its own first chord) */
    for (r = 0; r < RL_N; r++) {
        uint32_t tk = gs.trk_of[r];
        track_t *t;
        if (!gs.act[r] || tk >= NTRK) continue;
        t = &trk[tk];
        load_begin(t, LOAD_PAT);
        gclear_all(t);
        t->p[P_SLEN] = (int16_t)len;
        if (r == RL_DRUM && (fl & RF_AMEN)) { rb_break(t, sk, h); gkick_of(t, len); }
        else {
            gen_role(t, tk, len);
            if (r == RL_DRUM) {
                if (!(t->step[0].time == ST_NOTE && (t->step[0].hit & 1u)) && sk != SK_C) gdrum_hit(t, 0, 0, 118, 1);   /* (the
                                                         * downbeat: the kick with it, its transient) */
                if (len == 64u) rb_drep(t);
                gkick_of(t, len);
            }
        }
        if (r == RL_LEAD && len == 64u) rb_lead(t, sk);
        if (r == RL_BASS && (fl & RF_SUB)) rb_sub(t, len, (uint32_t)S->blo + 7u);
        if (r != RL_DRUM) {
            if (!(fl & RF_CHROM)) rb_snap(t, len);
            dlevel(t, len);
            rb_spread(t, r, len);
        }
        load_end(t);
    }
    if (sk == SK_C) { gs.pdeg[0] = pdeg0; gs.pq[0] = pq0; gs.pn = pn0; }
}
/* the rows: a form of 4-bar loops (2 in the beat forms' intros), a fill (FILL) at the end of each phrase that changes
 * section, the groove's return varied (VAR 1 / 2); mutes the arrangement's (by role: bass drums chords lead arp); gm
 * DRUM-W's groups out */
typedef struct { uint8_t sec, bars, mute, gm, fill, var; } rb_row_t;
#define M_(b, d, c, l, a) (uint8_t)((b) | (d) << 1 | (c) << 2 | (l) << 3 | (a) << 4)
static const rb_row_t RB_CLUB[] C2_RO = {
    {SK_A, 4, M_(0, 0, 1, 1, 1), DXG_SNARE | DXG_PERC, 0, 0},   /* the kick, the hats, the bass */
    {SK_A, 4, M_(0, 0, 0, 1, 1), 0, 1, 0},                       /* + the chords, the snare: a fill */
    {SK_B, 4, M_(0, 0, 0, 1, 0), 0, 0, 0},
    {SK_B, 4, M_(0, 0, 0, 0, 0), 0, 1, 0},
    {SK_C, 4, M_(1, 0, 0, 0, 1), DXG_KICK, 0, 0},                /* the break: no kick, no bass */
    {SK_C, 4, M_(1, 0, 0, 0, 0), DXG_KICK, 1, 0},
    {SK_D, 4, M_(0, 0, 0, 0, 0), 0, 0, 0},
    {SK_D, 4, M_(0, 0, 0, 0, 0), 0, 1, 0},
    {SK_B, 4, M_(0, 0, 0, 1, 0), 0, 0, 1},
    {SK_D, 4, M_(0, 0, 0, 0, 0), 0, 1, 0},
    {SK_A, 4, M_(0, 0, 1, 1, 1), DXG_SNARE, 0, 0},
};
static const rb_row_t RB_BEAT[] C2_RO = {
    {SK_A, 2, M_(1, 0, 0, 1, 1), DXG_KICK | DXG_SNARE, 0, 0},   /* the keys and the hats */
    {SK_B, 4, M_(0, 0, 0, 1, 1), 0, 0, 0},                       /* the verse */
    {SK_B, 4, M_(0, 0, 0, 0, 1), 0, 1, 0},
    {SK_D, 4, M_(0, 0, 0, 0, 0), 0, 0, 0},                       /* the hook */
    {SK_D, 4, M_(0, 0, 0, 0, 0), 0, 1, 0},
    {SK_C, 2, M_(1, 0, 0, 0, 1), DXG_KICK | DXG_SNARE, 0, 0},   /* the break */
    {SK_B, 4, M_(0, 0, 0, 0, 1), 0, 0, 1},
    {SK_D, 4, M_(0, 0, 0, 0, 0), 0, 1, 0},
    {SK_A, 4, M_(1, 0, 0, 1, 1), DXG_KICK, 0, 0},
};
static const rb_row_t RB_BRKR[] C2_RO = {
    {SK_A, 2, M_(0, 0, 0, 1, 1), DXG_PERC, 0, 0},
    {SK_B, 4, M_(0, 0, 0, 1, 0), 0, 0, 0},
    {SK_B, 4, M_(0, 0, 0, 0, 0), 0, 1, 0},
    {SK_C, 4, M_(0, 0, 0, 0, 1), 0, 0, 0},                       /* the break: half time, the sub, the pad */
    {SK_D, 4, M_(0, 0, 0, 0, 0), 0, 0, 0},
    {SK_D, 4, M_(0, 0, 0, 0, 0), 0, 1, 0},
    {SK_B, 4, M_(0, 0, 0, 0, 1), 0, 0, 1},
    {SK_D, 4, M_(0, 0, 0, 0, 0), 0, 1, 0},
    {SK_C, 4, M_(0, 0, 0, 0, 1), DXG_KICK, 0, 0},
    {SK_D, 4, M_(0, 0, 0, 0, 0), 0, 1, 2},
};
static const rb_row_t RB_AMBR[] C2_RO = {
    {SK_A, 4, M_(0, 1, 0, 1, 1), 0, 0, 0},                       /* the pad and the pedal, struck */
    {SK_B, 4, M_(0, 1, 0, 0, 1), 0, 0, 0},                       /* + the bell's motif */
    {SK_C, 4, M_(1, 1, 0, 1, 0), 0, 0, 0},                       /* the glass alone over the pad */
    {SK_D, 4, M_(0, 1, 0, 0, 0), 0, 0, 0},                       /* everything */
    {SK_B, 4, M_(0, 1, 0, 0, 1), 0, 0, 0},
    {SK_D, 4, M_(0, 1, 0, 0, 0), 0, 0, 0},
    {SK_A, 4, M_(0, 1, 0, 1, 1), 0, 0, 0},
};
#undef M_
C2_IN static uint32_t rb_rows(const rb_sty_t *S)
{
    const rb_row_t *R = S->form == RF_CLUB ? RB_CLUB : S->form == RF_BEAT ? RB_BEAT : S->form == RF_BREAK ? RB_BRKR : RB_AMBR;
    uint32_t n = S->form == RF_CLUB ? NELEM(RB_CLUB) : S->form == RF_BEAT ? NELEM(RB_BEAT) : S->form == RF_BREAK ? NELEM(RB_BRKR) : NELEM(RB_AMBR);
    uint32_t r, k, dt = gs.trk_of[RL_DRUM];
    chain_defaults(&chain_config);
    dice_secs = 15;                                     /* (the sections the radio's) */
    for (r = 0; r < n && r < CHAIN_ROWS; r++) {
        scene_t *sc = &song_idx.scene[song_cur][r];
        uint32_t mt = 0, var = 0;
        for (k = 0; k < NTRK; k++) {
            uint32_t ro = gs.role[k];
            if (ro >= RL_N) continue;
            if (R[r].mute >> (ro == RL_BASS ? 0 : ro == RL_DRUM ? 1 : ro == RL_PAD ? 2 : ro == RL_LEAD ? 3 : 4) & 1u) mt |= 1u << k;
        }
        if (gs.act[RL_DRUM] && dt < NTRK) {
            if (R[r].fill) var |= (uint32_t)RV_FILL << (4u * dt);
            else if (R[r].var) var |= (uint32_t)(RV_MUT1 + R[r].var - 1u) << (4u * dt);
        }
        chain_config.row[r].slot = R[r].sec;
        chain_config.row[r].bars = R[r].bars;
        sc->on = (uint8_t)(1u | ((mt >> 3) & 6u));
        sc->mute = (uint8_t)((mt & 15u) | (uint32_t)(dt < NTRK ? R[r].gm : 0u) << 4);
        memcpy(sc->mac, macro_v, sizeof sc->mac);
        song_idx.tsrc[song_cur][r] = 0;
        song_idx.tvar[song_cur][r] = var;
    }
    chain_config.count = (uint8_t)r;
    SONG_END(&chain_config) = SONG_FOREVER;
    return r;
}
/* ------------------------------------------------------------------------------------------------- the song ---- */
/* a clean slate (a station sounds the same whatever played before it): INIT SYSTEM's (project.c system_init: the mix,
 * the effects, the master, LIFE, the macros, the kit; the setup kept), the ALIEN parts kept as they were */
C2_IN static void rb_clean(void)
{
    int16_t keep[NTRK][P_COUNT], bpm = song.g[G_BPM];
    al_cap_t cap[NTRK][AL_NCAP];
    uint32_t k, al = 0;
    for (k = 0; k < NTRK; k++)
        if (trk[k].eng_req == ENGI_RADIO) { al |= 1u << k; memcpy(keep[k], trk[k].p, sizeof keep[k]); memcpy(cap[k], al_cap(k, 0), sizeof cap[k]); }
    system_init();
    for (k = 0; k < NTRK; k++)
        if (al >> k & 1u) {
            load_begin(&trk[k], LOAD_SOUND);
            set_engine_of(&trk[k], ENGI_RADIO);
            memcpy(trk[k].p, keep[k], sizeof keep[k]);
            load_end(&trk[k]);
            memcpy(al_cap(k, 0), cap[k], sizeof cap[k]);
        }
    if (ui_prefs & PREF_BPM_LOCK) song.g[G_BPM] = bpm;   /* (MENU > BPM LOCK: the tempo kept) */
}
/* station (s, seed) written: the live tracks but the ALIEN parts (T1.. in role order: the bass, the drums, the chords, the
 * lead, the arp; a style's parts only, the rest silent), their sounds, the mix, the FX, the laws, the four sections, the
 * rows; the music section A's. The rows' count */
C2_FN static uint32_t rb_make(uint32_t s, uint32_t seed)
{
    static const uint8_t RO[5] C2_RO = {RL_BASS, RL_DRUM, RL_PAD, RL_LEAD, RL_ARP};
    const rb_sty_t *S = &RB_STY[s % 8u];
    uint32_t k, j = 0, e0, live = trk_live < NTRK ? trk_live : NTRK, h, fl = RB_FLAGS[s % 8u], n;
    rb_clean();
    dice_secs = 0;                                      /* (the rows' byte: each section stored as the first time) */
    memset(&gs, 0, sizeof gs);
    memset(rb_mot, 0, sizeof rb_mot);
    h = (seed + 1u) * 2654435761u ^ s * 40503u;
    h ^= h >> 15;
    gp.seed = (uint16_t)((s * 1237u + seed * 7919u) % 10000u); gp.energy = 60; gp.complex = 55; gp.human = 30; gp.swing = GA_AUTO;
    for (k = 0; k < GP_N; k++) gp.amt[k] = GA_AUTO;
    gs.gi = S->gi;
    rb_genre(S);
    gs.g = &gmut; gs.hx = gmut.hx;
    song.g[G_HPROG] = 0;
    gseed(GS_PICK);
    gs.mutant = 1;                                      /* (no GSUB throw over the style's own fields) */
    gen_pick();                                         /* the mode, the progression, the plan, the bass's archetype */
    gs.mutant = 0; gs.complex = gp.complex;
    gs.root = (int16_t)S->key[(h >> 9) % 4u];                  /* (the style's keys: its sub under 60 Hz) */
    e0 = (uint32_t)grr(50, 70);
    if (!(ui_prefs & PREF_BPM_LOCK)) song.g[G_BPM] = (int16_t)grr(S->bpm_lo, S->bpm_hi);
    song.g[G_SWING] = (int16_t)S->swing;
    if (gs.cst > 32u) gs.cst = 32u;                     /* (a chord a bar or two over the 4-bar loop) */
    if (gs.cst * gs.pn > 64u) gs.cst = 64u / gs.pn;
    if (gs.pn == 1u && S->cbars >= 4u) gs.cst = 64u;
    for (k = 0; k < NTRK; k++) gs.role[k] = RL_N;
    for (k = 0; k < RL_N; k++) gs.trk_of[k] = NTRK;
    for (k = 0; k < live; k++) {                        /* the roles on the live tracks but the ALIEN parts */
        uint32_t r = RL_N;
        if (trk[k].eng_req == ENGI_RADIO) continue;
        while (j < 5u && r == RL_N) {
            uint32_t c = RO[j++];
            if (c == RL_DRUM ? S->drum != DM_NONE : S->amt[c == RL_BASS ? GP_BASS : c == RL_PAD ? GP_CHORDS : c == RL_LEAD ? GP_LEAD : GP_ARP]) r = c;
        }
        gs.role[k] = (uint8_t)r;
        if (r < RL_N) { gs.act[r] = 1; gs.trk_of[r] = (uint8_t)k; }
    }
    gseed(GS_SOUND);                                    /* the sounds (each track from a clean part), the kit */
    for (k = 0; k < live; k++) {
        track_t *t = &trk[k];
        if (t->eng_req == ENGI_RADIO) continue;
        load_begin(t, LOAD_SOUND | LOAD_PAT);
        motion_clear(t); track_defaults(t); gclear_all(t); lyr_set(k, ""); ott_put(k, 0);
        duck_dp[k] = 0; cru_v[k] = 0; clay[k][CL_ON] = 0; memset(fg_set[k], 0, sizeof fg_set[k]);
        t->p[P_MUTE] = (int16_t)(gs.role[k] >= RL_N);
        if (gs.role[k] == RL_DRUM) rb_kit(t, RB_KITS[s % 8u][(h >> 20) % 4u]);
        else if (gs.role[k] < RL_N) {                   /* (v1.6.1) the station's palette: its sound of the role's four */
            uint32_t r = gs.role[k], ri = r == RL_BASS ? 0u : r == RL_PAD ? 1u : r == RL_LEAD ? 2u : r == RL_ARP ? 3u : 4u;
            uint32_t x = (h ^ (r + 1u) * 0x9E3779B9u) * 2246822519u, c = ri < 4u ? RB_POOL[s % 8u][ri][(x >> 27) % 4u] : 0u;
            rb_sound(t, r, c ? c : S->snd[r]);
            if (ri < 4u) rb_design(t, r, x ^ x >> 13);
        }
        t->p[P_ROOT] = gs.root; t->p[P_SCALE] = gs.scale;
        load_end(t);
    }
    gseed(GS_MIX);                                      /* the mix (GEN's for the genre), its OTT, the FX, the laws */
    for (k = 0; k < NTRK; k++) {
        track_t *t = &trk[k];
        uint32_t r = gs.role[k];
        int16_t ft = t->p[P_FTYPE], fc = t->p[P_FCUT], fr = t->p[P_FRES];
        if (r >= RL_N) continue;
        gen_mix(t, r);
        if (S->snd[r] && (r == RL_BASS || r == RL_LEAD)) { t->p[P_FTYPE] = ft; t->p[P_FCUT] = fc; t->p[P_FRES] = fr; }
        t->p[P_ROOT] = gs.root; t->p[P_SCALE] = gs.scale; t->p[P_CHRD] = 0;
        if (r == RL_PAD) { t->p[P_LEVEL] = (int16_t)clamp(t->p[P_LEVEL] + (fl & RF_AMEN ? 4 : -6), 1, 127); t->p[P_CHOR] = (int16_t)clamp(t->p[P_CHOR] + 30, 0, 90); }
        if (r == RL_ARP) t->p[P_CHOR] = (int16_t)clamp(t->p[P_CHOR] + 20, 0, 80);
        if (r == RL_BASS) t->p[P_LEVEL] = (int16_t)clamp(t->p[P_LEVEL] + 12, 1, 127);   /* (the references' sub) */
        if (r == RL_BASS && S->fx == FXC_HEAVY && !(fl & RF_SUB)) t->p[P_DIST] = (int16_t)(30 + (h >> 12 & 31u));   /* (driven) */
        if (r == RL_BASS && S->bl) t->p[P_LEVEL] = (int16_t)S->bl;
        if (r == RL_PAD && S->pl) t->p[P_LEVEL] = (int16_t)S->pl;
        if (r == RL_PAD) voice_limit[k] = (int16_t)(fl & RF_DYAD ? 2 : 3);              /* (three voices a chord: its root, third and colour; a fourth's
                                                         * note-on and render the dearest block's, the lines model) */
        if (r == RL_BASS && (fl & RF_SUB)) { t->p[P_DIST] = 0; t->p[P_LEVEL] = (int16_t)clamp(t->p[P_LEVEL] + 6, 1, 127); }   /* (the
                                                         * sub clean: its drive's harmonics were the mix's 60 .. 150 Hz) */
    }
    /* (no OTT: GEN's on the electronic genres cost every block a core ~3 % in the lines model; the radio's punch its
     * laws' and its master's CLIP) */
    rb_fx(S, h);
    for (k = 0; k < 4u; k++) eq_v[k] = S->eq[k];        /* (the master's EQ: the references' balance) */
    rb_laws(S, (uint32_t)clamp(song.g[G_BPM], 40, 300), (uint32_t)gs.root);
#if FELUCCA_VIS
    vis_gen_set(gp.seed, gs.gi, e0);                    /* (visgen) HOME > VIS: the song's recipe, its energy (before the
                                                         * sections keep it) */
#endif
    for (k = 0; k < 4u; k++) {                          /* the four sections (the groove first: its lead the others' call) */
        uint32_t sk = k == 0u ? SK_B : k == 1u ? SK_A : k;
        rb_section(S, sk, e0, 64, fl, h ^ sk * 0x9E3779B9u);
        section_store(sk);
    }
    for (k = 0; k < NTRK; k++) if (gs.role[k] < RL_N) { pat_sig[k] = steps_sig(&trk[k]); pat_last[k] = 0; }
    n = rb_rows(S);
    al.root = (uint8_t)gs.root; al.scale = (uint8_t)gs.scale; al.bpm = (uint8_t)clamp(song.g[G_BPM], 0, 255); al.nrow = (uint8_t)n;
    return n;
}

/* ------------------------------------------------------------------------------------------ the radio's work --- */
#define AL_REST 140u                                    /* ms the dial rests before its station is written */
/* the music stopped (a song's end brings back the music before it, its captures with it: the parts' kept) */
static void al_stop(void)
{
    al_cap_t keep[NTRK][AL_NCAP];
    uint32_t k;
    if (!(song.playing || chain_busy() || seq_counting())) return;
    for (k = 0; k < NTRK; k++) memcpy(keep[k], al_cap(k, 0), sizeof keep[k]);
    fm1_irq_off(); seq_stop(); transport_req = 0; fm1_irq_on(); song_poll();
    for (k = 0; k < NTRK; k++) if (trk[k].eng_req == ENGI_RADIO) memcpy(al_cap(k, 0), keep[k], sizeof keep[k]);
}
/* the radio on (a station on its way): the music stopped, UNDO's mark the project as it is, the song a draft (the saved
 * one kept in the flash: RADIO OFF brings it back); 0 refused (said) */
static int al_up(uint32_t tr)
{
    al_stop();
    if (!al.on) {
        al.dr = song_draft;
        undo_mark(); al.ug = undo_gen;
        if (song_draft_begin()) return 0;
        al.on = 1;
    }
    al.tr = (uint8_t)tr;
    return 1;
}
/* RADIO OFF: the saved song and the music before the radio back (UNDO's, if no other mark came since); the captures kept */
static void al_off(void)
{
    al_cap_t keep[NTRK][AL_NCAP];
    uint32_t k;
    if (!al.on) return;
    al_stop();
    for (k = 0; k < NTRK; k++) memcpy(keep[k], al_cap(k, 0), sizeof keep[k]);   /* (UNDO's: the captures of now kept) */
    if (!al.dr && song_draft) (void)song_open(song_cur);
    if (undo_gen == al.ug) (void)undo_do();
    for (k = 0; k < NTRK; k++) if (trk[k].eng_req == ENGI_RADIO) memcpy(al_cap(k, 0), keep[k], sizeof keep[k]);
    al.on = 0; al.pend = 0;
    for (k = 0; k < NTRK; k++) al.dial[k] = trk[k].p[P_E0];   /* (the dial as the project has it: not a turn) */
}
static void al_station(uint32_t tr, uint32_t sty, uint32_t seed, uint32_t row, uint32_t now)
{
    if (!al_up(tr)) return;
    al.sty = (uint8_t)(sty % AL_NSTY); al.seed = (uint8_t)seed; al.row = (uint8_t)row;
    al.pend = 1; al.t0 = now ? fm1_ms - AL_REST : fm1_ms;
}
static void al_dial_to(uint32_t tr, uint32_t sty, uint32_t seed)   /* the dial on a station (its place: a seed of 32) */
{
    if (seed < AL_NST) trk[tr].p[P_E0] = al.dial[tr] = (int16_t)((int32_t)(sty * AL_NST + seed) - 128);
}
/* the station written now (a test's, the emulator's): the music section A's, the rows ready, not played */
static uint32_t al_write_now(uint32_t tr, uint32_t sty, uint32_t seed)
{
    if (!bt_hw_seg()) return 1;
    al_stop();
    al.tr = (uint8_t)tr; al.sty = (uint8_t)sty; al.seed = (uint8_t)seed;
    (void)rb_make(sty, seed);
    section_load(0); live.cur = 0; live.mode = 1; ui.song_row = 0;
    return 0;
}
static void al_say(uint32_t code, uint32_t k) { clay_kev(al.tr, 6u, code, k, 0u); }
static void al_main(uint32_t tr, uint32_t ev)
{
    track_t *t = &trk[tr % NTRK];
    uint32_t d = (uint32_t)(t->p[P_E0] + 128) & 255u, row = chain.running ? chain.row : 0u;
    if (!ev) { al_station(tr, d / AL_NST, d % AL_NST, 0, 0); return; }   /* the dial turned */
    if (ev == 0xFFu) {                                  /* the pass: a station written once the dial rests, played once its
                                                         * formulas and tables are made */
        if ((al.on || al.pend) && trk[al.tr % NTRK].eng_req != ENGI_RADIO) {   /* (the field report: "changing the preset
                                                         * it's stuck on notes") the ALIEN part made another engine (a preset,
                                                         * the picker, a project): the radio off, its music stopped, every
                                                         * note let go; what it wrote stays (UNDO brings back what was) */
            al_stop(); panic_req = (uint8_t)((1u << NTRK) - 1u);
            al.on = 0; al.pend = 0; al.stat = 0;
            return;
        }
        if (al.pend == 1u && fm1_ms - al.t0 >= AL_REST) {
            char b[8];
            if (!bt_hw_seg()) { seg_missing(); al.pend = 0; return; }
            (void)rb_make(al.sty, al.seed);
            al.pend = 2; al.go = 3;
            fmt_int(b, (int32_t)al.seed + 1);
            ui_say(rb_name(al.sty), b);
        } else if (al.pend == 2u) {
            uint32_t k, busy = 0;
            for (k = 0; k < FVM_NASK; k++) busy |= fvm_asks[k].pg != 0;
            if (al.go) al.go--;
            else if (!busy || fm1_ms - al.t0 > 1000u) {
                al.pend = 0;
                ui.song_row = al.row;
                if (chain_prepare_at(al.row < chain_config.count ? al.row : 0u)) ui_message("RADIO: NO SONG");
            }
        }
        return;
    }
    if (ev >= 0x20u) {                                  /* a white: its capture */
        uint32_t k = ev & 15u;
        const al_cap_t *c = (const al_cap_t *)(const void *)al_cap_get(tr, k);
        if ((ev & 0xF0u) == 0x40u) { al_cap_put(tr, k, 0); al_say(11u, k); }
        else if ((ev & 0xF0u) == 0x50u || (!c && al.on)) {
            if (al.on) { al_cap_set(tr, k, al.sty, al.seed, row); al_say(10u, k); } else al_say(12u, k);
        } else if (c) { al_dial_to(tr, c->sty, c->seed); al_station(tr, c->sty, c->seed, c->row, 1); al_say(9u, k); }
        else al_say(12u, k);
        return;
    }
    switch (ev) {
    case AE_SEEKD: case AE_SEEKU:                       /* the style before / after on the ring, the same station */
        t->p[P_E0] = (int16_t)((int32_t)((d + (ev == AE_SEEKU ? AL_NST : 256u - AL_NST)) & 255u) - 128);
        break;
    case AE_NEXT: t->p[P_E0] = (int16_t)((int32_t)((d & ~(AL_NST - 1u)) | ((d + 1u) & (AL_NST - 1u))) - 128); break;
    case AE_KEEP:                                       /* the station kept: the project as it is (a draft: SAVE keeps it) */
        if (al.on) { al.on = 0; al.pend = 0; }
        break;
    case AE_UNDO: if (al.on) al_off(); else (void)undo_do(); break;
    case AE_RADIO: if (al.on) al_off(); else al_station(tr, d / AL_NST, d % AL_NST, 0, 1); break;
    default: break;
    }
    al_say(ev, 0);
}
static void (*const al_main_f)(uint32_t tr, uint32_t ev) = al_main;
static const char *(*const al_sty_f)(uint32_t s) = rb_name;
/* (v1.6.0) HOME + SELECT (was ALIEN WRITE's card): on an ALIEN part the radio's KEEP (playing) or RADIO ON; on another
 * part, that part ALIEN (its dial where it is: turned, the radio tunes in) */
static void al_home_select(void)
{
    uint32_t tr = song.sel % NTRK;
    if (trk[tr].eng_req != ENGI_RADIO) {
        set_engine_of(TSEL, ENGI_RADIO);
        ui_message("ALIEN: TURN THE DIAL");
    } else al_main(tr, al.on ? AE_KEEP : AE_RADIO);
    ui.force = 1;
}
