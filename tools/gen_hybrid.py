#!/usr/bin/env python3
"""Compile tools/hybrid_patches/*.json into immutable firmware FVM graphs.

Requires a host C compiler (CC, default cc). The target never compiles patches.
"""
import json
import math
import os
import re
from pathlib import Path
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[1]
SRC = ROOT / "firmware/src"
KINDS = "OSC PM MIX RING LP HP SAT GAIN Z1 SVF NOISE LFO BODY".split()
SHAPES = "SINE FM2 ODD SAWSQ FOLD OSCRING FMR TRISY DRIVE PULSE STEP BITS FORMT WNOISE SINTR SATUR".split()
PORTS = ["A", "B", "MOD"]
Q = 65536

def integer(x, lo, hi):
    if type(x) is not int or not lo <= x <= hi:
        raise ValueError(f"invalid integer {x}")
    return x

def fixed(x, lo, hi):
    if type(x) not in (int, float) or not math.isfinite(x) or not lo <= x <= hi:
        raise ValueError(f"invalid fixed value {x}")
    return round(x * Q)

def patch_initializer(path):
    p = json.loads(path.read_text())
    if p.get("version") != 2:
        raise ValueError(f"{path}: version 2 required")
    nodes, wires = p["nodes"], p["wires"]
    integer(len(nodes), 1, 12)
    integer(len(wires), 0, 48)
    out = integer(p["out"], 0, len(nodes) - 1)
    ns = []
    for n in nodes:
        ns.append("{%d,-1,-1,%d,%d,%d,%d,%d,-1,%d}" % (
            KINDS.index(n["type"]), SHAPES.index(n["shape"]),
            integer(n["macro"], -1, 3), fixed(n["base"], 0, 1),
            fixed(n["depth"], -1, 1), integer(n["transpose"], -24, 24),
            fixed(n["modDepth"], -1, 1)))
    ws = []
    for w in wires:
        ws.append("{%d,%d,%d,%d}" % (
            integer(w["src"], 0, len(nodes)-1), integer(w["dst"], 0, len(nodes)-1),
            PORTS.index(w["port"]), fixed(w["gain"], -1, 1)))
    return ("{.count=%d,.out=%d,.node={%s},.routing=1,.wire_count=%d,.wire={%s}}"
            % (len(nodes), out, ",".join(ns), len(wires), ",".join(ws)))

def main():
    target = Path(sys.argv[1]) if len(sys.argv) > 1 else SRC / "hybrid_factory.h"
    directory = ROOT / "tools/hybrid_patches"
    manifest = json.loads((directory / "manifest.json").read_text())
    integer(len(manifest), 1, 128)
    labels, tags, envelopes, patches = [], [], [], []
    for entry in manifest:
        name, label, tag = entry["file"], entry["label"], entry["tag"]
        if not re.fullmatch(r"[a-z0-9_-]+\.json", name) or name == "manifest.json":
            raise ValueError("invalid patch filename")
        if not re.fullmatch(r"[A-Z0-9 ]{1,8}", label) or label in labels:
            raise ValueError("invalid or duplicate patch label")
        if tag not in "BASS LEAD PAD KEYS PLUCK BELL VOX DRUM FX".split():
            raise ValueError("invalid preset tag")
        env = entry["env"]
        if len(env) != 4: raise ValueError("four envelope values required")
        for value in env: integer(value, 0, 127)
        labels.append(label); tags.append(tag); envelopes.append(env)
        patches.append(patch_initializer(directory / name))
    with tempfile.TemporaryDirectory(prefix="jiant-hybrid-") as tmp:
        tmp = Path(tmp)
        subprocess.run([sys.executable, str(ROOT / "tools/gen_tables.py"), str(tmp / "felucca_tables.h")], check=True)
        dsp = (SRC / "dsp.c").read_text()
        def section(a, b):
            return dsp[dsp.index(a):dsp.index(b, dsp.index(a))]
        helpers = (section("static inline int32_t clamp(", "/* sine,")
                   + section("static inline int32_t sine_i(", "#define osc_sine")
                   + section("static inline int32_t softclip(", "/* xorshift32 */")
                   + section("typedef struct { int32_t a1, a2, a3; } tsvf_t;", "/* amplitude ramp"))
        (tmp / "dsp_helpers.h").write_text(helpers)
        (tmp / "hy_input.h").write_text(
            "static const char *const labels[]={" + ",".join('"%s"' % n for n in labels) + "};\n"
            + "static const char *const tags[]={" + ",".join('"%s"' % n for n in tags) + "};\n"
            + "static const unsigned envs[][4]={" + ",".join("{" + ",".join(map(str, e)) + "}" for e in envelopes) + "};\n"
            + "static const hy_patch_t inputs[]={" + ",\n".join(patches) + "};\n")
        exe = tmp / "hy_codegen"
        subprocess.run([os.environ.get("CC", "cc"), "-std=gnu99", "-O2",
                        "-I" + str(tmp), "-I" + str(SRC),
                        str(ROOT / "tools/hybrid_codegen.c"), "-o", str(exe)], check=True)
        generated = subprocess.check_output([str(exe)])
        limits = subprocess.check_output([str(exe), "--limits"])
        target.write_bytes(generated)
        target.with_name("hybrid_limits.h").write_bytes(limits)

if __name__ == "__main__":
    main()
