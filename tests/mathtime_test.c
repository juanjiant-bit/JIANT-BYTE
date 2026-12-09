/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Juan Ignacio Antonucci (Juan Jiant) */
/* (v1.1b11, as JIANT FM V10.8.77) MATH's TIME (core.h P_KEY, eng_lofi.c lofi_time): the formula's t is two clocks, its
 * low 8 bits the note's (the pitch), the bits above the slow time (the rhythm). TIME: LOCK (-1) the slow time at C4's
 * pace whatever the key, KEY (0, was UNSYNC) the note's, SYNC (1) the song's clock, FIJO (2) all of t the song's; RTRG
 * (P_LRTRG) restarts it each note, with any of them.
 *   LOCK     the slow time the same at C4, C5 and G3 (BYTE, FLOAT, USER; full, half and a quarter of the rate); the
 *            rhythm heard the same (FLOAT F03's melody steps where C4's are); a mono line's notes one rhythm, RTRG off
 *   KEY      bit for bit as v1.1b10 (renders at G4, MOTION LIBRE and 1/4); faster up the keys
 *   LOCK = KEY at C4, bit for bit, every factory preset: each the same sound at C4 as v1.1b10's
 *   SYNC     t >> 13 a beat (lofi_time against the song's position), twice as slow at half the tempo (F03's steps
 *            twice as far apart), C4's and C5's steps the same
 *   RTRG     ON: a note restarts the slow time (LOCK, KEY); OFF: it runs on (LOCK: as if one note was held)
 *   the defaults  a factory preset, the power-on parts and the dice LOCK; FUNC's slot (FORM B) and the others' untouched
 *   the page  EDIT > TIME on MATH alone (TIME RTRG CAOS), after MOTION; TIME's names LOCK KEY SYNC FIJO
 *   SPEED    (v1.1b12) a part's SPEED (fp_kp[FK_SPEED], EDIT > TIME's KNOB 4): 1/256X .. 1X (0, every preset's) .. 16X,
 *            its names; t's step and the slow time times it (LOCK, KEY, SYNC's song clock); FUNC's on its beat time P;
 *            MATH's and FUNC's kept in a project ('F' 'S')
 *   back-compat  a project and two user presets stored by v1.1b10 (mathtime_old.h, made by this file built on
 *            v1.1b10's tree with -DMT_GEN: `mathtime_test gen`) load as they were and sound bit for bit as there; a LOCK
 *            stored and loaded again stays LOCK, in a project and a user preset
 * The song's clock by hand (as loopq_test.c), the parts rendered alone (track_render) */
#include <stdarg.h>
#define UI_TEST_NO_MAIN
#include "ui_test.c"
#ifndef MT_GEN
#include "mathtime_old.h"
/* (tailfix) the renders' last bit: dsp.c voice_amp one truncation, not two (as JIANT FM V10.8.88). The renders of
 * mathtime_old.h's v1.1b10 sounds now differ from v1.1b10's by at most 2 LSB (rms 0.6 LSB, -101 dBFS; the mean +0.36:
 * the double truncation's bias down gone), so their hashes are these; mathtime_old.h's (generated, not edited) the
 * renders before it */
static const uint32_t MT_G4_TF[MT_NPRE] = {
    0x2CE610EFu, 0x8CEA396Bu, 0x94A4DAE8u, 0x2849C84Au, 0x294B4A16u, 0xA84E27E9u, 0xA092DD89u, 0x9C7442E1u,
    0x3881C6D5u, 0x727E940Du, 0x5D8804DFu, 0xB92F3719u};
static const uint32_t MT_G4M_TF[MT_NPRE] = {
    0x6DD77A10u, 0x32B7A1BBu, 0x5F22C15Eu, 0x27C12AFEu, 0xE8ED5C35u, 0x37FA1214u, 0x2A998DBEu, 0x10C6EFD2u,
    0x0987F556u, 0x727E940Du, 0x136E58FCu, 0x75FB0253u};
static const uint32_t MT_C4_TF[MT_NPRE] = {
    0x1D1F3C97u, 0xEF2CB7D9u, 0xAA6CE912u, 0xF89E0E22u, 0x046A0C34u, 0xF3C36045u, 0x21B6A8EBu, 0x17FA8949u,
    0xE58D2FA6u, 0xAB1E3779u, 0x6B1694C0u, 0xF5C4D8B6u};
static const uint32_t MT_PROJ_H_TF[6] = {0xBB563E7Cu, 0xA8F38B9Au, 0xC5F5BF81u, 0xF6F727D9u, 0x0CC4E271u, 0x3B1A8EAEu};
static const uint32_t MT_UP_H_TF[2] = {0x59A8AC29u, 0xB4E98958u};
#define MT_G4 MT_G4_TF
#define MT_G4M MT_G4M_TF
#define MT_C4 MT_C4_TF
#define MT_PROJ_H MT_PROJ_H_TF
#define MT_UP_H MT_UP_H_TF
#endif

static int fails;
static void ok(int c, const char *fmt, ...)
{
    va_list ap;
    char b[300];
    va_start(ap, fmt);
    vsnprintf(b, sizeof b, fmt, ap);
    va_end(ap);
    printf("mathtime: %-104s %s\n", b, c ? "ok" : "FAIL");
    if (!c)
        fails++;
}
#define BPM 124u
static uint32_t song_bpm_half;                       /* (SYNC's test: the song at half the tempo) */
#define BL ((uint32_t)FS * 60u / (song_bpm_half ? BPM / 2u : BPM))   /* a beat (21338 samples) */
#define NB 600u                                      /* the blocks a render (~0.87 s) */
static int32_t ya[NB * CTL], yb[NB * CTL];
static void clock_reset(void) { beat_pos = beat_n = bar_n = 0; }
static void clock_tick(void)
{
    beat_pos += CTL;
    if (beat_pos >= BL) {
        beat_pos -= BL;
        if (++beat_n >= 4u) {
            beat_n = 0;
            bar_n++;
        }
    }
}
static uint32_t hash(const int32_t *y, uint32_t n)
{
    uint32_t h = 2166136261u, i;
    for (i = 0; i < n; i++)
        h = (h ^ (uint32_t)y[i]) * 16777619u;
    return h;
}
static double rms(const int32_t *y, uint32_t n)
{
    double s = 0;
    uint32_t i;
    for (i = 0; i < n; i++) s += (double)y[i] * y[i];
    return sqrt(s / n) / 32768.0;
}
/* part t alone, dry, for nb blocks from the song's start: note-ons at the blocks of on[] (each the note before let go),
 * the formula's text served (math_poll: USER) between the blocks as the main loop does */
typedef struct { uint16_t at; uint8_t note; } mt_ev_t;
static uint32_t play(track_t *t, const mt_ev_t *ev, uint32_t nev, uint32_t nb, int32_t *y)
{
    static int32_t blk[CTL];
    uint32_t b, k, last = 0;
    clock_reset();
    t->engine = t->eng_req;
    t->p[P_DIST] = t->p[P_CHOR] = t->p[P_DLY] = t->p[P_REV] = 0;
    math_poll();
    memset(blk, 0, sizeof blk);
    track_render(t, blk, CTL);                       /* (the formula asked for: the main loop compiles it) */
    math_poll();
    for (b = 0; b < nb; b++) {
        for (k = 0; k < nev; k++)
            if (ev[k].at == b) {
                if (last) trk_note_off(t, last);
                trk_note_on(t, ev[k].note, 100);
                last = ev[k].note;
            }
        memset(blk, 0, sizeof blk);
        track_render(t, blk, CTL);
        memcpy(y + b * CTL, blk, sizeof blk);
        clock_tick();
        if ((b & 7u) == 7u) math_poll();
    }
    return hash(y, nb * CTL);
}
static const mt_ev_t MELODY[] = {{0, 60}, {150, 64}, {300, 72}, {450, 55}};   /* C4 E4 C5 G3 */
static void quiet_all(void)
{
    uint32_t i;
    ui_power_on();
    ui_rec_prefs |= PREF_SIX >> 8;                   /* (MENU > TRACKS 6: T5 and T6 awake, as engopt_vg.c) */
    rp_apply();
    for (i = 0; i < NTRK; i++) trk[i].p[P_MUTE] = 0;
    song.g[G_BPM] = (int16_t)(song_bpm_half ? BPM / 2u : BPM);
    rng_state = 0x1234567u; clay_rng = 1u; dx_mot_rng = 0x9E3779B9u; mod_seed = 0x2545F491u;   /* (every render its
                                                         * own: S&H, RAND, as engopt_vg.c) */
}
/* a MATH factory preset on part k (apply_preset_to, as the device: RTRG on; v1.1b11: LOCK), then TIME and MOTION */
static track_t *math_part(uint32_t k, uint32_t preset, int32_t key, int32_t mot)
{
    track_t *t = &trk[k];
    set_engine_of(t, ENGI_LOFI);
    apply_preset_to(t, preset);
    t->engine = t->eng_req;
    t->p[P_KEY] = (int16_t)key;
    t->p[P_E4] = (int16_t)mot;
    return t;
}
static uint32_t one_note(uint32_t preset, int32_t key, int32_t mot, uint32_t note, int32_t *y)
{
    mt_ev_t ev = {0, (uint8_t)note};
    quiet_all();
    return play(math_part(0, preset, key, mot), &ev, 1, NB, y);
}

/* the project v1.1b10 stores (mathtime_old.h): six MATH parts, every TIME of before */
static void old_project_parts(void)
{
    track_t *t;
    quiet_all();
    math_part(0, 0, 0, 0);                           /* BYTEBEAT, KEY, LIBRE, RTRG on */
    t = math_part(1, 3, 0, 9);                       /* MATH KEYS (FLOAT), KEY, MOTION 1/4, RTRG off */
    t->p[P_LRTRG] = 0;
    math_part(2, 1, 1, 0);                           /* BYTE VAR, SYNC */
    math_part(3, 10, 20, 0);                         /* FLOAT ARP, 20: JIANT BYTE's first KEY's FIJO */
    t = math_part(4, 8, 5, 0);                       /* BYTE TONE, 5: the first KEY's ALTURA (a SYNC), LOOP 1 BAR */
    t->p[P_E7] = 3;
    t = math_part(5, 2, 0, 6);                       /* USER (BYTE BENT's), KEY, MOTION 1/8, RTRG off */
    t->p[P_E1] = RW_USER; t->p[P_E2] = 77; t->p[P_E3] = 0; t->p[P_LRTRG] = 0;
}
/* the user presets v1.1b10 stores: FLOAT PAD KEY, BYTE VAR FIJO on 1/4 */
static void old_sound(uint32_t k)
{
    quiet_all();
    if (k == 0u)
        math_part(0, 11, 0, 0);
    else
        math_part(0, 1, 2, 9);
    song.sel = 0;
}
static void put_bytes(const char *name, const uint8_t *b, uint32_t n)
{
    uint32_t i;
    printf("static const uint8_t %s[%u] = {", name, n);
    for (i = 0; i < n; i++)
        printf("%s0x%02X%s", i % 24u ? "" : "\n    ", b[i], i + 1u < n ? "," : "");
    printf("\n};\n");
}
/* the project stored (raw, n bytes) loaded from slot 0 at power-on */
static void load_raw(const uint8_t *raw, uint32_t n)
{
    quiet_all();
    memset(proj_slot[0].raw, 0, sizeof proj_slot[0].raw);
    memcpy(proj_slot[0].raw, raw, n);
    project_load(0);
}
/* renders of the old project, part by part, each after it is loaded */
static void old_project_renders(const uint8_t *raw, uint32_t n, uint32_t *h)
{
    uint32_t k;
    for (k = 0; k < 6u; k++) {
        load_raw(raw, n);
        h[k] = play(&trk[k], MELODY, NELEM(MELODY), NB, ya);
        if (rms(ya, NB * CTL) < 1e-3) fprintf(stderr, "mathtime: the old project's part %u silent\n", k);
    }
}
/* user preset r loaded (slot k) on part 0, an INIT FLOAT there before, at power-on */
static uint32_t old_sound_render(uint32_t k, const up_rec_t *r)
{
    quiet_all();
    up_put(k, r);
    song.sel = 0;
    set_engine_of(&trk[0], ENGI_LOFI);
    apply_preset_to(&trk[0], 9);
    trk[0].engine = trk[0].eng_req;
    up_load(k);
    k = play(&trk[0], MELODY, NELEM(MELODY), NB, ya);
    if (rms(ya, NB * CTL) < 1e-3) fprintf(stderr, "mathtime: the old sound silent\n");
    return k;
}
/* the renders that say KEY and C4 sounded as they did (v1.1b10's, mathtime_old.h): every MATH preset at G4 in KEY,
 * LIBRE and 1/4; and at C4 as its preset loads (v1.1b10: KEY; v1.1b11: LOCK) */
static void key_renders(uint32_t *g4, uint32_t *g4m, uint32_t *c4)
{
    uint32_t p;
    for (p = 0; p < NELEM(LOFI_PRESETS); p++) {
        g4[p] = one_note(p, 0, 0, 67, ya);
        g4m[p] = one_note(p, 0, 9, 67, ya);
        quiet_all();
        {
            mt_ev_t ev = {0, 60};
            track_t *t = &trk[0];
            set_engine_of(t, ENGI_LOFI);
            apply_preset_to(t, p);                   /* (TIME as the preset loads it) */
            c4[p] = play(t, &ev, 1, NB, ya);
        }
    }
}

#ifdef MT_GEN
/* `mathtime_test gen` (built with -DMT_GEN on v1.1b10's tree): mathtime_old.h */
int main(int argc, char **argv)
{
    static uint32_t h[6], g4[16], g4m[16], c4[16];
    static uint8_t raw[sizeof proj_slot[0].raw];
    static up_rec_t rec[2];
    uint32_t k, n;
    (void)argc; (void)argv;
    printf("/* SPDX-License-Identifier: GPL-3.0-only\n * Copyright (C) 2026 Juan Ignacio Antonucci (Juan Jiant) */\n");
    printf("/* (v1.1b11) what BYTE v1.1b10 stored and sounded, for tests/mathtime_test.c: made by that file built with\n"
           " * -DMT_GEN on v1.1b10's tree (betamix 10e4e836), `mathtime_test gen`. Do not edit by hand */\n");
    old_project_parts();
    project_save(0);
    for (n = sizeof proj_slot[0].raw; n && !proj_slot[0].raw[n - 1u]; n--)
        ;
    put_bytes("MT_PROJ", proj_slot[0].raw, n);
    memcpy(raw, proj_slot[0].raw, n);
    old_project_renders(raw, n, h);
    printf("static const uint32_t MT_PROJ_H[6] = {");
    for (k = 0; k < 6u; k++) printf("%s0x%08Xu", k ? ", " : "", h[k]);
    printf("};\n");
    for (k = 0; k < 2u; k++) {
        char nm[16];
        old_sound(k);
        up_store(k, k ? "OLD FIJO" : "OLD KEY");
        snprintf(nm, sizeof nm, "MT_UP%u", k);
        put_bytes(nm, (const uint8_t *)up_rec(k), sizeof(up_rec_t));
        rec[k] = *up_rec(k);
    }
    for (k = 0; k < 2u; k++)
        h[k] = old_sound_render(k, &rec[k]);
    printf("static const uint32_t MT_UP_H[2] = {0x%08Xu, 0x%08Xu};\n", h[0], h[1]);
    key_renders(g4, g4m, c4);
    n = NELEM(LOFI_PRESETS);
    printf("#define MT_NPRE %uu\n", n);
    printf("static const uint32_t MT_G4[MT_NPRE] = {");
    for (k = 0; k < n; k++) printf("%s0x%08Xu", k ? ", " : "", g4[k]);
    printf("};\nstatic const uint32_t MT_G4M[MT_NPRE] = {");
    for (k = 0; k < n; k++) printf("%s0x%08Xu", k ? ", " : "", g4m[k]);
    printf("};\nstatic const uint32_t MT_C4[MT_NPRE] = {");
    for (k = 0; k < n; k++) printf("%s0x%08Xu", k ? ", " : "", c4[k]);
    printf("};\n");
    return 0;
}
#else

/* the voice sounding on part t (the first active) */
static voice_t *sounding(track_t *t)
{
    uint32_t k;
    for (k = 0; k < NVOICE; k++)
        if (t->v[k].active) return &t->v[k];
    return &t->v[0];
}
/* a note held nb blocks on part 0 as preset p loads (TIME key, RTRG rt), the voice's slow time after it */
static uint32_t slow_after(uint32_t p, int32_t key, uint32_t note, uint32_t nb)
{
    mt_ev_t ev = {0, (uint8_t)note};
    quiet_all();
    play(math_part(0, p, key, 0), &ev, 1, nb, ya);
    return sounding(&trk[0])->ph[1];
}
/* the steps heard (F03: its melody's, a level each): the windows (4 blocks) where the level's mean over the next 8 is
 * 6 % off the 8 before's, the most off of its neighbours (4 each side); at most 32 */
static uint32_t onsets(const int32_t *y, uint32_t *at)
{
    static double L[NB / 4u], D[NB / 4u];
    uint32_t i, j, n = 0, nw = NB / 4u;
    for (i = 0; i < nw; i++)
        L[i] = rms(y + i * 4u * CTL, 4u * CTL);
    for (i = 0; i < nw; i++) {
        double m = 0, q = 0;
        D[i] = 0;
        if (i < 8u || i + 8u > nw) continue;
        for (j = 0; j < 8u; j++) { m += L[i - 8u + j]; q += L[i + j]; }
        D[i] = fabs(q - m) / (q > m ? q : m);
    }
    for (i = 8u; i + 8u <= nw; i++) {
        int top = D[i] > 0.06;
        for (j = i - 4u; j <= i + 4u && top; j++)
            if (j != i && j < nw && (D[j] > D[i] || (D[j] == D[i] && j < i))) top = 0;
        if (top && n < 32u) at[n++] = i;
    }
    return n;
}
static int same_onsets(const uint32_t *a, uint32_t na, const uint32_t *b, uint32_t nb)
{
    uint32_t i;
    if (na != nb) return 0;
    for (i = 0; i < na; i++)
        if (a[i] + 1u < b[i] || b[i] + 1u < a[i]) return 0;
    return 1;
}
/* INIT FLOAT as F03 (ALGO 8), LOOP off: a melody of steps, each its envelope; a note held */
static void f03(int32_t key, uint32_t note, int32_t *y)
{
    mt_ev_t ev = {0, (uint8_t)note};
    track_t *t;
    quiet_all();
    t = math_part(0, 9, key, 0);
    t->p[P_E2] = 8; t->p[P_E7] = 0;
    t->p[P_ATK] = 0; t->p[P_DEC] = 0; t->p[P_SUS] = 127;   /* (the level the formula's alone) */
    play(t, &ev, 1, NB, y);
}

static void test_defaults(void)
{
    uint32_t p, good = 1, i, any = 0;
    track_t *t = &trk[0];
    quiet_all();
    for (p = 0; p < NELEM(LOFI_PRESETS); p++) {
        set_engine_of(t, ENGI_LOFI);
        apply_preset_to(t, p);
        good &= t->p[P_KEY] == LK_LOCK && t->p[P_LRTRG] == 1;
    }
    ok(good, "every MATH factory preset loads TIME LOCK (and RTRG ON, as before)");
    set_engine_of(t, ENGI_WAVE);
    apply_preset_to(t, 0);
    ok(t->p[P_KEY] >= 0, "a WAVE preset: its FRAMES (TIME's slot) its own (%d)", t->p[P_KEY]);
    set_engine_of(t, ENGI_DRUM);
    apply_preset_to(t, 0);
    ok(t->p[P_KEY] >= 0, "a DRUM-X kit: its GAIN (TIME's slot) its own (%d)", t->p[P_KEY]);
    power_on_parts();                                /* (today's power-on parts: engines.c TRK_DEF, main.c) */
    for (i = 0, good = 1; i < NTRK; i++)
        if (trk[i].eng_req == ENGI_LOFI) { any++; good &= trk[i].p[P_KEY] == LK_LOCK; }
    ok(any && good, "the power-on MATH parts LOCK (%u of them)", any);
    quiet_all();
    set_engine_of(t, ENGI_LOFI);
    ok(t->p[P_KEY] == LK_LOCK, "a part turned MATH (its first preset): LOCK");
}

static void test_page(void)
{
    track_t *t = TSEL;
    const param_desc_t *d;
    uint32_t i, pg = NPAGES, vis[4] = {0}, e;
    static const uint32_t ENG4[4] = {ENGI_LOFI, ENGI_WAVE, ENGI_RADIO, ENGI_DRUM};
    quiet_all();
    for (e = 0; e < 4u; e++) {
        set_engine_of(t, ENG4[e]);
        t->engine = t->eng_req;
        for (i = 0; i < NPAGES; i++)
            if (PAGES[i].fam == FAM_EDIT && str_eq(PAGES[i].title, "TIME") && page_visible(i)) { vis[e] = 1; pg = i; }
    }
    ok(vis[0] && !vis[1] && !vis[2] && !vis[3], "EDIT > TIME: MATH's alone (WAVE %u ALIEN %u DRUM %u)", vis[1], vis[2], vis[3]);
    ok(pg < NPAGES && PAGES[pg].id[0] == P_KEY && PAGES[pg].id[1] == P_LRTRG && PAGES[pg].id[2] == P_CAOS,
       "EDIT > TIME: KNOB 1 TIME, KNOB 2 RTRG, KNOB 3 CAOS");
    set_engine_of(t, ENGI_LOFI);
    t->engine = t->eng_req;
    {
        uint32_t k, n = nav_ch(SEC_EDIT)->n, seen = 0, order = 0;
        for (k = 0; k < n; k++) {
            uint32_t q = nv_page(SEC_EDIT, k);
            if (q >= NPAGES) continue;
            if (seen == 1u && q == pg) order = 1;    /* (the page after EDIT 2) */
            if (PAGES[q].id[0] == P_E4 || seen) seen++;
        }
        ok(order, "MATH's EDIT chain: FORMULA, MOTION, then TIME");
    }
    d = track_desc(t, P_KEY);
    ok(d->min == -1 && d->max == 2 && d->def == -1 && str_eq(desc_nm(d, -1), "LOCK") && str_eq(desc_nm(d, 0), "KEY") &&
       str_eq(desc_nm(d, 1), "SYNC") && str_eq(desc_nm(d, 2), "FIJO"), "TIME: LOCK KEY SYNC FIJO (-1 .. 2), LOCK its default");
    d = track_desc(t, P_LRTRG);
    ok(str_eq(d->label, "RTRG") && d->max == 1, "RTRG: ON / OFF");
    set_engine_of(t, ENGI_LOFI);
    t->engine = t->eng_req;
    go_title("TIME");
    frame();
    ok(ui.page == pg, "go to EDIT > TIME on a MATH part");
}

static void test_lock(void)
{
    /* the slow time (the voice's ph[1]) after 300 blocks: LOCK the same at C4, C5, G3; KEY the note's */
    static const uint8_t PR[3] = {0, 3, 10};          /* BYTEBEAT, MATH KEYS (FLOAT), FLOAT ARP */
    uint32_t q;
    for (q = 0; q < 3u; q++) {
        uint32_t l4 = slow_after(PR[q], LK_LOCK, 60, 300), l5 = slow_after(PR[q], LK_LOCK, 72, 300),
                 l3 = slow_after(PR[q], LK_LOCK, 55, 300);
        uint32_t k4 = slow_after(PR[q], 0, 60, 300), k5 = slow_after(PR[q], 0, 72, 300);
        ok(l4 && l4 == l5 && l4 == l3, "%-10s LOCK: the slow time the same at C4 C5 G3 (%u)", LOFI_PRESETS[PR[q]].name, l4);
        ok(k4 == l4 && k5 > k4 + k4 / 2u, "%-10s KEY: C4's the same, C5's twice as fast (%u, %u)", LOFI_PRESETS[PR[q]].name,
           k4, k5);
    }
    {   /* USER: the part's own formula, its time the same */
        uint32_t l4, l5;
        quiet_all();
        {
            mt_ev_t ev = {0, 60};
            track_t *t = math_part(0, 0, LK_LOCK, 0);
            t->p[P_E1] = RW_USER; t->p[P_E2] = 77;
            play(t, &ev, 1, 300, ya);
            l4 = sounding(t)->ph[1];
            quiet_all();
            t = math_part(0, 0, LK_LOCK, 0);
            t->p[P_E1] = RW_USER; t->p[P_E2] = 77;
            ev.note = 72;
            play(t, &ev, 1, 300, ya);
            l5 = sounding(t)->ph[1];
        }
        ok(l4 && l4 == l5, "USER LOCK: the slow time the same at C4 and C5 (%u)", l4);
    }
    {   /* the rhythm heard: FLOAT F03 (a nibble-table melody, a step and its envelope each 2048 t) at C5 against C4 */
        uint32_t a[32], b[32], c[32], na, nb, nc;
        f03(LK_LOCK, 60, ya);
        na = onsets(ya, a);
        f03(LK_LOCK, 72, yb);
        nb = onsets(yb, b);
        f03(0, 72, yb);
        nc = onsets(yb, c);
        ok(na >= 1u && same_onsets(a, na, b, nb), "FLOAT F03 LOCK: C5's steps where C4's are (%u, the first at %u ms)", nb,
           nb ? b[0] * 4u * CTL * 1000u / FS : 0u);
        ok(nc >= 2u * na + 1u, "FLOAT F03 KEY: C5's steps twice as many as C4's (%u, %u)", nc, na);
        f03(LK_LOCK, 55, yb);
        nb = onsets(yb, b);
        ok(same_onsets(a, na, b, nb), "FLOAT F03 LOCK: G3's steps where C4's are (%u)", nb);
    }
    {   /* LOCK = KEY at C4, bit for bit, every preset (MOTION LIBRE and 1/4) */
        uint32_t p, good = 1, bad = 0;
        for (p = 0; p < NELEM(LOFI_PRESETS); p++) {
            uint32_t m;
            for (m = 0; m < 2u; m++) {
                uint32_t a = one_note(p, LK_LOCK, m ? 9 : 0, 60, ya), b = one_note(p, 0, m ? 9 : 0, 60, yb);
                if (a != b || rms(ya, NB * CTL) < 1e-4) { good = 0; bad = p; }
            }
        }
        ok(good, "LOCK = KEY at C4, bit for bit: all %u MATH presets, MOTION LIBRE and 1/4%s", (unsigned)NELEM(LOFI_PRESETS),
           good ? "" : bad ? " (one apart)" : " (the first apart)");
    }
    {   /* half and a quarter of the rate (voice.c: MATH an octave up a halving, 192): lofi_time's step, LOCK at any key
         * C4's, KEY at C4 the same */
        uint32_t sh, good = 1;
        int16_t pk[P_COUNT];
        memset(pk, 0, sizeof pk);
        for (sh = 0; sh < 3u; sh++) {
            uint32_t fl;
            vh_sh_c[0] = vh_sh_c[1] = (uint8_t)sh;
            for (fl = 0; fl < 2u; fl++) {   /* (KEY: the renders' own step, lofi_time's 0; LOCK lofi_time's, C4's) */
                uint32_t c4 = pitch_inc(960u + 192u * sh), t4 = fl ? c4 >> 3 : (c4 >> 8) * 31u, k4 = ((t4 >> 8) * 16u) >> 16;
                lofi_tm_t a, b;
                pk[P_KEY] = LK_LOCK; lofi_time(pk, &a, fl);
                pk[P_KEY] = 0; lofi_time(pk, &b, fl);
                good &= a.inc == k4 && a.inc && !b.inc && a.mul == 16u && b.mul == 16u;
                pk[P_KEY] = LK_LOCK; pk[P_E4] = 9; lofi_time(pk, &a, fl);   /* (a note value: the tempo's, LOCK and KEY alike) */
                pk[P_KEY] = 0; lofi_time(pk, &b, fl);
                pk[P_E4] = 0;
                good &= a.inc == b.inc && a.inc;
            }
        }
        vh_sh_c[0] = vh_sh_c[1] = 0;
        ok(good, "LOCK's slow time C4's (KEY's the note's, the renders'), a note value's the tempo's: full, half and a quarter "
           "of the rate, BYTE and FLOAT");
        ok(LOFI_C4[0] == pitch_inc(960) && LOFI_C4[1] == pitch_inc(1152) && LOFI_C4[2] == pitch_inc(1344),
           "LOCK's C4 (eng_lofi.c LOFI_C4) pitch_inc's at the full, half and a quarter of the rate");
    }
}

static void test_key(void)
{
    static uint32_t g4[16], g4m[16], c4[16];
    uint32_t p, a = 1, b = 1, c = 1;
    key_renders(g4, g4m, c4);
    for (p = 0; p < MT_NPRE; p++) {
        a &= g4[p] == MT_G4[p];
        b &= g4m[p] == MT_G4M[p];
        c &= c4[p] == MT_C4[p];
    }
    ok(MT_NPRE == NELEM(LOFI_PRESETS) && a && b, "KEY bit for bit as v1.1b10: every MATH preset at G4, MOTION LIBRE and 1/4");
    ok(c, "every MATH preset at C4 as it loads now (LOCK) bit for bit v1.1b10's (KEY): the same sound at C4");
}

static void test_sync(void)
{
    int16_t pk[P_COUNT];
    lofi_tm_t m;
    uint32_t good = 1, b, r120, r60;
    memset(pk, 0, sizeof pk);
    pk[P_KEY] = 1;
    song.g[G_BPM] = 120;
    for (b = 0; b < 12u; b++) {                       /* (on each beat: t >> 13 the beats since the song's start) */
        bar_n = b / 4u; beat_n = b % 4u; beat_pos = 0;
        lofi_time(pk, &m, 0);
        good &= m.sy && (m.sb >> 13) == b && (m.sb & 8191u) == 0u;
        beat_pos = (uint32_t)FS * 60u / 120u / 2u;   /* (half a beat on: half of 8192) */
        lofi_time(pk, &m, 0);
        good &= m.sb == b * 8192u + 4096u;
    }
    r120 = m.sr;
    song.g[G_BPM] = 60;
    lofi_time(pk, &m, 0);
    r60 = m.sr;
    ok(good, "SYNC: the slow time the song's, t >> 13 a beat (12 beats, and half of one)");
    ok(r60 * 2u + 2u >= r120 && r60 * 2u <= r120 + 2u, "SYNC: at 60 BPM the slow time half as fast as at 120 (%u, %u)", r60, r120);
    {   /* C4 and C5 the same slow time, heard (FLOAT ARP: its steps), and the steps the tempo's */
        uint32_t a[32], b[32], na, nb;
        f03(1, 60, ya);
        na = onsets(ya, a);
        f03(1, 72, yb);
        nb = onsets(yb, b);
        ok(na >= 2u && same_onsets(a, na, b, nb), "FLOAT F03 SYNC: C5's steps where C4's are (%u, %u)", nb, na);
        song_bpm_half = 1;
        f03(1, 60, yb);
        song_bpm_half = 0;
        nb = onsets(yb, b);
        {
            double pa = na > 1u ? (double)(a[na - 1u] - a[0]) / (na - 1u) : 0, pb = nb > 1u ? (double)(b[nb - 1u] - b[0]) / (nb - 1u) : 0;
            ok(na > 4u && nb > 2u && nb * 2u <= na + 1u && fabs(pb / pa - 2.0) < 0.15,
               "FLOAT F03 SYNC at half the tempo: half the steps (%u of %u), twice as far apart (x%.2f)", nb, na, pa ? pb / pa : 0);
        }
    }
}

static void test_rtrg(void)
{
    /* a MONO line, C4 for 200 blocks, then G4 (the same voice): the slow time after 400 */
    static const mt_ev_t LINE[] = {{0, 60}, {200, 67}};
    uint32_t key, rt, s[2][2], held, fresh;
    for (key = 0; key < 2u; key++)
        for (rt = 0; rt < 2u; rt++) {
            track_t *t;
            quiet_all();
            t = math_part(0, 10, key ? 0 : LK_LOCK, 0);
            t->p[P_VOICE] = V_MONO;
            t->p[P_LRTRG] = (int16_t)rt;
            play(t, LINE, 2, 400, ya);
            s[key][rt] = sounding(t)->ph[1];
        }
    held = slow_after(10, LK_LOCK, 60, 400);
    fresh = slow_after(10, LK_LOCK, 67, 200);
    ok(s[0][0] == held, "LOCK, RTRG OFF: a mono line's slow time runs on across its notes, as one note held (%u)", held);
    /* (a new voice renders a first sample at the full rate, a voice struck again does not: a few steps of the slow time
     * apart) */
    ok(s[0][1] + 8u >= fresh && s[0][1] <= fresh + 8u && s[0][0] > s[0][1] * 3u / 2u,
       "LOCK, RTRG ON: the second note starts the slow time again (%u, a new note's %u)", s[0][1], fresh);
    fresh = slow_after(10, 0, 67, 200);
    ok(s[1][1] + 8u >= fresh && s[1][1] <= fresh + 8u && s[1][0] > s[1][1] * 3u / 2u,
       "KEY, RTRG ON: restarted (%u, a new note's %u); OFF: runs on (%u)", s[1][1], fresh, s[1][0]);
}

static void test_store(void)
{
    uint32_t k, good = 1;
    /* the project of v1.1b10 */
    load_raw(MT_PROJ, sizeof MT_PROJ);
    {
        static const int16_t KEYS[6] = {0, 0, 1, 20, 5, 0};
        for (k = 0; k < 6u; k++) good &= trk[k].eng_req == ENGI_LOFI && trk[k].p[P_KEY] == KEYS[k];
        ok(good, "a v1.1b10 project: its MATH parts' TIME as stored (KEY KEY SYNC 20 5 KEY)");
    }
    {
        uint32_t h[6];
        old_project_renders(MT_PROJ, sizeof MT_PROJ, h);
        for (k = 0, good = 1; k < 5u; k++) good &= h[k] == MT_PROJ_H[k];   /* (v1.1b12: its USER part, T6, the mixed
                                                         * seeds' generator in the old one's place: loaded and sounding,
                                                         * not bit for bit) */
        ok(good, "a v1.1b10 project: its five BYTE / FLOAT parts bit for bit as v1.1b10 played them (KEY, MOTION, SYNC, "
           "the first KEY's FIJO and ALTURA)");
    }
    /* its user presets */
    for (k = 0; k < 2u; k++) {
        up_rec_t r;
        uint32_t h;
        memcpy(&r, k ? MT_UP1 : MT_UP0, sizeof r);
        h = old_sound_render(k, &r);
        ok(up_used(k) && trk[0].p[P_KEY] == (k ? 2 : 0), "a v1.1b10 user preset loads its TIME (%s)", k ? "FIJO" : "KEY");
        ok(h == MT_UP_H[k], "a v1.1b10 user preset (%s) bit for bit as v1.1b10 played it", k ? "BYTE VAR FIJO" : "FLOAT PAD KEY");
    }
    /* a LOCK stored and loaded again: a project, a user preset */
    quiet_all();
    math_part(2, 5, LK_LOCK, 0);
    project_save(1);
    trk[2].p[P_KEY] = 0;
    project_load(1);
    ok(trk[2].p[P_KEY] == LK_LOCK, "a project with a LOCK part: LOCK again when it loads");
    song.sel = 2;
    up_store(5, "LOCK");
    trk[2].p[P_KEY] = 1;
    up_load(5);
    ok(trk[2].p[P_KEY] == LK_LOCK && up_rec(5)->packed[P_KEY] == 64u - 1u,
       "a user preset of a LOCK part: stored -1, LOCK again when it loads");
    {   /* a firmware before LOCK (TIME 0 .. 127 stored: param_fit) reads it as KEY: the same sound at C4 */
        param_desc_t old = TP[P_KEY];
        old.min = 0;
        ok(param_fit(&old, LK_LOCK) == 0, "a store's LOCK read by a firmware before it: KEY (the same at C4)");
    }
}

/* (v1.1b12) SPEED: the factor, its names, the slow time and t's step times it, FUNC's on P and in a project */
static uint32_t slow_spd(uint32_t p, int32_t key, int32_t spd, uint32_t *tt)
{
    mt_ev_t ev = {0, 60};
    track_t *t;
    quiet_all();
    t = math_part(0, p, key, 0);
    fp_kp[0][FK_SPEED] = (int16_t)spd;
    play(t, &ev, 1, 300, ya);
    *tt = (uint32_t)sounding(t)->s[2];
    return sounding(t)->ph[1];
}
static void test_speed(void)
{
    static const int8_t V[6] = {-64, -24, -4, 0, 6, 64};
    static const char *const N[6] = {"1/256", "1/8", ".71", "1", "1.30", "16"};
    uint32_t k, good = 1;
    char val[8];
    const char *unit;
    track_t *t = TSEL;
    ok(spd_q16(-64) == 256u && spd_q16(-8) == 32768u && spd_q16(0) == 65536u && spd_q16(16) == 131072u &&
       spd_q16(64) == 1048576u && spd_q16(-127) == 256u && spd_q16(127) == 1048576u,
       "SPEED: 1/256X (-64), 1/2X (-8), 1X (0), 2X (16), 16X (64); past them clamped");
    quiet_all();
    set_engine_of(t, ENGI_LOFI);
    t->engine = t->eng_req;
    for (k = 0; k < NELEM(LOFI_PRESETS); k++) { fp_kp[song.sel % NTRK][FK_SPEED] = 9; apply_preset_to(t, k); good &= fp_kp[song.sel % NTRK][FK_SPEED] == 0; }
    ok(good, "SPEED: every MATH factory preset at 1X");
    for (k = 0, good = 1; k < 6u; k++) {
        param_format(&MATH_SPEED, V[k], val, &unit);
        good &= str_eq(val, N[k]) && str_eq(unit, "X");
        if (!str_eq(val, N[k])) printf("  SPEED %d: \"%s\"\n", V[k], val);
    }
    ok(good, "SPEED's names: 1/256X 1/8X .71X 1X 1.30X 16X");
    {   /* MATH's EDIT > TIME, KNOB 4: the part's SPEED */
        int16_t *vp = 0;
        uint32_t i, pg = NPAGES;
        for (i = 0; i < NPAGES; i++) if (str_eq(PAGES[i].title, "TIME")) pg = i;
        ok(pg < NPAGES && page_desc(&PAGES[pg], 3, &vp) == &MATH_SPEED && vp == &fp_kp[song.sel % NTRK][FK_SPEED],
           "EDIT > TIME's KNOB 4: SPEED, the part's (fp_kp)");
    }
    {   /* the slow time and t after 300 blocks: LOCK 2X twice, 1/2X half; KEY the same */
        uint32_t t0, t2, th, l0 = slow_spd(0, LK_LOCK, 0, &t0), l2 = slow_spd(0, LK_LOCK, 16, &t2), lh = slow_spd(0, LK_LOCK, -8, &th), tx;
        ok(l0 && l2 >= 2u * l0 - 4u && l2 <= 2u * l0 + 4u && fabs((double)lh / l0 - 0.5) < 0.03,
           "BYTEBEAT LOCK: the slow time x2 at 2X, x1/2 at 1/2X (%u %u %u)", l0, l2, lh);
        {   /* far slower: the slow time still moving, in proportion (its step a fraction of a Q8, dithered) */
            uint32_t l8 = slow_spd(0, LK_LOCK, -24, &tx), l64 = slow_spd(0, LK_LOCK, -48, &tx), k8 = slow_spd(0, 0, -24, &tx);
            ok(fabs((double)l8 / l0 - 0.125) < 0.02 && l64 > 0u && fabs((double)l64 / l0 - 1.0 / 64) < 0.01 &&
               fabs((double)k8 / l0 - 0.125) < 0.02, "BYTEBEAT 1/8X, 1/64X: the slow time x1/8 (%u), x1/64 (%u); KEY 1/8X (%u)",
               l8, l64, k8);
        }
        ok(t2 >= 2u * t0 - 4u && t2 <= 2u * t0 + 4u && th + 4u >= t0 / 2u && th <= t0 / 2u + 4u,
           "BYTEBEAT: the note's t x2 at 2X, x1/2 at 1/2X (%u %u %u)", t0, t2, th);
        l0 = slow_spd(3, 0, 0, &t0); l2 = slow_spd(3, 0, 16, &t2);
        ok(l0 && l2 >= 2u * l0 - 4u && l2 <= 2u * l0 + 4u && t2 >= 2u * t0 - 4u && t2 <= 2u * t0 + 4u,
           "MATH KEYS (FLOAT) KEY: the slow time and t x2 at 2X (%u %u, %u %u)", l0, l2, t0, t2);
    }
    {   /* SYNC: the song's place and its step times SPEED */
        int16_t pk[P_COUNT];
        lofi_tm_t a, b;
        memset(pk, 0, sizeof pk);
        pk[P_KEY] = 1;
        song.g[G_BPM] = 120;
        bar_n = 1; beat_n = 2; beat_pos = 0;
        fp_kp[0][FK_SPEED] = 0;
        lofi_time(pk, &a, 0); lofi_spd(&trk[0], &a, 1000u);
        fp_kp[0][FK_SPEED] = 16;
        lofi_time(pk, &b, 0); lofi_spd(&trk[0], &b, 1000u);
        ok(b.sb == 2u * a.sb && b.sr >= 2u * a.sr - 1u && b.sr <= 2u * a.sr + 1u && b.ti == 2000u && a.ti == 1000u,
           "SYNC at 2X: the song's place (%u) and its step twice; t's step twice", b.sb);
    }
    {   /* FUNC's and MATH's SPEED kept in a project */
        quiet_all();
        math_part(3, 3, LK_LOCK, 0);                     /* (v1.4a1: FUNC retired: two MATH parts) */
        math_part(2, 3, LK_LOCK, 0);
        fp_kp[3][FK_SPEED] = -24;
        fp_kp[2][FK_SPEED] = 40;
        project_save(1);
        fp_kp[3][FK_SPEED] = fp_kp[2][FK_SPEED] = 0;
        project_load(1);
        ok(fp_kp[3][FK_SPEED] == -24 && fp_kp[2][FK_SPEED] == 40, "two MATH parts' SPEED (1/8X, 5.66X) kept in a project ('F' 'S')");
        fp_kp[3][FK_SPEED] = fp_kp[2][FK_SPEED] = 0;
    }
}

int main(void)
{
    test_speed();
    test_defaults();
    test_page();
    test_lock();
    test_key();
    test_sync();
    test_rtrg();
    test_store();
    if (fails) {
        printf("mathtime: %d FAILED\n", fails);
        return 1;
    }
    printf("mathtime: all ok\n");
    return 0;
}
#endif
