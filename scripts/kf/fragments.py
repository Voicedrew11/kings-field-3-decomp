"""Implementation fragments: repository C text a unit source includes in place.

A unit source (``config/units.toml``) may include other repository files with
quoted ``#include`` lines. A ``.c`` or ``.inc`` target is an implementation
fragment: it is compiled only as part of its includer, at the include's
position, and may itself include further fragments. Paths here are
repository-relative POSIX strings; preprocessor conditions are not
interpreted (no fragment include sits inside one).

Which lines are includes follows KF3's preprocessor, cpppsx-260 (every C
profile preprocesses with it, invoked `-lang-c -undef -nostdinc`), probed on
2026-12-01 with `#include "b.c"` plus each spelling below:

- accepted: blanks or tabs anywhere around ``#``, ``include`` and the name;
  no blank at all (``#include"b.c"``); block comments between ``#`` and
  ``include`` and before the name (``#include /* a */ /* b */ "b.c"``); after
  the name blanks and block comments (``/* why */``, ``/**/``,
  ``"b.c"/*tight*/``, two in a row), or a block comment opened there and
  closed on a later line.
- rejected (exit 33, "`#include' expects \"FILENAME\" or <FILENAME>"): a
  ``//`` comment after the name (with ``-lang-c`` it is not a comment, unlike
  Shadow Tower's cpppsx-272cdk), a word, ``;``, a number, ``<c.h>``, or text
  after a closed block comment; ``"b.c" "c.c"`` reads as the name ``b.cc.c``.
  A commented-out include is no include.
"""

from __future__ import annotations

from collections.abc import Callable
from dataclasses import dataclass
from pathlib import Path
import posixpath
import re


# A quoted #include line as cpppsx-260 reads it (module docstring): blanks
# and block comments may sit around `include`; after the name only blanks and
# block comments may follow, the last possibly continued on the next line
# (only an unclosed one: text after a closed comment is trailing text).
# cpppsx rejects any other trailing text, `//` included, so such a line is
# not an include. This is the one include rule every tool uses (model,
# manifest, layout, clangd, the audits).
_GAP = r'(?:\s|/\*.*?\*/)*'
QUOTED_INCLUDE_RE = re.compile(
    rf'^\s*#{_GAP}include{_GAP}"([^"\n]+)"\s*(?:/\*.*?\*/\s*)*(?:/\*(?:(?!\*/).)*)?$')
FRAGMENT_SUFFIXES = (".c", ".inc")
HEADER_ROOTS = ("include/", "vendor/include/")


@dataclass(frozen=True)
class Inclusion:
    """One fragment and the include chain that reaches it.

    ``chain`` runs from the unit source down: each entry is an includer and
    the 1-based line of its ``#include`` of the next file (the last entry's
    include names ``fragment``).
    """

    fragment: str
    chain: tuple[tuple[str, int], ...]


def resolve(includer: str, target: str) -> str:
    """The repository path of a quoted include, relative to its includer."""
    return posixpath.normpath(posixpath.join(posixpath.dirname(includer), target))


def is_header(path: str) -> bool:
    """A project header lives under include/ or vendor/include/; any other
    included repository file is implementation text (a fragment)."""
    return path.startswith(HEADER_ROOTS)


def is_transient(path: str) -> bool:
    """A dot-file (or dot-directory) path is a tool's transient copy, such as
    the `.kf-hyp-*` fragment copies kf hypotheses writes beside the originals;
    it is never project source."""
    return any(part.startswith(".") for part in path.split("/"))


def quoted_include(line: str) -> str | None:
    """The name a quoted ``#include`` line includes, or None."""
    match = QUOTED_INCLUDE_RE.match(line)
    return match[1] if match else None


def fragment_include(line: str) -> str | None:
    """The name a quoted ``#include`` of a fragment (``.c``/``.inc``) includes,
    or None for any other line (headers included)."""
    name = quoted_include(line)
    return name if name is not None and name.endswith(FRAGMENT_SUFFIXES) else None


def quoted_includes(text: str) -> list[tuple[int, str]]:
    """``(line, target)`` for every quoted ``#include`` line, in text order."""
    return [(number, name)
            for number, line in enumerate(text.splitlines(), 1)
            if (name := quoted_include(line)) is not None]


def fragment_includes(text: str) -> list[tuple[int, str]]:
    """``(line, target)`` for every quoted ``#include`` of a fragment, in text order."""
    return [(number, name)
            for number, line in enumerate(text.splitlines(), 1)
            if (name := fragment_include(line)) is not None]


def inclusions(source: str, read: Callable[[str], str | None]) -> tuple[Inclusion, ...]:
    """Every fragment ``source`` reaches, depth first in text order.

    ``read`` returns a repository file's text, or None when it does not
    exist. Targets outside the repository, headers and missing files are not
    fragments; a cyclic include is skipped (the manifest reports it).
    """
    found: list[Inclusion] = []
    texts: dict[str, str | None] = {}

    def text_of(path: str) -> str | None:
        if path not in texts:
            texts[path] = read(path)
        return texts[path]

    def walk(path: str, chain: tuple[tuple[str, int], ...], parents: frozenset[str]) -> None:
        text = text_of(path)
        if text is None:
            return
        for line, target in fragment_includes(text):
            fragment = resolve(path, target)
            if fragment.startswith("../") or posixpath.isabs(fragment) or fragment in parents:
                continue
            if text_of(fragment) is None:
                continue
            here = (*chain, (path, line))
            found.append(Inclusion(fragment, here))
            walk(fragment, here, parents | {fragment})

    walk(source, (), frozenset({source}))
    return tuple(found)


def tree_files(root: Path) -> list[str]:
    """Every C file under ROOT/src that is project source: the ``.c`` and
    ``.inc`` files (checkout-relative, sorted) less transient copies."""
    src = root / "src"
    if not src.is_dir():
        return []
    return sorted(relative for file in src.rglob("*")
                  if file.suffix in FRAGMENT_SUFFIXES and file.is_file()
                  and not is_transient(relative := file.relative_to(root).as_posix()))


def orphans(root: Path, unit_sources, fragments) -> list[str]:
    """The src/ C files (``tree_files``) that are neither a unit source nor a
    fragment some unit reaches."""
    known = {*unit_sources, *fragments}
    return [path for path in tree_files(root) if path not in known]


def reachable(sources, read: Callable[[str], str | None]) -> set[str]:
    """The fragments any of ``sources`` reaches."""
    return {inclusion.fragment for source in sources
            for inclusion in inclusions(source, read)}
