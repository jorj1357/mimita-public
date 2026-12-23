"""Read-only UTC-day delivery audit from the shared brain and build timings."""

import argparse
from collections import Counter, defaultdict
from datetime import date, datetime, time, timedelta, timezone
import json
from pathlib import Path
import sqlite3
import statistics

ROOT = Path(__file__).resolve().parents[1]


def timestamp(value):
    if not value:
        return None
    try:
        parsed = datetime.fromisoformat(value.replace("Z", "+00:00"))
        return parsed if parsed.tzinfo else parsed.replace(tzinfo=timezone.utc)
    except (ValueError, TypeError):
        return None


def audit(day, root=ROOT):
    start = datetime.combine(day, time.min, timezone.utc)
    end = start + timedelta(days=1)
    db = root / ".dev/agent-coord/brain.db"
    connection = sqlite3.connect(db.as_uri() + "?mode=ro", uri=True, timeout=5)
    connection.row_factory = sqlite3.Row
    gaps = Counter()
    phases = defaultdict(list)
    sessions = set()
    try:
        # Include intervals crossing midnight. Unfinished intervals remain unknown.
        for row in connection.execute(
            "SELECT p.*, s.agent, s.issue_id FROM work_phases p "
            "JOIN work_sessions s ON s.session_id=p.session_id "
            "WHERE p.started_utc < ? AND (p.ended_utc IS NULL OR p.ended_utc >= ?)",
            (end.isoformat().replace("+00:00", "Z"), start.isoformat().replace("+00:00", "Z")),
        ):
            sessions.add(row["session_id"])
            a, b = timestamp(row["started_utc"]), timestamp(row["ended_utc"])
            if a is None or b is None or b < a:
                gaps["unfinished_or_invalid_phase"] += 1
                continue
            duration = max(0, (min(b, end) - max(a, start)).total_seconds() * 1000)
            phases[row["name"]].append(duration)
        counts = {}
        records = {}
        for table, key, fields in (
            ("build_requests", "created_utc", "request_id,issue_id,status,build_attempt_id"),
            ("issue_attempts", "created_utc", "id,issue_id,build_id,run_id,result"),
            ("issue_milestones", "created_utc", "milestone_id,issue_id,level,run_id"),
        ):
            rows = connection.execute(
                f"SELECT {fields} FROM {table} WHERE {key} >= ? AND {key} < ?",
                (start.isoformat().replace("+00:00", "Z"), end.isoformat().replace("+00:00", "Z")),
            ).fetchall()
            counts[table] = len(rows)
            records[table] = [dict(row) for row in rows]
    finally:
        connection.close()

    builds = []
    for path in sorted((root / ".dev/build-timings").glob("game-dll-*.json")):
        try:
            record = json.loads(path.read_text(encoding="utf-8"))
        except (OSError, ValueError):
            gaps["unreadable_timing"] += 1
            continue
        if not record.get("build_attempt_id") or "total_seconds" not in record:
            continue  # Resource and other sidecars are not attempts.
        when = timestamp(record.get("started_utc"))
        if when is None or not start <= when < end:
            continue
        worker = record.get("worker_metrics") or {}
        builds.append({
            "attempt": record["build_attempt_id"],
            "generation": record.get("generation"),
            "success": record.get("success"),
            "total_s": record.get("total_seconds"),
            "phase_ms": record.get("phase_durations_ms"),
            "compiled": worker.get("compiled"),
            "skipped": worker.get("skipped"),
            "changed_header_fanout": worker.get("changed_header_fanout"),
            "invalidation_reasons": dict(Counter(
                item.get("reason", "unknown") for item in record.get("cache_invalidations", [])
            )),
            "timing_path": str(path.relative_to(root)),
        })
    return {
        "utc_day": day.isoformat(),
        "sources": [".dev/agent-coord/brain.db", ".dev/build-timings"],
        "sessions_with_phases": len(sessions),
        "phase_ms": {
            name: {"count": len(values), "sum_agent_ms": round(sum(values)),
                   "median_ms": round(statistics.median(values))}
            for name, values in sorted(phases.items())
        },
        "counts": counts,
        "records": records,
        "builds_started_in_window": sorted(builds, key=lambda item: item["attempt"]),
        "gaps": dict(gaps),
        "limits": [
            "Phase sums include overlapping agents and are not elapsed delivery time.",
            "Missing milestones and unrecorded tool waits are unknown.",
            "Builds are not attributed to issues without recorded request links.",
            "Timing retention may omit attempts; runtime and human acceptance require separate evidence.",
        ],
    }


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--date", type=date.fromisoformat, required=True, help="UTC date YYYY-MM-DD")
    args = parser.parse_args()
    print(json.dumps(audit(args.date), indent=2))


if __name__ == "__main__":
    main()
