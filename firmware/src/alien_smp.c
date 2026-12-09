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
#define XA_NG 18u                                       /* genres */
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
    uint8_t bass, lead;                                 /* bass: 0 none 1 on the kick 2 offbeat 3 syncopated 4 long 5 wobble
                                                         * 6 slap 7 rolling; lead: 0 none 1 arp up 2 arp up-down 3 motif
                                                         * 4 stabs 5 bells */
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
static const xa_gen_t XA_GEN[XA_NG] RAM_RO(xa_gen) __attribute__((aligned(4))) = {
    /* bpm fl                    km    sm    hm    tpl   bass lead harm  khz ksw kdec sdec shz sc    xm */
    {76, XF_NODR | XF_HALF | XF_FAR, 0, 0, 0,     0x21, 4, 5, 0x21, 45, 40, 80, 30, 90, 0x06, 101},  /* AMBNT */
    {74, XF_HALF | XF_SW8,       18, 18, 14,      0x00, 3, 4, 0x10, 52, 90, 70, 40, 100, 0x24, 153}, /* DUB */
    {82, XF_SW16 | XF_CRUSH,     2, 9, 14,        0x10, 1, 3, 0x21, 55, 70, 60, 45, 95, 0x33, 90},   /* LOFI */
    {90, XF_SW16,                2, 9, 14,        0x10, 3, 4, 0x00, 52, 110, 70, 50, 90, 0x44, 153}, /* BOOMBP */
    {140, XF_HALF | XF_ROLL,     6, 10, 15,       0x00, 4, 5, 0x30, 48, 160, 140, 40, 110, 0x62, 60}, /* TRAP */
    {140, XF_HALF,               3, 10, 14,       0x00, 5, 0, 0x00, 46, 190, 90, 45, 100, 0xA3, 153}, /* DUBSTP */
    {172, 0,                     3, 9, 15,        0x01, 4, 0, 0x10, 50, 150, 60, 35, 115, 0x72, 170}, /* DNB */
    {165, XF_ROLL,               4, 12, 15,       0x11, 4, 5, 0x00, 50, 120, 60, 35, 120, 0x52, 153}, /* JUNGLE */
    {180, XF_ROLL | XF_CRUSH,    4, 11, 15,       0x10, 3, 1, 0x30, 52, 200, 50, 30, 120, 0x62, 233}, /* BRKCOR */
    {120, XF_CRUSH,              0x85, 0x83, 0x87, 0x11, 6, 2, 0x41, 47, 120, 50, 30, 130, 0x43, 77}, /* IDM */
    {160, XF_ROLL,               5, 13, 14,       0x00, 4, 4, 0x00, 48, 170, 90, 30, 100, 0x52, 153}, /* FTWORK */
    {132, XF_SW16,               2, 9, 17,        0x00, 3, 4, 0x10, 52, 130, 50, 35, 110, 0x63, 102}, /* UKG */
    {122, 0,                     1, 9, 16,        0x00, 2, 4, 0x10, 50, 140, 60, 40, 100, 0x84, 153}, /* HOUSE */
    {112, XF_SW16,               8, 9, 15,        0x00, 6, 1, 0x21, 55, 90, 50, 40, 100, 0x42, 120}, /* CITYPP */
    {100, 0,                     8, 9, 14,        0x01, 7, 1, 0x00, 52, 100, 70, 90, 100, 0x63, 140}, /* SYNTHW */
    {125, 0,                     7, 9, 15,        0x00, 3, 4, 0x30, 50, 170, 80, 35, 110, 0x52, 200}, /* ELECTR */
    {130, 0,                     1, 0, 16,        0x00, 7, 0, 0x00, 48, 180, 70, 30, 100, 0xB4, 153}, /* TECHNO */
    {180, XF_CRUSH,              1, 0, 16,        0x10, 0, 4, 0x30, 56, 255, 90, 30, 100, 0x92, 255}, /* GABBER */
};
static const char *const XA_GNAME[XA_NG] = {"AMBNT", "DUB", "LOFI", "BOOMBP", "TRAP", "DUBSTP", "DNB", "JUNGLE",
                                            "BRKCOR", "IDM", "FTWORK", "UKG", "HOUSE", "CITYPP", "SYNTHW", "ELECTR",
                                            "TECHNO", "GABBER"};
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
/* (the templates run at a quarter of the rate, 11 kHz, a radio's band: x a voice's samples, four a step; their Hz four
 * times, ph's turns a step; their one-pole filters set for it; xa_run back to the rate by interpolation). One program an element, so that an element
 * silent (its hit decayed, its level 0) costs nothing: XA_NT of them, the station's set three drums and three music */
#define XA_NT 12u
static const char XA_TPL[] =
    /* drums 0, club (ref06): the swept sine (45 + 3000 / (1 + 1200 t) Hz); the snare's noise less its low pass and its
     * tone; the hat two squares ring-modulated and noise through a high pass. t: the age of the element's hit (x, the
     * samples), T: its envelope, linear to 0, times its level (xa_env: the host's, a step's arrays) */
    "sat(sin(ph(freq+D/(1.0+t*0.0272)))*T)\0"
    "(hp(rnd(fix(x)),0.96)+sin(ph(fix(n)))*0.5)*T\0"
    "hp(rnd(fix(x))+sqr(ph(2348.0))*sqr(ph(3380.0))*0.3,0.99)*T\0"
    /* drums 1, glitch (ref01, ref02): the kick driven into the clip, the snare crushed noise (3 levels) and a tone, the
     * hat noise high-passed */
    "clip(sin(ph(freq+D/(1.0+t*0.008)))*T*3.0)\0"
    "(fix(int(rnd(fix(x))*3.0))*0.3+sin(ph(fix(n)))*0.5)*T\0"
    "hp(rnd(fix(x)),0.99)*T\0"
    /* music 0 (ref06): the XOR3 bass (two phases, the shaper (phase x 256) ^ 153, a sub, the low pass); the lead the
     * bits of its phase (squares in octaves) decaying; the far pad its root, third and 9th */
    "sat(lp((fix(int(ph(freq)*256.0)^d)-128.0)*0.005+(fix(int(ph(freq*1.02)*256.0)^d)-128.0)*0.004+sin(ph(freq*0.5))*0.5,b*0.0000153)*A)\0"
    "(fix(int(ph(D)*8.0)^5)*0.25-0.875)*T\0"
    "(sin(ph(p))+sin(ph(p*(c*0.0000153)))+sin(ph(p*2.245)))*C\0"
    /* music 1 (ref03, ref01): the drone (a sine and its octave a little off); the arp two oscillators +-0.5 % decaying (their
     * tops off: triangles, the quarter rate's aliasing away); the strings (two saws through a low pass) */
    "(sin(ph(freq))+sin(ph(freq*2.003))*0.4)*A\0"
    "lp(tri(ph(D*1.005))+tri(ph(D*0.995)),0.51)*T\0"
    "lp(saw(ph(p))+saw(ph(p*(c*0.0000153))),b*0.0000153)*C*1.4";
static const uint8_t XA_ST0[7] = {0, 1, 3, 8, 12, 15, 18};   /* each element's states in a voice's st[] (kick snare hat
                                                         * bass lead pad: 1 2 3 4 3 3 at most) */
static uint32_t xa_stn(uint32_t e) { return (uint32_t)(XA_ST0[e + 1u] - XA_ST0[e]) - (e == 2u ? 2u : 0u); }   /* (its room) */
static fvm_prog_t xa_prg[XA_NT] __attribute__((section(".pool"), aligned(4)));
static fvm_ins_t xa_ins[256] __attribute__((section(".pool"), aligned(4)));   /* (all of them, one after the other) */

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
    int32_t st[18];                                     /* the elements' states (XA_ST0) */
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
    uint32_t bpm = (uint32_t)clamp(song.g[G_BPM], 20, 300), g = XA_GEN[gen % XA_NG].bpm, r;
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

/* the events of the 16th step `st` (of the song, t >> 12) for voice i: the hits, the notes (x at the event: ex) */
static void xa_step(xa_in_t *s, uint32_t st, uint32_t ex, uint32_t half)
{
    const xa_gen_t *g = &XA_GEN[s->gen % XA_NG];
    uint32_t bar = st >> 4, sb, k = xa_sec_at(&s->f, bar, &sb), ty = s->f.ty[k], m = XA_SMASK[ty % 10u], p = st & 15u;
    uint32_t h = xa_h(s->seed + s->sid * 977u + bar * 31u + st), hb = xa_h(s->seed + s->sid + (bar & ~3u) * 13u), key, deg, dens;
    uint32_t hf = (g->fl & XF_HALF) || ty == XS_BRIDGE, fill = bar + 1u == sb + s->f.len[k];
    int32_t semi, root;
    if (g->fl & XF_NODR) m &= ~7u;
    if (g->tpl >> 4 == 2u) m &= ~7u;
    if (!g->lead) m &= ~0x10u;
    if (!g->bass) m &= ~0x08u;
    if (h % 7u == 0u && ty != XS_STATIC) m ^= 1u << (h >> 8) % 6u;   /* (a section's surprise: an element in or out) */
    if (ty == XS_DROP || ty == XS_HOOK) m |= (uint32_t)(g->lead != 0) << 4;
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
    /* the bass */
    if (m & 8u) {
        uint32_t on = 0;
        switch (g->bass) {
        case 1: on = s->hx[0] == ex; break;
        case 2: on = (p & 3u) == 2u; break;
        case 3: on = ((p + (hb & 3u)) * 5u) % 16u < 5u; break;
        case 4: on = p == 0u || (p == 8u && (hb & 1u)); break;
        case 5: on = 1; break;
        case 6: on = ((p + 1u) * 7u) % 16u < 7u; break;
        default: on = !xa_pat(g->km, p, hb); break;
        }
        if (on) {
            semi = 36 + root % 12 + (g->bass == 6u && (p & 2u) ? 12 : 0) + (g->bass == 3u && (h >> 4) % 4u == 0u ? 7 : 0);
            s->fq[0] = xa_hz(semi, s->ratio);
            s->gt[0] = 15000;
        } else if (g->bass != 4u && g->bass != 5u) s->gt[0] = 0;
    } else s->gt[0] = 0;
    /* the lead */
    if (m & 16u) {
        uint32_t on = 0;
        int32_t d = 0;
        switch (g->lead) {
        case 1: on = !(p & 1u) || dens == 2u; d = (int32_t)(p >> 1) % 4 * 2; break;
        case 2: on = !(p & 1u); d = (int32_t)"\0\2\4\6\7\6\4\2"[(p >> 1) & 7u]; break;
        case 3: on = ((p + (hb >> 3 & 7u)) * 5u) % 16u < 5u; d = (int32_t)((h >> 5) % 7u); break;
        case 4: on = (p & 3u) == 2u && (h >> 6) % 3u; d = (int32_t)((h >> 7) % 3u) * 2; break;
        default: on = ((p + 3u) * 3u) % 16u < 3u; d = (int32_t)((h >> 5) % 7u); break;
        }
        if (on) {
            s->fq[1] = xa_hz(72 + xa_deg(g, key, (int32_t)deg + d) - (g->lead >= 4u ? 12 : 0), s->ratio);   /* (stabs and bells an octave down) */
            s->hx[3] = ex;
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
        xa_form(&s->f, s->seed, s->sid, XA_GEN[s->gen % XA_NG].bpm);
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
    xa_form(&s->f, s->seed, sid, XA_GEN[s->gen % XA_NG].bpm);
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
static int32_t xa_xq[2][FVM_BLK / 2u] __attribute__((section(".pool"), aligned(4)));   /* x a step (a quarter of the rate;
                                                         * one a core) */
static uint32_t xa_db[2][2][FVM_BLK] __attribute__((section(".pool"), aligned(4)));
#ifdef XA_DBG
static uint32_t xa_dbg;
#endif
static int32_t xa_tb[2][FVM_BLK / 2u] __attribute__((section(".pool"), aligned(4)));   /* an element's age (t) */
static int32_t xa_eb[2][FVM_BLK / 2u] __attribute__((section(".pool"), aligned(4)));   /* .. its envelope (T, FIX) */
/* an element's age (from its hit) and envelope (1 - age x rate / 65536, to 0, times its level, FIX) a step of four */
static void xa_env(uint32_t c, uint32_t age, uint32_t rt, uint32_t lvl, uint32_t k)
{
    uint32_t i;
    for (i = 0; i < k; i++, age += 4u) {
        uint32_t a = age > 65535u ? 65535u : age, d = a * rt;
        xa_tb[c][i] = (int32_t)a;
        xa_eb[c][i] = d >= 65536u ? 0 : (int32_t)((lvl >> 2) * ((65536u - d) >> 2) >> 12);
    }
}
static void xa_run(xa_in_t *s, int32_t *o, uint32_t n)
{
    const xa_gen_t *g = &XA_GEN[s->gen % XA_NG];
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
        uint32_t dt = g->tpl >> 4, mt = g->tpl & 1u, on, e;
        int32_t lv = (s->f.fx == 1u || s->f.fx == 2u) && (s->t >> 16) < 2u ? (int32_t)((s->t >> 1) & 0xFFFFu) + ((s->t >> 16) ? 32768 : 0) : 65536;
        memset(&en, 0, sizeof en);
        for (i = 0; i < m; i++) o[i] = 0;
        for (i = 0; i < mq; i++) oq[i] = 0;
        /* the drums: each element's age and envelope (xa_env), its uniforms */
        en.u[FU_HZ] = (uint32_t)(umul64((uint32_t)g->khz << 18, (uint32_t)s->ratio) >> 16);   /* (Hz x 4: a quarter of the rate) */
        en.u[FU_DF] = (uint32_t)g->ksw << 22;
        en.u[FU_NOTE] = (uint32_t)g->shz * 8u;
        en.arr[FA_X] = (const uint32_t *)xa_xq[c];
        en.arr[FA_T] = (const uint32_t *)xa_tb[c];
        en.arr[FA_TS] = (const uint32_t *)xa_eb[c];
        for (e = 0; e < 3u && dt < 2u; e++) {
            uint32_t lvl = (uint32_t)s->g[e] * 2u * (dt == 1u && !e ? 3u : 4u) / 4u;
            uint32_t rt = xa_dk(e == 0u ? g->kdec * 4u : e == 1u ? g->sdec * 4u : (g->sc & 15u) * 8u + 8u + (s->g[2] > 7000 ? 120u : 0u), s->ratio);
#ifdef XA_DBG
            if (xa_dbg >> (4u + e) & 1u) lvl = 0;
#endif
            if (!lvl || (s->x - s->hx[e]) * rt >= 65536u + 2048u) continue;   /* (silent: not run) */
            xa_env(c, s->x - s->hx[e], rt, lvl, mq);
            en.state = s->st + XA_ST0[e];
            fvm_run(&xa_prg[dt * 3u + e], &en, sk, mq, xa_db[c][1]);
            for (i = 0; i < mq; i++) oq[i] += fvm_sample(FT_FIX, xa_db[c][1][i]);
        }
        /* the music's */
        en.u[FU_HZ] = s->fq[0] * 4u; en.u[FU_D] = g->xm; en.u[FU_B] = (g->bass == 5u ? 12000u + (uint32_t)(sine_i(s->t << 13) + 32768) : 20000u);
        en.u[FU_AF] = (uint32_t)((uint32_t)s->g[3] * 2u * (duck >> 4) >> 12);
        en.u[FU_DF] = s->fq[1] * 4u;
        en.u[FU_BF] = (uint32_t)((uint32_t)s->g[4] * 2u * (duck >> 4) >> 12);   /* (the lead's level, its envelope's) */
        en.u[FU_BEAT] = s->fq[2] * 4u; en.u[FU_C] = s->fq[3];
        en.u[FU_CF] = (uint32_t)((uint32_t)s->g[5] * 2u * (duck >> 4) >> 12);
#ifdef XA_DBG
        if (xa_dbg & 1u) en.u[FU_AF] = 0;
        if (xa_dbg & 2u) en.u[FU_BF] = 0;
        if (xa_dbg & 4u) en.u[FU_CF] = 0;
        if (xa_dbg & 8u) for (i = 0; i < m; i++) o[i] = 0;
#endif
        on = (uint32_t)(en.u[FU_AF] != 0) | (uint32_t)(en.u[FU_BF] && (s->x - s->hx[3]) * xa_dk(g->lead == 5u ? 900u : 220u, s->ratio) < 65536u + 2048u) << 1 |
             (uint32_t)(en.u[FU_CF] != 0) << 2;
        if (on & 2u) xa_env(c, s->x - s->hx[3], xa_dk(g->lead == 5u ? 900u : 220u, s->ratio), en.u[FU_BF], mq);
        for (e = 0; e < 3u; e++)
            if (on >> e & 1u) {
                en.state = s->st + XA_ST0[3u + e];
                fvm_run(&xa_prg[6u + mt * 3u + e], &en, sk, mq, xa_db[c][1]);
                for (i = 0; i < mq; i++) oq[i] += fvm_sample(FT_FIX, xa_db[c][1][i]);
            }
        for (i = 0; i < mq; i++) {                      /* (the quarter's to the half's: each step and the midpoint) */
            if (2u * i < m) o[2u * i] += (s->yq + oq[i]) >> 1;
            if (2u * i + 1u < m) o[2u * i + 1u] += oq[i];
            s->yq = oq[i];
        }
        for (i = m; i--; ) {                            /* (back to the rate: each step and the midpoint before it) */
            int32_t y = o[i];
            if (g->fl & XF_CRUSH) y &= ~511;
            xa_db[c][0][i] = (uint32_t)(int32_t)(mul64(y, lv) >> 16);
        }
        for (i = 0; i < m; i++) {                       /* (the half rate's 1 2 1 smoothing first, a step late: the
                                                         * quarter's images around 11 kHz 20 dB further down) */
            int32_t h = (int32_t)xa_db[c][0][i], y = (s->h2 + 2 * s->h1 + h) >> 2;
            s->h2 = s->h1; s->h1 = h;
            if (2u * i < n) o[2u * i] = (s->yp + y) >> 1;
            if (2u * i + 1u < n) o[2u * i + 1u] = y;
            s->yp = y;
        }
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
            if (fvm_compile(&w->cc, FVM_FULL(&w->pg), tx, n, 0) || w->pg.p.nstate > xa_stn(k < 6u ? k % 3u : 3u + k % 3u) || at + w->pg.p.n > NELEM(xa_ins)) return;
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
            if (band) xa_at(&xa_in[0], (uint32_t)band, (uint32_t)dial, so, (xa_h(so) % (fm.bars / 2u + 1u)) << 16, 65536);
            else xa_in[0].on = 0;
            xa.tune = band ? 24u : 0u;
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
