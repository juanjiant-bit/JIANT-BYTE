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
                                                         * 1 << 7 (filled); sv: step | ver << 4 */
_Static_assert(sizeof(xa_cap_t) == 12u, "a capture is 12 B");
static xa_cap_t xa_caps[XA_NCAP] __attribute__((section(".pool"), aligned(4)));   /* (the playing ALIEN part's: one
                                                         * set, as one ALIEN part plays) */
#ifdef XA_DBG
static uint32_t xa_dbg;                                 /* (tests: 1 2 4 8 16 32 a voice muted, 128 every voice, from the
                                                         * start, no form, 256 no variation, 512 no sidechain) */
#endif
#define XQ 8192                                         /* (1.0: Q13) */

/* ---- the songs (XA_SONGS below, with their renders) and the bands of the dial */
#define XA_NS 3u
static const char *const XA_GNAME[XA_NS] = {"REF06", "REF01", "REF02"};
/* the BANDs: OFF (the radio silent, the chops still play), ALL (every song in turn), and six bands of the songs */
static const char *const XA_BNAME[8] = {"OFF", "ALL", "CHILL", "DUSTY", "BREAKS", "CLUB", "RETRO", "GLITCH"};
static const uint8_t XA_BAND[6][4] = {{0, 255}, {0, 1, 255}, {1, 255}, {1, 2, 255}, {2, 0, 255}, {2, 255}};
static uint32_t xa_h(uint32_t x) { x ^= x >> 16; x *= 0x7FEB352Du; x ^= x >> 15; x *= 0x846CA68Bu; return x ^ (x >> 16); }
/* a station (band 1 .. 7, dial 0 .. 255): its song and its 32-bit seed */
static uint32_t xa_genre(uint32_t band, uint32_t dial)
{
    uint32_t n;
    if (band <= 1u) return dial % XA_NS;
    for (n = 0; XA_BAND[(band - 2u) % 6u][n] != 255u; n++) {}
    return XA_BAND[(band - 2u) % 6u][dial % n] % XA_NS;
}
static uint32_t xa_seed(uint32_t band, uint32_t dial) { return xa_h(dial * 0x9E3779B1u + xa_genre(band, dial) * 7919u + 1u); }

/* ---- a song: its FORM, from the station's seed and the song's number */
enum { XS_INTRO, XS_VERSE, XS_HOOK, XS_BREAK, XS_BUILD, XS_DROP, XS_BRIDGE, XS_OUTRO, XS_STATIC, XS_INTER };
static const char *const XA_SNAME[10] = {"INTRO", "VERSE", "HOOK", "BREAK", "BUILD", "DROP", "BRIDGE", "OUTRO",
                                         "STATIC", "INTER"};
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
typedef struct {                                        /* REF06 (xa_r06): ref06's own variables, its names */
    uint32_t pa, pb, p0, p1, p2, p3;                    /* phases: kick (a) snare (b) lead (g0) bass (g1 g2 g3) */
    uint32_t A, B, C, F;                                /* ages (samples): kick snare hat lead */
    int32_t sx, sy, h1, h2, h3, f1, b1, b2, b3, fl, fr; /* the filters (Q13) */
    uint32_t li, bi;                                    /* the lead's and the bass's phase a sample (their 16th's notes) */
    uint32_t q6[6];                                     /* the hat's squares: floor(2 n x / 88200) (its parity: bit 31) */
    uint8_t ev, init, e16, rsv;                         /* the triggers' last levels (U W V G), set up, the notes' 16th */
} xa_r6_t;
typedef struct {                                        /* REF01 (xa_r01): its arp's notes' phases a sample, cached */
    uint32_t an[4], ai[4][3];                           /* each echo's note (+ 1) and its three saws' phase a sample */
    uint32_t bn, bi[3];                                 /* the bass's */
} xa_r1_t;
typedef struct {
    uint32_t t, tf, x;                                  /* the song's place (a 16th 4096), its fraction (Q16), the samples */
    uint32_t rem;                                       /* a chop: what is left of it (t), 0 the radio's */
    uint32_t seed, sid;                                 /* the station's, the song's */
    uint16_t song;                                      /* (songs since tuned: the screen) */
    uint8_t gen, band, dial, slot, on, fade;            /* gen: the song (XA_SONGS); fade: a chop going, blocks left */
    uint16_t lvl;                                       /* a chop's level (its capture's LEVEL x the velocity, Q15) */
    uint8_t bpm, var;                                   /* this play's tempo and its pattern (xa_mut) */
    int8_t tr;                                          /* .. its key (semitones) */
    uint8_t wait, rsv[2];                               /* wait: a chop's first block, another going out in it */
    int32_t ratio;                                      /* the pitch (Q16) */
    int16_t vg[6];                                      /* the voices' gains (Q15: kick snare hat bass lead pad), to the
                                                         * section's (no clicks) */
    xa_form_t f;
    union { xa_r6_t r6; xa_r1_t r1; uint32_t w[92]; } u;   /* (the song's own: xa_r2_t the largest) */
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
static const uint32_t XA_SEMI[12] = {65536, 69433, 73562, 77936, 82570, 87480, 92682, 98193, 104032, 110218, 116772, 123715};
static uint32_t xa_oct(uint32_t base, int32_t n)        /* base 2^(n / 12) (n >= 0): a note's phase a sample */
{
    n = n < 0 ? 0 : n;
    return (uint32_t)(umul64(base, XA_SEMI[n % 12]) >> 16) << (n / 12);
}
static int32_t xa_atan(int32_t y)                       /* atan(y) (Q13 in and out) */
{
    int32_t a = y < 0 ? -y : y, r;
    if (a < 8 * XQ) { uint32_t i = (uint32_t)a >> 8; r = XA_ATAN[i] + (((XA_ATAN[i + 1u] - XA_ATAN[i]) * (a & 255)) >> 8); }
    else r = 12868 - (int32_t)((uint32_t)XQ * XQ / (uint32_t)a);   /* (pi / 2 - 1 / y) */
    return y < 0 ? -r : r;
}
static int32_t xa_tanh(int32_t y)                       /* tanh(y) (Q13 in and out) */
{
    int32_t a = y < 0 ? -y : y, r;
    if (a < 4 * XQ) { uint32_t i = (uint32_t)a >> 7; r = XA_TANH[i] + (((XA_TANH[i + 1u] - XA_TANH[i]) * (a & 127)) >> 7); }
    else r = XQ;
    return y < 0 ? -r : r;
}
static int32_t xa_clp(int32_t x) { return xa_atan(x * 4915 >> 12) * 27307 >> 15; }   /* clp(n) = atan(1.2 n) / 1.2 */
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
static int32_t xa_pb(uint32_t t, uint32_t dt)           /* half a polyBLEP (Q13) at t (Q32) from a step, dt a sample's phase */
{
    uint32_t d = dt >> 16, x;
    if (!d) return 0;
    if (t < dt) { x = ((t >> 16) << 13) / d; x = XQ - x; return -(int32_t)(x * x >> 14); }
    if (t > (uint32_t)-dt) { x = (((uint32_t)-t >> 16) << 13) / d; x = XQ - x; return (int32_t)(x * x >> 14); }
    return 0;
}
static int32_t xa_sq(uint32_t q, uint32_t dt)           /* (j 2 & 1): a phase's top bit, 0 or 1 (Q13), band-limited */
{
    return (int32_t)(q >> 31) * XQ + xa_pb(q - 0x80000000u, dt) - xa_pb(q, dt);
}
static uint32_t xa_noise(uint32_t x) { x *= 0x9E3779B1u; x ^= x >> 15; x *= 0x85EBCA77u; return x ^ (x >> 13); }

/* ---- REF06 ("DEFINITIVA", the owner's: 87 BPM): its notes (lsq bsq ltq), its triggers ('1000' '0121' '00001000' and
 * the gate D), its voices: the kick's sweep 3000 / (1 + 1200 A) + 45, the snare's noise less its resonant low pass and
 * its tone, the hat's six squares and noise through its band pass and high shelf, the lead's phase bits (polyBLEP)
 * with their decays and the DC out, the bass's three phases, the XOR of the first, its resonant low pass on the 16th,
 * the pulses, the half sine, atan; the kick's sidechain on lead and bass. Its 48 kHz filters set for 44.1 kHz. Its
 * envelopes (and the kick's and snare's sweeps) at a control rate, every 16 samples, between them a line */
static const uint8_t XA_R6L[64] = {10, 10, 10, 10, 17, 10, 10, 15, 15, 8, 8, 13, 13, 6, 6, 5, 5, 5, 5, 5, 17, 10, 10, 15, 15, 8, 8, 13, 13, 18, 17, 10, 10, 10, 10, 10, 17, 10, 10, 15, 15, 8, 8, 13, 13, 6, 6, 5, 5, 5, 5, 5, 17, 8, 8, 10, 10, 10, 10, 10, 10, 10, 10, 10};   /* lsq */
static const uint8_t XA_R6B[64] = {10, 10, 10, 10, 10, 10, 10, 10, 10, 10, 10, 10, 10, 10, 10, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 8, 8, 8, 8, 8, 3, 3, 3, 3, 3, 3, 3, 3, 5, 5, 5, 5, 5, 5, 5, 5, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 8, 8, 8, 8, 8};   /* bsq */
static const uint32_t XA_R6G[2] = {3937446576u, 11578032u};   /* ltq, a bit an 8th */
typedef struct { int32_t ka, ki, sa, st, si, he, e1, e2, du; } xa_r6k_t;   /* (the control values: kick amp, phase a
                                                         * sample; snare noise, tone, phase; hat; lead decays; sidechain) */
static void xa_r6k(const xa_r6_t *r, int32_t ratio, uint32_t d, uint32_t E, xa_r6k_t *c)   /* (at the ages + d) */
{
    uint32_t A = r->A + d, B = r->B + d, C = r->C + d, F = r->F + d, hz, k;
    int32_t e;
    c->ka = c->ki = c->sa = c->st = c->si = 0;
    if (A < FS / 7u) {                                  /* (sin(2 pi a) e(A, 7, .5) 1.2, its Hz 3000 / (1 + 1200 A) + 45) */
        c->ka = xa_sqrt15(XE(A, 7.0)) * 39322 >> 15;
        hz = 338688000u / (441u + 12u * A) + 45u * 256u;   /* (Q8) */
        c->ki = (int32_t)(umul64(hz * 380u + (hz * 111u >> 8), (uint32_t)ratio) >> 16);
    }
    if (B < FS / 5u) {                                  /* ((c - x) (e(B,40,3) / 3 + e(B,5,2) min(15 B, 1)^1.5) 2, sin(2 pi b)
                                                         * e(B,10,2) 1.7, its Hz 2000 e(B,50,6) + 200 e(B,25,2) + 100) */
        int32_t e40 = XE(B, 40.0), e5 = XE(B, 5.0), e50 = XE(B, 50.0), e25 = XE(B, 25.0), e10 = XE(B, 10.0);
        int32_t m = B >= FS / 15u ? 32768 : (int32_t)(B * 15u * 32768u / FS);
        e40 = (e40 * e40 >> 15) * e40 >> 15;
        m = m * xa_sqrt15(m) >> 15;
        c->sa = sdiv3(e40) + ((e5 * e5 >> 15) * m >> 15);
        c->st = (e10 * e10 >> 15) * 55706 >> 15;
        e50 = e50 * e50 >> 15; e50 = (e50 * e50 >> 15) * e50 >> 15;
        hz = ((uint32_t)(2000 * e50 + 200 * (e25 * e25 >> 15)) >> 7) + 100u * 256u;
        c->si = (int32_t)(umul64(hz * 380u + (hz * 111u >> 8), (uint32_t)ratio) >> 16);
    }
    k = "\1\1\2\1"[E & 3u];                             /* (the hat: (..) 2 e(C, 5 / k, 6) .37 k) */
    e = k == 1u ? XE(C, 5.0) : XE(C, 2.5);
    e = e * e >> 15; e = (e * e >> 15) * e >> 15;
    c->he = e * (int32_t)(k * 24248u) >> 15;
    c->e1 = (int32_t)(18063360u / (2205u + (F < (1u << 24) ? F : 1u << 24)));   /* (1 / (1 + 20 F), 1 / (2 + 15 F)) */
    c->e2 = (int32_t)(361267200u / (88200u + 15u * (F < (1u << 24) ? F : 1u << 24)));
    c->du = A >= FS / 4u ? XQ : (int32_t)(A * 4u * XQ / FS);   /* (min(A^3 64, 1)) */
    c->du = (c->du * c->du >> 13) * c->du >> 13;
}
static void xa_r6t(xa_in_t *s, uint32_t t)              /* the triggers at t: a rising level resets an age (and a phase) */
{
    xa_r6_t *r = &s->u.r6;
    uint32_t E = t >> 12, D = !((t >> 11) & 1u), U = (E & 3u) == 0u && D, W = D ? "\0\1\2\1"[E & 3u] : 0u;
    uint32_t hm = s->var & 3u ? (s->var & 3u) == 1u ? 0x0Eu : (s->var & 3u) == 2u ? 0x0Au : 0x0Eu : 0x0Eu;
    uint32_t V = (E & 7u) == 4u && D, Gt = !(E & 1u) && (XA_R6G[(E >> 6) & 1u] >> ((E >> 1) & 31u) & 1u), ev;
    if (!(hm >> (E & 3u) & 1u)) W = 0;                  /* (the hat's family: 0121, or 0101) */
    ev = U | W << 1 | V << 3 | Gt << 4;
    if (U > (r->ev & 1u)) r->A = r->pa = 0;
    if (W > (r->ev >> 1 & 3u)) r->C = 0;
    if (V > (r->ev >> 3 & 1u)) r->B = r->pb = 0;
    if (Gt > (r->ev >> 4 & 1u)) r->F = r->p0 = 0;
    r->ev = (uint8_t)ev;
    if ((uint8_t)E != r->e16 || !r->li) {               /* (the 16th's notes: o(lsq) / 2, o(bsq) / 16) */
        r->e16 = (uint8_t)E;
        r->li = (uint32_t)(umul64(xa_oct(18455699u, (int32_t)XA_R6L[(E >> 1) & 63u] + s->tr), (uint32_t)s->ratio) >> 16);
        r->bi = (uint32_t)(umul64(xa_oct(2306962u, (int32_t)XA_R6B[E & 63u] + s->tr), (uint32_t)s->ratio) >> 16);
    }
}
static __attribute__((noinline)) void xa_r06(xa_in_t *s, int32_t *o, uint32_t n, uint32_t rt)
{
    xa_r6_t *r = &s->u.r6;
    uint32_t i, j, tb, t0 = s->t, f0 = s->tf;
    int32_t gk = s->vg[0], gs = s->vg[1], gh = s->vg[2], gb = s->vg[3], gl = s->vg[4];
    xa_r6k_t c, c1;
    if (!r->init) { r->A = r->B = r->C = r->F = 1u << 24; r->init = 1; r->ev = 0; r->li = 0; }
    {                                                   /* (the half 16th that begins in this block: its sample) */
        uint32_t d = ((((t0 >> 11) + 1u) << 11) - t0) << 16;
        d -= f0;
        tb = rt ? (d + rt - 1u) / rt - 1u : n;
    }
    for (i = 0; i < n; ) {
        uint32_t ti = t0 + ((f0 + rt * (i + 1u)) >> 16), e = i + 16u < n ? i + 16u : n, len, Iq = ti & 4095u;
        int32_t fb, zb, ib, d[9], *pc = &c.ka, *p1 = &c1.ka, vb, lv;
        if (!i || i == tb) xa_r6t(s, ti);
        if (tb > i && tb < e) e = tb;
        len = e - i;
        xa_r6k(r, s->ratio, 0, ti >> 12, &c);
        xa_r6k(r, s->ratio, len, ti >> 12, &c1);
        for (j = 0; j < 9u; j++) d[j] = len == 16u ? (p1[j] - pc[j]) >> 4 : (p1[j] - pc[j]) / (int32_t)len;
        fb = (int32_t)(12782182u / (4096u + 11u * Iq));   /* (the bass's f .7 / (1 + 11 I) at 48 kHz, q .67) */
        zb = 2744 + (int32_t)(2744u * 4096u / (uint32_t)(4096 - fb));
        ib = (int32_t)(16777216u / (4096u + Iq));       /* (1 / (1 + I)) */
        vb = (int32_t)(Iq * 13107u >> 15);              /* (I .2: the pulses' width) */
        lv = (int32_t)(mul64((int32_t)(r->li >> 2), (sine_i((s->x + i) * 139500u) * 819 >> 16)) >> 13);   /* (1 + sin(9 T) / 80) */
        for (; i < e; i++) {
            uint32_t x = s->x + i, k, inc = r->li + (uint32_t)lv;
            int32_t ns, kk = 0, sn = 0, n6, hh, pr, ld = 0, bl = 0, br = 0, ba, v;
            ns = (int32_t)xa_noise(x) >> 18;            /* (c: the noise) */
            r->sx += 892 * (ns - r->sx + (4666 * (r->sx - r->sy) >> 12)) >> 12;   /* (f .2, q .5) */
            r->sy += 892 * (r->sx - r->sy) >> 12;
            if (c.ka) { kk = (sine_i(r->pa) >> 2) * c.ka >> 15; r->pa += (uint32_t)c.ki; }
            if (c.sa | c.st) {
                sn = ((ns - r->sx) * (c.sa >> 2) >> 12) + ((sine_i(r->pb) >> 2) * c.st >> 15);
                r->pb += (uint32_t)c.si;
            }
            pr = xa_clp((sn * gs >> 15) + (kk * gk >> 15));
            for (n6 = -3, k = 0; k < 6u; k++) {         /* (the hat: (n T & 1) - .5 at 800 540 523 370 304 205, exact) */
                static const uint16_t N2[6] = {1600, 1080, 1046, 740, 608, 410};
                uint32_t q = r->q6[k] + N2[k];
                if ((q & 0x7FFFFFFFu) >= 88200u) q = (q - 88200u) ^ 0x80000000u;
                r->q6[k] = q; n6 += (int32_t)(q >> 31);
            }
            n6 = n6 * (XQ / 2) + (ns * 6554 >> 15);
            r->h1 += 2007 * (n6 - r->h1 + (8490 * (r->h1 - r->h2) >> 12)) >> 12;   /* (f 6880 pi / FS, q .7) */
            r->h2 += 2007 * (r->h1 - r->h2) >> 12;
            r->h3 += 5628 * (n6 - r->h3) >> 12;         /* (f 21000 pi at 48 kHz: its shelf's shape kept closest) */
            hh = (n6 - r->h3 + ((r->h1 - r->h2) * 6554 >> 15)) * (c.he >> 2) >> 13;
            pr += (hh + (hh * 13107 >> 15)) * gh >> 15;   /* (x 1.4) */
            if (gl) {                                   /* (the lead: its phase's bits, their decays, the DC out) */
                int32_t h = (xa_sq(r->p0, inc) * c.e1 + xa_sq(r->p0 << 1, inc << 1) * c.e2 + (xa_sq(r->p0 << 2, inc << 2) * c.e2 >> 1)) >> 13;
                h = h * 19661 >> 15;                    /* (x .6) */
                r->f1 += 355 * (h - r->f1) >> 12;       /* (.08 at 48 kHz) */
                ld = (h - r->f1) * gl >> 15;
            }
            r->p0 += inc;
            if (gb) {                                   /* (the bass: ((g1 - .75) % 1 256 ^ 153) / 384, its filters) */
                int32_t t2 = (int32_t)(r->p2 >> 19) * 2 - XQ, t3 = (int32_t)(r->p3 >> 19) * 2 - XQ, cc;
                v = (int32_t)(r->p1 >> 8) - (192 << 16);
                v = v < 0 ? -((-v) >> 16) : v >> 16;
                ba = sdiv3((v ^ 153) * 64);
                r->b1 += fb * (ba - r->b1 + (zb * (r->b1 - r->b2) >> 12)) >> 12;
                r->b2 += fb * (r->b1 - r->b2) >> 12;
                r->b3 += 444 * (ba - r->b3) >> 12;      /* (.1) */
                t2 = t2 < 0 ? -t2 : t2; t3 = t3 < 0 ? -t3 : t3;
                r->fl += fb * ((t2 > vb ? vb : vb - XQ) - r->fl) >> 12;   /* (pw(2, I .2)) */
                r->fr += fb * ((t3 > vb ? vb : vb - XQ) - r->fr) >> 12;
                ba = (ba - r->b3 + r->b1) * ib >> 12;
                cc = (sine_i(r->p1 >> 1) >> 2) - XQ / 2;   /* (sin(g1 pi) - .5) */
                bl = xa_clp(2 * cc + ba + ((r->fl * 22938 >> 15) * ib >> 12));
                br = xa_clp(2 * cc + ba + ((r->fr * 22938 >> 15) * ib >> 12));
                bl = (bl + br) * 3 >> 3;                /* (x .75, the mean of its two sides) */
                bl = bl * gb >> 15;
            }
            r->p1 += r->bi;
            {
                uint32_t j2 = (t0 + ((f0 + rt * (i + 1u)) >> 16)) >> 12 & 2u ? 2u : 1u;   /* (the others an octave up
                                                         * every other 8th) */
                r->p2 += (uint32_t)(umul64(r->bi, 64225u) >> 16) * j2;   /* (.98) */
                r->p3 += (uint32_t)(umul64(r->bi, 66847u) >> 16) * j2;   /* (1.02) */
            }
#ifdef XA_DBG
            if (xa_dbg & 512u) c.du = XQ;               /* (tests: no sidechain, as the reference's voices alone) */
#endif
            v = pr + ((ld + bl) * c.du >> 13);
            o[i] = v + (v >> 1) + (v >> 4);             /* (Q13 to Q15 x .39: the reference at its peak 3.6, + 3 dB) */
            for (j = 0; j < 9u; j++) pc[j] += d[j];
        }
        r->A = r->A + len < (1u << 24) ? r->A + len : 1u << 24;
        r->B = r->B + len < (1u << 24) ? r->B + len : 1u << 24;
        r->C = r->C + len < (1u << 24) ? r->C + len : 1u << 24;
        r->F = r->F + len < (1u << 24) ? r->F + len : 1u << 24;
    }
}

/* ---- REF01 (the owner's first, 127 BPM): its arp '6DIK6DIL6DIK4BGI29EG29EG29EG4BGI' (two saws, one detuned +-0.5 %
 * left and right) and its three echoes 3 8ths apart, its bass 'IILLBBEG' (an octave up detuned, its pump), the hat
 * random^4, the kick sin(6 cbrt(r)), the glitch snare (t sin(t >> 2) & 32), clamped; all of the song's place (r: a
 * 16th 8192), no state but the notes' cached phases: a chop renders it again exactly */
static const uint8_t XA_R1A[32] = {6, 13, 18, 20, 6, 13, 18, 21, 6, 13, 18, 20, 4, 11, 16, 18, 2, 9, 14, 16, 2, 9, 14, 16, 2, 9, 14, 16, 4, 11, 16, 18};
static const uint8_t XA_R1E[4] = {128, 64, 43, 32};   /* (the echoes: / 1 2 3 4, Q7) */
static const uint8_t XA_R1B[8] = {18, 18, 21, 21, 11, 11, 14, 16};
static int32_t xa_saw(uint32_t ph) { return (int32_t)(ph >> 20) - 2048; }   /* (t f % 64 - 32: Q13 of the formula's 128) */
static __attribute__((noinline)) void xa_r01(xa_in_t *s, int32_t *o, uint32_t n, uint32_t rt)
{
    xa_r1_t *q = &s->u.r1;
    uint32_t i, k, t0 = s->t, f0 = s->tf;
    int32_t gk = s->vg[0], gs = s->vg[1], gh = s->vg[2], gb = s->vg[3], gl = s->vg[4];
    for (i = 0; i < n; i++) {
        uint32_t fr = f0 + rt * (i + 1u), ti = t0 + (fr >> 16), r = (ti * 2u + (fr >> 15 & 1u)) & 0xFFFFFu, rf = ti * 2u, x = s->x + i;
        uint32_t rq = (r << 8 | (fr >> 7 & 255u)) & 0xFFFFFFFu;   /* (r, Q8) */
        int32_t L = 0, R = 0, b, a1, a2, w;
        for (k = 0; k < 4u && gl; k++) {               /* (w(r) + w(r - d) / 2 + w(r - 2 d) / 3 + w(r - 3 d) / 4) */
            uint32_t rr = (r - k * 24576u) & 0xFFFFFu, nt, am;
            int32_t e1, eL, eR;
            if (rf <= k * 24576u) break;
            nt = XA_R1A[(rr >> 14) & 31u] + 1u;
            if (q->an[k] != nt) {
                uint32_t f = (uint32_t)(umul64(xa_oct(15046994u, (int32_t)nt - 1 + s->tr), (uint32_t)s->ratio) >> 16);
                q->an[k] = nt; q->ai[k][0] = f;
                q->ai[k][1] = (uint32_t)(umul64(f, 65210u) >> 16);   /* (/ 1.005) */
                q->ai[k][2] = (uint32_t)(umul64(f, 65865u) >> 16);   /* (/ .995) */
            }
            am = (rr & 16383u) << 1;                    /* (1 - r / l % 1 [.75, 1][1 & r >> 19]) */
            am = 32768u - (rr >> 19 & 1u ? am : am * 3u >> 2);
            e1 = xa_saw(x * q->ai[k][0]); eL = xa_saw(x * q->ai[k][1]); eR = xa_saw(x * q->ai[k][2]);
            w = (int32_t)((am * 21845u >> 15) * XA_R1E[k] >> 7);   /* (/ 1.5, / (k + 1)) */
            L += (e1 + eL) * w >> 15; R += (e1 + eR) * w >> 15;
        }
        L = L * gl >> 15; R = R * gl >> 15;
        if (gb) {                                       /* (- (b(8) + b(4 / j)) (r / l % 2) (1 - r % u / 1E4)) */
            uint32_t nt = XA_R1B[(r >> 16) & 7u] + 1u;
            int32_t am = (int32_t)((r & 32767u) * (32768u - ((r & 8191u) * 3355u >> 10)) >> 15), b8;
            if (q->bn != nt) {
                uint32_t f = (uint32_t)(umul64(xa_oct(15046994u, (int32_t)nt - 1 + s->tr), (uint32_t)s->ratio) >> 16);
                q->bn = nt; q->bi[0] = f >> 3;
                q->bi[1] = (uint32_t)(umul64(f, 65864u) >> 18);   /* (j / 4: 1.005, .995) */
                q->bi[2] = (uint32_t)(umul64(f, 65208u) >> 18);
            }
            b8 = xa_saw(x * q->bi[0]);
            a1 = (b8 + xa_saw(x * q->bi[1])) * am >> 14; a2 = (b8 + xa_saw(x * q->bi[2])) * am >> 14;
            L -= a1 * gb >> 15; R -= a2 * gb >> 15;
        }
        b = 0;
        if (gh && !((s->var & 3u) == 3u && (r & 8192u))) {   /* ((48 random - 24) (1 - r / u % 1)^4; a play's
                                                         * family: on the 8ths only) */
            int32_t e = (int32_t)(8192u - (r & 8191u)) << 2;
            e = e * e >> 15; e = e * e >> 15;
            b += ((((int32_t)(xa_noise(x) >> 16) * 3 >> 3) - 1536 * 8) >> 3) * e >> 15;
            b = b * gh >> 15;
        }
        if (gk && !(r & 16384u)) {                      /* (100 sin(6 cbrt(r % l)) (1 - r / l % 1)) */
            uint32_t rr = rq & 0x3FFFFFu, cb;
            if (rr < (64u << 8)) { uint32_t i2 = rr >> 8; cb = XA_CBRS[i2] + ((XA_CBRS[i2 + 1u] - XA_CBRS[i2]) * (rr & 255u) >> 8); }
            else { uint32_t i2 = rr >> 14; cb = XA_CBRT[i2] + ((XA_CBRT[i2 + 1u] - XA_CBRT[i2]) * (rr >> 6 & 255u) >> 8); }
            b += ((sine_i(cb * 16020890u) * 6400 >> 15) * (int32_t)(16384u - (r & 16383u)) >> 14) * gk >> 15;
        }
        if (gs && (r & 32768u)) {                       /* (((t sin(t >> 2) & 32) - 16) (1 - r / l / 2 % 1)^2) */
            int32_t p = (int32_t)(mul64((int32_t)x, sine_i((x >> 2) * 683565276u)) >> 15), e = (int32_t)(32768u - (r & 32767u));
            e = e * e >> 15;
            b += ((((p & 32) - 16) * 64) * e >> 15) * gs >> 15;
        }
        L = clamp((L + b) * 18725 >> 15, -XQ, XQ);      /* (/ 1.75, the clamp at +-128) */
        R = clamp((R + b) * 18725 >> 15, -XQ, XQ);
        o[i] = (L + R) * 15 >> 3;                       /* (their mean, Q13 to Q15 x .94) */
    }
}


/* ---- REF02 ("non-existence" by troubleshoot, 120 BPM): its melody (melArr, the crushed saw, its own three echoes, its
 * resonant low pass), its chords (two sine and seven saw chords of three notes, detuned), its bass (two saws through a
 * low pass swept at 1 kHz), its kick (tan(sin), 1000 Hz down), hat (six squares and noise, band pass and shelf), snare
 * (noise through its low pass and a falling tone), the sidechain on the odd 8ths, each part's tanh and EQ, atan over it
 * all. Its feedback delays (12 lines of up to 27648 samples) are not kept: the melody's are its echoes again, each tap
 * of the two combs a note of the melody later and softer (the comb's impulse response); the chords' and the bass's are
 * each oscillator's steady gain through them (a comb on a held note: a gain of its frequency) */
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
static const uint8_t XA_R2N[7] = {7, 8, 12, 15, 17, 19, 22};   /* the melody's notes */
static const uint8_t XA_R2M[8] = {2, 3, 2, 4, 2, 5, 2, 6};      /* melArr's odd steps: 12 15 12 17 12 19 12 22 */
typedef struct {
    uint32_t k, s;                                      /* the kick's and the snare's phases */
    uint32_t Ki, Hi, Sn;                                /* ages (samples) */
    int32_t m1, m2, c1, c2, b1, b2, h1, h2, h3, s1, s2, r[6];   /* the filters (Q13; r: the parts' EQs, Q6 units) */
    uint32_t q6[6];
    uint32_t ckey, ci[27];                              /* the chord's notes (+ 1), its oscillators' phases a sample */
    int32_t cw[27];                                     /* .. their weights (x 3 or 4, x .025, the combs' gain; Q15) */
    uint32_t bkey, bi[2];                               /* the bass's note (+ 1), its two saws */
    int32_t bw[2], bf[2];                               /* .. their weights, their fundamentals' (Q13) */
    uint8_t ev, init, rsv[2];
} xa_r2_t;
/* a held tone through ref02's part: |1 + H| (the dry and the wet, its two combs of feedback g, D1 then D2 samples, H = 1
 * / ((1 - g e^-jwD1) (1 - g e^-jwD2))), the two pans' mean: of the note, tabled (tools: scratchpad a7v2; a chop's pitch
 * not in it) */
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
static void xa_r2chord(xa_in_t *s, xa_r2_t *q, uint32_t r1, uint32_t r3)
{
    uint32_t k, b;
    q->ckey = r1 << 8 | r3 | 1u << 16 | (uint32_t)(uint8_t)s->tr << 20;
    for (k = 0; k < 9u; k++)
        for (b = 0; b < 3u; b++) {
            uint32_t n = b == 0u ? r1 : b == 1u ? 0u : r3, inc = (uint32_t)(umul64(xa_oct(XA_R2C[k][b], (int32_t)n + s->tr), (uint32_t)s->ratio) >> 16);
            int32_t w = (b ? 4 : 3) * (k < 2u ? 2 : 1) * 819;   /* (x 3 or 4, the sine chords x 2, x .025: Q15) */
            q->ci[k * 3u + b] = inc;
            q->cw[k * 3u + b] = w * (k < 2u ? XA_R2G[k * 3u + b][clamp((int32_t)n + s->tr, 0, 12)] : 11726) >> 12;   /* ((ch + wet) .5: a sine its own
                                                         * gain through the combs, a saw's harmonics their mean, 2.86) */
        }
}
static __attribute__((noinline)) void xa_r02(xa_in_t *s, int32_t *o, uint32_t n, uint32_t rt)
{
    xa_r2_t *q = (xa_r2_t *)(void *)s->u.w;
    uint32_t i, j, t0 = s->t, f0 = s->tf;
    int32_t gk = s->vg[0], gs = s->vg[1], gh = s->vg[2], gb = s->vg[3], gl = s->vg[4], gp = s->vg[5];
    if (!q->init) { q->Ki = q->Hi = q->Sn = 1u << 24; q->init = 1; }
    for (i = 0; i < n; ) {
        uint32_t fr = f0 + rt * (i + 1u), ti = t0 + (fr >> 16), Tq = ti << 3 | (fr >> 13 & 7u), e = i + 16u < n ? i + 16u : n, len;
        int32_t A[7], mi[7], ka, kc0, kc1, kn, sa, st, sc0, sc1, he0, he1, d;
        uint32_t T = Tq >> 16;
        /* the triggers ('1010' the kick on the beats, '1010' x 2 the hat on the 8ths, '0010' the snare), by the 16th */
        {
            uint32_t S16 = ti >> 12, K = !(T & 1u), H = !(S16 & 1u), Sn = (T & 3u) == 2u, ev = K | H << 1 | Sn << 2;
            if (K > (q->ev & 1u)) q->Ki = 0;
            if (H > (q->ev >> 1 & 1u)) q->Hi = 0;
            if (Sn > (q->ev >> 2 & 1u)) q->Sn = 0;
            q->ev = (uint8_t)ev;
        }
        {                                               /* (the segment: to the next 16th, 16 samples at most) */
            uint32_t dd = (((ti >> 12) + 1u) << 12) - ti, tb = rt ? (((dd << 16) - (fr & 0xFFFFu)) + rt - 1u) / rt + i : n;
            if (tb > i && tb < e) e = tb;
        }
        len = e - i;
        /* the chords' and the bass's notes: [7 8][1 & T / 16] [3 3 5 7][3 & T / 4], [12 8][1 & T / 16] */
        {
            uint32_t r1 = (T >> 4 & 1u) ? 8u : 7u, r3 = "\3\3\5\7"[(T >> 2) & 3u], bn = (T >> 4 & 1u) ? 8u : 12u;
            if (q->ckey != (r1 << 8 | r3 | 1u << 16 | (uint32_t)(uint8_t)s->tr << 20)) xa_r2chord(s, q, r1, r3);
            if (q->bkey != ((bn + 1u) | (uint32_t)(uint8_t)s->tr << 8)) {
                uint32_t inc0 = (uint32_t)(umul64(xa_oct(1596226u, (int32_t)bn + s->tr), (uint32_t)s->ratio) >> 16), b;
                q->bkey = (bn + 1u) | (uint32_t)(uint8_t)s->tr << 8;
                q->bi[0] = inc0; q->bi[1] = (uint32_t)(umul64(inc0, 131200u) >> 16);   /* (/ 2048, / 1023.4) */
                for (b = 0; b < 2u; b++)                /* (/ 4, (ba + wet) .5: the harmonics their mean gain, 2.19, its
                                                         * fundamental its own) */
                    q->bf[b] = 2048 * (XA_R2GB[b][clamp((int32_t)bn + s->tr, 0, 14)] - 8954) >> 12;
                q->bw[0] = q->bw[1] = 2048 * 8954 >> 12;
            }
        }
        /* the melody: each note's amplitude, its echoes (1, .6 at 1.5 8ths, .5 at 3, .4 at 6) and the combs' taps (the two
         * pans' delays' mean: .75^(i + j) at i 6528 + j 26112 samples, i < 5, j < 4), sqrt(1 - T % 1) each */
        for (j = 0; j < 7u; j++) A[j] = 0;
        if (gl) {
            static const uint32_t EQ[4] = {0, 98304, 196608, 393216};
            static const uint16_t EW[4] = {39322, 23593, 19661, 15729};   /* (1 .6 .5 .4, x 1.2: .7 dry + .5 wet, Q15) */
            uint32_t D1 = (uint32_t)(umul64(rt, 47984u) >> 16), D2 = (uint32_t)(umul64(rt, 191930u) >> 16), a, b, k;
            for (k = 0; k < 4u; k++)
                for (a = 0; a < 5u; a++)
                    for (b = 0; b < 4u; b++) {
                        uint32_t dq = EQ[k] + a * D1 + b * D2, Tp, ix, p, sq;
                        int32_t w = EW[k];
                        if (dq >= Tq) continue;
                        if (a | b) { uint32_t m = a + b; w = (w * 5 / 12) * (int32_t)XA_R2P[m] >> 15; }   /* (.5 / 1.2 .75^(a + b)) */
                        Tp = Tq - dq; ix = (Tp >> 16) & 15u;
                        p = ix & 1u ? XA_R2M[ix >> 1] : (Tp >> 20 & 1u);
                        sq = (65535u - (Tp & 0xFFFFu)) >> 10;
                        A[p] += w * (int32_t)(XA_SQRT[sq] + ((XA_SQRT[sq + 1u < 65u ? sq + 1u : 64u] - XA_SQRT[sq]) * (int32_t)((65535u - (Tp & 0xFFFFu)) & 1023u) >> 10)) >> 15;
                    }
        }
        /* the drums' envelopes, at the segment's two ends */
        {
            uint32_t a0 = q->Ki, a1 = q->Ki + len;
            int32_t x0 = XE(a0, 60.0), x1 = XE(a1, 60.0), y0 = XE(a0, 25.0), y1 = XE(a1, 25.0);
            x0 = x0 * x0 >> 15; x0 = (x0 * x0 >> 15) * x0 >> 15; x1 = x1 * x1 >> 15; x1 = (x1 * x1 >> 15) * x1 >> 15;
            kc0 = (int32_t)((uint32_t)(1000 * x0 + 70 * (y0 * y0 >> 15)) >> 7) + 50 * 256;   /* (Hz, Q8) */
            kc1 = (int32_t)((uint32_t)(1000 * x1 + 70 * (y1 * y1 >> 15)) >> 7) + 50 * 256;
            x0 = XE(a0, 5.0); ka = (x0 * x0 >> 15) * 55706 >> 15;   /* (1.7 e(Ki, 5, 2)) */
            x0 = XE(a0, 6.0); kn = (x0 * x0 >> 15) * 4915 >> 15;    /* (.15 e(Ki, 6, 2)) */
            a0 = q->Sn; a1 = q->Sn + len;
            x0 = XE(a0, 50.0); x1 = XE(a1, 50.0); y0 = XE(a0, 25.0); y1 = XE(a1, 25.0);
            x0 = x0 * x0 >> 15; x0 = (x0 * x0 >> 15) * x0 >> 15; x1 = x1 * x1 >> 15; x1 = (x1 * x1 >> 15) * x1 >> 15;
            sc0 = (int32_t)((uint32_t)(2500 * x0 + 100 * (y0 * y0 >> 15)) >> 7) + 150 * 256;
            sc1 = (int32_t)((uint32_t)(2500 * x1 + 100 * (y1 * y1 >> 15)) >> 7) + 150 * 256;
            {
                int32_t e30 = XE(a0, 30.0), e3 = XE(a0, 3.0), m = a0 >= FS / 15u ? 32768 : (int32_t)(a0 * 15u * 32768u / FS);
                e30 = e30 * e30 >> 15; e30 = e30 * e30 >> 15;
                e3 = (e3 * e3 >> 15) * xa_sqrt15(xa_sqrt15(e3)) >> 15;   /* (^2.25) */
                m = m * xa_sqrt15(m) >> 15;
                sa = (e30 >> 1) + (e3 * m >> 15);
                x0 = XE(a0, 5.0); st = x0 * x0 >> 15;
            }
            x0 = XE(q->Hi, 6.0); x1 = XE(q->Hi, 8.0);
            he0 = (x0 * x0 >> 15) * (x1 * x1 >> 15) >> 15;   /* (e(Hi, 6, 2) e(Hi, 8, 2)) */
            x0 = XE(q->Hi + len, 6.0); x1 = XE(q->Hi + len, 8.0);
            he1 = (x0 * x0 >> 15) * (x1 * x1 >> 15) >> 15;
        }
        for (j = 0; j < 7u; j++) if (A[j]) mi[j] = (int32_t)(umul64(xa_oct(12769805u, (int32_t)XA_R2N[j] + s->tr), (uint32_t)s->ratio) >> 16);
        kc0 = (int32_t)(mul64(kc0, s->ratio) >> 16); kc1 = (int32_t)(mul64(kc1, s->ratio) >> 16);
        sc0 = (int32_t)(mul64(sc0, s->ratio) >> 16); sc1 = (int32_t)(mul64(sc1, s->ratio) >> 16);
        d = len == 16u ? 4 : 0;
        for (j = 0; i < e; i++, j++) {
            uint32_t x = s->x + i, Fq = ((s->t + ((f0 + rt * (i + 1u)) >> 16)) << 3 | ((f0 + rt * (i + 1u)) >> 13 & 7u)) & 0xFFFFu, k;
            int32_t ns = (int32_t)xa_noise(x) >> 18, mus = 0, dr = 0, v, sch, w, kc, sc, he;
            sch = (Tq >> 16) & 1u ? 32768 : (int32_t)(Fq * Fq >> 17);   /* ([T % 1, 1][1 & T])^2 */
#ifdef XA_DBG
            if (xa_dbg & 512u) sch = 32768;
#endif
            if (gl) {                                   /* (the melody: bsaw(melArr[15 & T], 16, 256), its filter) */
                int32_t me = 0, kk;
                for (k = 0; k < 7u; k++) if (A[k]) {
                    int32_t ph = (int32_t)(x * (uint32_t)mi[k] - 0x80000000u);
                    kk = (ph >> 16) * 8074 >> 10;
                    kk = (kk + ((kk >> 31) & 65535)) >> 16;   /* (trunc(saw / 17 128)) */
                    me += A[k] * (kk * 1088) >> 15;
                }
                q->m1 += 2867 * (me - q->m1 + (8466 * (q->m1 - q->m2) >> 12)) >> 12;   /* (f .7, q .4 + .5 / (1 - f)) */
                q->m2 += 2867 * (q->m1 - q->m2) >> 12;
                w = (q->m2 * 201 >> 14) * 9 >> 4;           /* (tanh(m2 .5 / 128 pi) 72: Q6; its argument under .05, tanh
                                                         * its slope) */
                w = xa_tanh(w * 3217 >> 10) >> 2;           /* (tanh((me .7 + wet .5) / 128 pi) 32: the weights in A) */
                w = (w * 25736 >> 14) >> 2;                 /* (x = tanh(x .5 / 128 pi) 32: its slope) */
                q->r[0] += 444 * (w - q->r[0]) >> 12; q->r[1] += 2170 * (w - q->r[1]) >> 12;
                w = w + ((q->r[1] + w - q->r[0]) * 18725 >> 15);
                mus += clamp(w + (w >> 2), -127 * 64, 128 * 64) * gl >> 15;
            }
            if (gp) {                                   /* (the chords: 27 tones, their filter, cho, its EQ) */
                int32_t ch = 0;
                for (k = 0; k < 27u; k++) {
                    uint32_t ph = x * q->ci[k];
                    int32_t wv = k < 6u ? sine_i(ph) >> 4 : ((int32_t)(ph - 0x80000000u) >> 19) * 8579 >> 13;   /* (sine / 4;
                                                         * atan(tan) / 3: (phase - .5) pi / 3, Q13) */
                    ch += wv * q->cw[k] >> 15;
                }
                q->c1 += 2675 * (ch - q->c1 + (6361 * (q->c1 - q->c2) >> 12)) >> 12;   /* (f .6 at 48 kHz, q) */
                q->c2 += 2675 * (q->c1 - q->c2) >> 12;
                w = q->c2 * 201 >> 14;                      /* (tanh(c2 .5 / 128 pi) 128: Q6, its slope) */
                w = xa_tanh(w * 25736 >> 14) >> 2;          /* (tanh(ch .5 / 128 pi) 32) */
                w = (w * 25736 >> 14) >> 2;
                q->r[2] += 444 * (w - q->r[2]) >> 12; q->r[3] += 2170 * (w - q->r[3]) >> 12;
                w = w + q->r[3] - q->r[2];
                mus += clamp(w + (w >> 2), -127 * 64, 128 * 64) * gp >> 15;
            }
            if (gb) {                                   /* (the bass: its filter swept 256 times an 8th) */
                uint32_t p0 = x * q->bi[0], p1 = x * q->bi[1];
                int32_t b = ((((int32_t)(p0 - 0x80000000u) >> 19) * q->bw[0] >> 13) + (((int32_t)(p1 - 0x80000000u) >> 19) * q->bw[1] >> 13)
                             - ((sine_i(p0) >> 2) * 2608 >> 13) * q->bf[0] / 8192 - ((sine_i(p1) >> 2) * 2608 >> 13) * q->bf[1] / 8192) * 8579 >> 13;
                int32_t f = (int32_t)((65535u - (((t0 + ((f0 + rt * (i + 1u)) >> 16)) & 31u) << 11 | ((f0 + rt * (i + 1u)) & 0xFFFFu) >> 5)) >> 4), z;   /* (1 - T 256 % 1, Q12) */
                f = (f * f >> 12) * 892 >> 12;          /* (^2 .2, at 44.1) */
                z = 1638 + (2867 * (4096 + f + (f * f >> 12) + ((f * f >> 12) * f >> 12)) >> 12);   /* (.4 + .7 / (1 - f)) */
                q->b1 += f * (b - q->b1 + (z * (q->b1 - q->b2) >> 12)) >> 12;
                q->b2 += f * (q->b1 - q->b2) >> 12;
                w = q->b2 * 201 >> 14;                      /* (tanh(b2 .5 / 128 pi) 128, its slope) */
                w = xa_tanh(w * 25736 >> 14) >> 2;          /* (tanh(ba .5 / 128 pi) 32) */
                w = (w * 25736 >> 14) >> 1;                 /* (x = tanh(x .5 / 128 pi) 64, its slope) */
                q->r[4] += 444 * (w - q->r[4]) >> 12; q->r[5] += 2170 * (w - q->r[5]) >> 12;
                w = w + ((w + (q->r[5] * 901 >> 13) - q->r[4]) << 1);
                mus += clamp(w + (w >> 2), -127 * 64, 128 * 64) * gb >> 15;
            }
            /* the drums (Q13 units) */
            kc = kc0 + ((kc1 - kc0) * (int32_t)j >> d) / (d ? 1 : (int32_t)len);
            sc = sc0 + ((sc1 - sc0) * (int32_t)j >> d) / (d ? 1 : (int32_t)len);
            he = he0 + ((he1 - he0) * (int32_t)j >> d) / (d ? 1 : (int32_t)len);
            if (gk && q->Ki < FS) {                     /* (tan(sin(2 pi k)) 1.7 e(Ki,5,2), its two sides' mean) */
                int32_t a = sine_i(q->k) >> 2, c = sine_i(q->k + 0x40000000u) >> 2, a2 = a * a >> 13, c2 = c * c >> 13;
                a = a + (a * a2 / 3 >> 13) + ((a * a2 >> 13) * a2 * 2 / 15 >> 13);   /* (tan: y + y^3 / 3 + 2 y^5 / 15) */
                c = c + (c * c2 / 3 >> 13) + ((c * c2 >> 13) * c2 * 2 / 15 >> 13);
                dr += (((a + c) >> 1) * ka >> 15) + ((ns >> 1) * kn >> 15);
                dr = dr * gk >> 15;
            }
            q->k += (uint32_t)(kc * 380 + (kc * 111 >> 8));
            for (v = -3, k = 0; k < 6u; k++) {          /* (the hat: (n T 2 & 1) - .5, exact) */
                static const uint16_t N2[6] = {1600, 1080, 1046, 740, 608, 410};
                uint32_t qq = q->q6[k] + N2[k];
                if ((qq & 0x7FFFFFFFu) >= 44100u) qq = (qq - 44100u) ^ 0x80000000u;
                q->q6[k] = qq; v += (int32_t)(qq >> 31);
            }
            if (gh) {
                v = (v * (XQ / 2) + (ns * 2731 >> 13)) * (he >> 2) >> 13;   /* (+ (2 random - 1) / 3, e(Hi,6,2)) */
                q->h1 += 2007 * (v - q->h1 + (3623 * (q->h1 - q->h2) >> 12)) >> 12;   /* (f 6880 pi / FS, q .1) */
                q->h2 += 2007 * (q->h1 - q->h2) >> 12;
                q->h3 += 5628 * (v - q->h3) >> 12;
                v = (v - q->h3 + ((q->h1 - q->h2) * 6554 >> 15)) * 3 >> 1;   /* (x 1.5, e(Hi,8,2) in he) */
                dr += (v * (sch >> 3) >> 12) * gh >> 15;
            }
            q->s1 += 892 * (ns - q->s1 + (1867 * (q->s1 - q->s2) >> 12)) >> 12;   /* (f .2, q .2) */
            q->s2 += 892 * (q->s1 - q->s2) >> 12;
            if (gs && q->Sn < FS) {
                int32_t a = (q->s1 - q->s2 + ((ns - q->s2) * 6554 >> 15)) * (sa >> 2) >> 13;
                a += ((sine_i(q->s) + sine_i(q->s + 0x40000000u)) >> 3) * st >> 15;   /* (sin and cos: their mean) */
                dr += (a * 2) * gs >> 15;
            }
            q->s += (uint32_t)(sc * 380 + (sc * 111 >> 8));
            /* out: atan((mel + chords + bass) sch + drums) */
            v = xa_atan((mus * (sch >> 3) >> 12) * 128 + dr);
            o[i] = v * 155 >> 6;                        /* (pi / 2 to 0.95 of the full scale) */
        }
        q->Ki = q->Ki + len < (1u << 24) ? q->Ki + len : 1u << 24;
        q->Hi = q->Hi + len < (1u << 24) ? q->Hi + len : 1u << 24;
        q->Sn = q->Sn + len < (1u << 24) ? q->Sn + len : 1u << 24;
    }
}
_Static_assert(sizeof(xa_r2_t) <= sizeof(((xa_in_t *)0)->u), "REF02's state in the voice");
typedef struct {
    void (*render)(xa_in_t *s, int32_t *o, uint32_t n, uint32_t rt);
    uint8_t bpm, bspan, trs;                            /* its tempo, +- what a play may move it, its keys (a mask of
                                                         * XA_TRS) */
} xa_song_t;
static const int8_t XA_TRS[8] = {0, 2, -2, 3, -3, 5, -5, 1};
static const xa_song_t XA_SONGS[XA_NS] = {
    {xa_r06, 87, 3, 0x1Fu},                             /* REF06: 84 .. 90, its key 0 +-2 +-3 */
    {xa_r01, 127, 4, 0x07u},                            /* REF01: 123 .. 131, 0 +-2 */
    {xa_r02, 120, 4, 0x07u},                            /* REF02: 116 .. 124, 0 +-2 */
};
/* a play's safe variation (its sid): its key, its tempo, its pattern of the song's family */
static void xa_mut(xa_in_t *s)
{
    const xa_song_t *g = &XA_SONGS[s->gen % XA_NS];
    uint32_t h = xa_h(s->sid ^ 0x51ED27u), k, c = 0;
    for (k = 0; k < 8u; k++) c += g->trs >> k & 1u;     /* (its keys, each as likely) */
    for (k = 0, c = h % (c ? c : 1u) + 1u; k < 8u && c; k++) c -= g->trs >> k & 1u;
    s->tr = XA_TRS[k ? k - 1u : 0u];
    s->bpm = (uint8_t)((int32_t)g->bpm + (int32_t)((h >> 8) % (2u * g->bspan + 1u)) - (int32_t)g->bspan);
    s->var = (uint8_t)(h >> 16);
#ifdef XA_DBG
    if (xa_dbg & 256u) { s->tr = 0; s->bpm = g->bpm; s->var = 0; }
#endif
}
/* the radio's or a chop's song moved on: a new play past the last bar */
static void xa_song(xa_in_t *s)
{
    while (s->t >> 16 >= s->f.bars && s->f.bars) {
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
static const uint8_t XA_SMASK[10] = {0x34, 0x2F, 0x3F, 0x38, 0x36, 0x3F, 0x3C, 0x34, 0x00, 0x30};   /* (the voices a
                                                         * section plays: 0 kick 1 snare 2 hat 3 bass 4 lead 5 pad) */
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
            o[i] = xa.ready ? xa.nlp >> 1 : 0;
        }
    } else if (o) {
        int32_t lv = (s->f.fx == 1u || s->f.fx == 2u) && (s->t >> 16) < 2u ? (int32_t)((s->t >> 1) & 0xFFFFu) + ((s->t >> 16) ? 32768 : 0) : 65536;
        m = XA_SMASK[ty % 10u];
#ifdef XA_DBG
        if (xa_dbg & 128u) m = 0x3Fu;
        m &= ~xa_dbg;
#endif
        for (k = 0; k < 6u; k++) {                      /* (each voice to its section's: 6 ms) */
            int32_t d = ((m >> k & 1u) ? 32767 : 0) - s->vg[k];
            s->vg[k] = (int16_t)(s->vg[k] + (d > 4096 ? 4096 : d < -4096 ? -4096 : d));
        }
        XA_SONGS[s->gen % XA_NS].render(s, o, n, rt);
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
    uint32_t tr = (uint32_t)(t - trk) % NTRK, sl, nsl, k, slot, len, vi = xa_vi(t, v), wait = xa_in[vi].on && xa_in[vi].slot < 16u;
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
    for (k = 0; k < NVOICE; k++) {                      /* (choke: a chop renders its song whole, so one at a time, a
                                                         * mono sampler's: the one before out in ~1 ms) */
        xa_in_t *o = &xa_in[xa_vi(t, &t->v[k])];
        if (&t->v[k] != v && t->v[k].active && o->on && o->slot < 16u && !o->fade) { o->fade = 1; wait = 1; }
    }
    semi = clamp(semi + c->pitch, -36, 36);
    for (r = 65536; semi >= 12; semi -= 12) r *= 2;
    for (; semi < 0; semi += 12) r /= 2;
    r += (int32_t)(umul64((uint32_t)r, SR[semi]) >> 16);
    len = XA_LENT[(c->bl >> 3) & 3u];
    xa_at(s, c->bl & 7u, c->dial, c->sid, ((uint32_t)c->bar << 16 | (uint32_t)(c->sv & 15u) << 12) + len / nsl * sl, r);
    s->rem = len / nsl;
    s->slot = (uint8_t)slot;
    s->wait = (uint8_t)wait;                            /* (a block late: the one before out first, never two songs
                                                         * rendered for chops in one block) */
    s->lvl = (uint16_t)(c->level * 258u * v->vel / 127u);
}
/* a chop's n samples into out: in over its first 3 ms, out over 0.7 ms when it goes (GATE let go, its end, a choke) */
static void xa_chop(xa_in_t *s, int gate, int32_t *out, uint32_t n, const vmod_t *m)
{
    int32_t b[CTL];
    uint32_t i, tn = (uint32_t)(umul64(xa_rate(s->bpm, s->ratio), n) >> 16), x0 = s->x;
    if (!s->on || n > CTL) return;
    if (s->wait) { s->wait = 0; return; }
    if ((!gate || s->rem <= tn) && !s->fade) s->fade = 1;
    xa_run(s, b, n);
    s->rem = s->rem > tn ? s->rem - tn : 0u;
    for (i = 0; i < n; i++) {
        int32_t g = s->fade ? 32767 * (int32_t)(n - i) / (int32_t)n : x0 + i < 128u ? (int32_t)(x0 + i) << 8 : 32767;   /* (in over
                                                         * 3 ms: a song's DC, its bass's, no click) */
        out[i] += voice_amp(mulq15(mulq15(b[i], (int32_t)s->lvl), g), m, i);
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
    if (xa.ghv == vi) { xa_chop(&xa_gh, 0, out, n, m); if (!xa_gh.on) xa.ghv = 0; }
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
/* ---- the main loop's (engines.c math_poll_ws): the station tuned, the CHOP page */
static __attribute__((noinline)) void xa_poll(gq_work_t *w)
{
    uint32_t tr, k, f = 0xFFu;
    for (tr = 0; tr < NTRK; tr++) if (trk[tr].eng_req == ENGI_ALIEN && trk[tr].engine == ENGI_ALIEN) { f = tr; break; }
    if (f == 0xFFu) { xa.tr = 0xFFu; return; }
    (void)w;
    xa.ready = 1;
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
    {"ALIEN", {0, 1, 1, 1, 1, 0, 0, 110}, {0, 0, 127, 10}, 0, TAG(FX), FX(0, 0, 40, 45)},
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
