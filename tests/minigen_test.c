/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Juan Ignacio Antonucci (Juan Jiant) */
/* (v1.4.8) HOME's mini generator (firmware/src/gen_mini.c): an idea a seed, byte for byte whatever came before it; a
 * muted track kept as it was (its part, its sound, the kit, its OTT; the idea in its key); every other live track a
 * pattern and a sound of a live engine (T2 and T6 DRUM-W kits, the melodic WAVE MATH HIVE); a short render of each of
 * a few seeds not driven into the master's limiter (6 dB of gain reduction at most, no sample at the rails); the
 * panel's gesture on HOME: OCT+ held an idea, again another, OCT- held the one before exactly, then the music before
 * the ideas; OCT+ tapped the octave as ever */
#define UI_TEST_NO_MAIN 1
#include "ui_test.c"
#include <math.h>

static uint32_t trk_hash(uint32_t k)                    /* a track's sound and steps */
{
    uint32_t h = as_mix(2166136261u, &trk[k].eng_req, 1);
    h = as_mix(h, &trk[k].preset, 1);
    h = as_mix(h, trk[k].p, sizeof trk[k].p);
    return as_mix(h, trk[k].step, sizeof trk[k].step);
}
static uint32_t idea_hash(void)                         /* every track, the globals, the kit, the OTT, EUCLID's settings */
{
    uint32_t k, h = 2166136261u;
    for (k = 0; k < NTRK; k++) h = (h ^ trk_hash(k)) * 16777619u;
    h = as_mix(h, song.g, sizeof song.g);
    h = as_mix(h, dx_kit, sizeof dx_kit);
    h = as_mix(h, dx_lay, sizeof dx_lay);
    h = as_mix(h, dx_snd, sizeof dx_snd);
    h = as_mix(h, ott_v, sizeof ott_v);
    return as_mix(h, eu, sizeof eu);
}
static uint32_t music_hash(void)                        /* the tracks alone (UNDO's project round trip) */
{
    uint32_t k, h = 2166136261u;
    for (k = 0; k < NTRK; k++) h = (h ^ trk_hash(k)) * 16777619u;
    return h;
}
static char card[24];
static void idea(uint32_t s) { card[0] = 0; mg_make(s, card); }
static void hold_ms(uint32_t label, uint32_t ms)       /* held ms, let go, a few frames */
{
    btn_down(label);
    frames(ms);
    btn_up(label);
    frames(64);
}
static void aframes(uint32_t ms)                       /* frames with the audio between them */
{
    int32_t o[2 * CTL];
    uint32_t i, b;
    for (i = 0; i < ms / 16u; i++) {
        frame(); song_poll();
        for (b = 0; b < 16u * FS / 1000u / CTL; b++) mix_block(o, CTL);
    }
}
/* a render of n ms from the top: the master's peak, its limiter's deepest gain reduction (dB), the RMS */
static double render(uint32_t ms, int32_t *pk, double *gr)
{
    int32_t o[2 * CTL], m = 0, le = LIM_T;
    uint32_t b, i, nb = (uint32_t)((uint64_t)ms * FS / 1000u / CTL);
    double e = 0;
    song.master_q12 = 4096;
    transport_req = 1;
    for (b = 0; b < nb; b++) {
        if (b % 32u == 0u) { ui_input(); song_poll(); host_ticks += 20000u; fm1_ms += 20u; }
        if (!(b & 3u)) math_poll();
        mix_block(o, CTL);
        if (lim_env > le) le = lim_env;
        for (i = 0; i < 2u * CTL; i++) {
            e += (double)o[i] * o[i];
            m = o[i] > m ? o[i] : -o[i] > m ? -o[i] : m;
        }
    }
    transport_req = 2;
    { ui_input(); mix_block(o, CTL); }
    *pk = m;
    *gr = 20.0 * log10((double)le / LIM_T);
    return sqrt(e / (2.0 * nb * CTL));
}
int main(void)
{
    int bad = 0;
    uint32_t k, s, h1, h2, ok;
    trk_live = 6;
    {   /* the same seed, the same idea: after power-on, after another idea; another seed another idea */
        ui_power_on(); idea(1234); h1 = idea_hash();
        ui_power_on(); idea(4321); idea(77); idea(1234); h2 = idea_hash();
        bad += check("an idea a seed, byte for byte, whatever was there before it", h1 == h2);
        printf("  seed 1234: %s (%s, %u BPM)\n", card, GENRE[gs.gi].name, (unsigned)song.g[G_BPM]);
        idea(1235);
        bad += check("another seed, another idea", idea_hash() != h1);
    }
    {   /* every live track a pattern and a sound of a live engine, T2 and T6 kits; the melodic tracks one key */
        uint32_t seeds = 0, hive = 0, math = 0, wave = 0, eng_ok_all = 1, pat_ok = 1, key_ok = 1, drum_ok = 1;
        for (s = 1; s <= 40u; s++) {
            ui_power_on(); idea(s * 7919u);
            for (k = 0; k < trk_live; k++) {
                const track_t *t = &trk[k];
                uint32_t e = t->eng_req;
                if (seq_is_empty(t)) pat_ok = 0;
                if (e != ENGI_DRUM && e != ENGI_WAVE && e != ENGI_LOFI && e != ENGI_HIVE) eng_ok_all = 0;
                if ((k == 1u || k == 5u) != (e == ENGI_DRUM)) drum_ok = 0;
                if (e != ENGI_DRUM && (t->p[P_SCALE] != trk[0].p[P_SCALE] || t->p[P_ROOT] != trk[0].p[P_ROOT])) key_ok = 0;
                hive += e == ENGI_HIVE; math += e == ENGI_LOFI; wave += e == ENGI_WAVE;
            }
            seeds++;
        }
        printf("  %u ideas: melodic sounds WAVE %u MATH %u HIVE %u\n", (unsigned)seeds, (unsigned)wave, (unsigned)math, (unsigned)hive);
        bad += check("every live track a pattern (40 ideas, 6 tracks)", pat_ok);
        bad += check("every live track a live engine's sound: DRUM-W, WAVE, MATH or HIVE (never EXT or ALIEN)", eng_ok_all);
        bad += check("T2 the drums, T6 the percussion: DRUM-W kits; T1 T3 T4 T5 melodic", drum_ok);
        bad += check("the melodic tracks on one key; WAVE, MATH and HIVE all thrown", key_ok && wave && math && hive);
    }
    {   /* a muted track kept, byte for byte: its part, its sound, its OTT; a muted kit: the kit too; its key the idea's */
        track_t keep;
        int16_t okeep[OT_N];
        uint8_t kit[sizeof dx_kit];
        ui_power_on(); idea(500);
        trk[2].p[P_MUTE] = 1; trk[2].p[P_SCALE] = 9; trk[2].p[P_ROOT] = 2;   /* (T3 kept, its key D LYDIAN) */
        trk[1].p[P_MUTE] = 1;                           /* (T2's kit kept) */
        ott_v[2][OT_DEPTH] = 33;
        keep = trk[2];
        memcpy(okeep, ott_v[2], sizeof okeep);
        memcpy(kit, dx_kit, sizeof kit);
        h1 = trk_hash(1);
        idea(501);
        ok = !memcmp(&keep, &trk[2], sizeof keep) && !memcmp(okeep, ott_v[2], sizeof okeep) && trk_hash(1) == h1;
        bad += check("muted tracks untouched (T2's kit, T3's part, sound and OTT), byte for byte", ok);
        bad += check("  a kept kit: the section's DRUM-W kit as it was", !memcmp(kit, dx_kit, sizeof kit));
        ok = 1;
        for (k = 0; k < trk_live; k++)
            if (k != 1u && k != 5u && (trk[k].p[P_SCALE] != 9 || trk[k].p[P_ROOT] != 2)) ok = 0;
        bad += check("  the idea in the kept part's key (D LYDIAN)", ok && strstr(card, "D LYDIAN"));
        idea(501); h1 = idea_hash();
        trk[2].p[P_MUTE] = trk[1].p[P_MUTE] = 0;
        idea(501);
        bad += check("  unmuted, the seed throws them too", idea_hash() != h1 && trk_hash(2) != trk_hash(0));
    }
    {   /* a short render of three ideas, the whole mix: not into the limiter, no sample at the rails, sounding */
        uint32_t clip_ok = 1;
        static const uint32_t SEEDS[3] = {11, 2026, 4810};
        for (s = 0; s < 3u; s++) {
            int32_t pk;
            double gr, rms;
            ui_power_on(); idea(SEEDS[s]);
            rms = render(6000, &pk, &gr);
            printf("  seed %u (%s, %s): rms %.0f, peak %d, limiter %.1f dB\n", (unsigned)SEEDS[s], card, GENRE[gs.gi].name, rms, (int)pk, gr);
            if (pk >= 32767 || gr > 6.0 || rms < 300.0) clip_ok = 0;
        }
        bad += check("three ideas rendered 6 s: sounding, the limiter 6 dB at most, nothing at the rails", clip_ok);
    }
    {   /* the panel: OCT+ held on HOME an idea (the octave as it was), again another, OCT- held the one before exactly,
         * again the music before the ideas; OCT+ tapped: the octave */
        uint32_t h0, a, b, o0;
        ui_power_on();
        song.sel = 0;
        frames(200);
        h0 = music_hash(); o0 = (uint32_t)(song.octave + 8);
        hold_ms(B_OCTUP, 700);
        a = idea_hash();
        bad += check("HOME, OCT+ held: an idea (IDEA 01 on the card), the octave as it was",
                     music_hash() != h0 && mg.n == 1u && (uint32_t)(song.octave + 8) == o0 && !strcmp(big_s, "IDEA 01") && big_s2[0]);
        hold_ms(B_OCTUP, 700);
        b = idea_hash();
        bad += check("OCT+ held again: another idea (IDEA 02)", b != a && mg.n == 2u && !strcmp(big_s, "IDEA 02"));
        hold_ms(B_OCTDN, 700);
        bad += check("OCT- held: the idea before, exactly (IDEA 01)", idea_hash() == a && mg.n == 1u && !strcmp(big_s, "IDEA 01"));
        hold_ms(B_OCTDN, 700);
        bad += check("OCT- held again: the music before the ideas (UNDO's point)", music_hash() == h0 && mg.n == 0u);
        hold_ms(B_OCTDN, 700);
        bad += check("  and again: nothing before it, nothing changed", music_hash() == h0);
        press(B_OCTUP); frames(64);
        bad += check("OCT+ tapped on HOME: the octave up, no idea", (uint32_t)(song.octave + 8) == o0 + 1u && music_hash() == h0 && mg.n == 0u);
        press(B_OCTDN); frames(64);
        bad += check("OCT- tapped: the octave back", (uint32_t)(song.octave + 8) == o0);
        hold_ms(B_OCTUP, 700); a = idea_hash();
        transport_req = 1; aframes(300);
        ok = song.playing;
        btn_down(B_OCTUP); aframes(700); btn_up(B_OCTUP); aframes(200);
        bad += check("playing: another idea, playing on from its top", ok && song.playing && idea_hash() != a && mg.n == 2u);
        transport_req = 2; aframes(100);
    }
    printf(bad ? "minigen: %d FAILED\n" : "minigen: all ok\n", bad);
    return bad != 0;
}
