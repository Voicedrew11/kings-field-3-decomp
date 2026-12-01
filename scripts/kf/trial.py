"""Compile one unit source and compare it per function against its module target.

This is the fast inner loop of a matching campaign: it compiles the unit's
source (or an alternative file with the same claims) with the unit's profile
into a scratch object, then prints, for every claimed function, whether the
instruction stream and ordered relocations are identical to the carved retail
run. Nothing under build/objdiff changes; `kf match` remains the recorded
comparison.

`--function NAME` finds the unit (and the fragment holding NAME) in
build/gen/bindings.tsv and reports that function alone. An alternative
`--source` compiles with the real unit source's directory on the include path,
so its relative fragment includes resolve as they do in the unit.
"""

from __future__ import annotations

import argparse
import difflib
import os
import re
import shutil
import subprocess
import tempfile
from pathlib import Path

from scripts.kf import compile as compiler
from scripts.kf.manifest import load as load_manifest
from scripts.kf.parser_machine import _ObjectFile, _load_object
from scripts.kf.paths import BUILD, REPO
from scripts.kf.retail import IMAGE_NAMES, read_tsv

BINDINGS = BUILD / "gen" / "bindings.tsv"

INSTRUCTION_RE = re.compile(r"^\s*([0-9a-f]+):\s+[0-9a-f]{8}\s+(.*)$")
RELOCATION_RE = re.compile(r"^\s*([0-9a-f]+):\s+(R_MIPS\S+)\s+(.*)$")
SECTION_RE = re.compile(r"^Disassembly of section (.*):$")
ABSOLUTE_TARGET_RE = re.compile(r"\b[0-9a-f]+ <([^>]+)>")


def listing(path: Path, obj: _ObjectFile | None = None) -> dict[str, list[str]]:
    """Normalized lines inside ELF function extents, including terminal nops."""
    obj = obj or _load_object(path)
    objdump = shutil.which("mipsel-linux-gnu-objdump")
    if objdump is None:
        raise RuntimeError("mipsel-linux-gnu-objdump not found; enter nix develop")
    output = subprocess.run(
        [objdump, "-drz", str(path)], capture_output=True, text=True, check=True
    ).stdout
    rows: dict[tuple[str, int], list[str]] = {}
    section = ""
    for line in output.splitlines():
        heading = SECTION_RE.match(line)
        if heading:
            section = heading.group(1)
            continue
        instruction = INSTRUCTION_RE.match(line)
        if instruction:
            # Branch targets print as section offsets; keep only the
            # symbol-relative form so a size change in an earlier function of
            # the module does not shift every later target.
            text = ABSOLUTE_TARGET_RE.sub(r"<\1>", instruction.group(2).strip())
            rows.setdefault((section, int(instruction.group(1), 16)), []).append(text)
            continue
        relocation = RELOCATION_RE.match(line)
        if relocation:
            rows.setdefault((section, int(relocation.group(1), 16)), []).append(
                f"  {relocation.group(2)} {relocation.group(3)}")
    functions: dict[str, list[str]] = {}
    for fn in obj.symbols:
        if fn.kind != "STT_FUNC" or fn.section is None:
            continue
        if fn.size <= 0 or fn.size % 4 or fn.value % 4:
            raise ValueError(f"{path}: {fn.name}: missing/unaligned ELF function extent")
        lines: list[str] = []
        for offset in range(fn.value, fn.value + fn.size, 4):
            decoded = rows.get((fn.section, offset))
            if decoded is None:
                raise ValueError(f"{path}: {fn.name}: no disassembly at +0x{offset - fn.value:x}")
            lines.extend(decoded)
        functions[fn.name] = lines
    return functions


def find_function(name: str, image: str | None = None,
                  bindings: Path = BINDINGS) -> dict[str, str]:
    """The bindings.tsv row of function NAME (unit, source fragment, line).

    IMAGE (a key such as `fdat_011` or an image name) picks one image when a
    shared fragment (src/fdat/shared/*.inc) defines NAME in several.
    """
    if not bindings.is_file():
        raise ValueError(f"{bindings}: missing; run `kf analyze` first (delink writes it)")
    _fields, rows = read_tsv(bindings)
    wanted = IMAGE_NAMES.get(image, image) if image else None
    found = [row for row in rows if row["kind"] == "function" and row["name"] == name
             and (wanted is None or row["image"] == wanted)]
    if not found:
        raise ValueError(f"{name!r} is not a claimed function"
                         + (f" of {wanted}" if wanted else ""))
    if len(found) > 1:
        shown = ", ".join(f"{row['image']} ({row['unit']})" for row in found)
        raise ValueError(f"{name!r} is claimed in several images: {shown}; pass --image")
    return found[0]


def compare(unit_name: str | None, source: Path | None, context: int,
            *, flow: bool = True, function: str | None = None,
            image: str | None = None) -> int:
    if unit_name is None and function is None:
        raise ValueError("kf try needs --unit or --function")
    if function is not None:
        row = find_function(function, image)
        if unit_name is not None and unit_name != row["unit"]:
            raise ValueError(f"{function!r} belongs to unit {row['unit']!r}, not {unit_name!r}")
        unit_name = row["unit"]
        print(f"{function}: unit {unit_name}, {row['source']}:{row['line']}")
    manifest = load_manifest()
    unit = manifest.by_name().get(unit_name)
    if unit is None:
        raise ValueError(f"unknown unit {unit_name!r}")
    if not unit.functions:
        raise ValueError(
            f"{unit_name!r} is data-only; compare its sections in the objdiff report"
        )
    selected = unit.functions
    if function is not None:
        selected = tuple(item for item in unit.functions if item.symbol == function)
        if not selected:
            raise ValueError(f"{function!r} is not claimed by {unit_name} "
                             "(build/gen/bindings.tsv is stale; run `kf analyze`)")
    profile = manifest.profiles[unit.profile]
    target = BUILD / "delink" / unit.image_key / "modules" / unit.object_name
    if not target.is_file():
        raise ValueError(f"{target}: module target is missing; run `kf analyze` first")
    includes = [REPO / "include", REPO / "vendor/include"]
    if source is not None:
        # An alternative unit source elsewhere still reaches the unit's
        # fragments by their relative includes (cpp tries -I after the
        # including file's own directory).
        includes.insert(0, unit.source_path.parent)
    idx = None
    if os.environ.get("PSYQ_INCLUDE"):
        includes.append(Path(os.environ["PSYQ_INCLUDE"]))
    with tempfile.TemporaryDirectory(prefix="kf-try-") as directory:
        output = Path(directory) / unit.object_name
        compiler.compile_source(
            source or unit.source_path,
            unit.image,
            output,
            BUILD / "delink",
            profile.optimization,
            profile.small_data,
            profile.aspsx_version,
            tuple(includes),
            profile.cc1_flags,
            profile.compiler,
            defines=unit.defines,
        )
        base_object = _load_object(output)
        base = listing(output, base_object)
    target_object = _load_object(target)
    expected = listing(target, target_object)
    exact = 0
    for claimed in selected:
        want = expected.get(claimed.symbol, [])
        have = base.get(claimed.symbol)
        if have is None:
            print(f"MISSING {claimed.symbol}: not defined by the compiled object")
            continue
        if want == have:
            exact += 1
            print(f"SAME    {claimed.symbol} (listing only)")
            continue
        ratio = difflib.SequenceMatcher(None, want, have).ratio() * 100
        print(f"DIFF    {claimed.symbol} ({ratio:.1f}% similar; < target, > compiled)")
        if flow:
            from scripts.kf.sema.index import index
            from scripts.kf.trial_flow import compare_flow, object_flow

            if idx is None:
                idx = index(unit.image)
            binding = idx.function(claimed.va)
            if binding is not None:
                for clue in compare_flow(object_flow(target_object, binding, idx),
                                         object_flow(base_object, binding, idx)):
                    print("    " + clue)
        for line in difflib.unified_diff(want, have, "target", "compiled", n=context, lineterm=""):
            if line.startswith(("---", "+++")):
                continue
            print("    " + line.replace("\t", " "))
    print(f"{exact}/{len(selected)} identical listings in {unit.unit}; "
          "strict exactness requires kf match")
    return 0 if exact == len(selected) else 1


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--unit")
    parser.add_argument("--function", help="compare one function; finds its unit in bindings.tsv")
    parser.add_argument("--image", help="image key when --function is shared by several images")
    parser.add_argument("--source", type=Path, help="alternative source with the same claims")
    parser.add_argument("--context", type=int, default=2)
    parser.add_argument("--no-flow", action="store_true",
                        help="skip CFG/flow clues for faster iterative listing comparisons")
    args = parser.parse_args()
    if args.unit is None and args.function is None:
        parser.error("--unit or --function is required")
    return compare(args.unit, args.source, args.context, flow=not args.no_flow,
                   function=args.function, image=args.image)


if __name__ == "__main__":
    raise SystemExit(main())
