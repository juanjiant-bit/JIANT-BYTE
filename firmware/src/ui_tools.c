/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
 * Portions Copyright (C) 2026 Juan Ignacio Antonucci (Juan Jiant) */
/* Felucca 1.2: the SEQ layer's actions (ui_layer.c: SEQ held on STEP / the DRUM grid, PATTERN, CHANCE, AUTOMATION).
 * Included by ui_layer.c. (JIANT FM V10.8.52 .. V10.8.92, ported to BYTE: SEQ EDIT, se_do below, does them on the steps
 * selected, or the whole sequence while none is.) The lane's tools stay on G4 CLEAR, A4 REVERSE, B4 FILL (DRUM: ui.lane,
 * black keys 1..8 pick it). Each works on the selected track's steps 1..LEN (the steps past LEN stay). One UNDO point
 * each (GLO + G4; SEQ + F#5 the named one).
 * A step that held something and is empty after loses its locks (as EDIT's step clear); REVERSE, ROTATE and SHIFT move
 * the steps' automation and locks with them. A sequence of ties reversed keeps its note first: N T T -> N T T at the
 * mirrored place */
enum { TL_CLEAR, TL_REV, TL_LEFT, TL_RIGHT, TL_RANDOM, TL_COOK, TL_BEAT, TL_CAUTO, TL_LCLR, TL_LREV, TL_LFILL, TL_LRND,
       TL_N };
#define TL_COPY 13u                                     /* (SEQ EDIT's white keys: E5 COPY, F5 PASTE) */
#define TL_PASTE 14u

/* the steps as they were just before an action (tl_take): what REVERSE and SHIFT read; (seq2d) in .bss again (it was
 * the pool, RAM's .bss tight): the pool's headroom paid for step_t's four bytes of components v2 (proj_scratch) */
#define tl_src (mscr.tl_src)          /* (seq2h) core.h mscr: one action's, the main loop's scratch */

static uint32_t tl_rnd(uint32_t n) { return n ? rng() % n : 0u; }
static uint32_t tl_lane(const step_t *s, uint32_t l) { return (step_lanes_of(TSEL,s) >> l) & 1u; }
/* the steps of t as they are now, before an action */
static void tl_take(const track_t *t) { memcpy(tl_src, t->step, sizeof tl_src); }

/* steps 1..len of t that are not empty (a REST); after the action the ones emptied lose their locks */
static uint64_t tl_used(const track_t *t, uint32_t len)
{
    uint64_t m = 0;
    uint32_t i;
    for (i = 0; i < len; i++)
        if (t->step[i].time != ST_REST)
            m |= (uint64_t)1 << i;
    return m;
}
static void tl_unlock(track_t *t, uint64_t was, uint32_t len)
{
    uint32_t i;
    for (i = 0; i < len; i++)
        if (((was >> i) & 1u) && t->step[i].time == ST_REST)
            (void)motion_clear_locks(t, i);
}

/* step j of t becomes the step src[j] as it was (tl_src), its automation and locks with it */
static void tl_order(track_t *t, uint32_t len, const uint8_t *src)
{
    uint8_t to[NSTEP];
    uint32_t j, k = trk_index(t), f;
    for (j = 0; j < len; j++) {
        t->step[j] = tl_src[src[j]];
        to[src[j]] = (uint8_t)j;
    }
    f = motion_guard();
    for (j = 0; j < motion.count; j++) {
        motion_event_t *e = &motion.event[j];
        if (MOTION_TRK(e) == k && MOTION_STEP(e) < len)
            e->place = (uint8_t)((e->place & 0xC0u) | to[MOTION_STEP(e)]);   /* (the track's bits kept, MOTION_TRK) */
    }
    motion_unguard(f);
}

/* REVERSE: steps lo .. lo+n-1 in the mirror order; a note's ties (after it) would come before it, so the note goes
 * first again */
static void tl_reverse(track_t *t, uint32_t lo, uint32_t n, uint32_t len)
{
    uint8_t src[NSTEP], h;
    uint32_t j, e, x;
    for (j = 0; j < len; j++)
        src[j] = (uint8_t)(j < lo || j >= lo + n ? j : 2u * lo + n - 1u - j);
    for (j = lo; j < lo + n; j++) {
        for (e = j; e < lo + n && tl_src[src[e]].time == ST_TIE; e++)
            ;
        if (e == j)
            continue;
        if (e < lo + n && tl_src[src[e]].time == ST_NOTE) {   /* ties j .. e - 1, their note at e: the note to j */
            for (h = src[e], x = e; x > j; x--)
                src[x] = src[x - 1u];
            src[j] = h;
        }
        j = e;                                          /* (past the run and its note) */
    }
    tl_order(t, len, src);
}

/* ROTATE: steps a .. b-1 turned by d (d > 0 later), inside them; the rest stay */
static void tl_rot(track_t *t, uint32_t a, uint32_t b, int32_t d, uint32_t len)
{
    uint8_t src[NSTEP];
    uint32_t j, w = b - a;
    for (j = 0; j < len; j++)
        src[j] = (uint8_t)(j < a || j >= b ? j : a + (j - a + w * 64u - (uint32_t)d) % w);
    tl_order(t, len, src);
}
/* SEQ > STRETCH's NUDGE: the whole sequence a step round inside LEN (d 1 later, len - 1 earlier) */
static void tl_shift(track_t *t, uint32_t len, uint32_t d) { tl_take(t); tl_rot(t, 0, len, (int32_t)d, len); }

/* ------------------------------------------------------------- drums --- */
static uint32_t tl_fill(track_t *t, uint32_t len, uint32_t l)
{
    static const uint8_t E[3] = {1, 2, 4};
    uint32_t e, i, now = 0;
    for (e = 0; e < 3u && !now; e++) {
        for (i = 0; i < len && tl_lane(&t->step[i], l) == (i % E[e] == 0u); i++)
            ;
        if (i == len)
            now = e + 1u;
    }
    e = now == 3u ? 0u : E[now % 3u];
    for (i = 0; i < len; i++)
        grid_hit(t, i, l, e && i % e == 0u);
    return e;
}
/* the lane's tools (DRUM: G4 CLR, A4 REV, B4 FILL the lane ui.lane): its message */
static __attribute__((noinline)) const char *tl_do(track_t *t, uint32_t p, uint32_t l)
{
    static char b[24];
    uint32_t len = tl_len(t), i, n;
    const char *msg;
    l %= NLANE;
    undo_mark();
    tl_take(t);
    str_cpy(b, drum_lane_name(t, l), sizeof b);
    if (p == TL_LCLR) {
        for (i = 0; i < len; i++)
            grid_hit(t, i, l, 0);
        msg = " CLEARED";
    } else if (p == TL_LREV) {
        for (i = 0; i < len; i++) {
            const step_t *s = &tl_src[len - 1u - i];
            grid_hit(t, i, l, tl_lane(s, l));
            if (tl_lane(s, l))
                grid_acc(t, i, l, (step_accents_of(TSEL,s) >> l) & 1u);
        }
        msg = " REVERSED";
    } else {
        n = tl_fill(t, len, l);
        msg = n == 1u ? " EVERY STEP" : n == 2u ? " EVERY 2ND" : n ? " EVERY 4TH" : " CLEARED";
    }
    str_cat(b, msg, sizeof b - str_len(b));
    return b;
}

/* ------------------------------------------------------------ SEQ EDIT --- */
/* (JIANT FM V10.8.52 .. V10.8.92) SEQ EDIT (SEQ held on a SEQ page): the roll (DRUM: the lanes' grid) over KNOB 1 START,
 * 2 END (A3: MOVE and WIDTH), 3 the ACTION, 4 its amount; OCT+ (or D5) does it on the steps selected, or on the whole
 * sequence while none is (OCT- or G3: none). One UNDO point each (GLO + G4). The moves (se_live: ROTATE SHIFT TRANSP
 * OCTAVE, an offset) are done by KNOB 4 itself, a detent at a time, the selection with them; the amount says the turn's
 * total, then 0 once the knob rests SE_REST ms; a turn is one UNDO point. The selection is the track's own (se.sel: its
 * first | its last << 8, bit 15 on; step keys held on the roll set it too, ui_input.c sel_poll): any SEQ page can read
 * it (seq_sel). (BYTE's flash: seq_sel, se_live, se_amt, se_words in the second code segment, sel_set and sel_poll in the
 * Bluetooth one, tl_reshape too; their callers ask bt_hw_seg() first) */
enum { SE_ROTATE, SE_SHIFT, SE_REVERSE, SE_COPY, SE_PASTE, SE_CLEAR, SE_CAUTO, SE_CSTEP, SE_VEL, SE_TRANSP, SE_OCT,
       SE_INVERT, SE_CNT };   /* (FM's STRETCH SQUEEZE REPEAT (BYTE: SEQ > STRETCH), NUDGE HUMANIZE NOTE RND THIN STUTTER ARP
                               * MUTATE GEN RANDOM, DUP, PASTE INSERT and F#5's UNDO: not in BYTE's flash) */
typedef struct { char nm[9]; int8_t lo, hi, def; char f; } se_t;
static const se_t SEA[SE_CNT] = {
    {"ROTATE", -63, 63, 0, 's'}, {"SHIFT", -63, 63, 0, 's'}, {"REVERSE", 0, 0, 0, 0}, {"COPY", 0, 0, 0, 0}, {"PASTE", 0, 0, 0, 0},
    {"CLEAR", 0, 0, 0, 0}, {"CLR AUTO", 0, 0, 0, 0}, {"CLR STEP", 0, 0, 0, 0}, {"VEL RND", 5, 100, 25, '%'},
    {"TRANSP", -48, 48, 0, 's'}, {"OCTAVE", -8, 8, 0, 's'}, {"INVERT", 0, 0, 0, 0}};
#define SE_LIVE (1u << SE_ROTATE | 1u << SE_SHIFT | 1u << SE_TRANSP | 1u << SE_OCT)
#define SE_NOTEONLY (1u << SE_TRANSP | 1u << SE_OCT | 1u << SE_INVERT)
#define SE_REST 1500u
/* .. a move (the ACTION a)? 0 no; 1 at rest: its amount 0, the turn over; 2 a turn going on */
C2_FN static int se_live(uint32_t a)
{
    if (!(SE_LIVE >> a & 1u))
        return 0;
    if (fm1_ms - se.ms <= SE_REST) return 2;
    se.md = 0;                                          /* (SEA[a].def) */
    return 1;
}

/* track t's steps selected (lo, n): bit 15, inside LEN; else the whole sequence (0, len). 1 = a selection */
C2_FN static int seq_sel(const track_t *t, uint32_t *lo, uint32_t *n, uint32_t len)
{
    uint32_t s = (uint16_t)se.sel[trk_index(t)], a = s & 63u, b = (s >> 8) & 63u;
    if (!(s >> 15) || b >= len || a > b) { *lo = 0; *n = len; return 0; }
    *lo = a; *n = b - a + 1u;
    return 1;
}
BTAPP_FN static void sel_set(uint32_t a, uint32_t b) { cp_sel = (int16_t)(0x8000u | b << 8 | a); ui.bank = (uint8_t)(a / 16u); }

/* the amount's words: "+4", "25%"; "-" none */
C2_FN static void se_amt(uint32_t a, char *b)
{
    int32_t m = se.md;
    char f = SEA[a].f;
    b[0] = f == 's' && m > 0 ? '+' : 0; b[1] = 0;
    if (!f) str_cpy(b, "-", 4);
    else {
        fmt_cat(b, m);
        if (f == '%') str_cat(b, "%", 2);
    }
}

/* after b's words: the action's name, its amount, the steps, said ("TRANSP +3 5-8") */
C2_FN static void se_words(char *b, uint32_t a, uint32_t lo, uint32_t n)
{
    str_cat(b, SEA[a].nm, sizeof SEA[a].nm);
    if (SEA[a].f) { str_cat(b, " ", 2); se_amt(a, b + str_len(b)); }
    str_cat(b, " ", 2);
    cp_say(b, lo, n);
}
/* action a (SE_*) with amount m on track t's selection (or all of it); se.ok 1: done (else said why). Its callers
 * (tools_key, se_knob) asked bt_hw_seg() first: seq_sel, se_words in the second segment, sel_set in the Bluetooth one */
static __attribute__((noinline)) void se_do(uint32_t a, int32_t m)
{
    track_t *t = TSEL;
    char b[24];
    uint32_t len = tl_len(t), lo, n, i, j, sel = (uint32_t)seq_sel(t, &lo, &n, len), dr = (uint32_t)kit_grid(t);
    uint64_t was = tl_used(t, len);
    if (song_busy_say()) return;
    if (a == SE_CSTEP) { seq_clr_step(); return; }
    if (dr && SE_NOTEONLY >> a & 1u) { ui_message("NOTES ONLY"); return; }
    if (a == SE_COPY) {
        cp_add = cp_add_acc = 0;
        cp_copy((~(uint64_t)0 >> (NSTEP - n)) << lo);   /* ("COPY 5-8") */
        return;
    }
    if (a == SE_PASTE) {
        if (!clip.n) { ui_message("NOTHING COPIED"); return; }
        cp_put(t, lo, !sel);                            /* (none selected: the whole sequence, PASTE SEQ as before; else
                                                         * over the steps from the first selected on) */
        return;
    }
    if (!se.co) undo_mark();                            /* (one UNDO point each; a turn of KNOB 4 one) */
    tl_take(t);
    switch (a) {
    case SE_ROTATE: tl_rot(t, lo, lo + n, m, len); break;
    case SE_SHIFT:                                      /* the steps slid m along, the ones there round them */
        i = m < 0 ? (uint32_t)clamp((int32_t)lo + m, 0, (int32_t)lo) : lo;
        j = m > 0 ? (uint32_t)clamp((int32_t)(lo + n) + m, (int32_t)(lo + n), (int32_t)len) : lo + n;
        if (j - i <= n) { ui_message("AT THE EDGE"); return; }
        tl_rot(t, i, j, m < 0 ? (int32_t)(i - lo) : (int32_t)(j - lo - n), len);
        if (sel) sel_set(m < 0 ? i : j - n, (m < 0 ? i : j - n) + n - 1u);
        break;
    case SE_REVERSE: tl_reverse(t, lo, n, len); break;
    case SE_CAUTO: {                                    /* the automation and locks of the steps (none selected: all) */
        uint32_t f = motion_guard(), k = trk_index(t), c = 0;
        for (i = 0; i < motion.count; i++) {
            motion_event_t e = motion.event[i];
            if (MOTION_TRK(&e) != k || MOTION_STEP(&e) < lo || MOTION_STEP(&e) >= lo + n) motion.event[c++] = e;
        }
        j = motion.count - c;
        memset(motion.event + c, 0, (MOTION_MAX - c) * sizeof motion.event[0]);
        motion.count = (uint8_t)c;
        motion_unguard(f);
        if (!sel) motion_clear(t);
        if (!j && !sel) { ui_message("NOTHING TO CLEAR"); return; }
        break;
    }
    default:                                            /* CLEAR, and each step of them on its own */
        if (a == SE_INVERT) {                           /* round the middle of the lowest and the highest note */
            uint32_t lo2 = 127, hi = 0;
            for (i = lo; i < lo + n; i++)
                for (j = 0; t->step[i].time == ST_NOTE && j < t->step[i].n; j++) {
                    if (t->step[i].note[j] < lo2) lo2 = t->step[i].note[j];
                    if (t->step[i].note[j] > hi) hi = t->step[i].note[j];
                }
            m = (int32_t)(lo2 + hi);
        }
        for (i = lo; i < lo + n; i++) {
            step_t *x = &t->step[i];
            if (a == SE_CLEAR) { step_clear(x); continue; }
            if (x->time != ST_NOTE || (!x->n && !x->hit)) continue;
            if (a == SE_VEL) x->vel = (uint8_t)clamp((int32_t)x->vel + (int32_t)tl_rnd(254u * (uint32_t)m / 100u + 1u) -
                                                     127 * m / 100, 1, 127);
            else
                for (j = 0; j < x->n; j++)
                    x->note[j] = (uint8_t)clamp(a == SE_INVERT ? m - x->note[j] : x->note[j] + (a == SE_OCT ? 12 * m : m), 0, 127);
        }
        if (a == SE_CLEAR && !sel) {
            clay_clear(trk_index(t));
            latch_drop_req |= (uint8_t)(1u << trk_index(t));
        }   /* (its held notes end) */
        break;
    }
    tl_unlock(t, was, len);
    b[0] = 0;
    se_words(b, a, lo, n);                              /* "TRANSP +3 5-8" */
    se.ok = 1;
}

/* ------------------------------------------- STRETCH, SQUEEZE, REPEAT --- */
/* steps lo .. lo+n-1 of the selected track (tl_src: the steps before), the steps after them moved along, LEN with them
 * (64 at most: what falls past is cut), their automation and locks with their steps; q times:
 *   k 1, STRETCH xq: step i to step qi; a note held on over the new steps (BYTE, the owner: a melodic note is as long
 *     again, its q steps tied; a kit's hit stays a hit unless a TIE follows it)
 *   k -1, SQUEEZE /q: step j takes the first that plays of qj .. qj+q-1 (a TIE if the note before holds on)
 *   k 0, REPEAT xq: the steps q times, their automation and locks copied while there is room
 * SEQ > STRETCH's KNOB 1 / 2 call it on the whole sequence (lo 0, n len). Returns the new LEN (0: nothing to do) */
BTAPP_FN static uint32_t tl_reshape(track_t *t, int32_t k, uint32_t q, uint32_t lo, uint32_t n, uint32_t len)
{
    uint32_t nn = k < 0 ? (n + q - 1u) / q : n * q, nlen = len - n + nn, i, j, c, f, tk = trk_index(t), dr = (uint32_t)kit_grid(t);
    if (nlen > NSTEP) nlen = NSTEP;
    if (nlen == len) return 0;
    for (j = lo; j < (len > nlen ? len : nlen); j++) step_clear(&t->step[j]);   /* (past both LENs: as they were) */
    for (i = lo + n; i < len; i++)                      /* the steps after the range */
        if (i - n + nn < NSTEP) t->step[i - n + nn] = tl_src[i];
    for (i = 0; i < nn && lo + i < NSTEP; i++) {
        step_t *d = &t->step[lo + i];
        if (k > 0) {                                    /* STRETCH: every q-th */
            const step_t *s = &tl_src[lo + i / q];
            if (!(i % q)) *d = *s;
            else if (s->time == ST_TIE || (s->time == ST_NOTE && s->n && (!dr || (lo + i / q + 1u < len &&
                                                                                  tl_src[lo + i / q + 1u].time == ST_TIE))))
                d->time = ST_TIE, d->vel = s->vel;
        } else if (!k)                                  /* REPEAT */
            *d = tl_src[lo + i % n];
        else {                                          /* SQUEEZE */
            uint32_t a = lo + q * i, tie = 0;
            for (j = a; j < a + q && j < lo + n; j++) {
                if (tl_src[j].time == ST_NOTE && (tl_src[j].n || tl_src[j].hit)) break;
                tie |= tl_src[j].time == ST_TIE;
            }
            if (j < a + q && j < lo + n) *d = tl_src[j];
            else if (tie && lo + i) d->time = ST_TIE, d->vel = tl_src[a].vel;
        }
    }
    f = motion_guard();
    for (i = c = 0; i < motion.count; i++) {
        motion_event_t e = motion.event[i];
        uint32_t st = MOTION_STEP(&e);
        if (MOTION_TRK(&e) == tk) {
            if (st >= len) { if (st < nlen) continue; }  /* (its step covered now) */
            else if (st >= lo + n) st = st - n + nn;
            else if (st >= lo) st = k < 0 ? lo + (st - lo) / q : k ? lo + (st - lo) * q : st;
            if (st >= nlen) continue;                   /* (cut with its step) */
            e.place = (uint8_t)((e.place & 0xC0u) | st);
        }
        motion.event[c++] = e;
    }
    memset(motion.event + c, 0, (MOTION_MAX - c) * sizeof motion.event[0]);
    motion.count = (uint8_t)c;
    for (i = 0; !k && i < c; i++) {                     /* REPEAT: the range's on the copies */
        motion_event_t e = motion.event[i];
        uint32_t st = MOTION_STEP(&e);
        if (MOTION_TRK(&e) != tk || st < lo || st >= lo + n) continue;
        for (j = st + n; j < lo + nn && j < nlen && motion.count < MOTION_MAX; j += n) {
            e.place = (uint8_t)((e.place & 0xC0u) | j);
            motion.event[motion.count++] = e;
        }
    }
    RING_PUBLISH();
    motion_unguard(f);
    t->p[P_SLEN] = (int16_t)nlen;
    return nlen;
}
