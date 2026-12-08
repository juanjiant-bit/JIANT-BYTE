/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Juan Ignacio Antonucci (Juan Jiant) */
/* DRUM-X's ACOUST (ADD15, KIT 4 KNOB 1) was retired in V10.6o. A project saved with it set carries its 'D' 'A' block
 * (between the EQ's and SCENE's in the FUNC tail): it still loads, the value skipped and every block after it read as
 * stored; a project saved now never writes the block. (v1.5.0) SCL > SCENE retired: an older project's 'S' 'C'
 * block (SCENE ON, its roles) read past, the tracks and every block after it as stored, never written again. KIT 4
 * keeps the KEY MAP (KNOB 2) and stays a DRUM page.
 *   cc -O1 -w -Wno-implicit-function-declaration -Ibuild/gen -Ifirmware/src tests/acoustic_store_test.c -lm */
#define UI_TEST_NO_MAIN 1
#include "ui_test.c"
/* where the delay's R TIME block ('D' 'R' 5, the first after the old ACOUST and SCENE) sits in a packed store (0: none) */
static uint32_t dr_at(const project_store_t *st)
{
    uint32_t i;
    for (i = 68u; i + 3u <= PROJC_PFX_OFF; i++)
        if (st->raw[i] == 'D' && st->raw[i + 1u] == 'R' && st->raw[i + 2u] == 5u)
            return i;
    return 0;
}
int main(void)
{
    static project_t q, r;
    static project_store_t store, old;
    static const uint8_t OLD[6] = {'S', 'C', 1, 0x20, 0x01, 0x00};   /* SCENE ON, T2 ARP, T3 CHORD */
    uint32_t at, sum, bad = 0, page;
    ui_power_on();
    project_capture(&q);
    q.g[G_DRTIM] = 5;
    bad += check("a project packs", proj_pack(&store, &q));
    at = dr_at(&store);
    bad += check("its R TIME block found", at != 0u);
    bad += check("saving writes no SCENE block before it", at < 6u || store.raw[at - 6u] != 'S' || store.raw[at - 5u] != 'C');
    /* the same project as one saved with SCENE ON: 'S' 'C' .. before R TIME, the rest 6 bytes on */
    old = store;
    memmove(old.raw + at + 6u, old.raw + at, PROJC_PFX_OFF - at - 6u);
    memcpy(old.raw + at, OLD, sizeof OLD);
    sum = proj_hash(old.raw, PROJ_STORE_SIZE - 4u); memcpy(old.raw + PROJ_STORE_SIZE - 4u, &sum, 4);
    bad += check("an old project with SCENE ON loads", proj_import(&r, &old, sizeof old));
    bad += check(".. R TIME after the skipped block read as stored", r.g[G_DRTIM] == 5);
    bad += check(".. its kit and its tracks as stored", !memcmp(r.dx, q.dx, sizeof q.dx) && !memcmp(r.t, q.t, sizeof q.t));
    bad += check(".. and saved again, no SCENE block", proj_pack(&store, &r) && (at = dr_at(&store)) != 0u &&
                 (store.raw[at - 6u] != 'S' || store.raw[at - 5u] != 'C'));
    set_engine_of(TSEL, ENGI_DRUM);
    for (page = 0; page < NPAGES; page++) if (str_eq(PAGES[page].title, "KIT 4")) break;
    bad += check("KIT 4 is reachable only on DRUM", page < NPAGES && page_visible(page));
    ui.home = 0; ui.page = page;
    TSEL->p[P_DKEYMODE] = 0;
    dx_kit3_knob(1, 1);
    bad += check("KIT 4 knob 2 edits the KEY MAP", TSEL->p[P_DKEYMODE] == 1);
    dx_kit3_knob(0, 64);
    bad += check("KIT 4 knob 1 does nothing", TSEL->p[P_DKEYMODE] == 1);
    TSEL->p[P_DKEYMODE] = 0;
    set_engine_of(TSEL, ENGI_ANALOG);
    bad += check("KIT 4 hidden on other engines", !page_visible(page));
    bad += check("ADD kept at engine 13; no SAMPLE engine", ENGINES[13] == &ENG_ADD && eng_gone(ENGI_SAMPLE));
    printf("ACOUST retired: %s\n", bad ? "FAILED" : "passed");
    return !!bad;
}
