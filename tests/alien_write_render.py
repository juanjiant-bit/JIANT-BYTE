#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Juan Ignacio Antonucci (Juan Jiant)
"""(v1.4.3) ALIEN WRITE's songs against the slice (the design's P2 + P3 render comparison): tests/alien_write_render.c
renders SEC seconds of a written song of each style, tests/alien_slice.c its references (breakcore, ambient, choir);
the same measures on both (alien_mixcheck.py's: the loudness, the low end's share, the spectral centroid, the width,
the onsets a second), the written song within the tolerances of its reference, the numbers printed for the owner, who
listens to both (the .raw files: 16-bit stereo 44.1 kHz).
   python3 tests/alien_write_render.py BUILD_DIR [SEC]"""
import os, subprocess, sys

import numpy as np
from scipy import signal

FS = 44100
PAIRS = (("BREAKCORE", "breakcore"), ("DEEP_AMBIENT", "ambient"), ("CHANT", "choir"))
TOL = {"rms": 9.0, "low": 35.0, "cent": 3.0, "side": 20.0, "ons": 4.0}   # dB, points, x ratio, points, x ratio


def cc(src, out):
    subprocess.run([os.environ.get("CC", "cc"), "-std=gnu99", "-O2", "-w", "-Ibuild/gen", "-Ifirmware/src", "-Itests", "-o", out,
                    src, "-lm"], check=True)


def measure(path):
    x = np.fromfile(path, dtype="<i2").astype(np.float64).reshape(-1, 2) / 32768.0
    m, s = x.mean(axis=1), (x[:, 0] - x[:, 1]) / 2
    f, p = signal.welch(m, FS, nperseg=8192)
    rms = 20 * np.log10(np.sqrt((m ** 2).mean()) + 1e-12)
    low = p[f < 150].sum() / p.sum() * 100
    cent = (f * p).sum() / p.sum()
    side = (s ** 2).sum() / ((m ** 2).sum() + (s ** 2).sum()) * 100
    hop = 512
    e = np.sqrt(np.convolve(m ** 2, np.ones(hop), mode="valid")[::hop] / hop)
    fl = np.maximum(np.diff(np.log(e + 1e-6)), 0)
    pk, _ = signal.find_peaks(fl, height=max(np.percentile(fl, 90), 0.3), distance=4)
    return {"rms": rms, "low": low, "cent": cent, "side": side, "ons": len(pk) / (len(m) / FS)}


def main():
    out = sys.argv[1]
    sec = sys.argv[2] if len(sys.argv) > 2 else "60"
    os.makedirs(out, exist_ok=True)
    cc("tests/alien_write_render.c", os.path.join(out, "awr"))
    cc("tests/alien_slice.c", os.path.join(out, "slice"))
    r = subprocess.run([os.path.join(out, "awr"), sec, out], capture_output=True, text=True, env=dict(os.environ, FVM_NO_COST="1"))
    print(r.stdout, end="")
    bad = r.returncode != 0
    for w, sl in PAIRS:
        subprocess.run([os.path.join(out, "slice"), sl, sec, os.path.join(out, "slice_" + sl + ".raw")], check=True,
                       capture_output=True)
        a, b = measure(os.path.join(out, w + ".raw")), measure(os.path.join(out, "slice_" + sl + ".raw"))
        ok = (abs(a["rms"] - b["rms"]) <= TOL["rms"] and abs(a["low"] - b["low"]) <= TOL["low"] and
              1 / TOL["cent"] <= a["cent"] / b["cent"] <= TOL["cent"] and abs(a["side"] - b["side"]) <= TOL["side"] and
              1 / TOL["ons"] <= (a["ons"] + 0.1) / (b["ons"] + 0.1) <= TOL["ons"])
        bad |= not ok
        print(f"awr-cmp: {w:13s} written: RMS {a['rms']:6.1f} dBFS low {a['low']:4.1f} % centroid {a['cent']:5.0f} Hz side "
              f"{a['side']:4.1f} % onsets {a['ons']:4.1f}/s | slice {sl:9s}: RMS {b['rms']:6.1f} low {b['low']:4.1f} % centroid "
              f"{b['cent']:5.0f} Hz side {b['side']:4.1f} % onsets {b['ons']:4.1f}/s  {'ok' if ok else 'FAIL'}")
    for f in os.listdir(out):
        if f.endswith(".raw"):
            os.remove(os.path.join(out, f))
    print("awr-cmp: " + ("FAILED" if bad else "the written songs within their references' tolerances"))
    sys.exit(1 if bad else 0)


main()
