# Gang Territories

GTA VI gang-territory mod for story mode. Jason and Lucia start in San4San. Rival gangs hold nearby Key Lento turf, and the player can fight, recruit, and defend it.

This mod is derived from the same faction and turf system used by the gangs in Grand Theft Auto: San Andreas.

The live mod is a ViceHook plugin, `GangTerritories.asi`. The older Luau scripts are still in the repo and are not the running version.

Wiki: [https://github.com/ori1202/Gang-Territories/wiki](https://github.com/ori1202/Gang-Territories/wiki)

## Requirements

- GTA VI 1.0.2.1
- ViceHook, with VISE for the map badges
- A Windows cross compiler. `build.sh` uses llvm-mingw.

## Build

```bash
./build.sh
```

The plugin is written to `build/GangTerritories.asi`.

## Install

Copy these into the game's ViceHook folders:

- `build/GangTerritories.asi` → `plugins/GangTerritories.asi`
- `data/gang_territories.json` → `plugins/GangTerritories/gang_territories.json`

On Vodka those folders live under `~/.local/share/vodka/app/plugins/`.

The plugin writes its log to `plugins/GangTerritories.log` and its save to `plugins/GangTerritories/save.json`. Restart the game after replacing the plugin.

## Play

- Jason's House starts as San4San turf.
- Chuck's Tackle starts as PTT Youngin$ turf.
- Key Lento Waterfront starts as Kingfishers turf.
- Walk up to your own gang members on owned turf to recruit them.
- Horn a vehicle near San4San members to have them get in and fight rival gangs.
- Kill rival gang members to lower that gang's strength. Enough kills start a gang war.
- Police stay out of a gang fight.
- Loading a saved game puts the zones, badges, and crew back.

Gang switching is not in the mod yet.

## Wiki

Longer notes are in the [GitHub wiki](https://github.com/ori1202/Gang-Territories/wiki) and in [`wiki/`](wiki/Home.md):

- [Install](wiki/Install.md)
- [Gameplay](wiki/Gameplay.md)
- [Data](wiki/Data.md)
- [Building](wiki/Building.md)

## Layout

| Path | What it is |
|---|---|
| `src/` | C++ plugin |
| `data/gang_territories.json` | Gangs, zones, and models |
| `build.sh` | Plugin build |
| `lib/`, `gang_territories.luau` | Earlier Luau version |
| `third_party/` | ViceHook SDK and VISE headers |
| `wiki/` | Wiki pages |
