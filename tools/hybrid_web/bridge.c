/* SPDX-License-Identifier: GPL-3.0-only
 * Browser adapter. The graph compiler and renderer are generated from BYTE's C.
 */
#include <stdint.h>
#include <string.h>
#include "felucca_tables.h"
#include "dsp_helpers.h"
#define NELEM(a) (sizeof(a) / sizeof((a)[0]))
#define HY_CODEGEN 1
#include "fvm.c"
#include "hybrid_web_graph.c"

static hy_patch_t patch;
static hy_graph_t graphs[2];
static fvm_cc_t compiler;
static hy_voice_t voice;
static fvm_scratch_t scratch;
static hy_work_t work;
static int32_t samples[FVM_BLK];
static int active, ready;

int hy_web_begin(int count, int out, int wires)
{
    if (count < 1 || count > HY_NODES || out < 0 || out >= count ||
        wires < 0 || wires > HY_WIRES) return HY_BAD_SIZE;
    memset(&patch, 0, sizeof patch);
    patch.count = count; patch.out = out; patch.routing = 1; patch.wire_count = wires;
    return 0;
}
int hy_web_node(int i, int kind, int shape, int macro, int base, int depth, int transpose, int mod_depth)
{
    if (i < 0 || i >= patch.count) return HY_BAD_NODE;
    patch.node[i] = (hy_node_t){kind, -1, -1, shape, macro, base, depth, transpose, -1, mod_depth};
    return 0;
}
int hy_web_wire(int i, int src, int dst, int port, int gain)
{
    if (i < 0 || i >= patch.wire_count) return HY_BAD_WIRE;
    patch.wire[i] = (hy_wire_t){src, dst, port, gain};
    return 0;
}
/* Check into the inactive graph. Failed edits never disturb the playing graph. */
int hy_web_compile(int reset, int check_only, int m0, int m1, int m2, int m3)
{
    int next = active ^ 1;
    int32_t macro[4] = {m0,m1,m2,m3};
    int err = hy_prepare(&graphs[next], &patch, &compiler);
    if (err || check_only) return err;
    active = next;
    if (reset || !ready) hy_voice_reset(&voice, &graphs[active], macro);
    ready = 1;
    return 0;
}
int32_t *hy_web_render(uint32_t inc, int m0, int m1, int m2, int m3)
{
    int32_t macro[4] = {m0,m1,m2,m3};
    if (ready) hy_render_block(&graphs[active], &voice, &scratch, &work, inc, macro, samples);
    else memset(samples, 0, sizeof samples);
    return samples;
}
const char *hy_web_error(int code) { return hy_error_name(code); }
int32_t hy_web_sample(int i) { return i >= 0 && i < FVM_BLK ? samples[i] : 0; }
