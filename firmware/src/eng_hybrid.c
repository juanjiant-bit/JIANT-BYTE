/* SPDX-License-Identifier: GPL-3.0-only
 * Bounded hybrid patch engine. Included by engines.c after WAVE and FVM. */
#include "hybrid_graph.h"
#include "hybrid_graph.c"
#include "hybrid_factory.h"
#ifdef HY_WEB_LARGE
#include "hybrid_web_routes.c"
#define HY_GRAPH(p) hy_current(p)
#else
#define HY_GRAPH(p) hy_factory[p]
#endif

typedef struct {
    hy_voice_t voice;
    int32_t samples[FVM_BLK];
    const voice_t *owner;
    uint8_t patch, pos;
#ifdef HY_WEB_LARGE
    uint32_t revision;
#endif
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
#ifdef HY_WEB_LARGE
    h->revision = hy_revisions[p];
#endif
    hy_voice_reset(&h->voice, HY_GRAPH(p), macro);
}
static __attribute__((noinline)) void hybrid_render(track_t *t, voice_t *v, int32_t *out,
                                                     uint32_t n, const vmod_t *m)
{
    hy_track_t *h = hy_track(t);
    uint32_t p = hy_patch_index(t), i = 0;
    int32_t macro[HY_MACROS];
    if (h->owner != v) return;  /* a stolen voice must not modify the new one */
    if (h->patch != p
#ifdef HY_WEB_LARGE
        || h->revision != hy_revisions[p]
#endif
    ) {
#ifdef HY_WEB_LARGE
        h->revision = hy_revisions[p];
#endif
        h->patch = (uint8_t)p;
        h->pos = FVM_BLK;
        for (uint32_t k = 0; k < HY_MACROS; ++k)
            macro[k] = hybrid_macro(t, k);
        hy_voice_reset(&h->voice, HY_GRAPH(p), macro);
    }
    while (i < n) {
        if (h->pos >= FVM_BLK) {
            for (uint32_t k = 0; k < HY_MACROS; ++k)
                macro[k] = hybrid_macro(t, k);
            {
                int32_t wire = (int32_t)t->p[P_E5] - 1;
                h->voice.edit_wire = t->p[P_E7] && wire >= 0 &&
                    (uint32_t)wire < HY_GRAPH(p)->wire_count ? (uint8_t)wire : 255u;
                h->voice.edit_gain = clamp(t->p[P_E6], -100, 100) * HY_ONE / 100;
            }
#ifdef HY_WEB_LARGE
            hy_tap.rendering = hy_tap.enabled && hy_tap.track == hy_track_index(t) && hy_tap.patch == p;
#endif
            hy_render_block(HY_GRAPH(p), &h->voice, &lofi_work[MC_CPU() & 1u].s,
                            &hy_work[MC_CPU() & 1u], m->inc, macro, h->samples);
#ifdef HY_WEB_LARGE
            hy_tap.rendering = 0;
#endif
            h->pos = 0;
        }
        out[i] += voice_amp(h->samples[h->pos++] >> 1, m, i);
        ++i;
    }
}

/* Names follow the actual node parameter controlled in each factory patch. */
static const param_desc_t hy_controls[] = {
    {"FM INDEX", F_PCT, 0, 127, 64, 0}, {"CUTOFF", F_PCT, 0, 127, 64, 0},
    {"DRIVE", F_PCT, 0, 127, 64, 0}, {"PHASE", F_PCT, 0, 127, 64, 0},
    {"BODY LEN", F_PCT, 0, 127, 64, 0}, {"BLEND", F_PCT, 0, 127, 64, 0},
    {"WAVE", F_PCT, 0, 127, 64, 0}, {"-", F_PCT, 0, 127, 64, 0}
};
static const uint8_t hy_control_ids[HY_FACTORY_COUNT][HY_MACROS] = {
    {0,1,2,7}, {3,1,2,7}, {4,2,7,7}, {5,6,1,7}, {0,1,4,2}, {2,7,7,7}
};
static const param_desc_t *hy_control_desc(const track_t *t, uint32_t k)
{
    return k >= 1 && k <= HY_MACROS ? &hy_controls[hy_control_ids[hy_patch_index(t)][k-1]] : 0;
}
static const char *const N_HY_EDIT[] = {"OFF", "ON"};
static const engine_t ENG_HYBRID = {
    .poly = 1,
    .name = "HYBRID",
    .page_title = {"PATCH", "CONTROL"},
    .edit = {
        {"PATCH", F_ENUM, 0, HY_FACTORY_COUNT - 1, 0, N_HY_PATCH},
        {"FM INDEX", F_PCT, 0, 127, 64, 0},
        {"CUTOFF", F_PCT, 0, 127, 64, 0},
        {"DRIVE", F_PCT, 0, 127, 64, 0},
        {"-", F_PCT, 0, 127, 64, 0},
        {"CABLE", F_INT, 1, HY_WIRES, 1, 0},
        {"GAIN", F_INT, -100, 100, 100, 0},
        {"EDIT", F_ENUM, 0, 1, 0, N_HY_EDIT},
    },
    .desc = hy_control_desc,
    .presets = HY_PRESETS,
    .npresets = NELEM(HY_PRESETS),
    .note_on = hybrid_note_on,
    .render = hybrid_render,
    .knob = {P_E0, P_E1, P_E2, P_E3},
};

