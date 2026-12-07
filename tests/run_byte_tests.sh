#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Juan Ignacio Antonucci (Juan Jiant)
# BYTE's host checks, independent of the JieLi SDK and retired-engine tests.
set -eu
cd "$(dirname "$0")/.."
OUT=build/byte-check
mkdir -p "$OUT"
python3 -c 'import tools.build as b; b.generate()' > "$OUT/generate.log"
for test in fvm fvm_bank genv eyes mathtime math_morph harmony func_music alien alien_v4 alien_write byte wave waveframes wave_click life_byte life_fm life_sound life_extreme drumw drumw_snare hive voice_limit euclid_mel byte_controls byte_automation form clay_engines image nav punchseq punchfx modnames step_ramp uipush chorus_mix dist_noise gain key_trk drift resync relief c1stack gen_mix part_state arp_grid gen_port cpu3 visgen loopq backup studio ott gate_fx boot_bz usergen swarm ext wavetable wavetable_play seqedit; do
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
python3 tests/alien_write_render.py "$OUT/awr" 60   # (v1.4.3) ALIEN WRITE's songs rendered, measured, against the slice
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
