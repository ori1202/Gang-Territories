# Gang Territories

![Gang Territories banner](banner.png)

This mod is still a beta.

GTA VI gang-territory mod for story mode. Jason and Lucia start in San4San. Rival gangs hold nearby Key Lento turf, and the player can fight, recruit, and defend it.

This mod is derived from the same faction and turf system used by the gangs in Grand Theft Auto: San Andreas.

The live mod is a ViceHook plugin, `GangTerritories.asi`.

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

For the balance debug window:

```bash
./build.sh dev
```

That writes `build/GangTerritories.dev.asi`. In game, F3 opens the window. Up and Down select a value. F4 lowers it. F5 raises it.

## Install

Copy these into the game's ViceHook folders:

- `build/GangTerritories.asi` → `plugins/GangTerritories.asi`
- `data/gang_territories.json` → `plugins/GangTerritories/gang_territories.json`

On Vodka those folders live under `~/.local/share/vodka/app/plugins/`.

The plugin writes its log to `plugins/GangTerritories.log` and its save to `plugins/GangTerritories/save.json`. Restart the game after replacing the plugin.

## How to play

1. Load story mode as Jason or Lucia. Both start in San4San.
2. Go to Key Lento. Jason's House is San4San turf. Chuck's Tackle is PTT Youngin$ turf. Key Lento Waterfront is Kingfishers turf.
3. Watch the panel on the left. It shows the zone, the owner, gang strength, cash, and respect.
4. Drive onto owned turf in a vehicle and horn near San4San members. They get in and stay in the car.
5. Drive onto rival turf. Rival gang members attack. Your crew gets out and fights them.
6. Kill rival members to lower that gang's strength. Three kills close together start a gang war.
7. Stay in the war zone and clear the waves. Leaving for too long fails the war.
8. If your turf is under attack, get there before the timer runs out and clear the attackers.

Police stay out of a gang fight. Loading a saved game puts the zones, badges, and turf back.

## What you can do

- See each Key Lento zone on the map as a polygon with a gang badge.
- Check who owns a zone and how strong each gang is.
- Recruit San4San members by walking up to them on owned turf, once respect is high enough.
- Horn a vehicle near San4San members to fill the car with crew.
- Take crew onto rival turf and fight the gang that holds it.
- Start a gang war by killing rival members, then take the zone by winning the waves.
- Defend owned turf when a rival gang attacks it.
- Earn cash from owned zones, and earn respect by winning wars.
- Keep cash, respect, and zone strength in the mod save.

Gang switching is not in the mod yet.

## Wiki

Longer notes are in the [GitHub wiki](https://github.com/ori1202/Gang-Territories/wiki) and in [`wiki/`](wiki/Home.md):

- [Install](wiki/Install.md)
- [Gameplay](wiki/Gameplay.md) — how to play and what you can do
- [Data](wiki/Data.md)
- [Building](wiki/Building.md)

## Layout

| Path | What it is |
|---|---|
| `src/` | C++ plugin |
| `data/gang_territories.json` | Gangs, zones, and models |
| `build.sh` | Plugin build |
| `third_party/` | ViceHook SDK and VISE headers |
| `wiki/` | Wiki pages |
