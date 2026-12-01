"""Implementation fragments: discovery and the include rule (scripts/kf/fragments.py).

The fixture is a wrapper layout: two unit sources (one per image) that include
`.c` fragments, one private to the GAME.EXE object and one shared by both
images (which itself includes a nested fragment).
"""

from __future__ import annotations

from pathlib import Path
from tempfile import TemporaryDirectory
import unittest

from scripts.kf.fragments import (
    fragment_include,
    inclusions,
    is_header,
    is_transient,
    orphans,
    quoted_include,
    reachable,
    resolve,
    tree_files,
)


SOURCES = {
    "src/units/game/body.c": """\
/* GAME.EXE object game.body: fragments in link order. */
#include <game/core/data.h>

static int counter;
#define STEP 2

#include "../../game/first.c"
#include "../../game/shared.c"
""",
    "src/units/open/body.c": """\
/* OPEN.EXE object open.body. */
#include <game/core/data.h>

#define STEP 3

#include "../../game/shared.c"
""",
    "src/game/first.c": """\
int first_step(void)
{
    counter += STEP;
    return counter != 0;
}
""",
    "src/game/shared.c": """\
int shared_ready(int value)
{
    return value * STEP;
}

#include "shared_tail.c"
""",
    "src/game/shared_tail.c": """\
int shared_tail(void)
{
    return shared_ready(1) + STEP;
}
""",
}


def reader(files: dict[str, str]):
    return files.get


class FragmentDiscoveryTests(unittest.TestCase):
    def test_chains_follow_text_order_and_nesting(self) -> None:
        found = inclusions("src/units/game/body.c", reader(SOURCES))
        self.assertEqual([item.fragment for item in found],
                         ["src/game/first.c", "src/game/shared.c", "src/game/shared_tail.c"])
        self.assertEqual(found[0].chain, (("src/units/game/body.c", 7),))
        self.assertEqual(found[2].chain, (("src/units/game/body.c", 8),
                                          ("src/game/shared.c", 6)))
        self.assertEqual(reachable(["src/units/open/body.c"], reader(SOURCES)),
                         {"src/game/shared.c", "src/game/shared_tail.c"})

    def test_headers_missing_outside_and_cyclic_targets_are_not_fragments(self) -> None:
        files = {
            "src/a.c": '#include "local.h"\n#include "missing.c"\n'
                       '#include "../../outside.c"\n#include "b.inc"\n',
            "src/local.h": "",
            "src/b.inc": '#include "a.c"\n#include "b.inc"\n',
        }
        self.assertEqual([item.fragment for item in inclusions("src/a.c", reader(files))],
                         ["src/b.inc"])
        self.assertEqual(resolve("src/units/game/x.c", "../../game/y.c"), "src/game/y.c")
        self.assertEqual(resolve("src/fdat/fdat_047.c", "shared/body.inc"),
                         "src/fdat/shared/body.inc")
        self.assertTrue(is_header("include/game/gfx/render.h"))
        self.assertTrue(is_header("vendor/include/stdarg.h"))
        self.assertFalse(is_header("src/game/first.c"))
        self.assertTrue(is_transient("src/game/.kf-hyp-12-0-first.c"))
        self.assertFalse(is_transient("src/game/first.c"))

    def test_include_lines_follow_cpp(self) -> None:
        # cpppsx-260 takes blanks and block comments around the name and
        # rejects other trailing text, `//` included (fragments.py docstring).
        self.assertEqual(quoted_include('#include "a.c"'), "a.c")
        self.assertEqual(quoted_include('  #  include   "a.c"   '), "a.c")
        self.assertEqual(quoted_include('#include\t"a.c"\t'), "a.c")
        self.assertEqual(quoted_include('#include"a.c"'), "a.c")
        self.assertEqual(quoted_include('#/**/include /* a */ /* b */ "a.c"'), "a.c")
        self.assertEqual(quoted_include('#include "a.c" /* why */'), "a.c")
        self.assertEqual(quoted_include('#include "a.c"/*tight*/ /**/'), "a.c")
        self.assertEqual(quoted_include('#include "a.c" /* continued'), "a.c")
        self.assertIsNone(quoted_include('#include "a.c" // why'))
        self.assertIsNone(quoted_include('#include "a.c" /* x */ // z'))
        self.assertIsNone(quoted_include('#include "a.c" /* x */ junk'))
        self.assertIsNone(quoted_include('#include "a.c" junk'))
        self.assertIsNone(quoted_include('#include "a.c" ;'))
        self.assertIsNone(quoted_include('#include "a.c" "b.c"'))
        self.assertIsNone(quoted_include('#include <a.h>'))
        self.assertIsNone(quoted_include('#includes "a.c"'))
        self.assertIsNone(quoted_include('/* #include "a.c" */'))
        self.assertEqual(fragment_include('#include "shared/x.inc" /* shared */'),
                         "shared/x.inc")
        self.assertIsNone(fragment_include('#include "open.h"'))
        files = {"src/a.c": '#include "b.c" /* tail */\n#include "c.c" junk\n',
                 "src/b.c": "", "src/c.c": ""}
        self.assertEqual([item.fragment for item in inclusions("src/a.c", reader(files))],
                         ["src/b.c"])

    def test_orphans_are_src_c_files_nobody_reaches(self) -> None:
        with TemporaryDirectory() as directory:
            root = Path(directory)
            for name in ("src/units/game/a.c", "src/game/b.c", "src/game/.kf-hyp-1-b.c",
                         "src/fdat/shared/old.inc", "src/open/open.h"):
                (root / name).parent.mkdir(parents=True, exist_ok=True)
                (root / name).write_text("")
            self.assertEqual(tree_files(root), ["src/fdat/shared/old.inc", "src/game/b.c",
                                                "src/units/game/a.c"])
            self.assertEqual(orphans(root, {"src/units/game/a.c"}, {"src/game/b.c"}),
                             ["src/fdat/shared/old.inc"])


if __name__ == "__main__":
    unittest.main()
