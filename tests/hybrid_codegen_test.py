#!/usr/bin/env python3
"""Check that the firmware patch compiler rejects non-causal and duplicate routes."""
import json
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[1]
with tempfile.TemporaryDirectory(prefix="hybrid-test-") as td:
    root = Path(td)
    src = root / "firmware/src"
    src.mkdir(parents=True)
    tools = root / "tools"
    tools.mkdir()
    for name in ("hybrid_graph.c", "hybrid_graph.h", "hybrid_wave_bank.h", "fvm.c", "dsp.c"):
        shutil.copy(ROOT / "firmware/src" / name, src / name)
    for name in ("gen_hybrid.py", "hybrid_codegen.c", "gen_tables.py"):
        shutil.copy(ROOT / "tools" / name, tools / name)
    shutil.copytree(ROOT / "tools/hybrid_patches", tools / "hybrid_patches")
    path = tools / "hybrid_patches/bajo.json"
    original = json.loads(path.read_text())
    for mode, message in (("cycle", "cycle without a block delay"),
                          ("duplicate", "invalid or duplicate wire")):
        patch = json.loads(json.dumps(original))
        if mode == "cycle":
            patch["wires"].append({"src": 3, "dst": 3, "port": "A", "gain": 0.25})
        else:
            patch["wires"].append(dict(patch["wires"][0]))
        path.write_text(json.dumps(patch))
        result = subprocess.run([sys.executable, str(tools / "gen_hybrid.py"), str(root / "out.h")],
                                text=True, capture_output=True)
        assert result.returncode and message in result.stderr, (mode, result.stderr)
print("HYBRID patch validation: OK")
