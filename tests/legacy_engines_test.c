/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Juan Ignacio Antonucci (Juan Jiant) */
/* (v1.4.4 cleanup) The retired engines' numbers still load as they did in v1.4.3 (1d3e2704), after their leftovers
 * (eng_fm6.c, fm4_convert.c, the projects' FM6 patches and FUNC's KEYS BLEND MOTION RATE, the 4-letter tags of the
 * engines gone) were removed. For every engine number 0..19 (the stores name engines by index, append-only):
 *   PROJECT     a project (today's FUNC format) whose part 1 names it, with EDIT values of its own: the part as the
 *               restore leaves it (eng_req, engine, preset, its parameters), and the stored track as proj_import reads it
 *   USER        a user preset of it, loaded (up_load)
 *   ENGINE      the engine asked for (ui.c set_engine_of: the editor's SET G_ENGSEL, GEN's picks, the dice)
 *   PROGRAM     MIDI PROGRAM CHANGE 0 .. the list's end (and past it): the part's engine and preset each
 *   FIXTURE     a project v1.4.3 wrote (legacy_engines_fixtures.h, made with its own proj_pack): six parts of retired
 *               numbers (DIGITAL FM6 ANIMAL FORM DRUM-F, a MATH WAVE FUNC), part 1 with an FM6 patch (the format's flag
 *               1 and its 128 bytes), FUNC's 'F' 'P' 'F' 'M' 'F' 'X' blocks: the six parts and the globals as restored
 * Each case's values hashed (FNV-1a) against v1.4.3's, recorded in legacy_engines_fixtures.h (LEGACY_PRINT=1 prints
 * them; run against 1d3e2704 to record them again). */
#define UI_TEST_NO_MAIN 1
#include "ui_test.c"
#include "legacy_engines_fixtures.h"
#define LEG_NENG 21u                                     /* (MUTANT) the engines v1.4.3 had: 21 is new (MUTANT), not a legacy one */

static int bad;
static uint32_t lh;
static void lmix(uint32_t v) { lh = (lh ^ v) * 16777619u; }
static void lmix_trk(const track_t *t)
{
    uint32_t i;
    lmix(t->eng_req); lmix(t->engine); lmix(t->preset);
    for (i = 0; i < P_COUNT; i++) lmix((uint32_t)(uint16_t)t->p[i]);
}
static project_t lq, lq2;
static project_store_t lst;

static uint32_t case_project(uint32_t e, int func)
{
    uint32_t i;
    ui_power_on();
    project_capture(&lq);
    lq.t[0].engine = (uint8_t)e;
    lq.t[0].preset = 2;
    for (i = 0; i < 8u; i++) lq.t[0].p[P_E0 + i] = (int16_t)((i * 13u + e * 7u) % 100u);
    if (func) lq.t[0].p[P_E1] = 8;                      /* (eng_lofi.c RW_FUNC: a MATH WAVE FUNC) */
    lq.t[0].p[P_LEVEL] = 77;
    lh = 2166136261u;
    if (!proj_pack(&lst, &lq) || !proj_import(&lq2, &lst, sizeof lst)) return 1;
    lmix(lq2.t[0].engine); lmix(lq2.t[0].preset);
    for (i = 0; i < P_COUNT; i++) lmix((uint32_t)(uint16_t)lq2.t[0].p[i]);
    if (project_restore_runtime(&lq2)) return 2;
    lmix_trk(&trk[0]);
    return lh;
}
static uint32_t case_user(uint32_t e)
{
    up_rec_t *r;
    ui_power_on();
    song.sel = 0;
    lh = 2166136261u;
    { int rc = up_store(0, "OLD"); if (rc != 0 && rc != 3) return 1; }   /* (0: stored; 3: in RAM alone) */
    r = up_rec(0);
    r->engine = (uint8_t)e;
    if (up_load(0)) return 2;
    lmix_trk(TSEL);
    return lh;
}
static uint32_t case_engine(uint32_t e)
{
    ui_power_on();
    song.sel = 0;
    lh = 2166136261u;
    set_engine_of(TSEL, e);
    lmix_trk(TSEL);
    return lh;
}
static uint32_t case_program(void)
{
    uint32_t n;
    ui_power_on();
    lh = 2166136261u;
    for (n = 0; n < 128u; n++) {
        midi_pc_req[0] = (uint8_t)(n + 1u);
        midi_pc_poll();
        lmix(trk[0].eng_req); lmix(trk[0].preset);
    }
    return lh;
}
static uint32_t case_fixture(void)
{
    uint32_t k;
    ui_power_on();
    lh = 2166136261u;
    if (!proj_import(&lq2, LEG_FUNC_FIXTURE, sizeof LEG_FUNC_FIXTURE)) return 1;
    for (k = 0; k < NTRK; k++) lmix(lq2.t[k].engine);
    if (project_restore_runtime(&lq2)) return 2;
    for (k = 0; k < NTRK; k++) lmix_trk(&trk[k]);
    for (k = 0; k < G_COUNT; k++) lmix((uint32_t)(uint16_t)song.g[k]);
    return lh;
}

int main(void)
{
    static uint32_t got[LEG_NCASES];
    uint32_t e, n = 0, i, prn = getenv("LEGACY_PRINT") != 0;
    static const char *const KIND[] = {"PROJECT", "USER", "ENGINE"};
    for (e = 0; e < LEG_NENG; e++) {
        got[n++] = case_project(e, 0);
        got[n++] = case_user(e);
        got[n++] = case_engine(e);
    }
    got[n++] = case_project(ENGI_LOFI, 1);              /* a MATH WAVE FUNC part (ALIEN since v1.4a1) */
    got[n++] = case_program();
    got[n++] = case_fixture();
    if (n != LEG_NCASES) { printf("legacy: %u cases, the record %u\n", (unsigned)n, (unsigned)LEG_NCASES); return 1; }
    if (prn) {
        printf("static const uint32_t LEG_GOLD[LEG_NCASES] = {");
        for (i = 0; i < n; i++) printf("%s0x%08Xu,", i % 6u ? " " : "\n    ", (unsigned)got[i]);
        printf("\n};\n");
        return 0;
    }
    for (i = 0; i < n; i++) {
        int ok = got[i] == LEG_GOLD[i];
        if (i < 3u * LEG_NENG) {
            if (!ok) printf("legacy: engine %2u %-8s as v1.4.3 FAIL\n", (unsigned)(i / 3u), KIND[i % 3u]);
        } else {
            static const char *const LAST[] = {"a MATH WAVE FUNC part (ALIEN)", "PROGRAM CHANGE 0..127",
                                               "v1.4.3's project of retired numbers, an FM6 patch, FUNC's blocks"};
            printf("legacy: %-72s %s\n", LAST[i - 3u * LEG_NENG], ok ? "ok" : "FAIL");
        }
        bad += !ok;
    }
    printf("legacy: engines 0..%u as a project, a user preset and an engine change: as v1.4.3 %s\n",
           (unsigned)(LEG_NENG - 1u), bad ? "FAIL" : "ok");
    printf("legacy retired engines: %s\n", bad ? "FAILED" : "all ok");
    return bad != 0;
}
