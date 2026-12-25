# Building

## Command

```bash
./build.sh
```

`build.sh` compiles the C++ files in `src/` with llvm-mingw and links ViceHook. The output is `build/GangTerritories.asi`.

```bash
./build.sh dev
```

The dev build adds `src/debug.cpp` and `src/map_probe.cpp` and writes `build/GangTerritories.dev.asi`. F3 opens the balance window. Up and Down select a value. F4 lowers it. F5 raises it.

Set `MINGW` if the compiler is not at the path in `build.sh`.

## Source

| File | Role |
|---|---|
| `src/gang_territories.cpp` | Plugin entry and tick order |
| `src/data.cpp` | JSON load and save |
| `src/map.cpp` | Polygons, badges, and the turf panel |
| `src/spawn.cpp` | Gang defenders and war waves |
| `src/war.cpp` | Offense, defense, and kill strength |
| `src/recruit.cpp` | Crew, horn boarding, and income |
| `src/ped.cpp` | Combat, weapons, and police hold |
| `src/zones.cpp` | Zone volumes and containment |
| `src/info.cpp` | Strength, ownership, and weapons |
| `src/state.cpp` | Shared plugin state |
| `src/log.cpp` | Plugin log |
| `src/debug.cpp` | Dev-only balance window |
| `src/map_probe.cpp` | Dev-only map draw probe |

Startup runs from `ViceHookOnLoad`. The plugin does not start its script from `DllMain`.

## Log

`plugins/GangTerritories.log` records zone owners, spawns, kills, and wars.
