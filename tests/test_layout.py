from __future__ import annotations

import re
import shutil
import tempfile
import unittest
from pathlib import Path
from unittest import mock

from scripts.kf import layout
from scripts.kf.layout import (
    UnitSpec,
    apply,
    definition_end,
    extract_range_claims,
    fragment_include,
    header_is_safe,
    header_key,
    normalize,
    parse_fragment,
    read_units_map,
    rewrite_paths,
    set_unit_source,
    snapshot,
    source_image,
    verify,
)

INCLUDE_RE = re.compile(r'^\s*#\s*include\s+([<"])([^>"]+)[>"]')
# address.h's claim macros expand to nothing.
CLAIM_MACRO_RE = re.compile(r"^\s*(ADDRESS|ADDRESS_AT|DATA|DATA_AT|RODATA|SDATA)\(")


def fake_preprocess(root: Path, unit: UnitSpec) -> str:
    """A cpp stand-in: inlines includes once per header, keeps markers.

    Repo headers in these fixtures are all guarded, so a header's second
    inclusion adds nothing, exactly like cpp with the guard. Comments and
    other directives vanish as in cpp output; macros stay unexpanded, which
    is enough to compare two layouts of the same text.
    """
    seen: set[Path] = set()

    def expand(path: Path) -> list[str]:
        out = [f'# 1 "{path.relative_to(root).as_posix()}"']
        text = re.sub(r"/\*.*?\*/", lambda match: "\n" * match.group().count("\n"),
                      path.read_text(), flags=re.S)
        for number, line in enumerate(text.splitlines(), 1):
            match = INCLUDE_RE.match(line)
            if match is None:
                out.append("" if line.lstrip().startswith("#") or CLAIM_MACRO_RE.match(line)
                           else line)
                continue
            beside = path.parent / match.group(2)
            target = (beside if match.group(1) == '"' and beside.is_file()
                      else root / "include" / match.group(2)).resolve()
            if target.suffix == ".h" and target in seen:
                out.append("")
                continue
            seen.add(target)
            out.extend(expand(target))
            out.append(f'# {number + 1} "{path.relative_to(root).as_posix()}" 2')
        return out

    return "\n".join(expand(root / unit.source)) + "\n"


UNITS_TOML = """\
[profiles.p]
language = "c"
compiler = "gcc260r-native"
optimization = "O2"
small_data = 8
aspsx_version = "2.21"
cc1_flags = []

[[unit]]
unit = "open.main"
image = "OPEN.EXE"
source = "src/open/main.c"
profile = "p"

[[unit]]
unit = "game.math"
image = "GAME.EXE"
source = "src/game/math.c"
profile = "p"

[[unit]]
unit = "game.player"
image = "GAME.EXE"
source = "src/game/player.c"
profile = "p"

[[unit]]
unit = "fdat_002.main"
image = "FDAT_002.BIN"
source = "src/fdat/fdat_002.c"
profile = "p"
bind = "name"
"""

PLAYER_H = """\
#ifndef GAME_PLAYER_H
#define GAME_PLAYER_H
/* player.h */
extern int player_hp;
#endif
"""

FDAT_H = "#ifndef FDAT_H\n#define FDAT_H\nextern int area_flags;\n#endif\n"
OPEN_H = "#ifndef OPEN_H\n#define OPEN_H\nextern int title_level;\n#endif\n"

OPEN_MAIN = """\
/* OPEN.EXE: the title program. */
#include <kf/lib/address.h>
#include "open.h"

ADDRESS(0x80011e14, 0x10)
int main(void)
{
    return title_level;
}
"""

MATH = """\
/*
 * GAME.EXE: math helpers.
 */
#include <kf/lib/address.h>
#include <game/player.h>

RODATA(0x80011000, 0x10)
/* The angle table's literals. */
SDATA(0x80080000, 0x8)

ADDRESS(0x80020000, 0x10)
int math_twice(int x)
{
    return x * 2; /* } in a comment */
}
"""

FDAT = """\
/* FDAT_002.BIN: area 0. */
#include <kf/lib/address.h>
#include <fdat/fdat.h>

RODATA(0x801e8300, 0x8)

ADDRESS(0x801e8390, 0x8)
void area_handler_noop(void)
{
}

#include "shared/shared.inc"
"""

SHARED = """\
/* Several overlays include this body. */
ADDRESS(0x801e8398, 0x8)
int shared_one(void)
{
    return area_flags;
}
"""

PLAYER = """\
/*
 * GAME.EXE: the player (one object).
 */
#include <kf/lib/address.h>
#include <game/player.h>

RODATA(0x80011100, 0x20)

/* Object head: a word nothing references. */
DATA(0x80080100, 0x4, ".sdata")
static int head_word = 0;

#define SCALE(x) ((x) * 3)

#define FIRST_ONLY 7

/* Kills the player. */
ADDRESS(0x80040000, 0x20)
void player_kill(void)
{
    player_hp = SCALE(FIRST_ONLY);
}

ADDRESS(0x80040020, 0x20)
void player_heal(int amount)
{
    char *text = "{ not a brace";

    player_hp += amount + text[0];
}
#undef FIRST_ONLY

/* Damage state. */
DATA(0x80080104, 0x4, ".sdata")
static int shake = 0;

ADDRESS(0x80040040, 0x20)
void player_damage(int amount)
{
    shake = amount;
    player_hp -= SCALE(amount);
}

RODATA(0x80011120, 0x8)

#define LATE 2

ADDRESS(0x80040080, 0x20)
void player_update(void)
{
    player_hp += LATE;
}

/* Object tail. */
DATA(0x80080108, 0x4, ".sdata")
static int tail_word = 0;
"""

UNITS_MAP = """\
# GENERATED test map
# action: moved = one fragment (unit code moves whole); split:N = N ordered fragments.
unit\timage\told_source\tnew_wrapper\taction\tfragments\tfirst_function\tlast_function\tfunctions\tdata_claims\tdata_notes\tshared_fragments_included\tnew_location_or_fragments
open.main\tOPEN.EXE\tsrc/open/main.c\tsrc/units/open/main.c\tmoved\t1\tmain@0x80011e14\tmain@0x80011e14\t1\t0\t-\t-\tsrc/frontend/title/main.c
game.math\tGAME.EXE\tsrc/game/math.c\tsrc/units/game/math.c\tmoved\t1\tmath_twice@0x80020000\tmath_twice@0x80020000\t1\t0\t-\t-\tsrc/game/math/math.c
game.player\tGAME.EXE\tsrc/game/player.c\tsrc/units/game/player.c\tsplit:3\t3\tplayer_kill@0x80040000\tplayer_update@0x80040080\t4\t3\twrapper keeps head_word tail_word\t-\t\
1. src/game/player/player_status.c [player_kill@0x80040000 .. player_heal@0x80040020; 2 fn; defines FIRST_ONLY] | \
2. src/game/player/player_damage.c [player_damage@0x80040040 .. player_damage@0x80040040; 1 fn; data shake] | \
3. src/game/player/player_update.c [player_update@0x80040080 .. player_update@0x80040080; 1 fn; defines LATE]
fdat_002.main\tFDAT_002.BIN\tsrc/fdat/fdat_002.c\tsrc/units/fdat_002/main.c\tmoved\t1\tarea_handler_noop@0x801e8390\tarea_handler_noop@0x801e8390\t1\t0\t-\tsrc/maps/common/shared.c\tsrc/maps/002_quist/map.c

# shared FDAT fragments (several overlays include them; plain ADDRESS bound per overlay), moved as-is:
# src/fdat/shared/shared.inc\t-> src/maps/common/shared.c
"""


class Fixture:
    def __init__(self) -> None:
        self._directory = tempfile.TemporaryDirectory(prefix="kf-layout-")
        self.root = Path(self._directory.name)
        files = {
            "config/units.toml": UNITS_TOML,
            "include/kf/lib/address.h": "#ifndef A_H\n#define A_H\n#define ADDRESS(va, size)\n"
                                        "#define DATA(va, s, sec)\n#define RODATA(va, s)\n"
                                        "#define SDATA(va, s)\n#endif\n",
            "include/game/player.h": PLAYER_H,
            "include/fdat/fdat.h": FDAT_H,
            "src/open/open.h": OPEN_H,
            "src/open/main.c": OPEN_MAIN,
            "src/game/math.c": MATH,
            "src/game/player.c": PLAYER,
            "src/fdat/fdat_002.c": FDAT,
            "src/fdat/shared/shared.inc": SHARED,
            "layout/units_map.tsv": UNITS_MAP,
            "config/retail/function_identities.tsv":
                "# MANUALLY MANAGED\nimage\tva\tname\tevidence\tnote\n"
                "GAME.EXE\t0x80040040\tplayer_damage\tasm;src/game/player.c game.player\tdamage\n"
                "GAME.EXE\t0x80020000\tmath_twice\tasm;src/game/math.c game.math\tdoubles\n",
            "docs/notes.md": "See `src/game/player.c` and `src/fdat/shared/shared.inc`;\n"
                             "`game/math.c` doubles; area 0 is src/fdat/fdat_002.c.\n"
                             "player_update lives in src/game/player.c.\n"
                             "The pattern src/fdat/fdat_nnn.c stays.\n",
        }
        for relative, text in files.items():
            path = self.root / relative
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_text(text)

    def tree(self) -> dict[str, str]:
        return {path.relative_to(self.root).as_posix(): path.read_text()
                for path in sorted(self.root.rglob("*")) if path.is_file()
                and path.relative_to(self.root).parts[0] != "build"}

    def close(self) -> None:
        self._directory.cleanup()


class NormalizeTests(unittest.TestCase):
    def test_markers_and_whitespace_do_not_count(self) -> None:
        one = normalize('# 1 "src/a.c"\nint  x =\n  0x10 ;\n# 4 "src/a.c" 2\n')
        two = normalize('# 1 "src/units/a/../../a.c"\n\n\nint x=0x10;\n')
        self.assertEqual([t.text for t in one], [t.text for t in two])
        self.assertEqual([t.text for t in one], ["int", "x", "=", "0x10", ";"])

    def test_spellings_count(self) -> None:
        self.assertNotEqual([t.text for t in normalize("int x = 0x10;")],
                            [t.text for t in normalize("int x = 16;")])
        self.assertNotEqual([t.text for t in normalize('char *s = "a  b";')],
                            [t.text for t in normalize('char *s = "a b";')])
        self.assertEqual([t.text for t in normalize('s = "a // b"; c = \'"\';')],
                         ["s", "=", '"a // b"', ";", "c", "=", "'\"'", ";"])

    def test_pass_through_directives_stay_one_token(self) -> None:
        tokens = [t.text for t in normalize("#pragma   pack (4)\nint x;\n")]
        self.assertEqual(tokens, ["#pragma pack (4)", "int", "x", ";"])

    def test_origins_follow_markers(self) -> None:
        tokens = normalize('# 1 "src/a.c"\nint x;\n# 7 "src/units/game/../../b.c" 1\nlong y;\n',
                           origins=True)
        self.assertEqual((tokens[0].path, tokens[0].line), ("src/a.c", 1))
        self.assertEqual((tokens[3].path, tokens[3].line), ("src/b.c", 7))


class ScannerTests(unittest.TestCase):
    def test_definition_end_skips_literals_and_comments(self) -> None:
        lines = PLAYER.splitlines()
        start = lines.index("void player_heal(int amount)")
        self.assertEqual(lines[definition_end(lines, start, True)], "}")
        data = ["static int t[2] = {", "    1, /* ; */ 2", "};", "int after;"]
        self.assertEqual(definition_end(data, 0, False), 2)

    def test_range_claims_leave_with_their_comment(self) -> None:
        remaining, claims = extract_range_claims(MATH.splitlines())
        self.assertEqual(claims, ["RODATA(0x80011000, 0x10)", "/* The angle table's literals. */",
                                  "SDATA(0x80080000, 0x8)"])
        self.assertTrue(remaining[0].startswith("/*"))
        self.assertNotIn("SDATA(0x80080000, 0x8)", remaining)
        # The blank lines around the claims collapse to one.
        self.assertEqual(remaining[4:7], ["#include <game/player.h>", "",
                                          "ADDRESS(0x80020000, 0x10)"])

    def test_parse_fragment(self) -> None:
        fragment = parse_fragment("3. src/game/x.c [a@0x1 .. b@0x2; 2 fn; data d1,d2; "
                                  "defines M; nests y.c; existing shared fragment]")
        self.assertEqual((fragment.path, fragment.first, fragment.last), ("src/game/x.c", "a", "b"))
        self.assertEqual((fragment.data, fragment.defines, fragment.shared),
                         (("d1", "d2"), ("M",), True))

    def test_set_unit_source(self) -> None:
        text = set_unit_source(UNITS_TOML, "game.math", "src/units/game/math.c")
        self.assertIn('source = "src/units/game/math.c"', text)
        self.assertIn('source = "src/game/player.c"', text)
        with self.assertRaises(ValueError):
            set_unit_source(UNITS_TOML, "game.nope", "x")

    def test_fragment_include_rule(self) -> None:
        self.assertEqual(fragment_include('#include "shared/x.inc"'), "shared/x.inc")
        self.assertEqual(fragment_include('  #  include "../common/x.c" /* moved */'),
                         "../common/x.c")
        self.assertIsNone(fragment_include('#include "open.h"'))
        self.assertIsNone(fragment_include("#include <game/x.c>"))
        self.assertIsNone(fragment_include('#include "x.c" trailing'))

    def test_thin_wrapper_head_stays_within_100_columns(self) -> None:
        def row(unit: str, target: str) -> layout.MapRow:
            return layout.MapRow(unit, "FDAT_059.BIN", "src/fdat/fdat_059.c",
                                 f"src/units/fdat_059/{unit.split('.')[1]}.c", "moved",
                                 target=target)

        short = layout.thin_wrapper(row("fdat_059.main", "src/maps/059_a/map.c"), [])
        self.assertEqual(short[0], "/* FDAT_059.BIN object fdat_059.main (WIP module boundary): "
                                   "maps/059_a/map.c. */")
        long = layout.thin_wrapper(
            row("fdat_059.main", "src/maps/059_first_level_of_the_royal_cemetery/map.c"), [])
        self.assertEqual(long[:3], [
            "/* FDAT_059.BIN object fdat_059.main (WIP module boundary):",
            " * maps/059_first_level_of_the_royal_cemetery/map.c. */",
            "#include <kf/lib/address.h>"])
        self.assertTrue(all(len(line) <= 100 for line in long))

    def test_header_safety(self) -> None:
        fixture = Fixture()
        try:
            root = fixture.root
            (root / "include/macros.h").write_text("/* only macros */\n#define X 1\n")
            (root / "include/open.h").write_text("int unguarded;\n")
            (root / "include/early.h").write_text(
                "#ifndef E\n#define E\n#endif\nint after_guard;\n")
            with mock.patch.dict("os.environ", {"PSYQ_INCLUDE": ""}):
                self.assertTrue(header_is_safe("game/player.h", "<", root, root))
                self.assertTrue(header_is_safe("macros.h", "<", root, root))
                self.assertTrue(header_is_safe("open.h", '"', root / "src/open", root))
                self.assertFalse(header_is_safe("open.h", "<", root, root))
                self.assertFalse(header_is_safe("early.h", "<", root, root))
                self.assertFalse(header_is_safe("missing.h", "<", root, root))
        finally:
            fixture.close()


class TableTests(unittest.TestCase):
    def test_header_homes(self) -> None:
        self.assertEqual(len(layout.HEADERS), 21)
        self.assertEqual(layout.HEADERS["include/game/image.h"], "include/game/cd/cd_stream.h")
        self.assertEqual(layout.HEADERS["include/game/card.h"], "include/game/save/card.h")
        self.assertEqual(layout.HEADERS["include/fdat/fdat.h"], "include/maps/fdat.h")
        self.assertEqual(layout.HEADERS["src/open/open.h"], "include/frontend/title/open.h")
        self.assertEqual(layout.HEADERS["src/end/end.h"], "include/frontend/ending/end.h")
        self.assertTrue(all(new.startswith(layout.HEADER_ROOT)
                            for new in layout.HEADERS.values()))

    def test_header_citations(self) -> None:
        self.assertEqual(header_key(None, "game/data.h"), "include/game/data.h")
        self.assertEqual(header_key(None, "open/open.h"), "src/open/open.h")
        self.assertEqual(header_key("src/", "end/end.h"), "src/end/end.h")
        found = layout.HEADER_CITATION_RE.findall(
            "<game/data.h> include/fdat/fdat.h src/open/open.h kf/lib/address.h "
            "include/game/cd/cd.h")
        self.assertEqual(found, [("", "game/data.h"), ("include/", "fdat/fdat.h"),
                                 ("src/", "open/open.h")])

    def test_source_citations(self) -> None:
        found = [match.group(2) for match in layout.CITATION_RE.finditer(
            "src/game/display.c src/fdat/shared/x.inc fdat/fdat_002.c src/psx/main.c "
            "src/game/menu/items.c src/units/game/display.c src/maps/common/x.c")]
        self.assertEqual(found, ["game/display.c", "fdat/shared/x.inc", "fdat/fdat_002.c",
                                 "psx/main.c"])
        self.assertEqual(source_image("src/fdat/fdat_083.c"), "FDAT_083.BIN")
        self.assertEqual(source_image("src/end/movie.c"), "END.EXE")
        self.assertIsNone(source_image("src/fdat/shared/x.inc"))
        self.assertEqual(layout.RETIRED, {})


class ApplyTests(unittest.TestCase):
    def setUp(self) -> None:
        self.fixture = Fixture()
        self.root = self.fixture.root
        self.map = self.root / "layout/units_map.tsv"
        patcher = mock.patch.object(layout, "preprocess", fake_preprocess)
        patcher.start()
        self.addCleanup(patcher.stop)
        self.addCleanup(self.fixture.close)
        env = mock.patch.dict("os.environ", {"PSYQ_INCLUDE": ""})
        env.start()
        self.addCleanup(env.stop)

    def _apply(self, **options) -> None:
        with mock.patch("builtins.print"):
            self.assertEqual(apply(self.map, self.root, use_git=False, **options), 0)

    def _verify(self) -> int:
        with mock.patch("builtins.print"):
            return verify(self.root, jobs=1)

    def test_map_parses(self) -> None:
        units_map = read_units_map(self.map)
        self.assertEqual([row.action for row in units_map.rows],
                         ["moved", "moved", "split", "moved"])
        self.assertEqual(units_map.shared,
                         {"src/fdat/shared/shared.inc": "src/maps/common/shared.c"})
        self.assertEqual(len(units_map.rows[2].fragments), 3)
        self.map.write_text(UNITS_MAP + "# src/fdat/stale.c\t-> delete\n")
        with self.assertRaisesRegex(ValueError, "no orphan"):
            read_units_map(self.map)
        self.map.write_text(UNITS_MAP.replace("\tmoved\t1\tmain@", "\tplacement\t1\tmain@"))
        with self.assertRaisesRegex(ValueError, "unknown action"):
            read_units_map(self.map)

    def test_apply_keeps_every_token_and_is_idempotent(self) -> None:
        with mock.patch("builtins.print"):
            snapshot(self.root, jobs=1)
        self._apply()
        self.assertEqual(self._verify(), 0)
        tree = self.fixture.tree()
        self._apply()
        self.assertEqual(self.fixture.tree(), tree)

        self.assertNotIn("src/game/player.c", tree)
        self.assertNotIn("src/fdat/shared/shared.inc", tree)
        self.assertIn('source = "src/units/game/player.c"', tree["config/units.toml"])
        self.assertIn('source = "src/units/fdat_002/main.c"', tree["config/units.toml"])
        self.assertIn('bind = "name"', tree["config/units.toml"])

        # Moved whole: the range claims (and their comment) go to the wrapper.
        wrapper = tree["src/units/game/math.c"]
        self.assertTrue(wrapper.startswith("/* GAME.EXE object game.math (WIP module boundary): "
                                           "game/math/math.c. */\n#include <kf/lib/address.h>\n"))
        self.assertIn("RODATA(0x80011000, 0x10)\n/* The angle table's literals. */\n", wrapper)
        self.assertTrue(wrapper.rstrip().endswith('#include "../../game/math/math.c"'))
        self.assertNotIn("RODATA", tree["src/game/math/math.c"])

        # An overlay: its shared fragment include follows the fragment to maps/common.
        self.assertIn("RODATA(0x801e8300, 0x8)", tree["src/units/fdat_002/main.c"])
        self.assertTrue(tree["src/units/fdat_002/main.c"].rstrip().endswith(
            '#include "../../maps/002_quist/map.c"'))
        overlay = tree["src/maps/002_quist/map.c"]
        self.assertIn('#include "../common/shared.c"\n', overlay)
        self.assertNotIn("RODATA", overlay)
        self.assertEqual(tree["src/maps/common/shared.c"], SHARED)

        # A quoted local header stays where it is; the include is respelled.
        self.assertIn('#include "../../open/open.h"\n', tree["src/frontend/title/main.c"])

        # Split: head and tail stay in the wrapper, every range claim joins it.
        player = tree["src/units/game/player.c"]
        includes = re.findall(r'#include "([^"]+)"', player)
        self.assertEqual(includes, ["../../game/player/player_status.c",
                                    "../../game/player/player_damage.c",
                                    "../../game/player/player_update.c"])
        self.assertIn("static int head_word", player)
        self.assertIn("#define SCALE", player)
        self.assertIn("static int tail_word", player)
        # A mid-file claim moves behind the head (claims are token-neutral).
        self.assertIn("#define SCALE(x) ((x) * 3)\n\nRODATA(0x80011120, 0x8)\n\n#include", player)
        self.assertNotIn("FIRST_ONLY", player)
        status = tree["src/game/player/player_status.c"]
        self.assertTrue(status.startswith("/*\n * Part of GAME.EXE object game.player "
                                          "(src/units/game/player.c):\n"))
        self.assertIn("#include <game/player.h>\n", status)
        self.assertIn("#define FIRST_ONLY 7", status)
        self.assertTrue(status.rstrip().endswith("#undef FIRST_ONLY"))
        damage = tree["src/game/player/player_damage.c"]
        self.assertIn("static int shake", damage)
        self.assertNotIn("RODATA", damage)
        self.assertNotIn("player_update", damage)
        self.assertIn("#define LATE 2", tree["src/game/player/player_update.c"])

    def test_verify_reports_the_first_changed_token(self) -> None:
        with mock.patch("builtins.print"):
            snapshot(self.root, jobs=1)
        self._apply()
        path = self.root / "src/game/player/player_damage.c"
        path.write_text(path.read_text().replace("shake = amount;", "shake = amount + 1;"))
        with mock.patch("builtins.print") as printed:
            self.assertEqual(verify(self.root, jobs=1), 1)
        output = "\n".join(str(call.args[0]) for call in printed.call_args_list if call.args)
        self.assertIn("game.player: first difference", output)
        self.assertIn("src/game/player/player_damage.c:", output)
        with mock.patch("builtins.print"):
            self.assertEqual(verify(self.root, jobs=1, units=["game.math"]), 0)

    def test_subset_and_phases(self) -> None:
        self._apply(units=["game.math"], phase="move")
        self.assertTrue((self.root / "src/game/math/math.c").is_file())
        self.assertFalse((self.root / "src/units/game/math.c").exists())
        self.assertTrue((self.root / "src/maps/common/shared.c").is_file())
        self.assertIn('source = "src/game/math.c"', (self.root / "config/units.toml").read_text())
        self._apply(units=["game.math"], phase="wrap")
        self.assertTrue((self.root / "src/units/game/math.c").is_file())
        # The untouched overlay's include of the moved shared fragment is respelled.
        self.assertIn('#include "../maps/common/shared.c"\n',
                      (self.root / "src/fdat/fdat_002.c").read_text())
        self.assertIn('source = "src/fdat/fdat_002.c"',
                      (self.root / "config/units.toml").read_text())

    def test_dry_run_changes_nothing(self) -> None:
        tree = self.fixture.tree()
        self._apply(dry_run=True)
        self.assertEqual(self.fixture.tree(), tree)

    def test_rewrite_paths(self) -> None:
        self._apply()
        with mock.patch("builtins.print"):
            self.assertEqual(rewrite_paths(self.map, self.root, check=True), 1)
            self.assertEqual(rewrite_paths(self.map, self.root), 0)
            self.assertEqual(rewrite_paths(self.map, self.root, check=True), 0)
        tsv = (self.root / "config/retail/function_identities.tsv").read_text()
        self.assertIn("asm;src/game/player/player_damage.c game.player", tsv)
        self.assertIn("asm;src/game/math/math.c game.math", tsv)
        notes = (self.root / "docs/notes.md").read_text()
        self.assertIn("`src/maps/common/shared.c`", notes)
        self.assertIn("`game/math/math.c`", notes)
        self.assertIn("area 0 is src/maps/002_quist/map.c.", notes)
        self.assertIn("player_update lives in src/game/player/player_update.c", notes)
        # No name on the citation: the object (wrapper) stands in for the split unit.
        self.assertIn("See `src/units/game/player.c`", notes)
        self.assertIn("The pattern src/fdat/fdat_nnn.c stays.", notes)
        # Include lines are apply's business; unmoved headers keep their spelling.
        overlay = (self.root / "src/maps/002_quist/map.c").read_text()
        self.assertIn('#include "../common/shared.c"', overlay)
        self.assertIn("#include <fdat/fdat.h>\n", overlay)
        self.assertIn("#include <game/player.h>\n",
                      (self.root / "src/game/math/math.c").read_text())

    def test_rewrite_paths_respells_moved_headers(self) -> None:
        with mock.patch("builtins.print"):
            snapshot(self.root, jobs=1)
        self._apply()
        for old, new in (("include/game/player.h", "include/game/player/player.h"),
                         ("include/fdat/fdat.h", "include/maps/fdat.h"),
                         ("src/open/open.h", "include/frontend/title/open.h")):
            (self.root / new).parent.mkdir(parents=True, exist_ok=True)
            (self.root / old).rename(self.root / new)
        notes = self.root / "docs/notes.md"
        notes.write_text(notes.read_text() + "player_hp is in game/player.h "
                         "(include/game/player.h); the title's src/open/open.h; "
                         "game/data.h has not moved.\n")
        with mock.patch("builtins.print") as printed:
            self.assertEqual(rewrite_paths(self.map, self.root), 0)
            self.assertEqual(rewrite_paths(self.map, self.root, check=True), 0)
        for source in ("src/game/math/math.c", "src/units/game/player.c",
                       "src/game/player/player_status.c"):
            self.assertIn("#include <game/player/player.h>\n", (self.root / source).read_text())
        self.assertIn("#include <maps/fdat.h>\n",
                      (self.root / "src/maps/002_quist/map.c").read_text())
        # The quoted include beside the old header becomes an include-root one.
        self.assertIn("#include <frontend/title/open.h>\n",
                      (self.root / "src/frontend/title/main.c").read_text())
        text = notes.read_text()
        self.assertIn("in game/player/player.h (include/game/player/player.h);", text)
        self.assertIn("the title's include/frontend/title/open.h;", text)
        self.assertIn("game/data.h has not moved", text)
        self.assertIn("include/game/data.h",
                      " ".join(str(call) for call in printed.call_args_list))
        self.assertEqual(self._verify(), 0)


@unittest.skipUnless(shutil.which("cpppsx-260"), "needs the flake's cpppsx-260")
class RealPreprocessorTests(unittest.TestCase):
    def test_snapshot_verify_with_cpp(self) -> None:
        fixture = Fixture()
        try:
            with mock.patch.dict("os.environ", {"PSYQ_INCLUDE": ""}), mock.patch("builtins.print"):
                snapshot(fixture.root, jobs=2)
                self.assertEqual(apply(fixture.root / "layout/units_map.tsv", fixture.root,
                                       use_git=False), 0)
                self.assertEqual(verify(fixture.root, jobs=2), 0)
                path = fixture.root / "src/game/math/math.c"
                path.write_text(path.read_text().replace("x * 2", "x * 3"))
                self.assertEqual(verify(fixture.root, jobs=2), 1)
        finally:
            fixture.close()


if __name__ == "__main__":
    unittest.main()
