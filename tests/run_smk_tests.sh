#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Juan Ignacio Antonucci (Juan Jiant)
# The M-VAVE SMK-37 Pro / Elite host tests (docs/SMK37.md), ported from the JIANT SMK port's tests/run_tests.sh steps:
# the flash map and its guards, the store on it, the control mapping (all 37 keys, pads, faders, wheels, pedal), the
# keybed HAL, the RAM-only default, and, once built (./build.sh --board smk37 [--model elite]), the packages, the update
# entry's board check, the SMK update loader and the linked images' word alignment. tests/run_tests.sh runs it at its
# end; it runs alone too (the SMK steps need no FM-1 test to pass first).
#   tests/run_smk_tests.sh
set -e
export AC79_SDK="${AC79_SDK:-$HOME/fw-AC79_AIoT_SDK}"
cd "$(dirname "$0")/.."
OUT=build/host-smk
mkdir -p "$OUT"
CC="${CC:-cc} -O1 -Wall -Wno-unused-function"
fail=0
run() { echo "== $1"; shift; "$@" || fail=1; }

$CC -DBOARD_SMK37=1 -Ifirmware/hal -o "$OUT/smk_flash_test" tests/smk_flash_test.c
run "SMK-37 flash map + BYTE's store: never the head, BTIF/USRTRIM, USR, 0xFE000, key_mac; the stock marker only released" \
    "$OUT/smk_flash_test"
smk_wt_place() {                                  # wt_play.c's SMK place for the user wavetables is the one tested above
    grep -q '^#define WT_DATA (0xE2000u - WT_S0 \* 0x1000u)$' firmware/src/wt_play.c &&
        grep -q '^#define WT_DIR 0xE8000u$' firmware/src/wt_play.c &&
        grep -q 'define SMK_WT_DIR 0xE8000u' tests/smk_flash_test.c
}
run "SMK-37 user wavetables: wt_play.c's WT_DATA / WT_DIR in store B's tail (0xE2000.., 0xE8000), as the flash test has them" \
    smk_wt_place
smk_driver_guard() {                              # the RAM driver checks FL_GUARD (FL_PROTECTED on the SMK) itself
    [ "$(grep -c '!FL_GUARD(off, 0x1000u)\|!FL_GUARD(off, n)' firmware/hal/fm1_flash.h)" = 2 ] &&
        ! grep -q 'FL_RANGE_OK(off, 0x1000u) ||\|!FL_RANGE_OK(off, n) ||' firmware/hal/fm1_flash.h
}
run "SMK-37 flash driver: fl_erase4k_ram / fl_prog_ram refuse what FL_GUARD refuses" smk_driver_guard
$CC -w -DBOARD_SMK37=1 -Ifirmware/hal -o "$OUT/smk_map_test" tests/smk_map_test.c
run "SMK-37 controls (Rhythmer's layout): the printed buttons, K1-K8, all 37 key ids through the key path, pads PLAY / STEPS, fader banks, wheels, pedal" \
    "$OUT/smk_map_test"
smk_key_path() {                                  # seq.c's key path holds the 37 keys (KB_NK) and maps the outer ten
    grep -q '^#define KB_NK 37u' firmware/src/seq.c && grep -q 'n = 53 + smk_kb_off(k);' firmware/src/seq.c &&
        grep -q 'uint32_t cur = smk_kb_block(), ch;' firmware/src/seq.c &&
        ! grep -n 'kb_[a-z]*\[27\]' firmware/src/seq.c && grep -q 'for (k = 0; k < KB_NK; k++)' firmware/src/midi_control.c &&
        grep -q 'uint8_t velx\[37\]' firmware/src/vel_kb.h &&
        grep -q 'static void (\*volatile key_off_fp)(uint32_t, track_t \*) = smk_key_up;' firmware/src/seq.c
}
run "SMK-37 key path: seq.c's key arrays are 37 keys (KB_NK), the outer ten mapped (smk_kb_off), the 27 from smk_kb_block" \
    smk_key_path
smk_ram_only() {                                  # RAM-only unless FELUCCA_SMK_FLASH=1: the store's and the OTA's writes refuse
    grep -q '^#define SMK_MAY_WRITE (FELUCCA_SMK_FLASH && flash_ok)$' firmware/src/storage_hw.c &&
        [ "$(grep -c 'if (!SMK_MAY_WRITE)' firmware/src/storage_hw.c)" = 2 ] &&
        [ "$(grep -c 'if (!SMK_MAY_WRITE)' firmware/src/ota_hw.c)" = 2 ] &&
        grep -q '^#define FELUCCA_SMK_FLASH 0 ' firmware/src/felucca.c &&
        grep -q '^#define FELUCCA_BT 0 ' firmware/src/felucca.c
}
run "SMK-37 RAM-only by default: every store / OTA erase and write refused unless FELUCCA_SMK_FLASH=1; no Bluetooth segment" \
    smk_ram_only
$CC -w -DBOARD_SMK37=1 -Ifirmware/hal -o "$OUT/smk_keys_test" tests/smk_keys_test.c
run "SMK-37 keybed (hal/smk_input.h, Melodee's test): two contacts, bounces, re-strikes, outer keys, pads, curves" \
    "$OUT/smk_keys_test"

$CC -w -Ibuild/gen -Ifirmware/src -Itests -o "$OUT/smk_ctl_test" tests/smk_ctl_test.c -lm
run "SMK-37 MIDI controller (smk_ctl.c): every control, MMC, the host's CCs, PANIC, in and out; every note-on its note-off" \
    "$OUT/smk_ctl_test"

# the packages, once built; their identity is BYTE's version's (tools/build.py smk_version_digits: "BYTE vX.Y" -> _9XY)
XY=$(sed -n 's/^#define FELUCCA_VERSION "BYTE v\([0-9]\)\.\([0-9]\).*/\1\2/p' firmware/src/felucca.c)
if [ -f build/smk37-pro/felucca-smk37-pro.fwsc ] && [ -f build/felucca.fwsc ] && [ -f build/bt.bin ]; then
    $CC -w -DOWN_PKG=1 -DBOARD_SMK37=1 -Ifirmware/hal -o "$OUT/ota_test_smk" tests/ota_test.c
    run "SMK-37 M-UPGRADE entry: staging 0xBB000, the model's record, the board check (-15 FM-1 package, -16 table)" \
        "$OUT/ota_test_smk" build/smk37-pro/felucca-smk37-pro.fwsc build/felucca.fwsc
    head -c 200000 build/smk37-pro/felucca.bin > "$OUT/smk_old_app.bin"
    python3 tools/fm1pkg_make.py --board smk37 --product "SMK-37 Pro_9$XY" "$OUT/smk_old_app.bin" \
        build/smk37-pro/loader/ota.bin "$OUT/smk_old.fwsc" >/dev/null
    # an SMK package carrying the FM-1's Bluetooth segment (fm1pkg_make refuses to make one: made here)
    python3 -c 'import sys; sys.path.insert(0, "tools"); import fm1pkg_make as m; m.set_board("smk37")
a = open("build/smk37-pro/felucca.bin", "rb").read(); o = open("build/smk37-pro/loader/ota.bin", "rb").read()
b = open("build/bt.bin", "rb").read(); open(sys.argv[1], "wb").write(m.ufw(m.flash_image(a, m.KEY), o, "SMK-37 Pro_9" + sys.argv[2], b))' \
        "$OUT/smk_bt.fwsc" "$XY" 2>/dev/null || rm -f "$OUT/smk_bt.fwsc"
    $CC -DBOARD_SMK37=1 -Ifirmware/hal -o "$OUT/smk_ldr_test" tests/smk_ldr_test.c
    run "SMK-37 update loader: the app area 0x4000-0x9CFFF only, the record at 0xBFF00, FM-1 and Bluetooth packages refused" \
        "$OUT/smk_ldr_test" "$OUT/smk_old.fwsc" build/smk37-pro/felucca-smk37-pro.fwsc build/felucca.fwsc \
        $( [ -f "$OUT/smk_bt.fwsc" ] && echo "$OUT/smk_bt.fwsc")
else
    echo "== skip the SMK-37 update entry / loader tests (./build.sh, then ./build.sh --board smk37)"
fi
# the SMK-37 packages, when built; a stock M-VAVE v016 package for the region table's bytes: SMK_STOCK=folder with
# SMK37-Pro-V16.fwsc / SMK37-Elite-V16.fwsc (read only)
for m in pro elite; do
    P=build/smk37-$m/felucca-smk37-$m.fwsc
    [ -f "$P" ] || { echo "== skip SMK-37 $m package (./build.sh --board smk37 --model $m)"; continue; }
    [ $m = pro ] && N="SMK-37 Pro" || N="SMK-37 Elite"
    [ $m = pro ] && S=SMK37-Pro-V16.fwsc || S=SMK37-Elite-V16.fwsc
    STOCK=""
    [ -n "${SMK_STOCK:-}" ] && [ -f "$SMK_STOCK/$S" ] && STOCK="$SMK_STOCK/$S"
    run "SMK-37 $m package: identity ${N}_9$XY (BYTE's), flash.bin 0x9D000, the stock v016 region table${STOCK:+ (= $S's bytes)}" \
        python3 tests/smk_pkg_test.py "$P" "${N}_9$XY" "build/smk37-$m/felucca.bin" $STOCK
done

# the word-accessed overlays (ui.c anim_st in gfx.c dc_hash; tools/build.py PUNNED) on 4 bytes in every linked image
ELFS=$(ls build/felucca.elf build/smk37-pro/felucca.elf build/smk37-elite/felucca.elf 2>/dev/null || true)
if [ -n "$ELFS" ]; then
    run "linked images: ui.c anim_st (in dc_hash) and the type-punned arrays on a 4-byte boundary" \
        python3 tests/pool_align_test.py $ELFS
fi

${CC:-cc} -O1 -Wall -Wno-unused-function -o "$OUT/smk_usb_midi_test" tests/smk_usb_midi_test.c 2>/dev/null && "$OUT/smk_usb_midi_test" || fail=1   # (v1.9.7) USB > MIDI
[ $fail = 0 ] && echo "SMK-37 tests passed" || echo "SMK-37 TESTS FAILED"
exit $fail
