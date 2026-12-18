/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Juan Ignacio Antonucci (Juan Jiant) */
/* (v1.8.2) RADIO's soak: the radio left playing as a user leaves it, minutes on end, under the sanitizers
 * (tests/run_byte_tests.sh builds it with -fsanitize=address,undefined when the compiler has them):
 *   - the default part (BAND ALL, its first station) for 15 minutes;
 *   - every band, stations along the dial, each song's transitions forced (cut, fade, overlap, static, interlude),
 *     captures and their chops (GATE, ONE-SHOT, LEN, SLICES, PITCH, chokes) between;
 *   - the governor through its levels and its hard line;
 *   - per minute: the radio's song, section, the governor, its estimated load, the voices sounding.
 * The checks: the radio's place within its song, its form whole, sound every minute, no sanitizer finding.
 *   radio_soak_test [MINUTES]   (the default part's run; 15) */
#define UI_TEST_NO_MAIN 1
#ifndef XA_DBG
#define XA_DBG 1
#endif
#include <stdint.h>
#include "ui_test.c"
#include <math.h>

static int bad;
static int soak_ui = 1;                                 /* (SOAK_NOUI: the audio alone) */
static void xcheck(int ok, const char *what) { printf("soak: %-100s %s\n", what, ok ? "ok" : "FAIL"); bad += !ok; }
static uint32_t form_bad, place_bad, max_est, max_voices, blocks, songs;
static double energy;
static void watch(void)
{
    const xa_in_t *s = &xa_in[0];
    uint32_t k, est = 0, nv = 0;
    if (s->on) {
        if (s->f.n < 1u || s->f.n > 10u || !s->f.bars) form_bad++;
        for (k = 0; k < s->f.n; k++) if (s->f.ty[k] > XS_INTER || !s->f.len[k]) form_bad++;
        if (s->f.bars && (s->t >> 16) > s->f.bars) place_bad++;   /* (moved on at its next block: at most its end) */
        est = xa_cost(s);
    }
    for (k = 1; k <= XA_NV; k++) if (xa_in[k].on && xa_in[k].slot < 16u) est += xa_cost(&xa_in[k]);
    for (k = 0; k < NVOICE; k++) nv += trk[0].v[k].active;
    max_est = est > max_est ? est : max_est;
    max_voices = nv > max_voices ? nv : max_voices;
}
static void run(uint32_t n)
{
    int32_t o[CTL * 2];
    uint32_t i, k;
    for (k = 0; k < n; k++) {
        static uint32_t c;
        if (++c % 11u == 0u) { host_ticks += 16000u; fm1_ms += 16u; ui_input(); song_poll(); if (soak_ui) ui_draw(); }   /* (the
                                                         * main loop: the RADIO page drawn, as on the device) */
        host_ticks += CTL * 24000000u / FS;
        mix_block(o, CTL);
        for (i = 0; i < 2u * CTL; i += 2u) energy += (double)o[i] * o[i];
        watch();
        blocks++;
    }
}
#define MIN_BLOCKS (FS * 60u / CTL)
static void minute_log(const char *what, uint32_t m)
{
    uint32_t sb;
    const xa_in_t *s = &xa_in[0];
    double rms = sqrt(energy / ((double)MIN_BLOCKS * CTL)) / 32768.0;
    printf("soak: %-8s min %3u band %u dial %3u song %-6s plays %4u bar %3u/%3u %-6s gov %u est %5u/%u voices %u rms %.3f\n",
           what, m, s->band, s->dial, XA_GNAME_OF(s->gen), s->song, s->t >> 16, s->f.bars,
           s->on ? XA_SNAME[s->f.ty[xa_sec_at(&s->f, s->t >> 16, &sb)] % 10u] : "-", xa.gov, max_est, XG_BLK, max_voices, rms);
    energy = 0;
}
static void tune(int32_t band, int32_t dial) { trk[0].p[P_E1] = (int16_t)band; trk[0].p[P_E0] = (int16_t)(dial - 128); run(40); }
static uint32_t rnd(void) { static uint32_t x = 12345u; x ^= x << 13; x ^= x >> 17; x ^= x << 5; return x; }
static void song_end(void)                              /* (the radio near its song's end: its transition next) */
{
    xa_in_t *s = &xa_in[0];
    if (s->on && s->f.bars > 2u) { MATH_PUBLISH_LOCK(); s->t = (uint32_t)(s->f.bars - 1u) << 16; MATH_PUBLISH_UNLOCK(); }
}
static void chops(uint32_t secs)                        /* captures and chops for a while, the radio playing */
{
    uint32_t b, end = secs * FS / CTL;
    for (b = 0; b < end; b += 16u) {
        uint32_t r = rnd();
        if (r % 7u == 0u) xa_capture(0, (r >> 3) % XA_NCAP);
        if (r % 5u == 1u) { trk[0].p[P_E2] = (int16_t)((r >> 8) & 3u); trk[0].p[P_E3] = (int16_t)((r >> 10) & 1u); }
        if (r % 9u == 2u) { trk[0].p[P_E4] = (int16_t)(1u + (r >> 12) % 16u); trk[0].p[P_E5] = (int16_t)((r >> 16) & 3u); }
        if (r % 11u == 3u) trk[0].p[P_E6] = (int16_t)((int32_t)((r >> 18) % 49u) - 24);
        if (r % 3u == 0u) { uint32_t w = (r >> 20) % 12u; key_down(white(w)); run(1 + (r >> 24) % 30u); key_up(white(w)); }
        if (r % 23u == 4u) song_end();
        run(16);
    }
}

int main(int argc, char **argv)
{
    uint32_t m, k, band, d, mins = argc > 1 ? (uint32_t)atoi(argv[1]) : 15u, songs0;
    soak_ui = !getenv("SOAK_NOUI");
    ui_power_on();
    ui_rec_prefs |= PREF_SIX >> 8; rp_apply(); trk_live = NTRK;
    song.sel = 0; select_engine(ENGI_RADIO); frame();
    xa_lforce = 1;                                      /* (v1.9.7: the radio heard, as on its SAMPLE page) */
    for (k = 1; k < NTRK; k++) trk[k].p[P_MUTE] = 1;
    song.master_q12 = 4096;
    run(40);
    /* the default part as a new user has it: the radio left playing */
    xcheck(xa.band == 1 && xa_in[0].on, "the default RADIO part: BAND ALL, playing");
    songs0 = xa_in[0].song;
    for (m = 0; m < mins; m++) {
        double e;
        run(MIN_BLOCKS);
        e = energy;
        minute_log("default", m + 1u);
        if (!(e > 0)) place_bad += 1000u;
    }
    songs = xa_in[0].song - songs0;
    printf("soak: the default part: %u songs in %u minutes\n", songs, mins);
    /* every band, stations along the dial, transitions forced, captures and chops */
    for (band = 1; band <= 7u; band++)
        for (d = 0; d < 4u; d++) {
            uint32_t dial = (band * 37u + d * 61u) & 255u, t;
            tune((int32_t)band, (int32_t)dial);
            for (t = 0; t < 6u; t++) { song_end(); run(FS * 6u / CTL); }   /* (six transitions) */
            chops(30);
            minute_log("bands", band * 10u + d);
        }
    /* the governor through its levels and its hard line, chops sounding */
    tune(1, 2);
    for (k = 0; k < 12u; k++) {
        static const uint32_t L[4] = {20, 60, 90, 110};
        xa_gtest = XG_BLK * L[k % 4u] / 100u;
        chops(10);
        song_end();
        run(FS * 4u / CTL);
    }
    xa_gtest = 0;
    minute_log("governor", 0);
    xcheck(!form_bad, "the radio's form whole at every block (its sections 1 .. 10, each a kind and a length)");
    xcheck(!place_bad, "the radio's place within its song, and sound every minute");
    xcheck(songs >= 2u || mins < 10u, "the default part moved on through its songs");
    printf("soak: %u blocks (%.1f minutes), the largest estimated load %u of %u ticks, voices %u\n", blocks,
           (double)blocks * CTL / FS / 60.0, max_est, XG_BLK, max_voices);
    printf("soak: %s\n", bad ? "FAILED" : "all passed");
    return bad ? 1 : 0;
}
