"""Source layout tool: token-identity snapshots and the units/ wrapper layout.

`kf layout` supports moving the unit sources into the subsystem tree without
changing a single compiled byte (the plan in kf3-decomp-notes/layout, after
Shadow Tower's reorganisation):

``snapshot [--ref REV]``
    Preprocess every unit of ``config/units.toml`` (at REV, or the working
    tree) exactly as the build does and store each unit's normalized token
    stream under ``build/layout/snapshot``.
``verify``
    Preprocess the working tree again and compare each unit's token stream
    with the snapshot; the first differing token is reported with the file and
    line it now comes from.
``apply UNITS_MAP.tsv [--units ...]``
    Move whole units (``git mv`` plus a thin wrapper in ``src/units/<image>/``),
    cut split units into ordered fragments at top-level declaration boundaries,
    write their wrappers, move the shared FDAT fragments (``src/fdat/shared``
    -> ``src/maps/common``), fix quoted include paths and rewrite
    ``config/units.toml`` sources. Idempotent, and it can run on a subset of
    rows.
``rewrite-paths UNITS_MAP.tsv``
    Rewrite citations of old source paths in comments, docs and the curated
    TSV evidence columns to the file that now holds the cited code, and
    respell the moved headers (``HEADER_FOLDERS``) everywhere, ``#include``
    lines included.
``trim-includes``
    Not implemented yet (stage 6); see `trim_includes`.

The KF3-specific facts (image directories, header homes, retired file names)
are the tables in the rewrite-paths section; the code reads only those tables.

Token normalization (what `snapshot` and `verify` compare)
----------------------------------------------------------
The preprocessed text (``cpp`` output, the ``.I`` file cc1 reads) is reduced
to its sequence of C preprocessing tokens:

1. Line markers (``# 12 "src/game/x.c" 2``, ``#line``) are dropped. They only
   tell cc1 which file and line the following text came from; with ``-g`` cc1
   turns them into ``.file``/``.loc`` debug directives, which ASPSX writes as
   debug records into the ``.OBJ`` and PSYLINK copies into the ``.SYM`` file,
   never into a linked image. Moving code between files changes exactly these.
2. Backslash-newline pairs are spliced (C translation phase 2; cpp already
   did this, so it is a no-op kept for robustness).
3. The text is split into identifiers, pp-numbers, string and character
   literals, and punctuators. Whitespace and newlines between tokens are
   dropped: the C grammar cc1 parses is defined on tokens. Every token is kept
   byte-for-byte as spelled (``0x10`` and ``16`` differ, escape spellings in
   literals differ), so a difference the compiler could see is never hidden.
4. Directive lines cpp passes through (``#pragma``, ``#ident``) are kept as
   one token each, with internal whitespace collapsed: they are
   line-delimited, so their extent must stay visible.

What the normalization deliberately ignores is therefore only the position of
code (file name and line number). The residual risk is GCC's line notes at
``-g`` influencing code generation; GCC treats them as notes that must not
change code, and the full-build hash gate (section 2 of the plan) remains the
final check after every stage.
"""

from __future__ import annotations

import argparse
import concurrent.futures
import gzip
import hashlib
import io
import json
import os
import posixpath
import re
import shutil
import subprocess
import sys
import tarfile
import tempfile
import tomllib
from dataclasses import dataclass, field
from pathlib import Path

from scripts.kf.model import (
    ADDRESS_AT_RE,
    C_ONLY_GUARD_RE,
    CLAIM_RE,
    DATA_AT_RE,
    RODATA_RE,
    SDATA_RE,
    _data_name,
    _function_name,
)
from scripts.kf.paths import REPO
from scripts.kf.retail import image_key
from scripts.psxbuild.sdk import preprocessor_command

DEFAULT_SNAPSHOT = Path("build/layout/snapshot")

# --------------------------------------------------------------------------
# Quoted includes
# --------------------------------------------------------------------------
# TODO(layout stage 1 merge): replace this block with
# `from scripts.kf.fragments import fragment_include` once the model/manifest
# part (scripts/kf/fragments.py, the one cpp include rule) is merged; the
# regex and both functions are copies of Shadow Tower's fragments.py.

# A quoted #include line as cpp reads it: after the name only blanks and
# comments may follow (`/* ... */`, `//`, or a block comment continued on the
# next line); cpp rejects any other trailing text.
_QUOTED_INCLUDE_LINE_RE = re.compile(
    r'^\s*#\s*include\s+"([^"\n]+)"\s*(?:/\*.*?\*/\s*)*(?:(?://|/\*).*)?$')
_FRAGMENT_SUFFIXES = (".c", ".inc")


def quoted_include(line: str) -> str | None:
    """The name a quoted ``#include`` line includes, or None."""
    match = _QUOTED_INCLUDE_LINE_RE.match(line)
    return match[1] if match else None


def fragment_include(line: str) -> str | None:
    """The name a quoted ``#include`` of a fragment (``.c``/``.inc``) includes,
    or None for any other line (headers included)."""
    name = quoted_include(line)
    return name if name is not None and name.endswith(_FRAGMENT_SUFFIXES) else None

# --------------------------------------------------------------------------
# Token normalization
# --------------------------------------------------------------------------

LINE_MARKER_RE = re.compile(r'^\s*#\s*(?:line\s+)?\d+(?:\s+"(?:[^"\\]|\\.)*"(?:\s+\d+)*)?\s*$')
TOKEN_RE = re.compile(
    r"""
    (?P<literal>[LuU]?"(?:[^"\\\n]|\\.)*"|[LuU]?'(?:[^'\\\n]|\\.)*')
  | (?P<number>\.?[0-9](?:[eEpP][+-]|[A-Za-z0-9_.])*)
  | (?P<identifier>[A-Za-z_$][A-Za-z0-9_$]*)
  | (?P<punctuator>\.\.\.|<<=|>>=|->|\+\+|--|<<|>>|<=|>=|==|!=|&&|\|\||[-+*/%&|^]=|\#\#
                   |[][(){};,.?:~!<>=+\-*/%&|^#\\@`])
  | (?P<space>\s+)
  | (?P<other>.)
    """,
    re.X,
)


@dataclass(frozen=True)
class Token:
    text: str
    path: str = ""
    line: int = 0


def normalize(preprocessed: str, *, origins: bool = False) -> list[Token]:
    """Return the normalized token stream of cpp output (see module docstring)."""
    text = preprocessed.replace("\\\r\n", "").replace("\\\n", "")
    tokens: list[Token] = []
    path, line = "", 0
    for raw in text.splitlines():
        marker = LINE_MARKER_RE.match(raw)
        if marker:
            if origins:
                found = re.search(r'(\d+)(?:\s+"((?:[^"\\]|\\.)*)")?', raw)
                line = int(found.group(1))
                if found.group(2) is not None:
                    path = posixpath.normpath(found.group(2))
            continue
        stripped = raw.strip()
        if stripped.startswith("#"):
            tokens.append(Token(" ".join(stripped.split()), path, line))
        else:
            for match in TOKEN_RE.finditer(raw):
                if match.lastgroup != "space":
                    tokens.append(Token(match.group(), path, line))
        line += 1
    return tokens


def token_digest(tokens: list[str]) -> str:
    return hashlib.sha256("\n".join(tokens).encode("utf-8")).hexdigest()


# --------------------------------------------------------------------------
# Units and preprocessing
# --------------------------------------------------------------------------


@dataclass(frozen=True)
class UnitSpec:
    name: str
    image: str
    source: str
    compiler: str
    defines: tuple[str, ...] = ()


def read_units(root: Path) -> list[UnitSpec]:
    """Units of ``config/units.toml`` with what preprocessing needs."""
    manifest = tomllib.loads((root / "config/units.toml").read_text(encoding="utf-8"))
    profiles = manifest.get("profiles", {})
    units = []
    for row in manifest.get("unit", []):
        profile = profiles[row["profile"]]
        units.append(UnitSpec(row["unit"], row["image"], row["source"], profile["compiler"],
                              tuple(row.get("defines", ()))))
    return units


def include_dirs(root: Path) -> tuple[Path, ...]:
    """The build's include path for a tree (graph.edge_compile's order)."""
    directories = [root / "include", root / "vendor/include"]
    if os.environ.get("PSYQ_INCLUDE"):
        directories.append(Path(os.environ["PSYQ_INCLUDE"]))
    return tuple(directories)


def preprocess(root: Path, unit: UnitSpec) -> str:
    """cpp output of one unit, with the build's exact preprocessor command."""
    command = preprocessor_command(root / unit.source, compiler=unit.compiler,
                                   include_dirs=include_dirs(root), defines=unit.defines, cwd=root)
    result = subprocess.run(command, cwd=root, capture_output=True, check=False)
    if result.returncode:
        detail = (result.stderr or result.stdout).decode(errors="replace").strip()
        raise RuntimeError(f"{unit.name}: preprocessing failed: {detail}")
    return result.stdout.decode("latin-1")


def _unit_tokens(root: Path, unit: UnitSpec) -> tuple[str, list[str]]:
    return unit.name, [token.text for token in normalize(preprocess(root, unit))]


def unit_token_streams(root: Path, units: list[UnitSpec], jobs: int) -> dict[str, list[str]]:
    if jobs <= 1:
        return dict(_unit_tokens(root, unit) for unit in units)
    with concurrent.futures.ProcessPoolExecutor(max_workers=jobs) as pool:
        futures = [pool.submit(_unit_tokens, root, unit) for unit in units]
        return dict(future.result() for future in futures)


# --------------------------------------------------------------------------
# snapshot / verify
# --------------------------------------------------------------------------


def _git(root: Path, *arguments: str, binary: bool = False):
    result = subprocess.run(["git", *arguments], cwd=root, capture_output=True, check=False)
    if result.returncode:
        raise RuntimeError(f"git {' '.join(arguments)}: "
                           f"{result.stderr.decode(errors='replace').strip()}")
    return result.stdout if binary else result.stdout.decode().strip()


def export_tree(root: Path, rev: str, target: Path) -> str:
    """Extract the sources a build reads at REV into TARGET; return the commit."""
    commit = _git(root, "rev-parse", "--verify", f"{rev}^{{commit}}")
    archive = _git(root, "archive", "--format=tar", commit, "--", "src", "include",
                   "vendor/include", "config/units.toml", binary=True)
    target.mkdir(parents=True, exist_ok=True)
    with tarfile.open(fileobj=io.BytesIO(archive)) as tar:
        if hasattr(tarfile, "data_filter"):
            tar.extractall(target, filter="data")
        else:  # pragma: no cover - Python < 3.12
            tar.extractall(target)
    return commit


def _tokens_path(directory: Path, unit: str) -> Path:
    return directory / "tokens" / f"{unit}.tok.gz"


def snapshot(root: Path = REPO, *, ref: str | None = None, out: Path | None = None,
             jobs: int = os.cpu_count() or 1, units: list[str] | None = None) -> int:
    out = (root / (out or DEFAULT_SNAPSHOT)).resolve()
    with tempfile.TemporaryDirectory(prefix="kf-layout-ref-") as scratch:
        tree, commit = root, None
        if ref is not None:
            tree = Path(scratch)
            commit = export_tree(root, ref, tree)
        selected = _select(read_units(tree), units)
        streams = unit_token_streams(tree, selected, jobs)
    if out.exists() and units is None:
        shutil.rmtree(out)
    (out / "tokens").mkdir(parents=True, exist_ok=True)
    index_path = out / "snapshot.json"
    index = (json.loads(index_path.read_text()) if units is not None and index_path.is_file()
             else {"units": {}})
    index.update({"ref": ref or "working tree", "commit": commit,
                  "normalization": "kf layout v1: line markers dropped, tokens verbatim"})
    for unit in selected:
        tokens = streams[unit.name]
        with gzip.open(_tokens_path(out, unit.name), "wt", encoding="utf-8") as handle:
            handle.write("\n".join(tokens))
        index["units"][unit.name] = {"source": unit.source, "tokens": len(tokens),
                                     "sha256": token_digest(tokens)}
    index_path.write_text(json.dumps(index, indent=1, sort_keys=True) + "\n")
    print(f"[layout] snapshot: {len(selected)} units of {ref or 'the working tree'}"
          f"{f' ({commit[:10]})' if commit else ''} -> {os.path.relpath(out, root)}")
    return 0


def _select(units: list[UnitSpec], names: list[str] | None) -> list[UnitSpec]:
    if not names:
        return units
    known = {unit.name for unit in units}
    missing = sorted(set(names) - known)
    if missing:
        raise ValueError(f"unknown unit(s): {', '.join(missing)}")
    return [unit for unit in units if unit.name in names]


def first_difference(expected: list[str], actual: list[Token]) -> int:
    for index, (left, right) in enumerate(zip(expected, actual)):
        if left != right.text:
            return index
    return min(len(expected), len(actual))


def _context(tokens: list[str], index: int, width: int = 6) -> str:
    before = tokens[max(0, index - width):index]
    focus = tokens[index] if index < len(tokens) else "<end>"
    after = tokens[index + 1:index + 1 + width]
    return " ".join([*before, f"[{focus}]", *after])


def verify(root: Path = REPO, *, snapshot_dir: Path | None = None,
           jobs: int = os.cpu_count() or 1, units: list[str] | None = None) -> int:
    directory = (root / (snapshot_dir or DEFAULT_SNAPSHOT)).resolve()
    index_path = directory / "snapshot.json"
    if not index_path.is_file():
        raise ValueError(f"no snapshot at {directory}; run `kf layout snapshot --ref REV` first")
    index = json.loads(index_path.read_text())
    expected = index["units"]
    current = _select(read_units(root), units)
    names = {unit.name for unit in current}
    missing = sorted(set(expected) - names) if not units else []
    new = sorted(names - set(expected))
    streams = unit_token_streams(root, [unit for unit in current if unit.name in expected], jobs)
    differing = []
    for unit in current:
        if unit.name not in expected:
            continue
        if token_digest(streams[unit.name]) == expected[unit.name]["sha256"]:
            continue
        differing.append(unit.name)
        with gzip.open(_tokens_path(directory, unit.name), "rt", encoding="utf-8") as handle:
            old = handle.read().split("\n")
        tokens = normalize(preprocess(root, unit), origins=True)
        at = first_difference(old, tokens)
        where = (f"{tokens[at].path}:{tokens[at].line}" if at < len(tokens)
                 else "end of the current stream")
        print(f"[layout] {unit.name}: first difference at token {at} ({where}); "
              f"{len(old)} tokens in the snapshot, {len(tokens)} now")
        print(f"    snapshot: {_context(old, at)}")
        print(f"    current : {_context([token.text for token in tokens], at)}")
    for name in missing:
        print(f"[layout] {name}: in the snapshot but no longer a unit")
    for name in new:
        print(f"[layout] {name}: a unit the snapshot does not have")
    label = index.get("commit") or index.get("ref")
    sys.stdout.flush()
    if differing or missing or new:
        print(f"[layout] verify FAILED against {label}: {len(differing)} differ, "
              f"{len(missing)} missing, {len(new)} new", file=sys.stderr)
        return 1
    print(f"[layout] verify OK: {len(current)} units token-identical to {label}")
    return 0


# --------------------------------------------------------------------------
# units_map.tsv
# --------------------------------------------------------------------------

FRAGMENT_RE = re.compile(
    r"^(\d+)\. (\S+) \[(\w+)@(0x[0-9a-fA-F]+) \.\. (\w+)@(0x[0-9a-fA-F]+); (\d+) fn(.*)\]$")


@dataclass(frozen=True)
class Fragment:
    path: str
    first: str
    last: str
    data: tuple[str, ...] = ()
    defines: tuple[str, ...] = ()
    shared: bool = False


@dataclass(frozen=True)
class MapRow:
    unit: str
    image: str
    old_source: str
    wrapper: str
    action: str  # moved | split (KF3 has no data-only placement units)
    fragments: tuple[Fragment, ...] = ()
    target: str = ""  # moved: the fragment path


@dataclass
class UnitsMap:
    rows: list[MapRow] = field(default_factory=list)
    # Fragments several units include, moved as they are (old -> new).
    shared: dict[str, str] = field(default_factory=dict)

    def by_unit(self) -> dict[str, MapRow]:
        return {row.unit: row for row in self.rows}

    def moves(self) -> dict[str, str]:
        """Every planned file move (old path -> new path), checkout-relative."""
        result = dict(self.shared)
        for row in self.rows:
            result[row.old_source] = row.target if row.action == "moved" else row.wrapper
        return result


def parse_fragment(text: str) -> Fragment:
    match = FRAGMENT_RE.match(text.strip())
    if match is None:
        raise ValueError(f"unreadable fragment entry: {text!r}")
    data: tuple[str, ...] = ()
    defines: tuple[str, ...] = ()
    shared = False
    for extra in (part.strip() for part in match.group(8).split(";") if part.strip()):
        if extra.startswith("data "):
            data = tuple(extra[5:].split(","))
        elif extra.startswith("defines "):
            defines = tuple(extra[8:].split(","))
        elif extra == "existing shared fragment":
            shared = True
    return Fragment(match.group(2), match.group(3), match.group(5), data, defines, shared)


def read_units_map(path: Path) -> UnitsMap:
    result = UnitsMap()
    header: list[str] | None = None
    for raw in path.read_text(encoding="utf-8").splitlines():
        if not raw.strip():
            continue
        if raw.startswith("#"):
            # `# src/fdat/shared/x.inc<TAB>-> src/maps/common/x.c`
            shared = re.match(r"^#\s+(\S+)\t->\s+(\S+)\s*$", raw)
            if shared and shared.group(2) == "delete":
                raise ValueError(f"{path}: {shared.group(1)}: KF3 has no orphan sources to "
                                 "delete")
            if shared:
                result.shared[shared.group(1)] = shared.group(2)
            continue
        cells = raw.split("\t")
        if header is None:
            header = cells
            continue
        row = dict(zip(header, cells))
        action = row["action"].split(":", 1)[0]
        if action == "split":
            fragments = tuple(parse_fragment(part)
                              for part in row["new_location_or_fragments"].split(" | "))
            result.rows.append(MapRow(row["unit"], row["image"], row["old_source"],
                                      row["new_wrapper"], "split", fragments))
        elif action == "moved":
            result.rows.append(MapRow(row["unit"], row["image"], row["old_source"],
                                      row["new_wrapper"], "moved",
                                      target=row["new_location_or_fragments"]))
        else:
            raise ValueError(f"{path}: unit {row['unit']}: unknown action {row['action']!r}")
    if header is None:
        raise ValueError(f"{path}: no header row")
    return result


# --------------------------------------------------------------------------
# Source scanning: top-level items of one unit file
# --------------------------------------------------------------------------

# Respelling a quoted include keeps whatever follows the name; which lines are
# includes at all is the one quoted-include rule's call (fragment_include).
QUOTED_INCLUDE_RE = re.compile(r'^(\s*#\s*include\s+")([^"\n]+)(".*)$')
HEADER_INCLUDE_RE = re.compile(r'^\s*#\s*include\s+([<"])([^>"\n]+\.[hH])[>"]')
DEFINE_RE = re.compile(r"^\s*#\s*(?:define|undef)\s+(\w+)")
CONDITIONAL_RE = re.compile(r"^\s*#\s*(if|ifdef|ifndef|endif)\b")
# KF3's range claims (it has no JUMPTABLES claim).
RANGE_CLAIM_RES = (RODATA_RE, SDATA_RE)


@dataclass(frozen=True)
class Item:
    """A top-level definition (or an implementation include) of a unit file."""

    kind: str  # "F" function, "D" data, "I" implementation include
    name: str | None
    claim: int  # first line of the item (its first claim), 0-based
    end: int  # last line, 0-based
    functions: tuple[str, ...] = ()  # names an "I" item defines for this image
    target: str = ""  # "I": the included file, checkout-relative


def _is_comment(stripped: str) -> bool:
    return stripped.startswith(("/*", "*", "//"))


def _skip_literal(line: str, index: int) -> int:
    quote = line[index]
    index += 1
    while index < len(line):
        if line[index] == "\\":
            index += 2
            continue
        if line[index] == quote:
            return index + 1
        index += 1
    return index


def definition_end(lines: list[str], start: int, function: bool) -> int:
    """Last line of the definition starting at line START.

    A function ends at the brace that closes its body; data at the first `;`
    outside braces and parentheses. Comments, literals and directive lines
    are skipped.
    """
    paren = brace = 0
    seen_brace = False
    in_comment = False
    index = start
    while index < len(lines):
        line = lines[index]
        if not in_comment and line.lstrip().startswith("#"):
            while line.endswith("\\") and index + 1 < len(lines):
                index += 1
                line = lines[index]
            index += 1
            continue
        column = 0
        while column < len(line):
            if in_comment:
                close = line.find("*/", column)
                if close < 0:
                    break
                in_comment, column = False, close + 2
                continue
            if line.startswith("/*", column):
                in_comment, column = True, column + 2
                continue
            if line.startswith("//", column):
                break
            character = line[column]
            if character in "\"'":
                column = _skip_literal(line, column)
                continue
            if character in "([":
                paren += 1
            elif character in ")]":
                paren -= 1
            elif character == "{":
                brace += 1
                seen_brace = True
            elif character == "}":
                brace -= 1
                if function and seen_brace and brace == 0:
                    return index
            elif character == ";" and not function and brace == 0 and paren == 0:
                return index
            column += 1
        index += 1
    raise ValueError(f"line {start + 1}: definition does not end")


def _claim_kind(text: str, token: str) -> tuple[str | None, bool]:
    """(kind, is_claim): kind "F"/"D" for a claim of this image, None for another's."""
    plain = CLAIM_RE.match(text)
    if plain:
        return ("F" if plain.group(1) == "ADDRESS" else "D"), True
    for pattern, kind in ((ADDRESS_AT_RE, "F"), (DATA_AT_RE, "D")):
        match = pattern.match(text)
        if match:
            return (kind if match.group(1) == token else None), True
    return None, False


def _is_function_claim(text: str) -> bool:
    plain = CLAIM_RE.match(text)
    return bool(ADDRESS_AT_RE.match(text) or (plain and plain.group(1) == "ADDRESS"))


def implementation_functions(path: Path, token: str, seen: tuple[Path, ...] = ()) -> list[str]:
    """Function names an implementation file (and its nested ones) claims for TOKEN."""
    if path.resolve() in seen:
        raise ValueError(f"{path}: cyclic implementation include")
    lines = path.read_text(encoding="utf-8").splitlines()
    names: list[str] = []
    for item in scan_items(lines, token, path.parent, seen=(*seen, path.resolve())):
        if item.kind == "F" and item.name:
            names.append(item.name)
        elif item.kind == "I":
            names.extend(item.functions)
    return names


def scan_items(lines: list[str], token: str, directory: Path, *, root: Path | None = None,
               seen: tuple[Path, ...] = ()) -> list[Item]:
    items: list[Item] = []
    pending: list[tuple[str | None, int]] = []
    index = 0
    while index < len(lines):
        text = lines[index]
        kind, is_claim = _claim_kind(text, token)
        if is_claim:
            pending.append((kind, index))
            index += 1
            continue
        stripped = text.strip()
        if pending:
            if not stripped or _is_comment(stripped) or C_ONLY_GUARD_RE.match(text):
                index += 1
                continue
            kinds = [k for k, _ in pending if k]
            own = kinds[0] if kinds else None
            function = any(_is_function_claim(lines[line]) for _, line in pending)
            end = definition_end(lines, index, function)
            name = _function_name(stripped) if function else _data_name(stripped)
            if own is not None:
                items.append(Item(own, name, pending[0][1], end))
            pending = []
            index = end + 1
            continue
        include = fragment_include(text)
        if include is not None:
            path = directory / include
            names = implementation_functions(path, token, seen) if path.is_file() else []
            target = (os.path.relpath(path.resolve(), root.resolve()).replace(os.sep, "/")
                      if root is not None else include)
            items.append(Item("I", names[0] if names else None, index, index, tuple(names), target))
        index += 1
    return items


def _defines(lines: list[str], begin: int, end: int) -> list[tuple[str, int, int]]:
    """(name, first line, last line) of each #define/#undef in [begin, end)."""
    result = []
    index = begin
    while index < end:
        match = DEFINE_RE.match(lines[index])
        if match:
            first = index
            while lines[index].endswith("\\") and index + 1 < len(lines):
                index += 1
            result.append((match.group(1), first, index))
        index += 1
    return result


def _absorb_undefs(lines: list[str], end: int) -> int:
    """Extend END over directly following #undef lines (blank lines between allowed)."""
    last, index = end, end + 1
    while index < len(lines):
        stripped = lines[index].strip()
        if not stripped:
            index += 1
            continue
        if re.match(r"^#\s*undef\b", stripped):
            last = index
            index += 1
            continue
        break
    return last


def _conditional_depths(lines: list[str]) -> list[int]:
    """Top-level #if nesting depth after each line."""
    depth, result = 0, []
    for line in lines:
        match = CONDITIONAL_RE.match(line)
        if match:
            depth += -1 if match.group(1) == "endif" else 1
        result.append(depth)
    return result


# --------------------------------------------------------------------------
# apply
# --------------------------------------------------------------------------


class Workspace:
    """File operations on a checkout, through git when the file is tracked."""

    def __init__(self, root: Path, *, use_git: bool = True, dry_run: bool = False) -> None:
        self.root = root
        self.dry_run = dry_run
        self.use_git = use_git and (root / ".git").exists()
        self.log: list[str] = []

    def path(self, relative: str) -> Path:
        return self.root / relative

    def exists(self, relative: str) -> bool:
        return self.path(relative).exists()

    def _tracked(self, relative: str) -> bool:
        if not self.use_git:
            return False
        result = subprocess.run(["git", "ls-files", "--error-unmatch", "--", relative],
                                cwd=self.root, capture_output=True, check=False)
        return result.returncode == 0

    def move(self, old: str, new: str) -> None:
        self.log.append(f"move {old} -> {new}")
        if self.dry_run:
            return
        self.path(new).parent.mkdir(parents=True, exist_ok=True)
        if self._tracked(old):
            _git(self.root, "mv", "--", old, new)
        else:
            shutil.move(str(self.path(old)), str(self.path(new)))
        self._prune(self.path(old).parent)

    def remove(self, relative: str) -> None:
        self.log.append(f"delete {relative}")
        if self.dry_run:
            return
        if self._tracked(relative):
            _git(self.root, "rm", "-q", "--", relative)
        else:
            self.path(relative).unlink()
        self._prune(self.path(relative).parent)

    def write(self, relative: str, text: str) -> None:
        target = self.path(relative)
        if target.is_file() and target.read_text(encoding="utf-8") == text:
            return
        self.log.append(f"write {relative}")
        if self.dry_run:
            return
        target.parent.mkdir(parents=True, exist_ok=True)
        target.write_text(text, encoding="utf-8")
        if self.use_git:
            _git(self.root, "add", "--", relative)

    def read(self, relative: str) -> str:
        return self.path(relative).read_text(encoding="utf-8")

    def _prune(self, directory: Path) -> None:
        src = self.root / "src"
        while directory != src and directory.is_dir() and not any(directory.iterdir()):
            directory.rmdir()
            directory = directory.parent


def _relative(path: str, directory: str) -> str:
    return posixpath.relpath(path, directory or ".")


def _rewrite_includes(lines: list[str], old_file: str, new_file: str, workspace: Workspace,
                      moves: dict[str, str]) -> list[str]:
    """Respell quoted relative includes for a file moving from OLD_FILE to NEW_FILE."""
    result = []
    for line in lines:
        match = QUOTED_INCLUDE_RE.match(line)
        if match:
            spelled = match.group(2)
            target = posixpath.normpath(posixpath.join(posixpath.dirname(old_file), spelled))
            current = _current_location(target, workspace, moves)
            if current is not None:
                respelled = _relative(current, posixpath.dirname(new_file))
                line = f"{match.group(1)}{respelled}{match.group(3)}"
        result.append(line)
    return result


def _current_location(target: str, workspace: Workspace, moves: dict[str, str]) -> str | None:
    """Where an include target lives now: moved, still in place, or unknown (None)."""
    new = moves.get(target)
    if new is not None and workspace.exists(new) and not workspace.exists(target):
        return new
    if workspace.exists(target):
        return target
    if new is not None and workspace.dry_run:
        return new
    return None


def fix_include_paths(workspace: Workspace, moves: dict[str, str]) -> int:
    """Respell quoted includes in src/ whose target moved; returns files changed."""
    inverse = {new: old for old, new in moves.items()}
    changed = 0
    src = workspace.root / "src"
    if not src.is_dir():
        return 0
    for path in sorted(src.rglob("*")):
        if path.suffix not in (".c", ".inc", ".h") or not path.is_file():
            continue
        relative = path.relative_to(workspace.root).as_posix()
        lines = path.read_text(encoding="utf-8").splitlines(keepends=True)
        rewritten, dirty = [], False
        for line in lines:
            match = QUOTED_INCLUDE_RE.match(line.rstrip("\r\n"))
            if match:
                spelled = match.group(2)
                here = posixpath.normpath(posixpath.join(posixpath.dirname(relative), spelled))
                if not workspace.exists(here):
                    origin = inverse.get(relative, relative)
                    old_target = posixpath.normpath(posixpath.join(posixpath.dirname(origin), spelled))
                    current = _current_location(old_target, workspace, moves)
                    if current is not None:
                        ending = line[len(line.rstrip("\r\n")):]
                        line = (f"{match.group(1)}{_relative(current, posixpath.dirname(relative))}"
                                f"{match.group(3)}{ending}")
                        dirty = True
            rewritten.append(line)
        if dirty:
            changed += 1
            workspace.write(relative, "".join(rewritten))
    return changed


def set_unit_source(text: str, unit: str, source: str) -> str:
    """Rewrite one unit's `source = "..."` line in units.toml text."""
    lines = text.splitlines(keepends=True)
    in_unit = False
    for index, line in enumerate(lines):
        if line.lstrip().startswith("["):
            in_unit = False
        if re.match(rf'^\s*unit\s*=\s*"{re.escape(unit)}"\s*$', line):
            in_unit = True
        if in_unit and re.match(r'^\s*source\s*=', line):
            lines[index] = re.sub(r'"[^"]*"', f'"{source}"', line, count=1)
            return "".join(lines)
    raise ValueError(f"config/units.toml: no source line for unit {unit!r}")


def unit_source(text: str, unit: str) -> str | None:
    manifest = tomllib.loads(text)
    for row in manifest.get("unit", []):
        if row["unit"] == unit:
            return row["source"]
    return None


def _strip_blank(lines: list[str]) -> list[str]:
    begin, end = 0, len(lines)
    while begin < end and not lines[begin].strip():
        begin += 1
    while end > begin and not lines[end - 1].strip():
        end -= 1
    return lines[begin:end]


def _range_claim(line: str) -> bool:
    return any(pattern.match(line) for pattern in RANGE_CLAIM_RES)


def extract_range_claims(lines: list[str]) -> tuple[list[str], list[str]]:
    """Split off RODATA/SDATA lines (with a comment block right above).

    Returns (remaining lines, claim lines in order). The file's head comment
    (a block that starts on the first line) is never taken, and a blank line
    the removal would double is dropped (blank lines are not tokens).
    """
    remaining: list[str] = []
    claims: list[str] = []
    removed = False
    for line in lines:
        if not _range_claim(line):
            if removed and not line.strip() and (not remaining or not remaining[-1].strip()):
                continue
            removed = False
            remaining.append(line)
            continue
        removed = True
        block_start = len(remaining)
        if block_start and remaining[-1].rstrip().endswith("*/"):
            probe = block_start - 1
            while probe >= 0 and not remaining[probe].lstrip().startswith("/*"):
                probe -= 1
            if probe > 0 and all(_is_comment(text.strip()) or not text.strip()
                                 for text in remaining[probe:block_start]):
                block_start = probe
        claims.extend(remaining[block_start:])
        claims.append(line)
        del remaining[block_start:]
    return remaining, claims


def header_is_safe(name: str, quote: str, including_dir: Path, root: Path) -> bool:
    """True when including NAME again adds no tokens: guarded or directives only."""
    candidates = ([including_dir / name] if quote == '"' else []) + [
        directory / name for directory in include_dirs(root)]
    path = next((candidate for candidate in candidates if candidate.is_file()), None)
    if path is None:
        return False
    text = re.sub(r"/\*.*?\*/", " ", path.read_text(encoding="latin-1"), flags=re.S)
    text = re.sub(r"//[^\n]*", "", text).replace("\\\n", " ")
    lines = [line.strip() for line in text.splitlines() if line.strip()]
    if all(line.startswith("#") for line in lines):
        return True
    if len(lines) < 3:
        return False
    guard = re.match(r"^#\s*ifndef\s+(\w+)$", lines[0]) or re.match(
        r"^#\s*if\s+!\s*defined\s*\(?\s*(\w+)\s*\)?$", lines[0])
    if not guard or not re.match(rf"^#\s*define\s+{guard.group(1)}\b", lines[1]):
        return False
    depth = 0
    for position, line in enumerate(lines):
        match = CONDITIONAL_RE.match(line)
        if match:
            depth += -1 if match.group(1) == "endif" else 1
            if depth == 0 and position != len(lines) - 1:
                return False
    return depth == 0


@dataclass
class SplitPlan:
    wrapper: list[str]
    fragments: list[tuple[str, list[str]]]  # (path, text lines) of new fragment files


def plan_split(row: MapRow, lines: list[str], root: Path, moves: dict[str, str],
               workspace: Workspace) -> SplitPlan:
    """Cut a unit's text into its wrapper and fragment files (plan sections 2-3)."""
    token = image_key(row.image).upper()
    old_dir = posixpath.dirname(row.old_source)
    items = scan_items(lines, token, root / old_dir, root=root)
    coded = [n for n, item in enumerate(items) if item.kind == "F" or (item.kind == "I" and item.functions)]
    if not coded:
        raise ValueError(f"{row.unit}: no functions to split")
    starts = []
    for fragment in row.fragments:
        hits = [n for n in coded if items[n].name == fragment.first]
        if not hits:
            raise ValueError(f"{row.unit}: no function {fragment.first} for {fragment.path}")
        starts.append(hits[0])
    if starts != sorted(starts) or len(set(starts)) != len(starts):
        raise ValueError(f"{row.unit}: fragments are not in source order")
    depths = _conditional_depths(lines)

    def end_before(limit: int | None) -> int:
        candidates = [n for n in coded if limit is None or n < limit]
        return _absorb_undefs(lines, items[candidates[-1]].end)

    # Head: everything up to the last line the wrapper keeps.
    first = items[starts[0]]
    head_limit = first.claim
    carried_data = set(row.fragments[0].data)
    carried_defines = set(row.fragments[0].defines)
    head_cut = -1
    for n in range(head_limit):
        if HEADER_INCLUDE_RE.match(lines[n]) or _range_claim(lines[n]):
            head_cut = max(head_cut, n)
    carried_lines: list[int] = []
    for item in items[:starts[0]]:
        if item.kind == "D":
            if item.name in carried_data:
                carried_lines.append(item.claim)
            else:
                head_cut = max(head_cut, item.end)
        elif item.kind == "F" or (item.kind == "I" and item.functions):
            raise ValueError(f"{row.unit}: code before the first fragment ({item.name})")
    for name, begin, end in _defines(lines, 0, head_limit):
        if name in carried_defines:
            carried_lines.append(begin)
        else:
            head_cut = max(head_cut, end)
    if carried_lines and min(carried_lines) <= head_cut:
        raise ValueError(f"{row.unit}: an item for {row.fragments[0].path} precedes data or "
                         "macros the wrapper keeps; reorder by hand")

    regions: list[tuple[int, int]] = []  # [begin, end] inclusive per fragment
    between: dict[int, list[str]] = {}
    begin = head_cut + 1
    for index, fragment in enumerate(row.fragments):
        limit = starts[index + 1] if index + 1 < len(starts) else None
        end = end_before(limit)
        if fragment.shared:
            item = items[starts[index]]
            if item.kind != "I":
                raise ValueError(f"{row.unit}: {fragment.path} is not an include in this unit")
            if end != item.end:
                raise ValueError(f"{row.unit}: code between {fragment.path} and the next fragment")
            between[index] = _strip_blank(lines[begin:item.claim])
            regions.append((item.claim, item.claim))
        else:
            regions.append((begin, end))
        if depths[end] != 0:
            raise ValueError(f"{row.unit}: cut after line {end + 1} is inside #if")
        begin = end + 1
    if head_cut >= 0 and depths[head_cut] != 0:
        raise ValueError(f"{row.unit}: head cut after line {head_cut + 1} is inside #if")

    wrapper_dir = posixpath.dirname(row.wrapper)
    head = _rewrite_includes(lines[:head_cut + 1], row.old_source, row.wrapper, workspace, moves)
    tail = _rewrite_includes(lines[begin:], row.old_source, row.wrapper, workspace, moves)
    headers = [line for line in lines[:head_cut + 1] if HEADER_INCLUDE_RE.match(line)]

    fragments: list[tuple[str, list[str]]] = []
    moved_claims: list[str] = []
    include_lines: list[str] = []
    for index, fragment in enumerate(row.fragments):
        if index in between:
            include_lines.extend(_rewrite_includes(between[index], row.old_source, row.wrapper,
                                                   workspace, moves))
        include_lines.append(f'#include "{_relative(fragment.path, wrapper_dir)}"')
        if fragment.shared:
            continue
        start, end = regions[index]
        body, claims = extract_range_claims(lines[start:end + 1])
        moved_claims.extend(claims)
        body = _rewrite_includes(_strip_blank(body), row.old_source, fragment.path, workspace, moves)
        own_headers = []
        for line in headers:
            match = HEADER_INCLUDE_RE.match(line)
            if header_is_safe(match.group(2), match.group(1), root / old_dir, root):
                own_headers.extend(_rewrite_includes([line], row.old_source, fragment.path,
                                                     workspace, moves))
        comment = ["/*",
                   f" * Part of {row.image} object {row.unit} ({row.wrapper}):",
                   f" * {fragment.first} .. {fragment.last}.",
                   " */"]
        fragments.append((fragment.path, [*comment, *own_headers, "", *body]))

    wrapper = [*_strip_blank(head)]
    if moved_claims:
        wrapper += ["", *moved_claims]
    wrapper += ["", *include_lines]
    tail = _strip_blank(tail)
    if tail:
        wrapper += ["", *tail]
    return SplitPlan(wrapper, fragments)


def thin_wrapper(row: MapRow, claims: list[str]) -> list[str]:
    location = row.target.removeprefix("src/")
    lines = [f"/* {row.image} object {row.unit} (WIP module boundary): {location}. */",
             "#include <kf/lib/address.h>"]
    if claims:
        lines += ["", *claims]
    lines += ["", f'#include "{_relative(row.target, posixpath.dirname(row.wrapper))}"']
    return lines


def _text(lines: list[str]) -> str:
    return "\n".join(lines) + "\n"


def apply(map_path: Path, root: Path = REPO, *, units: list[str] | None = None,
          actions: list[str] | None = None, phase: str = "all", shared: bool = True,
          use_git: bool = True, dry_run: bool = False) -> int:
    units_map = read_units_map(map_path)
    by_unit = units_map.by_unit()
    if units:
        unknown = sorted(set(units) - set(by_unit))
        if unknown:
            raise ValueError(f"{map_path}: unknown unit(s): {', '.join(unknown)}")
    rows = [row for row in units_map.rows
            if (not units or row.unit in units) and (not actions or row.action in actions)]
    workspace = Workspace(root, use_git=use_git, dry_run=dry_run)
    moves = units_map.moves()
    toml_path = "config/units.toml"
    toml = workspace.read(toml_path)
    done = skipped = 0

    if shared and phase in ("all", "move"):
        for old, new in units_map.shared.items():
            if workspace.exists(old) and not workspace.exists(new):
                workspace.move(old, new)
            elif workspace.exists(old) and workspace.exists(new):
                raise ValueError(f"both {old} and {new} exist")
    fixed = 0
    if phase in ("all", "wrap") and not dry_run:
        # Splits read their includes: respell the ones moved files left stale.
        fixed += fix_include_paths(workspace, moves)

    for row in rows:
        source = unit_source(toml, row.unit)
        if source is None:
            raise ValueError(f"config/units.toml: no unit {row.unit!r}")
        if source == row.wrapper and workspace.exists(row.wrapper):
            skipped += 1
            continue
        new_file = row.target if row.action == "moved" else row.wrapper
        if row.action == "moved" and phase in ("all", "move"):
            if workspace.exists(row.old_source) and not workspace.exists(new_file):
                workspace.move(row.old_source, new_file)
            elif workspace.exists(row.old_source):
                raise ValueError(f"{row.unit}: both {row.old_source} and {new_file} exist")
            elif not workspace.exists(new_file):
                raise ValueError(f"{row.unit}: neither {row.old_source} nor {new_file} exists")
        if phase == "move":
            done += 1
            continue
        if row.action == "moved":
            current = new_file if workspace.exists(new_file) else row.old_source
            lines = workspace.read(current).splitlines()
            remaining, claims = extract_range_claims(lines)
            remaining = _rewrite_includes(remaining, row.old_source, new_file, workspace, moves)
            workspace.write(new_file, _text(remaining))
            workspace.write(row.wrapper, _text(thin_wrapper(row, claims)))
        else:
            if not workspace.exists(row.old_source):
                raise ValueError(f"{row.unit}: {row.old_source} is missing")
            plan = plan_split(row, workspace.read(row.old_source).splitlines(), root, moves,
                              workspace)
            for path, text in plan.fragments:
                if workspace.exists(path):
                    raise ValueError(f"{row.unit}: {path} already exists")
            for path, text in plan.fragments:
                workspace.write(path, _text(text))
            workspace.write(row.wrapper, _text(plan.wrapper))
            if row.old_source != row.wrapper:
                workspace.remove(row.old_source)
        toml = set_unit_source(toml, row.unit, row.wrapper)
        done += 1
    if phase in ("all", "wrap"):
        workspace.write(toml_path, toml)
        if not dry_run:
            fixed += fix_include_paths(workspace, moves)
    for entry in workspace.log:
        print(f"[layout] {'would ' if dry_run else ''}{entry}")
    print(f"[layout] apply ({phase}): {done} unit(s) processed, {skipped} already applied, "
          f"{fixed} file(s) with respelled includes")
    return 0


# --------------------------------------------------------------------------
# rewrite-paths
# --------------------------------------------------------------------------

# ---- KF3 tables (data only: the code below reads nothing else KF3-specific).
# Folder names and the image.h rename await the group's decisions (plan
# section 9, Q2 and Q6); changing them is an edit to these tables.

# Pre-layout source directories under src/ and the image their files belong
# to. A cited `src/<dir>/<name>.c` (or `.inc`) is a source citation. `fdat`
# files name their image (`fdat_002.c` -> FDAT_002.BIN); `fdat/shared`
# fragments belong to several overlays.
SOURCE_DIRS = {
    "psx": "PSX.EXE",
    "open": "OPEN.EXE",
    "end": "END.EXE",
    "game": "GAME.EXE",
    "fdat": None,
    "fdat/shared": None,
}
FDAT_SOURCE_RE = re.compile(r"^src/fdat/fdat_([0-9]{3})\.c$")

# Module files that no longer exist but are still cited (old path under src/
# -> candidate new homes; the first one that claims a name cited next to the
# path wins, else the first). KF3 has none at e7d4073: every cited
# src/{psx,open,end,game,fdat}/ path exists.
RETIRED: dict[str, tuple[str, ...]] = {}

# Stage 5 header homes (plan section 6): old directory -> new folder -> header
# stems (`old:new` renames one). Paths are checkout-relative; every new home
# is under include/, so include lines use `<...>` relative to include/.
HEADER_FOLDERS = {
    "include/game": {
        "include/game/core": "data funcs memory misc",
        "include/game/cd": "cd image:cd_stream",
        "include/game/gfx": "render",
        "include/game/map": "scene map_cell_pattern",
        "include/game/collision": "collision",
        "include/game/math": "math",
        "include/game/actor": "actor",
        "include/game/map_object": "map_object",
        "include/game/effect": "effect",
        "include/game/player": "player",
        "include/game/menu": "menu",
        "include/game/save": "card",
        "include/game/sound": "sound",
    },
    "include/fdat": {"include/maps": "fdat"},
    "src/open": {"include/frontend/title": "open"},
    "src/end": {"include/frontend/ending": "end"},
}
# ---- end of the KF3 tables

HEADER_ROOT = "include/"
HEADERS = {
    f"{old_dir}/{old}.h": f"{folder}/{new or old}.h"
    for old_dir, folders in HEADER_FOLDERS.items()
    for folder, names in folders.items()
    for old, _, new in (name.partition(":") for name in names.split())
}


def _alternatives(names) -> str:
    # Longest first, so `fdat/shared` wins over `fdat`.
    return "|".join(re.escape(name) for name in sorted(names, key=len, reverse=True))


CITATION_RE = re.compile(
    rf"(?<![\w/.\-])(src/)?((?:{_alternatives(SOURCE_DIRS)})/[A-Za-z0-9_]+\.(?:c|inc))\b")
# A header citation: `include/game/data.h`, `src/open/open.h`, or a spelling
# relative to an include root (`<game/data.h>`).
_HEADER_DIRS = sorted({old_dir.split("/", 1)[1] for old_dir in HEADER_FOLDERS})
HEADER_CITATION_RE = re.compile(
    rf"(?<![\w/.\-])((?:include|src)/)?((?:{_alternatives(_HEADER_DIRS)})/[A-Za-z0-9_]+\.h)\b")
IDENTIFIER_WORD_RE = re.compile(r"[A-Za-z_][A-Za-z0-9_]*")
TSV_TEXT_COLUMNS = frozenset({"evidence", "provenance", "note"})


def source_image(old: str) -> str | None:
    """The image a pre-layout source path (``src/...``) belongs to, if one."""
    fdat = FDAT_SOURCE_RE.match(old)
    if fdat:
        return f"FDAT_{fdat.group(1)}.BIN"
    directory = posixpath.dirname(old.removeprefix("src/"))
    return SOURCE_DIRS.get(directory)


def header_key(prefix: str | None, spelled: str) -> str:
    """The checkout path a header citation names (an include root first, as cpp)."""
    if prefix:
        return prefix + spelled
    for root in (HEADER_ROOT, "src/"):
        if root + spelled in HEADERS:
            return root + spelled
    return HEADER_ROOT + spelled


def _claimed_names(path: Path, token: str) -> list[str]:
    lines = path.read_text(encoding="utf-8").splitlines()
    names = []
    for item in scan_items(lines, token, path.parent):
        if item.kind in ("F", "D") and item.name:
            names.append(item.name)
    return names


@dataclass
class CitationIndex:
    direct: dict[str, str]  # old checkout path -> new checkout path
    choices: dict[str, list[str]]  # old path -> candidate files (split/retired)
    names: dict[str, dict[str, str]]  # image -> name -> file claiming it
    image_of: dict[str, str | None]  # old path -> image
    # old checkout path of a header -> new one, for headers already moved
    headers: dict[str, str] = field(default_factory=dict)

    def resolve(self, old: str, context: list[str]) -> tuple[str | None, bool]:
        """(new path, ambiguous) for a cited old path given nearby identifiers."""
        if old in self.direct:
            return self.direct[old], False
        candidates = self.choices.get(old)
        if not candidates:
            return None, False
        names = self.names.get(self.image_of.get(old, ""), {})
        for word in context:
            found = names.get(word)
            if found in candidates:
                return found, False
        for word in context:
            found = names.get(word)
            if found is not None and old in RETIRED_SRC:
                return found, False
        return candidates[0], len(candidates) > 1 or old not in RETIRED_SRC


RETIRED_SRC = {f"src/{old}": tuple(f"src/{new}" for new in news) for old, news in RETIRED.items()}


def build_citation_index(units_map: UnitsMap, root: Path) -> CitationIndex:
    direct: dict[str, str] = {}
    choices: dict[str, list[str]] = {}
    image_of: dict[str, str | None] = {}
    for old, new in units_map.shared.items():
        if (root / new).exists() and not (root / old).exists():
            direct[old] = new
    for row in units_map.rows:
        image_of[row.old_source] = row.image
        if (root / row.old_source).exists() or not (root / row.wrapper).exists():
            continue
        if row.action == "moved":
            direct[row.old_source] = row.target
        else:
            # No cited name: the object itself (the wrapper) is the honest target.
            choices[row.old_source] = [row.wrapper] + [fragment.path for fragment in row.fragments
                                                       if (root / fragment.path).exists()]
    for old, news in RETIRED_SRC.items():
        existing = [new for new in news if (root / new).exists()]
        if existing and not (root / old).exists():
            choices[old] = existing
            image_of[old] = source_image(old)
    names: dict[str, dict[str, str]] = {}
    for unit in read_units(root):
        token = image_key(unit.image).upper()
        table = names.setdefault(unit.image, {})
        stack = [root / unit.source]
        seen: set[Path] = set()
        while stack:
            path = stack.pop()
            if path.resolve() in seen or not path.is_file():
                continue
            seen.add(path.resolve())
            relative = path.resolve().relative_to(root.resolve()).as_posix()
            for name in _claimed_names(path, token):
                table.setdefault(name, relative)
            for line in path.read_text(encoding="utf-8").splitlines():
                include = fragment_include(line)
                if include is not None:
                    stack.append(path.parent / include)
    headers = {old: new for old, new in HEADERS.items()
               if not (root / old).exists() and (root / new).exists()}
    return CitationIndex(direct, choices, names, image_of, headers)


@dataclass
class RewriteReport:
    rewritten: dict[str, int] = field(default_factory=dict)
    ambiguous: list[str] = field(default_factory=list)
    unresolved: set[str] = field(default_factory=set)


def rewrite_text(text: str, index: CitationIndex, context: list[str], where: str,
                 report: RewriteReport) -> str:
    def replace(match: re.Match[str]) -> str:
        old = "src/" + match.group(2)
        new, ambiguous = index.resolve(old, context + IDENTIFIER_WORD_RE.findall(text))
        if new is None:
            if old not in index.image_of and old not in RETIRED_SRC:
                return match.group(0)
            report.unresolved.add(old)
            return match.group(0)
        if ambiguous:
            report.ambiguous.append(f"{where}: {old} -> {new}")
        report.rewritten[where.split(":")[0]] = report.rewritten.get(where.split(":")[0], 0) + 1
        return new if match.group(1) else new.removeprefix("src/")
    return CITATION_RE.sub(replace, text)


def rewrite_header_text(text: str, index: CitationIndex, where: str, root: Path,
                        report: RewriteReport) -> str:
    """Respell citations of moved headers (HEADERS), angle include lines included.

    A citation with its root (``include/game/data.h``, ``src/open/open.h``)
    becomes the new checkout path; one relative to an include root
    (``game/data.h``, as in ``#include <game/data.h>``) the new path relative
    to include/.
    """
    def replace(match: re.Match[str]) -> str:
        old = header_key(match.group(1), match.group(2))
        new = index.headers.get(old)
        if new is None:
            if not (root / old).exists():
                report.unresolved.add(old)
            return match.group(0)
        file = where.split(":")[0]
        report.rewritten[file] = report.rewritten.get(file, 0) + 1
        return new if match.group(1) else new.removeprefix(HEADER_ROOT)
    return HEADER_CITATION_RE.sub(replace, text)


def rewrite_quoted_header(line: str, relative: str, index: CitationIndex, where: str,
                          report: RewriteReport) -> str:
    """Respell a quoted include of a moved header (``#include "open.h"`` beside
    the old header) as ``#include <frontend/title/open.h>``: the quoted name is
    resolved beside the including file, as cpp does first."""
    body = line.rstrip("\r\n")
    match = QUOTED_INCLUDE_RE.match(body)
    if match is None or quoted_include(body) is None:
        return line
    target = posixpath.normpath(posixpath.join(posixpath.dirname(relative), match.group(2)))
    new = index.headers.get(target)
    if new is None:
        return line
    file = where.split(":")[0]
    report.rewritten[file] = report.rewritten.get(file, 0) + 1
    return (f"{match.group(1)[:-1]}<{new.removeprefix(HEADER_ROOT)}>{match.group(3)[1:]}"
            f"{line[len(body):]}")


def _rewrite_tsv(path: Path, relative: str, index: CitationIndex, report: RewriteReport,
                 root: Path = REPO) -> str:
    lines = path.read_text(encoding="utf-8").splitlines(keepends=True)
    header: list[str] | None = None
    result = []
    for number, line in enumerate(lines, 1):
        body = line.rstrip("\r\n")
        ending = line[len(body):]
        if body.startswith("#") or not body:
            result.append(line)
            continue
        cells = body.split("\t")
        if header is None:
            header = cells
            result.append(line)
            continue
        named = header.index("name") if "name" in header else None
        context = ([cells[named]] if named is not None and named < len(cells) else []) + [
            word for cell in cells for word in IDENTIFIER_WORD_RE.findall(cell)]
        for column, cell in enumerate(cells):
            if column < len(header) and header[column] in TSV_TEXT_COLUMNS:
                where = f"{relative}:{number}"
                cell = rewrite_header_text(cell, index, where, root, report)
                cells[column] = rewrite_text(cell, index, context, where, report)
        result.append("\t".join(cells) + ending)
    return "".join(result)


def _rewrite_source(path: Path, relative: str, index: CitationIndex, report: RewriteReport,
                    *, comments_only_toml: bool = False, root: Path = REPO) -> str:
    lines = path.read_text(encoding="utf-8").splitlines(keepends=True)
    result = []
    for number, line in enumerate(lines, 1):
        if comments_only_toml and not line.lstrip().startswith("#"):
            result.append(line)
            continue
        where = f"{relative}:{number}"
        # Header citations include the #include lines themselves (cpp resolves
        # either spelling to the same file); source citations skip them.
        line = rewrite_quoted_header(line, relative, index, where, report)
        line = rewrite_header_text(line, index, where, root, report)
        if re.match(r"^\s*#\s*include\b", line):
            result.append(line)
            continue
        result.append(rewrite_text(line, index, [], where, report))
    return "".join(result)


def rewrite_files(root: Path) -> list[Path]:
    files: list[Path] = []
    for pattern in ("src/**/*.c", "src/**/*.inc", "src/**/*.h", "src/**/*.md", "include/**/*.h",
                    "include/**/*.md", "docs/**/*.md", "config/**/*.md", "config/**/*.tsv",
                    ".agents/**/*.md", "*.md", "config/units.toml"):
        # CLAUDE.md is a link to AGENTS.md: rewrite the file once.
        files.extend(path for path in root.glob(pattern)
                     if path.is_file() and not path.is_symlink())
    return sorted(set(files))


def rewrite_paths(map_path: Path, root: Path = REPO, *, check: bool = False) -> int:
    units_map = read_units_map(map_path)
    index = build_citation_index(units_map, root)
    report = RewriteReport()
    pending = 0
    for path in rewrite_files(root):
        relative = path.relative_to(root).as_posix()
        before = path.read_text(encoding="utf-8")
        if path.suffix == ".tsv":
            after = _rewrite_tsv(path, relative, index, report, root)
        else:
            after = _rewrite_source(path, relative, index, report,
                                    comments_only_toml=path.name == "units.toml", root=root)
        if after != before:
            pending += 1
            if not check:
                path.write_text(after, encoding="utf-8")
    for line in report.ambiguous:
        print(f"[layout] check by hand (no cited name picks a fragment): {line}")
    for old in sorted(report.unresolved):
        print(f"[layout] not rewritten (not moved yet): {old}")
    others = []
    for folder in ("scripts", "tests"):
        for path in sorted((root / folder).rglob("*.py")) if (root / folder).is_dir() else ():
            text = path.read_text(encoding="utf-8", errors="replace")
            if path.name not in ("layout.py", "test_layout.py") and (
                    CITATION_RE.search(text) or any(
                        header_key(prefix, spelled) in index.headers
                        for prefix, spelled in HEADER_CITATION_RE.findall(text))):
                others.append(path.relative_to(root).as_posix())
    for path in others:
        print(f"[layout] cites old source paths (not rewritten, review): {path}")
    total = sum(report.rewritten.values())
    verb = "would rewrite" if check else "rewrote"
    print(f"[layout] rewrite-paths: {verb} {total} citation(s) in {pending} file(s); "
          f"{len(report.ambiguous)} to check by hand")
    return 1 if check and pending else 0


# --------------------------------------------------------------------------
# trim-includes
# --------------------------------------------------------------------------


def trim_includes(*_args, **_kwargs) -> int:
    """TODO (plan stage 6): drop headers a split fragment does not use.

    Not implemented. The token check cannot decide this (a guarded header
    already included by the wrapper expands to nothing either way), so it
    needs a clang pass over each fragment in its unit context (the clangd
    prefix from `kf clangd`), keeping a header when any declaration or macro
    it provides is referenced. Until then fragments keep the wrapper's full
    header list, which is token-neutral.
    """
    print("kf layout trim-includes: not implemented yet (plan stage 6); fragments keep the "
          "wrapper's full header list", file=sys.stderr)
    return 2


# --------------------------------------------------------------------------
# CLI
# --------------------------------------------------------------------------


def parser() -> argparse.ArgumentParser:
    root = argparse.ArgumentParser(prog="kf layout", description=__doc__.split("\n\n")[0])
    subs = root.add_subparsers(dest="command", required=True)
    snap = subs.add_parser("snapshot", help="store per-unit normalized token streams")
    snap.add_argument("--ref", help="git revision to snapshot (default: the working tree)")
    snap.add_argument("--out", type=Path, help=f"snapshot directory (default {DEFAULT_SNAPSHOT})")
    snap.add_argument("--unit", action="append", dest="units", help="only this unit (repeatable)")
    snap.add_argument("-j", "--jobs", type=int, default=os.cpu_count() or 1)
    ver = subs.add_parser("verify", help="compare current token streams with the snapshot")
    ver.add_argument("--snapshot", type=Path, help=f"snapshot directory (default {DEFAULT_SNAPSHOT})")
    ver.add_argument("--unit", action="append", dest="units", help="only this unit (repeatable)")
    ver.add_argument("-j", "--jobs", type=int, default=os.cpu_count() or 1)
    app = subs.add_parser("apply", help="move or split units per units_map.tsv")
    app.add_argument("map", type=Path, help="units_map.tsv (kf3-decomp-notes/layout)")
    app.add_argument("--units", nargs="+", help="only these units")
    app.add_argument("--action", action="append", choices=("moved", "split"),
                     help="only rows with this action (repeatable)")
    app.add_argument("--phase", choices=("all", "move", "wrap"), default="all",
                     help="move: only git mv (commit it for rename detection); wrap: the rest")
    app.add_argument("--no-shared", action="store_true",
                     help="do not move the shared src/fdat/shared fragments")
    app.add_argument("--no-git", action="store_true", help="plain file operations, no git mv/add")
    app.add_argument("-n", "--dry-run", action="store_true")
    rew = subs.add_parser("rewrite-paths", help="rewrite citations of moved sources and headers")
    rew.add_argument("map", type=Path)
    rew.add_argument("--check", action="store_true", help="report only; exit 1 if anything is stale")
    subs.add_parser("trim-includes", help="(not implemented) drop unused fragment headers")
    return root


def main(argv: list[str] | None = None) -> int:
    args = parser().parse_args(argv)
    try:
        if args.command == "snapshot":
            return snapshot(REPO, ref=args.ref, out=args.out, jobs=args.jobs, units=args.units)
        if args.command == "verify":
            return verify(REPO, snapshot_dir=args.snapshot, jobs=args.jobs, units=args.units)
        if args.command == "apply":
            return apply(args.map.resolve(), REPO, units=args.units, actions=args.action,
                         phase=args.phase, shared=not args.no_shared, use_git=not args.no_git,
                         dry_run=args.dry_run)
        if args.command == "rewrite-paths":
            return rewrite_paths(args.map.resolve(), REPO, check=args.check)
        return trim_includes()
    except (OSError, RuntimeError, ValueError) as error:
        print(f"kf layout {args.command}: {error}", file=sys.stderr)
        return 1


if __name__ == "__main__":
    raise SystemExit(main())
