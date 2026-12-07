/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Juan Ignacio Antonucci (Juan Jiant) */
/* (BYTE v1.1b12, USER) the formula generator with mixed seeds, in the old USER generator's place (fvm_gen.c's
 * fvm_invent), after the approved prototype (usergen/gen.mjs; its texts bit for bit: tests/usergen_test.c).
 *
 * A seed's genome: 4 roles x 24 bytes, RITMO TONO NOTAS ESPACIO, each role its own xorshift32 stream from (seed, role,
 * engine, try): byte 0 of a role its KIND (the structure), the rest its numbers (the holes). On the device: SEED A
 * (P_E2), SEED B, MEZCLA (P_E3: the matrix moves both), MUTA (EDIT > USER). MEZCLA hands the roles over from A to B one
 * at a time, in an order hashed from (A, B): while a role hands over its numbers glide and its notes switch one by one;
 * its KIND snaps when they have arrived. MUTA 1..63 nudges numbers, 64..127 takes one role from a reference genome
 * (Juan's references). The host's builds (UG_FUNC: tests, the prototype's parity) also have SEED C D and the roles'
 * owners, RAREZA (a role's "pure math" forms: y lg lz ca, not in the FVM yet) and FLOAT's grammar (the FUNC library's
 * calls, which a MATH text may not make yet); FUNC USER is usergen_func.c.
 * The judge (the UI core only, never the audio): compiled, its CPU estimated under the cap, run over 8 windows of
 * 128 + 512 samples: silent, stuck, DC refused; a failure the next try (one role re-drawn: SPACE, RHYTHM, MELODY,
 * TIMBRE ...), 12 at most; none: a sawtooth (t). The same knobs the same text: the part keeps the knobs, not the text */
#ifndef USERGEN_H
#define USERGEN_H                                       /* (the knobs and the calls: engines.c's math_poll_ws, before) */
#define UG_GRAMMAR 1u                                   /* (the grammar's version) */
#ifndef UG_FUNC
#define UG_FUNC 0                                       /* (FUNC USER, usergen_func.c: the whole piece; 1 when the flash has
                                                         * its ~6 KB: the host tests build it) */
#endif
#define UG_FULL UG_FUNC                                 /* (the host's builds: every knob, the screen's letters) */
#ifndef UG_ROLES
#define UG_ROLES UG_FUNC                                /* (SEED C D and the roles' owners: no knob for them on the device
                                                         * yet; the host's builds have them) */
#endif
/* (v1.4.8 cleanup) RAREZA's forms (y ca lz lg tw fb) and FLOAT USER's grammar (UG_RAREZA UG_FLOAT, never on in the
 * firmware): FUNC's library calls, gone with its language; RAREZA's knobs stay, stored and mixed */
enum { UG_R, UG_T, UG_M, UG_S };
#define UG_NS 24u
/* the knobs a part keeps (no RAM, no pool to spare): two of its parameters a MATH part never reads (core.h: DRUM's
 * IMAGE, WAVE's MORPH; saved with the project as every parameter, a byte each): P_DXIMG SEED B (0 .. 191), P_MORPH
 * MUTA (0 .. 127); SEED A is P_E2, MEZCLA P_E3. SEED C D, the roles' owners, RAREZA and TECHO wait for room (the
 * generator takes them: C D off, AUTO owners, RAREZA 0, TECHO NORM) */
#define P_UGB P_DXIMG
#define P_UGM P_MORPH
typedef struct { uint32_t a, b; int32_t c, d; uint32_t mez, muta, rza, rzb; uint8_t own[4]; } ug_kn_t;   /* own: 0 AUTO, 1..4 A..D */
typedef struct { uint8_t g[4][UG_NS]; uint8_t rz[4]; } ug_gen_t;
/* part tr's knobs (SEED A, MEZCLA given) */
static void ug_knobs(uint32_t tr, uint32_t seed, uint32_t mez, ug_kn_t *kn)
{
    const int16_t *p = trk[tr % NTRK].p;
    kn->a = seed; kn->b = (uint32_t)clamp(p[P_UGB], 0, 191); kn->c = kn->d = -1; kn->mez = mez;
    kn->muta = (uint32_t)clamp(p[P_UGM], 0, 127); kn->rza = kn->rzb = 0;
    kn->own[0] = kn->own[1] = kn->own[2] = kn->own[3] = 0;
}
static uint32_t ug_text(gq_work_t *w, char *b, uint32_t eng, const ug_kn_t *kn, uint32_t techo);
#endif
#ifndef USERGEN_C
#define USERGEN_C

#define ug_h32 fvm_hash
static uint32_t ug_xs(uint32_t s) { if (!s) s = 0x9E3779B9u; s ^= s << 13; s ^= s >> 17; s ^= s << 5; return s; }
static uint32_t ug_st(uint32_t seed, uint32_t role, uint32_t eng, uint32_t k)
{
    return ug_xs(ug_xs((seed + 1u) * 2654435761u ^ (role + 1u) * 0x9E3779B9u ^ (eng + 1u) * 0x85EBCA6Bu ^ k * 40503u));
}
#define UG_B(s) ((s) = ug_xs(s), (s) >> 24)
/* a seed's genome at try k: one role re-drawn a try, SPACE RHYTHM MELODY TIMBRE in turn (its salt the times picked) */
static void ug_genome(uint8_t g[4][UG_NS], uint32_t seed, uint32_t eng, uint32_t k)
{
    static const uint8_t RI[4] = {1, 3, 2, 0};          /* (the role's place in that order) */
    uint32_t r, i;
    for (r = 0; r < 4u; r++) {
        uint32_t s = ug_st(seed, r, eng, k ? (k - 1u - RI[r] + 4u) / 4u * 977u : 0u);
        for (i = 0; i < UG_NS; i++) g[r][i] = (uint8_t)UG_B(s);
    }
}
/* the references (MUTA 64..127), sparse: (index, value) pairs of the bytes not 128, 255 a role's end; 4 x 4 roles */
static const uint8_t UG_REF[80] = {
    0,52,1,90,255,0,0,255,0,192,1,0,3,100,255,0,0,255,0,208,1,60,2,200,255,0,74,1,90,255,3,140,255,0,64,255,0,52,1,40,255,0,37,255,0,64,3,160,255,0,0,255,0,104,1,140,2,77,255,0,185,255,0,64,255,1,200,255
};
static void ug_ref(uint8_t *o, uint32_t eng, uint32_t ref, uint32_t role)
{
    const uint8_t *p = UG_REF;
    (void)eng;
    uint32_t n = (ref & 3u) * 4u + (role & 3u), i;
    while (n) n -= *p++ == 255u;                        /* (its role: past n ends) */
    for (i = 0; i < UG_NS; i++) o[i] = 128u;
    for (; *p != 255u; p += 2) o[p[0]] = p[1];
}
/* knobs -> one genome (try k); who[r]: the owner's letter (or 'a'..: handing over), for the screen */
static void ug_mix(ug_gen_t *G, uint32_t eng, const ug_kn_t *kn, uint32_t k, char *who)
{
    uint8_t A[4][UG_NS], B[4][UG_NS], X[4][UG_NS];
    uint32_t P[4] = {0, 1, 2, 3}, h = ug_h32(kn->a * 193u + kn->b + 1u), i, r, x = kn->mez * 1024u / 127u;
    ug_genome(A, kn->a, eng, k);
    ug_genome(B, kn->b, eng, k);
    for (i = 3; i; i--) { uint32_t j = h % (i + 1u), q = P[i]; h = ug_h32(h); P[i] = P[j]; P[j] = q; }
    for (r = 0; r < 4u; r++) {
        uint32_t o = UG_ROLES ? kn->own[r] : 0u, rank = 0, f;
        if (o && (o <= 2u || (o == 3u ? kn->c : kn->d) >= 0)) {   /* (a role's owner set: that seed's alone) */
            if (o <= 2u) memcpy(G->g[r], o == 1u ? A[r] : B[r], UG_NS);
            else { ug_genome(X, (uint32_t)(o == 3u ? kn->c : kn->d), eng, k); memcpy(G->g[r], X[r], UG_NS); }
#if UG_RAREZA || UG_FULL
            G->rz[r] = (uint8_t)(o & 1u ? kn->rza : kn->rzb);
            if (who) who[r] = (char)('A' + o - 1u);
#endif
            continue;
        }
        while (P[rank] != r) rank++;
        f = x < rank * 256u ? 0u : x - rank * 256u > 256u ? 256u : x - rank * 256u;
        if (f >= 256u) memcpy(G->g[r], B[r], UG_NS);
        else {
            G->g[r][0] = A[r][0];
            for (i = 1; i < UG_NS; i++)
                G->g[r][i] = r == UG_M && i >= 8u ? (f * 16u > ((i * 7u + 3u) & 15u) * 256u + 128u ? B[r][i] : A[r][i]) :
                             (uint8_t)(A[r][i] + (((int32_t)B[r][i] - A[r][i]) * (int32_t)f + 128 + 65536) / 256 - 256);
        }
#if UG_RAREZA || UG_FULL
        G->rz[r] = (uint8_t)(f >= 256u ? kn->rzb : kn->rza + (((int32_t)kn->rzb - (int32_t)kn->rza) * (int32_t)f + 65536) / 256 - 256);
        if (who) who[r] = f >= 256u ? 'B' : f ? 'a' + (char)(f * 25u / 256u) : 'A';
#endif
    }
    if (kn->muta && kn->muta < 64u) {                   /* nudges: each number with chance ~muta / 128, at least one */
        uint32_t s = ug_st(kn->a * 191u + kn->b, 7u, eng, kn->muta + k * 128u), force = (UG_B(s) * 92u) >> 8;
        for (r = 0; r < 4u; r++)
            for (i = 1; i < UG_NS; i++)
                if (UG_B(s) < kn->muta * 2u || r * 23u + i - 1u == force) {
                    uint32_t d = 4u + kn->muta * 2u, sg = UG_B(s) & 1u;
                    int32_t v = G->g[r][i] + (sg ? 1 : -1) * (int32_t)(1u + ((UG_B(s) * d) >> 8));
                    G->g[r][i] = (uint8_t)(v < 0 ? 0 : v > 255 ? 255 : v);
                }
        for (r = 0; r < 4u; r++)
            if (UG_B(s) * 3u < kn->muta) G->g[r][0] = (uint8_t)UG_B(s);
    } else if (kn->muta >= 64u) {                       /* a cross: one role from a reference */
        uint32_t v = kn->muta - 64u;
        ug_ref(G->g[v & 3u], eng, v >> 2, v & 3u);
#if UG_RAREZA || UG_FULL
        G->rz[v & 3u] = 0;
        if (who) who[v & 3u] = 'R';
#endif
    }
}

/* ---------------------------------------------------------------- the texts */
typedef struct { char b[96]; uint32_t n; } ug_s_t;
static void ug_c(ug_s_t *o, char c) { if (o->n < sizeof o->b - 1u) o->b[o->n++] = c; o->b[o->n] = 0; }
static void ug_a(ug_s_t *o, const char *s) { while (*s) ug_c(o, *s++); }
static void ug_d(ug_s_t *o, int32_t v) { char t[12]; fmt_int(t, v); ug_a(o, t); }   /* (libc.c's) */
static void ug_cat(ug_s_t *o, const ug_s_t *s) { ug_a(o, s->b); }
#define UG_PICK(b, a) ((a)[((b) * (sizeof (a) / sizeof (a)[0])) >> 8])
/* the scales as masks (bit k: k semitones): AEOLIAN DORIAN PHRYGIAN MIN-PENTA MAJ-PENTA IONIAN HARMONIC CHROMATIC */
static const uint16_t UG_SCL[8] = {0x5AD, 0x6AD, 0x5AB, 0x4A9, 0x295, 0xAB5, 0x9AD, 0xFFF};
static const uint8_t UG_SCN[8] = {7, 7, 7, 5, 5, 7, 7, 12};
static uint32_t ug_deg(uint32_t scale, uint32_t k)     /* scale's k-th degree (k < UG_SCN), in semitones */
{
    uint32_t b = 0;
    while (!(UG_SCL[scale] >> b & 1u) || k--) b++;
    return b;
}
/* the melody: n semitones over the root (bias: the share of the root) */
static void ug_notes(const uint8_t *m, uint32_t n, uint32_t span, uint32_t bias, uint8_t *out)
{
    uint32_t L = UG_SCN[m[1] >> 5], i;
    for (i = 0; i < n; i++) {
        uint32_t b = m[8 + i], d = (b * span) >> 8;
        if (L < 12u && b < bias) { out[i] = 0; continue; }
        if (d > 3u * L - 1u) d = 3u * L - 1u;
        out[i] = (uint8_t)(ug_deg(m[1] >> 5, d % L) + 12u * (d / L));
    }
}
static uint32_t ug_euclid(uint32_t k, uint32_t rot)
{
    uint32_t m = 0, i;
    for (i = 0; i < 16u; i++) if ((i * k) % 16u < k) m |= 1u << (15u - ((i + rot) & 15u));
    return m & 0xFFFFu;
}
static void ug_wrap(ug_s_t *o, const ug_s_t *x, const ug_s_t *y)   /* (x)y, or x when y is empty */
{
    o->n = 0; o->b[0] = 0;
    if (y->n) { ug_c(o, '('); ug_cat(o, x); ug_c(o, ')'); ug_cat(o, y); } else ug_cat(o, x);
}

/* BYTE: (TIMBRE(PITCH))RHYTHM)SPACE, 63 characters at most */
static void ug_btim(ug_s_t *o, uint32_t kind, const ug_s_t *p, const ug_gen_t *G, uint32_t K)
{
    static const uint8_t FO[4] = {97, 127, 151, 199};
    const uint8_t *t = G->g[UG_T];
    o->n = 0; o->b[0] = 0;
    if (kind == 4u) { ug_a(o, "sin("); ug_cat(o, p); ug_c(o, ')'); return; }
    if (kind == 5u || kind == 6u) { ug_c(o, '('); ug_cat(o, p); ug_c(o, ')'); }
    else ug_cat(o, p);
    switch (kind) {
    case 1: ug_a(o, "^t>>"); ug_d(o, (int32_t)K); break;
    case 2: ug_a(o, "&t>>"); ug_d(o, (int32_t)K); break;
    case 3: ug_a(o, "|t>>"); ug_d(o, (int32_t)K); break;
    case 5: ug_a(o, "&128"); break;
    case 6: ug_c(o, '%'); ug_d(o, UG_PICK(t[2], FO)); break;
    }
}
static void ug_byte(ug_s_t *out, const ug_gen_t *G)
{
    static const uint8_t M7[7] = {1, 2, 3, 4, 5, 6, 8}, M3[3] = {3, 5, 7}, RK[12] = {1, 1, 2, 2, 3, 4, 4, 0, 1, 4, 2, 1},
                         CODE[17] = {48, 51, 54, 57, 60, 64, 68, 72, 76, 81, 86, 91, 96, 102, 108, 114, 121},
                         M4[4] = {1, 2, 3, 4};
    const uint8_t *r = G->g[UG_R], *t = G->g[UG_T], *m = G->g[UG_M], *s = G->g[UG_S];
    uint32_t SH = 10u + ((m[3] * 4u) >> 8), L = UG_SCN[m[1] >> 5], mk = m[0] >> 6, kind = (t[0] * 7u) >> 8,
             K = 6u + ((t[1] * 7u) >> 8), S = 3u + ((r[1] * 4u) >> 8), rk = UG_PICK(r[0], RK), sk = s[0] >> 6,
             SK = 5u + ((s[1] * 6u) >> 8), i;
    uint8_t nt[8];
    ug_s_t P = {{0}, 0}, rhy = {{0}, 0}, spc = {{0}, 0}, a, b, c;
    if (mk == 0u) { ug_a(&P, "t*"); ug_d(&P, UG_PICK(m[5], M7)); }
    else if (mk == 2u) { ug_a(&P, "t*("); ug_d(&P, (int32_t)(1u + (m[5] >> 6))); ug_a(&P, "+(t>>"); ug_d(&P, (int32_t)SH);
        ug_c(&P, '&'); ug_d(&P, UG_PICK(m[6], M3)); ug_a(&P, "))"); }
    else {
        uint32_t n = mk == 1u ? 4u : 8u;
        ug_notes(m, n, L * 2u, 40u, nt);
        ug_a(&P, "t*\"");
        for (i = 0; i < n; i++) ug_c(&P, (char)CODE[nt[i] > 16u ? 16u : nt[i]]);
        ug_a(&P, "\"[t>>"); ug_d(&P, (int32_t)SH); ug_a(&P, mk == 1u ? "&3]>>4" : "&7]>>4");
    }
    switch (rk) {
    case 1: ug_a(&rhy, "&-t>>"); ug_d(&rhy, (int32_t)S); break;
    case 2: ug_a(&rhy, "*("); ug_d(&rhy, (int32_t)(ug_euclid(3u + (r[1] >> 5), r[2] >> 4) | 1u));   /* (a hit on the first step: sounding at the note) */
        ug_a(&rhy, ">>(t>>"); ug_d(&rhy, (int32_t)(S + 8u));
        ug_a(&rhy, "&15)&1)"); break;
    case 3: ug_a(&rhy, "&t>>"); ug_d(&rhy, (int32_t)S); break;
    case 4: ug_a(&rhy, "&(-t>>"); ug_d(&rhy, (int32_t)S); ug_a(&rhy, "|t>>"); ug_d(&rhy, (int32_t)(S + 3u + (r[2] >> 7))); ug_c(&rhy, ')'); break;
    }
    if (sk) {
        ug_a(&spc, sk == 1u ? "|t>>" : sk == 2u ? "^t>>" : "+(t>>"); ug_d(&spc, (int32_t)SK);
        if (sk == 3u) { ug_a(&spc, "&t>>"); ug_d(&spc, (int32_t)(SK + 3u)); ug_c(&spc, ')'); }
    }
    {
        ug_s_t P2 = {{0}, 0}, none = {{0}, 0};
        const ug_s_t *TR[5][3] = {{&P, &rhy, &spc}, {&P, &rhy, &none}, {&P, &none, &spc}, {&P2, &rhy, &spc}, {&P2, &rhy, &none}};
        uint32_t q;
        ug_a(&P2, "t*"); ug_d(&P2, UG_PICK(m[5], M4));
        for (q = 0; q < 5u; q++) {
            ug_btim(&a, kind, TR[q][0], G, K); ug_wrap(&b, &a, TR[q][1]); ug_wrap(&c, &b, TR[q][2]);
            if (c.n <= 63u) { *out = c; return; }
        }
        P2.n = 0; ug_a(&P2, "t");
        ug_btim(out, kind, &P2, G, K);
    }
}


/* ---------------------------------------------------------------- the judge, the generator (the main loop's) */
/* the CPU a voice of p costs, in hundredths of % of a 360 MHz core at 22.05 kHz (fvm's instructions: ~20 cycles, a
 * division ~70, a music call ~200, plus the voice's ~200; the prototype's model, funclib/lib.mjs) */
static uint32_t ug_cpu(const fvm_prog_t *p)
{
    uint32_t c = 200u, i;
    for (i = 0; i < p->n; i++) {
        uint32_t o = p->ins[i].op;
        c += (o >= FO_DIVU && o <= FO_MODU) || (o >= FO_DIVF && o <= FO_MODF) ? 70u : 20u;
    }
    return c * 22050u / 36000u;
}
enum { UJ_OK, UJ_COMPILE, UJ_CPU, UJ_SILENT, UJ_STUCK, UJ_DC, UJ_HOT };
/* 8 windows x (128 warm + 512) samples (the prototype's: FLOAT a half beat apart at 120 BPM, n 48; BYTE every 2^13 t at
 * C4), what is heard (a 40 Hz high-pass) measured: UJ_OK or why not; *rms its level (Q15) */
static uint32_t ug_run(gq_work_t *w, uint32_t eng, uint32_t *rms)   /* (w's program compiled) */
{
    static const uint32_t J0[8] = {0, 21575, 43151, 64726, 86302, 107877, 129452, 151028};   /* (BYTE: 8192 t at C4) */
    (void)eng;                                          /* (FLOAT USER's measure retired: BYTE's) */
    uint32_t n = 0, W[FVM_BLK], T[FVM_BLK], TS[FVM_BLK], B[FVM_BLK], o[FVM_BLK], seen[8] = {0}, lev = 0, ch = 0, quiet = 0, win, i, j;
    int32_t prev = 1 << 20, lp = 0;
    int32_t sum = 0;
    uint32_t hq = 0;                                    /* (squares of what is heard / 4096: 32 bits) */
    memset(w->st, 0, sizeof w->st);
    n = 0;
    for (win = 0; win < 8u; win++) {
        int32_t j0 = (int32_t)J0[win];
        uint32_t ws = 0;
        for (i = (uint32_t)(j0 < 0 ? 0 : j0); i < (uint32_t)(j0 + 640); i += FVM_BLK) {
            fvm_env_t en = {{T, W, TS, TS, TS, TS, TS, TS, TS, TS, TS, TS, B}, {0}, w->st};   /* (x X O1.. I: TS's) */
            en.u[FU_NOTE] = 60u; en.u[FU_AF] = en.u[FU_BF] = en.u[FU_CF] = en.u[FU_DF] = 32768u;
            en.u[FU_A] = en.u[FU_B] = en.u[FU_C] = en.u[FU_D] = 127u;
            for (j = 0; j < FVM_BLK; j++) {
                uint32_t q = i + j;
                uint32_t t = (uint32_t)((uint64_t)q * 24883u >> 16); T[j] = t; W[j] = (t & 31u) << 11; TS[j] = B[j] = 0;   /* (32 x C4 / 22.05 kHz) */
            }
            fvm_run(&w->pg.p, &en, &w->sc, FVM_BLK, o);
            for (j = 0; j < FVM_BLK; j++) {
                int32_t y = ((int32_t)(o[j] & 255u) - 128) * 256, hy, qy;
                lp += ((y * 256 - lp) >> 4) * 743 >> 12;          /* (40 Hz) */
                if ((int32_t)(i + j) < j0 + 128) continue;
                hy = (y - (lp >> 8)) >> 6; n++; sum += y; hq += (uint32_t)(hy * hy); ws += (uint32_t)(hy * hy);
                qy = (y + 128) >> 8; qy = qy < -128 ? -128 : qy > 127 ? 127 : qy;
                if (!(seen[(qy + 128) >> 5] >> ((qy + 128) & 31) & 1u)) { seen[(qy + 128) >> 5] |= 1u << ((qy + 128) & 31); lev++; }
                ch += qy != prev; prev = qy;
            }
        }
        quiet += ws < 13421u;                           /* (512 x (.01 x 32768)^2 / 4096) */
        lp = 0;
    }
    if (!n) return UJ_SILENT;
    *rms = hq / n;                                      /* (Q30 / 4096) */
    {
        static const uint32_t TH[2] = {2621u, 236u};    /* ((.1 | .03) x 32768)^2 / 4096 */
        int32_t mean = sum / (int32_t)n;
        if (*rms < TH[eng] || quiet >= 7u) return UJ_SILENT;
        if (lev < 8u || ch < 64u) return UJ_STUCK;
        if ((mean < 0 ? -mean : mean) > (eng ? 14746 : 20316)) return UJ_DC;   /* (.45 | .62) */
    }
    return UJ_OK;
}
static uint32_t ug_judge(gq_work_t *w, const char *src, uint32_t eng, uint32_t cap, uint32_t *rms)
{
    uint32_t n = 0;
    fvm_err_t e;
    while (src[n]) n++;
    if (fvm_compile(&w->cc, FVM_FULL(&w->pg), src, n, &e) || w->pg.p.nstate > 2u) return UJ_COMPILE;   /* (eng_lofi.c LOFI_NSTATE) */
    if (ug_cpu(&w->pg.p) > cap) return UJ_CPU;
    return ug_run(w, eng, rms);
}
/* the text of a USER part (64 bytes); 1 = a judged one, 0 = none passed (b: the last tried) */
static uint32_t ug_text(gq_work_t *w, char *b, uint32_t eng, const ug_kn_t *kn, uint32_t techo)
{
    uint32_t k, cap = (eng ? 600u : 400u) * (techo == 1u ? 50u : techo == 2u ? 150u : 100u) / 100u, rms = 0;
    ug_gen_t G;
    ug_s_t t;
    for (k = 0; k < 12u; k++) {
        int32_t gain;
        ug_mix(&G, eng, kn, k, 0);
        for (gain = 0; gain < 3; gain++) {
            uint32_t j;
            ug_byte(&t, &G);
            memcpy(b, t.b, t.n + 1u > 64u ? 64u : t.n + 1u); b[63] = 0;
            j = ug_judge(w, b, eng, cap, &rms);
            if (j == UJ_OK) {
                if (eng && !gain && rms < 5898u) {   /* (quiet, under .15: its level raised if it stays clean) */
                    char c[64];
                    int32_t up;
                    for (up = -1; up >= -2; up--) {
                        uint32_t r2 = 0;
                        memcpy(c, t.b, t.n + 1u > 64u ? 64u : t.n + 1u); c[63] = 0;
                        if (ug_judge(w, c, eng, cap, &r2) != UJ_OK) break;
                        memcpy(b, c, 64);
                        if (r2 >= 5898u) break;
                    }
                }
                return 1;
            }
            if (j != UJ_HOT || !eng) break;
        }
    }
    return 0;
}
/* (v1.1b12) the old generator's place (the editor's web_fvm_invent, a part with no knobs of its own): seed alone, BYTE */
static uint32_t fvm_invent(gq_work_t *w, char *b, uint32_t seed, uint32_t c)
{
    ug_kn_t kn = {seed, seed, -1, -1, 0, 0, 0, 0, {0, 0, 0, 0}};
    (void)c;
    if (!ug_text(w, b, 0, &kn, 0)) { b[0] = 't'; b[1] = 0; }
    return 0;
}
static int fvm_moved_ok(gq_work_t *w)                  /* (fvm_move's: its compiled text judged) */
{
    uint32_t rms = 0;
    return ug_run(w, w->pg.p.ty == FT_FIX, &rms) == UJ_OK;
}
#endif
