/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Juan Ignacio Antonucci (Juan Jiant) */
/* (v1.9.6, JIANT FM V10.9.23 / V10.9.24) ARRANGE's grid (bar x track: KNOB 1 the bar, KNOB 2 the lane SONG T1..T6
 * SCENE; a track's cell its part and variation, the bar its own row, rows alike joined; F3..B3 paint, OCT+ the bar
 * before, OCT- the row's own), REC on ARRANGE (the parts played appended as rows; SAVE + E5 the same) and EDIT > LEVEL's
 * OCTAVE (the track's TRANS in octaves). FM's test_arr_grid, its E5 REC and test_octave, on BYTE's song */
#define UI_TEST_NO_MAIN 1
#include "ui_test.c"

static int at_bad;
#define OK(c, ...) do { int ok_ = (c); printf("arrange: "); printf(__VA_ARGS__); printf("    %s\n", ok_ ? "ok" : "FAIL"); at_bad += !ok_; } while (0)

static void sl_play(uint32_t samples)               /* the audio and the main loop, as on the device (ui_test.c's) */
{
    uint32_t done;
    for (done = 0; done < samples; done += 128u) {
        events_block(128u);
        if (!(done & 1023u))
            song_poll();
    }
    song_poll();
}
static void sl_steps(uint32_t base)                 /* every track: step 1 holds note base + track */
{
    uint32_t i;
    for (i = 0; i < NTRK; i++) {
        track_defaults_steps(&trk[i]);
        trk[i].p[P_SLEN] = 16;
        trk[i].step[0] = (step_t){{(uint8_t)(base + i), 0, 0, 0}, 1, ST_NOTE, 0, 96, 0, 0};
    }
}
static void sl_key(uint32_t w)                      /* SAVE held, a white key tapped, SAVE let go */
{
    btn_down(B_SAVE); frame();
    key_down(white(w)); frame(); key_up(white(w)); frame();
    btn_up(B_SAVE); frame();
}
static void song_clear(void)
{
    memset(song_idx.scene[song_cur], 0, sizeof song_idx.scene[song_cur]);
    memset(song_idx.tsrc[song_cur], 0, sizeof song_idx.tsrc[song_cur]);
    memset(song_idx.tvar[song_cur], 0, sizeof song_idx.tvar[song_cur]);
}
static void two_rows(void)                              /* A 4 bars, B 4 bars */
{
    chain_config.count = 2;
    chain_config.row[0] = (chain_row_t){0, 4}; chain_config.row[1] = (chain_row_t){1, 4};
    song_clear();
}

static void grid(void)
{
    int ok;
    ui_power_on();
    two_rows();
    go_title("ARRANGE"); frame();
    ar_k = 0; ar_bar = 0; ar_sync();
    turn(EN_K1, 2); frame();                            /* bar 3: row 1 */
    ok = ar_bar == 2u && ui.song_row == 0u;
    turn(EN_K1, 3); frame();                            /* bar 6: row 2 */
    ok &= ar_bar == 5u && ui.song_row == 1u;
    OK(ok, "KNOB 1 the bar, the row picked its bar's (bar 3: row 1, bar 6: row 2)");
    turn(EN_K1, 3); frame();                            /* bar 9: ADD, bar 10: END (no further) */
    ok = ar_bar == 8u && ui.song_row == 2u;
    turn(EN_K1, 5); frame();
    ok &= ar_bar == 9u && ui.song_row == song_end_row();
    OK(ok, "past the song: ADD, then END, the cursor stops there");
    turn(EN_K1, -7); frame();                           /* bar 3 */
    turn(EN_K2, 3); frame();                            /* T3 */
    turn(EN_K3, 1); frame();                            /* its part: B */
    ok = ar_k == 3u && chain_config.count == 4u && chain_config.row[0].bars == 2u && chain_config.row[1].bars == 1u &&
         chain_config.row[2].bars == 1u && row_src(1, 2, 0) == 1u && row_src(0, 2, 0) == 0u && row_src(2, 2, 0) == 0u &&
         ui.song_row == 1u && chain_valid(&chain_config);
    OK(ok, "a track's cell, KNOB 3 B: the bar its own row (2 + 1 + 1), T3 B there alone");
    turn(EN_K3, -1); frame();                           /* back to A: the rows joined again */
    ok = chain_config.count == 2u && chain_config.row[0].bars == 4u && !song_idx.tsrc[song_cur][0];
    OK(ok, "back to the row's own part: the rows alike joined (4 bars again)");
    turn(EN_K3, 9); frame();                            /* past D: silent */
    ok = row_var(ui.song_row, 2) == RV_MUTE;
    turn(EN_K4, 1); frame();                            /* a variation: no longer silent */
    ok &= row_var(ui.song_row, 2) == RV_THIN;
    turn(EN_K4, 1); frame();
    ok &= row_var(ui.song_row, 2) == RV_FILL;
    OK(ok, "past D silent; KNOB 4 its variation (THIN, FILL)");
    press(B_OCTDN); frame();                            /* the row's own part back, no variation */
    ok = chain_config.count == 2u && !song_idx.tvar[song_cur][0] && !song_idx.tsrc[song_cur][0] && msg_is("CELL CLEARED");
    OK(ok, "OCT- on a track lane: the cell the row's own again (rows joined)");
    ar_bar = 0; ar_sync(); ar_k = 2;                    /* T2, bar 1: F3..B3 paint */
    ok = skeys_on() && keys_mode() == 2u;
    tl_keys(1u << 2);                                   /* (G3: key 2, white place 1: B) */
    ok &= ar_bar == 1u && row_src(0, 1, 0) == 1u && chain_config.row[0].bars == 1u;
    press(B_OCTUP); frame();                            /* bar 2: the bar before's cell (B) */
    ok &= row_src(ui.song_row, 1, 0) == 1u && chain_config.row[0].bars == 2u && chain_config.count == 3u;
    OK(ok, "a key paints the cell and steps on (silent keys); OCT+ copies the bar before (rows joined)");
    ar_k = 0;
    OK(!skeys_on(), "the SONG lane: the keys play (not the grid's)");
    {   /* the SONG lane: KNOB 3 the row's part, KNOB 4 its bars; SCENE: KNOB 3 stores, left clears */
        two_rows(); ar_bar = 5; ar_sync(); ar_k = 0;
        turn(EN_K3, 1); frame();
        ok = chain_config.row[1].slot == 2u;
        turn(EN_K4, 2); frame();
        ok &= chain_config.row[1].bars == 6u && ui.song_row == 1u;
        turn(EN_K2, 7); frame();                        /* SCENE */
        ok &= ar_k == 7u;
        trk[3].p[P_MUTE] = 1;
        turn(EN_K3, 1); frame();
        ok &= song_idx.scene[song_cur][1].on && ((song_idx.scene[song_cur][1].mute >> 3) & 1u) && msg_is("SCENE STORED");
        turn(EN_K3, -1); frame();
        ok &= !song_idx.scene[song_cur][1].on;
        trk[3].p[P_MUTE] = 0;
        OK(ok, "SONG lane: KNOB 3 the row's part, KNOB 4 its bars; SCENE lane: KNOB 3 stores the scene, left clears it");
    }
    {   /* an empty song: SONG KNOB 3 adds the first row; OCT+ on SONG still adds rows */
        chain_config.count = 0; song_clear(); ar_bar = 0; ar_k = 0; ar_sync();
        frame();
        ok = ui.song_row == 0u;
        turn(EN_K3, 1); frame();
        ok &= chain_config.count == 1u && chain_config.row[0].bars == 1u;
        press(B_OCTUP); frame();
        ok &= chain_config.count == 2u && msg_is("ROW ADDED") && ui.song_row == 1u && ar_bar == 1u;
        OK(ok, "an empty song: SONG KNOB 3 the first row, OCT+ a row more (the cursor on it)");
    }
    {   /* a track lane at ADD: F3..B3 a bar more */
        two_rows(); ar_bar = 8; ar_sync(); ar_k = 1;
        tl_keys(1u << 4);                               /* (A3: C) */
        ok = chain_config.count == 3u && chain_config.row[2].slot == 1u && chain_config.row[2].bars == 1u &&
             row_src(2, 0, 1) == 2u && ar_bar == 9u;
        OK(ok, "at ADD a key: a bar more (the last row's part), its cell painted (T1 C)");
    }
    {   /* sixteen rows: a split that does not fit says so, changes nothing */
        uint32_t i;
        chain_config.count = CHAIN_ROWS; song_clear();
        for (i = 0; i < CHAIN_ROWS; i++) chain_config.row[i] = (chain_row_t){(uint8_t)(i & 1u), 4};
        ar_bar = 1; ar_sync(); ar_k = 1;
        turn(EN_K3, 1); frame();
        ok = chain_config.count == CHAIN_ROWS && !song_idx.tsrc[song_cur][0] && msg_is("SONG FULL: 16 ROWS");
        OK(ok, "16 rows: a bar's own row does not fit: SONG FULL: 16 ROWS, nothing changed");
    }
    {   /* the song playing: the cells are not edited; the knobs still move */
        two_rows(); ar_bar = 0; ar_sync(); ar_k = 1;
        chain.running = 1;
        turn(EN_K3, 1); frame();
        ok = !song_idx.tsrc[song_cur][0] && msg_is("SONG PLAYS: STOP IT TO EDIT");
        turn(EN_K1, 1); frame();
        ok &= ar_bar == 1u;
        chain.running = 0;
        OK(ok, "the song playing: no edit (SONG PLAYS: STOP IT TO EDIT), KNOB 1 still moves");
    }
    {   /* every bar, lane and END drawn (no crash), the window following the cursor */
        uint32_t b, k;
        two_rows(); chain_config.row[1].bars = 30;
        song_idx.tvar[song_cur][0] = RV_MUTE | (uint32_t)RV_FILL << 4;
        song_idx.scene[song_cur][1].on = 1;
        for (k = 0; k <= NTRK + 1u; k++)
            for (b = 0; b <= ar_max(); b += 3u) { ar_k = (uint8_t)k; ar_bar = (uint16_t)b; ar_sync(); ui.force = 1; frame(); }
        ok = ar_w0 <= ar_bar && ar_bar < ar_w0 + 8u;
        OK(ok, "every lane and bar drawn; the window holds the cursor");
    }
    ar_k = 0;
}

static void rec(void)
{
    int ok;
    uint32_t bar, n0;
    ui_power_on();
    if (song_cur) (void)song_select(0);
    sl_steps(60); project_save(0);                      /* A */
    sl_steps(70); project_save(1);                      /* B */
    sl_steps(80);
    two_rows();
    sl_key(0);                                          /* A loaded */
    go_title("ARRANGE"); frame();
    bar = chain_bar();
    n0 = chain_config.count;
    press(B_REC); frame();                              /* stopped: PLAY, recording from the first bar */
    ok = ar_rec && live.srec == 2u && transport_req == 1u && msg_is("REC: F3-B3 THE PARTS") && skeys_on();
    sl_play(256);
    ok &= song.playing;
    sl_play(bar);                                       /* A, a bar */
    tl_keys(1u << 2); frame();                          /* G3: B on the next bar */
    ok &= live.req == 1;
    sl_play(bar);
    ok &= live.cur == 1;
    sl_play(bar);                                       /* B, two bars */
    press(B_REC); frame(); sl_play(128); frame();       /* REC again: the last row closed */
    ok &= !ar_rec && !live.srec && chain_config.count == n0 + 2u && chain_config.row[n0].slot == 0u &&
          chain_config.row[n0].bars >= 1u && chain_config.row[n0 + 1u].slot == 1u && chain_config.row[n0 + 1u].bars >= 2u &&
          chain_config.row[0].bars == 4u && chain_config.row[1].bars == 4u && msg_is("SONG RECORDED") &&
          ar_bar == ar_max();
    OK(ok, "REC on ARRANGE: PLAY, A a bar then G3 B on the next bar, REC again: A and B after the song's rows (%u rows)",
       (unsigned)chain_config.count);
    transport_req = 2; sl_play(256);
    {   /* SAVE + E5: ARRANGE and its REC; F3 A on the next bar, STOP closes */
        uint32_t b0;
        n0 = chain_config.count;
        b0 = chain_config.row[n0 - 1u].bars;            /* (the song's last row B: the B recorded joins it) */
        go_home(); frame();
        transport_req = 1; sl_play(256);
        sl_key(13);
        ok = ar_rec && live.srec == 1u && SONG_ARR(cur_page()) && !ui.home;
        sl_play(bar);                                   /* (recording from the bar line: B) */
        ok &= live.srec == 2u;
        sl_play(bar);
        tl_keys(1u << 0); frame();                      /* F3: A */
        sl_play(bar); frame();
        sl_play(bar / 2u); frame();
        transport_req = 2; sl_play(128); frame();       /* STOP: the last row on its bar line */
        ok &= !ar_rec && chain_config.count == n0 + 1u && chain_config.row[n0 - 1u].slot == 1u &&
              chain_config.row[n0 - 1u].bars > b0 && chain_config.row[n0].slot == 0u && chain_config.row[n0].bars >= 1u &&
              msg_is("SONG RECORDED");
        OK(ok, "SAVE + E5: ARRANGE's REC (B joined to the song's last B, then A), STOP the last row (%u rows)",
           (unsigned)chain_config.count);
    }
    {   /* the song full: what fits; armed and stopped before its bar: REC off */
        uint32_t i;
        chain_config.count = CHAIN_ROWS - 1u; song_clear();
        for (i = 0; i < CHAIN_ROWS - 1u; i++) chain_config.row[i] = (chain_row_t){(uint8_t)(i & 1u), 4};
        chain_config.row[CHAIN_ROWS - 2u].slot = 3;      /* (D: no row the take joins) */
        go_title("ARRANGE"); frame();
        press(B_REC); frame();
        sl_play(256 + bar);
        tl_keys(1u << 4); frame();                      /* A3: C is empty: nothing */
        tl_keys(1u << 2); frame();                      /* G3: B */
        sl_play(bar * 2u);
        transport_req = 2; sl_play(256); frame();
        ok = !ar_rec && chain_config.count == CHAIN_ROWS && chain_config.row[CHAIN_ROWS - 1u].slot == 0u &&
             chain_valid(&chain_config) && msg_is("SONG FULL: 16 ROWS");
        transport_req = 1; sl_play(256);
        press(B_REC); frame();                          /* armed (playing: the next bar) */
        transport_req = 2; sl_play(128); frame();
        ok &= !ar_rec && !live.srec;
        OK(ok, "the song full: the rows that fit (A), SONG FULL: 16 ROWS; armed and stopped: REC off");
        transport_req = 2; sl_play(256);
    }
    {   /* a song playing: STOP THE SONG FIRST */
        two_rows();
        go_title("ARRANGE"); frame();
        chain.running = 1; chain.loop = 0;
        press(B_REC); frame();
        ok = !ar_rec && !live.srec && msg_is("STOP THE SONG FIRST");
        chain.running = 0;
        OK(ok, "REC with the song playing: STOP THE SONG FIRST");
    }
    {   /* REC drawn: red at the foot */
        uint32_t i, red = 0;
        go_title("ARRANGE"); frame();
        ar_rec = 1; live.srec = 2; ui.force = 1; frame();
        for (i = 0; i < 240u * 240u; i++) red += swap16(host_screen[i]) == T_REC;
        ar_rec = 0; live.srec = 0;
        OK(red > 1000u, "REC drawn: the foot red (%u px)", (unsigned)red);
    }
}

static void octave(void)
{
    int ok;
    uint32_t e, r;
    ui_power_on(); set_engine_of(TSEL, ENGI_WAVE); frame();
    go_title("LEVEL"); frame();
    ok = str_eq(cur_page()->title, "LEVEL") && cur_page()->id[3] == ID_MO0 + 2u;
    TSEL->p[P_TRANS] = 3;
    turn(EN_K4, 1); frame();
    ok &= TSEL->p[P_TRANS] == 15;
    turn(EN_K4, -2); frame();
    ok &= TSEL->p[P_TRANS] == -9;
    turn(EN_K4, -5); frame();
    ok &= TSEL->p[P_TRANS] == -21;
    TSEL->p[P_TRANS] = 0; turn(EN_K4, 9); frame();
    ok &= TSEL->p[P_TRANS] == 24;
    TSEL->p[P_TRANS] = 0;
    OK(ok, "EDIT > LEVEL KNOB 4 OCTAVE: TRANS by octaves (3 -> 15 -> -9 -> -21; 0 -> +2 octaves)");
    ok = 1;
    for (r = 0; r < NENG_SHOWN; r++) {                  /* every engine reaches it by SELECT, its knob turns */
        uint32_t i, at = 0;
        e = eng_vis(r);
        ui_power_on(); set_engine_of(TSEL, e); TSEL->engine = TSEL->eng_req; frame();
        ui.home = 1; press(B_EDIT); frames(20);
        for (i = 0; i < 40u && !str_eq(cur_page()->title, "LEVEL"); i++) { turn(EN_SELECT, 1); frames(2); }
        at = str_eq(cur_page()->title, "LEVEL");
        TSEL->p[P_TRANS] = 0; turn(EN_K4, -1); frame();
        if (!at || TSEL->p[P_TRANS] != -12) { printf("arrange:   engine %u: LEVEL %d TRANS %d\n", (unsigned)e, at, TSEL->p[P_TRANS]); ok = 0; }
        TSEL->p[P_TRANS] = 0;
    }
    OK(ok, "every engine's EDIT: LEVEL by SELECT, KNOB 4 an octave down");
}

int main(void)
{
    grid();
    rec();
    octave();
    printf(at_bad ? "arrange: %d FAILED\n" : "arrange: all ok\n", at_bad);
    return at_bad != 0;
}
