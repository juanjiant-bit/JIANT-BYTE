#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
set -eu
cd "$(dirname "$0")/.."
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT HUP INT TERM
python3 tools/gen_hybrid.py "$tmp/hybrid_factory.h"
cmp firmware/src/hybrid_factory.h "$tmp/hybrid_factory.h"
cmp firmware/src/hybrid_limits.h "$tmp/hybrid_limits.h"
python3 tests/hybrid_codegen_test.py
mkdir -p "$tmp/gen"
python3 tools/gen_tables.py "$tmp/gen/felucca_tables.h"
python3 tools/gen_drum_maps.py firmware/src/gen_tables.c firmware/src/song_dice.c \
    "$tmp/gen/gen_drum_maps.h" "$tmp/gen/dice_bars.h" "$tmp/gen/gen_bass.h"
python3 tools/gen_help_z.py firmware/src/clay.c "$tmp/gen/clay_how.h"
python3 tools/gen_help_z.py "$tmp/gen/text_z.h" firmware/src/ui_input.c \
    KNOB_HINT firmware/src/ui_input.c MSRC_FULL firmware/src/ui_input.c \
    MDST_FULL firmware/src/ui_draw.c HELP_S
"${CC:-cc}" -O2 -w -I"$tmp/gen" -Ifirmware/src tests/hybrid_test.c -lm -o "$tmp/test"
"$tmp/test"

# Optional UI harness (requires Pillow and fontTools, as for the firmware build).
if [ "${HYBRID_UI:-0}" = 1 ]; then
    python3 tools/gen_aa_font.py "$tmp/gen/ui_fonts.h" --preset byte-readable --kern-min 4
    python3 tools/gen_about.py "$tmp/gen/about_notices.h" firmware/src/ui_menu.c
    python3 tools/gen_aa_keycaps.py "$tmp/gen/ui_keycaps.h"
    python3 tools/gen_ui_palettes.py "$tmp/gen/ui_palettes.h"
    python3 - "$tmp/ui_harness.c" <<'PYUI'
from pathlib import Path
import sys
s = Path("tests/ui_test.c").read_text()
# Reuse only the host display and hardware setup, which precedes the test cases.
prefix = s[:s.index("/* (v1.4.2: GEN retired")]
Path(sys.argv[1]).write_text(prefix + '\n#include "hybrid_ui_test.c"\n')
PYUI
    "${CC:-cc}" -O1 -w -DFELUCCA_HYBRID=1 -ffunction-sections -fdata-sections \
        -Wl,--gc-sections -I"$tmp/gen" -Ifirmware/src -Itests "$tmp/ui_harness.c" -lm -o "$tmp/ui_test"
    "$tmp/ui_test"
fi
