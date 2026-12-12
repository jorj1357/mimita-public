"""Turn one game-DLL build summary into a why/time/postmortem record.

The dev-loop already records detailed phase durations, worker metrics, resource
sampling, notes, and changed paths. This module condenses that into a stable
record every build can carry in `game-generation.ready` and in
`.dev/build-timings/<attempt>.json`.

It is intentionally dependency-free so the builder can call it inline.
"""

from __future__ import annotations

import datetime
import json
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent.parent


def _number(value, default=0.0) -> float:
    try:
        if value is None or value == "":
            return default
        return float(value)
    except (TypeError, ValueError):
        return default


def _first_number(*values, default=None) -> float | None:
    for value in values:
        if value is None or value == "":
            continue
        number = _number(value, None)
        if number is not None:
            return number
    return default


def _utc_duration_ms(start: object, end: object) -> int | None:
    if not start or not end:
        return None
    try:
        first = datetime.datetime.fromisoformat(str(start).replace("Z", "+00:00"))
        last = datetime.datetime.fromisoformat(str(end).replace("Z", "+00:00"))
        if first.tzinfo is None:
            first = first.replace(tzinfo=datetime.timezone.utc)
        if last.tzinfo is None:
            last = last.replace(tzinfo=datetime.timezone.utc)
        milliseconds = (last - first).total_seconds() * 1000.0
        return int(round(milliseconds)) if milliseconds >= 0 else None
    except (TypeError, ValueError, OverflowError):
        return None


def _request_timing_rows(summary: dict) -> list[dict]:
    lifecycle = summary.get("request_lifecycle")
    lifecycle = lifecycle if isinstance(lifecycle, list) else []
    by_id = {str(row.get("request_id") or ""): row
             for row in lifecycle if isinstance(row, dict)}
    request_ids = summary.get("request_ids")
    request_ids = request_ids if isinstance(request_ids, list) else []
    terminal_utc = (
        summary.get("ready_utc")
        if summary.get("success") and not summary.get("no_op")
        else summary.get("completed_utc"))
    terminal_status = (
        "no_op" if summary.get("success") and summary.get("no_op")
        else "published" if summary.get("success") else "failed")
    rows = []
    for request_id in dict.fromkeys(str(item) for item in request_ids if item):
        source = by_id.get(request_id, {})
        requested = source.get("requested_utc")
        approved = source.get("approved_utc")
        queued = source.get("queued_utc")
        building = source.get("building_utc")
        rows.append({
            "request_id": request_id,
            "requested_utc": requested,
            "approved_utc": approved,
            "queued_utc": queued,
            "building_utc": building,
            "attempt_started_utc": summary.get("started_utc"),
            "terminal_utc": terminal_utc,
            "terminal_status": terminal_status,
            "request_created_to_terminal_ms": _utc_duration_ms(
                requested, terminal_utc),
            "request_created_to_approval_ms": _utc_duration_ms(
                requested, approved),
            "approval_to_queued_ms": _utc_duration_ms(approved, queued),
            "queued_to_building_ms": _utc_duration_ms(queued, building),
            "building_to_attempt_started_ms": _utc_duration_ms(
                building, summary.get("started_utc")),
            "approval_to_attempt_started_ms": _utc_duration_ms(
                approved, summary.get("started_utc")),
            "approved_to_terminal_ms": _utc_duration_ms(
                approved, terminal_utc),
            "approval_status": source.get("approval_status", "unknown"),
            "source": source.get("source", "unavailable"),
        })
    return rows


def _read_timeline_compile_details(
        summary: dict) -> tuple[float | None, float | None, list[dict]]:
    """Return queue aggregates and bounded per-TU compile details."""
    timeline = str(summary.get("timeline_jsonl") or "")
    if not timeline:
        return None, None, []
    attempt_id = str(summary.get("build_attempt_id") or "")
    if not attempt_id:
        return None, None, []
    path = (ROOT / timeline).resolve()
    try:
        path.relative_to(ROOT)
    except ValueError:
        return None, None, []
    waits: list[float] = []
    compiled_rows: list[dict] = []
    try:
        with path.open("r", encoding="utf-8") as handle:
            for line in handle:
                try:
                    row = json.loads(line)
                except json.JSONDecodeError:
                    continue
                if row.get("event") != "translation_unit.completed":
                    continue
                if row.get("build_attempt_id") != attempt_id:
                    continue
                wait = _number(row.get("queue_wait_ms"), None)
                if wait is not None:
                    waits.append(wait / 1000.0)
                if row.get("status") != "compiled":
                    continue
                compile_ms = _first_number(
                    row.get("compile_duration_ms"), row.get("compile_ms"),
                    default=None)
                source_path = row.get("source_path") or row.get("path")
                if compile_ms is None or not source_path:
                    continue
                detail = {
                    "path": str(source_path),
                    "compile_seconds": round(compile_ms / 1000.0, 3),
                    "compile_duration_ms": round(compile_ms, 3),
                    "queue_wait_ms": round(wait, 3) if wait is not None else None,
                }
                compiler_timing = row.get("compiler_timing")
                if isinstance(compiler_timing, dict):
                    timing_rows = compiler_timing.get("rows")
                    timing_rows = timing_rows if isinstance(timing_rows, list) else []
                    parsed_rows = []
                    for timing_row in timing_rows:
                        if not isinstance(timing_row, dict):
                            continue
                        wall_seconds = _number(timing_row.get("wall_seconds"), None)
                        phase = str(timing_row.get("phase") or "").strip()
                        if wall_seconds is None or not phase:
                            continue
                        parsed = {
                            "phase": phase,
                            "wall_seconds": round(wall_seconds, 3),
                        }
                        wall_percent = _number(timing_row.get("wall_percent"), None)
                        if wall_percent is not None:
                            parsed["wall_percent"] = round(wall_percent, 1)
                        parsed_rows.append(parsed)
                    if parsed_rows:
                        detail["compiler_timing"] = {
                            "format": compiler_timing.get("format") or "unknown",
                            "status": compiler_timing.get("status") or "unknown",
                            "truncated": bool(compiler_timing.get("truncated")),
                            "rows": sorted(
                                parsed_rows,
                                key=lambda item: item["wall_seconds"],
                                reverse=True)[:3],
                        }
                compiled_rows.append(detail)
    except OSError:
        return None, None, []
    compiled_rows.sort(key=lambda item: item["compile_duration_ms"], reverse=True)
    slowest = compiled_rows[:5]
    if not waits:
        return None, None, slowest
    return max(waits), sum(waits) / len(waits), slowest


def _read_timeline_stage_durations(summary: dict) -> dict[str, float]:
    """Return bounded driver-stage timings that phase summaries do not expose."""
    timeline = str(summary.get("timeline_jsonl") or "")
    attempt_id = str(summary.get("build_attempt_id") or "")
    if not timeline or not attempt_id:
        return {}
    path = (ROOT / timeline).resolve()
    try:
        path.relative_to(ROOT)
    except ValueError:
        return {}
    manifest_snapshot_ms = 0.0
    found = False
    try:
        with path.open("r", encoding="utf-8") as handle:
            for line in handle:
                try:
                    row = json.loads(line)
                except json.JSONDecodeError:
                    continue
                if (row.get("event") not in ("stage.completed", "stage.failed")
                        or row.get("stage") != "manifest_snapshot"
                        or row.get("build_attempt_id") != attempt_id):
                    continue
                duration_ms = _number(row.get("duration_ms"), None)
                if duration_ms is not None and duration_ms >= 0:
                    manifest_snapshot_ms += duration_ms
                    found = True
    except OSError:
        return {}
    if not found:
        return {}
    return {"manifest_snapshot": round(manifest_snapshot_ms / 1000.0, 3)}


def build_postmortem(summary: dict) -> dict:
    notes = summary.get("notes") or []
    note = notes[0] if notes and isinstance(notes[0], dict) else {}
    why = " ".join(str(note.get("why") or "").split())
    why_missing = not why
    changed = [str(p) for p in (summary.get("changed_paths") or [])]
    headers = [p for p in changed if p.endswith((".h", ".hpp", ".inl"))]
    note_fanout = note.get("header_fanout")
    try:
        note_fanout = int(note_fanout) if note_fanout is not None else None
    except (TypeError, ValueError):
        note_fanout = None

    wm = summary.get("worker_metrics") or {}
    raw_header_fanout = wm.get("changed_header_fanout")
    measured_header_fanout = (
        {str(path): int(count) for path, count in raw_header_fanout.items()
         if isinstance(count, (int, float)) and count >= 0}
        if isinstance(raw_header_fanout, dict) else {})
    fanout = (max(measured_header_fanout.values())
              if measured_header_fanout else note_fanout)
    fanout_source = ("not_applicable" if not headers else
                     "worker_measured" if measured_header_fanout else
                     "build_note_estimate" if note_fanout is not None else
                     "missing")
    total = _first_number(summary.get("total_seconds"),
                          wm.get("total_seconds"), default=0.0)
    worker_total = _first_number(summary.get("worker_total_seconds"),
                                 wm.get("worker_total_seconds"))
    phase_durations_ms = summary.get("phase_durations_ms")
    phase_durations_ms = (phase_durations_ms
                          if isinstance(phase_durations_ms, dict) else {})

    def phase_seconds(phase: str, metric: str) -> float | None:
        measured = _first_number(wm.get(metric))
        if measured is not None:
            return measured
        phase_ms = _number(phase_durations_ms.get(phase), None)
        return phase_ms / 1000.0 if phase_ms is not None else None

    compile_s = phase_seconds("compile", "compile_seconds")
    link_s = phase_seconds("link", "link_seconds")
    validation_s = phase_seconds("coherence_validation", "validation_seconds")
    publish_s = phase_seconds("publish", "publish_seconds")
    scan_s = _first_number(summary.get("object_scan_seconds"),
                           wm.get("object_scan_seconds"))
    if scan_s is None:
        scan_ms = _number(phase_durations_ms.get("object_cache_scan"), None)
        scan_s = scan_ms / 1000.0 if scan_ms is not None else None
    queue_max_s, queue_mean_s, slowest_translation_units = (
        _read_timeline_compile_details(summary))
    stage_durations_seconds = _read_timeline_stage_durations(summary)
    compiled_value = _number(wm.get("compiled"), None)
    skipped_value = _number(wm.get("skipped"), None)
    compiled = int(compiled_value) if compiled_value is not None else None
    skipped = int(skipped_value) if skipped_value is not None else None
    invalidations = summary.get("cache_invalidations") or []
    slowest = wm.get("slowest_compiles") or []
    if isinstance(slowest, list):
        slowest = slowest[:5]

    res = summary.get("resource_sampling") or {}
    mean_cpu = _number(res.get("mean_host_cpu_percent"), None)
    peak_cpu = _number(res.get("peak_host_cpu_percent"), None)
    min_mem_bytes = _number(res.get("minimum_available_memory_bytes"), None)
    min_mem_mb = (min_mem_bytes / (1024.0 * 1024.0)
                  if min_mem_bytes is not None else None)

    suggestions: list[str] = []
    if why_missing:
        suggestions.append(
            "Add --why \"...\" to devscripts/build-note.py so this build's "
            "purpose is recorded in the note and game-build events.")
    if headers and not measured_header_fanout:
        suggestions.append(
            "A header changed without worker-measured fanout. Run "
            "`python devscripts/dependency_graph.py --affected <header>` and "
            "pass --header-fanout to the build note as a separate estimate.")
    if measured_header_fanout and max(measured_header_fanout.values()) > 50:
        suggestions.append(
            f"Measured header fanout is {max(measured_header_fanout.values())} "
            "sources. Split the header, move "
            "implementation-only types out of it, or batch the dependent "
            "changes in one build.")
    if compile_s is not None and compile_s > 60.0:
        top = slowest[0]["path"] if slowest and isinstance(slowest[0], dict) \
            else "the slowest TU"
        suggestions.append(
            f"Compile dominates ({compile_s:.1f}s). Inspect {top} and the "
            "top 5 slowest TUs; reduce includes/PCH fanout or split the TU.")
    if link_s is not None and link_s > 20.0:
        suggestions.append(
            f"Link is {link_s:.1f}s. Check link_input_count and consider "
            "fewer/lighter object inputs or a targeted link path.")
    if (total > 0.0 and scan_s is not None
            and scan_s > max(5.0, total * 0.10)):
        suggestions.append(
            f"Object scan is {scan_s:.1f}s of {total:.1f}s. Check object-cache "
            "freshness, index load, and stat prewarm; quarantine only per the "
            "build self-repair runbook.")
    if compiled is not None and compiled > 500:
        suggestions.append(
            f"{compiled} TUs compiled. This is effectively a full rebuild; "
            "batch related changes and check cache invalidations.")
    if ((peak_cpu is not None and peak_cpu >= 90.0)
            or (min_mem_mb is not None and min_mem_mb < 256.0)):
        pressure = []
        if peak_cpu is not None:
            pressure.append(f"peak host CPU {peak_cpu:.1f}%")
        if min_mem_mb is not None:
            pressure.append(f"minimum free memory {min_mem_mb:.0f} MB")
        suggestions.append(
            "Resource pressure: " + ", ".join(pressure)
            + ". Move concurrent builds/tests off the critical path or schedule off-peak.")
    if queue_max_s is not None and queue_max_s > 30.0:
        suggestions.append(
            f"Max per-TU queue wait is {queue_max_s:.1f}s. The worker pool is "
            "starved or the build slot is contended; check jobs and concurrent "
            "runs.")
    if not suggestions:
        if any(value is not None for value in (
                worker_total, compile_s, link_s, validation_s, publish_s,
                scan_s, queue_max_s, mean_cpu, peak_cpu, min_mem_mb)):
            suggestions.append(
                "No dominant phase: keep watching slowest TUs, queue wait, header "
                "fanout, cache invalidations, and CPU/memory.")
        else:
            suggestions.append(
                "No postmortem recommendation: phase, queue, and resource "
                "measurements are unavailable for this attempt.")

    # Failure classification for the cross-attempt ledger. The exact phase and
    # first error line decide the class; unknown classes stay "unclassified"
    # rather than being guessed.
    failure_class = ""
    if not summary.get("success", True):
        phase = str(summary.get("failed_phase") or "")
        errors = summary.get("errors") or []
        error_text = " ".join(str(item) for item in errors)
        if "undefined symbol" in error_text or "undefined reference" in error_text:
            failure_class = "link-undefined-symbol"
            suggestions.insert(0,
                "Link failed on an undefined symbol. Before the next attempt, run "
                "`python devscripts/build_preflight.py --fail-on-stale` and check "
                "that every defining TU is scheduled; a stale object set produces "
                "this failure after a full compile.")
        elif phase == "link":
            failure_class = "link-other"
        elif phase in ("compile", "pre_worker", "changed_source_preflight"):
            failure_class = f"{phase}-failed"
        elif phase in ("attempt_timeout", "timeout"):
            failure_class = "timeout"
        else:
            failure_class = phase or "unclassified"
        if _number(summary.get("attempt_timeout_seconds"), 0.0) and total >= _number(
                summary.get("attempt_timeout_seconds"), 0.0) * 0.95:
            failure_class = "timeout"

    expected_seconds = _number(note.get("expected_seconds"), 0.0)
    changed_sources = [p for p in changed if p.endswith((".cpp", ".c", ".cc", ".cxx"))]
    budget_source = "note" if expected_seconds > 0 else "derived"
    budget_seconds = expected_seconds if expected_seconds > 0 else min(
        60.0, 5.0 + 3.0 * max(1, len(changed_sources)))
    budget_overrun = round(total - budget_seconds, 3) if budget_seconds > 0 else None
    if budget_overrun is None:
        budget_class = ""
    elif budget_overrun <= 0:
        budget_class = "under"
    elif total > budget_seconds * 5.0:
        budget_class = "over-5x"
    elif total > budget_seconds * 2.0:
        budget_class = "over-2x"
    else:
        budget_class = "over"

    return {
        "schema_version": 1,
        "why": why,
        "why_missing": why_missing,
        "agent": note.get("agent") or "",
        "attempt_id": summary.get("build_attempt_id") or "",
        "generation": summary.get("generation"),
        "success": bool(summary.get("success", True)),
        "failed_phase": summary.get("failed_phase") or "",
        "failure_class": failure_class,
        "expected_seconds": expected_seconds,
        "budget": {
            "seconds": round(budget_seconds, 3),
            "source": budget_source,
            "changed_sources": len(changed_sources),
            "overrun_seconds": budget_overrun,
            "class": budget_class,
        },
        "expected_overrun_seconds": round(total - expected_seconds, 3)
        if expected_seconds > 0 else None,
        "changed_paths": changed,
        "headers": headers,
        "header_fanout": fanout,
        "header_fanout_source": fanout_source,
        "header_fanout_per_header": measured_header_fanout,
        "header_fanout_top": wm.get("header_fanout_top") or [],
        "header_fanout_note_estimate": note_fanout,
        "metrics_source": wm.get("metrics_source", "unavailable"),
        "pending_compile_tasks_source": wm.get(
            "pending_compile_tasks_source", "unavailable"),
        "seconds": {
            "total": round(total, 3),
            "worker_total": round(worker_total, 3) if worker_total is not None else None,
            "compile": round(compile_s, 3) if compile_s is not None else None,
            "link": round(link_s, 3) if link_s is not None else None,
            "validation": round(validation_s, 3) if validation_s is not None else None,
            "publish": round(publish_s, 3) if publish_s is not None else None,
            "object_scan": round(scan_s, 3) if scan_s is not None else None,
            "queue_wait_max": round(queue_max_s, 3) if queue_max_s is not None else None,
            "queue_wait_mean": round(queue_mean_s, 3) if queue_mean_s is not None else None,
        },
        "cache": {
            "compiled": compiled,
            "skipped": skipped,
            "pending_compile_tasks": wm.get("pending_compile_tasks"),
            "pending_compile_tasks_source": wm.get(
                "pending_compile_tasks_source", "unavailable"),
            "invalidations": invalidations,
        },
        "slowest_compiles": slowest,
        "slowest_translation_units": slowest_translation_units,
        "slowest_translation_units_source": (
            "postmortem" if slowest_translation_units else None),
        "stage_durations_seconds": stage_durations_seconds,
        "stage_durations_source": (
            "postmortem" if stage_durations_seconds else None),
        "request_timing": _request_timing_rows(summary),
        "end_to_end": summary.get("end_to_end") or {},
        "resource": {
            "mean_host_cpu_percent": round(mean_cpu, 2) if mean_cpu is not None else None,
            "peak_host_cpu_percent": round(peak_cpu, 2) if peak_cpu is not None else None,
            "minimum_available_memory_mb": round(min_mem_mb, 1) if min_mem_mb is not None else None,
        },
        "suggestions": suggestions,
        "metrics_to_watch": [
            "why (build-note --why)",
            "header_fanout (dependency_graph --affected)",
            "compile/link/publish/scan seconds",
            "slowest_compiles top 5",
            "per-TU queue_wait_ms",
            "request approval and request-to-terminal intervals",
            "request approval, queue, building, and attempt-start intervals",
            "cache_invalidations",
            "resource mean/peak CPU and minimum free memory",
        ],
    }
