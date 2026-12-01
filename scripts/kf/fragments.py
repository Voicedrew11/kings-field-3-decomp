"""Implementation fragments: repository C text a unit source includes in place.

A unit source (``config/units.toml``) may include other repository files with
quoted ``#include`` lines. A ``.c`` or ``.inc`` target is an implementation
fragment: it is compiled only as part of its includer, at the include's
position, and may itself include further fragments. Paths here are
repository-relative POSIX strings; preprocessor conditions are not
interpreted (no fragment include sits inside one).

STUB (layout stage 1, part C): the subset of Shadow Tower's fragments.py that
`kf clangd`, the source audits, `kf clean` and `kf layout trim-includes` call.
Part A (model/manifest) owns this module; replace this file with A's version
when the parts merge. The names and signatures here are the contract.
"""

from __future__ import annotations

from collections.abc import Callable
from dataclasses import dataclass
import posixpath
import re


# A quoted #include line as cpp reads it: after the name only blanks and
# comments may follow (`/* ... */`, `//`, or a block comment continued on the
# next line). cpppsx rejects any other trailing text ("`#include' expects
# \"FILENAME\""), so such a line is not an include. This is the one include
# rule every tool uses (model, manifest, layout, clangd, the audits).
QUOTED_INCLUDE_RE = re.compile(
    r'^\s*#\s*include\s+"([^"\n]+)"\s*(?:/\*.*?\*/\s*)*(?:(?://|/\*).*)?$')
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


def reachable(sources, read: Callable[[str], str | None]) -> set[str]:
    """The fragments any of ``sources`` reaches."""
    return {inclusion.fragment for source in sources
            for inclusion in inclusions(source, read)}
