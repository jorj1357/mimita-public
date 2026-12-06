#!/usr/bin/env python
"""perf-attribution.py - name the owner phase behind a perf gate verdict.

Reads the persisted ``<run>/perf-goal-gate.json`` (written by
``devscripts/perf-goal-gate.py --write-report``) and the run's client journal
scopes, then writes ``<run>/perf-attribution.json`` and prints one human line
that names the measured phase, the owner lane, and the next probe.

This is a reader. It never re-evaluates PASS/FAIL/INCONCLUSIVE and never
changes a gate verdict; the gate owns that (R-PERF-GATE-01).

Usage:
  python devscripts/perf-attribution.py <run-id-or-run-dir> [--json] [--no-write]
"""

from __future__ import annotations

import argparse
from datetime import datetime, timezone
import json
from pathlib import Path
import sys
from typing import Any


ROOT = Path(__file__).resolve().parents[1]
LOGS = ROOT / "logs"

PHASES = (
    # gate report key, owner lane, source owner, next probe
    ("npc_avg_ms", "Lane B/C npc-server-perf", "src/network/server-npcs.cpp, src/npc/**",
     "npc.server-phase-window, npc.phase-window, npc.tick-cost"),
    ("projectile_avg_ms", "Lane C npc-server-perf", "src/network/server-projectiles.cpp",
     "server.projectile.tick-cost"),
    ("contact_weapon_avg_ms", "Lane C / physics", "src/network/server-contact*.cpp",
     "contact pair candidates per tick"),
    ("snapshot_avg_ms", "Lane C npc-server-perf", "src/network/server-packets.cpp",
     "snapshot size and dirty counts"),
    ("gamemode_avg_ms", "Lane B npc-server-perf", "src/network/server-gamemode.cpp",
     "server-gamemode objective/guard-plan work"),
    ("players_avg_ms", "server loop owner", "src/network/server.cpp",
     "performance.server-loop-window"),
)


def _find_run(target: str) -> Path | None:
    candidate = Path(target).expanduser()
    if not candidate.is_absolute():
        candidate = (Path.cwd() / candidate).resolve()
    if candidate.is_dir() and (candidate / "run.json").is_file():
        return candidate
    if candidate.is_file() and candidate.name == "run.json":
        return candidate.parent
    if not LOGS.is_dir():
        return None
    for day in LOGS.iterdir():
        run_dir = day / target
        if run_dir.is_dir() and (run_dir / "run.json").is_file():
            return run_dir
    return None


def _read_json(path: Path) -> dict[str, Any]:
    try:
        data = json.loads(path.read_text(encoding="utf-8"))
    except (OSError, ValueError):
        return {}
    return data if isinstance(data, dict) else {}


def _read_events(path: Path, wanted: set[str]) -> list[dict[str, Any]]:
    rows: list[dict[str, Any]] = []
    if not path.is_file():
        return rows
    try:
        with path.open("r", encoding="utf-8", errors="replace") as handle:
            for line in handle:
                if not line.strip():
                    continue
                try:
                    row = json.loads(line)
                except ValueError:
                    continue
                if isinstance(row, dict) and row.get("event") in wanted:
                    rows.append(row)
    except OSError:
        pass
    return rows


def _number(value: Any) -> float | None:
    if isinstance(value, bool) or not isinstance(value, (int, float)):
        return None
    value = float(value)
    return value if value == value and abs(value) != float("inf") else None


def _client_scopes(run_dir: Path) -> list[dict[str, Any]]:
    totals: dict[str, dict[str, float]] = {}
    for row in _read_events(run_dir / "client-01" / "events.jsonl",
                           {"performance.resource-window"}):
        fields = row.get("fields") or {}
        for scope in fields.get("scopes") or []:
            if not isinstance(scope, dict):
                continue
            name = str(scope.get("name") or "?")
            entry = totals.setdefault(name, {"self_ms_total": 0.0, "samples": 0.0})
            entry["self_ms_total"] += float(_number(scope.get("self_ms")) or 0.0)
            entry["samples"] += 1
    ranked = sorted(totals.items(), key=lambda item: item[1]["self_ms_total"],
                    reverse=True)[:8]
    return [{"scope": name, "self_ms_total": round(value["self_ms_total"], 1),
             "samples": int(value["samples"])} for name, value in ranked]


def _dominant_phase(report: dict[str, Any]) -> tuple[str, float] | None:
    avg = (report.get("server") or {}).get("avg_phase_ms") or {}
    available = [(key, _number(avg.get(key))) for key, *_ in PHASES]
    available = [(key, value) for key, value in available if value is not None]
    if not available:
        return None
    return max(available, key=lambda item: item[1])


def _owners_for(phase: str) -> tuple[str, str, str]:
    for key, lane, source, probe in PHASES:
        if key == phase:
            return lane, source, probe
    return "unknown", "", "add one scope for this phase"


def build(run_dir: Path) -> dict[str, Any]:
    report = _read_json(run_dir / "perf-goal-gate.json")
    if not report:
        raise SystemExit(
            f"no perf-goal-gate.json in {run_dir}; run perf-goal-gate.py --scene "
            "<id> --write-report first")
    status = str(report.get("status") or "INCONCLUSIVE")
    server = report.get("server") or {}
    client = report.get("client") or {}
    identity = report.get("identity") or {}
    attribution: dict[str, Any] = {
        "schema_version": 1,
        "rule": "R-PERF-GATE-01",
        "generated_utc": datetime.now(timezone.utc).isoformat(
            timespec="seconds").replace("+00:00", "Z"),
        "run_id": identity.get("run_id", ""),
        "scene": report.get("scene") or {},
        "status": status,
        "evidence_layers": report.get("evidence_layers") or {},
        "numbers": report.get("numbers") or {},
        "measurements": {
            "common_window_seconds": (report.get("common_window") or {}).get("seconds"),
            "window_policy": (report.get("common_window") or {}).get("policy"),
            "server": {
                "min_hz": server.get("min_hz"),
                "max_hz": server.get("max_hz"),
                "max_tick_ms": server.get("max_tick_ms"),
                "late_tick_count": server.get("late_tick_count"),
                "dropped_steps": server.get("dropped_steps"),
                "avg_phase_ms": server.get("avg_phase_ms"),
            },
            "client": {
                "frames": client.get("sample_count"),
                "max_frame_ms": client.get("max_frame_ms"),
                "p50_frame_ms": client.get("p50_frame_ms"),
                "p99_frame_ms": client.get("p99_frame_ms"),
                "over_budget_count": client.get("over_budget_count"),
                "display_hz": report.get("display_hz"),
                "visible_240": report.get("visible_240"),
            },
        },
        "client_top_scopes": _client_scopes(run_dir),
        "owner": None,
        "invalid_evidence": [],
    }

    if status == "INCONCLUSIVE":
        attribution["invalid_evidence"] = report.get("incomplete") or []
        attribution["reasons"] = report.get("reasons") or []
        line = (f"INCONCLUSIVE {report.get('scene', {}).get('id', '?')}: "
                + ", ".join(report.get("reasons") or ["invalid_evidence"])
                + " (no verdict; fix evidence before naming an owner)")
        if report.get("failures"):
            attribution["advisory_measurements"] = {
                "server_min_hz": server.get("min_hz"),
                "server_max_hz": server.get("max_hz"),
                "late_tick_count": server.get("late_tick_count"),
                "dropped_steps": server.get("dropped_steps"),
                "client_max_frame_ms": client.get("max_frame_ms"),
                "client_over_budget_frames": client.get("over_budget_count"),
                "note": "measured under invalid evidence; not attributed to a code owner",
            }
            line += (f" | measured but not attributed: server "
                     f"{server.get('min_hz')}..{server.get('max_hz')} Hz, "
                     f"client max {client.get('max_frame_ms')} ms, "
                     f"{client.get('over_budget_count')} frames over budget")
    elif status == "PASS":
        line = (f"PASS {report.get('scene', {}).get('id', '?')}: "
                f"server {server.get('min_hz')}..{server.get('max_hz')} Hz, "
                f"client max {client.get('max_frame_ms')} ms, "
                f"display {report.get('display_hz')} Hz")
    else:
        frame_failed = (client.get("over_budget_count") or 0) > 0
        server_failed = (
            (server.get("late_tick_count") or 0) > 0
            or (server.get("dropped_steps") or 0) > 0
            or (_number(server.get("min_hz")) or 0) < (_number(
                (report.get("numbers") or {}).get("server_min_hz")) or 59.9))
        if server_failed:
            dominant = _dominant_phase(report)
            if dominant is None:
                lane, source, probe = ("unknown", "",
                                       "no phase average in the tick window")
                phase = "unknown"
                value = None
            else:
                phase, value = dominant
                lane, source, probe = _owners_for(phase)
                avg = server.get("avg_phase_ms") or {}
                known = sum(float(_number(avg.get(key)) or 0.0)
                            for key, *_ in PHASES)
                total = _number(avg.get("total_avg_ms"))
                if total and known < total * 0.5:
                    lane, source, probe = (
                        "unknown", "",
                        "known phases cover less than half the tick; add one scope")
                    phase = "other_ms"
                    value = round(total - known, 3)
            attribution["owner"] = {
                "layer": "server",
                "phase": phase,
                "measured_ms": value,
                "lane": lane,
                "source_owner": source,
                "next_probe": probe,
            }
            line = (f"FAIL server {server.get('min_hz')}..{server.get('max_hz')} Hz; "
                    f"dominant {phase} {value} ms -> {lane} -> {probe}")
            if frame_failed:
                line += (f" | client also over budget "
                         f"{client.get('over_budget_count')} frame(s)")
        else:
            top = attribution["client_top_scopes"][0]["scope"] if attribution["client_top_scopes"] else "none"
            attribution["owner"] = {
                "layer": "client",
                "phase": "frame",
                "measured_ms": client.get("max_frame_ms"),
                "lane": "client-perf / Lane D",
                "source_owner": "src/render/**, src/perf/perf-frame.cpp",
                "next_probe": ("performance.resource-window scopes, largest first; "
                               "raw frame_samples_ms for spikes"),
                "top_scope": top,
            }
            p50 = _number(client.get("p50_frame_ms"))
            budget = _number((report.get("numbers") or {}).get("client_frame_budget_ms"))
            shape = ("spikes" if p50 is not None and budget is not None
                     and p50 <= budget else "sustained")
            attribution["frame_shape"] = shape
            line = (f"FAIL client frame {client.get('max_frame_ms')} ms "
                    f"(over budget {client.get('over_budget_count')}, {shape}); "
                    f"top scope {top} -> client-perf -> performance.resource-window")
    attribution["line"] = line
    return attribution


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("run", help="run id or run directory")
    parser.add_argument("--json", action="store_true")
    parser.add_argument("--no-write", action="store_true")
    args = parser.parse_args()
    run_dir = _find_run(args.run)
    if run_dir is None:
        print(f"No run.json found for {args.run}", file=sys.stderr)
        return 2
    attribution = build(run_dir)
    if not args.no_write:
        path = run_dir / "perf-attribution.json"
        temporary = path.with_suffix(path.suffix + ".tmp")
        temporary.write_text(json.dumps(attribution, indent=2, sort_keys=True) + "\n",
                             encoding="utf-8")
        temporary.replace(path)
        attribution["report_path"] = str(path)
    print(json.dumps(attribution, indent=2, sort_keys=True) if args.json
          else attribution["line"])
    return {"PASS": 0, "FAIL": 1, "INCONCLUSIVE": 2}[attribution["status"]]


if __name__ == "__main__":
    raise SystemExit(main())
