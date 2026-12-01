# Reconstructed sources

Every `config/units.toml` unit (one retail object) compiles from one unit source. The sources are moving from one
directory per executable to a layout by program and subsystem, one stage at a time; after a move, the unit source is a
thin wrapper in `units/<image key>/<unit suffix>.c` (the object's comment, its range claims, any data or macro that
must stay ahead of its code, and the `#include`s of its code in link order), and the code itself lives in:

- `boot/`: PSX.EXE, the boot program;
- `frontend/title/`: OPEN.EXE (logo, attract movies, title screen); `frontend/ending/`: END.EXE (closing movies);
- `game/<subsystem>/`: GAME.EXE, one folder per subsystem (`core/`, `cd/`, `input/`, `sound/`, `math/`, `map/`,
  `save/`, `collision/`, `world/`, `model/`, `anim/`, `gfx/`, `ui/`, `menu/`, `player/`, `actor/`, `effect/`,
  `map_object/`, `event/`).

An object whose code spans several subsystems is split into fragments, one per subsystem piece, and its wrapper
includes them in order (`units/game/display.c` includes fifteen, from `game/model/tmd.c` to
`game/ui/transition_image.c`); the other objects include one file each. Every unit outside FDAT has its wrapper.

Not moved yet: the FDAT area modules `fdat/fdat_NNN.c` with the bodies several of them share in `fdat/shared/*.inc`
(they move to `maps/` next), and the OPEN and END headers `open/open.h` and `end/end.h`.

A `.c` file is a unit source or a fragment one unit source includes, never both, and every `.c` file here is one of
them (`kf configure` checks it). See [the build system](../docs/build-system.md).
