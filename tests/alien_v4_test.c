/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Juan Ignacio Antonucci (Juan Jiant) */
/* (v1.4.3) ALIEN's version 5 (eng_alien.c AL_VER 5: the design's composition features, AL_V5) changes nothing a v4
 * station or capture plays (v1.4.7: v4 and v5 alike now play the references' laws, drums, sidechain and pads: the
 * hashes recorded anew, the v4 captures still loaded and kept v4): from power-on, twelve stations of the dial, each made v4 (as v1.4.1 and v1.4.2 made them)
 * before its receiver plays, played on the radio, then kept as captures and played as samples with the radio OFF (a key
 * each, from a place in its song); every sample of the mix hashed. The expected values are the same test built on
 * v1.4.2 (alien2 0b80c6fa), where every station is v4: bit for bit. Also: a v4 capture loaded from a project stays v4.
 *   cc -std=gnu99 -O2 -w -Ibuild/gen -Ifirmware/src -Itests tests/alien_v4_test.c -lm -o build/alien_v4 */
#define UI_TEST_NO_MAIN 1
#include <stdint.h>
#include "ui_test.c"

static int bad;
static void xcheck(int ok, const char *what) { printf("alien_v4: %-96s %s\n", what, ok ? "ok" : "FAIL"); bad += !ok; }
static uint32_t hsh = 2166136261u;
static void blocks(uint32_t n)
{
    int32_t o[CTL * 2];
    for (uint32_t k = 0; k < n; k++) {
        host_ticks += CTL * 24000000u / FS;
        if (!(k & 3u)) math_poll();
        mix_block(o, CTL);
        for (uint32_t i = 0; i < 2u * CTL; i++) hsh = (hsh ^ (uint32_t)o[i]) * 16777619u;
    }
}
int main(void)
{
    static const int16_t DIALS[12] = {-120, -90, -61, -40, -3, 9, 21, 37, 60, 77, 95, 118};
    uint32_t d, h_radio, h_caps, nv5 = 0;
    ui_power_on(); song.sel = 0; trk_live = NTRK; select_engine(ENGI_ALIEN); frame();
    for (d = 1; d < NTRK; d++) trk[d].p[P_MUTE] = 1;
    song.master_q12 = 4096; song.g[G_BPM] = 120;
    al_caps_clear(0);
    for (d = 0; d < 12u; d++) {                         /* the radio: each station v4 before it plays */
        al_gen_t c;
        TSEL->p[P_E0] = DIALS[d]; math_poll();
        nv5 += al_rt[0].g.ver == AL_VER;
        al_rt[0].g.ver = 4u; al_rt[0].g.sum = al_sum(&al_rt[0].g);
        math_poll();
        blocks(500);
        memcpy(&c, &al_rt[0].g, sizeof c);              /* (kept: a capture of a later section, its second bar) */
        c.pos = (uint8_t)(((d % (c.nsec ? c.nsec : 1u)) << 4) | 1u); c.sum = al_sum(&c);
        al_cap_put(0, d, (const uint8_t *)&c);
    }
    h_radio = hsh;
    printf("alien_v4: the radio, 12 stations made v4: hash %08x (%u of them v%u as made now)\n", h_radio, nv5, (unsigned)AL_VER);
    TSEL->p[P_ARATE] = 0; math_poll(); blocks(300);    /* (RADIO OFF: the sampler) */
    for (d = 0; d < 12u; d++) {
        xcheck(al_cap_get(0, d) && al_cap(0, d)->ver == 4u, d ? "  .. kept v4" : "a capture kept v4 (al_cap_put: a v4 stays v4)");
        key_down(white(d)); math_poll();
        blocks(400);
        key_up(white(d)); math_poll();
        blocks(60);
    }
    h_caps = hsh;
    printf("alien_v4: the 12 captures played with the radio OFF: hash %08x\n", h_caps);
    xcheck(h_radio == 0x598E665Au, "the radio: v4 stations bit for bit as recorded (v1.4.9: their starts; v1.4.2's 2c95c6c2)");
    xcheck(h_caps == 0xBB894ADEu, "the captures: v4 captures bit for bit as recorded (v1.4.9: their starts; v1.4.2's 0b464694)");
    printf("alien_v4: %s\n", bad ? "FAILED" : "all passed");
    return bad != 0;
}
