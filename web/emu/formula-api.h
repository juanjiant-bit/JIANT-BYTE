/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Juan Ignacio Antonucci (Juan Jiant) */
/* (func panel) The emulator page's FUNC panel (web/emu/func-ui.js): which parts play a formula and which, a formula
 * checked, made and applied, with the firmware's own compiler (fvm.c), its generator (fvm_gen.c: MATH USER's) and its
 * recipes (FUNC's FORMs). The emulator's only: included at the end of felucca_web.c; nothing of the firmware changes
 * for this file. Every text goes through web_func_buffer() (256 bytes, ASCII, 0-ended).
 *   web_formula(t)        part t's formula as it plays: int32[8] { engine byte, kind (0 none, 1 FUNC, 2 MATH BYTE (its
 *                         bank), 3 MATH FLOAT (its bank), 4 MATH USER (its own text), 5 WAVE (its table's formula)),
 *                         float (0 an INT bytebeat, 1 a FIX floatbeat), FUNC's RUN (0 NOTE, 1 PLAY, 2 FREE; -1 not FUNC),
 *                         FUNC's FORM (0 CUSTOM), the bank's formula (MATH BYTE / FLOAT: 0..47; -1), the longest text a
 *                         write takes (FUNC 255, MATH 63), the text's length }; the text in web_formula_text()
 *   web_fvm_check()       the buffer compiled, nothing applied: int32[6] { rc (fvm.c FE_*: 0 ok), the error's place,
 *                         float, a func{} program, its states, the text's length }
 *   web_math_apply(t)     the buffer as part t's own MATH formula (MATH, WAVE USER; up to 63 characters; a func{} goes to
 *                         web_func_apply): 0 done, else FE_* (web_func_error_pos the place); FE_STATE: more than two states
 *   web_math_bank(t, f, i) part t to MATH BYTE (f 0) or MATH FLOAT (f 1), the bank's formula i (0..47), VAR 0: 0 done
 *   web_fvm_invent(s, b)  MATH USER's own generator (fvm_gen.c fvm_invent, as a part with no text makes one): seed s, CAOS
 *                         band b (0..2: 20 64 106) into the buffer; its length
 *   web_fvm_move(s, v)    the buffer moved as USER's VAR moves it (fvm_move: v 1..63 a mutation, 64..127 crossed with a
 *                         bank formula); 1 moved, 0 kept (no move found that plays)
 *   web_fvm_bank(f, i)    BYTE's (f 0) or FLOAT's (f 1) bank formula i (0..47) into the buffer; its length
 *   web_func_form(f)      FUNC's FORM f (1 SONG .. the last before BANK) into the buffer: its length (0 none); its name in
 *                         web_formula_text() */
#ifndef JIANT_FORMULA_API
#define JIANT_FORMULA_API 1
static char web_fx_text[256];
EXPORT const char *web_formula_text(void) { return web_fx_text; }
static uint32_t web_fx_put(char *d, const char *s)
{
    uint32_t n = 0;
    for (; s && s[n] && n < 255u; n++) d[n] = s[n];
    d[n] = 0;
    return n;
}
EXPORT int32_t *web_formula(uint32_t track)
{
    static int32_t o[8];
    track_t *t = &trk[track % NTRK];
    uint32_t fix = 0, tr = track % NTRK;
    const char *s = 0;
    memset(o, 0, sizeof o);
    o[0] = t->eng_req; o[3] = -1; o[5] = -1;
    if ((s = ub_text(t, &fix)) != 0) {                  /* (v1.4a1: FUNC retired) */
        o[2] = (int32_t)fix;
        if (trk_engp(t) == &ENG_WAVE) o[1] = 5;
        else if (t->p[P_E1] >= RW_USER) { o[1] = 4; o[6] = 63; }
        else { o[1] = t->p[P_E1] == RW_FLOAT ? 3 : 2; o[5] = (int32_t)(((uint32_t)t->p[P_E2] >> 2) % FVM_NBYTE); o[6] = 63; }
    }
    o[7] = (int32_t)web_fx_put(web_fx_text, s);
    return o;
}
EXPORT int32_t *web_fvm_check(void)
{
    static int32_t o[6];
    gq_work_t *w = proj_ws();
    fvm_err_t e = {0, 0};
    uint32_t n;
    web_func_text[255] = 0;
    n = str_len(web_func_text);
    o[0] = (int32_t)fvm_compile(&w->cc, FVM_FULL(&w->pg), web_func_text, n, &e);
    o[1] = e.pos;
    o[2] = !o[0] && w->pg.p.ty == FT_FIX;
    o[3] = 0;                                           /* (v1.4a1: no FUNC program compiles) */
    o[4] = o[0] ? 0 : w->pg.p.nstate;
    o[5] = (int32_t)n;
    return o;
}
EXPORT uint32_t web_math_apply(uint32_t track)
{
    gq_work_t *w = proj_ws();
    fvm_err_t e = {0, 0};
    track_t *t;
    uint32_t rc, n;
    if (track >= NTRK) return FE_ARGS;
    web_func_text[255] = 0;
    n = str_len(web_func_text);
    if (n > 63u) { web_func_pos = 63; return FE_LONG; }
    if (math_is_func(web_func_text)) { web_func_pos = 0; return FE_SYNTAX; }
    rc = fvm_compile(&w->cc, FVM_FULL(&w->pg), web_func_text, n, &e);
    if (!rc && w->pg.p.nstate > LOFI_NSTATE) { rc = FE_STATE; e.pos = 0; }
    web_func_pos = e.pos;
    if (rc) return rc;
    t = &trk[track];
    song.sel = (uint8_t)track;
    if (!ENG_IS_MATH(trk_engp(t)) || func_on(t)) set_engine_of(t, ENGI_LOFI);
    t->p[P_E1] = RW_USER; t->p[P_E3] = 0;              /* (its own text, no VAR moving it) */
    lyr_set(track, web_func_text); math_hash[track] = 0; math_poll(); ui.force = 1;
    return 0;
}
/* part t to MATH BYTE (f 0) or MATH FLOAT (f 1), the bank's formula i (0..47) as it is (ALGO 4 i, VAR 0): what the
 * panel's BYTE / FLOAT tabs make, played in their own mode (a bank text can be longer than USER's 63) */
EXPORT uint32_t web_math_bank(uint32_t track, uint32_t flt, uint32_t i)
{
    track_t *t;
    if (track >= NTRK || i >= FVM_NBYTE) return FE_ARGS;
    t = &trk[track];
    song.sel = (uint8_t)track;
    if (!ENG_IS_MATH(trk_engp(t)) || func_on(t) || t->p[P_E1] == RW_FUNC) set_engine_of(t, ENGI_LOFI);
    t->p[P_E1] = flt ? RW_FLOAT : RW_BYTE; t->p[P_E2] = (int16_t)(4u * i); t->p[P_E3] = 0;
    math_hash[track] = 0; math_poll(); ui.force = 1;
    return 0;
}
EXPORT uint32_t web_fvm_invent(uint32_t seed, uint32_t band)
{
    static const uint8_t BAND_C[3] = {20, 64, 106};
    memset(web_func_text, 0, sizeof web_func_text);
    fvm_invent(proj_ws(), web_func_text, seed, BAND_C[band % 3u]);
    return str_len(web_func_text);
}
EXPORT uint32_t web_fvm_move(uint32_t seed, uint32_t v)
{
    web_func_text[63] = 0;
    return fvm_move(proj_ws(), web_func_text, seed, v & 127u);
}
EXPORT uint32_t web_fvm_bank(uint32_t flt, uint32_t i) { return web_fx_put(web_func_text, fvm_bank(flt != 0, i % FVM_NBYTE)); }
EXPORT uint32_t web_func_form(uint32_t f)
{
    (void)f;                                            /* (v1.4a1: FUNC's recipes retired) */
    web_fx_text[0] = 0;
    return web_func_text[0] = 0, 0u;
}
/* (generator, func-ui.js) what WAVE and DRUM-W take instead of a text: their knobs and the kit's pads, with the
 * firmware's own state (no copy of it in the page)
 *   web_p_e0()               P_E0's id (the engine's eight knobs are P_E0 .. P_E0 + 7)
 *   web_trk_param(t, id, v, set)  part t's parameter id (a P_*; ID_FM0 + 0 .. 9 too: FUNC's MOTION, RATE, LAYER B;
 *                            + 9 SPEED, FUNC's and MATH's): set 1 writes v (clamped to the parameter's range, as TRACK_PARAM does);
 *                            its value after
 *   web_trk_engine(t, e)     part t to engine e (ENGI_*: WAVE 13, DRUM-W 10, MATH 3, FUNC 18) when it plays another, as
 *                            the device's ENGINE does (its preset 0); e < 0 only asks. The engine asked for
 *   web_bpm(v)               the tempo (G_BPM) set to v (40 .. 240), v 0 only asks; the tempo
 *   web_dw_pad(pad, op)      DRUM-W's pad (0 KICK .. 7 BELL) in int32[32]: [0..19] its dw_lane_t (A B POS BPOS STRUCT
 *                            RATIO AMOUNT, ENV ATK DEC AMT DEST, LFO RATE SHAPE DEPTH DEST, VEL, NOISE TICK TLEV GAIN),
 *                            [20] its DRUM-X mode (the noise filter: bits 2..3), [21..25] patch A (PITCH PMOD DECAY NOISE
 *                            COLOR), [26..30] patch B. op 0 reads, 1 writes the array into the kit (in range: dw_sane),
 *                            2 reads the factory's dw_lane_t (DW_DEF) with the kit's patches. The kit is the music's
 *                            one: every DRUM-W part plays it */
EXPORT uint32_t web_p_e0(void) { return P_E0; }
EXPORT int32_t web_trk_param(uint32_t track, uint32_t id, int32_t v, uint32_t set)
{
    track_t *t = &trk[track % NTRK];
    if (id - ID_FM0 < 10u) {                            /* (v1.1b12 speed) a part's MOTION RATE LAYER B (FUNC's) and SPEED (FUNC's, MATH's: fp_kp) */
        int16_t *vp = &fp_kp[track % NTRK][FK_SPEED];
        const param_desc_t *d = &MATH_SPEED;           /* (v1.4a1: SPEED alone, FUNC's views retired) */
        if (id != ID_FM0 + 9u) return 0;
        if (set) { *vp = (int16_t)clamp(v, d->min, d->max); ui.force = 1; }
        return *vp;
    }
    if (id >= P_COUNT) return 0;
    if (set) {
        const param_desc_t *d = id >= P_E0 ? &trk_engp(t)->edit[id - P_E0] : track_desc(t, id);   /* (v1.1b12: the
                                                         * part's own range, a bipolar one too) */
        t->p[id] = (int16_t)clamp(v, d->min, d->max);
        ui.force = 1;
    }
    return t->p[id];
}
EXPORT uint32_t web_trk_engine(uint32_t track, int32_t e)
{
    track_t *t = &trk[track % NTRK];
    if (e >= 0 && (uint32_t)e < NENGINES && t->eng_req != (uint8_t)e) {
        song.sel = (uint8_t)(track % NTRK);
        set_engine_of(t, (uint32_t)e);
        ui.force = 1;
    }
    return t->eng_req;
}
EXPORT int32_t web_g_param(uint32_t id, int32_t v, uint32_t set)   /* (a song's global G_*: set 1 writes v, clamped) */
{
    if (id >= G_COUNT) return 0;
    if (set) { song.g[id] = (int16_t)clamp(v, GP[id].min, GP[id].max); ui.force = 1; }
    return song.g[id];
}
EXPORT uint32_t web_g_id(uint32_t k) { static const uint8_t ID[] = {G_CLIP, G_DUCK, G_DREL, P_GAIN}; return k < sizeof ID ? ID[k] : 0; }
EXPORT uint32_t web_bpm(uint32_t v)
{
    if (v) song.g[G_BPM] = (int16_t)clamp((int32_t)v, 40, 240);
    return (uint32_t)song.g[G_BPM];
}
EXPORT int32_t *web_dw_pad(uint32_t pad, uint32_t op)
{
    static int32_t o[32];
    dw_lane_t *D = &dw_kit[pad & 7u];
    dx_lane_t *L = &dx_kit[pad & 7u];
    uint32_t k;
    if (op == 1u) {
        uint8_t *u = (uint8_t *)D;
        for (k = 0; k < sizeof *D && k < 20u; k++) u[k] = (uint8_t)clamp(o[k], 0, 127);
        dw_sane(D);
        L->mode = (uint8_t)((L->mode & ~0x0Cu) | ((uint32_t)clamp(o[20] >> 2 & 3, 0, 2) << 2));
        for (k = 0; k < DXP_N; k++) { L->a[k] = (uint8_t)clamp(o[21 + k], 0, 127); L->b[k] = (uint8_t)clamp(o[26 + k], 0, 127); }
        ui.force = 1;
    }
    {
        const uint8_t *u = (const uint8_t *)(op == 2u ? &DW_DEF[pad & 7u] : D);
        for (k = 0; k < 20u; k++) o[k] = k < sizeof *D ? u[k] : 0;
    }
    o[20] = L->mode;
    for (k = 0; k < DXP_N; k++) { o[21 + k] = L->a[k]; o[26 + k] = L->b[k]; }
    o[31] = 0;
    return o;
}
#endif
