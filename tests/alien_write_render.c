/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Juan Ignacio Antonucci (Juan Jiant) */
/* (v1.4.3) ALIEN WRITE's songs rendered and measured (the design's P2 + P3 render test, built from tests/alien_slice.c's
 * harness): a station of each style below written as a SONG (5 roles, 6 tracks, SOUND ALIEN; AWR_GEN=1: GEN), then played
 * from its first row through the mix, the FX and the master for SEC seconds (16-bit stereo 44.1 kHz into OUT/<style>.raw
 * when OUT is given: tests/alien_write_render.py compares them to the slice's renders, the owner listens to both).
 * Measured, each song:
 *   - written: the notes in the station's key (the tracks' SCALE), the rows, each row's layers (the written tracks it plays
 *     unmuted that hold steps) and its density (the onsets a bar over those tracks);
 *   - heard: the peak and the samples at full scale (none: no clipping), the RMS (dBFS), the low end's share (< 150 Hz),
 *     the side's (width), the onsets a second, the RMS of each row as it played (the arrangement's rise and fall).
 *   cc -std=gnu99 -O2 -w -Ibuild/gen -Ifirmware/src -Itests tests/alien_write_render.c -lm -o build/alien_write_render
 *   build/alien_write_render [SEC [OUT]] */
#define UI_TEST_NO_MAIN 1
#include <stdio.h>
#include "ui_test.c"
#include <math.h>

static int bad;
static void xcheck(int ok, const char *what) { printf("awr: %-100s %s\n", what, ok ? "ok" : "FAIL"); bad += !ok; }
static const char *const STY[] = {"BREAKCORE", "DEEP AMBIENT", "CHANT", "DRUM & BASS", "TECHNO", "SYNTH POP", "HIP HOP", "FOLK",
                                  "HOUSE", "DUB"};
#define NS (sizeof STY / sizeof STY[0])
static int32_t dial_of(const char *nm)                  /* the first dial of a style (the part's knobs, its first song) */
{
    al_gen_t g;
    for (uint32_t d = 0; d < 256u; d++) {
        al_gen(&g, (al_dkn(TSEL) & ~255u) | d, 0);
        if (!strcmp(al_sty_name(g.sty), nm) && g.kind != AK_VOICE && g.kind != AK_NOISE) return (int32_t)d - 128;
    }
    return -999;
}
typedef struct { double inkey, rms, peak, low, side, ons, rmin, rmax; uint32_t clip, rows, lay_min, lay_max; double dmin, dmax; } awr_t;
static awr_t R[NS];
static void render(uint32_t si, double sec, const char *out)
{
    awr_t *m = &R[si];
    int32_t dial;
    uint32_t k, s, j, q, nin = 0, nout = 0, slot_lay[4] = {0}, nb, b, i, row_n[CHAIN_ROWS] = {0};
    double slot_den[4] = {0}, e = 0, el = 0, es = 0, row_e[CHAIN_ROWS] = {0}, lp1 = 0, lp2 = 0, prev = 0, flux_n = 0, fe = 0;
    uint16_t slot_tr[4] = {0};
    FILE *f = 0;
    char path[256];
    memset(m, 0, sizeof *m);
    ui_power_on(); song.sel = 0; select_engine(ENGI_ALIEN); frame();
    trk_live = NTRK;                                    /* (MENU > TRACKS 6: the five roles a track each) */
    dial = dial_of(STY[si]);
    if (dial == -999) { printf("awr: %s: no station\n", STY[si]); bad++; return; }
    aw.snd = (uint8_t)(getenv("AWR_GEN") != 0);
    if (test_alien_song(dial, 5)) { printf("awr: %s: not written\n", STY[si]); bad++; return; }
    if (getenv("AWR_DBG"))
        for (k = 0; k < NTRK; k++) printf("    T%u eng %u role %u LEN %d empty %d to %u dice %x rows %u\n", k + 1u, trk[k].eng_req, gs.role[k], trk[k].p[P_SLEN], seq_is_empty(&trk[k]), aw.to[k], dice_secs, chain_config.count);
    /* what was written: the key, each slot's layers and density */
    for (k = 0; k < 4u; k++) {
        if (!(dice_secs >> k & 1u)) continue;
        section_load(k);
        for (j = 0; j < NTRK; j++) {
            const track_t *t = &trk[j];
            uint32_t len = (uint32_t)clamp(t->p[P_SLEN], 1, NSTEP), on = 0, sm = scale_mask(t) & 0xFFFu;
            if (!memchr(aw.to, (int)j, sizeof aw.to)) continue;   /* (a written track: a role's) */
            for (s = 0; s < len; s++) {
                const step_t *st = &t->step[s];
                if (st->time != ST_NOTE || (!st->n && !st->hit)) continue;
                on++;
                if (!drum_track(t) && sm && sm != 0xFFFu)
                    for (q = 0; q < st->n && q < 4u; q++) {
                        uint32_t off = !(sm >> ((st->note[q] + 12u - (uint32_t)t->p[P_ROOT]) % 12u) & 1u);
                        nin++; nout += off;
                        if (off && getenv("AWR_KEY")) printf("    off key: slot %c T%u step %u note %u (root %d scale %d)\n", 'A' + k, j + 1u, s, st->note[q], t->p[P_ROOT], t->p[P_SCALE]);
                    }
            }
            if (getenv("AWR_DBG")) printf("    slot %u T%u: %u onsets, LEN %u\n", k, j + 1u, on, len);
            if (on) { slot_tr[k] |= (uint16_t)(1u << j); slot_den[k] += on * 16.0 / len; }
        }
    }
    m->inkey = nin ? 100.0 * (nin - nout) / nin : 100.0;
    m->rows = chain_config.count;
    m->lay_min = 99; m->dmin = 1e9;
    for (k = 0; k < chain_config.count; k++) {
        const scene_t *sc = &song_idx.scene[song_cur][k];
        uint32_t sl = chain_config.row[k].slot & 3u, mu = (sc->mute & 15u) | (uint32_t)(sc->on & 6u) << 3, n = 0;
        double d = 0;
        for (j = 1; j < NTRK; j++)
            if ((slot_tr[sl] >> j & 1u) && !(mu >> j & 1u)) {
                n++;
                (void)slot_lay;
            }
        if (slot_tr[sl]) d = slot_den[sl] * n / (double)__builtin_popcount(slot_tr[sl]);
        if (n < m->lay_min) m->lay_min = n;
        if (n > m->lay_max) m->lay_max = n;
        if (d < m->dmin) m->dmin = d;
        if (d > m->dmax) m->dmax = d;
        if (getenv("AWR_ROWS")) printf("    row %2u slot %c %2u bars: %u layers, %.1f onsets a bar\n", k + 1u, 'A' + sl, chain_config.row[k].bars, n, d);
    }
    /* heard: the song from its first row */
    if (out) { snprintf(path, sizeof path, "%s/%s.raw", out, STY[si]); for (i = 0; path[i]; i++) if (path[i] == ' ' || path[i] == '&') path[i] = '_'; f = fopen(path, "wb"); }
    section_load(0); live.cur = 0; live.mode = 1;
    song.master_q12 = 4096;
    chain_play_ui();
    nb = (uint32_t)(sec * FS / CTL);
    for (b = 0; b < nb; b++) {
        int32_t o[2 * CTL];
        if (b % 32u == 0u) { ui_input(); song_poll(); math_poll(); host_ticks += 20000u; fm1_ms += 20u; }
        host_ticks += CTL * 24000000u / FS;
        mix_block(o, CTL);
        for (i = 0; i < CTL; i++) {
            double l = o[2u * i], r = o[2u * i + 1u], mm = (l + r) / 2, sd = (l - r) / 2;
            int16_t w[2] = {(int16_t)clamp(o[2u * i], -32768, 32767), (int16_t)clamp(o[2u * i + 1u], -32768, 32767)};
            if (f) fwrite(w, 2, 2, f);
            if (fabs(l) > m->peak) m->peak = fabs(l);
            if (fabs(r) > m->peak) m->peak = fabs(r);
            m->clip += (fabs(l) >= 32767.0) + (fabs(r) >= 32767.0);
            e += mm * mm; es += sd * sd;
            lp1 += (mm - lp1) * 0.0211; lp2 += (lp1 - lp2) * 0.0211;   /* (two poles at ~150 Hz) */
            el += lp2 * lp2;
            fe += mm * mm;
            if (chain.running && chain.row < CHAIN_ROWS) { row_e[chain.row] += mm * mm; row_n[chain.row]++; }
        }
        if ((b & 7u) == 7u) {                           /* (512 samples: an onset where the energy jumps 4 dB) */
            double lv = 10.0 * log10(fe / 512.0 + 1.0);
            if (lv - prev > 4.0 && lv > 40.0) flux_n++;
            prev = lv; fe = 0;
        }
    }
    if (f) fclose(f);
    transport_req = 2; { int32_t o[2 * CTL]; ui_input(); mix_block(o, CTL); }
    m->rms = 20.0 * log10(sqrt(e / (nb * (double)CTL)) / 32768.0 + 1e-12);
    m->low = 100.0 * el / (e + 1e-9);
    m->side = 100.0 * es / (e + es + 1e-9);
    m->ons = flux_n / sec;
    m->rmin = 0; m->rmax = -200;
    for (k = 0; k < CHAIN_ROWS; k++)
        if (row_n[k] > FS / 2u) {
            double v = 20.0 * log10(sqrt(row_e[k] / row_n[k]) / 32768.0 + 1e-12);
            if (m->rmax < -199 || v > m->rmax) m->rmax = v;
            if (m->rmin == 0 || v < m->rmin) m->rmin = v;
        }
    printf("awr: %-12s dial %4d %3u BPM: in key %5.1f %%, %2u rows, layers %u..%u, %4.1f..%4.1f onsets a bar | peak %5.0f, %u clipped, "
           "RMS %5.1f dBFS, rows %5.1f..%5.1f, low %4.1f %%, side %4.1f %%, %4.1f onsets/s\n",
           STY[si], (int)dial, (unsigned)song.g[G_BPM], m->inkey, m->rows, m->lay_min, m->lay_max, m->dmin, m->dmax, m->peak, m->clip,
           m->rms, m->rmin, m->rmax, m->low, m->side, m->ons);
}
int main(int argc, char **argv)
{
    double sec = argc > 1 ? atof(argv[1]) : 20.0;
    uint32_t i, clip = 0, keyok = 1, layok = 1, lvlok = 1, rise = 0;
    for (i = 0; i < NS; i++) render(i, sec, argc > 2 ? argv[2] : 0);
    for (i = 0; i < NS; i++) {
        clip += R[i].clip;
        keyok &= R[i].inkey >= 75.0;
        layok &= R[i].lay_min >= 1u && R[i].rows >= 3u;
        lvlok &= R[i].rms > -30.0 && R[i].rms < -6.0;
        rise += R[i].rmax - R[i].rmin >= 3.0;
    }
    xcheck(!clip, "no sample at full scale (no clipping)");
    xcheck(keyok, "every song's written notes 75 % in its key at least (the rest the radio's own: its flat side's chords, bVII bVI)");
    xcheck(layok, "every row plays a layer at least, three rows at least");
    xcheck(lvlok, "every song between -30 and -6 dBFS RMS");
    xcheck(rise * 2u >= NS, "half the songs at least: their rows 3 dB apart (the arrangement builds and drops)");
    printf("awr: %s\n", bad ? "FAILED" : "all passed");
    return bad != 0;
}
