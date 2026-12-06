#!/bin/sh
# The two packages FM-1 Rescue carries (not in git: *.fwsc is ignored), from the public installers, pinned by sha256.
set -e
A="$(cd "$(dirname "$0")" && pwd)/app/src/main/assets"
curl -fsSL -o "$A/JIANT-B1T3-v1.2.1-b0cf443.fwsc" https://juanjiant-bit.github.io/JIANT-BYTE/firmware/JIANT-B1T3-v1.2.1-b0cf443.fwsc
curl -fsSL -o "$A/felucca-V10.8.82.fwsc" https://juanjiant-bit.github.io/JIANT/firmware/felucca-V10.8.82.fwsc
cd "$A" && sha256sum -c <<SUMS
1f5b379644d94ec7e6200035bda40bc5271aacf2132c1d9ffc049adaf4c7aa24  JIANT-B1T3-v1.2.1-b0cf443.fwsc
f28b7334f75173140fd748e64cbf34c0a74f8377f46d2cb4fb769248475c1f89  felucca-V10.8.82.fwsc
SUMS
