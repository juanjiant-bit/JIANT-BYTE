/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
 * Portions Copyright (C) 2026 Juan Ignacio Antonucci (Juan Jiant) */
/* Projects: four slots. The slots live in .noinit RAM: they
 * survive resets and UBOOT entry. With FELUCCA_FLASH (default) every save
 * also goes to flash through storage.c, and an
 * empty RAM slot is filled from flash on load.
 *
 * Format 7 ("FUN7", written) stores P_COUNT (byte 66) and maps an older count as user presets do: FUN7 of
 * 89 parameters (before the chord keys P_CHRD / P_VOIC) loads its engine values at today's P_E0..P_E7,
 * the chord keys OFF / CLOSE, and its motion events' ids from its P_E0 on move up with them (proj_motion_ids).
 * 68 + 4 x (91 + 2 + 64 x 9) + chain + motion = 3040 of the 3372 bytes before the name: 332 spare, room for
 * 83 more track parameters (4 bytes each).
 * (V10.6s) FUN1 .. FUN6 (Felucca betas to 1.0.2) are retired: such a project is refused (not a project, as a
 * damaged one), never half read. So is what only they needed: the GM drum part of track 4 before 1.0 (`parts` 0),
 * the PHYS MODEL DUST / DRUM of before 1.0 (`phys`, written PROJ_PHYS) and SAMPLE's PERC set in a
 * project (it plays as ANALOG's first, as SAMPLE does: proj_phys_gone). (V10.7.36) `phys` is read again: under 3,
 * engine 11 is NOISE (projects until V10.7.35), read as they are (BYTE: WEST retired, core.h).
 *
 * Format 8 ("FUN8", written since 1.0) = FUN7 with each track's FM6 patch (the 128-byte packed record, 4 x 128 bytes
 * just before the name): a project was self-contained. (BYTE: FM6 retired; v1.4.4 cleanup: the patches are no longer
 * held at all, read past and written as zeros, the layout kept.)
 * It is 3584 bytes (FUN7: 3388); FUN7 is read (its tracks get the init patch). The retained cache (proj_slot,
 * .noinit) grew with it: after an update its slot 1 still starts with a FUN7 record, which is read; the other
 * slots fail their hash and come back from flash (persist_boot).
 *
 * Format 9 ("FUN9", written since 1.1) = FUN8 with 64 more bytes: the DRUM lane levels (P_LN0..P_LN7, #97) made
 * P_COUNT 99 (P_E0 91), and 68 + 4 x (99 + 2 + 576) + chain + motion = 3072 no longer fit before FUN8's patches
 * (3056). 3648 bytes, the patches at PROJ_FM6_OFF (3120): 48 spare, room for 12 more track parameters. FUN8 (3584,
 * its 91 parameters mapped by count: the lane levels 100 %) and FUN7 are read; the retained cache grew again (its
 * slot 1 still starts with the older record, read as above).
 *
 * Format A ("FUNA", written since JIANT 0.1) = FUN9 with 96 more bytes: the section's DRUM-X kit (drumx_voice.c
 * dx_lane_t[8], 88 bytes, then the group mutes, the sounds' mutes (dx_mute, 2 bytes), 1 = the SHIFT offsets (P_SOFS P_POFS, once the chord keys: 0 before it) and 5 reserved, written 0) at PROJ_DX_OFF, just before the FM6 patches. 3744 bytes (a
 * flash object holds 3840); the serialized part still ends by 3120 (FUN9's 48 spare bytes stay). FUN9 is read
 * (its kit: the factory one, DX_KIT_DEF), as every older format. JIANT 0.1 also keeps the punch-in lane (pfx.c) in
 * the 48 spare bytes before the kit: 64 nibbles at PROJ_PFX_OFF (3072), its tracks at 3104 (a FUN9 or an earlier
 * FUNA has zeros there: no lane), and the macros M1..M4 (mod.c macro_v, one byte each) right after, at 3105.
 *
 * Format B ("FUNB", written since JIANT 0.2) = FUNA with 96 more bytes (3840: a flash object's whole payload): 21 track
 * parameters before P_E0 (DIST TYPE TONE, the modulation sequence's LEN DIV SLEW and 16 levels: P_COUNT 120, P_E0 112; JIANT 0.5: the FILTER TYPE CUT RES, 123 and 115, no spare byte left),
 * so the data ends at 3156 and everything after it moved up by 96 (the punch-in block at PROJ_PFX_OFF 3168, the kit at
 * 3216); and nine globals past the header's 27 (G_DHPF .. G_DSPRY) after the macros: a 2 at PROJ_GX_OFF (1: the
 * first five, G_DHPF .. G_RPRE, saved by JIANT 0.2), then biased
 * bytes. FUNA (99 parameters, no new globals) and older load mapped by count, the new values their defaults.
 *
 * Parameter locks (1.1, core.h MOTION_LOCK) are motion records with bit 7 of their id byte set (P_COUNT 99 < 128:
 * the bit is free): no byte moved for them, and every project before 1.1 has none. FUN9 holds them. A FUN8 / FUN7
 * record of a 1.1 development build may hold some: on load their ids move to today's positions as the others do,
 * the lock bit kept (proj_motion_ids). Firmware before 1.1 refuses a project that holds a lock (an id out of its
 * range), as with RATCH below; FUN9 it refuses anyway (a newer format).
 *
 * A step's RATCH (core.h SF_RATCH, the hits - 1, 0..3) is in bit 7 of its velocity byte (bit 0) and of its chance
 * byte (bit 1) of FUN7 / FUN8: bits every firmware before wrote 0, so every older project loads with its steps x1,
 * and no format or size changed. Firmware before RATCH refuses a project that holds a ratchet (those bytes out
 * of their range), as it would a newer format.
 *
 * DIGITAL (engine 1) was retired in 1.0: a track of it, in any format, loads as a retired engine's (proj_phys_gone:
 * ANALOG's first sound; BYTE eumel: FM6, its conversion's target, is retired too, so no longer through fm4_convert.c).
 *
 * (JIANT 0.8.5) VOICE's lyrics (sing.c lyr_txt): each track's that is not empty, in FUNC's block 'L' 'Y' after the
 * others (track, length, its ASCII 32..126: 4 + length bytes; proj_packed_size counts it). A project without it (any
 * before 0.8.5, any format) loads with no lyrics; firmware before 0.8.5 stops reading at the block (it reads the
 * blocks it knows, in order, and this one comes last), so the rest of such a project loads there as before.
 *
 * Built on the Mac too (tests/project_test.c, -DPROJ_HOST): the part above the #ifndef
 * PROJ_HOST needs core.h, params.c (TP) and engines.c. */
#define PROJ_MAGIC 0x46554E43u                 /* "FUNC" (JIANT 0.6): six tracks, the steps packed (see proj_pack) */
#define PROJ_MAGIC_VB 0x46554E42u                 /* "FUNB": FUNA, 96 bytes longer (JIANT: DIST TYPE TONE, the modulation
                                                * sequence: 120 parameters; the buses' new globals) */
#define PROJ_MAGIC_VA 0x46554E41u              /* "FUNA": FUN9 + the DRUM-X kit (JIANT 0.1) */
#define PROJ_MAGIC_V9 0x46554E39u              /* "FUN9": FUN8, 64 bytes longer (the DRUM lane levels, 99 parameters) */
#define PROJ_MAGIC_V8 0x46554E38u              /* "FUN8": FUN7 + the tracks' FM6 patches */
#define PROJ_MAGIC_V7 0x46554E37u              /* "FUN7": serialized (byte params, packed steps), chain, motion */
#define PROJ_NG_V2 27u                         /* G_COUNT of formats 1 and 2 */
#define PROJ_LT 4u                             /* the tracks of every format before FUNC */
#define PROJ_PHYS 3u                           /* project_t.phys: PHYS without DUST and DRUM (2, see the top); (V10.7.36)
                                                * 3: engine 11 is WEST (below: NOISE, proj_phys_gone) */
#define PROJ_NAME_LEN 12u                      /* the name: FUN7 bytes PROJ_NAME_OFF.. (the reserved tail's end) */
#define FM6_PACKED 128u                        /* a track's FM6 patch on disk (FUN8 .. FUNB, the FUNC format's flag 1): read
                                                * past (FM6 retired in BYTE; v1.4.4 cleanup: here, eng_fm6.c gone) */
#define PROJ_FMO_N (NTRK * 4u)                 /* FUNC's 'F' 'M' block (the parts' MOTION): read past */
#define PROJ_FXR_N (NTRK * 5u)                 /* FUNC's 'F' 'X' block (RATE, LAYER B's): read past */
typedef struct {                               /* one track */
    int16_t p[P_COUNT];
    uint8_t engine, preset;
    step_t step[NSTEP];
} proj_trk_t;
typedef struct {
    uint32_t magic, size;
    int16_t g[G_COUNT];
    uint8_t sel;                               /* the selected track */
    uint8_t parts;                             /* NPART; 0: track 4 is the old GM drum part (see the top) */
    uint8_t phys;                              /* PROJ_PHYS: PHYS MODEL values as today; 1: MODEL 4 was DRUM;
                                                * 0 (a reserved byte before 1.0): MODEL 2 was DUST */
    uint8_t gmode;                             /* (0.9.9-seq2f) the global components' MONO (1) / POLY (0); reserved, 0
                                                * before */
    proj_trk_t t[NTRK];
    chain_config_t chain;
    motion_store_t motion;
    dx_lane_t dx[8];                           /* the DRUM-X kit (drumx_voice.c) */
    uint16_t dx_mute;                          /* its mutes (eng_drum.c: the groups DXG_* in the first reserved byte, the
                                                * sounds' DXM_LANE in the second) */
    uint8_t dx_mot[4];                         /* (0.5.1) the kit's X-MOD (eng_drum.c), in its reserved bytes 3..6 */
    int8_t eq[4];                              /* (V10.58) the master's EQ and TAPE as stored: applied when the project is */
    uint8_t tp[2];                             /* loaded (project_restore_runtime), never by a read (until V10.57 every read
                                                * of a slot, a section's name, a check, set the EQ and TAPE playing) */
    int8_t bal;                                /* (V10.7.30) BALANCE's AMOUNT - BAL_DEF (0: the default, as every older read
                                                * leaves it) and each track's DIST NOISE: 'X' 'M' (proj_xm), as the EQ */
    int16_t dnz[NTRK];                         /* (as params.c dnz_v: copied whole) */
    int16_t cru[NTRK];                         /* (V10.7.33) each track's CRUSH (as params.c cru_v, 0..127): 'X' 'C' (proj_xm) */
    int8_t ott[NTRK][OT_N];                    /* (BYTE ott) each track's OTT (params.c ott_v, every value within 0 .. 100):
                                                * 'O' 'T' after 'D' 'B' when one differs from its default (proj_ott_on);
                                                * all 0 (none read): the defaults, OTT off */
    int8_t life[LIFE_N + NTRK];                  /* (V10.7.34) LIFE (params.c life_v) less its defaults (0: LIFE off); (v1.3b6)
                                                * JIANT FM's FILTER TIMBRE STEREO FX, then the tracks': 'L' 'F' (the
                                                * last); an older project's 'X' 'L' read into them (proj_xm) */
    int8_t ge[4];                              /* (FM V10.8.89) GLO > GLOBAL ENVELOPE (params.c genv_v, -19 .. 19): 'G' 'E'
                                                * after 'L' 'F' (the last: an older firmware stops before it), when one is
                                                * off its middle; absent (every project of before): OFF */
    uint8_t scene[4];                          /* (V10.31) SCL > SCENE's 'S' 'C' block (v1.5.0: SCENE gone, an older
                                                * project's read past and ignored, never written) */
    uint8_t scpat[(NTRK + 1) / 2];             /* (V10.6k) SCENE's 'S' 'P' block, likewise */
    uint8_t dx_tone;                           /* (0.6.36) the kit's TONE (drumx_voice.c: BP, FEEDBK), its byte 7 */
    uint8_t dx_hands;                          /* (0.7.9) the kit's HANDS (drumx_voice.c), byte 0's high nibble (0 before);
                                                * (0.9.9-snd1) its high nibble here GLUE (eng_drum.c dx_glue): FUNC's 'D' 'G'
                                                * block, 0 before */
    uint8_t dx_snd[8];                         /* (0.6.48) its sounds' SENDs (eng_drum.c): FUNC's 'D' 'S' block, 0 before */
    uint8_t dx_lay[8];                         /* (0.6.49) its sounds' LAYER, FEEDBK (drumx_voice.c): 'D' 'L', 0 before */
    dw_lane_t dw[8];                           /* (DRUM-W) its sounds' tables, scans, noises, ticks (drumx_voice.c dw_kit): 'D' 'W' */
    uint8_t voice_limit[NTRK];                 /* VL tail: per-track voice budget */
    uint8_t clay[NTRK][CLAY_NF];                  /* (BYTE) DRONE CLAY's settings (eng_form.c CL_*, clay.c clay_pack): 'C' 'L'
                                                * after VL, a block a track ON (a project before it: all OFF; 'C' 'Y' the
                                                * first layout's, clay_from_v1) */
    uint32_t clay_ln[NTRK][4];                 /* (v1.2) its MODs' lines (clay.c clay_ln, the keys' recorded): 'C' 'K' after
                                                * 'F' 'S', the last (an older firmware stops before it), when one is set;
                                                * none: the EUCLIDs. A project before it: its recorded loop ('C' 'R') read
                                                * into them */
    uint32_t wtid[WT_NS];                      /* (v1.3b5) the user wavetables it plays (wt_play.c): each one's id (its
                                                * .jwt CRC-32) as saved, 0 none: 'W' 'T' after 'C' 'K', when one is set
                                                * (an older firmware stops before it); a table not that one there: "U3 ?" */
    uint8_t mac_form[4];                       /* (JIANT BYTE) the macros' equations (mod.c macro_f): 'M' 'F', 0 before */
    uint8_t fugue[NTRK][3][2];                 /* (0.6.52) SEQ > FUGUE's heads (fugue.c): RATE | DIR << 4, INTERVAL (int8);
                                                * FUNC's 'F' 'G' block, none before */
    uint8_t pfx_lane[32], pfx_ltgt;            /* the punch-in lane (pfx.c), in FUN9's spare bytes (PROJ_PFX_OFF) */
    uint8_t macro[4];                          /* the macros M1..M4 (mod.c macro_v), 0..127: after the lane's tracks */
    char lyr[NTRK][LYR_LEN];                   /* (0.8.5) VOICE's lyrics (sing.c lyr_txt): FUNC's 'L' 'Y' blocks, "" before */
    uint8_t psq[PSQ_BYTES];                    /* (BYTE) GLO > PUNCH SEQ (pfx.c psq_t): FUNC's 'P' 'Q' after the CY blocks,
                                                * when not empty (PSQ_DEF_BYTES: none, an older project's). Was GLO >
                                                * COMPS' 80 bytes ('G' 'C', still read past, ignored) */
    char name[PROJ_NAME_LEN];                  /* the project's name: upper-case ASCII 32..126, 0-padded; "" = none */
    uint8_t split[8];                         /* optional KS extension, absent = OFF */
    uint8_t fit[NTRK];                         /* FIT/SPAN per track; optional RF extension */
    uint8_t gt[2];                             /* (v1.1b7, FM V10.8.44) FX > GATE's REV and DLY (params.c fx_gt, 0..127):
                                                * FUNC's 'G' 'T' after 'O' 'T', when either is on (absent: 0, off) */
    uint8_t cmix;                              /* (FM V10.8.36) FX > CHORUS's MIX (params.c cho_mix, 0..100): FUNC's 'C' 'M'
                                                * after 'P' 'Q', when not 0 (absent: 0); in sum's padding */
    /* (v1.4.4 cleanup) FUNC's KEYS BLEND MOTION RATE ('F' 'P', 'F' 'M', 'F' 'X': FUNC retired in v1.4a1, its parts ALIEN's)
     * and each track's FM6 patch (FUN8 .. FUNB's block, the FUNC format's per-track one: FM6 retired in BYTE) are no
     * longer held: read past, never written (PROJ_FMO_N, PROJ_FXR_N, FM6_PACKED their sizes on disk) */
    uint8_t vis[5];                            /* (visgen) HOME > VIS's song (ui_vis.c vis_id): GEN's seed (2), its genre + 1
                                                * (0: not GEN's), energy, the recipe byte (OCT+): 'V' 'S' after 'F' 'X',
                                                * when set (absent: 0) */
    int8_t fsp[NTRK];                          /* (v1.1b12 speed) the FUNC and MATH parts' SPEED (fp_kp[FK_SPEED]): 'F' 'S' after 'H' 'V',
                                                * when not all 0 (absent: 0, 1X; an older firmware stops before it) */
    int8_t dwt;                                /* (FEEDBK) the DRUM-W kit's TONE (drumx_voice.c dw_ktone, -64..63): 'D' 'B'
                                                * after 'V' 'S', always; absent (a project of before, its EDIT 3 WAVE):
                                                * its DRUM part's WAVE - 64, that part's EDIT 3 (FEEDBK) 0 */
    uint8_t dwk[2];                            /* (v14g) the KICK's CLICK and DRIVE (drumx_voice.c dw_kck): 'D' 'K' after
                                                * 'D' 'Y', when not 0 0 */
    uint8_t ddp[NTRK];                         /* (v14g) each part's DUCK depth (fx.c duck_dp, 0 MASTER's): 'D' 'P' after
                                                * 'D' 'K', when one is set */
    uint8_t dwtn[24], dwfl[24];                /* (v1.9.7) DRUM-W's pads' TONE (LEVEL PITCH BEND) and FLAM (COUNT GAP
                                                * SLOPE) (drumx_voice.c dw_tn dw_fm): 'D' 'N' and 'D' 'H' after 'D' 'C',
                                                * when not all 0 (absent: none, every pad as before) */
    uint8_t dwc[4];                            /* (v14h) DRUM-W's CURVE: SWEEP SNAP METAL CUBE (drumx_voice.c dw_crv): 'D' 'C'
                                                * after 'D' 'P', when not all 0 */
    uint8_t dwy[4];                            /* (v1.4b2) the DRUM-W SNARE's layer (drumx_voice.c dw_snr: BODY TUNE WIRES
                                                * LENGTH): 'D' 'Y' after the 'A' 'L's, when not all 0 (absent: 0, none, the
                                                * snare as before; an older firmware stops before it) */
    uint8_t arp[NTRK][AX_N];                   /* (v1.5.0) each track's ARP's new settings (core.h arpx_t: HITS STEPS ROT SRC
                                                * DEST E2 AMT SEED, 0 each its default): 'A' 'P' after 'H' 'C', when one is
                                                * set (an older firmware stops before it: its ARP as it was; absent, every
                                                * project of before: the defaults, HITS 0 every step, AMT 0 no MOD) */
    uint8_t xac[16 * 12];                      /* (v1.7.0) ALIEN's captures (alien_smp.c xa_cap_t, 12 B each): 'A' 'X' 1 and
                                                * the slots' mask after the 'A' 'L's, when one is held (an older firmware
                                                * stops before it) */
    uint8_t xah[4];                            /* (v1.9.0) RADIO's HARM (0 FOLLOW, 1 FREE): 'A' 'H' 1 and it, the last, when
                                                * FREE (an older firmware stops before it; absent, every project of
                                                * before: FOLLOW) */
    uint8_t xam[16 * 8];                       /* (v1.9.9) RADIO's pads' MODS (alien_smp.c xa_pm_t: START FILTER SAT REPEAT OTT):
                                                * 'A' 'M' after 'A' 'H', when one is set (an older firmware stops before
                                                * it; absent: every pad as captured) */
    uint32_t sum;
} project_t;
/* Serialized FUN7 keeps the retained cache's exact extent. Params are biased
 * bytes, steps pack n/time/flags. Reserved tail is zero and covered by hash.
 * The tail's last 12 bytes (PROJ_NAME_OFF, just before the hash) are the project's name since 1.0:
 * ASCII 32..126 (upper case), 0-padded, all 0 = no name ("PROJECT A"). Firmware before wrote them 0 and
 * never reads them, so every FUN7 file stays valid both ways.
 * FUN8: the same, 3584 bytes, the four packed FM6 patches at PROJ_FM6_OFF (before the name); 16 bytes of the
 * reserved tail were left for parameters added later. FUN9: the same, 3648 bytes (see the top). */
#define PROJ_STORE_SIZE 3840u                  /* FUNB (a flash object's whole payload) */
#define PROJ_STORE_VA 3744u                    /* FUNA */
#define PROJ_STORE_V9 3648u                    /* FUN9 */
#define PROJ_STORE_V8 3584u                    /* FUN8 */
#define PROJ_STORE_V7 3388u                    /* FUN7 */
#define PROJ_NAME_OFF (PROJ_STORE_SIZE - 4u - PROJ_NAME_LEN)
#define PROJ_FM6_OFF (PROJ_NAME_OFF - PROJ_LT * FM6_PACKED)   /* (FUNB's layout: the tail kept by FUNC) */
#define PROJ_DX_SIZE 96u                       /* the kit, 88 bytes, and 8 reserved */
#define PROJ_DX_OFF (PROJ_FM6_OFF - PROJ_DX_SIZE)
#define PROJ_PFX_OFF (PROJ_DX_OFF - 48u)        /* the punch-in lane (32) and its tracks (1): FUN9's 48 spare bytes, 0 in
                                                 * every FUN9 / FUNA written before it (proj_pack clears the store) */
typedef union { uint32_t align; uint8_t raw[PROJ_STORE_SIZE]; } project_store_t;
_Static_assert(G_NSTORE == 27u && G_NSTORE == PROJ_NG_V2, "FUN7 globals retain original IDs");
_Static_assert(sizeof(project_store_t) == 3840u && PROJ_STORE_V7 == 3388u, "FUNB / FUN7 sizes");
_Static_assert(sizeof(dx_lane_t[8]) == 88u && PROJ_DX_OFF == 3216u, "the kit's place: FUNA's, 96 bytes on");
#define PROJ_GX_OFF (PROJ_PFX_OFF + 37u)        /* (FUNB) after the lane, its tracks and the macros: 1, then the globals */
#define G_GX_END G_SLMODE                       /* (0.6.3: the SLICER's globals after them, in their own block) */
_Static_assert(37u + 1u + (G_GX_END - G_NSTORE) <= 48u, "the new globals in the punch-in block's spare bytes");
_Static_assert(G_GX_END - G_NSTORE == 10u, "marker 3 holds ten new globals");
_Static_assert(68u + PROJ_LT * (P_COUNT + 2u + NSTEP * 9u) + sizeof(chain_config_t) + sizeof(motion_store_t) <= PROJ_PFX_OFF,
               "the punch-in lane after the serialized part");
#define PROJ_DEF_SOUND 0xFFu                   /* preset byte: the track's power-on sound, no steps (format 1) */
#define PROJ_DEF_KEEP 0xFEu                    /* .. DRUM's kit (once SAMPLE PERC), steps and the rest kept (old drums) */
project_store_t proj_slot[4] __attribute__((section(".noinit")));

static uint32_t proj_hash(const void *p, uint32_t n)   /* FNV-1a over n bytes */
{
    const uint8_t *b = (const uint8_t *)p;
    uint32_t i, s = 0x811C9DC5u;
    for (i = 0; i < n; i++)
        s = (s ^ b[i]) * 16777619u;
    return s;
}
static uint32_t proj_sum(const project_t *p) { return proj_hash(p, sizeof *p - 4u); }
static int proj_ok(const project_t *q) { return q->magic == PROJ_MAGIC && q->size == sizeof *q &&
    q->sum == proj_sum(q) && chain_valid(&q->chain) && motion_valid(&q->motion); }

/* (0.9.9-snd8) the master's TAPE block ('T' 'P' DRIVE WOW, only when on). The live TAPE (params.c tape_v), not the
 * project's: not in project_t (its size is recorded code's); a project is only packed from the live state and only
 * unpacked to be opened (an UNDO, MUTATE's anchor: the TAPE as it was then). b 0: its size; room 0: written at b + pos;
 * else read from there (absent: TAPE out): the bytes taken. Out of the recorded code: project.c's layout holds */
static __attribute__((noinline)) uint32_t proj_tp(const project_t *q, const uint8_t *bc, uint32_t pos, uint32_t room)
{
    uint8_t *b = (uint8_t *)(uintptr_t)bc;               /* (written only when writing: room 0) */
    project_t *w = (project_t *)(uintptr_t)q;           /* (V10.58: into the project, not the master playing) */
    if (!room) {
        if (!q->tp[0] && !q->tp[1]) return 0;
        if (b) {
            b[pos] = 'T'; b[pos + 1u] = 'P';
            b[pos + 2u] = q->tp[0]; b[pos + 3u] = q->tp[1];
        }
        return 4u;
    }
    if (pos + 4u > room || b[pos] != 'T' || b[pos + 1u] != 'P') {
        w->tp[0] = w->tp[1] = 0;
        return 0;
    }
    w->tp[0] = b[pos + 2u] > 100u ? 100 : b[pos + 2u];
    w->tp[1] = b[pos + 3u] > 100u ? 100 : b[pos + 3u];
    return 4u;
}

/* (p9) the master's EQ: 'E' 'Q' and its four gains (-12 .. 12, a byte each), when any is set; a project without it
 * opens flat (as proj_tp) */
static __attribute__((noinline)) uint32_t proj_eq(project_t *q, const uint8_t *bc, uint32_t pos, uint32_t room)
{
    uint8_t *b = (uint8_t *)(uintptr_t)bc;
    uint32_t k;
    if (!room) {
        if (!q->eq[0] && !q->eq[1] && !q->eq[2] && !q->eq[3]) return 0;
        if (b) {
            b[pos] = 'E'; b[pos + 1u] = 'Q';
            for (k = 0; k < 4u; k++) b[pos + 2u + k] = (uint8_t)(q->eq[k] + 12);
        }
        return 6u;
    }
    if (pos + 6u > room || b[pos] != 'E' || b[pos + 1u] != 'Q') {
        memset(q->eq, 0, sizeof q->eq);
        return 0;
    }
    for (k = 0; k < 4u; k++) q->eq[k] = (int8_t)(b[pos + 2u + k] > 24u ? 0 : b[pos + 2u + k] - 12);
    return 6u;
}

/* (V10.7.30) BALANCE's AMOUNT and the tracks' NOISE: 'X' 'M', AMOUNT, then NOISE a track each (0 .. 100 a byte), when
 * AMOUNT is not BAL_DEF or a NOISE is on; the last block (firmware before stops at it, the rest loads). A project
 * without it: AMOUNT BAL_DEF (BALANCE on: what the owner asked for, an older project too), every NOISE 0.
 * (V10.7.33) .. then each track's CRUSH: 'X' 'C' and a byte a track (0 .. 127), when one is on (firmware before stops
 * at 'X' 'M'); without it every CRUSH 0. Reading: bytes consumed (the optional DQ extension follows) */
/* bytes p[0], p[s], .. (n in all) not all 0 (BYTE ott, flash: one for MOTION's, RATE's and OTT's) */
static __attribute__((noinline)) uint32_t proj_any(const void *p, uint32_t n, uint32_t s)
{
    uint32_t k, a = 0;
    for (k = 0; k < n; k += s) a |= ((const uint8_t *)p)[k];
    return a;
}
/* (BYTE ott) the 'O' 'T' block, the six tracks' four values (a byte each), after 'D' 'B': (v1.1b5, as JIANT FM) written
 * when any value is not its default (was: a DEPTH on, TIME UP/DN X-OVER lost at DEPTH 0); read, a TIME (30 .. 100) says
 * it was there (absent: all 0, the defaults; every block of before had them too: loaded as it was) */
#define proj_ott_any(q) proj_any(&(q)->ott[0][OT_TIME], sizeof (q)->ott - OT_TIME, OT_N)
static __attribute__((noinline)) uint32_t proj_ott_on(const project_t *q)
{
    uint32_t k, a = 0;
    for (k = 0; k < NTRK * OT_N; k++) a |= (uint32_t)((&q->ott[0][0])[k] != OTT_DESC[k % OT_N].def);
    return a;
}
/* (v1.1b5, flash, as JIANT FM V10.8.71) one writer and one reader for the blocks that are a tag and an array (the same
 * bytes on disk). proj_blk: at b + pos, its tag t (PB) and the array p (n bytes), when on (PB_ANY: when a byte of it is not
 * 0); b 0: only counted; the next pos. proj_get: such a block at b + pos within room into d; the next pos (none: pos) */
#define PB(a, c) ((uint32_t)(a) | (uint32_t)(c) << 8)
#define PB_ANY 2u
static const uint8_t PROJ_Z[24];                        /* (v1.2b2) the retired blocks' zeros */
static __attribute__((noinline)) uint32_t proj_blk(uint8_t *b, uint32_t pos, uint32_t t, const void *p, uint32_t n, uint32_t on)
{
    if (on == PB_ANY)
        on = proj_any(p, n, 1u);
    if (!on)
        return pos;
    if (b) {
        b[pos] = (uint8_t)t; b[pos + 1u] = (uint8_t)(t >> 8);
        memcpy(b + pos + 2u, p, n);
    }
    return pos + 2u + n;
}
static __attribute__((noinline)) int proj_at(const uint8_t *b, uint32_t pos, uint32_t room, uint32_t len, uint32_t t)
{
    return pos + len <= room && b[pos] == (uint8_t)t && b[pos + 1u] == (uint8_t)(t >> 8);
}
static __attribute__((noinline)) uint32_t proj_get(void *d, const uint8_t *b, uint32_t pos, uint32_t room, uint32_t t, uint32_t n)
{
    if (!proj_at(b, pos, room, 2u + n, t))
        return pos;
    memcpy(d, b + pos + 2u, n);
    return pos + 2u + n;
}
static __attribute__((noinline)) uint32_t proj_xm(project_t *q, const uint8_t *bc, uint32_t pos, uint32_t room)
{
    uint8_t *b = (uint8_t *)(uintptr_t)bc;
    uint32_t k, x, n = 0, start = pos;
    if (room) {
        q->bal = 0;
        memset(q->dnz, 0, sizeof q->dnz);
        memset(q->cru, 0, sizeof q->cru);
        memset(q->life, 0, sizeof q->life);
    }
    for (x = 0; x < 2u; x++) {                          /* 'X' 'M' (AMOUNT, NOISE), then 'X' 'C' (CRUSH) */
        uint32_t h = 3u - x, any = x ? 0u : (uint32_t)q->bal;
        int16_t *v = x ? q->cru : q->dnz;
        if (room) {
            if (pos + h + NTRK > room || b[pos] != 'X' || b[pos + 1u] != (x ? 'C' : 'M'))
                continue;
            if (!x)
                q->bal = (int8_t)(b[pos + 2u] - BAL_DEF);   /* (its range: project_restore_runtime's) */
            for (k = 0; k < NTRK; k++)
                v[k] = (int16_t)(b[pos + h + k] > 127u - 27u * !x ? 127u - 27u * !x : b[pos + h + k]);
            pos += h + NTRK;
            continue;
        }
        for (k = 0; k < NTRK; k++) any |= (uint32_t)v[k];
        if (!any) continue;
        if (b) {
            b[pos + n] = 'X'; b[pos + n + 1u] = x ? 'C' : 'M';
            if (!x) b[pos + 2u] = (uint8_t)(q->bal + BAL_DEF);
            for (k = 0; k < NTRK; k++) b[pos + n + h + k] = (uint8_t)v[k];
        }
        n += h + NTRK;
    }
    /* (V10.7.34) LIFE's 'X' 'L' and its ten values (0 .. 100 a byte: the old HOME > LIFE's LIFE NUM FRAG LINK, the
     * tracks'), the last a project of before v1.3b6 has here; read, never written since (v1.3b6: JIANT FM's LIFE, its
     * 'L' 'F' block at the file's end). The old LIFE was the formulas' exchange, TIMBRE's now: its amount TIMBRE (0 when
     * its three were 0: it did nothing), FILTER STEREO FX 0 (they did not exist), each track's LIFE as it was; the
     * exchange's balance (NUM FRAG LINK) the new one's, fixed */
    if (room) {
        if (pos + 2u + LIFE_N + NTRK <= room && b[pos] == 'X' && b[pos + 1u] == 'L') {
            const uint8_t *o = b + pos + 2u;
            q->life[LIFE_TIMBRE] = (int8_t)(o[1] | o[2] | o[3] ? (o[0] > 100u ? 100 : o[0]) : 0);
            for (k = 0; k < NTRK; k++)
                q->life[LIFE_N + k] = (int8_t)((o[LIFE_N + k] > 100u ? 100 : o[LIFE_N + k]) - LIFE_TDEF);
            pos += 2u + LIFE_N + NTRK;
        }
        return pos - start;
    }
    return n;
}

/* (v1.1b12 flash diet, the owner: no release yet, an old file loads but may sound otherwise) V10.7.33's DIST TYPE CRUSH
 * migration (proj_crush_mig), v1.1b9's HIVE knobs (eng_hive.c hv_migrate), FEEDBK's DRUM WAVE, DRONE CLAY's first
 * layout ('C' 'Y': skipped) and FORM parts' modulators into CLAY (clay.c clay_from_form) are no longer converted */

/* (JIANT 0.6) the tracks from `from` on of a project read from a format of PROJ_LT tracks: their power-on sounds
 * (PROJ_DEF_SOUND: project_restore_runtime gives TRK_OLD's: 0.9.8's power-on, whatever today's is), no steps */
static void proj_new_tracks(project_t *q, uint32_t from)
{
    uint32_t i, k;
    for (i = from; i < NTRK; i++) {
        for (k = 0; k < P_COUNT; k++)
            q->t[i].p[k] = param_store_def(trk_old_engine(i), k);
        q->t[i].engine = (uint8_t)trk_old_engine(i);
        q->t[i].preset = PROJ_DEF_SOUND;
        for (k = 0; k < NSTEP; k++) {
            memset(&q->t[i].step[k], 0, sizeof q->t[i].step[k]);
            q->t[i].step[k].time = ST_REST;
        }
    }
}


/* tracks of a retired engine (PHYS 9 in TONIC; SAMPLE 4, GRAIN 8, SLICE 13 in JIANT: core.h eng_gone) -> ANALOG with its first preset's EDIT values
 * and envelope; the mix, the sends, the matrix and the steps stay. Their motion events on the EDIT values go (PHYS's
 * meanings do not carry over). (V10.7.36) A project of before WEST (phys < 3: every one saved until V10.7.35) has
 * NOISE on engine 11: JIANT FM rewrote them as WEST's; BYTE keeps them as stored (WEST retired) and marks phys 3. Idempotent */
static void proj_phys_gone(project_t *q)
{
    const preset_t *pr = &ENGINES[ENGI_PHYS_TO]->presets[0];
    uint32_t k, i, hit = 0;
    for (k = 0; k < NTRK; k++) {                        /* (V10.7.13+, room for FORM MY LOOP: no nearest sound any more, a
                                                         * retired engine's track ANALOG's first preset, its motion as
                                                         * it was) */
        proj_trk_t *d = &q->t[k];
        if (!eng_gone(d->engine) && d->engine != ENGI_DIGITAL)   /* (eumel, flash: DIGITAL as the others, not FM6) */
            continue;
        d->engine = ENGI_PHYS_TO;
        for (i = 0; i < 8u; i++)
            d->p[P_E0 + i] = (int16_t)pr->e[i];
        d->p[P_ATK] = pr->env[0];
        d->p[P_DEC] = pr->env[1];
        d->p[P_SUS] = pr->env[2];
        d->p[P_REL] = pr->env[3];
        if (d->preset < PROJ_DEF_KEEP)
            d->preset = 0;
        hit = 1;
    }
    if (q->phys < PROJ_PHYS) {                          /* (V10.7.36) a project of before WEST: engine 11 was NOISE */
        q->phys = PROJ_PHYS;                            /* (BYTE: WEST retired, NOISE's values kept as stored: core.h) */
        hit = 1;
    }
    if (hit)
        q->sum = proj_sum(q);
}


/* n bytes of a stored project (any format) -> slot q as format 6; 0 = not a project */
static int proj_import_any(project_t *q, const void *b, int n);
static __attribute__((noinline)) int proj_unpack_c(project_t *q, const uint8_t *b);   /* (snd8: out of proj_import's recorded code) */
/* every track's engine one this firmware has (DIGITAL, 1, is one: it converts): a project of another number
 * is not one (it never was: no engine number past the last was ever stored) */
static int proj_engines_ok(const project_t *q)
{
    uint32_t t;
    for (t = 0; t < NTRK; t++)
        if (q->t[t].engine >= NENGINES)
            return 0;
    return 1;
}
/* n bytes of a stored project (any format) -> q as today's, DIGITAL and SAMPLE PERC tracks converted; 0 = not a
 * project */
/* (JIANT 0.6.3) a project of before the SLICER's bus (no block of it): the first track's SLICER that was on is the bus's
 * (its mode, pattern, rate, depth), the tracks whose SLICER was on go in, the effects' returns not (the old one cut the
 * dry sound before the sends); none on: the bus at its defaults (OFF, everything in) */
static uint8_t proj_sl_found;                           /* proj_unpack_c read the SLICER's block */
static void proj_sl_migrate(project_t *q)              /* (no SLICER block: its globals at their defaults; v1.1b12: an old
                                                         * track SLICER no longer moved onto the bus, nor AUTO PAN cleared) */
{
    uint32_t i;
    for (i = 0; i < G_SL_N; i++)
        q->g[G_SLMODE + i] = GP[G_SLMODE + i].def;
}
/* (BYTE 0.17) FUNC, an engine of its own (eng_lofi.c ENG_FUNC), is stored as it was before it: MATH WAVE FUNC, its
 * preset MATH's FUNC SONG (12), so a firmware without the engine plays it as before. Read: a MATH part of WAVE FUNC
 * (stored so, or from before) the FUNC engine, its preset its FORM's */
static __attribute__((noinline)) void proj_func_in(project_t *q)
{
    uint32_t k, hit = 0;
    for (k = 0; k < NTRK; k++) {
        proj_trk_t *d = &q->t[k];
        if (d->engine == ENGI_XA170) {                  /* (v1.8.0) v1.7.0's ALIEN: RADIO, as it was (its captures 'A' 'X') */
            d->engine = ENGI_RADIO;
            hit = 1;
            continue;
        }
        if ((d->engine != ENGI_LOFI || d->p[P_E1] != RW_FUNC) && d->engine != ENGI_DRUMF)
            continue;
        al_from_func_p(d->p);                           /* (v1.4a1) FUNC and DRUM-F retired: the part ALIEN's, its knobs
                                                         * ALIEN's defaults (the rest of the part as it was) */
        d->engine = ENGI_RADIO;
        d->preset = 0;
        hit = 1;
    }
    if (hit)
        q->sum = proj_sum(q);
}
/* (v1.4.4) a project of before the body (no 'H' 'C'): its HIVE parts the strings they were, their knobs as today's
 * (eng_hive.c hv_convert), their factory sound the nearest one's (its name). Idempotent with the mark */
static uint8_t proj_hc;                                 /* proj_unpack_c read 'H' 'C' (or the project is today's own) */
static __attribute__((noinline)) void proj_hive_in(project_t *q)
{
    uint32_t k, hit = 0;
    if (!bt_hw_seg())                                   /* (hv_convert: the second segment's; without it, as it is) */
        return;
    for (k = 0; k < NTRK; k++) {
        proj_trk_t *d = &q->t[k];
        if (d->engine != ENGI_HIVE)
            continue;
        d->preset = (uint8_t)hv_convert(d->p, d->preset);
        hit = 1;
    }
    proj_hc = 1;
    if (hit)
        q->sum = proj_sum(q);
}
/* (v1.4a1) ALIEN's captures, 'A' 'L' after 'L' 'F' (an older firmware stops before it): a mark, then a block an ALIEN
 * part with captures, its number, the slots' mask (2 bytes), then each capture. (v1.6.0) The mark 'A' 'L' 0x83 0 0: the
 * radio's captures, 4 B each (eng_alien.c al_cap_t: style, seed, row, version; v1.4.2 .. v1.5.0's firmware reads none
 * of it: its own mark was 0x82); before it (no mark, or 0x82): v1.4 .. v1.5.0's, 128 B each (al_gen_t), read as the
 * nearest style of now with their seed (eng_alien.c al_cap_old). They live in the parts' COMB lines, not in project_t:
 * packed from them when the project was captured from the parts (proj_al_live), else copied from the store it was read
 * from (proj_al_at, proj_al_n), and put back by the restore */
static const uint8_t *proj_al_at;
static uint16_t proj_al_n;
static uint8_t proj_al_live, proj_al_v2;              /* (v2: 2 the 4-byte captures) */
static uint32_t proj_al_out(const project_t *q, uint8_t *b, uint32_t pos)   /* (v1.8.0: the old radio gone: none written) */
{
    (void)q; (void)b;
    return pos;
}
static uint32_t proj_al_in(const uint8_t *b, uint32_t pos, uint32_t room)   /* the blocks found, noted (not read) */
{
    uint32_t at, sz = 128u;
    if (pos + 5u <= room && b[pos] == 'A' && b[pos + 1u] == 'L' && (b[pos + 2u] == 0x82u || b[pos + 2u] == 0x83u)) {
        if (b[pos + 2u] == 0x83u) sz = 4u;
        pos += 5u;
    }
    proj_al_v2 = (uint8_t)(sz == 4u ? 2u : 1u);
    at = pos;
    while (pos + 5u <= room && b[pos] == 'A' && b[pos + 1u] == 'L' && b[pos + 2u] < NTRK) {
        uint32_t m = (uint32_t)b[pos + 3u] | (uint32_t)b[pos + 4u] << 8, c = 0;
        for (; m; m &= m - 1u) c++;
        if (pos + 5u + c * sz > room) break;
        pos += 5u + c * sz;
    }
    proj_al_at = b + at;
    proj_al_n = (uint16_t)(pos - at);
    return pos;
}
static void proj_al_restore(const project_t *q) { (void)q; }   /* (v1.8.0: the old radio's captures read past, dropped) */
/* (v1.7.0) ALIEN's captures: 'A' 'X', the version (1), the slots' mask (2 bytes), each capture (12 B) */
static uint32_t proj_xa_out(const project_t *q, uint8_t *b, uint32_t pos)
{
    uint32_t k, m = 0;
    for (k = 0; k < 16u; k++) { xa_cap_t c; memcpy(&c, q->xac + k * 12u, sizeof c); m |= (uint32_t)xa_valid(&c) << k; }   /* (a copy:
                                                         * xac is bytes, a capture's sid a word) */
    if (!m) return pos;
    if (b) { b[pos] = 'A'; b[pos + 1u] = 'X'; b[pos + 2u] = 1u; b[pos + 3u] = (uint8_t)m; b[pos + 4u] = (uint8_t)(m >> 8); }
    pos += 5u;
    for (k = 0; k < 16u; k++)
        if (m >> k & 1u) { if (b) memcpy(b + pos, q->xac + k * 12u, 12u); pos += 12u; }
    return pos;
}
static uint32_t proj_xh_out(const project_t *q, uint8_t *b, uint32_t pos)   /* (v1.9.0) RADIO's HARM, when FREE */
{
    if (!q->xah[0]) return pos;
    if (b) { b[pos] = 'A'; b[pos + 1u] = 'H'; b[pos + 2u] = 1u; b[pos + 3u] = q->xah[0]; }
    return pos + 4u;
}
static uint32_t proj_xa_in(project_t *q, const uint8_t *b, uint32_t pos, uint32_t room)
{
    uint32_t k, m, c = 0;
    if (pos + 5u > room || b[pos] != 'A' || b[pos + 1u] != 'X' || b[pos + 2u] != 1u) return pos;
    m = (uint32_t)b[pos + 3u] | (uint32_t)b[pos + 4u] << 8;
    for (k = m; k; k &= k - 1u) c++;
    if (pos + 5u + c * 12u > room) return pos;
    pos += 5u;
    for (k = 0; k < 16u; k++)
        if (m >> k & 1u) { memcpy(q->xac + k * 12u, b + pos, 12u); pos += 12u; }
    return pos;
}
static int proj_import(project_t *q, const void *b, int n)
{
    proj_sl_found = 0;
    proj_hc = 0;
    proj_al_live = 0; proj_al_at = 0; proj_al_n = 0; proj_al_v2 = 0;
    if (!proj_import_any(q, b, n) || !proj_engines_ok(q))
        return 0;
    if (!proj_sl_found) {
        proj_sl_migrate(q);
        q->sum = proj_sum(q);
    }
    proj_phys_gone(q);
    proj_func_in(q);
    if (!proj_hc)                                       /* (v1.4.4) HIVE's knobs of before: the strings' */
        proj_hive_in(q);
    return 1;
}
static int proj_import_any(project_t *q, const void *b, int n)
{
    if (n == PROJ_STORE_SIZE && ((const uint32_t *)b)[0] == PROJ_MAGIC)
        return proj_unpack_c(q, b);                     /* (JIANT 0.6: six tracks, packed) */
    /* (V10.7.13+, the owner: room for GEN's FORM MY LOOP) FUN7 .. FUNB, JIANT 0.1 .. 0.5's formats, are no longer read
     * (proj_old: one of them; proj_fetch says so) */
    if (n == (int)sizeof *q && proj_ok((const project_t *)b)) {
        memcpy(q, b, sizeof *q);
        proj_sl_found = 1;                              /* (today's own: its SLICER globals) */
        proj_hc = 1;                                    /* (.. its HIVE parts the body's) */
        return 1;
    }
    return 0;                                           /* (FUN1 .. FUN6, Felucca betas to 1.0.2: retired) */
}
/* a store of JIANT 0.1 .. 0.5 (FUN7 .. FUNB), no longer read */
static int proj_old(const void *b, int n) { uint32_t m = n >= 8 ? ((const uint32_t *)b)[0] : 0u; return m - PROJ_MAGIC_V7 <= PROJ_MAGIC_VB - PROJ_MAGIC_V7 && m - 0x46554E3Au > 6u; }

/* 12 stored name bytes -> d (PROJ_NAME_LEN + 1): up to the first 0, upper case; a byte outside 32..126 makes it
 * no name (a damaged tail never refuses the project) */
static uint32_t proj_name_get(char *d, const uint8_t *s)   /* its length */
{
    uint32_t i;
    for (i = 0; i < PROJ_NAME_LEN && s[i]; i++) {
        if (s[i] < 32u || s[i] > 126u) { i = 0; break; }
        d[i] = (char)(s[i] >= 'a' && s[i] <= 'z' ? s[i] - 32u : s[i]);
    }
    d[i] = 0;
    return i;
}

/* A stable serialized schema: first header retains FUN6's fields; at byte66
 * np, format flags, then four byte-param tracks and nine-byte steps; FUN8: the patches at PROJ_FM6_OFF (FUNB:
 * proj_unpack reads them all; JIANT 0.6 writes FUNC, below). */
/* (JIANT 0.6) FUNC: six tracks in FUNB's 3840 bytes (a flash object's payload, a section slot), packed. Bytes 0..67
 * as FUNB's (b[66] the parameters stored, np; b[67] the tracks: 6); then each track: engine, preset; a byte, 1 when its
 * FM6 patch follows (128 bytes: an FM6 track's, or one not the init patch); a map of its parameters that are not the
 * engine's default ((np + 7) / 8 bytes) and those alone (biased bytes, +64); a 64-bit map of its steps that are not
 * empty (step_clear's) and those alone, each: n | time << 3 | flags << 5 | X << 7; with X a byte x (bit 0 hit and
 * accent follow, bit 1 the chance follows, bit 2 RATCH bit 1, bit 3 all four notes); its n notes (4 with x's bit 3);
 * velocity | RATCH bit 0 << 7; hit, accent; chance. Then the chain, the motion's 4 header bytes and its records, (0.6.3) 'S' 'L' and the SLICER's globals. The tail at fixed places
 * from the end: the punch-in lane, the macros and the new globals (PROJC_PFX_OFF), the DRUM-X kit (PROJC_DX_OFF), the
 * name, the hash. A project too full to fit: proj_pack 0 and proj_full set (PART FULL) */
#define PROJC_DX_OFF (PROJ_NAME_OFF - PROJ_DX_SIZE)
#define PROJC_PFX_OFF (PROJC_DX_OFF - 48u)
#define PROJC_GX_OFF (PROJC_PFX_OFF + 37u)
#define PROJC_PMAP ((P_COUNT + 7u) / 8u)
/* (V10.7.6) b[65], 0 in every FUNC before: each track's P_TVEL (VEL, core.h) as stored. Without it the slot held
 * MUTATE's P_MCFG (0.9.9-seq2c .. V10.6; GENE's evolving parts 92) or VEL as V10.7.3 .. V10.7.5 saved it: it loads
 * 127, VEL 100 % (those three betas' VEL once lost; older firmware ignores the byte) */

#define PROJ_DT_MARK 'W'                                /* (V10.7.33) .. and DIST TYPE without CRUSH (proj_crush_mig) */
static uint8_t proj_full;                               /* the last proj_pack failed for room (not for a value) */
static uint8_t proj_why, proj_why_t;                    /* .. for a value: the check's digit, its track's (proj_pack) */
static __attribute__((noinline)) void proj_err(void)    /* proj_pack said no: why, on screen */
{
    static char m[] = "SAVE FORMAT ERROR 0 T0";
    if (proj_full) { ui_message("PART FULL"); return; }
    m[18] = (char)proj_why; m[20] = proj_why_t == ' ' ? 0 : 'T'; m[21] = (char)proj_why_t;
    ui_message(m);
}
static int proj_step_empty(const step_t *s)
{
    return !s->n && s->time == ST_REST && !s->flags && !s->vel && !s->hit && !s->acc && !s->probability && !s->comp &&
           !s->comp2 && !s->cwhen && !s->ctime && !step_lm_any(s) && !s->clen[0] && !s->clen[1] && !s->cnm[0] && !s->cnm[1];
}
/* (0.9.9-seq2d) components v2: x bit 7, four bytes after the lanes' modes: C1's and C2's LENGTH - 1, their N:M. Every step
 * with a component has it (so firmware before seq2d refuses the project, as any newer format); a step with a component
 * and no x bit 7 is a project before seq2d: its CP_* migrate as it loads (seq.c comp_migrate). proj_comp_legacy (the
 * tests): written as before seq2d, the step's comp bytes as they are */
static uint8_t proj_comp_legacy;
static int proj_step_v2(const step_t *s)
{
    return !proj_comp_legacy && (comp_any(s) || s->clen[0] || s->clen[1] || s->cnm[0] || s->cnm[1]);
}
static uint32_t proj_step_x(const step_t *s, uint32_t *nn)   /* its x byte (0: none), *nn the notes stored */
{
    uint32_t r = step_ratchet(s) - 1u, j, all = 0;
    for (j = s->n; j < 4u; j++)
        all |= s->note[j];
    *nn = all ? 4u : s->n;
    return (s->hit || s->acc ? 1u : 0u) | (s->probability ? 2u : 0u) | (r & 2u ? 4u : 0u) | (all ? 8u : 0u) |
           (s->comp ? 16u : 0u) |                       /* (0.6.39) a component: two bytes, its type and arguments */
           (s->comp2 || s->cwhen || s->ctime ? 32u : 0u) |   /* (0.6.82) the second, WHEN, DIV / LEN: four more */
           (step_lm_any(s) ? 64u : 0u) |                /* (0.8.5) the lanes' modes: three more (firmware before refuses) */
           (proj_step_v2(s) ? 128u : 0u);               /* (seq2d) components v2: four more */
}
static uint32_t proj_step_size(const step_t *s)
{
    uint32_t nn, x = proj_step_x(s, &nn);
    return 2u + nn + (x ? 1u + (x & 1u ? 2u : 0u) + (x & 2u ? 1u : 0u) + (x & 16u ? 2u : 0u) + (x & 32u ? 4u : 0u) +
                          (x & 64u ? 3u : 0u) + (x & 128u ? 4u : 0u) : 0u);
}
static int16_t proj_pdef(uint32_t engine, uint32_t i) { return param_store_def(engine, i); }
/* the bytes q takes as FUNC up to the tail (PROJC_PFX_OFF: the room); more than the room: PART FULL */
static int proj_fg_used(const project_t *q)            /* (0.6.52) a FUGUE head on: its block is written */
{
    uint32_t t, h;
    for (t = 0; t < NTRK; t++)
        for (h = 0; h < 3u; h++)
            if (q->fugue[t][h][0] & 15u)
                return 1;
    return 0;
}
static uint32_t proj_lyr_len(const char *s)            /* (0.8.5) a lyric's stored length: up to its 0, ASCII only */
{
    uint32_t n = 0;
    while (n < LYR_LEN - 1u && s[n] >= 32 && s[n] <= 126)
        n++;
    return n;
}
/* (0.9.1) the DJ FILTER's records (core.h MOT_DJF) among m's: FUNC keeps them apart, in a block after the others ('M' 'G':
 * their count, then the records), so firmware before 0.9.1, which refuses a record it does not know, loads the project
 * without them */
static uint32_t proj_djf_events(const motion_store_t *m)
{
    uint32_t i, n = 0;
    for (i = 0; i < m->count && i < MOTION_MAX; i++)
        n += MOTION_ID(&m->event[i]) == MOT_DJF;
    return n;
}
/* (0.9.1) MICRO's fine part (core.h SF_MFINE: the 64ths above the sixteenth cwhen holds): FUNC's block 'M' 'F' after the
 * others, a byte of the tracks it holds (bit t), then each of them: 64 steps x 2 bits (step i at byte i / 4, bits 2 (i %
 * 4)); only when a step has one. Firmware before 0.9.1 stops at the block: it plays such a step at the sixteenth below
 * (up to 3/64 of a step sooner), everything else as here; a project without the block: every MICRO its sixteenths x 4 */
static uint32_t proj_mf_tracks(const project_t *q)
{
    uint32_t t, i, m = 0;
    for (t = 0; t < NTRK; t++)
        for (i = 0; i < NSTEP; i++)
            if (q->t[t].step[i].flags & SF_MFINE)
                m |= 1u << t;
    return m;
}
static uint32_t proj_bits(uint32_t m)
{
    uint32_t n = 0;
    for (; m; m >>= 1)
        n += m & 1u;
    return n;
}
static const uint8_t PROJ_PSQ_DEF[PSQ_BYTES] = PSQ_DEF_BYTES;
static int proj_psq_used(const project_t *q) { return memcmp(q->psq, PROJ_PSQ_DEF, PSQ_BYTES) != 0; }   /* (BYTE) PUNCH SEQ's block */
static uint32_t proj_packed_size(const project_t *q)
{
    uint32_t n = (q->g[G_DRTIM] ? 3u : 0u) + 68u + sizeof q->chain + 4u + q->motion.count * sizeof q->motion.event[0] + 2u + G_SL_N, t, i;
    if (proj_djf_events(&q->motion))                    /* (0.9.1) the DJ FILTER's records: their block's head */
        n += 3u;
    if (proj_mf_tracks(q))                              /* (0.9.1) MICRO's 64ths: their block */
        n += 3u + 16u * proj_bits(proj_mf_tracks(q));
    n = proj_blk(0, n, 0, q->psq, PSQ_BYTES, (uint32_t)proj_psq_used(q));   /* (BYTE) PUNCH SEQ's */
    if (q->cmix)                                        /* (FM V10.8.36) CHORUS MIX */
        n += 3u;
    if (q->g[G_HPROG]) n += 6u;                         /* (BYTE) SCL > HARMONY */
    n = proj_blk(0, n, 0, q->vis, sizeof q->vis, (uint32_t)(q->vis[2] | q->vis[4]) != 0u);   /* (visgen) */
    n += 3u;                                            /* (FEEDBK) the kit's TONE: 'D' 'B' */
    if (q->dx_hands >> 4)                               /* (snd1) the kit's GLUE, when on */
        n += 3u;
    if (q->g[G_DDRV])                                   /* (snd2) the delay's DRIVE, when on */
        n += 3u;
    n += proj_tp(q, 0, 0, 0);                           /* (snd8) the master's TAPE, when on */
    n += proj_eq((project_t *)(uintptr_t)q, 0, 0, 0);   /* (p9) its EQ, when set */
    if (q->g[G_DMOD] != GP[G_DMOD].def)                 /* (0.6.86) the delay's MOD's, when not the default */
        n += 3u;
    if (q->g[G_DTYPE] || q->g[G_DPING])                 /* (0.6.90) its TYPE and PING-PONG's */
        n += 4u;
    if (q->g[G_PFXLEN] != 64 || q->g[G_PFXRES] != 1)    /* (0.6.99) the punch-in lane's LEN and RES, when not the default */
        n += 4u;
    n = proj_blk(0, n, 0, q->dx_snd, sizeof q->dx_snd, PB_ANY);   /* (0.6.48) the SENDs' block, when one is set */
    n = proj_blk(0, n, 0, q->dx_lay, sizeof q->dx_lay, PB_ANY);   /* (0.6.49) the LAYERs' */
    n += 2u + sizeof q->dw;                             /* (DRUM-W) the tables': always */
    n += 2u + 8u;                                       /* (JIANT BYTE) the formulas': always (a kit of all-oscillator
                                                         * lanes is a choice; absent reads as the floatbeat factory) */
    n = proj_blk(0, n, 0, q->mac_form, sizeof q->mac_form, proj_mf_tracks(q) ? 1u : PB_ANY);   /* (JIANT BYTE) the macros' equations' */
    n = proj_blk(0, n, 0, q->fugue, sizeof q->fugue, (uint32_t)proj_fg_used(q));   /* (0.6.52) FUGUE's */
    for (t = 0; t < NTRK; t++)                          /* (BYTE) DRONE CLAY's */
        if (q->clay[t][CL_ON] || q->clay[t][CL_OCT] == 1 || proj_any(q->clay_ln[t], sizeof q->clay_ln[t], 1u))
            n += 4u + CLAY_NF;
    for (t = 0; t < NTRK; t++)                          /* (0.8.5) the lyrics' */
        if (proj_lyr_len(q->lyr[t]))
            n += 4u + proj_lyr_len(q->lyr[t]);
    for (t = 0; t < NTRK; t++) {
        uint32_t e = q->t[t].engine < NENGINES ? q->t[t].engine : 0u;
        n += 3u + PROJC_PMAP + 8u;
        for (i = 0; i < P_COUNT; i++)
            n += q->t[t].p[i] != proj_pdef(e, i);
        for (i = 0; i < NSTEP; i++)
            n += proj_step_empty(&q->t[t].step[i]) ? 0u : proj_step_size(&q->t[t].step[i]);
    }
    for (t = 0; t < NTRK; t++)
        if (q->fit[t]) { n += 2u + NTRK; break; }
    n = proj_blk(0, n, 0, q->split, sizeof q->split, PB_ANY);
    n += 2u + 24u;                                      /* (v1.2b2: DRUM-X's lanes' 'D' 'Q' and 'D' 'U', zeros) */
    n += 10u + 2u + NTRK;
    n += proj_xm((project_t *)(uintptr_t)q, 0, 0, 0);   /* (V10.7.30) BALANCE, NOISE; (V10.7.33) CRUSH */
    n = proj_blk(0, n, 0, q->ott, sizeof q->ott, proj_ott_on(q));   /* (BYTE ott) */
    n = proj_blk(0, n, 0, q->gt, sizeof q->gt, PB_ANY) + 2u;   /* (v1.1b7) GATE; (v1.1b9) 'H' 'V' */
    n = proj_blk(0, n, 0, q->fsp, sizeof q->fsp, PB_ANY);   /* (v1.1b12 speed) */
    n = proj_blk(0, n, 0, q->clay_ln, sizeof q->clay_ln, PB_ANY);   /* (v1.2) DRONE CLAY's lines */
    n = proj_blk(0, n, 0, q->wtid, sizeof q->wtid, PB_ANY);   /* (v1.3b5) the user wavetables' ids */
    n = proj_blk(0, n, 0, q->life, sizeof q->life, PB_ANY);   /* (v1.3b6) LIFE's */
    n = proj_blk(0, n, 0, q->dwy, sizeof q->dwy, PB_ANY);   /* (v1.4b2) the SNARE's layer */
    n = proj_blk(0, n, 0, q->dwk, sizeof q->dwk, PB_ANY);   /* (v14g) the KICK's */
    n = proj_blk(0, n, 0, q->ddp, sizeof q->ddp, PB_ANY);   /* (v14g) the parts' DUCK depths */
    n = proj_blk(0, n, 0, q->dwc, sizeof q->dwc, PB_ANY);   /* (v14h) CURVE */
    n = proj_blk(0, n, 0, q->ge, sizeof q->ge, PB_ANY) + 2u;   /* (FM V10.8.89) GLOBAL ENVELOPE's; (v1.4.4) 'H' 'C' */
    n = proj_blk(0, n, 0, q->arp, sizeof q->arp, PB_ANY);   /* (v1.5.0) the ARP's */
    return proj_blk(0, proj_xh_out(q, 0, proj_xa_out(q, 0, proj_al_out(q, 0, n))), 0, q->xam, sizeof q->xam, PB_ANY);   /* (v1.4a1)
                                                         * RADIO's captures; (v1.7.0) ALIEN's; (v1.9.9) its pads' MODS;
                                                         * (v1.9.0) its HARM, the last */
}
static int proj_split_ok(const uint8_t *s)
{
    return s[0] <= 1u && s[1] <= 26u && s[2] < NTRK && s[3] < NTRK &&
        (uint32_t)((int8_t)s[4]+4) <= 8u && (uint32_t)((int8_t)s[5]+4) <= 8u && s[6] < 16u && s[7] < 128u;
}
static int proj_pack(project_store_t *out, const project_t *q)
{
    uint8_t *b = out->raw; uint32_t pos = 68u, t, i, al_in = 0; uint32_t magic = PROJ_MAGIC, size = PROJ_STORE_SIZE, sum;
    proj_full = 0;
    proj_why = '1';                                     /* (V10.7.19) which check refused it, said after SAVE FORMAT ERROR:
                                                         * 1 KEY SPLIT, 2 FIT / engine, 3 an FM6 patch, 4 a parameter,
                                                         * 5 a step, 6 a step's COMP, 7 the song's rows, 8 MOTION, 9 the kit;
                                                         * the track's number after 2..6 */
    if (!proj_split_ok(q->split)) return 0;
    for (t = 0; t < NTRK; t++) {                        /* the values first: out untouched when one is wrong */
        proj_why_t = (uint8_t)('1' + t);
        proj_why = '2';
        if ((q->fit[t] & 127u) > 64u || q->t[t].engine >= NENGINES) return 0;
        proj_why = '4';                                 /* ('3', an FM6 patch: none held since v1.4.4) */
        for (i = 0; i < P_COUNT; i++)
            if (q->t[t].p[i] < -128 || q->t[t].p[i] > 127) return 0;   /* (v1.1b2: -128, a matrix AMT's -200 %) */
        for (i = 0; i < NSTEP; i++) {
            const step_t *s = &q->t[t].step[i];
            proj_why = '5';
            if (s->n > 4u || s->time > ST_REST || (s->flags & ~(3u | SF_RATCH | SF_MFINE)) || s->probability > 101u ||
                CT_DIV(s) >= CT_NDIV || s->ctime > 127u) return 0;
            proj_why = '6';
            if (proj_comp_legacy ? s->comp >= CP_N || s->comp2 >= CP_N :
                CO_ACT(s->comp) >= CA_N || CO_COND(s->comp) >= CC_N || CO_ACT(s->comp2) >= CA_N ||
                CO_COND(s->comp2) >= CC_N || s->clen[0] >= CL_MAX || s->clen[1] >= CL_MAX) return 0;
        }
    }
    proj_why_t = ' ';
    proj_why = '7';
    if (!chain_valid(&q->chain)) return 0;
    proj_why = '8';
    if (!motion_valid(&q->motion) || P_COUNT > 127u) return 0;
    proj_why = '9';
    if (!dx_kit_ok(q->dx)) return 0;
    if (proj_packed_size(q) > PROJC_PFX_OFF) { proj_full = 1; return 0; }
    if (!proj_al_live && proj_al_n && proj_al_at >= b && proj_al_at < b + sizeof *out) {
        /* (v1.4.2) the captures read from out itself (a Studio backup restored, a project renamed: proj_import of the
         * same buffer): staged at the end of the room before PROJC_PFX_OFF, where nothing before them is written (the
         * size checked above), not cleared, then moved down into place by proj_al_out (was: cleared first, saved as
         * zeros, and the blocks after them lost at the next load). No RAM aside, no memmove (byte by byte, from the top) */
        uint8_t *d = b + PROJC_PFX_OFF - proj_al_n;
        if (d > proj_al_at)
            for (i = proj_al_n; i--; ) d[i] = proj_al_at[i];
        else
            for (i = 0; i < proj_al_n; i++) d[i] = proj_al_at[i];
        proj_al_at = d;
        al_in = 1;
    }
    if (al_in) {
        memset(b, 0, PROJC_PFX_OFF - proj_al_n);
        memset(b + PROJC_PFX_OFF, 0, sizeof *out - PROJC_PFX_OFF);
    } else
        memset(out, 0, sizeof *out);
    memcpy(b, &magic, 4); memcpy(b + 4, &size, 4);
    memcpy(b + 8, q->g, G_NSTORE * 2u); b[62] = q->sel; b[63] = q->parts; b[64] = q->phys; b[66] = P_COUNT;
    b[67] = NTRK; b[65] = PROJ_DT_MARK;
    for (t = 0; t < NTRK; t++) {
        uint32_t e = q->t[t].engine, map;
        b[pos++] = (uint8_t)e; b[pos++] = q->t[t].preset; b[pos++] = 0u;   /* (no FM6 patch: FM6 retired) */
        map = pos;
        pos += PROJC_PMAP;
        for (i = 0; i < P_COUNT; i++)
            if (q->t[t].p[i] != proj_pdef(e, i)) {
                b[map + i / 8u] |= (uint8_t)(1u << (i & 7u));
                b[pos++] = (uint8_t)(q->t[t].p[i] + 64);
            }
        map = pos;
        pos += 8u;                                      /* (the steps' map, filled below) */
        for (i = 0; i < NSTEP; i++) {
            const step_t *s = &q->t[t].step[i];
            uint32_t r = step_ratchet(s) - 1u, nn, x, j;   /* (what proj_unpack_c checks, so a saved project always
                                                         * loads: notes and velocity 0..127, accents only on hits) */
            if (proj_step_empty(s))
                continue;
            x = proj_step_x(s, &nn);
            b[map + i / 8u] |= (uint8_t)(1u << (i & 7u));
            b[pos++] = (uint8_t)(s->n | s->time << 3 | (s->flags & 3u) << 5 | (x ? 128u : 0u));
            if (x)
                b[pos++] = (uint8_t)x;
            for (j = 0; j < nn; j++)
                b[pos++] = s->note[j] > 127u ? 127u : s->note[j];
            b[pos++] = (uint8_t)((s->vel > 127u ? 127u : s->vel) | (r & 1u) << 7);
            if (x & 1u) { b[pos++] = s->hit; b[pos++] = s->acc & s->hit; }
            if (x & 2u) b[pos++] = s->probability;
            if (x & 16u) { b[pos++] = s->comp; b[pos++] = s->carg; }
            if (x & 32u) { b[pos++] = s->comp2; b[pos++] = s->carg2; b[pos++] = s->cwhen; b[pos++] = s->ctime; }
            if (x & 64u) { b[pos++] = s->lm[0]; b[pos++] = s->lm[1]; b[pos++] = s->lm[2]; }
            if (x & 128u) { b[pos++] = s->clen[0]; b[pos++] = s->clen[1]; b[pos++] = s->cnm[0]; b[pos++] = s->cnm[1]; }
        }
    }
    memcpy(b + pos, &q->chain, sizeof q->chain); pos += sizeof q->chain;
    {   /* the motion: its head (the count without the DJ FILTER's records), the others in order */
        uint32_t nd = proj_djf_events(&q->motion);
        memcpy(b + pos, &q->motion, 4u);
        b[pos] = (uint8_t)(q->motion.count - nd);
        pos += 4u;
        for (i = 0; i < q->motion.count; i++)
            if (MOTION_ID(&q->motion.event[i]) != MOT_DJF) {
                memcpy(b + pos, &q->motion.event[i], sizeof q->motion.event[0]);
                pos += sizeof q->motion.event[0];
            }
    }
    b[pos++] = 'S'; b[pos++] = 'L';                     /* (0.6.3) the SLICER's globals (biased bytes) */
    for (i = 0; i < G_SL_N; i++)
        b[pos++] = (uint8_t)(clamp(q->g[G_SLMODE + i], -64, 127) + 64);
    pos = proj_blk(b, pos, PB('D', 'S'), q->dx_snd, sizeof q->dx_snd, PB_ANY);   /* (0.6.48) the kit's SENDs, when one is set */
    pos = proj_blk(b, pos, PB('D', 'L'), q->dx_lay, sizeof q->dx_lay, PB_ANY);   /* (0.6.49) its LAYERs and FEEDBKs */
    pos = proj_blk(b, pos, PB('D', 'F'), PROJ_Z, 8u, 1u);   /* (JIANT BYTE) its formula lanes: (v1.2b2) none since DRUM-W,
                                                         * zeros for the firmware before (it reads on past them) */
    pos = proj_blk(b, pos, PB('D', 'W'), q->dw, sizeof q->dw, 1u);   /* (DRUM-W) its tables */
    pos = proj_blk(b, pos, PB('M', 'F'), q->mac_form, sizeof q->mac_form, proj_mf_tracks(q) ? 1u : PB_ANY);   /* (JIANT BYTE) the
                                                         * macros' equations; (v1.6.0) always with MICRO's 64ths: theirs is
                                                         * 'M' 'F' too, and the reader took it for this one when the blocks
                                                         * between them were all left out (the rest of the project lost) */
    pos = proj_blk(b, pos, PB('F', 'G'), q->fugue, sizeof q->fugue, (uint32_t)proj_fg_used(q));   /* (0.6.52) FUGUE's heads */
    if (q->g[G_DMOD] != GP[G_DMOD].def) {               /* (0.6.86) the delay's MOD (biased), when not the default */
        b[pos++] = 'D'; b[pos++] = 'M';
        b[pos++] = (uint8_t)(clamp(q->g[G_DMOD], 0, 127) + 64);
    }
    if (q->g[G_DTYPE] || q->g[G_DPING]) {               /* (0.6.90) the delay's TYPE, PING-PONG */
        b[pos++] = 'D'; b[pos++] = 'T';
        b[pos++] = (uint8_t)clamp(q->g[G_DTYPE], 0, 1); b[pos++] = (uint8_t)clamp(q->g[G_DPING], 0, 1);
    }
    if (q->g[G_PFXLEN] != 64 || q->g[G_PFXRES] != 1) {  /* (0.6.99) the punch-in lane's LEN (1..64) and RES */
        b[pos++] = 'P'; b[pos++] = 'X';
        b[pos++] = (uint8_t)clamp(q->g[G_PFXLEN], 1, 64); b[pos++] = (uint8_t)clamp(q->g[G_PFXRES], 0, 2);
    }
    for (t = 0; t < NTRK; t++) {                        /* (0.8.5) VOICE's lyrics, last: older firmware stops before */
        uint32_t n = proj_lyr_len(q->lyr[t]);
        if (!n)
            continue;
        b[pos++] = 'L'; b[pos++] = 'Y'; b[pos++] = (uint8_t)t; b[pos++] = (uint8_t)n;
        memcpy(b + pos, q->lyr[t], n);
        pos += n;
    }
    if (proj_djf_events(&q->motion)) {                  /* (0.9.1) the DJ FILTER's records, after the lyrics: firmware
                                                         * before stops reading at the block, the rest loads */
        b[pos++] = 'M'; b[pos++] = 'G'; b[pos++] = (uint8_t)proj_djf_events(&q->motion);
        for (i = 0; i < q->motion.count; i++)
            if (MOTION_ID(&q->motion.event[i]) == MOT_DJF) {
                memcpy(b + pos, &q->motion.event[i], sizeof q->motion.event[0]);
                pos += sizeof q->motion.event[0];
            }
    }
    if (proj_mf_tracks(q)) {                            /* (0.9.1) MICRO's 64ths, last */
        uint32_t m = proj_mf_tracks(q);
        b[pos++] = 'M'; b[pos++] = 'F'; b[pos++] = (uint8_t)m;
        for (t = 0; t < NTRK; t++) {
            if (!((m >> t) & 1u))
                continue;
            for (i = 0; i < NSTEP; i++)
                b[pos + i / 4u] |= (uint8_t)(((q->t[t].step[i].flags & SF_MFINE) >> SF_MFINE_SH) << (2u * (i & 3u)));
            pos += 16u;
        }
    }
    if (q->dx_hands >> 4) {                             /* (0.9.9-snd1) the kit's GLUE, when on (after the lane: seq2h
                                                         * stops at it, the rest loads; a project without it as before) */
        b[pos++] = 'D'; b[pos++] = 'G'; b[pos++] = (uint8_t)(q->dx_hands >> 4);
    }
    if (q->g[G_DDRV]) {                                 /* (0.9.9-snd2) the delay's DRIVE, when on (after GLUE's: snd1 stops
                                                         * at it, the rest loads) */
        b[pos++] = 'D'; b[pos++] = 'D'; b[pos++] = (uint8_t)clamp(q->g[G_DDRV], 0, 100);
    }
    pos += proj_tp(q, b, pos, 0);                       /* (0.9.9-snd8) the master's TAPE, when on (after DRIVE's) */
    pos += proj_eq((project_t *)(uintptr_t)q, b, pos, 0);
    if (q->g[G_DRTIM]) {                                /* (V10.49) the delay's R TIME, when set (the last: before, it stops here) */
        b[pos++] = 'D'; b[pos++] = 'R'; b[pos++] = (uint8_t)clamp(q->g[G_DRTIM], 0, 6);
    }
    for (t = 0; t < NTRK && !q->fit[t]; t++) {}
    if (t < NTRK) {
        b[pos++] = 'R'; b[pos++] = 'F';
        for (t = 0; t < NTRK; t++) b[pos++] = fit_valid(q->fit[t]);
    }
    pos = proj_blk(b, pos, PB('K', 'S'), q->split, sizeof q->split, PB_ANY);
    pos += proj_xm((project_t *)(uintptr_t)q, b, pos, 0);   /* (V10.7.30) BALANCE, NOISE (firmware before: the last);
                                                         * (V10.7.33) CRUSH after them */
    pos = proj_blk(b, pos, PB('D', 'Q'), PROJ_Z, 24u, 1u);   /* (v1.2b2: DRUM-X's lanes' modifiers and texts, none) */
    pos = proj_blk(b, pos, PB('D', 'U'), PROJ_Z, 8u, 1u);
    b[pos++] = 'V'; b[pos++] = 'L';
    for (i=0;i<NTRK;i++) b[pos++] = (uint8_t)clamp(q->voice_limit[i] ? q->voice_limit[i] : NVOICE,1,NVOICE);
    for (t = 0; t < NTRK; t++)                          /* (BYTE) DRONE CLAY, a track ON: after VL (before it, the reading
                                                         * stops), its count of settings with it (a later one reads what it
                                                         * knows; v1.2: its lines 'C' 'K', the last) */
        if (q->clay[t][CL_ON] || q->clay[t][CL_OCT] == 1 || proj_any(q->clay_ln[t], sizeof q->clay_ln[t], 1u)) {
            b[pos++] = 'C'; b[pos++] = 'L'; b[pos++] = (uint8_t)t; b[pos++] = (uint8_t)CLAY_NF;
            memcpy(b + pos, q->clay[t], CLAY_NF);
            pos += CLAY_NF;
        }
    pos = proj_blk(b, pos, PB('P', 'Q'), q->psq, PSQ_BYTES, (uint32_t)proj_psq_used(q));   /* (BYTE) PUNCH SEQ, after the CY
                                                         * blocks (before it, the reading stops: an older firmware loads the
                                                         * rest without it) */
    if (q->cmix) {                                      /* (FM V10.8.36) CHORUS MIX, the last (an older firmware stops
                                                         * before it) */
        b[pos++] = 'C'; b[pos++] = 'M'; b[pos++] = q->cmix;
    }
    /* (v1.4.4 cleanup: FUNC's 'F' 'P' and 'F' 'M' blocks were here, after CM: retired, never written) */
    if (q->g[G_HPROG]) {                                /* (BYTE, FM V10.7.66) SCL > HARMONY, on: after MOTION (an older
                                                         * firmware stops before it; without it, OFF) */
        b[pos++] = 'H'; b[pos++] = 'M';
        for (i = 0; i < 4u; i++) b[pos++] = (uint8_t)clamp(q->g[G_HPROG + i], 0, 127);
    }
    /* (v1.4.4 cleanup: FUNC's 'F' 'X' was here: never written) */
    pos = proj_blk(b, pos, PB('V', 'S'), q->vis, sizeof q->vis, (uint32_t)(q->vis[2] | q->vis[4]) != 0u);   /* (visgen) HOME >
                                                         * VIS's song, after it */
    b[pos++] = 'D'; b[pos++] = 'B'; b[pos++] = (uint8_t)(clamp(q->dwt, -64, 63) + 64);   /* (FEEDBK) the kit's TONE, after
                                                         * them, always (an older firmware stops before it) */
    pos = proj_blk(b, pos, PB('O', 'T'), q->ott, sizeof q->ott, proj_ott_on(q));   /* (BYTE ott) the tracks' OTT, after it
                                                         * (an older firmware stops before it) */
    pos = proj_blk(b, pos, PB('G', 'T'), q->gt, sizeof q->gt, PB_ANY);   /* (v1.1b7) FX > GATE, after it (an older
                                                         * firmware stops before it: both off there) */
    b[pos++] = 'H'; b[pos++] = 'V';                     /* (v1.1b9) HIVE's knobs the redesign's, always, after them (none:
                                                         * a project of before, its HIVE parts converted: eng_hive.c hv_migrate) */
    pos = proj_blk(b, pos, PB('F', 'S'), q->fsp, sizeof q->fsp, PB_ANY);   /* (v1.1b12 speed) FUNC's SPEED, after it */
    pos = proj_blk(b, pos, PB('C', 'K'), q->clay_ln, sizeof q->clay_ln, PB_ANY);   /* (v1.2) DRONE CLAY's lines, after it (an
                                                         * older firmware stops before it) */
    pos = proj_blk(b, pos, PB('W', 'T'), q->wtid, sizeof q->wtid, PB_ANY);   /* (v1.3b5) the user wavetables' ids, after it
                                                         * (an older firmware stops before it) */
    pos = proj_blk(b, pos, PB('L', 'F'), q->life, sizeof q->life, PB_ANY);   /* (v1.3b6) LIFE, JIANT FM's (params.c life_v
                                                         * less its defaults), when one is not its default (an older
                                                         * firmware stops before it: LIFE off there) */
    pos = proj_blk(b, pos, PB('D', 'Y'), q->dwy, sizeof q->dwy, PB_ANY);   /* (v1.4b2) DRUM-W's SNARE layer */
    pos = proj_blk(b, pos, PB('D', 'K'), q->dwk, sizeof q->dwk, PB_ANY);   /* (v14g) its KICK's CLICK DRIVE */
    pos = proj_blk(b, pos, PB('D', 'P'), q->ddp, sizeof q->ddp, PB_ANY);   /* (v14g) the parts' DUCK depths */
    pos = proj_blk(b, pos, PB('D', 'C'), q->dwc, sizeof q->dwc, PB_ANY);   /* (v14h) CURVE */
    pos = proj_blk(b, pos, PB('D', 'N'), q->dwtn, sizeof q->dwtn, PB_ANY);   /* (v1.9.7) the pads' TONE */
    pos = proj_blk(b, pos, PB('D', 'H'), q->dwfl, sizeof q->dwfl, PB_ANY);   /* (v1.9.7) .. their FLAM */
    pos = proj_blk(b, pos, PB('G', 'E'), q->ge, sizeof q->ge, PB_ANY);   /* (FM V10.8.89) GLOBAL ENVELOPE, when a knob is off
                                                         * its middle (an older firmware stops before it: OFF) */
    b[pos++] = 'H'; b[pos++] = 'C';                     /* (v1.4.4) HIVE's knobs the body's, always (none: a project of
                                                         * before, its HIVE parts the strings: proj_hive_in) */
    pos = proj_blk(b, pos, PB('A', 'P'), q->arp, sizeof q->arp, PB_ANY);   /* (v1.5.0) the ARP's new settings, when one is
                                                         * set (an older firmware stops before it) */
    pos = proj_al_out(q, b, pos);                       /* (v1.4a1) ALIEN's captures; (v1.6.0) the last, where a firmware
                                                         * before reads none of them (v1.5.0 read them after 'L' 'F') */
    pos = proj_xa_out(q, b, pos);                       /* (v1.7.0) ALIEN's (the sampler's) captures, after them */
    pos = proj_xh_out(q, b, pos);                       /* (v1.9.0) RADIO's HARM, when FREE */
    pos = proj_blk(b, pos, PB('A', 'M'), q->xam, sizeof q->xam, PB_ANY);   /* (v1.9.9) its pads' MODS, when one is set: the last */
    if (al_in) {                                        /* (v1.4.2) staged in out: now in place, the stage's rest cleared */
        proj_al_at = b + pos - proj_al_n;
        memset(b + pos, 0, PROJC_PFX_OFF - pos);
    }
    memcpy(b + PROJC_PFX_OFF, q->pfx_lane, sizeof q->pfx_lane);
    b[PROJC_PFX_OFF + sizeof q->pfx_lane] = q->pfx_ltgt > 2u ? 0u : q->pfx_ltgt;
    for (i = 0; i < 4u; i++)
        b[PROJC_PFX_OFF + sizeof q->pfx_lane + 1u + i] = q->macro[i] & 127u;
    b[PROJC_GX_OFF] = 3u;                               /* the new globals (biased bytes, as FUNB's) */
    for (i = G_NSTORE; i < G_GX_END; i++)
        b[PROJC_GX_OFF + 1u + i - G_NSTORE] = (uint8_t)(clamp(q->g[i], -64, 127) + 64);
    memcpy(b + PROJC_DX_OFF, q->dx, sizeof q->dx);
    b[PROJC_DX_OFF + sizeof q->dx] = (uint8_t)((q->dx_mute & DXG_ALL) | (q->dx_hands & 15u) << 4);   /* (0.7.9: HANDS) */
    b[PROJC_DX_OFF + sizeof q->dx + 1u] = (uint8_t)(q->dx_mute >> 8);
    b[PROJC_DX_OFF + sizeof q->dx + 2u] = 4u;           /* (FUNB's marker 4: the values as today's) */
    memcpy(b + PROJC_DX_OFF + sizeof q->dx + 3u, q->dx_mot, sizeof q->dx_mot);
    b[PROJC_DX_OFF + sizeof q->dx + 7u] = q->dx_tone;   /* (0.6.36) TONE: 0 before it (off) */
    {   /* the name (0-padded; stops at the first 0) */
        char n[PROJ_NAME_LEN + 1u];
        memcpy(b + PROJ_NAME_OFF, n, proj_name_get(n, (const uint8_t *)q->name));
    }
    sum = proj_hash(b, PROJ_STORE_SIZE - 4u); memcpy(b + PROJ_STORE_SIZE - 4u, &sum, 4);
    return 1;
}
#ifdef PROJ_FUNB_WRITER
/* (tests only) the first PROJ_LT tracks of q as FUNB, as JIANT 0.2 .. 0.5 wrote it: the older formats' imports are
 * tested from it */
static int proj_pack_vb(project_store_t *out, const project_t *q)
{
    uint8_t *b = out->raw; uint32_t pos = 68u, t, i; uint32_t magic = PROJ_MAGIC_VB, size = PROJ_STORE_SIZE, sum;
    if (!chain_valid(&q->chain) || !motion_valid(&q->motion) || P_COUNT > 127u) return 0;
    memset(out, 0, sizeof *out); memcpy(b, &magic, 4); memcpy(b + 4, &size, 4);
    memcpy(b + 8, q->g, G_NSTORE * 2u); b[62] = q->sel; b[63] = q->parts; b[64] = q->phys; b[66] = P_COUNT;
    for (t = 0; t < PROJ_LT; t++) {
        for (i = 0; i < P_COUNT; i++) {
            if (q->t[t].p[i] < -128 || q->t[t].p[i] > 127) return 0;   /* (v1.1b2: -128, a matrix AMT's -200 %) */
            b[pos++] = (uint8_t)(q->t[t].p[i] + 64);
        }
        b[pos++] = q->t[t].engine; b[pos++] = q->t[t].preset;
        for (i = 0; i < NSTEP; i++) {
            const step_t *s = &q->t[t].step[i];
            uint32_t r = step_ratchet(s) - 1u;          /* RATCH: bit 7 of the velocity and chance bytes (see the top) */
            if (s->n > 4u || s->time > ST_REST || (s->flags & ~(3u | SF_RATCH)) || s->probability > 101u) return 0;
            for (uint32_t j = 0; j < 4u; j++)           /* what proj_unpack checks, so a saved project always loads: */
                b[pos++] = s->note[j] > 127u ? 127u : s->note[j];   /* notes and velocity 0..127, accents */
            b[pos++] = (uint8_t)(s->n | s->time << 3 | (s->flags & 3u) << 5);   /* only on hits */
            b[pos++] = (uint8_t)((s->vel > 127u ? 127u : s->vel) | (r & 1u) << 7); b[pos++] = s->hit;
            b[pos++] = s->acc & s->hit;
            b[pos++] = (uint8_t)(s->probability | (r >> 1) << 7);
        }
    }
    if (pos + sizeof q->chain + sizeof q->motion > PROJ_DX_OFF || !dx_kit_ok(q->dx)) return 0;
    memcpy(b + pos, &q->chain, sizeof q->chain); pos += sizeof q->chain;
    memcpy(b + pos, &q->motion, sizeof q->motion);
    memcpy(b + PROJ_PFX_OFF, q->pfx_lane, sizeof q->pfx_lane);
    b[PROJ_PFX_OFF + sizeof q->pfx_lane] = q->pfx_ltgt > 2u ? 0u : q->pfx_ltgt;
    for (i = 0; i < 4u; i++)
        b[PROJ_PFX_OFF + sizeof q->pfx_lane + 1u + i] = q->macro[i] & 127u;
    b[PROJ_GX_OFF] = 3u;                                /* the new globals (biased bytes, as the parameters; 1: the
                                                         * first five, G_DHPF .. G_RPRE; 2: nine, to G_DSPRY; 3: ten, G_STRN) */
    for (i = G_NSTORE; i < G_GX_END; i++)
        b[PROJ_GX_OFF + 1u + i - G_NSTORE] = (uint8_t)(clamp(q->g[i], -64, 127) + 64);
    memcpy(b + PROJ_DX_OFF, q->dx, sizeof q->dx);
    b[PROJ_DX_OFF + sizeof q->dx] = (uint8_t)((q->dx_mute & DXG_ALL) | (q->dx_hands & 15u) << 4);   /* (0.7.9: HANDS) */
    b[PROJ_DX_OFF + sizeof q->dx + 1u] = (uint8_t)(q->dx_mute >> 8);
    b[PROJ_DX_OFF + sizeof q->dx + 2u] = 4u;                    /* 1 SHIFT: OFS / PIT where the chord keys were; 2 DRUM's E5 FM;
                                                                 * 4 (0.5.4) LOFI BYTE / FLOAT's MOTN, GRIT / DCY;
                                                                 * 3 (0.4) LOFI's and ANALOG's new E values (core.h sound_v04) */
    memcpy(b + PROJ_DX_OFF + sizeof q->dx + 3u, q->dx_mot, sizeof q->dx_mot);   /* (0.5.1) X-MOD: 0 before it (off) */
    b[PROJ_DX_OFF + sizeof q->dx + 7u] = q->dx_tone;
                                                        /* (PROJ_FM6_OFF: the FM6 patches, zeros: FM6 retired) */
    {   /* the name (0-padded; stops at the first 0) */
        char n[PROJ_NAME_LEN + 1u];
        memcpy(b + PROJ_NAME_OFF, n, proj_name_get(n, (const uint8_t *)q->name));
    }
    sum = proj_hash(b, PROJ_STORE_SIZE - 4u); memcpy(b + PROJ_STORE_SIZE - 4u, &sum, 4);
    return 1;
}
#endif
/* a FUNC store (3840 bytes) -> q; 0 = not one (its hash, a value out of range, a length past its room) */
static int proj_unpack_c(project_t *q, const uint8_t *b)
{
    uint32_t pos = 68u, t, i, size, sum, np = b[66], nt = b[67], room = PROJC_PFX_OFF, glue = 0, dbf = 0, hvm = 0;
    memcpy(&size, b + 4, 4); memcpy(&sum, b + PROJ_STORE_SIZE - 4u, 4);
    if (size != PROJ_STORE_SIZE || sum != proj_hash(b, PROJ_STORE_SIZE - 4u) || np < 8u || np > P_COUNT || !nt || nt > NTRK)
        return 0;
    memset(q, 0, sizeof *q); q->magic = PROJ_MAGIC; q->size = sizeof *q;
    memcpy(q->g, b + 8, G_NSTORE * 2u); q->sel = b[62];
    for (i = G_NSTORE; i < G_COUNT; i++) {
        uint32_t gm = b[PROJC_GX_OFF];
        q->g[i] = gm && gm <= 3u && i < G_NSTORE + (gm == 1u ? 5u : gm == 2u ? 9u : 10u)
                      ? (int16_t)clamp((int32_t)b[PROJC_GX_OFF + 1u + i - G_NSTORE] - 64, GP[i].min, GP[i].max) : GP[i].def;
    }
    q->parts = b[63]; q->phys = b[64];
    for (t = 0; t < nt; t++) {
        int16_t values[P_COUNT], def[P_COUNT];
        uint32_t map, e, nc = np - 8u, pm = (np + 7u) / 8u;
        if (pos + 3u > room) return 0;
        q->t[t].engine = (uint8_t)(e = b[pos++]); q->t[t].preset = b[pos++];
        if (e >= NENGINES || b[pos] > 1u) return 0;
        if (b[pos++]) {                                 /* an FM6 patch (FM6 retired): read past */
            if (pos + FM6_PACKED > room) return 0;
            pos += FM6_PACKED;
        }
        for (i = 0; i < P_COUNT; i++) def[i] = proj_pdef(e, i);
        map = pos;
        pos += pm;
        if (pos > room) return 0;
        for (i = 0; i < np; i++) {                      /* (an older np: params_by_count's places, their defaults) */
            if (!((b[map + i / 8u] >> (i & 7u)) & 1u)) {
                values[i] = def[i < nc ? i : P_E0 + i - nc];
                continue;
            }
            if (pos >= room) return 0;
            values[i] = (int8_t)(b[pos++] - 64);        /* (v1.1b2, JIANT FM V10.8.51's: 192..255 are -128..-65, a matrix
                                                         * AMT's; every file of before has 0..191: as it was) */
        }
        params_by_count(q->t[t].p, values, np, def);
        if (pos + 8u > room) return 0;
        map = pos;
        pos += 8u;
        for (i = 0; i < NSTEP; i++) {
            step_t *s = &q->t[t].step[i]; uint32_t meta, x = 0, nn, j, r;
            if (!((b[map + i / 8u] >> (i & 7u)) & 1u)) {
                s->time = ST_REST;                      /* (an empty step: step_clear's) */
                continue;
            }
            if (pos + 1u > room) return 0;
            meta = b[pos++];
            s->n = meta & 7u; s->time = (meta >> 3) & 3u; s->flags = (meta >> 5) & 3u;
            if (s->n > 4u || s->time > ST_REST) return 0;
            nn = s->n;
            if (meta & 128u) {
                if (pos + 1u > room) return 0;
                x = b[pos++];
                if (!x) return 0;
                if (x & 8u) nn = 4u;
            }
            if (pos + nn + 1u > room) return 0;
            for (j = 0; j < nn; j++)
                if ((s->note[j] = b[pos++]) > 127u) return 0;
            s->vel = b[pos] & 127u; r = b[pos++] >> 7;
            if (x & 1u) {
                if (pos + 2u > room) return 0;
                s->hit = b[pos++]; s->acc = b[pos++];
                if (s->acc & ~s->hit) return 0;
            }
            if (x & 2u) {
                if (pos + 1u > room || (s->probability = b[pos++]) > 101u || !s->probability) return 0;
            }
            s->comp = s->carg = 0;
            if (x & 16u) {                              /* (0.6.39) a component (seq2d: v2 with x bit 7, else a CP_*) */
                if (pos + 2u > room || !(s->comp = b[pos++]) ||
                    (x & 128u ? CO_ACT(s->comp) >= CA_N || CO_COND(s->comp) >= CC_N : s->comp >= CP_N)) return 0;
                s->carg = b[pos++];
            }
            s->comp2 = s->carg2 = s->cwhen = s->ctime = 0;
            if (x & 32u) {                              /* (0.6.82) the second component, WHEN, DIV and LEN */
                if (pos + 4u > room) return 0;
                s->comp2 = b[pos++];
                if (x & 128u ? CO_ACT(s->comp2) >= CA_N || CO_COND(s->comp2) >= CC_N : s->comp2 >= CP_N) return 0;
                s->carg2 = b[pos++]; s->cwhen = b[pos++]; s->ctime = b[pos++];
                if (CT_DIV(s) >= CT_NDIV || s->ctime > 127u) return 0;
            }
            s->lm[0] = s->lm[1] = s->lm[2] = 0;
            if (x & 64u) {                              /* (0.8.5) the lanes' modes (p1: a 7, LM_ONCE, kept as it is) */
                if (pos + 3u > room) return 0;
                s->lm[0] = b[pos++]; s->lm[1] = b[pos++]; s->lm[2] = b[pos++];
            }
            s->clen[0] = s->clen[1] = s->cnm[0] = s->cnm[1] = 0;
            if (x & 128u) {                             /* (seq2d) components v2: LENGTHs and N:Ms */
                if (pos + 4u > room) return 0;
                s->clen[0] = b[pos++]; s->clen[1] = b[pos++]; s->cnm[0] = b[pos++]; s->cnm[1] = b[pos++];
                if (s->clen[0] >= CL_MAX || s->clen[1] >= CL_MAX) return 0;
            } else {                                    /* (before seq2d: its CP_*, EVERY, migrated below) */
                if (s->comp) s->clen[0] = CL_LEGACY;
                if (s->comp2) s->clen[1] = CL_LEGACY;
                if (!s->comp && !s->comp2) s->cwhen &= 0xF0u;
            }
            r |= (x >> 1) & 2u;
            step_set_ratchet(s, r + 1u);
        }
        comp_migrate(q->t[t].step, (uint32_t)clamp(q->t[t].p[P_SLEN], 1, NSTEP));   /* (seq2d) a CP_* of before */
    }
    if (pos + sizeof q->chain + 4u > room) return 0;
    memcpy(&q->chain, b + pos, sizeof q->chain); pos += sizeof q->chain;
    memcpy(&q->motion, b + pos, 4u); pos += 4u;
    if (q->motion.count > MOTION_MAX || pos + q->motion.count * sizeof q->motion.event[0] > room) return 0;
    memcpy(q->motion.event, b + pos, q->motion.count * sizeof q->motion.event[0]);
    pos += q->motion.count * sizeof q->motion.event[0];
    if (!chain_valid(&q->chain) || !motion_valid(&q->motion)) return 0;
    if (pos + 2u + G_SL_N <= room && b[pos] == 'S' && b[pos + 1u] == 'L') {   /* (0.6.3) the SLICER's globals */
        for (i = 0; i < G_SL_N; i++)
            q->g[G_SLMODE + i] = (int16_t)clamp((int32_t)b[pos + 2u + i] - 64, GP[G_SLMODE + i].min, GP[G_SLMODE + i].max);
        proj_sl_found = 1;
        pos += 2u + G_SL_N;
    }
    memset(q->dx_snd, 0, sizeof q->dx_snd);
    memset(q->dx_lay, 0, sizeof q->dx_lay);
    memset(q->dwy, 0, sizeof q->dwy);                   /* (v1.4b2; 'D' 'Y' read at the end, if there) */
    memset(q->dwk, 0, sizeof q->dwk); memset(q->ddp, 0, sizeof q->ddp); memset(q->dwc, 0, sizeof q->dwc);
    pos = proj_get(q->dx_snd, b, pos, room, PB('D', 'S'), sizeof q->dx_snd);   /* (0.6.48) the kit's SENDs */
    pos = proj_get(q->dx_lay, b, pos, room, PB('D', 'L'), sizeof q->dx_lay);   /* (0.6.49) its LAYERs */
    if (proj_at(b, pos, room, 10u, PB('D', 'F'))) pos += 10u;   /* (JIANT BYTE) DRUM-X's formula lanes: (v1.2b2) gone, skipped */
    memcpy(q->dw, DW_DEF, sizeof q->dw);                /* (DRUM-W; absent: the factory kit's) */
    pos = proj_get(q->dw, b, pos, room, PB('D', 'W'), sizeof q->dw);
    for (i = 0; i < 8u; i++)                            /* (in range: a stored value never indexes past a name) */
        dw_sane(&q->dw[i]);
    memset(q->mac_form, 0, sizeof q->mac_form);
    pos = proj_get(q->mac_form, b, pos, room, PB('M', 'F'), sizeof q->mac_form);   /* (JIANT BYTE) the macros' */
    for (i = 0; i < sizeof q->mac_form; i++)
        if (q->mac_form[i] > MAC_NF) q->mac_form[i] = 0;
    memset(q->fugue, 0, sizeof q->fugue);
    pos = proj_get(q->fugue, b, pos, room, PB('F', 'G'), sizeof q->fugue);   /* (0.6.52) FUGUE's heads */
    for (i = 0; i < sizeof q->fugue; i += 2u) {         /* (in range) */
        uint8_t *f = &q->fugue[0][0][0] + i;
        if ((f[0] & 15u) >= 10u || (f[0] >> 4) > 3u) f[0] = 0;
        if ((int8_t)f[1] < -14 || (int8_t)f[1] > 14) f[1] = 0;
    }
    if (pos + 3u <= room && b[pos] == 'D' && b[pos + 1u] == 'M') {   /* (0.6.86) the delay's MOD (else its default) */
        q->g[G_DMOD] = (int16_t)clamp((int32_t)b[pos + 2u] - 64, GP[G_DMOD].min, GP[G_DMOD].max);
        pos += 3u;
    }
    if (pos + 4u <= room && b[pos] == 'D' && b[pos + 1u] == 'T') {   /* (0.6.90) its TYPE, PING-PONG (else ANALOG, OFF) */
        q->g[G_DTYPE] = (int16_t)(b[pos + 2u] & 1u);
        q->g[G_DPING] = (int16_t)(b[pos + 3u] & 1u);
        pos += 4u;
    }
    if (pos + 4u <= room && b[pos] == 'P' && b[pos + 1u] == 'X') {   /* (0.6.99) the punch-in lane's LEN, RES (else 64, 1/16) */
        q->g[G_PFXLEN] = (int16_t)clamp(b[pos + 2u], 1, 64);
        q->g[G_PFXRES] = (int16_t)(b[pos + 3u] > 2u ? 1u : b[pos + 3u]);
        pos += 4u;
    }
    while (pos + 4u <= room && b[pos] == 'L' && b[pos + 1u] == 'Y') {   /* (0.8.5) the lyrics (else none) */
        uint32_t lt = b[pos + 2u], n = b[pos + 3u], k;
        if (lt >= NTRK || !n || n >= LYR_LEN || pos + 4u + n > room) return 0;
        for (k = 0; k < n; k++) {
            uint8_t c = b[pos + 4u + k];
            if (c < 32u || c > 126u) return 0;
            q->lyr[lt][k] = (char)c;
        }
        q->lyr[lt][n] = 0;
        pos += 4u + n;
    }
    if (pos + 3u <= room && b[pos] == 'M' && b[pos + 1u] == 'G') {   /* (0.9.1) the DJ FILTER's records (else none) */
        uint32_t n = b[pos + 2u], k;
        if (!n || q->motion.count + n > MOTION_MAX || pos + 3u + n * sizeof q->motion.event[0] > room) return 0;
        memcpy(q->motion.event + q->motion.count, b + pos + 3u, n * sizeof q->motion.event[0]);
        for (k = 0; k < n; k++)
            if (MOTION_ID(&q->motion.event[q->motion.count + k]) != MOT_DJF) return 0;
        q->motion.count = (uint8_t)(q->motion.count + n);
        if (!motion_valid(&q->motion)) return 0;
        pos += 3u + n * sizeof q->motion.event[0];
    }
    if (pos + 3u <= room && b[pos] == 'M' && b[pos + 1u] == 'F') {   /* (0.9.1) MICRO's 64ths (else none: x 4 exactly) */
        uint32_t m = b[pos + 2u];
        if (!m || (m >> nt) || pos + 3u + 16u * proj_bits(m) > room) return 0;
        pos += 3u;
        for (t = 0; t < nt; t++) {
            if (!((m >> t) & 1u))
                continue;
            for (i = 0; i < NSTEP; i++) {
                step_t *s = &q->t[t].step[i];
                s->flags = (uint8_t)((s->flags & ~SF_MFINE) | ((b[pos + i / 4u] >> (2u * (i & 3u))) & 3u) << SF_MFINE_SH);
            }
            pos += 16u;
        }
    }
    if (pos + 3u + 80u <= room && b[pos] == 'G' && b[pos + 1u] == 'C')   /* (0.9.9-seq2f) GLO > COMPS' lane: skipped */
        pos += 3u + 80u;
    if (pos + 3u <= room && b[pos] == 'D' && b[pos + 1u] == 'G') {   /* (0.9.9-snd1) the kit's GLUE (else OFF) */
        glue = b[pos + 2u] > 15u ? 15u : b[pos + 2u];
        pos += 3u;
    }
    if (pos + 3u <= room && b[pos] == 'D' && b[pos + 1u] == 'D') {   /* (0.9.9-snd2) the delay's DRIVE (else 0) */
        q->g[G_DDRV] = (int16_t)(b[pos + 2u] > 100u ? 100u : b[pos + 2u]);
        pos += 3u;
    }
    pos += proj_tp(q, b, pos, room);                    /* (0.9.9-snd8) the master's TAPE (else 0) */
    pos += proj_eq(q, b, pos, room);
    pos = proj_get(q->scene, b, pos, room, PB('S', 'C'), sizeof q->scene);   /* (V10.31) SCENE's, read past (v1.5.0) */
    if (pos + 3u <= room && b[pos] == 'D' && b[pos + 1u] == 'R') {   /* (V10.49) the delay's R TIME (else =L) */
        q->g[G_DRTIM] = (int16_t)(b[pos + 2u] > 6u ? 0u : b[pos + 2u]);
        pos += 3u;
    }
    memset(q->fit, 0, sizeof q->fit);
    if (pos + 2u <= room && b[pos] == 'R' && b[pos + 1u] == 'F') {
        if (pos + 2u + NTRK > room) return 0;
        for (t = 0; t < NTRK; t++) {
            uint32_t v = b[pos + 2u + t];
            if ((v & 127u) > 64u) return 0;
            q->fit[t] = (uint8_t)v;
        }
        pos += 2u + NTRK;
    }
    memset(q->split, 0, sizeof q->split);
    if (pos + 2u <= room && b[pos] == 'K' && b[pos + 1u] == 'S') {
        if (pos + 2u + sizeof q->split > room) return 0;
        memcpy(q->split, b + pos + 2u, sizeof q->split);
        if (!proj_split_ok(q->split)) return 0;
        pos += 2u + sizeof q->split;
    }
    pos = proj_get(q->scpat, b, pos, room, PB('S', 'P'), sizeof q->scpat);   /* (V10.6k) read past (v1.5.0) */
    pos += proj_xm(q, b, pos, room);
    if (proj_at(b, pos, room, 26u, PB('D', 'Q'))) pos += 26u;   /* (v1.2b2) DRUM-X's lanes' modifiers and texts: skipped */
    if (proj_at(b, pos, room, 2u, PB('D', 'U'))) {
        pos += 2u;
        for (i = 0; i < 8u; i++) {
            if (pos >= room || b[pos] >= 64u || pos + 1u + b[pos] > room) return 0;
            pos += 1u + b[pos];
        }
    }
    memset(q->voice_limit, NVOICE, sizeof q->voice_limit);
    memset(q->clay, 0, sizeof q->clay);
    memset(q->clay_ln, 0, sizeof q->clay_ln);
    memset(q->fsp, 0, sizeof q->fsp);
    memset(q->vis, 0, sizeof q->vis);
    memcpy(q->psq, PROJ_PSQ_DEF, PSQ_BYTES);            /* (BYTE) PUNCH SEQ: empty, unless its block follows */
    if (pos + 2u <= room && b[pos]=='V' && b[pos+1u]=='L') {
        if (pos + 2u + NTRK > room) return 0;
        for (i=0;i<NTRK;i++) q->voice_limit[i]=(uint8_t)clamp(b[pos+2u+i],1,NVOICE);
        pos += 2u + NTRK;
        while (pos + 3u <= room && b[pos] == 'C' && (b[pos + 1u] == 'Y' || b[pos + 1u] == 'L' || b[pos + 1u] == 'R')) {   /* (BYTE) DRONE CLAY */
            uint32_t tr = b[pos + 2u], k = b[pos + 1u], len = k == 'Y' ? CLAY_V1 : k == 'R' ? CLAY_RN : pos + 4u <= room ? b[pos + 3u] : 0u,
                     at = pos + (k == 'L' ? 4u : 3u);
            if (tr >= NTRK || !len || at + len > room) return 0;
            if (k == 'Y')                               /* (the first layout's: skipped, v1.1b12) */
                ;
            else if (k == 'R')                          /* (a recorded loop of before v1.2: each gesture a strike on
                                                         * its MOD's line, at the step of its RATE where it was) */
                for (i = 0; i < CLAY_RN; i++) {
                    uint32_t e = b[at + i], m = (e - 8u) / 55u;
                    if (e >= 8u && m < 4u)
                        q->clay_ln[tr][m] |= 1u << (clay_step(i << 14, (uint32_t)clamp(q->clay[tr][CL_MF(m, 5u)], 0, CLAY_NRES - 1)) & 31u);
                }
            else {                                      /* (a later one's more: left; fewer: the rest as a first one's) */
                uint8_t d[CLAY_NF];
                clay_pack(clay_v2_def, d);
                for (i = 0; i < CLAY_NF; i++) q->clay[tr][i] = (uint8_t)((i < len ? b[at + i] : d[i]) & 127u);
            }
            pos = at + len;
        }
        pos = proj_get(q->psq, b, pos, room, PB('P', 'Q'), PSQ_BYTES);   /* (BYTE) PUNCH SEQ */
        for (i = 0; i < PSQ_ROWS; i++)                  /* (in range: pfx.c psq_fix again on the restore) */
            if (q->psq[2u * PSQ_ROWS + i] >= PSQ_NFX) q->psq[2u * PSQ_ROWS + i] = PROJ_PSQ_DEF[2u * PSQ_ROWS + i];
        if (pos + 3u <= room && b[pos] == 'C' && b[pos + 1u] == 'M') {   /* (FM V10.8.36) CHORUS MIX */
            q->cmix = b[pos + 2u] > 100u ? 100u : b[pos + 2u];
            pos += 3u;
        }
        while (pos + 5u <= room && b[pos] == 'F' && b[pos + 1u] == 'P' && b[pos + 2u] < NTRK)   /* (funcplay) FUNC's KEYS
                                                         * and BLEND: read past (v1.4.4 cleanup: FUNC retired) */
            pos += 5u;
        if (proj_at(b, pos, room, 2u + PROJ_FMO_N, PB('F', 'M')))   /* (funcmotion) FUNC's MOTION: read past */
            pos += 2u + PROJ_FMO_N;
        if (pos + 6u <= room && b[pos] == 'H' && b[pos + 1u] == 'M') {   /* (BYTE) SCL > HARMONY (else OFF: the defaults) */
            for (i = 0; i < 4u; i++) q->g[G_HPROG + i] = (int16_t)clamp(b[pos + 2u + i], GP[G_HPROG + i].min, GP[G_HPROG + i].max);
            pos += 6u;
        }
        if (proj_at(b, pos, room, 2u + PROJ_FXR_N, PB('F', 'X')))   /* (func-rate) FUNC's RATE, LAYER B's: read past */
            pos += 2u + PROJ_FXR_N;
        pos = proj_get(q->vis, b, pos, room, PB('V', 'S'), sizeof q->vis);   /* (visgen) */
        if (pos + 3u <= room && b[pos] == 'D' && b[pos + 1u] == 'B') {   /* (FEEDBK) the kit's TONE */
            q->dwt = (int8_t)((b[pos + 2u] & 127u) - 64u);
            dbf = 1;
            pos += 3u;
        }
        pos = proj_get(q->ott, b, pos, room, PB('O', 'T'), sizeof q->ott);   /* (BYTE ott) (else 0: OTT off) */
        pos = proj_get(q->gt, b, pos, room, PB('G', 'T'), sizeof q->gt);   /* (v1.1b7) GATE (else 0: off) */
        hvm = proj_at(b, pos, room, 2u, PB('H', 'V'));  /* (v1.1b9) HIVE's knobs of today (else converted, below) */
        if (hvm) {                                       /* (v1.1b12 speed) FUNC's SPEED (else 0: 1X) */
            pos = proj_get(q->fsp, b, pos + 2u, room, PB('F', 'S'), sizeof q->fsp);
            pos = proj_get(q->clay_ln, b, pos, room, PB('C', 'K'), sizeof q->clay_ln);   /* (v1.2) DRONE CLAY's lines (else:
                                                         * as read from a loop of before, or none) */
            pos = proj_get(q->wtid, b, pos, room, PB('W', 'T'), sizeof q->wtid);   /* (v1.3b5) the user wavetables' ids
                                                         * (else 0: whatever the slots hold) */
            pos = proj_get(q->life, b, pos, room, PB('L', 'F'), sizeof q->life);   /* (v1.3b6) LIFE (else: an old 'X' 'L'
                                                         * read into it, proj_xm, or off) */
            pos = proj_al_in(b, pos, room);             /* (v1.4a1) ALIEN's captures: noted, put back by the restore */
            pos = proj_get(q->dwy, b, pos, room, PB('D', 'Y'), sizeof q->dwy);   /* (v1.4b2) the SNARE's layer (else 0) */
            pos = proj_get(q->dwk, b, pos, room, PB('D', 'K'), sizeof q->dwk);   /* (v14g) the KICK's (else 0 0) */
            pos = proj_get(q->ddp, b, pos, room, PB('D', 'P'), sizeof q->ddp);   /* (v14g) the DUCK depths (else MASTER's) */
            pos = proj_get(q->dwc, b, pos, room, PB('D', 'C'), sizeof q->dwc);   /* (v14h) CURVE (else 0: none) */
            pos = proj_get(q->dwtn, b, pos, room, PB('D', 'N'), sizeof q->dwtn);   /* (v1.9.7) TONE (else 0: none) */
            pos = proj_get(q->dwfl, b, pos, room, PB('D', 'H'), sizeof q->dwfl);   /* (v1.9.7) FLAM (else 0: none) */
            pos = proj_get(q->ge, b, pos, room, PB('G', 'E'), sizeof q->ge);   /* (FM V10.8.89) GLOBAL ENVELOPE (else OFF) */
            proj_hc = (uint8_t)proj_at(b, pos, room, 2u, PB('H', 'C'));   /* (v1.4.4) HIVE's knobs the body's */
            if (proj_hc) {                              /* (v1.5.0) the ARP's new settings (else 0: the defaults) */
                pos = proj_get(q->arp, b, pos + 2u, room, PB('A', 'P'), sizeof q->arp);
                if (proj_at(b, pos, room, 5u, PB('A', 'L')) && b[pos + 2u] >= 0x82u)
                    pos = proj_al_in(b, pos, room);     /* (v1.6.0) ALIEN's captures, the last */
                pos = proj_xa_in(q, b, pos, room);      /* (v1.7.0) ALIEN's (the sampler's) captures */
                if (proj_at(b, pos, room, 4u, PB('A', 'H')) && b[pos + 2u] == 1u) { q->xah[0] = (uint8_t)(b[pos + 3u] & 1u); pos += 4u; }   /* (v1.9.0) HARM */
                pos = proj_get(q->xam, b, pos, room, PB('A', 'M'), sizeof q->xam);   /* (v1.9.9) the pads' MODS (else 0) */
            }
        }
    }
    (void)hvm;
    if (!dbf) q->dwt = DW_KTONE_DEF;                    /* (no 'D' 'B': the kit's TONE its default) */
    proj_new_tracks(q, nt);                             /* (a FUNC of fewer tracks: the rest at power-on) */
    memcpy(q->pfx_lane, b + PROJC_PFX_OFF, sizeof q->pfx_lane);
    q->pfx_ltgt = b[PROJC_PFX_OFF + sizeof q->pfx_lane] > 2u ? 0u : b[PROJC_PFX_OFF + sizeof q->pfx_lane];
    for (i = 0; i < 4u; i++)
        q->macro[i] = b[PROJC_PFX_OFF + sizeof q->pfx_lane + 1u + i] & 127u;
    memcpy(q->dx, b + PROJC_DX_OFF, sizeof q->dx);
    if (!dx_kit_ok(q->dx)) return 0;
    q->dx_mute = (uint16_t)((b[PROJC_DX_OFF + sizeof q->dx] & DXG_ALL) | b[PROJC_DX_OFF + sizeof q->dx + 1u] << 8);
    memcpy(q->dx_mot, b + PROJC_DX_OFF + sizeof q->dx + 3u, sizeof q->dx_mot);
    q->dx_tone = b[PROJC_DX_OFF + sizeof q->dx + 7u];
    q->dx_hands = (uint8_t)(b[PROJC_DX_OFF + sizeof q->dx] >> 4 | glue << 4);   /* (0.7.9; snd1: GLUE) */
    q->dx_mot[XM_RATE] = q->dx_mot[XM_RATE] > 8u ? 0u : q->dx_mot[XM_RATE];
    q->dx_mot[XM_DPTH] &= 127u;
    q->dx_mot[XM_SHPE] = q->dx_mot[XM_SHPE] > 4u ? 0u : q->dx_mot[XM_SHPE];
    q->dx_mot[XM_RAND] &= 127u;
    {
        char n[PROJ_NAME_LEN + 1u];
        memcpy(q->name, n, proj_name_get(n, b + PROJ_NAME_OFF));
    }
    q->parts = NPART;
    q->sum = proj_sum(q);
    return 1;
}
/* the motion of a FUN7 / FUN8 written with np parameters (np < P_COUNT: a FUN7 of 89 before the chord keys, every
 * FUN8 of 91 before the DRUM lane levels) -> today's ids: an event names a parameter id, and the ids from that
 * store's P_E0 (np - 8) on moved up with P_E0, as its values did (params_by_count); the ones below kept theirs. A
 * lock's bit 7 (MOTION_LOCK) stays: the id moves under it (a FUN8 / FUN7 of a 1.1 development build may hold
 * locks). 0: an id that store could not have named (np or more) */
static int proj_motion_ids(motion_store_t *m, uint32_t np)
{
    uint32_t i;
    for (i = 0; i < m->count && i < MOTION_MAX; i++) {
        uint32_t id = MOTION_ID(&m->event[i]);
        if (id >= np) return 0;
        if (np < P_COUNT && id >= np - 8u)
            m->event[i].param = (uint8_t)((m->event[i].param & MOTION_LOCK) | (id + P_COUNT - np));
    }
    return 1;
}

#ifndef PROJ_HOST
/* the GM drum part of a project of before 1.0 (preset PROJ_DEF_KEEP, as firmware before V10.6s stored it): DRUM's first kit, as a preset load sets it
 * (until 1.0.2 the SAMPLE engine's PERC set, retired since) */
static void proj_legacy_drums(track_t *t)
{
    static const uint8_t FX_DEF[4] = {0, 24, 28, 36};
    const preset_t *pr = &ENGINES[ENGI_DRUM]->presets[0];
    uint32_t i;
    t->eng_req = ENGI_DRUM;
    t->preset = 0;
    for (i = 0; i < P_E0; i++)
        if (!param_kept(i))
            t->p[i] = TP[i].def;
    for (i = 0; i < 8u; i++)
        t->p[P_E0 + i] = pr->e[i];
    t->p[P_ATK] = pr->env[0];
    t->p[P_DEC] = pr->env[1];
    t->p[P_SUS] = pr->env[2];
    t->p[P_REL] = pr->env[3];
    t->p[P_ED_FLT] = pr->fenv;
    t->p[P_VOICE] = PR_MONO(pr) ? V_LEGATO : V_POLY;
    for (i = 0; i < 4u; i++)
        t->p[P_DIST + i] = (int16_t)(pr->fx[i] ? pr->fx[i] - 1 : FX_DEF[i]);
}

static project_t proj_scratch __attribute__((section(".pool"), aligned(4)));   /* (0.8.5: the pool again, LOWBUF full with the steps'
                                                         * lane modes; 0.6.78 .. 0.8.4 LOWBUF) */   /* decoded main-loop work, never audio ISR (0.6: pool) */
/* (JIANT BYTE) MATH's USER parts (engines.c math_poll_ws): the scratch its work space, between the main loop's jobs */
_Static_assert(sizeof(gq_work_t) <= sizeof(project_t), "the generator's work space in the project scratch");
static __attribute__((noinline)) void math_poll(void) { math_poll_ws((gq_work_t *)(void *)&proj_scratch); }
                                                        /* (UI phase 1: out of line, as when FUNC's NAME editor called it too:
                                                         * ui_input_frame, its one caller since, lies before a pinned run of
                                                         * the sound, tools/audio_layout.txt) */
#if UG_FUNC
static void *proj_work(void) { return &proj_scratch; }   /* (v1.1b12) FUNC USER's piece (usergen_func.c), as math_poll's */
#endif
static void dw_poll(void) { dw_poll_ws((gq_work_t *)(void *)&proj_scratch); }   /* (DRUM-W) its tables, in the main loop */
static gq_work_t *proj_ws(void) { return (gq_work_t *)(void *)&proj_scratch; }   /* (ui_byte.c: the formula drawn) */
static char proj_name[PROJ_NAME_LEN + 1u]    /* the name of the music as it is now (loaded, saved, the editor's */
    __attribute__((section(".pool"), aligned(4)));       /* runtime restore); "" = none. A save takes it unless one is given */
#define PROJ_NO_SLOT 0xFFu
static uint8_t proj_cur = PROJ_NO_SLOT;      /* the slot the music was loaded from or last saved to (a rename of it
                                              * renames the music too); PROJ_NO_SLOT none (the editor's restore) */
/* the flash object of section `slot` of the current song (storage.c: song 1 is the four project slots) */
#if FELUCCA_FLASH
static uint32_t proj_obj(uint32_t slot)
{
    return song_cur ? OBJ_SONG1 + (song_cur - 1u) * 4u + (slot & 3u) : OBJ_PROJECT0 + (slot & 3u);
}
#else
#define proj_obj(slot) (slot)                /* (no flash: nothing stored) */
#endif
static union {                               /* serialized main-loop work; no retained expansion */
    project_store_t s;
    uint8_t raw[3840];                         /* (the staging of a backup object, up to a storage object: editor_backup.c) */
} proj_wire_u __attribute__((section(".pool"), aligned(4)));   /* (0.8.4: in the pool, was .bss; main loop only) */
#define proj_wire (proj_wire_u.s)
static uint8_t proj_wire_gen;                /* +1 whenever proj_wire is rewritten (a backup's runtime copy lives there) */
/* (v1.3b5) the user wavetables the music playing names (wt_play.c): bit k U(k+1) as a WAVE part's A or a DRUM-W pad's table */
static uint32_t wt_used(void)
{
    uint32_t t, u = 0, a;
    for (t = 0; t < NTRK; t++)
        if (eng_idx(trk[t].eng_req % NENGINES) == ENGI_WAVE && (a = (uint32_t)trk[t].p[P_E0] - WT_U0) < WT_NS)
            u |= 1u << a;
    for (t = 0; t < 8u; t++) {
        if ((a = (uint32_t)dw_kit[t].ta - WT_U0) < WT_NS) u |= 1u << a;
        if ((a = (uint32_t)dw_kit[t].tb - WT_U0) < WT_NS) u |= 1u << a;
    }
    return u;
}
#if FELUCCA_FLASH
#include "wt_store.c"                        /* (v1.3b5) the user wavetables' directory and sectors (the main loop's) */
/* (v1.3b5, power-on: persist_boot) the tables' directory read, once the second code segment (wt_store.c's) is this
 * build's (tools/build.py C2_GATES); missing: no table plays ("U3 ?") */
static __attribute__((noinline)) void wt_power_on(void)
{
    if (bt_hw_seg())
        wt_boot();
}
#endif

static void proj_steps(step_t *s)            /* a loaded sequence stays inside its fixed fields */
{
    uint32_t i, j;
    for (i = 0; i < NSTEP; i++) {
        if (s[i].n > 4u) s[i].n = 4;
        if (s[i].time > ST_REST) s[i].time = ST_REST;
        for (j = 0; j < 4u; j++) s[i].note[j] &= 127u;
        s[i].acc &= s[i].hit;
    }
}

/* an imported older format may hold values FUN7 cannot pack: keep them inside the fields and ranges */
static void proj_bound(project_t *q)
{
    uint32_t t, i;
    proj_phys_gone(q);                                  /* (V10.6d) LOFI's chips ANALOG before MATH's ranges clamp them */
    for (t = 0; t < NTRK; t++) {
        proj_steps(q->t[t].step);
        for (i = 0; i < NSTEP; i++) {
            step_t *s = &q->t[t].step[i];
            s->flags &= 3u | SF_RATCH | SF_MFINE;
            s->vel &= 127u;
            if (s->probability > 101u) s->probability = 0;
        }
        for (i = 0; i < P_COUNT; i++) {
            const param_desc_t *d = param_desc_of(q->t[t].engine % NENGINES, i);
            q->t[t].p[i] = (int16_t)param_fit(d, q->t[t].p[i]);   /* (a retired KIT: the kit it plays) */
        }
    }
    q->sum = proj_sum(q);
}

#if FELUCCA_FLASH
/* slot from flash into RAM (format 7, or format 6 / 5 / 4 / 3 / 2 / 1 converted) */
static void proj_fetch(uint32_t slot)
{
    project_store_t *q = &proj_slot[slot & 3u];
    int n;
    proj_wire_gen++;
    n = st_load(proj_obj(slot), &proj_wire, sizeof proj_wire);
    if (!proj_import(&proj_scratch, &proj_wire, n)) {
        memset(q->raw, 0, 4);
        if (proj_old(&proj_wire, n))                    /* (JIANT 0.1 .. 0.5's: no longer read) */
            ui_message("OLD PROJECT: NOT READ");
    } else {
        proj_bound(&proj_scratch);
        if (!proj_pack(q, &proj_scratch))
            memset(q->raw, 0, 4);
    }
}
#endif

/* (V10.58) the master's EQ and TAPE playing -> p (no sum). project_capture; SAVE SONG AS (song_save.c
 * song_copy_section): every section stored with them, as the song's globals, so loading the project (its section A) or
 * changing section gives them back, whichever section was playing when it was saved */
static __attribute__((noinline)) void proj_master_put(project_t *p)
{
    uint32_t k;
    for (k = 0; k < 4u; k++) {
        p->eq[k] = (int8_t)eq_v[k];
        p->ge[k] = (int8_t)genv_v[k];                   /* (FM V10.8.89) GLOBAL ENVELOPE */
    }
    p->tp[0] = (uint8_t)tape_v[0]; p->tp[1] = (uint8_t)tape_v[1];
    p->bal = (int8_t)(bal_v - BAL_DEF);                 /* (V10.7.30) BALANCE, the tracks' NOISE */
    memcpy(p->dnz, dnz_v, sizeof p->dnz);
    memcpy(p->cru, cru_v, sizeof p->cru);               /* (V10.7.33) CRUSH */
    for (k = 0; k < NTRK * OT_N; k++)                   /* (BYTE ott) OTT (each within -64 .. 100: the knobs') */
        (&p->ott[0][0])[k] = (int8_t)(&ott_v[0][0])[k];
    p->cmix = (uint8_t)clamp(cho_mix, 0, 100);          /* (FM V10.8.36) CHORUS MIX */
    p->gt[0] = (uint8_t)fx_gt[0]; p->gt[1] = (uint8_t)fx_gt[1];   /* (v1.1b7) GATE (0..127: the knobs') */
    for (k = 0; k < LIFE_N + NTRK; k++)                   /* (V10.7.34) LIFE, less its defaults */
        p->life[k] = (int8_t)(clamp(life_v[k], 0, 100) - life_def(k));
}
static void project_capture(project_t *p)
{
    uint32_t i;
    proj_al_live = 1;                                   /* (v1.4a1: ALIEN's captures packed from the parts) */
    uint32_t f = motion_guard();
    memset(p, 0, sizeof *p);
    memcpy(p->xac, xa_caps, sizeof p->xac);             /* (v1.7.0) ALIEN's (the sampler's) captures */
    p->xah[0] = xa.hfree;                               /* (v1.9.0) RADIO's HARM */
    memcpy(p->xam, xa_pm, sizeof p->xam);               /* (v1.9.9) its pads' MODS */
       /* (snd8) the master's TAPE */
    p->magic = PROJ_MAGIC;
    p->size = sizeof *p;
    for (i = 0; i < G_COUNT; i++)
        p->g[i] = mom_base(MOM_G, i, song.g[i]);       /* (0.9.9-seq2e: a MOMENTARY value: the one kept) */
    p->g[G_DJF] = mom_base(MOM_G, G_DJF, motion_djf_value());                   /* (0.9.1) the knob's, not what its automation set */
    memcpy(p->split, split_cfg, sizeof split_cfg);
    p->sel = song.sel;
    p->parts = NPART;
    p->phys = PROJ_PHYS;
    p->chain = chain_config;
    for (i = 0; i < NTRK; i++) {
        for (uint32_t j = 0; j < P_COUNT; j++) p->t[i].p[j] = motion_base_value(&trk[i], j);
        p->voice_limit[i] = (uint8_t)clamp(voice_limit[i] ? voice_limit[i] : NVOICE,1,NVOICE);
        p->fit[i] = fit_valid(trk[i].seq_fit);
        p->t[i].engine = trk[i].eng_req;                /* (v1.4a1: ALIEN as itself, 18) */
        p->t[i].preset = trk[i].preset;
        memcpy(p->t[i].step, trk[i].step, sizeof trk[i].step);
        clay_pack(clay[i], p->clay[i]);
        memcpy(p->clay_ln[i], clay_ln[i], sizeof clay_ln[i]);
        p->fsp[i] = (int8_t)fp_kp[i][FK_SPEED];        /* (v1.1b12 speed: FUNC's and MATH's; 0 else) */
        memcpy(p->arp[i], &trk[i].ax, AX_N);            /* (v1.5.0) the ARP's new settings */
    }
    p->motion = motion;
    memcpy(p->vis, vis_id, sizeof p->vis);              /* (visgen) */
    memcpy(p->dx, dx_kit, sizeof p->dx);
    p->dx_mute = dx_mute;
    memcpy(p->dx_mot, dx_mot, sizeof p->dx_mot);
    proj_master_put(p);                                 /* (V10.58) the master's EQ and TAPE */
    p->dx_tone = dx_tone;
    p->dx_hands = (uint8_t)(dx_hands | dx_glue << 4);   /* (0.7.9; snd1: GLUE) */
    memcpy(p->dx_snd, dx_snd, sizeof p->dx_snd);        /* (0.6.48) */
    memcpy(p->dx_lay, dx_lay, sizeof p->dx_lay);        /* (0.6.49) */
    memcpy(p->dw, dw_kit, sizeof p->dw);                /* (DRUM-W) */
    p->dwt = dw_ktone;                                  /* (FEEDBK) its TONE */
    memcpy(p->dwy, dw_snr, sizeof p->dwy);              /* (v1.4b2) its SNARE's layer */
    memcpy(p->dwk, dw_kck, sizeof p->dwk);              /* (v14g) its KICK's */
    memcpy(p->ddp, duck_dp, sizeof p->ddp);             /* (v14g) the DUCK depths */
    memcpy(p->dwc, dw_crv, sizeof p->dwc);              /* (v14h) CURVE */
    memcpy(p->dwtn, dw_tn, sizeof p->dwtn);             /* (v1.9.7) the pads' TONE, FLAM */
    memcpy(p->dwfl, dw_fm, sizeof p->dwfl);
    wt_want_get(p->wtid);                               /* (v1.3b5) the user wavetables it plays: which ones */
    memcpy(p->mac_form, macro_f, sizeof p->mac_form);   /* (JIANT BYTE) */
    {                                                   /* (0.6.52) FUGUE */
        uint32_t a, h;
        for (a = 0; a < NTRK; a++)
            for (h = 0; h < FG_HEADS; h++) {
                p->fugue[a][h][0] = (uint8_t)(fg_set[a][h].rate | fg_set[a][h].dir << 4);
                p->fugue[a][h][1] = (uint8_t)fg_set[a][h].ivl;
            }
    }
    memset(p->pfx_lane, 0, sizeof p->pfx_lane);         /* (the punch-in lane, out: zeros; an old one ignored on load) */
    p->pfx_ltgt = 0;
    memcpy(p->macro, macro_v, sizeof p->macro);
    memcpy(p->psq, &psq, PSQ_BYTES);                    /* (BYTE) PUNCH SEQ */
    p->gmode = 0;
    for (i = 0; i < NTRK; i++)                          /* (0.8.5) VOICE's lyrics */
        memcpy(p->lyr[i], lyr_get(i), LYR_LEN);
    motion_unguard(f);
    memcpy(p->name, proj_name, str_len(proj_name));
    p->sum = proj_sum(p);
}

/* p named name (0: its own name kept) and packed into proj_wire: 0 the pack failed (its message) (as JIANT FM's: SAVE's,
 * RENAME's and the editor's PROJ_NAME one copy) */
static __attribute__((noinline)) int proj_name_pack(project_t *p, const char *name)
{
    if (name) {
        memset(p->name, 0, sizeof p->name);
        memcpy(p->name, name, str_len(name) < PROJ_NAME_LEN ? str_len(name) : PROJ_NAME_LEN);
    }
    proj_wire_gen++;
    if (!proj_pack(&proj_wire, p)) { proj_err(); return 0; }
    return 1;
}
/* the music as it is now -> slot, named `name` (0: the current name; "" none); 0 saved, nonzero refused or failed.
 * The current name becomes the saved one */
static int project_save_as(uint32_t slot, const char *name)
{
    project_t *p = &proj_scratch;
    if (transport_busy()) {                            /* a flash erase silences the audio and stalls the */
        ui_message("STOP TO SAVE");                     /* sequencer (storage_hw.c): only while stopped */
        return 1;
    }
    project_capture(p);
    if (!proj_name_pack(p, name)) return 2;

#if FELUCCA_FLASH
    if (flash_ok && !song_draft) {
        if (st_save(proj_obj(slot), &proj_wire, sizeof proj_wire)) {
            ui_message("SAVE ERROR");
            return 2;
        }
        memcpy(&proj_slot[slot & 3u], &proj_wire, sizeof proj_wire);
        proj_name_get(proj_name, (const uint8_t *)p->name);
        proj_cur = (uint8_t)(slot & 3u);
        live.cur = (int8_t)(slot & 3u);                 /* (0.6.12: the section playing, SAVE > PROJECT shows it) */
        live.dirty &= (uint8_t)~(1u << (slot & 3u));    /* (stored in flash now) */
        for (slot = 0; slot < NTRK; slot++)             /* (V10.7.33: the sounds saved, PRESETS' mark off) */
            snd_mark(&trk[slot]);
        ui_message("SAVED");
        return 0;
    }
#endif
    memcpy(&proj_slot[slot & 3u], &proj_wire, sizeof proj_wire);
    proj_name_get(proj_name, (const uint8_t *)p->name);
    proj_cur = (uint8_t)(slot & 3u);
    live.cur = (int8_t)(slot & 3u);
    ui_message(song_draft ? "PART STORED IN DRAFT" : "SAVED (NO FLASH)");
    return 0;
}
static int project_save(uint32_t slot) { return project_save_as(slot, 0); }
static void project_cur_name(char *b) { str_cpy(b, proj_name, PROJ_NAME_LEN + 1u); }   /* b: 13 bytes */

/* slot's name -> b (PROJ_NAME_LEN + 1 bytes); 0 = an empty slot (b ""). Uses proj_scratch */
static int project_name(uint32_t slot, char *b)
{
    b[0] = 0;
    if (!proj_import(&proj_scratch, &proj_slot[slot & 3u], sizeof(project_store_t)))
        return 0;
    proj_name_get(b, (const uint8_t *)proj_scratch.name);
    return 1;
}

/* a stored project renamed in place (nothing else of it changes; the music playing is not touched, but the slot
 * it was loaded from / saved to: its name is the new one, the next SAVE's prefill): 0 done, 1 refused (playing,
 * an empty slot), 2 failed (the slot as it was) */
static int project_rename(uint32_t slot, const char *name)
{
    project_t *p = &proj_scratch;
    if (transport_busy()) {
        ui_message("STOP TO SAVE");
        return 1;
    }
    if (!proj_import(p, &proj_slot[slot & 3u], sizeof(project_store_t))) {
        ui_message("EMPTY SLOT");
        return 1;
    }
    if (!proj_name_pack(p, name)) return 2;
#if FELUCCA_FLASH
    if (flash_ok && st_save(proj_obj(slot), &proj_wire, sizeof proj_wire)) {
        ui_message("SAVE ERROR");
        return 2;
    }
#endif
    memcpy(&proj_slot[slot & 3u], &proj_wire, sizeof proj_wire);
    if (proj_cur == (slot & 3u))
        proj_name_get(proj_name, (const uint8_t *)p->name);
#if FELUCCA_FLASH
    if (flash_ok) { ui_message("RENAMED"); return 0; }
#endif
    ui_message("RENAMED (NO FLASH)");
    return 0;
}

/* the section to RECALL from: the one playing (stored or jumped to), else the slot the music was loaded from or
 * saved to; -1 none (or that slot empty) */
static int project_recall_slot(void)
{
    int s = live.cur >= 0 ? live.cur : proj_cur < 4u ? (int)proj_cur : -1;
    return s >= 0 && project_used((uint32_t)s) ? s : -1;
}

/* EDIT layer RECALL (JIANT): track k's sound as section slot stored it, the safe state to come back to: its engine
 * and sound (the parameters a sound load sets: not LEVEL PAN MUTE, the pattern's, the SLICER: param_kept), its FM6
 * patch; a DRUM track also the section's DRUM-X kit. The steps and the motion stay. 0 done, 1 nothing stored there */
static void sound_put(project_t *p, uint32_t k);
static __attribute__((noinline)) int project_recall_sound(uint32_t slot, uint32_t k)
{
    project_t *p = &proj_scratch;
    if (slot > 3u || !proj_import(p, &proj_slot[slot], sizeof(project_store_t)) || !proj_ok(p) || !proj_engines_ok(p))
        return 1;
    sound_put(p, k);
    k = 1u << k | (uint32_t)(trk[k].eng_req == ENGI_DRUM) << NTRK;   /* (V10.6z8) the sections' sound again (a song: */
    fm1_irq_off();                                      /* from the next section on) */
    snd_held &= (uint8_t)~k;
    snd_seen &= (uint8_t)~k;
    fm1_irq_on();
    return 0;
}
/* track k's sound (engine, sound parameters, FM6 patch; DRUM: the DRUM-X kit) from project p; the rest plays on */
static void sound_put(project_t *p, uint32_t k)
{
    track_t *t = &trk[k % NTRK];
    const proj_trk_t *s;
    uint32_t i, e;
    proj_phys_gone(p);
    s = &p->t[k % NTRK];
    e = s->engine;
    load_begin(t, LOAD_SOUND);
    panic_req |= (uint8_t)(1u << (k % NTRK));
    fm1_irq_off();
    t->eng_req = (uint8_t)e;
    t->user = 0;
    t->preset = (uint8_t)(ENGINES[e]->npresets ? (s->preset >= PROJ_DEF_KEEP ? 0u : s->preset) % ENGINES[e]->npresets : 0u);
    for (i = 0; i < P_COUNT; i++)
        if (!param_kept(i))
            t->p[i] = (int16_t)param_fit(param_desc_of(e, i), s->p[i]);
    if (e == ENGI_DRUM) {
        memcpy(dx_kit, dx_kit_ok(p->dx) ? p->dx : DX_KIT_DEF, sizeof dx_kit);
        memcpy(dx_mot, p->dx_mot, sizeof dx_mot);
        dx_tone = p->dx_tone;
        dx_hands = p->dx_hands & 15u;
        dx_glue = p->dx_hands >> 4;
        memcpy(dx_snd, p->dx_snd, sizeof dx_snd);
        memcpy(dx_lay, p->dx_lay, sizeof dx_lay);
        memcpy(dw_kit, p->dw, sizeof dw_kit);
        dw_ktone = (int8_t)clamp(p->dwt, -64, 63);
        dw_snr_set(p->dwy);
        dw_kck_set(p->dwk);
        dw_crv_set(p->dwc);
        dw_tone_set(p->dwtn);
        dw_flam_set(p->dwfl);
    }
    fm1_irq_on();
    if (t == TSEL)
        sync_reload = 1;
    load_end(t);
    ui.force = 1;
}

/* (0.6.52) a section's FUGUE settings into the heads' (fugue.c fg_set) */
static void fg_load(const project_t *p)
{
    uint32_t a, h;
    for (a = 0; a < NTRK; a++)
        for (h = 0; h < FG_HEADS; h++) {
            uint32_t r = p->fugue[a][h][0] & 15u;
            fg_set[a][h].rate = (uint8_t)(r < FG_NRATE ? r : 0u);
            fg_set[a][h].dir = (uint8_t)((p->fugue[a][h][0] >> 4) & 3u);
            fg_set[a][h].ivl = (int8_t)clamp((int32_t)(int8_t)p->fugue[a][h][1], -14, 14);
        }
}
static uint8_t proj_lfo_keep;                          /* (0.9.18) song_main.c section_load (a song's next section), undo_do: the
                                                         * music going on: the LFOs' FADE not again */
static int project_restore_runtime(const project_t *input)
{
    project_t *p = &proj_scratch;
    uint32_t i, k;
    if (!proj_ok(input) || !proj_engines_ok(input)) return 1;
    if (p != input) memcpy(p, input, sizeof *p);
    proj_phys_gone(p);                                  /* .. or tracks of a retired engine (core.h eng_gone: ANALOG) */
    transport_req = 2;
    panic_req = (1u << NTRK) - 1u;
    fm1_irq_off();                                      /* the audio ISR must not see half a project */
    seq_stop();
    transport_req = 0;
    chain.ended = 0;                                    /* (a song stopped by this load: the load wins, song_poll keeps out) */
    snd_held = snd_seen = 0;                            /* (V10.6z8: the sounds the sections' again) */
    memset(pst_cur, 0, sizeof pst_cur);                 /* (STATE: the values no part's) */
    memset(track_env, 0, sizeof track_env);
    for (i = 0; i < NTRK; i++) track_pk[i] = 0;
    memcpy(dx_kit, dx_kit_ok(p->dx) ? p->dx : DX_KIT_DEF, sizeof dx_kit);   /* (the section's DRUM-X kit) */
    dx_mute_set(p->dx_mute);
    memcpy(dx_mot, p->dx_mot, sizeof dx_mot);           /* (0.5.1: the kit's X-MOD) */
    {                                                   /* (V10.58) the master's EQ and TAPE, as stored (was set by the read) */
        uint32_t k;
        for (k = 0; k < 4u; k++) {
            eq_v[k] = clamp(p->eq[k], -12, 12);
            genv_v[k] = (int16_t)clamp(p->ge[k], -GE_MAX, GE_MAX);   /* (FM V10.8.89) GLOBAL ENVELOPE (none: OFF) */
        }
        tape_v[0] = p->tp[0] > 100u ? 100 : p->tp[0]; tape_v[1] = p->tp[1] > 100u ? 100 : p->tp[1];
        bal_v = 0;                                      /* (byte-cpu-light: BALANCE off at a load, as at power-on) */
        (void)p->bal;   /* (V10.7.30) BALANCE, NOISE */
        memcpy(dnz_v, p->dnz, sizeof dnz_v);            /* (0 .. 100: proj_xm's, or the knob's) */
        for (k=0;k<NTRK;k++) voice_limit[k]=(int16_t)clamp(p->voice_limit[k] ? p->voice_limit[k] : NVOICE,1,NVOICE);
        memcpy(cru_v, p->cru, sizeof cru_v);            /* (V10.7.33) CRUSH (0 .. 127: proj_xm's, or the knob's) */
        for (k = 0; k < NTRK; k++)                      /* (BYTE ott) OTT (a project without it: off, the defaults) */
            ott_put(k, proj_ott_any(p) ? p->ott[k] : 0);
        cho_mix = p->cmix > 100u ? 100 : p->cmix;       /* (FM V10.8.36) CHORUS MIX */
        fx_gt[0] = p->gt[0] & 127; fx_gt[1] = p->gt[1] & 127;   /* (v1.1b7) GATE */
        for (k = 0; k < LIFE_N + NTRK; k++)               /* (V10.7.34) LIFE */
            life_v[k] = (int16_t)clamp(p->life[k] + life_def(k), 0, 100);
    }
    memcpy(split_cfg, p->split, sizeof split_cfg);
    dx_tone = p->dx_tone;                               /* (0.6.36: its TONE) */
    dx_hands = p->dx_hands & 15u;                       /* (0.7.9: its HANDS) */
    dx_glue = p->dx_hands >> 4;                         /* (snd1: its GLUE) */
    memcpy(dx_snd, p->dx_snd, sizeof dx_snd);           /* (0.6.48: its SENDs) */
    memcpy(dx_lay, p->dx_lay, sizeof dx_lay);           /* (0.6.49: its LAYERs) */
    memcpy(dw_kit, p->dw, sizeof dw_kit);               /* (DRUM-W) */
    dw_ktone = (int8_t)clamp(p->dwt, -64, 63);          /* (FEEDBK) its TONE */
    dw_snr_set(p->dwy);                                 /* (v1.4b2) its SNARE's layer */
    dw_kck_set(p->dwk);                                 /* (v14g) its KICK's */
    dw_crv_set(p->dwc);                                 /* (v14h) CURVE */
    dw_tone_set(p->dwtn);                               /* (v1.9.7) the pads' TONE, FLAM */
    dw_flam_set(p->dwfl);
    for (uint32_t d = 0; d < NTRK; d++) duck_dp[d] = p->ddp[d] > 101u ? 101u : p->ddp[d];
    wt_want_set(p->wtid);                               /* (v1.3b5) the user wavetables it was saved with ("U3 ?": another) */
    memcpy(macro_f, p->mac_form, sizeof macro_f);       /* (JIANT BYTE: its macros' equations) */
    fg_load(p);                                         /* (0.6.52: its FUGUE) */
    for (i = 0; i < 4u; i++)
        macro_v[i] = p->macro[i] & 127u;            /* (the macros: a load sets them; a section jump keeps them) */
    {   /* (BYTE) PUNCH SEQ (none: an older project, empty) */
        psq_t q;
        memcpy(&q, p->psq, sizeof q);
        psq_fix(&q);
        psq = q;
    }
    for (k = 0; k < NTRK; k++) {                        /* (0.8.5) VOICE's lyrics (none: an older project) */
        char ly[LYR_LEN];
        memcpy(ly, p->lyr[k], LYR_LEN);
        ly[proj_lyr_len(ly)] = 0;
        lyr_set(k, ly);
    }
                                                        /* (the rows are the song's, not a section's: kept) */
    motion = p->motion;
    memset(motion_active, 0, sizeof motion_active);
    motion_base_valid = 0;
    ui.song_row = 0;
    for (i = 0; i < G_COUNT; i++)
        if (i != G_SLOT && i != G_LOAD && i != G_SAVE)
            song.g[i] = (int16_t)clamp(p->g[i], GP[i].min, GP[i].max);
    for (k = 0; k < NTRK; k++) {
        track_t *t = &trk[k];
        t->seq_fit = fit_valid(p->fit[k]);
        const proj_trk_t *s = &p->t[k];
        uint32_t e = s->engine;                         /* (< NENGINES: proj_engines_ok) */
        t->eng_req = (uint8_t)e;
        t->user = 0;                                    /* (no user preset slot is saved) */
        arpx_put(t, p->arp[k]);                         /* (v1.5.0) the ARP's new settings, within their ranges */
        for (i = 0; i < P_COUNT; i++) {                 /* every value back inside its range (param_fit) */
            const param_desc_t *d = param_desc_of(e, i);
            t->p[i] = (int16_t)param_fit(d, s->p[i]);
        }
        if (e == ENGI_FORM && s->p[P_FRA] == 127 && s->p[P_FRB] == 127) {   /* (BYTE 0.16) a FORM part stored with RATE A
                                                         * and B in the pattern's DIV and LEN: theirs moved, the pattern's
                                                         * own back (HUMAN's 127 there: never a RATE) */
            t->p[P_FRA] = (int16_t)clamp(s->p[P_SDIV], 0, 9);
            t->p[P_FRB] = (int16_t)clamp(s->p[P_SLEN], 1, 64);
            t->p[P_SDIV] = TP[P_SDIV].def;
            t->p[P_SLEN] = TP[P_SLEN].def;
        }
        if (e != ENGI_FORM) {   /* (0.6.92) HUMAN is one amount (P_HVEL): a project of 0.6.87 .. 0.6.91 with VEL, TIME and
                               * GATE apart keeps the largest of them (not DIGITAL's operator slots, FELUCCA_FM4) */
            int16_t m = t->p[P_HVEL];
            if (t->p[P_HTIM] < m) m = t->p[P_HTIM];
            if (s->p[P_GAIN] > 12 && s->p[P_GAIN] < m) m = s->p[P_GAIN];   /* (gainall: GATE's slot GAIN's, 0 .. 12; more: a
                                                         * GATE of before, 0 dB: param_fit) */
            t->p[P_HVEL] = m;
            t->p[P_HTIM] = 127;
        }
        t->preset = (uint8_t)(ENGINES[e]->npresets ? (s->preset >= PROJ_DEF_KEEP ? 0u : s->preset) % ENGINES[e]->npresets : 0u);
        memcpy(t->step, s->step, sizeof t->step);
        proj_steps(t->step);
    }
    for (k = 0; k < NTRK; k++) {                        /* (BYTE) DRONE CLAY: the project's (a project before it: OFF) */
        clay_unpack(p->clay[k], clay[k]);
        memcpy(clay_ln[k], p->clay_ln[k], sizeof clay_ln[k]);
        memset(fp_kp[k], 0, sizeof fp_kp[k]);           /* (v1.4a1: FUNC's views retired; the 'F' 'P' 'F' 'M' 'F' 'X' of
                                                         * before read and left) */
        fp_kp[k][FK_SPEED] = p->fsp[k];                  /* (v1.1b12 speed; spd_q16 keeps it in range) */
        if (!k) memcpy(vis_id, p->vis, sizeof vis_id);   /* (visgen) */
        clay_dn[k] = clay_nn[k] = 0;
    }
    song.sel = (uint8_t)(p->sel < NTRK ? p->sel : 0u);
    if (!proj_lfo_keep)
        lfo_fade_restart((1u << NTRK) - 1u);            /* (0.9.18) the LFOs' FADE from 0 (MODE FREE: only now) */
    fm1_irq_on();
    proj_name_get(proj_name, (const uint8_t *)p->name);
    proj_cur = PROJ_NO_SLOT;                            /* (project_load: its slot) */
    load_depth++;                                       /* (ui.c) these loads are the project's, not the user's */
    for (k = 0; k < NTRK; k++) {                        /* the power-on sounds: format 1 (tracks 2..4), old drums */
        track_t *t = &trk[k];
        int16_t keep[P_COUNT];
        if (p->t[k].preset == PROJ_DEF_SOUND) {
            apply_preset_to(t, TRK_OLD[k][1]);          /* (0.9.9: 0.9.8's power-on sound, engines.c TRK_OLD) */
            track_defaults_steps(t);
        } else if (p->t[k].preset == PROJ_DEF_KEEP) {   /* the steps, LEVEL PAN MUTE, LEN DIV SWING GATE kept */
            memcpy(keep, t->p, sizeof keep);
            fm1_irq_off();                           /* publish the legacy sound as one bounded parameter batch */
            proj_legacy_drums(t);                     /* (keeps the SLICER: param_kept) */
            t->p[P_REV] = keep[P_REV];                  /* and the drums' reverb send */
            for (i = P_AMODE; i <= P_TRANS; i++)        /* the drum part had no arp or scale */
                t->p[i] = TP[i].def;
            fm1_irq_on();
        }
        if (t->eng_req == ENGI_FORM) {                  /* (BYTE) a FORM part (the engine retired): WAVE's first, its
                                                         * modulators in DRONE CLAY, ON (clay.c clay_from_form) */
            set_engine_of(t, ENGI_WAVE);
            for (i = 0; i < P_COUNT; i++)
                if (form_owned_param(i) && TP[i].label)
                    t->p[i] = TP[i].def;
        }
        pat_sig[k] = ~steps_sig(t);                     /* a project's steps are the user's */
    }
    proj_al_restore(p);                                 /* (v1.4a1) ALIEN's captures */
    memcpy(xa_caps, p->xac, sizeof xa_caps);            /* (v1.7.0) ALIEN's (the sampler's) */
    xa.hfree = (uint8_t)(p->xah[0] & 1u);               /* (v1.9.0) RADIO's HARM (none: FOLLOW) */
    memcpy(xa_pm, p->xam, sizeof xa_pm);                /* (v1.9.9) its pads' MODS (none: as captured) */
    load_depth--;
    sync_reload = 1;
    ui.force = 1;
    ui_message("LOADED");
    return 0;
}
/* (0.6.21) UNDO (GLO held + G4): one step back over the last big change (HOME's DICE ALL, a sound diced, a clear, an
 * INIT / RECALL, a pattern or project loaded). undo_mark keeps the music as it is (packed as a project: ~3.8 KB);
 * undo_do brings it back and keeps what it replaced, so a second UNDO goes forward again. The transport plays on */
static project_store_t undo_st[2] __attribute__((section(".lowbuf")));   /* (0.6.78: app.ld LOWBUF) */
/* (JIANT 0.6.40) INIT SYSTEM (V10.7.22: CLEAR PROJECT, project_clear) and the power-on (main.c, with
 * RESTORE LAST OFF): the six tracks their power-on sound (0.9.9: TRK_DEF's engine and preset, dry: ui.c power_sound_of); no
 * steps, automation or locks; the mix, the global effects, the tempo and the SLICER at their defaults; the song empty,
 * the macros at 0, the punch-in lane clear, the factory DRUM-X kit (X-MOD, TONE off, nothing muted), every FM6 patch
 * the init voice. What is saved (projects, user presets) and the setup (CLOCK, TUNE, MIDI, ROUTE, the project slot,
 * MENU) stay */
static __attribute__((noinline)) void system_init(void)   /* (snd8: out of its callers' recorded code) */
{
    static const uint8_t KEEP[5] = {G_CLOCK, G_TUNE, G_MIDI, G_ROUTE, G_SLOT};
    int16_t kept[5];
    uint32_t i;
    for (i = 0; i < 5u; i++) kept[i] = song.g[KEEP[i]];
    for (i = 0; i < G_COUNT; i++) song.g[i] = GP[i].def;
    tape_v[0] = tape_v[1] = 0;                          /* (snd8) the master's TAPE out */
    eq_v[0] = eq_v[1] = eq_v[2] = eq_v[3] = 0;          /* (p9) its EQ flat */
    genv_s.w[0] = genv_s.w[1] = 0;                      /* (FM V10.8.89) GLOBAL ENVELOPE OFF */
    bal_v = 0;                                          /* (byte-cpu-light) BALANCE off, no NOISE */
    memset(dnz_v, 0, sizeof dnz_v);
    memset(cru_v, 0, sizeof cru_v);                     /* (V10.7.33) no CRUSH */
    cho_mix = 0;                                        /* (FM V10.8.36) CHORUS MIX off */
    fx_gt[0] = fx_gt[1] = 0;                            /* (v1.1b7) GATE off */
    life_defaults(); voice_limits_default();                                    /* (V10.7.34) LIFE as at power-on */
    ott_defaults();                                 /* (BYTE ott) OTT off */
    memset(clay, 0, sizeof clay);                       /* (BYTE) no DRONE CLAY */
    memset(clay_ln, 0, sizeof clay_ln);
    for (i = 0; i < 5u; i++) song.g[KEEP[i]] = kept[i];
    kept[0] = dice_secs;
    chain_defaults(&chain_config);
    live.mode = 0;                                      /* (no rows: PLAY the loop, as at power-on) */
    dice_secs = (uint8_t)kept[0];                       /* (gen6c) whose the sections in flash are: unchanged */
    memset(song_idx.scene[song_cur], 0, sizeof song_idx.scene[song_cur]);
    memset(song_idx.tsrc[song_cur], 0, sizeof song_idx.tsrc[song_cur]);
    memset(song_idx.tvar[song_cur], 0, sizeof song_idx.tvar[song_cur]);
    for (i = 0; i < 4u; i++) macro_v[i] = 0;
    psq_clear();                                        /* (BYTE) PUNCH SEQ empty */
    for (i = 0; i < NTRK; i++) trk[i].seq_fit = 0;
    for (i = 0; i < NTRK; i++) lyr_set(i, "");          /* (0.8.5) no lyrics */
    memcpy(dx_kit, DX_KIT_DEF, sizeof dx_kit);
    memset(dx_mot, 0, sizeof dx_mot);
    memset(split_cfg, 0, sizeof split_cfg);
    dx_tone = 0;
    dx_hands = 0;
    dx_glue = 0;
    memset(dx_snd, 0, sizeof dx_snd);
    memcpy(dx_lay, DX_LAY_DEF, sizeof dx_lay);
    memcpy(dw_kit, DW_DEF, sizeof dw_kit);
    dw_ktone = DW_KTONE_DEF;
    dw_snr_set(DX_KIT_SNR[0]);                          /* (v1.4b2) a new project: the factory kit's SNARE layer */
    memset(dw_kck, 0, sizeof dw_kck); memset(duck_dp, 0, sizeof duck_dp);   /* (v14g) no CLICK DRIVE, MASTER's DUCK */
    memset(dw_crv, 0, sizeof dw_crv);                   /* (v14h) no CURVE */
    dw_tone_set(DW_TN_DEF[0]); dw_flam_set(DW_FM_DEF[0]);   /* (v1.9.7) the factory kit's TONE (the SNARE's body) and FLAM
                                                         * (the CLAP's) */
    memset(macro_f, 0, sizeof macro_f);                 /* (JIANT BYTE) every macro its knob */
    memset(fg_set, 0, sizeof fg_set);                   /* (0.6.52) no FUGUE */
    live_reset();                                       /* (p2) no LIVE modifier (seq_live.c) */
    dx_mute_set(0);
    for (i = 0; i < NTRK; i++) {
        track_t *t = &trk[i];
        motion_clear(t);
        load_begin(t, LOAD_SOUND | LOAD_PAT);
        track_defaults(t);
        power_sound_of(t, i);                         /* (0.9.9: TRK_DEF's sound, dry; was the engine's defaults) */
        motion_clear(t);
        load_end(t);
        pat_sig[i] = steps_sig(t);
        pat_last[i] = 0;
        latch_drop_req |= (uint8_t)(1u << i);
    }
    proj_name[0] = 0;
    ui.force = 1;
}
/* (V10.7.22) SAVE > TOOLS > CLEAR PROJECT (and MENU > INIT SYSTEM: one dialog, CF_INIT_SYS), stopped: the music as at
 * power-on (system_init: every track's steps, automation and sound, the effects, the master, the rows; GEN's GENRE, the
 * hints) and sections A-D empty, no name. The saved project is not touched: the music becomes a draft (as GEN's, nothing
 * written to flash) until SAVE writes it; PROJECTS > LOAD brings the saved one back, UNDO the music before (not A-D) */
static int project_clear(void)                          /* 0 done (the caller: GEN's GENRE, the hints) */
{
    if (transport_busy()) { ui_message("STOP TO CLEAR"); return 1; }   /* (UNDO: marked by the dialog) */
    if (!song_draft && song_draft_begin()) return 1;   /* (it says why) */
    system_init();
    memset(proj_slot, 0, sizeof proj_slot);             /* (a draft's sections too) */
    live.cur = -1;
    proj_cur = PROJ_NO_SLOT;
    ui.song_row = 0;
    ui_message("PROJECT CLEARED");
    return 0;
}
static void undo_mark(void)
{
    undo_gen++;                                         /* (v1.4.8) HOME's ideas: a new UNDO point ends their run */
    project_capture(&proj_scratch);
    undo_ok = (uint8_t)(proj_pack(&undo_st[0], &proj_scratch) ? 1u : 0u);
}
static int undo_do(void);
static int undo_do(void)                                /* 0: done */
{
    char name[PROJ_NAME_LEN + 1u];
    uint8_t cur = proj_cur, play = song.playing;
    if (!undo_ok)
        return 1;
    undo_gen++;                                         /* (v1.4.8: and UNDO) */
    project_capture(&proj_scratch);
    if (!proj_pack(&undo_st[1], &proj_scratch) || !proj_import(&proj_scratch, &undo_st[0], sizeof undo_st[0]))
        return 1;
    str_cpy(name, proj_name, sizeof name);
    {
        int rc;
        proj_lfo_keep = 1;                              /* (0.9.18: it plays on, MODE FREE's LFOs not faded again) */
        rc = project_restore_runtime(&proj_scratch);
        proj_lfo_keep = 0;
        if (rc)
            return 1;
    }
    proj_cur = cur;                                     /* (the project's slot and name stay) */
    str_cpy(proj_name, name, sizeof proj_name);
    undo_st[0] = undo_st[1];                            /* (UNDO again: what it replaced) */
    if (play)
        transport_req = 1;                              /* (the restore stopped it: it plays on) */
    return 0;
}

/* (0.6.65) the sound dice's CANCEL (ui_input.c CF_DICE_SOUND): track k's sound back from the undo mark taken just
 * before the dice; only that track's sound, so the transport and the rest play on. 0 done */
static int undo_sound(uint32_t k)
{
    if (!undo_ok || !proj_import(&proj_scratch, &undo_st[0], sizeof undo_st[0]))
        return 1;
    sound_put(&proj_scratch, k);
    return 0;
}

static void project_load(uint32_t slot)
{
#if FELUCCA_FLASH
    if (flash_ok && !proj_import(&proj_scratch, &proj_slot[slot & 3u], sizeof(project_store_t))) proj_fetch(slot);
#endif
    if (!proj_import(&proj_scratch, &proj_slot[slot & 3u], sizeof(project_store_t))) { ui_message("EMPTY SLOT"); return; }
    proj_bound(&proj_scratch);                          /* a retained RAM slot of an older format: as from flash */
    if (!project_restore_runtime(&proj_scratch)) {
        proj_cur = (uint8_t)(slot & 3u);
        live.cur = (int8_t)(slot & 3u);                 /* (0.6.12: the section playing) */
    }
}

/* settings + learned panel table: one flash object. The flash copy wins at
 * boot (the .noinit copies are garbage after a power-off). */
#include "settings_persist.c"
#if FELUCCA_FLASH
static persist_t persist_saved;
static uint8_t persist_pending;                 /* 1 requested, 2 waiting after a flash error */
static uint32_t persist_retry_ms;
#endif

static void song_index_load(void);                /* song_main.c */
static void song_index_boot(void);

static void persist_boot(void)                    /* before settings_init / panel_init */
{
#if FELUCCA_FLASH
    persist_t p;
    uint32_t f = irq_save();
    {                                                   /* a 1 MiB part, else stay RAM-only: Puya's 0x856014, or
                                                         * 0xB36014 (another maker's, the same type and capacity) in
                                                         * the units sold from late 2026 (the logo on the front). The
                                                         * driver uses only generic SPI NOR commands (9F 05 35 06 20
                                                         * 02 0B), as the stock firmware on those units does */
        uint32_t id = FL_FAR(fl_jedec_ram)();
        flash_ok = (uint8_t)((id == 0x856014u) | (id == 0xB36014u) << 1);   /* (2: MENU > PANEL AUTO's B, lcd.c) */
    }
    irq_restore(f);
    if (!flash_ok)
        return;
    {
        int n = st_load(OBJ_SETTINGS, &p, sizeof p);
        if (settings_import(&p, n)) {
            persist_saved = p;
            memcpy(&xa.ep, &p.favorites.form[28], 4);  /* (v1.7.0) ALIEN's radio EPOCH */
            settings_jiant_once(&p);               /* (0.6.81: the saved copy without the mark: saved again later) */
        }                                          /* (none saved: the defaults; V10.7.23: no SKIN AIR to set) */
    }
    song_index_load();                             /* the current song: whose sections fill the slots */
    {   /* projects: fill empty RAM slots from flash, so the slot list is right after power-on */
        uint32_t i;
        for (i = 0; i < 4u; i++)
            if (!proj_import(&proj_scratch, &proj_slot[i], sizeof(project_store_t)))
                proj_fetch(i);
    }
    song_index_boot();                             /* the current song's rows */
    up_boot();                                     /* user presets */
    wt_power_on();                                 /* (v1.3b5) the user wavetables */
#endif
}

static int project_used(uint32_t slot) { return proj_import(&proj_scratch, &proj_slot[slot & 3u], sizeof(project_store_t)); }

/* (V10.17) SAVE > PART SLOTS > ERASE: section slot of the open project (song) empty again, in RAM and in flash (both
 * copies' sectors erased: EMPTY, and the LIBRARY's chip dark); the music playing stays as it is. Stopped only (a flash
 * erase). 0 done */
static int project_erase(uint32_t slot)
{
    return song_erase_parts(song_cur, 1u << (slot & 3u));
}

/* (0.8.5) SAVE > LIBRARY: project n's sections stored (a bit each) and its section A's name (b, PROJ_NAME_LEN + 1),
 * from the flash: the newer valid header of each section's two copies, and the name's 12 bytes of section A's
 * payload (today's 3840-byte store; an older one: no name). No payload read, no CRC: a picture, not a load (reads of a
 * few bytes in st_read's short IRQ-off windows; the UI asks for one project a frame). The project open: its RAM copy */
static uint32_t lib_scan(uint32_t n, char *b)
{
    uint32_t k, m = 0;
    b[0] = 0;
    if (n == song_cur && !song_draft) {
        for (k = 0; k < 4u; k++)
            m |= (uint32_t)project_used(k) << k;
        if (m & 1u)
            (void)project_name(0, b);
        return m;
    }
#if FELUCCA_FLASH
    if (!flash_ok || n >= NSONG)
        return 0;
    for (k = 0; k < 4u; k++) {
        uint32_t obj = n ? OBJ_SONG1 + (n - 1u) * 4u + k : OBJ_PROJECT0 + k;
        st_hdr_t ha, hb;
        int va = st_head(obj, 0, &ha) == 0, vb = st_head(obj, 1, &hb) == 0, c;
        if (!va && !vb)
            continue;
        m |= 1u << k;
        c = vb && (!va || (hb.seq != ha.seq && hb.seq - ha.seq < 0x80000000u));
        if (!(c ? hb.len : ha.len)) { m &= ~(1u << k); continue; }
        if (!k && (c ? hb.len : ha.len) == PROJ_STORE_SIZE) {
            uint8_t nm[PROJ_NAME_LEN];
            if (!st_read(st_sector(obj, (uint32_t)c) + ST_PAYLOAD_OFF + PROJ_NAME_OFF, nm, sizeof nm))
                (void)proj_name_get(b, nm);
        }
    }
#endif
    return m;
}
static uint32_t lib_gen(void) { return proj_wire_gen + song_cur * 977u; }   /* (a project written, loaded, renamed; another open) */

#include "song_main.c"                          /* the song: the main loop's part (song_chain.c) */

static void settings_poll(void)
{
#if FELUCCA_FLASH
    persist_t p;
    if (xa.epw) { xa.epw = 0; persist_pending = 1; }    /* (v1.7.0) ALIEN's EPOCH, once a power-on */
    if (!persist_pending || !flash_ok || transport_busy() ||
        (persist_pending == 2u && (uint32_t)(fm1_ms - persist_retry_ms) < 1000u))
        return;
    p = persist_saved;
    settings_export(&p);
    if (!memcmp(&p, &persist_saved, sizeof p)) {
        persist_pending = 0;
        return;                                    /* unchanged: no erase cycle */
    }
    if (st_save(OBJ_SETTINGS, &p, sizeof p) == 0) {
        persist_saved = p;
        persist_pending = 0;
    } else {
        persist_pending = 2;
        persist_retry_ms = fm1_ms;
    }
#endif
}

static void settings_save(void)
{
#if FELUCCA_FLASH
    persist_pending = 1;
#endif
    settings_poll();
}

/* The autosave (1.2, Discussion #130): the music as it is (what a project holds: every track's sound, steps, LEN DIV
 * SWING GATE, mix, the song, the automation and locks, the FM6 patches, the name) kept in its own storage object
 * (OBJ_AUTOSAVE, A/B at 0xE5000 / 0xE6000, never one of the four project slots), and put back at power-on
 * (autosave_boot) with MENU > SYSTEM > RESTORE LAST ON (the default). Flash wear: a 4 KiB erase per write, the two
 * sectors taking turns, so a write only when
 *   - something a project holds changed since the last one (autosave_sig: a hash of those values, no copy; not the
 *     selected track, nor the PROJECT page's own controls),
 *   - and it has stayed the same for AS_IDLE_MS (10 s) with the transport stopped, no key or button down, no voice
 *     sounding and no editor transfer (a backup or a sample: autosave_hold); an erase stops the audio for its
 *     ~40 ms, as every save does, so it never happens while anything plays,
 *   - and at least AS_GAP_MS (60 s) after the one before (AS_RETRY_MS after a failed write).
 * So at most one write a minute while editing, none while playing or idle: about 100,000 erase cycles per sector
 * give over 200,000 writes, a write a minute for 8 hours a day for over a year, far more with real pauses.
 * RESTORE LAST OFF writes none (and restores none). Never after a crash, a hang or a failed boot (main.c): the music
 * that was playing then could be what crashed. Checked every AS_POLL_MS; the main loop only (never the audio ISR) */
#define AS_POLL_MS 250u
#define AS_IDLE_MS 10000u
#define AS_GAP_MS 60000u
#define AS_RETRY_MS 30000u
static struct {
    uint32_t saved, seen;                        /* the signature written last (or loaded at power-on), seen last */
    uint32_t t, last, poll;                      /* fm1_ms: seen changed / busy, the last write, the last check */
    uint32_t writes;                             /* (written since power-on: the host tests count them) */
    uint8_t wrote, err;                          /* a write since power-on (last is valid); the last one failed */
} as __attribute__((section(".pool"), aligned(4)));


/* what an autosave would hold, hashed (no copy, no RAM): project_capture's values */
static uint32_t autosave_sig(void)
{
    uint32_t h = 2166136261u, i, j;
    h = as_mix(h, split_cfg, sizeof split_cfg);
    for (i = 0; i < NTRK; i++) {
        const track_t *t = &trk[i];
        for (j = 0; j < P_COUNT; j++) {
            int16_t v = motion_base_value(t, j);
            h = as_mix(h, &v, sizeof v);
        }
        h = as_mix(h, &t->seq_fit, 1);
        h = as_mix(h, &t->eng_req, 1);
        h = as_mix(h, &t->preset, 1);
        h = as_mix(h, t->step, sizeof t->step);
    }
    for (i = 0; i < G_COUNT; i++)
        if (i != G_SLOT && i != G_LOAD && i != G_SAVE) {
            int16_t v = mom_base(MOM_G, i, i == G_DJF ? motion_djf_value() : song.g[i]);   /* (0.9.1: the knob's, not its records') */
            h = as_mix(h, &v, sizeof v);
        }
    h = as_mix(h, &motion, sizeof motion);
    h = as_mix(h, &chain_config, sizeof chain_config);
    h = as_mix(h, lyr_txt, sizeof lyr_txt);             /* (0.8.5) VOICE's lyrics */
    h = as_mix(h, &psq, sizeof psq);                    /* (BYTE) PUNCH SEQ */
    h = as_mix(h, eq_v, sizeof eq_v);                   /* the master's EQ and TAPE (an EQ change alone: */
    h = as_mix(h, genv_v, sizeof genv_v);               /* (FM V10.8.89) GLOBAL ENVELOPE */
    for (i = 0; i < NTRK; i++)
        h = as_mix(h, &trk[i].ax, sizeof trk[i].ax);    /* (v1.5.0) the ARP's new settings */
    {                                                   /* (v141) ALIEN's captures (REC, ERASE alone: autosaved too; they
                                                         * live in the parts' COMB lines, not in project_t) */
        uint32_t t;
        for (t = 0; t < NTRK; t++)
        h = as_mix(h, xa_caps, sizeof xa_caps);         /* (v1.7.0) ALIEN's */
        h = as_mix(h, &xa.hfree, 1u);                   /* (v1.9.0) its HARM */
        h = as_mix(h, xa_pm, sizeof xa_pm);             /* (v1.9.9) its pads' MODS */
    }
    h = as_mix(h, tape_v, sizeof tape_v);               /* autosaved, RESTORE LAST gives it back) */
    h = as_mix(h, &bal_v, sizeof bal_v);                /* (V10.7.30) BALANCE, NOISE */
    h = as_mix(h, dnz_v, sizeof dnz_v);
    h = as_mix(h, cru_v, sizeof cru_v);                 /* (V10.7.33) CRUSH */
    h = as_mix(h, ott_v, sizeof ott_v);                 /* (BYTE ott) OTT */
    h = as_mix(h, &cho_mix, sizeof cho_mix);            /* (FM V10.8.36) CHORUS MIX */
    h = as_mix(h, fx_gt, sizeof fx_gt);                 /* (v1.1b7) GATE */
    h = as_mix(h, life_v, sizeof life_v);               /* (V10.7.34) LIFE */
    h = as_mix(h, vis_id, sizeof vis_id);               /* (visgen) HOME > VIS's song */
    return as_mix(h, proj_name, sizeof proj_name);
}

/* nothing going on that an erase (the audio stopped ~40 ms) would be heard in, or would race */
static int autosave_quiet(void)
{
    uint32_t k, i;
    if (transport_busy() || fm1_in.notes || fm1_in.buttons)
        return 0;
    for (k = 0; k < NTRK; k++)
        for (i = 0; i < NVOICE; i++)
            if (trk[k].v[i].active)
                return 0;
    return 1;
}

static void autosave_hold(void) { as.t = fm1_ms; }   /* the editor's transfers: their staging RAM is proj_wire */

/* main loop, every pass (after settings_poll) */
/* (JIANT 0.6) how full the music is for a section (FUNC): 1.5 s after the last change, once, said at 90 % and when it
 * no longer fits (a section store or a save would say PART FULL; what is stored stays). Main loop, autosave_poll */
static struct { uint32_t sig, t; uint8_t due, said; } proj_fill;
static uint32_t proj_fill_pct(void)
{
    project_capture(&proj_scratch);
    return proj_packed_size(&proj_scratch) * 100u / PROJC_PFX_OFF;
}
static void proj_fill_poll(uint32_t sig)
{
    if (sig != proj_fill.sig) {
        proj_fill.sig = sig;
        proj_fill.t = fm1_ms;
        proj_fill.due = 1;
    } else if (proj_fill.due && fm1_ms - proj_fill.t >= 1500u) {
        uint32_t pct = proj_fill_pct();
        proj_fill.due = 0;
        if (pct > 100u && proj_fill.said < 2u)
            ui_message("TOO FULL TO SAVE");
        else if (pct >= 90u && pct <= 100u && !proj_fill.said)
            ui_message("PART 90% FULL");
        proj_fill.said = (uint8_t)(pct > 100u ? 2u : pct >= 90u ? (proj_fill.said ? proj_fill.said : 1u) : pct < 85u ? 0u : proj_fill.said);
    }
}
static __attribute__((noinline)) void autosave_poll(void)
{
    static uint32_t fill_poll;
    if (fm1_ms - fill_poll >= 250u) {                   /* (JIANT 0.6) how full the music is, flash or not */
        fill_poll = fm1_ms;
        proj_fill_poll(autosave_sig());
    }
#if FELUCCA_FLASH
    uint32_t sig;
    if (song_draft || !flash_ok || fm1_ms - as.poll < AS_POLL_MS)
        return;
    as.poll = fm1_ms;
    sig = autosave_sig();
    if (sig != as.seen || !autosave_quiet()) {
        as.seen = sig;
        as.t = fm1_ms;
        return;
    }
    if (sig == as.saved || !(ui_prefs & PREF_RESTORE_ON) || fm1_ms - as.t < AS_IDLE_MS ||
        (as.wrote && fm1_ms - as.last < (as.err ? AS_RETRY_MS : AS_GAP_MS)))
        return;
    as.last = fm1_ms;
    as.wrote = 1;
    project_capture(&proj_scratch);
    proj_wire_gen++;
    as.err = !proj_pack(&proj_wire, &proj_scratch) || st_save(OBJ_AUTOSAVE, &proj_wire, sizeof proj_wire) != 0;
    if (!as.err) {
        as.saved = sig;
        as.writes++;
    }
#endif
}

/* power-on, after the defaults (main.c): the autosave becomes the music when `allowed` (no crash, hang or failed boot
 * before) and RESTORE LAST is ON; an autosave that does not load (none, torn, damaged, another format) is ignored.
 * The music now (restored or not) is what is saved: nothing is written until it changes. 1 = restored */
static int autosave_boot(int allowed)
{
    int rc = 0;
#if FELUCCA_FLASH
    if (flash_ok && allowed && (ui_prefs & PREF_RESTORE_ON)) {
        int n;
        proj_wire_gen++;
        n = st_load(OBJ_AUTOSAVE, &proj_wire, sizeof proj_wire);
        if (n > 0 && proj_import(&proj_scratch, &proj_wire, n)) {
            proj_bound(&proj_scratch);
            if (!project_restore_runtime(&proj_scratch)) {
                ui_message("RESTORED");
                rc = 1;
            }
        }
    }
#else
    (void)allowed;
#endif
    as.saved = as.seen = autosave_sig();
    as.t = fm1_ms;
    return rc;
}

#if FELUCCA_FLASH
_Static_assert(sizeof(project_store_t) <= ST_PAYLOAD_MAX, "project does not fit one flash sector");
_Static_assert(sizeof(persist_t) <= ST_PAYLOAD_MAX, "settings do not fit one flash sector");
#endif
#endif /* PROJ_HOST */


