# Install

## Requirements

- GTA VI 1.0.2.1
- ViceHook
- VISE, for the gang badges on the map

## Files

Build the plugin with `./build.sh`, then copy:

| From | To |
|---|---|
| `build/GangTerritories.asi` | `plugins/GangTerritories.asi` |
| `data/gang_territories.json` | `plugins/GangTerritories/gang_territories.json` |

Restart the game after replacing the plugin. A running game keeps the plugin that was loaded at startup.

## Runtime files

| File | Purpose |
|---|---|
| `plugins/GangTerritories.log` | Plugin log |
| `plugins/GangTerritories/save.json` | Cash, respect, and zone strength |

Loading an older save that still uses Grove, Ballas, and Vagos leaves the new starting strengths in place.
