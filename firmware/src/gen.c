/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Juan Ignacio Antonucci (Juan Jiant)
 * JIANT (0.6.91) the song generator, second version: HOME + SELECT opens GEN, a screen of three pages (GENRE SEED
 * ENERGY FORM; DRUMS BASS CHORDS ARP; LEAD COMPLEX SWING HUMAN), OCT+ makes the piece, HOME (or OCT-) is done. Included by
 * ui_input.c after song_dice.c (whose helpers it shares: the roles, dhold, euclid, dname_has, dlevel ..).
 *
 * The piece is deterministic: a seed and the knobs make the same piece every time (the same settings and OCT+ again
 * throw a new seed). Each part (drums, bass, chords, arp, lead, sounds, form) draws from its own stream, so turning
 * one part's knob leaves the others as they were. What the tables know (gen_tables.c): the genre's tempo, modes and
 * progressions, its drums as a map of priorities (a hit where the level clears the density: ghosts go first, anchors
 * last), its bass as one of ~50 archetypes written against the kick, its sounds as recipes a role, its kit, HUMAN by
 * how human the genre is, the snare laid back where the genre does. FORM: a loop, parts (A B A C in ARRANGE, as
 * 0.6.81), or a club song (intro, build with a filter opening and a roll, drop, break). UNDO (GLO + G4) brings back
 * what was there. (V10.6m) The club song a plan of rows (gen_parts: a drum intro, grooves, a break, a four-bar build
 * with a roll, a riser and the master's high-pass, the drop's crash, an outro), each row's scene its layers (three
 * melodic at most), the fills at the phrases' ends only (a row's, not every loop's).
 * (0.8.3) Composed, not thrown: the key a mode of seven written to the SCALE page (QUANT SNAP) and the chord track's
 * CHORD page set to the piece's chords, so the keys play along in key; the harmony a plan of chords over the loop
 * (gplan: the genre's progression as degrees of the mode, a mode that would turn a chord diminished taking another;
 * the minor key's dominant raised at its cadence, jazz's turnaround, secondary dominants and mixture where the genre
 * colours, each a chord's alterations off the mode); every part reads the plan: the bass the chord's root at each change
 * and its own third, fifth, seventh, approaches that resolve; the chords voiced voice by voice (gvoice: common tones
 * held, the least motion, close, spread or rootless by the genre, no mud below G3); the arp the voiced chord; the lead
 * composed (gen_lead: a motif developed by a phrase template, chord tones on the beats, steps, a leap turned back, a
 * cadence on a stable degree, the borrowed chords' tones followed). The sections relate: B on the predominant, the pop
 * genres' last section a whole step up (a real modulation, its SCALE page stored with it). Every pitched note is in the
 * key but the rules' chromaticism (tests/gen_test.c measures it).
 * (0.9.9-gen1) A piece from a clean base (gen_clean: NEW PROJECT's state, nothing of the piece before); each role's sound
 * its genre's archetype in the engine's real parameters (gen_tables.c RECIPE, packed), a pattern grammar a genre over
 * the maps and archetypes (GGRAM: the bass's accents, slides and octaves, DRUM-X GLUE, hat rolls, MUTATE). */

#include "gen_tables.c"

/* ------------------------------------------------------------------------------------------- the settings --- */
/* (v1.4.2: GEN's screen gone, ALIEN WRITE the songs) what the parts' writers read: SEQ + SELECT's, TRACK GEN's, the
 * scenes' GEN, ALIEN WRITE's sounds */
static struct {
    uint8_t genre;                                      /* 0 RANDOM, 1 + the genre */
    uint16_t seed;                                      /* 0..9999 */
    uint8_t energy;                                     /* 0..100 */
    uint8_t amt[GP_N];                                  /* 0 OFF .. 100, GA_AUTO the genre's */
    uint8_t complex, swing, human;                      /* 0..100 (swing: GA_AUTO the genre's) */
} gp = {0, 1, 50, {GA_AUTO, GA_AUTO, GA_AUTO, GA_AUTO, GA_AUTO}, 50, GA_AUTO, 30};
static uint8_t al_wr_gi;                                /* (v1.4.2) the genre of ALIEN WRITE's last song (+1; 0 none): the
                                                         * scenes' GEN (gen_track.c sc_gen) */
#ifdef FELUCCA_WEB_EDITOR
/* (v1.1b2, web only: felucca_web.c web_gen_cmd 5 and 6) a salt for the parts' streams (gseed: every one but the key's,
 * the plan's, the form's and the mix's, GS_PICK GS_PLAN GS_FORM GS_MIX, so the key, the progression, the rows and the
 * tempo stay), only while the section web_gs_sec being made is web_gen_ssec (0xFF: every one); 0 none (the device's
 * pieces as ever) */
static uint32_t web_gen_salt;
static uint8_t web_gen_ssec = 0xFFu, web_gs_sec;
#endif

/* the generator's own random numbers: a stream a part, from the seed */
static uint32_t gq = 1;
static uint32_t gr(void) { gq ^= gq << 13; gq ^= gq >> 17; gq ^= gq << 5; return gq; }
enum { GS_PICK, GS_DRUMS, GS_BASS, GS_CHORDS, GS_ARP, GS_LEAD, GS_SOUND, GS_FORM, GS_MIX, GS_TEX, GS_PLAN, GS_GRAM, GS_RICH };
static uint32_t gseed_mix(uint32_t part);
static void gseed(uint32_t part)
{
    gq = ((uint32_t)gp.seed + 1u) * 2654435761u ^ (part + 1u) * 0x9E3779B9u ^ 0x6D2B79F5u ^
         gseed_mix(part);                               /* (0.8.3: a genre's own motifs, figures and drums; V10.6z10: a
                                                         * section's bass, chords and arp their own variation) */
#ifdef FELUCCA_WEB_EDITOR
    if (web_gen_salt && part != GS_PICK && part != GS_PLAN && part != GS_FORM && part != GS_MIX &&
        (web_gen_ssec == 0xFFu || web_gen_ssec == web_gs_sec))
        gq ^= web_gen_salt * 0x9E3779B1u ^ 0x5BD1E995u;
#endif
    if (!gq) gq = 1;
    gr(); gr(); gr();
}
static int32_t grr(int32_t lo, int32_t hi) { return hi <= lo ? lo : lo + (int32_t)(gr() % (uint32_t)(hi - lo + 1)); }
static int gch(uint32_t pct) { return gr() % 100u < pct; }
static uint32_t gpickw(const uint8_t *w, uint32_t n)    /* an index by its weight */
{
    uint32_t i, s = 0, r;
    for (i = 0; i < n; i++) s += w[i];
    if (!s) return 0;
    r = gr() % s;
    for (i = 0; i < n; i++) { if (r < w[i]) return i; r -= w[i]; }
    return n - 1u;
}

/* ------------------------------------------------------------------------------------------------ the piece --- */
/* (0.8.3) a chord of the plan: its first step, its steps, its root's degree in the mode, its quality (QSTACK) and how
 * its root, third, fifth and seventh move off the mode (bit pairs 0 2 4 6: 1 a semitone up, 2 down; 0 the mode's) */
typedef struct { uint8_t at, len, deg, q, alt; } gch_t;
#define GCH_N 8u
static struct {                                         /* (V10.6z10: the fields read most first, the arrays last: shorter
                                                         * code, ~70 B) */
    const ggenre_t *g;
    uint32_t gi;
    uint32_t len, cst;                                  /* the loop, a chord's steps */
    uint32_t amt[GP_N], energy, complex, human, swing;
    uint32_t fm6, ba, vm;
    uint8_t role[NTRK], act[RL_N], trk_of[RL_N];
    int16_t root, scale;                                /* the key, as the SCALE page has it (always a mode of seven) */
    uint8_t sc[7];                                      /* (0.8.3) the mode: its degrees' semitones over the tonic */
    uint8_t pal, hx;                                    /* the lead's degrees (bit d: degree d of the mode), the harmony */
    uint8_t pdeg[4], pq[4], pn;                         /* the progression as chosen: degrees, qualities with their colour */
    uint8_t nch;                                        /* the plan's chords (ch) */
    uint8_t mutant;                                     /* (0.6.95) RANDOM: a hybrid of two or three genres */
    uint8_t song;                                       /* (V10.6m) a FORM's piece being made: 1 PARTS / ARC, 2 the plan */
    uint8_t riff;                                       /* (V10.6p) LD_RIFF's riff (BASS_ARCH's BA_RF1 ..; gen_pick) */
    uint8_t sec;                                        /* (V10.6z10) the section being made (gen_parts; A 0) */
    int8_t reg;                                         /* (V10.6z10) its register: the arp's and the lead's windows moved */
    uint32_t drum_fill;                                 /* the fill forced (V10.6m: the fill section's, gen_parts) */
    uint32_t nvo, navo;                                 /* the chord track's and the arp's last voicings' notes (vo, avo) */
    uint64_t kick;                                      /* the kick's steps (bit i; the bass reads them) */
    gch_t ch[GCH_N];                                    /* the plan: the chords over the loop */
    int32_t vo[4];                                      /* the chord track's last voicing */
    int32_t avo[4];                                     /* the arp's */
} gs;
static __attribute__((noinline)) uint32_t gkick(uint32_t i) { return (uint32_t)(gs.kick >> (i & 63u)) & 1u; }
#define GKICK(i) gkick(i)
static __attribute__((noinline)) void gkick_of(const track_t *t, uint32_t len)   /* (gs.kick from a kit's steps) */
{
    uint32_t i;
    for (i = 0; i < len; i++) gs.kick |= (uint64_t)(t->step[i].time == ST_NOTE && (t->step[i].hit & 1u)) << i;
}
/* (v1.2b1) a random genre as v1.1 drew it (r over its 27): a retired one's draw the kept genre before it; its place now */
#ifndef VIS_GENRES                                      /* (v14i: VIS retired, its recipe out; GEN's genres by v1.1's places
                                                         * stay: vis_recipe.c's two, the same) */
#define VIS_GONE (1u << 14 | 1u << 15 | 1u << 16 | 1u << 18 | 1u << 20 | 1u << 22 | 1u << 25)
#define VIS_GENRES 27u
#endif
static __attribute__((noinline)) uint32_t gi_pick(uint32_t r)
{
    uint32_t o = r % VIS_GENRES, n = 0, k;
    while (VIS_GONE >> o & 1u) o = (o + VIS_GENRES - 1u) % VIS_GENRES;
    for (k = 0; k < o; k++) n += !(VIS_GONE >> k & 1u);
    return n;
}
/* (v1.2b1) genre g's place as v1.1 had it (GEN's retired genres' kept, vis_recipe.c VIS_GONE): its streams' seeds and
 * HOME > VIS's stored genre by it, every remaining genre's pieces as before */
static __attribute__((noinline)) uint32_t gi_v11(uint32_t g)
{
    for (uint32_t k = 0; k < VIS_GENRES; k++) g += (VIS_GONE >> k & 1u) && g >= k;
    return g;
}
static uint32_t gseed_mix(uint32_t part)
{
    return part == GS_PICK ? 0u : (gi_v11(gs.gi) + 1u) * 0x85EBCA6Bu ^ (part - GS_BASS < 3u ? gs.sec * 0x2545F491u : 0u);
}
static ggenre_t gmut;                                   /* (0.6.95) the genre as this throw plays it (its neighbours' parts) */
static char gmut_name[20];
#define GGR (gs.gi < NGENRE ? (uint32_t)GGRAM[gs.gi] : 0u)       /* (0.9.9-gen1) this piece's grammar */

static void gclear(step_t *s) { memset(s, 0, sizeof *s); s->time = ST_REST; }
static __attribute__((noinline)) void gclear_all(track_t *t) { uint32_t i; for (i = 0; i < NSTEP; i++) gclear(&t->step[i]); }

/* (gen5) the club's four on the floor (HOUSE DEEP HOUSE TECH HOUSE, V10.6n: MINIMAL TECHNO's map, the first four): the
 * kick in front, the parts the records give it (no arp, no texture), the stabs' figures off the records */
static int gclub(void) { return gs.g->drum <= DM_TECHNO; }

static void gnote(step_t *s, const int32_t *n, uint32_t cnt, int32_t vel, uint32_t flags)
{
    uint32_t j;
    int32_t top = 0;
    s->n = (uint8_t)cnt;
    for (j = 0; j < 4u; j++) {
        s->note[j] = (uint8_t)(j < cnt ? clamp(n[j], 0, 127) : 0);
        if (j < cnt && n[j] > top) top = n[j];
    }
    s->time = ST_NOTE;
    s->flags = (uint8_t)(flags | (s->flags & SF_MFINE));   /* (0.9.1: MICRO's 64ths stay with its sixteenth) */
    if (top > 74) vel -= (top - 74) * 2 < 30 ? (top - 74) * 2 : 30;   /* (high notes measured: softer) */
    s->vel = (uint8_t)clamp(vel, 30, 127);
}

/* ---------------------------------------------------------------------------------- (0.8.3) the harmony --- */
/* the mode's degree d (any integer: 7 the octave) from the tonic at or above lo; its pitch class */
static int32_t gnd(int32_t lo, int32_t d)
{
    int32_t o = d >= 0 ? d / 7 : -((6 - d) / 7);
    return lo + ((gs.root - lo) % 12 + 12) % 12 + 12 * o + gs.sc[d - 7 * o];
}
static uint32_t gpc(int32_t d) { return (uint32_t)(gs.root + gs.sc[((d % 7) + 7) % 7]) % 12u; }
static int gminor(void) { return gs.sc[2] == 3u; }      /* the mode's third minor */
static int gin_mode(int32_t n)
{
    uint32_t pc = (uint32_t)(n - gs.root + 120) % 12u, d;
    for (d = 0; d < 7u; d++) if (gs.sc[d] == pc) return 1;
    return 0;
}
/* a chord's stack step s (0 its root, 2 its third, 4 its fifth ..) as a note from the tonic at or above lo, coloured */
static int32_t galt(const gch_t *c, int32_t s)
{
    uint32_t k = (uint32_t)(((s % 7) + 7) % 7), a;
    if (k & 1u) return 0;                               /* (its 2nd, 4th, 6th: the mode's) */
    a = (c->alt >> k) & 3u;
    return a == 1u ? 1 : a == 2u ? -1 : 0;
}
static int32_t gtone(const gch_t *c, int32_t s, int32_t lo) { return gnd(lo, c->deg + s) + galt(c, s); }
static int32_t giv(const gch_t *c, int32_t s) { return gtone(c, s, 12) - gtone(c, 0, 12); }   /* over its root */
/* its pitch classes as a line takes them: the stack, the root and the fifth, the third (not a suspension's) */
static uint32_t gpcm(const gch_t *c)
{
    uint32_t m = 0, j, q = c->q;
    for (j = 0; j < 4u && QSTACK[q][j] != 127; j++) m |= 1u << ((uint32_t)gtone(c, QSTACK[q][j], 12) % 12u);
    m |= 1u << ((uint32_t)gtone(c, 0, 12) % 12u) | 1u << ((uint32_t)gtone(c, 4, 12) % 12u);
    if (q != Q_SUS2 && q != Q_SUS4) m |= 1u << ((uint32_t)gtone(c, 2, 12) % 12u);
    return m;
}
static uint32_t gci(uint32_t step)                      /* the plan's chord at a step of any track's loop */
{
    uint32_t j = gs.nch ? gs.nch - 1u : 0u, s = gs.len ? step % gs.len : step;
    while (j && gs.ch[j].at > s) j--;
    return j;
}
static const gch_t *gchord(uint32_t step) { return &gs.ch[gci(step)]; }
static const gch_t *gchord_next(uint32_t step) { return &gs.ch[gs.nch ? (gci(step) + 1u) % gs.nch : 0u]; }
static int gchord_starts(uint32_t step) { return gs.len && gchord(step)->at == step % gs.len; }
static uint32_t gchord_pcs(uint32_t step) { return gpcm(gchord(step)); }
static uint32_t gchord_root_pc(uint32_t step) { return (uint32_t)gtone(gchord(step), 0, 12) % 12u; }
/* a chord's colour (F_MAJ F_DOM F_PAR F_FLAT) as moves of its tones off the mode; 0: not a chord this mode can take */
static int gcolour(gch_t *c, uint32_t f)
{
    static const uint8_t AEOL[7] = {0, 2, 3, 5, 7, 8, 10}, ION[7] = {0, 2, 4, 5, 7, 9, 11};
    int32_t have[4], want[4];
    uint32_t k;
    const uint8_t *P = 0;
    for (k = 0; k < 4u; k++) { uint32_t d = c->deg + 2u * k; have[k] = want[k] = gs.sc[d % 7u] + 12 * (int32_t)(d / 7u); }
    if (f == F_MAJ || f == F_DOM) {
        want[1] = have[0] + 4; want[2] = have[0] + 7;
        if (f == F_DOM) want[3] = have[0] + 10;
    } else if (f == F_PAR) P = gminor() ? ION : AEOL;   /* (the parallel mode: major's minor, minor's major) */
    else if (f == F_FLAT && have[0] != AEOL[c->deg]) P = AEOL;   /* (the flat side's: the mode's own when it has it) */
    for (k = 0; P && k < 4u; k++) { uint32_t d = c->deg + 2u * k; want[k] = P[d % 7u] + 12 * (int32_t)(d / 7u); }
    if (P && f == F_FLAT) { want[1] = want[0] + 4; want[2] = want[0] + 7; }
    c->alt = 0;
    for (k = 0; k < 4u; k++) {
        int32_t d = want[k] - have[k];
        if (d > 1 || d < -1) return 0;
        c->alt |= (uint8_t)((d > 0 ? 1u : d < 0 ? 2u : 0u) << (2u * k));
    }
    return 1;
}
static int gtriad_ok(const gch_t *c)                    /* major or minor (diminished: ii and vii in jazz and film, m7b5) */
{
    int32_t t3 = giv(c, 2), t5 = giv(c, 4);
    if (t5 == 7 && (t3 == 3 || t3 == 4)) return 1;
    return t5 == 6 && t3 == 3 && HXF(gs.hx) == HF_CINE && (c->deg == 1u || c->deg == 6u);
}
/* the quality as this degree of the mode takes it: a natural ninth only (never b9), no 11 over a major third, a 6
 * major, a fourth perfect, a fifth perfect; a coloured chord a triad or a seventh */
C2_IN static uint32_t gq_fix(const gch_t *c, uint32_t q)
{
    if (c->alt) return q == Q_TRI || q == Q_SUS2 || q == Q_SUS4 || q == Q_POWER || q == Q_ADD9 ? (q == Q_POWER ? q : Q_TRI) : Q_7;
    if ((q == Q_7 || q == Q_9) && giv(c, 2) == 3 && giv(c, 6) == 11 && HXF(gs.hx) != HF_CINE)
        q = giv(c, 8) == 14 ? Q_ADD9 : Q_TRI;          /* (a minor-major seventh: the spy's chord, jazz's and film's only) */
    switch (q) {
    case Q_9: case Q_R9: if (giv(c, 8) != 14) q = Q_7; break;
    case Q_ADD9: if (giv(c, 8) != 14) q = Q_TRI; break;
    case Q_11: q = giv(c, 2) == 4 || giv(c, 8) != 14 ? (giv(c, 8) == 14 ? Q_9 : Q_7) : q; break;
    case Q_6: if (giv(c, 5) != 9) q = Q_7; break;
    case Q_SUS4: if (giv(c, 3) != 5) q = giv(c, 1) == 2 ? Q_SUS2 : Q_TRI; break;
    case Q_SUS2: if (giv(c, 1) != 2) q = giv(c, 3) == 5 ? Q_SUS4 : Q_TRI; break;
    case Q_QUART: if (giv(c, 3) != 5 || giv(c, 6) != 10) q = giv(c, 3) == 5 ? Q_SUS4 : Q_TRI; break;
    case Q_POWER: if (giv(c, 4) != 7) q = Q_TRI; break;
    default: break;
    }
    return q;
}
/* a progression the mode and the genre take: every chord major or minor (ii and vii diminished in jazz and film), a
 * secondary dominant only where the genre has them, a borrowed chord only where it borrows */
static int gprog_ok(const gprog_t *p)            /* (V10.6z4: gen_pick's only; V10.6z10: in the app, the segment full) */
{
    uint32_t k;
    for (k = 0; k < p->n; k++) {
        gch_t c = {0, 0, (uint8_t)p->deg[k], 0, 0};
        uint32_t f = QF(p->q[k]);
        if (!gcolour(&c, f) || !gtriad_ok(&c)) return 0;
        if (c.alt && (f == F_DOM ? !(gs.hx & HX_SEC) : f == F_MAJ ? !(gs.hx & HX_RAISE) : !(gs.hx & HX_BOR))) return 0;
    }
    return 1;
}
/* chord j's second half another chord (the plan has room, the chord a bar at least, the new one a chord of the mode) */
C2_FN static int gsplit(uint32_t j, uint32_t deg, uint32_t q, uint32_t f)   /* (v1.4b2: the second segment, with gplan; its callers asked
                                                         * bt_hw_seg() first) */
{
    gch_t c;
    uint32_t k, h;
    if (gs.nch >= GCH_N || j >= gs.nch || gs.ch[j].len < 16u) return 0;
    c.deg = (uint8_t)(deg % 7u);
    if (!gcolour(&c, f) || !gtriad_ok(&c)) return 0;
    c.q = (uint8_t)gq_fix(&c, q);
    h = gs.ch[j].len / 2u;
    c.at = (uint8_t)(gs.ch[j].at + h); c.len = (uint8_t)h;
    gs.ch[j].len = (uint8_t)h;
    for (k = gs.nch; k > j + 1u; k--) gs.ch[k] = gs.ch[k - 1u];
    gs.ch[j + 1u] = c;
    gs.nch++;
    return 1;
}
/* the plan: the progression's chords over the loop from its chord rot, each gs.cst steps; then the cadences and the
 * colours the genre takes (their own stream: the same plan every time for the same settings): the minor key's
 * dominant raised before its tonic (the leading tone), jazz's turnaround (ii V in the last chord), a secondary dominant
 * on the second half of the chord before its target, a major key's IV going minor before I */
C2_IN static void gplan(uint32_t rot)
{
    uint32_t j, n = gs.pn ? gs.pn : 1u, st = gs.cst ? gs.cst : 16u, at, fam = HXF(gs.hx), keep = gq;
    gseed(GS_PLAN);
    while (st > 8u && st * n > gs.len) st /= 2u;        /* (a section's two chords where A had one: half each) */
    gs.nch = 0;
    for (at = 0; at < gs.len && gs.nch < GCH_N; at += st) {
        gch_t *c = &gs.ch[gs.nch];
        uint32_t k = (gs.nch + rot) % n;
        c->at = (uint8_t)at; c->len = (uint8_t)(at + st <= gs.len ? st : gs.len - at);
        c->deg = gs.pdeg[k];
        if (!gcolour(c, QF(gs.pq[k]))) c->alt = 0;
        c->q = (uint8_t)gq_fix(c, QQ(gs.pq[k]));
        gs.nch++;
    }
    if ((gs.hx & HX_RAISE) && gminor() && gs.sc[6] == 10u && gs.nch > 1u)
        for (j = 0; j < gs.nch; j++) {
            gch_t *c = &gs.ch[j];
            if (c->deg != 4u || c->alt || gs.ch[(j + 1u) % gs.nch].deg != 0u) continue;
            if (gcolour(c, F_MAJ)) c->q = (uint8_t)gq_fix(c, c->q == Q_TRI || c->q == Q_POWER ? c->q : Q_7);
            else c->alt = 0;
        }
    if ((gs.hx & HX_SEC) && gs.complex > 45u && gch(45u))
        for (j = 0; j + 1u < gs.nch; j++) {
            const gch_t *x = &gs.ch[j + 1u];
            uint32_t d = x->deg;
            if (x->alt || !(d == 1u || d == 2u || d == 3u || d == 5u) || gs.ch[j].deg == (d + 4u) % 7u) continue;
            if (gsplit(j, d + 4u, Q_7, F_DOM)) break;
        }
    if ((gs.hx & HX_BOR) && !gminor() && gs.complex > 45u && gch(40))
        for (j = 0; j + 1u < gs.nch; j++)
            if (gs.ch[j].deg == 3u && !gs.ch[j].alt && gs.ch[j + 1u].deg == 0u && gsplit(j, 3, Q_TRI, F_PAR)) break;
    gq = keep;                                          /* (the caller's stream as it was) */
}

/* ---------------------------------------------------------------------------------------------- the voicing --- */
enum { VO_CLOSE, VO_OPEN, VO_PLANE };
/* (0.8.3) a chord voiced inside [lo, hi]: of its inversions and spreads, the one nearest the last voicing (the least
 * motion, each voice to its nearest old one, the common tones held, the top voice steady); no second below G3, no close
 * third at the very bottom; CLOSE keeps the hand inside a tenth, OPEN (washes, film) spreads it (drop 2: the second
 * voice from the top an octave down; a triad's middle an octave up); PLANE the same shape moved, the root at the bottom
 * (techno, impressionism). Sorted low to high, no unisons */
static uint32_t gvoice(const gch_t *c, uint32_t q, int32_t lo, int32_t hi, int32_t *prev, uint32_t *np, uint32_t mode, int32_t *out)
{
    int32_t pc[4], best[4], cd[4], bcost = 0x7FFFFFFF;
    uint32_t n = 0, j, r, v, k;
    for (j = 0; j < 4u && QSTACK[q][j] != 127; j++) pc[n++] = gtone(c, QSTACK[q][j], 0);
    if (!n) return 0;
    for (r = 0; r < (mode == VO_PLANE ? 1u : n); r++) {
        int32_t base[4], o;
        for (j = 0; j < n; j++) base[j] = j + r < n ? pc[j + r] : pc[j + r - n] + 12;
        for (o = -1; o <= 10; o++) {
            int32_t sh = lo + (((base[0] - lo) % 12) + 12) % 12 + 12 * o - base[0];
            if (base[0] + sh < lo || base[0] + sh >= lo + 24) continue;
            for (v = 0; v < (mode == VO_PLANE ? 1u : 2u); v++) {
                int32_t cost = 0, span;
                for (j = 0; j < n; j++) cd[j] = base[j] + sh;
                if (v) {                                /* (the spread) */
                    if (n == 4u) cd[2] -= 12; else if (n == 3u) cd[1] += 12; else continue;
                    for (j = 1; j < n; j++) for (k = j; k > 0 && cd[k] < cd[k - 1]; k--) { int32_t x = cd[k]; cd[k] = cd[k - 1]; cd[k - 1] = x; }
                }
                if (cd[0] < lo || cd[n - 1u] > hi) continue;
                for (j = 1; j < n; j++) {
                    if (cd[j] <= cd[j - 1]) break;
                    if (cd[j - 1] < 55 && cd[j] - cd[j - 1] <= 2) break;   /* (no seconds below G3) */
                }
                if (j < n) continue;
                if (cd[0] < 52 && n > 1u && cd[1] - cd[0] < 5) cost += 6;   /* (a close third at the bottom: mud) */
                span = cd[n - 1u] - cd[0];
                if (*np && mode == VO_PLANE) cost += cd[0] > prev[0] ? cd[0] - prev[0] : prev[0] - cd[0];
                else if (*np) {                         /* (voice by voice, low to high; each to its nearest
                                                         * old one when their numbers differ; a common tone held) */
                    for (j = 0; j < n; j++) {
                        int32_t d = 127, e, com = 0;
                        for (k = 0; k < *np; k++) { e = cd[j] - prev[k]; if (e < 0) e = -e; if (e < d) d = e; com |= !e; }
                        if (n == *np) { d = cd[j] - prev[j]; if (d < 0) d = -d; }
                        cost += 2 * d - (com ? 3 : 0);
                    }
                } else {                                /* (the first: in the middle of the range) */
                    int32_t m = (cd[0] + cd[n - 1u]) / 2 - (lo + hi) / 2 + 2;
                    cost += m < 0 ? -m : m;
                }
                if (mode == VO_OPEN) cost += span < 12 ? 6 : 0;
                else if (span > 16) cost += 10 + (span - 16) * 2;
                if (cost < bcost) { bcost = cost; for (j = 0; j < n; j++) best[j] = cd[j]; }
            }
        }
    }
    if (bcost == 0x7FFFFFFF)                            /* (nothing fits: the root position from lo) */
        for (j = 0; j < n; j++) best[j] = pc[j] + lo + (((pc[0] - lo) % 12) + 12) % 12 - pc[0];
    for (j = 0; j < n; j++) { out[j] = best[j]; prev[j] = best[j]; }
    *np = n;
    return n;
}
/* the voicing family of the genre's chords */
static uint32_t gvo_mode(void)
{
    uint32_t f = HXF(gs.hx);
    return gs.vm == VM_PLANE ? VO_PLANE : f == HF_COLOR || f == HF_CINE ? VO_OPEN : VO_CLOSE;
}

/* -------------------------------------------------------------------------------------------------- drums --- */
/* lane k's level at step p (gen_drum_maps.h GM_LANE: a nibble a step; the text's '.' 0, '1'..'9' 26 a step, 'X' 255) */
static __attribute__((always_inline)) inline uint32_t gm_level(uint32_t k, uint32_t p)   /* (gen_drums' alone: in the segment with it) */
{
    uint32_t v = (uint32_t)(GM_LANE[k][(p >> 1) & 7u] >> ((p & 1u) ? 0 : 4)) & 15u;
    return v == 10u ? 255u : v * 26u;
}
static void gdrum_clear_region(track_t *t, uint32_t from, uint32_t to, uint32_t lanes)
{
    uint32_t i;
    for (i = from; i < to; i++) {
        step_t *s = &t->step[i];
        s->hit &= (uint8_t)~lanes; s->acc &= s->hit;
        if (!s->hit) gclear(s);
    }
}
static void gdrum_hit(track_t *t, uint32_t i, uint32_t lane, int32_t vel, int acc)
{
    step_t *s = &t->step[i];
    if (s->time != ST_NOTE || !s->hit) { gclear(s); s->time = ST_NOTE; s->vel = (uint8_t)clamp(vel, 30, 127); }
    else if (!acc) s->vel = (uint8_t)clamp((s->vel + vel) / 2, 30, 127);
    s->hit |= (uint8_t)(1u << lane);
    if (acc) s->acc |= (uint8_t)(1u << lane); else s->acc &= (uint8_t)~(1u << lane);
}
/* (p1, main 0.9.18) a roll on lane l of step s alone (its mode x2 / x4: n 2..3, 4; main's x3 -> x4 put HOUSE's drums
 * past gen5's 75 % of the energy), not the step's RATCH: the step's other sounds (a kick under the hat) and a hit
 * recorded live into it never roll with it */
static void glane_rat(step_t *s, uint32_t l, uint32_t n)
{
    step_set_lmode(s, l, n > 2u ? LM_X4 : LM_X2);
}
/* (V10.6n, the study's 6.3) IDM: the break edited a bar at a time (after Attack's Warp drums: program a bar, then edit
 * each copy), the phrase's fourth bar most: a roll (the snare's or a hat's x2 / x4), a stutter (a step again one to three
 * times), a beat moved a step, half a bar reversed, the kick out for a beat (never the bar's one); the steps without the
 * kick or the snare a chance of their own; the phrase's last beat a roll of thirty-seconds (lv: 1 a little .. 3) */
C2_IN static __attribute__((noinline)) void gidm_edit(track_t *t, uint32_t len, uint32_t lv)   /* (v1.4b3: seg2, its callers
                                                         * there: tools/c2_movers.txt) */
{
    uint32_t b, i, j, k, nb = len / 16u;
    for (b = 0; b < nb; b++) {
        uint32_t n = gch(lv * 22u + (b % 4u == 3u ? 30u : 0u)) + (lv > 2u && b % 4u == 3u);
        for (j = 0; j < n; j++) {
            uint32_t p = gr() % 16u, at = b * 16u + p, q = b * 16u + (p & ~3u);
            step_t *s = &t->step[at], x;
            switch (gr() % 5u) {
            case 0:                                     /* a roll */
                if (s->time == ST_NOTE && (s->hit & 0x0Au)) glane_rat(s, s->hit & 2u ? 1u : 3u, (uint32_t)grr(2, 4));
                break;
            case 1:                                     /* a stutter */
                for (k = 1; k <= (uint32_t)grr(1, 3) && p + k < 16u; k++) t->step[at + k] = *s;
                break;
            case 2:                                     /* a beat moved a step late */
                x = t->step[q + 3u];
                for (k = 3; k; k--) t->step[q + k] = t->step[q + k - 1u];
                t->step[q] = x;
                break;
            case 3:                                     /* half a bar reversed */
                q = b * 16u + (p & 8u);
                for (k = 0; k < 4u; k++) { x = t->step[q + k]; t->step[q + k] = t->step[q + 7u - k]; t->step[q + 7u - k] = x; }
                break;
            default:                                    /* the kick out for a beat (never the bar's one) */
                gdrum_clear_region(t, q + !(q % 16u), q + 4u, 1u);
                break;
            }
        }
    }
    for (i = 0; i < len; i++)
        if (t->step[i].time == ST_NOTE && !(t->step[i].hit & 3u) && gch(30)) step_set_chance(&t->step[i], (uint32_t)grr(40, 85));
    if (nb >= 4u && !gs.song)                           /* (a song's: the fill row's) */
        for (k = 12; k < 16u; k++) {
            gdrum_hit(t, len - 16u + k, 1, 64 + (int32_t)k * 3, 0);
            glane_rat(&t->step[len - 16u + k], 1, 4);
        }
}
/* (V10.6z10) a throw's groove DNA, the first draws of its drums' stream (gen_new_seed reads them too): the map, its
 * lanes from the pools the genre lets go (gen_tables.c GDNA: before, the club's alone), the snare and the clap swapped;
 * the extra kicks of the genre's idiom (GDNA), none to three a throw, in every bar. Out: those kicks' steps */
static const uint8_t GDNA_PL[5][3] = {{3, 50, 8}, {4, 40, 6}, {6, 35, 8}, {7, 18, 6}, {5, 30, 6}};   /* (lane, %, pool's size) */
static const uint8_t *const GDNA_POOL[5] = {HAT_POOL_I, OH_POOL_I, RS_POOL_I, CB_POOL_I, TM_POOL_I};
static uint32_t gdna(uint8_t *map)
{
    uint32_t j, d = GDNA[gs.gi], km = 0, n;
    memcpy(map, DRUM_MAP_I[gs.g->drum], 8);
    for (j = 0; j < 5u; j++) if (((d >> (8u + j)) & 1u) && gch(GDNA_PL[j][1])) map[GDNA_PL[j][0]] = GDNA_POOL[j][gr() % GDNA_PL[j][2]];
    if ((d & GPL_SWAP) && map[1] && map[2] && gch(30)) { uint8_t x = map[1]; map[1] = map[2]; map[2] = x; }
    for (n = d & 255u ? gr() % (2u + gs.complex / 40u) : 0u; n; n--) km |= 1u << ((d >> 4u * (gr() & 1u)) & 15u);   /* (0 .. 1
                                                         * at COMPLEX 0, .. 3 past 80) */
    return km;
}
BTAPP_FN static void gen_drums(track_t *t, uint32_t len)   /* (V10.7.33: the segment's, as gen_role: its callers gated) */
{
    const ggenre_t *g = gs.g;
    uint8_t map[8];                                     /* (0.9.7) lane numbers (gen_drum_maps.h; 0: none) */
    static const int8_t OFF[8] = {40, 20, 20, 0, 0, -20, -20, -20};
    uint32_t a = gs.amt[GP_DRUMS], dens = (uint32_t)clamp(40 + (int32_t)a * 2 + ((int32_t)gs.energy - 50) / 2, 20, 255), i, l, bars = len / 16u ? len / 16u : 1u;
    /* (0.6.93) ENERGY: the density and the velocities with it, the hats sixteenths above 66, the percussion thinned under 34 */
    uint32_t chaos = gs.complex * 40u / 100u, ng = (g->ghosts * a + 50u) / 100u + (gs.complex > 60u), km;
    const uint8_t *cell = HAT_CELL[g->hats];
    gseed(GS_DRUMS);
    gs.kick = 0;
    km = gdna(map);                                     /* (0.6.97) a throw's own top end (gen6: an archetype's as written:
                                                         * V10.6z10 its genre's GDNA); (the GENE fix) the breaks' and
                                                         * drum & bass's back on them */
    for (i = 0; i < len; i++) {
        step_t *s = &t->step[i];
        uint32_t b = i / 16u, p = i % 16u, h = 0, acc = 0, hat_only = 1, lv_sum = 0, lv_n = 0, ghost_lv = 0;
        for (l = 0; l < 8u; l++) {
            uint32_t lv = map[l] ? gm_level(map[l], l == 3u && (g->spec & GSP_POLY) ? i % 12u : p) : 0u, lim;   /* (V10.6n:
                                                         * the 3:4 hats) */
            int32_t d;
            if (!lv) continue;
            if (lv < 230u) {                            /* (Grids: a perturbation a bar; V10.6z10: the first bar at half
                                                         * the second's, the phrase's last the most) */
                uint32_t k = chaos * ((0x4021u >> (4u * (b % 4u))) & 15u) / 4u;
                if (k) lv += gr() % (k + 1u);
            }
            d = (int32_t)dens + OFF[l];
            lim = (uint32_t)clamp(d, 0, 255);
            if (lv <= 255u - lim) continue;
            if (l >= 3u && lv < 230u && a < 100u && gr() % 100u >= 55u + a * 45u / 100u) continue;   /* (0.6.95) the hats
                                                         * and the percussion thinned by the amount, a hit at a time */
            h |= 1u << l;
            if (lv >= 230u) acc |= 1u << l;
            else { lv_sum += lv; lv_n++; }
            if (l < 3u || l > 4u) hat_only = 0;
            if (lv < 90u && l < 3u) ghost_lv = lv;
        }
        if (!h) continue;
        s->time = ST_NOTE; s->hit = (uint8_t)h; s->acc = (uint8_t)(acc & h);
        {
            int32_t vel = lv_n ? 56 + (int32_t)(lv_sum / lv_n) * 58 / 255 : 100;
            if (ghost_lv) vel = 36 + (int32_t)ghost_lv * 20 / 90;
            if (hat_only) vel = vel * cell[p % 4u] / 100;
            if (!(acc & h)) vel = vel * (88 + (int32_t)gs.energy / 4) / 100;
            if (gs.human) vel += grr(-(int32_t)gs.human / 12, (int32_t)gs.human / 12);
            s->vel = (uint8_t)clamp(vel, 30, 127);
        }
    }
    if (gs.energy > 66u && map[3] && g->human < 40u) {   /* the hats driven: the empty sixteenth after a closed hat, softly
                                                         * (V10.6m: the machines' only: not jazz's ride, bossa's, dub's) */
        uint8_t ch[NSTEP];
        for (i = 0; i < len; i++) ch[i] = (uint8_t)(t->step[i].time == ST_NOTE && (t->step[i].hit & 8u));
        for (i = 1; i < len; i++) {
            step_t *s = &t->step[i];
            if ((s->time == ST_NOTE && (s->hit & 0x18u)) || !ch[i - 1u] || !gch(55 + gs.energy / 4u)) continue;
            gdrum_hit(t, i, 3, 44 + (int32_t)gs.energy / 5, 0);
        }
    } else if (gs.energy < 34u && g->human < 40u) {    /* the room: half the open hats and the percussion gone (V10.6w:
                                                         * a band's ride kept, jazz's) */
        for (i = 0; i < len; i++) {
            step_t *s = &t->step[i];
            if (s->time != ST_NOTE || !(s->hit & 0xD0u) || !gch(50)) continue;
            gdrum_clear_region(t, i, i + 1u, 0xD0u);
        }
    }
    for (i = 0; i < len; i++)                           /* (V10.6z10) the throw's extra kicks (gdna), soft, every bar */
        if (((km >> (i % 16u)) & 1u) && !(t->step[i].time == ST_NOTE && (t->step[i].hit & 1u))) gdrum_hit(t, i, 0, 56, 0);
    for (i = 0, l = gr() % 4u; i < len && ng; i++) {    /* the snare's ghosts: the best positions first, a bar at a time
                                                         * (V10.6z10: from the throw's own place in the ranking) */
        uint32_t b = i / 16u, k, placed = 0;
        if (i % 16u) continue;
        for (k = 0; k < 12u && placed < ng; k++) {
            uint32_t p = GHOST_RANK[(k + l) % 12u], j = b * 16u + p;
            step_t *s = &t->step[j];
            if (j >= len || (s->time == ST_NOTE && (s->hit & 6u)) || !gch(55 + gs.complex / 3u)) continue;
            if (p && t->step[j - 1u].time == ST_NOTE && (t->step[j - 1u].hit & 2u) && (t->step[j - 1u].acc & 2u)) continue;
            gdrum_hit(t, j, 1, grr(34, 50), 0);
            placed++;
        }
    }
    if (gs.complex > 20u) {                             /* a variation on the second and fourth bars: a perc moved (V10.6z10:
                                                         * its kick added on a weak step now the throw's own, gdna) */
        for (i = 16; i < len; i++) {
            uint32_t b = i / 16u, p = i % 16u;
            step_t *s = &t->step[i];
            if ((b & p & 1u) && s->time == ST_NOTE && (s->hit & 0xC0u) && gch(gs.complex / 4u)) {
                s->hit ^= (uint8_t)(s->hit & 0xC0u) ^ (uint8_t)(((s->hit & 0x40u) << 1) | ((s->hit & 0x80u) >> 1));
                s->acc &= s->hit;
            }
        }
    }
    if (GSP_EDIT(g->spec)) gidm_edit(t, len, GSP_EDIT(g->spec));
    {   /* the fill: the phrase's last bar; the genre's kind. (V10.6m) A song's patterns have none: the fill is a row's,
         * the last loop before the section changes (gen_parts: the fill section's drums, gs.drum_fill). (the GENE fix) The
         * linear fill's genres (breaks, drum & bass) keep it in the loop: their turn is the pattern's second bar */
        uint32_t fl = gs.drum_fill ? gs.drum_fill : g->fills, last = bars - 1u, base = last * 16u, k;
        int32_t e = (int32_t)gs.energy;
        if (gs.drum_fill || (!(gs.song && g->fills != FL_LINEAR) && bars >= 2u && fl != FL_NONE && (bars >= 4u || gch(50)))) {
            uint32_t lane = map[1] ? 1u : map[2] ? 2u : 6u;
            switch (fl) {
            case FL_ROLL:                               /* (V10.7.5, after Compas: cumbia's break, a song's fill section:
                                                         * the bar the kick's and the guiro's alone, the roll its fill) */
                k = gs.drum_fill && (g->drum == DM_CUMBIA || g->drum - DM_CUMB2 < 2u);
                gdrum_clear_region(t, k ? base : base + 12u, base + 16u, k ? 0xF6u : 0x10u);
                for (k = 0; k < 4u; k++) {
                    gdrum_hit(t, base + 12u + k, lane, 70 + (int32_t)k * 15, k == 3u);
                    if (e > 55 && k >= 2u) glane_rat(&t->step[base + 12u + k], lane, 2);
                }
                break;
            case FL_TOM: {
                static const uint8_t TM[8] = {1, 0, 1, 1, 0, 1, 0, 1};
                gdrum_clear_region(t, base + 8u, base + 16u, 0x18u);
                for (k = 0; k < 8u; k++) if (TM[k]) gdrum_hit(t, base + 8u + k, 5, 88 + (int32_t)k * 3, k == 0u || k == 5u);
                if (bars >= 4u && !gs.song) gdrum_hit(t, 0, 4, 110, 1);   /* (a crash on the one; a song's: the drop's) */
                break;
            }
            case FL_DROP:
                gdrum_clear_region(t, base + 8u, base + 16u, 0x01u);
                gdrum_hit(t, base + 15u, 4, 100, 1);
                break;
            case FL_HAT:
                for (k = 12; k < 16u; k++) { gdrum_hit(t, base + k, 3, 70 + (int32_t)(k - 12u) * 12, 0); glane_rat(&t->step[base + k], 3u, k < 14u ? 2u : 3u); }
                break;
            case FL_LINEAR: {
                static const uint8_t BD[8] = {1, 0, 1, 0, 1, 0, 0, 1}, SD[8] = {0, 1, 0, 1, 0, 1, 1, 0};
                gdrum_clear_region(t, base + 8u, base + 16u, 0x1Fu);
                for (k = 0; k < 8u; k++) {
                    if (BD[k]) gdrum_hit(t, base + 8u + k, 0, 100, k == 0u);
                    if (SD[k]) gdrum_hit(t, base + 8u + k, 1, 84 + (int32_t)k * 4, k == 6u);
                }
                break;
            }
            default:                                    /* FL_KICK16 (V10.6n: metal's double kick) */
                for (k = 12; k < 16u; k++) gdrum_hit(t, base + k, 0, 96, 1);
                break;
            }
        }
    }
    if (g->drum - DM_REGG < 6u || g->drum - DM_REGG2 < 2u) {   /* (0.6.93) the hats' rolls: a step before the snare and the bar's
                                                         * end, sixteenth or triplet rolls (V10.6n: reggaeton's, dembow's,
                                                         * phonk's; V10.6p: both phonk maps; V10.6w: trap's, drill's;
                                                         * V10.7.2: perreo's, dembow rapido's) */
        for (i = 0; i < len; i++) {
            step_t *s = &t->step[i];
            uint32_t p = i % 16u;
            if (s->time != ST_NOTE || !(s->hit & 8u) || (s->hit & 3u)) continue;
            if ((p == 6u || p == 14u || p == 10u) && gch(35 + gs.complex / 2u)) glane_rat(s, 3u, (uint32_t)grr(2, p == 14u ? 4 : 3));
        }
    }
    gkick_of(t, len);                                   /* the kick's steps */
    for (i = 0; i < len; i++) {                         /* the snare laid back where the genre plays late */
        step_t *s = &t->step[i];
        if (s->time != ST_NOTE) continue;
        if (g->sd_micro && gs.human && (s->hit & 2u) && !(s->hit & 1u)) ST_MICRO_SET(s, g->sd_micro * 4);   /* (16ths) */
        if (g->drum == DM_CUMB2 && (s->hit & 8u) && i % 4u == 3u) ST_MICRO_SET(s, -11);   /* (V10.7.8: RKT's guiro pulled
                                                         * ~28 ms early at 92, its "a" a triplet's) */
        if (s->acc & ~s->hit) s->acc &= s->hit;
    }
}

/* --------------------------------------------------------------------------------------------------- bass --- */
static int32_t gbass_root(int32_t lo, const gch_t *c)   /* a chord's root as the bass plays it: in [lo, lo + 12) */
{
    int32_t n = gtone(c, 0, lo);
    while (n >= lo + 12) n -= 12;
    while (n < lo) n += 12;
    return n;
}
/* (0.8.3) an archetype's degree over the chord as the plan has it, from its root as played: '3' its third (a
 * suspension's second or fourth), '5' its fifth, '7' its seventh, '2' '6' '9' the mode's steps over the root (a coloured
 * chord: its root, fifth, octave: never a step against its own altered tones) */
C2_IN static int32_t gbass_tone(const gch_t *c, int32_t root, char ch)   /* (v1.4b3: seg2, as gidm_edit) */
{
    int32_t s;
    switch (ch) {
    case '3': s = c->q == Q_SUS2 ? 1 : c->q == Q_SUS4 ? 3 : 2; break;
    case '5': s = 4; break;
    case '7': s = 6; break;
    case '2': s = c->alt ? 0 : 1; break;
    case '6': s = c->alt ? 4 : 5; break;
    case '9': s = c->alt ? 7 : 8; break;
    default: s = 0; break;
    }
    return root + giv(c, s);
}
/* (v1.2b1, the owner: flash) the 303's procedural line (gen_acid, X0X's TB-3PO's rules) retired: BREAKBEAT's bass a
 * pattern of the table (gen_tables.c) */
/* (0.9.7) an archetype's note and flag at step i (gen_bass.h: the text's characters) */
#define BA_NOTE(c) (".=R23456789ALNSx"[(c) & 15u])
#define BA_FLAG(c) (".asg"[((c) >> 4) & 3u])
/* (p2, main 0.9.18's gba_vary) SEQ + SELECT's bass: the archetype as this press plays it, one to three of its steps
 * moved (a ghost or a soft root after a note on an off sixteenth, a weak root up the octave or to the fifth, a weak
 * note left out, a note a sixteenth late or early), the same in every bar (a riff, its own); (V10.6z10, the owner:
 * "the same bass every throw") GEN's pieces too, by COMPLEX (none to one under 20), and the leads' riffs */
static void gba_vary(uint8_t *bc, uint32_t alen)
{
    uint32_t n = (uint32_t)grr(gs.complex >= 20u, 2 + (int32_t)gs.complex / 40), j, tries;
    for (j = 0, tries = 0; j < n && tries < 24u; tries++) {
        uint32_t p = 1u + gr() % (alen - 1u), q = (p + 1u) % alen, c = bc[p] & 15u, pc = bc[p - 1u] & 15u, op = gr() % 4u;
        if (!(p % 4u) || (bc[q] & 15u) == 1u) continue;  /* (the beats kept; a note held on kept whole) */
        if (op == 0u && !c && (p & 1u) && pc > 1u) bc[p] = gch(50) ? 15u : 2u | 3u << 4;
        else if (op == 1u && c == 2u) bc[p] = (uint8_t)((bc[p] & 0xF0u) | (gch(60) ? 9u : 6u));
        else if (op == 2u && (c == 2u || c == 6u || c == 9u) && pc != 0u) bc[p] = 0;
        else if (op == 3u && q % 4u && (!c) != !(bc[q] & 15u) && c != 1u) { uint8_t x = bc[p]; bc[p] = bc[q]; bc[q] = x; }
        else continue;
        j++;
    }
}
/* (V10.7.2) CUMBIA, REGGAETON, DEMBOW (their maps, their throws'): their rules kept whole by V10.6z10's variations (the
 * bass's archetype as written: cumbia's tonica-quinta, the tresillo, the dembow's; the progression the genre's). (the
 * owner's references) MINIMAL TECHNO's (the sub never on the kick, its one chord) and EBM's fifth throw's (DM_EBM5:
 * the rumble after the kick, no chord changing) too */
static __attribute__((noinline)) int glatin(void)
{
    uint32_t d = gs.g->drum;
    return d == DM_CUMBIA || d - DM_REGG < 2u || d - DM_CUMB2 < 5u || !gs.gi;
}
/* (BYTE, JIANT FM V10.8.34, the owner: "more progressions") gen_pick's: the harmony family's own two (PROG's PR_FAM ..,
 * SCL > HARMONY's too), a throw in four where the mode takes them (not the latin genres', not MY LOOP's); 0 none. In the
 * segment, with its caller */
BTAPP_FN static const gprog_t *gfam_prog(const gprog_t *p, uint32_t fam)
{
    const gprog_t *f;
    if (glatin() || p->n < 2u || !gch(25)) return 0;
    f = &PROG[PR_FAM + (2u * fam + (gr() & 1u)) % 12u];
    return gprog_ok(f) ? f : 0;
}
/* (BYTE, FM V10.7.66) SCL > HARMONY's progression for the audio side (seq.c hm_dg hm_n); every UI frame (ui_input) */
static void hm_load(void)
{
    uint32_t v = (uint32_t)song.g[G_HPROG];
    const gprog_t *pr = &PROG[(v ? v - 1u : 0u) % PR_N];
    memcpy(hm_dg, pr->deg, 4);
    if (v - 1u - PR_JZ < 9u) memcpy(hm_x, HMX[v - 1u - PR_JZ], sizeof hm_x);   /* (EXTENS: the jazz ones' own) */
    else memset(hm_x, 0, sizeof hm_x);
    hm_n = v ? pr->n : 0u;
}
_Static_assert(N_HPROG_N == PR_N + 1u, "SCL > HARMONY: a name a progression");   /* (tests/harmony_test.c counts them) */
BTAPP_FN static void gprog_fam(uint32_t fam);
/* (BYTE, FM V10.8.34, the owner: "different parts within a song") gen_parts' contrast section (PARTS' B, the others' D):
 * its own progression, the family's grammar's (as many chords as A's pn, A's qualities pq), not A's degrees pdeg; else
 * A's. Not MY LOOP's, not the latin genres' */
BTAPP_FN static void gsec_prog(uint32_t fam, const uint8_t *pdeg, const uint8_t *pq, uint32_t pn)
{
    uint32_t i;
    if (pn < 2u || glatin() || !gch(80)) return;
    for (i = 0; i < 6u && (gprog_fam(fam), gs.pn != pn || !memcmp(gs.pdeg, pdeg, pn)); i++) {}
    if (i < 6u) for (i = 0; i < pn; i++) gs.pq[i] = QQ(pq[i]);
    else { memcpy(gs.pdeg, pdeg, 4); memcpy(gs.pq, pq, 4); gs.pn = (uint8_t)pn; }
}
BTAPP_FN static void gen_bass(track_t *t, uint32_t len)   /* (V10.7.36: the segment's, as gen_role: its only caller) */
{
    const ggenre_t *g = gs.g;
    const barch_t *a = &BASS_ARCH[gs.ba];
    int32_t lo = g->bass_lo;
    uint32_t i, alen = 16u * a->bars, held = 0;
    uint8_t bc[64];
    gseed(GS_BASS);
    memcpy(bc, &BA_STEP[a->at], alen);
    if (!glatin()) gba_vary(bc, alen);                  /* (p5, the owner: EBM's basses were two motifs whatever the seed:
                                                         * its riff moved a seed, as the dice's; V10.6z10 every genre's;
                                                         * V10.7.2: the latin genres' as written) */
    for (i = 0; i < len; i++) {
        step_t *s = &t->step[i];
        char c = BA_NOTE(bc[i % alen]), f = BA_FLAG(bc[i % alen]);
        const gch_t *cc = gchord(i), *nc = gchord_next(i);
        int32_t root, n[1], vel = 96, same = nc == cc || (nc->deg == cc->deg && nc->alt == cc->alt);
        uint32_t fl = 0, chg = gchord_starts(i);
        if (chg && i % 16u && (c == '.' || c == '=') && !(GKICK(i) && g->kick_mode == KM_ANSWER)) c = 'R';   /* (a chord
                                                         * that comes in mid-bar: its root there) */
        if (c == '.') { held = 0; continue; }
        if (c == '=') { if (held) dstep_tie(s); continue; }
        if (GKICK(i) && i % 16u && (g->kick_mode == KM_ANSWER || g->kick_mode == KM_INTERLOCK) && c != 'x' && c != 'r' && !chg) {
            held = 0; continue;                         /* (the kick's step is the kick's) */
        }
        root = gbass_root(lo, cc);
        switch (c) {
        case '7':                                       /* (a seventh alone over a major one with a major seventh: its
                                                         * sixth, the reggae's and the funk's note; in a run 6 7 8 it passes) */
            n[0] = gbass_tone(cc, root, giv(cc, 6) == 11 && giv(cc, 2) == 4 && BA_NOTE(bc[(i + alen - 1u) % alen]) != '6' &&
                                        BA_NOTE(bc[(i + 1u) % alen]) != '8' ? '6' : '7');
            break;
        case '2': case '3': case '5': case '6': case '9': n[0] = gbass_tone(cc, root, c); break;
        case 'L': n[0] = gbass_tone(cc, root, '5') - 12; break;
        case '4': n[0] = root + 5; break;               /* (V10.7.5: cumbia's turn, a perfect fourth over the root; out
                                                         * of the mode, the last loop below makes it the root) */
        case '8': n[0] = root + 12; break;
        case 'A': case 'B': {                           /* (into the next root as it will sound: the loop's first note
                                                         * when the loop closes) */
            int32_t r2 = nc == &gs.ch[0] && t->step[0].time == ST_NOTE ? t->step[0].note[0] : gbass_root(lo, nc);
            n[0] = same ? gbass_tone(cc, root, '5') : r2 + (c == 'A' ? -1 : 1);
            break;
        }
        case 'N': n[0] = gbass_root(lo, nc); break;
        case 'S': {                                     /* a step of the mode towards the next root */
            int32_t r2 = gbass_root(lo, nc);
            if (same) n[0] = gbass_tone(cc, root, '2');
            else n[0] = r2 + (r2 > root ? gnd(0, nc->deg - 1) - gnd(0, nc->deg) : gnd(0, nc->deg + 1) - gnd(0, nc->deg));
            break;
        }
        default: n[0] = root; break;                    /* R r x */
        }
        if (chg && c != 'x') n[0] = c == '8' ? root + 12 : root;   /* (0.8.3: the root at every change) */
        if (n[0] > lo + 26) n[0] -= 12;                /* (two octaves from the root's: the octave jumps live) */
        if (n[0] < lo - 7) n[0] += 12;
        if (c == 'r') vel = 70;
        if (c == 'x') vel = 42;
        if (f == 'g') vel = 50;
        if (f == 'a') { vel = 110; fl |= SF_ACCENT; }
        if (f == 's') fl |= SF_SLIDE;
        if (gs.human) vel += grr(-(int32_t)gs.human / 10, (int32_t)gs.human / 10);
        gnote(s, n, 1, vel, fl);
        held = 1;
    }
    if (g->kick_mode == KM_DOUBLE || g->kick_mode == KM_INTERLOCK) {   /* the kick doubled (DOUBLE: on its steps when the
                                                         * bass rests), interlocked (the step after it) */
        for (i = 0; i < len; i++) {
            uint32_t j = g->kick_mode == KM_DOUBLE ? i : i + 1u;
            int32_t n[1];
            if (!GKICK(i) || j >= len || t->step[j].time != ST_REST || dsounding(t, j) >= 0) continue;
            if (!gch(g->kick_mode == KM_DOUBLE ? 30 + gs.amt[GP_BASS] / 4u : 35)) continue;
            n[0] = gbass_root(lo, gchord(j));
            gnote(&t->step[j], n, 1, g->kick_mode == KM_DOUBLE ? 92 : 72, 0);
        }
    }
    if (len >= 64u && gs.complex > 30u && a->bars < 4u) {   /* the fourth bar's pickup: an approach into the next root */
        uint32_t j = 62;
        const gch_t *cc = gchord(63), *nc = gchord(0);
        int32_t n[1];
        if (t->step[j].time == ST_REST && t->step[j + 1u].time == ST_REST && gch(60)) {
            int32_t r = gbass_root(lo, cc);
            n[0] = nc->deg == cc->deg && nc->alt == cc->alt ? gbass_tone(cc, r, '5') : gbass_root(lo, nc) - 1;
            if (n[0] > lo + 26) n[0] -= 12;
            gnote(&t->step[j], n, 1, 84, 0);
        }
    }
    if (gs.amt[GP_BASS] < 60u) {                        /* a thinner bass: the weak notes thinned (never the note an
                                                         * approach resolves into) */
        int32_t last = -1;
        for (i = 0; i < len; i++) {
            step_t *s = &t->step[i];
            int keep;
            if (s->time != ST_NOTE) continue;
            keep = last >= 0 && !gin_mode(last);
            last = s->note[0];
            if (!keep && i % 4u && !(s->flags & SF_ACCENT) && gin_mode(s->note[0]) && gr() % 100u < (60u - gs.amt[GP_BASS])) {
                gclear(s);
                if (i + 1u < len && t->step[i + 1u].time == ST_TIE) gclear(&t->step[i + 1u]);
            }
        }
    }
    for (i = 0; i < len; i++) {                         /* (an approach left with nothing to go to: its chord's root) */
        step_t *s = &t->step[i];
        const step_t *x;
        uint32_t j;
        if (s->time != ST_NOTE || gin_mode(s->note[0])) continue;
        for (j = 1; j < len && t->step[(i + j) % len].time != ST_NOTE; j++) {}
        x = &t->step[(i + j) % len];
        if (j < len && (x->note[0] - s->note[0] == 1 || s->note[0] - x->note[0] == 1)) continue;
        if ((gpcm(gchord(i)) >> (s->note[0] % 12u)) & 1u) continue;
        s->note[0] = (uint8_t)gbass_root(lo, gchord(i));
    }
}

/* -------------------------------------------------------------------------------------------------- chords --- */
/* the chord at step i voiced for a track (its own last voicing): the pads' rootless where jazz has the bass on the root */
C2_IN static uint32_t gchord_at(uint32_t i, int32_t lo, int32_t hi, int32_t *n, int32_t *prev, uint32_t *np, uint32_t mode, int rootless)
{
    const gch_t *c = gchord(i);
    uint32_t q = c->q;
    if (rootless && (q == Q_7 || q == Q_9) && !c->alt && giv(c, 8) == 14) q = Q_R9;
    return gvoice(c, q, lo, hi, prev, np, mode, n);
}
BTAPP_FN static void gen_pads(track_t *t, uint32_t len)   /* (V10.7.36: the segment's, as gen_role: its only caller) */
{
    const ggenre_t *g = gs.g;
    uint32_t i, a = gs.amt[GP_CHORDS], last = 0xFFFFu, cnt = 0, style = g->pads, mode = gvo_mode(), fam = HXF(gs.hx);
    int32_t n[4];
    int rootless = fam == HF_JAZZY && gs.vm == VM_RICH && gs.act[RL_BASS];
    uint8_t dub[16] = {0}, comp[16] = {0}, brk[16] = {0};
    gseed(GS_CHORDS);
    gs.nvo = 0;
    {   /* the bar figures kept the loop through */
        static const uint8_t AT[6] = {6, 10, 14, 7, 11, 13}, CP[6] = {2, 6, 7, 11, 14, 15}, BR[6] = {0, 3, 6, 10, 11, 14};
        uint32_t m = (uint32_t)grr(1, 2) + (gs.energy > 66u), j;
        dub[2] = 1;
        for (j = 0; j < m; j++) dub[AT[gr() % 6u]] = 1;
        for (j = 0, m = (uint32_t)grr(3, 5); j < m; j++) comp[CP[(gr() + j * 2u) % 6u]] = 1;
        comp[gch(50) ? 6u : 14u] = 1;                   /* (the anticipation of 3 or of the bar) */
        for (j = 0, m = (uint32_t)grr(3, 4); j < m; j++) brk[BR[gr() % 6u]] = 1;
    }
    /* (gen4) the bar's figure drawn once and played every bar, as the records keep theirs (Mr Fingers, Jeff Mills, DAF:
     * a part's bar repeats, 90 % and more): before, a coin each step made every bar another; fig[1] the phrase's last
     * bar (the fourth of four), the figure with one step moved (a push into the next phrase); hold and velocity still
     * by the step */
    uint32_t fig[2] = {0, 0}, stab1 = gch(50), sparse = 40u + a / 3u, keep = 70u + a * 3u / 10u, p, club = style == CS_STAB && gclub(), mem_n = 0;   /* (FROM
                                                         * LOOP: the loop's own chords, no shape moved) */
    int32_t mem_r = 0;
    int8_t mem_iv[4];
    /* (gen5) the club's stabs off the records: the organ / M1 offbeats (Marshall Jefferson, Kerri Chandler), the piano's
     * 3 + 3 + 2 (Big Fun, Inner City), the deep house syncopation (Larry Heard, Chez Damier), Detroit's strings (Strings
     * of Life), techno's one stab a bar or its answer (Jeff Mills, Robert Hood): a figure a piece, the chord memory's
     * shape moved with the chords (VM_PLANE) */
    if (club) {
        fig[0] = STAB_FIG[STAB_SET[g->drum][gr() % 3u]];
        stab1 = 0;
    }
    for (p = 0; p < 16u && !club; p++) {
        int o = 0;
        switch (style) {
        case CS_STAB: o = p % 4u == 2u && gch(40 + a / 2u); break;
        case CS_PULSE: o = p % (gs.energy > 66u ? 2u : 4u) == 0u && !(p == 12u && gch(40)); break;
        case CS_DUB: o = dub[p]; break;
        case CS_SKANK: o = p % 4u == 2u; break;
        case CS_COMP: o = (comp[p] && gch(70 + a / 4u)) || (p == 0u && gch(40)) || (!comp[p] && (p == 6u || p == 10u || p == 13u) && gch(a / 4u)); break;
        case CS_CHARL: o = ((0x0909u >> p) & 1u) || (((0xC080u >> p) & 1u) && gch(30)); break;   /* (V10.6w) JAZZ's
                                                         * Charleston in its eighths: 1 and 2's "and" a bar (0 3, 8 11),
                                                         * now and then the next bar anticipated (7 15) or 4 (14) */
        case CS_POWER: o = p == 0u || (p == 8u && gch(60)); break;
        case CS_BROKEN: o = brk[p]; break;
        case CS_CHUG: o = (int)((CHUG_FIG[stab1 * 2u + (a > 60u)] >> p) & 1u); break;   /* (V10.6n: a riff, the amount's) */
        case CS_HOLD: case CS_SWELL: case CS_DRONE: case CS_SPARSE: break;
        default: o = ((0xDB6Du >> p) & 1u) && gch(70 + a / 4u); break;   /* CS_TRANCE */
        }
        if (o && (p == 0u || style == CS_SKANK || gch(keep))) fig[0] |= 1u << p;
    }
    if (!fig[0]) fig[0] = style == CS_STAB || style == CS_SKANK ? 0x4444u : 1u;
    fig[1] = fig[0];
    if (gch(70)) {
        uint32_t at = 10u + gr() % 6u;                  /* (a step of the bar's second half on or off) */
        fig[1] ^= 1u << at;
        if (!fig[1]) fig[1] = fig[0];
    }
    for (i = 0; i < len; i++) {
        step_t *s = &t->step[i];
        const gch_t *c = gchord(i);
        uint32_t pp = i % gs.len - c->at, b = i / 16u, cl = c->len, f = fig[len >= 64u && b % 4u == 3u];
        int on, vel = 80, hold = 0;
        p = i % 16u;
        on = (int)((f >> p) & 1u);
        switch (style) {
        case CS_HOLD: on = pp == 0u; hold = (int)cl - 1; break;
        case CS_SWELL: on = pp == 0u; hold = (int)cl - 1; vel = 72; break;
        case CS_STAB: on |= pp == 0u && stab1; vel = p % 4u == 2u ? 84 : 92; break;
        case CS_PULSE: hold = (int)stab1; vel = p % 4u ? 76 : 86; break;
        case CS_DUB: vel = p == 2u ? 92 : 78; break;
        case CS_SKANK: vel = 84; break;
        case CS_COMP: case CS_CHARL: hold = p == 14u || p == 7u; vel = p == 0u ? 84 : 80; break;
        case CS_POWER: on = on && (p != 8u || (b & 1u)); hold = p == 8u ? 5 : 7; vel = 96; break;   /* (a push every other bar) */
        case CS_DRONE: on = i == 0u; hold = (int)len - 1; vel = 70; break;
        case CS_SPARSE: on = pp == 0u && (i == 0u || (gci(i) & 1u) == 0u || sparse > 66u); hold = (int)cl - 1; vel = 76; break;
        case CS_BROKEN: case CS_CHUG: vel = p % 4u ? 80 : 100; break;
        default: vel = p % 4u ? 78 : 96; break;         /* CS_TRANCE */
        }
        if (!on) continue;
        if (gci(i) != last || !cnt || style == CS_HOLD || style == CS_SWELL || style == CS_SPARSE) {
            cnt = gchord_at(i, style == CS_CHUG ? 46 : 48, style == CS_CHUG ? 70 : 79, n, gs.vo, &gs.nvo, mode, rootless);   /* (a
                                                         * riff's power chords low) */
            if (club && g->drum < DM_TECHHOUSE) {   /* (gen5) the CHORD MEMORY of house and
                                                         * Detroit (an M1, a Juno's): the first chord's shape, the same
                                                         * intervals over every chord's root (the nearest), so the chords
                                                         * move in parallel, their colour kept */
                int32_t r = (int32_t)gchord_root_pc(i), d;
                uint32_t j;
                if (!mem_n) {
                    mem_n = cnt;
                    mem_r = n[0] - (((n[0] - r) % 12) + 12) % 12;   /* (the root under the voicing's lowest note) */
                    for (j = 0; j < cnt; j++) mem_iv[j] = (int8_t)(n[j] - mem_r);
                }
                d = ((r - mem_r) % 12 + 12) % 12;
                d = d > 6 ? d - 12 : d;                 /* (the nearest: up to a tritone either way) */
                cnt = mem_n;
                for (j = 0; j < cnt; j++) n[j] = clamp(mem_r + d + mem_iv[j], 36, 96);
                for (j = 0; j < cnt; j++) gs.vo[j] = n[j];
                gs.nvo = cnt;
            }
            last = gci(i);
        } else {
            uint32_t j;
            for (j = 0; j < gs.nvo; j++) n[j] = gs.vo[j];
            cnt = gs.nvo;
        }
        if (hold > 0 && pp + (uint32_t)hold >= cl && style != CS_DRONE) hold = (int)(cl - pp) - 1;   /* (held to its chord's end) */
        if (gs.human) vel += grr(-(int32_t)gs.human / 12, (int32_t)gs.human / 12);
        gnote(s, n, cnt, vel, 0);
        if (hold > 0) dhold(t, i, (uint32_t)hold, len);
    }
}

/* ----------------------------------------------------------------------------------------------------- arp --- */
BTAPP_FN static void gen_arp(track_t *t, uint32_t len)   /* (V10.7.34: the segment's, as gen_role: its only caller) */
{
    const garp_t *ap;
    uint32_t i, k = 0, idx = 0, a = gs.amt[GP_ARP], no = 0, last = 0xFFFFu, cnt = 0, rate, mask;
    int32_t c[4], n[1];
    gseed(GS_ARP);
    ap = &ARP[gs.g->arp[gch(70) ? 0 : 1]];
    rate = ap->rate;
    if (rate == 1u && (a < 35u || (gs.energy < 34u && gch(50)))) rate = 2;   /* (0.6.93) a small amount: eighths */
    gs.navo = 0;
    for (no = 0; no < 8u && ap->ord[no] >= 0; no++) {}
    {   /* (gen4) the holes chosen once, the same every figure (before: a coin each step, every bar another: 30 % of the
         * bars as the one before): the amount is how many of the figure's steps play (a quarter .. all, three at the least), the strong
         * ones kept first (the beats, then the eighths, then the rest), a drawn turn among equals */
        uint32_t j, tier, nb = 0, want, got = 0, rot = gr() % 16u;
        for (j = 0; j < 16u; j++) nb += (ap->mask >> j) & 1u;
        want = (nb * (25u + a * 3u / 4u) + 99u) / 100u;
        if (want < 3u) want = nb < 3u ? nb : 3u;          /* (three at the least: a figure) */
        mask = 0;
        for (tier = 0; tier < 3u && got < want; tier++)
            for (j = 0; j < 16u && got < want; j++) {
                uint32_t q = tier ? (j + rot) % 16u : j;
                if (!((ap->mask >> q) & 1u) || ((mask >> q) & 1u)) continue;
                if (tier == 0u ? q % 4u != 0u : tier == 1u ? q % 2u != 0u : 0) continue;
                mask |= 1u << q;
                got++;
            }
    }
    for (i = 0; i < len; i++) {
        uint32_t j;
        int32_t o;
        if (i % rate) continue;
        idx = i / rate;
        if (!((mask >> (idx % (gs.g->spec & GSP_POLY ? 12u : 16u))) & 1u)) { k++; continue; }   /* (V10.6n: a 3:4 figure) */
        if (gci(i) != last || !cnt) {
            cnt = gchord_at(i, 50, 74, c, gs.avo, &gs.navo, gvo_mode() == VO_PLANE ? VO_PLANE : VO_CLOSE, 0);
            last = gci(i);
            if (gchord_starts(i)) k = 0;                /* (0.8.3: each chord's figure from its start) */
        } else {
            for (j = 0; j < gs.navo; j++) c[j] = gs.avo[j];
            cnt = gs.navo;
        }
        o = ap->ord[k % no];
        j = (uint32_t)(o & 3) % cnt;
        n[0] = c[j] + (o >= 4 ? 12 : 0);
        while (n[0] > 79 + gs.reg) n[0] -= 12;            /* (V10.6z10: a section's register, gen_parts) */
        while (n[0] < 48 + gs.reg) n[0] += 12;
        gnote(&t->step[i], n, 1, idx % 4u == 0u || k % no == 0u ? 92 : 78, 0);
        if (gs.complex > 50u && gch(6)) step_set_ratchet(&t->step[i], 2);
        k++;
    }
    t->p[P_SGATE] = (int16_t)clamp((int32_t)ap->gate + grr(-8, 8), 10, 127);
}

/* ---------------------------------------------------------------------------------------------------- lead --- */
/* (0.8.3) the lead composed: a line of notes as degrees of the mode (from the lead's tonic), written once polished.
 * The rules every style keeps: a chord tone on the strong steps (the beats), the lead's degrees (the genre's
 * pentatonic where it sings one), inside a tenth or so, a leap past a fourth followed by a step back, never more than
 * an octave, the phrase ending on a stable degree where it cadences, the tones a borrowed or secondary chord moves
 * followed (b7 to the leading tone over the minor key's V). MOTIF and HOOK: a one-bar motif (a rhythm cell and a
 * contour of steps), developed over the phrase by a template (a period: antecedent ending open on the 2nd or 5th,
 * consequent closing on the tonic; a sentence: the motif, its sequence, a continuation climbing to the climax two thirds
 * in, the cadence; A A B A; call and response; the techno hook A A A A') and one operator a varied bar */
#define GL_MAX 48u
typedef struct { uint8_t at, len, vel, fl, lock; int8_t d, chrom; } gln_t;
typedef struct { gln_t n[GL_MAX]; uint32_t k; int32_t tn, dlo, dhi; } gline_t;
static int gl_ct(int32_t d, uint32_t at) { return (int)((gchord_pcs(at) >> gpc(d)) & 1u); }
static int gl_pal(int32_t d) { return (int)((gs.pal >> (uint32_t)(((d % 7) + 7) % 7)) & 1u); }
static int32_t gl_pitch(const gline_t *L, int32_t d) { return gnd(L->tn, d); }
/* the chord tone at step at nearest degree d (the lead's degrees first, dir's side first on a tie), inside the window */
static int32_t gl_near(const gline_t *L, int32_t d, uint32_t at, int dir)
{
    int32_t k, best = d, bs = 99;
    for (k = 0; k <= 4; k++) {
        int32_t sgn, e;
        for (sgn = 0; sgn < 2; sgn++) {
            e = d + ((sgn == 0) == (dir >= 0) ? k : -k);
            if (e < L->dlo || e > L->dhi || !gl_ct(e, at)) continue;
            if (k * 2 + !gl_pal(e) < bs) { bs = k * 2 + !gl_pal(e); best = e; }
        }
    }
    return best;
}
static int32_t gl_fold(const gline_t *L, int32_t d)     /* into the window by octaves */
{
    while (d > L->dhi) d -= 7;
    while (d < L->dlo) d += 7;
    return d;
}
static void gl_add(gline_t *L, uint32_t at, int32_t d, uint32_t vel, uint32_t lock)
{
    gln_t *x;
    if (L->k >= GL_MAX) return;
    if (L->k && L->n[L->k - 1u].at >= at) return;       /* (in time order, one a step) */
    x = &L->n[L->k++];
    x->at = (uint8_t)at; x->d = (int8_t)gl_fold(L, d); x->vel = (uint8_t)vel; x->lock = (uint8_t)lock;
    x->fl = 0; x->len = 0; x->chrom = 0;
}
/* the cadence: the last note of a phrase on the tonic (a full close: else the third, the fifth, the nearest chord tone)
 * or open (a half close: the 2nd or the 5th, else the third), the octave nearest the note before */
static int32_t gl_cad(const gline_t *L, int32_t d, uint32_t at, int full)
{
    static const int8_t FULL[3] = {0, 2, 4}, HALF[3] = {1, 4, 2};
    const int8_t *T = full ? FULL : HALF;
    int32_t k, best = 0x7FFF, bo = 99, ref = L->k ? L->n[L->k - 1u].d : d;   /* (reached from the line's last note:
                                                         * the stable degree nearest it, the tonic first on a near tie) */
    for (k = 0; k < 3; k++) {
        int32_t e;
        for (e = T[k] - 7; e <= T[k] + 14; e += 7) {
            int32_t dd = (e - ref < 0 ? ref - e : e - ref) * 3 + (e - d < 0 ? d - e : e - d) + k * 2;
            if (e >= L->dlo && e <= L->dhi && gl_ct(e, at) && dd < best) { best = dd; bo = e; }
        }
    }
    return bo < 99 ? bo : gl_near(L, d, at, 0);
}
/* the line polished and written: the octave nearest the last note past a 9th; a leap past a fourth followed by a step
 * back (a third where the strong step wants a chord tone); a borrowed or secondary chord's moved tones followed; each
 * note held to the next (a breath before it, more of one at low energy); the slides now and then */
static int gl_clash(int32_t d, uint32_t at)              /* a minor ninth or a tritone over the chord's root (the bass's) */
{
    uint32_t iv = (gpc(d) + 12u - gchord_root_pc(at)) % 12u;
    return (iv == 1u || iv == 6u) && !gl_ct(d, at);
}
C2_IN static void gl_write(track_t *t, gline_t *L, uint32_t len, uint32_t legato)
{
    uint32_t i;
    for (i = 0; i < L->k; i++) {                        /* no minor ninth, no tritone over the root: a step aside, a
                                                         * chord tone where one is a step away */
        gln_t *x = &L->n[i];
        int32_t dn = x->d - 1, up = x->d + 1;
        int okd, oku;
        if (!gl_clash(x->d, x->at)) continue;
        okd = !gl_clash(dn, x->at) && dn >= L->dlo; oku = !gl_clash(up, x->at) && up <= L->dhi;
        if (okd && (!oku || gl_ct(dn, x->at) || !gl_ct(up, x->at))) x->d = (int8_t)dn;
        else if (oku) x->d = (int8_t)up;
    }
    for (i = 1; i + 1u < L->k; i++) {                   /* the weak notes between two others: passing and neighbour
                                                         * tones (the smoothest of the note, a step up, a step down) */
        gln_t *x = &L->n[i];
        int32_t pv = gl_pitch(L, L->n[i - 1u].d), nv = gl_pitch(L, L->n[i + 1u].d), k, best = x->d, bc = 0x7FFF;
        if (x->at % 8u == 0u || x->lock) continue;
        {   /* (only where the line skips: a step in and a step out are left as they are) */
            int32_t p0 = gl_pitch(L, x->d), a1 = p0 - pv, a2 = nv - p0;
            if (a1 < 0) a1 = -a1;
            if (a2 < 0) a2 = -a2;
            if (a1 <= 2 && a2 <= 2 && (a1 || a2)) continue;
        }
        for (k = -1; k <= 1; k++) {
            int32_t d = x->d + k, p = gl_pitch(L, d), c;
            if (d < L->dlo || d > L->dhi || gl_clash(d, x->at)) continue;
            c = (p > pv ? p - pv : pv - p) + (nv > p ? nv - p : p - nv) + (k ? 2 : 0) + (gl_pal(d) ? 0 : 4) +
                (d == L->n[i - 1u].d ? 5 : 0) + (gl_ct(d, x->at) ? 0 : x->at % 4u ? 1 : 3);   /* (beats 2 and 4: a
                                                         * passing note only where it makes the line move by steps) */
            if (c < bc) { bc = c; best = d; }
        }
        x->d = (int8_t)best;
    }
    for (i = 0; i < L->k; i++) {                        /* no avoid note held a beat or more (the 4th over a major
                                                         * third, b6 over the fifth, b9 over the root) */
        gln_t *x = &L->n[i];
        uint32_t nxt = i + 1u < L->k ? L->n[i + 1u].at : len, dur = x->len ? x->len : nxt - x->at;
        const gch_t *c = gchord(x->at);
        int sus3 = (c->q == Q_SUS2 || c->q == Q_SUS4) && gpc(x->d) == (uint32_t)gtone(c, 2, 12) % 12u;   /* (a suspension's
                                                         * third: against its 4th) */
        if (dur >= 4u && !x->lock && !gl_ct(x->d, x->at) && (sus3 || ((gchord_pcs(x->at) >> ((gpc(x->d) + 11u) % 12u)) & 1u)))
            x->d = (int8_t)gl_near(L, x->d, x->at, i ? (L->n[i - 1u].d > x->d ? 1 : -1) : 0);   /* (a semitone over a chord
                                                         * tone, held: down onto it, or the nearest) */
    }
    for (i = 1; i < L->k; i++) {                        /* never past an octave */
        gln_t *x = &L->n[i], *p = &L->n[i - 1u];
        int32_t iv = gl_pitch(L, x->d) - gl_pitch(L, p->d);
        if (iv > 12 && x->d - 7 >= L->dlo - 2) x->d = (int8_t)(x->d - 7);
        else if (iv < -12 && x->d + 7 <= L->dhi + 2) x->d = (int8_t)(x->d + 7);
    }
    for (i = 1; i + 1u < L->k; i++) {                   /* a leap past a fourth: the next note a step back (a third
                                                         * where the strong step wants a chord tone) */
        gln_t *x = &L->n[i], *p = &L->n[i - 1u], *nx = &L->n[i + 1u];
        int32_t iv = gl_pitch(L, x->d) - gl_pitch(L, p->d), sg = iv > 0 ? 1 : -1, a = iv < 0 ? -iv : iv, nv, b;
        if (a <= 5 || nx->lock) continue;
        nv = gl_pitch(L, nx->d) - gl_pitch(L, x->d);
        b = nv < 0 ? -nv : nv;
        if (b && b <= 2 && (nv > 0) != (iv > 0)) continue;   /* (already back by a step) */
        if ((nx->at % 16u || gl_ct(x->d - sg, nx->at)) && !gl_clash(x->d - sg, nx->at)) nx->d = (int8_t)(x->d - sg);   /* (on
                                                         * beat 3 an appoggiatura too; on the bar's one a chord tone) */
        else if (gl_ct(x->d - 2 * sg, nx->at)) nx->d = (int8_t)(x->d - 2 * sg);
    }
    for (i = 0; i < L->k; i++) {                        /* a coloured chord's moved tones: the line follows them */
        gln_t *x = &L->n[i];
        const gch_t *c = gchord(x->at);
        uint32_t s;
        if (!c->alt) continue;
        for (s = 0; s <= 6u; s += 2u) {
            int32_t al = galt(c, (int32_t)s);
            uint32_t ap = (uint32_t)gtone(c, (int32_t)s, 12) % 12u;
            if (al && (gpc(x->d) + 12u + (uint32_t)al) % 12u == ap && ((gpcm(c) >> ap) & 1u)) { x->chrom = (int8_t)al; break; }
        }
    }
    for (i = 0; i < L->k; i++) {
        gln_t *x = &L->n[i];
        uint32_t nxt = i + 1u < L->k ? L->n[i + 1u].at : len + L->n[0].at, gap, h;
        int32_t n[1];
        if (x->at >= len) break;
        n[0] = gl_pitch(L, x->d) + x->chrom;
        gnote(&t->step[x->at], n, 1, x->vel, (x->fl & 1u) ? SF_SLIDE : 0u);
        gap = nxt - x->at;
        h = x->len ? x->len : gap > legato ? gap - legato : 0u;
        if (h + x->at >= len) h = len - x->at - 1u;
        if (h) dhold(t, x->at, h, len);
    }
}
/* the motif's rhythm cells: figures that hold together (a long note and two short, a tresillo, a pickup into three, a
 * dotted push ..); (V10.6p) bit p the step p (were text: 228 B less): x..x..x...x..... x.x.x...x.x..... x...x.x.x.......
 * ..x...x...x...x. x..x.x..x..x.x.. x.......x.x.x... x...x...x...x... x.x...x.x...x... ..x.x...x.x..... x..x..x..x..x...
 * x.....x...x.x... x...x.x.......x. */
static const uint16_t GL_CELL[12] = {0x0449u, 0x0515u, 0x0151u, 0x4444u, 0x2929u, 0x1501u, 0x1111u, 0x1145u, 0x0514u,
                                     0x1249u, 0x1441u, 0x4051u};
enum { LB_M, LB_V, LB_R, LB_C, LB_REST };               /* a bar of the phrase: the motif, varied, the answer, the
                                                         * continuation, a rest */
/* (V10.6p) a riff as written (gen_tables.c BASS_ARCH's BA_RF1 ..): its codes the key's degrees from the tonic (R .. 9:
 * 0 .. 8, A -1, L -3, N 9, S -2), the tonic C4 .. B4 (the 808 cowbell's place), looped whatever the chords (the hook
 * over them, as the records: the 808 moves under it); an accent louder, a slide */
C2_IN static void gen_riff(track_t *t, uint32_t len, uint32_t ri)
{
    const barch_t *a = &BASS_ARCH[ri];
    uint32_t i, alen = 16u * a->bars;
    int32_t lo = ri == BA_RFE ? 38 : ri == BA_RF5 ? 46 : 60, tn = lo + ((gs.root - lo) % 12 + 12) % 12;   /* (the owner's
                                                         * references: EBM's mid riff D2 .. F2, phonk's cowbell G#2 .. G3: their tonics D2 ..
                                                         * C#3, A#2 .. A3) */
    uint8_t bc[32];                                     /* (V10.6z10) the riff a throw's own (gba_vary: its codes are
                                                         * the bass's: R up the octave or to the fifth, a ghost, a step moved) */
    memcpy(bc, &BA_STEP[a->at], alen);
    gq ^= gs.sec * 0x2545F491u;                         /* (a section's own) */
    gba_vary(bc, alen);
    for (i = 0; i < len; i++) {
        uint32_t c = bc[i % alen], f = c >> 4;
        int32_t n[1];
        c &= 15u;
        if (c < 2u) { if (c) dstep_tie(&t->step[i]); continue; }
        n[0] = gnd(tn, c <= 10u ? (int32_t)c - 2 : (int8_t)"\xff\xfd\x09\xfe\x00"[c - 11u]);
        gnote(&t->step[i], n, 1, f == 1u ? 114 : f == 3u ? 62 : 94, f == 2u ? SF_SLIDE : 0u);   /* (an accent, a ghost) */
    }
}
BTAPP_FN static void gen_lead(track_t *t, uint32_t len)   /* (V10.7.33: the segment's, as gen_role: its callers gated) */
{
    const ggenre_t *g = gs.g;
    uint32_t i, j, a = gs.amt[GP_LEAD], bars = (len + 15u) / 16u, style = g->lead, fam = HXF(gs.hx), legato = gs.energy < 34u ? 4u : 2u;
    gline_t L;
    gseed(GS_LEAD);
    if (style == LD_NONE) return;
    if (style >= LD_RIFF) { gen_riff(t, len, style == LD_RIFF ? gs.riff : BA_RFE); return; }
    L.k = 0;
    L.tn = 55 + ((gs.root - 55) % 12 + 12) % 12;        /* the lead's tonic (degree 0): G3 .. F#4 */
    {   /* its window, the same in every key: Bb3 .. E5 (a motif, a hook), lower for an ostinato and long notes, higher
         * for Part's line */
        int32_t lo = (style == LD_OSTINATO ? 55 : style == LD_SPARSE ? 56 : style == LD_TINTI ? 60 : 58) + gs.reg, hi = lo + 17;
        if (style == LD_OSTINATO) hi = 72 + gs.reg;
        if (style > LD_NONE) hi = lo + 26;               /* (gen6: an archetype's octave leaps whole) */
        for (L.dlo = -7; gnd(L.tn, L.dlo) < lo; L.dlo++) {}
        for (L.dhi = L.dlo; gnd(L.tn, L.dhi + 1) <= hi; L.dhi++) {}
    }
    if (style == LD_OSTINATO) {                         /* a cell of two to four notes (repeats welcome) on an euclid, the
                                                         * chord's tones on the beats, its last note lifted on the third bar */
        int8_t cl[4];
        uint32_t k = (uint32_t)grr(3, 4) + (gs.energy > 66u), rot = (uint32_t)grr(0, 3) + gs.sec, nc = (uint32_t)grr(2, 4), q = 0, bre = 0, keep = 0xFFFFu;
        int32_t d = gl_near(&L, grr(0, 4), 0, 1);
        for (j = 0; j < nc; j++) {
            static const uint8_t W[5] = {25, 45, 20, 0, 10};   /* (a repeat, a step, a third, -, a fourth) */
            uint32_t m = gpickw(W, 5);
            if (j + 1u == nc && !m && cl[0] == d && (j < 2u || cl[1] == d)) m = 1;   /* (two notes at least) */
            cl[j] = (int8_t)d;
            d += (gch(50) ? 1 : -1) * (int32_t)m;
            if (d < L.dlo + 1 || d > L.dhi - 2) d -= 2 * (d > L.dhi - 2 ? (int32_t)m : -(int32_t)m);   /* (inside, off the
                                                         * window's edges: room for the chords' moves) */
        }
        for (j = 0; j < 16u; j++) if (j % 4u && gr() % 100u >= 50u + a / 2u) keep &= ~(1u << j);   /* (the same holes a bar) */
        for (i = 0; i < len; i++) {
            uint32_t b = i / 16u;
            int32_t dd, sh = (int32_t)gchord(i)->deg - (int32_t)gchord(0)->deg;
            if (i % 16u == 0u) bre = b % 4u == 3u && gch(50);   /* (the fourth bar: a breath, its second half) */
            if (!euclid(i % 16u, k, 16, rot)) continue;
            if (bre && i % 16u >= 8u) continue;
            if (!((keep >> (i % 16u)) & 1u)) continue;
            sh = (sh + 10) % 7 - 3;                     /* (-3 .. 3: the nearest way) */
            dd = cl[q % nc] + sh + (b % 4u == 2u && q % nc == nc - 1u ? 1 : 0);
            if (i % 4u == 0u || !gl_pal(dd)) dd = gl_near(&L, dd, i, 0);
            gl_add(&L, i, dd, q % nc == 0u ? 98 : 82, 0);
            if (gch(12) && L.k) L.n[L.k - 1u].fl = 1;
            q++;
        }
        gl_write(t, &L, len, 1);
        return;
    }
    if (style > LD_NONE) {                              /* (gen6) an archetype's motif (gen_tables.c LD_CELLS) */
        const gcell_t *c = &LD_CELLS[style == LD_EBM && gch(50) ? 2u : style - LD_EBM];   /* (V10.6n: EBM's two shouts) */
        int32_t o = -14, lo = c->d[0] < c->d[1] ? c->d[0] : c->d[1];
        uint32_t q = 0;
        while (lo + o < L.dlo) o += 7;                   /* (the motif from the window's floor: its octave whole) */
        for (i = 0; i < len; i += c->every, q++) {
            int32_t sh = (int32_t)gchord(i)->deg - (int32_t)gchord(0)->deg, dd;
            sh = (sh + 10) % 7 - 3;                     /* (-3 .. 3: the nearest way) */
            dd = c->d[q % 4u] + o + sh + ((i / 16u) % 4u == 3u && q % 4u == 3u);   /* (as written: the fourth too) */
            gl_add(&L, i, dd, q % 4u ? 88u : 100u, 1);   /* (locked: the voice leading leaves it) */
            if (L.k) L.n[L.k - 1u].len = c->hold;
        }
        gl_write(t, &L, len, 1);
        return;
    }
    if (style == LD_MECH) {                             /* a machine's figure on an euclid, moved with the chord */
        static const int8_t MT[4][8] = {{0, 1, 2, 1, 0, 2, 4, 2}, {4, 4, 2, 1, 2, 2, 0, -1}, {0, 0, 4, 3, 2, 1, 2, 0}, {7, 6, 4, 4, 2, 4, 5, 4}};
        const int8_t *mt = MT[gr() % 4u];
        uint32_t k = (uint32_t)grr(4, 6) + (gs.energy > 66u), rot = (uint32_t)grr(0, 3), idx, q;
        int32_t oo = 0, o, best = 99;
        for (o = -7; o <= 7; o += 7) {                  /* (the figure's octave: the most of it inside the window) */
            int32_t c = 0;
            for (q = 0; q < 8u; q++) c += mt[q] + o < L.dlo || mt[q] + o > L.dhi;
            if (c < best) { best = c; oo = o; }
        }
        for (i = 0; i < len; i++) {
            int32_t dd, sh;
            if (!euclid(i % 16u, k, 16, rot)) continue;
            for (q = 0, idx = 0; q < i % 16u; q++) idx += euclid(q, k, 16, rot);
            sh = (int32_t)gchord(i - i % 16u)->deg - (int32_t)gchord(0)->deg;
            sh = (sh + 10) % 7 - 3;                     /* (-3 .. 3: the nearest way) */
            dd = mt[idx % 8u] + sh + oo;
            if (i % 4u == 0u || !gl_pal(dd)) dd = gl_near(&L, dd, i, 0);
            gl_add(&L, i, dd, 92, 0);
        }
        gl_write(t, &L, len, 1);
        return;
    }
    if (style == LD_SPARSE || style == LD_TINTI) {      /* long notes (SPARSE: a guide-tone line, each the chord tone
                                                         * nearest the last, now and then a short figure stepping into it;
                                                         * TINTI: Part's line, stepwise, a chord tone on each long note) */
        int32_t d = gl_near(&L, style == LD_TINTI ? grr(2, 5) : 2, 0, 1), dir = gch(50) ? -1 : 1;
        uint32_t fig = style == LD_SPARSE && gch(55), off = style == LD_SPARSE && gch(40) ? 4u : 0u, nlong = 0;
        for (i = 0; i < len; i += 8u) {
            uint32_t b = i / 16u, at = i + off, hold, last = i + 8u >= len;
            if (at >= len) break;
            if (style == LD_SPARSE && ((i % 16u && gr() % 100u >= a) || (b % 2u == 1u && gch(40))) && !last) continue;
            if (style == LD_SPARSE && nlong) {
                int32_t e, k2;                          /* (moving on: the next chord tone that way, a step or a
                                                         * third; the same note only now and then) */
                if (d + 2 * dir < L.dlo || d + 2 * dir > L.dhi) dir = -dir;
                for (k2 = 1, e = d; k2 <= 3; k2++) if (gl_ct(d + dir * k2, at)) { e = d + dir * k2; break; }
                if (e == d || (gl_ct(d, at) && gch(15))) e = gl_near(&L, d, at, dir);
                d = e;
                if (gch(35)) dir = -dir;
            } else if (style == LD_SPARSE) {
                d = gl_near(&L, d, at, 1);              /* (the first: a chord tone near the third) */
            } else if (i % 16u == 0u) {                 /* (TINTI: the bar's long note a chord tone a step or a third
                                                         * on; its second a step on, passing) */
                int32_t e = d + dir;
                if (e < L.dlo + 1 || e > L.dhi - 1) { dir = -dir; e = d + dir; }
                d = gl_ct(e, at) ? e : gl_ct(e + dir, at) ? e + dir : gl_near(&L, e, at, dir);
            } else {
                at = i + 2u;                            /* (off the beat: a passing note) */
                d += dir;
                if (d < L.dlo || d > L.dhi) { dir = -dir; d += 2 * dir; }
            }
            if (last) d = gl_cad(&L, d, at, 1);         /* (the loop closes on the tonic) */
            hold = style == LD_TINTI ? 6u : 12u - (gs.energy > 66u ? 4u : 0u) - off;
            if (fig && gch(60) && nlong) {              /* the figure: one or two short notes stepping into the long one */
                uint32_t q, nf = (uint32_t)grr(1, 2);
                int32_t s = gch(50) ? 1 : -1;
                for (q = 0; q < nf && at + q * 2u + 2u < len; q++) gl_add(&L, at + q * 2u, d + s * (int32_t)(nf - q), 76, 0);
                at += nf * 2u;
                hold = hold > nf * 2u ? hold - nf * 2u : 2u;
            }
            if (at >= len) break;
            gl_add(&L, at, d, 84, last);
            if (L.k) L.n[L.k - 1u].len = (uint8_t)hold;
            nlong++;
        }
        gl_write(t, &L, len, 2);
        return;
    }
    {   /* MOTIF, HOOK */
        static const uint8_t TPL[6][4] = {{LB_M, LB_V, LB_M, LB_V},    /* a period: open, closed */
                                          {LB_M, LB_M, LB_C, LB_V},    /* a sentence */
                                          {LB_M, LB_M, LB_R, LB_V},    /* A A B A' */
                                          {LB_M, LB_M, LB_M, LB_V},    /* the hook: A A A A' */
                                          {LB_M, LB_R, LB_M, LB_R},    /* call and response */
                                          {LB_M, LB_REST, LB_M, LB_V}};/* the dub's: space */
        static const int8_t ARCH[6][4] = {{0, 0, 1, 0}, {0, 0, 2, 0}, {0, 0, 1, 0}, {0, 0, 0, 0}, {0, 0, 1, 0}, {0, 0, 0, 0}};
        uint8_t at[8], used[16] = {0};
        int8_t mo[8];
        uint32_t k = 3u + gs.complex / 40u + (a > 60u), nc = 0, tpl, op = gr() % 5u, ct = gr() % 4u;   /* (op: the varied
                                                         * bar's: 0 TRUNC, 1 RETRO, 2 END moved, 3 ORN, 4 AUG) */
        int32_t anchor, d = 0, pv = 0, base0;
        uint32_t cell = GL_CELL[gr() % 12u];
        if (a < 35u && k > 3u) k--;
        if (k > 6u) k = 6u;
        tpl = style == LD_HOOK ? (gch(65) ? 4u : 2u) :
              fam == HF_LOOP ? (gch(60) ? 3u : 5u) :
              fam == HF_POP ? (gr() % 3u == 0u ? 1u : gch(50) ? 0u : 4u) :
              fam == HF_JAZZY ? (gch(40) ? 1u : gch(50) ? 2u : 0u) : (gch(50) ? 0u : 1u);
        if (gs.sec) { op = (op + gs.sec) % 5u; tpl = (tpl + gs.sec) % 6u; }   /* (V10.6z10) a section's development of the
                                                         * same motif: another of the varied bar's operators (TRUNC RETRO
                                                         * END ORN AUG), another phrase (the answer inverted, call and
                                                         * response, space) */
        for (i = 0; i < 16u; i++) if ((cell >> i) & 1u) { used[i] = 1; nc++; }
        while (nc > k) {                                /* (thinned: a weak onset dropped, never the first) */
            uint32_t p = 1u + gr() % 15u;
            if (used[p] && (p % 4u || gch(30))) { used[p] = 0; nc--; }
        }
        k = nc;
        for (j = 0, i = 0; i < 16u; i++) if (used[i]) at[j++] = (uint8_t)i;
        for (j = 0; j < k; j++) {                       /* the contour: steps mostly, a leap turned back by a step, the
                                                         * shape (an arch, falling, rising, a wave) leaning each move */
            if (j) {
                static const uint8_t W[4] = {8, 64, 22, 6};   /* (a repeat, a step, a third, a fourth or fifth) */
                int32_t m = (int32_t)gpickw(W, 4), dir;
                if (!m && !pv) m = 1;                   /* (never two repeats running) */
                if (m == 3) m = gch(60) ? 3 : 4;
                dir = ct == 0u ? (j <= k / 2u ? 1 : -1) : ct == 1u ? (gch(75) ? -1 : 1) : ct == 2u ? (gch(75) ? 1 : -1) : (j & 1u ? 1 : -1);
                if (pv >= 3 || pv <= -3) { m = 1; dir = pv > 0 ? -1 : 1; }   /* (the leap filled) */
                if (d + dir * m > 4 || d + dir * m < -3) dir = -dir;
                pv = dir * m;
                d += pv;
            }
            mo[j] = (int8_t)d;
        }
        {   /* the anchor: the first note a chord tone of the first chord, the motif centred in the window */
            int32_t lo = 0, hi = 0;
            for (j = 0; j < k; j++) { if (mo[j] < lo) lo = mo[j]; if (mo[j] > hi) hi = mo[j]; }
            anchor = gl_near(&L, (L.dlo + L.dhi) / 2 - (lo + hi) / 2 - 1, at[0], 1);
            if (anchor + hi > L.dhi) anchor -= 7;
            if (anchor + lo < L.dlo) anchor += 7;
            base0 = (int32_t)gchord(0)->deg;
        }
        for (i = 0; i < bars; i++) {
            uint32_t bt = bars == 1u ? LB_M : bars == 2u ? (i ? (tpl == 4u ? LB_R : LB_V) : LB_M) : TPL[tpl][i % 4u];
            uint32_t b0 = i * 16u, last = i + 1u == bars, cad = last ? 2u : (bars >= 4u && i % 4u == 1u && (tpl == 0u || tpl == 4u)) ? 1u : 0u;
            int32_t sh = (int32_t)gchord(b0)->deg - base0, arch = bars >= 4u ? ARCH[tpl][i % 4u] : 0, inv = bt == LB_R;
            uint32_t kk = k, vop = bt == LB_V ? op : 99u;
            const gch_t *bc0 = gchord(b0);
            int lit = gch(25);
            sh = (sh + 10) % 7 - 3;                     /* (-3 .. 3: the nearest way) */
            if (bt == LB_REST) continue;
            if (i && (bc0->deg == (uint32_t)base0 ? bt != LB_C : (!lit || bt == LB_C))) {   /* (0.8.3) the motif moved to this bar's
                                                         * chord the voice-led way: its first note the chord tone a step
                                                         * (or a common tone) from the line's last, a step higher into the
                                                         * climax; on the first chord again: as it was */
                int32_t first = anchor + mo[0] + arch, pd = L.k ? L.n[L.k - 1u].d : first, c = (L.dlo + L.dhi) / 2;
                int32_t want = arch > 0 ? 2 : pd > c ? -1 : 1;
                sh = gl_near(&L, pd + want, b0, want) - first;
            } else if (i && bc0->deg == (uint32_t)base0) sh = 0;
            if (bt == LB_C && !sh) sh = 1;              /* (the continuation: a sequence up) */
            if (vop == 0u && kk > 2u) kk--;             /* TRUNC: its last note left out */
            if (vop == 4u) {                            /* (AUG: the notes of its first half, two at least) */
                uint32_t q;
                for (q = 0; q < kk && at[q] < 8u; q++) {}
                if (q >= 2u) kk = q; else vop = 99u;
            }
            {   /* the bar's octave: inside the window, its first note nearest the line's last (never a note folded alone) */
                int32_t o, bo = 0, bc = 0x7FFF, pd = L.k ? L.n[L.k - 1u].d : anchor;
                for (o = -7; o <= 7; o += 7) {
                    int32_t cst = 0, e;
                    for (j = 0; j < kk; j++) {
                        e = anchor + (inv ? -mo[j] + 2 * mo[0] : mo[j]) + sh + arch + o;
                        cst += (e < L.dlo || e > L.dhi) * 5;
                    }
                    e = anchor + mo[0] + sh + arch + o - pd;
                    cst += 2 * (e < 0 ? -e : e);
                    if (cst < bc) { bc = cst; bo = o; }
                }
                sh += bo;
            }
            for (j = 0; j < kk; j++) {
                uint32_t pos = b0 + (vop == 4u ? at[j] * 2u : at[j]);   /* AUG: its first half's rhythm doubled */
                int32_t mj = vop == 1u ? mo[kk - 1u - j] - mo[kk - 1u] + mo[0] : mo[j];   /* RETRO: its notes backwards
                                                         * from its first (the rhythm kept) */
                int32_t dd = anchor + (inv ? -mj + 2 * mo[0] : mj) + sh + arch;
                if (vop == 4u && at[j] >= 8u) break;
                int strong = at[j] % 8u == 0u || j == 0u, dir = j ? (mo[j] > mo[j - 1] ? 1 : -1) : 0;   /* (beats 1 and 3:
                                                         * a chord tone; 2 and 4 one too, or a passing note, below) */
                if (bt == LB_C && at[j] >= 8u) continue;
                if (pos >= len) break;
                if (vop == 2u && j + 1u == kk) dd += gch(50) ? 1 : -1;   /* END moved */
                if (j && (mo[j] - mo[j - 1] >= 3 || mo[j - 1] - mo[j] >= 3)) dir = -dir;   /* (after a leap: the chord tone
                                                         * on its near side, the leap never widened) */
                if (strong && !gl_ct(dd, pos)) dd = gl_near(&L, dd, pos, inv ? -dir : dir);
                else if (!gl_pal(dd)) dd = gl_near(&L, dd, pos, dir);
                if (cad && j + 1u == kk) dd = gl_cad(&L, dd, pos, cad == 2u);
                if (vop == 3u && j + 1u == kk && at[j] >= 2u && (!L.k || L.n[L.k - 1u].at + 1u < pos - 1u))
                    gl_add(&L, pos - 1u, dd + (gch(50) ? 1 : -1), 70, 0);   /* ORN: a neighbour into the last note */
                gl_add(&L, pos, dd, (strong ? 96u : 82u) + (arch > 0 ? 6u : 0u), cad && j + 1u == kk);
                if (gch(8) && L.k) L.n[L.k - 1u].fl = 1;
                if (cad == 2u && j + 1u == kk && L.k) {  /* (the close held, a breath after it) */
                    uint32_t end = b0 + 14u < len ? b0 + 14u : len - 1u;
                    L.n[L.k - 1u].len = (uint8_t)(end > pos ? end - pos : 0u);
                }
            }
            if (bt == LB_C) {                           /* the continuation: the motif's first half twice, the second a
                                                         * step higher (the climax) */
                for (j = 0; j < kk; j++) {
                    uint32_t pos = b0 + 8u + at[j];
                    int32_t dd = anchor + mo[j] + sh + arch + 1;
                    if (at[j] >= 8u) break;
                    if (pos >= len) break;
                    if ((at[j] % 4u == 0u || j == 0u) && !gl_ct(dd, pos)) dd = gl_near(&L, dd, pos, 1);
                    gl_add(&L, pos, dd, at[j] % 4u ? 84u : 98u, 0);
                }
            }
        }
        gl_write(t, &L, len, legato);
    }
}

/* ------------------------------------------------------------------------------------------------- texture --- */
BTAPP_FN static void gen_texture(track_t *t, uint32_t len)   /* (V10.7.34: the segment's, as gen_role) */
{
    uint32_t i, ri = gs.g->tex;
    int32_t n[1], lo = ri == SR_DRONE || ri == SR_SUB || ri == SR_NOISE || ri == SR_TEXTURE ? 43 : 55;   /* (an organ, a
                                                         * choir, strings: above the bass) */
    gseed(GS_TEX);
    for (i = 0; i < len; i += 16u) {
        const gch_t *c = gchord(i);
        if (i && gch(45)) continue;
        n[0] = gtone(c, gch(30) ? 4 : 0, lo);
        gnote(&t->step[i], n, 1, 72, 0);
        dhold(t, i, gs.g->form == FM_ARC ? 63 : 15, len);
    }
}

/* (0.9.9-gen1) a value from a packed range (gen_tables.c GR, GR4) */
static int16_t grg(uint32_t b, uint32_t u) { return (int16_t)grr((int32_t)(b >> 4) * (int32_t)u, (int32_t)(b & 15u) * (int32_t)u + (int32_t)u - 1); }

#define GVIB_RLO 88                                     /* (0.9.9-gen2) a vibrato's RATE: 5.1 .. 6.3 Hz (params.c F_LFOHZ) */
#define GVIB_RHI 92
static int16_t gnear(int32_t c, int32_t w) { return (int16_t)(c ? clamp(grr(c - w, c + w), 0, 127) : 0); }
/* (0.9.9-gen1) a role's sound as its archetype has it (gen_tables.c RECIPE): the archetype's engine and preset (a bass
 * its first two options only: the archetype's engine), the engine's knobs a little their own, then the archetype's
 * targets in the engine's parameters (the wave, the filter, its envelope, the amp envelope, glide, drive, chorus) */
static const uint8_t GEN_WAVE_PRESETS[RL_N][3] = {
    {0, 0, 0}, {4, 4, 4}, {2, 7, 1}, {3, 1, 6}, {1, 6, 3}, {5, 7, 2}
};
static const uint8_t GEN_MATH_PRESETS[RL_N][3] = {
    {0, 0, 0}, {4, 4, 4}, {5, 11, 3}, {6, 8, 3}, {7, 3, 6}, {0, 1, 2}
};
/* Formula families chosen by musical role. Tonal families keep an integer
 * harmonic root; BYTE's independent high bits follow the song, not note pitch. */
static const uint8_t GEN_FLOAT_ROLE[RL_N][3] = {
    {0,0,0}, {19,10,27}, {11,19,28}, {10,12,27}, {10,24,27}, {6,12,28}
};
static const uint8_t GEN_WAVE_ROLE[RL_N][3] = {
    {0,0,0}, {0,5,8}, {1,8,14}, {1,5,7}, {1,9,15}, {10,11,13}
};
static const uint8_t GEN_BYTE_ROLE[] = {16,17,18,20,22,23,24,27};
static void gen_formula_sound(track_t *t,uint32_t role)
{
    uint32_t complex=gs.complex,energy=gs.energy;
    if(t->eng_req==ENGI_LOFI) {
        uint32_t byte=role==RL_TEX || (role==RL_ARP && gch(gs.g->human>=40?15u:55u));
        t->p[P_E1]=byte?RW_BYTE:RW_FLOAT;t->p[P_E0]=CHIP_8BIT;
        t->p[P_E2]=4*(byte?GEN_BYTE_ROLE[gr()%NELEM(GEN_BYTE_ROLE)]:GEN_FLOAT_ROLE[role][gr()%3u]);
        t->p[P_E3]=byte?(int16_t)grr(8,40+(int32_t)complex/3):0;
        t->p[P_E4]=byte?(role==RL_ARP?6:gs.complex>65?3:9):role==RL_PAD?15:role==RL_BASS?12:9;
        t->p[P_KEY]=1; /* pitched low bits, tempo-locked evolution */
        t->p[P_E5]=byte?(int16_t)(complex/5):0;
        t->p[P_E6]=0;t->p[P_E7]=0;t->p[P_CAOS]=byte?(int16_t)(complex/6):0;
        if(byte)t->p[P_LEVEL]=role==RL_TEX?82:96;
    } else if(t->eng_req==ENGI_WAVE) {
        t->p[P_E0]=GEN_WAVE_ROLE[role][gr()%3u];
        t->p[P_E1]=(int16_t)grr(18,38+(int32_t)energy/2);
        t->p[P_E2]=WW_OFF;t->p[P_E3]=0;
        t->p[P_E4]=GEN_WAVE_ROLE[role][gr()%3u];
        t->p[P_E5]=role==RL_PAD?28:12;t->p[P_E6]=role==RL_PAD?18:0;
        t->p[P_E7]=role==RL_BASS?48:0;t->p[P_CAOS]=role==RL_TEX?(int16_t)(complex/3):0;
    }
}
C2_IN static __attribute__((noinline)) void gen_sound(track_t *t, uint32_t role, uint32_t ri)
{
    const grecipe_t *r = &RECIPE[ri];
    /* Native BYTE recipes, indexed by musical role, not retired FM preset
     * numbers. Every choice is a real preset of its actual engine. */
    uint32_t e = gch(role == RL_PAD ? 65 : role == RL_TEX ? 25 : 50) ? ENGI_WAVE : ENGI_LOFI;
    uint32_t i, ft = r->ft & 7u, pre;
    pre = (e == ENGI_WAVE ? GEN_WAVE_PRESETS : GEN_MATH_PRESETS)[role][gr() % 3u];
    if ((role == RL_PAD || role == RL_TEX) && (gp.seed * 2654435761u + gi_v11(gs.gi)) >> 30 == 1u) {   /* (v1.1b9) a piece in four
                                                         * (its seed's, the generator's draws untouched): the chords and
                                                         * the texture HIVE's (v1.4.4: VIDRIO ARCO SIMPATIA by the genre),
                                                         * SPREAD by COMPLEX, the delay's send by the genre's space */
        e = ENGI_HIVE;
        pre = (role == RL_PAD ? 0x354u : 0x543u) >> (4u * (gi_v11(gs.gi) % 3u)) & 15u;
    }
    set_engine_of(t, e);
    apply_preset_to(t, pre);
    /* Tonal parts follow their notes; formula textures follow the transport.
     * Keep the preset's algorithm and loop intact: these define its tuning. */
    t->p[P_KEY] = (int16_t)(role == RL_TEX ? 1 : 0);
    t->p[P_CAOS] = (int16_t)(role == RL_TEX ? gs.complex * 48u / 100u : 0);
    if (e == ENGI_HIVE) {                               /* (its DRONE the preset's: the chords one drone, STOP lets it go) */
        t->p[P_E1] = (int16_t)(10u + gs.complex / 3u);
        t->p[P_DLY] = (int16_t)(8u + gs.g->wet * 3u / 8u);
    }
    if (role == RL_BASS)                                /* (VEL) the bass 75 %: evener, as the owner wants a */
        t->p[P_TVEL] = 96;                              /* bass, its ghosts ('x' 'g') still softer, ACCENTs 127 */
    for (i = 0; i < 8u; i++) {                          /* (a sixteenth of each range: still that sound, a bit its own) */
        const param_desc_t *d = track_desc(t, P_E0 + i);
        if (e == ENGI_LOFI && (i == 2u || i == 4u || i == 7u)) continue;
        int32_t span = (d->max - d->min) / 16;
        if (!d->label || d->label[0] == '-' || d->max <= d->min || d->fmt == F_ENUM || d->names || !span) continue;   /* (the
                                                         * GENE mix pass: a list's never: FM6's ALG and SLOT moved by it took
                                                         * another patch, an empty bank slot, the bass 36 dB gone) */
        if (d->fmt == F_SEMI) {                         /* (V10.38) an interval: consonant (0, 4th, 5th, octave) */
            t->p[P_E0 + i] = (int16_t)(gch(25) ? semi_pick(gr(), d->min, d->max) : clamp(semi_snap(t->p[P_E0 + i]), d->min, d->max));
            continue;
        }
        t->p[P_E0 + i] = (int16_t)clamp(t->p[P_E0 + i] + grr(-span, span), d->min, d->max);
    }
    t->p[P_ATK] = grg(r->atk, 8); t->p[P_DEC] = grg(r->dec, 8); t->p[P_SUS] = grg(r->sus, 8); t->p[P_REL] = grg(r->rel, 8);
    {   /* (gen3) the envelope by the role, whatever the archetype (gen_tables.c ENV_RULE): a lead never at full sustain, a
         * pluck or a stab short, a held pad slow in and out */
        const uint8_t *er = ENV_RULE[role == RL_LEAD ? ((r->sus & 15u) < 7u) : role == RL_ARP ? 1 : role == RL_BASS ? 4 : role != RL_PAD ? 5 :
                                     GSTAB(gs.g->pads) ? 2 : ((0x103u >> gs.g->pads) & 1u) || gs.g->wet >= 70u ? 3 : 5];   /* (held: HOLD SWELL
                                                         * DRONE; JIANT FM V10.8.46: a wet genre's other chords too) */
        for (i = 0; i < 4u; i++)
            t->p[P_ATK + i] = (int16_t)clamp(t->p[P_ATK + i], (er[i] >> 4) * 8, (er[i] & 15u) * 8 + 7);
    }
    if (ft != 7u) {
        int32_t cut = grg(r->cut, 8), res = grg(r->res, 8);
        if (role == RL_BASS) cut += 20;    /* (a bass: only its fizz taken) */
        if (gs.g->human >= 40u && role != RL_BASS) cut += 10;   /* (a band: air) */
        if (gs.energy > 66u) cut += 6;
        t->p[P_FTYPE] = (int16_t)ft;
        t->p[P_FCUT] = (int16_t)clamp(cut, 0, 127); t->p[P_FRES] = (int16_t)res;
        t->p[P_ED_FLT] = grg(r->envf, 4);
        if (role != RL_PAD && role != RL_TEX && t->p[P_ED_FLT] < 6)   /* (gen3: the filter's envelope on a bass, a lead, an arp) */
            t->p[P_ED_FLT] = (int16_t)(12 + (gs.complex >> 3));   /* (JIANT FM V10.8.45: more of it, was 6 .. 12) */
        else if (role == RL_PAD && t->p[P_ED_FLT] < 4) t->p[P_ED_FLT] = 6;   /* (V10.8.46: a chord's filter opens with its envelope) */
    }
    if (r->lfo) {                                       /* the LFO on the filter: a slow drift, or on the beat */
        uint32_t lr = r->lfo & 15u;
        t->p[P_LWAVE] = (int16_t)(lr >= 12u || gch(70) ? 0 : 1);
        t->p[P_LRATE] = (int16_t)(lr == 12u ? -5 : lr > 12u ? 5 - (int32_t)lr : grr((int32_t)lr * 2 + 1, (int32_t)lr * 2 + 4));   /* (synced:
                                                         * 1/4 1/8 1/8T 1/16, N_LSYNC's -5 -8 -9 -10) */
        t->p[P_LD_FLT] = (int16_t)grr((int32_t)(r->lfo >> 4) * 3, (int32_t)(r->lfo >> 4) * 4);
    }
    if (role == RL_LEAD && gch(55)) {                   /* (0.6.97) a vibrato that comes in late; (0.9.9-gen2) a singer's,
                                                         * not a siren's: ~19 cents (PITCH 1), 5.1 .. 6.3 Hz, faded in over
                                                         * 160 .. 450 ms (the attack clean), the filter's LFO off under it */
        t->p[P_LWAVE] = 0; t->p[P_LRATE] = (int16_t)grr(GVIB_RLO, GVIB_RHI); t->p[P_LFADE] = (int16_t)grr(70, 84);
        t->p[P_LD_PIT] = 1; t->p[P_LD_FLT] = 0;
    } else if (role == RL_LEAD) {                       /* (gen3) else the filter moving: slow (0.1 .. 0.5 Hz), shallow */
        t->p[P_LWAVE] = 0; t->p[P_LD_PIT] = 0;
        if (t->p[P_LD_FLT] < 3 || t->p[P_LD_FLT] > 16 || t->p[P_LRATE] >= 52) { t->p[P_LRATE] = (int16_t)grr(12, 44); t->p[P_LD_FLT] = (int16_t)grr(3, 8); }   /* (V10.6p:
                                                         * a preset's own fast or deep one too: VOICE's CHANT, the flutes) */
    } else if (role == RL_PAD && GSTAB(gs.g->pads) && gch(GG_MUT(GGR) ? 70 : 40)) {   /* (gen3) a stab's filter swept over
                                                         * 2 or 4 bars (Basic Channel, the hypnotic stabs) */
        t->p[P_LWAVE] = 0; t->p[P_LRATE] = (int16_t)(gch(50) ? -1 : -2); t->p[P_LD_FLT] = (int16_t)grr(8, 16);
    } else if (role == RL_PAD && gch(35)) {             /* (a pad breathing: a slow tremolo or a slow pan) */
        if (gch(50)) { t->p[P_LWAVE] = 0; t->p[P_LRATE] = (int16_t)grr(6, 18); t->p[P_LD_AMP] = (int16_t)grr(12, 30); }
        else { t->p[P_APDEP] = (int16_t)grr(25, 55); t->p[P_APSYNC] = 1; t->p[P_APRATE] = (int16_t)grr(1, 3); }
    } else if (role == RL_ARP && gch(40)) {             /* (an arp moving across the stereo on the beat) */
        t->p[P_APDEP] = (int16_t)grr(30, 70); t->p[P_APSYNC] = 1; t->p[P_APRATE] = (int16_t)grr(3, 5);
    }
    if (role == RL_ARP) t->p[P_LD_PIT] = 0;             /* (V10.6z10: another preset's pad drift never on an arp) */
    t->p[P_DIST] = (int16_t)(role == RL_BASS || gch(70) ? gnear((int32_t)(r->dc >> 4) * 4, 12) : 0);   /* (V10.6z10: 12 and
                                                         * 14 either way, were 8 and 10) */
    t->p[P_DTYPE] = (int16_t)(gch(70) ? 0 : 2);
    t->p[P_CHOR] = gnear((int32_t)(r->dc & 15u) * 4, 14);
    t->p[P_GLIDE] = gnear((int32_t)(r->ft >> 3) * 4, 6);
    t->p[P_VOICE] = (int16_t)r->voice;
    t->p[P_DETUNE] = (int16_t)(ri == SR_REESE || ri == SR_WALL || ri == SR_HOOVER ? grr(30, 60) : gnear(t->p[P_DETUNE], 6));   /* (V10.6z10:
                                                         * the preset's own a little moved) */
    if (ri == SR_GTR || ri == SR_DRONE) {               /* (a tremolo: AUTO PAN on the beat) */
        t->p[P_APDEP] = (int16_t)grr(30, 60); t->p[P_APSYNC] = 1; t->p[P_APRATE] = (int16_t)grr(4, 6); t->p[P_APWAVE] = (int16_t)(ri == SR_GTR ? 3 : 0);
    }
    t->p[P_LEVEL] = (int16_t)(e != ENGI_WAVE ? 112 : role == RL_BASS ? 88 : 104);   /* (the owner, again: WAVE "too loud",
                                                         * its bass 3 dB more, its other parts 4 dB down) */   /* native presets: no inherited FM loudness trims;
                                                         * (the owner: "WAVE basses far too loud") a WAVE bass 9 dB down,
                                                         * ~10 dB over a MATH one's at one LEVEL (its SUB, its frames) */
    gen_formula_sound(t,role);
}
/* (0.9.9-gen2) the owner: the drums "eat the rest of the sounds": every lane's DECAY shorter, twice a nibble a lane
 * (KICK SNARE CLAP HATC HATO TOM RIM BELL: -12 0 -8 -6 -12 -14 -4 -6; the snare shortened below), a constant (not a
 * table: the pinned sound's .rodata stays where it is) */
#define DX_SHORT(l) (2 * (int32_t)((0x32763406u >> (4u * (l))) & 15u))
C2_IN static __attribute__((noinline)) void gen_kit(track_t *t)
{
    const gkit_t *k = &KIT[gs.g->kit];
    uint32_t l, i;
    for (l = 0; l < 8u; l++) {
        const dx_lane_t *D = &DX_KIT_DEF[l];
        dx_lane_t *L = &dx_kit[l];
        L->mode = D->mode;
        for (i = 0; i < DXP_N; i++) {
            int32_t j = grr(-6, 6) * (int32_t)gs.complex / 100;
            int32_t o = k->d[l][i] + j;
            if (i == DXP_DECAY) o -= DX_SHORT(l);       /* (0.9.9-gen2) shorter: room for the bass and the lead */
            if (i == DXP_PMOD || i == DXP_COLOR) o = (o > 0 ? o / 2 : o) - (i == DXP_PMOD ? (D->a[i] + D->b[i]) / 8 : 0);
            L->a[i] = (uint8_t)clamp(D->a[i] + o, 0, 127);   /* (.. and less of the pitch sweep and the FM / drive:
                                                         * the kits' own offsets halved, the factory sweep an eighth less) */
            L->b[i] = (uint8_t)clamp(D->b[i] + o, 0, 127);
        }
    }
    dx_glue = (uint8_t)(GG_GLUE(GGR) * 4u);                /* (0.9.9-gen1) DRUM-X GLUE where the genre bus-compresses */
    {   /* (0.6.94) the snare a snare (it came out tonal): mostly noise, shorter, less of the pitch sweep, the noise's
         * band a little brighter, and its own FEEDBK on top of the LAYER */
        dx_lane_t *S = &dx_kit[DV_SNARE];
        int32_t nz = grr(26, 40), dc = grr(10, 18), pm = grr(8, 14), cl = grr(4, 10);
        S->a[DXP_NOISE] = (uint8_t)clamp(S->a[DXP_NOISE] + nz, 0, 127); S->b[DXP_NOISE] = (uint8_t)clamp(S->b[DXP_NOISE] + nz, 0, 127);
        S->a[DXP_DECAY] = (uint8_t)clamp(S->a[DXP_DECAY] - dc, 0, 127); S->b[DXP_DECAY] = (uint8_t)clamp(S->b[DXP_DECAY] - dc, 0, 127);
        S->a[DXP_PMOD] = (uint8_t)clamp(S->a[DXP_PMOD] - pm, 0, 127); S->b[DXP_PMOD] = (uint8_t)clamp(S->b[DXP_PMOD] - pm, 0, 127);
        S->a[DXP_COLOR] = (uint8_t)clamp(S->a[DXP_COLOR] + cl, 0, 127); S->b[DXP_COLOR] = (uint8_t)clamp(S->b[DXP_COLOR] + cl, 0, 127);
        dx_lay[DV_SNARE] = (uint8_t)(DX_LAY_L(DX_LAY_DEF[DV_SNARE]) | ((uint32_t)grr(2, 4) << 4));   /* (gen2: FEEDBK 2..4, was 3..6) */
        dw_snr[0] = (uint8_t)(20 + pm * 3);             /* (v1.4b2) its SNARE layer from the same dice (no new ones: */
        dw_snr[1] = (uint8_t)(60 + cl);                 /*  the songs as they were): BODY 44..62, TUNE, WIRES 56..70 */
        dw_snr[2] = (uint8_t)(30 + nz);
        dw_snr[3] = (uint8_t)(18 + dc * 3);
    }
    {   /* (0.6.97) the snare and the clap into the reverb (the kit's space), the rim into the delay where the genre is
         * wet (dub, dub techno ..): the kit's own SENDs (eng_drum.c dx_snd) */
        int32_t wet = (int32_t)gs.g->wet, rv = clamp((12 + grr(0, 16)) * (40 + wet) / 100, 6, 63);   /* (gen2: drier) */
        dx_snd[DV_SNARE] = (uint8_t)((3u << 6) | (uint32_t)rv);
        dx_snd[DV_CLAP] = (uint8_t)((3u << 6) | (uint32_t)clamp(rv + grr(-6, 10), 6, 63));
        dx_snd[DV_RIM] = (uint8_t)(wet >= 60 ? (2u << 6) | (uint32_t)grr(20, 45) : 0u);
        dx_snd[DV_HATO] = (uint8_t)(wet >= 70 && gch(50) ? (3u << 6) | (uint32_t)grr(8, 20) : 0u);
    }
    for (l = DV_HATC; l <= DV_HATO; l++) {               /* (0.6.94) the hats: a band-pass high up, more noise in them */
        dx_lane_t *H = &dx_kit[l];
        int32_t nz = grr(18, 28), cl = grr(10, 18);
        H->mode = (uint8_t)((H->mode & ~0x0Cu) | (DXF_BP << 2));
        H->a[DXP_NOISE] = (uint8_t)clamp(H->a[DXP_NOISE] + nz, 0, 127); H->b[DXP_NOISE] = (uint8_t)clamp(H->b[DXP_NOISE] + nz, 0, 127);
        H->a[DXP_COLOR] = (uint8_t)clamp(H->a[DXP_COLOR] + cl, 0, 127); H->b[DXP_COLOR] = (uint8_t)clamp(H->b[DXP_COLOR] + cl, 0, 127);
    }
    {   /* (V10.7.8, the owner: "a guiro", "percs") the latin kits' percussion, the factory LATIN PERC's: CUMBIA's
         * llamador, GUIRO (the filter GR, its stroke a throw's own), maracas, conga and clave; REGGAETON's conga and
         * clave; BAILE FUNK's "tcha" the llamador's high tom shot on the clap's lane (its "tum" the kit's tom, both
         * driven: GSP_HEAVY) */
        uint32_t d = gs.g->drum, lo = d == DM_CUMBIA || d - DM_CUMB2 < 2u || d - DM_BAILE < 2u ? DV_CLAP : d == DM_REGG || d == DM_REGG2 ? DV_TOM : DV_BELL;
        uint32_t hi = d - DM_BAILE < 2u ? DV_HATC : DV_BELL;
        memcpy(&dx_kit[lo], &DX_KITS[DXK_LATIN].lane[lo], (hi - lo) * sizeof dx_kit[0]);   /* (none: DV_BELL) */
        memset(&dx_lay[lo], 0, hi - lo);
        if (hi - lo == 5u) dx_kit[DV_HATC].a[DXP_PMOD] = (uint8_t)grr(96, 116);   /* (CUMBIA: the guiro's SCRAPE) */
    }
    t->p[P_E0] = (int16_t)grr(40, 88);                  /* MORPH */
    dw_ktone = (int8_t)(clamp(70 + k->tone - (gp.seed % 3u ? 13 : 25), 0, 127) - 64);   /* (V10.7.29, the owner: every
                                                         * throw's TONE ~10 % down by hand, "or even 20 in some cases": 13
                                                         * under, a seed's third 25; FEEDBK: the kit's TONE, was WAVE) */
    t->p[P_E2] = 0;                                     /* (FEEDBK: clean) */
    t->p[P_E3] = (int16_t)clamp(54 + k->decy, 0, 127);   /* (the owner: "too long": 10 shorter) */
    t->p[P_E4] = (int16_t)clamp(64 + k->nois, 0, 127);
    t->p[P_E7] = (int16_t)clamp(k->drv / 3 + (gs.g->spec & GSP_HEAVY ? grr(10, 20) : 0), 0, 127);   /* (gen2: the kit's
                                                         * DRIVE; V10.6p: a heavy genre's driven harder; the owner, "broken,
                                                         * too much distortion": a third, a heavy one's half) */
    t->p[P_FTYPE] = 0;
    t->p[P_FCUT] = (int16_t)grr(gs.g->human >= 40u ? 122 : 114, 127);   /* (V10.6w, the owner: the drums' brightness
                                                         * open: 8.4 .. 16 kHz, a band's 12.5 .. 16; was 5 .. 11) */
    t->p[P_FRES] = (int16_t)grr(0, 14);
    t->p[P_LN3] = (int16_t)(gs.g->hats == HC_MACHINE ? 112 : 118);   /* (the hats a little under) */
    t->p[P_LN4] = 118;
    t->p[P_LN6] = t->p[P_LN7] = 110;
    if (gclub()) {                                      /* (gen5) the kick in front: the rest of the kit under it */
        t->p[P_LN0] = 127;
        t->p[P_LN1] = 104;
        t->p[P_LN2] = 110;
        t->p[P_LN3] = 98;
        t->p[P_LN4] = 106;
        t->p[P_LN6] = t->p[P_LN7] = 100;
    }
}
/* (JIANT FM V10.8.46, the owner: "every part its timbre, and modulations, parameters that evolve, a story in the sound:
 * it is not only placing notes") a melodic part never still, a LOOP's too: its LFO where no vibrato has it, slow and free
 * of the notes (PHASE FREE: 5 .. 20 s, a part its own period, no bar's), on the filter where nothing moved it and on the
 * shape with it (the bass: its filter alone); the part across the stereo over four bars or two (the bass in the middle);
 * a lead's and an arp's note its envelope on the shape too. gen_mix's last */
static const uint8_t GFT[2][6] = {{FT_BP, 62, 78, 24, 56, 3}, {FT_HP, 30, 42, 0, 20, 0}};   /* (type, cut, res, level down) */
C2_IN static __attribute__((noinline)) void gen_evolve(track_t *t, uint32_t r)
{
    uint32_t k = (uint32_t)(t - trk), j, lp = 0, w;
    int16_t *p = t->p;
    if (r == RL_DRUM || r >= RL_N) return;
    if (!p[P_LD_PIT] && !p[P_LD_FLT] && !p[P_LD_AMP]) {
        p[P_LWAVE] = (int16_t)(k & 1u ? LW_DRIFT : LW_SIN); p[P_LRATE] = (int16_t)(1u + 4u * r + (gs.root & 3u));
        p[P_LPHASE] = -1; p[P_LFADE] = 0;
        p[P_LD_FLT] = (int16_t)(r == RL_BASS ? 5 : 9);
    }
    if (r == RL_BASS) return;                           /* (the bass: its filter alone, its weight and its own TYPE kept) */
    if (!p[P_LD_PIT] && !p[P_LD_SHP]) p[P_LD_SHP] = 12;
    if (!p[P_APDEP]) { p[P_APDEP] = (int16_t)(12u + 4u * r); p[P_APSYNC] = 1; p[P_APRATE] = (int16_t)(k & 1u); }
    if (!p[P_ED_SHP] && r - RL_LEAD < 2u) p[P_ED_SHP] = (int16_t)(2u * r + 4u);
    if (p[P_FTYPE] >= FT_COMB && p[P_FTYPE] < FT_LP24H) return;   /* (fmgen45, the owner: "the chords all filtered the
                                                         * same, the low end muddy") a melodic part its own filter TYPE, a
                                                         * piece's and a part's: BP in the mids (~0.6 .. 1.3 kHz, some
                                                         * resonance) the most, then HP under ~130 .. 300 Hz (the bass's lows
                                                         * left to it), LP only where no part before it is one; a BP part a
                                                         * little lower; COMB's as the sound has it */
    for (j = 0; j < k; j++)
        lp |= gs.role[j] - 2u < 4u && gs.act[gs.role[j]] && (trk[j].p[P_FTYPE] == FT_LP || trk[j].p[P_FTYPE] >= FT_LP24H);
    w = gr() % (lp ? 85u : 100u);
    if (w < 85u) {
        const uint8_t *q = GFT[w >= 50u];
        p[P_FTYPE] = q[0]; p[P_FCUT] = (int16_t)grr(q[1], q[2]); p[P_FRES] = (int16_t)grr(q[3], q[4]); p[P_LEVEL] -= q[5];
    } else if (p[P_FTYPE] < FT_LP24H) p[P_FTYPE] = FT_LP;
}
/* the mix and the humanity of a role */
C2_IN static __attribute__((noinline)) void gen_mix(track_t *t, uint32_t r)
{
    const ggenre_t *g = gs.g;
    int32_t wet = (int32_t)g->wet + (gs.energy < 34 ? 20 : gs.energy > 66 ? -15 : 0), hum = (int32_t)(gs.human);
    static const uint8_t HV[RL_N] = {20, 25, 45, 60, 35, 40}, HT[RL_N] = {0, 0, 30, 25, 10, 60}, HG[RL_N] = {0, 10, 10, 40, 30, 0};
    wet = clamp(wet, 0, 100);
    /* (gen3) the parts round the drums given their room back (gen2 left the drums 60 .. 93 % of the parts' energy in
     * house, techno, italo, synth pop, darkwave, electro ..): the bass, the chords, the arp and the lead 8 .. 12 dB up,
     * the drums 5 dB, then the genre's own lift (GG_LIFT: -3 .. +7.5 dB on the four, by what its kit and its kick weigh).
     * The whole louder into the LEVELER (fx.c lev_block, 2:1 toward its target, x0.35 .. x2): gen2's mix sat ~3 dB under
     * gen1's; now its gain ~0.5 .. 0.8 (inside its range), the mix as loud as gen1's (gen_test: the drums' share, the gain) */
    /* (p3, the owner: "the leads eat the drums and everything else; the drums always in front, the rest accompanies")
     * the drums up, the bass under them, the chords and the arp back, the lead ~6 dB under gen3's; the genre's lift at
     * half and on the bass and the chords only */
    t->p[P_LEVEL] = (int16_t)clamp((r == RL_DRUM ? 111 : r == RL_BASS ? 110 : r == RL_LEAD ? (g->lead == LD_RIFF ? 108 : 92) : r == RL_ARP ? 96 :
                                    r == RL_TEX ? (g->tex == SR_NOISE ? 56 : 66) : 100) +
                                   (r == RL_BASS || r == RL_PAD ? GG_LIFT(GGR) / 2 : 0) +   /* (the genre's own: GGRAM) */
                                   (gs.gi < NGENRE ? (r == RL_TEX ? 8 : 3) * ((int8_t)(GMIX[gs.gi][r >> 1] << (r & 1u ? 0 : 4)) >> 4) : 0) +
                                   (r == RL_DRUM ? 0 : t->p[P_LEVEL] - 112), 1, 127);   /* (gen_sound's trim) */
                                                        /* (the GENE mix pass) a role's level as the genre's mix wants it
                                                         * (gen_tables.c GMIX, 1.5 dB steps, the texture's 4 dB;
                                                         * measured on the parts' stems) */
    t->p[P_PAN] = (int16_t)(r == RL_ARP ? grr(-40, -16) : r == RL_TEX ? grr(16, 40) : r == RL_PAD ? grr(-8, 8) : r == RL_LEAD ? grr(4, 22) : 0);
                                                        /* (the GENE mix pass: the arp and the lead apart, either side;
                                                         * V10.6n's mixes 23 .. 33 dB of side under the middle, a mono's) */
    t->p[P_REV] = (int16_t)clamp((r == RL_PAD || r == RL_TEX ? grr(45, 95) : r == RL_LEAD ? grr(30, 70) : r == RL_ARP ? grr(20, 60) :
                                  r == RL_DRUM ? grr(4, 20) : grr(0, 6)) * (40 + wet) / 100, 0, 127);
    t->p[P_DLY] = (int16_t)clamp((r == RL_LEAD || r == RL_ARP ? grr(25, 70) : r == RL_PAD && (g->pads == CS_DUB || g->pads == CS_SKANK) ? grr(55, 95) :
                                  r == RL_PAD ? grr(0, 30) : r == RL_DRUM ? grr(0, 10) : 0) * (40 + wet) / 100, 0, 127);
    if (r == RL_LEAD && t->p[P_REV] < 25 && t->p[P_DLY] < 20) t->p[P_DLY] = (int16_t)grr(25, 55);
    t->p[P_HVEL] = (int16_t)(127 - clamp((HV[r] + HT[r] + HG[r]) * hum / 150, 0, 127));   /* (0.6.92: one amount) */
    t->p[P_HTIM] = 127;                                 /* (gainall: GATE's slot GAIN's, the sound's: as gen_sound left it) */
    if (g->lead == LD_EBM) {   /* (p7b, the owner's references measured: the bass's and the pads' brightness swings
         * 30 .. 38 % over 4 bars in EBM; its bass a little driven, held) */
        if ((r == RL_BASS || r == RL_PAD) && t->p[P_LD_FLT] < 3 && !t->p[P_LD_AMP]) {
            t->p[P_LWAVE] = 0; t->p[P_LRATE] = -2; t->p[P_LD_FLT] = (int16_t)grr(10, 18);
        }
    }
    if (r == RL_BASS && (g->spec & GSP_HEAVY) && t->p[P_DIST] < 30) t->p[P_DIST] = (int16_t)grr(30, 48);   /* (V10.6p: a
                                                         * heavy genre's bass driven; the level above: a riff up front) */
    if ((g->spec & GSP_WOW) && (r == RL_PAD || r == RL_TEX)) {   /* (V10.6n) the tape's wobble: the pitch moved ~19 cents
                                                         * at 0.3 .. 1 Hz, the filter still; detuned */
        t->p[P_LWAVE] = 0; t->p[P_LRATE] = (int16_t)grr(30, 60); t->p[P_LD_PIT] = 1; t->p[P_LD_FLT] = 0; t->p[P_LFADE] = 0;
        t->p[P_DETUNE] = (int16_t)grr(10, 25);
    }
    if (r == RL_PAD || r == RL_ARP || r == RL_LEAD)     /* (p6b: the owner's references all dark, their centroid 350 ..
                                                         * 660 Hz: the melodic parts' cutoff 15 % down) */
        t->p[P_FCUT] = (int16_t)(t->p[P_FCUT] * 85 / 100);
    if (r == RL_DRUM && (g->spec & GSP_HEAVY))          /* (p4b, the owner: EBM's drums industrial, distorted, simple;
                                                         * V10.6p: phonk's and baile funk's too) */
        t->p[P_DIST] = (int16_t)grr(16, 30);           /* (the owner: "too much distortion": half) */
    if (r == RL_PAD) {  /* (V10.7.30, the owner: "a ball of mids") each part its room, from no random number (the mix's
         * stream as it was): the chords whose low-pass sits at 1 kHz or up a band-pass an octave under it (their top about
         * as it was, the lows under it gone: -7 dB two octaves down), the bass's room; the chords wider (CHORUS): the
         * middle the lead's and the bass's. (The chords under 1 kHz as they were: their body the low mids, the owner's
         * dark references) */
        int16_t *c = &t->p[t->eng_req == EG_A ? P_E4 : P_FCUT];
        if (!t->p[P_FTYPE] && *c >= 72) { t->p[P_FTYPE] = 2; *c = (int16_t)(*c - 12); t->p[t->eng_req == EG_A ? P_E5 : P_FRES] = 0; t->p[P_ED_FLT] = 0; }
        if (t->p[P_CHOR] < 24) t->p[P_CHOR] = 24;
    }
    gen_evolve(t, r);                                   /* (JIANT FM V10.8.46) */
}

/* ---------------------------------------------------------------------------------------- the form: parts --- */
/* (V10.7.33) In the Bluetooth segment (BTAPP_FN, as gen_pick: the app slot full; the room the English dictionary left):
 * every caller runs only once bt_hw_seg() said it is this build's (gen_go, dice_seq, trackgen_make, MY LOOP's
 * gls_begin, gen_pitched under gen_make); main loop only */
BTAPP_FN static void gen_role(track_t *t, uint32_t k, uint32_t len)   /* a track's part as its role plays it */
{
    uint32_t r = gs.role[k];
    if (!gs.act[r] || (r == RL_TEX && k != gs.trk_of[RL_TEX])) return;
    switch (r) {
    case RL_DRUM: gen_drums(t, len); break;
    case RL_BASS: gen_bass(t, len); break;
    case RL_PAD: gen_pads(t, len); break;
    case RL_ARP: gen_arp(t, len); break;
    case RL_LEAD: gen_lead(t, len); break;
    default: gen_texture(t, len); break;
    }
}
#define gen_keep (mscr.gen_keep)                        /* (seq2h: core.h mscr) (the drums of the section before; 0.8.3: the chords are made
                                                         * again, not kept) */
static void section_store(uint32_t s);                  /* (song_main.c) */
static int section_load(uint32_t s);
/* (the owner: the DJ FILTER constant and long, "it kills the mood": a resource now) a third of the pieces:
 * the build's last bar a little low-pass opening (bright into the drop); a third of those a small short dip, in and out.
 * (Here, not in the segment with gen_parts: its room) */
static __attribute__((noinline)) void gdjf(track_t *t)
{
    static const int8_t DJ[16] = {-14, -12, -10, -8, -6, -4, -2, 0, -2, -4, -6, -8, -8, -6, -4, -2};   /* (the opening, the dip) */
    uint32_t i, q = gp.seed % 9u;
    if (q % 3u) return;
    for (i = 0; i < 8u; i++)
        (void)motion_set_event(t, 48u + 2u * i, MOT_DJF, DJ[i + (q ? 0u : 8u)]);
}
/* (V10.6m) an automation record (a new one: the last), a ramp from the one before (motion.c: MOTION_RAMP) */
static void gmot(track_t *t, uint32_t step, uint32_t id, int32_t v, int ramp)
{
    if (!motion_set_event(t, step, id, (int16_t)clamp(v, 0, 127)) && ramp) motion.event[motion.count - 1u].value ^= (int16_t)(1 << 13);
}
/* (V10.6z10) the progression a genre's grammar writes (fam: its harmony's family): two or four chords from its tonic,
 * the root moving the family's way (the modal loops by a step and a third, the sevenths' and film's by thirds and
 * fourths, pop's by fourths, jazz's up a fourth into its ii V, or down a third), each the family's quality (gen_pick
 * checks it as a genre's own: gprog_ok) */
#define HF_N 6u
BTAPP_FN static void gprog_fam(uint32_t fam)    /* (V10.6y: gen_pick's, in the segment with it) */
{
    static const uint8_t MV[6] = {2, 5, 3, 4, 1, 6}, MW[HF_N][6] = {{10, 25, 10, 5, 25, 25}, {30, 30, 15, 15, 5, 5},
        {10, 20, 35, 25, 5, 5}, {30, 30, 15, 10, 10, 5}, {25, 25, 25, 20, 0, 5}, {0, 30, 60, 0, 0, 10}};   /* (the root's
                                                         * move: thirds, fourths, a step: HF_LOOP JAZZY POP COLOR CINE
                                                         * JAZZ) */
    uint32_t n = 2u << (gr() & 1u), k, tries, d;       /* (two or four: its chords on the bars) */
    gs.pn = 0;
    for (k = 0; k < n; k++)
        for (tries = 0; tries < 12u; tries++) {
            gch_t c = {0, 0, (uint8_t)(k ? (gs.pdeg[k - 1u] + MV[gpickw(MW[fam], 6)]) % 7u : 0u), 0, 0};
            (void)gr();                                 /* (the colour's draw, none a genre's: its plan's rules colour it;
                                                         * the streams as they were) */
            if (!gtriad_ok(&c)) continue;
            gs.pdeg[gs.pn] = c.deg;
            gs.pq[gs.pn] = (uint8_t)((0x2Au >> fam) & 1u);   /* (Q_TRI, or Q_7 where the family plays sevenths: JAZZY
                                                         * COLOR JAZZ) */
            gs.pn++;
            break;
        }
    for (d = 0; !gs.pn && d < 7u; d++) {                /* (none came: the mode's first plain triad) */
        gch_t c = {0, 0, (uint8_t)d, 0, 0};
        if (gtriad_ok(&c)) { gs.pdeg[0] = (uint8_t)d; gs.pq[0] = Q_TRI; gs.pn = 1; }
    }
    if (!gs.pn) { gs.pdeg[0] = 0; gs.pq[0] = Q_TRI; gs.pn = 1; }
}

static uint32_t gchord_page(void)
{
    static const uint8_t CD[5] = {CD_TRI, CD_SEV, CD_ADD9, CD_SUS2, CD_SUS4};
    uint8_t n[5] = {0};
    uint32_t k, best = 0;
    for (k = 0; k < gs.nch; k++) {
        uint32_t q = gs.ch[k].q;
        n[q == Q_7 || q == Q_9 || q == Q_11 || q == Q_6 || q == Q_R9 ? 1 : q == Q_ADD9 ? 2 : q == Q_SUS2 ? 3 :
          q == Q_SUS4 || q == Q_QUART || q == Q_7NO5 ? 4 : 0]++;
    }
    for (k = 1; k < 5u; k++) if (n[k] > n[best]) best = k;
    return CD[best];
}
BTAPP_FN static void gen_scale_page(void)   /* (gen_make's, in the segment with it) */
{
    uint32_t k, pd = gs.trk_of[RL_PAD];
    int16_t qn = QN_OFF;
    for (k = 0; k < NTRK; k++) if (!drum_track(&trk[k])) { qn = trk[k].p[P_QUANT]; break; }
    if (qn == QN_OFF) qn = QN_SNAP;
    for (k = 0; k < NTRK; k++) {
        track_t *t = &trk[k];
        t->p[P_ROOT] = gs.root; t->p[P_SCALE] = gs.scale; t->p[P_QUANT] = qn;
        t->p[P_CHRD] = 0; t->p[P_CVOI] = CV_CLOSE; t->p[P_CSTR] = 0;
        if (k == pd && gs.act[RL_PAD]) {
            uint32_t ri = gs.g->snd[GP_CHORDS];
            t->p[P_CHRD] = (int16_t)gchord_page();
            t->p[P_CVOI] = CV_LEAD;
            t->p[P_CSTR] = (int16_t)(ri == SR_GTR ? 24 : 0);
        }
    }
    sl_root = gs.root; sl_scale = gs.scale; sl_quant = qn;
}
/* (0.9.9-gen1) the clean base: a piece starts from NEW PROJECT's state (project.c system_init: the song's globals but
 * the clock, tune, MIDI and routing; every track's parameters, sound, steps and automation;
 * DRUM-X's kit, GLUE, octaves and sends, FUGUE's playheads, MUTATE's anchor, PLAY's SONG mode) and the
 * generator's own state cleared; kept: what the player locked (the tempo under BPM LOCK), SCL > HARMONY, the project's name, the
 * sections of theirs (gen_parts). Nothing of the piece before stays in this one */
static void system_init_named(void);                   /* (project.c: system_init, the project's name kept) */
BTAPP_FN static void gen_clean(void)   /* (BYTE 0.17: gen_make's, in the segment with it) */
{
    int16_t bpm = song.g[G_BPM], hm[4];
    memcpy(hm, &song.g[G_HPROG], sizeof hm);            /* (BYTE) SCL > HARMONY the player's: kept */
    system_init_named();
    memcpy(&song.g[G_HPROG], hm, sizeof hm);
    if (ui_prefs & PREF_BPM_LOCK) song.g[G_BPM] = bpm;
    memset(&gs, 0, sizeof gs);                          /* (LOOP: system_init) */
}
static int8_t dice_force_style = -1, dice_force_energy = -1;   /* (a film's script, the renders: this genre, this energy) */
/* (p2, main 0.9.18) the piece's choices after its genre (gen_make's, from the GS_PICK stream: the same calls in the same
 * order): the key, the energy and the amounts, the progression, the loop, the plan, the bass's archetype. SEQ + SELECT's
 * too (dice_seq: a part where no piece of the generator plays). (V10.6y) In the Bluetooth segment (BTAPP_FN: the app
 * slot full), called only once bt_hw_seg() said it is this build's: gen_go, dice_seq and trackgen_make ask first */
BTAPP_FN static void gen_pick(void)
{
    const ggenre_t *g = gs.g;
    uint32_t k, pr, steps;
    const uint8_t *u = g->drum == DM_TRAP ? GSUB_HH : g->drum == DM_TROCK ? GSUB_TR : g->drum == DM_CUMBIA ? GSUB_CU :
                       g->drum == DM_REGG ? GSUB_RG : g->drum == DM_DEMBOW ? GSUB_DB : g->lead == LD_EBM ? GSUB_EB :
                       !gs.gi ? GSUB_MT : 0;            /* (V10.7.2: the latin genres' throws too; the owner's
                                                         * references: EBM's, MINIMAL TECHNO's) */
    if (u && !gs.mutant) {                              /* (V10.6w) HIP HOP's, TECHNO ROCK's throws: one style of theirs,
                                                         * its fields over the row (gen_tables.c GSUB; g is gmut, every
                                                         * caller's) */
        for (k = gr() % *u++; k; k--) u += 1u + 2u * *u;
        for (k = *u++; k; k--, u += 2) ((uint8_t *)&gmut)[u[0]] = u[1];
    }
    gs.root = (int16_t)(g->lead == LD_EBM ? grr(2, 9) : grr(0, 11));   /* (gen6: DAF's dark E F F# G) */
    {   /* (0.8.3) the key: always a mode of seven, so the CHORD page, the chords, the arp and the lead stand on it; a
         * genre's pentatonic or blues is its lead's palette over the mode that holds it (dorian where the genre is
         * jazzy, aeolian else; major for the major pentatonic) */
        uint32_t req = g->scale[gr() % 4u], m, d, c, cnt = 0;
        gs.hx = g->hx; gs.pal = 0x7Fu;
        if (req == SC_MPEN || req == SC_BLUE) { gs.pal = 0x5Du; req = HXF(g->hx) == HF_JAZZY ? SC_DOR : SC_MIN; }
        else if (req == SC_PEN) { gs.pal = 0x37u; req = SC_MAJ; }
        if (req < sizeof SCALE_MASK / sizeof SCALE_MASK[0]) for (c = 0; c < 12u; c++) cnt += (SCALE_MASK[req] >> c) & 1u;
        if (cnt != 7u || req == 10u) req = SC_MIN;      /* (LOC, the symmetric scales: never a key of the generator) */
        gs.scale = (int16_t)req;
        m = SCALE_MASK[req];
        for (d = 0, c = 0; c < 12u && d < 7u; c++) if ((m >> c) & 1u) gs.sc[d++] = (uint8_t)c;
    }
    gs.energy = dice_force_energy >= 0 ? (uint32_t)dice_force_energy * 50u : gp.energy;
    gs.complex = gp.complex;
    if (gs.mutant) gs.complex = gs.complex + 20u > 100u ? 100u : gs.complex + 20u;   /* (a mutant: more going on) */
    gs.human = (uint32_t)gp.human * (g->human + 30u) / 100u;
    gs.swing = gp.swing == GA_AUTO ? g->swing : gp.swing;
    for (k = 0; k < GP_N; k++) {
        uint32_t a = gp.amt[k] == GA_AUTO ? g->amt[k] : gp.amt[k];
        if (gp.amt[k] == GA_AUTO && a) a = (uint32_t)clamp((int32_t)a + ((int32_t)gs.energy - 50) / 2, 10, 100);
        gs.amt[k] = a;
    }
    pr = gr() % 3u;
    gs.vm = g->voicing;
    if (gs.complex > 70u && gs.vm == VM_PLAIN && gch(40)) gs.vm = VM_RICH;
    {   /* (0.8.3) the progression: the genre's one in three, its next one where this mode would make a chord of it
         * diminished or borrow where the genre does not (gprog_ok), else the mode's own two-chord loop. (V10.6z10) Its own
         * a third of the time (a one-chord genre's: half), else one its family's grammar writes (gprog_fam) */
        const gprog_t *p = 0;
        gprog_t pg;
        uint32_t t;
        for (t = 0; t < 3u && !p; t++) if (gprog_ok(&PROG[g->prog[(pr + t) % 3u]])) p = &PROG[g->prog[(pr + t) % 3u]];
        if (!p) {
            p = &PROG[gminor() ? (gs.sc[1] == 1u ? PR_PHRY : gs.sc[6] == 11u ? PR_I_IV : PR_I_VII) : gs.sc[3] == 6u ? PR_I_II : PR_I_IV];
            if (!gprog_ok(p)) p = &PROG[PR_ONE];
        }
        const gprog_t *pf = gfam_prog(p, HXF(g->hx));   /* (FM V10.8.34) the family's own two, a throw in four */
        if (pf) p = pf;
        else if (!glatin() && !gch(p->n == 1u ? 50u : 35u)) {   /* (V10.7.2: the latin genres' progressions their own) */
            gprog_fam(HXF(g->hx));
            pg.n = gs.pn; memcpy(pg.deg, gs.pdeg, 4); memcpy(pg.q, gs.pq, 4);
            if (pg.n != 3u && gprog_ok(&pg)) p = &pg;      /* (a chord the mode would not take left out: never three,
                                                         * off the bars) */
        }
        gs.pn = p->n;
        for (k = 0; k < gs.pn; k++) {                   /* the qualities as the voicing mode wants them (a coloured chord
                                                         * keeps its own) */
            uint32_t qq = QQ(p->q[k]), f = QF(p->q[k]);
            switch (f ? (gs.vm == VM_POWER ? VM_POWER : VM_PAD) : gs.vm) {
            case VM_PLAIN: qq = Q_TRI; break;
            case VM_RICH: if (qq == Q_TRI) qq = gch(50) ? Q_7 : gch(50) ? Q_ADD9 : Q_9; break;
            case VM_SUS: qq = gch(50) ? Q_SUS4 : gch(50) ? Q_SUS2 : Q_7NO5; break;
            case VM_QUART: qq = gch(70) ? Q_QUART : Q_SUS4; break;
            case VM_POWER: qq = Q_POWER; break;
            default: break;                             /* PAD, PLANE: as written */
            }
            gs.pdeg[k] = (uint8_t)p->deg[k];
            gs.pq[k] = (uint8_t)(qq | f);
        }
    }
    if (song.g[G_HPROG]) { gs.pn = 1; gs.pdeg[0] = 0; gs.pq[0] = QQ(gs.pq[0]); }   /* (BYTE) SCL > HARMONY on: the
                                                         * parts on the key's tonic chord, HARMONY moving them (not twice) */
    gs.cst = 16u * g->cbars;
    if (g->spec & GSP_POLY)                             /* (V10.6n) the chords over a cycle of 48 (the 3:4 layer's), the
                                                         * period every track divides */
        gs.cst = 48u / gs.pn;
    if (gs.cst * gs.pn > NSTEP) gs.cst = NSTEP / gs.pn;
    steps = gs.cst * gs.pn;
    if (!(g->spec & GSP_POLY)) {
        if (steps < 16u) steps = 16u;
        if ((gs.complex > 50u && steps < 64u && gch(50)) || (g->spec & GSP_FUGUE)) steps = 64;   /* (four bars: fills,
                                                         * variations, a fourth-bar pickup; the fugue's entries) */
    }
    gs.len = steps;
    gplan(0);
    gs.ba = g->bass[gr() % 3u];                         /* (V10.6z10: its three alike, the first no more favoured) */
    if (GSP_EDIT(g->spec) && gch(50)) gmut.drum = IDM_ALT[GSP_EDIT(g->spec) - 1u][gr() % 3u];   /* (V10.6z10) IDM's
                                                         * breaks: half the throws another (gen_tables.c IDM_ALT) */
    if (g->lead == LD_EBM) {                            /* (p7c, the owner: EBM always the same sequence on the same
                                                         * synth; V10.6p: "heavier and faster") eight riffs in sixteenths */
        static const uint8_t EBA[8] __attribute__((section(".rodata.ebm"))) =
            {BA_NITZER3, BA_NITZER1, BA_PSY, BA_DAF, BA_NITZER2, BA_GALLOP, BA_EBMOFF, BA_EBM2B};   /* (Nitzer Ebb's, the
                                                         * techno-body's rumble, DAF's, Front 242's gallop, the offbeat
                                                         * octaves, a two-bar turn) */
        gs.ba = EBA[gr() % 8u];                         /* (its bass the row's: V10.6p, always the two oscillators through the LP24, the MS20 once) */
        gmut.drum = (uint8_t)(DM_EBM + gr() % 4u);      /* (V10.6m) its drums one of four, a throw's own */
        if (gmut.drum == DM_EBM3) { gmut.bpm_lo = 148; gmut.bpm_hi = 156; }   /* (the owner's slow EBM: 77 felt, the
                                                         * half-time map at 154, the sequence in sixteenths over it) */
        gmut.kit = gmut.snd[GP_DRUMS] = (uint8_t)(gch(75) ? KIT_INDUS : KIT_909);   /* (V10.6n) and its kit: the
                                                         * industrial one, DAF's dry 909 */
    }
    if (g->lead == LD_RIFF) {                           /* (V10.6p) PHONK, BAILE FUNK: a throw's map with its bass (the
                                                         * 808 on its kick) and its tempo; its riff, the cowbell's (baile
                                                         * funk's: Bach's flute two times in five) */
        uint32_t m = gr() & 1u, ph = g->drum == DM_PHONK, fl = !ph && gch(40);
        if (!gs.mutant) {
            gmut.drum = (uint8_t)(g->drum + m);
            gs.ba = g->bass[gch(20) ? 2u : m];
            if (ph ? m : gch(25)) { gmut.bpm_lo = ph ? 125 : 145; gmut.bpm_hi = ph ? 135 : 152; }   /* (V10.6u: Brazilian
                                                         * phonk's, the funk's claps; funk 150) */
        }
        gs.riff = (uint8_t)(fl ? BA_FL1 : BA_RF1 + gr() % 4u);
        if (fl) gmut.snd[GP_LEAD] = SR_FLUTE;
    }
}
/* (BYTE v1.1b5, the owner) OTT (params.c ott_v) on the electronic genres' tracks, from the seed alone (no gr(): the piece's
 * streams as they were): the drums and the bass DEPTH 40 .. 60, the lead, the arp and the texture half the throws 60 .. 80,
 * the chords off; the drums and the bass UP/DN -48 (mostly downward); TIME a little faster on the drums, slower on
 * the bass, its X-OVER lower. The others off, gen_clean's. GOTT_G: the genres by their place in GENRE (ott_test checks the names) MINIMAL TECHNO,
 * HARD TECHNO, HARD BASS, HOUSE, DEEP HOUSE, TECH HOUSE, TRIBAL, ELECTRO, BREAKBEAT, DRUM & BASS, IDM GLITCH, EBM, PHONK */
#define GOTT_G 0x27C7Fu
static __attribute__((noinline)) void gen_ott(void)
{
    uint32_t k, h = gp.seed * 2654435761u + gi_v11(gs.gi);
    int8_t v[OT_N];
    if (!((GOTT_G >> gs.gi) & 1u))
        return;
    for (k = 0; k < NTRK; k++) {
        uint32_t r = gs.role[k], x;
        h = h * 1103515245u + 12345u;
        x = h >> 16;
        if (!gs.act[r] || r == RL_PAD || (r == RL_TEX && k != gs.trk_of[RL_TEX]) || (r > RL_BASS && (x & 1u)))
            continue;
        v[OT_DEPTH] = (int8_t)((r > RL_BASS ? 60u : 40u) + x / 2u % (r == RL_BASS ? 11u : 21u));   /* (v1.1b8: the bass 40 .. 50, under
                                                         * the drums with FM V10.8.72's drive) */
        v[OT_TIME] = (int8_t)(r == RL_DRUM ? 48 : r == RL_BASS ? 66 : 56);
        v[OT_UPDN] = (int8_t)(r > RL_BASS ? 0 : -48);   /* (the drums and the bass a quarter of the upward: their
                                                         * onsets after a gap not boosted into the clip, the bass under
                                                         * the drums: gen_mix_test) */
        v[OT_XO] = (int8_t)(r == RL_BASS ? 28 : r == RL_DRUM ? 37 : 46);
        ott_put(k, v);
    }
}
/* the sounds (their own stream) by role: gen_make's (rs 0: every track its role's), (v1.1b5) RESOUND's (gen_rs_apply: rs
 * the roles, RL_N none; a kit's track playing a melody its kit kept; each another sound than it had, the picker asked
 * again up to 8 times till the engine or the preset differs). From a throw's own track on (V10.6z10: FM6's two to
 * whichever roles come first; was the bass's and the chords' nearly always). In the segment, gen_make's */
BTAPP_FN static void gen_voices(const uint8_t *rs)
{
    const ggenre_t *g = gs.g;
    uint32_t k, next;
    gseed(GS_SOUND);
    for (next = gr() % NTRK, k = 0; k < NTRK; k++) {
        uint32_t ti = (k + next) % NTRK, r = rs ? rs[ti] : gs.role[ti], n = 0;
        track_t *t = &trk[ti];
        if (r >= RL_N) continue;
        if (r == RL_DRUM) gen_kit(t);
        else if (!rs || !drum_track(t))
            do {
                uint32_t e0 = t->eng_req, p0 = t->preset, fm6 = gs.fm6;
                gen_sound(t, r, r == RL_BASS ? g->snd[GP_BASS] : r == RL_PAD ? g->snd[GP_CHORDS] : r == RL_LEAD ? g->snd[GP_LEAD] :
                                r == RL_ARP ? g->snd[GP_ARP] : g->tex);
                if (!rs || t->eng_req != e0 || t->preset != p0) break;
                gs.fm6 = fm6;
            } while (++n < 8u);
    }
}
static uint32_t dice_print(void)                        /* a fingerprint of the piece (the tests) */
{
    uint32_t k, h = 2166136261u ^ (uint32_t)song.g[G_BPM];
    for (k = 0; k < NTRK; k++) h = (h ^ steps_sig(&trk[k]) ^ trk[k].eng_req) * 16777619u;
    return h;
}

/* (0.6.67; p2 as main 0.9.18: the generator's) SEQ + SELECT: the selected track's sequence diced as GEN writes its part,
 * a new stream each press (the random numbers, the ticks in them). Where a piece of the generator plays in the track's
 * key, on its harmony (its plan, its genre, the track's role in it): the part fits the others. Else a piece's choices
 * made up for it (the last genre, or any; the track's own key where it is a mode of seven): the drums on a DRUM track,
 * else the role its steps sound like (low: the bass, chords: the chords, else a lead or an arp). Until p2 song_dice.c's
 * own parts: a random genre's progression against the song's (its lead's strong steps on the chords' tones 64 % of the
 * time, GEN's 85 %). Never what it played before the press (90 % of its steps the same, transposed or not) nor one of
 * the track's last four: another stream, and from the second try the role's figure from the whole generator (a lead's
 * way, an arp's order, the chords' play, the drums' family; the bass's archetype moved, gba_vary). The sound, the mix
 * and the automation stay. Its message */
static uint32_t dsq_last[NTRK][4] __attribute__((section(".bss.dice")));   /* (each track's last diced shapes; their own
                                                         * section: out of the merged statics, whose places are recorded) */
/* (p2b) the last 8 presses' shapes (a byte a step, over the root: transposed the same), whichever track: a new one is
 * never 90 % of one of them on its track (played live, the dice give something new each press: an arp on the piece's
 * own chords came out near one of its last 8 half of the time) */
static struct { uint8_t v[8][NSTEP], trk[8], len[8], at; } dsq_h __attribute__((section(".bss.dice")));
static __attribute__((noinline)) uint32_t dsq_near(uint32_t k, const int16_t *now, uint32_t len)
{
    uint32_t j, i, same;
    for (j = 0; j < 8u; j++) {
        if (dsq_h.len[j] != len || dsq_h.trk[j] != k) continue;
        for (i = 0, same = 0; i < len; i++) same += dsq_h.v[j][i] == (uint8_t)now[i];
        if (same * 10u >= len * 9u) return 1;
    }
    return 0;
}
static __attribute__((noinline)) void dsq_keep(uint32_t k, const int16_t *now, uint32_t len)
{
    uint32_t j = dsq_h.at++ & 7u, i;
    for (i = 0; i < len; i++) dsq_h.v[j][i] = (uint8_t)now[i];
    dsq_h.trk[j] = (uint8_t)k; dsq_h.len[j] = (uint8_t)len;
}
static uint32_t dsq_shape(const track_t *t, int16_t *v, uint32_t len)   /* the steps as notes over the root (or hits) */
{
    uint32_t i, h = 2166136261u;
    for (i = 0; i < len; i++) {
        const step_t *s = &t->step[i];
        v[i] = (int16_t)(drum_track(t) ? (s->time == ST_NOTE ? s->hit : 0) :
                         s->time == ST_NOTE && s->n ? 200 + s->note[0] - t->p[P_ROOT] : s->time == ST_TIE ? 1 : 0);
        h = (h ^ (uint16_t)v[i]) * 16777619u;
    }
    return h ^ len;
}
static __attribute__((noinline)) const char *dice_seq(track_t *t)   /* (v1.3b3: a gate, tools/build.py C2_GATES) */
{
    static const char *const RN[RL_N] = {"SEQ DICED: DRUMS", "SEQ DICED: BASS", "SEQ DICED: PAD", "SEQ DICED: LEAD",
                                         "SEQ DICED: ARP", "SEQ DICED: TEXTURE"};
    uint32_t k = trk_index(t) % NTRK, r, i, len, lo = 0, cnt = 0, chord = 0, here, plen = dlen(t), h = 0;
    uint16_t s0 = gp.seed;
    int16_t was[NSTEP], now[NSTEP];
    uint8_t lead0, arp0, arp1, pads0, drum0;
    if (!bt_hw_seg()) return SEG_MISS;                  /* (V10.6y: gen_pick in the segment) */
    rng_state ^= fm1_ticks() * 2654435761u;
    if (!rng_state) rng_state = 0x1234567u;
    for (i = 0; i < NSTEP; i++)                         /* (what it plays now: its register, its chords) */
        if (t->step[i].time == ST_NOTE && t->step[i].n) { lo += t->step[i].note[0]; cnt++; chord += t->step[i].n > 1u; }
    here = gs.g && gs.root == t->p[P_ROOT] && gs.scale == t->p[P_SCALE];   /* (a piece of the generator plays here) */
    r = drum_track(t) ? RL_DRUM : here && gs.role[k] != RL_DRUM && gs.role[k] != RL_TEX ? gs.role[k] :
        cnt && lo / cnt < 48u ? RL_BASS : chord * 3u > cnt && cnt ? RL_PAD : rng() % 2u ? RL_LEAD : RL_ARP;
    gp.seed = (uint16_t)(rng() % 10000u);
    if (!here) {                                        /* (no piece here: its choices made up) */
        uint32_t m = SCALE_MASK[(uint32_t)t->p[P_SCALE] % (sizeof SCALE_MASK / sizeof SCALE_MASK[0])], c, d;
        gs.gi = gs.g && gs.gi < NGENRE ? gs.gi : gi_pick(rng());
        gmut = GENRE[gs.gi]; gs.g = &gmut; gs.mutant = 0;
        gseed(GS_PICK);
        gen_pick();
        for (d = 0, c = 0; c < 12u; c++) d += (m >> c) & 1u;
        gs.root = t->p[P_ROOT];
        if (d == 7u && t->p[P_SCALE] != 10) {           /* (its own mode, LOC aside) */
            gs.scale = t->p[P_SCALE];
            for (d = 0, c = 0; c < 12u && d < 7u; c++) if ((m >> c) & 1u) gs.sc[d++] = (uint8_t)c;
            gplan(0);
        }
        gs.kick = 0;
        for (c = 0; c < NTRK; c++)                      /* (the kick a bass answers: the DRUM track's) */
            if (drum_track(&trk[c]) && &trk[c] != t) gkick_of(&trk[c], dlen(&trk[c]));
    }
    gs.ba = gs.g->bass[rng() % 3u];
    if (gmut.lead == LD_NONE) gmut.lead = LD_HOOK;      /* (asked for: a lead) */
    if (r == RL_DRUM && (gmut.drum >= DM_NONE || gmut.drum == DM_SPARSE))   /* (V10.7) a genre without drums
                                                         * (NEO CLASSIC) or AMBIENT's three hits: the kit's dice seemed
                                                         * to do nothing; a map that plays (before drum0:
                                                         * the retries' other maps are its neighbours) */
        gmut.drum = (uint8_t)(rng() % DM_SPARSE);
    lead0 = gmut.lead; arp0 = gmut.arp[0]; arp1 = gmut.arp[1]; pads0 = gmut.pads; drum0 = gmut.drum;
    for (i = 0; i < GP_N; i++) if (!gs.amt[i]) gs.amt[i] = 60;
    gs.role[k] = (uint8_t)r; gs.act[r] = 1; gs.trk_of[r] = (uint8_t)k;
    len = (uint32_t)t->p[P_SLEN];
    if (len < 8u || len > NSTEP) len = gs.len < 16u ? 16u : gs.len;
    dsq_shape(t, was, plen);
    load_begin(t, LOAD_PAT);
    latch_drop_req |= (uint8_t)(1u << k);
    for (cnt = 0; cnt < 12u; cnt++) {                   /* (eleven more tries at most) */
        uint32_t j, same = 0, hits = 0;
        for (i = 0; i < NSTEP; i++) step_clear(&t->step[i]);
        gen_role(t, k, len);
        h = dsq_shape(t, now, len);
        for (i = 0; i < len && plen == len; i++) same += now[i] == was[i];
        for (i = 0; i < len; i++) hits += t->step[i].time == ST_NOTE && t->step[i].hit;
        for (j = 0; j < 4u && dsq_last[k][j] != h; j++) {}
        if (r == RL_DRUM && hits < len / 8u + 2u && cnt < 11u) {   /* (V10.7) a kit's dice with a beat in it: AMBIENT's
                                                         * energy left three hits; another map */
            gmut.drum = (uint8_t)(rng() % DM_SPARSE);
            continue;
        }
        if (j == 4u && same * 10u < len * 9u && (cnt == 11u || !dsq_near(k, now, len))) break;
        gp.seed = (uint16_t)(rng() % 10000u);
        gs.ba = gs.g->bass[rng() % 3u];
        if (cnt) {                                      /* (the figure from the whole generator) */
            gmut.lead = (uint8_t)(rng() % LD_NONE);
            gmut.arp[0] = gmut.arp[1] = (uint8_t)(rng() % AP_N);
            gmut.pads = (uint8_t)(rng() % (CS_TRANCE + 1u));
            if ((drum0 | 1u) < DM_SPARSE) gmut.drum = (uint8_t)(drum0 ^ (cnt & 1u));   /* (V10.6n: the map, its neighbour) */
        }
    }
    gmut.lead = lead0; gmut.arp[0] = arp0; gmut.arp[1] = arp1; gmut.pads = pads0; gmut.drum = drum0;
    for (i = 3; i; i--) dsq_last[k][i] = dsq_last[k][i - 1u];   /* (no memmove on the target) */
    dsq_last[k][0] = h;
    dsq_keep(k, now, len);
    t->p[P_SLEN] = (int16_t)len;
    if (r != RL_DRUM) dlevel(t, len);
    load_end(t);
    gp.seed = s0;
    return RN[r];
}

/* (V10.6n) RANDOM, the genres in their order (past them: RANDOM): TRACK GEN's GENRE (v1.4.2: GEN's screen gone) */
static uint8_t gen_genre_next(uint32_t g, int32_t s)
{
    uint32_t pos = g > NGENRE ? 0u : g;
    return (uint8_t)((pos + (s > 0 ? 1u : GEN_NPOS - 1u)) % GEN_NPOS);
}
#include "gen_track.c"

