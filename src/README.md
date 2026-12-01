# Reconstructed sources

Every `config/units.toml` unit (one retail object) compiles from one unit source. The sources are moving from one
directory per executable to a layout by program and subsystem, one stage at a time; after a move, the unit source is a
thin wrapper in `units/<image key>/<unit suffix>.c` (the object's comment, its range claims and an `#include` of its
code), and the code itself lives in:

- `boot/`: PSX.EXE, the boot program;
- `frontend/title/`: OPEN.EXE (logo, attract movies, title screen); `frontend/ending/`: END.EXE (closing movies);
- `game/<subsystem>/`: GAME.EXE, one folder per subsystem (`core/`, `sound/`, `math/`, `map/`, `save/`,
  `collision/`, `ui/`, `gfx/` so far).

Not moved yet: the nine GAME objects still in `game/*.c` (each is its own unit source until it is split into
subsystem fragments), the FDAT area modules `fdat/fdat_NNN.c` with the bodies several of them share in
`fdat/shared/*.inc`, and the OPEN and END headers `open/open.h` and `end/end.h`.

A `.c` file is a unit source or a fragment one unit source includes, never both, and every `.c` file here is one of
them (`kf configure` checks it). See [the build system](../docs/build-system.md).
