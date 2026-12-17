#!/usr/bin/env python3
"""Attach a visible, immediately editable HYBRID workspace to the full emulator."""
import hashlib
import json
from pathlib import Path
import shutil
import sys

root = Path(__file__).resolve().parents[2]
out = root / "build/emu"
source = root / "tools/hybrid_web"
sys.path.insert(0, str(root / "tools"))
from gen_hybrid import KINDS, SHAPES, PORTS, Q

def once(s, marker, replacement):
    if s.count(marker) != 1:
        raise ValueError("Unexpected upstream marker: " + marker)
    return s.replace(marker, replacement, 1)

# Match gen_hybrid.py's fixed-point conversion and the factory template IDs.
manifest = json.loads((root / "tools/hybrid_patches/manifest.json").read_text())
patches, templates = [], []
for p, item in enumerate(manifest):
    src = json.loads((root / "tools/hybrid_patches" / item["file"]).read_text())
    nodes = []
    for i, n in enumerate(src["nodes"]):
        node = dict(ref=p*12+i, kind=KINDS.index(n["type"]), shape=SHAPES.index(n["shape"]),
                    macro=n["macro"], base=round(n["base"]*Q), depth=round(n["depth"]*Q),
                    transpose=n["transpose"], modDepth=round(n["modDepth"]*Q))
        nodes.append(node)
        templates.append({k: node[k] for k in ("ref", "kind", "shape")})
    wires = [dict(src=w["src"], dst=w["dst"], port=PORTS.index(w["port"]),
                  gain=round(w["gain"]*Q)) for w in src["wires"]]
    patches.append(dict(name=item["label"], out=src["out"], nodes=nodes, wires=wires))

p = out / "worklet.js"
s = p.read_text()
marker = '      else if (m.type === "enc") ex.web_enc(m.role, m.n | 0);'
s = once(s, '      ex.web_render(n);', '''      ex.web_render(n);
      if (ex.web_hybrid_tap_seq && currentTime - (this.hyTapTime || 0) >= 0.05) {
        const seq = ex.web_hybrid_tap_seq();
        if (seq && seq !== this.hyTapSeq) {
          this.hyTapSeq = seq; this.hyTapTime = currentTime;
          const size = ex.web_hybrid_tap_size(), pos = ex.web_hybrid_tap_pos();
          const raw = new Int32Array(ex.memory.buffer, ex.web_hybrid_tap_samples(), size);
          const samples = new Float32Array(size);
          for (let i = 0; i < size; i++) samples[i] = raw[(pos + i) % size] / 65536;
          this.port.postMessage({type:"hy-node-scope", samples}, [samples.buffer]);
        }
      }''')
p.write_text(once(s, marker, (source / "device_worklet.js").read_text() + marker))
p = out / "index.html"
s = p.read_text()
tag = hashlib.sha256((source / "device_routes.js").read_bytes()).hexdigest()[:12]
s = once(s, '<script type="module">',
         '<script type="module">\nimport { mountHybrid } from "./device_routes.js?v=' + tag + '";')
s = once(s, 'const send = (m) => { if (node) node.port.postMessage(m); };',
         '''const send = (m) => { if (node) node.port.postMessage(m); };
const hybridUI = mountHybrid({start: () => document.getElementById("go").click()});''')
s = once(s, '    await ac.resume();', '    await ac.resume();\n    hybridUI.attach(node.port, ac, node);')
s = once(s, '    node = null;\n    go.disabled = false;',
         '    node = null;\n    hybridUI.failed();\n    go.disabled = false;')
data = json.dumps(dict(patches=patches, templates=templates), separators=(",", ":")).replace("<", "\\u003c")
section = """
<section id="hy-editor" class="hy-editor" aria-label="Editor de ruteos HYBRID">
  <div class="hy-head">
    <div><h1>JIANT BYTE · HYBRID</h1><p>Editor de ruteos y síntesis</p></div>
    <button id="hy-start" type="button">Activar audio</button>
    <button id="hy-play" type="button" disabled>Tocar C4</button>
  </div>
  <div id="hy-selectors" class="hy-line"></div>
  <p id="hy-story"></p>
  <p id="hy-message" role="status" aria-live="polite">Podés editar las rutas ahora. Activá audio para escucharlas.</p>
  <h2>Flujo de señal</h2>
  <p>Elegí un módulo en el gráfico para ver sus parámetros y conexiones. Tocá una nota para ver la salida real.</p>
  <div class="hy-line" id="hy-legend"></div>
  <div class="hy-line" id="hy-zoom"></div>
  <div id="hy-diagram" class="hy-scroll hy-box"></div>
  <div class="hy-box"><h3 id="hy-node-title">Señal del módulo seleccionado</h3><canvas id="hy-node-scope" width="800" height="160" aria-label="Señal real del módulo seleccionado"></canvas><p class="hy-note">Señal interna de la pista seleccionada durante una nota.</p></div>
  <div class="hy-box"><h3>Osciloscopio de salida</h3><canvas id="hy-scope" width="800" height="160" aria-label="Forma de onda de la salida del dispositivo"></canvas><p id="hy-scope-caption" class="hy-note">Activá audio y tocá una nota.</p></div>
  <h2>Conexiones de audio y modulación</h2>
  <div id="hy-add-route" class="hy-box"></div>
  <div id="hy-view" class="hy-line"></div>
  <div id="hy-routes"></div>
  <div id="hy-matrix" class="hy-scroll" hidden></div>
  <h2>Controles del sonido</h2>
  <div id="hy-controls"></div>
  <h2>Módulos</h2>
  <div id="hy-modules"></div>
  <p class="hy-note">Las rutas se guardan en este navegador por patch. La matriz libre pertenece al emulador. En el FM-1 quedan los ruteos de fábrica y el ajuste de cable del firmware.</p>
  <script type="application/json" id="hy-factory">__FACTORY__</script>
</section>
<style>
.hy-editor{max-width:980px;margin:12px auto 24px;padding:clamp(12px,3vw,24px);background:#161523;color:#f1eafa;border:1px solid #7657b4;border-radius:14px;font:15px/1.45 system-ui,sans-serif;box-sizing:border-box}
.hy-editor *{box-sizing:border-box}.hy-editor h1,.hy-editor h2,.hy-editor h3{color:#f4d6ff;line-height:1.2;margin:.5em 0}.hy-editor h1{font-size:clamp(22px,5vw,34px)}.hy-editor h2{font-size:21px;margin-top:22px}
.hy-editor p{margin:.5em 0;color:#d0c5df}.hy-editor .hy-head,.hy-editor .hy-line{display:flex;align-items:center;gap:9px;flex-wrap:wrap}.hy-editor .hy-head>div{flex:1}
.hy-editor button,.hy-editor select,.hy-editor input[type=number]{background:#28243b;color:#f7efff;border:1px solid #73638c;border-radius:6px;padding:8px;font:inherit;max-width:100%}
.hy-editor button{cursor:pointer;min-height:38px}.hy-editor button:disabled{opacity:.5;cursor:default}.hy-editor #hy-start{background:#cba1ff;color:#160d24;font-weight:700}
.hy-editor button:focus-visible,.hy-editor input:focus-visible,.hy-editor select:focus-visible{outline:2px solid #ffcf83;outline-offset:2px}
.hy-editor .hy-box,.hy-editor .hy-route{border:1px solid #514562;border-radius:9px;padding:10px;margin:9px 0}
.hy-editor .hy-route{display:grid;grid-template-columns:minmax(130px,2fr) minmax(90px,1fr) auto auto;align-items:center;gap:8px}
.hy-editor .hy-route strong{overflow-wrap:anywhere}.hy-editor .hy-control{display:grid;grid-template-columns:minmax(100px,1fr) minmax(90px,2fr) auto;gap:8px;align-items:center;margin:8px 0}
.hy-editor input[type=range]{accent-color:#bd8bff;width:100%;min-width:70px}.hy-editor label{display:inline-flex;flex-direction:column;gap:3px;max-width:100%}
.hy-editor .hy-scroll{overflow:auto;max-width:100%}.hy-editor table{border-collapse:separate;border-spacing:3px;font:12px/1.2 system-ui,sans-serif}
.hy-editor th{color:#d6caeb;padding:5px;min-width:68px}.hy-editor th:first-child{position:sticky;left:0;background:#161523;z-index:1;text-align:left}
.hy-editor td button{min-width:42px;min-height:37px;padding:3px}.hy-editor td button.on,.hy-editor button.active{background:#493875;border-color:#bd8bff;color:#fff}
.hy-editor #hy-diagram{background:#100f1b;padding:6px}
.hy-editor #hy-diagram svg{display:block;max-width:none}
.hy-editor #hy-diagram.overview svg{width:100%;height:auto;min-width:0}
.hy-editor #hy-diagram.detail svg{width:auto;height:auto}
.hy-editor #hy-diagram .hy-node{cursor:pointer;outline:none}
.hy-editor #hy-diagram .hy-node:focus .hy-node-bg,.hy-editor #hy-diagram .hy-node.selected .hy-node-bg{stroke:#fff0ac;stroke-width:3}
.hy-editor #hy-scope,.hy-editor #hy-node-scope{display:block;width:100%;height:auto;background:#10121b;border-radius:7px}
.hy-editor .hy-neighbors{display:flex;flex-wrap:wrap;gap:5px;align-items:center;margin:6px 0}
.hy-editor .hy-neighbors button{font-size:13px;min-height:32px}
.hy-editor .hy-chip{font-size:12px;padding:4px 9px;border-radius:20px;border:1px solid currentColor}
.hy-editor .hy-note{font-size:12px;color:#ad9fbe}.hy-editor [hidden]{display:none!important}#hy-message{color:#ffcf83}
@media(max-width:580px){.hy-editor .hy-route{grid-template-columns:1fr 1fr}.hy-editor .hy-route strong{grid-column:1/-1}.hy-editor .hy-line label{width:100%}.hy-editor .hy-line select{width:100%}}
</style>
""".replace("__FACTORY__", data)
s = once(s, "<main>", "<main>\n" + section)
s = s.replace('href="../webapp/installer/"', 'href="../beta-hybrid/installer.html"')
p.write_text(s)
shutil.copy2(source / "device_routes.js", out / "device_routes.js")
print("Visible HYBRID routing workspace attached")
