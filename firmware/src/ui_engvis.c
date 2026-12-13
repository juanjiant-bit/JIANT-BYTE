/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Juan Ignacio Antonucci (Juan Jiant) */
/* (JIANT 0.9.4) Three engines draw their own creature where every other engine draws its being (ui_being.c): EDIT's
 * SOUND (ui_lzedit.c graph_sound_lz, on the left) and HOME's BEING (ui_lzhome.c, large in the middle); DRUM-X's kit
 * on EDIT > KIT and SOUND 1..4 (the whole panel), the colony staying on KIT 2, KIT 3 and X-MOD. Line art only,
 * antialiased (ui_organic.c og_line), in the beings' thermal colours (bg_col: heat_col; GREY and MONO their greys),
 * from small point tables (int8) and the synthesis state the UI already reads; nothing in the audio path. Each moves
 * only with its sound: in silence it rests (its time runs with the level, as the beings').
 *   VOICE   (0.9.9, "Tracto vivo") the vocal tract, close (the mouth and the neck; the crown off the panel): the head's
 *           outline a faint ghost, the tract a glowing tube of two walls from the lips over the palate and the velum
 *           down the pharynx to the glottis, the trachea under it. The tongue (the tube's floor) takes its height from
 *           F1 and its front / back from F2 (the vowel sounding: sing_view's formants with WORDS on, VOWEL / VOWEL2 /
 *           TALK without), the jaw opens down (and forward) with F1, the lips round (o u w sh) or close (p b m), the
 *           lower lip on the teeth (f v), the tongue's tip, blade or body on the place of the consonant (sing.c
 *           PHON[].place), hot where it closes; the velum drops for m n ng and a branch to the nose opens. The voicing
 *           sends glottal pulses up the tube (each a bulge, through the nose with m n ng), shakes the vocal folds (a V
 *           opening and shutting) and sends sound waves out of the mouth (the nose); turbulence at the constriction for
 *           the frication (s sh f x, the bursts) and at the glottis for the aspiration (h, BREATH); a damped nod at each
 *           vowel's onset (WORDS off: a note's), a slow sway and breath with the level.
 *   ANIMAL  a creature between a bird, an insect and a mammal: its outline, legs, wing, antennae / ears / crest are
 *           the same points in the three (VX_AN), mixed by weights that glide (a metamorphosis, ~0.6 s) to the MODE's
 *           animal (CMOS WHSTL a bird, PULSE WING an insect, GLOTT a mammal), leaned by SIZE past its presets' sizes
 *           (smaller: towards the insect; larger: the mammal) and stirred by CHAOS. With the call (each voice's syllable envelope, CMOS's
 *           chirp gate, WHSTL's syrinx amplitude): the beak / jaw opens and the throat (syrinx, larynx) swells, the
 *           wings buzz at the pulse rate (PULSE, WING), the legs stridulate, the ribs breathe (GLOTT).
 *   DRUM-X  the kit as a colony of small beings with eyes and a mouth, standing as a drum kit does: the kick large in
 *           the middle (its core hot), the snare flat on its stand, the toms on little legs, the hi-hat two shells (CH
 *           together, OH the top one lifted, its mouth open), the crash on a long stem and the cowbell a small head (BELL),
 *           the clap two little ones clapping together, the rim (RS) a spark on the snare's edge. A hit squashes its
 *           being (springing back), shuts its eyes and opens its mouth in a shout, as hard as the hit (the lane's own
 *           envelope: its velocity, its accent; it recovers with the sound's DECAY): a GHOST a small squash, a FLAM two
 *           (its hit to come a shadow), a ratchet repeated squashes. On EDIT > KIT (EDIT 1) the sound last struck named
 *           over it; on SOUND 1..4 the sound edited lit and named; HOME's BEING for a DRUM track. KIT 2, KIT 3 and
 *           X-MOD keep the colony of 0.5 (ui_being.c graph_colony: a being per sound, in two rows).
 * (JIANT 0.9.6) Six more, ported from the approved mock-up (the family's): line art in the same thermal colours (the JIANT
 * palette: DRUM-X's ramp, the mock-up's; the others as the beings), each moving only with its sound, the bichos' face
 * (vx_face) and outline (vx_blob) shared with DRUM-X's beings:
 *   ANALOG  CÉLULA: a cell whose membrane (three isotherms) is two cycles of the oscillators (WAVE, MORPH, DETUNE, MIX,
 *           NOISE, INT) through the filter (CUT on the note, RES) and DRIVE, in polar form; spikes where DRIVE clips it, a
 *           ring at CUT glowing and spreading with RES, cilia with NOISE, the two oscillators orbiting at DETUNE's beat
 *   FM6     COLONIA: the six operators as bichos wired as the algorithm (FM6_CELL, fm6_routes: carriers on the output's
 *           floor, modulators above), each as large and hot as its LEVEL times its envelope now (the sounding notes'),
 *           its spikes its RATIO, pulses down the wires, FB a curled tail; on EDIT, on OPERATOR / OPERATOR 2 (the
 *           operator picked in the accent, DETUNE a shimmer) and HOME. OP ENV: the envelope, its bicho riding it
 *   WHEEL   TUBÍCOLAS: nine tube worms, one a drawbar, as tall as its level (the digits under them), their crowns as
 *           many tentacles as the harmonic; the rotor a current bending them (its real phase and speed), PERC the
 *           worm it strikes, CLICK bubbles, DUST motes
 *   WEST    (V10.7.36, NOISE's ENJAMBRE before) LA ONDA PLEGADA: the folded wave as the engine folds it, brighter and
 *           further folded as the gate opens, the lamp glowing above it, DUST's motes, a face under it
 *   PHASE   CARACOL: a snail whose shell's chambers sit at the bent phase (WAVE / WAVE2 at DCW, crowding where it
 *           rushes), the foot's sole the wave, FB frays the spiral, SUB its outer whorl, the eyestalks pulling in on a
 *           note; the second line a little one following (RING a thread)
 *   LOFI    ORGANISMO DE CIRCUITO: a caterpillar whose two skins are the last 256 samples out (the scope's: nothing more
 *           from the audio), 8 segments the byte's bits (BYTE: the highest next to the head; the legs lift with their bit,
 *           the antennae the two lowest), lit by the wave's level elsewhere (FLOAT, PLS TRI SAW NOIS WRAM)
 * (JIANT 0.9.9-snd5) Two more, the same family's:
 *   STRING  TEJEDORA: a spider on its web, one thread a voice sounding, each thread the string itself (its delay
 *           line, one period of what the loop holds now: the real standing wave, ringing down as it decays); the
 *           spider sits at POS on the top thread and plucks with a front leg at each note (saws while BOW feeds it), a
 *           cocoon under the web as large as SIZE glows with BODY; BRIGHT warms the silk
 *   ADD     (MEDUSA, the jellyfish of its partials, until V10.7.13: gone for GEN's FORM MY LOOP; the being now)
 * Each takes a rectangle (vx_draw: EDIT's left panel, HOME's middle, or a whole panel) and scales to it.
 * State: vxs (in the pool: no global of the RAM region moves). MENU > ANIM OFF: they rest. */
#define VX_POOL __attribute__((section(".pool"), aligned(4)))
#define VX_CODE __attribute__((noinline))                 /* (each creature its own function: its size on its own) */
#define VX_SEG BTAPP_FN                                  /* (V10.48) LOFI's, ANIMAL's and STRING's creatures in the Bluetooth
                                                         * segment (the app slot full): without it vx_draw says none (the
                                                         * being instead) */
#define VX_NE 9                                          /* the creatures: VOICE ANIMAL DRUM-X ANALOG FM6 WHEEL WEST PHASE LOFI
                                                         * ((0.9.9-snd5) STRING ADD: PHASE's and WHEEL's slots, below) */
typedef struct { int32_t cx, cy, s; } vxf_t;            /* a unit (Q4: 16) -> Q4 px: c + u * s / 256 */
static struct {
    uint32_t tm[VX_NE], fr[VX_NE];                       /* each one's time (it runs with its sound), the frame it ran */
    int32_t en[VX_NE];                                   /* its level now (0..256) */
    uint32_t mt[VX_NE], ms[VX_NE];                       /* (0.9.6) the mock-up's time (Q8 frames, 30 a second: with the sound), ms */
    uint32_t nage[VX_NE], nms[VX_NE];                    /* .. the newest note seen (voice_t.age), when it came (fm1_ms) */
    int16_t wv[256];                                     /* ANALOG's / PHASE's two cycles; LOFI's last 256 samples out (Q12) */
    uint32_t rph[2], bub[9], fhold;                      /* WHEEL: the rotors as last seen sounding, CLICK's bubbles; OP ENV's hold */
    int16_t bd[8];                                       /* LOFI: the byte's bits, slewed (0..256) */
    uint32_t crawl, cmt;                                 /* .. its crawl (16-bit turns), the time it was taken at */
    int16_t dal, frel;                                   /* lines drawn this much fainter (256 - alpha); OP ENV: the release from */
    int16_t art[11];                                     /* VOICE: the articulation, slewed (vx_voice) */
    int16_t js, jc, hs, hc, hk;                          /* .. the jaw's turn (sin, cos Q15) about the condyle; the head's
                                                          * about the neck (the nod and the sway), its breath (Q15, - 1) */
    int32_t nod, nodv;                                   /* .. the nod (Q15 rad) and its speed: a damped spring, struck at a
                                                          * vowel's onset (WORDS off: a note's) */
    uint32_t vmt, vph;                                   /* .. the mock-up's frames it has stepped; the sway's / breath's phase */
    uint16_t pw[2][4];                                   /* .. the glottal pulses (how far up the tract, Q16; 0 none), the
                                                          * waves leaving (their radius, Q4 units; 0 none) */
    uint8_t wh[4], pwn[2], pwi[2], pwk[2], vow;          /* .. the waves' heat; the pulses' / waves' nose bits, the next slot
                                                          * of each, the frames since the last; a vowel (1), its onset to come (2) */
    int16_t w[3];                                        /* ANIMAL: bird insect mammal weights (0..256) */
    uint8_t age[8], last;                                /* DRUM-X: each lane's age seen; the lane struck last */
    uint32_t hitm[8], tl[8], kms;                        /* .. its last hit (fm1_ms), its being's time; the ms drawn */
    uint8_t kc;                                          /* .. drawing it (its colours: vx_col) */
    uint8_t init;
} vxs VX_POOL;

/* DRUM-X's beings in the thermal ramp of the mock-up the kit was chosen from (cyan blue violet red orange yellow white:
 * the 0.6's, the JIANT palette); every other palette as the beings (bg_col) */
static const uint8_t VK_HP[8] = {0, 26, 51, 82, 118, 154, 200, 255};
static const uint16_t VK_HC[8] = {0x13D4u, 0x2DFCu, 0x4B5Fu, 0x8B7Fu, 0xFA49u, 0xFC43u, 0xFE87u, 0xFFFFu};
static uint16_t vx_col(int32_t h)
{
    uint32_t k = 0;
    if (h < -1)                                          /* (0.9.6: -2 the theme's: the operator picked, the mock-up's) */
        return T_THEME;
    if (h < 0)                                           /* (a muted sound: dim, as the colony's) */
        return T_DIM;
    h = clamp(h, 0, 255);
    if (!vxs.kc)
        return bg_col(h);
    while (k < 6u && h > VK_HP[k + 1u]) k++;
    return ux_mix(VK_HC[k], VK_HC[k + 1u], (h - VK_HP[k]) * 100 / (VK_HP[k + 1u] - VK_HP[k]));
}
/* (0.9.7) HOME's beings (ui_lzhome.c, variant A): the same ramp on JIANT, every other palette as the beings (bg_col) */
C2_IN static uint16_t vk_heat(int32_t h)   /* (v1.9.3: the second segment's, as vx_input) */
{
    uint32_t k = 0;
    h = clamp(h, 0, 255);
    while (k < 6u && h > VK_HP[k + 1u]) k++;
    return ux_mix(VK_HC[k], VK_HC[k + 1u], (h - VK_HP[k]) * 100 / (VK_HP[k + 1u] - VK_HP[k]));
}
static void vx_line(const vxf_t *f, int32_t x0, int32_t y0, int32_t x1, int32_t y1, int32_t h)
{
    int32_t X0 = f->cx + ((x0 * f->s) >> 8), Y0 = f->cy + ((y0 * f->s) >> 8);
    int32_t X1 = f->cx + ((x1 * f->s) >> 8), Y1 = f->cy + ((y1 * f->s) >> 8);
    og_line_a(X0, Y0, X1, Y1, vx_col(h), 256 - vxs.dal);
}
/* an ellipse (Q4 units), n sides, its top at angle a0 .. a1 (16-bit turns) */
static void vx_arc(const vxf_t *f, int32_t cx, int32_t cy, int32_t rx, int32_t ry, uint32_t a0, uint32_t a1, uint32_t n,
                   int32_t h)
{
    uint32_t i;
    int32_t px = 0, py = 0;
    for (i = 0; i <= n; i++) {
        uint32_t a = a0 + (uint32_t)(((uint64_t)(a1 - a0) * i) / n);
        int32_t x = cx + ((rx * og_cos(a)) >> 15), y = cy + ((ry * og_sin(a)) >> 15);
        if (i) vx_line(f, px, py, x, y, h);
        px = x;
        py = y;
    }
}
static uint32_t vx_mt(uint32_t ms) { return ms / 25u * 192u + ms % 25u * 192u / 25u; }   /* (codex/anim) ms -> the mock-up's
                                                         * Q8 frames (30 a second), whole: steps of any size add up the same */
/* the level of track t now (0..256: its part's peak, slewed: a hit at once, a quick fall), k: which drawing; its time
 * runs with it (once a frame) */
static int32_t vx_level(const track_t *t, uint32_t k, int32_t en_home)
{
    uint32_t dt = anim_fr - vxs.fr[k], dm = fm1_ms - vxs.ms[k], st = (anim_fr >> 1) - (vxs.fr[k] >> 1);   /* (codex/anim: the
                                                         * clock's ticks, not the frames; st: their pairs) */
    int32_t v, j;
    if (!dt)
        return vxs.en[k];
    if (dt > 8u) dt = 8u;
    vxs.fr[k] = anim_fr;
    vxs.ms[k] = fm1_ms;
    if (dm > 250u) dm = 250u;                            /* (a pause: no jump; codex/anim: 4 frames a second still the time) */
    if (vxs.en[k])                                       /* (0.9.6) the mock-up's time: 30 frames a second while it sounds */
        vxs.mt[k] += vx_mt(fm1_ms) - vx_mt(fm1_ms - dm);
    if (ANIM_OFF())
        return vxs.en[k] = 0;                            /* (ANIM OFF: at rest) */
    if (en_home >= 0)
        v = en_home;                                     /* (HOME: its own, eco_step's) */
    else {
        v = ((track_t *)t)->peak * 256 / 7000;
        ((track_t *)t)->peak = 0;
        v = v > 256 ? 256 : v;
        for (dm = 0, j = vxs.en[k]; dm < st && dm < 8u; dm++)   /* (the fall: a step each two ticks, as at full pace) */
            j = v > j ? v : j + (v - j - 2) / 3;
        v = j;
    }
    v = v > 4 ? v : 0;                                   /* (HOME's level rests a little above 0: silence) */
    vxs.en[k] = v;
    if (v)
        vxs.tm[k] += dt * (uint32_t)(120 + v * 4);
    return v;
}

/* ------------------------------------------------------------------------------------------------ DRUM-X --- */
/* the kit as a colony of small beings (units ~124 x 90: x right, y down, the floor at 40), each drum one with eyes and
 * a mouth: the kick large in the middle, the snare flat on its stand, the toms on little legs, the hi-hat two shells,
 * the crash on a long stem, the cowbell a small head over the kick, the clap two little ones clapping */
enum { VK_KICK, VK_SNARE, VK_CLAP, VK_HATC, VK_HATO, VK_TOM, VK_RIM, VK_BELL };
/* 256 * 2^(-ms / half), Q8 (the squash's fall) */
static int32_t vx_fall(uint32_t ms, uint32_t half)
{
    uint32_t n = ms / half;
    int32_t v;
    if (n > 8u) return 0;
    v = 256 >> n;
    return v - (int32_t)((uint32_t)v * (ms % half) / (2u * half));
}
/* a being's outline (ui_being.c bg_outline's, its lobes 3, the spikes' sharpness 4), squashed: at (x, y), radius r
 * (Q4 units), x stretched by ax / 256, then scaled sx sy / 256 about x and its foot (by: y's place after the squash) */
typedef struct { int32_t x, y, by, ax, sx, sy, sp, len, wob, rip, lob, shp; } vxb_t;   /* (0.9.6: lob lobes, shp 4 or 1) */
static void vx_blob(const vxf_t *f, const vxb_t *b, int32_t r, int outer, uint32_t t, uint32_t nv, int32_t h)
{
    uint32_t i, lb = (uint32_t)b->lob;
    int32_t px = 0, py = 0;
    for (i = 0; i <= nv; i++) {
        uint32_t th = (i % nv) * 65536u / nv;
        int32_t rr = r + ((((r * b->wob) >> 8) * ((9175 * og_sin(lb * th + t) + 3932 * og_sin((lb + 2u) * th - 2u * t)) >> 15)) >> 15), x, y;
        if (outer) {
            int32_t c2 = og_sin(((uint32_t)b->sp * th >> 1) + 0x4000u), p = c2 > 0 ? c2 : 0;
            if (b->shp > 1) {
                p = (p * p) >> 15;
                p = (p * p) >> 15;                       /* (c2^4) */
            }
            rr += (((((r * b->len) >> 8) * p) >> 15) * 26) >> 4;
            rr += ((((r * b->rip) >> 8) * og_sin(th * 18u + 3u * t)) >> 15) / 14;
        }
        x = b->x + (((((rr * og_cos(th)) >> 15) * b->ax) >> 8) * b->sx >> 8);
        y = b->by + ((((rr * og_sin(th)) >> 15) * b->sy) >> 8);
        if (i) vx_line(f, px, py, x, y, h);
        px = x;
        py = y;
    }
}
/* a small dot at (x, y) (Q4 units), radius r (Q4 px: under 1.5 px a 2 x 2 dot) */
static void vx_dot(const vxf_t *f, int32_t x, int32_t y, int32_t r, int32_t h)
{
    uint16_t c = vx_col(h);
    int32_t X = f->cx + ((x * f->s) >> 8), Y = f->cy + ((y * f->s) >> 8);
    if (r >= 32) {
        og_node(X, Y, r >> 4, c);
        return;
    }
    X = (X - 8) >> 4;
    Y = (Y - 8) >> 4;
    for (r = 0; r < 4; r++)
        og_plot(X + (r & 1), Y + (r >> 1), c, 256);
}
/* the bichos' face (DRUM-X's beings, the 0.9.6 creatures): two eyes ex either side of x at ey (shut: short lines,
 * else dots of er Q4 px), the mouth at my: a line mw either side, or open (mo) an ellipse mx wide; their heats */
static void vx_face(const vxf_t *f, int32_t x, int32_t ey, int32_t ex, int32_t er, int shut, int32_t my, int32_t mw,
                    int32_t mo, int32_t mx, int32_t he, int32_t hm, int32_t hl)
{
    int32_t k;
    for (k = -1; k <= 1; k += 2) {
        if (shut)
            vx_line(f, x + k * ex - 22, ey, x + k * ex + 22, ey, he);
        else
            vx_dot(f, x + k * ex, ey, er, he);
    }
    if (mo)
        vx_arc(f, x, my + mo / 2, mx, mo, 0, 65536u, 12, hm);
    else
        vx_line(f, x - mw, my, x + mw, my, hl);
}
/* a drum's being at (x, y), rx x ry (Q4 units): e its hit now (0..256: the lane's envelope), age since it (ms), t its
 * time (it runs with the sound), sp its spikes, len their length, legs (Q4 units, 0: none); lit 1 the sound edited, -1
 * muted. Struck it squashes (springing back with the hit's age), shuts its eyes and shouts (the mouth open) */
static void vx_bug(const vxf_t *f, int32_t x, int32_t y, int32_t rx, int32_t ry, int32_t e, uint32_t age, uint32_t t,
                   int32_t sp, int32_t len, int32_t legs, int32_t lit)
{
    vxb_t b;
    int32_t sq = e ? (((e * og_cos(age * 229u)) >> 15) * vx_fall(age, 115u)) >> 8 : 0;   /* (22 rad/s, e^-6t) */
    int32_t k, ey, ex, mo, hb = lit > 0 ? 50 : 0, ho = lit < 0 ? -1 : 41 + e * 77 / 256 + hb;
    int32_t hi = lit < 0 ? -1 : 92 + e * 90 / 256 + hb, he = lit < 0 ? -1 : 243;
    uint32_t nv = (uint32_t)clamp(((rx + ry) * f->s >> 12) * 2, 20, 64);
    if (nv < (uint32_t)sp * 3u) nv = (uint32_t)sp * 3u;
    if (sys_load) nv = nv * (sys_load == LOAD_ECO ? 1u : 2u) / (sys_load == LOAD_ECO ? 2u : 3u);   /* (LITE, ECO) */
    b.x = x;
    b.y = y;
    b.sx = 256 + sq * 90 / 256;
    b.sy = 256 - sq * 102 / 256;
    b.by = y + ry * (256 - b.sy) / 256;
    b.ax = rx * 256 / ry;
    b.sp = sp;
    b.len = len + e * 60 / 256;
    b.wob = 40 + e * 120 / 256;
    b.rip = e * 100 / 256;
    b.lob = 3;
    b.shp = 4;
    if (legs)
        for (k = -1; k <= 1; k += 2) {
            int32_t x1 = x + k * rx * 7 / 10, y1 = y + ry + legs * 6 / 10;
            vx_line(f, x + k * rx / 2, y + ry * 7 / 10, x1, y1, lit < 0 ? -1 : 56 + hb);
            vx_line(f, x1, y1, x + k * rx * 6 / 10, y + ry + legs, lit < 0 ? -1 : 56 + hb);
        }
    vx_blob(f, &b, ry, 1, t, nv, ho);                    /* the membrane (cold), the core */
    vx_blob(f, &b, ry * 66 / 100, 0, t, nv * 2u / 3u, hi);
    ey = b.by - ry * 15 * b.sy / 25600;
    ex = rx * 32 * b.sx / 25600;
    mo = e * ry * 4 / 2560;                              /* the eyes shut on a hard hit; the mouth a shout as loud as it */
    vx_face(f, x, ey, ex, ((ry * 12 / 100 * f->s) >> 12) << 4, e > 90, mo > 6 ? ey + ry * 32 * b.sy / 25600 : ey + ry * 3 / 10,
            ry * 15 / 100, mo > 6 ? mo : 0, ry * 18 / 100 + mo / 5, he, 205, lit < 0 ? -1 : 154);
}
/* the kit at (cx, cy) Q4 px, s: a unit's px (Q8); sel: the sound edited (lit), -1 none */
static void vx_kit(const track_t *t, int32_t cx, int32_t cy, int32_t s, int32_t en_home, int32_t sel)
{
    vxf_t f = {cx, cy, s};
    drum_lane_t *K = drum_kit_of(t);
    int32_t e[8], lt[8], en = vx_level(t, 2, en_home), i, k;
    uint32_t ag[8], now = fm1_ms, dt = now - vxs.kms;
    if (dt > 100u) dt = 100u;                            /* (a pause: no jump) */
    vxs.kms = now;
    vxs.kc = 1;
    for (i = 0; i < 8; i++) {                            /* each lane's hit now: its envelope (velocity, accent, decay) */
        int32_t a = K ? K[i].age : 255;
        lt[i] = dx_lane_muted((uint32_t)i) ? -1 : i == sel;
        e[i] = K && K[i].x.live && lt[i] >= 0 && !ANIM_OFF() ? clamp(K[i].x.ea >> 22, 0, 256) : 0;
        if (K && K[i].dm == 2u) e[i] = e[i] * 2 / 3;   /* (GHOST: a small squash) */
        if (K && a < vxs.age[i] && e[i]) {               /* a new hit (a FLAM's two, a ratchet's each) */
            vxs.hitm[i] = now;
            vxs.last = (uint8_t)i;
        }
        vxs.age[i] = (uint8_t)a;
        ag[i] = now - vxs.hitm[i] < 4000u ? now - vxs.hitm[i] : 4000u;
        if (en || e[i])                                  /* (its time runs with the sound: in silence it rests) */
            vxs.tl[i] += dt * (uint32_t)(60 * 256 + e[i] * 300) * 30u / 256000u;
    }
    vx_line(&f, -60 * 16, 40 * 16, 60 * 16, 40 * 16, 26);   /* the floor */
    /* the crash (BELL) on its stem */
    vx_line(&f, 46 * 16, -24 * 16, 48 * 16, 40 * 16, 41);
    vx_bug(&f, 44 * 16, -30 * 16, 16 * 16, 4 * 16, e[VK_BELL], ag[VK_BELL], vxs.tl[VK_BELL] + 3000u, 9, 40, 0, lt[VK_BELL]);
    /* the hi-hat: two shells on their stand, the top one lifting (OH: its mouth open), together on CH */
    {
        int32_t op = e[VK_HATO] > 5 ? 48 + e[VK_HATO] * 80 / 256 : e[VK_HATC] > 5 ? 0 : 24;
        vx_line(&f, -52 * 16, -2 * 16, -52 * 16, 40 * 16, 41);
        vx_bug(&f, -52 * 16, 0, 12 * 16, 54, e[VK_HATC] * 3 / 5, ag[VK_HATC], vxs.tl[VK_HATC], 12, 10, 0, lt[VK_HATC]);
        vx_bug(&f, -52 * 16, -5 * 16 - op, 12 * 16, 54, e[VK_HATC] > e[VK_HATO] ? e[VK_HATC] : e[VK_HATO],
               ag[VK_HATC] < ag[VK_HATO] ? ag[VK_HATC] : ag[VK_HATO], vxs.tl[VK_HATO] + 900u, 12, 10, 0,
               lt[VK_HATO] < 0 && lt[VK_HATC] < 0 ? -1 : lt[VK_HATO] > 0 || lt[VK_HATC] > 0);
    }
    /* the toms (TOM): two on little legs over the kick, the floor tom on longer ones */
    vx_bug(&f, -15 * 16, -14 * 16, 9 * 16, 7 * 16, e[VK_TOM], ag[VK_TOM], vxs.tl[VK_TOM] + 200u, 5, 20, 6 * 16, lt[VK_TOM]);
    vx_bug(&f, 15 * 16, -14 * 16, 9 * 16, 7 * 16, e[VK_TOM] * 3 / 4, ag[VK_TOM] + 30u, vxs.tl[VK_TOM] + 400u, 5, 20, 6 * 16, lt[VK_TOM]);
    vx_bug(&f, 40 * 16, 18 * 16, 11 * 16, 10 * 16, e[VK_TOM] / 2, ag[VK_TOM] + 60u, vxs.tl[VK_TOM] + 600u, 5, 20, 12 * 16, lt[VK_TOM]);
    /* the kick, large in the middle; the snare flat on its stand */
    vx_bug(&f, 0, 16 * 16, 22 * 16, 20 * 16, e[VK_KICK], ag[VK_KICK], vxs.tl[VK_KICK] + 1000u, 4, 14, 4 * 16, lt[VK_KICK]);
    vx_bug(&f, -34 * 16, 10 * 16, 13 * 16, 6 * 16, e[VK_SNARE], ag[VK_SNARE], vxs.tl[VK_SNARE] + 1400u, 14, 12, 22 * 16, lt[VK_SNARE]);
    /* the rim (RS): a spark on the snare's edge, its rays turning as it rings */
    if (e[VK_RIM] > 5 || lt[VK_RIM] > 0)
        for (k = 0; k < 6; k++) {
            uint32_t a = (uint32_t)k * 10923u + ag[VK_RIM] * 63u;
            int32_t r1 = 3 * 16 + e[VK_RIM] * 4 * 16 / 256;
            vx_line(&f, -47 * 16 + ((32 * og_cos(a)) >> 15), 8 * 16 + ((32 * og_sin(a)) >> 15), -47 * 16 + ((r1 * og_cos(a)) >> 15),
                    8 * 16 + ((r1 * og_sin(a)) >> 15), 154 + e[VK_RIM] * 102 / 256);
        }
    og_node(cx + ((-47 * 16 * s) >> 8), cy + ((8 * 16 * s) >> 8), 1, vx_col(lt[VK_RIM] < 0 ? -1 : 102 + e[VK_RIM] * 154 / 256));
    /* the cowbell (BELL): a small head over the kick */
    vx_bug(&f, 0, -30 * 16, 6 * 16, 5 * 16, e[VK_BELL], ag[VK_BELL], vxs.tl[VK_BELL] + 1800u, 3, 30, 0, lt[VK_BELL]);
    /* the clap: two little ones, apart, clapping together */
    {
        int32_t g = 8 * 16 - e[VK_CLAP] * 6 * 16 / 256;
        vx_bug(&f, -27 * 16 - g, -33 * 16, 4 * 16, 4 * 16, e[VK_CLAP], ag[VK_CLAP], vxs.tl[VK_CLAP] + 2200u, 5, 20, 0, lt[VK_CLAP]);
        vx_bug(&f, -27 * 16 + g, -33 * 16, 4 * 16, 4 * 16, e[VK_CLAP], ag[VK_CLAP], vxs.tl[VK_CLAP] + 2600u, 5, 20, 0, lt[VK_CLAP]);
    }
    /* a FLAM's hit to come: the being's shadow, doubled */
    for (i = 1; i < 8; i++)
        if (K && K[i].fl) {
            static const int8_t PX[8] = {0, -34, -27, -52, -52, -15, -47, 44}, PY[8] = {16, 10, -33, 0, -8, -14, 8, -30};
            vx_arc(&f, PX[i] * 16 + 2 * 16, PY[i] * 16 + 16, 6 * 16, 3 * 16, 0, 65536u, 12, 64);
        }
    vxs.kc = 0;
}

/* ms since track t's newest note (k: which creature saw it; 4000 at most); *note: that note */
static uint32_t vx_age(const track_t *t, uint32_t k, int32_t *note)
{
    uint32_t i, a = 0, n = 60;
    for (i = 0; i < NVOICE; i++)
        if (t->v[i].active && t->v[i].age > a) { a = t->v[i].age; n = t->v[i].note; }
    if (a > vxs.nage[k])
        vxs.nms[k] = fm1_ms;
    vxs.nage[k] = a;
    if (note) *note = (int32_t)n;
    return fm1_ms - vxs.nms[k] < 4000u ? fm1_ms - vxs.nms[k] : 4000u;
}
/* text s centred on (x, its capitals' top y) Q4 px */
static uint8_t vx_small SW_POOL;                                 /* (V10.8) LARGE's strip: the creatures small, no labels */

/* (v1.4.4, hive_research's mock) HIVE (eng_hive.c): the body's modes, each a bar at its place over the note (the
 * material's span across the panel), its height its level now (the first body sounding; quiet: the material's shape,
 * dim), a line from its top as long as DECAY; the strings (STRNG) four bars at TUNE's intervals, their levels. Over them
 * the source (its formula, the parts heard, the pad) and the material, its modes. Every page and HOME's small one. In
 * the second segment (vx_draw: behind bt_hw_seg) */
C2_FN static void vx_hive(const track_t *t, const int32_t *A, int32_t en_home)
{
    uint32_t tr = (uint32_t)(t - trk) % NTRK, mat = (uint32_t)clamp(t->p[P_HVMAT], 0, HM_N - 1), src = (uint32_t)clamp(t->p[P_HVSRC], 0, HX_N - 1);
    uint32_t k, n = mat == HM_STRING ? HV_N : HV_NM, big = A[2] >= 160;
    const hv_st_t *s = hv_of(tr);
    const hv_bd_t *d = 0;
    int32_t x0 = A[0] + 8, w = A[2] - 16, yb = A[1] + A[3] - (big ? 12 : 4), hh = A[3] - (big ? 40 : 10), rr[HV_NM], lo = 9999, hi = -9999;
    int32_t dl = 4 + clamp(t->p[P_E0], 0, 127) * (big ? 40 : 14) / 127;
    char b[20];
    (void)en_home;
    if (mat != HM_STRING && s->magic == HV_MAGIC && s->kind == 2u)
        for (k = 0; k < HV_NB && !d; k++)
            if (t->v[k].active) d = hv_bd(tr, k);
    for (k = 0; k < n; k++) {
        rr[k] = mat == HM_STRING ? HV_PAIR[(uint32_t)clamp(t->p[P_HVTUN], 0, 7)][k] * 4 / 25 : mat == HM_BYTES ? (d ? d->rq[k] : (int32_t)k * 48) : HV_RR[mat][k];
        lo = rr[k] < lo ? rr[k] : lo;
        hi = rr[k] > hi ? rr[k] : hi;
    }
    if (hi <= lo) hi = lo + 1;
    cv_rect(x0, yb + 1, w, 1, T_MID);
    for (k = 0; k < n; k++) {
        int32_t x = x0 + 2 + (rr[k] - lo) * (w - 6) / (hi - lo), lv = 0, gh = big ? 70 + (int32_t)(n - k) * 150 / (int32_t)n : 30 + (int32_t)(n - k) * 50 / (int32_t)n, h;   /* (v1.9.3, the owner: the
                                                         * page's picture the panel's height, quiet too) */
        if (mat == HM_STRING && s->magic == HV_MAGIC)
            lv = clamp(s->lv[k], 0, 32767) >> 4;        /* (no sqrt: the segment does not reach the RAM code's) */
        else if (d)
            lv = d->lev[k] * 2;
        lv = lv > 256 ? 256 : lv;
        h = (lv > gh ? lv : gh) * hh / 256;
        cv_rect(x - 1 - big, yb - h, 3 + 2 * big, h + 1, lv > 8 ? heat_col(60 + lv * 190 / 256) : big ? ux_mix(T_LINE, heat_col(60 + (int32_t)k * 120 / (int32_t)n), 40) : T_LINE);
        if (lv > 8)                                      /* (its ring: a line down as long as DECAY) */
            og_line_a((x + 2) << 4, (yb - h) << 4, (x + 2 + dl * lv / 256) << 4, yb << 4, ux_mix(T_BG, heat_col(160), 60), 256);
    }
    if (!big) return;
    if (src == HX_MATH) {
        str_cpy(b, "B", sizeof b); fmt_cat(b, clamp(t->p[P_HVSEL], 0, 47) + 1);
    } else {
        str_cpy(b, src == HX_PAD ? "PAD " : "TRACK ", sizeof b);
        str_cat(b, PN_AT(src == HX_PAD ? N_HVPAD : N_HVLIS, clamp(t->p[P_HVSEL], 0, 7)), sizeof b - str_len(b));
    }
    cv_text(x0, A[1] + 2 - AF_X_CAP_Y, &AF_X, b, T_TEXT);
    str_cpy(b, PN_AT(N_HVMAT, mat), sizeof b); str_cat(b, " \xB7 ", sizeof b - str_len(b));
    fmt_cat(b, (int32_t)(d ? d->nm : n)); str_cat(b, mat == HM_STRING ? " STR" : " MODES", sizeof b - str_len(b));
    cv_text_r(x0 + w, A[1] + 2 - AF_X_CAP_Y, &AF_X, b, T_THEME, T_BG);
}

/* (V10.54) INPUT (v1.3b7: back, in the second code segment: vx_draw calls it behind bt_hw_seg()): the audio interface's two inputs as meters (lit: the ones SOURCE takes), GATE's level across them,
 * between them FOLLOW (the matrix's source) and the gate's gain; the source over them */
/* (SWARM) the swarm as it plays: each device heard a body at its side (its channel: L, both, R) and its note's height,
 * its size its level, lit on each advertisement (its rhythm), turning on a small orbit at its own period (the
 * clocks' polyrhythm seen), a line from the loudest to each other (the relation that detunes them); SWARM n above */
C2_IN static int32_t vx_tri(uint32_t ph) { int32_t q = (int32_t)(ph >> 15) - 65536; return (q < 0 ? -q : q) - 32768; }   /* (a
                                                         * triangle, -32768 .. 32767: the segment does not reach sine_i
                                                         * in RAM) */
C2_IN static void vx_swarm(const int32_t *A)
{
    uint32_t v, now = fm1_ticks(), n = 0, ref = SW_N, rlv = 0;
    int32_t x0 = A[0] + 8, w = A[2] - 16, y0 = A[1] + 16, h = A[3] - 26, px[SW_N], py[SW_N], hl[SW_N];
    char b[10];
    if (w < 16 || h < 16)
        return;
    for (v = 0; v < 3u; v++)                             /* (the floor: L, both, R) */
        cv_rect(x0 + (int32_t)(1u + 2u * v) * w / 6 - 3, y0 + h + 4, 7, 1, T_MID);
    for (v = 0; v < SW_N; v++) {
        const struct sw_dev *d = &sw[v];
        uint32_t per = d->per | 1u, ph;
        px[v] = -1;
        if (!d->id || d->amp < 8)
            continue;
        n++;
        ph = (uint32_t)(((uint64_t)((now - d->last) % per) << 32) / per);   /* (its own clock's phase) */
        px[v] = x0 + w / 8 + d->pan * (w * 3 / 4) / 32767 + (vx_tri(ph) * 6 >> 15);   /* (its place: IMAGE's) */
        py[v] = y0 + h - 4 - clamp((int32_t)d->nt - 24, 0, 108) * (h - 8) / 108 + (vx_tri(ph + 0x40000000u) * 4 >> 15);
        hl[v] = clamp(((int32_t)d->lv - sw_lmin) * 255 / (int32_t)(((uint32_t)(sw_lmax - sw_lmin) & 127u) | 1u), 0, 255);
        if (d->lv >= rlv)
            rlv = d->lv, ref = v;
    }
    for (v = 0; v < SW_N && ref < SW_N; v++)              /* the relations: the loudest to each other */
        if (px[v] >= 0 && v != ref)
            cv_line(px[ref], py[ref], px[v], py[v], ux_mix(T_MID, vk_heat(hl[v]), 35));
    for (v = 0; v < SW_N; v++) {
        const struct sw_dev *d = &sw[v];
        int32_t z;
        int hit = d->acc > d->amp / 2;
        if (px[v] < 0)
            continue;
        z = clamp(3 + d->amp * 6 / 14000, 3, 9);
        cv_rect(px[v] - z / 2, py[v] - z / 2, z, z, hit ? T_TEXT : vk_heat(hl[v]));
        if (hit)                                         /* (an advertisement now: its ring) */
            cv_frame(px[v] - z / 2 - 3, py[v] - z / 2 - 3, z + 6, z + 6, vk_heat(hl[v]));
    }
    heat_bar(x0, y0 + h + 7, sm.mq * w >> 7, w, 2, T_THEME);   /* (V10.6z6) FAR .. NEAR: the morph, under the floor
                                                         * (V10.7.7: cold to hot) */
    if (!vx_small) {
        str_cpy(b, "SWARM ", sizeof b);
        fmt_int(b + 6, (int32_t)n);
        cv_text(A[0] + A[2] / 2 - 3 * (int32_t)str_len(b), A[1] + 2 - AF_X_CAP_Y, &AF_X, b, T_THEME);
    }
}
C2_FN static void vx_input(const track_t *t, const int32_t *A, int32_t en_home)
{
    if (t->p[P_E0] == AIN_SW) {                         /* (SWARM: the devices; the other SOURCEs: the meters below) */
        vx_swarm(A);
        return;
    }
    uint32_t src = (uint32_t)clamp(t->p[P_E0], 0, AIN_N - 1), k;
    int32_t bw = A[2] / 7, bh = A[3] - 30, by = A[1] + 16, cx = A[0] + A[2] / 2, thr = clamp(t->p[P_E2], 0, 127);
    int32_t lv = thr * thr * 2, gg = ain_gg[(uint32_t)(t - trk) % NTRK];
    (void)en_home;
    if (bw < 4 || bh < 16)
        return;
    if (!vx_small)
        cv_text(cx - 3 * (int32_t)str_len(N_AIN_SRC[src]), A[1] + 2 - AF_X_CAP_Y, &AF_X, N_AIN_SRC[src], T_THEME);
    for (k = 0; k < 2u; k++) {
        int32_t x = k ? cx + bw : cx - 2 * bw, v = clamp(ain_pk[k] * 2, 0, 32767), hh = v * bh / 32767;
        int on = src >= AIN_SUM || src == k;
        cv_frame(x, by, bw, bh, T_MID);
        cv_rect(x + 1, by + bh - hh, bw - 2, hh, on ? T_THEME : T_MID);
        if (thr) {
            int32_t gy = by + bh - clamp(lv * 2, 0, 32767) * bh / 32767;
            cv_rect(x - 2, gy, bw + 4, 1, T_TEXT);
        }
        if (!vx_small)
            cv_text(x + bw / 2 - 3, by + bh + 4 - AF_X_CAP_Y, &AF_X, k ? "2" : "1", on ? T_TEXT : T_MID);
    }
    {   /* FOLLOW: a thin column, the gate's gain a dot over it */
        int32_t fh = mod_follow * bh / 32767;
        cv_frame(cx - 2, by, 5, bh, T_MID);              /* (its frame, the input silent too) */
        cv_rect(cx - 1, by + bh - fh, 3, fh, T_TEXT);
        if (thr)
            cv_rect(cx - 2, by - 6, 5, 3, gg > 16384 ? T_THEME : T_MID);
    }
}


#include "alien_smp_ui.c"                       /* (v1.7.0) ALIEN's panel */
/* (v1.4.4: the creatures' table gone with HIVE's, now in the second segment as INPUT's and ALIEN's) */
static int vx_draw(const track_t *t, int32_t x, int32_t y, int32_t w, int32_t h, int32_t en_home)
{
    const engine_t *e = trk_engp(t);
    int32_t A[4] = {x, y, w, h}, cx = x * 16 + w * 8, cy = y * 16 + h * 8, s;
    if (ENG_IS_MATH(e) || e == &ENG_WAVE)               /* (JIANT BYTE) the formula and its being (ui_byte.c) */
        return ub_draw(t, A, en_home);
    if (trk_eng(t) == ENGI_DRUM) {                      /* (JIANT BYTE) the kit as eight beings (ui_byte.c) */
        (void)cx; (void)cy; (void)s;
        ub_kit(t, A, -1);
    }
    else if (e == &ENG_RADIO) {                         /* (v1.7.0) ALIEN's radio and pads (alien_smp_ui.c, the second segment) */
        if (!bt_hw_seg())
            return 0;
        xa_draw(t, A);
    }
    else if (e == &ENG_HIVE) {                          /* (v1.4.4) the body's modes (the second segment) */
        if (!bt_hw_seg())
            return 0;
        vx_hive(t, A, en_home);
    }
    else if (e == &ENG_INPUT) {                         /* (V10.54) the inputs' meters, SWARM's devices (v1.3b7) */
        if (!bt_hw_seg())
            return 0;
        vx_input(t, A, en_home);
    }
    /* (JIANT BYTE: FM6 retired: its colony vx_fm6 gone) */
    else
        return 0;
    return 1;
}
/* EDIT > KIT (lane -1) and SOUND 1..4 (a DRUM track): the kit large on the panel, KIT over it on the left; on the right
 * the sound last struck (KIT) or the sound edited, lit (SOUND: lane) */
static void vx_kit_page(const track_t *t, int32_t lane)
{
    char b[16];
    uint32_t l;
    {
        static const int32_t KA[4] = {4, 16, 232, 136};
        ub_kit(t, KA, lane);                             /* (JIANT BYTE: the eight beings) */
    }
    l = lane < 0 ? vxs.last & 7u : (uint32_t)lane & 7u;
    str_cpy(b, drum_lane_abbr(t, l), sizeof b);
    str_cat(b, " \xB7 ", sizeof b - str_len(b));
    str_cat(b, drum_lane_name(t, l), sizeof b - str_len(b));
    cv_text(8, 6 - AF_X_CAP_Y, &AF_X, "KIT", T_THEME);
    cv_text_r(232, 6 - AF_X_CAP_Y, &AF_X, b, lane < 0 ? T_TEXT : T_THEME, T_SURF);
}
