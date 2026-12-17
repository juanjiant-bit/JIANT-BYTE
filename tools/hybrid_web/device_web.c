/* SPDX-License-Identifier: GPL-3.0-only
 * The full BYTE device emulator, with a convenience control for loading
 * HYBRID presets through the same state changes as the firmware UI. */
#define HY_WEB_LARGE 1
#include "../../web/emu/felucca_web.c"

#if !FELUCCA_HYBRID
#error "The HYBRID device emulator requires FELUCCA_HYBRID=1"
#endif

/* Track is zero based. This changes the selected track's sound, as the
 * firmware's engine/preset controls do. No separate synthesizer is used. */
EXPORT uint32_t web_hybrid_select(uint32_t track, uint32_t preset)
{
    if (track >= trk_live || track >= NTRK || preset >= HY_FACTORY_COUNT)
        return 0;
    track_select(track);
    set_engine_of(TSEL, ENGI_HYBRID);
    apply_preset_to(TSEL, preset);
    ui.force = 1;
    return 1;
}

EXPORT uint32_t web_hybrid_state(void)
{
    const track_t *t = TSEL;
    return (uint32_t)song.sel | ((uint32_t)t->eng_req << 8) | ((uint32_t)t->p[P_E0] << 16);
}

/* The editor commits atomically. Values are signed Q16 except indices/semitones. */
EXPORT int32_t web_hybrid_read(uint32_t p, uint32_t section, uint32_t i, uint32_t field)
{ return hy_edit_read(p, section, i, field); }
EXPORT int32_t web_hybrid_begin(uint32_t count, uint32_t out, uint32_t wires)
{ return hy_edit_begin(count, out, wires); }
EXPORT int32_t web_hybrid_node(uint32_t i, uint32_t ref, int32_t base, int32_t depth,
                              int32_t transpose, int32_t mod_depth, int32_t macro)
{ return hy_edit_node(i, ref, base, depth, transpose, mod_depth, macro); }
EXPORT int32_t web_hybrid_wire(uint32_t i, int32_t src, int32_t dst, int32_t port, int32_t gain)
{ return hy_edit_wire(i, src, dst, port, gain); }
EXPORT int32_t web_hybrid_commit(uint32_t p) { return hy_edit_commit(p); }
EXPORT int32_t web_hybrid_reset(uint32_t p)
{
    if (p >= HY_FACTORY_COUNT) return 0;
    hy_edits[p].g.valid = 0; ++hy_revisions[p]; return 1;
}
EXPORT int32_t web_hybrid_value(uint32_t track, uint32_t slot, int32_t value)
{
    track_t *t;
    if (track >= trk_live || track >= NTRK || slot >= HY_MACROS) return -1;
    t = &trk[track];
    if (t->eng_req != ENGI_HYBRID) return -1;
    if (value >= 0 && value <= 127) { t->p[P_E1 + slot] = value; ui.force = 1; }
    return t->p[P_E1 + slot];
}

/* Browser-only module oscilloscope. Samples are signed Q16, in a circular buffer. */
EXPORT void web_hybrid_tap(uint32_t track, uint32_t patch, uint32_t node)
{
    memset(&hy_tap, 0, sizeof hy_tap);
    if (track >= NTRK || patch >= HY_FACTORY_COUNT || node >= HY_NODES) return;
    hy_tap.track = track; hy_tap.patch = patch; hy_tap.node = node; hy_tap.enabled = 1;
}
EXPORT const int32_t *web_hybrid_tap_samples(void) { return hy_tap.samples; }
EXPORT uint32_t web_hybrid_tap_pos(void) { return hy_tap.pos; }
EXPORT uint32_t web_hybrid_tap_seq(void) { return hy_tap.seq; }
EXPORT uint32_t web_hybrid_tap_size(void) { return HY_TAP_SAMPLES; }
