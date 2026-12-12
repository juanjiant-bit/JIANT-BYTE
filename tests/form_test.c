/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Juan Ignacio Antonucci (Juan Jiant) */
/* DRONE CLAY (BYTE: FORM's composer as a track's sequencer, eng_form.c clay.c): its drone sounds low on the track's
 * voice, held or struck at RATE; a modulator moves its DEST (the sound differs); a NOTE gesture plays real notes; OFF
 * silent; the pages' knobs; the settings stored and read back; a FORM part of an older project loads as WAVE with its
 * modulators in DRONE CLAY. Then the power-on check kept from FORM's test */
#define UI_TEST_NO_MAIN 1
#include "ui_test.c"
static int ft_bad;
#define OK(c, ...) do { int ok_ = (c); printf("form: "); printf(__VA_ARGS__); printf("%*s%s\n", 4, "", ok_ ? "ok" : "FAIL"); ft_bad += !ok_; } while (0)
#define NS (FS * 3u)
static double ya[NS], yb[NS];
static void setup(void)
{
    ui_power_on(); song.sel = 0; select_engine(ENGI_WAVE); frame();
    for (unsigned k = 1; k < NTRK; k++) trk[k].p[P_MUTE] = 1;
    clay_defaults(clay[0]); song.master_q12 = 4096; frames(8);
}
static unsigned others, strikes; static int vmax;
static void play(double *y)
{
    int32_t b[CTL * 2];
    unsigned n = 0, prev = 0;
    others = strikes = 0; vmax = 0;
    transport_req = 1;
    while (n < NS) {
        mix_block(b, CTL);
        for (unsigned i = 0; i < CTL && n < NS; i++) y[n++] = (b[2 * i] + b[2 * i + 1]) / 65536.0;
        for (unsigned v = 0; v < NVOICE; v++) {
            const voice_t *vv = &trk[0].v[v];
            if (vv->active && vv->gate && vv->note != clay_dn[0]) others++;
        }
        if (clay_vk(0, 0) > vmax) vmax = clay_vk(0, 0);
        if (clay_lr[0] != prev) strikes++;
        prev = clay_lr[0];
    }
    transport_req = 2; for (unsigned j = 0; j < FS / 4u / CTL; j++) mix_block(b, CTL);
}
static double rms(const double *y) { double e = 0; for (unsigned i = 0; i < NS; i++) e += y[i] * y[i]; return sqrt(e / NS); }
static double dlt(const double *a, const double *b) { double d = 0, e = 0; for (unsigned i = 0; i < NS; i++) d += (a[i] - b[i]) * (a[i] - b[i]), e += a[i] * a[i]; return sqrt(d / (e + 1e-12)); }
static void mods_off(void) { for (unsigned m = 0; m < 4u; m++) clay[0][CL_MF(m, 3u)] = 0; }
/* (v1.2) the gestures alive on MOD m: a key's (key 1), the line's or a euclid's (key 0), any (2) */
static unsigned g_alive(unsigned m, int key)
{
    unsigned n = 0;
    for (unsigned g = 0; g < FORM_G; g++)
        n += (form_st[0].g[g].fl & 8u) && form_st[0].g[g].mod == m && (key == 2 || (form_st[0].g[g].key != 0) == key);
    return n;
}
static unsigned key_notes(void)                         /* the track's notes sounding besides the drone */
{
    unsigned n = 0;
    for (unsigned v = 0; v < NVOICE; v++) n += trk[0].v[v].active && trk[0].v[v].gate && trk[0].v[v].note != clay_dn[0];
    return n;
}
static void blocks(unsigned n) { int32_t b[CTL * 2]; while (n--) mix_block(b, CTL); }
int main(int argc, char **argv)
{
    (void)argv; if (argc > 1) return 0;
    {   /* the drone: low, on the ROOT, held */
        setup(); mods_off(); trk[0].p[P_ROOT] = 2; play(ya);
        OK(clay_dn[0] == 0 && rms(ya) > 0.005, "the drone sounds (rms %.3f), held while playing, its note let go at STOP", rms(ya));
        setup(); mods_off(); trk[0].p[P_ROOT] = 2;
        int32_t b[CTL * 2]; transport_req = 1; for (unsigned j = 0; j < 200u; j++) mix_block(b, CTL);
        OK(clay_dn[0] == 26u, "the drone D1 (%u): C1 on the ROOT, OCT 1", clay_dn[0]);
        transport_req = 2; for (unsigned j = 0; j < 40u; j++) mix_block(b, CTL);
    }
    {   /* RATE: HOLD one strike, 1/4 one a beat */
        setup(); mods_off(); play(ya); unsigned h = strikes;
        setup(); mods_off(); clay[0][CL_RATE] = 5; play(ya);
        OK(h <= 1u && strikes >= 4u, "RATE: HOLD struck %u time(s), 1/4 %u times in 3 s", h, strikes);
    }
    {   /* a modulator moves its DEST: the sound differs */
        setup(); mods_off(); trk[0].p[P_FCUT] = 40; clay[0][CL_MF(0, 0u)] = 2; clay[0][CL_MF(0, 1u)] = 24; clay[0][CL_MF(0, 2u)] = 2;
        clay[0][CL_MF(0, 3u)] = 127; clay[0][CL_MF(0, 4u)] = 40; play(ya);
        setup(); mods_off(); trk[0].p[P_FCUT] = 40; clay[0][CL_MF(0, 0u)] = 0; clay[0][CL_MF(0, 1u)] = 24; clay[0][CL_MF(0, 2u)] = 2;
        clay[0][CL_MF(0, 3u)] = 127; clay[0][CL_MF(0, 4u)] = 40; play(yb);
        OK(dlt(ya, yb) > 0.05, "a modulator on CUTOFF moves the sound (%.3f of it, vmax %d, rms %.4f %.4f)", dlt(ya, yb), vmax, rms(ya), rms(yb));
        setup(); mods_off(); trk[0].p[P_FCUT] = 40; clay[0][CL_MF(0, 0u)] = 12; clay[0][CL_MF(0, 1u)] = 12; clay[0][CL_MF(0, 2u)] = 2;
        clay[0][CL_MF(0, 3u)] = 127; clay[0][CL_MF(0, 4u)] = 40; play(ya);
        OK(dlt(ya, yb) > 0.2, "a modulator on the sound's KNOB 1 moves it (%.3f of it)", dlt(ya, yb));
    }
    {   /* (claydec, the owner: "the decay of the modifiers isn't working") DECAY, the struck gesture's fade: MOD 1 UP on
         * CUTOFF, 1/16, EUCLID 1/4 (a strike each beat); what it adds at the gap's start and its end, DECAY 0 / 50 / 100%:
         * 0 gone, then longer the higher (was: held 0.25 .. 16 of its RATE's steps first, past the next strike from
         * ~25%: 50% and 100% alike, never fading) */
        static const int D[3] = {0, 64, 127}; int ea[3], eb[3]; double sum[3];
        for (unsigned d = 0; d < 3u; d++) {
            setup(); mods_off(); song.g[G_BPM] = 120; memset(form_st[0].g, 0, sizeof form_st[0].g);
            clay[0][CL_MF(0, 0u)] = 2; clay[0][CL_MF(0, 1u)] = 34; clay[0][CL_MF(0, 2u)] = 3; clay[0][CL_MF(0, 3u)] = 127;
            clay[0][CL_MF(0, 4u)] = (int8_t)D[d]; clay[0][CL_MF(0, 5u)] = 2;
            int32_t b[CTL * 2]; unsigned bk = FS / 2u / CTL; sum[d] = 0; ea[d] = eb[d] = 0;
            transport_req = 1;
            for (unsigned j = 0; j < 4u * bk + 2u; j++) {
                mix_block(b, CTL);
                if (j >= 3u * bk + 2u) sum[d] += form_st[0].mv[0];
                if (j == 3u * bk + 2u + bk / 8u) ea[d] = form_st[0].mv[0];
                if (j == 4u * bk) eb[d] = form_st[0].mv[0];
            }
            transport_req = 2; for (unsigned j = 0; j < 40u; j++) mix_block(b, CTL);
        }
        OK(eb[0] == 0 && eb[1] > 32 && eb[2] > eb[1] * 5 / 4 && eb[1] < ea[1] * 4 / 5 && eb[2] < ea[2] && sum[2] > sum[1] * 1.15 && sum[1] > sum[0] * 4,
           "DECAY 0 / 50 / 100%%: the gesture after a strike %d %d %d, by the next %d %d %d (it fades, longer the higher)",
           ea[0], ea[1], ea[2], eb[0], eb[1], eb[2]);
    }
    {   /* a NOTE gesture: real notes on the voice */
        setup(); mods_off(); clay[0][CL_MF(1, 0u)] = 0; clay[0][CL_MF(1, 1u)] = 36; clay[0][CL_MF(1, 2u)] = 2;
        clay[0][CL_MF(1, 3u)] = 110; clay[0][CL_MF(1, 4u)] = 30; play(ya);
        OK(others > 0u, "ARP UP plays notes over the drone (%u blocks of them)", others);
    }
    {   /* OFF: silent */
        setup(); clay[0][CL_ON] = 0; play(ya);
        OK(rms(ya) < 1e-4, "OFF: nothing sounds (rms %.5f)", rms(ya));
    }
    {   /* the pages: SEQ > DRONE CLAY, KNOB 1 ON from blank: its first sound */
        ui_power_on(); go_home(); frame(); memset(clay, 0, sizeof clay);
        int ok = nav_put(SEC_SEQ, "DRONE CLAY") && cur_page()->graph == GR_CLAY;
        turn(EN_K1, 1); frames(2);
        ok &= clay[song.sel][CL_ON] == 1 && clay[song.sel][CL_MF(0, 3u)] != 0;
        int16_t *vp; const param_desc_t *d = clay_desc(TSEL, CL_MF(0, 1u), &vp);
        ok &= d && d->names && !strcmp(desc_nm(d, 0), "KICK");   /* (the owner: the HITS first) */
        OK(ok, "SEQ > DRONE CLAY: ON from blank its first sound, SHAPE's first a HIT (%s)", d && d->names ? desc_nm(d, 0) : "-");
        /* (v1.2, the owner: "it always starts with a beat; it should start clean whenever it's activated") no EUCLID, no
         * line: playing two bars strikes nothing */
        unsigned eus = 0, struck = 0;
        for (unsigned m = 0; m < 4u; m++) eus |= (unsigned)clay[song.sel][CL_MF(m, 2u)] | clay_ln[song.sel][m];
        for (unsigned k = 1; k < NTRK; k++) trk[k].p[P_MUTE] = 1;
        memset(form_st[song.sel].g, 0, sizeof form_st[song.sel].g);
        transport_req = 1;
        while (clk_n < 32u) { blocks(1); struck |= form_lit[song.sel]; for (unsigned g = 0; g < FORM_G; g++) struck |= form_st[song.sel].g[g].fl; }
        transport_req = 2; blocks(40);
        OK(!eus && !struck && clay[song.sel][CL_ON], "CLAY ON starts clean: no EUCLID, no line (%x), nothing struck in two bars (%x)", eus, struck);
    }
    {   /* stored and read back */
        static project_t q, r; static project_store_t st;
        setup(); clay[0][CL_SEED] = 77; clay[0][CL_MF(2, 0u)] = 15; clay[0][CL_PIT] = -19; clay[0][CL_MF(3, 5u)] = 22;
        clay_ln[0][2] = 0x80000011u;
        project_capture(&q);
        int ok = proj_pack(&st, &q) && proj_import(&r, st.raw, (int)sizeof st.raw);
        uint8_t pk[CLAY_NF]; clay_pack(clay[0], pk);
        for (unsigned f = 0; ok && f < CLAY_NF; f++) ok &= r.clay[0][f] == pk[f];
        ok &= r.clay_ln[0][2] == 0x80000011u && !r.clay_ln[0][0] && !r.clay_ln[1][2];
        ok &= !r.clay[1][CL_ON];
        int ck = 0; for (unsigned i = 68; i + 1u < sizeof st.raw; i++) ck |= st.raw[i] == 'C' && st.raw[i + 1u] == 'K';
        OK(ok && ck, "the settings (PITCH -19, a RATE 1/20) and MOD 3's line ('C' 'K') stored and read back");
        clay_ln[0][2] = 0;
    }
    {   /* (v1.2) a project of before: no 'C' 'K' (it loads, no line); its recorded loop ('C' 'R') read into the lines: a
         * MOD 3 gesture at the 1/16 5 a strike on MOD 3's line (its RATE 1/16: step 5), a degree's (3) nothing */
        static project_t q, r; static project_store_t st;
        setup(); memset(clay_ln, 0, sizeof clay_ln); clay[0][CL_MF(2, 5u)] = 2; clay[0][CL_MF(1, 5u)] = 3;
        project_capture(&q);
        int ok = proj_pack(&st, &q), ck = 0;
        for (unsigned i = 68; i + 1u < sizeof st.raw; i++) ck |= st.raw[i] == 'C' && st.raw[i + 1u] == 'K';
        ok &= !ck && proj_import(&r, st.raw, (int)sizeof st.raw) && !proj_any(r.clay_ln, sizeof r.clay_ln, 1u) && r.clay[0][CL_ON];
        OK(ok, "an older project without 'C' 'K' loads: DRONE CLAY's settings, no line");
        unsigned at = 0;
        for (unsigned i = 68; i + 4u + CLAY_NF < PROJC_PFX_OFF && !at; i++)
            if (st.raw[i] == 'C' && st.raw[i + 1u] == 'L' && st.raw[i + 2u] == 0u && st.raw[i + 3u] == CLAY_NF) at = i + 4u + CLAY_NF;
        ok = at != 0u;
        if (ok) {
            uint8_t blk[3u + CLAY_RN] = {'C', 'R', 0};
            blk[3u + 5u] = 8u + 55u * 2u + 13u; blk[3u + 31u] = 3u; blk[3u + 8u] = 8u + 55u * 1u + 2u;
            memmove(st.raw + at + sizeof blk, st.raw + at, PROJC_PFX_OFF - at - sizeof blk);
            memcpy(st.raw + at, blk, sizeof blk);
            uint32_t sum = proj_hash(st.raw, PROJ_STORE_SIZE - 4u); memcpy(st.raw + PROJ_STORE_SIZE - 4u, &sum, 4);
            ok = proj_import(&r, st.raw, (int)sizeof st.raw) && r.clay_ln[0][2] == 1u << 5 && r.clay_ln[0][1] == 1u << 4 && !r.clay_ln[0][0] && !r.clay_ln[0][3];
        }
        OK(ok, "an older recorded loop ('C' 'R') read into the lines: MOD 3 %x, MOD 2 at 1/8 %x", r.clay_ln[0][2], r.clay_ln[0][1]);
    }
    {   /* a FORM part of an older project: WAVE (v1.1b12: its modulators no longer in DRONE CLAY) */
        static project_t q, r; static project_store_t st;
        setup(); memset(clay, 0, sizeof clay);
        project_capture(&q); q.t[0].engine = ENGI_FORM;
        q.t[0].p[FORM_MF[0][0]] = (int16_t)FORM_DS(FD_PITCH, S_KICK); q.t[0].p[FORM_MF[0][1]] = (int16_t)FORM_EUV(2, 0);
        q.t[0].p[FORM_MF[0][2]] = 110; q.t[0].p[FORM_MF[0][3]] = 9;
        int ok = proj_pack(&st, &q) && proj_import(&r, st.raw, (int)sizeof st.raw) && !project_restore_runtime(&r);
        ok &= trk[0].eng_req == ENGI_WAVE;             /* (v1.1b12 flash diet: its modulators no longer into DRONE CLAY) */
        OK(ok, "a FORM part loads as WAVE (%u)", trk[0].eng_req);
    }
    {   /* the resolutions: straight, dotted, triplets, polyrhythms on the bar's grid (clay_step) */
        static const unsigned R[] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 11, 16, 19, 22};
        static const unsigned N[] = {256, 128, 64, 32, 16, 8, 4, 2, 1, 24, 48, 20, 28};   /* (steps in 4 bars) */
        int ok = 1;
        for (unsigned i = 0; i < sizeof R / sizeof R[0]; i++) {
            unsigned cnt = 0, last = ~0u;
            for (uint32_t e = 0; e < 4u * 262144u; e += 512u) { uint32_t s1 = clay_step(e, R[i]); cnt += s1 != last; last = s1; }
            ok &= cnt == N[i] && clay_step(0, R[i]) == 0 && clay_step(262144u, R[i]) == (CLAY_RES[R[i]].num > CLAY_RES[R[i]].den ? CLAY_RES[R[i]].spb : R[i] == 6u);
            if (cnt != N[i]) printf("  %s: %u steps in 4 bars, not %u\n", str_nth(CLAY_RESS, R[i] + 1), cnt, N[i]);
        }
        OK(ok && !strcmp(str_nth(CLAY_RESS, 1), "1/64") && !strcmp(str_nth(CLAY_RESS, 9), "4BAR"), "the resolutions: 1/64 .. 4 BAR, dotted, triplets, 1/5 .. on the bar's first step");
    }
    {   /* each modulator its own RATE, the drone's RATE not theirs */
        unsigned st[2][2];
        for (unsigned v = 0; v < 2u; v++) {
            setup(); mods_off(); clay[0][CL_RATE] = v ? 3 : 5;   /* (the drone: 1/16, 1/4) */
            clay[0][CL_MF(0, 2u)] = 2; clay[0][CL_MF(0, 5u)] = 1; clay[0][CL_MF(1, 2u)] = 2; clay[0][CL_MF(1, 5u)] = 4;
            int32_t b[CTL * 2]; int32_t l0 = -9, l1 = -9; st[v][0] = st[v][1] = 0;
            transport_req = 1; mix_block(b, CTL);
            while (clk_n < 32u) { mix_block(b, CTL); st[v][0] += form_st[0].lastm[0] != l0; st[v][1] += form_st[0].lastm[1] != l1; l0 = form_st[0].lastm[0]; l1 = form_st[0].lastm[1]; }
            transport_req = 2; for (unsigned j = 0; j < 40u; j++) mix_block(b, CTL);
        }
        OK(st[0][0] >= 63u && st[0][0] <= 65u && st[0][1] >= 7u && st[0][1] <= 9u && st[0][0] == st[1][0] && st[0][1] == st[1][1],
           "MOD 1 at 1/32 %u steps, MOD 2 at 1/4 %u in two bars, whatever the drone's RATE (%u %u)", st[0][0], st[0][1], st[1][0], st[1][1]);
    }
    {   /* PITCH: the drone up and down */
        int32_t b[CTL * 2]; unsigned up, dn;
        setup(); mods_off(); trk[0].p[P_ROOT] = 0; clay[0][CL_PIT] = 12; transport_req = 1; for (unsigned j = 0; j < 100u; j++) mix_block(b, CTL); up = clay_dn[0];
        transport_req = 2; for (unsigned j = 0; j < 40u; j++) mix_block(b, CTL);
        setup(); mods_off(); trk[0].p[P_ROOT] = 0; clay[0][CL_OCT] = 3; clay[0][CL_PIT] = -24; transport_req = 1; for (unsigned j = 0; j < 100u; j++) mix_block(b, CTL); dn = clay_dn[0];
        transport_req = 2; for (unsigned j = 0; j < 40u; j++) mix_block(b, CTL);
        OK(up == 36u && dn == 24u, "PITCH +12: the drone C2 (%u); C3 at -24: C1 (%u)", up, dn);
    }
    {   /* a HIT on any engine: the drone ducked between, the hit loud; a kick low, a hat bright */
        static const uint32_t ENG[2] = {ENGI_WAVE, ENGI_LOFI};
        static const char *const EN[2] = {"WAVE", "MATH"};
        for (unsigned e = 0; e < 2u; e++) {
            double zc[2] = {0, 0}, gate = 0;
            for (unsigned h = 0; h < 2u; h++) {
                ui_power_on(); song.sel = 0; select_engine(ENG[e]); frame();
                for (unsigned k = 1; k < NTRK; k++) trk[k].p[P_MUTE] = 1;
                clay_defaults(clay[0]); song.master_q12 = 4096; song.g[G_BPM] = 120; frames(8);
                mods_off(); clay[0][CL_MF(0, 1u)] = h ? 2 : 0; clay[0][CL_MF(0, 0u)] = 0; clay[0][CL_MF(0, 2u)] = 3;
                clay[0][CL_MF(0, 3u)] = 120; clay[0][CL_MF(0, 5u)] = 2; play(ya);
                unsigned beat = FS / 2u, nb = 0; double on = 0, off = 0; unsigned zcn = 0;
                for (unsigned i = beat; i + beat <= NS; i += beat, nb++) {
                    for (unsigned j = 0; j < FS / 40u; j++) on += ya[i + j] * ya[i + j];
                    for (unsigned j = beat - FS / 20u; j < beat - FS / 40u; j++) off += ya[i + j] * ya[i + j];
                    for (unsigned j = 1; j < FS / 40u; j++) zcn += (ya[i + j] >= 0) != (ya[i + j - 1] >= 0);
                }
                zc[h] = (double)zcn / nb;
                if (!h) gate = sqrt(on / (off + 1e-12));
            }
            OK(gate > 3.0 && zc[1] > zc[0] * 2.0, "%s: a KICK on the beat (%.1f x louder than between), a HAT brighter (%.0f against the kick's %.0f crossings)", EN[e], gate, zc[1], zc[0]);
        }
    }
    {   /* a HIT on a DRUM track: the kit's own pad */
        ui_power_on(); song.sel = 0; select_engine(ENGI_DRUM); frame();
        for (unsigned k = 1; k < NTRK; k++) trk[k].p[P_MUTE] = 1;
        clay_defaults(clay[0]); song.master_q12 = 4096; frames(8);
        mods_off(); clay[0][CL_MF(0, 1u)] = 1; clay[0][CL_MF(0, 2u)] = 3; clay[0][CL_MF(0, 3u)] = 120;
        int32_t b[CTL * 2]; unsigned sn = 0, drone = 0;
        transport_req = 1;
        for (unsigned j = 0; j < 3000u; j++) { mix_block(b, CTL); for (unsigned v = 0; v < NVOICE; v++) sn += trk[0].v[v].active && trk[0].v[v].note == 38u; drone |= clay_dn[0]; }
        transport_req = 2; for (unsigned j = 0; j < 40u; j++) mix_block(b, CTL);
        OK(sn > 0u && drone == 36u, "DRUM-W: a SNARE plays the kit's snare (%u blocks), the drone its kick (%u)", sn, drone);
    }
    {   /* FM's seven differ (each a ratio of its step) */
        int vv[3][64];
        for (unsigned f = 0; f < 3u; f++) {
            setup(); mods_off(); clay[0][CL_MF(0, 1u)] = (int16_t)(48 + f * 3); clay[0][CL_MF(0, 2u)] = 6; clay[0][CL_MF(0, 3u)] = 127; clay[0][CL_MF(0, 5u)] = 4;
            int32_t b[CTL * 2]; transport_req = 1;
            for (unsigned j = 0; j < 64u * 8u; j++) { mix_block(b, CTL); if (!(j & 7u)) vv[f][j / 8u] = clay_vk(0, 0); }
            transport_req = 2; for (unsigned j = 0; j < 40u; j++) mix_block(b, CTL);
        }
        double d01 = 0, d02 = 0; for (unsigned i = 0; i < 64u; i++) d01 += fabs((double)vv[0][i] - vv[1][i]), d02 += fabs((double)vv[0][i] - vv[2][i]);
        OK(d01 > 64 * 3000.0 && d02 > 64 * 3000.0, "FM x1/2, x2, x7 move DEST each its own way (%.0f %.0f)", d01 / 64, d02 / 64);
    }
    {   /* (v1.2, JIANT FM V10.8.79's) KEYS ON: a key plays its note as any key and strikes the MOD the pages chose (its
         * SHAPE, the key's velocity); OCT the octave; the card names it; MOD scrolled on the page */
        setup(); mods_off(); song.octave = 0; clay_km[0] = 2; clay[0][CL_MF(2, 1u)] = 26; clay[0][CL_MF(2, 3u)] = 100;
        unsigned w = white(2); char ta[24], tb[40];
        transport_req = 1; blocks(40); memset(form_st[0].g, 0, sizeof form_st[0].g);
        key_down(w); blocks(2);
        unsigned g0 = 0, vel = 0;
        for (unsigned g = 0; g < FORM_G; g++) if (form_st[0].g[g].fl & 8u) { g0 |= 1u << form_st[0].g[g].mod; if (form_st[0].g[g].sh == clay_sh(26)) vel = form_st[0].g[g].vel; }
        unsigned notes = key_notes();
        int ok = g0 == 4u && vel > 0u && notes >= 1u && clay_card_text(ta, tb) && !strncmp(ta, str_nth(FORM_SHAPE, clay_sh(26)), strlen(str_nth(FORM_SHAPE, clay_sh(26)))) && strstr(ta, "M3");
        key_up(w); blocks(2);
        ok &= !key_notes();
        uint32_t n0 = kb_map(TSEL, w); song.octave = 1; ok &= kb_map(TSEL, w) == n0 + 12u; song.octave = 0;
        transport_req = 2; blocks(40); clay_km[0] = 0;
        OK(ok, "KEYS ON: a key plays its note (%u) and strikes MOD 3's SHAPE (mods %x, vel %u), the card '%s'; OCT the octave", notes, g0, vel, ta);
        int ok2 = 1;
        ui_power_on(); go_home(); frame(); clay_defaults(clay[song.sel]);
        ok = ok2 && nav_put(SEC_SEQ, "CLAY MOD") && cur_page()->graph == GR_CLAY;
        turn(EN_K1, 1); frames(2); turn(EN_K1, 1); frames(2);
        int16_t was = clay[song.sel][CL_MF(2, 3u)], was0 = clay[song.sel][CL_MF(0, 3u)];
        turn(EN_K4, -3); frames(2);
        ok &= clay_km[song.sel] == 2 && clay[song.sel][CL_MF(2, 3u)] < was && clay[song.sel][CL_MF(0, 3u)] == was0;
        OK(ok, "CLAY MOD: KNOB 1 scrolls to MOD 3 (%d), KNOB 4 its AMOUNT (%d -> %d)", clay_km[song.sel], was, clay[song.sel][CL_MF(2, 3u)]);
    }
    {   /* (FM V10.8.30's) every AMOUNT 0, the EUCLIDs on, RATE HOLD, a plucked voice: the drone clean, one note-on in
         * four bars (no HIT re-strikes it) */
        setup(); mods_off(); trk[0].p[P_SUS] = 20;
        for (unsigned m = 0; m < 4u; m++) clay[0][CL_MF(m, 2u)] = 3;
        int32_t b[CTL * 2]; unsigned ons = 0;
        transport_req = 1;
        for (unsigned j = 0; j < 8u * FS / CTL; j++) {   /* (8 s: four bars at 120; the voices started: the only track's) */
            uint32_t a = vage; mix_block(b, CTL); ons += vage != a;
        }
        transport_req = 2; for (unsigned j = 0; j < 40u; j++) mix_block(b, CTL);
        OK(ons == 1u, "AMOUNT 0 everywhere, EUCLIDs on, HOLD: the drone struck %u time(s) in four bars", ons);
    }
    {   /* KEYS (CLAY TIME, RUN's bit 1 as JIANT FM): ON the keys CLAY's gestures, OFF notes while the drone sounds, no
         * gesture; its knob, RUN's kept */
        int ok = 1; unsigned w = white(2);
        setup(); mods_off(); song.octave = 0; memset(form_st[0].g, 0, sizeof form_st[0].g);
        int32_t b[CTL * 2]; transport_req = 1; for (unsigned j = 0; j < 40u; j++) mix_block(b, CTL);
        clay[0][CL_RUN] |= 2;
        key_down(w); mix_block(b, CTL); mix_block(b, CTL);
        unsigned alive = 0, notes = 0;
        for (unsigned g = 0; g < FORM_G; g++) alive |= form_st[0].g[g].fl & 8u;
        for (unsigned v = 0; v < NVOICE; v++) notes += trk[0].v[v].active && trk[0].v[v].gate && trk[0].v[v].note != clay_dn[0];
        key_up(w); mix_block(b, CTL);
        unsigned held = 0; for (unsigned v = 0; v < NVOICE; v++) held += trk[0].v[v].active && trk[0].v[v].gate && trk[0].v[v].note != clay_dn[0];
        ok &= !alive && notes >= 1u && !held && clay_dn[0];
        clay[0][CL_RUN] &= ~2;
        key_down(w); mix_block(b, CTL);
        unsigned alive2 = 0; for (unsigned g = 0; g < FORM_G; g++) alive2 |= form_st[0].g[g].fl & 8u;
        key_up(w); mix_block(b, CTL);
        ok &= alive2 != 0u;
        transport_req = 2; for (unsigned j = 0; j < 40u; j++) mix_block(b, CTL);
        ui_power_on(); go_home(); frame(); clay_defaults(clay[song.sel]); clay[song.sel][CL_RUN] = 1;
        ok &= nav_put(SEC_SEQ, "CLAY TIME") && cur_page()->id[2] == ID_CL0 + CL_KEYS;
        int16_t *vp; const param_desc_t *d = clay_desc(TSEL, CL_KEYS, &vp);
        ok &= d && !strcmp(d->label, "KEYS") && d->names && !strcmp(desc_nm(d, *vp), "ON");
        turn(EN_K3, 1); frames(2);
        ok &= clay[song.sel][CL_RUN] == 3;            /* (KEYS OFF: RUN's bit 1, FREE kept) */
        turn(EN_K1, -1); frames(2);
        ok &= clay[song.sel][CL_RUN] == 2;            /* (RUN SONG: KEYS kept) */
        uint8_t pk[CLAY_NF]; clay_pack(clay[song.sel], pk); ok &= pk[CL_RUN] == 2u;
        clay_defaults(clay[song.sel]);
        OK(ok, "KEYS OFF: a key a note (%u), no gesture (%u), let go (%u); ON: a gesture (%u)", notes, alive, held, alive2);
    }
    {   /* (v1.2) REC: a key's strike set on the MOD's line at its step now; the line plays instead of its EUCLID (1/1:
         * every step), once a round, never twice; EUCLID turned: the line gone, the euclid back */
        setup(); mods_off(); song.octave = 0; memset(clay_ln, 0, sizeof clay_ln); clay_km[0] = 1;
        clay[0][CL_MF(1, 3u)] = 100; clay[0][CL_MF(1, 1u)] = 0; clay[0][CL_MF(1, 2u)] = 2; clay[0][CL_MF(1, 5u)] = 2;   /* (KICK, 1/1, 1/16) */
        unsigned w = white(0); char ta[24], tb[40];
        transport_req = 1; blocks(2);
        while (clk_n < 5u) blocks(1);
        song.rec = 1u;
        int rok = rec_on(&trk[0]);
        unsigned s0 = (unsigned)form_st[0].lastm[1] & 31u;
        key_down(w); key_up(w);
        song.rec = 0;
        uint32_t ln = clay_ln[0][1];
        int card = clay_card_text(ta, tb) && !strncmp(tb, "REC: ", 5) && strstr(ta, "M2");
        unsigned hits = 0, dbl = 0, c0 = clk_n;
        while (clk_n < c0 + 64u) {                      /* (two rounds of its 32 steps) */
            int16_t l = form_st[0].lastm[1]; unsigned a0 = g_alive(1, 0); uint32_t t0s[FORM_G];
            for (unsigned g = 0; g < FORM_G; g++) t0s[g] = form_st[0].g[g].t0;
            blocks(1);
            if (form_st[0].lastm[1] != l) {
                unsigned nw = 0;
                for (unsigned g = 0; g < FORM_G; g++) nw += (form_st[0].g[g].fl & 8u) && !form_st[0].g[g].key && form_st[0].g[g].mod == 1u && form_st[0].g[g].t0 != t0s[g];
                hits += nw; dbl += nw > 1u; (void)a0;
            }
        }
        OK(rok && ln == 1u << s0 && card && hits == 2u && !dbl, "REC: the key set MOD 2's line at step %u (%x), the card says so; the line struck %u times in two rounds (its EUCLID 1/1 not heard)", s0, ln, hits);
        clay_put(0, CL_MF(1, 2u), 2, 3);
        OK(!clay_ln[0][1] && clay[0][CL_MF(1, 2u)] == 3, "EUCLID turned: MOD 2's line erased (%x), its EUCLID back", clay_ln[0][1]);
        transport_req = 2; blocks(40);
    }
    {   /* (v1.2) not recording: a key strikes, no line; KEYS OFF: no strike */
        setup(); mods_off(); memset(clay_ln, 0, sizeof clay_ln); clay_km[0] = 0;
        transport_req = 1; blocks(200);
        unsigned w = white(1);
        key_down(w); key_up(w);
        int ok = !proj_any(clay_ln, sizeof clay_ln, 1u) && g_alive(0, 1);
        transport_req = 2; blocks(40);
        OK(ok, "playing, not recording: the key strikes, no line written");
    }
    {   /* (v1.2) FUNC KEYS and DRONE CLAY: on a FUNC or DRUM-F part the keys are FUNC's, never CLAY's strikes (its EUCLIDs
         * play on); on a WAVE part CLAY's */
        static const uint32_t E[2] = {ENGI_FUNC, ENGI_DRUMF};
        int ok = 1;
        for (unsigned e = 0; e < 2u; e++) {
            ui_power_on(); song.sel = 0; select_engine(E[e]); frame();
            for (unsigned k = 1; k < NTRK; k++) trk[k].p[P_MUTE] = 1;
            clay_defaults(clay[0]); clay[0][CL_ON] = 1; clay[0][CL_MF(0, 2u)] = 2; frames(4);
            transport_req = 1; blocks(200);
            song.rec = 1u;
            memset(form_st[0].g, 0, sizeof form_st[0].g);
            unsigned w = white(2);
            key_down(w); blocks(1); key_up(w);
            song.rec = 0;
            ok &= !g_alive(0, 1) && !proj_any(clay_ln, sizeof clay_ln, 1u) && !clay_keys(TSEL);
            blocks(200);
            ok &= g_alive(0, 0) != 0u;              /* (its EUCLID: 1/1) */
            transport_req = 2; blocks(40);
        }
        OK(ok, "FUNC and DRUM-F parts: the keys FUNC KEYS, no CLAY strike, no line; CLAY's EUCLID plays on");
    }
    /* (v1.1b12 flash diet) a first DRONE CLAY's block ('C' 'Y') is skipped, no longer converted: its check gone */
    {   /* (BYTE 0.17, the owner: "start at zero") power-on with RESTORE LAST OFF: a new project, not song 1's rows */
        ui_power_on(); chain_config.row[0].slot = 2; chain_config.count = 3; proj_cur = 0; ui_prefs &= (uint8_t)~PREF_RESTORE_ON;
        song_boot_blank();
        chain_config_t empty; chain_defaults(&empty);
        OK(song_draft && proj_cur == PROJ_NO_SLOT && !memcmp(&chain_config, &empty, sizeof empty), "POWER-ON: a new project (draft), the saved songs untouched");
        song_draft = 0;
    }
    {
        static project_t saved, restored;
        static project_store_t packed;
        char title[24], detail[40];
        setup();
        track_defaults_steps(TSEL);
        clay[0][CL_RUN] = 1;
        clay_ln[0][3] = 9;
        song.octave = 0;
        clay_km[0] = 0;
        clay_kb(0u, TSEL, 1);
        OK(clay_card_text(title, detail) && !strncmp(title, "KICK", 4), "a key's card names its MOD's shape");
        clay_tick(CTL);
        rec_clear();
        clay_tick(CTL);
        frame();
        int clean = !clay_has_pattern(0) && !clay_dn[0] && !clay_nn[0] && !form_lit[0] && !clay_ke.kind && !proj_any(clay_ln, sizeof clay_ln, 1u);
        for (uint32_t i = 0; i < FORM_G; i++) clean &= !form_st[0].g[i].fl;
        OK(clean, "CLEAR empties a Clay-only track including its lines and live gestures");
        project_capture(&saved);
        clean &= proj_pack(&packed, &saved) && proj_unpack_c(&restored, packed.raw);
        clay_unpack(restored.clay[0], clay[0]);
        memcpy(clay_ln[0], restored.clay_ln[0], sizeof clay_ln[0]);
        clay_put(0, CL_ON, 0, 1);
        for (uint32_t m = 0; m < 4; m++)            /* (v1.2: re-enabled, its clean first sound: no EUCLID, no line) */
            clean &= !clay[0][CL_MF(m, 2)] && !clay_ln[0][m];
        OK(clean, "CLEAR stays clean after save, reload and re-enable (no EUCLID, no line)");
    }
    {   /* (the owner's QUANT WHITE fix, as JIANT FM V10.8.79's) CLAY's KEYS on: a black key let through to key_on, the
         * MOD struck; KEYS OFF: silent, nothing */
        setup(); mods_off(); clay_km[0] = 3;
        TSEL->p[P_QUANT] = QN_WHITE;
        unsigned k = 1;                                 /* (F#3) */
        memset(form_st[0].g, 0, sizeof form_st[0].g);
        int ok = kb_map(TSEL, k) != KB_SILENT;
        key_down(k); blocks(3);
        ok &= g_alive(3, 1) != 0u;
        key_up(k); blocks(1);
        clay[0][CL_RUN] |= 2;
        ok &= kb_map(TSEL, k) == KB_SILENT;
        memset(form_st[0].g, 0, sizeof form_st[0].g);
        key_down(k); blocks(1); key_up(k);
        ok &= !g_alive(3, 1);
        OK(ok, "QUANT WHITE: CLAY's KEYS let a black key through (the MOD struck); KEYS OFF it is silent");
    }
    {   /* (v1.9.2, JIANT FM V10.9.15) CLAY's KEYS on: D4 OCT- a punch-in on the CLAY track alone while held, no note;
         * let go, gone; KEYS OFF the key plays its note */
        setup(); mods_off();
        unsigned k, o = 1, okd;
        for (k = 0; k < 27u && (key_black(k) || perf_key(k) != PF_OCTD); k++) {}
        trk[o].p[P_MUTE] = 0;
        key_down(k); blocks(4);
        okd = k < 27u && (kb_layer >> k & 1u) && kb_note[k] == KB_SILENT && trk[0].pfx_pit == -192 && trk[o].pfx_pit == 0 &&
              !(perf_held & PF_BIT(PF_OCTD)) && !key_notes();
        key_up(k); blocks(4);
        okd &= trk[0].pfx_pit == 0 && !(kb_layer >> k & 1u) && !pfx_ck && !pfx_any;
        clay[0][CL_RUN] |= 2;
        key_down(k); blocks(4);
        okd &= kb_note[k] != KB_SILENT && !(kb_layer >> k & 1u) && trk[0].pfx_pit == 0 && key_notes();
        key_up(k); blocks(4);
        OK(okd, "CLAY's KEYS: D4 OCT- a punch-in on the CLAY track alone while held, gone let go; KEYS OFF a note");
    }
    printf("form: %s\n", ft_bad ? "FAIL" : "all ok");
    return ft_bad != 0;
}
