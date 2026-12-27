# Data

Zone and gang data lives in `data/gang_territories.json` and is built into `GangTerritories.asi`. A `plugins/GangTerritories/gang_territories.json` file overrides that built-in copy.

## Config

- `player_gang` is `SAN4SAN`.
- `player_members` lists Jason and Lucia.
- Spawn range, despawn range, war timers, and income are in the same config block.

## Gangs

Each gang has a name, kind, relationship group, map circle, badge tag, ped models, fallback model, and weapons.

| Id | Name | Kind |
|---|---|---|
| `PTT` | PTT Youngin$ | street |
| `SAN4SAN` | San4San | street |
| `FINAL_CHAPTER` | Final Chapter MC | street |
| `MARABUNTA` | Marabunta Grande | street |
| `KOLT` | Kolt & Associates | street |
| `GUARDIA` | Guardia Brothers | organization |
| `POLILLA` | La Polilla Negra | organization |
| `KINGFISHERS` | Kingfishers | organization |
| `BALKAN` | Balkan Mob | organization |

Ped models are the game's model names, such as `g_m_m_san4san_00` and `g_m_y_pttyoungins_00`. Balkan Mob uses `cs_dardan` and `cs_burim`.

## Zones

A zone has an id, a display name, defenders, starting strength, and either a polygon outline or a list of boxes. `rot_offset` turns the city grid, `block` is the U1 square, and `z` plus `sz` set the volume height. The plugin covers a polygon with touching U1 squares and U2 rectangles of `block` by `2 * block`. There is no U3 or U4. Each zone is up to three touching boxes. `car_polygon` is the road area used to spawn gang cars. The map draws the joined boxes as a polygon. Jason's House keeps the San4San S4 badge. The generated boxes are written to `plugins/GangTerritories/boxes.json`.

Jason's House starts as San4San. The other Key Lento regions start under rival gangs. A leftover group of one or two boxes stays its own zone when a region cannot fill another group of three.

Starting strength sets the defense level. A strength under 30 is light, 30 to 49 is moderate, and 50 or more is heavy. Nearby Key Lento turf starts light, the middle band starts moderate, and the farther southwest and west shore zones start heavy.

## Save

`save.json` stores cash, the gang balance, the wait after a cash pickup, respect, and each zone's strength. A save whose zone ids do not match the current zones leaves the new starting owners in place.
