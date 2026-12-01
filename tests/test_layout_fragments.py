"""Unit sources that include `.c` fragments (the src/units/ wrapper layout)."""

from __future__ import annotations

import shutil
import tempfile
import unittest
from pathlib import Path
from unittest import mock

from scripts.kf import manifest as manifest_module
from scripts.kf.hypotheses import function_source, include_chain, materialize
from scripts.kf.manifest import (
    _check_path_lengths,
    _max_source_path,
    _check_source_tree,
    _check_wrapper_path,
    _fragment_users,
    load,
)
from scripts.kf.model import scan_source, source_lines
from scripts.kf.paths import BUILD, REPO
from scripts.psxbuild import sdk


def _tree(root: Path, files: dict[str, str]) -> dict[str, Path]:
    paths = {}
    for name, text in files.items():
        path = root / name
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_text(text)
        paths[name] = path
    return paths


# A tiny wrapper and its two fragments, one of which nests a third.
WRAPPER = ('#include <kf/lib/address.h>\n'
           '#include "../../game/a.c"\n'
           '#include "../../game/b.c"\n')
FILES = {
    'src/units/game/sample.c': WRAPPER,
    'src/game/a.c': 'ADDRESS(0x80010000, 0x10)\nvoid a(void) {}\n',
    'src/game/b.c': '#include "inner/c.c"\nADDRESS(0x80010020, 0x10)\nvoid b(void) {}\n',
    'src/game/inner/c.c': 'ADDRESS(0x80010010, 0x10)\nvoid c(void) { }\n',
}


class FragmentRuleTests(unittest.TestCase):
    def setUp(self) -> None:
        self.directory = tempfile.TemporaryDirectory(prefix="kf-layout-")
        self.root = Path(self.directory.name)
        self.paths = _tree(self.root, FILES)

    def tearDown(self) -> None:
        self.directory.cleanup()

    def test_each_fragment_maps_to_its_includer(self) -> None:
        users = _fragment_users(Path("units.toml"), [
            ("game.sample", "GAME.EXE", self.paths['src/units/game/sample.c'])])
        self.assertEqual(
            {path.relative_to(self.root.resolve()).as_posix(): names
             for path, names in users.items()},
            {'src/game/a.c': ['game.sample'], 'src/game/b.c': ['game.sample'],
             'src/game/inner/c.c': ['game.sample']})

    def test_one_includer_per_image(self) -> None:
        other = _tree(self.root, {'src/units/open/sample.c': '#include "../../game/a.c"\n',
                                  'src/units/game/other.c': '#include "../../game/a.c"\n'})
        users = _fragment_users(Path("units.toml"), [
            ("game.sample", "GAME.EXE", self.paths['src/units/game/sample.c']),
            ("open.sample", "OPEN.EXE", other['src/units/open/sample.c'])])
        self.assertEqual(users[self.paths['src/game/a.c'].resolve()],
                         ['game.sample', 'open.sample'])
        with self.assertRaisesRegex(ValueError, 'at most one includer per image'):
            _fragment_users(Path("units.toml"), [
                ("game.sample", "GAME.EXE", self.paths['src/units/game/sample.c']),
                ("game.other", "GAME.EXE", other['src/units/game/other.c'])])

    def test_one_fdat_unit_per_image_shares_an_inc_fragment(self) -> None:
        # The FDAT overlays' layout today: each overlay's one unit includes the
        # same src/fdat/shared/*.inc body, bound per image by name.
        files = _tree(self.root, {
            'src/fdat/shared/body.inc': 'ADDRESS(0x80010000, 0x10)\nvoid body(void) {}\n',
            'src/fdat/fdat_047.c': '#include "shared/body.inc"\n',
            'src/fdat/fdat_053.c': '#include "shared/body.inc"\n',
        })
        users = _fragment_users(Path("units.toml"), [
            ("fdat_047.main", "FDAT_047.BIN", files['src/fdat/fdat_047.c']),
            ("fdat_053.main", "FDAT_053.BIN", files['src/fdat/fdat_053.c'])])
        self.assertEqual(users, {files['src/fdat/shared/body.inc'].resolve():
                                 ['fdat_047.main', 'fdat_053.main']})

    def test_a_unit_includes_a_fragment_once(self) -> None:
        self.paths['src/game/b.c'].write_text('#include "a.c"\n')
        with self.assertRaisesRegex(ValueError, r"includes \S*src/game/a.c again \(first at "
                                                r"\S*src/units/game/sample.c:2\)"):
            _fragment_users(Path("units.toml"), [
                ("game.sample", "GAME.EXE", self.paths['src/units/game/sample.c'])])

    def test_a_file_is_a_unit_source_or_a_fragment(self) -> None:
        with self.assertRaisesRegex(ValueError, "source of unit 'game.a' and a fragment"):
            _fragment_users(Path("units.toml"), [
                ("game.a", "GAME.EXE", self.paths['src/game/a.c']),
                ("game.sample", "GAME.EXE", self.paths['src/units/game/sample.c'])])

    def test_orphan_c_files_are_rejected(self) -> None:
        fragments = {'src/game/a.c', 'src/game/b.c', 'src/game/inner/c.c'}
        _check_source_tree({'src/units/game/sample.c'}, fragments, self.root)
        # Disposable dot-file copies are not sources; headers are not C files.
        (self.root / 'src/game/.kf-hyp-1-0001-a.c').write_text('')
        (self.root / 'src/game/local.h').write_text('')
        _check_source_tree({'src/units/game/sample.c'}, fragments, self.root)
        (self.root / 'src/game/dead.c').write_text('')
        (self.root / 'src/fdat/shared').mkdir(parents=True)
        (self.root / 'src/fdat/shared/old.inc').write_text('')
        with self.assertRaisesRegex(ValueError, 'src/fdat/shared/old.inc, src/game/dead.c'):
            _check_source_tree({'src/units/game/sample.c'}, fragments, self.root)

    def test_wrapper_path_names_the_unit(self) -> None:
        _check_wrapper_path(Path("u"), "game.sample", "GAME.EXE",
                            Path("src/units/game/sample.c"))
        _check_wrapper_path(Path("u"), "fdat_047.main", "FDAT_047.BIN",
                            Path("src/units/fdat_047/main.c"))
        with self.assertRaisesRegex(ValueError, "must be src/units/game/sample.c"):
            _check_wrapper_path(Path("u"), "game.sample", "GAME.EXE",
                                Path("src/units/open/sample.c"))
        # With the rule off (a test manifest), sources outside src/units/ pass.
        _check_wrapper_path(Path("u"), "game.sample", "GAME.EXE", Path("src/game/sample.c"),
                            require=False)
        with mock.patch.object(manifest_module, "REQUIRE_UNIT_WRAPPERS", False):
            _check_wrapper_path(Path("u"), "game.sample", "GAME.EXE",
                                Path("src/game/sample.c"))
        # The repository's rule (on since layout stage 2).
        self.assertTrue(manifest_module.REQUIRE_UNIT_WRAPPERS)
        with mock.patch.object(manifest_module, "REQUIRE_UNIT_WRAPPERS", True):
            with self.assertRaisesRegex(ValueError, "must be src/units/game/sample.c"):
                _check_wrapper_path(Path("u"), "game.sample", "GAME.EXE",
                                    Path("src/game/sample.c"))
            # Split units (stage 3) and FDAT units (stage 4) keep their old
            # sources until their stage, but a wrapper must be named right.
            with mock.patch.object(manifest_module, "PENDING_SPLIT_UNITS",
                                   frozenset({"game.display"})):
                _check_wrapper_path(Path("u"), "game.display", "GAME.EXE",
                                    Path("src/game/display.c"))
            _check_wrapper_path(Path("u"), "fdat_047.main", "FDAT_047.BIN",
                                Path("src/fdat/fdat_047.c"))
            with self.assertRaisesRegex(ValueError, "must be src/units/fdat_047/main.c"):
                _check_wrapper_path(Path("u"), "fdat_047.main", "FDAT_047.BIN",
                                    Path("src/units/fdat_047/fdat_047.c"))

    def test_repository_units_follow_the_wrapper_rule(self) -> None:
        # The rule is on: every unit but the pending split and FDAT ones
        # (exempt until layout stages 3 and 4) has its wrapper: the 18 whole
        # units moved in stage 2 and each of the 9 splits that has landed;
        # the exempt ones still have old sources.
        manifest = load()
        self.assertTrue(manifest_module.PENDING_SPLIT_UNITS
                        <= {unit.unit for unit in manifest.units})
        wrapped, exempt = [], []
        for unit in manifest.units:
            _check_wrapper_path(Path("u"), unit.unit, unit.image, Path(unit.source),
                                require=True)
            if Path(unit.source).as_posix().startswith("src/units/"):
                wrapped.append(unit.unit)
            else:
                exempt.append(unit.unit)
        pending = len(manifest_module.PENDING_SPLIT_UNITS)
        self.assertEqual(len(wrapped), 18 + 9 - pending)
        self.assertTrue(all(name in manifest_module.PENDING_SPLIT_UNITS
                            or name.startswith("fdat_") for name in exempt))
        self.assertEqual(len(exempt), pending + 28)

    def test_path_length_limit_comes_from_the_assembler_probe(self) -> None:
        paths = ['src/game/a.c', 'src/maps/059_first_level_of_the_royal_cemetery/map.c']
        _check_path_lengths(paths)
        with mock.patch.object(manifest_module, "_max_source_path", return_value=40), \
                self.assertRaisesRegex(ValueError, "40-character .*royal_cemetery"):
            _check_path_lengths(paths)

    def test_path_length_lint_uses_the_assembler_limit(self) -> None:
        # The lint reads scripts.psxbuild.sdk's probed limit, unmocked.
        limit = sdk.ASPSX_FILE_NAME_LIMIT
        self.assertEqual(_max_source_path(), limit)
        fits = 'src/' + 'a' * (limit - 6) + '.c'
        self.assertEqual(len(fits), limit)
        _check_path_lengths([fits])
        with self.assertRaisesRegex(ValueError, f"{limit}-character"):
            _check_path_lengths([fits[:-2] + 'a.c'])

    def test_fragment_include_may_carry_a_block_comment(self) -> None:
        wrapper = self.paths['src/units/game/sample.c']
        wrapper.write_text(WRAPPER.replace('a.c"', 'a.c" /* first */')
                           .replace('b.c"', 'b.c" /* second,\n   continued */'))
        users = _fragment_users(Path("units.toml"), [("game.sample", "GAME.EXE", wrapper)])
        self.assertEqual(len(users), 3)
        claims, _data = scan_source(wrapper)
        self.assertEqual([claim.name for claim in claims], ['a', 'c', 'b'])
        # cpppsx-260 rejects a `//` comment there, so that line is no include.
        wrapper.write_text(WRAPPER.replace('b.c"', 'b.c" // second'))
        claims, _data = scan_source(wrapper)
        self.assertEqual([claim.name for claim in claims], ['a'])

    def test_shared_fragment_data_needs_its_image(self) -> None:
        self.paths['src/game/a.c'].write_text('DATA(0x80030000, 4, ".data")\nint a = 0;\n')
        wrapper = self.paths['src/units/game/sample.c']
        _claims, data = scan_source(wrapper)
        self.assertEqual([(d.name, d.image, d.source) for d in data],
                         [('a', None, self.paths['src/game/a.c'])])
        with self.assertRaisesRegex(ValueError, 'image-qualified DATA_AT'):
            scan_source(wrapper, shared_fragments=frozenset({self.paths['src/game/a.c'].resolve()}))


class HypothesisFragmentTests(unittest.TestCase):
    def test_edits_go_to_a_disposable_fragment_reached_from_a_disposable_wrapper(self) -> None:
        with tempfile.TemporaryDirectory(prefix="kf-layout-") as directory:
            root = Path(directory)
            paths = _tree(root, FILES)
            wrapper = paths['src/units/game/sample.c']
            fragment = function_source(wrapper, 'c')
            self.assertEqual(fragment, paths['src/game/inner/c.c'])
            self.assertEqual(function_source(wrapper, 'missing'), wrapper)
            chain = include_chain(wrapper, fragment)
            self.assertEqual([(edge.includer, edge.line) for edge in chain],
                             [(wrapper, 3), (paths['src/game/b.c'], 1)])
            scratch = root / 'scratch'
            scratch.mkdir()
            written: list[Path] = []
            copy = materialize(chain, b'ADDRESS(0x80010010, 0x10)\nvoid c(void) { edited(); }\n',
                               scratch, '7-0001', written)
            self.assertEqual(copy, scratch / 'sample.c')
            self.assertEqual(sorted(path.name for path in written),
                             ['.kf-hyp-7-0001-b.c', '.kf-hyp-7-0001-c.c'])
            self.assertIn('#include "../../game/.kf-hyp-7-0001-b.c"', copy.read_text())
            text = [line for line, _path, _line in
                    source_lines(copy, include_dirs=(wrapper.parent,))]
            self.assertIn('void c(void) { edited(); }', text)
            self.assertIn('void a(void) {}', text)
            # The configured files are untouched.
            self.assertEqual(wrapper.read_text(), WRAPPER)
            self.assertEqual(paths['src/game/inner/c.c'].read_text(),
                             FILES['src/game/inner/c.c'])

    def test_fdat_unit_edits_its_shared_inc_fragment(self) -> None:
        # Today's FDAT layout: the overlay source includes a shared .inc body.
        with tempfile.TemporaryDirectory(prefix="kf-layout-") as directory:
            root = Path(directory)
            paths = _tree(root, {
                'src/fdat/fdat_047.c': 'ADDRESS(0x80010000, 0x10)\nvoid main_a(void) {}\n'
                                       '#include "shared/body.inc"\n',
                'src/fdat/shared/body.inc': 'ADDRESS(0x80010010, 0x10)\nvoid body(void) {}\n',
            })
            unit = paths['src/fdat/fdat_047.c']
            self.assertEqual(function_source(unit, 'main_a'), unit)
            fragment = function_source(unit, 'body')
            self.assertEqual(fragment, paths['src/fdat/shared/body.inc'])
            chain = include_chain(unit, fragment)
            written: list[Path] = []
            copy = materialize(chain, b'ADDRESS(0x80010010, 0x10)\nvoid body(void) { x(); }\n',
                               root, '3-0002', written)
            self.assertEqual(written, [root / 'src/fdat/shared/.kf-hyp-3-0002-body.inc'])
            self.assertIn('#include "shared/.kf-hyp-3-0002-body.inc"', copy.read_text())


class PrivateFragmentManifestTests(unittest.TestCase):
    """load() binds plain DATA() in a fragment one unit includes."""

    MANIFEST = """
[profiles.p]
language = "c"
compiler = "gcc260-sony"
optimization = "O2"
small_data = 8
aspsx_version = "2.21"
cc1_flags = []
"""
    FRAGMENT = 'DATA(0x800374d4, 0x4, ".sbss")\nDB *cdb;\n'

    def setUp(self) -> None:
        self.root = BUILD / "test-layout-fragments"
        shutil.rmtree(self.root, ignore_errors=True)
        _tree(self.root, {
            'units/end/state.c': '#include <kf/lib/address.h>\n#include "../../game/state.c"\n',
            'units/open/state.c': '#include "../../game/state.c"\n',
            'game/state.c': self.FRAGMENT,
        })

    def tearDown(self) -> None:
        shutil.rmtree(self.root, ignore_errors=True)

    def _load(self, *units: tuple[str, str, str]):
        text = self.MANIFEST + "".join(
            f'\n[[unit]]\nunit = "{unit}"\nimage = "{image}"\n'
            f'source = "{(self.root / source).relative_to(REPO).as_posix()}"\nprofile = "p"\n'
            for unit, image, source in units)
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / "units.toml"
            path.write_text(text)
            return load(path)

    def test_private_fragment_owns_its_data(self) -> None:
        manifest = self._load(("end.state", "END.EXE", "units/end/state.c"))
        (unit,) = manifest.units
        self.assertEqual([(datum.va, datum.symbol) for datum in unit.data],
                         [(0x800374D4, "cdb")])

    def test_shared_fragment_must_qualify_its_data(self) -> None:
        with self.assertRaisesRegex(ValueError, 'image-qualified DATA_AT'):
            self._load(("end.state", "END.EXE", "units/end/state.c"),
                       ("open.state", "OPEN.EXE", "units/open/state.c"))


if __name__ == "__main__":
    unittest.main()
