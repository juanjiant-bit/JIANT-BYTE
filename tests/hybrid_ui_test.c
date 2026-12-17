/* SPDX-License-Identifier: GPL-3.0-only
 * Included after the UI host harness by tests/run_hybrid_ui.sh. */
#include <assert.h>

int main(void)
{
    unsigned i, pages = 0;
    trk[0].engine = trk[0].eng_req = ENGI_HYBRID;
    trk[0].p[P_E0] = 4;
    assert(!strcmp(track_desc(&trk[0], P_E0)->label, "PATCH"));
    assert(!strcmp(desc_nm(track_desc(&trk[0], P_E0), 4), "RAMAS"));
    assert(!strcmp(track_desc(&trk[0], P_E5)->label, "CABLE"));
    for (i = 0; i < NPAGES; ++i)
        if (PAGES[i].scope == SC_ENGINE && PAGES[i].fam == FAM_EDIT && page_visible(i))
            ++pages;
    assert(pages >= 2);
    assert(favorite_set(ENGI_HYBRID, 4, 1));
    assert(favorite_has(ENGI_HYBRID, 4));
    assert(favorite_set(ENGI_HYBRID, 4, 0));
    assert(!favorite_has(ENGI_HYBRID, 4));
    puts("HYBRID firmware UI: OK");
    return 0;
}
