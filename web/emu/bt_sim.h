/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Juan Ignacio Antonucci (Juan Jiant) */
/* (SWARM) the emulator's simulated swarm (what bt.c fl_bt_step wrote on the device while FUNC's bt() read it: v1.4.8,
 * the emulator's own table now, its devices' advertisements below feed SWARM's synth), made from a seed and the time alone. Three devices drifting
 * near and far, each at its own period (4 .. 12 s, a triangle), the third coming and going (gone one 7 s in five);
 * hand >= 0: the first device held at that closeness (0..32767, the editor's slider: the hand over the antenna) */
#define FL_BTN 4u
static struct { uint32_t id[FL_BTN]; uint16_t px[FL_BTN], near; uint8_t n; } fl_bt;
static void bt_sim(uint32_t seed, uint32_t ms, int32_t hand)
{
    uint32_t i, n = 0, nr = 0;
    for (i = 0; i < FL_BTN; i++) {
        uint32_t h = fvm_hash(seed * 0x9E3779B1u + i * 0x85EBCA77u + 1u), per = 4000u + h % 8000u,
                 ph = (uint32_t)(((uint64_t)((ms + (h >> 12)) % per) << 16) / per), px;
        int on = i < 2u || (i == 2u && (ms / 7000u + (h >> 20)) % 5u != 0u);
        px = ph < 32768u ? ph : 65535u - ph;           /* (0 .. 32767: far, near, far) */
        if (i == 0u && hand >= 0)
            px = (uint32_t)(hand > 32767 ? 32767 : hand);
        fl_bt.id[i] = on ? h | 1u : 0u;
        fl_bt.px[i] = (uint16_t)(on ? px : 0u);
        n += (uint32_t)on;
        nr = on && px > nr ? px : nr;
    }
    fl_bt.near = (uint16_t)nr;
    fl_bt.n = (uint8_t)n;
}
/* (v1.3b7, SWARM) the same devices' advertisements, as the radio's interrupt hands them to the app (eng_input.c
 * bt_air_tap: the header, the address, a few AD bytes; the RSSI levels, lower nearer): each device every 100 .. 400 ms
 * (its own clock: SWARM's rhythm), its level from its closeness; ch 37 .. 39. Only while a part plays SWARM does the
 * synth hear them (bt_air_tap) */
static void bt_sim_adv(uint32_t seed, uint32_t ms, int32_t hand)
{
    uint32_t i;
    (void)hand;
    for (i = 0; i < FL_BTN; i++) {
        uint32_t h = fvm_hash(seed * 0x9E3779B1u + i * 0x85EBCA77u + 1u), per = 100u + (h >> 8) % 300u, lv, k;
        uint8_t p[16];
        if (!fl_bt.id[i] || (ms + (h >> 4)) % per)
            continue;
        lv = 100u - (uint32_t)fl_bt.px[i] / 512u;      /* (bt.c: closeness (100 - lv) * 512) */
        p[0] = 0x00; p[1] = 14;
        for (k = 2; k < 8u; k++)
            p[k] = (uint8_t)(h >> (k * 4u)) ^ (uint8_t)(i * 37u + k);
        p[8] = 2; p[9] = 0x01; p[10] = 0x06;            /* (flags) */
        p[11] = 4; p[12] = 0xFF; p[13] = i == 0u ? 0x4C : i == 1u ? 0x06 : 0xE0; p[14] = 0x00; p[15] = (uint8_t)ms;   /* (a
                                                         * manufacturer each: the families of eng_input.c SW_FAM) */
        bt_air_tap(p, 16, (lv / 2u) | (lv - lv / 2u) << 8, 37u + i % 3u);
    }
}
