/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Juan Ignacio Antonucci (Juan Jiant) */
/* (v1.7.0, the owner's approved design: scratchpad alien_sampler/SPEC.md) ALIEN, engine 20: a synthetic radio made of
 * formulas, played as a sampler. The owner: "Quiero la sensacion de estar sampleando y poder secuenciar los chops en el
 * secuenciador"; "no quiero que cada vez que toque una tecla empiece la cancion y se resetee todo"; "liviana,
 * algoritmica (formulas y tablas)"; "una radio sintetica, pero una radio"; "many different genres, not only gabber and
 * techno". (Today's composer, engine 18, is RADIO: eng_alien.c.)
 *
 * The sound: four formula TEMPLATES of MATH's machine (fvm.c), ported element by element from the owner's reference
 * formulas (ref06: the swept-sine kick to ~45 Hz, the snare as noise less its low pass plus a tone, the hats of squares
 * and noise, the XOR3 bass, the bit-octave lead, the far pad with its 9th; ref01 / ref02: the clipped kick, the glitch
 * snare, the downsampled hats, the detuned saw arp; ref03: drones and strings). Compiled once on the main loop
 * (xa_poll, as MATH's), never in the audio. Each voice runs one drum and one music template; what a station is reaches
 * them as their constants (the uniforms: a b c d A B C D n v s p freq): hit times, decays, pitches, gains.
 *
 * A station: the DIAL on a BAND, a genre (an archetype: one row of XA_GEN, its tempo, feel, patterns, bass, chords,
 * lead, sidechain and templates) and a seed. Its songs: a FORM each (xa_form: 3 .. 8 sections of intro verse hook break
 * build drop bridge outro, 2 .. 16 bars, which elements play, half time, a key change), between songs a cut, a fade,
 * static, or an interlude. The radio's tempo is the project's (as MATH's TIME SYNC), at x1/2, x1 or x2 to sit nearest
 * the genre's.
 *
 * The sampler: OCT+ held + a white CAPTURES what plays now into that slot (8 B: the station, the song, the bar and step,
 * the LEN; no audio kept: the formulas are deterministic, a chop renders the same every time from its place). A key
 * (or a sequencer note) plays a capture as a VOICE of the part from its start: it never touches the transport, the
 * song, the other tracks or the radio. GATE cuts it on key-off, ONE-SHOT plays it to its end; the same slot again
 * cuts the one before (a 1 ms fade). SLICES 4 / 8: the selected slot's slices on consecutive whites; PITCH: the
 * selected slot on every key, transposed from C3. REC writes the notes as any note, never a TIE (seq.c rec_hold). */

#define XA_NCAP 16u
#define XA_NV 4u                                        /* voices: the radio's keeper and three chops */
#define XA_VER 1u                                       /* a capture's version (sv's high nibble) */
#define XA_NG 18u                                       /* genres (the ring's) */
#define XA_R06 18u                                      /* (v3) REF06: the owner's ref06 itself (ALL, dial 255) */
#define XA_KNOTE 127u                                   /* the keeper's note (the radio held while nothing else plays) */
typedef struct { uint32_t sid; uint8_t dial, bl, bar, sv, chk, level; int8_t pitch; uint8_t rsv; } xa_cap_t;   /* sid:
                                                         * the song's identity; bl: BAND (3) LEN << 3 (2) SLICES << 5 (2)
                                                         * 1 << 7 (filled); sv: step | ver << 4 */
_Static_assert(sizeof(xa_cap_t) == 12u, "a capture is 12 B");
static xa_cap_t xa_caps[XA_NCAP] __attribute__((section(".pool"), aligned(4)));   /* (the playing ALIEN part's: one
                                                         * set, as one ALIEN part plays) */

/* ---- the genres: one row each (XA_GEN), the dial's ring in this order, the related ones beside each other */
enum { XF_HALF = 1, XF_SW16 = 2, XF_SW8 = 4, XF_ROLL = 8, XF_DBL = 16, XF_CRUSH = 32, XF_NODR = 64, XF_FAR = 128 };
typedef struct {
    uint8_t bpm, fl;                                    /* the genre's tempo, its feel (XF_*) */
    uint8_t km, sm, hm;                                 /* kick, snare, hat: a mask of XA_MASK (16 steps), or 0x80 | k:
                                                         * euclid k of 16 */
    uint8_t tpl;                                        /* the templates: drum (0 club, 1 glitch, 2 none) << 4 | music
                                                         * (0 XOR bass, lead, far pad; 1 drone, strings, saw arp) */
    uint8_t bass, lead;                                 /* the song's bass and lead: lines of XA_BL, XA_LL (0 none) */
    uint8_t harm;                                       /* scale << 4 (minor dorian major phrygian pentatonic) | chord
                                                         * (0 minor 1 major 2 sus) */
    uint8_t khz, ksw, kdec;                             /* the kick: its Hz, its sweep (x 16 Hz), its length (x 4 ms) */
    uint8_t sdec, shz;                                  /* the snare: its length (x 4 ms), its tone (x 2 Hz) */
    uint8_t sc;                                         /* sidechain depth (0 .. 15) << 4 | hat length (x 8 ms) */
    uint8_t xm;                                         /* the bass's XOR (ref06's 153) */
} xa_gen_t;
/* (the tables a step reads in RAM, RAM_RO: their flash lines not read in the audio at each step) */
static const uint16_t XA_MASK[] RAM_RO(xa_mask) __attribute__((aligned(4))) = {
    0x0000, 0x1111, 0x0481, 0x0401, 0x0C05, 0x1449, 0x0881, 0x0441, 0x0105,   /* 0 none 1 four 2 boom 3 half 4 amen-k 5 footwork
                                                         * 6 trap 7 electro 8 citypop */
    0x1010, 0x0100, 0x9290, 0x1410, 0x5010,             /* 9 back 10 halftime 11 amen-s 12 jungle 13 footwork clap */
    0x5555, 0xFFFF, 0x4444, 0xDDDD, 0x0101};            /* 14 eighths 15 sixteenths 16 offbeats 17 shuffle 18 one-drop */
/* (v2, the owner: "una radio de formulas y canciones FUNC", curated) each genre a SONG: its bass and its lead written
 * out, two bars of 16ths (a nibble a step: 0 rest, 1 hold, 2 .. 15 a degree -3 .. 10 over the bar's chord, in the
 * genre's scale; a2 tools: scratchpad a7v2/lines.py). A song of the station varies only what is safe: its key, its
 * progression, its form (the grammar), now and then a lead note a third over or under; never a timbre */
#define XA_WOB 13u                                      /* (the wobble's bass line) */
static const uint8_t XA_BL[16][16] __attribute__((aligned(4))) = {
    {0},
    {0x15, 0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x15, 0x11, 0x11, 0x11, 0x17, 0x11, 0x16, 0x11},   /* 0---------------0-------2---1--- */
    {0x00, 0x15, 0x00, 0x15, 0x00, 0x15, 0x00, 0x15, 0x00, 0x15, 0x00, 0x15, 0x00, 0x1C, 0x00, 0x15},   /* ..0-..0-..0-..0-..0-..0-..7-..0- */
    {0x15, 0x11, 0x11, 0x11, 0x11, 0x11, 0x15, 0x10, 0x15, 0x11, 0x11, 0x11, 0x18, 0x11, 0x17, 0x11},   /* 0-----------0-.-0-------3---2--- */
    {0x15, 0x50, 0x00, 0x0C, 0x15, 0x50, 0x00, 0x09, 0x15, 0x50, 0x00, 0x0C, 0x15, 0x70, 0x90, 0xC0},   /* 0-.0..7.0-.0..4.0-.0..7.0-.2.4.7 */
    {0x15, 0x11, 0x00, 0x15, 0x17, 0x11, 0x00, 0x00, 0x15, 0x11, 0x00, 0x15, 0x19, 0x18, 0x17, 0x00},   /* 0---..0-2---....0---..0-4-3-2-.. */
    {0x50, 0x55, 0x50, 0x55, 0x50, 0x55, 0x50, 0x55, 0x50, 0x55, 0x50, 0x55, 0x50, 0x55, 0x50, 0x55},   /* .000.000.000.000.000.000.000.000 */
    {0x15, 0x11, 0x11, 0x11, 0x11, 0x11, 0x50, 0x11, 0x15, 0x11, 0x11, 0x11, 0x15, 0x11, 0x18, 0x11},   /* 0-----------.0--0-------0---3--- */
    {0x15, 0x11, 0x11, 0x50, 0x11, 0x00, 0x17, 0x00, 0x15, 0x11, 0x11, 0x50, 0x01, 0x19, 0x18, 0x00},   /* 0-----.0--..2-..0-----.0-.4-3-.. */
    {0x15, 0x1C, 0x15, 0x1C, 0x15, 0x1C, 0x15, 0x1C, 0x15, 0x1C, 0x15, 0x1C, 0x15, 0x1C, 0x19, 0x1C},   /* 0-7-0-7-0-7-0-7-0-7-0-7-0-7-4-7- */
    {0x15, 0x00, 0x15, 0x50, 0x15, 0x00, 0x19, 0x18, 0x15, 0x00, 0x15, 0x50, 0x15, 0x00, 0x1C, 0x19},   /* 0-..0-.00-..4-3-0-..0-.00-..7-4- */
    {0x15, 0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x18, 0x11, 0x11, 0x11, 0x11, 0x17, 0x11, 0x11},   /* 0---------------3---------2----- */
    {0x15, 0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x11},   /* 0------------------------------- */
    {0x15, 0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x00, 0x15, 0x11, 0x11, 0x11, 0x18, 0x11, 0x11, 0x11},   /* 0-------------..0-------3------- */
    {0x05, 0x50, 0x00, 0x05, 0x05, 0x50, 0x00, 0x05, 0x05, 0x50, 0x00, 0x05, 0x09, 0x90, 0x00, 0x07},   /* 0..0..0.0..0..0.0..0..0.4..4..2. */
    {0x15, 0x50, 0x1C, 0x50, 0x00, 0x19, 0x50, 0x01, 0x15, 0x50, 0x1C, 0x50, 0x70, 0x19, 0x1C, 0x00},   /* 0-.07-.0..4-.0-.0-.07-.0.24-7-.. */
};
static const uint8_t XA_LL[16][16] __attribute__((aligned(4))) = {
    {0},
    {0x19, 0x10, 0x19, 0x1C, 0x19, 0x10, 0x1B, 0x18, 0x1A, 0x11, 0x17, 0x10, 0x16, 0x10, 0x15, 0x11},   /* 4-.-4-7-4-.-6-3-5---2-.-1-.-0--- */
    {0x95, 0xDC, 0x95, 0xEC, 0x95, 0xDC, 0x95, 0xDC, 0x95, 0xDC, 0x95, 0xEC, 0x95, 0xDC, 0x95, 0xDC},   /* 04780479047804780478047904780478 */
    {0x75, 0xC9, 0x79, 0x95, 0x75, 0xC9, 0x79, 0x95, 0x75, 0xC9, 0x79, 0x95, 0x75, 0xC9, 0xCE, 0x79},   /* 02474204024742040247420402479742 */
    {0x00, 0x17, 0x00, 0x17, 0x00, 0x17, 0x00, 0x17, 0x00, 0x19, 0x00, 0x17, 0x00, 0x17, 0x00, 0x15},   /* ..2-..2-..2-..2-..4-..2-..2-..0- */
    {0x12, 0x15, 0x12, 0x17, 0x12, 0x15, 0x12, 0x18, 0x12, 0x15, 0x12, 0x19, 0x12, 0x15, 0x12, 0x1B},   /* c-0-c-2-c-0-c-3-c-0-c-4-c-0-c-6- */
    {0x19, 0x11, 0x10, 0x17, 0x18, 0x11, 0x10, 0x11, 0x17, 0x11, 0x10, 0x15, 0x16, 0x11, 0x10, 0x11},   /* 4---.-2-3---.---2---.-0-1---.--- */
    {0x1C, 0x10, 0x10, 0x1B, 0x19, 0x10, 0x10, 0x10, 0x1C, 0x10, 0x10, 0x1B, 0x19, 0x10, 0x18, 0x17},   /* 7-.-.-6-4-.-.-.-7-.-.-6-4-.-3-2- */
    {0x19, 0x11, 0x11, 0x11, 0x18, 0x11, 0x17, 0x11, 0x19, 0x11, 0x11, 0x11, 0x1C, 0x11, 0x1B, 0x11},   /* 4-------3---2---4-------7---6--- */
    {0x00, 0x00, 0x00, 0x19, 0x00, 0x00, 0x00, 0x19, 0x00, 0x00, 0x00, 0x19, 0x00, 0x00, 0x19, 0x00},   /* ......4-......4-......4-....4-.. */
    {0x05, 0x09, 0x0C, 0x0E, 0x0C, 0x09, 0x07, 0x05, 0x0E, 0x0C, 0x09, 0x07, 0x05, 0x07, 0x09, 0x0C},   /* 0.4.7.9.7.4.2.0.9.7.4.2.0.2.4.7. */
    {0x1C, 0x1B, 0x19, 0x17, 0x19, 0x11, 0x10, 0x15, 0x17, 0x19, 0x1B, 0x1C, 0x1E, 0x11, 0x10, 0x11},   /* 7-6-4-2-4---.-0-2-4-6-7-9---.--- */
    {0x19, 0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x17, 0x11, 0x11, 0x11, 0x18, 0x11, 0x11, 0x11},   /* 4---------------2-------3------- */
    {0x00, 0x19, 0x00, 0x00, 0x19, 0x00, 0x00, 0x17, 0x00, 0x19, 0x00, 0x00, 0x18, 0x00, 0x17, 0x00},   /* ..4-....4-....2-..4-....3-..2-.. */
    {0x00, 0x19, 0x10, 0x19, 0x00, 0x19, 0x10, 0x18, 0x00, 0x19, 0x10, 0x19, 0x00, 0x1C, 0x10, 0x1B},   /* ..4-.-4-..4-.-3-..4-.-4-..7-.-6- */
    {0x15, 0x15, 0x15, 0x1C, 0x15, 0x15, 0x1B, 0x15, 0x15, 0x15, 0x15, 0x1C, 0x19, 0x18, 0x17, 0x16},   /* 0-0-0-7-0-0-6-0-0-0-0-7-4-3-2-1- */
};

static const xa_gen_t XA_GEN[XA_NG + 1u] RAM_RO(xa_gen) __attribute__((aligned(4))) = {
    /* bpm fl                    km    sm    hm    tpl   bass lead harm  khz ksw kdec sdec shz sc    xm */
    {76, XF_NODR | XF_HALF | XF_FAR, 0, 0, 0,     0x21, 12, 12, 0x21, 45, 40, 80, 30, 90, 0x06, 101},  /* AMBNT */
    {74, XF_HALF | XF_SW8,       18, 18, 14,      0x00, 5, 13, 0x10, 52, 90, 70, 40, 100, 0x24, 153}, /* DUB */
    {82, XF_SW16 | XF_CRUSH,     2, 9, 14,        0x10, 1, 6, 0x21, 55, 70, 60, 45, 95, 0x33, 90},   /* LOFI */
    {90, XF_SW16,                2, 9, 14,        0x10, 8, 1, 0x00, 52, 110, 70, 50, 90, 0x44, 153}, /* BOOMBP */
    {140, XF_HALF | XF_ROLL,     6, 10, 15,       0x00, 7, 7, 0x30, 48, 160, 140, 40, 110, 0x62, 60}, /* TRAP */
    {140, XF_HALF,               3, 10, 14,       0x00, 13, 0, 0x00, 46, 190, 90, 45, 100, 0xA3, 153}, /* DUBSTP */
    {172, 0,                     3, 9, 15,        0x01, 3, 5, 0x10, 50, 150, 60, 35, 115, 0x72, 170}, /* DNB */
    {165, XF_ROLL,               4, 12, 15,       0x11, 11, 2, 0x00, 50, 120, 60, 35, 120, 0x52, 153}, /* JUNGLE */
    {180, XF_ROLL | XF_CRUSH,    4, 11, 15,       0x10, 3, 3, 0x30, 52, 200, 50, 30, 120, 0x62, 233}, /* BRKCOR */
    {120, XF_CRUSH,              0x85, 0x83, 0x87, 0x11, 4, 10, 0x41, 47, 120, 50, 30, 130, 0x43, 77}, /* IDM */
    {160, XF_ROLL,               5, 13, 14,       0x00, 14, 4, 0x00, 48, 170, 90, 30, 100, 0x52, 153}, /* FTWORK */
    {132, XF_SW16,               2, 9, 17,        0x00, 4, 4, 0x10, 52, 130, 50, 35, 110, 0x63, 102}, /* UKG */
    {122, 0,                     1, 9, 16,        0x00, 2, 14, 0x10, 50, 140, 60, 40, 100, 0x84, 153}, /* HOUSE */
    {112, XF_SW16,               8, 9, 15,        0x00, 15, 11, 0x21, 55, 90, 50, 40, 100, 0x42, 120}, /* CITYPP */
    {100, 0,                     8, 9, 14,        0x01, 9, 8, 0x00, 52, 100, 70, 90, 100, 0x63, 140}, /* SYNTHW */
    {125, 0,                     7, 9, 15,        0x00, 10, 3, 0x30, 50, 170, 80, 35, 110, 0x52, 200}, /* ELECTR */
    {130, 0,                     1, 0, 16,        0x00, 6, 9, 0x00, 48, 180, 70, 30, 100, 0xB4, 153}, /* TECHNO */
    {180, XF_CRUSH,              1, 0, 16,        0x10, 0, 15, 0x30, 56, 255, 90, 30, 100, 0x92, 255}, /* GABBER */
    {87, 0,                      1, 9, 15,        0x00, 1, 1, 0x00, 45, 180, 36, 50, 50, 0x00, 153},   /* REF06 (xa_r06) */
};
static const char *const XA_GNAME[XA_NG + 1u] = {"AMBNT", "DUB", "LOFI", "BOOMBP", "TRAP", "DUBSTP", "DNB", "JUNGLE",
                                            "BRKCOR", "IDM", "FTWORK", "UKG", "HOUSE", "CITYPP", "SYNTHW", "ELECTR",
                                            "TECHNO", "GABBER", "REF06"};
/* the BANDs: OFF (the radio silent, the chops still play), ALL (the whole ring: twenty stations in a row eighteen
 * genres), and six bands of related genres; a band's stations walk its genres in turn */
static const char *const XA_BNAME[8] = {"OFF", "ALL", "CHILL", "DUSTY", "BREAKS", "CLUB", "RETRO", "GLITCH"};
static const uint8_t XA_BAND[6][6] = {{0, 1, 2, 13, 255}, {2, 3, 4, 5, 255}, {6, 7, 8, 10, 255}, {11, 12, 16, 17, 15, 255},
                                      {13, 14, 15, 1, 255}, {9, 8, 17, 5, 255}};
static uint32_t xa_h(uint32_t x) { x ^= x >> 16; x *= 0x7FEB352Du; x ^= x >> 15; x *= 0x846CA68Bu; return x ^ (x >> 16); }
/* a station (band 1 .. 7, dial 0 .. 255): its genre and its 32-bit seed */
static uint32_t xa_genre(uint32_t band, uint32_t dial)
{
    uint32_t n;
    if (band == 1u && dial == 255u) return XA_R06;
    if (band <= 1u) return dial % XA_NG;
    for (n = 0; XA_BAND[(band - 2u) % 6u][n] != 255u; n++) {}
    return XA_BAND[(band - 2u) % 6u][dial % n];
}
static uint32_t xa_seed(uint32_t band, uint32_t dial) { return xa_h(dial * 0x9E3779B1u + xa_genre(band, dial) * 7919u + 1u); }

/* ---- a song: its FORM, from the station's seed and the song's number */
enum { XS_INTRO, XS_VERSE, XS_HOOK, XS_BREAK, XS_BUILD, XS_DROP, XS_BRIDGE, XS_OUTRO, XS_STATIC, XS_INTER };
static const char *const XA_SNAME[10] = {"INTRO", "VERSE", "HOOK", "BREAK", "BUILD", "DROP", "BRIDGE", "OUTRO",
                                         "STATIC", "INTER"};
/* the elements a section plays (bits: 0 kick 1 snare 2 hat 3 bass 4 lead 5 pad) */
static const uint8_t XA_SMASK[10] RAM_RO(xa_smask) __attribute__((aligned(4))) = {0x24, 0x0F, 0x3F, 0x30, 0x16, 0x1F, 0x38, 0x25, 0x00, 0x20};
/* the grammar: after each section, four ways on (drawn by the song's seed) */
static const uint8_t XA_NEXT[8][4] = {{1, 1, 2, 4}, {2, 2, 1, 3}, {1, 3, 6, 4}, {4, 1, 2, 6}, {5, 5, 5, 2},
                                      {3, 2, 6, 1}, {2, 4, 1, 5}, {7, 7, 7, 7}};
static const uint8_t XA_SLEN[8][2] = {{4, 8}, {8, 16}, {8, 8}, {2, 4}, {2, 4}, {8, 16}, {4, 8}, {4, 8}};
typedef struct {
    uint8_t n, key, prog, fx;                           /* sections, the key (0 .. 11), the progression, the transition in */
    uint8_t ty[10], len[10];                            /* each section's kind and bars */
    uint16_t bars;                                      /* the song's bars (the transition's included) */
    uint8_t kc, kcs;                                    /* the key change (semitones) and the section it starts at */
} xa_form_t;
/* (the owner: "every time you turn the radio on, no song should ever repeat") a song is its identity, sid: the first
 * of a run hash(station, the radio's EPOCH), each next one hash(the one before); the EPOCH (settings, 32 bits) one up
 * at each power-on and each RADIO ON. The station keeps its character (its genre, its key's home), the songs are new */
static uint32_t xa_next(uint32_t sid) { return xa_h(sid + 0x6D2B79F5u); }
static void xa_form(xa_form_t *f, uint32_t seed, uint32_t sid, uint32_t bpm)
{
    uint32_t h = xa_h(seed ^ sid), n, k, ty, tgt, b = 0;
    memset(f, 0, sizeof *f);
    f->key = (uint8_t)((seed >> 3) % 12u + (h >> 28 == 0u ? 5u : h >> 28 == 1u ? 7u : 0u)) % 12u;   /* (the station's
                                                         * key, now and then a 4th or a 5th up) */
    f->prog = (uint8_t)(h >> 4 & 7u);
    f->fx = (uint8_t)(xa_h(h + 9u) % 5u);               /* 0 cut 1 fade 2 overlap 3 static 4 interlude */
    tgt = (60u + (h >> 8) % 180u) * bpm / 240u;         /* (1 .. 4 minutes at the genre's tempo, in bars) */
    n = 0;
    if (f->fx == 3u || f->fx == 4u) { f->ty[n] = (uint8_t)(f->fx == 3u ? XS_STATIC : XS_INTER); f->len[n++] = (uint8_t)(f->fx == 3u ? 1u : 2u); }
    ty = (h >> 12) % 4u ? XS_INTRO : XS_VERSE;
    for (k = 0; n < 9u; k++) {
        uint32_t r = xa_h(h + k * 31u + 7u);
        f->ty[n] = (uint8_t)ty;
        f->len[n] = XA_SLEN[ty][r & 1u];
        b += f->len[n++];
        if (ty == XS_OUTRO) break;
        if ((b >= tgt && ty != XS_BUILD) || n >= 8u) ty = (r >> 3) % 3u ? XS_OUTRO : XS_HOOK;
        else ty = XA_NEXT[ty][(r >> 5) & 3u];
        if (n >= 3u && b >= tgt && ty == XS_HOOK) { f->ty[n] = XS_HOOK; f->len[n++] = 8u; b += 8u; break; }
    }
    f->n = (uint8_t)n;
    for (k = 0, f->bars = 0; k < n; k++) f->bars = (uint16_t)(f->bars + f->len[k]);
    if ((h >> 20) % 3u == 0u && n > 3u) { f->kc = (uint8_t)("\2\3\5\1"[(h >> 22) & 3u]); f->kcs = (uint8_t)(n - 2u); }
}
static uint32_t xa_sec_at(const xa_form_t *f, uint32_t bar, uint32_t *sb)   /* the section bar is in (*sb: its first bar) */
{
    uint32_t k, b = 0;
    for (k = 0; k + 1u < f->n && bar >= b + f->len[k]; k++) b += f->len[k];
    *sb = b;
    return k;
}

/* ---- the templates (the owner's references, ported to MATH's language; their constants the uniforms):
 * drums: a b c the kick's, snare's, hat's hit (x: the voice's samples), v d s their decays, A B C their levels, freq the
 * kick's Hz, D its sweep, n the snare's tone; music: freq the bass's Hz, d its XOR, b its low pass, A its level; D the
 * lead's Hz, a its note's start, v its decay, B its level; p the pad's root, c its third (Q16), C its level */
/* (v2, the owner: "back to the dollchan formulas", no bell or cowbell leads) each voice a fixed-point port of a
 * reference recipe (scratchpad ref_formulas: notes.md). The drums, basses and pads at a quarter of the rate (11 kHz, a
 * radio's band: x a voice's samples, ph's Hz four times, the one-pole filters set for it), the leads at half the rate
 * (their squares and saws harmonic up to 11 kHz: no folded tones); xa_run back to the rate by interpolation. t: an
 * element's age (samples), T and X: its envelopes (xa_env: the host's, its arrays). One program an element: a silent one
 * costs nothing. XA_NT of them: the station's set three drums and three music */
#define XA_NT 10u
#define XA_TE(k) ((k) < 4u ? (k) % 2u : 3u + ((k) - 4u) % 3u)   /* (template k's element: kick snare, bass lead pad) */
static const char XA_TPL[] =
    /* drums 0 (ref06): the kick a sine whose Hz is 45 + 3000 / (1 + 1200 t); the snare's tone falling 2000 Hz to its
     * own (T) (its noise and the hats the host's, at the full rate: xa_air) */
    "sat(sin(ph(freq+D/(1.0+t*0.0272)))*T)\0"
    "sin(ph(fix(n)+7600.0/(1.0+t*0.01)))*T\0"
    /* drums 1 (ref02, ref01): the kick tan(sin) (its sine driven into the clip, 1000 Hz down to its own in 20 ms), the
     * snare noise through a band (X) and a falling tone (T) */
    "clip(sin(ph(freq+D/(1.0+t*0.04)))*T*1.7)\0"
    "hp(lp(rnd(fix(x)*0.618),0.75),0.45)*X*1.3+sin(ph(fix(n)+9600.0/(1.0+t*0.02)))*T\0"
    /* music 0 (ref06): the bass three phases (+-2 %, the other two an octave up every other eighth: D), each shaped
     * (phase x 256) ^ 153 (d), low-passed twice by the 16th's falling envelope (b), a sine under it, the clip; the lead
     * (half rate) the bits of its phase: squares in octaves (x p, the 2nd and 3rd faster), each its decay (T, X), the DC
     * out; the pad ref03's phase modulation sin(cos(L) + 4 L) on the chord's root, third and fifth */
    "sat((lp(lp((fix(int(ph(freq)*256.0)^d)+fix(int(ph(D*0.98)*256.0)^d)+fix(int(ph(D*1.02)*256.0)^d)-384.0)*0.0026,b*0.0000153),b*0.0000153)+sin(ph(freq*0.5))*0.6)*A)\0"
    "hp((fix(int(x*p)&1)-0.5)*T+(fix(int(x*(p*2.0))&1)-0.5)*X+(fix(int(x*(p*4.0))&1)-0.5)*X*0.5,0.15)*1.2\0"
    "(sin(cos(ph(p))*0.159+ph(p*4.0))+sin(cos(ph(p*(c*0.0000153)))*0.159+ph(p*(c*0.000061)))+sin(cos(ph(p*1.498))*0.159+ph(p*5.992)))*C\0"
    /* music 1 (ref02, ref01): the bass two saws an octave and a hair apart through the 16th's falling low pass twice,
     * saturated; the lead ref01's arp, two saws +-0.5 % (x p) decaying over a beat, (lightly) low-passed (its echoes the
     * same program a beat and a half and three beats late, a half and a third); the pad ref02's chord, saws detuned,
     * one an octave down, a sine two under, lightly low-passed and saturated */
    "sat(lp(lp(saw(ph(freq))+saw(ph(freq*2.0012)),b*0.0000153),b*0.0000153)*A*1.5)\0"
    "lp(saw(x*p)+saw(x*(p*1.005)),0.85)*T\0"
    "sat(lp(saw(ph(p))+saw(ph(p*1.0016))+saw(ph(p*(c*0.0000153)))+saw(ph(p*0.501))+sin(ph(p*0.25))*0.7,0.9)*C)";
static const uint8_t XA_ST0[7] = {0, 1, 4, 4, 10, 13, 19};   /* each element's states in a voice's st[] (kick snare (hat:
                                                         * none) bass lead pad: 1 3 0 6 1 (+ its two echoes) 6 at most) */
static uint32_t xa_stn(uint32_t e) { return (uint32_t)(XA_ST0[e + 1u] - XA_ST0[e]) - (e == 4u ? 2u : 0u); }   /* (its room) */
static fvm_prog_t xa_prg[XA_NT] __attribute__((section(".pool"), aligned(4)));
static fvm_ins_t xa_ins[256] __attribute__((section(".pool"), aligned(4)));   /* (all of them, one after the other) */

typedef struct {                                        /* (REF06, xa_r06: ref06's own variables, its names) */
    uint32_t pa, pb, p0, p1, p2, p3;                    /* phases: kick (a) snare (b) lead (g0) bass (g1 g2 g3) */
    uint32_t A, B, C, F;                                /* ages (samples): kick snare hat lead */
    int32_t sx, sy, h1, h2, h3, f1, b1, b2, b3, fl, fr; /* the filters (Q13) */
    int32_t fb, zb, ib;                                 /* the bass filter's f, its feedback, 1 / (1 + I) (Q12) */
    int32_t e1, e2;                                     /* the lead's decays (Q13) */
    uint16_t ik;                                        /* the 16th's part (x 256) they were set at, + 1 */
    uint8_t ev, init;                                   /* the triggers' last levels (U W V G), set up */
    uint32_t q6[6];                                     /* the hat's squares: floor(2 n x / 88200) (its parity: bit 31) */
} xa_r6_t;
/* ---- a voice's state: the radio's (one, the playing ALIEN part's) and each chop's */
typedef struct {
    uint32_t t, tf, x;                                  /* the song's place (a 16th 4096), its fraction (Q16), the samples */
    uint32_t hx[4];                                     /* the last hits' x: kick snare hat lead */
    uint32_t rem;                                       /* a chop: what is left of it (t), 0 the radio's */
    uint32_t seed, sid;                                 /* the station's, the song's */
    uint16_t song;                                      /* (songs since tuned: the screen) */
    uint8_t gen, band, dial, slot, on, fade;            /* fade: a chop going (choke, gate, its end), blocks left */
    int16_t g[6];                                       /* the levels: kick snare hat (at their hits), bass lead pad */
    int16_t gt[3];                                      /* bass lead pad: where they go */
    uint8_t lastev, rsv;
    uint16_t lvl, rsv2;
    int32_t yp, yq, h1, h2;                             /* the last half-rate and quarter-rate samples (the interpolation's) */                                 /* a chop's level (its capture's LEVEL x the velocity, Q15) */
    int32_t ratio;                                      /* the pitch (Q16) */
    uint32_t fq[4];                                     /* bass lead pad's Hz (FIX), the pad's third (Q16) */
    xa_form_t f;
    union {
        struct {
            uint32_t lhx[4], lhf[4];                    /* the lead's last notes: their x, their Hz (the echoes') */
            uint8_t lhi, rsv3[3];
            int32_t ny[3];                              /* the host's noises' filters (xa_air) */
            int32_t st[21];                             /* the elements' states (XA_ST0; two spare: REF06's room) */
        } v;
        xa_r6_t r6;                                     /* (REF06: its own, xa_r06) */
    } u;
} xa_in_t;
_Static_assert(sizeof(xa_r6_t) <= 33u * 4u, "REF06's state in the templates' room");
static xa_in_t xa_in[XA_NV + 1u] __attribute__((section(".pool"), aligned(4)));   /* [0] the radio, [1 + voice] */
static struct {
    uint8_t tr;                                         /* the ALIEN part that plays (the first; 0xFF none) */
    uint8_t rdue, rkey, tune;                           /* rdue: the radio not yet rendered this block; tune: static left */
    int16_t dial, band;                                 /* the station tuned */
    uint16_t play;                                      /* slots sounding (the screen) */
    int32_t nz, nlp, lvl;                               /* the static's noise */
    int8_t wav[32];                                     /* the radio's output, a sample a block (the screen) */
    uint8_t wi, psl, boot, ghv;                         /* ghv: the choke's tail's voice + 1 (xa_gh) */
    volatile uint8_t ready;                             /* the templates compiled (the main loop's, once) */
    uint8_t took[27];                                   /* (the keys OCT took: their release too) */
    uint8_t epw;                                        /* the EPOCH to be saved (settings_poll) */
    uint32_t ep;                                        /* the radio's EPOCH */
    int16_t pk[3];                                      /* the CHOP page as last seen (SLICES PITCH LEVEL) */
} xa __attribute__((section(".pool"), aligned(4), used));   /* (used: kept whole, not split into its fields) */

static xa_cap_t *xa_cap(uint32_t tr, uint32_t k) { (void)tr; return &xa_caps[k % XA_NCAP]; }
static uint32_t xa_csum(const xa_cap_t *c) { return (xa_h(c->sid) + c->dial * 7u + c->bl * 13u + c->bar * 5u + c->sv * 11u + 1u) & 255u; }
static int xa_valid(const xa_cap_t *c) { return (c->bl & 0x80u) && (c->bl & 7u) && (c->sv >> 4) == XA_VER && c->chk == xa_csum(c); }
static void xa_caps_clear(void) { memset(xa_caps, 0, sizeof xa_caps); }
static uint32_t xa_caps_mask(uint32_t tr)
{
    uint32_t k, m = 0;
    for (k = 0; k < XA_NCAP; k++) m |= (uint32_t)xa_valid(xa_cap(tr, k)) << k;
    return m;
}
static void xa_cap_seal(xa_cap_t *c) { c->sv = (uint8_t)((c->sv & 15u) | XA_VER << 4); c->chk = (uint8_t)xa_csum(c); }

/* ---- the clock: a 16th 4096 t; the project's tempo at x1/2, x1 or x2, the genre's nearest; a chop's pitch on it */
static uint32_t xa_rate(uint32_t gen, int32_t ratio)
{
    uint32_t bpm = (uint32_t)clamp(song.g[G_BPM], 20, 300), g = XA_GEN[gen % (XA_NG + 1u)].bpm, r;
    if (bpm * 3u < g * 2u) bpm *= 2u;                   /* (nearer twice as fast) */
    else if (bpm * 2u > g * 3u) bpm = bpm / 2u ? bpm / 2u : 1u;
    r = bpm * 103883u >> 8;                             /* (t a sample, Q16: 4 x 4096 x bpm / 60 / 44100) */
    return (uint32_t)(umul64(r, (uint32_t)ratio) >> 16);
}
static const uint32_t XA_C0[12] RAM_RO(xa_c0) __attribute__((aligned(4))) = {1071618, 1135340, 1202851, 1274376, 1350154, 1430439, 1515497, 1605613, 1701088,
                                   1802240, 1909407, 2022946};   /* (C0 .. B0 in Hz, Q16) */
static uint32_t xa_hz(int32_t m, int32_t ratio)         /* a MIDI note's Hz (FIX), the chop's pitch on it */
{
    uint32_t f;
    m = clamp(m, 12, 107);
    f = XA_C0[m % 12] << (m / 12 - 1);
    return (uint32_t)(umul64(f, (uint32_t)ratio) >> 16);
}
static const uint8_t XA_SCALE[5][7] RAM_RO(xa_scale) __attribute__((aligned(4))) = {{0, 2, 3, 5, 7, 8, 10}, {0, 2, 3, 5, 7, 9, 10}, {0, 2, 4, 5, 7, 9, 11},
                                       {0, 1, 3, 5, 7, 8, 10}, {0, 3, 5, 7, 10, 12, 15}};
static const uint8_t XA_PROG[8][4] RAM_RO(xa_prog) __attribute__((aligned(4))) = {{0, 5, 3, 4}, {0, 3, 4, 0}, {0, 5, 2, 6}, {1, 4, 0, 5}, {0, 0, 3, 3}, {0, 6, 5, 6},
                                      {0, 2, 5, 4}, {0, 3, 0, 4}};
static int32_t xa_deg(const xa_gen_t *g, uint32_t key, int32_t d)   /* a scale degree's semitones over the key */
{
    int32_t o = d >= 0 ? d / 7 : -((6 - d) / 7);
    return (int32_t)key + o * 12 + XA_SCALE[(g->harm >> 4) % 5u][d - o * 7];
}
/* a step's hits (a mask of XA_MASK, or euclid k of 16 with the seed's rotation); a bar's variation by the seed */
static uint32_t xa_pat(uint32_t m, uint32_t step, uint32_t var)
{
    if (m & 0x80u) { uint32_t k = m & 15u, r = var % 16u; return ((step + r) * k) % 16u < k; }
    return (XA_MASK[m % NELEM(XA_MASK)] >> (step & 15u)) & 1u;
}

#ifdef XA_DBG
static uint32_t xa_dbg;
#endif
/* the events of the 16th step `st` (of the song, t >> 12) for voice i: the hits, the notes (x at the event: ex) */
static __attribute__((noinline)) void xa_step(xa_in_t *s, uint32_t st, uint32_t ex, uint32_t half)
{
    const xa_gen_t *g = &XA_GEN[s->gen % (XA_NG + 1u)];
    uint32_t bar = st >> 4, sb, k = xa_sec_at(&s->f, bar, &sb), ty = s->f.ty[k], m = XA_SMASK[ty % 10u], p = st & 15u;
    uint32_t h = xa_h(s->seed + s->sid * 977u + bar * 31u + st), hb = xa_h(s->seed + s->sid + (bar & ~3u) * 13u), key, deg, dens;
    uint32_t hf = (g->fl & XF_HALF) || ty == XS_BRIDGE, fill = bar + 1u == sb + s->f.len[k];
    int32_t root;
    if (g->fl & XF_NODR) m &= ~7u;
    if (g->tpl >> 4 == 2u) m &= ~7u;
    if (!g->lead) m &= ~0x10u;
    if (!g->bass) m &= ~0x08u;
    if (h % 7u == 0u && ty != XS_STATIC) m ^= 1u << (h >> 8) % 6u;   /* (a section's surprise: an element in or out) */
    if (ty == XS_DROP || ty == XS_HOOK) m |= (uint32_t)(g->lead != 0) << 4;
#ifdef XA_DBG
    if (xa_dbg & 128u) m = 0x3Fu & ~((g->fl & XF_NODR) || g->tpl >> 4 == 2u ? 7u : 0u) & ~(g->lead ? 0u : 16u) & ~(g->bass ? 0u : 8u);
#endif
    if (half) {                                         /* (the 32nd between: rolls and doubled hats) */
        if ((m & 4u) && ((g->fl & XF_ROLL) && (h >> 12) % 4u == 0u || (g->fl & XF_DBL))) {
            s->hx[2] = ex; s->g[2] = (int16_t)(4000 + (h >> 20) % 3000u);
        }
        return;
    }
    dens = ty == XS_BUILD ? 2u : ty == XS_BREAK || ty == XS_INTRO ? 0u : 1u;
    if ((m & 1u) && xa_pat(g->km, hf ? (p & 7u) * 2u : p, hb) && !(dens == 0u && p))
        { s->hx[0] = ex; s->g[0] = (int16_t)(26000 + (h & 4095u)); }
    if ((m & 2u) && (xa_pat(g->sm, hf ? (p * 2u) & 15u : p, hb >> 8) || (dens == 2u && (bar & 1u) && (p & 1u) == 0u) ||
                     (fill && p >= 12u && (h >> 9) % 3u == 0u)))
        { s->hx[1] = ex; s->g[1] = (int16_t)(dens == 2u ? 12000 + (int32_t)(p * 1000u) : 22000 + (int32_t)(h >> 20 & 4095u)); }
    if ((m & 4u) && xa_pat(g->hm, p, hb >> 16) && (h >> 13) % 9u)
        { s->hx[2] = ex; s->g[2] = (int16_t)((p & 2u ? 7500 : 4500) + (int32_t)(h >> 24) * 15); }
    /* the harmony: the bar's chord, the song's key (and its change) */
    key = s->f.key + (s->f.kc && k >= s->f.kcs ? s->f.kc : 0u);
    deg = XA_PROG[s->f.prog % 8u][(bar >> ((g->fl & XF_HALF) ? 1u : 0u)) & 3u];
    root = xa_deg(g, key, (int32_t)deg);
    s->fq[2] = xa_hz(48 + root + ((g->fl & XF_FAR) ? 12 : 0), s->ratio);
    s->fq[3] = (g->harm & 15u) == 1u ? 82570u : (g->harm & 15u) == 2u ? 87427u : 77935u;   /* (the third: 1.26 1.334 1.189) */
    s->gt[2] = (int16_t)((m & 32u) ? ((g->fl & XF_NODR) ? 5500 : 2600) : 0);
    /* the bass and the lead: the song's lines (two bars; half time: at half speed), over the bar's chord */
    {
        uint32_t q = hf ? (((bar & 3u) << 4 | p) >> 1) : ((bar & 1u) << 4 | p), go = !hf || !(p & 1u), v;
        int32_t rr = (int32_t)(key % 12u) + xa_deg(g, 0, (int32_t)deg), b0 = 24 + (rr + 7) % 12, l0 = 57 + (rr + 3) % 12;
        if (!(m & 8u)) s->gt[0] = 0;
        else if (go && (v = (XA_BL[g->bass % NELEM(XA_BL)][q >> 1] >> ((q & 1u) * 4u)) & 15u) != 1u) {
            if (!v) s->gt[0] = 0;
            else { s->fq[0] = xa_hz(b0 + xa_deg(g, 0, (int32_t)deg + (int32_t)v - 5) - xa_deg(g, 0, (int32_t)deg), s->ratio); s->gt[0] = 15000; }
        }
        if ((m & 16u) && go && (v = (XA_LL[g->lead % NELEM(XA_LL)][q >> 1] >> ((q & 1u) * 4u)) & 15u) >= 2u) {
            int32_t d = (int32_t)v - 5;
            if (p && (h >> 11) % 13u == 0u) d += (h >> 24 & 1u) ? 2 : -2;   /* (a song's own: a third over or under) */
            s->fq[1] = xa_hz(l0 + xa_deg(g, 0, (int32_t)deg + d) - xa_deg(g, 0, (int32_t)deg), s->ratio);
            s->hx[3] = ex;
            s->u.v.lhi = (uint8_t)((s->u.v.lhi + 1u) & 3u); s->u.v.lhx[s->u.v.lhi] = ex; s->u.v.lhf[s->u.v.lhi] = s->fq[1];   /* (the echoes') */
            s->g[4] = (int16_t)(7000 + (h >> 16 & 2047u));
        }
    }
}
/* the radio's or a chop's song moved on: a new song past the last bar */
static void xa_song(xa_in_t *s)
{
    while (s->t >> 16 >= s->f.bars && s->f.bars) {
        s->t -= (uint32_t)s->f.bars << 16;
        s->song = (uint16_t)(s->song + 1u);
        s->sid = xa_next(s->sid);
        xa_form(&s->f, s->seed, s->sid, XA_GEN[s->gen % (XA_NG + 1u)].bpm);
    }
}
/* a voice set at a station's song, bar and step; the hits before it looked up (its first block's tails) */
static void xa_at(xa_in_t *s, uint32_t band, uint32_t dial, uint32_t sid, uint32_t t, int32_t ratio)
{
    uint32_t r, k;
    memset(s, 0, sizeof *s);
    s->band = (uint8_t)band; s->dial = (uint8_t)dial;
    s->gen = (uint8_t)xa_genre(band, dial); s->seed = xa_seed(band, dial);
    s->sid = sid; s->t = t; s->ratio = ratio; s->on = 1;
    xa_form(&s->f, s->seed, sid, XA_GEN[s->gen % (XA_NG + 1u)].bpm);
    xa_song(s);
    r = xa_rate(s->gen, ratio);
    for (k = 0; k < 4u; k++) s->hx[k] = 0x80000000u;
    if (r) for (k = 8u; k; k--) {                       /* (the eight steps before, as if heard) */
        uint32_t st = (s->t >> 12) - k, at;
        if (s->t >> 12 < k) continue;
        at = (uint32_t)(-(int32_t)((((s->t - (st << 12)) << 4) / (r >> 12 ? r >> 12 : 1u))));
        xa_step(s, st, at, 0);
    }
    s->g[3] = s->gt[0]; s->g[5] = s->gt[2];
}

static uint32_t xa_dk(uint32_t ms, int32_t ratio)     /* a decay of ms: 65536 / its samples (a chop's pitch on it) */
{
    uint32_t n = ms * (FS / 100u) / 10u;
    return (uint32_t)(umul64(65536u / (n ? n : 1u), (uint32_t)ratio) >> 16) + 1u;
}
/* ---- the render: n (<= FVM_BLK) samples of voice s into o (Q15), its clock and events first */
static int32_t xa_xq[2][FVM_BLK] __attribute__((section(".pool"), aligned(4)));   /* x a step (a quarter of the rate;
                                                         * one a core) */
static uint32_t xa_db[2][2][FVM_BLK] __attribute__((section(".pool"), aligned(4)));
#define xa_tb(c) ((int32_t *)xa_db[c][0])               /* an element's age (t; the tail's buffer, free till then) */
static int32_t xa_eb[2][FVM_BLK] __attribute__((section(".pool"), aligned(4)));   /* .. its envelope (T, FIX) */
static int32_t xa_e2[2][FVM_BLK] __attribute__((section(".pool"), aligned(4)));   /* .. its second (X, FIX) */
/* an element's age (from its hit) and envelope (1 - age x rate / 65536, to 0, times its level, FIX), k steps of st
 * samples; a second envelope (X) the same at rate r2 and level l2 (0: none) */
static void xa_env(uint32_t c, uint32_t age, uint32_t st, uint32_t rt, uint32_t lvl, uint32_t k, uint32_t r2, uint32_t l2)
{
    uint32_t i;
    for (i = 0; i < k; i++, age += st) {
        uint32_t a = age > 65535u ? 65535u : age, d = a * rt, d2 = a * r2;
        xa_tb(c)[i] = (int32_t)a;
        xa_eb[c][i] = d >= 65536u ? 0 : (int32_t)((lvl >> 2) * ((65536u - d) >> 2) >> 12);
        xa_e2[c][i] = d2 >= 65536u ? 0 : (int32_t)((l2 >> 2) * ((65536u - d2) >> 2) >> 12);
    }
}
/* ref06's lead: its octaves' decays 1 / (1 + 20 F) and 1 / (2 + 15 F) (F its age in seconds) under the note's gate */
static __attribute__((noinline)) void xa_env6(uint32_t c, uint32_t age, uint32_t rt, uint32_t lvl, uint32_t k)
{
    uint32_t i;
    for (i = 0; i < k; i++, age += 2u) {
        uint32_t a = age > 65535u ? 65535u : age, d = a * rt, l = d >= 65536u ? 0u : (lvl >> 2) * ((65536u - d) >> 2) >> 12;
        xa_tb(c)[i] = (int32_t)a;
        xa_eb[c][i] = (int32_t)(l * 22050u / (22050u + 10u * a) * 2u);
        xa_e2[c][i] = (int32_t)(l * 22050u / (44100u + 15u * a / 2u) * 2u);
    }
}
/* the host's noises at the full rate (the hats, the snare's air: up to 20 kHz; a radio's quarter rate left only their
 * squares' tones, a cowbell): a hash of x, high-passed (the hats one pole twice ~5 kHz, ref01's once; the snare's ~1.6
 * kHz, ref06's noise less its low pass), times a falling line squared (the snare) or to the 4th (the hats) */
static __attribute__((noinline)) void xa_air(xa_in_t *s, int32_t *o, uint32_t n, const xa_gen_t *g, int32_t lv)
{
    uint32_t e, i;
    for (e = 1; e < 3u; e++) {
        uint32_t age = s->x - s->hx[e], two = e == 2u && !(g->tpl >> 4), rt;
        int32_t amp, y0 = s->u.v.ny[e - 1u], y1 = s->u.v.ny[2];
        if (e == 1u) { rt = xa_dk(g->sdec * 8u, s->ratio); amp = s->g[1] * 3 / 2; }
        else { rt = xa_dk((g->sc & 15u) * 16u + 16u + (s->g[2] > 7000 ? 200u : 0u), s->ratio); amp = s->g[2] * 5 / 4; }
        amp = (int32_t)(mul64(amp, lv) >> 16);
#ifdef XA_DBG
        if (xa_dbg >> (4u + e) & 1u) amp = 0;
#endif
        if (!amp || age * rt >= 65536u) continue;
        for (i = 0; i < n; i++, age++) {
            uint32_t d = age * rt, u, h = (s->x + i) * 0x9E3779B1u, q;
            int32_t z;
            if (d >= 65536u) break;
            h ^= h >> 15; h *= 0x85EBCA77u;
            z = (int32_t)h >> 17;
            u = (65536u - d) >> 8;
            q = u * u >> 4;                             /* (Q12) */
            if (e == 1u) { y0 += (z - y0) * 13 >> 6; z -= y0; }
            else {
                y0 += (z - y0) >> 1; z -= y0;
                if (two) { y1 += (z - y1) >> 1; z -= y1; }
                q = (q >> 6) * (q >> 6) >> 0;           /* (the 4th: Q12) */
            }
            o[i] += (int32_t)(z * (int32_t)q >> 12) * amp >> 15;
        }
        s->u.v.ny[e - 1u] = y0;
        if (two) s->u.v.ny[2] = y1;
    }
}
/* ---- (v3, the owner: "calidad baja en comparacion con las referencias": one song, faithful) REF06: ref06
 * DEFINITIVA itself, its own variables and arithmetic in fixed point at the full rate (the FM-1 has no FPU; MATH's
 * machine has no float), 87 BPM, its notes (lsq bsq ltq), its triggers ('1000' '0121' '00001000', the gate D), its
 * voices: the kick's sweep 3000 / (1 + 1200 A) + 45, the snare's noise less its resonant low pass and its tone, the hat's
 * six squares and noise through its band pass and its high shelf, the lead's phase bits (band-limited: polyBLEP) with
 * their decays and the DC out, the bass's three phases, the XOR of the first, its resonant low pass on the 16th, the
 * pulses, the half sine, atan; the kick's sidechain on lead and bass. Its 48 kHz filters' coefficients set for 44.1 kHz.
 * Not here: its 4 MB space (the part's DLY and REV sends instead), its stereo (the engine's voice is mono) */
#define XQ 8192                                         /* (1.0: Q13) */
static const uint8_t XA_R6L[64] = {10, 10, 10, 10, 17, 10, 10, 15, 15, 8, 8, 13, 13, 6, 6, 5, 5, 5, 5, 5, 17, 10, 10, 15, 15, 8, 8, 13, 13, 18, 17, 10, 10, 10, 10, 10, 17, 10, 10, 15, 15, 8, 8, 13, 13, 6, 6, 5, 5, 5, 5, 5, 17, 8, 8, 10, 10, 10, 10, 10, 10, 10, 10, 10};   /* lsq */
static const uint8_t XA_R6B[64] = {10, 10, 10, 10, 10, 10, 10, 10, 10, 10, 10, 10, 10, 10, 10, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 8, 8, 8, 8, 8, 3, 3, 3, 3, 3, 3, 3, 3, 5, 5, 5, 5, 5, 5, 5, 5, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 8, 8, 8, 8, 8};   /* bsq */
static const uint32_t XA_R6G[2] = {3937446576u, 11578032u};   /* ltq, a bit an 8th */
static const uint32_t XA_R6S[12] = {65536, 69433, 73562, 77936, 82570, 87480, 92682, 98193, 104032, 110218, 116772, 123715};
static uint32_t xa_r6o(uint32_t base, uint32_t n)       /* o(n) = 379 2^(n / 12): its phase a sample, from base = o(0)'s */
{
    return (uint32_t)(umul64(base, XA_R6S[n % 12u]) >> 16) << (n / 12u);
}
/* e(a, b, c)'s line: 1 - min(a b, 1) (Q15), a the age in samples */
#define XE(age, b) xa_r6e(age, (uint32_t)(FS / (b)), (uint32_t)((b) * 32768.0 * 256.0 / FS + 0.5))
static int32_t xa_r6e(uint32_t age, uint32_t lim, uint32_t kq8)
{
    uint32_t d;
    if (age >= lim) return 0;
    d = age * kq8 >> 8;
    return d >= 32768u ? 0 : 32768 - (int32_t)d;
}
static int32_t xa_sqrt15(int32_t u)                     /* sqrt of u (Q15) */
{
    uint32_t v = (uint32_t)u << 15, r = 0, b = 1u << 30;
    while (b > v) b >>= 2;
    while (b) { if (v >= r + b) { v -= r + b; r = (r >> 1) + b; } else r >>= 1; b >>= 2; }
    return (int32_t)r;
}
static int32_t xa_clp(int32_t x)                        /* clp(n) = atan(1.2 n) / 1.2 (Q13) */
{
    int32_t y = x * 4915 >> 12, a = y < 0 ? -y : y, r;
    if (a <= XQ) r = (a * 6434 >> 13) + ((2236 * a >> 13) * (XQ - a) >> 13);   /* (atan a: pi/4 a + 0.273 a (1 - a)) */
    else { int32_t q = (int32_t)(((uint32_t)XQ << 13) / (uint32_t)a); r = 12868 - ((q * 6434 >> 13) + ((2236 * q >> 13) * (XQ - q) >> 13)); }
    r = r * 27307 >> 15;                                /* (/ 1.2) */
    return y < 0 ? -r : r;
}
static int32_t xa_pb(uint32_t t, uint32_t dt)           /* half a polyBLEP (Q13) at t (Q32) from a step, dt a sample's phase */
{
    uint32_t d = dt >> 16, x;
    if (!d) return 0;
    if (t < dt) { x = ((t >> 16) << 13) / d; x = XQ - x; return -(int32_t)(x * x >> 14); }
    if (t > (uint32_t)-dt) { x = (((uint32_t)-t >> 16) << 13) / d; x = XQ - x; return (int32_t)(x * x >> 14); }
    return 0;
}
static int32_t xa_r6sq(uint32_t q, uint32_t dt)         /* (j 2 & 1): its phase's top bit, 0 or 1 (Q13), band-limited */
{
    return (int32_t)(q >> 31) * XQ + xa_pb(q - 0x80000000u, dt) - xa_pb(q, dt);
}
static __attribute__((noinline)) void xa_r06(xa_in_t *s, int32_t *o, uint32_t n)
{
    xa_r6_t *r = &s->u.r6;
    uint32_t rt = xa_rate(XA_R06, s->ratio), i;
    if (!o) { s->tf += rt * n; s->t += s->tf >> 16; s->tf &= 0xFFFFu; s->x += n; return; }
    if (!r->init) { r->A = r->B = r->C = r->F = 1u << 24; r->init = 1; }
    for (i = 0; i < n; i++) {
        uint32_t E, ev, Iq, x = s->x + i, k, inc, j, nb;
        int32_t c, sn, kk, pr, n6, hh, ld, bl, br, ba, v, du;
        s->tf += rt; s->t += s->tf >> 16; s->tf &= 0xFFFFu;
        E = s->t >> 12; Iq = s->t & 4095u;
        /* the triggers: a rising level resets an age (and a phase) */
        {
            uint32_t D = !((s->t >> 11) & 1u), U = (E & 3u) == 0u && D, W = D ? "\0\1\2\1"[E & 3u] : 0u;
            uint32_t V = (E & 7u) == 4u && D, Gt = !(E & 1u) && (XA_R6G[(E >> 6) & 1u] >> ((E >> 1) & 31u) & 1u);
            ev = U | W << 1 | V << 3 | Gt << 4;
            if (U > (r->ev & 1u)) r->A = r->pa = 0;
            if (W > (r->ev >> 1 & 3u)) r->C = 0;
            if (V > (r->ev >> 3 & 1u)) r->B = r->pb = 0;
            if (Gt > (r->ev >> 4 & 1u)) r->F = r->p0 = 0;
            r->ev = (uint8_t)ev;
        }
        /* the noise (c), the kick, the snare */
        { uint32_t h = x * 0x9E3779B1u; h ^= h >> 15; h *= 0x85EBCA77u; h ^= h >> 13; c = (int32_t)h >> 18; }
        r->sx += 892 * (c - r->sx + (4666 * (r->sx - r->sy) >> 12)) >> 12;   /* (f .2, q .5) */
        r->sy += 892 * (r->sx - r->sy) >> 12;
        kk = 0; sn = 0;
        if (r->A < FS / 7u) {                           /* (sin(2 pi a) e(A, 7, .5) 1.2) */
            uint32_t hz = 338688000u / (441u + 12u * r->A) + 45u * 256u;
            kk = (sine_i(r->pa) >> 2) * (xa_sqrt15(XE(r->A, 7.0)) * 39322 >> 15) >> 15;
            r->pa += (uint32_t)(umul64(hz * 380u + (hz * 111u >> 8), (uint32_t)s->ratio) >> 16);
        }
        if (r->B < FS / 5u) {                           /* ((c - x) (e(B,40,3) / 3 + e(B,5,2) min(15 B, 1)^1.5) 2 + sin(2 pi b) e(B,10,2) 1.7) */
            int32_t e40 = XE(r->B, 40.0), e5 = XE(r->B, 5.0), m = r->B >= FS / 15u ? 32768 : (int32_t)(r->B * 15u * 32768u / FS), em;
            uint32_t hz;
            e40 = (e40 * e40 >> 15) * e40 >> 15;
            m = m * xa_sqrt15(m) >> 15;
            em = sdiv3(e40) + ((e5 * e5 >> 15) * m >> 15);
            sn = (c - r->sx) * (em >> 2) >> 12;
            {
                int32_t e50 = XE(r->B, 50.0), e25 = XE(r->B, 25.0), e10 = XE(r->B, 10.0);
                e50 = e50 * e50 >> 15; e50 = (e50 * e50 >> 15) * e50 >> 15;
                hz = (uint32_t)(2000 * e50 + 200 * (e25 * e25 >> 15)) >> 7;   /* (Q8 Hz) */
                hz += 100u * 256u;
                sn += (sine_i(r->pb) >> 2) * ((e10 * e10 >> 15) * 55706 >> 15) >> 15;
                r->pb += (uint32_t)(umul64(hz * 380u + (hz * 111u >> 8), (uint32_t)s->ratio) >> 16);
            }
        }
#ifdef XA_DBG
        if (xa_dbg & 16u) kk = 0;
        if (xa_dbg & 32u) sn = 0;
#endif
        pr = xa_clp(sn + kk);
        /* the hat: six squares (800 540 523 370 304 205: at half those Hz) and c / 5, its band pass and shelf */
        {                                               /* ((n T & 1) - .5: exact, as ref06's: all six meet again every 2 s) */
            static const uint16_t N2[6] = {1600, 1080, 1046, 740, 608, 410};
            for (n6 = -3, k = 0; k < 6u; k++) {
                uint32_t q = r->q6[k] + N2[k];
                if ((q & 0x7FFFFFFFu) >= 88200u) q = (q - 88200u) ^ 0x80000000u;
                r->q6[k] = q; n6 += (int32_t)(q >> 31);
            }
            n6 = n6 * (XQ / 2) + (c * 6554 >> 15);
        }
        r->h1 += 2007 * (n6 - r->h1 + (8490 * (r->h1 - r->h2) >> 12)) >> 12;   /* (f 6880 pi / FS, q .7) */
        r->h2 += 2007 * (r->h1 - r->h2) >> 12;
        r->h3 += 5628 * (n6 - r->h3) >> 12;             /* (f 21000 pi at 48 kHz: its shelf's shape kept closest) */
        k = "\1\1\2\1"[E & 3u];
        {
            int32_t e = k == 1u ? XE(r->C, 5.0) : XE(r->C, 2.5);
            e = e * e >> 15; e = (e * e >> 15) * e >> 15;   /* (^6) */
            hh = (n6 - r->h3 + ((r->h1 - r->h2) * 6554 >> 15)) * (e >> 4) >> 10;   /* (x 2 x e: Q13) */
            hh = hh * (int32_t)(k * 12124u) >> 15;      /* (.37 k) */
        }
#ifdef XA_DBG
        if (xa_dbg & 64u) hh = 0;
#endif
        pr += hh + (hh * 13107 >> 15);                  /* (x 1.4) */
        /* the lead: o(lsq) / 2, its vibrato 1 + sin(9 T) / 80; the bits of its phase, their decays, the DC out */
        inc = xa_r6o(18455699u, XA_R6L[(E >> 1) & 63u]);
        inc = (uint32_t)(umul64(inc, (uint32_t)s->ratio) >> 16);
        inc += (uint32_t)(mul64((int32_t)(inc >> 2), (sine_i(x * 139500u) * 819 >> 16)) >> 13);
        if (r->F < 64u || !(r->F & 7u)) {
            r->e1 = (int32_t)(18063360u / (2205u + r->F));
            r->e2 = (int32_t)(361267200u / (88200u + 15u * r->F));
        }
        hh = (xa_r6sq(r->p0, inc) * r->e1 + xa_r6sq(r->p0 << 1, inc << 1) * r->e2 + (xa_r6sq(r->p0 << 2, inc << 2) * r->e2 >> 1)) >> 13;
        hh = hh * 19661 >> 15;                          /* (x .6) */
        r->p0 += inc;
        r->f1 += 355 * (hh - r->f1) >> 12;              /* (.08 at 48 kHz) */
        ld = hh - r->f1;
        /* the bass: o(bsq) / 16, the two others +-2 % an octave up every other 8th; ((g1 - .75) % 1 256 ^ 153) / 384 */
        nb = XA_R6B[E & 63u];
        inc = (uint32_t)(umul64(xa_r6o(2306962u, nb), (uint32_t)s->ratio) >> 16);
        j = E & 2u ? 2u : 1u;
        if (r->ik != (uint16_t)((Iq >> 4) + 1u)) {      /* (f .7 / (1 + 11 I) at 48 kHz, q .67) */
            r->ik = (uint16_t)((Iq >> 4) + 1u);
            r->fb = (int32_t)(12782182u / (4096u + 11u * Iq));
            r->zb = 2744 + (int32_t)(2744u * 4096u / (uint32_t)(4096 - r->fb));
            r->ib = (int32_t)(16777216u / (4096u + Iq));
        }
        v = (int32_t)(r->p1 >> 8) - (192 << 16);
        v = v < 0 ? -((-v) >> 16) : v >> 16;
        ba = sdiv3((v ^ 153) * 64);                     /* (/ 384: Q13) */
        r->b1 += r->fb * (ba - r->b1 + (r->zb * (r->b1 - r->b2) >> 12)) >> 12;
        r->b2 += r->fb * (r->b1 - r->b2) >> 12;
        r->b3 += 444 * (ba - r->b3) >> 12;              /* (.1) */
        {
            int32_t nw = (int32_t)(Iq * 13107u >> 15), t2 = (int32_t)(r->p2 >> 19) * 2 - XQ, t3 = (int32_t)(r->p3 >> 19) * 2 - XQ;
            t2 = t2 < 0 ? -t2 : t2; t3 = t3 < 0 ? -t3 : t3;
            r->fl += r->fb * ((t2 > nw ? nw : nw - XQ) - r->fl) >> 12;   /* (pw(2, I .2)) */
            r->fr += r->fb * ((t3 > nw ? nw : nw - XQ) - r->fr) >> 12;
        }
        ba = (ba - r->b3 + r->b1) * r->ib >> 12;
        c = (sine_i(r->p1 >> 1) >> 2) - XQ / 2;         /* (sin(g1 pi) - .5) */
        bl = xa_clp(2 * c + ba + ((r->fl * 22938 >> 15) * r->ib >> 12));
        br = xa_clp(2 * c + ba + ((r->fr * 22938 >> 15) * r->ib >> 12));
        r->p1 += inc;
        r->p2 += (uint32_t)(umul64(inc, 64225u) >> 16) * j;   /* (.98) */
        r->p3 += (uint32_t)(umul64(inc, 66847u) >> 16) * j;   /* (1.02) */
        /* the sidechain: min(A^3 64, 1) on lead and bass */
        du = r->A >= FS / 4u ? XQ : (int32_t)(r->A * 4u * XQ / FS);
        du = (du * du >> 13) * du >> 13;
#ifdef XA_DBG
        if (xa_dbg & 2u) ld = 0;
        if (xa_dbg & 1u) bl = br = 0;
        if (xa_dbg & 128u) du = XQ;
#endif
        v = pr + ((ld + ((bl + br) * 3 >> 3)) * du >> 13);   /* (bass .75, the mean of its two sides) */
        o[i] = v + (v >> 1) + (v >> 4);                 /* (Q13 to Q15 x .39: the reference at its peak 3.6, + 3 dB: the part's chain) */
        if (r->A < (1u << 24)) r->A++;
        if (r->B < (1u << 24)) r->B++;
        if (r->C < (1u << 24)) r->C++;
        if (r->F < (1u << 24)) r->F++;
    }
    s->x += n;
}
static void xa_run(xa_in_t *s, int32_t *o, uint32_t n)
{
    if (s->gen == XA_R06) { xa_r06(s, o, n); return; }
    const xa_gen_t *g = &XA_GEN[s->gen % (XA_NG + 1u)];
    uint32_t r = xa_rate(s->gen, s->ratio), t1 = s->t + (uint32_t)((s->tf + r * n) >> 16), i, e, c = MC_CPU() & 1u;
    uint32_t sb, ty, duck = 65536u, sc = g->sc >> 4, m, mq;
    int32_t oq[FVM_BLK / 2u];
    /* the events in [t, t1): each 32nd (the swing: an odd 16th's late) */
    for (e = (s->t >> 11) + 1u; (e << 11) <= t1 + 2048u && e; e++) {
        uint32_t st = e >> 1, te = e << 11, sw = (g->fl & XF_SW16) ? 1100u : (g->fl & XF_SW8) && (st & 2u) ? 1400u : 0u;
        if ((st & 1u) && !(e & 1u)) te += sw;
        if (te < s->t || te >= t1 || (uint8_t)e == s->lastev) continue;
        s->lastev = (uint8_t)e;
        xa_step(s, st, s->x, e & 1u);                   /* (on the block's first sample: 0.7 ms at most early) */
    }
    s->tf = (s->tf + r * n) & 0xFFFFu;
    s->t = t1;
    ty = s->f.ty[xa_sec_at(&s->f, s->t >> 16, &sb)];
    for (i = 0; i < 3u; i++) {                          /* (bass lead pad toward where they go: no clicks) */
        int32_t d = s->gt[i] - s->g[3u + i * (i == 1u ? 0u : 1u)];
        if (i == 1u) continue;
        s->g[3u + i] = (int16_t)(s->g[3u + i] + (d > 2048 ? 2048 : d < -2048 ? -2048 : d));
    }
    if (sc && s->x - s->hx[0] < 22050u) {              /* (the cubic sidechain from the kick: min((t / 250 ms)^3, 1)) */
        uint32_t q = (s->x - s->hx[0]) * 6u;
        q = q > 65535u ? 65535u : q;
        q = (q * q >> 16) * q >> 16;
        duck = 65536u - (65536u - q) * sc / 16u;
    }
    if (!o) { s->x += n; return; }
    if (ty == XS_STATIC || !xa.ready) {                 /* (between songs: the dial's static) */
        for (i = 0; i < n; i++) {
            xa.nz = xa.nz * 1664525 + 1013904223;
            xa.nlp += ((xa.nz >> 17) - xa.nlp) >> 2;
            o[i] = xa.ready ? xa.nlp >> 1 : 0;
        }
        s->x += n;
        return;
    }
    for (i = 0; i < 4u; i++) if (s->x - s->hx[i] > 65535u) s->hx[i] = s->x - 65535u;   /* (an old hit: its age held) */
    m = (n + 1u) / 2u;                                  /* (at half the rate: m steps of two samples; a quarter: mq of four) */
    mq = (n + 3u) / 4u;
    for (i = 0; i < mq; i++) xa_xq[c][i] = (int32_t)(s->x + 4u * i);
    {
        fvm_env_t en;
        fvm_scratch_t *sk = &lofi_work[c].s;
        uint32_t dt = g->tpl >> 4, mt = g->tpl & 1u, e;
        int32_t lv = (s->f.fx == 1u || s->f.fx == 2u) && (s->t >> 16) < 2u ? (int32_t)((s->t >> 1) & 0xFFFFu) + ((s->t >> 16) ? 32768 : 0) : 65536;
        memset(&en, 0, sizeof en);
        for (i = 0; i < m; i++) o[i] = 0;
        for (i = 0; i < mq; i++) oq[i] = 0;
        /* the drums: each element's age and envelope (xa_env), its uniforms */
        en.u[FU_HZ] = (uint32_t)(umul64((uint32_t)g->khz << 18, (uint32_t)s->ratio) >> 16);   /* (Hz x 4: a quarter of the rate) */
        en.u[FU_DF] = (uint32_t)g->ksw << 22;
        en.u[FU_NOTE] = (uint32_t)g->shz * 8u;
        en.arr[FA_X] = (const uint32_t *)xa_xq[c];
        en.arr[FA_T] = (const uint32_t *)xa_tb(c);
        en.arr[FA_TS] = (const uint32_t *)xa_eb[c];
        for (e = 0; e < 2u && dt < 2u; e++) {
            uint32_t lvl = (uint32_t)s->g[e] * 2u * (dt == 1u && !e ? 3u : 4u) / 4u;
            uint32_t rt = xa_dk(e == 0u ? g->kdec * 4u : e == 1u ? g->sdec * 4u : (g->sc & 15u) * 8u + 8u + (s->g[2] > 7000 ? 120u : 0u), s->ratio);
#ifdef XA_DBG
            if (xa_dbg >> (4u + e) & 1u) lvl = 0;
#endif
            if (!lvl || (s->x - s->hx[e]) * rt >= 65536u + 2048u) continue;   /* (silent: not run) */
            en.state = s->u.v.st + XA_ST0[e];
            xa_env(c, s->x - s->hx[e], 4u, rt, lvl, mq, e == 1u ? rt / 3u + 1u : 0u, e == 1u ? lvl : 0u);   /* (the snare's
                                                         * noise X: three times its tone's length) */
            fvm_run(&xa_prg[dt * 2u + e], &en, sk, mq, xa_db[c][1]);
            for (i = 0; i < mq; i++) oq[i] += fvm_sample(FT_FIX, xa_db[c][1][i]);
        }
        /* the music's: the bass and the pad at a quarter of the rate */
        {
            uint32_t fr = s->t & 4095u, kq, q;
            kq = 65536u - 45875u * 4096u / (4096u + 11u * fr);   /* (ref06's per-16th filter: .7 / (1 + 11 I), I the 16th's
                                                         * part gone; at a quarter of the rate 1 - (1 - k)^4) */
            q = kq * (kq >> 16 ? 0u : 1u); q = (kq >> 8) * (kq >> 8) >> 16; q = q * q >> 16;
            en.u[FU_B] = 65536u - (q > 65536u ? 65536u : q);
            if (g->bass == XA_WOB) en.u[FU_B] = en.u[FU_B] * (uint32_t)(sine_i(s->t << 13) + 49152) >> 16;   /* (the wobble) */
        }
        en.u[FU_HZ] = s->fq[0] * 4u; en.u[FU_D] = g->xm;
        en.u[FU_DF] = s->fq[0] * ((s->t >> 13) & 1u ? 8u : 4u);   /* (the other two an octave up every other eighth) */
        en.u[FU_AF] = (uint32_t)((uint32_t)s->g[3] * 2u * (duck >> 4) >> 12);
        en.u[FU_BEAT] = mt ? s->fq[2] * 4u : s->fq[2]; en.u[FU_C] = s->fq[3];   /* (ref03's carrier 4 L: its L a quarter) */
        en.u[FU_CF] = (uint32_t)((uint32_t)s->g[5] * 2u * (duck >> 4) >> 12);
#ifdef XA_DBG
        if (xa_dbg & 1u) en.u[FU_AF] = 0;
        if (xa_dbg & 4u) en.u[FU_CF] = 0;
        if (xa_dbg & 8u) for (i = 0; i < m; i++) o[i] = 0;
#endif
        for (e = 0; e < 3u; e += 2u)
            if (e ? en.u[FU_CF] : en.u[FU_AF]) {
                en.state = s->u.v.st + XA_ST0[3u + e];
                fvm_run(&xa_prg[4u + mt * 3u + e], &en, sk, mq, xa_db[c][1]);
                for (i = 0; i < mq; i++) oq[i] += fvm_sample(FT_FIX, xa_db[c][1][i]);
            }
        /* the lead at half the rate: ref06's octaves of its phase, or ref01's arp and its two echoes */
        {
            uint32_t lv2 = (uint32_t)s->g[4] * 2u * (duck >> 4) >> 12, rtl = mt ? xa_dk(60000u / XA_GEN[s->gen % (XA_NG + 1u)].bpm, s->ratio) : xa_dk(900u, s->ratio), k;
            uint32_t beat = (uint32_t)(umul64(FS * 60u / (uint32_t)clamp(song.g[G_BPM], 20, 300), 65536u) / (uint32_t)s->ratio);
#ifdef XA_DBG
            if (xa_dbg & 2u) lv2 = 0;
#endif
            for (i = 0; i < m; i++) xa_xq[c][i] = (int32_t)(s->x + 2u * i);   /* (x now at half the rate) */
            en.arr[FA_X] = (const uint32_t *)xa_xq[c];
            en.arr[FA_XF] = (const uint32_t *)xa_e2[c];
            for (k = 0; k < (mt ? 3u : 1u) && lv2; k++) {   /* (the note, then its echoes a beat and a half apart) */
                uint32_t xe = s->x - k * (beat * 3u / 2u), j, f = 0, at = 0, lvk = k ? lv2 / (k + 1u) : lv2;
                for (j = 0; j < 4u; j++) {              /* (the last note begun by then) */
                    uint32_t q = (s->u.v.lhi + 4u - j) & 3u;
                    if (s->u.v.lhf[q] && (int32_t)(xe - s->u.v.lhx[q]) >= 0) { f = s->u.v.lhf[q]; at = xe - s->u.v.lhx[q]; break; }
                }
                if (!f || at * rtl >= 65536u + 2048u) continue;
                f = (uint32_t)(umul64(f, (uint32_t)s->ratio) >> 16);
                if (!mt) {                              /* (ref06: its vibrato, sin (T 9) / 80) */
                    f += (uint32_t)(((int32_t)(f >> 8) * (sine_i(s->x * 139u) >> 7)) / 80 >> 0) >> 0;
                    xa_env6(c, at, rtl, lvk, m);
                } else xa_env(c, at, 2u, rtl, lvk, m, 0u, 0u);
                en.u[FU_BEAT] = f / (FS / (mt ? 1u : 2u));   /* (x p: the phase in turns, p its Hz over the rate, x 2) */
                en.state = s->u.v.st + XA_ST0[4] + k;
                fvm_run(&xa_prg[4u + mt * 3u + 1u], &en, sk, m, xa_db[c][1]);
                for (i = 0; i < m; i++) o[i] += fvm_sample(FT_FIX, xa_db[c][1][i]);
            }
        }
        for (i = 0; i < mq; i++) {                      /* (the quarter's to the half's: each step and the midpoint) */
            if (2u * i < m) xa_db[c][0][2u * i] = (uint32_t)((s->yq + oq[i]) >> 1);
            if (2u * i + 1u < m) xa_db[c][0][2u * i + 1u] = (uint32_t)oq[i];
            s->yq = oq[i];
        }
        for (i = 0; i < m; i++) {                       /* (its 1 2 1 smoothing, a step late: the quarter's images around
                                                         * 11 kHz 20 dB further down; the leads' top kept) */
            int32_t h = (int32_t)xa_db[c][0][i];
            o[i] += (s->h2 + 2 * s->h1 + h) >> 2;
            s->h2 = s->h1; s->h1 = h;
        }
        for (i = 0; i < m; i++) {                       /* (back to the rate: each step and the midpoint before it) */
            int32_t y = o[i];
            if (g->fl & XF_CRUSH) y &= ~511;
            xa_db[c][0][i] = (uint32_t)(int32_t)(mul64(y, lv) >> 16);
        }
        for (i = 0; i < m; i++) {
            int32_t y = (int32_t)xa_db[c][0][i];
            if (2u * i < n) o[2u * i] = (s->yp + y) >> 1;
            if (2u * i + 1u < n) o[2u * i + 1u] = y;
            s->yp = y;
        }
        xa_air(s, o, n, g, lv);
    }
    s->x += n;
}

/* ---- the engine: the radio (any voice of the part renders it once a block; a keeper voice holds it while no chop
 * sounds) and the chops */
static int xa_live(const track_t *t) { return (uint32_t)(t - trk) % NTRK == xa.tr; }
static void xa_block(track_t *t)
{
    uint32_t k, any = 0, tr = (uint32_t)(t - trk) % NTRK;
    if (tr != xa.tr) return;
    if (xa.rdue && xa.band)                             /* (no voice rendered it last block: its clock on) */
        xa_run(&xa_in[0], 0, CTL);
    xa.rdue = (uint8_t)(xa.band && xa_in[0].on && !t->p[P_MUTE]);
    for (k = 0; k < NVOICE; k++) any |= t->v[k].active;
    if (xa.rdue && !any) { xa.rkey = 1; trk_note_on(t, XA_KNOTE, 100); xa.rkey = 0; }
}
static uint32_t xa_vi(const track_t *t, const voice_t *v) { return 1u + (uint32_t)(v - t->v) % XA_NV; }
/* a note: which slot, which slice, how many semitones (0xFF: none) */
static uint32_t xa_map(const track_t *t, uint32_t note, uint32_t *slice, uint32_t *nsl, int32_t *semi)
{
    static const int8_t WH[12] = {0, -1, 1, -1, 2, 3, -1, 4, -1, 5, -1, 6};   /* (C's) */
    uint32_t sel = (uint32_t)clamp(t->p[P_E4] - 1, 0, 15), mode = (uint32_t)clamp(t->p[P_E5], 0, 3), w;
    int32_t d;
    *slice = 0; *nsl = 1; *semi = 0;
    if (mode == 3u) { *semi = (int32_t)note - 48; return sel; }
    if (note < 41u || WH[note % 12u] < 0) return 0xFFu;
    d = WH[note % 12u] + (int32_t)(note / 12u) * 7 - (3 + 3 * 7);   /* (whites from F2) */
    w = (uint32_t)d;
    if (!mode) return w < 16u ? w : 0xFFu;
    *nsl = mode == 1u ? 4u : 8u;
    *slice = w % *nsl;
    w = sel + w / *nsl;
    return w < 16u ? w : 0xFFu;
}
static const uint32_t XA_LENT[4] = {16384u, 65536u, 131072u, 262144u};   /* LEN: a beat, 1 2 4 bars (t) */
static xa_in_t xa_gh __attribute__((section(".pool"), aligned(4)));   /* a chop cut by its own voice's next hit: its
                                                         * last 0.7 ms (the choke's fade) */
static void xa_note_on(track_t *t, voice_t *v)
{
    static const uint16_t SR[12] = {0, 3896, 8026, 12400, 17034, 21944, 27146, 32657, 38496, 44682, 51236, 58179};
    uint32_t tr = (uint32_t)(t - trk) % NTRK, sl, nsl, k, slot, len, vi = xa_vi(t, v);
    int32_t semi, r;
    xa_in_t *s = &xa_in[vi];
    const xa_cap_t *c;
    v->ph[0] = v->ph[1] = 0;
    if (s->on && s->slot < 16u) { xa_gh = *s; xa_gh.fade = 1; xa.ghv = (uint8_t)vi; }   /* (retriggered: the one before
                                                         * fades out beside the new one) */
    memset(s, 0, sizeof *s);
    if (xa.rkey && v->note == XA_KNOTE) { s->slot = 0xFEu; return; }   /* (the keeper: the radio's) */
    s->slot = 0xFFu;
    slot = xa_map(t, v->note, &sl, &nsl, &semi);
    if (slot > 15u || !xa_valid(c = xa_cap(tr, slot))) return;
    for (k = 0; k < NVOICE; k++) {                      /* (choke: the same slot playing, out in ~1 ms) */
        xa_in_t *o = &xa_in[xa_vi(t, &t->v[k])];
        if (&t->v[k] != v && t->v[k].active && o->slot == slot && o->on) o->fade = 1;
    }
    semi = clamp(semi + c->pitch, -36, 36);
    for (r = 65536; semi >= 12; semi -= 12) r *= 2;
    for (; semi < 0; semi += 12) r /= 2;
    r += (int32_t)(umul64((uint32_t)r, SR[semi]) >> 16);
    len = XA_LENT[(c->bl >> 3) & 3u];
    xa_at(s, c->bl & 7u, c->dial, c->sid, ((uint32_t)c->bar << 16 | (uint32_t)(c->sv & 15u) << 12) + len / nsl * sl, r);
    s->rem = len / nsl;
    s->slot = (uint8_t)slot;
    s->lvl = (uint16_t)(c->level * 258u * v->vel / 127u);
}
/* a chop's n samples into out: in over its first 0.7 ms, out over 0.7 ms when it goes (GATE let go, its end, a choke) */
static void xa_chop(xa_in_t *s, int gate, int32_t *out, uint32_t n, const vmod_t *m)
{
    int32_t b[CTL];
    uint32_t i, tn = (uint32_t)(umul64(xa_rate(s->gen, s->ratio), n) >> 16), in = !s->x;
    if (!s->on || n > CTL) return;
    if (!gate || s->rem <= tn) s->fade = 1;
    xa_run(s, b, n);
    s->rem = s->rem > tn ? s->rem - tn : 0u;
    for (i = 0; i < n; i++) {
        int32_t g = s->fade ? 32767 * (int32_t)(n - i) / (int32_t)n : in ? 32767 * (int32_t)i / (int32_t)n : 32767;
        out[i] += voice_amp(mulq15(mulq15(b[i], (int32_t)s->lvl), g), m, i);
    }
    if (s->fade) s->on = 0;
}
static void xa_render(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    int32_t b[CTL];
    uint32_t i, vi = xa_vi(t, v);
    xa_in_t *s = &xa_in[vi];
    if (!xa_live(t) || n > CTL) return;
    if (xa.rdue && n == CTL) {                          /* the radio, once a block, in the first voice whole */
        xa.rdue = 0;
        int32_t pk = 0;
        xa_run(&xa_in[0], b, n);
        for (i = 0; i < n; i++) { out[i] += (b[i] * (VOICE_FS >> 6)) >> 9; pk = b[i] > pk ? b[i] : -b[i] > pk ? -b[i] : pk; }
        if (!(xa_in[0].x & 1023u)) xa.wi++;            /* (the screen: the peak of each 23 ms) */
        if (pk >> 8 > xa.wav[xa.wi & 31u] || !(xa_in[0].x & 1023u)) xa.wav[xa.wi & 31u] = (int8_t)(pk >> 8 > 127 ? 127 : pk >> 8);
        if (xa.tune) {                                  /* (tuning: the static over it) */
            xa.tune--;
            for (i = 0; i < n; i++) {
                xa.nz = xa.nz * 1664525 + 1013904223;
                out[i] += (xa.nz >> 19) * (int32_t)xa.tune / 16;
            }
        }
    }
    if (xa.ghv == vi) { xa_chop(&xa_gh, 0, out, n, m); xa.ghv = 0; }
    if (s->slot > 15u || !s->on) return;
    if (s->fade) { xa_chop(s, 0, out, n, m); return; }
    xa_chop(s, v->gate || t->p[P_E3], out, n, m);       /* (GATE: let go, out; ONE-SHOT: to its end) */
}
static int xa_done(track_t *t, voice_t *v)
{
    const xa_in_t *s = &xa_in[xa_vi(t, v)];
    if (s->slot == 0xFEu) return !xa_live(t) || !xa.band || !xa_in[0].on;
    return !s->on || s->slot > 15u;
}
static int32_t xa_keys(const track_t *t, uint32_t k) { (void)t; return (int32_t)(41u + k); }   /* (F2 .. G4: a kit's keys) */

/* ---- the keys: OCT+ held + a white captures, OCT- held + a white erases (seq.c key_on through clay.c clay_kb) */
static void xa_capture(uint32_t tr, uint32_t k)
{
    xa_cap_t *c = xa_cap(tr, k);
    const xa_in_t *s = &xa_in[0];
    const track_t *t = &trk[tr];
    if (!xa.band || !s->on || tr != xa.tr) return;
    c->dial = s->dial; c->sid = s->sid;
    c->bar = (uint8_t)(s->t >> 16); c->sv = (uint8_t)((s->t >> 12) & 15u);
    if (!(t->p[P_E2] & 1u) && t->p[P_E2] < 1) c->sv &= 12u;   /* (a beat's capture from its beat) */
    c->bl = (uint8_t)(0x80u | s->band | (uint32_t)clamp(t->p[P_E2], 0, 3) << 3 | (uint32_t)clamp(t->p[P_E5], 0, 3) << 5);
    if (t->p[P_E2]) c->sv &= 0u;                        /* (a bar's from its downbeat) */
    c->pitch = 0; c->level = 110;
    xa_cap_seal(c);
}
static int xa_kb(uint32_t k, track_t *t, int op)
{
    uint32_t tr = song.sel % NTRK;
    if (t != &trk[tr] || t->eng_req != ENGI_ALIEN || song.grid || k >= 27u) return 0;
    if (!op) { if (xa.took[k]) { xa.took[k] = 0; kb_on[k] = 0; return 1; } return 0; }
    if (!al_octh) {
        uint32_t o = (fm1_in.buttons >> al_ob[0] & 1u) | (fm1_in.buttons >> al_ob[1] & 1u) << 1;
        if (o == 1u || o == 2u) al_octh = (uint8_t)o;
    }
    if (!al_octh || key_black(k)) return 0;
    al_octu = 1;
    xa.took[k] = 1; kb_on[k] = 1;
    if (al_octh == 2u) xa_capture(tr, key_place(k));
    else memset(xa_cap(tr, key_place(k)), 0, sizeof(xa_cap_t));
    return 1;
}

/* the radio's EPOCH (each RADIO ON its songs new): kept with the settings (settings_persist.c: favorites.form's last 4
 * bytes, FORM's stars, retired with it), written once a power-on (settings_poll, xa.epw) */
static uint32_t xa_epoch(void) { return xa.ep; }
static void xa_epoch_up(uint32_t save) { xa.ep++; xa.epw = (uint8_t)(xa.epw | save); }
/* ---- the main loop's (engines.c math_poll_ws): the templates compiled once, the station tuned, the CHOP page */
static __attribute__((noinline)) void xa_poll(gq_work_t *w)
{
    uint32_t tr, k, f = 0xFFu;
    for (tr = 0; tr < NTRK; tr++) if (trk[tr].eng_req == ENGI_ALIEN && trk[tr].engine == ENGI_ALIEN) { f = tr; break; }
    if (f == 0xFFu) { xa.tr = 0xFFu; return; }
    if (!xa.ready) {
        uint32_t at = 0;
        for (k = 0; k < XA_NT; k++) {
            const char *tx = str_nth(XA_TPL, k);
            uint32_t n = 0;
            while (tx[n]) n++;
            if (fvm_compile(&w->cc, FVM_FULL(&w->pg), tx, n, 0) || w->pg.p.nstate > xa_stn(XA_TE(k)) || at + w->pg.p.n > NELEM(xa_ins)) return;
            MATH_PUBLISH_LOCK();
            memcpy(xa_ins + at, w->pg.ins, w->pg.p.n * sizeof xa_ins[0]);
            xa_prg[k] = w->pg.p; xa_prg[k].ins = xa_ins + at; xa_prg[k].cap = (uint8_t)w->pg.p.n;
            MATH_PUBLISH_UNLOCK();
            at += w->pg.p.n;
        }
        xa.ready = 1;
    }
    {
        track_t *t = &trk[f];
        int32_t dial = t->p[P_E0] + 128, band = clamp(t->p[P_E1], 0, 7);
        xa_cap_t *c = xa_cap(f, (uint32_t)clamp(t->p[P_E4] - 1, 0, 15));
        if (f != xa.tr || dial != xa.dial || band != xa.band || !xa_in[0].on) {   /* (tuned: a song in its middle, as a
                                                         * radio found: a station's song and bar drawn by its seed) */
            uint32_t sd = xa_seed((uint32_t)band, (uint32_t)dial), so;
            xa_form_t fm;
            if (band && (!xa.band || !xa.boot)) {         /* (RADIO ON, the first since the power-on: the EPOCH one up,
                                                         * the songs new; written with the settings once a power-on) */
                xa_epoch_up(!xa.boot);
                xa.boot = 1;
            }
            so = xa_h(sd ^ xa_h(xa_epoch() * 0x9E3779B1u + (uint32_t)dial));
            xa_form(&fm, sd, so, XA_GEN[xa_genre((uint32_t)band, (uint32_t)dial)].bpm);
            MATH_PUBLISH_LOCK();
            xa.tr = (uint8_t)f; xa.dial = (int16_t)dial; xa.band = (int16_t)band;
            if (band) xa_at(&xa_in[0], (uint32_t)band, (uint32_t)dial, so, xa_genre((uint32_t)band, (uint32_t)dial) == XA_R06 ? 0u : (xa_h(so) % (fm.bars / 2u + 1u)) << 16, 65536);
            else xa_in[0].on = 0;
            xa.tune = band && xa_in[0].gen != XA_R06 ? 24u : 0u;
            MATH_PUBLISH_UNLOCK();
        }
        if (t->p[P_E4] != xa.psl) {                     /* (another slot: its SLICES PITCH LEVEL on the knobs) */
            xa.psl = (uint8_t)t->p[P_E4];
            if (xa_valid(c)) { t->p[P_E5] = (int16_t)(c->bl >> 5 & 3u); t->p[P_E6] = c->pitch; t->p[P_E7] = c->level; }
        } else if (xa_valid(c) && (t->p[P_E5] != xa.pk[0] || t->p[P_E6] != xa.pk[1] || t->p[P_E7] != xa.pk[2])) {
            c->bl = (uint8_t)((c->bl & 0x9Fu) | (uint32_t)clamp(t->p[P_E5], 0, 3) << 5);
            c->pitch = (int8_t)clamp(t->p[P_E6], -24, 24); c->level = (uint8_t)clamp(t->p[P_E7], 0, 127);
            xa_cap_seal(c);
        }
        xa.pk[0] = t->p[P_E5]; xa.pk[1] = t->p[P_E6]; xa.pk[2] = t->p[P_E7];
        for (k = 0, xa.play = 0; k < NVOICE; k++) {
            const xa_in_t *s = &xa_in[xa_vi(t, &t->v[k])];
            if (t->v[k].active && s->on && s->slot < 16u) xa.play |= (uint16_t)(1u << s->slot);
        }
    }
}

static const char *const XA_N_LEN[] = {"BEAT", "1 BAR", "2 BAR", "4 BAR", 0};
static const char *const XA_N_MODE[] = {"GATE", "1SHOT", 0};
static const char *const XA_N_SL[] = {"1", "4", "8", "PITCH", 0};
static const preset_t XA_PRESETS[] = {
    {"ALIEN", {0, 1, 1, 1, 1, 0, 0, 110}, {0, 0, 127, 10}, 0, TAG(FX), FX(0, 0, 20, 30)},
};
static const engine_t ENG_ALIEN = {
    .poly = XA_NV,                                      /* (the keeper and three chops) */
    .sampled = 1,
    .ownenv = 1,
    .whole = 1,
    .name = "ALIEN",
    .page_title = {"RADIO", "CHOP"},
    .edit = {
        {"DIAL", F_INT, -128, 127, 0, 0},
        {"BAND", F_ENUM, 0, 7, 1, (const char *const *)XA_BNAME},
        {"LEN", F_ENUM, 0, 3, 1, XA_N_LEN},
        {"MODE", F_ENUM, 0, 1, 1, XA_N_MODE},
        {"SLOT", F_INT, 1, 16, 1, 0},
        {"SLICES", F_ENUM, 0, 3, 0, XA_N_SL},
        {"PITCH", F_INT_ST, -24, 24, 0, 0},
        {"LEVEL", F_PCT, 0, 127, 110, 0},
    },
    .presets = XA_PRESETS,
    .npresets = NELEM(XA_PRESETS),
    .note_on = xa_note_on,
    .render = xa_render,
    .block = xa_block,
    .done = xa_done,
    .keys = xa_keys,
    .knob = {P_E0, P_E1, P_E2, P_E4},
};
