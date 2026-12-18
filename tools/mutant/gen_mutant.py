#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Juan Ignacio Antonucci (Juan Jiant)
"""MUTANT V4 HARMONIC's tables, offline (the firmware renders them, never computes them).

The formulas are the approved prototype's (docs/mutant/MUTANT-V4-Harmonic.html, `banks` and `patterns`), written
out here in numpy: eight families x NF frames x 128 samples, 24 harmonics with the taper exp(-(h/22)^4), each
family's fixed phases 0.28 sin(h (k+1) 0.7), every frame normalised to its peak; twelve modulation patterns x 64
points, clamped 0..1. tests/mutant_test.c checks the 16-frame banks against the HTML's own (v4_golden.mjs).

  python3 tools/mutant/gen_mutant.py OUT.h           the firmware header (firmware/src/mutant_tab.h)
  python3 tools/mutant/gen_mutant.py --f32 DIR NF    float banks for the quantization study
"""
import math
import sys
from pathlib import Path

import numpy as np

NFAM, NS, NH = 8, 128, 24
FAMILIES = ["REESE", "GROWL", "TEAROUT", "RIDDIM", "NEURO", "SCREAM", "ALIEN", "LIQUID"]
PATTERNS = ["CLASSIC", "CHOP", "TALKING", "DOUBLE", "REVERSE", "NEURO", "TRIPLET", "GALLOP", "STUTTER", "ACCEL",
            "ELASTIC", "CHAOS"]


def amps(k, z):
    h = np.arange(25, dtype=np.float64)
    hs = np.where(h == 0, 1.0, h)                       # (h = 0 is set to 0 below)

    def g(c, w):
        return np.exp(-((h - c) ** 2) / (2 * w * w))
    odd = (h % 2) != 0
    A = [
        (1 + .8 * np.cos(h * (.5 + z * .65))) / hs ** 1.1,
        (1.5 * g(3 + z * 5, 1.2) + g(10 + z * 7, 1.8) + .03) / hs ** .35,
        (.15 + g(5 + z * 9, 2.2)) * np.where(odd, 1, .35) / hs ** .45,
        np.where(odd, 1, .025) * (1 - .94 * g(5 + z * 10, 1.6)) / hs ** .8,
        (.1 + g(4 + z * 7, 2) + g(15 - z * 4, 2)) * (1 - .95 * g(8 + z * 5, 1.2)) / hs ** .4,
        g(8 + z * 10, 1.4) + .5 * g(3 + z * 3, 1.1),
        (.04 + g(5 + z * 4, .8) + g(14 - z * 4, .9)) * np.where(h % 3 == 0, 1, .35),
        g(2 + z * 3, 1.4) + .2 * g(7 + z * 5, 2),
    ][k]
    a = (A + np.where(h == 1, .16, 0)) * np.exp(-((h / 22) ** 4))
    a[0] = 0
    return a


def banks(nf=16):
    out = np.zeros((NFAM, nf, NS))
    i = np.arange(NS)
    for k in range(NFAM):
        for j in range(nf):
            z = j / (nf - 1)
            a = amps(k, z)
            y = np.zeros(NS)
            for h in range(1, NH + 1):
                y += a[h] * np.sin(2 * math.pi * h * i / NS + .28 * math.sin(h * (k + 1) * .7))
            pk = np.max(np.abs(y))
            out[k, j] = y / (pk or 1)
    return out


def patterns():
    x = np.arange(64) / 64
    fr = lambda v: v - np.floor(v)
    sn = lambda v: np.sin(2 * math.pi * v)
    i = np.arange(64)
    P = [
        .5 - .5 * np.cos(2 * math.pi * x),
        np.where(fr(x * 2) < .48, 1, .04),
        np.sin(2 * math.pi * x) ** 2 * (.7 + .3 * np.cos(2 * math.pi * 3 * x)),
        np.exp(-((fr(x * 2) - .18) ** 2) / .008) + .7 * np.exp(-((fr(x * 2) - .52) ** 2) / .012),
        fr(x * 2) ** 2.5,
        .5 + .24 * sn(x * 3) + .17 * sn(x * 7) + .08 * np.cos(2 * math.pi * x * 11),
        np.sin(math.pi * x * 3) ** 2,
        np.array([1, .65, .1, .8, .1, .1, 1, .3])[i >> 3],
        np.where(fr(x * 12) < .55, 1 - x * .7, .05),
        .5 - .5 * np.cos(2 * math.pi * x * x * 8),
        .5 + .5 * np.sin(2 * math.pi * x * 2 + 2 * sn(x)),
        np.array([.2, .9, .4, .7, .1, 1, .6, .2, .8, .4, .95, .15])[np.floor(x * 12).astype(int)],
    ]
    return np.clip(np.array(P), 0, 1)


def arr(name, ctype, vals, per=16):
    out = [f"static const {ctype} {name}[{len(vals)}] = {{"]
    for i in range(0, len(vals), per):
        out.append("    " + ",".join(str(int(v)) for v in vals[i:i + per]) + ",")
    out.append("};")
    return out


FS = 44100
AS = 30720                                              # amplitude scale (max |a/peak| 1.027 x AS < 32767)


def coef(hz, fs):
    return 1 - math.exp(-2 * math.pi * hz / fs)


def harmonic_bank():
    """each frame as the HTML draws it: sum_h a_h sin(2 pi h i / 128 + phi_kh) / peak -> the 24 a_h / peak"""
    i = np.arange(NS)
    A = np.zeros((NFAM, 16, NH))
    ph = np.array([[.28 * math.sin(h * (k + 1) * .7) for h in range(1, NH + 1)] for k in range(NFAM)])
    for k in range(NFAM):
        for j in range(16):
            a = amps(k, j / 15)
            y = sum(a[h] * np.sin(2 * math.pi * h * i / NS + ph[k, h - 1]) for h in range(1, NH + 1))
            A[k, j] = a[1:] / np.max(np.abs(y))
    return A, ph


def header(path):
    A, ph = harmonic_bank()
    aq = np.round(A * AS).astype(np.int64)
    assert np.abs(aq).max() < 32767
    pc = np.round(32767 * np.cos(ph)).astype(np.int64)
    ps = np.round(32767 * np.sin(ph)).astype(np.int64)
    phl = np.stack([pc, ps], -1).reshape(-1)
    sin128 = [int(round(32767 * math.sin(2 * math.pi * k / 128))) for k in range(128)]
    pat = np.clip(np.round(patterns() * 65535), 0, 65535).astype(np.int64)
    tanh = [int(round(32767 * math.tanh(k / 64))) for k in range(513)]
    gain = [int(round(32768 * min(1.55, max(.55, (.25 / max(.08, k / 128)) ** .38)))) for k in range(161)]
    cf = [min(65535, int(round(65536 * coef(k * 256, FS)))) for k in range(81)]
    ck = [[int(round((65536 if hz != 5 else 1 << 24) * coef(hz, FS / 2 ** hs))) for hz in (85, 260, 45, 5, 25)]
          for hs in range(3)]                           # (the 5 Hz release Q24: Q16 is 0.7 % off, the levels' -66 dB)
    csub = [[int(round(65536 * (1 - (1 - coef(95, FS / 2 ** hs)) ** n))) for n in range(9)] for hs in range(3)]
    # the one-pole's exact step over n samples for an input ramping from G0 to G1: g += A (G0 - g) + B (G1 - G0)
    bsub = [[int(round(65536 * sum(coef(95, FS / 2 ** hs) * (1 - coef(95, FS / 2 ** hs)) ** (n - q) * q / n
                                   for q in range(1, n + 1)))) if n else 0 for n in range(9)] for hs in range(3)]
    mpow = [int(round(65536 * (1 - coef(95, FS)) ** k)) for k in range(65)]
    cblk = int(round(65536 * coef(95, FS / 64)))
    rcp = [65535] + [min(65535, int(round(65536 / n))) for n in range(1, 65)]
    L = ["/* generated by tools/mutant/gen_mutant.py: MUTANT V4 HARMONIC's tables (docs/mutant/MUTANT-V4-Harmonic.html);",
         " * do not edit (tests/mutant_test.c checks the frames against the HTML's own banks) */",
         "#pragma once", "#include <stdint.h>",
         f"#define MT_NFAM {NFAM}", "#define MT_NFR 16", f"#define MT_NH {NH}", "#define MT_NPAT 12",
         f"#define MT_AS {AS}               /* MT_AMP's scale: a / peak x MT_AS */",
         "/* MT_AMP[(family * 16 + frame) * 24 + h - 1]: harmonic h's amplitude over the frame's peak (the HTML's table, frame",
         " * by frame, is sum_h a_h sin(2 pi h i / 128 + phi) / peak: the same 128 points, rebuilt on demand, 81.7 dB) */"]
    L += ["#ifndef MT_AMP_AT",
          "#define MT_AMP_AT                 /* (eng_mutant.c: the Bluetooth segment's data on the FM-1, BTAPP_RO) */",
          "#endif"]
    L += [ln.replace("static const int16_t MT_AMP[3072]", "static const int16_t MT_AMP[3072] MT_AMP_AT", 1)
          for ln in arr("MT_AMP", "int16_t", aq.reshape(-1), 24)]
    L += ["/* MT_PH[(family * 24 + h - 1) * 2 + 0 / 1]: cos / sin of the family's phase 0.28 sin(h (k + 1) 0.7), Q15 */"]
    L += arr("MT_PH", "int16_t", phl, 16)
    L += ["/* MT_SIN[k]: sin(2 pi k / 128), Q15 */"]
    L += arr("MT_SIN", "int16_t", sin128)
    L += ["/* MT_PAT[pattern * 64 + i]: the twelve modulation curves (the HTML's, clamped 0..1), Q16 (65535 = 1) */"]
    L += arr("MT_PAT", "uint16_t", pat.reshape(-1))
    L += ["/* MT_TANH[k]: tanh(k / 64), Q15, k 0..512 (|x| 0..8) */"]
    L += arr("MT_TANH", "int16_t", tanh)
    L += ["/* MT_GAIN[k]: the bands' gain clamp((0.25 / max(0.08, e))^0.38, 0.55, 1.55), e = k / 128, Q15 (0.55 above) */"]
    L += [ln.replace("static const uint16_t MT_GAIN[161]", "static const uint16_t MT_GAIN[161] MT_AMP_AT", 1)
          for ln in arr("MT_GAIN", "uint16_t", gain)]   # (V5.3: with MT_AMP, out of the app slot)
    L += ["/* MT_COEF[k]: a one-pole's coefficient 1 - exp(-2 pi f / 44100), f = 256 k Hz, Q16 */"]
    L += arr("MT_COEF", "uint16_t", cf)
    L += ["/* MT_CK[hs][]: the fixed one-poles at 44.1 kHz >> hs (85 Hz high-pass, 260 Hz low band, envelope 45 / 5 Hz,",
          " * the 25 Hz DC blocker), Q16; the release (5 Hz) Q24 */",
          "static const uint16_t MT_CK[3][5] = {" + ", ".join("{" + ", ".join(map(str, r)) + "}" for r in ck) + "};",
          "/* MT_CSUB[hs][n]: the 95 Hz smoothing of the gestures over n samples at 44.1 kHz >> hs, Q16 */",
          "static const uint16_t MT_CSUB[3][9] = {" + ", ".join("{" + ", ".join(map(str, r)) + "}" for r in csub) + "};",
          "/* MT_BSUB[hs][n]: .. its share of the input's ramp across the n samples (exact for a linear input), Q16 */",
          "static const uint16_t MT_BSUB[3][9] = {" + ", ".join("{" + ", ".join(map(str, r)) + "}" for r in bsub) + "};",
          f"#define MT_CBLK {cblk}u          /* the macros' 95 Hz smoothing over a block of 64, Q16 */"]
    L += ["/* MT_MPOW[k]: (1 - c)^k, c the 95 Hz one-pole's at 44.1 kHz: a macro k samples after its block's start, Q16 */"]
    L += arr("MT_MPOW", "uint16_t", [min(65535, v) for v in mpow])
    L += ["/* MT_RCP[n]: 65536 / n (n 1..64; 0: 65535) */"]
    L += arr("MT_RCP", "uint16_t", rcp)
    L += ["static const char *const MT_FAM_NAME[MT_NFAM] = {" + ", ".join(f'"{n}"' for n in FAMILIES) + "};",
          "static const char *const MT_PAT_NAME[MT_NPAT] = {" + ", ".join(f'"{n}"' for n in PATTERNS) + "};"]
    Path(path).write_text("\n".join(L) + "\n")
    nb = aq.size * 2 + phl.size * 2 + 256 + pat.size * 2 + 513 * 2 + 161 * 2 + 81 * 2 + 30 + 54 + 130
    print(f"mutant: tables {nb} B -> {path}")


if __name__ == "__main__":
    if sys.argv[1] == "--f32":
        d, nf = Path(sys.argv[2]), int(sys.argv[3])
        d.mkdir(parents=True, exist_ok=True)
        banks(nf).astype(np.float32).tofile(d / f"bank{nf}.f32")
        patterns().astype(np.float32).tofile(d / "pat.f32")
    else:
        header(sys.argv[1])
