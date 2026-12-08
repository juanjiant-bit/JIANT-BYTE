/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Juan Ignacio Antonucci (Juan Jiant) */
/* (v1.4a1, the owner's design; v1.4a2, the owner: "a radio of songs made by formulas, through as many states as it can")
 * ALIEN, engine 18 (FUNC's number; FUNC and DRUM-F retired into it): one continuous dial, a radio. Each dial position is
 * a STATION and a station plays SONGS: a style of 28 (ambient .. dub .. techno .. jazz .. folk .. field radio, a ring:
 * neighbours related, far ones apart), a tempo, a key and mode (or the part's SCALE: SCALE FOLLOW), three functional
 * progressions (verse, chorus, bridge: the bridge to the dominant, the chorus home), a form (intro, verses, choruses, a
 * bridge or a break, builds, drops, an outro, phrases of 4 and 8 bars), an arrangement that builds and drops, a groove of
 * its genre (GEN's drum maps and bass archetypes, gen_tables.c: the one song knowledge, alien_comp.c), a melody of motifs
 * (call and response, sequenced on the chords, half and full cadences) played or SUNG (a formant singer: a glottal pulse,
 * five formants, the language's syllables, vibrato, scoops) or a DJ / announcer TALKING (prosody, a broadcast's band).
 * The timbres are formulas: WAVE's formulas drawn into the part's table (alien_comp.c al_tables), a MATH bank formula (a
 * hybrid) playing the texture / lead (the part's MATH slot, compiled on the main loop). When a song ends the station plays
 * its next one (the station's songs: its seed and a count).
 *
 * The keys: the 16 whites are CAPTURES, played as samples: a capture is the station's whole state (128 B, al_gen_t)
 * AND where in the song it was taken (section, bar): pressed, it starts there from a clean state (every voice, phase,
 * envelope and draw from the genome and the position: the same sound every press); released, it CHOKES: 3 ms to
 * silence, its FX sends and the FX returns too (the owner: "silence in the sends is part of its sound"), the FX lines
 * cleared in slices on the main loop (fx_choke). Hold a white + turn DIAL = tune, release = capture (an empty white:
 * tapped, the station captured where it is). SHIFT + white clears one. The blacks: SEEK< SEEK> BLEED CORRUPT FREEZE
 * EVOLVE (the station's next song) KEEP UNDO BIAS< BIAS> SHIFT.
 *
 * Where it runs: composing (al_gen), the derived tables (al_rx_prep), the formula's compile: the main loop (al_poll);
 * the audio plays a song from its genome: a step's events from tables, voices, the singer (al_song). Memory: the parts'
 * states (al_rt, 6 x ~170 B) and two RECEIVERS (al_rx: the songs' voices; two ALIEN parts sound at once, a third waits) */

#define AL_SZ __attribute__((noinline, minsize))     /* (the step's and the main loop's work: small, not fast) */
#define AL_VER 6u                                       /* the generator's version (al_gen_t ver; 2: v1.4b1's, read: its
                                                         * fl2 byte then a tape's wobble, cleared; 3: v1.4b3's; both read
                                                         * as 4 with its capture bytes 0, al_v4; v1.4.3: 5, the design's
                                                         * composition features (AL_V5): a v4 capture plays as it did;
                                                         * v1.4.9: 6 (AL_V6), a groove that repeats, the chords over G3,
                                                         * the kick in the key: a v5 capture plays as it did) */
#define AL_V5(g) ((g)->ver >= 5u)
#define AL_V6(g) ((g)->ver >= 6u)
#define AL_USED 0xA5u
#define AL_NCAP 16u
#define AL_NRX 2u                                       /* receivers: ALIEN parts sounding at once */
enum { AK_MUSIC, AK_VOICE, AK_NOISE, AK_DRONE, AK_VOXMUS, AK_DRNVOX, AK_N };   /* song, talk, field radio, ambient, a sung
                                                         * song, ambient with a voice */
#define AK_VOX(k) ((k) == AK_VOICE || (k) == AK_VOXMUS || (k) == AK_DRNVOX)
/* the station's MOD sources and destinations (its own, beside the part's matrix) */
enum { AS_LFO, AS_TRI, AS_RND, AS_ENV, AS_STEP, AS_N };
enum { AD_CUT, AD_PITCH, AD_LEVEL, AD_TIMBRE, AD_PAN, AD_REV, AD_DLY, AD_CORR, AD_N };
/* LAYER bits: what of the station applies on the part */
enum { AL_LSND = 1, AL_LFX = 2, AL_LMOD = 4, AL_LMOT = 8, AL_LSTP = 16 };
/* a section: its type, bars (2 4 8 16), its variant */
enum { SE_INTRO, SE_VERSE, SE_PRE, SE_CHORUS, SE_BRIDGE, SE_BREAK, SE_BUILD, SE_DROP, SE_SOLO, SE_OUTRO, SE_N };
#define SE_T(b) ((b) & 15u)
#define SE_BARS(b) (2u << (((b) >> 4) & 3u))
#define SE_V(b) ((b) >> 6)
/* the song's flags (al_gen_t fl) */
#define AF_NODRUM 1u
#define AL_EXT(g) ((g)->fl2 & (F2_CHOPS | F2_EUCLID | F2_DMOD))   /* (v1.4.7) the ports' stations: extended chords */
#define AL_PAD(g) (AL_EXT(g) && (0x303u >> ((g)->comp & 15u) & 1u))   /* .. and with HOLD SWELL DRONE SPARSE: long far pads */
#define AF_HALF 2u                                      /* the drums in half time (a step an eighth) */
#define AF_SW8 4u                                       /* swung eighths (jazz) */
#define AF_PUMP 8u                                      /* the kick ducks the rest */
#define AF_WOB 16u                                      /* tape wobble */
#define AF_FORM 32u                                     /* the formula leads (chip, IDM, noise) */
#define AF_HEAVY 64u                                    /* driven */
#define AF_BED 128u                                     /* (TALK) the song a bed under the voice */
#define F2_CHOIR 1u                                     /* a choir: the chorus's pad, the answers */
#define F2_GABBER 2u                                    /* the kick distorted (gabber, hardcore) */
#define F2_DMOD 4u                                      /* the chords a drone, slowly moving (walks on the table, filter, beating) */
#define F2_CHOPS 8u                                     /* vocal chops: the singer stuttered, glitched */
#define F2_DRIFT 16u                                    /* the tempo drifting */
#define F2_EUCLID 32u                                   /* the percussion on euclid rhythms */
#define F2_CRUSH 64u                                    /* bit and rate crush swept */
#define F2_MONK 128u                                    /* a chant: the choir low, on the root and fifth */
enum { MO_NONE, MO_AMB, MO_HARD, MO_GLITCH, MO_CHOIR };   /* a section's MOMENT: the station's character turned */
typedef struct {                 /* a station's song, 128 B: a capture as stored (project 'A' 'L') */
    uint32_t seed;               /* 0: the station's seed */
    uint8_t dial, ver, kind, sty;    /* 4: the dial (0..255), AL_VER, AK_*, the style */
    uint8_t wild, ctp, cst, layer;   /* 8: WEIRD it was made with; (v4) TRANSP (int8 -24..24), START (bars << 4) | the
                                  * step it was taken on; LAYER's bits at capture */
    uint8_t csp, sum, used, songn;   /* 12: (v4) SPEED (int4 -3..3: x1/2 .. x2) | the odd bar it was taken on << 7, the
                                  * checksum (bytes 16..127, ver), AL_USED, the song's number */
    uint8_t bpm, swing, root, mode;  /* 16: tempo, swing (0..60 % of a step), the key (CHR: its own), AL_MD's mode */
    uint8_t nsec, cbars, fl, energy; /* 20: sections, bars a chord (0: half a bar), AF_*, the song's energy 0..7 | its
                                  * MOMENTS << 3 (MO_ bits: the sections that turn ambient, hard, glitch, choral) */
    uint8_t form[12];            /* 24: the sections (SE_T | bars << 4 | variant << 6) */
    uint8_t prn[3];              /* 36: the progressions' lengths (verse chorus bridge) */
    uint8_t prog[3][4];          /* 39: chords: degree | quality << 3 (AL_QS) | alteration << 6 (1 MAJ 2 DOM 3 FLAT) */
    uint8_t drum[2], kit, dens;  /* 51: the grooves (verse, chorus: GEN's maps or ALIEN's own), the kit, density */
    uint8_t fill, ghost, hat, perc;  /* 55: the fill, ghost notes, the hats' accents | GLITCH << 1 (0..7), the percussion
                                  * lanes kept | the hats' and percussion's own cycle << 3 (polymeter: 0 the bar's) */
    uint8_t bass[2], blo, bgate; /* 59: the bass's archetypes (verse, chorus), its lowest note, gate */
    uint8_t comp, meter, arp, arate;     /* 63: the chords' play, the bar's steps (0: 16; 14 7/8, 20 5/4, 22 11/8, 12),
                                  * the arp (0xFF none), its rate */
    uint8_t mel, mreg, mgate, mvar;  /* 67: the melody's way, register, gate, variation */
    uint8_t mrh[2][4];           /* 71: the motifs' rhythms, 32 steps (A the verse's, B the hook) */
    uint8_t mct[2][4];           /* 79: their contours, 8 values of 4 bits (signed: chord tones up / down) */
    uint8_t tim[4];              /* 87: timbres (WAVE's formulas): bass chords lead arp */
    uint8_t tpos[4];             /* 91: each one's position (its A) */
    uint8_t fa, fb, op, sh;      /* 95: the formula voice: bank formulas A B, the hybrid's way, its shift */
    uint8_t lang[6];             /* 99: language profile, mutation (WORLD), F1 / F2 shift, quirks, rate */
    uint8_t vox, csnd;           /* 105: the voice: bit 0 female, 1 sings verses, 2 sings choruses, 3 DJ, 4 rap; (v4) its
                                  * SEND: BUS << 5 (OFF CHO DLY REV, as DRUM-W's) | AMOUNT 0..31 */
    uint8_t cut, res, cbd, fl2;  /* 107: the station's tone; (v4) BEND (int8 -24..24 inverted: 64 - its knob, over a
                                  * step); F2_* (choir, gabber kick, drone modulation ..) */
    uint8_t snd[3];              /* 111: REV DLY CHO sends */
    uint8_t mod[3][2];           /* 114: MOD routes: src | dst << 3, amount (int8) */
    uint8_t mdst, mot[4];        /* 120: a motion lane: its destination (0xFF none), 8 values of 4 bits */
    uint8_t phr[2], pos;         /* 125: the lyrics' seed; where the capture starts (section << 4 | bar) */
} al_gen_t;
_Static_assert(sizeof(al_gen_t) == 128u, "a capture is 128 B");
_Static_assert(AL_NCAP * sizeof(al_gen_t) <= sizeof comb_buf[0], "the captures in the part's COMB line");

/* ---- a receiver: one song playing (its clock, its voices, the singer) */
typedef struct {                 /* a pitched voice: a wavetable through a low-pass */
    uint32_t ph, inc, tinc;      /* phase, increment, glide's target */
    int32_t env, ic1, ic2;       /* envelope Q24, the filter's state */
    uint32_t gate;               /* samples held left */
    uint8_t stage, vel, note, slide;
} al_pv_t;
typedef struct {                 /* the chords: four oscillators, one envelope */
    uint32_t ph[4], inc[4];
    int32_t env, ic1, ic2;
    uint32_t gate;
    uint8_t stage, vel, n, rsv;
} al_cv_t;
typedef struct {                 /* a drum */
    uint32_t ph, inc;
    int32_t env, env2, z1, z2;
    uint16_t age, wt;            /* .. (v1.4.7) wt: a ghost's samples late (off the grid) */
    uint8_t on, vel;
} al_dv_t;
enum { ADV_KICK, ADV_SNARE, ADV_CLAP, ADV_HAT, ADV_PERC, ADV_CRASH, ADV_N };
typedef struct {                 /* the singer: a glottal pulse, five formants (state-variable filters), frication */
    uint32_t gph, ginc;
    int32_t lo[5], bp[5], flo, fbp, y1, tz;
    int16_t fq[5], fd[5], ffq, ffd;   /* the formants' coefficients (Q15: 2 sin(pi F / FS), damping B / F) */
    int16_t F[5], B[5];          /* the formants now (Hz), glided to the targets */
    int16_t av, aa, af, tav, taa, taf;   /* voicing, aspiration, frication (Q15) and their targets */
    int16_t ff, fbw;             /* the frication's band (Hz) */
    int16_t p16, pt16;           /* the pitch now and its target (1/16 semitone) */
    uint8_t seq[4], sd[4], ns, cur, ty, vow;   /* the syllable's phonemes and their lengths (blocks), which now */
    uint16_t tleft, age, vb;     /* blocks of this phoneme left, of the note, the vibrato's phase */
    uint8_t mode, sylk, open, stress;   /* 0 off, 1 sings, 2 talks; the syllable's count in the phrase */
    uint16_t talkn, gap;         /* the talk's phrase number, the pause left (blocks) */
    int16_t base16, decl;        /* the talk's pitch and its fall */
    uint32_t nz;
} al_sg_t;
typedef struct {
    /* the clock */
    uint32_t frac, inc;          /* the step's fraction (Q24), a sample's */
    uint32_t sw;                 /* the odd steps' swing (Q24) */
    uint16_t stp, bar;           /* the step in the bar (0..15), the bar in the section */
    uint8_t sec, fired, on, ended;   /* the section; the step's events fired; playing; the song over */
    uint8_t occ[SE_N];           /* how many times each section type has played (variation) */
    /* the harmony: the part's scale (or the song's mode), the chord now */
    uint8_t lad[12], ln, lroot, follow;
    uint16_t cmask, smask;       /* the chord's tones, the scale's (pitch classes) */
    uint8_t croot, cv[4], ci;    /* its root (pc), the voiced chord (MIDI), its index */
    /* derived from the genome (al_rx_prep, the main loop) */
    uint8_t dl[2][8][8];         /* the grooves: 8 lanes, 16 levels (nibbles) */
    uint8_t bp[2][32];           /* the bass's archetypes, two bars (note | flag << 4) */
    int8_t ao[8];                /* the arp's order */
    uint8_t an, agate;
    uint16_t cfig[2];            /* the chords' figures (bit a step) */
    uint8_t cgate, rsv;          /* .. (v14h) rsv: a capture started within a bar (al_step_ev: its bar's roles, its unit) */
    /* the melody of this unit (two bars) */
    uint8_t mn, mi, mon[16], mnt[16], mln[16];   /* notes: onset step (0..31), MIDI, length (steps) */
    uint8_t mlast;               /* the last unit's last note */
    int8_t vsh;                  /* the singer's octave over the melody */
    uint16_t unit;               /* the unit's number in the section */
    /* the voices */
    al_dv_t dv[ADV_N];
    al_pv_t bass, lead, arp;
    al_cv_t ch;
    al_sg_t sg;
    int32_t lvl, fade;           /* the song's level, the fade (Q15) */
    uint8_t chop, fst, rsv3[2];  /* (v1.4.7, the owner: "cut like a sampler") this bar chopped: its notes cut short, a
                                  * millisecond's fade, the formula voice gated on the eighths; (v1.4.9) fst: the start's
                                  * first step to come (its chord struck, its pads already in, the downbeat's kick) */
    uint32_t nz, steps;          /* noise, steps played since the start */
    int32_t sic1, sic2, tic1, tic2;   /* the station's tone filter; the TALK bed's */
    int32_t dc;                  /* the output's DC (a one-pole high-pass: a choke steps nothing) */
    uint8_t lay;                 /* the roles playing this bar (AR_*) */
    uint8_t tr;                  /* the part it plays (0xFF none) */
    uint8_t tex, texn;           /* the formula voice on, its note */
    uint16_t tun;                /* tuning: blocks of it left */
    uint8_t mom, gl, rq, rpn, dens, stk;    /* the section's moment, the glitch now, lanes hit again at the half step, a repeat's left */
    uint8_t rps, rpl, crc, cr;   /* the repeat's start, its length; the crush's count, its amount */
    int32_t crh;                 /* .. the sample held */
    uint32_t kage;               /* (v14h) samples since the kick (the long-note rule) */
    uint32_t bage;               /* (v14h) samples since the start (BEND over a step) */
    int32_t cg;                  /* (v14i) the cuts' gain (Q15) */
    uint8_t cut;                 /* .. a cut's steps left */
    int8_t tpa;                  /* .. the semitones the voices sound at (TRANSP, BEND, CHROM) */
    uint8_t klift, vf;           /* (v1.4.3, AL_V5) the key lifted (semitones, in lroot), the bar's features (AV_*) */
    int32_t chp;                 /* .. the chords' high-pass */
    struct { uint32_t ph, ph2, inc; int32_t benv, wenv, w1, w2; uint16_t dly, bv; int32_t sx, sy, sen, sei, sc; } sn2;   /* ..
                                                         * (v1.4.7) the SNAP law's low-pass, its envelope, tone, tone level */
    uint32_t mph[6];             /* (v1.4.7) the hats' six squares (METAL) */
    int32_t mh[3];               /* .. their band's state, the high-pass's */   /* the snare's body (two modes, a
                                                         * pitch drop) and wires (a band of noise the body drives) */
    int32_t sv;                  /* (v1.4.9) the band's static (Q15): up at once while a station is on its way, down over
                                  * ~70 ms under the new one */
} al_rx_t;
typedef struct {                 /* (v1.4b2) a receiver's CHOIR: four glottal pulses through three shared formants (the .bss's,
                                  * out of the receivers: the pool's room) */
    uint32_t ph[4], inc[4];
    int32_t lo[3], bp[3], env, tenv, y1, lp, lp2;
    uint32_t vph;                /* (v14d) the vibrato's phase */
    int16_t F[3];
    uint8_t vow, n;
} al_ch_t;
enum { AR_KICK = 1, AR_SNARE = 2, AR_HAT = 4, AR_PERC = 8, AR_BASS = 16, AR_CHORD = 32, AR_LEAD = 64, AR_ARP = 128 };
typedef struct {                 /* a part's ALIEN state (the pool's, zeroed at boot) */
    al_gen_t g;                  /* the station playing (the dial's, or a capture's copy) */
    volatile uint8_t start;      /* the main loop: a program ready to start (1 the radio, 2 a capture) */
    uint8_t init, sel, hold, turned, shift, fx, rx;   /* sel: the capture playing (0xFF the dial's); hold: 1 + the white held;
                                                         * rx: its receiver + 1 */
    uint8_t gver, kw, air, airn, cap, choke, evn, ev[4], tun, smp;   /* smp: the captures played (a sampler: the radio quiet
                                                         * until the dial turns) */   /* cap: a capture sounding; choke: its choke's state */
    uint16_t pid, want, zap;     /* the formula program's id; the one wanted; the steps at the last zap (DRIFT) */
    int16_t mv[AD_N];            /* the MOD and motion on each destination this block (Q15) */
    int32_t env;                 /* the station's envelope (Q15) */
    uint32_t knobs, rsteps;      /* .. the dial and knobs the station was made with; the radio's steps when a capture took over */
    uint8_t es, ksn, ks[4], ain; /* (v14h) es: the capture the CAP EDIT knobs edit (0xFF none); the keys held (the last
                                  * one sounds: mono); ain: the radio's own note going on */
    volatile uint8_t sq, sqn;    /* a step's note: 1 it holds the capture, 2 let go (al_block); sqn: one come (note + 1) */
    int8_t kt, pv[5], lv[5];     /* CHROM's semitones; the CAP EDIT knobs as last seen (al_csync); as the capture playing
                                  * took them (its step's locks then: a lock is a trig's, as a sampler's) */
    uint32_t p0, s0;             /* the transport's place at the capture's start, its step then (it runs from there) */
    uint8_t roff, pre, rsv2[2];  /* (v1.4.2) roff: RADIO OFF as last seen (al_poll); pre: an empty white held with the radio
                                  * OFF (the dial's station from its start, a preview) */
} al_rt_t;
static al_rt_t al_rt[NTRK] __attribute__((section(".pool"), aligned(4)));
static al_rx_t al_rx0;                                  /* (one in the .bss, one in the pool: the room each has) */
static al_rx_t al_rx1 __attribute__((section(".pool"), aligned(4)));
static al_rx_t *const AL_RXP[AL_NRX] = {&al_rx0, &al_rx1};
#define al_rx(i) (*AL_RXP[(i) % AL_NRX])
static al_ch_t al_chs[AL_NRX];
#define AL_CH(x) (al_chs[(x) != AL_RXP[0]])             /* (a receiver's choir) */
/* (v1.4.9, the owner: "it doesn't start fast; the start always has a silence") the next receiver, built whole on the main
 * loop (al_rx_build: the song's tables, its place, its first bar) and taken by the audio at a block's start (al_take): the
 * old one faded (3 ms) into the band's static (a station) or to silence (a capture, its choke), the new one in the same
 * block. Was: the old one choked, then a main-loop pass more (a UI frame, 15 .. 100 ms of silence) to build the new one */
typedef struct {
    al_rx_t x;
    uint32_t s0, p0;             /* (a capture's: the step it starts on, the transport's place then) */
    uint16_t want;               /* the program it was built for (al_rt_t want: a station turned past, not taken) */
    uint8_t tr, cap;             /* the part; 1 a capture (its choke, no static) */
    volatile uint8_t st;         /* 0 free (the main loop's), 2 ready (the audio's to take), 3 given up (free next pass) */
    uint8_t kind, age, rsv;      /* r->start's (given back when given up); passes waited */
} al_stg_t;
static al_stg_t al_stg __attribute__((section(".pool"), aligned(4)));
/* the composer and the derived tables (alien_comp.c, after gen.c: GEN's tables), through pointers it defines: a build
 * of the sound alone (a host test's, tests/hostsim.c) has none, its ALIEN parts silent */
static void (*const al_gen_f)(al_gen_t *g, uint32_t kd, uint32_t songn);   /* (kd: al_dkn's) */
static void (*const al_prep_f)(al_rx_t *x, const al_gen_t *g, uint32_t tr);
static void (*const al_fx_f)(const al_gen_t *g, uint32_t tr, uint32_t wr);   /* (v1.4.7) the song's FX (alien_comp.c al_fx) */
static const char *(*const al_sty_f)(uint32_t s);
static const char *al_sty_name(uint32_t s) { return al_sty_f ? al_sty_f(s) : ""; }

static const char *const AL_KIND_N[AK_N] = {"SONG", "TALK", "FIELD", "AMBIENT", "SUNG SONG", "AMBIENT VOICE"};
static const uint16_t AL_KIND_C[AK_N] = {0xFE60u, 0xF8B6u, 0xA514u, 0x3E7Fu, 0xFB2Fu, 0x9C9Fu};   /* (the panel's colours) */
static const char *const AL_SEC_N[SE_N] = {"INTRO", "VERSE", "PRE", "CHORUS", "BRIDGE", "BREAK", "BUILD", "DROP", "SOLO", "OUTRO"};
/* (v1.4b2, the owner's knobs) RADIO: DIAL CLIMATE (calm .. brutal) WEIRD (normal .. alien) VOICES (never .. choirs);
 * SIGNAL: WORLD (earthly .. invented) DRIFT (stays on the song .. zaps on its own) DENSITY (instruments at once) SPACE
 * (dry .. huge). STATIC has no knob: it comes and goes as a radio's does (al_render). Each shows a word (params.c) */
static const char *const AL_WORDS[7][5] = {
    {"CALMO", "CALMO", "TENSO", "TENSO", "BRUTAL"}, {"NORMAL", "RARO", "RARO", "EXTRANO", "ALIEN"},
    {"NUNCA", "POCAS", "ALGUNAS", "MUCHAS", "COROS"}, {"TIERRA", "TIERRA", "MEZCLA", "OTRO", "ALIEN"},
    {"FIJA", "SIGUE", "SIGUE", "VAGA", "SALTA"}, {"ESCASA", "FINA", "LLENA", "LLENA", "DENSA"},
    {"SECO", "SALA", "SALON", "SALON", "ENORME"}};   /* (the owner's: Spanish, ASCII) */
static const char *al_word(uint32_t k, int32_t v) { return AL_WORDS[(k - 1u) % 7u][(uint32_t)clamp(v, 0, 127) * 5u / 128u]; }

/* ---- hashes: every draw of the song a hash of the seed and the place (no state: a capture plays the same each time) */
static uint32_t al_h(uint32_t x) { x ^= x >> 16; x *= 0x7FEB352Du; x ^= x >> 15; x *= 0x846CA68Bu; return x ^ (x >> 16); }
static uint32_t al_r(uint32_t *s) { *s = *s * 1664525u + 1013904223u; return al_h(*s); }
static uint32_t al_n(uint32_t *s, uint32_t n) { return n ? al_r(s) % n : 0u; }
static uint32_t al_hh(uint32_t a, uint32_t b, uint32_t c) { return al_h(a ^ al_h(b * 0x9E3779B9u ^ c * 0x85EBCA77u)); }
static uint8_t al_sum(const al_gen_t *g)
{
    const uint8_t *b = (const uint8_t *)g;
    uint32_t k, s = g->ver;
    for (k = 16; k < sizeof *g; k++) s = s * 31u + b[k];
    return (uint8_t)((s ^ s >> 8 ^ s >> 16) | 1u);
}
static int al_valid(const al_gen_t *g) { return g->used == AL_USED && g->ver - 2u <= AL_VER - 2u && g->kind < AK_N && g->sum == al_sum(g); }
static void al_v4(al_gen_t *g)                          /* (v14h) a v2 / v3 capture read as v4: its new bytes 0 (as it played) */
{
    if (g->ver == 2u) g->fl2 = 0;                       /* (v1.4b1's: no extras) */
    g->ctp = g->cst = g->csp = g->csnd = g->cbd = 0;
    g->ver = 4u; g->sum = al_sum(g);                    /* (v1.4.3: 4, not 5: as it played, none of 5's features) */
}
/* the kind at dial d (the panel's strip, SEEK: cheap): CLIMATE c (calm: ambient and field radio more; brutal: songs),
 * VOICES v (never: no voice; up: sung songs and talk more, then nearly every one) */
static uint32_t al_kind_at(uint32_t d, uint32_t c, uint32_t v)
{
    uint32_t W[AK_N], r, k, sum = 0, vv = v < 8u ? 0u : v;
    W[AK_MUSIC] = 48u + c / 4u; W[AK_VOICE] = 10u * vv / 64u; W[AK_NOISE] = 6u + (c > 96u ? (c - 96u) / 2u : 0u);
    W[AK_DRONE] = c < 64u ? 10u + (64u - c) : 6u; W[AK_VOXMUS] = 17u * vv * vv / 4096u; W[AK_DRNVOX] = c < 64u ? 5u * vv / 64u : 0u;
    for (k = 0; k < AK_N; k++) sum += W[k];
    r = al_h(d * 2654435761u ^ 0xA11Eu) % sum;
    for (k = 0; k + 1u < AK_N && r >= W[k]; k++) r -= W[k];
    return k;
}
/* ---- the modes (the song's own key, with SCALE CHR) and the chords' qualities (degrees of a stack, -1 none) */
static const uint8_t AL_MD[9][7] = {{0, 2, 4, 5, 7, 9, 11}, {0, 2, 3, 5, 7, 9, 10}, {0, 1, 3, 5, 7, 8, 10}, {0, 2, 4, 6, 7, 9, 11},
                                    {0, 2, 4, 5, 7, 9, 10}, {0, 2, 3, 5, 7, 8, 10}, {0, 1, 3, 5, 6, 8, 10}, {0, 2, 3, 5, 7, 8, 11},
                                    {0, 2, 3, 5, 7, 9, 11}};
static const char *const AL_MD_N[9] = {"MAJ", "DOR", "PHRY", "LYD", "MIX", "MIN", "LOC", "HARM", "MEL"};
static const int8_t AL_QS[10][4] = {{0, 2, 4, -1}, {0, 2, 4, 6}, {0, 2, 4, 8}, {0, 2, 4, 8}, {0, 1, 4, -1}, {0, 3, 4, -1},
                                   {0, 2, 4, 5}, {0, 2, 4, 10}, {0, 2, 6, 8}, {0, 3, 6, 8}};   /* TRI 7 9 ADD9 SUS2 SUS4 6 11;
                                                         * (v1.4.7) the ports' far pads: 9 (no fifth), 9SUS4 */
static const char *const NN12[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};

/* ---- the phonemes: formant targets after Klatt (1980), Stevens (1998), Quilis (Spanish), Hillenbrand et al. (1995),
 * adult male, as JIANT's VOICE words had them (v0.9.8 .. 1.2, the owner's ears): F1 F2 F3 (Hz), the class, voicing,
 * frication (a plosive's burst), its band (/50 Hz) and bandwidth (/50 Hz), length (ms: a plosive's closure), the
 * formants' bandwidth x /16 */
enum { PC_SIL, PC_VOW, PC_GLI, PC_LIQ, PC_TAP, PC_TRL, PC_NAS, PC_PLO, PC_FRI, PC_ASP, PC_AFF };
enum { P_SIL, P_A, P_E, P_I, P_O, P_U, P_UJ, P_IH, P_EH, P_AE, P_AA, P_AO, P_UH, P_AH, P_ER, P_AX, P_Y, P_W, P_L, P_RT,
       P_RR, P_RA, P_M, P_N, P_NY, P_NG, P_NM, P_P, P_T, P_K, P_B, P_D, P_G, P_F, P_S, P_SH, P_H, P_X, P_TH, P_V, P_Z,
       P_ZH, P_DH, P_CH, P_TS, P_J, P_N_ };
typedef struct { uint16_t f1, f2, f3; uint8_t cls, av, af, ff, fbw, dur, bwm; } al_ph_t;
static const al_ph_t AL_PH[P_N_] = {
    {0, 0, 0, PC_SIL, 0, 0, 0, 0, 50, 16},
    {810, 1350, 2550, PC_VOW, 255, 0, 0, 0, 0, 16}, {510, 1880, 2600, PC_VOW, 255, 0, 0, 0, 0, 16},
    {300, 2250, 3000, PC_VOW, 255, 0, 0, 0, 0, 16}, {540, 940, 2500, PC_VOW, 255, 0, 0, 0, 0, 16},
    {330, 800, 2300, PC_VOW, 255, 0, 0, 0, 0, 16}, {350, 1250, 2350, PC_VOW, 255, 0, 0, 0, 0, 16},
    {420, 2000, 2600, PC_VOW, 255, 0, 0, 0, 0, 16}, {610, 1820, 2620, PC_VOW, 255, 0, 0, 0, 0, 16},
    {700, 1750, 2500, PC_VOW, 255, 0, 0, 0, 0, 16}, {780, 1150, 2500, PC_VOW, 255, 0, 0, 0, 0, 16},
    {610, 900, 2500, PC_VOW, 255, 0, 0, 0, 0, 16}, {450, 1050, 2250, PC_VOW, 255, 0, 0, 0, 0, 16},
    {680, 1250, 2500, PC_VOW, 255, 0, 0, 0, 0, 16}, {480, 1350, 1650, PC_VOW, 255, 0, 0, 0, 0, 16},
    {500, 1450, 2450, PC_VOW, 240, 0, 0, 0, 0, 16},
    {270, 2200, 3000, PC_GLI, 245, 0, 0, 0, 40, 16}, {300, 650, 2250, PC_GLI, 245, 0, 0, 0, 40, 16},
    {360, 1100, 2700, PC_LIQ, 190, 0, 0, 0, 45, 20}, {400, 1600, 2450, PC_TAP, 255, 0, 0, 0, 26, 16},
    {400, 1600, 2450, PC_TRL, 255, 0, 0, 0, 90, 16}, {400, 1100, 1650, PC_LIQ, 200, 0, 0, 0, 70, 18},
    {250, 900, 2200, PC_NAS, 130, 0, 0, 0, 50, 40}, {250, 1750, 2600, PC_NAS, 130, 0, 0, 0, 45, 40},
    {250, 2200, 2900, PC_NAS, 130, 0, 0, 0, 50, 40}, {270, 2200, 2700, PC_NAS, 130, 0, 0, 0, 45, 40},
    {280, 1400, 2500, PC_NAS, 140, 0, 0, 0, 60, 40},
    {250, 900, 2200, PC_PLO, 0, 150, 30, 60, 55, 16}, {250, 1750, 2700, PC_PLO, 0, 230, 86, 32, 50, 16},
    {250, 1950, 2500, PC_PLO, 0, 230, 46, 16, 55, 16}, {250, 900, 2200, PC_PLO, 90, 80, 30, 60, 40, 16},
    {250, 1750, 2700, PC_PLO, 90, 140, 86, 32, 35, 16}, {250, 1950, 2500, PC_PLO, 90, 140, 46, 16, 40, 16},
    {300, 1000, 2300, PC_FRI, 0, 50, 140, 80, 80, 16}, {300, 1650, 2700, PC_FRI, 0, 78, 116, 32, 85, 16},
    {300, 1900, 2500, PC_FRI, 0, 217, 54, 12, 90, 16}, {0, 0, 0, PC_ASP, 0, 150, 0, 0, 60, 16},
    {300, 1300, 2400, PC_FRI, 0, 84, 32, 16, 75, 16}, {300, 1400, 2600, PC_FRI, 0, 34, 130, 90, 70, 16},
    {300, 1000, 2300, PC_FRI, 180, 34, 140, 80, 60, 16}, {300, 1650, 2700, PC_FRI, 180, 60, 116, 32, 70, 16},
    {300, 1900, 2500, PC_FRI, 180, 170, 54, 12, 70, 16}, {300, 1400, 2600, PC_FRI, 190, 20, 130, 90, 50, 16},
    {250, 1900, 2500, PC_AFF, 0, 0, 0, 0, 45, 16}, {250, 1750, 2700, PC_AFF, 0, 0, 0, 0, 40, 16},
    {250, 1900, 2500, PC_AFF, 50, 0, 0, 0, 35, 16}};
/* their letters for the panel's lyric line */
static const char *const AL_PHL[P_N_] = {" ", "a", "e", "i", "o", "u", "u", "i", "e", "ae", "a", "o", "u", "a", "er", "e",
                                        "y", "w", "l", "r", "rr", "r", "m", "n", "ny", "ng", "n", "p", "t", "k", "b", "d",
                                        "g", "f", "s", "sh", "h", "j", "th", "v", "z", "zh", "dh", "ch", "ts", "dj"};
/* the earthly-like languages: vowels, onsets, codas, second consonants (clusters), shapes % (CV CVC V CCV), the
 * aspiration after a voiceless stop (ms), quirks (1 tones, 2 long vowels, 4 prenasalised) */
typedef struct { uint8_t v[7], c[16], cd[5], cl[3], sh[4], vot, q; char nm[9]; } al_lang_t;
static const al_lang_t AL_LANG[8] = {
    {{P_A, P_E, P_I, P_O, P_U, P_A, P_E}, {P_P, P_T, P_K, P_B, P_D, P_G, P_M, P_N, P_NY, P_L, P_RT, P_S, P_F, P_X, P_CH, P_Y},
     {P_N, P_S, P_L, P_RT, P_N}, {P_RT, P_L, P_RT}, {62, 26, 7, 5}, 6, 0, "SPANISH"},
    {{P_A, P_I, P_UJ, P_E, P_O, P_A, P_O}, {P_K, P_S, P_T, P_N, P_H, P_M, P_Y, P_RT, P_W, P_G, P_Z, P_D, P_B, P_SH, P_CH, P_TS},
     {P_N, P_N, P_N, P_N, P_N}, {0, 0, 0}, {80, 6, 14, 0}, 20, 2, "JAPANESE"},
    {{P_A, P_E, P_I, P_O, P_U, P_UJ, P_A}, {P_P, P_T, P_K, P_B, P_D, P_G, P_M, P_N, P_L, P_RR, P_S, P_Z, P_SH, P_ZH, P_X, P_V},
     {P_K, P_T, P_S, P_L, P_X}, {P_RT, P_L, P_V}, {46, 32, 4, 18}, 10, 0, "SLAVIC"},
    {{P_A, P_I, P_U, P_A, P_AA, P_I, P_A}, {P_B, P_T, P_TH, P_DH, P_D, P_K, P_H, P_X, P_SH, P_S, P_Z, P_F, P_M, P_N, P_L, P_RR},
     {P_B, P_D, P_K, P_M, P_L}, {0, 0, 0}, {48, 46, 6, 0}, 15, 2, "ARABIC"},
    {{P_A, P_AA, P_I, P_U, P_E, P_O, P_AX}, {P_P, P_T, P_K, P_B, P_D, P_G, P_M, P_N, P_L, P_RT, P_S, P_SH, P_H, P_CH, P_J, P_V},
     {P_N, P_M, P_L, P_RT, P_N}, {P_RT, P_Y, P_V}, {58, 34, 4, 4}, 25, 0, "HINDI"},
    {{P_A, P_AX, P_I, P_U, P_O, P_UJ, P_A}, {P_P, P_T, P_K, P_M, P_N, P_F, P_H, P_X, P_S, P_SH, P_TS, P_CH, P_L, P_Y, P_W, P_RA},
     {P_N, P_NG, P_N, P_NG, P_N}, {0, 0, 0}, {58, 36, 6, 0}, 30, 1, "MANDARIN"},
    {{P_A, P_E, P_I, P_O, P_U, P_A, P_I}, {P_P, P_T, P_K, P_B, P_D, P_G, P_M, P_N, P_NY, P_L, P_RT, P_S, P_SH, P_CH, P_J, P_W},
     {0, 0, 0, 0, 0}, {0, 0, 0}, {86, 0, 10, 4}, 8, 4, "SWAHILI"},
    {{P_A, P_E, P_I, P_O, P_U, P_AE, P_IH}, {P_P, P_T, P_K, P_H, P_M, P_N, P_L, P_RT, P_S, P_V, P_Y, P_D, P_T, P_K, P_L, P_M},
     {P_N, P_T, P_S, P_L, P_RT}, {0, 0, 0}, {50, 42, 8, 0}, 10, 2, "FINNISH"}};
/* a syllable of the station's language (onset, second onset, vowel, coda: P_*), from a hash: the same place, the same
 * syllable (a chorus's lyric the same each time). WORLD: the inventories mixed, phonemes from anywhere */
static AL_SZ void al_syl(const al_gen_t *g, uint32_t h, uint8_t *o)
{
    const al_lang_t *L = &AL_LANG[g->lang[0] & 7u];
    uint32_t w = g->lang[1], r = h % 100u, shape = 0, k;
    h = al_h(h);
    for (k = 0; k < 4u && r >= L->sh[k]; k++) r -= L->sh[k];
    shape = k < 4u ? k : 0u;
    o[0] = o[1] = o[3] = 0;
    o[2] = L->v[h % 7u];
    if (shape != 2u) o[0] = L->c[(h >> 3) % 16u];
    if (shape == 3u && L->cl[0]) { o[1] = L->cl[(h >> 8) % 3u]; if (!(AL_PH[o[0]].cls == PC_PLO || AL_PH[o[0]].cls == PC_FRI)) o[1] = 0; }
    if ((L->q & 4u) && o[0] && (h >> 12) % 5u == 0u && AL_PH[o[0]].cls == PC_PLO && AL_PH[o[0]].av) {   /* (mb nd ng) */
        o[1] = o[0]; o[0] = AL_PH[o[1]].f2 < 1200u ? P_M : AL_PH[o[1]].f2 < 1900u ? P_N : P_NG;
    }
    if (shape == 1u && L->cd[0]) o[3] = L->cd[(h >> 16) % 5u];
    if (w > 16u && (h >> 20) % 128u < w) {               /* WORLD: another world's phonemes */
        uint32_t x = al_h(h ^ g->seed);
        if (x & 1u) o[0] = (uint8_t)(P_Y + (x >> 3) % (P_J - P_Y + 1u));
        if (x & 2u) o[2] = (uint8_t)(P_A + (x >> 9) % 15u);
        if ((x & 12u) == 12u) o[3] = (uint8_t)(P_M + (x >> 13) % 4u);
        if (o[1] && AL_PH[o[0]].cls != PC_PLO && AL_PH[o[0]].cls != PC_FRI) o[1] = 0;
    }
}

/* ---- the harmony: the ladder (the part's scale, or the song's mode with CHR), a chord's tones as pitch classes */
static uint32_t scale_mask(const track_t *t);
static void al_ladder(al_rx_t *x, const track_t *t, const al_gen_t *g)
{
    uint32_t m = t ? scale_mask(t) & 0xFFFu : 0u, k, n = 0;
    x->follow = (uint8_t)(m && m != 0xFFFu);
    if (x->follow) {
        for (k = 0; k < 12u; k++) if (m >> k & 1u) x->lad[n++] = (uint8_t)k;
        x->lroot = (uint8_t)clamp(t->p[P_ROOT], 0, 11);
    } else {
        for (k = 0; k < 7u; k++) x->lad[k] = AL_MD[g->mode % 9u][k];
        n = 7; x->lroot = (uint8_t)(g->root % 12u);
    }
    x->ln = (uint8_t)n; x->klift = 0;
}
static uint32_t al_pcd(const al_rx_t *x, int32_t d)     /* degree d's pitch class */
{
    int32_t n = x->ln, i = ((d % n) + n) % n;
    return (x->lad[i] + x->lroot) % 12u;
}
/* the progression a section plays (0 verse, 1 chorus, 2 bridge) */
static uint32_t al_sec_prog(uint32_t t)
{
    return t == SE_CHORUS || t == SE_DROP || t == SE_OUTRO ? 1u : t == SE_BRIDGE || t == SE_BREAK || t == SE_BUILD || t == SE_SOLO ? 2u : 0u;
}
/* the chord at (section, bar, step): its tones and the scale around it (an altered chord's tones in it) */
static AL_SZ void al_chord(al_rx_t *x, const al_gen_t *g, uint32_t sec, uint32_t bar, uint32_t stp)
{
    uint32_t t = SE_T(g->form[sec % 12u]), p = al_sec_prog(t);
    uint32_t n = g->prn[p] ? g->prn[p] : 1u, cb = g->cbars, ci, c, dr, q, al, k, m = 0, s = 0, bars = SE_BARS(g->form[sec % 12u]);
    ci = cb ? (bar / cb) % n : (bar * 2u + (stp >= 8u)) % n;
    c = g->prog[p][ci % 4u];
    if ((t == SE_BRIDGE || t == SE_BUILD || t == SE_PRE) && bar + 1u >= bars && (cb <= 1u || stp >= 8u))
        c = 4u | 1u << 6;                               /* (the bridge's and the build's last: the dominant, major) */
    if (t == SE_OUTRO && bar + 1u >= bars) c = 0;       /* (the song ends home) */
    dr = c & 7u; q = (c >> 3) & 7u; al = c >> 6;
    if (!x->ln) return;
    if (AL_EXT(g) && q < 2u && !al) q = 8u + ((al_hh(g->seed, sec * 64u + bar, 0x95u) & 3u) == 0u);   /* (v1.4.7, the owner:
                                                         * "long far pads, 7ths, 9ths, sus") a triad or a 7th: the 9th
                                                         * chord (its fifth out: four voices), a quarter of them suspended */
    for (k = 0; k < (uint32_t)x->ln; k++) s |= 1u << ((x->lad[k] + x->lroot) % 12u);
    for (k = 0; k < 4u; k++) if (AL_QS[q][k] >= 0) m |= 1u << al_pcd(x, (int32_t)dr + AL_QS[q][k]);
    x->croot = (uint8_t)al_pcd(x, (int32_t)dr);
    if (al && !x->follow) {                             /* (the song's own key: the alteration heard) */
        uint32_t r = x->croot;
        if (al == 3u) { r = (r + 11u) % 12u; m = 0; }   /* (a flat side's chord: bIII bVI bVII, major) */
        m &= ~(1u << (r + 3u) % 12u);
        m |= 1u << r | 1u << (r + 4u) % 12u | 1u << (r + 7u) % 12u;
        if (al == 2u) m |= 1u << (r + 10u) % 12u;
        s = (s & ~(1u << (r + 3u) % 12u) & ~(1u << (r + 11u) % 12u)) | m;
        x->croot = (uint8_t)r;
    }
    x->cmask = (uint16_t)m; x->smask = (uint16_t)s; x->ci = (uint8_t)ci;
}
static int32_t al_near(int32_t n, uint32_t mask, int32_t dir)   /* the nearest note of mask from n (dir: 0 either, +1 up) */
{
    int32_t k;
    if (!mask) return n;
    for (k = 0; k < 12; k++) {
        if (dir >= 0 && (mask >> (uint32_t)((n + k + 120) % 12) & 1u)) return n + k;
        if (dir <= 0 && (mask >> (uint32_t)((n - k + 120) % 12) & 1u)) return n - k;
    }
    return n;
}
static int32_t al_step_in(int32_t n, uint32_t mask, int32_t k)   /* k notes of mask up (or down) from n */
{
    for (; k > 0; k--) n = al_near(n + 1, mask, 1);
    for (; k < 0; k++) n = al_near(n - 1, mask, -1);
    return n;
}
static AL_SZ void al_voice_chord(al_rx_t *x, int32_t lo)      /* the chord voiced near the last (the least motion), its
                                                         * lowest note lo or over (v1.4.9, AL_V6: G3, no mud under it) */
{
    uint32_t k, n = 0;
    int32_t c = 0, v[4] = {0, 0, 0, 0};
    for (k = 0; k < 4u; k++) c += x->cv[k] ? x->cv[k] : 63;
    c /= 4;
    for (k = 0; k < 12u && n < 4u; k++)
        if (x->cmask >> ((x->croot + k) % 12u) & 1u) {
            int32_t pc = (int32_t)((x->croot + k) % 12u), best = 60, bd = 99, j;
            for (j = 0; j < 4; j++) {
                int32_t cand = 48 + pc + 12 * j, ref = x->cv[n] ? x->cv[n] : c, d = cand > ref ? cand - ref : ref - cand;
                if (cand < lo || cand > 77) continue;
                if (d < bd) { bd = d; best = cand; }
            }
            v[n++] = best;
        }
    for (k = 0; k < 4u; k++) x->cv[k] = (uint8_t)(k < n ? v[k] : 0);
}

/* ---- the song's arrangement: the roles a section's bar plays, its energy */
enum { ML_NONE, ML_VOCAL, ML_HOOK, ML_RIFF, ML_SPARSE, ML_JAZZ, ML_CHIP };
static const uint8_t AL_SEC_E[SE_N] = {2, 4, 5, 6, 3, 1, 5, 7, 5, 3};
static uint32_t al_energy(const al_gen_t *g, uint32_t t) { return (uint32_t)clamp((int32_t)AL_SEC_E[t % SE_N] + (int32_t)(g->energy & 7u) - 4, 0, 7); }
/* a section's moment (its variant's bit 1 and the station's MOMENTS): the station turned ambient, hard, glitch, choral */
static AL_SZ uint32_t al_moment(const al_gen_t *g, uint32_t sec)
{
    uint32_t m = g->energy >> 3 & 15u, b = g->form[sec % 12u], k, n = 0, h;
    if (!m || !(SE_V(b) & 2u) || SE_T(b) == SE_OUTRO) return MO_NONE;
    for (k = 0; k < 4u; k++) n += m >> k & 1u;
    h = al_hh(g->seed, sec, 77u) % n;
    for (k = 0; k < 4u; k++) if (m >> k & 1u && !h--) return k + 1u;
    return MO_NONE;
}
/* (v1.4.3, AL_VER 5) the design's composition features (5.3 .. 5.7), the radio's and so ALIEN WRITE's (it transcribes the
 * player), each from the station and the place (no state: a capture the same each press); a v4 capture none */
enum { AV_AGAIN = 1, AV_ANSWER = 2, AV_PAD = 4, AV_CUT = 8 };
static AL_SZ uint32_t al_nth(const al_gen_t *g, uint32_t sec)   /* how many of sec's kind came before it */
{
    uint32_t k, n = 0;
    for (k = 0; k < sec && k < 12u; k++) n += SE_T(g->form[k]) == SE_T(g->form[sec % 12u]);
    return n;
}
/* 5.6: a chorus (a drop) come again: the arp in (DENSITY drops the percussion first), the lead an octave up, a ghost more */
static uint32_t al_again(const al_gen_t *g, uint32_t sec)
{
    uint32_t t = SE_T(g->form[sec % 12u]);
    return AL_V5(g) && (t == SE_CHORUS || t == SE_DROP) && al_nth(g, sec) ? AV_AGAIN : 0u;
}
/* 5.4: call and response: the melody's answers (its odd units) on the arp's voice, in the verses, bridges and solos (half
 * the stations with a melody of motifs, by the seed) */
static uint32_t al_answers(const al_gen_t *g)
{
    return AL_V5(g) && g->mel != ML_NONE && g->mel != ML_RIFF && (al_hh(g->seed, 0xCA11u, 1u) & 1u) ? AV_ANSWER : 0u;
}
/* 5.3: the last chorus a whole step up, the outro after it too (pop, synth pop, disco, chip, folk: half their songs by the
 * seed; three kinds of section at most besides the intro and the outro: ALIEN WRITE keeps the lift in a fourth) */
static AL_SZ uint32_t al_lift(const al_gen_t *g, uint32_t sec)
{
    uint32_t k, t, last = 99u, n = 0, kinds = 0;
    if (!AL_V5(g) || g->sty >= 32u || !(0x21000070u >> g->sty & 1u) || !(al_hh(g->seed, 0x11F7u, 3u) & 1u)) return 0;
    for (k = 0; k < g->nsec && k < 12u; k++) {
        t = SE_T(g->form[k]);
        if (t != SE_INTRO && t != SE_OUTRO) kinds |= 1u << t;
        if (t == SE_CHORUS) { last = k; n++; }
    }
    t = SE_T(g->form[sec % 12u]);
    return n >= 2u && __builtin_popcount(kinds) <= 3 && (sec == last || (sec > last && t == SE_OUTRO)) ? 2u : 0u;
}
static AL_SZ uint32_t al_layers_(const al_gen_t *g, uint32_t sec, uint32_t bar)
{
    uint32_t b = g->form[sec % 12u], t = SE_T(b), bars = SE_BARS(b), v = SE_V(b), m, club = g->comp == 2u || g->comp == 4u || g->comp == 11u;
    const uint32_t DR = AR_KICK | AR_SNARE | AR_HAT | AR_PERC;
    switch (t) {
    case SE_INTRO:
        if (g->fl & AF_NODRUM) m = AR_CHORD | (bar * 2u >= bars ? AR_ARP | AR_BASS : 0u);
        else if (club || v & 1u) m = AR_KICK | AR_HAT | (bar * 2u >= bars ? AR_PERC | AR_BASS : 0u);
        else m = AR_CHORD | AR_HAT | (bar * 2u >= bars ? AR_KICK | AR_BASS : 0u);
        break;
    case SE_VERSE: m = DR | AR_BASS | AR_CHORD | AR_LEAD; if (v & 1u) m &= ~(uint32_t)AR_PERC; break;
    case SE_PRE: m = AR_SNARE | AR_HAT | AR_BASS | AR_CHORD | AR_ARP | AR_LEAD | (bar + 1u < bars ? AR_KICK : 0u); break;
    case SE_CHORUS: case SE_DROP: m = 0xFFu; break;
    case SE_BRIDGE: m = AR_HAT | AR_BASS | AR_CHORD | AR_LEAD | AR_ARP | (v & 1u ? AR_KICK | AR_SNARE : 0u); break;
    case SE_BREAK: m = AR_CHORD | AR_ARP | (bar * 2u >= bars ? AR_LEAD : 0u); break;
    case SE_BUILD: m = AR_SNARE | AR_HAT | AR_CHORD | AR_ARP | (bar * 2u < bars ? AR_KICK : 0u); break;
    case SE_SOLO: m = DR | AR_BASS | AR_CHORD | AR_LEAD; break;
    default:                                            /* the outro: the lead goes, then the drums thin, the end */
        m = bar * 2u < bars ? DR | AR_BASS | AR_CHORD | AR_ARP : bar + 2u < bars ? AR_KICK | AR_HAT | AR_CHORD : AR_CHORD;
        break;
    }
    switch (al_moment(g, sec)) {                        /* (the moment: the arrangement its) */
    case MO_AMB: return AR_CHORD | (g->arp != 0xFFu ? AR_ARP : 0u) | (bar * 2u >= bars && g->mel ? AR_LEAD : 0u);
    case MO_HARD: return DR | AR_BASS | AR_CHORD | (g->mel ? AR_LEAD : 0u);
    case MO_GLITCH: return DR | AR_BASS | (g->arp != 0xFFu ? AR_ARP : AR_CHORD) | (g->mel ? AR_LEAD : 0u);
    case MO_CHOIR: m = AR_HAT | AR_BASS | AR_CHORD | AR_LEAD; break;
    default: break;
    }
    if (g->fl & AF_NODRUM) m &= ~DR;
    if (g->mel == ML_NONE) m &= ~(uint32_t)AR_LEAD;
    if (g->arp == 0xFFu) m &= ~(uint32_t)AR_ARP;
    return m;
}

/* DENSITY: how many at once (the arp, the percussion, the chords, the hats .. go first; the kick last) */
static AL_SZ uint32_t al_layers(const al_gen_t *g, uint32_t sec, uint32_t bar, uint32_t dens)
{
    static const uint8_t GO[8] = {AR_ARP, AR_PERC, AR_CHORD, AR_HAT, AR_SNARE, AR_LEAD, AR_BASS, AR_KICK};
    uint32_t m = al_layers_(g, sec, bar), n = (uint32_t)__builtin_popcount(m), max = 2u + dens * 6u / 112u, v = al_again(g, sec), k;
    for (k = v; k < 8u + v && n > max; k++) if (m & GO[k & 7u]) { m &= ~(uint32_t)GO[k & 7u]; n--; }   /* (5.6 come again:
                                                         * the arp last) */
    return m;
}

/* ---- the melody: a unit of two bars (the motif, its answer), its notes worked out at the unit's start */
static int8_t al_nib(const uint8_t *c, uint32_t i) { int32_t v = (c[(i >> 1) & 3u] >> ((i & 1u) * 4u)) & 15; return (int8_t)(v >= 8 ? v - 16 : v); }
static AL_SZ void al_unit(al_rx_t *x, const al_gen_t *g, uint32_t sec, uint32_t unit)
{
    uint32_t b = g->form[sec % 12u], t = SE_T(b), bars = SE_BARS(b), nu = bars / 2u, M, rh, i, n = 0, resp, last, occ;
    int32_t center, strong[16], prev = 0, pst = 0, pcv = 0;
    x->mn = 0; x->mi = 0; x->unit = (uint16_t)unit;
    if (!(al_layers(g, sec, unit * 2u, x->dens) & AR_LEAD) && !(al_layers(g, sec, unit * 2u + 1u, x->dens) & AR_LEAD)) return;
    M = t == SE_CHORUS || t == SE_DROP || t == SE_OUTRO || (t == SE_INTRO && g->mel == ML_HOOK);
    rh = (uint32_t)g->mrh[M][0] | (uint32_t)g->mrh[M][1] << 8 | (uint32_t)g->mrh[M][2] << 16 | (uint32_t)g->mrh[M][3] << 24;
    resp = unit & 1u; last = unit + 1u >= nu; occ = x->occ[t % SE_N];
    if (g->mel == ML_RIFF) rh = (rh & 0xFFFFu) | (rh & 0xFFFFu) << 16;   /* (a riff: one bar, again) */
    if (resp) {                                         /* the answer: its first bar the call's, then a cadence: a note or
                                                         * two and a long one */
        uint32_t c2 = rh >> 16 & 0x00FFu, k, lastp = 16u;
        if (!c2) c2 = 1u;
        for (k = 0; k < 8u; k++) if (c2 >> k & 1u) lastp = 16u + k;
        rh = (rh & 0xFFFFu) | (c2 & ((1u << (lastp - 16u + 1u)) - 1u) & 0x0F1u) << 16 | 1u << lastp;
    }
    if (t == SE_INTRO || t == SE_OUTRO || t == SE_BREAK) rh &= 0x01010101u * 0x11u;   /* (sparse there) */
    if (g->mel == ML_SPARSE) rh &= 0x01010101u | (rh & 0x10001000u);
    center = 57 + (int32_t)g->mreg + (M ? 3 : 0) + (t == SE_BRIDGE ? 2 : 0) + (t == SE_SOLO ? 5 : 0);
    if (g->mel == ML_RIFF) center -= 12;
    if (al_again(g, sec)) center += 12;                 /* (5.6) */
    for (i = 0; i < 32u && n < 16u; i++) {
        uint32_t len = 1, k, bar = unit * 2u + i / 16u, st;
        int32_t c, note;
        if (!(rh >> i & 1u)) continue;
        for (k = i + 1u; k < 32u && !(rh >> k & 1u); k++) len++;
        al_chord(x, g, sec, bar, i & 15u);
        c = al_nib(g->mct[M], n % 8u + (t == SE_BRIDGE ? 3u : 0u));
        if (t == SE_BRIDGE) c = -c;                     /* (the bridge: the verse's shape turned over) */
        st = (i & 3u) == 0u || len >= 4u || n == 0u;
        if (g->mel == ML_RIFF) note = al_step_in(al_near(center, 1u << x->croot | (x->cmask & (1u << (x->croot + 7u) % 12u)), 0), x->cmask, (int32_t)((uint32_t)c & 1u) * 2);
        else if (g->mel == ML_CHIP) note = al_step_in(al_near(center, x->cmask, 0), x->cmask, c + (int32_t)(i & 3u));
        else {                                          /* (each note from the one before by the contour's move: steps
                                                         * and skips; the unit's first near the last unit's end) */
            if (!n) note = al_near(x->mlast && !(AL_V6(g) && !resp) ? (x->mlast + center) / 2 : center, x->cmask, 0);   /* (v1.4.9,
                                                         * AL_V6: a call from the motif's own place, not drifting with the
                                                         * last answer: the motif heard again) */
            else note = al_step_in(al_near(pst, x->cmask, 0), x->cmask, clamp(c - pcv, g->wild > 80u ? -2 : -1, g->wild > 80u ? 2 : 1));
            if (note > center + 9 || note < center - 8)   /* (out of the range: the other way; v1.4.3, AL_V5: the unit's
                                                         * first from itself, not from 0, a v4 capture as it played) */
                note = al_step_in(al_near(n || !AL_V5(g) ? pst : note, x->cmask, 0), x->cmask, note > center ? -1 : 1);
        }
        pst = note; pcv = c;
        if (resp && i >= 16u && !(rh >> (i + 1u) & 0xFFFFu)) {   /* the answer's last: a half cadence (2nd, 5th) or home */
            uint32_t pc = last && (t == SE_CHORUS || t == SE_VERSE || t == SE_OUTRO || t == SE_DROP) ? x->lroot : al_pcd(x, occ & 1u ? 1 : 4);
            if (!(x->cmask >> pc & 1u)) pc = x->croot;
            note = al_near(prev ? prev : note, 1u << pc, 0);
            len = 32u - i;
        }
        strong[n] = st ? note : -1;
        x->mon[n] = (uint8_t)i; x->mnt[n] = (uint8_t)clamp(note, 24, 108); x->mln[n] = (uint8_t)len;
        prev = note; n++;
    }
    for (i = 0; i < n; i++)                             /* the weak notes: steps between the strong ones (passing,
                                                         * neighbour), a jazz line's chromatic approach */
        if (strong[i] < 0) {
            int32_t p = i ? x->mnt[i - 1u] : x->mnt[i], q = p, k;
            for (k = (int32_t)i + 1; k < (int32_t)n; k++) if (strong[k] >= 0) { q = strong[k]; break; }
            al_chord(x, g, sec, unit * 2u + x->mon[i] / 16u, x->mon[i] & 15u);
            if (g->mel == ML_JAZZ && !x->follow && i + 1u < n && strong[i + 1u] >= 0 && q - p <= 4 && p - q <= 4) p = q - 1;
            else if (q > p) p = al_near(p + 1, x->smask, 1);
            else if (q < p) p = al_near(p - 1, x->smask, -1);
            else p = al_near(p + 1, x->smask, 1);
            if (occ && g->mvar && (al_hh(g->seed, sec * 64u + unit, i) & 127u) < g->mvar) p = al_near(p - 1, x->smask, -1);
            x->mnt[i] = (uint8_t)clamp(p, 24, 108);
        }
    x->mn = (uint8_t)n;
    if (n) x->mlast = x->mnt[n - 1u];
    {                                                   /* the singer's octave: the unit's centre in its range */
        int32_t sc = g->vox & 1u ? 67 : 55, d = sc - center;
        x->vsh = (int8_t)(d >= 0 ? (d + 6) / 12 * 12 : -((-d + 5) / 12 * 12));
    }
}

/* ---- the voices' sound */
static const uint16_t AL_KIT[10][6] = {   /* kick: start Hz, end Hz, decay; snare: tone Hz, noise decay; hats' decay */
    {170, 50, 9, 190, 7, 4}, {150, 45, 11, 180, 8, 4}, {130, 42, 12, 170, 9, 5}, {200, 55, 7, 240, 6, 3},
    {180, 48, 10, 200, 9, 5}, {120, 50, 8, 160, 8, 6}, {160, 52, 9, 210, 7, 4}, {220, 60, 6, 300, 5, 3},
    {330, 54, 10, 230, 6, 3}, {12, 48, 10, 250, 5, 3}};   /* (8 GABBER: driven; 9 BREAKCORE; v1.4.7: kick start the law's
                                                         * height, x 80 / 256 .. 9 breakcore's barely swept, long: its ref's
                                                         * 53 -> 48 Hz) */
static int32_t al_wt_at(const int8_t *w, uint32_t ph)  /* a table of 64, read between its points */
{
    uint32_t i = ph >> 26, f = (ph >> 18) & 255u;
    int32_t a = w[i], b = w[(i + 1u) & 63u];
    return (a * 256 + (b - a) * (int32_t)f) ;      /* (Q15: +-127 x 256) */
}
/* the snares' body and wires a kit: the body's fundamental (Hz / 2), its decay, its level, the wires' level, the
 * kick's rattle, the wires' decay, the head's noise (the old snare's) level: tight and high (breaks, jungle), fat and low
 * (hip hop, dub), ringing (brushes: rock, folk) */
static const uint8_t AL_SNB[10][7] = {
    {100, 10, 60, 50, 6, 11, 100}, {90, 10, 70, 30, 3, 10, 80}, {76, 11, 100, 60, 8, 12, 60}, {120, 9, 40, 40, 4, 10, 90},
    {95, 10, 70, 70, 6, 11, 110}, {130, 9, 80, 80, 8, 11, 85}, {105, 12, 100, 90, 10, 12, 60}, {150, 8, 30, 0, 0, 9, 100},
    {115, 9, 60, 40, 6, 10, 100}, {140, 9, 90, 80, 8, 11, 85}};
static uint32_t al_rnd(uint32_t *s) { uint32_t v = *s; v ^= v << 13; v ^= v >> 17; v ^= v << 5; *s = v; return v; }
/* (v1.4.2) ALIEN WRITE (alien_write.c): a scratch receiver the main loop runs through the song; its events recorded
 * here (what each voice was told: a hit, a note, its gate), not played. Only that receiver's: the audio core never
 * sees al_wx set to its own */
typedef struct { uint8_t k, a, b, f; uint32_t g; } al_wev_t;   /* k: 0 a drum (a lane), 1 the bass, 2 the chords, 3 the
                                                         * lead, 4 the arp, 5 a sung note; a: lane / note, b: velocity, f:
                                                         * slide, g: gate (samples) */
#define AL_WEVN 24u
static al_rx_t *al_wx;
static al_wev_t *al_wev;
static uint8_t al_wn;
static __attribute__((noinline)) void al_wput(uint32_t k, uint32_t a, uint32_t b, uint32_t f, uint32_t g)
{
    al_wev_t *e;
    if (al_wn >= AL_WEVN) return;
    e = &al_wev[al_wn++];
    e->k = (uint8_t)k; e->a = (uint8_t)a; e->b = (uint8_t)b; e->f = (uint8_t)f; e->g = g;
}
/* (v14h, the owner's capture TRANSPOSE, MUSIC) the tonal voices' semitones (bass, chords, lead, arp, choir, singer), the
 * drums as they are but the kick's tune within +-5; 0: as before, bit for bit. The receiver's (x->tpa) while it renders */
static int8_t al_tp;
static AL_SZ uint32_t al_tpk(uint32_t inc)                    /* (the kick's step, by up to +-5 semitones) */
{
    int32_t c = clamp(al_tp, -5, 5);
    return c ? (inc >> 12) * (pitch_inc((uint32_t)(1024 + c * 16)) / (pitch_inc(1024u) >> 12)) : inc;
}
/* (v1.4.9, AL_V6, the owner: "the kick tuned to the key") the kick's end (its body, ~45 Hz) the key's root nearest it */
static AL_SZ uint32_t al_kick_end(const al_rx_t *x, const al_gen_t *g, uint32_t inc)
{
    uint32_t n, best = inc, bd = 0xFFFFFFFFu;
    if (!AL_V6(g) || !x->ln) return inc;
    for (n = 24u + (x->lroot % 12u); n < 48u; n += 12u) {
        uint32_t c = pitch_inc(n * 16u), dd = c > inc ? c - inc : inc - c;
        if (dd < bd) { bd = dd; best = c; }
    }
    return best;
}
static AL_SZ void al_drum_hit(al_rx_t *x, uint32_t lane, uint32_t vel, const al_gen_t *g)
{
    const uint16_t *K = AL_KIT[g->kit % 10u];
    al_dv_t *d;
    if (x == al_wx) { al_wput(0, lane, vel, 0, 0); return; }
    switch (lane) {
    case 0: x->kage = 0; d = &x->dv[ADV_KICK]; d->ph = 0; d->env2 = (int32_t)al_tpk(al_kick_end(x, g, (uint32_t)(45 + ((int32_t)K[1] - 45) / 3) * 97391u));   /* (v1.4.7:
                                                         * the law's end ~45 Hz; its start 66.7 times it) */
        if (AL_SNB[g->kit % 10u][4] && x->sn2.wenv < (int32_t)AL_SNB[g->kit % 10u][4] << 15) {   /* (the wires rattle with it) */
            x->sn2.wenv = (int32_t)AL_SNB[g->kit % 10u][4] << 15;
            if (!x->dv[ADV_SNARE].on) x->dv[ADV_SNARE].age = 60000;   /* (v1.4.7: the wires alone, no head) */
            x->dv[ADV_SNARE].on = 1;
        }
        break;
    case 1: {                                           /* the snare: its head (tone, noise) and its body and wires */
        const uint8_t *S = AL_SNB[g->kit % 10u];
        d = &x->dv[ADV_SNARE]; d->ph = 0; d->inc = (uint32_t)K[3] * 97391u;
        x->sn2.inc = (uint32_t)S[0] * 2u * 97391u; x->sn2.ph = x->sn2.ph2 = 0x40000000u;
        x->sn2.benv = (int32_t)(vel * vel) << 9;          /* (a ghost: little body, its wires mostly) */
        x->sn2.dly = 88; x->sn2.bv = (uint16_t)vel; x->sn2.sx = x->sn2.sy = 0;
        break;
    }
    case 2: d = &x->dv[ADV_CLAP]; break;
    case 3: case 4: d = &x->dv[ADV_HAT]; d->env2 = lane == 4u ? 1 : 0; break;
    case 8: case 9: d = &x->dv[ADV_CRASH]; d->env2 = lane == 9u; break;
    default:                                            /* toms, the rim, the cowbell */
        d = &x->dv[ADV_PERC]; d->env2 = (int32_t)lane; d->ph = 0;
        d->inc = lane == 5u ? (uint32_t)(90 + (vel & 3u) * 25) * 97391u : lane == 6u ? 1700u * 97391u : 540u * 97391u;
        break;
    }
    d->env = lane == 9u ? 900 << 8 : 32767 << 8; d->vel = (uint8_t)vel; d->on = 1; d->age = 0;
    d->wt = (uint16_t)(vel < 64u && lane && lane < 5u ? (al_h(x->steps * 8u + lane + x->nz) & 7u) * 49u : 0u);   /* (v1.4.7, the
                                                         * owner: "ghosts slightly off the grid") a ghost 0 .. 8 ms late */
}
/* a pitched voice: note on (a glide when slide) */
static AL_SZ void al_pv_on(al_pv_t *v, int32_t note, uint32_t vel, uint32_t gate, int slide)
{
    uint32_t inc;
    if (al_wx && (uintptr_t)v - (uintptr_t)al_wx < sizeof *al_wx) {
        al_wput(v == &al_wx->bass ? 1u : v == &al_wx->lead ? 3u : 4u, (uint32_t)clamp(note, 0, 127), vel, (uint32_t)slide, gate);
        return;
    }
    inc = pitch_inc((uint32_t)clamp(note + al_tp, 0, 127) * 16u);
    v->tinc = inc;
    if (!slide || !v->stage) v->inc = inc;
    if (!slide || !v->stage) { v->stage = 1; if (!v->env) v->ph = 0; }
    v->gate = gate; v->vel = (uint8_t)vel; v->note = (uint8_t)note; v->slide = (uint8_t)slide;
}
static AL_SZ void al_cv_on(al_rx_t *x, uint32_t vel, uint32_t gate)
{
    uint32_t k;
    if (x == al_wx) { al_wput(2, 0, vel, 0, gate); return; }   /* (the notes: x->cv) */
    for (k = 0; k < 4u; k++) {
        x->ch.inc[k] = x->cv[k] ? pitch_inc((uint32_t)clamp(x->cv[k] + al_tp, 0, 127) * 16u) + (k * 37u - 55u) * 1200u : 0u;
    }
    x->ch.stage = 1; x->ch.gate = gate; x->ch.vel = (uint8_t)vel;
}

/* ---- the singer: a syllable on a note (sung), or the talk's next */
static uint32_t al_ms(uint32_t ms) { return (ms * 11u) >> 4; }   /* ms -> blocks (64 samples: 1.45 ms) */
static AL_SZ void al_sg_syl(al_rx_t *x, const al_gen_t *g, const uint8_t *s, uint32_t blocks, int32_t p16)
{
    al_sg_t *v = &x->sg;
    uint32_t k, n = 0, used = 0, rate = 2u + (g->lang[5] & 1u);
    if (x == al_wx) { al_wput(5, (uint32_t)clamp((p16 + 8) >> 4, 0, 127), 100, 0, blocks * CTL); return; }
    for (k = 0; k < 4u; k++) {
        uint32_t p = s[k], d;
        if (!p) continue;
        if (k == 2u) { v->seq[n] = (uint8_t)p; v->sd[n] = 0; v->vow = (uint8_t)n; n++; continue; }
        d = al_ms(AL_PH[p].dur * (v->mode == 2u ? rate : 4u) / 4u + (AL_PH[p].cls == PC_PLO ? 10u + AL_LANG[g->lang[0] & 7u].vot : 0u));
        v->seq[n] = (uint8_t)p; v->sd[n] = (uint8_t)clamp((int32_t)d, 4, 200); used += v->sd[n]; n++;
    }
    k = blocks > used + 18u ? blocks - used : 18u;
    v->sd[v->vow] = (uint8_t)clamp((int32_t)k, 8, 255);
    v->ns = (uint8_t)n; v->cur = 0; v->tleft = v->sd[0]; v->age = 0;
    p16 += al_tp * 16;                                  /* (v14h prototype: TRANSPOSE) */
    if (v->mode == 1u && (!v->av || v->p16 == 0)) v->p16 = (int16_t)(p16 - 10);   /* (from rest: a scoop from under) */
    v->pt16 = (int16_t)p16;
}
static void al_sg_off(al_rx_t *x) { x->sg.tav = x->sg.taa = x->sg.taf = 0; x->sg.ns = 0; }
/* once a block: the phoneme sounding, its targets, the formants glided, the coefficients */
static AL_SZ void al_sg_block(al_rx_t *x, const al_gen_t *g)
{
    al_sg_t *v = &x->sg;
    int32_t F[5] = {500, 1500, 2500, 3400, 4400}, bw = 16, tav = 0, taa = 0, taf = 0, k, sp = 3, fem = g->vox & 1u;
    if (v->ns && v->cur < v->ns) {
        uint32_t p = v->seq[v->cur], cls = AL_PH[p].cls, el = v->sd[v->cur] - v->tleft, nx = v->cur + 1u < v->ns ? v->seq[v->cur + 1u] : 0u;
        const al_ph_t *P = &AL_PH[p];
        F[0] = P->f1; F[1] = P->f2; F[2] = P->f3; bw = P->bwm;
        tav = P->av * 128; taa = 0; taf = 0;
        v->ty = (uint8_t)cls;
        if (cls == PC_ASP) { const al_ph_t *N = &AL_PH[nx ? nx : P_A]; F[0] = N->f1; F[1] = N->f2; F[2] = N->f3; taa = 6000; tav = 0; }
        else if (cls == PC_PLO || cls == PC_AFF) {      /* closure (a voice bar), the burst, the aspiration */
            uint32_t cl = al_ms(P->dur), bu = al_ms(cls == PC_AFF ? 60u : 9u);
            if (el < cl) { tav = P->av * 40; }
            else if (el < cl + bu) {
                const al_ph_t *Q = cls == PC_AFF ? &AL_PH[p == P_CH ? P_SH : p == P_TS ? P_S : P_ZH] : P;
                taf = (cls == PC_AFF ? Q->af : P->af) * 28; v->ff = (int16_t)((cls == PC_AFF ? Q->ff : P->ff) * 50); v->fbw = (int16_t)((cls == PC_AFF ? Q->fbw : P->fbw) * 50);
                tav = P->av * 60; sp = 1;
            } else { taa = P->av ? 0 : 4000; tav = P->av * 128; }
        } else if (cls == PC_FRI) { taf = P->af * 30; v->ff = (int16_t)(P->ff * 50); v->fbw = (int16_t)(P->fbw * 50); tav = P->av * 70; }
        else if (cls == PC_TAP || cls == PC_TRL) { uint32_t ph = el % 22u; tav = ph < 9u ? 7000 : 30000; }
        else if (cls == PC_NAS) { tav = P->av * 120; }
        else if (cls == PC_VOW) {
            tav = 30000; taa = 1400;
            if (v->mode == 2u && v->tleft < 10u) tav = tav * (int32_t)v->tleft / 10;   /* (talk: the vowel let go) */
        }
        if (cls == PC_VOW && (g->lang[2] != 128u || g->lang[3] != 128u)) {   /* (WORLD: the vowels moved) */
            F[0] += ((int32_t)g->lang[2] - 128) * 3; F[1] += ((int32_t)g->lang[3] - 128) * 8;
        }
        if (v->tleft) v->tleft--;
        if (!v->tleft && v->cur + 1u < v->ns) { v->cur++; v->tleft = v->sd[v->cur]; }
        else if (!v->tleft) { tav = 0; taa = 0; taf = 0; v->ns = 0; }
    }
    if (g->lang[4] & 2u) { taa += tav / 2; tav = tav / 3; }   /* (whispered) */
    v->tav = (int16_t)clamp(tav, 0, 32767); v->taa = (int16_t)clamp(taa, 0, 32767); v->taf = (int16_t)clamp(taf, 0, 32767);
    v->av += (int16_t)((v->tav - v->av) >> sp); v->aa += (int16_t)((v->taa - v->aa) >> 2); v->af += (int16_t)((v->taf - v->af) >> 2);
    for (k = 0; k < 5; k++) {
        int32_t f = F[k] ? F[k] : v->F[k], b, q;
        if (fem) f = f * (k < 3 ? 18 : 17) >> 4;        /* (a smaller tract: the formants up) */
        if (k >= 3) f = k == 3 ? (fem ? 3900 : 3400) : (fem ? 4900 : 4400);
        if (!v->F[k]) v->F[k] = (int16_t)f;
        v->F[k] = (int16_t)(v->F[k] + ((f - v->F[k]) >> 2));
        b = ((k == 0 ? 70 : k == 1 ? 90 : k == 2 ? 150 : k == 3 ? 250 : 300) * bw) >> 4;
        v->fq[k] = (int16_t)clamp(sine_i((uint32_t)v->F[k] * 48695u) * 2, 0, 32000);
        q = (b << 15) / (v->F[k] > 100 ? v->F[k] : 100);
        v->fd[k] = (int16_t)clamp(q, 1500, 32767);
    }
    if (v->ff) {
        v->ffq = (int16_t)clamp(sine_i((uint32_t)clamp(v->ff, 500, 7500) * 48695u) * 2, 0, 40000 > 32767 ? 32767 : 32767);
        v->ffd = (int16_t)clamp((clamp(v->fbw, 300, 4000) << 15) / clamp(v->ff, 500, 7500), 3000, 32767);
    }
    /* the pitch: a glide to the note (legato ~12 ms), the vibrato on a held note, the talk's line */
    v->p16 = (int16_t)(v->p16 + ((v->pt16 - v->p16) >> 3));
    v->age++;
    {
        int32_t p = v->p16, vib = 0;
        if (v->mode == 1u && v->age > 170u) { v->vb = (uint16_t)(v->vb + 1u); vib = sine_i((uint32_t)v->vb * 0x01000000u) * (int32_t)clamp(((int32_t)v->age - 170) / 2, 0, 5) >> 15; }
        v->ginc = pitch_inc((uint32_t)clamp(p + vib, 0, 2047));
        v->ginc += (uint32_t)((int32_t)(v->ginc >> 9) * (int32_t)((al_rnd(&v->nz) & 7u) - 3u) >> 2);   /* (jitter) */
    }
}
/* the singer's samples into o (n) */
static void al_sg_render(al_rx_t *x, int32_t *o, uint32_t n)
{
    al_sg_t *v = &x->sg;
    uint32_t i, k;
    if (!(v->av | v->aa | v->af) && !v->tav) return;
    for (i = 0; i < n; i++) {
        uint32_t ph = v->gph += v->ginc;
        int32_t fl, nz = (int32_t)(al_rnd(&v->nz) >> 17) - 16384, s, y, out;
        if (ph < 0x66666666u) fl = (32768 - sine_i(ph + (ph >> 2) + 0x40000000u)) >> 1;   /* opening: (1 - cos) / 2 */
        else if (ph < 0x8F5C28F6u) fl = sine_i((uint32_t)((ph - 0x66666666u) + ((ph - 0x66666666u) >> 1) + ((ph - 0x66666666u) >> 4)) + 0x40000000u);   /* closing */
        else fl = 0;
        s = (fl * v->av >> 16) + ((nz * v->aa >> 15) * (ph < 0x8F5C28F6u ? 2 : 1) >> 2);
        v->tz += (s - v->tz) >> 1;                       /* (a gentle tilt) */
        y = v->tz >> 2;
        for (k = 0; k < 5u; k++) {                       /* the cascade: five resonant low-passes */
            int32_t lo = v->lo[k] + ((v->fq[k] * v->bp[k]) >> 15), hp = y - lo - ((v->fd[k] * v->bp[k]) >> 15), bp;
            bp = v->bp[k] + ((v->fq[k] * clamp(hp, -65535, 65535)) >> 15);
            v->bp[k] = clamp(bp, -65535, 65535); v->lo[k] = clamp(lo, -65535, 65535);
            y = v->lo[k];
        }
        out = y - v->y1 + (v->y1 >> 4); v->y1 = y;       /* (the lips' radiation: a first difference) */
        if (v->af) {                                     /* the frication: noise in its band */
            int32_t lo = v->flo + ((v->ffq * v->fbp) >> 15), hp = nz - lo - ((v->ffd * v->fbp) >> 15);
            v->fbp = clamp(v->fbp + ((v->ffq * hp) >> 15), -65535, 65535); v->flo = clamp(lo, -65535, 65535);
            out += (v->fbp * v->af) >> 16;
        }
        o[i] += out * 20;                                 /* (the voice on top of the song: ~-3 dB of the mix) */
    }
}

/* ---- the CHOIR: up to four voices (a glottal pulse each, a little detuned and wandering) through one vowel's three
 * formants (aah, ooh, eeh, om), a slow swell: the chorus's pad, a chant's root and fifth */
static const int16_t AL_CHV[4][3] = {{650, 1080, 2450}, {330, 640, 2300}, {270, 950, 2200}, {460, 800, 2350}};   /* (v14d: darker:
                                                         * aah, ooh, mm, oh) */
static AL_SZ void al_cho_set(al_rx_t *x, const al_gen_t *g, uint32_t on, uint32_t vow, uint32_t monk)
{
    al_ch_t *const c = &AL_CH(x);
    uint32_t k, n = 0;
    if (x == al_wx) return;                             /* (AL_CH: the live choir's) */
    c->vow = (uint8_t)vow;
    c->tenv = on ? 32767 : 0;
    if (!on) return;
    if (x->fst) c->env = 32767 << 8;                    /* (v1.4.9: a start, the choir already standing) */
    for (k = 0; k < 4u; k++) {
        int32_t v = monk ? al_near(k & 1u ? 43 : 36, 1u << (x->croot + (k & 1u ? 7u : 0u)) % 12u, 0) + (k >> 1) * 12 : x->cv[k];
        if (!v) continue;
        if (!monk) { while (v > 62) v -= 12; while (v < 43) v += 12; }   /* (v14d: lower, a choir's chest) */
        c->inc[n++] = pitch_inc((uint32_t)clamp(v + al_tp, 0, 127) * 16u) + (k * 29u + 11u) * 900u * (g->seed >> (k * 3u) & 3u);
    }
    c->n = (uint8_t)n;
}
static __attribute__((noinline)) void al_cho_render(al_rx_t *x, int32_t *o, uint32_t n)
{
    al_ch_t *const c = &AL_CH(x);
    uint32_t i, k, inc[4];
    int16_t fq[3], fd[3];
    int32_t g = c->env;
    if (!c->n || (!g && !c->tenv)) return;
    for (k = 0; k < 3u; k++) {                          /* the vowel's formants, glided; their coefficients */
        int32_t f = AL_CHV[c->vow & 3][k], q;
        if (!c->F[k]) c->F[k] = (int16_t)f;
        c->F[k] = (int16_t)(c->F[k] + ((f - c->F[k]) >> 4));
        fq[k] = (int16_t)clamp(sine_i((uint32_t)c->F[k] * 48695u) * 2, 0, 32000);
        q = ((k ? 130 : 90) << 15) / c->F[k];
        fd[k] = (int16_t)clamp(q, 1500, 32767);
    }
    {                                                   /* each voice's own wander (a block's) */
        uint32_t w = x->steps * 7919u + (x->frac >> 22);
        int32_t vd = c->env > (24000 << 8) ? 1 : 0;            /* (v14d: a vibrato once the voices stand, ~5.5 Hz, +-12 cents) */
        for (k = 0; k < 4u; k++) {
            inc[k] = c->inc[k] + (c->inc[k] >> 12) * (uint32_t)(sine_i(w * (0x00A00000u + k * 0x00370000u)) + 32768) / 65536u;
            if (vd) inc[k] = (uint32_t)((int32_t)inc[k] + (int32_t)(c->inc[k] >> 8) * (sine_i(c->vph + k * 0x29000000u) >> 6) / 512);
        }
        c->vph += n * (535000u + 9000u * (x->steps & 3u));
    }
    for (i = 0; i < n; i++) {
        int32_t s = 0, y;
        g += ((c->tenv << 8) - g) >> 15;              /* (v14d: a choir swells in, fades out: ~0.7 s; env in Q23) */
        for (k = 0; k < c->n; k++) {
            uint32_t ph = c->ph[k] += inc[k];
            s += ph < 0x66666666u ? (32768 - sine_i(ph + (ph >> 2) + 0x40000000u)) >> 1 :
                 ph < 0x8F5C28F6u ? sine_i((ph - 0x66666666u) + ((ph - 0x66666666u) >> 1) + ((ph - 0x66666666u) >> 4) + 0x40000000u) : 0;
        }
        y = (s >> 3) * (g >> 15) >> 8;
        c->lp += (y - c->lp) >> 2; c->lp2 += (c->lp - c->lp2) >> 2; y = c->lp2;   /* (v14d: the pulse's buzz off, ~1.5 kHz) */
        for (k = 0; k < 3u; k++) {
            int32_t lo = c->lo[k] + ((fq[k] * c->bp[k]) >> 15), hp = y - lo - ((fd[k] * c->bp[k]) >> 15);
            c->bp[k] = clamp(c->bp[k] + ((fq[k] * clamp(hp, -65535, 65535)) >> 15), -65535, 65535);
            c->lo[k] = clamp(lo, -65535, 65535);
            y = c->lo[k];
        }
        o[i] += y * 6 - c->y1 * 4;                       /* (v14d: a gentle radiation, not a first difference) */
        c->y1 = y;
    }
    c->env = g;
    if (!g && !c->tenv) c->n = 0;
}
#ifndef AL_MUTE
#define AL_MUTE 0u                              /* (tests: roles silenced, 1 drums 2 bass 4 chords 8 lead / arp 16 voice;
                                                 * v1.4.9: 128 the tuning's static) */
#endif
#ifndef AL_TRACE
#define AL_TRACE(x, r, a, b) ((void)0)        /* (tests/alien_song.c: every event, the proxies' input) */
#endif

/* ---- the talk: a DJ's phrase (syllables of the language, words, a statement's fall or a question's rise) */
static AL_SZ void al_talk_next(al_rx_t *x, const al_gen_t *g)
{
    al_sg_t *v = &x->sg;
    uint32_t h = al_hh(g->seed ^ 0x7A1Cu, v->talkn, v->sylk), nph = 7u + (al_hh(g->seed, v->talkn, 99u) % 9u), w;
    uint8_t s[4];
    int32_t p;
    if (v->sylk >= nph) {                              /* the phrase's end: a pause, the next phrase */
        v->sylk = 0; v->talkn++;
        v->gap = (uint16_t)al_ms(180u + al_hh(g->seed, v->talkn, 7u) % 420u);
        al_sg_off(x);
        return;
    }
    al_syl(g, h, s);
    AL_TRACE(x, 21u, s[2], s[0]);
    w = al_hh(g->seed, v->talkn, v->sylk + 40u);
    v->stress = (uint8_t)((w & 3u) == 0u || v->sylk == 0u);
    /* the line: the phrase's pitch falls from its start (declination), a stress up, the last syllable falls (or rises:
     * a question, one phrase in four) */
    p = v->base16 - (int32_t)v->sylk * v->decl / (int32_t)nph + (v->stress ? 18 : 0) + (int32_t)(w >> 8 & 7u) - 3;
    if (v->sylk + 1u == nph) p += (al_hh(g->seed, v->talkn, 5u) & 3u) == 0u ? 40 : -30;
    if (AL_LANG[g->lang[0] & 7u].q & 1u) p += (int32_t)((w >> 12) % 5u) * 12 - 24;   /* (tones) */
    al_sg_syl(x, g, s, al_ms((v->stress ? 130u : 85u) * (v->sylk + 1u == nph ? 3u : 2u) / 2u * (4u + (g->lang[5] & 1u)) / 4u) + 8u, p);
    v->pt16 = (int16_t)p;
    v->sylk++;
}

/* ---- the drums of a step: the groove's levels against the section's energy, fills at the phrases' ends, a build's roll;
 * odd meters (their groups: the kick on them, the snare on the last), the hats' and percussion's own cycle (polymeter),
 * euclid percussion, ghost clouds; a HARD moment's gabber (the kick on every beat, driven; speedcore bursts); GLITCH:
 * hits again at the half step, a beat repeated, a reversed cymbal into the next section */
static const uint8_t AL_MG[23] = {[10] = 0x41, [12] = 0x41, [14] = 0x45, [18] = 0x51, [20] = 0x11, [22] = 0x55};   /* the
                                                         * meters' groups: bit k a group starts at step 2k (eighths) */
static AL_SZ void al_drums(al_rx_t *x, const al_gen_t *g, uint32_t lay, uint32_t e, uint32_t M)
{
    uint32_t sec = x->sec, bar = x->bar, stp = x->stp, b = g->form[sec % 12u], t = SE_T(b), bars = SE_BARS(b);
    uint32_t L = g->meter ? g->meter : 16u, G = x->gl, h, l;
    uint32_t thr = (uint32_t)clamp(11 - (int32_t)e - (int32_t)g->dens / 40, 2, 9), fill = 0, gh = g->ghost + (x->vf & AV_AGAIN);   /*
                                                         * (5.6: a ghost level more, come again) */
    h = al_hh(g->seed, sec * 256u + (AL_V6(g) && (bar & 3u) != 3u && bar + 1u < bars ? bar & 1u : bar), stp);   /* (v1.4.9, AL_V6,
                                                         * the owner: "vague": its ghosts, re-hits and repeats the same every
                                                         * two bars, a phrase's last bar its own: a groove that repeats) */
    if (x->mom == MO_HARD) {                            /* gabber: the kick on every beat (speedcore bursts: every step) */
        uint32_t burst = (bar & 3u) == 3u && (h & 3u) != 0u;
        if (!(stp & (burst ? 1u : 3u))) al_drum_hit(x, 0, 127, g);
        if ((stp & 3u) == 2u) al_drum_hit(x, 4, 80, g);
        if ((stp & 7u) == 4u && (h & 1u)) al_drum_hit(x, 2, 100, g);
        if (stp & 1u) al_drum_hit(x, 3, 50u + (h & 31u), g);
        return;
    }
    if (g->fill && ((bar & 3u) == 3u || bar + 1u == bars) && stp >= (bar + 1u == bars ? L / 2u : L - 4u) && t != SE_BUILD &&
        (bar + 1u == bars || (h >> 24) % 3u == 0u))
        fill = G >= 4u ? 7u : g->fill;                 /* (glitch: a stutter for a fill) */
    if (G && bar + 1u == bars && stp + 4u == L) al_drum_hit(x, 9, 100, g);   /* (a reversed cymbal into what comes) */
    if (t == SE_BUILD) {                                /* the roll: quarters, eighths, sixteenths, louder */
        uint32_t q = bar * 4u / bars, every = q == 0u ? 4u : q == 1u ? 2u : 1u;
        if (!(stp % every)) al_drum_hit(x, 1, 50u + (bar * L + stp) * 70u / (bars * L), g);
        if (!(stp & 3u) && (lay & AR_KICK) && bar * 2u < bars) al_drum_hit(x, 0, 100, g);
        if ((stp & 1u) && (lay & AR_HAT)) al_drum_hit(x, 3, 60, g);
        return;
    }
    if (L != 16u) {                                     /* an odd meter: its groups (the backbone), its own hats */
        uint32_t gm = AL_MG[L % 23u] ? AL_MG[L % 23u] : 1u, last = 0, k;
        for (k = 0; k < 8u; k++) if (gm >> k & 1u) last = 2u * k;
        if ((lay & AR_KICK) && (!stp || ((stp & 1u) == 0u && (gm >> (stp / 2u) & 1u) && stp != last && (h & 1u)))) al_drum_hit(x, 0, stp ? 100u : 120u, g);
        if ((lay & AR_SNARE) && stp == last) al_drum_hit(x, 1, 110, g);
        if ((lay & AR_SNARE) && e >= 4u && stp != last && (h >> 8 & 7u) < gh + G / 2u) al_drum_hit(x, 1, 25u + (h >> 12 & 31u), g);
        if ((lay & AR_HAT) && !(stp & 1u)) al_drum_hit(x, 3, (gm >> (stp / 2u) & 1u) ? 100u : 65u, g);
    } else {
        uint32_t ds = g->fl & AF_HALF ? ((bar & 1u) * 16u + stp) / 2u : stp, P = g->perc >> 3;
        if ((g->fl & AF_HALF) && (stp & 1u)) ds = 0xFFu;
        for (l = 0; l < 8u && ds != 0xFFu; l++) {
            uint32_t dd = l >= 3u && P ? (x->steps % P) & 15u : ds;   /* (the hats', the percussion's own cycle) */
            uint32_t lv = (uint32_t)(x->dl[M][l][(dd >> 1) & 7u] >> ((dd & 1u) ? 0 : 4)) & 15u, role, vel;
            if (l >= 5u && (g->fl2 & F2_EUCLID)) {      /* (euclid: 3, 5, 7 of the bar, turned) */
                uint32_t k = l == 5u ? 3u : l == 6u ? 5u : 7u, i = (x->steps + (g->seed >> (l * 2u) & 15u)) & 15u;
                lv = (i * k) % 16u < k ? 7u : 0u;
            }
            if (!lv) continue;
            role = l == 0u ? AR_KICK : l < 3u ? AR_SNARE : l < 5u ? AR_HAT : AR_PERC;
            if (!(lay & role)) continue;
            if (l >= 5u && !(g->perc >> (l - 5u) & 1u) && !(g->fl2 & F2_EUCLID)) continue;
            if (lv < 9u && lv < thr) continue;
            if (lv <= 3u && (e < 5u || ((h >> (l * 3u)) & 7u) >= gh + G)) continue;
            if (fill && l != 3u && l != 4u) continue;   /* (the fill takes the kit, the hats keep time) */
            vel = 40u + lv * 8u;
            if (l == 3u) vel = vel * ((g->hat & 1u) ? (stp & 1u ? 60u : stp & 2u ? 85u : 110u) : 100u) / 100u;
            al_drum_hit(x, l, vel, g);
            AL_TRACE(x, l, 0u, vel);
            if (G && l < 3u && (h >> 20 & 15u) < G) x->rq |= (uint8_t)(1u << l);   /* (glitch: again at the half step) */
            if (l == 3u && G && AL_EXT(g) && (h >> 13 & 7u) <= G / 2u) x->rq |= 8u;   /* (v1.4.7, the owner's IDM: hats in
                                                         * 32nds, quiet) */
        }
        if ((lay & AR_SNARE) && G >= 3u && e >= 3u && (h >> 4 & 7u) < G - 2u) al_drum_hit(x, 1, 20u + (h >> 9 & 31u), g);   /* (a ghost cloud) */
    }
    if (fill == 1u) al_drum_hit(x, 1, 60u + stp * 4u, g);   /* ROLL */
    else if (fill == 2u && (stp & 1u) == 0u) al_drum_hit(x, 5, 80u + (15u - stp) / 2u * 4u + ((15u - stp) & 3u), g);   /* TOM */
    else if (fill == 4u) al_drum_hit(x, 3, 70, g);      /* HAT */
    else if (fill == 5u) al_drum_hit(x, stp & 1u ? 1u : stp & 2u ? 5u : 0u, 90, g);   /* LINEAR */
    else if (fill == 6u) al_drum_hit(x, 0, 70u + stp * 3u, g);   /* KICK16 */
    else if (fill == 7u) { al_drum_hit(x, h & 1u ? 1u : 0u, 100, g); x->rq |= 3u; }   /* STUTTER: hits in 32nds */
    /* glitch: a beat (or two steps) played again (every event: the bass, the melody's too) */
    if (G && !x->rpn && stp && stp != x->rps && !(stp & 1u) && stp + 2u < L && (h >> 26 & 15u) < G) { x->rps = (uint8_t)stp; x->rpl = (uint8_t)(h >> 30 & 1u ? 2u : 1u); x->rpn = (uint8_t)(1u + (G >> 2)); }
}
/* ---- a step: its events (drums, bass, chords, arp, the melody, the voice), all from the genome and the place */
static AL_SZ void al_step_ev(al_rx_t *x, const al_gen_t *g, uint32_t kind)
{
    uint32_t sec = x->sec, bar = x->bar, stp = x->stp, b = g->form[sec % 12u], t = SE_T(b), bars = SE_BARS(b), e = al_energy(g, t);
    uint32_t M = al_sec_prog(t) == 1u, lay, i, pos = stp < 16u ? (bar & 1u) * 16u + stp : 0xFFu, spb = (uint32_t)(FS * 60u) / (g->bpm ? g->bpm : 120u) / 4u;
    if (stp == 0u || x->rsv) {                          /* a bar: the roles, the unit's melody, the moment, the glitch;
                                                         * (v14h) a capture started within one (x->rsv): its own */
        uint32_t lf = x->follow ? 0u : al_lift(g, sec);   /* (v1.4.3, 5.3) the key lifted (the part's SCALE: never) */
        if (lf != x->klift) { x->lroot = (uint8_t)((x->lroot + 12u + lf - x->klift) % 12u); x->klift = (uint8_t)lf; }
        x->lay = (uint8_t)al_layers(g, sec, bar, x->dens);
        x->mom = (uint8_t)al_moment(g, sec);
        x->vf = (uint8_t)(al_again(g, sec) | (t == SE_VERSE || t == SE_BRIDGE || t == SE_SOLO ? al_answers(g) : 0u) |
                          (AL_V5(g) && !(x->cfig[0] | x->cfig[1]) && (x->mom == MO_AMB || x->mom == MO_CHOIR ||
                           (t == SE_BREAK && (g->fl2 & (F2_CHOIR | F2_DMOD)))) ? AV_PAD : 0u) |   /* (5.7: the chords held already,
                                                         * HOLD SWELL DRONE SPARSE; a figure's stabs stay stabs) */
                          (AL_V5(g) && (t == SE_BUILD || t == SE_PRE) && !(g->fl & AF_NODRUM) && al_hh(g->seed, 0xC07u, 2u) % 3u ? AV_CUT : 0u));
        x->gl = (uint8_t)(x->mom == MO_GLITCH ? 6u : x->mom == MO_AMB || x->mom == MO_CHOIR ? 0u : g->hat >> 1 & 7u);
        x->chop = (uint8_t)((g->fl2 & F2_CHOPS) && !(g->fl & AF_NODRUM) && x->gl &&
                            (al_hh(g->seed, sec * 64u + bar, 0xC4u) & 15u) < x->gl + (bar + 1u == bars ? 6u : 0u));   /* (v1.4.7,
                                                         * the owner: "cut like a sampler") a bar chopped: the glitch's
                                                         * share of the bars, more at a section's end */
        if (!(bar & 1u) || x->rsv) al_unit(x, g, sec, bar / 2u);
        x->rsv = 0;
        if (bar == 0u && sec && e >= 4u && (x->lay & AR_KICK)) al_drum_hit(x, 8, 100, g);   /* (a section starts: the crash) */
    }
    lay = x->lay;
    if (x->cut) { if (!--x->cut && x != al_wx) fx_choke_open(); }   /* (v14i) the stations' cuts: GLITCH 4 / 1024 a step
                                                         * each, 2 .. 3 steps, the FX returns with them (stopped dead, the
                                                         * lines cleared; v1.4.2: not ALIEN WRITE's) */
    else if ((g->fl2 & F2_CHOPS) && (al_hh(g->seed, (sec * 64u + bar) * 32u + stp, 0xC07u + x->occ[t]) & 1023u) < x->gl * 4u) { x->cut = (uint8_t)(2u + (stp & 1u)); if (x != al_wx) fx_choke_go(); }
    else if ((x->vf & AV_CUT) && bar + 1u == bars && stp + 2u + (g->seed >> 9 & 1u) == (g->meter ? g->meter : 16u)) {   /* (v1.4.3,
                                                         * 5.5) CUT: the whole mix silent the build's (the pre's) last 2 .. 3
                                                         * steps, into the drop */
        x->cut = (uint8_t)(2u + (g->seed >> 9 & 1u)); if (x != al_wx) fx_choke_go();
    }
    al_chord(x, g, sec, bar, stp);
    AL_TRACE(x, 30u, x->croot, x->cmask | (uint32_t)x->smask << 16);
    if (x->chop) {                                      /* (v1.4.7) a chopped bar: what is held cut at the step's end */
        uint32_t c3 = spb * 3u / 4u;
        if (x->bass.gate > c3) x->bass.gate = c3;
        if (x->lead.gate > c3) x->lead.gate = c3;
        if (x->ch.gate > c3) x->ch.gate = c3;
    }
    /* the drums */
    if (lay & (AR_KICK | AR_SNARE | AR_HAT | AR_PERC) || x->mom == MO_HARD) al_drums(x, g, lay, e, M);
    if (x->fst && !stp && (lay & AR_KICK) && !x->dv[ADV_KICK].on) al_drum_hit(x, 0, 110, g);   /* (v1.4.9) the start's downbeat:
                                                         * a kick, its groove's or one */
    /* the bass: the archetype's step (its note over the chord, approaches to the next one) */
    if ((lay & AR_BASS) && pos != 0xFFu && !(kind == AK_DRONE && (stp & 7u))) {
        uint32_t c = x->bp[M][pos] & 15u, f = x->bp[M][pos] >> 4 & 3u, ln = 1, k;
        int32_t root = al_near((int32_t)g->blo - ((g->fl2 & F2_CHOPS) && !(g->fl & AF_NODRUM) ? 12 : 0), 1u << x->croot, 1), n = root;   /*
                                                         * (v1.4.7: the chopped stations' bass an octave down, the
                                                         * references' sub: ref06's 23 .. 45 Hz) */
        if (stp == 0u && c <= 1u && x->ci != 0xFFu) c = 2u;   /* (the bar's first: the root, at least) */
        if (c > 1u) {
            for (k = pos + 1u; k < 32u && (x->bp[M][k] & 15u) == 1u; k++) ln++;
            switch (c) {
            case 4: n = al_near(root + 3, x->cmask, 1); break;
            case 6: n = al_near(root + 7, x->cmask | (x->smask & (1u << (x->croot + 7u) % 12u)), 0); break;
            case 8: n = al_near(root + 10, x->cmask, 0); if (n - root < 9) n = al_near(root + 10, x->smask, 0); break;
            case 3: n = al_step_in(root, x->smask, 1); break;
            case 5: n = al_step_in(root, x->smask, 3); break;
            case 7: n = al_step_in(root, x->smask, 5); break;
            case 9: n = root + 12; break;
            case 10: n = al_step_in(root + 12, x->smask, 1); break;
            case 12: n = root - 5; break;
            case 11: case 13: case 14: {                /* approach the next chord: a semitone under, its root, a step */
                uint16_t sc = x->cmask, ss = x->smask;
                uint8_t sr = x->croot, si = x->ci, yr;
                uint32_t nb = stp >= 8u ? bar + 1u : bar, ns = stp >= 8u ? 0u : 8u;
                if (nb >= bars) nb = 0;
                al_chord(x, g, sec, nb, ns);           /* (the next chord's root, the chord now put back) */
                yr = x->croot;
                x->cmask = sc; x->smask = ss; x->croot = sr; x->ci = si;
                n = al_near(root, 1u << yr, 0);
                if (c == 11u) n = x->follow || yr == x->croot ? al_near(n - 1, x->smask, -1) : n - 1;
                else if (c == 14u) n = al_near(root + (n > root ? 2 : -2), x->smask, 0);
                break;
            }
            case 15: n = root; f = 3; ln = 1; break;
            default: break;
            }
            AL_TRACE(x, 16u, n, x->bp[M][pos]);
            al_pv_on(&x->bass, n, f == 3u ? 50u : f == 1u ? 120u : 96u, x->chop ? spb * 3u / 4u : ln * spb * (f == 3u ? 30u : g->bgate) / 100u, f == 2u);
        }
    }
    /* the chords: held, swelled, stabbed, skanked .. on the comp's figure; voiced at each change */
    if (lay & AR_CHORD) {
        uint32_t fig = x->cfig[M], on = fig ? fig >> stp & 1u : stp == 0u, chg = 0;
        uint8_t was = x->ci;
        (void)was;
        if (stp == 0u || (g->cbars == 0u && stp == 8u) || x->fst) {
            al_voice_chord(x, AL_V6(g) ? 55 : 53); chg = 1;
            if (x->vf & AV_PAD) {                       /* (v1.4.3, 5.7) a long pad: the root, its fifth and ninth, open */
                int32_t r = al_near(AL_V6(g) ? 55 : 50, 1u << x->croot, 0);
                x->cv[0] = (uint8_t)r; x->cv[1] = (uint8_t)al_near(r + 7, x->smask, 0); x->cv[2] = (uint8_t)al_near(r + 14, x->smask, 0); x->cv[3] = 0;
            }
            al_cho_set(x, g, (((g->fl2 & F2_CHOIR) || x->dens >= 118u) && (t == SE_CHORUS || t == SE_DROP || t == SE_BRIDGE || t == SE_BREAK)) ||
                             x->mom == MO_CHOIR || ((g->fl2 & F2_MONK) && x->mom != MO_HARD && x->mom != MO_GLITCH),
                       g->fl2 & F2_MONK ? 3u : t == SE_CHORUS || t == SE_DROP ? 0u : t == SE_BRIDGE ? 2u : 1u, g->fl2 & F2_MONK);
        }
        if (!fig && chg) on = 1;
        if (AL_PAD(g) && !(x->vf & AV_PAD)) { on = chg; fig = 0; }   /* (v1.4.7) a long far pad: each chord held to the next */
        if (kind == AK_DRONE && !(stp == 0u && !(bar & 1u))) on = 0;
        if (x->vf & AV_PAD) on = stp == 0u && !(bar & 1u);   /* (v1.4.3, 5.7: struck every two bars, held) */
        if (x->fst) on = 1;                             /* (v1.4.9) a start: the chord sounding now struck (a held one, in) */
        if (on) AL_TRACE(x, 17u, x->cv[0] | x->cv[1] << 8, x->cv[2] | x->cv[3] << 8);
        if (on) al_cv_on(x, t == SE_BREAK ? 70u : 96u, x->chop ? spb * 3u / 4u : (x->vf & AV_PAD ? 32u : fig ? x->cgate : (g->cbars ? g->cbars * 16u : 8u)) * spb);
        if (on && x->fst && !fig) { x->ch.env = 20000 << 8; x->ch.stage = 2; }   /* (a held chord: as it was, already
                                                         * swelled: no 370 ms attack from silence) */
    } else x->ch.gate = 0;
    /* the arp: the voiced chord in its order */
    if ((lay & AR_ARP) && x->an && g->arate && !(stp % g->arate) && x->cv[0]) {
        uint32_t k = (bar * 16u + stp) / g->arate % x->an;
        int32_t o = x->ao[k], vv = x->cv[(uint32_t)o & 3u] ? x->cv[(uint32_t)o & 3u] : x->cv[0];
        AL_TRACE(x, 18u, vv + 12 * (o >> 2) + 12, 0u);
        al_pv_on(&x->arp, vv + 12 * (o >> 2) + 12, 80u + (stp == 0u) * 20u, spb * g->arate * x->agate / 100u, 0);
    }
    /* vocal chops: the singer stuttered on the sixteenths, pitched about the chord (glitch) */
    if (((g->fl2 & F2_CHOPS) || x->mom == MO_GLITCH) && x->gl && (lay & AR_LEAD) && (al_hh(g->seed, x->steps, 5u) & 15u) < x->gl) {
        uint8_t s[4];
        uint32_t hh = al_hh(g->seed, x->steps, 6u);
        al_syl(g, hh, s);
        x->sg.mode = 1;
        al_sg_syl(x, g, s, spb / CTL * (1u + (hh >> 8 & 1u)), al_near(60 + (int32_t)(hh >> 12 & 15u), x->cmask, 0) * 16);
        AL_TRACE(x, 20u, (uint32_t)al_near(60 + (int32_t)(hh >> 12 & 15u), x->cmask, 0), s[2]);
    }
    /* the melody: played (the lead's timbre, or the formula's), or sung */
    for (i = 0; i < x->mn; i++)
        if (x->mon[i] == pos) {
            uint32_t gl = x->mln[i] * spb, sing = AK_VOX(kind) && kind != AK_VOICE && (g->vox & (t == SE_CHORUS || t == SE_DROP ? 4u : 2u)) &&
                                                (t == SE_VERSE || t == SE_CHORUS || t == SE_DROP || t == SE_PRE);
            if (sing) {
                uint8_t s[4];
                int32_t p = x->mnt[i] + x->vsh;
                al_syl(g, al_hh(g->seed ^ ((uint32_t)g->phr[0] | (uint32_t)g->phr[1] << 8), sec * 0 + t * 64u + x->unit * 16u, i), s);
                x->sg.mode = 1;
                AL_TRACE(x, 20u, p, s[2] | s[0] << 8);
                al_sg_syl(x, g, s, (gl * (x->mln[i] > 2u ? 92u : 80u) / 100u) / CTL, p * 16);
            } else if ((x->vf & AV_ANSWER) && (x->unit & 1u) && !(lay & AR_ARP)) {   /* (v1.4.3, 5.4) the answer: the
                                                         * arp's voice */
                AL_TRACE(x, 18u, x->mnt[i], x->mln[i]);
                al_pv_on(&x->arp, x->mnt[i], 92u, gl * g->mgate / 100u, 0);
            } else {
                AL_TRACE(x, 19u, x->mnt[i], x->mln[i]);
                al_pv_on(&x->lead, x->mnt[i], 100u, gl * g->mgate / 100u, g->mel == ML_VOCAL || g->mel == ML_JAZZ ? x->mln[i] <= 2u : 0);
                x->texn = (uint8_t)x->mnt[i];
            }
        }
    /* the formula voice: the texture in the quiet sections, the lead with AF_FORM */
    x->tex = (uint8_t)((g->fl & AF_FORM) && (lay & AR_LEAD) ? 2u : t == SE_INTRO || t == SE_BREAK || t == SE_OUTRO || t == SE_BUILD || kind == AK_DRONE || kind == AK_NOISE ? 1u : 0u);
    if (x->tex == 1u) x->texn = (uint8_t)al_near(48, 1u << x->croot, 0);
    x->fst = 0;
}
/* the clock: the next step (the bar, the section; the song's end) */
static AL_SZ void al_advance(al_rx_t *x, const al_gen_t *g)
{
    x->steps++;
    if (x->rpn && x->stp + 1u == x->rps + x->rpl) { x->rpn--; x->stp = x->rps; return; }   /* (a repeat: the steps again) */
    if (++x->stp < (g->meter ? g->meter : 16u)) return;
    x->rpn = 0;
    x->stp = 0;
    if (++x->bar < SE_BARS(g->form[x->sec % 12u])) return;
    x->bar = 0;
    x->occ[SE_T(g->form[x->sec % 12u]) % SE_N]++;
    if (++x->sec >= g->nsec) { x->sec = 0; x->ended = 1; memset(x->occ, 0, sizeof x->occ); }
}

/* ---- the render: the song's voices into o (n samples, Q15 around +-20000), the events at their sample; each voice a
 * run of samples between two events (one call a voice a run: the code small, the loop tight).
 * (v1.4.7, the owner: "very far from the references; at their level") the drums are the references' own laws (DRUM-W's
 * CURVE, drumx_voice.c dw_law, as ALIEN's voices): the KICK one sine, its pitch hyperbolic, the kit's end (~45 Hz) + 66.7
 * times it / (1 + 1200 t), its level (1 - t / L)^0.5 (L: the kit's length), into atan (1.2 x) (gabber, hardcore: driven
 * x6, tan (sin)'s square): no layer, no click; the HATS six squares (400 270 261.5 185 152 102.5 Hz) and noise / 5,
 * the reference's band and high-pass, (1 - t / L)^6 (L the kit's, the open hat's twice) */
static __attribute__((noinline)) void al_dr_run(al_rx_t *x, uint32_t k, const uint16_t *K, int32_t *o, uint32_t n, int32_t drv)
{
    al_dv_t *d = &x->dv[k];
    uint32_t i, j, a = d->age, s = x->nz;
    int32_t z1 = d->z1, z2 = d->z2, env = d->env, v = d->vel;
    uint32_t ph = d->ph, inc = d->inc;
    if (!d->on) return;
    for (i = 0; i < n; i++) {
        int32_t y, e, ns;
        if (d->wt) { d->wt--; continue; }               /* (a ghost, late) */
        e = env >> 8;
        s ^= s << 13; s ^= s >> 17; s ^= s << 5;
        ns = (int32_t)(s >> 17) - 16384;
        switch (k) {
        case ADV_KICK: {                                /* (the law: Q15 inside, its level in env) */
            uint32_t L = (K[2] + (uint32_t)(drv >> 8)) * 700u;
            if (a >= L) { env = 0; y = 0; break; }
            if (!(a & 7u)) {
                uint32_t b0 = (uint32_t)d->env2;
                inc = b0 + b0 / (256u + 7u * a) * ((uint32_t)K[0] * 80u);   /* (the kit's height: 170 Hz's 66.7 x) */
                env = (int32_t)isqrt32((((L - a) << 15) / L) << 15) << 8;
            }
            ph += inc; a++;
            y = atan_clp((((sine_i(ph) * (env >> 8)) >> 15) * (4915 * (1 + (drv & 255)))) >> 12);
            if (drv & 255) y = y * 3 >> 2;
            o[i] += y * v >> 7;
            continue;
        }
        case ADV_SNARE:                                 /* a tone and noise, the noise longer */
            ph += inc; z1 += (ns - z1) >> 1;
            y = (osc_tri(ph) * (e > 16000 ? e - 16000 : 0) >> 15) + ((ns - z1) * 3 >> 1);
            env -= env >> (K[4] + 2u);
            break;
        case ADV_CLAP: {                                /* noise in a band, three quick hits then the tail */
            int32_t lo = z1 + ((9000 * z2) >> 15), hp = ns - lo - ((12000 * z2) >> 15);
            z2 = clamp(z2 + ((9000 * hp) >> 15), -65535, 65535); z1 = clamp(lo, -65535, 65535);
            y = (a < 1300u && (a % 440u) > 330u) ? 0 : z2 * 2;
            env -= env >> 10;
            break;
        }
        case ADV_HAT: {                                 /* METAL */
            uint32_t L = (uint32_t)K[5] * 2205u << (d->env2 & 1);
            int32_t nn = ((int32_t)(s >> 18) - 8192) / 5, q;
            for (j = 0; j < 6u; j++) { x->mph[j] += DW_MHZ[j] * 48696u; nn += (x->mph[j] >> 31) ? 4096 : -4096; }
            q = nn - x->mh[0] + ((8061 * (x->mh[0] - x->mh[1])) >> 12);
            x->mh[0] += (7378 * q) >> 14; x->mh[1] += (7378 * (x->mh[0] - x->mh[1])) >> 14;
            x->mh[2] += (22511 * (nn - x->mh[2])) >> 14;
            if (a >= L) { env = 0; y = 0; break; }
            if (!(a & 7u)) { int32_t u = 32768 - (int32_t)((a << 15) / L); u = (u * u) >> 15; env = ((((u * u) >> 15) * u) >> 15) << 8; }
            y = clamp(nn - x->mh[2] + (x->mh[0] - x->mh[1]) / 5, -32767, 32767);
            break;
        }
        case ADV_PERC:                                  /* a tom (a falling sine), the rim (a click), the cowbell */
            ph += inc;
            if (d->env2 == 5) { y = sine_i(ph); inc -= inc >> 11; env -= env >> 11; }
            else if (d->env2 == 6) { y = sine_i(ph) / 2 + ns / 2; env -= env >> 7; }
            else { z1 += (int32_t)(1400u * 97391u); y = ((int32_t)(ph >> 31) + (int32_t)((uint32_t)z1 >> 31)) * 9000 - 9000; env -= env >> 10; }
            break;
        default:                                        /* the crash: noise, long (reversed: swelling, then cut) */
            z1 += (ns - z1) >> 2; y = (ns - z1) / 2;
            if (d->env2) { env += env >> 11; if (env > 32000 << 8) { env = 0; } }
            else env -= env >> 13;
            break;
        }
        a++;
        o[i] += (y * e >> 15) * v >> 7;
    }
    d->age = (uint16_t)(a > 60000u ? 60000u : a);
    d->z1 = z1; d->z2 = z2; d->env = env; d->ph = ph; d->inc = inc; x->nz = s;
    if (env < 40 << 8 && !d->wt) d->on = 0;
}
/* the snare: its head (the old tone and noise, the kit's share), its BODY (two modes, 1 : 1.59, the pitch dropping
 * three semitones in ~15 ms) and its WIRES (noise in a 3 .. 8 kHz band, driven by the body ~2 ms late, longer).
 * (v1.4.7) the head is the references' SNAP (DRUM-W's CURVE, dw_law): white noise less its resonant two-pole low-pass
 * (a high-pass by subtraction), its level (1-40t)^3/3 + (1-5t)^2 min(15t,1)^1.5, a tone 100 + 200 (1-25t)^2 + 2000
 * (1-50t)^6 Hz, (1-10t)^2 x 1.7, into atan; 200 ms */
static __attribute__((noinline)) void al_sn_run(al_rx_t *x, const uint16_t *K, uint32_t kit, int32_t *o, uint32_t n)
{
    al_dv_t *d = &x->dv[ADV_SNARE];
    const uint8_t *S = AL_SNB[kit % 10u];
    uint32_t i, s = x->nz, base = (uint32_t)S[0] * 2u * 97391u;
    int32_t env = d->env, z1 = d->z1, be = x->sn2.benv, we = x->sn2.wenv, w1 = x->sn2.w1, w2 = x->sn2.w2, v = d->vel, old = AL_MUTE & 64u;
    if (!d->on) return;
    for (i = 0; i < n; i++) {
        int32_t e = env >> 8, ns, y, body, wn;
        if (d->wt) { d->wt--; continue; }               /* (v1.4.7: a ghost, late) */
        s ^= s << 13; s ^= s >> 17; s ^= s << 5;
        ns = (int32_t)(s >> 17) - 16384;
        if (old) {
            d->ph += d->inc; z1 += (ns - z1) >> 1;
            y = (osc_tri(d->ph) * (e > 16000 ? e - 16000 : 0) >> 15) + ((ns - z1) * 3 >> 1);
            env -= env >> (K[4] + 2u);
            y = (y * e >> 15) * v >> 7;
        } else {
            uint32_t sn = d->age;
            int32_t r = 0, dd, n2 = (int32_t)(s >> 16) - 32768;
            if (sn < 8820u) {
                if (!(sn & 7u)) {                       /* the envelopes (Q15), the tone's step */
                    int32_t q = (int32_t)sn, e1 = 32768 - (q << 15) / 1103, e2 = 32768 - (q << 15) / 8820, u = q >= 2940 ? 32768 : (q << 15) / 2940;
                    int32_t e6 = 32768 - (q << 15) / 882, eb = 32768 - (q << 15) / 1764, et = 32768 - (q << 15) / 4410;
                    e1 = e1 < 0 ? 0 : e1; e6 = e6 < 0 ? 0 : e6; eb = eb < 0 ? 0 : eb;
                    e1 = (((e1 * e1) >> 15) * e1) >> 15; e2 = (e2 * e2) >> 15;
                    u = (u * (int32_t)isqrt32((uint32_t)u << 15)) >> 15;
                    x->sn2.sen = e1 / 3 + ((e2 * u) >> 15);
                    e6 = (e6 * e6) >> 15; e6 = (((e6 * e6) >> 15) * e6) >> 15;
                    x->sn2.sei = (int32_t)((uint32_t)(100 + ((200 * ((eb * eb) >> 15)) >> 15) + ((2000 * e6) >> 15)) * 97391u);
                    x->sn2.sc = (((et * et) >> 15) * 55706) >> 15;
                }
                dd = n2 - x->sn2.sx + ((4665 * (x->sn2.sx - x->sn2.sy)) >> 12);
                x->sn2.sx += (7134 * dd) >> 15;
                x->sn2.sy += (7134 * (x->sn2.sx - x->sn2.sy)) >> 15;
                d->ph += (uint32_t)x->sn2.sei;
                r = atan_clp((((n2 - x->sn2.sx) >> 1) * x->sn2.sen >> 13) + ((sine_i(d->ph) * x->sn2.sc) >> 15));
                d->age = (uint16_t)(sn + 1u);
            } else env = 0;
            y = ((r >> 1) * S[6] >> 7) * v >> 7;
            x->sn2.inc -= (x->sn2.inc - base) >> 9;     /* (the pitch drop) */
            x->sn2.ph += x->sn2.inc; x->sn2.ph2 += x->sn2.inc + (x->sn2.inc >> 1) + (x->sn2.inc >> 4) + (x->sn2.inc >> 6);   /* (x 1.59) */
            body = (sine_i(x->sn2.ph) + (sine_i(x->sn2.ph2) * (be >> 8) >> 16)) * (be >> 8) >> 15;
            be -= be >> S[1];
            if (x->sn2.dly) x->sn2.dly--;
            else if (be > we) we += (be - we) >> 6;      /* (the wires follow the body, late) */
            we -= we >> S[5];
            {                                           /* (the wires' band) */
                int32_t lo = w1 + ((22700 * w2) >> 15), hp = ns - lo - ((26000 * w2) >> 15);
                w2 = clamp(w2 + ((22700 * hp) >> 15), -65535, 65535); w1 = clamp(lo, -65535, 65535);
                wn = w2;
            }
            y += ((body * S[2] >> 8) + ((wn * (we >> 8) >> 15) * S[3] >> 6)) * v >> 7;
        }
        o[i] += y;
    }
    x->nz = s; d->env = env; d->z1 = z1; x->sn2.benv = be; x->sn2.wenv = we; x->sn2.w1 = w1; x->sn2.w2 = w2;
    if (env < 40 << 8 && be < 40 << 8 && we < 40 << 8) { d->on = 0; }
}
/* a pitched voice: its table, its envelope (attack: a full ramp in 2^atk samples; decay to sus), a low-pass */
static __attribute__((noinline)) void al_pv_run(al_pv_t *v, const int8_t *w, const tsvf_t *f, uint32_t atk, uint32_t dec,
                                                int32_t sus, int32_t sub, int32_t *o, uint32_t n, uint32_t rel)
{
    uint32_t i;
    if (!v->stage && v->env <= 0) return;
    for (i = 0; i < n; i++) {
        int32_t s;
        if (v->inc != v->tinc) { int32_t dd = (int32_t)(v->tinc - v->inc) >> 7; v->inc += dd ? (uint32_t)dd : (uint32_t)(v->tinc - v->inc); }
        v->ph += v->inc;
        s = al_wt_at(w, v->ph);
        if (sub) s = (s * 3 >> 2) + (sine_i(v->ph >> 1) * sub >> 15);
        if (v->stage == 1u) { v->env += (int32_t)((32767u << 8) >> atk); if (v->env >= 32767 << 8) { v->env = 32767 << 8; v->stage = 2; } }
        else if (v->stage == 2u) v->env -= (v->env - (sus << 8)) >> dec;
        else v->env -= v->env >> rel;                   /* (v1.4.7: a chopped bar's ~1 ms) */
        if (v->gate) { if (!--v->gate) v->stage = 3; }
        else if (v->stage == 1u || v->stage == 2u) v->stage = 3;
        if (v->stage == 3u && v->env < 30 << 8) { v->env = 0; v->stage = 0; }
        s = (s * (v->env >> 8) >> 15) * v->vel >> 7;
        o[i] += f ? tsvf_lp(f, s, &v->ic1, &v->ic2) : s;
    }
}
/* (the chords: CS_HOLD 0, CS_SWELL 1, CS_DRONE 8 slow: gen_tables.c) */
static __attribute__((noinline)) void al_cv_run(al_rx_t *x, const al_gen_t *g, const int8_t *w, const int8_t *w2, int32_t mix,
                                                const int32_t *dt, const tsvf_t *f, int32_t *o, uint32_t n)
{
    al_cv_t *c = &x->ch;
    uint32_t i, j, slow = g->comp == 0u || g->comp == 1u || g->comp == 8u || mix >= 0 || AL_PAD(g), at = slow ? 14u : 8u;
    if (!c->stage && c->env <= 0) return;
    for (i = 0; i < n; i++) {
        int32_t s = 0;
        for (j = 0; j < 4u; j++) if (c->inc[j]) {       /* (a drone: two tables morphed, each voice beating its own) */
            c->ph[j] += c->inc[j] + (uint32_t)dt[j];
            s += mix < 0 ? al_wt_at(w, c->ph[j]) : al_wt_at(w, c->ph[j]) + ((al_wt_at(w2, c->ph[j]) - al_wt_at(w, c->ph[j])) * (mix >> 7) >> 8);
        }
        if (c->stage == 1u) { c->env += (int32_t)((32767u << 8) >> at); if (c->env >= 32767 << 8) { c->env = 32767 << 8; c->stage = 2; } }
        else if (c->stage == 2u) c->env -= (c->env - (20000 << 8)) >> 14;
        else c->env -= c->env >> (x->chop ? 5 : slow ? 13 : 9);
        if (c->gate && !--c->gate) c->stage = 3;
        if (c->stage == 3u && c->env < 30 << 8) { c->env = 0; c->stage = 0; }
        o[i] += tsvf_lp(f, (s >> 2) * (c->env >> 8) >> 15, &c->ic1, &c->ic2) * c->vel >> 7;
    }
}
/* a smooth random walk (Q15): a point every 2^sh of t (Q8 steps), eased between (smoothstep); its seed its own */
static int32_t al_walk(uint32_t seed, uint32_t t, uint32_t sh)
{
    uint32_t i = t >> sh, f = (t & ((1u << sh) - 1u)) >> (sh - 10u);   /* (f: 0 .. 1023) */
    int32_t a = (int32_t)(al_h(seed ^ i * 0x9E3779B9u) & 0xFFFFu) - 32768, b = (int32_t)(al_h(seed ^ (i + 1u) * 0x9E3779B9u) & 0xFFFFu) - 32768;
    int32_t u = (int32_t)((f * f * (3072u - 2u * f)) >> 20);   /* (0 .. 1023) */
    return a + ((b - a) * u >> 10);
}
/* (v14h, the owner's mix rule: "a long note over the whole mix is sidechained to the kick"; v1.4.7, the owner: "everything
 * ducks with each kick, a fast curve") the references' sidechain (ref06: k = min(64 A^3, 1), CURVE's CUBE): the bass and
 * the chords to a quarter at the kick, back as (t / R)^3 (R a third of a beat, 90 .. 250 ms: ref06's 250 at 87 BPM), the
 * lead and the arp to half; chords still held a quarter beat on: a distant pad (a high-pass at ~220 Hz, -6 dB). Each
 * chunk's gains at its ends, ramped */
static __attribute__((noinline)) int32_t al_kg(uint32_t a, uint32_t R, int32_t floor_)
{
    int32_t u = a >= R ? 32768 : (int32_t)((a << 15) / R);   /* (R under 2^17) */
    u = (((u * u) >> 15) * u) >> 15;
    return floor_ + (((32768 - floor_) * u) >> 15);
}
static __attribute__((noinline)) void al_long(al_rx_t *x, int32_t *B, int32_t *C, int32_t *L, uint32_t n)
{
    uint32_t sp = ((1u << 24) / (x->inc | 1u)) * 4u, i, a = x->kage, R = (uint32_t)clamp((int32_t)(sp / 3u), 3969, 11025);
    int32_t g0 = al_kg(a, R, 8192), d = (al_kg(a + n, R, 8192) - g0) / (int32_t)n, h = x->chp, lc = x->ch.gate > sp / 4u;
    for (i = 0; i < n; i++, g0 += d) {
        int32_t c = C[i];
        B[i] = ((B[i] >> 3) * (g0 >> 3)) >> 9;          /* (32 bits: no far call from seg2) */
        if (lc) { h += (c - h) >> 5; c = (c - h) >> 1; }   /* (~220 Hz) */
        C[i] = ((c >> 3) * (g0 >> 3)) >> 9;
        L[i] = ((L[i] >> 3) * ((g0 >> 4) + 2048)) >> 9;
    }
    x->chp = h;
    x->kage = a + n < 1u << 30 ? a + n : a;
}
static __attribute__((noinline)) void al_song(al_rx_t *x, const al_gen_t *g, uint32_t kind, int32_t *o, uint32_t n, const int8_t (*w)[64], uint32_t tr)
{
    const uint16_t *K = AL_KIT[g->kit % 10u];
    tsvf_t fb, fc, fl;
    uint32_t i, off = 0, k, pt = g->fl2 & F2_CHOPS ? 2u : g->fl2 & F2_DMOD ? 1u : 0u;   /* (v14i: the ports: CHOPS' styles,
                                                         * breakcore gabber IDM ..; DMOD's, the drones) */
    int32_t S[CTL], D[CTL], B[CTL], C[CTL], L[CTL], dm = -1, dt[4] = {0, 0, 0, 0}, sw = 32767;
    memset(S, 0, n * sizeof *S); memset(D, 0, n * sizeof *D); memset(B, 0, n * sizeof *B); memset(C, 0, n * sizeof *C); memset(L, 0, n * sizeof *L);
    if (AK_VOX(kind) || x->sg.mode) {                   /* the voice, a block at a time */
        if (kind == AK_VOICE || kind == AK_DRNVOX || (kind == AK_NOISE && (g->seed & 1u))) {
            al_sg_t *v = &x->sg;
            v->mode = 2;
            if (!v->base16) { v->base16 = (int16_t)((g->vox & 1u ? 56 : 45) * 16 + (int32_t)(g->seed >> 9 & 31u) - 16); v->decl = 40; }
            if (v->gap) v->gap--;
            else if (!v->ns) al_talk_next(x, g);
        }
        if (x->sg.ns | x->sg.av | x->sg.aa | x->sg.af | x->sg.tav || x->sg.age < 64u) {   /* (v1.4.9, CPU: a singer quiet a
                                                         * while, its formants and pitch where they glide to, not run: ~30
                                                         * lines of the flash a block on a chopped or sung station) */
            al_sg_block(x, g);
            al_sg_render(x, S, n);
        }
        if (kind == AK_VOICE || kind == AK_NOISE)          /* (a broadcast's band: 300 .. 3400 Hz) */
            for (i = 0; i < n; i++) { x->tic1 += (S[i] - x->tic1) >> 5; x->tic2 += ((S[i] - x->tic1) - x->tic2) * 3 >> 3; S[i] = x->tic2 * 3 / 2; }
    }
    tsvf_coef(&fb, (40 << 8) + (x->bass.env >> 13) * 3 + ((int32_t)g->tpos[0] << 6), 30);
    {                                                   /* a drone's motion: walks (seconds to minutes, never again the
                                                         * same) on its table's morph, its filter, each voice's beating,
                                                         * a swell */
        uint32_t tq = x->steps * 256u + (x->frac >> 16), k2;
        int32_t cut = (70 << 8) + ((int32_t)g->tpos[1] << 6) + (x->ch.env >> 15) * 4;
        if ((g->fl2 & F2_DMOD) || x->mom == MO_AMB || g->comp == 8u) {
            dm = 16384 + al_walk(g->seed, tq, 13) / 2;
            cut = (56 << 8) + al_walk(g->seed ^ 0x51u, tq, 12) / 3 + al_walk(g->seed ^ 0x7Fu, tq, 15) / 4 + (24 << 8);
            for (k2 = 0; k2 < 4u; k2++) dt[k2] = (int32_t)(x->ch.inc[k2] >> 13) * (al_walk(g->seed + k2 * 31u, tq, 12 + (k2 & 1u)) >> 12) / 8;
            sw = 22000 + al_walk(g->seed ^ 0x99u, tq, 14) / 3;
        } else if (AL_V6(g)) cut += al_walk(g->seed ^ 0x2Du, tq, 14) / 16;   /* (v1.4.9, AL_V6, the owner: "pads
                                                         * with movement") the chords' tone wandering slowly, +-8 semitones */
        tsvf_coef(&fc, clamp(cut, 30 << 8, 120 << 8), 10 + (dm >= 0 ? (al_walk(g->seed ^ 0x3u, tq, 14) + 32768) >> 11 : 0));
    }
    tsvf_coef(&fl, (84 << 8) + (x->lead.env >> 14), 20);
    while (off < n) {                                   /* the clock: events at their sample (the odd steps swung) */
        uint32_t evq = g->fl & AF_SW8 ? ((x->stp & 3u) == 2u ? x->sw : 0u) : (x->stp & 1u ? x->sw : 0u), tg;
        if (!x->fired && x->frac >= evq) { x->fired = 1; al_step_ev(x, g, kind); continue; }
        if (x->frac >= 1u << 24) { x->frac -= 1u << 24; x->fired = 0; x->rq = 0; al_advance(x, g); continue; }
        if (x->fired && x->rq && x->frac >= 1u << 23) {   /* (glitch: the lanes hit again at the half step) */
            uint32_t l;
            for (l = 0; l < 4u; l++) if (x->rq >> l & 1u) al_drum_hit(x, l, l == 3u ? 28u + (x->nz & 31u) : 90u, g);
            x->rq = 0;
            continue;
        }
        tg = x->fired ? (x->rq && x->frac < 1u << 23 ? 1u << 23 : 1u << 24) : evq;
        k = x->inc ? (tg - x->frac + x->inc - 1u) / x->inc : n - off;
        if (k < 1u) k = 1;
        if (k > n - off) k = n - off;
        for (i = 0; i < ADV_N; i++)
            if (i == ADV_SNARE) al_sn_run(x, K, g->kit, D + off, k);
            else al_dr_run(x, i, K, D + off, k, ((g->fl2 & F2_GABBER) || x->mom == MO_HARD ? 5 : 0) | (g->fl2 & F2_CHOPS ? (2u + (g->kit % 10u != 8u) + !(g->fl2 & F2_GABBER)) << 8 : 0));
        al_pv_run(&x->bass, w[0], &fb, 6, 12, 22000, g->fl & AF_NODRUM ? 16000 : 32767, B + off, k, x->chop ? 5u : 9u);   /* (v14i: the ports' sub up;
                                                         * v1.4.7: every station with drums, the references' sub) */
        al_cv_run(x, g, w[1], w[3], dm, dt, &fc, C + off, k);
        al_pv_run(&x->lead, w[2], &fl, 7, 13, 26000, 0, L + off, k, x->chop ? 5u : 9u);
        al_pv_run(&x->arp, w[3], 0, 4, 10, 6000, 0, L + off, k, x->chop ? 5u : 9u);
        if (!(g->fl & AF_NODRUM)) al_long(x, B + off, C + off, L + off, k);   /* (v14h) the long-note rule; (v1.4.7) the
                                                         * references' sidechain, every station with drums */
        x->frac += k * x->inc;
        off += k;
    }
    al_cho_render(x, S, n);                              /* the choir, with the voice */
    if (sw != 32767) for (i = 0; i < n; i++) C[i] = C[i] * (sw >> 4) >> 11;
    {                                                   /* crush: the bar's rate and bits swept down (glitch) */
        uint32_t L2 = g->meter ? g->meter : 16u, on = x->gl >= 4u && ((g->fl2 & F2_CRUSH) || x->mom == MO_GLITCH) &&
                      (al_hh(g->seed, x->sec * 64u + x->bar, 9u) & 3u) == 0u;
        x->cr = (uint8_t)(on ? 1u + x->stp * 12u / L2 : 0u);
    }
    for (i = 0; i < n; i++) {
        int32_t d = D[i], b = B[i], c = C[i], l = L[i];
        if (AL_MUTE) { if (AL_MUTE & 1u) d = 0; if (AL_MUTE & 2u) b = 0; if (AL_MUTE & 4u) c = 0; if (AL_MUTE & 8u) l = 0; if (AL_MUTE & 16u) S[i] = 0; }
        {
            int32_t m = pt == 2 ? d + (b * 5 >> 1) + (c >> 2) + (l >> 2) : pt ? (d * 3 >> 2) + (b << 1) + (c >> 1) + (l * 3 >> 2) :
                        (d * 3 >> 2) + (b * 3 >> 1) + (c * 3 >> 2) + (l * 3 >> 2);   /* (v1.4.7: the bass up, x 1.25 / 1.5) */   /* (v14i: the ports' balance: the kick and the sub
                                                         * up, the chords and leads down, as the approved stations) */
            if (kind == AK_VOICE) m >>= 2; else if (kind == AK_DRNVOX) m >>= 1;   /* (TALK: the song a bed under the voice) */
            m += pt == 2 ? S[i] >> 1 : S[i];
            if (pt == 2) {                              /* (v14i) the stations' cuts: everything to silence for 2 .. 3 steps */
                x->cg += x->cut ? -x->cg >> 5 : (32767 - x->cg) >> 6;
                m = (m >> 3) * x->cg >> 12;
            }
            if (x->cr) {                                /* (held a few samples, the low bits gone) */
                if (++x->crc > (x->cr >> 1)) { x->crc = 0; x->crh = m & ~((1 << (4 + x->cr)) - 1); }
                m = x->crh;
            }
            if (x->mom == MO_HARD) m = softclip(m * 2) * 2 / 3;   /* (hardcore: everything pushed) */
            o[i] += m;
        }
    }
    (void)tr;
}

/* ---- the formula voice (the part's MATH slot: a hybrid of the bank's formulas, compiled on the main loop) */
static uint32_t al_subst(char *o, uint32_t cap, const char *s, const char *with)   /* each lone `t` -> with */
{
    uint32_t n = 0;
    const char *p, *w;
    for (p = s; *p && n + 1u < cap; p++) {
        int lone = *p == 't' && (p == s || !gq_word(p[-1])) && !gq_word(p[1]);
        if (lone) for (w = with; *w && n + 1u < cap; w++) o[n++] = *w;
        else o[n++] = *p;
    }
    o[n] = 0;
    return !*p;
}
static void al_cat(char *o, uint32_t cap, const char *a) { str_cat(o, a, cap - str_len(o)); }
#define AL_SCRATCH 968u                                 /* (al_text's room: A, B, the cross-fed text, the result) */
static void al_text(const al_gen_t *g, char *o, uint32_t cap, char *sc)   /* sc: 712 B of scratch */
{
    char *A = sc, *B = sc + 256;
    char w[48];
    uint32_t op = g->op & 7u, n;
    n = fvm_bank_to(g->fa % FVM_NBYTE, A); A[n] = 0;
    n = fvm_bank_to(g->fb % FVM_NBYTE, B); B[n] = 0;
    o[0] = 0;
    if (op == 0u || str_len(A) + str_len(B) + 16u >= cap) { str_cpy(o, A, cap); return; }
    if (op == 5u) {                                     /* a time warp */
        str_cpy(w, "(t*", sizeof w); fmt_cat(w, 3 + (int32_t)(g->sh & 3u)); al_cat(w, sizeof w, ">>");
        fmt_cat(w, 1 + (int32_t)(g->sh & 1u)); al_cat(w, sizeof w, ")");
        if (!al_subst(o, cap, A, w)) str_cpy(o, A, cap);
        return;
    }
    al_cat(o, cap, "("); al_cat(o, cap, A); al_cat(o, cap, ")");
    al_cat(o, cap, op == 1u ? "^" : op == 2u ? "|" : op == 3u ? "+" : op == 4u ? "^" : "-");
    al_cat(o, cap, "(("); al_cat(o, cap, B); al_cat(o, cap, ")");
    if (op == 2u || op == 4u) { al_cat(o, cap, ">>"); fmt_cat(o + str_len(o), (int32_t)(1u + g->sh % 5u)); }
    al_cat(o, cap, ")");
}
/* compile and judge into w (0: refused); the judge: some variety over a stretch of t */
static int al_compile(gq_work_t *w, const char *s)
{
    uint32_t T[32], Y[32], k, d = 0, a, b;
    fvm_env_t en;
    if (fvm_compile(&w->cc, FVM_FULL(&w->pg), s, str_len(s), 0) || w->pg.p.nstate > LOFI_NSTATE) return 0;
    if (w->pg.p.ty == FT_FIX) return 0;                 /* (BYTE's: a byte a sample) */
    memset(&en, 0, sizeof en); memset(w->st, 0, sizeof w->st);
    for (k = 0; k < 32u; k++) T[k] = k * 997u + 4096u;
    en.arr[FA_T] = T; en.state = w->st;
    formula_run_r(&w->pg.p, &en, &w->sc, 32, Y);       /* (through a register: its reach) */
    a = Y[0] & 255u; b = a;
    for (k = 1; k < 32u; k++) { uint32_t y = Y[k] & 255u; d += y != (Y[k - 1u] & 255u); a = y < a ? y : a; b = y > b ? y : b; }
    return d >= 6u && b - a >= 24u;
}
static void al_music(gq_work_t *w, uint32_t tr)
{
    al_rt_t *r = &al_rt[tr];
    char *sc = (char *)(void *)(w + 1), *txt = sc + 712;   /* (the project scratch past the compiler's work: project.c) */
    al_text(&r->g, txt, 256, sc);
    if (!al_compile(w, txt)) {                          /* refused: A alone, else a plain saw */
        uint32_t n = fvm_bank_to(r->g.fa % FVM_NBYTE, txt); txt[n] = 0;
        if (!al_compile(w, txt)) { str_cpy(txt, "t*(t>>10&5)", 256); if (!al_compile(w, txt)) return; }
    }
    MATH_PUBLISH_LOCK();
    {
        fvm_prog_t *d = lofi_slot(tr);
        fvm_ins_t *ins = d->ins;
        memcpy(ins, w->pg.ins, w->pg.p.n * sizeof *ins);
        *d = w->pg.p; d->ins = ins; d->cap = FVM_MAXINS;
        lofi_prg_id[tr] = r->want;
        r->pid = r->want;
    }
    MATH_PUBLISH_UNLOCK();
}

/* ---- the captures: the part's COMB line */
static al_gen_t *al_cap(uint32_t tr, uint32_t k) { return (al_gen_t *)(void *)comb_buf[tr % NTRK] + k % AL_NCAP; }
static const uint8_t *al_cap_get(uint32_t tr, uint32_t k) { return al_valid(al_cap(tr, k)) ? (const uint8_t *)al_cap(tr, k) : 0; }
static void al_cap_put(uint32_t tr, uint32_t k, const uint8_t *b)
{
    al_gen_t *g = al_cap(tr, k);
    if (b) memcpy(g, b, sizeof *g);
    if (!b || !al_valid(g)) memset(g, 0, sizeof *g);
    else if (g->ver < 4u) al_v4(g);
}
static void al_caps_clear(uint32_t tr) { memset(comb_buf[tr % NTRK], 0, AL_NCAP * sizeof(al_gen_t)); }
static uint32_t al_caps_mask(uint32_t tr)
{
    uint32_t k, m = 0;
    for (k = 0; k < AL_NCAP; k++) m |= (uint32_t)(al_cap_get(tr, k) != 0) << k;
    return m;
}

/* ---- the FX choke (fx.c fx_choke_go): the returns to silence in 3 ms, the lines cleared, open again at the next press */
static void fx_choke_go(void);
static void fx_choke_open(void);

/* ---- the keys (seq.c key_on / key_off through clay.c clay_kb): the selected ALIEN part's. A white: its capture played
 * as a sample (held: it sounds; let go: it chokes), the release the main loop's (capture); a black: an action */
enum { AE_SEEKD = 1, AE_SEEKU, AE_BLEED, AE_CORR, AE_FREEZE, AE_EVOLVE, AE_KEEP, AE_UNDO, AE_CLD, AE_CLU, AE_SHIFT, AE_RADIO,
       AE_WRITE };   /* (v1.4.2) SHIFT + EVOLVE: RADIO ON / OFF; SHIFT + KEEP: ALIEN WRITE's card */
static const uint8_t AL_BK[27] = {0, AE_SEEKD, 0, AE_SEEKU, 0, AE_BLEED, 0, 0, AE_CORR, 0, AE_FREEZE, 0, 0, AE_EVOLVE, 0,
                                  AE_KEEP, 0, AE_UNDO, 0, 0, AE_CLD, 0, AE_CLU, 0, 0, AE_SHIFT, 0};
/* (v14h, the owner) KEYS (P_AORDER on ALIEN): SLICE (0) a white its capture, CHROM (1) every key the capture KEYS edits
 * (es) at its note (C4 = +0); both mono, the last key held sounding. OCT+ held + a white: REC (what plays now into it),
 * OCT- held + a white: ERASE (ui_input.c: OCT alone the octave, when let go). SLICE recording: the white as a step's note
 * (36 + the white, as DRUM's lanes), the step then plays it */
static volatile uint8_t al_octh, al_octu;
static uint8_t al_ob[2] = {31u, 31u};                   /* (v141) OCT- OCT+'s matrix bits (ui_input.c puts them: panel.btn) */               /* OCT- (1) / OCT+ (2) held on an ALIEN part; a pad pressed under it */
static int al_oct(uint32_t up, int no)                  /* (ui_input.c) OCT pressed: 1 an ALIEN part's (held) */
{
    uint8_t h = (uint8_t)(!no && trk[song.sel % NTRK].eng_req == ENGI_ALIEN && !song.grid ? 2u - !up : 0u);
    if (h != al_octh) al_octu = 0;                      /* (v141: a white already taken under this hold, al_kb: kept) */
    al_octh = h;
    return al_octh != 0;
}
static void al_ev1(al_rt_t *r, uint32_t e) { if (r->evn < 4u) r->ev[r->evn++] = (uint8_t)e; }
static AL_SZ int al_kb(uint32_t k, track_t *t, int op)
{
    uint32_t tr = song.sel % NTRK, b, ch, i, j = 0, top;
    al_rt_t *r = &al_rt[tr];
    if (t != &trk[tr] || t->eng_req != ENGI_ALIEN || song.grid || k >= 27u)
        return 0;
    b = AL_BK[k]; ch = t->p[P_AORDER] != 0;
    kb_on[k] = (uint8_t)op; kb_sn[k] = 0;
    if (b && !ch) {                                     /* a black: an action */
        if (b == AE_SHIFT) r->shift = (uint8_t)op;
        else if (b == AE_BLEED || b == AE_CORR || b == AE_FREEZE) r->fx = (uint8_t)(op ? r->fx | 1u << (b - AE_BLEED) : r->fx & ~(1u << (b - AE_BLEED)));
        if (op && r->shift && (b == AE_EVOLVE || b == AE_KEEP)) al_ev1(r, b == AE_EVOLVE ? AE_RADIO : AE_WRITE);   /* (v1.4.2:
                                                         * the main loop says it, al_poll) */
        else if (op) { al_ev1(r, b); clay_kev(tr, 6u, b, r->sel, 1u); }
        else if (clay_ke.kind == 6u) clay_ke.held = 0;
        return 1;
    }
    if (op && !al_octh) {                               /* (v141) OCT held, not yet seen by the UI (the FM-1's main loop
                                                         * drawing a frame, no ui_input meanwhile; the keys are the audio
                                                         * block's): read here, the hold the UI's when it comes (al_oct) */
        uint32_t o = (fm1_in.buttons >> al_ob[0] & 1u) | (fm1_in.buttons >> al_ob[1] & 1u) << 1;
        if (o == 1u || o == 2u) al_octh = (uint8_t)o;
    }
    if (op && (al_octh || r->shift)) {                  /* (OCT+ REC, OCT- or SHIFT ERASE: a white's) */
        al_octu = 1;
        if (!b) al_ev1(r, (al_octh == 2u ? 0x50u : 0x40u) | key_place(k));
        return 1;
    }
    top = r->ksn ? r->ks[r->ksn - 1u] : 0u;             /* (mono: the last key held sounds) */
    for (i = 0; i < r->ksn; i++) if (r->ks[i] != k + 1u) r->ks[j++] = r->ks[i];
    if (op && j < 4u) r->ks[j++] = (uint8_t)(k + 1u);
    r->ksn = (uint8_t)j;
    if (!op && top != k + 1u) return 1;                 /* (not the one sounding) */
    if (!op && j) { k = r->ks[j - 1u] - 1u; op = 1; }   /* (the key under it, again) */
    i = ch ? k : key_place(k);
    if (op && !ch) {
        r->hold = (uint8_t)(i + 1u); r->turned = 0; last_note = (uint8_t)(36u + i);
        if (rec_on(t) && song.playing) rec_note(t, 36u + i, 100u);
    }
    if (!op && r->cap) { r->choke = 1; fx_choke_go(); } /* (the sample let go: silence now, its sends', the returns') */
    al_ev1(r, (ch ? (op ? 0x80u : 0xA0u) : op ? 0x20u : 0x30u) | i);
    return 1;
}
/* the card: what the key did (clay.c clay_card_text) */
static const char *const AL_ACT_N[] = {"", "SEEK <", "SEEK >", "BLEED", "CORRUPT", "FREEZE", "NEXT SONG", "KEEP", "UNDO",
                                      "CALMAR", "AGITAR", "SHIFT", "REC W", "W", "BORRADO W", "EMPTY"};
static int al_card(char *a, char *b)
{
    const al_rt_t *r = &al_rt[clay_ke.tr % NTRK];
    uint32_t c = clay_ke.a % 16u;
    str_cpy(a, AL_ACT_N[c], 24);
    if (c >= 12u) fmt_cat(a, (int32_t)clay_ke.b + 1);  /* (v14h: REC W1, BORRADO W1, W1; its semitones: the panel's
                                                         * header, al_draw) */
    if (c == 9u || c == 10u) { str_cat(a, " ", 24 - str_len(a)); str_cat(a, al_word(1, trk[clay_ke.tr % NTRK].p[P_E1]), 24 - str_len(a)); }
    str_cpy(b, al_sty_name(r->g.sty), 40);
    str_cat(b, " \xB7 ", 40 - str_len(b)); str_cat(b, AL_KIND_N[r->g.kind % AK_N], 40 - str_len(b));
    if (c == 12u) str_cat(b, " \xB7 128 B", 40 - str_len(b));
    if (c == 7u) str_cpy(b, "THE LAYER BAKED IN THE PART", 40);
    return 1;
}

/* ---- KEEP: the station's layer baked into the part (sends, tone, MOD routes); UNDO the project's undo */
static void (*const al_undo_mark)(void);
static int (*const al_undo_do)(void);
static void (*const al_say)(const char *s);            /* (v1.4.2: alien_comp.c, ui.c ui_message; a build of the sound
                                                         * alone, none) */
static void (*const al_write_f)(uint32_t tr);          /* (v1.4.2) alien_write.c: ALIEN WRITE's card */
static void al_keep(track_t *t, al_rt_t *r)
{
    static const uint8_t MSRC[AS_N] = {MS_LFO, MS_LFO, MS_NOISE, MS_ENV, MS_STEP};
    static const uint8_t MDST[AD_N] = {MD_CUT, MD_PITCH, MD_AMP, MD_SHP, MD_PAN, MD_REV, MD_DLY, MD_E1 + 5u};
    const al_gen_t *g = &r->g;
    uint32_t k, lay = g->layer;
    if (al_undo_mark) al_undo_mark();
    MATH_PUBLISH_LOCK();
    if (lay & AL_LFX)
        for (k = 0; k < 3u; k++) t->p[P_REV - (k == 1u) - 2 * (k == 2u)] =
            (int16_t)clamp(t->p[P_REV - (k == 1u) - 2 * (k == 2u)] + g->snd[k], 0, 127);
    t->p[P_FCUT] = (int16_t)g->cut; t->p[P_FRES] = (int16_t)g->res;
    if (lay & AL_LMOD)
        for (k = 0; k < 3u; k++) {
            uint32_t sl;
            for (sl = 0; sl < 4u && t->p[P_M1SRC + 3u * sl]; sl++) {}
            if (sl == 4u || !g->mod[k][1]) continue;
            t->p[P_M1SRC + 3u * sl] = MSRC[(g->mod[k][0] & 7u) % AS_N];
            t->p[P_M1DST + 3u * sl] = MDST[(g->mod[k][0] >> 3) % AD_N];
            t->p[P_M1AMT + 3u * sl] = (int16_t)(int8_t)g->mod[k][1];
        }
    MATH_PUBLISH_UNLOCK();
}

/* ---- the main loop's ALIEN work (engines.c math_poll_ws) */
static void al_from_func(track_t *t)                    /* a MATH WAVE FUNC (a store's, the editor's): ALIEN */
{
    uint32_t k;
    MATH_PUBLISH_LOCK();
    t->eng_req = ENGI_ALIEN;
    t->preset = 0;
    for (k = 0; k < 8u; k++) t->p[P_E0 + k] = ENG_ALIEN.edit[k].def;
    t->p[P_ARATE] = 1;                                  /* (v1.4.2) RADIO ON */
    MATH_PUBLISH_UNLOCK();
}
static void al_from_func_p(int16_t *p) { for (uint32_t k = 0; k < 8u; k++) p[P_E0 + k] = ENG_ALIEN.edit[k].def; p[P_ARATE] = 1; }
/* the tempo a song plays at: its own (the radio stopped), or the transport's, by half or double the nearer its own */
static uint32_t al_bpm(const al_gen_t *g)
{
    uint32_t b = g->bpm ? g->bpm : 120u, p;
    if (!song.playing) return b;
    p = (uint32_t)clamp(song.g[G_BPM], 20, 300);
    if (p * 2u <= b + b / 3u) p *= 2u; else if (p >= b * 2u - b / 3u) p /= 2u;
    return p;
}
static uint32_t al_dkn(const track_t *t)               /* the dial and the knobs that make the station */
{
    uint32_t d = (uint32_t)(t->p[P_E0] + 128) & 255u;   /* (DIAL, then CLIMATE WEIRD VOICES WORLD, 6 bits each) */
    return d | (uint32_t)clamp(t->p[P_E1], 0, 127) >> 1 << 8 | (uint32_t)clamp(t->p[P_E2], 0, 127) >> 1 << 14 |
           (uint32_t)clamp(t->p[P_E3], 0, 127) >> 1 << 20 | (uint32_t)clamp(t->p[P_E4], 0, 127) >> 1 << 26;
}
static void al_radio(al_rt_t *r, uint32_t kd, uint32_t songn)   /* the dial's station, its song songn */
{
    if (al_gen_f && bt_hw_seg()) al_gen_f(&r->g, kd, songn);   /* (v1.4b3: the second segment's, al_gen; missing: a
                                                         * silent station, as without the composer) */
    else memset(&r->g, 0, sizeof r->g);
    r->sel = 0xFFu; r->cap = 0;
    r->want = (uint16_t)(0x800u | (++r->kw & 0x3FFu));
}
/* ---- (v14h, the owner) a capture's START SPEED TRANSP BEND SEND: its own bytes (v4); the part's knobs on CAP EDIT /
 * CAPTURA (the ARP's slots on ALIEN, params.c AL_CD) what sounds while a capture plays (the radio: none of them). A
 * capture played (a key, a step) puts its bytes on the knobs (the patch's value: a step's lock on one stays, and is
 * put back to it); a knob turned writes the capture played last (es) */
enum { AC_ST, AC_SP, AC_TP, AC_BD, AC_SN };
static const uint8_t AC_ID[5] = {P_AHOLD, P_AOCT, P_ASWING, P_AGATE, P_APROB};
static const uint8_t AL_SPN[7] = {1, 2, 3, 1, 4, 3, 2}, AL_SPD[7] = {2, 3, 4, 1, 3, 2, 1};   /* SPEED x1/2 .. x2 */
/* a capture's byte as its knob's value and back: the byte the knob's offset from its neutral (0: as before); START's
 * the high nibble (its low the step it was taken on), SPEED's the low (bit 7 the odd bar) */
static const uint8_t AC_OF[5] = {__builtin_offsetof(al_gen_t, cst), __builtin_offsetof(al_gen_t, csp), __builtin_offsetof(al_gen_t, ctp), __builtin_offsetof(al_gen_t, cbd), __builtin_offsetof(al_gen_t, csnd)};
static const int8_t AC_NE[5] = {0, 1, 0, 64, 127}, AC_LO[5] = {0, -2, -24, 40, 0}, AC_HI[5] = {15, 4, 24, 88, 127};
static AL_SZ int32_t al_g2p(const al_gen_t *g, uint32_t i)
{
    int32_t b = ((const uint8_t *)g)[AC_OF[i]];
    b = i == AC_ST ? b >> 4 : i == AC_SP ? ((b & 15) ^ 8) - 8 : (int8_t)b;
    return i >= AC_BD ? AC_NE[i] - b : AC_NE[i] + b;
}
C2_FN static void al_p2g(al_gen_t *g, uint32_t i, int32_t v)   /* (the second segment's: al_csync, behind bt_hw_seg()) */
{
    uint8_t *p = (uint8_t *)g + AC_OF[i];
    v = clamp(v, AC_LO[i], AC_HI[i]);
    v = i >= AC_BD ? AC_NE[i] - v : v - AC_NE[i];
    *p = (uint8_t)(i == AC_ST ? (*p & 15) | v << 4 : i == AC_SP ? (*p & 0x80) | (v & 15) : v);
}
static int al_mot(uint32_t tr, uint32_t id) { return (int)(motion_active[tr % NTRK][id / 32u] >> (id % 32u) & 1u); }
/* m 0: a knob turned (not a lock's, nor automation's) writes the capture es; 1: its bytes on the knobs (the patch's
 * value: a step's lock stays, and is put back to them); 2: the knobs into it (REC: the radio's none) */
static void al_csync(track_t *t, uint32_t tr, al_rt_t *r, uint32_t m)
{
    al_gen_t *c = al_cap(tr, r->es);
    uint32_t i, id;
    if (r->es >= AL_NCAP || !al_valid(c) || !bt_hw_seg()) return;
    for (i = m == 2u; i < 5u; i++) {
        int32_t v = t->p[id = AC_ID[i]];
        if (m == 2u) al_p2g(c, i, r->cap ? v : AC_NE[i]);
        else if (al_mot(tr, id)) continue;
        else if (m) {
            t->p[id] = (int16_t)(v = al_g2p(c, i));
            if (motion_base_valid >> tr & 1u) motion_base[tr][id] = (int16_t)v;
        } else if (v != r->pv[i]) { al_p2g(c, i, v); r->lv[i] = (int8_t)v; }
        r->pv[i] = (int8_t)t->p[id];
    }
    c->sum = al_sum(c);
}
static void al_play(track_t *t, al_rt_t *r, uint32_t tr, uint32_t k, int32_t kt)   /* capture k plays from its place, kt
                                                         * semitones */
{
    uint32_t i;
    r->es = (uint8_t)k; al_csync(t, tr, r, 1u);
    for (i = 0; i < 5u; i++) r->lv[i] = (int8_t)t->p[AC_ID[i]];
    if (!r->cap && r->rx) r->rsteps = al_rx(r->rx - 1u).steps;
    memcpy(&r->g, al_cap(tr, k), sizeof r->g);
    r->sel = (uint8_t)k; r->cap = 1; r->start = 2; r->smp = 1; r->kt = (int8_t)kt;
    r->want = (uint16_t)(0x800u | (++r->kw & 0x3FFu));
    clay_kev(tr, 6u, 13u, k, 1u);
}
static void al_let(al_rt_t *r, uint32_t kd)              /* let go: silence (3 ms: the output, its sends, the returns), the
                                                         * radio back */
{
    r->kt = 0;
    if (r->cap) {
        if (!r->choke) { r->choke = 1; fx_choke_go(); }
        r->cap = 0; al_radio(r, kd, r->g.songn); r->start = 1;
    }
}
static void al_rec(track_t *t, al_rt_t *r, uint32_t tr, uint32_t k)   /* what plays now into capture k, where the song is
                                                         * (its step), the knobs' values with it */
{
    al_gen_t c = r->g;
    if (r->rx && (!r->roff || !r->start)) {           /* (v1.4.2: the radio OFF, no preview started: the station's start) */
        const al_rx_t *y = &al_rx(r->rx - 1u);
        c.pos = (uint8_t)((y->sec & 15u) << 4 | (y->bar & 15u));
        c.cst = 0; c.csp = (uint8_t)((c.csp & 15u) | (y->bar & 1u) << 7);
    }
    c.sum = al_sum(&c);
    al_cap_put(tr, k, (const uint8_t *)&c);
    r->es = (uint8_t)k; al_csync(t, tr, r, 2u);
    clay_kev(tr, 6u, 12u, k, 0u);
}
/* (v1.4.9) a bar worth starting on: drums, the kick (or a hard moment's) and something with it; no drums, a tone; a talk,
 * the field radio: any. Loose (a song whose next 32 bars have no kick: its ambient moments): a tone, or drums */
static AL_SZ uint32_t al_has(const al_gen_t *g, uint32_t sec, uint32_t bar, uint32_t dens, uint32_t loose)
{
    uint32_t l = al_layers(g, sec, bar, dens), tone = l & (AR_BASS | AR_CHORD | AR_LEAD | AR_ARP);
    if (g->kind == AK_VOICE || g->kind == AK_NOISE) return 1u;
    if ((g->fl & AF_NODRUM) || loose) return tone || (l & (AR_KICK | AR_SNARE));
    return ((l & AR_KICK) || al_moment(g, sec) == MO_HARD) && (tone || (l & AR_SNARE));
}
static AL_SZ uint32_t al_snap(const al_gen_t *g, const al_rx_t *x)   /* two bars at a time (the motif whole) to it: how many */
{
    uint32_t pass, k, s, b, ns = g->nsec ? g->nsec : 1u;
    for (pass = 0; pass < 2u; pass++)
        for (k = 0, s = x->sec, b = x->bar; k < 16u; k++) {
            if (al_has(g, s, b, x->dens, pass)) return k;
            if ((b += 2u) >= SE_BARS(g->form[s % 12u])) { b = 0; s = (s + 1u) % ns; }
        }
    return 0;
}
/* the next receiver (al_stg.x) set on the station in r->g, every state clean, at its place: a capture's; the radio's back
 * after a capture (where it would be by now); a station tuned in (where its song is by now, from the clock); its song's
 * start. (v1.4.9) The main loop's whole (the audio takes it ready, al_take); a station tuned in (the dial, RADIO ON) on
 * the next bar worth starting on (al_has: no dead lead-in, a downbeat with its kick); every start's first step its chord
 * struck, its pads and choir already in (fst) */
static AL_SZ void al_rx_build(uint32_t tr, al_rt_t *r)
{
    al_rx_t *x = &al_stg.x;
    const al_gen_t *g = &r->g;
    uint32_t pos = r->cap ? g->pos : 0u, i, k, bl = g->meter ? g->meter : 16u, snap = r->tun;
    memset(x, 0, sizeof *x);
    x->tr = (uint8_t)tr;
    if (al_prep_f && bt_hw_seg()) al_prep_f(x, g, tr);   /* (the second segment's: al_rx_prep) */
    al_ladder(x, &trk[tr], g);
    x->sec = (uint8_t)((pos >> 4) % (g->nsec ? g->nsec : 1u));
    x->bar = (uint16_t)((pos & 15u) % SE_BARS(g->form[x->sec]));
    x->bar &= (uint16_t)~1u;                            /* (a unit's start: the motif whole) */
    x->nz = g->seed | 1u; x->sg.nz = g->seed * 7u | 1u;
    x->inc = al_bpm(g) * 25363u / 1000u;
    x->sw = (uint32_t)g->swing * ((1u << 24) / 100u);
    x->dens = (uint8_t)clamp(trk[tr].p[P_E6], 0, 127);
    x->on = 1; x->fst = 1; x->cg = 32767;               /* (the cuts' gain open: no fade in) */
    al_stg.s0 = al_stg.p0 = 0;
    if (r->tun) {                                       /* (a radio's song already going: its place from the clock) */
        uint32_t n2 = (mns_clk * 7u + (r->g.seed >> 7)) % 1500u;
        for (k = 0; k < n2 && !x->ended; k++) al_advance(x, g);
        x->ended = 0; x->bar &= (uint16_t)~1u; x->stp = 0;
        r->tun = 0;
    }
    if (r->start == 2u) {                               /* (v14h) a capture: from its step (and START's bars on), its transport
                                                         * place kept (its steps run from there) */
        uint32_t n = ((uint32_t)r->lv[AC_ST] & 15u) * bl + (r->g.cst & 15u) + (r->g.csp >> 7) * bl, q;
        for (i = 0; i < n && !x->ended; i++) al_advance(x, g);
        x->ended = 0; al_stg.s0 = x->stp; x->rsv = 1;
        if (song.playing) {                             /* (lofi_sync in RAM: through a register, past a call's reach) */
            uint32_t (*ls)(uint32_t *) = lofi_sync;
            FM1_OPAQUE(ls);
            al_stg.p0 = ls(&q) & ~2047u;
        }
    } else if (r->rsteps) {                             /* (the radio back: where it would be by now) */
        for (k = 0; k < r->rsteps % 2048u && !x->ended; k++) al_advance(x, g);
        x->ended = 0; r->rsteps = 0;
    }
    for (k = snap ? al_snap(g, x) * 2u * bl : 0u; k; k--) al_advance(x, g);
    x->ended = 0;
    x->sv = 0;                                          /* (the owner: "generations start with their transients": no static
                                                         * of its own, no fade in; a station turned to carries the old's) */
}
/* (v1.4.9) the audio: the receiver built takes the old one's place (the formula voice's clock and the choir clean); the
 * static carried over (a station's, under it) */
static AL_SZ void al_take(al_rt_t *r, al_rx_t *x, voice_t *v)
{
    int32_t sv = x->on ? x->sv : 0, s1 = x->sic1, s2 = x->sic2;
    memcpy(x, &al_stg.x, sizeof *x);
    memset(&AL_CH(x), 0, sizeof(al_ch_t));
    memset(v->s, 0, sizeof v->s);
    if (al_stg.cap) { r->s0 = al_stg.s0; r->p0 = al_stg.p0; fx_choke_open(); }
    else { x->sv = sv; x->sic1 = s1; x->sic2 = s2; x->fade = 32767; }   /* (a station: its downbeat at its first sample,
                                                         * whole; the static it was tuned through going off over it) */
    r->choke = 0;
    al_stg.st = 0;
}
static __attribute__((noinline)) void al_poll(gq_work_t *w)
{
    uint32_t tr;
    if (al_stg.st == 3u) al_stg.st = 0;                 /* (v1.4.9) given up a pass ago: free */
    else if (al_stg.st == 2u) {                         /* (a part that is not sounding, or has not taken it in ~250 ms:
                                                         * given up, its start back to it) */
        uint32_t qt = al_stg.tr % NTRK;
        al_rt_t *q = &al_rt[qt];
        if (trk[qt].eng_req == ENGI_ALIEN && q->rx && q->want == al_stg.want && !trk[qt].v[0].active)
            al_take(q, &al_rx(q->rx - 1u), &trk[qt].v[0]);   /* (its voice not sounding: no audio on it, taken here, as
                                                         * v1.4.8 built it here) */
        else if (!(trk[qt].v[0].active && trk[qt].eng_req == ENGI_ALIEN && q->rx && (uint8_t)((fm1_ms >> 4) - al_stg.age) < 16u)) {
            al_stg.st = 3;
            if (q->want == al_stg.want && !q->start) q->start = al_stg.kind;
        }
    }
    for (tr = 0; tr < NTRK; tr++) {
        track_t *t = &trk[tr];
        al_rt_t *r = &al_rt[tr];
        al_rx_t *x;
        uint32_t kd, e, i, want;
        if (t->eng_req != ENGI_ALIEN) {
            if (r->rx) { al_rx(r->rx - 1u).on = 0; al_rx(r->rx - 1u).tr = 0xFFu; }
            r->init = 0; r->rx = 0;
            continue;
        }
        kd = al_dkn(t);
        if (!r->init) {                                 /* (a part becoming ALIEN: its state from zero, the dial's station) */
            MATH_PUBLISH_LOCK();
            fvm_asks[NTRK + tr].pg = 0;
            MATH_PUBLISH_UNLOCK();
            memset(r, 0, sizeof *r);
            r->init = 1;
            al_radio(r, kd, 0);
            r->knobs = kd; r->start = 1; r->es = 0xFFu;
            for (i = 0; i < 5u; i++) r->pv[i] = (int8_t)t->p[AC_ID[i]];
            wt_key[tr][0] = 0; wt_bkey[tr][0] = 0;      /* (WAVE's table: ALIEN's timbres now, WAVE draws its own again) */
        }
        for (i = 0; i < r->evn && i < 4u; i++) {      /* the keys' events */
            e = r->ev[i];
            if (e >= 0x80u) {                           /* CHROM: a key down (the capture KEYS edits at its note; none: the
                                                         * radio moved), up (let go) */
                uint32_t k = e & 31u;
                if (e & 0x20u) al_let(r, kd);
                else if (r->es < AL_NCAP && al_cap_get(tr, r->es)) al_play(t, r, tr, r->es, (int32_t)kb_note[k] - 60);
                else r->kt = (int8_t)(kb_note[k] - 60);
                continue;
            }
            if (e >= 0x20u) {
                uint32_t k = e & 15u;
                if ((e & 0xF0u) == 0x40u) { al_cap_put(tr, k, 0); clay_kev(tr, 6u, 14u, k, 0u); if (r->es == k) r->es = 0xFFu; }
                else if ((e & 0xF0u) == 0x50u) al_rec(t, r, tr, k);   /* (OCT+ held: REC) */
                else if ((e & 0xF0u) == 0x20u) {       /* white down: its capture plays from its place (a sample) */
                    if (al_cap_get(tr, k)) al_play(t, r, tr, k, 0);
                    else if (r->roff) { r->pre = 1; r->start = 1; r->rsteps = 0; r->tun = 0; }   /* (v1.4.2) the radio OFF,
                                                         * an empty white: the dial's station from its start while held */
                } else {                                /* white up: tuned while held, or an empty slot: captured where the
                                                         * song is */
                    if (r->turned || !al_cap_get(tr, k)) al_rec(t, r, tr, k);
                    al_let(r, kd);                      /* (the sample let go, choked by al_kb: the radio back) */
                    r->hold = 0;
                    if (r->pre) { r->pre = 0; r->start = 1; }   /* (the preview let go: quiet again) */
                }
                continue;
            }
            if (e == AE_SEEKD || e == AE_SEEKU) {       /* the next station of the kind BIAS favours (any, EVEN) */
                uint32_t d = kd & 255u, n, c = (kd >> 8 & 63u) << 1, v = (kd >> 20 & 63u) << 1;   /* (another kind of station) */
                for (n = 1; n < 256u; n++) {
                    uint32_t xd = (d + (e == AE_SEEKU ? n : 256u - n)) & 255u;
                    if (al_kind_at(xd, c, v) != r->g.kind) { t->p[P_E0] = (int16_t)((int32_t)xd - 128); break; }
                }
            } else if (e == AE_EVOLVE) { if (!r->cap) { al_radio(r, kd, (uint32_t)r->g.songn + 1u); r->start = 1; } }
            else if (e == AE_RADIO) {                   /* (v1.4.2) SHIFT + EVOLVE: RADIO ON / OFF (the knob's value: a
                                                         * lock on a step stays, as CAP EDIT's) */
                t->p[P_ARATE] = (int16_t)!t->p[P_ARATE];
                if (motion_base_valid >> tr & 1u) motion_base[tr][P_ARATE] = t->p[P_ARATE];
                if (al_say) al_say(t->p[P_ARATE] ? "RADIO ON" : "RADIO OFF");
            }
            else if (e == AE_WRITE) { if (al_write_f && bt_hw_seg()) al_write_f(tr); }   /* (v1.4.2) SHIFT + KEEP: ALIEN
                                                         * WRITE's card (main loop) */
            else if (e == AE_KEEP) al_keep(t, r);
            else if (e == AE_UNDO && al_undo_do) (void)al_undo_do();
            else if (e == AE_CLD || e == AE_CLU) t->p[P_E1] = (int16_t)clamp(t->p[P_E1] + (e == AE_CLU ? 16 : -16), 0, 127);
        }
        r->evn = 0;
        if (r->sqn) {                                   /* a step's note: SLICE 36 + the capture, CHROM the one KEYS edits at
                                                         * the note (none, or an empty one: the radio's note, as before) */
            uint32_t n = r->sqn - 1u, k = t->p[P_AORDER] ? r->es : n - 36u;
            r->sqn = 0;
            if (k < AL_NCAP && al_cap_get(tr, k)) { al_play(t, r, tr, k, t->p[P_AORDER] ? (int32_t)n - 60 : 0); r->sq = 1; }
        }
        if (r->sq == 2u) { r->sq = 0; al_let(r, kd); }
        al_csync(t, tr, r, 0u);
        kd = al_dkn(t);
        if (kd != r->knobs) {                           /* the dial turned (or a knob): the radio, a new station; a white
                                                         * held: it is that key's to capture */
            if (r->hold) r->turned = 1;
            if ((kd & 255u) != (r->knobs & 255u)) r->smp = 0;   /* (the dial turned: the radio back from the sampler) */
            al_radio(r, kd, 0);
            r->start = 1; r->tun = 1;                   /* (tuned: between two stations, the band's noise; then the
                                                         * station, where its song is by now) */
        }
        r->knobs = kd;
        i = !t->p[P_ARATE];                             /* (v1.4.2) RADIO OFF: the sampler always (r->smp), the captures
                                                         * played as ever; switched on: the radio in, tuned to where its
                                                         * song is; off: the radio let go */
        if (i != r->roff) {
            r->roff = (uint8_t)i;
            if (!r->cap) { r->start = 1; r->tun = (uint8_t)!i; r->pre = 0; }
            if (!i) r->smp = 0;
        }
        if (i) r->smp = (uint8_t)!r->pre;
        /* a receiver: the part sounding wants one (two parts at once; a third waits) */
        want = !r->smp || r->cap || (t->v[0].active && (!r->roff || t->v[0].gate));   /* (v1.4.2: the radio OFF, a
                                                         * voice's release no reason) */
        if (want && !r->rx)
            for (i = 0; i < AL_NRX; i++)
                if (al_rx(i).tr >= NTRK || al_rt[al_rx(i).tr].rx != i + 1u || trk[al_rx(i).tr].eng_req != ENGI_ALIEN) {
                    memset(&al_rx(i), 0, sizeof al_rx(i)); al_rx(i).tr = (uint8_t)tr; r->rx = (uint8_t)(i + 1u); r->start = r->start ? r->start : 1u; break;
                }
        if (!r->rx) continue;
        x = &al_rx(r->rx - 1u);
        if (AK_VOX(r->g.kind) || (r->g.fl & AF_FORM) || 1) {   /* the formula voice */
            if (r->pid != r->want || lofi_prg_id[tr] != r->want) al_music(w, tr);
        }
        if (r->start == 1u && r->smp && !(t->v[0].active && t->v[0].gate && !r->air)) {   /* (a sampler: the radio waits for the dial, a note;
                                                         * v1.4.9: not its own held note, a capture's let go) */
            if (x->on && r->choke != 2u && r->choke != 1u) r->choke = 1;
            if (r->choke == 2u) r->choke = 0;
            if (r->roff && (!x->on || !t->v[0].active)) {   /* (v1.4.2) the radio OFF and quiet: its receiver let go (a
                                                         * third ALIEN part may take it; al_block idle) */
                x->on = 0; x->tr = 0xFFu; r->rx = 0; r->choke = 0;
            }
            continue;
        }
        if (r->start) {                                 /* a program to start: (v1.4.9) built now, whole, for the audio to
                                                         * take at its next block (al_take: the one playing faded first) */
            if (al_stg.st) continue;                    /* (the last one not taken yet: a block, the next pass) */
            al_rx_build(tr, r);
            if (r->start == 1u && !r->roff && (r->g.layer & AL_LFX) && al_fx_f && bt_hw_seg()) al_fx_f(&r->g, tr, 0);   /* (v1.4.7)
                                                         * a radio song: the project's FX its */
            al_stg.want = r->want; al_stg.tr = (uint8_t)tr; al_stg.cap = (uint8_t)(r->start == 2u);
            al_stg.kind = r->start; al_stg.age = (uint8_t)(fm1_ms >> 4);
            __asm__ volatile("" ::: "memory");
            al_stg.st = 2;
            if (!t->v[0].active) al_take(r, x, &t->v[0]);   /* (nothing sounding on the part: no audio on the receiver,
                                                         * taken now; its first block whole when its note comes) */
            r->start = 0;
            r->zap = 0;
        }
        if (x->ended && x->on) {                        /* the song over: DRIFT 0 the same again, else the station's next (a
                                                         * capture: again) */
            x->ended = 0;
            if (!r->cap && t->p[P_E5] >= 8) { al_radio(r, kd, (uint32_t)r->g.songn + 1u); if (al_prep_f && bt_hw_seg()) al_prep_f(x, &r->g, tr); x->sec = 0; x->bar = 0; }
        }
        if (!r->cap && !r->smp && !r->roff && t->p[P_E5] >= 77 && x->on) {   /* DRIFT up: the radio zaps on its own, further and sooner */
            uint32_t dz = (uint32_t)t->p[P_E5] - 77u, every = 1024u - dz * 18u, xd;
            if ((uint16_t)(x->steps - r->zap) > every && !x->stp) {
                xd = ((kd & 255u) + 1u + al_h(x->steps ^ r->g.seed) % (4u + dz * 2u)) & 255u;
                if (al_h(x->steps) & 1u) xd = ((kd & 255u) * 2u + 256u - xd) & 255u;
                t->p[P_E0] = (int16_t)((int32_t)xd - 128);
                r->zap = (uint16_t)x->steps;
            }
        } else if (x->on) r->zap = (uint16_t)x->steps;
        e = r->cap ? (uint32_t)(r->lv[AC_SP] + 2) % 7u : 3u;   /* (v14h) SPEED (-2 .. 4, its knob's) */
        x->inc = al_bpm(&r->g) * 25363u / 1000u * AL_SPN[e] / AL_SPD[e];
    }
}

/* ---- (v14h) the sounding voices a semitone up or down (TRANSP, BEND, CHROM on a note sounding): their steps x 2^(1/12) */
static uint32_t al_mq(uint32_t v, uint32_t q) { return (v >> 12) * q + ((v & 4095u) * q >> 12); }
static AL_SZ void al_semi(al_rx_t *x, int32_t up)
{
    uint32_t q = up > 0 ? 4339u : 3866u, k;
    al_pv_t *p[3] = {&x->bass, &x->lead, &x->arp};
    for (k = 0; k < 3u; k++) { p[k]->inc = al_mq(p[k]->inc, q); p[k]->tinc = al_mq(p[k]->tinc, q); }
    for (k = 0; k < 4u; k++) { x->ch.inc[k] = al_mq(x->ch.inc[k], q); AL_CH(x).inc[k] = al_mq(AL_CH(x).inc[k], q); }
    if (x->sg.p16) { x->sg.p16 = (int16_t)(x->sg.p16 + up * 16); x->sg.pt16 = (int16_t)(x->sg.pt16 + up * 16); }
    x->tpa = (int8_t)(x->tpa + up);
}
/* where the voices should be: TRANSP and CHROM's, BEND reached over the capture's first step */
static AL_SZ void al_pitch(const track_t *t, const al_rt_t *r, al_rx_t *x)
{
    int32_t d = (r->cap ? r->lv[AC_TP] : 0) + r->kt, bd = r->cap ? 64 - r->lv[AC_BD] : 0;
    uint32_t f = x->bage * x->inc;
    if (f < 1u << 24) x->bage += CTL; else f = 1u << 24;
    d += bd * (int32_t)(f >> 12) / 4096;                 /* (within +-115: int8) */
    while (x->tpa != d) al_semi(x, d > x->tpa ? 1 : -1);
}

/* ---- the audio: once a block a part (the engine's block hook), before its voices */
static AL_SZ void al_block(track_t *t)            /* (v14h: once a block, for size: room for the capture pages) */
{
    uint32_t tr = (uint32_t)(t - trk) % NTRK, k, lay;
    al_rt_t *r = &al_rt[tr];
    const al_gen_t *g = &r->g;
    const al_rx_t *x = r->rx ? &al_rx(r->rx - 1u) : 0;
    int32_t src[AS_N], m[AD_N] = {0}, ph;
    if (!r->init || g->used != AL_USED || !x) { al_on &= (uint8_t)~(1u << tr); return; }
    if (r->sq == 1u && !(t->v[0].active && t->v[0].gate)) r->sq = 2;   /* (v14h) the step's note over: let go (al_poll) */
    al_pitch(t, r, (al_rx_t *)(uintptr_t)x);
    lay = g->layer | AL_LSND;
    /* the MOD routes and the motion lane: their sources from the song's own clock (a capture: the same each press) */
    if (lay & AL_LMOD) {                                /* (v1.4.9: the sources only when the routes are on) */
        ph = (int32_t)(x->steps * 16u + (x->frac >> 20));
        src[AS_LFO] = sine_i((uint32_t)ph << 22);
        src[AS_TRI] = osc_tri((uint32_t)ph << 21);
        src[AS_RND] = (int32_t)(al_h(g->seed ^ x->steps >> 2) & 0xFFFFu) - 32768;
        src[AS_ENV] = x->dv[ADV_KICK].env >> 8;
        src[AS_STEP] = (int32_t)x->stp * 4369 - 32767;
        for (k = 0; k < 3u; k++) {
            int32_t a = (int8_t)g->mod[k][1];
            if (a) m[(g->mod[k][0] >> 3) % AD_N] += (src[(g->mod[k][0] & 7u) % AS_N] * a) >> 6;
        }
    }
    if ((lay & AL_LMOT) && g->mdst < AD_N)
        m[g->mdst] += ((int32_t)(g->mot[(x->stp >> 2) & 3u] >> ((x->stp >> 1) & 1u) * 4u & 15u) - 8) * 2048;
    for (k = 0; k < AD_N; k++) r->mv[k] = (int16_t)clamp(m[k], -32767, 32767);
    al_on = (uint8_t)((al_on & ~(1u << tr)) | ((lay & (AL_LFX | AL_LMOD | AL_LMOT)) || (r->cap && r->lv[AC_SN] < 127) ? 1u << tr : 0u));
    /* the radio's note: held while the part sounds (AIR, or a capture playing) */
    if ((!r->smp || r->cap) && !t->p[P_MUTE] && !r->sq) {
        uint32_t any = 0;
        for (k = 0; k < NVOICE; k++) any |= t->v[k].active && t->v[k].gate;
        if (!any) { r->airn = (uint8_t)(60 + clamp(t->p[P_ROOT], 0, 11)); r->air = r->ain = 1; trk_note_on(t, r->airn, 100); r->ain = 0; }
    } else if (r->air) { r->air = 0; trk_note_off(t, r->airn); }
}

/* the part's station layer in the matrix (mod.c mod_begin, held for the block): its sends added to the part's, its
 * MOD and motion on the part's CUTOFF and PAN */
static void al_off(track_t *t, mod_t *mp, int32_t *off, uint32_t id, int32_t x)
{
    uint32_t j;
    for (j = 0; j < mp->nk && mp->kid[j] != id; j++) {}
    if (j == mp->nk) {
        if (j >= NMSLOT + 9u) return;                   /* (full: the slots, LIFE's, CLAY's took them) */
        mp->kid[j] = (uint8_t)id; mp->keep[j] = t->p[id]; off[j] = 0; mp->nk++;
    }
    off[j] += x;
}
static AL_SZ void al_mod(track_t *t, mod_t *mp, int32_t *off)
{
    uint32_t tr = (uint32_t)(t - trk) % NTRK, lay;
    const al_rt_t *r = &al_rt[tr];
    if (t->engine != ENGI_ALIEN) { al_on &= (uint8_t)~(1u << tr); return; }
    lay = r->g.layer;
    if (lay & AL_LFX) {                                 /* SPACE: the station's sends, none (DRY) .. twice (HUGE) */
        int32_t sp = clamp(t->p[P_E7], 0, 127);
        al_off(t, mp, off, P_REV, (r->g.snd[0] * sp >> 6) + (sp > 96 ? (sp - 96) : 0) + (r->mv[AD_REV] >> 9));
        al_off(t, mp, off, P_DLY, (r->g.snd[1] * sp >> 6) + (r->mv[AD_DLY] >> 9));
        if (r->g.snd[2]) al_off(t, mp, off, P_CHOR, r->g.snd[2] * sp >> 6);
    }
    if (r->mv[AD_PAN]) al_off(t, mp, off, P_PAN, r->mv[AD_PAN] >> 9);
    if (r->g.fl2 & F2_DMOD) al_off(t, mp, off, P_CHOR, 120);   /* (v14i) the drones wide (the approved drone's width) */
    {                                                   /* (v14h) the capture's SEND (DRUM-W's: BUS, AMOUNT) on the part's own */
        int32_t sn = r->cap ? 127 - r->lv[AC_SN] : 0, b = sn >> 5;
        if (b && (sn & 31)) al_off(t, mp, off, b == 1 ? P_CHOR : b == 2 ? P_DLY : P_REV, (sn & 31) * 4);   /* (x4: 0 .. 124) */
    }
    mp->cut += r->mv[AD_CUT] >> 3;
}

/* ---- the voice: the song (voice 0 plays the radio; ALIEN is one voice) */
static AL_SZ void al_note_on(track_t *t, voice_t *v)
{
    al_rt_t *r = &al_rt[(uint32_t)(t - trk) % NTRK];
    v->ph[0] = v->ph[1] = 0; v->ph[2] = 0x1234567u;
    if (!r->ain) r->sqn = (uint8_t)(v->note + 1u);      /* (v14h) a step's (or MIDI's) note: al_poll plays its capture */
}
static void al_render(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    uint32_t tr = (uint32_t)(t - trk) % NTRK, i;
    al_rt_t *r = &al_rt[tr];
    al_rx_t *x;
    const al_gen_t *g = &r->g;
    int8_t otp;
    int32_t S[CTL], st, corr = clamp((t->p[P_E2] > 80 ? (t->p[P_E2] - 80) * 2 : 0) + (r->fx & 2u ? 90 : 0) + r->mv[AD_CORR] / 400, 0, 127);
    if (!r->init || !r->rx || v != &t->v[0] || !n) return;
    x = &al_rx(r->rx - 1u);
    if (al_stg.st == 2u && al_stg.tr == tr && x->tr == tr) {   /* (v1.4.9) the next receiver ready: taken now (the one
                                                         * playing quiet), or once it has faded (3 ms) */
        if (al_stg.want != r->want) al_stg.st = 3;      /* (a station turned past meanwhile: the main loop's next) */
        else if (!x->on || r->choke == 2u) al_take(r, x, v);
        else if (!r->choke) r->choke = al_stg.cap ? 1u : 3u;
    }
    if (!x->on || x->tr != tr) return;
    if (!r->cap && !r->smp && !r->choke && al_dkn(t) != r->knobs) r->choke = 3;   /* (the dial turned: the static at once, this block,
                                                         * before the main loop has seen it) */
    if (n > CTL) n = CTL;
    otp = al_tp; al_tp = x->tpa;                        /* (v14h: the receiver's semitones, put back after) */
    memset(S, 0, n * sizeof *S);
    {                                                   /* DENSITY: (v1.4.9, the owner: "clumsy") at the next step, not the
                                                         * next bar (its roles this bar again) */
        uint8_t nd = (uint8_t)clamp(t->p[P_E6], 0, 127);
        if (nd != x->dens) { x->dens = nd; if (x->lay) x->lay = (uint8_t)al_layers(g, x->sec, x->bar, nd); }
    }
    {                                                   /* STATIC: no knob, a radio's: now and then (a window of 32 steps in
                                                         * ten or so, more with WEIRD) interference, a fade, a drop-out, a
                                                         * neighbour bleeding in; from the seed and the place (a capture:
                                                         * the same) */
        uint32_t wdw = x->steps >> 5, hh = al_hh(g->seed, wdw, 0x57A7u), ph = ((x->steps & 31u) << 5) + (x->frac >> 19);
        int32_t env = ph < 512u ? (int32_t)ph * 64 : (int32_t)(1024u - ph) * 64;   /* (0 .. 32767 .. 0 over the window) */
        st = (hh & 255u) < 22u + (uint32_t)clamp(t->p[P_E2], 0, 127) / 2u ? (int32_t)(hh >> 8 & 63u) + 20 : 0;
        st = st * env >> 15;
        x->stk = (uint8_t)(st ? hh >> 16 & 3u : 0u);
    }
    if (song.playing && !(r->fx & 4u)) {               /* the transport playing: the song's steps on its grid (its tempo
                                                         * half or double the transport's, al_bpm); (v14h) a capture's
                                                         * from its start, at its SPEED */
        uint32_t rate, P = lofi_sync(&rate), b = g->bpm ? g->bpm : 120u, pb = (uint32_t)clamp(song.g[G_BPM], 20, 300), ts, tf;
        if (r->cap) {
            uint32_t e = (uint32_t)(r->lv[AC_SP] + 2) % 7u;
            if ((int32_t)(P - r->p0) < 0) r->p0 = P;
            P = (P - r->p0) * AL_SPN[e] / AL_SPD[e];
        }
        if (pb * 2u <= b + b / 3u) P <<= 1; else if (pb >= b * 2u - b / 3u) P >>= 1;
        if (r->cap) P += r->s0 << 11;
        ts = (P >> 11) & 15u; tf = (P & 2047u) << 13;
        if (ts != x->stp) { x->stp = (uint16_t)ts; x->fired = 0; }
        x->frac = tf;
    }
    if (r->fx & 4u) { if (x->stp & 3u && !x->fired) { x->stp &= (uint16_t)~3u; } }   /* FREEZE: the beat again */
    al_song(x, g, g->kind, S, n, (const int8_t (*)[64])(const void *)wt_tab[tr][0], tr);
    if (x->tex && lofi_prg_id[tr] == r->pid && lofi_prg[tr].n && !(AL_MUTE & 32u)) {   /* the formula voice: at the note, a sample a byte */
        uint32_t T[CTL], Y[CTL], tq = (uint32_t)v->s[2], tinc = pitch_inc((uint32_t)clamp((x->texn + al_tp) * 16, 0, 2047)) >> 11;
        int32_t y = v->s[4], lv = x->tex == 2u ? 64 : 22;
        fvm_env_t en = {{T, 0, 0, 0, 0}, {0}, &v->s[6]};
        for (i = 0; i < n; i++) { T[i] = tq >> 16; tq += tinc; }
        en.u[FU_NOTE] = (uint32_t)clamp(x->texn + al_tp, 0, 127); en.u[FU_VEL] = 100;
        lofi_run(lofi_slot(tr), &en, &lofi_work[MC_CPU() & 1u], n, Y);
        tq = (uint32_t)v->s[2];
        for (i = 0; i < n; i++, tq += tinc) {           /* (v1.4.7, the owner: "better formula sampling") each new t's
                                                         * byte a target, read between the last two (a first-order hold:
                                                         * the held steps' images at the t rate's multiples 12 dB / octave
                                                         * lower than the zero-order hold's), a lighter smoothing (~5 kHz,
                                                         * was ~2 kHz: the formula's brightness kept) */
            int32_t c;
            if (T[i] != (uint32_t)v->s[0]) { v->s[0] = (int32_t)T[i]; v->s[1] = v->s[3]; v->s[3] = (int32_t)((Y[i] & 255u) * 256u) - 32640; }
            c = v->s[1] + (((v->s[3] - v->s[1]) * (int32_t)((tq & 0xFFFFu) >> 2)) >> 14);
            y += (c - y) >> 1;
            v->s[5] += ((x->chop && (x->stp & 1u) ? 0 : 32767) - v->s[5]) >> 5;   /* (v1.4.7: a chopped bar's formula on the
                                                         * eighths, gated as a sample's chop, ~1 ms) */
            S[i] += (((x->tex == 2u ? (y * (x->lead.env >> 9) >> 15) * 2 : y) * lv >> 7) * (v->s[5] >> 3)) >> 12;
        }
        v->s[2] = (int32_t)tq; v->s[4] = y;
    }
    for (i = 0; i < n; i++) {
        int32_t s = S[i];
        if (st) {                                       /* STATIC: noise in the band and crackle; a fade; a drop-out; a bleed */
            uint32_t nz = al_rnd(&x->nz);
            if (x->stk == 1u) s = mulq15(s, 32767 - st * 380);   /* (QSB: the signal sinks) */
            else if (x->stk == 2u) s = st > 40 ? s >> 4 : s;      /* (a drop-out) */
            else if (x->stk == 3u) s += sine_i((x->steps * 977u + i) * 0x03000000u) * st >> 9;   /* (the neighbour's whistle) */
            s += (((int32_t)(nz >> 18) - 8192) * st >> 6) + ((nz & 0xFFFE0u) == 0u ? st * 120 : 0);
        }
        if (corr && (al_h(x->steps * 7u + (x->frac >> 22) ^ g->seed) & 127u) < (uint32_t)corr) s = (s >> 9) << 9;   /* CORRUPT */
        if (r->fx & 1u) s += sine_i((x->steps * 977u + i) * 0x03000000u) >> 3;   /* BLEED: the neighbour's whistle */
        if (r->choke == 1u || r->choke == 3u) {         /* the choke: 3 ms to silence (3: a block, into the static) */
            x->fade -= r->choke == 3u ? 32767 / CTL + 1 : 32767 / 130 + 1;
            if (x->fade <= 0) { x->fade = 0; }
        } else if (x->fade < 32767) x->fade = x->fade + 32767 / 130 + 1 > 32767 ? 32767 : x->fade + 32767 / 130 + 1;
        x->dc += (s * 256 - x->dc) >> 10;                /* (the DC out: ~7 Hz) */
        s -= x->dc >> 8;
        s = mulq15(s, x->fade);
        if (x->sv | (r->choke == 3u)) {                 /* (v1.4.9) tuning: the band's noise and a whistle sliding; up at
                                                         * once (~1 ms) while a station is on its way, off over ~10 ms on
                                                         * top of the new one (its downbeat whole from its first sample) */
            uint32_t nz = al_rnd(&x->nz);
            int32_t sv = x->sv;
            sv = r->choke == 3u ? sv + ((32767 - sv) >> 5) : sv - (sv >> 7) - (sv > 0);
            x->sic1 += (((int32_t)(nz >> 17) - 16384) - x->sic1) >> 2;
            s += AL_MUTE & 128u ? 0 : mulq15(x->sic1 + (sine_i((uint32_t)(x->sic2 += (sv >> 5) * 790 + 300000)) >> 2), sv >> 1);
            x->sv = sv;
        }
        out[i] += voice_amp(soft_knee(s, 22000), m, i);
    }
    if ((r->choke == 1u || r->choke == 3u) && x->fade == 0) {   /* silent: the next receiver taken (v1.4.9), or every state
                                                         * cleared, the receiver idle */
        if (al_stg.st == 2u && al_stg.tr == tr && al_stg.want == r->want) al_take(r, x, v);
        else if (r->choke == 1u) {
            uint8_t keep = x->tr;
            memset(x, 0, sizeof *x); memset(&AL_CH(x), 0, sizeof(al_ch_t)); x->tr = keep;
            r->choke = 2;
        }
    }
    al_tp = otp;
}

/* ---- the engine. EDIT 1 TUNE: DIAL (87.5 .. 113.0, params.c param_format) BIAS WILD STATIC; EDIT 2 STATION: WORLD
 * CORRUPT LAYER AIR (KEYS: the keys and steps play it; ON: the radio always on) */
static const preset_t AL_PRESETS[] = {              /* DIAL CLIMATE WEIRD VOICES WORLD DRIFT DENSITY SPACE */
    {"RADIO", {0, 64, 32, 64, 40, 40, 96, 64}, {0, 0, 127, 30}, 0, TAG(FX), FX(0, 0, 0, 0)},
    {"VOICES", {-40, 56, 24, 118, 30, 40, 96, 64}, {0, 0, 127, 30}, 0, TAG(VOX), FX(0, 0, 0, 0)},
    {"ALIENS", {77, 64, 100, 100, 120, 60, 96, 80}, {0, 0, 127, 30}, 0, TAG(VOX), FX(0, 0, 0, 0)},
    {"MUSIC", {12, 72, 30, 24, 40, 30, 110, 56}, {0, 10, 110, 40}, 0, TAG(LEAD), FX(0, 0, 0, 0)},
    {"DRONES", {-90, 8, 20, 40, 40, 20, 60, 120}, {20, 0, 127, 60}, 0, TAG(PAD), FX(0, 0, 0, 0)},
    {"BRUTAL", {101, 124, 90, 40, 60, 60, 120, 40}, {0, 0, 127, 30}, 0, TAG(FX), FX(0, 0, 0, 0)},
    {"CHAOS", {55, 96, 127, 80, 100, 127, 127, 90}, {0, 0, 127, 30}, 0, TAG(FX), FX(0, 0, 0, 0)},
    {"TAME", {-12, 40, 0, 40, 0, 0, 80, 40}, {0, 20, 100, 30}, 0, TAG(KEYS), FX(0, 0, 0, 0)},
};
static const engine_t ENG_ALIEN = {
    .poly = 1,                                          /* (the radio: one voice plays the whole song) */
    .name = "ALIEN",
    .page_title = {"RADIO", "SENAL"},
    .edit = {
        {"DIAL", F_INT, -128, 127, 0, 0},
        {"CLIMA", F_PCT, 0, 127, 64, 0},
        {"RAREZA", F_PCT, 0, 127, 32, 0},
        {"VOCES", F_PCT, 0, 127, 64, 0},
        {"MUNDO", F_PCT, 0, 127, 40, 0},
        {"DERIVA", F_PCT, 0, 127, 40, 0},
        {"DENSIDAD", F_PCT, 0, 127, 96, 0},
        {"ESPACIO", F_PCT, 0, 127, 64, 0},
    },
    .presets = AL_PRESETS,
    .npresets = NELEM(AL_PRESETS),
    .note_on = al_note_on,
    .render = al_render,
    .block = al_block,
    .knob = {P_E0, P_E1, P_E2, P_E3},
};
