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
    if (!aw_ton || x == al_wx || aw_tn >= sizeof aw_trace / sizeof aw_trace[0] || r == 21u || r == 30u) return;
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
    uint32_t r = e->r < 8u ? RL_DRUM : e->r == 16u ? RL_BASS : e->r == 17u ? RL_PAD : e->r == 18u ? RL_TEX : RL_LEAD, p = e->bar * L + e->stp, j;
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
                        { nin++; nout += !(m >> ((trk[i].step[j].note[q] + 12u - (uint32_t)trk[i].p[P_ROOT]) % 12u) & 1u); }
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
    printf("alien_write: %s\n", bad ? "FAILED" : "all passed");
    return bad != 0;
}
