/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Juan Ignacio Antonucci (Juan Jiant)
 * GEN's part writers (firmware/src/gen.c), measured through what still uses them (v1.4.2: GEN's pieces, its screen and
 * MY LOOP gone; ALIEN WRITE writes the songs, tests/alien_write_test.c): TRACK GEN (gen_track.c) and SEQ + SELECT
 * (dice_seq), every genre at several seeds and roles:
 *   - the same settings: the same part (deterministic);
 *   - every melodic note in the track's scale (a mode of seven: the bass's chromatic approaches aside, 97 %);
 *   - the drums: the kick anchored (the first step of the loop most of the time);
 *   - the bass: its first note the root's pitch class most of the time;
 *   - the chords' notes (CHORDS) the track's scale's, three or four a chord.
 *   cc -O1 -w -Ibuild/gen -Ifirmware/src -Itests -o build/host/gen_test tests/gen_test.c -lm */
#define UI_TEST_NO_MAIN 1
#include "ui_test.c"

static int gcheck(const char *what, int ok)
{
    printf("gen: %-90s %s\n", what, ok ? "ok" : "FAIL");
    return ok ? 0 : 1;
}
static int in_scale(const track_t *t, int32_t n)
{
    uint32_t mask = scale_mask(t);
    return (mask >> (uint32_t)((n - t->p[P_ROOT] + 120) % 12)) & 1u;
}
/* TRACK GEN on track k: genre g (1 + its index), seed s, role r (0 BASS 1 CHORDS 2 LEAD 3 ARP) */
static void tg(uint32_t k, uint32_t g, uint32_t s, uint32_t r)
{
    song.sel = (uint8_t)k;
    tg_config[k] = (tg_config_t){(uint16_t)s, (uint8_t)g, (uint8_t)r, 60, 70};
    trackgen_make();
}
int main(void)
{
    int bad = 0;
    uint32_t g, s, r, i, j, n = 0, in = 0, det = 1, kick = 0, kicks = 0, root = 0, roots = 0, chords = 0, cok = 0;
    ui_power_on();
    ui_rec_prefs |= PREF_SIX >> 8; rp_apply();
    for (g = 1; g <= NGENRE; g++)
        for (s = 0; s < 3u; s++)
            for (r = 0; r < 4u; r++) {
                track_t *t = &trk[1];
                uint32_t sig;
                song.sel = 1; set_engine_of(t, ENGI_WAVE);
                t->p[P_SCALE] = (int16_t)(r & 1u ? 2 : 1); t->p[P_ROOT] = (int16_t)((g + s) % 12u); t->p[P_SLEN] = 32;
                tg(1, g, 100u + s * 37u + g, r);
                sig = steps_sig(t);
                tg(1, g, 100u + s * 37u + g, r);
                det &= steps_sig(t) == sig;
                for (i = 0; i < 32u; i++) {
                    const step_t *p = &t->step[i];
                    if (p->time != ST_NOTE) continue;
                    for (j = 0; j < p->n; j++) { n++; in += in_scale(t, p->note[j]); }
                    if (r == 1u && p->n) { chords++; cok += p->n >= 2u && p->n <= 4u; }
                }
                if (r == 0u)
                    for (i = 0; i < 32u; i++)
                        if (t->step[i].time == ST_NOTE && t->step[i].n) {
                            roots++; root += (uint32_t)((t->step[i].note[0] - t->p[P_ROOT] + 120) % 12) == 0u;
                            break;
                        }
            }
    for (g = 1; g <= NGENRE; g++)                       /* the drums: a kit's TRACK GEN */
        for (s = 0; s < 3u; s++) {
            track_t *t = &trk[3];
            song.sel = 3; set_engine_of(t, ENGI_DRUM); t->p[P_SLEN] = 32;
            tg(3, g, 300u + s * 11u, 0);
            if (seq_is_empty(t)) continue;
            kicks++;
            for (i = 0; i < 4u; i++) if (t->step[i].time == ST_NOTE && (t->step[i].hit & 1u)) { kick++; break; }
        }
    printf("gen: %u notes, %u in the scale; bass first notes the root %u / %u; kicks on the first beat %u / %u; chords %u / %u of 2..4\n",
           n, in, root, roots, kick, kicks, cok, chords);
    bad += gcheck("TRACK GEN: the same settings, the same part (every genre, role, seed)", det);
    bad += gcheck("TRACK GEN: the melodic notes in the track's scale (97 %)", n > 1000u && in * 100u >= n * 97u);
    bad += gcheck("TRACK GEN: the bass's first note the root (60 %)", roots && root * 100u >= roots * 60u);
    bad += gcheck("TRACK GEN: a kit's kick on the loop's first beat (80 %)", kicks > 20u && kick * 100u >= kicks * 80u);
    bad += gcheck("TRACK GEN: CHORDS two to four notes a chord (90 %)", chords && cok * 100u >= chords * 90u);
    {                                                   /* SEQ + SELECT: the dice on a part where no piece plays */
        track_t *t = &trk[2];
        uint32_t m = 0, ok = 1, sig0, diff = 0;
        song.sel = 2; set_engine_of(t, ENGI_WAVE); t->p[P_SCALE] = 2; t->p[P_ROOT] = 9; t->p[P_SLEN] = 16;
        for (s = 0; s < 12u; s++) {
            sig0 = steps_sig(t);
            (void)dice_seq(t);
            diff += steps_sig(t) != sig0;
            for (i = 0; i < 16u; i++)
                for (j = 0; t->step[i].time == ST_NOTE && j < t->step[i].n; j++) { m++; ok &= in_scale(t, t->step[i].note[j]); }
        }
        bad += gcheck("SEQ + SELECT (dice_seq): a new part each press, in the track's key (A minor)", m > 20u && diff == 12u && ok);
    }
    printf(bad ? "gen: %d FAILED\n" : "gen: all ok\n", bad);
    return bad != 0;
}
