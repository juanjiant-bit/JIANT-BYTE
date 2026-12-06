/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Juan Ignacio Antonucci (Juan Jiant) */
/* (v1.1b12 funclib, the owner's approved design) FUNC's sound-design library: 33 calls a FUNC text of v1.1b12 on may
 * use (fvm_cc_t libok: a text of before keeps the names free, as it was). Fixed point throughout (FIX Q16.16, INT 32
 * bits), every call bounded (no data-dependent loop past 32), its state in the voice's 16 words (env ls: the part's
 * COMB line, voice.c comb_buf, 8 voices x 64 B, then a line of FL_LINE samples for ks() dl()). A program using the
 * library runs at half the rate (voice.c vh_always: 22 kHz) and its calls know the rate (env sh). Its stateful calls
 * are silent while the line is someone else's (the part's FILTER COMB or METAL, eng_lofi.c func_lenv): no crash, no
 * stale state (each start of a voice, a program or the line zeroes it).
 *   OSC   nw(n) the note's phase, in turns (MIDI n, fractional; from the voice's t: a shift of time keeps its pitch)
 *         sw(n) saw, polyBLEP   pl(n,d) pulse, width d   ss(n,d) supersaw, 7 saws +-d semitones   hm(n,k) k harmonics
 *         fm(n,r,i) two operators: sin(x + i sin(r x))   fo(x,g) wavefold   cr(x,k) k levels a unit
 *   ENV   ev(a,r,c) (1 - min(a r, 1))^c   du(a,r,c) min(a r, 1)^c (an attack, a sidechain)   pe(a,r,c) ev's integral
 *         (a pitch envelope's phase): a an age in beats, r a rate a beat, c a curve
 *   SEQ   ag(m,r) the age (beats) since the last step of the hex mask m on (16 steps, or 32 past 0xFFFF), r steps a
 *         beat; hx(m,i) bit i of m; sq("..",r) sx("..",i) a note of the string (base 36: 0-9 a-z, else a rest, -99),
 *         read in the part's text, by the clock (r a beat) or by an index; cd(k,j) chord k's tone j; hz(n) Hz
 *   FILT  rf rh rb (x,hz,q) a resonant two-pole LP HP BP (saturated inside), sl(x,r) slew, ds(x,hz) sample and hold
 *   SAT   th(x) tanh, at(x) atan x 2/pi
 *   SPACE ks(x,n,g) Karplus-Strong at note n, dl(x,ms,g) a short comb (one of them a part: the line)
 *   SMP   wt(k,x,m) DRUM-W's table k (drumx_voice.c dw_tab), x its phase, m between its four frames
 * (B2, the owner's addition: "errors are material") y the program's last result (feedback: the program a sample at a time,
 *         its result in the voice's word 15), tw(r) a time of the voice's own (r a sample: INT, Q8 kept, wraps at 2^24),
 *         fb(x,b) x as a float32 with b mantissa bits (0 .. 23): the float -> bits -> float round trip, done on the Q16
 *         integer (its top bit the exponent; the same numbers), lg(r) the logistic map (1 word), lz(s,a,b,c) Lorenz,
 *         Euler a sample (s the speed, a sigma, b rho +-100, c beta a number of the text, Q8.8; 3 words; x / 20),
 *         ca(r,x) rule r's 32 cells (2 words): cell x & 31, a generation each 32 x (0 the row seeded 1 << 16 again).
 *         The rate (fvm.c fvm_compile, FL_FULL): t read with a bit operator, or y tw fb ca, the full rate; else 22 kHz
 * The reference: tests/funclib_ref.mjs (the design's JS model), tests/funclib_test.c against it. */
#define FL_ST 16u                /* the state words a voice */
#define FL_LINE 766u             /* the line (int16, after the voices' 512 B in the COMB line's 2 KB, 4-aligned) */
#define FL_FULL 0x40u            /* (B2) fvm_prog_t lib: a FUNC at the full rate (t's bits read with a bit operator, or y
                                  * tw fb ca: voice.c vh_always), never at half */
#define FL_DUCK 0x20u            /* .. dk() read: the part a kick of DUCK's (fx.c duck_sk: not ducked itself) */
#define FL_YRUN 0x80u            /* .. y read: the program a sample at a time, its result kept in the voice's word 15 */
enum { FL_NW, FL_SW, FL_PL, FL_SS, FL_HM, FL_FM, FL_FO, FL_CR, FL_EV, FL_DU, FL_PE, FL_AG, FL_HX, FL_SQ, FL_SX, FL_CD,
       FL_HZ, FL_RF, FL_RH, FL_RB, FL_SL, FL_DS, FL_TH, FL_AT, FL_KS, FL_DL, FL_WT,
       FL_Y, FL_TW, FL_FB, FL_LG, FL_LZ, FL_CA,    /* (B2: the owner's "errors are material" calls) */
       FL_DK,                                      /* (the kick's DUCK from a FUNC part) */
       FL_BT, FL_BN, FL_BH, FL_N };                /* (SWARM: the devices around, fl_bt) */
/* each: its name, its arguments (two bits each, the first lowest: 1 FIX, 2 INT, 3 a string, lz's fourth a number written
 * in the text), its state words, its flags (1 reads t, 2 reads P, 4 its result INT, 8 the line, 16 the full rate: the
 * program runs at FS, never at half, fvm_prog_t full; 32 y: the program a sample at a time, its result kept) */
static const struct { char nm[2]; uint8_t ar, st, fl; } FVM_LIB[FL_N] = {
    {{'n','w'},1,0,1}, {{'s','w'},1,0,1}, {{'p','l'},5,0,1}, {{'s','s'},5,0,1}, {{'h','m'},9,0,1}, {{'f','m'},21,0,1},
    {{'f','o'},5,0,0}, {{'c','r'},5,0,0}, {{'e','v'},21,0,0}, {{'d','u'},21,0,0}, {{'p','e'},21,0,0}, {{'a','g'},6,0,2},
    {{'h','x'},10,0,4}, {{'s','q'},7,0,2}, {{'s','x'},7,0,0}, {{'c','d'},10,0,0}, {{'h','z'},1,0,0}, {{'r','f'},21,2,0},
    {{'r','h'},21,2,0}, {{'r','b'},21,2,0}, {{'s','l'},5,1,0}, {{'d','s'},5,2,0}, {{'t','h'},1,0,0}, {{'a','t'},1,0,0},
    {{'k','s'},21,1,8}, {{'d','l'},21,1,8}, {{'w','t'},22,0,0},
    {{'y',0},0,1,48}, {{'t','w'},1,1,20}, {{'f','b'},9,0,16}, {{'l','g'},1,1,0}, {{'l','z'},213,3,0}, {{'c','a'},10,2,20},
    {{'d','k'},1,1,0}, {{'b','t'},2,1,0}, {{'b','n'},0,0,4}, {{'b','h'},2,0,0},
};
/* (DUCK from FUNC) dk(a): a, and a kick of MASTER > DUCK each time the age a starts again (a new hit: it falls), as a
 * DRUM part's kick does (eng_drum.c); its part not ducked itself (fx.c duck_sk, set as its program is published) */
static volatile uint8_t duck_hit;
static uint8_t duck_sk __attribute__((section(".lowbuf")));   /* the parts a dk() kicks with: DUCK leaves them */
/* (SWARM, the owner's choice: JIANT FM's swarm as a formula input) the Bluetooth devices around, while MENU > SYSTEM >
 * BLUETOOTH is AIR (its scanner): each advertisement heard (the radio's interrupt, eng_input.c bt_air_tap) into fl_tap
 * (FL_BTN slots: a device keeps its slot while heard, 3 s; a new one a free slot or the longest unheard); the main loop
 * (bt.c fl_bt_step, every 10 ms) turns them into fl_bt: each slot's closeness 0..32767 (the RSSI level as PROX's FAR /
 * NEAR points map it, or a fixed range when not calibrated; smoothed), the nearest (with ON's link: PROX itself), the
 * count, the ids. The audio only reads fl_bt (bt() smooths it again a sample at a time in its voice's word). BLUETOOTH
 * OFF, no devices: all 0. The emulator writes fl_bt from its simulated swarm (web/emu/bt_sim.h) */
#define FL_BTN 4u
static struct { uint32_t id[FL_BTN]; uint16_t ms[FL_BTN]; uint8_t lv[FL_BTN]; } fl_tap __attribute__((section(".lowbuf")));
static struct { uint32_t id[FL_BTN]; uint16_t px[FL_BTN], near; uint8_t n; } fl_bt __attribute__((section(".lowbuf")));
static int fvm_lib_find(const char *s)                  /* the call named s (-1: none; y alone a single letter) */
{
    if (!s[0] || (s[1] && s[2]))
        return -1;
    for (uint32_t k = 0; k < FL_N; k++)
        if (FVM_LIB[k].nm[0] == s[0] && FVM_LIB[k].nm[1] == s[1])
            return (int)k;
    return -1;
}
/* DRUM-W's tables (drumx_voice.c: the same declaration, drawn by its main loop's dw_poll; not drawn yet, a sine) */
static int8_t dw_tab[24][4][33] __attribute__((section(".pool"), aligned(4)));   /* (v1.3b5: 16 .. 23 the user tables, wt_play.c) */
static volatile uint32_t dw_have;

/* ---- the arithmetic: log2, 2^x (Q16, polynomials to 2e-6), x^c, tanh, atan */
static inline int64_t clamp64(int64_t v, int64_t lo, int64_t hi) { return v < lo ? lo : v > hi ? hi : v; }
static int32_t fl_l2(uint32_t x)                        /* log2(x / 65536), Q16 (x > 0) */
{
    static const int32_t C[7] = {-6743959, 32023877, -73718619, 122279622, -192617975, 387211519, 570};
    uint32_t m = 31u - (uint32_t)__builtin_clz(x), k;
    int64_t u = (int64_t)(m >= 28u ? x >> (m - 28u) : x << (28u - m)) - (1 << 28), a = C[0];
    for (k = 1; k < 7u; k++)
        a = ((a * u) >> 28) + C[k];
    return ((int32_t)m - 16) * 65536 + (int32_t)(a >> 12);
}
static int64_t fl_m2(int64_t u)                         /* 2^u, u 0 .. 1 (Q28): 1 .. 2 (Q28, to 3e-9) */
{
    static const int32_t C[7] = {58727, 332533, 2599685, 14892914, 64486384, 186065212, 268435457};
    int64_t a = C[0];
    uint32_t k;
    for (k = 1; k < 7u; k++)
        a = ((a * u) >> 28) + C[k];
    return a;
}
static int32_t fl_e2(int32_t y)                         /* 2^(y / 65536), Q16 (saturated) */
{
    int32_t e = y >> 16;
    int64_t a;
    if (e >= 15)
        return 0x7FFFFFFF;
    if (e < -28)
        return 0;
    a = fl_m2((int64_t)(y & 0xFFFF) << 12);
    return e >= 12 ? (int32_t)(a << (e - 12)) : (int32_t)(a >> (12 - e));
}
static int32_t fl_pow(int32_t x, int32_t c)             /* x^c, x 0 .. 1, c >= 0 (Q16) */
{
    if (c <= 0)
        return 65536;
    if (x <= 0)
        return 0;
    if (x >= 65536)
        return 65536;
    return fl_e2((int32_t)(((int64_t)c * fl_l2((uint32_t)x)) >> 16));
}
static int32_t fl_th(int32_t x)                         /* tanh: the table to 2, doubled past (tanh 2u = 2t / (1 + t^2)) */
{
    int32_t a = x < 0 ? -x : x, t, k;
    if (a >= 8 << 16)
        t = 65536;
    else {
        k = a < 2 << 16 ? 0 : a < 4 << 16 ? 1 : 2;
        t = softclip(a >> (1 + k)) * 2;
        while (k--)
            t = (int32_t)(((uint64_t)t << 17) / (uint32_t)(65536 + (((int64_t)t * t) >> 16)));   /* (unsigned: no __divdi3) */
    }
    return x < 0 ? -t : t;
}
static int32_t fl_at(int32_t x)                         /* atan(x) 2 / pi */
{
    static const int32_t C[6] = {170887873, -56847934, 33096576, -19934663, 9027076, -2011476};
    int32_t a = x < 0 ? -x : x, z = a > 65536 ? (int32_t)((1ull << 32) / (uint32_t)a) : a, k;
    int64_t u = (int64_t)z << 12, u2 = (u * u) >> 28, s = C[5];
    for (k = 4; k >= 0; k--)
        s = ((s * u2) >> 28) + C[k];
    s = ((s * u) >> 28) >> 12;
    if (a > 65536)
        s = 65536 - s;
    return x < 0 ? -(int32_t)s : (int32_t)s;
}
/* MIDI n (Q16, 0 .. 135) to its phase increment a sample at FS (Q32 turns): 440 Hz x 2^((n - 69) / 12), to 1e-8 (a
 * phase from t exact for minutes); 0 at n <= 0 */
static uint32_t fl_inc(int32_t n)
{
    int64_t x;
    if (n <= 0)
        return 0;
    x = ((int64_t)((n > 135 << 16 ? 135 << 16 : n) - (69 << 16)) * 89478485) >> 18;   /* octaves from A4, Q28 */
    return (uint32_t)((685636503ll * fl_m2(x & ((1 << 28) - 1))) >> (32 - (int32_t)(x >> 28)));   /* (440 / FS 2^36) */
}
static int32_t fl_b36(uint32_t c)
{
    return c >= '0' && c <= '9' ? (int32_t)c - '0' : c >= 'A' && c <= 'Z' ? (int32_t)c - 55 : c >= 'a' && c <= 'z' ? (int32_t)c - 87 : -99;
}
static const uint16_t FL_HMR[32] = {   /* hm: 0.55 / j (Q16) */
    36045, 18022, 12015, 9011, 7209, 6007, 5149, 4506, 4005, 3604, 3277, 3004, 2773, 2575, 2403, 2253,
    2120, 2002, 1897, 1802, 1716, 1638, 1567, 1502, 1442, 1386, 1335, 1287, 1243, 1201, 1163, 1126};
static const uint8_t FL_CHORD[8][4] = {{0,4,7,12},{0,3,7,12},{0,4,7,10},{0,3,7,10},{0,4,7,11},{0,5,7,12},{0,3,7,14},{0,7,12,19}};
static const int32_t FL_SSK[7] = {-65536, -40632, -20316, 0, 19005, 39322, 65536};   /* ss: the detunes (x d) */
static const uint16_t FL_SSG[7] = {6144, 7168, 8192, 10240, 8192, 7168, 6144};      /* .. the gains / 3.2 (Q15) */
typedef struct { uint32_t k1, k2; int32_t v; uint32_t nk, ni, sk1, sk2, si[7]; } fl_cache_t;   /* what is kept while its
                                                         * operands stay (a block): a division, a note's increment, ss's */
static uint32_t fl_incc(fl_cache_t *ca, int32_t n)
{
    if (ca->nk != (uint32_t)n || !ca->ni) { ca->nk = (uint32_t)n; ca->ni = fl_inc(n); }
    return ca->ni;
}
static int32_t fl_line(const fvm_env_t *e, int32_t *st, int32_t x, int32_t d, int32_t g, int ks)   /* ks() dl() on the line:
                                                          * d (Q16 samples) behind, the new sample x + g the feedback */
{
    int16_t *L = e->line;
    uint32_t w = (uint32_t)*st % FL_LINE, i0, i1, ip;
    int32_t rp = (int32_t)(w << 16) - d, fr, a, b, y, fb;
    if (rp < 0)
        rp += (int32_t)(FL_LINE << 16);
    i0 = (uint32_t)rp >> 16;
    fr = rp & 0xFFFF;
    i1 = i0 + 1u == FL_LINE ? 0u : i0 + 1u;
    ip = i0 ? i0 - 1u : FL_LINE - 1u;
    a = L[i0];
    b = L[i1];
    y = a + (((b - a) * fr) >> 16);
    fb = ks ? (int32_t)(mul64(y + L[ip], g) >> 17) : (int32_t)(mul64(y, g) >> 16);   /* (cpufix: core.h's) */
    fb += x >> 1;
    L[w] = (int16_t)(fb > 32767 ? 32767 : fb < -32767 ? -32767 : fb);
    *st = (int32_t)(w + 1u == FL_LINE ? 0u : w + 1u);
    return ks ? y * 2 : x + y * 2;
}
static __attribute__((noinline)) int32_t fl_mq(int32_t a, int32_t b) { return (int32_t)(mul64(a, b) >> 16); }   /* (B2) */
/* one sample of call id: a b c its arguments (raw), t P the voice's clock and beat, st its state (0: none), s the string */
static __attribute__((minsize)) int32_t fl_one(uint32_t id, uint32_t ua, uint32_t ub, uint32_t uc, const fvm_env_t *e, uint32_t t, uint32_t P,
                      int32_t *st, fl_cache_t *ca, uint32_t s)
{
    int32_t a = (int32_t)ua, b = (int32_t)ub, c = (int32_t)uc, y, k;
    uint32_t inc, ph, D, sr = (uint32_t)FS >> e->sh, j;
    switch (id) {
    case FL_NW:
        return (int32_t)((t * fl_incc(ca, a)) >> 16);
    case FL_SW:
    case FL_PL:
    case FL_HM:
    case FL_FM:
        if (!(inc = fl_incc(ca, a)))
            return 0;
        ph = t * inc;
        D = inc << e->sh;
        if (id == FL_SW)
            return osc_saw(ph, D) * 2;
        if (id == FL_PL) {
            uint32_t d = (uint32_t)clamp(b, 1311, 64225);
            return (((int32_t)(ph >> 16) < (int32_t)d ? 32767 : -32768) + blep(ph, D) - blep(ph - (d << 16), D)) * 2;
        }
        if (id == FL_HM) {
            for (y = 0, j = 1; j <= (ub < 32u ? ub : 32u) && (uint64_t)inc * j < (0x80000000u >> e->sh); j++)
                y += (sine_i(ph * j) * (int32_t)FL_HMR[j - 1u]) >> 15;
            return y;
        }
        ph += (uint32_t)(((int64_t)c * sine_i(t * (uint32_t)(((int64_t)inc * b) >> 16))) << 1);
        return sine_i(ph) * 2;
    case FL_SS:
        if (a <= 0)
            return 0;
        if (ca->sk1 != ua || ca->sk2 != ub || !ca->si[3]) {
            ca->sk1 = ua; ca->sk2 = ub;
            for (j = 0; j < 7u; j++) ca->si[j] = fl_inc(a + (int32_t)(mul64(FL_SSK[j], b) >> 16));
        }
        for (y = 0, j = 0; j < 7u; j++) {
            inc = ca->si[j];
            y += (osc_saw(t * inc + j * 588410176u, inc << e->sh) * FL_SSG[j]) >> 14;
        }
        return y;
    case FL_FO:
        y = (int32_t)((mul64(a, b) >> 18) + 16384) & 0xFFFF;
        return y < 32768 ? 4 * y - 65536 : 196608 - 4 * y;
    case FL_CR:
        b = b < 65536 ? 65536 : b;
        if (ca->k1 != (uint32_t)b) { ca->k1 = (uint32_t)b; ca->v = (int32_t)((1ull << 32) / (uint32_t)b); }   /* 1 / k */
        y = (int32_t)(((mul64(a, b) >> 16) + 32768) >> 16);
        return y * ca->v;
    case FL_EV:
    case FL_DU:
    case FL_PE:
        if (a < 0 || (id == FL_PE && b <= 0))
            return 0;
        y = (int32_t)clamp64((mul64(a, b) >> 16), 0, 65536);
        if (id == FL_DU)
            return fl_pow(y, c);
        if (id == FL_EV)
            return fl_pow(65536 - y, c);
        c = c < 0 ? 0 : c;
        if (ca->k1 != ub || ca->k2 != uc) {             /* r (c + 1) */
            ca->k1 = ub; ca->k2 = uc;
            ca->v = (int32_t)(mul64(b, c + 65536) >> 16);
        }
        return ca->v > 0 ? (int32_t)(((uint64_t)(65536 - fl_pow(65536 - y, c + 65536)) << 16) / (uint32_t)ca->v) : 0;
    case FL_AG: {
        uint32_t m = ua, L = m > 0xFFFFu ? 32u : 16u, st0, p0;
        int64_t pr;
        if (b <= 0)
            return 0;
        pr = ((int64_t)P * b) >> 16;
        st0 = (uint32_t)(pr >> 16) % L;
        p0 = L - 1u - st0;                              /* (v1.2b2, DRUM-F's cost) the steps back from st0 as bits up
                                                         * from 0: the mask turned by p0, its lowest set bit the age's
                                                         * steps (was a division a step looked at; the same ages) */
        m = L == 32u ? (p0 ? m >> p0 | m << (32u - p0) : m) : ((m | m << 16) >> p0) & 0xFFFFu;
        if (m) {
            for (j = 0; !(m & 1u); j++) m >>= 1;
            if (ca->k1 != ub) { ca->k1 = ub; ca->v = (int32_t)((1ull << 32) / (uint32_t)b); }
            return (int32_t)((((int64_t)j << 16 | (pr & 0xFFFF)) * ca->v) >> 16);
        }
        return 1000 << 16;
    }
    case FL_HX:
        return (int32_t)(((ua & 0xFFFFu) >> (15u - (ub & 15u))) & 1u);
    case FL_SQ:
    case FL_SX: {
        uint32_t len = s >> 8;
        int32_t i = id == FL_SQ ? (int32_t)(((int64_t)P * a) >> 32) : a >> 16;
        if (!e->txt || !len)
            return -99 * 65536;
        i %= (int32_t)len;
        return fl_b36((uint8_t)e->txt[(s & 255u) + (uint32_t)(i < 0 ? i + (int32_t)len : i)]) * 65536;
    }
    case FL_CD:
        return (FL_CHORD[ua & 7u][ub & 3u] + 12 * (int32_t)(ub >> 2)) * 65536;
    case FL_HZ:
        return (int32_t)(((uint64_t)fl_incc(ca, a) * FS) >> 16);
    case FL_RF:
    case FL_RH:
    case FL_RB: {
        int64_t m1, m2, d;
        int32_t f, q, z;
        if (!st)
            return 0;
        f = clamp(b, 10 << 16, (int32_t)(sr * 29491u));
        q = clamp(c, 0, 64225);
        k = 65536 - fl_e2(-(int32_t)((((int64_t)f * 882827) >> 32) << e->sh));
        k = k > 64881 ? 64881 : k;
        z = q + (int32_t)(((uint64_t)q << 16) / (uint32_t)(65536 - k));
        m1 = st[0]; m2 = st[1];
        d = m1 - m2;
        m1 += ((int64_t)k * (a - m1 + ((z * d) >> 16))) >> 16;
        m2 += ((int64_t)k * (m1 - m2)) >> 16;
        st[0] = (int32_t)clamp64(m1, -(32 << 16), 32 << 16);   /* (+-32: the model's 64 reads as a ROM address, build.py) */
        st[1] = (int32_t)clamp64(m2, -(32 << 16), 32 << 16);
        return id == FL_RF ? st[1] : id == FL_RH ? a - st[1] : st[0] - st[1];
    }
    case FL_SL:
        if (!st)
            return 0;
        {   /* JS's max(-r, min(r, x - s)) */
            int64_t d = (int64_t)a - st[0];
            d = d < b ? d : b;
            d = d > -(int64_t)b ? d : -(int64_t)b;
            st[0] = (int32_t)(st[0] + d);
        }
        return st[0];
    case FL_DS:
        if (!st)
            return 0;
        if (ca->k1 != ub) {                             /* the step a sample, Q32 turns */
            ca->k1 = ub;
            ca->v = (int32_t)(b <= 0 ? 0 : (uint32_t)clamp64((int64_t)((((uint64_t)b << 16) + sr - 1) / sr), 0, 0xFFFFFFFFll));   /* (up:
                                                         * a rate dividing the rate's turns on time) */
        }
        {
            uint32_t q = (uint32_t)st[0] + (uint32_t)ca->v;
            if (q < (uint32_t)st[0])                    /* a turn: the sample held */
                st[1] = a;
            st[0] = (int32_t)q;
        }
        return st[1];
    case FL_TH:
        return fl_th(a);
    case FL_AT:
        return fl_at(a);
    case FL_KS:
    case FL_DL:
        if (!st || !e->line)
            return 0;
        if (id == FL_KS) {
            if (ca->k1 != ub) {                         /* the period, Q16 samples */
                ca->k1 = ub;
                inc = fl_inc(b) << e->sh;
                ca->v = inc ? (int32_t)clamp64((int64_t)((1ull << 48) / inc), 2 << 16, (FL_LINE - 2u) << 16) : (int32_t)((FL_LINE - 2u) << 16);
            }
            return fl_line(e, st, a, ca->v, c, 1);
        }
        y = (int32_t)clamp64(((int64_t)b * (sr * 65536u / 1000u)) >> 16, 1 << 16, (FL_LINE - 2u) << 16);
        return fl_line(e, st, a, y, c, 0);
    case FL_WT: {
        uint32_t tb = ua - 16u < 8u && ((dw_have >> ua) & 1u) ? ua : ua & 15u, f, i, pf;   /* (v1.3b5: wt(16 .. 23) U1 .. U8;
                                                         * one missing: the formula of its number) */
        int32_t mm = clamp(c, 0, 65536) * 3, r0, r1, mf;
        const int8_t *A, *B;
        if (!((dw_have >> tb) & 1u))
            return sine_i(ub << 16) * 2;
        f = (uint32_t)mm >> 16;
        f = f > 2u ? 2u : f;
        mf = mm - (int32_t)(f << 16);
        i = (ub & 0xFFFFu) >> 11;
        pf = (ub << 5) & 0xFFFFu;
        A = dw_tab[tb][f];
        B = dw_tab[tb][f + 1u];
        r0 = A[i] * 65536 + (A[i + 1u] - A[i]) * (int32_t)pf;
        r1 = B[i] * 65536 + (B[i + 1u] - B[i]) * (int32_t)pf;
        return (int32_t)((r0 + (mul64(r1 - r0, mf) >> 16)) / 127);
    }
    case FL_DK:
        if (st) {
            if (a < st[0])
                duck_hit = 1;
            st[0] = a;
        }
        return a;
    case FL_BT:                                         /* a device's closeness (-1: the nearest), smoothed (~5 ms) */
        y = (int32_t)(a < 0 ? fl_bt.near : ua < FL_BTN ? fl_bt.px[ua] : 0u) * 2;
        if (st)
            y = st[0] += (y - st[0]) >> (8u - e->sh);
        return y;
    case FL_BN:
        return fl_bt.n;
    case FL_BH:                                         /* a device's own number 0 .. 1 (0: none) */
        return ua < FL_BTN && fl_bt.id[ua] ? (int32_t)(fvm_hash(fl_bt.id[ua]) >> 16) : 0;
    case FL_Y:                                          /* the program's last result (fvm_func_run keeps it) */
        return st ? st[0] : 0;
    case FL_TW:                                         /* a time of the voice's own: a advances it a sample (Q8 kept) */
        if (!st)
            return 0;
        st[0] += (a >> 8) * (1 << e->sh);
        return st[0] >> 8;
    case FL_FB: {                                       /* x as a float32: its 23 - b low mantissa bits cleared */
        uint32_t m = a < 0 ? 0u - ua : ua, k;
        b = clamp(b, 0, 23);
        if (m && (k = 31u - (uint32_t)__builtin_clz(m)) > (uint32_t)b)
            m &= ~((1u << (k - (uint32_t)b)) - 1u);
        return a < 0 ? -(int32_t)m : (int32_t)m;
    }
    case FL_LG:                                         /* the logistic map x r (1 - x), a sample a step */
        if (!st)
            return 0;
        y = st[0] > 0 && st[0] < 65536 ? st[0] : 24576;
        y = fl_mq(fl_mq(clamp(a, 0, 4 << 16), y), 65536 - y);
        st[0] = y;
        return y;
    case FL_LZ: {                                       /* Lorenz, Euler a sample: a b c sigma rho, beta the text's (+-100,
                                                         * +-127: each product inside 32 bits) */
        int32_t x, w, z, h;
        if (!st)
            return 0;
        if (!(st[0] | st[1] | st[2]))
            st[0] = 65536;
        h = clamp(fl_mq(a, 328) << e->sh, 0, 983);     /* (dt 0.005 a sample at 1, 0.015 at most) */
        b = clamp(b, -(100 << 16), 100 << 16);
        c = clamp(c, -(100 << 16), 100 << 16);
        x = st[0]; w = st[1]; z = st[2];
        st[0] = clamp(x + fl_mq(fl_mq(b, w - x), h), -(100 << 16), 100 << 16);
        st[1] = clamp(w + fl_mq(fl_mq(x, c - z) - w, h), -(100 << 16), 100 << 16);
        st[2] = clamp(z + fl_mq(fl_mq(x, w) - fl_mq(z, (int32_t)(int16_t)s << 8), h), -(100 << 16), 100 << 16);
        return fl_mq(x, 3277);
    }
    case FL_CA: {                                       /* rule a's 32 cells: x's cell, a generation every 32 */
        uint32_t r, g = (ub >> 5) + 1u;
        if (!st)
            return 0;
        r = st[0] ? (uint32_t)st[0] : 1u << 16;
        if ((uint32_t)st[1] != g) {
            if (st[1]) {
                uint32_t q = 0;
                for (j = 0; j < 32u; j++)
                    q |= ((ua >> (((r >> ((j + 1u) & 31u)) & 1u) << 2 | ((r >> j) & 1u) << 1 | ((r >> ((j - 1u) & 31u)) & 1u))) & 1u) << j;
                r = q ? q : 1u << 16;
            }
            st[1] = (int32_t)g;
        }
        st[0] = (int32_t)r;
        return (int32_t)((r >> (ub & 31u)) & 1u);
    }
    }
    return 0;
}
/* call in's n samples from i0 (the block's, or one: fvm_func_run): L its first argument and its result, Y Z the others */
static __attribute__((noinline, minsize)) void fvm_lib_blk(const fvm_ins_t *in, const fvm_env_t *e, uint32_t i0, uint32_t n,
                                                  uint32_t *L, const uint32_t *Y, const uint32_t *Z)
{
    uint32_t id = in->k & 63u, i;
    int32_t *st = e->ls && FVM_LIB[id].st ? e->ls + ((in->k >> 8) & 15u) : 0;
    const uint32_t *T = e->arr[FA_T], *P = e->arr[FA_BEAT];
    fl_cache_t ca = {~0u, ~0u, 0};
    for (i = 0; i < n; i++)
        L[i] = (uint32_t)fl_one(id, L[i], Y ? Y[i] : 0u, Z ? Z[i] : 0u, e, T ? T[i0 + i] : 0u, P ? P[i0 + i] : 0u, st, &ca,
                                in->k >> 16);
}
