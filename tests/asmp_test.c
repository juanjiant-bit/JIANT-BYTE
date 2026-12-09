/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Juan Ignacio Antonucci (Juan Jiant) */
/* (v1.7.0) ALIEN, the formula radio played as a sampler (alien_smp.c):
 *   - its four templates compiled on the main loop (never in the audio), each within the machine's 64 instructions;
 *   - the radio sounds on every genre; twenty stations in a row span eight genres or more, twenty songs six forms or
 *     more; a thousand songs over the epochs all different; a song's form 3 .. 8 sections (and its transition);
 *   - a capture (OCT+ held + a white) re-rendered bit for bit, again and again;
 *   - a chop never touches the transport, the song, the chain, the other tracks or the radio's place;
 *   - the same slot again chokes the one before without a click; GATE lets go at key-off, ONE-SHOT plays on;
 *   - the slices on consecutive whites, PITCH the selected slot on every key;
 *   - REC of chops writes notes, never a TIE (the v1.5.1 bug); played back from the sequencer;
 *   - the captures in the project, read back;
 *   - (render mode) asmp_test render BAND DIAL FILE [BPM [SECONDS]]: the radio as 44.1 kHz stereo 16-bit raw
 *   cc -std=gnu99 -O2 -w -Ibuild/gen -Ifirmware/src -Itests tests/asmp_test.c -lm -o build/asmp */
#define UI_TEST_NO_MAIN 1
#ifndef XA_DBG
#define XA_DBG 1
#endif
#include <stdint.h>
#include "ui_test.c"
#include <math.h>

static int bad;
static void xcheck(int ok, const char *what) { printf("asmp: %-100s %s\n", what, ok ? "ok" : "FAIL"); bad += !ok; }
static FILE *run_f;
static int32_t run_pk, run_jump;
static double run(uint32_t n)
{
    int32_t o[CTL * 2];
    uint32_t i, k;
    double e = 0;
    static int32_t last;
    run_pk = 0; run_jump = 0;
    for (k = 0; k < n; k++) {
        static uint32_t c;
        if (++c % 11u == 0u) { host_ticks += 16000u; fm1_ms += 16u; ui_input(); song_poll(); }
        host_ticks += CTL * 24000000u / FS;
        mix_block(o, CTL);
        for (i = 0; i < 2u * CTL; i++) {
            int32_t d = o[i] - last;
            if (!(i & 1u)) { d = d < 0 ? -d : d; run_jump = d > run_jump ? d : run_jump; last = o[i]; }
            e += (double)o[i] * o[i]; run_pk = o[i] > run_pk ? o[i] : -o[i] > run_pk ? -o[i] : run_pk;
        }
        if (run_f) for (i = 0; i < 2u * CTL; i++) { int16_t s = (int16_t)clamp(o[i], -32768, 32767); fwrite(&s, 2, 1, run_f); }
    }
    return sqrt(e / (2.0 * n * CTL));
}
static uint32_t xa_bps(void) { return (uint32_t)(FS * 60u / (uint32_t)song.g[G_BPM] / 4u / CTL); }   /* blocks a 16th */
static void alien_part(void)
{
    uint32_t k;
    ui_power_on();
    ui_rec_prefs |= PREF_SIX >> 8; rp_apply(); trk_live = NTRK;
    song.sel = 0; select_engine(ENGI_ALIEN); frame();
    for (k = 1; k < NTRK; k++) trk[k].p[P_MUTE] = 1;
    song.master_q12 = 4096;
    run(40);
}
static void tune(int32_t band, int32_t dial) { trk[0].p[P_E1] = (int16_t)band; trk[0].p[P_E0] = (int16_t)(dial - 128); run(40); }
static uint32_t wnote(uint32_t w) { static const uint8_t W[7] = {0, 2, 4, 5, 7, 9, 11}; uint32_t d = w + 3u; return 36u + (d / 7u) * 12u + W[d % 7u] - 0u; }
/* the note of white w from F2 (41): F G A B C D E .. */
static uint32_t white_note(uint32_t w) { static const uint8_t W[7] = {5, 7, 9, 11, 12, 14, 16}; return 36u + (w / 7u) * 12u + W[w % 7u]; }
static uint32_t sig_others(void)
{
    uint32_t k, h = 2166136261u;
    for (k = 1; k < NTRK; k++) { h = fnv(h, trk[k].step, sizeof trk[k].step); h = fnv(h, trk[k].p, sizeof trk[k].p); h ^= trk[k].eng_req; }
    return fnv(h, &chain_config, sizeof chain_config);
}

int main(int argc, char **argv)
{
    uint32_t k, i;
    (void)wnote;
    if (argc >= 5 && !strcmp(argv[1], "render")) {
        alien_part();
        if (argc >= 6) song.g[G_BPM] = (int16_t)atoi(argv[5]);
        if (getenv("XA_SENDS")) { trk[0].p[P_CHOR] = (int16_t)atoi(getenv("XA_SENDS")) >> 16; trk[0].p[P_DLY] = (int16_t)(atoi(getenv("XA_SENDS")) >> 8 & 255); trk[0].p[P_REV] = (int16_t)(atoi(getenv("XA_SENDS")) & 255); }
        printf("sends CHOR %d DLY %d REV %d DIST %d FCUT %d\n", trk[0].p[P_CHOR], trk[0].p[P_DLY], trk[0].p[P_REV], trk[0].p[P_DIST], trk[0].p[P_FCUT]);
        tune(atoi(argv[2]), atoi(argv[3]));
        run_f = fopen(argv[4], "wb");
        run((uint32_t)(atoi(argc >= 7 ? argv[6] : "30") * FS / CTL));
        fclose(run_f);
        printf("asmp: rendered band %s dial %s gen %s\n", argv[2], argv[3], XA_GNAME[xa_in[0].gen]);
        return 0;
    }
    if (argc >= 3 && !strcmp(argv[1], "seqdemo")) {     /* (the sampling demo) the radio heard, four captures, then a
                                                         * 4-bar sequence of their chops (slices too) over T2's beat */
        static const uint8_t BT[16] = {36, 0, 42, 0, 38, 0, 42, 36, 0, 36, 42, 0, 38, 0, 42, 46};
        static const uint8_t SQ[64] = {41,0,0,0, 43,0,41,0, 0,0,45,0, 43,0,0,0,  41,0,0,0, 43,0,41,0, 47,47,45,0, 43,0,47,0,
                                       41,0,0,0, 43,0,41,0, 0,0,45,0, 43,0,0,0,  45,0,45,0, 47,0,41,43, 41,0,45,0, 47,47,47,47};
        track_t *t = &trk[0], *d = &trk[1];
        run_f = fopen(argv[2], "wb");
        alien_part();
        tune(argc > 3 ? atoi(argv[3]) : 4, argc > 4 ? atoi(argv[4]) : 2);
        run(10u * FS / CTL);                            /* (the radio, ten seconds) */
        t->p[P_E2] = 0;                                 /* (LEN a beat) */
        for (k = 0; k < 4u; k++) { xa_capture(0, k); run(FS / CTL); }
        t->p[P_E1] = 0; t->p[P_E3] = 1; run(FS / CTL / 4u);   /* (RADIO OFF: the chops alone, ONE-SHOT) */
        d->p[P_MUTE] = 0;
        for (k = 0; k < NSTEP; k++) { step_clear(&t->step[k]); step_clear(&d->step[k]); }
        for (k = 0; k < 64u; k++) {
            if (SQ[k]) { t->step[k].time = ST_NOTE; t->step[k].n = 1; t->step[k].note[0] = (uint8_t)(SQ[k] + 0u); t->step[k].vel = 100; }
            if (BT[k % 16u]) { d->step[k].time = ST_NOTE; d->step[k].n = 1; d->step[k].note[0] = BT[k % 16u]; d->step[k].vel = 100; }
        }
        t->p[P_SLEN] = 64; d->p[P_SLEN] = 64;
        seq_start(); run(xa_bps() * 64u * 3u); seq_stop(); run(FS / CTL);
        fclose(run_f);
        printf("asmp: sampling demo, genre %s\n", XA_GNAME[xa_in[0].gen]);
        return 0;
    }
    if (argc >= 3 && !strcmp(argv[1], "direct")) {      /* (a voice's own render, no part, no FX: the templates alone) */
        static xa_in_t sv; int32_t b[32]; FILE *f = fopen(argv[2], "wb");
        alien_part();
        printf("FCUT %d FTYPE %d FRES %d DIST %d\n", trk[0].p[P_FCUT], trk[0].p[P_FTYPE], trk[0].p[P_FRES], trk[0].p[P_DIST]);
        if (getenv("XA_MUTE")) xa_dbg = (uint32_t)atoi(getenv("XA_MUTE"));
        if (getenv("XA_BPM")) song.g[G_BPM] = (int16_t)atoi(getenv("XA_BPM"));
        xa_at(&sv, 1, argc > 3 ? (uint32_t)atoi(argv[3]) : 12u, 12345, 0, 65536);
        for (k = 0; k < 44100u * (getenv("XA_SECS") ? (uint32_t)atoi(getenv("XA_SECS")) : 30u) / 32u; k++) {
            xa_run(&sv, b, 32);
            for (i = 0; i < 32u; i++) { int16_t v = (int16_t)clamp(b[i], -32768, 32767); fwrite(&v, 2, 1, f); fwrite(&v, 2, 1, f); }
            if (k % 1500u == 0u) printf("%s bar %u ages %u %u %u g %d %d %d %d %d %d\n", XA_SNAME[sv.f.ty[xa_sec_at(&sv.f, sv.t >> 16, &i)]], sv.t >> 16, sv.x - sv.hx[0], sv.x - sv.hx[1], sv.x - sv.hx[2], sv.g[0], sv.g[1], sv.g[2], sv.g[3], sv.g[4], sv.g[5]);
        }
        fclose(f);
        return 0;
    }
    if (argc >= 2 && !strcmp(argv[1], "cc")) {
        static gq_work_t w; fvm_err_t er;
        for (k = 0; k < XA_NT; k++) {
            const char *tx = str_nth(XA_TPL, k);
            uint32_t n = (uint32_t)strlen(tx), rc = fvm_compile(&w.cc, FVM_FULL(&w.pg), tx, n, &er);
            printf("template %u: rc %u at %u (%.20s) n %u states %u depth %u\n", k, rc, er.pos, tx + er.pos, w.pg.p.n, w.pg.p.nstate, w.pg.p.depth);
        }
        return 0;
    }
    alien_part();
    {
        uint32_t ok = 1;
        uint32_t tot = 0;
        for (k = 0; k < XA_NT; k++) { printf("asmp: template %u: %u instructions, %u states\n", k, xa_prg[k].n, xa_prg[k].nstate); ok &= xa_prg[k].n > 4u && xa_prg[k].nstate <= xa_stn(XA_TE(k)); tot += xa_prg[k].n; }
        printf("asmp: %u instructions in all\n", tot);
        xcheck(xa.ready && ok, "the ten element templates compiled on the main loop (their states in the voice)");
    }
    /* the radio: every genre sounds (the templates alone, no part, no effects) */
    {
        uint32_t g, ok = 1;
        static xa_in_t sv;
        int32_t b[32];
        for (g = 0; g < XA_NG; g++) {
            double e = 0;
            xa_at(&sv, 1, g, 777u + g, 2u << 16, 65536);
            for (k = 0; k < 44100u * 6u / 32u; k++) { xa_run(&sv, b, 32); for (i = 0; i < 32u; i++) e += (double)b[i] * b[i]; }
            e = sqrt(e / (44100.0 * 6.0)) / 32768.0;
            printf("asmp: genre %-7s rms %.3f\n", XA_GNAME[g], e);
            ok &= e > 0.01 && e < 0.7;
        }
        xcheck(ok, "the radio: every genre sounds, none clips");
    }
    /* variety: twenty stations in a row (BAND ALL) eight genres or more, a band's its own; twenty songs of a station six
     * forms or more, 3 .. 8 sections each; a thousand songs over the epochs, each its own */
    {
        uint32_t seen = 0, ng = 0, d, nf = 0, sigs[20], okn = 1, b2 = 1, dup = 0;
        static uint32_t sg[1000];
        xa_form_t f;
        for (d = 40; d < 60u; d++) seen |= 1u << xa_genre(1, d);
        for (k = 0; k < XA_NG; k++) ng += seen >> k & 1u;
        for (d = 0; d < 40u; d++) { uint32_t gg = xa_genre(5, d); b2 &= gg == 11u || gg == 12u || gg == 16u || gg == 17u || gg == 15u; }
        printf("asmp: twenty stations in a row: %u genres\n", ng);
        xcheck(ng >= 8u, "twenty stations in a row (BAND ALL): eight genres or more");
        xcheck(b2, "BAND CLUB: its stations its genres alone");
        {
            uint32_t sd = xa_seed(1, 12), sid = xa_h(sd ^ 5u);
            for (k = 0; k < 20u; k++, sid = xa_next(sid)) {
                uint32_t h = 2166136261u, n;
                xa_form(&f, sd, sid, XA_GEN[xa_genre(1, 12)].bpm);
                okn &= f.n >= 3u && f.n <= 10u && f.bars * 240u / XA_GEN[xa_genre(1, 12)].bpm >= 45u && f.bars * 240u / XA_GEN[xa_genre(1, 12)].bpm <= 300u;
                for (n = 0; n < f.n; n++) if (f.ty[n] < XS_STATIC) h = (h ^ f.ty[n]) * 16777619u;
                for (n = 0; n < nf && sigs[n] != h; n++) {}
                if (n == nf) sigs[nf++] = h;
            }
        }
        printf("asmp: twenty songs: %u forms\n", nf);
        xcheck(nf >= 6u && okn, "twenty songs of a station: six forms or more, 3 .. 8 sections (and the transition), about 1 .. 4 minutes");
        for (k = 0; k < 1000u; k++) {                   /* (ten epochs, a hundred songs each: RADIO ON ten times) */
            uint32_t sd = xa_seed(1, 12), sid = xa_h(sd ^ xa_h((k / 100u) * 0x9E3779B1u + 140u)), n;
            for (n = 0; n < k % 100u; n++) sid = xa_next(sid);
            xa_form(&f, sd, sid, XA_GEN[xa_genre(1, 12)].bpm);
            sg[k] = xa_h(sid ^ f.key * 7u ^ f.prog * 131u ^ f.bars * 977u);
            for (n = 0; n < k; n++) dup += sg[n] == sg[k];
        }
        xcheck(!dup, "a thousand songs over ten RADIO ONs: no two the same (template, constants)");
    }
    /* the sampler */
    {
        uint32_t c0, ok, h1 = 0, h2 = 0, rt0, song0, sig0, playing0, tick0, sid0, w;
        static xa_in_t r0;
        int32_t o[CTL * 2];
        tune(1, 12); run(200);
        btn_down(B_OCTUP); frame(); key_down(white(0)); run(2); key_up(white(0)); btn_up(B_OCTUP); frame(); run(2);
        xcheck(xa_valid(xa_cap(0, 0)) && xa_cap(0, 0)->dial == 12u, "OCT+ held + W1: what plays captured into slot 1 (12 B: its song, bar, step)");
        btn_down(B_OCTUP); frame(); key_down(white(2)); run(2); key_up(white(2)); btn_up(B_OCTUP); frame(); run(2);
        btn_down(B_OCTDN); frame(); key_down(white(2)); run(2); key_up(white(2)); btn_up(B_OCTDN); frame(); run(2);
        xcheck(!xa_valid(xa_cap(0, 2)), "OCT- held + W3: its capture erased");
        /* a chop never touches the transport, the song, the other tracks or the radio's place */
        seq_start(); run(50);
        r0 = xa_in[0]; sig0 = sig_others(); playing0 = song.playing; song0 = chain.row; tick0 = song.tick; sid0 = xa_in[0].sid;
        key_down(white(0)); run(30); key_up(white(0)); run(30);
        for (k = 0; k < 60u * CTL / 32u; k++) xa_run(&r0, 0, 32);
        xcheck(song.playing == playing0 && song.tick > tick0 && chain.row == song0 && sig_others() == sig0,
               "a chop played: the transport, the song, the chain, the other tracks untouched");
        xcheck(xa_in[0].t == r0.t && xa_in[0].sid == r0.sid && xa_in[0].sid == sid0, "  and the radio's place: as if no chop had played");
        seq_stop(); run(10);
        /* bit for bit: the radio off, the chop twice */
        trk[0].p[P_E1] = 0; trk[0].p[P_E3] = 1; for (k = 0; k < 4u; k++) trk[0].p[P_DIST + k] = 0; run(2000);
        for (w = 0; w < 2u; w++) {
            uint32_t hh = 2166136261u;
            key_down(white(0)); run(1); key_up(white(0));
            for (k = 0; k < 200u; k++) { fx_stems = 1; mix_block(o, CTL); fx_stems = 0; hh = fnv(hh, stem_buf[0], CTL * sizeof stem_buf[0][0]); host_ticks += CTL * 24000000u / FS; }
            run(3000);                                  /* (the first at its end: no choke's tail in the second) */
            if (w) h2 = hh; else h1 = hh;
        }
        xcheck(h1 == h2 && h1 != fnv(2166136261u, o, 0), "a capture played twice: the same samples, bit for bit (no audio kept, the formulas)");
        {   /* the capture re-rendered alone: the same every time */
            static xa_in_t a1, a2;
            const xa_cap_t *c = xa_cap(0, 0);
            int32_t b1[32], b2[32];
            ok = 1;
            xa_at(&a1, c->bl & 7u, c->dial, c->sid, (uint32_t)c->bar << 16, 65536);
            xa_at(&a2, c->bl & 7u, c->dial, c->sid, (uint32_t)c->bar << 16, 65536);
            for (k = 0; k < 2000u; k++) { xa_run(&a1, b1, 32); xa_run(&a2, b2, 32); ok &= !memcmp(b1, b2, sizeof b1); }
            xcheck(ok, "a capture re-rendered from its place: bit-exact");
        }
        /* GATE and ONE-SHOT */
        trk[0].p[P_E3] = 0; run(10);
        key_down(white(0)); run(10); key_up(white(0)); run(4);
        c0 = 0; for (k = 0; k < NVOICE; k++) c0 += trk[0].v[k].active;
        xcheck(c0 == 0u, "GATE: let go, the chop ends");
        trk[0].p[P_E3] = 1; run(10);
        key_down(white(0)); run(10); key_up(white(0)); run(4);
        c0 = 0; for (k = 0; k < NVOICE; k++) c0 += trk[0].v[k].active;
        xcheck(c0 == 1u, "ONE-SHOT: let go, it plays on to its end");
        run(800);
        /* choke: the same slot again, the one before out in ~1 ms, no click: the part's own steps between samples at
         * the retriggers no larger than the chop's own */
        {
            int32_t jm = 0, jr = 0, last = 0, d;
            uint32_t b2;
            key_down(white(0)); run(1); key_up(white(0)); run(40);
            for (k = 0; k < 6u; k++) {
                key_down(white(0));
                for (b2 = 0; b2 < 40u; b2++) {
                    fx_stems = 1; mix_block(o, CTL); fx_stems = 0; host_ticks += CTL * 24000000u / FS;
                    for (i = 0; i < CTL; i++) {
                        d = stem_buf[0][i] - last; d = d < 0 ? -d : d; last = stem_buf[0][i];
                        if (b2 < 2u) jr = d > jr ? d : jr; else jm = d > jm ? d : jm;
                    }
                    if (!b2) key_up(white(0));
                }
            }
            printf("asmp: choke: the largest step at the retriggers %d, the chop's own %d\n", jr, jm);
            xcheck(jm > 0 && jr <= jm + jm / 4, "the same slot again: the one before choked (~1 ms), no click");
            run(800);
        }
        /* the slices on consecutive whites, PITCH on every key */
        {
            uint32_t sl, nsl, s1 = 1;
            int32_t sm;
            trk[0].p[P_E4] = 1; trk[0].p[P_E5] = 1; run(20);
            for (w = 0; w < 8u; w++) { uint32_t sl0 = xa_map(&trk[0], white_note(w), &sl, &nsl, &sm); s1 &= sl0 == w / 4u && sl == w % 4u && nsl == 4u; }
            trk[0].p[P_E5] = 2; run(20);
            for (w = 0; w < 8u; w++) { uint32_t sl0 = xa_map(&trk[0], white_note(w), &sl, &nsl, &sm); s1 &= sl0 == 0u && sl == w && nsl == 8u; }
            xcheck(s1, "SLICES 4 / 8: the slot's slices on consecutive whites (then the next slot's)");
            trk[0].p[P_E5] = 3; run(20);
            s1 = xa_map(&trk[0], 60u, &sl, &nsl, &sm) == 0u && sm == 12 && xa_map(&trk[0], 47u, &sl, &nsl, &sm) == 0u && sm == -1;
            xcheck(s1, "PITCH: the selected slot on every key, from C3");
            key_down(white(7)); run(2);
            for (k = 0, s1 = 0; k < NVOICE; k++) s1 |= trk[0].v[k].active && xa_in[xa_vi(&trk[0], &trk[0].v[k])].ratio > 65536;
            key_up(white(7)); run(400);
            xcheck(s1, "  a higher key plays it faster and higher (a sampler's keyboard)");
            trk[0].p[P_E5] = 0; run(20);
        }
        /* REC: notes, never a TIE (the v1.5.1 bug); played back from the sequencer */
        {
            uint32_t ties = 0, nn = 0, bps = xa_bps() + 1u, played = 0;
            trk[0].p[P_E3] = 0;
            for (k = 0; k < NSTEP; k++) step_clear(&trk[0].step[k]);
            trk[0].p[P_SLEN] = 16;
            song.rec = 1; seq_start(); run(bps * 2u);
            key_down(white(0)); run(bps * 3u); key_up(white(0)); run(2);
            key_down(white(1)); run(bps / 2u); key_up(white(1));
            run(bps * 10u);
            song.rec = 0; seq_stop(); run(4);
            for (k = 0; k < 16u; k++) { ties += trk[0].step[k].time == ST_TIE; nn += trk[0].step[k].n; }
            printf("asmp: REC: %u notes, %u TIE steps\n", nn, ties);
            xcheck(nn == 2u && !ties, "REC of chops: their notes (slot, step, length), never a TIE");
            seq_start();
            for (k = 0; k < bps * 16u; k++) { run(1); for (i = 0; i < NVOICE; i++) played |= trk[0].v[i].active && xa_in[xa_vi(&trk[0], &trk[0].v[i])].slot == 0u; }
            seq_stop(); run(10);
            xcheck(played, "  played back by the sequencer: the chop of slot 1 on its step");
        }
        /* the project keeps them */
        {
            static xa_cap_t keep[XA_NCAP];
            memcpy(keep, xa_caps, sizeof keep);
            ok = !project_save(3);
            memset(xa_caps, 0, sizeof xa_caps);
            project_load(3); run(10);
            xcheck(ok && !memcmp(keep, xa_caps, sizeof keep), "the project: the captures saved and read back (its 'A' 'X' 1)");
        }
        (void)rt0;
    }
    /* an old project's ALIEN part (engine 18) is RADIO */
    xcheck(!strcmp(ENGINES[18]->name, "RADIO") && ENGINES[ENGI_ALIEN] == &ENG_ALIEN && !strcmp(ENG_ALIEN.name, "ALIEN"),
           "engine 18 RADIO (an old ALIEN part plays as it was), 20 the new ALIEN");
    xcheck(!fvm_audio_compiles, "never a formula compiled in the audio");
    return bad ? 1 : 0;
}
