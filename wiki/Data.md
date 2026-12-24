# Data

Zone and gang data lives in `data/gang_territories.json`.

## Config

- `player_gang` is `SAN4SAN`.
- `player_members` lists Jason and Lucia.
- Spawn range, despawn range, war timers, and income are in the same config block.

## Gangs

Each gang has a name, kind, relationship group, map circle, badge tag, ped models, fallback model, and weapons.

Ped models are the game's model names, such as `g_m_m_san4san_00` and `g_m_y_pttyoungins_00`. Balkan Mob uses `cs_dardan` and `cs_burim`.

## Zones

A zone has an id, a display name, defenders, starting strength, and one or more rotated boxes. The boxes are the territory volume. The map marker is a circle around that volume.

## Save

`save.json` stores cash, respect, and each zone's strength. A save from the old Grove, Ballas, and Vagos roster is ignored for strength, so the new starting owners stay in place.
