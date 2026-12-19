/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
 * Portions Copyright (C) 2026 Juan Ignacio Antonucci (Juan Jiant) */
/* Parameter descriptors, formatting and the page table. */
#define PN_LWAVE "SIN\0" "TRI\0" "SAW\0" "SQR\0" "S&H\0"
#define PN_LWAVE6 "SIN\0" "TRI\0" "SAW\0" "SQR\0" "S&H\0" "DRIFT\0"   /* (V10.36) the LFO's own: AUTO PAN keeps five */
/* (JIANT 0.6.51) the LFO's RATE below 0: in time with the tempo, -1 the slowest (next to the slowest free rate) */
#define PN_LSYNC "4BAR\0" "2BAR\0" "1BAR\0" "1/2\0" "1/4\0" "1/8D\0" "1/4T\0" "1/8\0" "1/8T\0" "1/16\0" "1/16T\0" "1/32\0" "8BAR\0" "16BAR\0"   /* (bigtext: packed, PNB) */   /* (V10.27: -13 8BAR, -14 16BAR, a tester's) */
#define PN_AMODE "OFF\0" "UP\0" "DN\0" "UPDN\0" "RND\0" "ORD\0" "REPEAT\0" "DNUP\0" "UP+8\0" "CONV\0" "DIVG\0" "PINKY\0" "THUMB\0" "WALK\0" "CHORD\0" "TRNS\0" "E:3X\0" "E:XOR\0" "E:SQR\0" "E:GRAY\0" "E:TAB\0" "E:GROW\0" "E:JUMP\0" "E:HASH\0" "HARM\0" "INV\0" "STACK\0" "SPIRAL\0" "SKIP\0" "MIRROR\0" "BOUNCE\0" "STAIR\0" "CHAOS\0" "TRIAD\0" "SHUFFL\0"   /* (JIANT
                                                         * BYTE) the step's note an equation of it: seq.c ARP_EQ */
#define PN_DIV "1/4\0" "1/8\0" "1/16\0" "1/32\0" "8T\0" "16T\0" "1/2\0" "1/1\0" "2BAR\0" "4BAR\0"
/* (JIANT 0.4) the delay's TIME: N_DIV's ten, then free times past the last division (5 ms .. 1.48 s, exponential;
 * fx.c delay_samples, DTIME_MS); (0.8.4) appended up to the longest the line holds at a quarter rate (the values
 * before them mean what they did) */
#define DT_FREE 10
/* (0.8.4) the delay's line (fx.c dly_buf): DLY_LEN samples of int16, the one constant of its size. 32768 (64 KB): the full
 * rate to 0.74 s, half to 1.49 s, a quarter to 2.97 s; 65536 (128 KB): 1.49 / 2.97 / 5.94 s */
#ifndef DLY_LEN
#define DLY_LEN 32768u
#endif
#define PN_DRTIM "=L\0" "x1/2\0" "x2/3\0" "x3/4\0" "x4/3\0" "x3/2\0" "x2\0"   /* (V10.49) R TIME */
#if DLY_LEN >= 65536u
#define PN_DTIME_FREE "3.06s\0" "3.45s\0" "3.90s\0" "4.40s\0" "4.97s\0" "5.61s\0" "5.90s\0"
#else
#define PN_DTIME_FREE "2.95s\0"
#endif
/* (bigtext, as JIANT FM V10.8.70: packed in PNB, str_nth by desc_nm / PN_AT; a pointer each saved) the divisions, the free times,
 * (0.8.4) past the line at the full rate (fx.c dly_lo) half rate to 2.97 s then a quarter, (V10.8) the dotted ones appended
 * (the values before mean what they did; DTIME_ORDER puts them by their divisions) */
#define PN_DTIME "1/4\0" "1/8\0" "1/16\0" "1/32\0" "8T\0" "16T\0" "1/2\0" "1/1\0" "2BAR\0" "4BAR\0" "5ms\0" "6ms\0" "7ms\0" "8ms\0" "9ms\0" "10ms\0" "11ms\0" "12ms\0" "13ms\0" "15ms\0" "17ms\0" "19ms\0" "21ms\0" "24ms\0" "27ms\0" "31ms\0" "35ms\0" "39ms\0" "44ms\0" "50ms\0" "56ms\0" "64ms\0" "72ms\0" "81ms\0" "91ms\0" "103ms\0" "116ms\0" "131ms\0" "148ms\0" "167ms\0" "189ms\0" "213ms\0" "241ms\0" "272ms\0" "307ms\0" "346ms\0" "391ms\0" "441ms\0" "498ms\0" "562ms\0" "634ms\0" "716ms\0" "808ms\0" "912ms\0" "1.03s\0" "1.16s\0" "1.31s\0" "1.48s\0" "1.67s\0" "1.89s\0" "2.13s\0" "2.40s\0" "2.71s\0" \
    PN_DTIME_FREE "1/8D\0" "1/16D\0" "1/4D\0"
#define DT_DOT (DLY_LEN >= 65536u ? 70u : 64u)          /* the first dotted one */
#define N_DTIME_N (DT_DOT + 3u)                         /* (PN_DTIME's names: the dotted three last) */
static const uint16_t DTIME_MS[N_DTIME_N - DT_FREE] = {5, 6, 7, 8, 9, 10, 11, 12, 13, 15, 17, 19, 21, 24, 27, 31, 35, 39, 44, 50, 56, 64, 72, 81, 91, 103, 116, 131, 148, 167, 189, 213, 241, 272, 307, 346, 391, 441, 498, 562, 634, 716, 808, 912, 1029, 1162, 1311, 1480,
                                      1670, 1885, 2128, 2402, 2711
#if DLY_LEN >= 65536u
                                      , 3060, 3454, 3899, 4400, 4967, 5606, 5900
#else
                                      , 2950
#endif
                                      };
#define PN_SCALE "CHR\0" "MAJ\0" "MIN\0" "DOR\0" "MIX\0" "PEN\0" "MPEN\0" "HARM\0" "PHRY\0" "LYD\0" "LOC\0" "MEL\0" "BLUES\0" "WHOLE\0" "DIMHW\0" "DIMWH\0"
#define PN_ONOFF "OFF\0" "ON\0"
/* N_DLYTYPE: core.h PNE (v1.1b7) */   /* (0.6.90) DLY 3 > TYPE; (V10.6g) REVERSE */
#define PN_PFXRES "1/8\0" "1/16\0" "1/32\0"     /* (0.6.99) FX > PUNCH: the lane's step */
/* (BYTE, JIANT FM V10.7.66's) SCL > HARMONY: the progressions, gen_tables.c PROG's order (1 + PR_*): GEN's own, the
 * harmony families' two each (V10.8.34's) last; five letters, as every value's card */
#define PN_HPROG "OFF\0" "PEDAL\0" "I-VII\0" "I-VI\0" "I-IV\0" "I-V\0" "I-II\0" "I-III\0" "IV-I\0" "AXIS\0" "TRANC\0" "MIN 4\0" "ANDAL\0" "EPIC\0" "50S\0" "CADEN\0" "DEEP\0" "DEEP6\0" "2-5-1\0" "SUS\0" "POP\0" "PHRYG\0" "ELECT\0" "DREAM\0" "DRM 2\0" "TURN\0" "STAB\0" "NSOUL\0" "NSO 2\0" "JAZZ2\0" "JAZZ3\0" "IDM 1\0" "IDM 2\0" "LYD\0" "PROG\0" "LOOP\0" "MODAL\0" "4THS\0" "MIN 7\0" "4CHRD\0" "POP 6\0" "MIXO\0" "LIFT\0" "CINE\0" "CINE2\0" "JAZZ4\0" "JAZZ5\0" "TRITN\0" "TURN3\0" "LYD7\0" "NSOL3\0" "NSOL4\0" "BKDOR\0" "CHROM\0" "DOR11\0" "MINIV\0"
#define PN_HLEN "1/4\0" "1/2\0" "1 BAR\0" "2 BAR\0" "4 BAR\0"
#define PN_HSKIP "NONE\0" "T1\0" "T2\0" "T3\0" "T4\0" "T5\0" "T6\0"
/* seq.c kb_map; 1 = SNAP (stored projects: the former ON); 3 = SEQ: SNAP, and the sequencer's notes snap too as
 * they play (seq.c seq_step; the steps keep what was written). Append-only: older projects hold 0..2 */
#define PN_QUANT "OFF\0" "SNAP\0" "WHITE\0" "SEQ\0"
#define PN_DTYPE "SOFT\0" "HARD\0" "FOLD\0" "RECT\0" "AMP\0" "-\0" "RING\0" "STEPS\0" "XOR\0" "GATE\0" "WOB\0" "SFOLD\0" "LPF\0" "LFO.F\0" "HPF\0" "RND\0" "SAT\0"   /* (JIANT BYTE: 6.. a formula, fx.c
                                                         * DIST_EQ; 5 stays CRUSH's old number, never shown) */   /* (JIANT) fx.c DT_*; 0.7.8 AMP; (V10.7.33)
                                                         * CRUSH its own: EDIT > VOICES 3 (a project's migrates: project.c) */
/* N_KEY: core.h PNE (v1.1b7) */   /* (JIANT BYTE) P_KEY: TIME (eng_lofi.c lofi_time) */
#define PN_FTYPE "LP\0" "HP\0" "BP\0" "COMB\0" "COMB-\0" "LP24\0" "LP24\0"   /* (JIANT 0.5) P_FTYPE: eng_analog.c FT_*
                                                         * (0.9.9-snd1: COMB- the negative comb, MS20) */
#define PN_VOICE "POLY\0" "MONO\0" "LEG\0" "UNI\0" "DRONE\0"   /* V_POLY .. V_DRONE (append only) */
#define PN_GLMODE "RATE\0" "TIME\0"
#define PN_PRIO "LAST\0" "LOW\0" "HIGH\0"
#define PN_ALLOC "ROT\0" "REUSE\0"
#define PN_ORDER "NOTE\0" "PLAY\0"
#define PN_CLOCK "INT\0" "USB+BT\0" "TRS\0"   /* (V10.37) USB follows Bluetooth's clock too */
#define PN_MIDI_INPUT "USB\0" "TRS\0"
#define PN_ROUTE "CH1-6\0" "SEL\0"   /* MIDI IN (seq.c): 1..6 -> parts, 7..16 ignored / all -> selected */
static const char *const N_NOTE[] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
#define PN_RTYPE "ROOM\0" "SPRING\0" "SHIMR\0" "RESO\0" "CLOUD\0"   /* (JIANT 0.5: + 3) */   /* G_RTYPE: the reverb bus's model (fx.c) */
#define PN_GO "--\0" "GO\0"
#define PN_SLCR "OFF\0" "GATE\0" "STUT\0"             /* SL_OFF .. SL_STUT (slicer.c) */
#define PN_SLDIV "1/8\0" "1/16\0" "1/32\0" "8T\0" "16T\0" "32T\0"   /* SL_DEN */
#define PN_SLPQ "CHR\0" "SCL\0"                      /* (JIANT 0.6.3) the SLICER's pitch steps */
#define PN_APSYNC "FREE\0" "BEAT\0"                  /* (JIANT 0.6.9) AUTO PAN's RATE: Hz / the tempo */
#define PN_APDIV "4BAR\0" "2BAR\0" "1BAR\0" "1/2\0" "1/4\0" "1/8\0" "1/16\0" "1/32\0"   /* .. BEAT (fx.c AP_SIXT) */
/* modulation matrix (mod.c): sources, destinations (E1..E8 = P_E0..P_E7: shown with the engine's labels) */
/* (FM's step-RAMP fix) RAMP appended; the retired F.NOISE (stepped over, always 0) named F.NS: PNB stays its size, the
 * sound's tables after it where they are (tools/audio_layout.txt) */
#define PN_MSRC "OFF\0" "LFO\0" "ENV\0" "VEL\0" "KEY\0" "RAND\0" "MODW\0" "AT\0" "EXPR\0" "M1\0" "M2\0" "M3\0" "M4\0" "STEP\0" "NOISE\0" "PROX\0" "ENV2\0" "IN ENV\0" "T1 ENV\0" "T2 ENV\0" "T3 ENV\0" "T4 ENV\0" "T5 ENV\0" "T6 ENV\0" "OCT+\0" "OCT-\0" "F.NS\0" "LIFE\0" "BEING\0" "FN HIT\0" "FN NOTE\0" "FN BAR\0" "RAMP\0"   /* (V10.7.22) OCT+ OCT-: the expression keys; (filter2-mod) F.NOISE: FILTER 2's */   /* (V10.22) ENV2 */   /* (0.7.8) NOISE; (V10.14) PROX */   /* (JIANT: the macros, LFO held; the modulation sequence) */
#define PN_MDST "OFF\0" "PITCH\0" "CUT\0" "SHP\0" "AMP\0" "PAN\0" "DIST\0" "CHO\0" "DLY\0" "REV\0" "L.RATE\0" "L.PIT\0" "E1\0" "E2\0" "E3\0" "E4\0" "E5\0" "E6\0" "E7\0" "E8\0" "CLIP\0" "PNCH\0" "D.TIM\0" "D.FB\0" "D.TON\0" "D.MIX\0" "R.SIZ\0" "R.DMP\0" "C.RAT\0" "C.DEP\0" "F.CUT\0" "LEVEL\0" "LIFE\0" "M1 AMT\0" "M1 DEC\0" "M2 AMT\0" "M2 DEC\0" "M3 AMT\0" "M3 DEC\0" "GAIN\0" "M4 DEC\0" "DENS\0" "SWING\0" "CMPLX\0" "RANGE\0"   /* (funcplay) FUNC's GROOVE */   /* (BYTE 0.17: FORM's modulators, mod.c FORM_XDST) */   /* (0.7.0) the FX buses'
                                                         * globals (DELAY TIME FDBK TONE MIX, REVERB SIZE DAMP, CHORUS RATE
                                                         * DEPTH): mod.c macro_master, fx.c GFX() */
#define PN_ENGNAME "ANALOG\0" "-\0" "PHASE\0" "MATH\0" "-\0" "VOICE\0" "-\0" "WHEEL\0" "STRING\0" "-\0" "DRUM\0" "WEST\0" "FM6\0" "ADD\0" "ANIMAL\0" "EXT\0" "FORM\0" "HIVE\0" "RADIO\0" "DRUM-F\0" "ALIEN\0"   /* (v1.7.0: 18 RADIO, was ALIEN; 20 ALIEN) (JIANT: SAMPLE 4, GRAIN 8, SLICE 13 retired; 0.8.3 ANIMAL;
                                                         * 0.9.9-snd5 STRING ADD; V10.7.36 WEST, NOISE's 11) */
#define PN_DKEYMODE "CLASSIC\0" "EXTENDED\0"
#define PN_TRKS "4\0" "6\0"
#define PN_LMODE "TRIG\0" "FREE\0"
#define PN_RFOLW "OFF\0" "T1\0" "T2\0" "T3\0" "T4\0" "T5\0" "T6\0"
/* (bigtext, as JIANT FM V10.8.70) the long enum lists packed one after the other, each name 0-terminated (str_nth: desc_nm,
 * PN_AT), for the flash (a pointer each saved); N_* the list's start, N_*_N its count */
#define PN_AOCT "-\0" "1 UP\0" "2 UP\0" "3 UP\0" "4 UP\0" "1 DN\0" "2 DN\0" "3 DN\0" "4 DN\0" "1 CTR\0" "2 CTR\0" "3 CTR\0" "4 CTR\0"   /* (v1.5.0) ARP's OCT:
 * the octaves and their way, UP low to high (1..4: the values of before), DN, CTR (0, +1, -1, +2) */
#define PN_ASRC "STEP\0" "NOTE\0" "OCT\0" "ACC\0" "E2\0" "RND\0"   /* (v1.5.0) ARP's MOD: SRC (arp_core.h ARPC_S_*), DEST (ARPC_D_* less 1) */
#define PN_ADEST "TIMB\0" "DEC\0" "PAN\0" "CUT\0" "VEL\0" "GATE\0" "RATCH\0" "OCT\0" "T+D\0" "T+P\0" "D+P\0" "T+D+P\0"
static const char PNB[] = PN_DTIME PN_HPROG PN_LSYNC PN_AMODE PN_SCALE PN_DTYPE PN_RTYPE PN_APDIV PN_MSRC PN_MDST PN_ENGNAME PN_LWAVE PN_LWAVE6 PN_DIV PN_DRTIM PN_ONOFF PN_PFXRES PN_HLEN PN_HSKIP PN_QUANT PN_FTYPE PN_VOICE PN_GLMODE PN_PRIO PN_ALLOC PN_ORDER PN_CLOCK PN_MIDI_INPUT PN_ROUTE PN_GO PN_SLCR PN_SLDIV PN_SLPQ PN_APSYNC PN_DKEYMODE PN_TRKS PN_LMODE PN_RFOLW PN_AOCT PN_ASRC PN_ADEST;
#define N_DTIME ((const char *const *)(PNB + 0))
#define N_HPROG ((const char *const *)(PNB + sizeof PN_DTIME - 1u))
#define N_LSYNC ((const char *const *)(PNB + sizeof PN_DTIME - 1u + sizeof PN_HPROG - 1u))
#define N_AMODE ((const char *const *)(PNB + sizeof PN_DTIME - 1u + sizeof PN_HPROG - 1u + sizeof PN_LSYNC - 1u))
#define N_SCALE ((const char *const *)(PNB + sizeof PN_DTIME - 1u + sizeof PN_HPROG - 1u + sizeof PN_LSYNC - 1u + sizeof PN_AMODE - 1u))
#define N_DTYPE ((const char *const *)(PNB + sizeof PN_DTIME - 1u + sizeof PN_HPROG - 1u + sizeof PN_LSYNC - 1u + sizeof PN_AMODE - 1u + sizeof PN_SCALE - 1u))
#define N_RTYPE ((const char *const *)(PNB + sizeof PN_DTIME - 1u + sizeof PN_HPROG - 1u + sizeof PN_LSYNC - 1u + sizeof PN_AMODE - 1u + sizeof PN_SCALE - 1u + sizeof PN_DTYPE - 1u))
#define N_APDIV ((const char *const *)(PNB + sizeof PN_DTIME - 1u + sizeof PN_HPROG - 1u + sizeof PN_LSYNC - 1u + sizeof PN_AMODE - 1u + sizeof PN_SCALE - 1u + sizeof PN_DTYPE - 1u + sizeof PN_RTYPE - 1u))
#define N_MSRC ((const char *const *)(PNB + sizeof PN_DTIME - 1u + sizeof PN_HPROG - 1u + sizeof PN_LSYNC - 1u + sizeof PN_AMODE - 1u + sizeof PN_SCALE - 1u + sizeof PN_DTYPE - 1u + sizeof PN_RTYPE - 1u + sizeof PN_APDIV - 1u))
#define N_MDST ((const char *const *)(PNB + sizeof PN_DTIME - 1u + sizeof PN_HPROG - 1u + sizeof PN_LSYNC - 1u + sizeof PN_AMODE - 1u + sizeof PN_SCALE - 1u + sizeof PN_DTYPE - 1u + sizeof PN_RTYPE - 1u + sizeof PN_APDIV - 1u + sizeof PN_MSRC - 1u))
#define N_ENGNAME ((const char *const *)(PNB + sizeof PN_DTIME - 1u + sizeof PN_HPROG - 1u + sizeof PN_LSYNC - 1u + sizeof PN_AMODE - 1u + sizeof PN_SCALE - 1u + sizeof PN_DTYPE - 1u + sizeof PN_RTYPE - 1u + sizeof PN_APDIV - 1u + sizeof PN_MSRC - 1u + sizeof PN_MDST - 1u))
#define N_LWAVE ((const char *const *)(PNB + sizeof PN_DTIME - 1u + sizeof PN_HPROG - 1u + sizeof PN_LSYNC - 1u + sizeof PN_AMODE - 1u + sizeof PN_SCALE - 1u + sizeof PN_DTYPE - 1u + sizeof PN_RTYPE - 1u + sizeof PN_APDIV - 1u + sizeof PN_MSRC - 1u + sizeof PN_MDST - 1u + sizeof PN_ENGNAME - 1u))
#define N_LWAVE6 ((const char *const *)(PNB + sizeof PN_DTIME - 1u + sizeof PN_HPROG - 1u + sizeof PN_LSYNC - 1u + sizeof PN_AMODE - 1u + sizeof PN_SCALE - 1u + sizeof PN_DTYPE - 1u + sizeof PN_RTYPE - 1u + sizeof PN_APDIV - 1u + sizeof PN_MSRC - 1u + sizeof PN_MDST - 1u + sizeof PN_ENGNAME - 1u + sizeof PN_LWAVE - 1u))
#define N_DIV ((const char *const *)(PNB + sizeof PN_DTIME - 1u + sizeof PN_HPROG - 1u + sizeof PN_LSYNC - 1u + sizeof PN_AMODE - 1u + sizeof PN_SCALE - 1u + sizeof PN_DTYPE - 1u + sizeof PN_RTYPE - 1u + sizeof PN_APDIV - 1u + sizeof PN_MSRC - 1u + sizeof PN_MDST - 1u + sizeof PN_ENGNAME - 1u + sizeof PN_LWAVE - 1u + sizeof PN_LWAVE6 - 1u))
#define N_DRTIM ((const char *const *)(PNB + sizeof PN_DTIME - 1u + sizeof PN_HPROG - 1u + sizeof PN_LSYNC - 1u + sizeof PN_AMODE - 1u + sizeof PN_SCALE - 1u + sizeof PN_DTYPE - 1u + sizeof PN_RTYPE - 1u + sizeof PN_APDIV - 1u + sizeof PN_MSRC - 1u + sizeof PN_MDST - 1u + sizeof PN_ENGNAME - 1u + sizeof PN_LWAVE - 1u + sizeof PN_LWAVE6 - 1u + sizeof PN_DIV - 1u))
#define N_ONOFF ((const char *const *)(PNB + sizeof PN_DTIME - 1u + sizeof PN_HPROG - 1u + sizeof PN_LSYNC - 1u + sizeof PN_AMODE - 1u + sizeof PN_SCALE - 1u + sizeof PN_DTYPE - 1u + sizeof PN_RTYPE - 1u + sizeof PN_APDIV - 1u + sizeof PN_MSRC - 1u + sizeof PN_MDST - 1u + sizeof PN_ENGNAME - 1u + sizeof PN_LWAVE - 1u + sizeof PN_LWAVE6 - 1u + sizeof PN_DIV - 1u + sizeof PN_DRTIM - 1u))
#define N_PFXRES ((const char *const *)(PNB + sizeof PN_DTIME - 1u + sizeof PN_HPROG - 1u + sizeof PN_LSYNC - 1u + sizeof PN_AMODE - 1u + sizeof PN_SCALE - 1u + sizeof PN_DTYPE - 1u + sizeof PN_RTYPE - 1u + sizeof PN_APDIV - 1u + sizeof PN_MSRC - 1u + sizeof PN_MDST - 1u + sizeof PN_ENGNAME - 1u + sizeof PN_LWAVE - 1u + sizeof PN_LWAVE6 - 1u + sizeof PN_DIV - 1u + sizeof PN_DRTIM - 1u + sizeof PN_ONOFF - 1u))
#define N_HLEN ((const char *const *)(PNB + sizeof PN_DTIME - 1u + sizeof PN_HPROG - 1u + sizeof PN_LSYNC - 1u + sizeof PN_AMODE - 1u + sizeof PN_SCALE - 1u + sizeof PN_DTYPE - 1u + sizeof PN_RTYPE - 1u + sizeof PN_APDIV - 1u + sizeof PN_MSRC - 1u + sizeof PN_MDST - 1u + sizeof PN_ENGNAME - 1u + sizeof PN_LWAVE - 1u + sizeof PN_LWAVE6 - 1u + sizeof PN_DIV - 1u + sizeof PN_DRTIM - 1u + sizeof PN_ONOFF - 1u + sizeof PN_PFXRES - 1u))
#define N_HSKIP ((const char *const *)(PNB + sizeof PN_DTIME - 1u + sizeof PN_HPROG - 1u + sizeof PN_LSYNC - 1u + sizeof PN_AMODE - 1u + sizeof PN_SCALE - 1u + sizeof PN_DTYPE - 1u + sizeof PN_RTYPE - 1u + sizeof PN_APDIV - 1u + sizeof PN_MSRC - 1u + sizeof PN_MDST - 1u + sizeof PN_ENGNAME - 1u + sizeof PN_LWAVE - 1u + sizeof PN_LWAVE6 - 1u + sizeof PN_DIV - 1u + sizeof PN_DRTIM - 1u + sizeof PN_ONOFF - 1u + sizeof PN_PFXRES - 1u + sizeof PN_HLEN - 1u))
#define N_QUANT ((const char *const *)(PNB + sizeof PN_DTIME - 1u + sizeof PN_HPROG - 1u + sizeof PN_LSYNC - 1u + sizeof PN_AMODE - 1u + sizeof PN_SCALE - 1u + sizeof PN_DTYPE - 1u + sizeof PN_RTYPE - 1u + sizeof PN_APDIV - 1u + sizeof PN_MSRC - 1u + sizeof PN_MDST - 1u + sizeof PN_ENGNAME - 1u + sizeof PN_LWAVE - 1u + sizeof PN_LWAVE6 - 1u + sizeof PN_DIV - 1u + sizeof PN_DRTIM - 1u + sizeof PN_ONOFF - 1u + sizeof PN_PFXRES - 1u + sizeof PN_HLEN - 1u + sizeof PN_HSKIP - 1u))
#define N_FTYPE ((const char *const *)(PNB + sizeof PN_DTIME - 1u + sizeof PN_HPROG - 1u + sizeof PN_LSYNC - 1u + sizeof PN_AMODE - 1u + sizeof PN_SCALE - 1u + sizeof PN_DTYPE - 1u + sizeof PN_RTYPE - 1u + sizeof PN_APDIV - 1u + sizeof PN_MSRC - 1u + sizeof PN_MDST - 1u + sizeof PN_ENGNAME - 1u + sizeof PN_LWAVE - 1u + sizeof PN_LWAVE6 - 1u + sizeof PN_DIV - 1u + sizeof PN_DRTIM - 1u + sizeof PN_ONOFF - 1u + sizeof PN_PFXRES - 1u + sizeof PN_HLEN - 1u + sizeof PN_HSKIP - 1u + sizeof PN_QUANT - 1u))
#define N_VOICE ((const char *const *)(PNB + sizeof PN_DTIME - 1u + sizeof PN_HPROG - 1u + sizeof PN_LSYNC - 1u + sizeof PN_AMODE - 1u + sizeof PN_SCALE - 1u + sizeof PN_DTYPE - 1u + sizeof PN_RTYPE - 1u + sizeof PN_APDIV - 1u + sizeof PN_MSRC - 1u + sizeof PN_MDST - 1u + sizeof PN_ENGNAME - 1u + sizeof PN_LWAVE - 1u + sizeof PN_LWAVE6 - 1u + sizeof PN_DIV - 1u + sizeof PN_DRTIM - 1u + sizeof PN_ONOFF - 1u + sizeof PN_PFXRES - 1u + sizeof PN_HLEN - 1u + sizeof PN_HSKIP - 1u + sizeof PN_QUANT - 1u + sizeof PN_FTYPE - 1u))
#define N_GLMODE ((const char *const *)(PNB + sizeof PN_DTIME - 1u + sizeof PN_HPROG - 1u + sizeof PN_LSYNC - 1u + sizeof PN_AMODE - 1u + sizeof PN_SCALE - 1u + sizeof PN_DTYPE - 1u + sizeof PN_RTYPE - 1u + sizeof PN_APDIV - 1u + sizeof PN_MSRC - 1u + sizeof PN_MDST - 1u + sizeof PN_ENGNAME - 1u + sizeof PN_LWAVE - 1u + sizeof PN_LWAVE6 - 1u + sizeof PN_DIV - 1u + sizeof PN_DRTIM - 1u + sizeof PN_ONOFF - 1u + sizeof PN_PFXRES - 1u + sizeof PN_HLEN - 1u + sizeof PN_HSKIP - 1u + sizeof PN_QUANT - 1u + sizeof PN_FTYPE - 1u + sizeof PN_VOICE - 1u))
#define N_PRIO ((const char *const *)(PNB + sizeof PN_DTIME - 1u + sizeof PN_HPROG - 1u + sizeof PN_LSYNC - 1u + sizeof PN_AMODE - 1u + sizeof PN_SCALE - 1u + sizeof PN_DTYPE - 1u + sizeof PN_RTYPE - 1u + sizeof PN_APDIV - 1u + sizeof PN_MSRC - 1u + sizeof PN_MDST - 1u + sizeof PN_ENGNAME - 1u + sizeof PN_LWAVE - 1u + sizeof PN_LWAVE6 - 1u + sizeof PN_DIV - 1u + sizeof PN_DRTIM - 1u + sizeof PN_ONOFF - 1u + sizeof PN_PFXRES - 1u + sizeof PN_HLEN - 1u + sizeof PN_HSKIP - 1u + sizeof PN_QUANT - 1u + sizeof PN_FTYPE - 1u + sizeof PN_VOICE - 1u + sizeof PN_GLMODE - 1u))
#define N_ALLOC ((const char *const *)(PNB + sizeof PN_DTIME - 1u + sizeof PN_HPROG - 1u + sizeof PN_LSYNC - 1u + sizeof PN_AMODE - 1u + sizeof PN_SCALE - 1u + sizeof PN_DTYPE - 1u + sizeof PN_RTYPE - 1u + sizeof PN_APDIV - 1u + sizeof PN_MSRC - 1u + sizeof PN_MDST - 1u + sizeof PN_ENGNAME - 1u + sizeof PN_LWAVE - 1u + sizeof PN_LWAVE6 - 1u + sizeof PN_DIV - 1u + sizeof PN_DRTIM - 1u + sizeof PN_ONOFF - 1u + sizeof PN_PFXRES - 1u + sizeof PN_HLEN - 1u + sizeof PN_HSKIP - 1u + sizeof PN_QUANT - 1u + sizeof PN_FTYPE - 1u + sizeof PN_VOICE - 1u + sizeof PN_GLMODE - 1u + sizeof PN_PRIO - 1u))
#define N_ORDER ((const char *const *)(PNB + sizeof PN_DTIME - 1u + sizeof PN_HPROG - 1u + sizeof PN_LSYNC - 1u + sizeof PN_AMODE - 1u + sizeof PN_SCALE - 1u + sizeof PN_DTYPE - 1u + sizeof PN_RTYPE - 1u + sizeof PN_APDIV - 1u + sizeof PN_MSRC - 1u + sizeof PN_MDST - 1u + sizeof PN_ENGNAME - 1u + sizeof PN_LWAVE - 1u + sizeof PN_LWAVE6 - 1u + sizeof PN_DIV - 1u + sizeof PN_DRTIM - 1u + sizeof PN_ONOFF - 1u + sizeof PN_PFXRES - 1u + sizeof PN_HLEN - 1u + sizeof PN_HSKIP - 1u + sizeof PN_QUANT - 1u + sizeof PN_FTYPE - 1u + sizeof PN_VOICE - 1u + sizeof PN_GLMODE - 1u + sizeof PN_PRIO - 1u + sizeof PN_ALLOC - 1u))
#define N_CLOCK ((const char *const *)(PNB + sizeof PN_DTIME - 1u + sizeof PN_HPROG - 1u + sizeof PN_LSYNC - 1u + sizeof PN_AMODE - 1u + sizeof PN_SCALE - 1u + sizeof PN_DTYPE - 1u + sizeof PN_RTYPE - 1u + sizeof PN_APDIV - 1u + sizeof PN_MSRC - 1u + sizeof PN_MDST - 1u + sizeof PN_ENGNAME - 1u + sizeof PN_LWAVE - 1u + sizeof PN_LWAVE6 - 1u + sizeof PN_DIV - 1u + sizeof PN_DRTIM - 1u + sizeof PN_ONOFF - 1u + sizeof PN_PFXRES - 1u + sizeof PN_HLEN - 1u + sizeof PN_HSKIP - 1u + sizeof PN_QUANT - 1u + sizeof PN_FTYPE - 1u + sizeof PN_VOICE - 1u + sizeof PN_GLMODE - 1u + sizeof PN_PRIO - 1u + sizeof PN_ALLOC - 1u + sizeof PN_ORDER - 1u))
#define N_MIDI_INPUT ((const char *const *)(PNB + sizeof PN_DTIME - 1u + sizeof PN_HPROG - 1u + sizeof PN_LSYNC - 1u + sizeof PN_AMODE - 1u + sizeof PN_SCALE - 1u + sizeof PN_DTYPE - 1u + sizeof PN_RTYPE - 1u + sizeof PN_APDIV - 1u + sizeof PN_MSRC - 1u + sizeof PN_MDST - 1u + sizeof PN_ENGNAME - 1u + sizeof PN_LWAVE - 1u + sizeof PN_LWAVE6 - 1u + sizeof PN_DIV - 1u + sizeof PN_DRTIM - 1u + sizeof PN_ONOFF - 1u + sizeof PN_PFXRES - 1u + sizeof PN_HLEN - 1u + sizeof PN_HSKIP - 1u + sizeof PN_QUANT - 1u + sizeof PN_FTYPE - 1u + sizeof PN_VOICE - 1u + sizeof PN_GLMODE - 1u + sizeof PN_PRIO - 1u + sizeof PN_ALLOC - 1u + sizeof PN_ORDER - 1u + sizeof PN_CLOCK - 1u))
#define N_ROUTE ((const char *const *)(PNB + sizeof PN_DTIME - 1u + sizeof PN_HPROG - 1u + sizeof PN_LSYNC - 1u + sizeof PN_AMODE - 1u + sizeof PN_SCALE - 1u + sizeof PN_DTYPE - 1u + sizeof PN_RTYPE - 1u + sizeof PN_APDIV - 1u + sizeof PN_MSRC - 1u + sizeof PN_MDST - 1u + sizeof PN_ENGNAME - 1u + sizeof PN_LWAVE - 1u + sizeof PN_LWAVE6 - 1u + sizeof PN_DIV - 1u + sizeof PN_DRTIM - 1u + sizeof PN_ONOFF - 1u + sizeof PN_PFXRES - 1u + sizeof PN_HLEN - 1u + sizeof PN_HSKIP - 1u + sizeof PN_QUANT - 1u + sizeof PN_FTYPE - 1u + sizeof PN_VOICE - 1u + sizeof PN_GLMODE - 1u + sizeof PN_PRIO - 1u + sizeof PN_ALLOC - 1u + sizeof PN_ORDER - 1u + sizeof PN_CLOCK - 1u + sizeof PN_MIDI_INPUT - 1u))
#define N_GO ((const char *const *)(PNB + sizeof PN_DTIME - 1u + sizeof PN_HPROG - 1u + sizeof PN_LSYNC - 1u + sizeof PN_AMODE - 1u + sizeof PN_SCALE - 1u + sizeof PN_DTYPE - 1u + sizeof PN_RTYPE - 1u + sizeof PN_APDIV - 1u + sizeof PN_MSRC - 1u + sizeof PN_MDST - 1u + sizeof PN_ENGNAME - 1u + sizeof PN_LWAVE - 1u + sizeof PN_LWAVE6 - 1u + sizeof PN_DIV - 1u + sizeof PN_DRTIM - 1u + sizeof PN_ONOFF - 1u + sizeof PN_PFXRES - 1u + sizeof PN_HLEN - 1u + sizeof PN_HSKIP - 1u + sizeof PN_QUANT - 1u + sizeof PN_FTYPE - 1u + sizeof PN_VOICE - 1u + sizeof PN_GLMODE - 1u + sizeof PN_PRIO - 1u + sizeof PN_ALLOC - 1u + sizeof PN_ORDER - 1u + sizeof PN_CLOCK - 1u + sizeof PN_MIDI_INPUT - 1u + sizeof PN_ROUTE - 1u))
#define N_SLCR ((const char *const *)(PNB + sizeof PN_DTIME - 1u + sizeof PN_HPROG - 1u + sizeof PN_LSYNC - 1u + sizeof PN_AMODE - 1u + sizeof PN_SCALE - 1u + sizeof PN_DTYPE - 1u + sizeof PN_RTYPE - 1u + sizeof PN_APDIV - 1u + sizeof PN_MSRC - 1u + sizeof PN_MDST - 1u + sizeof PN_ENGNAME - 1u + sizeof PN_LWAVE - 1u + sizeof PN_LWAVE6 - 1u + sizeof PN_DIV - 1u + sizeof PN_DRTIM - 1u + sizeof PN_ONOFF - 1u + sizeof PN_PFXRES - 1u + sizeof PN_HLEN - 1u + sizeof PN_HSKIP - 1u + sizeof PN_QUANT - 1u + sizeof PN_FTYPE - 1u + sizeof PN_VOICE - 1u + sizeof PN_GLMODE - 1u + sizeof PN_PRIO - 1u + sizeof PN_ALLOC - 1u + sizeof PN_ORDER - 1u + sizeof PN_CLOCK - 1u + sizeof PN_MIDI_INPUT - 1u + sizeof PN_ROUTE - 1u + sizeof PN_GO - 1u))
#define N_SLDIV ((const char *const *)(PNB + sizeof PN_DTIME - 1u + sizeof PN_HPROG - 1u + sizeof PN_LSYNC - 1u + sizeof PN_AMODE - 1u + sizeof PN_SCALE - 1u + sizeof PN_DTYPE - 1u + sizeof PN_RTYPE - 1u + sizeof PN_APDIV - 1u + sizeof PN_MSRC - 1u + sizeof PN_MDST - 1u + sizeof PN_ENGNAME - 1u + sizeof PN_LWAVE - 1u + sizeof PN_LWAVE6 - 1u + sizeof PN_DIV - 1u + sizeof PN_DRTIM - 1u + sizeof PN_ONOFF - 1u + sizeof PN_PFXRES - 1u + sizeof PN_HLEN - 1u + sizeof PN_HSKIP - 1u + sizeof PN_QUANT - 1u + sizeof PN_FTYPE - 1u + sizeof PN_VOICE - 1u + sizeof PN_GLMODE - 1u + sizeof PN_PRIO - 1u + sizeof PN_ALLOC - 1u + sizeof PN_ORDER - 1u + sizeof PN_CLOCK - 1u + sizeof PN_MIDI_INPUT - 1u + sizeof PN_ROUTE - 1u + sizeof PN_GO - 1u + sizeof PN_SLCR - 1u))
#define N_SLPQ ((const char *const *)(PNB + sizeof PN_DTIME - 1u + sizeof PN_HPROG - 1u + sizeof PN_LSYNC - 1u + sizeof PN_AMODE - 1u + sizeof PN_SCALE - 1u + sizeof PN_DTYPE - 1u + sizeof PN_RTYPE - 1u + sizeof PN_APDIV - 1u + sizeof PN_MSRC - 1u + sizeof PN_MDST - 1u + sizeof PN_ENGNAME - 1u + sizeof PN_LWAVE - 1u + sizeof PN_LWAVE6 - 1u + sizeof PN_DIV - 1u + sizeof PN_DRTIM - 1u + sizeof PN_ONOFF - 1u + sizeof PN_PFXRES - 1u + sizeof PN_HLEN - 1u + sizeof PN_HSKIP - 1u + sizeof PN_QUANT - 1u + sizeof PN_FTYPE - 1u + sizeof PN_VOICE - 1u + sizeof PN_GLMODE - 1u + sizeof PN_PRIO - 1u + sizeof PN_ALLOC - 1u + sizeof PN_ORDER - 1u + sizeof PN_CLOCK - 1u + sizeof PN_MIDI_INPUT - 1u + sizeof PN_ROUTE - 1u + sizeof PN_GO - 1u + sizeof PN_SLCR - 1u + sizeof PN_SLDIV - 1u))
#define N_APSYNC ((const char *const *)(PNB + sizeof PN_DTIME - 1u + sizeof PN_HPROG - 1u + sizeof PN_LSYNC - 1u + sizeof PN_AMODE - 1u + sizeof PN_SCALE - 1u + sizeof PN_DTYPE - 1u + sizeof PN_RTYPE - 1u + sizeof PN_APDIV - 1u + sizeof PN_MSRC - 1u + sizeof PN_MDST - 1u + sizeof PN_ENGNAME - 1u + sizeof PN_LWAVE - 1u + sizeof PN_LWAVE6 - 1u + sizeof PN_DIV - 1u + sizeof PN_DRTIM - 1u + sizeof PN_ONOFF - 1u + sizeof PN_PFXRES - 1u + sizeof PN_HLEN - 1u + sizeof PN_HSKIP - 1u + sizeof PN_QUANT - 1u + sizeof PN_FTYPE - 1u + sizeof PN_VOICE - 1u + sizeof PN_GLMODE - 1u + sizeof PN_PRIO - 1u + sizeof PN_ALLOC - 1u + sizeof PN_ORDER - 1u + sizeof PN_CLOCK - 1u + sizeof PN_MIDI_INPUT - 1u + sizeof PN_ROUTE - 1u + sizeof PN_GO - 1u + sizeof PN_SLCR - 1u + sizeof PN_SLDIV - 1u + sizeof PN_SLPQ - 1u))
#define N_DKEYMODE ((const char *const *)(PNB + sizeof PN_DTIME - 1u + sizeof PN_HPROG - 1u + sizeof PN_LSYNC - 1u + sizeof PN_AMODE - 1u + sizeof PN_SCALE - 1u + sizeof PN_DTYPE - 1u + sizeof PN_RTYPE - 1u + sizeof PN_APDIV - 1u + sizeof PN_MSRC - 1u + sizeof PN_MDST - 1u + sizeof PN_ENGNAME - 1u + sizeof PN_LWAVE - 1u + sizeof PN_LWAVE6 - 1u + sizeof PN_DIV - 1u + sizeof PN_DRTIM - 1u + sizeof PN_ONOFF - 1u + sizeof PN_PFXRES - 1u + sizeof PN_HLEN - 1u + sizeof PN_HSKIP - 1u + sizeof PN_QUANT - 1u + sizeof PN_FTYPE - 1u + sizeof PN_VOICE - 1u + sizeof PN_GLMODE - 1u + sizeof PN_PRIO - 1u + sizeof PN_ALLOC - 1u + sizeof PN_ORDER - 1u + sizeof PN_CLOCK - 1u + sizeof PN_MIDI_INPUT - 1u + sizeof PN_ROUTE - 1u + sizeof PN_GO - 1u + sizeof PN_SLCR - 1u + sizeof PN_SLDIV - 1u + sizeof PN_SLPQ - 1u + sizeof PN_APSYNC - 1u))
#define N_TRKS ((const char *const *)(PNB + sizeof PN_DTIME - 1u + sizeof PN_HPROG - 1u + sizeof PN_LSYNC - 1u + sizeof PN_AMODE - 1u + sizeof PN_SCALE - 1u + sizeof PN_DTYPE - 1u + sizeof PN_RTYPE - 1u + sizeof PN_APDIV - 1u + sizeof PN_MSRC - 1u + sizeof PN_MDST - 1u + sizeof PN_ENGNAME - 1u + sizeof PN_LWAVE - 1u + sizeof PN_LWAVE6 - 1u + sizeof PN_DIV - 1u + sizeof PN_DRTIM - 1u + sizeof PN_ONOFF - 1u + sizeof PN_PFXRES - 1u + sizeof PN_HLEN - 1u + sizeof PN_HSKIP - 1u + sizeof PN_QUANT - 1u + sizeof PN_FTYPE - 1u + sizeof PN_VOICE - 1u + sizeof PN_GLMODE - 1u + sizeof PN_PRIO - 1u + sizeof PN_ALLOC - 1u + sizeof PN_ORDER - 1u + sizeof PN_CLOCK - 1u + sizeof PN_MIDI_INPUT - 1u + sizeof PN_ROUTE - 1u + sizeof PN_GO - 1u + sizeof PN_SLCR - 1u + sizeof PN_SLDIV - 1u + sizeof PN_SLPQ - 1u + sizeof PN_APSYNC - 1u + sizeof PN_DKEYMODE - 1u))
#define N_LMODE ((const char *const *)(PNB + sizeof PN_DTIME - 1u + sizeof PN_HPROG - 1u + sizeof PN_LSYNC - 1u + sizeof PN_AMODE - 1u + sizeof PN_SCALE - 1u + sizeof PN_DTYPE - 1u + sizeof PN_RTYPE - 1u + sizeof PN_APDIV - 1u + sizeof PN_MSRC - 1u + sizeof PN_MDST - 1u + sizeof PN_ENGNAME - 1u + sizeof PN_LWAVE - 1u + sizeof PN_LWAVE6 - 1u + sizeof PN_DIV - 1u + sizeof PN_DRTIM - 1u + sizeof PN_ONOFF - 1u + sizeof PN_PFXRES - 1u + sizeof PN_HLEN - 1u + sizeof PN_HSKIP - 1u + sizeof PN_QUANT - 1u + sizeof PN_FTYPE - 1u + sizeof PN_VOICE - 1u + sizeof PN_GLMODE - 1u + sizeof PN_PRIO - 1u + sizeof PN_ALLOC - 1u + sizeof PN_ORDER - 1u + sizeof PN_CLOCK - 1u + sizeof PN_MIDI_INPUT - 1u + sizeof PN_ROUTE - 1u + sizeof PN_GO - 1u + sizeof PN_SLCR - 1u + sizeof PN_SLDIV - 1u + sizeof PN_SLPQ - 1u + sizeof PN_APSYNC - 1u + sizeof PN_DKEYMODE - 1u + sizeof PN_TRKS - 1u))
#define N_RFOLW ((const char *const *)(PNB + sizeof PN_DTIME - 1u + sizeof PN_HPROG - 1u + sizeof PN_LSYNC - 1u + sizeof PN_AMODE - 1u + sizeof PN_SCALE - 1u + sizeof PN_DTYPE - 1u + sizeof PN_RTYPE - 1u + sizeof PN_APDIV - 1u + sizeof PN_MSRC - 1u + sizeof PN_MDST - 1u + sizeof PN_ENGNAME - 1u + sizeof PN_LWAVE - 1u + sizeof PN_LWAVE6 - 1u + sizeof PN_DIV - 1u + sizeof PN_DRTIM - 1u + sizeof PN_ONOFF - 1u + sizeof PN_PFXRES - 1u + sizeof PN_HLEN - 1u + sizeof PN_HSKIP - 1u + sizeof PN_QUANT - 1u + sizeof PN_FTYPE - 1u + sizeof PN_VOICE - 1u + sizeof PN_GLMODE - 1u + sizeof PN_PRIO - 1u + sizeof PN_ALLOC - 1u + sizeof PN_ORDER - 1u + sizeof PN_CLOCK - 1u + sizeof PN_MIDI_INPUT - 1u + sizeof PN_ROUTE - 1u + sizeof PN_GO - 1u + sizeof PN_SLCR - 1u + sizeof PN_SLDIV - 1u + sizeof PN_SLPQ - 1u + sizeof PN_APSYNC - 1u + sizeof PN_DKEYMODE - 1u + sizeof PN_TRKS - 1u + sizeof PN_LMODE - 1u))
#define N_AOCT ((const char *const *)(PNB + sizeof PN_DTIME - 1u + sizeof PN_HPROG - 1u + sizeof PN_LSYNC - 1u + sizeof PN_AMODE - 1u + sizeof PN_SCALE - 1u + sizeof PN_DTYPE - 1u + sizeof PN_RTYPE - 1u + sizeof PN_APDIV - 1u + sizeof PN_MSRC - 1u + sizeof PN_MDST - 1u + sizeof PN_ENGNAME - 1u + sizeof PN_LWAVE - 1u + sizeof PN_LWAVE6 - 1u + sizeof PN_DIV - 1u + sizeof PN_DRTIM - 1u + sizeof PN_ONOFF - 1u + sizeof PN_PFXRES - 1u + sizeof PN_HLEN - 1u + sizeof PN_HSKIP - 1u + sizeof PN_QUANT - 1u + sizeof PN_FTYPE - 1u + sizeof PN_VOICE - 1u + sizeof PN_GLMODE - 1u + sizeof PN_PRIO - 1u + sizeof PN_ALLOC - 1u + sizeof PN_ORDER - 1u + sizeof PN_CLOCK - 1u + sizeof PN_MIDI_INPUT - 1u + sizeof PN_ROUTE - 1u + sizeof PN_GO - 1u + sizeof PN_SLCR - 1u + sizeof PN_SLDIV - 1u + sizeof PN_SLPQ - 1u + sizeof PN_APSYNC - 1u + sizeof PN_DKEYMODE - 1u + sizeof PN_TRKS - 1u + sizeof PN_LMODE - 1u + sizeof PN_RFOLW - 1u))
#define N_ASRC ((const char *const *)(PNB + sizeof PN_DTIME - 1u + sizeof PN_HPROG - 1u + sizeof PN_LSYNC - 1u + sizeof PN_AMODE - 1u + sizeof PN_SCALE - 1u + sizeof PN_DTYPE - 1u + sizeof PN_RTYPE - 1u + sizeof PN_APDIV - 1u + sizeof PN_MSRC - 1u + sizeof PN_MDST - 1u + sizeof PN_ENGNAME - 1u + sizeof PN_LWAVE - 1u + sizeof PN_LWAVE6 - 1u + sizeof PN_DIV - 1u + sizeof PN_DRTIM - 1u + sizeof PN_ONOFF - 1u + sizeof PN_PFXRES - 1u + sizeof PN_HLEN - 1u + sizeof PN_HSKIP - 1u + sizeof PN_QUANT - 1u + sizeof PN_FTYPE - 1u + sizeof PN_VOICE - 1u + sizeof PN_GLMODE - 1u + sizeof PN_PRIO - 1u + sizeof PN_ALLOC - 1u + sizeof PN_ORDER - 1u + sizeof PN_CLOCK - 1u + sizeof PN_MIDI_INPUT - 1u + sizeof PN_ROUTE - 1u + sizeof PN_GO - 1u + sizeof PN_SLCR - 1u + sizeof PN_SLDIV - 1u + sizeof PN_SLPQ - 1u + sizeof PN_APSYNC - 1u + sizeof PN_DKEYMODE - 1u + sizeof PN_TRKS - 1u + sizeof PN_LMODE - 1u + sizeof PN_RFOLW - 1u + sizeof PN_AOCT - 1u))
#define N_ADEST ((const char *const *)(PNB + sizeof PN_DTIME - 1u + sizeof PN_HPROG - 1u + sizeof PN_LSYNC - 1u + sizeof PN_AMODE - 1u + sizeof PN_SCALE - 1u + sizeof PN_DTYPE - 1u + sizeof PN_RTYPE - 1u + sizeof PN_APDIV - 1u + sizeof PN_MSRC - 1u + sizeof PN_MDST - 1u + sizeof PN_ENGNAME - 1u + sizeof PN_LWAVE - 1u + sizeof PN_LWAVE6 - 1u + sizeof PN_DIV - 1u + sizeof PN_DRTIM - 1u + sizeof PN_ONOFF - 1u + sizeof PN_PFXRES - 1u + sizeof PN_HLEN - 1u + sizeof PN_HSKIP - 1u + sizeof PN_QUANT - 1u + sizeof PN_FTYPE - 1u + sizeof PN_VOICE - 1u + sizeof PN_GLMODE - 1u + sizeof PN_PRIO - 1u + sizeof PN_ALLOC - 1u + sizeof PN_ORDER - 1u + sizeof PN_CLOCK - 1u + sizeof PN_MIDI_INPUT - 1u + sizeof PN_ROUTE - 1u + sizeof PN_GO - 1u + sizeof PN_SLCR - 1u + sizeof PN_SLDIV - 1u + sizeof PN_SLPQ - 1u + sizeof PN_APSYNC - 1u + sizeof PN_DKEYMODE - 1u + sizeof PN_TRKS - 1u + sizeof PN_LMODE - 1u + sizeof PN_RFOLW - 1u + sizeof PN_AOCT - 1u + sizeof PN_ASRC - 1u))
#define N_AMODE_N 35u                                  /* (v1.5.0: HARM INV STACK, seq.c AM_HARM ..; SPIRAL .. SHUFFL, JIANT FM's) */
#define N_SCALE_N 16u
#define N_DTYPE_N 17u
#define N_RTYPE_N 5u
#define N_APDIV_N 8u
#define N_MSRC_N 33u
#define N_MDST_N 45u
#define N_ENGNAME_N 20u
#define N_HPROG_N 56u
#define N_LWAVE_N 5u
#define N_LWAVE6_N 6u
#define N_DIV_N 10u
#define N_DRTIM_N 7u
#define N_ONOFF_N 2u
#define N_PFXRES_N 3u
#define N_HLEN_N 5u
#define N_HSKIP_N 7u
#define N_QUANT_N 4u
#define N_FTYPE_N 7u
#define N_VOICE_N 5u
#define N_GLMODE_N 2u
#define N_PRIO_N 3u
#define N_ALLOC_N 2u
#define N_ORDER_N 2u
#define N_CLOCK_N 3u
#define N_MIDI_INPUT_N 2u
#define N_ROUTE_N 2u
#define N_GO_N 2u
#define N_SLCR_N 3u
#define N_SLDIV_N 6u
#define N_SLPQ_N 2u
#define N_APSYNC_N 2u
#define N_DKEYMODE_N 2u
#define N_TRKS_N 2u
#define N_LMODE_N 2u
#define N_RFOLW_N 7u
#define PN_AT(l, i) str_nth((const char *)(l), (unsigned)(i))   /* a packed list's name i */
/* an F_ENUM's name i: a list of PNB's or of pointers */
static __attribute__((noinline)) const char *desc_nm(const param_desc_t *d, int32_t i)
{
    const char *p = (const char *)d->names;
    if (d->names == N_WAVEF && (uint32_t)i - WT_U0 < WT_NS)   /* (v1.3b5) WAVE A's user tables, by slot */
        return str_nth(WT_UNM, (unsigned)i - WT_U0);
    return (uintptr_t)p - (uintptr_t)PNB < sizeof PNB || (uintptr_t)p - (uintptr_t)PNE < sizeof PNE ?
           str_nth(p, (unsigned)(d->min < 0 ? i - d->min : i)) :   /* (v1.1b11: a packed list below 0, MATH's TIME from
                                                         * LOCK -1, named from its min; a pointer list's, FUNC's RATE, its
                                                         * pointer moved to 0) */
           d->names[i];   /* (v1.1b7: PNE) */
}

#define PD(l, f, mn, mx, df) {l, f, mn, mx, df, 0}
#define PE(l, n, df) {l, F_ENUM, 0, (int16_t)(sizeof(n) / sizeof(n[0]) - 1), df, n}

static const param_desc_t TP[P_COUNT];
/* (V10.6i) a factory preset's movement (preset_t.mod): each pair a common parameter (< P_E0) and its value, within its
 * range (ui.c apply_preset_to, tests/hostsim.c) */
_Static_assert(P_E0 <= 127, "preset_t.mod names a parameter in an int8_t");
static const param_desc_t *track_desc(const track_t*,uint32_t);
static const param_desc_t UG_DESC[2] __attribute__((section(".rodata.tape"))) = {   /* (v1.1b12) USER: SEED B, MUTA */
    PD("SEED B", F_INT, 0, 191, 0), PD("MUTA", F_INT, 0, 127, 0)};
static const param_desc_t *hv_desc(const track_t *t, uint32_t id);   /* (v1.4.4, eng_hive.c: HIVE's MATERIAL SOURCE, its
                                                         * pick, TUNE / VAR) */
static __attribute__((noinline)) void preset_mods(track_t *t, const preset_t *pr)
{
    const int8_t *m = pr->mod;
    for (; m && m[0] >= 0; m += 2)
        if (m[0] < P_E0)
            {const param_desc_t*d=track_desc(t,m[0]);t->p[m[0]]=(int16_t)clamp(m[1],d->min,d->max);}
}
static const param_desc_t TP[P_COUNT] = {
    [P_LEVEL] = PD("LEVEL", F_DB, 0, 127, 104),
    [P_ATK] = PD("ATK", F_TIME, 0, 127, 10),
    [P_DEC] = PD("DEC", F_TIME, 0, 127, 70),
    [P_SUS] = PD("SUS", F_PCT, 0, 127, 90),
    [P_REL] = PD("REL", F_TIME, 0, 127, 60),
    [P_ED_FLT] = PD("FILTER", F_BIPCT, -64, 63, 0),
    [P_ED_PIT] = PD("PITCH", F_BIPCT, -64, 63, 0),
    [P_ED_SHP] = PD("SHAPE", F_BIPCT, -64, 63, 0),
    [P_ED_FX] = {"LOOP", F_ENUM, 0, N_ONOFF_N - 1, 0, N_ONOFF},          /* (JIANT 0.4, P_ELOOP) ON: held, the ENV starts again at the sustain */
    [P_LRATE] = PD("RATE", F_LFOHZ, -14, 127, 60),  /* (JIANT 0.6.51) below 0 in time: 4BAR .. 1/32 (N_LSYNC) */
    [P_LWAVE] = {"WAVE", F_ENUM, 0, N_LWAVE6_N - 1, 0, N_LWAVE6},
    [P_LPHASE] = PD("PHASE", F_INT, -1, 127, 0),   /* (JIANT 0.6.51) -1: FREE, never restarted by a note (0.9.18: nor its
                                                     * FADE); the pages show it as MODE TRIG / FREE and PHASE 0..127 */
    [P_LFADE] = PD("FADE", F_TIME, 0, 127, 0),
    [P_LD_PIT] = PD("PITCH", F_BIPCT, -64, 63, 0),
    [P_LD_FLT] = PD("FILTER", F_BIPCT, -64, 63, 0),
    [P_LD_SHP] = PD("SHAPE", F_BIPCT, -64, 63, 0),
    [P_LD_AMP] = PD("AMP", F_PCT, 0, 127, 0),
    [P_AMODE] = {"MODE", F_ENUM, 0, N_AMODE_N - 1, 0, N_AMODE},
    [P_ARATE] = {"RATE", F_ENUM, 0, N_DIV_N - 1, 2, N_DIV},
    [P_AOCT] = {"OCT", F_ENUM, 1, 12, 1, N_AOCT},   /* (v1.5.0) 5..12 the octaves down and centred */
    [P_AGATE] = PD("GATE", F_PCT, 1, 127, 64),
    [P_ASWING] = PD("ARP SWG", F_PCT, 0, 100, 0),
    [P_APROB] = PD("PROB", F_PCT, 0, 127, 127),
    [P_AHOLD] = {"HOLD", F_ENUM, 0, N_ONOFF_N - 1, 0, N_ONOFF},
    [P_AORDER] = {"ORDER", F_ENUM, 0, N_ORDER_N - 1, 0, N_ORDER},
    [P_ROOT] = PD("ROOT", F_NOTE, 0, 11, 0),
    [P_SCALE] = {"SCALE", F_ENUM, 0, N_SCALE_N - 1, 0, N_SCALE},
    [P_QUANT] = {"KEY SNAP", F_ENUM, 0, N_QUANT_N - 1, 0, N_QUANT},
    [P_TRANS] = PD("TRANS", F_SEMI, -24, 24, 0),
    [P_SLEN] = PD("LEN", F_STEPS, 1, NSTEP, 16),
    [P_SDIV] = {"DIV", F_ENUM, 0, N_DIV_N - 1, 2, N_DIV},
    [P_SSWING] = PD("SWING", F_PCT, 0, 100, 0),
    [P_SGATE] = PD("GATE", F_PCT, 1, 127, 127),   /* (V10.6z4, the owner: 100 %, was 50 %; stored as before: param_store_def) */
    [P_DIST] = PD("DIST", F_PCT, 0, 127, 0),
    [P_CHOR] = PD("CHORUS", F_PCT, 0, 127, 0),
    [P_DLY] = PD("DLY", F_PCT, 0, 127, 0),
    [P_REV] = PD("REV", F_PCT, 0, 127, 0),
    [P_VOICE] = {"POLY", F_ENUM, 0, N_VOICE_N - 1, 0, N_VOICE},         /* (codex/coherence: was VOICE, the engine's, the group's and the page's) */
    [P_GLIDE] = PD("GLIDE", F_TIME, 0, 127, 0),
    [P_GLMODE] = {"GL MODE", F_ENUM, 0, N_GLMODE_N - 1, 0, N_GLMODE},    /* (codex/coherence: the glide's MODE) */
    [P_PRIO] = {"PRIO", F_ENUM, 0, N_PRIO_N - 1, 0, N_PRIO},
    [P_ALLOC] = {"ALLOC", F_ENUM, 0, N_ALLOC_N - 1, 0, N_ALLOC},
    [P_DETUNE] = PD("UNISON", F_PCT, 0, 127, 40),   /* (codex/coherence) UNISON's detune, how far apart (was DETUNE, a
                                                     * bare number: the engines' DETUNE is another) */
    [P_PAN] = PD("PAN", F_BIPCT, -64, 63, 0),
    [P_MUTE] = {"MUTE", F_ENUM, 0, N_ONOFF_N - 1, 0, N_ONOFF},
    [P_APDEP] = PD("DEPTH", F_PCT, 0, 127, 0),       /* (JIANT 0.6.9) AUTO PAN (core.h: the old SLICER's slots) */
    [P_APRATE] = PD("RATE", F_LFOHZ, 0, 127, 2),    /* (BEAT: 0..7, page_desc AP_BEAT) */
    [P_APWAVE] = {"WAVE", F_ENUM, 0, N_LWAVE_N - 1, 1, N_LWAVE},
    [P_APSYNC] = {"SYNC", F_ENUM, 0, N_APSYNC_N - 1, 1, N_APSYNC},
#define MSLOT(k) [P_M##k##SRC] = {"SRC" #k, F_ENUM, 0, N_MSRC_N - 1, 0, N_MSRC}, [P_M##k##DST] = {"DEST" #k, F_ENUM, 0, N_MDST_N - 1, 0, N_MDST}, \
                 [P_M##k##AMT] = PD("AMT" #k, F_BIPCT, -128, 127, 0)   /* (v1.1b2, JIANT FM V10.8.51's: -200 .. +198 %, 64 100 %;
                                                         * was -64..63; stored as a byte value + 64, 192..255 the
                                                         * negatives: project.c, upreset.c) */
    MSLOT(1), MSLOT(2), MSLOT(3), MSLOT(4),
#undef MSLOT
/* the OP ENV / OP LEVEL values of DIGITAL (ids 61..80): with FELUCCA_FM4 its operator envelopes; without it
 * inert, on no page and in no editor layout, (DIGITAL retired: read by nothing, its conversion gone). Their labels
 * stay: the editor's library files key parameters by label ("ATK#2" ..), so an old file's values still find them */
#define FMOP(k) [P_FM##k##_ATK] = PD("ATK", F_TIME, 0, 127, 0), \
                [P_FM##k##_DEC] = PD("DEC", F_TIME, 0, 127, 0), \
                [P_FM##k##_SUS] = PD("SUS", F_PCT, 0, 127, 127), \
                [P_FM##k##_REL] = PD("REL", F_TIME, 0, 127, 0), \
                [P_FM##k##_LEVEL] = PD("LEVEL", F_PCT, 0, 127, 127)
    FMOP(1), FMOP(3), FMOP(4),
    [P_FM2_ATK] = PD("ATK", F_TIME, 0, 127, 0), [P_FM2_DEC] = PD("DEC", F_TIME, 0, 127, 0),
    [P_GAIN] = PD("GAIN", F_INT_DB, 0, 12, 0),    /* (gainall) a synth's GAIN, 0 .. +12 dB (core.h P_GAIN; was OP2's SUS, HUMAN GATE) */
    [P_FM2_REL] = PD("REL", F_TIME, 0, 127, 0), [P_FM2_LEVEL] = PD("LEVEL", F_PCT, 0, 127, 127),
    [P_CAOS] = PD("CAOS", F_PCT, 0, 127, 0),      /* (JIANT BYTE) WHEEL's ROTOR's two (127 before, its 100 %): MATH's CAOS and */
    [P_KEY] = PD("TIME", F_INT, -1, 127, 0),      /* (JIANT BYTE: MATH's TIME -1..2 (MATH_CAOS; v1.1b11: -1 LOCK, core.h);
                                                         * DRUM's GAIN 0..127) */         /* KEY start at 0 (the formula as written, LIBRE); MATH_CAOS shows them */

#undef FMOP
    [P_SOFS] = PD("ROTATE", F_INT, -32, 32, 0),    /* the sequence played OFS steps later (seq.c seq_src; 0.6.92: was OFFSET) */
    [P_POFS] = PD("PITCH", F_SEMI, -24, 24, 0),   /* its notes PIT semitones up (not on a kit) */
/* the DRUM engine's lane levels (eng_drum.c, #97): 100 % = the kit as designed (the sound before 1.1) */
#define LANE(k, l) [P_LN0 + (k)] = PD(l, F_PCT, 0, 127, 127)
    LANE(0, "KICK"), LANE(1, "SNARE"), LANE(2, "CLAP"), LANE(3, "HATCL"),
    LANE(4, "HATOP"), LANE(5, "TOM"), LANE(6, "RIM"), LANE(7, "BELL"),
#undef LANE
    [P_DTYPE] = {"TYPE", F_ENUM, 0, N_DTYPE_N - 1, 0, N_DTYPE},         /* (JIANT) DIST: SOFT (as before) HARD FOLD RECT AMP */
    [P_DTONE] = PD("TONE", F_BIPCT, -64, 63, 0),   /* .. its tone: darker / brighter */
    [P_MSLEN] = PD("LEN", F_STEPS, 1, 16, 16),  /* (JIANT) the modulation sequence (mod.c MS_STEP) */
    [P_MSDIV] = {"DIV", F_ENUM, 0, N_DIV_N - 1, 2, N_DIV},
    [P_MSSLW] = PD("SLEW", F_PCT, 0, 127, 0),
#define MSTEP(k) [P_MS0 + (k)] = PD("LEVEL", F_PCT, 0, 127, 0)
    MSTEP(0), MSTEP(1), MSTEP(2), MSTEP(3), MSTEP(4), MSTEP(5), MSTEP(6), MSTEP(7),
    MSTEP(8), MSTEP(9), MSTEP(10), MSTEP(11), MSTEP(12), MSTEP(13), MSTEP(14), MSTEP(15),
#undef MSTEP
    [P_FTYPE] = {"TYPE", F_ENUM, 0, N_FTYPE_N - 1, 0, N_FTYPE},         /* (JIANT 0.5) the filter: LP (as before) HP BP COMB */
    [P_FCUT] = PD("CUT", F_CUTOFF, 0, 127, 127),  /* .. the other engines' (on the part): open, */
    [P_FRES] = PD("RES", F_PCT, 0, 127, 0),       /* no resonance: out of the chain (its drive: DIST, the part's) */
};

static const param_desc_t GP[G_COUNT] = {
    [G_BPM] = PD("BPM", F_BPM, 40, 240, 120),
    [G_SWING] = PD("G.SWING", F_PCT, 0, 100, 0),
    [G_CLOCK] = {"CLOCK", F_ENUM, 0, N_CLOCK_N - 1, 0, N_CLOCK},
    [G_TUNE] = PD("TUNE", F_INT, -50, 50, 0),
    [G_DTIME] = {"TIME", F_ENUM, 0, N_DTIME_N - 1, 1, N_DTIME},               /* (JIANT 0.4: past the divisions, free times) */
    [G_DFDBK] = PD("FEEDBK", F_PCT, 0, 120, 60),
    [G_DCOLOR] = PD("TONE", F_PCT, 0, 127, 64),        /* (JIANT 0.4, was COLR + HPF) the repeats: below 64 darker, above
                                                        * thinner (64 open) */
    [G_DMIX] = PD("MIX", F_PCT, 0, 127, 90),
    [G_RSIZE] = PD("SIZE", F_PCT, 0, 127, 90),
    [G_RDAMP] = PD("DAMP", F_PCT, 0, 127, 60),
    [G_CRATE] = PD("RATE", F_LFOHZ, 0, 127, 40),
    [G_CDEPTH] = PD("DEPTH", F_PCT, 0, 127, 60),
    [G_MIDI] = {"MIDI", F_ENUM, 0, N_MIDI_INPUT_N - 1, 0, N_MIDI_INPUT},
    [G_DREL] = PD("REL", F_PCT, 0, 100, 30),     /* DUCK's release: 40 .. 600 ms (fx.c duck_block) */
    [G_ROUTE] = {"ROUTE", F_ENUM, 0, N_ROUTE_N - 1, 0, N_ROUTE},          /* (was "--": stored 0 = CH1-4, as MIDI IN always was) */
    [G_INFO] = PD("CPU", F_INT, 0, 0, 0),
    [G_SLOT] = PD("SLOT", F_INT, 1, 4, 1),
    [G_DJF] = PD("DJ FILT", F_BIPCT, -64, 63, 0),   /* (0.9.1) the master DJ FILTER: 0 off, - low-pass, + high-pass (fx.c) */
    [G_LOAD] = {"LOAD", F_ENUM, 0, N_GO_N - 1, 0, N_GO},
    [G_SAVE] = {"SAVE", F_ENUM, 0, N_GO_N - 1, 0, N_GO},
    [G_ENGSEL] = {"ENG", F_ENUM, 0, N_ENGNAME_N - 1, 0, N_ENGNAME},
    [G_CLIP] = PD("CLIP", F_PCT, 0, 100, 0),     /* the master clipper: drive x1 .. x4 into the soft clip */
    [G_CLRSEQ] = {"CLRSQ", F_ENUM, 0, N_GO_N - 1, 0, N_GO},
    [G_INITSND] = {"INIT", F_ENUM, 0, N_GO_N - 1, 0, N_GO},
    /* the reverb's model on the REVERB page: the id of the old GM drum channel (G_DRCH, inert since 1.0) */
    [G_RTYPE] = {"TYPE", F_ENUM, 0, N_RTYPE_N - 1, 0, N_RTYPE},
    /* (JIANT) the drum bus and the kick's ducking (fx.c, eng_drum.c); the ids of the GM drum part's level and
     * reverb send, inert since 1.0 */
    [G_PUNCH] = PD("PUNCH", F_PCT, 0, 100, 0),    /* DRUM fattened: up to +5 dB the first 4 ms, the body +3 dB (0.5) */
    [G_DUCK] = PD("DUCK", F_PCT, 0, 100, 0),     /* the kick ducks the other parts: up to -18 dB */
    /* (JIANT, FUNB) the buses: not in a project's header (project.c: after the punch-in lane) */
    [G_CSTER] = PD("STEREO", F_BIPCT, -64, 63, 0), /* (0.6.9) the CHORUS's stereo: 0 as before, -64 mono, 63 ~2x (was G_DHPF) */
    [G_WIDTH] = PD("WIDE", F_PCT, 0, 127, 0),    /* the delay's right echo up to 1/32 later, the chorus's taps apart */
    [G_DTYPE] = {"TYPE", F_ENUM, 0, 2, 0, N_DLYTYPE},   /* (0.6.90) ANALOG (saturating, resonant, past 100 % grows) / DIGITAL */
    [G_DPING] = {"PING", F_ENUM, 0, 1, 0, N_ONOFF},   /* (0.6.90) PING-PONG: the repeats left, right, left .. */
    [G_PFXLEN] = PD("LEN", F_INT, 1, 64, 64),    /* (0.6.99) the punch-in lane: its steps and their size */
    [G_PFXRES] = {"RES", F_ENUM, 0, 2, 1, N_PFXRES},
    [G_DRTIM] = {"R TIME", F_ENUM, 0, N_DRTIM_N - 1, 0, N_DRTIM},           /* (V10.49) the right echo's time, a ratio of TIME (fx.c dly_rate) */
    [G_HPROG] = {"PROG", F_ENUM, 0, N_HPROG_N - 1, 0, N_HPROG},            /* (BYTE, FM V10.7.66) SCL > HARMONY */
    [G_HLEN] = {"LENGTH", F_ENUM, 0, N_HLEN_N - 1, 2, N_HLEN},
    [G_HEXT] = PD("EXTENS", F_PCT, 0, 127, 0),   /* (the owner: EVOLVE's place) the chords' extensions */
    [G_HSKIP] = {"SKIP", F_ENUM, 0, N_HSKIP_N - 1, 0, N_HSKIP},
    [G_DDRV] = PD("DRIVE", F_PCT, 0, 100, 0),    /* (snd2) the delay's loop driven: 0 clean as before, 100 x4 into the clip */
    [G_DMOD] = PD("MOD", F_PCT, 0, 127, 0),      /* (0.6.89: 0, the repeats exact copies, by default) */     /* (0.6.86) the delay's drift: WOW + FLUTTER (fx.c dly_wow_adv) */
    [G_RMOD] = PD("MOD", F_PCT, 0, 127, 0),      /* the reverb's modulation depth (ROOM: the combs, SPRING: its wobble) */
    [G_RRATE] = PD("RATE", F_LFOHZ, 0, 127, 30), /* .. its rate */
    [G_RPRE] = PD("PRE", F_INT, -24, 100, 0),    /* the reverb's pre-delay, ms (0.6.12: SHIMMER / CLOUD's AIR, -24..24, below 0) */
    [G_RFILT] = PD("FILT", F_BIPCT, -64, 63, 0), /* (JIANT 0.3) the reverb's input: darker (low-pass) / brighter (low cut) */
    [G_RWIDE] = PD("WIDE", F_PCT, 0, 127, 0),    /* .. its width: its combs (ROOM) / taps (SPRING) apart, left and right */
    [G_DPIT] = PD("PITCH", F_SEMI, -12, 12, 0),  /* the GRAIN delay: each repeat through two grains this far up / down */
    [G_DSPRY] = PD("SPRAY", F_PCT, 0, 127, 0),    /* .. their spray: each grain from a random place (0: plain delay) */
    [G_STRN] = PD("TRANSP", F_INT, -14, 14, 0),  /* (JIANT 0.4) every sequence this many steps up / down its scale (0.6.45:
                                                  * named ALL TR, was STRN: nobody knew what moved their notes) */
    [G_SLMODE] = {"MODE", F_ENUM, 0, N_SLCR_N - 1, 0, N_SLCR},         /* (JIANT 0.6.3) the SLICER bus (slicer.c) */
    [G_SLPAT] = PD("PAT", F_INT, 1, 16, 1),
    [G_SLRATE] = {"RATE", F_ENUM, 0, N_SLDIV_N - 1, 1, N_SLDIV},
    [G_SLDEP] = PD("DEPTH", F_PCT, 0, 127, 127),
    [G_SLT1] = {"T1", F_ENUM, 0, N_ONOFF_N - 1, 1, N_ONOFF}, [G_SLT1 + 1] = {"T2", F_ENUM, 0, N_ONOFF_N - 1, 1, N_ONOFF}, [G_SLT1 + 2] = {"T3", F_ENUM, 0, N_ONOFF_N - 1, 1, N_ONOFF},
    [G_SLT1 + 3] = {"T4", F_ENUM, 0, N_ONOFF_N - 1, 1, N_ONOFF}, [G_SLT1 + 4] = {"T5", F_ENUM, 0, N_ONOFF_N - 1, 1, N_ONOFF}, [G_SLT6] = {"T6", F_ENUM, 0, N_ONOFF_N - 1, 1, N_ONOFF},
    [G_SLFX] = {"FX", F_ENUM, 0, N_ONOFF_N - 1, 1, N_ONOFF},            /* the delay, reverb and chorus returns: on, the tails cut too */
    [G_SLPLEN] = PD("LEN", F_INT, 1, 16, 16),
    [G_SLPQ] = {"QUANT", F_ENUM, 0, N_SLPQ_N - 1, 1, N_SLPQ},            /* the pitch steps: every semitone / the scale's */
    [G_SLP0] = PD("PITCH", F_SEMI, -24, 24, 0), [G_SLP0 + 1] = PD("PITCH", F_SEMI, -24, 24, 0),
    [G_SLP0 + 2] = PD("PITCH", F_SEMI, -24, 24, 0), [G_SLP0 + 3] = PD("PITCH", F_SEMI, -24, 24, 0),
    [G_SLP0 + 4] = PD("PITCH", F_SEMI, -24, 24, 0), [G_SLP0 + 5] = PD("PITCH", F_SEMI, -24, 24, 0),
    [G_SLP0 + 6] = PD("PITCH", F_SEMI, -24, 24, 0), [G_SLP0 + 7] = PD("PITCH", F_SEMI, -24, 24, 0),
    [G_SLP0 + 8] = PD("PITCH", F_SEMI, -24, 24, 0), [G_SLP0 + 9] = PD("PITCH", F_SEMI, -24, 24, 0),
    [G_SLP0 + 10] = PD("PITCH", F_SEMI, -24, 24, 0), [G_SLP0 + 11] = PD("PITCH", F_SEMI, -24, 24, 0),
    [G_SLP0 + 12] = PD("PITCH", F_SEMI, -24, 24, 0), [G_SLP0 + 13] = PD("PITCH", F_SEMI, -24, 24, 0),
    [G_SLP0 + 14] = PD("PITCH", F_SEMI, -24, 24, 0), [G_SLP15] = PD("PITCH", F_SEMI, -24, 24, 0),
};

static const param_desc_t LOFI_RTRG = {"RTRG", F_ONOFF, 0, 1, 1, 0};
#define MATH_SPEED MATH_SPEED_D                         /* (v1.1b12 speed) SPEED (MATH's: fp_kp[FK_SPEED]) */   /* (0.6.12) P_LRTRG on a MATH track (V10.6d: ON its default) */
static const param_desc_t TRK_CHANCE = {"CHANCE", F_PCTINV, 0, 127, 0, 0};   /* (0.6.37) P_TCHAN: 0 = 100 % */
static const param_desc_t MORPH_DESC = {"MORPH", F_PCT, 0, 127, 0, 0};   /* (0.6.45) P_MORPH */
static const param_desc_t CLEN_DESC = {"C.LEN", F_STEPS, 0, 64, 0, 0};   /* (0.6.47) P_CLEN (funcmotion, flash: its 65 names
                                                         * gone, F_STEPS shows 0 OFF) */
static const param_desc_t DXIMG_DESC = {"IMAGE", F_INT, 0, 127, 0, 0};       /* (0.6.48) P_DXIMG */
/* (V10.6) SEQ > EUCLID / MODES' knobs (ui_euclid.c: ids ID_EU0 + EK_*, the views of the selected track's settings) */
#define ID_EU0 0xF0u
#define ID_XC0 0xBCu                                    /* (v1.9.0) RADIO's CAPTURE: START STEP LENGTH; + 3 HARM (alien_smp.c
                                                         * xc_desc) */
static const param_desc_t *xc_desc(uint32_t k, int16_t **valp);
#define ID_XM0 0xA0u                                    /* (v1.9.9) RADIO's MIX: LEVEL SN REV SN DLY (alien_smp.c xm_desc; was
                                                         * DRUM-F's SOUND, retired) */
static const param_desc_t *xm_desc(uint32_t k, int16_t **valp);
#define XA_PG(pg) ((pg)->scope == SC_TRACK && (pg)->fam == FAM_EDIT ? ((pg)->id[2] == ID_XC0 + 2u ? 1u : \
                   (pg)->id[0] == P_E4 && (pg)->id[3] == P_E3 ? 3u : (pg)->id[0] == P_E5 && (pg)->id[1] == ID_XC0 ? 4u : (pg)->id[0] == ID_XM0 ? 5u : 0u) : 0u)   /* (v1.9.8)
                                                         * RADIO's SAMPLE 1, PADS 3; (v1.9.9) MODS 4 */
#define ID_AR0 0x90u                                    /* (v1.5.0) the ARP's new knobs (arp_desc): ID_AR0 + AX_* */
#define ID_CL0 0xC0u                                    /* (BYTE) DRONE CLAY's CLAY_NF and its MOD (eng_form.c CL_*, CL_SEL; clay.c clay_desc) */
_Static_assert(ID_CL0 + CL_KEYS < 0xE0u && P_COUNT < ID_CL0, "DRONE CLAY's ids between the parameters and EQ's");
static const param_desc_t *clay_page_desc(const track_t *t, uint32_t f, int16_t **valp);   /* (seq.c clay.c) */
static const param_desc_t *eu_desc(uint32_t k, int16_t **valp);
/* N_CHRD: core.h PNE (v1.1b7) */
/* N_CVOI: core.h PNE (v1.1b7) */
static const param_desc_t CHORD_DESC[3] = {              /* (0.6.81) SCL > CHORD: P_CHRD P_CVOI P_CSTR */
    {"CHORD", F_ENUM, 0, 11, 0, N_CHRD}, {"VOICING", F_ENUM, 0, 3, 0, N_CVOI}, {"STRUM", F_PCT, 0, 127, 0, 0}};
static const param_desc_t ENV2_DESC[4] = {             /* (V10.22) ENV > ENV 2 (core.h P_E2*): as ENV's */
    {"ATK", F_TIME, 0, 127, 0, 0}, {"DEC", F_TIME, 0, 127, 0, 0}, {"SUS", F_PCT, 0, 127, 0, 0},
    {"REL", F_TIME, 0, 127, 0, 0}};
static const param_desc_t HUM_DESC[3] = {                /* (0.6.87) SEQ > HUMAN: P_HVEL P_HTIM P_HGAT (127 = 0 %) */
    {"HUMAN", F_PCTINV, 0, 127, 127, 0}, {"TIME", F_PCTINV, 0, 127, 127, 0}, {"GATE", F_PCTINV, 0, 127, 127, 0}};   /* (0.6.92:
                                                         * one amount, P_HVEL; TIME and GATE stay stored, 127) */
static const param_desc_t RECQ_DESC = {"REC Q", F_PCT, 0, 127, 127, 0};   /* (0.6.88) P_HRQ: 100 % on the grid */
static const param_desc_t DRIFT_DESC = {"DRIFT", F_PCTINV, 0, 127, 127, 0};   /* (0.7.8) P_DRIFT: 127 = 0 % */
static const param_desc_t TVEL_DESC = {"VEL", F_PCT, 0, 127, 127, 0};   /* (after V10.7.2) P_TVEL: 127 = 100 % (core.h) */
/* (JIANT BYTE, the owner: "more power") DRUM-X's GAIN: the kit's sum x1 .. x4 (+12 dB) into its knee (eng_drum.c
 * drum_bus), louder and denser, never past full scale. In P_KEY (MATH's TIME), a kit's own */
static const param_desc_t DRUM_GAIN_DESC = {"GAIN", F_PCT, 0, 127, 0, 0};
static const param_desc_t MATH_CAOS[2] = {          /* (JIANT BYTE) MATH's CAOS and KEY (core.h P_CAOS P_KEY) */
    {"CAOS", F_PCT, 0, 127, 0, 0},
    {"TIME", F_ENUM, LK_LOCK, 2, LK_LOCK, N_KEY},     /* (v1.1b11) LOCK KEY SYNC FIJO, LOCK the new sounds' */
};
/* (bigtext) N_DKEYMODE: packed, PNB */
static const param_desc_t DKEYMODE_DESC = {"KEY MAP",F_ENUM,0,1,1,N_DKEYMODE};   /* (2..9: EXTENDED, eng_drum.c drum_chrom) */
static const param_desc_t SIMG_DESC = {"IMAGE", F_PCTINV, 0, 127, 127, 0};   /* (V10.49) P_SIMG: 127 = 0 % */
static const param_desc_t NONE_DESC = {"-", F_PCTINV, 0, 127, 127, 0};      /* (codex/coherence) EXT's P_SIMG: no card on PLAY 2,
                                                         * the range IMAGE's (an NRPN or a lock keeps its meaning) */
/* (codex/filters2) FILTER 2 and FILTER's DRIVE (core.h P_FKEY ..): 127 = 0 %, SOFT; ANALOG's KEY 127 = 21 % (fkey_rank) */
static const char *const N_FNMD[] = {"DUST", "BREAK", "METAL", "STEP", "SOFT", 0};   /* (by the value: shown right to left) */
/* (codex/filter2-mod) RATE as METAL takes it (its sine's ratio to the note) and BREAK (its step), voice.c fn_tick */
static const char *const N_FRAT[] = {"x4", "x3", "x2.76", "x2", "x1.5", "x1.41", "x1", "x0.5", 0};
static const char *const N_FDIV[] = {"1/32", "1/16T", "1/16", "1/8", 0};
static const char *const N_FDST[] = {"PITCH", "P75", "MIX", "F75", "FILT", 0};   /* (filter2-mod) DEST: P75 3/4 on the pitch */
/* (KEY TRK: -1 NOTE, past 100 %: voice.c kt_note) */
static const param_desc_t FN_DESC[9] = {{"KEY TRK", F_PCTINV, -1, 127, 127, 0}, {"NOISE", F_PCTINV, 0, 127, 127, 0},
    {"RATE", F_PCTINV, 0, 127, 127, 0}, {"MODE", F_INT, 0, 127, 127, N_FNMD}, {"DRIVE", F_PCTINV, 0, 127, 127, 0},
    {"KEY TRK", F_PCT, 0, 127, 127, 0}, {"RATIO", F_INT, 0, 127, 127, N_FRAT}, {"DIV", F_INT, 0, 127, 127, N_FDIV},
    {"DEST", F_INT, 0, 127, 127, N_FDST}};
#define FKEYA_DESC (FN_DESC[5])
#define FN_NAMED(d) ((d)->fmt == F_INT && (d) >= FN_DESC && (d) < FN_DESC + 9)   /* (MODE RATIO DIV DEST: right to left) */
static const param_desc_t *track_desc(const track_t *t, uint32_t id)
{
    const engine_t *en = ENGINES[eng_idx(t->eng_req)];   /* (filters2: once) */
    if (id == MOT_DJF)                                /* (0.9.1) a DJ FILTER record (motion.c): the global's */
        return &GP[G_DJF];
    if (en == &ENG_HIVE && hv_desc(t, id))            /* (v1.4.4) its MATERIAL SOURCE FORMULA / LISTEN / PAD, TUNE / VAR */
        return hv_desc(t, id);
    if (id == P_SIMG && en != &ENG_DRUM)              /* (V10.49) a synth's STEREO IMAGE (codex/coherence:
                                                         * PLAY 2's KNOB 4; EXT: none, its voice is one) */
        return en == &ENG_INPUT ? &NONE_DESC : &SIMG_DESC;
    if (id == P_DKEYMODE && en == &ENG_DRUM) return &DKEYMODE_DESC;
    if (id == P_KEY && en == &ENG_DRUM) return &DRUM_GAIN_DESC;   /* (JIANT BYTE) the kit's GAIN, in TIME's place */
    if (en == &ENG_WAVE && (id == P_MORPH || id == P_DXIMG || id == P_LRTRG || id == P_KEY))   /* (waveframes) VOICES WIDTH
                                                         * BLEND FRAMES, in slots WAVE never read (0: as before) */
        return &WAVE_XDESC[id == P_MORPH ? 0 : id == P_DXIMG ? 1 : id == P_LRTRG ? 2 : 3];
    {   /* (MUTANT V6) SUB RETRIG JUMP TONE CHAOS in slots it never read otherwise; the part's CUT named BRIGHT (one call:
         * mod_track_desc inlines this in the RAM code) */
        const param_desc_t *md = en == &ENG_MUTANT ? mt_desc(id) : 0;
        if (md)
            return md;
    }
    if (id == P_FDST && en != &ENG_DRUM && 1 /* (BYTE: always) */)   /* (filter2-mod) a synth's DEST (VOICE's CONS above) */
        return &FN_DESC[8];
    if (id >= P_FKEY && id <= P_FDRV && en != &ENG_DRUM && 1 /* (BYTE: always) */)   /* (filters2) a synth's FILTER 2, DRIVE */
    {
        uint32_t m = id == P_FNRT ? ((uint32_t)t->p[P_FNMD] & 127u) * 5u >> 7 : 0u;   /* (filter2-mod: RATE by the MODE) */
        return id == P_FKEY && 0 /* (BYTE: never) */ ? &FKEYA_DESC : m == 2u ? &FN_DESC[6] : m == 1u ? &FN_DESC[7] :
               &FN_DESC[id - P_FKEY];
    }
    if (en == &ENG_LOFI && (id == P_UGB || id == P_UGM))   /* (v1.1b12) USER's SEED B, MUTA (usergen.c); (v1.2) BYTE's and
                                                         * FLOAT's ALGO B (ALGO's names), MORPH (eng_lofi.c lofi_mb) */
    {
        static param_desc_t ab;                         /* (ALGO's, its own name) */
        if (t->p[P_E1] == RW_USER || id == P_UGM) return t->p[P_E1] == RW_USER ? &UG_DESC[id == P_UGM] : &MORPH_DESC;
        ab = *lofi_desc(t, 2u); ab.label = "ALGO B";
        return &ab;
    }
    if (id >= P_E0 && id <= P_E7) {                   /* the engine asked for (t->engine follows after a fade) */
        const engine_t *e = en;
        const param_desc_t *d = e->desc ? e->desc(t, id - P_E0) : 0;   /* a mode-dependent label / names */
        return d ? d : &e->edit[id - P_E0];
    }
    if (id == P_LRTRG && ENG_IS_MATH(en))             /* (0.6.12) LOFI's RTRG in DIGITAL's slot */
        return &LOFI_RTRG;
    if (id == P_TCHAN)   /* (0.6.37) SHIFT's CHANCE */
        return &TRK_CHANCE;
    /* (0.6.43) MUTATE's four */
        switch (id) {
        case P_MORPH: return &MORPH_DESC;
        case P_CLEN: return &CLEN_DESC;
        case P_DXIMG: return &DXIMG_DESC;
        case P_CHRD: return &CHORD_DESC[0];
        case P_CVOI: return &CHORD_DESC[1];
        case P_CSTR: return &CHORD_DESC[2];
        case P_HVEL: return &HUM_DESC[0];
        case P_E2ATK: return &ENV2_DESC[0];
        case P_E2DEC: return &ENV2_DESC[1];
        case P_E2SUS: return &ENV2_DESC[2];
        case P_E2REL: return &ENV2_DESC[3];
        case P_HTIM: return &HUM_DESC[1];
        case P_HRQ: return &RECQ_DESC;
        case P_DRIFT: return &DRIFT_DESC;
        case P_TVEL: return &TVEL_DESC;
        case P_CAOS: return &MATH_CAOS[0];          /* (JIANT BYTE: WHEEL's ROTOR's two, MATH's CAOS KEY) */
        case P_KEY: return &MATH_CAOS[1];
        default: break;
        }
    return &TP[id];
}

/* the descriptor of parameter id for engine e without the engine's desc hook (the device display
 * only; range and default are the same): what the editor protocol, user presets and projects use */
static const param_desc_t *param_desc_of(uint32_t e, uint32_t id)
{
    if (id == P_GAIN && e == ENGI_FORM)                 /* (gainall) a FORM part's RATE B there (eng_form.c P_FRB), as stored */
        return &HUM_DESC[2];
    return id >= P_E0 ? &ENGINES[e]->edit[id - P_E0] : &TP[id];
}
/* (V10.6z4) the default a store (projects, user presets) leaves out or fills in: GATE's 50 % as every store before
 * (its value then not written), so one saved at the old default loads 50 %, a new track's 100 % is written */
#define GATE_STORE_DEF 64
static int16_t param_store_def(uint32_t e, uint32_t id)
{
    return id == P_SGATE ? GATE_STORE_DEF : param_desc_of(e, id)->def;
}

/* a retired F_ENUM value kept as an alias (the sample engines' SET / SRC aliases left with them in JIANT): none now.
 * -> the value v stands for */
static int32_t enum_orig(const param_desc_t *d, int32_t v)   /* (filters2: MS20's 5, LP24 hot, eng_analog.c) */
{
    return d->names == N_FTYPE && v == FT_LP24H ? FT_LP24 : v;
}
static uint32_t as_mix(uint32_t h, const void *p, uint32_t n)   /* FNV-1a, continued (project.c autosave_sig; song_play.c snd_sig) */
{
    const uint8_t *b = p;
    while (n--) {
        h ^= *b++;
        h *= 16777619u;
    }
    return h;
}
/* the track's settings, not the sound's: what a sound load (factory or user preset, an engine jump,
 * TOOLS INIT) leaves alone. The mix (LEVEL, PAN, MUTE: the TRACKS faders), the arpeggiator (ARP, ARP 2),
 * the scale and key map (SCL), the pattern parameters (LEN, DIV, SWING, GATE) and the SLICER insert,
 * which chops whatever the track plays in time with its sequencer */
static int param_kept(uint32_t i)
{
    return i == P_LEVEL || i == P_PAN || i == P_MUTE || (i >= P_AMODE && i <= P_SGATE) ||
           (i >= P_SLCR && i <= P_SLDEPTH) || i == P_SOFS || i == P_POFS ||
           (i == P_HVEL || i == P_HTIM || i == P_HRQ) ||   /* (gainall: HUMAN GATE's slot the sound's GAIN) */   /* (0.6.87) HUMAN: the sequencer's, a sound
                                                         * keeps it (FELUCCA_FM4: DIGITAL's OP SUS / LEVEL there) */
           (i == P_CHRD || i == P_CVOI || i == P_CSTR || i == P_CLEN || i == P_TCHAN);   /* (0.7.0)
                                                         * SCL > CHORD, C.LEN, CHANCE: the sequencer's too (a community
                                                         * report: browsing presets switched CHORD off); (V10.6i) MUTATE's
                                                         * old slots are ENV 2's now, (VEL) its P_MCFG the sound's VEL: a
                                                         * sound's, set by its preset */
}

/* a stored value as the parameter takes it (projects, user presets, motion): inside d's range. FM6's SLOT is never
 * stored as a bank slot (JIANT 0.6.11, from Felucca 1.4.1): 9..40 (B1..B32) is 8, OWN, and the patch comes with what is
 * loaded */
static int32_t param_fit(const param_desc_t *d, int32_t v)
{
    if (d == &TP[P_GAIN] && v > d->max)                 /* (gainall) an older store's 127 there (HUMAN GATE): 0 dB */
        v = 0;
    v = clamp(v, d->min - (d == &TP[P_FKEY]), d->max);   /* (a synth's KEY TRK NOTE: -1, its lane's slot; a kit's
                                                         * level reads 0 .. 127, eng_drum.c) */
    return v;
}

/* v is a value a knob passes over: an alias, or one of FM6's bank slots without a voice */
static int enum_skip(const param_desc_t *d, int32_t v)
{
    return (d->names == N_DTYPE && ((0xF660u >> v) & 1u)) || enum_orig(d, v) != v;
}
/* a knob moved an F_ENUM from `from` to v: past any value it skips in that direction; with none left to the end, the
 * last one it does not skip on the way from `from` (else `from`) */
static int32_t enum_step(const param_desc_t *d, int32_t from, int32_t v)
{
    int32_t dir = v > from ? 1 : -1, w = v;
    while (w != from && enum_skip(d, w))
        w = w + dir > d->max || w + dir < d->min ? from : w + dir;
    while (w == from && v != from && enum_skip(d, v))
        v -= dir;
    return w == from ? v : w;
}

/* #48: the note divisions in the order of their length, longest first (triplets between their neighbours), on the
 * knobs and the gauges; the stored values (N_DIV, N_SLDIV indices: projects, presets, the editor protocol) stay.
 * -> the shown order of d's values (index: position, entry: value), 0 = the values' own order */
static const uint8_t DIV_ORDER[10] = {9, 8, 7, 6, 0, 1, 4, 2, 5, 3};   /* 4BAR 2BAR 1/1 1/2 1/4 1/8 8T 1/16 16T 1/32 */
static const uint8_t SLDIV_ORDER[6] = {0, 3, 1, 4, 2, 5};              /* 1/8 8T 1/16 16T 1/32 32T */
static const uint8_t DTIME_ORDER[N_DTIME_N] = {9, 8, 7, 6, DT_DOT + 2u, 0, DT_DOT, 1, DT_DOT + 1u, 4, 2, 5, 3, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27, 28, 29, 30, 31, 32, 33, 34, 35, 36, 37, 38, 39, 40, 41, 42, 43, 44, 45, 46, 47, 48, 49, 50, 51, 52, 53, 54, 55, 56, 57,
                                                 58, 59, 60, 61, 62
#if DLY_LEN >= 65536u
                                                 , 63, 64, 65, 66, 67, 68, 69
#else
                                                 , 63
#endif
                                                 };   /* the divisions as DIV_ORDER,
                                                         * then the free times, short to long */
/* (v1.3b5) the top of d's range a dice or a generator may pick: WAVE A's user tables never (a sound made on any FM-1) */
static int32_t desc_rmax(const param_desc_t *d) { return d->names == N_WAVEF && d->max >= (int32_t)WT_U0 ? (int32_t)WT_U0 - 1 : d->max; }
static const uint8_t *enum_order(const param_desc_t *d)
{
    return d->names == N_DIV ? DIV_ORDER : d->names == N_SLDIV ? SLDIV_ORDER : d->names == N_DTIME ? DTIME_ORDER :
           0;
}
static int32_t enum_rank(const param_desc_t *d, int32_t v)   /* v's place in the shown order (+ min): the gauges */
{
    const uint8_t *o = enum_order(d);
    int32_t r;
    if (d->fmt == F_PCTINV || FN_NAMED(d)) return d->max + d->min - v;   /* (the gauge full at 0) */
    if (d == &FKEYA_DESC) return (int32_t)fkey_rank(v);   /* (filters2) */
    for (r = 0; o && r < d->max - d->min; r++)
        if (o[r] == v - d->min)
            break;
    return o ? r + d->min : v;
}
/* a knob turned `steps` (signed) from v: clamped, over the shown order, past aliases (enum_step) */
/* (p1, main 0.9.16) a value with names (F_INT, its range split evenly over them: engine desc hooks): its name's index,
 * *k the names */
static uint32_t name_of(const param_desc_t *d, int32_t v, uint32_t *k)
{
    uint32_t n = 0;
    while (d->names[n])
        n++;
    *k = n;
    return (uint32_t)(clamp(v, d->min, d->max) - d->min) * n / (uint32_t)(d->max - d->min + 1);
}
/* (V10.27) the LFO's RATE turned: Hz down to its slowest, then 16BAR 8BAR (stored -14 -13: appended), 4BAR .. 1/32 */
static int32_t lrate_rank(int32_t v) { return v >= 0 ? v + 14 : v >= -12 ? v + 12 : v == -13 ? 12 : 13; }
static int32_t lrate_at(int32_t r) { return r >= 14 ? r - 14 : r <= 11 ? r - 12 : r == 12 ? -13 : -14; }
static int32_t param_turn(const param_desc_t *d, int32_t v, int32_t steps)
{
    if (d == &TP[P_LRATE])
        return lrate_at(clamp(lrate_rank(v) + steps, 0, 141));
    const uint8_t *o = enum_order(d);
    uint32_t k, i, w = (uint32_t)(d->max - d->min + 1);
    if (d->fmt == F_PCTINV || FN_NAMED(d)) steps = -steps;   /* (right: more chance, less skipped; filters2: MODE) */
    if (d == &FKEYA_DESC)                           /* (filters2) ANALOG's KEY: 127 (21 %) at 27 */
        return (clamp((int32_t)fkey_rank(v) + steps, 0, 127) + 100) & 127;
    if (o)
        return o[clamp(enum_rank(d, v) - d->min + steps, 0, d->max - d->min)] + d->min;
    if (d->fmt == F_INT && d->names && (i = name_of(d, v, &k), k < w)) {   /* (p1, main 0.9.16) a name a detent (VOICE's
                                                         * THEME was 16 detents a name), onto its middle */
        i = (uint32_t)clamp((int32_t)i + steps, 0, (int32_t)k - 1);
        return d->min + (int32_t)((2u * i + 1u) * w / (2u * k));
    }
    return enum_step(d, v, clamp(v + steps, d->min, d->max));
}

static uint8_t fmt_named;        /* the last param_format was a name (F_ENUM, even "4"): ui_draw.c's digits do not roll it */

/* value string (<= 5 chars) and unit for a parameter value */
/* (V10.38, the user: a random INT out of tune spoils the song) an interval chosen at random (GEN, the sound dice):
 * unison, fourth, fifth or octave, up or down, within the parameter's range; semi_snap: the nearest of them */
static const int8_t SEMI_OK[9] = {0, 7, 12, -12, 5, -5, -7, 0, 7};
static int32_t semi_pick(uint32_t r, int32_t lo, int32_t hi)
{
    int32_t v = SEMI_OK[r % 9u];
    return v < lo || v > hi ? 0 : v;
}
C2_IN static int32_t semi_snap(int32_t v)   /* (v1.9.3: the second segment's, as GEN's gen_sound) */
{
    static const int8_t C[11] = {0, 5, -5, 7, -7, 12, -12, 19, -19, 24, -24};   /* (19: GLASS KEYS' octave and fifth) */
    uint32_t i;
    int32_t best = 0;
    for (i = 1; i < 11u; i++)
        if ((C[i] - v) * (C[i] - v) < (best - v) * (best - v))
            best = C[i];
    return best;
}
/* (JIANT FM V10.8.89's, the owner: "a GLOBAL ENVELOPE page ... each ADSR stage at OFF leaves the tracks as they are and
 * each one scales proportionally, the decay on every track for example") GLO > GLOBAL ENVELOPE: KNOB 1..4 ATK DEC SUS REL,
 * -19 .. 19 each, 0 (the middle) OFF. Each step one of the times' own steps (ENV's knobs: 1 ms .. 10 s, x10000 over 127, so
 * +k is every time x 10000^(k/127)): +19 x3.97, -19 x0.25, the same factor on every track whatever its own value; SUS its
 * level times that factor (up to the top). Every track's ENV (the amplitude envelope of WAVE MATH FUNC DRUM-F HIVE EXT,
 * ENV DEST through it, a kit's ENV) and a DRUM-W kit's hits' DECAY (P_E3, DECAY's steps x1.5: the kit's 9 octaves over
 * 127); ENV 2 and the filters' and the pads' own envelopes as they are. Applied a block at a time in the matrix's place
 * (mod.c genv_mod, mod_begin; life.c life_master's mask), put back after the part: no knob moves. Every knob OFF: nothing
 * runs, the sound bit for bit. Kept with the project ('G' 'E', project.c; absent: OFF). In the pool (the RAM is full) */
#define ID_GE0 0xA8u                                    /* (past DRUM-F SOUND's, under FUNC MOTION's) */
#define GE_MAX 19
static const param_desc_t GENV_DESC[4] __attribute__((section(".rodata.tape"))) = {
    PD("ATK", F_INT, -GE_MAX, GE_MAX, 0), PD("DEC", F_INT, -GE_MAX, GE_MAX, 0), PD("SUS", F_INT, -GE_MAX, GE_MAX, 0),
    PD("REL", F_INT, -GE_MAX, GE_MAX, 0)};
static union { int16_t v[4]; uint32_t w[2]; } genv_s __attribute__((section(".pool"), aligned(4)));
#define genv_v genv_s.v
#define GENV_ON (genv_s.w[0] | genv_s.w[1])            /* (a knob of GLOBAL ENVELOPE off its middle) */
static const uint8_t GENV_F[GE_MAX + 1] __attribute__((section(".rodata.tape"))) =   /* 10000^(k/127), Q6 */
    {64, 69, 74, 80, 86, 92, 99, 106, 114, 123, 132, 142, 153, 164, 177, 190, 204, 220, 236, 254};
static void param_format(const param_desc_t *d, int32_t v, char *val, const char **unit)
{
    *unit = "";
    fmt_named = d->fmt == F_ENUM;
    if (d->names == N_WAVEF && (uint32_t)v - WT_U0 < WT_NS) {   /* (v1.3b5) a user table: its name, "U3 ?" missing */
        wt_label((uint32_t)v - WT_U0, val, 6u);
        return;
    }
    if (d == &GP[G_CLOCK] && v == 1) {                  /* (V10.37) CLOCK USB+BT on a card: USB, +BT as its unit */
        str_cpy(val, "USB", 6);
        *unit = "+BT";
        fmt_named = 1;
        return;
    }
    if (d == &LOFI_LOOPQ && v <= 8) {                   /* (loopq) MATH's LOOP in SYNC: the song's division */
        str_cpy(val, str_nth(N_LOOPQ, v < 0 ? 0 : v), 6);
        fmt_named = 1;
        return;
    }
    if (d == &ENG_RADIO.edit[0]) {                      /* RADIO's DIAL: 87.5 .. 113.0, its MHz */
        fmt_fix(val, 875 + (v + 128), 1);
        return;
    }
    if (d == &MATH_SPEED) {                             /* (v1.1b12 speed) 1/256 .. 1/8 .. .71 .. 1 .. 1.41 .. 16, X */
        uint32_t s = spd_q16(v), c = (s * 25u + 8192u) >> 14;   /* (x100) */
        if (v < 0 && (!(v & 7) || c < 10u)) {          /* (the octaves down, under 0.1: 1/N) */
            val[0] = '1'; val[1] = '/'; fmt_int(val + 2, (int32_t)((131072u / s + 1u) >> 1));
        } else
            fmt_fix(val, (int32_t)(c % 100u ? c : c / 100u), c % 100u ? 2 : 0);
        *unit = "X";
        return;
    }
    if ((uint32_t)(d - GENV_DESC) < 4u) {              /* GLOBAL ENVELOPE: OFF, else its factor X0.25 .. X3.97 */
        int32_t f = GENV_F[v < 0 ? -v : v];
        fmt_named = 1;
        str_cpy(val, "OFF", 6);
        if (v) {
            val[0] = 'X';
            val[1] = '0';                               /* (X0.25: under 1 its 0) */
            fmt_fix(val + 1 + (v < 0), v > 0 ? (f * 100 + 32) >> 6 : (6400 + f / 2) / f, 2);
        }
        return;
    }
    if (d == &TP[P_LPHASE] && v < 0) {                  /* (0.6.51) the LFO's PHASE FREE */
        str_cpy(val, "FREE", 6);
        fmt_named = 1;
        return;
    }
    if (d->fmt == F_REG64) {                            /* (V10.6d) ANIMAL's SIZE: semitones from the key */
        static const param_desc_t SEMI = {0, F_SEMI, 0, 0, 0, 0};
        d = &SEMI;
        v = 64 - v;
    }
    if (d == &FKEYA_DESC)                               /* (filters2) ANALOG's KEY: its place */
        v = (int32_t)fkey_rank(v);
    if (d == &FN_DESC[0] && v < 0) {                    /* KEY TRK NOTE (voice.c kt_note) */
        str_cpy(val, "NOTE", 6);
        fmt_named = 1;
        return;
    }
    switch (d->fmt) {
    case F_PCT:                                     /* a 0..100 range (SWG) is its value, others a share of 127 */
        fmt_int(val, d->max == 100 || d->max == 120 ? v : (v * 100 + 63) / 127);   /* (0.6.86: DLY FEEDBK 0..120 %, 100 the
                                                                              * loop's gain 1) */
        *unit = "%";
        break;
    case F_PCTINV:
        fmt_int(val, ((d->max - v) * 100 + 63) / 127);
        *unit = "%";
        break;
    case F_BIPCT:
        fmt_int(val, v * 100 / 64);
        if (v > 0) {
            char t[8];
            fmt_int(t, v * 100 / 64);
            val[0] = '+';
            str_cpy(val + 1, t, 6);
        }
        *unit = "%";
        break;
    case F_TIME: {
        uint32_t ms10 = TIME_MS_X10_AT(v);
        if (ms10 < 100u) {
            fmt_fix(val, (int32_t)ms10, 1);
            *unit = "ms";
        } else if (ms10 < 10000u) {
            fmt_int(val, (int32_t)((ms10 + 5u) / 10u));
            *unit = "ms";
        } else {
            fmt_fix(val, (int32_t)(ms10 / 100u), 2);
            if (ms10 >= 100000u)
                fmt_fix(val, (int32_t)(ms10 / 1000u), 1);
            *unit = "s";
        }
        break;
    }
    case F_LFOHZ: {
        uint32_t h = LFO_HZ_X100[v & 127];
        if (v < 0) {                                    /* (0.6.51) the LFO in time */
            str_cpy(val, PN_AT(N_LSYNC, (uint32_t)(-v - 1) % 14u), 6);
            break;
        }
        if (h < 1000u)
            fmt_fix(val, (int32_t)h, 2);
        else
            fmt_fix(val, (int32_t)(h / 10u), 1);
        *unit = "Hz";
        break;
    }
    case F_CUTOFF: {
        uint32_t h = CUTOFF_HZ[v & 127];
        if (h < 1000u) {
            fmt_int(val, (int32_t)h);
            *unit = "Hz";
        } else {
            fmt_fix(val, (int32_t)(h / 100u), 1);
            *unit = "kHz";
        }
        break;
    }
    case F_DB:
        if (v <= 0) {
            str_cpy(val, "OFF", 6);
        } else {
            fmt_fix(val, LEVEL_DB_X10_AT(v), 1);
            *unit = "dB";
        }
        break;
    case F_SEMI:
    case F_INT_DB:                                      /* (gainall) GAIN: "+6" dB */
        fmt_int(val, v);
        if (v > 0) {
            char t[8];
            fmt_int(t, v);
            val[0] = '+';
            str_cpy(val + 1, t, 6);
        }
        *unit = d->fmt == F_SEMI ? "st" : "dB";
        break;
    case F_ENUM:
        str_cpy(val, desc_nm(d, v < d->min ? d->min : v > d->max ? d->max : v), 6);
        break;
    case F_BPM:
        fmt_int(val, v);
        *unit = "BPM";
        break;
    case F_NOTE:
        str_cpy(val, N_NOTE[v % 12], 6);
        break;
    case F_ONOFF:
        str_cpy(val, PN_AT(N_ONOFF, v ? 1 : 0), 6);
        break;
    case F_STEPS:                                     /* (0: OFF, C.LEN's) */
        if (!v) { str_cpy(val, "OFF", 6); break; }
        fmt_int(val, v);
        if (d->max != 65) *unit = "STEP";             /* (v1.2: FUSE's A B, 1 .. 65, a number alone) */
        break;
    default:
        if (d->names) {                               /* F_INT with a 0-terminated name list: the range */
            uint32_t k;                               /* split evenly over the names (engine desc hooks) */
            str_cpy(val, d->names[name_of(d, v, &k)], 6);
        } else {
            fmt_int(val, v);
        }
        if (desc_unit(d))                             /* (F_INT_CT ..: its unit) */
            *unit = desc_unit(d);
        break;
    }
}

/* ------------------------------------------------------------ pages --- */
enum { FAM_HOME, FAM_ENV, FAM_LFO, FAM_FX, FAM_SCL, FAM_EDIT, FAM_GLO, FAM_SAVE, FAM_ARP, FAM_SEQ, FAM_TRK,
       FAM_COUNT };
enum { SC_TRACK, SC_GLOBAL, SC_ENGINE, SC_STEP, SC_TRK };   /* SC_TRK: the TRACKS page (ui_input.c tracks_edit) */
enum { GR_NONE, GR_ADSR, GR_LFO, GR_STEPS, GR_ARP, GR_SCALE, GR_FX, GR_ROLL, GR_BROWSE, GR_SLOTS, GR_USER, GR_TRK,
       GR_SLCR, GR_MOD, GR_PATS_, GR_SONG, GR_TOOLS, GR_CHANCE_, GR_MOTION_, GR_EVENTS, GR_DXSND, GR_MSEQ, GR_SLPIT,
       GR_FMOP_, GR_FMOP2_, GR_FMENV_,
       GR_COMP, GR_EUCLID, GR_MORPH_, GR_DXIMG, GR_FUGUE, GR_SHAPE, GR_PUNCH, GR_BUSES, GR_FOCUS, GR_STAGE,
       GR_LYRIC_, GR_GCOMP_, GR_LIVE_, GR_SCENE_, GR_SONGSAVE, GR_SPLIT, GR_SPLIT2, GR_LYRSTEP_, GR_TRACKGEN, GR_SWARM_, GR_CLAY, GR_HARM };   /* append only */   /* (0.8.5:
                                                         * LENTE's EDIT > FOCUS, ENV > STAGE) */   /* (0.6.99) FX > PUNCH: the punch-in lane */   /* (JIANT 0.6.39) SEQ > COMP: the step components (ui_input.c comp_*, ui_graph.c graph_comp) */   /* (JIANT 0.6.10, from Felucca 1.5: FM6's operator pages, ui_fm6op.c) */

/* (V10.7.33) PHRASES and CHANCE out (core.h FELUCCA_PHRASES): a value no page's byte holds, every test of them false */
#define GR_PATS (FELUCCA_PHRASES ? GR_PATS_ : 0x100u)
#define GR_CHANCE (FELUCCA_PHRASES ? GR_CHANCE_ : 0x101u)
/* (BYTE, flash) the retired engines' pages, never shown: FM6's OPERATOR, OP ENV, OPERATOR 2, VOICE's WORDS and LYRICS,
 * GLO > COMP (removed; SWARM's two too from BYTE 0.16 to v1.3b3). Their rows stay in PAGES (the indices), as MORPH's
 * (GR_MORPH: page_visible hides it); their graphs values no page's byte holds, so every test of them folds away with the code it guarded */
#define GR_FMOP 0x102u
#define GR_FMOP2 0x103u
#define GR_FMENV 0x104u
#define GR_LYRIC 0x105u
#define GR_GCOMP 0x106u
#define GR_LYRSTEP 0x107u
#define GR_SWARM GR_SWARM_                       /* (v1.3b7: SWARM's two back, the owner) */
/* (BYTE, as FM's deadcode) the rows without a title (page_visible): their graphs too, values no page's byte holds:
 * AUTOMATION's, MORPH's (WORDS LYRICS SWARM OPERATOR ..), LIVE's KEYS and RAILS */
#define GR_MOTION 0x109u
#define GR_MORPH 0x10Au
#define GR_LIVE 0x10Bu
typedef struct {
    const char *title;
    uint8_t fam, scope, graph;
    uint8_t id[4];               /* param ids; 0xFF = empty slot */
} page_t;

/* (0.6.18) GLO > SYSTEM's TRKS: how many tracks play, the setting of MENU > AUDIO > TRACKS (ui.c ui_rec_prefs bit 7,
 * kept with the settings, not in the song). An id past the globals (no song.g of its own): trks_ui mirrors the setting
 * (ui.c rp_apply), a turn writes it back (ui_input.c knob_turn) */
#define G_TRKS 0xFEu
/* (bigtext) N_TRKS: packed, PNB */
static const param_desc_t TRKS_DESC = {"TRACKS", F_ENUM, 0, N_TRKS_N - 1, 0, N_TRKS};
static int16_t trks_ui;
/* (0.6.30) .. and LOAD, next to it (ui.c ui_load, voice.c sys_load): the heavy parts lightened or gone while they
 * sound, ECO the lightest. load_ui mirrors it as trks_ui does */
#define G_LOADP 0xFDu
/* (0.7.6) a track page's slot holding the global ALL TR (G_STRN): SCL's KNOB 4, where TRANS was (page_desc) */
#define ID_ALLTR 0xFCu
static const char *const N_LOAD[] = {"ECO", "LITE", "FULL"};
static const param_desc_t LOAD_DESC = PE("LOAD", N_LOAD, 2);
static int16_t load_ui;
/* (v1.9.3, JIANT FM V10.9.18, the owner: "rutear las salidas MIDI: el canal 1 al 10 para mi JD-Xi") GLO > MIDI OUT: each
 * track's MIDI OUT channel, 0 its own (T1 1 .. T6 6, as ever), else 1..16; the device's setting (ui.c MO_ROW, saved).
 * What goes out by USB and Bluetooth moves to it as it is sent (usb.c mo_route: ep1_tx, bt_seg.c), never in the sound's
 * code. moc_ui: the page's views, the track (1..6) and its channel (ui.c rp_apply); ids in RAILS' row (page_desc: before
 * the SC_GLOBAL branch, which would read song.g[0xE8]) */
#define ID_MO0 0xE8u
uint8_t mo_ch[NTRK];
static int16_t moc_ui[2] = {1, 1};
/* (v1.9.6, JIANT FM V10.9.23 / V10.9.24) EDIT > LEVEL's OCTAVE view (ID_MO0 + 2); ARRANGE's grid: its cursor (the bar, the
 * lane), the window's first bar, REC (ui.c); in the pool, the RAM's layout as it was (the sound's code where it was) */
static struct { int16_t oct; uint16_t bar, w0; uint8_t k, rec; } arv __attribute__((section(".pool"), aligned(4), used));
#define ar_bar arv.bar
#define ar_w0 arv.w0
#define ar_k arv.k
#define ar_rec arv.rec
static const param_desc_t MOC_DESC[3] = {PD("TRACK", F_INT, 1, NTRK, 1), PD("MIDI CH", F_INT, 1, 16, 1),
                                         PD("OCTAVE", F_INT, -2, 2, 0)};   /* (tools/build.py
                                                         * NEW_TABLES: out of .rodata, the sound's tables where they were) */
/* (0.9.18) the LFO's MODE TRIG / FREE (LFO KNOB 3) and its PHASE (LFO 2 KNOB 1): views of P_LPHASE, whose -1 has been FREE
 * since 0.6.51 (stored as ever: every project and preset opens as it was). page_desc reads them into lmode_ui / lphase_ui,
 * a turn writes P_LPHASE back (ui_input.c lfo_view_put). FREE keeps no phase: the one TRIG had stays in lfo_ph_mem
 * (RAM, a track each) for TRIG again, and PHASE turned in FREE moves only that (shown dimmed) */
#define ID_LMODE 0xFBu
#define ID_LPHS 0xFAu
/* (bigtext) N_LMODE: packed, PNB */
static const param_desc_t LFO_MODE_DESC = {"MODE", F_ENUM, 0, N_LMODE_N - 1, 0, N_LMODE};
static const param_desc_t LFO_PHASE_DESC = PD("PHASE", F_INT, 0, 127, 0);
static int16_t lmode_ui, lphase_ui;
/* (0.9.9-snd8) the master's TAPE (FX > TAPE): its DRIVE and WOW, 0..100 (fx.c tape_block). Not song globals: song_t's size
 * is the sound's (its fields' offsets in the recorded code); a project keeps them (project.c 'T' 'P') */
#define ID_TAPE 0xF8u
#define ID_TWOW 0xF9u
static const param_desc_t TAPE_DESC __attribute__((section(".rodata.tape"))) = PD("TAPE", F_PCT, 0, 100, 0);
static const param_desc_t TWOW_DESC __attribute__((section(".rodata.tape"))) = PD("WOW", F_PCT, 0, 100, 0);   /* (their own
                                                         * section: out of the merged constants, whose places are recorded) */
static int16_t tape_v[2] __attribute__((section(".bss.tape")));
/* (p9, the owner: "a light 4-band EQ on the master, to refine the song") FX > EQ: LOW (under ~200 Hz), LO MID (200 Hz ..
 * 1 kHz), HI MID (1 .. 4 kHz), HIGH (over 4 kHz), -12 .. +12 dB each (fx.c eq_block; all 0: not run). Kept with the
 * project ('E' 'Q', project.c proj_eq) */
#define ID_EQ0 0xE0u
static const param_desc_t EQ_DESC[4] __attribute__((section(".rodata.tape"))) = {
    PD("LOW", F_INT, -12, 12, 0), PD("LO MID", F_INT, -12, 12, 0), PD("HI MID", F_INT, -12, 12, 0), PD("HIGH", F_INT, -12, 12, 0)};
static int16_t eq_v[4] __attribute__((section(".bss.tape")));   /* (out of the merged statics, as fx.c's djf) */
/* (V10.7.30, the owner: "everything gets muddy when I add tracks, a ball of mids") FX > BALANCE: the master's BALANCE
 * AMOUNT, 0 (off) .. 100, BAL_DEF on (fx.c bal_ctl); and the DIST page's NOISE, a track each, 0 .. 100 (fx.c dist_noise).
 * Not song or track parameters (no slot left: a new one moves every id from P_E0 on, the app's and the stores'): kept
 * with the project ('X' 'M', project.c proj_xm; a project without it: BALANCE at BAL_DEF, NOISE 0) */
#define ID_BAL 0xECu
#define ID_DNZ 0xEDu
#define ID_CRU 0xEEu                                    /* (V10.7.33) EDIT > VOICES 3's CRUSH, the track's (fx.c track_crush):
                                                         * 'X' 'C' (project.c proj_xm), as NOISE */
#ifndef BAL_DEF
#define BAL_DEF 50
#endif
static const param_desc_t XM_DESC[3] __attribute__((section(".rodata.tape"))) = {
    PD("AMOUNT", F_PCT, 0, 100, BAL_DEF), PD("NOISE", F_PCT, 0, 100, 0), PD("CRUSH", F_PCT, 0, 127, 0)};
static int16_t bal_v __attribute__((section(".bss.tape")));   /* (BAL_DEF set at power-on: main.c, system_init) */
static int16_t dnz_v[NTRK] __attribute__((section(".bss.tape")));
/* (FM V10.8.36, the owner) FX > CHORUS's KNOB 4, MIX, 0..100, the song's (fx.c fx_buses, mix_part): at 0 the chorus as it
 * was (bit for bit); towards 100 a part's dry goes down by its CHORUS send and the ensemble closes to its first voice
 * alone, in the middle: MIX 100 and the send whole, a vibrato. Kept with the project ('C' 'M', project.c; absent: 0) */
#define ID_CMIX (ID_EQ0 + 4u)
#define ID_FP0 0xE5u                                    /* (funcplay) FUNC's LAYERS: BLEND, KEYS (eng_lofi.c func_view) */
#define ID_DS0 0xA0u                                    /* (v1.3b1) DRUM-F's SOUND: the sound a key picked, its four
                                                         * (eng_lofi.c drumf_sound) */
#define ID_FM0 0xB0u                                    /* (funcmotion) FUNC's MOTION: STEREO MOVE TIMBRE COLOR (retired);
                                                         * (func-rate) + 4 .. 8: RATE, B LEVEL TONE OCT RATE (retired);
                                                         * + 9: MATH's SPEED (fp_kp[FK_SPEED]) */
static const param_desc_t CMIX_DESC __attribute__((section(".rodata.tape"))) = PD("MIX", F_PCT, 0, 100, 0);
static int16_t cho_mix __attribute__((section(".bss.tape")));
static int16_t cru_v[NTRK] __attribute__((section(".pool"), aligned(4)));   /* (V10.7.33) CRUSH (0..127: DIST's DRIVE, shown 0..100 %) */
/* (BYTE ott) FX > OTT, a track each (fx.c ott_block): DEPTH (0: off, the track's chain as before, bit for bit), TIME (the
 * envelopes' release; the attack ~1/20 of it), UP/DN (- less upward, + less downward), X-OVER (the two bands' split).
 * Not track parameters (no slot left, as CRUSH): kept with the project ('O' 'T', project.c proj_ott; without it: these
 * defaults, OTT off) and a user preset's sound (upreset.c UP_OT_AT) */
#define ID_OT0 0xD0u
enum { OT_DEPTH, OT_TIME, OT_UPDN, OT_XO, OT_N };
static const param_desc_t OTT_DESC[OT_N] __attribute__((section(".rodata.tape"))) = {
    PD("DEPTH", F_PCT, 0, 100, 0), PD("TIME", F_TIME, 30, 100, 56), PD("UP/DN", F_BIPCT, -64, 63, 0),
    PD("X-OVER", F_CUTOFF, 15, 100, 37)};
static int16_t ott_v[NTRK][OT_N] __attribute__((section(".bss.tape")));   /* (out of the merged statics) */
static __attribute__((noinline)) void ott_put(uint32_t k, const int8_t *v)   /* track k's OTT from v (stored: each
                                                         * clamped), or (v 0) off at its defaults */
{
    uint32_t i;
    for (i = 0; i < OT_N; i++)
        ott_v[k][i] = (int16_t)(v ? clamp(v[i], OTT_DESC[i].min, OTT_DESC[i].max) : OTT_DESC[i].def);
}
static void ott_defaults(void) { uint32_t k; for (k = 0; k < NTRK; k++) ott_put(k, 0); }   /* every track's OTT off */
/* (v1.1b7, as JIANT FM V10.8.44 / V10.8.74) FX > GATE, REVERB's third page: KNOB 1 REV, the reverb's GATE, KNOB 2 DLY,
 * the delay's, 0..127 (0: off; else held GATE / 64 of a beat after its input falls, then shut: fx.c fx_gates). Not song
 * parameters (as OTT): kept with the project ('G' 'T', project.c; absent: 0), the editor's special ids 0x54, 0x55.
 * OCT+ held on REVERB / DELAY: KNOB 4 the same GATE (its card says GATE while held; ui_input.c) */
#define ID_GTR (ID_OT0 + OT_N)                          /* 0xD4, 0xD5 */
static const param_desc_t GATE_DESC[3] __attribute__((section(".rodata.tape"))) = {
    PD("REV", F_INT, 0, 127, 0), PD("DLY", F_INT, 0, 127, 0), PD("GATE", F_INT, 0, 127, 0)};
static int16_t fx_gt[2] __attribute__((aligned(4), section(".lowbuf")));   /* the reverb's, the delay's (the RAM is full) */
static uint8_t eu_hold;                                  /* (ui_euclid.c's: OCT+ held) */
/* (V10.7.34) LIFE (life.c); (v1.3b6, the owner) JIANT FM's: HOME > LIFE's four, FILTER TIMBRE STEREO FX (0..100; all 0:
 * every voice and track as before, bit for bit), then each track's LIFE (EDIT > VOICES 3 KNOB 2, ID_LIF; 0..100, how far
 * LIFE moves it). Not song or track parameters (as BALANCE: no slot left): kept with the project ('L' 'F', project.c, the
 * last; an older project's 'X' 'L' read into them, proj_xm; none: these defaults, LIFE off) */
#define ID_VMAX 0xE7u                                   /* (eumel: was 0xF4, MODES' KNOB 1 = ID_EU0 + 4: page_desc took it as VOICES) */
static int16_t voice_limit[NTRK] __attribute__((section(".pool"), aligned(4)));
static const param_desc_t VMAX_DESC = PD("VOICES", F_INT, 1, NVOICE, NVOICE);
static void voice_limits_default(void) { uint32_t k; for (k=0;k<NTRK;k++) voice_limit[k]=NVOICE; }
#define ID_LIF 0xEFu
enum { LIFE_FILTER, LIFE_TIMBRE, LIFE_STEREO, LIFE_FX, LIFE_N };
#define LIFE_TDEF 100
static const param_desc_t LIFE_DESC __attribute__((section(".rodata.tape"))) = PD("LIFE", F_PCT, 0, 100, LIFE_TDEF);   /* (the track's) */
static const char *const LIFE_NM[LIFE_N] = {"FILTER", "TIMBRE", "STEREO", "FX"};
static int16_t life_v[LIFE_N + NTRK] __attribute__((section(".pool"), aligned(4)));   /* (life_defaults at power-on: main.c) */
static uint8_t life_mix[3] __attribute__((section(".pool"), aligned(4)));   /* (life.c: TIMBRE's exchange balance, NUMBERS FRAGMENTS LINK) */
static const int8_t LIFE_DEFS[LIFE_N] = {0, 0, 0, 0};   /* (JIANT FM's: LIFE off; its 4 B kept where the old ones were) */
static int32_t life_def(uint32_t k) { return k < LIFE_N ? LIFE_DEFS[k] : LIFE_TDEF; }   /* (value k of life_v) */
static void life_defaults(void)
{
    uint32_t k;
    for (k = 0; k < LIFE_N + NTRK; k++)
        life_v[k] = (int16_t)life_def(k);
    life_mix[0] = 65; life_mix[1] = 60; life_mix[2] = 40;   /* (the old HOME > LIFE's NUM FRAG LINK defaults) */
}
static uint8_t lfo_ph_mem[NTRK];
static int lfo_mode_of(const track_t *t) { return t->p[P_LPHASE] < 0; }   /* 1 FREE */
/* (BYTE, as JIANT FM's deadcode) a page no chain shows keeps its row (the index, its ids for the section's masks), its
 * title empty: ui.c page_visible hides every page without one (AUTOMATION, SEQ's SONG, CLIPS, BALANCE, MORPH, ROTOR,
 * FM6's OPERATOR OP ENV OPERATOR 2 OP1..OP4 ENV OP LEVEL, PHRASES, CHANCE, LIVE's KEYS RAILS, VOICE's WORDS LYRICS) */
static const page_t PAGES[] = {
    {"ENV", FAM_ENV, SC_TRACK, GR_ADSR, {P_ATK, P_DEC, P_SUS, P_REL}},
    {"ENV DEST", FAM_ENV, SC_TRACK, GR_NONE, {P_ED_FLT, P_ED_PIT, P_ED_SHP, P_ELOOP}},   /* JIANT 0.4: LOOP */
    {"LFO", FAM_LFO, SC_TRACK, GR_LFO, {P_LRATE, P_LWAVE, ID_LMODE, P_LFADE}},   /* (0.9.18: MODE where PHASE was) */
    {"LFO DEST", FAM_LFO, SC_TRACK, GR_NONE, {P_LD_PIT, P_LD_FLT, P_LD_SHP, P_LD_AMP}},
    {"MATRIX", FAM_LFO, SC_TRACK, GR_MOD, {0xFF, P_M1SRC, P_M1DST, P_M1AMT}},   /* KNOB 1: the slot (mod_ui_slot) */
    {"STEP MOD", FAM_LFO, SC_TRACK, GR_MSEQ, {0xFF, P_MS0, P_MSLEN, P_MSSLW}},   /* JIANT: KNOB 1 the step (ms_ui_step) */
    {"STEP MOD 2", FAM_LFO, SC_TRACK, GR_NONE, {P_MSDIV, 0xFF, 0xFF, 0xFF}},
    {"FX", FAM_FX, SC_TRACK, GR_FX, {P_DIST, P_CHOR, P_DLY, P_REV}},   /* (V10.7.24, the owner) SENDS: DIST first, then the sends; DIST its
                                                         * page: TYPE and TONE) */
    {"MASTER", FAM_FX, SC_GLOBAL, GR_NONE, {G_CLIP, G_PUNCH, G_DUCK, G_DREL}},   /* JIANT: clipper, drum bus, ducking;
                                                         * (0.7.6) FX's second page, at hand (was after SL PITCH) */
    {"TAPE", FAM_FX, SC_GLOBAL, GR_NONE, {ID_TAPE, ID_TWOW, 0xFF, 0xFF}},
    {"EQ", FAM_FX, SC_GLOBAL, GR_NONE, {ID_EQ0, ID_EQ0 + 1u, ID_EQ0 + 2u, ID_EQ0 + 3u}},   /* (p9) the master's EQ, last */   /* (0.9.9-snd8) the master's tape, after MASTER */
    {"" /* BALANCE */, FAM_FX, SC_GLOBAL, GR_NONE, {ID_BAL, 0xFF, 0xFF, 0xFF}},   /* (V10.7.30) the master's BALANCE, after its EQ */
    {"DIST", FAM_FX, SC_TRACK, GR_NONE, {P_DTYPE, P_DTONE, FELUCCA_XFX ? ID_DNZ : 0xFF, P_DIST}},   /* JIANT: the drive's type and tone; V10.7.30 NOISE */
    {"VOICES 3", FAM_EDIT, SC_TRACK, GR_NONE, {ID_CRU, ID_LIF, P_GLMODE, 0xFF}},   /* (V10.7.33) CRUSH, the track's bit reducer (was DIST's
                                                         * TYPE; PLAY and PLAY 2 have no knob free) */
    {"AUTO PAN", FAM_FX, SC_TRACK, GR_NONE, {P_APDEP, P_APRATE, P_APSYNC, P_APWAVE}},   /* (JIANT 0.6.9) the track's pan swung */
    {"BUSES", FAM_FX, SC_GLOBAL, GR_BUSES, {G_DMIX, G_RSIZE, G_CDEPTH, G_SLDEP}},   /* (0.8.5) FX's lens: the buses' main values */
    {"DELAY", FAM_FX, SC_GLOBAL, GR_NONE, {G_DTIME, G_DFDBK, G_DCOLOR, G_DMIX}},
    {"DELAY 2", FAM_FX, SC_GLOBAL, GR_NONE, {G_WIDTH, G_DPIT, G_DSPRY, G_DMOD}},
    {"DELAY 3", FAM_FX, SC_GLOBAL, GR_NONE, {G_DTYPE, G_DPING, G_DDRV, G_DRTIM}},   /* (0.6.90) ANALOG / DIGITAL, PING-PONG */   /* JIANT: width, the grains (0.4: the low cut
                                                                                 * in DLY's TONE; G_DHPF stored, unused) */
    {"REVERB", FAM_FX, SC_GLOBAL, GR_NONE, {G_RTYPE, G_RSIZE, G_RDAMP, G_RPRE}},   /* TYPE: ROOM / SPRING */
    {"REVERB 2", FAM_FX, SC_GLOBAL, GR_NONE, {G_RMOD, G_RRATE, G_RFILT, G_RWIDE}},   /* JIANT: modulation, tone, width */
    {"GATE", FAM_FX, SC_GLOBAL, GR_NONE, {ID_GTR, ID_GTR + 1u, 0xFF, 0xFF}},   /* (v1.1b7, FM V10.8.74) the reverb's and the
                                                         * delay's GATE, REVERB's third page */
    {"CHORUS", FAM_FX, SC_GLOBAL, GR_NONE, {G_CRATE, G_CDEPTH, G_CSTER, ID_CMIX}},   /* (0.6.9: STEREO; FM V10.8.36: MIX) */
    /* (0.6.81) the SLICER after the buses, before MASTER: DELAY, REVERB and CHORUS nearer at hand */
    {"SLICER", FAM_FX, SC_GLOBAL, GR_SLCR, {G_SLMODE, G_SLPAT, G_SLRATE, G_SLDEP}},   /* (0.6.3) one, on a bus */
    {"SLICER IN", FAM_FX, SC_GLOBAL, GR_SLCR, {G_SLT1, G_SLT1 + 1, G_SLT1 + 2, G_SLT1 + 3}},   /* what goes in */
    {"SLICER IN2", FAM_FX, SC_GLOBAL, GR_SLCR, {G_SLT1 + 4, G_SLT6, G_SLFX, 0xFF}},
    {"SL PITCH", FAM_FX, SC_GLOBAL, GR_SLPIT, {0xFF, G_SLP0, G_SLPLEN, G_SLPQ}},   /* KNOB 1 the step (sl_ui_step) */
    {"SCL", FAM_SCL, SC_TRACK, GR_SCALE, {P_ROOT, P_SCALE, P_QUANT, ID_ALLTR}},   /* (JIANT: ROOT, SCALE every melodic track's;
                                                         * 0.7.6: ALL TR, the global, where TRANS was: SCL 2 gone) */
    {"CHORD", FAM_SCL, SC_TRACK, GR_NONE, {P_CHRD, P_CVOI, P_CSTR, 0xFF}},   /* (0.6.81) a key plays a chord (seq.c) */
    {"HARMONY", FAM_SCL, SC_GLOBAL, GR_HARM, {G_HPROG, G_HLEN, G_HEXT, G_HSKIP}},   /* (BYTE, FM V10.7.66) a progression
                                                         * every melodic source follows (seq.c hm_shift; ui_lzpage.c graph_harm) */
    {"EDIT 1", FAM_EDIT, SC_ENGINE, GR_NONE, {P_E0, P_E1, P_E2, P_E3}},
    {"EDIT 2", FAM_EDIT, SC_ENGINE, GR_NONE, {P_E4, P_E5, P_E6, P_E7}},
    /* (BYTE, the owner: FORM out as an engine) SEQ > DRONE CLAY: ON, the drone's OCT, its PITCH, its RATE; CLAY MOD and
     * CLAY RHYTHM: KNOB 1 the MOD (1 .. 4, scrolled as the sequences are; v1.2: the one the keys strike), the others its
     * DEST SHAPE AMOUNT, its RATE EUCLID DECAY (MOD 1's ids: clay.c clay_page_desc); CLAY TIME: RUN SEED KEYS */
    {"DRONE CLAY", FAM_SEQ, SC_TRACK, GR_CLAY, {ID_CL0 + CL_ON, ID_CL0 + CL_OCT, ID_CL0 + CL_PIT, ID_CL0 + CL_RATE}},
    {"CLAY MOD", FAM_SEQ, SC_TRACK, GR_CLAY, {ID_CL0 + CL_SEL, ID_CL0 + CL_M0, ID_CL0 + CL_M0 + 1u, ID_CL0 + CL_M0 + 3u}},
    {"CLAY RHYTHM", FAM_SEQ, SC_TRACK, GR_CLAY, {ID_CL0 + CL_SEL, ID_CL0 + CL_M0 + 5u, ID_CL0 + CL_M0 + 2u, ID_CL0 + CL_M0 + 4u}},
    {"CLAY TIME", FAM_SEQ, SC_TRACK, GR_CLAY, {ID_CL0 + CL_RUN, ID_CL0 + CL_SEED, ID_CL0 + CL_KEYS, 0xFF}},
    {"" /* WORDS */, FAM_EDIT, SC_TRACK, GR_MORPH_, {P_VLANG, P_VLYR, P_VCONS, 0xFF}},   /* (0.8.5) VOICE: LANG LYRIC, (V10.6y) CONS
                                                         * where POS was (POS: EDIT 1's KNOB 1, LANG on), OCT+ TYPE
                                                         * (the lyric on the NAME screen, ui_name.c) */
    {"MORE", FAM_EDIT, SC_TRACK, GR_NONE, {P_LRTRG, P_GLMODE, P_DETUNE, P_GAIN}},   /* (gainall) KNOB 4 GAIN, as every
                                                         * synth's MORE (VEL: PLAY's KNOB 4) */   /* (JIANT FM V10.7.60, normalized) MATH BYTE /
                                                         * FLOAT's MORE: RESTART first (was RETRIG) */
    {"TIME", FAM_EDIT, SC_TRACK, GR_NONE, {P_KEY, P_LRTRG, P_CAOS, ID_FM0 + 9u}},   /* (v1.1b12 speed: KNOB 4, the part's
                                                         * SPEED, fp_kp's as FUNC's: not a track parameter) */   /* (v1.1b11, as JIANT FM V10.8.77) MATH's SOUND
                                                         * after MOTION: TIME (LOCK KEY SYNC FIJO), RTRG (MORE's too), CAOS
                                                         * (JIANT BYTE: was the CAOS page, out of every chain) */
    {"USER", FAM_EDIT, SC_TRACK, GR_NONE, {P_E2, P_UGB, P_E3, P_UGM}},
    {"MORPH", FAM_EDIT, SC_TRACK, GR_NONE, {P_E2, P_UGB, P_UGM, 0xFF}},   /* (v1.2) MATH BYTE / FLOAT: ALGO, ALGO B, MORPH */   /* (v1.1b12) MATH WAVE USER's mixed seeds: SEED A
                                                         * SEED B MEZCLA MUTA (usergen.c; ui.c page_visible) */
    {"GAIN", FAM_EDIT, SC_TRACK, GR_NONE, {P_KEY, P_E7, 0xFF, 0xFF}},   /* (JIANT BYTE) DRUM-X: GAIN and DRIVE, the kit's power */
    {"" /* MORPH */, FAM_EDIT, SC_TRACK, GR_MORPH_, {P_MORPH, P_DRIFT, 0xFF, 0xFF}},   /* (0.6.45) ANALOG PHASE LOFI: the wave morphs;
                                                         * (0.7.8) DRIFT: the voices wander */
    {"" /* ROTOR */, FAM_EDIT, SC_TRACK, GR_NONE, {P_WRDEP, P_WDUST, 0xFF, 0xFF}},   /* (0.7.8) WHEEL: the rotor's depth, DUST */
    /* (JIANT 0.6.54) DRUM: the whole kit first (KIT = EDIT 1, KIT 2 = EDIT 2, KIT 3, X-MOD, FILTER), then a sound
     * (SOUND 1..4, KNOB 1 the sound on each), (0.6.58) then the volumes (LEVELS, LEVELS 2); (0.7.8) STEREO after X-MOD */
    {"KIT 3", FAM_EDIT, SC_TRACK, GR_DXIMG, {0xFF, 0xFF, 0xFF, 0xFF}},     /* TONE's BP and FEEDBK (the kit's) */
    {"KIT 4", FAM_EDIT, SC_TRACK, GR_DXIMG, {0xFF, 0xFF, 0xFF, 0xFF}}, /* KEY MAP (KNOB 2; V10.6o: ACOUST gone) */
    {"KIT LFO", FAM_EDIT, SC_TRACK, GR_DXSND, {0xFF, 0xFF, 0xFF, 0xFF}},     /* (JIANT 0.5.1) the kit's LFO on MORPH, RAND */
    {"STEREO", FAM_EDIT, SC_TRACK, GR_DXIMG, {P_DXIMG, 0xFF, 0xFF, 0xFF}}, /* (0.6.58) IMAGE: the kit's stereo placings; (0.7.8)
                                                         * with the kit's pages, before the sounds (the volumes last) */
    {"" /* OPERATOR */, FAM_EDIT, SC_TRACK, GR_MORPH_, {0xFF, 0xFF, 0xFF, 0xFF}},    /* FM6 only: KNOB 1 the operator, then its */
    {"" /* OP ENV */, FAM_EDIT, SC_TRACK, GR_MORPH_, {0xFF, 0xFF, 0xFF, 0xFF}},     /* bytes of the track's patch (ui_fm6op.c): */
    {"" /* OPERATOR 2 */, FAM_EDIT, SC_TRACK, GR_MORPH_, {0xFF, 0xFF, 0xFF, 0xFF}}, /* CRS FINE LEVEL / STG RATE LEVEL / MODE DTUN VEL */
    {"FILTER", FAM_EDIT, SC_TRACK, GR_NONE, {P_FTYPE, P_E4, P_E5, P_E6}},   /* (JIANT 0.5) ANALOG: TYPE CUT RES DRV */
    {"FILTER", FAM_EDIT, SC_TRACK, GR_NONE, {P_FTYPE, P_FCUT, P_FRES, P_SIMG}},   /* (BYTE 0.16: IMAGE; DIST on SENDS) */   /* .. a kit's, EXT's (on the part;
                                                         * DRV: the part's DIST, after it) */
    {"FILTER", FAM_EDIT, SC_TRACK, GR_NONE, {P_FTYPE, P_FCUT, P_FRES, P_SIMG}},   /* (BYTE 0.16, as JIANT FM V10.7.63: TYPE
                                                         * CUT RES IMAGE; the DRIVE off the panel, still heard) */   /* (filters2) every other engine's:
                                                         * DRIVE into the filter (DIST: FX > DIST) */
    {"FILTER 2", FAM_EDIT, SC_TRACK, GR_NONE, {P_FNZ, P_FNRT, P_FNMD, P_FDST}},   /* (filter2-mod) NOISE RATE MODE DEST, ui.c
                                                         * page_visible: VOICE's without DEST (its CONS's slot); KEY on
                                                         * FILTER 3. (filters2) KEY NOISE RATE MODE: not a
                                                         * kit's, nor EXT's (voice.c fn_tick) */
    {"FILTER 2", FAM_EDIT, SC_TRACK, GR_NONE, {P_FNZ, P_FNRT, P_FNMD, 0xFF}},   /* .. VOICE's */
    {"TONE", FAM_EDIT, SC_TRACK, GR_NONE, {P_FKEY, ID_CRU, ID_LIF, 0xFF}},   /* (V10.7.35, the owner: was FILTER 3 and VOICES 3,
                                                         * a knob or two each) KEY TRK, CRUSH, LIFE. (filter2-mod) KEY: the keyboard tracking (was
                                                         * FILTER 2's first: DRIVE stays FILTER's, the knob of its power) */
    {"PLAY", FAM_EDIT, SC_TRACK, GR_DXSND, {0xFF, 0xFF, 0xFF, 0xFF}},    /* (DRUM-W, ui_dx.c dw_knob) the kit: WT POS MORPH DECAY STRIKE */
    {"WAVE", FAM_EDIT, SC_TRACK, GR_DXSND, {0xFF, 0xFF, 0xFF, 0xFF}},    /* .. a pad: PAD TABLE A POS TABLE B */
    {"SHAPE", FAM_EDIT, SC_TRACK, GR_DXSND, {0xFF, 0xFF, 0xFF, 0xFF}},   /* .. PAD STRUCT AMOUNT RATIO */
    {"MOVE", FAM_EDIT, SC_TRACK, GR_DXSND, {0xFF, 0xFF, 0xFF, 0xFF}},    /* .. PAD ENV DECAY LFO */
    {"BODY", FAM_EDIT, SC_TRACK, GR_DXSND, {0xFF, 0xFF, 0xFF, 0xFF}},    /* .. PAD PITCH SWEEP DECAY (the patch sounding) */
    {"NOISE", FAM_EDIT, SC_TRACK, GR_DXSND, {0xFF, 0xFF, 0xFF, 0xFF}},   /* .. PAD NOISE CUTOFF TYPE */
    {"COLOR", FAM_EDIT, SC_TRACK, GR_DXSND, {0xFF, 0xFF, 0xFF, 0xFF}},   /* .. the kit: ATTACK FOLD GAIN CUTOFF (BYTE 0.16) */
    {"MIX", FAM_EDIT, SC_TRACK, GR_DXSND, {0xFF, 0xFF, 0xFF, 0xFF}},     /* .. PAD LEVEL STEREO METAL */
    {"SOUND 3", FAM_EDIT, SC_TRACK, GR_DXSND, {0xFF, 0xFF, 0xFF, 0xFF}},   /* (JIANT 0.4) MODE, the pitch modulation, DRIVE */
    {"SEND", FAM_EDIT, SC_TRACK, GR_DXSND, {0xFF, 0xFF, 0xFF, 0xFF}},   /* (v1.2, was SOUND 4) PAD BUS AMOUNT TONE */
    {"SNARE", FAM_EDIT, SC_TRACK, GR_DXSND, {0xFF, 0xFF, 0xFF, 0xFF}},  /* (v1.4b2) the SNARE's layer: BODY TUNE WIRES LENGTH */
    {"KICK", FAM_EDIT, SC_TRACK, GR_DXSND, {0xFF, 0xFF, 0xFF, 0xFF}},   /* (v14g) the KICK's CLICK DRIVE; a PART's DUCK depth */
    {"CURVE", FAM_EDIT, SC_TRACK, GR_DXSND, {0xFF, 0xFF, 0xFF, 0xFF}},  /* (v14h) the references' laws: SWEEP SNAP METAL CUBE */
    {"TONAL", FAM_EDIT, SC_TRACK, GR_DXSND, {0xFF, 0xFF, 0xFF, 0xFF}},   /* (v1.9.7) PAD LEVEL PITCH BEND: a sine's body under the pad */
    {"FLAM", FAM_EDIT, SC_TRACK, GR_DXSND, {0xFF, 0xFF, 0xFF, 0xFF}},   /* (v1.9.7) PAD COUNT GAP SLOPE: the strikes before the pad */
    {"LEVELS", FAM_EDIT, SC_TRACK, GR_NONE, {P_LN0, P_LN1, P_LN2, P_LN3}},   /* DRUM only: the sounds' levels (was LANES) */
    {"LEVELS 2", FAM_EDIT, SC_TRACK, GR_NONE, {P_LN4, P_LN5, P_LN6, P_LN7}},
    {"" /* OP1 ENV */, FAM_EDIT, SC_TRACK, GR_ADSR, {P_FM1_ATK, P_FM1_DEC, P_FM1_SUS, P_FM1_REL}},
    {"" /* OP2 ENV */, FAM_EDIT, SC_TRACK, GR_ADSR, {P_FM2_ATK, P_FM2_DEC, P_FM2_SUS, P_FM2_REL}},
    {"" /* OP3 ENV */, FAM_EDIT, SC_TRACK, GR_ADSR, {P_FM3_ATK, P_FM3_DEC, P_FM3_SUS, P_FM3_REL}},
    {"" /* OP4 ENV */, FAM_EDIT, SC_TRACK, GR_ADSR, {P_FM4_ATK, P_FM4_DEC, P_FM4_SUS, P_FM4_REL}},
    {"" /* OP LEVEL */, FAM_EDIT, SC_TRACK, GR_NONE, {P_FM1_LEVEL, P_FM2_LEVEL, P_FM3_LEVEL, P_FM4_LEVEL}},
    {"VOICES", FAM_EDIT, SC_TRACK, GR_NONE, {P_VOICE, P_GLIDE, P_DETUNE, P_TVEL}},   /* (BYTE 0.16, as JIANT FM V10.7.63) PLAY:
                                                         * POLY GLIDE UNISON VEL (IMAGE on FILTER, VOICES off the panel) */   /* (JIANT FM V10.7.60: IMAGE at hand, PRIO to VOICES 2) */   /* (codex/coherence: was VOICE) POLY GLIDE
                                                         * GL MODE PRIO */
    {"GLOBAL", FAM_GLO, SC_GLOBAL, GR_NONE, {G_BPM, G_SWING, G_CLOCK, G_TUNE}},
    {"SYSTEM", FAM_GLO, SC_GLOBAL, GR_NONE, {G_TRKS, G_LOADP, G_ROUTE, G_INFO}},   /* (0.6.18) TRACKS 4 / 6; (0.6.30)
                                                         * LOAD ECO / LITE / FULL (the USB card: the header's icon) */
    {"PORTS", FAM_GLO, SC_GLOBAL, GR_NONE, {G_MIDI, G_MIDI, G_MIDI, 0xFF}},   /* (V10.37) KNOB 3 Bluetooth's state */   /* (0.9.9-snd8) MIDI IN at a glance (ui_draw.c):
                                                         * KNOB 1 USB's state OFF WAIT BUS ENUM MIDI, KNOB 2 the TRS messages come in */
    {FELUCCA_SPLIT ? "KEY SPLIT" : "", FAM_GLO, SC_GLOBAL, GR_SPLIT, {0xFF, 0xFF, 0xFF, 0xFF}},
    {FELUCCA_SPLIT ? "KEY SPLIT 2" : "", FAM_GLO, SC_GLOBAL, GR_SPLIT2, {0xFF, 0xFF, 0xFF, 0xFF}},
    {"" /* LYRICS */, FAM_SEQ, SC_TRACK, GR_MORPH_, {0xFF,0xFF,0xFF,0xFF}},
    {"TRACK GEN", FAM_SEQ, SC_TRACK, GR_TRACKGEN, {0xFF,0xFF,0xFF,0xFF}},   /* (codex/coherence: was GENERATE, beside HOME's GENE) */
    {"PUNCH SEQ", FAM_GLO, SC_GLOBAL, GR_PUNCH, {0xFF, 0xFF, 0xFF, 0xFF}},   /* (BYTE) four rows of punch-ins on the
                                                         * transport: ROW EFFECT LEN RES (ui.c psq_knob, pfx.c psq) */
    {"PRESETS", FAM_SAVE, SC_GLOBAL, GR_BROWSE, {0xFF, 0xFF, 0xFF, 0xFF}},   /* browser: PRESETS knob / KNOB 1 */
    {"USER", FAM_SAVE, SC_GLOBAL, GR_USER, {0xFF, 0xFF, 0xFF, 0xFF}},       /* user presets: SLOT LOAD ERASE SAVE */
    {"PROJECT", FAM_SAVE, SC_GLOBAL, GR_SLOTS, {0xFF, G_LOAD, G_SLOT, G_SAVE}},   /* (0.6.12) PROJECT 1-6 (V10.6p; 1-8 before), PART A-D;
                                                         * (codex/coherence) LOAD ERASE SAVE, as USER (G_SLOT: ERASE's place) */
    {"ARRANGE", FAM_SAVE, SC_GLOBAL, GR_SONG, {0xFF, 0xFF, 0xFF, 0xFF}},   /* (0.6.12) the project's song (SEQ > SONG) */
    {"TOOLS", FAM_SAVE, SC_GLOBAL, GR_TOOLS, {G_CLRSEQ, G_INITSND, 0xFF, 0xFF}},
    {"ARP", FAM_ARP, SC_TRACK, GR_ARP, {P_AMODE, ID_AR0 + AX_HITS, ID_AR0 + AX_STEPS, P_AOCT}},   /* (v1.5.0, the owner: two
                                                         * pages; OCT+ held on either: ROT SRC E2 SWG, page_desc; HOLD the
                                                         * ARP button tapped twice; ORDER MODE's ORD; PROB kept, no knob) */
    {"MOD", FAM_ARP, SC_TRACK, GR_ARP, {P_ARATE, P_AGATE, ID_AR0 + AX_DEST, ID_AR0 + AX_AMT}},
    /* (0.6.90) SEQ: STEP (the piano roll) and the pages that edit it, one after another: NOTE, TIMING, STRETCH, COMP,
     * COMP 2, WHEN; then the track's: PATTERN, SHIFT, HUMAN, PLAYHEADS, AUTOMATION, AUTO LIST, MUTATE; PHRASES, SONG and
     * CHANCE out of the cycle (ui.c page_visible) */
    /* (0.6.92) eleven pages, was fifteen: the piano roll, the pattern, the roll's edits (NOTE: FOCUS PITCH MOVE MICRO,
     * TIMING folded in), STRETCH (on the turn), the step's two components (EVERY on them: WHEN and TRIG's loops in
     * one), TRACK (SHIFT's PITCH and CHANCE, HUMAN as one amount, REC Q; C.LEN retired from the pages), then the rest */
    {"STEP", FAM_SEQ, SC_STEP, GR_ROLL, {0, 1, 2, 3}},
    {"PATTERN", FAM_SEQ, SC_TRACK, GR_STEPS, {P_SLEN, P_SDIV, P_SSWING, P_SGATE}},
    {"NOTE", FAM_SEQ, SC_STEP, GR_ROLL, {4, 5, 6, 9}},   /* (0.6.81) the piano roll's edits: FOCUS PITCH MOVE; (0.6.92) MICRO */
    {"STRETCH", FAM_SEQ, SC_TRACK, GR_SHAPE, {0xFF, 0xFF, 0xFF, 0xFF}},   /* (0.6.85) STRETCH REPEAT NUDGE (0.6.92: on the turn) ROTATE */
    {"STEP COND", FAM_SEQ, SC_STEP, GR_COMP, {0xFF, 0xFF, 0xFF, 0xFF}},   /* (0.6.39) STEP TYPE and its two values */
    {"COND 2", FAM_SEQ, SC_STEP, GR_COMP, {0xFF, 0xFF, 0xFF, 0xFF}},   /* (0.6.82) the step's second component, EVERY */
    {"PLAYHEADS", FAM_SEQ, SC_TRACK, GR_FUGUE, {0xFF, 0xFF, 0xFF, 0xFF}},   /* (0.6.52) three more playheads (fugue.c; was FUGUE) */
    /* (0.8.2) the pages above edit the piano roll and keep it in the panel (ui_graph.c roll_view); TRACK and the ones
     * after are the track's own, with their own graphs. (0.8.3) LENTE (ui.c lens_*) groups them by level, the table
     * as it was: PATTERN (PATTERN STRETCH PLAYHEADS TRACK MUTATE), BAR (STEP NOTE AUTOMATION AUTO LIST), STEP (NOTE
     * COMP COMP 2); SELECT zooms, a SEQ tap the level's next set */
    {"TRACK", FAM_SEQ, SC_TRACK, GR_STEPS, {P_POFS, P_TCHAN, P_HVEL, P_HRQ}},   /* (0.6.92) PITCH CHANCE HUMAN REC Q */
    {"" /* PHRASES */, FAM_SEQ, SC_GLOBAL, GR_PATS_, {0xFF, 0xFF, 0xFF, 0xFF}},    /* pattern loader (ui.c pat_load); 0.6.37: hidden */
    {"MIXER", FAM_TRK, SC_TRK, GR_TRK, {0, 1, 2, 3}},   /* GLO button; LEVEL PAN REV, (0.9.1) the DJ FILTER (was MUTE) */
    {"" /* SONG */, FAM_SEQ, SC_GLOBAL, GR_SONG, {0xFF, 0xFF, 0xFF, 0xFF}},
    {"" /* CHANCE */, FAM_SEQ, SC_STEP, GR_CHANCE_, {0xFF, 0xFF, 0xFF, 0xFF}},   /* a step's CHANCE RATCH; 0.6.37: hidden */
    {"" /* AUTOMATION */, FAM_SEQ, SC_TRACK, GR_MOTION_, {0xFF, 0xFF, 0xFF, 0xFF}},
    {"AUTO LIST", FAM_SEQ, SC_TRACK, GR_EVENTS, {0xFF, 0xFF, 0xFF, 0xFF}},   /* 1.1.5: the locks and events, edited */
    {"EUCLID", FAM_SEQ, SC_TRACK, GR_EUCLID, {ID_EU0, ID_EU0 + 1u, ID_EU0 + 2u, ID_EU0 + 3u}},   /* (V10.6, MUTATE's place)
                                                         * HITS STEPS ROTATE, LANE / VARY (ui_euclid.c) */
    /* (0.8.5) LENTE everywhere (ui_lens.c): pages the mock-up added, appended (the table's order is no one's index) */
    {"MORE", FAM_EDIT, SC_TRACK, GR_NONE, {ID_VMAX, 0xFF, 0xFF, P_GAIN}},   /* (gainall) KNOB 4 GAIN (JIANT FM: EDIT 1, OCT+
                                                         * held; BYTE has no held alternate: MORE, every synth's) */   /* (BYTE 0.16: UNISON VEL on PLAY, GL MODE off the
                                                         * panel, as JIANT FM V10.7.63; VOICES, the CPU's own limit, kept here) */   /* (JIANT FM V10.7.60, normalized: was VOICES 2;
                                                         * ALLOC and PRIO off the panel, kept for the editor, NRPN, projects) */   /* ALLOC, UNISON's detune (in TP since
                                                         * Felucca, on no page until 0.8.5), (after V10.7.2) VEL,
                                                         * (codex/coherence) IMAGE, the voices across (POLY; V10.49's STEREO
                                                         * page gone; was VOICE 2) */
    {"AUTO KNOBS", FAM_EDIT, SC_TRACK, GR_FOCUS, {0xFF, 0xFF, 0xFF, 0xFF}},   /* EDIT's detail on a synth: PARAM (E1..E8), its
                                                         * VALUE, the MOD slot aimed at it: SRC AMT (ui_input.c focus_knob) */
    {FELUCCA_ENVX ? "STAGE" : "", FAM_ENV, SC_TRACK, GR_STAGE, {0xFF, 0xFF, 0xFF, 0xFF}},   /* ENV's detail: STAGE (ATK DEC SUS REL), its
                                                         * value (ui_input.c stage_knob; codex/coherence: LOOP, ENV DEST's) */
    {"BUS SENDS", FAM_TRK, SC_TRACK, GR_TRK, {P_CHOR, P_DLY, P_REV, 0xFF}},   /* GLO > MIX: the track's sends (as FX > SENDS),
                                                         * the six tracks' as bars (ui_graph.c track_col6) */
    {"BAR", FAM_SEQ, SC_TRACK, GR_STEPS, {0xFF, P_SLEN, 0xFF, 0xFF}},   /* (0.9.2) SEQ > BAR: the pattern's bars, KNOB 1
                                                         * the bar (the cursor at its place in it; was PRESETS on PATTERN's
                                                         * level), KNOB 2 LEN (ui_input.c edit_param) */
    {"MODES", FAM_SEQ, SC_TRACK, GR_EUCLID, {ID_EU0 + 4u, ID_EU0 + 5u, ID_EU0 + 6u, ID_EU0 + 7u}},   /* (V10.6) the four
                                                         * modes' amounts */
    {"LFO 2", FAM_LFO, SC_TRACK, GR_LFO, {ID_LPHS, 0xFF, 0xFF, 0xFF}},   /* (0.9.18) PHASE: where TRIG starts (FREE: dimmed) */
    {"GLOBAL ENVELOPE", FAM_GLO, SC_GLOBAL, GR_NONE, {ID_GE0, ID_GE0 + 1u, ID_GE0 + 2u, ID_GE0 + 3u}},   /* (FM V10.8.89)
                                                         * GLO > ENVELOPE, in KEYS' row (gone with FELUCCA_LIVE; the index
                                                         * kept): (p2, main 0.9.11) GLO > LIVE's keys */
    {"MIDI OUT", FAM_GLO, SC_GLOBAL, GR_NONE, {ID_MO0, ID_MO0 + 1u, 0xFF, 0xFF}},   /* (v1.9.3, FM V10.9.18) each track's
                                                         * MIDI OUT channel, in RAILS' row (gone: the six sequences as
                                                         * rails, codex/coherence: KEYS RAILS, were MANO RIELES) */
    {"TIMELINE", FAM_SAVE, SC_GLOBAL, GR_SONG, {0xFF, 0xFF, 0xFF, 0xFF}},   /* (add15) the song as lanes (was ARRANGE 2): a row's tracks, the section each
                                                         * plays from (song_chain.c row_src; ui_input.c song_trk_knob) */
    {"ENV 2", FAM_ENV, SC_TRACK, GR_ADSR, {P_E2ATK, P_E2DEC, P_E2SUS, P_E2REL}},   /* (V10.22) a second ADSR, a MOD
                                                         * source (SRC ENV2) */   /* (V10.16) EUCLID's
                                                         * mutations on the bar: EVERY AMOUNT MODE WHAT */
    {"RHYTHM", FAM_SEQ, SC_TRACK, GR_STEPS, {0xFF, 0xFF, 0xFF, 0xFF}},   /* (codex/coherence) SPAN FIT (seq_fit), KNOB 1 and 2;
                                                         * LEN and DIV on LENGTH only, the page before */
    {"PARTS", FAM_SAVE, SC_GLOBAL, GR_SONG, {0xFF, 0xFF, 0xFF, 0xFF}},   /* (V10.6o) the song's four sections as cards: KNOB 1 one,
                                                         * OCT+ it loops, OCT- the song from its row (ui_lzsave.c graph_parts) */
    {"" /* CLIPS */, FAM_SAVE, SC_GLOBAL, GR_SONG, {0xFF, 0xFF, 0xFF, 0xFF}},   /* (V10.6s) tracks x parts: KNOB 1 the track, 2 the part,
                                                         * OCT+ the cell, OCT- the track stops, F3-B3 a part, REC the song
                                                         * (ui_lzsave.c graph_clips, song_main.c clip_launch) */
    {"SWARM", FAM_EDIT, SC_TRACK, GR_SWARM_, {0xFF, 0xFF, 0xFF, 0xFF}},   /* (V10.6z6) a SWARM track's FAR / NEAR: SIDE RATE MOVE
                                                         * TONE, (SWARM 2) SIDE NOISE MOD NOW (ui_dx.c sw_ui_*) */
    {"SWARM 2", FAM_EDIT, SC_TRACK, GR_SWARM_, {0xFF, 0xFF, 0xFF, 0xFF}},   /* (v1.3b7: back, SWARM's) */
    {"EDIT 1", FAM_EDIT, SC_ENGINE, GR_NONE, {P_E0, P_E1, P_E2, P_E7}},   /* (V10.7.21) ANALOG's EDIT 1 (OSC): WAVE DETUNE MIX
                                                         * INT; its EDIT 2 gone (FILTER has TYPE CUT RES DRIVE), NOISE on
                                                         * FOCUS (ui.c page_visible) */
    {"EDIT 1", FAM_EDIT, SC_ENGINE, GR_NONE, {P_E0, P_E7, P_E3, P_E1}},   /* (V10.7.22) .. on SAW3 / PLS3 (three oscillators):
                                                         * WAVE INT INT 3 DETUNE, the intervals together; MIX on FOCUS */
    {"EDIT 2", FAM_EDIT, SC_ENGINE, GR_NONE, {P_E7, P_E4, P_E5, P_E6}},   /* (codex/coherence) FM6's EDIT 2 (PATCH): SLOT on KNOB 1
                                                         * (rule 4: a page that picks, picks with KNOB 1), MEG VMOD SPREAD */
    {"FORMULA", FAM_EDIT, SC_TRACK, GR_DXSND, {0xFF, 0xFF, 0xFF, 0xFF}},
    {"FORM MOD", FAM_EDIT, SC_TRACK, GR_DXSND, {0xFF, 0xFF, 0xFF, 0xFF}},
    /* (BYTE 0.17) FUNC's EDIT 1 and EDIT 2 (ui.c page_visible: its alone, the others' not), named RECIPE and KNOBS (its
     * page_title, params.c PG_TI): FORM (rule 4: the page that picks picks with KNOB 1) RUN ROOT and the filter's
     * CUT; A B C D by FORM's names */
    {"", FAM_EDIT, SC_ENGINE, GR_NONE, {P_E7, P_E0, P_E6, 0xFF}},   /* (v1.4a1: FUNC retired, the rows kept untitled) */
    {"", FAM_EDIT, SC_ENGINE, GR_NONE, {P_E2, P_E3, P_E4, P_E5}},
    /* (waveframes) WAVE's: UNISON (VOICES WIDTH BLEND, DETUNE again), FRAMES (SMOOTH STEP, WSEQ; WSEQ's RATE; CAOS), WSEQ
     * (the STEP MOD lane as frames: the step, its FRAME, LEN, GLIDE) */
    {"UNISON", FAM_EDIT, SC_TRACK, GR_NONE, {P_MORPH, P_DXIMG, P_LRTRG, P_E6}},
    {"FRAMES", FAM_EDIT, SC_TRACK, GR_NONE, {P_KEY, P_MSDIV, P_CAOS, 0xFF}},
    {"WSEQ", FAM_EDIT, SC_TRACK, GR_MSEQ, {0xFF, P_MS0, P_MSLEN, P_MSSLW}},
    {"TOUCH", FAM_EDIT, SC_TRACK, GR_NONE, {P_E6, P_E1, P_E7, P_HVTUN}},   /* (v1.4.4) HIVE's third: PLACE SPREAD BITE, TUNE
                                                         * or VAR (ui.c page_visible: its alone) */
    /* (funcplay) FUNC's GROOVE (every recipe's DENSITY SWING COMPLEX RANGE) and LAYERS (a second recipe: FORM B, BLEND,
     * the keys'), its alone (ui.c page_visible) */
    {"", FAM_EDIT, SC_TRACK, GR_NONE, {P_FDEN, P_FSWG, P_FCPX, P_FRNG}},   /* (v1.4a1: FUNC retired, untitled) */
    {"", FAM_EDIT, SC_TRACK, GR_NONE, {P_FFB, 0xFF, 0xFF, 0xFF}},   /* (v1.1b12 speed: KNOB 4 SPEED,
                                                         * free, on RATE's grid) */
    {"", FAM_EDIT, SC_TRACK, GR_NONE, {0xFF, 0xFF, 0xFF, 0xFF}},   /* (v1.4a1: FUNC's MOTION, LAYER B retired) */
    {"", FAM_EDIT, SC_TRACK, GR_NONE, {0xFF, 0xFF, 0xFF, 0xFF}},   /* (func-rate) B's LEVEL
                                                         * TONE OCT RATE, its alone */
    {"OTT", FAM_FX, SC_TRACK, GR_NONE, {ID_OT0, ID_OT0 + 1u, ID_OT0 + 2u, ID_OT0 + 3u}},   /* (BYTE ott) the track's two-band
                                                         * up / down compressor (FX's TRACK, after AUTO PAN; last: the rows'
                                                         * indices kept) */
    /* (v1.1b9) HIVE's STRING (DECAY TONE STIFF BITE) and TOUCH (STRIKE BOW PLACE HOLD), its EDIT 1 and EDIT 2 (its
     * page_title; ui.c page_visible: its alone), and MOTION: the track's LFO RATE, DEST SHAPE and FILTER, ENV DEST
     * FILTER by HIVE's names (track_desc), after the rows before (their indices kept) */
    {"EDIT 1", FAM_EDIT, SC_ENGINE, GR_NONE, {P_HVMAT, P_E0, P_E5, P_E3}},   /* (v1.4.4) BODY: MATERIAL DECAY BRIGHT STIFF */
    {"EDIT 2", FAM_EDIT, SC_ENGINE, GR_NONE, {P_HVSRC, P_HVSEL, P_E2, P_E4}},   /* .. STRIKE: SOURCE, its pick, GRAIN LENGTH */
    {"MOTION", FAM_EDIT, SC_TRACK, GR_NONE, {P_LRATE, P_LD_SHP, P_LD_FLT, P_ED_FLT}},
    /* (v14h .. v1.5.0) ALIEN's capture pages CAPTURA, CAP EDIT: gone with its voices (v1.6.0; their rows kept) */
    {"", FAM_EDIT, SC_TRACK, GR_NONE, {P_AORDER, P_ARATE, 0xFF, P_APROB}},
    {"", FAM_EDIT, SC_TRACK, GR_NONE, {P_AHOLD, P_AOCT, P_ASWING, P_AGATE}},
    {"CAPTURE", FAM_EDIT, SC_TRACK, GR_NONE, {ID_XC0, ID_XC0 + 1u, ID_XC0 + 2u, P_E4}},   /* (v1.9.0) RADIO's: START STEP
                                                         * LENGTH of the loop, SLOT where a white stores it (alien_smp.c
                                                         * xa_cpoll, xc_desc; ui.c page_visible: RADIO's alone) */
    {"HARM", FAM_EDIT, SC_TRACK, GR_NONE, {ID_XC0 + 3u, 0xFF, 0xFF, 0xFF}},   /* (v1.9.0) RADIO's HARM: FOLLOW (the project's
                                                         * ROOT and SCALE) or FREE (each play its own key) */
    {"LEVEL", FAM_EDIT, SC_TRACK, GR_NONE, {P_GAIN, P_LEVEL, P_PAN, ID_MO0 + 2u}},   /* (v1.9.6, JIANT FM V10.9.24) every
                                                         * engine's: GAIN LEVEL PAN, KNOB 4 OCTAVE (the TRANS in octaves) */
    /* (v1.9.7, the owner: "the radio's sampling is not intuitive, nothing says how to sample") RADIO's three pages, its
     * EDIT 1, CHOP, CAPTURE and HARM's place (ui.c page_visible): PADS (the 16 captures as pads, each its waveform: PAD
     * SLICES PITCH LEVEL, the radio silent, the keys the pads), SAMPLE (the radio heard: the song as a strip, the loop on
     * it; DIAL START LENGTH PAD, a white stores the loop in PAD) and STATION (BAND DIAL MODE HARM, the radio heard);
     * (v1.9.8, the owner: "still confusing") two: PADS (PAD PITCH LEVEL MODE) and SAMPLE (DIAL BAND SNAP HARM: the radio
     * heard while PLAY runs, a white held records into its own pad) */
    {"PADS", FAM_EDIT, SC_TRACK, GR_NONE, {P_E4, P_E6, P_E2, P_E3}},   /* (v1.9.9) PAD PITCH START MODE */
    {"SAMPLE", FAM_EDIT, SC_TRACK, GR_NONE, {P_E0, P_E1, ID_XC0 + 2u, ID_XC0 + 3u}},
    {"MODS", FAM_EDIT, SC_TRACK, GR_NONE, {P_E5, ID_XC0, P_E7, ID_XC0 + 1u}},   /* (v1.9.9) the pad's FILTER SAT OTT REPEAT */
    {"PAD MIX", FAM_EDIT, SC_TRACK, GR_NONE, {ID_XM0, ID_XM0 + 1u, ID_XM0 + 2u, 0xFF}},   /* (v1.9.9) its LEVEL, its snares' sends */
    {"OUTPUT", FAM_EDIT, SC_TRACK, GR_NONE, {ID_OT0, P_DIST, P_FCUT, P_MORPH}},   /* (MUTANT V6) its fourth page: the
                                                         * part's OTT DEPTH, DIST, BRIGHT (its filter's CUT) and SUB
                                                         * (P_MORPH) (ui.c page_visible: MUTANT's alone) */
    {"MOUTH", FAM_EDIT, SC_TRACK, GR_NONE, {P_DXIMG, P_LRTRG, P_WRDEP, P_KEY}},   /* (MUTANT V9) its third: MOUTH SIZE
                                                         * RESO ATTACK (eng_mutant.c mt_desc; V6's SEQ there before) */
};
#define SPLIT_PAGE(pg) (FELUCCA_SPLIT && (uint32_t)((pg)->graph - GR_SPLIT) < 2u)   /* (V10.7.32: out, core.h) */
#define STAGE_PAGE(pg) (FELUCCA_ENVX && (pg)->graph == GR_STAGE)   /* (V10.7.32: ENV > STAGE out, core.h) */
#define FIT_PAGE(pg) ((pg)->graph == GR_STEPS && (pg)->id[1] == 0xFFu)   /* RHYTHM (BAR: KNOB 2 LEN) */
#define BAR_PAGE(pg) ((pg)->graph == GR_STEPS && (pg)->id[1] == P_SLEN)
#define NPAGES (sizeof(PAGES) / sizeof(PAGES[0]))
/* an EDIT page's name in its engine's page_title: 0 its first (from P_E0; BYTE 0.17: FUNC's RECIPE, from FORM), else 1 */
#define PG_TI(pg) ((pg)->id[0] != P_E0 && (pg)->id[0] != P_E7 && (pg)->id[0] != P_HVMAT)   /* (v1.4.4: HIVE's BODY from MATERIAL) */
static uint8_t mod_ui_slot;      /* the MOD page: the matrix slot (0..3) KNOB 2..4 edit */
static uint8_t ms_ui_step;       /* (JIANT) the MSEQ page: the step (0..15) KNOB 2 edits */
/* (bigtext) N_RFOLW: packed, PNB */
static const param_desc_t RESO_PITCH = PD("PITCH", F_INT, 0, 14, 0);   /* (0.6.5) RESO: the chord's steps up the scale (G_RPRE) */
static const param_desc_t RESO_FOLW = {"FOLLOW", F_ENUM, 0, N_RFOLW_N - 1, 0, N_RFOLW};          /* .. the track whose notes it follows (G_RDAMP) */
static const param_desc_t REV_PRE = PD("PRE", F_INT, 0, 100, 0);       /* ROOM / SPRING: the pre-delay, ms (G_RPRE) */
static const param_desc_t REV_AIR = PD("AIR", F_SEMI, -24, 24, 0);    /* (0.6.12) SHIMMER / CLOUD: pitch and tone, down dark,
                                                                       * up airy (G_RPRE; fx.c rev_air) */
static const param_desc_t REV_DIFF = PD("DIFF", F_PCT, 0, 127, 0);   /* (FM V10.8.81) ROOM: the tail's diffusion, the lines' noise (G_RMOD) */
static const param_desc_t AP_BEAT = {"RATE", F_ENUM, 0, N_APDIV_N - 1, 2, N_APDIV};          /* (0.6.9) AUTO PAN's RATE on the tempo (SYNC BEAT) */
static uint8_t sl_ui_step;       /* (JIANT 0.6.3) the SL PITCH page: the step KNOB 2 edits */

/* page_desc's views (ids ID_TAPE .. ID_LMODE): (0.9.18) the LFO's MODE and PHASE, views of P_LPHASE; (0.9.9-snd8) the
 * master's TAPE (noinline: page_desc is recorded code) */
static __attribute__((noinline)) const param_desc_t *page_desc_v(uint32_t id, int16_t **valp, uint32_t tr)   /* (bigtext: tr the
                                                         * track, the editor's TRACK_PARAM any) */
{
    if (id == ID_VMAX) { *valp = &voice_limit[tr]; if (!**valp) **valp=NVOICE; return &VMAX_DESC; }
    if (id == ID_LIF) {                               /* (V10.7.34) the track's LIFE (life.c) */
        *valp = &life_v[LIFE_N + tr];
        return &LIFE_DESC;
    }
    if (id >= ID_BAL && id <= ID_CRU) {               /* (V10.7.30) BALANCE; the track's NOISE; (V10.7.33) its CRUSH */
        *valp = id == ID_BAL ? &bal_v : id == ID_DNZ ? &dnz_v[tr] : &cru_v[tr];
        return &XM_DESC[id - ID_BAL];
    }
    if (id - ID_GTR < 4u) {                           /* (v1.1b7) FX > GATE's REV, DLY; + 2: KNOB 4's GATE (page_desc) */
        *valp = &fx_gt[(id - ID_GTR) & 1u];
        return &GATE_DESC[id - ID_GTR < 2u ? id - ID_GTR : 2u];
    }
    if (id - ID_OT0 < OT_N) {                         /* (BYTE ott) the track's OTT */
        static const param_desc_t MT_OTT = PD("OTT", F_PCT, 0, 100, 0);   /* (MUTANT V5) its PUNCH page's KNOB 1, DEPTH's */
        *valp = &ott_v[tr][id - ID_OT0];
        return id == ID_OT0 && tr < NTRK && eng_idx(trk[tr].eng_req) == ENGI_MUTANT ? &MT_OTT : &OTT_DESC[id - ID_OT0];
    }
    if (id - ID_GE0 < 4u) {                           /* (FM V10.8.89) GLO > GLOBAL ENVELOPE */
        *valp = &genv_v[id - ID_GE0];
        return &GENV_DESC[id - ID_GE0];
    }
    if (id == ID_CMIX) {                              /* (FM V10.8.36) FX > CHORUS's MIX */
        *valp = &cho_mix;
        return &CMIX_DESC;
    }
    if (id >= ID_EQ0 && id < ID_EQ0 + 4u) {           /* (p9) the master's EQ */
        *valp = &eq_v[id - ID_EQ0];
        return &EQ_DESC[id - ID_EQ0];
    }
    if (id == ID_TAPE || id == ID_TWOW) {
        *valp = &tape_v[id - ID_TAPE];
        return id == ID_TAPE ? &TAPE_DESC : &TWOW_DESC;
    } else {
        int32_t ph = TSEL->p[P_LPHASE];
        lmode_ui = (int16_t)(ph < 0);
        lphase_ui = (int16_t)(ph < 0 ? lfo_ph_mem[tr] : ph);
        *valp = id == ID_LMODE ? &lmode_ui : &lphase_ui;
        return id == ID_LMODE ? &LFO_MODE_DESC : &LFO_PHASE_DESC;
    }
}
static int arp_pg(const page_t *pg) { return pg->fam == FAM_ARP && pg->graph == GR_ARP; }   /* (v1.5.0) ARP or MOD */
static __attribute__((noinline)) int gate_pg(const page_t *pg)   /* FX > REVERB or DELAY (OCT+ held: KNOB 4 the GATE) */
{
    return pg->scope == SC_GLOBAL && (pg->id[0] == G_RTYPE || pg->id[0] == G_DTIME);   /* (no other global page
                                                         * starts with either) */
}
/* (v1.5.0) the ARP's new knobs (ids ID_AR0 + AX_*: core.h arpx_t), views of the selected track's (ui_input.c edit_param:
 * arp_put): HITS (0 every step) STEPS ROT SRC DEST AMT E2; AX_N: the layer's SWG (P_ASWING: "ARP SWG" elsewhere, its
 * label the librarian's) */
#define ARP_SWG AX_N
static int16_t arp_v[AX_N + 1];
static param_desc_t arp_d;
BTAPP_FN static const param_desc_t *arp_desc(uint32_t k, int16_t **valp)   /* (the Bluetooth segment's: page_desc) */
{
    static const char LB[AX_N + 1][6] BTAPP_RO = {"HITS", "STEPS", "ROT", "SRC", "DEST", "E2", "AMT", "SEED", "SWG"};
    const arpx_t *x = &TSEL->ax;
    int32_t ns = (int32_t)ARP_STEPS(x), v = 0;
    k %= AX_N + 1u;
    arp_d.label = LB[k]; arp_d.fmt = F_INT; arp_d.min = 0; arp_d.max = 0; arp_d.def = 0; arp_d.names = 0;
    switch (k) {
    case AX_HITS: arp_d.max = (int16_t)ns; v = x->hits > ns ? ns : x->hits; break;
    case AX_STEPS: arp_d.min = 1; arp_d.max = 32; arp_d.def = 16; v = ns; break;
    case AX_ROT: arp_d.max = (int16_t)(ns - 1); v = x->rot % ns; break;
    case AX_SRC: arp_d.fmt = F_ENUM; arp_d.max = ARPC_NSRC - 1; arp_d.names = N_ASRC; v = x->src % ARPC_NSRC; break;
    case AX_DEST: arp_d.fmt = F_ENUM; arp_d.max = ARPC_NDEST - 2; arp_d.names = N_ADEST; v = x->dest % (ARPC_NDEST - 1u); break;
    case AX_E2: arp_d.max = (int16_t)(2 * ns); v = x->e2 > 2 * ns ? 2 * ns : x->e2; break;
    case AX_AMT: arp_d.fmt = F_PCT; arp_d.min = -100; arp_d.max = 100; v = x->amt; break;
    case ARP_SWG: arp_d.fmt = F_PCT; arp_d.max = 100; v = TSEL->p[P_ASWING]; break;
    default: arp_d.max = 255; v = x->seed; break;
    }
    arp_v[k] = (int16_t)v;
    *valp = &arp_v[k];
    return &arp_d;
}
BTAPP_FN static void arp_put(uint32_t k, int32_t v)
{
    arpx_t *x = &TSEL->ax;
    uint32_t ns;
    switch (k % (AX_N + 1u)) {
    case AX_HITS: x->hits = (uint8_t)clamp(v, 0, 32); break;
    case AX_STEPS:
        x->steps = (uint8_t)clamp(v, 1, 32);
        ns = ARP_STEPS(x);
        if (x->hits > ns) x->hits = (uint8_t)ns;
        if (x->rot >= ns) x->rot = 0;
        if (x->e2 > 2u * ns) x->e2 = (uint8_t)(2u * ns);
        break;
    case AX_ROT: x->rot = (uint8_t)clamp(v, 0, 31); break;
    case AX_SRC: x->src = (uint8_t)clamp(v, 0, ARPC_NSRC - 1); break;
    case AX_DEST: x->dest = (uint8_t)clamp(v, 0, ARPC_NDEST - 2); break;
    case AX_E2: x->e2 = (uint8_t)clamp(v, 0, 64); break;
    case AX_AMT: x->amt = (int8_t)clamp(v, -100, 100); break;
    case ARP_SWG: TSEL->p[P_ASWING] = (int16_t)clamp(v, 0, 100); break;
    default: x->seed = (uint8_t)v; break;
    }
}
/* (v1.5.0) MODE's knob: the new orders after CHORD (HARM INV STACK, then JIANT FM's SPIRAL SKIP MIRROR BOUNCE STAIR CHAOS
 * TRIAD SHUFFL), before TRNS and the formulas (their stored numbers appended) */
BTAPP_FN static int32_t amode_turn(int32_t was, int32_t steps)
{
    static const uint8_t ORD[N_AMODE_N] BTAPP_RO = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 24, 25, 26, 27, 28, 29, 30,
                                           31, 32, 33, 34, 15, 16, 17, 18, 19, 20, 21, 22, 23};
    int32_t i;
    for (i = 0; i < (int32_t)N_AMODE_N - 1 && ORD[i] != was; i++)
        ;
    return ORD[clamp(i + steps, 0, (int32_t)N_AMODE_N - 1)];
}
static const param_desc_t *page_desc(const page_t *pg, uint32_t slot, int16_t **valp)
{
    uint32_t id = pg->id[slot];
    if (id == 0xFFu) {
        *valp = 0;
        return 0;
    }
    if (id == ID_ALLTR) {                             /* (0.7.6) SCL's KNOB 4: the global ALL TR on the track page */
        *valp = &song.g[G_STRN];
        return &GP[G_STRN];
    }
    if (id == G_TRKS) {                               /* (0.6.18) not a song global: the device's setting */
        *valp = &trks_ui;
        return &TRKS_DESC;
    }
    if (eu_hold && slot == 3u && gate_pg(pg))         /* (v1.1b7, FM V10.8.44) REVERB / DELAY, OCT+ held: KNOB 4 the GATE */
        id = ID_GTR + 2u + (pg->id[0] == G_DTIME);
    if (eu_hold && pg->graph == GR_ARP && pg->fam == FAM_ARP)   /* (v1.5.0) ARP / MOD, OCT+ held: ROT SRC E2 SWG */
        id = ID_AR0 + (slot == 0u ? AX_ROT : slot == 1u ? AX_SRC : slot == 2u ? AX_E2 : ARP_SWG);
    if (id == ID_VMAX || (id >= ID_TAPE && id <= ID_LMODE) || (id >= ID_EQ0 && id <= ID_CMIX) || (id >= ID_BAL && id <= ID_LIF) ||
        id - ID_OT0 < OT_N + 4u || id - ID_GE0 < 4u)  /* (0.9.18) the LFO's MODE and PHASE; (v1.1b7) GATE; GLOBAL ENV;
                                                         * (snd8) the master's TAPE; (p9) its EQ */
        return page_desc_v(id, valp, song.sel % NTRK);
    if (id - ID_MO0 < 3u) {                           /* (v1.9.3) GLO > MIDI OUT: TRACK, MIDI CH (ui.c rp_apply); (v1.9.6,
                                                         * JIANT FM V10.9.24, the owner: "an octave knob is easier and more
                                                         * visual") EDIT > LEVEL's OCTAVE: the track's TRANS in octaves,
                                                         * its semitones kept (ui_input.c) */
        if (id == ID_MO0 + 2u) arv.oct = (int16_t)((TSEL->p[P_TRANS] + 30) / 12 - 2);
        *valp = id == ID_MO0 + 2u ? &arv.oct : &moc_ui[id - ID_MO0];
        return &MOC_DESC[id - ID_MO0];
    }
    if (id == G_LOADP) {                              /* (0.6.30) the same */
        *valp = &load_ui;
        return &LOAD_DESC;
    }
    if (pg->scope == SC_STEP || pg->scope == SC_TRK) {
        *valp = 0;
        return 0;
    }
    if (pg->scope == SC_GLOBAL) {
        if (pg->graph == GR_SLPIT && id == G_SLP0)    /* the pitch of the step shown */
            id += sl_ui_step & 15u;
        *valp = &song.g[id];
        if (song.g[G_RTYPE] == 3 && (id == G_RPRE || id == G_RDAMP))   /* (0.6.5) RESO: PITCH, FOLW in their slots */
            return id == G_RPRE ? &RESO_PITCH : &RESO_FOLW;
        if (id == G_RMOD && !song.g[G_RTYPE])         /* (FM V10.8.81) ROOM: MOD is DIFF */
            return &REV_DIFF;
        if (id == G_RPRE)                             /* (0.6.12) SHIMMER / CLOUD: AIR; ROOM / SPRING: PRE */
            return song.g[G_RTYPE] == 2 || song.g[G_RTYPE] == 4 ? &REV_AIR : &REV_PRE;
        return &GP[id];
    }
    if (pg->graph == GR_MOD)                          /* SRC DST AMT of the slot shown */
        id += 3u * mod_ui_slot;
    if (pg->graph == GR_MSEQ && id == P_MS0)          /* the level of the step shown */
        id += ms_ui_step & 15u;
    if (id >= ID_EU0 && id < ID_EU0 + 8u)            /* (V10.6) EUCLID's and MODES' views (ui_euclid.c eu_put) */
        return eu_desc(id - ID_EU0, valp);
    if (id - ID_AR0 <= AX_N) {                       /* (v1.5.0) the ARP's new knobs (the segment's: without it, none) */
        *valp = 0;
        return bt_hw_seg() ? arp_desc(id - ID_AR0, valp) : 0;
    }
    if (id == ID_FM0 + 9u) {                            /* (v1.1b12 speed) MATH's SPEED (fp_kp's; FUNC's other views
                                                         * retired with it, v1.4a1) */
        *valp = &fp_kp[song.sel % NTRK][FK_SPEED];
        return &MATH_SPEED;
    }
    if (id - ID_XM0 < 3u)                               /* (v1.9.9) RADIO's MIX (alien_smp.c) */
        return xm_desc(id - ID_XM0, valp);
    if (id - ID_XC0 < 4u)                               /* (v1.9.0) RADIO's CAPTURE, HARM (alien_smp.c) */
        return xc_desc(id - ID_XC0, valp);
    if (id >= ID_CL0 && id <= ID_CL0 + CL_KEYS)          /* (BYTE) DRONE CLAY's (clay.c clay_page_desc) */
        return clay_page_desc(TSEL, id - ID_CL0, valp);
    *valp = &TSEL->p[id];
    if (id == P_APRATE && TSEL->p[P_APSYNC])         /* (0.6.9) AUTO PAN on the tempo: a division */
        return &AP_BEAT;
    return track_desc(TSEL, id);
}


