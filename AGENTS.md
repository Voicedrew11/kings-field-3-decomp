## Objective and authority

- Reconstruct the King's Field III (`SLUS-00255`) sources so the pinned PlayStation
  toolchain can emit objects matching the retail programs.
- This repository contains four independent linked programs: `PSX.EXE`, `GAME.EXE`, `OPEN.EXE`, and `END.EXE`
  (the boot loader plus three overlays at 0x80011000), and 28 headerless code modules `FDAT_nnn.BIN` that
  `GAME.EXE` loads from `CD\COM\FDAT.T` at 0x801E8308. Images share load windows, so an address is never an
  identity without its image. `config/images.toml` is the authority.
- The tooling is inherited from the King's Field II (`SLPS-00069`) project;
  the toolchain is this game's own (`docs/toolchain.md`): Sony's GNU C 2.60
  CC1PSX with ASPSX 2.21, PSYLINK 2.27, CPE2X 1.5 and DMPSX 2.03 from the
  Runtime Library 3.3 CD. It rebuilds `PSX.EXE` byte-identically. GAME units
  compile with `cc1psx-260r`, GNU C 2.6.0 rebuilt with FSF's 1994-08-07 reload
  change: a reconstructed revision, not a preserved binary. GAME and
  OPEN link Library 3.4 and END a post-3.3 LIBGPU/LIBSND, none of which is
  preserved, so their links against the 3.3 archives remain a probe; re-prove
  any other inherited fact against this game's retail bytes before relying
  on it.
- The PS-X EXEs retain linked bytes, not symbols or relocation tables.
  Functions, data, labels, relocations, and TU ownership under `config/retail/`
  are curated working models, not recovered ground truth.
- Correct source structure outranks a transient fuzzy score. Types, widths,
  ownership, control flow, constants, calls, GTE operations, and referents must
  not be distorted to protect a metric.
- Exact means objdiff `100%`. `--loose` is display-only and is never a closure
  or banking criterion.
- `gcc260-o2-g8` (`-O2 -G8`) and `gcc260-o2-g0` are proven only for the
  units that match under them (for example `psx.main`, and the FDAT modules
  at `-G0`); for
  every other unit they are probes until that unit matches. GAME units use
  `gcc260r-o2-g8`/`gcc260r-o2-g0`, the same flags with `cc1psx-260r`. Small-data
  use is mixed per TU (95 GAME functions are `$gp`-relative). Plain `char` is
  unsigned under this compiler.

## Environment and evidence discipline

- Work in `nix develop`; use only toolchain programs supplied by the flake.
- Extract and initialize hash-identical retail files with
  `kf extract --disc PATH.cue && kf init --retail-dir retail` before binary queries.
- Select one image explicitly for every semantic query:
  `kf sema --image psx|game|open|end|fdat_nnn ...`.
- Before editing a function, inspect its retail disassembly/CFG, callers,
  callees, strings, data references, relocation evidence, adjacent functions,
  source history, and current match state.
- Use the evidence tiers literally: `proven` is decoded direct control flow,
  `validated` passed conservative delinker checks, and `candidate` remains a
  hypothesis. `--confirmed-only` is a filter, not a promotion mechanism.
- Raw instructions, immediate values, delay slots, and ordered relocation
  targets decide correctness. A percentage alone does not.
- A Ninja no-op is not verification after source/config changes. Rebuild the
  affected unit, then run the full `kf build` before handoff or commit.

## Matching campaign

- Use the project `matcher` skill for reconstruction. Do not introduce separate
  wall-identification or permutation doctrine until real matching produces a
  repeatable residue corpus.
- Choose a related campaign from confirmed calls, shared data, repeated source
  shape, or evidence-backed adjacency. Address proximity alone does not prove a
  TU, but it can define a pilot band whose ownership remains explicitly WIP.
- Record a final verdict for each function in a campaign.
- Reconstruct semantics first: signature and widths, structure fields, call
  set, constants, CFG, return form, data identity, and delay-slot schedule.
- Compare from the first real divergence after every focused build. Triage in
  this order: referent/relocation, call set, CFG, then directly evidenced type
  and instruction-selection differences. If those agree, record an
  unattributed codegen residue; do not name a register/scheduler wall.
- Compiler-wall taxonomy is a TODO: first match a representative function
  batch, catalogue recurring residues, prove the exact GCC/profile, then read
  the corresponding MIPS optimizer/backend and validate mechanisms with
  controlled probes. MSVC internals and levers do not transfer.
- Mechanisms already proven this way, with their source forms, are in
  `docs/compiler-notes.md`; check it before recording a residue, and add new
  ones there rather than in per-campaign notes.
- Treat a lower intermediate score as an experiment, not automatic
  falsification, when an independently evidenced source fact moved code toward
  retail. The final kept source must be humane and must not regress a banked
  function.
- Code lives by program and subsystem in ordinary `.c` fragments:
  `src/boot/` (PSX), `src/frontend/title/` (OPEN), `src/frontend/ending/`
  (END), `src/game/<subsystem>/` (GAME) and `src/maps/{common,NNN_<area>}/`
  (the FDAT modules). Headers mirror it under
  `include/{game,maps,frontend}/`, with `include/kf/` for what every program
  shares. Each `config/units.toml` unit (one retail object) is
  `src/units/<image key>/<unit suffix>.c`: a wrapper with the object's head
  comment, headers, range claims, any data or macro several fragments need
  first, and the `#include`s of its fragments in link order
  (`src/units/README.md`).
- A function is claimed where its body is: `ADDRESS(0xVA, body_size)` (see
  `include/kf/lib/address.h`) above its definition in the fragment, spelling
  labelled functions and data by their curated identities. Claims ascend
  through the unit's include order, and a unit owns the whole contiguous run
  between its first and last claim. A new function goes into the fragment
  that holds its address neighbours, at its address position. Module
  boundaries stay WIP because contiguity alone does not prove the original
  file boundary; the wrapper comment cites the evidence that makes the
  object one translation unit.
- Range claims (`RODATA()`, `SDATA()`) cover a whole object and live only in
  its wrapper. A fragment one unit includes may define data under plain
  `DATA()`; a fragment the units of several images include is shared
  verbatim and owns data only through image-qualified `DATA_AT()`
  (functions: one `ADDRESS_AT()` per image, or plain claims bound by name,
  as the FDAT units compile `src/maps/common/`).
- Name a fragment for what it holds, by behaviour (`game/cd/cd_stream.c`,
  `game/menu/shop.c`), never by address; an area module's code is
  `maps/NNN_<area>/map.c`. Repo-relative paths stay within ASPSX 2.21's
  94-character file-name limit (`docs/toolchain.md`).
- A file is a unit source or a fragment, never both; every `src/**/*.c` is
  listed or included (no orphans); a unit includes a fragment once, and an
  image compiles a fragment in at most one unit. `kf configure` enforces all
  three, plus the wrapper path and the file-name limit.
- Keep a fragment's header list to what it uses: `kf layout trim-includes`
  drops unused lines that add no token (`--effective`, which also drops
  token-bearing ones, is experimental). A macro lives with its only user; a
  static stays in the fragment that defines it (a global would become
  COMMON and move).
- Moving code between fragments or wrappers must not change one token:
  `kf layout snapshot --ref HEAD` before and `kf layout verify` after is the
  fast check, then the full build and image hashes. `kf try --function NAME`
  compiles the unit that holds NAME and compares that function alone;
  `kf clangd` gives every fragment its unit's compile context for editors.
- `config/units.toml` lists units in linked (ascending address) order per
  image and carries no addresses; a function's address lives only in its
  claim.
- A unit's switch tables and string literals are its `RODATA(va, size)`
  claim (one per unit, in the wrapper): jump-table pointer rows and literal
  strings inside that range are not separate identities, and the source
  spells the literals the original used.
- A global lives in the module that owns it, defined under
  `DATA(0xVA, size)` with its curated identity name; every other unit declares
  it `extern`. Load-image data is explicitly initialized in source, and data
  claims ascend inside a source like function claims.

## Game code versus vendored code

- Do not reconstruct Sony/Psy-Q, GNU runtime, or other vendored library bodies
  as game progress. Identify them in `functions_vendored.tsv` with reproducible
  archive/header/signature evidence and exclude them from the denominator.
- Dense COP2/GTE wrapper families, libc-shaped routines, SDK callbacks, and
  startup glue are library candidates even when the current FID census missed
  them. Check the supplied Psy-Q archives and headers before writing source.
- Game functions are reconstructed as C unless retail/source evidence proves a
  hand-written assembly owner. Never use assembly merely to bank instruction
  bytes.
- SDK macros or inline GTE forms may legitimately emit raw COP2 instructions;
  prove the header/macro identity and version rather than hand-transcribing
  `.word` instructions into game source. The SDK's `INLINE.H`/`GTEMAC.H`
  macros emit placeholder words that the build's DMPSX step rewrites.

## MIPS-I and PlayStation rules

- Every branch, jump, call, and return owns the following instruction as a
  delay slot. The instruction after `jr $ra` is part of the function.
- A GPR load has a one-instruction load delay on the R3000A. Preserve the
  source dependency/scheduling facts that explain intervening instructions.
- `j` and `jal` encode absolute targets within the current 256 MiB region.
  Internal jumps can still require `R_MIPS_26` in a relocatable object.
- `lui` plus a signed low instruction uses carry-adjusted HI16/LO16 semantics;
  `lui` plus `ori` is not interchangeable. Audit the exact low opcode and
  target addend.
- `jalr` and non-return `jr` are unresolved indirect control flow until a table
  or value chain is proved. Do not invent a callee from proximity. The
  known-reference closure gate exempts indirect sites inside vendored Sony
  (Psy-Q) functions by project decision, listing each as a
  `vendored-indirect` witness row; game-code sites still need a proof.
- Signedness and width are first-class codegen facts. Propagate `char`, `u8`,
  `s16`, `u16`, `int`, and pointer types through callers and callees; `lb/lbu`,
  `lh/lhu`, extension instructions, comparisons, and stack argument slots are
  direct evidence.
- O32 passes the first four arguments in `$a0`-`$a3`, later arguments on the
  caller stack, and integer results in `$v0`/`$v1`. Do not infer a signature
  only from one body; inspect its call sites.
- Stack frames, saved `$ra`, and saved `$sN` registers are useful but not
  universal function markers. Leaf functions, tail calls, callbacks, and SDK
  assembly can omit conventional prologues.

## Source modeling

- Recover a literal's meaning and origin, not merely a name for its value.
  For an address-like literal, identify the image, referenced object or memory
  boundary, all consumers, owning module or SDK component, and the definition
  or build mechanism that would maintain it. Distinguish fixed hardware and
  memory-policy constants from object addresses, linker symbols, generated
  constants, and derived expressions. Linked bytes and a 100% match alone do
  not prove how the original source spelled or obtained the value; preserve
  that uncertainty and never compensate by placing individual globals in the
  build system.
- Prefer fixed-width project types at binary boundaries and use typed structs
  once a complete-object extent/field family is supported. Add static layout
  checks for proven sizes and offsets.
- Temporary byte-array views may be used only while ownership is genuinely
  unknown; do not let raw offset arithmetic become the final model for a known
  object.
- Give semantic names only when evidence supports them. Address-derived names
  remain acceptable WIP identities in the inventories and first-pass source;
  do not replace them with invented lore.
- Do not create overlapping globals for interior addresses. Refine the owning
  datum/table/structure instead.
- Preserve authentic library/API types at SDK boundaries. Do not hand-roll an
  incompatible replacement merely because its size matches.
- Keep declarations shared when several functions operate on one object
  family. Do not create incompatible per-file structure views to improve one
  function.
- Fake locals (extra temporaries introduced to steer allocation or
  scheduling) and dead or repeated statements are accepted matching devices
  once semantics agree; original code produced them through macros and
  ordinary mistakes. Never add volatile carriers, artificial padding,
  forced calls, or inline assembly solely to steer code generation.

## Relocations, data, and generated inventories

- `config/retail/{functions,data,relocs}.tsv` are manually curated WIP inputs.
  Seed/audit outputs under `build/` are proposals, never automatic truth.
- Source-level function names/signatures and global/static identities live in
  `function_identities.tsv` and `data_identities.tsv`; the delinker names
  target symbols from them, so a source must use the identity spelling.
  Preserve address-derived unresolved names until asm, xrefs, calls, strings,
  or headers support a semantic replacement; methods use `owner_action`.
- Run `kf inventory propose` for MIPS/xref dossiers and `kf inventory ghidra`
  for decompiler candidates. Neither generated report may overwrite a curated
  identity TSV.
- The safe delinker and semantic navigator share validation rules in
  `scripts/kf/relocations.py`. If retail evidence disproves the contract, fix
  the shared rule and add an integration control.
- Candidate relocation absence can prevent an otherwise correct source object
  from reaching exact. Diagnose and curate the relocation/data owner; do not
  remove the real source reference to accommodate an incomplete target object.
- BSS, overlay RAM, pointer tables, and GP-relative data require explicit
  ownership work. Do not infer initialized storage from aggregate objdiff data.
- A check that cannot run is skipped only by a recorded, reasoned row in
  `config/check_exemptions.tsv` (today only `common-placement`: COMMON whose
  address depends on unpreserved SDK objects). Reports print it as EXEMPT;
  never fake an address or drop a claim to pass a gate.
- Generated build products, reports, and local retail paths are not committed.

## Verification and change discipline

- Preserve user and concurrent changes. Stage only the current campaign.
- Keep source comments operational: ABI constraints, delay-slot-sensitive
  behavior, unresolved identity markers, and concise safety explanations. Do
  not keep score diaries or reconstruction history in C files.
- Keep reusable compiler/MIPS evidence concise in existing technical
  documentation or curated inventories; avoid per-campaign Markdown diaries.
- Before commit: inspect raw constants and referents, run focused matches,
  `ruff check scripts tests`, the repository tests, `git diff --check`, and a
  full `kf build`. Run `nix flake check -L` for tooling/flake changes.
- Bank only verified 100% results with `kf bank`; never bank generated or
  unrelated dirty inputs.
- Prefer focused commits such as `match: reconstruct GAME math leaf family` or
  `tools: classify MIPS relocation walls`.
