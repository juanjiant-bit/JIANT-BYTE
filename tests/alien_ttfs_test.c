/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Juan Ignacio Antonucci (Juan Jiant) */
/* (v1.4.9, the owner: "ALIEN radio is clumsy, it doesn't start fast; the start always has a silence") the radio's time to
 * first sound, every dial (256 stations, every style and kind), three ways in: RADIO ON (the part's radio OFF, then ON),
 * TUNE (a station playing, the dial turned to it) and INIT (a part made ALIEN, its radio on). The main loop polled once a
 * block (its idle pace: a UI frame drawn adds its own time, outside this test: radio5_gap/DIAG.md), the event at a
 * block's start. Measured on the mix (the radio alone):
 *   music: the first block whose power (the tuning's static muted, AL_MUTE 128) is within 18 dB of the station's mean
 *          over the next 2 s: <= 2 blocks (2.9 ms) after RADIO ON and INIT (the receiver built on the main loop's pass,
 *          taken at the next block); <= 3 blocks (4.4 ms) after TUNE (the old station faded into the static in a block first)
 *   sound: TUNE, the static from the next block: no block under -50 dBFS from the dial's turn to 16 blocks into the new
 *          station (no gap)
 *   transient (the owner: "generations start with their transients, easier to sequence"): a start on a kick has it at
 *          its first sample, no fade in: its first block's peak within 14 dB of its loud blocks' (the 90th percentile of
 *          the next 2 s; the kick's body peaks 3 .. 6 ms after its hit, a snare or a crash later louder)
 *   kick:  a station with drums starts on a downbeat with its kick (eng_alien.c al_snap: the next bar with its kick and
 *          something with it, else a tone: a song's ambient moments): its first bar's kick sounding by block 2
 *   cc -std=gnu99 -O2 -w -Ibuild/gen -Ifirmware/src -Itests tests/alien_ttfs_test.c -lm -o build/alien_ttfs */
#define UI_TEST_NO_MAIN 1
#include <stdint.h>
static unsigned tt_mute;
#define AL_MUTE tt_mute
#include "ui_test.c"
#include <math.h>

static int32_t o[2 * CTL];
static uint32_t tt_poll = 1, tt_b;                      /* (blocks between two main-loop passes; the block's count) */
static double ms(void)                                   /* the block's mean square */
{
    double m = 0;
    for (uint32_t i = 0; i < 2u * CTL; i++) m += (double)o[i] * o[i];
    return m / (2.0 * CTL);
}
static void blk(void)
{
    if (tt_b++ % tt_poll == 0u) math_poll();
#ifdef TT_OLD                                            /* (radio5_gap: the same measure on v1.4.8, its static muted) */
    if (tt_mute & 128u) for (uint32_t k = 0; k < AL_NRX; k++) al_rx(k).tun = 0;
#endif
    host_ticks += CTL * 24000000u / FS;
    mix_block(o, CTL);
}
static void part(int32_t dial, int radio)
{
    ui_power_on(); song.sel = 0;
    set_engine_of(&trk[0], ENGI_WAVE); trk[0].engine = trk[0].eng_req;   /* (a part not ALIEN first: its state let go) */
    math_poll(); mix_block(o, CTL); math_poll();
    set_engine_of(&trk[0], ENGI_ALIEN); trk[0].engine = trk[0].eng_req;
    trk[0].p[P_MUTE] = 0; song.master_q12 = 4096; trk[0].p[P_E5] = 0;
    trk[0].p[P_E0] = (int16_t)dial; trk[0].p[P_ARATE] = (int16_t)radio;
}
enum { M_ON, M_TUNE, M_INIT };
static const char *const MN[3] = {"RADIO ON", "TUNE", "INIT"};
typedef struct { uint32_t music, gap, kick, lay; double tr; } tt_t;
static tt_t one(uint32_t mode, int32_t dial, unsigned mute)
{
    static double P[2000];
    uint32_t b, nb = 2u * FS / CTL, k;
    double mx = 0;
    int32_t kick = 0, was = 0;
    tt_t r = {9999u, 0u, 9999u, 0u, 0.0};
    static int32_t PK[2000];
    int32_t pmx = 1;
    tt_mute = mute;
    if (mode == M_ON) { part(dial, 0); for (b = 0; b < 300u; b++) blk(); trk[0].p[P_ARATE] = 1; }
    else if (mode == M_TUNE) { part((dial + 128 + 37) % 256 - 128, 1); for (b = 0; b < 700u; b++) blk(); trk[0].p[P_E0] = (int16_t)dial; }
    else part(dial, 1);
    tt_b = (uint32_t)dial * 7u;                          /* (the event at any phase of the main loop's passes) */
    for (k = 0; k < AL_NRX; k++) al_rx(k).steps |= 0x40000000u;   /* (the old station's receiver marked: its blocks not the
                                                         * new one's music) */
    for (b = 0; b < nb; b++) {
        blk();
        P[b] = ms();
        PK[b] = 0;
        for (k = 0; k < 2u * CTL; k++) PK[b] = abs(o[k]) > PK[b] ? abs(o[k]) : PK[b];
        for (k = 0; k < AL_NRX && !(al_rx(k).tr == 0 && al_rx(k).on && al_rt[0].rx == k + 1u && al_rx(k).steps < 0x40000000u); k++) {}
        if (!was) P[b] = -P[b] - 1.0;                        /* (not the new station yet: TUNE, it taken at a block's end, the
                                                         * old one faded out in it; else at its start) */
        was = k < AL_NRX || (mode != M_TUNE && was);
        if (mode != M_TUNE && k < AL_NRX && P[b] < 0) P[b] = -P[b] - 1.0;
        if (getenv("TT_DEBUG") && (b < 40u || (b < 344u && P[b] < 3605.0 && P[b] > -3605.0))) printf("  b %2u  %8.0f  rx %u on %u choke %u st %u sec %u bar %u stp %u lay %02x kick %u\n", b + 1u, P[b] < 0 ? -sqrt(-P[b]) : sqrt(P[b]), al_rt[0].rx, al_rt[0].rx ? al_rx(al_rt[0].rx - 1u).on : 0, al_rt[0].choke, al_stg.st,
                                                  al_rt[0].rx ? al_rx(al_rt[0].rx - 1u).sec : 0, al_rt[0].rx ? al_rx(al_rt[0].rx - 1u).bar : 0, al_rt[0].rx ? al_rx(al_rt[0].rx - 1u).stp : 0, al_rt[0].rx ? al_rx(al_rt[0].rx - 1u).lay : 0, kick);
        if (b >= 8u && PK[b] > pmx) pmx = PK[b];
        if (b >= 8u) mx += (P[b] < 0 ? -P[b] : P[b]) / (double)(nb - 8u);     /* (the station's own power, past the old one's fade) */
        if (b == 1u && al_rt[0].rx) r.lay = al_rx(al_rt[0].rx - 1u).lay;   /* (the first bar's roles) */
        if (!kick) for (k = 0; k < AL_NRX; k++) if (al_rx(k).tr == 0 && al_rx(k).on && al_rx(k).dv[ADV_KICK].on) { kick = 1; r.kick = b + 1u; }
    }
    for (b = 0; b < nb && P[b] < 0; b++) {}
    {                                                    /* (its first block's peak against its loud blocks': the 90th
                                                         * percentile of the next 2 s, the transient) */
        static int32_t q[2000];
        uint32_t n = 0, i, j;
        for (i = b + 8u; i < nb; i++) q[n++] = PK[i];
        for (i = 1; i < n; i++) for (j = i; j && q[j - 1u] > q[j]; j--) { int32_t t = q[j]; q[j] = q[j - 1u]; q[j - 1u] = t; }
        pmx = n ? q[n * 9u / 10u] : 1;
        r.tr = b < nb && pmx ? (double)PK[b] / pmx : 0.0;
    }
    for (k = 0; k < b + 16u && k < nb; k++) if (P[k] < 104.0 * 104.0 / 3.0 && P[k] > -104.0 * 104.0 / 3.0) r.gap++;   /* (the
                                                         * change: up to 16 blocks into the new station; its own cuts after
                                                         * are its song's) */
    for (b = 0; b < nb && r.music == 9999u; b++) if (P[b] * 64.0 >= mx && P[b] > 0) r.music = b + 1u;
    return r;
}
int main(int argc, char **argv)
{
    uint32_t mode, d, bad = 0, hist[3][8] = {{0}}, worst[3] = {0}, nst = 0;
    double sum[3] = {0}, ksum[3] = {0};
    uint32_t nk[3] = {0}, ntr[3] = {0}, nh[3] = {0};
    double trmin[3] = {9, 9, 9};
    if (argc > 1) tt_poll = (uint32_t)atoi(argv[1]);    /* (radio5_gap: 11, a pass a 16 ms frame; the bounds the idle loop's) */
    if (getenv("TT_DEBUG")) { tt_t m = one((uint32_t)atoi(getenv("TT_DEBUG")), atoi(argv[2]), getenv("TT_MUTE") ? (unsigned)atoi(getenv("TT_MUTE")) : 128u); printf("music %u kick %u\n", m.music, m.kick); return 0; }
    for (mode = 0; mode < 3u; mode++)
        for (d = 0; d < 256u; d++) {
            al_gen_t g;
            tt_t m = one(mode, (int32_t)d - 128, 128u), s = mode == M_TUNE ? one(mode, (int32_t)d - 128, 0u) : m;
            uint32_t lim = mode == M_TUNE ? 3u : 2u, drums, hit;
            al_gen(&g, (al_dkn(&trk[0]) & ~255u) | d, 0);
            drums = !(g.fl & AF_NODRUM) && g.kind != AK_VOICE && g.kind != AK_NOISE;
            hist[mode][m.music < 7u ? m.music : 7u]++; sum[mode] += m.music;
            if (m.music > worst[mode]) worst[mode] = m.music;
            if (tt_poll > 1u) lim = 999u;
            if (getenv("TT_ALL")) printf("alien_ttfs: all %-8s %4d %-14s %-13s music %u kick %u gap %u\n", MN[mode], (int)d - 128,
                                         al_sty_name(g.sty), AL_KIND_N[g.kind % AK_N], m.music, m.kick, s.gap);
            hit = drums && (m.lay & AR_KICK);           /* (its first bar's kick: the transient at its first sample) */
            if (hit && m.tr < trmin[mode]) trmin[mode] = m.tr;
            ntr[mode] += hit && m.tr >= 0.2; nh[mode] += hit;
            if (m.music > lim || (hit && m.tr < 0.2) || (mode == M_TUNE && s.gap) || (mode != M_TUNE && drums && (m.lay & AR_KICK) && m.kick > 2u)) {
                printf("alien_ttfs: %-8s dial %4d %-14s %-13s music at block %u, kick at %u, silent blocks %u, first block's peak %.2f  FAIL\n", MN[mode],
                       (int)d - 128, al_sty_name(g.sty), AL_KIND_N[g.kind % AK_N], m.music, m.kick, s.gap, m.tr);
                bad++;
            }
            nst += mode == 0u && drums;
            if (drums) { nk[mode] += m.kick <= 2u; ksum[mode] += m.kick < 9999u ? m.kick : 2.0 * FS / CTL; }
        }
    {   /* (the owner: "a capture, an ALIEN WRITE result, begins with its transient on step 1, so loops line up") a capture
         * taken mid-bar plays from its bar's downbeat, its kick (or its chord) at once; a written song's every section a hit on step 1 */
        uint32_t nc = 0, nci = 0, nw = 0, nwi = 0, sl, k;
        for (d = 3; d < 256u; d += 21u) {
            al_gen_t g;
            uint32_t b, kb = 9999u;
            part((int32_t)d - 128, 1);
            al_gen(&g, (al_dkn(&trk[0]) & ~255u) | d, 0);
            if ((g.fl & AF_NODRUM) || g.kind == AK_VOICE || g.kind == AK_NOISE) continue;
            for (b = 0; b < 700u + d; b++) blk();        /* (a place mid-bar) */
            al_rec(&trk[0], &al_rt[0], 0, 0);
            trk[0].p[P_ARATE] = 0; for (b = 0; b < 300u; b++) blk();
            trk_note_on(&trk[0], 36, 110);           /* (a step's note: W1, as a key) */
            for (b = 0; b < 8u && kb == 9999u; b++) {
                blk();
                for (k = 0; k < AL_NRX; k++) if (al_rx(k).tr == 0 && al_rx(k).on && al_rt[0].cap && al_rx(k).stp == 0u && al_rx(k).lay &&
                                                      (al_rx(k).lay & AR_KICK ? al_rx(k).dv[ADV_KICK].on : al_rx(k).ch.stage || al_rx(k).bass.stage)) kb = b + 1u;
                if (getenv("TT_CAP")) printf("  cap b %u rx %u cap %u st %u choke %u on %u stp %u lay %02x kick %u act %u\n", b, al_rt[0].rx, al_rt[0].cap, al_stg.st, al_rt[0].choke, al_rt[0].rx ? al_rx(al_rt[0].rx - 1u).on : 9, al_rt[0].rx ? al_rx(al_rt[0].rx - 1u).stp : 9, al_rt[0].rx ? al_rx(al_rt[0].rx - 1u).lay : 0, al_rt[0].rx ? al_rx(al_rt[0].rx - 1u).dv[0].on : 0, trk[0].v[0].active);
            }
            nc++; nci += kb <= 4u;                       /* (its 3 ms choke of what played first: a block or two more) */
            if (kb > 4u && tt_poll == 1u) { printf("alien_ttfs: capture of dial %4d (%s): its kick at block %u  FAIL\n", (int)d - 128, al_sty_name(g.sty), kb); bad++; }
            if (test_alien_song((int32_t)d - 128, 5)) continue;
            for (sl = 0; sl < 4u; sl++) {
                uint32_t hit = 0;
                if (!(dice_secs >> sl & 1u)) continue;
                section_load(sl);
                for (k = 1; k < NTRK; k++) hit |= trk[k].step[0].time == ST_NOTE;
                nw++; nwi += hit;
                if (!hit) { printf("alien_ttfs: ALIEN WRITE dial %4d (%s) slot %u: nothing on step 1  FAIL\n", (int)d - 128, al_sty_name(g.sty), sl); bad++; }
            }
        }
        printf("alien_ttfs: captures taken mid-bar: %u of %u start on their bar's downbeat, its kick (its chord, a bar without) at once; ALIEN WRITE: %u of %u "
               "sections a hit on step 1\n", nci, nc, nwi, nw);
    }
    for (mode = 0; mode < 3u; mode++)
        printf("alien_ttfs: %-8s music (its power within 18 dB of the station's) at block 1: %u, 2: %u, 3: %u, 4: %u, later: %u; the worst %u "
               "(%.1f ms), the mean %.1f ms\n", MN[mode], hist[mode][1], hist[mode][2], hist[mode][3], hist[mode][4], hist[mode][5] + hist[mode][6] +
               hist[mode][7], worst[mode], worst[mode] * 1000.0 * CTL / FS, sum[mode] / 256.0 * 1000.0 * CTL / FS);
    for (mode = 0; mode < 3u; mode++)
        printf("alien_ttfs: %-8s of %u stations with drums, %u with a kick by block 2; the first kick, the mean %.0f ms\n", MN[mode], nst,
               nk[mode], ksum[mode] / (nst ? nst : 1u) * 1000.0 * CTL / FS);
    for (mode = 0; mode < 3u; mode++)
        printf("alien_ttfs: %-8s of %u stations starting on a kick, %u with their first block's peak "
               "(the transient at once: within 14 dB of their loud blocks', the 90th percentile), the lowest %.2f\n", MN[mode], nh[mode], ntr[mode], trmin[mode]);
    printf("alien_ttfs: TUNE: the static from the next block, no silent block\n");
    printf(bad ? "alien_ttfs: FAILED (%u)\n" : "alien_ttfs: every station sounds at once (RADIO ON, INIT <= 2.9 ms, TUNE <= 4.4 ms)\n", bad);
    return bad != 0;
}
