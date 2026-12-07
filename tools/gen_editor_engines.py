#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Juan Ignacio Antonucci (Juan Jiant)
"""(JIANT BYTE) web/editor.html's engine tables from the firmware itself: the engines the device shows as it has them
(their EDIT 1 / EDIT 2 descriptors, value names and factory presets with their MODS) and the engine numbers
(engines.c ENGINES[], ENG_LIVE, ENGINE_ORDER). (v1.4.4 cleanup: FORM's own labels of common parameters and its pages,
empty since FORM's retirement, no longer written.)

The firmware's initializers are full of macros (FP / FP2, MODS, FX, TAG, WAVE_NF ..), so nothing is parsed: a small C
program is built with the host compiler against the firmware's sources the way the host tests build them
(tests/hostsim.c) and prints the tables as JSON; this script writes them as JavaScript between the markers

    /*BYTE-ENGINES-BEGIN*/ ... /*BYTE-ENGINES-END*/

of web/editor.html (the site build copies editor.html alone: web/make_site.py). Needs build/gen (one ./tools/build.py
run, or the host tests' tables).
    tools/gen_editor_engines.py            rewrite web/editor.html
    tools/gen_editor_engines.py --check    exit 1 when web/editor.html is not up to date
    tools/gen_editor_engines.py --json     print the tables
"""
import json, os, re, subprocess, sys, tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
HTML = ROOT / "web" / "editor.html"
BEGIN, END = "/*BYTE-ENGINES-BEGIN*/", "/*BYTE-ENGINES-END*/"

DUMP_C = r"""
#define main hostsim_main
#include "tests/hostsim.c"
#undef main
static void js(const char *s)
{
    putchar('"');
    for (; s && *s; s++) { if (*s == '"' || *s == '\\') putchar('\\'); putchar(*s); }
    putchar('"');
}
static void desc(const param_desc_t *d)
{
    int32_t i;
    printf("{\"label\":"); js(d->label);
    printf(",\"fmt\":%u,\"min\":%d,\"max\":%d,\"def\":%d,\"unit\":", (unsigned)desc_fmt(d), d->min, d->max, d->def);
    js(desc_unit(d) ? desc_unit(d) : "");
    printf(",\"names\":");
    if (d->names) {
        putchar('[');
        for (i = d->min; i <= d->max; i++) { if (i > d->min) putchar(','); js(desc_nm(d, i)); }   /* (bigtext: packed lists) */
        putchar(']');
    } else printf("null");
    putchar('}');
}
int main(void)
{
    uint32_t e, k, i;
    printf("{\"nengines\":%u,\"pcount\":%u,\"pe0\":%u,\"gcount\":%u,", (unsigned)NENGINES, (unsigned)P_COUNT, (unsigned)P_E0,
           (unsigned)G_COUNT);
    printf("\"names\":[");
    for (e = 0; e < NENGINES; e++) { if (e) putchar(','); js(ENGINES[e]->name); }
    printf("],\"live\":[");
    for (e = 0; e < NENGINES; e++) printf("%s%u", e ? "," : "", (unsigned)ENG_LIVE[e]);
    printf("],\"order\":[");
    for (e = 0; e < NENG_SHOWN; e++) printf("%s%u", e ? "," : "", (unsigned)ENGINE_ORDER[e]);
    printf("],\"engines\":{");
    for (e = 0; e < NENG_SHOWN; e++) {
        const engine_t *en = ENGINES[ENGINE_ORDER[e]];
        printf("%s\"%u\":{\"name\":", e ? "," : "", (unsigned)ENGINE_ORDER[e]); js(en->name);
        printf(",\"titles\":["); js(en->page_title[0]); putchar(','); js(en->page_title[1]);
        printf("],\"edit\":[");
        for (k = 0; k < 8; k++) { if (k) putchar(','); desc(&en->edit[k]); }
        printf("],\"presets\":[");
        for (i = 0; i < en->npresets; i++) {
            const preset_t *p = &en->presets[i];
            printf("%s{\"name\":", i ? "," : ""); js(p->name);
            printf(",\"e\":[");
            for (k = 0; k < 8; k++) printf("%s%d", k ? "," : "", p->e[k]);
            printf("],\"env\":[%u,%u,%u,%u],\"fenv\":%d,\"mono\":%u,\"fx\":[%u,%u,%u,%u],\"pat\":%u,\"xp\":%u,\"mod\":[",
                   p->env[0], p->env[1], p->env[2], p->env[3], p->fenv, p->mono, p->fx[0], p->fx[1], p->fx[2], p->fx[3],
                   p->pat, p->xp);
            for (k = 0; p->mod && p->mod[k] >= 0; k += 2) printf("%s[%d,%d]", k ? "," : "", p->mod[k], p->mod[k + 1]);
            printf("]}");
        }
        printf("]}");
    }
    printf("},\"engsel\":");                     /* (v1.4.4 cleanup: FORM's own labels and pages, none since FORM's
                                                 * retirement, no longer dumped) */
    desc(&GP[G_ENGSEL]);
    printf(",\"ids\":{\"P_ED_FLT\":%u,\"P_LRATE\":%u,\"P_LWAVE\":%u,\"P_LD_PIT\":%u,\"P_LD_FLT\":%u,\"P_DIST\":%u,"
           "\"P_VOICE\":%u,\"P_TVEL\":%u,\"P_LRTRG\":%u,\"P_DKEYMODE\":%u,\"V_LEGATO\":%u,\"V_POLY\":%u,\"PT_BASS\":%u,"
           "\"P_KEY\":%u,\"LK_LOCK\":%d}",
           P_ED_FLT, P_LRATE, P_LWAVE, P_LD_PIT, P_LD_FLT, P_DIST, P_VOICE, P_TVEL, P_LRTRG, P_DKEYMODE, V_LEGATO, V_POLY,
           PT_BASS, P_KEY, LK_LOCK);   /* (v1.1b11: MATH's TIME, LOCK a factory preset's) */
    printf(",\"trk_def\":[");
    for (i = 0; i < NPART; i++) printf("%s[%u,%u,%u]", i ? "," : "", TRK_DEF[i][0], TRK_DEF[i][1], TRK_DEF[i][2]);
    printf("]}\n");
    return 0;
}
"""


PAGES_C = r"""
/* (v1.1b9) the device's own EDIT and FX chains (ui_lens.c CE_SYN, CE_FX; ui.c page_visible), as each engine shows them:
 * the emulator's build (web/emu/felucca_web.c, the whole UI and editor.c) booted, each engine selected at its first
 * preset. A page's ids: a parameter (< P_COUNT), a special id the protocol reaches (editor.c ed_sdesc: 0x80 | w), or -1
 * (a value no command reaches, a page's step picker) */
#include "web/emu/felucca_web.c"
static void gen_chain(uint32_t sec)
{
    const ch_t *c = nav_ch(sec);
    uint32_t e, k, n = 0;
    putchar('[');
    for (e = 0; e < c->n; e++) {
        uint32_t pg = nv_page(sec, e);
        const page_t *p;
        const char *nm;
        int16_t *vp;
        if (pg >= NPAGES)
            continue;
        p = &PAGES[pg];
        nm = c->e[e].nm ? c->e[e].nm : c->e[e].t;
        if (c->e[e].g == 0u && !c->e[e].nm && p->scope == SC_ENGINE) {
            const char *pt = trk_engp(TSEL)->page_title[PG_TI(p)];
            if (pt && pt[0] && pt[0] != '-') nm = pt;
        }
        printf("%s[\"%s\",\"%s\",%u,[", n++ ? "," : "", c->g[c->e[e].g].nm, nm, p->scope == SC_GLOBAL ? 1u : 0u);
        for (k = 0; k < 4u; k++) {
            uint32_t id = p->id[k];
            int ok = id < 0x80u ? (p->scope == SC_GLOBAL ? id < G_COUNT : id < P_COUNT) : ed_sdesc(song.sel, id & 0x7Fu, &vp) != 0;
            if ((p->graph == GR_MSEQ || p->graph == GR_SLPIT) && id == p->id[1])
                ok = 0;                                /* (the step KNOB 1 picks: the editor shows every step) */
            printf("%s%d", k ? "," : "", ok ? (int)id : -1);
        }
        printf("]]");
    }
    putchar(']');
}
int main(void)
{
    uint32_t o;
    web_nor_erase();
    web_boot();
    printf("{\"edit\":{");
    for (o = 0; o < NENG_SHOWN; o++) {
        set_engine(ENGINE_ORDER[o]);
        apply_preset(0);
        printf("%s\"%u\":", o ? "," : "", (unsigned)ENGINE_ORDER[o]);
        gen_chain(SEC_EDIT);
    }
    printf("},\"fx\":");
    gen_chain(SEC_FX);
    printf("}\n");
    return 0;
}
"""


def dump_pages(cc, gen, d):
    """the EDIT and FX chains, by the emulator's build (the whole UI): {edit: {engine: pages}, fx: pages}"""
    src, exe = Path(d) / "editor_pages_dump.c", Path(d) / "editor_pages_dump"
    src.write_text(PAGES_C)
    subprocess.run([cc, "-O1", "-w", "-std=gnu99", "-ffp-contract=off", "-DFELUCCA_WEB_EDITOR=1", "-DFELUCCA_VERSION=\"GEN\"",
                    f"-I{ROOT}", f"-I{gen}", f"-I{ROOT / 'firmware' / 'src'}", "-o", str(exe), str(src), "-lm"],
                   check=True, cwd=ROOT)
    return json.loads(subprocess.run([str(exe)], check=True, capture_output=True, text=True).stdout)


def dump():
    gen = ROOT / "build" / "gen"
    if not (gen / "felucca_tables.h").exists():
        sys.exit("gen_editor_engines: no build/gen/felucca_tables.h: run ./tools/build.py once first")
    cc = os.environ.get("CC", "cc")
    with tempfile.TemporaryDirectory() as d:
        src, exe = Path(d) / "editor_engines_dump.c", Path(d) / "editor_engines_dump"
        src.write_text(DUMP_C)
        subprocess.run([cc, "-O1", "-w", "-std=gnu99", f"-I{ROOT}", f"-I{gen}", f"-I{ROOT / 'firmware' / 'src'}",
                        "-o", str(exe), str(src), "-lm"], check=True, cwd=ROOT)
        out = subprocess.run([str(exe)], check=True, capture_output=True, text=True).stdout
        t = json.loads(out)
        t["pages"] = dump_pages(cc, gen, d)
    return t


def js_desc(d):
    """a descriptor as the editor's D(label, fmt, min, max, def, names, unit) (F_* numbers are the editor's F.*)"""
    args = [json.dumps(d["label"]), str(d["fmt"]), str(d["min"]), str(d["max"]), str(d["def"])]
    if d["names"] or d["unit"]:
        args.append(json.dumps(d["names"]) if d["names"] else "null")
    if d["unit"]:
        args.append(json.dumps(d["unit"]))
    return f"D({', '.join(args)})"


def js_preset(p):
    """P(name, e, env, mono, pat, xp, mod, fenv, fx): the editor's preset record (fx: the sends stored + 1, 0 none)"""
    return (f"P({json.dumps(p['name'])}, {json.dumps(p['e'])}, {json.dumps(p['env'])}, {p['mono']}, {p['pat']}, "
            f"{p['xp']}, {json.dumps(p['mod'])}, {p['fenv']}, {json.dumps(p['fx'])})")


def render(t):
    L = [BEGIN + " /* (JIANT BYTE) generated by tools/gen_editor_engines.py from firmware/src: do not edit by hand */",
         "/* the firmware's layout these tables are for (core.h P_COUNT, P_E0, G_COUNT, NENGINES) */",
         f"const BYTE_LAYOUT = {{ nengines: {t['nengines']}, pcount: {t['pcount']}, pe0: {t['pe0']}, gcount: {t['gcount']} }};",
         "/* every engine number's name as INFO sends it (engines.c ENGINES[]: a retired number plays as another engine,",
         "   ENG_LIVE), the engine each number plays on, and the order the device shows them in (ENGINE_ORDER) */",
         f"const BYTE_ENG_NAMES = {json.dumps(t['names'])};",
         f"const BYTE_ENG_LIVE = {json.dumps(t['live'])};",
         f"const BYTE_ENG_ORDER = {json.dumps(t['order'])};",
         "/* the engines: their EDIT 1 / EDIT 2 titles and descriptors, their factory presets (preset_t: e[8], env, mono (bit 0;",
         "   bits 1..4 the sound type), pat, xp, the MODS as [parameter, value] pairs, fenv, fx: the sends + 1, 0 = default) */",
         "const BYTE_ENG_DEFS = (D, P) => ({"]
    for n, e in t["engines"].items():
        L.append(f"  {n}: {{ name: {json.dumps(e['name'])}, titles: {json.dumps(e['titles'])}, edit: [")
        L += [f"      {js_desc(d)}," for d in e["edit"]]
        L.append("    ], presets: [")
        L += [f"      {js_preset(p)}," for p in e["presets"]]
        L.append("    ] },")
    L.append("});")
    L.append("/* GLOBAL's ENG (G_ENGSEL): the engine numbers' names; the parameter ids the mock's preset load sets (core.h);")
    L.append("   the parts' sounds at power-on: engine, preset, pattern (engines.c TRK_DEF) */")
    L.append(f"const BYTE_ENGSEL = {json.dumps(t['engsel']['names'])};")
    L.append(f"const BYTE_IDS = {json.dumps(t['ids'])};")
    L.append(f"const BYTE_TRK_DEF = {json.dumps(t['trk_def'])};")
    L.append("/* (v1.1b9) the device's EDIT pages, each engine's (ui_lens.c CE_SYN / CE_DRM, ui.c page_visible: at its first preset),")
    L.append("   and FX's (CE_FX): [group, page, scope (0 the track's, 1 global), four ids: a parameter, 128 + w a special id")
    L.append("   (TRACK_PARAM / DESC 2, INFO 44 bit 4), -1 none the protocol reaches] */")
    L.append("const BYTE_EDIT_PAGES = {")
    L += [f"  {n}: {json.dumps(pg)}," for n, pg in t["pages"]["edit"].items()]
    L.append("};")
    L.append(f"const BYTE_FX_PAGES = {json.dumps(t['pages']['fx'])};")
    L.append(END)
    return "\n".join(L)


def main():
    t = dump()
    if "--json" in sys.argv:
        print(json.dumps(t, indent=1))
        return
    html = HTML.read_text()
    i, j = html.find(BEGIN), html.find(END)
    if i < 0 or j < i:
        sys.exit(f"gen_editor_engines: no {BEGIN} .. {END} in {HTML}")
    new = html[:i] + render(t) + html[j + len(END):]
    if "--check" in sys.argv:
        if new != html:
            sys.exit("gen_editor_engines: web/editor.html is not up to date: run tools/gen_editor_engines.py")
        print("gen_editor_engines: web/editor.html up to date")
        return
    if new != html:
        HTML.write_text(new)
    print(f"gen_editor_engines: {HTML.relative_to(ROOT)}: " +
          ", ".join(f"{e['name']} ({len(e['presets'])} presets)" for e in t["engines"].values()))


if __name__ == "__main__":
    main()
