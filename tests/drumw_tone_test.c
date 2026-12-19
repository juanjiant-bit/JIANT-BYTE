/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Juan Ignacio Antonucci (Juan Jiant) */
/* (v1.9.7) DRUM-W's TONAL and FLAM pages (drumx_voice.c dw_tn, dw_fm):
 *   - TONAL off and FLAM off: the kit as before (the groove's hash, drumw_snare's DWS_GOLD);
 *   - TONAL on the snare: its 80 .. 250 Hz up (the body), the pitch falling (more energy above early than late);
 *   - FLAM on the clap: COUNT strikes before the hit, GAP apart; SLOPE 64 even;
 *   - both rung out: the voice ends; the project block 'D' 'N' / 'D' 'H' read back
 *   cc -std=gnu99 -O2 -w -Ibuild/gen -Ifirmware/src -Itests tests/drumw_tone_test.c -lm -o build/drumw_tone */
#define UI_TEST_NO_MAIN 1
#include "ui_test.c"
#include <math.h>

static int bad;
static void xcheck(int ok, const char *what) { printf("drumw_tone: %-90s %s\n", what, ok ? "ok" : "FAIL"); bad += !ok; }
#define NS (FS / 2u)
static double ya[NS], yb[NS];
static const uint8_t Z24[24];
static void kit(const uint8_t *tn, const uint8_t *fm)
{
    memset(trk, 0, sizeof trk);
    host_tracks_init();
    host_drums(&trk[0]);
    trk[0].p[P_DIST] = trk[0].p[P_CHOR] = trk[0].p[P_DLY] = trk[0].p[P_REV] = 0;
    dw_tone_set(tn ? tn : Z24);
    dw_flam_set(fm ? fm : Z24);
}
static void hit(uint32_t lane, uint32_t vel, double *y)
{
    static int32_t blk[CTL];
    uint32_t got = 0, k;
    trk_note_on(&trk[0], DRUM_LANE_NOTE[lane], (int)vel);
    while (got < NS) {
        track_render(&trk[0], blk, CTL);
        for (k = 0; k < CTL && got < NS; k++) y[got++] = blk[k] / 32768.0;
    }
    trk_note_off(&trk[0], DRUM_LANE_NOTE[lane]);
}
static double band(const double *y, uint32_t a0, uint32_t n, double lo, double hi)
{
    double a = 0, b = 0, e = 0, ka = 1.0 - exp(-2 * M_PI * hi / FS), kb = 1.0 - exp(-2 * M_PI * lo / FS);
    uint32_t i;
    for (i = 0; i < a0 + n && i < NS; i++) { a += ka * (y[i] - a); b += kb * (a - b); if (i >= a0) e += (a - b) * (a - b); }
    return e;
}
static double db(double a, double b) { return 10.0 * log10((a + 1e-12) / (b + 1e-12)); }
static uint32_t onsets(const double *y, uint32_t n)      /* the strikes: 1 ms frames; a strike each rise back over 0.2 of
                                                          * the loudest yet after a dip under 0.1 of it (energies) */
{
    uint32_t i, f, c = 0, fr = FS / 1000u, down = 1;
    double pk = 0;
    for (f = 0; f < n / fr; f++) {
        double e = 0;
        for (i = 0; i < fr; i++) e += y[f * fr + i] * y[f * fr + i];
        if (e > pk) pk = e;
        if (down && e > 0.2 * pk && e > 1e-5) { c++; down = 0; }
        else if (!down && e < 0.1 * pk) down = 1;
    }
    return c;
}
int main(void)
{
    double e0, e1, hi_early, hi_late;
    uint32_t n0, n1, n3;
    uint8_t fm[24] = {0};
    kit(0, 0); hit(1, 118, yb); e0 = band(yb, 0, NS, 80, 250);
    kit(DW_TN_DEF[0], 0); hit(1, 118, ya); e1 = band(ya, 0, NS, 80, 250);
    {                                                    /* the layer alone (dw_tone on silence, the default snare's):
                                                          * its frequency by its zero crossings, the first 10 ms and 40 .. 60 ms */
        static int32_t z[NS];
        uint32_t i, z0 = 0, z1 = 0;
        memset(z, 0, sizeof z);
        dw_tone(0, 1, 1, 32767, 200000u, 118, z, CTL);
        for (i = CTL; i + CTL <= NS; i += CTL) dw_tone(0, 1, 0, 32767, 200000u, 118, z + i, CTL);
        for (i = 1; i < FS / 100u; i++) z0 += (z[i] < 0) != (z[i - 1u] < 0);
        for (i = FS * 40u / 1000u + 1u; i < FS * 60u / 1000u; i++) z1 += (z[i] < 0) != (z[i - 1u] < 0);
        hi_early = z0 * 50.0; hi_late = z1 * 25.0;
    }
    printf("drumw_tone: SNARE TONAL 70/68/42: 80-250 Hz %+.1f dB; the layer ~%.0f Hz at the strike, ~%.0f Hz at 40-60 ms\n", db(e1, e0), hi_early, hi_late);
    xcheck(db(e1, e0) > 4.0, "TONAL: the snare's body up");
    xcheck(hi_early > hi_late * 1.5 && hi_late > 110.0 && hi_late < 190.0, "  the pitch falls (BEND): from above to its PITCH (~150 Hz) by 40 ms");
    {
        double p = 0, p0 = 0;
        uint32_t i;
        uint8_t t[24] = {0};
        kit(0, 0); hit(1, 127, ya);
        for (i = 0; i < NS; i++) p0 = fabs(ya[i]) > p0 ? fabs(ya[i]) : p0;
        t[3] = 127; t[4] = 0; t[5] = 127;
        kit(t, 0); hit(1, 127, ya);
        for (i = 0; i < NS; i++) p = fabs(ya[i]) > p ? fabs(ya[i]) : p;
        for (i = 0; i < 3000u; i++) { static int32_t blk[CTL]; track_render(&trk[0], blk, CTL); }
        printf("drumw_tone: TONAL all up: peak %.3f (the snare alone %.3f), live %u\n", p, p0, drum_kit[0][1].x.live);
        xcheck(p < p0 * 2.0 && !drum_kit[0][1].x.live, "  all up: bounded, and the voice ends once it rang out");
    }
    {                                                    /* a REF pad (SNR06, the radio's): TONAL on it too, and it ends */
        uint32_t i;
        kit(0, 0); dw_kit[1].ta = DW_REF + 1u; dx_kit[1].a[DXP_PITCH] = dx_kit[1].b[DXP_PITCH] = 64; hit(1, 118, yb); e0 = band(yb, 0, NS, 80, 250);
        kit(DW_TN_DEF[0], 0); dw_kit[1].ta = DW_REF + 1u; dx_kit[1].a[DXP_PITCH] = dx_kit[1].b[DXP_PITCH] = 64; hit(1, 118, ya); e1 = band(ya, 0, NS, 80, 250);
        for (i = 0; i < 3000u; i++) { static int32_t blk[CTL]; track_render(&trk[0], blk, CTL); }
        printf("drumw_tone: SNR06 (a REF pad) with TONAL: 80-250 Hz %+.1f dB, live after %u\n", db(e1, e0), drum_kit[0][1].x.live);
        xcheck(db(e1, e0) > 2.0 && !drum_kit[0][1].x.live, "  TONAL on a REF pad: its body up, its voice ends");
    }
    kit(0, 0); hit(6, 118, ya); n0 = onsets(ya, FS / 10u);
    fm[18] = 1; fm[19] = 90; fm[20] = 64; kit(0, fm); hit(6, 118, ya); n1 = onsets(ya, FS / 10u);
    fm[18] = 3; fm[19] = 40; kit(0, fm); hit(6, 118, ya); n3 = onsets(ya, FS / 10u);
    printf("drumw_tone: RIM strikes in 100 ms: FLAM off %u, COUNT 1 %u, COUNT 3 %u\n", n0, n1, n3);
    xcheck(n1 == n0 + 1u && n3 == n0 + 3u, "FLAM: COUNT strikes before the hit (the RIM)");
    {                                                    /* the CLAP: its 808 claps (dx_hands_step's gain over the noise,
                                                          * 8 half-rate samples a step), COUNT more (the roll), GAP their period */
        static const uint8_t CN[3] = {0, 2, 5}, GP[3] = {64, 64, 20};
        uint32_t c, b, nc[3], last[3];
        for (c = 0; c < 3u; c++) {
            dx_voice_t vv;
            int32_t pg = 0;
            memset(&vv, 0, sizeof vv);
            memset(fm, 0, sizeof fm); fm[6] = CN[c]; fm[7] = GP[c]; fm[8] = 64;
            kit(0, fm); dx_hands = 0;
            for (nc[c] = last[c] = 0, b = 0; b < 400u; b++) {
                int32_t g1 = 1 << 20, g = dx_hands_step(&vv, 8, 1 << 20, &g1, 1 << 30);
                if (g > pg + (pg >> 1) + 1000) { nc[c]++; last[c] = b * 8u; }
                pg = g;
            }
        }
        printf("drumw_tone: CLAP ROLL: FLAM COUNT 0, 2, 5 (GAP 64, 64, 20): %u, %u, %u strikes, the tail's at %.1f, %.1f, %.1f ms\n",
               nc[0], nc[1], nc[2], last[0] * 2000.0 / FS, last[1] * 2000.0 / FS, last[2] * 2000.0 / FS);
        xcheck(nc[1] == nc[0] + 2u && nc[2] == nc[0] + 5u && last[1] > last[0] + 400u, "  the CLAP: COUNT more 808 claps before its tail, GAP their period");
    }
    {
        uint32_t i;
        kit(0, DW_FM_DEF[0]); hit(2, 118, ya);
        for (i = 0; i < 3000u; i++) { static int32_t blk[CTL]; track_render(&trk[0], blk, CTL); }
        xcheck(!drum_kit[0][2].x.live, "  the clap with FLAM ends");
    }
    {   /* the project: TONAL and FLAM saved and read back */
        static project_t pj;
        kit(DW_TN_DEF[0], DW_FM_DEF[0]);
        project_capture(&pj);
        xcheck(!memcmp(pj.dwtn, DW_TN_DEF[0], 24) && !memcmp(pj.dwfl, DW_FM_DEF[0], 24), "the project holds TONAL and FLAM");
    }
    printf("drumw_tone: %s\n", bad ? "FAILED" : "all ok");
    return bad != 0;
}
