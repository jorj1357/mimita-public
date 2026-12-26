#!/usr/bin/env python3
"""Validate the PC VR capability matrix structure and status vocabulary.

This does not prove parity. It rejects malformed rows, missing required columns,
duplicate IDs, and impossible status claims. Runtime parity remains owned by the
paired `vr.capability.checked` proof workflow (task-vr-09).
"""
from __future__ import annotations
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
MATRIX = ROOT / "docs/specs/vr/pc-vr-capability-matrix.md"
REQUIRED_COLUMNS = 9
STATUSES = ("unproven", "proven", "blocked", "limitation", "inc")

def main() -> int:
    if not MATRIX.is_file():
        print(f"missing matrix: {MATRIX}", file=sys.stderr)
        return 2
    rows = []
    errors = []
    for lineno, line in enumerate(MATRIX.read_text(encoding="utf-8").splitlines(), 1):
        if not line.startswith("| ") or line.startswith("|---"):
            continue
        cells = [c.strip() for c in line.strip().strip("|").split("|")]
        if not cells or not (cells[0].startswith("CAP-") or cells[0].startswith("INC-")):
            continue
        rows.append((lineno, cells))
        cap = cells[0]
        status = cells[-1].lower()
        if cap.startswith("CAP-"):
            if len(cells) != REQUIRED_COLUMNS:
                errors.append(f"line {lineno}: {cap} has {len(cells)} columns, expected {REQUIRED_COLUMNS}")
                continue
            if not any(s in status for s in ("unproven", "proven", "blocked", "limitation")):
                errors.append(f"line {lineno}: {cap} has invalid status {cells[-1]!r}")
            if "proven" in status and "unproven" not in status:
                # Any proof claim must name a journal/run/evidence reference in
                # the row; the validator intentionally refuses bare claims.
                if not re.search(r"(run|journal|event_ref|checked)", " ".join(cells), re.I):
                    errors.append(f"line {lineno}: {cap} claims proven without run/journal/event ref")
            for i, cell in enumerate(cells[1:], 1):
                if not cell:
                    errors.append(f"line {lineno}: {cap} empty column {i}")
        elif cap.startswith("INC-"):
            if len(cells) < 4:
                errors.append(f"line {lineno}: {cap} incomplete INC row")
    ids = [c[0] for _, c in rows]
    for dup in sorted({x for x in ids if ids.count(x) > 1}):
        errors.append(f"duplicate row id: {dup}")
    caps = [x for x in ids if x.startswith("CAP-")]
    print(f"VR capability matrix: {len(caps)} CAP rows, {len(ids)-len(caps)} INC rows")
    if caps != [f"CAP-{i:02d}" for i in range(1, 50)]:
        errors.append("CAP rows are not the complete CAP-01..CAP-49 baseline")
    print(f"Rows checked: {len(rows)}; errors: {len(errors)}")
    for e in errors:
        print("ERROR:", e, file=sys.stderr)
    return 1 if errors else 0

if __name__ == "__main__":
    raise SystemExit(main())
