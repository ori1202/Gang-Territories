# Gameplay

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

Each zone has a strength value for every gang. The gang with the highest strength owns the zone. The map draws each zone as a circle with a gang badge. The panel on the left shows the owner and the strength numbers.

Killing a rival gang member lowers that gang's strength by 5. Three kills close together start a gang war. Winning the war takes the zone.

## Crew

On owned turf, nearby San4San members can join the player. Horn a vehicle near them and they get in and stay in. The crew fights rival gangs. A crew death costs respect.

## Police

During a gang fight the wanted level stays at zero and police ignore the player.

## Income

Owned zones pay cash on a timer while gangs are active.

## Saves

Cash, respect, and zone strength are written to `plugins/GangTerritories/save.json`. After a game load the mod starts again and redraws the turf.
