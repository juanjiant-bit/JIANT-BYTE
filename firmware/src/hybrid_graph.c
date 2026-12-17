/* SPDX-License-Identifier: GPL-3.0-only */
/* A bounded patch graph using BYTE's existing FVM. No allocation in render. */
#include "hybrid_graph.h"
#ifdef HY_CODEGEN
#include "hybrid_wave_bank.h"

static const char *const hy_shapes[HY_SHAPES] = {
    WAVE_W00_TEXT, WAVE_W01_TEXT, WAVE_W08_TEXT, WAVE_W04_TEXT, WAVE_W07_TEXT, WAVE_W06_TEXT,
    WAVE_W02_TEXT, WAVE_W03_TEXT, WAVE_W05_TEXT, WAVE_W09_TEXT, WAVE_W10_TEXT, WAVE_W11_TEXT,
    WAVE_W12_TEXT, WAVE_W13_TEXT, WAVE_W14_TEXT, WAVE_W15_TEXT
};
static const char *const hy_ops[HY_KINDS] = {
    0, "sin(w+X*A)", "X*(1-A)+I*A", "X*I",
    "lp(X,0.002+A*A*0.55)", "hp(X,0.002+A*A*0.55)",
    "sat(X*(1+A*3))", "X*A*2", 0, 0, "rnd(fix(t))", "sin(w)", 0
};
#endif
/* First three GLASS mode intervals from BYTE's HIVE HV_RR (1/16 semitones),
 * converted to Q16 frequency ratios. BODY is a compact adaptation, not full HIVE. */
static const uint32_t hy_body_ratio[3] = {65536u, 151982u, 278736u};
/* 2^(semitones/12), Q16, -24..24. */
static const uint32_t hy_ratio[49] = {
    16384u,17358u,18390u,19484u,20643u,21870u,23170u,24548u,26008u,27554u,
    29193u,30929u,32768u,34716u,36781u,38968u,41285u,43740u,46341u,49097u,
    52016u,55109u,58386u,61858u,65536u,69433u,73562u,77936u,82570u,87480u,
    92682u,98193u,104032u,110218u,116772u,123715u,131072u,138866u,147123u,
    155872u,165140u,174960u,185364u,196386u,208064u,220436u,233544u,247431u,262144u
};
static int hy_input_a(int kind) { return kind != HY_OSC && kind != HY_NOISE && kind != HY_LFO; }
static int hy_input_b(int kind) { return kind == HY_MIX || kind == HY_RING; }
static int32_t hy_clamp(int32_t x, int32_t lo, int32_t hi)
{ return x < lo ? lo : x > hi ? hi : x; }
static int32_t hy_target(const hy_node_t *n, const int32_t *macros)
{
    int32_t m = n->macro >= 0 ? hy_clamp(macros[(int)n->macro], 0, HY_ONE) : 0;
    int32_t v = n->base + (int32_t)(((int64_t)n->depth * m) / HY_ONE);
    return hy_clamp(v, 0, HY_ONE);
}
#ifdef HY_CODEGEN
static const char *hy_error_name(int e)
{
    static const char *const names[] = {
        "ok", "invalid size or output", "invalid node or shape", "invalid input",
        "cycle without a block delay", "invalid or duplicate wire",
        "invalid macro range", "FVM compilation failed", "instruction budget exceeded"
    };
    return e >= 0 && e < (int)(sizeof names / sizeof names[0]) ? names[e] : "unknown error";
}
static int hy_port_allowed(int kind, int port)
{
    if (port == HY_A) return hy_input_a(kind);
    if (port == HY_B) return hy_input_b(kind);
    return port == HY_MOD && kind != HY_Z1 && kind != HY_RING && kind != HY_NOISE;
}
static int hy_legacy_wire(hy_patch_t *p, int src, int dst, int port)
{
    if (p->wire_count >= HY_WIRES) return HY_BAD_WIRE;
    p->wire[p->wire_count++] = (hy_wire_t){src, dst, port, HY_ONE};
    return HY_OK;
}
static int hy_prepare(hy_graph_t *g, const hy_patch_t *p, fvm_cc_t *compiler)
{
    uint32_t i, j, done = 0, count = 0;
    fvm_ins_t temp[FVM_MAXINS];
    if (!g || !p || !compiler) return HY_BAD_SIZE;
    memset(g, 0, sizeof *g);
    if (!p->count || p->count > HY_NODES || p->out >= p->count || p->routing > 1)
        return HY_BAD_SIZE;
    g->patch = *p;
    if (!p->routing) g->patch.wire_count = 0;
    for (i = 0; i < p->count; ++i) {
        const hy_node_t *n = &p->node[i];
        if (n->kind < 0 || n->kind >= HY_KINDS ||
            (n->kind == HY_OSC && (n->shape < 0 || n->shape >= HY_SHAPES))) return HY_BAD_NODE;
        if (n->macro < -1 || n->macro >= HY_MACROS || n->base < 0 || n->base > HY_ONE ||
            n->depth < -HY_ONE || n->depth > HY_ONE ||
            n->transpose < -24 || n->transpose > 24 ||
            n->mod_depth < -HY_ONE || n->mod_depth > HY_ONE) return HY_BAD_MACRO;
        if (!p->routing) {
            if ((hy_input_a(n->kind) && (n->a < 0 || n->a >= p->count)) ||
                (hy_input_b(n->kind) && (n->b < 0 || n->b >= p->count))) return HY_BAD_INPUT;
            if (n->mod < -1 || n->mod >= p->count || (n->kind == HY_Z1 && n->mod != -1))
                return HY_BAD_MACRO;
            if (hy_input_a(n->kind) && hy_legacy_wire(&g->patch, n->a, i, HY_A)) return HY_BAD_WIRE;
            if (hy_input_b(n->kind) && hy_legacy_wire(&g->patch, n->b, i, HY_B)) return HY_BAD_WIRE;
            if (n->mod >= 0 && hy_legacy_wire(&g->patch, n->mod, i, HY_MOD)) return HY_BAD_WIRE;
        }
    }
    g->patch.routing = 1;
    if (g->patch.wire_count > HY_WIRES) return HY_BAD_WIRE;
    for (i = 0; i < g->patch.wire_count; ++i) {
        const hy_wire_t *w = &g->patch.wire[i];
        hy_bus_t *bus;
        if (w->src < 0 || w->src >= p->count || w->dst < 0 || w->dst >= p->count ||
            w->port < 0 || w->port >= HY_PORTS || w->gain < -HY_ONE || w->gain > HY_ONE ||
            !hy_port_allowed(p->node[(int)w->dst].kind, w->port)) return HY_BAD_WIRE;
        bus = &g->bus[(int)w->dst][(int)w->port];
        if (bus->count >= HY_NODES) return HY_BAD_WIRE;
        for (j = 0; j < bus->count; ++j)
            if (g->patch.wire[bus->wire[j]].src == w->src) return HY_BAD_WIRE;
        bus->wire[bus->count++] = (uint8_t)i;
    }
    /* Z1 reads the preceding block. Its current input is written after rendering. */
    while (count < p->count) {
        uint32_t before = count;
        for (i = 0; i < p->count; ++i) {
            int ready = 1;
            if (done & (1u << i)) continue;
            if (p->node[i].kind != HY_Z1) {
                for (j = 0; j < g->patch.wire_count; ++j) {
                    const hy_wire_t *w = &g->patch.wire[j];
                    if (w->dst == (int)i && !(done & (1u << w->src))) { ready = 0; break; }
                }
            }
            if (ready) { g->order[count++] = (uint8_t)i; done |= 1u << i; }
        }
        if (before == count) return HY_CYCLE;
    }
    for (j = 0; j < p->count; ++j) {
        const hy_node_t *n = &p->node[j];
        const char *expr;
        fvm_prog_t pr;
        fvm_err_t err;
        if (n->kind == HY_Z1 || n->kind == HY_SVF || n->kind == HY_BODY) continue;
        expr = n->kind == HY_OSC ? hy_shapes[(int)n->shape] : hy_ops[(int)n->kind];
        fvm_prog_init(&pr, temp, FVM_MAXINS);
        if (fvm_compile(compiler, &pr, expr, (uint32_t)strlen(expr), &err) || pr.ty != FT_FIX)
            return HY_COMPILE;
        if ((uint32_t)g->used + pr.n > HY_CODE) return HY_CODE_FULL;
        memcpy(g->code + g->used, temp, pr.n * sizeof temp[0]);
        pr.ins = g->code + g->used;
        pr.cap = pr.n;
        g->program[j] = pr;
        g->used += pr.n;
    }
    /* Allocate persistent state only to nodes that need it. Allocate transient
     * blocks by liveness, keeping sources for Z1 writes and output until the end. */
    {
        uint8_t position[HY_NODES], last[HY_NODES], slot_owner[HY_NODES];
        for (i = 0; i < p->count; ++i) {
            uint32_t j = g->order[i];
            const hy_node_t *n = &p->node[j];
            uint32_t state_n = n->kind == HY_SVF ? 2u : n->kind == HY_BODY ? 6u : g->program[j].nstate;
            position[j] = (uint8_t)i;
            last[j] = (uint8_t)i;
            slot_owner[i] = 255u;
            if (state_n) {
                g->state_offset[j] = g->state_count;
                g->state_count += (uint8_t)state_n;
            }
            if (n->kind == HY_Z1) g->delay_slot[j] = g->delay_count++;
        }
        last[p->out] = p->count + 1u;
        for (i = 0; i < g->patch.wire_count; ++i) {
            const hy_wire_t *w = &g->patch.wire[i];
            uint8_t at = p->node[(int)w->dst].kind == HY_Z1 ? p->count : position[(int)w->dst];
            if (last[(int)w->src] < at) last[(int)w->src] = at;
        }
        for (i = 0; i < p->count; ++i) {
            uint32_t j = g->order[i], slot;
            for (slot = 0; slot < HY_NODES; ++slot) {
                if (slot_owner[slot] == 255u || last[slot_owner[slot]] < i) break;
            }
            if (slot == HY_NODES) return HY_BAD_SIZE;
            slot_owner[slot] = (uint8_t)j;
            g->block_slot[j] = (uint8_t)slot;
            if (g->block_count <= slot) g->block_count = (uint8_t)(slot + 1u);
        }
        if (g->state_count > HY_STATE_SLOTS || g->delay_count > HY_DELAY_SLOTS) return HY_BAD_SIZE;
    }
    g->count = p->count;
    g->out = p->out;
    g->valid = 1;
    return HY_OK;
}
#endif /* HY_CODEGEN */
#ifndef HY_CODEGEN
static void hy_voice_reset(hy_voice_t *v, const hy_graph_t *g, const int32_t *macros)
{
    uint32_t i;
    memset(v, 0, sizeof *v);
    v->edit_wire = 255u;
    if (!g || !g->valid) return;
    for (i = 0; i < g->count; ++i) v->smooth[i] = hy_target(&g->node[i], macros);
}
/* A bus is the weighted sum of every wire into one port. Single unity wires
 * point directly at the source block. Summation is clipped only at the end. */
static const int32_t *hy_bus_read(const hy_graph_t *g, const hy_voice_t *v, const hy_work_t *work,
                                  uint32_t dst, int port, int32_t *tmp)
{
    static const int32_t silence[FVM_BLK] = {0};
    const hy_run_bus_t *bus = &g->bus[dst][port];
    uint32_t i, k;
    if (!bus->count) return silence;
    if (bus->count == 1) {
        uint32_t wi = g->links[bus->start];
        const hy_wire_t *w = &g->wire[wi];
        int32_t gain = wi == v->edit_wire ? v->edit_gain : w->gain;
        if (gain == HY_ONE) return work->block[g->block_slot[(int)w->src]];
    }
    {
        int32_t gains[HY_NODES];
        for (k = 0; k < bus->count; ++k) {
            uint32_t wi = g->links[bus->start + k];
            gains[k] = wi == v->edit_wire ? v->edit_gain : g->wire[wi].gain;
        }
        for (i = 0; i < FVM_BLK; ++i) {
            int32_t sum = 0;
            for (k = 0; k < bus->count; ++k) {
                const hy_wire_t *w = &g->wire[g->links[bus->start + k]];
                sum += (int32_t)(((int64_t)work->block[g->block_slot[(int)w->src]][i] * gains[k]) >> 16);
            }
            tmp[i] = hy_clamp(sum, -2 * HY_ONE, 2 * HY_ONE);
        }
    }
    return tmp;
}
#if FVM_BLK % 4
#error "HYBRID delay packing requires a block size divisible by four"
#endif
static int32_t hy_sign18(uint32_t v) { return (int32_t)(v ^ 0x20000u) - 0x20000; }
static void hy_delay_read(int32_t *out, const uint8_t *p)
{
    uint32_t i;
    for (i = 0; i < FVM_BLK; i += 4, p += 9) {
        uint32_t a = p[0] | ((uint32_t)p[1] << 8) | (((uint32_t)p[2] & 3u) << 16);
        uint32_t b = (p[2] >> 2) | ((uint32_t)p[3] << 6) | (((uint32_t)p[4] & 15u) << 14);
        uint32_t c = (p[4] >> 4) | ((uint32_t)p[5] << 4) | (((uint32_t)p[6] & 63u) << 12);
        uint32_t d = (p[6] >> 6) | ((uint32_t)p[7] << 2) | ((uint32_t)p[8] << 10);
        out[i] = hy_sign18(a); out[i+1] = hy_sign18(b);
        out[i+2] = hy_sign18(c); out[i+3] = hy_sign18(d);
    }
}
static void hy_delay_write(uint8_t *p, const int32_t *in)
{
    uint32_t i;
    for (i = 0; i < FVM_BLK; i += 4, p += 9) {
        uint32_t a = (uint32_t)hy_clamp(in[i], -131072, 131071) & 0x3ffffu;
        uint32_t b = (uint32_t)hy_clamp(in[i+1], -131072, 131071) & 0x3ffffu;
        uint32_t c = (uint32_t)hy_clamp(in[i+2], -131072, 131071) & 0x3ffffu;
        uint32_t d = (uint32_t)hy_clamp(in[i+3], -131072, 131071) & 0x3ffffu;
        p[0]=a; p[1]=a>>8; p[2]=(a>>16)|(b<<2); p[3]=b>>6; p[4]=(b>>14)|(c<<4);
        p[5]=c>>4; p[6]=(c>>12)|(d<<6); p[7]=d>>2; p[8]=d>>10;
    }
}
#ifdef HY_WEB_LARGE
/* Browser-only observation of one node. The device build has no tap or copy. */
#define HY_TAP_SAMPLES 512u
#if HY_TAP_SAMPLES % FVM_BLK
#error "HYBRID tap size must be divisible by the render block"
#endif
static struct {
    uint32_t track, patch, node, pos, seq;
    uint8_t enabled, rendering;
    int32_t samples[HY_TAP_SAMPLES];
} hy_tap;
static void hy_tap_push(uint32_t node, const int32_t *samples)
{
    if (!hy_tap.rendering || node != hy_tap.node) return;
    memcpy(hy_tap.samples + hy_tap.pos, samples, FVM_BLK * sizeof *samples);
    hy_tap.pos = (hy_tap.pos + FVM_BLK) % HY_TAP_SAMPLES;
    ++hy_tap.seq;
}
#define HY_TAP_PUSH(n, b) hy_tap_push((n), (b))
#else
#define HY_TAP_PUSH(n, b) ((void)0)
#endif

static void hy_render_block(const hy_graph_t *g, hy_voice_t *v, fvm_scratch_t *scratch, hy_work_t *work,
                            uint32_t phase_inc, const int32_t *macros, int32_t *out)
{
    uint32_t w[FVM_BLK], clock[FVM_BLK], x[FVM_BLK], in_b[FVM_BLK], raw[FVM_BLK], i, k;
    int32_t mix_a[FVM_BLK], mix_b[FVM_BLK], mix_mod[FVM_BLK];
    if (!g || !g->valid) {
        memset(out, 0, FVM_BLK * sizeof *out);
        return;
    }
    for (i = 0; i < FVM_BLK; ++i) clock[i] = v->clock++;
    for (k = 0; k < g->count; ++k) {
        uint32_t j = g->order[k];
        const hy_node_t *n = &g->node[j];
        int32_t *state = &v->state[g->state_offset[j]];
        int32_t *block = work->block[g->block_slot[j]];
        const int32_t *a_in, *b_in, *m_in;
        fvm_env_t env;
        int32_t target, delta;
        if (n->kind == HY_Z1) {
            hy_delay_read(block, v->delay[g->delay_slot[j]]);
            HY_TAP_PUSH(j, block);
            continue;
        }
        a_in = hy_bus_read(g, v, work, j, HY_A, mix_a);
        b_in = hy_bus_read(g, v, work, j, HY_B, mix_b);
        m_in = hy_bus_read(g, v, work, j, HY_MOD, mix_mod);
        target = hy_target(n, macros);
        if (g->bus[j][HY_MOD].count)
            target = hy_clamp(target + (int32_t)(((int64_t)m_in[0] * n->mod_depth) / HY_ONE),
                              0, HY_ONE);
        delta = target - v->smooth[j];
        v->smooth[j] += delta > -8 && delta < 8 ? delta : delta / 8;
        if (n->kind == HY_SVF) {
            /* BYTE's trapezoidal state-variable low-pass, resonance fixed at 95/127. */
            tsvf_t coef;
            tsvf_coef(&coef, (v->smooth[j] * 127 * 256) / HY_ONE, 95);
            for (i = 0; i < FVM_BLK; ++i) {
                int32_t in = hy_clamp(a_in[i] / 2, -32767, 32767);
                int32_t y = tsvf_lp(&coef, in, &state[0], &state[1]);
                block[i] = hy_clamp(y * 2, -2 * HY_ONE, 2 * HY_ONE);
            }
            HY_TAP_PUSH(j, block);
            continue;
        }
        if (n->kind == HY_BODY) {
            /* Driven magic circles adapted from HIVE's HV_DRIVE. Q15 states,
             * three GLASS modes, and a bounded decay. Omit modes above 0.3 Fs. */
            uint64_t root = ((uint64_t)phase_inc * hy_ratio[(int)n->transpose + 24]) >> 16;
            int32_t decay = HY_ONE - v->smooth[j];
            int32_t r = 32768 - 2 - (int32_t)((((int64_t)decay * decay) >> 16) * 150 / HY_ONE);
            memset(raw, 0, sizeof raw);
            for (uint32_t mode = 0; mode < 3; ++mode) {
                uint64_t inc = (root * hy_body_ratio[mode]) >> 16;
                int32_t a = state[mode * 2], b = state[mode * 2 + 1], f;
                if (inc > 0x4cccccccu) continue;
                f = sine_i((uint32_t)(inc >> 1)) * 2;
                for (i = 0; i < FVM_BLK; ++i) {
                    a = hy_clamp(a + ((f * b) >> 15), -16000, 16000);
                    b = hy_clamp(((b * r) >> 15) - ((f * a) >> 15) +
                                 (a_in[i] >> 7), -12000, 12000);
                    raw[i] += (uint32_t)(b * 2);
                }
                state[mode * 2] = a;
                state[mode * 2 + 1] = b;
            }
            for (i = 0; i < FVM_BLK; ++i)
                block[i] = hy_clamp((int32_t)raw[i], -2 * HY_ONE, 2 * HY_ONE);
            HY_TAP_PUSH(j, block);
            continue;
        }
        if (n->kind == HY_OSC || n->kind == HY_PM || n->kind == HY_LFO) {
            uint64_t inc;
            if (n->kind == HY_LFO) {
                uint32_t a = (uint32_t)v->smooth[j];
                uint32_t hz = 3277u + (uint32_t)((((uint64_t)a * a) >> 16) * 20u);
                inc = ((uint64_t)hz << 16) / FS;
            } else
                inc = ((uint64_t)phase_inc * hy_ratio[(int)n->transpose + 24]) >> 16;
            uint32_t step = inc > 0x7fffffffu ? 0x7fffffffu : (uint32_t)inc;
            for (i = 0; i < FVM_BLK; ++i) {
                w[i] = v->phase[j] >> 16;
                v->phase[j] += step;
            }
        }
        memset(&env, 0, sizeof env);
        env.arr[FA_W] = (n->kind == HY_OSC || n->kind == HY_PM || n->kind == HY_LFO) ? w : 0;
        env.arr[FA_T] = n->kind == HY_NOISE ? clock : 0;
        env.arr[FA_XF] = hy_input_a(n->kind) ? x : 0;
        env.arr[FA_IN] = hy_input_b(n->kind) ? in_b : 0;
        env.u[FU_AF] = (uint32_t)v->smooth[j];
        env.state = state;
        if (hy_input_a(n->kind))
            for (i = 0; i < FVM_BLK; ++i) x[i] = (uint32_t)a_in[i];
        if (hy_input_b(n->kind))
            for (i = 0; i < FVM_BLK; ++i) in_b[i] = (uint32_t)b_in[i];
        fvm_run(&g->program[j], &env, scratch, FVM_BLK, raw);
        for (i = 0; i < FVM_BLK; ++i)
            block[i] = hy_clamp((int32_t)raw[i], -2 * HY_ONE, 2 * HY_ONE);
        HY_TAP_PUSH(j, block);
    }
    for (k = 0; k < g->count; ++k)
        if (g->node[k].kind == HY_Z1) {
            const int32_t *in = hy_bus_read(g, v, work, k, HY_A, mix_a);
            hy_delay_write(v->delay[g->delay_slot[k]], in);
        }
    for (i = 0; i < FVM_BLK; ++i)
        out[i] = hy_clamp(work->block[g->block_slot[g->out]][i], -HY_ONE, HY_ONE);
}

#endif /* !HY_CODEGEN */

