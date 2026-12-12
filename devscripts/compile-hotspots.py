#!/usr/bin/env python3
"""Rank compile hotspots and high-fanout headers from existing build evidence.

Reads `.dev/build-timings/*.json` (no compiler, no build) and scans source
includes. Output is the measured input for translation-unit splits and header
hygiene; it does not change code.
"""

from __future__ import annotations

import argparse
import collections
import json
import re
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
TIMINGS = ROOT / ".dev" / "build-timings"
SRC = ROOT / "src"
INCLUDE = re.compile(r'^\s*#\s*include\s*[<"]([^>"]+)[>"]', re.MULTILINE)


def translation_unit_rows() -> dict[str, dict]:
    rows: dict[str, dict] = {}
    for path in sorted(TIMINGS.glob("*.json")):
        try:
            data = json.loads(path.read_text(encoding="utf-8"))
        except (OSError, json.JSONDecodeError):
            continue
        units = data.get("slowest_translation_units")
        if not isinstance(units, list):
            postmortem = data.get("postmortem")
            units = (postmortem.get("slowest_translation_units")
                     if isinstance(postmortem, dict) else None)
        if not isinstance(units, list):
            units = []
        for unit in units:
            if not isinstance(unit, dict):
                continue
            source = str(unit.get("path") or "")
            seconds = unit.get("compile_seconds")
            if not source or not isinstance(seconds, (int, float)):
                continue
            row = rows.setdefault(source, {"count": 0, "max_seconds": 0.0,
                                           "sum_seconds": 0.0})
            row["count"] += 1
            row["max_seconds"] = max(row["max_seconds"], float(seconds))
            row["sum_seconds"] += float(seconds)
    return rows


def header_fanout() -> dict[str, int]:
    counts: collections.Counter[str] = collections.Counter()
    for path in SRC.rglob("*"):
        if path.suffix not in (".cpp", ".cc", ".c", ".h", ".hpp"):
            continue
        try:
            text = path.read_text(encoding="utf-8", errors="ignore")
        except OSError:
            continue
        for match in INCLUDE.finditer(text):
            target = match.group(1).replace("\\", "/")
            if target.startswith("src/"):
                target = target[4:]
            if not (SRC / target).is_file():
                continue
            counts[target] += 1
    return dict(counts)


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--top", type=int, default=20)
    parser.add_argument("--json", action="store_true")
    args = parser.parse_args()

    units = translation_unit_rows()
    headers = header_fanout()
    top_units = sorted(units.items(),
                       key=lambda item: (-item[1]["max_seconds"],
                                         -item[1]["count"]))[:args.top]
    top_headers = sorted(headers.items(),
                         key=lambda item: -item[1])[:args.top]
    payload = {
        "translation_units": [
            {"path": path, **row} for path, row in top_units],
        "headers": [
            {"header": header, "direct_includes": count}
            for header, count in top_headers],
    }
    if args.json:
        print(json.dumps(payload, indent=2))
        return 0
    print("Translation units by measured compile seconds")
    for path, row in top_units:
        print(f"  {row['max_seconds']:8.1f}s max  {row['count']:2d}x  {path}")
    print("\nHeaders by direct include count")
    for header, count in top_headers:
        print(f"  {count:4d}  {header}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
