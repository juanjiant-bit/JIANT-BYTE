/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Juan Ignacio Antonucci (Juan Jiant) */
/* (JIANT FM V10.7.66, the owner: "EUCLID makes one or two notes") a melodic track's EUCLID: CONTOUR UP climbs over RANGE,
 * MOTIF repeats its first notes as a sequence; (V10.7.67) ROLE CHORDS BASS, the neighbours' harmony followed. (BYTE:
 * ported with the melodic EUCLID; run by tests/run_byte_tests.sh) */
#define UI_TEST_NO_MAIN 1
#include "ui_test.c"

static uint32_t notes(const track_t *t, uint8_t *o)     /* the first note of each step struck, in order */
{
    uint32_t i, n = 0;
    for (i = 0; i < (uint32_t)t->p[P_SLEN] && i < NSTEP; i++)
        if (t->step[i].time == ST_NOTE && t->step[i].n) o[n++] = t->step[i].note[0];
    return n;
}
static uint32_t distinct(const uint8_t *v, uint32_t n)
{
    uint32_t i, j, d = 0;
    for (i = 0; i < n; i++) { for (j = 0; j < i && v[j] != v[i]; j++) {} d += j == i; }
    return d;
}
int main(void)
{
    int bad = 0, ok;
    uint8_t v[64];
    uint32_t n, i, up;
    int16_t *vp;
    track_t *m = &trk[1];
    ui_power_on();
    set_engine_of(m, ENGI_ANALOG);
    memset(eu, 0, sizeof eu);
    for (i = 0; i < NSTEP; i++) step_clear(&m->step[i]);
    m->p[P_SLEN] = 16; m->p[P_SCALE] = 1; m->p[P_ROOT] = 0;
    song.sel = 1; frame();
    go_title("EUCLID"); frame();
    eu_put(EK_HITS, 8); frame();
    eu_put(EK_M0, 1); eu_put(EK_M0 + 1u, 8); eu_put(EK_M0 + 2u, 0); eu_put(EK_K4, 0); frame();   /* UP, 8, no motif */
    n = notes(m, v);
    for (i = 1, up = 0; i < n; i++) up += v[i] >= v[i - 1];
    ok = n == 8u && distinct(v, n) >= 6u && up == n - 1u && v[n - 1] > v[0];
    if (!ok) { printf("  up:"); for (i = 0; i < n; i++) printf(" %u", v[i]); printf("\n"); }
    bad += check("EUCLID melody: CONTOUR UP over RANGE 8, eight hits, six notes or more, climbing", ok);
    eu_put(EK_M0 + 2u, 3); frame();                    /* MOTIF 4: the first four answered a step up */
    n = notes(m, v);
    ok = n == 8u && v[4] != v[0] && (v[5] > v[4]) == (v[1] > v[0]) && distinct(v, n) >= 4u;
    if (!ok) { printf("  motif:"); for (i = 0; i < n; i++) printf(" %u", v[i]); printf("\n"); }
    bad += check("EUCLID melody: MOTIF 4 repeats its shape moved (a sequence)", ok);
    {   /* (V10.7.67, the owner) ROLE: CHORDS the key's triad (nothing else plays: C E G, a seventh or ninth over it),
         * BASS an octave down on the root's beats; a neighbour in A minor: the beats on A C E, the chords A's; four bars
         * of C F G C next door: four bars, the third G B D */
        track_t *nb = &trk[2];
        uint32_t k, c, ok2 = 1;
        eu_put(EK_M0, 6); eu_put(EK_M0 + 2u, 0); eu_put(EK_K4, 1); frame();   /* RANDOM, CHORDS */
        for (i = 0, n = 0; i < 16u; i++) {
            const step_t *s = &m->step[i];
            if (s->time != ST_NOTE) continue;
            n++;
            ok2 &= s->n >= 3u;
            for (c = 0; c < 3u; c++) ok2 &= s->note[c] % 12u == 0u || s->note[c] % 12u == 4u || s->note[c] % 12u == 7u;
        }
        bad += check("EUCLID ROLE CHORDS: a triad on every hit (C E G in C major, nothing else playing)", ok2 && n == 8u);
        eu_put(EK_K4, 2); frame();                 /* BASS */
        for (i = 0, ok2 = 1, n = 0; i < 16u; i++)
            if (m->step[i].time == ST_NOTE) { n++; ok2 &= m->step[i].note[0] <= 60u; if (!(i & 3u)) ok2 &= m->step[i].note[0] % 12u == 0u; }
        if (!ok2) { printf("  bass:"); for (i = 0; i < 16u; i++) if (m->step[i].time == ST_NOTE) printf(" %u:%u", i, m->step[i].note[0]); printf("\n"); }
        bad += check("EUCLID ROLE BASS: below the middle, the root on the beats", ok2 && n == 8u);
        set_engine_of(nb, ENGI_ANALOG); nb->p[P_MUTE] = 0;
        for (i = 0; i < NSTEP; i++) step_clear(&nb->step[i]);
        nb->p[P_SLEN] = 16;
        for (i = 0; i < 16u; i += 4u) { nb->step[i].time = ST_NOTE; nb->step[i].n = 3; nb->step[i].note[0] = 57; nb->step[i].note[1] = 60; nb->step[i].note[2] = 64; }
        eu_put(EK_K4, 0); frame();                 /* MELODY over A minor */
        for (i = 0, ok2 = 1; i < 16u; i++)
            if (m->step[i].time == ST_NOTE && !(i & 3u)) { k = m->step[i].note[0] % 12u; ok2 &= k == 9u || k == 0u || k == 4u; }
        bad += check("EUCLID follows the neighbours: a track in A minor, the melody's beats on A C E", ok2);
        eu_put(EK_K4, 1); frame();
        for (i = 0, ok2 = 1; i < 16u; i++)
            if (m->step[i].time == ST_NOTE) for (c = 0; c < 3u; c++) { k = m->step[i].note[c] % 12u; ok2 &= k == 9u || k == 0u || k == 4u; }
        bad += check("EUCLID CHORDS over the neighbour: A minor's (A C E)", ok2);
        {   static const uint8_t PR[4][3] = {{48, 52, 55}, {53, 57, 60}, {55, 59, 62}, {48, 52, 55}};   /* C F G C */
            nb->p[P_SLEN] = 64;
            for (i = 0; i < 64u; i++) step_clear(&nb->step[i]);
            for (i = 0; i < 64u; i += 4u) { nb->step[i].time = ST_NOTE; nb->step[i].n = 3; for (c = 0; c < 3u; c++) nb->step[i].note[c] = PR[i / 16u][c]; }
            eu_put(EK_HITS, 8); frame();
            ok2 = m->p[P_SLEN] == 64;
            for (i = 32; i < 48u; i++)
                if (m->step[i].time == ST_NOTE) for (c = 0; c < 3u; c++) { k = m->step[i].note[c] % 12u; ok2 &= k == 7u || k == 11u || k == 2u; }
            if (!ok2) { printf("  prog: len %d", m->p[P_SLEN]); for (i = 32; i < 48u; i++) if (m->step[i].time == ST_NOTE) printf(" %u:%u,%u,%u", i, m->step[i].note[0], m->step[i].note[1], m->step[i].note[2]); printf("\n"); }
            bad += check("EUCLID CHORDS over C F G C next door: four bars, the third G B D", ok2);
        }
    }
    bad += test_euclid_src();                           /* (BYTE) ui_test.c's EUCLID checks: at 0, VARY, a taken sequence */
    bad += test_eumutate();                             /* .. and back; VARY's turns; OCT+ let go / held + KNOB 4 EVERY */
    {   /* (v1.9.3, JIANT FM V10.9.16, the owner: "volver a la secuencia sin golpes euclidianos y que este igual que
         * antes") a factory pattern untouched: EUCLID takes it as the sequence; HITS or ROTATE moved, then back: the
         * pattern as it was (was: the pattern replaced by the euclid's own) */
        step_t was[NSTEP];
        int16_t h0;
        memset(eu, 0, sizeof eu); eu_bk_k = 0xFF;
        ui_power_on(); frame();
        set_engine_of(&trk[1], ENGI_ANALOG);
        pat_load(&trk[1], 0); frame();
        song.sel = 1; frame(); go_title("EUCLID"); frame();
        memcpy(was, trk[1].step, sizeof was);
        h0 = eu[1].l[0].h;
        ok = h0 > 0 && eu_bk_k == 1u && pat_last[1] && steps_sig(&trk[1]) == pat_sig[1];
        eu_put(EK_HITS, h0 + 3); frame();
        ok &= memcmp(was, trk[1].step, sizeof was) != 0;
        eu_put(EK_HITS, h0); frame();
        ok &= !memcmp(was, trk[1].step, sizeof was);
        eu_put(EK_ROT, 5); frame();
        ok &= memcmp(was, trk[1].step, sizeof was) != 0;
        eu_put(EK_ROT, 0); frame();
        ok &= !memcmp(was, trk[1].step, sizeof was);
        bad += check("v1.9.3 EUCLID on a factory pattern: HITS added or ROTATE, then back, the pattern as it was", ok);
        memset(eu, 0, sizeof eu); eu_bk_k = 0xFF;
    }
    song.sel = 1; frame(); go_title("MODES"); frame();  /* (JIANT FM V10.8.35) MODES a melody's MELODY, a kit's MODES */
    ok = str_eq(nav_page_name(), "MELODY") && str_eq(eu_desc(EK_M0, &vp)->label, "CONTOUR") && str_eq(eu_desc(EK_K4, &vp)->label, "ROLE");
    song.sel = 0; set_engine_of(&trk[0], ENGI_DRUM); frame(); go_title("MODES"); frame();
    ok &= str_eq(nav_page_name(), "MODES") && str_eq(eu_desc(EK_M0, &vp)->label, "ACCENT") && str_eq(eu_desc(EK_K4, &vp)->label, "LANE");
    bad += check("EUCLID MODES: a melody's MELODY (CONTOUR .., ROLE on EUCLID), a kit's MODES (ACCENT .., LANE)", ok);
    printf(bad ? "euclid-mel: %d FAILED\n" : "euclid-mel: all ok\n", bad);
    return bad != 0;
}
