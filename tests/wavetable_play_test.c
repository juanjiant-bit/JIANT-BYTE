/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Juan Ignacio Antonucci (Juan Jiant) */
/* (v1.3b5) The user wavetables played (wt_play.c), as the device does (mix_block: WAVE's frames a step a block):
 *   frames       WAVE A = U1: the part's eight RAM frames are the stored table's, decoded (LUT, gain) and joined at the
 *                grid's positions (wt_uframe), at rest one frame, POS on an LFO eight across its span; MULAW and gains too
 *   reader       where WAVE has no frames (CAOS): the table read straight from the flash, sounding, its own sound
 *   missing      a slot empty, damaged or not the music's: "U3 ?", and the part plays its formula (U1 SINE, U3 FMR) bit
 *                for bit as A = that formula
 *   names        the value shows the table's name (6 characters), "U3 ?" missing; the editor's DESC U1 .. U6 (v1.4b3;
 *                a project's U7 / U8 of before: "U7 ?", its formula)
 *   dice         SOUND DICE never picks a user table (desc_rmax)
 *   DRUM-W, wt() the tables' DRUM-W rows taken into rows 16 .. 23 (dw_poll), played; one missing: its formula's row
 *   dump         wavetable_play_test dump FILE.jwt POS LFO: the part's frames as JSON, for web/wavetables/test_wt.mjs
 *                (the converter's JS preview against the firmware, bit for bit)
 *   cc -O2 -Ibuild/gen -Ifirmware/src -Itests -o build/wavetable_play tests/wavetable_play_test.c -lm */
#include <stdarg.h>
#include <stdint.h>
static uint8_t wt_tnor[0x100000];                    /* the flash the tables are read from (the FM-1's XIP window) */
#define WT_XIP(off) (wt_tnor + (off))
#define UI_TEST_NO_MAIN
#include "ui_test.c"
#include "wt_jwt.h"
#include <sys/mman.h>
#include <sys/wait.h>
#include <unistd.h>

static int nfail;
static void okw(int c, const char *fmt, ...)
{
    va_list ap;
    char b[300];
    va_start(ap, fmt);
    vsnprintf(b, sizeof b, fmt, ap);
    va_end(ap);
    printf("wavetable_play: %-92s %s\n", b, c ? "ok" : "FAIL");
    nfail += !c;
}

#define DIR (0xDA000u + 256u)
static uint8_t rec[8][256 + 4096];
/* record r into slot k (its sector s) as wt_store.c would leave it, the mirror set */
static void put(uint32_t k, const uint8_t *r, uint32_t s, uint32_t gen)
{
    memcpy(wt_tnor + DIR + k * 256u, r, 256);
    memcpy(wt_tnor + 0xD0000u + s * 4096u, r + 256, r[5] * 128u);
    wt_mirror_slot(&wt_m, DIR, k, s, gen, 1);
    wt_recalc();
}
static void gone(uint32_t k) { wt_m.has = (uint8_t)(wt_m.has & ~(1u << k)); wt_recalc(); }

#define NB 256u
static int32_t L[NB * CTL], *A0, *B0;
static int32_t vo[2 * CTL];
static void part(uint32_t pr)
{
    track_t *t = &trk[0];
    uint32_t k;
    ui_power_on();
    for (k = 0; k < NTRK; k++) trk[k].p[P_MUTE] = 1;
    rng_state = 0x1234567u; clay_rng = 1u; dx_mot_rng = 0x9E3779B9u; mod_seed = 0x2545F491u;
    set_engine_of(t, ENGI_WAVE);
    t->engine = t->eng_req;
    apply_preset_to(t, pr);
    t->p[P_MUTE] = 0;
    t->p[P_DIST] = t->p[P_CHOR] = t->p[P_DLY] = t->p[P_REV] = 0;
    t->p[P_VOICE] = V_POLY; t->p[P_SUS] = 127;
    song.master_q12 = 4096;
    for (k = 0; k < 64u || t->xf_on || t->eng_req != t->engine; k++) mix_block(vo, CTL);
}
static void run(uint32_t note, uint32_t nb)
{
    uint32_t b, i;
    for (b = 0; b < 80u; b++) mix_block(vo, CTL);    /* (the frames drawn: a step a block) */
    if (note) trk_note_on(&trk[0], note, 100);
    for (b = 0; b < nb; b++) {
        mix_block(vo, CTL);
        for (i = 0; i < CTL; i++) L[b * CTL + i] = vo[2 * i];
    }
}
typedef void (*setup_f)(uint32_t k);
static void fresh(setup_f f, uint32_t k, uint32_t note, uint32_t nb, int32_t *dl)
{
    pid_t pid = fork();
    if (!pid) {
        f(k);
        run(note, nb);
        memcpy(dl, L, nb * CTL * 4u);
        _exit(0);
    }
    waitpid(pid, 0, 0);
}
static double rms(const int32_t *x, uint32_t n)
{
    double s = 0;
    for (uint32_t i = 0; i < n; i++) s += (double)x[i] * x[i];
    return sqrt(s / n);
}
/* the part's frames as wt_uframe makes them at its grid: 0 when they are (the frames' own check) */
static uint32_t frames_off(uint32_t k)
{
    const wf_t *f = &wf[0];
    int16_t ref[128];
    uint32_t j, i, bad = 0;
    for (j = 0; j < f->na; j++) {
        wt_uframe(k, f->g0 + (int32_t)j * f->gs, ref);
        for (i = 0; i < 128u; i++) bad += comb_buf[0][j * 128u + i] != ref[i];
    }
    return bad;
}
/* setups: k bit 0..3 A's value - 16 (8: a formula k >> 4), the rest below */
static uint32_t S_A;
static void s_a(uint32_t k) { part(0); trk[0].p[P_E0] = (int16_t)k; trk[0].p[P_E1] = 70; (void)S_A; }
static void s_lfo(uint32_t k) { s_a(k); trk[0].p[P_LWAVE] = 0; trk[0].p[P_LRATE] = 110; trk[0].p[P_LD_SHP] = 50; }
static void s_caos(uint32_t k) { s_a(k); trk[0].p[P_CAOS] = 90; }

static int dump(const char *path, int pos, int lfo)
{
    static uint8_t r[256 + 4096];
    FILE *fp = fopen(path, "rb");
    size_t n = fp ? fread(r, 1, sizeof r, fp) : 0;
    int32_t lo, hi;
    uint32_t i;
    if (fp) fclose(fp);
    if (n < 256u + 128u) { fprintf(stderr, "dump: %s: not a table\n", path); return 1; }
    put(0, r, 3, 1);
    part(0);
    trk[0].p[P_E0] = 16; trk[0].p[P_E1] = (int16_t)pos;
    if (lfo) { trk[0].p[P_LWAVE] = 0; trk[0].p[P_LRATE] = 110; trk[0].p[P_LD_SHP] = (int16_t)lfo; }
    run(0, 4);
    (void)wf_span(&trk[0], clamp(trk[0].p[P_E1], 0, 127) << 8, 0u, &lo, &hi);
    printf("{\"use\":%d,\"base\":%d,\"lo\":%d,\"hi\":%d,\"na\":%u,\"g0\":%d,\"gs\":%d,\"frames\":[", wf[0].use,
           clamp(trk[0].p[P_E1], 0, 127) << 8, lo, hi, wf[0].na, wf[0].g0, wf[0].gs);
    for (i = 0; i < wf[0].na * 128u; i++) printf("%s%d", i ? "," : "", comb_buf[0][i]);
    printf("]}\n");
    return 0;
}

int main(int argc, char **argv)
{
    uint32_t i, k;
    if (argc == 5 && !strcmp(argv[1], "dump"))
        return dump(argv[2], atoi(argv[3]), atoi(argv[4]));
    A0 = mmap(0, 2u * NB * CTL * 4u, PROT_READ | PROT_WRITE, MAP_SHARED | MAP_ANONYMOUS, -1, 0);
    B0 = A0 + NB * CTL;
    vpol_on = 0;
    tj_make(rec[0], "VOWEL AH-OH", 32, 1, 1, 0);
    tj_make(rec[1], "PLUCK MU", 32, 2, 1, 1);
    tj_make(rec[2], "SHORT", 5, 3, 0, 0);
    tj_make(rec[3], "MU NOGAIN", 17, 4, 0, 1);
    put(0, rec[0], 5, 1);
    put(1, rec[1], 2, 7);
    put(2, rec[2], 4, 3);
    put(3, rec[3], 7, 1);
    {   /* the decoder: LINEAR code x 256, MULAW's curve, the gain a multiply */
        int ok = wt_dec(127, 0, 256) == 32512 && wt_dec(-128, 0, 256) == -32768 && wt_dec(127, 1, 256) == 32512 &&
                 wt_dec(-128, 1, 256) == -32768 && wt_dec(-127, 1, 256) == -32512 && wt_dec(1, 1, 256) == 77 &&
                 wt_dec(64, 0, 128) == 64 * 256 * 128 / 256 && wt_dec(-3, 0, 3) == (-768 * 3) >> 8;
        okw(ok, "the decoder: LINEAR x 256, MULAW 127 -> 32512, -128 -> -32768, a gain's multiply");
    }
    for (k = 0; k < 4u; k++) {   /* at rest: one frame, the stored table at POS */
        static const char *const what[4] = {"LINEAR + gains", "MULAW + gains", "5 frames, no gains", "MULAW, 17 frames"};
        s_a(16u + k);
        run(60, 8);
        okw(wf[0].use && wf[0].na == 1u && !frames_off(k) && wf[0].g0 == 70 << 8,
            "U%u at rest (%s): one frame, the table at POS 70 (%u points off)", k + 1u, what[k], frames_off(k));
        s_lfo(16u + k);
        run(60, 8);
        okw(wf[0].use && wf[0].na == 8u && wf[0].gs > 0 && !frames_off(k),
            "U%u, POS on the LFO: eight frames across the span, each the table's (%u off)", k + 1u, frames_off(k));
    }
    {   /* sounding, its own sound; missing: its formula's, bit for bit */
        double a, b;
        fresh(s_a, 16, 60, NB, A0);
        fresh(s_a, 0, 60, NB, B0);
        a = rms(A0, NB * CTL), b = rms(B0, NB * CTL);
        okw(a > 200 && memcmp(A0, B0, NB * CTL * 4u), "U1 plays (rms %.0f), not the SINE (rms %.0f)", a, b);
        gone(0);
        fresh(s_a, 16, 60, NB, A0);
        okw(!memcmp(A0, B0, NB * CTL * 4u), "U1 missing: the SINE, bit for bit (A = 0)");
        gone(2);
        fresh(s_a, 18, 60, NB, A0);
        fresh(s_a, 2, 60, NB, B0);
        okw(!memcmp(A0, B0, NB * CTL * 4u), "U3 missing: the third formula (FMR), bit for bit");
        put(0, rec[0], 5, 2);
        put(2, rec[2], 4, 4);
        wt_m.want[0] = wt_m.crc[0] ^ 1u;                 /* (the music saved with another table there) */
        wt_recalc();
        fresh(s_a, 16, 60, NB, A0);
        fresh(s_a, 0, 60, NB, B0);
        okw(!(wt_m.ok & 1u) && !memcmp(A0, B0, NB * CTL * 4u), "U1 not the music's table (its id): as missing, the SINE");
        wt_m.want[0] = wt_m.crc[0];
        wt_recalc();
        okw(wt_m.ok & 1u, "U1 the music's table again: it plays");
    }
    {   /* no frames: CAOS moves POS a sample; the table read from the flash */
        fresh(s_caos, 16, 60, NB, A0);
        fresh(s_caos, 0, 60, NB, B0);
        double a = rms(A0, NB * CTL);
        int bounded = 1;
        for (i = 0; i < NB * CTL; i++) bounded &= A0[i] > -(1 << 24) && A0[i] < (1 << 24);
        okw(a > 200 && bounded && memcmp(A0, B0, NB * CTL * 4u), "CAOS (no frames): U1 read straight from the flash, sounding (rms %.0f)", a);
        int16_t f0[128];
        uint32_t W[128], P[128], y[128], bad = 0;
        wt_uframe(1, 40 << 8, f0);
        for (i = 0; i < 128u; i++) W[i] = i << 9, P[i] = 40u * 516u;
        wt_uread(1, W, P, 128, y);
        for (i = 0; i < 128u; i++) bad += (int32_t)y[i] != f0[i] * 2;
        okw(!bad, "the direct reader on a point: the frame wt_uframe makes there (%u off)", bad);
    }
    {   /* names */
        const param_desc_t *d = &ENG_WAVE.edit[0];
        char v[16];
        const char *u;
        param_format(d, 16, v, &u);
        int a = !strcmp(v, "VOWEL ");
        param_format(d, 17, v, &u);
        a &= !strcmp(v, "PLUCK ");
        gone(5);
        param_format(d, 21, v, &u);
        a &= !strcmp(v, "U6 ?");
        param_format(d, 3, v, &u);
        a &= !strcmp(v, "TRISY");
        param_format(d, 22, v, &u);                      /* (v1.4b3) a project of v1.3's U7: kept, said missing */
        a &= !strcmp(v, "U7 ?");
        param_format(d, 23, v, &u);
        a &= !strcmp(v, "U8 ?");
        {
            int16_t pp[P_COUNT] = {0};
            pp[P_E0] = 22;
            a &= wt_ua(pp) == 0u;                        /* (.. its formula, 22 % 16, plays) */
        }
        okw(a && d->max == 21 && !strcmp(desc_nm(d, 18), "U3") && !strcmp(desc_nm(d, 21), "U6") && !strcmp(desc_nm(d, 15), "SATUR"),
            "A: 0 .. 21 (v1.4b3: U1 .. U6), a user table its name (6 characters), \"U6 ?\" missing, a project's U7 / U8 \"U7 ?\" (its formula)");
    }
    {   /* SOUND DICE never picks a user table */
        uint32_t hi = 0, seen = 0;
        s_a(0);
        for (i = 0; i < 2000u; i++) {
            sound_dice_of(&trk[0], 1);
            if (trk_eng(&trk[0]) == ENGI_WAVE) { seen++; if ((uint32_t)trk[0].p[P_E0] > hi) hi = (uint32_t)trk[0].p[P_E0]; }
        }
        okw(seen && hi <= 15u && hi >= 10u, "SOUND DICE: A 0 .. %u over %u dice, never a user table", hi, seen);
    }
    {   /* DRUM-W's rows and wt(): rows 16 .. 23 the tables', one missing its formula's */
        int16_t m[33], n[33];
        uint32_t c;
        for (c = 0; c < 40u; c++) dw_poll();
        okw((dw_have >> 16 & 15u) == 15u && !memcmp(dw_tab[16], rec[0] + 32, 132) && !memcmp(dw_tab[19], rec[3] + 32, 132) &&
            !(dw_have >> 21 & 1u), "DRUM-W: U1 .. U4's rows taken (16 .. 19), from their .jwt; U6 (none) not");
        dw_frame(m, 16, 300);
        dw_frame(n, 0, 300);
        okw(memcmp(m, n, sizeof m) && m[5] == (int16_t)(((int8_t)rec[0][32 + 33 + 5]) * 256 +
            (((int8_t)rec[0][32 + 66 + 5]) - ((int8_t)rec[0][32 + 33 + 5])) * 44), "DRUM-W: a pad on U1 plays its rows (not the SINE's)");
        gone(1);
        for (c = 0; c < 40u; c++) dw_poll();
        dw_frame(m, 17, 300);
        dw_frame(n, 1, 300);
        okw(!(dw_have >> 17 & 1u) && !memcmp(m, n, sizeof m), "DRUM-W: U2 missing: its rows let go, the pad plays FM2's (the formula of its number)");
        put(1, rec[1], 2, 8);
    }
    {   /* the project keeps the ids of the tables it plays */
        project_t *p = &proj_scratch;
        s_a(17);
        trk[1].eng_req = trk[1].engine = ENGI_DRUM;
        dw_kit[3].tb = 19;
        project_capture(p);
        okw(p->wtid[1] == wt_m.crc[1] && p->wtid[3] == wt_m.crc[3] && !p->wtid[0] && !p->wtid[2],
            "a project: the ids of U2 (WAVE A) and U4 (a DRUM-W pad), none of the others");
        static project_store_t st;
        project_t q;
        okw(proj_pack(&st, p) && proj_import(&q, &st, sizeof st) && !memcmp(q.wtid, p->wtid, sizeof q.wtid),
            "a project: its ids packed and read back ('W' 'T')");
        dw_kit[3].tb = 0;
    }
    printf("wavetable_play: %s\n", nfail ? "FAILED" : "all ok");
    return nfail != 0;
}
