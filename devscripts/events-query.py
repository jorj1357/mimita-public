#!/usr/bin/env python3
"""Summarize MiMITA canonical JSONL journals by event type.

Why this exists: a 24-NPC payload run can write ~100 MB in a few minutes, and
the useful facts are buried under per-tick/per-pellet/per-collision records. This
tool streams a run journal (or a whole run directory) once and reports event
counts, bytes, and per-event rate so an agent can see what dominates the journal
before reading a single event body.

It reads journals only. It does not prove compilation, visuals, or gameplay
acceptance.

Examples:
  python devscripts/events-query.py 20261206_020520 --stats
  python devscripts/events-query.py 20261206_020520 --stats --top 25
  python devscripts/events-query.py 20261206_020520 --preset payload-cart --stats
  python devscripts/events-query.py logs/2026-12-06/20261206_020520/server-01 \
      --event "npc.*" --event "payload.*" --json
"""
from __future__ import annotations

import argparse
import fnmatch
import json
import sys
from collections import defaultdict
from dataclasses import dataclass, field
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
LOGS = ROOT / "logs"

# A focused slice for the payload-NPC-at-cart investigation. Kept here so an
# agent does not have to retype the event set each time.
PRESETS = {
    "payload-cart": {
        "payload.*",
        "npc.home",
        "npc.window",
        "npc.target-changed",
        "npc.target-decision",
        "npc.target-sense",
        "npc.utility-decision",
        "npc.attack-gate",
        "npc.fire-gate",
        "npc.fire-blocked",
        "npc.shot",
        "npc.engage-summary",
        "npc.path-progress",
        "npc.reversal",
        "npc.corner-stuck",
        "npc.nav.result",
        "npc.telemetry-window",
        "payload.cart-summary",
        "performance.server-tick-window",
        "performance.server.tick-stall",
    },
}


@dataclass
class EventStat:
    count: int = 0
    bytes: int = 0
    first_t: float | None = None
    last_t: float | None = None


@dataclass
class RunScan:
    run_id: str = ""
    journals: list[Path] = field(default_factory=list)
    total_events: int = 0
    total_bytes: int = 0
    bad_lines: int = 0
    first_t: float | None = None
    last_t: float | None = None
    stats: dict[str, EventStat] = field(default_factory=lambda: defaultdict(EventStat))


def resolve_run(argument: str | None) -> list[Path]:
    """Return the event journal files for a run id, dir, or journal path."""
    if argument is None:
        candidates = [p for p in LOGS.rglob("events*.jsonl") if p.is_file()]
        if not candidates:
            return []
        chosen = max(candidates, key=lambda p: p.stat().st_mtime)
        return [chosen]

    candidate = Path(argument)
    if not candidate.is_absolute():
        candidate = (Path.cwd() / candidate).resolve()
    if candidate.exists():
        if candidate.is_file():
            return [candidate]
        return sorted(candidate.glob("*/events*.jsonl")) or sorted(
            candidate.glob("**/events*.jsonl")
        )

    matches: list[Path] = []
    for path in LOGS.rglob(str(argument)):
        if not path.is_dir():
            continue
        journals = sorted(path.glob("*/events*.jsonl"))
        if journals or (path / "run.json").exists():
            matches.append(path)
    if not matches:
        return []
    chosen = max(matches, key=lambda p: p.stat().st_mtime)
    return sorted(chosen.glob("*/events*.jsonl"))


def matches_event(name: str, patterns: list[str] | None) -> bool:
    if not patterns:
        return True
    for pattern in patterns:
        if fnmatch.fnmatchcase(name, pattern):
            return True
    return False


def iter_records(journals: list[Path], patterns: list[str] | None = None):
    """Stream (record, line_bytes, event_name) from the journals.

    The one journal reader for npc-observe.py and other analyzers; it applies
    the same event filter and byte sizing as scan() so a bundle cannot disagree
    with --stats.
    """
    for journal in journals:
        try:
            handle = journal.open("r", encoding="utf-8", errors="replace")
        except OSError as exc:
            print(f"warning: cannot read {journal}: {exc}", file=sys.stderr)
            continue
        with handle:
            for line in handle:
                length = len(line.encode("utf-8"))
                stripped = line.strip()
                if not stripped:
                    continue
                try:
                    record = json.loads(stripped)
                except json.JSONDecodeError:
                    continue
                name = str(record.get("event") or record.get("type") or "?")
                if patterns and not matches_event(name, patterns):
                    continue
                yield record, length, name


def scan(journals: list[Path], patterns: list[str] | None) -> RunScan:
    result = RunScan(journals=journals)
    if journals:
        parent = journals[0].parent
        result.run_id = parent.parent.name if parent.name else parent.name
    for journal in journals:
        try:
            handle = journal.open("r", encoding="utf-8", errors="replace")
        except OSError as exc:
            print(f"warning: cannot read {journal}: {exc}", file=sys.stderr)
            continue
        with handle:
            for line in handle:
                length = len(line.encode("utf-8"))
                result.total_bytes += length
                stripped = line.strip()
                if not stripped:
                    continue
                try:
                    record = json.loads(stripped)
                except json.JSONDecodeError:
                    result.bad_lines += 1
                    continue
                name = str(record.get("event") or record.get("type") or "?")
                if not matches_event(name, patterns):
                    continue
                result.total_events += 1
                stat = result.stats[name]
                stat.count += 1
                stat.bytes += length
                t = record.get("t")
                if isinstance(t, (int, float)):
                    if stat.first_t is None or t < stat.first_t:
                        stat.first_t = float(t)
                    if stat.last_t is None or t > stat.last_t:
                        stat.last_t = float(t)
                    if result.first_t is None or t < result.first_t:
                        result.first_t = float(t)
                    if result.last_t is None or t > result.last_t:
                        result.last_t = float(t)
    return result


def human_bytes(value: int) -> str:
    size = float(value)
    for unit in ("B", "KB", "MB", "GB"):
        if size < 1024.0 or unit == "GB":
            return f"{size:.1f} {unit}"
        size /= 1024.0
    return f"{value} B"


def print_stats(scan_result: RunScan, top: int) -> None:
    duration = 0.0
    if scan_result.first_t is not None and scan_result.last_t is not None:
        duration = max(0.0, scan_result.last_t - scan_result.first_t)
    print(f"run: {scan_result.run_id}")
    for journal in scan_result.journals:
        print(f"  journal: {journal}")
    print(
        f"events: {scan_result.total_events}  "
        f"journal bytes: {human_bytes(scan_result.total_bytes)}  "
        f"window: {duration:.1f}s"
    )
    if duration > 0.0:
        print(
            f"rate: {scan_result.total_events / duration:.1f} events/s  "
            f"{human_bytes(int(scan_result.total_bytes / duration))}/s"
        )
        print(
            f"journal rate: "
            f"{scan_result.total_bytes * 60.0 / duration / (1024.0 * 1024.0):.2f} MB/min"
        )
    if scan_result.bad_lines:
        print(f"bad json lines: {scan_result.bad_lines}")
    if not scan_result.stats:
        print("no matching events")
        return

    by_count = sorted(
        scan_result.stats.items(), key=lambda kv: kv[1].count, reverse=True
    )
    by_bytes = sorted(
        scan_result.stats.items(), key=lambda kv: kv[1].bytes, reverse=True
    )
    print(f"\nTop {min(top, len(by_count))} by count:")
    print(f"  {'event':<44}{'count':>10}{'bytes':>14}{'events/s':>12}")
    for name, stat in by_count[:top]:
        rate = stat.count / duration if duration > 0.0 else 0.0
        print(
            f"  {name:<44}{stat.count:>10}{human_bytes(stat.bytes):>14}"
            f"{rate:>12.2f}"
        )
    print(f"\nTop {min(top, len(by_bytes))} by bytes:")
    print(
        f"  {'event':<44}{'bytes':>14}{'count':>10}{'events/s':>10}"
        f"{'MB/min':>9}{'share':>8}"
    )
    for name, stat in by_bytes[:top]:
        share = (
            100.0 * stat.bytes / scan_result.total_bytes
            if scan_result.total_bytes
            else 0.0
        )
        rate = stat.count / duration if duration > 0.0 else 0.0
        mb_per_min = (
            stat.bytes * 60.0 / duration / (1024.0 * 1024.0)
            if duration > 0.0
            else 0.0
        )
        print(
            f"  {name:<44}{human_bytes(stat.bytes):>14}"
            f"{stat.count:>10}{rate:>10.2f}{mb_per_min:>9.2f}{share:>7.1f}%"
        )
    retired = [
        name
        for name in (
            "npc.movement-commitment-created",
            "npc.collision.fall-sample",
            "npc.attack-gate",
            "npc.pursuit-state",
            "npc.shot",
        )
        if name in scan_result.stats
    ]
    if retired:
        ranked = [name for name, _ in by_bytes[:5]]
        noisy = [name for name in retired if name in ranked]
        if noisy:
            print(
                "\nbudget warning: retired/noisy type in top five by bytes: "
                + ", ".join(noisy)
            )


def to_json(scan_result: RunScan) -> dict:
    duration = 0.0
    if scan_result.first_t is not None and scan_result.last_t is not None:
        duration = max(0.0, scan_result.last_t - scan_result.first_t)
    return {
        "run_id": scan_result.run_id,
        "journals": [str(j) for j in scan_result.journals],
        "total_events": scan_result.total_events,
        "total_bytes": scan_result.total_bytes,
        "bad_lines": scan_result.bad_lines,
        "window_seconds": duration,
        "events_per_second": (
            scan_result.total_events / duration if duration > 0.0 else 0.0
        ),
        "bytes_per_minute": (
            scan_result.total_bytes * 60.0 / duration if duration > 0.0 else 0.0
        ),
        "bytes_per_minute_mib": (
            scan_result.total_bytes * 60.0 / duration / (1024.0 * 1024.0)
            if duration > 0.0
            else 0.0
        ),
        "events": {
            name: {
                "count": stat.count,
                "bytes": stat.bytes,
                "events_per_second": (
                    stat.count / duration if duration > 0.0 else 0.0
                ),
                "bytes_per_minute": (
                    stat.bytes * 60.0 / duration if duration > 0.0 else 0.0
                ),
            }
            for name, stat in scan_result.stats.items()
        },
    }


def main() -> int:
    parser = argparse.ArgumentParser(
        description="Summarize MiMITA event journals by type."
    )
    parser.add_argument(
        "run",
        nargs="?",
        help="run id, run directory, or events*.jsonl path (default: newest)",
    )
    parser.add_argument(
        "--instance",
        choices=["all", "server", "client"],
        default="all",
        help="journal instance filter (default: all)",
    )
    parser.add_argument(
        "--event",
        action="append",
        default=None,
        help="event name or glob filter (repeatable)",
    )
    parser.add_argument(
        "--preset",
        choices=sorted(PRESETS),
        default=None,
        help="named event set",
    )
    parser.add_argument(
        "--stats", action="store_true", help="print the summary (default action)"
    )
    parser.add_argument("--top", type=int, default=15, help="rows to show (default 15)")
    parser.add_argument("--json", action="store_true", help="print JSON")
    parser.add_argument("--out", help="write the JSON report to this path")
    args = parser.parse_args()

    journals = resolve_run(args.run)
    if not journals:
        print("no journals found for the requested run", file=sys.stderr)
        return 2
    if args.instance != "all":
        journals = [
            j
            for j in journals
            if (args.instance == "server") == ("server" in j.parent.name)
        ]
        if not journals:
            print(f"no {args.instance} journals found", file=sys.stderr)
            return 2

    patterns = list(args.event or [])
    if args.preset:
        patterns.extend(sorted(PRESETS[args.preset]))
    if not patterns:
        patterns = None

    scan_result = scan(journals, patterns)
    if args.json or args.out:
        report = json.dumps(to_json(scan_result), indent=2)
        if args.out:
            Path(args.out).write_text(report + "\n", encoding="utf-8")
        if args.json:
            print(report)
    if not args.json:
        print_stats(scan_result, max(1, args.top))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
