/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Juan Ignacio Antonucci (Juan Jiant) */
/* (flash) Tables of the main loop's kept packed in the image, each one packed block (tools/bzblk.py, the generators
 * check each by unpacking it; LZ4 until flashfree): the bass archetypes' steps (gen_bass.h BA_STEP_Z), the drum maps' lanes
 * (gen_drum_maps.h GM_LANE_Z), DRONE CLAY's gestures' help (clay_how.h CLAY_HOW_Z). gz_get gives the table asked for,
 * unpacked by the boot's own boot_bz into one buffer of the pool that the last one asked for shares: the same bytes
 * the table had. Only the main loop reads them (none is a table an interrupt reaches: tools/size_fns.py isr_reach,
 * build.py's layout records them 'n'), and every reader takes what it needs before it asks for another */
#pragma once
#include <stdint.h>
#include "boot_bz.h"
#define GZ_MAX 1485u                                    /* (the largest: CLAY_HOW_N, funcbank) */
static uint8_t gz_buf[GZ_MAX] __attribute__((section(".pool"), aligned(4)));
static const uint8_t *gz_cur __attribute__((section(".bss.gz")));   /* (the block unpacked there; out of the merged statics) */
static __attribute__((noinline)) const uint8_t *gz_get(const uint8_t *z, uint32_t n)
{
    if (gz_cur != z) boot_bz(z, gz_buf, gz_buf + n);
    gz_cur = z;
    return gz_buf;
}
