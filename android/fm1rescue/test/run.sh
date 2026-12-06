#!/bin/sh
# Computer-side tests of FM-1 Rescue (no Android SDK, no phone):
#   1. builds JIANT FM's RP2040 rescue protocol code (rescue/firmware/src/jieli_uboot.c, unmodified)
#      into a recorder and prints the CDBs it sends;
#   2. runs the app's protocol code (Uboot/Image/Rescue.java) against a simulated FM-1 and compares.
#   test/run.sh JIANT_FM_CHECKOUT [OTHER.fwsc for the simulated unit's firmware area, e.g. BYTE v1.4.1]
set -e
HERE="$(cd "$(dirname "$0")" && pwd)"
FM="${1:?path to a JIANT FM checkout (for rescue/firmware/src/jieli_uboot.c)}"
OUT="${TMPDIR:-/tmp}/fm1rescue-test"
rm -rf "$OUT" && mkdir -p "$OUT"
S="$FM/rescue/firmware"
cc -std=c11 -O1 -Wall -Wextra -Werror -I"$S/test/stub" -I"$S/src" "$HERE/c_ref/jl_ref.c" "$S/src/jieli_uboot.c" -o "$OUT/jl_ref"
A="$HERE/../app/src/main/assets"
J="$HERE/../app/src/main/java/fm/jiant/rescue"
javac -d "$OUT" "$J/Uboot.java" "$J/Image.java" "$J/Catalog.java" "$J/Rescue.java" "$HERE/SimTest.java"
# the sector the C code writes: v1.2.1's 0x48000, taken out by the app's own parser
java -cp "$OUT" SimTest --sector "$A" "$OUT/sector48000.bin"
"$OUT/jl_ref" "$A/wl82loader.bin" "$OUT/sector48000.bin" > "$OUT/c_transcript.txt"
java -Dstdout.encoding=UTF-8 -cp "$OUT" SimTest --run "$A" "$OUT/c_transcript.txt" ${2:+"$2"}
