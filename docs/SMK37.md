# JIANT BYTE on the M-VAVE SMK-37 Pro / Elite

**Status: experimental, untested on hardware.** This is the SMK-37 support of the JIANT SMK port (JIANT BIO V10.8.92,
with Rhythmer's control layout) carried to JIANT BYTE v1.9.6. Everything here was built and checked on the host only.

The SMK-37 has the FM-1's chip (JieLi AC791N), the same SPL and the same chip key (0x980F) in its stock v016 packages.
Its board differs: the 37-key keybed, the buttons, eight knobs, four faders, two wheels, a pedal, 16 RGB pads, the LCD
pins, the flash layout and the factory data. The port is a build-time board option (`BOARD_SMK37`). The FM-1 build
gets no new flag and stays byte for byte what it was: `build/felucca.bin`, `felucca.fwsc`, `felucca.elf`,
`loader/ota.bin`, `bt.bin` and `c2.bin` compare equal (`cmp`) with a plain build of v1.6.1 (0a7eec5).

## Build

```sh
./build.sh                                   # FM-1: build/felucca.fwsc (unchanged)
./build.sh --board smk37                     # SMK-37 Pro:   build/smk37-pro/felucca-smk37-pro.fwsc
./build.sh --board smk37 --model elite       # SMK-37 Elite: build/smk37-elite/felucca-smk37-elite.fwsc
FELUCCA_SMK_FLASH=1 ./build.sh --board smk37 # the same, with the flash store on (see "Flash")
tests/run_smk_tests.sh                       # the SMK host tests (tests/run_tests.sh runs them too, at its end)
```

`BOARD=smk37` and `MODEL=elite` in the environment work too. The sound's pinned layout is the SMK image's own,
`tools/audio_layout_smk37.txt` (both models), and `tools/audio_layout_smk37_flash.txt` for the flash build
(`FELUCCA_REPIN=1` records either anew).

### Identities

| | FM-1 | SMK-37 Pro | SMK-37 Elite |
|---|---|---|---|
| package identity | `FM-1_909` | `SMK-37 Pro_916` | `SMK-37 Elite_916` |
| `--release X.Y` | `FM-1_9XY` | `SMK-37 Pro_9XY` | `SMK-37 Elite_9XY` |
| update loader | `ota-FM-1_900` | `ota-SMK-37 Pro_900` | `ota-SMK-37 Elite_900` |
| update record | `ota-FM-1_015` | `ota-SMK-37 Pro_016` | `ota-SMK-37 Elite_016` |
| USB product | `FM-1` / `FM-1 Update` | `JIANT SMK-37` / `JIANT SMK Update` | the same |
| version string | `BYTE v1.6.1` | `BYTE v1.6.1` | `BYTE v1.6.1` |
| store owner tag (0xAF000) | none | `SMK37DATABYTE` | `SMK37DATABYTE` |

The SMK identity carries BYTE's own version, as a release build does: `_9` and the first two numbers of
`FELUCCA_VERSION` ("BYTE v1.6.1": `_916`; `tools/build.py` `smk_version_digits`). The JIANT SMK port's packages
are `SMK-37 Pro_909` / `SMK-37 Elite_909`, so JIANT Studio's installer can tell a BYTE SMK package from a JIANT one by
the identity alone (and by the version string, `BYTE v...`, as on the FM-1). The model's name keeps the stock
firmware's own prefix, so the stock updater takes it.

### What the SMK build changes

| | FM-1 | SMK-37 |
|---|---|---|
| define | none | `-DBOARD_SMK37=1 -DSMK_MODEL="SMK-37 Pro"` (or `"SMK-37 Elite"`) |
| flash.bin (PRCT) | 0x93000 | 0x9D000, with the stock v016 region table |
| package entries | flash.bin, ota.bin, bt.bin, c2.bin | flash.bin, ota.bin |
| second code segment (`c2`) | flash 0xC8000-0xD1FFF, its own entry | flash 0x93000-0x9CFFF, the app area's tail inside flash.bin, enciphered with the chip key as the rest of the app area (the JIANT port's fix 8fe0cc29), checked at power-on (`seg2.c` `bt_hw_seg`) |
| the FM-1's Bluetooth-segment code (`.btapp`) | in bt.bin at 0xEA000 | in the image (`core.h` `BTAPP_FN` empty); what of it calls into `c2` is checked as gated (`tools/build.py` `C2_GATES_SMK`) |
| user wavetables (`wt_store.c`) | 0xD2000-0xD7FFF, directory 0xDA000 / 0xDB000 | 0xE2000-0xE7FFF, directory 0xE8000 / 0xE9000 (store B's tail, `wt_play.c`) |
| Bluetooth (`FELUCCA_BT`) | on | off (`#error` if on) |
| USB HOST | on | off |
| TRS MIDI IN (UART1, PH8) | on | off: PH8 is a key-matrix row (`#error` if on) |
| TRS MIDI OUT (`FELUCCA_SMK_TRS`) | none | on: UART1 TX on PC7 |
| key velocity | `vel.c`, `vel_diag.c` (carbon pills) | the HAL's two-contact time and pad peaks (`hal/smk_input.h`) |
| LCD | SPI1 group B, PC7 CS, backlight PA2 | SPI1 group A: PB6 CLK, PB7 DO, PC8 CS, PB5 D/C, no backlight control |
| input HAL | `hal/fm1_input.h`, `hal/fm1_adc.h` | `hal/smk_input.h` (also stands in for `fm1_adc.h`) |

**Room (v1.6.1).** RAM-only (the default): the image is **554724 B of the 584336 B slot: 29612 B free**; the second
segment **30480 B of 40960: 10480 B free**; RAM .data+.bss 88776 B of 98304; the pool's spare 17536 B; RAM code
64028 B of 68672. The flash build (`FELUCCA_SMK_FLASH=1`): 561852 B, **22484 B free**; segment 34076 B, 6884 B free.
Both models are the same size. Nothing of BYTE's sound or UI had to be left out for room (the generator, ALIEN, all
engines are in): what is missing is what the SMK's hardware or its flash cannot have (below).

## The controls (Rhythmer's layout)

| SMK-37 (printed) | JIANT BYTE |
|---|---|
| K1 | **MASTER** (a virtual pot: 24 steps a detent) |
| K2 | **SELECT** (the section's pages) |
| K3 | **ALGORITHM** (the track) |
| K4 | **PRESETS** |
| K5..K8 | **KNOB 1..4** (the screen's four page knobs) |
| PATCH | HOME (held: the MENU) |
| PARA | EDIT |
| CHORD | ENV |
| NOTE REPEAT | LFO |
| SCALE / FX / GLOBE / ARP / SEQ | SCL / FX / GLO / ARP / SEQ |
| BT | SAVE (not Bluetooth) |
| SEQ PLAY | PLAY (again: STOP) |
| SEQ REC | REC |
| OCTAVE- / OCTAVE+ | OCT- / OCT+: the octave, back / YES on action pages and dialogs, HOME's ideas, ALIEN's REC / ERASE, as on the FM-1 |
| OCTAVE- + OCTAVE+ held 5 s | UBOOT (the update mode), as the FM-1's OCT- + OCT+ |
| OCTAVE- + OCTAVE+ at power-on | HARDWARE CALIBRATION (it asks by the printed names and K2..K8; table magic `PNS7`) |
| OCTAVE- + BT at power-on | MENU > DISPLAY > PANEL A this time, as the FM-1's OCT- + SAVE |
| < / > | the page before / after (one SELECT detent; not in a dialog) |
| KNOB BANK | the pads **PLAY <-> STEPS** (its LED lit in STEPS, blinking while a change waits for the pads) |
| FADER BANK | the faders **LEVEL -> PAN -> REVERB -> DELAY** (its LED lit for PAN, REVERB, DELAY) |
| the 37 keys | all through the FM-1's key path (below) |
| 16 pads | PLAY: the FM-1's 16 white keys; STEPS: the page's 16 steps |
| F1..F4 | the bank's value of T1..T4; with T5 or T6 selected F1 / F2 are T5 / T6 (F3, F4 nothing); pick-up |
| PITCH / MOD wheels | pitch bend / modulation (CC1, the matrix's MOD WHEEL) of the selected track, self-calibrating |
| SUSTAIN pedal | sustain; CC64 on the selected track and to MIDI OUT (either polarity: its reading at power-on is "up") |
| TRS MIDI OUT (3.5 mm) | what MENU > CONTROL > MIDI OUT sends over USB, also out of the jack, track n on channel n |

**Keys.** All 37 go through the FM-1's key path (`seq.c` `keyboard_block`, `kb_map`, `key_on` / `key_off`), with
velocity: SCL's key maps, CHORD, STRUM, ARP, KEY SPLIT, recording, DRONE CLAY, DRUM-W, MIDI OUT. The central 27
(F3..G5) are the FM-1's 27 keys and do all the FM-1's keys do on every page (the layers' shortcuts, NAME, the DRUM
grid, LIVE KEYS, ALIEN's captures and controls). The outer ten (C3..E3, G#5..C6) play extra notes (MIDI 48..52 and
80..84 at OCT 0, moved by OCT; a DRUM track: a lane each); they are silent where the keys are the UI's (a layer, NAME,
the DRUM grid, LIVE KEYS, the splash) and on an ALIEN part (its keys are the radio's). A key struck again before a
full lift sounds again; the pedal holds a key let go until it is up.

**Pads.** Pad n is hardware pad n - 1: 1..8 the top row, 9..16 the bottom row. PLAY: the FM-1's 16 white keys F3..G5
on every page, at the velocity hit. STEPS: the 16 steps of the SEQ page shown (the DRUM grid: the lane picked): a pad
on an empty step writes it (melodic: the keys' last note), on a full step clears it when let go; hold a pad + K5..K8
for a parameter lock on that step. KNOB BANK's change waits until every pad is let go. The pads' LEDs: PLAY the
FM-1 keys' picture; STEPS the steps in the track's colour, the cursor white, the playhead bright, past LEN dark.

**Faders.** A fader moves its value only once it meets it (within 2 / 127, or crossing it); until then the screen says
`F2 PICK UP: UP` / `DOWN`. A bank change, a change of track window or the value changed elsewhere arms the pick-up
again, so loading a project never jumps to the faders.

**LEDs.** On / off only: what breathes on the FM-1 blinks (~1 Hz); no idle glow (MENU > LEDS INV lights the idle
ones); SEQ PLAY green while playing; ARP lit with HOLD on (BYTE v1.5.0), as on the FM-1. The screen's texts still name
the FM-1's controls (HOME, SCL, KNOB 1).

## What is missing on the SMK

- **Bluetooth**: MENU > SYSTEM > BLUETOOTH (BLE MIDI, AIR) and EXT's **SWARM** source (it listens to the radio). The
  SMK's Bluetooth-segment flash is its USRFLASH / USR; the pairing (BTIF) is never written.
- **TRS MIDI IN** (its pin is a key row); MENU's TRS IN counter reads 0. TRS MIDI **OUT** is there.
- **USB HOST** (a USB-MIDI keyboard or an audio interface on the port, EXT's AUDIO IN from one); EXT's AUDIO IN from a
  computer (USB audio) is there.
- **Storing** in the default build: it is RAM-only. Settings, projects, songs, user presets and user wavetables are
  lost at power-off, Studio's backup restore and wavetable uploads answer "no flash", and the in-app M-UPGRADE entry is
  off (install with the stock updater: OCTAVE- + OCTAVE+ held 5 s gives UBOOT). `FELUCCA_SMK_FLASH=1` turns the store
  on (below).
- The FM-1's carbon-pill **AFTERTOUCH** and **VEL LEARN** (MENU > CONTROL), and the velocity diagnostic; VELOCITY sets
  the keys' and pads' curve.
- The browser emulator has no SMK mode; `tools/fm1_install.py` knows no SMK models.

Do **not** install the FM-1 package on an SMK, nor an SMK package on an FM-1: the FM-1's loader cannot be changed (its
build stays byte-identical) and does not know the SMK's map. BYTE's SMK loader and update entry refuse an FM-1 package.

## Flash: RAM-only by default

The SMK's flash holds factory data that cannot be recreated: the per-unit key and pad calibration (USRTRIM) and the
Bluetooth pairing (BTIF). The default SMK build never erases or writes the flash: `storage_hw.c` and `ota_hw.c` refuse
every erase and write at compile time unless the build has `FELUCCA_SMK_FLASH=1`, and `flash_ok` is the constant 0.

With `FELUCCA_SMK_FLASH=1` the store works only on the SMK's own flash part (JEDEC 0xEB6014) and only in these windows
(`hal/fm1_flash_map.h`, `storage.c`):

| range | what | BYTE |
|---|---|---|
| 0x00000-0x03FFF | head (SPL, isd_config) | never written |
| 0x04000-0x9CFFF | app area (stock PRCT) | the update loader only; its tail 0x93000-0x9CFFF the second code segment |
| 0x9D000-0xBAFFF | VM | store A: settings, the 4 projects (song 1), user presets' FM6 pair, autosave, song index, song 2, user preset banks; the owner tag `SMK37DATABYTE` at 0xAF000 |
| 0xBB000-0xBFFFF | VM | OTA staging; the update record at 0xBFF00 |
| 0xC0000-0xC1FFF | BTIF, USRTRIM | **never** |
| 0xC2000-0xE9FFF | USRFLASH | store B: songs 3..6 (0xC2000-0xE1FFF), the user wavetables (0xE2000-0xE7FFF) and their directory (0xE8000 / 0xE9000), only after the stock marker's release |
| 0xEA000-0xEAFFF | USRFLASH's end marker | erased once, whole, before the first write into store B (stock then rebuilds its mapping) |
| 0xEB000-0xF3FFF | unlisted | store C: spare |
| 0xF4000-0xFFFFF | USR, free, key_mac | **never** |

The guards: the RAM flash driver refuses any range `FL_GUARD` refuses (`FL_RANGE_OK && !FL_PROTECTED`, a second net
over the head, BTIF, USRTRIM, USR, 0xFE000 and key_mac, also under the loader's own allow-list); `storage_hw.c` allows
only stores A, B, C and the marker's whole-sector erase; on the first boot over another firmware's store (another
port's tag, **the JIANT SMK port's `SMK37DATAJIANT` included**: its records are JIANT FM's formats) BYTE clears stores
A, B, C and tags the store, keeping an intact stock mapping in store B until BYTE first writes there; the update entry
stages only in 0xBB000-0xBFFFF and refuses an FM-1 package (-15), another region table (-16) or a USR image elsewhere
(-17); BYTE's SMK update loader writes only the app area, erases records only in the OTA area, and refuses an FM-1
package, another region table and any package with a `bt.bin` or `c2.bin` entry (-14).

## Host tests

`tests/run_smk_tests.sh` (also run at the end of `tests/run_tests.sh`):

- `tests/smk_flash_test.c`: the map and its guards (every protected sector, page and byte against every allow-list and
  the driver's net; straddling and wrapping ranges), BYTE's store table (30 objects, A/B, the wavetables' sectors, no
  overlap), a simulated SMK with patterns in every protected range (first boot over another port's store and over the
  JIANT SMK port's, every object saved and loaded, the marker released exactly once, forbidden erases and writes
  refused, every protected byte compared after).
- The RAM driver uses `FL_GUARD`; the default build is RAM-only with no Bluetooth segment; `wt_play.c`'s SMK place for
  the user wavetables is the tested one.
- `tests/smk_map_test.c`: the printed buttons and K1..K8 (`PNS7`); **all 37 key ids through the HAL and the key path**
  at OCT -3..+3 on T1..T6 (a key_on each of its own note at its velocity, its release a key_off on the track it started
  on), re-strikes, a layer / NAME / the DRUM grid / the splash / an ALIEN part (the outer keys silent), a DRUM track's
  lanes, the pedal's sustain, the wheels on genkigenki's measured ranges, the pads PLAY / STEPS and KNOB BANK's change
  waiting for the pads, FADER BANK's cycle, the T5 / T6 window and the pick-up.
- `seq.c` holds 37 keys on the SMK (`KB_NK`, the outer ten mapped, the 27 from `smk_kb_block`, the pedal's key-up).
- `tests/smk_keys_test.c`: Melodee's keybed test on `hal/smk_input.h` (two contacts, bounces, re-strikes, the outer keys,
  pads, curves).
- With the packages built: `tests/ota_test.c` (SMK: staging at 0xBB000, the model's record, the board check),
  `tests/smk_ldr_test.c` (the SMK loader on a simulated SMK, FM-1 and Bluetooth packages refused),
  `tests/smk_pkg_test.py` (identity, flash.bin 0x9D000, the stock v016 region table, no bt.bin, app.bin; with
  `SMK_STOCK=dir` holding `SMK37-Pro-V16.fwsc` / `SMK37-Elite-V16.fwsc` also the table's bytes against the stock ones).
- `tests/pool_align_test.py`: in the FM-1's and both SMK ELFs, `dc_hash` (ui.c `anim_st` lives in its last 64 B: the
  JIANT SMK port's crash after the splash, d22cb236) and the other type-punned arrays (`tools/build.py` `PUNNED`) on
  4 bytes. BYTE already had that fix on every board (v1.4.2: `dc_hash` aligned(4)); on the SMK link three narrow
  arrays land at 2 mod 4 (`lofi_prg_id`, `wt_key`, `wt_bkey`: 16-bit elements only), reviewed into `NARROW_OK`.

## Untested on hardware

Everything. In particular: the SMK SPL booting this image and the stock updater taking the package; the second code
segment in flash.bin's tail read deciphered; the keys (the outer ten above all: C3..E3 and G#5..C6), the pads, the
faders' banks and direction, the wheels' calibration on other units, the pedal, the button and pad LEDs; TRS MIDI OUT
(the signal on PC7, the adapter's wiring, the timing); the LCD orientation and SPI speed; with `FELUCCA_SMK_FLASH=1`
the flash part's id, the marker's release and BTIF / USRTRIM byte-identical before and after.

## Credits

- **Rhythmer** by **Jazzy Rhythmer** (https://github.com/JazzyRhythmer/Rhythmer, GPL-3.0), a fork of JIANT for the
  FM-1 with an SMK-37 Pro build: the control layout (K1..K8, the buttons, KNOB BANK's PLAY / STEPS pads, FADER BANK's
  four banks with the T5 / T6 window and pick-up), all 37 keys through the original key path with the outer ten as
  extra notes, and the TRS MIDI OUT driver.
- **genkigenki** (M. Geisler): the SMK-37 board layer (https://github.com/genkigenki/Felucca, branch `smk37`), which
  `hal/smk_input.h` is (via Melodee), and the porting reference https://github.com/genkigenki/fm1-to-smk37 (the key
  matrix, the encoders' order, the pads' rows, the mux addresses, the wheels' measured ranges, the TRS MIDI OUT pin).
- **Melodee** (Kerem Kilic, Ellic Studio; Leo Kuroshita, Hügelton Instruments): `BOARD_SMK37`, the flash map, the store
  owner tag, the LCD wiring, the pad LEDs, the panel table and the keybed test, adapted with their attribution lines.
- **The JIANT SMK port** (JIANT BIO V10.8.92 + SMK, Juan Jiant): the layer ported here (`smk.c`, `smk_kb.c`,
  `smk_map.h`, `smk_midi_out.h`, `hal/smk_uart_tx.h`, `hal/fm1_flash_map.h`, the build and package options, the tests),
  with its fixes: the second code segment enciphered as the app area (8fe0cc29) and the `dc_hash` alignment (d22cb236).
- M-VAVE's open SMK firmware was used for hardware facts only; no M-VAVE SDK binary is linked or copied.

## MIDI controller

The SMK-37 as a MIDI controller and nothing else (`firmware/src/smk_ctl.c`, its rules `smk_ctl.h`): the synth stopped and
silent, deaf to MIDI, every control sending MIDI over **USB and out of the TRS jack** at once.

- **In and out**: hold **KNOB BANK + FADER BANK for 1 s**. Or hold **KNOB BANK at power-on**. The *MIDI* package
  (`FELUCCA_SMK_CTL=1`) starts in it at every power-on; there, KNOB BANK held at power-on starts the synth.
- The build is RAM-only: the setup is kept while going in and out, and is the default again after a power-off.

| Control | Sends |
|---|---|
| 37 keys | notes C3..C6 (48..84) at their velocity, channel 1; OCTAVE -/+ -4..+4, both together 0 |
| PITCH, MOD, SUSTAIN | pitch bend, CC 1, CC 64 |
| 16 pads | notes 36..51 at their velocity, channel 10 (GM drums); pressure if asked |
| K1..K8 | KNOB BANK A: CC 20..27, B: 102..109, C: 110..117 (its LED dark, lit, blinking) |
| F1..F4 | FADER BANK A: CC 28..31, B: CC 3, 9, 14, 15 (its LED dark, lit); sent only when moved |
| < / > | PROGRAM CHANGE, the one before / after |
| SEQ PLAY / SEQ REC | CC 118 / 119, and MMC play / stop / record over USB (or START / STOP) |
| ARP, NOTE REPEAT, SCALE, CHORD | CC 80, 81, 82, 83 (127 pressed, 0 let go) |
| PATCH, PARA, FX, SEQ | CC 85, 86, 87, 88 |
| BT | PANIC: every note let go, ALL NOTES OFF |
| GLOBE | the setup page: K1 KEYS CH, K2 PADS CH, K3 KNOBS ABS / REL (two's complement), K4 PLAY REC +MMC / CC / +START, K5 VELOCITY, K6 PAD 1's note, K7 PRESS (the pads' pressure: OFF, POLY, CHAN), K8 PADS 1-8 the TOP or the LOW row |

A CC the host sends back for a knob or a fader moves the value shown, so an absolute knob goes on from where the DAW has
it; a note on the pads' channel lights its pad. *Untested on hardware*; the host test is `tests/smk_ctl_test.c`.
