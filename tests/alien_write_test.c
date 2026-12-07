/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Juan Ignacio Antonucci (Juan Jiant) */
/* (v1.4.2) ALIEN WRITE (alien_write.c): the radio written into the tracks.
 *   - what is written is what the radio played: stations played from their start through the whole song, every event
 *     the receiver fired (tests/alien_test.c's trace: the drums' lanes, the bass, the chords, the arp, the lead and the
 *     sung notes) inside a section's window (its first appearance's first four bars) found on its slot's tracks (95 %
 *     at least, each station);
 *   - with the part's SCALE every written note in it; the same station written twice: the same bytes;
 *   - a capture with the radio OFF: the same as its station written with the radio ON;
 *   - rows 16 at most, every track's LEN 64 at most; a draft (the saved song untouched); UNDO (GLO + G4) the tracks back;
 *   - LOOP + FREE never touches a track with steps; the part's RADIO OFF after; its message;
 *   - the card: SHIFT + KEEP opens it (an ALIEN part), HOME + SELECT on a part that is none offers ALIEN, OCT- cancels,
 *     OCT+ writes
 *   cc -std=gnu99 -O2 -w -Ibuild/gen -Ifirmware/src -Itests tests/alien_write_test.c -lm -o build/alien_write */
#define UI_TEST_NO_MAIN 1
#include <stdint.h>
typedef struct { uint8_t sec, bar, stp, r, a; } aw_tr_t;
static aw_tr_t aw_trace[24000];
static uint32_t aw_tn, aw_ton;
static const void *aw_wxp;
#define AL_TRACE(x, r, a, b) aw_trace_put((x), (r), (a), (b))
static void aw_trace_put(const void *x, uint32_t r, uint32_t a, uint32_t b);
#include <string.h>
#include "ui_test.c"

static int bad;
static void xcheck(int ok, const char *what) { printf("alien_write: %-96s %s\n", what, ok ? "ok" : "FAIL"); bad += !ok; }
static void aw_trace_put(const void *xv, uint32_t r, uint32_t a, uint32_t b)
{
    const al_rx_t *x = (const al_rx_t *)xv;
    (void)b;
    if (!aw_ton || x == al_wx || aw_tn >= sizeof aw_trace / sizeof aw_trace[0] || r == 21u || r == 30u || x->cut) return;   /* (v1.4.3:
                                                         * a cut's steps silent, nothing heard: none written) */
    aw_trace[aw_tn++] = (aw_tr_t){x->sec, (uint8_t)x->bar, (uint8_t)x->stp, (uint8_t)r, (uint8_t)a};
}
static void blocks(uint32_t n)
{
    int32_t o[CTL * 2];
    for (uint32_t k = 0; k < n; k++) {
        host_ticks += CTL * 24000000u / FS;
        if (!(k & 3u)) math_poll();
        mix_block(o, CTL);
    }
}
static void part_sc(int32_t dial, int32_t sc, int32_t root)   /* T1 ALIEN at the dial (its SCALE), from its song's start, the
                                                         * others empty */
{
    ui_power_on(); song.sel = 0;
    trk_live = NTRK;
    select_engine(ENGI_ALIEN);
    TSEL->p[P_E0] = (int16_t)dial; TSEL->p[P_SCALE] = (int16_t)sc; TSEL->p[P_ROOT] = (int16_t)root;
    for (uint32_t k = 1; k < NTRK; k++) { trk[k].p[P_MUTE] = 1; load_begin(&trk[k], LOAD_PAT); gclear_all(&trk[k]); load_end(&trk[k]); }
    song.master_q12 = 4096;
    al_rt[0].init = 0;                                  /* (the station anew from its start: no dial turned) */
    for (uint32_t k = 0; k < 400u && (!al_rt[0].init || al_rt[0].start); k++) blocks(1);
    aw_tn = 0;
}
static void part(int32_t dial) { part_sc(dial, 0, 0); }
/* the steps of the window: does the written track hold event e? */
static int aw_has(const aw_tr_t *e, const uint8_t *to, uint32_t L)
{
    uint32_t r = e->r < 8u ? RL_DRUM : e->r == 16u ? RL_BASS : e->r == 17u ? RL_PAD : e->r == 18u && to[RL_TEX] < NTRK ? RL_TEX : RL_LEAD, p = e->bar * L + e->stp, j;
    const step_t *s;
    if (to[r] >= NTRK) return -1;
    s = &trk[to[r]].step[p];
    if (s->time != ST_NOTE) return 0;
    if (e->r < 8u) return s->hit >> e->r & 1u;
    if (e->r == 17u) return s->n > 0;
    for (j = 0; j < s->n; j++) if (s->note[j] == e->a) return 1;
    return e->r == 20u || e->r == 19u;                  /* (the lead and the singer on one track: either's) */
}
int main(void)
{
    static const int32_t DIALS[] = {-120, -77, -40, -3, 21, 37, 60, 95, 118, 5, -60, 77};
    uint32_t d, k, i, good_all = 1, slen_ok = 1, rows_ok = 1, nin = 0, nout = 0, tot = 0, hit = 0, seen_sl = 0;
    char w[120];
    /* what the radio played is what is written */
    for (d = 0; d < sizeof DIALS / sizeof DIALS[0]; d++) {
        al_gen_t g;
        uint8_t to[sizeof aw.to], so[12], first[4];
        uint32_t L, ns, t0 = 0, h0 = 0, steps = 0;
        aw_ton = 1;
        part_sc(DIALS[d], 2, (int32_t)(d % 12u));       /* (a SCALE: the radio and the tracks in it) */
        memcpy(&g, &al_rt[0].g, sizeof g);
        if (g.used != AL_USED || !al_rt[0].rx) { xcheck(0, "a station tuned"); continue; }
        for (k = 0; k < g.nsec; k++) steps += SE_BARS(g.form[k]) * (g.meter ? g.meter : 16u);
        steps = steps * ((uint32_t)(FS * 60u) / (g.bpm ? g.bpm : 120u) / 4u) / CTL;   /* (the song's blocks) */
        blocks(steps - steps / 50u);                    /* (its end: not the next song's start) */
        aw_ton = 0;
        if (!aw_tn || aw_trace[0].sec) printf("alien_write: the trace from section %u\n", aw_trace[0].sec);
        aw.tr = 0; aw.scope = AW_SONG; aw.roles = 5; aw.into = 1;
        memcpy(&al_rt[0].g, &g, sizeof g);              /* (the song just heard, not the next one the radio went on to) */
        TSEL->p[P_ARATE] = 1;
        if (aw_write()) { xcheck(0, "written"); continue; }
        memcpy(to, aw.to, sizeof to);
        ns = aw_slots(&g, so, first);
        L = g.meter ? g.meter : 16u;
        for (k = 0; k < ns; k++) {
            uint32_t sec = first[k], wb = 64u / L < SE_BARS(g.form[sec]) ? 64u / L : SE_BARS(g.form[sec]);
            section_load(k);
            for (i = 0; i < NTRK; i++) slen_ok &= trk[i].p[P_SLEN] <= 64;
            for (i = 0; i < aw_tn; i++) {
                const aw_tr_t *e = &aw_trace[i];
                int r;
                if (e->sec != sec || e->bar >= wb || (e->r == 16u && 0)) continue;
                if (aw_trace[i].r < 8u && e->r == 9u) continue;
                r = aw_has(e, to, L);
                if (r < 0) continue;
                if (!r && getenv("AW_DBG")) printf("  miss sec %u bar %u stp %u r %u a %u (slot %u) step time %u n %u note %u hit %02x\n", e->sec, e->bar, e->stp, e->r, e->a, k,
                    trk[to[e->r < 8u ? RL_DRUM : e->r == 16u ? RL_BASS : e->r == 17u ? RL_PAD : e->r == 18u ? RL_TEX : RL_LEAD]].step[e->bar * L + e->stp].time,
                    trk[to[e->r < 8u ? RL_DRUM : e->r == 16u ? RL_BASS : e->r == 17u ? RL_PAD : e->r == 18u ? RL_TEX : RL_LEAD]].step[e->bar * L + e->stp].n,
                    trk[to[e->r < 8u ? RL_DRUM : e->r == 16u ? RL_BASS : e->r == 17u ? RL_PAD : e->r == 18u ? RL_TEX : RL_LEAD]].step[e->bar * L + e->stp].note[0],
                    trk[to[e->r < 8u ? RL_DRUM : e->r == 16u ? RL_BASS : e->r == 17u ? RL_PAD : e->r == 18u ? RL_TEX : RL_LEAD]].step[e->bar * L + e->stp].hit);
                t0++; h0 += (uint32_t)r;
            }
            for (i = 1; i < NTRK; i++) {                /* (in the part's scale) */
                uint32_t m = scale_mask(&trk[i]) & 0xFFFu, j, q;
                if (drum_track(&trk[i]) || !m || m == 0xFFFu) continue;
                for (j = 0; j < NSTEP; j++)
                    for (q = 0; trk[i].step[j].time == ST_NOTE && q < trk[i].step[j].n; q++)
                        { nin++; nout += !(m >> ((trk[i].step[j].note[q] + 12u - (uint32_t)trk[i].p[P_ROOT]) % 12u) & 1u);
                          if (getenv("AW_DBG") && !(m >> ((trk[i].step[j].note[q] + 12u - (uint32_t)trk[i].p[P_ROOT]) % 12u) & 1u)) printf("  off: dial %d slot %u T%u (role %u) step %u note %u\n", (int)DIALS[d], k, i + 1u, gs.role[i], j, trk[i].step[j].note[q]); }
            }
            seen_sl |= 1u << k;
        }
        rows_ok &= chain_config.count >= 1u && chain_config.count <= CHAIN_ROWS;
        snprintf(w, sizeof w, "%-12s dial %4d: %u sections in %u slots, %u rows; %u of %u events of the windows written", al_sty_name(g.sty),
                 (int)DIALS[d], g.nsec, ns, chain_config.count, h0, t0);
        xcheck(t0 >= 8u && h0 * 100u >= t0 * 95u, w);
        tot += t0; hit += h0;
        good_all &= TSEL->p[P_ARATE] == 0 && live.mode == 1u && song_draft;
    }
    printf("alien_write: every station: %u of %u events (%.1f %%)\n", hit, tot, tot ? hit * 100.0 / tot : 0.0);
    xcheck(good_all, "after a write: the part's RADIO OFF, the song mode, a draft (the saved song untouched)");
    xcheck(slen_ok, "every track's LEN 64 steps at most (odd meters: whole bars)");
    xcheck(rows_ok, "a row a section, 16 at most");
    printf("alien_write: with the part's SCALE: %u of %u written notes off it (the radio's own: the bass's fifth under a chord off the key)\n", nout, nin);
    xcheck(nin > 500u && nout * 100u <= nin, "with the part's SCALE the written notes in it (99 %: as the radio played them)");
    /* deterministic; UNDO; the capture with the radio OFF */
    {
        uint32_t s1[NTRK], s2[NTRK];
        al_gen_t c;
        part(37);
        trk[2].step[5].time = ST_NOTE; trk[2].step[5].n = 1; trk[2].step[5].note[0] = 61; trk[2].step[5].vel = 99;
        s1[2] = steps_sig(&trk[2]);
        aw.tr = 0; aw.scope = AW_SONG; aw.roles = 4; aw.into = 1;
        xcheck(!aw_write(), "ALIEN WRITE: a song (dial 37, 4 roles)");
        xcheck(!strncmp(ui.msg, "ALIEN: ", 7) && strstr(ui.msg, "WRITTEN") && !strcmp(ui.msg2, "UNDO: GLO + G4"), "  its message: ALIEN: <STYLE> WRITTEN, UNDO: GLO + G4");
        for (k = 0; k < NTRK; k++) s2[k] = steps_sig(&trk[k]);
        xcheck(!undo_do() && steps_sig(&trk[2]) == s1[2] && trk[0].p[P_ARATE] == 1, "  UNDO: the tracks back (T3's note), RADIO ON again");
        memcpy(&c, &al_rt[0].g, sizeof c);
        xcheck(!aw_write(), "  written again");
        for (k = 0, i = 1; k < NTRK; k++) i &= steps_sig(&trk[k]) == s2[k];
        xcheck(i, "  the same station: the same steps, byte for byte");
        part(37);
        c.pos = 0; c.cst = 0; c.csp = 0; c.sum = al_sum(&c);
        al_cap_put(0, 3, (const uint8_t *)&c);
        al_rt[0].es = 3; TSEL->p[P_ARATE] = 0; math_poll();
        trk[2].step[5].time = ST_NOTE; trk[2].step[5].n = 1; trk[2].step[5].note[0] = 61; trk[2].step[5].vel = 99;   /* (as before: the
                                                         * same tracks taken) */
        aw.tr = 0; aw.scope = AW_SONG; aw.roles = 4; aw.into = 1;
        xcheck(!aw_write(), "the radio OFF: W4 written (the capture played last)");
        for (k = 1, i = 1; k < NTRK; k++) { i &= steps_sig(&trk[k]) == s2[k]; if (steps_sig(&trk[k]) != s2[k]) printf("  T%u differs\n", k + 1); }
        xcheck(i, "  the same steps as its station written with the radio ON");
        part(37);
        al_caps_clear(0); al_rt[0].es = 0xFFu; TSEL->p[P_ARATE] = 0;
        xcheck(aw_write() && !strcmp(ui.msg, "NO CAPTURE TO WRITE"), "the radio OFF, no capture: NO CAPTURE TO WRITE");
    }
    /* (design 5.1) a chorus's lead with its counter-line a third under it (FUGUE's head, its section's only) */
    {
        uint32_t d2, found = 0, ok3 = 1;
        for (d2 = 0; d2 < 256u && !found; d2 += 7u) {
            al_gen_t g;
            uint8_t so[12], first[4], ns2;
            part((int32_t)d2 - 128);
            memcpy(&g, &al_rt[0].g, sizeof g);
            aw.tr = 0; aw.scope = AW_SONG; aw.roles = 4; aw.into = 1;
            if (aw_write() || aw.to[RL_LEAD] >= NTRK) continue;
            ns2 = (uint8_t)aw_slots(&g, so, first);
            for (k = 0; k < ns2; k++) {
                uint32_t t = SE_T(g.form[first[k]]);
                section_load(k);
                if ((t == SE_CHORUS || t == SE_DROP) && !seq_is_empty(&trk[aw.to[RL_LEAD]])) {
                    found = 1;
                    ok3 &= fg_set[aw.to[RL_LEAD]][0].rate == 5u && fg_set[aw.to[RL_LEAD]][0].ivl == -2;
                } else ok3 &= !fg_set[aw.to[RL_LEAD]][0].rate;
            }
        }
        xcheck(found && ok3, "a chorus's (a drop's) lead: a counter-line a third under it (FUGUE x1, -2), the other sections none");
    }
    /* (design 5.2) a build's riser: the DJ FILTER on the drums' track in its section, none in the others */
    {
        uint32_t d2, found = 0, ok4 = 1, any = 0;
        for (d2 = 0; d2 < 256u && found < 3u; d2 += 5u) {
            al_gen_t g;
            uint8_t so[12], first[4], ns2;
            part((int32_t)d2 - 128);
            memcpy(&g, &al_rt[0].g, sizeof g);
            aw.tr = 0; aw.scope = AW_SONG; aw.roles = 3; aw.into = 1;
            if (aw_write() || aw.to[RL_DRUM] >= NTRK) continue;
            ns2 = (uint8_t)aw_slots(&g, so, first);
            for (k = 0; k < ns2; k++) {
                uint32_t t = SE_T(g.form[first[k]]), n = 0;
                section_load(k);
                for (i = 0; i < motion.count; i++) n += MOTION_TRK(&motion.event[i]) == aw.to[RL_DRUM] && MOTION_ID(&motion.event[i]) == MOT_DJF;
                if (t == SE_BUILD || t == SE_PRE) { found++; any += n > 0u; ok4 &= !n || n == 8u; }
                else ok4 &= !n;
            }
        }
        printf("alien_write: %u builds, %u with the DJ FILTER's riser\n", found, any);
        xcheck(found && any && ok4, "a build's riser: the DJ FILTER's opening on the drums (by the seed), the other sections none");
    }
    /* (v1.4.3, design 4) SOUND ALIEN: the style's own sounds (a BREAKCORE station: BREAKS, 808 BOOM, MORPH PAD, FORMANT),
     * a role without one WAVE on the station's own timbre (its formula, its POS); SOUND GEN: GEN's (none of those) */
    {
        uint32_t d2, bc = 0, own = 0, okb = 1, okw = 1, okg = 1, n2 = 0;
        for (d2 = 0; d2 < 256u && (!bc || !own); d2 += 3u) {
            al_gen_t g;
            uint32_t st;
            part((int32_t)d2 - 128);
            memcpy(&g, &al_rt[0].g, sizeof g);
            st = g.sty % AL_NSTY;
            if (st == 19u && !bc) {                     /* BREAKCORE */
                aw.tr = 0; aw.scope = AW_SONG; aw.roles = 4; aw.into = 1; aw.snd = 0;
                if (aw_write()) continue;
                bc = 1;
                okb &= aw.to[RL_DRUM] < NTRK && trk[aw.to[RL_DRUM]].eng_req == ENGI_DRUM && trk[aw.to[RL_DRUM]].preset == 8u;
                okb &= aw.to[RL_BASS] < NTRK && trk[aw.to[RL_BASS]].eng_req == ENGI_WAVE && trk[aw.to[RL_BASS]].preset == 11u;
                okb &= aw.to[RL_PAD] < NTRK && trk[aw.to[RL_PAD]].eng_req == ENGI_WAVE && trk[aw.to[RL_PAD]].preset == 14u;
                okb &= aw.to[RL_LEAD] < NTRK && trk[aw.to[RL_LEAD]].eng_req == ENGI_WAVE && trk[aw.to[RL_LEAD]].preset == 7u;
                undo_do();
                aw.snd = 1;
                if (!aw_write()) okg &= trk[aw.to[RL_DRUM]].preset != 8u || trk[aw.to[RL_BASS]].eng_req != ENGI_WAVE || trk[aw.to[RL_BASS]].preset != 11u;
                undo_do();
                aw.snd = 0;
            } else if ((st == 5u || st == 27u || st == 28u) && !own) {   /* SYNTH POP JAZZ BOSSA: none of their own */
                aw.tr = 0; aw.scope = AW_SONG; aw.roles = 4; aw.into = 1; aw.snd = 0;
                if (aw_write()) continue;
                own = 1;
                for (k = RL_BASS; k <= RL_LEAD; k++) {
                    const track_t *t = &trk[aw.to[k] % NTRK];
                    if (aw.to[k] >= NTRK) continue;
                    n2++;
                    okw &= t->eng_req == ENGI_WAVE && t->p[P_E0] == AW_TF[g.tim[k - 1u] & 15u] && t->p[P_E4] == t->p[P_E0] &&
                           t->p[P_E1] == (g.tpos[k - 1u] & 127u) && t->p[P_E2] == WW_OFF;
                }
                undo_do();
            }
        }
        xcheck(bc && okb, "SOUND ALIEN, a BREAKCORE station: BREAKS (DRUM-W), 808 BOOM, MORPH PAD, FORMANT");
        xcheck(bc && okg, "  SOUND GEN: GEN's sounds instead");
        xcheck(own && n2 >= 2u && okw, "SOUND ALIEN, a style without its own: WAVE on the station's timbre (its formula A and B, its POS)");
    }
    /* (v1.4.3, design 5.3 .. 5.7, AL_VER 5) the composition features: how many of the dial's stations have each (the part's
     * knobs at their defaults, a station's first song); one of each played on the radio (it does what it says) and written
     * (the tracks say it too) */
    {
        static const char *const FN[6] = {"5.3 key lift", "5.4 call and response", "5.5 cut", "5.6 come again", "5.7 long pads", "5.2 filter ramp"};
        uint32_t d2, cnt[6] = {0}, dial5[6], ok5[6] = {0}, rad5[6] = {0};
        for (k = 0; k < 6u; k++) dial5[k] = 0xFFFFu;
        part(0);
        for (d2 = 0; d2 < 256u; d2++) {
            al_gen_t g;
            uint32_t s2, has[6] = {0};
            al_gen(&g, (al_dkn(TSEL) & ~255u) | d2, 0);
            for (s2 = 0; s2 < g.nsec && s2 < 12u; s2++) {
                uint32_t t = SE_T(g.form[s2]), mo = al_moment(&g, s2);
                has[0] |= al_lift(&g, s2) != 0u;
                has[1] |= (t == SE_VERSE || t == SE_BRIDGE || t == SE_SOLO) && al_answers(&g) && (al_layers(&g, s2, 0, 80) & AR_LEAD);
                has[2] |= (t == SE_BUILD || t == SE_PRE) && !(g.fl & AF_NODRUM) && al_hh(g.seed, 0xC07u, 2u) % 3u != 0u;
                has[3] |= al_again(&g, s2) != 0u;
                has[4] |= (mo == MO_AMB || mo == MO_CHOIR || (t == SE_BREAK && (g.fl2 & (F2_CHOIR | F2_DMOD)))) &&
                          (g.comp == CS_HOLD || g.comp == CS_SWELL || g.comp == CS_DRONE || g.comp == CS_SPARSE);
                has[5] |= t == SE_BUILD || t == SE_PRE;
            }
            for (k = 0; k < 6u; k++)
                if (has[k]) { cnt[k]++; if (dial5[k] == 0xFFFFu && g.kind != AK_VOICE && g.kind != AK_NOISE && (k != 1u || (g.arp == 0xFFu && g.kind == AK_MUSIC))) dial5[k] = d2; }
                                                        /* (the answers: a station without an arp, its voice theirs alone) */
        }
        printf("alien_write: of 256 stations: lift %u, call and response %u, cut %u, come again %u, long pads %u, ramp %u\n",
               cnt[0], cnt[1], cnt[2], cnt[3], cnt[4], cnt[5]);
        for (k = 0; k < 6u; k++) {
            al_gen_t g;
            uint8_t so[12], first[4], to[sizeof aw.to];   /* (ui_layer.c, after: its own RL_N) */
            uint32_t ns2, sl, i2, steps2 = 0, n18 = 0, ncut = 0, nlift = 0, npad = 0, s2;
            char w2[120];
            if (dial5[k] == 0xFFFFu) continue;
            aw_ton = 1;
            part((int32_t)dial5[k] - 128);
            memcpy(&g, &al_rt[0].g, sizeof g);
            for (s2 = 0; s2 < g.nsec; s2++) steps2 += SE_BARS(g.form[s2]) * (g.meter ? g.meter : 16u);
            steps2 = steps2 * ((uint32_t)(FS * 60u) / (g.bpm ? g.bpm : 120u) / 4u) / CTL;
            for (i2 = 0; i2 < steps2 - steps2 / 50u; i2 += 8u) {   /* (the radio through its song: what it does) */
                const al_rx_t *x = &al_rx(al_rt[0].rx ? al_rt[0].rx - 1u : 0u);
                blocks(8);
                ncut += x->cut && (SE_T(g.form[x->sec % 12u]) == SE_BUILD || SE_T(g.form[x->sec % 12u]) == SE_PRE);
                nlift += x->klift == 2u;
                npad += (x->vf & AV_PAD) && x->cv[0] && !x->cv[3] && x->cv[2] - x->cv[0] >= 13 && x->cv[2] - x->cv[0] <= 15;
            }
            aw_ton = 0;
            for (i2 = 0; i2 < aw_tn; i2++) {
                const aw_tr_t *e = &aw_trace[i2];
                n18 += e->r == 18u && !(al_layers(&g, e->sec, e->bar, al_rx(0).dens) & AR_ARP);
            }
            rad5[k] = k == 0u ? nlift > 0u : k == 1u ? n18 > 0u : k == 2u ? ncut > 0u : k == 4u ? npad > 0u : 1u;
            memcpy(&al_rt[0].g, &g, sizeof g); TSEL->p[P_ARATE] = 1;
            aw.tr = 0; aw.scope = AW_SONG; aw.roles = 5; aw.into = 1; aw.snd = 0;
            if (aw_write()) continue;
            memcpy(to, aw.to, sizeof to);
            ns2 = aw_slots(&g, so, first);
            if (getenv("AW_DBG")) printf("  k %u to %u %u %u %u %u %u T1 eng %u sel %u\n", k, to[0], to[1], to[2], to[3], to[4], to[5], trk[0].eng_req, song.sel);
            if (k == 0u) {                              /* lift: a fifth kind of section, the chorus's notes 2 up, its key */
                uint32_t ls = 0xFFu, row_ok = 0, same = 1, nn = 0;
                for (s2 = 0; s2 < g.nsec; s2++) if (al_lift(&g, s2) && SE_T(g.form[s2]) == SE_CHORUS) ls = so[s2];
                if (ls < 4u && ns2 < 4u && (dice_secs >> ns2 & 1u)) {
                    uint8_t nt[NSTEP][2];
                    section_load(ls);
                    for (i2 = 0; i2 < NSTEP; i2++) { nt[i2][0] = trk[to[RL_PAD]].step[i2].n ? trk[to[RL_PAD]].step[i2].note[0] : 0; nt[i2][1] = (uint8_t)trk[to[RL_PAD]].p[P_ROOT]; }
                    section_load(ns2);
                    for (i2 = 0; i2 < NSTEP; i2++)
                        if (nt[i2][0] && trk[to[RL_PAD]].step[i2].n) { nn++; same &= trk[to[RL_PAD]].step[i2].note[0] == nt[i2][0] + 2u; }
                    same &= trk[to[RL_PAD]].p[P_ROOT] == (nt[0][1] + 2) % 12;
                    for (i2 = 0; i2 < chain_config.count; i2++) row_ok |= chain_config.row[i2].slot == ns2;
                }
                ok5[k] = nn >= 2u && same && row_ok;
            } else if (k == 1u) {                       /* answers: the texture's track plays in a verse (no arp there) */
                for (sl = 0; sl < ns2; sl++) {
                    uint32_t t = SE_T(g.form[first[sl]]);
                    section_load(sl);
                    if ((t == SE_VERSE || t == SE_BRIDGE || t == SE_SOLO) && to[RL_TEX] < NTRK && !seq_is_empty(&trk[to[RL_TEX]])) ok5[k] = 1;
                }
            } else if (k == 2u) {                       /* cut: the build's last 2 .. 3 steps silent on every track */
                for (sl = 0; sl < ns2; sl++) {
                    uint32_t t = SE_T(g.form[first[sl]]), len, n = 2u + (g.seed >> 9 & 1u), any = 0, q;
                    if (t != SE_BUILD && t != SE_PRE) continue;
                    section_load(sl);
                    len = (uint32_t)trk[to[RL_DRUM] % NTRK].p[P_SLEN];
                    for (q = 0; q < sizeof to; q++)
                        if (to[q] < NTRK) for (i2 = len - n; i2 < len; i2++) any |= trk[to[q]].step[i2].time != ST_REST;
                    ok5[k] = !any && len >= 16u;
                }
            } else if (k == 3u) {                       /* come again: the chorus's window the second's, the first's row OCT- */
                uint32_t rr, octd = 0;
                for (sl = 0; sl < ns2; sl++) if (al_again(&g, first[sl])) ok5[k] = 1;
                for (rr = 0; rr < chain_config.count; rr++) octd |= to[RL_LEAD] < NTRK && row_var(rr, to[RL_LEAD]) == RV_OCTD;
                ok5[k] &= to[RL_LEAD] >= NTRK || octd || g.mel == ML_NONE;
            } else if (k == 4u) {                       /* long pads: a chord of three, root fifth ninth, held 32 steps */
                for (sl = 0; sl < ns2; sl++) {
                    section_load(sl);
                    if (getenv("AW_DBG")) printf("  pads slot %u T%u: n %u %u %u %u t1 %u\n", sl, to[RL_PAD] + 1u, trk[to[RL_PAD]].step[0].n, trk[to[RL_PAD]].step[0].note[0], trk[to[RL_PAD]].step[0].note[2], trk[to[RL_PAD]].step[0].time, trk[to[RL_PAD]].step[1].time);
                    for (i2 = 0; i2 + 1u < NSTEP && to[RL_PAD] < NTRK; i2++) {
                        const step_t *st = &trk[to[RL_PAD]].step[i2];
                        if (st->time == ST_NOTE && st->n == 3u && st->note[2] - st->note[0] >= 13 && st->note[2] - st->note[0] <= 15 &&
                            trk[to[RL_PAD]].step[i2 + 1u].time == ST_TIE) ok5[k] = 1;
                    }
                }
            } else {                                    /* the filter ramp: the CUT's automation on the pitched tracks */
                for (sl = 0; sl < ns2; sl++) {
                    uint32_t t = SE_T(g.form[first[sl]]), n = 0;
                    if (t != SE_BUILD && t != SE_PRE) continue;
                    section_load(sl);
                    for (i2 = 0; i2 < motion.count; i2++) n += MOTION_ID(&motion.event[i2]) == P_FCUT;
                    ok5[k] |= n >= 2u;
                }
            }
            snprintf(w2, sizeof w2, "%s: %s dial %d, the radio does it, written", FN[k], al_sty_name(g.sty), (int)dial5[k] - 128);
            if (getenv("AW_DBG")) printf("  radio %u written %u (lift %u answers %u cut %u pads %u)\n", rad5[k], ok5[k], nlift, n18, ncut, npad);
            xcheck(rad5[k] && ok5[k], w2);
        }
        xcheck(cnt[0] && cnt[1] && cnt[2] && cnt[3] && cnt[4] && cnt[5], "  every feature on some station of the dial");
    }
    /* LOOP + FREE */
    {
        uint32_t sig;
        part(21);
        trk[1].step[3].time = ST_NOTE; trk[1].step[3].n = 1; trk[1].step[3].note[0] = 50; trk[1].step[3].vel = 90;
        sig = steps_sig(&trk[1]);
        aw.tr = 0; aw.scope = AW_LOOP; aw.roles = 5; aw.into = 0;
        xcheck(!aw_write() && steps_sig(&trk[1]) == sig, "LOOP + FREE: T2 (with steps) untouched");
        for (k = 2, i = 0; k < NTRK; k++) i += !seq_is_empty(&trk[k]);
        xcheck(i >= 1u && !chain_config.count, "  the empty tracks written (the section now), no rows");
    }
    /* the card */
    {
        part(60);
        key_down(key_at(1, 10)); key_down(key_at(1, 6)); math_poll(); key_up(key_at(1, 6)); key_up(key_at(1, 10)); math_poll(); frame();
        xcheck(ui.confirm == CF_AL_WRITE && aw.tr == 0u, "SHIFT + KEEP: ALIEN WRITE's card (T1)");
        aw.scope = AW_SONG; aw.roles = 4; aw.into = 0;
        aw_knob(0, 1); aw_knob(1, -1); aw_knob(2, 1); aw_knob(3, 1); frame();
        xcheck(aw.scope == AW_LOOP && aw.roles == 3u && aw.into == 1u && aw.snd == 1u, "  KNOB 1 SCOPE LOOP, KNOB 2 ROLES 3, KNOB 3 INTO ALL, KNOB 4 SOUND GEN");
        aw_knob(3, -1);
        xcheck(!aw.snd, "  KNOB 4 left: SOUND ALIEN (the default)");
        btn_down(B_OCTDN); frame(); btn_up(B_OCTDN); frame();
        xcheck(!ui.confirm && seq_is_empty(&trk[1]), "  OCT-: cancelled, nothing written");
        key_down(key_at(1, 10)); key_down(key_at(1, 6)); math_poll(); key_up(key_at(1, 6)); key_up(key_at(1, 10)); math_poll(); frame();
        aw_knob(0, -1); aw_knob(1, 1); frame();
        btn_down(B_OCTUP); frame(); btn_up(B_OCTUP); frame();
        xcheck(!ui.confirm && live.mode == 1u && chain_config.count && trk[0].p[P_ARATE] == 0, "  OCT+: the song written, the card closed");
        ui_power_on(); song.sel = 2; frame();
        aw_open(trk[2].eng_req == ENGI_ALIEN ? 2u : 0xFFu); frame();
        btn_down(B_OCTUP); frame(); btn_up(B_OCTUP); frame();
        xcheck(trk[2].eng_req == ENGI_ALIEN && trk[2].p[P_ARATE] == 1, "HOME + SELECT, no ALIEN part: OCT+ makes T3 one (ADD ALIEN RADIO ON T3), RADIO ON");
        aw_close(); frame();
    }
    /* (v1.4.3) the card's plan: a role the station never plays gets no track (the next role takes it) and the card says
     * why a role asked for is not written: NO LEAD/ARP ON THIS STATION, or NO TRACK FOR .. (TRACKS 6) */
    {
        uint32_t d2, dnb = 0xFFFFu, noarp = 0xFFFFu, has, n;
        uint8_t to2[sizeof aw.to];
        char c[40], w2[120];
        al_gen_t g;
        part(0);
        for (d2 = 0; d2 < 256u; d2++) {
            al_gen(&g, (al_dkn(TSEL) & ~255u) | d2, 0);
            if (g.kind == AK_VOICE || g.kind == AK_NOISE) continue;
            if (g.sty == 18u && dnb == 0xFFFFu) dnb = d2;   /* (DRUM & BASS) */
            if (noarp == 0xFFFFu && !(g.fl & AF_NODRUM) && g.mel != ML_NONE) {
                aw.tr = 0; has = aw_plays(&g);
                if (!(has & AR_ARP) && (has & AR_LEAD)) noarp = d2;
            }
        }
        part((int32_t)dnb - 128);
        memcpy(&g, &al_rt[0].g, sizeof g);
        aw.tr = 0; aw.scope = AW_SONG; aw.roles = 5; aw.into = 1;
        has = aw_plays(&g);
        trk_live = 4;                                   /* (MENU > TRACKS 4, the default: T2 .. T4 for the roles) */
        n = aw_plan(&g, to2); aw_why(c);
        snprintf(w2, sizeof w2, "D&B dial %d, TRACKS 4, ROLES 5: %u tracks (DRM BAS CHO), \"%s\"", (int)dnb - 128, n, c);
        xcheck(n == 3u && to2[RL_DRUM] < NTRK && to2[RL_BASS] < NTRK && to2[RL_PAD] < NTRK &&
               (!(has & (AR_LEAD | AR_ARP)) || !strncmp(c, "NO TRACK FOR ", 13) || strstr(c, "ON THIS STATION")) && c[0], w2);
        trk_live = NTRK;
        n = aw_plan(&g, to2); aw_why(c);
        snprintf(w2, sizeof w2, "  TRACKS 6: %u tracks, lead %s, arp %s, \"%s\"", n, has & AR_LEAD ? "played" : "none", has & AR_ARP ? "played" : "none", c);
        xcheck(n == 3u + !!(has & AR_LEAD) + !!(has & AR_ARP) && (to2[RL_LEAD] < NTRK) == !!(has & AR_LEAD) &&
               (to2[RL_TEX] < NTRK) == !!(has & AR_ARP) && (n == 5u ? !c[0] : !!strstr(c, "ON THIS STATION")), w2);
        if (noarp != 0xFFFFu) {
            part((int32_t)noarp - 128);
            memcpy(&g, &al_rt[0].g, sizeof g);
            aw.tr = 0; aw.roles = 5;
            n = aw_plan(&g, to2); aw_why(c);
            snprintf(w2, sizeof w2, "a station without an arp (dial %d): %u tracks, \"%s\"", (int)noarp - 128, n, c);
            xcheck(n == 4u && to2[RL_TEX] >= NTRK && !strcmp(c, "NO ARP ON THIS STATION"), w2);
        } else xcheck(0, "a station without an arp found");
    }
    printf("alien_write: %s\n", bad ? "FAILED" : "all passed");
    return bad != 0;
}
