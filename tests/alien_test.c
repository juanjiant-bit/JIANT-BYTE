/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Juan Ignacio Antonucci (Juan Jiant) */
/* (v1.6.0) ALIEN, the radio B (eng_alien.c, alien_comp.c): the radio composes and the system's engines play it.
 *   - the composer: a station (style, seed) the same tracks, sounds, sections and rows byte for byte, another seed
 *     another; every style: the ALIEN part kept, its roles on the other live tracks (the rest silent), four sections
 *     stored, rows, its tempo; every pitched note in the key (IDM: chromatic allowed); the drum bars repeating (bar 3 bar
 *     1's), the lead's two-bar unit heard again (bars 3-4 bars 1-2's in the groove); breakcore's bass a sub (under B1),
 *     the kick on the key's root; the eight styles' songs as recorded (a change to the composer records them again);
 *   - the radio (the main loop as the device runs it, a pass each ~16 ms): the dial turned on an ALIEN part, the band's
 *     static at once, the station written once the dial rests and played from its first row, its downbeat whole; RADIO
 *     OFF: the project as it was before the radio (its steps byte for byte), stopped; KEEP: the station stays, RADIO
 *     OFF then nothing; SEEK > the next style, NEXT the next station;
 *   - the captures (4 B: style, seed, row, version): an empty white tapped captures the station playing, pressed later
 *     it plays it again (the same tracks); OCT- / SHIFT + white erases; the project keeps them (packed, read back);
 *     a v1.4 .. v1.5.0 capture (128 B) read as the nearest style with its seed; a damaged one dropped;
 *   - never a formula compiled in the audio
 *   - REC + the whites (the captures): nothing written as notes, nothing held (the radio B's whites tune stations)
 *   - (the field report on the radio A) its tracks ordinary tracks: muted, silent while the rows go by (song_play.c: the
 *     player's mutes kept over the rows); a sound edited, kept; the ALIEN part made another engine (the picker, a
 *     preset) or another project opened: the radio off, stopped, every note let go, the static down; steps erased, silent
 *   cc -std=gnu99 -O2 -w -Ibuild/gen -Ifirmware/src -Itests tests/alien_test.c -lm -o build/alien */
#define UI_TEST_NO_MAIN 1
#include <stdint.h>
#include "ui_test.c"
#include <math.h>

static int bad;
static void xcheck(int ok, const char *what) { printf("alien: %-100s %s\n", what, ok ? "ok" : "FAIL"); bad += !ok; }
static double run_e;
static int32_t run_pk;
/* n blocks of the mix, the main loop between them (ui_input: math_poll -> al_poll; song_poll) each 11 (~16 ms) */
static double run(uint32_t n)
{
    int32_t o[CTL * 2];
    uint32_t i, k;
    double e = 0;
    run_pk = 0;
    for (k = 0; k < n; k++) {
        static uint32_t c;
        if (++c % 11u == 0u) { host_ticks += 16000u; fm1_ms += 16u; ui_input(); song_poll(); }
        host_ticks += CTL * 24000000u / FS;
        mix_block(o, CTL);
        for (i = 0; i < 2u * CTL; i++) { e += (double)o[i] * o[i]; run_pk = o[i] > run_pk ? o[i] : -o[i] > run_pk ? -o[i] : run_pk; }
    }
    return run_e = sqrt(e / (2.0 * n * CTL));
}
static double dbfs(double r) { return 20.0 * log10(r / 32768.0 + 1e-12); }
static uint32_t trk_sig(uint32_t from)                  /* the tracks' steps and sounds from track from */
{
    uint32_t k, h = 2166136261u;
    for (k = from; k < NTRK; k++) { h = fnv(h, trk[k].step, sizeof trk[k].step); h = fnv(h, trk[k].p, sizeof trk[k].p); h ^= trk[k].eng_req * 131u; }
    return h;
}
static uint32_t song_sig(void)                          /* the tracks, the rows, the four sections */
{
    uint32_t h = trk_sig(0), s;
    h = fnv(h, &chain_config, sizeof chain_config);
    for (s = 0; s < 4u; s++) h = fnv(h, proj_slot[s].raw, sizeof proj_slot[s].raw);
    return h;
}
static void radio_part(void)                            /* T1 an ALIEN part, selected, six tracks */
{
    ui_power_on();
    ui_rec_prefs |= PREF_SIX >> 8; rp_apply(); trk_live = NTRK;
    song.sel = 0; select_engine(ENGI_RADIO); frame();
    song.master_q12 = 4096;
    run(22);
}
/* n blocks as run(), each track's stem energy summed into stE[] (fx_stems: the parts apart) */
static double stE[NTRK];
static void run_stems(uint32_t n)
{
    uint32_t k, i;
    memset(stE, 0, sizeof stE);
    for (k = 0; k < n; k++) {
        fx_stems = 1; run(1); fx_stems = 0;
        for (i = 0; i < NTRK; i++) { uint32_t j; for (j = 0; j < CTL; j++) stE[i] += (double)stem_buf[i][j] * stem_buf[i][j]; }
    }
}
static uint32_t steps_all(void) { uint32_t k, h = 2166136261u; for (k = 0; k < NTRK; k++) h = fnv(h, trk[k].step, sizeof trk[k].step); return h; }
static uint32_t voices_on(void) { uint32_t k, v, n = 0; for (k = 0; k < NTRK; k++) for (v = 0; v < NVOICE; v++) n += trk[k].v[v].active; return n; }
static uint32_t wkey(uint32_t w) { uint32_t k; for (k = 0; k < 27u; k++) if (!key_black(k) && key_place(k) == w) return k; return 0; }
static uint32_t black_of(uint32_t ev) { uint32_t k; for (k = 0; k < 27u; k++) if (AL_BK[k] == ev) return k; return 0; }
static void key(uint32_t k) { al_kb(k, &trk[0], 1); run(12); al_kb(k, &trk[0], 0); run(12); }
static void dial(int32_t d) { trk[0].p[P_E0] = (int16_t)d; }
static void tune_in(int32_t d)                          /* the dial on a station, played */
{
    uint32_t i;
    dial(d);
    for (i = 0; i < 800u && (al.pend || !chain.running); i++) run(1);
}
/* the songs' fingerprint as recorded: the eight styles' station 8 */
#define RB_SONGS 0x0f09e0ddu

int main(void)
{
    uint32_t s, k, i;
    /* the composer */
    {
        uint32_t h1, h2, h3, all = 2166136261u, okall = 1, inkey = 1, drep = 1, lrep = 1, sub = 1, kick = 1, slots = 1, roles = 1;
        radio_part();
        (void)rb_make(3, 5); h1 = song_sig();
        (void)rb_make(3, 5); h2 = song_sig();
        (void)rb_make(3, 6); h3 = song_sig();
        xcheck(h1 == h2, "a station (style, seed): the same tracks, sounds, sections and rows, byte for byte");
        xcheck(h3 != h1, "another seed: another song");
        for (s = 0; s < AL_NSTY; s++)
            for (uint32_t sd = 0; sd < 32u; sd += 7u) {
                const rb_sty_t *S = &RB_STY[s];
                uint32_t n = rb_make(s, sd), sk, dt, lt, bt;
                okall &= trk[0].eng_req == ENGI_RADIO && n >= 7u && n == chain_config.count && song.g[G_BPM] >= S->bpm_lo && song.g[G_BPM] <= S->bpm_hi;
                dt = gs.trk_of[RL_DRUM]; lt = gs.trk_of[RL_LEAD]; bt = gs.trk_of[RL_BASS];
                roles &= (S->drum == DM_NONE) == (dt >= NTRK) && bt < NTRK && gs.trk_of[RL_PAD] < NTRK;
                for (k = 1; k < NTRK; k++) roles &= gs.role[k] < 6u || trk[k].p[P_MUTE];
                if (s == 5u) kick &= dx_kit[DV_KICK].a[DXP_PITCH] == ((uint32_t)gs.root < 4u ? (uint32_t)gs.root + 12u : (uint32_t)gs.root) * 4u / 3u;
                for (sk = 0; sk < 4u; sk++) {
                    slots &= section_load(sk) == 0;
                    for (k = 1; k < NTRK; k++) {
                        const track_t *t = &trk[k];
                        uint32_t m = scale_mask(t) & 0xFFFu;
                        if (gs.role[k] >= 6u || gs.role[k] == RL_DRUM || (RB_FLAGS[s] & RF_CHROM)) continue;
                        for (i = 0; i < 64u; i++)
                            for (uint32_t j = 0; j < t->step[i].n && t->step[i].time == ST_NOTE; j++)
                                inkey &= m >> ((t->step[i].note[j] + 12u - (uint32_t)t->p[P_ROOT]) % 12u) & 1u;
                    }
                    if (dt < NTRK) drep &= !memcmp(&trk[dt].step[32], &trk[dt].step[0], 16u * sizeof(step_t));
                    if (lt < NTRK && sk == SK_B) lrep &= !memcmp(&trk[lt].step[32], &trk[lt].step[0], 32u * sizeof(step_t));
                    if (s == 5u) for (i = 0; i < 64u; i++) sub &= trk[bt].step[i].time != ST_NOTE || trk[bt].step[i].note[0] <= S->blo + 7u;
                }
                if (sd == 7u) all = fnv(all ^ s, &chain_config, sizeof chain_config) ^ song_sig();
            }
        xcheck(okall, "every style, five stations: the ALIEN part kept, 7 rows or more, the tempo the style's");
        xcheck(roles, "  its roles on the other tracks (drums but AMBIENT, bass, chords), the rest silent");
        xcheck(slots, "  its four sections stored (A intro, B groove, C break, D drop)");
        xcheck(inkey, "  every pitched note in its key (IDM: chromatic notes allowed)");
        xcheck(drep, "  the drum bars repeating: bar 3 bar 1's in every section");
        xcheck(lrep, "  the lead's two-bar unit (call, answer) heard twice in the groove");
        xcheck(sub, "  BREAKCORE: the bass a sub (no note over B1 + the style's room)");
        xcheck(kick, "  BREAKCORE: the kick's PITCH on the key's root (E1 .. D#2)");
        printf("alien: the eight styles' songs (station 8): %08x\n", all);
        if (RB_SONGS) xcheck(all == RB_SONGS, "the eight styles' songs as recorded, byte for byte");
    }
    /* the radio, as the device runs it */
    {
        uint32_t before, written, ok, k1;
        double st, first;
        radio_part();
        trk[1].step[0].time = ST_NOTE; trk[1].step[0].n = 1; trk[1].step[0].note[0] = 60;   /* (the project: a note on T2) */
        before = trk_sig(1);
        dial(-128 + 3 * (int32_t)AL_NST + 7);           /* TECHNO 8 */
        run(44);                                        /* (~64 ms: on its way) */
        st = dbfs(run_e);
        xcheck(al.on && al.pend && st > -45.0, "the dial turned: the radio on, the band's static at once (a station on its way)");
        for (i = 0; i < 400u && !chain.running; i++) run(1);
        first = dbfs(run(8));
        printf("alien: static %.1f dBFS, the station played after %u ms of rest, its first 12 ms %.1f dBFS\n", st, AL_REST, first);
        xcheck(chain.running && chain.row == 0u && first > -30.0, "  the station written once the dial rests, played from its first row, its downbeat whole");
        written = trk_sig(1);
        xcheck(written != before && trk[0].eng_req == ENGI_RADIO && al.sty == 3u && al.seed == 7u, "  what plays is what is written: the other tracks the station's, T1 the ALIEN part");
        run(2000);
        xcheck(fvm_audio_compiles == 0u, "  never a formula compiled in the audio (the radio's MATH parts made on the main loop)");
        key(black_of(AE_SHIFT) * 0u + wkey(2));       /* (W3: an empty white, the radio on: captured) */
        k1 = al_caps_mask(0);
        xcheck(k1 == 4u && al_cap(0, 2)->sty == 3u && al_cap(0, 2)->seed == 7u && (al_cap(0, 2)->ver >> 4) == AL_VER,
               "a white tapped (empty): the station captured (4 B: style, seed, row, version)");
        al_kb(black_of(AE_SHIFT), &trk[0], 1); key(black_of(AE_NEXT)); al_kb(black_of(AE_SHIFT), &trk[0], 0); run(30);   /* RADIO OFF */
        xcheck(!al.on && !chain.running && trk_sig(1) == before, "SHIFT + NEXT (RADIO OFF): the project as it was before the radio, byte for byte, stopped");
        xcheck(al_caps_mask(0) == 4u, "  the captures kept");
        key(wkey(2));                                  /* the capture: the station again */
        for (i = 0; i < 600u && !chain.running; i++) run(1);
        xcheck(chain.running && al.sty == 3u && al.seed == 7u && trk_sig(1) == written, "the capture pressed: its station written and played again, the same tracks");
        key(black_of(AE_SEEKU)); for (i = 0; i < 600u && (al.pend || !chain.running); i++) run(1);
        ok = al.sty == 4u && al.seed == 7u && chain.running;
        key(black_of(AE_NEXT)); for (i = 0; i < 600u && (al.pend || !chain.running); i++) run(1);
        xcheck(ok && al.sty == 4u && al.seed == 8u, "SEEK >: the next style's station; NEXT: the next station");
        key(black_of(AE_KEEP)); run(30);
        written = trk_sig(1);
        xcheck(!al.on && chain.running && trk_sig(1) == written, "KEEP: the station kept (the project now), still playing");
        al_kb(black_of(AE_SHIFT), &trk[0], 1); key(wkey(2)); al_kb(black_of(AE_SHIFT), &trk[0], 0); run(4);
        xcheck(al_caps_mask(0) == 0u, "SHIFT + a white: its capture erased");
    }
    /* (the field report on the radio A: "can't mute the track, can't edit the sound, changing the preset it's stuck on
     * notes, can't erase notes") the radio B's tracks are ordinary tracks: muted, silent through the rows; a sound edited,
     * kept through the rows; the ALIEN part's engine changed, a project or a preset loaded: the radio's music stopped, its
     * static and every note let go; its steps erased, silent */
    {
        uint32_t k, b, r, ok = 1, n;
        radio_part();
        tune_in(-128 + 2 * (int32_t)AL_NST + 4);       /* DEEP HOUSE 5 */
        b = gs.trk_of[RL_BASS]; r = gs.trk_of[RL_DRUM];
        run_stems(600);
        xcheck(chain.running && b < NTRK && r < NTRK && stE[b] > 1e6 && stE[r] > 1e6, "a station playing: its bass and its drums sounding");
        trk[b].p[P_MUTE] = 1; trk[r].p[P_MUTE] = 1;
        run(300);                                       /* (the mute's own fade, the stem's FX tail) */
        for (k = 0; k < 24u; k++) { run_stems(500); ok &= stE[b] < 1e6 && stE[r] < 1e6; if (getenv("AL_DBG")) printf("  row %u bass %.0f drums %.0f\n", (unsigned)chain.row, stE[b], stE[r]); }   /* (~17 s: rows go by) */
        xcheck(ok && chain.running && trk[b].p[P_MUTE] && trk[r].p[P_MUTE], "  its bass and its drums muted: silent, the rows going by (MUTE kept)");
        trk[b].p[P_MUTE] = 0; trk[r].p[P_MUTE] = 0;
        n = gs.trk_of[RL_PAD] < NTRK ? gs.trk_of[RL_PAD] : b;
        trk[n].p[P_FCUT] = 11; trk[n].p[P_REV] = 3;
        for (k = 0; k < 8u; k++) run(500);
        xcheck(trk[n].p[P_FCUT] == 11 && trk[n].p[P_REV] == 3, "  a sound edited on one of its tracks (CUT, REV): kept, the rows going by");
        set_engine_of(&trk[0], ENGI_WAVE); run(40);
        xcheck(!al.on && !al.pend && !chain.running && !song.playing, "the ALIEN part made WAVE: the radio off, its music stopped");
        run(400);
        xcheck(voices_on() == 0u && al_au.lvl <= 64 && (run(3000), dbfs(run(100))) < -75.0, "  every note let go, the static down, silence (the FX's tails out)");
        radio_part();
        tune_in(-128 + 5 * (int32_t)AL_NST + 2);       /* BREAKCORE 3 */
        run(300);
        transport_req = 2; run(40);                     /* (STOP: SAVE > PROJECT asks for it) */
        xcheck(!song_open(2), "  STOP, SAVE > PROJECT 3 opened");
        run(400);
        xcheck(!al.on && !al.pend && !chain.running && voices_on() == 0u && (run(3000), dbfs(run(100))) < -75.0,
               "a project opened after the radio: the radio off (RADIO OFF no more its), stopped, every note let go");
        radio_part();
        tune_in(-128 + 5 * (int32_t)AL_NST + 2);
        run(300);
        song.sel = 0; set_engine_of(&trk[0], ENGI_DRUM); apply_preset(3); run(40);
        run(400);
        xcheck(!al.on && !chain.running && voices_on() == 0u, "  a preset loaded on the ALIEN part (another engine's): the same");
        radio_part();
        tune_in(-128 + 2 * (int32_t)AL_NST + 4);
        key(black_of(AE_KEEP)); run(30);
        b = gs.trk_of[RL_BASS];
        transport_req = 2; run(40);
        for (k = 0; k < NSTEP; k++) step_clear(&trk[b].step[k]);
        song.sel = (uint8_t)b; frame();
        transport_req = 1; ui_input(); run_stems(800);
        xcheck(stE[b] < 1e6, "  KEEP, stopped, the bass's steps erased (SEQ's CLEAR): PLAY, the bass silent");
    }
    /* (the field report on v1.5.0: "REC + the whites writes held notes, not what was played") the radio B's whites are
     * its captures, a station each (a whole song written again), not notes: REC writes nothing for them, on the ALIEN
     * part or any other, and nothing is left held; a capture pressed under REC still tunes its station in */
    {
        uint32_t k, sig, ok = 1, i;
        radio_part();
        chain_config.count = 0; live.mode = 0; chain.kept = 0; chain.ended = 0;   /* (no song: the earlier station's rows
                                                         * and the music kept before it not brought back) */
        trk[1].step[0].time = ST_NOTE; trk[1].step[0].n = 1; trk[1].step[0].note[0] = 60;
        song.rec = 1; transport_req = 1; run(30);
        sig = steps_all();
        for (k = 0; k < 6u; k++) {                      /* (empty whites: short taps and long holds, on and off the steps) */
            uint32_t w = wkey(k % 4u);
            key_down(w); run(k & 1u ? 300u : 17u + k * 5u); key_up(w); run(70u + k * 13u);   /* (the keyboard's path) */
        }
        ok &= seq_is_empty(&trk[0]) && steps_all() == sig;
        transport_req = 2; song.rec = 0; run(700);
        xcheck(ok && voices_on() == 0u, "REC + the whites (no capture): no step written on any track, no note held");
        al_cap_set(0, 1, 2u, 4u, 0u);                   /* (W2: DEEP HOUSE 5) */
        song.rec = 1; transport_req = 1; run(30);
        key_down(wkey(1)); run(12); key_up(wkey(1)); run(12);
        for (i = 0; i < 800u && (al.pend || !chain.running); i++) run(1);
        ok = al.sty == 2u && al.seed == 4u && chain.running && seq_is_empty(&trk[0]);
        key(black_of(AE_KEEP)); run(30);
        transport_req = 2; song.rec = 0; run(700);
        al_caps_clear(0);
        xcheck(ok && seq_is_empty(&trk[0]) && voices_on() == 0u,
               "  REC + a capture: its station tuned in and played, the ALIEN part no step, stopped: no note held");
    }
    /* the project: the captures kept; one of before (128 B) read as the nearest style */
    {
        static project_store_t st;
        static project_t q;
        uint8_t old[128];
        radio_part();
        al_cap_set(0, 0, 5u, 9u, 3u); al_cap_set(0, 7, 1u, 30u, 0u);
        project_capture(&q);
        xcheck(proj_pack(&st, &q) != 0, "the project with two captures packed");
        al_caps_clear(0);
        xcheck(proj_import(&q, &st, sizeof st) && !project_restore_runtime(&q) && al_caps_mask(0) == 0x81u &&
               al_cap(0, 0)->sty == 5u && al_cap(0, 0)->seed == 9u && al_cap(0, 0)->row == 3u && al_cap(0, 7)->seed == 30u,
               "  read back: the captures byte for byte");
        memset(old, 0, sizeof old);
        old[0] = 0x12; old[1] = 0x34; old[5] = 6; old[7] = 19; old[14] = 0xA5;   /* (v1.4.9: AL_VER 6, BREAKCORE (19)) */
        al_caps_clear(0);
        al_cap_old(0, 4, old);
        old[5] = 9; al_cap_old(0, 5, old);              /* (a version that never was: dropped) */
        xcheck(al_caps_mask(0) == 0x10u && al_cap(0, 4)->sty == 5u && al_cap(0, 4)->seed == (0x12 ^ 0x34),
               "a v1.4 .. v1.5.0 capture (128 B, AL_VER <= 6): the nearest style of now, its seed; a damaged one dropped");
        memset(al_cap(0, 6), 0x5A, sizeof(al_cap_t));
        xcheck(!al_cap_get(0, 6), "  junk in the COMB line: no capture");
    }
    printf(bad ? "alien: %d FAILED\n" : "alien: all passed\n", bad);
    return bad ? 1 : 0;
}
