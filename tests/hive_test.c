/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Juan Ignacio Antonucci (Juan Jiant) */
/* (v1.4.4) HIVE (eng_hive.c), the body: a formula, the other parts or a pad of the kit striking or blowing twelve modes
 * (BAR BELL SKIN PLATE GLASS WOOD BYTES) or the strings (STRNG), rendered as the device does:
 *   the engine     its knobs, their names by the source and the material, its four pages (BODY STRIKE TOUCH MOTION)
 *                  alone, HOME's four
 *   every preset   sounds, bounded (no sample past full scale), no DC; its render's hash (a change to the sound shows)
 *   the materials  each struck at C2 .. C5: in tune (its fundamental within 12 cents of the note; BELL's strike), bounded,
 *                  DECAY's law (T60 0.03 s x 2^(DECAY / 12.5) x the material's, within 35 %), a long tail decaying to
 *                  silence (no step, no tone stuck, no DC); every material at its loudest (all knobs up, velocity 127,
 *                  BLOW, BITE) under full scale
 *   the knobs      BRIGHT PLACE STIFF SPREAD GRAIN LENGTH BITE VAR each move the spectrum; the matrix's LFO on them smooth
 *   the sources    MATH (every formula sounds struck), TRACK (the other parts, the block before: the drums come out
 *                  in the body; none playing: silence; LISTEN picks; never another HIVE that listens: no loop), PAD (each
 *                  of the kit's eight)
 *   before         each HIVE factory preset of before (v1.1b9 .. v1.4.3) as a project held it, converted (hv_convert):
 *                  STRNG, its TUNE, its knobs, sounds near its old level (within 10 dB), bounded; a project of before
 *                  (no 'H' 'C') and a user sound of before (no UP_HC_MARK) converted as they load, today's kept as they are
 *   the rows       the COMB line and the kit row given back clean (the voice ended, the engine changed)
 *   the budget     its state in the kit row and the COMB line (no RAM of its own), the CPU of a block (host, against
 *                  WAVE SAW PAD's)
 *   HIVE_WAV_DIR=dir writes each preset's render there; HIVE_HASH=1 prints the renders' hashes
 *   (tests/run_byte_tests.sh) */
#include <stdarg.h>
#define UI_TEST_NO_MAIN 1
#include "ui_test.c"

static int fails;
static void ok(int c, const char *fmt, ...)
{
    va_list ap;
    char b[320];
    va_start(ap, fmt);
    vsnprintf(b, sizeof b, fmt, ap);
    va_end(ap);
    printf("hive: %-110s %s\n", b, c ? "ok" : "FAIL");
    if (!c)
        fails++;
}

#define SECS 5u
#define NS (FS * SECS)
static double ya[NS], yb[NS];

static void setup(uint32_t engine, uint32_t preset)
{
    track_t *t = &trk[0];
    memset(trk, 0, sizeof trk);
    memset(drum_kit, 0, sizeof drum_kit);
    memset(comb_buf, 0, sizeof comb_buf);
    host_tracks_init();
    host_preset(t, engine, preset);
    t->p[P_DIST] = t->p[P_CHOR] = t->p[P_DLY] = t->p[P_REV] = 0;
    {   /* (two blocks with nothing played: its formula asked for and compiled, as the device's main loop has it by a note) */
        static int32_t b[CTL];
        track_render(t, b, CTL);
        track_render(t, b, CTL);
    }
}
/* notes held from 0 for `on` samples (k of them at once), then let go; n samples in all, the matrix as the device runs
 * it; h: the render's hash (FNV-1a over the samples) */
static uint32_t play_h(const uint8_t *notes, uint32_t k, uint32_t on, double *y, uint32_t n, uint32_t vel)
{
    static int32_t blk[CTL];
    uint32_t got = 0, j, h = 2166136261u;
    for (j = 0; j < k; j++)
        trk_note_on(&trk[0], notes[j], vel);
    while (got < n) {
        uint32_t i;
        int mb;
        if (got >= on && got < on + CTL)
            for (j = 0; j < k; j++)
                trk_note_off(&trk[0], notes[j]);
        mb = mod_begin(&trk[0]);
        memset(blk, 0, sizeof blk);
        track_render(&trk[0], blk, CTL);
        if (mb) mod_end(&trk[0]);
        for (i = 0; i < CTL && got < n; i++) {
            h = (h ^ (uint32_t)blk[i]) * 16777619u;
            y[got++] = blk[i] / 32768.0;
        }
    }
    return h;
}
static void play(const uint8_t *notes, uint32_t k, uint32_t on, double *y, uint32_t n) { (void)play_h(notes, k, on, y, n, 100); }
static double peak(const double *a, uint32_t n)
{
    double p = 0;
    for (uint32_t i = 0; i < n; i++) if (fabs(a[i]) > p) p = fabs(a[i]);
    return p;
}
static double rms(const double *a, uint32_t n)
{
    double s = 0;
    for (uint32_t i = 0; i < n; i++) s += a[i] * a[i];
    return n ? sqrt(s / n) : 0;
}
static double mean(const double *a, uint32_t n)
{
    double s = 0;
    for (uint32_t i = 0; i < n; i++) s += a[i];
    return n ? s / n : 0;
}
static int finite_all(const double *a, uint32_t n)
{
    for (uint32_t i = 0; i < n; i++) if (!isfinite(a[i])) return 0;
    return 1;
}
static double goertzel(const double *a, uint32_t n, double hz)   /* the power at hz */
{
    double w = 2 * M_PI * hz / FS, c = 2 * cos(w), s1 = 0, s2 = 0;
    for (uint32_t i = 0; i < n; i++) {
        double s0 = a[i] + c * s1 - s2;
        s2 = s1;
        s1 = s0;
    }
    return (s1 * s1 + s2 * s2 - c * s1 * s2) / ((double)n * n);
}
/* a spectrum: the power in 96 bands (a sixth of an octave each from 40 Hz), normalised */
static void spectrum(const double *a, uint32_t n, double *S)
{
    double t = 0;
    for (uint32_t b = 0; b < 96u; b++) {
        double f0 = 40.0 * pow(2.0, b / 6.0), p = 0;
        for (uint32_t k = 0; k < 4u; k++) p += goertzel(a, n, f0 * pow(2.0, k / 24.0));
        S[b] = p;
        t += p * p;
    }
    t = sqrt(t);
    for (uint32_t b = 0; b < 96u; b++) S[b] = t > 0 ? S[b] / t : 0;
}
static double band_dev(const double *a, const double *b, uint32_t n)   /* the largest band's change, dB */
{
    double A[96], B[96], dev = 0;
    spectrum(a, n, A);
    spectrum(b, n, B);
    for (uint32_t k = 0; k < 96u; k++)
        if (fmax(A[k], B[k]) > 1e-4 && fabs(10 * log10((A[k] + 1e-12) / (B[k] + 1e-12))) > dev)
            dev = fabs(10 * log10((A[k] + 1e-12) / (B[k] + 1e-12)));
    return dev;
}
/* T60 (s) of a's decay from t0 for len s: the slope of its level in 1024-sample steps, its top 35 dB */
static double t60_of(const double *a, double t0, double len)
{
    uint32_t i, n = 0, hop = 1024u, i0 = (uint32_t)(t0 * FS), i1 = (uint32_t)((t0 + len) * FS);
    double sx = 0, sy = 0, sxx = 0, sxy = 0, top = -999, db[600], tt[600], k = 0, m;
    for (i = i0; i + hop < i1 && n < 600u; i += hop, n++) {
        db[n] = 20 * log10(rms(a + i, hop) + 1e-9);
        tt[n] = (double)i / FS;
        if (db[n] > top) top = db[n];
    }
    for (i = 0; i < n; i++)
        if (db[i] > top - 35) { sx += tt[i]; sy += db[i]; sxx += tt[i] * tt[i]; sxy += tt[i] * db[i]; k++; }
    m = (k * sxy - sx * sy) / (k * sxx - sx * sx);
    return m < 0 ? -60.0 / m : 1e9;
}
static double f0_of(const double *a, uint32_t n, double f)   /* the strongest frequency within +-6 % of f, a cent a step */
{
    double best = 0, bp = -1, x;
    for (x = f * 0.94; x < f * 1.06; x *= 1.000578) {
        double p = goertzel(a, n, x);
        if (p > bp) { bp = p; best = x; }
    }
    return best;
}
static void wav_write(const char *dir, const char *name, const double *y, uint32_t n)
{
    char path[512], nm[64];
    uint32_t i, k = 0;
    FILE *f;
    for (i = 0; name[i] && k < sizeof nm - 1u; i++)
        nm[k++] = (char)(name[i] == ' ' ? '_' : name[i]);
    nm[k] = 0;
    snprintf(path, sizeof path, "%s/hive_%s.wav", dir, nm);
    f = fopen(path, "wb");
    if (!f) { printf("hive: cannot write %s\n", path); return; }
    {
        uint32_t data = n * 2u, v;
        uint16_t s;
        fwrite("RIFF", 1, 4, f); v = 36u + data; fwrite(&v, 4, 1, f); fwrite("WAVEfmt ", 1, 8, f);
        v = 16; fwrite(&v, 4, 1, f); s = 1; fwrite(&s, 2, 1, f); fwrite(&s, 2, 1, f);
        v = FS; fwrite(&v, 4, 1, f); v = FS * 2u; fwrite(&v, 4, 1, f); s = 2; fwrite(&s, 2, 1, f); s = 16; fwrite(&s, 2, 1, f);
        fwrite("data", 1, 4, f); fwrite(&data, 4, 1, f);
        for (i = 0; i < n; i++) {
            double x = y[i] * 1.5;
            int16_t q = (int16_t)(x > 1 ? 32767 : x < -1 ? -32767 : x * 32767);
            fwrite(&q, 2, 1, f);
        }
    }
    fclose(f);
}
static double now_s(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return ts.tv_sec + ts.tv_nsec * 1e-9;
}
static double cpu_us(uint32_t engine, uint32_t preset, uint8_t note)   /* host microseconds a block, one part, one key */
{
    static int32_t blk[CTL];
    uint32_t b, nb = 20000u;
    double t0;
    setup(engine, preset);
    trk_note_on(&trk[0], note, 100);
    for (b = 0; b < 200u; b++)
        track_render(&trk[0], blk, CTL);
    t0 = now_s();
    for (b = 0; b < nb; b++)
        track_render(&trk[0], blk, CTL);
    return (now_s() - t0) * 1e6 / nb;
}
static uint32_t pr_of(const char *nm)
{
    uint32_t k;
    for (k = 0; k < ENG_HIVE.npresets; k++)
        if (!strcmp(ENG_HIVE.presets[k].name, nm)) return k;
    printf("hive: no preset %s\n", nm);
    fails++;
    return 0;
}

/* HIVE's factory presets of before (v1.1b9 .. v1.4.3, eng_hive.c then: the strings, STRIKE TUNE TIME HOLD in the slots
 * the body's MATERIAL SOURCE FORMULA TUNE now hold), as a project of then holds them; STRIKE PLUCK GRIT KNOCK NOISE FELT
 * PULSE RAIN NONE 0..7; and their levels then (rms 0.1 .. 2 s of C3 held 2 s, the old engine, v1.4.3) */
static const preset_t HV_OLD[] = {
    {"DRONE QUINTA", {106, 18, 70, 10, 0, 70, 20, 10}, {8, 64, 127, 80}, 0, 1 | TAG(PAD), FX(0, 0, 0, 40), PAT(5),
     MODS(P_HVTIME, 4, P_HVHOLD, 1, P_LRATE, 20, P_LD_SHP, 10)},
    {"VIDRIO", {110, 12, 70, 40, 50, 118, 20, 0}, {30, 64, 127, 90}, 0, 1 | TAG(PAD), FX(0, 0, 0, 45), PAT(5),
     MODS(P_HVTCH, 7, P_HVPAIR, 3, P_HVTIME, 10, P_HVHOLD, 1, P_LRATE, 24, P_LD_FLT, 12, MMOD(1, PS_ENV2, PD_E(4), 40),
          P_E2ATK, 90, P_E2SUS, 100)},
    {"KOTO", {55, 4, 30, 8, 0, 96, 18, 0}, {0, 64, 127, 50}, 0, 1 | TAG(PLUCK), FX(0, 0, 20, 30), PAT(3),
     MODS(P_HVPAIR, 3, P_HVTIME, 8, P_ED_FLT, 20, MMOD(1, PS_VEL, PD_E(5), 20))},
    {"CAMPANA", {80, 8, 50, 120, 0, 110, 40, 0}, {0, 64, 127, 70}, 0, 1 | TAG(BELL), FX(0, 0, 10, 40), PAT(3),
     MODS(P_HVTCH, 2, P_HVTIME, 10, P_ED_FLT, 10)},
    {"CHELO", {70, 18, 25, 6, 80, 60, 30, 40}, {20, 64, 127, 60}, 0, 1 | TAG(LEAD), FX(0, 10, 20, 30), PAT(4),
     MODS(P_HVTCH, 7, P_HVPAIR, 3, P_HVTIME, 2, P_LRATE, 12, P_LD_SHP, 20, MMOD(1, PS_ENV2, PD_E(4), 30),
          P_E2ATK, 40, P_E2SUS, 110)},
    {"COLMENA", {112, 70, 60, 20, 20, 70, 64, 30}, {10, 64, 127, 90}, 0, 1 | TAG(PAD), FX(0, 0, 0, 45), PAT(5),
     MODS(P_HVTCH, 6, P_HVPAIR, 1, P_HVTIME, 9, P_HVHOLD, 1, P_LRATE, 30, P_LD_SHP, 30)},
    {"AULLIDO", {124, 118, 40, 0, 0, 100, 30, 90}, {0, 64, 127, 30}, 0, 1 | TAG(LEAD), FX(10, 0, 30, 20), PAT(4),
     MODS(P_HVTCH, 3, P_HVPAIR, 6, P_HVTIME, 7, MMOD(1, PS_MODW, PD_E(1), 30), P_GLIDE, 12)},
    {"TANPURA", {108, 14, 20, 10, 0, 90, 8, 20}, {8, 64, 127, 80}, 0, 1 | TAG(PAD), FX(0, 0, 0, 40), PAT(5),
     MODS(P_HVTCH, 5, P_HVTIME, 10, P_HVHOLD, 1, P_LRATE, 8, P_LD_FLT, 10)},
    {"ABISMO", {115, 30, 90, 0, 40, 22, 40, 60}, {70, 64, 127, 100}, 0, 1 | TAG(PAD), FX(0, 0, 0, 50), PAT(8),
     MODS(P_HVTCH, 7, P_HVPAIR, 7, P_HVTIME, 6, P_HVHOLD, 1, P_LRATE, 6, P_LD_FLT, 20, MMOD(1, PS_ENV2, PD_E(4), 40),
          P_E2ATK, 110, P_E2SUS, 110)},
    {"PLACA", {90, 40, 40, 90, 0, 120, 90, 50}, {0, 64, 127, 70}, 0, 1 | TAG(FX), FX(0, 0, 10, 35), PAT(3),
     MODS(P_HVTCH, 1, P_HVPAIR, 6, P_HVTIME, 5, P_ED_FLT, 30)},
    {"SITAR", {75, 6, 20, 4, 0, 110, 6, 70}, {0, 64, 127, 50}, 0, 1 | TAG(PLUCK), FX(0, 0, 15, 30), PAT(3),
     MODS(P_HVPAIR, 3, P_HVTIME, 8)},
    {"LLUVIA", {85, 20, 80, 10, 0, 100, 50, 0}, {20, 64, 127, 90}, 0, 1 | TAG(FX), FX(0, 0, 0, 45), PAT(5),
     MODS(P_HVTCH, 6, P_HVPAIR, 5, P_HVTIME, 11, P_HVHOLD, 1, P_LRATE, 10, P_LD_FLT, 15)},
};
static const double HV_OLD_RMS[12] = {0.1126, 0.0697, 0.0405, 0.0258, 0.0459, 0.0745, 0.1788, 0.0981, 0.0588, 0.0517, 0.0391, 0.0875};
static void old_apply(track_t *t, const preset_t *pr)   /* (as a project of then held it: its values, unconverted) */
{
    uint32_t i;
    static const uint8_t FX_DEF[4] = {0, 24, 28, 36};
    for (i = 0; i < P_E0; i++) if (!param_kept(i)) t->p[i] = TP[i].def;
    for (i = 0; i < 8u; i++) t->p[P_E0 + i] = pr->e[i];
    t->p[P_ATK] = pr->env[0]; t->p[P_DEC] = pr->env[1]; t->p[P_SUS] = pr->env[2]; t->p[P_REL] = pr->env[3];
    t->p[P_VOICE] = PR_MONO(pr) ? V_LEGATO : V_POLY;
    for (i = 0; i < 4u; i++) t->p[P_DIST + i] = (int16_t)(pr->fx[i] ? pr->fx[i] - 1 : FX_DEF[i]);
    for (const int8_t *m = pr->mod; m && m[0] >= 0; m += 2) t->p[m[0]] = m[1];
}
/* the render hashes of the presets (C3 then E3 G3 struck, held 1 s, 2 s in all; HIVE_HASH=1 prints them) */
static const uint32_t HV_HASH[12] = {0xae23b0ce, 0x06ef044d, 0x846bbea1, 0x60c2f91b, 0 /* SIMPATIA: TRACK, silent alone */,
    0x3579ee1a, 0x408140e8, 0x699368a0, 0x6f189130, 0xc6fc7bee, 0x1865d466, 0x338928c9};

int main(void)
{
    const char *dir = getenv("HIVE_WAV_DIR");
    uint32_t pr, n = ENG_HIVE.npresets, k;
    static const uint8_t C3[1] = {48}, CH[3] = {48, 52, 55};
    ok(ENGINES[ENGI_HIVE] == &ENG_HIVE && eng_ok(ENGI_HIVE) && eng_idx(ENGI_HIVE) == ENGI_HIVE && n == 12u &&
       !strcmp(ENG_HIVE.name, "HIVE") && ENG_HIVE.poly == HV_NB, "HIVE is engine %u, selectable, %u presets, %u voices", ENGI_HIVE, n,
       ENG_HIVE.poly);
    {   /* its labels (E1..E8, the four lists by the source and the material), its pages alone, HOME's four */
        static const char *const L[8] = {"DECAY", "SPREAD", "GRAIN", "STIFF", "LENGTH", "BRIGHT", "PLACE", "BITE"};
        uint32_t good = 1, pages = 0;
        for (k = 0; k < 8u; k++) good &= !strcmp(ENG_HIVE.edit[k].label, L[k]);
        good &= ENG_HIVE.knob[0] == P_HVMAT && ENG_HIVE.knob[1] == P_E0 && ENG_HIVE.knob[2] == P_E5 && ENG_HIVE.knob[3] == P_E6;
        good &= !strcmp(ENG_HIVE.page_title[0], "BODY") && !strcmp(ENG_HIVE.page_title[1], "STRIKE");
        setup(ENGI_HIVE, 0);
        good &= !strcmp(track_desc(&trk[0], P_HVMAT)->label, "MATERIAL") && !strcmp(track_desc(&trk[0], P_HVSRC)->label, "SOURCE");
        good &= !strcmp(track_desc(&trk[0], P_HVSEL)->label, "FORMULA") && !strcmp(desc_nm(track_desc(&trk[0], P_HVSEL), 13), "B14");
        good &= !strcmp(track_desc(&trk[0], P_HVTUN)->label, "VAR") && !strcmp(track_desc(&trk[0], P_E2)->label, "GRAIN");
        trk[0].p[P_HVSRC] = HX_TRACKS;
        good &= !strcmp(track_desc(&trk[0], P_HVSEL)->label, "LISTEN") && !strcmp(desc_nm(track_desc(&trk[0], P_HVSEL), 1), "DRUMS");
        good &= !strcmp(track_desc(&trk[0], P_E2)->label, "LEVEL");
        trk[0].p[P_HVSRC] = HX_PAD;
        good &= !strcmp(track_desc(&trk[0], P_HVSEL)->label, "PAD") && !strcmp(desc_nm(track_desc(&trk[0], P_HVSEL), 1), "SNARE");
        good &= !strcmp(track_desc(&trk[0], P_E2)->label, "PITCH");
        trk[0].p[P_HVMAT] = HM_STRING;
        good &= !strcmp(track_desc(&trk[0], P_HVTUN)->label, "TUNE") && !strcmp(desc_nm(track_desc(&trk[0], P_HVTUN), 1), "UNI");
        good &= !strcmp(desc_nm(track_desc(&trk[0], P_HVMAT), HM_STRING), "STRNG") && !strcmp(desc_nm(track_desc(&trk[0], P_HVMAT), HM_BYTES), "BYTES");
        for (k = 0; k < HM_N; k++) good &= str_len(desc_nm(track_desc(&trk[0], P_HVMAT), (int32_t)k)) <= 5u;
        trk[0].engine = trk[0].eng_req;
        song.sel = 0;
        for (k = 0; k < NPAGES; k++)
            if (PAGES[k].fam == FAM_EDIT && page_visible(k) && (PAGES[k].scope == SC_ENGINE || PAGES[k].id[0] == P_E6 ||
                                                                 PAGES[k].id[0] == P_LRATE))
                pages |= PAGES[k].id[0] == P_HVMAT ? 1u : PAGES[k].id[0] == P_HVSRC ? 2u : PAGES[k].id[0] == P_E6 ? 4u :
                         PAGES[k].id[0] == P_LRATE ? 8u : 16u;
        ok(good && pages == 15u, "its knobs DECAY SPREAD GRAIN STIFF LENGTH BRIGHT PLACE BITE, MATERIAL SOURCE FORMULA / LISTEN / PAD, "
           "TUNE / VAR, GRAIN LEVEL / PITCH by the source; its pages BODY STRIKE TOUCH MOTION alone (%x)", pages);
    }
    for (pr = 0; pr < n; pr++) {                         /* every preset: sounds, bounded, no DC; its hash */
        const preset_t *p = &ENG_HIVE.presets[pr];
        double r0, pk, dc;
        uint32_t h;
        setup(ENGI_HIVE, pr);
        if (trk[0].p[P_HVSRC] == HX_PAD) { static gq_work_t w; uint32_t q; for (q = 0; q < 16u; q++) dw_poll_ws(&w); }
        if (trk[0].p[P_HVSRC] == HX_TRACKS) {            /* (TRACK: alone it is silent; the band below) */
            h = play_h(CH, 3, FS, ya, 2u * FS, 100);
            ok(finite_all(ya, 2u * FS) && peak(ya, 2u * FS) < 1e-4, "%-12s (TRACK) alone: silent, nothing heard", p->name);
            continue;
        }
        h = play_h(CH, 3, FS, ya, 2u * FS, 100);         /* (a chord: its hash; the part's limiter (fx.c part_limit) after) */
        pk = peak(ya, 2u * FS);
        r0 = rms(ya + FS / 20u, FS / 2u);
        dc = mean(ya, 2u * FS);
        setup(ENGI_HIVE, pr);
        if (trk[0].p[P_HVSRC] == HX_PAD) { static gq_work_t w; uint32_t q; for (q = 0; q < 16u; q++) dw_poll_ws(&w); }
        (void)play_h(C3, 1, FS, yb, 2u * FS, 127);      /* (a voice at its loudest: under full scale) */
        ok(finite_all(ya, 2u * FS) && pk < 1.6 && peak(yb, 2u * FS) < 0.99 && r0 > 0.004 && fabs(dc) < 0.004 &&
           (!HV_HASH[pr] || HV_HASH[pr] == h), "%-12s sounds: rms %.3f (%5.1f dB), peak %.3f (a voice at 127: %.3f), DC %+.4f, "
           "hash %08x", p->name, r0, 20 * log10(r0), pk, peak(yb, 2u * FS), dc, h);
        if (getenv("HIVE_HASH")) printf("hive: hash %s %08x\n", p->name, h);
        if (dir) {
            setup(ENGI_HIVE, pr);
            play(C3, 1, 3u * FS, ya, NS);
            wav_write(dir, p->name, ya, NS);
        }
    }
    {   /* a touch before its formula is compiled (a sound loaded and played at once): it waits a block for it, not lost */
        double a, b;
        setup(ENGI_HIVE, 0);
        play(C3, 1, FS / 2u, ya, FS / 2u);
        a = rms(ya, FS / 2u);
        setup(ENGI_HIVE, 0);
        lofi_prg_id[0] = 0;
        play(C3, 1, FS / 2u, ya, FS / 2u);
        b = rms(ya, FS / 2u);
        ok(a > 0.004 && fabs(20 * log10(b / a)) < 0.5, "a touch before its formula is compiled: played a block on "
           "(%.1f dB of the compiled one's)", 20 * log10(b / a));
    }
    {   /* the materials: in tune, DECAY's law, bounded at their loudest, a long tail to silence */
        static const uint8_t NN[4] = {36, 48, 60, 72};
        uint32_t m, q, bad = 0, badt = 0, badp = 0;
        double wc = 0, wt = 0, wp = 0;
        char b[300] = "", *e = b;
        for (m = 0; m < HM_STRING; m++) {
            for (q = 0; q < 4u; q++) {
                uint8_t N1[1] = {NN[q]};
                double f = 440.0 * pow(2.0, (NN[q] - 69) / 12.0), c;
                setup(ENGI_HIVE, pr_of("GAMELAN"));
                trk[0].p[P_HVMAT] = (int16_t)m; trk[0].p[P_E1] = 0; trk[0].p[P_E3] = 0; trk[0].p[P_E0] = 80;
                trk[0].p[P_E6] = 0; trk[0].p[P_E7] = 0; trk[0].p[P_M1SRC] = 0;
                play(N1, 1, NS, ya, 2u * FS);
                if (m == HM_BYTES) continue;             /* (BYTES: its modes the formula's, its first the note's) */
                c = 1200 * log2(f0_of(ya + FS / 4u, FS, f) / f);
                bad |= fabs(c) > 12;
                if (fabs(c) > wc) wc = fabs(c);
            }
            e += snprintf(e, sizeof b - (size_t)(e - b), " %s", PN_AT(N_HVMAT, m));
        }
        ok(!bad, "every material in tune C2 .. C5 (its fundamental within %.1f cents at worst):%s", wc, b);
        b[0] = 0; e = b;
        for (m = 0; m < HM_BYTES; m++) {                 /* DECAY's law: the fundamental's T60 */
            static const int DV[2] = {50, 75};
            for (q = 0; q < 2u; q++) {
                double nom = 0.03 * pow(2.0, DV[q] / 12.5 + HV_MP[m][0] / 16.0), t;
                uint8_t N1[1] = {48};
                setup(ENGI_HIVE, pr_of("GAMELAN"));
                trk[0].p[P_HVMAT] = (int16_t)m; trk[0].p[P_E0] = (int16_t)DV[q]; trk[0].p[P_E6] = 0; trk[0].p[P_E1] = 0;
                trk[0].p[P_M1SRC] = 0; trk[0].p[P_REL] = 127;
                play(N1, 1, NS, ya, (uint32_t)(fmin(nom * 2.5, 4.5) * FS) + FS / 4u);
                {   /* (the fundamental alone: a band around it) */
                    double fz = 440.0 * pow(2.0, (48 - 69) / 12.0), w = 2 * M_PI * fz / FS, r = 0.995, y1 = 0, y2 = 0;
                    uint32_t i, len = (uint32_t)(fmin(nom * 2.5, 4.5) * FS) + FS / 4u;
                    for (i = 0; i < len; i++) {
                        double y0 = ya[i] + 2 * r * cos(w) * y1 - r * r * y2;
                        y2 = y1; y1 = y0; yb[i] = y0 * (1 - r);
                    }
                    t = t60_of(yb, 0.05, fmin(nom * 2.0, 4.0));
                }
                badt |= t < (nom < 0.3 ? 0.5 : 0.7) * nom || t > 1.3 * nom;   /* (a short one: its strike in it) */
                if (fabs(t / nom - 1) > wt) wt = fabs(t / nom - 1);
                e += snprintf(e, sizeof b - (size_t)(e - b), " %s/%d %.2f(%.2f)", PN_AT(N_HVMAT, m), DV[q], t, nom);
            }
        }
        ok(!badt, "DECAY's law (T60 0.03 s x 2^(DECAY/12.5) x the material's), within %.0f %%:%s", wt * 100, b);
        for (m = 0; m < HM_N; m++) {                     /* at their loudest: every knob up, velocity 127, a chord, blown */
            uint32_t sel;
            for (sel = 0; sel < 2u; sel++) {
                static const uint8_t CH4[4] = {36, 43, 48, 55};
                setup(ENGI_HIVE, pr_of("GAMELAN"));
                trk[0].p[P_HVMAT] = (int16_t)m;
                for (k = 0; k < 8u; k++) trk[0].p[P_E0 + k] = 127;
                trk[0].p[P_E7] = sel ? 127 : 0; trk[0].p[P_HVSEL] = sel ? 5 : 14;
                trk[0].p[P_ATK] = 0; trk[0].p[P_SUS] = 127;
                (void)play_h(m == HM_STRING ? C3 : CH4, 1u, 2u * FS, ya, 3u * FS, 127);   /* (a voice: its own bound) */
                badp |= !finite_all(ya, 3u * FS) || peak(ya, 3u * FS) >= 0.99 || fabs(mean(ya, 3u * FS)) > 0.004;
                if (peak(ya, 3u * FS) > wp) wp = peak(ya, 3u * FS);
            }
        }
        ok(!badp, "every material at its loudest (every knob 127, velocity 127, blown, BITE 0 and 127): bounded (peak %.3f), "
           "no DC", wp);
        {   /* a long tail (DECAY 127: ~34 s): it keeps decaying, smooth (no step a block, no tone stuck, no DC) */
            static int32_t blk[CTL];
            uint32_t b, i;
            double l1, l2, dmax = 0, d2;
            setup(ENGI_HIVE, pr_of("CAMPANA"));
            trk[0].p[P_E0] = 127; trk[0].p[P_REL] = 127; trk[0].p[P_SUS] = 127;
            trk_note_on(&trk[0], 60, 100);
            for (b = 0; b < 20u * FS / CTL; b++) track_render(&trk[0], blk, CTL);
            for (i = 0; i < FS; i += CTL) { memset(blk, 0, sizeof blk); track_render(&trk[0], blk, CTL); for (k = 0; k < CTL; k++) ya[i + k] = blk[k] / 32768.0; }
            for (b = 0; b < 8u * FS / CTL; b++) track_render(&trk[0], blk, CTL);
            for (i = 0; i < FS; i += CTL) { memset(blk, 0, sizeof blk); track_render(&trk[0], blk, CTL); for (k = 0; k < CTL; k++) yb[i + k] = blk[k] / 32768.0; }
            l1 = rms(ya, FS); l2 = rms(yb, FS);
            for (i = 2; i < FS; i++) { d2 = fabs(yb[i] - 2 * yb[i - 1] + yb[i - 2]); if (d2 > dmax) dmax = d2; }
            ok(l1 > 1e-4 && l2 < l1 * 0.75 && l2 > 0 && fabs(mean(yb, FS)) < 1e-4 && dmax < 0.01,
               "a long tail (DECAY 127): still decaying 20 s on (%.1f dB in 9 s), smooth, no DC", 20 * log10(l2 / l1));
        }
    }
    {   /* the knobs: each moves the spectrum */
        static const uint8_t EK[7] = {5, 6, 3, 1, 2, 4, 7};
        static const int E0[7] = {20, 0, 0, 0, 30, 0, 0}, E1[7] = {127, 100, 127, 127, 110, 60, 127};
        for (k = 0; k < 7u; k++) {
            uint32_t base = k == 4u ? pr_of("VIDRIO") : pr_of("GAMELAN");
            double dev;
            setup(ENGI_HIVE, base); trk[0].p[P_M1SRC] = 0; trk[0].p[P_E0 + EK[k]] = (int16_t)E0[k];
            play(C3, 1, 2u * FS, ya, 2u * FS);
            setup(ENGI_HIVE, base); trk[0].p[P_M1SRC] = 0; trk[0].p[P_E0 + EK[k]] = (int16_t)E1[k];
            play(C3, 1, 2u * FS, yb, 2u * FS);
            dev = band_dev(ya + FS / 20u, yb + FS / 20u, FS);
            ok(dev > 3.0 && peak(yb, 2u * FS) < 0.99, "%-6s %3d -> %3d: the spectrum moved (a band %.0f dB)", ENG_HIVE.edit[EK[k]].label,
               E0[k], E1[k], dev);
        }
        {   /* VAR (BYTES: the instrument), MATERIAL */
            double dev;
            setup(ENGI_HIVE, pr_of("BYTES")); trk[0].p[P_HVTUN] = 0; play(C3, 1, 2u * FS, ya, 2u * FS);
            setup(ENGI_HIVE, pr_of("BYTES")); trk[0].p[P_HVTUN] = 6; play(C3, 1, 2u * FS, yb, 2u * FS);
            dev = band_dev(ya + FS / 20u, yb + FS / 20u, FS);
            ok(dev > 3.0, "VAR 0 -> 6 on BYTES: another instrument (a band %.0f dB)", dev);
        }
        for (k = 0; k < 3u; k++) {                       /* the matrix's LFO on SPREAD BRIGHT PLACE: smooth */
            static const uint8_t MK[3] = {1, 5, 6};
            static int32_t blk[CTL];
            double d2[2];
            uint32_t r, got, i;
            for (r = 0; r < 2u; r++) {
                track_t *t = &trk[0];
                double dm = 0;
                setup(ENGI_HIVE, pr_of("VIDRIO")); t->p[P_E0 + MK[k]] = 64; t->p[P_LD_SHP] = 0; t->p[P_M1SRC] = 0;
                if (r) { t->p[P_M1SRC] = PS_LFO; t->p[P_M1DST] = PD_E(MK[k]); t->p[P_M1AMT] = 60; t->p[P_LRATE] = 60; }
                trk_note_on(t, 48, 100);
                for (got = 0; got < 2u * FS; got += CTL) {
                    int mb = mod_begin(t);
                    memset(blk, 0, sizeof blk);
                    track_render(t, blk, CTL);
                    if (mb) mod_end(t);
                    for (i = 0; i < CTL; i++) ya[got + i] = blk[i] / 32768.0;
                }
                for (i = FS / 2u; i < 2u * FS; i++) {
                    double d = fabs(ya[i] - 2 * ya[i - 1] + ya[i - 2]);
                    if (d > dm) dm = d;
                }
                d2[r] = dm;
            }
            ok(d2[1] < 1.5 * d2[0] + 2e-3, "the matrix's LFO on %-6s: smooth (its roughest step %.4f, still %.4f)",
               ENG_HIVE.edit[MK[k]].label, d2[1], d2[0]);
        }
    }
    {   /* the sources: every formula struck sounds; each pad; TRACK hears the others, never itself, never a HIVE that hears */
        uint32_t f, bad = 0, q;
        static gq_work_t w;
        for (f = 0; f < 48u; f++) {
            setup(ENGI_HIVE, pr_of("GAMELAN")); trk[0].p[P_HVSEL] = (int16_t)f; trk[0].p[P_E4] = 60; trk[0].p[P_HVTUN] = 2;
            play(C3, 1, FS, ya, FS);
            bad |= rms(ya, FS) < 0.0005 || peak(ya, FS) >= 0.99;
        }
        ok(!bad, "MATH: every formula B01 .. B48 strikes the body (LENGTH 60)");
        bad = 0;
        for (q = 0; q < 16u; q++) dw_poll_ws(&w);
        for (f = 0; f < 8u; f++) {
            setup(ENGI_HIVE, pr_of("CHAPA")); trk[0].p[P_HVSEL] = (int16_t)f;
            play(C3, 1, FS, ya, FS);
            bad |= rms(ya, FS) < 0.0005 || peak(ya, FS) >= 0.99;
        }
        ok(!bad, "PAD: each of the kit's eight strikes the body");
        {   /* TRACK: the drums on T2, HIVE SIMPATIA on T1 holding a chord: the body sounds with them, not without */
            static int32_t vo[2 * CTL];
            double lv[3];
            uint32_t sc, b;
            for (sc = 0; sc < 3u; sc++) {
                ui_power_on();
                ui_rec_prefs |= PREF_SIX >> 8; rp_apply();
                for (k = 0; k < NTRK; k++) trk[k].p[P_MUTE] = 1;
                song.master_q12 = 4096;
                set_engine_of(&trk[0], ENGI_HIVE); apply_preset_to(&trk[0], pr_of("SIMPATIA")); trk[0].engine = trk[0].eng_req;
                set_engine_of(&trk[1], ENGI_DRUM); trk[1].engine = trk[1].eng_req;
                set_engine_of(&trk[2], ENGI_HIVE); apply_preset_to(&trk[2], pr_of("SIMPATIA")); trk[2].engine = trk[2].eng_req;
                for (q = 0; q < 16u; q++) dw_poll();
                for (b = 0; b < 64u; b++) mix_block(vo, CTL);   /* (the sounds' loads settled) */
                trk[0].p[P_MUTE] = 0; trk[1].p[P_MUTE] = sc == 1u; trk[2].p[P_MUTE] = 0;
                if (sc == 2u) trk[0].p[P_HVSEL] = 5;     /* (LISTEN T4: an empty part) */
                for (k = 0; k < 3u; k++) { trk_note_on(&trk[0], CH[k], 100); trk_note_on(&trk[2], CH[k] + 7u, 100); }
                lv[sc] = 0;
                for (b = 0; b < 3u * FS / CTL; b++) {
                    if (b % 100u == 0u) trk_note_on(&trk[1], 36, 120);
                    if (b % 100u == 50u) trk_note_on(&trk[1], 38, 110);
                    mix_block(vo, CTL);
                    if (b > FS / CTL) lv[sc] += hv_of(0)->lv[0] + hv_of(0)->lv[1];
                }
            }
            ok(lv[0] > 50.0 * (lv[1] + 1) && lv[0] > 50.0 * (lv[2] + 1), "TRACK: the drums sound in the strings (%.0f), none "
               "playing: silent (%.0f), LISTEN T4 (empty): silent (%.0f); never the other HIVE that listens", lv[0], lv[1], lv[2]);
            ok(!(hv_hears(0, 0) & 4u) && (hv_hears(0, 0) & 2u) && hv_hears(0, 3) == 2u && !(hv_hears(0, 0) & 1u),
               "TRACK hears ALL but itself and a HIVE that hears (no loop), LISTEN T2 that one alone");
        }
    }
    {   /* before: each old factory preset converted renders (STRNG, its TUNE), near its old level, bounded */
        uint32_t i, mp = 0;
        for (pr = 0; pr < NELEM(HV_OLD); pr++) {
            static int32_t blk[CTL];
            uint32_t got = 0;
            double r0, pk, dc;
            track_t *t = &trk[0];
            int16_t tune;
            setup(ENGI_HIVE, 0);
            old_apply(t, &HV_OLD[pr]);
            tune = t->p[P_HVPAIR];
            (void)hv_convert(t->p, 0xFFu);
            t->p[P_DIST] = t->p[P_CHOR] = t->p[P_DLY] = t->p[P_REV] = 0;
            trk_note_on(t, 48, 100);
            while (got < 4u * FS) {
                int mb;
                if (got == 2u * FS) trk_note_off(t, 48);
                mb = mod_begin(t); memset(blk, 0, sizeof blk); track_render(t, blk, CTL); if (mb) mod_end(t);
                for (i = 0; i < CTL; i++) ya[got++] = blk[i] / 32768.0;
            }
            pk = peak(ya, 4u * FS); r0 = rms(ya + FS / 10u, FS * 19u / 10u); dc = mean(ya + FS / 10u, FS * 19u / 10u);
            ok(t->p[P_HVMAT] == HM_STRING && t->p[P_HVTUN] == tune && t->p[P_HVSRC] == HX_MATH && finite_all(ya, 4u * FS) &&
               pk < 0.99 && r0 > 0.002 && fabs(dc) < 0.004 && fabs(20 * log10(r0 / HV_OLD_RMS[pr])) < 10.0,
               "before: %-12s -> STRNG %s, B%02d GRAIN %3d LENGTH %3d%s: rms %.3f (%+5.1f dB of then), peak %.3f", HV_OLD[pr].name,
               PN_AT(N_HVPAIR, t->p[P_HVTUN]), t->p[P_HVSEL] + 1, t->p[P_E2], t->p[P_E4], t->p[P_VOICE] == V_DRONE ? " DRONE" : "",
               r0, 20 * log10(r0 / HV_OLD_RMS[pr]), pk);
            if (dir) {
                char nm[40];
                snprintf(nm, sizeof nm, "old_%s", HV_OLD[pr].name);
                wav_write(dir, nm, ya, 4u * FS);
            }
            mp |= HV_OLDPR[pr] >= n;
        }
        ok(!mp, "before: each old preset's name the nearest new one's");
    }
    {   /* a project of before (no 'H' 'C') converted as it loads; today's kept; a user sound the same */
        static project_store_t st;
        uint32_t i, sum, z;
        int16_t *p;
        ui_power_on();
        set_engine_of(&trk[1], ENGI_HIVE);
        trk[1].engine = trk[1].eng_req;
        p = trk[1].p;
        p[P_E0] = 104; p[P_E1] = 60; p[P_E2] = 70; p[P_E3] = 30; p[P_E4] = 0; p[P_E5] = 64; p[P_E6] = 50; p[P_E7] = 100;
        p[P_HVSEL] = 4; p[P_HVMAT] = 1; p[P_HVTUN] = 3; p[P_HVSRC] = 1;
        project_capture(&proj_scratch);
        z = proj_pack(&st, &proj_scratch);
        for (i = PROJC_PFX_OFF - 1u; i > 68u && !st.raw[i]; i--) {}   /* (today's last block: 'H' 'C') */
        z = z && st.raw[i - 1u] == 'H' && st.raw[i] == 'C';
        ui_power_on();
        z = z && proj_import(&proj_scratch, &st, sizeof st) && project_restore_runtime(&proj_scratch) == 0;
        ok(z && p[P_E0] == 104 && p[P_E1] == 60 && p[P_E2] == 70 && p[P_E7] == 100 && p[P_HVSEL] == 4 && p[P_HVMAT] == 1 &&
           p[P_HVTUN] == 3 && p[P_HVSRC] == 1, "a project of today ('H' 'C' its last block): HIVE's knobs as they were");
        st.raw[i - 1u] = st.raw[i] = 0;                  /* (v1.4.3's: no 'H' 'C') */
        sum = proj_hash(st.raw, PROJ_STORE_SIZE - 4u); memcpy(st.raw + PROJ_STORE_SIZE - 4u, &sum, 4);
        ui_power_on();
        z = proj_import(&proj_scratch, &st, sizeof st) && project_restore_runtime(&proj_scratch) == 0;
        ok(z && p[P_HVMAT] == HM_STRING && p[P_HVTUN] == 1 && p[P_HVSRC] == HX_MATH && p[P_HVSEL] == HV_CV[4][0] &&
           p[P_E0] == 104 && p[P_E1] == 60 && p[P_E7] == 100 && p[P_VOICE] == V_DRONE && p[P_DLY] >= 26,
           "a project of v1.4.3 (no 'H' 'C'): its HIVE part the strings (STRNG, TUNE UNI, FELT's formula, HOLD: DRONE, "
           "BLOOM: the delay's send %d)", p[P_DLY]);
        {   /* a user sound of before (no UP_HC_MARK): converted; today's stored with it, kept */
            up_rec_t r;
            memset(&r, 0, sizeof r);
            r.used = UP_USED; r.ver = UP_VER; r.engine = ENGI_HIVE; r.np = P_COUNT;
            memcpy(r.name, "OLD HIVE", 8);
            for (i = 0; i < P_COUNT; i++) up_set_value(&r, i, param_store_def(ENGI_HIVE, i));
            r.packed[UP_FM_AT] = UP_V04_MARK; r.packed[UP_VEL_AT] = UP_VEL_MARK; r.packed[UP_DT_AT] = UP_DT_MARK;
            r.packed[UP_WEST_AT] = UP_WEST_MARK; r.packed[UP_FB_AT] = UP_FB_MARK; r.packed[UP_HV_AT] = UP_HV_MARK;
            up_set_value(&r, P_E1, 80); up_set_value(&r, P_E7, 50); up_set_value(&r, P_HVTCH, 2); up_set_value(&r, P_HVPAIR, 6);
            *up_rec(5) = r;
            song.sel = 2;
            z = up_load(5) == 0 && trk[2].p[P_E1] == 80 && trk[2].p[P_E7] == 50 && trk[2].p[P_HVMAT] == HM_STRING &&
                trk[2].p[P_HVTUN] == 6 && trk[2].p[P_HVSEL] == HV_CV[2][0];
            trk[2].p[P_HVMAT] = HM_GLASS; trk[2].p[P_HVSEL] = 9;
            song.sel = 2;
            i = (uint32_t)up_store(7, "NEW HIVE");       /* (0, or 3: kept, its write to come) */
            z = z && (i == 0u || i == 3u) && up_rec(7)->packed[UP_HC_AT] == UP_HC_MARK;
            song.sel = 3;
            z = z && up_load(7) == 0 && trk[3].p[P_HVMAT] == HM_GLASS && trk[3].p[P_HVSEL] == 9;
            ok(z, "a user sound of before (no UP_HC_MARK): converted (STRNG, TUNE TRI, KNOCK's formula); today's stored with "
               "UP_HC_MARK, loaded as it was");
        }
    }
    {   /* the rows back to their owners: the voice ended, the engine changed */
        static int32_t blk[CTL];
        uint32_t dirty = 0, b;
        const uint8_t *kd = (const uint8_t *)drum_kit[0];
        setup(ENGI_HIVE, pr_of("MARIMBA"));
        trk[0].p[P_REL] = 0;
        play(C3, 1, FS / 4u, ya, FS);
        for (b = 0; b < 4u * FS / CTL; b++) track_render(&trk[0], blk, CTL);
        for (k = 0; k < sizeof drum_kit[0]; k++) dirty |= kd[k];
        for (k = 0; k < COMB_LEN; k++) dirty |= (uint16_t)comb_buf[0][k];
        ok(!dirty && !trk[0].v[0].active, "the voice ended: the kit row and the COMB line cleared");
        setup(ENGI_HIVE, pr_of("ARCO"));
        trk_note_on(&trk[0], 48, 100);
        for (b = 0; b < 100u; b++) { events_block(CTL); track_render(&trk[0], blk, CTL); }
        trk[0].eng_req = ENGI_DRUM;
        for (b = 0; b < 40u; b++) { events_block(CTL); track_render(&trk[0], blk, CTL); }
        dirty = 0;
        for (k = 0; k < sizeof drum_kit[0]; k++) dirty |= kd[k] && k >= 4u;
        for (k = 0; k < COMB_LEN; k++) dirty |= (uint16_t)comb_buf[0][k];
        ok(trk[0].engine == ENGI_DRUM && !dirty, "HIVE -> DRUM with the drone on: the rows clear when it switched");
        {   /* MATERIAL changed while it sounds: the line's other use, from rest, bounded */
            setup(ENGI_HIVE, pr_of("GAMELAN"));
            trk_note_on(&trk[0], 48, 100);
            for (b = 0; b < 50u; b++) track_render(&trk[0], blk, CTL);
            trk[0].p[P_HVMAT] = HM_STRING;
            for (b = 0; b < 100u; b++) { memset(blk, 0, sizeof blk); track_render(&trk[0], blk, CTL); for (k = 0; k < CTL; k++) dirty |= blk[k] > 32000 || blk[k] < -32000; }
            trk[0].p[P_HVMAT] = HM_BELL;
            for (b = 0; b < 100u; b++) { memset(blk, 0, sizeof blk); track_render(&trk[0], blk, CTL); for (k = 0; k < CTL; k++) dirty |= blk[k] > 32000 || blk[k] < -32000; }
            ok(!dirty, "MATERIAL BAR -> STRNG -> BELL while it sounds: bounded");
        }
    }
    {   /* the budget: no RAM of its own; the CPU of a block */
        double h1 = cpu_us(ENGI_HIVE, pr_of("VIDRIO"), 36), h2 = cpu_us(ENGI_HIVE, pr_of("ARCO"), 36), h3 = cpu_us(ENGI_HIVE, pr_of("GAMELAN"), 36);
        double w2 = cpu_us(ENGI_WAVE, 2, 48);
        ok(sizeof(hv_st_t) <= sizeof drum_kit[0] && HV_NB * sizeof(hv_bd_t) <= sizeof comb_buf[0],
           "its state %u B in the kit row (%u), its %u bodies %u B in the COMB line (%u): no RAM of its own",
           (unsigned)sizeof(hv_st_t), (unsigned)sizeof drum_kit[0], HV_NB, (unsigned)(HV_NB * sizeof(hv_bd_t)), (unsigned)sizeof comb_buf[0]);
        printf("hive: host CPU a block of %u, one key: VIDRIO C2 (blown) %.2f us, ARCO C2 (strings) %.2f us, GAMELAN C2 %.2f us; "
               "WAVE SAW PAD %.2f us\n", CTL, h1, h2, h3, w2);
        ok(fmax(fmax(h1, h2), h3) < 2.0 * w2, "HIVE's block no dearer than WAVE SAW PAD's on the host, within the timing's "
           "noise (%.2f / %.2f us)", fmax(fmax(h1, h2), h3), w2);
    }
    printf(fails ? "hive: %d FAILED\n" : "hive: all ok\n", fails);
    return fails != 0;
}
