/* SPDX-License-Identifier: GPL-3.0-only
 * Integration tests using the firmware's actual engine, voice and FVM code. */
#define FELUCCA_HYBRID 1
#define main hostsim_main
#include "hostsim.c"
#undef main
#undef memset
#undef memcpy
#undef memcmp
#include <assert.h>

static vmod_t test_mod(void)
{
    vmod_t m = {0};
    m.inc = pitch_inc(60u * 16u);
    m.amp0 = m.amp1 = 32767;
    return m;
}
static void setup_hybrid(track_t *t, unsigned patch, int macro)
{
    unsigned k;
    t->engine = t->eng_req = ENGI_HYBRID;
    t->p[P_E0] = (int16_t)patch;
    for (k = 0; k < HY_MACROS; ++k) t->p[P_E1 + k] = (int16_t)macro;
    hybrid_note_on(t, &t->v[0]);
}
int main(void)
{
    int32_t a[256], b[256], c[256];
    vmod_t m = test_mod();
    unsigned p, k, off;
    static const unsigned chunks[] = {1, 7, 23, 2, 63, 5, 31, 64, 60};
    assert(ENGINES[ENGI_HYBRID] == &ENG_HYBRID);
    assert(eng_idx(ENGI_HYBRID) == ENGI_HYBRID);
    assert(eng_vis(NENG_SHOWN - 1u) == ENGI_HYBRID);
    assert(ENG_HYBRID.poly == 1);
    {
        int32_t input[FVM_BLK], output[FVM_BLK];
        uint8_t packed[(FVM_BLK / 4u) * 9u];
        for (k = 0; k < FVM_BLK; ++k) input[k] = (int32_t)k * 9001 - 132000;
        hy_delay_write(packed, input);
        hy_delay_read(output, packed);
        for (k = 0; k < FVM_BLK; ++k) assert(output[k] == clamp(input[k], -131072, 131071));
    }
    for (p = 0; p < HY_FACTORY_COUNT; ++p) {
        int nonzero = 0;
        assert(hy_factory[p]->valid && hy_factory[p]->count <= HY_NODES);
        memset(a, 0, sizeof a); memset(b, 0, sizeof b);
        setup_hybrid(&trk[0], p, 64);
        hybrid_render(&trk[0], &trk[0].v[0], a, 256, &m);
        setup_hybrid(&trk[0], p, 64);
        for (off = 0, k = 0; off < 256; ++k) {
            unsigned n = chunks[k % (sizeof chunks / sizeof chunks[0])];
            if (n > 256 - off) n = 256 - off;
            hybrid_render(&trk[0], &trk[0].v[0], b + off, n, &m);
            off += n;
        }
        assert(!memcmp(a, b, sizeof a));  /* partial audio callbacks */
        for (k = 0; k < 256; ++k) nonzero |= a[k];
        assert(nonzero);
        /* Other tracks have independent oscillator and feedback state. */
        memset(c, 0, sizeof c);
        setup_hybrid(&trk[1], p, 64);
        hybrid_render(&trk[1], &trk[1].v[0], c, 256, &m);
        assert(!memcmp(a, c, sizeof a));
        /* A stale, stolen voice cannot mutate the current graph state. */
        memset(c, 0, sizeof c);
        hybrid_render(&trk[1], &trk[1].v[1], c, 256, &m);
        for (k = 0; k < 256; ++k) assert(c[k] == 0);
    }
    /* Patch changes while a key is held reinitialize the graph safely. */
    setup_hybrid(&trk[0], 0, 64);
    memset(a, 0, sizeof a);
    hybrid_render(&trk[0], &trk[0].v[0], a, 32, &m);
    trk[0].p[P_E0] = 4;
    memset(a, 0, sizeof a); memset(b, 0, sizeof b);
    hybrid_render(&trk[0], &trk[0].v[0], a, 256, &m);
    setup_hybrid(&trk[0], 4, 64);
    hybrid_render(&trk[0], &trk[0].v[0], b, 256, &m);
    assert(!memcmp(a, b, sizeof a));
    /* Macro 1 changes the oscillator in BAJO. */
    memset(a, 0, sizeof a); memset(b, 0, sizeof b);
    setup_hybrid(&trk[0], 0, 0);
    hybrid_render(&trk[0], &trk[0].v[0], a, 256, &m);
    setup_hybrid(&trk[0], 0, 127);
    hybrid_render(&trk[0], &trk[0].v[0], b, 256, &m);
    assert(memcmp(a, b, sizeof a));
    /* The live cable control overrides only its selected wire. Invalid
     * selections leave the factory graph untouched. */
    trk[0].p[P_E5] = 1; trk[0].p[P_E6] = 0; trk[0].p[P_E7] = 1;
    memset(a, 0, sizeof a); memset(b, 0, sizeof b); memset(c, 0, sizeof c);
    setup_hybrid(&trk[0], 0, 64);
    hybrid_render(&trk[0], &trk[0].v[0], a, 256, &m);
    trk[0].p[P_E5] = HY_WIRES;
    setup_hybrid(&trk[0], 0, 64);
    hybrid_render(&trk[0], &trk[0].v[0], b, 256, &m);
    trk[0].p[P_E7] = 0;
    setup_hybrid(&trk[0], 0, 64);
    hybrid_render(&trk[0], &trk[0].v[0], c, 256, &m);
    assert(memcmp(a, c, sizeof a));
    assert(!memcmp(b, c, sizeof b));
    trk[0].p[P_E5] = 1; trk[0].p[P_E6] = 100;
    /* RAMAS has explicit branching and at least two independent Z1s. */
    {
        const hy_graph_t *g = hy_factory[4];
        unsigned delays = 0, fanout = 0, fanin = 0, i, j;
        for (i = 0; i < g->count; ++i) {
            if (g->node[i].kind == HY_Z1) ++delays;
            for (j = 0; j < g->count; ++j) {
                unsigned k2, from = 0, to = 0;
                for (k2 = 0; k2 < g->wire_count; ++k2) {
                    const hy_wire_t *w = &g->wire[k2];
                    from += w->src == (int)i;
                    to += w->dst == (int)j && w->port == HY_A;
                }
                fanout |= from > 1; fanin |= to > 1;
            }
        }
        assert(delays >= 2 && fanout && fanin);
    }
    puts("HYBRID firmware integration: OK");
    return 0;
}
