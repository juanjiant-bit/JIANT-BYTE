/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Juan Ignacio Antonucci (Juan Jiant) */
/* (0.9.2) The navigation, as the approved mock-up (navegacion.html): six rules, the same in every section.
 *   1 SELECT walks the section's pages as one chain (no levels, no zoom), stopping at its first and last page.
 *   2 The section's button: from another section, its first page (v1.9.3, FM V10.9.16; was the page last shown; HOME
 *     and SAVE still the page left); already inside, the first page of the next group (round).
 *   3 PRESETS loads presets: the sounds everywhere, the patterns in SEQ (the PHRASES loader), the genre in GEN; never a
 *     page, a track or a module (ui_input.c presets_turn).
 *   4 A page that picks something picks it with KNOB 1 (the step, the bar, the slot, the kit's sound ..); the track is
 *     ALGORITHM's.
 *   5 A button held is its layer, as before (ui_layer.c); held + SELECT: HOME GEN, EDIT SEQ LFO FX their dice, GLO the
 *     tempo, ENV SCL ARP SAVE their chain (nav_jump).
 *   6 The screen says where: on top the section's groups as tabs (the one shown lit, a dot a page), at the foot
 *     SECTION . GROUP . page and n/N of the chain (ui_draw.c draw_tabs, draw_crumbs).
 * Each section's chain is a table (CH_*): the page (its PAGES title; HOME's are its own), the name shown, the group
 * and the level its pictures were drawn for (0.8.5's lenses: the panels, the cards and the knobs as they were, read
 * through lens_level / save_level / pd_level / home_level). Each section remembers the page last shown (ui.nmem, EDIT
 * one per kind of track); a page put by code brings its entry (nav_cur). Included by ui.c. */
enum { LZ_SEQ, LZ_SAVE, LZ_FX, LZ_HOME, LZ_EDIT, LZ_ENV, LZ_MOD, LZ_KEY, LZ_GLO, LZ_MENU, LZ_LAYER, LZ_DLG, LZ_NONE };
enum { PD_EDIT, PD_ENV, PD_MOD, PD_KEY, PD_GLO, PD_N };
static uint32_t pd_of_fam(uint32_t f)
{
    return f == FAM_EDIT ? PD_EDIT : f == FAM_ENV ? PD_ENV : f == FAM_LFO ? PD_MOD : f == FAM_SCL || f == FAM_ARP ? PD_KEY :
           f == FAM_GLO || f == FAM_TRK ? PD_GLO : PD_N;
}
static uint32_t edit_kind(void)                          /* 0 a synth, 1 FM6, 2 DRUM, 3 DIGITAL (FELUCCA_FM4) */
{
    return trk_eng(TSEL) == ENGI_DRUM ? 2u : 0u;     /* (eumel, flash: FM6 and DIGITAL retired, trk_eng never either) */
}
static int pd_on(void) { return !ui.home && !page_over && pd_of_fam(PAGES[ui.page].fam) < PD_N; }
static uint32_t pd_cur(void) { return pd_of_fam(PAGES[ui.page].fam); }

/* ------------------------------------------------------------------------------------------- the chains --- */
enum { SEC_HOME, SEC_EDIT, SEC_SEQ, SEC_FX, SEC_GLO, SEC_ENV, SEC_LFO, SEC_SCL, SEC_ARP, SEC_SAVE, SEC_N };
static const char SEC_NAME[] = "HOME\0EDIT\0SEQ\0FX\0GLO\0ENV\0LFO\0SCL\0ARP\0SAVE";   /* (str_nth: a text each, no pointer each) */
static const uint8_t SEC_FAM[SEC_N] = {FAM_HOME, FAM_EDIT, FAM_SEQ, FAM_FX, FAM_GLO, FAM_ENV, FAM_LFO, FAM_SCL, FAM_ARP,
                                       FAM_SAVE};
typedef struct { const char *t, *nm; uint8_t g, lv; } nv_t;   /* PAGES title (HOME: 0), the name shown (0: t), group, level */
typedef struct { const char *nm, *tab; } ng_t;                /* a group: its name, its tab's when the name is too wide */
typedef struct { const nv_t *e; const ng_t *g; uint8_t n, ng; } ch_t;
#define NV(t, nm, g, lv) {t, nm, g, lv}
/* (V10.7.24, the owner) HOME two pages, then GEN: MACROS (M1..M4 over the six beings swimming) and SCOPE (the mix's
 * oscilloscope, the four global modifiers for live play: FILTER SPACE DRIVE DUCK); ECO / BEING (the sound's four knobs
 * twice: they stay on EDIT) and ROUTES (MACROS' twin) gone. A group a page, so a HOME tap reaches each: MACROS, SCOPE,
 * GENE 1, round */
/* (V10.7.32, the owner: "HOME = see and build the song") the song's pages HOME's, after MACROS: TIMELINE, ARRANGE, PARTS
 * (PAGES' FAM_SAVE GR_SONG pages as they were, drawn and played as before: SAVE's lens, ui_lzsave.c; HOME's tabs,
 * breadcrumb and header: nav_sec). A group a page still (GENE's three one), a HOME tap the next. HE_* the entries; a
 * HOME TRACKS page right after MACROS (V10.7.34, below), HE_* moving with it */
enum { SV_LIB, SV_PROJ, SV_SOUND };
/* (V10.7.33, the owner) a LIFE page before MACROS, to come: its slot kept (FELUCCA_LIFE 1: the entry, its group, HE_*
 * one further; its screen not built: core.h). SCOPE now LIVE MIX, GENE GEN */
/* (V10.7.34, the owner) TRACKS right after MACROS: every track a lane (ui_lzhome.c graph_tracks), HOME's own screen
 * (ui.hlv 2), its group */
/* (V10.7.36, the owner) LIVE MIX right after MACROS */
/* (visgen) VIS after TRACKS: the song's visual (ui_vis.c), HOME's own screen (ui.hlv 4) */
/* (v14j: FELUCCA_VIS 0: EYES in VIS's place, ui_lzhome.c graph_eyes) */
enum { HE_LIFE = FELUCCA_LIFE - 1, HE_MACROS, HE_SCOPE, HE_TRACKS, HE_VIS, HE_TIMELINE, HE_ARRANGE, HE_PARTS, HE_N };   /* (v1.4.2: GEN's
                                                         * three pages gone: ALIEN WRITE a card, SHIFT + KEEP / HOME + SELECT) */
static const nv_t CE_HOME[] = {
#if FELUCCA_LIFE
                               NV(0, "LIFE", 0, 0),
#endif
                               NV(0, "MACROS", FELUCCA_LIFE ? 1 : 0, 0), NV(0, "LIVE MIX", FELUCCA_LIFE ? 2 : 1, 1),
#if FELUCCA_VIS
                               NV(0, "TRACKS", FELUCCA_LIFE ? 3 : 2, 3), NV(0, "VIS", FELUCCA_LIFE ? 4 : 3, 5),
                               NV("TIMELINE", 0, FELUCCA_LIFE ? 5 : 4, SV_PROJ),
                               NV("ARRANGE", 0, FELUCCA_LIFE ? 6 : 5, SV_PROJ), NV("PARTS", 0, FELUCCA_LIFE ? 7 : 6, SV_PROJ)};
#else
                               NV(0, "TRACKS", FELUCCA_LIFE ? 3 : 2, 3), NV(0, "EYES", FELUCCA_LIFE ? 4 : 3, 5),
                               NV("TIMELINE", 0, FELUCCA_LIFE ? 5 : 4, SV_PROJ),
                               NV("ARRANGE", 0, FELUCCA_LIFE ? 6 : 5, SV_PROJ), NV("PARTS", 0, FELUCCA_LIFE ? 7 : 6, SV_PROJ)};
#endif
static const ng_t CG_HOME[] = {
#if FELUCCA_LIFE
                               {"LIFE", 0},
#endif
                               {"MACROS", "MACRO"}, {"LIVE MIX", "LIVE"}, {"TRACKS", "TRK"},
#if FELUCCA_VIS
                               {"VIS", 0},
#else
                               {"EYES", 0},
#endif
                               {"TIMELINE", "TIME"},
                               {"ARRANGE", "ARR"}, {"PARTS", 0}};
static const nv_t CE_SYN[] = {NV("EDIT 1", 0, 0, 0), NV("EDIT 2", 0, 0, 0),
                              NV("MOUTH", 0, 0, 0), NV("OUTPUT", 0, 0, 0),   /* (MUTANT) its third (V9: MOUTH, was SEQ) and fourth pages */
                              NV("PADS", 0, 0, 0), NV("SAMPLE", 0, 0, 0), NV("MODS", 0, 0, 0), NV("PAD MIX", 0, 0, 0),   /* (v1.9.7) RADIO's own
                                                         * (v1.9.0's CAPTURE, HARM: their place) */
                              NV("TIME", 0, 0, 0),   /* (v1.1b11) MATH's TIME RTRG CAOS, after MOTION (its EDIT 2) */
                              NV("USER", 0, 0, 0),   /* (v1.1b12) WAVE USER's seeds */
                              NV("MORPH", 0, 0, 0),   /* (v1.2) MATH BYTE / FLOAT's ALGO B, MORPH */
                              NV("UNISON", 0, 0, 1), NV("FRAMES", 0, 0, 1),
                              NV("WSEQ", 0, 0, 1),   /* (waveframes) WAVE's */
                              NV("TOUCH", 0, 0, 0),   /* (v1.4.4: HIVE's third, was COLONY; its fourth MOTION) */
                              NV("MOTION", 0, 0, 0),   /* (UI phase 1: FUNC's GROOVE EXTRA LAYER, DRUM-F's SOUND BREAK
                                                         * gone with their pages) */
                              NV("SWARM", 0, 0, 1), NV("SWARM 2", 0, 0, 1),   /* (v1.3b7) EXT SWARM's FAR / NEAR, back */
                              NV("FILTER", 0, 1, 1), NV("TONE", 0, 1, 1), NV("AUTO KNOBS", "FOCUS", 2, 2),
                              NV("VOICES", "PLAY", 3, 1), NV("MORE", 0, 3, 1), NV("VOICES 3", "MORE", 3, 1),
                              NV("LEVEL", 0, 3, 1)};   /* (v1.9.6, JIANT FM V10.9.24) GAIN LEVEL PAN OCTAVE, every engine's */   /* (JIANT FM V10.7.60,
                                                         * normalized: SOUND TONE FOCUS PLAY, the engine's extras and the voices'
                                                         * last on MORE; EXT's MORE its CRUSH page) */   /* (VOICES 3: EXT's) */   /* (V10.7.35, the owner: the sound first, its
                                                         * engine's own page with it; FILTER 3 and VOICES 3 one page, TONE;
                                                         * VOICES then AUTO KNOBS last) (V10.7.33: VOICES 3, CRUSH; the
                                                         * voices' pages last, after the sound's (the user); codex/coherence:
                                                         * PLAY, was VOICE (the engine's name too); STEREO's IMAGE on PLAY 2) */
static const ng_t CG_SYN[] = {{"SOUND", 0}, {"TONE", 0}, {"FOCUS", 0}, {"PLAY", 0}};
static const nv_t CE_DRM[] = {NV("PLAY", 0, 0, 2), NV("WAVE", 0, 1, 2), NV("SHAPE", 0, 1, 2), NV("MOVE", 0, 1, 2), NV("BODY", 0, 1, 2),
                              NV("NOISE", 0, 1, 2), NV("COLOR", 0, 2, 2), NV("MIX", 0, 2, 2), NV("SEND", 0, 2, 2), NV("SNARE", 0, 2, 2), NV("KICK", 0, 2, 2), NV("CURVE", 0, 2, 2), NV("TONAL", 0, 1, 2), NV("FLAM", 0, 1, 2), NV("LEVEL", 0, 2, 2)};   /* (DRUM-W: its own eight; the kit's
                                                         * old pages, LEVELS, VOICES, KIT LFO, out of the way) */
static const ng_t CG_DRM[] = {{"PLAY", 0}, {"PAD", 0}, {"KIT", 0}};
enum { LV_PAT, LV_BAR, LV_STEP, LV_N };                 /* SEQ's pictures: the bars, the roll, the step large */
/* (0.9.9-seq2, the approved mock-up) SEQ's chain in seven tabs: STEP . LENGTH (the PATTERN page, then TRACK) . MUTATE .
 * PLAYHEADS . STRETCH . COMP (COMP 2 after it, by SELECT as before) . AUTO (AUTOMATION, AUTO LIST). BAR and NOTE stay pages
 * (code puts them) but out of the chain, until the step held opens its own (the mock-up's slice 5) */
static const nv_t CE_SEQ[] = {NV("STEP", 0, 0, LV_BAR), NV("PATTERN", "LENGTH", 1, LV_PAT), NV("RHYTHM", 0, 1, LV_PAT), NV("TRACK", 0, 1, LV_PAT),
                              NV("EUCLID", 0, 2, LV_PAT), NV("MODES", 0, 2, LV_PAT),
                              NV("PLAYHEADS", 0, 3, LV_PAT), NV("STRETCH", 0, 4, LV_PAT),
                              NV("STEP COND", 0, 5, LV_STEP), NV("COND 2", 0, 5, LV_STEP), NV("AUTO LIST", "LOCKS", 6, LV_BAR),
                              NV("TRACK GEN",0,7,LV_BAR),
                              NV("DRONE CLAY", 0, 8, LV_PAT), NV("CLAY MOD", 0, 8, LV_PAT), NV("CLAY RHYTHM", 0, 8, LV_PAT),
                              NV("CLAY TIME", 0, 8, LV_PAT)};   /* (BYTE) DRONE CLAY: FORM's composer, a sequencer */   /* (V10.7.32, the owner) LOCKS:
                                                         * AUTOMATION and AUTO LIST one page (AUTO LIST's PAGES entry; ui_events.c) */
static const ng_t CG_SEQ[] = {{"STEP", 0}, {"PATTERN", "PAT"}, {"EUCLID", "EUCL"}, {"PLAYHEADS", "HEAD"}, {"STRETCH", "STR"},
                              {"STEP COND", "COND"}, {"LOCKS", "LOCK"}, {"TRACK GEN", "GEN"}, {"DRONE CLAY", "CLAY"}};   /* (codex/coherence: PATTERN, was LENGTH: its
                                                         * LENGTH RHYTHM TRACK; TRACK GEN, was GENERATE) */
enum { FXL_TRACK, FXL_BUSES, FXL_EFFECT };
static const nv_t CE_FX[] = {NV("FX", "SENDS", 0, FXL_TRACK), NV("DIST", 0, 0, FXL_TRACK), NV("AUTO PAN", 0, 0, FXL_TRACK),
                             NV("OTT", 0, 0, FXL_TRACK),   /* (BYTE ott) */
                             NV("BUSES", 0, 1, FXL_BUSES), NV("DELAY", 0, 2, FXL_EFFECT), NV("DELAY 2", 0, 2, FXL_EFFECT),
                             NV("DELAY 3", 0, 2, FXL_EFFECT), NV("REVERB", 0, 3, FXL_EFFECT), NV("REVERB 2", 0, 3, FXL_EFFECT),
                             NV("GATE", 0, 3, FXL_EFFECT),   /* (v1.1b7, FM V10.8.74) the reverb's and the delay's */
                             NV("CHORUS", 0, 4, FXL_EFFECT), NV("SLICER", 0, 5, FXL_EFFECT), NV("SLICER IN", 0, 5, FXL_EFFECT),
                             NV("SLICER IN2", 0, 5, FXL_EFFECT), NV("SL PITCH", 0, 5, FXL_EFFECT),
                             NV("MASTER", 0, 6, FXL_EFFECT), NV("TAPE", 0, 6, FXL_EFFECT),
                             NV("EQ", 0, 6, FXL_EFFECT)   /* (BYTE: BALANCE out, the owner: CPU for nothing) */
                            };   /* (p9: the master's EQ) */   /* (0.9.9-snd2: MASTER last, the
                                                         * end of the chain; snd8: its TAPE) */
static const ng_t CG_FX[] = {{"TRACK", "TRK"}, {"BUSES", "BUS"}, {"DELAY", "DLY"}, {"REVERB", "REV"}, {"CHORUS", "CHO"},
                             {"SLICER", "SLC"}, {"MASTER", "MST"}};
#if FELUCCA_LIVE
static const nv_t CE_GLO[] = {NV("KEYS", 0, 0, 0), NV("RAILS", 0, 0, 0), NV("MIXER", 0, 1, 0), NV("BUS SENDS", 0, 1, 0),
                              NV("PUNCH SEQ", 0, 2, 3), NV("GLOBAL", 0, 3, 1),
                              NV("SYSTEM", 0, 3, 2), NV("PORTS", 0, 3, 2), NV("MIDI OUT", 0, 3, 2)
#if FELUCCA_SPLIT
                              , NV("KEY SPLIT", 0, 3, 2), NV("KEY SPLIT 2", 0, 3, 2)
#endif
                              , NV("GLOBAL ENVELOPE", 0, 4, 1)
                             };
#else
static const nv_t CE_GLO[] = {NV("MIXER", 0, 0, 0), NV("BUS SENDS", 0, 0, 0),
                              NV("PUNCH SEQ", 0, 1, 3),   /* (BYTE) the punch-ins on the transport (pfx.c psq) */
                              NV("GLOBAL", 0, 2, 1),
                              NV("SYSTEM", 0, 2, 2), NV("PORTS", 0, 2, 2), NV("MIDI OUT", 0, 2, 2)   /* (v1.9.3, FM
                                                         * V10.9.18) each track's MIDI OUT channel */
#if FELUCCA_SPLIT
                              , NV("KEY SPLIT", 0, 2, 2), NV("KEY SPLIT 2", 0, 2, 2)   /* (V10.7.32: out, core.h) */
#endif
                              , NV("GLOBAL ENVELOPE", 0, 3, 1)   /* (FM V10.8.89) every track's ENV scaled: a tab of its own
                                                         * after SETUP */
                             };
#endif   /* (V10.37) the performing pages first, the
                                                         * settings (GLOBAL, SYSTEM) last */   /* (p2) LIVE first (ui_live.c) */
static const ng_t CG_GLO[] = {
#if FELUCCA_LIVE
                               {"LIVE", 0},
#endif
                               {"MIXER", "MIX"}, {"PUNCH SEQ", "PUNCH"}, {"SETUP", 0}, {"ENVELOPE", "ENV"}};   /* (codex/coherence: SETUP, the
                                                         * settings in one group: GLOBAL, SYSTEM, SYSTEM 2, KEY SPLIT) */   /* (five tabs of 44 px in the labels' face) */
static const nv_t CE_ENV[] = {NV("ENV", 0, 0, 1), NV("ENV DEST", 0, 0, 1), NV("ENV 2", 0, 0, 1)
#if FELUCCA_ENVX
                              , NV("STAGE", 0, 1, 2), NV("ENV", "TRACKS", 2, 0)
#endif
                             };   /* (V10.22: ENV 2) (codex/coherence) the track's pages first; TRACKS, the six tracks'
                                                         * envelopes at a glance (ENV's knobs), last (TRACKS DEST, ENV DEST's
                                                         * twin, gone); (V10.7.32, the owner) STAGE and TRACKS out (core.h
                                                         * FELUCCA_ENVX): ENV one group */
static const ng_t CG_ENV[] = {{"ENV", 0}
#if FELUCCA_ENVX
                              , {"STAGE", 0}, {"TRACKS", 0}
#endif
                             };
static const nv_t CE_LFO[] = {NV("LFO", 0, 0, 1), NV("LFO 2", 0, 0, 1), NV("LFO DEST", 0, 0, 1),
                              NV("STEP MOD", 0, 1, 2), NV("STEP MOD 2", 0, 1, 2), NV("MATRIX", 0, 2, 0)};   /* (0.9.18: LFO 2,
                                                         * PHASE; V10.7.33, the owner: MOD now MATRIX, last; MSEQ STEP MOD) */
static const ng_t CG_LFO[] = {{"LFO", 0}, {"STEP MOD", "STEP"}, {"MATRIX", 0}};
static const nv_t CE_SCL[] = {NV("SCL", "SCALE", 0, 0),   /* (codex/coherence: KEY, its group's name; V10.7.33 SCALE) */
                               NV("CHORD", 0, 1, 1), NV("HARMONY", 0, 2, 1)};   /* (BYTE, FM V10.7.66: HARMONY,
                                                         * its own tab PROG; v1.5.0: SCENE out) */
static const ng_t CG_SCL[] = {{"SCALE", 0}, {"CHORD", 0}, {"HARMONY", "PROG"}};
static const nv_t CE_ARP[] = {NV("ARP", 0, 0, 2), NV("MOD", 0, 1, 2)};   /* (v1.5.0, the owner: two pages, a tab each: the
                                                         * phrase, then its sound in time; the button goes from one to the other) */
static const ng_t CG_ARP[] = {{"ARP", 0}, {"MOD", 0}};
/* (V10.7.22, the owner: "CLEAR PROJECT in SAVE, on the first page, at the start") TOOLS SAVE's first page, its own tab,
 * CLEAR PROJECT its first action; SAVE at power-on still opens TIMELINE (NAV_DEF: the music first, not a page that
 * clears it), TOOLS one SELECT to the left, or a SAVE tap from SOUND (round) */
/* (codex/coherence) one name for the song's parts A-D (PART); SONG the four pages that edit and play its rows and parts
 * together (ARRANGE next to TIMELINE), PROJECT what is stored: PART SLOTS (was SECTIONS, in SONG) and PROJECTS */
/* (V10.7.32, the owner: "SAVE = save and load only") the song's pages to HOME; SAVE a group a page: TOOLS, PROJECTS,
 * USER, PRESETS, PART SLOTS last (the parts' slots of the project shown), each its own tab */
static const nv_t CE_SAVE[] = {NV("TOOLS", 0, 0, SV_LIB), NV("PROJECT", "PROJECTS", 1, SV_LIB), NV("PROJECT", "PART SLOTS", 2, SV_PROJ),
                               NV("USER", 0, 3, SV_SOUND), NV("PRESETS", 0, 4, SV_SOUND)};   /* (V10.7.36, the owner: PART SLOTS
                                                         * beside PROJECTS) */
static const ng_t CG_SAVE[] = {{"TOOLS", 0}, {"PROJECTS", "PROJ"}, {"PART SLOTS", "SLOTS"}, {"USER", 0}, {"PRESETS", "PRST"}};
#define CH(e, g) {e, g, (uint8_t)NELEM(e), (uint8_t)NELEM(g)}
#define NAV_KEYS (SEC_N + 3u)                           /* the sections' memories: EDIT's synth one, then FM6 DRUM DIGITAL */
static const ch_t CHAINS[NAV_KEYS] = {CH(CE_HOME, CG_HOME), CH(CE_SYN, CG_SYN), CH(CE_SEQ, CG_SEQ), CH(CE_FX, CG_FX),
                                      CH(CE_GLO, CG_GLO), CH(CE_ENV, CG_ENV), CH(CE_LFO, CG_LFO), CH(CE_SCL, CG_SCL),
                                      CH(CE_ARP, CG_ARP), CH(CE_SAVE, CG_SAVE), CH(CE_SYN, CG_SYN), CH(CE_DRM, CG_DRM),
                                      CH(CE_SYN, CG_SYN)};   /* (eumel, flash: FM6's and DIGITAL's
                                                         * chains gone with the engines; their memories' slots kept) */
/* the page each opens on at power-on (the mock-up's): SEQ its STEP, ENV its ENV, LFO its LFO, (p2) GLO its MIXER (LIVE's
 * pages before it: a GLO tap inside, rule 2), (V10.7.32) SAVE its PROJECTS (TOOLS before it: not a page that clears
 * first; TIMELINE, its first until now, HOME's); ui.nmem holds it ^ this */
static const uint8_t NAV_DEF[NAV_KEYS] = {FELUCCA_LIFE ? 1 : 0, 0, 0, 0, FELUCCA_LIVE ? 2 : 0, 0, 0, 0, 0, 1, 0, 0, 0};   /* (GLO: MIXER; V10.7.30 its first without LIVE) */
static uint32_t nav_key(uint32_t sec) { uint32_t k = sec == SEC_EDIT ? edit_kind() : 0u; return k ? SEC_N - 1u + k : sec; }
static const ch_t *nav_ch(uint32_t sec) { return &CHAINS[nav_key(sec)]; }
static uint32_t nav_mem(uint32_t key) { return (uint32_t)(ui.nmem[key] ^ NAV_DEF[key]); }
static void nav_mem_put(uint32_t key, uint32_t e) { ui.nmem[key] = (uint8_t)(e ^ NAV_DEF[key]); }
static uint32_t sec_of_fam(uint32_t f)
{
    uint32_t s;
    for (s = SEC_EDIT; s < SEC_N; s++)
        if (SEC_FAM[s] == f || (s == SEC_GLO && f == FAM_TRK))
            return s;
    return SEC_HOME;
}
static int dlg_on(void) { return ui.confirm != 0u; }   /* a dialog over the page */
static int song_pg(uint32_t i) { return PAGES[i].graph == GR_SONG; }   /* (V10.7.32) TIMELINE ARRANGE PARTS: HOME's */
static uint32_t nav_sec(void) { return ui.home || song_pg(ui.page) ? SEC_HOME : sec_of_fam(PAGES[ui.page].fam); }
/* entry e of section sec: its PAGES index shown now (NPAGES: not on this track, LOAD ECO's, HOME's own) */
static uint32_t nv_page(uint32_t sec, uint32_t e)
{
    const ch_t *c = nav_ch(sec);
    uint32_t i, f = SEC_FAM[sec];
    if (e >= c->n || !c->e[e].t)
        return NPAGES;
    for (i = 0; i < NPAGES; i++)
        if ((PAGES[i].fam == f || (sec == SEC_GLO && PAGES[i].fam == FAM_TRK) || (sec == SEC_HOME && song_pg(i))) &&
            str_eq(PAGES[i].title, c->e[e].t) &&
            page_visible(i))
            return i;
    return NPAGES;
}
/* EDIT's first page this track shows: its chain's first entry here (the synths share one chain, FORM's pages first:
 * WAVE's EDIT 1 is not its entry 0) */
static uint32_t edit_first(void)
{
    uint32_t e, p, n = nav_ch(SEC_EDIT)->n;
    for (e = 0; e < n; e++)
        if ((p = nv_page(SEC_EDIT, e)) < NPAGES)
            return p;
    return page_first(FAM_EDIT);
}
static int nv_ok(uint32_t sec, uint32_t e)
{
    return sec == SEC_HOME && e < NELEM(CE_HOME) && !CE_HOME[e].t ? 1 : nv_page(sec, e) < NPAGES;
}
/* (V10.7.32) HOME's entry shown: GEN's page, MACROS / SCOPE (ui.hlv), else the song's page shown (by its title) */
static uint32_t home_cur(void)
{
    uint32_t k;
    if (ui.home)
        return FELUCCA_LIFE && ui.hlv == 2u ? (uint32_t)HE_LIFE : ui.hlv == 3u ? HE_TRACKS :
               ui.hlv == 4u ? HE_VIS :                  /* (VIS, or EYES) */
               ui.hlv == 1u ? HE_SCOPE : HE_MACROS;
    for (k = HE_TIMELINE; k < HE_N && !str_eq(PAGES[ui.page].title, CE_HOME[k].t); k++) {}
    return k < HE_N ? k : HE_ARRANGE;
}
/* the entry shown: HOME's from its state (ui.hlv, GEN's page); the others the one remembered when it is the page
 * shown, else the page's own (put by code: in the group left, the default page's, then the chain's first), else
 * (PHRASES, CHANCE: out of the chain) the one left */
static uint32_t nav_cur(void)
{
    uint32_t sec = nav_sec(), key = nav_key(sec), e = nav_mem(key), k, pass, s;
    const ch_t *c = &CHAINS[key];
    if (sec == SEC_HOME)
        return home_cur();
    s = ((((ui.page * 31u + key) * 131u + e) * 257u + TSEL->eng_req) * 8191u + ((uint32_t)(uint16_t)TSEL->p[P_E1] ^ (uint32_t)(uint16_t)TSEL->p[P_E0] << 8)) * 7u +
        sys_load + 1u;
    if (s == ui.nav_sig)
        return ui.nav_at;
    if (e >= c->n || nv_page(sec, e) != ui.page) {     /* (the group left, the default's, then any: ENV's ENV page in */
        uint32_t g0 = c->e[e < c->n ? e : 0].g, g1 = c->e[NAV_DEF[key]].g;   /* ENV, not TRACKS) */
        for (pass = 0; pass < 3u; pass++)
            for (k = 0; k < c->n; k++)
                if ((pass == 2u || c->e[k].g == (pass ? g1 : g0)) && nv_page(sec, k) == ui.page) {
                    nav_mem_put(key, k);
                    e = k;
                    pass = 3u;
                    break;
                }
        if (e >= c->n)
            e = 0;
    }
    ui.nav_sig = ((((ui.page * 31u + key) * 131u + e) * 257u + TSEL->eng_req) * 8191u + ((uint32_t)(uint16_t)TSEL->p[P_E1] ^ (uint32_t)(uint16_t)TSEL->p[P_E0] << 8)) * 7u +
                 sys_load + 1u;
    ui.nav_at = e;
    return e;
}
static uint32_t nav_lv(void) { return nav_ch(nav_sec())->e[nav_cur()].lv; }   /* the 0.8.5 lens level it is drawn as */
static uint32_t pd_level(void) { return nav_lv(); }
static uint32_t save_level(void) { return nav_lv(); }
static uint32_t home_level(void) { return ui.hlv >= 2u ? ui.hlv + 1u : ui.hlv; }   /* (V10.7.24) 0 MACROS, 1 SCOPE, 2 GEN,
                                                         * (V10.7.34) 3 LIFE, 4 TRACKS (HOME's own
                                                         * screens: the song's pages are SAVE's lens, save_level) */
static int home_macros(void) { return ui.home && !ui.menu && !ui.hlv; }   /* MACROS: M1..M4 */
static int home_scope(void) { return ui.home && ui.hlv == 1u; }   /* SCOPE: the mix's four (ui.c home_knob) */
static __attribute__((noinline)) int home_hlv(uint32_t k) { return ui.home && ui.hlv == k; }   /* (BYTE ott, flash:
                                                         * one for the three below) */
static int home_life(void) { return home_hlv(2u); }   /* (V10.7.34) LIFE: its four (ui_input.c life_knob) */
static int home_tracks(void) { return home_hlv(3u); }   /* (V10.7.34) TRACKS: TRACK LEVEL PAN REV */
#if FELUCCA_VIS
static int home_vis(void) { return home_hlv(4u); }   /* (visgen) VIS: MIX DEFORM PALETTE REACT (ui_vis.c) */
#else
#define home_vis() 0
#endif
/* the entries shown now (on this track, at this LOAD), in order: their indices in v (NAV_MAX at most: the longest chain,
 * FX's 17 since snd8's TAPE, fits: ui_test checks every chain against it; snd8b's 17th page overran a 16 and crashed
 * FX); how many */
#define NAV_MAX 24u
/* (codex/anim) worked out once a frame drawn (the tabs, the crumbs, the signatures ask it ~50 times: a tenth of an EDIT
 * frame): kept while ui_draw runs (anim_st.non), for the page, the section and the track it was for (ui.c anim_st) */
static uint32_t nav_list(uint32_t sec, uint8_t *v)
{
    const ch_t *c = nav_ch(sec);
    anim_st_t *q = &anim_st;
    uint32_t k, n = 0, key = ((ui.page * 8u + sec) * 8u + song.sel) * 8u + ui.hlv + 1u;
    if (q->non && q->nkey == key) {
        memcpy(v, q->v, NAV_MAX);
        return q->n;
    }
    for (k = 0; k < c->n; k++)
        if (nv_ok(sec, k))
            v[n++] = (uint8_t)k;
    if (q->non) {
        memcpy(q->v, v, NAV_MAX);
        q->n = (uint8_t)n;
        q->nkey = key;
    }
    return n;
}
static void go_home(void);
static void page_entered(void);
static void page_flash(void);
static void confirm_open(uint32_t kind, uint32_t trk);
static int chain_busy(void);
static void ui_message(const char *s);
static void seg_missing(void);
static uint32_t fx_mod_of(uint32_t i);
/* entry e of section sec shown (one that is not here: the nearest after it, else before); outside: from another
 * section (SAVE: USER and PART SLOTS come with their SAVE armed, SAVE . OCT+ . OCT+ as before) */
static void nav_go(uint32_t sec, uint32_t e, int outside)
{
    const ch_t *c = nav_ch(sec);
    uint32_t key = nav_key(sec), k, i;
    if (e >= c->n)
        e = 0;
    for (k = e; k < c->n && !nv_ok(sec, k); k++) {}
    if (k >= c->n)
        for (k = e; k-- > 0u && !nv_ok(sec, k);) {}
    if (k >= c->n)
        return;
    e = k;
    nav_mem_put(key, e);
    if (sec == SEC_HOME && !c->e[e].t) {               /* (the song's pages: below, as any section's) */
        ui.hlv = (uint8_t)(FELUCCA_LIFE && e == HE_LIFE ? 2u : e == HE_TRACKS ? 3u :
                          e == HE_VIS ? 4u :   /* (VIS, or EYES) */
                          e == HE_SCOPE);   /* (0 MACROS, 1 SCOPE, 2 LIFE, 3 TRACKS, 4 VIS) */
        if (!ui.home)
            go_home();
        ui.force = 1;
        page_flash();
        return;
    }
    i = nv_page(sec, e);
    ui.page = (uint8_t)i;
    ui.home = 0;
    page_entered();
    if (PAGES[i].graph == GR_USER || PAGES[i].graph == GR_SLOTS)
        ui.act = outside && (PAGES[i].graph == GR_USER || c->e[e].lv == SV_PROJ) ? 4u : 0u;
    page_flash();
}
/* rule 2: a section's button */
static void nav_button(uint32_t sec)
{
    const ch_t *c = nav_ch(sec);
    uint32_t e, g, j, k;
    if (sec == SEC_ARP && trk_eng(TSEL) == ENGI_RADIO) {   /* (v1.4.9) RADIO has no ARP
                                                         * (its slots its captures'), (v1.7.0) nor ALIEN: said, not a
                                                         * button that does nothing */
        ui_message("RADIO: NO ARP");
        return;
    }
    if (nav_sec() != sec || (sec != SEC_HOME && ui.home)) {
        nav_go(sec, sec == SEC_HOME || sec == SEC_SAVE ? nav_mem(nav_key(sec)) : NAV_DEF[nav_key(sec)], 1);   /* (v1.9.3, FM
                                                         * V10.9.16, the owner: "cambias de seccion, las paginas vuelven a
                                                         * la 1": its first page; HOME and SAVE the page left, SAVE . OCT+ .
                                                         * OCT+ saves the sound) */
        return;
    }
    e = nav_cur();
    g = c->e[e].g;
    for (j = 1; j <= c->ng; j++)                        /* (the next group with a page here; ARP's one: its first) */
        for (k = 0; k < c->n; k++)
            if (c->e[k].g == (g + j) % c->ng && nv_ok(sec, k)) {
                nav_go(sec, k, 0);
                return;
            }
}
/* rule 1: SELECT, s detents along the chain (no wrap) */
static void nav_select(int32_t s)
{
    uint8_t v[NAV_MAX];
    uint32_t sec = nav_sec(), n = nav_list(sec, v), e = nav_cur(), i;
    int32_t at = -1, to;
    for (i = 0; i < n; i++)
        if (v[i] == e)
            at = (int32_t)i;
    if (at < 0) {                                       /* (the entry left is not here: the nearest that is) */
        for (i = 0; i < n && v[i] < e; i++) {}
        at = (int32_t)i - (s > 0 ? 1 : 0);
    }
    to = clamp(at + s, 0, (int32_t)n - 1);
    if (n && (to != at || v[to] != e))
        nav_go(sec, v[to], 0);
}
/* rule 5: ENV / SCL / ARP / SAVE held + SELECT: into the section (its page last shown), then along its chain */
static void nav_jump(uint32_t sec, int32_t s)
{
    if (nav_sec() != sec || ui.home)
        nav_go(sec, nav_mem(nav_key(sec)), 1);
    if (nav_sec() == sec)
        nav_select(s);
}
/* rule 6: the groups shown (with a page here): their number n, the one shown (*g), its page's place in it (*p), each
 * one's pages (cnt) and chain index of the first (first); the chain's place *i of *m */
static uint32_t nav_groups(uint8_t *cnt, uint8_t *gi, uint32_t *g, uint32_t *p, uint32_t *i, uint32_t *m)
{
    uint8_t v[NAV_MAX];
    uint32_t sec = nav_sec(), n = nav_list(sec, v), e = nav_cur(), k, ng = 0, last = 0xFFu;
    const ch_t *c = nav_ch(sec);
    *g = *p = *i = 0;
    *m = n;
    for (k = 0; k < n; k++) {
        uint32_t gg = c->e[v[k]].g;
        if (gg != last) {
            cnt[ng] = 0;
            gi[ng++] = (uint8_t)gg;
            last = gg;
        }
        if (v[k] == e) {
            *g = ng - 1u;
            *p = cnt[ng - 1u];
            *i = k;
        }
        cnt[ng - 1u]++;
    }
    return ng;
}
static const char *nav_group_name(uint32_t g) { const ch_t *c = nav_ch(nav_sec()); return c->g[g % c->ng].nm; }
static const char *nav_group_tab(uint32_t g)
{
    const ch_t *c = nav_ch(nav_sec());
    return c->g[g % c->ng].tab ? c->g[g % c->ng].tab : c->g[g % c->ng].nm;
}
/* the page's name in the chain: EDIT 1 . OSC (the engine's page name), KIT, TRACKS DEST, SENDS .. */
static __attribute__((noinline)) const char *nav_page_name(void)
{
    static char b[24];
    uint32_t sec = nav_sec(), e = nav_cur();
    const nv_t *v = &nav_ch(sec)->e[e];
    if (sec != SEC_HOME && v->t && !str_eq(PAGES[ui.page].title, v->t)) {   /* (PHRASES, CHANCE: their own) */
        str_cpy(b, PAGES[ui.page].title, 24);
        return b;
    }
    str_cpy(b, v->nm ? v->nm : v->t, 24);
    if (sec == SEC_SEQ && b[0] == 'M' && b[1] == 'O' && !drum_track(TSEL))   /* (JIANT FM V10.8.35) MODES a melodic track's MELODY */
        return "MELODY";
    if (sec == SEC_EDIT && v->g == 0u && !v->nm && PAGES[ui.page].scope == SC_ENGINE) {   /* (EDIT 1 . OSC) */
        const char *pt = trk_engp(TSEL)->page_title[PG_TI(&PAGES[ui.page])];
        if (pt && pt[0] && pt[0] != '-')                /* (JIANT FM V10.7.60, normalized: the engine's page by its own
                                                         * name, FORMULA VOWELS FORM .., not EDIT 1 / EDIT 2) */
            str_cpy(b, pt, 24);
    }
    return b;
}
/* (code, the tests, the renders) the page of section sec named nm in its chain */
static int nav_put(uint32_t sec, const char *nm)
{
    const ch_t *c = nav_ch(sec);
    uint32_t k;
    for (k = 0; k < c->n; k++)
        if (str_eq(c->e[k].nm ? c->e[k].nm : c->e[k].t, nm) && nv_ok(sec, k)) {
            nav_go(sec, k, 0);
            return 1;
        }
    return 0;
}

/* EDIT > FOCUS (a synth's detail): the parameter shown (E1..E8 that has a name: 0..7), the MOD slot aimed at it (its
 * source set; -1 none) */
static int focus_named(uint32_t k)
{
    const param_desc_t *d = track_desc(TSEL, P_E0 + (k & 7u));
    return d && d->label && d->label[0] != '-' && d->max > d->min;   /*
                                                         * (v1.3b1: DRUM-F's KIT a load, not a level) */
}
static uint32_t focus_k(void)
{
    uint32_t k = ui.focus & 7u, n;
    for (n = 0; n < 8u && !focus_named(k); n++)
        k = (k + 1u) & 7u;
    return k;
}
static int32_t focus_slot(uint32_t k)
{
    uint32_t j;
    for (j = 0; j < 4u; j++)
        if (TSEL->p[P_M1SRC + 3u * j] && TSEL->p[P_M1DST + 3u * j] == (int16_t)(MD_E1 + k))
            return (int32_t)j;
    return -1;
}


