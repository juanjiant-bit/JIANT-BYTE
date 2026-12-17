/* SPDX-License-Identifier: GPL-3.0-only
 * Editable graph for the full browser device. The audio renderer and its FVM
 * programs are the same ones as the firmware. Device builds keep flash graphs.
 */
typedef struct {
    hy_graph_t g;
    hy_node_t nodes[HY_NODES];
    hy_wire_t wires[HY_WIRES];
    hy_run_bus_t buses[HY_NODES][HY_PORTS];
    uint8_t links[HY_WIRES], refs[HY_NODES];
    fvm_prog_t programs[HY_NODES];
} hy_edit_graph_t;
static hy_edit_graph_t hy_edits[HY_FACTORY_COUNT], hy_stage;
static uint32_t hy_revisions[HY_FACTORY_COUNT];
static void hy_bind(hy_edit_graph_t *s)
{
    s->g.node = s->nodes; s->g.wire = s->wires; s->g.bus = s->buses;
    s->g.links = s->links; s->g.program = s->programs;
}
static const hy_graph_t *hy_current(uint32_t p)
{
    return hy_edits[p].g.valid ? &hy_edits[p].g : hy_factory[p];
}
static const hy_node_t *hy_template(uint32_t ref)
{
    uint32_t p = ref / HY_NODES, n = ref % HY_NODES;
    return p < HY_FACTORY_COUNT && n < hy_factory[p]->count ? &hy_factory[p]->node[n] : 0;
}
static int hy_edit_begin(uint32_t count, uint32_t out, uint32_t wires)
{
    uint32_t i;
    if (!count || count > HY_NODES || out >= count || wires > HY_WIRES) return HY_BAD_SIZE;
    memset(&hy_stage, 0, sizeof hy_stage);
    hy_stage.g.count = count; hy_stage.g.out = out; hy_stage.g.wire_count = wires;
    for (i = 0; i < HY_NODES; ++i) hy_stage.refs[i] = 255;
    for (i = 0; i < HY_WIRES; ++i) hy_stage.wires[i].src = -1;
    return HY_OK;
}
static int hy_edit_node(uint32_t i, uint32_t ref, int32_t base, int32_t depth,
                        int32_t transpose, int32_t mod_depth, int32_t macro)
{
    const hy_node_t *n = hy_template(ref);
    if (i >= hy_stage.g.count || !n || base < 0 || base > HY_ONE ||
        depth < -HY_ONE || depth > HY_ONE || mod_depth < -HY_ONE || mod_depth > HY_ONE ||
        transpose < -24 || transpose > 24 || macro < -1 || macro >= HY_MACROS) return HY_BAD_NODE;
    hy_stage.nodes[i] = *n;
    hy_stage.nodes[i].base = base; hy_stage.nodes[i].depth = depth;
    hy_stage.nodes[i].transpose = transpose; hy_stage.nodes[i].mod_depth = mod_depth;
    hy_stage.nodes[i].macro = macro;
    hy_stage.refs[i] = ref;
    hy_stage.programs[i] = hy_factory[ref / HY_NODES]->program[ref % HY_NODES];
    return HY_OK;
}
static int hy_edit_wire(uint32_t i, int32_t src, int32_t dst, int32_t port, int32_t gain)
{
    if (i >= hy_stage.g.wire_count || src < 0 || dst < 0 ||
        src >= hy_stage.g.count || dst >= hy_stage.g.count || port < 0 ||
        port >= HY_PORTS || gain < -HY_ONE || gain > HY_ONE) return HY_BAD_WIRE;
    hy_stage.wires[i] = (hy_wire_t){src, dst, port, gain};
    return HY_OK;
}
static int hy_edit_commit(uint32_t p)
{
    hy_edit_graph_t *s = &hy_stage;
    hy_graph_t *g = &s->g;
    uint32_t i, j, n = g->count, done = 0, count = 0, links = 0;
    uint8_t position[HY_NODES], last[HY_NODES], owner[HY_NODES];
    if (p >= HY_FACTORY_COUNT || !n || n > HY_NODES) return HY_BAD_SIZE;
    for (i = 0; i < n; ++i) if (s->refs[i] == 255) return HY_BAD_NODE;
    for (i = 0; i < g->wire_count; ++i) {
        const hy_wire_t *w = &s->wires[i];
        int kind;
        if (w->src < 0 || w->dst < 0 || w->src >= n || w->dst >= n) return HY_BAD_WIRE;
        kind = s->nodes[(int)w->dst].kind;
        if ((w->port == HY_A && !hy_input_a(kind)) ||
            (w->port == HY_B && !hy_input_b(kind)) ||
            (w->port == HY_MOD && (kind == HY_Z1 || kind == HY_RING || kind == HY_NOISE)))
            return HY_BAD_INPUT;
        for (j = 0; j < i; ++j)
            if (s->wires[j].src == w->src && s->wires[j].dst == w->dst &&
                s->wires[j].port == w->port) return HY_BAD_WIRE;
    }
    while (count < n) {
        uint32_t before = count;
        for (i = 0; i < n; ++i) {
            int ready = 1;
            if (done & (1u << i)) continue;
            if (s->nodes[i].kind != HY_Z1)
                for (j = 0; j < g->wire_count; ++j)
                    if (s->wires[j].dst == (int)i && !(done & (1u << s->wires[j].src)))
                        { ready = 0; break; }
            if (ready) { g->order[count++] = i; done |= 1u << i; }
        }
        if (before == count) return HY_CYCLE;
    }
    g->state_count = g->delay_count = g->block_count = 0;
    for (i = 0; i < n; ++i) {
        uint32_t k = g->order[i], state = s->nodes[k].kind == HY_SVF ? 2u :
            s->nodes[k].kind == HY_BODY ? 6u : s->programs[k].nstate;
        position[k] = i; last[k] = i; owner[i] = 255;
        if (state) { g->state_offset[k] = g->state_count; g->state_count += state; }
        if (s->nodes[k].kind == HY_Z1) g->delay_slot[k] = g->delay_count++;
    }
    if (g->state_count > HY_STATE_SLOTS || g->delay_count > HY_DELAY_SLOTS) return HY_BAD_SIZE;
    last[g->out] = n + 1;
    for (i = 0; i < g->wire_count; ++i) {
        hy_wire_t *w = &s->wires[i];
        uint8_t at = s->nodes[(int)w->dst].kind == HY_Z1 ? n : position[(int)w->dst];
        if (last[(int)w->src] < at) last[(int)w->src] = at;
    }
    for (i = 0; i < n; ++i) {
        uint32_t k = g->order[i], slot;
        for (slot = 0; slot < HY_NODES; ++slot)
            if (owner[slot] == 255 || last[owner[slot]] < i) break;
        if (slot == HY_NODES) return HY_BAD_SIZE;
        owner[slot] = k; g->block_slot[k] = slot;
        if (g->block_count <= slot) g->block_count = slot + 1;
    }
    for (i = 0; i < n; ++i) for (j = 0; j < HY_PORTS; ++j) {
        uint32_t k;
        s->buses[i][j].start = links; s->buses[i][j].count = 0;
        for (k = 0; k < g->wire_count; ++k)
            if (s->wires[k].dst == (int)i && s->wires[k].port == (int)j) {
                s->links[links++] = k; ++s->buses[i][j].count;
            }
    }
    g->valid = 1;
    hy_edits[p] = *s; hy_bind(&hy_edits[p]); ++hy_revisions[p];
    return HY_OK;
}
static int32_t hy_edit_read(uint32_t p, uint32_t section, uint32_t i, uint32_t field)
{
    const hy_graph_t *g;
    const hy_node_t *n;
    if (p >= HY_FACTORY_COUNT) return -1;
    g = hy_current(p);
    if (section == 0) {
        if (field == 0) return g->count;
        if (field == 1) return g->out;
        if (field == 2) return g->wire_count;
        if (field == 3) return hy_revisions[p];
    }
    if (section == 2 && i < g->wire_count) {
        const hy_wire_t *w = &g->wire[i];
        switch (field) { case 0: return w->src; case 1: return w->dst;
            case 2: return w->port; case 3: return w->gain; }
    }
    if (section == 3) {
        n = hy_template(i);
        if (n && field == 0) return n->kind;
        if (n && field == 1) return n->shape;
        return -1;
    }
    if (section != 1 || i >= g->count) return -1;
    n = &g->node[i];
    switch (field) {
        case 0: return hy_edits[p].g.valid ? hy_edits[p].refs[i] : p * HY_NODES + i;
        case 1: return n->kind; case 2: return n->shape; case 3: return n->macro;
        case 4: return n->base; case 5: return n->depth; case 6: return n->transpose;
        case 7: return n->mod_depth;
    }
    return -1;
}
