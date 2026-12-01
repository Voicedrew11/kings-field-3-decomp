"""`kf try`: --function lookup and alternative sources beside fragments."""

from __future__ import annotations

import contextlib
import io
import tempfile
import unittest
from pathlib import Path
from types import SimpleNamespace
from unittest import mock

from scripts.kf import trial
from scripts.kf.delink import Function
from scripts.kf.paths import REPO

# One function a shared FDAT fragment defines in two overlays, plus a GAME
# function and datum.
BINDINGS = """# GENERATED
image\tva\tkind\tname\tunit\tsource\tline\tordinal
FDAT_002.BIN\t0x801d0e60\tfunction\tarea_interact_item_containers\tfdat_002.main\tsrc/fdat/shared/area_interact_item_containers.inc\t5\t7
FDAT_011.BIN\t0x801d1234\tfunction\tarea_interact_item_containers\tfdat_011.main\tsrc/fdat/shared/area_interact_item_containers.inc\t5\t4
GAME.EXE\t0x80036484\tfunction\tmovie_play\tgame.movie_play\tsrc/game/movie_play.c\t40\t0
GAME.EXE\t0x80087ed8\tdata\tmovie_state\tgame.movie_play\tsrc/game/movie_play.c\t30\t0
"""


class FindFunctionTests(unittest.TestCase):
    def setUp(self) -> None:
        self.directory = tempfile.TemporaryDirectory(prefix="kf-try-")
        self.bindings = Path(self.directory.name) / "bindings.tsv"
        self.bindings.write_text(BINDINGS)

    def tearDown(self) -> None:
        self.directory.cleanup()

    def test_unique_function_names_its_unit_and_fragment(self) -> None:
        row = trial.find_function("movie_play", bindings=self.bindings)
        self.assertEqual((row["unit"], row["source"], row["line"]),
                         ("game.movie_play", "src/game/movie_play.c", "40"))

    def test_shared_function_needs_an_image(self) -> None:
        with self.assertRaisesRegex(ValueError, "several images.*pass --image"):
            trial.find_function("area_interact_item_containers", bindings=self.bindings)
        self.assertEqual(trial.find_function("area_interact_item_containers", "fdat_011",
                                             self.bindings)["unit"], "fdat_011.main")
        self.assertEqual(trial.find_function("area_interact_item_containers", "FDAT_002.BIN",
                                             self.bindings)["unit"], "fdat_002.main")

    def test_data_and_unknown_names_are_not_functions(self) -> None:
        for name in ("movie_state", "missing"):
            with self.assertRaisesRegex(ValueError, "not a claimed function"):
                trial.find_function(name, bindings=self.bindings)

    def test_missing_bindings_asks_for_a_build(self) -> None:
        with self.assertRaisesRegex(ValueError, "run `kf analyze`"):
            trial.find_function("movie_play", bindings=self.bindings.with_name("none.tsv"))


class CompareTests(unittest.TestCase):
    def _run(self, *, source: Path | None, function: str | None, unit_name: str | None = None):
        functions = tuple(Function("GAME.EXE", va, 16, 16, 1, name, "test", "test")
                          for va, name in ((0x80036484, "menu_open"),
                                           (0x80036494, "menu_close")))
        unit = SimpleNamespace(
            unit="game.menu_root", image="GAME.EXE", image_key="game", functions=functions,
            profile="p", object_name="80036484_menu_root.o", defines=(),
            source_path=REPO / "src/units/game/menu_root.c")
        manifest = mock.Mock()
        manifest.by_name.return_value = {"game.menu_root": unit}
        manifest.profiles = {"p": SimpleNamespace(
            optimization="O2", small_data=8, aspsx_version="2.21", cc1_flags=(),
            compiler="gcc260r-native")}
        same = {"menu_open": ["nop"], "menu_close": ["nop"]}
        compiled = {"menu_open": ["nop"], "menu_close": ["jr ra"]}
        row = {"unit": "game.menu_root", "source": "src/game/menu/menu_window.c", "line": "5"}
        output = io.StringIO()
        with mock.patch.object(trial, "load_manifest", return_value=manifest), \
                mock.patch.object(trial, "find_function", return_value=row) as find, \
                mock.patch.object(trial.compiler, "compile_source") as compile_source, \
                mock.patch.object(trial, "_load_object"), \
                mock.patch.object(trial, "listing", side_effect=[compiled, same]), \
                mock.patch.object(Path, "is_file", return_value=True), \
                contextlib.redirect_stdout(output):
            result = trial.compare(unit_name, source, 0, flow=False, function=function)
        return result, output.getvalue(), compile_source.call_args, find

    def test_function_selects_its_unit_and_reports_only_itself(self) -> None:
        result, text, call, find = self._run(source=None, function="menu_close")
        find.assert_called_once_with("menu_close", None)
        self.assertEqual(result, 1)
        self.assertIn("menu_close: unit game.menu_root, src/game/menu/menu_window.c:5", text)
        self.assertIn("DIFF    menu_close", text)
        self.assertNotIn("menu_open (listing only)", text)
        self.assertIn("0/1 identical listings", text)
        self.assertEqual(call.args[0], REPO / "src/units/game/menu_root.c")
        self.assertNotIn(REPO / "src/units/game", call.args[7])

    def test_alternative_source_resolves_fragments_from_the_unit_directory(self) -> None:
        alternative = Path("/tmp/alt.c")
        result, text, call, _find = self._run(source=alternative, function=None,
                                              unit_name="game.menu_root")
        self.assertEqual(result, 1)
        self.assertIn("1/2 identical listings", text)
        self.assertEqual(call.args[0], alternative)
        self.assertEqual(call.args[7][0], REPO / "src/units/game")

    def test_unit_and_function_must_agree(self) -> None:
        with self.assertRaisesRegex(ValueError, "belongs to unit 'game.menu_root'"):
            self._run(source=None, function="menu_close", unit_name="game.other")


if __name__ == "__main__":
    unittest.main()
