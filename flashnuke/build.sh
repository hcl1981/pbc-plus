#!/usr/bin/env bash
#
# Baut flashnuke für den PicoBoy Color Plus.
# Löscht den ganzen Flash-Speicher des Geräts
#
# Aufruf:   ./build.sh          bauen
#           ./build.sh clean    Bauordner löschen und neu bauen
#
# Das Ergebnis landet in ../dist/flashnuke.uf2
#
set -uo pipefail
HIER="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
. "${HIER}/../tools/pbc_build.sh"

[ "${1:-}" = clean ] && rm -rf "${HIER}/build"

pbc_head "flashnuke — löscht den ganzen Flash-Speicher"
pbc_need cmake git python3 arm-none-eabi-gcc gcc || exit 1
pbc_sdk || exit 1

pbc_cmake_build "${HIER}" "${HIER}/build"  || exit 1
pbc_collect "${HIER}/build/flashnuke.uf2" "flashnuke.uf2" || exit 1

pbc_verify_dist "flashnuke.uf2" || exit 1
pbc_hint_flash
