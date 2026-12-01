"""The shared compiler and native SDK assembler used by every source build."""

from __future__ import annotations

import hashlib
import os
from pathlib import Path
import posixpath
import re
import shutil
import struct
import subprocess

C_COMPILERS = {
    # Sony's GNU C 2.60 CC1PSX.EXE ("GNU C 2.6.0 [AL 1.1, MM 40]") runs under
    # DOSBox; the Decompals 2.6.0 rebuild preprocesses and answers the
    # source-size probe, both optimizer-independent.
    "gcc260-sony": ("cpppsx-260", "cc1psx-260"),
    "gcc257-native": ("cpppsx-257", "cc1psx-257"),
    "gcc260-native": ("cpppsx-260", "cc1psx-260"),
    # GNU C 2.6.0 built from source with FSF's 1994-08-07 reload change
    # (nix/gcc260r.nix): the GAME units' compiler, a reconstructed revision.
    "gcc260r-native": ("cpppsx-260", "cc1psx-260r"),
    # The kit's extensionless CC1PSX (GCC 2.4.1) runs under DOSBox. Its
    # preprocessing and the source-size probe use the native 2.5.7 pair: both
    # are optimizer-independent and see the same headers and MIPS ABI.
    "gcc241-kit": ("cpppsx-257", "cc1psx-257"),
}
DOS_C_COMPILERS = frozenset({"gcc260-sony", "gcc241-kit"})
# The Psy-Q CCPSX 1.17 driver's preprocessor definitions for C with -O.
SONY_DRIVER_DEFINES = ('mips', '__mips__', '__mips', 'psx', '__psx__', '__psx',
                       '__EXTENSIONS__', '_MIPSEL', '__CHAR_UNSIGNED__',
                       '_LANGUAGE_C', 'LANGUAGE_C', '__OPTIMIZE__')
# The Runtime Library 3.3 CD's assembler: it reproduces the retail div/rem
# expansion and `li` -> `ori` with no hazard nop where 2.30 and 2.34 add one.
ASPSX_VERSION = '2.21'


def aspsx_command(stem: str, small_data: int) -> str:
    return f'aspsx -g -G{small_data} -o {stem}.OBJ {stem}.S > {stem}.TXT'


# Runtime Library 3.3 INLINE.H writes each GTE operation as placeholder words
# (`.word 0x0000007f`: below 0x2000 with SPECIAL funct 0x3e or 0x3f, which no
# R3000 instruction uses) that Sony's DMPSX 2.03 rewrites in the assembled
# object, from INLINE.TBL, into the COP2 transfers and commands. Objects
# without such words are never given to DMPSX.
GTE_WORD = re.compile(rb'(?m)^\s*\.word\s+0x([0-9a-fA-F]+)\s*$')


def gte_placeholder(value: int) -> bool:
    return value < 0x2000 and value & 0x3e == 0x3e


def uses_gte_inline(assembly: bytes) -> bool:
    return any(gte_placeholder(int(match.group(1), 16)) for match in GTE_WORD.finditer(assembly))


def dmpsx_commands(stem: str) -> list[str]:
    # The copy keeps ASPSX's object for dmpsx_verified.
    return [f'copy {stem}.OBJ {stem}.ASP > NUL', f'dmpsx {stem}.OBJ -b > {stem}.DMP']


def stage_dmpsx(root: Path) -> None:
    tool = Path(os.environ['PSYQ_DMPSX'])
    shutil.copyfile(tool, root / 'DMPSX.EXE')
    shutil.copyfile(tool.with_name('INLINE.TBL'), root / 'INLINE.TBL')


def dmpsx_verified(root: Path, stem: str) -> None:
    """Require DMPSX to have changed only GTE placeholder words of the object."""
    log = (root / (stem + '.DMP')).read_text(errors='replace')
    before, after = (root / (stem + '.ASP')).read_bytes(), (root / (stem + '.OBJ')).read_bytes()
    if 'DMPSX version' not in log or len(before) != len(after) or before == after:
        raise RuntimeError(f'{stem}: DMPSX rewrote no GTE placeholder: {log.strip()}')
    covered = set()
    for index in range(len(before)):
        if before[index] == after[index] or index in covered:
            continue
        for start in range(max(index - 3, 0), index + 1):
            word = before[start:start + 4]
            if len(word) == 4 and gte_placeholder(int.from_bytes(word, 'little')):
                covered.update(range(start, start + 4))
                break
        else:
            raise RuntimeError(f'{stem}: DMPSX changed object byte {index:#x} outside a GTE word')


def run_command(arguments, *, environment=None):
    result = subprocess.run(arguments, capture_output=True, env=environment, check=False)
    if result.returncode:
        detail = (result.stderr or result.stdout).decode(errors="replace")
        raise RuntimeError(f"command failed ({result.returncode}): {detail}")
    return result.stdout


# Real-mode hardware interrupts push their frames onto the running program's
# stack, so stack bytes a DOS tool never initializes depend on where the timer
# IRQ landed. CPE2X copies such bytes into the reserved EXE header words
# (offsets 8..9 change with the emulated CPU rate). `cycles=max` retunes the
# rate from host load, which made those bytes vary between builds; a fixed
# rate ties the IRQ schedule to the executed instruction count instead.
DOS_CYCLES = 'fixed 100000'


def dos_run(root: Path, commands: list[str], phase: str, settings: tuple[str, ...] = ()) -> None:
    batch = phase.upper() + '.BAT'
    (root / batch).write_bytes(('\r\n'.join(commands) + '\r\n').encode('ascii'))
    environment = dict(os.environ, SDL_VIDEODRIVER='dummy', SDL_AUDIODRIVER='dummy',
                       XDG_CONFIG_HOME=str(root / 'dosbox-config'))
    configuration = [argument for setting in settings for argument in ('-set', setting)]
    result = subprocess.run(['dosbox-x', '-silent', '-fastlaunch', '-set', 'sdl output=surface',
                             '-set', f'cpu cycles={DOS_CYCLES}', *configuration,
                             '-c', f'mount c "{root}"', '-c', 'c:', '-c', batch, '-exit'],
                            cwd=root, env=environment, capture_output=True, timeout=600)
    (root / (phase + '-dosbox.log')).write_bytes(result.stdout + result.stderr)
    if result.returncode:
        raise RuntimeError(f'DOSBox failed during {phase}: {result.returncode}')


def tool_succeeded(root: Path, log: str, product: str, magic: bytes) -> None:
    transcript = (root / log).read_text(errors='replace')
    if not re.search(r'(?m)^0 error\(s\)', transcript):
        errors = [line.strip() for line in transcript.splitlines() if 'Error' in line]
        detail = errors[0] if errors else next(iter(transcript.strip().splitlines()), 'no diagnostic output')
        raise RuntimeError(f'{log}: {len(errors)} native tool errors; first: {detail}')
    path = root / product
    if not path.is_file() or not path.read_bytes().startswith(magic):
        raise RuntimeError(f'{log}: native tool produced no valid {product}')


def dos_text(path: Path) -> None:
    # The DOS reader needs CRLF. No directives, instructions or literals change.
    path.write_bytes(path.read_bytes().replace(b'\r\n', b'\n').replace(b'\n', b'\r\n'))


# A cpp line marker and its file name: `# 12 "src/units/game/../../game/x.c" 2`.
LINE_MARKER_RE = re.compile(rb'^(#[ \t]*(?:line[ \t]+)?[0-9]+[ \t]+")((?:[^"\\\n]|\\.)*)(")', re.M)
# A cc1 debug file directive: `.file 3 "src/game/x.c"`.
FILE_DIRECTIVE_RE = re.compile(rb'(?m)^[ \t]*\.file[ \t]+[0-9]+[ \t]+"((?:[^"\\\n]|\\.)*)"')


def normalize_line_markers(preprocessed: bytes) -> bytes:
    """Spell the file name of every cpp line marker without `.`/`..` steps.

    cc1 copies these names into the assembly's `.file` directives, which are
    debug information only: ASPSX writes them to the object's debug records,
    and PSYLINK sends those to the .SYM file, never into a linked image. A
    fragment a unit wrapper reaches through `#include "../../game/x.c"` would
    otherwise be named `src/units/game/../../game/x.c`; the normalized
    `src/game/x.c` keeps the names short (see ASPSX_FILE_NAME_LIMIT). Every
    other byte of the preprocessed text stays as cpp wrote it.
    """
    def normal(match: re.Match[bytes]) -> bytes:
        name = match.group(2)
        if not name:
            return match.group(0)
        spelled = posixpath.normpath(name.decode('latin-1')).encode('latin-1')
        return match.group(1) + spelled + match.group(3)

    return LINE_MARKER_RE.sub(normal, preprocessed)


def single_file_number(assembly: bytes) -> bytes:
    """Give every `.file`/`.loc` directive file number 1, as Sony's CC1PSX does.

    The native cc1psx ports number each source file they enter (a header
    holding a function body, an included fragment: 2, 3, ...); ASPSX 2.21
    rejects every number but 1 ("Errors during pass 1"). A new `.file 1`
    directive at each switch still names the file, so ASPSX records the same
    debug names: probed, the renumbered cc1psx-260r object of a wrapper with
    nested fragments is byte-identical to DOS CC1PSX 2.60's. Debug
    directives never change code, data or relocations.
    """
    return re.sub(rb'(?m)^(\s*\.(?:file|loc)\s+)\d+', rb'\g<1>1', assembly)


# ASPSX 2.21 records each `.file` name in the object's debug records as the DOS
# canonical path `C:\NAME` (upper case, backslashes, `.`/`..` resolved, a
# leading `/` dropped) behind a one-byte length. Probed 2026-12-01 under
# DOSBox-X with names of 20..1000 characters (kf3-decomp layout stage 1):
# up to 94 canonical characters (97 recorded bytes) the object's code, data,
# relocations, symbols and function records equal a short-name control; from
# 95 the length byte still counts the whole name but only 97 bytes of it are
# copied (the rest is NUL and stale buffer), so the object is malformed
# (lnk.read rejects it); from 253 the length byte wraps; from about 700 ASPSX
# crashes with a DOS extender register dump and writes no object. It never
# hangs. Both KF3 compilers (DOS CC1PSX 2.60 and the native cc1psx-260r) write
# the full marker name into a `.file` directive at the start and before every
# function whose file differs from the previous one (a unit source, a
# fragment, or a header holding a function body), never a basename, so every
# name that reaches the assembly is bounded in full.
ASPSX_FILE_NAME_LIMIT = 94


def aspsx_file_name(name: str) -> str:
    """The part of a `.file` name ASPSX 2.21 records after `C:\\` (its canonical path)."""
    return posixpath.normpath(name.replace('\\', '/')).lstrip('/')


def check_file_names(assembly: bytes) -> None:
    """Refuse an assembly naming a file ASPSX cannot record (ASPSX_FILE_NAME_LIMIT)."""
    for match in FILE_DIRECTIVE_RE.finditer(assembly):
        name = match.group(1).decode('latin-1')
        recorded = aspsx_file_name(name)
        if len(recorded) > ASPSX_FILE_NAME_LIMIT:
            raise ValueError(f'{name}: {len(recorded)} characters; ASPSX {ASPSX_VERSION} records '
                             f'at most {ASPSX_FILE_NAME_LIMIT} per file name (shorten the path '
                             'or build from a shallower directory)')


def preprocessor_command(source: Path, *, compiler: str, include_dirs: tuple[Path, ...],
                         defines: tuple[str, ...] = (), cwd: Path | None = None) -> list[str]:
    """The cpp invocation for one C source (`kf layout` preprocesses the same way)."""
    cpp = C_COMPILERS[compiler][0]
    includes = [argument for path in include_dirs for argument in ('-I', str(Path(path).resolve()))]
    driver = SONY_DRIVER_DEFINES if compiler in ('gcc260-sony', 'gcc260r-native') else ()
    # The name becomes the assembly's `.file`; long names break ASPSX
    # (ASPSX_FILE_NAME_LIMIT), so a checkout-relative spelling keeps deep
    # worktrees buildable.
    return [cpp, '-lang-c', '-undef', '-nostdinc', *includes,
            *(f'-D{value}' for value in (*driver, *defines)),
            os.path.relpath(Path(source).resolve(), cwd if cwd is not None else Path.cwd())]


def compile_c(source: Path, root: Path, stem: str, *, compiler: str,
              optimization: str, small_data: int, include_dirs: tuple[Path, ...],
              cc1_flags: tuple[str, ...] = (), defines: tuple[str, ...] = (),
              cc1_override: Path | None = None,
              environment: dict[str, str] | None = None, run=run_command) -> dict:
    cc1 = C_COMPILERS[compiler][1]
    preprocessed, assembly = root / (stem + '.I'), root / (stem + '.S')
    cpp_command = preprocessor_command(source, compiler=compiler, include_dirs=include_dirs,
                                       defines=defines)
    preprocessed.write_bytes(normalize_line_markers(run(cpp_command)))
    cc1_command = [str(cc1_override) if cc1_override else cc1, '-quiet', '-g', f'-{optimization}',
                   f'-G{small_data}', *cc1_flags, str(preprocessed), '-o', str(assembly)]
    probe = {}
    if compiler in DOS_C_COMPILERS:
        if cc1_override is not None:
            raise ValueError(f'{compiler} has no cc1 override')
        if compiler == 'gcc260-sony':
            shutil.copyfile(os.environ['PSYQ_CC1PSX'], root / 'CC1.EXE')
        else:
            stage_kit_gcc241(root / 'CC1.EXE')
        assembly.unlink(missing_ok=True)
        dos_command = ['CC1', '-quiet', '-g', f'-{optimization}', f'-G{small_data}', *cc1_flags,
                       preprocessed.name, '-o', assembly.name]
        dos_run(root, [' '.join([*dos_command, '>', stem + '.CC1'])], 'cc1')
        if not assembly.is_file() or not assembly.stat().st_size:
            log = root / (stem + '.CC1')
            detail = log.read_text(errors='replace').strip() if log.is_file() else ''
            raise RuntimeError(f'{compiler} CC1PSX produced no assembly: {detail or "no output"}')
        probe = {'size_probe_command': cc1_command}
        cc1_command = dos_command
    else:
        run(cc1_command, environment=environment)
    assembly.write_bytes(single_file_number(assembly.read_bytes()))
    check_file_names(assembly.read_bytes())
    dos_text(assembly)
    gte = uses_gte_inline(assembly.read_bytes())
    return {'object': stem + '.OBJ', 'assembly': stem + '.S', 'log': stem + '.TXT',
            'preprocessor_command': cpp_command, 'compiler_command': cc1_command, **probe,
            'assembler_command': aspsx_command(stem, small_data),
            **({'gte_commands': dmpsx_commands(stem)} if gte else {}),
            'assembly_sha256': hashlib.sha256(assembly.read_bytes()).hexdigest()}


def stage_kit_gcc241(target: Path) -> None:
    """Write the kit's GCC 2.4.1 cc1 as a stubbed DOS executable.

    The Psy-Q 3.0 kit ships CC1PSX 2.4.1 as a bare go32 COFF image beside
    the go32-stubbed 2.6.0 CC1PSX.EXE. Prefixing that stub to the 2.4.1 image
    makes it runnable under DOSBox; neither compiler image is modified.
    """
    compiler = Path(os.environ['PSYQ_SDK']) / 'COMPILER'
    stubbed = (compiler / 'CC1PSX.EXE').read_bytes()
    image = (compiler / 'CC1PSX').read_bytes()
    last_page_bytes, pages = struct.unpack_from('<HH', stubbed, 2)
    stub_size = pages * 512 - ((512 - last_page_bytes) if last_page_bytes else 0)
    i386_coff = b'\x4c\x01'
    if (stubbed[:2] != b'MZ' or stubbed[stub_size:stub_size + 2] != i386_coff
            or image[:2] != i386_coff):
        raise RuntimeError('unexpected kit CC1PSX layout; cannot stage GCC 2.4.1')
    target.write_bytes(stubbed[:stub_size] + image)


def compile_classic(source: Path, root: Path, stem: str, *, include_dirs: tuple[Path, ...],
                    defines: tuple[str, ...] = (), **options) -> dict:
    """Use GCC's original MIPS headers and the driver definitions they require."""
    if options.get('compiler') != 'gcc257-native':
        raise ValueError('classic requires GCC 2.5.7 and its original headers')
    headers = Path(os.environ['PSYQ_C_INCLUDE'])
    provenance = {name: hashlib.sha256((headers / name).read_bytes()).hexdigest()
                  for name in ('stdarg.h', 'va-mips.h')}
    # gcc.c supplies the version; config/mips/psx.h selects little-endian MIPS.
    driver_defines = ('__GNUC__=2', '__GNUC_MINOR__=5', '__mips__', '__MIPSEL__')
    result = compile_c(source, root, stem, include_dirs=(headers, *include_dirs),
                       defines=(*driver_defines, *defines), **options)
    return {**result, 'compiler_headers': provenance}


def assemble(root: Path, stem: str, small_data: int) -> bytes:
    return assemble_many(root, (stem,), small_data)[stem]


def assemble_many(root: Path, stems: tuple[str, ...], small_data: int) -> dict[str, bytes]:
    shutil.copyfile(os.environ['PSYQ_ASPSX'], root / 'ASPSX.EXE')
    commands, gte = [], []
    for stem in stems:
        dos_text(root / (stem + '.S'))
        (root / (stem + '.OBJ')).unlink(missing_ok=True)
        commands.append(aspsx_command(stem, small_data))
        if uses_gte_inline((root / (stem + '.S')).read_bytes()):
            commands.extend(dmpsx_commands(stem))
            gte.append(stem)
    if gte:
        stage_dmpsx(root)
    dos_run(root, commands, 'asm')
    for stem in stems:
        tool_succeeded(root, stem + '.TXT', stem + '.OBJ', b'LNK\x02')
        if stem in gte:
            dmpsx_verified(root, stem)
    return {stem: (root / (stem + '.OBJ')).read_bytes() for stem in stems}
