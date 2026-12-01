"""kf layout trim-includes: Clang usage plus the token check decide a fragment's headers."""

from __future__ import annotations

import os
import shutil
import tempfile
import unittest
from pathlib import Path
from unittest import mock

from scripts.kf.manifest import Manifest, Profile, Unit
from scripts.kf.trim_includes import remove_lines, run, spelled_identifiers

UNITS_TOML = """\
[profiles.p]
language = "c"
compiler = "gcc260r-native"
optimization = "O2"
small_data = 0
aspsx_version = "2.21"
cc1_flags = []

[[unit]]
unit = "game.split"
image = "GAME.EXE"
source = "src/units/game/split.c"
profile = "p"

[[unit]]
unit = "game.whole"
image = "GAME.EXE"
source = "src/units/game/whole.c"
profile = "p"
"""

FILES = {
    "config/units.toml": UNITS_TOML,
    "include/alpha.h": "#ifndef ALPHA_H\n#define ALPHA_H\nint alpha(void);\n#endif\n",
    "include/beta.h": "#ifndef BETA_H\n#define BETA_H\n#define BETA 2\n#endif\n",
    "include/gamma.h": "#ifndef GAMMA_H\n#define GAMMA_H\ntypedef int gamma_t;\n#endif\n",
    "include/umbrella.h": "#ifndef UMBRELLA_H\n#define UMBRELLA_H\n#include <gamma.h>\n#endif\n",
    "include/call_local.h": "#ifndef CALL_LOCAL_H\n#define CALL_LOCAL_H\n"
                            "#define CALL() alpha()\n#endif\n",
    # A split unit: the wrapper includes every header, then its fragments.
    "src/units/game/split.c": "#include <alpha.h>\n#include <beta.h>\n#include <gamma.h>\n"
                            "#include <call_local.h>\n\n"
                            '#include "../../game/one.c"\n#include "../../game/two.c"\n',
    # Uses alpha() only through CALL(); BETA appears in a comment and a string.
    "src/game/one.c": "#include <alpha.h>\n#include <beta.h>\n#include <gamma.h>\n"
                      "#include <call_local.h>\n\n"
                      "/* BETA */\nint one(void) { const char *s = \"BETA\"; return CALL(); }\n",
    # gamma_t reaches it through the umbrella it lists.
    "src/game/two.c": "#include <umbrella.h>\n#include <beta.h>\n\ngamma_t two;\n",
    # A moved-whole unit: the fragment's own includes are the real ones.
    "src/units/game/whole.c": '#include "../../game/three.c"\n',
    "src/game/three.c": "#include <alpha.h>\n#include <gamma.h>\n#include <beta.h>\n\n"
                        "gamma_t three;\n",
}


def manifest() -> Manifest:
    profile = Profile("p", "c", "gcc260r-native", "O2", 0, "2.21", ())
    return Manifest({"p": profile}, (
        Unit("game.split", "GAME.EXE", "src/units/game/split.c", "p", ()),
        Unit("game.whole", "GAME.EXE", "src/units/game/whole.c", "p", ()),
    ))


def _layout_ready() -> bool:
    """The token check needs `kf layout`'s preprocessing (scripts/kf/layout.py)."""
    try:
        from scripts.kf import layout
    except ImportError:
        return False
    return all(hasattr(layout, name)
               for name in ("read_units", "preprocess", "normalize", "token_digest"))


@unittest.skipIf(shutil.which("cpppsx-260") is None, "needs the nix develop toolchain")
@unittest.skipUnless(_layout_ready(), "needs kf layout (scripts/kf/layout.py)")
class TrimIncludesTests(unittest.TestCase):
    def setUp(self) -> None:
        self._directory = tempfile.TemporaryDirectory(prefix="kf-trim-test-")
        self.root = Path(self._directory.name)
        for relative, text in FILES.items():
            path = self.root / relative
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_text(text)
        (self.root / "sdk").mkdir()
        self.env = mock.patch.dict(os.environ, {"PSYQ_INCLUDE": str(self.root / "sdk")})
        self.env.start()

    def tearDown(self) -> None:
        self.env.stop()
        self._directory.cleanup()

    def text(self, relative: str) -> str:
        return (self.root / relative).read_text()

    def test_check_reports_and_writes_nothing(self) -> None:
        with mock.patch("builtins.print"):
            self.assertEqual(run(repo=self.root, check=True, jobs=1, manifest=manifest()), 1)
        self.assertEqual(self.text("src/game/one.c"), FILES["src/game/one.c"])

    def test_neutral_unused_lines_go(self) -> None:
        with mock.patch("builtins.print"):
            self.assertEqual(run(repo=self.root, jobs=1, manifest=manifest()), 0)
        # alpha.h stays for the macro body's alpha(); beta.h and gamma.h go.
        self.assertEqual(self.text("src/game/one.c").split("\n\n")[0],
                         "#include <alpha.h>\n#include <call_local.h>")
        self.assertEqual(self.text("src/game/two.c").split("\n\n")[0], "#include <umbrella.h>")
        # In the moved-whole unit alpha.h brings a declaration and stays; the
        # macro-only beta.h adds no token and goes.
        self.assertEqual(self.text("src/game/three.c").split("\n\n")[0],
                         "#include <alpha.h>\n#include <gamma.h>")
        # Wrappers are unit sources, never trimmed.
        self.assertEqual(self.text("src/units/game/split.c"), FILES["src/units/game/split.c"])
        with mock.patch("builtins.print"):
            self.assertEqual(run(repo=self.root, check=True, jobs=1, manifest=manifest()), 0)

    def test_effective_drops_lines_that_bring_tokens(self) -> None:
        with mock.patch("builtins.print"):
            run(repo=self.root, jobs=1, effective=True, manifest=manifest(),
                fragments=["src/game/three.c"])
        self.assertEqual(self.text("src/game/three.c").split("\n\n")[0], "#include <gamma.h>")
        self.assertEqual(self.text("src/game/one.c"), FILES["src/game/one.c"])


class HelperTests(unittest.TestCase):
    def test_spelled_identifiers_skip_comments_literals_and_includes(self) -> None:
        names = spelled_identifiers('#include <beta.h>\n/* BETA */ int x = \'B\'; '
                                    'char *s = "BETA"; // BETA\nint y = BETA;\n')
        self.assertEqual(names, {"int", "x", "char", "s", "y", "BETA"})
        self.assertNotIn("beta", names)

    def test_remove_lines(self) -> None:
        self.assertEqual(remove_lines("a\nb\nc\n", [2]), "a\nc\n")


if __name__ == "__main__":
    unittest.main()
