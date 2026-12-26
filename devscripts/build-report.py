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
    python devscripts/build-report.py --limit 100 --json --include-translation-units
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


def phase_accounting(events: list[dict], total_ms: float) -> dict:
    """Split phase wall intervals into exclusive, shared, and uncovered time."""
    starts: dict[str, list[float]] = {}
    intervals: list[tuple[str, float, float, str]] = []
    for event in events:
        name = str(event.get("phase") or "")
        if not name:
            continue
        if event.get("event") == "phase.started":
            value = event.get("elapsed_ms")
            if isinstance(value, (int, float)):
                starts.setdefault(name, []).append(float(value))
        elif event.get("event") in ("phase.completed", "phase.failed"):
            duration = event.get("duration_ms")
            pending = starts.get(name) or []
            end = event.get("elapsed_ms")
            end_basis = "recorded_elapsed_ms"
            if isinstance(end, (int, float)):
                end = float(end)
                if pending:
                    start = pending.pop(0)
                elif isinstance(duration, (int, float)):
                    start = end - float(duration)
                else:
                    continue
                if not pending:
                    starts.pop(name, None)
            elif pending:
                start = pending.pop(0)
                if not pending:
                    starts.pop(name, None)
                if isinstance(duration, (int, float)):
                    end = start + float(duration)
                    end_basis = "derived_from_start_and_duration"
                else:
                    continue
            else:
                continue
            start = max(0.0, float(start))
            end = min(float(total_ms), max(start, float(end)))
            if end > start:
                intervals.append((name, start, end, end_basis))

    if not intervals:
        return {"available": False, "reason": "no phase boundary intervals"}

    points = sorted({0.0, float(total_ms), *(p for _, s, e, _ in intervals for p in (s, e))})
    exclusive: dict[str, float] = {}
    covered_ms = shared_ms = 0.0
    for left, right in zip(points, points[1:]):
        if right <= left:
            continue
        active = [name for name, start, end, _basis in intervals
                  if start < right and end > left]
        width = right - left
        if len(active) == 1:
            exclusive[active[0]] = exclusive.get(active[0], 0.0) + width
            covered_ms += width
        elif active:
            shared_ms += width
            covered_ms += width
    interval_sum = sum(end - start for _name, start, end, _basis in intervals)
    end_bases = {basis for _name, _start, _end, basis in intervals}
    return {
        "available": True,
        "source": "attempt_timeline",
        "interval_count": len(intervals),
        "phase_interval_sum_ms": round(interval_sum, 3),
        "phase_coverage_union_ms": round(covered_ms, 3),
        "phase_overlap_excess_ms": round(max(0.0, interval_sum - covered_ms), 3),
        "shared_phase_wall_ms": round(shared_ms, 3),
        "exclusive_phase_wall_ms": round(sum(exclusive.values()), 3),
        "unphased_wall_ms": round(max(0.0, float(total_ms) - covered_ms), 3),
        "exclusive_by_phase_ms": {k: round(v, 3) for k, v in sorted(exclusive.items())},
            "phase_end_basis": sorted(end_bases),
    }


def read_attempt_events(attempt: dict) -> list[dict]:
    name = str(attempt.get("_path") or "")
    if not name:
        return []
    path = TIMINGS / name.replace(".json", ".jsonl")
    rows = []
    try:
        with path.open("r", encoding="utf-8", errors="replace") as handle:
            for line in handle:
                try:
                    row = json.loads(line)
                except json.JSONDecodeError:
                    continue
                if row.get("build_attempt_id") == attempt.get("build_attempt_id"):
                    rows.append(row)
    except OSError:
        pass
    return rows


def translation_unit_trace_coverage(events: list[dict]) -> dict:
    terminal_events = {"translation_unit.completed", "translation_unit.skipped",
                       "translation_unit.failed", "translation_unit.cancelled"}
    units = [row for row in events if (
        row.get("event") in terminal_events
        or (not row.get("event") and row.get("status") == "skipped")
        or (not row.get("event") and row.get("scan_phase")))]
    def has_compile_duration_ms(row: dict) -> bool:
        return any(isinstance(row.get(key), (int, float))
                   for key in ("compile_duration_ms", "compile_ms", "duration_ms"))

    def has_compile_duration(row: dict) -> bool:
        if has_compile_duration_ms(row):
            return True
        return (row.get("status") in ("compiled", "failed", "skipped")
                and isinstance(row.get("seconds"), (int, float)))

    def has_end_elapsed(row: dict) -> bool:
        return (isinstance(row.get("ended_elapsed_ms"), (int, float))
                or isinstance(row.get("elapsed_ms"), (int, float)))

    return {
        "available": bool(units),
        "records": len(units),
        "with_source_identity": sum(bool(row.get("source_path") or row.get("path"))
                                     for row in units),
        "with_source_path_field": sum(bool(row.get("source_path")) for row in units),
        "with_object_path": sum(bool(row.get("object_path")) for row in units),
        "with_queue_wait_ms": sum(isinstance(row.get("queue_wait_ms"), (int, float))
                                  for row in units),
        "with_compile_duration_ms_field": sum(has_compile_duration_ms(row) for row in units),
        "with_compile_duration_available": sum(has_compile_duration(row) for row in units),
        "with_started_elapsed_ms": sum(isinstance(
            row.get("started_elapsed_ms"), (int, float)) for row in units),
        "with_ended_elapsed_ms_field": sum(isinstance(
            row.get("ended_elapsed_ms"), (int, float)) for row in units),
        "with_end_elapsed_available": sum(has_end_elapsed(row) for row in units),
    }


def translation_unit_rows(events: list[dict]) -> list[dict]:
    """Return one normalized terminal timing row per recorded translation unit."""
    terminal_events = {"translation_unit.completed", "translation_unit.skipped",
                       "translation_unit.failed", "translation_unit.cancelled"}
    rows = []
    for row in events:
        if not (row.get("event") in terminal_events
                or (not row.get("event") and row.get("status") == "skipped")
                or (not row.get("event") and row.get("scan_phase"))):
            continue
        status = str(row.get("status") or "unknown")
        if isinstance(row.get("compile_invoked"), bool):
            compile_invoked = row["compile_invoked"]
            compile_invoked_basis = "explicit"
        elif status in ("compiled", "failed"):
            compile_invoked = True
            compile_invoked_basis = "derived_from_terminal_status"
        elif status == "skipped":
            compile_invoked = False
            compile_invoked_basis = "derived_from_terminal_status"
        else:
            compile_invoked = None
            compile_invoked_basis = "unavailable"
        compile_duration_ms = next((row.get(key) for key in (
            "compile_duration_ms", "compile_ms", "duration_ms")
            if isinstance(row.get(key), (int, float))), None)
        compile_duration_basis = (
            "compile_duration_ms" if isinstance(row.get("compile_duration_ms"), (int, float))
            else "compile_ms" if isinstance(row.get("compile_ms"), (int, float))
            else "duration_ms" if isinstance(row.get("duration_ms"), (int, float))
            else "legacy_seconds" if status in ("compiled", "failed", "skipped")
            and isinstance(row.get("seconds"), (int, float))
            else "unavailable")
        if (compile_duration_ms is None and status in ("compiled", "failed", "skipped")
                and isinstance(row.get("seconds"), (int, float))):
            compile_duration_ms = round(float(row["seconds"]) * 1000.0, 3)
        source_path = row.get("source_path") or row.get("path")
        rows.append({
            "build_attempt_id": row.get("build_attempt_id"),
            "revision": row.get("revision"),
            "generation": row.get("generation"),
            "source_path": source_path,
            "source_path_basis": ("source_path" if row.get("source_path")
                                  else "legacy_path" if row.get("path")
                                  else "unavailable"),
            "object_path": row.get("object_path"),
            "status": status,
            "cache_result": row.get("cache_result"),
            "compile_invoked": compile_invoked,
            "compile_invoked_basis": compile_invoked_basis,
            "queue_wait_ms": row.get("queue_wait_ms"),
            "compile_duration_ms": compile_duration_ms,
            "compile_duration_basis": compile_duration_basis,
            "dependency_check_ms": row.get("dependency_check_ms"),
            "started_utc": row.get("started_utc"),
            "ended_utc": row.get("ended_utc") or row.get("wall_time"),
            "started_elapsed_ms": row.get("started_elapsed_ms"),
            "ended_elapsed_ms": row.get("ended_elapsed_ms", row.get("elapsed_ms")),
            "ended_elapsed_basis": ("ended_elapsed_ms" if isinstance(
                row.get("ended_elapsed_ms"), (int, float)) else "legacy_elapsed_ms"
                if isinstance(row.get("elapsed_ms"), (int, float)) else "unavailable"),
            "compiler_timing": row.get("compiler_timing"),
            "header_cost_dependencies": row.get("header_cost_dependencies"),
            "header_cost_direct_source": row.get("header_cost_direct_source"),
        })
    return rows


def translation_unit_work_summary(rows: list[dict]) -> dict:
    compiler_statuses = {"compiled", "failed", "cancelled"}
    candidates = [row for row in rows if row.get("status") in compiler_statuses]
    invoked = [row for row in candidates if row.get("compile_invoked") is True]
    unknown_invocation = sum(row.get("compile_invoked") is None for row in candidates)
    durations = [float(row["compile_duration_ms"]) for row in invoked
                 if isinstance(row.get("compile_duration_ms"), (int, float))]
    missing_duration = len(invoked) - len(durations)
    complete = bool(rows) and unknown_invocation == 0 and missing_duration == 0
    return {
        "available": bool(rows),
        "complete": complete,
        "translation_units": len(rows),
        "compile_candidates": len(candidates),
        "compiler_invocations": len(invoked),
        "known_compile_durations": len(durations),
        "unknown_invocation_state": unknown_invocation,
        "missing_invocation_duration": missing_duration,
        "compile_duration_sum_ms": round(sum(durations), 3) if rows else None,
    }


def header_cost_for_attempt(attempt: dict, units: list[dict]) -> dict:
    """Associate measured TU work with changed headers without splitting overlap."""
    metrics = attempt.get("worker_metrics") or {}
    changed = metrics.get("changed_headers", attempt.get("changed_headers", [])) or []
    headers = {str(path): {"exclusive_ms": 0.0, "shared_ms": 0.0,
                           "exclusive_sources": 0, "shared_sources": 0}
               for path in changed}
    coverage = {"direct_sources": 0, "unattributed_sources": 0,
                "unknown_sources": 0, "shared_sources": 0,
                "shared_ms": 0.0}
    seen = set()
    for unit in units:
        path = unit.get("source_path")
        if not path or path in seen or unit.get("compile_invoked") is not True:
            continue
        seen.add(path)
        duration = unit.get("compile_duration_ms")
        deps = unit.get("header_cost_dependencies")
        if unit.get("header_cost_direct_source") is True:
            coverage["direct_sources"] += 1
            continue
        if not isinstance(duration, (int, float)) or not isinstance(deps, list):
            coverage["unknown_sources"] += 1
            continue
        matches = sorted(set(deps))
        if not matches or any(header not in headers for header in matches):
            coverage["unattributed_sources"] += 1
            continue
        if len(matches) == 1:
            entry = headers[matches[0]]
            entry["exclusive_ms"] += duration
            entry["exclusive_sources"] += 1
        else:
            coverage["shared_sources"] += 1
            coverage["shared_ms"] += duration
            for header in matches:
                headers[header]["shared_ms"] += duration
                headers[header]["shared_sources"] += 1
    return {"headers": headers, "coverage": coverage}


def header_cost_history(attempts: list[dict]) -> dict:
    """Rank successful attempts by exclusive associated TU time, in parallel ms."""
    headers = {}
    coverage = {"successful_attempts": 0, "failed_attempts_excluded": 0,
                "direct_sources": 0, "unattributed_sources": 0,
                "unknown_sources": 0, "shared_sources": 0, "shared_ms": 0.0}
    for attempt in attempts:
        if not attempt.get("success", True):
            coverage["failed_attempts_excluded"] += 1
            continue
        coverage["successful_attempts"] += 1
        cost = attempt.get("_header_cost") or {}
        for key, value in (cost.get("coverage") or {}).items():
            coverage[key] += value
        for path, values in (cost.get("headers") or {}).items():
            entry = headers.setdefault(path, {"path": path, "changed_attempts": 0,
                "measured_attempts": 0, "exclusive_ms": 0.0, "shared_ms": 0.0,
                "exclusive_sources": 0, "shared_sources": 0})
            entry["changed_attempts"] += 1
            if values["exclusive_sources"] or values["shared_sources"]:
                entry["measured_attempts"] += 1
            for key, value in values.items():
                entry[key] += value
    ranked = sorted(headers.values(), key=lambda row: (-row["exclusive_ms"],
                    -row["shared_ms"], row["path"]))
    for row in ranked:
        row["exclusive_ms"] = round(row["exclusive_ms"], 3)
        row["shared_ms"] = round(row["shared_ms"], 3)
    coverage["shared_ms"] = round(coverage["shared_ms"], 3)
    return {"ranking_basis": "exclusive_associated_translation_unit_ms",
            "coverage": coverage, "headers": ranked}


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
    rows = rows[-limit:] if limit > 0 else rows
    for row in rows:
        events = read_attempt_events(row)
        row["_phase_accounting"] = phase_accounting(events, row["_seconds"] * 1000.0)
        row["_tu_coverage"] = translation_unit_trace_coverage(events)
        units = translation_unit_rows(events)
        row["_tu_work"] = translation_unit_work_summary(units)
        row["_header_cost"] = header_cost_for_attempt(row, units)
    return rows


def print_report(rows: list[dict], show_errors: bool) -> None:
    if not rows:
        print("no game-dll build attempts found under .dev/build-timings")
        return
    failures = [row for row in rows if not row.get("success", True)]
    successes = [row for row in rows if row.get("success", True)]
    print(f"attempts {len(rows)}  success {len(successes)}  failed {len(failures)}")
    costs = header_cost_history(rows)
    print("\nheader rebuild history (successful attempts, summed parallel TU time)")
    if not any(item["measured_attempts"] for item in costs["headers"]):
        print("  No measured header associations in this window yet.")
    else:
        for item in costs["headers"][:15]:
            print(f"  {item['exclusive_ms'] / 1000:9.2f}s exclusive  "
                  f"{item['shared_ms'] / 1000:9.2f}s shared  "
                  f"{item['measured_attempts']} measured / "
                  f"{item['changed_attempts']} changed  {item['path']}")
    print(f"  coverage: {costs['coverage']['unknown_sources']} unknown TUs; "
          f"{costs['coverage']['direct_sources']} directly edited TUs. "
          "Shared time may appear under multiple headers.")
    if rows:
        first = rows[0].get("started_utc") or rows[0].get("completed_utc")
        last = rows[-1].get("completed_utc") or rows[-1].get("started_utc")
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

    if rows:
        print("\nphase timing (inclusive phase wall intervals; separate from parallel TU work)")
        for row in rows[-10:]:
            phases_ms = row.get("phase_durations_ms") or {}
            dominant = max(((str(k), float(v)) for k, v in phases_ms.items()),
                           key=lambda kv: kv[1]) if phases_ms else ("?", 0.0)
            accounting = row.get("_phase_accounting") or {}
            exclusive = accounting.get("exclusive_by_phase_ms") or {}
            exclusive_dominant = max(exclusive.items(), key=lambda kv: kv[1]) if exclusive else ("unavailable", 0)
            tu_work = row.get("_tu_work") or {}
            tu_sum = tu_work.get("compile_duration_sum_ms")
            tu_sum_label = (f"{float(tu_sum):,.3f} ms"
                            if isinstance(tu_sum, (int, float)) else "unavailable")
            tu_sum_label += (f" ({tu_work.get('compiler_invocations', 0)} invoked, "
                             f"{'complete' if tu_work.get('complete') else 'partial'})")
            result = "success" if row.get("success", True) else "failed"
            print(f"  {row.get('started_utc','?')}  {result:<7} wall {row['_seconds']*1000:,.3f} ms  "
                  f"longest {dominant[0]} {dominant[1]:,.3f} ms  "
                  f"phase-exclusive {exclusive_dominant[0]} {exclusive_dominant[1]:,.3f} ms  "
                  f"TU-sum {tu_sum_label}  "
                  f"phase-sum {accounting.get('phase_interval_sum_ms', 'unavailable')} ms  "
                  f"coverage {accounting.get('phase_coverage_union_ms', 'unavailable')} ms  "
                  f"overlap {accounting.get('phase_overlap_excess_ms', 'unavailable')} ms  "
                  f"shared {accounting.get('shared_phase_wall_ms', 'unavailable')} ms  "
                  f"unphased {accounting.get('unphased_wall_ms', 'unavailable')} ms  "
                  f"gen {row.get('generation')}")

    coverage = [row.get("_tu_coverage") or {} for row in rows]
    if coverage:
        totals = {key: sum(int(item.get(key) or 0) for item in coverage)
                  for key in ("records", "with_source_identity", "with_source_path_field",
                              "with_object_path", "with_queue_wait_ms",
                              "with_compile_duration_ms_field",
                              "with_compile_duration_available", "with_started_elapsed_ms",
                              "with_ended_elapsed_ms_field", "with_end_elapsed_available")}
        print("\ntranslation-unit trace coverage in selected attempts")
        print(f"  terminal records: {totals['records']}")
        print("  source identity value / explicit source_path field: "
              f"{totals['with_source_identity']}/{totals['records']} / "
              f"{totals['with_source_path_field']}/{totals['records']}")
        print(f"  object destination / queue wait: "
              f"{totals['with_object_path']}/{totals['records']} / "
              f"{totals['with_queue_wait_ms']}/{totals['records']}")
        print("  explicit millisecond duration / any duration value: "
              f"{totals['with_compile_duration_ms_field']}/{totals['records']} / "
              f"{totals['with_compile_duration_available']}/{totals['records']}")
        print("  start offset / explicit end offset / any end offset: "
              f"{totals['with_started_elapsed_ms']}/{totals['records']} / "
              f"{totals['with_ended_elapsed_ms_field']}/{totals['records']} / "
              f"{totals['with_end_elapsed_available']}/{totals['records']}")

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
            print(f"  {seconds * 1000:,.3f} ms  {path}")


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__,
                                     formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--limit", type=int, default=60, help="most recent attempts to read")
    parser.add_argument("--json", action="store_true", help="emit JSON")
    parser.add_argument("--include-translation-units", action="store_true",
                        help="include per-TU source/object timing rows in JSON output")
    parser.add_argument("--class", dest="class_filter", help="only attempts of this failure class")
    parser.add_argument("--show-errors", action="store_true", help="print recent failure errors")
    args = parser.parse_args()
    if args.include_translation_units and not args.json:
        parser.error("--include-translation-units requires --json")

    rows = load_attempts(args.limit)
    if args.class_filter:
        rows = [row for row in rows if row["_class"] == args.class_filter]
    if args.json:
        payload = {
            "generated_utc": time.strftime("%Y-%m-%dT%H:%M:%SZ", time.gmtime()),
            "header_rebuild_cost": header_cost_history(rows),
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
                    "phase_accounting": row.get("_phase_accounting"),
                    "translation_unit_trace_coverage": row.get("_tu_coverage"),
                    "translation_unit_work": row.get("_tu_work"),
                    "header_rebuild_cost": row.get("_header_cost"),
                    **({"translation_units": translation_unit_rows(read_attempt_events(row))}
                       if args.include_translation_units else {}),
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
