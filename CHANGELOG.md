# Changelog

Gang Territories is still a beta. Each release is a GitHub prerelease.

## v0.6.1 — 2026-12-28

- Buying something no longer clears the territory map or the NPC marks. A zone or mark is drawn again only after its map position is gone.
- Wave fighters and patrol members stay visible. A fighter no longer turns transparent while the gun still shows and shoots.
- A San4San bike rider no longer shoots the player.

## v0.6.0 — 2026-12-27

- The left turf panel is gone. Wars, waves, captures, attacks, and successful defenses now use subtitles.
- A respect gain shows an upgrade subtitle only when it unlocks a larger crew or the gang bike.
- The Jason's House cash pickup is seven upright bin bags piled together. Stand at the pile, including its height, to collect.

## v0.5.2 — 2026-12-27

- Owned zones add cash to the gang balance at Jason's House. Walk into the cash bin bag to move that balance into your cash.
- Cash stops at $20,000, so a pickup takes only what fits. After a pickup, wait 10 minutes before taking more.
- A San4San member sits by the house and smokes.

## v0.5.1 — 2026-12-27

- Each territory has a light, moderate, or heavy defense level. The map stacks the zone fill once, twice, or three times so heavier turf looks darker.
- Wave weapons follow that defense level. The first wave carries bats, pistols, and Micro SMGs, and heavy turf may add a few SMGs.
- A wave member assigned a baseball bat keeps that bat in hand.
- Before a war, a rival zone keeps 3 to 6 members. They walk in groups of 3 or 4, and sometimes 2.
- An older save that still has a zone at the old uniform strength of 35 takes the new starting defense level.

## v0.5.0 — 2026-12-26

- Rival gang members stay peaceful and walk around until the player provokes them. Unprovoked rivals are not marked red.
- Enemy marks show only while the enemy is in sight.
- War waves wait at least 10 seconds.
- A gang car spawn blocks another car within 7 meters for 6 hours only while a gang car is still there, so zone cars can spawn again later.
- A nearby gang member's kill counts toward starting a war.
- Recruited members on foot do not shoot rivals before the first wave. Recruits in a car may shoot earlier.
- Each zone keeps 8 to 12 members. Dead members are replaced unless a rival is taking the zone.
- One to three times, one San4San member is high and cannot be recruited.
- The map keeps the San4San S4 badge on Jason's House and drops the other zone labels.
- Look at a San4San member and press Space on RECRUITE. A recruited member shows DISENGAGE. Walking up no longer recruits.
- The crew is capped at 3. Recruited members show a green mark on the map.
- In a San4San zone, gang members and recruits fight an NPC who is shooting the player.

## v0.4.1 — 2026-12-26

- Gang and zone data is built into `GangTerritories.asi`. Installing the plugin is enough.
- If `plugins/GangTerritories/gang_territories.json` is missing, the plugin writes that file on the first start.
- A JSON file already in that folder is used instead of the built-in copy.

## v0.4.0 — 2026-12-26

- Key Lento uses the drawn regions. Each zone is up to three touching cover boxes.
- Jason's House starts as San4San. The other Key Lento zones start under rival gangs.
- Gang cars spawn on roads inside the zone's car polygon.
- Rival gangs try to take San4San turf every 30 to 50 minutes.
- A leftover attack delay shorter than 30 minutes is rolled again when a save loads.
- The dev build can draw polygons, show their cover as police event zones, and fly with noclip.

## v0.3.0 — 2026-12-26

- Gang wars start after three kills of rival members who are on foot, within five minutes, in that enemy zone. The player can be on foot or in a car. Patrol crews do not count.
- A war has three waves of 8, 10, and 12 members. The zone changes hands only after the third wave.
- Wave weapons follow the turf's defense: light, moderate, or heavy. Heavier turf draws more map layers.
- Waves try to spawn out of view. A stranded enemy can regroup on the street. Downed enemies leave the remaining count.
- Gang members spawn on the street near the player's height, not on roofs or inside closed buildings.
- A rival attack marks the turf in red. Three cars and 8 to 12 attackers spawn on arrival. The defense timer is five minutes.
- Losing a defense costs respect. Getting wasted or busted before the attackers spawn cancels the invasion.
- Missions pause gang activity. Rival attacks wait five minutes after a mission.
- A gang war does not clear the wanted level, but it stops the wanted level from rising.
- Gang cars use the controlling gang's color, refresh each game day, and stay locked on rival turf.
- Press E behind a parked gang car to search the trunk for armor and a gun.
- Gang cars spawn on road nodes and no longer teleport back when driven between the boxes of one zone.
- A missing map blip no longer respawns a second copy of the gang.

## v0.2.0 — 2026-12-25

- Key Lento zones draw as polygons with a gang badge.
- Respect starts at 20. Higher respect adds zone cars and better gang weapons.
- At 20 respect each zone also gets one bike. A gang member can ride it and follow the car.
- Crew in the player car have 5 times normal health.
- Zone cars and the bike spawn on the road and stay on the ground.
- After the last war wave, stay in the zone until the claim timer finishes.
- The turf panel shows the claim timer and the time left before reputation drops.
- Rival gang members show in red on the minimap.
- Rival attacks and zone income come faster than the first beta.

## v0.1.0 — 2026-12-24

- First playable build for GTA VI 1.0.2.1.
- Jason and Lucia start in San4San. Key Lento starts with San4San, PTT Youngin$, and Kingfishers turf.
