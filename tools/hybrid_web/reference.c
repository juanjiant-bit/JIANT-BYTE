/* SPDX-License-Identifier: GPL-3.0-only */
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "felucca_tables.h"
#include "dsp_helpers.h"
#define NELEM(a) (sizeof(a) / sizeof((a)[0]))
#include "fvm.c"
#include "hybrid_graph.c"
typedef struct { const char *name; int8_t e[8]; uint8_t env[4], fenv, tag; } preset_t;
#define TAG(x) 0
#include "hybrid_factory.h"
int main(void)
{
    static hy_voice_t voice;
    static fvm_scratch_t scratch;
    static hy_work_t work;
    int32_t out[FVM_BLK], macro[4] = {32768,32768,32768,32768};
    unsigned p, b;
    for (p=0; p<HY_FACTORY_COUNT; ++p) {
        hy_voice_reset(&voice,hy_factory[p],macro);
        for (b=0; b<64; ++b) {
            macro[0]=(int32_t)((b*1024u)&65535u);
            hy_render_block(hy_factory[p],&voice,&scratch,&work,42852281u,macro,out);
            if (fwrite(out,sizeof out,1,stdout)!=1) return 1;
        }
        macro[0]=32768;
    }
    return 0;
}
