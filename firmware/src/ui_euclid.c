/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Juan Ignacio Antonucci (Juan Jiant)
 * JIANT V10.6: SEQ > EUCLID and MODES, a pattern generator in MUTATE's place. Included by ui_graph.c.
 * (BYTE: JIANT FM V10.7.66 .. V10.8.37's melodic EUCLID, ported) EUCLID: KNOB 1 HITS, 2 STEPS, 3 ROTATE spread the hits
 * as evenly as the steps allow (the euclidean rhythm); KNOB 4 a DRUM track's LANE (each of its eight sounds its own
 * HITS / STEPS / ROTATE, the pattern their least common length up to 64; ALL: KNOB 1 the kit's DENSITY), a melodic
 * track's ROLE (MELODY CHORDS BASS ARP): on the harmony the other melodic tracks play, bar by bar (four bars when it
 * changes; the beats on its chord), else the key's (SCL > HARMONY moves it; on, the key's own chord a bar, its
 * progression's at playback). MODES (a melodic track's named MELODY):
 *   DRUM    ACCENT (a second euclid of accents), GHOST (soft hits between), RATCHET (x2 / x4 hits), VARY
 *   melodic CONTOUR (WALK UP DOWN ARCH WAVE LEAP RANDOM), RANGE (2..15 notes), MOTIF (OFF 2 3 4 8: repeated as a
 *           sequence), VARY
 * VARY loosens the even grid: some hits move a step (towards the offbeat, more in the second half: it answers the
 * first), a pickup before a strong beat, a hit left out; on a melodic track notes held over the gap after them.
 * A melodic track's notes: its SCL (ROOT, SCALE) when one is set; else the key the other tracks' notes fit best (the
 * screen says FROM Tn); else a scale and root of the seed's (NEW). Turning a knob writes the whole pattern again (the
 * steps of the track; its automation stays); a new gesture after two seconds is an UNDO point. MODES: OCT+ a new
 * variation (the seed), OCT- the one before. EUCLID: OCT+ let go a mutation from the anchor (what was dialled), OCT-
 * the anchor again; OCT+ held + KNOB 4 EVERY (OFF 1 2 4 8 bars: a mutation on the bar while it plays; a tag on the
 * ring). The settings are the session's (RAM), the pattern is the track's as any other */
#define EU_M 4u
typedef struct { uint8_t h, n, r; } eul_t;
typedef struct { uint8_t on, lane, src, root, ctr, vary; uint16_t mask, prev, seed; uint8_t m[EU_M]; eul_t a, l[NLANE];
                 uint8_t rl; uint16_t rs; uint8_t mu[4], bar, flip, own; uint16_t rsm; uint32_t sg; uint16_t s2, xm; uint8_t role; } eu_t;   /* (V10.31)
                                                         * rsm: the rs taken (the lanes the sequence had) */   /* (V10.28) rl: the recorded
                                                         * sequence's length, rs: what plays its rhythm (bit l a kit's lane,
                                                         * bit 0 a melody's), own: it had notes, sg: the steps last seen */   /* lane 0 ALL (a: DENSITY, STEPS, ROTATE), 1.. a lane; (V10.16) mu: MUTATE's
                                                         * EVERY AMOUNT MODE WHAT, bar: the bar it last mutated on, flip: PULSE's */
#define EU_Z0 __builtin_offsetof(eu_t, vary)                     /* (V10.16) the settings a mutation changes: vary .. l[], the anchor */
#define EU_ZN (__builtin_offsetof(eu_t, mu) - EU_Z0)
static eu_t eu[NTRK];
static uint8_t eu_z[NTRK][EU_ZN];                       /* (V10.16) each track's anchor: what MUTATE orbits, OCT- returns to */
static uint32_t eu_s, eu_ms;
enum { EK_HITS, EK_STEPS, EK_ROT, EK_K4, EK_M0, EK_N = EK_M0 + EU_M };
#define EU_EV 4                                         /* (V10.8.35) MUTATE's EVERY: OFF, 1, 2, 4, 8 bars */
static uint16_t eu_zs[NTRK];                            /* (V10.24) the anchor's seed (OCT- returns to it too) */
/* (V10.28) the sequence the track had (recorded, edited, a song's) when EUCLID came to it: a kit's lanes step by step;
 * a melody's first note of each step (bit 7: a chord), 1 a held step, 0 none. EUCLID transforms it: its rhythm until
 * HITS STEPS or ROTATE are turned, its notes always */
static uint8_t eu_src[NTRK][64] __attribute__((section(".pool"), aligned(4)));
/* (V10.31) EUCLID reversible: the last sequence taken, whole (every step's notes, chords, velocities, components,
 * micro timing), its LENGTH: (JIANT FM V10.9.08) what EUCLID modifies (eu_mod), every value back where it was: it as it
 * was (V10.31's HITS 0 for it gone: 0 is no hits now). One track at a time (RAM): another's taken, this one's is what
 * it has then */
typedef struct { int16_t slen; step_t st[NSTEP]; } eu_bk_t;
static eu_bk_t eu_bk __attribute__((section(".eu_keep")));
static uint8_t eu_bk_k = 0xFF;                          /* the track eu_bk holds (0xFF: none) */
static void eu_anchor(uint32_t k) { memcpy(eu_z[k % NTRK], (uint8_t *)&eu[k % NTRK] + EU_Z0, EU_ZN); eu_zs[k % NTRK] = eu[k % NTRK].seed; }
/* (JIANT FM V10.7.67, core.h there, the owner: "the seeds through a light fusion, never one as it is") two seeds fused
 * for part k: both always in it, k turning how (a rotation, a multiply, the avalanche of a hash's finaliser) */
static __attribute__((noinline)) uint32_t seed_fuse(uint32_t a, uint32_t b, uint32_t k)
{
    uint32_t r = 3u + (k * 7u & 15u), h = (a + 1u) * 2654435761u ^ (((b + 1u) * 0x85EBCA6Bu) << r | ((b + 1u) * 0x85EBCA6Bu) >> (32u - r));
    h ^= (k + 1u) * 0x9E3779B9u; h ^= h >> 16; h *= 0x7FEB352Du; h ^= h >> 15; h *= 0x846CA68Bu; h ^= h >> 16;
    return h ? h : 1u;
}

static uint32_t eu_rnd(void) { eu_s ^= eu_s << 13; eu_s ^= eu_s >> 17; eu_s ^= eu_s << 5; return eu_s; }
static uint32_t eu_ch(uint32_t pct) { return eu_rnd() % 100u < pct; }
static uint32_t eu_hit(uint32_t i, const eul_t *l) { uint32_t n = l->n ? l->n : 1u, j = (i + n - l->r % n) % n; return l->h && (j * l->h) % n < l->h; }

/* (V10.7) ALL: the kit a DENSITY (1..8) makes, in sixteen (scaled to STEPS): the kick, the backbeat, the hats, the rest
 * sparse; ROTATE turns the kick and the percussion (the groove), the snare and the hats stay */
static void eu_kit(eu_t *e)
{
    static const uint8_t KT[8][NLANE] = {{2, 0, 0, 4, 0, 0, 0, 0}, {3, 2, 0, 4, 0, 0, 0, 0}, {4, 2, 0, 8, 0, 0, 0, 0},
        {4, 2, 1, 8, 2, 0, 0, 0}, {5, 2, 1, 8, 2, 0, 3, 0}, {5, 2, 1, 12, 2, 2, 3, 0}, {6, 3, 1, 12, 3, 2, 5, 2},
        {7, 4, 2, 16, 4, 3, 5, 3}};
    static const uint8_t KR[NLANE] = {0, 4, 12, 0, 6, 10, 3, 7};
    uint32_t i, n = e->a.n ? e->a.n : 16u, d = (e->a.h ? e->a.h - 1u : 0u) & 7u, h;
    for (i = 0; i < NLANE; i++) {
        h = e->a.h ? (KT[d][i] * n + 8u) / 16u : 0u;     /* (V10.28: DENSITY 0, none) */
        e->l[i].h = (uint8_t)(h > n ? n : KT[d][i] && !h && e->a.h ? 1u : h);
        e->l[i].n = (uint8_t)n;
        e->l[i].r = (uint8_t)(((KR[i] * n + 8u) / 16u + ((0xE1u >> i) & 1u ? e->a.r : 0u)) % n);
    }
}

/* (V10.28) the track's steps changed by someone else since EUCLID last wrote them: taken as the sequence to transform
 * (none when empty; v1.9.3, FM V10.9.16: a factory pattern taken too); its HITS / STEPS (a kit: each lane's) set from it */
/* (V10.31) HITS / STEPS (a kit: each lane's) and the rhythm's lanes from the sequence taken (eu_src, e->rl long) */
static void eu_from_src(uint32_t k, eu_t *e)
{
    uint32_t i, l, dr = drum_track(&trk[k]) != 0, n = e->rl;
    for (l = 0; l < (dr ? NLANE : 1u); l++) {
        uint32_t c = 0;
        for (i = 0; i < n; i++) c += dr ? (eu_src[k][i] >> l) & 1u : eu_src[k][i] > 1u;
        e->l[l].h = (uint8_t)c; e->l[l].n = (uint8_t)n; e->l[l].r = 0;
    }
    e->a.n = (uint8_t)n; e->a.r = 0; e->a.h = 100;      /* (V10.9.08: a kit's ALL HITS a share of its own, 100 %) */
}
/* (V10.9.08) eu_src of track k's first len steps (the rest none); its hits */
static __attribute__((noinline)) uint32_t eu_grab(uint32_t k, uint32_t len)
{
    const track_t *t = &trk[k];
    uint32_t i, dr = drum_track(t) != 0, h = 0;
    for (i = 0; i < 64u; i++) {
        const step_t *s = &t->step[i];
        uint32_t v = 0;
        if (i < len)
            v = dr ? step_lanes_of(t,s) & 0xFFu : s->time == ST_NOTE && s->n ? (uint32_t)clamp(s->note[0], 2, 127) | (s->n > 1u ? 0x80u : 0u)
              : i && s->time == ST_TIE && eu_src[k][i - 1u] ? 1u : 0u;
        eu_src[k][i] = (uint8_t)v;
        h += dr ? v != 0u : v > 1u;
    }
    return h;
}
static void eu_take(uint32_t k, eu_t *e)
{
    const track_t *t = &trk[k];
    uint32_t len = (uint32_t)clamp(t->p[P_SLEN], 2, 64), sg = steps_sig(t), h;
    if (sg == e->sg) return;
    e->sg = sg; e->rl = 0; e->ctr = 0; e->own = 0;
    h = eu_grab(k, pat_last[k] && sg == pat_sig[k] ? len : len);   /* (v1.9.3, FM V10.9.16, the owner: "volver a la
                                                         * secuencia sin golpes euclidianos y que este igual que antes": a
                                                         * pattern loaded is the sequence too, kept to put back; was: a
                                                         * factory pattern untouched replaced (0u). Always len, written so:
                                                         * the globals it names keep their place, the sound's pinned layout) */
    if (!h) { if (eu_bk_k == k) eu_bk_k = 0xFF; return; }
    memcpy(eu_bk.st, t->step, sizeof eu_bk.st);         /* (V10.31) the whole of it, to put back */
    eu_bk.slen = t->p[P_SLEN];
    eu_bk_k = (uint8_t)k;
    e->rl = (uint8_t)len; e->own = 1;
    eu_from_src(k, e);
    eu_anchor(k);
}
/* track k's settings, made the first time: (V10.28) all at 0 (a kit: DENSITY 0, no lanes; a melody: no HITS), so
 * EUCLID builds from nothing, or from the sequence the track has (eu_take) */
static eu_t *eu_of(uint32_t k)
{
    eu_t *e = &eu[k % NTRK];
    if (!e->on) {
        e->on = 1;
        e->seed = e->prev = (uint16_t)(1u + k * 7u);
        e->a.n = 16; e->l[0].n = 16;
        eu_kit(e);
        eu_anchor(k);
    }
    if (e->own && eu_bk_k != k && k == song.sel) e->sg = ~e->sg;   /* (V10.9.08: its
                                                         * sequence kept for another track: what it has now taken) */
    eu_take(k % NTRK, e);
    return e;
}

/* VARY on hits on[] of n steps (v 0..100): hits moved one to three steps, never added or dropped (V10.7: HITS is what
 * sounds); len[] (0: none) the steps each note holds. (V10.16) The pattern is VARY's turns of the cycle (eu_turns), each
 * moved anew: the first near the grid, the last the most (A A' A'' B) */
static void eu_vary(uint8_t *on, uint8_t *len, uint32_t n, uint32_t v)
{
    uint32_t i, g, keep = eu_s, mv = 0;
    eu_s ^= v * 2654435761u + 0x9E3779B9u;              /* (V10.28) each value its own moves; the notes' stream as it was */
    if (!eu_s) eu_s = 1;
    for (i = 1; i < n; i++) {
        if (on[i] != 1u || !eu_ch(v * (i >= n / 2u ? 10u : 6u) / 10u)) continue;
        g = 1u + eu_ch(v / 2u) + eu_ch(v / 4u);          /* a step on (to the offbeat mostly) or back, further the more */
        g = eu_ch((i & 1u) ? 50 : 60) ? i + g : i - g;
        if (g > 0u && g < n && !on[g]) { on[i] = 0; on[g] = 2; mv++; }
    }
    for (i = 0; v && !mv && i < 2u * n; i++) {          /* (V10.28: VARY on moves one at least) */
        uint32_t a = 1u + eu_rnd() % (n > 1u ? n - 1u : 1u);
        g = eu_ch(50) ? a + 1u : a - 1u;
        if (on[a] == 1u && g > 0u && g < n && !on[g]) { on[a] = 0; on[g] = 2; mv = 1; }
    }
    for (i = 0; len && i < n; i++) {                     /* (a recorded hold kept where its note stayed) */
        if (on[i] == 1u && len[i] > 1u) { for (g = 1; i + g < n && !on[i + g] && g < len[i]; g++) {} len[i] = (uint8_t)g; continue; }
        len[i] = 1;
        if (!on[i]) continue;
        for (g = 1; i + g < n && !on[i + g] && g < 4u; g++) {}
        if (g > 1u && eu_ch(v * 7u / 10u)) len[i] = (uint8_t)(2u + eu_rnd() % (g - 1u));
    }
    eu_s = keep;
}

/* (V10.16) VARY's turns: as many cycles of n (up to four, 64 steps) as the pattern holds; turn c of nc its amount: the
 * first a third, the last half as much again. (V10.28) VARY in two halves: up to 50 the one cycle moved (0 none, 50
 * the most), each value its own; above 50 the four turns A A' A'' B, apart the more the higher */
static uint32_t eu_turns(uint32_t n, uint32_t v) { return v <= 50u ? 1u : n * 4u <= 64u ? 4u : n * 2u <= 64u ? 2u : 1u; }
static uint32_t eu_vc(uint32_t v, uint32_t c, uint32_t nc)
{
    v = v <= 50u ? v * 2u : (v - 50u) * 2u;
    return nc < 2u ? v : !c ? v / 3u : c + 1u == nc ? (v * 3u / 2u > 100u ? 100u : v * 3u / 2u) : v;
}

/* the key of melodic track k: SCL's, else the one the other tracks' notes fit (src 1 + the track with the most), else
 * the seed's (NEW); e->root and e->mask */
static __attribute__((noinline)) void eu_key(uint32_t k, eu_t *e)
{
    static const uint8_t TRY[7] = {1, 2, 3, 4, 8, 9, 7}, NEWS[6] = {2, 1, 3, 6, 8, 9};   /* MAJ MIN DOR MIX PHRY LYD HARM */
    const track_t *t = &trk[k];
    uint32_t hist[12] = {0}, best = 0, most = 0, tot = 0, j, i, r, c;
    int32_t sc, top = -0x7FFFFFFF;
    if (t->p[P_SCALE] > 0) { e->root = (uint8_t)(t->p[P_ROOT] % 12); e->mask = (uint16_t)scale_mask(t); e->src = 0; return; }
    for (j = 0; j < trk_live && j < NTRK; j++) {
        uint32_t n = 0, len = (uint32_t)clamp(trk[j].p[P_SLEN], 1, NSTEP);
        if ((j == k && !e->own) || drum_track(&trk[j])) continue;   /* (V10.28: its own notes, when it had) */
        for (i = 0; i < len; i++) {
            const step_t *s = &trk[j].step[i];
            if (s->time != ST_NOTE) continue;
            for (c = 0; c < s->n && c < 4u; c++, n++) hist[s->note[c] % 12u] += (i & 3u) ? 1u : 2u;
        }
        if (n > most) { most = n; best = j; }
        tot += n;
    }
    if (tot >= 4u) {
        for (r = 0; r < 12u; r++)
            for (i = 0; i < 7u; i++) {
                uint32_t m = SCALE_MASK[TRY[i]];
                for (sc = (int32_t)hist[r], c = 0; c < 12u; c++)
                    sc += (m >> ((c + 12u - r) % 12u)) & 1u ? 2 * (int32_t)hist[c] : -4 * (int32_t)hist[c];
                if (sc > top) { top = sc; e->root = (uint8_t)r; e->mask = (uint16_t)m; }
            }
        e->src = (uint8_t)(1u + best);
        return;
    }
    eu_s = e->seed * 2654435761u + 11u;
    e->root = (uint8_t)(eu_rnd() % 12u);
    e->mask = (uint16_t)SCALE_MASK[NEWS[eu_rnd() % 6u]];
    e->src = 7;
}

/* scale degree d (any integer) of the key from root pitch base: its note */
static int32_t eu_deg(const uint8_t *pc, uint32_t np, int32_t base, int32_t d)
{
    int32_t o = d >= 0 ? d / (int32_t)np : -((-d + (int32_t)np - 1) / (int32_t)np);
    return base + 12 * o + pc[d - o * (int32_t)np];
}

/* the kit (only 0: ALL, its lanes' least common length) or lane only-1 alone (the others as they are, the pattern
 * as long as both need, up to 64) */
static __attribute__((noinline)) void eu_drums(track_t *t, eu_t *e, uint32_t only)
{
    uint8_t on[64];
    uint32_t l, i, j, n, old = (uint32_t)clamp(t->p[P_SLEN], 1, 64), len = only ? old : 1u;
    for (l = 0; l < NLANE; l++) {                        /* the pattern: the lanes' least common length, up to 64 */
        uint32_t a = len, b = e->l[l].n;
        if (!e->l[l].h || (only && l != only - 1u)) continue;
        while (b) { uint32_t x = a % b; a = b; b = x; }
        len = len / a * e->l[l].n > 64u ? 64u : len / a * e->l[l].n;
    }
    if (len < 2u) len = 16;
    if (!only) len *= eu_turns(len, e->m[3]);           /* (V10.16) VARY's turns */
    for (i = 0; i < NSTEP; i++)
        if (!only) step_clear(&t->step[i]);
        else {
            if (i >= old && i < len) t->step[i] = t->step[i % old];   /* (longer: the other lanes repeat) */
            grid_hit(t, i, only - 1u, 0);
        }
    t->p[P_SLEN] = (int16_t)len;
    for (l = only ? only - 1u : 0u; l < (only ? only : NLANE); l++) {
        const eul_t *L = &e->l[l];
        eul_t acc = {(uint8_t)(L->h * e->m[0] / 100u + (e->m[0] && L->h ? 1u : 0u)), L->n, (uint8_t)(L->r + 1u)};
        uint32_t c, nc, v = e->m[3], fill = 0, rs = e->own;   /* (V10.9.08: a user's, its rhythm) */
        if (!L->h || !(n = L->n)) continue;
        nc = (len + n - 1u) / n;
        for (i = 0; i < len; i++) {
            if (!(i % n)) {                              /* (V10.16) each turn of the cycle moved anew */
                c = i / n;
                eu_s = e->seed * 2654435761u + l * 97u + c * 7919u + 1u;
                for (j = 0; j < n; j++) on[j] = (uint8_t)(rs ? (eu_src[trk_index(t)][j] >> l) & 1u : eu_hit(j, L));
                eu_vary(on, 0, n, eu_vc(v, c, nc) >> (l ? 0 : 1));   /* (the kick half as moved) */
                fill = nc > 1u && c + 1u == nc && l ? eu_vc(v, 1, 1) / 3u : 0u;   /* (the last turn's end: rolls) */
            }
            if (on[i % n]) {
                grid_hit(t, i, l, 1);
                if (e->m[0] && eu_hit(i % n, &acc)) grid_acc(t, i, l, 1);
                if (eu_ch(e->m[2] / 2u + (i % n >= n * 3u / 4u ? fill : 0u))) grid_hit_set(t, i, l, 1u + (eu_ch(70) ? LM_X2 : LM_X4));
            } else if (l && eu_ch(e->m[1] * 35u / 100u)) {
                grid_hit_set(t, i, l, 1u + LM_GHOST);
            }
        }
    }
    for (i = 0; !only && i < len; i++)                   /* (ALL: the open hat chokes the closed one) */
        if ((step_lanes_of(t,&t->step[i]) >> 4) & 1u) grid_hit(t, i, 3, 0);
}

/* (V10.28) note nt moved up k notes of the key */
static int32_t eu_up(const eu_t *e, int32_t nt, uint32_t k)
{
    if (!(e->mask & 0xFFFu)) return nt + (int32_t)k * 2;
    while (k) { nt++; if ((e->mask >> ((uint32_t)(nt - e->root + 120) % 12u)) & 1u) k--; }
    return nt;
}
/* (V10.7.67, the owner) the harmony track k's notes follow, bar by bar (four, 64 steps): the scale degree whose triad
 * the other melodic tracks' notes in that bar fit best (beats twice), 0 the key's own where nothing plays (SCL >
 * HARMONY moves it at playback, as every sequence). Returns how many bars had notes */
static __attribute__((noinline)) uint32_t eu_harm(uint32_t k, const eu_t *e, const uint8_t *pc, uint32_t np, int8_t *cd)
{
    uint32_t b, j, i, c, d, nb = 0;
    if (hm_n && k + 1u != (uint32_t)song.g[G_HSKIP]) {  /* (BYTE) SCL > HARMONY on: its progression, not the neighbours'
                                                         * (theirs moved by it too): the key's own chord, every bar, moved
                                                         * onto the progression's at playback (seq.c hm_shift) */
        for (b = 0; b < 4u; b++) cd[b] = 0;
        return np >= 3u ? 4u : 0u;
    }
    for (b = 0; b < 4u; b++) {
        uint32_t h[12] = {0}, tot = 0, top = 0;
        cd[b] = 0;
        for (j = 0; j < trk_live && j < NTRK; j++) {
            uint32_t len = (uint32_t)clamp(trk[j].p[P_SLEN], 1, NSTEP);
            if (j == k || drum_track(&trk[j]) || trk[j].p[P_MUTE]) continue;
            for (i = 0; i < 16u; i++) {
                const step_t *st = &trk[j].step[(b * 16u + i) % len];
                if (st->time != ST_NOTE) continue;
                for (c = 0; c < st->n && c < 4u; c++, tot++) h[(st->note[c] + 120u - e->root) % 12u] += (i & 3u) ? 1u : 2u;
            }
        }
        if (!tot || np < 3u) continue;
        nb++;
        for (d = 0; d < np; d++) {
            uint32_t sc = h[pc[d]] * 3u + h[pc[(d + 2u) % np]] * 2u + h[pc[(d + 4u) % np]] * 2u + (d ? 0u : 1u);
            if (sc > top) { top = sc; cd[b] = (int8_t)d; }
        }
    }
    return nb;
}
static __attribute__((noinline)) void eu_melody(uint32_t k, track_t *t, eu_t *e)
{
    int8_t cd[4];
    uint32_t hh;
    uint8_t on[64], ln[64], pc[12], sq[64];
    int8_t mem[64] = {0};                                   /* (V10.16) the first turn's degrees, hit by hit: the motif */
    const uint8_t *src = eu_src[k % NTRK];
    uint32_t rs = e->own, ns = 0, nh = 0;
    uint32_t n = rs ? e->rl : e->l[0].n ? e->l[0].n : 16u, i, c, np = 0, g = 0, cy, nc = eu_turns(n, e->vary), o, j, vc;
    int32_t ctr = 0, base, deg = 0;
    for (i = 0; e->own && i < 64u; i++)                  /* (V10.28) the recorded notes, in order */
        if (src[i] > 1u) sq[ns++] = src[i];
    for (i = 0; !e->ctr && i < (uint32_t)clamp(t->p[P_SLEN], 1, NSTEP); i++)   /* the register: the notes it had at the
                                                         * first turn (none: C4), kept */
        if (t->step[i].time == ST_NOTE && t->step[i].n) { ctr += t->step[i].note[0]; g++; }
    if (!e->ctr) e->ctr = (uint8_t)clamp(g ? ctr / (int32_t)g : 60, 36, 84);
    ctr = e->ctr;
    eu_key(k, e);
    for (c = 0; c < 12u; c++)
        if ((e->mask >> c) & 1u) pc[np++] = (uint8_t)c;
    if (!np) { pc[0] = 0; np = 1; }
    base = ctr - ((ctr - e->root + 120) % 12);           /* the root at or below the middle */
    if ((hh = eu_harm(k, e, pc, np, cd)) != 0u && (cd[0] != cd[1] || cd[1] != cd[2] || cd[2] != cd[3]) && n <= 16u)
        nc = 64u / n > nc ? 64u / n : nc;               /* (V10.7.67: the neighbours' chords change: four bars) */
    for (i = 0; i < NSTEP; i++) step_clear(&t->step[i]);
    t->p[P_SLEN] = (int16_t)(n * nc);
    eu_s = e->seed * 2654435761u + k * 131u + 7u;
    for (cy = 0; cy < nc; cy++) {                        /* (V10.16) VARY's turns: A, then the motif answered */
        o = cy * n;
        vc = eu_vc(e->vary, cy, nc);
        for (i = 0; i < n; i++) {                        /* (V10.28: the recorded rhythm and its holds, or the euclid) */
            on[i] = (uint8_t)(rs ? src[i] > 1u : eu_hit(i, &e->l[0]));
            for (ln[i] = 1; rs && on[i] && i + ln[i] < n && src[i + ln[i]] == 1u; ln[i]++) {}
        }
        eu_vary(on, ln, n, vc);
        for (i = 0, nh = 0; i < n; i++) nh += on[i];
        for (i = 0, j = 0; i < n; i++) {
            step_t *s = &t->step[o + i];
            int32_t note;
            if (!on[i]) continue;
            if (ns) {                                    /* (V10.28) the recorded notes, in order (V10.7.67: as they
                                                         * were, chords too; VARY's turns their own) */
                int32_t ix = (int32_t)j;
                uint32_t v;
                if (cy && j < 64u && !eu_ch(vc * 6u / 10u)) ix = mem[j];
                if (!cy && j < 64u) mem[j] = (int8_t)ix;
                j++;
                v = sq[(uint32_t)ix % ns];
                note = (int32_t)(v & 0x7Fu);
                s->time = ST_NOTE; s->vel = 100; s->note[0] = (uint8_t)note; s->n = 1;
                if (v & 0x80u) {
                    s->note[s->n++] = (uint8_t)clamp(eu_up(e, note, 2), 24, 108);
                    s->note[s->n++] = (uint8_t)clamp(eu_up(e, note, 4), 24, 108);
                }
            } else {                                     /* (V10.7.66, the owner) CONTOUR RANGE MOTIF CHORD */
            static const uint8_t MT[5] = {0, 2, 3, 4, 8};
            static const int8_t SQ[4] = {0, 2, -1, 1};       /* (the motif's repeats: a sequence) */
            static const uint8_t NEAR[7] = {0, 0, 2, 2, 4, 4, 7};
            int32_t rg = e->m[1] ? e->m[1] : 5, M = MT[e->m[2] % 5u], u, f, d7;
            uint32_t ct = e->m[0] % 7u, q = M ? j % (uint32_t)M : j, tot = M ? (uint32_t)M : nh, sv = eu_s;
            int32_t hc = cd[((o + i) >> 4) & 3u];   /* (V10.7.67) the bar's chord, a degree */
            eu_s = ((e->xm >> (j & 15u)) & 1u ? seed_fuse(e->seed, e->s2, j) : (e->seed + 1u) * 2654435761u) ^ (j + 1u) * 40503u ^ cy * 0x9E37u;   /* (V10.7.66,
                                                         * the owner: each note its seed's: MUTATE crosses two) */
            if (!eu_s) eu_s = 1u;
            if (cy && j < 64u && !eu_ch(vc * 6u / 10u)) deg = mem[j];   /* (VARY: the first turn's note, or a new one) */
            else if (M && j >= (uint32_t)M && j < 64u && !eu_ch(vc * 6u / 10u)) deg = mem[q] + SQ[(j / M) & 3u];
            else {
                u = tot > 1u ? (int32_t)(q * 1000u / (tot - 1u)) : 0;   /* (0..1000 along the motif or the turn) */
                f = ct == 1u ? u : ct == 2u ? 1000 - u : ct == 3u ? 1000 - (u > 500 ? u - 500 : 500 - u) * 2 :
                    ct == 4u ? (u * 2 % 1000 < 500 ? u * 2 % 1000 * 2 : 2000 - u * 2 % 1000 * 2) :
                    ct == 5u ? ((j & 1u) ? 1000 : 0) : ct == 6u ? (int32_t)(eu_rnd() % 1001u) : -1;
                if (f < 0) {                             /* WALK: a step or two, home or the fifth on the beat */
                    int32_t d = j ? (int32_t)(eu_rnd() % 5u) - 2 : 0;
                    if (!(i & 3u) && eu_ch(30)) d = -deg + (eu_ch(50) ? 0 : 4);
                    deg = clamp(deg + d, -rg / 3, rg - 1 - rg / 3);
                } else
                    deg = f * (rg - 1) / 1000 - rg / 3;
                if (hh && np == 7u && eu_ch(!(i & 3u) ? 100u : 40u)) {   /* CHORD: onto the bar's triad (V10.7.67: the
                                                         * beats always) */
                    d7 = ((deg - hc) % 7 + 7) % 7; deg += NEAR[d7] - d7;
                }
            }
            if (!cy && j < 64u) mem[j] = (int8_t)deg;
            j++;
            s->time = ST_NOTE;
            s->vel = (uint8_t)(!(i & 3u) ? 110 : 92);
            s->n = 1;
            if (e->role == 1u) {                         /* (V10.7.67) CHORDS: the bar's triad (a seventh, a ninth
                                                         * now and then), voiced round the middle, CONTOUR its inversion */
                int32_t r0 = hc > 3 ? hc - (int32_t)np : hc, v = (deg % 3 + 3) % 3, x;
                uint32_t nn = 3u + (eu_ch(30) ? 1u : 0u);
                for (c = 0; c < nn; c++) {
                    x = r0 + (c < 3u ? 2 * (int32_t)c : eu_ch(50) ? 6 : 8) + ((int32_t)c < v ? (int32_t)np : 0);
                    s->note[c] = (uint8_t)clamp(eu_deg(pc, np, base, x), 24, 108);
                }
                s->n = (uint8_t)nn;
            } else if (e->role == 2u) {                  /* BASS: an octave down; the root on the bar's first hit and the
                                                         * beats, else the fifth, the octave or a step to the next root */
                int32_t nx = cd[(((o + i) >> 4) + 1u) & 3u], x = hc;
                if (i & 3u) x = eu_ch(40) ? hc + 4 : eu_ch(50) ? hc + (int32_t)np : nx + (eu_ch(50) ? 1 : -1);
                s->note[0] = (uint8_t)clamp(eu_deg(pc, np, base, x) - 12, 24, 108);
            } else if (e->role == 3u) {                  /* ARP: the chord's tones in turn (RANGE how many, CONTOUR the
                                                         * order: UP DOWN ARCH, else as the seeds fuse) */
                uint32_t tn = (uint32_t)(rg < 3 ? 3 : rg > 8 ? 8 : rg), a = ct == 2u ? tn - 1u - q % tn : ct == 3u ? (q / (tn - 1u) & 1u ?
                              tn - 1u - q % (tn - 1u) : q % (tn - 1u)) : ct == 1u ? q % tn : eu_rnd() % tn;
                s->note[0] = (uint8_t)clamp(eu_deg(pc, np, base, (hc > 3 ? hc - (int32_t)np : hc) + (int32_t)a * 2), 24, 108);
            } else
                s->note[0] = (uint8_t)clamp(eu_deg(pc, np, base, deg), 24, 108);
            eu_s = sv;
            note = s->note[0];
            }
            for (c = 1; c < ln[i] && i + c < n; c++) {   /* held over the gap */
                t->step[o + i + c].time = ST_TIE;
                t->step[o + i + c].n = 0;
            }
        }
    }
}

/* (JIANT FM V10.9.08, the owner: "EUCLID a modifier of the sequence, not an extra engine that does not read it") a
 * sequence of the user's (eu_take): EUCLID works on it, from it as it was taken (eu_bk) each time. STEPS its length
 * (shorter: cut, longer: it repeats), ROTATE its steps later, the notes and every detail kept (a kit: the whole's, any
 * lane picked); HITS fewer: hits taken out evenly (the first kept), more: one in the middle of the widest gap, a copy of
 * the hit opening it (a kit's ALL: HITS% a share of every lane's, 100 its own). Each value back: the sequence as it was.
 * MODES, VARY and ROLE then work on what that made. (BYTE: eu_mod and eu_fit in the second code segment, eu_gen its
 * gate: the segment missing, EUCLID generates from the sequence as before) */
#define eu_md(k, e) ((e)->own && eu_bk_k == (k))
C2_IN static uint32_t eu_lv(const track_t *t, const step_t *s, uint32_t l)   /* lane l's hit (1 + its mode), l NLANE a note */
{
    return l >= NLANE ? s->time == ST_NOTE && s->n : (step_lanes_of(t, s) >> l) & 1u ? 1u + step_lmode(s, l) : 0u;
}
C2_IN static __attribute__((noinline)) void eu_fit(track_t *t, uint32_t n, uint32_t l, uint8_t *hp, uint32_t pct)
{
    uint8_t p[64];
    uint32_t c = 0, i, j, d, tg = *hp;
    for (i = 0; i < n; i++)
        if (eu_lv(t, &t->step[i], l)) p[c++] = (uint8_t)i;
    tg = tg == 0xFFu ? c : tg == 0xFEu ? (c * pct + 50u) / 100u : tg;   /* (0xFF: its own; 0xFE: ALL's share) */
    tg = tg > n ? n : tg;
    *hp = (uint8_t)tg;
    for (j = d = 0; tg < c && j < c; j++) {              /* fewer: taken out evenly, the first kept */
        if (d < tg && j == d * c / tg) { d++; continue; }
        if (l < NLANE) grid_hit(t, p[j], l, 0);
        else for (i = p[j]; i == p[j] || (i < n && t->step[i].time == ST_TIE); i++) step_clear(&t->step[i]);
    }
    for (; c < tg && (c || l < NLANE); c++) {           /* more: each in the middle of the widest gap, a copy of the hit
                                                         * that opens it (a lane with none: a plain hit on the first step) */
        uint32_t at = 0, w = 0, f = n, z = n;
        for (i = 0; i < n; i++)
            if (eu_lv(t, &t->step[i], l)) {
                if (z < n && i - z > w) w = i - z, at = z;
                if (f == n) f = i;
                z = i;
            }
        if (z < n && n - z + f > w) w = n - z + f, at = z;
        i = (at + w / 2u) % n;
        if (l >= NLANE) t->step[i] = t->step[at];
        else grid_hit_set(t, i, l, z < n ? eu_lv(t, &t->step[at], l) : 1u);
    }
}
C2_FN static void eu_mod(track_t *t, eu_t *e)
{
    uint32_t dr = drum_track(t) != 0, ol = (uint32_t)clamp(eu_bk.slen, 1, 64), i;
    eul_t *A = dr ? &e->a : &e->l[0];
    uint32_t n = A->n;
    memcpy(t->step, eu_bk.st, sizeof eu_bk.st);         /* (past its length as it was: a sequencer's) */
    for (i = 0; i < n; i++) t->step[(i + A->r) % n] = eu_bk.st[i % ol];
    t->p[P_SLEN] = (int16_t)n;
    for (i = 0; dr && i < NLANE; i++) { e->l[i].n = (uint8_t)n; eu_fit(t, n, i, &e->l[i].h, e->a.h); }
    if (!dr) eu_fit(t, n, NLANE, &A->h, 100);
}

/* the pattern of track k written again from its settings */
static __attribute__((noinline)) void eu_gen(uint32_t k, uint32_t hand)
{
    track_t *t = &trk[k % NTRK];
    eu_t *e = eu_of(k);
    if (hand && fm1_ms - eu_ms > 2000u) undo_mark();     /* (a new gesture: an UNDO point; MUTATE's turns none) */
    eu_ms = hand ? fm1_ms : eu_ms;
    load_begin(t, LOAD_PAT);
    if (eu_md(k, e) && bt_hw_seg()) {                                   /* (V10.9.08) a user's sequence: modified, then MODES VARY ROLE
                                                         * on what that made */
        eu_mod(t, e);
        if (!(e->vary | e->m[0] | e->m[1] | e->m[2] | e->m[3] | e->role)) goto done;
        eu_grab(k, e->rl = (uint8_t)t->p[P_SLEN]);
    }
    if (drum_track(t)) eu_drums(t, e, e->lane % (NLANE + 1u)); else eu_melody(k, t, e);
done:
    load_end(t);
    pat_sig[k % NTRK] = ~steps_sig(t);                   /* (the user's steps now) */
    e->sg = steps_sig(t);                                /* (V10.28: its own, not taken again) */
    ui.force = 1;
}

/* the knob views (params.c page_desc: ids ID_EU0 + EK_*): their values and descriptions for the selected track */
static int16_t eu_v[EK_N];
static param_desc_t eu_d;
static const param_desc_t *eu_desc(uint32_t k, int16_t **valp)
{
    const char *const *LN = DRUM_AB;                  /* (eng_drum.c's) */
    static const char *const MD[2][EU_M] = {{"CONTOUR", "RANGE", "MOTIF", "VARY"}, {"ACCENT", "GHOST", "RATCHET", "VARY"}};
    static const char *const CT[7] = {"WALK", "UP", "DOWN", "ARCH", "WAVE", "LEAP", "RANDOM"};   /* (V10.7.66, the owner) */
    static const char *const MO[5] = {"OFF", "2", "3", "4", "8"};
    static const char *const RO[4] = {"MELODY", "CHORDS", "BASS", "ARP"};   /* (V10.7.67, the owner) */
    eu_t *e = eu_of(song.sel);
    uint32_t dr = drum_track(TSEL) != 0;
    uint32_t al = dr && !(e->lane % (NLANE + 1u));
    eul_t *L = al ? &e->a : &e->l[dr ? (e->lane + NLANE) % (NLANE + 1u) : 0];
    k %= EK_N;
    uint32_t md = eu_md(song.sel, e);
    const eul_t *W = md && dr ? &e->a : L;               /* (V10.9.08: a kit's STEPS and ROTATE the whole's) */
    eu_d.fmt = F_INT; eu_d.min = 0; eu_d.def = 0; eu_d.names = 0;
    if (k == EK_HITS && al) { eu_d.label = md ? "HITS%" : "DENSITY"; eu_d.max = md ? 200 : 8; eu_v[k] = L->h; }
    else if (k == EK_HITS) { eu_d.label = "HITS"; eu_d.max = W->n; eu_v[k] = L->h; }
    else if (k == EK_STEPS) { eu_d.label = "STEPS"; eu_d.min = 2; eu_d.max = 64; eu_v[k] = W->n; }
    else if (k == EK_ROT) { eu_d.label = "ROTATE"; eu_d.max = W->n > 1u ? W->n - 1 : 0; eu_v[k] = W->r; }
    else if (k == EK_K4 && dr) { eu_d.label = "LANE"; eu_d.fmt = F_ENUM; eu_d.max = NLANE; eu_d.names = LN; eu_v[k] = e->lane; }
    else if (k == EK_K4) { eu_d.label = "ROLE"; eu_d.fmt = F_ENUM; eu_d.max = 3; eu_d.names = RO; eu_v[k] = e->role; }   /* (V10.8.35, the
                                                         * owner: what the track plays, up front; VARY on MELODY) */
    else {
        eu_d.label = MD[dr][k - EK_M0]; eu_d.max = 100; eu_v[k] = e->m[k - EK_M0];
        if (!dr && k == EK_M0) { eu_d.fmt = F_ENUM; eu_d.max = 6; eu_d.names = CT; }   /* (a melody: CONTOUR RANGE MOTIF CHORD) */
        else if (!dr && k == EK_M0 + 1u) { eu_d.min = 2; eu_d.max = 15; eu_v[k] = e->m[1] ? e->m[1] : 5; }
        else if (!dr && k == EK_M0 + 2u) { eu_d.fmt = F_ENUM; eu_d.max = 4; eu_d.names = MO; }
        else if (!dr) eu_v[k] = e->vary;
    }
    *valp = &eu_v[k];
    return &eu_d;
}
/* knob k turned to v: the setting, then (not LANE) the pattern again */
static void eu_put(uint32_t k, int32_t v)
{
    eu_t *e = eu_of(song.sel);
    uint32_t dr = drum_track(TSEL) != 0;
    uint32_t al = dr && !(e->lane % (NLANE + 1u));
    eul_t *L = al ? &e->a : &e->l[dr ? (e->lane + NLANE) % (NLANE + 1u) : 0], *W;
    uint32_t md, i;
    if (k == EK_K4 && dr) { e->lane = (uint8_t)clamp(v, 0, NLANE); ui.force = 1; return; }
    md = eu_md(song.sel, e);                             /* (V10.9.08) a modifier of the user's sequence: a kit's
                                                         * STEPS and ROTATE the whole's (any lane picked), ALL's HITS a
                                                         * share of each lane's own (%), STEPS each lane's own hits again */
    W = md && dr ? &e->a : L;
    if (k == EK_HITS) { L->h = (uint8_t)clamp(v, 0, al ? (md ? 200 : 8) : W->n); for (i = 0; md && al && i < NLANE; i++) e->l[i].h = 0xFE; }
    else if (k == EK_STEPS) {
        W->n = (uint8_t)clamp(v, 2, 64); W->r %= W->n;
        if (!al && L->h > L->n) L->h = L->n;
        for (i = 0; md && i < NLANE; i++) e->l[i].h = 0xFF;
        if (md) e->a.h = 100;
    }
    else if (k == EK_ROT) W->r = (uint8_t)clamp(v, 0, W->n - 1);
    else if (k == EK_K4) e->role = (uint8_t)clamp(v, 0, 3);
    else if (!dr && k == EK_M0 + 3u) e->vary = (uint8_t)clamp(v, 0, 100);
    else e->m[(k - EK_M0) % EU_M] = (uint8_t)clamp(v, 0, 100);
    if (al && k < EK_K4 && !md) eu_kit(e);               /* (ALL: the kit again, of DENSITY, STEPS, ROTATE) */
    if (song_busy_say()) return;
    eu_anchor(song.sel);                                 /* (V10.16) what is dialled: MUTATE's anchor */
    eu_gen(song.sel, 1);
}

/* (V10.8.35, the owner: MUTATE back, compact) track k's settings moved from the anchor (what was dialled: it orbits it),
 * as far as VARY (a quarter at least): always a new seed (a melody: the anchor's notes crossed with a new seed's), HITS
 * (DENSITY) and ROTATE, the MODES; a lane picked: that lane's. (V10.16's AMOUNT, MODE and WHAT, its page's picture gone) */
static void eu_mutate(uint32_t k, eu_t *e)
{
    uint32_t dr = drum_track(&trk[k]) != 0, sl = e->lane % (NLANE + 1u), i, al = dr && !sl, p;
    eul_t *L = al ? &e->a : &e->l[dr ? sl - 1u : 0u];
    int32_t d;
    mut_n[k % NTRK]++;                                   /* (V10.6z3) the editor's MUTATE push (editor.c) */
    memcpy((uint8_t *)e + EU_Z0, eu_z[k], EU_ZN);
    p = dr ? e->m[3] : e->vary;
    p = p < 25u ? 25u : p;
    d = (int32_t)(1u + p / 40u);
    eu_s ^= fm1_ms * 2654435761u + k + mut_n[k % NTRK] * 0x9E3779B9u;   /* (V10.7.66: each mutation its own) */
    if (dr) e->seed = (uint16_t)(eu_rnd() | 1u);
    else {                                               /* (V10.7.66) four to twelve of sixteen notes a new seed's */
        do e->s2 = (uint16_t)(eu_rnd() | 1u); while (__builtin_popcount((uint32_t)(e->s2 ^ e->seed)) < 6);
        do e->xm = (uint16_t)eu_rnd(); while (__builtin_popcount(e->xm) < 4 || __builtin_popcount(e->xm) > 12);
    }
    if (L->n) {
        uint32_t md = eu_md(k, e);                       /* (V10.9.08: a user's sequence: ALL's share kept, a lane's
                                                         * ROTATE the whole's) */
        if (eu_ch(p) && !(al && md)) L->h = (uint8_t)clamp((int32_t)L->h + (eu_ch(50) ? d : -d), al || !dr ? 1 : 0, al ? 8 : L->n);
        if (md && dr) L = &e->a;
        if (eu_ch(p)) L->r = (uint8_t)((L->r + eu_rnd() % (1u + p * L->n / 200u)) % L->n);
        if (al && !md) eu_kit(e);
    }
    for (i = 0; i < 3u; i++) {                           /* (a melody's CONTOUR RANGE MOTIF, a kit's ACCENT GHOST RATCHET) */
        static const uint8_t MX[2][3] = {{6, 15, 4}, {100, 100, 100}};
        int32_t st = dr ? (int32_t)p / 2 : 1 + (int32_t)p / 50;
        if (eu_ch(p)) e->m[i] = (uint8_t)clamp((int32_t)e->m[i] + (int32_t)(eu_rnd() % (uint32_t)(2 * st + 1)) - st, 0, MX[dr][i]);
    }
    eu_gen(k, 0);
}
/* called every UI frame: playing (not a song's chain), each track with EVERY on mutates in the last beat of every EVERY
 * bars (the pattern new from the next bar) */
static void eu_tick(void)
{
    uint32_t k, b = bar_n;
    for (k = 0; !song.playing && k < NTRK; k++) eu[k].bar = 0;   /* (stopped: from the top again) */
    if (!song.playing || chain_busy() || beat_n != 3u || beat_pos < beat_samples() / 2u) return;
    for (k = 0; k < NTRK; k++) {
        eu_t *e = &eu[k];
        if (!e->on || !e->mu[0] || e->bar == (uint8_t)(b + 1u) || (b + 1u) % (1u << (e->mu[0] - 1u))) continue;
        e->bar = (uint8_t)(b + 1u);
        eu_mutate(k, e);
        if (k == song.sel) ui.force = 1;
    }
}

/* (V10.8.37, the owner: MUTATE's page gone) EUCLID, OCT+ held and KNOB 4 turned: EVERY (OFF, 1 2 4 8 bars; on: the
 * anchor now), a tag on the ring. (BYTE: the held OCT+ on EUCLID alone, ui_input.c edit_param and its OCT keys) */
static uint8_t eu_hold;                                   /* OCT+ down on EUCLID: 1, 2 once KNOB 4 turned (no mutation let go) */
static __attribute__((noinline)) void eu_every(int32_t steps)
{
    eu_t *e = eu_of(song.sel);
    int32_t v = clamp((int32_t)e->mu[0] + steps, 0, EU_EV);
    if (!e->mu[0] && v > 0) eu_anchor(song.sel);
    e->mu[0] = (uint8_t)v;
    eu_hold = 2;
    ui.force = 1;
}
/* MODES / MELODY: OCT+ a new variation, OCT- the one before; (V10.8.35) EUCLID: OCT+ a mutation now, OCT- back to the
 * anchor (what was dialled) */
static void eu_oct(int up, int mu)
{
    eu_t *e = eu_of(song.sel);
    if (song_busy_say()) return;
    if (mu) {
        if (up) eu_mutate(song.sel, e);
        else { memcpy((uint8_t *)e + EU_Z0, eu_z[song.sel], EU_ZN); e->seed = eu_zs[song.sel]; e->xm = 0; eu_gen(song.sel, 1); }
        ui_message(up ? "MUTATED" : "ANCHOR");
        return;
    }
    if (up) { e->prev = e->seed; e->seed = (uint16_t)(e->seed * 25173u + 13849u); }
    else { uint16_t s = e->seed; e->seed = e->prev; e->prev = s; }
    eu_anchor(song.sel);
    eu_gen(song.sel, 1);
    ui_message(up ? "NEW VARIATION" : "VARIATION BEFORE");
}

/* ------------------------------------------------------------- the graph --- */
/* (JIANT FM V10.8.35, the owner: the ring simplified for the flash; BYTE eumel: as FM, for the melodic EUCLID's room)
 * one ring of dots, the cycle of STEPS at the turn playing: its hits lit (an accent larger), the step playing white,
 * ROTATE a mark outside its first step; a DRUM track the lane picked (ALL: a step any lane hits). A melody: its key in
 * the ring (BYTE's: the root, the scale, where it comes from). (V10.24's concentric lanes, their list, the roll and
 * VARY's turns gone) */
static __attribute__((noinline)) void graph_euclid(const track_t *t)
{
    const eu_t *e = eu_of(song.sel);
    uint32_t dr = drum_track(t) != 0, len = (uint32_t)clamp(t->p[P_SLEN], 1, NSTEP), sl = dr ? e->lane % (NLANE + 1u) : 1u, i;
    const eul_t *L = sl ? &e->l[sl - 1u] : &e->a;
    uint32_t n = L->n && L->n < len ? L->n : len, now = song.playing ? t->seq_idx % len : ~0u, base = now != ~0u ? now / n * n : 0u;
    int32_t h = (int32_t)graph_h(), cy = h / 2, rad = h / 2 - 10 < 54 ? h / 2 - 10 : 54;
    uint16_t col = T_THEME;
    char b[12];
    if (base + n > len) base = len - n;                 /* (STEPS that do not divide the pattern: its last n) */
    if (e->mu[0]) {                                     /* (V10.8.37) MUTATE's EVERY, a tag (none: OFF) */
        static const char EV[EU_EV][8] = {"EVERY 1", "EVERY 2", "EVERY 4", "EVERY 8"};
        cv_text(6, 2, &AF_X, EV[(e->mu[0] - 1u) % EU_EV], T_ACCENT);
    }
    if (!dr) {                                          /* (BYTE) the key, in the ring: its root, its scale, its source */
        cv_text_in(90, cy - 18, 60, &AF_M, N_NOTE[e->root % 12u], T_TEXT, T_SURF);
        for (i = 1; i < NELEM(SCALE_MASK) && SCALE_MASK[i] != e->mask; i++) {}
        if (i < NELEM(SCALE_MASK))
            cv_text_in(90, cy + 1, 60, &AF_X, PN_AT(N_SCALE, i), T_TEXT, T_SURF);
        if (e->own) str_cpy(b, "YOUR SEQ", sizeof b);
        else if (e->src == 0u) str_cpy(b, "SCL", sizeof b);
        else if (e->src == 7u) str_cpy(b, "NEW KEY", sizeof b);
        else { str_cpy(b, "FROM T1", sizeof b); b[6] = (char)('0' + e->src); }
        cv_text_in(90, cy + 13, 60, &AF_X, b, e->src == 7u ? T_ACCENT : T_TEXT, T_SURF);
    }
    for (i = 0; i < n; i++) {
        uint32_t a = i * 65536u / n + 49152u, lm;
        int32_t x = 120 + ((rad * og_cos(a)) >> 15), y = cy + ((rad * og_sin(a)) >> 15), r = n > 24u ? 1 : 2;
        const step_t *s = &t->step[base + i];
        lm = dr ? step_lanes_of(t, s) & (sl ? 1u << (sl - 1u) : 0xFFu) : s->time == ST_NOTE && s->n;
        if (i == L->r % n)                              /* ROTATE: where the cycle starts */
            cv_rect(120 + (((rad + 7) * og_cos(a)) >> 15), cy + (((rad + 7) * og_sin(a)) >> 15), 2, 2, T_ACCENT);
        if (!lm) { cv_rect(x, y, 1, 1, T_DIM); continue; }
        if (dr && (step_accents_of(t, s) & lm)) r++;
        cv_rect(x - r, y - r, 2 * r + 1, 2 * r + 1, base + i == now ? T_TEXT : col);
    }
}
