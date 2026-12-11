/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Juan Ignacio Antonucci (Juan Jiant)
 * (v1.4.8, the owner) HOME's mini generator: an idea on every track, its patterns SEQ > EUCLID's, its sounds and its mix
 * GEN's. On HOME, OCT+ held (half a second) throws a new idea, OCT- held goes back to the one before (OCT+ / OCT- tapped:
 * the octave as ever, when let go). A muted track is kept as it is (its part, its sound, the kit if it is a kit's; a
 * kept melodic part's key the idea's), the others thrown: T1 the bass, T2 the drums, T3 .. T5 the chords, the melody
 * and the arp (their order the seed's), T6 the percussion. The drums a DRUM-W factory kit, each lane EUCLID's HITS /
 * STEPS / ROTATE and the kit's ACCENT / GHOST / RATCHET / VARY; the melodic tracks EUCLID's ROLE (BASS CHORDS MELODY
 * ARP) on one key and SCL > HARMONY's progression (the genre's, the mode taking it), each its sound GEN's for the role
 * (WAVE, MATH, HIVE) and GEN's mix (gen_mix, the OTT); the tempo in the genre's range. All from one seed: the same seed
 * and the same muted tracks, the same idea, byte for byte (tests/minigen_test.c). The first idea of a run keeps the
 * music before it as UNDO's point (project.c undo_mark: GLO + G4 brings it back); OCT- walks back the last eight seeds,
 * then that music. Playing, the transport stops, the idea is written, it plays again from its top (as the ALIEN radio's
 * songs). Main loop only; the writer in the second code segment (C2_FN: mg_go asks bt_hw_seg() first) */

static struct { uint16_t h[8]; uint8_t n, hold, b, ug; uint32_t t0; } mg __attribute__((section(".bss.minigen")));
                                                        /* (h: the run's seeds, n of them; hold: OCT down on HOME, 1
                                                         * armed, 2 done; b: which; ug: undo_gen after the run's last
                                                         * step, another UNDO point since ends the run; t0: since) */
static const uint8_t MG_EUR[RL_N] C2_RO = {0, 2, 1, 0, 3, 0};      /* a role's EUCLID ROLE (MELODY CHORDS BASS ARP) */
static const uint8_t MG_CTR[RL_N] C2_RO = {0, 50, 60, 70, 64, 0};  /* .. its register */
static const uint8_t MG_SC[8] C2_RO = {1, 2, 3, 4, 7, 8, 9, 11};   /* the modes of seven, named on the card */
static const char MG_SN[8][9] C2_RO = {"MAJOR", "MINOR", "DORIAN", "MIXOLYD", "HARM MIN", "PHRYGIAN", "LYDIAN", "MEL MIN"};

/* a kit's lanes (KICK SNARE CLAP HATC HATO TOM RIM BELL) as EUCLID's: the kick 3 .. 5 of 16, the backbeat, the hats
 * 4 .. 16 (four: the offbeats), the open hat now and then; the clap, the tom, the rim and the bell sometimes, over 6 8 12
 * or 16 steps (the pattern their least common length); perc (T6): only those four, one at least */
C2_IN static void mg_kit(eu_t *e, uint32_t perc)
{
    static const uint8_t HC[4] C2_RO = {4, 8, 8, 16}, NS[4] C2_RO = {6, 8, 12, 16};
    uint32_t l, h, n, r, any = 0;
    for (l = 0; l < NLANE; l++) {
        n = 16u; h = r = 0;
        if (l == 0u) h = perc ? 0u : gch(40) ? 4u : (uint32_t)grr(3, 5);
        else if (l == 1u) { if (!perc) { h = 2; r = 4; } }
        else if (l == 3u) { if (!perc) { h = HC[gr() & 3u]; r = h == 4u ? 2u : 0u; } }
        else if (l == 4u) { if (!perc && gch(40)) { h = (uint32_t)grr(1, 3); r = 2; } }
        else if (gch(perc ? 60u : 30u) || (perc && l == NLANE - 1u && !any)) {
            n = NS[gr() & 3u]; h = (uint32_t)grr(1, (int32_t)(n / 3u)); r = gr() % n; any = 1;
        }
        e->l[l].h = (uint8_t)h; e->l[l].n = (uint8_t)n; e->l[l].r = (uint8_t)r;
    }
    e->m[0] = (uint8_t)(gch(60) ? grr(20, 70) : 0);    /* ACCENT GHOST RATCHET VARY */
    e->m[1] = (uint8_t)(gch(50) ? grr(10, 50) : 0);
    e->m[2] = (uint8_t)(gch(35) ? grr(10, 40) : 0);
    e->m[3] = (uint8_t)grr(0, 40);                      /* (up to 50: one cycle, no turns) */
}
/* a melodic role's EUCLID: HITS a role's, STEPS 16, CONTOUR RANGE MOTIF VARY (the chords held, VARY 25 at least) */
C2_IN static void mg_mel(eu_t *e, uint32_t r)
{
    static const uint8_t HL[RL_N] C2_RO = {0, 3, 2, 4, 6, 0}, HH[RL_N] C2_RO = {0, 7, 5, 9, 16, 0};
    e->role = MG_EUR[r]; e->ctr = MG_CTR[r];
    e->l[0].n = 16; e->l[0].h = (uint8_t)grr(HL[r], HH[r]); e->l[0].r = (uint8_t)(gr() & 3u);
    e->m[0] = (uint8_t)(gr() % 7u);
    e->m[1] = (uint8_t)grr(3, r == RL_LEAD ? 9 : 6);
    e->m[2] = (uint8_t)(r == RL_LEAD ? gr() % 5u : 0u);
    e->vary = (uint8_t)grr(r == RL_PAD ? 25 : 0, 45);
}
/* the idea of seed s on every live track not muted; card: its line ("124 BPM  D DORIAN", 24 B) */
C2_FN static void mg_make(uint32_t s, char *card)
{
    uint32_t k, r, live = trk_live < NTRK ? trk_live : NTRK, keep = 0, kit = 0, kk = 0, sc, root, hp = 0, pr, kp, a, b, m, c;
    int16_t ok[NTRK][OT_N];
    uint8_t ro[NTRK];
    memset(&gs, 0, sizeof gs);
    gp.seed = (uint16_t)(s % 10000u);
    gseed(GS_PICK);
    gs.gi = gi_pick(gr());
    gmut = GENRE[gs.gi]; gs.g = &gmut; gs.hx = gmut.hx;
    gs.energy = (uint32_t)grr(35, 80); gs.complex = (uint32_t)grr(25, 75); gs.human = 30u * (gmut.human + 30u) / 100u;
    root = gr() % 12u; sc = gmut.scale[gr() % 4u];
    sc = sc == SC_MPEN || sc == SC_BLUE ? SC_DOR : sc == SC_PEN ? SC_MAJ : sc;
    if (sc >= NELEM(SCALE_MASK) || __builtin_popcount(SCALE_MASK[sc] & 0xFFFu) != 7 || sc == 10u) sc = SC_MIN;
    for (k = 0; k < live; k++)
        if (trk[k].p[P_MUTE]) {
            keep |= 1u << k; kit |= drum_track(&trk[k]) != 0;   /* (a kept kit: the section's kit stays) */
            if (!drum_track(&trk[k]) && trk[k].p[P_SCALE] > 0 && !kk) { root = (uint32_t)trk[k].p[P_ROOT] % 12u; sc = (uint32_t)trk[k].p[P_SCALE]; kk = 1; }
        }
    gs.root = (int16_t)root; gs.scale = (int16_t)sc;
    m = SCALE_MASK[sc % NELEM(SCALE_MASK)] & 0xFFFu;
    for (a = 0, c = 0; c < 12u && a < 7u; c++) if (m >> c & 1u) gs.sc[a++] = (uint8_t)c;
    pr = gr() % 3u;
    for (a = 0; a < 3u && !hp && __builtin_popcount(m) == 7; a++)   /* the harmony: the genre's progression the mode takes */
        if (PROG[gmut.prog[(pr + a) % 3u]].n > 1u && gprog_ok(&PROG[gmut.prog[(pr + a) % 3u]])) hp = gmut.prog[(pr + a) % 3u] + 1u;
    song.g[G_HPROG] = (int16_t)(hp ? hp : PR_ONE + 1u);
    song.g[G_HLEN] = (int16_t)(2u + (gr() & 1u));       /* (a chord a bar, or two) */
    song.g[G_HSKIP] = 0;
    hm_load();
    if (!(ui_prefs & PREF_BPM_LOCK)) song.g[G_BPM] = (int16_t)clamp(grr(gmut.bpm_lo, gmut.bpm_hi), 80, 150);
    song.g[G_SWING] = (int16_t)gmut.swing;
    a = gr() % 3u; b = (a + 1u + (gr() & 1u)) % 3u;     /* T3 .. T5: the chords, the melody, the arp in the seed's order */
    kp = gr() % DX_NPRE_GEN;                             /* (v1.8.1: the kits before REF KIT) */
    for (k = 0; k < NTRK; k++) {
        static const uint8_t R3[3] C2_RO = {RL_PAD, RL_LEAD, RL_ARP};
        ro[k] = (uint8_t)(k == 0u ? RL_BASS : k == 1u ? RL_DRUM : k == 2u ? R3[a] : k == 3u ? R3[b] : k == 4u ? R3[3u - a - b] : RL_TEX);
        gs.role[k] = RL_N;
        if (k >= live || (keep >> k & 1u)) continue;
        r = ro[k] == RL_TEX ? RL_DRUM : ro[k];
        gs.role[k] = (uint8_t)r;
        if (!gs.act[r]) gs.trk_of[r] = (uint8_t)k;
        gs.act[r] = 1;
    }
    memcpy(ok, ott_v, sizeof ok);
    gseed(GS_SOUND);
    for (k = 0; k < live; k++) {                        /* the sounds, each from a clean part */
        track_t *t = &trk[k];
        if (gs.role[k] >= RL_N) continue;
        r = ro[k];
        load_begin(t, LOAD_SOUND | LOAD_PAT);
        motion_clear(t); track_defaults(t); gclear_all(t); lyr_set(k, ""); ott_put(k, 0);   /* (gclear_all: no note left under
                                                         * a rest or a tie: the same bytes a seed) */
        duck_dp[k] = 0; cru_v[k] = 0; clay[k][CL_ON] = 0; memset(fg_set[k], 0, sizeof fg_set[k]);
        if (gs.role[k] == RL_DRUM) {
            set_engine_of(t, ENGI_DRUM); apply_preset_to(t, kp);
            if (!kit) { dx_kit_load(kp); kit = 1; }
        } else {
            gen_sound(t, r, r == RL_BASS ? gmut.snd[GP_BASS] : r == RL_PAD ? gmut.snd[GP_CHORDS] : r == RL_LEAD ? gmut.snd[GP_LEAD] : gmut.snd[GP_ARP]);
            t->p[P_ROOT] = (int16_t)root; t->p[P_SCALE] = (int16_t)sc;
        }
        load_end(t);
    }
    gseed(GS_DRUMS);
    for (k = 0; k < live; k++) {                        /* the patterns: EUCLID's (its page shows them, to turn on) */
        track_t *t = &trk[k];
        eu_t *e = &eu[k];
        if (gs.role[k] >= RL_N) continue;
        memset(e, 0, sizeof *e);
        e->on = 1; e->seed = e->prev = (uint16_t)((s * 40503u + k * 7919u) | 1u); e->a.n = 16; e->a.h = 4;
        load_begin(t, LOAD_PAT);
        if (gs.role[k] == RL_DRUM) { mg_kit(e, ro[k] == RL_TEX); eu_drums(t, e, 0); }
        else { mg_mel(e, ro[k]); eu_melody(k, t, e); }
        load_end(t);
        e->sg = steps_sig(t); pat_sig[k] = ~e->sg; pat_last[k] = 0;
        eu_anchor(k);
    }
    gseed(GS_MIX);
    for (k = 0; k < live; k++)
        if (gs.role[k] < RL_N) {
            gen_mix(&trk[k], gs.role[k]);
            if (ro[k] == RL_TEX) trk[k].p[P_LEVEL] = (int16_t)(trk[k].p[P_LEVEL] - 12);   /* (the percussion under the kit) */
        }
    gen_ott();
    for (k = 0; k < NTRK; k++) if (gs.role[k] >= RL_N) memcpy(ott_v[k], ok[k], sizeof ok[k]);   /* (a kept track's OTT) */
    fmt_int(card, song.g[G_BPM]);
    str_cat(card, " BPM  ", 7); str_cat(card, N_NOTE[root % 12u], 3); str_cat(card, " ", 2);
    for (a = 0; a < 8u && MG_SC[a] != sc; a++) {}
    str_cat(card, a < 8u ? MG_SN[a] : PN_AT(N_SCALE, sc % 16u), 9);
}
/* OCT+ (up) or OCT- held on HOME: the next idea, or the one before (1 done) */
static void mg_go(uint32_t up) __attribute__((noinline));   /* (a gate: tools/build.py C2_GATES) */
static void mg_go(uint32_t up)
{
    char c[24], t[12];
    uint32_t play = song.playing || seq_counting(), s;
    if (!bt_hw_seg()) { seg_missing(); return; }
    if (chain_busy()) { (void)song_busy_say(); return; }
    if (mg.ug != undo_gen) mg.n = 0;                    /* (a dice, a load, an UNDO since: a new run) */
    if (!up && !mg.n) { ui_message("NO IDEA BEFORE"); return; }
    if (play) { fm1_irq_off(); seq_stop(); transport_req = 0; fm1_irq_on(); song_poll(); }
    if (!up && mg.n == 1u) {                            /* the music before the ideas */
        mg.n = 0;
        if (undo_do()) ui_message("NOTHING TO UNDO");
        else big_say("YOUR SONG", "");
    } else {
        if (up) {
            if (!mg.n) undo_mark();                     /* (its UNDO point: the music before; it empties the run) */
            if (mg.n == 8u) for (s = 1; s < 8u; s++) mg.h[s - 1u] = mg.h[s];
            else mg.n++;
            mg.h[mg.n - 1u] = (uint16_t)(rng() | 1u);
        } else mg.n--;
        c[0] = 0;
        mg_make(mg.h[mg.n - 1u], c);
        str_cpy(t, "IDEA 0", sizeof t); fmt_cat(t, (int32_t)mg.n);   /* (8 at most) */
        big_say(t, c);
    }
    mg.ug = undo_gen;
    if (play) transport_req = 1;
    ui.force = 1;
}
/* the OCT keys on HOME (ui_input.c): b pressed, 1 taken (its tap the octave when let go, held the idea) */
static int mg_arm(uint32_t b)
{
    if (!ui.home || ui.menu || ui.confirm || fm1_in.notes) return 0;
    if (mg.hold) { mg.hold = 0; return 0; }             /* (the other one too: both, the octave back to 0) */
    mg.hold = 1; mg.b = (uint8_t)b; mg.t0 = fm1_ms;
    return 1;
}
static void mg_tick(void)
{
    if (!((fm1_in.buttons >> panel.btn[mg.b]) & 1u)) {
        if (mg.hold == 1u) oct_key(mg.b, 1u << panel.btn[mg.b ^ 1u]);   /* (a tap: the octave; B_OCTDN B_OCTUP 12 13) */
        mg.hold = 0;
    } else if (mg.hold == 1u && fm1_ms - mg.t0 >= 500u) {
        mg.hold = 2;
        if (ui.home && !ui.menu && !ui.confirm) mg_go(mg.b == B_OCTUP);
    }
}
