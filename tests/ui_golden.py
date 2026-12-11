#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Juan Ignacio Antonucci (Juan Jiant)
"""The golden screens (tests/ui_golden.c): BYTE's screens from the firmware's drawing code, pixel for pixel, against
the hashes in tests/ui_golden.txt.

  python3 tests/ui_golden.py                 check (run by tests/run_byte_tests.sh): every screen's hash as recorded;
                                             on a difference, OUT/diff/<screen>.png: the golden, now, and the pixels
                                             that changed (red), the golden drawn by the code of the commit that last
                                             recorded tests/ui_golden.txt
  python3 tests/ui_golden.py --update        record the screens as they are now (a change to the look meant: look at
                                             the diff images first, then commit tests/ui_golden.txt with the change)
  python3 tests/ui_golden.py --png DIR [screen ..]
                                             the screens as PNGs (240 x 240 and 2x), and DIR/sheet.png, all of them
  python3 tests/ui_golden.py --list          the screens' names

OUT is build/ui-golden (--out to change it). Needs build/gen (tools/build.py generate(); run_byte_tests.sh makes it)
and, for the images, Pillow. Only the hashes are kept in the tree; the images are drawn again when wanted.
"""
import argparse
import os
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
GOLDEN = ROOT / "tests" / "ui_golden.txt"
CFLAGS = ["-std=gnu99", "-O1", "-w"]
HEADER = """# The golden screens of tests/ui_golden.c: a screen's name and the FNV-1a 64 hash of its 240 x 240 RGB565 pixels.
# Written by `python3 tests/ui_golden.py --update`; checked by tests/run_byte_tests.sh (tests/ui_golden.py).
"""


def build(root, out):
    """the harness of the tree at root, built into out/ui_golden"""
    out.mkdir(parents=True, exist_ok=True)
    exe = out / "ui_golden"
    # (the version fixed: a version bump changes no golden screen)
    cmd = [os.environ.get("CC", "cc"), *CFLAGS, *os.environ.get("UI_GOLDEN_CFLAGS", "").split(), '-DFELUCCA_VERSION="BYTE v0.0.0"', f"-I{root}/build/gen",
           f"-I{root}/firmware/src", f"-I{root}/tests", "-o", str(exe), str(root / "tests/ui_golden.c"), "-lm"]
    env = dict(os.environ, SOURCE_DATE_EPOCH="1767225600")   # (ABOUT draws __DATE__: the golden's fixed, Jan 1 2026)
    r = subprocess.run(cmd, capture_output=True, text=True, env=env)
    if r.returncode:
        sys.exit(f"ui_golden: the harness did not build\n{r.stderr[-4000:]}")
    return exe


def run(exe, *args):
    r = subprocess.run([str(exe), *args], capture_output=True, text=True)
    if r.returncode:
        sys.exit(f"ui_golden: the harness failed ({r.returncode})\n{r.stderr[-4000:]}")
    return r.stdout


def hashes(text):
    d = {}
    for line in text.splitlines():
        line = line.strip()
        if line and not line.startswith("#"):
            name, h = line.split()
            d[name] = h
    return d


def ppm_to_png(ppm_dir, png_dir, names, scale2=True):
    from PIL import Image
    png_dir.mkdir(parents=True, exist_ok=True)
    imgs = []
    for n in names:
        im = Image.open(ppm_dir / f"{n}.ppm").convert("RGB")
        im.save(png_dir / f"{n}.png")
        if scale2:
            (png_dir / "2x").mkdir(exist_ok=True)
            im.resize((480, 480), Image.NEAREST).save(png_dir / "2x" / f"{n}.png")
        imgs.append((n, im))
    return imgs


def sheet(imgs, path, cols=8):
    from PIL import Image, ImageDraw
    w, h, lh = 240, 240, 14
    rows = (len(imgs) + cols - 1) // cols
    s = Image.new("RGB", (cols * (w + 8) + 8, rows * (h + lh + 8) + 8), (60, 60, 60))
    d = ImageDraw.Draw(s)
    for i, (n, im) in enumerate(imgs):
        x, y = 8 + (i % cols) * (w + 8), 8 + (i // cols) * (h + lh + 8)
        s.paste(im, (x, y))
        d.text((x, y + h + 2), n, fill=(230, 230, 230))
    s.save(path)


def reference_tree(tmp):
    """the tree of the commit that last recorded tests/ui_golden.txt, unpacked in tmp (its build/gen generated)"""
    rev = subprocess.run(["git", "-C", str(ROOT), "log", "-1", "--format=%H", "--", "tests/ui_golden.txt"],
                         capture_output=True, text=True).stdout.strip()
    if not rev:
        return None, None
    ref = tmp / "ref"
    ref.mkdir()
    a = subprocess.Popen(["git", "-C", str(ROOT), "archive", rev, "--", ".", ":(exclude)docs", ":(exclude)android"],
                         stdout=subprocess.PIPE)   # (the generators read assets/ and web/ too)
    subprocess.run(["tar", "-x", "-C", str(ref)], stdin=a.stdout, check=True)
    a.wait()
    r = subprocess.run([sys.executable, "-c", "import tools.build as b; b.generate()"], cwd=ref, capture_output=True,
                       text=True)
    if r.returncode:
        print(f"ui_golden: the reference tree ({rev[:8]}) did not generate: {r.stderr[-1000:]}")
        return None, None
    return ref, rev


def diff_images(cur_exe, out, bad, golden):
    """OUT/diff/<screen>.png: the golden screen (drawn by the reference commit's code), now, and the pixels changed"""
    try:
        from PIL import Image, ImageChops
    except ImportError:
        print("ui_golden: no Pillow, no diff images")
        return
    ddir = out / "diff"
    shutil.rmtree(ddir, ignore_errors=True)
    ddir.mkdir(parents=True)
    now = ddir / "ppm_now"
    now.mkdir()
    run(cur_exe, "-p", str(now), *bad)
    with tempfile.TemporaryDirectory(dir=out) as t:
        tmp = Path(t)
        ref, rev = reference_tree(tmp)
        was = tmp / "ppm_was"
        was.mkdir()
        if ref:
            ref_exe = build(ref, tmp / "bin")
            ref_names = set(hashes(run(ref_exe)))
            names = [n for n in bad if n in ref_names]
            if names:
                got = hashes(run(ref_exe, "-p", str(was), *names))
                stale = [n for n in names if got.get(n) != golden.get(n)]
                if stale:
                    print(f"ui_golden: note: {rev[:8]}'s code does not draw the golden of {', '.join(stale[:6])}"
                          " (tests/ui_golden.txt edited after it?)")
        for n in bad:
            b = Image.open(now / f"{n}.ppm").convert("RGB")
            wp = was / f"{n}.ppm"
            a = Image.open(wp).convert("RGB") if wp.exists() else Image.new("RGB", b.size, (0, 0, 0))
            m = ImageChops.difference(a, b).convert("L").point(lambda v: 255 if v else 0)
            red = Image.composite(Image.new("RGB", b.size, (255, 0, 0)), b.point(lambda v: v // 3), m)
            s = Image.new("RGB", (3 * 240 + 16, 240), (60, 60, 60))
            for i, im in enumerate((a, b, red)):
                s.paste(im, (i * 248, 0))
            s.resize((s.width * 2, s.height * 2), Image.NEAREST).save(ddir / f"{n}.png")
            print(f"  {ddir / (n + '.png')}  (golden | now | changed: {m.histogram()[255]} px)")
    shutil.rmtree(now, ignore_errors=True)


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--update", action="store_true", help="record the screens as they are now in tests/ui_golden.txt")
    ap.add_argument("--png", metavar="DIR", help="draw the screens as PNGs in DIR (all, or the screens named)")
    ap.add_argument("--list", action="store_true", help="the screens' names")
    ap.add_argument("--out", default=str(ROOT / "build/ui-golden"))
    ap.add_argument("screens", nargs="*")
    a = ap.parse_args()
    out = Path(a.out)
    exe = build(ROOT, out)
    if a.list:
        print(run(exe, "-l"), end="")
        return 0
    if a.png:
        d = Path(a.png)
        with tempfile.TemporaryDirectory(dir=out) as t:
            run(exe, "-p", t, *a.screens)
            names = sorted(p.stem for p in Path(t).glob("*.ppm"))
            order = [n for n in run(exe, "-l").split() if n in names]
            imgs = ppm_to_png(Path(t), d, order)
        sheet(imgs, d / "sheet.png")
        print(f"ui_golden: {len(imgs)} screens in {d} (sheet.png, 2x/)")
        return 0
    cur = run(exe)
    now = hashes(cur)
    if a.update:
        GOLDEN.write_text(HEADER + cur)
        print(f"ui_golden: {len(now)} screens recorded in {GOLDEN.relative_to(ROOT)}")
        return 0
    if not GOLDEN.exists():
        sys.exit("ui_golden: no tests/ui_golden.txt (python3 tests/ui_golden.py --update)")
    golden = hashes(GOLDEN.read_text())
    gone = [n for n in golden if n not in now]
    new = [n for n in now if n not in golden]
    bad = [n for n in now if n in golden and now[n] != golden[n]]
    if not (gone or new or bad):
        print(f"ui_golden: {len(now)} screens as recorded")
        return 0
    for n in gone:
        print(f"ui_golden: screen gone: {n}")
    for n in new:
        print(f"ui_golden: new screen (not recorded): {n}")
    for n in bad:
        print(f"ui_golden: DIFFERENT: {n}")
    if bad:
        diff_images(exe, out, bad, golden)
    print(f"ui_golden: {len(bad)} screens differ, {len(new)} new, {len(gone)} gone, of {len(golden)}. A change meant:"
          " python3 tests/ui_golden.py --update (and commit tests/ui_golden.txt)")
    return 1


if __name__ == "__main__":
    sys.exit(main())
