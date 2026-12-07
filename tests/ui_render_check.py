#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Juan Ignacio Antonucci (Juan Jiant)
"""tests/ui_render.c's report against its baseline (tests/ui_render_baseline.txt): no new finding.

ui_render's layout lint, contrast and alignment checks were written for JIANT FM's screens; BYTE's draw thousands of
findings they were never fixed for (FM's free texts, the retired engines' pages kept as aliases, the LARGE sweep). The
baseline records them, counted per screen (every palette together) and kind, with the report's totals; a run fails
when a screen gains a finding of a kind, a new kind appears, or a total grows. Findings fixed are reported; record the
better state with --update.

  python3 tests/ui_render_check.py REPORT             check (tests/run_byte_tests.sh)
  python3 tests/ui_render_check.py REPORT --update    write the baseline from REPORT
"""
import collections
import re
import sys
from pathlib import Path

BASE = Path(__file__).resolve().parent / "ui_render_baseline.txt"
HEADER = ("# tests/ui_render.c's findings at BYTE (tests/ui_render_check.py --update): per screen and kind, every palette\n"
          "# counted together; then the report's totals. A check fails on more, never on fewer.\n")


def screen(name):
    return name.split("/", 1)[1] if "/" in name else name


def parse(text):
    c = collections.Counter()
    for line in text.splitlines():
        m = re.match(r"LINT (\S+)\s+(.*?)\s+'", line)
        if m:
            c[f"LINT {screen(m[1])} {m[2]}"] += 1
            continue
        m = re.match(r"free\s+(\S+)\s+ellipsised", line)
        if m:
            c[f"free {screen(m[1])}"] += 1
            continue
        m = re.match(r"FIND (\S+)\s+(.*)", line)
        if m:
            c[f"FIND {screen(m[1])} {re.sub(r'[0-9]+', '#', m[2])[:48]}"] += 1
            continue
        m = re.match(r"(\S+): ink ", line)
        if m:
            c[f"ink {screen(m[1])}"] += 1
            continue
        if line.startswith("ROLL "):
            c["ROLL"] += 1
    m = re.search(r"^(\d+) lint findings, (\d+) inks on their own colour, (\d+) ellipsised free texts, (\d+) inks under", text,
                  re.M)
    if not m:
        sys.exit("ui_render_check: the report has no totals (ui_render did not finish?)")
    for k, v in zip(("lint findings", "inks on their own colour", "ellipsised free texts", "inks under contrast"), m.groups()):
        c[f"TOTAL {k}"] = int(v)
    m = re.search(r"alignment: \d+ measurements of \d+ places, (\d+) off", text)
    c["TOTAL alignment off"] = int(m[1]) if m else 0
    return c


def load(path):
    c = collections.Counter()
    for line in path.read_text().splitlines():
        if line and not line.startswith("#"):
            n, k = line.split(" ", 1)
            c[k] = int(n)
    return c


def main():
    if len(sys.argv) < 2:
        sys.exit(__doc__)
    now = parse(Path(sys.argv[1]).read_text(errors="replace"))
    if "--update" in sys.argv[2:]:
        BASE.write_text(HEADER + "".join(f"{v} {k}\n" for k, v in sorted(now.items())))
        print(f"ui_render_check: {len(now)} rows in {BASE.name}")
        return 0
    base = load(BASE)
    worse = [(k, base.get(k, 0), v) for k, v in sorted(now.items()) if v > base.get(k, 0)]
    better = [(k, v, now.get(k, 0)) for k, v in sorted(base.items()) if now.get(k, 0) < v]
    for k, a, b in worse:
        print(f"ui_render_check: MORE {k}: {a} -> {b}")
    if better:
        print(f"ui_render_check: {len(better)} rows fewer than the baseline (python3 tests/ui_render_check.py REPORT --update"
              " records them)")
    if worse:
        print("ui_render_check: new UI findings (the report: build/byte-check/ui_render_out/report.txt)")
        return 1
    print(f"ui_render_check: no finding beyond the baseline ({now['TOTAL lint findings']} lint findings, "
          f"{now['TOTAL alignment off']} alignments off)")
    return 0


if __name__ == "__main__":
    sys.exit(main())
