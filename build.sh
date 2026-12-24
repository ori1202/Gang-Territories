#!/usr/bin/env bash
set -euo pipefail
ROOT="$(cd "$(dirname "$0")" && pwd)"
MINGW="${MINGW:-/home/ori/.local/share/llvm-mingw-20261117-ucrt-ubuntu-22.04-x86_64/bin}"
CXX="$MINGW/x86_64-w64-mingw32-g++"
SDK="$ROOT/third_party/vicehook-sdk"
mkdir -p "$ROOT/build"
"$CXX" -shared -O2 -std=c++17 -static -fvisibility=hidden -DNOMINMAX -DWIN32_LEAN_AND_MEAN \
  -I"$SDK/inc" -I"$ROOT/src" -I"$ROOT/third_party/vise" \
  "$ROOT/src/gang_territories.cpp" \
  "$ROOT/src/state.cpp" \
  "$ROOT/src/log.cpp" \
  "$ROOT/src/info.cpp" \
  "$ROOT/src/ped.cpp" \
  "$ROOT/src/zones.cpp" \
  "$ROOT/src/data.cpp" \
  "$ROOT/src/map.cpp" \
  "$ROOT/src/spawn.cpp" \
  "$ROOT/src/war.cpp" \
  "$ROOT/src/recruit.cpp" \
  "$SDK/lib/ViceHook.lib" \
  -o "$ROOT/build/GangTerritories.asi" -luser32 -lgdi32
echo "OK: $ROOT/build/GangTerritories.asi"
