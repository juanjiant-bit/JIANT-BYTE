#!/usr/bin/env python3
"""Attach the routing editor to the already-built full BYTE device emulator."""
import hashlib
from pathlib import Path
import shutil

root = Path(__file__).resolve().parents[2]
out = root / "build/emu"
source = root / "tools/hybrid_web"
def once(s, marker, replacement):
    if s.count(marker) != 1:
        raise ValueError("Unexpected upstream marker: " + marker)
    return s.replace(marker, replacement, 1)

p = out / "worklet.js"
s = p.read_text()
marker = '      else if (m.type === "enc") ex.web_enc(m.role, m.n | 0);'
p.write_text(once(s, marker, (source / "device_worklet.js").read_text() + marker))
p = out / "index.html"
s = p.read_text()
tag = hashlib.sha256((source / "device_routes.js").read_bytes()).hexdigest()[:12]
s = once(s, '<script type="module">', '<script type="module">\nimport { mountHybrid } from "./device_routes.js?v=' + tag + '";')
s = once(s, '    await ac.resume();', '    mountHybrid(node.port);\n    await ac.resume();')
section = """
<section id="hy-editor" class="hy-editor" aria-label="Editor de ruteos HYBRID">
  <h2>HYBRID · Matriz de ruteos</h2>
  <p>Combiná motores de síntesis y procesamiento. Una salida puede alimentar varias entradas y cada entrada puede sumar varias señales. Los retornos necesitan un módulo Z1.</p>
  <p id="hy-story">Encendé el emulador y cargá un patch HYBRID para editar su matriz.</p>
  <div id="hy-controls"></div>
  <div id="hy-route-tools"></div>
  <div id="hy-matrix" class="hy-scroll"></div>
  <div id="hy-wire-edit"></div>
  <div id="hy-node-edit"></div>
  <p id="hy-message" role="status" aria-live="polite"></p>
</section>
<style>
.hy-editor{max-width:980px;margin:18px auto;padding:16px;background:#161523;color:#f1eafa;border:1px solid #7657b4;border-radius:14px;font:15px/1.45 system-ui,sans-serif}
.hy-editor h2,.hy-editor h3{color:#f4d6ff;margin:.5em 0}.hy-editor p{margin:.5em 0;color:#c5bed8}
.hy-editor button,.hy-editor select,.hy-editor input[type=number]{background:#28243b;color:#f7efff;border:1px solid #73638c;border-radius:6px;padding:7px;font:inherit}
.hy-editor button{cursor:pointer}.hy-editor button:disabled{opacity:.45;cursor:default}
.hy-editor button:focus-visible,.hy-editor input:focus-visible,.hy-editor select:focus-visible{outline:2px solid #ffcf83;outline-offset:2px}
.hy-editor .hy-tools,.hy-editor .hy-line{display:flex;align-items:center;gap:9px;flex-wrap:wrap;margin:10px 0}
.hy-editor .hy-scroll{overflow:auto;max-width:100%;margin:12px 0}
.hy-editor table{border-collapse:separate;border-spacing:3px;font:12px/1.2 system-ui,sans-serif;min-width:100%}
.hy-editor th{font-weight:600;color:#d6caeb;padding:5px;min-width:65px}
.hy-editor th:first-child{position:sticky;left:0;background:#161523;z-index:1;text-align:left}
.hy-editor td{padding:0;text-align:center}.hy-editor td button{width:100%;min-width:42px;min-height:37px;padding:3px;background:#242135;color:#a99dbb}
.hy-editor td button.on{background:#3c3461;color:#f4d5ff;border-color:#bd8bff;font-weight:700}
.hy-editor td button.chosen{outline:2px solid #ffd48a}.hy-editor td button:disabled{background:#191725;color:#5d536b}
.hy-editor .hy-box{border:1px solid #514562;border-radius:9px;padding:10px;margin:12px 0}
.hy-editor .hy-control{display:grid;grid-template-columns:minmax(120px,1fr) minmax(90px,2fr) auto;gap:8px;align-items:center;margin:8px 0}
.hy-editor input[type=range]{accent-color:#bd8bff;width:100%}.hy-editor small{color:#c2b7d4}
#hy-message{color:#ffcf83;min-height:1.4em}
</style>
"""
s = once(s, '<script type="module">', section + '\n<script type="module">')
p.write_text(s)
shutil.copy2(source / "device_routes.js", out / "device_routes.js")
print("Routing matrix attached")
