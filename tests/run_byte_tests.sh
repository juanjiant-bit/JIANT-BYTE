#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Juan Ignacio Antonucci (Juan Jiant)
# BYTE's host checks, independent of the JieLi SDK and retired-engine tests.
set -eu
cd "$(dirname "$0")/.."
OUT=build/byte-check
mkdir -p "$OUT"
python3 -c 'import tools.build as b; b.generate()' > "$OUT/generate.log"
for test in fvm fvm_bank genv eyes mathtime math_morph harmony asmp byte wave waveframes wave_click life_byte life_fm life_sound life_extreme drumw drumw_snare refkit hive voice_limit euclid_mel minigen byte_controls byte_automation form clay_engines image nav punchseq punchfx modnames step_ramp uipush chorus_mix dist_noise gain key_trk drift resync relief c1stack part_state arp_grid arp_core gen_port cpu3 visgen loopq backup studio ott gate_fx boot_bz usergen swarm ext wavetable wavetable_play seqedit legacy_engines; do
    echo "BYTE: $test"
    # ui_test.c still contains unused helpers for retired FM engines. GCC 14+
    # diagnoses their declarations; they are eliminated from these host checks.
    "${CC:-cc}" -std=gnu99 -O2 -w -Wno-error=implicit-function-declaration -Ibuild/gen -Ifirmware/src -Itests \
        -o "$OUT/$test" "tests/${test}_test.c" -lm
    if ! FVM_NO_COST=1 "$OUT/$test" > "$OUT/$test.log" 2>&1; then
        cat "$OUT/$test.log"
        exit 1
    fi
    tail -n 1 "$OUT/$test.log"
    if [ "$test" = form ] && ! FVM_NO_COST=1 "$OUT/$test" checks > "$OUT/form-checks.log" 2>&1; then
        cat "$OUT/form-checks.log"; exit 1
    fi
done
# (UI guard rails) the eight palettes; tests/ui_test.c built alone (JIANT FM's suite: compiled, not run: many of its
# tests are of retired engines); tests/ui_render.c's lint, contrast and alignment against their baseline; the golden
# screens, pixel for pixel (tests/ui_golden.py: --update records a change meant, --png DIR draws them)
"${CC:-cc}" -O1 -w -Ibuild/gen -Ifirmware/src -o "$OUT/theme_test" tests/theme_test.c -lm
"$OUT/theme_test" > "$OUT/theme_test.log" 2>&1 || { cat "$OUT/theme_test.log"; exit 1; }
tail -n 1 "$OUT/theme_test.log"
FV=$(sed -n 's/^#define FELUCCA_VERSION "\([^"]*\)".*/\1/p' firmware/src/felucca.c)
"${CC:-cc}" -std=gnu99 -O1 -w "-DFELUCCA_VERSION=\"$FV\"" -Ibuild/gen -Ifirmware/src -Itests -o "$OUT/ui_test_alone" \
    tests/ui_test.c -lm
rm -f "$OUT/ui_test_alone"
echo "BYTE: ui_test.c builds alone"
"$OUT/asmp" density > "$OUT/asmp_density.log" 2>&1 || { cat "$OUT/asmp_density.log"; exit 1; }   # (v1.8.0) not frantic: chords 2 bars or longer
tail -n 1 "$OUT/asmp_density.log"
# (v1.8.2) RADIO's soak: the default part 15 minutes, every band's stations and transitions, captures and chops, the
# governor's levels, its page drawn; under ASan and UBSan where the compiler has them (the wrapping arithmetic of the
# formulas, signed overflow and negative shifts, is the device's and left out)
SAN="-fsanitize=address,undefined -fno-sanitize=shift-base,signed-integer-overflow -fno-sanitize-recover=undefined"
echo 'int main(void){return 0;}' > "$OUT/san.c"
"${CC:-cc}" $SAN -o "$OUT/san" "$OUT/san.c" > /dev/null 2>&1 && "$OUT/san" || SAN=""
"${CC:-cc}" -std=gnu99 -O1 -g -w $SAN -Ibuild/gen -Ifirmware/src -Itests -o "$OUT/radio_soak" tests/radio_soak_test.c -lm
"$OUT/radio_soak" 15 > "$OUT/radio_soak.log" 2>&1 || { tail -n 40 "$OUT/radio_soak.log"; exit 1; }
tail -n 1 "$OUT/radio_soak.log"
rm -f "$OUT/radio_soak" "$OUT/san" "$OUT/san.c"
"${CC:-cc}" -std=gnu99 -O1 -w "-DFELUCCA_VERSION=\"$FV\"" -Ibuild/gen -Ifirmware/src -Itests -o "$OUT/ui_render" \
    tests/ui_render.c -lm
mkdir -p "$OUT/ui_render_out/ppm"
rc=0
UI_RENDER_NO_PPM=1 "$OUT/ui_render" "$OUT/ui_render_out" > "$OUT/ui_render.log" 2>&1 || rc=$?
[ "$rc" -le 1 ] || { cat "$OUT/ui_render.log"; echo "BYTE: ui_render crashed ($rc)"; exit 1; }   # (1: its findings, the
                                                                                                 # baseline judges them)
python3 tests/ui_render_check.py "$OUT/ui_render_out/report.txt"
python3 tests/ui_golden.py --out "$OUT/ui-golden"
# (v1.9.0 round 5) no flicker: the knobs and SELECT stepped frame by frame, no frame drawn twice, none for one frame
"${CC:-cc}" -std=gnu99 -O1 -w '-DFELUCCA_VERSION="BYTE v0.0.0"' -Ibuild/gen -Ifirmware/src -Itests -o "$OUT/flicker" \
    tests/flicker_test.c -lm
"$OUT/flicker" > "$OUT/flicker.log" 2>&1 || { cat "$OUT/flicker.log"; exit 1; }
tail -n 1 "$OUT/flicker.log"
# (v1.9.3) the knob display's rows its own: no page's picture, plate or tag over the top line (0 .. 23) or the foot
# (174 .. 239), but a dim background
"${CC:-cc}" -std=gnu99 -O1 -w '-DFELUCCA_VERSION="BYTE v0.0.0"' -Ibuild/gen -Ifirmware/src -Itests -o "$OUT/overlay_rows" \
    tests/overlay_rows_test.c -lm
"$OUT/overlay_rows" > "$OUT/overlay_rows.log" 2>&1 || { cat "$OUT/overlay_rows.log"; exit 1; }
tail -n 1 "$OUT/overlay_rows.log"
# (v1.9.4) DRUM-W's PLAY, REFORMA (ui_rf.c): each pad struck reforms its cloud in the picture's area and comes back idle
"${CC:-cc}" -std=gnu99 -O1 -w '-DFELUCCA_VERSION="BYTE v0.0.0"' -Ibuild/gen -Ifirmware/src -Itests -o "$OUT/reforma" \
    tests/reforma_test.c -lm
"$OUT/reforma" > "$OUT/reforma.log" 2>&1 || { cat "$OUT/reforma.log"; exit 1; }
tail -n 1 "$OUT/reforma.log"
mkdir -p "$OUT/fx_demo"                     # (byte-cpu-light) REVERB TYPE: ROOM and CLOUD at half the rate, as their reference
"${CC:-cc}" -O2 -w -Ibuild/gen -Ifirmware/src -o "$OUT/reverb" tests/reverb_test.c -lm
"$OUT/reverb" "$OUT/fx_demo" > "$OUT/reverb.log" 2>&1 || { cat "$OUT/reverb.log"; exit 1; }
echo "BYTE: reverb ok"
# (v1.3b4) JIANT FM V10.8.81's ROOM: its impulse responses (SIZE 0 .. 127, the tail longer with SIZE, stereo, ending
# in exact 0) and the listening scenes (drums, snare, pluck, WIDE), rendered through this fx.c
mkdir -p "$OUT/room_ir" "$OUT/room_demo"
for t in ir rvdemo; do
    "${CC:-cc}" -std=gnu99 -O2 -w -Ibuild/gen -Ifirmware/src -Itests -o "$OUT/$t" "tests/$t.c" -lm
done
"$OUT/ir" "$OUT/room_ir" > "$OUT/ir.log" 2>&1 || { cat "$OUT/ir.log"; exit 1; }
tail -n 1 "$OUT/ir.log"
"$OUT/rvdemo" "$OUT/room_demo" > "$OUT/rvdemo.log" 2>&1 || { cat "$OUT/rvdemo.log"; exit 1; }
echo "BYTE: ROOM scenes rendered ($OUT/room_demo)"
if command -v valgrind > /dev/null 2>&1; then   # (cpu3) the owner's project: each core's block as the FM-1's time
    python3 tests/cpu3_test.py "$OUT/cpu3"
    python3 tests/cpu_lines_test.py            # (devcpu2) the lines model: the GEN song's worst block, a core each (VIS
                                               # lite: and with HOME > VIS drawn, the same)
    python3 tests/vis_cost_test.py             # (VIS lite) HOME > VIS's UI frame within the heaviest page's
else
    echo "BYTE: cpu3 timing skipped (no valgrind)"
fi
python3 tests/life_sound_test.py
python3 tests/life_extreme_test.py
python3 tests/font_pack_test.py
python3 tests/text_spacing_test.py build/gen/ui_fonts.h
python3 tests/layout_packing_test.py
python3 tests/layout_repin_test.py     # (v1.3b8) FELUCCA_REPIN: the merged constants recorded without a hole before them
echo "BYTE: all host checks passed (logs in $OUT)"
