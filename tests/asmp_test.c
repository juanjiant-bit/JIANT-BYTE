/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Juan Ignacio Antonucci (Juan Jiant) */
/* (v1.7.0) ALIEN, the formula radio played as a sampler (alien_smp.c):
 *   - the radio sounds on every song (none clips); a station's plays vary only what is safe (key, tempo, pattern),
 *     twenty of them six forms or more; a thousand over the epochs all different; a form 3 .. 8 sections;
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
    song.sel = 0; select_engine(ENGI_RADIO); frame();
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
        if (getenv("XA_MUTE")) xa_dbg = (uint32_t)atoi(getenv("XA_MUTE"));
        alien_part();
        xa_lforce = 1;                                  /* (v1.9.8: the radio heard, as on SAMPLE) */
        if (argc >= 6) song.g[G_BPM] = (int16_t)atoi(argv[5]);
        if (getenv("XA_SENDS")) { trk[0].p[P_CHOR] = (int16_t)atoi(getenv("XA_SENDS")) >> 16; trk[0].p[P_DLY] = (int16_t)(atoi(getenv("XA_SENDS")) >> 8 & 255); trk[0].p[P_REV] = (int16_t)(atoi(getenv("XA_SENDS")) & 255); }
        printf("sends CHOR %d DLY %d REV %d DIST %d FCUT %d\n", trk[0].p[P_CHOR], trk[0].p[P_DLY], trk[0].p[P_REV], trk[0].p[P_DIST], trk[0].p[P_FCUT]);
        tune(atoi(argv[2]), atoi(argv[3]));
        run_f = fopen(argv[4], "wb");
        run((uint32_t)(atoi(argc >= 7 ? argv[6] : "30") * FS / CTL));
        fclose(run_f);
        printf("asmp: rendered band %s dial %s gen %s\n", argv[2], argv[3], XA_GNAME_OF(xa_in[0].gen));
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
        printf("asmp: sampling demo, genre %s\n", XA_GNAME_OF(xa_in[0].gen));
        return 0;
    }
    if (argc >= 2 && !strcmp(argv[1], "density")) {      /* (v1.8.0, the owner: "not frantic") each song's play at its
                                                         * station: events a bar a role (the parts' roles), the chords'
                                                         * changes (bars between, median), the parts and their density */
        static xa_in_t sv;
        uint32_t g, bad = 0;
        for (g = 0; g < XA_NS; g++) {
            uint32_t bar, k, nb, ev[XA_NR] = {0}, last[XA_NR], key = 0, run = 0, iv[256], ni = 0, sb;
            char curve[80];
            xa_vc_t vc;
            const xa_song_t *sg;
            memset(&vc, 0, sizeof vc);
            xa_at(&sv, 1, g, 4242u + g, 0, 65536);
            sg = &XA_SONGS[sv.gen % XA_NS];
            vc.s = &sv; vc.vy = xa_vy(&sv);
            nb = sv.f.bars < 64u ? sv.f.bars : 64u;
            for (k = 0; k < XA_NR; k++) last[k] = ~0u;
            for (bar = 0; bar < nb; bar++) {
                uint32_t ty = sv.f.ty[xa_sec_at(&sv.f, bar, &sb)], m = XA_SMASK[ty % 10u], e = 0, st;
                vc.sty = ty; vc.hp = xa_vhp(vc.vy, ty);
                for (st = 0; st < 16u; st++) {
                    uint32_t ti = bar << 16 | st << 12;
                    for (k = 0; k < XA_NR; k++) {
                        uint32_t d;
                        if (!sg->r[k].v || !(m >> k & 1u)) continue;
                        vc.k = k; vc.r = &sg->r[k]; vc.inv = 0; vc.mo = 0;
                        d = xa_trig(&vc, ti, &last[k]);
                        if (d) { ev[k]++; e++; }
                    }
                    {                                   /* (the harmony: a chord voice's chord each beat, else the
                                                         * bass's note on each bar's downbeat; a silence no change) */
                        const xa_role_t *r = sg->r[5].v >= XV_CH && sg->r[5].nts ? &sg->r[5] : &sg->r[3];
                        uint32_t kk = 0, j, any = 0, ch = r->v >= XV_CH, at = ch ? !(st & 3u) : !st;
                        vc.k = r == &sg->r[5] ? 5u : 3u; vc.r = r; vc.inv = vc.k == 5u && r->v >= XV_CH && vc.vy ? (vc.vy >> 6 & 3u) % 3u : 0u; vc.mo = 0;
                        if (at && r->v && r->nts) {
                            for (j = 0; j < (ch ? 3u : 1u); j++) { int32_t n = xa_note(&vc, ti, j); any |= n > -64; kk = kk * 131u + (uint32_t)(n + 200); }
                            if (getenv("DENSDBG") && g == (uint32_t)atoi(getenv("DENSDBG")) && bar < 24u) printf("%u.%u:%x ", bar, st, kk & 0xFFFu);
                            if (any) { if (key && kk != key && ni < 256u) { iv[ni++] = run; run = 0; } key = kk; }
                            run += ch ? 1u : 4u;
                        }
                    }
                }
                if (!(bar & 3u) && bar / 4u < 79u) { curve[bar / 4u] = (char)('0' + (e > 9u ? 9u : e)); curve[bar / 4u + 1u] = 0; }
            }
            {   uint32_t i, j, t, med;
                for (i = 1; i < ni; i++) for (j = i; j > 0 && iv[j - 1] > iv[j]; j--) { t = iv[j]; iv[j] = iv[j - 1]; iv[j - 1] = t; }
                med = ni ? iv[ni / 2u] : 64u;            /* (beats) */
                printf("density %-6s ev/bar kick %.1f snare %.1f hat %.1f bass %.1f lead %.1f pad %.1f tex %.1f; chord every %.1f bars (median); parts ",
                       XA_GNAME_OF(sv.gen), ev[0] / (double)nb, ev[1] / (double)nb, ev[2] / (double)nb, ev[3] / (double)nb, ev[4] / (double)nb, ev[5] / (double)nb, ev[6] / (double)nb, med / 4.0);
                for (k = 0; k < sv.f.n; k++) printf("%s%s %u", k ? ", " : "", XA_SNAME[sv.f.ty[k] % 10u], sv.f.len[k]);
                printf("; density/4 bars %s\n", curve);
                bad += med < 8u;
            }
        }
        printf("density: %s\n", bad ? "a song's chords change in under 2 bars" : "every song's chords 2 bars or longer (median)");
        return bad != 0;
    }
    if (argc >= 2 && !strcmp(argv[1], "tv")) {           /* (v1.8.0) each station of band ALL: its song, its timbre (the
                                                         * roles' SYN waves: -1 their own voice) and the 20 plays' variety */
        static xa_in_t sv;
        uint32_t d, k, n;
        for (d = 0; d < 256u; d++) {
            xa_role_t rr;
            uint32_t tail = 0, *w;
            const xa_song_t *g;
            xa_at(&sv, 1, d, 777u + d, 0, 65536);
            g = &XA_SONGS[sv.gen % XA_NS];
            for (k = 0; k < XA_NR; k++) tail += XA_VOICES[g->r[k].v].sz;
            printf("tv %u %s %u", d, XA_GNAME_OF(sv.gen), xa_tv(&sv) != 0u);
            for (k = 3; k <= 5u; k++) { w = sv.u.w; printf(" %d", xa_tv(&sv) && xa_sub(g, k, xa_tv(&sv), &rr, &tail, &w, sv.u.w) && rr.v >= XV_SYN ? (int)(rr.rsv & 7u) : -1); }
            printf(" v%u,%u,%u", g->r[3].v, g->r[4].v, g->r[5].v);
            for (n = 0; n < 20u; n++) { uint32_t v = xa_vy(&sv); printf(" %x/%x/%x/%x/%x/%x/%u", v ? 1u : 0u, v >> 12 & 3u, v >> 4 & 3u, v >> 6 & 3u, v >> 8 & 3u, v >> 16 & 3u, sv.hr); sv.sid = xa_next(sv.sid); xa_mut(&sv); }
            printf("\n");
        }
        return 0;
    }
    if (argc >= 3 && !strcmp(argv[1], "direct")) {      /* (a voice's own render, no part, no FX: the templates alone) */
        static xa_in_t sv; int32_t b[32]; FILE *f = fopen(argv[2], "wb");
        alien_part();
        printf("FCUT %d FTYPE %d FRES %d DIST %d\n", trk[0].p[P_FCUT], trk[0].p[P_FTYPE], trk[0].p[P_FRES], trk[0].p[P_DIST]);
        if (getenv("XA_MUTE")) xa_dbg = (uint32_t)atoi(getenv("XA_MUTE"));
        if (getenv("XA_BPM")) song.g[G_BPM] = (int16_t)atoi(getenv("XA_BPM"));
        xa_at(&sv, 1, argc > 3 ? (uint32_t)atoi(argv[3]) : 12u, getenv("XA_SID") ? (uint32_t)atoi(getenv("XA_SID")) : 12345u, 0, 65536);
        for (k = 0; k < 44100u * (getenv("XA_SECS") ? (uint32_t)atoi(getenv("XA_SECS")) : 30u) / 32u; k++) {
            xa_run(&sv, b, 32);
            for (i = 0; i < 32u; i++) { int16_t v = (int16_t)clamp(b[i], -32768, 32767); fwrite(&v, 2, 1, f); fwrite(&v, 2, 1, f); }
            if (k % 1500u == 0u) printf("%s bar %u song %s tr %d bpm %u var %u\n", XA_SNAME[sv.f.ty[xa_sec_at(&sv.f, sv.t >> 16, &i)]], sv.t >> 16, XA_GNAME_OF(sv.gen), sv.tr, sv.bpm, sv.var);
        }
        fclose(f);
        return 0;
    }
    alien_part();
    xcheck(xa.ready, "the radio ready on the main loop (no formula compiled in the audio)");
    /* the radio: every song sounds (no part, no effects), its plays' variations too */
    {
        uint32_t g, ok = 1;
        static xa_in_t sv;
        int32_t b[32];
        xa_dbg = 128u;                                  /* (as written: no form, its variations on) */
        for (g = 0; g < XA_NS * 2u; g++) {
            double e = 0;
            int32_t pk = 0;
            xa_at(&sv, 1, g, 777u + g * 31u, 2u << 16, 65536);
            for (k = 0; k < 44100u * 6u / 32u; k++) { xa_run(&sv, b, 32); for (i = 0; i < 32u; i++) { e += (double)b[i] * b[i]; pk = b[i] > pk ? b[i] : -b[i] > pk ? -b[i] : pk; } }
            e = sqrt(e / (44100.0 * 6.0)) / 32768.0;
            printf("asmp: song %-6s key %+d bpm %u var %3u: rms %.3f peak %.2f\n", XA_GNAME_OF(sv.gen), sv.tr, sv.bpm, sv.var, e, pk / 32768.0);
            ok &= e > 0.03 && e < 0.4 && pk < 32767;
        }
        xa_dbg = 0;
        xcheck(ok, "the radio: every song sounds, in every variation, none clips");
    }
    /* variety: twenty stations in a row (BAND ALL) eight genres or more, a band's its own; twenty songs of a station six
     * forms or more, 3 .. 8 sections each; a thousand songs over the epochs, each its own */
    {
        uint32_t seen = 0, ng = 0, d, nf = 0, sigs[20], okn = 1, b2 = 1, dup = 0;
        static uint32_t sg[1000];
        xa_form_t f;
        for (d = 40; d < 60u; d++) seen |= 1u << xa_genre(1, d);
        for (k = 0; k < XA_NS; k++) ng += seen >> k & 1u;
        for (d = 0; d < 40u; d++) { uint32_t gg = xa_genre(7, d); b2 &= gg == 15u || gg == 16u || gg == 8u || gg == 2u; }
        printf("asmp: twenty stations in a row: %u songs\n", ng);
        xcheck(ng == 18u, "twenty stations in a row (BAND ALL): every song before v1.9.8 (its captures as they were)");
        for (d = 0, seen = 0; d < 40u; d++) seen |= 1u << xa_genre(8, d);
        xcheck(seen == (63u << 18 | 1u << 16), "(v1.9.8) BAND EXTREM: GLTCOR HYPRGL BREAKC AMENCR EBM HRDBAS (BRKCOR)");
        for (d = 0, seen = 0; d < 40u; d++) seen |= 1u << xa_genre(9, d);
        xcheck(seen == (63u << 24 | 1u << 15 | 1u << 2), "(v1.9.9) BAND IDM: BOCDRF DRILNB ECHRE ACIDID PLKIDM GLASS (IDM, REF02)");
        xcheck(b2, "BAND GLITCH: its stations its songs alone");
        {
            uint32_t sd = xa_seed(1, 12), sid = xa_h(sd ^ 5u);
            for (k = 0; k < 20u; k++, sid = xa_next(sid)) {
                uint32_t h = 2166136261u, n;
                xa_form(&f, sd, sid, XA_SONGS[xa_genre(1, 12)].bpm);
                okn &= f.n >= 3u && f.n <= 10u && f.bars * 240u / XA_SONGS[xa_genre(1, 12)].bpm >= 45u && f.bars * 240u / XA_SONGS[xa_genre(1, 12)].bpm <= 300u;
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
            xa_form(&f, sd, sid, XA_SONGS[xa_genre(1, 12)].bpm);
            sg[k] = xa_h(sid ^ f.key * 7u ^ f.prog * 131u ^ f.bars * 977u);
            for (n = 0; n < k; n++) dup += sg[n] == sg[k];
        }
        xcheck(!dup, "a thousand plays over ten RADIO ONs: no two the same (their identity, their form)");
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
        {   /* (v1.9.10, the owner: "record and play together, the take into the first empty pad") SAMPLE: OCT+ held + a
             * white records into the first empty pad, a white alone plays its pad, OCT- + a white erases */
            uint32_t pg, sp, fe;
            for (pg = 0; pg < NPAGES && strcmp(PAGES[pg].title, "SAMPLE"); pg++) ;
            ui.home = 0; ui.page = (uint8_t)pg; page_entered(); frame();
            seq_start(); run(50);
            for (fe = 0; fe < XA_NCAP && xa_valid(xa_cap(0, fe)); fe++) ;
            sp = xa_bps() * 8u;                          /* (two beats) */
            btn_down(B_OCTUP); frame(); key_down(white(9)); run(sp); key_up(white(9)); btn_up(B_OCTUP); frame(); run(2);
            xcheck(xa.capg == 1u && fe < XA_NCAP && xa_valid(xa_cap(0, fe)) && !xa_valid(xa_cap(0, 9u)) && xa_rec.len >= 4u,
                   "SAMPLE: OCT+ held + W10 records into the first empty pad (not W10's), its length the hold's");
            key_down(white(fe)); run(4);
            xcheck(trk[0].p[P_E4] == (int16_t)(fe + 1u) && (xa.play >> fe & 1u), "  a white alone on SAMPLE plays its pad");
            key_up(white(fe)); run(4);
            btn_down(B_OCTDN); frame(); key_down(white(fe)); run(2); key_up(white(fe)); btn_up(B_OCTDN); frame(); run(2);
            xcheck(!xa_valid(xa_cap(0, fe)), "  OCT- held + the white: its pad erased");
            seq_stop(); run(10);
            for (pg = 0; pg < NPAGES && strcmp(PAGES[pg].title, "PADS"); pg++) ;
            ui.page = (uint8_t)pg; page_entered(); frame();
        }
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
                        if (!k && !b2 && !i) d = 0;             /* (the first sample: nothing before it measured) */
                        if (b2 < 2u) jr = d > jr ? d : jr; else jm = d > jm ? d : jm;
                    }
                    if (!b2) key_up(white(0));
                }
            }
            printf("asmp: choke: the largest step at the retriggers %d, the chop's own %d\n", jr, jm);
            xcheck(jm > 0 && jr <= jm + jm / 4, "the same slot again: the one before choked (~1 ms), no click");
            run(800);
        }
        /* (v1.9.9: SLICES and PITCH's keyboard retired, P_E5 the pad's FILTER) each white its own pad, whatever P_E5 */
        {
            uint32_t sl, nsl, s1 = 1;
            int32_t sm;
            trk[0].p[P_E4] = 1; trk[0].p[P_E5] = -30; run(20);
            for (w = 0; w < 16u; w++) { uint32_t sl0 = xa_map(&trk[0], white_note(w), &sl, &nsl, &sm); s1 &= sl0 == w && sl == 0u && nsl == 1u && sm == 0; }
            xcheck(s1, "each white its pad (F2 1 .. G4 16), a FILTER on P_E5 no SLICES");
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
    /* (v1.8.0) RADIO, engine 18: v1.7.0's ALIEN (20) and the old radio's parts load as it */
    xcheck(!strcmp(ENGINES[18]->name, "RADIO") && ENGINES[18] == &ENG_RADIO && ENGINES[19] == &ENG_RADIO && ENGINES[20] == &ENG_RADIO &&
           eng_idx(20) == ENGI_RADIO && eng_idx(19) == ENGI_RADIO && eng_live(20) == ENGI_RADIO,
           "engine 18 RADIO (the formula radio as a sampler); 19 and v1.7.0 ALIEN's 20 load as it");
    xcheck(!fvm_audio_compiles, "never a formula compiled in the audio");
    /* the governor: a load past its line steps it up (one level each 16 blocks at most), each role out faded (no
     * click: the output's steps no larger than the song's own), a chop past the hard line out at once, faded; the load
     * gone, it steps down after its hold, the roles back */
    {
        uint32_t lv[4] = {0, 0, 0, 0}, b, up = 0, down = 0, guard = 0;
        int32_t jn = 0, jg = 0;
        xa_lforce = 1;                                  /* (v1.9.7: the radio heard, as on its SAMPLE page) */
        trk[0].p[P_E1] = 1; trk[0].p[P_E0] = (int16_t)(2 - 128); trk[0].p[P_E3] = 1; run(200);   /* (REF02, the heaviest) */
        for (b = 0; b < 1600u; b++) { run(1); jn = run_jump > jn ? run_jump : jn; }   /* (as long as the test) */
        xa_gtest = XG_BLK * 90u / 100u;                 /* (past XG_UP, under XG_HARD: roles out, faded) */
        for (b = 0; b < 200u; b++) { run(1); lv[xa.gov & 3u] = 1; jg = run_jump > jg ? run_jump : jg; if (getenv("XA_GDBG") && b % 10u == 0u) printf("gov %u gld %u tr %u\n", xa.gov, xa.gld, xa.tr); }
        up = xa.gov == 3u && lv[1] && lv[2];
        xa_gtest = XG_BLK * 110u / 100u;                /* (past XG_HARD: a chop out at once, faded) */
        key_down(white(0)); run(3); key_up(white(0)); run(3);
        xa_gtest = XG_BLK * 90u / 100u; run(64);
        for (b = 0, guard = 1; b < NVOICE; b++) guard &= !(xa_in[xa_vi(&trk[0], &trk[0].v[b])].on && xa_in[xa_vi(&trk[0], &trk[0].v[b])].slot < 16u);
        xa_gtest = XG_BLK * 20u / 100u;
        for (b = 0; b < 4u * XG_HOLD + 200u; b++) { run(1); jg = run_jump > jg ? run_jump : jg; }
        down = xa.gov == 0u && xa_in[0].vg[5] == 32767 && xa_in[0].vg[6] == 32767;
        xa_gtest = 0; xa_lforce = 0;
        printf("asmp: governor: the song's own largest step %d, while it stepped %d\n", jn, jg);
        xcheck(up, "the governor: a load past its line, levels 1 2 3 in turn");
        xcheck(guard, "  past the hard line: the chop out at once (its last sample faded)");
        xcheck(down, "  the load gone: back to 0 after its hold, the roles back");
        xcheck(jg <= jn + jn / 4, "  no click: its steps no larger than the song's own");
    }
    {                                                   /* (v1.9.0) HARM: FOLLOW (the project's ROOT and SCALE) / FREE */
        static xa_in_t hs;
        static const uint8_t SCS[3] = {1, 2, 0};        /* MAJ MIN CHR */
        uint32_t g, r, q, fit = 1, ton = 1, diat = 0, mv = 1, frees = 1, pitch;
        xa_cap_t *c;
        int32_t semi;
        uint32_t sl, ns;
        for (g = 0; g < XA_NS; g++) {
            const xa_song_t *sg = &XA_SONGS[g];
            uint32_t m = sg->rsv[0] | (sg->rsv[1] & 15u) << 8, tn = sg->rsv[1] >> 4, best;
            for (q = 0; q < 3u; q++)
                for (r = 0; r < 12u; r++) {
                    uint32_t sc = SCALE_MASK[SCS[q]] & 0xFFFu, u, o;
                    xa.key = (uint16_t)((((sc << r) | (sc >> (12u - r))) & 0xFFFu) | r << 12);
                    hs.gen = (uint8_t)g; hs.sid = 77u + g * 13u + r; xa_key(&hs);
                    u = (uint32_t)(hs.tr + 12) % 12u; o = xa_out(m, u, xa.key & 0xFFFu);
                    for (best = 12u, u = 0; u < 12u; u++) best = xa_out(m, u, xa.key & 0xFFFu) < best ? xa_out(m, u, xa.key & 0xFFFu) : best;
                    fit &= o == best;                    /* (the fewest notes out of the scale) */
                    if (SCS[q] == 0u) ton &= (tn + (uint32_t)(hs.tr + 12)) % 12u == r;   /* (CHR: the tonic on the ROOT) */
                    if (SCS[q] == 2u && !o) diat++;
                    if (!o && hs.hok != 0x1Fu) {         /* (a move it refuses: one that leaves the scale) */
                        for (u = 0; u < 5u; u++)
                            if (!(hs.hok >> u & 1u)) mv &= xa_out(m, (uint32_t)((int32_t)(hs.tr + 24) + (int32_t[]){5, -2, -4, -1, 2}[u]) % 12u, xa.key & 0xFFFu) > 0u;
                    }
                }
            xa.key = 0; hs.sid = 1234u + g; xa_key(&hs);  /* FREE: one of the song's keys, every move */
            for (q = 0; q < 8u && XA_TRS[q] != hs.tr; q++) {}
            frees &= q < 8u && (sg->trs >> q & 1u) && hs.hok == 0x1Fu;
        }
        printf("asmp: HARM FOLLOW, MIN: %u of %u songs x 12 roots wholly in the scale\n", diat, XA_NS * 12u);
        xcheck(fit, "HARM FOLLOW: every song, every ROOT, MAJ MIN CHR: the key with the fewest notes out of the scale");
        xcheck(ton, "  CHR: the song's tonic on the ROOT");
        xcheck(mv, "  the play's harmony and motif moves: only those leaving the scale refused");
        xcheck(frees, "HARM FREE: each play one of its song's keys, every move (as before)");
        {   /* (v1.9.9) a chop on SCL > HARMONY's chord: the key's fit moved by the chord's root (C major: IV, +5), its
             * own harmony's moves out */
            uint32_t ok = 1, sc = SCALE_MASK[1] & 0xFFFu;
            for (g = 0; g < XA_NS; g++) {
                int32_t t0;
                xa.key = (uint16_t)sc; hs.gen = (uint8_t)g; hs.sid = 99u + g; hs.rsv4 = 0; xa_key(&hs); t0 = hs.tr;
                hs.rsv4 = 0x80u | 5u; xa_key(&hs);
                ok &= ((hs.tr - t0) % 12 + 12) % 12 == 5 && (hs.hok & 7u) == 0u;
                hs.rsv4 = 0;
            }
            xa.key = 0;
            xcheck(ok, "a chop on SCL > HARMONY's chord IV: every song up its root's interval, its own moves out");
        }
        alien_part();                                   /* PITCH: the ROOT's key the capture as it was (FOLLOW), C3's (FREE) */
        c = xa_cap(0, 0); memset(c, 0, sizeof *c); c->sid = 5; c->bl = 0x80u | 1u; xa_cap_seal(c);
        trk[0].p[P_E4] = 1; trk[0].p[P_E5] = 3; trk[0].p[P_ROOT] = 2;
        xa.hfree = 0; xa_map(&trk[0], 50u, &sl, &ns, &semi); pitch = semi == 0;
        xa_map(&trk[0], 62u, &sl, &ns, &semi); pitch &= semi == 12;
        trk[0].p[P_ROOT] = 9; xa_map(&trk[0], 45u, &sl, &ns, &semi); pitch &= semi == 0;   /* (A: below C, the nearest) */
        xa.hfree = 1; trk[0].p[P_ROOT] = 2; xa_map(&trk[0], 48u, &sl, &ns, &semi); pitch &= semi == 0;
        xa.hfree = 0;
        (void)pitch;                                    /* (v1.9.9: PITCH's keyboard retired with SLICES) */
    }
    return bad ? 1 : 0;
}
