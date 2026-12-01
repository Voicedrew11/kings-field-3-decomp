from __future__ import annotations

import json
import os
import tempfile
import unittest
from pathlib import Path
from unittest import mock

from scripts.kf import graph, progress
from scripts.kf.cli import _bank_functions
from scripts.kf.delink import Function
from scripts.kf.graph import _build_line, _script_inputs, _write_generator
from scripts.kf.manifest import Unit, load as load_manifest
from scripts.kf.objdiff import generate_report
from scripts.kf.progress import (
    Current,
    Target,
    _bank_rows,
    _eligible_rows,
    _report_scores,
    _summary,
    classifications,
)
from scripts.kf.readme import END, START, render_block, write_block
from scripts.kf.retail import IMAGE_KEYS, IMAGE_LAYOUTS

from types import SimpleNamespace

# A manifest whose only unit belongs to GAME.EXE: the closure/relink gates apply.
STARTED_GAME = SimpleNamespace(units=(SimpleNamespace(image="GAME.EXE"),))


def sample_current(percent: float | None) -> Current:
    function = Function(
        "GAME.EXE", 0x80010000, 16, 16, 1, "sample", "test", "test"
    )
    unit = Unit(
        "game_sample",
        "GAME.EXE",
        "src/game/sample.c",
        "gcc260-o2-g8",
        (function,),
    )
    return Current(
        Target("GAME.EXE", function.va, function.symbol, function.body_size),
        unit,
        "a" * 64,
        percent,
        True,
        percent is not None,
    )


class ManifestTests(unittest.TestCase):
    def test_shared_body_is_a_transitive_build_and_progress_dependency(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            (root / 'src/game').mkdir(parents=True)
            (root / 'src/lib').mkdir()
            (root / 'src/game/sample.c').write_text('#include "../lib/body.inc"\n')
            body = root / 'src/lib/body.inc'
            body.write_text('int sample(void) { return 1; }\n')
            manifest = load_manifest()
            with mock.patch.object(graph, 'REPO', root), \
                    mock.patch.object(progress, 'REPO', root), \
                    mock.patch.object(progress, 'toolchain_identity', return_value='test'):
                self.assertEqual(graph.IncludeScanner().headers('src/game/sample.c'),
                                 ['src/lib/body.inc'])
                before = progress.input_hash(sample_current(100).unit, manifest)
                body.write_text('int sample(void) { return 2; }\n')
                self.assertNotEqual(before, progress.input_hash(sample_current(100).unit, manifest))

    def test_c_fragment_is_a_transitive_build_and_progress_dependency(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            (root / 'src/units/game').mkdir(parents=True)
            (root / 'src/game/core').mkdir(parents=True)
            (root / 'src/game/sample.c').write_text('#include "core/main.c"\n')
            (root / 'src/units/game/sample.c').write_text('#include "../../game/sample.c"\n')
            body = root / 'src/game/core/main.c'
            body.write_text('int sample(void) { return 1; }\n')
            unit = Unit("game.sample", "GAME.EXE", "src/units/game/sample.c",
                        "gcc260-o2-g8", sample_current(100).unit.functions)
            manifest = load_manifest()
            with mock.patch.object(graph, 'REPO', root), \
                    mock.patch.object(progress, 'REPO', root), \
                    mock.patch.object(progress, 'toolchain_identity', return_value='test'):
                self.assertEqual(graph.IncludeScanner().headers(unit.source),
                                 ['src/game/core/main.c', 'src/game/sample.c'])
                # The delink edge reads claims in fragments as well as unit sources.
                self.assertEqual(graph._fragment_inputs([unit]),
                                 ['src/game/core/main.c', 'src/game/sample.c'])
                before = progress.input_hash(unit, manifest)
                body.write_text('int sample(void) { return 2; }\n')
                self.assertNotEqual(before, progress.input_hash(unit, manifest))

    def test_delink_edge_depends_on_shared_fragments(self) -> None:
        manifest = load_manifest()
        units = [unit for unit in manifest.units if unit.unit == "fdat_047.main"]
        self.assertTrue(units)
        self.assertEqual(graph._fragment_inputs(units), [
            "src/maps/047_path_of_thieves/map.c",
            "src/maps/common/area_disable_actor_range.c",
            "src/maps/common/area_interact_item_containers.c",
        ])

    def test_repository_manifest_has_valid_reconstruction_units(self) -> None:
        manifest = load_manifest()
        self.assertIn("gcc260-o2-g8", manifest.profiles)
        default = manifest.profiles["gcc260-o2-g8"]
        self.assertEqual((default.compiler, default.optimization, default.small_data,
                          default.aspsx_version), ("gcc260-sony", "O2", 8, "2.21"))
        self.assertEqual(
            len({unit.unit for unit in manifest.units}),
            len(manifest.units),
        )
        self.assertTrue(all(unit.source_path.is_file() for unit in manifest.units))
        self.assertTrue(all(
            function.scope == unit.scope
            for unit in manifest.units for function in unit.functions
        ))
        vendor_units = {
            unit.unit: unit
            for unit in manifest.units
            if unit.scope == "vendored"
        }
        self.assertTrue(all(
            function.scope == "vendored"
            for unit in vendor_units.values()
            for function in unit.functions
        ))
        # Units follow the linked order inside each image, and every unit is a
        # contiguous run of ascending claims.
        for image in {unit.image for unit in manifest.units}:
            starts = [unit.va for unit in manifest.units if unit.image == image]
            self.assertEqual(starts, sorted(starts))
        for unit in manifest.units:
            for previous, following in zip(unit.functions, unit.functions[1:]):
                self.assertEqual(previous.va + previous.size, following.va)


class ProgressTests(unittest.TestCase):
    def test_vendored_verification_rows_do_not_enter_progress(self) -> None:
        row = sample_current(100.0)
        vendored = Current(
            row.target,
            Unit(
                row.unit.unit,
                row.unit.image,
                row.unit.source,
                row.unit.profile,
                row.unit.functions,
                scope="vendored",
            ),
            row.input_sha256,
            row.pct,
            row.compiled,
            row.scored,
        )
        self.assertEqual(_eligible_rows([row, vendored]), [row])

    def test_exact_is_strict_unless_loose_is_requested(self) -> None:
        row = sample_current(99.997)
        universe = {(row.target.image, row.target.va): row.target}
        strict = _summary(("GAME.EXE",), universe, [row], loose=False)
        loose = _summary(("GAME.EXE",), universe, [row], loose=True)
        self.assertEqual(strict["GAME.EXE"]["exact_functions"], 0)
        self.assertEqual(loose["GAME.EXE"]["exact_functions"], 1)

    def test_default_check_always_gates_data(self) -> None:
        with (
            mock.patch.object(progress, "current_state", return_value=(STARTED_GAME, {}, [], [])),
            mock.patch.object(progress, "load_baseline", return_value={}),
            mock.patch.object(progress, "print_status", return_value=0),
            mock.patch.object(progress, "_report_cleanliness"),
            mock.patch("scripts.kf.data_match.run", return_value=1) as data_gate,
            mock.patch("scripts.kf.data_reachability.run", return_value=0),
            mock.patch("scripts.kf.roundtrip.run", return_value=0),
            mock.patch("scripts.kf.readme.refresh", return_value=False),
            mock.patch("builtins.print"),
        ):
            self.assertEqual(progress.check(("GAME.EXE",)), 1)
        data_gate.assert_called_once()

    def test_check_does_not_gate_closure_or_relink_of_an_unstarted_image(self) -> None:
        unstarted = SimpleNamespace(units=())
        with (
            mock.patch.object(progress, "current_state", return_value=(unstarted, {}, [], [])),
            mock.patch.object(progress, "load_baseline", return_value={}),
            mock.patch.object(progress, "print_status", return_value=0),
            mock.patch.object(progress, "_report_cleanliness"),
            mock.patch("scripts.kf.data_match.run", return_value=0),
            mock.patch("scripts.kf.data_reachability.run", return_value=1) as reachability,
            mock.patch("scripts.kf.roundtrip.run", return_value=1) as roundtrip,
            mock.patch("scripts.kf.readme.refresh", return_value=False),
            mock.patch("builtins.print"),
        ):
            self.assertEqual(progress.check(("GAME.EXE",)), 0)
        reachability.assert_not_called()
        roundtrip.assert_not_called()

    def test_default_check_rejects_unowned_data_even_when_objects_match(self) -> None:
        with (
            mock.patch.object(progress, "current_state", return_value=(STARTED_GAME, {}, [], [])),
            mock.patch.object(progress, "load_baseline", return_value={}),
            mock.patch.object(progress, "print_status", return_value=0),
            mock.patch.object(progress, "_report_cleanliness"),
            mock.patch("scripts.kf.data_match.run", return_value=0),
            mock.patch("scripts.kf.data_reachability.run", return_value=1) as reachability,
            mock.patch("scripts.kf.roundtrip.run", return_value=0),
            mock.patch("scripts.kf.readme.refresh", return_value=False),
            mock.patch("builtins.print"),
        ):
            self.assertEqual(progress.check(("GAME.EXE",)), 1)
        reachability.assert_called_once_with(("GAME.EXE",))

    def test_default_check_rejects_unfaithful_target_even_when_objects_match(self) -> None:
        with (
            mock.patch.object(progress, "current_state", return_value=(STARTED_GAME, {}, [], [])),
            mock.patch.object(progress, "load_baseline", return_value={}),
            mock.patch.object(progress, "print_status", return_value=0),
            mock.patch.object(progress, "_report_cleanliness"),
            mock.patch("scripts.kf.data_match.run", return_value=0),
            mock.patch("scripts.kf.data_reachability.run", return_value=0),
            mock.patch("scripts.kf.roundtrip.run", return_value=1) as roundtrip,
            mock.patch("scripts.kf.readme.refresh", return_value=False),
            mock.patch("builtins.print"),
        ):
            self.assertEqual(progress.check(("GAME.EXE",)), 1)
        roundtrip.assert_called_once_with(("GAME.EXE",))

    def test_missing_objdiff_fuzzy_field_means_zero(self) -> None:
        scores, failures = _report_scores({
            "units": [{
                "name": "game_sample",
                "measures": {"total_code": "16", "total_functions": 1},
                "functions": [{"name": "sample", "size": "16"}],
            }]
        })
        self.assertEqual(scores, {"game_sample": 0.0})
        self.assertEqual(failures, [])

    def test_explicit_zero_fuzzy_does_not_fall_through_to_other_metric(self) -> None:
        scores, failures = _report_scores({
            "units": [{
                "name": "game_sample",
                "measures": {"total_code": "16", "total_functions": 1},
                "functions": [{
                    "name": "sample", "size": "16",
                    "fuzzy_match_percent": 0.0, "match_percent": 100.0,
                }],
            }]
        })
        self.assertEqual(scores, {"game_sample": 0.0})
        self.assertEqual(failures, [])

    def test_zero_total_report_unit_is_rejected(self) -> None:
        scores, failures = _report_scores({
            "units": [{"name": "dummy", "measures": {}}]
        })
        self.assertEqual(scores, {})
        self.assertEqual(len(failures), 1)

    def test_changed_input_is_distinct_from_unchanged_regression(self) -> None:
        row = sample_current(80.0)
        baseline = {
            (row.target.image, row.target.va): {
                "image": row.target.image,
                "va": hex(row.target.va),
                "unit": row.unit.unit,
                "name": row.target.name,
                "input_sha256": "b" * 64,
                "best_pct": "90.0",
                "hist_pct": "95.0",
                "banked_pct": "90.0",
                "code_size": "16",
            }
        }
        buckets = classifications([row], baseline)
        self.assertEqual(len(buckets["CHANGED"]), 1)
        self.assertEqual(buckets["REGRESS"], [])

    def test_selective_bank_preserves_unrelated_rows(self) -> None:
        row = sample_current(100.0)
        unrelated = {
            "image": "OPEN.EXE",
            "va": "0x80020000",
            "unit": "open.unrelated",
            "name": "unrelated",
            "input_sha256": "b" * 64,
            "best_pct": "80.000000000",
            "hist_pct": "90.000000000",
            "banked_pct": "80.000000000",
            "code_size": "16",
        }
        old = {(unrelated["image"], int(unrelated["va"], 16)): unrelated}
        output = _bank_rows([row], old, (row.unit.unit,))
        by_identity = {
            (item["image"], int(str(item["va"]), 16)): item for item in output
        }
        self.assertEqual(by_identity[("OPEN.EXE", 0x80020000)], unrelated)
        banked = by_identity[(row.target.image, row.target.va)]
        self.assertEqual(banked["banked_pct"], "100.000000000")

    def test_selective_bank_rejects_nonexact_function(self) -> None:
        row = sample_current(99.999)
        with self.assertRaisesRegex(ValueError, "not exact"):
            _bank_rows([row], {}, (row.unit.unit,))

    def test_selective_function_bank_preserves_unrelated_rows(self) -> None:
        row = sample_current(100.0)
        unrelated = {
            "image": "OPEN.EXE",
            "va": "0x80020000",
            "unit": "open.unrelated",
            "name": "unrelated",
            "input_sha256": "b" * 64,
            "best_pct": "80.000000000",
            "hist_pct": "90.000000000",
            "banked_pct": "80.000000000",
            "code_size": "16",
        }
        old = {(unrelated["image"], int(unrelated["va"], 16)): unrelated}
        identity = row.target.image, row.target.va
        output = _bank_rows([row], old, selected_functions=(identity,))
        by_identity = {
            (item["image"], int(str(item["va"]), 16)): item for item in output
        }
        self.assertEqual(by_identity[("OPEN.EXE", 0x80020000)], unrelated)
        self.assertEqual(by_identity[identity]["banked_pct"], "100.000000000")

    def test_selective_function_bank_rejects_nonexact_function(self) -> None:
        row = sample_current(99.999)
        identity = row.target.image, row.target.va
        with self.assertRaisesRegex(ValueError, "not exact"):
            _bank_rows([row], {}, selected_functions=(identity,))

    def test_bank_function_selector_uses_image_and_address(self) -> None:
        self.assertEqual(
            _bank_functions(["game:0x80010000", "open:0x80020000"]),
            (("GAME.EXE", 0x80010000), ("OPEN.EXE", 0x80020000)),
        )

    def test_bank_function_selector_rejects_missing_image(self) -> None:
        with self.assertRaisesRegex(ValueError, "expected IMAGE:VA"):
            _bank_functions(["0x80010000"])


class GraphTests(unittest.TestCase):
    def test_reports_and_checks_depend_directly_on_toolchain_identity(self) -> None:
        with (
            mock.patch.object(graph, "configured_retail_dir", return_value=Path("/retail")),
            mock.patch.object(graph, "_prune_orphans", return_value=0),
            mock.patch.object(graph, "_write_if_changed"),
            mock.patch.object(graph, "generate_clangd"),
            mock.patch.object(graph, "_write_generator") as write,
        ):
            graph.emit()
        lines = write.call_args.args[1].splitlines()
        for rule, count in (("report", 1), ("check", len(IMAGE_LAYOUTS))):
            edges = [line for line in lines if f": {rule} " in line]
            self.assertEqual(len(edges), count)
            for edge in edges:
                self.assertIn("build/gen/toolchain.id", edge.split(" | ")[1].split())

    def test_generator_inputs_come_from_its_depfile(self) -> None:
        with (
            mock.patch.object(graph, "configured_retail_dir", return_value=Path("/retail")),
            mock.patch.object(graph, "_prune_orphans", return_value=0),
            mock.patch.object(graph, "_write_if_changed") as write_if_changed,
            mock.patch.object(graph, "generate_clangd"),
            mock.patch.object(graph, "_write_generator") as write,
        ):
            graph.emit()
        lines = write.call_args.args[1].splitlines()
        self.assertIn("build build/build.ninja: configure", lines)
        rule = lines.index("rule configure")
        self.assertIn("  depfile = build/build.ninja.d", lines[rule:rule + 6])
        depfiles = [call.args[1] for call in write_if_changed.call_args_list
                    if call.args[0] == graph.NINJA_DEPFILE]
        self.assertEqual(len(depfiles), 1)
        self.assertTrue(depfiles[0].startswith("build/build.ninja: \\\n"))
        self.assertIn("  config/images.toml \\", depfiles[0].splitlines())

    def test_deleted_generator_input_forces_regeneration(self) -> None:
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            depfile = root / "build/build.ninja.d"
            (root / "include/a b").mkdir(parents=True)
            for name in ("include/a b/x.h", "include/y$.h"):
                (root / name).write_text("\n")
            with (
                mock.patch.object(graph, "REPO", root),
                mock.patch.object(graph, "NINJA_DEPFILE", depfile),
            ):
                self.assertTrue(graph._generator_input_missing())
                graph._write_depfile(depfile, "build/build.ninja",
                                     ["include/a b/x.h", "include/y$.h"])
                self.assertEqual(graph._depfile_inputs(depfile),
                                 ["include/a b/x.h", "include/y$.h"])
                self.assertFalse(graph._generator_input_missing())
                (root / "include/a b/x.h").unlink()
                self.assertTrue(graph._generator_input_missing())

    def test_status_labels_stale_scores(self) -> None:
        import contextlib
        import io

        summary = {"eligible_functions": 1, "manifested_functions": 1,
                   "compiled_functions": 1, "scored_functions": 1, "exact_functions": 1,
                   "coverage_percent": 100.0, "fuzzy_started_percent": 100.0}
        document = {"exact_threshold": 100.0, "images": {"psx": summary}, "total": summary,
                    "changes": {}, "stale": ["psx"],
                    "vendored_verification": {"functions": 0}}
        failure = "PSX.EXE: report is stale: 1 unit(s) changed since they were compiled"
        stdout, stderr = io.StringIO(), io.StringIO()
        with (
            mock.patch.object(progress, "snapshot", return_value=(document, [failure])),
            contextlib.redirect_stdout(stdout), contextlib.redirect_stderr(stderr),
        ):
            progress.print_status(("PSX.EXE",))
        lines = stdout.getvalue().splitlines()
        self.assertTrue(lines[0].startswith("STALE: the psx scores"))
        self.assertTrue(next(line for line in lines if line.startswith("psx")).endswith("STALE"))
        self.assertIn(failure, stderr.getvalue())

    def test_compiled_inputs_are_read_from_the_object_stamp(self) -> None:
        with tempfile.TemporaryDirectory() as directory:
            base = Path(directory) / "unit.o"
            unit = sample_current(100).unit
            with mock.patch.object(progress, "_base_path", return_value=base):
                self.assertIsNone(progress._compiled_inputs(unit))
                graph.input_stamp(base).write_text("b" * 64 + "\n")
                self.assertEqual(progress._compiled_inputs(unit), "b" * 64)

    def test_nested_semantic_evidence_is_a_build_dependency(self) -> None:
        self.assertIn("scripts/kf/sema/evidence.py", _script_inputs())
        self.assertIn("scripts/kf/data_reachability.py", _script_inputs())

    def test_ninja_paths_escape_spaces_and_colons(self) -> None:
        lines = _build_line("build/a b", "rule", inputs=["C:/retail/GAME.EXE"])
        self.assertEqual(lines, ["build build/a$ b: rule C$:/retail/GAME.EXE"])

    def test_empty_objdiff_project_gets_zero_report(self) -> None:
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            (root / "objdiff.json").write_text(json.dumps({"units": []}))
            report = generate_report(root)
            document = json.loads(report.read_text())
            self.assertEqual(document["units"], [])
            self.assertEqual(document["measures"]["total_code"], "0")

    def test_generator_rewrite_advances_identical_manifest(self) -> None:
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / "build.ninja"
            path.write_text("same\n")
            os.utime(path, ns=(1_000_000_000, 1_000_000_000))
            _write_generator(path, "same\n")
            self.assertGreater(path.stat().st_mtime_ns, 1_000_000_000)


class ReadmeTests(unittest.TestCase):
    def test_generated_block_contains_all_four_images(self) -> None:
        summary = {
            "eligible_functions": 1,
            "manifested_functions": 0,
            "exact_functions": 0,
            "coverage_percent": 0.0,
            "fuzzy_overall_percent": 0.0,
        }
        document = {
            "images": {key: dict(summary) for key in IMAGE_KEYS},
            "total": dict(summary),
        }
        block = render_block(document)
        self.assertIn("`PSX.EXE`", block)
        self.assertIn("`GAME.EXE`", block)
        self.assertIn("`OPEN.EXE`", block)
        self.assertIn("`END.EXE`", block)
        self.assertIn("Exact requires 100%", block)

    def test_replacement_preserves_everything_outside_markers(self) -> None:
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / "README.md"
            path.write_text(f"# Intro\n\n{START}\nold\n{END}\n\n## Tail\n")
            self.assertTrue(write_block(f"{START}\nnew\n{END}", path))
            self.assertEqual(
                path.read_text(),
                f"# Intro\n\n{START}\nnew\n{END}\n\n## Tail\n",
            )


if __name__ == "__main__":
    unittest.main()
