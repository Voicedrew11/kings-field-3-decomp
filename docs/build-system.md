# Build and progress system

> **Inherited from the King's Field II (`SLPS-00069`) project.** The build
> mechanics apply here. Retail addresses and evidence quoted from that game are
> examples; the King's Field III tools and libraries are in
> [`toolchain.md`](toolchain.md).

`kf build` is the source-to-EXE build: the pinned compiler emits assembly,
ASPSX emits native Psy-Q objects (DMPSX rewrites any GTE macro placeholders),
PSYLINK links those objects with original SDK inputs, and CPE2X writes each
executable. See
[the linking guide](executable-linking.md) for outputs and provenance.
It does not read retail executable bytes, calculate match scores, or update
the README. Tool failures stop the build; reconstruction checks are separate.

At the command level, the build is a compiler, an assembler, and a linker:

```text
source files -> compiler -> assembler -> object files
object files + SDK objects/libraries -> linker -> executable
```

The SDK linker writes an intermediate CPE file; its CPE2X utility wraps that
result in the PlayStation EXE format. The small linker command file lists the
inputs and their order, the executable load origin and entry point, and the
uninitialized sections. PSYLINK chooses individual symbol addresses and applies
relocations. `ADDRESS()` and `DATA()` annotations do not control placement.

Before this change, `kf build` drove the matching graph: compiler output passed
through maspsx and GNU as to ELF, then objdiff compared it with retail-derived
objects. Executable linking was separate. The active build now uses ASPSX's
native objects for PSYLINK; the comparison tools translate that same format to
ELF only because objdiff needs it.

`kf analyze` drives the incremental Ninja graph for inspection. Source
compilation uses the same native SDK path; ELF objects are read-only views
of its LNK outputs. Retail delinking and the progress ledger are comparison
tools and supply no bytes or layout to the executable build.

## Unit manifest and ADDRESS() claims

`config/units.toml` is the only source-enrolment mechanism. A unit has a stable
ID, one of the 32 images of `config/images.toml`, a repo-relative source
(`src/units/<image key>/<unit suffix>.c`, see
[Wrappers and fragments](#wrappers-and-fragments)), and a named complete
profile. It carries no address: every function a source reconstructs claims
its retail address in the source itself,

```c
#include <kf/lib/address.h>

ADDRESS(0x8001499c, 0x38)
void game_shutdown(void)
```

`ADDRESS()` expands to nothing; `scripts/kf/model.py` reads the claims and the
manifest loader binds them (`build/gen/bindings.tsv` records the result). The
binding rules are structural, in the spirit of Gruntz's `RVA()`:

- a normal claim must name an admitted, non-vendored, non-fragmented function
  of the unit's image, spelled exactly as `function_identities.tsv` names it,
  so a labelled function is never called by an address-derived name in source,
  and its size must equal the admitted retail body size, so the claim and the
  census cannot drift apart silently;
- a unit explicitly marked `scope = "vendored"` may claim only provider-owned
  functions. It remains in objdiff as a strict source-verification unit, but
  every function must stay exactly 100% and none enters progress or banking;
- claims ascend by address through the unit's include order (the wrapper's
  own lines, each fragment where the wrapper includes it), and a unit owns
  every admitted function between its first and last claim, so a unit is a
  contiguous run of the linked image (address-order incrementalism);
- units are listed in ascending address order within each image, so the
  manifest itself reads as the recovered link order; and
- an address is claimed by at most one unit.

A unit may also claim its read-only contribution once:

```c
RODATA(0x8001235c, 0x178)
```

A compiled object keeps its switch jump tables and string literals in
`.rodata`, in emission order; the retail linker laid each object's `.rdata`
into the data region in link order, so that range is a contiguous slice of
the image. The delinker carves the claimed bytes into the module object's
`.rodata`, rewrites entries that point into the unit's own code into
`.text`-relative words, and resolves the code's references to `.rodata`
offsets, so objdiff compares tables and literals too. Source literals must
therefore appear in retail order, which the address-ordered functions give
for free; a string that lives inside the range is spelled as the literal the
original used, not as a named extern.

A unit compiled with a small-data profile (`small_data = 8`) may also claim
its anonymous `.sdata` constants once:

```c
SDATA(0x8006d6a4, 0xb)
```

GCC 2.x's MIPS `SELECT_SECTION` sends every constant of at most `-G` bytes
to `.sdata`, so a short literal (or a local `char buf[2] = " "` initializer)
is an `.sdata` member, while the same text initializing a larger array keeps
the array's type and stays in `.rdata`. ASPSX 2.21 reaches `.sdata`/`.sbss`
with one `$gp`-relative instruction (patch 30, `X - sectstart(.sdata)`), so
`-G8` changes both placement and code, as in `PSX.EXE`'s `main`. The
delinker packs the claimed range among the unit's `.sdata` `DATA()` claims in
address order and resolves code references to it as `.sdata` offsets; the
range never becomes a symbol. Small statics (`.lcomm`, rounded to eight
bytes) land in `.sbss` and resolve through that section symbol; declare their
eight-byte request in `data_reservations.tsv`. Exported COMMON requests stay
`.bss` COMMON under ASPSX `-G8`. The GAME evidence is the game `.sdata` run
between the LIBGPU `.data` tail and the first LIBCD `.sdata` export
(0x8006d680-0x8006d714) and the zero-filled small BSS before the SDK `.sbss`.

A unit with several claims is a module: a translation-unit hypothesis whose
target object is the whole run carved as one section. Address proximity alone
does not prove the original file boundary, so module names stay WIP (a class
name, with an address suffix while a class is split by unreconstructed gaps)
and modules merge as gaps are filled.

### DATA() claims

A module owns a global by defining it under a `DATA()` claim; every other unit
declares the same global `extern`:

```c
DATA(0x80057b0c, 0x4)
static u32 frame_pacer_vsync_count = 0;
```

The claim binds the declarator to the `data_identities.tsv` row at that
address: the name and size must match, the storage must be `load` or `bss`, a
datum is claimed by one unit only, and data claims ascend inside a source.
Data need not be contiguous with the unit's code. The bindings file records
data claims with `kind=data`.

The delinker carves claimed `load` data from the retail image into the module
object's `.data` section (claims packed in order, each at the alignment its
retail address implies) and claimed `bss` data as `.bss` sizes, with
`STT_OBJECT` symbols whose binding follows the identity's `scope` (`static`
becomes a local symbol). Relocation candidates sited inside claimed data go
through the shared validator; under the safe policy the raw pointer words of
tables remain withheld (`data:` reasons in `relocations_withheld.tsv`), so a
pointer table compares by bytes only until its rows are reviewed.

On the compiled side, the native assembler preserves initialized storage,
private BSS, and exported COMMON requests as distinct records. The ELF reader
preserves those classes: COMMON remains `SHN_COMMON` with its native requested
extent and has no assigned section offset. An equal request does not establish
its final address; only PSYLINK supplies executable placement.

Native section-relative relocations can also change an objdiff score without
changing resolved instructions. For example, in the SLPS-00017 project
`player_warp_to_floor_entry` scored 99.876540%: ASPSX records `.data + 14` where the earlier ELF
path retained `floor_entry_cells - 2`. The table begins at `.data + 16`, so
the expressions agree. An independent comparison resolves all 81 words,
six calls and thirteen address references identically to retail. This does
not waive the strict 100% banking rule or justify changing the source to
influence the inspector's symbol choice.

Private names and function records come from SDK debug metadata. Claimed C
object sizes are measured with the same target compiler and ASPSX in an
auxiliary sizeof query. That query supplies inspection metadata only: neither
its table nor `DATA()` expectations alter the actual native object. The reader
never appends `.size`, `.type`, or allocation directives to game assembly.

### Wrappers and fragments

A unit's source is the retail object; the code is arranged for readers. Each
unit source under `src/units/` is a wrapper: head comment, module macro and
header list, range claims, head data several fragments use, then
`#include "../../game/cd/cd.c"` lines for its code fragments in link order
([src/units/README.md](../src/units/README.md)). Fragments are ordinary `.c`
files under `src/boot`, `src/frontend`, `src/game` and `src/maps`, with their
own `#include`s of the headers they use (each guarded or macro-only, so after
the wrapper's list they add no tokens), and no include guard of their own. An
area module's `src/maps/NNN_<area>/map.c` is itself a fragment that includes
the `src/maps/common/` bodies it shares at their retail positions.
`kf layout trim-includes` drops a fragment's header lines that Clang finds
unused and whose removal leaves every including unit's tokens unchanged;
`--effective` (also lines that bring declarations) is experimental. cpp
resolves a quoted include relative to the including file, and
`scripts/kf/model.py` follows the same quoted `.c` includes to read claims, so
a function's claim sits above its definition in the fragment.

The manifest loader enforces the shape:

- a unit's source path is `src/units/<image key>/<unit suffix>.c`;
- a file is a unit source or a fragment, never both, and every `src/**/*.c`
  is one of them (an orphan fails `kf configure`);
- a unit includes a fragment once, and an image compiles a fragment in at
  most one of its units (a second copy would define it twice in one program);
  one unit in each of several images may include it, as the 28 FDAT units
  include `src/maps/common/`;
- `RODATA()` and `SDATA()` describe the whole object and are refused in a
  fragment;
- a fragment that one unit includes may claim data with plain `DATA()`, as
  its definitions compile once; a fragment included by units of several
  images owns data only through image-qualified `DATA_AT()`;
- repo-relative unit source and fragment paths stay within ASPSX 2.21's
  94-character file-name limit ([the toolchain page](toolchain.md)).

Moving code between fragments, or regrouping fragments, must leave the
preprocessed token stream of every unit unchanged (line markers aside, which
only reach debug records). `kf layout snapshot --ref HEAD` stores each unit's
normalized tokens under `build/layout/snapshot` and `kf layout verify`
reports the first differing token per unit and where it now comes from; it is
the fast check before the full build and the image hashes. `kf try --function
NAME` finds the unit and fragment that hold NAME (`build/gen/bindings.tsv`)
and compares that function alone; `kf hypotheses` edits disposable copies of
the fragment that holds the function. `kf clangd` writes one
`compile_commands.json` entry per unit source and per fragment, the fragment's
with its unit's flags and an `-include` of the wrapper text that precedes it
(`build/clangd/prefix/`), so an editor sees the context the compiler sees.

The Clang audits (`kf bools`, `kf casts`, `kf literals`, `kf parameters`,
`kf check-types`) and `kf clean` read every fragment through the unit that
includes it, so their counts do not depend on the layout, with one exception:
Clang reports an unused file-scope static (`-Wunused-variable`,
`-Wunused-const-variable`) only in the main file, so the C++20 count of the
warning audit (`scripts/kf/warnings.py`) drops when such a static moves from a
unit source into a fragment. The layout dropped 36 that way without changing a
token: four OPEN.EXE `card` statics, four GAME.EXE memory card words and the
28 FDAT modules' `fdat_header` tables.

## Incremental graph

`kf configure` writes `build/build.ninja`. Each image has `base-IMAGE`,
`target-IMAGE`, `compare-IMAGE`, `verify-IMAGE`, and `all-IMAGE` aliases.
Compilation and delinking keep separate image outputs. Comparison synchronizes
every image into `build/objdiff/objdiff.json` and one native `report.json`;
`--image` scopes verification and status to the selected image. Objdiff names
each unit `<image key>/<unit suffix>` (`game/display`), the same path as its
source under `src/units/`, while inventories, relocations, and progress
identities remain keyed by image.

The graph tracks retail executables, curated TSVs, source files, transitive
repo-local headers and fragments, manifest profiles, analysis scripts, and a
generated toolchain identity. The delink edge also depends on the manifest,
the unit sources and the fragments they include, because module target
objects are carved from their claims. Target objects, reconstruction objects, TSVs, projects,
and empty reports are written only when content changes. Removing a unit
prunes its orphan base object at configure time.

The graph's own inputs (scanned sources and headers, scripts and inventories)
are listed in `build/build.ninja.d`, the generator edge's depfile, so editing
any of them regenerates the graph. Ninja cannot regenerate past a deleted file
that a compile or delink edge still names, so `kf analyze`/`kf match` first
reconfigure whenever a depfile entry no longer exists (or the depfile is
absent, as in graphs written before it).

## Status and banking

The status universe is every contiguous, non-vendored function: currently
1 PSX, 593 GAME, 34 OPEN, 13 END and 437 FDAT functions. Progress is counted per function even
when several functions share a module unit; the objdiff report lists each
function inside its unit. Only manifested units with real base objects enter
objdiff. This keeps an absent reconstruction distinct from a
real 0% comparison and prevents zero-total dummy objects from reporting 100%.

The committed `config/match_baseline.tsv` is keyed by `(image, va)`. Its input
fingerprint includes the unit source, every repo-local file it includes
(fragments and headers), the complete profile, and toolchain identity. An
unchanged fingerprint below its best score is a regression. A changed
fingerprint is reported separately; `--strict` also gates it against the
historical best. A banked identity that disappears from the report is a loss.

Each compiled base object records that fingerprint beside it
(`<object>.inputs`). When a unit's current fingerprint differs, or the report
is older than its objects, `kf status` starts with a `STALE:` line, marks the
image row `STALE`, and warns which units changed: the numbers shown are the
last analysis, not the current sources. `kf check` and `kf bank` treat the
same condition as a failure.

Only `kf bank` mutates the ledger. It refuses stale reports and dirty build
inputs unless `--dirty` is explicit. `kf bank --unit ID` updates only the
selected unit, requires every selected function to be exactly 100%, and
preserves all unrelated baseline rows. Normal builds never update committed
progress automatically.

## Generated README status

The compact status block at the top of `README.md` is derived state, not
hand-written documentation. `scripts/kf/readme.py` renders it from the same
strict-100% snapshot as `kf status` and replaces only the text between
`<!-- match-score:start -->` and `<!-- match-score:end -->`.

`kf check` refreshes the block, and `kf analyze` ends in that check. The check
also requires every vendored source-verification function to remain 100% and
compares every owned `.data`, `.rodata`, and `.bss` contribution against the
retail-delinked object by default. It fails on any byte, exact object-section
extent (including assembler-owned writable/switch-table zero tails materialized
by the delinker),
relocation type/referent, ownership, or comparison-artifact mismatch. `kf bank` also
refreshes it after updating the manual ledger. Concurrent per-image checks
serialize snapshot and replacement through `build/gen/readme.lock`; content is
written atomically and only when it changes. README generation never changes
`config/match_baseline.tsv`.

## Shared sources across images

A body that several images compile is written once, as one fragment. Here
that is the FDAT modules: a body several modules repeat is one fragment in
`src/maps/common/`, which each of those modules' `src/maps/NNN_<area>/map.c`
includes at its retail position, and every FDAT unit binds by name:

```toml
[[unit]]
unit = "fdat_002.main"
image = "FDAT_002.BIN"
source = "src/units/fdat_002/main.c"
profile = "gcc260-o2-g0"
bind = "name"
```

- `bind = "name"` resolves every `ADDRESS()` and `DATA()` claim through the
  unit image's own `function_identities.tsv` / `data_identities.tsv` rows by
  the definition name, so addresses stay image-qualified. The claimed size
  must still equal that image's body size; a size mismatch means the images
  do not share the body and the difference has to be expressed in source.
  A shared fragment spells its claim with the address of the first module
  that has it, and its function carries that one identity name in every
  module's `function_identities.tsv` rows (`area_interact_item_containers`,
  handler slot 0 of 17 modules, claimed at `FDAT_002.BIN`'s address).
- `RODATA()`/`SDATA()` ranges are image-specific: each unit claims its own
  image's ranges in its wrapper, which only that unit compiles, while the
  functions of the fragments it includes resolve through the image's
  identities.
- Without name binding, a shared fragment carries one
  `ADDRESS_AT("IMAGE", va, size)` per image above each definition and owns
  data only through `DATA_AT()` (`include/kf/lib/address.h`); no source here
  needs that today.
- `defines` adds `-DNAME` (or `-DNAME=value`) to the preprocessor run for
  that unit only. Use it for constants that provably differ between the
  images (in SLPS-00017 the mode-1 arena limit was `0xfefff` in `GAME.EXE`
  and `0x112fff` in `OPEN.EXE`), not to fork whole bodies silently.
