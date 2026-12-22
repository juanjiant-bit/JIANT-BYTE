#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
# Portions Copyright (C) 2026 Juan Ignacio Antonucci (Juan Jiant)
"""Build Felucca: the app, the update loader and an installable .fwsc package.

  tools/build.py [--release X.Y[-suffix]] [--board fm1|smk37] [--model pro|elite]

Outputs in build/: felucca.bin (app), loader/ota.bin (update loader),
felucca.fwsc (package). A release build (--release X.Y) writes felucca-X.Y.fwsc and a folder
release-X.Y/ with the package, the app, SHA256SUMS, the sample attribution and the licence files.
See BUILDING.md for the toolchain and the SDK.
--board smk37 (the M-VAVE SMK-37 Pro / Elite, docs/SMK37.md) builds with -DBOARD_SMK37=1 into build/smk37-MODEL/
(felucca-smk37-MODEL.fwsc, identity "SMK-37 Pro_9XY" / "SMK-37 Elite_9XY", XY BYTE's version: smk_version_digits); the
FM-1 build gets no new flag.

The JieLi toolchain is Linux x86-64 only. JIELI_TOOLCHAIN points at it; on
macOS (or with JIELI_DOCKER=1) each tool runs in a linux/amd64 container.
"""
import argparse
import hashlib
import os
import platform
import re
import shutil
import struct
import subprocess
import sys
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

SRC = Path(__file__).resolve().parents[1]
FW = SRC / "firmware"
OUT = SRC / "build"
GEN = OUT / "gen"
LDR = OUT / "loader"
sys.path.insert(0, str(SRC / "tools"))
import fm1pkg_make  # noqa: E402
import bzblk  # noqa: E402
import lz4blk  # noqa: E402
import size_fns  # noqa: E402

APP_XIP = 0x02000120                # app.bin offset 0 in the XIP map; the SPL jumps here
APP_SLOT = fm1pkg_make.APP_SLOT
LOADER_LOAD = 0x01C0A800
POOL_END = 0x01C653C0            # (devcpu3: 34.5 KiB lower, gfx.c's canvas halved) (devcpu2: 7.5 KiB lower, usb.c rs_tab halved) (JIANT 0.6.78) app.ld: POOL's end, RAMTEXT's start (0.6.97, 0.7.0: up 4 KiB each; 0.9.9-beta4: 9 KiB lower;
                                 # 0.9.9-stab: 1 KiB lower, the 320 MHz switch's RAM code)
RAMTEXT_END = 0x01C76000         # .. RAMTEXT's end (the user stack's guard band)
LOADER_NAME = b"usb_hid_ota.bin"    # the file name the SPL looks for
DOCKER_IMAGE = os.environ.get("JIELI_DOCKER_IMAGE", "debian:bookworm-slim")
CFLAGS = ["-Os", "-ffunction-sections", "-fno-builtin", "-Wall", "-Wno-unused-function", *os.environ.get("FELUCCA_XCFLAGS", "").split()]
LINE = re.compile(r"^\s*([0-9a-f]+):\s+((?:[0-9a-f]{2} )+)\s*\t(.*)$")

# SDK files of AC79NN_SDK_V1.2.1_2023-12-13 (the tested version)
SDK_SHA256 = {
    "uboot.boot": "4e3b4c220dc96641cb5a723f41e68ce41d5261ae9434bb33fbd7f2c59976ded4",
    "cfg_tool.bin": "276579954f076886a6a7694f65dc71c034a63a2c204b76749065c0ac7b010d1b",
    "cfg/eq_cfg_hw.bin": "41167491bffed4651750719c973d2758adeb9021a5670d02d6a53c85ed80ea7d",
}

PRODUCT = "FM-1_909"                # package identity; release builds are FM-1_9XY
# (JIANT, after Melodee's build.py) the target board: fm1 (default) or smk37 (--board / $BOARD). The FM-1 build gets
# no new flag (byte-identical); the SMK-37's goes to a folder of its own, so build/felucca.* stay the FM-1's
BOARD = "fm1"
BOARD_DEFS = {"fm1": [], "smk37": ["-DBOARD_SMK37=1"]}
MODEL = "pro"                       # smk37: the model's name (--model / $MODEL; fm1pkg_make.MODELS)
VERSION = None                      # FELUCCA_VERSION for release builds (default: firmware/src/felucca.c)


def toolchain():
    tc = os.environ.get("JIELI_TOOLCHAIN")
    if not tc or not (Path(tc) / "pi32v2" / "bin" / "clang").exists():
        raise SystemExit("JIELI_TOOLCHAIN must point at the JieLi Linux toolchain "
                         "(the directory with pi32v2/ and common/; see tools/get_toolchain.sh)")
    return Path(tc).resolve()


def use_docker():
    native = platform.system() == "Linux" and platform.machine() in ("x86_64", "AMD64")
    return os.environ.get("JIELI_DOCKER", "0" if native else "1") == "1"


def tc(tool, *args):
    """run a toolchain binary (pi32v2/bin/..., common/bin/...) with cwd SRC; paths relative to SRC"""
    rel = [str(Path(a).resolve().relative_to(SRC)) if isinstance(a, Path) else a for a in args]
    if tool == "cc":                # the toolchain's cc wrapper needs python3; call clang directly
        tool, rel = "pi32v2/bin/clang", ["-target", "pi32v2", *rel]
    if use_docker():
        cmd = ["docker", "run", "--rm", "--platform", "linux/amd64", "-v", f"{SRC}:/work",
               "-v", f"{toolchain()}:/opt/jieli:ro", "-w", "/work", DOCKER_IMAGE, f"/opt/jieli/{tool}", *rel]
    else:
        cmd = [str(toolchain() / tool), *rel]
    r = subprocess.run(cmd, cwd=SRC, capture_output=True, text=True)
    if r.returncode:
        sys.stderr.write(r.stdout + r.stderr)
        raise SystemExit(f"build: {tool} failed")
    if r.stderr.strip():
        sys.stderr.write(r.stderr)
    return r.stdout


def tc_all(*cmds):
    with ThreadPoolExecutor(len(cmds)) as ex:
        return list(ex.map(lambda c: tc(*c), cmds))


def generate():
    """generated headers (UI fonts, keycaps, palettes, tables, samples)"""
    GEN.mkdir(parents=True, exist_ok=True)
    for old in ("felucca_font.h", "felucca_icons.h", "ui_font_x.h",     # headers of the bitmap font and icon atlas, the 5 x 7 face,
                "ui_icons.h", "ui_shapes.h"):   # (UI phase 1) the Fukiai icons' cells and JIANT FM's line art: linked by nothing
        (GEN / old).unlink(missing_ok=True)
    tools = SRC / "tools"
    cmds = [[tools / "gen_aa_font.py", GEN / "ui_fonts.h", "--preset", "byte-readable", "--kern-min", "4"],   # (snd7: pairs under 1/4 px dropped)   # (gen_aa_font.UI_PRESET),
            [tools / "gen_about.py", GEN / "about_notices.h", FW / "src" / "ui_menu.c"],
            [tools / "gen_aa_keycaps.py", GEN / "ui_keycaps.h"],
            [tools / "gen_ui_palettes.py", GEN / "ui_palettes.h"],
            [tools / "gen_tables.py", GEN / "felucca_tables.h"],
            [tools / "gen_drum_maps.py", FW / "src" / "gen_tables.c", FW / "src" / "song_dice.c", GEN / "gen_drum_maps.h",
             GEN / "dice_bars.h", GEN / "gen_bass.h"],   # (0.9.7)
            [tools / "gen_help_z.py", FW / "src" / "clay.c", GEN / "clay_how.h"],   # (funcbank, flash) CLAY_HOW packed
            [tools / "gen_help_z.py", GEN / "text_z.h", FW / "src" / "ui_input.c", "KNOB_HINT", FW / "src" / "ui_input.c",
             "MSRC_FULL", FW / "src" / "ui_input.c", "MDST_FULL",
             FW / "src" / "ui_draw.c", "HELP_S"]]   # (v1.4a1: FUNC's tips, GROOVE's and its keys' words retired)   # (v1.1b1, VIS's room) the UI's longest texts packed the same way
    procs = [subprocess.Popen([sys.executable, *map(str, c)], stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                              text=True) for c in cmds]
    failed = []
    for c, p in zip(cmds, procs):
        sys.stdout.write(p.communicate()[0])
        if p.returncode:
            failed.append(c[0].name)
    if failed:
        raise SystemExit(f"build: {', '.join(failed)} failed")
    # (BYTE 0.17) every character of the firmware's strings in the faces that draw it (S M keep only the extras used)
    p = subprocess.run([sys.executable, str(tools / "check_glyphs.py"), str(GEN / "ui_fonts.h"), str(FW / "src"), str(GEN)],
                       stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
    sys.stdout.write(p.stdout)
    if p.returncode:
        raise SystemExit("build: check_glyphs.py failed")


# ---- update loader

def crc16(d, c=0):
    for b in d:
        c ^= b << 8
        for _ in range(8):
            c = ((c << 1) ^ 0x1021) if c & 0x8000 else c << 1
        c &= 0xFFFF
    return c


def ldr_head(dcrc, a, b, attr, name):
    body = struct.pack("<HIIBBH16s", dcrc, a, b, attr, 0, 0, name)
    return struct.pack("<H", crc16(body)) + body


def ldr_wrap(image):
    """ota.bin = outer JLFS head (32 B) + inner head (32 B, load address) +
    blocks [clen u32][dlen u32][LZ4 block], dlen 4096 except the last"""
    blocks = bytearray()
    for i in range(0, len(image), 4096):
        raw = image[i:i + 4096]
        c = lz4blk.compress(raw)
        if len(c) > 4096 or lz4blk.decompress(c) != raw:
            raise SystemExit(f"loader: block {i // 4096} does not compress below 4096 B")
        blocks += struct.pack("<II", len(c), len(raw)) + c
    inner = ldr_head(crc16(image), len(image), LOADER_LOAD, 0, LOADER_NAME)
    body = inner + bytes(blocks)
    return ldr_head(crc16(body), 0x20, len(body), 0x41, LOADER_NAME) + body


def build_loader():
    LDR.mkdir(parents=True, exist_ok=True)
    src = FW / "loader"
    flags = [*CFLAGS, *BOARD_DEFS[BOARD], "-Ifirmware/hal", "-Ifirmware/src"]
    tc_all(("cc", "-c", src / "crt0_ldr.S", "-o", LDR / "crt0_ldr.o"),
           ("cc", *flags, "-c", src / "loader.c", "-o", LDR / "loader.o"))
    elf = LDR / "loader.elf"
    tc("pi32v2/bin/ld", "--gc-sections", "-e", "_start", "-T", src / "loader.ld",
       LDR / "crt0_ldr.o", LDR / "loader.o", "-o", elf)
    _, dis, hdr, syms = tc_all(("common/bin/objcopy", "-O", "binary", "-j", ".text", elf, LDR / "loader.bin"),
                               ("common/bin/objdump", "-d", elf),
                               ("common/bin/objdump", "-h", elf),
                               ("common/bin/objdump", "-t", elf))
    (LDR / "loader.dis").write_text(dis)
    for ln in hdr.splitlines():     # the loader rewrites the flash: nothing may run from XIP
        p = ln.split()
        if len(p) > 4 and p[1].startswith(".") and int(p[3], 16) >= 0x02000000 and int(p[2], 16):
            raise SystemExit(f"loader: section {p[1]} at {p[3]} is outside RAM")
    image = (LDR / "loader.bin").read_bytes()
    if not image or len(image) > 0x14000:
        raise SystemExit("loader: image empty or too big")
    ota = ldr_wrap(image)
    (LDR / "ota.bin").write_bytes(ota)
    bss = [int(ln.split()[0], 16) for ln in syms.splitlines() if ln.rstrip().endswith("_bss_end")]
    print(f"loader: image {len(image)} B at {LOADER_LOAD:#x}" + (f", bss end {bss[0]:#x}" if bss else ""))
    print(f"loader: ota.bin {len(ota)} B")
    return ota


# ---- app

# (JIANT 0.6.78) core 0's hottest audio code, run from RAM (app.ld .hot_text, src/core.h FELUCCA_HOTRAM): the mix, the
# master, the FX layer, the SLICER, and core 0's own copies of a part's mix and the buses (core 1 runs the flash ones)
# (0.9.9-beta4) and the buses' per-block code both cores run (fx.c fx_buses, from fx_run0 on either core): the delay's
# line (dly_lo and its helpers), the reverb models and their dispatch, the chorus's admission, the DIST's shapers; the
# I-cache (32 KiB, shared by both cores and the UI) kept for the engines (Kirill's audit, LOOM-8)
HOT_FNS = ("mix_block", "mix_part_m0", "fx_run0",
           "dly_rate",                  # (devcpu2: dly_lo, the delay past its full rate's TIME, in the flash: core 1's)
           "rev_run", "rev_room", "rev_cloud",   # (devcpu2: rev_idle and SPRING in the flash, core 1's: rev_run tests the
                                        # reverb's certificate first; their room the parts' filter and MATH's render)   # (as JIANT FM V10.7.56: rev_spring_side and rev_room_mod from flash, fx.c calls them through a register: the room)
           "cho_admit",                 # (devcpu2: dist_shape back in the flash, DIST AMP's only, its room the
                                        # leveler's) (devcpu: SHIMMER and RESO from the flash, as ROOM's MOD / WIDE (LOAD LITE plays
                                        # them as ROOM / SPRING), the SLICER's bus (its clock alone while off) and DIST
                                        # AMP's loop too: their room the engines'. CLOUD stays: the GEN songs')
           # (BYTE 0.16, CPU) the master chain, a block a call (master_run; was master_out, a sample a call): one copy,
           # called from mix_block and perf_master (inlined in both, RAMTEXT overflowed by 672 B)
           "master_run",
           "dac_block",                 # (tailfix) the DAC's 24-bit words with the master's Q17 (audio.c's loop was it)
           # (devcpu) the small helpers the audio runs every block, each nearly whole (a cache line of the flash, ~1 us
           # on the FM-1, for every 32 bytes it runs: what the device's time goes by, not the instructions), and the
           # parts' per-block code: the buses' (the chorus's LFO, the delay's wow, glide, tone), the matrix's, a part's
           # sides (drum_side_begin), the macros' master, the sequencer's per-block passes, the voices' count
           "dly_wow_adv", "cho_lfo", "dly_rev_set", "shift_step_pass", "pt_walk", "clay_off",
           "mod_track_desc", "mod_end", "mod_voice_add", "drift_noise", "macro_master", "drum_side_begin",
           # (devcpu) the engines' small per-block code: MATH / FUNC (lofi_block, lofi_run), DRUM-W (dw_frame,
           # drum_amp), WAVE (wave_prog, wph_init)
           "lofi_block", "lofi_run", "dw_frame", "wave_prog", "wph_init", "nav_sec",
           # (devcpu) a voice's block, every engine's (its envelopes, glide, pitch, the matrix's call, the render's)
           "voice_block",
           # (devcpu) MATH's FLOAT render (the GEN songs' MATH: ~1.6 KB of it every block it sounds; lofi_mut its
           # VAR's, BYTE's too)
           "lofi_float_render", "lofi_mut",
           # (devcpu) an idle MATH part's every block: its formula looked up (lofi_block, compiled before the note)
           "lofi_prog",
           # (devcpu2) core 1's job (its block's buses and parts: from the flash's end it no longer reaches the RAM
           # code, 7.5 KiB lower)
           "mc_job",
           # (devcpu2) the flash's dearest lines a block for their bytes (the lines model: tests/cpu_lines_test.py),
           # in the room the USB resampler's halved table gave: the parts' count of voices,
           # WAVE's per-block frames and its render, the split, the buses' tone and ROOM MOD (CLOUD's), DRUM-W's
           # bus, MATH's time, the formulas' interpreter
           "voice_limit_apply", "wave_block", "mc_split", "tone_set",
           "wave_render", "lofi_time", "wave_phw", "drum_bus",   # (v1.3b4: rev_room_mod gone, FM V10.8.81's ROOM one kernel, rev_room)
           "fvm_exec", "wf_read", "dly_rd_q", "gr_one", "dly_drive", "dly_band",
           # (devcpu2) the matrix's block, every part's (its sources)
           "mod_begin", "mod_tsrc",
           # (devcpu2) a part's small per-block calls (its level and pan's gains, the FILTER's post, FUNC's tick and
           # voice, the cross-mod's env), the SLICER's on, MATH's sync
           "mp_gains", "track_post", "fn_tick", "fn_voice", "xm_env", "slicer_on", "lofi_sync",
           # (devcpu2) the leveler (every block, the master's), the matrix's KEYS shapes, DRUM-X's fall
           # (each nearly whole, every block): in the room of dist_shape (DIST AMP's only), fx_glide (core 1's) and
           # trackgen_ok
           "lev_block", "kx_shape", "dx_fall",
           # (devcpu2) a part's FILTER (tf_run), MATH's BYTE / FLOAT voice (lofi_render), the LFO's wave, core 1's parts
           # into the mix: in the room of the buses' rarer code above (core 1 has the time)
           "tf_run", "lofi_render", "lfo_wave", "mc_join",
           # (devcpu2) a kit's lane, FUNC's filter, a square root (the unison's), DRUM-X's 2^x
           "drum_lane_of", "fn_coef", "isqrt32", "dx_pow2")
# (devcpu3) more of the sound's per-block code in RAM, in the room the UI's halved canvas gave (gfx.c CV_MAX, app.ld
# RAMTEXT 34.5 KiB lower): placed first in .hot_text (app.ld .hot_text.lo.*), the lowest of the RAM code, so what was
# there stays where it was (a call reaches +-4 MiB: the flash's end is past what RAMTEXT's bottom reaches)
HOT_LO = (
    # the sequencer's per-block passes, core 0's (cpufix: its step, seq_step, and a note's start, trk_note_on, a
    # step's and a note's alone, back in the flash: their 7.4 KiB FUNC's library's, below)
    "seq_tick_body", "seq_lane_rat", "seq_due", "seq_time",
    "shift_prepare_pass", "shift_ahead",
    # core 0's fixed work a block: the macros, the master's begin, the performance layer, the LIFE master, the duck,
    # PUNCH SEQ, FUGUE, the clips, the motion, the audio input's follower
    "mac_tick", "master_begin", "perf_begin", "pfx_block", "pfx_sound", "pfx_end", "life_master", "life_swim",
    "duck_block", "psq_block", "clip_block", "mo_block",   # (cpufix: FUGUE's tick and the input's follower, a feature's
                                        # alone, in the flash: their room FUNC's per-sample calls')
    # a part's per-block code, every engine's: its voices' half, the soft limit, the matrix's voice, the FILTER, the
    # pan, the gain
    "voice_half", "voice_soft", "mod_voice", "track_filter", "autopan", "part_gain",
    # DRUM-W (the owner's T2): its kit's render, body, modulators, envelopes, mix, sides, amp; DRUM-X's FX
    "drum_render", "dw_body", "dw_mods", "drum_env", "drum_mix", "drum_side_of", "drum_amp", "dx_run_fx", "kx_block",
    # (v1.4a1: FUNC retired, its render and acts gone) the formulas' block interpreter
    "fl_run", "fvm_blk_op", "fvm_op2", "fvm_want",   # (cpufix: func_desc lofi_desc, a value's change alone, in the flash)
    # WAVE's part (the GEN songs' WAVE parts on core 0)
    "wave_part")
# (v1.3b5) the user wavetables' audio code stays in the flash, as WAVE's frame drawing (wf_spec, wt_get): wt_uframe a frame
# a block while a part's frames are drawn, wt_uread only where WAVE has no frames (CAOS, QUANT, COMB on the line); the RAM
# code's room (~370 B past .eu_keep) went to WAVE's block, part and render and DRUM-W's frame, which branch to them
HOT_FNS = HOT_FNS + HOT_LO + (     # (devcpu3) with the RAM code before (in reach of the flash's end: seq_anchor, HIVE):
    "step_samples",                     # a step's samples (the sequencer's clock)
    "lofi_slot", "wf_comp",             # an idle part's every block: MATH's slot, WAVE's frame (eng_idx: the segment calls it)
    # (cpufix) FUNC's library (v1.1b12) a block at a time, every voice's every block: its runners (the block one, its
    # calls with a state, the sample loop y's programs take), the calls' own code and helpers, the formula's way in, the
    # 64-bit products' helpers (core.h); was all in the flash (the FM-1: a FUNC part ~0.5 ms a block)
    # (v1.4b2, the flash audit: FUNC's language off, FVM_FUNC_ON 0: its runners, library and music calls out, 8.3 KB)
    "fvm_run",
    "mul64", "umul64", "mul64_sh15",
    "fvm_op1", "fvm_eu", "sine_i",      # the operators, the groove's, the sine
    "dw_snare",                         # (v1.4b2) DRUM-W's SNARE layer, a sample at a time beside dx_run_fx (770 B)
    # (v1.7.0) ALIEN's every block (alien_smp.c): its run (clock, the templates' uniforms, the half rate's
    # interpolation) (a step's events, xa_step, the clock's rate, the envelopes, the noises, the per-voice render, a
    # chop's and the per-block pass, xa_block, in the flash: the room, 2 KiB kept)
    "xa_run", "xa_play", "xa_seg", "xa_trig", "xa_note", "xv_hat")   # (the song's block, its steps, the hat: every
                                                         # sample of every song)
    # (v1.4.9 .. v1.5.0: the ALIEN radio's voices here; v1.6.0: gone, the radio writes the tracks)
# (engopt) fx_rest out (432 B: it runs where the buses have nothing to do, its CPU not wanted) and dly_wow_adv (154 B,
# two sines a block): their room for the GRAIN delay's constants held in fx_buses (fx.c grk_set, gr_one)


def share_strings(ir, keep=()):
    """(V10.7.21) a string literal or a compound literal (a preset's MODS list ..) whose bytes sit whole inside another
    constant byte array (most often its tail: "BASS" in "PEDAL BASS", "OFF" in a packed name table) or equal one becomes
    an alias into it: the linker merges only .rodata.str1.1's tails, and not the strings moved into the layout's holes,
    the named tables nor the other literals. keep: names left alone; a section of its own (BTAPP ...) is never a target.
    (the IR, how many literals, their bytes)"""
    def unesc(s):
        return re.sub(rb"\\([0-9A-Fa-f]{2})", lambda m: bytes([int(m[1], 16)]), s.encode("latin-1"))
    arrays = []
    for m in re.finditer(r'^@("?[\w.]+"?) = (?:private|internal) (unnamed_addr )?constant \[(\d+) x i8\] c"(.*?)"'
                         r'(?:, align (\d+))?$', ir, flags=re.M):
        name, data = m[1].strip('"'), unesc(m[4])
        if name in keep or len(data) != int(m[3]):
            continue
        lit = (name.startswith(".str") and data.index(b"\0") == len(data) - 1) or name.startswith(".compoundliteral")
        arrays.append((-len(data), name, data, lit and int(m[5] or 1) == 1, m.group(0)))
    arrays.sort()
    kept, lines, n, saved = [], {}, 0, 0
    for size, name, data, lit, line in arrays:      # the longest first: a target is never itself an alias
        for t, tdata in kept if lit else ():
            at = tdata.find(data)
            if at >= 0:
                lines[line] = (f"@{name} = private unnamed_addr alias [{-size} x i8], bitcast (i8* getelementptr inbounds "
                               f"([{len(tdata)} x i8], [{len(tdata)} x i8]* @{t}, i32 0, i32 {at}) to [{-size} x i8]*)")
                n, saved = n + 1, saved - size
                break
        else:
            kept.append((name, data))
    ir = re.sub(r'^@"?\.(?:str|compoundliteral)[\w.]*"? = [^\n]*$', lambda m: lines.get(m.group(0), m.group(0)), ir,
                flags=re.M)
    return ir, n, saved


# (BYTE 0.16, CPU) this clang's pi32v2 back end lowers a division by a constant to its divide instruction (iterative,
# slow), never to a multiply: FORM alone filled the FM-1 (its oscillator 51 of them, called ~10 times a sample). In the
# audio's hottest functions each i32 udiv / urem / sdiv / srem by a constant becomes the multiply (one 32x32->64
# instruction) by floor((2^32-1)/d) and one correction: exact for every input (the estimate is at most one low)
DIV_FNS = ("fl_post", "fl_fm", "fl_run", "fvm_exec",
           "lofi_float_render", "lofi_byte_render", "voice_block")   # (DRUM-W's pads and bus, voice_half,
                                                         # track_render: their few out, the flash for FORM 4's recipes)   # (not the RAM code's, mix_part_m0 ..: its room)


def const_divs(ir, names=DIV_FNS):
    """(the IR, how many divisions turned into multiplies)"""
    k = [0]

    def udiv(x, d, p, rem):
        m = (2**32 - 1) // d
        o = [f"{p}a = zext i32 {x} to i64", f"{p}b = mul i64 {p}a, {m}", f"{p}c = lshr i64 {p}b, 32",
             f"{p}q = trunc i64 {p}c to i32", f"{p}m = mul i32 {p}q, {d}", f"{p}r = sub i32 {x}, {p}m",
             f"{p}g = icmp uge i32 {p}r, {d}"]
        if rem:                                                        # (only what is used: no optimiser after this)
            return o + [f"{p}s = select i1 {p}g, i32 {d}, i32 0", f"{p}ur = sub i32 {p}r, {p}s"]
        return o + [f"{p}i = zext i1 {p}g to i32", f"{p}uq = add i32 {p}q, {p}i"]

    def line(m):
        ind, dst, op, x, d = m[1], m[2], m[3], m[5], int(m[6])
        if d in (0, 1, -1) or (op[0] == "u" and d < 0):
            return m[0]
        a = abs(d)
        if op[0] == "u" and a & (a - 1) == 0:
            return m[0]
        k[0] += 1
        p = f"%dvq{k[0]}."
        out = []
        if op[0] == "s":
            out += [f"{p}n = icmp slt i32 {x}, 0", f"{p}ng = sub i32 0, {x}", f"{p}ax = select i1 {p}n, i32 {p}ng, i32 {x}"]
            ux = f"{p}ax"
        else:
            ux = x
        if a & (a - 1) == 0:
            sh = a.bit_length() - 1
            out += [f"{p}ur = and i32 {ux}, {a - 1}"] if op.endswith("rem") else [f"{p}uq = lshr i32 {ux}, {sh}"]
        else:
            out += udiv(ux, a, p, op.endswith("rem"))
        if op == "udiv":
            out += [f"{dst} = add i32 {p}uq, 0"]
        elif op == "urem":
            out += [f"{dst} = add i32 {p}ur, 0"]
        elif op == "sdiv":
            q = f"{p}uq"
            if d < 0:
                out += [f"{p}nq = sub i32 0, {p}uq", f"{dst} = select i1 {p}n, i32 {p}uq, i32 {p}nq"]
            else:
                out += [f"{p}nq = sub i32 0, {q}", f"{dst} = select i1 {p}n, i32 {p}nq, i32 {q}"]
        else:                                                          # srem: the sign of x
            out += [f"{p}nr = sub i32 0, {p}ur", f"{dst} = select i1 {p}n, i32 {p}nr, i32 {p}ur"]
        return "\n".join(ind + o for o in out)

    body = re.compile(r"^(\s+)(%[\w.]+) = (udiv|urem|sdiv|srem)( exact)? i32 ([%\w.]+), (-?\d+)\s*$", re.M)

    def fn(m):
        return body.sub(line, m[0])
    ir = re.sub(r"^define [^\n]*?@(" + "|".join(names) + r")\([^\n]*\{\n.*?^\}$", fn, ir, flags=re.M | re.S)
    return ir, k[0]


def hot_sections(ir):
    """HOT_FNS' definitions in the optimised IR given section ".hot_text.<name>"; (the IR, how many found)"""
    found = 0

    def put(m):
        nonlocal found
        found += 1
        return f'{m.group(1)} section ".hot_text.{"lo." if m.group(2) in HOT_LO else ""}{m.group(2)}" {{'
    ir = re.sub(r"^(define [^\n]*?@(" + "|".join(HOT_FNS) + r")\([^\n]*?)\s*\{$", put, ir, flags=re.M)
    return ir, found


# (0.9.9-snd3) the flash layout of the sound, pinned: from 0.9.9 to 0.9.10 +6 KB of UI code moved every engine's render
# 6 KB further through the XIP flash's small shared cache (none of the sound changed) and the owner's FM-1 went from fine to
# 94 % load and crackling. tools/audio_layout.txt keeps the order of every code section in .text and the address of what
# an interrupt reaches (tools/size_fns.py isr_reach: the audio ISR, TIMER5, the second core's jobs, the tables they read):
# each run of the sound's code starts at its recorded address ('@', the linker script build/layout.ld places it there),
# every audio function ('a') and constant table ('r') is checked at its address. Code the UI loses leaves a hole before
# the next run: build.py fills it with the UI's constant tables ('n': fonts, icons, ...; moved out of .rodata into
# .rodata.n.<name>), so the image shrinks while the sound stays where it was. FELUCCA_REPIN=1 records the layout anew
# (FELUCCA_REPIN=keep: in the order recorded before, V10.14)
# (after a change to the sound's code, which moves what follows it in its run)
LAYOUT = SRC / "tools" / "audio_layout.txt"
LAYOUT_LD = OUT / "layout.ld"
LAYOUT_CST = OUT / "layout_cst.ld"      # (v1.3b3) app.ld: the place of the sound's merged constants ('c' rows), see layout_ld


def map_inputs(text):
    """the linker map's input sections: [(section, address, size, object)]"""
    out, pend = [], None
    for ln in text.splitlines():
        if pend:
            m = re.match(r"^\s+0x([0-9a-f]+)\s+0x([0-9a-f]+)\s+(\S+)$", ln)
            if m:
                out.append((pend, int(m[1], 16), int(m[2], 16), m[3]))
                pend = None
                continue
            pend = None
        m = re.match(r"^ (\.\S+)\s+0x([0-9a-f]+)\s+0x([0-9a-f]+)\s+(\S+)$", ln)
        if m:
            out.append((m[1], int(m[2], 16), int(m[3], 16), m[4]))
        else:
            m = re.match(r"^ (\.\S+)$", ln)
            pend = m[1] if m else None
    return out


def sym_table(syms):
    """objdump -t: {name: address} of the symbols in .text"""
    out = {}
    for ln in syms.splitlines():
        p = ln.split()
        if len(p) >= 4 and p[-3] == ".text" and re.fullmatch(r"[0-9a-f]{8}", p[0]):
            out.setdefault(p[-1], int(p[0], 16))
    return out


def layout_write(lines):
    LAYOUT.write_text("# tools/build.py (FELUCCA_REPIN=1): the order of the code in .text and where the sound sits\n"
                      "# offset in the image, @ a run of the sound's code pinned there, a its code, r its tables, c its merged\n"
                      "# constants (all checked), - the UI's code (order only), n the UI's tables (moved to fill the holes)\n"
                      + "\n".join(lines) + "\n")


def layout_read():
    rows = []
    for ln in LAYOUT.read_text().splitlines():
        if ln and not ln.startswith("#"):
            off, flag, name = ln.split()
            rows.append((int(off, 16), flag, name))
    return rows


def layout_record(mapt, syms, reach):
    """tools/audio_layout.txt from a link in the compiler's order"""
    ins = map_inputs(mapt)
    text = [(a, n, o) for n, a, sz, o in ins if n.startswith(".text.") and n != ".text.crt0" and APP_XIP <= a < 0x02100000
            and not o.endswith("bt_seg.o")]     # (V10.12: the Bluetooth segment is not in the image)
    rodata = [(a, sz) for n, a, sz, o in ins if (n == ".rodata" or n.startswith(".rodata.cst")) and o.endswith("felucca.o")]
    lines, prev = [], False
    for a, n, o in text:
        audio = n[6:] in reach or not o.endswith("felucca.o")     # (the ISR entries of hal/*.S: the sound's too)
        lines.append(f"{a - APP_XIP:06x} {'@' if audio and not prev else 'a' if audio else '-'} {n[6:]}")
        prev = audio
    for name, a in sorted(sym_table(syms).items(), key=lambda kv: kv[1]):
        if any(lo <= a < lo + sz for lo, sz in rodata) and not name.startswith("."):
            cst = not (rodata[0][0] <= a < rodata[0][0] + rodata[0][1])
            if name in reach or not cst:            # (the UI's small merged constants stay merged)
                lines.append(f"{a - APP_XIP:06x} {'c' if cst else 'r' if name in reach else 'n'} {name}")
    layout_write(lines)
    print(f"layout: recorded {len(text)} code sections, {sum(1 for x in lines if ' @ ' in x)} runs of the sound pinned")


# (0.9.9-gen1) main-loop code placed after the sound (never in the holes before its pinned runs): the song generator's
# functions (firmware/src/gen.c), so it can change size without moving the sound and without the UI's room before it.
# Only UI code ('-' rows): they leave the recorded order and land with the code not in the layout, past the tables
LATE_SRC = ("gen.c", "favorites.c", "gen_track.c", "gen_mini.c")   # movable main-loop generators


def late_fns():
    # REC arming is UI-only; keep its undo checkpoint out of the pinned DSP gaps.
    names = {"rec_tap", "ly_keyname", "ag", "text_w",
             # Only the overflowing UI gaps move: keep all audio addresses pinned without wasting large holes.
             "fm1_irq_on", "large_kind", "draw_confirm", "toast_clear", "draw_text_box", "as_mix",
             "ed_bk_r32", "set_engine", "step_lanes", "song_copy_section", "palette_from_stored",
             "proj_steps", "up_name_ok", "song_idx_touch", "song_end_row", "draw_head", "graph_tracks",
             "scr_rows",
             "dx_knob", "project_save", "ed_menu_save",   # (v14h) CURVE's page, its 'D' 'C': past the sound (v1.8.0: the old radio's al_cap al_kb al_card gone)
             "draw_column", "page_big", "tk",   # (v1.9.3, JIANT FM V10.9.07's cards: grew; past the sound)
             "graph_arr", "ar_cell", "ar_merge", "ar_ins", "ar_paint", "ar_oct", "ar_rec_tap", "arr_row_knob",   # (v1.9.6, FM
             # V10.9.23) ARRANGE's grid and REC: past the sound
             "boot_bz"}   # (clickfix) boot/gz unpacker grew 186 B over boot_lz4 (flashfree): past the sound, not before its pins   # (FM V10.8.26) the screen mirror's row check: past the tables
    for f in LATE_SRC:
        names |= set(re.findall(r"^static [^;=()]*?\b(\w+)\((?![^)]*\)\s*;)", (FW / "src" / f).read_text(), flags=re.M))
    return names | vis_fns()


def vis_fns():
    """(VIS lite) the code only FELUCCA_VIS builds (firmware/src/ui_vis.c, Studio's pushes, the recipe's helpers): past
    the sound and out of the recorded order (FELUCCA_REPIN=1 too), so the sound's code sits where it does without VIS"""
    return {"ed_vis_push", "vr_pick", "vr_rnd", "home_vis"} | set(
        re.findall(r"^static [^;=()]*?\b(\w+)\((?![^)]*\)\s*;)", (FW / "src" / "ui_vis.c").read_text(), flags=re.M))


# (v1.3b8) tables new since v1.3b3's recorded layout that the compiler puts in .rodata among the sound's recorded ones
# (EXT's, v1.3b7: eng_input.c, params.c, ui_dx.c): out of .rodata whatever their size (.rodata.n.*, as the UI's 'n'), so
# the sound's tables ('r') and merged constants ('c') stay at v1.3b3's addresses, which the owner's FM-1 was tested with
NEW_TABLES = {"ENG_INPUT", "N_AIN_SRC", "N_AIN_PLAY", "INPUT_PRESETS", "SW_FULL", "SW_DESC", "NONE_DESC", "AIN_SWARM",
              "AIN_THRU", "SW_SINE", "SW_RT", "SW_SLOT", "SW_XM", "sw_prep.SELF_ID", "sw_step.SINW", "sw_ui_cards_bt.LB",
              "MOC_DESC"}   # (v1.9.3) GLO > MIDI OUT's knobs (params.c)


def late_tables():
    """the generator's own constant tables (gen.c, gen_tables.c): out of .rodata like the UI's recorded ones ('n'), so a
    new one never moves the sound's merged constants after .rodata"""
    names = set()
    for f in ("gen.c", "gen_tables.c", "ui_engvis.c", "ui_vis.c", "vis_recipe.c",
              "wt_play.c", "wt_store.c", "editor_wt.c"):   # (v1.3b5: the user wavetables' main-loop tables: MULAW's,
        # copied into RAM at power-on, the slots' names)   # (0.9.9-snd5: STRING's and ADD's own tables and descriptors
        # were here too, until v1.4.4's cleanup: their files gone with the engines; the creatures' new ones: out of
        # .rodata too, the sound's tables where they were)
        if not (FW / "src" / f).exists():
            continue
        txt = (FW / "src" / f).read_text()
        names |= set(re.findall(r"^static const [^=;(]*?\b(\w+)\s*\[", txt, flags=re.M))
        names |= set(re.findall(r"^static const engine_t (\w+) =", txt, flags=re.M))
    for h in ("text_z.h", "clay_how.h"):               # (v1.2b2) the main loop's packed texts (gen_help_z.py): a new one too
        if (GEN / h).exists():
            names |= set(re.findall(r"^static const uint8_t (\w+_Z)\[", (GEN / h).read_text(), flags=re.M))
    return names


# (cpu3) code the compiler's order moved out of the sound's run, put back where it was. c1fault (35c66933) took the
# formula compiler out of the audio's reach, so the compiler emitted it ~150 KB later and the sound's code after it came
# 7 KB down the flash: the shared I-cache's conflicts changed and the owner's FM-1 went to NOW 88 %, PEAK 165 % (ABOUT:
# FX 434 us, was 17; a FUNC voice 432 us) with nothing else changed. FELUCCA_REPIN=1 records the order anew from the
# compiler's: these follow their anchor again, in e649a32a's order (the new ones beside their callers), so the sound
# sits at its addresses before c1fault, give or take the compiler's own few bytes
ORDER_AFTER = ("pfx_block", ("fvm_ws", "fvm_ch", "fvm_isal", "fvm_eat", "fvm_new", "fvm_un",
                             "fvm_toint", "fvm_cmp", "fvm_tofix", "fvm_bin", "fvm_binop",
                             "fvm_primary", "fvm_unary", "fvm_level", "fvm_cond", "fvm_expr",
                             "fvm_fail", "fvm_emit", "fvm_leaf", "fvm_mirror", "fvm_gen", "fvm_compile"))


def order_after(ins):
    """the code sections in the link's order, ORDER_AFTER's moved behind their anchor"""
    names = [n[6:] for n, a, sz, o in ins if n.startswith(".text.") and n != ".text.crt0" and APP_XIP <= a < 0x02100000
             and not o.endswith("bt_seg.o")]
    anchor, group = ORDER_AFTER
    if anchor not in names:
        return names
    move = [n for n in group if n in names]
    names = [n for n in names if n not in move]
    at = names.index(anchor) + 1
    return names[:at] + move + names[at:]


def layout_ld(rows, fills=None, cst=True):
    """build/layout.ld: the code sections in the recorded order, each run of the sound at its address; fills: {run: [n
    sections]} put in the hole before it; cst: the merged constants no lower than their 'c' rows (build/layout_cst.ld)"""
    out, k, late = [], 0, late_fns()
    for off, flag, name in rows:
        if flag == "@":
            out += [f"*(.text.{f[1:]})" if f.startswith("@") else f"*(.rodata.n.{f})"
                    for f in (fills or {}).get(k, [])]
            out += [f"_lay_gap{k} = .;", f". = {off:#x};"]
            k += 1
        if flag in "@a" or (flag == "-" and name not in late):
            out.append(f"*(.text.{name})")
    LAYOUT_LD.write_text("\n".join(out) + "\n")
    # (v1.3b3) the merged constants (.rodata.cst*, the sound's 'c' rows) start no lower than where they were recorded:
    # main-loop code leaving the slot (the second code segment) can shrink .rodata before them (a switch's lookup table
    # gone with its function), which would move them down; the bytes left become a hole. .rodata grown past it: the
    # layout check fails as before (FELUCCA_REPIN)
    cst = [off for off, flag, _ in rows if flag == "c" and cst]
    LAYOUT_CST.write_text(f". = MAX(., {min(cst):#x});\n" if cst else "\n")   # (as layout.ld's: from .text's start)


def layout_rerecord(rows, probe):
    """(FELUCCA_REPIN) the sound's tables ('r') and merged constants ('c') recorded anew where a probe link puts them once
    the UI's tables ('n') have left .rodata; probe(): that link's objdump -t. (V10.14) the 'r' rows too: the compiler's
    order may put a UI table before one of them (HALO_X / HALO_Y before FM1_KEYMAP), which then moved. (v1.3b8) Without
    the 'c' rows' guard (layout_ld cst=False): those rows come from the first probe, the UI's tables still in .rodata,
    ~33 KB higher; the guard kept the constants there and the final link with them, a hole before them (v1.3b7 put its
    'c' rows right by hand)"""
    layout_ld(rows, cst=False)
    symt = sym_table(probe())    # (p1) the UI's tables not yet in the holes: in the larger region
    layout_write([f"{(symt[n] - APP_XIP) if f in 'cr' and n in symt else o:06x} {f} {n}" for o, f, n in rows])


def layout_fills(rows, symt, ins, aligns, reach=()):
    """the holes before the pinned runs filled with the UI's tables, largest first (best fit)"""
    pins = [off for off, flag, _ in rows if flag == "@"]
    holes = [(k, symt[f"_lay_gap{k}"], APP_XIP + off) for k, off in enumerate(pins) if f"_lay_gap{k}" in symt]
    items = sorted(((sz, n[10:]) for n, a, sz, o in ins if n.startswith(".rodata.n.")), reverse=True)
    recorded = {name for _, flag, name in rows if flag in "@a-"}
    cold = size_fns.size_names() - set(reach)
    # Main-loop functions omitted from the recorded order can use stranded
    # gaps too. Code read by an ISR, hot RAM and fixed audio tables never enter
    # this candidate set. A four-byte boundary satisfies pi32v2 text alignment.
    late_code = late_fns()
    for section, address, size, obj in ins:
        name = section[6:] if section.startswith(".text.") else ""
        if name in cold and (name not in recorded or name in late_code) and obj.endswith("felucca.o"):
            key = "@" + name
            items.append((size, key)); aligns[key] = 4
    items.sort(reverse=True)
    fills, used, lost = {}, set(), 0
    for k, lo, hi in holes:
        pos = lo
        for sz, name in items:
            if name in used:
                continue
            al = aligns.get(name, 4)
            at = -(-pos // al) * al
            if at + sz <= hi:
                fills.setdefault(k, []).append(name)
                used.add(name)
                pos = at + sz
        lost += hi - pos
    return fills, sum(hi - lo for _, lo, hi in holes), lost


def layout_room(rows, objs):
    """Report all grown pinned gaps before linking, without changing any addresses or guards."""
    headers = tc("common/bin/objdump", "-h", *objs)
    sections = {name: int(size, 16) for name, size in re.findall(
        r"^\s*\d+\s+(\.text\.\S+)\s+([0-9a-fA-F]+)\s+", headers, re.M)}
    pos, ui, late = 0, [], late_fns()
    for off, flag, name in rows:
        if flag == "@":
            if pos > off:
                print(f"layout gap: {name} exceeds pinned address by {pos - off} B; preceding UI: {', '.join(ui)}", flush=True)
            pos, ui = off, []
        if flag in "@a" or (flag == "-" and name not in late):
            pos = (pos + 1) & ~1
            pos += sections.get(".text." + name, 0)
            if flag == "-" and ".text." + name in sections:
                ui.append(name)


def layout_check(rows, mapt, symt):
    sect = {n[6:]: a for n, a, sz, o in map_inputs(mapt) if n.startswith(".text.")}
    moved = []
    for off, flag, name in rows:
        at = sect.get(name) if flag in "@a" else symt.get(name) if flag in "rc" else None
        if at is not None and at != APP_XIP + off:
            moved.append(f"{name} {APP_XIP + off:#x} -> {at:#x}")
    return moved


def build_app():
    flags = [*CFLAGS, *BOARD_DEFS[BOARD], "-Ifirmware/hal", "-Ifirmware/src", "-Ibuild/gen"]
    for flag in ("FELUCCA_FLASH", "FELUCCA_OTA", "FELUCCA_OTA_DRYRUN", "FELUCCA_OTA_RAMONLY", "FELUCCA_CDC", "FELUCCA_CONSOLE_VERBOSE",
                 "FELUCCA_UART", "FELUCCA_UAC", "FELUCCA_UAC_TONE", "FELUCCA_UAC_48K", "FELUCCA_SLICE", "FELUCCA_FM4",
                 "FELUCCA_CDC_DEFAULT", "FELUCCA_BT", "FELUCCA_VIS", "FELUCCA_SEG2"):
        v = os.environ.get(flag)    # unset: the default in firmware/src/felucca.c
        if v in ("0", "1"):
            flags.append(f"-D{flag}={v}")
    v = os.environ.get("FELUCCA_USB_LAYOUT")   # firmware/src/usb.c: how the USB composite presents itself (#67), 0..3
    if v in ("0", "1", "2", "3"):
        flags.append(f"-DFELUCCA_USB_LAYOUT={v}")
    flags.append(f'-DFELUCCA_ID="{PRODUCT}"')
    if VERSION:
        flags.append(f'-DFELUCCA_VERSION="{VERSION}"')
    # felucca.c goes to LLVM IR without the optimizer, the main-loop functions (UI, stores, editor) are
    # marked minsize (tools/size_fns.py), then the IR is compiled at -Os. FELUCCA_SIZE=0: -Os everywhere
    size = os.environ.get("FELUCCA_SIZE") != "0"
    hot = size and os.environ.get("FELUCCA_HOTRAM") != "0"   # (0.6.78) core 0's hottest audio code in RAM (HOT_FNS)
    flags.append(f"-DFELUCCA_HOTRAM={int(hot)}")
    cmain = (("cc", *flags, "-S", "-emit-llvm", "-Xclang", "-disable-llvm-optzns", "-c",
              FW / "src" / "felucca.c", "-o", OUT / "felucca.ll") if size else
             ("cc", *flags, "-c", FW / "src" / "felucca.c", "-o", OUT / "felucca.o"))
    tc_all(("cc", "-c", FW / "crt0.S", "-o", OUT / "crt0.o"),
           ("cc", "-c", FW / "hal" / "fm1_vec.S", "-o", OUT / "fm1_vec.o"),
           ("cc", "-c", FW / "hal" / "fm1_isr.S", "-o", OUT / "fm1_isr.o"),
           # (V10.12) the Bluetooth segment, a unit of its own (app.ld BTSEG: flash 0xEA000, outside the slot); (v1.2b2,
           # flash) to LLVM IR first: bt_seg_ir marks it for size but the radio's interrupt path (BT_SPEED_FNS)
           ("cc", *CFLAGS, "-fdata-sections", "-Wno-undefined-internal", "-Ifirmware/hal", "-Ifirmware/bt/ble", "-S",
            "-emit-llvm", "-Xclang", "-disable-llvm-optzns", "-c", FW / "bt" / "bt_seg.c", "-o", OUT / "bt_seg.ll"),
           cmain)
    bt_seg_ir()
    if size:
        subprocess.run([sys.executable, SRC / "tools" / "size_fns.py", OUT / "felucca.ll", OUT / "felucca_size.ll"],
                       check=True)
        cf = [f for f in flags if not f.startswith(("-I", "-D", "-W"))]
        if hot:   # (JIANT 0.6.78) optimised first, then HOT_FNS put in .hot_text, then only the code generator: a
            # section attribute before the optimiser would stop it inlining anything into them (this clang inlines
            # nothing across sections), so they come out as they were, only in RAM (app.ld)
            tc("cc", *cf, "-S", "-emit-llvm", "-c", OUT / "felucca_size.ll", "-o", OUT / "felucca_opt.ll")
            ir, n = hot_sections((OUT / "felucca_opt.ll").read_text())
            mv = os.environ.get("FELUCCA_C2_MOVE")   # (v1.4b2, the flash audit) cold functions given to the second
            if mv is None and BOARD != "fm1":     # (SMK-37, v1.9.6) its slot holds the keyboard's own code: the
                mv = str(SRC / "tools" / "c2_movers_smk37.txt")   # movers go to its second segment by default
            if mv:                                   # segment (tools/c2_movers.txt: all their callers there), up to
                cap, tot, names = int(os.environ.get("FELUCCA_C2_MAX", "1000000")), 0, []   # FELUCCA_C2_MAX bytes
                for ln in Path(mv).read_text().split("\n"):
                    if ln.strip() and not ln.startswith("#"):
                        nm, sz = ln.split()
                        if tot + int(sz) <= cap:
                            names.append(nm)
                            tot += int(sz)
                k = 0
                if names:
                    ir, k = re.subn(r"^(define [^\n]*?@(" + "|".join(names) + r")\([^\n]*?\))((?: unnamed_addr| local_unnamed_addr)?(?: #\d+)?)\s*\{$",
                                    lambda m: m.group(0) if " section " in m.group(0) else f'{m.group(1)}{m.group(3)} section ".c2.text" {{',
                                    ir, flags=re.M)
                print(f"c2 move: {k} of {len(names)} functions ({tot} B) to the second segment", flush=True)
            if n != len(HOT_FNS):
                raise SystemExit(f"hot RAM code: {n} of the {len(HOT_FNS)} functions found in the IR ({HOT_FNS})")
            hot_ir = ir
        else:
            tc("cc", *cf, "-c", OUT / "felucca_size.ll", "-o", OUT / "felucca.o")
    elf = OUT / "felucca.elf"
    objs = (OUT / "crt0.o", OUT / "fm1_vec.o", OUT / "fm1_isr.o", OUT / "felucca.o", OUT / "bt_seg.o")
    if BOARD != "fm1":              # (SMK-37) no Bluetooth segment: its flash (0xEA000..) is the SMK's USRFLASH / USR
        objs = objs[:-1]

    def link(probe=False):
        """probe (0.9.9-gen1): the holes measured with the code moved past the sound (LATE_SRC) before the UI's tables
        fill them, in an XIP region 1 MiB larger (the image would not fit with the holes still empty)"""
        ld = FW / "app.ld"
        script = ld.read_text()
        if BOARD != "fm1":          # (SMK-37) its own layout.ld, in its own folder; (V10.8.92) its second code
            # segment in the app area's plain tail (fm1pkg_make.SMK_C2: inside flash.bin), not at the FM-1's 0xC8000
            script = script.replace("INCLUDE build/layout.ld", f"INCLUDE {LAYOUT_LD.relative_to(SRC)}")
            script = script.replace("INCLUDE build/layout_cst.ld", f"INCLUDE {LAYOUT_CST.relative_to(SRC)}")
            c2 = re.subn(r"(C2SEG\s+\(rx\)\s*:\s*ORIGIN = )0x[0-9A-Fa-f]+(, LENGTH = )0x[0-9A-Fa-f]+",
                         lambda m: f"{m[1]}{fm1pkg_make.FM1_XIP(C2_BASE):#x}{m[2]}{C2_END - C2_BASE:#x}", script)
            if c2[1] != 1 or "*(.c2.text) *(.c2.rodata)" not in c2[0]:
                raise SystemExit("app.ld: no C2SEG region to move for the SMK-37")
            script = c2[0].replace("*(.c2.text) *(.c2.rodata)",   # (core.h BTAPP_FN on the SMK: the FM-1's .btapp)
                                   "*(.c2.text) *(.c2.rodata) *(.c2.btapp.text) *(.c2.btapp.rodata)")
            ld = OUT / "app.ld"
            ld.write_text(script)
        if probe:
            ld = OUT / "app_probe.ld"
            probe_ld = re.sub(r"(XIP\s+\(rx\)\s*:\s*ORIGIN = 0x[0-9A-Fa-f]+, LENGTH = )(0x[0-9A-Fa-f]+)",
                              lambda m: m[1] + hex(int(m[2], 16) + 0x100000), script)
            if BOARD != "fm1":      # (SMK-37) its second segment right after the slot: past the larger region here
                probe_ld = re.sub(r"(C2SEG\s+\(rx\)\s*:\s*ORIGIN = )0x[0-9A-Fa-f]+", lambda m: m[1] + "0x02300000", probe_ld)
            ld.write_text(probe_ld)
        tc("pi32v2/bin/ld", "-T", ld, *objs, "-o", elf, "-Map", OUT / "felucca.map")
        return (OUT / "felucca.map").read_text(), tc("common/bin/objdump", "-t", elf)

    def compile_hot(rows):
        """the hot IR, the UI's tables of the layout ('n') in sections of their own; {table: alignment}"""
        tables, aligns = {name for _, flag, name in rows if flag == "n"}, {}
        late = late_tables() - tables

        def ir_bytes(ty):
            """[N x iK] / [N x [M x iK]]: its size in bytes (None: another type)"""
            m = re.fullmatch(r"\[(\d+) x (.+)\]", ty.strip())
            if not m:
                k = re.fullmatch(r"i(8|16|32|64)", ty.strip())
                return int(k[1]) // 8 if k else None
            inner = ir_bytes(m[2])
            return int(m[1]) * inner if inner else None

        def const(m):
            if ' section "' in m.group(0):
                return m.group(0)
            if m.group(2) not in tables:
                # (0.9.9-gen1) a generator table the layout has not recorded: out of .rodata too, unless the
                # compiler merges it with the small constants (4 8 16 32 B: the sound's are checked after them)
                ty = re.search(r" constant (\[[^\]]*(?:\][^\]]*)*?\]|i\d+) ", m.group(1) + " ")
                # Long UI-only strings also fill otherwise stranded gaps. The
                # ISR/global closure and every recorded audio table stay put;
                # explicit sections (including BTAPP) were excluded above.
                ui_string = (m[2].startswith(".str") and m[2] not in reach and ty and
                             re.fullmatch(r"\[\d+ x i8\]", ty[1]) and ir_bytes(ty[1]) >= 24)
                ui_string |= m[2] == "LOGO_BITE" and m[2] not in reach
                ui_string |= m[2].startswith("AF_") and m[2].endswith(("_PACK", "_HC", "_KI", "_KP")) and m[2] not in reach
                if not ui_string and m.group(2) not in NEW_TABLES and (m.group(2) not in late or (ty and ir_bytes(ty[1]) in (4, 8, 16, 32))):   # (snd5: a struct's too)
                    return m.group(0)
            aligns[m.group(2)] = int(m.group(4))
            return f'{m.group(1)}, section ".rodata.n.{m.group(2)}"{m.group(3)}'
        ir, n, saved = share_strings(hot_ir)
        if os.environ.get("FELUCCA_CONSTDIV") != "0":
            ir, nd = const_divs(ir)
            print(f"divisions: {nd} by a constant turned into multiplies (DIV_FNS)", flush=True)
        print(f"strings: {n} shared with a longer one ({saved} B)", flush=True)
        ir = re.sub(r'^(@"?([\w.]+)"? = [^\n]*? constant [^\n]*?)(, align (\d+))$', const, ir, flags=re.M)
        (OUT / "felucca_hot.ll").write_text(ir)
        tc("cc", *cf, "-Xclang", "-disable-llvm-optzns", "-c", OUT / "felucca_hot.ll", "-o", OUT / "felucca.o")
        return aligns
    if not hot:
        LAYOUT_LD.write_text("*(.text*)\n")            # (FELUCCA_SIZE=0 / FELUCCA_HOTRAM=0: the compiler's order)
        LAYOUT_CST.write_text("\n")
        link()
    else:
        reach = size_fns.isr_reach((OUT / "felucca_size.ll").read_text(), True)
        repin = os.environ.get("FELUCCA_REPIN")
        if repin in ("1", "keep") or not LAYOUT.exists():
            # (V10.14) FELUCCA_REPIN=keep: the code in the order recorded before (new functions after it), only the
            # addresses recorded anew: the sound moves by what grew before it, not by the compiler's new order (=1: the
            # compiler's order, which a change elsewhere can reshuffle by tens of KB)
            keep = [n for _, f, n in layout_read() if f in "@a-"] if repin == "keep" and LAYOUT.exists() else []
            if keep and (FW / "src" / "seq_fit.c").exists():
                # FIT's new out-of-line clock is called from RAM audio code: keep it near seq_step,
                # not among new functions after the tables, beyond pi32v2's short-call reach.
                clocks = ["fit_valid", "fit_value_span", "fit_span", "fit_step_samples", "step_samples"]
                keep = [name for name in keep if name not in clocks]
                at = keep.index("seq_step") if "seq_step" in keep else 0
                keep[at:at] = clocks
            compile_hot([])
            if not keep:
                LAYOUT_LD.write_text("*(.text*)\n")   # (cpu3) a clean build/: the first probe link in the compiler's order
                LAYOUT_CST.write_text("\n")
                keep = order_after(map_inputs(link(probe=True)[0]))
                keep = [n for n in keep if n not in vis_fns()]   # (VIS lite: past the sound, as laid out)
            LAYOUT_LD.write_text("".join(f"*(.text.{n})\n" for n in keep) + "*(.text*)\n")
            LAYOUT_CST.write_text("\n")                 # (the constants recorded anew below)
            # This preliminary link has not packed UI tables into the audio
            # layout's holes yet. Use the same enlarged probe as below; the
            # final link and package budgets still enforce the real app slot.
            mapt, syms = link(probe=True)
            layout_record(mapt, syms, reach)
            rows = layout_read()          # (the merged constants' place once the UI's tables have left .rodata)
            compile_hot(rows)
            layout_rerecord(rows, lambda: link(probe=True)[1])
        rows = layout_read()
        aligns = compile_hot(rows)
        layout_room(rows, objs)
        layout_ld(rows)
        mapt, syms = link(probe=True)
        fills, hole, lost = layout_fills(rows, sym_table(syms), map_inputs(mapt), aligns, reach)
        print(f"layout packing: {hole} B gaps, {lost} B padding, {sum(map(len, fills.values()))} UI tables/strings packed", flush=True)
        print("UI string candidates:", sum(1 for n in aligns if n.startswith(".str")), flush=True)
        layout_ld(rows, fills)
        mapt, syms = link()
        moved = layout_check(rows, mapt, sym_table(syms))
        new = [n for n in reach if f".text.{n}" in {s[0] for s in map_inputs(mapt)}
               and n not in {name for _, _, name in rows}]
        print(f"layout: {sum(1 for r in rows if r[1] == '@')} runs of the sound pinned, "
              f"{sum(1 for r in rows if r[1] in '@a')} functions and {sum(1 for r in rows if r[1] in 'rc')} tables recorded; "
              f"holes {hole} B, {sum(map(len, fills.values()))} UI tables moved into them, {lost} B left as padding")
        if moved:
            raise SystemExit("layout: the sound's code or tables moved (FELUCCA_REPIN=1 records the layout anew, only "
                             "after a change to the sound itself): " + "; ".join(moved[:6]) + (" ..." if len(moved) > 6 else ""))
        if new:
            print(f"  note  sound functions not in the layout (placed after the tables; FELUCCA_REPIN=1): {sorted(new)[:6]}")
    for sect in ("text.bin", "data.bin", "ramtext.bin", "c1text.bin", "hottext.bin", "bt.bin", "c2.bin"):
        (OUT / sect).unlink(missing_ok=True)
    *_, syms, dis, rt = tc_all(("common/bin/objcopy", "-O", "binary", "-j", ".bt", elf, OUT / "bt.bin"),
                               ("common/bin/objcopy", "-O", "binary", "-j", ".c2", elf, OUT / "c2.bin"),
                               ("common/bin/objcopy", "-O", "binary", "-j", ".text", elf, OUT / "text.bin"),
                               ("common/bin/objcopy", "-O", "binary", "-j", ".data", elf, OUT / "data.bin"),
                               ("common/bin/objcopy", "-O", "binary", "-j", ".ram_text", elf, OUT / "ramtext.bin"),
                               ("common/bin/objcopy", "-O", "binary", "-j", ".c1_text", elf, OUT / "c1text.bin"),
                               ("common/bin/objcopy", "-O", "binary", "-j", ".hot_text", elf, OUT / "hottext.bin"),
                               ("common/bin/objdump", "-t", elf),
                               ("common/bin/objdump", "-d", elf),
                               ("common/bin/objdump", "-d", "-j", ".ram_text", elf))
    (OUT / "felucca.dis").write_text(dis)

    def symv(name):
        return int(re.search(r"^([0-9a-f]+) .*\s" + name + r"$", syms, re.M).group(1), 16)
    img = bytearray((OUT / "text.bin").read_bytes())
    # .ram_text, .c1_text (0.6.71: the second core's loop), .hot_text (0.6.78: core 0's hot audio code) and .data follow .text at their load addresses; crt0 copies
    # them by words
    # (V10.6z5) packed: app.ld links their load images outside the flash (PACKED); here one block each, one after the
    # other from _etext on (the end of .text), in this order; main.c fm1_cstart unpacks them into their sections.
    # (flashfree) tools/bzblk.py's blocks (firmware/src/boot_bz.h), not LZ4 (~5.8 KB less). Each block is unpacked here
    # as boot_bz does it and must give its section back byte for byte
    load = symv("_etext")
    if load % 4 or load - APP_XIP != len(img):
        raise SystemExit(f"_etext {load:#x}: not word aligned or not the end of .text")
    stream, raw_total = bytearray(), 0
    for sect, lo, hi in (("ramtext.bin", "_rt_start", "_rt_end"), ("c1text.bin", "_c1t_start", "_c1t_end"),
                         ("hottext.bin", "_hot_start", "_hot_end"), ("data.bin", "_data_start", "_data_end")):
        blob = (OUT / sect).read_bytes() if (OUT / sect).exists() else b""
        if len(blob) != symv(hi) - symv(lo):
            raise SystemExit(f"{sect}: {len(blob)} B, its section {lo}..{hi} {symv(hi) - symv(lo)} B")
        at = len(stream)
        stream += bzblk.compress(blob)
        back, end = bzblk.boot_unpack(bytes(stream), at, len(blob))
        if back != blob or end != len(stream):
            raise SystemExit(f"{sect}: its block does not unpack to it (boot_bz)")
        raw_total += len(blob)
    (OUT / "boot_bz.bin").write_bytes(stream)   # (tests/boot_bz_test.c unpacks it with boot_bz.h)
    img += stream
    print(f"boot: RAM code and data {raw_total} B packed to {len(stream)} B (boot_bz, unpacked by fm1_cstart)")
    img += b"\xff" * (-len(img) % 4)
    if BOARD == "fm1":
        bt_segment(img, symv)
    elif (OUT / "bt.bin").exists() and (OUT / "bt.bin").stat().st_size:
        raise SystemExit("bt: a Bluetooth segment in an SMK-37 build (FELUCCA_BT must be 0 there)")
    c2_segment(img, symv)
    (OUT / "felucca.bin").write_bytes(img)
    return bytes(img), syms, dis, rt


# (v1.2b2, flash) the Bluetooth segment's functions the radio's interrupts run on its timing (the RX and TX services, the two
# IRQ entries, the event's end and the acknowledgements): -Os as before; every other function minsize (about -Oz: ~1.6 KB
# of the segment free for the app's cold code, its .btapp)
BT_SPEED_FNS = {"ble_wl82_rx_irq", "ble_wl82_event_irq", "hw_rx_service", "hw_tx_service",
                "hw_event_service", "hw_isr_end", "hw_rx_adv_isr", "hw_tx_read", "hw_tx_empty", "hw_tx_held",
                "fm1_ble_event_ack", "fm1_ble_rx_ack", "fm1_ble_event_tail", "fm1_ble_rx_pending", "fm1_ble_col_rd",
                "fm1_ble_col_wr"}


def bt_seg_ir():
    """build/bt_seg.ll (unoptimised) -> bt_seg.o: minsize on every function but BT_SPEED_FNS, then -Os"""
    ir = (OUT / "bt_seg.ll").read_text()
    hit = set()

    def mark(m):
        if m.group(2) in BT_SPEED_FNS:
            hit.add(m.group(2))
            return m.group(0)
        return m.group(1) + " minsize" + m.group(3)
    (OUT / "bt_seg_size.ll").write_text(size_fns.IR_DEF.sub(mark, ir))
    if hit != BT_SPEED_FNS:
        raise SystemExit(f"bt: BT_SPEED_FNS not in the segment: {sorted(BT_SPEED_FNS - hit)}")
    tc("cc", *[f for f in CFLAGS if not f.startswith("-W")], "-fdata-sections", "-c", OUT / "bt_seg_size.ll",
       "-o", OUT / "bt_seg.o")


# (V10.12) the Bluetooth segment (firmware/bt/bt_seg.c, app.ld BTSEG): what the update loader writes at 0xEA000
BT_BASE, BT_END, BT_HEAD, BT_MAGIC, BT_WANT = 0xEA000, 0xFC000, 32, 0x3154424A, 0x544E5742


def bt_segment(img, symv):
    """build/bt.bin = the header (magic, payload length, CRC-32) + the payload as linked; the same length and CRC-32
    patched into the app's bt_want (src/bt_hw.c), so the app calls only the segment of its own build"""
    import zlib
    seg = bytearray((OUT / "bt.bin").read_bytes())
    if len(seg) <= BT_HEAD or struct.unpack_from("<I", seg)[0] != BT_MAGIC:
        raise SystemExit("bt: the segment's header (bt_seg.c bt_head) is not first in it")
    if symv("_bt_start") != fm1pkg_make.FM1_XIP(BT_BASE) or len(seg) > BT_END - BT_BASE:
        raise SystemExit(f"bt: the segment at {symv('_bt_start'):#x}, {len(seg)} B: not at flash {BT_BASE:#x} or too big")
    hdr = tc("common/bin/objdump", "-h", OUT / "bt_seg.o")
    for ln in hdr.splitlines():                 # its RAM is zeroed (pool / .bss): an initialised object would cost the
        p = ln.split()                          # app's flash for its load image
        if len(p) > 3 and p[1].startswith((".data", ".sdata")) and int(p[2], 16):
            raise SystemExit(f"bt: initialised data in the segment ({p[1]}): make it const or zero")
    payload = bytes(seg[BT_HEAD:])
    crc = zlib.crc32(payload) & 0xFFFFFFFF
    struct.pack_into("<II", seg, 4, len(payload), crc)
    at = symv("bt_want") - APP_XIP
    if struct.unpack_from("<I", img, at)[0] != BT_WANT:
        raise SystemExit("bt_want: no BWNT marker in the image")
    struct.pack_into("<II", img, at + 4, len(payload), crc)
    fm1pkg_make.bt_check(bytes(seg))
    (OUT / "bt.bin").write_bytes(seg)
    print(f"bt: segment {len(seg)} B at {BT_BASE:#x} ({-(-len(seg) // 4096)} of {(BT_END - BT_BASE) // 4096} sectors), "
          f"crc {crc:08x} -> build/bt.bin")


# (v1.3b3) the second code segment (src/seg2.c, app.ld C2SEG): what the update loader writes at 0xC8000 (the rest of
# [0xC8000, 0xD2000) erased by it; v1.4b3: 40 KiB, was 0xD0000); 0xD2000 and up are never written (user wavetables)
C2_BASE, C2_END, C2_HEAD, C2_MAGIC, C2_WANT = 0xC8000, 0xD2000, 32, 0x3243424A, 0x544E5743


def c2_board():
    """(SMK-37) the board's second code segment: the FM-1's at 0xC8000 (its own package entry), the SMK's in its app
    area's plain tail (inside flash.bin: fm1pkg_make.SMK_C2)"""
    global C2_BASE, C2_END
    C2_BASE, C2_END = (0xC8000, 0xD2000) if BOARD == "fm1" else fm1pkg_make.SMK_C2


def c2_segment(img, symv):
    """build/c2.bin = the header (magic, payload length, CRC-32) + the payload as linked; the same length and CRC-32
    patched into the app's c2_want (src/seg2.c). No segment (FELUCCA_SEG2=0, or nothing in it): no c2.bin"""
    import zlib
    path = OUT / "c2.bin"
    seg = bytearray(path.read_bytes()) if path.exists() else bytearray()
    if not seg:                                 # (FELUCCA_SEG2=0: no .c2 section)
        path.unlink(missing_ok=True)
        return
    if len(seg) <= C2_HEAD or struct.unpack_from("<I", seg)[0] != C2_MAGIC:
        raise SystemExit("c2: the segment's header (seg2.c c2_head) is not first in it, or nothing follows it "
                         "(FELUCCA_SEG2=0 for a build without the segment)")
    if symv("_c2_start") != fm1pkg_make.FM1_XIP(C2_BASE) or len(seg) > C2_END - C2_BASE:
        raise SystemExit(f"c2: the segment at {symv('_c2_start'):#x}, {len(seg)} B: not at flash {C2_BASE:#x} or too big")
    payload = bytes(seg[C2_HEAD:])
    crc = zlib.crc32(payload) & 0xFFFFFFFF
    struct.pack_into("<II", seg, 4, len(payload), crc)
    at = symv("c2_want") - APP_XIP
    if struct.unpack_from("<I", img, at)[0] != C2_WANT:
        raise SystemExit("c2_want: no CWNT marker in the image")
    struct.pack_into("<II", img, at + 4, len(payload), crc)
    if BOARD == "fm1":
        fm1pkg_make.c2_check(bytes(seg))
    path.write_bytes(seg)
    print(f"c2: segment {len(seg)} B at {C2_BASE:#x} ({-(-len(seg) // 4096)} of {(C2_END - C2_BASE) // 4096} sectors, "
          f"{C2_END - C2_BASE - len(seg)} B free), crc {crc:08x} -> {path.relative_to(SRC)}" +
          (" (inside flash.bin)" if BOARD != "fm1" else ""))


# (v1.3b3) the app's functions that call into the second code segment (core.h C2_FN), each checked by hand: it runs
# the segment's code only once bt_hw_seg() said both segments are this build's (bt_hw.c). A new caller fails the build
# until it is checked and listed here. Code in the Bluetooth segment's app part (.btapp) may call it freely: all of it
# runs only behind bt_hw_seg() already
C2_GATES = {
    "ed_handle": "editor.c: INFO and the backup in the slot, every other command (ed_command) after bt_hw_seg()",
    "ed_service": "editor.c: the pushes (ed_sync) after bt_hw_seg()",
    "trackgen_make": "gen_track.c: TRACK GEN (trackgen_run) after bt_hw_seg(), else seg_missing()",
    "dice_seq": "gen.c: SEQ DICE's GEN parts (gplan ...) after bt_hw_seg(), else SEG_MISS",
    "wt_power_on": "project.c: (v1.3b5) the user wavetables' directory (wt_boot) after bt_hw_seg(), else none play",
    "sw_ui_knob": "ui_dx.c: EDIT > SWARM's knobs (sw_ui_knob_bt, v1.3b7) after bt_hw_seg()",
    "sw_ui_cards": "ui_dx.c: EDIT > SWARM's cards (sw_ui_cards_bt, v1.3b7) after bt_hw_seg()",
    "vx_draw": "ui_engvis.c: EXT's meters and SWARM's devices (vx_input, v1.3b7) after bt_hw_seg(), else none drawn",
    "se_do": "ui_tools.c: SEQ EDIT's action (seq_sel, se_words): its callers tools_key and se_knob ask bt_hw_seg() first",
    "se_undo": "ui_tools.c: (v1.4.2) SEQ EDIT's F#5 UNDO (se_words): its caller layer_key asks bt_hw_seg() first",
    "se_knob": "ui_layer.c: SEQ EDIT's knobs (seq_sel, se_live) after bt_hw_seg(), else seg_missing()",
    "layer_cards": "ui_layer.c: SEQ EDIT's cards (seq_sel, se_live, se_amt) only once bt_hw_seg(), else the page's",
    "draw_layer": "ui_layer.c: SEQ EDIT's roll marks (seq_sel) only once bt_hw_seg(), else none",
    "proj_hive_in": "project.c: (v1.4.4) an old project's HIVE parts (eng_hive.c hv_convert) after bt_hw_seg(), else as they are",
    "up_load": "upreset.c: (v1.4.4) an old HIVE sound (eng_hive.c hv_convert) after bt_hw_seg(), else as it is",
    "mg_go": "gen_mini.c: (v1.4.8) HOME's idea (mg_make) after bt_hw_seg(), else seg_missing()",
    "eu_gen": "ui_euclid.c: EUCLID on a user's sequence (eu_mod, JIANT FM V10.9.08) after bt_hw_seg(), else generated",
}
# (SMK-37) no Bluetooth segment: the FM-1's .btapp code (core.h BTAPP_FN) is in the SMK's image, and what of it calls into
# the second segment is checked here as the FM-1's segment code is not (its callers ask bt_hw_seg() first, as on the FM-1)
C2_GATES_SMK = {
    "gen_pick": "gen.c: BTAPP_FN on the FM-1 (GEN's pick, its callers behind bt_hw_seg()); the SMK's image",
    "gen_role": "gen.c: BTAPP_FN on the FM-1 (a role's part, gen_pick's and dice_seq's, behind bt_hw_seg()); the SMK's image",
    "smk_ctl_run": "smk_ctl.c: (v1.9.6) the MIDI controller's controls and screen (smk_ctl_loop) after bt_hw_seg(), else it leaves",
    "menu_scroll_max": "ui_menu.c: (v1.9.6) MENU's document (menu_document) on the SMK after bt_hw_seg(), else 0",
    "draw_menu": "ui_menu.c: (v1.9.6) MENU's document (menu_document) on the SMK only once bt_hw_seg(), else none drawn",
    "draw_graph": "ui_graph.c: (v1.9.6) graph_signature on the SMK after bt_hw_seg(), else 0 (the picture redrawn as forced)",
}


def c2_check(syms, dis):
    """the second code segment's rules: nothing an interrupt, core 1 or RAM code can reach is in it (from the
    unoptimised IR, a superset that follows function pointers in tables, and from the disassembly), and every call
    or address taken into it from the app slot is in a function of C2_GATES. (errors, notes)"""
    errors, notes = [], []
    sect = {}
    for ln in syms.splitlines():
        p = ln.split()
        if len(p) >= 5 and " F " in ln:
            sect[p[-1]] = p[-3]
    c2 = {n for n, s in sect.items() if s == ".c2"}
    if not c2:
        return errors, notes
    ir_path = OUT / "felucca_size.ll"
    btapp = set()
    if ir_path.exists():
        ir = ir_path.read_text()
        if BOARD != "fm1":          # (SMK-37) the FM-1's .btapp code, in this segment (core.h BTAPP_FN: .c2.btapp)
            btapp = set(re.findall(r'^define [^\n]*?@"?([\w.]+)"?\([^\n]*section "\.c2\.btapp\.text"', ir, re.M))
        roots = set(size_fns.ISR_ROOTS) | {"mc_job"} | {m for m in re.findall(r"^define [^\n]*?@\"?([\w.]+)\"?\(", ir, re.M)
                                                       if m.endswith(("_irq", "_isr"))}
        hit = sorted(size_fns.isr_reach(ir, roots=roots) & c2)
        if hit:
            errors.append(f"c2: an interrupt or core 1 reaches code in the second segment (IR): {hit[:8]}")
    # every reference a function makes: annotated calls, jumps and addresses (`<name : addr>`, which objdump puts on
    # the next line after a conditional block's brace), and calls / jumps it does not annotate (their target from the
    # instruction's end, as audio_map)
    starts = sorted((int(ln.split()[0], 16), int(ln.split()[-2], 16), ln.split()[-1]) for ln in syms.splitlines()
                    if " F " in ln and len(ln.split()) >= 5)
    import bisect
    at = [a for a, _, _ in starts]

    def owner(addr):
        i = bisect.bisect_right(at, addr) - 1
        return starts[i][2] if i >= 0 and addr < starts[i][0] + max(starts[i][1], 1) else None
    graph, cur = {}, None
    for ln in dis.splitlines():
        m = re.match(r"^([A-Za-z_$][\w.$]*):$", ln.strip())
        if m:
            cur = m.group(1)
            graph.setdefault(cur, set())
            continue
        if cur is None:
            continue
        for c in re.finditer(r"<([\w.]+)\s*:\s*([0-9a-f]+)\s*>", ln):
            graph[cur].add(c.group(1).split("+")[0])
        m = re.match(r"^\s*([0-9a-f]+):\s+((?:[0-9a-f]{2} )+)\s+.*\b(?:call|goto)\s+(-?\d+)\b", ln)
        if m:
            o = owner(int(m.group(1), 16) + len(m.group(2).split()) + int(m.group(3)))
            if o and o != cur:
                graph[cur].add(o)
    # a segment function's address stored as data (a table the app calls through: no gate can be checked there)
    c2_addr = {a: n for a, _, n in starts if n in c2}
    for blob in ("text.bin", "data.bin", "bt.bin"):
        b = (OUT / blob).read_bytes() if (OUT / blob).exists() else b""
        for o in range(0, len(b) - 3, 2):
            w = int.from_bytes(b[o:o + 4], "little")
            if w in c2_addr:
                errors.append(f"c2: {c2_addr[w]}'s address is stored in {blob} (a table the app calls through: the "
                              "segment's code is called directly, behind bt_hw_seg())")
    roots = [f for f in graph if f in size_fns.ISR_ROOTS or f == "mc_job" or f.endswith(("_irq", "_isr"))
             or f.startswith("isr_") or sect.get(f) in (".ram_text", ".c1_text", ".hot_text")]
    seen, todo = set(), list(roots)
    while todo:
        f = todo.pop()
        if f not in seen:
            seen.add(f)
            todo.extend(graph.get(f, ()))
    hit = sorted(seen & c2)
    if hit:
        errors.append(f"c2: an interrupt, core 1 or RAM code reaches code in the second segment: {hit[:8]}")
    gates, bad = set(), []
    for f, callees in graph.items():
        into = callees & (c2 - btapp)                   # (SMK-37: its .btapp code, called as the FM-1 calls its own)
        if not into or sect.get(f) in (".c2", ".bt"):   # (.bt: only the app's .btapp code can name the segment's
            continue                                     # static functions; bt_seg.o is a unit of its own)
        if f in C2_GATES or (BOARD != "fm1" and f in C2_GATES_SMK):
            gates.add(f)
        else:
            bad.append(f"{f} -> {sorted(into)[0]}")
    if bad:
        errors.append("c2: calls into the second segment from functions not checked for bt_hw_seg() (tools/build.py "
                      "C2_GATES): " + "; ".join(sorted(bad)[:8]))
    stale = sorted(set(C2_GATES) - gates)
    if stale:
        notes.append(f"c2: C2_GATES entries that no longer call into the segment: {stale}")
    size = sum(int(ln.split()[-2], 16) for ln in syms.splitlines() if " F " in ln and ln.split()[-3] == ".c2")
    notes.append(f"c2: {len(c2)} functions ({size} B) in the second segment, none reached by an interrupt, core 1 or "
                 f"RAM code ({len(seen)} functions reached); {len(gates)} gates into it from the slot")
    return errors, notes


# (0.9.9-stab) felucca-bsp docs/CPU.md: on the AC79 a 32 x 32 -> 64-bit multiply inlined beside loads (most of all 16-bit
# ones) now and then leaves a register a bit off; src/core.h's helpers (mul64 ...) hold the audio path's. These keep theirs:
# once a block or a frame, 64 x 64-bit products or the UI (the SDK's own 64-bit printf digits are the same case: not hot)
MUL64_SKIP = {"djf_coef", "draw_graph", "graph_adsr", "vx_arc", "fm1_main", "fugue_tick", "midi_clock_pulse", "seq_step"}


def mul64_near_loads(dis, window=4):
    """(0.9.9-stab, after fm1-base's tools/build.py, MPL-2.0) functions with a load in flight beside a 32x32->64-bit multiply
    (rN_rM = rA * rB): one up to two instructions before it, or one after it before its product is used (using it waits
    for the multiply). On the FM-1 such code now and then leaves a register a bit off, most of all beside 16-bit loads
    (felucca-bsp docs/CPU.md); a multiply in a helper of its own (noinline, src/core.h mul64) is clear of it.
    [(function, sites, the nearest load's distance in instructions, 1 = a 16-bit load among them)]"""
    found, fn, body = [], "", []

    def scan():
        sites, near, half = 0, 99, 0
        for i, ins in enumerate(body):
            m = re.match(r"(r\d+)_(r\d+) [+-]?= r\d+ \* r\d+", ins)
            if not m:
                continue
            dst, hit = {m.group(1), m.group(2)}, 0
            for d, b in enumerate(reversed(body[max(0, i - 2):i]), 1):
                if re.search(r"\bcall\b", b):
                    break
                if re.search(r"= [hbd]?\[", b):
                    hit, near = 1, min(near, d)
                    half |= b.split("=", 1)[1].lstrip().startswith("h[")
            for d, b in enumerate(body[i + 1:i + 1 + window], 1):
                if any(re.search(r"\b" + r + r"\b", b) for r in dst):
                    break                       # the product used: the multiply has finished
                if re.search(r"= [hbd]?\[", b):
                    hit, near = 1, min(near, d)
                    half |= b.split("=", 1)[1].lstrip().startswith("h[")
            sites += hit
        return sites, near, half

    for ln in dis.splitlines() + ["end:"]:
        mm = LINE.match(ln)
        if not mm:
            m2 = re.match(r"^([A-Za-z_$][\w.$]*):$", ln.strip())
            if m2:                              # (a label starting with '.': a jump table's piece, still the function)
                if fn and not fn.startswith("__") and fn.split(".")[0] not in MUL64_SKIP:
                    n, near, half = scan()
                    if n:
                        found.append((fn, n, near, half))
                fn, body = m2.group(1), []
            continue
        body.append(mm.group(3))
    return found


SOFT_DOUBLE = ("__adddf3", "__subdf3", "__muldf3", "__divdf3", "__floatsidf", "__floatunsidf", "__fixdfsi",
               "__fixunsdfsi", "__extendsfdf2", "__truncdfsf2", "__eqdf2", "__nedf2", "__gtdf2", "__gedf2", "__ltdf2", "__ledf2")


# (devcpu2) the device's functions as the lines model needs them (tests/cpu_lines_test.py, a host check): each one's
# size, section (RAM code or the flash), whether its address is taken (*) or it calls through a register (!), and what it
# calls directly (call / goto, annotated or not). Written by every build, the same from the same source
AUDIO_MAP = SRC / "tools" / "audio_map.txt"


def audio_map(syms, dis):
    fa, size, sec = {}, {}, {}
    for ln in syms.splitlines():
        p = ln.split()
        if len(p) >= 5 and " F " in ln and int(p[-2], 16):
            fa[int(p[0], 16)] = p[-1]
            size[p[-1]] = int(p[-2], 16)
            sec[p[-1]] = p[-3].lstrip(".")
    calls, taken, ind, cur = {}, set(), set(), None
    for ln in dis.splitlines():
        m = re.match(r"^([A-Za-z_][\w.]*):$", ln.rstrip())
        if m:
            cur = m.group(1)
            continue
        if cur is None:
            continue
        if re.search(r"\bcall\s+r\d", ln):
            ind.add(cur)
        for c in re.finditer(r"\bcall\b\s+-?\d+\s*<([\w.]+)\s*:", ln):
            calls.setdefault(cur, set()).add(c.group(1).split("+")[0])
        for c in re.finditer(r"=\s*-?\d+\s*<([\w.]+)\s*:\s*[0-9a-f]+\s*>", ln):
            if "+" not in c.group(1):
                taken.add(c.group(1))
        m = re.match(r"^\s*([0-9a-f]+):\s+((?:[0-9a-f]{2} )+)\s+(?:call|goto)\s+(-?\d+)\s*$", ln)
        if m:                                       # (not annotated: the target, from the instruction's end)
            to = int(m.group(1), 16) + len(m.group(2).split()) + int(m.group(3))
            if fa.get(to, cur) != cur:
                calls.setdefault(cur, set()).add(fa[to])
    img = (OUT / "felucca.bin").read_bytes() if (OUT / "felucca.bin").exists() else b""
    for o in range(0, len(img) - 3, 4):             # (a function's address among the image's words: the engines' tables ..)
        w = int.from_bytes(img[o:o + 4], "little")
        if w in fa:
            taken.add(fa[w])
    out = ["# tools/build.py: the device's functions for tests/cpu_lines_test.py: name size section [*: address taken]"
           " [!: calls through a register] callees"]
    for n in sorted(size):
        fl = ("*" if n in taken else "") + ("!" if n in ind else "")
        cs = sorted(c for c in calls.get(n, ()) if c in size)
        out.append(" ".join([n, str(size[n]), sec[n]] + ([fl] if fl else []) + cs))
    AUDIO_MAP.write_text("\n".join(out) + "\n")


# (v1.4.2) the RAM arrays of narrow elements cast to structures with 32-bit fields: gfx.c dc_hash (ui.c anim_st),
# voice.c comb_buf (eng_wave.c frames), eng_drum.c drum_kit (eng_hive.c hv_st_t), project.c
# proj_scratch (gq_work_t), params.c fx_gt (fx.c reads both as one word). Each must be 4-aligned in the device's link (check)
PUNNED = ("dc_hash", "comb_buf", "drum_kit", "proj_scratch", "fx_gt")
# (v1.4.2) RAM arrays of 8- or 16-bit elements (or structs of them) in .bss/.data/.lowbuf/.eu_keep that sit 2 mod 4:
# reviewed, nothing casts them to a wider type (their elements, or memcpy). A local static named name.N in the link: its
# name. wt_x.8: the compiler splits wt_x (wt_store.c) into one global per field (wt_x.0 ..), and wt_x.8, the one at 2 mod
# 4, is only read and written as a byte (b[..]); the entry names that field alone, so another wt_x field misaligned stops
# the build. .eu_keep (app.ld, RAMTEXT's room): clay_km (clay.c, int16_t[NTRK]: MOD's knob, read as its elements and
# through the int16_t edit pointer), clay_nn (eng_form.c, uint8_t[NTRK]), eu_bk (ui_euclid.c, eu_bk_t: an int16_t and
# step_t's bytes, memcpy only)
NARROW_OK = {"apply_preset.m", "bpc", "dnz_v", "dx_pcur", "dx_snd", "form_scope", "kx_amt", "kx_ph", "ly_card",
             "mac_id", "math_fade", "math_seen", "pst_cur", "snd_at", "uh_cfg", "vd_cap", "wt_x.8",
             "clay_km", "clay_nn", "eu_bk",
             "lofi_prg_id", "wt_key", "wt_bkey"}   # (SMK-37: linked at 2 mod 4 there; uint16_t elements only, fvm_want's pg_id)


def check(img, syms, dis, rt):
    errors, notes = [], []
    mul64 = mul64_near_loads(dis)       # (0.9.9-stab) the CPU fault of felucca-bsp docs/CPU.md: a note, the code may be fine
    if mul64:
        notes.append("64-bit multiplies inlined beside loads (felucca-bsp docs/CPU.md: may corrupt a register; move them "
                     "into src/core.h's mul64 helpers): " +
                     ", ".join(f"{f} ({n} site{'s' if n > 1 else ''}, a load {d} insn{'s' if d > 1 else ''} away{', 16-bit' if h else ''})"
                               for f, n, d, h in mul64[:8]) + (" ..." if len(mul64) > 8 else ""))
    else:
        notes.append("no 64-bit multiply inlined beside a load (src/core.h mul64 helpers; felucca-bsp docs/CPU.md)")
    radio = [f for f, n, d, h in mul64 if re.match(r"(xa|xv)_", f)]
    if radio:                           # (v1.8.2) RADIO's voices run per sample for minutes: none of the fault's sites there
        errors.append(f"RADIO (alien_smp.c) with a 64-bit multiply inlined beside a load (core.h mul64): {radio}")
    dbl = [n for n in SOFT_DOUBLE if re.search(r"\s" + n + r"$", syms, re.M)]
    if dbl:                             # (0.9.9-stab) the pi32v2 has no double: a soft one is a slow mistake (fm1-base's check)
        errors.append(f"soft-double routines linked (a double crept in): {dbl}")
    else:
        notes.append("no soft-double routine linked")
    # (v1.4.2) arrays of 16-bit or 8-bit elements the code reads as 32-bit structures (type-punned): the linker gives them
    # their element's alignment only, and the FM-1 faults on a misaligned word (MA-01: v1.4's dc_hash at 2 mod 4, anim_st
    # read every frame); the hosts (x86) never fault, so only the device's link can be checked
    bad = []
    for name in PUNNED:
        m = re.search(r"^([0-9a-f]{8}) .*\s" + re.escape(name) + r"$", syms, re.M)
        if not m:
            bad.append(f"{name} (not found)")
        elif int(m.group(1), 16) % 4:
            bad.append(f"{name} at {m.group(1)}")
    if bad:
        errors.append("type-punned RAM arrays not 4-aligned (a misaligned word faults on the FM-1): " + ", ".join(bad))
    else:
        notes.append("type-punned RAM arrays 4-aligned: " + " ".join(PUNNED))
    # .. and every RAM object whose size is a multiple of 4 must be 4-aligned, every pool object of 2 bytes or more too
    # (its source says aligned(4)), every .eu_keep object of 4 bytes or more (RAMTEXT's room, app.ld: nothing in the
    # sources aligns them, the linker packs them by their elements), but those of 8- or 16-bit elements that nothing
    # reads as wider (NARROW_OK: each reviewed, read and written only as its elements or by memcpy; an entry with a
    # field's number, name.N, that field alone): a new one misaligned stops the build until it is aligned or reviewed
    # into the list
    odd = []
    for m in re.finditer(r"^([0-9a-f]{8}) .{7} (\.pool\S*|\.bss\S*|\.data\S*|\.noinit|\.lowbuf|\.eu_keep)\s+([0-9a-f]{8}) (\S+)$",
                         syms, re.M):
        a, sz, name, sec = int(m.group(1), 16), int(m.group(3), 16), m.group(4), m.group(2)
        pool = sec.startswith(".pool")                    # every pool object is aligned(4) in its source (v1.4.2)
        big = sz >= 2 if pool else sz >= 4 if sec == ".eu_keep" else sz >= 4 and sz % 4 == 0
        if a % 4 and big and name not in NARROW_OK and re.sub(r"\.\d+$", "", name) not in NARROW_OK:
            odd.append(f"{name} ({sec} {m.group(1)}, {sz} B)")
    if odd:
        errors.append("RAM objects of a multiple of 4 bytes not 4-aligned and not reviewed (tools/build.py NARROW_OK): "
                      + ", ".join(odd[:12]) + (" ..." if len(odd) > 12 else ""))
    else:
        notes.append("RAM objects of a multiple of 4 bytes, pool and .eu_keep objects: 4-aligned, or narrow and reviewed "
                     "(NARROW_OK)")
    # (v1.4.2) .. and the code itself: every 16- and 32-bit access whose base may hold a constant address (a symbol + an
    # offset or a known index, tools/misalign_scan.py) on its width's alignment (the audit's scan: v1.4's dc_hash showed
    # as 73 such accesses)
    import misalign_scan
    mis = misalign_scan.scan(dis, syms)
    if mis:
        errors.append(f"misaligned word accesses with a constant base (tools/misalign_scan.py): {len(mis)}: "
                      + "; ".join(mis[:6]) + (" ..." if len(mis) > 6 else ""))
    else:
        notes.append("misaligned word accesses with a constant base (tools/misalign_scan.py): 0")
    m = re.search(r"^([0-9a-f]+) .*\s_start$", syms, re.M)
    if not m or int(m.group(1), 16) != APP_XIP:
        errors.append(f"_start is not at {APP_XIP:#x}")
    if img[:4] != bytes.fromhex("04818000"):
        errors.append(f"image starts with {img[:4].hex()}, not the entry stub")
    if BOARD == "fm1" and not re.search(r"^[0-9a-f]+ .*\s\.ram_text\s.*\sfm1_rf_burst_run$", syms, re.M):   # (SMK: no radio)
        errors.append("bt: the radio's crystal ramp (hal/fm1_ble_rf.h fm1_rf_burst_run) is not in .ram_text: a flash "
                      "fetch in it hangs the FM-1 (Melodee's finding)")
    rt_calls = [ln for ln in rt.splitlines() if re.search(r"\bcall\b", ln)]
    if rt_calls:                    # RAM code runs with the flash off: no calls into XIP
        errors.append(f".ram_text contains calls: {rt_calls[:3]}")
    else:
        notes.append(f".ram_text: {len([ln for ln in rt.splitlines() if LINE.match(ln)])} insns, no calls")
    for ln in dis.splitlines():     # nothing may call or load an address in the chip ROM
        mm = LINE.match(ln)
        if not mm:
            continue
        for v in re.findall(r"= (-?\d+) <|call -?\d+ <[^:>]*: ([0-9a-f]+) >", mm.group(3)):
            val = (int(v[0]) & 0xFFFFFFFF) if v[0] else int(v[1], 16) & 0xFFFFFFFF
            if 0xFFC00000 <= val < 0xFFD00000:
                errors.append(f"reference to ROM address {val:#010x}")
    if len(img) > APP_SLOT:
        errors.append(f"image {len(img)} B exceeds the app slot")
    ld = re.search(r"XIP\s*\(rx\)\s*:\s*ORIGIN = (0x[0-9A-Fa-f]+), LENGTH = (0x[0-9A-Fa-f]+)", (FW / "app.ld").read_text())
    if not ld or int(ld[1], 16) != APP_XIP or int(ld[2], 16) != APP_SLOT:
        errors.append(f"app.ld XIP must be ORIGIN {APP_XIP:#x}, LENGTH {APP_SLOT:#x} (fm1pkg_make.APP_SLOT)")

    def sym(name):
        mm = re.search(r"^([0-9a-f]+) .*\s" + name + r"$", syms, re.M)
        return int(mm.group(1), 16) if mm else 0
    bss = sym("_bss_end") - 0x01C08000
    pool = sym("_pool_end") - sym("_pool_start")
    pool_top = max(sym("_pool_end"), sym("_c1_stack_hi"))   # (the second core's stacks after the pool)
    notes.append(f"image {len(img)} B of the {APP_SLOT} B slot ({APP_SLOT - len(img)} B free); RAM .data+.bss {bss} B of 98304; pool {pool} B, spare {POOL_END - pool_top} B")
    notes.append(f"LOWBUF {sym('_low_end') - sym('_low_start')} B of 32768 B (linker-enforced)")
    if bss > 96 * 1024:
        errors.append("RAM region overflow")
    if POOL_END - pool_top < 8192:                # keep >= 8 KiB of the pool spare
        errors.append(f"pool headroom {POOL_END - pool_top} B < 8192 B")
    # (JIANT 0.6.78) the RAM code at the pool's top: a call reaches +-4 MiB (app.ld), so from the lowest RAM code
    # address the XIP image must end within 4 MiB; and the room left for RAM code
    # (0.7.5) what must be in reach is what RAM code calls, not the whole image: the calls in .ram_text (none),
    # .c1_text and .hot_text, from the disassembly (`call <rel> <name : addr>`); the sound code they call comes early
    # in the image (the TU's order: engines, voice, fx before the UI), so the UI can grow past the old whole-image
    # bound (the image's end in reach of the lowest RAM code: 12 KiB short by 0.7.5, after RAMTEXT moved up twice)
    targets, sect = [], None
    for ln in dis.splitlines():
        mm = re.match(r"Disassembly of section (\S+):", ln)
        if mm:
            sect = mm.group(1)
            continue
        if sect in (".ram_text", ".c1_text", ".hot_text"):
            mm = re.search(r"\bcall\b[^<]*<([\w.]+)\s*:\s*([0-9a-f]+)\s*>", ln)
            at = LINE.match(ln)
            if mm and at and int(mm.group(2), 16) >= APP_XIP:   # (devcpu3: each call's reach from its own address,
                # the RAM code no longer all within reach of the farthest callee from its bottom)
                targets.append((int(mm.group(2), 16) - int(at.group(1), 16), mm.group(1)))
    far = max(targets) if targets else (APP_XIP - sym("_rt_start"), "-")
    reach = 0x400000 - far[0]
    ramcode = sym("_hot_end") - sym("_rt_start")
    notes.append(f"RAM code {ramcode} B of {RAMTEXT_END - sym('_rt_start')}; {len(targets)} calls into the image, the farthest "
                 f"{far[1]} with {reach} B of reach to spare (the image's end: {sym('_rt_start') + 0x400000 - sym('_etext')} B)")
    if not targets and "call" in dis:
        errors.append("no call from RAM code found in the disassembly: the reach check cannot read it")
    if reach < 12288:                              # (12 KiB to spare beyond the farthest callee)
        errors.append(f"RAM code's farthest call ({far[1]}) has only {reach} B of reach to spare (< 12 KiB): "
                      "move RAMTEXT up (app.ld) or that code earlier in the image")
    if RAMTEXT_END - sym("_hot_end") < 2048:
        errors.append(f"RAM code headroom {RAMTEXT_END - sym('_hot_end')} B < 2048 B")
    # (c1fault) no formula compiled in the audio: fvm_compile out of the direct calls' reach of the audio interrupt
    # and core 1's job (the parser's recursion overflowed core 1's stack: eng_lofi.c fvm_want, engines.c fvm_serve).
    # The engines' renders are called through their table: tests/c1stack_test.c covers them on the host
    graph, cur = {}, None
    for ln in dis.splitlines():
        mm = re.match(r"^([A-Za-z_][\w.]*):$", ln)
        if mm:
            cur = graph.setdefault(mm.group(1), set())
            continue
        mm = cur is not None and re.search(r"\bcall [-\d]+ <([\w.]+)", ln)
        if mm:
            cur.add(mm.group(1))
    seen, todo = set(), [r for r in ("fm1_alnk0_irq", "mc_job") if r in graph]
    while todo:
        f = todo.pop()
        if f not in seen:
            seen.add(f)
            todo.extend(graph.get(f, ()))
    if "fvm_compile" in seen:
        errors.append("the audio reaches fvm_compile (a formula compiled in the audio: eng_lofi.c fvm_want)")
    elif len(seen) < 100:
        errors.append("the audio's call graph not found in the disassembly")
    else:
        notes.append(f"audio: {len(seen)} functions reached, no formula compiled in it")
    return errors, notes


# Every hardware register access lives in hal/. In src/ and loader/ (comments stripped):
#  - no volatile pointer cast, except of a C object's address (`*(volatile T *)&x`: a read-once
#    of a RAM flag shared with an ISR, e.g. usb.c ota_wire_send);
#  - no literal in a register or reserved window (core SFRs 0x10000-0x13FFF, SFC 0x40000-0x43FFF,
#    GPIO/IOMAP 0x50000-0x51FFF, CPU 0x1EE0000-0x1EEFFFF, RAM top 0x01C7F000- (boot info,
#    mailbox, vectors), XIP 0x02000000-0x020FFFFF);
#  - no inline asm, except the empty compiler barrier RING_PUBLISH() (emits no instruction);
#  - no HAL register macro (a hal/ #define that is, or expands to, a volatile access).
# Linker symbols (_bss_start[], _rt_load[], ...) are plain C objects and pass.
MMIO_LIT = re.compile(r"\b0x0*(1[0-3][0-9a-f]{3}|4[0-3][0-9a-f]{3}|5[01][0-9a-f]{3}|1ee[0-9a-f]{4}|"
                      r"1c7f[0-9a-f]{3}|20[0-9a-f]{5})u?l?\b", re.I)
MMIO_CAST = re.compile(r"\(\s*(?:const\s+)?volatile\b[^()]*\*\s*\)(?!\s*&)")
MMIO_ASM = re.compile(r"\b(?:__asm__|asm)\b(?!\s+volatile\s*\(\s*\"\"\s*:::\s*\"memory\"\s*\))")


def mmio_check():
    def strip(s):
        s = re.sub(r"/\*.*?\*/", lambda m: "\n" * m.group(0).count("\n"), s, flags=re.S)
        return re.sub(r"//[^\n]*", "", s)
    defs = {}
    for h in sorted((FW / "hal").glob("*.h")):
        for m in re.finditer(r"^#define\s+(\w+)(?:\([^)]*\))?\s+(.*)$", strip(h.read_text()), re.M):
            defs[m.group(1)] = m.group(2)
    regs = {n for n, b in defs.items() if re.search(r"\bvolatile\b", b)}
    while True:                                   # macros built on register macros (FM1_WR_LIMIT_H -> FM1_X2)
        more = {n for n, b in defs.items() if n not in regs and set(re.findall(r"\w+", b)) & regs}
        if not more:
            break
        regs |= more
    errors = []
    for f in sorted([*(FW / "src").glob("*.[ch]"), *(FW / "loader").glob("*.c")]):
        for no, ln in enumerate(strip(f.read_text()).splitlines(), 1):
            where = f"{f.relative_to(FW)}:{no}"
            for rx, what in ((MMIO_LIT, "register/window address"), (MMIO_CAST, "volatile pointer cast"),
                             (MMIO_ASM, "inline asm")):
                m = rx.search(ln)
                if m:
                    errors.append(f"{where}: {what} outside hal/ ({m.group(0).strip()}); add a hal/ helper")
            used = set(re.findall(r"\b[A-Z_][A-Z0-9_]*\b", ln)) & regs
            if used:
                errors.append(f"{where}: HAL register macro {sorted(used)[0]} outside hal/; use a hal/ helper")
    return errors


def set_board(board, model):
    """(SMK-37) the board's flags, output folder, package layout and identity"""
    global BOARD, MODEL, OUT, LDR, PRODUCT, LAYOUT, LAYOUT_LD, LAYOUT_CST, AUDIO_MAP
    BOARD = (board or "fm1").lower().replace("-", "")
    if BOARD not in BOARD_DEFS:
        raise SystemExit(f"BOARD={BOARD}: use fm1 or smk37")
    MODEL = (model or "pro").lower()
    if MODEL not in fm1pkg_make.MODELS or (MODEL != "pro" and BOARD != "smk37"):
        raise SystemExit(f"MODEL={MODEL}: {' or '.join(sorted(fm1pkg_make.MODELS))}, with BOARD=smk37")
    fm1pkg_make.set_board(BOARD)
    if BOARD == "smk37":
        name = fm1pkg_make.MODELS[MODEL]
        BOARD_DEFS[BOARD] = ["-DBOARD_SMK37=1", f'-DSMK_MODEL="{name}"']
        v = os.environ.get("FELUCCA_SMK_FLASH")   # (docs/SMK37.md) 1: the store on the SMK's own part (0xEB6014)
        if v in ("0", "1"):
            BOARD_DEFS[BOARD].append(f"-DFELUCCA_SMK_FLASH={v}")
        if os.environ.get("FELUCCA_SMK_CTL") == "1":   # the package that starts as a MIDI controller (smk_ctl.c)
            BOARD_DEFS[BOARD].append("-DFELUCCA_SMK_CTL=1")
        OUT = SRC / "build" / f"smk37-{MODEL}"
        LDR = OUT / "loader"
        LAYOUT_LD = OUT / "layout.ld"
        LAYOUT_CST = OUT / "layout_cst.ld"
        AUDIO_MAP = OUT / "audio_map.txt"      # (V10.8.92) the FM-1's tools/audio_map.txt is the FM-1's image's
        # the sound's pinned layout is the FM-1's image's (tools/audio_layout.txt): the SMK's UI differs, so its
        # image keeps a layout of its own (recorded by its first build, FELUCCA_REPIN=1 anew; both models share it;
        # (BYTE) the flash build, FELUCCA_SMK_FLASH=1, has more UI code before the sound: a layout of its own too)
        LAYOUT = SRC / "tools" / ("audio_layout_smk37_flash.txt" if v == "1" else "audio_layout_smk37.txt")
        PRODUCT = name + "_9" + smk_version_digits()   # (BYTE) e.g. "SMK-37 Pro_916" for BYTE v1.6.1 (--release X.Y: _9XY)
    c2_board()


def smk_version_digits():
    """(BYTE, SMK-37) the SMK identity's two digits from BYTE's own version (firmware/src/felucca.c FELUCCA_VERSION,
    "BYTE vX.Y..." -> "XY"), as a release build of it gets (--release X.Y: "_9XY"): so JIANT Studio's installer tells a
    BYTE SMK package ("SMK-37 Pro_916") from the JIANT SMK port's ("SMK-37 Pro_909")"""
    m = re.search(r'#define FELUCCA_VERSION "BYTE v(\d)\.(\d)', (FW / "src" / "felucca.c").read_text())
    if not m:
        raise SystemExit("smk37: no BYTE vX.Y in firmware/src/felucca.c FELUCCA_VERSION (the SMK identity's digits)")
    return m[1] + m[2]


def main():
    global PRODUCT, VERSION
    ap = argparse.ArgumentParser()
    ap.add_argument("--release", metavar="X.Y", help="release build: identity FM-1_9XY, version string vX.Y")
    ap.add_argument("--sdk", type=Path, help="JieLi AC79 SDK checkout (default: $AC79_SDK)")
    ap.add_argument("--board", choices=sorted(BOARD_DEFS), default=None,
                    help="target board: fm1 (default) or smk37, the M-VAVE SMK-37 (default: $BOARD, else fm1)")
    ap.add_argument("--model", choices=sorted(fm1pkg_make.MODELS), default=None,
                    help="smk37: the model's name, pro (default) or elite (default: $MODEL, else pro)")
    a = ap.parse_args()
    board = a.board or os.environ.get("BOARD") or "fm1"
    set_board(board, a.model or (os.environ.get("MODEL") if board.lower() == "smk37" else None))
    name = "felucca.fwsc" if BOARD == "fm1" else f"felucca-smk37-{MODEL}.fwsc"
    if a.release:                   # one digit each: the identity has room for two (X.Y.Z and X.Y.Z.W keep X.Y's)
        m = re.fullmatch(r"(\d)\.(\d)(?:\.\d){0,2}(-[A-Za-z0-9]+)?", a.release)
        if not m:
            raise SystemExit(f"--release {a.release}: use X.Y, X.Y.Z, X.Y.Z.W or X.Y-suffix, one digit each")
        PRODUCT = PRODUCT[:PRODUCT.index("_")] + "_9" + m[1] + m[2]   # FM-1_9XY, SMK-37 Pro_9XY
        VERSION = "v" + a.release.lower()      # e.g. v1.0, v1.1-rc1
        name = name[:-len(".fwsc")] + f"-{a.release}.fwsc"
    fm1pkg_make.SDK = a.sdk
    for rel, sha in SDK_SHA256.items():          # fail early without the SDK
        if hashlib.sha256(fm1pkg_make.sdk_file(rel)).hexdigest() != sha:
            print(f"warning: SDK {rel} differs from AC79NN_SDK_V1.2.1; the package will not match the reference")
    OUT.mkdir(parents=True, exist_ok=True)
    with ThreadPoolExecutor(2) as ex:
        gen, ldr = ex.submit(generate), ex.submit(build_loader)
        gen.result()
        ota = ldr.result()
    img, syms, dis, rt = build_app()
    errors, notes = check(img, syms, dis, rt)
    c2_err, c2_notes = c2_check(syms, dis)
    errors += c2_err
    notes += c2_notes
    audio_map(syms, dis)
    hal_err = mmio_check()
    errors += hal_err
    # (flash audit) the per-subsystem budgets and the reserves (tools/flash_budget.json): printed, enforced with
    # FELUCCA_BUDGET=enforce (CI)
    import flash_budget

    def symv(name):
        mm = re.search(r"^([0-9a-f]+) .*\s" + name + r"$", syms, re.M)
        return int(mm.group(1), 16) if mm else 0
    c2_len = (OUT / "c2.bin").stat().st_size if (OUT / "c2.bin").exists() else 0
    if BOARD == "fm1":              # (the FM-1's budgets and its bt.bin; the SMK-37's slot, RAM and pool: the checks above)
        b_err, b_notes = flash_budget.report(syms, len(img), APP_SLOT, c2_len, (OUT / "bt.bin").stat().st_size,
                                             POOL_END - max(symv("_pool_end"), symv("_c1_stack_hi")),
                                             98304 - (symv("_bss_end") - 0x01C08000), toolchain())
        errors += b_err
        notes += b_notes
    if not hal_err:
        notes.append("register access: hal/ only (src/, loader/ clean)")
    for n in notes:
        print("  ok   ", n)
    for e in errors:
        print("  FAIL ", e)
    if errors:
        raise SystemExit("build: checks failed")
    c2 = (OUT / "c2.bin").read_bytes() if (OUT / "c2.bin").exists() else None
    if BOARD == "fm1":
        pkg = fm1pkg_make.ufw(fm1pkg_make.flash_image(img, fm1pkg_make.KEY), ota, PRODUCT, (OUT / "bt.bin").read_bytes(), c2)
    else:                           # (SMK-37) no bt.bin; its second code segment inside flash.bin (fm1pkg_make SMK_C2)
        pkg = fm1pkg_make.ufw(fm1pkg_make.flash_image(img, fm1pkg_make.KEY, c2), ota, PRODUCT)
    (OUT / name).write_bytes(pkg)
    print(f"app      {OUT / 'felucca.bin'}  {len(img)} B")
    print(f"loader   {LDR / 'ota.bin'}  {len(ota)} B")
    print(f"package  {OUT / name}  {len(pkg)} B, identity {PRODUCT}" +
          (f", board {BOARD}, flash.bin {fm1pkg_make.FLASH_SIZE:#x}" if BOARD != "fm1" else ""))
    if a.release:                   # what a release carries: the package, the app and every licence they need
        rel = OUT / f"release-{a.release}"
        shutil.rmtree(rel, ignore_errors=True)
        (rel / "LICENSES").mkdir(parents=True)
        app = f"felucca-{a.release}-app.bin"
        (rel / name).write_bytes(pkg)
        (rel / app).write_bytes(img)
        (rel / "SHA256SUMS").write_text("".join(f"{hashlib.sha256(b).hexdigest()}  {n}\n"
                                                for n, b in ((name, pkg), (app, bytes(img)))))
        for f in sorted((SRC / "LICENSES").glob("*.txt")):
            shutil.copy(f, rel / "LICENSES" / f.name)
        for doc in ("LICENSE", "LICENSING.md"):
            shutil.copy(SRC / doc, rel / doc)
        print(f"release  {rel}/")
    return 0


if __name__ == "__main__":
    sys.exit(main())


