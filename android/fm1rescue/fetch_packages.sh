#!/bin/sh
# The two packages FM-1 Rescue carries (not in git: *.fwsc is ignored), from the public installers. BYTE: pinned by its
# sha256 (its versions.json publishes it). FM: checked against the public installer's own SHA256SUMS and pinned below.
set -e
A="$(cd "$(dirname "$0")" && pwd)/app/src/main/assets"
B=JIANT-B1T3-v1.9.6-1e14d91.fwsc
curl -fsSL -o "$A/$B" "https://juanjiant-bit.github.io/JIANT-BYTE/firmware/$B"
curl -fsSL -o "$A/FM-SHA256SUMS" https://juanjiant-bit.github.io/JIANT/firmware/SHA256SUMS
F=$(awk '/felucca-V10\.9\.55.*\.fwsc/{print $2; exit}' "$A/FM-SHA256SUMS")
test -n "$F"
curl -fsSL -o "$A/felucca-V10.9.55.fwsc" "https://juanjiant-bit.github.io/JIANT/firmware/$F"
cd "$A"
echo "8bd005f9dfed14fa269ea99ae50e565dfa8f5957972a40a5cb2d707f2cf9c903  $B" | sha256sum -c
echo "$(awk -v f="$F" '$2==f{print $1}' FM-SHA256SUMS)  felucca-V10.9.55.fwsc" | sha256sum -c
rm FM-SHA256SUMS
