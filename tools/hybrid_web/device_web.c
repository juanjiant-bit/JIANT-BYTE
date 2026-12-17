/* SPDX-License-Identifier: GPL-3.0-only
 * The full BYTE device emulator, with a convenience control for loading
 * HYBRID presets through the same state changes as the firmware UI. */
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
