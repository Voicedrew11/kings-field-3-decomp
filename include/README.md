# Shared declarations

The reconstructed programs' headers. `include/` is the declaration root: the build, and every tool that parses the
sources (the Clang audits, `kf clangd`, `kf clean`), searches it first, then [`vendor/include/`](../vendor/README.md)
(guarded SDK includes, missing API declarations, case-sensitive shims), then the pinned Runtime Library 3.3 headers
(`PSYQ_INCLUDE`, see [the toolchain page](../docs/toolchain.md)). Code lives in [`src/`](../src/README.md) and
declarations here; no header sits in `src/`.

The tree mirrors `src/`: a header sits under the program and subsystem of the code it declares (`include/game/cd/` for
`src/game/cd/`). Includes are spelled from here with angle brackets: `#include <game/cd/cd.h>`,
`#include <frontend/title/open.h>`.

```
include/
  kf/              support every program shares
    lib/           address.h (ADDRESS/DATA/RODATA claims), types.h, bool.h, enum.h, null.h, offsetof.h,
                   memory_layout.h
    decenv.h       Sony's movie-sample decode environment (the OPEN, END and GAME movie players)
    overlay.h      OPEN.EXE's and END.EXE's double display buffer
  game/            GAME.EXE, the game (the FDAT area modules read these too)
    core/          data.h, funcs.h, memory.h, misc.h
    cd/            cd.h, cd_stream.h
    gfx/           render.h
    map/           scene.h, map_cell_pattern.h
    collision/     collision.h
    math/          math.h
    actor/         actor.h
    map_object/    map_object.h
    effect/        effect.h
    player/        player.h
    menu/          menu.h
    save/          card.h
    sound/         sound.h
  maps/            the FDAT_nnn.BIN area modules: fdat.h
  frontend/
    title/         OPEN.EXE: open.h
    ending/        END.EXE: end.h
```

## What each header declares

"Defined in" names the files under `src/` that define a header's functions and data. *Retail* data has no C definition
yet: GAME.EXE is not linked, and those globals are only named in `config/retail/data_identities.tsv`.

| header | declares | defined in |
|---|---|---|
| `game/core/data.h` | GAME.EXE's globals outside the sound, CD and render headers, mostly the BSS blocks the game loop clears at start-up, and their records: `Actor`, `MapObject`, `Effect`, `MagicRecord`, `EventState`, the player record `cur_avatar_status`, map cells and layers, `FdatHandlers`, conversation records | retail (its 21 globals) |
| `game/core/funcs.h` | GAME.EXE functions that callers in other objects need and no subsystem header declares yet, declared from their call sites (all ten are reconstructed; moving each into its subsystem's header is later work), and two unnamed LIBSND-shaped SDK members | `game/event/event_state.c`, `game/save/card_payload.c`, `game/save/card_screen.c`, `game/player/player_update.c`, `game/map_object/map_object_actions.c`, `game/gfx/movie.c`; the two SDK members have no source |
| `game/core/memory.h` | word and halfword copy/fill helpers and the block arena (`HeapBlock`) | `game/core/memory.c` |
| `game/core/misc.h` | the functions after the Effect records: sound wrappers, the event scripts' pose and stream helpers, conversation records, the movie player; `WarpDestination`, `main_end_flag` | `game/sound/audio_sound_wrappers.c`, `game/event/event_{pose,stream,scene,state}.c`, `game/ui/conversation_record.c`, `game/gfx/movie.c`, `game/gfx/movie_play.c`, `game/core/main.c` |
| `game/cd/cd.h` | the CD and VSync state (`CdState`: frame counters, CD event ids, the ring of 24 requests, the archive table), the request kinds, the CD functions | `game/cd/cd.c`; `stream_work_buffer` retail |
| `game/cd/cd_stream.h` | VRAM image streaming through `CD_REQUEST_IMAGE` requests (was `image.h`) | `game/cd/cd_stream.c` |
| `game/gfx/render.h` | the render work area (`GraphicsRuntime`), packet pools, the scratchpad layouts, model files and animation keys, light records, overlay sprites, the ordering-table link macros, and the render, model, world and HUD functions | `game/world/*.c`, `game/model/*.c`, `game/anim/vertex_anim.c`, `game/gfx/{color_overlay,quad,display,vram_scroll}.c`, `game/ui/{hud,loading_screen,transition_image}.c`, `game/core/pool.c`, `game/menu/menu_list.c`; nine tables retail |
| `game/map/scene.h` | area set-up: the start-up loads, the area load loop, the origin shift | `game/map/resource_startup.c`; two words retail |
| `game/map/map_cell_pattern.h` | the map cell patches doors and objects stamp (`MapCellPattern`) | `game/map/map_cell_pattern_place.c`; the pattern tables retail |
| `game/collision/collision.h` | collision tests against the map world | `game/collision/collision.c` |
| `game/math/math.h` | angle, vector and matrix helpers (4.12 fixed point) | `game/math/matrix_rotation.c` |
| `game/actor/actor.h` | the 200 actor records: placement, target scripts, movement, searches | `game/actor/actor{,_motion,_combat,_behavior,_update}.c`; two words retail |
| `game/map_object/map_object.h` | the 396 map-object records and their `MapObjectDef` table | `game/map_object/map_object.c` |
| `game/effect/effect.h` | the 128 effect records: construction, movement, hits, drawing | `game/effect/effect{,_move,_pool,_spawn,_update}.c`; `effect_zero_direction` in the wrapper `units/game/effect_runtime.c`; the trail table retail |
| `game/player/player.h` | the player state functions over `cur_avatar_status` | `game/player/player_*.c`, `game/event/event_{scene,interact}.c`; `action_button_masks` in the wrapper `units/game/player_runtime.c` |
| `game/menu/menu.h` | the in-game menus: pause screen, pages, lists, windows, text, sprite and shop tables | `game/menu/*.c`, `game/save/card_screen.c`, `game/ui/text.c`, `game/gfx/primitive_buffer.c`, `game/input/input.c`; the menu words in the wrapper `units/game/menu_root.c`; twelve tables retail |
| `game/save/card.h` | memory card saves (`SaveHeader`, `SaveData`) | `game/save/memory_card_events.c` |
| `game/sound/sound.h` | the sound state (`SoundState`: sequence, listener, VAB banks, effect table) and its functions | `game/sound/audio_runtime.c`; the VAB buffers retail |
| `maps/fdat.h` | what the area modules share: `FdatHeader` (the table at a module's first byte), the GAME.EXE headers a module sees, the bodies in `src/maps/common/` | `maps/common/*.c`, each module's `maps/NNN_<area>/map.c` |
| `frontend/title/open.h` | OPEN.EXE's movie indices, display buffers, movie player and memory card checks | `frontend/title/{main,movie,card}.c` |
| `frontend/ending/end.h` | END.EXE's display buffers and movie player | `frontend/ending/{main,movie}.c` |

## Rules

- **Head comments and prototype groups cite the code** they declare: the fragment (`src/game/cd/cd.c`), or the unit's
  wrapper (`src/units/game/player_runtime.c`) when the statement covers a whole object split over several fragments
  (`actor.h`, `effect.h`, `map_object.h`, `menu.h`, `player.h`). `kf layout rewrite-paths` respells moved sources and
  headers in comments, docs and the curated TSV evidence.
- **A fragment lists the headers it uses**, after its head comment; `kf layout trim-includes` drops a line the
  fragment does not use when removing it leaves every including unit's tokens unchanged.
- **Every header is guarded**, so including it again adds no tokens; the split objects' fragments rely on that. Guards
  read `<image>_<file name>_H`: `GAME_` under `game/`, `FDAT_` under `maps/`, `KF_OPEN_` and `KF_END_` under
  `frontend/`, `KF_` under `kf/`.
- **The area modules see GAME.EXE's declarations.** A module calls GAME.EXE's functions and reads its data in place, so
  `maps/fdat.h` includes the `game/` headers. It defines `FDAT_MODULE` first; where a module passes an argument
  differently from GAME.EXE's callers, the `game/` header declares the module's view under `#ifdef FDAT_MODULE`
  (`actor_advance_animation_clamped` in `game/actor/actor.h`).
- **Kept as they are for now:** `game/core/data.h` (1,017 lines), `game/core/funcs.h`, `game/core/misc.h` and
  `game/gfx/render.h` (562 lines) hold declarations of several subsystems. Dissolving them into module headers
  changes which declarations each unit sees, so it is later, semantic work, not part of the layout.
- The tooling treats all of `include/` as headers (the Boolean, cast, literal and parameter audits, `kf check-types`,
  the inventories); none of it depends on the folder names below `include/`.
