/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Juan Ignacio Antonucci (Juan Jiant) */
/* the V4 golden renders (tools/mutant/v4_golden.mjs: build/mutant/golden): the HTML's tables, its cases, its output */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MC_MAX 64
#define MC_CH 128
typedef struct {
    char name[32];
    int note, n, nch;
    double mac[8];
    int ch_at[MC_CH], ch_k[MC_CH];
    double ch_v[MC_CH];
} mcase_t;

static const char *mc_dir = "build/mutant/golden";
static float mc_bank[8 * 2048], mc_pat[12 * 64];
static mcase_t mc_case[MC_MAX];
static int mc_n;

static void *mc_slurp(const char *name, long *len)
{
    char p[256];
    FILE *f;
    void *b;
    snprintf(p, sizeof p, "%s/%s", mc_dir, name);
    f = fopen(p, "rb");
    if (!f) { fprintf(stderr, "mutant: no %s (run node tools/mutant/v4_golden.mjs first)\n", p); exit(2); }
    fseek(f, 0, SEEK_END); *len = ftell(f); fseek(f, 0, SEEK_SET);
    b = malloc((size_t)*len + 1);
    if (fread(b, 1, (size_t)*len, f) != (size_t)*len) exit(2);
    fclose(f);
    ((char *)b)[*len] = 0;
    return b;
}
static void mc_load(void)
{
    long n;
    void *b = mc_slurp("v4_banks.f32", &n);
    char *t, *line;
    if (n != (long)sizeof mc_bank) exit(3);
    memcpy(mc_bank, b, sizeof mc_bank); free(b);
    b = mc_slurp("v4_patterns.f32", &n);
    if (n != (long)sizeof mc_pat) exit(3);
    memcpy(mc_pat, b, sizeof mc_pat); free(b);
    t = mc_slurp("cases.txt", &n);
    for (line = strtok(t, "\n"); line && mc_n < MC_MAX; ) {
        mcase_t *c = &mc_case[mc_n++];
        int i;
        sscanf(line, "%31s %d %d %lf %lf %lf %lf %lf %lf %lf %lf %d", c->name, &c->note, &c->n, &c->mac[0], &c->mac[1],
               &c->mac[2], &c->mac[3], &c->mac[4], &c->mac[5], &c->mac[6], &c->mac[7], &c->nch);
        for (i = 0; i < c->nch; i++) {
            line = strtok(0, "\n");
            sscanf(line, "%d %d %lf", &c->ch_at[i], &c->ch_k[i], &c->ch_v[i]);
        }
        line = strtok(0, "\n");
    }
    free(t);
}
static float *mc_golden(const mcase_t *c)
{
    char nm[64];
    long n;
    snprintf(nm, sizeof nm, "%s.f32", c->name);
    float *g = mc_slurp(nm, &n);
    if (n != (long)c->n * 4) exit(3);
    return g;
}
/* the macro targets at sample s (changes from their block's start on) */
static void mc_targets(const mcase_t *c, int s, double t[8])
{
    int i;
    memcpy(t, c->mac, sizeof c->mac);
    for (i = 0; i < c->nch; i++)
        if (c->ch_at[i] <= s) t[c->ch_k[i]] = c->ch_v[i];
}
