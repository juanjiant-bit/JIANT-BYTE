/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Juan Ignacio Antonucci (Juan Jiant) */
/* (devcpu2) the scenes of the lines model (tests/cpu_lines_test.py): the FM-1's time follows the 32-byte lines of the
 * flash the sound reads each block (code and constants), core by core, more than its instructions. Run under valgrind's
 * lackey: each block of the scene between two stores to cl_mark, core 1's work (mc_job) between two to cl_c1, each part
 * (fx.c mix_part_t) between two to cl_part[k], the host's own main loop (engines.c fvm_host_serve) between two to cl_ex.
 *   cpu_lines_test SCENE NBLK      (SCENE hex: 101 a heavy GEN song, RANDOM s125, CLOUD, delay and chorus; 102 .. 105 other
 *                                   GEN songs; 0f the owner's project, its four parts; 200 its parts idle; 300 asleep;
 *                                   50s (v1.6.0) the ALIEN radio B's style s, its drop looped)
 *                                   60s (v1.7.0) ALIEN's formula radio, three chops, the owner's project
 * CL_COST="c0,..,c5,fx" (us): each part's cost as the FM-1 measures it (mc_tk, mc_fx_tk), for the device's split;
 * (v1.4.5) CL_COSTF=FILE: the same a block (a line each), smoothed as the device does, the split of each block its own */
#include <stdint.h>
#define UI_TEST_NO_MAIN 1
#ifndef XA_DBG
#define XA_DBG 1                                        /* (v1.9.8: xa_lforce, the radio heard) */
#endif
#define MC_HOST_ASYNC
static int cl_mc_run(void (*f)(uint32_t), uint32_t a);
#define mc_run(f, a) cl_mc_run(f, a)
#define mc_wait() 0
#define HOST_LIFE 0
#define MC_C0 120u                                       /* (v1.4.5) core 0's own block, as the FM-1's split reckons it (us) */
volatile int cl_mark, cl_c1, cl_ex, cl_part[8];
#define CPU_LINES_PART(i, v) (cl_part[(i) & 7u] = (v))
#define CPU_LINES_EX(v) (cl_ex = (v))
#include "ui_test.c"
static __attribute__((noinline)) void core1_run(void (*f)(uint32_t), uint32_t a) { f(a); __asm__ volatile(""); }
static int cl_mc_run(void (*f)(uint32_t), uint32_t a)
{
    if (!mc_host) return 0;
    mc_host_cpu = 1;
    cl_c1 = 1;
    core1_run(f, a);
    cl_c1 = 2;
    mc_host_cpu = 0;
    return 1;
}
static int32_t vo[2 * CTL];
static uint32_t bad, blk;
static void main_loop_poll(void) { math_poll(); dw_poll(); }
static int pid_by(track_t *t, const char *nm, uint32_t *used)
{
    uint32_t id, pass;
    for (pass = 0; pass < 2u; pass++)
        for (id = 0; id < P_COUNT; id++) {
            const param_desc_t *d;
            if ((pass == 0) != (id >= P_E0 && id <= P_E7)) continue;
            if ((used[id / 32u] >> (id % 32u)) & 1u) continue;
            d = track_desc(t, id);
            if (d && d->label && !strcmp(d->label, nm)) return (int)id;
        }
    return -1;
}
static int val_of(track_t *t, uint32_t id, const char *v)
{
    const param_desc_t *d = track_desc(t, id);
    int k;
    char *e;
    long n = strtol(v, &e, 10);
    if (!*e) return (int)n;
    if (id >= P_M1SRC && id <= P_M4AMT && (id - P_M1SRC) % 3u == 0u) {
        for (k = 0; k < MS_N; k++) if (!strcmp(PN_AT(N_MSRC, k), v)) return k;
    }
    if (id >= P_M1SRC && id <= P_M4AMT && (id - P_M1SRC) % 3u == 1u) {
        for (k = 0; k < MD_N; k++) {
            char b[32];
            if (!mod_dst_ok(t, k)) continue;
            snprintf(b, sizeof b, "%c:%s", mod_dst_scope(t, k), mod_dst_name_bt(t, k));
            if (!strcmp(b, v)) return k;
        }
        {   /* JIANT Studio names a MATH part's routes with WAVE's labels */
            static const char *const WL[8] = {"A", "POS", "WARP", "AMT", "B", "MIX", "DETUNE", "SUB"};
            if (!strcmp(v, "V:POS")) return MD_SHP;
            for (k = 0; k < 8; k++) if (v[0] == 'T' && !strcmp(v + 2, WL[k])) return MD_E1 + k;
        }
    }
    if (d && d->names)
        for (k = d->min; k <= d->max; k++) if (desc_nm(d, k) && !strcmp(desc_nm(d, k), v)) return k;
    if (d && d->label) {
        for (k = d->min; k <= d->max; k++) {
            char b[32] = {0};
            { const char *u; param_format(d, k, b, &u); }
            if (!strcmp(b, v)) return k;
        }
    }
    fprintf(stderr, "cpu_lines: no value %s for %s\n", v, d ? d->label : "?"); bad++;
    return 0;
}
static void setp(track_t *t, const char *spec)
{
    char buf[1024], *tok, *sv;
    uint32_t used[(P_COUNT + 31u) / 32u] = {0};
    int ndec = 0;
    snprintf(buf, sizeof buf, "%s", spec);
    for (tok = strtok_r(buf, " ", &sv); tok; tok = strtok_r(0, " ", &sv)) {
        char *eq = strchr(tok, '='), *u;
        int id;
        for (u = tok; *u; u++) if (*u == '_') *u = ' ';   /* (v1.2: WT_POS, a name with a space) */
        if (!eq) continue;
        *eq = 0;
        if (!strcmp(tok, "DEC") && ndec++) id = P_E2DEC;
        else if (!strcmp(tok, "REL") && ndec > 1) id = P_E2REL;
        else id = pid_by(t, tok, used);
        if (id < 0) { fprintf(stderr, "cpu_lines: no parameter %s\n", tok); bad++; continue; }
        used[id / 32u] |= 1u << (id % 32u);
        t->p[id] = (int16_t)val_of(t, (uint32_t)id, eq + 1);
    }
}
static void part(uint32_t k, uint32_t e, uint32_t pr, const char *spec)
{
    track_t *t = &trk[k];
    uint32_t i;
    set_engine_of(t, e);
    t->engine = t->eng_req;
    apply_preset_to(t, pr - 1u);
    setp(t, spec);
    for (i = 0; i < 512u && (i < 64u || t->xf_on || t->eng_req != t->engine); i++) { mix_block(vo, CTL); main_loop_poll(); }
}
static void steps(uint32_t k, const uint8_t (*st)[2], uint32_t n)
{
    track_t *t = &trk[k]; uint32_t i;
    for (i = 0; i < NSTEP; i++) { memset(&t->step[i], 0, sizeof t->step[i]); t->step[i].time = ST_REST; }
    for (i = 0; i < n; i++) { step_t *s = &t->step[st[i][0] - 1u]; s->time = ST_NOTE; s->n = 1; s->note[0] = st[i][1]; s->vel = 100; }
}
/* the owner's project as the FM-1 played it for MENU > ABOUT (f22f004f: NOW 83 %, PEAK 132 %, FX 212 us, FUNC 581 ..
 * 610, DRUM-W 422 .. 509, WAVE 98 .. 136, MATH 12): T1 FUNC AMBIENT (v1.2: FORM 18, the new recipe 18), T2 DRUM-W, T3 WAVE
 * with its steps, T4 MATH FLOAT ALGO 108 with its steps, six parts live */
static void project(void)
{
    uint32_t k;
    ui_power_on();
    ui_rec_prefs |= PREF_SIX >> 8; rp_apply();
    if (getenv("CL_HIVE"))                               /* (HIVE) T1 a HIVE part instead, its preset CL_HIVE (1 ..): scene 1
                                                         * that part alone, its own cost (CL_VERB) */
        part(0, ENGI_HIVE, (uint32_t)atoi(getenv("CL_HIVE")), "");
    else                                                /* (v1.2: FORM 18 the new palette's recipe 18, its knobs) */
    {   part(0, ENGI_RADIO, 1, "DIAL=-125 CHORUS=50 DLY=30 REV=70 ATK=0 DEC=0 SUS=127");   /* (v1.4a1: FUNC retired: the old
                                                         * radio in its place, silent untuned; v1.8.0: RADIO, its band OFF) */
        trk[0].p[P_E1] = 0; }
    /* (T2: DRUM-W's third knob, WAVE when the project was recorded, is FEEDBK since BYTE 0.16, WT POS since v1.2: the same slot, E3, its
     * route and its value; WAVE alone is now the LFO's) */
    part(1, ENGI_DRUM, 6, "SRC1=M2 DEST1=T:WT_POS AMT1=36 SRC2=M4 DEST2=T:DLY AMT2=55 MORPH=56 WT_POS=56 DECAY=62 DEC=100 SUS=127 REL=100");
    part(2, ENGI_WAVE, 19, "ATK=80 DEC=100 SUS=110 REL=110 RATE=30 CHORUS=50 DLY=60 REV=100 SRC1=ENV2 DEST1=V:POS AMT1=50 SRC2=LFO DEST2=T:AMT AMT2=20 ATK=110 SUS=127 REL=110 IMAGE=80 A=SINTR POS=40 WARP=MIRROR AMT=20 DETUNE=30");
    {   static const uint8_t ST[7][2] = {{1,60},{4,64},{6,60},{8,59},{11,59},{13,62},{15,59}}; steps(2, ST, 7); }
    part(3, ENGI_LOFI, 4, "FILTER=20 SRC1=VEL DEST1=V:CUT AMT1=20 SRC2=M4 DEST2=T:WAVE AMT2=-62 SRC3=M2 DEST3=T:REV AMT3=-42 SRC4=AT DEST4=V:CUT AMT4=20 CUT=84 WAVE=FLOAT ALGO=108");
    {   static const uint8_t ST[9][2] = {{1,64},{3,64},{5,60},{7,60},{9,60},{10,60},{12,64},{14,64},{16,60}}; steps(3, ST, 9); }
    if (getenv("CL_FBK"))                                /* (cpufix) T4's FEEDBK at this value (FLOAT's per-sample path before) */
        trk[3].p[P_E5] = (int16_t)atoi(getenv("CL_FBK")), trk[3].p[P_M2AMT] = 0;   /* (FLOAT throughout: M4 off WAVE) */
    for (k = 0; k < NTRK; k++) trk[k].p[P_MUTE] = 1;
    song.master_q12 = 4096;
}
static void unmute(uint32_t m) { uint32_t k; for (k = 0; k < NTRK; k++) trk[k].p[P_MUTE] = !((m >> k) & 1u); }
static void move(void)                                   /* the matrix's sources moving: the macros, AT, MODW */
{
    uint32_t k, ph = blk++;
    for (k = 0; k < 4u; k++) macro_v[k] = (uint8_t)(64 + 50 * ((int32_t)((ph * (3 + k)) % 128u) - 64) / 64);
    for (k = 0; k < NTRK; k++) { trk[k].at = (uint8_t)((ph * 5u + k * 17u) % 128u); trk[k].mw = (uint8_t)((ph * 2u) % 128u); }
}
static uint32_t cl_cost[NTRK + 1u], cl_cost_on, *cl_costb, cl_ncostb, cl_sm[NTRK + 1u];
static void cost_in(uint32_t b)                          /* (the device's split: what each part took, as it measures it) */
{
    uint32_t k;
    if (cl_costb && cl_ncostb) {                         /* (v1.4.5) CL_COSTF: each part's every block (the first pass's),
                                                         * smoothed as fx.c mix_part_t does (up fast, down slow): the split
                                                         * of block b by the blocks before it, as the FM-1's */
        const uint32_t *c = cl_costb + (NTRK + 1u) * (b > 64u && b - 65u < cl_ncostb ? b - 65u : 0u);
        for (k = 0; k <= NTRK; k++) {
            uint32_t d = c[k], *m = &cl_sm[k];
            if (!b) *m = d;
            else if (b > 64u) *m = d > *m ? *m + ((d - *m) >> 1) : *m - ((*m - d) >> 3);
        }
        for (k = 0; k < NTRK; k++) mc_tk[k] = cl_sm[k];
        mc_fx_tk = cl_sm[NTRK];
        return;
    }
    if (!cl_cost_on) return;
    for (k = 0; k < NTRK; k++) mc_tk[k] = cl_cost[k];
    mc_fx_tk = cl_cost[NTRK];
}
static uint32_t scene(uint32_t mask, uint32_t nblk)
{
    uint32_t b, q, h = 2166136261u, vis = (mask >> 12) & 1u;   /* (VIS lite) 1xxx: the scene with HOME > VIS on the
                                                         * screen, the UI drawn between the blocks (~60 frames a second:
                                                         * one each 11 blocks), outside the blocks the model reads */
    blk = 0;
    mask &= 0xFFFu;
    if (mask >= 0x600u && mask < 0x613u) {        /* (v1.7.0) ALIEN: T1 the formula radio on genre (mask & 7) x 2 +
                                                         * (seed CL_RB_SEED: another station of it, x 18), three chops
                                                         * sounding over it (ONE-SHOT, 4 bars, retriggered), beside the
                                                         * owner's project's T2 DRUM-W, T3 WAVE, T4 MATH with their steps */
        uint32_t sd = getenv("CL_RB_SEED") ? (uint32_t)atoi(getenv("CL_RB_SEED")) : 0u, d = ((mask - 0x600u) + sd) % 256u;   /* (a station: its song, dial % XA_NS: 600 .. 611 the 18 songs) */
        if (getenv("CL_XA_DIAL")) d = (uint32_t)atoi(getenv("CL_XA_DIAL"));   /* (v3: 255, REF06) */
        uint32_t b0 = bad;
        project(); bad = b0;                             /* (T1's old RADIO knobs: ALIEN's in its place; T2's kit struck as
                                                         * in the owner's project's scene, 0f, below) */
        part(0, ENGI_RADIO, 1, "");
        trk[0].p[P_E1] = (int16_t)(getenv("CL_XA_BAND") ? atoi(getenv("CL_XA_BAND")) : 1);   /* (v1.9.8: 8 EXTREM's) */
        trk[0].p[P_E0] = (int16_t)((int32_t)(d % 256u) - 128); trk[0].p[P_E2] = 3; trk[0].p[P_E3] = 1;
        xa_lforce = 1;                                  /* (v1.9.8) the radio heard, as on its SAMPLE page with PLAY */
        song.sel = 0; unmute(0x0Fu);
        for (q = 0; q < 400u; q++) { mix_block(vo, CTL); if (q & 1u) main_loop_poll(); if (q == 100u || q == 200u || q == 300u) xa_capture(0, q / 100u - 1u); }
        if (getenv("CL_XA_OFF") || mask == 0x612u) trk[0].p[P_MUTE] = 1;   /* (the project alone: ALIEN's part muted, its radio and
                                                         * chops off; 612: the 6xx scenes' baseline, ALIEN's share) */
    } else if (mask == 0x700u) {                          /* (v1.8.1) DRUM-W's REF KIT (the RADIO's drum voices) in the
                                                         * owner's project's T2: every pad on every 16th, rolls (x4) on
                                                         * every other, accents; beside T3 WAVE, T4 MATH with their steps */
        uint32_t s0;
        project();
        uint32_t pr = getenv("CL_DRUMPR") ? (uint32_t)atoi(getenv("CL_DRUMPR")) : DXK_REF + 1u;   /* (CL_DRUMPR: another kit, a comparison) */
        part(1, ENGI_DRUM, pr, "");
        dx_kit_load(pr - 1u);                            /* (the preset's kit, as browsing loads it: ui.c apply_preset) */
        for (s0 = 0; s0 < NSTEP; s0++) {                 /* (a groove: each lane's bar, bit s; the last beat every pad
                                                         * at once, rolled x4 (its 16th and the one before), accents) */
            static const uint16_t H[8] = {0xC891u, 0xD010u, 0xC004u, 0xEEEEu, 0x1111u, 0xC420u, 0xE208u, 0xC040u};
            step_t *st = &trk[1].step[s0];
            uint32_t l, u = s0 & 15u;
            memset(st, 0, sizeof *st); st->time = ST_REST;
            for (l = 0; l < 8u; l++) if (H[l] >> u & 1u) st->hit |= (uint8_t)(1u << l);
            if (st->hit) { st->time = ST_NOTE; st->vel = 100; }
            st->acc = (uint8_t)(u & 3u ? 0u : 0x01u);
            if (u >= 14u) st->flags |= 3u << SF_RATCH_SH;
        }
        unmute(0x0Eu);
    } else if (mask == 0x200u) { project(); unmute(0x0Fu); }   /* the parts idle: on, no notes, stopped */
    else if (mask == 0x300u) { project(); unmute(0x0Fu); cpu_pause = 0x3F; }   /* .. asleep: the block without them */
    else if (mask >= 0x100u) {                           /* GEN songs: RANDOM s125 (relief_test.c's; EXPLORE s123 retired),
                                                         * with CLOUD, the delay and the chorus (101); RANDOM s7; genre 7
                                                         * s42; HIP HOP s2024; RANDOM s999 at full energy (MOOD retired) */
        static const struct { uint8_t g; uint16_t s; uint8_t e; } GS[6] = {
            {0, 125, 85}, {0, 125, 85}, {0, 7, 90}, {7, 42, 85}, {NGENRE, 2024, 85}, {0, 999, 100}};
        uint32_t k, gi = (mask & 0xFFu) < 6u ? mask & 0xFFu : 0u;
        ui_power_on();
        ui_rec_prefs |= PREF_SIX >> 8; rp_apply();
        gp.genre = GS[gi].g; gp.seed = GS[gi].s; gp.energy = GS[gi].e;
        gp.complex = 70; gp.swing = GA_AUTO; gp.human = 30;
        for (k = 0; k < GP_N; k++) gp.amt[k] = GA_AUTO;
        life_v[LIFE_TIMBRE] = 100;
        (void)test_alien_song((int32_t)(gp.seed % 256u) - 128, 5);   /* (v1.4.2: ALIEN WRITE's song; was GEN's) */
        for (k = 0; k < 64u; k++) { mix_block(vo, CTL); math_poll(); dw_poll(); }
        if (mask == 0x101u) { song.g[G_RTYPE] = 4; song.g[G_DFDBK] = 70; song.g[G_DTIME] = DT_FREE + 40;
            for (k = 0; k < NTRK; k++) { trk[k].p[P_DLY] = 70; trk[k].p[P_REV] = 80; trk[k].p[P_CHOR] = 70; } }
        song.master_q12 = 4096;
    } else { project(); unmute(mask); }
    if (getenv("CL_OTT")) {                              /* (BYTE ott) every track's OTT at this DEPTH (the worst case: 100) */
        uint32_t k;
        for (k = 0; k < NTRK; k++) ott_v[k][OT_DEPTH] = (int16_t)atoi(getenv("CL_OTT"));
    }
    if (getenv("CL_GATE")) {                             /* (v1.1b7) FX > GATE: the reverb's and the delay's at this value */
        fx_gt[0] = fx_gt[1] = (int16_t)atoi(getenv("CL_GATE"));
    }
    if (mask < 0x200u || (mask >= 0x600u && mask < 0x613u) || mask == 0x700u) { transport_req = 1; ui_input(); }
#if FELUCCA_VIS
    if (vis) { nav_go(SEC_HOME, HE_VIS, 0); ui.force = 1; }
#else
    (void)vis;
#endif
    for (b = 0; b < 64u + nblk; b++) {
        if (mask >= 0x600u && b % 32u == 31u) ui_input();   /* (the radio: the main loop's frames) */
        if (mask < 0x100u && b == 0u && (mask & 1u)) trk_note_on(&trk[0], 60, 100);   /* (FUNC's chord held, the kit's */
        if (mask >= 0x600u && mask < 0x613u && b % 120u == 0u && !getenv("CL_XA_NOCHOP"))   /* (v1.7.0) ALIEN's three chops, each retriggered */
            for (q = 0; q < 3u; q++) { trk_note_off(&trk[0], 41u + q * 2u); trk_note_on(&trk[0], 41u + q * 2u, 100); }
        if (((mask < 0x100u && (mask & 2u)) || (mask >= 0x600u && mask < 0x613u)) && b % 43u == 0u) trk_note_on(&trk[1], 36u, 110);   /* hits ~1/8; WAVE and MATH:
                                                         * their steps) */
        move();
        cost_in(b);
        if (b >= 64u) cl_mark = 1;
        mix_block(vo, CTL);
        if (b >= 64u) cl_mark = 2;
        if (b & 1u) main_loop_poll();
        if (vis && b % 11u == 0u) { fm1_ms += 16u; ui_draw(); }
        for (q = 0; q < 2u * CTL; q++) h = (h ^ (uint32_t)vo[q]) * 16777619u;
    }
    return h;
}
int main(int argc, char **argv)
{
    uint32_t m = argc > 1 ? strtoul(argv[1], 0, 16) : 0x101u, nblk = argc > 2 ? strtoul(argv[2], 0, 10) : 16u, h, k;
    mc_host = 1;                                         /* (two cores: core 1's job at once, between cl_c1's stores) */
    if (getenv("CL_COST")) {
        char *p = getenv("CL_COST");
        cl_cost_on = 1;
        for (k = 0; k <= NTRK && *p; k++) { cl_cost[k] = strtoul(p, &p, 10); if (*p == ',') p++; }
    }
    if (getenv("CL_COSTF")) {                            /* (v1.4.5) a line a block: the six parts' and the buses' us */
        FILE *f = fopen(getenv("CL_COSTF"), "r");
        uint32_t v;
        cl_costb = calloc((size_t)(NTRK + 1u) * (nblk + 1u), sizeof *cl_costb);
        while (f && cl_ncostb < nblk && fscanf(f, "%u", &v) == 1) {
            cl_costb[cl_ncostb * (NTRK + 1u)] = v;
            for (k = 1; k <= NTRK && fscanf(f, "%u", &v) == 1; k++) cl_costb[cl_ncostb * (NTRK + 1u) + k] = v;
            cl_ncostb++;
        }
        if (f) fclose(f);
    }
    h = scene(m, nblk);
    printf("cpu_lines: scene %03x hash %08x parts sounding", m, h);
    for (k = 0; k < NTRK; k++) printf(" %u", trk[k].peak > 0);
    printf(" bad %u\n", bad);
    return bad != 0;
}
