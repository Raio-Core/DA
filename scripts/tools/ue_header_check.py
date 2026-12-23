#!/usr/bin/env python3
"""Unreal Engine C++ header checks for pre-commit.

Checks:
  - Every .h file has #pragma once
  - No template module name leftovers (TP_THIRDPERSON_API, LogTP_ThirdPerson)
  - Copyright header present
"""

import sys
from pathlib import Path

ERRORS = []


def check_file(path: Path) -> None:
    text = path.read_text(encoding="utf-8", errors="replace")

    if path.suffix == ".h" and "#pragma once" not in text:
        ERRORS.append(f"{path}: missing #pragma once")

    for bad in ("TP_THIRDPERSON_API", "LogTP_ThirdPerson"):
        if bad in text:
            ERRORS.append(f"{path}: template module name left over ({bad})")

    if "// Copyright" not in text.splitlines()[0] if text.splitlines() else True:
        # Allow copyright anywhere in first 5 lines
        header = "\n".join(text.splitlines()[:5])
        if "Copyright" not in header:
            ERRORS.append(f"{path}: missing copyright header")


def main() -> int:
    for f in sys.argv[1:]:
        p = Path(f)
        if p.is_file():
            check_file(p)

    for e in ERRORS:
        print(f"::error::{e}", file=sys.stderr)

    return 1 if ERRORS else 0


if __name__ == "__main__":
    sys.exit(main())
