/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Juan Ignacio Antonucci (Juan Jiant) */
/* (v1.4a2) ALIEN's composer (eng_alien.c plays what it writes): a station's song from (dial, BIAS, WILD, WORLD, the
 * song's number), on the main loop. Included by ui_input.c after gen.c: the song knowledge is GEN's (gen_tables.c: the
 * drum maps, the bass archetypes, the progressions, the arps, the stabs), one copy for both; ALIEN adds its styles (the
 * ones GEN has not: ambient, drone, dream pop, synth pop, disco, dub, dub techno, chip, lo-fi, jazz, bossa, folk,
 * industrial, field radio), its forms, motifs and the timbres (WAVE's formulas, drawn into the part's table).
 *
 * The dial is a ring of styles, neighbours related (ambient, drone, dream pop, synth pop, disco, house .. techno .. EBM,
 * electro, breaks, drum & bass, IDM, chip, hip hop, lo-fi, jazz, bossa, folk, cumbia, reggaeton, phonk, industrial,
 * field radio, back to ambient); a station near a border borrows from the next style. A station's next songs drift to
 * its neighbours now and then (a radio's format). WILD: tame (plain forms, the genre's first ways) to wild (modes,
 * borrowed chords, polyrhythm, more MODs, the forms shuffled). */

/* ALIEN's own drum maps (the styles GEN has none for), as GEN writes its: 8 lanes BD SD CP CH OH TM RS CB, 16 levels */
enum { AM_ONEDROP = 100, AM_JAZZ, AM_BOSSA, AM_FOLK, AM_CHIP, AM_GABBER, AM_NONE = 0xFF };
static const char *const AL_OWN_MAP[6][8] = {
    {"........X.......", "", "", "7.5.7.5.7.5.7.5.", "..............6.", "", "........9.......", ""},
    {"3...3...3...3...", "....2..3....2.3.", "", "....7.......7...", "9...7.5.9...7.5.", "", "", ""},
    {"X..6X...X..6X...", "", "", "5353535353535353", "", "", "9..9..9...9..9..", ""},
    {"X.......X.....5.", "", "....8.......8...", "5.4.5.4.5.4.5.4.", "", "..........4.....", "", ""},
    {"X.....6...X.....", "....X.......X...", "", "7.7.7.7.7.7.7.7.", "", "", "", "............5..."},
    {"X...X...X...X...", "", "....9.......9...", "6.8.6.8.6.8.6.8.", "..9...9...9...9.", "", "", ""}};
/* the timbres: WAVE's formulas (eng_wave.c WAVE_Wnn_TEXT), drawn here at 64 points with their position A */
enum { AT_SINE, AT_FM2, AT_FMR, AT_TRISY, AT_SAWSQ, AT_DRIVE, AT_RING, AT_FOLD, AT_ODD, AT_PULSE, AT_STEP, AT_BITS,
       AT_FORMT, AT_SINTR, AT_ORGAN, AT_EP, AT_N };
enum { FO_POP, FO_CLUB, FO_HIPHOP, FO_AMB, FO_JAZZ, FO_LOOP, FO_DNB };
typedef struct {
    char nm[13];
    uint8_t bpm, brange, swing, mode[3];
    uint8_t drum[2], kit, fill, dens;
    uint8_t bass[2], blo;
    uint8_t prog[3], cbars, comp, arp;
    uint8_t mel, form, tim[4];
    uint8_t rev, dly, vox, fl;
    uint8_t meter, fl2, glit, mom;                      /* the bar (0: 16 steps), F2_*, the glitch, MOMENTS (MO_ bits) */
} al_sty_t;
/* modes: 0 MAJ 1 DOR 2 PHRY 3 LYD 4 MIX 5 MIN 6 LOC 7 HARM 8 MEL; kits: 0 909 1 808 2 SOFT 3 CLICK 4 INDUS 5 BREAKS 6 BRUSH
 * 7 CHIP; vox: % of its songs sung (the rest: a DJ now and then) */
#define NO 0xFFu
#define MB_AMB 1u
#define MB_HARD 2u
#define MB_GL 4u
#define MB_CH 8u
static const al_sty_t AL_STY[] = {
    {"DEEP AMBIENT", 56, 14, 0, {3, 1, 5}, {NO, NO}, 2, FL_NONE, 0, {BA_PEDAL, BA_PEDAL}, 33, {PR_SUS, PR_ONE, PR_DREAM}, 4, CS_DRONE, AP_GLASS,
     ML_SPARSE, FO_AMB, {AT_SINE, AT_ODD, AT_SINTR, AT_FM2}, 100, 60, 10, AF_NODRUM | AF_WOB, 0, F2_DMOD | F2_CHOIR, 0, MB_CH},
    {"AMBIENT", 72, 16, 0, {3, 0, 1}, {NO, NO}, 2, FL_NONE, 0, {BA_PEDAL, BA_PEDAL}, 36, {PR_DREAM, PR_PROG1, PR_SUS}, 4, CS_SWELL, AP_GLASS,
     ML_SPARSE, FO_AMB, {AT_SINE, AT_ODD, AT_SINTR, AT_FM2}, 95, 50, 15, AF_NODRUM | AF_WOB, 0, F2_DMOD | F2_CHOIR, 0, MB_CH},
    {"DRONE", 60, 12, 0, {1, 2, 5}, {NO, NO}, 2, FL_NONE, 0, {BA_PEDAL, BA_PEDAL}, 33, {PR_ONE, PR_SUS, PR_PHRY}, 4, CS_DRONE, NO,
     ML_SPARSE, FO_AMB, {AT_SINE, AT_RING, AT_FOLD, AT_BITS}, 100, 40, 5, AF_NODRUM | AF_FORM, 0, F2_DMOD, 0, MB_CH},
    {"CHANT", 62, 10, 0, {1, 2, 5}, {NO, NO}, 2, FL_NONE, 0, {BA_PEDAL, BA_PEDAL}, 33, {PR_ONE, PR_SUS, PR_PHRY}, 4, CS_DRONE, NO,
     ML_SPARSE, FO_AMB, {AT_SINE, AT_RING, AT_FORMT, AT_SINE}, 100, 40, 70, AF_NODRUM, 0, F2_MONK | F2_DMOD, 0, MB_CH | MB_AMB},
    {"DREAM POP", 92, 14, 0, {0, 3, 4}, {DM_DREAM, DM_DREAM}, 2, FL_TOM, 70, {BA_ROCK8, BA_PUMP8}, 36, {PR_DREAM, PR_DREAM2, PR_50S}, 2, CS_HOLD, AP_UPDOWN,
     ML_VOCAL, FO_POP, {AT_SAWSQ, AT_ODD, AT_SINTR, AT_PULSE}, 80, 45, 75, AF_WOB, 0, F2_CHOIR, 0, MB_CH | MB_AMB},
    {"SYNTH POP", 116, 10, 0, {0, 5, 4}, {DM_SYN80, DM_SYN80}, 0, FL_ROLL, 85, {BA_PUMP8, BA_OCTBNC}, 36, {PR_50S, PR_FAM + 3, PR_AEOL}, 1, CS_PULSE, AP_UP,
     ML_VOCAL, FO_POP, {AT_PULSE, AT_SAWSQ, AT_PULSE, AT_FMR}, 45, 35, 75, 0, 0, F2_CHOIR, 0, MB_CH},
    {"DISCO", 118, 8, 10, {1, 4, 5}, {DM_HOUSE, DM_HOUSE}, 0, FL_ROLL, 95, {BA_OFFOCT, BA_BOUNCE}, 36, {PR_I_IV, PR_FAM + 2, PR_I_VI}, 1, CS_STAB, AP_BROKEN,
     ML_HOOK, FO_POP, {AT_FM2, AT_ODD, AT_SAWSQ, AT_PULSE}, 40, 30, 50, AF_PUMP, 0, F2_CHOIR, 0, MB_AMB},
    {"HOUSE", 124, 6, 30, {1, 5, 0}, {DM_HOUSE, DM_HOUSE}, 0, FL_ROLL, 100, {BA_OFFBEAT, BA_BOUNCE}, 36, {PR_I_IV, PR_I_VI, PR_NSOUL}, 1, CS_STAB, AP_BROKEN,
     ML_HOOK, FO_CLUB, {AT_FM2, AT_ORGAN, AT_SAWSQ, AT_PULSE}, 40, 30, 35, AF_PUMP, 0, F2_CHOIR, 0, MB_AMB},
    {"DEEP HOUSE", 121, 6, 35, {1, 5, 1}, {DM_DEEP, DM_DEEP}, 1, FL_DROP, 95, {BA_DEEPWALK, BA_OFFBEAT}, 36, {PR_I_IV, PR_JAZZ, PR_NSOUL}, 2, CS_STAB, AP_UPDOWN,
     ML_SPARSE, FO_CLUB, {AT_SINE, AT_EP, AT_SINTR, AT_FM2}, 60, 50, 30, AF_PUMP, 0, F2_DMOD, 0, MB_AMB | MB_CH},
    {"DUB", 74, 10, 30, {5, 1, 4}, {AM_ONEDROP, AM_ONEDROP}, 2, FL_TOM, 90, {BA_FIFTHS, BA_DEEPWALK}, 33, {PR_I_IV, PR_I_VII, PR_ONE}, 2, CS_SKANK, NO,
     ML_SPARSE, FO_LOOP, {AT_SINE, AT_ORGAN, AT_PULSE, AT_FM2}, 60, 90, 20, 0, 0, F2_DMOD, 1, MB_AMB},
    {"DUB TECHNO", 120, 6, 0, {5, 1, 5}, {DM_TECHNO, DM_TECHNO}, 3, FL_NONE, 95, {BA_MT1, BA_OFFBEAT}, 29, {PR_MSTAB, PR_I_IV, PR_ONE}, 4, CS_DUB, NO,
     ML_NONE, FO_CLUB, {AT_SINE, AT_ODD, AT_SINE, AT_FM2}, 75, 85, 5, AF_PUMP, 0, F2_DMOD, 0, MB_AMB},
    {"MINIMAL", 127, 4, 10, {5, 1, 5}, {DM_TECHNO, DM_TECHNO}, 3, FL_NONE, 100, {BA_MT1, BA_MT2}, 29, {PR_MSTAB, PR_MSTAB, PR_ONE}, 4, CS_STAB, AP_PULSE,
     ML_NONE, FO_CLUB, {AT_SINE, AT_FMR, AT_TRISY, AT_PULSE}, 35, 40, 5, 0, 0, F2_EUCLID, 1, MB_GL},
    {"TECHNO", 132, 6, 0, {5, 2, 1}, {DM_TECHNO, DM_EBM4}, 4, FL_ROLL, 100, {BA_PSY, BA_ROLL16}, 33, {PR_ONE, PR_PHRY, PR_I_VII}, 4, CS_STAB, AP_PULSE,
     ML_RIFF, FO_CLUB, {AT_FOLD, AT_DRIVE, AT_FMR, AT_PULSE}, 35, 30, 5, AF_PUMP, 0, F2_EUCLID, 1, MB_HARD | MB_GL},
    {"HARD TECHNO", 150, 10, 0, {2, 5, 7}, {DM_HARD, DM_HARD}, 4, FL_DROP, 100, {BA_PSY, BA_ROLL16}, 33, {PR_ONE, PR_PHRY, PR_I_VII}, 4, CS_STAB, AP_OCTAVES,
     ML_RIFF, FO_CLUB, {AT_DRIVE, AT_DRIVE, AT_FOLD, AT_PULSE}, 25, 25, 5, AF_HEAVY, 0, F2_GABBER, 1, MB_HARD},
    {"GABBER", 192, 30, 0, {5, 2, 7}, {AM_GABBER, AM_GABBER}, 8, FL_KICK16, 100, {BA_PSY, BA_OFFBEAT}, 33, {PR_AEOL, PR_ANDAL, PR_ONE}, 2, CS_STAB, AP_OCTAVES,
     ML_RIFF, FO_CLUB, {AT_DRIVE, AT_DRIVE, AT_FOLD, AT_PULSE}, 25, 15, 25, AF_HEAVY, 0, F2_GABBER | F2_CHOPS, 2, MB_HARD | MB_AMB},
    {"EBM", 124, 10, 0, {2, 5, 2}, {DM_EBM, DM_EBM2}, 4, FL_NONE, 100, {BA_NITZER1, BA_DAF}, 33, {PR_ONE, PR_PHRY, PR_I_VI}, 4, CS_STAB, AP_SEQ,
     ML_RIFF, FO_LOOP, {AT_SAWSQ, AT_DRIVE, AT_SAWSQ, AT_PULSE}, 15, 25, 30, AF_HEAVY, 0, 0, 0, MB_HARD},
    {"ELECTRO", 130, 6, 0, {5, 2, 5}, {DM_ELECTRO, DM_ELECTRO}, 1, FL_TOM, 100, {BA_ROTHER, BA_SYNTHW}, 36, {PR_ELEC, PR_I_VII, PR_ELEC}, 1, CS_STAB, AP_OCTAVES,
     ML_HOOK, FO_CLUB, {AT_PULSE, AT_SAWSQ, AT_PULSE, AT_BITS}, 25, 35, 40, 0, 0, F2_CHOPS, 1, MB_GL},
    {"BREAKBEAT", 132, 10, 6, {5, 1, 2}, {DM_BREAKS, DM_FUNKY}, 5, FL_LINEAR, 100, {BA_SEQ16, BA_JUNGLE}, 33, {PR_ONE, PR_I_IV, PR_I_VI}, 2, CS_STAB, AP_UPDOWN,
     ML_HOOK, FO_LOOP, {AT_SAWSQ, AT_ODD, AT_FMR, AT_PULSE}, 40, 30, 20, 0, 0, F2_CRUSH, 2, MB_GL | MB_HARD},
    {"DRUM & BASS", 174, 4, 0, {5, 1, 5}, {DM_DNB, DM_DNB}, 5, FL_LINEAR, 100, {BA_DNB, BA_JUNGLE}, 29, {PR_I_VI, PR_DEEP4, PR_MINOR4}, 2, CS_SPARSE, AP_BROKEN,
     ML_SPARSE, FO_DNB, {AT_SINE, AT_ODD, AT_SINTR, AT_FM2}, 40, 40, 25, 0, 0, F2_DMOD, 1, MB_AMB | MB_GL | MB_HARD},
    {"BREAKCORE", 182, 24, 0, {5, 1, 7}, {DM_AMEN, DM_THINK}, 9, FL_ROLL, 100, {BA_DNB, BA_WOBBLE}, 29, {PR_AEOL, PR_I_VI, PR_EPIC}, 2, CS_HOLD, AP_UPDOWN,
     ML_HOOK, FO_DNB, {AT_SAWSQ, AT_ODD, AT_PULSE, AT_BITS}, 50, 30, 30, AF_HEAVY, 0, F2_CHOPS | F2_CRUSH | F2_GABBER, 7, MB_AMB | MB_HARD | MB_GL | MB_CH},
    {"DRILL N BASS", 168, 16, 0, {1, 5, 0}, {DM_FUNKY, DM_AMEN}, 9, FL_LINEAR, 100, {BA_DNB, BA_JUNGLE}, 29, {PR_JAZZ2, PR_NSOUL, PR_DEEP4}, 2, CS_COMP, AP_CYCLE5,
     ML_JAZZ, FO_DNB, {AT_SINE, AT_EP, AT_FMR, AT_BITS}, 40, 40, 10, 0, 0, F2_CRUSH | F2_EUCLID, 5, MB_GL | MB_AMB},
    {"IDM", 168, 8, 0, {5, 2, 1}, {DM_AMEN, DM_THINK}, 3, FL_ROLL, 90, {BA_ACID, BA_ANGULAR}, 33, {PR_MINOR4, PR_IDM2, PR_DEEPVI}, 2, CS_SPARSE, AP_CYCLE5,
     ML_CHIP, FO_LOOP, {AT_FM2, AT_EP, AT_BITS, AT_STEP}, 45, 50, 10, AF_FORM, 0, F2_CHOPS | F2_CRUSH | F2_EUCLID, 4, MB_GL | MB_AMB},
    {"GLITCH", 124, 50, 0, {5, 2, 6}, {DM_AMEN, DM_THINK}, 3, FL_ROLL, 95, {BA_ACID, BA_ANGULAR}, 33, {PR_MINOR4, PR_IDM1, PR_IDM2}, 2, CS_SPARSE, AP_CYCLE5,
     ML_CHIP, FO_LOOP, {AT_FM2, AT_BITS, AT_STEP, AT_BITS}, 40, 50, 30, AF_FORM, 0, F2_CHOPS | F2_CRUSH | F2_EUCLID | F2_DRIFT, 6, MB_GL | MB_AMB | MB_HARD},
    {"WEIRD BEAT", 112, 36, 10, {1, 2, 4}, {DM_BREAKS, DM_THINK}, 5, FL_LINEAR, 95, {BA_SEQ16, BA_ANGULAR}, 33, {PR_IDM2, PR_MINOR4, PR_PHRY}, 2, CS_BROKEN, AP_CYCLE3,
     ML_HOOK, FO_LOOP, {AT_FMR, AT_PULSE, AT_TRISY, AT_BITS}, 40, 45, 30, 0, 14, F2_EUCLID | F2_DRIFT, 2, MB_GL | MB_AMB},
    {"CHIP", 140, 20, 0, {0, 5, 4}, {AM_CHIP, AM_CHIP}, 7, FL_ROLL, 100, {BA_OCTBNC, BA_SYNTHW}, 36, {PR_50S, PR_CYCLE, PR_AEOL}, 1, CS_PULSE, AP_UP,
     ML_CHIP, FO_POP, {AT_PULSE, AT_PULSE, AT_PULSE, AT_STEP}, 15, 20, 10, AF_FORM, 0, F2_CRUSH, 2, MB_GL},
    {"HIP HOP", 88, 8, 40, {5, 1, 7}, {DM_BOOMBAP, DM_BOOMBAP}, 5, FL_HAT, 100, {BA_DUST, BA_DEEPWALK}, 33, {PR_NSOUL, PR_NSOUL2, PR_I_IV}, 2, CS_HOLD, NO,
     ML_SPARSE, FO_HIPHOP, {AT_SINE, AT_EP, AT_SINTR, AT_FM2}, 30, 30, 60, 0, 0, F2_CHOPS, 1, MB_GL},
    {"LO-FI", 78, 8, 45, {1, 0, 5}, {DM_BOC, DM_BOC}, 2, FL_NONE, 90, {BA_DEEPWALK, BA_DUST}, 33, {PR_JZ + 3, PR_NSOUL, PR_TURN}, 2, CS_COMP, NO,
     ML_SPARSE, FO_LOOP, {AT_SINE, AT_EP, AT_SINTR, AT_FM2}, 55, 40, 10, AF_WOB, 0, F2_DMOD | F2_CRUSH, 1, MB_AMB},
    {"JAZZ", 132, 30, 55, {0, 1, 0}, {AM_JAZZ, AM_JAZZ}, 6, FL_NONE, 100, {BA_WALK, BA_WALK2}, 31, {PR_TURN, PR_JAZZ, PR_JAZZ2}, 1, CS_CHARL, NO,
     ML_JAZZ, FO_JAZZ, {AT_SINE, AT_EP, AT_FORMT, AT_FM2}, 40, 15, 30, AF_SW8, 0, 0, 0, 0},
    {"BOSSA", 128, 12, 0, {0, 1, 3}, {AM_BOSSA, AM_BOSSA}, 6, FL_NONE, 100, {BA_BOSSA, BA_BOSSA}, 33, {PR_JAZZ, PR_JZ + 4, PR_I_II}, 2, CS_COMP, NO,
     ML_VOCAL, FO_POP, {AT_SINE, AT_FM2, AT_FORMT, AT_TRISY}, 40, 20, 65, 0, 0, 0, 0, 0},
    {"FOLK", 96, 16, 10, {0, 4, 1}, {AM_FOLK, AM_FOLK}, 6, FL_NONE, 80, {BA_FIFTHS, BA_FIFTHS}, 36, {PR_CYCLE, PR_50S, PR_I_IV}, 2, CS_HOLD, AP_ALBERTI,
     ML_VOCAL, FO_POP, {AT_SINE, AT_TRISY, AT_FORMT, AT_TRISY}, 45, 20, 85, 0, 0, F2_CHOIR, 0, MB_CH},
    {"CUMBIA", 84, 8, 10, {5, 0, 5}, {DM_CUMBIA, DM_CUMB3}, 0, FL_ROLL, 100, {BA_CUMBIA, BA_CUMB3}, 33, {PR_CYCLE, PR_I_V, PR_I_IV}, 1, CS_SKANK, AP_ALBERTI,
     ML_HOOK, FO_POP, {AT_FM2, AT_ORGAN, AT_ODD, AT_PULSE}, 35, 25, 60, 0, 0, F2_CHOIR, 0, 0},
    {"REGGAETON", 94, 4, 0, {5, 5, 2}, {DM_REGG, DM_REGG2}, 1, FL_HAT, 100, {BA_REGG, BA_RGTRES}, 29, {PR_AEOL, PR_I_VI, PR_EPIC}, 1, CS_HOLD, AP_BROKEN,
     ML_VOCAL, FO_HIPHOP, {AT_SINE, AT_ODD, AT_PULSE, AT_PULSE}, 30, 25, 70, AF_HEAVY, 0, F2_CHOPS, 1, MB_GL},
    {"PHONK", 140, 14, 0, {2, 5, 2}, {DM_PHONK, DM_PHONK2}, 1, FL_HAT, 100, {BA_WOBBLE, BA_PH808}, 29, {PR_ONE, PR_I_VI, PR_PHRY}, 2, CS_SPARSE, AP_CHOP,
     ML_RIFF, FO_HIPHOP, {AT_SINE, AT_ODD, AT_BITS, AT_STEP}, 30, 25, 35, AF_HEAVY | AF_FORM, 0, F2_CHOPS | F2_CRUSH, 2, MB_HARD | MB_GL},
    {"INDUSTRIAL", 118, 30, 0, {2, 6, 5}, {DM_METAL, DM_EBM3}, 4, FL_DROP, 95, {BA_PEDAL, BA_PSY}, 29, {PR_ONE, PR_PHRY, PR_ONE}, 4, CS_DRONE, NO,
     ML_NONE, FO_LOOP, {AT_DRIVE, AT_RING, AT_BITS, AT_BITS}, 45, 35, 20, AF_HEAVY | AF_FORM, 0, F2_CRUSH | F2_DMOD, 2, MB_HARD | MB_AMB},
    {"NOISE WALL", 100, 60, 0, {2, 6, 2}, {DM_METAL, DM_EBM3}, 4, FL_DROP, 90, {BA_PEDAL, BA_PSY}, 29, {PR_ONE, PR_PHRY, PR_ONE}, 4, CS_DRONE, NO,
     ML_NONE, FO_LOOP, {AT_DRIVE, AT_RING, AT_BITS, AT_BITS}, 60, 50, 10, AF_HEAVY | AF_FORM, 0, F2_CRUSH | F2_DMOD, 4, MB_HARD | MB_AMB | MB_GL},
    {"FIELD RADIO", 90, 30, 0, {2, 6, 1}, {NO, NO}, 2, FL_NONE, 0, {BA_PEDAL, BA_PEDAL}, 33, {PR_ONE, PR_SUS, PR_ONE}, 4, CS_DRONE, NO,
     ML_NONE, FO_AMB, {AT_SINE, AT_RING, AT_STEP, AT_BITS}, 70, 60, 5, AF_NODRUM | AF_FORM, 0, F2_DMOD, 0, MB_AMB | MB_CH},
};
#undef NO
#define AL_NSTY (sizeof AL_STY / sizeof AL_STY[0])
static const char *al_sty_nm(uint32_t s) { return AL_STY[s % AL_NSTY].nm; }

/* the forms: sections as type | bars code << 4 (0: 2 bars, 1: 4, 2: 8, 3: 16) */
#define SB(t, b) (uint8_t)((t) | (b) << 4)
static const uint8_t AL_FORM[7][2][12] = {
    {{SB(SE_INTRO, 1), SB(SE_VERSE, 2), SB(SE_CHORUS, 2), SB(SE_VERSE, 2), SB(SE_CHORUS, 2), SB(SE_BRIDGE, 2), SB(SE_CHORUS, 2), SB(SE_OUTRO, 1)},
     {SB(SE_INTRO, 1), SB(SE_VERSE, 2), SB(SE_PRE, 1), SB(SE_CHORUS, 2), SB(SE_VERSE, 2), SB(SE_PRE, 1), SB(SE_CHORUS, 2), SB(SE_BREAK, 1), SB(SE_CHORUS, 2), SB(SE_OUTRO, 1)}},
    {{SB(SE_INTRO, 2), SB(SE_VERSE, 2), SB(SE_BUILD, 1), SB(SE_DROP, 3), SB(SE_BREAK, 2), SB(SE_BUILD, 1), SB(SE_DROP, 3), SB(SE_OUTRO, 2)},
     {SB(SE_INTRO, 2), SB(SE_VERSE, 3), SB(SE_BREAK, 2), SB(SE_BUILD, 1), SB(SE_DROP, 3), SB(SE_VERSE, 2), SB(SE_OUTRO, 2)}},
    {{SB(SE_INTRO, 1), SB(SE_VERSE, 3), SB(SE_CHORUS, 2), SB(SE_VERSE, 3), SB(SE_CHORUS, 2), SB(SE_OUTRO, 1)},
     {SB(SE_INTRO, 1), SB(SE_CHORUS, 2), SB(SE_VERSE, 3), SB(SE_CHORUS, 2), SB(SE_BRIDGE, 1), SB(SE_VERSE, 2), SB(SE_CHORUS, 2), SB(SE_OUTRO, 1)}},
    {{SB(SE_INTRO, 2), SB(SE_VERSE, 3), SB(SE_BREAK, 2), SB(SE_CHORUS, 3), SB(SE_OUTRO, 2)},
     {SB(SE_INTRO, 2), SB(SE_VERSE, 2), SB(SE_CHORUS, 2), SB(SE_BRIDGE, 2), SB(SE_VERSE, 2), SB(SE_OUTRO, 2)}},
    {{SB(SE_INTRO, 1), SB(SE_VERSE, 2), SB(SE_VERSE, 2), SB(SE_BRIDGE, 2), SB(SE_VERSE, 2), SB(SE_SOLO, 3), SB(SE_VERSE, 2), SB(SE_OUTRO, 1)},
     {SB(SE_INTRO, 1), SB(SE_VERSE, 2), SB(SE_BRIDGE, 2), SB(SE_SOLO, 3), SB(SE_SOLO, 2), SB(SE_VERSE, 2), SB(SE_OUTRO, 1)}},
    {{SB(SE_INTRO, 2), SB(SE_VERSE, 2), SB(SE_CHORUS, 2), SB(SE_VERSE, 2), SB(SE_BREAK, 2), SB(SE_CHORUS, 2), SB(SE_OUTRO, 2)},
     {SB(SE_INTRO, 2), SB(SE_VERSE, 2), SB(SE_BUILD, 1), SB(SE_CHORUS, 2), SB(SE_BREAK, 1), SB(SE_VERSE, 2), SB(SE_CHORUS, 2), SB(SE_OUTRO, 2)}},
    {{SB(SE_INTRO, 3), SB(SE_BUILD, 1), SB(SE_DROP, 3), SB(SE_BREAK, 2), SB(SE_BUILD, 1), SB(SE_DROP, 3), SB(SE_OUTRO, 2)},
     {SB(SE_INTRO, 2), SB(SE_VERSE, 2), SB(SE_BUILD, 1), SB(SE_DROP, 3), SB(SE_BREAK, 2), SB(SE_DROP, 3), SB(SE_OUTRO, 2)}}};
#undef SB
/* the motifs' rhythms: a bar each ('x' a note), the first bar's (the call) and the second's (its end) by the melody's way */
static const char *const AL_RH1[7][6] = {
    {"x...............", "", "", "", "", ""},
    {"x.x.x...x.x.x...", "x...x.x.x...x...", "..x.x.x.x...x...", "x.x...x.x.x.....", "x..x..x.x.x.x...", "x...x...x.x.x.x."},
    {"x..x..x...x.x...", "x.x..x..x.x..x..", "x...x..x..x.x...", "x..x..x.x..x..x.", "x.x.x..x..x.....", "..x..x..x.x.x..."},
    {"x.xx.x.xx.x.x.xx", "x..x..x.x..x..x.", "xx.x.xx.x.xx.x.x", "x.x.xx.x.x.xx.x.", "x...x.x.x...x.x.", "x.x..x.xx..x.x.."},
    {"x.......x.......", "x...........x...", "x.....x.........", "x.......x...x...", "x...x...........", "x.........x....."},
    {"x.x.x.x.x.x.x.x.", "..x.x.x.x.x.x...", "x.x.x...x.x.x.x.", "x...x.x.x.x.x...", "x.x.x.x...x.x.x.", "..x.x.x...x.x.x."},
    {"x.x.x.x.x.x.x.x.", "xxx.x.x.xxx.x.x.", "x.xxx.x.x.xxx.x.", "xx.xxx.xx.xxx.x.", "x.x.x.x.xxxxx.x.", "x.x.xx.xx.x.x.x."}};
static const char *const AL_RH2[7][4] = {
    {"x...............", "", "", ""},
    {"x.x.x...x.......", "x...x.......x...", "x.x.x.x.x.......", "x.......x...x..."},
    {"x..x..x.........", "x.x..x..x.......", "x..x..x...x.....", "x...x..x........"},
    {"x.xx.x.xx.x.x.xx", "x..x..x.x..x..x.", "xx.x.xx.x.xx.x.x", "x.x.xx.x.x.xx.x."},
    {"x...............", "x.......x.......", "x...x...........", "........x......."},
    {"x.x.x.x.x.......", "x.x.x...x.......", "x...x.x.x.x.....", "x.x.x.x.x.x....."},
    {"x.x.x.x.x.x.x...", "x.x.x.x.x.......", "xxx.x.x.x.......", "x.xxx.x.x......."}};
static const int8_t AL_CONT[6][8] = {{0, 1, 2, 3, 2, 1, 0, -1}, {-2, -1, 0, 1, 2, 3, 3, 2}, {3, 2, 1, 0, -1, 0, -1, -2},
                                     {0, 2, 1, 3, 2, 1, 0, 1}, {2, 2, 1, 2, 2, 1, 0, 0}, {0, -1, 1, 0, 2, 1, 3, 2}};
C2_IN static uint32_t al_rh(const char *a, const char *b)     /* two bars as 32 bits (bit i: step i) */
{
    uint32_t m = 0, i;
    for (i = 0; i < 16u && a[i]; i++) m |= (uint32_t)(a[i] == 'x') << i;
    for (i = 0; i < 16u && b[i]; i++) m |= (uint32_t)(b[i] == 'x') << (16u + i);
    return m ? m : 1u;
}
/* a progression of GEN's as the song's chords (degree | quality << 3 | alteration << 6), a chord the mode would make
 * diminished or augmented replaced by its relative a third down */
C2_IN static uint32_t al_prog(uint8_t *o, uint32_t pr, uint32_t mode, uint32_t follow)
{
    const gprog_t *p = &PROG[pr % PR_N];
    uint32_t k, n = p->n ? p->n : 1u;
    for (k = 0; k < 4u; k++) {
        uint32_t d = (uint32_t)p->deg[k % n] % 7u, q = QQ(p->q[k % n]), f = QF(p->q[k % n]), mq, al;
        int32_t th, fi;
        mq = q == Q_7 || q == Q_7NO5 ? 1u : q == Q_9 || q == Q_R9 ? 2u : q == Q_ADD9 ? 3u : q == Q_SUS2 ? 4u : q == Q_SUS4 ? 5u :
             q == Q_6 ? 6u : q == Q_11 ? 7u : 0u;
        al = f == F_MAJ ? 1u : f == F_DOM ? 2u : f == F_FLAT ? 3u : 0u;
        th = ((int32_t)AL_MD[mode][(d + 2u) % 7u] - (int32_t)AL_MD[mode][d] + 12) % 12;
        fi = ((int32_t)AL_MD[mode][(d + 4u) % 7u] - (int32_t)AL_MD[mode][d] + 12) % 12;
        if (fi != 7 && !al && !follow) d = (d + 5u) % 7u;
        (void)th;
        o[k] = (uint8_t)(d | mq << 3 | al << 6);
    }
    return n;
}
/* the station: its song */
/* a style's heat (CLIMATE's scale: 0 a drone .. 127 gabber): its tempo, its drums, how heavy, how glitched */
C2_IN static uint32_t al_heat(const al_sty_t *S)
{
    int32_t h = S->fl & AF_NODRUM ? 6 : ((int32_t)S->bpm - 70) / 2 + 20;
    if (S->fl & AF_HEAVY) h += 22;
    if (S->fl2 & F2_GABBER) h += 20;
    return (uint32_t)clamp(h + (int32_t)S->glit * 3, 0, 127);
}
C2_FN static void al_gen(al_gen_t *g, uint32_t kd, uint32_t songn)   /* (v1.4b3: the second segment's, 2.4 KB out of the
                                                         * slot; behind bt_hw_seg(): eng_alien.c al_radio) */
{
    uint32_t dial = kd & 255u, clim = (kd >> 8 & 63u) << 1, w = (kd >> 14 & 63u) << 1, vox = (kd >> 20 & 63u) << 1,
             world = (kd >> 26 & 63u) << 1;
    uint32_t s, k, si, ns = (uint32_t)AL_NSTY, fo, fv, mel;
    const al_sty_t *S, *N;
    int32_t pos;
    memset(g, 0, sizeof *g);
    g->dial = (uint8_t)dial; g->ver = AL_VER; g->wild = (uint8_t)w; (void)clim;   /* (v4: WORLD and CLIMATE no longer kept: the capture's bytes) */
    g->songn = (uint8_t)songn;
    g->seed = al_h(dial * 2654435761u ^ 0x5EEDu);
    s = g->seed ^ (songn + 1u) * 0x9E3779B9u ^ w * 0x85EBCA77u;
    g->kind = (uint8_t)al_kind_at(dial, clim, vox);
    /* the style: the dial's place on the ring; near a border, the next one's ways too; a later song drifts */
    pos = (int32_t)(dial * ns * 16u / 256u);
    si = (uint32_t)pos / 16u;
    if (songn && al_n(&s, 100) < 30u) si = (si + ns + (al_r(&s) & 1u ? 1u : ns - 1u)) % ns;
    if (g->kind == AK_DRONE || g->kind == AK_DRNVOX) si = al_n(&s, 4);   /* (deep ambient, ambient, drone, chant) */
    if (g->kind == AK_NOISE) si = al_n(&s, 4) ? ns - 1u : ns - 2u;
    if ((clim > 64u ? clim - 64u : 64u - clim) > al_n(&s, 72)) {   /* CLIMATE: off its middle, the nearest style on the ring of
                                                         * its heat (calm: ambient, drones; brutal: gabber, breakcore, noise) */
        uint32_t d2, best = si, bd = 999u;
        for (d2 = 0; d2 < ns; d2++) {
            uint32_t c2 = (si + (d2 & 1u ? ns - (d2 + 1u) / 2u : d2 / 2u)) % ns, hd0 = al_heat(&AL_STY[c2]), hd = hd0 > clim ? hd0 - clim : clim - hd0;
            if (hd + d2 * 2u < bd) { bd = hd + d2 * 2u; best = c2; }
        }
        si = best;
    }
    S = &AL_STY[si % ns];
    N = &AL_STY[((pos & 15) < 8 ? si + ns - 1u : si + 1u) % ns];
    g->sty = (uint8_t)(si % ns);
    #define PICK(f) ((al_n(&s, 100) < (uint32_t)(8u + w / 3u) ? N : S)->f)
    g->fl = S->fl;
    if (g->kind == AK_VOICE) g->fl |= AF_BED;
    g->bpm = (uint8_t)clamp((int32_t)S->bpm - (int32_t)S->brange / 2 + (int32_t)al_n(&s, (uint32_t)S->brange + 1u + w / 8u), 50, 190);
    g->swing = (uint8_t)clamp((int32_t)S->swing + (int32_t)al_n(&s, 11) - 5, 0, 66);
    g->root = (uint8_t)al_n(&s, 12);
    g->mode = S->mode[al_n(&s, 3)];
    if (w > 80u && al_n(&s, 128) < w - 80u) g->mode = (uint8_t)al_n(&s, 9);   /* (WILD: any mode) */
    /* the harmony: the verse's progression, the chorus's another, the bridge's from the next style (a contrast) */
    {
        uint32_t a = al_n(&s, 3), b = (a + 1u + al_n(&s, 2)) % 3u;
        g->prn[0] = (uint8_t)al_prog(g->prog[0], S->prog[a], g->mode, 0);
        g->prn[1] = (uint8_t)al_prog(g->prog[1], al_n(&s, 4) ? S->prog[b] : PR_FAM + al_n(&s, 12), g->mode, 0);
        g->prn[2] = (uint8_t)al_prog(g->prog[2], N->prog[al_n(&s, 3)], g->mode, 0);
        if (S->prog[a] == PR_MSTAB || S->prog[a] == PR_ONE) g->prn[1] = (uint8_t)al_prog(g->prog[1], S->prog[a], g->mode, 0);
    }
    g->cbars = S->cbars;
    if (g->prn[0] >= 4u && g->cbars >= 4u) g->cbars = 2;
    /* the form: the style's, one of two, WILD shuffles a section */
    fo = S->form; fv = al_n(&s, 2);
    for (k = 0; k < 12u && AL_FORM[fo][fv][k]; k++) g->form[k] = AL_FORM[fo][fv][k];
    if (!AL_FORM[fo][fv][0]) g->form[k++] = SE_INTRO;
    g->nsec = (uint8_t)k;
    for (k = 0; k < g->nsec; k++) g->form[k] |= (uint8_t)(al_n(&s, 4) << 6);   /* (each one's variant) */
    if (w > 60u && g->nsec > 4u) { uint32_t a = 1u + al_n(&s, g->nsec - 2u), b = 1u + al_n(&s, g->nsec - 2u); uint8_t t = g->form[a]; g->form[a] = g->form[b]; g->form[b] = t; }
    g->energy = (uint8_t)(3u + al_n(&s, 3));
    /* the groove */
    g->drum[0] = PICK(drum[0]); g->drum[1] = S->drum[1];
    if (g->drum[0] == 0xFFu || (g->fl & AF_NODRUM)) { g->drum[0] = g->drum[1] = 0xFFu; g->fl |= AF_NODRUM; }
    if (g->drum[1] == 0xFFu) g->drum[1] = g->drum[0];
    g->kit = S->kit; g->fill = S->fill; g->dens = (uint8_t)clamp((int32_t)S->dens - 10 + (int32_t)al_n(&s, 21), 0, 100);
    g->ghost = (uint8_t)(2u + al_n(&s, 4 + w / 32u)); g->hat = (uint8_t)al_n(&s, 2); g->perc = (uint8_t)(al_r(&s) & 7u);
    if (w > 70u && (g->fl & AF_NODRUM) == 0u && al_n(&s, 3) == 0u) g->fl |= AF_HALF;
    g->bass[0] = PICK(bass[0]); g->bass[1] = S->bass[1];
    g->blo = (uint8_t)(S->blo + al_n(&s, 6)); g->bgate = (uint8_t)(55u + al_n(&s, 40));
    g->comp = S->comp; g->arp = S->arp;
    g->arate = (uint8_t)(g->arp != 0xFFu ? ARP[g->arp % AP_N].rate * (S->bpm > 120u ? 2u : 1u) : 0u);
    if (g->arate > 4u) g->arate = 4;
    /* the melody: the style's way, its motifs (two bars each: the verse's, the hook) and contours */
    mel = S->mel;
    if (mel == ML_NONE && w > 50u && al_n(&s, 3) == 0u) mel = ML_RIFF;
    g->mel = (uint8_t)mel;
    g->mreg = (uint8_t)al_n(&s, 7); g->mgate = (uint8_t)(70u + al_n(&s, 26)); g->mvar = (uint8_t)(10u + w / 2u);
    for (k = 0; k < 2u; k++) {
        uint32_t m = mel ? mel : ML_SPARSE, a = al_n(&s, 6), b = al_n(&s, 4), c = al_n(&s, 6), j;
        uint32_t rh = al_rh(AL_RH1[m][a][0] ? AL_RH1[m][a] : AL_RH1[m][0], AL_RH2[m][b][0] ? AL_RH2[m][b] : AL_RH2[m][0]);
        if (k == 1u && m == ML_VOCAL) rh = al_rh(AL_RH1[ML_HOOK][al_n(&s, 6)], AL_RH2[ML_VOCAL][al_n(&s, 4)]) & ~0x0A0Au | 1u;
        for (j = 0; j < 4u; j++) g->mrh[k][j] = (uint8_t)(rh >> (8u * j));
        for (j = 0; j < 8u; j++) {
            int32_t v = AL_CONT[c][j] + (al_n(&s, 128) < 20u + w / 2u ? (int32_t)al_n(&s, 3) - 1 : 0) + (k ? 1 : 0);
            v = clamp(v, -4, 4);
            g->mct[k][j >> 1] |= (uint8_t)(((uint32_t)v & 15u) << ((j & 1u) * 4u));
        }
    }
    /* the timbres: the style's formulas, WILD swaps one; each its position */
    for (k = 0; k < 4u; k++) {
        g->tim[k] = al_n(&s, 128) < 10u + w / 2u ? (uint8_t)al_n(&s, AT_N) : S->tim[k];
        g->tpos[k] = (uint8_t)al_n(&s, 128);
    }
    /* the formula voice: a hybrid of the bank's formulas (neighbours share A: the dial walks) */
    g->fa = (uint8_t)(al_h(dial >> 2 ^ 0xF0u) % FVM_NBYTE);
    g->fb = (uint8_t)(al_h(dial >> 2 ^ 0x0Fu ^ songn) % FVM_NBYTE);
    g->op = (uint8_t)(dial & 3u ? al_n(&s, w > 40u ? 6u : 4u) : 0u);
    g->sh = (uint8_t)al_n(&s, 8);
    /* the voice: the language (its region of the dial), who sings, what */
    g->lang[0] = (uint8_t)((dial / 32u + al_n(&s, 2)) & 7u);
    g->lang[1] = (uint8_t)world;
    g->lang[2] = (uint8_t)(128u + al_n(&s, 1u + world / 2u) - world / 4u);
    g->lang[3] = (uint8_t)(128u + al_n(&s, 1u + world) - world / 2u);
    g->lang[4] = (uint8_t)(world > 90u ? al_r(&s) & 2u : 0u);
    g->lang[5] = (uint8_t)al_n(&s, 4);
    {                                                   /* sung: a sung song's, or a song's by the style's share */
        uint32_t sing = g->kind == AK_VOXMUS || (g->kind == AK_MUSIC && al_n(&s, 100) < S->vox * vox / 64u);
        if (g->mel != ML_VOCAL && g->mel != ML_HOOK && g->mel != ML_SPARSE && g->mel != ML_JAZZ) sing = vox > 110u && g->mel;
        if (vox < 8u) sing = 0;
        g->vox = (uint8_t)(al_n(&s, 2) | (sing ? 6u : 0u) | (al_n(&s, 3) == 0u ? 8u : 0u));
        if (g->kind == AK_VOXMUS || g->kind == AK_MUSIC) g->kind = sing ? AK_VOXMUS : AK_MUSIC;
    }
    (void)al_n(&s, 5);                                  /* (v4: the draw kept, the songs the same; its byte SEND's) */
    /* the tone, the sends */
    g->cut = (uint8_t)(g->fl & AF_WOB ? 100u + al_n(&s, 15) : 112u + al_n(&s, 15)); g->res = (uint8_t)al_n(&s, 20);
    (void)(g->fl & AF_HEAVY ? al_n(&s, 40) : al_n(&s, 10));   /* (v4: its byte BEND's) */
    g->snd[0] = (uint8_t)clamp((int32_t)S->rev / 2 - 10 + (int32_t)al_n(&s, 20), 0, 80);
    g->snd[1] = (uint8_t)clamp((int32_t)S->dly / 2 - 10 + (int32_t)al_n(&s, 20), 0, 80);
    g->snd[2] = (uint8_t)(w > 60u || (g->fl & AF_WOB) ? al_n(&s, 30) : 0u);
    /* the MOD routes (2 .. 3 by WILD) and a motion lane: in the song's time */
    for (k = 0; k < 3u; k++) {
        uint32_t src = al_n(&s, AS_N), dst = al_n(&s, 4) ? (al_r(&s) & 1u ? AD_CUT : AD_PAN) : al_n(&s, AD_N);
        int32_t a = (int32_t)(6u + al_n(&s, 10u + w / 4u));
        if (dst == AD_PITCH || dst == AD_LEVEL || dst == AD_CORR) dst = AD_CUT;
        if (al_r(&s) & 1u) a = -a;
        g->mod[k][0] = (uint8_t)(src | dst << 3);
        g->mod[k][1] = (uint8_t)(k < 2u + w / 64u ? a : 0);
    }
    g->mdst = (uint8_t)(al_n(&s, 3) ? AD_REV + al_n(&s, 2) : 0xFFu);
    for (k = 0; k < 8u; k++) g->mot[k >> 1] |= (uint8_t)(al_n(&s, 16) << ((k & 1u) * 4u));
    /* the range: the bar (odd meters), the station's extras (choir, gabber, drone motion ..), its glitch, its MOMENTS
     * (sections turned ambient, hard, glitch, choral: WILD more of them, and from any station now and then) */
    {
        static const uint8_t ODD[6] = {14, 20, 22, 10, 18, 12};
        uint32_t st = (uint32_t)(S - AL_STY), odd = S->meter ? 100u : (S->nm[0] == 'G' && S->nm[1] == 'L') ? 50u : (S->nm[0] == 'I' && S->nm[1] == 'D') ? 25u :
                      (S->nm[0] == 'J' && S->nm[1] == 'A') ? 20u : w > 90u ? 12u : 0u, mo = S->mom, k2;
        g->meter = S->meter;
        if (al_n(&s, 100) < odd) g->meter = (S->nm[0] == 'J' && S->nm[1] == 'A') ? 20u : ODD[al_n(&s, 6)];
        if ((S->nm[0] == 'F' && S->nm[1] == 'O') && al_n(&s, 5) == 0u) g->meter = 12;   /* (a waltz) */
        if (g->meter == 16u) g->meter = 0;
        g->fl2 = (uint8_t)(S->fl2 | (w > 70u && al_n(&s, 3) == 0u ? (uint32_t)(1u << al_n(&s, 8)) & (F2_CHOPS | F2_CRUSH | F2_EUCLID | F2_DRIFT) : 0u));
        g->hat |= (uint8_t)(clamp((int32_t)S->glit + (int32_t)(w / 32u) - 1 + (int32_t)al_n(&s, 2), 0, 7) << 1);
        if (S->glit >= 3u || (g->fl2 & F2_EUCLID) || w > 80u)
            if (al_n(&s, 2)) g->perc |= (uint8_t)((uint32_t)(9u + al_n(&s, 7)) << 3);   /* (the hats on their own cycle: 9 .. 15) */
        if (al_n(&s, 128) < 10u + w / 3u) mo |= 1u << al_n(&s, 4);   /* (any station: a moment of another world) */
        if (clim < 40u) mo = (mo & ~(uint32_t)MB_HARD) | MB_AMB;   /* (CLIMATE: calm turns ambient, brutal hard) */
        if (clim > 96u) mo |= MB_HARD | (w > 48u ? MB_GL : 0u);
        if (vox >= 100u) { mo |= MB_CH; g->fl2 |= F2_CHOIR; }   /* (VOICES at its top: choirs) */
        if (vox < 8u) { mo &= ~(uint32_t)MB_CH; g->fl2 &= (uint8_t)~(F2_CHOIR | F2_MONK | F2_CHOPS); }
        g->energy |= (uint8_t)((mo & 15u) << 3);
        if (mo)
            for (k2 = 1; k2 + 1u < g->nsec; k2++)
                if (al_n(&s, 100) < 25u + w / 3u) g->form[k2] |= 0x80u;   /* (SE_V bit 1: this section a moment) */
        (void)st;
    }
    g->phr[0] = (uint8_t)al_r(&s); g->phr[1] = (uint8_t)al_r(&s);
    g->pos = 0;
    g->layer = 31;
    g->used = AL_USED;
    g->sum = al_sum(g);
    #undef PICK
}
/* the receiver's tables from the genome (the main loop): the grooves' levels, the bass's archetypes, the arp, the
 * chords' figures, the timbres (into the part's WAVE table: eng_wave.c wt_tab, ALIEN's while the part is) */
static uint32_t al_lv(char c) { return c == 'X' ? 10u : c >= '1' && c <= '9' ? (uint32_t)(c - '0') : 0u; }
/* (v1.4b2) the sine through a pointer: the second segment's code reaches no RAM code by a call (sine_i's in RAM) */
static int32_t (*volatile al_sinp)(uint32_t ph) = sine_i;
C2_IN static int32_t al_tim(uint32_t f, uint32_t ph, int32_t A)   /* a WAVE formula at phase ph (a turn = 2^32), A Q15 */
{
    int32_t (*const sn)(uint32_t ph) = al_sinp;
    int32_t s = sn(ph), y = 0, k;
    switch (f) {
    case AT_SINE: y = s; break;
    case AT_FM2: y = sn(ph + (uint32_t)(sn(ph * 2u) * (A >> 3) * 4)); break;
    case AT_FMR: y = sn(ph + (uint32_t)(sn(ph * (1u + (uint32_t)A * 7u / 32768u)) * (A >> 4) * 4)); break;
    case AT_TRISY: y = osc_tri(ph * (1u + (uint32_t)A * 5u / 32768u)); break;
    case AT_SAWSQ: case AT_PULSE: case AT_ORGAN: case AT_EP: case AT_ODD:   /* (additive: 12 partials, no aliasing) */
        for (k = 1; k <= 12; k++) {
            int32_t a;
            if (f == AT_SAWSQ) a = (k & 1 ? 32768 : 32768 - A) / k;
            else if (f == AT_PULSE) a = sn((uint32_t)k * (0x10000000u + (uint32_t)A * 0x6000u)) / k;
            else if (f == AT_ORGAN) a = k == 1 ? 32768 : k == 2 ? 20000 : k == 3 ? 14000 : k == 4 ? 9000 : k == 6 ? 6000 : k == 8 ? 5000 : 0;
            else if (f == AT_EP) a = k == 1 ? 32768 : k == 2 ? 6000 + A / 8 : k == 3 ? 2500 : k == 7 ? A / 10 : 0;
            else a = k == 1 ? 32768 : k & 1 ? A / k : 0;
            y += (sn(ph * (uint32_t)k) * a) >> 15;
        }
        break;
    case AT_DRIVE: y = softclip(s * (1 + A / 2900)); break;
    case AT_RING: y = (s * sn(ph * (2u + (uint32_t)A * 5u / 32768u))) >> 15; break;
    case AT_FOLD: y = sn((uint32_t)(s * (1 + A / 8192)) << 15); break;
    case AT_STEP: { uint32_t st = 4u + (uint32_t)A * 12u / 32768u; y = sn((ph / (0xFFFFFFFFu / st)) * (0xFFFFFFFFu / st)); break; }
    case AT_BITS: y = ((int32_t)(((ph >> 24) ^ (uint32_t)(A >> 7)) & 255u) - 128) * 200; break;
    case AT_FORMT: y = (sn(ph * (1u + (uint32_t)A * 9u / 32768u)) * (32767 - (int32_t)(ph >> 17))) >> 15; break;
    default: y = (s * (32767 - A) + osc_tri(ph * 2u) * A) >> 15; break;
    }
    return y;
}
C2_IN static __attribute__((noinline)) void al_rx_prep(al_rx_t *x, const al_gen_t *g, uint32_t tr)   /* (v1.4b2: the
                                                         * second segment, 1.2 KB out of the slot; behind bt_hw_seg()) */
{
    uint32_t k, l, i;
    for (k = 0; k < 2u; k++) {                          /* the grooves */
        uint32_t m = g->drum[k];
        for (l = 0; l < 8u; l++) {
            uint8_t v[8] = {0};
            if (m < (uint32_t)(sizeof DRUM_MAP_I / sizeof DRUM_MAP_I[0]) && DRUM_MAP_I[m][l]) memcpy(v, GM_LANE[DRUM_MAP_I[m][l]], 8);
            else if (m >= AM_ONEDROP && m <= AM_GABBER) {
                const char *p = AL_OWN_MAP[m - AM_ONEDROP][l];
                for (i = 0; i < 16u && p[i]; i++) v[i >> 1] |= (uint8_t)(al_lv(p[i]) << ((i & 1u) ? 0 : 4));
            }
            memcpy(x->dl[k][l], v, 8);
        }
    }
    for (k = 0; k < 2u; k++) {                          /* the bass */
        const barch_t *a = &BASS_ARCH[g->bass[k] % BA_NALL];
        uint32_t n = 16u * (a->bars ? a->bars : 1u);
        const uint8_t *b = BA_STEP;
        for (i = 0; i < 32u; i++) x->bp[k][i] = b[a->at + i % n];
    }
    if (g->arp != 0xFFu) {                              /* the arp */
        const garp_t *a = &ARP[g->arp % AP_N];
        for (i = 0; i < 8u && a->ord[i] >= 0; i++) x->ao[i] = a->ord[i];
        x->an = (uint8_t)i; x->agate = a->gate;
    }
    {                                                   /* the chords' figures */
        uint32_t h = g->seed >> 5, c = g->comp, f0 = 0, f1 = 0, gt = 2;
        switch (c) {
        case CS_STAB: f0 = STAB_FIG[h % 8u]; f1 = STAB_FIG[(h >> 3) % 8u]; gt = 1; break;
        case CS_PULSE: f0 = 0x5555u; f1 = 0x5555u; gt = 1; break;
        case CS_DUB: f0 = 0x0404u; f1 = 0x0444u; gt = 3; break;
        case CS_SKANK: f0 = f1 = 0x4444u; gt = 1; break;
        case CS_COMP: f0 = 0x2449u; f1 = 0x2449u | 0x0100u; gt = 2; break;
        case CS_CHARL: f0 = 0x0041u; f1 = 0x0441u; gt = 2; break;
        case CS_BROKEN: f0 = f1 = 0xB6DBu; gt = 1; break;
        case CS_TRANCE: f0 = f1 = 0xFFFFu; gt = 1; break;
        case CS_CHUG: f0 = f1 = CHUG_FIG[h % 4u]; gt = 1; break;
        case CS_POWER: f0 = f1 = 0x0101u; gt = 4; break;
        default: break;                                 /* HOLD SWELL DRONE SPARSE: on the chord's change */
        }
        x->cfig[0] = (uint16_t)f0; x->cfig[1] = (uint16_t)f1; x->cgate = (uint8_t)gt;
    }
    if (tr < NTRK) {                                    /* the timbres: four tables of 64, normalised (v1.4.2: ALIEN WRITE's
                                                         * receiver, tr 0xFF: none, no part's table) */
        int8_t (*wt)[64] = (int8_t (*)[64])(void *)wt_tab[tr][0];
        for (k = 0; k < 4u; k++) {
            int32_t v[64], pk = 1, A = (int32_t)g->tpos[k] << 8;
            for (i = 0; i < 64u; i++) { v[i] = al_tim(g->tim[k], (uint32_t)i << 26, A); pk = v[i] > pk ? v[i] : -v[i] > pk ? -v[i] : pk; }
            for (i = 0; i < 64u; i++) wt[k][i] = (int8_t)clamp(v[i] * 120 / pk, -127, 127);
        }
        wt_key[tr][0] = 0; wt_bkey[tr][0] = 0;
    }
}
/* (v1.4.7, the owner: "each radio song the system's FX, chosen by its song") the project's FX set from the station: the
 * reverb's model and size (a room, a plate's RESO, SPRING for dub, a hall, CLOUD or SHIMMER huge for the ambients), its
 * damping, pre-delay and width; the delay's time, feedback, type, ping-pong, drive; the master's CLIP; FX GATE (the
 * chopped styles' reverb and delay cut on the beat, a sampler's); with ALIEN WRITE (wr) the written drums' and bass's
 * OTT (where GEN's gives one: the electronic genres) by the style (45 .. 60), the heavy styles' bass driven. Each the style's, a little of it the song's own (its seed). Main loop */
C2_FN static void al_fx(const al_gen_t *g, uint32_t tr, uint32_t wr)
{
    const al_sty_t *S = &AL_STY[g->sty % AL_NSTY];
    uint32_t h = al_h(g->seed ^ 0x5EEDF00Du), amb = (g->fl & AF_NODRUM) != 0u, hv = (g->fl & AF_HEAVY) != 0u;
    uint32_t dub = !amb && (g->fl2 & F2_DMOD) && S->dly >= 80u, cut = !amb && !hv && (g->fl2 & (F2_CHOPS | F2_EUCLID)), f, k;
    int8_t v[OT_N];
    int32_t vr = (int32_t)(h & 15u) - 8;
    f = amb ? 0u : dub ? 1u : hv ? 2u : cut ? 3u : 4u;  /* AMBIENT DUB HEAVY CHOPPED CLUB/SONG */
    {   /* type, size, damp, pre, width; delay time (two of the style's), feedback, mix, type, ping, drive; clip, gates */
        static const uint8_t FX[5][14] = {
            {4, 104, 40, 30, 70, 0, 6, 70, 80, 0, 1, 0, 0, 0},
            {1, 96, 70, 10, 60, 4, 1, 88, 100, 0, 1, 30, 10, 0},
            {0, 40, 70, 0, 30, 2, 5, 30, 70, 1, 0, 60, 55, 0},
            {3, 76, 55, 0, 70, 2, 5, 52, 90, 1, 1, 10, 20, 24},
            {0, 64, 60, 8, 50, 1, 4, 40, 85, 0, 0, 0, 0, 0}};
        const uint8_t *X = FX[f];
        song.g[G_RTYPE] = (int16_t)(f == 0u && (h & 16u) ? 2 : f == 3u && (h & 32u) ? 0 : X[0]);   /* (CLOUD or SHIMMER; RESO or
                                                         * ROOM) */
        song.g[G_RSIZE] = (int16_t)clamp((int32_t)X[1] + vr + (int32_t)S->rev / 8 - 5, 0, 127);
        song.g[G_RDAMP] = (int16_t)clamp((int32_t)X[2] - vr, 0, 127);
        song.g[G_RPRE] = (int16_t)X[3]; song.g[G_RWIDE] = (int16_t)X[4];
        song.g[G_DTIME] = (int16_t)X[5 + (h >> 6 & 1u)];
        song.g[G_DFDBK] = (int16_t)clamp((int32_t)X[7] + vr, 0, 110);
        song.g[G_DMIX] = (int16_t)X[8]; song.g[G_DTYPE] = (int16_t)X[9]; song.g[G_DPING] = (int16_t)X[10];
        song.g[G_DDRV] = (int16_t)X[11]; song.g[G_CLIP] = (int16_t)X[12];
        fx_gt[0] = (int16_t)X[13]; fx_gt[1] = (int16_t)(X[13] / 2u);
        song.g[G_WIDTH] = (int16_t)(40 + (h >> 8 & 31u));
    }
    v[OT_DEPTH] = (int8_t)(f == 2u ? 60 : f == 3u ? 55 : 45); v[OT_TIME] = 48; v[OT_UPDN] = -32; v[OT_XO] = 37;
    (void)tr;
    if (!wr) return;                                    /* (the radio: the buses' FX; a part's OTT is the project's, ALIEN
                                                         * WRITE's) */
    for (k = 0; k < NTRK; k++) {
        uint32_t r = gs.role[k];
        if (r != RL_DRUM && r != RL_BASS) continue;
        v[OT_XO] = (int8_t)(r == RL_BASS ? 28 : 37);
        if (ott_v[k][OT_DEPTH]) ott_put(k, v);          /* (where GEN's OTT put one: the electronic genres, 40 .. 60) */
        if (r == RL_BASS && hv) trk[k].p[P_DIST] = (int16_t)(30 + (h >> 12 & 31u));
    }
}
/* (eng_alien.c reaches them through these) */
static void (*const al_fx_f)(const al_gen_t *g, uint32_t tr, uint32_t wr) = al_fx;
static void (*const al_gen_f)(al_gen_t *g, uint32_t kd, uint32_t songn) = al_gen;
static void (*const al_prep_f)(al_rx_t *x, const al_gen_t *g, uint32_t tr) = al_rx_prep;
static const char *(*const al_sty_f)(uint32_t s) = al_sty_nm;
static void (*const al_say)(const char *s) = ui_message;
