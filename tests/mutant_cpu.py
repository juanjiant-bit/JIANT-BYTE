#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Juan Ignacio Antonucci (Juan Jiant)
"""(MUTANT) tests/mutant_cpu.c's sections under callgrind: instructions per sample (x86-64, exact counts).
   python3 tests/mutant_cpu.py build/mutant_cpu"""
import glob, os, re, subprocess, sys, tempfile
SAMPLES = 256 * 64
out = tempfile.mkdtemp(prefix="mt_cpu_")
pre = os.path.join(out, "cg.out")
r = subprocess.run(["valgrind", "--tool=callgrind", "--collect-atstart=yes", "--instr-atstart=no",
                    f"--callgrind-out-file={pre}", sys.argv[1]], stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True)
if r.returncode:
    print(r.stdout[-2000:], r.stderr[-2000:]); sys.exit(1)
now = {}
for f in glob.glob(pre + "*"):
    t = open(f, errors="replace").read()
    m = re.search(r"^desc: Trigger: Client Request: (\S+)", t, re.M)
    s = re.search(r"^(?:totals|summary): (\d+)", t, re.M)
    if m and s:
        now[m.group(1)] = int(s.group(1)) / SAMPLES
idle = now.get("mt/idle", 0)
for k in ["mt/idle", "mt/WAVE.8", "mt/MUTANT.8", "mt/MUTANT.1", "mt/MUTANT.1hi", "mt/MUTANT.OG1", "mt/MUTANT.OG8"]:
    if k in now:
        v = now[k]
        nv = 8 if k.endswith("8") else 1 if k != "mt/idle" else 0
        per = f"  ({(v - idle) / nv:6.0f} a voice over idle)" if nv else ""
        print(f"mutant_cpu: {k:16s} {v:8.0f} instructions / sample{per}")
