# Reconstructed sources

Every `config/units.toml` unit (one retail object) compiles from one unit source. The sources are moving from one
directory per executable to a layout by program and subsystem, one stage at a time; after a move, the unit source is a
thin wrapper in `units/<image key>/<unit suffix>.c` (the object's comment, its range claims, any data or macro that
must stay ahead of its code, and the `#include`s of its code in link order), and the code itself lives in:

- `boot/`: PSX.EXE, the boot program;
- `frontend/title/`: OPEN.EXE (logo, attract movies, title screen); `frontend/ending/`: END.EXE (closing movies);
- `game/<subsystem>/`: GAME.EXE, one folder per subsystem (`core/`, `cd/`, `input/`, `sound/`, `math/`, `map/`,
  `save/`, `collision/`, `world/`, `model/`, `anim/`, `gfx/`, `ui/`, `menu/`, `player/`, `actor/`, `effect/`,
  `map_object/`, `event/`);
- `maps/NNN_<area>/`: the FDAT.T area module (overlay) NNN of each area, `maps/common/`: the bodies several of them
  share ([maps/README.md](maps/README.md)).

An object whose code spans several subsystems is split into fragments, one per subsystem piece, and its wrapper
includes them in order (`units/game/display.c` includes fifteen, from `game/model/tmd.c` to
`game/ui/transition_image.c`); the other objects include one file each, and an area module's `map.c` includes the
`maps/common/` bodies it shares at their retail positions. Every unit has its wrapper.

The declarations live under [`include/`](../include/README.md), folded the same way (`include/game/cd/` declares
`game/cd/`, `include/frontend/title/open.h` OPEN.EXE's shared types).

A `.c` file is a unit source or a fragment one unit source includes, never both, and every `.c` file here is one of
them (`kf configure` checks it). See [the build system](../docs/build-system.md).
