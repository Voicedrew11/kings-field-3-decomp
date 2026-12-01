# King's Field III

Binary-matching decompilation of King's Field III for the PlayStation, North American
release `SLUS-00255`.

Original project contributions are dedicated to the public domain under
[CC0 1.0 Universal](LICENSE), to the extent of the contributors' rights.
This does not grant rights to FromSoftware's game or Sony/Psy-Q material.
No game data is included: supply your own disc image. The Nix environment
downloads Sony's GNU C 2.60 compiler and Runtime Library 3.3 SDK separately;
see [the toolchain documentation](docs/toolchain.md).

This is the game sold in North America as *King's Field II*; the Japanese
original is *King's Field III* (`SLPS-00377`). The disc carries four linked
programs and 28 code modules, 32 images in all. `PSX.EXE` (the boot file
`SLUS_002.55`) is a program sequencer: its table names, by index,
`OPEN.EXE`, `GAME.EXE` and `END.EXE`, which share one load window at
`0x80011000`. It runs index 0 (`OPEN.EXE`) first, then after each program
returns it loads the index that program left in the byte at `0x800102F0`.

| Image | Source | Load address | Load size | Game functions |
| :---- | :----- | -----------: | --------: | -------------: |
| `PSX.EXE` | `SLUS_002.55` | `0x80010000` | `0x800` | 1 |
| `GAME.EXE` | `GAME.EXE` | `0x80011000` | `0x8b800` | 593 |
| `OPEN.EXE` | `OPEN.EXE` | `0x80011000` | `0x2f800` | 34 |
| `END.EXE` | `END.EXE` | `0x80011000` | `0x26800` | 13 |
| `FDAT_nnn.BIN` (28) | `CD\COM\FDAT.T` entry *nnn* | `0x801E8308` | `0x800`–`0x1000` | 437 |

`GAME.EXE` loads one headerless code module at a time from `CD\COM\FDAT.T`
(entries 2, 5, ..., 83: the third member of each area's triplet; the other
entries are data) at `0x801E8308`. The modules share `GAME.EXE`'s address
space and call straight into its code; each starts with an id word and 32
handler pointers that `GAME.EXE` calls through. Their image keys stay
archive entries (`--image fdat_005`); entry *nnn* is the module of area
(*nnn* - 2) / 3, and its source folder carries that area's name
([src/maps/README.md](src/maps/README.md)). The game function counts exclude the 1,383 Psy-Q library functions
(plus the four startup entries), which `functions_vendored.tsv` identifies
against the Runtime Library 3.3 archives where it can (see
[the inventory](docs/function-and-data-inventory.md#current-census)).

## Getting started

```sh
nix develop
kf extract --disc /path/to/KingsField3.cue   # checks the disc hash, writes retail/
kf init --retail-dir retail
kf build
kf status
```

`config/images.toml` records the disc, executable, archive and module
hashes. `kf extract` refuses any other dump; it copies the programs and
`FDAT.T` and slices the modules out of it (`kf init` re-derives missing
module files from `retail/FDAT.T`).

The tooling and matching workflow come from the King's Field II
(`SLPS-00069`) project, which builds on the King's Field (`SLPS-00017`)
project. The toolchain is this game's own: Sony's GNU C 2.60 `CC1PSX` with
ASPSX 2.21, PSYLINK 2.27 and CPE2X 1.5 from the Runtime Library 3.3 CD
rebuilds `PSX.EXE` byte-identically, and its one game function (`main`) is
matched and banked. GAME and OPEN were linked against Library 3.4 and END
against a slightly newer 3.3, which no public archive preserves, so their
link layouts and libraries remain hypotheses. See [AGENTS.md](AGENTS.md)
for the reconstruction rules.

## Layout

```
config/          images.toml (hashes, layouts), units.toml (the 55 retail objects in
                 link order), match_baseline.tsv; retail/ holds the curated function,
                 data, identity and relocation inventories
src/             the reconstructed C, by program and subsystem (src/README.md)
  boot/          PSX.EXE, the program sequencer
  frontend/      OPEN.EXE title/, END.EXE ending/
  game/          GAME.EXE, the game, a folder per subsystem:
                   core/ cd/ input/ sound/ math/ map/ save/ collision/ world/
                   model/ anim/ gfx/ ui/ menu/ player/ actor/ effect/
                   map_object/ event/
  maps/          the FDAT area modules, NNN_<area>/ each, common/ for the code
                 they share (src/maps/README.md)
  units/         one file per retail object, <image key>/<unit>.c: a wrapper with
                 the object's claims that includes its code in link order
                 (src/units/README.md)
include/         headers, mirroring src/: kf/ (claims, types, shared support),
                 game/<subsystem>/, maps/, frontend/ (include/README.md)
vendor/include/  SDK wrappers and declaration shims for Runtime Library 3.3
docs/            toolchain, build, linking, matching and inventory guides
scripts/         kf (the build, analysis and matching CLI) and psxbuild (native SDK
                 chain); tests/ covers both
nix/  tools/  patches/   toolchain derivations, GCC trace hooks, tool patches
retail/  build/  generated or local, gitignored
```

The folder guides: [src/](src/README.md), [src/units/](src/units/README.md)
(what a wrapper is, and why the retail objects keep their own files),
[src/maps/](src/maps/README.md) (which module is which area) and
[include/](include/README.md).

<!-- match-score:start -->
## Match status

_Auto-generated by `kf check` (the final `kf analyze` edge) and `kf bank`; do not hand-edit._

**Overall: 1,075 / 1,078 functions exact (99.72%) &middot; 98.50% exact-code coverage &middot; 99.98% fuzzy.**

| Image | Functions exact | Started | Fuzzy (overall) |
| :---- | --------------: | ------: | --------------: |
| `PSX.EXE` | 1 / 1 (100.00%) | 1 | 100.00% |
| `GAME.EXE` | 590 / 593 (99.49%) | 593 | 99.98% |
| `OPEN.EXE` | 34 / 34 (100.00%) | 34 | 100.00% |
| `END.EXE` | 13 / 13 (100.00%) | 13 | 100.00% |
| `FDAT_002.BIN` | 16 / 16 (100.00%) | 16 | 100.00% |
| `FDAT_005.BIN` | 19 / 19 (100.00%) | 19 | 100.00% |
| `FDAT_008.BIN` | 16 / 16 (100.00%) | 16 | 100.00% |
| `FDAT_011.BIN` | 17 / 17 (100.00%) | 17 | 100.00% |
| `FDAT_014.BIN` | 18 / 18 (100.00%) | 18 | 100.00% |
| `FDAT_017.BIN` | 14 / 14 (100.00%) | 14 | 100.00% |
| `FDAT_020.BIN` | 16 / 16 (100.00%) | 16 | 100.00% |
| `FDAT_023.BIN` | 22 / 22 (100.00%) | 22 | 100.00% |
| `FDAT_026.BIN` | 14 / 14 (100.00%) | 14 | 100.00% |
| `FDAT_029.BIN` | 15 / 15 (100.00%) | 15 | 100.00% |
| `FDAT_032.BIN` | 14 / 14 (100.00%) | 14 | 100.00% |
| `FDAT_035.BIN` | 14 / 14 (100.00%) | 14 | 100.00% |
| `FDAT_038.BIN` | 14 / 14 (100.00%) | 14 | 100.00% |
| `FDAT_041.BIN` | 16 / 16 (100.00%) | 16 | 100.00% |
| `FDAT_044.BIN` | 14 / 14 (100.00%) | 14 | 100.00% |
| `FDAT_047.BIN` | 16 / 16 (100.00%) | 16 | 100.00% |
| `FDAT_050.BIN` | 14 / 14 (100.00%) | 14 | 100.00% |
| `FDAT_053.BIN` | 18 / 18 (100.00%) | 18 | 100.00% |
| `FDAT_056.BIN` | 14 / 14 (100.00%) | 14 | 100.00% |
| `FDAT_059.BIN` | 14 / 14 (100.00%) | 14 | 100.00% |
| `FDAT_062.BIN` | 16 / 16 (100.00%) | 16 | 100.00% |
| `FDAT_065.BIN` | 14 / 14 (100.00%) | 14 | 100.00% |
| `FDAT_068.BIN` | 14 / 14 (100.00%) | 14 | 100.00% |
| `FDAT_071.BIN` | 14 / 14 (100.00%) | 14 | 100.00% |
| `FDAT_074.BIN` | 16 / 16 (100.00%) | 16 | 100.00% |
| `FDAT_077.BIN` | 14 / 14 (100.00%) | 14 | 100.00% |
| `FDAT_080.BIN` | 18 / 18 (100.00%) | 18 | 100.00% |
| `FDAT_083.BIN` | 16 / 16 (100.00%) | 16 | 100.00% |
| **Total** | **1,075 / 1,078 (99.72%)** | **1,078** | **99.98%** |

_Exact requires 100%. The denominator excludes identified Sony/Psy-Q library functions._
<!-- match-score:end -->

<!-- executable-score:start -->
## Source-to-EXE status

_Derived from ignored outputs made by the native Psy-Q executable chain. `kf build` rebuilds them; `kf link --compare-only` refreshes only this comparison._

**Overall (3/4 images): 78.13% island-aligned byte similarity &middot; 71.89% nonzero-byte similarity.**

| Image | Same-offset file bytes | Island-aligned load bytes | Nonzero load bytes | Data modules exact |
| :---- | --------------------: | -----------------------: | -----------------: | -----------------: |
| `PSX.EXE` | 100.00% | 100.00% | 100.00% | 1 / 1 |
| `GAME.EXE` | — | — | — | 12 / 14 |
| `OPEN.EXE` | 22.12% | 77.97% | 72.08% | 2 / 3 |
| `END.EXE` | 23.03% | 78.04% | 71.56% | 1 / 2 |

The three byte columns show similarity, not differences. Island scores allow moved regions and
small internal edits; unmatched bytes lower the score and no addresses are masked.
They exclude EXE headers and include sector padding. These describe the current source-to-EXE
outputs, but similarity is not exactness, historical tool attribution, or runtime equivalence.
Data modules exact counts complete source data-owner passes / compared owners from `kf verify data`,
including bytes, relocations, BSS layout and retail placement. Separate config-owned SDK contributions
are excluded. These strict object checks are independent of the generated executable scores.
Missing or stale outputs show —. See [the linking guide](docs/executable-linking.md)
for the algorithm, scope and per-image interactive reports.
<!-- executable-score:end -->
