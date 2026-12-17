/* SPDX-License-Identifier: GPL-3.0-only
 * Bounded hybrid patch engine. Included by engines.c after WAVE and FVM. */
#include "hybrid_graph.h"
#include "hybrid_graph.c"
#include "hybrid_factory.h"

typedef struct {
    hy_voice_t voice;
    int32_t samples[FVM_BLK];
    const voice_t *owner;
    uint8_t patch, pos;
} hy_track_t;

/* One independent graph voice per part. A part is rendered by only one core
 * at a time. FVM scratch is already provided per core by MATH/WAVE. */
static hy_track_t hy_tracks[NTRK - 1u];
static hy_track_t hy_last_track __attribute__((section(".pool"), aligned(4)));
static hy_work_t hy_work[2];

static inline uint32_t hy_track_index(const track_t *t)
{
    return (uint32_t)(t - trk) % NTRK;
}
static inline hy_track_t *hy_track(const track_t *t)
{
    uint32_t i = hy_track_index(t);
    return i < NTRK - 1u ? &hy_tracks[i] : &hy_last_track;
}
static inline uint32_t hy_patch_index(const track_t *t)
{
    uint32_t p = (uint32_t)t->p[P_E0];
    return p < HY_FACTORY_COUNT ? p : 0u;
}
static inline int32_t hybrid_macro(const track_t *t, uint32_t k)
{
    return clamp(t->p[P_E1 + k], 0, 127) * HY_ONE / 127;
}
static void hybrid_note_on(track_t *t, voice_t *v)
{
    hy_track_t *h = hy_track(t);
    int32_t macro[HY_MACROS];
    uint32_t i, p = hy_patch_index(t);
    for (i = 0; i < HY_MACROS; ++i)
        macro[i] = hybrid_macro(t, i);
    h->owner = v;
    h->patch = (uint8_t)p;
    h->pos = FVM_BLK;
    hy_voice_reset(&h->voice, hy_factory[p], macro);
}
static __attribute__((noinline)) void hybrid_render(track_t *t, voice_t *v, int32_t *out,
                                                     uint32_t n, const vmod_t *m)
{
    hy_track_t *h = hy_track(t);
    uint32_t p = hy_patch_index(t), i = 0;
    int32_t macro[HY_MACROS];
    if (h->owner != v) return;  /* a stolen voice must not modify the new one */
    if (h->patch != p) {
        h->patch = (uint8_t)p;
        h->pos = FVM_BLK;
        for (uint32_t k = 0; k < HY_MACROS; ++k)
            macro[k] = hybrid_macro(t, k);
        hy_voice_reset(&h->voice, hy_factory[p], macro);
    }
    while (i < n) {
        if (h->pos >= FVM_BLK) {
            for (uint32_t k = 0; k < HY_MACROS; ++k)
                macro[k] = hybrid_macro(t, k);
            {
                int32_t wire = (int32_t)t->p[P_E5] - 1;
                h->voice.edit_wire = t->p[P_E7] && wire >= 0 &&
                    (uint32_t)wire < hy_factory[p]->wire_count ? (uint8_t)wire : 255u;
                h->voice.edit_gain = clamp(t->p[P_E6], -100, 100) * HY_ONE / 100;
            }
            hy_render_block(hy_factory[p], &h->voice, &lofi_work[MC_CPU() & 1u].s,
                            &hy_work[MC_CPU() & 1u], m->inc, macro, h->samples);
            h->pos = 0;
        }
        out[i] += voice_amp(h->samples[h->pos++] >> 1, m, i);
        ++i;
    }
}

static const char *const N_HY_EDIT[] = {"OFF", "ON"};
static const engine_t ENG_HYBRID = {
    .poly = 1,
    .name = "HYBRID",
    .page_title = {"PATCH", "MACROS"},
    .edit = {
        {"PATCH", F_ENUM, 0, HY_FACTORY_COUNT - 1, 0, N_HY_PATCH},
        {"MACRO 1", F_PCT, 0, 127, 64, 0},
        {"MACRO 2", F_PCT, 0, 127, 64, 0},
        {"MACRO 3", F_PCT, 0, 127, 64, 0},
        {"MACRO 4", F_PCT, 0, 127, 64, 0},
        {"CABLE", F_INT, 1, HY_WIRES, 1, 0},
        {"GAIN", F_INT, -100, 100, 100, 0},
        {"EDIT", F_ENUM, 0, 1, 0, N_HY_EDIT},
    },
    .presets = HY_PRESETS,
    .npresets = NELEM(HY_PRESETS),
    .note_on = hybrid_note_on,
    .render = hybrid_render,
    .knob = {P_E0, P_E1, P_E2, P_E3},
};
