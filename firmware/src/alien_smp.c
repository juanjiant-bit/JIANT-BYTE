/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Juan Ignacio Antonucci (Juan Jiant) */
/* (v1.7.0, the owner's approved design: scratchpad alien_sampler/SPEC.md) ALIEN, engine 20: a synthetic radio of
 * formula songs, played as a sampler. The owner: "Quiero la sensacion de estar sampleando y poder secuenciar los chops
 * en el secuenciador"; "no quiero que cada vez que toque una tecla empiece la cancion y se resetee todo"; "una radio
 * sintetica, pero una radio"; and, his ear on the generated voices: "calidad baja en comparacion con las
 * referencias"; on the faithful port of ref06: "Esta muy bien!!!!". (Today's composer, engine 18, is RADIO.)
 *
 * The sound: a radio of CURATED songs, each one of the owner's reference formulas ported faithfully (its tempo, notes,
 * patterns, voices, its arithmetic) in fixed point at the full rate (the FM-1 has no FPU): XA_SONGS. What a song
 * varies from one play to the next is only what is safe (xa_mut: its key a few semitones, its tempo a few BPM, a
 * pattern of its family; its FORM: which of its voices play, section by section, xa_form), never a timbre. Their
 * space (the references' delay lines of megabytes) is the part's DLY and REV sends.
 *
 * A station: the DIAL on a BAND, a song of XA_SONGS and a seed. Its plays: a FORM each (xa_form: 3 .. 8 sections of
 * intro verse hook break build drop bridge outro, 2 .. 16 bars, which voices play), between them a cut, a fade,
 * static, or an interlude. The radio's tempo is the project's (as MATH's TIME SYNC), at x1/2, x1 or x2 to sit nearest
 * the song's.
 *
 * The sampler: OCT+ held + a white CAPTURES what plays now into that slot (12 B: the station, the song, the bar and
 * step, the LEN; no audio kept: a chop renders its song again from its place). A key (or a sequencer note) plays a
 * capture as a VOICE of the part from its start: it never touches the transport, the song, the other tracks or the
 * radio. GATE cuts it on key-off, ONE-SHOT plays it to its end; the same slot again cuts the one before (a 1 ms fade).
 * SLICES 4 / 8: the selected slot's slices on consecutive whites; PITCH: the selected slot on every key, transposed
 * from C3. REC writes the notes as any note, never a TIE (seq.c rec_hold). */

#define XA_NCAP 16u
#define XA_NV 4u                                        /* voices: the radio's keeper and three chops */
#define XA_VER 2u                                       /* a capture's version (sv's high nibble; 2: the curated songs) */
#define XA_KNOTE 127u                                   /* the keeper's note (the radio held while nothing else plays) */
typedef struct { uint32_t sid; uint8_t dial, bl, bar, sv, chk, level; int8_t pitch; uint8_t rsv; } xa_cap_t;   /* sid:
                                                         * the song's identity; bl: BAND (3) LEN << 3 (2) SLICES << 5 (2)
                                                         * 1 << 7 (filled); sv: step | ver << 4; rsv: (v1.9.0, the CAPTURE
                                                         * page) 0 LEN's length, else 1 + its own: 1/16 << (rsv - 1), 1/16
                                                         * .. 8 bars (not in chk: a firmware before reads LEN, which says
                                                         * the nearest) */
_Static_assert(sizeof(xa_cap_t) == 12u, "a capture is 12 B");
static xa_cap_t xa_caps[XA_NCAP] __attribute__((section(".pool"), aligned(4)));   /* (the playing ALIEN part's: one
                                                         * set, as one ALIEN part plays) */
/* (v1.9.9, the owner: "a page of modifiers per pad") each pad's START (16ths past its capture's), FILTER (-64 .. -1 a low
 * pass, 1 .. 63 a high pass), SAT (DRIVE: 0 .. 127), REPEAT (0 OFF, 1/4 1/8 1/16 1/32), OTT (0 .. 127): all 0 the pad as
 * captured (the project's 'A' 'M'); START slides the pad through its song (the formula) to a better place, its length kept */
typedef struct { int16_t st; int8_t flt; uint8_t drv, rep, ott, snr, snd; } xa_pm_t;   /* (st: 16ths, -2048 .. 2047, the
                                                         * pad slid along its song; snr snd: its snares' REVERB, DELAY sends;
                                                         * its LEVEL the capture's) */   /* (v1.9.9: and its OTT; the owner: "a
                                                         * saturator amount and OTT") */
static xa_pm_t xa_pm[XA_NCAP] __attribute__((section(".pool"), aligned(4)));
#ifdef XA_DBG
static uint32_t xa_dbg;                                 /* (tests: 1 2 4 8 16 32 a voice muted, 128 every voice, from the
                                                         * start, no form, 256 no variation, 512 no sidechain) */
#endif
#define XQ 8192                                         /* (1.0: Q13) */
#define XA_SW 56u                                       /* (a song's voices' state words at most: tools/alien_songs.py) */

/* ---- the songs (XA_SONGS below, with their renders) and the bands of the dial */
#include "alien_songs.h"                                /* (XA_NSG: the curated songs, tools/alien_songs.py) */
#define XA_NS (3u + XA_NSG)                             /* (the songs: XA_SONGS, the three references first) */
#define XA_GNAME_OF(g) (XA_SONGS[(g) % XA_NS].name)
/* the BANDs: OFF (the radio silent, the chops still play), ALL (every song in turn), and six bands of the songs */
static const char *const XA_BNAME[10] = {"OFF", "ALL", "CHILL", "DUSTY", "BREAKS", "CLUB", "RETRO", "GLITCH", "EXTREM", "IDM"};
static const uint8_t XA_BAND[8][9] = {{4, 17, 14, 0, 3, 255}, {3, 4, 5, 0, 255}, {6, 7, 16, 15, 1, 255},   /* (CHILL DUSTY
                                                         * BREAKS CLUB RETRO GLITCH: XA_SONGS' rows) */
                                      {10, 9, 11, 12, 2, 255}, {13, 14, 12, 1, 255}, {15, 16, 8, 2, 255},
                                      {18, 19, 20, 21, 22, 23, 16, 255},
                                      {24, 25, 26, 27, 28, 29, 15, 2, 255}};   /* (v1.9.9) IDM: BOCDRF DRILNB ECHRE ACIDID
                                                         * PLKIDM GLASS, IDM, REF02 */   /* (v1.9.8) EXTREM: GLTCOR HYPRGL BREAKC AMENCR
                                                         * EBM HRDBAS, BRKCOR */
static uint32_t xa_h(uint32_t x) { x ^= x >> 16; x *= 0x7FEB352Du; x ^= x >> 15; x *= 0x846CA68Bu; return x ^ (x >> 16); }
/* a station (band 1 .. 7, dial 0 .. 255): its song and its 32-bit seed */
static uint32_t xa_genre(uint32_t band, uint32_t dial)
{
    uint32_t n;
    if (band <= 1u) return dial % 18u;                  /* (ALL: the 18 songs before v1.9.8, its captures as they were) */
    for (n = 0; XA_BAND[(band - 2u) % 8u][n] != 255u; n++) {}
    return XA_BAND[(band - 2u) % 8u][dial % n] % XA_NS;
}
static uint32_t xa_seed(uint32_t band, uint32_t dial) { return xa_h(dial * 0x9E3779B1u + xa_genre(band, dial) * 7919u + 1u); }

/* ---- a song: its FORM, from the station's seed and the song's number */
enum { XS_INTRO, XS_VERSE, XS_HOOK, XS_BREAK, XS_BUILD, XS_DROP, XS_BRIDGE, XS_OUTRO, XS_STATIC, XS_INTER };
static const char *const XA_SNAME[10] = {"INTRO", "VERSE", "HOOK", "BREAK", "BUILD", "DROP", "BRIDGE", "OUTRO",
                                         "STATIC", "INTER"};
/* the grammar: after each section, four ways on (drawn by the song's seed) */
static const uint8_t XA_NEXT[8][4] = {{1, 1, 2, 4}, {2, 2, 1, 3}, {1, 3, 6, 4}, {4, 1, 2, 6}, {5, 5, 5, 2},
                                      {3, 2, 6, 1}, {2, 4, 1, 5}, {7, 7, 7, 7}};
static const uint8_t XA_SLEN[8][2] = {{8, 8}, {8, 16}, {8, 16}, {4, 8}, {4, 8}, {8, 16}, {8, 8}, {8, 8}};   /* (v1.8.0: parts
                                                         * of 8 / 16 bars; a break, a build 4 / 8) */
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
    tgt = (60u + (h >> 8) % 180u) * bpm / 240u;         /* (1 .. 4 minutes at the song's tempo, in bars) */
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


/* ---- a voice's state: the radio's (one, the playing ALIEN part's) and each chop's; a song's own in its union */
typedef struct {
    uint32_t t, tf, x;                                  /* the song's place (a 16th 4096), its fraction (Q16), the samples */
    uint32_t rem;                                       /* a chop: what is left of it (t), 0 the radio's */
    uint32_t seed, sid;                                 /* the station's, the song's */
    uint16_t song;                                      /* (songs since tuned: the screen) */
    uint8_t gen, band, dial, slot, on, fade;            /* gen: the song (XA_SONGS); fade: a chop going, blocks left */
    uint16_t lvl;                                       /* a chop's level (its capture's LEVEL x the velocity, Q15) */
    uint8_t bpm, var;                                   /* this play's tempo and its pattern (xa_mut) */
    uint8_t vt, hr, hok, rsv4;                          /* the roles it should play now (the section's and the governor's);
                                                         * rsv4: (v1.9.9) a chop's SCL > HARMONY chord, 0x80 | its root over the
                                                         * key's (0 .. 11), 0 none (xa_key, xa_render);
                                                         * hr: (v1.8.0) its harmony slowed (xa_hr); hok: (v1.9.0) the play's
                                                         * moves the project's key allows (xa_key: bits 0 .. 2 the harmony's
                                                         * iv bVII bVI, 3 4 the motif's -1 +2) */
    int8_t tr;                                          /* .. its key (semitones) */
    uint8_t wait, skp;                                  /* wait: a chop's first block, another going out in it; skp: the
                                                         * roles not rendered (silent, or the governor's) */
    uint8_t rsv2[2];
    int16_t last;                                       /* a chop's last sample (the overload guard fades it out) */
    uint16_t kseen;                                     /* (v1.9.0) xa.key as its tr was set (xa_key) */
    int32_t ratio;                                      /* the pitch (Q16) */
    int16_t vg[8];                                      /* the roles' gains (Q15: kick snare hat bass lead pad texture), to the
                                                         * section's (no clicks) */
    xa_form_t f;
    union { uint32_t w[XA_SW]; } u;                     /* (the song's voices' states, one after the other) */
    int32_t f1, f2;                                     /* (v1.9.9) a chop's pad FILTER (two one-poles); last: the fields
                                                         * before at their offsets (the RAM code's encodings) */
    uint32_t t0;                                        /* .. its start (t): REPEAT's way back */
    int32_t olo, oel, oeh, ogl, ogh;                    /* .. its OTT: the low band, the bands' envelopes, their gains (Q12) */
} xa_in_t;
static xa_in_t xa_in[XA_NV + 1u] __attribute__((section(".pool"), aligned(4)));   /* [0] the radio, [1 + voice] */
static struct {
    uint8_t tr;                                         /* the ALIEN part that plays (the first; 0xFF none) */
    uint8_t rdue, rkey, tune;                           /* rdue: the radio not yet rendered this block; tune: static left */
    int16_t dial, band;                                 /* the station tuned */
    uint16_t play;                                      /* slots sounding (the screen) */
    int32_t nz, nlp, lvl;                               /* the static's noise */
    int8_t wav[32];                                     /* the radio's output, a sample a block (the screen) */
    uint8_t wi, psl, boot, ghv;                         /* ghv: the choke's tail's voice + 1 (xa_gh) */
    volatile uint8_t ready;                             /* (set by the main loop: the radio may sound) */
    uint8_t took[27];                                   /* (the keys OCT took: their release too) */
    uint8_t epw;                                        /* the EPOCH to be saved (settings_poll) */
    uint8_t gov, gwait;                                 /* the governor's level (0 .. 3), blocks before it may step again */
    uint16_t ghold;                                     /* .. blocks below XG_DN */
    uint32_t gld;                                       /* .. the load it saw (ticks) */
    uint32_t ep;                                        /* the radio's EPOCH */
    int16_t pk[3];                                      /* the CHOP page as last seen (SLICES PITCH LEVEL) */
    volatile uint8_t capg;                              /* (v1.9.0) the CAPTURE page open (ui_input.c, each frame) */
    uint8_t capw, rd, rsv5;                             /* .. as xa_poll last saw it; the radio ducked (0 .. 16: under the
                                                         * CAPTURE page's chops, out) */
    volatile uint16_t key;                              /* (v1.9.0) HARM FOLLOW: the project's scale (its pitch classes, C
                                                         * bit 0) | its ROOT << 12; FREE: 0 (xa_poll's, xa_key reads it) */
    uint8_t hfree, rsv6;                                /* .. HARM (0 FOLLOW, 1 FREE: the project's, 'A' 'H') */
} xa __attribute__((section(".pool"), aligned(4), used));   /* (used: kept whole, not split into its fields) */

static int16_t xc_v[8] __attribute__((section(".pool"), aligned(4)));   /* .. its START (bar 1 ..), STEP (1 .. 16), LENGTH
                                                         * (XA_N_CL) as the knobs show them */
/* (v1.9.7, the owner: "the radio never stops, what I capture is not heard") the radio heard only on its SAMPLE and
 * STATION pages (xa.capg: ui_input.c, the selected RADIO part's page), its clock run silent elsewhere; its waveform
 * kept as it plays, a peak a beat of the song (the SAMPLE page's strip), and each pad's: 12 peaks, from the strip as it
 * is stored, then from its own sound each time it plays (RAM only: a pad loaded from a project shows its picture once
 * played) */
#define XA_HB 576u                                      /* (the strip: 144 bars' beats) */
#define XA_TB 16u                                       /* (a pad's picture: its levels) */
static uint8_t xa_hist[XA_HB] __attribute__((aligned(4)));
static uint8_t xa_th[XA_NCAP][XA_TB] __attribute__((aligned(4)));
static uint32_t xa_thk[XA_NCAP] __attribute__((aligned(4)));   /* (the capture each picture is of: xa_ckey; bit 0 clear:
                                                         * the strip's, its own sound draws it again as it plays) */
static uint32_t xa_hsid;                                /* (the song the strip is of) */
static struct { uint8_t on, k, pad, rsv; uint32_t t0, sid; uint16_t len, s16; } xa_rec __attribute__((section(".pool"), aligned(4)));   /* (v1.9.8) SAMPLE: a white held,
                                                         * recording into its pad: its key, the radio's place it began (t),
                                                         * its song; len: the last's 16ths (the screen); in the pool: the
                                                         * .bss's layout (the RAM code's encodings) as v1.9.7's */
static uint8_t xa_fl;                                   /* (the SAMPLE page: the pad last stored (+ 1), shown xa_flt blocks) */
static uint16_t xa_flt;
static uint32_t xa_ckey(const xa_cap_t *c) { return xa_h(c->sid ^ (uint32_t)c->bar << 8 ^ (uint32_t)c->sv << 16 ^ (uint32_t)c->rsv << 24 ^ c->bl) | 1u; }
#define XA_PKEY(k, c) ((xa_ckey(c) ^ (uint32_t)(int32_t)xa_pm[k].st * 0x9E3779B1u) | 1u)   /* (v1.9.9: its START too) */
#define XA_THOK(k, c) ((xa_thk[k] | 1u) == XA_PKEY(k, c))   /* (a picture of this capture, from this START) */
#ifdef XA_DBG
static uint32_t xa_lforce;                              /* (tests: the radio heard, whatever page) */
#define XA_LF xa_lforce
#else
#define XA_LF 0u
#endif
static int xa_lis(uint32_t tr) { return ((xa.capg == 1u && song.playing) || XA_LF) && song.sel % NTRK == tr; }   /* (v1.9.8, the owner: heard
                                                         * only when turned on: SAMPLE, PLAY on) */
#define XA_ANOTE 126u                                   /* (the CAPTURE page's chop: xa_kb's note) */
static xa_cap_t *xa_cap(uint32_t tr, uint32_t k) { (void)tr; return &xa_caps[k % XA_NCAP]; }
static uint32_t xa_csum(const xa_cap_t *c) { return (xa_h(c->sid) + c->dial * 7u + c->bl * 13u + c->bar * 5u + c->sv * 11u + 1u) & 255u; }
/* (v1.9.8) EXTREM, band 8, past the capture's 3 bits: ALL's 1 there, its level's bit 7 set (a level 0 .. 127);
 * (v1.9.9) IDM, band 9, the same with 2 */
#define XA_BL(b) ((uint32_t)(b) >= 8u ? (uint32_t)(b) - 7u : (uint32_t)(b))
#define XA_LH(b) ((uint32_t)(b) >= 8u ? 0x80u : 0u)
#define XA_CBAND(c) ((c)->level & 0x80u ? 7u + ((c)->bl & 7u) : (c)->bl & 7u)
static int xa_valid(const xa_cap_t *c) { return (c->bl & 0x80u) && (c->bl & 7u) && (c->sv >> 4) == XA_VER && c->chk == xa_csum(c); }
static void xa_caps_clear(void) { memset(xa_caps, 0, sizeof xa_caps); }
static uint32_t xa_caps_mask(uint32_t tr)
{
    uint32_t k, m = 0;
    for (k = 0; k < XA_NCAP; k++) m |= (uint32_t)xa_valid(xa_cap(tr, k)) << k;
    return m;
}
static void xa_cap_seal(xa_cap_t *c) { c->sv = (uint8_t)((c->sv & 15u) | XA_VER << 4); c->chk = (uint8_t)xa_csum(c); }

/* ---- the clock: a 16th 4096 t; the project's tempo at x1/2, x1 or x2, the song's nearest; a chop's pitch on it */
static uint32_t xa_rate(uint32_t g, int32_t ratio)
{
    uint32_t bpm = (uint32_t)clamp(song.g[G_BPM], 20, 300), r;
    g = g ? g : 120u;
    if (bpm * 3u < g * 2u) bpm *= 2u;                   /* (nearer twice as fast) */
    else if (bpm * 2u > g * 3u) bpm = bpm / 2u ? bpm / 2u : 1u;
    r = bpm * 103883u >> 8;                             /* (t a sample, Q16: 4 x 4096 x bpm / 60 / 44100) */
    return (uint32_t)(umul64(r, (uint32_t)ratio) >> 16);
}

/* ---- the songs' arithmetic, shared */
static const uint16_t XA_ATAN[257] RAM_RO(xa_atan) __attribute__((aligned(4))) = {   /* (atan(i / 32), Q13: read each sample, in RAM) */
    0, 256, 511, 766, 1019, 1270, 1518, 1764, 2007, 2246, 2481, 2712, 2939, 3161, 3378, 3591, 3798, 4000, 4197,
    4389, 4576, 4758, 4934, 5105, 5272, 5433, 5590, 5741, 5889, 6031, 6170, 6304, 6434, 6560, 6682, 6801, 6915,
    7027, 7134, 7239, 7340, 7439, 7534, 7627, 7717, 7804, 7889, 7971, 8051, 8129, 8204, 8277, 8349, 8418, 8486,
    8551, 8615, 8677, 8738, 8797, 8854, 8910, 8965, 9018, 9070, 9120, 9170, 9218, 9265, 9311, 9355, 9399, 9442,
    9484, 9524, 9564, 9603, 9641, 9679, 9715, 9751, 9786, 9820, 9853, 9886, 9918, 9950, 9981, 10011, 10040, 10069,
    10098, 10126, 10153, 10180, 10206, 10232, 10258, 10282, 10307, 10331, 10354, 10378, 10400, 10423, 10445, 10466,
    10487, 10508, 10529, 10549, 10569, 10588, 10607, 10626, 10645, 10663, 10681, 10699, 10716, 10733, 10750, 10767,
    10783, 10799, 10815, 10831, 10846, 10861, 10876, 10891, 10905, 10920, 10934, 10948, 10961, 10975, 10988, 11001,
    11014, 11027, 11040, 11052, 11065, 11077, 11089, 11100, 11112, 11124, 11135, 11146, 11157, 11168, 11179, 11190,
    11200, 11211, 11221, 11231, 11241, 11251, 11261, 11270, 11280, 11289, 11299, 11308, 11317, 11326, 11335, 11344,
    11352, 11361, 11370, 11378, 11386, 11395, 11403, 11411, 11419, 11427, 11434, 11442, 11450, 11457, 11465, 11472,
    11480, 11487, 11494, 11501, 11508, 11515, 11522, 11529, 11536, 11542, 11549, 11555, 11562, 11568, 11575, 11581,
    11587, 11593, 11599, 11606, 11612, 11617, 11623, 11629, 11635, 11641, 11646, 11652, 11658, 11663, 11669, 11674,
    11679, 11685, 11690, 11695, 11700, 11706, 11711, 11716, 11721, 11726, 11731, 11735, 11740, 11745, 11750, 11755,
    11759, 11764, 11769, 11773, 11778, 11782, 11787, 11791, 11795, 11800, 11804, 11808, 11813, 11817, 11821, 11825,
    11829, 11833, 11837, 11841, 11845, 11849};
static const uint16_t XA_TANH[257] = {
    0, 128, 256, 384, 511, 639, 766, 892, 1019, 1144, 1270, 1394, 1518, 1641, 1764, 1886, 2006, 2126, 2245, 2363,
    2480, 2596, 2710, 2823, 2936, 3047, 3156, 3265, 3372, 3477, 3581, 3684, 3786, 3886, 3984, 4081, 4177, 4271,
    4363, 4454, 4543, 4631, 4717, 4802, 4885, 4967, 5047, 5126, 5203, 5279, 5353, 5425, 5497, 5566, 5634, 5701,
    5766, 5830, 5893, 5954, 6014, 6072, 6129, 6185, 6239, 6292, 6344, 6395, 6444, 6492, 6539, 6585, 6630, 6673,
    6716, 6757, 6798, 6837, 6875, 6913, 6949, 6985, 7019, 7053, 7085, 7117, 7148, 7178, 7208, 7236, 7264, 7291,
    7317, 7343, 7367, 7392, 7415, 7438, 7460, 7481, 7502, 7523, 7543, 7562, 7580, 7599, 7616, 7633, 7650, 7666,
    7682, 7697, 7712, 7726, 7740, 7754, 7767, 7779, 7792, 7804, 7816, 7827, 7838, 7849, 7859, 7869, 7879, 7888,
    7897, 7906, 7915, 7923, 7931, 7939, 7947, 7954, 7962, 7969, 7975, 7982, 7988, 7995, 8001, 8006, 8012, 8017,
    8023, 8028, 8033, 8038, 8042, 8047, 8051, 8056, 8060, 8064, 8068, 8072, 8075, 8079, 8082, 8086, 8089, 8092,
    8095, 8098, 8101, 8104, 8106, 8109, 8112, 8114, 8116, 8119, 8121, 8123, 8125, 8127, 8129, 8131, 8133, 8135,
    8137, 8138, 8140, 8142, 8143, 8145, 8146, 8148, 8149, 8150, 8151, 8153, 8154, 8155, 8156, 8157, 8158, 8159,
    8160, 8161, 8162, 8163, 8164, 8165, 8166, 8167, 8167, 8168, 8169, 8170, 8170, 8171, 8172, 8172, 8173, 8173,
    8174, 8175, 8175, 8176, 8176, 8177, 8177, 8178, 8178, 8178, 8179, 8179, 8180, 8180, 8180, 8181, 8181, 8181,
    8182, 8182, 8182, 8183, 8183, 8183, 8183, 8184, 8184, 8184, 8184, 8185, 8185, 8185, 8185, 8186, 8186, 8186,
    8186, 8186, 8187};
static const uint16_t XA_CBRT[257] = {
    0, 1024, 1290, 1477, 1625, 1751, 1861, 1959, 2048, 2130, 2206, 2277, 2344, 2408, 2468, 2525, 2580, 2633, 2684,
    2732, 2780, 2825, 2869, 2912, 2954, 2994, 3034, 3072, 3109, 3146, 3182, 3217, 3251, 3285, 3317, 3350, 3381,
    3412, 3443, 3473, 3502, 3531, 3559, 3587, 3615, 3642, 3669, 3695, 3721, 3747, 3772, 3797, 3822, 3846, 3870,
    3894, 3918, 3941, 3964, 3986, 4009, 4031, 4053, 4075, 4096, 4117, 4138, 4159, 4180, 4200, 4220, 4240, 4260,
    4280, 4299, 4318, 4337, 4356, 4375, 4394, 4412, 4431, 4449, 4467, 4485, 4502, 4520, 4537, 4555, 4572, 4589,
    4606, 4623, 4639, 4656, 4672, 4689, 4705, 4721, 4737, 4753, 4769, 4784, 4800, 4816, 4831, 4846, 4861, 4876,
    4892, 4906, 4921, 4936, 4951, 4965, 4980, 4994, 5008, 5023, 5037, 5051, 5065, 5079, 5093, 5106, 5120, 5134,
    5147, 5161, 5174, 5187, 5201, 5214, 5227, 5240, 5253, 5266, 5279, 5292, 5304, 5317, 5330, 5342, 5355, 5367,
    5380, 5392, 5404, 5417, 5429, 5441, 5453, 5465, 5477, 5489, 5501, 5512, 5524, 5536, 5548, 5559, 5571, 5582,
    5594, 5605, 5616, 5628, 5639, 5650, 5661, 5673, 5684, 5695, 5706, 5717, 5728, 5739, 5749, 5760, 5771, 5782,
    5792, 5803, 5814, 5824, 5835, 5845, 5856, 5866, 5877, 5887, 5897, 5907, 5918, 5928, 5938, 5948, 5958, 5968,
    5978, 5988, 5998, 6008, 6018, 6028, 6038, 6048, 6057, 6067, 6077, 6087, 6096, 6106, 6115, 6125, 6135, 6144,
    6153, 6163, 6172, 6182, 6191, 6200, 6210, 6219, 6228, 6237, 6247, 6256, 6265, 6274, 6283, 6292, 6301, 6310,
    6319, 6328, 6337, 6346, 6355, 6364, 6372, 6381, 6390, 6399, 6408, 6416, 6425, 6434, 6442, 6451, 6459, 6468,
    6476, 6485, 6494, 6502};
static const uint16_t XA_CBRS[65] = {
    0, 256, 323, 369, 406, 438, 465, 490, 512, 533, 552, 569, 586, 602, 617, 631, 645, 658, 671, 683, 695, 706,
    717, 728, 738, 749, 758, 768, 777, 787, 795, 804, 813, 821, 829, 837, 845, 853, 861, 868, 876, 883, 890, 897,
    904, 911, 917, 924, 930, 937, 943, 949, 956, 962, 968, 974, 979, 985, 991, 997, 1002, 1008, 1013, 1019, 1024};
static inline __attribute__((always_inline)) int32_t xa_sin(uint32_t ph)   /* (sine_i, inlined in the songs' loops) */
{
    uint32_t i = ph >> 22, k = i & 255u, m = i & 256u ? 256u - k : k;
    int32_t a = SINE_Q[m], b = SINE_Q[i & 256u ? m - 1u : m + 1u], s = -(int32_t)((i >> 9) & 1u);
    a = (a ^ s) - s;
    b = (b ^ s) - s;
    return a + (((b - a) * (int32_t)((ph >> 7) & 0x7FFFu)) >> 15);
}
static const uint32_t XA_SEMI[12] = {65536, 69433, 73562, 77936, 82570, 87480, 92682, 98193, 104032, 110218, 116772, 123715};
static uint32_t xa_oct(uint32_t base, int32_t n)        /* base 2^(n / 12): a note's phase a sample */
{
    int32_t o = n >= 0 ? n / 12 : -((11 - n) / 12);   /* (its octave, below 0 too) */
    uint32_t f = (uint32_t)(umul64(base, XA_SEMI[n - o * 12]) >> 16);
    return o >= 0 ? f << o : f >> -o;
}
static const uint16_t XA_ATAN2[57] = {11844, 11958, 12049, 12123, 12185, 12238, 12283, 12322, 12356, 12386, 12413, 12437, 12458, 12478, 12496, 12512, 12527, 12540, 12553, 12565, 12575, 12586, 12595, 12604, 12612, 12620, 12627, 12634, 12640, 12647, 12652, 12658, 12663, 12668, 12673, 12677, 12682, 12686, 12690, 12694, 12697, 12701, 12704, 12707, 12710, 12713, 12716, 12719, 12722, 12724, 12727, 12729, 12731, 12734, 12736, 12738, 12740};   /* (pi / 2 - 1 / y at y 8 .. 64, as v5 had it a sample) */
static inline __attribute__((always_inline)) int32_t xa_atan(int32_t y)                       /* atan(y) (Q13 in and out) */
{
    int32_t a = y < 0 ? -y : y, r;
    if (a < 8 * XQ) { uint32_t i = (uint32_t)a >> 8; r = XA_ATAN[i] + (((XA_ATAN[i + 1u] - XA_ATAN[i]) * (a & 255)) >> 8); }
    else r = 12868 - (int32_t)((uint32_t)XQ * XQ / (uint32_t)a);   /* (pi / 2 - 1 / y) */
    return y < 0 ? -r : r;
}
static inline __attribute__((always_inline)) int32_t xa_tanh(int32_t y)                       /* tanh(y) (Q13 in and out) */
{
    int32_t a = y < 0 ? -y : y, r;
    if (a < 4 * XQ) { uint32_t i = (uint32_t)a >> 7; r = XA_TANH[i] + (((XA_TANH[i + 1u] - XA_TANH[i]) * (a & 127)) >> 7); }
    else r = XQ;
    return y < 0 ? -r : r;
}
static inline __attribute__((always_inline)) int32_t xa_clp(int32_t x) { return xa_atan(x * 4915 >> 12) * 27307 >> 15; }   /* clp(n) = atan(1.2 n) / 1.2 */
/* e(a, b, c)'s line: 1 - min(a b, 1) (Q15), a the age in samples */
#define XE(age, b) xa_r6e(age, (uint32_t)(FS / (b)), (uint32_t)((b) * 32768.0 * 256.0 / FS + 0.5))
static int32_t xa_r6e(uint32_t age, uint32_t lim, uint32_t kq8)
{
    uint32_t d;
    if (age >= lim) return 0;
    d = age * kq8 >> 8;
    return d >= 32768u ? 0 : 32768 - (int32_t)d;
}
/* (v1.8.2) x / 3 as C rounds it (dsp.c sdiv3, bit for bit), its 32 x 32 -> 64 product in core.h's helper: dsp.c's
 * inlined it per sample in xv_bass06 beside a load (the FM-1's multiply fault, felucca-bsp docs/CPU.md: a register now
 * and then a bit off, a crash minutes in; tools/build.py mul64_near_loads, a RADIO function flagged fails the build) */
static inline __attribute__((always_inline)) int32_t xa_sdiv3(int32_t x) { return (int32_t)(mul64(x, 0x55555556) >> 32) + (int32_t)((uint32_t)x >> 31); }
static int32_t xa_sqrt15(int32_t u)                     /* sqrt of u (Q15) */
{
    uint32_t v = (uint32_t)u << 15, r = 0, b = 1u << 30;
    while (b > v) b >>= 2;
    while (b) { if (v >= r + b) { v -= r + b; r = (r >> 1) + b; } else r >>= 1; b >>= 2; }
    return (int32_t)r;
}
static inline __attribute__((always_inline)) int32_t xa_pb(uint32_t t, uint32_t dt)           /* half a polyBLEP (Q13) at t (Q32) from a step, dt a sample's phase */
{
    uint32_t d = dt >> 16, x;
    if (!d) return 0;
    if (t < dt) { x = ((t >> 16) << 13) / d; x = XQ - x; return -(int32_t)(x * x >> 14); }
    if (t > (uint32_t)-dt) { x = (((uint32_t)-t >> 16) << 13) / d; x = XQ - x; return (int32_t)(x * x >> 14); }
    return 0;
}
static inline __attribute__((always_inline)) int32_t xa_sq(uint32_t q, uint32_t dt)           /* (j 2 & 1): a phase's top bit, 0 or 1 (Q13), band-limited */
{
    return (int32_t)(q >> 31) * XQ + xa_pb(q - 0x80000000u, dt) - xa_pb(q, dt);
}
static inline __attribute__((always_inline)) uint32_t xa_noise(uint32_t x) { x *= 0x9E3779B1u; x ^= x >> 15; x *= 0x85EBCA77u; return x ^ (x >> 13); }

static const uint16_t XA_SQRT[65] = {
    0, 4096, 5792, 7094, 8192, 9159, 10033, 10837, 11585, 12288, 12952, 13584, 14189, 14768, 15325, 15863, 16384,
    16888, 17377, 17854, 18317, 18770, 19211, 19643, 20066, 20479, 20885, 21283, 21673, 22057, 22434, 22805, 23170,
    23529, 23883, 24232, 24575, 24914, 25249, 25579, 25905, 26226, 26544, 26858, 27169, 27476, 27780, 28080, 28377,
    28671, 28962, 29250, 29536, 29818, 30098, 30376, 30651, 30923, 31193, 31461, 31727, 31990, 32251, 32510, 32767};
static const uint16_t XA_R2P[8] = {32768, 24576, 18432, 13824, 10368, 7776, 5832, 4374};   /* (.75^m) */
static const uint32_t XA_R2C[9][3] = {                  /* the chords: o, o / 2, o / 2.01's phase a sample (2^(n / 12) 1) */
    {3191205, 6382409, 6414321}, {3195572, 6391144, 6423099}, {6381163, 12762327, 12826138}, {6398649, 12797299, 12861285},
    {6334179, 12668359, 12731701}, {6444057, 12888114, 12952554}, {12754858, 25509715, 25637264},
    {12870354, 25740709, 25869412}, {12789789, 25579577, 25707475}};
static const uint16_t XA_R2G[6][13] = {   /* (the sine chords' tones, notes 0 .. 12: |1 + H| through the combs, Q12) */
    {6492, 6395, 6262, 25736, 5798, 6285, 8063, 9750, 6247, 9019, 6858, 7976, 5464},
    {5464, 8357, 9708, 17012, 11229, 7822, 6125, 36690, 5418, 6150, 9438, 6863, 7613},
    {5630, 7998, 6493, 18081, 5594, 11185, 6844, 8397, 5653, 6376, 18685, 7778, 11687},
    {6608, 6489, 6389, 33969, 5617, 6348, 8713, 8930, 6182, 8252, 7493, 8884, 5495},
    {5495, 7824, 11170, 30555, 8616, 8004, 6159, 25805, 5397, 6098, 13080, 6763, 6697},
    {5721, 8776, 6662, 12360, 5464, 7562, 7784, 7114, 6342, 6707, 10808, 9862, 8610}};
static const uint16_t XA_R2GB[2][15] = {   /* (the bass's fundamentals, notes 0 .. 14) */
    {6807, 9974, 7953, 8057, 10804, 7162, 6093, 9258, 9638, 11273, 8786, 7210, 7049, 14100, 7197},
    {7191, 14031, 7129, 6010, 8532, 7305, 7254, 9140, 8596, 9018, 6577, 8962, 6362, 14544, 8655}};
enum { XV_NONE, XV_KICK06, XV_SNARE06, XV_HAT, XV_LEAD06, XV_BASS06, XV_ARP01, XV_BASS01, XV_HAT01, XV_KICK01, XV_SNARE01,
       XV_KICK02, XV_SNARE02, XV_MEL02, XV_BASS02, XV_808, XV_REESE, XV_PLUCK, XV_CRACKLE, XV_CH, XV_CH02 = XV_CH, XV_EP,
       XV_SUPER, XV_ORGAN, XV_SYN, XV_SYN3, XV_N };   /* (from XV_CH: three notes a step, but XV_SYN's one; v1.8.0: SYN, a
                                                         * station's synth in a role's place, xa_vary) */
/* ---- the VOICE LIBRARY: the owner's references' voices, ported faithfully (fixed point, the full rate, their own
 * arithmetic), each with its parameters; a SONG is a table of them (XA_SONGS): its tempo, its keys, its output stage,
 * and per role (kick snare hat bass lead pad texture) a voice, its parameters, its trigger pattern (digits, a step
 * 2^rp 16ths) and its notes (base36 semitones, a step 2^rn 16ths; '.' none). A voice renders its role's block (Q13)
 * from the song's place; the song's output stage mixes them (REF06's: clp of the kick and snare, the hat, the
 * sidechained lead and bass; REF01's: their sum clamped; REF02's: atan of the music under its sidechain and the drums) */
#define XA_NR 7u                                        /* roles: kick snare hat bass lead pad texture */
typedef struct {
    uint8_t v, rp, rn, gain;                            /* the voice (XV_*), the pattern's and the notes' step (log2 of
                                                         * 16ths), the gain (64: 1) */
    int8_t nb;                                          /* the notes' base (semitones) */
    uint8_t lp, ln, rsv;                                /* the pattern's and the notes' length (steps, a power of 2) */
    const char *pat, *nts;
    int16_t p[4];                                       /* the voice's parameters */
} xa_role_t;
typedef struct {
    const char *name;
    uint8_t bpm, bspan, trs, out;                       /* tempo, a play's +-, its keys (a mask of XA_TRS), the output
                                                         * stage (XO_*) */
    uint8_t gain, rsv[3];                               /* the output's gain (64: 1); (v1.9.0) rsv[0], rsv[1] & 15 its pitch
                                                         * classes (C bit 0), rsv[1] >> 4 its tonic (xa_key) */
    xa_role_t r[XA_NR];
} xa_song_t;
enum { XO_06, XO_01, XO_02 };
typedef struct {                                        /* a voice's block */
    xa_in_t *s;
    const xa_role_t *r;
    uint32_t *w;                                        /* its state (words of the voice's union) */
    int32_t *o;                                         /* its output (Q13) */
    uint32_t n, rt, t0, f0, c;                          /* samples, the clock, the core */
    uint32_t fresh;                                     /* (the role back after a silence: its step not a new hit) */
    uint32_t k, vy, sty;                                /* (v1.8.0) the role (0 .. 6), the play's variety (xa_vy: 0 none), the
                                                         * block's part (its kind: xa_play) */
    int32_t hp, mo;                                     /* .. its harmony's shift (xa_vhp), the role's motif step */
    uint32_t inv;                                       /* .. its chord's notes raised an octave */
} xa_vc_t;
static uint32_t xa_ka[2][CTL] __attribute__((section(".pool"), aligned(4)));   /* the kick's age at each sample (the
                                                         * sidechain's; one a core) */
static union { int32_t b[4][CTL]; xa_in_t ps; } xa_rb[2] __attribute__((section(".pool"), aligned(4)));   /* a role's block, then the mix's
                                                         * three groups: kick and snare (REF06's clp), hat and texture,
                                                         * the music (its sidechain); (v1.8.1) between the radio's
                                                         * blocks a REF pad's place (xa_pad: the same core's, at other
                                                         * times) */
#define XT(c, i) ((c)->t0 + (((c)->f0 + (c)->rt * ((i) + 1u)) >> 16))   /* (t at sample i) */
#define XF(c, i) (((c)->f0 + (c)->rt * ((i) + 1u)) & 0xFFFFu)           /* (.. its fraction) */
static uint32_t xa_seg(const xa_vc_t *c, uint32_t i)    /* a segment from sample i: to the next 16th, 16 samples at most */
{
    uint32_t ti = XT(c, i), e = c->n;
    if (c->rt) e = i + (((((((ti >> 12) + 1u) << 12) - ti) << 16) - XF(c, i)) + c->rt - 1u) / c->rt;
    if (e > i + 16u) e = i + 16u;
    return e < c->n ? (e > i ? e : i + 1u) : c->n;
}
#define XI(c, ...) do { if (!(c)->s->x || (c)->fresh) { uint32_t *z_[] = {__VA_ARGS__}, k_; for (k_ = 0; k_ < NELEM(z_); k_++) *z_[k_] = k_ ? 1u << 24 : (c)->s->x ? ((c)->t0 >> 12) >> (c)->r->rp : ~0u; } } while (0)   /* (the first block: the
                                                         * step not yet seen (the first), the ages long ago (the rest)) */
/* ---- (v1.8.0, the owner: "a bit more variety") a play's VARIETY, all from its sid (xa_vy; 0: none, the song as written:
 * tests, a quarter of the plays): the drums' masks (4 a role, the downbeats kept) and a fill at a section's end; the
 * harmony: the phrase's second half moved (iv, bVII, bVI: the whole texture, a sequence), the chords inverted; the
 * lead's last bar of a phrase a neighbour of its notes (its first bars the hook as written); the sections' roles (one
 * out now and then, a build without its kick at its end); the output's drive. Tables, a hash: no state */
static const uint16_t XA_DADD[3][4] = {{0, 0x0400u, 0x2004u, 0x0420u}, {0, 0x8000u, 0x0080u, 0x8040u}, {0, 0x0080u, 0x4040u, 0x0808u}};   /* (a 16th each
                                                         * bit, bar's step 0 the lowest: hits added) */
static const uint16_t XA_DDEL[3][4] = {{0, 0, 0x0040u, 0}, {0, 0, 0, 0x0010u}, {0, 0x2222u, 0x8888u, 0xAAAAu}};   /* (.. taken: the hats' 16ths thinned) */
static const int8_t XA_VPROG[4] = {0, 5, -2, -4};      /* (the second half of an 8-bar phrase: iv, bVII, bVI) */
static __attribute__((noinline)) uint32_t xa_vy(const xa_in_t *s)
{
    uint32_t h = xa_h(s->sid ^ 0xA5F1E7u);
#ifdef XA_DBG
    if (xa_dbg & (128u | 256u | 2048u)) return 0;       /* (2048: no play's variety) */
#endif
#ifdef XA_NOVAR
    return 0;                                           /* (a build without the plays' variety: cpu_lines' CL_DEFS) */
#endif
    return (h & 3u) == 0u ? 0u : h | 1u;                /* (a quarter of the plays as written) */
}
static inline __attribute__((always_inline)) int32_t xa_vnote(const xa_vc_t *c, uint32_t ti, uint32_t k)   /* the play's
                                                         * move of a note (semitones; in xa_note's RAM code: the echoes call
                                                         * it each sample): the harmony (its part's shift, xa_play's vc.hp,
                                                         * on bars 5 .. 8 of the notes' own 8: a chord 4 bars at least), a
                                                         * chord's inversion, the motif's last bar a step off every other note */
{
    uint32_t bar = ti >> 16;
    int32_t d = (bar >> c->s->hr) & 4u ? c->hp : 0;
    if (k < c->inv) d += 12;
    if (c->mo && (bar & 3u) == 3u && (((ti >> 12) >> c->r->rn) & 1u)) d += c->mo;
    return d;
}
static __attribute__((noinline)) int32_t xa_vhp(uint32_t v, uint32_t ty)   /* a part's harmony: the shift of bars 5 .. 8 */
{
    uint32_t pv = v >> 4 & 3u;
    if (!v) return 0;
#ifdef XA_DBG
    if (xa_dbg & 8192u) return 0;
#endif
    if (ty == XS_BREAK || ty == XS_BRIDGE) pv = 1u + (v >> 10) % 3u;   /* (a part of its own: its progression) */
    return ty == XS_INTRO || ty == XS_OUTRO || !pv ? 0 : XA_VPROG[pv];
}
static __attribute__((noinline)) void xa_vset(xa_vc_t *c)   /* the block's: the play's variety, its part, its harmony */
{
    uint32_t sb;
    c->vy = xa_vy(c->s);
    c->sty = c->s->f.ty[xa_sec_at(&c->s->f, c->s->t >> 16, &sb)];
    c->hp = xa_vhp(c->vy, c->sty);
    if (!(c->s->hok >> (c->hp == 5 ? 0 : c->hp == -2 ? 1 : 2) & 1u)) c->hp = 0;   /* (v1.9.0: HARM FOLLOW, out of the
                                                         * project's scale: none) */
}
static __attribute__((noinline)) void xa_vrole(xa_vc_t *c)   /* .. the role's: its chord's inversion, its motif's step */
{
    c->inv = c->k == 5u && c->r->v >= XV_CH ? (c->vy >> 6 & 3u) % 3u : 0u;
    c->mo = c->k == 4u && (c->vy >> 8 & 1u) ? ((c->vy >> 9 & 1u) ? 2 : -1) : 0;
    if (c->mo && !(c->s->hok >> (c->mo > 0 ? 4 : 3) & 1u)) c->mo = 0;   /* (v1.9.0: likewise) */
}
static __attribute__((noinline)) uint32_t xa_vtrig(const xa_vc_t *c, uint32_t ti, uint32_t d)   /* (v1.8.0) a trigger as the play has it */
{
    if (c->s->hr && (c->k == 3u || c->k == 4u) && !c->r->rp && ((ti >> 12) & 1u)) d = 0u;   /* (v1.8.0: not frantic: the
                                                         * bass's and the lead's 16ths to the 8ths) */
    if (c->vy && c->k < 3u && c->r->rp <= 1u
#ifdef XA_DBG
        && !(xa_dbg & 16384u)
#endif
        ) {         /* (v1.8.0) the play's drums: its mask, a fill at a section's end */
        uint32_t u = (ti >> 12) & 15u, m = c->vy >> 12 & 3u, sb, sk = xa_sec_at(&c->s->f, ti >> 16, &sb);
        if ((XA_DADD[c->k][m] >> u & 1u) && !d) d = 1u;
        if ((XA_DDEL[c->k][m] >> u & 1u) && u & 3u) d = 0u;
        if (c->k == 1u && (c->vy >> 14 & 1u) && u >= 12u && (ti >> 16) + 1u == sb + c->s->f.len[sk] && c->s->f.ty[sk] != XS_OUTRO)
            d = u - 11u;                                /* (the fill: its last beat, louder) */
    }
    return d;
}
static uint32_t xa_trig(const xa_vc_t *c, uint32_t ti, uint32_t *last)   /* the role's pattern at t: its level (1 .. 9)
                                                         * when its step begins there */
{
    uint32_t st = (ti >> 12) >> c->r->rp, d;
    if (st == *last || !c->r->pat) return 0;
    *last = st;
    d = (uint8_t)c->r->pat[st & (c->r->lp - 1u)];
    d = d >= '1' && d <= '9' ? d - '0' : 0u;
    if (c->s->hr || c->vy) d = xa_vtrig(c, ti, d);     /* (v1.8.0: the play's, xa_vtrig) */
    return d;
}
static int32_t xa_note(const xa_vc_t *c, uint32_t ti, uint32_t k)   /* the role's note at t (its k-th of a step), -128 none */
{
    uint32_t d;
    if (!c->r->nts) return -128;
    uint32_t tn = c->k >= 3u && c->k <= 5u ? ti >> c->s->hr : ti;   /* (v1.8.0) harmonic rhythm: a song whose chords
                                                         * change in under 2 bars, its notes' time slowed 2, 4, 8 x */
    d = (uint8_t)c->r->nts[((((tn >> 12) >> c->r->rn) & (c->r->ln - 1u)) * (c->r->v >= XV_CH && c->r->v != XV_SYN ? 3u : 1u) + k)];
    if (d == '.') return -128;
    return (int32_t)(d <= '9' ? d - '0' : d >= 'a' ? d - 'a' + 10u : d - 'A' + 10u) + c->r->nb + c->s->tr + (c->vy ? xa_vnote(c, ti, k) : 0);
}
static uint32_t xa_inc(const xa_vc_t *c, uint32_t base, int32_t n)   /* a note's phase a sample, the chop's pitch on it */
{
    return (uint32_t)(umul64(xa_oct(base, n), (uint32_t)c->s->ratio) >> 16);
}
static int32_t xa_ev(uint32_t age, uint32_t bq4)        /* e(a, b)'s line, 1 - min(a b, 1) (Q15): a in samples, b x 16 */
{
    uint32_t d;
    if (!bq4 || age >= FS * 16u / bq4) return 0;
    d = age * (bq4 * 12176u >> 10) >> 8;
    return d >= 32768u ? 0 : 32768 - (int32_t)d;
}
#define XS(a) ((a) < (1u << 24) ? (a) : 1u << 24)
static uint32_t xa_hz2inc(uint32_t hzq8, int32_t ratio) { return (uint32_t)(umul64(hzq8 * 380u + (hzq8 * 111u >> 8), (uint32_t)ratio) >> 16); }

#define XA_D3S 15150569u                                /* (v1.9.0) D#3 at A 440, a sample's phase: REF01's arp and bass (its
                                                         * own 15046994 was 12 cents flat, under the songs' other voices) */
/* -- REF06's: the kick, a sine swept p0 / (1 + p1 x 100 A) + p2 Hz, its line e(A, p3 / 16)^.5 x 1.2 (p0 3000, p1 12, p2 45,
 * p3 112); its age for the sidechain */
static void xv_kick06(xa_vc_t *c)
{
    uint32_t *pa = &c->w[0], *A = &c->w[1], *last = &c->w[2], i, e, j;
    const int16_t *p = c->r->p;
    XI(c, last, A);
    for (i = 0; i < c->n; i = e) {
        uint32_t ti = XT(c, i), lv = xa_trig(c, ti, last), a1;
        int32_t ka, kb, ki, kj, k2;
        if (lv) *A = *pa = 0;
        e = xa_seg(c, i); a1 = *A + (e - i);
        ka = xa_sqrt15(xa_ev(*A, (uint32_t)p[3])) * 39322 >> 15; kb = xa_sqrt15(xa_ev(a1, (uint32_t)p[3])) * 39322 >> 15;
        ki = (int32_t)xa_hz2inc((uint32_t)p[0] * 112896u / (441u + (uint32_t)p[1] * *A) + (uint32_t)p[2] * 256u, c->s->ratio);
        kj = (int32_t)xa_hz2inc((uint32_t)p[0] * 112896u / (441u + (uint32_t)p[1] * a1) + (uint32_t)p[2] * 256u, c->s->ratio);
        k2 = (int32_t)(e - i);
        kb = (kb - ka) / k2; kj = (kj - ki) / k2;      /* (the lines' steps) */
        for (j = 0; i + j < e; j++, ka += kb, ki += kj) {
            c->o[i + j] = ka ? (xa_sin(*pa) >> 2) * ka >> 15 : 0;
            *pa += (uint32_t)ki;
            xa_ka[c->c][i + j] = *A + j;
        }
        *A = XS(a1);
    }
}
/* -- REF06's: the snare, the noise less its resonant low pass, (e(B,40)^3 / 3 + e(B,p2/16)^2 min(15 B, 1)^1.5) 2, and a
 * tone swept p0 e(B,50)^6 + 200 e(B,25)^2 + p1 Hz, e(B,p3/16)^2 1.7 (p0 2000, p1 100, p2 80, p3 160) */
static void xa_sn06k(const int16_t *p, uint32_t a, int32_t ratio, int32_t *k)   /* (its noise and tone lines, its
                                                         * phase a sample, at the age a) */
{
    k[0] = k[1] = k[2] = 0;
    if (a < FS / 5u) {
        int32_t e40 = xa_ev(a, 640u), e5 = xa_ev(a, (uint32_t)p[2]), e50 = xa_ev(a, 800u), e25 = xa_ev(a, 400u), e10 = xa_ev(a, (uint32_t)p[3]);
        int32_t m = a >= FS / 15u ? 32768 : (int32_t)(a * 15u * 32768u / FS);
        e40 = (e40 * e40 >> 15) * e40 >> 15;
        m = m * xa_sqrt15(m) >> 15;
        k[0] = xa_sdiv3(e40) + ((e5 * e5 >> 15) * m >> 15);
        k[1] = (e10 * e10 >> 15) * 55706 >> 15;
        e50 = e50 * e50 >> 15; e50 = (e50 * e50 >> 15) * e50 >> 15;
        k[2] = (int32_t)xa_hz2inc(((uint32_t)((int32_t)p[0] * e50 + 200 * (e25 * e25 >> 15)) >> 7) + (uint32_t)p[1] * 256u, ratio);
    }
}
static void xv_snare06(xa_vc_t *c)
{
    uint32_t *pb = &c->w[0], *B = &c->w[1], *last = &c->w[4], i, e, j, m;
    int32_t *sx = (int32_t *)&c->w[2], *sy = (int32_t *)&c->w[3];
    XI(c, last, B);
    for (i = 0; i < c->n; i = e) {
        int32_t k0[3], k1[3], kl;
        if (xa_trig(c, XT(c, i), last)) *B = *pb = 0;
        e = xa_seg(c, i); kl = (int32_t)(e - i);
        xa_sn06k(c->r->p, *B, c->s->ratio, k0); xa_sn06k(c->r->p, *B + (e - i), c->s->ratio, k1);
        for (m = 0; m < 3u; m++) k1[m] = (k1[m] - k0[m]) / kl;
        for (j = i; j < e; j++) {
            int32_t ns = (int32_t)xa_noise(c->s->x + j) >> 18;
            *sx += 892 * (ns - *sx + (4666 * (*sx - *sy) >> 12)) >> 12;   /* (f .2, q .5) */
            *sy += 892 * (*sx - *sy) >> 12;
            c->o[j] = (k0[0] | k0[1]) ? ((ns - *sx) * (k0[0] >> 2) >> 12) + ((xa_sin(*pb) >> 2) * k0[1] >> 15) : 0;
            *pb += (uint32_t)k0[2];
            for (m = 0; m < 3u; m++) k0[m] += k1[m];
        }
        *B = XS(*B + (e - i));
    }
}
/* -- REF06's and REF02's: the hat, six squares (n T & 1: 800 540 523 370 304 205, over p0: 88200 their half, 44100 at
 * them) and the noise / p3, its band pass (z p2) and high shelf; p1 0: e(C, 5 / k)^6 .37 k 2 1.4 (the level k its
 * pattern's); 1: e(C,6)^2 before, 1.5 e(C,8)^2 and REF02's sidechain after */
static const uint16_t XA_HN[6] = {1600, 1080, 1046, 740, 608, 410};
static inline __attribute__((always_inline)) int32_t xa_sch2(uint32_t ti, uint32_t fr)        /* REF02's sidechain: ([T % 1, 1][1 & T])^2 (Q15) */
{
    uint32_t F = ((ti & 8191u) << 3 | fr >> 13) & 0xFFFFu;
    return (ti >> 13) & 1u ? 32768 : (int32_t)(F * F >> 17);
}
static void xv_hat(xa_vc_t *c)
{
    uint32_t *C = &c->w[0], *q6 = &c->w[4], *last = &c->w[10], *lev = &c->w[11], i, e, j, k;
    int32_t *h = (int32_t *)&c->w[1];
    const int16_t *p = c->r->p;
    uint32_t den = (uint32_t)p[0] * 100u;
    XI(c, last, C);
    for (i = 0; i < c->n; i = e) {
        uint32_t ti = XT(c, i), lv = xa_trig(c, ti, last);
        int32_t e0, e1, d2;
        if (lv) { *C = 0; *lev = lv; }
        e = xa_seg(c, i);
        if (!p[1]) {
            uint32_t kk = *lev ? *lev : 1u;
            e0 = xa_ev(*C, 80u / kk); e0 = e0 * e0 >> 15; e0 = (e0 * e0 >> 15) * e0 >> 15;
            e0 = e0 * (int32_t)(kk * 24248u) >> 15;      /* (.37 k 2) */
            e0 += e0 * 13107 >> 15;                      /* (x 1.4) */
            e1 = e0;
        } else {
            int32_t a = xa_ev(*C, 96u), b = xa_ev(*C, 128u);
            e0 = a * a >> 15;                            /* (before the filters) */
            e1 = (b * b >> 15) * 3 >> 1;                 /* (after them) */
        }
        d2 = e1;
        for (j = i; j < e; j++) {
            int32_t ns = (int32_t)xa_noise(c->s->x + j) >> 18, n6, v;
            for (n6 = -3, k = 0; k < 6u; k++) {
                uint32_t q = q6[k] + XA_HN[k];
                if ((q & 0x7FFFFFFFu) >= den) q = (q - den) ^ 0x80000000u;
                q6[k] = q; n6 += (int32_t)(q >> 31);
            }
            n6 = n6 * (XQ / 2) + (ns * p[3] >> 15);
            if (p[1]) n6 = n6 * (e0 >> 2) >> 13;
            h[0] += 2007 * (n6 - h[0] + (p[2] * (h[0] - h[1]) >> 12)) >> 12;   /* (f 6880 pi / FS) */
            h[1] += 2007 * (h[0] - h[1]) >> 12;
            h[2] += 5628 * (n6 - h[2]) >> 12;           /* (f 21000 pi at 48 kHz) */
            v = n6 - h[2] + ((h[0] - h[1]) * 6554 >> 15);
            v = v * (d2 >> 2) >> 13;
            if (p[1]) v = v * (xa_sch2(XT(c, j), XF(c, j)) >> 3) >> 12;
            c->o[j] = v;
        }
        *C = XS(*C + (e - i));
    }
}
/* -- REF06's: the lead, o(n) / 2 (p0: o(0)'s phase a sample, 18455699), its vibrato 1 + sin(9 T) / 80; the bits of its
 * phase (polyBLEP), 1 / (1 + 20 F), 1 / (2 + 15 F), the DC out; the pattern its gate */
static void xv_lead06(xa_vc_t *c)
{
    uint32_t *p0 = &c->w[0], *F = &c->w[1], *li = &c->w[3], *last = &c->w[4], *nst = &c->w[5], i, e, j;
    int32_t *f1 = (int32_t *)&c->w[2];
    XI(c, last, F);
    for (i = 0; i < c->n; i = e) {
        uint32_t ti = XT(c, i), f0, f1a, ns = (ti >> 12) >> c->r->rn;
        int32_t a1, a2, b1, b2, lv, k2;
        if (xa_trig(c, ti, last)) *F = *p0 = 0;
        if (ns + 1u != *nst || !*li) { int32_t nt = xa_note(c, ti, 0); *nst = ns + 1u; *li = nt < -64 ? 0u : xa_inc(c, (uint32_t)c->r->p[0] << 10, nt); }
        e = xa_seg(c, i); k2 = (int32_t)(e - i);
        f0 = *F; f1a = *F + (e - i);
        a1 = (int32_t)(18063360u / (2205u + f0)); a2 = (int32_t)(18063360u / (2205u + f1a));
        b1 = (int32_t)(361267200u / (88200u + 15u * f0)); b2 = (int32_t)(361267200u / (88200u + 15u * f1a));
        lv = (int32_t)(mul64((int32_t)(*li >> 2), (xa_sin((c->s->x + i) * 139500u) * 819 >> 16)) >> 13);
        a2 = (a2 - a1) / k2; b2 = (b2 - b1) / k2;
        for (j = 0; i + j < e; j++, a1 += a2, b1 += b2) {
            uint32_t inc = *li + (uint32_t)lv;
            int32_t ea = a1, eb = b1, hh;
            hh = (xa_sq(*p0, inc) * ea + xa_sq(*p0 << 1, inc << 1) * eb + (xa_sq(*p0 << 2, inc << 2) * eb >> 1)) >> 13;
            hh = hh * 19661 >> 15;
            *f1 += 355 * (hh - *f1) >> 12;
            c->o[i + j] = *li ? hh - *f1 : 0;
            *p0 += inc;
        }
        *F = XS(f1a);
    }
}
/* -- REF06's: the bass, o(n) / 16 (p0 x 1024: o(0)'s), three phases (+-2 %, the other two an octave up every other 8th),
 * ((g1 - .75) % 1 256 ^ p1) / 384 through its resonant low pass on the 16th (.7 / (1 + 11 I)), the pulses, the half sine,
 * atan; .75 the mean of its two sides */
static void xv_bass06(xa_vc_t *c)
{
    uint32_t *ph = &c->w[0], *bi = &c->w[8], *nst = &c->w[9], i, e, j;
    int32_t *f = (int32_t *)&c->w[3];                   /* b1 b2 b3 fl fr */
    for (i = 0; i < c->n; i = e) {
        uint32_t ti = XT(c, i), Iq = ti & 4095u, ns = ti >> 12;
        int32_t fb, zb, ib, vb;
        if (ns + 1u != *nst) { int32_t nt = xa_note(c, ti, 0); *nst = ns + 1u; *bi = nt < -64 ? 0u : xa_inc(c, (uint32_t)c->r->p[0] << 10, nt); }
        e = xa_seg(c, i);
        fb = (int32_t)(12782182u / (4096u + 11u * Iq));
        zb = 2744 + (int32_t)(2744u * 4096u / (uint32_t)(4096 - fb));
        ib = (int32_t)(16777216u / (4096u + Iq));
        vb = (int32_t)(Iq * 13107u >> 15);
        for (j = i; j < e; j++) {
            uint32_t j2 = XT(c, j) >> 12 & 2u ? 2u : 1u;
            int32_t t2 = (int32_t)(ph[1] >> 19) * 2 - XQ, t3 = (int32_t)(ph[2] >> 19) * 2 - XQ, v, ba, cc, bl, br;
            v = (int32_t)(ph[0] >> 8) - (192 << 16);
            v = v < 0 ? -((-v) >> 16) : v >> 16;
            ba = xa_sdiv3((v ^ c->r->p[1]) * 64);
            f[0] += fb * (ba - f[0] + (zb * (f[0] - f[1]) >> 12)) >> 12;
            f[1] += fb * (f[0] - f[1]) >> 12;
            f[2] += 444 * (ba - f[2]) >> 12;
            t2 = t2 < 0 ? -t2 : t2; t3 = t3 < 0 ? -t3 : t3;
            f[3] += fb * ((t2 > vb ? vb : vb - XQ) - f[3]) >> 12;
            f[4] += fb * ((t3 > vb ? vb : vb - XQ) - f[4]) >> 12;
            ba = (ba - f[2] + f[0]) * ib >> 12;
            cc = (xa_sin(ph[0] >> 1) >> 2) - XQ / 2;
            bl = xa_clp(2 * cc + ba + ((f[3] * 22938 >> 15) * ib >> 12));
            br = xa_clp(2 * cc + ba + ((f[4] * 22938 >> 15) * ib >> 12));
            c->o[j] = *bi ? (bl + br) * 3 >> 3 : 0;
            ph[0] += *bi;
            ph[1] += (uint32_t)(umul64(*bi, 64225u) >> 16) * j2;
            ph[2] += (uint32_t)(umul64(*bi, 66847u) >> 16) * j2;
        }
    }
}
/* -- REF01's: all of the song's place (r: a 16th 8192); the arp, two saws (one +-0.5 % the sides' mean) / 1.5, its line
 * over the step (depth .75, 1 every other 4 bars), p0 echoes p1 16ths apart / 1 2 3 4 (4, 6); the bass, a saw / 8 and
 * one an octave up detuned, its pump (r / l % 2) (1 - r % u / 1E4), subtracted; the hat (48 random - 24) (1 - r / u %
 * 1)^4; the kick 100 sin(6 cbrt(r % l)) (1 - r / l % 1); the snare (t sin(t >> 2) & 32) - 16 over a beat */
static const uint8_t XA_R1E[4] = {128, 64, 43, 32};
static inline __attribute__((always_inline)) int32_t xa_saw(uint32_t ph) { return (int32_t)(ph >> 20) - 2048; }
#define XR(c, i) ((XT(c, i) * 2u + (XF(c, i) >> 15)) & 0xFFFFFu)   /* (r at sample i) */
/* (v1.9.0) .. no echoes (p0 0: TECHNO's, BRKCOR's lead, silent until now): its own note held, the two saws as an echo's,
 * a decay to SUSTAIN (p3 %) over half a 16th, then its release to 0 over p2 16ths from the note; a rest holds the note
 * before it, releasing; the next note cuts it */
static __attribute__((noinline)) void xv_arp01r(xa_vc_t *c)
{
    uint32_t i, *an = &c->w[0], *ai = &c->w[1], *st = &c->w[4], *on = &c->w[5];
    uint32_t sh = 12u + c->r->rn + (c->k >= 3u && c->k <= 5u ? c->s->hr : 0u), L = (uint32_t)clamp(c->r->p[2], 1, 63) << 12, inv = 0xFFFFFFFFu / L;
    int32_t S = clamp(c->r->p[3], 0, 100) * 32768 / 100;
    for (i = 0; i < c->n; i++) {
        uint32_t ti = XT(c, i), x = c->s->x + i, q = (ti >> sh) + 1u, a;
        int32_t am, e1, eL, eR, w;
        if (q != *st) {                                 /* (a step: its note, else the one before held) */
            int32_t nt = xa_note(c, (q - 1u) << sh, 0);
            *st = q;
            if (nt >= -64) {
                uint32_t f = xa_inc(c, XA_D3S, nt);
                *an = (uint32_t)(nt + 128); *on = (q - 1u) << sh;
                ai[0] = f; ai[1] = (uint32_t)(umul64(f, 65210u) >> 16); ai[2] = (uint32_t)(umul64(f, 65865u) >> 16);
            }
        }
        if (!*an || ti < *on) { c->o[i] = 0; continue; }
        a = ti - *on;
        am = a < 2048u ? 32768 - (int32_t)((uint32_t)(32768 - S) * a >> 11) : a >= L ? 0 : S * (int32_t)(umul64((L - a) << 14, inv) >> 32) >> 14;
        e1 = xa_saw(x * ai[0]); eL = xa_saw(x * ai[1]); eR = xa_saw(x * ai[2]);
        w = am * 21845 >> 15;
        c->o[i] = (((e1 + eL) * w >> 15) + ((e1 + eR) * w >> 15)) >> 1;
    }
}
static void xv_arp01(xa_vc_t *c)
{
    if (!c->r->p[0]) { xv_arp01r(c); return; }
    uint32_t i, k, *an = &c->w[0], *ai = &c->w[4], ne = xa.gov >= 2u ? 2u : 4u;   /* (v1.8.0: the governor's level 2: its
                                                         * echoes two, the cheaper path) */
    for (i = 0; i < c->n; i++) {
        uint32_t ti = XT(c, i), r = XR(c, i), rf = ti * 2u, x = c->s->x + i;
        int32_t L = 0, R = 0;
        for (k = 0; k < (uint32_t)c->r->p[0] && k < ne; k++) {
            uint32_t d = k * (uint32_t)c->r->p[1] * 8192u, rr = (r - d) & 0xFFFFFu, am, ntk;
            int32_t e1, eL, eR, w, nt;
            if (rf <= d) break;
            nt = xa_note(c, ((rr >> 1) & ~4095u) | 0u, 0);   /* (the note of the echo's place) */
            ntk = (uint32_t)(nt + 128);
            if (an[k] != ntk) {
                uint32_t f = xa_inc(c, XA_D3S, nt);
                an[k] = ntk; ai[k * 3u] = f;
                ai[k * 3u + 1u] = (uint32_t)(umul64(f, 65210u) >> 16);
                ai[k * 3u + 2u] = (uint32_t)(umul64(f, 65865u) >> 16);
            }
            if (nt < -64) continue;
            am = (rr & 16383u) << 1;
            am = 32768u - (rr >> 19 & 1u ? am : am * 3u >> 2);
            e1 = xa_saw(x * ai[k * 3u]); eL = xa_saw(x * ai[k * 3u + 1u]); eR = xa_saw(x * ai[k * 3u + 2u]);
            w = (int32_t)((am * 21845u >> 15) * XA_R1E[k] >> 7);
            L += (e1 + eL) * w >> 15; R += (e1 + eR) * w >> 15;
        }
        c->o[i] = (L + R) >> 1;
    }
}
static void xv_bass01(xa_vc_t *c)
{
    uint32_t i, *bn = &c->w[0], *bi = &c->w[1];
    for (i = 0; i < c->n; i++) {
        uint32_t r = XR(c, i), x = c->s->x + i, ntk;
        int32_t nt = xa_note(c, XT(c, i), 0), am, b8;
        ntk = (uint32_t)(nt + 128);
        if (*bn != ntk) {
            uint32_t f = xa_inc(c, XA_D3S, nt);
            *bn = ntk; bi[0] = f >> 3;
            bi[1] = (uint32_t)(umul64(f, 65864u) >> 18);
            bi[2] = (uint32_t)(umul64(f, 65208u) >> 18);
        }
        if (nt < -64) { c->o[i] = 0; continue; }
        am = (int32_t)((r & 32767u) * (32768u - ((r & 8191u) * 3355u >> 10)) >> 15);
        b8 = xa_saw(x * bi[0]);
        c->o[i] = -((((b8 + xa_saw(x * bi[1])) * am >> 14) + ((b8 + xa_saw(x * bi[2])) * am >> 14)) >> 1);
    }
}
static void xv_hat01(xa_vc_t *c)
{
    uint32_t i, *last = &c->w[0], *on = &c->w[1];
    XI(c, last);
    for (i = 0; i < c->n; i++) {
        uint32_t ti = XT(c, i), r = XR(c, i);
        int32_t e;
        if ((ti >> 12 >> c->r->rp) != *last) *on = xa_trig(c, ti, last) != 0u;
        e = (int32_t)(8192u - (r & 8191u)) << 2;
        e = e * e >> 15; e = e * e >> 15;
        c->o[i] = *on ? (((((int32_t)(xa_noise(c->s->x + i) >> 16) * 3 >> 3) - 1536 * 8) >> 3) * e >> 15) : 0;
    }
}
static void xv_kick01(xa_vc_t *c)
{
    uint32_t i, *last = &c->w[0], *on = &c->w[1], *A = &c->w[2];
    XI(c, last, A);
    for (i = 0; i < c->n; i++) {
        uint32_t ti = XT(c, i), r = XR(c, i), rq = ((r << 8) | (XF(c, i) >> 7 & 255u)) & 0x3FFFFFu, cb;
        if ((ti >> 12 >> c->r->rp) != *last) { uint32_t l = xa_trig(c, ti, last); *on = l != 0u; if (l) *A = 0; }
        xa_ka[c->c][i] = *A; *A = XS(*A + 1u);
        if (!*on) { c->o[i] = 0; continue; }
        if (rq < (64u << 8)) { uint32_t i2 = rq >> 8; cb = XA_CBRS[i2] + ((XA_CBRS[i2 + 1u] - XA_CBRS[i2]) * (rq & 255u) >> 8); }
        else { uint32_t i2 = rq >> 14; cb = XA_CBRT[i2] + ((XA_CBRT[i2 + 1u] - XA_CBRT[i2]) * (rq >> 6 & 255u) >> 8); }
        c->o[i] = (xa_sin(cb * 16020890u) * 6400 >> 15) * (int32_t)(16384u - (r & 16383u)) >> 14;
    }
}
static void xv_snare01(xa_vc_t *c)
{
    uint32_t i, *last = &c->w[0], *on = &c->w[1];
    XI(c, last);
    for (i = 0; i < c->n; i++) {
        uint32_t ti = XT(c, i), r = XR(c, i), x = c->s->x + i;
        int32_t p, e;
        if ((ti >> 12 >> c->r->rp) != *last) { *on = xa_trig(c, ti, last) != 0u; }
        if (!*on) { c->o[i] = 0; continue; }
        p = (int32_t)(mul64((int32_t)x, xa_sin((x >> 2) * 683565276u)) >> 15);
        e = (int32_t)(32768u - (r & 32767u)); e = e * e >> 15;
        c->o[i] = (((p & 32) - 16) * 64) * e >> 15;
    }
}
/* -- REF02's: the kick, tan(sin) (its two sides' mean, sin and cos), p0 e(K,60)^6 + p1 e(K,25)^2 + p2 Hz, 1.7 e(K,
 * p3 / 16)^2, a click of noise .15 e(K,6)^2 (p0 1000, p1 70, p2 50, p3 80); its age for the sidechain */
static inline __attribute__((always_inline)) int32_t xa_sdiv15(int32_t x)   /* (x / 15 as C rounds it) */
{
    int32_t q = (int32_t)(mul64(x, (int32_t)0x88888889) >> 32) + x;
    return (q >> 3) + (int32_t)((uint32_t)x >> 31);
}
static void xv_kick02(xa_vc_t *c)
{
    uint32_t *k = &c->w[0], *A = &c->w[1], *last = &c->w[2], i, e, j;
    const int16_t *p = c->r->p;
    XI(c, last, A);
    for (i = 0; i < c->n; i = e) {
        uint32_t ti = XT(c, i), a0, a1;
        int32_t x0, x1, y0, y1, kc0, kc1, ka, kn, k2;
        if (xa_trig(c, ti, last)) *A = 0;
        e = xa_seg(c, i); a0 = *A; a1 = *A + (e - i); k2 = (int32_t)(e - i);
        x0 = xa_ev(a0, 960u); x1 = xa_ev(a1, 960u); y0 = xa_ev(a0, 400u); y1 = xa_ev(a1, 400u);
        x0 = x0 * x0 >> 15; x0 = (x0 * x0 >> 15) * x0 >> 15; x1 = x1 * x1 >> 15; x1 = (x1 * x1 >> 15) * x1 >> 15;
        kc0 = (int32_t)xa_hz2inc(((uint32_t)(p[0] * x0 + p[1] * (y0 * y0 >> 15)) >> 7) + (uint32_t)p[2] * 256u, c->s->ratio);
        kc1 = (int32_t)xa_hz2inc(((uint32_t)(p[0] * x1 + p[1] * (y1 * y1 >> 15)) >> 7) + (uint32_t)p[2] * 256u, c->s->ratio);
        kc1 = (kc1 - kc0) / k2;
        x0 = xa_ev(a0, (uint32_t)p[3]); ka = (x0 * x0 >> 15) * 55706 >> 15;
        x0 = xa_ev(a0, 96u); kn = (x0 * x0 >> 15) * 4915 >> 15;
        for (j = i; j < e; j++, kc0 += kc1) {
            int32_t v = 0;
            if (a0 < FS && (ka | kn)) {   /* (silent past its lines: not computed, 0 as it was) */
                int32_t a = xa_sin(*k) >> 2, cc = xa_sin(*k + 0x40000000u) >> 2, a2 = a * a >> 13, c2 = cc * cc >> 13;
                a = a + (xa_sdiv3(a * a2) >> 13) + (xa_sdiv15((a * a2 >> 13) * a2 * 2) >> 13);   /* (tan: y + y^3 / 3 + 2 y^5 /
                                                         * 15; the constants' divisions as products, exact) */
                cc = cc + (xa_sdiv3(cc * c2) >> 13) + (xa_sdiv15((cc * c2 >> 13) * c2 * 2) >> 13);
                v = (((a + cc) >> 1) * ka >> 15) + (((int32_t)xa_noise(c->s->x + j) >> 19) * kn >> 15);
            }
            c->o[j] = v;
            *k += (uint32_t)kc0;
            xa_ka[c->c][j] = a0 + (j - i);
        }
        *A = XS(a1);
    }
}
/* -- REF02's: the snare, (s1 - s2 + (n - s2) .2) (e(S,30)^4 / 2 + e(S,3)^2.25 min(15 S, 1)^1.5) + its tone, sin and cos,
 * e(S,5)^2, x 2; the tone p0 e(S,50)^6 + 100 e(S,25)^2 + p1 Hz (p0 2500, p1 150) */
static void xv_snare02(xa_vc_t *c)
{
    uint32_t *sp = &c->w[0], *S = &c->w[1], *last = &c->w[4], i, e, j;
    int32_t *s1 = (int32_t *)&c->w[2], *s2 = (int32_t *)&c->w[3];
    const int16_t *p = c->r->p;
    XI(c, last, S);
    for (i = 0; i < c->n; i = e) {
        uint32_t ti = XT(c, i), a0, a1;
        int32_t x0, x1, y0, y1, sc0, sc1, sa, st, k2;
        if (xa_trig(c, ti, last)) *S = 0;
        e = xa_seg(c, i); a0 = *S; a1 = *S + (e - i); k2 = (int32_t)(e - i);
        x0 = xa_ev(a0, 800u); x1 = xa_ev(a1, 800u); y0 = xa_ev(a0, 400u); y1 = xa_ev(a1, 400u);
        x0 = x0 * x0 >> 15; x0 = (x0 * x0 >> 15) * x0 >> 15; x1 = x1 * x1 >> 15; x1 = (x1 * x1 >> 15) * x1 >> 15;
        sc0 = (int32_t)xa_hz2inc(((uint32_t)(p[0] * x0 + 100 * (y0 * y0 >> 15)) >> 7) + (uint32_t)p[1] * 256u, c->s->ratio);
        sc1 = (int32_t)xa_hz2inc(((uint32_t)(p[0] * x1 + 100 * (y1 * y1 >> 15)) >> 7) + (uint32_t)p[1] * 256u, c->s->ratio);
        sc1 = (sc1 - sc0) / k2;
        {
            int32_t e30 = xa_ev(a0, 480u), e3 = xa_ev(a0, 48u), m = a0 >= FS / 15u ? 32768 : (int32_t)(a0 * 15u * 32768u / FS);
            e30 = e30 * e30 >> 15; e30 = e30 * e30 >> 15;
            e3 = (e3 * e3 >> 15) * xa_sqrt15(xa_sqrt15(e3)) >> 15;
            m = m * xa_sqrt15(m) >> 15;
            sa = (e30 >> 1) + (e3 * m >> 15);
            x0 = xa_ev(a0, 80u); st = x0 * x0 >> 15;
        }
        for (j = i; j < e; j++, sc0 += sc1) {
            int32_t ns = (int32_t)xa_noise(c->s->x + j) >> 18, v = 0;
            *s1 += 892 * (ns - *s1 + (1867 * (*s1 - *s2) >> 12)) >> 12;   /* (f .2, q .2) */
            *s2 += 892 * (*s1 - *s2) >> 12;
            if (a0 < FS && (sa | st)) {   /* (the same) */
                v = (*s1 - *s2 + ((ns - *s2) * 6554 >> 15)) * (sa >> 2) >> 13;
                v += ((xa_sin(*sp) + xa_sin(*sp + 0x40000000u)) >> 3) * st >> 15;
                v *= 2;
            }
            c->o[j] = v;
            *sp += (uint32_t)sc0;
        }
        *S = XS(a1);
    }
}
/* -- REF02's: the melody, its crushed saw (bsaw(n, 16, 256): o(0)'s phase p0 x 1024) on each note sounding, the note's
 * amplitude its echoes (1 .6 .5 .4 at 0 1.5 3 6 8ths) and its two combs' taps (.75^(a + b), a 6528 + b 26112 samples,
 * a < 5, b < 4) sqrt(1 - T % 1) each, its resonant low pass (f .7), tanh, its EQ; out in Q13 of the formula's units x 64 */
static const uint32_t XA_MEQ[4] = {0, 98304, 196608, 393216};
static const uint16_t XA_MTW[80] = {39322, 12288, 9216, 6912, 12288, 9216, 6912, 5184, 9216, 6912, 5184, 3888, 6912, 5184, 3888, 2916, 5184, 3888, 2916, 2187, 23593, 7372, 5529, 4147, 7372, 5529, 4147, 3110, 5529, 4147, 3110, 2332, 4147, 3110, 2332, 1749, 3110, 2332, 1749, 1312, 19661, 6144, 4608, 3456, 6144, 4608, 3456, 2592, 4608, 3456, 2592, 1944, 3456, 2592, 1944, 1458, 2592, 1944, 1458, 1093, 15729, 4914, 3686, 2764, 4914, 3686, 2764, 2073, 3686, 2764, 2073, 1555, 2764, 2073, 1555, 1166, 2073, 1555, 1166, 874};   /* (each tap's weight: XA_MEW[k], x 5 / 12 .75^(a + b)
                                                         * past the dry) */
static const uint16_t XA_MEW[4] = {39322, 23593, 19661, 15729};
static void xv_mel02(xa_vc_t *c)
{
    int32_t *f = (int32_t *)&c->w[0];                   /* m1 m2 r0 r1; [4 .. 11] its notes decoded (32, a byte each, -128
                                                         * none), [12] for which key (+ 1) */
    uint32_t i, e, j, k;
    if (c->w[12] != (uint32_t)(uint8_t)c->s->tr + 1u) {   /* (the notes decoded, once a key: as written, each step's own;
                                                         * v1.9.0: the play's harmony and its slowing at the lookup below,
                                                         * as xa_note has them for the pad and the bass) */
        uint32_t vy = c->vy;
        c->w[12] = (uint32_t)(uint8_t)c->s->tr + 1u;
        c->vy = 0;
        for (k = 0; k < 32u; k++) {
            int32_t nt = k < c->r->ln ? xa_note(c, ((k << c->r->rn) << c->s->hr) << 12, 0) : -128;
            c->w[4 + k / 4u] = (c->w[4 + k / 4u] & ~(255u << (k % 4u * 8u))) | (uint32_t)(uint8_t)nt << (k % 4u * 8u);
        }
        c->vy = vy;
    }
    for (i = 0; i < c->n; i = e) {
        uint32_t ti = XT(c, i), Tq = ti << 3 | (XF(c, i) >> 13 & 7u), D1 = (uint32_t)(umul64(c->rt, 47984u) >> 16), D2 = (uint32_t)(umul64(c->rt, 191930u) >> 16), a, b, nn = 0;
        int32_t nv[8], na[8];
        uint32_t ni[8];
        e = xa_seg(c, i);
        for (k = 0; k < 4u; k++)
            for (a = 0; a < 5u; a++)
                for (b = 0; b < 4u; b++) {
                    uint32_t dq = XA_MEQ[k] + a * D1 + b * D2, Tp, sq, m;
                    int32_t w = XA_MTW[(k * 5u + a) * 4u + b], nt;
                    if (dq >= Tq) continue;
                    Tp = Tq - dq;
                    m = (((Tp >> 3) >> 12) >> c->s->hr) >> c->r->rn;   /* (v1.9.0: the step slowed as the chords are;
                                                         * was not: the hook over the wrong chord, G over G#) */
                    nt = (int32_t)(int8_t)(c->w[4 + ((m & (c->r->ln - 1u)) >> 2)] >> ((m & 3u) * 8u));
                    if (nt < -64) continue;
                    if (c->vy) nt += xa_vnote(c, Tp >> 3, 0);   /* (v1.9.0: the play's harmony, as the pad's and the bass's) */
                    sq = (65535u - (Tp & 0xFFFFu)) >> 10;
                    w = w * (int32_t)(XA_SQRT[sq] + ((XA_SQRT[sq + 1u < 65u ? sq + 1u : 64u] - XA_SQRT[sq]) * (int32_t)((65535u - (Tp & 0xFFFFu)) & 1023u) >> 10)) >> 15;
                    for (m = 0; m < nn && nv[m] != nt; m++) {}
                    if (m == nn) { if (nn == 8u) continue; nv[nn] = nt; na[nn] = 0; ni[nn++] = xa_inc(c, (uint32_t)c->r->p[0] << 10, nt); }
                    na[m] += w;
                }
        for (j = i; j < e; j++) {
            uint32_t x = c->s->x + j;
            int32_t me = 0, w;
            for (k = 0; k < nn; k++) {
                int32_t ph = (int32_t)(x * ni[k] - 0x80000000u), kk = (ph >> 16) * 8074 >> 10;
                kk = (kk + ((kk >> 31) & 65535)) >> 16;
                me += na[k] * (kk * 1088) >> 15;
            }
            f[0] += 2867 * (me - f[0] + (8466 * (f[0] - f[1]) >> 12)) >> 12;
            f[1] += 2867 * (f[0] - f[1]) >> 12;
            w = (f[1] * 201 >> 14) * 9 >> 4;
            w = xa_tanh(w * 3217 >> 10) >> 2;
            w = (w * 25736 >> 14) >> 2;
            f[2] += 444 * (w - f[2]) >> 12; f[3] += 2170 * (w - f[3]) >> 12;
            w = w + ((f[3] + w - f[2]) * 18725 >> 15);
            c->o[j] = clamp(w + (w >> 2), -127 * 64, 128 * 64) * 128;
        }
    }
}
/* -- REF02's: the chords, nine chords of three notes (the step's three: o, o / 2, o / 2.01's), two of sines (x 2) and
 * seven of saws, .025, each tone's gain through the part's combs, their resonant low pass (f .6), tanh, the EQ */
static void xa_chset(xa_vc_t *c, uint32_t *ci, int32_t *cw, const int32_t *nt)
{
    uint32_t k, b;
    for (k = 0; k < 9u; k++)
        for (b = 0; b < 3u; b++) {
            int32_t w = (b ? 4 : 3) * (k < 2u ? 2 : 1) * 819, n = nt[b];
            ci[k * 3u + b] = n < -64 ? 0u : xa_inc(c, XA_R2C[k][b], n);
            cw[k * 3u + b] = n < -64 ? 0 : w * (k < 2u ? XA_R2G[k * 3u + b][clamp(n, 0, 12)] : 11726) >> 12;
        }
}
static struct { uint32_t key, rt; uint32_t ci[27]; int32_t cw[27]; } xa_chc[2] __attribute__((section(".pool"), aligned(4)));
static void xv_chords02(xa_vc_t *c)
{
    int32_t *f = (int32_t *)&c->w[0], *cw;              /* c1 c2 r2 r3 (the tones' phases and weights: a set of xa_chc) */
    uint32_t *ci, i, e, j, k;
    for (i = 0; i < c->n; i = e) {
        uint32_t ti = XT(c, i), key, m;
        int32_t nt[3];
        for (k = 0; k < 3u; k++) nt[k] = xa_note(c, ti, k);
        key = (uint32_t)(nt[0] + 128) | (uint32_t)(nt[1] + 128) << 8 | (uint32_t)(nt[2] + 128) << 16 | 1u << 24;
        m = xa_chc[0].key == key && xa_chc[0].rt == (uint32_t)c->s->ratio ? 0u : xa_chc[1].key == key && xa_chc[1].rt == (uint32_t)c->s->ratio ? 1u : 2u;
        if (m == 2u) {                                  /* (a new set: in the radio's for the radio, else the other) */
            m = c->s != &xa_in[0];
            xa_chc[m].key = key; xa_chc[m].rt = (uint32_t)c->s->ratio;
            xa_chset(c, xa_chc[m].ci, xa_chc[m].cw, nt);
        }
        ci = xa_chc[m].ci; cw = xa_chc[m].cw;
        e = xa_seg(c, i);
        for (j = i; j < e; j++) {
            uint32_t x = c->s->x + j;
            int32_t ch = 0, w;
            for (k = 0; k < 27u; k++) {
                uint32_t ph = x * ci[k];
                ch += (k < 6u ? xa_sin(ph) >> 4 : ((int32_t)(ph - 0x80000000u) >> 19) * 8579 >> 13) * cw[k] >> 15;
            }
            f[0] += 2675 * (ch - f[0] + (6361 * (f[0] - f[1]) >> 12)) >> 12;
            f[1] += 2675 * (f[0] - f[1]) >> 12;
            w = f[1] * 201 >> 14;
            w = xa_tanh(w * 25736 >> 14) >> 2;
            w = (w * 25736 >> 14) >> 2;
            f[2] += 444 * (w - f[2]) >> 12; f[3] += 2170 * (w - f[3]) >> 12;
            w = w + f[3] - f[2];
            c->o[j] = clamp(w + (w >> 2), -127 * 64, 128 * 64) * 128;
        }
    }
}
/* -- REF02's: the bass, two saws (/ 2048, / 1023.4 of o: p0 x 1024 the first's phase) / 4, the harmonics' mean gain
 * through the combs, each fundamental its own, a low pass swept 256 times an 8th (((1 - T 256 % 1)^2) .2), tanh, its EQ */
#define XD13(x) (((x) + (((x) >> 31) & 8191)) >> 13)   /* (/ 8192 as C rounds it, towards zero) */
static void xv_bass02(xa_vc_t *c)
{
    int32_t *f = (int32_t *)&c->w[0], *bf = (int32_t *)&c->w[7];   /* b1 b2 r4 r5; key; bi[2] bf[2] */
    uint32_t *key = &c->w[4], *bi = &c->w[5], i, j;
    for (i = 0; i < c->n; i++) {
        uint32_t ti = XT(c, i), x = c->s->x + i, p0, p1;
        int32_t nt = xa_note(c, ti, 0), b, fq, z, w;
        if ((uint32_t)(nt + 129) != *key) {
            *key = (uint32_t)(nt + 129);
            bi[0] = nt < -64 ? 0u : xa_inc(c, (uint32_t)c->r->p[0] << 10, nt); bi[1] = (uint32_t)(umul64(bi[0], 131200u) >> 16);
            for (j = 0; j < 2u; j++) bf[j] = 2048 * (XA_R2GB[j][clamp(nt, 0, 14)] - 8954) >> 12;
        }
        p0 = x * bi[0]; p1 = x * bi[1];
        b = ((((int32_t)(p0 - 0x80000000u) >> 19) * 4477 >> 13) + (((int32_t)(p1 - 0x80000000u) >> 19) * 4477 >> 13)
             - XD13(((xa_sin(p0) >> 2) * 2608 >> 13) * bf[0]) - XD13(((xa_sin(p1) >> 2) * 2608 >> 13) * bf[1])) * 8579 >> 13;
        if (!bi[0]) b = 0;
        fq = (int32_t)((65535u - ((ti & 31u) << 11 | XF(c, i) >> 5)) >> 4);
        fq = (fq * fq >> 12) * 892 >> 12;
        z = 1638 + (2867 * (4096 + fq + (fq * fq >> 12) + ((fq * fq >> 12) * fq >> 12)) >> 12);
        f[0] += fq * (b - f[0] + (z * (f[0] - f[1]) >> 12)) >> 12;
        f[1] += fq * (f[0] - f[1]) >> 12;
        w = f[1] * 201 >> 14;
        w = xa_tanh(w * 25736 >> 14) >> 2;
        w = (w * 25736 >> 14) >> 1;
        f[2] += 444 * (w - f[2]) >> 12; f[3] += 2170 * (w - f[3]) >> 12;
        w = w + ((w + (f[3] * 901 >> 13) - f[2]) << 1);
        c->o[i] = clamp(w + (w >> 2), -127 * 64, 128 * 64) * 128;
    }
}
/* ---- new voices, in the references' manner (their filters, saturation, lines; band-limited saws: polyBLEP) */
static inline __attribute__((always_inline)) int32_t xa_sawb(uint32_t ph, uint32_t dt) { return ((int32_t)(ph >> 19) - 4096) * 2 - 2 * xa_pb(ph, dt); }   /* (a
                                                         * saw, +-1 Q13, its wrap band-limited) */
static inline __attribute__((always_inline)) void xa_lp2(int32_t *y, int32_t x, int32_t f, int32_t z)   /* the references' resonant low pass (f, its feedback z: Q12) */
{
    y[0] += f * (x - y[0] + (z * (y[0] - y[1]) >> 12)) >> 12;
    y[1] += f * (y[0] - y[1]) >> 12;
}
static int32_t xa_lpz(int32_t f, int32_t q) { return q + (int32_t)((uint32_t)q * 4096u / (uint32_t)(4096 - (f > 4000 ? 4000 : f))); }   /* (z = q + q / (1 - f)) */
/* -- the 808: a sine from p0 / 16 times its note down to it over p1 ms, its line e(A, p2 / 16)^2, tanh(p3 / 16 x) (a
 * note each trigger; note 0 C1: phase p.. 3110 x 1024) */
static void xv_808(xa_vc_t *c)
{
    uint32_t *ph = &c->w[0], *A = &c->w[1], *last = &c->w[2], *inc = &c->w[3], i, e, j;
    const int16_t *p = c->r->p;
    XI(c, last, A);
    for (i = 0; i < c->n; i = e) {
        uint32_t ti = XT(c, i), a1;
        int32_t a0, ae, sw0, sw1, k2;
        if (xa_trig(c, ti, last)) { int32_t nt = xa_note(c, ti, 0); *A = 0; *ph = 0x40000000u; *inc = nt < -64 ? 0u : xa_inc(c, 3110u << 10, nt); }
        e = xa_seg(c, i); a1 = *A + (e - i); k2 = (int32_t)(e - i);
        a0 = xa_ev(*A, (uint32_t)p[2]); ae = xa_ev(a1, (uint32_t)p[2]); a0 = a0 * a0 >> 15; ae = ae * ae >> 15;
        sw0 = xa_ev(*A, 16000u / (uint32_t)(p[1] ? p[1] : 1)); sw1 = xa_ev(a1, 16000u / (uint32_t)(p[1] ? p[1] : 1));   /* (its sweep's line) */
        sw0 = sw0 * sw0 >> 15; sw1 = sw1 * sw1 >> 15;
        ae = (ae - a0) / k2; sw1 = (sw1 - sw0) / k2;
        for (j = i; j < e; j++, a0 += ae, sw0 += sw1) {
            uint32_t f = *inc + (uint32_t)(mul64((int32_t)(*inc >> 4), (int32_t)(p[0] - 16) * sw0) >> 15);
            int32_t v = (xa_sin(*ph) >> 2) * a0 >> 15;
            c->o[j] = *inc ? xa_tanh(v * p[3] >> 4) : 0;
            *ph += f;
        }
        *A = XS(a1);
    }
}
/* -- the reese / wobble: three saws (+-p0 / 1000 detuned), their resonant low pass at p1 Hz x 16 (q p2 / 100), swept by a
 * sine every 2^p3 16ths when p3 > 0 (the wobble: half its cutoff to twice), held notes; note 0 C1 */
static void xv_reese(xa_vc_t *c)
{
    uint32_t *ph = &c->w[0], *inc = &c->w[3], *nst = &c->w[4], i, e, j, k;
    int32_t *y = (int32_t *)&c->w[5];
    const int16_t *p = c->r->p;
    for (i = 0; i < c->n; i = e) {
        uint32_t ti = XT(c, i), ns = (ti >> 12) >> c->r->rn, dt[3];
        int32_t f, z, fc = p[1] * 16;
        if (ns + 1u != *nst) { int32_t nt = xa_note(c, ti, 0); *nst = ns + 1u; *inc = nt < -64 ? 0u : xa_inc(c, 3110u << 10, nt); }
        e = xa_seg(c, i);
        if (p[3] > 0) {                                 /* (the wobble: x 2^(sin), its phase the song's place) */
            int32_t lf = xa_sin((ti << (20 - p[3])) - 0x40000000u);   /* (from its trough) */
            fc = (int32_t)(mul64(fc, 46341 + (lf * 23170 >> 15) * 1) >> 15);   /* (0.71 .. 2.1 x) */
        }
        f = (int32_t)((uint32_t)fc * 4096u / 7019u);    /* (f = 2 pi fc / FS, Q12) */
        f = f > 3900 ? 3900 : f;
        z = xa_lpz(f, p[2] * 4096 / 100);
        dt[0] = *inc; dt[1] = (uint32_t)(mul64((int32_t)(*inc >> 1), 32768 + p[0] * 33) >> 14); dt[2] = (uint32_t)(mul64((int32_t)(*inc >> 1), 32768 - p[0] * 33) >> 14);
        for (j = i; j < e; j++) {
            int32_t x = 0;
            for (k = 0; k < 3u; k++) { x += xa_sawb(ph[k], dt[k]); ph[k] += dt[k]; }
            xa_lp2(y, *inc ? x * 21845 >> 15 : 0, f, z);
            c->o[j] = xa_tanh(y[1]);
        }
    }
}
/* -- the electric piano: each of the step's three notes (a chord) FM, sin(p + I sin(p)) its index p0 / 16 falling with
 * its line, a tine at 14 x over 30 ms; its line e(A, p1 / 16)^2; triggered by the pattern; note 0 C3 */
static void xv_ep(xa_vc_t *c)
{
    uint32_t *ph = &c->w[0], *A = &c->w[3], *last = &c->w[4], *inc = &c->w[5], i, e, j, k;
    const int16_t *p = c->r->p;
    XI(c, last, A);
    for (i = 0; i < c->n; i = e) {
        uint32_t ti = XT(c, i), a1;
        int32_t a0, ae, t0, te, k2;
        if (xa_trig(c, ti, last)) { *A = 0; for (k = 0; k < 3u; k++) { int32_t nt = xa_note(c, ti, k); inc[k] = nt < -64 ? 0u : xa_inc(c, 12441u << 10, nt); ph[k] = 0; } }
        e = xa_seg(c, i); a1 = *A + (e - i); k2 = (int32_t)(e - i);
        a0 = xa_ev(*A, (uint32_t)p[1]); ae = xa_ev(a1, (uint32_t)p[1]); a0 = a0 * a0 >> 15; ae = (ae * ae >> 15);
        t0 = xa_ev(*A, 533u); te = xa_ev(a1, 533u); t0 = t0 * t0 >> 15; te = te * te >> 15;
        ae = (ae - a0) / k2; te = (te - t0) / k2;
        for (j = i; j < e; j++, a0 += ae, t0 += te) {
            int32_t v = 0, I = p[0] * a0 >> 11;         /* (the index p0 / 16 rad as it falls: Q4 of p0) */
            for (k = 0; k < 3u; k++) if (inc[k]) {
                int32_t m = xa_sin(ph[k]);
                v += (xa_sin(ph[k] + (uint32_t)(m * I * 81)) >> 2) + ((xa_sin(ph[k] * 14u) >> 4) * t0 >> 15);
                ph[k] += inc[k];
            }
            c->o[j] = (v * a0 >> 15) * 10923 >> 15;
        }
        *A = XS(a1);
    }
}
/* -- the pluck: a band-limited saw through the resonant low pass, its cutoff from p0 x 16 Hz falling to p1 x 16 over its
 * line e(A, p2 / 16)^2 (q p3 / 100), its amplitude the same line; a note each trigger; note 0 C3 */
static void xv_pluck(xa_vc_t *c)
{
    uint32_t *ph = &c->w[0], *A = &c->w[1], *last = &c->w[2], *inc = &c->w[3], i, e, j;
    int32_t *y = (int32_t *)&c->w[4];
    const int16_t *p = c->r->p;
    XI(c, last, A);
    for (i = 0; i < c->n; i = e) {
        uint32_t ti = XT(c, i), a1;
        int32_t a0, ae, f, z, k2;
        if (xa_trig(c, ti, last)) { int32_t nt = xa_note(c, ti, 0); *A = 0; *inc = nt < -64 ? 0u : xa_inc(c, 12441u << 10, nt); }
        e = xa_seg(c, i); a1 = *A + (e - i); k2 = (int32_t)(e - i);
        a0 = xa_ev(*A, (uint32_t)p[2]); ae = xa_ev(a1, (uint32_t)p[2]); a0 = a0 * a0 >> 15; ae = ae * ae >> 15;
        f = (int32_t)((uint32_t)(p[1] * 16 + ((p[0] - p[1]) * 16 * (a0 >> 3) >> 12)) * 4096u / 7019u);
        f = f > 3900 ? 3900 : f;
        z = xa_lpz(f, p[3] * 4096 / 100);
        ae = (ae - a0) / k2;
        for (j = i; j < e; j++, a0 += ae) {
            xa_lp2(y, *inc ? xa_sawb(*ph, *inc) : 0, f, z);
            *ph += *inc;
            c->o[j] = y[1] * a0 >> 15;
        }
        *A = XS(a1);
    }
}
/* -- the supersaw pad: the step's three notes, three band-limited saws each (+-p0 / 1000), their low pass at p1 x 16 Hz,
 * in over p2 ms (held while the step's notes hold) */
static void xv_super(xa_vc_t *c)
{
    uint32_t *ph = &c->w[0], *inc = &c->w[9], *key = &c->w[12], *A = &c->w[13], i, e, j, k;
    int32_t *y = (int32_t *)&c->w[14];
    const int16_t *p = c->r->p;
    for (i = 0; i < c->n; i = e) {
        uint32_t ti = XT(c, i), kk = 1u << 24;
        int32_t nt[3], f, at;
        for (k = 0; k < 3u; k++) { nt[k] = xa_note(c, ti, k); kk ^= (uint32_t)(nt[k] + 128) << (k * 8u); }
        if (kk != *key) { *key = kk; *A = 0; for (k = 0; k < 3u; k++) inc[k] = nt[k] < -64 ? 0u : xa_inc(c, 12441u << 10, nt[k]); }
        e = xa_seg(c, i);
        f = (int32_t)((uint32_t)(p[1] * 16) * 4096u / 7019u); f = f > 3900 ? 3900 : f;
        at = *A >= (uint32_t)p[2] * 44u ? 32767 : (int32_t)(*A * 32767u / ((uint32_t)p[2] * 44u + 1u));
        for (j = i; j < e; j++) {
            int32_t x = 0;
            for (k = 0; k < 9u; k++) {
                uint32_t kn = k >= 6u ? 2u : k >= 3u, km = k - kn * 3u, d = inc[kn], dk = km == 0u ? d : (uint32_t)(mul64((int32_t)(d >> 1), 32768 + (km == 1u ? p[0] : -p[0]) * 33) >> 14);
                if (!d) continue;
                x += xa_sawb(ph[k], dk); ph[k] += dk;
            }
            y[0] += f * ((x * 5461 >> 15) - y[0]) >> 12; y[1] += f * (y[0] - y[1]) >> 12;
            c->o[j] = y[1] * at >> 15;
        }
        *A = XS(*A + (e - i));
    }
}
/* -- the organ: the step's three notes, drawbars 1 2 3 (16' 8' 5 1/3': p0, p1, p2 x 1/16), a click, its stab's line
 * e(A, p3 / 16) (0: held); triggered by the pattern; note 0 C3 */
static void xv_organ(xa_vc_t *c)
{
    uint32_t *ph = &c->w[0], *A = &c->w[3], *last = &c->w[4], *inc = &c->w[5], i, e, j, k;
    const int16_t *p = c->r->p;
    XI(c, last, A);
    for (i = 0; i < c->n; i = e) {
        uint32_t ti = XT(c, i), a1;
        int32_t a0, ae, k2;
        if (xa_trig(c, ti, last)) { *A = 0; for (k = 0; k < 3u; k++) { int32_t nt = xa_note(c, ti, k); inc[k] = nt < -64 ? 0u : xa_inc(c, 12441u << 10, nt); } }
        e = xa_seg(c, i); a1 = *A + (e - i); k2 = (int32_t)(e - i);
        a0 = p[3] ? xa_ev(*A, (uint32_t)p[3]) : 32767; ae = p[3] ? xa_ev(a1, (uint32_t)p[3]) : 32767;
        ae = (ae - a0) / k2;
        for (j = i; j < e; j++, a0 += ae) {
            int32_t v = 0;
            for (k = 0; k < 3u; k++) if (inc[k]) {
                v += ((xa_sin(ph[k]) >> 2) * p[0] + (xa_sin(ph[k] * 2u) >> 2) * p[1] + (xa_sin(ph[k] * 3u) >> 2) * p[2]) >> 4;
                ph[k] += inc[k];
            }
            if (*A + (j - i) < 88u) v += ((int32_t)xa_noise(c->s->x + j) >> 20) * (int32_t)(88u - (*A + (j - i))) >> 6;   /* (the key's click, 2 ms) */
            c->o[j] = (v * 10923 >> 15) * a0 >> 15;
        }
        *A = XS(a1);
    }
}
/* -- the vinyl's crackle: sparse clicks (p0 a second), their size random, and a hiss (p1 / 64 of the clicks') band-passed */
static void xv_crackle(xa_vc_t *c)
{
    int32_t *y = (int32_t *)&c->w[0];
    uint32_t i;
    const int16_t *p = c->r->p;
    uint32_t th = (uint32_t)p[0] * 65536u / FS;
    for (i = 0; i < c->n; i++) {
        uint32_t h = xa_noise((c->s->x + i) * 7919u + 13u);
        int32_t v = (int32_t)xa_noise(c->s->x + i) >> 21, k = 0;
        if ((h & 0xFFFFu) < th) k = ((int32_t)(h >> 16) - 32768) >> 1;   /* (a click) */
        y[0] += 1200 * (v * p[1] / 64 + k - y[0]) >> 12;    /* (its band: ~2 kHz low pass) */
        y[1] += 300 * (y[0] - y[1]) >> 12;
        c->o[i] = (y[0] - y[1]) * 13 >> 5;              /* (v1.8.0, the owner: the crackle -8 dB, a flavour) */
    }
}
/* ---- the voices' table and the output stages */
typedef struct { void (*fn)(xa_vc_t *c); uint8_t sz; } xa_voice_t;   /* sz: its state's words */
/* -- (v1.8.0) SYN: a station's own synth in a role's place (xa_play: its timbre, xa_tv): the role's note (XV_SYN, 9 words)
 * or the step's three (XV_SYN3, 12), its wave band-limited (0 saw, 1 square, 2 PWM, 3 triangle, 4 FM 2-op, 5 hard sync
 * (one note), 6 7 a table), the references' resonant low pass at p0 x 16 Hz (q p1 / 100), brighter at the attack; its
 * line: in over p3 ms, e(A, p2 / 16) down to the role's sustain; triggered by the pattern, else held while the step's
 * notes hold; the last word its note 0's phase a sample (xa_play puts it: the role's voice's own) */
static const int16_t XA_WT[2][64] = {
    {0, 2987, 5447, 7017, 7600, 7372, 6685, 5932, 5397, 5189, 5235, 5367, 5420, 5319, 5104, 4893, 4806, 4893, 5104, 5319, 5420, 5367, 5235, 5189, 5397, 5932, 6685, 7372, 7600, 7017, 5447, 2987, 0, -2987, -5447, -7017, -7600, -7372, -6685, -5932, -5397, -5189, -5235, -5367, -5420, -5319, -5104, -4893, -4806, -4893, -5104, -5319, -5420, -5367, -5235, -5189, -5397, -5932, -6685, -7372, -7600, -7017, -5447, -2987},
    {5361, 6114, 6015, 5155, 3811, 2342, 1060, 148, -353, -490, -341, 25, 545, 1129, 1644, 1936, 1890, 1502, 907, 345, 59, 181, 662, 1291, 1791, 1952, 1733, 1274, 809, 542, 530, 652, 680, 398, -271, -1216, -2177, -2856, -3035, -2650, -1791, -645, 580, 1708, 2594, 3106, 3107, 2481, 1187, -672, -2832, -4916, -6543, -7455, -7600, -7122, -6268, -5259, -4189, -3007, -1596, 112, 2028, 3896},
};
static inline __attribute__((always_inline)) int32_t xa_wv(uint32_t kd, uint32_t ph, uint32_t dt, uint32_t pw)
{
    switch (kd) {
    case 0: return xa_sawb(ph, dt);
    case 1: return 2 * xa_sq(ph, dt) - XQ;
    case 2: return (xa_sawb(ph, dt) - xa_sawb(ph + pw, dt)) >> 1;
    case 3: { int32_t t = (int32_t)(ph >> 18); return (t < 8192 ? t : 16383 - t) * 2 - 8192; }
    case 4: return xa_sin(ph + (uint32_t)(xa_sin(ph) * 31291)) >> 2;   /* (index 1.5) */
    case 8: return xa_sin(ph + (uint32_t)(xa_sin(ph) * 16688)) >> 2;   /* (a chord's: index .8) */
    default: { const int16_t *T = XA_WT[kd & 1u]; uint32_t i = ph >> 26; return T[i] + ((T[(i + 1u) & 63u] - T[i]) * (int32_t)(ph >> 10 & 0xFFFFu) >> 16); }
    }
}
static const uint16_t XA_SSUS[7] = {0, 0, 0, 16384, 8192, 26000, 0};   /* (each role's sustain, Q15: bass lead pad) */
static void xv_syn(xa_vc_t *c)
{
    uint32_t nn = c->r->v == XV_SYN3 ? 3u : 1u, *ph = &c->w[0], *inc = &c->w[nn], *A = &c->w[2u * nn], *last = &c->w[2u * nn + 1u];
    uint32_t *g = &c->w[2u * nn + 4u], *sp = &c->w[2u * nn + 5u], base = c->w[nn == 3u ? 11u : 8u] & 0xFFFFFFu, kd = c->r->rsv & 15u, i, e, j, k;
    int32_t *y = (int32_t *)&c->w[2u * nn + 2u], sus = c->k == 5u && c->r->pat ? 3000 : XA_SSUS[c->k % 7u], lv = (int32_t)(c->w[nn == 3u ? 11u : 8u] >> 24) << 11;   /* (its level, x 1/16: the voice
                                                         * it replaces', xa_sub) */
    const int16_t *p = c->r->p;
    if (c->r->pat) XI(c, last, A);
    for (i = 0; i < c->n; i = e) {
        uint32_t ti = XT(c, i), on = 0, pw = 0x40000000u + (uint32_t)(xa_sin(ti << 5) * 24000);
        int32_t f, z, a0, a1, tg, k2, fb;
        if (c->r->pat) {                                 /* (struck by the pattern) */
            if (xa_trig(c, ti, last)) { *A = 0; for (k = 0; k < nn; k++) { int32_t nt = xa_note(c, ti, k); inc[k] = nt < -64 ? 0u : xa_inc(c, base, nt); } }
        } else {                                        /* (held: the step's notes) */
            uint32_t kk = 1u << 24;
            int32_t nt[3];
            for (k = 0; k < nn; k++) { nt[k] = xa_note(c, ti, k); kk ^= (uint32_t)(nt[k] + 128) << (k * 8u); }
            if (kk != *last) { *last = kk; *A = 0; for (k = 0; k < nn; k++) inc[k] = nt[k] < -64 ? 0u : xa_inc(c, base, nt[k]); }
        }
        for (k = 0; k < nn; k++) on |= inc[k] != 0u;
        e = xa_seg(c, i); k2 = (int32_t)(e - i);
        a0 = xa_ev(*A, (uint32_t)p[2]);                 /* (its line: up over p3 ms, down to the sustain) */
        tg = sus + ((32767 - sus) * a0 >> 15);
        if (*A < (uint32_t)p[3] * 44u) tg = (int32_t)(mul64(tg, (int32_t)(*A * 32767u / ((uint32_t)p[3] * 44u + 1u))) >> 15);
        if (!on) tg = 0;
        fb = p[0] * 16 + (nn == 3u && !c->r->pat ? 0 : p[0] * 16 * a0 >> 16);   /* (brighter at its attack: x 1.5; a pad dark, still) */
        f = (int32_t)((uint32_t)fb * 4096u / 7019u); f = f > 3900 ? 3900 : f;
        z = xa_lpz(f, (kd == 5u ? 15 : p[1] > 25 ? 25 : p[1]) * 4096 / 100); z = z > 3600 ? 3600 : z;   /* (its q kept stable) */
        a1 = (int32_t)*g; tg = (tg - a1) / k2;          /* (the gain a line to its target: no steps) */
        for (j = i; j < e; j++, a1 += tg) {
            int32_t x = 0;
            for (k = 0; k < nn; k++) if (inc[k]) {
                if (kd == 5u) {                          /* (hard sync: a saw at 1.5 .. 2.9 x reset at the note's wrap) */
                    uint32_t sdt = (uint32_t)(umul64(inc[k], 65536u + (uint32_t)p[1] * 1200u) >> 16), o = *sp;
                    int32_t v;
                    ph[k] += inc[k]; *sp += sdt;
                    if (ph[k] < inc[k]) { int32_t J = ((int32_t)(o >> 19) - 4096) * 2; *sp = (uint32_t)(umul64(ph[k], 65536u + (uint32_t)p[1] * 1200u) >> 16); v = xa_sawb(*sp, sdt) - (J * xa_pb(ph[k], inc[k]) >> 13); }
                    else v = xa_sawb(*sp, sdt);
                    x += v;
                } else { x += xa_wv(kd == 4u && nn == 3u ? 8u : kd, ph[k], inc[k], pw); ph[k] += inc[k]; }
            }
            if (nn == 3u) x = x * 10923 >> 15;
            xa_lp2(y, x, f, z);
            c->o[j] = (int32_t)(mul64(y[1], a1) >> 15) * lv >> 15;
        }
        *g = (uint32_t)a1; *A = XS(*A + (uint32_t)k2);
    }
}
static xa_in_t xa_gh __attribute__((section(".pool"), aligned(4)));   /* a chop cut by its own voice's next hit: its
                                                         * last 0.7 ms (the choke's fade) */
static const xa_voice_t XA_VOICES[XV_N] = {
    {0, 0}, {xv_kick06, 3}, {xv_snare06, 5}, {xv_hat, 12}, {xv_lead06, 6}, {xv_bass06, 10}, {xv_arp01, 16},
    {xv_bass01, 4}, {xv_hat01, 2}, {xv_kick01, 3}, {xv_snare01, 2}, {xv_kick02, 3}, {xv_snare02, 5}, {xv_mel02, 13},
    {xv_bass02, 11}, {xv_808, 4}, {xv_reese, 7}, {xv_pluck, 6}, {xv_crackle, 2}, {xv_chords02, 4}, {xv_ep, 8},
    {xv_super, 16}, {xv_organ, 8}, {xv_syn, 9}, {xv_syn, 12}};
static const int8_t XA_TRS[8] = {0, 2, -2, 3, -3, 5, -5, 1};
/* the songs: REF06, REF01, REF02 as tables of the library's voices */
#define XR_(v, rp, lp, pat, rn, ln, nts, nb, g, a, b, c2, d) {v, rp, rn, g, nb, lp, ln, 0, pat, nts, {a, b, c2, d}}
#define XR_NONE {0, 0, 0, 0, 0, 1, 1, 0, 0, 0, {0, 0, 0, 0}}
static const char XA_RS[348] BTAPP_RO = "REF06\0" "1000\0" "00001000\0" "0121\0" "aaaaaaaaaaaaaaa6666666666668888833333333555555556666666666688888\0" "0000110101010101000011010101011100001101010101010000110100000000\0" "aaaahaaff88dd6655555haaff88ddihaaaaahaaff88dd6655555h88aaaaaaaaa\0" "REF01\0" "10\0" "01\0" "1\0" "IILLBBEG\0" "6DIK6DIL6DIK4BGI29EG29EG29EG4BGI\0" "REF02\0" "0010\0" "c8\0" "7c7f7c7h7c7j7c7m8c8f8c8h8c8j8c8m\0" "703703705707803803805807\0";   /* (v1.9.9, the flash: the references' strings in the Bluetooth segment) */
static const xa_song_t XA_SONGS[] = {
    {XA_RS + 0, 87, 3, 0x1Fu, XO_06, 64, {0x95, 0x4A, 0}, {
        XR_(XV_KICK06, 0, 4, XA_RS + 6, 0, 1, 0, 0, 64, 3000, 12, 45, 112),
        XR_(XV_SNARE06, 0, 8, XA_RS + 11, 0, 1, 0, 0, 64, 2000, 100, 80, 160),
        XR_(XV_HAT, 0, 4, XA_RS + 20, 0, 1, 0, 0, 64, 882, 0, 8490, 6554),
        XR_(XV_BASS06, 0, 1, 0, 0, 64, XA_RS + 25, 0, 64, 2199, 153, 0, 0),
        XR_(XV_LEAD06, 1, 64, XA_RS + 90, 1, 64,
            XA_RS + 155, 0, 64, 17595, 0, 0, 0),
        XR_NONE, XR_NONE}},
    {XA_RS + 220, 127, 4, 0x07u, XO_01, 64, {0xB5, 0x9A, 0}, {
        XR_(XV_KICK01, 1, 2, XA_RS + 226, 0, 1, 0, 0, 64, 0, 0, 0, 0),
        XR_(XV_SNARE01, 2, 2, XA_RS + 229, 0, 1, 0, 0, 64, 0, 0, 0, 0),
        XR_(XV_HAT01, 0, 1, XA_RS + 232, 0, 1, 0, 0, 64, 0, 0, 0, 0),
        XR_(XV_BASS01, 0, 1, 0, 3, 8, XA_RS + 234, 0, 64, 0, 0, 0, 0),
        XR_(XV_ARP01, 0, 1, 0, 1, 32, XA_RS + 243, 0, 64, 4, 3, 0, 0),
        XR_NONE, XR_NONE}},
    {XA_RS + 276, 120, 4, 0x07u, XO_02, 64, {0xA9, 0x05, 0}, {
        XR_(XV_KICK02, 1, 2, XA_RS + 226, 0, 1, 0, 0, 64, 1000, 70, 50, 80),
        XR_(XV_SNARE02, 1, 4, XA_RS + 282, 0, 1, 0, 0, 64, 2500, 150, 0, 0),
        XR_(XV_HAT, 1, 1, XA_RS + 232, 0, 1, 0, 0, 90, 441, 1, 3623, 10923),
        XR_(XV_BASS02, 0, 1, 0, 5, 2, XA_RS + 287, 0, 64, 1559, 0, 0, 0),
        XR_(XV_MEL02, 0, 1, 0, 1, 32, XA_RS + 290, 0, 64, 12470, 0, 0, 0),
        XR_(XV_CH02, 0, 1, 0, 3, 8, XA_RS + 323, 0, 64, 0, 0, 0, 0),
        XR_NONE}},
#define XA_SONG_ROWS
#include "alien_songs.h"
};
#define XA_NS2 (sizeof XA_SONGS / sizeof XA_SONGS[0])
_Static_assert(XA_NS2 == XA_NS, "XA_NS: the songs' count");
/* ---- (v1.8.1) DRUM-W's REF KIT (drumx_voice.c dw_ref): a pad one of the radio's drum voices, as the radio plays it
 * alone (its song's role, as written: no play's variety, no station's timbre), struck at its pattern's step: the
 * voice, the role's gain as the song mixes it, the song's output stage, bit for bit (tests/refkit_test.c). Its clock
 * the radio's (the project's tempo, the song's nearest), its pattern one hit (REF06's, REF02's: a step of 64 16ths;
 * REF01's: its own, the next step silent). TUNE (t16: 1/16 semitones) the pitch (the hats: their metal; REF01's, made
 * of their time: the clock); DECAY (d: -64 .. 63) the envelopes' rates (the hats: their level k up; else shorter: a
 * gate out over its second half, 50 .. 770 ms); COLOR (cl) the sweep's depth (the hats: their noise; REF01's: a low
 * pass below 64). The state: w[0 .. 11] the voice's, w[12 .. 14] its place, its fraction, its samples; w[15] the low
 * pass's. 0 back: the hit done */
static const uint8_t XA_PAD[10] = {0x01, 0x11, 0x21, 0x22, 0x41, 0x51, 0x61, 0x81, 0x91, 0xA1};   /* (song << 6 | role
                                                         * << 4 | level: KICK06 SNR06 HATC06 HATO06 KICK01 SNR01 HAT01 KICK02
                                                         * SNR02 HAT02, drumx_voice.c N_DWREF) */
static const uint8_t XA_PADL[10] = {0, 0, 22, 55, 0, 0, 0, 0, 57, 22};   /* (a hit's length, 256 samples: DECAY's gate) */
_Static_assert(sizeof xa_rb[0] == sizeof xa_rb[0].b, "REF KIT: a pad's place in the radio's scratch");
static int32_t xa_psc(int32_t p, int32_t e) { return (int32_t)(umul64((uint32_t)p, dx_pow2((uint32_t)(16384 + e * 128))) >> 20); }   /* p 2^(e / 32) */
static int xa_pad(uint32_t id, uint32_t *w, int hit, int32_t t16, int32_t d, int32_t cl, uint32_t age, int32_t *y, uint32_t n)
{
    uint32_t pd = XA_PAD[id % 10u], k = pd >> 4 & 3u, lv = pd & 15u, c1 = MC_CPU() & 1u, i, tf;
    const xa_song_t *g = &XA_SONGS[pd >> 6];
    xa_in_t *s = &xa_rb[c1].ps;                         /* (the radio's scratch: its blocks are not now) */
    xa_role_t r = g->r[k];
    xa_vc_t c;
    int32_t G = 32767 * r.gain >> 6, gt = 0, ratio = (int32_t)(dx_pow2((uint32_t)clamp(16384 + t16 * 64 / 3, 4096, 28672)) >> 4);
    int r01 = g->out == XO_01, hat = r.v == XV_HAT;
    if (hat) {                                          /* the hats: TUNE their metal, COLOR their noise, DECAY their level */
        r.p[0] = (int16_t)clamp((int32_t)(((uint32_t)r.p[0] << 16) / (uint32_t)ratio), 40, 32767);
        r.p[3] = (int16_t)clamp(xa_psc(r.p[3], cl), 0, 32767);
        if (d > 0 && !r.p[1]) lv += (uint32_t)d >> 4;
    } else if (!r01) {                                  /* the kicks, the snares: their sweep, their decays */
        r.p[0] = (int16_t)clamp(xa_psc(r.p[0], cl), 1, 16000);
        if (r.v != XV_SNARE02) {
            r.p[3] = (int16_t)clamp(xa_psc(r.p[3], -d), 8, 4000);
            if (r.v == XV_SNARE06) r.p[2] = (int16_t)clamp(xa_psc(r.p[2], -d), 8, 4000);
        }
    }
    if (d < 0 && (r01 || hat || r.v == XV_SNARE02)) {   /* the gate: the hit's length (REF01's: its step) x 2^(d / 16) */
        uint32_t nl = r01 ? (4096u << (16u + r.rp)) / xa_rate(g->bpm, ratio) : (uint32_t)XA_PADL[id % 10u] << 8;
        gt = (int32_t)(umul64(nl, dx_pow2((uint32_t)(16384 + d * 256))) >> 20);
    }
    if (r01) { r.pat = "10"; r.lp = 2; } else { r.pat = "123456789" + lv - 1u; r.lp = 1; r.rp = 6; }
    if (hit) { w[12] = hat && g->out == XO_02 ? 8192u : 0u; w[13] = w[14] = 0; }   /* (REF02's hat: its 8th off the sidechain) */
    s->x = w[14]; s->ratio = r01 ? 65536 : ratio; s->hr = 0;
    memset(&c, 0, sizeof c);
    c.s = s; c.r = &r; c.w = w; c.o = y; c.n = n; c.t0 = w[12]; c.f0 = w[13]; c.c = c1; c.k = k;
    c.rt = xa_rate(g->bpm, r01 ? ratio : 65536);
    XA_VOICES[r.v].fn(&c);
    for (i = 0; i < n; i++) {                           /* the role's gain, the song's output stage (xa_play's) */
        int32_t b = (y[i] >> 15) * G + ((y[i] & 0x7FFF) * G >> 15), v;
        if (g->out == XO_06) { v = k < 2u ? xa_clp(b) : b; v = v + (v >> 1) + (v >> 4); }
        else if (r01) v = clamp(b * 18725 >> 15, -XQ, XQ) * 15 >> 2;
        else v = xa_atan(b) * 155 >> 6;
        y[i] = g->gain == 64 ? v : v * g->gain >> 6;
    }
    if (r01 && cl < 0) {                                /* REF01's COLOR: a low pass */
        int32_t a = (int32_t)(dx_pow2((uint32_t)(16384 + cl * 256)) >> 5), *lp = (int32_t *)&w[15];
        for (i = 0; i < n; i++) y[i] = *lp += (int32_t)(mul64(y[i] - *lp, a) >> 15);
    }
    if (gt) {                                           /* DECAY's gate: out over its second half */
        int32_t h = gt >> 1, iv = (1 << 30) / h;
        for (i = 0; i < n; i++) {
            int32_t a = (int32_t)(age + i) - h;
            if (a > 0) y[i] = a >= h ? 0 : (int32_t)(mul64(y[i], (h - a) * iv >> 15) >> 15);
        }
    }
    tf = w[13] + c.rt * n; w[12] += tf >> 16; w[13] = tf & 0xFFFFu; w[14] += n;
    return w[12] < (60u << 12) && (!gt || age + n < (uint32_t)gt);
}
/* ---- the GOVERNOR (the owner: "CPU must never glitch"): ALIEN's own load (its part's block, measured: fx.c mc_tk, in
 * TIMER4 ticks; the host has no clock: the voices' cost a block, XA_VCOST, stands in, and is the floor on the FM-1 too)
 * smoothed; above XG_UP of a block a level up (at most one each 16 blocks), below XG_DN for XG_HOLD blocks a level down.
 * Each level takes roles out, each one faded (the sections' 6 ms): 1 a chop's pad and texture, 2 a chop its drums and
 * bass alone, 3 the radio's texture too. Past XG_HARD a chop goes at once, its last
 * sample faded over the block, never the block's deadline missed */
#define XG_BLK (CTL * 24000000u / FS)                   /* (a block in TIMER4 ticks) */
#define XG_UP (XG_BLK * 45u / 100u)                    /* (v1.8.0: its parts of 8 / 16 bars whole, the barrier: 45 %, 30 %) */
#define XG_DN (XG_BLK * 30u / 100u)
#define XG_HARD (XG_BLK * 100u / 100u)
#define XG_HOLD 200u
static const uint8_t XA_GOVR[4] = {0x7F, 0x7F, 0x7F, 0x3F}, XA_GOVC[4] = {0x7F, 0x1F, 0x0B, 0x0B};   /* (the radio
                                                         * kept whole but for its texture at 3: the owner's sound) */
static const uint16_t XA_VCOST[XV_N] = {             /* (a voice's block, TIMER4 ticks: its host time scaled to the lines
                                                         * model's, scratchpad a7v2; the estimate's floor) */
    0, 1285, 769, 1674, 679, 2165, 1123, 218, 709, 346, 734, 1012, 2105, 2993, 2357, 1503, 470, 696, 329, 2788, 3501, 2003, 2686,
    2400, 3600};                                        /* (v1.8.0 SYN, SYN3: estimated, the model measures) */
#ifdef XA_DBG
static uint32_t xa_gtest;                               /* (tests: a load in ticks in place of the measured one) */
#endif
static uint32_t xa_cost(const xa_in_t *s)               /* the voices' cost of a song's render as its roles stand */
{
    const xa_song_t *g = &XA_SONGS[s->gen % XA_NS];
    uint32_t k, c = 0;
    for (k = 0; k < XA_NR; k++) if (g->r[k].v && !(s->skp >> k & 1u)) c += XA_VCOST[g->r[k].v];
    return c;
}
static void xa_govern(uint32_t tr)                      /* (each block of the ALIEN part, xa_block) */
{
    uint32_t k, ld = mc_tk[tr % NTRK], est = xa_in[0].on && xa_lis(tr) && !(xa.play && xa.rd >= 16u) ? xa_cost(&xa_in[0]) : 0u;   /* (v1.9.7: the radio's
                                                         * cost while it is heard) */
    for (k = 1; k <= XA_NV; k++) if (xa_in[k].on && xa_in[k].slot < 16u) est += xa_cost(&xa_in[k]);
    ld = ld > est ? ld : est;
#ifdef XA_DBG
    if (xa_gtest) ld = xa_gtest;
#endif
    xa.gld = ld;
    if (xa.gwait) xa.gwait--;
    if (ld > XG_UP && xa.gov < 3u && !xa.gwait) { xa.gov++; xa.gwait = 16; xa.ghold = 0; }
    else if (ld < XG_DN && xa.gov) { if (++xa.ghold >= XG_HOLD) { xa.gov--; xa.ghold = 0; xa.gwait = 16; } }
    else xa.ghold = 0;
}
/* the song's block: each role's voice, then its output stage (gains: the section's fade x the role's) */
/* (v1.8.0) a STATION's timbre (its seed: the same for its life, its chops'): 0 the songs as written (a quarter of the
 * stations; the tests); else the snare's and the hat's parameters moved within their safe ranges (tune, decays, the
 * metal's ratio, the band, the noise), and the bass, the lead and the pad each a SYN of a wave (or its own voice) */
static __attribute__((noinline)) uint32_t xa_tv(const xa_in_t *s)
{
    uint32_t h = xa_h(s->seed ^ 0x7E1B3Au ^ xa_h(s->sid + 0x3C6EF372u));   /* (v1.9.8, the owner: "the radio should
                                                         * never make the same song": each song its own timbres, every one) */
#ifdef XA_DBG
    if (xa_dbg & (128u | 256u | 1024u)) return 0;       /* (1024: no timbre) */
#endif
#ifdef XA_NOVAR
    return 0;
#endif
    return h | 1u;
}
static int32_t xa_scl(int32_t v, uint32_t h, int32_t lo, int32_t hi, int32_t mn, int32_t mx)   /* v x (lo .. hi) / 100, kept in mn .. mx */
{
    v = v * (lo + (int32_t)(h % (uint32_t)(hi - lo + 1))) / 100;
    return v < mn ? mn : v > mx ? mx : v;
}
#ifndef XA_SVG_CAL
static const uint8_t XA_SVG[XV_N] = {[XV_LEAD06] = 3, [XV_BASS06] = 18, [XV_BASS02] = 21, [XV_ARP01] = 6, [XV_BASS01] = 7,
                                     [XV_808] = 13, [XV_REESE] = 22, [XV_EP] = 9, [XV_PLUCK] = 16, [XV_SUPER] = 13, [XV_ORGAN] = 13};   /* (SYN's
                                                         * level x 1/16 in each voice's place: the solos' median, a7v2/r180 cal.py) */
#else
static const uint8_t XA_SVG[XV_N] = {[XV_LEAD06 ... XV_ORGAN] = 16};   /* (calibration: unity) */
#endif
static uint32_t xa_vbase(const xa_role_t *r)          /* a voice's note 0, its phase a sample (0: not SYN's to replace) */
{
    switch (r->v) {
    case XV_LEAD06: case XV_BASS06: case XV_BASS02: return (uint32_t)r->p[0] << 10;
    case XV_ARP01: case XV_BASS01: return XA_D3S;
    case XV_808: case XV_REESE: return 3110u << 10;
    case XV_EP: case XV_PLUCK: case XV_SUPER: case XV_ORGAN: return 12441u << 10;
    default: return 0;
    }
}
/* (v1.9.10) the drums' characters: each a voice's knobs, designed (the kick: its sweep's depth and speed, its end in Hz,
 * its decay's rate (16 / rate s); the snare: its tone's sweep, its tone in Hz, the noise's and the tone's decays; the
 * hat: its metal's period, closed 0 / open, its band's q, its noise) */
static const struct { uint8_t v; int16_t p[4]; } XA_DK[] = {
    {XV_KICK06, {1500, 6, 42, 18}},                     /* 808 BOOM: a long low tail */
    {XV_KICK06, {4000, 30, 55, 140}},                   /* PUNCH */
    {XV_KICK06, {6000, 60, 62, 260}},                   /* TIGHT: a click and gone */
    {XV_KICK06, {900, 4, 36, 28}},                      /* DEEP SUB */
    {XV_KICK06, {2600, 16, 48, 60}},                    /* ROUND: a house kick's */
    {XV_KICK02, {500, 40, 45, 40}},                     /* SOFT */
    {XV_KICK02, {1600, 120, 56, 120}},                  /* HARD */
    {XV_KICK02, {900, 70, 40, 24}},                     /* LONG */
    {XV_SNARE06, {1500, 120, 60, 90}},                  /* FAT */
    {XV_SNARE06, {3000, 330, 300, 400}},                /* RIM: short, ringing high */
    {XV_SNARE06, {800, 180, 50, 600}},                  /* CRACK: the noise alone */
    {XV_SNARE06, {600, 95, 160, 120}},                  /* LOFI THUD */
    {XV_SNARE06, {2500, 260, 120, 200}},                /* PICCOLO */
    {XV_SNARE06, {1200, 150, 40, 140}},                 /* BIG: the noise long */
    {XV_SNARE02, {2500, 150, 0, 0}},
    {XV_SNARE02, {1400, 230, 0, 0}},
    {XV_SNARE02, {3600, 105, 0, 0}},
    {XV_HAT, {882, 0, 8490, 6554}},                     /* 808 METAL */
    {XV_HAT, {1100, 0, 3000, 14000}},                   /* SHAKER: noise */
    {XV_HAT, {400, 0, 9500, 3000}},                     /* TICK: bright */
    {XV_HAT, {700, 0, 2500, 8000}},                     /* DARK */
    {XV_HAT, {441, 1, 3623, 10923}},                    /* OPEN */
    {XV_HAT, {600, 1, 6000, 5000}},                     /* OPEN, METAL */
};
#define XA_NDK (sizeof XA_DK / sizeof XA_DK[0])
/* (v1.9.10, the owner: "the references are great, the rest sound like worse versions of them; not varied in timbre")
 * a role's voice from the library's own: a voice's family (1 bass, 2 lead, 3 pad held; 7 bass, 8 lead struck, 9 the EP:
 * the same notes a step, the same envelope's kind; 4 kick, 5 snare, 6 hat), and a donor, another song's role of that family (a song of the same output stage: its voices made
 * for it) with its knobs as that song's sound has them, at this role's level (the references' and the curated songs' sounds, designed, not drawn at random) */
static uint32_t xa_fam(uint32_t v)
{
    switch (v) {
    case XV_BASS06: case XV_BASS02: case XV_REESE: return 1;   /* (held basses: a held one's place, its level alike) */
    case XV_808: case XV_BASS01: return 7;              /* (struck basses) */
    case XV_LEAD06: case XV_MEL02: return 2;            /* (held leads) */
    case XV_ARP01: case XV_PLUCK: return 8;             /* (plucked) */
    case XV_CH02: case XV_SUPER: case XV_ORGAN: return 3;   /* (held pads) */
    case XV_EP: return 9;
    case XV_KICK06: case XV_KICK01: case XV_KICK02: return 4;
    case XV_SNARE06: case XV_SNARE01: case XV_SNARE02: return 5;
    case XV_HAT: case XV_HAT01: return 6;
    default: return 0;
    }
}
static __attribute__((noinline)) uint32_t xa_vgain(uint32_t v)   /* a voice's mean gain in the songs (its loudness's
                                                         * inverse, as their mixes have it) */
{
    uint32_t i, k, s = 0, n = 0;
    for (i = 0; i < XA_NS2; i++)
        for (k = 0; k < XA_NR; k++) if (XA_SONGS[i].r[k].v == v) s += XA_SONGS[i].r[k].gain, n++;
    return n ? (s + n / 2u) / n : 64u;
}
static uint8_t xa_dgain(const xa_role_t *own, const xa_role_t *d)   /* the donor's voice at this song's level: the role's
                                                         * own gain x their loudnesses' ratio (XA_SVG, the solos measured;
                                                         * without it, the drums: the songs' mean gains') */
{
    uint32_t a = XA_SVG[own->v], b = XA_SVG[d->v];
    if (!a || !b) a = xa_vgain(d->v), b = xa_vgain(own->v);
    return (uint8_t)clamp((int32_t)(own->gain * a / b), 8, 160);
}
static struct { uint32_t key; uint16_t d; uint8_t g, rsv; } xa_dc[16] __attribute__((section(".eu_keep.xa")));   /* (the
                                                         * donors found, a song's role each: xa_sub runs each block) */
static __attribute__((noinline)) const xa_role_t *xa_donor(const xa_role_t *own, uint32_t out, uint32_t h, uint8_t *gn)
{
    uint32_t f = xa_fam(own->v), i, k, n = 0, pick, key = (h ^ (uint32_t)((const char *)own - (const char *)XA_SONGS) * 0x9E3779B1u) | 1u, c = key % 16u;
    const xa_role_t *d = 0;
    if (!f) return 0;
    if (xa_dc[c].key == key) { *gn = xa_dc[c].g; return xa_dc[c].d ? &XA_SONGS[(xa_dc[c].d - 1u) >> 3].r[(xa_dc[c].d - 1u) & 7u] : 0; }
    for (i = 0; i < XA_NS2; i++)                         /* (the donors: every song's roles of the family but this voice's
                                                         * own knobs) */
        for (k = 0; k < XA_NR; k++) n += XA_SONGS[i].out == out && xa_fam(XA_SONGS[i].r[k].v) == f && memcmp(XA_SONGS[i].r[k].p, own->p, sizeof own->p);
    if (!n) { xa_dc[c].key = key; xa_dc[c].d = 0; return 0; }
    pick = h % n;
    for (i = 0; i < XA_NS2 && !d; i++)
        for (k = 0; k < XA_NR && !d; k++)
            if (XA_SONGS[i].out == out && xa_fam(XA_SONGS[i].r[k].v) == f && memcmp(XA_SONGS[i].r[k].p, own->p, sizeof own->p) && !pick--) d = &XA_SONGS[i].r[k], pick = i << 3 | k;
    xa_dc[c].key = key; xa_dc[c].d = (uint16_t)(d ? pick + 1u : 0); xa_dc[c].g = *gn = d ? xa_dgain(own, d) : 0;
    return d;
}
static __attribute__((noinline)) int xa_sub(const xa_song_t *g, uint32_t k, uint32_t tv, xa_role_t *rr, uint32_t *tail, uint32_t **w, uint32_t *u)
{
    const xa_role_t *r = &g->r[k];
    uint32_t h = xa_h(tv + k * 0x9E3779B9u), kd, need, base;
    *rr = *r;
#ifdef XA_DBG
    if ((xa_dbg & 131072u) && k < 3u) return 0;        /* (131072: the drums as written) */
    if ((xa_dbg & 262144u) && k >= 3u) return 0;      /* (262144: the synths as written) */
#endif
    if (k < 3u) {                                       /* (v1.9.10, the owner: "the drums all alike; can it be done with
                                                         * what there is, by values?") each song's kick, snare, hat 4 in 5 a
                                                         * designed character of its voice (XA_DK: the voices' knobs far past
                                                         * the songs' own, which sat close together), 1 in 3 of those the
                                                         * other reference's voice of the role */
        static const uint8_t SW[XV_N] = {[XV_KICK06] = XV_KICK02, [XV_KICK02] = XV_KICK06, [XV_SNARE06] = XV_SNARE02, [XV_SNARE02] = XV_SNARE06,
                                         [XV_HAT01] = XV_HAT};   /* (REF01's hat has no knobs: the designed ones') */
        uint32_t v = r->v, n, b;
        if (!r->v || (h >> 28) % 5u == 4u) return 0;     /* (1 in 5 the song's own) */
        if (((h >> 24) % 3u == 0u || v == XV_HAT01) && SW[v] && XA_VOICES[SW[v]].sz <= XA_VOICES[r->v].sz + (XA_SW - *tail)) v = SW[v];
        for (b = 0; b < XA_NDK && XA_DK[b].v != v; b++) ;
        for (n = 0; b + n < XA_NDK && XA_DK[b + n].v == v; n++) ;
        if (!n) return 0;
        {   uint32_t q, i0 = (h >> 3) % n, b0 = b;      /* (a hat: one of its kind, closed 0 or open, as the song's) */
            int op = v == XV_HAT && r->v == XV_HAT ? r->p[1] != 0 : 0;
            for (q = 0; q < n; q++) {
                b = b0 + (i0 + q) % n;
                if (v != XV_HAT || (XA_DK[b].p[1] != 0) == op) break;
            }
        }
        need = XA_VOICES[v].sz;
        if (need > XA_VOICES[r->v].sz) {                /* (more words than its own: past the song's) */
            if (*tail + need > XA_SW) return 0;
            *w = u + *tail; *tail += need;
        }
        rr->v = (uint8_t)v;
        memcpy(rr->p, XA_DK[b].p, sizeof rr->p);
        return 1;
    }
    if (k < 3u || k > 5u || (h & 7u) < 2u || !(base = xa_vbase(r))) {   /* (2 in 8: its own voice; v1.9.8: its knobs moved,
                                                         * each song its own) */
        uint32_t q, any = 0;
        if (r->v == XV_808) {                           /* the 808: its drop, its sweep, its decay, its drive (to the extreme) */
            rr->p[0] = (int16_t)(16 + (h >> 4) % 70u); rr->p[1] = (int16_t)xa_scl(r->p[1] ? r->p[1] : 20, h >> 11, 50, 200, 6, 60);
            rr->p[2] = (int16_t)xa_scl(r->p[2] ? r->p[2] : 4, h >> 17, 40, 180, 1, 30); rr->p[3] = (int16_t)xa_scl(r->p[3] ? r->p[3] : 16, h >> 23, 70, 400, 8, 120);
            return 1;
        }
        if (r->v == XV_REESE) {                         /* the reese: its detune, its cutoff, its q, its wobble's rate */
            rr->p[0] = (int16_t)xa_scl(r->p[0] ? r->p[0] : 6, h >> 4, 50, 300, 2, 60); rr->p[1] = (int16_t)xa_scl(r->p[1], h >> 11, 55, 190, 12, 220);
            rr->p[2] = (int16_t)xa_scl(r->p[2] ? r->p[2] : 20, h >> 17, 60, 160, 10, 92); rr->p[3] = (int16_t)((h >> 24) % 5u == 4u ? 0 : (h >> 24) % 4u);
            return 1;
        }
        for (q = 0; q < 4u; q++) if (r->p[q]) { rr->p[q] = (int16_t)xa_scl(r->p[q], h >> (5u + q * 6u), 80, 125, r->p[q] > 0 ? 1 : -32768, 32767); any = 1; }
        return (int)any;                                /* (the kick, the others: each knob 80 .. 125 %) */
    }
    if ((h & 7u) < 6u) {                                /* (v1.9.10) 4 in 8: another song's voice of the family, as designed
                                                         * there (its knobs, its gain); 2 in 8 a SYN (was 6) */
        uint8_t dg = 64;
        const xa_role_t *d = xa_donor(r, g->out, h >> 9, &dg);
        if (d) {
            need = XA_VOICES[d->v].sz;
            if (need > XA_VOICES[r->v].sz) {
                if (*tail + need > XA_SW) return 0;
                *w = u + *tail; *tail += need;
            }
            rr->v = d->v; memcpy(rr->p, d->p, sizeof rr->p); rr->gain = dg;
            return 1;
        }
    }
    kd = (h >> 3) % 7u;                                 /* (saw square PWM tri FM sync table) */
    if (kd == 6u) kd += (h >> 6) & 1u;
    rr->v = r->v >= XV_CH ? XV_SYN3 : XV_SYN;
    if (rr->v == XV_SYN3 && kd == 5u) kd = 0u;          /* (no sync on a chord) */
    if (k == 5u && kd == 4u) kd = 6u;                   /* (no FM on a pad: its held partials tonal; a table) */
    if (rr->v == XV_SYN3 && kd == 2u) kd = 0u;          /* (no PWM on a chord: its two saws a note, the CPU) */
    if (k == 5u && r->pat && kd >= 6u) kd = 0u;         /* (a stab of a table too pure, tonal: a saw's, the classic) */
    need = XA_VOICES[rr->v].sz;
    if (need > XA_VOICES[r->v].sz) {                    /* (more words than its own: past the song's, if there are) */
        if (*tail + need > XA_SW) return 0;
        *w = u + *tail;
        *tail += need;
    }
    rr->rsv = (uint8_t)(kd | (g->out == XO_02 ? 16u : 0u));
    if (k == 3u) { rr->p[0] = (int16_t)(25 + (h >> 8) % 46u); rr->p[1] = (int16_t)(10 + (h >> 14) % 36u); rr->p[2] = (int16_t)(6 + (h >> 20) % 19u); rr->p[3] = 2; }
    else if (k == 4u) { rr->p[0] = (int16_t)(90 + (h >> 8) % 131u); rr->p[1] = (int16_t)(10 + (h >> 14) % 31u); rr->p[2] = (int16_t)(8 + (h >> 20) % 33u); rr->p[3] = (int16_t)(2 + (h >> 26) % 7u); }
    else if (r->pat) { rr->p[0] = (int16_t)(55 + (h >> 8) % 26u); rr->p[1] = (int16_t)(6 + (h >> 14) % 7u); rr->p[2] = (int16_t)(24 + (h >> 20) % 17u); rr->p[3] = 2; }   /* (a pad
                                                         * struck by its pattern: stabs, short and bright) */
    else { rr->p[0] = (int16_t)(50 + (h >> 8) % 61u); rr->p[1] = (int16_t)(4 + (h >> 14) % 9u); rr->p[2] = (int16_t)(2 + (h >> 20) % 5u); rr->p[3] = (int16_t)(40 + (h >> 23) % 211u); }
    if (kd == 5u) rr->p[1] = (int16_t)(40 + (h >> 14) % 60u);   /* (sync: its ratio 1.7 .. 2.9, its q kept low) */
    (*w)[rr->v == XV_SYN3 ? 11u : 8u] = base | (uint32_t)XA_SVG[r->v] << 24;   /* (its note 0 and its level: the voice it
                                                         * replaces') */
    return 1;
}
static __attribute__((noinline)) void xa_play(xa_in_t *s, int32_t *o, uint32_t n, uint32_t rt)
{
    const xa_song_t *g = &XA_SONGS[s->gen % XA_NS];
    uint32_t k, i, off = 0, c = MC_CPU() & 1u;
    int32_t (*b)[CTL] = xa_rb[c].b;
    xa_vc_t vc;
    static const uint8_t GR[XA_NR] = {1, 1, 2, 3, 3, 3, 2};   /* (each role's group) */
    uint32_t tv = xa_tv(s), tail = 0, dr = (xa_vy(s) >> 16 & 3u) ? 64u + 8u * (xa_vy(s) >> 16 & 3u) : 0u;
    xa_role_t rr;
    vc.s = s; vc.n = n; vc.rt = rt; vc.t0 = s->t; vc.f0 = s->tf; vc.c = c;
    xa_vset(&vc);
    for (i = 0; i < n; i++) { xa_ka[c][i] = 1u << 24; b[1][i] = b[2][i] = b[3][i] = 0; }
    for (k = 0; k < XA_NR; k++) tail += XA_VOICES[g->r[k].v].sz;   /* (SYN's words past the song's own: xa_sub) */
    for (k = 0; k < XA_NR; k++) {
        const xa_role_t *r = &g->r[k];
        int32_t G;
        uint32_t sz;
        if (!r->v) continue;
        sz = XA_VOICES[r->v].sz;
        vc.k = k; vc.r = r; vc.w = s->u.w + off; vc.o = b[0];
        if (vc.vy) xa_vrole(&vc); else vc.inv = 0, vc.mo = 0;
        if (tv && xa_sub(g, k, tv, &rr, &tail, &vc.w, s->u.w)) vc.r = &rr;   /* (v1.8.0) the station's timbre */
        off += sz;
        if (!s->vg[k] && !(s->vt >> k & 1u)) { s->skp |= (uint8_t)(1u << k); continue; }   /* (silent and staying so: not
                                                         * rendered) */
        vc.fresh = s->skp >> k & 1u; s->skp &= (uint8_t)~(1u << k);
        XA_VOICES[vc.r->v].fn(&vc);                     /* (v1.8.0: the SYN in its place, if the station has one) */
        G = s->vg[k] * vc.r->gain >> 6;                 /* (v1.9.10: the voice's in its place: a donor's at its level) */
        if (G) for (i = 0; i < n; i++) b[GR[k]][i] += (b[0][i] >> 15) * G + ((b[0][i] & 0x7FFF) * G >> 15);   /* (x G, Q15:
                                                         * two 32-bit products) */
    }
    for (i = 0; i < n; i++) {
        int32_t v, d = 0;
#define XB(k) (b[k][i])
        switch (g->out) {
        case XO_06:                                     /* clp(snare + kick) + hat + (lead + bass) min(A^3 64, 1) */
        {
            uint32_t A = xa_ka[c][i];
            int32_t du = A >= FS / 4u ? XQ : (int32_t)(A * 4u * XQ / FS);
            du = (du * du >> 13) * du >> 13;
#ifdef XA_DBG
            if (xa_dbg & 512u) du = XQ;
#endif
            v = xa_clp(XB(1)) + XB(2) + (XB(3) * du >> 13);
            v = v + (v >> 1) + (v >> 4);                /* (Q13 to Q15 x .39: the reference at its peak 3.6, + 3 dB) */
            break;
        }
        case XO_01:                                     /* their sum / 1.75, clamped at the formula's +-128 */
            v = clamp((XB(1) + XB(2) + XB(3)) * 18725 >> 15, -XQ, XQ) * 15 >> 2;
            break;
        default:                                        /* atan((music) sch + drums) */
        {
            int32_t sch = xa_sch2(XT(&vc, i), XF(&vc, i)), m = XB(3) >> 7;
#ifdef XA_DBG
            if (xa_dbg & 512u) sch = 32768;
#endif
            d = XB(1) + XB(2);
            v = xa_atan((m * (sch >> 3) >> 12) * 128 + d) * 155 >> 6;
            break;
        }
        }
#ifdef XA_DBG
        if (xa_dbg & 65536u) dr = 0;
#endif
        if (dr) v = (xa_tanh(((v >> 2) * (int32_t)dr) >> 6) << 2) * 72 / (int32_t)dr;   /* (v1.8.0) the play's drive: 1.1 .. 1.4 x into a
                                                         * tanh, the small signal's level kept */
        o[i] = g->gain == 64 ? v : v * g->gain >> 6;
#undef XB
    }
}
/* a play's safe variation (its sid): its key, its tempo, its pattern of the song's family */
/* (v1.8.0, the owner: "never a chord change every beat") a song's chords (its pad, else its bass) changing in under two
 * bars: its pitched roles' bars each played twice (xa_note), its bass and lead at 8ths (xa_trig) */
static uint32_t xa_hr(const xa_song_t *g)
{
    const xa_role_t *r = g->r[5].v && g->r[5].nts ? &g->r[5] : &g->r[3];
    uint32_t i, w = r->v >= XV_CH ? 3u : 1u, run = 0, mn = 1u << 20, st = 1u << r->rn;
    if (!r->v || !r->nts || r->ln < 2u) return 0;
    for (i = 0; i < r->ln; i++) {                       /* (the loop's runs of one chord, in 16ths; '.' holds) */
        uint32_t j = (i + 1u) % r->ln, ch = r->nts[j * w] != '.' && memcmp(&r->nts[i * w], &r->nts[j * w], w);
        run += st;
        if (ch) { if (run < mn) mn = run; run = 0; }
    }
#ifdef XA_DBG
    if (xa_dbg & (128u | 256u | 4096u)) return 0;       /* (4096: the harmony as written) */
#endif
    for (i = 0; i < 3u && (mn << i) < 32u; i++) {}
    return i;                                           /* (the slowing: 2^i) */
}
/* (v1.9.0) a play's key (s->tr). HARM FREE (xa.key 0): one of its song's keys (XA_TRS, its mask), as each play had
 * it. FOLLOW: the shift that keeps the most of its pitch classes in the project's scale, then the one that puts its
 * tonic on the ROOT, then the smallest; the play's harmony and motif moves only where they leave the scale no less in
 * (s->hok). Again when the key changes (xa_run) */
static uint32_t xa_out(uint32_t m, uint32_t u, uint32_t sc)   /* m's pitch classes up u (0 .. 11) outside sc */
{
    uint32_t n = 0;
    m = ((m << u) | (m >> (12u - u))) & ~sc & 0xFFFu;
    for (; m; m &= m - 1u) n++;
    return n;
}
static __attribute__((noinline)) void xa_key(xa_in_t *s)
{
    static const int8_t MV[5] = {5, -2, -4, -1, 2};      /* (XA_VPROG's iv bVII bVI; the motif's step) */
    const xa_song_t *g = &XA_SONGS[s->gen % XA_NS];
    uint32_t key = xa.key, sc = key & 0xFFFu, root = key >> 12, m = g->rsv[0] | (g->rsv[1] & 15u) << 8, k, u, bu = 0, bs = 0, b0;
    s->kseen = (uint16_t)key;
    s->hok = 0x1Fu;
    if (!sc || !m) {                                    /* FREE */
        uint32_t h = xa_h(s->sid ^ 0x51ED27u), c = 0;
        for (k = 0; k < 8u; k++) c += g->trs >> k & 1u; /* (its keys, each as likely) */
        for (k = 0, c = h % (c ? c : 1u) + 1u; k < 8u && c; k++) c -= g->trs >> k & 1u;
        s->tr = XA_TRS[k ? k - 1u : 0u];
    } else {
        uint32_t ch = s->rsv4 & 0x80u;
        for (u = 0; u < 12u; u++) {
            uint32_t sh = u <= 5u ? u : 12u - u, sco = (12u - xa_out(m, u, sc)) << 5 | (((g->rsv[1] >> 4) + u) % 12u == root) << 4 | (15u - sh);
            if (sco > bs) { bs = sco; bu = u; }
        }
        b0 = xa_out(m, bu, sc);
        for (k = 0; k < 5u; k++)
            if (xa_out(m, (bu + 12u + (uint32_t)(int32_t)MV[k]) % 12u, sc) > b0) s->hok &= (uint8_t)~(1u << k);
        if (ch) {                                       /* (v1.9.9, the owner: "the chops should follow the global chords")
                                                         * SCL > HARMONY's chord: the key's fit moved by its root's interval, as a
                                                         * sampler's pad follows a progression; its own harmony's moves out */
            bu = (bu + (s->rsv4 & 15u)) % 12u;
            s->hok &= (uint8_t)~7u;
        }
        s->tr = (int8_t)(bu <= 5u ? (int32_t)bu : (int32_t)bu - 12);
    }
#ifdef XA_DBG
    if (xa_dbg & 256u) s->tr = 0;
#endif
}
static void xa_mut(xa_in_t *s)
{
    const xa_song_t *g = &XA_SONGS[s->gen % XA_NS];
    uint32_t h = xa_h(s->sid ^ 0x51ED27u);
    xa_key(s);
    s->bpm = (uint8_t)((int32_t)g->bpm + (int32_t)((h >> 8) % (2u * g->bspan + 1u)) - (int32_t)g->bspan);
    s->var = (uint8_t)(h >> 16);
    s->hr = (uint8_t)xa_hr(g);
#ifdef XA_DBG
    if (xa_dbg & 256u) { s->tr = 0; s->bpm = g->bpm; s->var = 0; }
#endif
}
/* the radio's or a chop's song moved on: a new play past the last bar */
static __attribute__((noinline)) void xa_song(xa_in_t *s)
{
    if (s->kseen != xa.key) xa_key(s);                  /* (v1.9.0) the project's key changed, or HARM (each block: here,
                                                         * out of xa_run's RAM code) */
    while (s->t >> 16 >= s->f.bars && s->f.bars) {
        memset(s->u.w, 0, sizeof s->u.w);              /* (v1.9.9: each song its own voices, from silence) */
        s->t -= (uint32_t)s->f.bars << 16;
        s->song = (uint16_t)(s->song + 1u);
        s->sid = xa_next(s->sid);
        xa_mut(s);
        xa_form(&s->f, s->seed, s->sid, s->bpm);
    }
}
/* a voice set at a station's song, bar and step */
static void xa_at(xa_in_t *s, uint32_t band, uint32_t dial, uint32_t sid, uint32_t t, int32_t ratio)
{
    memset(s, 0, sizeof *s);
    s->band = (uint8_t)band; s->dial = (uint8_t)dial;
    s->gen = (uint8_t)xa_genre(band, dial); s->seed = xa_seed(band, dial);
    s->sid = sid; s->t = t; s->ratio = ratio; s->on = 1;
    xa_mut(s);
    xa_form(&s->f, s->seed, sid, s->bpm);
    xa_song(s);
}

/* ---- the render: n (<= CTL) samples of voice s into o (Q15): its section's voices, its song's render, its clock */
static const uint8_t XA_SMASK[10] = {0x74, 0x6F, 0x7F, 0x78, 0x76, 0x7F, 0x7C, 0x74, 0x00, 0x70};   /* (the roles a
                                                         * section plays: 0 kick 1 snare 2 hat 3 bass 4 lead 5 pad 6 texture) */

static void xa_run(xa_in_t *s, int32_t *o, uint32_t n)
{
    uint32_t rt = xa_rate(s->bpm, s->ratio), sb, ty, m, k, i;
    xa_song(s);
    ty = s->f.ty[xa_sec_at(&s->f, s->t >> 16, &sb)];
#ifdef XA_DBG
    if (xa_dbg & 128u) { ty = XS_HOOK; s->f.fx = 0; }   /* (the song as written: no form, no transition) */
#endif
    if (o && (ty == XS_STATIC || !xa.ready)) {          /* (between songs: the dial's static) */
        for (i = 0; i < n; i++) {
            xa.nz = xa.nz * 1664525 + 1013904223;
            xa.nlp += ((xa.nz >> 17) - xa.nlp) >> 2;
            o[i] = xa.ready ? xa.nlp * 11 >> 6 : 0;   /* (v1.8.0, the owner: the static -9 dB) */
        }
    } else if (o) {
        int32_t lv = (s->f.fx == 1u || s->f.fx == 2u) && (s->t >> 16) < 2u ? (int32_t)((s->t >> 1) & 0xFFFFu) + ((s->t >> 16) ? 32768 : 0) : 65536;
        m = XA_SMASK[ty % 10u];
        {   uint32_t vy = xa_vy(s), sk = xa_sec_at(&s->f, s->t >> 16, &sb), hq = xa_h(vy + sk * 0x51u);
            static const uint8_t DROP[4] = {2u, 5u, 6u, 4u};   /* (v1.8.0) the play's parts: one role out now and then (the
                                                         * lead never in a hook or a drop), a build without its kick and
                                                         * its bass in its last bar */
            if (vy && hq % 3u == 0u && !(DROP[hq >> 4 & 3u] == 4u && (ty == XS_HOOK || ty == XS_DROP))) m &= ~(1u << DROP[hq >> 4 & 3u]);
            if (vy && ty == XS_BUILD && (vy >> 15 & 1u) && (s->t >> 16) + 1u == sb + s->f.len[sk]) m &= ~0x09u;
        }
#ifdef XA_DBG
        if (xa_dbg & 128u) m = 0x7Fu;
        m &= ~xa_dbg;
#endif
        if (s == &xa_in[0]) m &= XA_GOVR[xa.gov & 3u];  /* (the governor's: the radio's, a chop's) */
        else if ((s > &xa_in[0] && s <= &xa_in[XA_NV]) || s == &xa_gh) {
            m &= XA_GOVC[xa.gov & 3u];
            if (s->x < 2u * CTL) m &= 0x0Fu;            /* (v1.8.0) a chop's first two blocks: its drums and bass, the rest
                                                         * faded in after (its start's work spread: the CPU's peak) */
        }
        s->vt = (uint8_t)m;
        for (k = 0; k < XA_NR; k++) {                   /* (each role to its section's: 6 ms) */
            int32_t d = ((m >> k & 1u) ? 32767 : 0) - s->vg[k];
            s->vg[k] = (int16_t)(s->vg[k] + (d > 4096 ? 4096 : d < -4096 ? -4096 : d));
        }
        xa_play(s, o, n, rt);
        if (lv != 65536) for (i = 0; i < n; i++) o[i] = (int32_t)(mul64(o[i], lv) >> 16);
    }
    s->tf += rt * n; s->t += s->tf >> 16; s->tf &= 0xFFFFu;
    s->x += n;
}

/* ---- the engine: the radio (any voice of the part renders it once a block; a keeper voice holds it while no chop
 * sounds) and the chops */
static int xa_live(const track_t *t) { return (uint32_t)(t - trk) % NTRK == xa.tr; }
static void xa_block(track_t *t)
{
    uint32_t k, any = 0, tr = (uint32_t)(t - trk) % NTRK;
    if (tr != xa.tr) return;
    if (xa_flt) xa_flt--;
#ifndef XA_NOGOV
    xa_govern(tr);
#endif
    if (xa.rdue && xa.band)                             /* (no voice rendered it last block: its clock on) */
        xa_run(&xa_in[0], 0, CTL);
    xa.rdue = (uint8_t)(xa.band && xa_in[0].on && !t->p[P_MUTE] && xa_lis(tr) && !(xa.play && xa.rd >= 16u));   /* (v1.9.7:
                                                         * a chop heard alone on SAMPLE: the radio, out under it, not rendered,
                                                         * the chop its CPU whole) */
    if (!xa.rdue && xa.band && xa_in[0].on) xa_run(&xa_in[0], 0, CTL);   /* (v1.9.7) not heard: its clock alone */
    for (k = 0; k < NVOICE; k++) any |= t->v[k].active;
    if (xa.rdue && !any && t->eng_req == t->engine && !t->xf_on) { xa.rkey = 1; trk_note_on(t, XA_KNOTE, 100); xa.rkey = 0; }   /* (v1.8.0:
                                                         * never during an engine's switch: its pending notes the next engine's) */
}
static uint32_t xa_vi(const track_t *t, const voice_t *v) { return 1u + (uint32_t)(v - t->v) % XA_NV; }
/* a note: which slot, which slice, how many semitones (0xFF: none) */
static uint32_t xa_map(const track_t *t, uint32_t note, uint32_t *slice, uint32_t *nsl, int32_t *semi)
{
    static const int8_t WH[12] = {0, -1, 1, -1, 2, 3, -1, 4, -1, 5, -1, 6};   /* (C's) */
    uint32_t sel = (uint32_t)clamp(t->p[P_E4] - 1, 0, 15), mode = 0u, w;   /* (v1.9.9: SLICES gone, P_E5 the pad's FILTER) */
    int32_t d;
    *slice = 0; *nsl = 1; *semi = 0;
    if (mode == 3u) {                                   /* PITCH: C3 the capture as it was; (v1.9.0) HARM FOLLOW: the ROOT's,
                                                         * the nearest to C */
        int32_t r = xa.hfree ? 0 : clamp(t->p[P_ROOT], 0, 11);
        *semi = (int32_t)note - 48 - (r > 6 ? r - 12 : r);
        return sel;
    }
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
static void xa_thput(uint32_t slot, const xa_cap_t *c, uint32_t from_strip);
/* a capture's length (t: a 16th 4096): rsv 16 .. 255 (v1.9.8, held on SAMPLE) its 16ths + 15, 1 .. 8 (v1.9.0) 1/16 << (rsv
 * - 1), 0 LEN's */
static uint32_t xa_clen(const xa_cap_t *c)
{
    return c->rsv >= 16u ? (uint32_t)(c->rsv - 15u) << 12 : c->rsv ? 4096u << ((c->rsv - 1u) & 7u) : XA_LENT[(c->bl >> 3) & 3u];
}
static void xa_note_on(track_t *t, voice_t *v)
{
    static const uint16_t SR[12] = {0, 3896, 8026, 12400, 17034, 21944, 27146, 32657, 38496, 44682, 51236, 58179};
    uint32_t tr = (uint32_t)(t - trk) % NTRK, sl, nsl, k, slot, len, vi = xa_vi(t, v), wait = xa_in[vi].on && xa_in[vi].slot < 16u;
    int32_t semi, r;
    xa_in_t *s = &xa_in[vi];
    const xa_cap_t *c;
    v->ph[0] = v->ph[1] = 0;
    if (s->on && s->slot < 16u) { xa_gh = *s; xa_gh.fade = 1; xa.ghv = (uint8_t)vi; }   /* (retriggered: the one before
                                                         * fades out beside the new one) */
    memset(s, 0, sizeof *s);
    if (xa.rkey == 1u && v->note == XA_KNOTE) { s->slot = 0xFEu; return; }   /* (the keeper: the radio's) */
    s->slot = 0xFFu;
    if (xa.rkey == 3u && v->note == XA_ANOTE) {        /* (v1.9.8) SAMPLE's black: the pad last recorded, whole */
        slot = xa_rec.pad % XA_NCAP; sl = 0; nsl = 1; semi = 0;
        if (!xa_valid(c = xa_cap(tr, slot))) return;
    } else {
        slot = xa_map(t, v->note, &sl, &nsl, &semi);
        if (slot > 15u || !xa_valid(c = xa_cap(tr, slot))) return;
    }
    for (k = 0; k < NVOICE; k++) {                      /* (choke: a chop renders its song whole, so one at a time, a
                                                         * mono sampler's: the one before out in ~1 ms) */
        xa_in_t *o = &xa_in[xa_vi(t, &t->v[k])];
        if (&t->v[k] != v && t->v[k].active && o->on && o->slot < 16u && !o->fade) { o->fade = 1; wait = 1; }
    }
    semi = clamp(semi + c->pitch, -36, 36);
    for (r = 65536; semi >= 12; semi -= 12) r *= 2;
    for (; semi < 0; semi += 12) r /= 2;
    r += (int32_t)(umul64((uint32_t)r, SR[semi]) >> 16);
    len = xa_clen(c);                                   /* (v1.9.0: the CAPTURE page's own; v1.9.8: held) */
    {   int32_t t0 = (int32_t)((uint32_t)c->bar << 16 | (uint32_t)(c->sv & 15u) << 12) + (int32_t)(len / nsl * sl) + xa_pm[slot].st * 4096;
        if (t0 < 0) t0 = 0;                             /* (v1.9.9) its START: slid along its song, its length kept (past the
                                                         * song's end: into the next, as the radio would) */
        xa_at(s, XA_CBAND(c), c->dial, c->sid, (uint32_t)t0, r);
        s->t0 = s->t;                                   /* (xa_at: the song moved on past its end) */
        s->rsv2[0] = (uint8_t)(nsl == 1u && len >> 12 <= 255u ? len >> 12 : 0u);   /* (v1.9.7: whole, its picture drawn as it plays) */
    }
    s->rem = len / nsl;
    s->slot = (uint8_t)slot;
    if (s->rsv2[0]) xa_thput(slot, c, 0);
    s->wait = (uint8_t)wait;                            /* (a block late: the one before out first, never two songs
                                                         * rendered for chops in one block) */
    s->lvl = (uint16_t)((c->level & 127u) * 258u * v->vel / 127u);
}
/* (v1.9.7) the strip: the radio's peak in its beat (a new song, the strip new) */
static __attribute__((noinline)) void xa_hput(const xa_in_t *r, int32_t pk)
{
    uint32_t b = r->t >> 14, v = (uint32_t)(pk >> 7 > 255 ? 255 : pk >> 7);
    if (xa_hsid != r->sid) { xa_hsid = r->sid; memset(xa_hist, 0, sizeof xa_hist); }
    if (b < XA_HB) xa_hist[b] = (uint8_t)(xa_hist[b] ? (xa_hist[b] * 7u + v + 4u) >> 3 : v ? v : 1u);   /* (its level: the blocks'
                                                         * peaks smoothed) */
}
/* .. a pad's picture: its 12 peaks, from the strip (stored from the SAMPLE page), then its own as it plays */
static void xa_thput(uint32_t slot, const xa_cap_t *c, uint32_t from_strip)
{
    uint32_t k, key, b0 = (uint32_t)c->bar * 4u + (c->sv & 15u) / 4u, nb, l16;
    if (slot >= XA_NCAP) return;
    key = XA_PKEY(slot, c);
    if (from_strip || xa_thk[slot] != key) {           /* (the strip's, or its own sound's anew) */
        xa_thk[slot] = from_strip ? key & ~1u : key; memset(xa_th[slot], 0, XA_TB);
    }
    if (!from_strip || c->sid != xa_hsid) return;
    l16 = xa_clen(c) >> 12;
    nb = l16 / 4u ? l16 / 4u : 1u;
    for (k = 0; k < XA_TB; k++) { uint32_t b = b0 + k * nb / XA_TB; xa_th[slot][k] = b < XA_HB ? xa_hist[b] : 0u; }
}
/* (v1.9.9) a pad's FILTER (two one-poles: below 0 their low pass, above their high pass, 2^(-a / 8) of the rate's
 * from 16 kHz down to ~30 Hz) and DRIVE (x 1 .. 17 into tanh, 3/4 back) on its chop's block (Q15) */
static const uint16_t XA_FR8[8] = {32767, 30048, 27554, 25268, 23170, 21247, 19484, 17867};
static __attribute__((noinline)) void xa_pott(xa_in_t *s, int32_t *b, uint32_t n, int32_t o)   /* (v1.9.9) OTT: two bands
                                                         * (under ~200 Hz, over), each up toward -3 dBFS, the highs -4 (to x 16), and down past
                                                         * it (to / 4), by its envelope (the blocks' peaks, the last block's);
                                                         * o (0 .. 127) how far; the gains ramped over the block */
{
    int32_t pl = 0, ph = 0, gl, gh, dl, dh, lo, hi, y;
    uint32_t i;
    if (!s->ogl) s->ogl = s->ogh = 4096;
    gl = s->oel > 250 ? 24000 * 4096 / s->oel : 65536; gh = s->oeh > 250 ? 22000 * 4096 / s->oeh : 65536;
    gl = gl > 65536 ? 65536 : gl < 1024 ? 1024 : gl; gh = gh > 65536 ? 65536 : gh < 1024 ? 1024 : gh;
    gl = 4096 + (gl - 4096) * o / 127; gh = 4096 + (gh - 4096) * o / 127;
    dl = (gl - s->ogl) / (int32_t)n; dh = (gh - s->ogh) / (int32_t)n;
    for (i = 0; i < n; i++) {
        s->olo += ((b[i] - s->olo) >> 1) * 934 >> 14;   /* (one pole, ~200 Hz) */
        lo = s->olo; hi = b[i] - lo;
        pl = lo > pl ? lo : -lo > pl ? -lo : pl; ph = hi > ph ? hi : -hi > ph ? -hi : ph;
        s->ogl += dl; s->ogh += dh;
        y = (lo >> 2) * (s->ogl >> 2) >> 8;            /* (x gain, Q12: in 32 bits) */
        y += (hi >> 2) * (s->ogh >> 2) >> 8;
        b[i] = y > 98304 ? 98304 : y < -98304 ? -98304 : y;
    }
    s->ogl = gl; s->ogh = gh;
    s->oel = pl > s->oel ? pl : s->oel - (s->oel >> 3); s->oeh = ph > s->oeh ? ph : s->oeh - (s->oeh >> 3);
}
static __attribute__((noinline)) void xa_pmod(xa_in_t *s, int32_t *b, uint32_t n)   /* FILTER, OTT, SAT in turn */
{
    const xa_pm_t *pm = &xa_pm[s->slot];
    int32_t a = pm->flt < 0 ? -pm->flt : pm->flt, k = (int32_t)(XA_FR8[a & 7] >> (a >> 3)), d = pm->drv, x;
    uint32_t i;
    for (i = 0; i < n; i++) {
        x = b[i] > 32767 ? 32767 : b[i] < -32767 ? -32767 : b[i];
        if (a) {
            s->f1 += ((x - s->f1) >> 1) * k >> 14;
            s->f2 += ((s->f1 - s->f2) >> 1) * k >> 14;
            x = pm->flt < 0 ? s->f2 : x - s->f2;
        }
        b[i] = x;
    }
    if (pm->ott) xa_pott(s, b, n, pm->ott);
    if (pm->ott || d)                                   /* SAT (and OTT's overs): x 1 .. 17 into tanh */
        for (i = 0; i < n; i++) {
            x = b[i] * (8 + d) >> 3; x = x > 98304 ? 98304 : x < -98304 ? -98304 : x;
            b[i] = xa_tanh(x >> 2) * (d ? 3 : 4);
        }
}
/* a chop's n samples into out: in over its first 3 ms, out over 0.7 ms when it goes (GATE let go, its end, a choke) */
static void xa_chop(xa_in_t *s, int gate, int32_t *out, uint32_t n, const vmod_t *m)
{
    int32_t b[CTL];
    uint32_t i, tn = (uint32_t)(umul64(xa_rate(s->bpm, s->ratio), n) >> 16), x0 = s->x;
    if (!s->on || n > CTL) return;
    if (s->wait) { s->wait = 0; return; }
    if (xa.gld > XG_HARD && s != &xa_gh) {              /* (overload: the chop out now, its last sample faded, nothing
                                                         * rendered) */
        for (i = 0; i < n; i++) out[i] += voice_amp(s->last * (int32_t)(n - i) / (int32_t)n, m, i);
        s->on = 0;
        return;
    }
    if ((!gate || s->rem <= tn) && !s->fade) s->fade = 1;
    xa_run(s, b, n);
    if (s->rsv2[0] && s->slot < XA_NCAP && s != &xa_gh) {   /* (v1.9.7) its pad's picture: the block's peak at its place */
        uint32_t tot = (uint32_t)s->rsv2[0] << 12, j = tot > s->rem ? (uint32_t)(umul64(tot - s->rem, XA_TB) / tot) : 0u;
        int32_t pk = 0;
        uint8_t *q = &xa_th[s->slot][j < XA_TB ? j : XA_TB - 1u];
        for (i = 0; i < n; i += 4u) pk = b[i] > pk ? b[i] : -b[i] > pk ? -b[i] : pk;
        pk = pk >> 7 > 255 ? 255 : pk >> 7;
        *q = (uint8_t)(*q ? (*q * 3 + pk + 2) >> 2 : pk ? pk : 1);   /* (its level there: the blocks' peaks smoothed) */
    }
    s->rem = s->rem > tn ? s->rem - tn : 0u;
    if (s->slot < XA_NCAP && (xa_pm[s->slot].flt || xa_pm[s->slot].drv || xa_pm[s->slot].ott)) xa_pmod(s, b, n);   /* (v1.9.9) its
                                                         * pad's FILTER, OTT, SAT */
    for (i = 0; i < n; i++) {
        int32_t g = s->fade ? 32767 * (int32_t)(n - i) / (int32_t)n : x0 + i < 128u ? (int32_t)(x0 + i) << 8 : 32767;   /* (in over
                                                         * 3 ms: a song's DC, its bass's, no click) */
        out[i] += voice_amp(s->last = (int16_t)clamp(mulq15(mulq15(b[i], (int32_t)s->lvl), g), -32768, 32767), m, i);
    }
    if (s->fade && !--s->fade) s->on = 0;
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
        xa.rd = (uint8_t)(xa.capg && xa.capg < 3u && xa.play ? (xa.rd < 16u ? xa.rd + 1u : 16u) : (xa.rd ? xa.rd - 1u : 0u));   /* (v1.9.0) the
                                                         * CAPTURE page: a chop heard alone, the radio out over 46 ms */
        for (i = 0; i < n; i++) { out[i] += ((b[i] * (VOICE_FS >> 6)) >> 9) * (16 - (int32_t)xa.rd) >> 4; pk = b[i] > pk ? b[i] : -b[i] > pk ? -b[i] : pk; }
        if (!(xa_in[0].x & 1023u)) xa.wi++;            /* (the screen: the peak of each 23 ms) */
        if (pk >> 8 > xa.wav[xa.wi & 31u] || !(xa_in[0].x & 1023u)) xa.wav[xa.wi & 31u] = (int8_t)(pk >> 8 > 127 ? 127 : pk >> 8);
        xa_hput(&xa_in[0], pk);
        if (xa.tune) {                                  /* (tuning: the static over it) */
            xa.tune--;
            for (i = 0; i < n; i++) {
                xa.nz = xa.nz * 1664525 + 1013904223;
                out[i] += (xa.nz >> 19) * (int32_t)xa.tune * 11 / 512;   /* (v1.8.0: -9 dB) */
            }
        }
    }
    if (xa.ghv == vi) { xa_chop(&xa_gh, 0, out, n, m); if (!xa_gh.on) xa.ghv = 0; }
    if (s->slot > 15u || !s->on) return;
    {   uint32_t hc = hm_on(t) && !xa.hfree ? 0x80u | (uint32_t)(((hm_semi(t) % 12) + 12) % 12) : 0u;   /* (v1.9.9) SCL > HARMONY's
                                                         * chord now: the chop's key on it, again when it moves */
        if (hc != s->rsv4) { s->rsv4 = (uint8_t)hc; xa_key(s); }
    }
    if (xa_pm[s->slot].rep && !s->fade && !s->wait && s->t - s->t0 >= 32768u >> xa_pm[s->slot].rep && !xa.ghv) {
        uint32_t t0 = s->t0, rm = s->rem, sid = s->sid;   /* (v1.9.9) REPEAT: back to its start each 1/4 .. 1/32, the one
                                                         * before faded out beside it (xa_gh) */
        uint8_t bd = s->band, dl = s->dial, sl = s->slot;
        uint16_t lv = s->lvl;
        int32_t ra = s->ratio;
        xa_gh = *s; xa_gh.fade = 1; xa.ghv = (uint8_t)vi;
        xa_at(s, bd, dl, sid, t0, ra);
        s->t0 = t0; s->rem = rm; s->slot = sl; s->lvl = lv;
    }
    if (s->fade) { xa_chop(s, 0, out, n, m); return; }
    xa_chop(s, v->gate || t->p[P_E3], out, n, m);       /* (GATE: let go, out; ONE-SHOT: to its end) */
}
static int xa_done(track_t *t, voice_t *v)
{
    const xa_in_t *s = &xa_in[xa_vi(t, v)];
    if (s->slot == 0xFEu) return !xa_live(t) || !xa.band || !xa_in[0].on || !xa_lis((uint32_t)(t - trk) % NTRK);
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

    c->bl = (uint8_t)(0x80u | XA_BL(s->band) | 1u << 3);   /* (v1.9.9: a bar, P_E2 P_E5 the pad's START FILTER) */
    c->sv &= 0u;                                        /* (a bar's from its downbeat) */
    c->pitch = 0; c->level = (uint8_t)(110u | XA_LH(s->band)); c->rsv = 0;   /* (rsv: LEN's length) */
    xa_cap_seal(c);
}
/* (v1.8.0: was eng_alien.c's, the old composer's gone) OCT- (1) / OCT+ (2) held on a RADIO part; a white taken under it;
 * OCT- OCT+'s matrix bits (ui_input.c puts them: panel.btn) */
static volatile uint8_t al_octh, al_octu;
static uint8_t al_ob[2] = {31u, 31u};
static int al_oct(uint32_t up, int no)                  /* (ui_input.c) OCT pressed: 1 a RADIO part's (held) */
{
    uint8_t h = (uint8_t)(!no && trk[song.sel % NTRK].eng_req == ENGI_RADIO && !song.grid ? 2u - !up : 0u);
    if (h != al_octh) al_octu = 0;
    al_octh = h;
    return al_octh != 0;
}
/* (v1.9.8) SAMPLE's white let go: the radio's piece from its press to now, START and END on SNAP's grid (the nearest;
 * a grid at least), its pad filled: the song's place, the 16ths' length (at most 15 bars; past the song's end, to it) */
static const uint8_t XA_SNAPG[4] = {1u, 2u, 4u, 16u};  /* (SNAP: 1/16 1/8 BEAT BAR, in 16ths) */
static void xa_rec_end(uint32_t tr)
{
    const xa_in_t *r = &xa_in[0];
    xa_cap_t c;
    uint32_t g = XA_SNAPG[clamp(xc_v[2], 0, 3)], bars = r->f.bars ? r->f.bars : 1u, s16, e16, t1;
    if (!xa_rec.on) return;
    xa_rec.on = 0;
    t1 = r->sid == xa_rec.sid ? r->t : bars << 16;      /* (the song over meanwhile: to its end) */
    s16 = ((xa_rec.t0 >> 12) + g / 2u) / g * g;
    e16 = ((t1 >> 12) + g / 2u) / g * g;
    if (s16 >= bars * 16u) s16 = bars * 16u - g;
    if (e16 < s16 + g) e16 = s16 + g;
    if (e16 - s16 > 240u) e16 = s16 + 240u;
    memset(&c, 0, sizeof c);
    c.sid = xa_rec.sid; c.dial = r->dial;
    c.bar = (uint8_t)(s16 / 16u); c.sv = (uint8_t)(s16 % 16u);
    c.bl = (uint8_t)(0x80u | XA_BL(xa.band) | (e16 - s16 >= 64u ? 3u : e16 - s16 >= 32u ? 2u : e16 - s16 >= 16u ? 1u : 0u) << 3);
    c.rsv = (uint8_t)(15u + e16 - s16); c.level = (uint8_t)(110u | XA_LH(xa.band));
    xa_cap_seal(&c);
    *xa_cap(tr, xa_rec.pad) = c; xa.psl = 0;
    xa_pm[xa_rec.pad].st = 0;                           /* (v1.9.9) its START from the top again (its other MODS kept) */
    xa_thput(xa_rec.pad, &c, 1);
    xa_rec.len = (uint16_t)(e16 - s16); xa_rec.s16 = (uint16_t)s16;
    xa_fl = (uint8_t)(xa_rec.pad + 1u); xa_flt = 2000;
    trk[tr].p[P_E4] = (int16_t)(xa_rec.pad + 1u);       /* (PADS: the pad just filled selected) */
}
static int xa_kb(uint32_t k, track_t *t, int op)
{
    uint32_t tr = song.sel % NTRK;
    if (t != &trk[tr] || t->eng_req != ENGI_RADIO || song.grid || k >= 27u) return 0;
    if (!op) {
        if (!xa.took[k]) return 0;
        if (xa.took[k] == 3u) xa_rec_end(tr);           /* (v1.9.8) the white let go: the piece stored */
        else if (xa.took[k] > 1u) trk_note_off(t, XA_ANOTE);
        xa.took[k] = 0; kb_on[k] = 0; return 1;
    }
    if (!al_octh) {
        uint32_t o = (fm1_in.buttons >> al_ob[0] & 1u) | (fm1_in.buttons >> al_ob[1] & 1u) << 1;
        if (o == 1u || o == 2u) al_octh = (uint8_t)o;
    }
    if (xa.capg == 1u && tr == xa.tr && al_octh != 1u) {   /* (v1.9.10, the owner: "record and play together; the take into
                                                         * the first empty pad") SAMPLE: OCT+ held + a white records into the
                                                         * first empty pad (all full: the white's own) from the press to the
                                                         * release; a white alone plays its pad; a black the pad last
                                                         * recorded. (v1.9.8, the owner: "it should sample exactly the piece that
                                                         * sounds while you press the key") SAMPLE: a white held records into
                                                         * its own pad (F2 pad 1 .. G4 16) what the radio plays from the press
                                                         * to the release (xa_rec_end); a black plays the pad last recorded */
        if (!al_octh && !key_black(k)) {                 /* (a white alone: its pad, as on PADS) */
            uint32_t sl, ns; int32_t se, w = (int32_t)xa_map(t, 41u + k, &sl, &ns, &se);
            if (w < 16) t->p[P_E4] = (int16_t)(w + 1);
            return 0;
        }
        xa.took[k] = 2; kb_on[k] = 1;
        if (key_black(k)) {
            if (xa_rec.pad < XA_NCAP && xa_valid(xa_cap(tr, xa_rec.pad))) {
                xa.rkey = 3; trk_note_on(t, XA_ANOTE, KB_VEL(k)); xa.rkey = 0;
            }
            return 1;
        }
        if (xa_rec.on) return 1;                        /* (one at a time) */
        if (!xa_lis(tr) || !xa.band || !xa_in[0].on) { xa_fl = 0xFFu; xa_flt = 1200; return 1; }   /* (stopped: "PRESS PLAY") */
        xa.took[k] = 3; al_octu = 1;
        {   uint32_t p;                                 /* (the first empty pad; all full: the white's own) */
            for (p = 0; p < XA_NCAP && xa_valid(xa_cap(tr, p)); p++) ;
            xa_rec.pad = (uint8_t)(p < XA_NCAP ? p : key_place(k) % XA_NCAP);
        }
        xa_rec.on = 1; xa_rec.k = (uint8_t)k;
        xa_rec.t0 = xa_in[0].t; xa_rec.sid = xa_in[0].sid;
        xa_fl = 0; xa_flt = 0;
        return 1;
    }
    if (!al_octh && (xa.capg == 3u || xa.capg == 4u) && tr == xa.tr && !key_black(k)) {   /* (v1.9.7) PADS, SLICES 1: the pad a
                                                         * white plays selected (its PITCH LEVEL on the knobs), played */
        uint32_t sl, ns; int32_t se, w = (int32_t)xa_map(t, 41u + k, &sl, &ns, &se);
        if (w < 16) t->p[P_E4] = (int16_t)(w + 1);
        return 0;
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
/* (v1.9.0) the CAPTURE page (params.c PAGES' last; ui_input.c sets xa.capg): opened, its START the bar the radio plays,
 * STEP 1; each poll its loop as a capture would store it (xa_aud: the playing song, START's bar and step, LENGTH), the
 * keys' (xa_kb) */
static __attribute__((noinline)) void xa_cpoll(const track_t *t)   /* (v1.9.9: the SAMPLE page records; its loop gone) */
{
    (void)t;
    xa.capw = xa.capg;
}
/* .. its knobs (params.c page_desc: ids ID_XC0 + 0 .. 2): START (the song's bar), STEP, LENGTH; + 3 the HARM page's */
static param_desc_t xc_d __attribute__((section(".pool"), aligned(4)));
static const char *const XC_LB[4] = {"SAT", "REPEAT", "SNAP", "HARM"};   /* (v1.9.8: LENGTH SNAP, the recording's grid;
                                                         * v1.9.9: START STEP the pad's DRIVE REPEAT, MODS) */
static const char *const XA_N_REP[] = {"OFF", "1/4", "1/8", "1/16", "1/32", 0};
static const char *const XA_N_SNAP[] = {"1/16", "1/8", "BEAT", "BAR", 0};
#define LB XC_LB
/* (v1.9.7) START's value: the bar and its beat (params.c param_format) */
static const param_desc_t *xc_desc(uint32_t k, int16_t **valp)
{
    static const char *const HN[3] = {"FOLLW", "FREE", 0};   /* (a card's value: 5 letters, params.c param_format; the
                                                         * page says FOLLOW whole, large) */
    k &= 3u;
    if (k == 3u) {
        xc_d.label = LB[3]; xc_d.fmt = F_ENUM; xc_d.min = 0; xc_d.max = 1; xc_d.def = 0; xc_d.names = HN;
        xc_v[3] = xa.hfree;
        *valp = &xc_v[3];
        return &xc_d;
    }
    xc_d.label = LB[k]; xc_d.fmt = k ? F_ENUM : F_PCT; xc_d.min = 0; xc_d.def = 0;   /* (DRIVE REPEAT: the pad's, xa_poll) */
    xc_d.max = (int16_t)(k == 0u ? 127 : k == 1u ? 4 : 3);
    xc_d.names = k == 2u ? XA_N_SNAP : k == 1u ? XA_N_REP : 0;
    *valp = &xc_v[k];
    return &xc_d;
}
#undef LB
/* (v1.9.10, the owner: "no LEVEL a pad: each at its take's"; "the sends bother") PAD MIX gone: a pad at the level it was
 * recorded at, its snares to no send (xa_pm's snr snd kept in the project, unread) */
/* ---- the main loop's (engines.c math_poll_ws): the station tuned, the CHOP page */
static __attribute__((noinline)) void xa_poll(gq_work_t *w)
{
    uint32_t tr, k, f = 0xFFu;
    for (tr = 0; tr < NTRK; tr++) if (trk[tr].eng_req == ENGI_RADIO && trk[tr].engine == ENGI_RADIO) { f = tr; break; }
    if (f == 0xFFu) { xa.tr = 0xFFu; return; }
    (void)w;
    xa.ready = 1;
    {
        track_t *t = &trk[f];
        int32_t dial = t->p[P_E0] + 128, band = clamp(t->p[P_E1], 0, 9);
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
            xa_form(&fm, sd, so, XA_SONGS[xa_genre((uint32_t)band, (uint32_t)dial)].bpm);
            MATH_PUBLISH_LOCK();
            xa.tr = (uint8_t)f; xa.dial = (int16_t)dial; xa.band = (int16_t)band;
            k = (xa_h(so) % (fm.bars / 2u + 1u)) << 16;
#ifdef XA_DBG
            if (xa_dbg & 128u) k = 0;                   /* (tests: the song from its start) */
#endif
            if (band) xa_at(&xa_in[0], (uint32_t)band, (uint32_t)dial, so, k, 65536);
            else xa_in[0].on = 0;
            xa.tune = band ? 24u : 0u;
#ifdef XA_DBG
            if (xa_dbg & 128u) xa.tune = 0;
#endif
            MATH_PUBLISH_UNLOCK();
        }
        {   static int16_t pq[6] __attribute__((section(".pool"), aligned(4)));   /* (v1.9.9) the pad's START FILTER SAT REPEAT OTT
                                                         * as last seen (in the pool: the .bss as before, the RAM code's
                                                         * encodings) */
            xa_pm_t *pm = &xa_pm[clamp(t->p[P_E4] - 1, 0, 15)];
            if (t->p[P_E4] != xa.psl) {                 /* (another pad: its PITCH LEVEL, its MODS on the knobs) */
                xa.psl = (uint8_t)t->p[P_E4];
                if (xa_valid(c)) t->p[P_E6] = c->pitch;
                t->p[P_E2] = pm->st; t->p[P_E5] = pm->flt; xc_v[0] = pm->drv; xc_v[1] = pm->rep; t->p[P_E7] = pm->ott;
            } else {
                if (xa_valid(c) && t->p[P_E6] != xa.pk[1]) {
                    c->pitch = (int8_t)clamp(t->p[P_E6], -24, 24);
                    xa_cap_seal(c);
                }
                if (t->p[P_E2] != pq[0] || t->p[P_E5] != pq[1] || xc_v[0] != pq[2] || xc_v[1] != pq[3] || t->p[P_E7] != pq[4]) {
                    pm->st = (int16_t)clamp(t->p[P_E2], -2048, 2047); pm->flt = (int8_t)clamp(t->p[P_E5], -64, 63);
                    pm->drv = (uint8_t)clamp(xc_v[0], 0, 127); pm->rep = (uint8_t)clamp(xc_v[1], 0, 4);
                    pm->ott = (uint8_t)clamp(t->p[P_E7], 0, 127);
                }
            }
            pq[0] = t->p[P_E2]; pq[1] = t->p[P_E5]; pq[2] = xc_v[0]; pq[3] = xc_v[1]; pq[4] = t->p[P_E7];
        }
        xa.pk[0] = t->p[P_E5]; xa.pk[1] = t->p[P_E6]; xa.pk[2] = t->p[P_E7];
        for (k = 0, xa.play = 0; k < NVOICE; k++) {
            const xa_in_t *s = &xa_in[xa_vi(t, &t->v[k])];
            if (t->v[k].active && s->on && s->slot < 16u) xa.play |= (uint16_t)(1u << s->slot);
        }
        xa_cpoll(t);
        {                                               /* (v1.9.0) HARM FOLLOW: the track's ROOT and SCALE (every melodic
                                                         * track's: ui_input.c), its pitch classes from C */
            uint32_t r = (uint32_t)clamp(t->p[P_ROOT], 0, 11), m = scale_mask(t) & 0xFFFu;
            xa.key = (uint16_t)(xa.hfree || !m ? 0u : (((m << r) | (m >> (12u - r))) & 0xFFFu) | r << 12);
        }
    }
}

static const char *const XA_N_MODE[] = {"GATE", "1SHOT", 0};
static const preset_t XA_PRESETS[] = {
    {"RADIO", {0, 1, 0, 1, 1, 0, 0, 0}, {0, 0, 127, 10}, 0, TAG(FX), FX(0, 0, 0, 0)},   /* (v1.9.9, the owner: no reverb, no delay by default; was
                                                         * FX(0, 0, 40, 45)) */
};
static const engine_t ENG_RADIO = {
    .poly = XA_NV,                                      /* (the keeper and three chops) */
    .sampled = 1,
    .ownenv = 1,
    .whole = 1,
    .name = "RADIO",
    .page_title = {"RADIO", "CHOP"},
    .edit = {
        {"DIAL", F_INT, -128, 127, 0, 0},
        {"BAND", F_ENUM, 0, 9, 1, (const char *const *)XA_BNAME},
        {"START", F_INT, -2048, 2047, 0, 0},   /* (v1.9.9, was LEN) the pad's START: 16ths along its song */
        {"MODE", F_ENUM, 0, 1, 1, XA_N_MODE},
        {"PAD", F_INT, 1, 16, 1, 0},   /* (v1.9.7, was SLOT) */
        {"FILTER", F_INT, -64, 63, 0, 0},   /* (v1.9.9, was SLICES) the pad's: below 0 LP, above HP */
        {"PITCH", F_INT_ST, -24, 24, 0, 0},
        {"OTT", F_PCT, 0, 127, 0, 0},   /* (v1.9.9, was LEVEL: the capture's own, 110) the pad's OTT */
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

/* (v1.8.0) a MATH WAVE FUNC part (a store's, the editor's; FUNC retired in v1.4a1): RADIO, its knobs RADIO's defaults */
static void al_from_func_p(int16_t *p) { for (uint32_t k = 0; k < 8u; k++) p[P_E0 + k] = ENG_RADIO.edit[k].def; }
static void al_from_func(track_t *t)
{
    MATH_PUBLISH_LOCK();
    t->eng_req = ENGI_RADIO;
    t->preset = 0;
    al_from_func_p(t->p);
    MATH_PUBLISH_UNLOCK();
}
