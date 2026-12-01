"""Generate Clang editor commands from the reconstruction manifest.

Every C unit source gets one ``compile_commands.json`` entry. Every
implementation fragment a unit source includes (``scripts/kf/fragments.py``)
gets one too: the unit's arguments plus ``-include`` of a generated prefix
header, ``build/clangd/prefix/<fragment>.h``, holding the includer text before
the fragment's ``#include`` (quoted includes made absolute, ``#line`` markers
keeping locations in the real files). A fragment opened alone in an editor so
sees every declaration, macro and static the compiler saw before it.

A source or fragment built by several images (a shared body) follows the
selected image (``kf clangd --image``, remembered in ``build/clangd/image``;
default: the largest program, GAME.EXE); when that image does not build it, the
first unit in ``config/units.toml`` order that does supplies the context.
"""

from __future__ import annotations

import json
import os
from pathlib import Path
import re
import shutil
import tempfile

from scripts.kf.fragments import QUOTED_INCLUDE_RE, Inclusion, inclusions, resolve
from scripts.kf.manifest import Manifest, Unit, load as load_manifest
from scripts.kf.paths import REPO
from scripts.kf.retail import IMAGE_KEYS, IMAGE_LAYOUTS, image_key


IMAGES = IMAGE_KEYS
PREFIX_DIRECTORY = "build/clangd/prefix"
CONDITIONAL_OPEN_RE = re.compile(r"^\s*#\s*if(?:n?def)?\b")
CONDITIONAL_CLOSE_RE = re.compile(r"^\s*#\s*endif\b")


def default_image() -> str:
    """The largest program is the default shared-source context."""
    largest = max(IMAGE_LAYOUTS, key=lambda name: IMAGE_LAYOUTS[name].load_size)
    return image_key(largest)


MODES = {
    "modern": ("-x", "c++", "-std=gnu++20"),
    # C89 lets an int function return without a value, as the pinned GCC does.
    "retail": ("-x", "c", "-std=gnu89", "-Wno-error=return-type", "-Wno-return-mismatch"),
}
FLAGS = (
    "--target=mipsel-none-elf", "-march=mips1", "-mabi=32",
    "-ffreestanding", "-fno-builtin", "-undef", "-nostdinc",
)


def environment() -> tuple[str, Path]:
    compiler = shutil.which("clang")
    sdk_value = os.environ.get("PSYQ_INCLUDE")
    if compiler is None or not sdk_value or not Path(sdk_value).is_dir():
        raise ValueError("Clang checks require Clang and PSYQ_INCLUDE; enter nix develop")
    return compiler, Path(sdk_value).resolve()


def selected_mode(mode: str | None = None, *, repo: Path = REPO) -> str:
    context = repo / "build/clangd/mode"
    if mode is None:
        mode = context.read_text(encoding="utf-8").strip() if context.is_file() else "modern"
    if mode not in MODES:
        raise ValueError(f"invalid clangd mode {mode!r}; use modern or retail")
    return mode


def unit_arguments(
    unit: Unit, repo: Path, compiler: str, sdk: Path, *, mode: str = "modern",
) -> list[str]:
    if mode not in MODES:
        raise ValueError(f"invalid Clang mode {mode!r}; use modern or retail")
    return [
        compiler, *MODES[mode], *FLAGS,
        *(["-Werror=implicit-void-ptr-cast"] if mode == "retail" else []),
        "-I", str(repo / "include"), "-I", str(repo / "vendor/include"), "-isystem", str(sdk),
        *(f"-D{define}" for define in unit.defines),
        "-c", str(repo / unit.source),
    ]


def _quoted(path: Path) -> str:
    return '"' + str(path).replace("\\", "\\\\").replace('"', '\\"') + '"'


def prefix_text(inclusion: Inclusion, repo: Path, read) -> str:
    """The includer text a fragment follows, as a header to ``-include``.

    Each file on the include chain contributes its lines before the next
    include under a ``#line`` marker naming it, so diagnostics and
    definitions point into the real file. Quoted includes become absolute
    (the prefix lives elsewhere), and conditionals still open at the cut are
    closed.
    """
    lines: list[str] = []
    depth = 0
    for path, line in inclusion.chain:
        lines.append(f"#line 1 {_quoted(repo / path)}")
        for text in read(path).splitlines()[:line - 1]:
            match = QUOTED_INCLUDE_RE.match(text)
            if match:
                # Keep what follows the name: a comment may continue below.
                name = _quoted(repo / resolve(path, match[1]))
                text = f"#include {name}{text[match.end(1) + 1:]}"
            elif CONDITIONAL_OPEN_RE.match(text):
                depth += 1
            elif CONDITIONAL_CLOSE_RE.match(text):
                depth = max(depth - 1, 0)
            lines.append(text)
    lines.extend(["#endif"] * depth)
    return "\n".join(lines) + "\n"


def _reader(repo: Path):
    texts: dict[str, str | None] = {}

    def read(path: str) -> str | None:
        if path not in texts:
            file = repo / path
            texts[path] = file.read_text(encoding="utf-8") if file.is_file() else None
        return texts[path]

    return read


def fragment_contexts(
    manifest: Manifest, repo: Path, image: str, read=None,
) -> dict[str, tuple[Unit, Inclusion]]:
    """Choose one including unit per fragment, preferring the selected image."""
    read = read or _reader(repo)
    sources = {unit.source for unit in manifest.units}
    selected: dict[str, tuple[Unit, Inclusion]] = {}
    for unit in manifest.units:
        if manifest.profiles[unit.profile].language != "c":
            continue
        for inclusion in inclusions(unit.source, read):
            if inclusion.fragment in sources:
                continue
            previous = selected.get(inclusion.fragment)
            if previous is None or unit.image_key == image != previous[0].image_key:
                selected[inclusion.fragment] = unit, inclusion
    return selected


def prefix_path(repo: Path, fragment: str) -> Path:
    return repo / PREFIX_DIRECTORY / f"{fragment}.h"


def fragment_arguments(
    unit: Unit, fragment: str, prefix: Path, repo: Path, compiler: str, sdk: Path,
    *, mode: str = "modern",
) -> list[str]:
    """The unit's arguments, compiling the fragment after its prefix header."""
    arguments = unit_arguments(unit, repo, compiler, sdk, mode=mode)
    compile_at = arguments.index("-c")
    return [*arguments[:compile_at], "-include", str(prefix), "-c", str(repo / fragment)]


def commands(
    manifest: Manifest, repo: Path, compiler: str, sdk: Path, image: str,
    *, mode: str = "modern", prefixes: dict[Path, str] | None = None,
) -> list[dict]:
    """Select one command per C source and fragment, preferring the requested image.

    ``prefixes``, when given, receives each fragment's prefix header text by
    path for the caller to write.
    """
    selected: dict[str, Unit] = {}
    for unit in manifest.units:
        if manifest.profiles[unit.profile].language != "c":
            continue
        previous = selected.get(unit.source)
        if previous is None or unit.image_key == image:
            selected[unit.source] = unit
    result = []
    for source, unit in sorted(selected.items()):
        path = str(repo / source)
        result.append({
            "directory": str(repo),
            "file": path,
            "arguments": unit_arguments(unit, repo, compiler, sdk, mode=mode),
        })
    read = _reader(repo)
    for fragment, (unit, inclusion) in sorted(
            fragment_contexts(manifest, repo, image, read).items()):
        prefix = prefix_path(repo, fragment)
        if prefixes is not None:
            prefixes[prefix] = prefix_text(inclusion, repo, read)
        result.append({
            "directory": str(repo),
            "file": str(repo / fragment),
            "arguments": fragment_arguments(unit, fragment, prefix, repo, compiler, sdk,
                                            mode=mode),
        })
    return result


def _write_if_changed(path: Path, content: str) -> None:
    if path.is_file() and path.read_text(encoding="utf-8") == content:
        return
    path.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.NamedTemporaryFile(mode="w", encoding="utf-8", dir=path.parent,
                                     prefix=f".{path.name}.", delete=False) as stream:
        temporary = Path(stream.name)
        stream.write(content)
    try:
        temporary.replace(path)
    finally:
        temporary.unlink(missing_ok=True)


def _prune_prefixes(repo: Path, keep: set[Path]) -> None:
    """Drop the prefix headers of fragments no unit includes any more."""
    directory = repo / PREFIX_DIRECTORY
    if not directory.is_dir():
        return
    for path in sorted(directory.rglob("*"), reverse=True):
        if path.is_file() and path not in keep:
            path.unlink()
        elif path.is_dir() and not any(path.iterdir()):
            path.rmdir()


def generate(
    manifest: Manifest | None = None, *, image: str | None = None,
    mode: str | None = None, repo: Path = REPO,
) -> tuple[int, str]:
    repo = repo.resolve()
    context = repo / "build/clangd/image"
    if image is None:
        image = context.read_text(encoding="utf-8").strip() if context.is_file() else default_image()
    if image not in IMAGES:
        raise ValueError(f"invalid clangd image {image!r}; use one of {', '.join(IMAGE_KEYS)}")
    mode = selected_mode(mode, repo=repo)
    compiler, sdk = environment()
    prefixes: dict[Path, str] = {}
    entries = commands(manifest or load_manifest(), repo, compiler, sdk, image, mode=mode,
                       prefixes=prefixes)
    for path, text in prefixes.items():
        _write_if_changed(path, text)
    _prune_prefixes(repo, set(prefixes))
    _write_if_changed(repo / "compile_commands.json", json.dumps(entries, indent=2) + "\n")
    _write_if_changed(context, image + "\n")
    _write_if_changed(repo / "build/clangd/mode", mode + "\n")
    return len(entries), image
