/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Juan Ignacio Antonucci (Juan Jiant) */
/* (v1.1b12) USER, the mixed seeds' generator (firmware/src/usergen.c, usergen_func.c):
 *   prototype   the texts of 300 knob settings (usergen_vec.h, from usergen/gen.mjs) bit for bit, BYTE and FLOAT
 *   determinism the same knobs the same text, twice and after other parts were made
 *   mixing      MEZCLA 0 seed A's genome alone, 127 seed B's; a role's owner (ROLES) that seed's role; MEZCLA steps
 *               handing the roles over one at a time (each role A's, between, or B's)
 *   judge       a silent formula refused, a sawtooth passed, a broken one refused (compile), the CPU cap (TECHO ECO
 *               refuses what NORM passes)
 *   RAREZA      each role's from its owner (A's, B's, between); its forms (y ca lz lg tw fb) not in the FVM yet: off
 *   FUNC        the definitiva anchor: SEED A 0 gives the six parts of the approved port, text for text; another
 *               seed changes them, deterministically
 *   project     the knobs (packed in two of the part's parameters) stored and loaded back
 *   the part    a MATH part on WAVE USER sounds; SEED B, MEZCLA and MUTA move its formula; FIJAR's text kept */
#include <stdarg.h>
#define UG_FUNC 1                                       /* (the host build: every knob, SEED C D, the roles; v1.4a1: FUNC USER's piece retired with FUNC) */
#define UI_TEST_NO_MAIN
#include "ui_test.c"
#include "usergen_vec.h"

static int fails;
static void ok(int c, const char *fmt, ...)
{
    va_list ap;
    char b[300];
    va_start(ap, fmt);
    vsnprintf(b, sizeof b, fmt, ap);
    va_end(ap);
    printf("usergen: %-100s %s\n", b, c ? "ok" : "FAIL");
    if (!c) fails++;
}
static gq_work_t ugw;
static void kn_of(ug_kn_t *kn, const int16_t *v)
{
    uint32_t k;
    kn->a = (uint32_t)v[1]; kn->b = (uint32_t)v[2]; kn->c = v[3]; kn->d = v[4]; kn->mez = (uint32_t)v[5]; kn->muta = (uint32_t)v[6];
    for (k = 0; k < 4u; k++) kn->own[k] = (uint8_t)v[7 + k];
    kn->rza = (uint32_t)v[11]; kn->rzb = (uint32_t)v[12];
}
static int has_rare(const char *s) { return strstr(s, "y*") || strstr(s, "+y") || strstr(s, "ca(") || strstr(s, "lz(") || strstr(s, "lg(") || strstr(s, "tw(") || strstr(s, "fb("); }

int main(void)
{
    uint32_t i, n, bad = 0;
    ug_gen_t G;
    ug_s_t t;
    ug_kn_t kn;
    char a[64], b[64];
    /* ---- the prototype's texts */
    for (i = 0, n = sizeof UGV / sizeof UGV[0]; i < n; i++) {
        kn_of(&kn, UGV[i].v);
        ug_mix(&G, (uint32_t)UGV[i].v[0], &kn, (uint32_t)UGV[i].v[13], 0);
        ug_byte(&t, &G);
        if (strcmp(t.b, UGV[i].t)) { if (bad < 3) printf("  %u: %s / %s\n", i, t.b, UGV[i].t); bad++; }
    }
    ok(!bad, "prototype: %u knob settings (BYTE), the same texts as usergen/gen.mjs (%u differ)", n, bad);
    /* ---- determinism */
    memset(&kn, 0, sizeof kn); kn.a = 17; kn.b = 101; kn.c = kn.d = -1; kn.mez = 64; kn.muta = 12;
    ug_text(&ugw, a, 0, &kn, 0);
    kn.a = 3; ug_text(&ugw, b, 0, &kn, 0); kn.a = 17;
    ug_text(&ugw, b, 0, &kn, 0);
    ok(!strcmp(a, b), "determinism: the same knobs the same text (%s)", a);
    /* ---- mixing */
    {
        uint8_t A[4][UG_NS], B[4][UG_NS];
        uint32_t r, m, eqa = 1, eqb = 1, steps = 1;
        memset(&kn, 0, sizeof kn); kn.a = 40; kn.b = 150; kn.c = kn.d = -1;
        ug_genome(A, 40, 0, 0); ug_genome(B, 150, 0, 0);
        kn.mez = 0; ug_mix(&G, 0, &kn, 0, 0); eqa = !memcmp(G.g, A, sizeof A);
        kn.mez = 127; ug_mix(&G, 0, &kn, 0, 0); eqb = !memcmp(G.g, B, sizeof B);
        ok(eqa && eqb, "mixing: MEZCLA 0 seed A's genome alone, 127 seed B's");
        for (m = 0; m <= 127u; m++) {                   /* (the roles' owners: B's from one more each 32 or so) */
            uint32_t nb = 0;
            char who[4];
            kn.mez = m; ug_mix(&G, 0, &kn, 0, who);
            for (r = 0; r < 4u; r++) nb += who[r] == 'B';
            if (nb != m * 4u / 127u) steps = 0;
        }
        ok(steps, "mixing: MEZCLA hands the four roles over one at a time (0 1 2 3 4 of them B's)");
        kn.mez = 0; kn.c = 77; kn.own[2] = 3;
        ug_genome(A, 77, 0, 0); ug_mix(&G, 0, &kn, 0, 0);
        ok(!memcmp(G.g[2], A[2], UG_NS), "mixing: ROLES NOTAS = C: seed C's notes, the rest A's");
    }
    /* ---- the judge */
    {
        uint32_t rms = 0, c1, c2, c3, found = 0;
        c1 = ug_judge(&ugw, "0", 0, 400, &rms);
        c2 = ug_judge(&ugw, "t*3", 0, 400, &rms);
        c3 = ug_judge(&ugw, "t*(3", 0, 400, &rms);
        ok(c1 == UJ_SILENT && c2 == UJ_OK && c3 == UJ_COMPILE, "judge: silence refused, a sawtooth passed, a broken text refused");
        for (i = 0; i < 400u && !found; i++) {          /* (a formula NORM passes and ECO's half cap refuses) */
            memset(&kn, 0, sizeof kn); kn.a = i % 192u; kn.b = (i * 37u) % 192u; kn.c = kn.d = -1; kn.mez = i % 128u;
            ug_mix(&G, 0, &kn, 0, 0); ug_byte(&t, &G);
            if (ug_judge(&ugw, t.b, 0, 400, &rms) == UJ_OK && ug_judge(&ugw, t.b, 0, 200, &rms) == UJ_CPU) found = 1;
        }
        ok(found, "judge: the CPU cap: TECHO ECO refuses a formula NORM passes (%s)", t.b);
    }
    /* ---- RAREZA: the knobs mixed and stored; its forms retired with FUNC's library (v1.4.8): none in 400 texts */
    {
        uint32_t r1 = 0, rzm = 1;
        char who[4];
        for (i = 0; i < 400u; i++) {
            memset(&kn, 0, sizeof kn); kn.a = i % 192u; kn.b = (i * 53u) % 192u; kn.c = kn.d = -1; kn.mez = (i * 7u) % 128u; kn.rza = 0; kn.rzb = 127;
            ug_mix(&G, 0, &kn, 0, who); ug_byte(&t, &G);
            r1 += has_rare(t.b) != 0;
            for (n = 0; n < 4u; n++) if ((who[n] == 'A' && G.rz[n]) || (who[n] == 'B' && G.rz[n] != 127u)) rzm = 0;
        }
        ok(!r1 && rzm, "RAREZA: each role its owner's (A 0, B 127, between while handing over); no rare form in 400 texts here");
    }
    /* (v1.4a1) FUNC USER (usergen_func.c) retired with FUNC */
    /* ---- the part: a MATH part on WAVE USER */
    {
        track_t *tr0 = &trk[0];
        char t1[64], t2[64], t3[64];
        ui_power_on();
        set_engine_of(tr0, ENGI_LOFI);
        tr0->engine = tr0->eng_req;
        tr0->p[P_E1] = RW_USER; tr0->p[P_E2] = 17; tr0->p[P_E3] = 0;
        lyr_set(0, "");
        tr0->p[P_UGB] = tr0->p[P_UGM] = 0;
        math_poll(); memcpy(t1, math_txt[0], 64);
        tr0->p[P_UGB] = 101; tr0->p[P_E3] = 127;
        math_poll(); memcpy(t2, math_txt[0], 64);
        tr0->p[P_UGM] = 20;
        math_poll(); memcpy(t3, math_txt[0], 64);
        ok(t1[0] && strcmp(t1, t2) && strcmp(t2, t3), "the part: USER's text (%s), MEZCLA 127 to SEED B (%s), MUTA 20 (%s)", t1, t2, t3);
        ok(track_desc(tr0, P_UGB)->max == 191 && track_desc(tr0, P_UGM)->max == 127 && !strcmp(track_desc(tr0, P_UGM)->label, "MUTA"),
           "the USER page: SEED B 0 .. 191, MUTA 0 .. 127 on a MATH part");
        {
            int sv = project_save(0);
            tr0->p[P_UGB] = tr0->p[P_UGM] = 0;
            project_load(0);
            ok(trk[0].p[P_UGB] == 101 && trk[0].p[P_UGM] == 20 && trk[0].p[P_E3] == 127,
               "project: USER's knobs stored and loaded back (save %d: B %d MUTA %d)", sv, trk[0].p[P_UGB], trk[0].p[P_UGM]);
            math_poll();
            ok(!strcmp(math_txt[0], t3), "project: the same text after the load");
        }
        lyr_set(0, math_txt[0]);
        ok(!strcmp(lyr_txt[0], math_txt[0]), "FIJAR: the formula heard the part's own text");
        lyr_set(0, "");
    }
    printf("usergen: %s\n", fails ? "FAIL" : "all ok");
    return fails != 0;
}
