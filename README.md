# Gang Territories

![Gang Territories banner](banner.png)

This mod is still a beta.

GTA VI gang-territory mod for story mode. Jason and Lucia start in San4San. Rival gangs hold nearby Key Lento turf, and the player can fight, recruit, and defend it.

This mod is derived from the same faction and turf system used by the gangs in Grand Theft Auto: San Andreas.

The live mod is a ViceHook plugin, `GangTerritories.asi`.

Wiki: [https://github.com/ori1202/Gang-Territories/wiki](https://github.com/ori1202/Gang-Territories/wiki)

Changes: [CHANGELOG.md](CHANGELOG.md)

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

That writes `build/GangTerritories.dev.asi`. In game, F3 opens the balance window. Up and Down select a value. F4 lowers it. F5 raises it. F6 opens the grid window for polygon cover values. F8 finds the seed with the fewest boxes, and F9 finds the seed with the most. F11 opens the dev menu. R stamps the player's position, puts a floating prop there, and adds a polygon corner. E undoes the last stamp. Q toggles infinite lives and noclip. F asks for a label name, then saves `GangTerritories/drawn_polygon.json`. T shows the drawn polygons as police event zones, one fill per cover box. N spawns a San4San member high on crack near the player. WASD moves toward the camera look, Space goes up, Ctrl goes down, and Shift flies faster.

## Install

Copy `build/GangTerritories.asi` to `plugins/GangTerritories.asi`. The gang and zone data is inside the plugin. If `plugins/GangTerritories/gang_territories.json` is missing, the plugin writes that file on the first start. A file already in that folder is used instead of the built-in copy.

On Vodka the plugin folder is `~/.local/share/vodka/app/plugins/`.

The plugin writes its log to `plugins/GangTerritories.log` and its save to `plugins/GangTerritories/save.json`. Restart the game after replacing the plugin.

## How to play

1. Load story mode as Jason or Lucia. Both start in San4San.
2. Go to Key Lento. Jason's House is San4San turf. The other drawn Key Lento regions start under rival gangs.
3. Fight updates appear as subtitles. A war, a cleared wave, a captured zone, an attack on your turf, a failed war, and a lost defense each get a line.
4. Drive onto owned turf in a vehicle and horn near San4San members. They get in and stay in the car. A subtitle says when the crew gets in, and when a member will follow on the bike.
5. Drive onto rival turf. Rival gang members attack. Your crew gets out and fights them.
6. Kill three rival members who are on foot, within five minutes, while you are in that enemy zone. You can be on foot or in a car. A nearby gang member's kill also counts. Patrol drivers and passengers do not count. The war subtitle names the gang and the zone.
7. Stay in the war zone and clear three waves. Light turf keeps 8 members on every wave. Moderate turf sends 8, then 10, then 10. Heavy turf sends 8, then 10, then 12. Leaving for too long fails the war. The zone becomes yours only after the third wave.
8. If your turf is under attack, a red mark appears on the map. You have five minutes to get there and clear the attackers. Winning a zone names that zone. Holding a defense names the gang that was driven off.

Rival gangs do not attack your turf until you engage: enter rival turf, fight a rival, recruit a member, or horn for crew. When an attack starts, the subtitle names the attacking gang and the zone. A subtitle says you have five minutes. A gang war makes that gang hostile. Other rival gangs stay peaceful unless you provoke them. When you start a fight with a rival gang, a subtitle names that gang and the zone.

A gang war does not clear your wanted level, but it stops the wanted level from rising. Missions pause gang activity, and rival gangs wait five minutes after a mission before they can attack. Loading a saved game puts the zones, badges, and turf back.

## What you can do

- See each Key Lento zone on the map as a polygon. Jason's House keeps the San4San S4 badge.
- Look at a San4San member and press Space on RECRUITE to recruit them, once respect is high enough. Recruiting names that member in the subtitle. Leaving the crew names that member in the subtitle. A full crew also shows as a subtitle.
- Look at a San4San member and the prompt shows that member's name and the S4 tag. Greet becomes RECRUITE. A recruited member shows DISENGAGE. Space uses that option.
- Look at a rival gang member or a wave fighter and the prompt shows that member's name and gang tag.
- Look at the San4San member smoking by Jason's House and the prompt shows that member's name.
- Horn a vehicle near San4San members to fill the car with crew. The crew is capped at 3.
- Recruited members show a green mark on the map.
- If a recruited member dies, a subtitle names that member and respect drops.
- Take crew onto rival turf and fight the gang that holds it.
- Start a gang war by killing three rival members on foot, then take the zone by winning all three waves.
- Defend owned turf when a rival gang attacks it.
- Stop a heavy-turf patrol to take its supplies. The cash goes to the gang balance at Jason's House. A subtitle names the gang and the zone when that patrol starts. Stopping the patrol names the supply amount that went to the gang balance. The patrol driver carries that gang's street weapon. The gunner carries an SMG. If the patrol leaves without being stopped, a subtitle says that gang's patrol left.
- Look at a patrol driver or gunner and the prompt shows that member's name and gang tag.
- See light, moderate, and heavy turf as one, two, or three stacked map layers. Wave weapons get stronger in those zones, and only heavy turf reaches 12 members on the last wave.
- Press E behind a parked gang car to search the trunk for armor and a gun.
- Rival gang cars stay locked. Gang cars use the controlling gang's color and refresh each game day. Each gang starts with a different car from that list.
- At 20 respect a street gang also keeps one bike at its zone. Organization turf does not get that bike.
- After you die or get arrested, a rival zone you were fighting stops attacking, unless a gang war is still active.
- Earn cash from owned zones, stand at the bin-bag pile at Jason's House to collect it, and earn respect by winning wars.
- At those bin bags, press E to buy armor and a gun for $250. Higher respect buys a better gun, and a small respect spend arms the crew. Cash pickups, supply purchases, and trunk finds show as subtitles.
- Keep cash, respect, and zone strength in the mod save.

Gang switching is not in the mod yet.

## Zone shapes

A zone is a polygon outline or a list of boxes. The plugin covers an outline with touching U1 squares and U2 rectangles twice as long as they are wide, then keeps those boxes as the territory volume. Each Key Lento zone is up to three touching boxes. Related methods for covering a shape with rectangles, including quadtree decomposition and distance-transformation decomposition, are reviewed in Tomáš Suk, Cyril Höschl IV, and Jan Flusser, [Rectangular Decomposition of Binary Images](https://library.utia.cas.cz/separaty/2012/ZOI/suk-rectangular%20decomposition%20of%20binary%20images.pdf).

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
| `src/gt_rules.cpp` | Live rules, wave sizes, and weapon tiers |
| `data/gang_territories.json` | Gangs, zones, and models |
| `tests/` | Host tests for wars, spawns, and recovery |
| `build.sh` | Plugin build |
| `third_party/` | ViceHook SDK and VISE headers |
| `wiki/` | Wiki pages |
| `CHANGELOG.md` | Release notes |
