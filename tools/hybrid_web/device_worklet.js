      else if (m.type === "hybrid-read") {
        const get = (s, i, f) => ex.web_hybrid_read(m.patch >>> 0, s, i, f);
        const count = get(0, 0, 0), wires = get(0, 0, 2);
        if (count < 1 || count > 12 || wires < 0 || wires > 48) {
          this.port.postMessage({ type: "hybrid-reply", id: m.id, error: "Patch inválido" });
        } else {
          const nodes = Array.from({length: count}, (_, i) => ({
            ref: get(1,i,0), kind: get(1,i,1), shape: get(1,i,2), macro: get(1,i,3),
            base: get(1,i,4), depth: get(1,i,5), transpose: get(1,i,6), modDepth: get(1,i,7)
          }));
          const links = Array.from({length: wires}, (_, i) => ({
            src: get(2,i,0), dst: get(2,i,1), port: get(2,i,2), gain: get(2,i,3)
          }));
          const templates = [];
          for (let i = 0; i < 72; i++) {
            const kind = get(3,i,0);
            if (kind >= 0) templates.push({ref:i, kind, shape:get(3,i,1)});
          }
          const values = Array.from({length:4}, (_, i) => ex.web_hybrid_value(m.track >>> 0, i, -1));
          this.port.postMessage({type:"hybrid-reply", id:m.id,
            data:{count, out:get(0,0,1), revision:get(0,0,3), nodes, wires:links, templates, values}});
        }
      }
      else if (m.type === "hybrid-write") {
        const g = m.graph;
        let err = ex.web_hybrid_begin(g.nodes.length, g.out, g.wires.length);
        for (let i = 0; !err && i < g.nodes.length; i++) {
          const n = g.nodes[i];
          err = ex.web_hybrid_node(i, n.ref, n.base, n.depth, n.transpose, n.modDepth, n.macro);
        }
        for (let i = 0; !err && i < g.wires.length; i++) {
          const w = g.wires[i];
          err = ex.web_hybrid_wire(i, w.src, w.dst, w.port, w.gain);
        }
        if (!err) err = ex.web_hybrid_commit(m.patch >>> 0);
        this.port.postMessage({type:"hybrid-reply", id:m.id, error:err});
      }
      else if (m.type === "hybrid-reset") {
        const ok = ex.web_hybrid_reset(m.patch >>> 0);
        this.port.postMessage({type:"hybrid-reply", id:m.id, error:ok ? 0 : 1});
      }
      else if (m.type === "hybrid-tap") {
        ex.web_hybrid_tap(m.track >>> 0, m.patch >>> 0, m.node >>> 0);
        this.hyTapSeq = 0;
      }
      else if (m.type === "hybrid-value") {
        ex.web_hybrid_value(m.track >>> 0, m.slot >>> 0, m.value | 0);
      }
