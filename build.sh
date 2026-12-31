#!/usr/bin/env bash
set -euo pipefail
ROOT="$(cd "$(dirname "$0")" && pwd)"
MINGW="${MINGW:-/home/ori/.local/share/llvm-mingw-20261117-ucrt-ubuntu-22.04-x86_64/bin}"
CXX="$MINGW/x86_64-w64-mingw32-g++"
SDK="$ROOT/third_party/vicehook-sdk"
MODE="${1:-}"
DEVFLAGS=()
OUT="$ROOT/build/GangTerritories.asi"
IS_DEV=0
SRC=("$ROOT/src/gang_territories.cpp" "$ROOT/src/state.cpp" "$ROOT/src/log.cpp" "$ROOT/src/info.cpp"
     "$ROOT/src/ped.cpp" "$ROOT/src/zones.cpp" "$ROOT/src/grid.cpp" "$ROOT/src/data.cpp" "$ROOT/src/map.cpp"
     "$ROOT/src/spawn.cpp" "$ROOT/src/placement.cpp" "$ROOT/src/waves.cpp" "$ROOT/src/vehicles.cpp"
     "$ROOT/src/war.cpp" "$ROOT/src/gt_rules.cpp" "$ROOT/src/recruit.cpp" "$ROOT/src/version.cpp")
if [ "$MODE" = "dev" ] || [ "${DEV:-}" = "1" ]; then
  DEVFLAGS=(-DGT_DEV)
  SRC+=("$ROOT/src/debug.cpp" "$ROOT/src/poly_draw.cpp" "$ROOT/src/cheat.cpp" "$ROOT/src/ped_grid.cpp" "$ROOT/src/mark_probe.cpp" "$ROOT/src/zone_probe.cpp" "$ROOT/src/dev_check.cpp" "$ROOT/src/ped_case.cpp")
  OUT="$ROOT/build/GangTerritories.dev.asi"
  IS_DEV=1
fi
mkdir -p "$ROOT/build"
VERSION="$(sed -n 's/^## v\([0-9][^ ]*\).*/\1/p' "$ROOT/CHANGELOG.md" | head -n 1)"
COMMIT="$(git -C "$ROOT" rev-parse --short HEAD 2>/dev/null || echo unknown)"
if [ -n "$(git -C "$ROOT" status --porcelain 2>/dev/null || true)" ]; then COMMIT="${COMMIT}-dirty"; fi
KIND="release"
if [ "$IS_DEV" = "1" ]; then KIND="dev"; fi
BUILT="$(date -u '+%Y-%m-%d %H:%M UTC')"
python3 - "$ROOT/build/build_info.cpp" "$VERSION" "$KIND" "$COMMIT" "$BUILT" <<'PY'
import json, pathlib, sys
dst, version, kind, commit, built = sys.argv[1], sys.argv[2], sys.argv[3], sys.argv[4], sys.argv[5]
text = f"v{version} {kind} {commit} ({built})"
pathlib.Path(dst).write_text(
    '#include "common.hpp"\n\n'
    'const char* modVersion() {\n'
    '    return ' + json.dumps(text) + ';\n'
    '}\n'
)
PY
python3 - "$ROOT/data/gang_territories.json" "$ROOT/build/embedded_data.cpp" <<'PY'
import pathlib, sys
src, dst = pathlib.Path(sys.argv[1]), pathlib.Path(sys.argv[2])
text = src.read_text()
if ")GTJSON\"" in text:
    raise SystemExit("gang_territories.json contains the embed delimiter")
dst.write_text(
    '#include "common.hpp"\n\n'
    'const char* embeddedTerritories() {\n'
    '    return R"GTJSON(\n' + text + ')GTJSON";\n'
    '}\n'
)
PY
"$CXX" -shared -O2 -std=c++17 -static -fvisibility=hidden -DNOMINMAX -DWIN32_LEAN_AND_MEAN \
  "${DEVFLAGS[@]}" \
  -I"$SDK/inc" -I"$ROOT/src" -I"$ROOT/third_party/vise" \
  "${SRC[@]}" "$ROOT/build/embedded_data.cpp" "$ROOT/build/build_info.cpp" \
  "$SDK/lib/ViceHook.lib" \
  -o "$OUT" -luser32 -lgdi32
echo "OK: $OUT"
