# Install

This mod is still a beta.

## Requirements

- GTA VI 1.0.2.1
- ViceHook
- VISE, for the gang badges on the map

## Files

Build the plugin with `./build.sh`, then copy `build/GangTerritories.asi` to `plugins/GangTerritories.asi`. The gang and zone data is inside the plugin. If `plugins/GangTerritories/gang_territories.json` is missing, the plugin writes that file on the first start. A file already in that folder is used instead of the built-in copy.

On Vodka the plugin folder is `~/.local/share/vodka/app/plugins/`.

Restart the game after replacing the plugin. A running game keeps the plugin that was loaded at startup.

## Runtime files

| File | Purpose |
|---|---|
| `plugins/GangTerritories.log` | Plugin log |
| `plugins/GangTerritories/save.json` | Cash, respect, and zone strength |

Loading a saved game rebuilds the zones, map polygons, and badges. Loading an older save that still uses Grove, Ballas, and Vagos leaves the new starting strengths in place.
