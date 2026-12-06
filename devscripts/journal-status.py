#!/usr/bin/env python3
"""Read-only journal size, rotation, and retention status.

Usage:
  python devscripts/journal-status.py
  python devscripts/journal-status.py --run 20261206_002739
  python devscripts/journal-status.py --run 20261206_002739 --top 15

This never edits, rotates, prunes, or starts/stops anything. It reports what
the structured logger is doing so an agent can answer "are we running out of
space or losing the active run's events?" with evidence.
"""

from __future__ import annotations

import argparse
import json
import shutil
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
LOGS = ROOT / "logs"
CONFIG = ROOT / "config" / "debuglogger.json"


def dir_bytes(path: Path) -> int:
    total = 0
    for item in path.rglob("*"):
        try:
            if item.is_file():
                total += item.stat().st_size
        except OSError:
            pass
    return total


def storage_limits() -> tuple[int, int]:
    try:
        data = json.loads(CONFIG.read_text(encoding="utf-8"))
        limits = data.get("storage_limits", {})
        return (int(limits.get("per_segment_bytes", 100_000_000)),
                int(limits.get("total_log_tree_bytes", 7_000_000_000)))
    except (OSError, ValueError, TypeError):
        return (100_000_000, 7_000_000_000)


def find_run(value: str) -> Path | None:
    if not value:
        return None
    path = Path(value)
    if path.is_dir():
        return path
    matches = list(LOGS.glob(f"*/{value}"))
    if not matches:
        matches = list(LOGS.glob(f"*/{value}*"))
    return matches[0] if matches else None


def run_rows(run: Path) -> list[tuple[str, int, int, str]]:
    rows = []
    for role in sorted(run.iterdir()):
        if not role.is_dir():
            continue
        files = sorted(role.glob("events*.jsonl"))
        if not files:
            continue
        total = sum(f.stat().st_size for f in files if f.is_file())
        newest = max((f.stat().st_mtime for f in files if f.is_file()),
                     default=0.0)
        rows.append((role.name, total, len(files),
                     str(newest)))
    return rows


def top_events(run: Path, limit: int) -> list[tuple[int, str, int]]:
    by: dict[str, list[int]] = {}
    for path in run.glob("*/events*.jsonl"):
        try:
            with path.open("r", encoding="utf-8", errors="replace") as handle:
                for line in handle:
                    if '"event":"' not in line:
                        continue
                    try:
                        row = json.loads(line)
                    except json.JSONDecodeError:
                        continue
                    event = str(row.get("event", "?"))
                    slot = by.setdefault(event, [0, 0])
                    slot[0] += 1
                    slot[1] += len(line.encode("utf-8"))
        except OSError:
            continue
    return sorted(((size, event, count) for event, (count, size) in by.items()),
                  reverse=True)[:limit]


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--run", default="", help="run id or run directory")
    parser.add_argument("--top", type=int, default=10,
                        help="top events by bytes for the selected run")
    args = parser.parse_args()

    per_segment, total_cap = storage_limits()
    total = dir_bytes(LOGS)
    usage = shutil.disk_usage(ROOT.anchor or "C:\\")
    print(f"logs_root={LOGS}")
    print(f"total_logs={total / 1e9:.2f} GB "
          f"({total / total_cap * 100:.1f}% of {total_cap / 1e9:.1f} GB cap)")
    print(f"per_segment={per_segment / 1e6:.0f} MB "
          f"free_disk={usage.free / 1e9:.2f} GB")
    print(f"retention_note=older non-pinned runs are pruned when the tree "
          f"exceeds the cap; the active run is retained while it is active")

    run = find_run(args.run)
    if run is None:
        print("selected_run=none (pass --run <id|dir> for per-run detail)")
        return 0
    print(f"selected_run={run} bytes={dir_bytes(run) / 1e6:.1f} MB")
    for role, size, segments, newest in run_rows(run):
        print(f"  {role:10s} {size / 1e6:8.1f} MB segments={segments} "
              f"newest_mtime={float(newest):.0f}")
    if args.top > 0:
        print("top events by bytes:")
        for size, event, count in top_events(run, args.top):
            print(f"  {size / 1e6:8.1f} MB {count:8d} {event}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
