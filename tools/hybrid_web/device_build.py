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
        this.port.postMessage({ type: "hybrid-selected", ok });
      }
      else if (m.type === "enc") ex.web_enc(m.role, m.n | 0);''')
(out / "worklet.js").write_text(worklet)

page = (out / "index.html").read_text()
panel = '''<section aria-label="HYBRID beta" style="max-width:780px;margin:12px auto;padding:12px;border:1px solid #7657b4;border-radius:10px;display:flex;gap:10px;align-items:center;flex-wrap:wrap">
  <strong>JIANT BYTE · HYBRID</strong>
  <label>Part <select id="hy-part"><option value="1">2</option><option value="2" selected>3</option><option value="3">4</option></select></label>
  <label>Patch <select id="hy-patch"><option value="0">BAJO</option><option value="1">VIDRIO</option><option value="2">CUERPO</option><option value="3">RETORNO</option><option value="4">RAMAS</option><option value="5">RUIDO</option></select></label>
  <button id="hy-load" type="button" disabled>Load HYBRID</button>
  <span id="hy-status" role="status">Switch on the emulator first.</span>
</section>'''
page = replace_once(page, '<div class="emubar" id="emubar"></div>',
                    '<div class="emubar" id="emubar"></div>\n' + panel)
page = replace_once(page, '        if (m.type === "ready") res();\n        else if (m.type === "error") rej(new Error(m.message));',
    '''        if (m.type === "ready") { document.getElementById("hy-load").disabled = false; res(); }
        else if (m.type === "hybrid-selected") {
          document.getElementById("hy-status").textContent = m.ok ? "HYBRID loaded. Play the keyboard." : "Could not load this patch.";
        }
        else if (m.type === "error") rej(new Error(m.message));''')
page = replace_once(page, 'document.getElementById("go").addEventListener("click", switchOn);',
    '''document.getElementById("go").addEventListener("click", switchOn);
document.getElementById("hy-load").addEventListener("click", () => {
  if (!node) return;
  const track = +document.getElementById("hy-part").value;
  const patch = +document.getElementById("hy-patch").value;
  document.getElementById("hy-status").textContent = "Loading…";
  send({ type: "hybrid-select", track, patch });
});''')
page = replace_once(page, '    node = null;\n', '''    node = null;
    document.getElementById("hy-load").disabled = true;
    document.getElementById("hy-status").textContent = "Switch on the emulator first.";
''')
page = page.replace('href="../webapp/installer/"', 'href="../beta-hybrid/installer.html"')
(out / "index.html").write_text(page)
meta = json.loads((out / "build.json").read_text())
meta["product"] = "JIANT BYTE HYBRID device emulator"
(out / "build.json").write_text(json.dumps(meta, indent=2) + "\n")
print("Full HYBRID device emulator ready in build/emu")
