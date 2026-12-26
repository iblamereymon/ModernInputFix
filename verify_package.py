#!/usr/bin/env python3
"""Verify the packaged checksum manifest, including when Python runs with -O."""
import argparse
import hashlib
from pathlib import Path
import re


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--strict-inventory", action="store_true",
                        help="reject unlisted files in a pristine extracted package")
    args = parser.parse_args()
    root = Path(__file__).resolve().parent
    seen = set()
    listed = {"SHA256SUMS"}
    for number, line in enumerate((root / "SHA256SUMS").read_text(encoding="utf-8").splitlines(), 1):
        match = re.fullmatch(r"([0-9a-f]{64})  (.+)", line)
        if not match:
            raise SystemExit(f"SHA256SUMS line {number}: expected a digest and a file name")
        expected, name = match.groups()
        path = (root / name).resolve()
        if Path(name).is_absolute() or root not in path.parents or not path.is_file():
            raise SystemExit(f"{name}: missing or outside package")
        if path in seen:
            raise SystemExit(f"{name}: duplicate entry")
        if hashlib.sha256(path.read_bytes()).hexdigest() != expected:
            raise SystemExit(f"{name}: checksum mismatch")
        seen.add(path)
        listed.add(Path(name).as_posix())
    if not seen:
        raise SystemExit("SHA256SUMS has no entries")
    if args.strict_inventory:
        actual = {p.relative_to(root).as_posix() for p in root.rglob("*") if p.is_file() or p.is_symlink()}
        unexpected = sorted(actual - listed)
        if unexpected:
            raise SystemExit("Unlisted packaged files: " + ", ".join(unexpected))
        if listed != actual:
            raise SystemExit("Non-canonical or absent manifest paths: " + ", ".join(sorted(listed - actual)))
    print("PASS:", len(seen), "packaged hashes")


if __name__ == "__main__":
    main()
