/* SPDX-License-Identifier: GPL-3.0-only
 * LIFE (v1.3b6, the owner: "I want to replace our LIFE with JIANT FM's LIFE; it seems much more usable to me"): JIANT
 * FM's HOME > LIFE (V10.7.62 .. V10.8.64, mod.c life_block / life_mod there), four knobs, each track moved by the others'
 * sound of the block before (their followers, track_env): FILTER, TIMBRE, STEREO, FX. All 0: nothing runs, the sound bit
 * for bit as with LIFE off. Who moves whom: most the track before it in the ring of the unmuted tracks (two: each the
 * other's), the rest a quarter; a kit's hits (DRUM-W, DRUM-F) close, a voice's open (life.x); STEREO a push across the
 * field from the neighbours' sound, every other one the other way, swinging at a pace the one before sets (life.p).
 *   FILTER  the voices' cut (MATH FUNC DRUM-F HIVE) or the part's CUTOFF (WAVE DRUM-W): a per-block matrix offset
 *   TIMBRE  BYTE's own: the formulas' exchange (formula_life.c: NUMBERS FRAGMENTS LINK at a fixed balance, LIFE MAX's
 *           all 100) on MATH FUNC WAVE DRUM-F, DRUM-W's COLOR pulled; HIVE's shape (the matrix's SHAPE) by the ring
 *   STEREO  the PAN, per block;  FX  the REVERB and DELAY sends, per block
 * Each track's own LIFE (EDIT > VOICES 3 / TONE, ID_LIF, 0..100, the matrix's LIFE on it) scales all four on it. The
 * matrix sources LIFE (the track's breath) and BEING (its being's height in HOME > LIFE's water) as before (life_swim).
 * As FM's, every value a matrix offset per block (mod_begin, restored after the part): no voice or sample work of its own
 * but the exchange's, which costs what the old LIFE did. */
#define LIFE_POOL __attribute__((section(".pool"), aligned(4)))
#define LIFE_SZ __attribute__((noinline, minsize))
typedef struct { int32_t bx[NTRK],by[NTRK];uint32_t bclk[NTRK];
 int16_t en[NTRK],breath[NTRK],w[NTRK][NTRK];uint8_t dir[NTRK],fol,on,init;
 int16_t x[NTRK],p[NTRK],a[LIFE_N];uint16_t ph[NTRK];uint8_t prv[NTRK],rt,rk,mr;   /* (v1.3b6, FM's) the ring's sources a
                                                         * track (FILTER TIMBRE FX's, STEREO's), the four's depths (curved),
                                                         * STEREO's swing, the one before each (NTRK: none), the tracks LIFE's
                                                         * routes act on, the ring's count; mr: mod_begin's mask, rt or
                                                         * every track while GLOBAL ENVELOPE is on (life_master) */
} life_t;
static life_t life LIFE_POOL;
/* (v1.3b6) params.c life_mix: the formulas' exchange balance under TIMBRE, NUMBERS FRAGMENTS LINK (the old HOME > LIFE's
 * defaults, life_defaults; LIFE MAX all 100, as its four knobs at 100 did); the tests set it to hear each alone */
static __attribute__((noinline)) int32_t life_noise(uint32_t seed, uint32_t clk, uint32_t lg) { return drift_noise(seed, clk, lg); }
/* Audio-pot taper: broad low/mid travel; the extreme lives in the last quarter.
 * 25 -> 3.9%, 50 -> 18.8%, 75 -> 49.2%, 100 -> 100%. Integer, monotonic, exact zero. (TIMBRE's exchange depth) */
static int32_t life_curve(int32_t v)
{
    v = clamp(v, 0, 100);
    return v * v * (100 + v) * 256 / 2000000;
}
static int32_t life_pt(uint32_t ti, int32_t lof)
{
    return life_curve(life_v[LIFE_TIMBRE]) * clamp(life_v[LIFE_N + ti % NTRK] + lof, 0, 100) / 100;
}
static LIFE_SZ int32_t life_src(const track_t *t, uint32_t s)
{
    uint32_t i = (uint32_t)(t - trk) % NTRK;
    return s == MS_LIFE ? life.breath[i] : clamp(32767 - life.by[i], -32768, 32767);
}
static LIFE_SZ void life_swim(uint32_t i, int32_t en)
{
    uint32_t k, c = life.bclk[i] += 8u * (24u + ((uint32_t)en >> 8));   /* (loud: ~6 x the pace) */
    for (k = 0; k < 2u; k++) {                          /* x, then y */
        int32_t *q = k ? &life.by[i] : &life.bx[i];
        int32_t v = (life_noise(i * 977u + k * 0x3b0u + 11u, c >> 4, 11u) * (96 + (en >> 7))) >> 17;
        *q += (life.dir[i] >> k) & 1u ? -v : v;
        if (*q < 4000 || *q > 61535) {
            life.dir[i] ^= (uint8_t)(1u << k);
            *q = clamp(*q, 4000, 61535);
        }
    }
    life.breath[i] = (int16_t)life_noise(i * 31u + 7u, c >> 3, 9u);
}
/* a kit: DRUM-W's or DRUM-F's (its hits close the others) */
#define LIFE_KIT(e) ((e) == ENGI_DRUM || (e) == ENGI_DRUMF)
/* (v1.3b6, FM's life_block) with a knob up, the ring: who moves whom and by how much (life.x, life.p), the routes' tracks
 * (life.rt), the followers asked. Once a block, in the flash (life_master's call through a register: the RAM code's room) */
/* a knob's depth, as a matrix slot's AMT (FM's V10.8.64, the owner: "todo en 100 mucho mas extremo"): as a slot to 60,
 * then curved, at 100 about 2.5 times */
static int32_t life_amt(int32_t v) { return v * 127 / 100 + (v > 60 ? ((v - 60) * (v - 60) * 39) >> 8 : 0); }
static __attribute__((noinline)) void life_ring(void)
{
    uint32_t i, j, r, n = trk_live < NTRK ? trk_live : NTRK, kit = 0, on = 0, last = NTRK, hv = 0;
    for (i = 0; i < n; i++) {
        kit |= (uint32_t)LIFE_KIT(eng_idx(trk[i].engine)) << i;
        on |= (uint32_t)!trk[i].p[P_MUTE] << i;         /* (the ring: the tracks not muted, in order) */
        hv |= eng_idx(trk[i].engine) == ENGI_HIVE;
    }
    for (i = 0; i < NTRK; i++)
        life.prv[i] = NTRK;
    for (i = 0; i < LIFE_N; i++)
        life.a[i] = (int16_t)life_amt(life_v[i]);
    if (!(on & (on - 1u)) || !(life_v[LIFE_FILTER] | life_v[LIFE_STEREO] | life_v[LIFE_FX] | (hv ? life_v[LIFE_TIMBRE] : 0)))
        return;                                         /* (as FM's: one track sounding or none, no one to move it; TIMBRE
                                                         * alone and no HIVE: the exchange's, no ring) */
    for (r = 0; r < 2u; r++)                            /* (each one's before it, round the ring: the last's the first's) */
        for (i = 0; i < n; i++)
            if ((on >> i) & 1u) {
                if (last < NTRK && last != i) life.prv[i] = (uint8_t)last;
                last = i;
            }
    life.rk = 0;
    for (i = 0; i < n; i++) {
        int32_t x = 0, pk = 0, push, tri;
        if (!((on >> i) & 1u)) {
            life.x[i] = life.p[i] = 0;
            continue;
        }
        for (j = 0; j < n; j++) {
            int32_t e = track_env[j], w = j == life.prv[i] ? 4 : 1;
            if (j == i || !((on >> j) & 1u))
                continue;
            x += ((kit >> j) & 1u ? -e : e) * w;
            pk += e * w;
        }
        life.x[i] = (int16_t)clamp(x >> 1, -32767, 32767);   /* (x2 over the weights' 4: a follower seldom peaks full) */
        /* STEREO: pushed across the field by the neighbours' sound (the louder, the further), every other one in the
         * ring the other way, swinging at the pace the one before sets; quiet, back to its own PAN */
        push = clamp(pk >> 1, 0, 32767);
        life.ph[i] = (uint16_t)(life.ph[i] + 24u + ((uint32_t)track_env[life.prv[i] < NTRK ? life.prv[i] : i] >> 8));
        tri = (int32_t)(life.ph[i] & 0x7FFFu) * 2 - 32767;
        tri = life.ph[i] & 0x8000u ? -tri : tri;
        life.p[i] = (int16_t)clamp((((life.rk & 1u) ? -16384 : 16384) + (tri >> 1)) * push >> 15, -32767, 32767);
        life.rk++;
        if (life_v[LIFE_FILTER] | life_v[LIFE_STEREO] | life_v[LIFE_FX] ||
            (life_v[LIFE_TIMBRE] && eng_idx(trk[i].engine) == ENGI_HIVE))
            life.rt |= (uint8_t)(1u << i);              /* (TIMBRE elsewhere: the exchange, not a matrix offset) */
    }
    life.fol = (uint8_t)(on & ~track_follow_mask);      /* (the followers LIFE alone asks for: every 4th sample, fx.c) */
    track_follow_mask |= (uint8_t)on;
}
/* once an audio block (macro_master, the followers just stepped): the beings' swim (the sources LIFE and BEING); a knob up,
 * the ring (life_ring) */
static LIFE_SZ void life_master(void)
{
    uint32_t i;
    life.on=(life_v[LIFE_FILTER]|life_v[LIFE_TIMBRE]|life_v[LIFE_STEREO]|life_v[LIFE_FX])!=0;life.fol=life.rt=0;
    if(!life.init){life.init=1;for(i=0;i<NTRK;i++){life.bx[i]=10000+i*8500;life.by[i]=i<3u?16000:46000;}}
    for(i=0;i<NTRK;i++){
        int32_t e=i<trk_live&&!trk[i].p[P_MUTE]?clamp(track_env[i]*2,0,32767):0;
        life.en[i]+=(int16_t)((e-life.en[i])/8);
        if((mns_clk&7u)==i)life_swim(i,life.en[i]);
    }
    if(life.on){void (*f)(void)=life_ring;FM1_OPAQUE(f);f();}
    life.mr=(uint8_t)(life.rt|arp_mr|(GENV_ON?0xFFu:0u));   /* (mod_begin's: LIFE's routes, (v1.5.0) the ARP's MOD, or GLOBAL
                                                       * ENVELOPE on every track) */
}
/* After note events and performance mutes, before either render core starts. */
static uint32_t fl_blk;
static volatile uint8_t load_tight;     /* (voice.c: the overload guard tripped) */
static uint16_t fl_shed;                /* (byte-cpu-light) blocks left of LIFE shed by the guard (~2 s after it lets go):
                                         * the parts but the selected one without LIFE, their depth gliding to 0 */
static uint8_t fl_idle;                 /* (byte-cpu-light) LIFE off and its state cleared */                 /* (byte-cpu-light) blocks, for the captures' turn */
static LIFE_SZ void life_formula_block(uint32_t hush)
{
    uint32_t i,j;
    fl.rd^=1u;
    fl_blk++;
    fl_cap_ph=(uint8_t)(fl_blk&3u);
    punch_exchange_tick();
    if(!life_v[LIFE_TIMBRE]&&fl_idle&&!(punch_amount[0]|punch_amount[1]|punch_amount[2])){
        /* (devcpu2) TIMBRE 0, no punch, cleared already: what the pass below does then, alone */
        fl.on=0;fl.numbers_amt=fl.fragments_amt=fl.link_amt=0;
        fl.count=fl.ncount=fl.weight=fl.number_weight=0;fl.numbers=0;fl.strikes=0;
        return;
    }
    int punch=0,tm=life_v[LIFE_TIMBRE];
    for(unsigned k=0;k<3;k++)if(punch_amount[k]>punch)punch=punch_amount[k];
    if(fl.on&&!tm&&!punch)memset(fl.shape,0,sizeof fl.shape);
    fl.on=(uint8_t)(tm>0 || punch);
    for(unsigned k=0;k<3;k++)                   /* (NUMBERS FRAGMENTS LINK: TIMBRE's balance, LIFE MAX's all 100) */
        (&fl.numbers_amt)[k]=(uint8_t)clamp((tm?(fl_alone?100:life_mix[k])*(100-punch)/100:0)+punch_amount[k],0,100);
    fl.count=fl.ncount=fl.weight=fl.number_weight=0;fl.numbers=0;fl.strikes=0;
    if(!fl.on){                             /* (byte-cpu-light) TIMBRE 0, no punch: cleared once, then not run */
        if(!fl_idle){
            memset(fl.sum,0,sizeof fl.sum);memset(life.w,0,sizeof life.w);
            memset(fl.gate,0,sizeof fl.gate);memset(fl.strike,0,sizeof fl.strike);memset(fl.depth,0,sizeof fl.depth);
            for(i=0;i<FL_VOICES;i++)fl.node[0][i].valid=fl.node[1][i].valid=0;
            fl_idle=1;
        }
        return;
    }
    fl_idle=0;
    memset(fl.sum,0,sizeof fl.sum);memset(life.w,0,sizeof life.w);
    if(load_tight)fl_shed=(uint16_t)(2u*FS/CTL);else if(fl_shed)fl_shed--;
    uint32_t shed=fl_shed?~(1u<<(song.sel%NTRK))&((1u<<NTRK)-1u):0u;   /* (bit p: part p's LIFE shed) */
    fl_cap_m=0;
    for(i=0;i<NTRK;i++)if((punch||life_v[LIFE_N+i])&&!((shed>>i)&1u))fl_cap_m|=(uint8_t)(1u<<i);
    for(i=0;i<NTRK;i++) {
        int32_t target=fl.on?life_pt(i,0):0;
        if(target<punch*2)target=punch*2;
        if((shed>>i)&1u)target=0;
        fl.depth[i]=(uint16_t)(target?fl.depth[i]+clamp(target-fl.depth[i],-4,4):0);
    }
    for(i=0;i<FL_VOICES;i++) {
        uint32_t tr=i/NVOICE, vi=i%NVOICE,g=0;
        const voice_t *v=&trk[tr].v[vi];const fl_node_t *p=&fl.node[fl.rd][i];
        {   /* (byte-cpu-light) a donor's spectrum captured one block in four (2.9 ms): the other three keep the
             * last one while the same note sounds (formula_life.c fl_capture: a VM run and a 16 x 32 projection);
             * (v1.4.5, CPU) each voice its own block of the four, a new note's first one too (fl_post): a chord's
             * captures one a block, not all in one (the 101 song's worst blocks); a new voice a donor within 3 blocks */
            fl_node_t *w=&fl.node[fl.rd^1u][i];
            if(((fl_blk+i)&3u)&&p->valid&&v->active&&v->note==p->note)*w=*p;
            else w->valid=0;
        }
        if(fl.on&&p->valid&&tr<trk_live&&!trk[tr].p[P_MUTE]&&!((hush>>tr)&1u)&&
           (punch||life_v[LIFE_N+tr])&&!((shed>>tr)&1u)&&v->active&&v->stage!=4u&&v->note==p->note&&
           (trk[tr].engine!=ENGI_DRUM||!dx_lane_muted((uint32_t)v->s[0]))) {
            g=(uint32_t)clamp(v->env_out,0,32767)>>7;
            g=g*(uint32_t)clamp(trk[tr].p[P_LEVEL],0,127)/127u;
            g=g*p->envelope/32767u;
        }
        uint32_t rise=g>fl.gate[i]?g-fl.gate[i]:0;
        uint32_t pulse=fl.strike[i]*31u/32u;
        if(rise*4u>pulse)pulse=rise*4u;
        fl.strike[i]=(uint16_t)(g?clamp((int32_t)pulse,0,255):0);
        fl.strikes+=fl.strike[i]*g;
        fl.gate[i]=(uint16_t)g;
        if(!g)continue;
        fl.count++;fl.weight+=(uint16_t)g;
        for(j=0;j<FL_POINTS;j++)fl.sum[j]+=p->wave[j]*(int32_t)g;
        if(p->has_number){fl.ncount++;fl.number_weight+=(uint16_t)g;fl.numbers+=p->number*(int32_t)g;}
    }
    for(i=0;i<FL_VOICES;i++)if(fl.gate[i])for(j=0;j<FL_VOICES;j++)if(i!=j&&fl.gate[j])
        life.w[i/NVOICE][j/NVOICE]=8192;
}
static LIFE_SZ int32_t life_ctx(uint32_t ti,int32_t *c)
{
    c[0]=clamp((int32_t)fl.depth[ti]+life_curve(life_v[LIFE_TIMBRE])*(MOD.on?MOD.lof:0)/100,0,256);
    c[1]=c[2]=0;return c[0];
}
static void life_reset(void){formula_punch=0;memset(punch_amount,0,sizeof punch_amount);memset(&life,0,sizeof life);memset(&fl,0,sizeof fl);memset(fl_ctx,0,sizeof fl_ctx);}
/* (v1.3b6, FM's life_mod) LIFE's routes on track t (mod_begin, once a part's block, life.rt): FILTER, TIMBRE (HIVE's
 * shape), STEREO, FX, each by the knob's depth (life_amt) times the track's own LIFE (and the matrix's LIFE on it). In the
 * flash, called through a register (mod_begin's the RAM code's). Every per-block one a track parameter of 0..127 (CUTOFF,
 * PAN, the sends): its slot among the block's (mod_begin puts it back), while one is left */
static __attribute__((noinline)) void life_mod(track_t *t, int32_t *off)
{
    mod_t *const mp = &MOD;
    uint32_t q, j, ti = (uint32_t)(t - trk) % NTRK, e = eng_idx(t->engine);
    int32_t dep = clamp(life_v[LIFE_N + ti] + mp->lof, 0, 100);
    if (!dep)
        return;
    for (q = 0; q < 5u; q++) {
        uint32_t k = q < 3u ? q : 3u, id = q == 2u ? P_PAN : q == 3u ? P_REV : q == 4u ? P_DLY : P_FCUT;
        int32_t a = dep < 100 ? life_amt(life_v[k] * dep / 100) : life.a[k], x = q == 2u ? life.p[ti] : life.x[ti];
        if (!a || !x)
            continue;
        if (q == 1u) {                                  /* TIMBRE: HIVE's shape (the formulas' and DRUM-W's: the exchange) */
            if (e == ENGI_HIVE)
                mp->shp += (x * a) >> 7;
            continue;
        }
        if (q != 2u && 2 * (int32_t)t->p[id] > 127)     /* (BYTE, as DRONE CLAY's "a sensible depth") a knob over its
                                                         * middle moved down, under it up: an open CUTOFF (most BYTE
                                                         * sounds') closed by the others' notes, opened by a kit's hits */
            x = -x;
        if (!q && (e == ENGI_LOFI || e == ENGI_HIVE)) {   /* FILTER: the voices' cut where they have one */
            mp->cut += (x * a) >> 7;
            continue;
        }
        for (j = 0; j < mp->nk && mp->kid[j] != id; j++)
            ;
        if (j == mp->nk) {
            if (j >= sizeof mp->kid)                    /* (the slots, DRONE CLAY's and MOTION's left no room) */
                continue;
            mp->kid[j] = (uint8_t)id;
            mp->keep[j] = t->p[id];
            off[j] = 0;
            mp->nk++;
        }
        off[j] += (((x * a) >> 6) * 127) >> 15;
    }
}
