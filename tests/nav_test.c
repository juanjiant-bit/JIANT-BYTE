/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Juan Ignacio Antonucci (Juan Jiant) */
/* (JIANT FM V10.7.60, normalized) EDIT's tabs SOUND TONE FOCUS PLAY, the engine's pages by their names, MORE, a knob's
 * meaning in the header (MENU > DISPLAY > HELP), PRESETS on SEQ the step */
#define UI_TEST_NO_MAIN 1
#include "ui_test.c"
static int nt_bad;
#define OK(c, ...) do { int ok_ = (c); printf("nav: "); printf(__VA_ARGS__); printf("    %s\n", ok_ ? "ok" : "FAIL"); nt_bad += !ok_; } while (0)
static void eng(uint32_t e) { ui_power_on(); song.sel = 0; select_engine(e); frame(); }
int main(void)
{
    eng(ENGI_WAVE); ui.home = 1; press(B_EDIT); frames(20);
    OK(str_eq(nav_page_name(), ENG_WAVE.page_title[0]), "WAVE's first page by its name (%s)", nav_page_name());
    OK(str_eq(nav_group_name(0), "SOUND") && str_eq(nav_group_name(1), "TONE") && str_eq(nav_group_name(2), "FOCUS") &&
       str_eq(nav_group_name(3), "PLAY"), "tabs SOUND TONE FOCUS PLAY");
    go_title("VOICES"); frames(20);
    OK(str_eq(nav_page_name(), "PLAY"), "VOICES shown as PLAY (%s)", nav_page_name());
    go_title("MORE"); frames(20);
    OK(str_eq(cur_page()->title, "MORE") && cur_page()->id[0] == ID_VMAX, "a synth's MORE: VOICES (UNISON VEL on PLAY)");
    eng(ENGI_LOFI); TSEL->p[P_E1] = RW_BYTE; frame(); ui.home = 1; press(B_EDIT); go_title("MORE"); frames(20);
    OK(str_eq(cur_page()->title, "MORE") && cur_page()->id[0] == P_LRTRG, "MATH BYTE's MORE: RESTART first");
    {   /* the meaning in the header */
        int any = 0, k;
        eng(ENGI_WAVE); ui.home = 1; press(B_EDIT); go_title("FILTER"); frames(20);
        for (k = 0; k < 4 && !any; k++) { ui.msg_t = 0; turn(EN_K1 + (uint32_t)k, 1); frame(); any = ui.msg_t && strstr(ui.msg, ": ") != 0; }
        OK(any, "FILTER's knob says what it does (%s)", ui.msg);
        ui_help_off = 1; ui.msg_t = 0; turn(EN_K1 + (uint32_t)(k - 1), 1); frame();
        OK(!(ui.msg_t && strstr(ui.msg, ": ")), "HELP OFF: quiet");
        ui_help_off = 0;
    }
    {   /* PRESETS on SEQ: the step */
        eng(ENGI_WAVE); ui.home = 1; press(B_SEQ); frames(20); ui.cursor = 0;
        raw_knob = 1; turn(EN_PRESET, 1); raw_knob = 0; frame();
        OK(cur_page()->fam == FAM_SEQ && ui.cursor == 1 && strstr(ui.msg, "STEP 2"), "PRESETS on SEQ: the next step (%s)", ui.msg);
    }
    {   /* (v1.2, the owner) ALGORITHM from a synth's EDIT 1 to a DRUM-W track: its PLAY, not the synth's EDIT 1 kept
         * (its knobs over the KIT lanes); and back: EDIT 1 */
        eng(ENGI_WAVE); set_engine_of(&trk[1], ENGI_DRUM); song.sel = 0; frame();
        ui.home = 1; press(B_EDIT); frames(20);
        OK(str_eq(cur_page()->title, "EDIT 1"), "WAVE on EDIT 1 (%s)", cur_page()->title);
        turn(EN_ALGO, 1); frames(20);
        OK(song.sel == 1 && str_eq(cur_page()->title, "PLAY") && cur_page()->graph == GR_DXSND && str_eq(nav_page_name(), "PLAY"),
           "ALGORITHM to DRUM-W: its PLAY (%s)", cur_page()->title);
        go_title("MOVE"); frames(20);
        turn(EN_ALGO, -1); frames(20);
        OK(song.sel == 0 && str_eq(cur_page()->title, "EDIT 1"), "back to WAVE: EDIT 1 (%s)", cur_page()->title);
    }
    {   /* (v1.9.3, JIANT FM V10.9.16, the owner: "cambias de seccion, las paginas vuelven a la 1") a section's button from
         * another section: its first page, not the one left; HOME and SAVE the page left (SAVE . OCT+ . OCT+) */
        eng(ENGI_WAVE); ui.home = 1; press(B_EDIT); frames(4); go_title("FILTER"); frames(4);
        ui.home = 1; frames(4); press(B_EDIT); frames(4);
        OK(str_eq(cur_page()->title, "EDIT 1"), "v1.9.3 EDIT from HOME: EDIT 1, not FILTER left (%s)", cur_page()->title);
        go_title("RHYTHM"); frames(4); press(B_EDIT); frames(4); press(B_SEQ); frames(4);
        OK(str_eq(cur_page()->title, "STEP"), "v1.9.3 SEQ from EDIT: STEP, not RHYTHM left (%s)", cur_page()->title);
        go_title("REVERB"); frames(4); press(B_SEQ); frames(4); press(B_FX); frames(4);
        OK(str_eq(cur_page()->title, "FX"), "v1.9.3 FX from SEQ: its first (SENDS), not REVERB (%s)", cur_page()->title);
        go_title("SYSTEM"); frames(4); press(B_FX); frames(4); press(B_GLO); frames(4);
        OK(str_eq(cur_page()->title, "MIXER"), "v1.9.3 GLO from FX: MIXER, not SYSTEM (%s)", cur_page()->title);
        go_title("MOD"); frames(4); press(B_SCL); frames(4);
        OK(str_eq(cur_page()->title, "SCL") && str_eq(nav_group_name(0), "SCALE"), "v1.9.3 SCL from ARP: its first, SCALE (%s)", cur_page()->title);
        press(B_ARP); frames(4);
        OK(str_eq(cur_page()->title, "ARP"), "v1.9.3 ARP from SCL: ARP, not MOD left (%s)", cur_page()->title);
        go_title("USER"); frames(4); press(B_EDIT); frames(4); open_family(FAM_SAVE); frames(4);
        OK(str_eq(cur_page()->title, "USER") && ui.act == 4u, "v1.9.3 SAVE from EDIT: still the page left, USER, its SAVE armed (%s)", cur_page()->title);
        nav_go(SEC_HOME, HE_ARRANGE, 1); frames(4); press(B_EDIT); frames(4); nav_button(SEC_HOME); frames(4);
        OK(str_eq(cur_page()->title, "ARRANGE"), "v1.9.3 HOME from EDIT: still the page left, ARRANGE (%s)", cur_page()->title);
    }
    {   /* (v1.9.3, JIANT FM V10.9.16, the owner: "el modo rec sin play funciona solamente en la pagina 1 del secuenciador")
         * REC stopped: every SEQ page with the roll writes the cursor step as STEP; KNOB 1 the entry's LEN there too */
        track_t *t;
        eng(ENGI_WAVE); t = TSEL; t->p[P_VOICE] = V_POLY; track_defaults_steps(t);
        ui.home = 1; press(B_SEQ); frames(4); go_title("RHYTHM"); frames(4);
        cursor_set(8); frame();
        OK(seq_roll_view(cur_page()) && cur_page()->graph != GR_ROLL, "v1.9.3 SEQ > RHYTHM draws the roll");
        press(B_REC); frame();
        OK(song.rec == 1u && !song.playing && msg_is("KEYS WRITE STEPS"), "v1.9.3 REC on RHYTHM: step recording (%s)", ui.msg);
        key_down(7); frame();
        {   int32_t l0 = ui.ent_len;
            turn(EN_K1, 2); frame();
            OK(ui.ent_len != l0, "v1.9.3 RHYTHM: KNOB 1 during the entry its LEN (%d -> %d)", (int)l0, (int)ui.ent_len);
        }
        key_up(7); frame();
        OK(t->step[8].n == 1u && t->step[8].note[0] == kb_map(t, 7) && ui.cursor > 8u,
           "v1.9.3 RHYTHM armed, stopped: a key writes the cursor step, the cursor moves on (%u)", (unsigned)ui.cursor);
        go_title("DRONE CLAY"); frames(4);
        OK(!roll_pg(), "v1.9.3 not on CLAY (its keys)");
        song.rec = 0; frame();
    }
    {   /* (v1.9.3, JIANT FM V10.9.16, the owner: "count in siempre activado por defecto en 1 bar") COUNT-IN 1 BAR once
         * (prefs_update 11); a choice made after it stays */
        rp_put(RP_COUNTIN, 0); prefs_rev = 10u; prefs_update();
        OK(rp_get(RP_COUNTIN) == 1u && prefs_rev == 12u, "v1.9.3 COUNT-IN: older settings to 1 BAR once (then MUTANT's 12)");
        rp_put(RP_COUNTIN, 0); prefs_update();
        OK(rp_get(RP_COUNTIN) == 0u, "v1.9.3 COUNT-IN OFF chosen after: kept");
        memset(favorites.factory[15], 0, sizeof favorites.factory[15]); prefs_update();
        OK(rp_get(RP_COUNTIN) == 1u, "v1.9.3 COUNT-IN: fresh settings 1 BAR");
        rp_put(RP_COUNTIN, 0);
        /* (MUTANT) WEST's old stars cleared once, the row MUTANT's (favorites.c FAV_ROW); a star set after it stays */
        favorites.factory[ENGI_WEST][0] = 0x5Au; prefs_rev = 11u; prefs_update();
        OK(favorites.factory[ENGI_WEST][0] == 0u && prefs_rev == 12u && !favorite_has(ENGI_MUTANT, 1),
           "MUTANT: WEST's old stars cleared once (prefs 12)");
        favorite_set(ENGI_MUTANT, 1, 1); prefs_update();
        OK(favorite_has(ENGI_MUTANT, 1) && favorites.factory[ENGI_WEST][0] == 2u, "MUTANT: a star on GROWL kept (its row)");
        favorite_set(ENGI_MUTANT, 1, 0);
    }
    {   /* (v1.9.3, JIANT FM V10.9.18, the owner: "rutear las salidas MIDI: el canal 1 al 10 para mi JD-Xi") GLO > MIDI OUT:
         * KNOB 1 the track, KNOB 2 its channel, saved with the settings (TRIO's retired row, 0 in older settings: its own);
         * what leaves on the track's channel goes out on it (usb.c mo_route), the clock and the other tracks as they were.
         * Its ids (0xE8, 0xE9) answered before page_desc's SC_GLOBAL branch: not song.g's (FM's hang) */
        int16_t *vp = 0;
        const param_desc_t *d;
        uint32_t i, n = 0, seen = 0;
        eng(ENGI_WAVE); memset(MO_ROW, 0, NTRK); moc_ui[0] = 1; frame();
        OK(mo_route(0x09u | 0x92u << 8 | 60u << 16 | 100u << 24) == (0x09u | 0x92u << 8 | 60u << 16 | 100u << 24),
           "v1.9.3 MIDI OUT: older settings, every track on its own channel");
        ui.home = 1; press(B_GLO); frames(4);
        for (i = 0; i < 24u && !seen; i++) { turn(EN_SELECT, 1); frames(40); seen = str_eq(cur_page()->title, "MIDI OUT"); }
        OK(seen && cur_page()->fam == FAM_GLO && str_eq(nav_page_name(), "MIDI OUT"), "v1.9.3 GLO > MIDI OUT in GLO's chain (SELECT)");
        d = page_desc(cur_page(), 0, &vp);
        OK(d && vp == &moc_ui[0] && str_eq(d->label, "TRACK") && page_desc(cur_page(), 1, &vp) && vp == &moc_ui[1] &&
           page_desc(cur_page(), 1, &vp)->max == 16, "v1.9.3 MIDI OUT's knobs TRACK and MIDI CH, not song.g[0xE8]");
        OK(moc_ui[0] == 1 && moc_ui[1] == 1, "v1.9.3 MIDI OUT: T1 on 1 (%d %d)", moc_ui[0], moc_ui[1]);
        turn(EN_K2, 9); frames(40);                       /* T1 -> channel 10 */
        OK(moc_ui[1] == 10 && MO_ROW[0] == 10u && mo_ch[0] == 10u, "v1.9.3 KNOB 2: T1 on 10, saved (%u)", (unsigned)MO_ROW[0]);
        OK(mo_route(0x09u | 0x90u << 8 | 36u << 16 | 100u << 24) == (0x09u | 0x99u << 8 | 36u << 16 | 100u << 24) &&
           mo_route(0x08u | 0x80u << 8 | 36u << 16) == (0x08u | 0x89u << 8 | 36u << 16) &&
           mo_route(0x0Bu | 0xB0u << 8 | 74u << 16 | 5u << 24) == (0x0Bu | 0xB9u << 8 | 74u << 16 | 5u << 24),
           "v1.9.3 T1's notes and CCs out on 10");
        OK(mo_route(0x0Bu | 0xB1u << 8 | 7u << 16) == (0x0Bu | 0xB1u << 8 | 7u << 16) &&
           mo_route(0x0Fu | 0xF8u << 8) == (0x0Fu | 0xF8u << 8) && mo_route(0x0Bu | 0xBFu << 8 | 99u << 16) == (0x0Bu | 0xBFu << 8 | 99u << 16),
           "v1.9.3 T2, the clock, channel 16 (ALL's globals) as they were");
        turn(EN_K1, 1); frames(40);
        OK(moc_ui[0] == 2 && moc_ui[1] == 2, "v1.9.3 KNOB 1: T2, its own channel shown (%d)", moc_ui[1]);
        turn(EN_K1, -1); frames(40); turn(EN_K2, -9); frames(40);
        OK(MO_ROW[0] == 1u && mo_route(0x09u | 0x90u << 8) == (0x09u | 0x90u << 8), "v1.9.3 T1 back on 1");
        for (i = 0; i < NPAGES; i++) n += str_eq(PAGES[i].title, "MIDI OUT");
        OK(n == 1u && favorites.factory[ENGI_TRIO][0] == 0u && MO_ROW + NTRK <= BT_TUNE, "v1.9.3 one page; TRIO's bytes 8..13, under PROX's");
        memset(MO_ROW, 0, NTRK); frame();
    }
    printf("nav: %s\n", nt_bad ? "FAIL" : "all ok");
    return nt_bad != 0;
}
