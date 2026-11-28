"""Summarize whole-game build attempts: failure causes, time-to-fail, slow phases.

Reads `.dev/build-timings/game-dll-*.json` (one per attempt) and prints an
append-only view of what failed, why, and how long the build spent before it
failed. Answers:

  * which failure class repeats (link-undefined-symbol, codegen, timeout, ...)
  * how long a failure took to surface (time-to-fail p50/p95/max)
  * which phases and translation units dominate successful builds
  * where the attempt exceeded its recorded expected_seconds

Usage:
    python devscripts/build-report.py
    python devscripts/build-report.py --limit 40 --json
    python devscripts/build-report.py --class link-undefined-symbol --show-errors
"""

from __future__ import annotations

import argparse
import glob
import json
from pathlib import Path
import statistics
import time


TIMINGS = Path(".dev/build-timings")


def classified(attempt: dict) -> str:
    """Failure class, preferring the postmortem field, else derived."""
    postmortem = attempt.get("postmortem") or {}
    existing = str(postmortem.get("failure_class") or "")
    if existing:
        return existing
    if attempt.get("success", True):
        return ""
    phase = str(attempt.get("failed_phase") or "")
    errors_list = (attempt.get("errors") or attempt.get("worker_errors")
                   or (postmortem.get("errors") or [])
                   or [attempt.get("error") or attempt.get("worker_error") or ""])
    errors = " ".join(str(item) for item in errors_list)
    if "codegen" in errors.lower():
        return "codegen"
    if "undefined symbol" in errors or "undefined reference" in errors:
        return "link-undefined-symbol"
    if phase == "link":
        return "link-other"
    if phase:
        return phase
    return "unclassified"


def summary_seconds(attempt: dict) -> float:
    postmortem = attempt.get("postmortem") or {}
    seconds = postmortem.get("seconds") or {}
    if isinstance(seconds, dict) and "total" in seconds:
        return float(seconds.get("total") or 0.0)
    return float(attempt.get("total_seconds") or 0.0)


def phase_seconds(attempt: dict) -> dict:
    phases = attempt.get("phase_durations_ms") or {}
    return {name: round(float(value) / 1000.0, 3) for name, value in phases.items()}


def load_attempts(limit: int) -> list[dict]:
    rows = []
    for path in glob.glob(str(TIMINGS / "game-dll-*.json")):
        if any(path.endswith(s) for s in (".resource.json", ".resource.jsonl", ".context.json")):
            continue
        try:
            attempt = json.loads(Path(path).read_text(encoding="utf-8"))
        except (OSError, json.JSONDecodeError):
            continue
        attempt["_path"] = Path(path).name
        attempt["_seconds"] = summary_seconds(attempt)
        attempt["_class"] = classified(attempt)
        rows.append(attempt)
    rows.sort(key=lambda item: str(item.get("started_utc") or item.get("completed_utc") or ""))
    return rows[-limit:] if limit > 0 else rows


def print_report(rows: list[dict], show_errors: bool) -> None:
    if not rows:
        print("no game-dll build attempts found under .dev/build-timings")
        return
    failures = [row for row in rows if not row.get("success", True)]
    successes = [row for row in rows if row.get("success", True)]
    print(f"attempts {len(rows)}  success {len(successes)}  failed {len(failures)}")
    if rows:
        first = rows[0].get("started_utc") or rows[0].get("completed_utc")
        last = rows[-1].get("started_utc") or rows[-1].get("completed_utc")
        print(f"window {first} .. {last}")

    print("\nfailure classes")
    by_class: dict[str, list[dict]] = {}
    for row in failures:
        by_class.setdefault(row["_class"] or "unclassified", []).append(row)
    for name, items in sorted(by_class.items(), key=lambda kv: -len(kv[1])):
        totals = [item["_seconds"] for item in items]
        print(f"  {name:<26} count {len(items):>3}  "
              f"time-to-fail mean {statistics.mean(totals):7.1f}s  "
              f"max {max(totals):7.1f}s")

    fail_times = [row["_seconds"] for row in failures]
    if fail_times:
        fail_times.sort()
        def pct(values: list[float], fraction: float) -> float:
            index = min(len(values) - 1, int(len(values) * fraction))
            return values[index]
        print("\ntime-to-fail (seconds)")
        print(f"  p50 {pct(fail_times, 0.5):.1f}  p95 {pct(fail_times, 0.95):.1f}  "
              f"max {max(fail_times):.1f}  n {len(fail_times)}")
        print(f"  failures taking longer than 120 s: "
              f"{sum(1 for value in fail_times if value > 120)}")

    if show_errors:
        print("\nrecent failures")
        for row in failures[-12:]:
            errors = (row.get("errors") or row.get("worker_errors")
                      or (row.get("postmortem") or {}).get("errors") or [])
            first_error = str(errors[0]) if errors else str(row.get("error") or "")
            first_line = first_error.splitlines()[0] if first_error else ""
            print(f"  {row.get('started_utc','?')}  {row['_seconds']:7.1f}s  "
                  f"{row['_class']:<24} {first_line[:110]}")
            print(f"      {row['_path']}")

    if successes:
        print("\nslowest successful phases (last 10 successes)")
        for row in successes[-10:]:
            phases = phase_seconds(row)
            dominant = max(phases.items(), key=lambda kv: kv[1]) if phases else ("?", 0)
            print(f"  {row.get('started_utc','?')}  total {row['_seconds']:7.1f}s  "
                  f"{dominant[0]} {dominant[1]:7.1f}s  gen {row.get('generation')}")

    top_tus: dict[str, float] = {}
    for row in successes:
        metrics = row.get("worker_metrics") or {}
        for item in metrics.get("slowest_compiles") or []:
            if not isinstance(item, dict):
                continue
            path = str(item.get("path") or "")
            seconds = float(item.get("seconds") or 0.0)
            top_tus[path] = max(top_tus.get(path, 0.0), seconds)
    if top_tus:
        print("\nslowest translation units ever measured")
        for path, seconds in sorted(top_tus.items(), key=lambda kv: -kv[1])[:12]:
            print(f"  {seconds:7.1f}s  {path}")


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__,
                                     formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--limit", type=int, default=60, help="most recent attempts to read")
    parser.add_argument("--json", action="store_true", help="emit JSON")
    parser.add_argument("--class", dest="class_filter", help="only attempts of this failure class")
    parser.add_argument("--show-errors", action="store_true", help="print recent failure errors")
    args = parser.parse_args()

    rows = load_attempts(args.limit)
    if args.class_filter:
        rows = [row for row in rows if row["_class"] == args.class_filter]
    if args.json:
        payload = {
            "generated_utc": time.strftime("%Y-%m-%dT%H:%M:%SZ", time.gmtime()),
            "attempts": [
                {
                    "attempt": row["_path"],
                    "started_utc": row.get("started_utc"),
                    "success": bool(row.get("success", True)),
                    "failed_phase": row.get("failed_phase") or "",
                    "failure_class": row["_class"],
                    "seconds": round(row["_seconds"], 3),
                    "expected_seconds": (row.get("postmortem") or {}).get("expected_seconds"),
                    "phases": phase_seconds(row),
                    "errors": (row.get("errors") or row.get("worker_errors")
                               or (row.get("postmortem") or {}).get("errors") or []),
                }
                for row in rows
            ],
        }
        print(json.dumps(payload, indent=2))
    else:
        print_report(rows, args.show_errors)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
