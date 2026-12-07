/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Juan Ignacio Antonucci (Juan Jiant)
 * (v1.4.2) ALIEN WRITE: what an ALIEN part plays, written into the other tracks as steps, sections and rows (ALIEN is
 * the only music generator: GEN's screen, its pieces and MY LOOP are gone; GEN's parts stay for SEQ + SELECT, TRACK
 * GEN and the scenes, its sounds and mix for this). SHIFT + KEEP on an ALIEN part (or HOME + SELECT) opens the card:
 * KNOB 1 SCOPE (SONG: sections A..D and rows, a draft; LOOP: the section now, into the tracks), KNOB 2 ROLES (3 drums
 * bass chords, 4 + the lead, 5 + the arp), KNOB 3 INTO (FREE: empty tracks only; ALL), OCT+ writes, OCT- cancels.
 *
 * It transcribes, it does not compose again: the radio's notes are worked out step by step from the station's 128 B
 * and the song's place, with no randomness (eng_alien.c al_step_ev). A scratch receiver runs the whole song on the main
 * loop (so what keeps a state, the sections' counts, the voicing, the melody's last note, is what the radio had), its
 * events recorded (eng_alien.c al_wx, al_wput) into each section's first four bars (its first appearance): A the verse's
 * kind, B the next kind .. (the intro and the outro as the first's, a fifth kind as the nearest by its progression), a
 * row a section, its tracks muted where the radio's arrangement had the role out. The radio ON: the station playing;
 * OFF: the capture played last (al_rt es). The part's RADIO OFF after: the song's sampler. Main loop only; in the
 * Bluetooth segment (BTAPP_FN), every entry behind bt_hw_seg() */

enum { AW_SONG, AW_LOOP };
static struct { uint8_t tr, scope, roles, into, hot, to[RL_N], pad[1]; } aw = {0xFFu, AW_SONG, 4, 0, 0xFFu, {0}, {0}};   /* (to: the
                                                         * last write's tracks a role) */
/* the styles' GEN genre (alien_comp.c AL_STY's order): the sounds, the kit and the mix GEN gives that genre */
static const uint8_t AW_GI[36] BTAPP_RO = {4, 4, 0, 4, 4, 10, 3, 3, 4, 4, 0, 0, 0, 1, 2, 14, 10, 11, 12, 12, 13, 13, 13, 13,
                                           10, 19, 19, 19, 7, 7, 7, 8, 17, 14, 1, 4};
_Static_assert(sizeof AW_GI == AL_NSTY, "a GEN genre each ALIEN style");
static const uint8_t AW_SC[9] BTAPP_RO = {1, 3, 8, 9, 4, 2, 10, 7, 11};   /* AL_MD's modes as SCALE's (MAJ DOR PHRY ..) */
static const char AW_RN[RL_N][5] BTAPP_RO = {"DRM", "BAS", "CHO", "LEAD", "ARP", "TEX"};
static const uint8_t AW_ROLE[5] BTAPP_RO = {RL_DRUM, RL_BASS, RL_PAD, RL_LEAD, RL_TEX};
static const uint8_t AW_AR[RL_N] BTAPP_RO = {AR_KICK | AR_SNARE | AR_HAT | AR_PERC, AR_BASS, AR_CHORD, AR_LEAD, AR_ARP, AR_ARP};
static uint8_t al_wr_gi;                                /* the genre of the last write (+1; 0 none): the scenes' GEN */

static int aw_free(const track_t *t) { return seq_is_empty(t) && !motion_count(t); }
/* the source: the station playing (RADIO ON) or the capture played last (OFF); 0 none */
static const al_gen_t *aw_src(uint32_t tr)
{
    const al_rt_t *r = &al_rt[tr % NTRK];
    if (trk[tr % NTRK].p[P_ARATE]) return r->init && r->g.used == AL_USED ? &r->g : 0;
    return r->es < AL_NCAP && al_cap_get(tr % NTRK, r->es) ? al_cap(tr % NTRK, r->es) : 0;
}
/* the roles' tracks (to[r]: NTRK none): the drums on a DRUM part first, then empty tracks, then (INTO ALL, SONG) the rest */
BTAPP_FN static uint32_t aw_plan(const al_gen_t *g, uint8_t *to)
{
    uint32_t k, j, n = 0, used = 1u << aw.tr, all = aw.scope == AW_SONG || aw.into;
    for (k = 0; k < RL_N; k++) to[k] = NTRK;
    for (j = 0; j < aw.roles && j < 5u; j++) {
        uint32_t r = AW_ROLE[j], pass, best = NTRK;
        if (r == RL_DRUM && (g->fl & AF_NODRUM)) continue;
        for (pass = 0; pass < 3u && best == NTRK; pass++)
            for (k = 0; k < trk_live && best == NTRK; k++) {
                const track_t *t = &trk[k];
                if (used >> k & 1u || t->eng_req == ENGI_ALIEN) continue;
                if (pass == 0u ? r == RL_DRUM && t->eng_req == ENGI_DRUM && (all || aw_free(t)) : pass == 1u ? aw_free(t) : all) best = k;
            }
        if (best < NTRK) { to[r] = (uint8_t)best; used |= 1u << best; n++; }
    }
    return n;
}
/* a note of len steps at step p of t (the window wl), held by TIEs; one already there (this step's) kept */
BTAPP_FN static void aw_note(track_t *t, uint32_t p, const int32_t *n, uint32_t c, uint32_t vel, uint32_t fl, uint32_t len, uint32_t wl)
{
    step_t *s = &t->step[p];
    if (s->time == ST_NOTE && s->n) return;
    gclear(s);
    gnote(s, n, c, (int32_t)vel, fl);
    dhold(t, p, len - 1u, wl);
}
/* the events of a step (al_wev, al_wn) at step p of the window (wl steps) */
BTAPP_FN static void aw_rec(const al_rx_t *x, const uint8_t *to, uint32_t p, uint32_t wl, uint32_t spb)
{
    uint32_t i, k;
    for (i = 0; i < al_wn; i++) {
        const al_wev_t *e = &al_wev[i];
        uint32_t r = e->k == 0u ? RL_DRUM : e->k == 1u ? RL_BASS : e->k == 2u ? RL_PAD : e->k == 4u ? RL_TEX : RL_LEAD,
                 len = (e->g + spb / 2u) / spb;
        int32_t n[4];
        track_t *t;
        if (to[r] >= NTRK) continue;
        t = &trk[to[r]];
        if (!len) len = 1;
        if (!e->k) {                                    /* a drum: its lane (the crash: the open hat, accented) */
            uint32_t l = e->a == 8u ? 4u : e->a;
            if (l < 8u) gdrum_hit(t, p, l, e->a == 8u ? 120 : (int32_t)e->b, e->b >= 110u || e->a == 8u);
            if (l < 3u && (x->rq >> l & 1u)) glane_rat(&t->step[p], l, 2u);   /* (glitch: again at the half step) */
        } else if (e->k == 2u) {                        /* the chords: the voicing sounding */
            for (k = 0; k < 4u && x->cv[k]; k++) n[k] = x->cv[k];
            if (k) aw_note(t, p, n, k, e->b, 0, len, wl);
        } else { n[0] = e->a; aw_note(t, p, n, 1, e->b, e->f ? SF_SLIDE : 0u, len, wl); }
    }
}
/* the slot (section A..D) of each of the song's sections: the kinds in order of their first appearance, the intro
 * and the outro (and a fifth kind) the slot of the nearest kind by its progression (al_sec_prog), else A */
BTAPP_FN static uint32_t aw_slots(const al_gen_t *g, uint8_t *so, uint8_t *first)
{
    uint8_t ts[SE_N], tk[4];
    uint32_t s, k, n = 0, t;
    for (k = 0; k < SE_N; k++) ts[k] = 0xFFu;
    for (s = 0; s < g->nsec && s < 12u; s++) {
        t = SE_T(g->form[s]) % SE_N;
        if (t == SE_INTRO || t == SE_OUTRO || ts[t] != 0xFFu || n == 4u) continue;
        ts[t] = (uint8_t)n; tk[n] = (uint8_t)t; first[n++] = (uint8_t)s;
    }
    if (!n) { ts[SE_T(g->form[0]) % SE_N] = 0; tk[0] = (uint8_t)(SE_T(g->form[0]) % SE_N); first[0] = 0; n = 1; }
    for (s = 0; s < g->nsec && s < 12u; s++) {
        t = SE_T(g->form[s]) % SE_N;
        so[s] = ts[t];
        if (so[s] == 0xFFu)
            for (so[s] = 0, k = 0; k < n; k++) if (al_sec_prog(tk[k]) == al_sec_prog(t)) { so[s] = (uint8_t)k; break; }
    }
    return n;
}
/* a row: section s's bars from b0 (nb of them), the tracks whose role the radio's arrangement had out muted, DRUM's
 * groups out with them; a slot come again: the drums' and the lead's ARRANGE VAR 1 / 2 */
BTAPP_FN static uint32_t aw_row(uint32_t r, const al_gen_t *g, uint32_t s, uint32_t slot, uint32_t b0, uint32_t nb, const uint8_t *to, uint32_t seen)
{
    scene_t *sc = &song_idx.scene[song_cur][r % CHAIN_ROWS];
    uint32_t lay = 0, b, k, m = 0, gm = 0, var = 0;
    if (r >= CHAIN_ROWS || !nb) return r;
    for (b = b0; b < b0 + nb; b++) lay |= al_layers(g, s, b, (uint32_t)clamp(trk[aw.tr].p[P_E6], 0, 127));
    for (k = 0; k < RL_N; k++)
        if (to[k] < NTRK && !(lay & AW_AR[k])) m |= 1u << to[k];
    if (to[RL_DRUM] < NTRK) {
        gm = (lay & AR_KICK ? 0u : DXG_KICK) | (lay & AR_SNARE ? 0u : DXG_SNARE) | (lay & AR_HAT ? 0u : DXG_HAT) | (lay & AR_PERC ? 0u : DXG_PERC);
        if (gm == DXG_ALL) gm = 0;                      /* (the track muted: its groups as they are) */
        k = to[RL_DRUM];
        if (seen) var |= (RV_MUT1 + ((seen - 1u) & 1u)) << (4u * k);
    }
    if (seen && to[RL_LEAD] < NTRK) var |= (RV_MUT1 + ((seen - 1u) & 1u)) << (4u * to[RL_LEAD]);
    chain_config.row[r].slot = (uint8_t)slot;
    chain_config.row[r].bars = (uint8_t)(nb > CHAIN_BARS ? CHAIN_BARS : nb);
    sc->on = (uint8_t)(1u | ((m >> 3) & 6u));
    sc->mute = (uint8_t)((m & 15u) | gm << 4);
    memcpy(sc->mac, macro_v, sizeof sc->mac);
    song_idx.tsrc[song_cur][r] = 0;
    song_idx.tvar[song_cur][r] = var;
    return r + 1u;
}
/* the sounds by role (GEN's for the style's genre), the mix, the key, the tempo, the space */
BTAPP_FN static void aw_sounds(const al_gen_t *g, const uint8_t *to)
{
    const track_t *src = &trk[aw.tr];
    uint32_t k, m = scale_mask(src) & 0xFFFu, root = g->root % 12u, sc = AW_SC[g->mode % 9u];
    if (m && m != 0xFFFu) { root = (uint32_t)clamp(src->p[P_ROOT], 0, 11); sc = (uint32_t)src->p[P_SCALE]; }   /* (the part's SCALE
                                                         * FOLLOW: its key, the radio's notes in it) */
    memset(&gs, 0, sizeof gs);
    gs.gi = AW_GI[g->sty % AL_NSTY] % NGENRE;
    gmut = GENRE[gs.gi]; gs.g = &gmut;
    gp.seed = (uint16_t)(g->seed % 10000u);
    gs.energy = 20u + (g->energy & 7u) * 10u; gs.complex = 30u + g->wild / 3u; gs.human = 30u * (gmut.human + 30u) / 100u;
    gs.root = (int16_t)root; gs.scale = (int16_t)sc;
    for (k = 0; k < NTRK; k++) gs.role[k] = RL_N;
    for (k = 0; k < RL_N; k++) {
        gs.trk_of[k] = to[k];
        if (to[k] < NTRK) { gs.role[to[k]] = (uint8_t)k; gs.act[k] = 1; }
    }
    if (to[RL_DRUM] < NTRK && trk[to[RL_DRUM]].eng_req != ENGI_DRUM) set_engine_of(&trk[to[RL_DRUM]], ENGI_DRUM);
    gen_voices(0);
    gseed(GS_MIX);
    for (k = 0; k < NTRK; k++)
        if (gs.role[k] < RL_N) {
            track_t *t = &trk[k];
            gen_mix(t, gs.role[k]);
            t->p[P_ROOT] = (int16_t)root; t->p[P_SCALE] = (int16_t)sc;
            t->p[P_CHRD] = 0;
            if (gs.role[k] == RL_BASS) {               /* (the radio's bass lines busier than GEN's: under the drums) */
                t->p[P_SGATE] = (int16_t)clamp(g->bgate, 20, 127);
                t->p[P_LEVEL] = (int16_t)clamp(t->p[P_LEVEL] - 10, 1, 127);
            }
        }
    gen_ott();
    if (!(ui_prefs & PREF_BPM_LOCK)) song.g[G_BPM] = (int16_t)clamp(g->bpm ? g->bpm : 120, 40, 300);
    song.g[G_SWING] = (int16_t)clamp(g->swing, 0, 100);
    song.g[G_RSIZE] = (int16_t)clamp(40 + g->snd[0] / 2 + src->p[P_E7] / 4, 0, 127);
    if (g->fl & AF_PUMP) song.g[G_DUCK] = 60;
    if (g->fl & AF_HEAVY) song.g[G_CLIP] = 50;
    al_wr_gi = (uint8_t)(gs.gi + 1u);
#if FELUCCA_VIS
    vis_gen_set(gp.seed, gs.gi, gs.energy);             /* (visgen) HOME > VIS: the song's recipe (was GEN's) */
#endif
}
/* (v1.4.2, the design's first composition feature) a chorus's (or a drop's) lead with a counter-line a third under it:
 * FUGUE's first head on the lead's track, x1 with it, two degrees down (as GEN's cumbia had it), its section's only (on:
 * 1 before the section is stored, 0 after) */
BTAPP_FN static void aw_third(const al_gen_t *g, uint32_t sec, const uint8_t *to, uint32_t on)
{
    uint32_t t = SE_T(g->form[sec % 12u]);
    fg_set_t *f;
    if (to[RL_LEAD] >= NTRK) return;
    on &= (t == SE_CHORUS || t == SE_DROP) && !seq_is_empty(&trk[to[RL_LEAD]]);   /* (the other sections: none, whatever
                                                         * the track had) */
    f = &fg_set[to[RL_LEAD]][0];
    f->rate = (uint8_t)(on ? 5u : 0u); f->dir = FG_FWD; f->ivl = (int8_t)(on ? -2 : 0);
}
/* (v1.4.2, the design's second) a build's (a pre-chorus's) riser: the DJ FILTER opening over its last bar on the drums'
 * track (gen.c gdjf: a third of the songs, by the seed), its section's only (the window's motion cleared after) */
BTAPP_FN static void aw_rise(const al_gen_t *g, uint32_t sec, const uint8_t *to)
{
    uint32_t t = SE_T(g->form[sec % 12u]);
    if (to[RL_DRUM] < NTRK && (t == SE_BUILD || t == SE_PRE)) gdjf(&trk[to[RL_DRUM]]);
}
/* the write: 0 done; else nothing written (said why) */
BTAPP_FN static int aw_write(void)
{
    al_gen_t g;
    al_rx_t x;
    al_wev_t ev[AL_WEVN];
    uint8_t to[RL_N], so[12], first[4], seen[4] = {0};
    uint32_t tr = aw.tr % NTRK, L, wb, ns, k, cur = 0xFFu, w, cs, steps, spb, r = 0, s, nb, slots = 0, f;
    const al_gen_t *src = aw_src(tr);
    _Static_assert(sizeof x + sizeof ev + sizeof g < 4096u, "ALIEN WRITE's main-stack budget");
    if (!src) { ui_message(trk[tr].p[P_ARATE] ? "NO STATION TO WRITE" : "NO CAPTURE TO WRITE"); return 1; }
    memcpy(&g, src, sizeof g);
    cs = trk[tr].p[P_ARATE] ? (al_rt[tr].rx ? al_rx(al_rt[tr].rx - 1u).sec : 0u) : (uint32_t)g.pos >> 4;   /* LOOP: the section now */
    if (cs >= g.nsec) cs = 0;
    if (!aw_plan(&g, to)) { ui_message("NO FREE TRACK"); return 1; }
    memcpy(aw.to, to, sizeof aw.to);
    if (aw.scope == AW_SONG && song_draft_begin()) return 1;   /* (a draft: the saved song kept; it says why) */
    undo_mark();
    trk[tr].p[P_ARATE] = 0;                             /* (the part the song's sampler now: RADIO OFF, in every section) */
    for (k = 0; k < NTRK; k++)
        if (k != tr && k < trk_live && (aw.scope == AW_SONG || (to[0] == k || to[1] == k || to[2] == k || to[3] == k || to[4] == k || to[5] == k))) {
            load_begin(&trk[k], LOAD_PAT); gclear_all(&trk[k]); motion_clear(&trk[k]); trk[k].p[P_MUTE] = 0; load_end(&trk[k]);
        }
    aw_sounds(&g, to);
    ns = aw_slots(&g, so, first);
    L = g.meter ? g.meter : 16u;
    spb = (uint32_t)(FS * 60u) / (g.bpm ? g.bpm : 120u) / 4u;
    memset(&x, 0, sizeof x);
    al_wev = ev; al_wn = 0; al_wx = &x;
    if (al_prep_f) al_prep_f(&x, &g, 0xFFu);
    al_ladder(&x, &trk[tr], &g);
    x.dens = (uint8_t)clamp(trk[tr].p[P_E6], 0, 127); x.on = 1;
    if (aw.scope == AW_SONG) dice_secs = 0;
    for (steps = 0; steps < 6000u && !x.ended; steps++) {
        uint32_t sec = x.sec % 12u, bars = SE_BARS(g.form[sec]);
        wb = 64u / L < bars ? 64u / L : bars;
        w = aw.scope == AW_SONG ? (so[sec] < ns && first[so[sec]] == sec && x.bar < wb ? so[sec] : 0xFFu) : sec == cs && x.bar < wb ? 0u : 0xFFu;
        if (w != cur) {
            if (cur != 0xFFu && aw.scope == AW_LOOP) break;   /* (LOOP: its window written, the rest not needed) */
            if (cur != 0xFFu) {                         /* a window over: its section; the tracks clear for the next */
                aw_third(&g, first[cur], to, 1);        /* (v1.4.2, design 5.1) a chorus's counter-line */
                aw_rise(&g, first[cur], to);            /* (5.2) a build's riser */
                section_store(cur); dice_secs |= (uint8_t)(1u << cur); slots |= 1u << cur;
                aw_third(&g, first[cur], to, 0);
                for (k = 0; k < RL_N; k++) if (to[k] < NTRK) { load_begin(&trk[to[k]], LOAD_PAT); gclear_all(&trk[to[k]]); motion_clear(&trk[to[k]]); load_end(&trk[to[k]]); }
            }
            if (w != 0xFFu)
                for (k = 0; k < RL_N; k++) if (to[k] < NTRK) trk[to[k]].p[P_SLEN] = (int16_t)(wb * L);
            cur = w;
        }
        al_wn = 0; x.rq = 0;
        al_step_ev(&x, &g, g.kind);
        if (w != 0xFFu) aw_rec(&x, to, x.bar * L + x.stp, wb * L, spb);
        x.rq = 0;
        al_advance(&x, &g);
    }
    if (cur != 0xFFu && aw.scope == AW_SONG) {
        aw_third(&g, first[cur], to, 1);
        aw_rise(&g, first[cur], to);
        section_store(cur); dice_secs |= (uint8_t)(1u << cur); slots |= 1u << cur;
        aw_third(&g, first[cur], to, 0);
    }
    al_wx = 0; al_wn = 0;
    for (k = 0; k < RL_N; k++)
        if (to[k] < NTRK) { pat_sig[to[k]] = steps_sig(&trk[to[k]]); pat_last[to[k]] = 0; }
    if (aw.scope == AW_SONG) {
        f = dice_secs;
        chain_defaults(&chain_config);
        dice_secs = (uint8_t)f;
        for (s = 0; s < g.nsec && s < 12u && r < CHAIN_ROWS; s++) {
            uint32_t t = SE_T(g.form[s]), sl = so[s] < ns && (slots >> so[s] & 1u) ? so[s] : 0u, h;
            nb = SE_BARS(g.form[s]);
            h = (t == SE_INTRO || t == SE_OUTRO) && nb >= 4u ? nb / 2u : nb;   /* (the intro and the outro in two rows:
                                                         * their layers change at the half) */
            r = aw_row(r, &g, s, sl, 0, h, to, seen[sl]);
            if (h < nb) r = aw_row(r, &g, s, sl, h, nb - h, to, seen[sl]);
            if (seen[sl] < 255u) seen[sl]++;
        }
        chain_config.count = (uint8_t)r;
        SONG_END(&chain_config) = SONG_FOREVER;
        ui.song_row = 0;
        section_load(0);
        live.cur = 0;
        live.mode = 1;
    }
    trk[tr].p[P_ARATE] = 0;
    str_cpy(ui.msg2, al_sty_name(g.sty), sizeof ui.msg2);
    ui_say("ALIEN: ", ui.msg2);
    str_cat(ui.msg, " WRITTEN", sizeof ui.msg - str_len(ui.msg));
    str_cpy(ui.msg2, "UNDO: GLO + G4", sizeof ui.msg2);
    ui.force = 1;
    return 0;
}
/* the card: opened (SHIFT + KEEP: part tr; HOME + SELECT: the selected part, an ALIEN one or none) */
static void aw_open(uint32_t tr)
{
    aw.tr = (uint8_t)tr; aw.hot = 0xFFu;
    confirm_open(CF_AL_WRITE, song.sel);
    if (!bt_hw_seg()) seg_missing();
    ui.force = 1;
}
static void aw_close(void) { ui.confirm = 0; ui.force = 1; }
static void aw_knob(uint32_t k, int32_t s)
{
    aw.hot = (uint8_t)k;
    if (k == 0u) aw.scope = (uint8_t)(s > 0 ? AW_LOOP : AW_SONG);
    else if (k == 1u) aw.roles = (uint8_t)clamp((int32_t)aw.roles + (s > 0 ? 1 : -1), 3, 5);
    else if (k == 2u) aw.into = (uint8_t)(s > 0);
    ui.force = 1;
}
/* OCT+: the write (or, no ALIEN part: the selected track an ALIEN part, its radio on) */
static void aw_go(void)
{
    uint32_t play = song.playing || chain_busy() || seq_counting(), ok;
    if (!bt_hw_seg()) { seg_missing(); return; }
    if (aw.tr >= NTRK || trk[aw.tr].eng_req != ENGI_ALIEN) {
        set_engine_of(TSEL, ENGI_ALIEN);
        aw.tr = song.sel;
        ui_message("ALIEN RADIO ON");
        ui.force = 1;
        return;
    }
    if (play && aw.scope == AW_LOOP && chain_busy()) { ui_message("STOP TO WRITE"); return; }
    if (play && aw.scope == AW_SONG) { fm1_irq_off(); seq_stop(); transport_req = 0; fm1_irq_on(); song_poll(); }
    ok = !aw_write();
    if (ok) aw_close();
    if (play && aw.scope == AW_SONG) { if (live.mode) chain_play_ui(); else transport_req = 1; }
}
BTAPP_FN static void aw_cards_bt(void)
{
    static const char *const LB[3] BTAPP_RO = {"SCOPE", "ROLES", "INTO"};
    char v[8];
    uint32_t k;
    for (k = 0; k < 3u; k++) {
        if (k == 1u) { v[0] = (char)('0' + aw.roles); v[1] = 0; }
        else str_cpy(v, k ? (aw.into ? "ALL" : "FREE") : aw.scope ? "LOOP" : "SONG", sizeof v);
        draw_column(k, LB[k], v, "", VAL(k), k == 1u ? (int32_t)(aw.roles - 3u) * 500 : (k ? aw.into : aw.scope) * 1000, ICON_NONE);
    }
    draw_column(3, "", "", "", VAL(3), 0, ICON_NONE);
}
static void aw_cards(void) { if (bt_hw_seg()) aw_cards_bt(); }
/* the card's panel: what it writes, from what, into which tracks */
BTAPP_FN static void aw_panel_bt(void)
{
    char a[40], b[40];
    uint8_t to[RL_N];
    uint32_t k, tr = aw.tr;
    const al_gen_t *g = tr < NTRK && trk[tr].eng_req == ENGI_ALIEN ? aw_src(tr) : 0;
    cv_rect(0, 0, 240, 140, T_BG);
    b[0] = 0;
    if (tr >= NTRK || trk[tr].eng_req != ENGI_ALIEN) {
        str_cpy(a, "ADD ALIEN RADIO ON T", sizeof a); fmt_cat(a, (int32_t)song.sel + 1); str_cat(a, "?", 2);
    } else if (!g) str_cpy(a, trk[tr].p[P_ARATE] ? "NO STATION TO WRITE" : "NO CAPTURE TO WRITE", sizeof a);
    else {
        if (trk[tr].p[P_ARATE]) { str_cpy(a, "WRITE ", sizeof a); str_cat(a, al_sty_name(g->sty), sizeof a - 6u); str_cat(a, " TO TRACKS?", sizeof a - str_len(a)); }
        else { str_cpy(a, "WRITE CAPTURE W", sizeof a); fmt_cat(a, (int32_t)al_rt[tr].es + 1); str_cat(a, "?", 2); }
        aw_plan(g, to);
        for (k = 0; k < RL_N; k++)
            if (to[k] < NTRK) {
                if (b[0]) str_cat(b, " ", 2);
                str_cat(b, "T", 2); fmt_cat(b, (int32_t)to[k] + 1); str_cat(b, " ", 2); str_cat(b, AW_RN[k], 5);
            }
        if (!b[0]) str_cpy(b, "NO FREE TRACK", sizeof b);
    }
    cv_text_in(0, 40, 240, &AF_S, a, T_TEXT, T_BG);
    cv_text_in(0, 64, 240, &AF_X, b, T_THEME, T_BG);
    dlg_button(4, 100, 76, 34, "OCT -", "CANCEL", 0, T_BG, &AF_M);   /* (v1.4.3, look F: the answers as the dialogs', the
                                                         * one that acts the bigger box) */
    dlg_button(84, 100, 152, 34, "OCT +", g ? "WRITE" : "ADD", 1, T_BG, &AF_M);
}
static void aw_panel(void) { if (bt_hw_seg()) aw_panel_bt(); }
static uint32_t aw_sig(void) { return (uint32_t)aw.scope * 7u + aw.roles * 31u + aw.into * 131u + aw.hot * 977u + aw.tr * 7919u + trk[aw.tr % NTRK].p[P_ARATE] * 104729u; }
/* (eng_alien.c al_poll: SHIFT + KEEP) */
static void al_write_open(uint32_t tr) { aw_open(tr); }
static void (*const al_write_f)(uint32_t tr) = al_write_open;
