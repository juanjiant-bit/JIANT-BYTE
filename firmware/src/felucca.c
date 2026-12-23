/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
 * Portions Copyright (C) 2026 Juan Ignacio Antonucci (Juan Jiant) */
/* FELUCCA: one compilation unit (the HAL is header-only). Each file uses what the files above it
 * define, so the order matters. */

/* ---------------------------------------------------- build options --- */
/* build.py: FELUCCA_<NAME>=0 / 1 in the environment overrides these. Elsewhere: FELUCCA_FM4
 * (core.h: the DIGITAL engine), FELUCCA_OTA_RAMONLY (ota.c). */
#ifndef FELUCCA_FLASH
#define FELUCCA_FLASH 1          /* flash driver + storage.c: settings, projects, user presets */
#endif
#ifndef FELUCCA_OTA
#define FELUCCA_OTA 1            /* M-UPGRADE update entry and the editor SysEx; needs FELUCCA_FLASH */
#endif
#ifndef FELUCCA_OTA_DRYRUN
#define FELUCCA_OTA_DRYRUN 0     /* 1 = stage, ask "success", then undo: no record, no reset */
#endif
#ifndef FELUCCA_CDC
#define FELUCCA_CDC 0            /* USB CDC-ACM serial console (V10.6x SWARM: off, the developer tool's ~3.8 KB of flash and
                                  * ~2.9 KB of RAM for the instrument; USB is audio + MIDI as MENU > USB STEREO; 1 brings it back) */
#endif
#ifndef FELUCCA_CONSOLE_VERBOSE
#define FELUCCA_CONSOLE_VERBOSE 0 /* developer memory/LED-scan dumps: opt in; keep status, audio and crash diagnostics */
#endif
#ifndef FELUCCA_UAC
#define FELUCCA_UAC 1            /* USB audio input: the master output, 16-bit stereo 44.1 kHz (usb.c) */
#endif
#ifndef FELUCCA_UAC_TONE
#define FELUCCA_UAC_TONE 0       /* bench: the USB input sends test triangles instead of the music */
#endif
#ifndef FELUCCA_UART
#if BOARD_SMK37
#define FELUCCA_UART 0           /* (SMK-37, after Melodee) PH8 is key-matrix row 6 there: no TRS MIDI IN */
#else
#define FELUCCA_UART 1           /* TRS MIDI IN on UART1 / PH8 */
#endif
#endif
#if BOARD_SMK37 && FELUCCA_UART
#error "SMK-37: PH8 is a key-matrix row; FELUCCA_UART must be 0"
#endif
#ifndef FELUCCA_DUAL_CORE
#define FELUCCA_DUAL_CORE 1      /* (JIANT 0.6.71) the second core renders some synth tracks (hal/fm1_multicore.h) */
#endif
#ifndef FELUCCA_HOTRAM
#define FELUCCA_HOTRAM 1         /* (JIANT 0.6.78, experimental) core 0's hottest audio code in RAM (core.h) */
#endif
#ifndef FELUCCA_BT
#if BOARD_SMK37
#define FELUCCA_BT 0             /* (SMK-37) off: the Bluetooth segment's sectors (0xEA000..) are the SMK's USRFLASH marker,
                                  * store C and USR (docs/SMK37.md); its pairing lives in BTIF, never written */
#else
#define FELUCCA_BT 1             /* (V10.12) MENU > SYSTEM > BLUETOOTH: bt.c, bt_hw.c, the segment firmware/bt/bt_seg.c */
#endif
#endif
#if BOARD_SMK37 && !defined FELUCCA_SWARM
#define FELUCCA_SWARM 0          /* (SMK-37, v1.9.6) off: SWARM's synth hears the Bluetooth devices around (bt_air_tap),
                                  * and the SMK has no Bluetooth (FELUCCA_BT 0): it was silence, ~4.5 KB of the slot */
#endif
#ifndef FELUCCA_SMK_TRS
#define FELUCCA_SMK_TRS BOARD_SMK37  /* (SMK-37) TRS MIDI OUT on the 3.5 mm jack (UART1 TX, PC7: src/smk_midi_out.h) */
#endif
#if FELUCCA_SMK_TRS && !BOARD_SMK37
#error "FELUCCA_SMK_TRS is the SMK-37's jack (PC7 is the FM-1's LCD chip select)"
#endif
#if BOARD_SMK37 && FELUCCA_BT
#error "SMK-37: the Bluetooth segment would land on the SMK's USRFLASH / USR; FELUCCA_BT must be 0"
#endif
#ifndef FELUCCA_USB_HOST
#if BOARD_SMK37
#define FELUCCA_USB_HOST 0       /* (SMK-37) off: the keybed is the keyboard, and the flash it takes is needed */
#else
#define FELUCCA_USB_HOST 1       /* (V10.41) MENU > SYSTEM > USB > HOST: a USB-MIDI keyboard on the port (usb_host.c) */
#endif
#endif
#if BOARD_SMK37 && !defined FELUCCA_ID
#define FELUCCA_ID SMK_MODEL "_900"  /* (SMK-37) e.g. "SMK-37 Pro_900"; build.py passes the identity anyway */
#endif
#ifndef FELUCCA_ID
#define FELUCCA_ID "FM-1_900"    /* package identity (build.py: the .fwsc marker string) */
#endif
#ifndef FELUCCA_VERSION
#define FELUCCA_VERSION "BYTE v1.9.7" /* (2026-12-22 v1.9.7, SMK-37 only: MENU > SYSTEM > USB > MIDI or FADER BANK held at power-on, USB-MIDI alone, usb.c usb_midionly) (2026-12-14 v1.9.6, JIANT FM V10.9.23 / V10.9.24 ported (Juan): ARRANGE a grid of parts, bar x track (the six tracks lanes, eight bars round the cursor or the playhead; on top the song's rows, a chip as wide as its bars, a scene a dot; a cell its track's colour and the part it plays, A full, B .. D fainter, its variation beside, silent an empty frame; past the song ADD and END): KNOB 1 the bar, KNOB 2 the lane (SONG, T1 .. T6, SCENE), a track's KNOB 3 its part (past D silent), KNOB 4 its variation, F3 .. B3 paint and step on (silent keys), OCT+ the bar before, OCT- the row's own; SONG KNOB 3 the row's part, KNOB 4 its bars, OCT+ / OCT- a row in / out; SCENE KNOB 3 store / clear; a cell edited mid-row: that bar its own row, rows alike joined after (16 rows: SONG FULL); no format change (song_idx tsrc, tvar). REC on ARRANGE (and SAVE + E5): PLAY if stopped, F3 .. B3 the part on the next bar, SONG REC's take (the ISR as it was) appended to the song as rows, REC again or STOP closes it; the foot red. EDIT > LEVEL, every engine's: GAIN LEVEL PAN and KNOB 4 OCTAVE (TRANS in octaves -2 .. +2, its semitones kept; id 0xEA). TIMELINE and PARTS kept (BYTE has no JAM / TAKE). v1.9.5: the v1.8.1 screens back, every function since kept (Juan, after Minh: v1.8.1's layout easier to perform with and to read, v1.9.4's animation lagging): the header, the cards, the tabs, the panel and the footer as v1.8.1 drew them, its pictures where they were and at their size, its knob feedback (the card turned lit, its meaning in the header), its splash; the knob display (ui_poster.c), its title face (T, Michroma), the scaled and centred pictures and the panels stretched to its rows gone; kept: RADIO's CAPTURE and HARM (drawn as v1.8.1 draws a panel: alien_smp_ui.c xa_cdraw, xa_hdraw), RADIO in tune, v1.8.2's crash fix, EUCLID a modifier and reversible on a factory pattern, CLAY's punch-ins, ARP OFF's staircase, JIANT FM V10.9.16's four (a section's first page, REC on every roll page, EUCLID on a pattern, COUNT-IN 1 BAR), GLO > MIDI OUT (its page as v1.8.1 draws a page without a picture: its name large, the scope), the new piano roll (SEQ > STEP and every roll page, in the lens panel); GLO > MIXER and BUS SENDS v1.8.1's again; 2026-12-14 v1.9.4: the knob display rearranged (Juan: "the parameters at the top, the animations a little lower without touching the edge, the parameter turned grows in its place and the others shrink in theirs"; ui_poster.c pz_knobs, pz_frame, pz_pic): under the top line (rows 0 .. 25) the four knobs, each its value over its name (rows 26 .. 85; the value L scaled to 16 px, its unit small after it), the knob last turned THEME; a knob turned widens its column in place (108 px, its value up to 30 px, its name 13 px) while the other three narrow (44 px, their words smaller), the widths gliding there and back (at once under MENU > ANIM OFF), for 3 s after the last turn: the big value over the foot gone; every page's picture below the knobs (rows 86 .. 239), HOME's, each engine's EDIT 1 and DRUM-W's kit too (no picture a background, none under a word: gfx_cut and vis_full gone), 7/8 its size in the middle of its area, its first 3 rows and its last 4 clear, 15 px from the sides; DRUM-W's PLAY its four knobs (WT POS MORPH DECAY STRIKE) in the strip as every page's (ui_draw.c draw_columns: v1.9.3 showed none); the foot strip gone (the group's name on the top line says the page); tests/overlay_rows_test.c: nothing but the knob display's strip in rows 0 .. 85, no picture pixel in the screen's outer 3 px; 2026-12-13 v1.9.3: JIANT FM's knob display as FM Studio's emulator shows it (Juan; FM V10.9.15's draw_vis_over, V10.9.17's vis_full; ui_poster.c pz_over): HOME, each engine's EDIT 1 and DRUM-W's kit the whole screen under the words, every other picture in the band between them (rows 26 .. 173); the top line the page's group on the right in FM's title face (T: Michroma, thin and wide, THEME), the engine's name left of it where room is left, the track and BPM small between; the foot the four values (B, FM's M) over their names (B spaced 2), the knob last turned THEME; no word in the picture the top line or the foot says (the page's name large, HOME's tempo, LFO's line, PLAY's mode and GLIDE, FOCUS's knob, SENDS' levels, DIST's type, DELAY's time, SLICER's settings, HARM's FOLLOW, CHORD OFF, MIXER's dB, BUS SENDS' levels); GLO > MIDI OUT (Juan; JIANT FM V10.9.18): KNOB 1 the track, KNOB 2 its MIDI OUT channel (1 .. 16; each track's own, T1 1 .. T6 6, by default and in every older setting), kept with the settings (TRIO's retired favourites row, bytes 8 .. 13), the channel changed only as a message leaves by USB or Bluetooth (usb.c mo_route), never in the sound's code; (2026-12-12) JIANT FM V10.9.13's knob display (the owner's "option A"): the page's picture large, over it the top line (the engine's name in L, the page's group in THEME, the track and BPM small) and the foot (the four knobs' names always, spaced; at rest their values small over them, all four; a knob turned its value large with its unit and name, for 3 s), a toast under the top line; on every page whose knobs edit its parameters (SAVE, SEQ's pages and the drum grid, PATTERNS, SONG, EUCLID, LOCKS, CLAY, PUNCH, TRACK GEN, TOOLS, LIVE, HOME's among them; the menu, the layers, the dialogs, NAME, the count-in and MENU > LARGE their own), every page's picture between the top line and the foot, rows 24 .. 173, nothing under the words (the owner's test of v1.9.3: tests/overlay_rows_test.c), DRUM-W's kit, pads, curves and levels, HIVE's modes and SCL's sphere fitted to those rows, as large as they hold; the rest rotation and both posters (Swiss and live) gone; SEQ's piano roll redesigned (its rows fitted to the notes, round bars as bright as their velocity, a note's TIEs one bar, faint rows with the C's and the root's stronger, faint beats, the cursor's column tinted, the playhead a line with a glow; the keys' strip and the bars' strip gone) and SEQ > STEP the roll again, under the words; JIANT FM V10.9.16's four: a section's button from another section opens its first page (EDIT 1, SEQ STEP, GLO MIXER ..; HOME and SAVE the page left, SAVE . OCT+ . OCT+ still saves), REC stopped writes the steps on every SEQ page with the piano roll (not CLAY; KNOB 1 and ARP of the entry too), EUCLID takes a factory pattern as the sequence (each value back, the pattern as it was), COUNT-IN 1 BAR once for everyone (ui.c prefs_update 11; later choices kept); 2026-12-12 v1.9.2: JIANT FM V10.9.15's DRONE CLAY punch-ins: with CLAY ON and KEYS ON, D4 OCT- and E4 OCT+ (the FX layer's punch-ins) are those punch-ins on the CLAY track alone while held, no note (clay.c clay_pk, pfx.c PF_CLAY; FM's 1/2 TEMPO STUTTER ATK+ ARP RANDOM LOOP are BYTE's formula operators or have no room in the RAM code: they stay notes); the other keys play and strike its MOD as before; 2026-12-12 v1.9.1: RADIO's CAPTURE page (EDIT 3/9: START STEP LENGTH of a loop of the station's song, SLOT; a white key stores it, a black plays it) and HARM (FOLLOW: the station in the project's ROOT and SCALE, FREE: each song its own key; the project's chunk), both in the big-text rest look and on the live poster; RADIO in tune (REF06 and REF01 at A 440, MEL02's lead over its own chords; TECHNO's and BRKCOR's lead heard); v1.8.2's crash fix: x / 3 in RADIO's voices through core.h's mul64 (xa_sdiv3: bass06, the REF06 snare, the REF02 kick), a RADIO function with a 64-bit multiply inlined beside a load fails the build, a 15-minute soak of the radio under the sanitizers (tests/radio_soak_test.c); the sound's layout re-pinned; 2026-12-11 v1.9.0: the value pages' two looks, the owner's pick of the mock-ups (ui_poster.c): at rest VISUAL FIRST (the header, the engine's and the sound's names large, the page's visual, the value last turned large with its label, the page's name and place; a name the top cannot hold said whole below), a knob turned the SWISS POSTER for 3 s (a THEME column: the track's number giant, the engine's name and a long sound or project name upwards, whole; the visual halved without its words; the four knobs as rows, the value large); the lists, grids, menus and dialogs as they were; EUCLID a modifier of the user's sequence (JIANT FM V10.9.08: STEPS ROTATE HITS work on the copy it took, every value back gives the sequence as it was; eu_mod / eu_fit in the second code segment); 2026-12-10 v1.8.1: DRUM-W's REF KIT, each pad one of the RADIO's drum voices (REF06's, REF01's, REF02's kicks, snares, hats) as the radio plays it, bit for bit at TUNE DECAY COLOR 64; a pad's TABLE A past the tables picks any of the ten; old projects as they were; the top's words as big as they fit (the owner: "everything as big as possible"; ui.c UI_LEGIBLE): the header's name, OCT's number in M, OCT and the load in B (Inter Tight Bold), the tab row the group's name in M and a dot a group, the cards' labels in B (else S), the lens footer in B, and a name the header cuts said whole on the footer; DRUM-W's pages in the violet of the owner's RADIO (JIANT's #B870FF; #7A3CC8 on WHITE) whichever track it is on and in every palette (gfx.c ux_dw_look), its kit at rest each piece its colour on the heat ramp as RADIO's TERRAIN, its knobs' tags in B and values in M; 2026-12-10 v1.8.0: RADIO is the formula radio played as a sampler (v1.7.0's ALIEN), engine 18: an old RADIO, FUNC, DRUM-F or v1.7.0 ALIEN part loads as it, its captures kept; the old composer radio (radio B, alien_comp.c, eng_alien.c) removed, its scenes and its tests with it (the tests' songs: tests/song_fixture.c); 2026-12-09 v1.7.0: ALIEN, a synthetic radio of formulas (MATH's machine, the owner's references ported) played as a sampler: 18 genres as table rows, song forms and transitions, no song repeated over RADIO ONs, captures of 12 B re-rendered bit for bit, chops as voices that never touch the transport, GATE / 1SHOT, choke, SLICES, PITCH, REC without TIE; the composer named RADIO (engine 18); 2026-12-09 v1.6.1: ALIEN radio B, each station its own palette (the owner: "the same four sounds in other patterns"): its kit of four the style's, each role's sound of four (its engine's presets, measured without chirps), its own design (decay, release, filter, resonance, drive); 2026-12-08 v1.6.0: ALIEN radio B: the radio composes and the system's engines play it (8 styles, loops of sections, captures as style+seed), the old ALIEN voices removed; breakcore remade; tuning stops, marks UNDO, writes the station once the dial rests and plays it from row 0 under the static, KEEP keeps it, RADIO OFF brings the project back; the radio's parts' note-ons a 64th of a step apart (CPU), the kick on the key's root, the sub under 60 Hz, drum bars and the lead's unit repeating, every note in the key; ALIEN WRITE and its card gone; its tracks ordinary tracks (a mute kept over the song's rows, REC writing nothing for the captures, the ALIEN part made another engine or another project opened: the radio off, every note let go); a project's MICRO 64ths no longer read as the macros' block; 2026-12-08 v1.5.1: leaving ALIEN (an engine, a sound, a project) no longer leaves its radio's note held on the next sound; the installer finds an official V15 as JIANT FM's does; SWARM's MODE >T1 .. >T6, its notes on another track (JIANT FM's); 2026-12-08 v1.5.0: the new ARP (harmonic euclidean + its timbre MOD, two pages), ALIEN's radio at once on its downbeat (v1.4.9), SCL > SCENE removed; JIANT FM's eight ARP modes SPIRAL SKIP MIRROR BOUNCE STAIR CHAOS TRIAD SHUFFL (its arp_core.c / .h as they are); the ARP: harmonic euclidean, and its timbre arpeggiator (MOD), on two pages; ARP: MODE HITS STEPS OCT (UP DN CTR), MOD: RATE GATE DEST AMT, OCT+ held ROT SRC E2 SWG, the ARP button tapped twice HOLD; HARM INV STACK appended; HITS 0 and AMT 0 the ARP of before (arp_core.c, JIANT FM's core too; the project's 'A' 'P'); 2026-12-07 v1.4.9: the ALIEN radio at once (each start built whole on the main loop and taken by the audio in a block: no choke-then-wait silence; the static from the dial's first block; a station tuned in on its next downbeat with its kick, its chord struck, its pads in: no dead lead-in; captures from their bar's downbeat, ALIEN WRITE's sections a hit on step 1), its per-block code lighter (in RAM, a quiet singer not run), DENSITY at the next step; AL_VER 6: a groove that repeats, chords over G3, the kick in the key, a call's motif again; 2026-12-07 v1.4.8: HOME's mini generator (EUCLID ideas on every track, random sounds: OCT+ held on HOME an idea, OCT- held the one before; gen_mini.c), dead code of FUNC and the retired engines removed; 2026-12-07 v1.4.7 beta: ALIEN at the references' level (the ref ports' laws in the radio and ALIEN WRITE: one swept-sine kick, SNAP, METAL, the cubic sidechain, far 9th pads, the sub, ghosts and 32nds, IDM 160 .. 176), each song its FX, sampler cuts, the formula voice's first-order hold; 2026-12-07 v1.4.6 beta: the new HIVE, the body (CUERPO), with STRINGS as one of its materials; merged with v1.4.5; 2026-12-07 v1.4.5 beta: the retired engines' leftovers out, ALIEN WRITE's sounds and composition (AL_VER 5), the CPU of a LIFE chord (its captures spread, the split giving core 1 a dear part); 2026-12-07 v1.4.4 beta: the minimal look (fewer frames, brackets, ticks and numbers; THEME knobs, black panels); 2026-12-07 v1.4.3 beta: ALIEN the only song generator (RADIO ON / OFF, ALIEN WRITE), SEQ EDIT from JIANT FM, the new look (BLUE GREEN NAVY, JIANT EAR's round face, the HUD on the focus); 2026-12-06 v1.4: the release of v1.3b8 .. v1.4b3 and v14c .. v14j: ALIEN the generative radio with its captures (FUNC and DRUM-F retired into it), DRUM-W SNARE KICK CURVE, WAVE XOR3 OCT3, GLO > GLOBAL ENVELOPE, the tails' low bits kept (tailfix), HOME > EYES in VIS's place (VIS and SAVER retired, FELUCCA_VIS 0), ALIEN's A2 and HIVE's H2 panels, the emulator's MIDI and record bar; 2026-12-05 v1.4b3, wavetables 6 slots, seg2 40 KB (the owner: "Baja las tablas a 6 como en FM"; the version string as v1.4b2): the user wavetables U1 .. U6 in sectors 2 .. 7 (0xD2000 ..), the directory's format the same eight entries (a downgrade to v1.3 needs nothing); a table v1.3 left in U7, U8 or in sectors 0, 1 dropped from the directory at the first power-on (the loader writes the segment over those sectors before: it cannot be moved; Studio keeps the .jwt), a project naming one "U7 ?" and its formula; WT_LIST and INFO's 'T' say 6; the second code segment 0xC8000 .. 0xD1FFF (40 KiB, was 32), ALIEN's composer (al_gen) back in it behind bt_hw_seg(), GEN's gidm_edit gbass_tone with it; 2026-12-05 v1.4b2: ALIEN's sound range (breakcore, gabber, speedcore, glitch and IDM edits, drill n bass, noise walls, deep ambient, field radio; odd meters, polymeters, euclid, ghost clouds; choirs of 3 .. 6 voices, chants, vocal chops; drones walked slowly; MOMENTS: a section another character) and its approved knobs (RADIO: DIAL CLIMATE WEIRD VOICES, SIGNAL: WORLD DRIFT DENSITY SPACE, each a word; STATIC the radio's own; a project of before has its old knobs moved over), its snare a body and wires; DRUM-W's SNARE page (BODY TUNE WIRES LENGTH, 0 0 the snare as before bit for bit, the project's 'D' 'Y'); 2026-12-05 v1.4b1: v1.4a1 as approved by the owner ("implementalo tal cual"): ALIEN's stations generated songs (28 styles on the dial's ring, form, progressions, motifs, grooves), the formant singer and the DJ, captures played as symbolic samples (song + position, bit-exact restarts), the release a choke (3 ms, the FX returns too); 2026-12-05 v1.4a1, the owner's approved design: ALIEN, the generative radio (eng_alien.c), engine 18: one dial, each station a whole 128 B state (sound MUSIC VOICE NOISE DRONE or a mixture, its filter and envelope, sends, 2..4 MOD routes, 1..2 motion lanes, 16 steps with chance ratchet conditions RAMP degree locks; BIAS WILD WORLD STATIC CORRUPT LAYER AIR), voices in earthly-like or invented languages (formant speech), all pitched material in scale degrees; the 16 whites its captures (hold + DIAL, release), the blacks SEEK BLEED CORRUPT FREEZE EVOLVE KEEP UNDO BIAS SHIFT; the captures in the parts' COMB lines and the project ('A' 'L'); FUNC and DRUM-F retired (their recipes, renders, live play, pages, presets and the bank's FUNC formulas out), a FUNC or DRUM-F part of before plays as ALIEN; 2026-12-05 v1.3b8: v1.3b4 .. v1.3b7 together on v1.3b3 (ROOM, user wavetables, LIFE, EXT), the sound's pinned layout kept from v1.3b3 where it did not change; 2026-12-04 v1.3b7: EXT back (the owner: "AUDIO IN and SWARM, people ask for them"), engine 15 as before BYTE 0.16 (eng_input.c: SOURCE IN 1 IN 2 1+2 STEREO, the USB audio input through a part, THRU or KEYS, GAIN GATE WIDTH RING BITS RATE; SOURCE SWARM, the Bluetooth devices around as a drone and a melody, FELUCCA_SWARM 1, EDIT > SWARM / SWARM 2), last in the picker and in PROGRAM CHANGE's order; its state in the pool, its meters and SWARM's pages in the second code segment; a project's engine 15, MATH's from 0.16 to v1.3b3, EXT again; 2026-12-04 v1.3b6, the owner: "I want to replace our LIFE with JIANT FM's LIFE"): HOME > LIFE is JIANT FM's (V10.8.64, life.c): FILTER TIMBRE STEREO FX, each track moved by the others' sound (the one before it in the ring most; a kit's hits close, a voice's open), all 0 off bit for bit; TIMBRE the formulas' exchange on MATH FUNC WAVE DRUM-F (formula_life.c, NUM FRAG LINK at the old defaults), DRUM-W's COLOR, HIVE's shape; each track's LIFE scales it; the project's 'L' 'F', an old 'X' 'L' read as TIMBRE; 2026-12-04 v1.3b5: user wavetables, phases 2 and 3 of the owner's approved design (web/wavetables/DESIGN.md): 8 slots U1 .. U8 (32 frames x 128 points, 8-bit, the .jwt record) in 0xD0000 .. 0xD7FFF, a directory A/B at 0xDA000 (wt_store.c, the second code segment), sent, listed, deleted, renamed, moved and read back by JIANT Studio's converter over the editor protocol 1.7 (WT_LIST .. WT_GET, 101 .. 106, editor_wt.c); WAVE A = U1 .. U8 after the 16 formulas (wt_play.c: the frames built from the stored ones, LUT and gain, as the converter's preview; read straight from the flash where WAVE has no frames), DRUM-W TABLE A / B and FUNC's wt(16 .. 23) the tables' DRUM-W rows; a table missing or not the music's "U3 ?" and its formula (U3: the third); a project keeps its tables' ids ('W' 'T'); GEN and the dice never pick one; 2026-12-04 v1.3b4: JIANT FM V10.8.81's ROOM (fx.c rev_room, one kernel for ROOM / MOD / WIDE at half the rate: the send's lows out, two input allpasses, the 4-line network over the whole ring with SIZE (room_block: SIZE's room glided, the lines moved by smoothed noise, RATE how often), mid-line taps, stereo always; ROOM's MOD knob DIFF; the right side the left's negative, fx_sr gone); 2026-12-04 v1.3b3: the second code segment (src/seg2.c, flash 0xC8000..0xCFFFF, the first half of the old songs 7-8 reserve; 0xD0000.. kept for user wavetables): the editor protocol's commands and pushes and GEN's generators run from there, out of the app slot; written by the update loader (c2.bin), checked at power-on with the Bluetooth segment (bt_hw_seg: FLASH PART MISSING / REINSTALL when it is not this build's); 2026-12-04 v1.3b2: v1.3b1 on v1.2.1 (SAVE > PROJECT and DELETE with no whole song index in the flash no more "SAVE INDEX ERROR", song_save.c song_saved_index; FX > EQ's curve redrawn while stopped); 2026-12-04 v1.3b1: DRUM-F a classic drum machine, the owner's approved design phase 1 (funcplay.c df_note df_run): its kits play their steps as DRUM-W's (seq.c: the 8-lane grid on SEQ > STEP, lane modes, chance; REC writes hits and accents, knob turns automation), 8 sounds KICK SNARE CLAP HATCL HATOP TOM RIM PERC (the last four their parent's knobs), the keys its sounds (F3 .. F4, G4 .. G5 accented) and FUNC KEYS' blacks (x2 x4 x8 MUTE ACC STUT REV GLITCH CHAOS; FILL and VAR B out for flash), CLAY's card; its pages KIT SOUND (the sound a key picked) GROOVE BREAK, MORE; its dead knobs gone (ROOT RUN STEREO MOVE VOICES CHORD PITCH SHAPE); its 16 recipe texts out of the bank (kits euclid seeds); 2026-12-04 v1.2: the release of the betas v1.2b1 and v1.2b2 below, with DRONE CLAY's keys as JIANT FM V10.8.79 (clay.c clay_kb: with KEYS ON a key plays its note and strikes the MOD the CLAY pages chose; REC writes the strike on that MOD's line, 32 steps of its RATE, which plays instead of its EUCLID, EUCLID turned erases it; the project's 'C' 'K'; the gesture banks on OCT, the degree keys and the MOD / LATCH / x2 / INV keys gone; a FUNC or DRUM-F part's keys FUNC KEYS'), CLAY ON clean (no EUCLID), and v1.1.2's CLEAR (DRONE CLAY reset whole) with the owner's QUANT WHITE (a black key through to CLAY's KEYS) and double-hit fixes, the card REC / LINE / EUCLID; 2026-12-02 v1.2b2: FUNC KEYS hits and modifiers (funcplay.c, the owner: "the keys hits and modifiers, recorded as sequences, stacked on a step"): no sections, the whites F3 .. F4 the HITS 1 1+ 2 2+ 3 3+ 4 4+ (the bar's eighths), G4 .. E5 the ratchets x2 .. x8, the blacks ACC MUTE SWAP UP DOWN STUT REV GLITCH; held at once, OCT- LATCH, OCT+ ERASE while recording; recorded onto the steps (step_t hit and lane modes 4 .. 7) by REC Q's snap; FUNC's panel the steps' events and the measured level (ui_byte.c hud_func), the keys a strip while held; REC Q on recorded note lengths too, REC + C4 QUANT; DRUM-F, a drum machine of the formulas (FUNC's machine on 16 drum recipes: KICK SNARE HAT PERC lanes, each its level TUNE DECAY SWEEP; GLITCH HUMAN FILL ACCENT; engine 19, appended); flash freed for it: the Bluetooth segment for size, WAVE's formulas and two tip tables packed, DRUM-X's formula-lane leftovers gone (their project blocks written as zeros, skipped on load), songs 7-8's retirement no more said; 2026-12-01 v1.2b1: a new palette, FUNC's twenty recipes by number (1 .. 20, each a layer of the owner's references on one 4-bar root cycle; sx() sq()'s strings in the program's pool), 16 FLOAT and 16 BYTE bank formulas replaced; FUSE (was BANK, FUNC's default: A and B from 1 .. 65, recipes or the bank's), the layer on the SCALE key; MATH BYTE / FLOAT MORPH (ALGO B, MORPH); DRUM-W WT POS (was FEEDBK) and the SEND page (BUS AMOUNT, the kit's TONE); GEN's genres JAZZ, IDM AMBIENT, IDM WEIRD, KRAUT, NEO CLASSIC, ELECTRO METAL, DREAM POP and the 303's procedural line retired (flash); FORM 18 a recipe again (v1.1.1's alias to JUST gone: an old 18 plays the new 18); 2026-12-01 v1.1.1: cpufix, FLOAT's FEEDBK a run each 8 samples, FUNC's per-sample code in RAM, WAVE's table switch a shorter hold; FUNC's AMBIENT (FORM 18) retired, its projects JUST's; 2026-12-01 v1.1: the release of the betas below (v1.1b1 .. v1.1b12) with SPEED (MATH's t and FUNC's beat time 1/256X .. 16X, eng_lofi.c spd_q16) and the sound's code at v1.1b9's addresses (tools/audio_layout.txt, the clickfix rule); v1.1b12, USER: the formula generator with mixed seeds (usergen.c) in the old USER generator's place: MATH WAVE USER's EDIT > USER page, SEED A, SEED B, MEZCLA, MUTA (B and MUTA in the part's P_DXIMG P_MORPH, saved with it); OCT+ there FIJAR (the formula heard the part's own text); a project of before: its USER parts a new formula from the same SEED; FLOAT USER, SEED C D, the roles' owners, RAREZA and FUNC USER (usergen_func.c, its packed templates) built and tested on the host, not in this image (no flash); 2026-11-30 v1.1b12: FUNC's sound-design library, the owner's approved design (fvm_lib.c: 27 calls, OSC ENV SEQ FILT SAT SPACE SMP, in fixed point; a program using them at 22 kHz and a block at a time, its state in the part's COMB line, silent under COMB / METAL; the FORMULA EDITOR's KNOB 3 / 4 browse and insert them; FUNC's ph lp hp a block at a time too, the same samples); v1.1b11: MATH's TIME as JIANT FM V10.8.77's, on its own page (EDIT > TIME: TIME, RTRG, CAOS): LOCK the new default (the slow time, the rhythm, at C4's pace whatever the key; at C4 the same as KEY), KEY (was UNSYNC), SYNC, FIJO; a factory preset loads LOCK, every project and sound of before KEY as it was (core.h P_KEY: LOCK -1, which a firmware before it reads as KEY); v1.1b10: 6.8 KB of flash freed, the boot's RAM code packed by boot_bz (tools/bzblk.py), not LZ4; nothing else changes; 2026-11-29 v1.1b9: HIVE redesigned, a swarm of four strings you strike or bow (eng_hive.c: STRING DECAY TONE STIFF BITE, TOUCH STRIKE BOW PLACE HOLD, COLONY TUNE SWARM BLOOM TIME, MOTION; DECAY the same T60 at every pitch, SELF past 100; BITE inside the loop; twelve presets; GEN its pads and textures; old projects and sounds converted: the project's 'H' 'V', upreset.c UP_HV_MARK); v1.1b8: FX > OTT, JIANT FM V10.8.72 / V10.8.73's extreme law (fx.c ott_block: up toward -18 dBFS to +36 dB, 20:1 over -22, both bands driven into the soft clip, the block's own peaks read first; DEPTH 85 .. 100 the dubstep zone); 2026-11-28 v1.1b7: FX > GATE, the reverb's and the delay's GATE (as JIANT FM V10.8.44 / V10.8.74: REVERB's third page, KNOB 1 REV, KNOB 2 DLY; OCT+ held + KNOB 4 on REVERB / DELAY; the project's 'G' 'T'). v1.1b6: DRUM-W's PLAY the kit in blue wire, heated, inflated and bent by its hits (ui_dx.c dw_play_panel), no toast over it (the header says it); v1.1b5: DRUM-W's PLAY a live radar, the whole page (no cards: ui.c dw_full), OTT kept at DEPTH 0, GEN's OTT on the electronic genres (gen.c gen_ott), OTT at 100 brutal (fx.c ott_block), the emulator's GEN log cleared past its count; v1.1b4: pages without a picture named large (page_big), the knob turned said whole on the footer (knob_line), OTT smashed at 100, the editor's special ids (INFO 44 01 bit 4); v1.1b3: FX > OTT, a track's light two-band upward / downward compressor (fx.c ott_block); v1.1b2: JIANT Studio's protocol additions (editor protocol 1.6: the project library, the whole step, a song row's scene, MOD AMT -128..127); 2026-11-27 v1.1b1: the beta with VIS (core.h FELUCCA_VIS 1, VIS mid); 2026-11-27: the first release, without the visual generator (core.h FELUCCA_VIS 0): WAVE frames / unison / warps / WSEQ, MATH LOOP on the bar in TIME SYNC, FUNC its own engine with its recipes and BANK, HIVE, GEN RADIO / MOOD / JAZZ, SCL > HARMONY, PARTS STATE, the exact sequencer clock and RESYNC, GAIN on every engine, overload relief, MENU > DISPLAY > PANEL; v0.16 2026-11-19: DRUM-W, FORM 3 on FORM 1's states; v0.14: light CPU, FORM 2; 2026-11-15) JIANT BYTE v0.1: forked from JIANT FM V10.7.37 (its history: the git log, and JIANT's FELUCCA_VERSION comment there); the name, the storage magic (storage.c ST_MAGIC), the menu's title and the Bluetooth name its own (JIANT-BYTE.md, phase 0) */
#endif
#ifndef FELUCCA_SMK_FLASH
#define FELUCCA_SMK_FLASH 0      /* (SMK-37, docs/SMK37.md) 1: settings / projects / updates on the SMK's flash (its
                                  * own part 0xEB6014 only, the SMK map); 0: RAM-only, nothing is ever written */
#endif
#if FELUCCA_SMK_FLASH && !BOARD_SMK37
#error "FELUCCA_SMK_FLASH is the SMK-37's"
#endif
#if FELUCCA_OTA && !FELUCCA_FLASH
#error "FELUCCA_OTA needs FELUCCA_FLASH"
#endif
#if FELUCCA_BT && !FELUCCA_FLASH
#error "FELUCCA_BT needs FELUCCA_FLASH"
#endif
#ifndef FELUCCA_SEG2
#if BOARD_SMK37
#define FELUCCA_SEG2 FELUCCA_FLASH   /* (SMK-37) the second code segment in the app area's tail, flash 0x93000
                                  * (hal/fm1_flash_map.h FL_SEG2_*, inside flash.bin: no Bluetooth segment there) */
#else
#define FELUCCA_SEG2 FELUCCA_BT  /* (v1.3b3) the second code segment, flash 0xC8000 (src/seg2.c): cold code out of the slot */
#endif
#endif
#if FELUCCA_SEG2 && !FELUCCA_BT && !BOARD_SMK37
#error "FELUCCA_SEG2 needs FELUCCA_BT (bt_hw.c bt_hw_seg checks both segments)"
#endif

/* ------------------------------------------------------------- HAL --- */
#include <stdint.h>
#include "fm1_time.h"
#include "fm1_sys.h"
#include "fm1_power.h"                  /* (V10.11) the stock supply setup (main.c, before the rails) */
#include "fm1_irq.h"
#include "fm1_guard.h"
#if FELUCCA_DUAL_CORE
#include "fm1_multicore.h"
#endif
#if BOARD_SMK37
#include "smk_input.h"           /* (SMK-37) keybed, pads, buttons, knobs, LEDs; it stands in for fm1_adc.h too (PB6 is
                                  * the SMK's LCD clock: fm1_adc.h must not run there) */
#else
/* (V10.6z5) the velocity diagnostic (src/vel_diag.c; off unless asked for): the scan's samples of rows PA7 / PA8 */
static void vd_sample(uint32_t col, uint32_t rowbit, uint32_t v, uint32_t driven);
static int vd_drive(uint32_t col, uint32_t rowbit);
#define FM1_INPUT_ANALOG(col, rowbit, v, driven) vd_sample(col, rowbit, v, driven)
#define FM1_INPUT_DRIVE(col, rowbit) vd_drive(col, rowbit)
static void vel_note_on(uint32_t k);     /* (V10.6z6) a key's press: its velocity, or its wait (src/vel.c) */
#define FM1_INPUT_NOTE_ON(k) vel_note_on(k)
static void vel_tick(void);              /* (V10.7.10) a press's wait bounded in scan ticks (src/vel.c) */
#define FM1_INPUT_TICK() vel_tick()
#include "fm1_input.h"
#endif
#include "fm1_timer.h"
#include "fm1_audio.h"
#if !BOARD_SMK37
#include "fm1_adc.h"
#endif
#include "fm1_lcd_hw.h"
#include "felucca_tables.h"      /* generated by build.py (tools/gen_tables.py) */

/* ----------------------------------------------------- base, display --- */
#include "libc.c"
#include "lcd.c"
#include "gfx.c"

/* ----------------------------------------------------------- sound --- */
#include "core.h"
#define MATH_PUBLISH_LOCK() fm1_irq_off()
#define MATH_PUBLISH_UNLOCK() fm1_irq_on()
#include "engines.c"             /* dsp.c, the eng_*.c files, the factory patterns */
#include "params.c"
#include "mod.c"               /* the modulation matrix, used by voice.c and fx.c */
#include "voice.c"
#include "slicer.c"              /* the SLICER, one on a bus (JIANT 0.6.3), used by fx.c */
#include "fx.c"

/* ------------------------------------------------- MIDI, sequencer --- */
#include "usb.c"
#if FELUCCA_UART
#include "midi_uart.c"
#endif
#include "song_chain.c"
#include "seq.c"
#include "audio.c"

/* -------------------------------------------------------------- UI --- */
#include "panel.c"
#include "ui.c"
#include "menu_items.c"          /* MENU's rows and settings (ui_menu.c, editor_menu.c) */
#include "icons.c"               /* the parameter icons' names, the track cushions, used by ui_draw.c */
#include "ui_graph.c"
#include "ui_draw.c"
#include "ui_menu.c"
#include "ui_input.c"
#include "ui_layer.c"              /* the quick layers (FX GLO SCL EDIT REC held; SEQ TOOLS: ui_tools.c) */
#if BOARD_SMK37
#include "smk.c"                   /* (SMK-37) the SMK's own controls: keybed, pads, banks, faders, wheels, pedal, LEDs;
                                    * its velocity is the HAL's (hal/smk_input.h), not vel.c's (the FM-1's carbon pills) */
#else
#include "vel_diag.c"              /* (V10.6z5) the velocity diagnostic (editor.c VEL, main.c, console `vel`) */
#include "vel.c"                   /* (V10.6z6) key velocity and pressure (seq.c keyboard_block, kx_block; MENU) */
#endif

/* --------------------------------------------- storage, update, editor --- */
#if FELUCCA_FLASH
#if FELUCCA_DUAL_CORE
#define FL_PARK() fm1_mc_park()  /* (0.9.9-stab) core 1 out of any job before the flash goes off (hal/fm1_multicore.h) */
#endif
#include "fm1_flash.h"
#include "fm1_clk320.h"          /* (0.9.9-stab, as 0.9.12) MENU > SYSTEM > CPU CLOCK 320 MHZ's switch (curist's, MIT; main.c) */
#include "storage_hw.c"
#include "storage.c"
#endif
#include "upreset.c"             /* user presets (RAM mirror; flash with FELUCCA_FLASH) */
#include "project.c"
#if FELUCCA_OTA
#include "ota.c"
#include "ota_hw.c"
#include "editor.c"              /* web editor SysEx (needs the OTA SysEx plumbing) */
#endif
#if FELUCCA_CDC
#include "console.c"
#endif
#include "master.c"              /* the MASTER pot (#137: read before the audio starts) */
#if FELUCCA_SEG2
#include "seg2.c"                /* (v1.3b3) the second code segment's header and check (bt_hw.c bt_hw_seg) */
#endif
#if FELUCCA_BT
#include "bt_hw.c"               /* (V10.12) bt.c's calls into the Bluetooth segment */
#endif
#include "main.c"



