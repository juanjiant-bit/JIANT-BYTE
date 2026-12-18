# MUTANT V6 on JIANT BYTE (engine 21)

Branch `feature/mutant` only. Not merged, not deployed. `firmware/src/eng_mutant.c`.

V6 (the owner's choices): the V4 HARMONIC bank retired (git keeps it, up to V5.5; the
prototype `docs/mutant/MUTANT-V4-Harmonic.html` stays as the reference it was), the engine is
the OG one: eight classes of waveform moved on the tempo by twelve euclidean rhythms that also
sequence the timbre, four pages named by what they do, the wave sounding drawn on the screen.

## The controls

| page | KNOB 1 | KNOB 2 | KNOB 3 | KNOB 4 |
| --- | --- | --- | --- | --- |
| SOUND | WAVE | MORPH | VOWEL | DRIVE |
| RHYTHM | PATTERN | SPEED | AMOUNT | SHIFT |
| SEQ | JUMP | TONE | CHAOS | RETRIG |
| OUTPUT | OTT | DIST | BRIGHT | SUB |

- WAVE: the waveform, WUB PULSE SAW YOY VOWEL FOLD SYNC CRUSH (neighbours mixed), each with
  its own voicing (layer, detune, formants, drive, air, corner, sub, level). MORPH: inside the
  wave. VOWEL: the mid's formants and corner. DRIVE: the saturation.
- PATTERN: twelve euclidean rhythms on the bar's sixteen 1/16 steps (steady, E3 E5 E7 x2,
  E3 x4, E5 x1.5, E4 offbeats x2, E5 x3, E9 x2, E3 x1/2, E7 x4, E11 x3): on their hits the wobble
  runs faster and the timbre steps. SPEED: the wobble on the tempo, 0 1/1, 12 1/2, 23 1/4,
  34 1/4T, 45 1/8, 56 1/8T, 67 1/16, 78 1/16T, 89 1/32. AMOUNT: how far the motion moves the
  frame, the gate, the formants, the drive. SHIFT: the rhythm rotated (and the curve bent).
- SEQ: on the rhythm's steps the sound moves: JUMP how far the wave jumps (up to half the
  WAVE range either way), TONE how far MORPH and VOWEL move and DRIVE rises, CHAOS more steps
  and a sequence 1, 2 or 4 bars long, RETRIG ON the motion and the sequence from each note
  (OFF: on the song's beat). Repeatable and generative: each step's offsets are a hash of the
  note, the pattern, the step (and the bar with CHAOS), so a note plays its sequence the same
  every time and another note plays another one; the offsets glide in ~4 ms (no click).
- OUTPUT: the part's OTT (levelled), DIST, BRIGHT (the part's filter's CUT: open in every
  preset, the filter then off and free) and SUB.
- Sixteen presets: the eight waves (WUB PULSE REESE YOY VOWEL FOLD SYNC CRUSH) and eight
  sequences (MUTATOR TALKER SHIFTER GLITCH RIDDIM SCREAMER BROKEN EVOLVE).
- The screen: on every MUTANT page the wave sounding now (its sequence's step, its frame) as
  one cycle, warmed and swollen by the level, its name over it (eng_mutant.c mt_wave_now,
  ui_being.c mt_draw).
- The parameters live in slots a MUTANT part read nowhere else (params.c track_desc): SUB
  P_MORPH, RETRIG P_KEY, JUMP P_DXIMG, TONE P_LRTRG, CHAOS P_WRDEP (stored inverted, 127 = 0 %).

## History (V4 .. V5.5)

### V4 HARMONIC (retired in V6)

Eight macros, 0..100 (the prototype's sliders, their 0.01 steps):

| page | KNOB 1 | KNOB 2 | KNOB 3 | KNOB 4 |
| --- | --- | --- | --- | --- |
| EDIT 1 MUTANT | DNA | MUTATE | FORMANT | RAGE |
| EDIT 2 MOTION | PATTERN | RATE | DEPTH | FLOW |

- DNA: the family, continuous: REESE GROWL TEAROUT RIDDIM NEURO SCREAM ALIEN LIQUID.
- PATTERN: the movement, continuous across CLASSIC CHOP TALKING DOUBLE REVERSE NEURO TRIPLET
  GALLOP STUTTER ACCEL ELASTIC CHAOS.
- RATE: 0.15 + 15 x RATE^2 Hz, free (not the tempo), as in V4.
- FORMANT is not a resonant filter: it moves the frame and the mid band's and the post
  low-pass's corners, as in V4.
- Eight presets, V4's P: REESE GROWL TEAROUT RIDDIM NEURO SCREAM ALIEN LIQUID.
- The oscillator plays an octave under the note, as V4 does (`440 x 2^((n - 69) / 12) / 2`):
  a key gives the same pitch it gave in the prototype.
- The part's envelope, FILTER, FX, matrix and sequencer apply as to every engine. The matrix's
  SHAPE moves MUTATE; MIDI CC74 is FORMANT, CC71 RAGE; PROGRAM CHANGE: appended after every
  other engine's sounds (older program numbers unchanged).

## V5 (in progress): toward the OG 140 sound

After the owner's reference (Massive + OTT + saturation: a dense, bright, chopped bass):

- EDIT page 3 **PUNCH**: OTT (the part's FX > OTT DEPTH), DIST (the part's), BRIGHT, BANK.
  BRIGHT and BANK live in the part's MORPH and TIME slots, which MUTANT never read (as WAVE's
  VOICES / FRAMES); 0 is V4 as approved, so V4's eight presets sound as before (the fidelity
  test is unchanged: mean 62 dB, worst 54 dB).
- BRIGHT: the post low-pass up to +14 kHz and the air band from .35 to 1.
- BANK OG: eight families as formulas evaluated at each sample's own phase (no table, so no
  64-harmonic limit, no flash for frames), played at the note (the sub keeps V4's octave
  under): FM YOY, TALK (two formants), SCRAP, FOLD, SYNC, WARP, VOWEL (A E I O U), SUBFM.
  DNA morphs between neighbours and MUTATE / DEPTH move the frame, as in V4.
- Eight presets OG YOY .. OG SUB: BANK OG, BRIGHT open, the part's OTT at 70..85 and some DIST.
  In the emulator the 140 BPM riff's spectral centroid rises from 60..210 Hz (V4) to 120..350 Hz.
- CPU: one OG voice ~830 instructions a sample (OTT included), cheaper than V4's ~1010.
- V5.2 (the owner: more depth and complexity in the lows, movement in the mids, the OTT not to
  blow the level up), BANK OG only (V4 bit for bit as before):
  - a unison: the formula twice, the second 7..21 cents up with MUTATE, the mid and air bands
    from both (their beating), the low band from the first alone;
  - two resonant mid formants (state-variable band-passes) in the body, swept by the pattern's
    gestures: 280..2580 Hz and 1.7x + 200 Hz, Q 2..3.3 and their level with DEPTH, base FORMANT;
  - the low band saturated (1.5..4 with RAGE), the sub .32 an octave under and .22 at the note;
  - a MUTANT part's OTT levelled (fx.c ott_block's lim): the output's gain follows the ratio of
    the input's and the output's mean levels (~190 ms), never above 0 dB, plus up to +5 dB at
    DEPTH 100; after the soft clip, so no peak past -0.3 dBFS. A wobbling 55 Hz saw at DEPTH 100:
    +19..+37 dB before, +3 dB now (tests/ott_test.c 14). Other engines' OTT unchanged.
  - In the emulator's riff the mid band's centroid moves about twice as much (std 66..173 Hz in
    six of eight presets, was 67..130), the OG presets at V4's level.
  - CPU: one OG voice ~1225 instructions a sample (the second formula), V4's ~1017.
- V5.3 (the owner: more complexity, no clicks, RATE quantized, the patterns changing the wobble's rate as
  euclidean rhythms):
  - BANK OG's motion on the tempo: the pattern's phase from the transport's beat (fx.c deq_beat; its own clock at
    the tempo while stopped), the same at every note and never reset. RATE in nine steps (a wobble a 1/1 1/2 1/4
    1/4T 1/8 1/8T 1/16 1/16T 1/32, 0..100 across them); each of the twelve patterns a euclidean rhythm on the bar's
    sixteen 1/16 steps (MT_EUC: steady, E3 E5 E7 x2, E3 x4, E5 x1.5, E4 offbeats x2, E5 x3, E9 x2, E3 x1/2, E7 x4,
    E11 x3), the wobble that much faster on its hits; FLOW rotates the rhythm (and still bends the curve). The
    phase is the rate's integral over the bar: continuous through every step and bar (tests: 12 x 9 x 3, no jump,
    each bar's cycles exact).
  - Complexity: the second voice is a layer, the family three on in the bank at the opposite frame (when one
    opens the other closes), 7..21 cents up, .4 of the mid and air; the body's drive moved by the main gesture
    (x .55..1.45 at DEPTH 100), the air's level by the second.
  - Clicks: a note struck while the last still sounds (a mono riff, a steal) keeps every state (it reset the
    filters and envelopes: a step at each note; both banks, the fidelity cases start fresh and are unchanged;
    test: 83x the note's curvature before, 2.5x now); both voices from phase 0; OG's gate smoothed again (~2.5 ms);
    the formants' coefficients and the step values ramped per sample; a MUTANT part's OTT ramps its gains down
    too (they stepped down at each block's start) and carries each ramp's true end into the next block (the
    rounding left a step every 64 samples), its level gain back to 1 smoothly when DEPTH goes to 0. In the
    emulator's riff, events at the notes' starts and ends: V4 13..18 -> 0..1, OG YOY SCRAP FOLD VOWEL SUB 16..32 ->
    0..4. TALK, SYNC and WARP keep sharp corners in every cycle of their waveforms (the engine alone has them):
    their timbre, not clicks.
  - CPU: one OG voice ~1345 instructions a sample, V4's ~1026.
- V5.4 (the owner: DNA far wider, the families far apart, "a one trick pony"): BANK OG's eight families
  redrawn as eight classes of waveform, DNA walking them from the roundest to the most broken: WUB (a sine to
  a soft saw), PULSE (a squared sine, 50 % .. 5 %), SAW (a saw and its shifted octave), YOY (FM growl), VOWEL
  (A E I O U formants), FOLD (a wavefolder), SYNC (hard sync, the screech), CRUSH (FM on a phase stepped 64 .. 4
  times a cycle). TALK, SCRAP, WARP and SUBFM gone (close to YOY and FOLD). Each family also has its own voicing
  (MT_OGV: the layer's level and family, the detune, the formants, the body's drive, the air, the post low-pass,
  the sub, the output's drive), mixed between neighbours as the waves are, so a DNA turn changes the whole chain,
  not only the wave. The eight OG presets moved onto them (OG WUB, OG PULSE, OG REESE, OG YOY, OG VOWEL, OG FOLD,
  OG SYNC, OG CRUSH), their levels within 2 dB. In the emulator's riff the presets' spectral centroids span
  79..330 Hz (was 217..351), their mean pairwise spectral distance 10.9 dB (was 8.4; V4's 9.7).
  CPU: one OG voice ~1430 instructions a sample (a DNA between two families: four formulas a sample).
- V5.5 (the owner: OG close to the aim; a retrigger on/off; fewer computations):
  - BANK gains a third value, OG RT: OG's motion (the euclidean rhythm, the wobble) from each note's beat instead
    of the transport's, every note's rhythm from its start (test: two notes on different beats move alike, 1.000
    correlation; on the tempo -0.301). OG stays on the tempo, continuous across notes.
  - CPU: the formulas read sin P and their window only where the family uses them (two table reads a formula
    saved elsewhere); the modulators', the windows' and the sub's sines by a polynomial (within 0.12 %, the third
    harmonic -76 dB), no table; the pitch modulation's sine read once for the sub and the layer too; no layer
    where the family has none (PULSE). One OG voice ~1130 instructions a sample (was ~1290, -12 % on x86), and
    sine-table reads a sample down from 12 to 2 (YOY): on the FM-1 the flash's data reads are the dearer part.
  - BANK OG's post low-pass opened (4.5..9.5 kHz + BRIGHT's, was 1.9..4.5): little measured change (the
    families' own spectra set the top).
- Next: tempo-synced RATE, more families from the reference, listening and tuning with the owner.

## How the sound is kept

- The reference: `tools/mutant/v4_golden.mjs` runs the HTML's own `<script>` unchanged in
  Node (a stub DOM and Web Audio graph) and drives its ScriptProcessor by hand. The sliders
  are snapped to their 0.01 grid as a browser does (`P.Growl` DNA .143 plays as .14).
- `tests/mutant_ref.h`: `bass()` in double; equal to the HTML's samples (error 0).
- Tables (`tools/mutant/gen_mutant.py` -> `firmware/src/mutant_tab.h`): every V4 frame is a sum
  of 24 sines with the family's fixed phases over its peak, so each frame is stored as its 24
  amplitudes (6 KB for 8 x 16 frames) and the two points of the 128-point table that a sample
  reads are summed when the phase reaches them: the same table, interpolated as V4
  interpolates it. 80.1 dB against the HTML's banks.

  Measured alternatives (output SNR against the HTML, the whole chain):

  | tables | flash | worst case | mean |
  | --- | --- | --- | --- |
  | int16, 16 frames x 128 | 32 KB | 90 dB | 95 dB |
  | **24 amplitudes a frame (chosen)** | **6 KB** | **78 dB** | **81 dB** |
  | int8, 16 frames | 16 KB | 41 dB | 46 dB |
  | mu-law 8 bit, 16 frames | 16 KB | 40 dB | 44 dB |
  | int16, 8 frames | 16 KB | 27 dB | 39 dB |
  | int8, 8 frames | 8 KB | 27 dB | 37 dB |
  | low rank (SVD) r = 12 | 27 KB | 78 dB (table) | - |

  8 frames lose V4's moving formants (27 dB); 8-bit tables add audible grit.
- Fixed point, 32-bit only per sample (the FM-1's 64-bit multiplies inlined beside loads
  corrupt registers: core.h mul64); one leaf (`mt_minc`, no loads) for the pattern's rate.
- The macros are smoothed exactly as V4's per-sample 95 Hz one-pole (an exponential from the
  block's start); the three gestures every 8 samples with the one-pole's exact step for a
  linearly ramping input (a plain 8-sample step costs 20 dB: a 4-sample lead on the wobble);
  the pattern's phase to ~1e-7 (its slopes reach 60 a turn); the octave-down phase carries its
  lost bit.

## Fidelity (tests/mutant_test.c, 35 cases)

Against the HTML's own output, the engine's render (`mutant_render`, amp 1.0):
mean 62 dB SNR, worst 54 dB (every macro at 100: the 15 Hz chaos wobble, the 8-sample control
step's limit; the double model of the same structure gives 55 dB there). Presets 59..65 dB,
the twelve patterns 63..65 dB, sweeps of each macro 58..65 dB, the GROWL at C0..C5 60..61 dB.
Levels within 0.005 dB. At half the rate (voice_half, the load relief) 29 dB.

Not compared: the prototype's global WebAudio compressor (threshold -8 dB, ratio 12) and its
gain ramp: the part's envelope (ATK 8 ms, REL ~160 ms to -40 dB, its 35 ms release) and the
firmware's master take their place.

## Resources (FM-1, tools/build.py on CI)

| | before (feature/mutant a64b0a3) | with MUTANT |
| --- | --- | --- |
| app slot (584336 B) | 576256 B, 8080 B free | 579812 B, 4524 B free |
| second segment c2 | 10008 B free | 4152 B free (floor 4096) |
| Bluetooth segment | 6524 B free | 380 B free |
| RAM .data + .bss (98304 B) | 93724 B | 94140 B (+416: the macros' smoothing a part) |

MUTANT costs 15.5 KB of flash in all (tables 10.4 KB, code and presets ~5 KB). The slot had
8 KB, so: the amplitudes (6 KB) are in the Bluetooth segment's data (as the firmware's other
cold data; MUTANT is silent if that segment is missing), and the existing cold-code mover
(`tools/c2_movers.txt`, 8650 B of functions whose callers are all in the second segment) is
on by default in `tools/build.py` (`FELUCCA_C2_MOVE=0` builds without). Nothing was removed.
The slot's reserve floor (8192 B) was already unmet before MUTANT (8080 B).

CPU (`tests/mutant_cpu.c`, callgrind, x86-64 instructions a sample, the whole mix_block):
one MUTANT voice ~1000 (render ~500, table points ~160 at C2, rising with pitch: ~2800 at C6);
eight voices ~9700, against WAVE's eight 2494 (WAVE always renders at half the rate). On the
FM-1 the real cost also depends on the flash cache (a line ~1 us): not measured on hardware.

## Not done yet

- Device timing on hardware (the CPU above is instruction counts).
- JIANT FM (`juanjiant-bit/JIANT`): not started; BYTE first, as planned.
- Host suite (`tests/run_byte_tests.sh`'s 61 tests, each run alone): 57 pass. Four fail exactly
  as they do on this branch before MUTANT (a64b0a3): `wave` (the 28 moving presets: the six M
  presets of WAVE, commit 86b7644), `wavetable_play` (SOUND DICE), `legacy_engines` (PROGRAM
  CHANGE 0..127 and the engines' hashes against v1.4.3). `nav`, `ext` and `legacy_engines`'s
  case count were brought up to engine 21 (the favourites' revision 12, MUTANT after EXT in the
  program order, v1.4.3's 21 engines).
