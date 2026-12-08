/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Juan Ignacio Antonucci (Juan Jiant) */
/* (v1.4a1, v1.4a2) ALIEN, the radio of songs (eng_alien.c, alien_comp.c), engine 18 (FUNC's number; FUNC and DRUM-F
 * retired into it):
 *   - the stations: the same dial and knobs, the same 128 B song, bit for bit; another dial, another; the styles' ring
 *     all reachable; a station's next song another; every kind reachable;
 *   - the songs: every kind sounds (AIR ON), bounded; a song goes through its sections (the form) and its arrangement
 *     changes with them; the harmony: with a SCALE every pitched note a scale note, the bass's and the melody's strong
 *     notes chord tones; the melody's motifs repeat (call and answer, the hook); a sung song sings, a talk station talks;
 *   - the keys: hold a white + turn DIAL, release: a capture (the song and its place); tap an empty one: captured; SHIFT +
 *     white clears; KEEP / UNDO;
 *   - captures played as samples: two presses the same sound, bit for bit; let go: silent (< -90 dBFS) 12 ms after the
 *     key-up, its FX sends and the mix's FX returns too (another part feeding the reverb), no click on the way down;
 *   - the project: the captures saved and loaded back byte for byte, a damaged one dropped; a project of v1.3 with FUNC
 *     and DRUM-F parts loads as ALIEN and plays;
 *   - (v14h) the capture design: a v2 / v3 capture loads as v4 (its new bytes 0, the rest byte for byte: from the COMB
 *     line and from a project); KEYS SLICE mono (the last key held sounds, the one under it back on release); OCT+ held
 *     + a white REC, OCT- held + a white ERASE, OCT alone the octave; CAP EDIT's knobs into the capture played, its own
 *     back on them when played; TRANSP heard; CHROM: the capture at the key's note; a step's note 36 + the capture;
 *   - CPU: an ALIEN part's block against a MATH BYTE part's (host time)
 *   cc -std=gnu99 -O2 -w -Ibuild/gen -Ifirmware/src -Itests tests/alien_test.c -lm -o build/alien */
#define UI_TEST_NO_MAIN 1
#include <stdint.h>
static uint32_t at_n, at_bad, at_on, at_scl, at_root, at_ct[2][2];   /* the trace: pitched notes off the scale, chord tones */
static uint32_t at_sung, at_talk, at_secs;
#define AL_TRACE(x, r, a, b) at_trace((x), (r), (a), (b))
struct al_rx_s;
static void at_trace(const void *x, uint32_t r, uint32_t a, uint32_t b);
#include <string.h>
static int32_t tap_l[64], tap_r[64];                    /* (tailfix: the master's input, fx.c HOST_MASTER_TAP: mix_l / mix_r
                                                         * hold the DAC's bits after the master) */
#define HOST_MASTER_TAP(n) do { memcpy(tap_l, mix_l, 4u * (n)); memcpy(tap_r, mix_r, 4u * (n)); } while (0)
#include "ui_test.c"
#include <math.h>
#include <time.h>

static int bad;
static void xcheck(int ok, const char *what) { printf("alien: %-100s %s\n", what, ok ? "ok" : "FAIL"); bad += !ok; }
static uint32_t at_cm;
static void at_trace(const void *xv, uint32_t r, uint32_t a, uint32_t b)
{
    const al_rx_t *x = (const al_rx_t *)xv;
    if (!at_on) return;
    if (r == 30u) { at_cm = b & 0xFFFFu; return; }
    if (r == 16u || r == 18u || r == 19u || r == 20u) {
        uint32_t pc = a % 12u;
        at_n++;
        if (at_scl && !((at_scl >> ((pc + 12u - at_root) % 12u)) & 1u)) at_bad++;
        if ((r == 16u || r == 19u || r == 20u) && !(x->stp & 3u)) { uint32_t k = r == 16u ? 0u : 1u; at_ct[k][0]++; at_ct[k][1] += at_cm >> pc & 1u; }
    }
    if (r == 20u) at_sung++;
    if (r == 21u) at_talk++;
    at_secs |= 1u << SE_T(al_rt[0].g.form[x->sec % 12u]);
}
static double run(uint32_t n, int32_t *pk)
{
    int32_t o[CTL * 2], m = 0;
    double e = 0;
    uint32_t i, k;
    for (k = 0; k < n; k++) {
        host_ticks += CTL * 24000000u / FS;
        if (!(k & 3u)) math_poll();                      /* (the main loop's: the station, its formula) */
        mix_block(o, CTL);
        for (i = 0; i < 2u * CTL; i++) {
            e += (double)o[i] * o[i];
            m = o[i] > m ? o[i] : -o[i] > m ? -o[i] : m;
        }
    }
    if (pk) *pk = m;
    return sqrt(e / (2.0 * n * CTL));
}
static void solo(void)
{
    for (uint32_t k = 1; k < NTRK; k++) trk[k].p[P_MUTE] = 1;
    song.master_q12 = 4096;
    song.g[G_BPM] = 120;
}
static void alien_part(void)
{
    ui_power_on(); song.sel = 0; select_engine(ENGI_ALIEN); frame();
    solo();
    math_poll(); run(4, 0);
}
static uint32_t kdn(uint32_t d, uint32_t c, uint32_t w, uint32_t v, uint32_t wo)   /* (eng_alien.c al_dkn's packing) */
{
    return (d & 255u) | (c & 127u) >> 1 << 8 | (w & 127u) >> 1 << 14 | (v & 127u) >> 1 << 20 | (wo & 127u) >> 1 << 26;
}
static int32_t dial_of(uint32_t kind, uint32_t nth)     /* the dial at a station of kind (the part's knobs; its first song) */
{
    uint32_t d;
    al_gen_t g;
    const int16_t *p = TSEL->p;
    for (d = 0; d < 256u; d++) {
        al_gen(&g, kdn(d, (uint32_t)p[P_E1], (uint32_t)p[P_E2], (uint32_t)p[P_E3], (uint32_t)p[P_E4]), 0);
        if (g.kind == kind && !nth--) return (int32_t)d - 128;
    }
    return 0;
}
static void tune(int32_t dial) { TSEL->p[P_E0] = (int16_t)dial; math_poll(); math_poll(); }
static double ns_block(uint32_t n)
{
    struct timespec t0, t1;
    clock_gettime(CLOCK_MONOTONIC, &t0);
    run(n, 0);
    clock_gettime(CLOCK_MONOTONIC, &t1);
    return ((t1.tv_sec - t0.tv_sec) * 1e9 + (t1.tv_nsec - t0.tv_nsec)) / n;
}
/* a block of the mix, kept (the press / release checks) */
static int32_t blk[CTL * 2];
static void one(void)
{
    host_ticks += CTL * 24000000u / FS;
    math_poll();
    mix_block(blk, CTL);
}
int main(void)
{
    al_gen_t a, b;
    uint32_t k, d, seen = 0, sty = 0;
    int32_t pk;
    /* the stations */
    {
        int same = 1, differ = 0, ok = 1, next = 0;
        for (d = 0; d < 256u; d++) {
            uint32_t c = (d * 29u) & 127u, v = (d * 53u) & 127u;
            al_gen(&a, kdn(d, c, (d * 7u) & 127u, v, (d * 13u) & 127u), 0);
            al_gen(&b, kdn(d, c, (d * 7u) & 127u, v, (d * 13u) & 127u), 0);
            same &= !memcmp(&a, &b, sizeof a);
            ok &= al_valid(&a) && a.nsec >= 4u && a.nsec <= 12u && a.bpm >= 50u && a.bpm <= 230u && a.prn[0] >= 1u;
            al_gen(&b, kdn(d + 1u, c, (d * 7u) & 127u, v, (d * 13u) & 127u), 0);
            differ += memcmp(&a, &b, sizeof a) != 0;
            al_gen(&b, kdn(d, c, (d * 7u) & 127u, v, (d * 13u) & 127u), 1);
            next += memcmp(&a.form, &b.form, sizeof a.form) != 0 || memcmp(&a.mrh, &b.mrh, sizeof a.mrh) != 0;
            al_gen(&b, kdn(d, 40, 32, 64, 40), 0);
            seen |= 1u << b.kind;
            al_gen(&b, kdn(d, 64, 32, 64, 40), 0);
            sty |= 1u << b.sty;
        }
        xcheck(same, "the same dial and knobs: the same 128 B song, bit for bit");
        xcheck(differ == 256, "another dial: another station");
        xcheck(next >= 250, "a station's next song: another form or motifs");
        xcheck(ok, "every station valid (version, checksum, a form of 4 .. 12 sections, a tempo, a progression)");
        xcheck(seen == (1u << AK_N) - 1u, "every kind on the dial (CLIMATE 40, VOICES 64: SONG TALK FIELD AMBIENT SUNG SONG AMBIENT VOICE)");
        printf("alien: %u styles of %u on the dial (CLIMATE 64)\n", (unsigned)__builtin_popcount(sty), (unsigned)AL_NSTY);
        xcheck(__builtin_popcount(sty) >= 24, "the styles' ring: nearly every style on the dial");
    }
    xcheck(ENGINES[ENGI_ALIEN] == &ENG_ALIEN && ENGINES[19] == &ENG_ALIEN && eng_idx(19) == ENGI_ALIEN && eng_ok(ENGI_ALIEN) &&
           !strcmp(ENG_ALIEN.name, "ALIEN") && eng_rank(ENGI_ALIEN) == 3u && NENG_SHOWN == 6u,
           "ALIEN engine 18 (FUNC's), DRUM-F's 19 plays as it, fourth in the picker");
    /* every kind sounds */
    for (k = 0; k < AK_N; k++) {
        double rms;
        char w[96];
        alien_part();
        TSEL->p[P_E1] = 40;                              /* (CLIMATE calmer: AMBIENT VOICE on the dial too) */
        tune(dial_of(k, 0));
        run(300, 0);
        rms = run(1500, &pk);
        snprintf(w, sizeof w, "%s sounds: rms %.0f, peak %d, bounded", AL_KIND_N[k], rms, pk);
        xcheck(al_rt[0].g.kind == k && rms > 150.0 && pk < 32767, w);
        xcheck(al_rt[0].pid == al_rt[0].want && lofi_prg_id[0] == al_rt[0].want && lofi_prg[0].n > 0,
               "  its formula voice compiled on the main loop, published to the part's slot");
    }
    /* a song: its form, its harmony (SCALE D MAJ: every note a scale note), the melody's chord tones, the voice */
    {
        uint32_t secs, n1, n2;
        alien_part();
        TSEL->p[P_SCALE] = 1; TSEL->p[P_ROOT] = 2;       /* D major */
        tune(dial_of(AK_VOXMUS, 2));
        at_on = 1; at_scl = scale_mask(TSEL) & 0xFFFu; at_root = 2;
        run(150u * FS / CTL, 0);
        at_on = 0;
        secs = (uint32_t)__builtin_popcount(at_secs);
        printf("alien: %s: %u notes, %u off the scale; strong beats: bass %u/%u chord tones, melody %u/%u; %u sung; %u section types\n",
               al_sty_name(al_rt[0].g.sty), at_n, at_bad, at_ct[0][1], at_ct[0][0], at_ct[1][1], at_ct[1][0], at_sung, secs);
        xcheck(at_n > 60u && at_bad == 0u, "SCALE FOLLOW (D MAJ): every pitched note of the song a scale note");
        xcheck(at_ct[0][1] * 100u >= at_ct[0][0] * 85u && at_ct[1][1] * 100u >= at_ct[1][0] * 85u,
               "  the bass's and the melody's strong beats: chord tones (85 % at least)");
        xcheck(secs >= 3u, "  the song goes through its sections (3 kinds at least in 150 s)");
        xcheck(at_sung > 20u, "  a sung song sings (its melody's syllables)");
        n1 = at_n;
        TSEL->p[P_SCALE] = 0; at_scl = 0; at_n = 0;
        tune(dial_of(AK_VOICE, 0)); at_on = 1; at_talk = 0;
        run(20u * FS / CTL, 0); at_on = 0;
        n2 = at_talk;
        xcheck(n2 > 30u, "a TALK station talks (a DJ's syllables, phrases and pauses)");
        (void)n1;
    }
    /* the keys: capture, tap, clear, KEEP, UNDO */
    {
        uint32_t w1 = white(0), w2 = white(1);
        int32_t d0;
        al_gen_t g1;
        alien_part();
        d0 = TSEL->p[P_E0];
        key_down(w1); run(4, 0);
        tune(d0 + 17); run(400, 0);
        key_up(w1); run(4, 0); math_poll();
        xcheck(al_cap_get(0, 0) != 0 && al_cap(0, 0)->dial == (uint8_t)(d0 + 17 + 128), "hold W1 + turn DIAL, release: captured (128 B)");
        {
            char ca[24], cb[40];
            clay_card_text(ca, cb);
            xcheck(!strncmp(ca, "REC W1", 6) && cb[0], "  its card: REC W1, the station");
        }
        memcpy(&g1, al_cap(0, 0), sizeof g1);
        tune(d0 - 40); run(10, 0);
        xcheck(memcmp(&al_rt[0].g, &g1, 120) != 0, "the dial turned: another station live");
        key_down(w1); run(4, 0); math_poll(); run(4, 0);
        xcheck(!memcmp(&al_rt[0].g, &g1, sizeof g1) && al_rt[0].sel == 0u && al_rt[0].cap, "W1 held: capture 1 plays, its whole state");
        key_up(w1); run(40, 0); math_poll();
        xcheck(!al_rt[0].cap, "  let go: the radio back");
        key_down(w2); run(4, 0); math_poll(); key_up(w2); math_poll();
        xcheck(al_cap_get(0, 1) != 0, "tap an empty W2: the station now captured there");
        key_down(key_at(1, 10)); key_down(w2); math_poll(); key_up(w2); key_up(key_at(1, 10)); math_poll();
        xcheck(!al_cap_get(0, 1) && al_cap_get(0, 0), "SHIFT + W2: cleared, W1 kept");
        TSEL->p[P_REV] = 10;
        al_rt[0].g.snd[0] = 30;
        key_down(key_at(1, 6)); math_poll(); key_up(key_at(1, 6));
        xcheck(TSEL->p[P_REV] == 40 && TSEL->p[P_E6] == ENG_ALIEN.edit[6].def, "KEEP: the station's sends in the part (DENSITY kept)");
        key_down(key_at(1, 7)); math_poll(); key_up(key_at(1, 7));
        xcheck(TSEL->p[P_REV] == 10, "UNDO: the part as before KEEP");
    }
    /* (v14h) the capture design */
    {
        al_gen_t c, v, c2;
        project_store_t st;
        uint32_t w1 = white(0), w2 = white(1), w3 = white(2), kc;
        int8_t o0;
        char ca[24], cb[40];
        alien_part();
        al_gen(&c, kdn(77, 64, 40, 64, 40), 0);
        xcheck(c.ver == 6u && !c.ctp && !c.cst && !c.csp && !c.csnd && !c.cbd && al_valid(&c), "a station of now: v6 (v1.4.9), its capture bytes 0");
        c.ver = 4u; c.sum = al_sum(&c);                 /* (an older capture read: v4, as it played; 5's features none) */
        v = c; v.ver = 3; v.ctp = 0x55; v.cst = 0x7A; v.csp = 3; v.csnd = 2; v.cbd = 61; v.sum = al_sum(&v);   /* (v1.4b3's
                                                         * WORLD BIAS EVOLVE VREG DRIVE there) */
        al_cap_put(0, 3, (const uint8_t *)&v);
        xcheck(al_cap_get(0, 3) && !memcmp(al_cap(0, 3), &c, sizeof c), "a v3 capture loads as v4: its new bytes 0, the rest byte for byte");
        v.ver = 2; v.fl2 = 0x13; v.sum = al_sum(&v);
        c2 = c; c2.fl2 = 0; c2.sum = al_sum(&c2);
        al_cap_put(0, 4, (const uint8_t *)&v);
        xcheck(al_cap_get(0, 4) && !memcmp(al_cap(0, 4), &c2, sizeof c2), "a v2 capture loads as v4: its new bytes 0, its wobble byte cleared");
        v.ver = 3; v.fl2 = c.fl2; v.sum = al_sum(&v);
        al_caps_clear(0); memcpy(al_cap(0, 6), &v, sizeof v);   /* (a v3 capture in a project: as v1.4b3 saved it) */
        project_capture(&proj_scratch);
        xcheck(proj_pack(&st, &proj_scratch), "  a project with a v3 capture packs");
        al_caps_clear(0);
        xcheck(proj_import(&proj_scratch, &st, sizeof st) && !project_restore_runtime(&proj_scratch) && al_caps_mask(0) == 0x40u &&
               !memcmp(al_cap(0, 6), &c, sizeof c), "  and loads it as v4 (its new bytes 0)");
        v.ver = 7; v.sum = al_sum(&v);
        al_cap_put(0, 7, (const uint8_t *)&v);
        xcheck(!al_cap_get(0, 7), "a capture of a later version: dropped");
        xcheck(TSEL->p[P_AORDER] == 0 && TSEL->p[P_AHOLD] == 0 && TSEL->p[P_AOCT] == 1 && TSEL->p[P_ASWING] == 0 &&
               TSEL->p[P_AGATE] == 64 && TSEL->p[P_APROB] == 127, "  the capture knobs at the ARP's defaults: SLICE, START 0, x1, TRANSP 0, BEND 0, SEND OFF");
        alien_part(); al_caps_clear(0);
        key_down(w1); math_poll(); key_up(w1); math_poll();   /* (a tap on an empty white: captured) */
        tune(TSEL->p[P_E0] + 9);
        key_down(w2); math_poll(); key_up(w2); math_poll();
        xcheck(al_caps_mask(0) == 3u, "W1 W2 captured (a tap each)");
        key_down(w1); run(2, 0); math_poll();
        key_down(w2); run(2, 0); math_poll();
        xcheck(al_rt[0].cap && al_rt[0].sel == 1u, "SLICE, mono: W1 held, W2 pressed: W2 sounds");
        key_up(w2); run(2, 0); math_poll();
        xcheck(al_rt[0].cap && al_rt[0].sel == 0u, "  W2 let go: W1 (still held) again");
        key_up(w1); run(20, 0); math_poll();
        xcheck(!al_rt[0].cap, "  W1 let go: the radio back");
        o0 = song.octave;
        btn_down(B_OCTUP); frame(); key_down(w3); math_poll(); key_up(w3); math_poll(); btn_up(B_OCTUP); frame();
        clay_card_text(ca, cb);
        xcheck(al_cap_get(0, 2) && song.octave == o0 && !strncmp(ca, "REC W3", 6), "OCT+ held + W3: REC W3 (the octave as it was)");
        btn_down(B_OCTDN); frame(); key_down(w3); math_poll(); key_up(w3); math_poll(); btn_up(B_OCTDN); frame();
        clay_card_text(ca, cb);
        xcheck(!al_cap_get(0, 2) && song.octave == o0 && !strncmp(ca, "BORRADO W3", 10) && al_caps_mask(0) == 3u, "OCT- held + W3: BORRADO W3, W1 W2 kept");
        btn_down(B_OCTUP); frame();
        k = song.octave == o0;
        btn_up(B_OCTUP); frame();
        xcheck(k && song.octave == o0 + 1, "OCT+ alone: the octave, on release (not on the press)");
        btn_down(B_OCTDN); frame(); btn_up(B_OCTDN); frame();
        xcheck(song.octave == o0, "  OCT- alone: back");
        key_down(w1); run(2, 0); math_poll();
        TSEL->p[P_ASWING] = 7; TSEL->p[P_AOCT] = 3; TSEL->p[P_AGATE] = 64; TSEL->p[P_APROB] = 127 - (3 << 5 | 10); math_poll();
        run(8, 0);
        xcheck(al_cap(0, 0)->ctp == 7u && (al_cap(0, 0)->csp & 15u) == 2u && al_cap(0, 0)->csnd == (3u << 5 | 10u) && al_valid(al_cap(0, 0)),
               "CAP EDIT turned while W1 plays: TRANSP +7, SPEED x3/2, SEND REV 10 into capture 1");
        xcheck(al_rx(al_rt[0].rx - 1u).tpa == 7, "  TRANSP +7 heard (the voices 7 semitones up)");
        key_up(w1); run(20, 0); math_poll();
        key_down(w2); run(2, 0); math_poll(); key_up(w2); run(20, 0); math_poll();
        xcheck(TSEL->p[P_ASWING] == 0 && TSEL->p[P_AOCT] == 1 && TSEL->p[P_APROB] == 127, "W2 played: its own (none) on the knobs");
        key_down(w1); run(2, 0); math_poll();
        xcheck(TSEL->p[P_ASWING] == 7 && TSEL->p[P_AOCT] == 3 && TSEL->p[P_APROB] == 127 - (3 << 5 | 10), "W1 again: +7, x3/2, REV 10 back on the knobs");
        key_up(w1); run(20, 0); math_poll();
        TSEL->p[P_AORDER] = 1; math_poll();                 /* KEYS CHROM: the capture played last (W1) at the keys' notes */
        kc = white(4);
        key_down(kc); run(2, 0); math_poll(); run(4, 0);
        xcheck(al_rt[0].cap && al_rt[0].sel == 0u && al_rt[0].kt == (int8_t)(kb_note[kc] - 60) &&
               al_rx(al_rt[0].rx - 1u).tpa == 7 + al_rt[0].kt, "KEYS CHROM: a key plays W1 at its note (C4 + 0, its +7 on top)");
        key_up(kc); run(20, 0); math_poll();
        xcheck(!al_rt[0].cap && !al_rt[0].kt, "  let go: the radio back");
        TSEL->p[P_AORDER] = 0;
        trk_note_on(TSEL, 36u + 1u, 100); run(1, 0); math_poll(); run(2, 0);
        xcheck(al_rt[0].cap && al_rt[0].sel == 1u && al_rt[0].sq == 1u, "a step's note 37 (36 + 1): W2 plays");
        trk_note_off(TSEL, 37u); run(2, 0); math_poll(); run(20, 0);
        xcheck(!al_rt[0].cap && !al_rt[0].sq, "  its note over: let go");
        trk_note_on(TSEL, 36u + 9u, 100); run(1, 0); math_poll(); run(2, 0);
        xcheck(!al_rt[0].cap, "  a step's note on an empty capture: nothing (as before)");
        trk_note_off(TSEL, 45u); run(4, 0);
        al_caps_clear(0);
    }
    /* captures played as samples: the same sound each press; let go: silence in 12 ms, sends and returns, no click */
    {
        static int32_t p1[400 * CTL * 2], p2[400 * CTL * 2];
        uint32_t w1 = white(0), i, j, nb = 400;
        int32_t dmax = 0, dpre = 0, after = 0, wet12 = 0, prev;
        alien_part();
        TSEL->p[P_REV] = 40; TSEL->p[P_DLY] = 30;
        if (getenv("AT_NOFX")) { TSEL->p[P_REV] = 0; TSEL->p[P_DLY] = 0; TSEL->p[P_CHOR] = 0; TSEL->p[P_E6] = 1; }
        trk[1].p[P_MUTE] = getenv("AT_M1") ? 1 : 0; trk[1].p[P_REV] = 60;      /* (another part feeding the reverb) */
        tune(dial_of(AK_VOXMUS, 0));
        key_down(w1); run(4, 0); math_poll(); tune(TSEL->p[P_E0] + 3); run(300, 0); key_up(w1); run(200, 0);
        xcheck(al_cap_get(0, 0) != 0, "a capture to play (W1)");
        key_down(w1); run(100, 0); key_up(w1); run(400, 0);   /* (a first press: what rang before it choked with it) */
        for (k = 0; k < 2u; k++) {
            int32_t *p = k ? p2 : p1;
            if (getenv("AT_Z")) { tf_ic1[0] = tf_ic2[0] = 0; pl_g[0] = 0; memset(l24_s[0], 0, 16); dist_w[0] = 0; drift_clk[0] = 0; }
            key_down(w1);
            for (i = 0; i < nb; i++) { one(); memcpy(p + i * CTL * 2, tap_l, CTL * 4); memcpy(p + i * CTL * 2 + CTL, tap_r, CTL * 4); }   /* (ALIEN's in the mix, before the master) */
            prev = tap_l[CTL - 1];
            for (i = (nb - 14u) * CTL; i < nb * CTL; i++) { int32_t dd = abs(p[(i / CTL) * CTL * 2 + i % CTL] - p[((i - 1u) / CTL) * CTL * 2 + (i - 1u) % CTL]); dpre = dd > dpre ? dd : dpre; }
            key_up(w1);
            for (j = 0; j < 12u; j++) {                  /* 12 blocks: 17 ms */
                one();
                for (i = 0; i < CTL; i++) {
                    int32_t s = tap_l[i], dd = abs(s - prev);
                    prev = s;
                    if (j < 3u) dmax = dd > dmax ? dd : dmax;
                    if (j * CTL + i >= FS * 12u / 1000u) { after = abs(tap_l[i]) > after ? abs(tap_l[i]) : after; after = abs(tap_r[i]) > after ? abs(tap_r[i]) : after; }   /* (ALIEN's own: the mix before the master, whose DC tracker is everyone's) */
                }
                if (getenv("AT_DBG")) { int32_t mx = 0; for (i = 0; i < CTL; i++) mx = abs(blk[2 * i]) > mx ? abs(blk[2 * i]) : mx; printf("  blk %u max %d fade %d choke %u\n", j, mx, al_rx(0).fade, al_rt[0].choke); }
                if (j * CTL >= FS * 12u / 1000u) for (i = 0; i < CTL; i++) { wet12 = abs(fx_wet[i]) > wet12 ? abs(fx_wet[i]) : wet12; wet12 = abs(fx_sl[i]) > wet12 ? abs(fx_sl[i]) : wet12; }
            }
            for (j = 0; j < 400u; j++) one();            /* (the lines cleared meanwhile) */
        }
        printf("alien: let go: |s| %d after 12 ms, FX returns %d; the steepest step down %d (the music's own %d)\n", after, wet12, dmax, dpre);
        if (memcmp(p1, p2, sizeof p1)) { for (i = 0; i < nb * CTL * 2u && p1[i] == p2[i]; i++) {} printf("  first difference at sample %u: %d %d\n", i / 2u, p1[i], p2[i]); }
        xcheck(!memcmp(p1, p2, sizeof p1), "two presses of a capture: the same sound, bit for bit (400 blocks)");
        xcheck(after <= 1, "let go: ALIEN silent in the mix 12 ms after the key (< -90 dBFS), its sends with it");
        xcheck(wet12 <= 1, "  the FX returns silent too (another part feeding the reverb)");
        xcheck(dmax <= dpre + 2000, "  no click: the way down no steeper than the music itself");
        trk[1].p[P_MUTE] = 1;
    }
    /* the project: captures saved and loaded back */
    {
        project_store_t st;
        al_gen_t c0, c5;
        alien_part();
        al_gen(&c0, kdn(33, 100, 90, 100, 0), 0); al_gen(&c5, kdn(200, 10, 5, 0, 3), 3);
        c5.pos = 0x21u; c5.sum = al_sum(&c5);
        al_cap_put(0, 0, (const uint8_t *)&c0); al_cap_put(0, 5, (const uint8_t *)&c5);
        project_capture(&proj_scratch);
        xcheck(proj_pack(&st, &proj_scratch), "a project with an ALIEN part and two captures packs");
        al_caps_clear(0);
        xcheck(proj_import(&proj_scratch, &st, sizeof st) && !project_restore_runtime(&proj_scratch), "  and loads");
        xcheck(trk[0].eng_req == ENGI_ALIEN && al_cap_get(0, 0) && !memcmp(al_cap(0, 0), &c0, 128) &&
               al_cap_get(0, 5) && !memcmp(al_cap(0, 5), &c5, 128) && al_caps_mask(0) == 0x21u,
               "  its captures back byte for byte (128 B each: the song and its place), the others empty");
        {   /* a damaged capture is dropped, not played */
            uint8_t *raw = st.raw;
            uint32_t i;
            for (i = 68; i + 5u < PROJ_STORE_SIZE; i++) if (raw[i] == 'A' && raw[i + 1] == 'L' && raw[i + 2] == 0 && raw[i + 3] == 0x21u) break;
            xcheck(i + 5u < PROJ_STORE_SIZE, "  the 'A' 'L' block in the store");
            raw[i + 5u + 40u] ^= 0x55u;
            { uint32_t sum = proj_hash(raw, PROJ_STORE_SIZE - 4u); memcpy(raw + PROJ_STORE_SIZE - 4u, &sum, 4); }
            al_caps_clear(0);
            proj_import(&proj_scratch, &st, sizeof st); project_restore_runtime(&proj_scratch);
            xcheck(!al_cap_get(0, 0) && al_cap_get(0, 5), "  a damaged capture dropped, the other loaded");
        }
    }
    /* a v1.3 project: a FUNC part (stored as MATH WAVE FUNC) and a DRUM-F part (19) */
    {
        project_store_t st;
        ui_power_on(); song.sel = 0;
        select_engine(ENGI_LOFI); trk[0].p[P_E1] = 8; trk[0].p[P_E7] = 21;   /* (FUNC FUSE, as v1.3 stored it) */
        trk[1].eng_req = trk[1].engine = 19; trk[1].p[P_E7] = 3;
        project_capture(&proj_scratch);
        proj_scratch.t[1].engine = 19;
        xcheck(proj_pack(&st, &proj_scratch), "a v1.3 project with FUNC and DRUM-F parts");
        xcheck(proj_import(&proj_scratch, &st, sizeof st) && !project_restore_runtime(&proj_scratch), "  loads");
        xcheck(trk[0].eng_req == ENGI_ALIEN && trk[1].eng_req == ENGI_ALIEN && trk[0].p[P_E7] == ENG_ALIEN.edit[7].def && trk[1].p[P_E2] == ENG_ALIEN.edit[2].def,
               "  both parts ALIEN, at ALIEN's defaults");
        song.sel = 0; solo(); trk[1].p[P_MUTE] = 0; math_poll();
        run(400, 0);
        xcheck(run(800, &pk) > 100.0 && pk < 32767, "  and play (two radios at once)");
        trk[0].eng_req = ENGI_LOFI; trk[0].p[P_E1] = 8; math_poll();
        xcheck(trk[0].eng_req == ENGI_ALIEN, "a MATH WAVE FUNC arriving later (the editor): ALIEN");
    }
    /* (v1.4.2) a v1.3 DRUM-F user sound (engine 19, as v1.3 stored it in a user preset): loads as ALIEN and plays (was
     * eng_req 19: a silent part) */
    {
        up_rec_t *u = up_rec(7), was = *u;
        uint32_t i;
        ui_power_on(); song.sel = 0; select_engine(ENGI_LOFI); frame(); solo(); math_poll();   /* (a MATH part, never ALIEN) */
        memset(u, 0, sizeof *u);
        u->used = UP_USED; u->ver = UP_VER; u->engine = 19; u->np = P_COUNT;
        memcpy(u->name, "DRUMF", 5);
        for (i = 0; i < P_COUNT; i++) up_set_value(u, i, (int16_t)clamp(param_desc_of(ENGI_ALIEN, i)->def, -128, 127));
        xcheck(up_load(7) == 0 && trk[0].eng_req == ENGI_ALIEN, "a v1.3 DRUM-F user sound (19) loads as ALIEN (18)");
        solo(); math_poll(); run(400, 0);
        xcheck(run(800, &pk) > 100.0 && pk < 32767 && al_rt[0].rx, "  and plays (a receiver tuned: was silent)");
        *u = was;
    }
    /* (v1.4b2) the knobs' new set: a project of v1.4b1 (no 'A' 'L' 0x82 mark) has its old knobs moved over; one of now
     * keeps them as they are */
    {
        project_store_t st;
        uint8_t *raw = st.raw;
        uint32_t i;
        alien_part();
        TSEL->p[P_E0] = 21; TSEL->p[P_E1] = 3; TSEL->p[P_E2] = 100; TSEL->p[P_E3] = 90; TSEL->p[P_E4] = 70;
        TSEL->p[P_E5] = 40; TSEL->p[P_E6] = 1; TSEL->p[P_E7] = 1;   /* (DIAL BIAS WILD STATIC WORLD CORRUPT LAYER AIR) */
        project_capture(&proj_scratch);
        xcheck(proj_pack(&st, &proj_scratch), "a project with an ALIEN part packs");
        for (i = 68; i + 5u < PROJ_STORE_SIZE; i++) if (raw[i] == 'A' && raw[i + 1] == 'L' && raw[i + 2] == 0x82u) break;
        xcheck(i + 5u < PROJ_STORE_SIZE && raw[i + 3] == 1u && !raw[i + 4], "  its knobs' mark ('A' 'L' 0x82 1 0: v1.4.2's RADIO bit)");
        xcheck(proj_import(&proj_scratch, &st, sizeof st) && !project_restore_runtime(&proj_scratch) &&
               trk[0].p[P_E1] == 3 && trk[0].p[P_E2] == 100 && trk[0].p[P_E3] == 90 && trk[0].p[P_E6] == 1 && trk[0].p[P_E7] == 1,
               "  loads with its knobs as they are");
        memmove(raw + i, raw + i + 5u, PROJ_STORE_SIZE - 4u - PROJ_NAME_LEN - (i + 5u));   /* (as v1.4b1 wrote it: no mark) */
        { uint32_t sum = proj_hash(raw, PROJ_STORE_SIZE - 4u); memcpy(raw + PROJ_STORE_SIZE - 4u, &sum, 4); }
        xcheck(proj_import(&proj_scratch, &st, sizeof st) && !project_restore_runtime(&proj_scratch), "a project of v1.4b1 (no mark) loads");
        printf("alien: v1.4b1 knobs DIAL 21 BIAS 3 WILD 100 STATIC 90 WORLD 70 CORRUPT 40 LAYER 1 AIR 1 -> %d %d %d %d %d %d %d %d\n",
               trk[0].p[P_E0], trk[0].p[P_E1], trk[0].p[P_E2], trk[0].p[P_E3], trk[0].p[P_E4], trk[0].p[P_E5], trk[0].p[P_E6], trk[0].p[P_E7]);
        xcheck(trk[0].p[P_E0] == 21 && trk[0].p[P_E1] == 104 && trk[0].p[P_E2] == 95 && trk[0].p[P_E3] == 48 && trk[0].p[P_E4] == 70 &&
               trk[0].p[P_E5] == 40 && trk[0].p[P_E6] == 80 && trk[0].p[P_E7] == 64,
               "  BIAS ELECTRO -> CLIMATE 104 VOICES 48, WILD + CORRUPT -> WEIRD 95, LAYER -> DENSITY 80, AIR -> SPACE 64, STATIC dropped");
        run(200, 0);
        xcheck(run(400, &pk) > 100.0 && pk < 32767, "  and plays");
    }
    /* (v1.4.2) RADIO ON / OFF (P_ARATE on an ALIEN part): ON as before, bit for bit; OFF silent but for the captures
     * played, which sound the same either way; SHIFT + EVOLVE; the project's mark; a project of before: ON */
    {
        uint32_t h = 2166136261u, i, w1 = white(0), w2 = white(1), same;
        static int32_t c1[300 * CTL * 2], c2[300 * CTL * 2];
        project_store_t st;
        uint8_t *raw = st.raw;
        alien_part();
        for (i = 0; i < NPAGES && strcmp(PAGES[i].title, "CAPTURA"); i++) {}
        xcheck(TSEL->p[P_ARATE] == 1 && !strcmp(track_desc(TSEL, P_ARATE)->label, "RADIO") && i < NPAGES && PAGES[i].id[1] == P_ARATE,
               "a new ALIEN part: RADIO ON (CAPTURA's KNOB 2, the ARP's RATE slot)");
        TSEL->p[P_E0] = 37; math_poll(); math_poll();
        for (k = 0; k < 3000u; k++) {                   /* (the radio's 3000 blocks, hashed: tests/alien_test.c's v1.4.1 value) */
            host_ticks += CTL * 24000000u / FS;
            if (!(k & 3u)) math_poll();
            mix_block(blk, CTL);
            for (i = 0; i < 2u * CTL; i++) h = (h ^ (uint32_t)blk[i]) * 16777619u;
        }
        printf("alien: RADIO ON, dial 37, 3000 blocks: hash %08x\n", h);
        xcheck(h == 0x475EA875u, "RADIO ON: the radio bit for bit as recorded (v1.4.9: its start built whole, its downbeat at once, v6)");
        key_down(w1); math_poll(); key_up(w1); math_poll();   /* (W1: the station now) */
        key_down(key_at(1, 10)); key_down(key_at(1, 5)); math_poll(); key_up(key_at(1, 5)); key_up(key_at(1, 10)); math_poll();
        xcheck(TSEL->p[P_ARATE] == 0 && !strcmp(ui.msg, "RADIO OFF") && al_cap_get(0, 0), "SHIFT + EVOLVE: RADIO OFF (its message), W1 kept");
        run(100, 0); math_poll(); run(2000, 0);         /* (the station's sends' tails out) */
        xcheck(run(400, &pk) == 0.0 && pk == 0 && !al_rt[0].rx, "  OFF, no key: digital silence, the receiver let go");
        TSEL->p[P_E7] = 0; TSEL->p[P_REV] = TSEL->p[P_DLY] = TSEL->p[P_CHOR] = 0;   /* (dry: no tail of the radio's in the
                                                         * second; the station the same: SPACE is no part of it) */
        for (k = 0; k < 2u; k++) {                      /* W1 played OFF, then ON (the radio choked first: a block or two
                                                         * later) */
            int32_t *c = k ? c2 : c1;
            if (k) { TSEL->p[P_ARATE] = 1; math_poll(); run(200, 0); }
            key_down(w1);
            for (i = 0; i < 300u; i++) { one(); memcpy(c + i * CTL * 2, tap_l, CTL * 4); memcpy(c + i * CTL * 2 + CTL, tap_r, CTL * 4); }
            key_up(w1); run(400, 0); math_poll();
        }
        for (k = 0, same = 0; k < 8u; k++) {           /* (its start in the ON take: k blocks later) */
            uint32_t n = 0;
            for (i = 0; i + k * CTL * 2u < 300u * CTL * 2u; i++) n += c1[i] == c2[i + k * CTL * 2u] && c1[i];
            if (n > same) { same = n; d = k; }
        }
        printf("alien: W1 OFF and ON: %u of %u samples equal and sounding (the ON take %u blocks later)\n", same, 292u * CTL * 2u, d);
        xcheck(same >= 292u * CTL * 2u * 9u / 10u, "  a capture played: the same, sample for sample, with the radio OFF and ON");
        TSEL->p[P_ARATE] = 0; math_poll(); run(200, 0); math_poll();
        key_down(w2); run(2, 0); math_poll(); run(20, 0);
        xcheck(al_rt[0].pre && al_rt[0].rx && run(200, 0) > 50.0, "  OFF, an empty W2 held: the dial's station heard (a preview)");
        key_up(w2); math_poll(); run(200, 0); math_poll();
        xcheck(al_cap_get(0, 1) && (al_cap(0, 1)->pos >> 4) == 0u && !al_rt[0].pre, "  let go: captured, from its start");
        run(100, 0); math_poll(); run(2000, 0);
        xcheck(run(200, &pk) == 0.0 && !al_rt[0].rx, "  and quiet again");
        trk_note_on(TSEL, 36u, 100); run(1, 0); math_poll(); run(40, 0);
        xcheck(al_rt[0].cap && al_rt[0].sel == 0u && run(100, 0) > 50.0, "  OFF, a step's note 36: W1 plays");
        trk_note_off(TSEL, 36u); run(2, 0); math_poll(); run(100, 0); math_poll();
        project_capture(&proj_scratch);
        xcheck(proj_pack(&st, &proj_scratch), "a project with RADIO OFF packs");
        for (i = 68; i + 5u < PROJ_STORE_SIZE; i++) if (raw[i] == 'A' && raw[i + 1] == 'L' && raw[i + 2] == 0x82u) break;
        xcheck(i + 5u < PROJ_STORE_SIZE && raw[i + 3] == 1u && !raw[i + 4], "  its mark: 'A' 'L' 0x82 1 0 (RADIO valid; an older firmware skips bytes 3, 4)");
        TSEL->p[P_ARATE] = 1;
        xcheck(proj_import(&proj_scratch, &st, sizeof st) && !project_restore_runtime(&proj_scratch) && trk[0].p[P_ARATE] == 0,
               "  loads OFF");
        raw[i + 3] = 0;                                 /* (as v1.4.1 wrote it: RADIO not there) */
        { uint32_t sum = proj_hash(raw, PROJ_STORE_SIZE - 4u); memcpy(raw + PROJ_STORE_SIZE - 4u, &sum, 4); }
        xcheck(proj_import(&proj_scratch, &st, sizeof st) && !project_restore_runtime(&proj_scratch) && trk[0].p[P_ARATE] == 1 &&
               al_cap_get(0, 0), "a v1.4 project (no RADIO bit): its ALIEN part ON, its captures kept");
        key_down(key_at(1, 10)); key_down(key_at(1, 5)); math_poll(); key_up(key_at(1, 5)); key_up(key_at(1, 10)); math_poll();
        key_down(key_at(1, 10)); key_down(key_at(1, 5)); math_poll(); key_up(key_at(1, 5)); key_up(key_at(1, 10)); math_poll();
        xcheck(TSEL->p[P_ARATE] == 1 && !strcmp(ui.msg, "RADIO ON"), "SHIFT + EVOLVE twice: RADIO ON again");
        run(400, 0);
        xcheck(run(400, &pk) > 100.0 && al_rt[0].rx, "  and the radio plays");
        al_caps_clear(0);
    }
    /* CPU: a part's block (a sung song, a talk station) against MATH's BYTE voice */
    {
        double tm, ta, tv;
        ui_power_on(); song.sel = 0; select_engine(ENGI_LOFI); frame(); solo();
        apply_preset_to(TSEL, 0); math_poll(); frame(); trk_note_on(TSEL, 60, 100); run(200, 0);
        tm = ns_block(2000);
        alien_part(); tune(dial_of(AK_VOXMUS, 0)); run(2000, 0); ta = ns_block(2000);
        alien_part(); tune(dial_of(AK_VOICE, 0)); run(2000, 0); tv = ns_block(2000);
        printf("alien: host ns a block: MATH BYTE %.0f, ALIEN SUNG SONG %.0f, TALK %.0f\n", tm, ta, tv);
        xcheck(ta < tm * 6.0 + 20000.0 && tv < tm * 6.0 + 20000.0, "CPU: an ALIEN part's block (a whole song) within 6x a MATH BYTE part's (host)");
    }
    printf("alien: %s\n", bad ? "FAILED" : "all passed");
    return bad != 0;
}
