/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Juan Ignacio Antonucci (Juan Jiant) */
/* (v1.6.0, the owner: "radio B: muchisimo mejor") ALIEN, engine 18: the RADIO. One dial, 256 stations: eight styles
 * (AMBIENT DUB TECHNO DEEP HOUSE TECHNO GABBER BREAKCORE IDM HIP HOP, a ring: neighbours related) of 32 stations each
 * (a station: its style and a seed). The radio does not play voices of its own: tuned to a station it COMPOSES (alien_comp.c,
 * GEN's song knowledge) and WRITES the other tracks (sounds, four sections of four bars: intro, groove, break, drop;
 * the song's rows over them), and the system's engines (DRUM-W, WAVE, MATH, HIVE) play it. What plays is exactly what
 * is written: KEEP keeps it (the project as it is now), RADIO OFF goes back to the project as it was before the radio.
 *
 * Tuning (the DIAL turned, the main loop's): the music stops, the band's static on the ALIEN part, UNDO's mark (the
 * project before the radio: once), the station written once the dial rests (~7 .. 10 ms), then played from its first
 * row (its downbeat whole) as the static goes. The keys (the selected ALIEN part's): the 16 whites its CAPTURES (4 B
 * each: style, seed, the row it was taken on, the composer's version): an empty white tapped captures the station
 * playing where it is, a white with one plays it (written again, from its row); OCT+ held + a white records into it,
 * OCT- held (or SHIFT) + a white erases it. The blacks: SEEK< SEEK> (the style before / after on the ring), STATIC
 * (held: the band's noise over the station), NEXT (the station after, its style's), KEEP, UNDO (GLO + G4's), SHIFT;
 * SHIFT + NEXT RADIO ON / OFF. Here: the part's state, the keys, the captures and the static (the audio's); the
 * composer and the radio's main-loop work: alien_comp.c (al_main, through al_main_f: a build of the sound alone has none) */

#define AL_VER 1u                                       /* the composer's version (a capture's high nibble) */
#define AL_NCAP 16u
#define AL_NSTY 8u
#define AL_NST 32u                                      /* stations a style (the dial: 8 x 32) */
typedef struct { uint8_t sty, seed, row, ver; } al_cap_t;   /* a capture, 4 B (project 'A' 'L' 0x83) */
_Static_assert(sizeof(al_cap_t) == 4u, "a capture is 4 B");
_Static_assert(AL_NCAP * sizeof(al_cap_t) <= sizeof comb_buf[0], "the captures in the part's COMB line");
static struct {                                         /* the radio (main loop's but where said) */
    uint8_t on, tr, sty, seed;                          /* on: a station written and playing; tr: its ALIEN part */
    uint8_t mk, ug, dr, pend;                           /* mk: UNDO's mark the radio's (ug: undo_gen then); dr: the song
                                                         * was a draft before; pend: a station to write (1), to play (2) */
    uint8_t ini, row, go, rsv;                          /* ini: bit tr, part tr seen ALIEN; row: the row to play from;
                                                         * go: main-loop passes left before it plays (its formulas, its
                                                         * tables made: never in the audio) */
    volatile uint8_t evn, shift, stat, rsv2;           /* the keys' (audio): events waiting, SHIFT, STATIC held */
    volatile uint8_t ev[4];
    int16_t dial[NTRK];                                 /* each ALIEN part's DIAL as last seen */
    uint32_t t0;                                        /* fm1_ms the dial last moved */
    uint8_t root, scale, bpm, nrow;                     /* the station's key, mode, tempo, rows (the panel's) */
} al;
static struct { int32_t lvl, lp, wph, nz; volatile uint8_t want, note, rsv[2]; } al_au;   /* the static (the audio's): its
                                                         * level (Q15), the noise's low pass, the whistle's phase; want:
                                                         * the main loop's (1 up) */
static void (*const al_main_f)(uint32_t tr, uint32_t ev);   /* (alien_comp.c al_main: a station, an event; 0xFF the pass) */
static const char *(*const al_sty_f)(uint32_t s);      /* (alien_comp.c: a style's name) */
static const char *al_sty_name(uint32_t s) { return al_sty_f ? al_sty_f(s) : ""; }

/* ---- the captures: the part's COMB line (its METAL / COMB dry: voice.c) */
static al_cap_t *al_cap(uint32_t tr, uint32_t k) { return (al_cap_t *)(void *)comb_buf[tr % NTRK] + k % AL_NCAP; }
static uint32_t al_csum(const al_cap_t *c) { return (c->sty * 7u + c->seed * 13u + c->row * 3u + 5u) & 15u; }
static int al_valid(const al_cap_t *c) { return c->sty < AL_NSTY && c->row < CHAIN_ROWS && c->ver >> 4 && (c->ver & 15u) == al_csum(c); }
static const uint8_t *al_cap_get(uint32_t tr, uint32_t k) { return al_valid(al_cap(tr, k)) ? (const uint8_t *)al_cap(tr, k) : 0; }
static void al_cap_set(uint32_t tr, uint32_t k, uint32_t sty, uint32_t seed, uint32_t row)
{
    al_cap_t *c = al_cap(tr, k);
    c->sty = (uint8_t)(sty % AL_NSTY); c->seed = (uint8_t)seed; c->row = (uint8_t)(row % CHAIN_ROWS);
    c->ver = (uint8_t)(AL_VER << 4 | al_csum(c));
}
static void al_cap_put(uint32_t tr, uint32_t k, const uint8_t *b)   /* (the project's: 4 B, or 0 to clear) */
{
    al_cap_t *c = al_cap(tr, k);
    if (b) memcpy(c, b, sizeof *c);
    if (!b || !al_valid(c)) memset(c, 0, sizeof *c);
    al.ini |= (uint8_t)(1u << (tr % NTRK));             /* (its captures the project's: kept, not cleared as new) */
}
/* (v1.6.0) a capture of before (v1.4 .. v1.5.0: 128 B, AL_VER <= 6: its seed at 0, its style at 7 of the old 36) as the
 * nearest style of now with its seed (other music: the owner's choice) */
static void al_cap_old(uint32_t tr, uint32_t k, const uint8_t *g)
{
    static const uint8_t OS[36] = {0, 0, 0, 0, 0, 2, 2, 2, 2, 1, 1, 1, 3, 3, 4, 3, 3, 5, 5, 5, 6, 6, 6, 6, 6, 7, 7, 7, 7,
                                   2, 0, 7, 7, 3, 4, 0};   /* (DEEP AMBIENT .. FIELD RADIO) */
    if (g[14] != 0xA5u || g[5] < 2u || g[5] > 6u) { al_cap_put(tr, k, 0); return; }
    al_cap_set(tr, k, OS[g[7] % 36u], g[0] ^ g[1] ^ g[2] ^ g[3], 0);
    al.ini |= (uint8_t)(1u << (tr % NTRK));
}
static void al_caps_clear(uint32_t tr) { memset(comb_buf[tr % NTRK], 0, AL_NCAP * sizeof(al_cap_t)); }
static uint32_t al_caps_mask(uint32_t tr)
{
    uint32_t k, m = 0;
    for (k = 0; k < AL_NCAP; k++) m |= (uint32_t)(al_cap_get(tr, k) != 0) << k;
    return m;
}

/* ---- the keys (seq.c key_on / key_off through clay.c clay_kb, the audio's): the selected ALIEN part's. Each an event
 * for the main loop (al_main): a white 0x20 | its place (0x40: erase, 0x50: record), a black its action */
enum { AE_SEEKD = 1, AE_SEEKU, AE_STATIC, AE_NEXT, AE_KEEP, AE_UNDO, AE_SHIFT, AE_RADIO, AE_N };
static const uint8_t AL_BK[27] = {0, AE_SEEKD, 0, AE_SEEKU, 0, AE_STATIC, 0, 0, 0, 0, 0, 0, 0, AE_NEXT, 0,
                                  AE_KEEP, 0, AE_UNDO, 0, 0, 0, 0, 0, 0, 0, AE_SHIFT, 0};
static volatile uint8_t al_octh, al_octu;              /* OCT- (1) / OCT+ (2) held on an ALIEN part; a white taken under it */
static uint8_t al_ob[2] = {31u, 31u};                   /* (v141) OCT- OCT+'s matrix bits (ui_input.c puts them: panel.btn) */
static int al_oct(uint32_t up, int no)                  /* (ui_input.c) OCT pressed: 1 an ALIEN part's (held) */
{
    uint8_t h = (uint8_t)(!no && (trk[song.sel % NTRK].eng_req == ENGI_RADIO || trk[song.sel % NTRK].eng_req == ENGI_ALIEN) &&
                          !song.grid ? 2u - !up : 0u);   /* (v1.7.0: ALIEN's captures too) */
    if (h != al_octh) al_octu = 0;
    al_octh = h;
    return al_octh != 0;
}
static void al_ev1(uint32_t e) { if (al.evn < 4u) al.ev[al.evn++] = (uint8_t)e; }
static int xa_kb(uint32_t k, track_t *t, int op);
static int al_kb(uint32_t k, track_t *t, int op)
{
    uint32_t tr = song.sel % NTRK, b;
    if (t->eng_req == ENGI_ALIEN) return xa_kb(k, t, op);   /* (v1.7.0) ALIEN's keys: OCT + a white its captures */
    if (t != &trk[tr] || t->eng_req != ENGI_RADIO || song.grid || k >= 27u)
        return 0;
    b = AL_BK[k];
    kb_on[k] = (uint8_t)op; kb_sn[k] = 0;
    if (b == AE_SHIFT) al.shift = (uint8_t)op;
    else if (b == AE_STATIC) al.stat = (uint8_t)op;     /* (held: the band's noise over the station) */
    if (!op || b == AE_SHIFT || b == AE_STATIC || (!b && key_black(k))) {
        if (!op && clay_ke.kind == 6u) clay_ke.held = 0;
        return 1;
    }
    if (b) { al_ev1(al.shift && b == AE_NEXT ? AE_RADIO : b); return 1; }
    if (!al_octh) {                                     /* (v141) OCT held, not yet seen by the UI (a frame drawing): read
                                                         * here, the hold the UI's when it comes (al_oct) */
        uint32_t o = (fm1_in.buttons >> al_ob[0] & 1u) | (fm1_in.buttons >> al_ob[1] & 1u) << 1;
        if (o == 1u || o == 2u) al_octh = (uint8_t)o;
    }
    if (al_octh) al_octu = 1;
    al_ev1((al_octh == 2u ? 0x50u : al_octh || al.shift ? 0x40u : 0x20u) | key_place(k));
    return 1;
}
/* the card: what the key did (clay.c clay_card_text; alien_comp.c al_say puts it) */
static const char *const AL_ACT_N[] = {"", "SEEK <", "SEEK >", "STATIC", "NEXT", "KEPT", "UNDO", "", "RADIO", "W", "REC W",
                                      "BORRADO W", "EMPTY W"};
static int al_card(char *a, char *b)
{
    uint32_t c = clay_ke.a % NELEM(AL_ACT_N);
    str_cpy(a, AL_ACT_N[c], 24);
    if (c >= 9u) fmt_cat(a, (int32_t)clay_ke.b + 1);
    if (c == AE_RADIO) str_cat(a, al.on ? " ON" : " OFF", 24 - str_len(a));
    str_cpy(b, al.on ? al_sty_name(al.sty) : "RADIO OFF", 40);
    if (al.on) { str_cat(b, " ", 40 - str_len(b)); fmt_cat(b, (int32_t)al.seed + 1); }
    return 1;
}

/* ---- the main loop's (engines.c math_poll_ws) */
static void al_from_func(track_t *t)                    /* a MATH WAVE FUNC (a store's, the editor's): ALIEN */
{
    uint32_t k;
    MATH_PUBLISH_LOCK();
    t->eng_req = ENGI_RADIO;
    t->preset = 0;
    for (k = 0; k < 8u; k++) t->p[P_E0 + k] = ENG_RADIO.edit[k].def;
    MATH_PUBLISH_UNLOCK();
}
static void al_from_func_p(int16_t *p) { for (uint32_t k = 0; k < 8u; k++) p[P_E0 + k] = ENG_RADIO.edit[k].def; }
static __attribute__((noinline)) void al_poll(gq_work_t *w)
{
    uint32_t tr, i, n;
    (void)w;
    for (tr = 0; tr < NTRK; tr++) {
        track_t *t = &trk[tr];
        if (t->eng_req != ENGI_RADIO) { al.ini &= (uint8_t)~(1u << tr); continue; }
        if (!(al.ini >> tr & 1u)) {                     /* (a part newly ALIEN: no captures, its dial where it is) */
            al_caps_clear(tr);
            al.ini |= (uint8_t)(1u << tr);
            al.dial[tr] = t->p[P_E0];
        }
        if (t->p[P_E0] != al.dial[tr]) {               /* the dial turned: a station on its way */
            al.dial[tr] = t->p[P_E0];
            if (al_main_f) al_main_f(tr, 0u);
        }
    }
    n = al.evn;
    for (i = 0; i < n && i < 4u; i++)                   /* the keys' events (the selected part's) */
        if (al_main_f && trk[song.sel % NTRK].eng_req == ENGI_RADIO) al_main_f(song.sel % NTRK, al.ev[i]);
    al.evn = 0;
    if (al_main_f) al_main_f(al.tr, 0xFFu);
    al_au.want = (uint8_t)(al.pend || al.stat);         /* (the static: up while a station is on its way, STATIC held) */
}

/* ---- the audio: the band's static on the ALIEN part (noise in a radio's band, a whistle sliding), up at once (~1 ms)
 * while a station is on its way, down over ~70 ms under it; its own note held while it sounds */
static void al_block(track_t *t)
{
    uint32_t k, any = 0;
    if ((uint32_t)(t - trk) % NTRK != al.tr && !al.stat) return;
    for (k = 0; k < NVOICE; k++) any |= t->v[k].active;
    if ((al_au.want || al_au.lvl > 64) && !any && !t->p[P_MUTE]) { al_au.note = 1; trk_note_on(t, 60, 100); al_au.note = 0; }
    else if (!al_au.want && al_au.lvl <= 64 && any) trk_note_off(t, 60);
}
static void al_note_on(track_t *t, voice_t *v) { (void)t; v->ph[0] = v->ph[1] = 0; }
static void al_render(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    uint32_t i;
    (void)t;
    if (v != &t->v[0] || n > CTL) return;
    for (i = 0; i < n; i++) {
        int32_t x;
        al_au.lvl += al_au.want ? (32767 - al_au.lvl) >> 5 : -(al_au.lvl >> 11) - (al_au.lvl > 0);
        al_au.nz = al_au.nz * 1664525 + 1013904223;
        al_au.lp += ((al_au.nz >> 17) - al_au.lp) >> 2;   /* (the band: the noise's top off) */
        al_au.wph += 300000 + (al_au.lvl >> 5) * 790;   /* (the whistle sliding with it) */
        x = al_au.lp + (sine_i((uint32_t)al_au.wph) >> 2);
        out[i] += voice_amp(mulq15(x, al_au.lvl >> 1), m, i);
    }
}
/* the engine: one knob, the DIAL (87.5 .. 113.0, params.c param_format: its station) */
static const preset_t AL_PRESETS[] = {
    {"RADIO", {0, 0, 0, 0, 0, 0, 0, 0}, {0, 0, 127, 30}, 0, TAG(FX), FX(0, 0, 0, 0)},
};
static const engine_t ENG_RADIO = {
    .poly = 1,                                          /* (the static: one voice) */
    .name = "RADIO",
    .page_title = {"RADIO", ""},
    .edit = {
        {"DIAL", F_INT, -128, 127, 0, 0},
    },
    .presets = AL_PRESETS,
    .npresets = NELEM(AL_PRESETS),
    .note_on = al_note_on,
    .render = al_render,
    .block = al_block,
    .knob = {P_E0, P_E1, P_E2, P_E3},
};
