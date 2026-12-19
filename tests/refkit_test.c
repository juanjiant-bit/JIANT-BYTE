/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Juan Ignacio Antonucci (Juan Jiant) */
/* (v1.8.1) DRUM-W's REF KIT (drumx_voice.c dw_ref, alien_smp.c xa_pad): each pad one of the RADIO's drum voices.
 *   - each of the ten voices at TUNE DECAY COLOR 64 is the radio's own, played alone, bit for bit (the radio's song
 *     rendered from that role's hit, as written: xa_play; the pad through dx_run_fx), over the hit up to the radio's next;
 *   - TUNE, DECAY, COLOR each move it, and back at 64 the same again; a hit ends (its voice let go); a choke fades it;
 *   - the kit loads REF on its pads; a pad's stored TABLE A of before (0 .. 23) stays as it was (dw_sane);
 *   - (render modes) refkit_test ab DIR | oneshots DIR | groove FILE [SECONDS]: raw 44.1 kHz 16-bit (mono; the
 *     groove stereo)
 *   cc -std=gnu99 -O2 -w -Ibuild/gen -Ifirmware/src -Itests tests/refkit_test.c -lm -o build/refkit */
#define UI_TEST_NO_MAIN 1
#ifndef XA_DBG
#define XA_DBG 1
#endif
#include <stdint.h>
#include "ui_test.c"
#include <math.h>

static int bad;
static void main_loop_poll(void) { math_poll(); dw_poll(); }
static void rk_ok(int ok, const char *what) { printf("refkit: %-100s %s\n", what, ok ? "ok" : "FAIL"); bad += !ok; }
#define RK_N (FS * 2u)                                   /* (2 s each) */
static int32_t ra[RK_N], pa[RK_N];
/* the radio's hit of voice id: its song, its role, the place of the role's first hit, the 16ths to its next */
static const uint32_t RK_T[10][2] = {{0, 4}, {16384, 8}, {4096, 1}, {8192, 1}, {0, 4}, {16384, 8}, {0, 1}, {0, 4}, {16384, 8}, {8192, 2}};
static uint32_t radio(uint32_t id, int32_t *o, uint32_t n)   /* the radio alone on the role: samples to its next hit */
{
    static xa_in_t s;
    uint32_t pd = XA_PAD[id], g = pd >> 6, k = pd >> 4 & 3u, got = 0, rt;
    memset(&s, 0, sizeof s);
    s.gen = (uint8_t)g; s.ratio = 65536; s.bpm = XA_SONGS[g].bpm; s.t = RK_T[id][0]; s.vg[k] = 32767;
    xa_dbg = 1024u | 2048u;                              /* (as written: no play's variety, no station's timbre) */
    rt = xa_rate(s.bpm, 65536);
    while (got < n) {
        uint32_t m = n - got < CTL ? n - got : CTL;
        xa_play(&s, o + got, m, rt);
        s.tf += rt * m; s.t += s.tf >> 16; s.tf &= 0xFFFFu; s.x += m;
        got += m;
    }
    xa_dbg = 0;
    return (uint32_t)(((uint64_t)RK_T[id][1] << 28) / rt);
}
static uint32_t pad(uint32_t id, int32_t t16, int32_t d, int32_t cl, int32_t *o, uint32_t n, uint32_t *end)   /* lane 0 as voice id */
{
    static dx_voice_t v;
    uint32_t got = 0;
    dw_kit[0].ta = (uint8_t)(DW_REF + id);
    memset(&v, 0, sizeof v);
    v.trig = 1;
    *end = 0;
    dx_kit[0].a[DXP_COLOR] = dx_kit[0].b[DXP_COLOR] = (uint8_t)(64 + cl);
    while (got < n) {
        uint32_t m = n - got < CTL ? n - got : CTL;
        dx_run_fx(&dx_kit[0], &v, 64, t16, d, 0, 0, 0, 0, o + got, m, 0);
        got += m;
        if (!v.live && !*end) *end = got;
    }
    dx_kit[0].a[DXP_COLOR] = dx_kit[0].b[DXP_COLOR] = 64;
    return got;
}
static double rms(const int32_t *a, uint32_t n) { double e = 0; uint32_t i; for (i = 0; i < n; i++) e += (double)a[i] * a[i]; return sqrt(e / (n ? n : 1)); }
static double diff(const int32_t *a, const int32_t *b, uint32_t n) { double e = 0; uint32_t i; for (i = 0; i < n; i++) e += (double)(a[i] - b[i]) * (a[i] - b[i]); return sqrt(e / (n ? n : 1)); }
static void wr(const char *dir, const char *nm, const int32_t *a, uint32_t n, int32_t sh)
{
    char p[512];
    FILE *f;
    uint32_t i;
    snprintf(p, sizeof p, "%s/%s.raw", dir, nm);
    f = fopen(p, "wb");
    for (i = 0; f && i < n; i++) { int16_t s = (int16_t)clamp(a[i] << sh, -32768, 32767); fwrite(&s, 2, 1, f); }
    if (f) fclose(f);
}
static void drum_part(uint32_t k)                        /* track k a DRUM-W part on REF KIT, the others muted */
{
    uint32_t i;
    ui_power_on();
    ui_rec_prefs |= PREF_SIX >> 8; rp_apply();
    set_engine_of(&trk[k], ENGI_DRUM);
    trk[k].engine = trk[k].eng_req;
    {   uint32_t pr = getenv("RK_PRESET") ? (uint32_t)atoi(getenv("RK_PRESET")) : DXK_REF;
        apply_preset_to(&trk[k], pr);
        dx_kit_load(pr);                                 /* (the kit, as browsing loads it: ui.c apply_preset) */
    }
    for (i = 0; i < 512u && (i < 64u || trk[k].eng_req != trk[k].engine); i++) { int32_t o[2 * CTL]; mix_block(o, CTL); main_loop_poll(); }
    for (i = 0; i < NTRK; i++) trk[i].p[P_MUTE] = i != k;
    song.master_q12 = 4096;
}
int main(int argc, char **argv)
{
    uint32_t id, i;
    static const char *const NM[10] = {"KICK06", "SNR06", "HATC06", "HATO06", "KICK01", "SNR01", "HAT01", "KICK02", "SNR02", "HAT02"};
    ui_power_on();
    song.g[G_BPM] = 120;
    dx_kit_load(DXK_REF);
    if (argc >= 3 && !strcmp(argv[1], "ab")) {          /* the A/B: the radio's hit, the pad's */
        for (id = 0; id < 10u; id++) {
            uint32_t w = radio(id, ra, RK_N), e, same = 0;
            char nm[32];
            pad(id, 0, 0, 0, pa, RK_N, &e);
            for (i = 0; i < w; i++) same += ra[i] == pa[i];
            printf("refkit: ab %-7s %6u samples to the radio's next hit, %6u the same, rms %8.1f, diff rms %.3f\n", NM[id], w, same, rms(ra, w), diff(ra, pa, w));
            snprintf(nm, sizeof nm, "%s_radio", NM[id]); wr(argv[2], nm, ra, w, 0);
            snprintf(nm, sizeof nm, "%s_pad", NM[id]); wr(argv[2], nm, pa, w, 0);
        }
        return 0;
    }
    if (argc >= 3 && !strcmp(argv[1], "oneshots")) {    /* each pad struck once through its part (the whole chain) */
        uint32_t l;
        for (l = 0; l < 8u; l++) {
            static int32_t blk[2 * CTL], y[RK_N];
            uint32_t got = 0;
            drum_part(0);
            trk_note_on(&trk[0], DRUM_LANE_NOTE[l], 100);
            while (got < FS) {
                mix_block(blk, CTL);
                for (i = 0; i < CTL; i++) y[got++] = blk[2u * i];
                if (got == CTL * 8u) trk_note_off(&trk[0], DRUM_LANE_NOTE[l]);
            }
            wr(argv[2], DW_PAD(l), y, got, 0);
            printf("refkit: oneshot %u %-6s %-7s peak rms %.0f\n", l, DW_PAD(l), dw_tname(dw_kit[l].ta), rms(y, got));
        }
        return 0;
    }
    if (argc >= 3 && !strcmp(argv[1], "groove")) {      /* a groove on the kit: every pad, accents, chance, rolls */
        static const uint16_t H[8] = {0x8891u, 0x1010u, 0x0004u | 0x4000u, 0x6EEEu, 0x1111u, 0x0420u, 0x2208u, 0x8040u};   /* (lane l's 16 steps, bit s) */
        uint32_t secs = argc >= 4 ? (uint32_t)atoi(argv[3]) : 30u, s, l, n = 0, bar = 0;
        FILE *f = fopen(argv[2], "wb");
        drum_part(1);
        song.g[G_BPM] = 118;
        for (s = 0; s < NSTEP; s++) {
            step_t *st = &trk[1].step[s];
            memset(st, 0, sizeof *st); st->time = ST_REST;
            for (l = 0; l < 8u; l++) if (H[l] >> (s & 15u) & 1u) st->hit |= (uint8_t)(1u << l);
            if (st->hit) { st->time = ST_NOTE; st->vel = 96; }
            if ((s & 15u) == 0u || (s & 15u) == 8u) st->acc = 0x01u;
            if ((s & 15u) == 14u && (s & 16u)) st->flags |= 3u << SF_RATCH_SH;   /* (a roll every other bar) */
            if (st->hit & 0x08u && (s & 1u)) st->probability = 70;
        }
        transport_req = 1; ui_input();
        while (n < secs * FS) {
            static int32_t blk[2 * CTL];
            if (++bar % 11u == 0u) { host_ticks += 16000u; fm1_ms += 16u; ui_input(); song_poll(); }
            host_ticks += CTL * 24000000u / FS;
            mix_block(blk, CTL);
            for (i = 0; i < 2u * CTL; i++) { int16_t v = (int16_t)clamp(blk[i], -32768, 32767); fwrite(&v, 2, 1, f); }
            n += CTL;
        }
        fclose(f);
        printf("refkit: groove %u s\n", secs);
        return 0;
    }
    for (id = 0; id < 10u; id++) {                       /* (1) the default pad: the radio's voice bit for bit */
        uint32_t w = radio(id, ra, RK_N), e, same = 0;
        char m[160];
        uint32_t kk = id == 0u || id == 4u || id == 7u, sn = id == 1u || id == 5u || id == 8u, f0 = kk ? FS * 16u / 640u : sn ? FS * 16u / 800u : 0u;
        pad(id, 0, 0, 0, pa, RK_N, &e);
        for (i = f0; i < w; i++) same += ra[i] == pa[i];   /* (v1.9.7: a kick's and a snare's front, JIANT FM's, over their
                                                          * first 25 / 20 ms: louder there, the radio's own after) */
        snprintf(m, sizeof m, "%-7s at 64 64 64 the radio's own, bit for bit past its front (%u ms): %u of %u samples (rms %.0f), front x%.2f, its hit over at %u",
                 NM[id], f0 * 1000u / FS, same, w - f0, rms(ra, w), f0 ? rms(pa, f0) / rms(ra, f0) : 1.0, e);
        rk_ok(same == w - f0 && rms(ra, w) > 100.0 && e > 0u && (!f0 || rms(pa, f0) > 1.2 * rms(ra, f0)), m);
    }
    for (id = 0; id < 10u; id++) {                       /* (2) TUNE DECAY COLOR each move it; back at 64 the same */
        static int32_t p0[RK_N], p1[RK_N];
        uint32_t e0, e1, e2, mv = 0, k;
        char m[160];
        pad(id, 0, 0, 0, p0, RK_N, &e0);
        for (k = 0; k < 3u; k++) {
            pad(id, k == 0u ? 96 : 0, k == 1u ? -40 : 0, k == 2u ? -40 : 0, p1, RK_N, &e1);
            mv |= (diff(p0, p1, RK_N) > rms(p0, RK_N) * 0.02) << k;
        }
        pad(id, 0, 0, 0, p1, RK_N, &e2);
        snprintf(m, sizeof m, "%-7s TUNE +6 semitones, DECAY -40, COLOR -40 each heard (%x), at 64 again the same", NM[id], mv);
        rk_ok(mv == 7u && !memcmp(p0, p1, sizeof p0) && e0 == e2, m);
    }
    {                                                    /* (3) a choke fades the open hat; a roll's hits each sound */
        static dx_voice_t v;
        static int32_t y[CTL];
        uint32_t b;
        int32_t pk = 0;
        dw_kit[4].ta = DW_REF + 3u;
        memset(&v, 0, sizeof v); v.trig = 1;
        for (b = 0; b < 20u; b++) dx_run_fx(&dx_kit[4], &v, 64, 0, 0, 0, 0, 0, 0, y, CTL, 0);
        dx_choke(&v);
        dx_run_fx(&dx_kit[4], &v, 64, 0, 0, 0, 0, 0, 0, y, CTL, 0);
        for (b = 0; b < 4u; b++) { dx_run_fx(&dx_kit[4], &v, 64, 0, 0, 0, 0, 0, 0, y, CTL, 0); for (i = 0; i < CTL; i++) pk |= y[i]; }
        rk_ok(!v.live && !pk, "HAT O choked: gone in its block, silent after");
        memset(&v, 0, sizeof v);
        for (b = 0, pk = 0; b < 64u; b++) {
            int32_t e = 0;
            if (!(b & 7u)) dx_trigger(&v);
            dx_run_fx(&dx_kit[0], &v, 64, 0, 0, 0, 0, 0, 0, y, CTL, 0);
            for (i = 0; i < CTL; i++) e = abs(y[i]) > e ? abs(y[i]) : e;
            if (!(b & 7u) || (b & 7u) == 1u) pk += e > 500;
        }
        rk_ok(pk == 16, "a roll (a hit each 8 blocks, the voice ringing) sounds every hit");
    }
    {                                                    /* (4) the kit; a stored pad of before as it was */
        dw_lane_t d;
        uint32_t ok = 1, l;
        dx_kit_load(DXK_REF);
        for (l = 0; l < 8u; l++) ok &= dw_kit[l].ta >= DW_REF && dw_kit[l].ta < DW_REF + DW_NREF && dx_kit[l].a[DXP_PITCH] == 64;
        rk_ok(ok && !strcmp(DRUM_PRESETS[DXK_REF].name, "REF KIT"), "REF KIT: every pad a RADIO voice, TUNE 64");
        for (l = 0, ok = 1; l < 24u; l++) { d = DW_DEF[0]; d.ta = d.tb = (uint8_t)l; dw_sane(&d); ok &= d.ta == l; }
        d = DW_DEF[0]; d.ta = DW_REF + 9u; dw_sane(&d); ok &= d.ta == DW_REF + 9u;
        d = DW_DEF[0]; d.ta = DW_REF + DW_NREF; dw_sane(&d); ok &= d.ta < 16u;
        rk_ok(ok, "a stored TABLE A 0 .. 23 kept as it was, REF's kept, past them a table");
        dx_kit_load(0);
        for (l = 0, ok = 1; l < 8u; l++) ok &= !memcmp(&dw_kit[l], &DW_DEF[l], sizeof dw_kit[l]);
        rk_ok(ok, "the DRUM-W kit after it: its tables again");
    }
    printf("refkit: %s\n", bad ? "FAILED" : "all passed");
    return bad != 0;
}
