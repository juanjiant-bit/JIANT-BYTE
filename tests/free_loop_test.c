/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Juan Ignacio Antonucci (Juan Jiant) */
/* (V10.9.29) MENU > COUNT-IN FREE (src/seq.c fr_*), through the real audio path (tests/click_test.c's harness):
 *   PLAY from stop with a track armed starts a free take: no click, nothing plays, the keys sound;
 *   PLAY again closes the loop: its length the tempo (a bar of 16 steps played at 100 BPM: 100), the notes on their
 *   steps (held over steps: tied), the sequencer from step 1 at once, still recording;
 *   a slow take (a bar at 50 BPM) doubles LEN (32 steps at 100 BPM), a fast one (a bar at 300) halves it (8 at 150);
 *   STOP drops the take (nothing recorded, the tempo kept); nothing played: dropped too */
#define CLICK_TEST_NO_MAIN 1
#include "click_test.c"

static int clicked;
static void at_sample(uint64_t s) { while ((uint64_t)nb * CTL < s && nb < MAXB) { run(1); clicked |= clk.env > 0 || click_req; } }
static int clicks_in(uint32_t from)
{
    uint32_t i;
    for (i = from * CTL; i < nb * CTL; i++)
        if (dac[i] > 2000 || dac[i] < -2000) return 1;
    return 0;
}
/* a bar of 16 steps played at bpm: notes on steps 0 4 8 12 (60 64 67 72), the first two held two steps */
static void take(uint32_t bpm, uint32_t bars)
{
    static const uint8_t N[4] = {60, 64, 67, 72};
    uint64_t step = (uint64_t)FS * 60u / bpm / 4u, t0 = (uint64_t)nb * CTL;
    uint32_t b, k;
    for (b = 0; b < bars; b++)
        for (k = 0; k < 4u; k++) {
            uint64_t on = t0 + (uint64_t)(b * 16u + k * 4u) * step + 200u;
            at_sample(on);
            fm1_in.notes = 1u << key_of(N[k]);
            at_sample(on + (k < 2u ? 2u : 1u) * step - step / 3u);
            fm1_in.notes = 0;
        }
    at_sample(t0 + (uint64_t)bars * 16u * step);
}

int main(void)
{
    uint32_t b0;
    int ok;
    setvbuf(stdout, NULL, _IONBF, 0);

    fresh(); grid_track(); song.g[G_BPM] = 120; cin_bars = 3; click_mode = CLICK_REC; song.rec = 1u; transport_req = 1;
    run(4);
    b0 = nb; clicked = 0;
    ok = seq_free() && seq_counting() && !song.playing;
    take(100, 1);
    ok &= !song.playing && !clicked && trk[0].step[0].time == ST_REST;
    check("FREE: PLAY starts a take: no click, nothing plays or records while it lasts", ok);
    transport_req = 1;                                 /* PLAY again (ui_input.c: seq_free) */
    run(1);
    ok = song.playing && !seq_counting() && song.g[G_BPM] == 100 && trk[0].p[P_SLEN] == 16;
    check("PLAY again: the loop closed, its tempo 100 BPM (a bar of 16 steps), playing at once", ok);
    ok = trk[0].step[0].time == ST_NOTE && trk[0].step[0].note[0] == 60u && trk[0].step[1].time == ST_TIE &&
         trk[0].step[4].time == ST_NOTE && trk[0].step[4].note[0] == 64u && trk[0].step[5].time == ST_TIE &&
         trk[0].step[8].time == ST_NOTE && trk[0].step[8].note[0] == 67u && trk[0].step[9].time == ST_REST &&
         trk[0].step[12].time == ST_NOTE && trk[0].step[12].note[0] == 72u && trk[0].step[2].time == ST_REST;
    printf("   steps:");
    for (b0 = 0; b0 < 16u; b0++) printf(" %c%d", trk[0].step[b0].time == ST_NOTE ? 'N' : trk[0].step[b0].time == ST_TIE ? 'T' : '.', trk[0].step[b0].n ? trk[0].step[b0].note[0] : 0);
    printf("\n");
    check("its notes on their steps (1 5 9 13), the held ones tied, nothing between", ok);
    ok = (song.rec & 1u) && trk[0].seq_idx == 0u;
    check("still armed: the loop plays from step 1 and overdubs", ok);

    fresh(); grid_track(); song.g[G_BPM] = 120; cin_bars = 3; song.rec = 1u; transport_req = 1;
    run(4); take(50, 1); transport_req = 1; run(1);
    ok = song.g[G_BPM] == 100 && trk[0].p[P_SLEN] == 32 && trk[0].step[0].note[0] == 60u && trk[0].step[8].note[0] == 64u &&
         trk[0].step[16].note[0] == 67u && trk[0].step[24].note[0] == 72u;
    check("a slow take (a bar at 50 BPM): LEN 32 at 100 BPM, the notes in their places", ok);

    fresh(); grid_track(); song.g[G_BPM] = 120; cin_bars = 3; song.rec = 1u; transport_req = 1;
    run(4); take(300, 1); transport_req = 1; run(1);
    ok = song.g[G_BPM] >= 149 && song.g[G_BPM] <= 151 && trk[0].p[P_SLEN] == 8 && trk[0].step[0].note[0] == 60u && trk[0].step[2].note[0] == 64u &&
         trk[0].step[4].note[0] == 67u && trk[0].step[6].note[0] == 72u;
    printf("   fast: bpm %d len %d:", song.g[G_BPM], trk[0].p[P_SLEN]);
    for (b0 = 0; b0 < 8u; b0++) printf(" %c%d", trk[0].step[b0].time == ST_NOTE ? 'N' : trk[0].step[b0].time == ST_TIE ? 'T' : '.', trk[0].step[b0].n ? trk[0].step[b0].note[0] : 0);
    printf("\n");
    check("a fast take (a bar at 300 BPM): LEN 8 at 150 BPM (+-1: the take ends on a block), the notes in their places", ok);

    fresh(); grid_track(); song.g[G_BPM] = 120; cin_bars = 3; song.rec = 1u; transport_req = 1;
    run(4); take(100, 1); transport_req = 2; run(2);
    ok = !song.playing && !seq_counting() && song.g[G_BPM] == 120 && trk[0].step[0].time == ST_REST && fr_res == 2u;
    check("STOP drops the take: nothing recorded, the tempo kept", ok);

    fresh(); grid_track(); song.g[G_BPM] = 120; cin_bars = 3; song.rec = 1u; transport_req = 1;
    run(B32(3000)); transport_req = 1; run(2);
    ok = !song.playing && song.g[G_BPM] == 120 && fr_res == 2u;
    check("nothing played: dropped, stopped", ok);

    fresh(); grid_track(); song.g[G_BPM] = 120; cin_bars = 1; song.rec = 1u; transport_req = 1; run(2);
    ok = seq_counting() && !seq_free() && cin_left == 4u;
    check("COUNT-IN 1 BAR counts in as before", ok);

    printf(bad ? "free loop: %d FAILED\n" : "free loop: all passed\n", bad);
    return bad != 0;
}
