# Units: one file per retail object

Each file here is the source of one `config/units.toml` unit, named after it: `game.display` is
`src/units/game/display.c`, `fdat_002.main` is `src/units/fdat_002/main.c` (`kf configure` refuses any other path). A
unit is one object of the retail link, so this tree mirrors the manifest, image by image (`psx`, `open`, `end`, `game`,
`fdat_nnn`), and `config/units.toml` lists them in link order. The code itself lives by program and subsystem under
`src/` ([src/README.md](../README.md)); a unit file only says how that code is cut into objects.

The objects stay exactly as retail linked them because the link places data and chooses code per object. PSYLINK lays
out each object's `.rdata` (its string literals, then its switch tables, in compiler order), `.sdata` and `.data` in
link order; `-G` is set per translation unit (`game.card_payload` is `-G0` between `-G8` neighbours); and ASPSX reaches
`.sdata` `$gp`-relative only when the same file defines it. Regrouping code across objects would move data or change
instructions, so the 55 units keep their names and boundaries, and the subsystem tree is free to group code the way a
reader expects.

## Wrappers

Every unit is a wrapper, and a wrapper holds the object's facts and nothing else:

1. a head comment: the image and object, its range, the evidence that it is one object ("WIP module boundary" where
   only contiguity or a King's Field II file boundary says so), and the code it includes;
2. a module macro, where the headers need one (`GAME_RENDER_MODULE`), and the header list the object compiles with;
3. its range claims, `RODATA()` and `SDATA()` (they cover the whole object, so they are never in a fragment);
4. head data several fragments use (`DATA()`): the menu's `.sdata` and `.sbss` words in `game.menu_root`,
   `action_button_masks` in `game.player_runtime`, three effect words in `game.effect_runtime`;
5. the `#include`s of its code fragments, in link order.

Most wrappers include one fragment (`game.collision` includes `game/collision/collision.c`; `fdat_002.main` includes
`maps/002_quist/map.c`, which includes the `maps/common/` bodies it shares at their retail positions). An object that
spans several subsystems is split, and its wrapper lists every piece: nine GAME objects include 68 fragments between
them, `game.menu_root` eighteen, from `game/menu/menu_root.c` to `game/menu/menu_cd.c`, and `game.display` fifteen, from
`game/model/tmd.c` to `game/ui/transition_image.c`. The head comment names the small functions kept with a neighbour and
the data a later fragment uses from an earlier one, since those only work in this order.

To read an object, start at its wrapper: the comment says what it is, the includes are its functions in address
order, and `kf try --unit <unit>` compiles and compares exactly this file (`kf try --function <name>` finds the unit
for you).
