# Map probe results

Notes from the in-game zone draw tests on GTA VI 1.0.2.1. The probe grid sits in the northwest of the pause map, origin about `(-6400, 6700)`. Cell numbers are the badges shown on the map.

Use `_BLIP_ADD_FOR_VOLUME` with the flag **off**. Flag on made the same volumes look bad.

## What works

- Volume fills with `blip_style_area` and flag off: box, cylinder, sphere, and a two-box aggregate.
- `BLIP_STYLE_WANTED_RADIUS` on a volume has a special police look.
- Area volume plus a white colour override looked interesting on the first grid.
- Activity radius circle looks good. Activity is blue.
- Area volume, then `_BLIP_ADD_STYLE` with `blip_style_activity`, looks good.
- Green comes from `blip_style_companion`. Companion is teal `0x22E5D4`, which reads as green on the map.
- Companion works as a radius, and also on volume shapes when that style is the blip style or is added onto the blip.

## What does not work

- `_BLIP_ADD_FOR_VOLUME` with the flag on.
- Most colour overrides. They do not paint a new fill colour. Most cells stay uncoloured, or lose the fill.
- VISE custom styles that only change frame or sprite colour. Those made marker dots before, and did not recolour the zone fill.
- Multiple circles used as a fake polygon.
- Outline icons used as a fake polygon.
- `blip_style_debug_green` did not produce the green cells in the green hunt.

## Round 1: method grid

User verdicts:

| Cell | Method | Result |
|---|---|---|
| 1 | Box volume, `blip_style_area`, flag off | Good. Need to see close to approve. |
| 2 | Box volume, `blip_style_area`, flag on | Bad |
| 6 | Box volume, `BLIP_STYLE_WANTED_RADIUS` | Special look |
| 9 | Cylinder volume, `blip_style_area`, flag off | Good. Mentioned later. |
| 10 | Sphere volume, `blip_style_area`, flag off | Good. Mentioned later. |
| 11 | Two-box aggregate, `blip_style_area`, flag off | Good. Need to see close to approve. |
| 12 | Box volume, `blip_style_companion` | Bad |
| 20 | Box volume, `blip_style_loot_objective` | Bad |
| 25 | Area volume plus white override `COLOR_WHITE` | Interesting. Need to see close to approve. |
| 30 | Companion radius circle | Bad |
| 31 | Activity radius circle | Good. Mentioned later. |
| 32 | Objective radius circle | Bad |
| 33 | Three overlapping friendly circles | Bad |
| 34 | Eight outline icons | Bad |
| 35 | Area volume, then `_BLIP_SET_STYLE` companion | Bad |
| 36 | Area volume, then `_BLIP_ADD_STYLE` activity | Good. Mentioned later. |
| 39 | Aggregate volume, `blip_style_area`, flag on | Bad |

Other round 1 cells were not worth more time.

Round 1 methods that were not called out:

| Cell | Method |
|---|---|
| 3 | Box volume, `BLIP_STYLE_AREA_BOUNDS` |
| 4 | Box volume, `BLIP_STYLE_AREA_BOUNDS_OVERLAY` |
| 5 | Box volume, `blip_style_radius` |
| 7 | Box volume, `BLIP_STYLE_MISSION_RADIUS` |
| 8 | Rotated box, `blip_style_area` |
| 13 | Box volume, `blip_style_activity` |
| 14 | Box volume, `blip_style_friendly` |
| 15 | Box volume, `blip_style_objective` |
| 16 | Box volume, `blip_style_objective_minor` |
| 17 | Box volume, `blip_style_mission` |
| 18 | Box volume, `blip_style_store` |
| 19 | Box volume, `blip_style_safehouse` |
| 21 | Area volume plus `COLOR_RED` |
| 22 | Area volume plus `COLOR_GREEN` |
| 23 | Area volume plus `COLOR_BLUE` |
| 24 | Area volume plus `COLOR_YELLOW` |
| 26 | Area bounds plus `COLOR_RED` |
| 27 | VISE area style, green |
| 28 | VISE area style, blue |
| 29 | VISE bounds style, red |
| 37 | Aggregate plus `COLOR_GREEN` |
| 38 | `MAP::_BLIP_ADD_FOR_MAP_AREA_AT_COORDS` |
| 40 | VISE companion style, green, on a box |

Overlap copies were added for the first good cells: 41 overlaps 1, 42 overlaps 11, 43 overlaps 6, 44 overlaps 25, 45 overlaps 9, 46 overlaps 10. No overlap verdict was given.

## Round 2: colour grid

The user saw blue, pink, and police. All the other cells had no colour.

- Blue is `blip_style_activity`.
- Pink is the default `blip_style_area` fill.
- Police is `BLIP_STYLE_WANTED_RADIUS`.
- Colour overrides and extra styles did not create a new fill colour.

Round 2 cells:

| Cell | Method |
|---|---|
| 1 | Box + area |
| 2 | Cylinder + area |
| 3 | Sphere + area |
| 4 | Aggregate + area |
| 5 | Box + wanted radius |
| 6 | Box + area + white |
| 7 | Activity radius circle |
| 8 | Box + area, then add activity style |
| 9-18 | Box + area with red, green, blue, yellow, black, grey, pink, orange, purple, gold |
| 19-22 | Aggregate + area with white, red, green, blue |
| 23-24 | Cylinder + area with white, green |
| 25-26 | Sphere + area with white, blue |
| 27-30 | Wanted radius with white, red, green, yellow |
| 31-32 | Box + area + activity style, with white and green |
| 33-34 | Aggregate and cylinder + area, then add activity style |
| 35-38 | Activity radius circle with white, red, green, blue |
| 39 | Box + area + pure white |
| 40 | Aggregate + area + white, then add activity style |

## Round 3: green hunt

User verdict: cells **6, 12, 15, 18, 20, 32, 33, 34, 36** are all green.

| Cell | Method | Result |
|---|---|---|
| 6 | Companion radius | Green |
| 12 | Area box, then `_BLIP_ADD_STYLE` companion | Green |
| 15 | Companion radius plus `COLOR_GREEN` | Green |
| 18 | Companion box plus `COLOR_GREEN` | Green |
| 20 | VISE style, parent `blip_style_companion`, on a box | Green |
| 32 | Debug-green radius, then `_BLIP_ADD_STYLE` companion | Green |
| 33 | Companion on an aggregate volume | Green |
| 34 | Companion on a cylinder volume | Green |
| 36 | Companion radius plus `COLOR_WHITE` | Green |

Every reported green cell uses `blip_style_companion`. The green override is not the source of the colour. Cell 36 stayed green with a white override.

Round 3 cells not reported as green:

| Cell | Method |
|---|---|
| 1 | Debug green radius |
| 2 | Debug green box |
| 3 | Debug green cylinder |
| 4 | Debug green sphere |
| 5 | Debug green aggregate |
| 7 | Companion box |
| 8 | Friendly radius |
| 9 | Area box, then add debug green |
| 10 | Area box, then set debug green |
| 11 | Area aggregate, then add debug green |
| 13 | Debug green box plus `COLOR_GREEN` |
| 14 | Debug green radius plus `COLOR_GREEN` |
| 16 | Area box plus `COLOR_GREEN` |
| 17 | Area aggregate plus `COLOR_GREEN` |
| 19 | VISE style, parent debug green, on a box |
| 21 | VISE style, parent area, green, on a box |
| 22 | Friendly radius |
| 23 | Debug red radius |
| 24 | Debug blue radius |
| 25 | Debug yellow radius |
| 26 | Debug green cylinder |
| 27 | Debug green sphere |
| 28 | Debug green aggregate |
| 29 | Area box, then set companion |
| 30 | Wanted box, then add debug green |
| 31 | Debug green box, then add area |
| 35 | Debug green box plus white |
| 37 | Area box, add debug green, plus `COLOR_GREEN` |
| 38 | Debug green box, then add companion |
| 39 | Activity radius |
| 40 | Area box |

## Current reading

The map can draw the real zone shape with a volume blip and flag off. The fill colour comes from the blip style:

- `blip_style_area`: pink
- `blip_style_activity`: blue
- `blip_style_companion`: teal / green
- `BLIP_STYLE_WANTED_RADIUS`: police look

A usable green zone is a volume blip with flag off and `blip_style_companion`, or an area blip with companion added afterward.

## Live polygon dots

After the live zones were switched to polygons, the user reported that green zones show no extra dot, while the other zones show a dot at the gang icon. A zone made of two nearby boxes still shows only one dot, at that icon.

That matches one volume blip per zone, not one marker per box. `blip_style_area` uses the default icon `blip_code_level` (`0x448CEB1C`). `blip_style_companion` uses `blip_objective`. The live draw now replaces the non-companion volume icon with `blip_null` and keeps the separate gang badge.

After that hide, the user no longer saw the dots, but still saw the guiding arrows that normally accompany those blips when the zone is out of the view direction. `BLIP_STYLE_AREA`, `BLIP_STYLE_COMPANION`, `BLIP_STYLE_WANTED_RADIUS`, and the badge parent `BLIP_STYLE_SAFEHOUSE` are all range Always. The live draw now adds `blip_modifier_short_range` to the zone fill blip and the gang badge.
