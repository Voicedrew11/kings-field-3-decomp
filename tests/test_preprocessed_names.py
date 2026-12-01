from __future__ import annotations

import os
import re
import shutil
import tempfile
import unittest
from pathlib import Path

from scripts.kf.lnk import read
from scripts.psxbuild.sdk import (
    ASPSX_FILE_NAME_LIMIT,
    SONY_DRIVER_DEFINES,
    aspsx_file_name,
    assemble_many,
    check_file_names,
    compile_c,
    normalize_line_markers,
    preprocessor_command,
    single_file_number,
)


class LineMarkerTests(unittest.TestCase):
    def test_nested_fragment_names_are_normalized(self) -> None:
        text = (b'# 1 "src/units/game/display.c"\n'
                b'# 1 "src/units/game/../../game/gfx/../model/tmd.c" 1\n'
                b'int x = 1; char *s = "# 1 \\"a/../b\\"";\n'
                b'# 9 "./src/units/game/display.c" 2\n'
                b'#line 4 "src//fdat/shared/x.inc"\n')
        self.assertEqual(normalize_line_markers(text),
                         b'# 1 "src/units/game/display.c"\n'
                         b'# 1 "src/game/model/tmd.c" 1\n'
                         b'int x = 1; char *s = "# 1 \\"a/../b\\"";\n'
                         b'# 9 "src/units/game/display.c" 2\n'
                         b'#line 4 "src/fdat/shared/x.inc"\n')

    def test_clean_names_are_untouched(self) -> None:
        text = (b'# 1 "src/game/main.c"\n# 1 "/nix/store/x-psyq/include/LIBGPU.H" 1\n'
                b'# 1 "src/fdat/shared/light_blend_records.inc" 1\nint y;\n')
        self.assertEqual(normalize_line_markers(text), text)


class FileNameTests(unittest.TestCase):
    def test_recorded_name_is_the_canonical_path(self) -> None:
        self.assertEqual(aspsx_file_name('src/units/game/../../game/x.c'), 'src/game/x.c')
        self.assertEqual(aspsx_file_name('/repo/include/game/core/data.h'),
                         'repo/include/game/core/data.h')

    def test_every_file_directive_is_bounded_in_full(self) -> None:
        self.assertEqual(ASPSX_FILE_NAME_LIMIT, 94)
        fits = 'src/' + 'm' * (ASPSX_FILE_NAME_LIMIT - 6) + '.c'
        check_file_names(f'\t.file\t1 "{fits}"\n'.encode())
        # A long spelling whose canonical path fits is what ASPSX records.
        check_file_names(f'\t.file\t1 "src/{"z/../" * 40}x.c"\n'.encode())
        check_file_names(f'\t.file\t1 "/{"h" * (ASPSX_FILE_NAME_LIMIT - 2)}.h"\r\n'.encode())
        with self.assertRaisesRegex(ValueError, 'records at most 94'):
            check_file_names(f'\t.file\t1 "{fits}x"\n'.encode())
        # Not only the first directive: every file switch names a full path.
        with self.assertRaisesRegex(ValueError, 'records at most'):
            check_file_names(f'\t.file\t1 "a.c"\n\t.loc\t1 3\n\t.file\t1 "{"f/" * 48}x.c"\n'
                             .encode())
        with self.assertRaisesRegex(ValueError, 'records at most'):
            check_file_names(f'\t.file\t1 "/{"h" * (ASPSX_FILE_NAME_LIMIT - 1)}.h"\n'.encode())

    def test_native_file_numbers_become_one(self) -> None:
        text = (b'\t.file\t1 "src/units/game/w.c"\n\t.file\t2 "src/game/x.c"\n\t.loc\t2 4\n'
                b'\t.word\t2\n\t.file\t13 "src/game/y.c"\r\n\t.loc\t13 7\r\n')
        self.assertEqual(single_file_number(text),
                         b'\t.file\t1 "src/units/game/w.c"\n\t.file\t1 "src/game/x.c"\n'
                         b'\t.loc\t1 4\n\t.word\t2\n\t.file\t1 "src/game/y.c"\r\n\t.loc\t1 7\r\n')


class CompileTests(unittest.TestCase):
    def test_preprocessor_command_spells_the_source_relative(self) -> None:
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            command = preprocessor_command(root / 'src/units/game/x.c', compiler='gcc260r-native',
                                           include_dirs=(root / 'include',), defines=('KF',),
                                           cwd=root)
            classic = preprocessor_command(root / 'src/x.c', compiler='gcc257-native',
                                           include_dirs=(), cwd=root)
        self.assertEqual(command[:4], ['cpppsx-260', '-lang-c', '-undef', '-nostdinc'])
        self.assertEqual(command[-2:], ['-DKF', 'src/units/game/x.c'])
        self.assertIn('-D__CHAR_UNSIGNED__', command)
        self.assertEqual(len([a for a in command if a.startswith('-D')]),
                         len(SONY_DRIVER_DEFINES) + 1)
        self.assertEqual(classic, ['cpppsx-257', '-lang-c', '-undef', '-nostdinc', 'src/x.c'])

    def _compile(self, assembly: bytes) -> tuple[list[list[str]], bytes, bytes]:
        calls = []

        def run(arguments, *, environment=None):
            calls.append(arguments)
            if arguments[0].startswith('cpp'):
                return (b'# 1 "src/units/game/x.c"\n'
                        b'# 1 "src/units/game/../../game/y.c" 1\nint y;\n')
            Path(arguments[-1]).write_bytes(assembly)
            return b''

        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            compile_c(root / 'x.c', root, 'UNIT', compiler='gcc260r-native', optimization='O2',
                      small_data=8, include_dirs=(), run=run)
            return calls, (root / 'UNIT.I').read_bytes(), (root / 'UNIT.S').read_bytes()

    def test_compile_c_normalizes_markers_and_renumbers_files(self) -> None:
        calls, preprocessed, assembly = self._compile(
            b'\t.file\t1 "src/units/game/x.c"\n\t.file\t2 "src/game/y.c"\n\t.loc\t2 1\n')
        self.assertEqual(preprocessed, b'# 1 "src/units/game/x.c"\n# 1 "src/game/y.c" 1\nint y;\n')
        self.assertEqual(assembly, b'\t.file\t1 "src/units/game/x.c"\r\n'
                                   b'\t.file\t1 "src/game/y.c"\r\n\t.loc\t1 1\r\n')
        self.assertEqual(len(calls), 2)

    def test_compile_c_refuses_a_name_aspsx_cannot_record(self) -> None:
        with self.assertRaisesRegex(ValueError, 'records at most'):
            self._compile(f'\t.file\t1 "src/{"long/" * 20}x.c"\n'.encode())


@unittest.skipUnless(shutil.which('cpppsx-260') and shutil.which('cc1psx-260r')
                     and shutil.which('dosbox-x') and os.environ.get('PSYQ_ASPSX'),
                     'requires cpppsx-260, cc1psx-260r, DOSBox-X and ASPSX 2.21')
class NativeFragmentTests(unittest.TestCase):
    def test_wrapper_with_nested_fragments_assembles(self) -> None:
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            (root / 'src/units/game').mkdir(parents=True)
            (root / 'src/game/sub').mkdir(parents=True)
            wrapper = root / 'src/units/game/w.c'
            wrapper.write_text('int before(int x) { return x + 1; }\n'
                               '#include "../../game/sub/frag.c"\n'
                               'int after(int x) { return frag(x) + 3; }\n')
            (root / 'src/game/sub/frag.c').write_text('int frag(int x) { return before(x) * 2; }\n')
            build = root / 'build'
            build.mkdir()
            cwd = Path.cwd()
            os.chdir(root)
            try:
                compile_c(wrapper, build, 'UNIT', compiler='gcc260r-native', optimization='O2',
                          small_data=8, include_dirs=())
            finally:
                os.chdir(cwd)
            assembly = (build / 'UNIT.S').read_text()
            self.assertEqual(re.findall(r'\.file\s+(\d+)\s+"([^"]+)"', assembly),
                             [('1', 'src/units/game/w.c'), ('1', 'src/game/sub/frag.c'),
                              ('1', 'src/units/game/w.c')])
            obj = read(assemble_many(build, ('UNIT',), 8)['UNIT'])
            self.assertEqual(sorted(obj.functions), ['after', 'before', 'frag'])
            self.assertIn(b'C:\\SRC\\GAME\\SUB\\FRAG.C', (build / 'UNIT.OBJ').read_bytes())


if __name__ == '__main__':
    unittest.main()
