/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Juan Ignacio Antonucci (Juan Jiant)
 * WAVE formulas extracted verbatim from BYTE firmware/src/eng_wave.c.
 */
#ifndef JIANT_WAVE_BANK_H
#define JIANT_WAVE_BANK_H
#define WAVE_W00_TEXT "sin(w)"   /* SINE */
#define WAVE_W01_TEXT "sin(w+sin(w*2)*A*2)"   /* FM2: a 2:1 modulator, its index POS */
#define WAVE_W02_TEXT "sin(w+sin(w*(1+floor(A*7)))*A)"   /* FMR: the ratio and the index up with POS */
#define WAVE_W03_TEXT "tri(w*(1+A*7))"   /* TRISY: a triangle synced up */
#define WAVE_W04_TEXT "saw(w)*(1-A)+sqr(w)*A"   /* SAWSQ: saw into square */
#define WAVE_W05_TEXT "sat(sin(w)*(1+A*12))"   /* DRIVE: a sine driven */
#define WAVE_W06_TEXT "sin(w)*sin(w*(2+floor(A*6)))"   /* RING: ringed with a partial */
#define WAVE_W07_TEXT "sin(sin(w)*(1+A*4))"   /* FOLD: folded */
#define WAVE_W08_TEXT "sin(w)+sin(w*3)*A/3+sin(w*5)*A/5+sin(w*7)*A/7"   /* ODD: odd partials grown */
#define WAVE_W09_TEXT "(sqr(w)-sqr(w+A/2))/2"   /* PULSE: its width POS */
#define WAVE_W10_TEXT "sin(floor(w*(4+A*28))/(4+A*28))"   /* STEP: a stepped sine, fewer steps down */
#define WAVE_W11_TEXT "fix((int(w*256)^int(A*255))&255)/128-1"   /* BITS: the phase's byte xor POS's */
#define WAVE_W12_TEXT "sin(w*(1+A*15))*(1-saw(w))/2"   /* FORMT: a synced sine in a window */
#define WAVE_W13_TEXT "rnd(floor(w*(8+A*248)))"   /* NOISE: a cycle of noise, finer up */
#define WAVE_W14_TEXT "sin(w)*(1-A)+tri(w*2)*A"   /* SINTR: sine into a triangle an octave up */
#define WAVE_W15_TEXT "sat((sin(w)+sin(w*2+A))*(1+A*3))"   /* SATUR: two partials, phased, saturated */
#endif
