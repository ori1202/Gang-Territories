# Building

## Command

```bash
./build.sh
```

`build.sh` compiles the C++ files in `src/` with llvm-mingw, builds `data/gang_territories.json` into the plugin, and links ViceHook. The output is `build/GangTerritories.asi`.

```bash
./build.sh dev
```

The dev build adds `src/debug.cpp`, `src/poly_draw.cpp`, and `src/cheat.cpp`, and writes `build/GangTerritories.dev.asi`. F3 opens the balance window. Up and Down select a value. F4 lowers it. F5 raises it. F6 opens the grid window. There you can change seed, block, rotation, keep thresholds, and split rate, then rebuild the zone boxes. F8 applies the seed with the fewest boxes. F9 applies the seed with the most boxes. F11 shows the loaded version and opens the dev menu. R stamps the player's position as a polygon corner and puts a floating prop there. E undoes the last stamp. Q toggles infinite lives and noclip. F asks for a label name, then saves `GangTerritories/drawn_polygon.json`. T shows the drawn polygons as police event zones, one fill per cover box. N spawns a San4San member high on crack near the player. WASD moves toward the camera look, Space goes up, Ctrl goes down, and Shift flies faster.

Set `MINGW` if the compiler is not at the path in `build.sh`.

## Source

| File | Role |
|---|---|
| `src/gang_territories.cpp` | Plugin entry and tick order |
| `src/data.cpp` | JSON load and save |
| `src/grid.cpp` | Polygon to city-grid boxes |
| `src/map.cpp` | Polygons, badges, and the turf panel |
| `src/spawn.cpp` | Gang defenders and war waves |
| `src/war.cpp` | Offense, defense, and kill strength |
| `src/recruit.cpp` | Crew, horn boarding, and income |
| `src/ped.cpp` | Combat, weapons, and police hold |
| `src/zones.cpp` | Zone volumes and containment |
| `src/info.cpp` | Strength, ownership, and weapons |
| `src/state.cpp` | Shared plugin state |
| `src/log.cpp` | Plugin log |
| `src/debug.cpp` | Dev-only balance and grid windows |
| `src/poly_draw.cpp` | Dev-only polygon draw tool |
| `src/cheat.cpp` | Dev-only F11 menu, infinite lives, and noclip |

Startup runs from `ViceHookOnLoad`. The plugin does not start its script from `DllMain`.

## Log

`plugins/GangTerritories.log` records zone owners, spawns, kills, and wars.
