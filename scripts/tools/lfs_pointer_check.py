#!/usr/bin/env python3
"""Check that tracked binary assets are Git LFS pointers."""

import sys
from pathlib import Path


def is_lfs_pointer(path: Path) -> bool:
    try:
        with path.open("rb") as f:
            header = f.read(40)
        return b"git-lfs" in header
    except Exception:
        return False


def main() -> int:
    bad = []
    for f in sys.argv[1:]:
        p = Path(f)
        if p.is_file() and not is_lfs_pointer(p):
            bad.append(str(p))

    for b in bad:
        print(f"::error::Not an LFS pointer: {b}", file=sys.stderr)

    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
