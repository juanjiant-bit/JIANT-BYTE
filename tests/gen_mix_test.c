/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Juan Ignacio Antonucci (Juan Jiant) */
/* GEN's pieces as recorded and its mix (was gen_radio_test.c: GEN 4's RADIO and MOOD, retired with EXPLORE): RANDOM's
 * and HOUSE's pieces byte for byte as recorded (GEN_MID=1 prints them); every genre's bass under its drums; the DJ FILTER
 * a resource */
#define UI_TEST_NO_MAIN 1
#include "ui_test.c"

static uint32_t mid_hash(uint32_t md)                   /* 8 seeds of RANDOM (1) or HOUSE (2), every value made */
{
    uint32_t h = 2166136261u, hs = 0, r, i, k;
    for (r = 1; r <= NGENRE; r++) if (str_eq(GENRE[r - 1u].name, "HOUSE")) hs = r;
    for (r = 0; r < 8u; r++) {
        gp.genre = (uint8_t)(md == 1u ? 0u : hs);
        gp.form = 0; gp.seed = (uint16_t)(100u + r * 37u);
        gen_make();
        for (k = 0; k < NTRK; k++) {
            int16_t fb = trk[k].p[P_E2];
            if (trk[k].eng_req == ENGI_DRUM)              /* (FEEDBK: the kit's TONE, dw_ktone, what GEN set as WAVE before;
                                                         * its FEEDBK 0: hashed as the WAVE it was, every piece as recorded) */
                trk[k].p[P_E2] = (int16_t)(dw_ktone + 64 + fb);
            h = (h ^ trk[k].eng_req ^ (uint32_t)trk[k].preset << 8) * 16777619u;
            for (i = 0; i < sizeof trk[k].p + sizeof trk[k].step; i++)
                if (k != gs.trk_of[RL_BASS] || i / sizeof trk[k].p[0] != P_LEVEL)   /* (the bass's LEVEL the owner's "WAVE
                                                         * basses far too loud" moved: every other value as it was) */
                    h = (h ^ (i < sizeof trk[k].p ? ((const uint8_t *)trk[k].p)[i] : ((const uint8_t *)trk[k].step)[i - sizeof trk[k].p])) * 16777619u;
            trk[k].p[P_E2] = fb;
        }
        for (i = 0; i < sizeof song.g; i++) h = (h ^ ((const uint8_t *)song.g)[i]) * 16777619u;
        for (i = 0; i < sizeof dx_kit; i++) h = (h ^ ((const uint8_t *)dx_kit)[i]) * 16777619u;
    }
    return h;
}
int main(void)
{
    int bad = 0, ok, mid_ok = 1;
    uint32_t md;
    ui_power_on();
    {   /* the pieces of the generator as recorded, byte for byte (RANDOM's and HOUSE's; MOOD, retired, was a setting
         * whose 0 made them: they stay so); a change to the generator records them again (GEN_MID=1) */
        static const uint32_t MID[3] = {0, 0xe7e003feu, 0xfda11835u};   /* (v1.2b2 recorded again, intended:
                                                         * DRUM-X's formula lanes' modifiers retired, no more hashed; without
                                                         * them the pieces of before hash the same; was 0x064536cd
                                                         * 0xba68c751) (v1.2b1 recorded again, intended: GEN's retired genres
                                                         * out of RANDOM's draw; HOUSE as it was; was 0x03d8a853) (v1.1b9
                                                         * recorded again, intended: HIVE a pad or texture in about one song of
                                                         * four, gen.c gen_sound; was 0x4933a57b 0xc33b4962) (fmgen45 recorded
                                                         * again, intended: JIANT FM V10.8.41 .. 46's JAZZ, rows, envelopes,
                                                         * LFOs, the parts' filter types; was 0x6323ccaa 0x38b9eff5)
                                                         * (partstate, the owner: the kits shorter and less driven, WAVE
                                                         * quieter, the DJ FILTER rarer; the bass's LEVEL aside as ever) */
        for (md = 1; md < 3u; md++) {
            uint32_t h = mid_hash(md);
            if (getenv("GEN_MID")) printf("  MID[%u] 0x%08xu\n", md, h);
            mid_ok &= h == MID[md];
        }
        ui_power_on();
    }
    {   /* (the owner: "WAVE basses far too loud") every genre's bass under its drums (their stems over 2 bars, 4 seeds:
         * the bass's RMS 3 dB under at least, its peak not over the drums') */
        uint32_t g, r, okb = 1;
        for (g = 0; g < NGENRE; g++) {
            double sdb = 0, spk = 0;
            uint32_t n = 0;
            for (r = 0; r < 4u; r++) {
                uint32_t b, nb, i, p, bs, dr;
                double eb = 0, ed = 0, pb = 0, pd = 0;
                gp.genre = (uint8_t)(g + 1u);
                gp.form = 0; gp.seed = (uint16_t)(300u + r * 71u);
                gen_make();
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
                sdb += 10.0 * log10((eb + 1.0) / (ed + 1.0)); spk += 20.0 * log10((pb + 1.0) / (pd + 1.0)); n++;
                (void)p;
            }
            if (n && (sdb / n > -3.0 || spk / n > 0.0)) {
                okb = 0;
                printf("  bass over the drums: %s rms %+.1f dB peak %+.1f dB\n", GENRE[g].name, sdb / n, spk / n);
            }
        }
        bad += check("GEN: every genre's bass under its drums (RMS 3 dB under, the peak not over)", okb);
    }
    {   /* (the owner: the DJ FILTER constant and long, "it kills the mood") 24 SONG pieces of RANDOM: a third at most
         * with a DJ FILTER record, each one short (a bar: its records within 16 steps) and small (under a third of its
         * range) */
        uint32_t r, s, i, with = 0, okl = 1;
        {
            for (r = 0; r < 24u; r++) {
                uint32_t any = 0;
                gp.genre = 0; gp.form = 2; gp.seed = (uint16_t)(500u + r * 41u);
                gen_make();
                for (s = 0; s < 4u; s++) {
                    uint32_t lo = NSTEP, hi = 0;
                    if (!proj_import(&proj_scratch, &proj_slot[s], sizeof(project_store_t))) continue;
                    for (i = 0; i < proj_scratch.motion.count && i < MOTION_MAX; i++) {
                        const motion_event_t *ev = &proj_scratch.motion.event[i];
                        if (MOTION_ID(ev) != MOT_DJF) continue;
                        any = 1;
                        if (MOTION_STEP(ev) < lo) lo = MOTION_STEP(ev);
                        if (MOTION_STEP(ev) > hi) hi = MOTION_STEP(ev);
                        okl &= MOTION_VAL(ev) > -22 && MOTION_VAL(ev) < 22 * 1 + 4;
                    }
                    okl &= lo == NSTEP || hi - lo < 16u;
                }
                with += any;
            }
        }
        gp.form = 0;
        printf("  DJ FILTER: %u of 24 songs\n", with);
        bad += check("GEN: the DJ FILTER a resource: a third of the pieces at most, one short small sweep",
                     with <= 8u && okl);
    }
    bad += check("GEN: RANDOM's and HOUSE's pieces as recorded (partstate), the bass's level aside, byte for byte", mid_ok);
    printf(bad ? "gen-mix: %d FAILED\n" : "gen-mix: all ok\n", bad);
    return bad != 0;
}
