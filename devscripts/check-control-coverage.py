#!/usr/bin/env python3
"""Vehicle-control wrapper for the generic reference-coverage checker.

The generic engine lives in check-reference-coverage.py. This wrapper only
selects the vehicle-controls domain so the common command is short:

    python devscripts/check-control-coverage.py

Add a new domain to config/coverage/reference-domains.json instead of adding
another one-off control script.
"""

from __future__ import annotations

import subprocess
import sys
from pathlib import Path

SCRIPT = Path(__file__).resolve().with_name("check-reference-coverage.py")


def main() -> int:
    return subprocess.call(
        [sys.executable, str(SCRIPT), "--domain", "vehicle-controls", *sys.argv[1:]]
    )


if __name__ == "__main__":
    raise SystemExit(main())
