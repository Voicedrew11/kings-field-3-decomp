# Map overlays

GAME.EXE keeps the code that only one area needs out of the resident program. Each of the 28
areas has a small code module, `FDAT_nnn.BIN`, an entry of the archive `COM\FDAT.T`
(`config/images.toml`). When the player enters an area, GAME.EXE reads the area's module whole
into the FDAT window at `0x801e8308` and calls the area's handlers through the table at the
module's first byte (`FdatHeader`, `include/maps/fdat.h`; `asset_status.handlers` points at its
`+4`). A module calls GAME.EXE's functions and reads its data in place.

Every module is one retail object (`config/units.toml`, unit `fdat_nnn.main`, `bind = "name"`).
As everywhere in `src/`, the object has a thin wrapper, `units/fdat_nnn/main.c` (its comment and
the `RODATA` claim of the handler table and switch tables), and the code lives here:

- `NNN_<area>/map.c`: overlay NNN: its handler prototypes and table, then its functions in link
  order, with the `common/` bodies it shares included at their retail positions.
- `common/`: the bodies several overlays compile from the same source. Each carries the address
  of the first overlay that has it; the other overlays bind it by name.

## Which overlay is which area

`resource_advance_transition` (`game/map/resource_startup.c`) loads an area in steps: FDAT.T
entry `area * 3` (the map), then entry `area * 3 + 2` (the code module, into the FDAT window),
setting `asset_status.current_area` to the requested area, then entry `area * 3 + 1` (the area's
actors and objects), pointing `asset_status.handlers` at the new module's table. So
`FDAT_nnn.BIN` is the module of area `(nnn - 2) / 3`, 0 to 27.

## Which area is which place

KF3 stores its place names as pictures, entries 810 to 851 of `COM\ITEM.T`. The game shows them
when the player uses item 101: `event_scene_command_dispatch` (`game/event/event_scene.c`, case
101), when no actor or object in front takes the use, walks the placed map objects, and for the
first one whose definition's `action` is `0xe2`, whose layer matches the player's and whose
map-cell rectangle (`arg.b.unk38` by `unk39` cells) holds the player
(`player_camera_within_map_region`, `game/map_object/map_object.c`), it shows ITEM.T entry `arg.h.unk3a + 810` (`menu_show_transition_image`, `game/ui/transition_image.c`).
These place regions are ordinary map objects: definitions 0 to 299 come from FDAT.T entry `0x61`
(`resource_initialize_game_assets`), definitions 300 to 331 and the placements from each area's
entry `area * 3 + 1` (`resource_advance_transition`).

Reading every area's place regions gives each area its places. The folder name is the area's
main place (its lowest place picture), lower-cased with underscores, without a leading "The" or
apostrophes, behind the overlay number, so the folders sort like the archive. The names were
read locally from a retail disc; no game text is stored in this repository beyond the folder
names and the place names below.

Two cases stand out:

- Area 21 (`065_unused`) has no place region at all, so the game gives it no name; it looks like
  an unused or test map.
- Areas 25 and 27 (`077_seaths_space`, `083_seaths_space`) show two different pictures with the
  same title, "Seath's Space"; the overlay number keeps the folders apart. Area 27 is entered by
  an event warp: when a movie ends with `cur_evt_state.unk61` set to 1, `movie_update_state`
  (`game/gfx/movie.c`) calls `player_warp_to_destination(12)` (`game/event/event_stream.c`),
  whose start position 12 is in area 27.

| overlay | area | folder | main place | other places in the area |
|---|---:|---|---|---|
| 002 | 0 | `002_quist/` | Quist | Quist Cemetery, Small Shrine of the Elves, The Statue of the Hero |
| 005 | 1 | `005_ralugo/` | Ralugo | |
| 008 | 2 | `008_lake_noel/` | Lake Noel | The House of Gigi |
| 011 | 3 | `011_cave_of_the_dwarf/` | The Cave of the Dwarf | The Cave of the Slime |
| 014 | 4 | `014_ancient_battleground/` | Ancient Battleground | |
| 017 | 5 | `017_forest_of_varde/` | The Forest of Varde | The Palace of King Harvine |
| 020 | 6 | `020_village_of_cason/` | The Village of Cason | |
| 023 | 7 | `023_ruin_of_the_high_elves/` | The Ruin of the High Elves | |
| 026 | 8 | `026_verdite_castle/` | Verdite Castle | The Royal Cemetery |
| 029 | 9 | `029_hill_of_prayer/` | The Hill of Prayer | |
| 032 | 10 | `032_field_of_ice/` | The Field of Ice | |
| 035 | 11 | `035_valley_of_garan/` | The Valley of Garan | |
| 038 | 12 | `038_garrison_barracks/` | The Garrison Barracks | The Commander's Room, Officers' Quarters, Training Chamber, Underground Jail |
| 041 | 13 | `041_cave_of_shudom/` | The Cave of Shudom | |
| 044 | 14 | `044_path_of_poison/` | The Path of Poison | The Temple of Orladin |
| 047 | 15 | `047_path_of_thieves/` | The Path of Thieves | |
| 050 | 16 | `050_maze_temple_of_orladin/` | The Maze Temple of Orladin | Thedek's Room, Shudom's Room, Orladin's Room |
| 053 | 17 | `053_place_of_the_beginning/` | The Place of the Beginning | |
| 056 | 18 | `056_passage_of_death/` | The Passage of Death | |
| 059 | 19 | `059_first_level_of_the_royal_cemetery/` | The First Level of the Royal Cemetery | |
| 062 | 20 | `062_sleeping_quarters_of_guyra/` | Sleeping Quarters of Guyra | |
| 065 | 21 | `065_unused/` | (no place region) | |
| 068 | 22 | `068_basement_of_the_castle/` | The Basement of the Castle | |
| 071 | 23 | `071_ground_floor_of_the_castle/` | The Ground Floor of the Castle | |
| 074 | 24 | `074_second_floor_of_the_castle/` | The Second Floor of the Castle | |
| 077 | 25 | `077_seaths_space/` | Seath's Space | |
| 080 | 26 | `080_palace_of_the_wind/` | The Palace of the Wind | |
| 083 | 27 | `083_seaths_space/` | Seath's Space | |

## common/

| file | what it is | included by |
|---|---|---|
| `area_interact_item_containers.c` | handler slot 0 (`event_world_dispatch_interaction`): the armed object in front of the player of definition kind 9 or `0x15` triggers its linked object or shows its message | 002, 011, 017, 023, 026, 032, 041, 047, 050, 053, 056, 059, 062, 065, 077, 080, 083 (claim: FDAT_002) |
| `light_blend_records.c` | blends two light records by a 4.12 fraction, as GAME.EXE's `light_interpolate_records` does; the module's first function | 014, 020, 029, 080 (claim: FDAT_014) |
| `area_disable_actor_range.c` | sets state 8 in a run of actor records | 047, 053 (claim: FDAT_047) |
| `area_use_item_notify_no_target.c` | handler slot 2: item `0x85` only shows a message | 077, 083 (claim: FDAT_077) |
| `area_actor_target_check_approach_range.c` | handler slot 16 (`actor_score_target_candidate`): script record `0x85` applies only between its two distances | 077, 083 (claim: FDAT_077) |
| `area_update_actor_target_fade_approach.c` | handler slot 17: the current actor's record `0x85`: fade in, approach the player, fade out; the including `map.c` defines `FADE_APPROACH_BLEND_STEP` (1024 in 077, 64 in 083) | 077, 083 (claim: FDAT_077) |
