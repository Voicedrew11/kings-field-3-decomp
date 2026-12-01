"""`kf layout trim-includes`: drop the header includes a fragment does not use.

A fragment (``scripts/kf/fragments.py``) starts with the headers it was cut
with: for a split unit's fragment, the subset of the wrapper's header list
stage 3 copied in. In the unit build those lines expand to nothing (the
wrapper already included the guarded header), so the token check alone cannot
say whether the fragment needs them. Two questions decide a line:

*Used* (Clang, per including unit): the unit is parsed as ``kf literals``
parses it (retail C flags, the unit's defines, detailed preprocessing record).
Every name a header provides is indexed by the file declaring it: functions,
variables, typedefs, struct/union/enum tags, enum constants and macros (a
guarded header is entered once, so a declaration's file is its header). The
fragment's identifiers are the ones it spells outside comments, literals and
``#include`` lines, closed under the bodies of the macros it uses (a
``NEW_PRIM`` use needs ``world_state``'s header too). A header line is used
when one of them is declared in that header, or in a header it includes that
the fragment does not list itself. A shared fragment is used if any including
unit uses it.

*Neutral* (the token check): removing the line leaves every including unit's
normalized token stream (``kf layout normalize``) unchanged, tried on a
scratch copy of the tree, all unused lines of a fragment at once and, failing
that, one by one. A neutral line cannot change what cc1 reads.

By default only unused neutral lines go, so ``kf layout verify`` still holds
afterwards. ``--effective`` also drops unused lines that do bring tokens (the
fragment's real includes, as in a moved-whole unit); that changes the
declarations cc1 sees and needs the full build gate (image hashes,
per-function scores, no new cc1 warnings). It is a lead, not a result: the
usage test sees neither the names a nested fragment (a map body several
overlays include) needs from its includer's headers nor the types a kept
header needs from a dropped one; run over Shadow Tower's reorganised tree,
which this tool comes from, it left 73 of 219 units failing to compile.
"""

from __future__ import annotations

import concurrent.futures
import multiprocessing
import os
import re
import shutil
import sys
import tempfile
from dataclasses import dataclass, field
from pathlib import Path

from scripts.kf.fragments import fragment_include, inclusions
from scripts.kf.manifest import Manifest, Unit, load as load_manifest
from scripts.kf.paths import REPO

INCLUDE_LINE_RE = re.compile(r'^\s*#\s*include\s*([<"])([^>"\n]+)[>"]')
IDENTIFIER_RE = re.compile(r"[A-Za-z_][A-Za-z0-9_]*")
# Comments, string and character literals: spelled, but they name nothing.
LEXICAL_NOISE_RE = re.compile(
    r'/\*.*?\*/|//[^\n]*|"(?:[^"\\\n]|\\.)*"|\'(?:[^\'\\\n]|\\.)*\'', re.S)


@dataclass(frozen=True)
class IncludeLine:
    fragment: str  # checkout-relative
    line: int      # 1-based
    quote: str
    name: str


@dataclass
class LineVerdict:
    used: bool = False
    header: str = ""
    name: str = ""
    units: list[str] = field(default_factory=list)


def header_lines(text: str, fragment: str) -> list[IncludeLine]:
    """The fragment's header include lines (fragment includes excluded)."""
    found = []
    for number, line in enumerate(text.splitlines(), 1):
        match = INCLUDE_LINE_RE.match(line)
        if match and fragment_include(line) is None:
            found.append(IncludeLine(fragment, number, match[1], match[2]))
    return found


def spelled_identifiers(text: str) -> set[str]:
    """Identifiers outside comments, literals and #include lines."""
    text = LEXICAL_NOISE_RE.sub(" ", text)
    lines = [line for line in text.splitlines() if not INCLUDE_LINE_RE.match(line)]
    return set(IDENTIFIER_RE.findall("\n".join(lines)))


def include_dirs(repo: Path) -> tuple[Path, ...]:
    directories = [repo / "include", repo / "vendor/include"]
    if os.environ.get("PSYQ_INCLUDE"):
        directories.append(Path(os.environ["PSYQ_INCLUDE"]))
    return tuple(directories)


def resolve_header(quote: str, name: str, including: Path, directories) -> Path | None:
    candidates = ([including.parent] if quote == '"' else []) + list(directories)
    for directory in candidates:
        path = directory / name
        if path.is_file():
            return path.resolve()
    return None


class HeaderGraph:
    """Which headers a header includes, by its own #include lines."""

    def __init__(self, directories) -> None:
        self.directories = directories
        self.direct: dict[Path, tuple[Path, ...]] = {}

    def includes(self, header: Path) -> tuple[Path, ...]:
        if header not in self.direct:
            try:
                text = header.read_text(encoding="latin-1")
            except OSError:
                text = ""
            found = []
            for line in text.splitlines():
                match = INCLUDE_LINE_RE.match(line)
                if match:
                    path = resolve_header(match[1], match[2], header, self.directories)
                    if path is not None:
                        found.append(path)
            self.direct[header] = tuple(found)
        return self.direct[header]

    def reach(self, header: Path, stop: set[Path]) -> set[Path]:
        """HEADER and what it includes, not descending into STOP headers."""
        seen = {header}
        work = [header]
        while work:
            for child in self.includes(work.pop()):
                if child not in seen and child not in stop:
                    seen.add(child)
                    work.append(child)
        return seen


def clang_arguments(unit: Unit, repo: Path, sdk: Path) -> list[str]:
    from scripts.kf.clangd import FLAGS, MODES

    return [*MODES["retail"], *FLAGS, "-Wno-unknown-warning-option",
            "-I", str(repo / "include"), "-I", str(repo / "vendor/include"),
            "-isystem", str(sdk), *(f"-D{define}" for define in unit.defines)]


DECLARATION_KINDS = ("CXCursor_FunctionDecl", "CXCursor_VarDecl", "CXCursor_TypedefDecl",
                     "CXCursor_StructDecl", "CXCursor_UnionDecl", "CXCursor_EnumDecl",
                     "CXCursor_EnumConstantDecl", "CXCursor_MacroDefinition")
NESTING_KINDS = ("CXCursor_StructDecl", "CXCursor_UnionDecl", "CXCursor_EnumDecl")


def _reader(repo: Path):
    def read(path: str) -> str | None:
        file = repo / path
        return file.read_text(encoding="utf-8") if file.is_file() else None
    return read


def analyse_unit(unit: Unit, repo: Path, sdk: Path) -> dict[tuple[str, int], LineVerdict]:
    """Used/unused for every header include line of the fragments UNIT reaches."""
    from pylibclang import cindex  # type: ignore[import-not-found]

    ck = cindex.CursorKind
    declaration_kinds = {getattr(ck, name) for name in DECLARATION_KINDS}
    nesting_kinds = {getattr(ck, name) for name in NESTING_KINDS}
    macro_kind = ck.CXCursor_MacroDefinition
    tu = cindex.Index.create().parse(
        str((repo / unit.source).resolve()), args=clang_arguments(unit, repo, sdk),
        options=cindex.TranslationUnit.PARSE_DETAILED_PROCESSING_RECORD)

    names: dict[str, set[Path]] = {}
    macro_bodies: dict[str, set[str]] = {}

    def index(cursor) -> None:
        for child in cursor.get_children():
            location = child.location
            if child.kind in declaration_kinds and child.spelling and location.file:
                names.setdefault(child.spelling, set()).add(Path(location.file.name).resolve())
                if child.kind == macro_kind:
                    body = {token.spelling for token in list(child.get_tokens())[1:]}
                    macro_bodies.setdefault(child.spelling, set()).update(
                        name for name in body if IDENTIFIER_RE.fullmatch(name))
            if child.kind in nesting_kinds:
                index(child)

    index(tu.cursor)
    directories = include_dirs(repo)
    graph = HeaderGraph(directories)
    read = _reader(repo)
    verdicts: dict[tuple[str, int], LineVerdict] = {}
    for inclusion in inclusions(unit.source, read):
        fragment = inclusion.fragment
        path = (repo / fragment).resolve()
        text = read(fragment) or ""
        lines = header_lines(text, fragment)
        identifiers = spelled_identifiers(text)
        work = [name for name in identifiers if name in macro_bodies]
        while work:
            for name in macro_bodies[work.pop()] - identifiers:
                identifiers.add(name)
                if name in macro_bodies:
                    work.append(name)
        used_files = {file for name in identifiers for file in names.get(name, ())}
        resolved = {line: resolve_header(line.quote, line.name, path, directories)
                    for line in lines}
        listed = {header for header in resolved.values() if header is not None}
        for line in lines:
            header = resolved[line]
            verdict = LineVerdict(header=str(header or line.name), name=line.name,
                                  units=[unit.unit])
            # An unresolvable header is kept.
            verdict.used = header is None or bool(
                graph.reach(header, listed - {header}) & used_files)
            verdicts[(fragment, line.line)] = verdict
    return verdicts


def _analyse(arguments: tuple[Unit, Path, Path]):
    unit, repo, sdk = arguments
    try:
        return unit.unit, analyse_unit(unit, repo, sdk), None
    except Exception as error:  # noqa: BLE001 - reported per unit
        return unit.unit, {}, f"{type(error).__name__}: {error}"


def usage(manifest: Manifest, repo: Path, *, units: list[str] | None = None,
          jobs: int = os.cpu_count() or 1,
          ) -> tuple[dict[tuple[str, int], LineVerdict], list[str]]:
    """Every including unit's verdicts merged per fragment line (used anywhere wins)."""
    sdk_value = os.environ.get("PSYQ_INCLUDE")
    if not sdk_value:
        raise ValueError("trim-includes requires PSYQ_INCLUDE; enter nix develop")
    work = [(unit, repo, Path(sdk_value)) for unit in manifest.units
            if manifest.profiles[unit.profile].language == "c"
            and (not units or unit.unit in units)]
    if jobs <= 1 or len(work) <= 1:
        results = [_analyse(item) for item in work]
    else:
        with concurrent.futures.ProcessPoolExecutor(
                max_workers=jobs, mp_context=multiprocessing.get_context("fork")) as pool:
            results = list(pool.map(_analyse, work))
    merged: dict[tuple[str, int], LineVerdict] = {}
    errors = []
    for name, verdicts, error in results:
        if error:
            errors.append(f"{name}: {error}")
        for key, verdict in verdicts.items():
            previous = merged.get(key)
            if previous is None:
                merged[key] = verdict
            else:
                previous.used = previous.used or verdict.used
                previous.units += verdict.units
    return merged, errors


def remove_lines(text: str, lines) -> str:
    drop = set(lines)
    return "".join(line for number, line in enumerate(text.splitlines(keepends=True), 1)
                   if number not in drop)


def scratch_tree(repo: Path, target: Path) -> Path:
    """Copy what preprocessing reads (src, include, vendor/include, units.toml)."""
    for part in ("src", "include", "vendor/include"):
        if (repo / part).is_dir():
            shutil.copytree(repo / part, target / part, symlinks=True)
    (target / "config").mkdir()
    shutil.copy2(repo / "config/units.toml", target / "config/units.toml")
    return target


class TokenCheck:
    """Whether a fragment edit leaves its including units' token streams alone."""

    def __init__(self, tree: Path, units: dict[str, object]) -> None:
        from scripts.kf.layout import normalize, preprocess, token_digest

        self.tree, self.units = tree, units
        self._normalize, self._preprocess, self._digest = normalize, preprocess, token_digest
        self.baseline: dict[str, str] = {}

    def digest(self, name: str) -> str:
        unit = self.units[name]
        return self._digest([token.text for token in
                             self._normalize(self._preprocess(self.tree, unit))])

    def neutral(self, fragment: str, text: str, lines, including: list[str]) -> bool:
        for name in including:
            if name not in self.baseline:
                self.baseline[name] = self.digest(name)
        path = self.tree / fragment
        path.write_text(remove_lines(text, lines), encoding="utf-8")
        try:
            return all(self.digest(name) == self.baseline[name] for name in including)
        finally:
            path.write_text(text, encoding="utf-8")

    def neutral_subset(self, fragment: str, lines: list[int], including: list[str]) -> list[int]:
        """All of LINES when removing them together is neutral, else the greedy
        neutral subset in line order."""
        text = (self.tree / fragment).read_text(encoding="utf-8")
        if self.neutral(fragment, text, lines, including):
            return list(lines)
        accepted: list[int] = []
        for line in lines:
            if self.neutral(fragment, text, [*accepted, line], including):
                accepted.append(line)
        return accepted


def run(*, repo: Path = REPO, units: list[str] | None = None,
        fragments: list[str] | None = None, effective: bool = False, check: bool = False,
        jobs: int = os.cpu_count() or 1, manifest: Manifest | None = None) -> int:
    from scripts.kf.layout import read_units

    repo = repo.resolve()
    verdicts, errors = usage(manifest or load_manifest(), repo, units=units, jobs=jobs)
    for error in errors:
        print(f"[trim-includes] {error}", file=sys.stderr)
    if errors:
        return 1
    unused: dict[str, list[int]] = {}
    for (fragment, line), verdict in sorted(verdicts.items()):
        if not verdict.used and (not fragments or fragment in fragments):
            unused.setdefault(fragment, []).append(line)
    drops: dict[str, list[int]] = {}
    kept = 0
    if effective:
        drops = unused
    else:
        specs = {unit.name: unit for unit in read_units(repo)}
        with tempfile.TemporaryDirectory(prefix="kf-trim-") as scratch:
            checker = TokenCheck(scratch_tree(repo, Path(scratch)), specs)
            for fragment, lines in unused.items():
                including = sorted({name for line in lines
                                    for name in verdicts[(fragment, line)].units})
                accepted = checker.neutral_subset(fragment, lines, including)
                kept += len(lines) - len(accepted)
                if accepted:
                    drops[fragment] = accepted
    for fragment, lines in drops.items():
        names = ", ".join(verdicts[(fragment, line)].name for line in lines)
        print(f"[trim-includes] {fragment}: {len(lines)} unused ({names})")
        if not check:
            path = repo / fragment
            path.write_text(remove_lines(path.read_text(encoding="utf-8"), lines),
                            encoding="utf-8")
    total = sum(len(lines) for lines in drops.values())
    checked = len({key[0] for key in verdicts if not fragments or key[0] in fragments})
    verb = "would drop" if check else "dropped"
    note = "" if effective else (f"; {kept} unused line(s) that bring tokens kept "
                                 "(--effective drops them)")
    print(f"[trim-includes] {verb} {total} include line(s) in {len(drops)} of {checked} "
          f"fragment(s){note}")
    return 1 if check and total else 0
