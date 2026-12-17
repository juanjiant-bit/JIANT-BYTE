#!/usr/bin/env python3
"""Build the full BYTE emulator with HYBRID enabled, keeping upstream intact."""
import json
import os
from pathlib import Path
import subprocess
import tempfile

root = Path(__file__).resolve().parents[2]
os.chdir(root)
upstream = Path("web/emu/build.sh").read_text()
old = "-o build/emu/felucca.wasm web/emu/felucca_web.c"
new = "-o build/emu/felucca.wasm tools/hybrid_web/device_web.c"
if upstream.count(old) != 1:
    raise SystemExit("Unexpected upstream emulator build command")
env = os.environ.copy()
env["EMU_CFLAGS"] = (env.get("EMU_CFLAGS", "") + " -DFELUCCA_HYBRID=1").strip()
env["EMU_PREVIEW"] = "1"
# build.sh resolves its repository root relative to its own location.
with tempfile.NamedTemporaryFile(mode="w", suffix=".sh", prefix=".hybrid-device-",
                                 dir="web/emu", delete=False) as f:
    tmp = Path(f.name)
    f.write(upstream.replace(old, new))
try:
    subprocess.run(["sh", str(tmp)], env=env, check=True)
finally:
    tmp.unlink(missing_ok=True)

out = Path("build/emu")
def replace_once(text, old, new):
    if text.count(old) != 1:
        raise ValueError(f"Expected one occurrence of {old!r}")
    return text.replace(old, new, 1)

worklet = (out / "worklet.js").read_text()
worklet = replace_once(worklet, '      else if (m.type === "enc") ex.web_enc(m.role, m.n | 0);',
    '''      else if (m.type === "hybrid-select") {
        const ok = !!ex.web_hybrid_select(m.track >>> 0, m.patch >>> 0);
        this.port.postMessage({ type: "hybrid-reply", id: m.id, error: ok ? 0 : 1 });
      }
      else if (m.type === "enc") ex.web_enc(m.role, m.n | 0);''')
(out / "worklet.js").write_text(worklet)

meta = json.loads((out / "build.json").read_text())
meta["product"] = "JIANT BYTE HYBRID device emulator"
(out / "build.json").write_text(json.dumps(meta, indent=2) + "\n")
print("Full HYBRID device emulator ready in build/emu")
