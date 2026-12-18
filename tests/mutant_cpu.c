/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Juan Ignacio Antonucci (Juan Jiant) */
/* (MUTANT) the audio path's cost with MUTANT playing, under valgrind, as tests/cpu_vg.c measures it (the whole
 * mix_block: sequencer, parts, buses, master), beside WAVE's and an idle block:
 *   mt/idle         nothing sounding
 *   mt/WAVE.8       WAVE SAW PAD, eight notes held (cpu_vg.c's eng/WAVE)
 *   mt/MUTANT.8     MUTANT TEAROUT, eight notes held (48 .. 72: its oscillator an octave under)
 *   mt/MUTANT.1     MUTANT GROWL, one note (C2), the bass as played
 *   mt/MUTANT.1hi   MUTANT GROWL, one note at C6 (its table's points reached fastest)
 *   mt/MUTANT.OG1   MUTANT OG SCRAP (BANK OG, the part's OTT on), one note; .OG8 eight
 *   valgrind --tool=callgrind --instr-atstart=no build/mutant_cpu ; tests/mutant_cpu.py prints instructions / sample */
#define UI_TEST_NO_MAIN
#define HOST_LIFE 0
#include "ui_test.c"
#include <valgrind/callgrind.h>
#define NB 256u
static int32_t vo[2 * CTL];
static uint32_t pre_of(uint32_t e, const char *n)
{
    uint32_t k;
    for (k = 0; k < ENGINES[e]->npresets; k++)
        if (str_eq(ENGINES[e]->presets[k].name, n)) return k;
    return 0;
}
static void section(const char *name)
{
    uint32_t b;
    for (b = 0; b < 64u; b++) mix_block(vo, CTL);
    CALLGRIND_ZERO_STATS;
    CALLGRIND_START_INSTRUMENTATION;
    for (b = 0; b < NB; b++) mix_block(vo, CTL);
    CALLGRIND_DUMP_STATS_AT(name);
    CALLGRIND_STOP_INSTRUMENTATION;
}
static void part(uint32_t e, const char *pr, const uint8_t *notes, uint32_t nn)
{
    track_t *t = &trk[0];
    uint32_t i;
    ui_power_on();
    for (i = 0; i < NTRK; i++) trk[i].p[P_MUTE] = 1;
    if (!nn) return;
    set_engine_of(t, e);
    t->engine = t->eng_req;
    apply_preset_to(t, pre_of(e, pr));
    t->p[P_MUTE] = 0; t->p[P_VOICE] = V_POLY; t->p[P_SUS] = 127;
    for (i = 0; i < 512u && (i < 64u || t->xf_on || t->eng_req != t->engine); i++) mix_block(vo, CTL);
    for (i = 0; i < nn; i++) trk_note_on(t, notes[i], 100);
}
int main(void)
{
    static const uint8_t N8[8] = {48, 52, 55, 59, 62, 65, 69, 72}, C2[1] = {36}, C6[1] = {84};
    uint32_t k, n;
    vpol_on = 0;
    part(0, "", 0, 0); section("mt/idle");
    part(ENGI_WAVE, "SAW PAD", N8, 8); section("mt/WAVE.8");
    part(ENGI_MUTANT, "TEAROUT", N8, 8);
    for (k = n = 0; k < NVOICE; k++) n += trk[0].v[k].active;
    if (n < 8u) { printf("mutant_cpu: %u voices sounding, not 8\n", n); return 1; }
    section("mt/MUTANT.8");
    part(ENGI_MUTANT, "GROWL", C2, 1); section("mt/MUTANT.1");
    part(ENGI_MUTANT, "GROWL", C6, 1); section("mt/MUTANT.1hi");
    part(ENGI_MUTANT, "OG SCRAP", C2, 1); section("mt/MUTANT.OG1");   /* (V5) BANK OG: two formulas a sample, OTT on */
    part(ENGI_MUTANT, "OG SCRAP", N8, 8); section("mt/MUTANT.OG8");
    return 0;
}
