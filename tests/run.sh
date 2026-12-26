#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
# Only the ViceHook ABI declarations need Windows types in this host test.
mkdir -p build/test-include
cat > build/test-include/windows.h <<'EOF'
#pragma once
#define __declspec(x)
using HMODULE = void*;
using DWORD = unsigned int;
using BYTE = unsigned char;
using WORD = unsigned short;
using SHORT = short;
EOF
"${CXX:-g++}" -std=c++17 -O1 -Ibuild/test-include -Ithird_party/vicehook-sdk/inc -Isrc \
    src/{state,info,gt_rules,war,placement,waves,zones}.cpp tests/war.cpp -o build/war-tests
./build/war-tests
"${CXX:-g++}" -std=c++17 -O1 -Isrc src/grid.cpp tests/grid.cpp -o build/grid-tests
./build/grid-tests
