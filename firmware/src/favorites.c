/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
 * Portions Copyright (C) 2026 Juan Ignacio Antonucci (Juan Jiant) */
#define FELUCCA_FAVORITES 1
/* Stable engine/preset references; fixed capacity independent of optional engines. */
typedef struct {
    uint8_t factory[16][32]; /* engine 0..15, preset 0..255 */
    uint32_t user, filter;
    uint8_t form[32]; /* appended after the legacy PER4 fields */
} favorites_t;
static favorites_t favorites;
/* (0.9.9-snd5) the stars of GRAIN's and SLICE's numbers (retired) cleared once: they are STRING's and ADD's now (ui.c
 * prefs_update: the settings' revision 3) */
static void settings_save(void);
/* (v1.7.0) ALIEN's radio EPOCH (alien_smp.c: each RADIO ON its songs new): favorites.form's last 4 bytes (FORM's
 * stars, retired with it: no FORM preset past 223 was ever starred), saved with the settings */
static uint32_t xa_epoch(void) { uint32_t e; memcpy(&e, &favorites.form[28], 4); return e; }
static void xa_epoch_up(uint32_t save)
{
    uint32_t e = xa_epoch() + 1u;
    memcpy(&favorites.form[28], &e, 4);
    if (save) settings_save();
}
static __attribute__((noinline)) void fav_rows_new(void)
{
    memset(favorites.factory[8], 0, sizeof favorites.factory[8]);           /* (core.h ENGI_STRING) */
    memset(favorites.factory[13], 0, sizeof favorites.factory[13]);         /* (core.h ENGI_ADD) */
    favorites.factory[15][25] = 3u;                    /* (prefs_rev) */
    settings_save();
}
/* (BYTE 0.17) HIVE's stars in ANIMAL's retired row (its number plays as MATH; cleared once: ui.c prefs_update 6; no
 * byte more saved) */
#define FAV_ROW(e) ((e) == ENGI_HIVE ? ENGI_ANIMAL : (e) == ENGI_RADIO ? ENGI_FM6 : (e) == ENGI_ALIEN ? ENGI_WEST : (e))   /* (v1.2b2:
                                                         * DRUM-F's in WHEEL's retired row: ui.c prefs_update 8) */   /* (BYTE 0.17: FUNC's in FM6's
                                                         * retired row: ui.c prefs_update 7) */
static int favorite_has(uint32_t engine, uint32_t preset)
{
    if (engine == NENGINES)
        return preset < UP_SLOTS && ((favorites.user >> preset) & 1u);
    if(engine==ENGI_FORM)return preset<256u&&((favorites.form[preset/8u]>>(preset%8u))&1u);
    engine = FAV_ROW(engine);
    return engine < NENGINES && engine < 16u && preset < 256u &&
        ((favorites.factory[engine][preset / 8u] >> (preset % 8u)) & 1u);
}
static int favorite_set(uint32_t engine, uint32_t preset, int on)
{
    if (engine > NENGINES || (engine == NENGINES ? preset >= UP_SLOTS : engine >= NENGINES || preset >= 256u))
        return 0;
    if (favorite_has(engine, preset) == !!on) return 0;
    if (engine == NENGINES) {
        if (on) favorites.user |= 1u << preset;
        else favorites.user &= ~(1u << preset);
    } else {
        uint8_t *b = engine==ENGI_FORM?&favorites.form[preset/8u]:&favorites.factory[FAV_ROW(engine)][preset / 8u];
        if (on) *b |= (uint8_t)(1u << (preset % 8u));
        else *b &= (uint8_t)~(1u << (preset % 8u));
    }
    return 1;
}
