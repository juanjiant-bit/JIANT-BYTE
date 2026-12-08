/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Juan Ignacio Antonucci (Juan Jiant) */
/* (v1.4.2) GEN's mix on ALIEN WRITE's songs (GEN's pieces gone; was gen_radio_test.c): eight dials' songs byte for byte
 * as recorded (GEN_MID=1 prints them: the steps, the parameters, the globals, the kit); the bass under the drums */
#define UI_TEST_NO_MAIN 1
#include "ui_test.c"

static uint32_t mid_hash(void)                          /* 8 dials' songs, every value written */
{
    uint32_t h = 2166136261u, r, i, k;
    for (r = 0; r < 8u; r++) {
        ui_power_on();
        (void)test_alien_song((int32_t)(r * 37u % 256u) - 128, 5);
        for (k = 0; k < NTRK; k++) {
            h = (h ^ trk[k].eng_req ^ (uint32_t)trk[k].preset << 8) * 16777619u;
            for (i = 0; i < sizeof trk[k].p + sizeof trk[k].step; i++)
                h = (h ^ (i < sizeof trk[k].p ? ((const uint8_t *)trk[k].p)[i] : ((const uint8_t *)trk[k].step)[i - sizeof trk[k].p])) * 16777619u;
        }
        for (i = 0; i < sizeof song.g; i++) h = (h ^ ((const uint8_t *)song.g)[i]) * 16777619u;
        for (i = 0; i < sizeof dx_kit; i++) h = (h ^ ((const uint8_t *)dx_kit)[i]) * 16777619u;
    }
    return h;
}
int main(void)
{
    int bad = 0, ok, mid_ok = 1;
    ui_power_on();
    {   /* ALIEN WRITE's songs as recorded, byte for byte; a change to the writer or GEN's sounds records them again */
        static const uint32_t MID = 0xc5160e8au;   /* (v1.4.2: recorded; v1.4.3: SOUND ALIEN, AL_VER 5; v1.4.6: HIVE the body, its presets: the songs with a HIVE part; v1.4.7: the references' laws, DUCK, FX, IDM 168; v1.4.9: AL_VER 6, each section a hit on step 1) */
        uint32_t h = mid_hash();
        if (getenv("GEN_MID")) printf("  MID 0x%08xu\n", h);
        mid_ok = h == MID;
        ui_power_on();
    }
    {   /* (the owner: "WAVE basses far too loud") every genre's bass under its drums (their stems over 2 bars, 4 seeds:
         * the bass's RMS 3 dB under at least, its peak not over the drums') */
        uint32_t g, r, okb = 1;
        for (g = 0; g < 12u; g++) {
            double sdb = 0, spk = 0;
            uint32_t n = 0;
            for (r = 0; r < 1u; r++) {
                uint32_t b, nb, i, p, bs, dr;
                double eb = 0, ed = 0, pb = 0, pd = 0;
                ui_power_on();
                (void)test_alien_song((int32_t)(g * 21u % 256u) - 128, 4);
                trk[0].p[P_MUTE] = 1;                   /* (the radio's part: the song's sampler, quiet here) */
                live.mode = 0;                          /* (section A as a loop: the verse's, every role in) */
                for (i = 0; i < NTRK; i++) if (i) trk[i].p[P_MUTE] = 0;
                bs = gs.trk_of[RL_BASS]; dr = gs.trk_of[RL_DRUM];
                if (!gs.act[RL_BASS] || !gs.act[RL_DRUM] || bs >= NTRK || dr >= NTRK) continue;
                nb = (uint32_t)(2u * 4u * 60u * FS / (uint32_t)song.g[G_BPM] / CTL);
                song.master_q12 = 4096; transport_req = 1;
                for (b = 0; b < nb; b++) {
                    int32_t o[2 * CTL];
                    if (b % 32u == 0u) { ui_input(); song_poll(); host_ticks += 20000u; fm1_ms += 20u; }
                    fx_stems = 1; mix_block(o, CTL);
                    for (i = 0; i < CTL; i++) {
                        double vb = stem_buf[bs][i], vd = stem_buf[dr][i];
                        eb += vb * vb; ed += vd * vd;
                        if (fabs(vb) > pb) pb = fabs(vb);
                        if (fabs(vd) > pd) pd = fabs(vd);
                    }
                }
                fx_stems = 0; transport_req = 2;
                { int32_t o[2 * CTL]; ui_input(); mix_block(o, CTL); }
                if (eb < 1e6 || ed < 1e6) continue;     /* (a section without the bass or the drums) */
                sdb += 10.0 * log10((eb + 1.0) / (ed + 1.0)); spk += 20.0 * log10((pb + 1.0) / (pd + 1.0)); n++;
                (void)p;
            }
            if (n && (sdb / n > -3.0 || spk / n > 0.0)) {
                okb = 0;
                printf("  bass over the drums: dial %d %s rms %+.1f dB peak %+.1f dB\n", (int)(g * 21u % 256u) - 128, GENRE[gs.gi].name, sdb / n, spk / n);
            }
        }
        bad += check("ALIEN WRITE: the bass under the drums (RMS 3 dB under, the peak not over), 12 songs", okb);
    }
    bad += check("ALIEN WRITE: eight dials' songs as recorded, byte for byte", mid_ok);
    printf(bad ? "gen-mix: %d FAILED\n" : "gen-mix: all ok\n", bad);
    return bad != 0;
}
