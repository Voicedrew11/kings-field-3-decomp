"""Implementation fragments in the editor commands and the source audits.

The fixture is a wrapper layout: two unit sources (one per image) that include
`.c` fragments, one private to the GAME.EXE object and one shared by both
images (which itself includes a nested fragment). The private fragment uses a
static and a macro its wrapper defines before including it.
"""

from __future__ import annotations

import json
from pathlib import Path
import shutil
import subprocess
from tempfile import TemporaryDirectory
import unittest
from unittest import mock

from scripts.kf import booleans, casts, parameters
from scripts.kf.clangd import commands, generate, prefix_path, prefix_text
from scripts.kf.fragments import inclusions
from scripts.kf.manifest import Manifest, Profile, Unit
from scripts.kf.warnings import normalize_location


SOURCES = {
    "include/game.h": """\
#ifndef GAME_H
#define GAME_H
typedef struct State { int ready; int count; } State;
extern State state;
#endif
""",
    "src/units/game/body.c": """\
/* GAME.EXE object game.body: fragments in link order. */
#include <game.h>

static int counter;
#define STEP 2

#include "../../game/first.c"
#include "../../lib/shared.c"
""",
    "src/units/open/body.c": """\
/* OPEN.EXE object open.body. */
#include <game.h>

#define STEP 3

#include "../../lib/shared.c"
""",
    "src/game/first.c": """\
/* Private fragment of game.body: uses the wrapper's static and macro. */
#include <game.h>

int first_step(void)
{
    counter += STEP;
    return counter != 0;
}
""",
    "src/lib/shared.c": """\
/* Shared by game.body and open.body. */
#include <game.h>

State state;

int shared_ready(int value)
{
    state.ready = value != 0;
    return (int)(state.ready * STEP);
}

#include "shared_tail.c"
""",
    "src/lib/shared_tail.c": """\
int shared_tail(void)
{
    return shared_ready(state.count) + STEP;
}
""",
}


def manifest() -> Manifest:
    profile = Profile("c", "c", "gcc257-native", "O2", 0, "2.21", ())
    return Manifest({"c": profile}, (
        Unit("game.body", "GAME.EXE", "src/units/game/body.c", "c", ()),
        Unit("open.body", "OPEN.EXE", "src/units/open/body.c", "c", (),
             defines=("OPEN_VARIANT",)),
    ))


def checkout(directory: str, extra: dict[str, str] | None = None) -> Path:
    repo = Path(directory).resolve()
    for name, text in {**SOURCES, **(extra or {})}.items():
        path = repo / name
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_text(text, encoding="utf-8")
    (repo / "sdk").mkdir()
    return repo


class ClangdFragmentTests(unittest.TestCase):
    def entries(self, repo: Path, image: str, prefixes=None) -> dict[str, dict]:
        result = commands(manifest(), repo, "/tools/clang", repo / "sdk", image,
                          prefixes=prefixes)
        return {str(Path(entry["file"]).relative_to(repo)): entry for entry in result}

    def test_every_fragment_gets_its_includers_arguments_and_prefix(self) -> None:
        with TemporaryDirectory() as directory:
            repo = checkout(directory)
            prefixes: dict[Path, str] = {}
            entries = self.entries(repo, "game", prefixes)
            self.assertEqual(sorted(entries), [
                "src/game/first.c", "src/lib/shared.c", "src/lib/shared_tail.c",
                "src/units/game/body.c", "src/units/open/body.c",
            ])
            arguments = entries["src/game/first.c"]["arguments"]
            prefix = prefix_path(repo, "src/game/first.c")
            self.assertEqual(prefix, repo / "build/clangd/prefix/src/game/first.c.h")
            self.assertEqual(arguments[-4:], ["-include", str(prefix),
                                              "-c", str(repo / "src/game/first.c")])
            self.assertEqual(arguments[:-4], entries["src/units/game/body.c"]["arguments"][:-2])
            text = prefixes[prefix]
            self.assertTrue(text.startswith(f'#line 1 "{repo}/src/units/game/body.c"\n'))
            self.assertIn("static int counter;\n#define STEP 2\n", text)
            self.assertNotIn("first.c", text)

    def test_prefix_includes_earlier_fragments_absolutely_and_nests(self) -> None:
        with TemporaryDirectory() as directory:
            repo = checkout(directory)
            prefixes: dict[Path, str] = {}
            self.entries(repo, "game", prefixes)
            shared = prefixes[prefix_path(repo, "src/lib/shared.c")]
            self.assertIn(f'#include "{repo}/src/game/first.c"\n', shared)
            self.assertFalse(shared.rstrip().endswith("shared.c\""))
            tail = prefixes[prefix_path(repo, "src/lib/shared_tail.c")].splitlines()
            marker = tail.index(f'#line 1 "{repo}/src/lib/shared.c"')
            # The wrapper stops before including shared.c, shared.c before the tail.
            self.assertEqual(tail[marker - 1], f'#include "{repo}/src/game/first.c"')
            self.assertEqual(tail[-1], "")
            self.assertIn("int shared_ready(int value)", tail)

    def test_prefix_keeps_a_comment_after_an_include(self) -> None:
        files = {"src/units/game/a.c": '#include "../../game/b.c" /* first,\n'
                                       '   continued */\n#include "../../game/c.c"\n',
                 "src/game/b.c": "", "src/game/c.c": ""}
        found = inclusions("src/units/game/a.c", files.get)
        self.assertEqual([item.fragment for item in found], ["src/game/b.c", "src/game/c.c"])
        text = prefix_text(found[1], Path("/repo"), files.get)
        self.assertIn('#include "/repo/src/game/b.c" /* first,\n   continued */\n', text)

    def test_shared_fragment_follows_the_selected_image(self) -> None:
        with TemporaryDirectory() as directory:
            repo = checkout(directory)
            for image, wrapper, define in (("game", "game", False), ("open", "open", True),
                                           ("other", "game", False)):
                prefixes: dict[Path, str] = {}
                entry = self.entries(repo, image, prefixes)["src/lib/shared.c"]
                self.assertEqual("-DOPEN_VARIANT" in entry["arguments"], define, image)
                text = prefixes[prefix_path(repo, "src/lib/shared.c")]
                self.assertTrue(text.startswith(f'#line 1 "{repo}/src/units/{wrapper}/body.c"'))

    def test_open_conditionals_are_closed_and_unit_sources_are_not_fragments(self) -> None:
        with TemporaryDirectory() as directory:
            repo = checkout(directory, {
                "src/units/game/body.c": SOURCES["src/units/game/body.c"].replace(
                    '#include "../../game/first.c"',
                    '#ifndef SKIP\n#include "../../game/first.c"\n#endif\n'
                    '#include "../open/body.c"'),
            })
            prefixes: dict[Path, str] = {}
            entries = self.entries(repo, "game", prefixes)
            self.assertNotIn("-include", entries["src/units/open/body.c"]["arguments"])
            text = prefixes[prefix_path(repo, "src/game/first.c")]
            self.assertTrue(text.endswith("#ifndef SKIP\n#endif\n"))

    def test_generate_writes_and_prunes_prefix_headers(self) -> None:
        with TemporaryDirectory() as directory:
            repo = checkout(directory)
            stale = repo / "build/clangd/prefix/src/old/gone.c.h"
            stale.parent.mkdir(parents=True)
            stale.write_text("stale")
            with (mock.patch.dict("os.environ", {"PSYQ_INCLUDE": str(repo / "sdk")}),
                  mock.patch("scripts.kf.clangd.shutil.which", return_value="/tools/clang")):
                count, _image = generate(manifest(), image="game", repo=repo)
            self.assertEqual(count, 5)
            self.assertFalse(stale.parent.exists())
            for fragment in ("src/game/first.c", "src/lib/shared.c", "src/lib/shared_tail.c"):
                self.assertTrue(prefix_path(repo, fragment).is_file())
            database = json.loads((repo / "compile_commands.json").read_text())
            self.assertEqual(len(database), 5)

    @unittest.skipUnless(shutil.which("clang"), "needs clang (nix develop)")
    def test_clang_parses_a_fragment_alone_only_with_its_prefix(self) -> None:
        with TemporaryDirectory() as directory:
            repo = checkout(directory)
            clang = shutil.which("clang")
            for mode in ("modern", "retail"):
                prefixes: dict[Path, str] = {}
                result = commands(manifest(), repo, clang, repo / "sdk", "game", mode=mode,
                                  prefixes=prefixes)
                for path, text in prefixes.items():
                    path.parent.mkdir(parents=True, exist_ok=True)
                    path.write_text(text)
                for entry in result:
                    arguments = list(entry["arguments"])
                    arguments[arguments.index("-c")] = "-fsyntax-only"
                    run = subprocess.run(arguments, capture_output=True, text=True)
                    self.assertEqual(run.returncode, 0, (mode, entry["file"], run.stderr))
                    if "-include" in arguments:
                        at = arguments.index("-include")
                        bare = arguments[:at] + arguments[at + 2:]
                        run = subprocess.run(bare, capture_output=True, text=True)
                        self.assertNotEqual(run.returncode, 0, (mode, entry["file"]))


class AuditCoverageTests(unittest.TestCase):
    def test_booleans_cover_included_fragments(self) -> None:
        with TemporaryDirectory() as directory:
            repo = checkout(directory)
            audit = booleans.collect(repo=repo, sdk=repo / "sdk", manifest=manifest(), jobs=1)
            coverage = audit["coverage"]
            self.assertEqual(coverage["missing_sources"], [])
            self.assertEqual(coverage["fragments"], [
                "src/game/first.c", "src/lib/shared.c", "src/lib/shared_tail.c"])
            self.assertEqual(coverage["headers"], ["include/game.h"])
            self.assertIn("src/game/first.c", coverage["sources"])
            images = {row["image"] for row in audit["slots"] if row["name"] == "shared_ready"
                      and row["kind"] == "return"}
            self.assertEqual(images, {"GAME.EXE", "OPEN.EXE"})
            first = [row for row in audit["slots"] if row["name"] == "first_step"]
            self.assertEqual({row["location"]["file"] for row in first}, {"src/game/first.c"})

    def test_booleans_reject_an_unincluded_fragment(self) -> None:
        with TemporaryDirectory() as directory:
            repo = checkout(directory, {"src/game/orphan.c": "int orphan;\n"})
            with self.assertRaisesRegex(RuntimeError, r"incomplete.*src/game/orphan\.c"):
                booleans.collect(repo=repo, sdk=repo / "sdk", manifest=manifest(), jobs=1)

    def test_casts_cover_included_fragments(self) -> None:
        with TemporaryDirectory() as directory:
            repo = checkout(directory)
            audit = casts.collect(repo=repo, sdk=repo / "sdk", manifest=manifest(), jobs=1)
            self.assertEqual(audit.headers_seen, ("include/game.h",))
            self.assertEqual(audit.fragments_seen, (
                "src/game/first.c", "src/lib/shared.c", "src/lib/shared_tail.c"))
            site = next(site for site in audit.sites
                        if site.location.file == "src/lib/shared.c")
            self.assertEqual({context.image for context in site.contexts},
                             {"GAME.EXE", "OPEN.EXE"})
            self.assertEqual(casts.summary(audit.sites)["by_scope"], {"source": 1})

    def test_casts_reject_an_unincluded_fragment(self) -> None:
        with TemporaryDirectory() as directory:
            repo = checkout(directory, {"src/game/orphan.c": "int orphan;\n"})
            with self.assertRaisesRegex(RuntimeError, r"src/game/orphan\.c"):
                casts.collect(repo=repo, sdk=repo / "sdk", manifest=manifest(), jobs=1)
            partial = casts.collect(repo=repo, sdk=repo / "sdk", manifest=manifest(), jobs=1,
                                    names=("game.body",))
            self.assertEqual(partial.variants, 1)

    def test_parameters_treat_included_fragments_as_selected(self) -> None:
        with TemporaryDirectory() as directory:
            repo = checkout(directory, {"src/game/orphan.c": "int orphan;\n"})
            report = parameters.collect(manifest().units, "clang", repo / "sdk", root=repo)
            coverage = report["coverage"]
            self.assertEqual(coverage["unselected_sources"], ["src/game/orphan.c"])
            self.assertEqual(coverage["unseen_headers"], [])
            self.assertIn("src/lib/shared_tail.c", coverage["included_files"])
            names = {(row["file"], row["name"]) for row in report["parameters"]}
            self.assertIn(("src/lib/shared.c", "value"), names)

    def test_warning_locations_name_a_fragment_once_for_all_includers(self) -> None:
        repo, sdk = Path("/checkout"), Path("/sdk")
        lines = {
            normalize_location(f"/checkout/src/units/{image}/../../lib/shared.c:9:5: "
                               "warning: unused [-Wunused]", repo, sdk)
            for image in ("game", "open")
        }
        self.assertEqual(lines, {"src/lib/shared.c:9:5: warning: unused [-Wunused]"})
        self.assertEqual(normalize_location("/sdk/LIBGPU.H:3:1: warning: x", repo, sdk),
                         "SDK/LIBGPU.H:3:1: warning: x")


if __name__ == "__main__":
    unittest.main()
