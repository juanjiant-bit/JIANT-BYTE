# JIANT BYTE

**▶ [Try it in the browser](https://juanjiant-bit.github.io/JIANT-BYTE/emu/)** · **[Install](https://juanjiant-bit.github.io/JIANT-BYTE/webapp/installer/)** · **[Web editor](https://juanjiant-bit.github.io/JIANT-BYTE/webapp/editor/)** · **[JIANT Studio](https://juanjiant-bit.github.io/JIANT/studio/?fw=byte)**

**Bytebeat, floatbeat and funcbeat firmware for the M-VAVE FM-1.** Every sound, drum, drone and punch-in is a
formula of time, played on six tracks with a full sequencer, songs and effects.

**Version 1.0** (2026-11-27), the first release. [Release notes](#release-notes).

[![License: GPL-3.0-only](https://img.shields.io/badge/license-GPL--3.0--only-blue.svg)](LICENSE)

![JIANT BYTE on the FM-1's screen: the ORBIT power-on, HOME's orbit of tracks, MATH's formula census, WAVE's phase
orbit, the DRUM-W radar, DRONE CLAY's telemetry, CHORD naming the chord and the DELAY tunnel](docs/byte-hero.png)

> **Before you install**
>
> - Try it in the [emulator](https://juanjiant-bit.github.io/JIANT-BYTE/emu/) first.
> - Before you install it on an FM-1, **back up your music with JIANT FM's editor**. JIANT BYTE keeps its projects
>   apart from JIANT FM's, but a backup is the only safe copy.
> - If something sounds wrong, freezes or resets, please
>   [open an issue](https://github.com/juanjiant-bit/JIANT-BYTE/issues) and say what you were doing (the page, the
>   engines, the track count). MENU > SYSTEM > ABOUT shows the version and the last crash, if any.

JIANT BYTE is a new synthesizer for the FM-1, built on [JIANT FM](https://github.com/juanjiant-bit/JIANT) V10.7.37
(itself a fork of [Felucca](https://github.com/hugelton/Felucca) 1.1.5.1, with the song system of
[SLOOP](https://github.com/isod89/sloop-fm1)). It keeps JIANT FM's foundation (six tracks, the sequencer, songs, MIDI,
USB, the effects, the updater) and replaces the sounds with formulas, from the most tonal and playable to the wildest.

## The emulator page

The **[emulator](https://juanjiant-bit.github.io/JIANT-BYTE/emu/)** runs the firmware itself in the browser, with
sound: the same code as the FM-1, the same screen, the same knobs. Press **Switch on** and play it with the computer
keyboard, the mouse, a touch screen or a MIDI keyboard. It is the best place to learn JIANT BYTE before installing it.

- Write and apply **MATH** formulas in a text box under the instrument.
- Render a backup's song or section as **stems** (one WAV per track, in a ZIP).
- Inside JIANT Studio, the web editor edits the emulator as if it were an FM-1, and Studio records its stems and its
  MIDI OUT.

## JIANT Studio

**[JIANT Studio](https://juanjiant-bit.github.io/JIANT/studio/)** is everything in one page for **JIANT BYTE and
JIANT FM**, from a computer or an Android phone. It finds the FM-1, says which firmware it runs and takes its look
(BYTE's: stars, synthwave stripes, pixel type).

- **Install** JIANT BYTE or JIANT FM. While it writes, every other tab lets the FM-1 go.
- **Edit** the FM-1 or the emulator: every engine's pages, the steps, the mixer, songs, backups (the editor protocol,
  [web/EDITOR_PROTOCOL.md](web/EDITOR_PROTOCOL.md)).
- See the FM-1's **screen** big, full screen on a phone (the screen mirror), with a live guide to the page it shows.
- Play the **emulator** from a MIDI keyboard.
- **Record** the master or the stems as WAV, and what you play as MIDI.
- Find JIANT on **other devices**.

[Try it with a simulated FM-1](https://juanjiant-bit.github.io/JIANT/studio/?mock=1&fw=byte).

[![JIANT Studio](docs/studio.png)](https://juanjiant-bit.github.io/JIANT/studio/?fw=byte)

## The idea

A formula reads the time `t` and returns a sample. **Bytebeat** works on whole numbers, 8 bits at a time: rhythm,
melody and grit come from bit shifts and logic (`t*(42&t>>10)`). **Floatbeat** works in fractions: sines, phases and
filters make tones, pads, bells and textures (`sin(w+sin(w*2)*A)`). JIANT BYTE gives floatbeat the most room, because
that is where the timbres are.

Everything runs on one small formula language, compiled on the instrument and run in fixed point, a block at a time,
on both of the FM-1's cores.

## Engines

The engines, in the PRESETS list in this order (EXT last) (EDIT held + PRESETS jumps to the next engine):

| Engine | What it is |
|---|---|
| **DRUM-W** | The drum kit: eight pads (BD SD CP CH OH TM RS CB), each one two wavetables A and B joined by a STRUCT (MIX, FM, RING, SYNC, FOLD), with its own envelope and LFO moving the position, a body (pitch, sweep, decay) and a filtered noise. The whole kit has FEEDBK (each pad fed back into its own table's phase: clean, warm, gritty, noise), MORPH, DECAY, STRIKE, ATTACK, FOLD, GAIN and CUTOFF. Twelve kits, from 909 CLUB and 808 BOOM to FLOAT KIT |
| **WAVE** | A wavetable synth where each table is a formula: two oscillators A and B, each one of sixteen formula tables; POS sweeps the **FRAMES** the formula draws (read between eight frames a sample, smooth or stepped), **WARP** bends the phase (SYNC, BEND, MIRROR, QUANT, FM) or the spectrum (SMEAR, SKEW, SHEPARD, DISPERSE), **UNISON** up to seven voices (or in octaves, SHIMMER, or fifths, CHORD) with WIDTH and BLEND, **WSEQ** a sequence of frames, MIX and SUB. 29 presets, from SUB BASS and SUPERSAW to SHEPARD and PPG STEP |
| **MATH** | Formulas as voices: **BYTE** (48 bytebeats), **FLOAT** (48 floatbeats) and **USER** (a formula of your own, or one the generator invents). With TIME on **SYNC**, **LOOP** is a musical division of the song's time (4 BAR to 1/32), on the bar |
| **ALIEN** | A radio of generated songs you tune: every dial position a station (28 styles, sung or talked in earthly-like or invented languages), captured on the white keys and played as samples (see below) |
| **EXT** | (back in v1.3b7) An outside signal as a part. **AUDIO IN**: SOURCE IN 1, IN 2, 1+2 or STEREO takes the FM-1's USB audio input (MENU > SYSTEM > USB **IN+OUT** or **STEMS+IN** from a computer, or a class-compliant audio interface on the port with **HOST**) through the part's whole chain (FILTER, DIST, sends, the matrix); MODE **THRU** plays it all the time, **KEYS** only under a note, at its envelope (RING at the note's pitch: a trance gate, a ring modulator); GAIN, GATE, WIDTH, BITS, RATE; the matrix's **FOLLOW** source is its envelope. **SWARM** (SOURCE): the Bluetooth devices around (MENU > SYSTEM > BLUETOOTH **AIR**), each one a voice of a drone with its own timbre, plus a lead whose melody follows how near they are (PROX with a phone connected); with none around the FM-1's own clocks still play it. PLUCK FM MODE IMAGE DRIFT OCTAVE CHAOS, and EDIT > SWARM / SWARM 2: FAR and NEAR (RATE MOVE TONE NOISE MOD), morphed by the closeness. Twelve presets (IN 1 .. CRUSH IN, SWARM, SWARM PLUCK, SWARM CHOIR). The emulator plays your microphone or line input, or a test signal, and simulates a swarm (EXT: AUDIO IN and SWARM, under the panel) |
| **HIVE** | (v1.4.4) A body that something BYTE makes strikes or blows: a MATH formula, **the other parts' sound** (TRACK: the song plays it) or a pad of the DRUM-W kit, into twelve resonant modes (DRUM-W's two-mode snare head made twelve) of a MATERIAL (BAR, BELL, SKIN, PLATE, GLASS, WOOD, BYTES: the modes the formula's own bytes) or into the strings of HIVE before (STRNG: sympathetic strings the keys held tune). BODY (MATERIAL DECAY BRIGHT STIFF), STRIKE (SOURCE, its FORMULA / LISTEN / PAD, GRAIN, LENGTH: past 96 BLOW), TOUCH (PLACE SPREAD BITE, VAR / TUNE). Up to four voices, twelve presets, from GAMELAN and SIMPATIA to PIEL 808 and CHAPA |

**CAOS** takes any MATH or WAVE formula from as written (0) to broken (127): stretches of time folded, jumped, fed
back. **TIME** (MATH's EDIT > TIME page, with RTRG and CAOS) decides who owns the formula's slow time, its rhythm:
**LOCK** (the default: C4's pace on every key, so a key changes only the pitch), **KEY** (the note's: the whole formula
faster up the keyboard, as before v1.1b11), **SYNC** (the song's clock) or **FIJO** (the song owns all of it). RTRG
restarts the time at each note, with any of them. Older projects and sounds keep the TIME they had; the generator uses
SYNC; the CAOS MAX punch-in pushes every formula to 127 while held.

**The generator for formulas.** With MATH on USER, SEED invents a formula and CAOS picks its family. Each one is run and
judged before it plays (silent, stuck or DC-only formulas are thrown away). MUTA mutates it or crosses it with a
factory formula. The same knobs always give the same formula.

**Every synth engine** has a **GAIN** (EDIT > MORE KNOB 4, 0 to +12 dB, clean into the soft knee); DRUM-W keeps its
own. The filter's **KEY TRK** has a step past 100 %, **NOTE**: the cutoff on the semitone and the resonance's peak on
the note played.

### ALIEN (v1.4)

A radio you tune, of songs made by formulas. One continuous dial (DIAL, 87.5 to 113.0): every position is a station,
and a station plays **songs**: a style from a ring of 28 (ambient, drone, dream pop, synth pop, disco, house, deep
house, dub, dub techno, minimal, techno, hard techno, EBM, electro, breakbeat, drum & bass, IDM, chip, hip hop, lo-fi,
jazz, bossa, folk, cumbia, reggaeton, phonk, industrial, field radio: neighbours related, far ones apart), a tempo, a
key and mode, three functional progressions (verse, chorus, bridge: the bridge ends on the dominant, the chorus lands
home), a form (intro, verses, choruses, pre-choruses, bridges, breaks, builds, drops, solos, an outro, in phrases of 4
and 8 bars), an arrangement that builds and drops, the genre's groove (GEN's drum maps and bass archetypes), and a
melody of motifs (a call and its answer, sequenced on the chords, half and full cadences) played or **sung**. The
timbres are formulas (WAVE's, drawn into the part's table) and a MATH bank formula plays the textures and the leads of
chip, IDM and noise. When a song ends the station plays its next one.

- **Voices**: a formant singer (a glottal pulse, five formants, the phonemes' targets, plosives, fricatives, nasals,
  taps, vibrato, scoops) sings the melody's syllables in an earthly-like language (Spanish-, Japanese-, Slavic-,
  Arabic-, Hindi-, Mandarin-, Swahili-, Finnish-like) or, with WORLD up, an invented one; TALK stations have a DJ
  speaking (phrases, stresses, questions) through a broadcast's band over the song.
- **The knobs** (named in Spanish on the device), each value a word: **RADIO** DIAL, CLIMA (CALMO .. BRUTAL), RAREZA
  (NORMAL .. ALIEN), VOCES (NUNCA .. COROS); **SENAL** MUNDO (TIERRA .. ALIEN: the languages), DERIVA (the radio changes
  station on its own), DENSIDAD, ESPACIO. STATIC is the radio's own: now and then the signal fades, drops out or a
  neighbour bleeds in.
- **Harmony**: with a SCALE the songs follow it (SCALE: FOLLOW); with CHR each song has its own key.
- **Captures**: the 16 whites, **played as samples**: a capture is the song and its place (section and bar), 128 B,
  saved with the project. Press: it plays from there, the same sound every time. Release: it **chokes** (3 ms, its
  sends and the FX returns with it). **OCT+ held + a white** records what plays into it, **OCT- held + a white** erases
  it. **CAPTURA / CAP EDIT**: SPEED (x1/2 .. x2), BEND, TRANSP, SEND, START and KEYS (**SLICE**: a white its capture;
  **CHROM**: every key plays the chosen capture, chromatic); on the sequencer a white is a step's note. The blacks:
  SEEK< SEEK> BLEED CORRUPT FREEZE NEXT SONG KEEP UNDO CALMAR AGITAR SHIFT. **RADIO** (CAPTURA KNOB 2, or SHIFT + NEXT SONG): OFF, the radio is
  quiet and the part is a sampler of its captures (they sound the same as with it ON); an empty white held previews the
  dial's station from its start and captures it on release.
- **The panel**: a dial of sigils (the 28 styles on a ring the beat and STATIC warp), the syllable sung written in the
  station's own script, the parts as moons, the captures as their stations' sigils, "RADIO ALIEN 104.7" over it.

## The generator and the harmony

- **ALIEN WRITE** (v1.4.2; ALIEN is the only song generator, GEN's pieces and its screen retired): **SHIFT + KEEP** on
  an ALIEN part (or **HOME + SELECT**) writes what the radio plays into the other tracks: the station playing (RADIO ON)
  or the capture played last (RADIO OFF). It transcribes, it does not compose again: the drums, the bass, the chords,
  the lead (and what is sung) and the arp, step by step, each section's first four bars into A..D and a row each
  section, the tracks muted where the radio had that role out. The card: KNOB 1 SCOPE (SONG: sections and rows, a
  draft; LOOP: the section now into the tracks), KNOB 2 ROLES (3 drums bass chords, 4 + the lead, 5 + the arp; v1.4.3: a
  role the station never plays gets no track, and the card says why one is missing: NO LEAD/ARP ON THIS STATION or NO
  TRACK FOR LEAD/ARP (TRACKS 6)), KNOB 3
  INTO (FREE: empty tracks only; ALL), (v1.4.3) KNOB 4 SOUND (ALIEN: the style's own sounds, the ones its references
  play: DRUM-W BREAKS or 909, WAVE SUB / 808 / REESE / XOR3 / OCT3 / ACID, MORPH / GLASS / SWEEP PAD, FORMANT, HIVE
  CHELO / TANPURA / ABISMO; a role the style has none for plays WAVE on the station's own timbre, its formula at its
  POS, so the radio's sound goes on in the tracks; GEN: GEN's sounds for the style's genre). OCT+ writes, OCT- cancels;
  GLO + G4 undoes. The mix and OTT are GEN's for the style's genre; the part's RADIO goes OFF (the song's sampler).
  GEN's parts stay for SEQ + SELECT and TRACK GEN.
- **ALIEN's songs, v1.4.3** (stations of version 5; a capture of before plays exactly as it did): the last chorus a
  whole step up (pop, synth pop, disco, chip, folk: half their songs), call and response (the melody's answers on the
  arp's voice in the verses), a CUT (the whole mix silent the last 2-3 steps of a build, into the drop), a chorus that
  comes again with the arp in, the lead an octave up and a ghost note more, long pads (root, fifth and ninth held two
  bars) in the ambient and choir sections of a station whose chords are held. The radio plays them and ALIEN WRITE writes them: the lifted chorus as a
  section of its own, the cut as empty steps, the first chorus's lead an octave down (ARRANGE's OCT-), and a build's
  filter opening on the pitched tracks (CUT automation over the build).
- **SCL > HARMONY**: a chord progression every melodic source follows (the steps, PLAYHEADS, the ARP, melodic EUCLID,
  FUNC, DRONE CLAY's drone; kits never): PROG (46 progressions, jazz ones among them), LENGTH (1/4 to 4 bars a chord),
  **EXTENS** (sevenths, ninths, suspensions, elevenths and thirteenths, per chord) and SKIP (the track that does not
  follow). GEN's parts' progressions (SEQ + SELECT, TRACK GEN) are the same ones.

## DRONE CLAY: a sequencer that sculpts the sound

**SEQ > DRONE CLAY** turns any track into one sound that keeps morphing. Turn **CLAY ON** and the track plays a very
low drone on its own voice (C0 to C3 on the song's root, PITCH −24 to +36), held or struck again at a RATE, while
**four modulators** shape it in time. It works on any engine (on DRUM-W the drone is the kit's kick):

- Each modulator has a **DEST** (any knob of the track's sound by its own name, CUTOFF, PITCH, PAN, the sends, LEVEL,
  LIFE …), a **SHAPE** and an **AMOUNT** (CLAY MOD), and its own **RATE**, **EUCLID** rhythm and **DECAY** (CLAY
  RHYTHM). The rates sit on the bar's grid: straight 1/64 to 4BAR, dotted, triplets and five or seven a bar.
- The shapes come in five families: **HITS** (KICK, SNARE, HAT, CLAP, ZAP, CRASH …: a hit is a bundle of moves on the
  DEST, and a real drum hit in the track's own voice on any engine), **TABLES** (SINE, S&H, DRIFT, STAIRS, BOUNCE, CHAOS …), **GESTURES** (RAMPS, RISER, STUTTER, UP, DOWN …),
  **NOTES** (ARP UP, CHORD m, SUS4, +OCT, GLIDE DN …: real notes on the scale) and **FM** (x1/2 to x7).
- **CLAY TIME**: RUN **SONG** follows PLAY, **FREE** runs always; the SEED; KEYS ON / OFF.
- It lives with the other sequencers: on a MONO or LEGATO track a step's or a key's note takes the voice and the drone
  comes back after.
- Turned ON it starts **clean**: the drone and four modulators ready, no EUCLID, no line, so nothing strikes until you
  do. **CLEAR** (REC + F3, SEQ + REC, the tools) erases DRONE CLAY whole: its settings and its lines.

**The keys** (v1.2, as JIANT FM V10.8.79): with CLAY ON and **KEYS ON**, a key **plays its note like any key** (REC
records it on the steps, OCT is the octave) **and strikes the MOD chosen on the CLAY pages**: its SHAPE, at the key's
velocity. Nothing to memorise: no gesture banks on OCT, no MOD, LATCH, x2, /2, INV or degree keys. KEYS OFF: notes
only. Under QUANT WHITE the black keys get through while CLAY's KEYS are on (they reach CLAY: the strike).

**Recording a line**: with **REC** armed and the transport running, the strike is also written into that MOD's
**line**: 32 steps of its RATE, one bit a step, at the step it is on. A MOD with a line plays the line **instead of its
EUCLID**; turning its EUCLID erases the line. The lines are saved with the project (a project's old two-bar loop loads
as strikes on the lines).

**On ALIEN**: the keys are always ALIEN's (captures and its actions); CLAY's keys never strike there, while its EUCLIDs and lines play on. On a drum track the keys are its pads.

Each strike shows a **card** for a moment: the shape, its modulator and DEST, what it does in plain words, and under
it **REC** (the strike went on the line), **LINE** (the MOD plays its line) or **EUCLID**. DRONE CLAY is saved with the project. An older project with a FORM track loads it as WAVE.

![DRONE CLAY: the drone and the four modulators as telemetry traces, a modulator's page, and a key's
card](docs/byte-drone-clay.png)

## PUNCH SEQ: punch-ins on the grid

**GLO > PUNCH SEQ** sequences the punch-in effects. Four rows, each one effect (OCT−, OCT+, HALF, WOB, REP, S8, S16,
BITS, MIR, SCR, LOOP 3 / 5 / 7, CAOS MAX, LIFE MAX), sixteen steps each; rows can overlap.

- **KNOB 1** ROW, **KNOB 2** EFFECT, **KNOB 3** LEN (4–16 steps), **KNOB 4** RES (1/32 to 1/4).
- The **white keys** switch the selected row's steps on and off; **black keys 1–4** pick the row.
- It plays on all tracks, in time with the transport, exactly as if you held the key. A key held live (FX layer) keeps
  its effect on top.
- Saved in the project. CLEAR ALL and CLEAR PROJECT empty it.

## The sequencer and the songs

- **Six tracks** (four by default: GLO > SYSTEM > TRACKS 6 wakes T5 and T6), each with a 64-step sequencer: piano roll
  or drum grid, parameter locks, live recording, EUCLID and MODES, PLAYHEADS, STRETCH, step components (STEP COND),
  automation (LOCKS) and TRACK GEN.
- **The clock**: the tempo is exact and every DIV sits on one grid, so tracks on different divisions, the click and
  MIDI clock out never drift apart; a track's place comes from the transport's, so live LEN / DIV changes are back in
  phase at the next step. **RESYNC** (SEQ held + PLAY while playing) restarts every track from step 1 at the next bar.
- **EUCLID melodic**: a melodic track's euclidean hits play a ROLE (MELODY, CHORDS, BASS, ARP) on the scale and the
  harmony; MELODY walks by CONTOUR within RANGE, with MOTIF and VARY; OCT+ mutates, OCT− returns, EVERY mutates on the
  bar by itself.
- **ARP on the grid**: an arpeggio's first step waits for its RATE's grid while playing, and a recorded arp note lands
  on its step.
- **STRETCH** stretches a melodic pattern in proportion: going from 4 steps to 64 keeps each note as long as its
  step (it ties them), while a drum hit stays a hit.
- **Songs**: four parts A–D per project, six projects, an ARRANGE of up to 16 rows with scenes, TIMELINE and PARTS on
  HOME, parts launched live from the SAVE layer. **PARTS > STATE** (KNOB 4) says what a part's start does to what you
  changed: **LOCK** recalls the part as stored, **JAM** recalls nothing (edit on the fly), **OVER** stores your changes
  into the part at the bar.

## Everything else

- **LIFE** (HOME), JIANT FM's: the tracks move each other with their sound. **FILTER**, **TIMBRE**, **STEREO** and
  **FX**, each 0-100 (all 0: off, bit for bit). The track before each one in the ring moves it most; a kit's hits push
  one way, the other tracks' notes the other. TIMBRE is BYTE's formula exchange (numbers, waveform fragments and phase
  between the notes sounding together) on MATH, FUNC, WAVE and DRUM-F, DRUM-W's COLOR and HIVE's shape. Each track's own
  LIFE (EDIT > TONE) says how far it is moved. Projects from before v1.3b6 open with their LIFE as TIMBRE.
- **Punch-ins** (FX held): repeats, reverse, tape stop, freeze, the formula-time effects (OCT, HALF, WOBBLE, REPEAT,
  STEP 8/16, BITS, MIRROR, SCRAMBLE), CAOS MAX, LIFE MAX, loops, GLITCH and COMB, heard on every engine.
- **Effects**: per-track DIST (with formula types and a NOISE modulator), sends to DELAY, REVERB (ROOM, SPRING,
  SHIMMER, RESO, CLOUD) and CHORUS (with a MIX from chorus to vibrato), a SLICER, and the master's CLIP, PUNCH, DUCK,
  TAPE and EQ. HOME > LIVE MIX has a DJ FILTER and three more live knobs.
- **Modulation**: two envelopes, an LFO, a 16-step STEP MOD, a four-slot matrix per track, four macros that can be
  equations, ARP with formula modes, CHORD and HARMONY.
- **MIDI and USB**: USB and TRS MIDI, Bluetooth MIDI, USB audio with stems, a USB-MIDI keyboard on the port (HOST).
- **The screen**: MENU > DISPLAY > **PANEL** (AUTO, A, B) for the FM-1 units of late 2026, which may carry another
  display panel whose colours look washed out with the usual set-up: AUTO picks B on those units (B is new and has
  not been tried on every unit yet: if the colours look wrong, pick A).

## Sound and CPU

JIANT BYTE runs on **both of the FM-1's cores**: the tracks are split between them, and the code the audio runs every
block sits in RAM rather than in the slower flash. WAVE draws each formula once into a real table, MATH and WAVE run
at half the rate where nothing is lost, and a formula is compiled before its first note, never inside the audio.

When the load still gets too high, the **overload relief** lightens the sound a stage at a time, least heard first
(the reverb's grains and tails, the delay's filters, WAVE's unison past three voices, HIVE's bodies at six modes, WAVE's
unison to one voice, MATH and FUNC at a quarter rate), and gives each stage back after a moment of calm. **The sound is
never cut**: a voice is only capped after every stage. MENU > SYSTEM > ABOUT shows each engine's time per block, its
peak, and the guard's stage.

## The look

JIANT BYTE draws its screen as a flight recorder: a HUD of tags, thermal colours (cold is little, hot is a lot) and
telemetry that moves with the sound. Each track has its own colour (1 yellow, 2 orange, 3 red, 4 magenta, 5 violet,
6 blue).

- **ORBIT**, the power-on: HOME's sphere assembled point by point, the six tracks' satellites flying into their orbits,
  a yellow reticle closing and JIANT BYTE typed. It now powers on **without a click**: the output stays off until the
  audio is running, then fades in.
- **HOME** is the same orbit: each track a satellite, as large as it is loud, with a trail in its colour.
- The engines draw what they do: MATH a **census** of its formula's bytes along a Hilbert curve beside an oscilloscope,
  WAVE a **phase orbit**, DRUM-W a **radar** of its eight pads, DRONE CLAY a **telemetry** of the drone and its four
  modulators.
- The pages draw their values: **CHORD** names the chord whole and large (D MAJ ADD9, C MIN7 …) with its notes on the
  keys and the seven degrees' chords, and says why it does not sound (a DRUM track, a voice that is not POLY);
  **SCALE** turns the scale on a sphere and reads the note playing; **ENV** stacks the last notes' envelopes in
  perspective; the **LFO** is a satellite; the **DELAY** a tunnel of echoes; the **REVERB** a thermal matrix; FOCUS
  one knob large with its modulation.

![The ORBIT power-on](docs/byte-boot.png)

![CHORD, SCALE, ENV and PUNCH SEQ](docs/byte-graphs.png)

JIANT FM's palette is the default; MENU > DISPLAY > COLOR has C64, CONTRAST, AMIGA, CGA, GAMEBOY, ATARI and BYTE.

## Release notes

### v1.5.0 (2026-12-08): the public release of v1.4.2 .. v1.5.0

The first public version since v1.2.1 (v1.4 was withdrawn: it crashed at boot on some devices, a misaligned memory
read; fixed in v1.4.2, and the build now stops on any misaligned RAM object or word access). The installer keeps
offering v1.2.1 and the versions before it.

- **ARP** (v1.5.0): a harmonic euclidean arpeggiator with a timbre arpeggiator (MOD), two pages; JIANT FM's same core
  and modes (HARM INV STACK, SPIRAL SKIP MIRROR BOUNCE STAIR CHAOS TRIAD SHUFFL); two taps on ARP for HOLD. HITS 0 and
  AMT 0 play the ARP of before.
- **ALIEN** (v1.4.3 .. v1.4.9): the only song generator; ALIEN WRITE writes the radio into the tracks; the stations at
  the references' level; a station starts at once on its downbeat; less CPU.
- **HOME's IDEAS** (v1.4.8): OCT+ held a loop on every track with random sounds, OCT- held the one before.
- **HIVE, the body** (v1.4.4, below); **SEQ EDIT** from JIANT FM; the minimal look (v1.4.4).
- **Removed**: GEN's screen and pieces (v1.4.2), SCL > SCENE (v1.5.0). A project with SCENE on opens with its tracks
  as saved; the song rows' scenes stay.

### v1.4.4: HIVE, the body

- **HIVE** is new (the owner's pick of the HIVE research, CUERPO): a MATH formula, the other parts' sound (TRACK, as the
  formulas read O1..O6: hold a chord and the kick and the hats come out tuned in it) or a pad of the DRUM-W kit strikes
  or blows a body of twelve modes (BAR BELL SKIN PLATE GLASS WOOD, BYTES: the formula's bytes its ratios) or the strings
  of HIVE before (STRNG). Up to four voices; the panel draws the modes. Twelve presets for tuned percussion, bells, a
  blown glass, a sympathetic pad, a bowed drone, a tuned kick, a body bass, metal hits.
- Projects and user sounds with the HIVE of before load as STRNG with the nearest sound (STRIKE a formula, BOW the
  BLOW, HOLD the part's DRONE, BLOOM its delay send); saved again they carry the new mark ('H' 'C', UP_HC_MARK).

### v1.4 (2026-12-06)

Everything since v1.3 (the betas v1.4a1 .. v1.4b3) as one release.

- **ALIEN**, the generative radio (above), engine 18, in FUNC's place. Captures are saved with the project.
- **FUNC and DRUM-F retired.** A project with a FUNC or DRUM-F part loads with that part as ALIEN (the rest of the
  project as it was). The emulator's formula panel has no FUNC tab; `func{ }` programs are refused. v1.3, the last
  version with them, stays in the installer's list.
- **DRUM-W**: SNARE (BODY TUNE WIRES LENGTH), KICK (CLICK DRIVE, each part's DUCK) and CURVE (SWEEP SNAP METAL CUBE: the
  references' laws; on the KICK, PMOD is SWEEP's rate) pages; at 0 every pad sounds as before.
- **WAVE**: the WARPs **XOR3** and **OCT3**, whole voices of the references.
- **GLO > GLOBAL ENVELOPE** (JIANT FM V10.8.89's): every track's ENV stages scaled at once, ALIEN's too; saved with the
  project ('G' 'E', the last block: an older firmware reads OFF).
- **Tails** (JIANT FM V10.8.85 / .87 / .88): the master runs in Q17 and the DAC gets its low bits; voices truncate once;
  sounds fade to silence without the bit-crushed tail.
- **HOME > EYES** in VIS's place: the globe, MATH's squares and WAVE's phase orbit in turn, a new one every 2 bars, in
  the heat of the tracks' levels. **VIS and MENU > SAVER are retired** (FELUCCA_VIS 0): their flash holds the new ALIEN
  and HIVE panels and EYES; settings and projects that stored them load the same.
- **HIVE**'s panel: the four strings with their 8 modes summed, the echo's shadow, PLACE and BOW drawn (v1.4.4: the body's modes).
- **HOME's globe** a lighter blue, more contrast on black.
- **User wavetables**: six slots, U1 .. U6 (v1.4b3, as JIANT FM).
- **Emulator**: the song's MIDI from the offline render (a file per track, or the song with a track per part) and a
  record / export bar (WAV, STEMS, MIDI, the project).

### v1.3 (2026-12-05: the beta v1.3b8; the installer keeps offering it, the last version with FUNC and DRUM-F)

Everything since v1.2.1, the betas v1.3b1 .. v1.3b7 as one release.

- **DRUM-F** is a classic drum machine (v1.3b1): eight sounds (KICK SNARE CLAP HATCL HATOP TOM RIM PERC) on an 8-lane
  step grid (SEQ > STEP), lane modes and chance, the keys its sounds (accented an octave up), REC writing hits, accents
  and knob turns; its pages KIT, SOUND, GROOVE, BREAK, MORE.
- **REVERB > ROOM** is JIANT FM's room (v1.3b4): a feedback network over the whole tank whose size glides with SIZE,
  its lines moved by a smoothed noise (RATE: how often), two input allpasses, the send's lows out, always stereo. ROOM's
  MOD knob is now **DIFF** (the same slot: an old project's MOD value is its DIFF). SHIMMER and CLOUD use the same tank.
- **User wavetables** (v1.3b5): JIANT Studio's **WAVETABLES** converter turns a sound file into a table (32 frames of
  128 points) and sends it to the FM-1 or the emulator. The FM-1 keeps six, **U1 .. U6** (v1.4b3, as JIANT FM; eight
  before), in their own flash (kept across updates); Studio lists, renames, moves, deletes and reads them back, and a
  backup includes them. WAVE's A plays them after the sixteen formulas, DRUM-W's TABLE A / B too. A project remembers
  which tables it plays: one missing or replaced shows **"U3 ?"** and plays that number's formula. GEN and the dice
  never pick one. Updating from v1.3b5 .. v1.4b2: U7 and U8, and a table that sat in the flash the bigger code segment
  now takes, are let go (back up with Studio first: its library and the backup file keep the .jwt to send again).
- **LIFE** (HOME) is JIANT FM's (v1.3b6): **FILTER**, **TIMBRE**, **STEREO**, **FX**, 0 .. 100 each, all 0 off (bit for
  bit). The tracks move each other with their sound; TIMBRE is the old LIFE (the formulas' exchange). Projects from
  before open with their LIFE as TIMBRE.
- **EXT is back** (v1.3b7), engine 15, last in the PRESETS list and in PROGRAM CHANGE's order: **AUDIO IN** (IN 1, IN 2,
  1+2, STEREO from the USB audio input, THRU or KEYS, GAIN GATE WIDTH RING BITS RATE) and **SWARM** (the Bluetooth
  devices around as a drone and a melody; EDIT > SWARM / SWARM 2). A project of 0.16 .. v1.3b3 whose part had engine 15
  (MATH's then) plays it as EXT again. The emulator plays the microphone or line input, or a test signal, and
  simulates a swarm.
- **The second code segment** (v1.3b3): the editor protocol, GEN's generators, the wavetables' store and EXT's pages run
  from flash 0xC8000 .. 0xCFFFF (v1.4b3: .. 0xD1FFF, 40 KB, with ALIEN's composer), out of the app slot; the update loader writes it, and the FM-1 checks it at power-on
  (FLASH PART MISSING / REINSTALL when it is not the build's).
- **Saving** (v1.3b2): SAVE > PROJECT and DELETE with no whole song index no more "SAVE INDEX ERROR"; FX > EQ's curve
  redraws while stopped.
- **Sound and CPU**: the sound's code stays at v1.3b3's addresses in the flash (the layout the owner's FM-1 was tested
  with); only the few audio functions that changed and the new ones (EXT, ROOM's clocks, LIFE's ring) sit after the
  tables. Projects add two blocks at the end, 'W' 'T' (the tables' ids) and 'L' 'F' (LIFE): an older firmware reads
  the rest of the project and ignores them.

### v1.2.1 (2026-12-04)

- **Saving projects**: SAVE > PROJECT (and deleting a project) on a new or erased device, one coming from Felucca, or
  one with an older JIANT's song index no longer says **SAVE INDEX ERROR**.
- **FX > EQ**: the four bands' curve redraws as a band is turned while stopped.
- **Emulator**: a test of the tap JIANT Studio's RECORD > emulator stems input uses.

### v1.2 (2026-12-04)

Everything since v1.1.2, the betas v1.2b1 and v1.2b2 as one release.

- **FUNC**: **FUSE** (two recipes or bank formulas fused, A and B from 1 .. 65), the layer on the SCALE key; a **new
  palette**: the twenty recipes by number, 16 FLOAT and 16 BYTE bank formulas replaced.
- **MATH MORPH**: BYTE and FLOAT morph between two algorithms (ALGO B, MORPH).
- **DRUM-W**: **WT POS** (was FEEDBK) and the **SEND** page (BUS, AMOUNT, the kit's TONE).
- **Step RAMP**: a step's RAMP works with no lock (a MOD source RAMP, JIANT FM's fix).
- **DRUM-F**: a drum machine of the formulas, FUNC's machine on 16 drum recipes with KICK, SNARE, HAT and PERC lanes,
  each its level, TUNE, DECAY and SWEEP; GLITCH, HUMAN, FILL, ACCENT.
- **FUNC KEYS**: hits, ratchets and modifiers (ACC MUTE SWAP UP DOWN STUT REV GLITCH) played live and recorded onto the
  steps, stacked; OCT- LATCH, OCT+ ERASE. **Quantize**: REC Q on recorded note lengths too, REC + C4 QUANT.
- **DRONE CLAY**: **DECAY** fades a struck modulator again; **the keys redesigned** (as JIANT FM V10.8.79): a key plays
  its note and strikes the selected MOD; REC writes the strike on that **MOD's line** (32 steps of its RATE), which plays
  instead of its EUCLID (EUCLID turned erases it; saved as the project's 'C' 'K'); the gesture banks, the degree keys
  and the MOD / LATCH / x2 / /2 / INV keys gone. CLAY ON starts clean (no preloaded beat) and CLEAR erases it whole
  (v1.1.2's fix); the owner's QUANT WHITE and double-hit fixes kept.
- **GEN**: the genres JAZZ, IDM AMBIENT, IDM WEIRD, KRAUT, NEO CLASSIC, ELECTRO METAL, DREAM POP and the 303's line cut
  for flash.
- **CPU and flash**: the Bluetooth segment built for size, WAVE's formulas and two tip tables packed, DRUM-X's
  formula-lane leftovers gone, the songs 7-8 notice gone; DRONE CLAY's keys and loop code smaller.

### v1.1 (2026-12-01)

The betas v1.1b1 .. v1.1b12 as one release.

- **FUNC's library**: 37 sound-design calls for your own code (oscillators, envelopes, sequencing, filters, saturation,
  space, feedback `y`, chaos `lz`, cellular automata `ca`, bit glitches, `dk` driving MASTER > DUCK, `bt` reading a
  Bluetooth swarm). The twenty recipes rewritten with it; the generator's families built on it.
- **SPEED** on MATH (EDIT > TIME) and FUNC (EDIT > LAYERS): 1/256X .. 1X .. 16X, a tape speed for MATH's `t`, FUNC's
  beat time off the grid.
- **MATH**: TIME (LOCK, the new default, KEY, SYNC, FIJO) on its own page; USER a formula generator with mixed seeds.
- **HIVE** redesigned: four strings you strike or bow.
- **FX**: OTT on each track (up to the extreme law of its DEPTH 85 .. 100), the reverb's and the delay's GATE.
- **DRUM-W**: PLAY a live radar, the kit in wire. **VIS lite** (HOME > VIS) is in.
- **Flash**: the boot's RAM code packed by boot_bz, the formula bank as one compressed block; the sound's code kept at
  v1.1b9's addresses (the clicks some v1.1b10 / b11 builds had).
- JIANT Studio's editor protocol 1.6 (the project library, the whole step, a song row's scene).

### v1.0 (2026-11-27)

The first release of JIANT BYTE.

- **Engines**: FUNC is an engine of its own, with 21 recipes (PSY, DSTEP, MELODY, a 303 ACID, and BANK with its 45
  curated formulas), RATE, LAYER B, MOTION, GROOVE, the keys' map and momentary mutations. **HIVE** (strings with
  feedback) is new. WAVE has FRAMES, seven-voice UNISON, spectral warps and WSEQ, and 29 presets (21 new). MATH's LOOP is
  quantized to musical divisions while TIME is SYNC. GAIN on every engine; KEY TRK NOTE.
- **Generator**: MOOD (CALM … DANCE) and RADIO, a calmer CALM, a more musical EXPLORE, the bass under the drums, JAZZ,
  movement through the sections in every genre.
- **Harmony**: SCL > HARMONY, a progression the melodic tracks follow, with EXTENS and jazz progressions.
- **Sequencer**: the exact clock and RESYNC, melodic EUCLID, the ARP on the grid, PARTS STATE LOCK / JAM / OVER.
- **DRONE CLAY**: each modulator its own RATE on the bar's grid, the HITs a drum on any engine, the keys recorded into
  a two-bar loop.
- **Sound and CPU**: the audio work split over both cores and moved into RAM; overload relief instead of cutting the
  sound.
- **Screen**: MENU > DISPLAY > PANEL for the newer FM-1 panels; the screen mirror for JIANT Studio.
- **Web**: JIANT Studio (install, edit, screen, RADIO, record), the emulator answering the whole editor, a safer
  installer (the warnings first, then three steps).
- **Removed**: FM6 and VOICE (left over from JIANT FM). Projects that used them still load.
- The **visual generator** (HOME > VIS) is not in this release: it is coming later.

### Before v1.0 (betas)

- **DRONE CLAY**: FORM is no longer an engine; its composer is a sequencer on any track, the keys as gestures.
- **PUNCH SEQ** (GLO): four rows of punch-ins on the transport. **DRUM-W** replaces DRUM-X.
- **CHORD** and **SCALE** pages with graphs and chord naming; the ORBIT power-on, with no click.
- **Removed**: the FORM engine (now DRONE CLAY), SEQ > MUTATE, GLO > COMP, the FX layer's recorded punch-in lane,
  FILTER 2, FX > BALANCE and the unused engines of JIANT FM. Projects that used them still load.

Earlier notes: [v0.14](docs/byte-v014.md) · [v0.8](docs/byte-v08.md) · [v0.7](docs/byte-v07.md) ·
[v0.5](docs/byte-v05.md) · [v0.4](docs/byte-v04.md).

## Try it, install it

- **Browser**: the **[emulator](https://juanjiant-bit.github.io/JIANT-BYTE/emu/)**. Press **Switch on**.
- **FM-1**: open the **[web installer](https://juanjiant-bit.github.io/JIANT-BYTE/webapp/installer/)** (or JIANT
  Studio) in Chrome or Edge on a computer, connect the FM-1 directly with a USB data cable and press Install. Back up
  first with JIANT FM's editor.
- **Editor**: the **[web editor](https://juanjiant-bit.github.io/JIANT-BYTE/webapp/editor/)** backs up and edits the
  FM-1's projects and sounds from the computer.
- **Manual** (Spanish): [docs/MANUAL-BYTE.es.md](docs/MANUAL-BYTE.es.md).

## Building

`./build.sh` makes the package (`build/felucca.fwsc`); `web/emu/build.sh` (with Emscripten) the emulator. Details and
tests: [BUILDING.md](BUILDING.md). The README's screenshots come from the firmware's own screens:
`python3 tools/gen_byte_readme_images.py`. JIANT FM's own documentation, the base:
[docs/JIANT-FM-README.md](docs/JIANT-FM-README.md).

## Credits

- **[JIANT FM](https://github.com/juanjiant-bit/JIANT)** by Juan Jiant: the base.
- **[Felucca](https://github.com/hugelton/Felucca)** by [Hügelton Instruments](https://hugelton.com) (Leo Kuroshita,
  [@kurogedelic](https://github.com/kurogedelic)) and its contributors: the base of JIANT FM, the DRUM voices and kits.
- **[SLOOP](https://github.com/isod89/sloop-fm1)** by isod89 (GPL-3.0): the song system.
- Bytebeat as a form: Ville-Matias Heikkilä (viznut) and the people who shared formulas since 2011; MATH's factory
  bytebeats come from that tradition.
- Pixel fonts: the X11 "misc-fixed" faces 5×8, 7×14 and 10×20 (public domain). Emulator: after
  [X0X](https://github.com/charlesvestal/fm1-x0x) by Charles Vestal (GPL-3.0), with
  [DotGothic16](https://github.com/fontworks-fonts/DotGothic16) ([SIL OFL 1.1](LICENSES/OFL-DotGothic16.txt)).
- Both cores: after [Melodee](https://github.com/keremimo/melodee) by keremimo and fm1-x0x by Charles Vestal.
- Package format: [JieLi AC79 SDK](https://gitee.com/Jieli-Tech/fw-AC79_AIoT_SDK) ([Apache-2.0](LICENSES/Apache-2.0.txt)).

## AI-assisted development

JIANT BYTE is developed with the help of AI agents for the code, the tests and the documentation. The instrument's
design and the decisions are made by its author.

## License

Free software: [GPL-3.0-only](LICENSE). Fonts and ported code keep their own licenses ([LICENSES/](LICENSES/));
details in [LICENSING.md](LICENSING.md).

M-VAVE and FM-1 are trademarks of their owners; JIANT BYTE is not affiliated with or endorsed by them, nor with
Hügelton Instruments.

Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments — Felucca.
Copyright (C) 2026 Juan Ignacio Antonucci (Juan Jiant) — JIANT FM and JIANT BYTE.
