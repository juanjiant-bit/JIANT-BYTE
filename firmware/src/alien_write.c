/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Juan Ignacio Antonucci (Juan Jiant)
 * (v1.4.2) ALIEN WRITE: what an ALIEN part plays, written into the other tracks as steps, sections and rows (ALIEN is
 * the only music generator: GEN's screen, its pieces and MY LOOP are gone; GEN's parts stay for SEQ + SELECT, TRACK
 * GEN and the scenes, its sounds and mix for this). SHIFT + KEEP on an ALIEN part (or HOME + SELECT) opens the card:
 * KNOB 1 SCOPE (SONG: sections A..D and rows, a draft; LOOP: the section now, into the tracks), KNOB 2 ROLES (3 drums
 * bass chords, 4 + the lead, 5 + the arp), KNOB 3 INTO (FREE: empty tracks only; ALL), (v1.4.3) KNOB 4 SOUND (ALIEN: the
 * style's own sounds, else the station's timbre; GEN: GEN's for the style's genre), OCT+ writes, OCT- cancels.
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
static struct { uint8_t tr, scope, roles, into, hot, to[RL_N], snd; } aw = {0xFFu, AW_SONG, 4, 0, 0xFFu, {0}, 0};   /* (to: the
                                                         * last write's tracks a role; snd: KNOB 4 SOUND, 0 ALIEN 1 GEN) */
/* the styles' GEN genre (alien_comp.c AL_STY's order): the sounds, the kit and the mix GEN gives that genre */
static const uint8_t AW_GI[36] BTAPP_RO = {4, 4, 0, 4, 4, 10, 3, 3, 4, 4, 0, 0, 0, 1, 2, 14, 10, 11, 12, 12, 13, 13, 13, 13,
                                           10, 19, 19, 19, 7, 7, 7, 8, 17, 14, 1, 4};
_Static_assert(sizeof AW_GI == AL_NSTY, "a GEN genre each ALIEN style");
static const uint8_t AW_SC[9] BTAPP_RO = {1, 3, 8, 9, 4, 2, 10, 7, 11};   /* AL_MD's modes as SCALE's (MAJ DOR PHRY ..) */
static const char AW_RN[RL_N][5] BTAPP_RO = {"DRM", "BAS", "CHO", "LEAD", "ARP", "ARP"};   /* (the texture's track: the arp's) */
static const uint8_t AW_ROLE[5] BTAPP_RO = {RL_DRUM, RL_BASS, RL_PAD, RL_LEAD, RL_TEX};
static const uint8_t AW_AR[RL_N] BTAPP_RO = {AR_KICK | AR_SNARE | AR_HAT | AR_PERC, AR_BASS, AR_CHORD, AR_LEAD, AR_ARP, AR_ARP};
static uint8_t al_wr_gi;                                /* the genre of the last write (+1; 0 none): the scenes' GEN */
/* (v1.4.3, design 4) SOUND ALIEN: the style's own sound a role (drums bass chords lead texture: a nibble each, 0 none), one
 * of 15 the slice's references played (tests/alien_slice.c); a pitched role with none: WAVE on the station's own timbre
 * (its table's formula at its POS: the radio's sound goes on in the tracks); the drums with none: GEN's kit */
enum { AWS_DRUM, AWS_WAVE, AWS_HIVE, AWS_WARP };
#define AWS(e, p) (uint8_t)((e) << 5 | (p))
static const uint8_t AW_SND[15] BTAPP_RO = {
    AWS(AWS_DRUM, 8), AWS(AWS_DRUM, 1), AWS(AWS_WAVE, 4), AWS(AWS_WAVE, 11), AWS(AWS_WAVE, 8), AWS(AWS_WARP, WW_XOR3),
    AWS(AWS_WARP, WW_OCT3), AWS(AWS_WAVE, 14), AWS(AWS_WAVE, 15), AWS(AWS_WAVE, 7), AWS(AWS_HIVE, 4), AWS(AWS_HIVE, 7),
    AWS(AWS_HIVE, 8), AWS(AWS_WAVE, 9), AWS(AWS_WAVE, 13)};   /* 1 BREAKS 2 909 CLUB (DRUM-W); 3 SUB BASS 4 808 BOOM 5 REESE
                                                         * 6 XOR3 7 OCT3 (WAVE's WARPs) 8 MORPH PAD 9 GLASS PAD 10 FORMANT;
                                                         * 11 CHELO 12 TANPURA 13 ABISMO (HIVE); 14 ACID BASS 15 SWEEP PAD */
#undef AWS
#define AWO(d, b, c, l, t) {(uint8_t)((d) | (b) << 4), (uint8_t)((c) | (l) << 4), (uint8_t)(t)}
static const uint8_t AW_SO[36][3] BTAPP_RO = {   /* (AL_STY's order) */
    AWO(0, 0, 13, 11, 15), AWO(0, 0, 15, 11, 9), AWO(0, 12, 13, 0, 0), AWO(0, 12, 8, 0, 0),   /* DEEP AMBIENT AMBIENT DRONE CHANT */
    AWO(0, 0, 8, 0, 9), AWO(0, 0, 0, 0, 0), AWO(0, 0, 0, 0, 0), AWO(2, 0, 0, 0, 0),           /* DREAM POP SYNTH POP DISCO HOUSE */
    AWO(2, 3, 8, 0, 0), AWO(0, 3, 0, 0, 0), AWO(2, 3, 8, 0, 0), AWO(2, 0, 0, 0, 9),           /* DEEP HOUSE DUB DUB TECHNO MINIMAL */
    AWO(2, 14, 9, 0, 0), AWO(2, 4, 0, 0, 0), AWO(2, 3, 0, 0, 0), AWO(0, 14, 0, 0, 0),         /* TECHNO HARD TECHNO GABBER EBM */
    AWO(2, 4, 0, 0, 0), AWO(1, 3, 0, 0, 0), AWO(1, 5, 8, 10, 0), AWO(1, 4, 8, 10, 0),         /* ELECTRO BREAKBEAT D&B BREAKCORE */
    AWO(1, 3, 9, 0, 0), AWO(1, 6, 0, 7, 0), AWO(0, 6, 0, 7, 0), AWO(1, 0, 0, 0, 0),           /* DRILL N BASS IDM GLITCH WEIRD BEAT */
    AWO(0, 0, 0, 0, 0), AWO(0, 4, 0, 0, 0), AWO(0, 3, 0, 0, 0), AWO(0, 0, 0, 0, 0),           /* CHIP HIP HOP LO-FI JAZZ */
    AWO(0, 0, 0, 0, 0), AWO(0, 0, 0, 11, 0), AWO(0, 0, 0, 0, 0), AWO(0, 4, 0, 0, 0),          /* BOSSA FOLK CUMBIA REGGAETON */
    AWO(0, 4, 0, 0, 0), AWO(0, 0, 13, 0, 0), AWO(0, 0, 13, 0, 0), AWO(0, 0, 13, 0, 12)};      /* PHONK INDUSTRIAL NOISE WALL FIELD */
#undef AWO
_Static_assert(sizeof AW_SO / sizeof AW_SO[0] == AL_NSTY, "ALIEN's sounds: a row each style");
static const uint8_t AW_TF[16] BTAPP_RO = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 14, 8, 1};   /* the station's formulas
                                                         * (alien_comp.c AT_*) as WAVE's (SINTR's place; ORGAN: ODD, EP: FM2) */
static const uint8_t AW_WP[RL_N] BTAPP_RO = {0, 4, 2, 3, 20, 20};   /* the role's WAVE under the station's timbre (its
                                                         * envelope, filter, sub): SUB BASS, SAW PAD, SYNC LEAD, FM PLUCK */

static int aw_free(const track_t *t) { return seq_is_empty(t) && !motion_count(t); }
/* the source: the station playing (RADIO ON) or the capture played last (OFF); 0 none */
static const al_gen_t *aw_src(uint32_t tr)
{
    const al_rt_t *r = &al_rt[tr % NTRK];
    if (trk[tr % NTRK].p[P_ARATE]) return r->init && r->g.used == AL_USED ? &r->g : 0;
    return r->es < AL_NCAP && al_cap_get(tr % NTRK, r->es) ? al_cap(tr % NTRK, r->es) : 0;
}
/* (v1.4.3) the roles the station plays somewhere in its song (AR_*: its arrangement at the part's DENSITY; the answers
 * on the arp's voice) */
BTAPP_FN static uint32_t aw_plays(const al_gen_t *g)
{
    uint32_t s, b, m = al_answers(g) ? AR_ARP : 0u, d = (uint32_t)clamp(trk[aw.tr % NTRK].p[P_E6], 0, 127);
    for (s = 0; s < g->nsec && s < 12u; s++)
        for (b = 0; b < SE_BARS(g->form[s]); b++) m |= al_layers(g, s, b, d);
    return m;
}
static uint8_t aw_miss[2];                              /* (v1.4.3) the last plan's roles asked but not written (bit j: AW_ROLE[j]):
                                                         * [0] the station has none, [1] no track for it */
/* the roles' tracks (to[r]: NTRK none): the drums on a DRUM part first, then empty tracks, then (INTO ALL, SONG) the rest;
 * (v1.4.3) a role the station never plays none (its track for the next role) */
BTAPP_FN static uint32_t aw_plan(const al_gen_t *g, uint8_t *to)
{
    uint32_t k, j, n = 0, used = 1u << aw.tr, all = aw.scope == AW_SONG || aw.into, has = aw_plays(g);
    for (k = 0; k < RL_N; k++) to[k] = NTRK;
    aw_miss[0] = aw_miss[1] = 0;
    for (j = 0; j < aw.roles && j < 5u; j++) {
        uint32_t r = AW_ROLE[j], pass, best = NTRK;
        if (!(has & AW_AR[r])) { aw_miss[0] |= (uint8_t)(1u << j); continue; }
        for (pass = 0; pass < 3u && best == NTRK; pass++)
            for (k = 0; k < trk_live && best == NTRK; k++) {
                const track_t *t = &trk[k];
                if (used >> k & 1u || t->eng_req == ENGI_ALIEN) continue;
                if (pass == 0u ? r == RL_DRUM && t->eng_req == ENGI_DRUM && (all || aw_free(t)) : pass == 1u ? aw_free(t) : all) best = k;
            }
        if (best < NTRK) { to[r] = (uint8_t)best; used |= 1u << best; n++; }
        else aw_miss[1] |= (uint8_t)(1u << j);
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
    if (x->cut) {                                       /* (v1.4.3) a cut (5.5's, a glitch's): the radio silent, the steps
                                                         * too (what holds into them let go) */
        for (k = 0; k < RL_N; k++) if (to[k] < NTRK && trk[to[k]].step[p].time == ST_TIE) gclear(&trk[to[k]].step[p]);
        return;
    }
    for (i = 0; i < al_wn; i++) {
        const al_wev_t *e = &al_wev[i];
        uint32_t r = e->k == 0u ? RL_DRUM : e->k == 1u ? RL_BASS : e->k == 2u ? RL_PAD : e->k == 4u ? (to[RL_TEX] < NTRK ? RL_TEX : RL_LEAD) : RL_LEAD,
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
    for (k = 0; k < n; k++)                             /* (v1.4.3, 5.6) a chorus (a drop) come again: its window the
                                                         * second's (the arp in, the lead an octave up, a ghost more) */
        for (s = first[k] + 1u; s < g->nsec && s < 12u; s++)
            if (SE_T(g->form[s]) == tk[k] && al_again(g, s) && al_moment(g, s) == al_moment(g, first[k])) { first[k] = (uint8_t)s; break; }
                                                        /* (its moment the first's: a choir's, an ambient one's, the same) */
    return n;
}
/* a row: section s's bars from b0 (nb of them), the tracks whose role the radio's arrangement had out muted, DRUM's
 * groups out with them; a slot come again: the drums' and the lead's ARRANGE VAR 1 / 2 */
BTAPP_FN static uint32_t aw_row(uint32_t r, const al_gen_t *g, uint32_t s, uint32_t slot, uint32_t b0, uint32_t nb, const uint8_t *to, uint32_t seen,
                                uint32_t ag)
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
    if (to[RL_LEAD] < NTRK && (ag ? !al_again(g, s) : seen))   /* (v1.4.3: the slot a chorus come again's: the first
                                                         * one's lead an octave down, ARRANGE's OCT-; the rest as written) */
        var |= (ag ? RV_OCTD : RV_MUT1 + ((seen - 1u) & 1u)) << (4u * to[RL_LEAD]);
    chain_config.row[r].slot = (uint8_t)slot;
    chain_config.row[r].bars = (uint8_t)(nb > CHAIN_BARS ? CHAIN_BARS : nb);
    sc->on = (uint8_t)(1u | ((m >> 3) & 6u));
    sc->mute = (uint8_t)((m & 15u) | gm << 4);
    memcpy(sc->mac, macro_v, sizeof sc->mac);
    song_idx.tsrc[song_cur][r] = 0;
    song_idx.tvar[song_cur][r] = var;
    return r + 1u;
}
/* (v1.4.3) a role's sound with SOUND ALIEN: the style's (AW_SO), else (pitched) WAVE on the station's own table */
BTAPP_FN static void aw_sound(track_t *t, const al_gen_t *g, uint32_t r)
{
    uint32_t i = r < RL_ARP ? r : 4u, o = (uint32_t)AW_SO[g->sty % AL_NSTY][i >> 1] >> ((i & 1u) * 4u) & 15u, k = i ? i - 1u : 0u, c, e;
    if (!o && r == RL_DRUM) return;                     /* (GEN's kit) */
    c = o ? AW_SND[o - 1u] : (uint32_t)AWS_WAVE << 5 | AW_WP[r % RL_N];
    e = c >> 5;
    set_engine_of(t, e == AWS_DRUM ? ENGI_DRUM : e == AWS_HIVE ? ENGI_HIVE : ENGI_WAVE);
    apply_preset_to(t, e == AWS_WARP ? 0u : c & 31u);
    if (e == AWS_WARP) { t->p[P_E2] = (int16_t)(c & 31u); t->p[P_E3] = 0; }
    if (!o) {                                           /* (the station's: A and B its formula, POS its place) */
        t->p[P_E0] = t->p[P_E4] = (int16_t)AW_TF[g->tim[k] & 15u];
        t->p[P_E1] = (int16_t)(g->tpos[k] & 127u); t->p[P_E2] = WW_OFF; t->p[P_E3] = 0; t->p[P_E5] = 0; t->p[P_E7] = 0;   /* (no
                                                         * SUB: the station's table alone) */
        if (r == RL_BASS) t->p[P_LEVEL] = (int16_t)clamp(t->p[P_LEVEL] - 8, 1, 127);   /* (its formula brighter than a sub:
                                                         * louder at the level; gen_mix keeps the trim) */
    }
}
/* (v1.4.7, the owner: "very far from the references; at their level") what the radio plays, written: the drums on the
 * references' laws (DRUM-W's CURVE: SWEEP the one swept sine to ~45 Hz, SNAP, METAL; the kick's lane at the law's end,
 * no CLICK, gabber's DRIVE), their sidechain (CUBE: R a third of a beat; the bass 80 %, the pads 70 %, the lead and the
 * arp 40 % down at each kick); with SOUND ALIEN the ports' stations' bass ref06's XOR3 (its station's own table: the
 * chopped ones' lead OCT3), their pads long and far (slow, the reverb). The brushes' kit and the drumless as before */
BTAPP_FN static void aw_ports(const al_gen_t *g)
{
    uint32_t k, law = !(g->fl & AF_NODRUM) && g->kit % 10u != 6u;
    uint8_t c[4] = {0, 0, 0, 0}, kk[2] = {0, 0};
    if (law) {
        memset(duck_dp, 0, sizeof duck_dp);
        song.g[G_DUCK] = 0;
        c[0] = (uint8_t)(g->kit % 10u == 9u ? 0u : 64u); c[1] = 100;   /* (breakcore's kick its kit's: the deep long one
                                                         * its reference has, 53 -> 48 Hz) */ c[2] = 110; c[3] = (uint8_t)clamp(5011 / (int32_t)(g->bpm ? g->bpm : 120u), 22, 62);
        kk[1] = (uint8_t)(g->fl2 & F2_GABBER ? 80u : 0u);
        dx_kit[DV_KICK].a[DXP_PITCH] = dx_kit[DV_KICK].b[DXP_PITCH] = 7; dx_kit[DV_KICK].a[DXP_PMOD] = dx_kit[DV_KICK].b[DXP_PMOD] = 0;
        song.g[G_DREL] = 30;
        dw_crv_set(c); dw_kck_set(kk);
    }
    for (k = 0; k < NTRK && law; k++) {
        track_t *t = &trk[k];
        uint32_t r = gs.role[k];
        if (r >= RL_N || r == RL_DRUM) continue;
        duck_dp[k] = (uint8_t)(r == RL_BASS ? 81u : r == RL_PAD ? 71u : 41u);
        if (aw.snd || !AL_EXT(g) || t->eng_req != ENGI_WAVE || t->p[P_E2] != WW_OFF) continue;
        if (r == RL_BASS) { t->p[P_E2] = WW_XOR3; t->p[P_E3] = 0; t->p[P_VOICE] = V_MONO; t->p[P_LEVEL] = (int16_t)clamp(t->p[P_LEVEL] + 12, 1, 127); }   /* (XOR3 under
                                                         * the table's level: up to it, still 3 dB under the drums) */
        else if (r == RL_LEAD && (g->fl2 & F2_CHOPS)) { t->p[P_E2] = WW_OCT3; t->p[P_E3] = 0; t->p[P_VOICE] = V_MONO; }
    }
    for (k = 0; k < NTRK; k++)
        if (gs.role[k] == RL_PAD && AL_PAD(g)) {
            trk[k].p[P_REV] = (int16_t)clamp(trk[k].p[P_REV], 96, 127); trk[k].p[P_ATK] = (int16_t)clamp(trk[k].p[P_ATK], 60, 127);
            trk[k].p[P_REL] = (int16_t)clamp(trk[k].p[P_REL], 80, 127);
            trk[k].p[P_LEVEL] = (int16_t)clamp(trk[k].p[P_LEVEL] - 10, 1, 127);   /* (far: under the drums and the bass) */
        }
}
/* the sounds by role (GEN's for the style's genre; v1.4.3 SOUND ALIEN: then ALIEN's own), the mix, the key, the tempo,
 * the space */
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
    if (!aw.snd)
        for (k = 0; k < NTRK; k++) if (gs.role[k] < RL_N) aw_sound(&trk[k], g, gs.role[k]);
    gseed(GS_MIX);
    for (k = 0; k < NTRK; k++)
        if (gs.role[k] < RL_N) {
            track_t *t = &trk[k];
            gen_mix(t, gs.role[k]);
            t->p[P_ROOT] = (int16_t)root; t->p[P_SCALE] = (int16_t)sc;
            t->p[P_CHRD] = 0;
            if (gs.role[k] == RL_BASS) {               /* (the radio's bass lines busier than GEN's: under the drums) */
                t->p[P_SGATE] = (int16_t)clamp(g->bgate, 20, 127);
                t->p[P_LEVEL] = (int16_t)clamp(t->p[P_LEVEL] - (aw.snd ? 10 : 18), 1, 127);   /* (v1.4.3 SOUND ALIEN: its
                                                         * basses heavier, 808 SUB REESE, the station's table: 8 more) */
            }
        }
    gen_ott();
    if (!(ui_prefs & PREF_BPM_LOCK)) song.g[G_BPM] = (int16_t)clamp(g->bpm ? g->bpm : 120, 40, 300);
    song.g[G_SWING] = (int16_t)clamp(g->swing, 0, 100);
    song.g[G_RSIZE] = (int16_t)clamp(40 + g->snd[0] / 2 + src->p[P_E7] / 4, 0, 127);
    if (al_fx_f) al_fx_f(g, aw.tr, 1);                  /* (v1.4.7) the song's FX, as the radio's */
    aw_ports(g);                                        /* (v1.4.7) the references' laws and sidechain */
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
/* (v1.4.3, design 5.2's macro ramp) a build's (a pre-chorus's) filter opening on the pitched tracks: their CUT from 40
 * under where it is to where it is over the window (a ramp of automation; a row's scene holds one macro value) */
BTAPP_FN static void aw_ramp(const al_gen_t *g, uint32_t sec, const uint8_t *to, uint32_t wl)
{
    uint32_t t = SE_T(g->form[sec % 12u]), k;
    if (t != SE_BUILD && t != SE_PRE) return;
    for (k = RL_PAD; k < RL_N; k++) {
        track_t *x = &trk[to[k] % NTRK];
        if (to[k] >= NTRK || seq_is_empty(x)) continue;
        (void)motion_set_event(x, 0, P_FCUT, (int16_t)clamp(x->p[P_FCUT] - 40, 0, 127));
        if (!motion_set_event(x, wl - 1u, P_FCUT, x->p[P_FCUT])) motion.event[motion.count - 1u].value ^= (int16_t)(1 << 13);
    }
}
/* (v1.4.3, 5.3) the written tracks' key up (or down) sm semitones, their notes with it (nt) or not (the drums as they are) */
BTAPP_FN static void aw_shift(const uint8_t *to, int32_t sm, uint32_t nt)
{
    uint32_t k, i, j;
    for (k = RL_BASS; k < RL_N; k++) {
        track_t *t = &trk[to[k] % NTRK];
        if (to[k] >= NTRK || drum_track(t)) continue;
        for (i = 0; i < NSTEP && nt; i++) for (j = 0; j < t->step[i].n && j < 4u; j++) t->step[i].note[j] = (uint8_t)clamp(t->step[i].note[j] + sm, 0, 127);
        t->p[P_ROOT] = (int16_t)((t->p[P_ROOT] + 12 + sm) % 12);
    }
}
/* a window over: its section stored (the counter-line, the riser, the ramp with it), the lifted chorus's too (ls: the
 * slot whose last chorus is lifted, ns the slot it takes); the slots stored */
BTAPP_FN static uint32_t aw_store(const al_gen_t *g, uint32_t cur, const uint8_t *first, const uint8_t *to, uint32_t ls, uint32_t ns, uint32_t wl)
{
    uint32_t up = al_lift(g, first[cur]);               /* (the window itself the lifted chorus: the others from it, down) */
    aw_third(g, first[cur], to, 1);                     /* (v1.4.2, design 5.1) a chorus's counter-line */
    aw_rise(g, first[cur], to);                         /* (5.2) a build's riser */
    aw_ramp(g, first[cur], to, wl);                     /* (v1.4.3, 5.2) its filter ramp */
    if (up && cur == ls) aw_shift(to, 2, 0);            /* (its notes the radio's lifted ones: the key with them) */
    section_store(up && cur == ls ? ns : cur);
    if (cur == ls) { aw_shift(to, up ? -2 : 2, 1); section_store(up ? cur : ns); }
    aw_third(g, first[cur], to, 0);
    return 1u << cur | (cur == ls ? 1u << ns : 0u);
}
/* the write: 0 done; else nothing written (said why) */
BTAPP_FN static int aw_write(void)
{
    al_gen_t g;
    al_rx_t x;
    al_wev_t ev[AL_WEVN];
    uint8_t to[RL_N], so[12], first[4], seen[4] = {0};
    uint32_t tr = aw.tr % NTRK, L, wb, wl = 16u, ns, k, cur = 0xFFu, w, cs, steps, spb, r = 0, s, nb, slots = 0, f, ls = 0xFFu;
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
    for (s = 0; s < g.nsec && s < 12u && ns < 4u && !x.follow && aw.scope == AW_SONG; s++)   /* (v1.4.3, 5.3) the last chorus
                                                         * lifted: its slot's (the radio's key: the part's SCALE none) */
        if (al_lift(&g, s) && SE_T(g.form[s]) == SE_CHORUS) ls = so[s];
    if (aw.scope == AW_SONG) dice_secs = 0;
    for (steps = 0; steps < 6000u && !x.ended; steps++) {
        uint32_t sec = x.sec % 12u, bars = SE_BARS(g.form[sec]);
        wb = 64u / L < bars ? 64u / L : bars;
        w = aw.scope == AW_SONG ? (so[sec] < ns && first[so[sec]] == sec && x.bar < wb ? so[sec] : 0xFFu) : sec == cs && x.bar < wb ? 0u : 0xFFu;
        if (w != cur) {
            if (cur != 0xFFu && aw.scope == AW_LOOP) break;   /* (LOOP: its window written, the rest not needed) */
            if (cur != 0xFFu) {                         /* a window over: its section; the tracks clear for the next */
                slots |= aw_store(&g, cur, first, to, ls, ns, wl);
                for (k = 0; k < RL_N; k++) if (to[k] < NTRK) { load_begin(&trk[to[k]], LOAD_PAT); gclear_all(&trk[to[k]]); motion_clear(&trk[to[k]]); load_end(&trk[to[k]]); }
            }
            if (w != 0xFFu) {
                for (wl = wb * L, k = 0; k < RL_N; k++) if (to[k] < NTRK) trk[to[k]].p[P_SLEN] = (int16_t)wl;
                x.fst = 1;                              /* (v1.4.9, the owner: "they start with their transients, easier to
                                                         * sequence") its first step: the kick and the chord struck */
            }
            cur = w;
        }
        al_wn = 0; x.rq = 0;
        al_step_ev(&x, &g, g.kind);
        if (w != 0xFFu) aw_rec(&x, to, x.bar * L + x.stp, wb * L, spb);
        x.rq = 0;
        al_advance(&x, &g);
    }
    if (cur != 0xFFu && aw.scope == AW_SONG) slots |= aw_store(&g, cur, first, to, ls, ns, wl);
    if (aw.scope == AW_SONG) dice_secs = (uint8_t)slots;
    al_wx = 0; al_wn = 0;
    for (k = 0; k < RL_N; k++)
        if (to[k] < NTRK) { pat_sig[to[k]] = steps_sig(&trk[to[k]]); pat_last[to[k]] = 0; }
    if (aw.scope == AW_SONG) {
        f = dice_secs;
        chain_defaults(&chain_config);
        dice_secs = (uint8_t)f;
        for (s = 0; s < g.nsec && s < 12u && r < CHAIN_ROWS; s++) {
            uint32_t t = SE_T(g.form[s]), sl = so[s] < ns && (slots >> so[s] & 1u) ? so[s] : 0u, h, ag = al_again(&g, first[sl]);
            if (sl == ls && (slots >> ns & 1u) && al_lift(&g, s)) sl = ns;    /* (v1.4.3, 5.3) the last chorus (the outro after it): lifted */
            nb = SE_BARS(g.form[s]);
            h = (t == SE_INTRO || t == SE_OUTRO) && nb >= 4u ? nb / 2u : nb;   /* (the intro and the outro in two rows:
                                                         * their layers change at the half) */
            r = aw_row(r, &g, s, sl, 0, h, to, seen[sl], ag);
            if (h < nb) r = aw_row(r, &g, s, sl, h, nb - h, to, seen[sl], ag);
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
    else aw.snd = (uint8_t)(s > 0);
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
    static const char *const LB[4] BTAPP_RO = {"SCOPE", "ROLES", "INTO", "SOUND"};
    char v[8];
    uint32_t k;
    for (k = 0; k < 4u; k++) {
        if (k == 1u) { v[0] = (char)('0' + aw.roles); v[1] = 0; }
        else str_cpy(v, k == 3u ? (aw.snd ? "GEN" : "ALIEN") : k ? (aw.into ? "ALL" : "FREE") : aw.scope ? "LOOP" : "SONG", sizeof v);
        draw_column(k, LB[k], v, "", VAL(k), k == 1u ? (int32_t)(aw.roles - 3u) * 500 : (k == 3u ? aw.snd : k ? aw.into : aw.scope) * 1000, ICON_NONE);
    }
}
static void aw_cards(void) { if (bt_hw_seg()) aw_cards_bt(); }
/* (v1.4.3) the card's third line: why a role asked for is not written (the last plan's): NO LEAD/ARP ON THIS STATION (its
 * song never plays them), else NO TRACK FOR LEAD/ARP (TRACKS 4: MENU > TRACKS 6 gives two more) */
BTAPP_FN static void aw_why(char *c)
{
    uint32_t j, m = aw_miss[0] ? aw_miss[0] : aw_miss[1];
    c[0] = 0;
    if (!m) return;
    str_cpy(c, aw_miss[0] ? "NO " : "NO TRACK FOR ", 40);
    for (j = 0; j < 5u; j++)
        if (m >> j & 1u) { if (c[str_len(c) - 1u] != ' ') str_cat(c, "/", 40 - str_len(c)); str_cat(c, AW_RN[AW_ROLE[j]], 40 - str_len(c)); }
    str_cat(c, aw_miss[0] ? " ON THIS STATION" : trk_live < NTRK ? " (TRACKS 6)" : "", 40 - str_len(c));
}
/* the card's panel: what it writes, from what, into which tracks */
BTAPP_FN static void aw_panel_bt(void)
{
    char a[40], b[40], c[40];
    uint8_t to[RL_N];
    uint32_t k, tr = aw.tr;
    const al_gen_t *g = tr < NTRK && trk[tr].eng_req == ENGI_ALIEN ? aw_src(tr) : 0;
    cv_rect(0, 0, 240, 140, T_BG);
    b[0] = c[0] = 0;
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
        aw_why(c);
    }
    cv_text_in(0, 40, 240, &AF_S, a, T_TEXT, T_BG);
    cv_text_in(0, 64, 240, &AF_X, b, T_THEME, T_BG);
    if (c[0]) cv_text_in(0, 82, 240, &AF_X, c, T_MID, T_BG);   /* (v1.4.5: why a role is missing, quiet, above the
                                                         * answers) */
    dlg_button(16, 100, 80, 35, "OCT-", "CANCEL", 0, T_BG, &AF_M);   /* (v1.4.3: the answers as the dialogs', the one that
                                                         * acts an ACCENT pill) */
    dlg_button(100, 100, 124, 35, "OCT+", g ? "WRITE" : "ADD", 1, T_BG, &AF_M);
}
static void aw_panel(void) { if (bt_hw_seg()) aw_panel_bt(); }
static uint32_t aw_sig(void) { return (uint32_t)aw.scope * 7u + aw.roles * 31u + aw.into * 131u + aw.snd * 3571u + aw.hot * 977u + aw.tr * 7919u + trk[aw.tr % NTRK].p[P_ARATE] * 104729u; }
/* (eng_alien.c al_poll: SHIFT + KEEP) */
static void al_write_open(uint32_t tr) { aw_open(tr); }
static void (*const al_write_f)(uint32_t tr) = al_write_open;
