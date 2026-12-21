/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Juan Ignacio Antonucci (Juan Jiant) */
/* The golden screens: a fixed, broad set of BYTE's screens drawn by the firmware's own drawing code (src/ui*.c on
 * tests/ui_test.c's stubs) at the panel's 240 x 240, each reduced to a 64-bit hash of its pixels (RGB565).
 * tests/ui_golden.py compares them with tests/ui_golden.txt, makes the diff images and regenerates the PNGs or the
 * hashes on demand (see there).
 *
 * The set: HOME's screens (GEN's left out: its screen is being reworked on its own); every engine's EDIT pages (MATH in
 * BYTE FLOAT USER, EXT and SWARM); SEQ's pages on a melodic part (an ACID line in A minor: the piano roll) and on the
 * DRUM part; FX GLO ENV LFO SCL ARP SAVE, page by page; MENU's tabs, its row lens, ABOUT; every confirm card (GEN's
 * DICE ALL left out); NAME (a sound, typing, 123, full, the song); messages; the held layers but EDIT's (map, KNOBS, STATE); MENU > LARGE on HOME, every EDIT 1, SEQ, FX, ENV, LFO and MENU; HOME, EDIT, the roll,
 * a confirm card and MENU in each of the eight palettes.
 *
 * Each screen is drawn in a child process forked from the same state (no screen sees what the one before left), on a
 * clock started at 0; the screen is cleared and the last frame forced whole (every cell sent). tests/ui_golden.py
 * builds it with the version and __DATE__ fixed (ABOUT shows them): a version bump changes no screen.
 *   ui_golden                    print "name hash" a line, in order
 *   ui_golden -p DIR [names..]   also write DIR/<name>.ppm (all, or the names given)
 *   ui_golden -l                 the names only */
#define UI_TEST_NO_MAIN 1
#include "ui_test.c"
#include <sys/wait.h>
#include <unistd.h>

static const char *g_dir;                       /* -p: where the PPMs go */
static char **g_only;                           /* the names asked for (0: every one) */
static int g_nonly, g_list, g_fail;
static char g_seen[1024][48];                   /* (the names so far: each one once) */
static uint32_t g_nseen;

/* ------------------------------------------------------------------------------------------- the state --- */
static void base(void)                          /* today's power-on (not the FM tests' TRK_OLD), its palette (v1.4.3: BLUE) */
{
    uint32_t k;
    ui_power_on();
    load_depth++;
    for (k = 0; k < NTRK; k++) { power_sound_of(&trk[k], k); trk[k].engine = trk[k].eng_req; }
    load_depth--;
    settings.palette = UI_DEFAULT_INDEX;
    if (getenv("UI_GOLDEN_PALETTE"))            /* (v1.4.3, screenshots only: --png; the check never sets them) a palette, */
        settings.palette = (uint8_t)(atoi(getenv("UI_GOLDEN_PALETTE")) % NPALETTES);
    if (getenv("UI_GOLDEN_LARGE"))              /* .. MENU > LARGE on every screen */
        ui_prefs |= PREF_LARGE;
    palette_set(settings.palette);
    song.octave = 2; usb.config = 1; song.batt_raw = 600;
    song.sel = 1;
    frames(200);
}
static void acid(void)                          /* the selected part: an ACID line over 16 steps, A minor */
{
    track_t *t = TSEL;
    track_defaults_steps(t); t->p[P_SLEN] = 16;
    load_pat16(t, PATTERNS[0].note, PATTERNS[0].flags);
    t->p[P_ROOT] = 9; t->p[P_SCALE] = 2;
}
static uint32_t drum_trk(void)                  /* the DRUM part at power-on (else T1 made one) */
{
    uint32_t k;
    for (k = 0; k < NTRK; k++)
        if (trk[k].eng_req == ENGI_DRUM) return k;
    song.sel = 0; set_engine_of(TSEL, ENGI_DRUM); TSEL->engine = TSEL->eng_req;
    return 0;
}
static void engine(uint32_t e, int32_t e1)      /* the selected part on engine e (e1 >= 0: its P_E1, MATH's kind; -2 - k:
                                                 * its P_E0 = k, EXT's source) */
{
    select_engine(e);
    TSEL->engine = TSEL->eng_req;
    if (e1 >= 0) TSEL->p[P_E1] = (int16_t)e1;
    if (e1 <= -2) TSEL->p[P_E0] = (int16_t)(-2 - e1);
    frames(100);
    ui.msg_t = 0;                               /* (ENGINE's message gone) */
}

/* -------------------------------------------------------------------------------------------- the shots --- */
static uint64_t screen_hash(void)               /* FNV-1a 64 over the panel's pixels */
{
    uint64_t h = 1469598103934665603ull;
    uint32_t i;
    for (i = 0; i < 240u * 240u; i++) {
        uint16_t c = swap16(host_screen[i]);
        h = (h ^ (c & 0xFFu)) * 1099511628211ull;
        h = (h ^ (c >> 8)) * 1099511628211ull;
    }
    return h;
}
static int g_raw;                               /* (round 2) the screen captured as it is (s_boot) */
static void capture(const char *name)           /* (in the child) the frame drawn whole, its hash, its PPM */
{
    char line[96];
    uint32_t i;
    if (!g_raw) {                               /* (round 2: the splash, as drawn, no UI frame over it) */
        for (i = 0; i < 240u * 240u; i++) host_screen[i] = 0xA55Au;   /* (what a strip leaves undrawn shows) */
        dc_stale = 1;                           /* (every cell sent: gfx.c dc_frame) */
        ui.force = 1;
        ui_draw();
    }
    snprintf(line, sizeof line, "%s %016llx\n", name, (unsigned long long)screen_hash());
    if (write(1, line, strlen(line)) < 0) _exit(3);
    if (g_dir) {
        char path[600];
        FILE *f;
        snprintf(path, sizeof path, "%s/%s.ppm", g_dir, name);
        f = fopen(path, "wb");
        if (!f) _exit(4);
        fprintf(f, "P6\n240 240\n255\n");
        for (i = 0; i < 240u * 240u; i++) {
            uint16_t c = swap16(host_screen[i]);
            uint8_t b[3] = {(uint8_t)((c >> 11) * 255u / 31u), (uint8_t)(((c >> 5) & 63u) * 255u / 63u),
                            (uint8_t)((c & 31u) * 255u / 31u)};
            fwrite(b, 1, 3, f);
        }
        fclose(f);
    }
}
static void clean(char *d, const char *s, size_t n)   /* a name for a file: lower case, [a-z0-9_] */
{
    size_t k = 0;
    int us = 0;
    for (; *s && k + 1 < n; s++) {
        char c = *s;
        if (c >= 'A' && c <= 'Z') c = (char)(c - 'A' + 'a');
        if ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9')) { d[k++] = c; us = 0; }
        else if (c == '+') { if (k + 2 < n) { d[k++] = 'u'; d[k++] = 'p'; } us = 0; }
        else if (c == '-' && !s[1]) { if (k + 2 < n) { d[k++] = 'd'; d[k++] = 'n'; } us = 0; }
        else if (k && !us) { d[k++] = '_'; us = 1; }
    }
    while (k && d[k - 1] == '_') k--;
    d[k] = 0;
}
static int wanted(const char *name)
{
    int i;
    if (!g_nonly) return 1;
    for (i = 0; i < g_nonly; i++)
        if (!strcmp(g_only[i], name)) return 1;
    return 0;
}
/* one screen: fn(arg) in a child, from the state the parent (or a context's child) holds, then captured */
typedef void (*shot_fn)(intptr_t);
static void shot(const char *raw, shot_fn fn, intptr_t arg)
{
    char name[48];
    int st;
    pid_t p;
    uint32_t i, n = 1;
    clean(name, raw, sizeof name);
    for (i = 0; i < g_nseen; i++)               /* (a name twice: _2, _3 ..) */
        if (!strcmp(g_seen[i], name)) n++;
    if (g_nseen < NELEM(g_seen)) str_cpy(g_seen[g_nseen++], name, sizeof g_seen[0]);
    if (n > 1) { size_t l = strlen(name); snprintf(name + (l > 40 ? 40 : l), 8, "_%u", n); }
    if (g_list) { printf("%s\n", name); fflush(stdout); return; }
    if (!wanted(name)) return;
    fflush(stdout);
    p = fork();
    if (p < 0) { perror("fork"); exit(2); }
    if (!p) {
        fn(arg);
        if (getenv("UI_GOLDEN_TURN")) {         /* (screenshots only: --png) KNOB 1 (UI_GOLDEN_TURN=2: KNOB 2) turned and
                                                 * back, the screen a few frames after: its card lit, its meaning in the
                                                 * header (v1.9.5: v1.8.1's knob feedback) */
            uint32_t k = atoi(getenv("UI_GOLDEN_TURN")) == 2 ? EN_K2 : EN_K1;
            turn(k, 1); frames(64); turn(k, -1); frames(64);
        }
        capture(name); fflush(stdout); _exit(0);
    }
    waitpid(p, &st, 0);
    if (!WIFEXITED(st) || WEXITSTATUS(st)) { fprintf(stderr, "ui_golden: %s crashed (%d)\n", name, st); g_fail = 1; }
}
/* a context (a part, an engine, a palette ..) set up once in a child; the shots inside fork from it */
static void context(void (*fn)(intptr_t), intptr_t arg, void (*shots)(intptr_t), intptr_t sarg)
{
    int st;
    pid_t p;
    fflush(stdout);
    p = fork();
    if (p < 0) { perror("fork"); exit(2); }
    if (!p) { fn(arg); shots(sarg); fflush(stdout); _exit(g_fail); }
    waitpid(p, &st, 0);
    if (!WIFEXITED(st) || WEXITSTATUS(st)) g_fail = 1;
}

/* ------------------------------------------------------------------------------------- the screens --- */
static void s_none(intptr_t a) { (void)a; }
static void s_nav(intptr_t a)                   /* a section's entry: (sec << 8) | entry */
{
    nav_go((uint32_t)a >> 8, (uint32_t)a & 0xFFu, 1);
    frames(300);
}
static const char *g_pre;                       /* the context's name, before the section's */
static void sec_pages(intptr_t sec)             /* every entry of section sec shown now */
{
    uint8_t v[NAV_MAX];
    uint32_t n = nav_list((uint32_t)sec, v), k;
    const ch_t *c = nav_ch((uint32_t)sec);
    for (k = 0; k < n; k++) {
        const nv_t *e = &c->e[v[k]];
        char nm[64];
        snprintf(nm, sizeof nm, "%s_%s_%s", g_pre, str_nth(SEC_NAME, (uint32_t)sec), e->nm ? e->nm : e->t ? e->t : "?");
        shot(nm, s_nav, (intptr_t)((uint32_t)sec << 8 | v[k]));
    }
}
static void sec_list(intptr_t mask)             /* the sections in mask, page by page */
{
    uint32_t s;
    for (s = 0; s < SEC_N; s++)
        if ((uint32_t)mask >> s & 1u) sec_pages((intptr_t)s);
}

/* the contexts */
static void c_home(intptr_t a) { (void)a; base(); g_pre = "home"; }
static void c_play(intptr_t a) { (void)a; base(); acid(); song.playing = 1; song.rec = 1; frames(400); g_pre = "play"; }
static const struct { uint32_t e; int32_t e1; const char *nm; } ENGS[] = {
    {ENGI_DRUM, -1, "drum"}, {ENGI_WAVE, -1, "wave"}, {ENGI_LOFI, RW_BYTE, "math_byte"}, {ENGI_LOFI, RW_FLOAT, "math_float"},
    {ENGI_LOFI, RW_USER, "math_user"}, {ENGI_RADIO, -1, "radio"}, {ENGI_HIVE, -1, "hive"}, {ENGI_INPUT, -1, "ext"},
    {ENGI_INPUT, -2 - AIN_SW, "ext_swarm"}};
static void c_engine(intptr_t i)
{
    base();
    engine(ENGS[i].e, ENGS[i].e1);
    g_pre = ENGS[i].nm;
}
static void c_seq(intptr_t drum)
{
    base();
    if (drum) { song.sel = (uint8_t)drum_trk(); g_pre = "drum"; }
    else { engine(ENGI_WAVE, -1); acid(); g_pre = "wave"; }
    ui.cursor = 6;
}
static void c_wave(intptr_t a) { (void)a; base(); engine(ENGI_WAVE, -1); acid(); g_pre = "wave"; }
/* (v1.8.1) DRUM-W's REF KIT: its pad pages, the pad a lane's (0 KICK06, 3 HATC06 its TUNE moved) */
static void c_refkit(intptr_t a)
{
    base(); engine(ENGI_DRUM, -1); apply_preset(DXK_REF); frames(100); ui.msg_t = 0;
    dx_ui_lane = (uint8_t)a;
    if (a) dx_kit[a].a[DXP_PITCH] = dx_kit[a].b[DXP_PITCH] = 72;
    g_pre = a ? "drumref3" : "drumref";
}
/* (v1.8.1) a project's long name: the header holds what fits, the footer says it whole */
static void c_longname(intptr_t a) { (void)a; base(); engine(ENGI_WAVE, -1); acid(); str_cpy(proj_name, "MIDNIGHT DUB", 13); g_pre = "longname"; }
/* (v1.5.0) the ARP on: UP, E(5,8), 2 octaves, a Cm7 latched (HOLD), its MOD on T+D+P at 75 % (STEP); the layer OCT+ held */
static void c_arp(intptr_t a)
{
    static const uint8_t M7[4] = {48, 51, 55, 58};
    track_t *t;
    uint32_t k;
    (void)a; base(); engine(ENGI_WAVE, -1); acid(); g_pre = "arp_on";
    t = TSEL;
    t->p[P_AMODE] = AM_UP; t->p[P_AOCT] = 2; t->p[P_AGATE] = 89; t->p[P_AHOLD] = 1;
    t->ax.hits = 5; t->ax.steps = 8; t->ax.dest = ARPC_D_TDP - 1u; t->ax.amt = 75; t->ax.e2 = 5;
    for (k = 0; k < 4u; k++) t->held[k] = M7[k];
    t->nheld = 4;
}
static void s_arp_layer(intptr_t a) { s_nav(a); btn_down(B_OCTUP); frames(60); }   /* (held, not let go) */
static void arp_shots(intptr_t a) { (void)a; sec_pages(SEC_ARP); shot("arp_on_layer", s_arp_layer, (intptr_t)(SEC_ARP << 8 | 1)); }

/* MENU, dialogs, messages, layers */
static void s_menu_tab(intptr_t t) { ui.menu = 1; ui.menu_sel = (uint8_t)mtab_first((uint32_t)t); frames(100); }
static void s_menu_row(intptr_t r) { ui.menu = 1; ui.mlv = 2; ui.menu_sel = (uint8_t)r; frames(100); }
static void s_about(intptr_t a) { (void)a; ui.menu = 2; ui.menu_scroll = 0; frames(100); }
static void s_confirm(intptr_t k)
{
    song.playing = 0;
    if (k == CF_OVR_USER) up_store(6, "A VERY LONG SOUND NAME");
    ui.confirm = (uint8_t)k; ui.confirm_trk = 2;
    frames(100);
}
static void s_message(intptr_t k)
{
    if (k == 0) ui_say("LOADED ", "07 A VERY LONG PATTERN NAME");
    else if (k == 1) ui_message("[SAVE] HOLD TO UNDO");
    else ui_message(MSG_NOFILE "NO FILE");
    frames(48);
}
static void s_name(intptr_t k)                  /* NAME (ui_name.c), over SAVE's pages */
{
    song.playing = 0;
    if (k == 0) { go_page(GR_USER); ui.uslot = 6; name_open(NK_USER_SAVE, 6); }
    else if (k == 1) {                          /* typing: a letter being cycled */
        go_page(GR_USER); name_open(NK_USER_SAVE, 6);
        str_cpy(nm.s, "SUB BAS", sizeof nm.s); nm.len = 7; nm.cur = 6; nm.key = 9; nm.tap = 1; nm.t = fm1_ms;
    } else if (k == 2) {                        /* 123, a project */
        go_page(GR_SLOTS); name_open(NK_PROJ_SAVE, 1);
        str_cpy(nm.s, "LIVE 2026", sizeof nm.s); nm.len = 9; nm.cur = 5; nm.num = 1;
    } else if (k == 3) {                        /* full: a rename */
        up_store(4, "PAD"); go_page(GR_USER); name_open(NK_USER_RENAME, 4);
        str_cpy(nm.s, "MWMWMWMWMWMW", sizeof nm.s); nm.len = nm.cur = 12;
    } else { go_home(); name_open(NK_SONG_SAVE, 1); }   /* the song to a project */
    ui.force = 1;
    frames(48);
}
static void s_layer(intptr_t a)                 /* (layer << 4) | level (0 the map, 1 KNOBS, 2 STATE): its button held */
{
    uint32_t l = (uint32_t)a >> 4, b = 1u << panel.btn[LAYERS[l].btn];
    if (l == LAYER_SEQ) go_page(GR_ROLL);
    else if (l == LAYER_SCL) go_title("SCL");
    else go_home();
    frames(100);
    fm1_in.buttons |= b; host_pressed |= b;
    frames(600);
    ui.lylv = (uint8_t)(a & 15);
    frames(48);
}
static void cards(intptr_t a)
{
    uint32_t k, t, l;
    char nm[48];
    (void)a;
    for (t = 0; t < MTAB_COUNT; t++) { snprintf(nm, sizeof nm, "menu_%s", MTAB_NAME[t]); shot(nm, s_menu_tab, (intptr_t)t); }
    shot("menu_row_color", s_menu_row, MI_COLOR);
    shot("menu_row_large", s_menu_row, MI_LARGE);
    shot("menu_about", s_about, 0);
    for (k = CF_CLEAR_SEQ; k <= CF_ERASE_SONG; k++) {
        if (k == CF_RSV14) continue;            /* (v1.4.2 .. v1.5.0: ALIEN WRITE's card, gone) */
        snprintf(nm, sizeof nm, "confirm_%02u", k);
        shot(nm, s_confirm, (intptr_t)k);
    }
    shot("name_user", s_name, 0);
    shot("name_typing", s_name, 1);
    shot("name_123", s_name, 2);
    shot("name_full", s_name, 3);
    shot("name_song", s_name, 4);
    shot("message", s_message, 0);
    shot("message_key", s_message, 1);
    shot("message_nofile", s_message, 2);
    for (l = LAYER_FX; l < LAYER_N; l++)
        for (k = 0; k < 3u && l != LAYER_EDIT; k++) {   /* (EDIT's: held alone it draws nothing over HOME) */
            snprintf(nm, sizeof nm, "layer_%s_%s", LAYERS[l].head, k == 0 ? "map" : k == 1 ? "knobs" : "state");
            shot(nm, s_layer, (intptr_t)(l << 4 | k));
        }
}

/* (v1.4.2) ALIEN WRITE's card, over HOME, on the ALIEN track */
/* (v1.7.0 "more show", ui_show.c) the sound running under the frames: 11 blocks a 16 ms frame */
static void play_ms(uint32_t ms)
{
    uint32_t k, j;
    int32_t o[CTL * 2];
    song.master_q12 = 4096;                       /* (the MASTER knob: main.c's; 0 in the tests) */
    for (k = 0; k < ms / 16u; k++) {
        for (j = 0; j < 11u; j++) {
            uint32_t i;
            mix_block(o, CTL);
            for (i = 1; i < CTL; i += 2u) scope_buf[scope_w++ & (SCOPE_N - 1u)] = (int16_t)o[2u * i];   /* (audio.c's scope) */
        }
        frame();
    }
}
/* (v1.7.0) RADIO on a station, three captures, one playing: its RADIO page and its CHOP page */
static void s_xa(intptr_t pg)
{
    uint32_t k;
    track_t *t = &trk[song.sel];
    int32_t o[CTL * 2];
    t->p[P_E1] = 5; t->p[P_E0] = -128 + 1;
    (void)o;
    play_ms(1300);
    for (k = 0; k < 3u; k++) { xa_capture(song.sel, k * 2u); play_ms(288); }
    t->p[P_E4] = 3; t->p[P_E3] = 1; frames(4);
    trk_note_on(t, 41u, 100); play_ms(64);
    nav_go(SEC_EDIT, 0, 1); frames(20);
    go_title(pg == 3 ? "HARM" : pg == 2 ? "CAPTURE" : pg ? "EDIT 2" : "EDIT 1");
    frames(20);
    if (pg == 2) { xc_v[1] = 5; xc_v[2] = 5; frames(20); }   /* (v1.9.0) CAPTURE: a loop of 2 bars from the bar playing's 5th 16th */
}
/* .. ALIEN's dial turned to another station: GLITCH, 0.1 s into its 0.5 */
static void s_xa_tune(intptr_t a) { (void)a; s_xa(0); play_ms(64); trk[song.sel].p[P_E0] += 40; play_ms(100); }
static void xa_shots(intptr_t a) { (void)a; shot("radio_on_radio", s_xa, 0); shot("radio_on_chop", s_xa, 1); shot("radio_on_capture", s_xa, 2); shot("radio_on_harm", s_xa, 3); shot("radio_on_tuning", s_xa_tune, 0); }
/* (v1.9.3) the roll's pages with a melody (ACID, A minor) and a chord (step 3: A C E; step 9: G B D F, its TIE), the
 * playhead running, the cursor on the chord: STEP (under the words), NOTE, STEP COND, COND 2, PLAYHEADS */
static void s_roll(intptr_t a)
{
    static const char *const PG[5] = {"STEP", "NOTE", "STEP COND", "COND 2", "PLAYHEADS"};
    step_t *s = TSEL->step;
    s[2].time = ST_NOTE; s[2].n = 3; s[2].note[0] = 57; s[2].note[1] = 60; s[2].note[2] = 64;
    s[8].time = ST_NOTE; s[8].n = 4; s[8].note[0] = 55; s[8].note[1] = 59; s[8].note[2] = 62; s[8].note[3] = 65;
    s[9].time = ST_TIE;
    TSEL->p[P_VOICE] = V_POLY;
    nav_go(SEC_SEQ, 0, 1); go_title(PG[a % 5]); ui.cursor = 2;
    song.playing = 1; play_ms(1100);
}
static void roll_shots(intptr_t a)
{
    (void)a;
    shot("roll_step", s_roll, 0); shot("roll_note", s_roll, 1); shot("roll_step_cond", s_roll, 2);
    shot("roll_cond_2", s_roll, 3); shot("roll_playheads", s_roll, 4);
}
/* .. HOME > SCOPE playing: a DRUM part's COLLIDER (a), a WAVE part's PHOSPHOR */
static void s_show_home(intptr_t a) { (void)a; acid(); song.playing = 1; ui.home = 1; ui.hlv = 1; play_ms(1200); }
static void show_shots(intptr_t a) { shot(a ? "show_home_phosphor" : "show_home_collider", s_show_home, 0); }
/* (v1.9.0 round 2) the power-on splash, its last frame (the version, the name) */
static void s_boot(intptr_t a) { (void)a; g_raw = 1; spl_frame(SPL_END, 0); }
static void boot_shots(intptr_t a) { (void)a; shot("boot", s_boot, 0); }

/* MENU > LARGE */
static void c_large(intptr_t a) { (void)a; base(); acid(); ui_prefs |= PREF_LARGE; g_pre = "large"; }
static void s_large_edit(intptr_t i) { engine(ENGS[i].e, ENGS[i].e1); go_title("EDIT 1"); frames(300); }
static void large_shots(intptr_t a)
{
    uint32_t i;
    static const uint8_t SECS[] = {SEC_SEQ, SEC_FX, SEC_ENV, SEC_LFO};
    char nm[48];
    (void)a;
    shot("large_home", s_none, 0);
    for (i = 0; i < NELEM(ENGS); i++) { snprintf(nm, sizeof nm, "large_%s_edit_1", ENGS[i].nm); shot(nm, s_large_edit, (intptr_t)i); }
    for (i = 0; i < NELEM(SECS); i++) {
        snprintf(nm, sizeof nm, "large_%s", str_nth(SEC_NAME, SECS[i]));
        shot(nm, s_nav, (intptr_t)((uint32_t)SECS[i] << 8 | nav_mem(nav_key(SECS[i]))));
    }
    shot("large_menu", s_menu_tab, 0);
}

/* the palettes */
static void c_palette(intptr_t p) { base(); engine(ENGI_WAVE, -1); acid(); settings.palette = (uint8_t)p; palette_set((uint32_t)p); }
static void s_pal_edit(intptr_t a) { (void)a; go_title("EDIT 1"); frames(300); turn(EN_K2, 3); frames(32); }
static void s_pal_roll(intptr_t a) { (void)a; ui.home = 1; press(B_SEQ); frames(200); go_page(GR_ROLL); ui.cursor = 6; frames(100); }
static void s_pal_home(intptr_t a) { (void)a; song.playing = 1; song.rec = 1; ui.home = 1; frames(400); }
static void pal_shots(intptr_t p)
{
    char nm[48];
    const char *pn = UI_PALETTES[p].name;
    snprintf(nm, sizeof nm, "pal_%s_home", pn); shot(nm, s_pal_home, 0);
    snprintf(nm, sizeof nm, "pal_%s_edit", pn); shot(nm, s_pal_edit, 0);
    snprintf(nm, sizeof nm, "pal_%s_roll", pn); shot(nm, s_pal_roll, 0);
    snprintf(nm, sizeof nm, "pal_%s_confirm", pn); shot(nm, s_confirm, CF_CLEAR_SEQ);
    snprintf(nm, sizeof nm, "pal_%s_menu", pn); shot(nm, s_menu_tab, 0);
}

/* (v1.9.6) ARRANGE's grid on a song of parts: A 2, B 4 (T2 on D, T3 silent, T5 a FILL), C 1 (a scene), A 4 (T1 B, T6
 * HALF), D 3; the cursor on SONG, T2, SCENE (a = lane | bar << 4), REC on (a = 15), the song playing (a = 14) */
static void c_arr(intptr_t a)
{
    (void)a; base(); engine(ENGI_WAVE, -1); acid(); project_save(0); project_save(1); project_save(2); project_save(3);
    chain_config.count = 5;
    chain_config.row[0] = (chain_row_t){0, 2}; chain_config.row[1] = (chain_row_t){1, 4};
    chain_config.row[2] = (chain_row_t){2, 1}; chain_config.row[3] = (chain_row_t){0, 4}; chain_config.row[4] = (chain_row_t){3, 3};
    song_idx.tsrc[song_cur][1] = 4u << 3;
    song_idx.tvar[song_cur][1] = (uint32_t)RV_MUTE << 8 | (uint32_t)RV_FILL << 16;
    song_idx.scene[song_cur][2].on = 1;
    song_idx.tsrc[song_cur][3] = 2u;
    song_idx.tvar[song_cur][3] = (uint32_t)RV_HALF << 20;
    g_pre = "arr";
}
static void s_arr(intptr_t a)
{
    go_title("ARRANGE"); frames(32);
    if (a == 14) { chain_play_ui(); frames(32); song.playing = 1; play_ms(1500); return; }
    if (a == 15) { ar_bar = 3; ar_k = 0; ar_sync(); press(B_REC); play_ms(600); return; }
    ar_k = (uint8_t)(a & 15); ar_bar = (uint16_t)(a >> 4); ar_sync(); ui.force = 1; frames(100);
}
static void s_octave(intptr_t a) { go_title("LEVEL"); frames(32); turn(EN_K4, (int32_t)a); frames(300); }   /* (v1.9.6) OCTAVE */
static void arr_shots(intptr_t a)
{
    (void)a;
    shot("level_octave_up", s_octave, 1);
    shot("arr_song", s_arr, 3 << 4);
    shot("arr_t1", s_arr, 1 | 5 << 4);
    shot("arr_scene", s_arr, 7 | 7 << 4);
    shot("arr_add", s_arr, 1 | 14 << 4);
    shot("arr_rec", s_arr, 15);
    shot("arr_play", s_arr, 14);
}

#ifndef UI_GOLDEN_NO_MAIN                        /* (v1.9.0 round 5: tests/flicker_test.c takes its harness) */
int main(int argc, char **argv)
{
    uint32_t i;
    int a = 1;
    if (a < argc && !strcmp(argv[a], "-l")) { g_list = 1; a++; }
    if (a + 1 < argc && !strcmp(argv[a], "-p")) { g_dir = argv[a + 1]; a += 2; }
    g_only = argv + a; g_nonly = argc - a;
    /* HOME's screens, stopped and playing (REC on, an ACID line) */
    context(c_home, 0, sec_list, 1 << SEC_HOME);
    context(c_play, 0, sec_list, 1 << SEC_HOME);
    /* every engine's EDIT pages */
    for (i = 0; i < NELEM(ENGS); i++) context(c_engine, (intptr_t)i, sec_list, 1 << SEC_EDIT);
    context(c_engine, 6, sec_list, 1 << SEC_SCL);      /* (v1.9.3) SCL on HIVE (ENGS[6]): the sphere in rows 24 .. 173 */
    /* SEQ: the melodic part's pages, the DRUM part's */
    context(c_seq, 0, sec_list, 1 << SEC_SEQ);
    context(c_seq, 1, sec_list, 1 << SEC_SEQ);
    /* FX GLO ENV LFO SCL ARP SAVE */
    context(c_wave, 0, sec_list, 1 << SEC_FX | 1 << SEC_GLO | 1 << SEC_ENV | 1 << SEC_LFO | 1 << SEC_SCL | 1 << SEC_ARP |
                                 1 << SEC_SAVE);
    context(c_arp, 0, arp_shots, 0);           /* (v1.5.0) the ARP on: ARP, MOD, the layer */
    context(c_refkit, 0, sec_list, 1 << SEC_EDIT);   /* (v1.8.1) DRUM-W's REF KIT */
    context(c_refkit, 3, sec_list, 1 << SEC_EDIT);
    context(c_arr, 0, arr_shots, 0);                /* (v1.9.6) ARRANGE's grid */
    context(c_longname, 0, sec_list, 1 << SEC_GLO);   /* (v1.8.1) the header's name cut, whole on the footer */
    /* MENU, the confirm cards, messages, the layers (over HOME) */
    context(c_home, 0, cards, 0);
    context(c_engine, 5, xa_shots, 0);
    context(c_wave, 0, roll_shots, 0);             /* (v1.9.3) the roll's pages: a melody, chords, the playhead */         /* (v1.8.0) RADIO on: a station, its captures (ENGS[5]: RADIO) */
    context(c_engine, 0, show_shots, 0);       /* (v1.7.0 "more show") HOME > SCOPE: COLLIDER (DRUM), PHOSPHOR (WAVE) */
    context(c_engine, 1, show_shots, 1);
    /* MENU > LARGE */
    context(c_large, 0, large_shots, 0);
    context(c_home, 0, boot_shots, 0);           /* (v1.9.0 round 2) the splash */
    /* the eight palettes */
    for (i = 0; i < NPALETTES; i++) context(c_palette, (intptr_t)i, pal_shots, (intptr_t)i);
    return g_fail;
}
#endif
