"""Build and launch hash-controlled retail and reconstructed disc images."""

from __future__ import annotations

import argparse
import hashlib
import os
import re
from pathlib import Path

from scripts.kf.local_config import configured_retail_dir, validate_retail_dir
from scripts.kf.retail import IMAGE_DISC_FILES, RETAIL_DISC, image_key
from scripts.psxbuild.disc import (
    _tables as _tables,
    _edc as _edc,
    _ecc as _ecc,
    iso_files,
    regenerate_sector as regenerate_sector,
    write_cue as write_cue,
    EDC_TABLE as EDC_TABLE,
    ECC_FORWARD as ECC_FORWARD,
    ECC_BACKWARD as ECC_BACKWARD,
)


SECTOR_SIZE = 2352
PAYLOAD_OFFSET = 24
PAYLOAD_SIZE = 2048


def _patches(raw: bytes) -> tuple[tuple[str, str, int, Path], ...]:
    """Each image, its root disc file, that file's ISO LBA, and its linked output path."""
    files = iso_files(raw)
    patches = []
    for image, disc_file in IMAGE_DISC_FILES.items():
        if disc_file not in files:
            raise ValueError(f"{disc_file}: missing from the disc root")
        key = image_key(image)
        patches.append((image, disc_file, files[disc_file][0], Path(key) / image))
    return tuple(patches)


def _sha256(data: bytes) -> str:
    return hashlib.sha256(data).hexdigest()


def _cue_bin(cue: Path) -> Path:
    matches: list[str] = []
    pattern = re.compile(r'^\s*FILE\s+(?:"([^"]+)"|(\S+))\s+BINARY\s*$', re.IGNORECASE)
    for line in cue.read_text(encoding="utf-8-sig").splitlines():
        match = pattern.match(line)
        if match:
            matches.append(match.group(1) or match.group(2))
    if len(matches) != 1:
        raise ValueError(f"{cue}: expected exactly one binary FILE entry")
    path = Path(matches[0])
    return (path if path.is_absolute() else cue.parent / path).resolve()


def _disc_from_directory(directory: Path) -> Path:
    cues = sorted(directory.glob("*.cue"))
    if len(cues) == 1:
        return _cue_bin(cues[0])
    bins = sorted(directory.glob("*.bin"))
    if not cues and len(bins) == 1:
        return bins[0].resolve()
    raise ValueError(
        f"{directory}: expected exactly one .cue, or exactly one .bin when no cue exists"
    )


def retail_disc() -> Path:
    configured = os.environ.get("KF_RETAIL_DISC")
    if configured:
        path = Path(configured).expanduser().resolve()
    else:
        path = configured_retail_dir().parent
    if path.is_dir():
        path = _disc_from_directory(path)
    elif path.suffix.casefold() == ".cue":
        path = _cue_bin(path)
    if not path.is_file():
        raise ValueError(f"{path}: retail disc binary is missing")
    data = path.read_bytes()
    digest = _sha256(data)
    if digest != RETAIL_DISC.sha256:
        raise ValueError(
            f"{path}: retail disc SHA-256 {digest} does not match {RETAIL_DISC.serial}"
        )
    return path


def retail_resources(disc: Path) -> Path:
    try:
        return configured_retail_dir()
    except ValueError:
        return validate_retail_dir(disc.parent / "disc")


def build_candidate(repo: Path, disc: Path, output: Path) -> Path:
    resources = retail_resources(disc)
    candidate_root = Path(
        os.environ.get("KF_CANDIDATE_DIR", str(repo / "build/link"))
    ).expanduser().resolve()
    raw = bytearray(disc.read_bytes())

    patches = _patches(raw)
    selected_text = os.environ.get("KF_CANDIDATE_IMAGES", ",".join(IMAGE_DISC_FILES))
    selected = {name.strip().upper() for name in selected_text.split(",") if name.strip()}
    known = {name for name, _, _, _ in patches}
    if not selected or selected - known:
        choices = ", ".join(sorted(known))
        raise ValueError(f"KF_CANDIDATE_IMAGES must select from: {choices}")

    for name, _disc_file, lba, relative in patches:
        if name not in selected:
            continue
        retail = (resources / name).read_bytes()
        candidate_path = candidate_root / relative
        if not candidate_path.is_file():
            raise ValueError(f"{candidate_path}: linked candidate executable is missing")
        candidate = candidate_path.read_bytes()
        if not candidate.startswith(b"PS-X EXE"):
            raise ValueError(f"{candidate_path}: not a PS-X EXE")
        if len(candidate) > len(retail):
            raise ValueError(
                f"{candidate_path}: {len(candidate)} bytes exceed the {len(retail)}-byte retail extent"
            )

        payload = candidate + bytes(len(retail) - len(candidate))
        for offset in range(0, len(payload), PAYLOAD_SIZE):
            sector_number = lba + offset // PAYLOAD_SIZE
            start = sector_number * SECTOR_SIZE
            sector = bytearray(raw[start : start + SECTOR_SIZE])
            retail_chunk = retail[offset : offset + PAYLOAD_SIZE]
            if sector[PAYLOAD_OFFSET : PAYLOAD_OFFSET + PAYLOAD_SIZE] != retail_chunk:
                raise ValueError(f"{name}: retail disc payload mismatch at LBA {sector_number}")
            sector[PAYLOAD_OFFSET : PAYLOAD_OFFSET + PAYLOAD_SIZE] = payload[
                offset : offset + PAYLOAD_SIZE
            ]
            regenerate_sector(sector)
            raw[start : start + SECTOR_SIZE] = sector

        print(
            f"[kf-run-candidate] {name}: {len(candidate)} linked bytes, "
            f"{len(retail) - len(candidate)} zero-filled bytes",
            flush=True,
        )

    temporary = output.with_name(f".{output.name}.{os.getpid()}.tmp")
    temporary.write_bytes(raw)
    temporary.replace(output)
    print(f"[kf-run-candidate] disc SHA-256: {_sha256(raw)}", flush=True)
    return output


def emulator(mode: str) -> tuple[Path, Path]:
    """PCSX-Redux and its BIOS from the boot shell, or a clear refusal."""
    paths = [os.environ.get(name, "") for name in ("PCSX_REDUX_BIN", "PCSX_REDUX_BIOS")]
    if not all(paths) or not all(Path(path).is_file() for path in paths):
        raise SystemExit(
            f"[kf-run-{mode}] PCSX-Redux is not in this shell. Run this inside "
            "`nix develop .#boot`, or set PCSX_REDUX_BIN and PCSX_REDUX_BIOS to an "
            "emulator and its BIOS. The flake's pinned PCSX-Redux download is gone; "
            "see docs/executable-linking.md#boot-shell. --prepare-only needs no emulator.")
    return Path(paths[0]), Path(paths[1])


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("mode", choices=("retail", "candidate"))
    parser.add_argument("--prepare-only", action="store_true")
    args, pcsx_args = parser.parse_known_args()

    repo = Path(os.environ.get("KINGS_FIELD_DIR", Path.cwd())).resolve()
    output = repo / "build/emulator"
    output.mkdir(parents=True, exist_ok=True)
    disc = retail_disc()
    if args.mode == "candidate":
        disc = build_candidate(repo, disc, output / "candidate.bin")
        cue = write_cue(output / "candidate.cue", disc)
    else:
        cue = write_cue(output / "retail.cue", disc)

    if args.prepare_only:
        print(f"[kf-run-{args.mode}] prepared {cue}", flush=True)
        return 0

    pcsx, bios = emulator(args.mode)
    extra = pcsx_args[1:] if pcsx_args[:1] == ["--"] else pcsx_args
    command = [str(pcsx), "-run", "-bios", str(bios), "-iso", str(cue), *extra]
    print(f"[kf-run-{args.mode}] launching {cue}", flush=True)
    os.execv(str(pcsx), command)


if __name__ == "__main__":
    raise SystemExit(main())
