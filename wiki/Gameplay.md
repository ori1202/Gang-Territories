# Gameplay

## How to play

1. Load story mode as Jason or Lucia. Both start in San4San with 20 respect.
2. Go to Key Lento. Jason's House is San4San turf. The other drawn Key Lento regions start under rival gangs.
3. Fight updates appear as subtitles. A war, a cleared wave, a captured zone, and an attack on your turf each get a line.
4. Look at a San4San member and press Space on RECRUITE. Crew size depends on respect.
5. In a vehicle, horn near San4San members on owned turf. They get in and stay in the car.
6. Drive onto rival turf. Rival gang members attack. Horn crew get out and fight them. Before a war, a rival zone has 3 to 6 members walking in groups of 3 or 4, and sometimes 2.
7. Kill rival members to lower that gang's strength by 5. Three kills close together start a gang war.
8. Stay in the war zone and clear the waves. After 10 seconds away the game warns you to return. After 30 seconds away the war fails.
9. If your turf is under attack, get there before the timer runs out and clear the attackers.

Police stay out of a gang fight. Loading a saved game puts the zones, badges, and turf back.

## What you can do

- See each Key Lento zone on the map as a polygon. Jason's House keeps the San4San S4 badge. Buying something leaves those zones and the NPC marks on the map.
- Look at a San4San member and press Space on RECRUITE.
- Horn a vehicle near San4San members to fill the car with crew.
- Take crew onto rival turf and fight the gang that holds it.
- Start a gang war by killing rival members, then take the zone by winning the waves.
- Defend owned turf when a rival gang attacks it.
- Earn cash from owned zones, stand at the bin-bag pile at Jason's House to collect it, and earn respect by winning wars.
- See more gang cars at each zone as respect rises.
- See gangs carry better weapons as respect rises.
- Keep cash, respect, and zone strength in the mod save.

## Gangs

Street gangs:

- PTT Youngin$
- San4San
- Final Chapter MC
- Marabunta Grande
- Kolt & Associates

Criminal organizations:

- Guardia Brothers
- La Polilla Negra
- Kingfishers
- Balkan Mob

Jason and Lucia are in San4San. Changing gangs is not implemented.

## Turf

Each zone has a strength value for every gang. The gang with the highest strength owns the zone. The map draws each zone as a polygon. Jason's House keeps the San4San S4 badge. Rival turf and rival gang members show in red on the minimap.

Defense has three levels, taken from the controlling gang's strength. Light turf is under 30, moderate turf is 30 to 49, and heavy turf is 50 or more. The map stacks the same zone fill once for light turf, twice for moderate turf, and three times for heavy turf, so a stronger hold reads as a darker shade of that gang's color.

Killing a rival gang member lowers that gang's strength by 5. Three kills close together start a gang war. A war has three waves. Winning the war takes the zone.

The first wave carries baseball bats, pistols, and Micro SMGs. Heavy turf may add a few SMGs. From the second wave, light turf brings Micro SMGs, and tougher turf brings SMGs and AK-47s. The third wave is mostly AK-47s, with a few SMGs.

Rival gangs can also attack owned turf. A subtitle says the hood is under attack. Get there and clear the attackers.

## Crew

Looking at a San4San member names them san4san, and Greet becomes RECRUITE. Walking up does not recruit them. Looking at a recruited member shows DISENGAGE. Space uses that option. Horn a vehicle near them and they get in and stay in. The crew is capped at 3, and each recruited member shows a green mark on the map. While you and a gang member are in your car, that member has 5 times normal health. The crew fights rival gangs. A crew death costs respect.

Respect starts at 20. At 20 respect each zone also gets one bike. A gang member can take that bike and follow your car. Higher respect puts more gang cars at each zone and gives gangs better weapons. Rival gangs try to take San4San turf every 30 to 50 minutes.

## Police

During a gang fight the wanted level stays at zero and police ignore the player.

## Income

Owned zones add cash to the gang balance at Jason's House on a timer while gangs are active. Stand at the pile of cash bin bags, including its height, to move that balance into your cash. Cash stops at $20,000, so a pickup takes only what fits. After a pickup, wait 10 minutes before taking more.

## Saves

Cash, the gang balance, respect, and zone strength are written to `plugins/GangTerritories/save.json`. After a game load the mod starts again and redraws the turf.
