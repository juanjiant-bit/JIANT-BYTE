# FM-1 USB Rescue 2.0 (Android)

Its own app (`fm.jiant.usbrescue`, signed with `usbrescue.keystore`): it installs beside JIANT FM's RP2040
"FM-1 Rescue" (`fm.jiant.rescue`), not over it.

Unbricks an M-VAVE FM-1 from an Android phone over USB OTG when the unit sits in its chip's boot mode
(WL80UBOOT, USB 4C4A:8057), with no RP2040: the app speaks JieLi's UBOOT protocol itself (a port of JIANT FM's
RP2040 rescue, `rescue/firmware/src/jieli_uboot.c`). GPL-3.0; JieLi's loader from kagaimiq's jl-uboot-tool (MIT).

- **1. Diagnóstico** (read only): chip key, flash ID, the boot head (damaged: refused, needs the RP2040/PC
  route; not M-VAVE's V15 head, e.g. V16: allowed but flagged *not verified*), the firmware area.
- **Firmware**: JIANT BYTE v1.2.1 and JIANT FM V10.8.82 inside the APK, or a download from the public installers'
  `firmware/versions.json` (BYTE: published sha256 required; FM: no hash published, CRCs only). Only packages whose
  head's chip key is the unit's are offered. BYTE v1.4 / v1.4.1 are refused.
- **2. Reparar**: only 0x4000..0x92FFF, only differing 4 KiB sectors, each erased, written and read back; a 4 KiB
  erase proof at 0x48000 before anything near the head; 0x4000 erased first and written last; a final full read.
  Optional: the package's Bluetooth segment at 0xEA000. The second code segment (c2.bin) is never written. Then
  finish with the web installer.

The two packages are not in git (`*.fwsc` is ignored): `fetch_packages.sh` gets them, sha256-pinned.
Tests (no phone): `test/run.sh JIANT_FM_CHECKOUT [OTHER.fwsc]`. Build: `gradle -p android/fm1rescue assembleDebug`.
