/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef JIANT_HYBRID_GRAPH_H
#define JIANT_HYBRID_GRAPH_H

/* Include BYTE's fvm.c before this header (unity build). */
#include <stdint.h>

#define HY_NODES 12
#define HY_WIRES 48
#define HY_CODE 384
#define HY_MACROS 4
#define HY_ONE 65536
#ifdef HY_CODEGEN
#define HY_STATE_SLOTS (HY_NODES * FVM_MAXSTATE)
#define HY_DELAY_SLOTS HY_NODES
#define HY_BLOCK_SLOTS HY_NODES
#else
#include "hybrid_limits.h"
#ifdef HY_WEB_LARGE
#undef HY_STATE_SLOTS
#undef HY_DELAY_SLOTS
#undef HY_BLOCK_SLOTS
#define HY_STATE_SLOTS (HY_NODES * FVM_MAXSTATE)
#define HY_DELAY_SLOTS HY_NODES
#define HY_BLOCK_SLOTS HY_NODES
#endif
#endif

enum hy_kind {
    HY_OSC, HY_PM, HY_MIX, HY_RING, HY_LP, HY_HP, HY_SAT, HY_GAIN, HY_Z1, HY_SVF, HY_NOISE, HY_LFO, HY_BODY,
    HY_KINDS
};
enum hy_shape {
    HY_SINE, HY_FM2, HY_ODD, HY_SAWSQ, HY_FOLD, HY_OSCRING,
    HY_FMR, HY_TRISY, HY_DRIVE, HY_PULSE, HY_STEP, HY_BITS, HY_FORMT, HY_WNOISE, HY_SINTR, HY_SATUR,
    HY_SHAPES
};
enum hy_error {
    HY_OK, HY_BAD_SIZE, HY_BAD_NODE, HY_BAD_INPUT, HY_CYCLE, HY_BAD_WIRE,
    HY_BAD_MACRO, HY_COMPILE, HY_CODE_FULL
};
enum hy_port { HY_A, HY_B, HY_MOD, HY_PORTS };
typedef struct {
    int8_t src, dst, port;
    int32_t gain;                    /* signed Q16, -1..1 */
} hy_wire_t;
typedef struct {
    int8_t kind, a, b, shape;      /* a/b are legacy routing only */
    int8_t macro;                  /* -1 or 0..3 */
    int32_t base, depth;           /* Q16, base 0..1, depth -1..1 */
    int8_t transpose;              /* semitones, -24..24 (OSC / PM / BODY) */
    int8_t mod;                    /* legacy routing only */
    int32_t mod_depth;             /* Q16 bipolar */
} hy_node_t;
typedef struct {
    uint8_t count, out;
    hy_node_t node[HY_NODES];
    uint8_t routing, wire_count;    /* 0 = legacy a/b/mod, 1 = explicit wires */
    hy_wire_t wire[HY_WIRES];
} hy_patch_t;
typedef struct { uint8_t count, wire[HY_NODES]; } hy_bus_t;
/* The compiler uses a dense workspace. The device reads compact, immutable
 * arrays from flash, sized to each patch. */
#ifdef HY_CODEGEN
typedef struct {
    uint8_t valid, count, out, order[HY_NODES];
    uint8_t state_offset[HY_NODES], delay_slot[HY_NODES], block_slot[HY_NODES];
    uint8_t state_count, delay_count, block_count;
    uint16_t used;
    hy_patch_t patch;
    hy_bus_t bus[HY_NODES][HY_PORTS];
    fvm_prog_t program[HY_NODES];
#ifdef HY_CODEGEN
    fvm_ins_t code[HY_CODE];        /* host compiler workspace only */
#endif
} hy_graph_t;
#else
typedef struct { uint8_t start, count; } hy_run_bus_t;
typedef struct {
    uint8_t valid, count, out, wire_count, order[HY_NODES];
    uint8_t state_offset[HY_NODES], delay_slot[HY_NODES], block_slot[HY_NODES];
    uint8_t state_count, delay_count, block_count;
    uint16_t used;
    const hy_node_t *node;
    const hy_wire_t *wire;
    const hy_run_bus_t (*bus)[HY_PORTS];
    const uint8_t *links;
    const fvm_prog_t *program;
} hy_graph_t;
#endif
typedef struct {
    uint32_t phase[HY_NODES];
    uint32_t clock;
    int32_t edit_gain;
    uint8_t edit_wire;           /* 255: use all factory gains */
    int32_t smooth[HY_NODES];
    int32_t state[HY_STATE_SLOTS];
    /* 18-bit signed Q16 values, four samples per nine bytes. */
    uint8_t delay[HY_DELAY_SLOTS][(FVM_BLK / 4u) * 9u];
} hy_voice_t;
/* Intermediate node blocks are transient and shared by one rendering core. */
typedef struct { int32_t block[HY_BLOCK_SLOTS][FVM_BLK]; } hy_work_t;

/* Graphs are prepared by the host compiler and remain immutable on device. */
#ifdef HY_CODEGEN
static int hy_prepare(hy_graph_t *, const hy_patch_t *, fvm_cc_t *);
#endif
#ifndef HY_CODEGEN
static void hy_voice_reset(hy_voice_t *, const hy_graph_t *, const int32_t *);
/* Exactly FVM_BLK (32) samples. Scratch belongs to the rendering core.
 * Output and macros use signed Q16; macros are clamped to 0..1.
 * phase_inc is an unsigned full-turn increment per sample. */
static void hy_render_block(const hy_graph_t *, hy_voice_t *, fvm_scratch_t *, hy_work_t *,
                            uint32_t phase_inc, const int32_t *macros, int32_t *out);
#endif
#ifdef HY_CODEGEN
static const char *hy_error_name(int);
#endif
#endif

