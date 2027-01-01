# Gameplay

## How to play

1. Load story mode as Jason or Lucia. Both start in San4San with 20 respect.
2. Go to Key Lento. Jason's House is San4San turf. The other drawn Key Lento regions start under rival gangs.
3. Fight updates appear as subtitles. A war, a cleared wave, a captured zone, an attack on your turf, the warning to return to the fight, a failed war, and a lost defense each get a line.
4. Look at a San4San member and press Space on RECRUITE. Crew size depends on respect. Recruiting, leaving the crew, and a full crew show as subtitles.
5. In a vehicle, horn near San4San members on owned turf. They get in and stay in the car. A subtitle says when the crew gets in, and when a member will follow on the bike.
6. Drive onto rival turf. Rival gang members attack. Horn crew get out and fight them. Before a war, a rival zone has 3 to 6 members walking in groups of 3 or 4, and sometimes 2.
7. Kill rival members to lower that gang's strength by 5. Three kills close together start a gang war, and a subtitle names the gang and the zone.
8. Stay in the war zone and clear the waves. After 10 seconds away the game warns you to return. After 30 seconds away the war fails.
9. If your turf is under attack, get there before the timer runs out and clear the attackers. A subtitle says you have five minutes.

Police stay out of a gang fight. Loading a saved game puts the zones, badges, and turf back.

## What you can do

- See each Key Lento zone on the map as a polygon. Jason's House keeps the San4San S4 badge. Buying something leaves those zones and the NPC marks on the map.
- Look at a San4San member and press Space on RECRUITE.
- Horn a vehicle near San4San members to fill the car with crew.
- Take crew onto rival turf and fight the gang that holds it.
- Start a gang war by killing rival members, then take the zone by winning the waves.
- Defend owned turf when a rival gang attacks it.
- Stop a heavy-turf patrol to take its supplies. The cash goes to the gang balance at Jason's House. A subtitle names the gang and the zone when that patrol starts. Stopping the patrol names that gang in the supply subtitle, including after the war has ended. The supply subtitle names the amount that went to the gang balance. The patrol driver carries that gang's street weapon. The gunner carries an SMG. If the patrol leaves without being stopped, a subtitle says that gang's patrol left.
- Look at a rival gang member, a wave fighter, or a patrol member and the prompt shows that member's name and gang tag.
- Look at a San4San member and the prompt shows that member's name and gang tag. Each gang has its own set of member names.
- If a recruited member dies, a subtitle names that member and respect drops.
- Look at the San4San member smoking by Jason's House and the prompt shows that member's name.
- A downed gang member who is still alive is deleted when the zone, wave, or crew drops them. A dead body stays.
- After you die or get arrested, a rival zone you were fighting stops attacking, unless a gang war is still active. You have to pick that fight again.
- Earn cash from owned zones, stand at the bin-bag pile at Jason's House to collect it, and earn respect by winning wars.
- At those bin bags, press E to buy armor and a gun for $250. Higher respect buys a better gun, and a small respect spend arms the crew. Cash pickups, supply purchases, and trunk finds show as subtitles.
- See more gang cars at each zone as respect rises. At 20 respect a street gang also keeps one bike at its zone. Organization turf does not get that bike.
- See gangs carry better weapons as respect rises. Every other street member keeps that gang's own gun.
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

Killing a rival gang member lowers that gang's strength by 5. Three kills close together start a gang war, and a subtitle names the gang and the zone. A war has three waves. Light turf keeps 8 members on every wave. Moderate turf sends 8, then 10, then 10. Heavy turf sends 8, then 10, then 12. Winning the war takes the zone, and a subtitle names that zone.

The first wave carries baseball bats, pistols, and Micro SMGs. Heavy turf may add a few SMGs. From the second wave, light turf brings Micro SMGs, and tougher turf brings SMGs and AK-47s. The third wave is mostly AK-47s, with a few SMGs.

Rival gangs can also attack owned turf. A subtitle names the gang and says they are attacking the hood. Get there and clear the attackers. Those attacks wait until you engage, by entering rival turf, fighting a rival, recruiting a member, or horning for crew. The attack subtitle names the gang and the zone. Holding the defense names the gang that was driven off. Losing it names the gang that took the zone.

## Crew

Looking at a San4San member shows that member's name and the S4 tag, and Greet becomes RECRUITE. Looking at a rival gang member, a wave fighter, or a patrol member shows that member's name and gang tag. Looking at the San4San member smoking by Jason's House shows that member's name. Walking up does not recruit them. Looking at a recruited member shows DISENGAGE. Space uses that option. Recruiting a member names that member in the subtitle. Leaving the crew names that member in the subtitle. Horn a vehicle near them and they get in and stay in. The crew is capped at 3, and each recruited member shows a green mark on the map. While you and a gang member are in your car, that member has 5 times normal health. The crew fights rival gangs. A crew death costs respect, and a subtitle names the member who died.

Respect starts at 20. At 20 respect a street gang also gets one bike at its zone. Organization turf does not get that bike. A gang member can take a street bike and follow your car. Higher respect puts more gang cars at each zone and gives gangs better weapons. Each gang starts with a different car from the existing gang-car list. The first fighter of a wave or attack is named in a subtitle. Rival gangs try to take San4San turf every 30 to 50 minutes. A gang war makes that gang hostile. Other rival gangs stay peaceful unless you provoke them, and they go back to peace when the war ends. When you start a fight with a rival gang, a subtitle names that gang and the zone.

## Police

During a gang fight the wanted level stays at zero and police ignore the player.

## Income

Owned zones add cash to the gang balance at Jason's House on a timer while gangs are active. Stand at the pile of cash bin bags, including its height, to move that balance into your cash. Cash stops at $20,000, so a pickup takes only what fits. After a pickup, wait 10 minutes before taking more.

At the same bags, press E to buy armor and a gun for $250. Standing there without pressing E still collects the gang balance. The gun follows your respect. If respect can fall by 5 and stay in the current respect tier, the purchase also spends that respect and arms your crew. After a purchase, wait 2 minutes before buying again.

## Saves

Cash, the gang balance, respect, and zone strength are written to `plugins/GangTerritories/save.json`. After a game load the mod starts again and redraws the turf.
