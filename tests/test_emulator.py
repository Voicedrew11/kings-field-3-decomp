from __future__ import annotations

import os
import tempfile
import unittest
from pathlib import Path
from unittest import mock

from scripts.kf.emulator import emulator


class EmulatorShellTests(unittest.TestCase):
    def test_missing_emulator_points_at_the_boot_shell(self) -> None:
        with mock.patch.dict(os.environ, clear=True):
            with self.assertRaisesRegex(SystemExit, r"nix develop \.#boot"):
                emulator("retail")
        with mock.patch.dict(os.environ, {"PCSX_REDUX_BIN": "/nonexistent/pcsx-redux",
                                          "PCSX_REDUX_BIOS": "/nonexistent/openbios.bin"}):
            with self.assertRaisesRegex(SystemExit, r"kf-run-candidate.*PCSX-Redux"):
                emulator("candidate")

    def test_boot_shell_paths_are_used(self) -> None:
        with tempfile.TemporaryDirectory() as directory:
            pcsx = Path(directory) / "pcsx-redux"
            bios = Path(directory) / "openbios.bin"
            pcsx.write_bytes(b"")
            bios.write_bytes(b"")
            with mock.patch.dict(os.environ, {"PCSX_REDUX_BIN": str(pcsx),
                                              "PCSX_REDUX_BIOS": str(bios)}):
                self.assertEqual(emulator("retail"), (pcsx, bios))


if __name__ == "__main__":
    unittest.main()
