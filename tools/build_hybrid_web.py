#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Build self-contained HYBRID lab and beta installer from BYTE's C and package."""
import argparse
import base64
import hashlib
import json
import os
from pathlib import Path
import re
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[1]
SRC = ROOT / "firmware/src"
WEB = ROOT / "tools/hybrid_web"

def write_support(tmp):
    subprocess.run([sys.executable, str(ROOT / "tools/gen_tables.py"), str(tmp / "felucca_tables.h")], check=True)
    dsp = (SRC / "dsp.c").read_text()
    def section(a, b):
        return dsp[dsp.index(a):dsp.index(b, dsp.index(a))]
    helpers = (section("static inline int32_t clamp(", "/* sine,")
               + section("static inline int32_t sine_i(", "#define osc_sine")
               + section("static inline int32_t softclip(", "/* xorshift32 */")
               + section("typedef struct { int32_t a1, a2, a3; } tsvf_t;", "/* amplitude ramp"))
    (tmp / "dsp_helpers.h").write_text(helpers)
    # Keep the firmware's compiler and DSP intact. Only adapt the immutable
    # flash graph lookup to the compiler's dense, editable graph representation.
    graph = (SRC / "hybrid_graph.c").read_text()
    old = "#ifndef HY_CODEGEN\nstatic void hy_voice_reset"
    if graph.count(old) != 1:
        raise RuntimeError("HYBRID source changed: update web adapter")
    graph = graph.replace(old, "#if 1\nstatic void hy_voice_reset")
    start = graph.index("#if 1\nstatic void hy_voice_reset")
    prefix, render = graph[:start], graph[start:]
    for a, b in [
        ("const hy_run_bus_t *bus", "const hy_bus_t *bus"),
        ("g->links[bus->start + k]", "bus->wire[k]"),
        ("g->links[bus->start]", "bus->wire[0]"),
        ("g->node", "g->patch.node"), ("g->wire", "g->patch.wire")
    ]:
        if a not in render:
            raise RuntimeError("HYBRID source changed: " + a)
        render = render.replace(a, b)
    (tmp / "hybrid_web_graph.c").write_text(prefix + render)

def compile_engine(tmp, native=False):
    write_support(tmp)
    common = ["-O2", "-std=gnu99", "-w", "-I"+str(tmp), "-I"+str(SRC), str(WEB / "bridge.c")]
    if native:
        subprocess.run([os.getenv("CC", "cc"), *common, "-shared", "-fPIC", "-o", str(tmp / "hybrid.so")], check=True)
        return
    exports = ["_hy_web_begin", "_hy_web_node", "_hy_web_wire", "_hy_web_compile", "_hy_web_render", "_hy_web_sample"]
    subprocess.run(["emcc", *common, "--no-entry", "-sMODULARIZE=1", "-sEXPORT_NAME=createHybrid",
                    "-sSINGLE_FILE=1", "-sENVIRONMENT=web,node", "-sALLOW_MEMORY_GROWTH=0",
                    "-sINITIAL_MEMORY=33554432", "-sEXPORTED_FUNCTIONS="+json.dumps(exports),
                    "-o", str(tmp / "hybrid.js")], check=True)

def verify(tmp):
    ref = tmp / "reference"
    subprocess.run([os.getenv("CC", "cc"), "-O2", "-std=gnu99", "-w", "-I"+str(tmp),
                    "-I"+str(SRC), str(WEB / "reference.c"), "-o", str(ref)], check=True)
    with (tmp / "reference.raw").open("wb") as f:
        subprocess.run([str(ref)], stdout=f, check=True)
    manifest = json.loads((ROOT / "tools/hybrid_patches/manifest.json").read_text())
    patches = [json.loads((ROOT / "tools/hybrid_patches" / m["file"]).read_text()) for m in manifest]
    (tmp / "patches.json").write_text(json.dumps(patches))
    subprocess.run(["node", str(WEB / "check.js"), str(tmp / "hybrid.js"),
                    str(tmp / "patches.json"), str(tmp / "reference.raw")], check=True)

def inline(s):
    return s.replace("</script", "<\\/script")

def make_lab(tmp, dest):
    manifest = json.loads((ROOT / "tools/hybrid_patches/manifest.json").read_text())
    patches = []
    for m in manifest:
        p = json.loads((ROOT / "tools/hybrid_patches" / m["file"]).read_text())
        p["name"] = m["label"]
        patches.append(p)
    html = (WEB / "template.html").read_text()
    html = html.replace("</main>", '<section class="panel"><h2>FM-1 · Beta</h2><p class="help"><a href="installer.html">Abrir instalador beta</a> · <a href="JIANT-BYTE-HYBRID-preview.fwsc" download>Descargar firmware</a></p></section></main>')
    html = html.replace("Este editor usa una aproximación de audio en el navegador. El paquete de código incluye un renderizador C que ejecuta el FVM original de BYTE.",
                        "El audio usa el DSP C de BYTE compilado a WebAssembly. Las rutas nuevas deben recompilarse para incorporarlas al firmware.")
    html = html.replace("<script>/*__APP__*/</script>",
        "<script>/*__WASM__*/</script>\n<script>createHybrid().then(Module=>{\n/*__BRIDGE__*/\n/*__APP__*/\n}).catch(e=>{document.getElementById('status').textContent='No se pudo iniciar el DSP: '+e.message;});</script>")
    html = html.replace("const D=HybridDSP, $=id=>document.getElementById(id);", "const D=HybridDSP, $=id=>document.getElementById(id);")
    app = (WEB / "app.js").read_text().replace("context=new AC();", "context=new AC({sampleRate:44100});")
    for marker, value in {
        "/*__DSP__*/": (WEB / "dsp.js").read_text(),
        "/*__PRESETS__*/": json.dumps(patches, ensure_ascii=False, separators=(",", ":")),
        "/*__WASM__*/": (tmp / "hybrid.js").read_text(),
        "/*__BRIDGE__*/": (WEB / "bridge.js").read_text(),
        "/*__APP__*/": app,
    }.items():
        if html.count(marker) != 1: raise RuntimeError("Invalid marker " + marker)
        html = html.replace(marker, inline(value))
    dest.mkdir(parents=True, exist_ok=True)
    (dest / "index.html").write_text(html)

def make_installer(pkg, dest, modules):
    raw = pkg.read_bytes()
    if len(raw) < 960: raise ValueError("Invalid FM-1 package")
    product = "".join(chr((raw[i*48+47]-i-1) & 255) for i in range(20) if raw[i*48+47] != 0x7d)
    if not re.fullmatch(r"FM-1_9[0-9]{2}", product): raise ValueError("Unexpected firmware identity")
    lib = []
    for name in ("fm1ota.js", "fm1pkg.js", "fm1backup.js"):
        lib.append(re.sub(r"(?m)^export ", "", (modules / name).read_text()))
    html = (WEB / "installer.html").read_text()
    for marker, value in {
        "/*__LIB__*/": "\n".join(lib),
        "/*__PACKAGE__*/": base64.b64encode(raw).decode(),
        "/*__SHA__*/": hashlib.sha256(raw).hexdigest(),
        "/*__PRODUCT__*/": product,
    }.items():
        if html.count(marker) != 1: raise RuntimeError("Invalid marker " + marker)
        html = html.replace(marker, inline(value))
    dest.mkdir(parents=True, exist_ok=True)
    (dest / "installer.html").write_text(html)

def main():
    a = argparse.ArgumentParser()
    a.add_argument("--out", type=Path, default=ROOT / "build/hybrid-web")
    a.add_argument("--package", type=Path)
    a.add_argument("--modules", type=Path, default=ROOT / "web")
    a.add_argument("--verify", action="store_true", help="compare WASM to firmware DSP using Node")
    a.add_argument("--native", action="store_true", help="compile a desktop shared library for testing")
    args = a.parse_args()
    if not args.native and not args.package: a.error("--package is required")
    with tempfile.TemporaryDirectory(prefix="jiant-hy-web-") as name:
        tmp = Path(name)
        compile_engine(tmp, args.native)
        if args.native:
            args.out.mkdir(parents=True, exist_ok=True)
            (args.out / "hybrid.so").write_bytes((tmp / "hybrid.so").read_bytes())
        else:
            if args.verify: verify(tmp)
            make_lab(tmp, args.out)
            make_installer(args.package, args.out, args.modules)
            (args.out / "JIANT-BYTE-HYBRID-preview.fwsc").write_bytes(args.package.read_bytes())

if __name__ == "__main__":
    main()
