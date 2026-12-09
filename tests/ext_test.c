/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Juan Ignacio Antonucci (Juan Jiant) */
/* (v1.3b7, the owner: "AUDIO IN and SWARM must come back") EXT, engine 15 (eng_input.c), back on BYTE after BYTE 0.16 ..
 * v1.3b3 played its number as MATH. Through the whole mix (mix_block), as the FM-1 renders it:
 *   - the engine: number 15 as it always was, offered (last in the picker and, until v1.7.0's ALIEN appended after
 *     it, in PROGRAM CHANGE's order: its program numbers as they were), its presets;
 *   - AUDIO IN: the input block (uin_l / uin_r, what usb.c uac_in_fill gives) through a part: THRU sounds it, silent
 *     without an input, GAIN louder, IN 2 the right side alone; MODE KEYS only under a note; FOLLOW its envelope;
 *   - SWARM: with a simulated swarm (advertisements as the radio's interrupt hands them, bt_air_tap) it plays, each
 *     device a voice; with no SWARM part nothing of it runs (its block, its devices' table untouched: no cost) and
 *     nothing of it sounds; its two pages a SWARM part's alone, the screen drawn;
 *   - a project with EXT parts back as saved (SOURCE, the knobs, SWARM's FAR / NEAR), and an older one (engine 15 with
 *     the slots as BYTE 0.15 / JIANT FM left them) loading and playing as EXT;
 *   - the cost of a block, host time: none, IN 1 THRU, SWARM with six devices (the FM-1's: callgrind, below).
 *   cc -std=gnu99 -O2 -w -Ibuild/gen -Ifirmware/src -Itests tests/ext_test.c -lm -o build/ext
 *   build/ext            the checks
 *   build/ext vg MODE N  MODE 0 a MATH part (no EXT), 1 IN 1 THRU with the input, 2 SWARM with six devices, 3 IN 1 with
 *                        no input: N blocks (400) of the mix after 200, for callgrind (--toggle-collect='mix_block*';
 *                        the FM-1's cycles ~ x86 instructions: tests/cpu3_test.py) */
#define UI_TEST_NO_MAIN 1
#include "ui_test.c"
#include <math.h>
#include <time.h>

static project_t a, b;
static project_store_t stored;
static int bad;
static void xcheck(int ok, const char *what) { printf("ext: %-104s %s\n", what, ok ? "ok" : "FAIL"); bad += !ok; }

static int in_mode;                                      /* 0 no input (uin_on 0), 1 L 440 Hz and R 660 Hz, 2 L alone */
static uint32_t in_n, sw_devs;                           /* the input's sample; the simulated devices (0: none) */
static void in_fill(void)
{
    uint32_t i;
    if (!in_mode) { uin_on = 0; return; }
    for (i = 0; i < CTL; i++, in_n++) {
        uin_l[i] = (int32_t)(2000.0 * sin(2.0 * M_PI * 440.0 * in_n / FS));
        uin_r[i] = in_mode == 2 ? 0 : (int32_t)(2000.0 * sin(2.0 * M_PI * 660.0 * in_n / FS));
    }
    uin_on = 1;
}
static void adv(uint32_t dev, uint32_t lv)               /* an advertisement of device dev, as AIR's scan hears it */
{
    uint8_t p[24];
    uint32_t i;
    p[0] = 0x00; p[1] = 22;
    for (i = 2; i < 24u; i++) p[i] = (uint8_t)(dev * 41u + i * (dev + 3u) * 17u);
    bt_air_tap(p, 24, lv | lv << 8, 37u + dev % 3u);
}
static uint32_t blk;
/* blocks of the mix: the input, the devices each at its own period; the output's RMS, its peak into *pk */
static double run(uint32_t n, int32_t *pk)
{
    int32_t o[CTL * 2], m = 0;
    double e = 0;
    uint32_t i, k;
    for (k = 0; k < n; k++, blk++) {
        host_ticks += CTL * 24000000u / FS;              /* (SWARM's clock: TIMER4's 24 MHz, eng_input.c SW_TPS) */
        for (i = 0; i < sw_devs; i++)
            if (blk % (40u + 17u * i) == i * 3u)
                adv(i + 1u, 12u + 7u * (i % 4u));
        in_fill();
        mix_block(o, CTL);
        for (i = 0; i < 2u * CTL; i++) {
            e += (double)o[i] * o[i];
            m = o[i] > m ? o[i] : -o[i] > m ? -o[i] : m;
        }
    }
    if (pk) *pk = m;
    return sqrt(e / (2.0 * n * CTL));
}
static void solo(void)                                   /* part 1 alone, at full level, no sends: its own sound */
{
    song.sel = 0; frame();
    for (uint32_t k = 1; k < NTRK; k++) trk[k].p[P_MUTE] = 1;
    song.master_q12 = 4096;
    TSEL->p[P_DLY] = TSEL->p[P_REV] = TSEL->p[P_CHOR] = 0;
    song.g[G_BPM] = 120;
}
static void setup(uint32_t preset)
{
    ui_power_on(); song.sel = 0; select_engine(ENGI_INPUT); frame();
    apply_preset_to(TSEL, preset); frame();
    solo();
    in_mode = 0; sw_devs = 0;
    run(20, 0);
}
static int sw_heard_any(void) { uint32_t i; for (i = 0; i < SW_N; i++) if (sw[i].id) return 1; return 0; }
static int page_on(const char *title)
{
    uint32_t i;
    for (i = 0; i < NPAGES; i++) if (str_eq(PAGES[i].title, title) && page_visible(i)) return 1;
    return 0;
}
static double ns_block(uint32_t n)
{
    struct timespec t0, t1;
    clock_gettime(CLOCK_MONOTONIC, &t0);
    run(n, 0);
    clock_gettime(CLOCK_MONOTONIC, &t1);
    return ((t1.tv_sec - t0.tv_sec) * 1e9 + (t1.tv_nsec - t0.tv_nsec)) / n;
}
/* the three cases the cost is measured in: no EXT part (a MATH part plays instead), IN 1 THRU with the input, SWARM
 * with six devices */
static void cost_setup(int mode)
{
    if (!mode) {
        ui_power_on(); song.sel = 0; select_engine(ENGI_LOFI); frame();
        for (uint32_t k = 1; k < NTRK; k++) trk[k].p[P_MUTE] = 1;
        apply_preset_to(TSEL, 0); math_poll(); frame();
        in_mode = 0; sw_devs = 6;                        /* (the devices around all the same: no SWARM part hears them) */
        trk_note_on(TSEL, 60, 100);
    } else {
        setup(mode == 2 ? 9u : 0u);
        in_mode = mode == 1;
        sw_devs = mode == 2 ? 6u : 0u;
    }
    run(200, 0);
}

int main(int argc, char **argv)
{
    int32_t pk, pk2;
    double r0, r1, r2;
    if (argc > 2 && !strcmp(argv[1], "vg")) {           /* (ext_cost.py) the mix alone, 400 blocks */
        cost_setup(atoi(argv[2]));
        run(argc > 3 ? (uint32_t)atoi(argv[3]) : 400u, 0);
        return 0;
    }
    /* the engine */
    {
        uint32_t k, in_order = 0;
        for (k = 0; k < NENG_SHOWN; k++) in_order |= ENGINE_ORDER[k] == ENGI_INPUT;
        xcheck(ENGINES[ENGI_INPUT] == &ENG_INPUT && eng_idx(ENGI_INPUT) == ENGI_INPUT && eng_ok(ENGI_INPUT) && in_order &&
               ENGINE_ORDER[NENG_SHOWN - 1u] == ENGI_INPUT && ENGINE_PC_ORDER[NENG_SHOWN - 2u] == ENGI_INPUT &&
               ENGINE_PC_ORDER[NENG_SHOWN - 1u] == ENGI_ALIEN &&   /* (v1.7.0: ALIEN appended after it: its programs kept) */
               eng_step(ENGI_HIVE, 1) == ENGI_INPUT && !strcmp(ENG_INPUT.name, "EXT") && ENG_INPUT.npresets == 12u &&
               !strcmp(PN_AT(N_ENGNAME, ENGI_INPUT), "EXT"),
               "EXT: engine 15 as stored, offered (last in the picker; in PROGRAM CHANGE's order before ALIEN), its 12 presets");
    }
    /* AUDIO IN, THRU */
    setup(0);                                            /* IN 1 */
    in_mode = 0; r0 = run(200, &pk);
    in_mode = 1; r1 = run(200, &pk2);
    printf("ext:   IN 1 THRU: no input rms %.1f peak %d; the input rms %.1f peak %d\n", r0, pk, r1, pk2);
    xcheck(pk == 0 && r1 > 300.0 && trk_engp(TSEL) == &ENG_INPUT && ain_any,
           "AUDIO IN: IN 1 THRU plays the input through the part; silent without one (as no USB input)");
    TSEL->p[P_E1] = 127; r2 = run(200, 0);
    printf("ext:   GAIN 64 rms %.1f, 127 rms %.1f\n", r1, r2);
    xcheck(r2 > r1 * 2.5, "GAIN 127 (+12 dB) louder than 64");
    TSEL->p[P_E1] = 64;
    setup(1);                                            /* IN 2 */
    in_mode = 2; r0 = run(200, 0);
    setup(0);
    in_mode = 2; r1 = run(200, 0);
    printf("ext:   left only: IN 2 rms %.1f, IN 1 rms %.1f\n", r0, r1);
    xcheck(r0 < r1 / 100.0 && r1 > 300.0, "SOURCE: IN 2 the right side alone (an input on the left only: silent, -40 dB: the "
           "bus tails of before), IN 1 the left");
    in_mode = 1;
    xcheck(mod_follow > 1000, "FOLLOW (the matrix's source) follows the input");
    /* KEYS */
    setup(6);                                            /* TRANCE GATE: STEREO, MODE KEYS */
    in_mode = 1; r0 = run(200, &pk);
    trk_note_on(TSEL, 60, 100); r1 = run(200, 0);
    trk_note_off(TSEL, 60); run(400, 0); r2 = run(100, 0);
    printf("ext:   KEYS: no note rms %.1f, a note held %.1f, released %.1f\n", r0, r1, r2);
    xcheck(r0 < r1 / 20.0 && r1 > 20.0 && r2 < r1 / 20.0, "MODE KEYS: the input only under a note, at its envelope");
    /* SWARM */
    memset(sw, 0, sizeof sw);
    setup(0);                                            /* (an IN 1 part: no SWARM) */
    sw_devs = 6; in_mode = 0;
    {
        uint32_t t0 = sw_tick;
        r0 = run(600, &pk);
        xcheck(!sw_heard_any() && sw_tick == t0 && !ain_sw && !sw_on && pk == 0,
               "no SWARM part: the devices heard go nowhere, SWARM's block never runs (no cost), nothing sounds");
    }
    setup(9);                                            /* SWARM */
    sw_devs = 6; in_mode = 0;
    r1 = run(1500, &pk);
    {
        uint32_t i, n = 0;
        for (i = 0; i < SW_N; i++) n += sw[i].id && sw[i].id != SW_SELF;
        printf("ext:   SWARM, six devices: %u voices, rms %.1f peak %d\n", n, r1, pk);
        xcheck(ain_sw && sw_on && n == 6u && r1 > 200.0 && pk < 32767 * 2,
               "SWARM with a simulated swarm: each device a voice, it plays through the part, bounded");
    }
    xcheck(page_on("SWARM") && page_on("SWARM 2"), "EDIT > SWARM and SWARM 2 on a SWARM part");
    frames(200);
    TSEL->p[P_E0] = AIN_IN1; frame();
    xcheck(!page_on("SWARM") && !page_on("SWARM 2") && page_on("EDIT 1"), "  .. not on IN 1 (EDIT 1 / 2 its knobs)");
    TSEL->p[P_E0] = AIN_SW; frame();
    sw_devs = 0;
    for (uint32_t k = 0; k < 400u; k++) run(1, 0);
    TSEL->p[P_E0] = AIN_IN1;                             /* (no SWARM part now: its sound goes, its block stops) */
    in_mode = 0; run(50, 0); r2 = run(200, &pk);
    r0 = r1;
    xcheck(!ain_sw && r2 < r0 / 100.0, "SOURCE away from SWARM: silent (-40 dB: the bus tails), SWARM's block stopped");
    /* a project with EXT parts back as saved */
    {
        int ok;
        setup(9);
        TSEL->p[P_E1] = 77; TSEL->p[P_E7] = 33; sw_sv_put(TSEL, 1, SWS_RATE, 50); sw_sv_put(TSEL, 0, SWS_TONE, 99);
        trk[1].eng_req = ENGI_INPUT; host_preset(&trk[1], ENGI_INPUT, 4); trk[1].p[P_E2] = 40;   /* (MIC GATE) */
        project_capture(&a);
        ok = proj_pack(&stored, &a) && proj_import(&b, stored.raw, sizeof stored.raw) && b.t[0].engine == ENGI_INPUT &&
             b.t[1].engine == ENGI_INPUT;
        ui_power_on();
        ok = ok && !project_restore_runtime(&b) && trk[0].eng_req == ENGI_INPUT && trk[0].p[P_E0] == AIN_SW &&
             trk[0].p[P_E1] == 77 && trk[0].p[P_E7] == 33 && sw_sv(&trk[0], 1, SWS_RATE) == 50 &&
             sw_sv(&trk[0], 0, SWS_TONE) == 99 && trk[1].eng_req == ENGI_INPUT && trk[1].p[P_E0] == AIN_IN1 &&
             trk[1].p[P_E2] == 40;
        solo();
        sw_devs = 3; in_mode = 0; r1 = run(1500, 0);
        printf("ext:   the project restored, three devices: rms %.1f\n", r1);
        xcheck(ok && trk_engp(&trk[0]) == &ENG_INPUT && r1 > 100.0,
               "a project with EXT parts (SWARM, MIC GATE) back as saved: SOURCE, the knobs, FAR / NEAR; it plays");
    }
    /* a project of before (engine 15 with what BYTE 0.15 / JIANT FM left in its slots) loads and plays as EXT */
    {
        int ok;
        setup(0);
        host_preset(TSEL, ENGI_INPUT, 9);                /* (the SWARM preset's values, the slots not touched since: */
        TSEL->p[P_WDUST] = TSEL->p[P_WRDEP] = 127;      /* WHEEL ROTOR's defaults then) */
        TSEL->p[P_LN6] = 127; TSEL->p[P_DXIMG] = TSEL->p[P_LRTRG] = 0;
        project_capture(&a);
        ok = proj_pack(&stored, &a) && proj_import(&b, stored.raw, sizeof stored.raw);
        ui_power_on();
        ok = ok && !project_restore_runtime(&b) && trk[0].eng_req == ENGI_INPUT && sw_sv(&trk[0], 1, SWS_MOVE) == 100 &&
             sw_sv(&trk[0], 1, SWS_TONE) == 100 && sw_sv(&trk[0], 0, SWS_RATE) == 30;
        solo();
        sw_devs = 0; r1 = run(1500, 0);                  /* (no devices: the FM-1's own voice and the lead) */
        printf("ext:   an older SWARM project, no devices around: rms %.1f\n", r1);
        xcheck(ok && trk_engp(&trk[0]) == &ENG_INPUT && r1 > 50.0,
               "an older project's engine 15 (MATH's from BYTE 0.16 to v1.3b3) plays as EXT again, FAR / NEAR the factory pair");
    }
    /* the cost of a block (host time) */
    {
        double c0, c1, c2;
        cost_setup(0); c0 = ns_block(2000);
        cost_setup(1); c1 = ns_block(2000);
        cost_setup(2); c2 = ns_block(2000);
        printf("ext:   host ns a block: a MATH part %.0f; IN 1 THRU %.0f; SWARM, six devices %.0f\n", c0, c1, c2);
    }
    if (bad) { printf("ext: %d FAILED\n", bad); return 1; }
    printf("ext: all ok\n");
    return 0;
}
