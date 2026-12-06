"""Scene-independent 60 Hz / 240 FPS acceptance gate (R-PERF-GATE-01).

The server fixed-tick gate is owned by R-NPC-SERVER-60HZ-01 and the client
per-frame gate by R-PERF-CLIENT-240-01. This tool owns only the report shape and
the PASS / FAIL / INCONCLUSIVE verdict, and cites those rules through
`config/invariants/performance.json` instead of restating their numbers. Scene
expectations (mode, map, roster, gameplay events) live in
`devscripts/performance-scenes.json`.

It reads the run manifest and existing client/server event journals. It does not
start, stop, focus, or control the game. `--capture-window` and `--watch-visible`
use read-only Win32 window queries.

Exit codes: 0 PASS, 1 FAIL, 2 INCONCLUSIVE (invalid or missing evidence). A
missing measurement never becomes PASS.
"""

from __future__ import annotations

import argparse
import ctypes
from ctypes import wintypes
from datetime import datetime, timedelta, timezone
import hashlib
import json
import math
from pathlib import Path
import sys
import time
from typing import Any


ROOT = Path(__file__).resolve().parents[1]
LOGS = ROOT / "logs"
NUMBERS_PATH = ROOT / "config" / "invariants" / "performance.json"
SCENES_PATH = ROOT / "devscripts" / "performance-scenes.json"
CANONICAL_NUMBERS = {
    "client_frame_budget_ms": 4.167,
    "server_tick_budget_ms": 16.667,
    "server_min_hz": 59.9,
    "server_max_hz": 60.1,
    "acceptance_window_seconds": 60,
    "min_frame_samples": 14_400,
    "max_visible_observation_gap_seconds": 1.5,
    "allowed_dropped_steps": 0,
}


def _load_numbers(path: Path = NUMBERS_PATH) -> tuple[dict[str, Any], str, str]:
    """Read the config-owned gate numbers; fall back to the canonical values.

    A missing config is reported in the report (`numbers_source`) instead of
    silently changing the gate: the canonical values equal the two behavior
    rules, so evaluation stays valid and the absence is visible.
    """
    try:
        raw = path.read_bytes()
        data = json.loads(raw.decode("utf-8"))
        values = {key: data[key] for key in CANONICAL_NUMBERS if key in data}
        missing = [key for key in CANONICAL_NUMBERS if key not in values]
        if missing:
            raise ValueError("missing keys: " + ", ".join(missing))
        numbers = {key: float(value) for key, value in values.items()}
        return numbers, "config", hashlib.sha256(raw).hexdigest()
    except (OSError, ValueError, KeyError, TypeError):
        return dict(CANONICAL_NUMBERS), "builtin", ""


NUMBERS, NUMBERS_SOURCE, NUMBERS_SHA256 = _load_numbers()
FRAME_BUDGET_MS = float(NUMBERS["client_frame_budget_ms"])
TICK_BUDGET_MS = float(NUMBERS["server_tick_budget_ms"])
MIN_SERVER_HZ = float(NUMBERS["server_min_hz"])
MAX_SERVER_HZ = float(NUMBERS["server_max_hz"])
GOAL_SECONDS = float(NUMBERS["acceptance_window_seconds"])
MIN_FRAME_SAMPLES = int(NUMBERS["min_frame_samples"])
MAX_VISIBLE_OBSERVATION_GAP_S = float(NUMBERS["max_visible_observation_gap_seconds"])
ALLOWED_DROPPED_STEPS = int(NUMBERS["allowed_dropped_steps"])
MAX_WINDOW_GAP_US = 25_000
HOST_CONTENTION_MIN_SAMPLES = 3


def load_scenes(path: Path = SCENES_PATH) -> dict[str, dict[str, Any]]:
    """Return the scene registry; an unreadable registry is not a pass."""
    try:
        data = json.loads(path.read_text(encoding="utf-8"))
    except (OSError, ValueError):
        return {}
    scenes = data.get("scenes") if isinstance(data, dict) else None
    return scenes if isinstance(scenes, dict) else {}


def scene_config(scene_id: str, path: Path = SCENES_PATH) -> dict[str, Any] | None:
    scene = load_scenes(path).get(scene_id)
    return dict(scene) if isinstance(scene, dict) else None


def _sha256_file(path: Path) -> str | None:
    try:
        return hashlib.sha256(path.read_bytes()).hexdigest()
    except OSError:
        return None


def _utc(text: Any) -> datetime | None:
    if not isinstance(text, str) or not text:
        return None
    try:
        return datetime.fromisoformat(text.replace("Z", "+00:00"))
    except ValueError:
        return None


def _number(value: Any) -> float | None:
    if isinstance(value, bool) or not isinstance(value, (int, float)):
        return None
    value = float(value)
    return value if math.isfinite(value) else None


def _percentile(values: list[float], percentile: float) -> float | None:
    if not values:
        return None
    ordered = sorted(values)
    rank = max(0, min(len(ordered) - 1, math.ceil(percentile * len(ordered)) - 1))
    return ordered[rank]


def _find_run(target: str) -> Path | None:
    candidate = Path(target)
    if not candidate.is_absolute():
        candidate = (Path.cwd() / candidate).resolve()
    if candidate.is_dir() and (candidate / "run.json").is_file():
        return candidate
    if candidate.is_file() and candidate.name == "run.json":
        return candidate.parent
    if candidate.is_file() and candidate.name == "events.jsonl":
        return candidate.parent.parent
    if not LOGS.is_dir():
        return None
    for day in LOGS.iterdir():
        run_dir = day / target
        if run_dir.is_dir() and (run_dir / "run.json").is_file():
            return run_dir
    return None


def _journal_segments(path: Path) -> list[Path]:
    """Return rotated JSONL segments oldest first, followed by the active file."""
    if not path.parent.is_dir():
        return [path]
    segments = []
    for candidate in path.parent.glob("events-*.jsonl"):
        suffix = candidate.stem.removeprefix("events-")
        if suffix.isdigit():
            segments.append((int(suffix), candidate))
    return [candidate for _, candidate in sorted(segments)] + [path]


def _read_events(
    path: Path, accepted_events: set[str] | None = None
) -> tuple[list[dict[str, Any]], list[str]]:
    events: list[dict[str, Any]] = []
    errors: list[str] = []
    segments = _journal_segments(path)
    found = False
    for segment_path in segments:
        if not segment_path.is_file():
            continue
        found = True
        try:
            with segment_path.open("r", encoding="utf-8", errors="replace") as handle:
                for line_number, line in enumerate(handle, 1):
                    if not line.strip():
                        continue
                    try:
                        row = json.loads(line)
                    except json.JSONDecodeError:
                        errors.append(f"{segment_path}:{line_number}: malformed JSON")
                        continue
                    if (isinstance(row, dict) and
                            (accepted_events is None or
                             row.get("event") in accepted_events)):
                        events.append(row)
        except OSError as exc:
            errors.append(f"cannot read {segment_path}: {exc}")
    if not found:
        errors.append(f"cannot read {path}: no journal segment exists")
    return events, errors


CLIENT_EVENTS = {"performance.fps"}
SERVER_EVENTS = {
    "performance.server-tick-window", "server.tick.rate",
    "npc.spawn.resolved", "npc.movement-metric", "npc.pursuit-state", "npc.shot",
    "npc.slow-update", "npc.nav-budget", "npc.lod.window",
    "server.world-phase-window",
}


def _instance(manifest: dict[str, Any], role: str) -> dict[str, Any] | None:
    for row in manifest.get("instances", []):
        if isinstance(row, dict) and str(row.get("role", "")).lower() == role:
            return row
    return None


def _event_fields(rows: list[dict[str, Any]], name: str) -> list[dict[str, Any]]:
    return [row.get("fields") or {} for row in rows if row.get("event") == name]


def _window_bounds(fields: dict[str, Any]) -> tuple[int, int] | None:
    start = fields.get("window_start_steady_us")
    end = fields.get("window_end_steady_us")
    if not isinstance(start, int) or not isinstance(end, int) or end <= start:
        return None
    return start, end


def _continuous(windows: list[tuple[int, int]]) -> bool:
    if not windows:
        return False
    ordered = sorted(windows)
    for (_, previous_end), (next_start, _) in zip(ordered, ordered[1:]):
        if next_start - previous_end > MAX_WINDOW_GAP_US:
            return False
    return True


def _inside_common(
    rows: list[dict[str, Any]], common_start: int, common_end: int
) -> list[dict[str, Any]]:
    selected = []
    for row in rows:
        bounds = _window_bounds(row)
        if bounds and bounds[0] < common_end and bounds[1] > common_start:
            selected.append(row)
    return sorted(selected, key=lambda row: _window_bounds(row)[0])


def _validate_visibility(
    rows: list[dict[str, Any]],
    first_frame_wall: datetime | None,
    last_frame_wall: datetime | None,
    expected_pid: int | None,
) -> tuple[bool, list[str], list[dict[str, Any]]]:
    errors: list[str] = []
    observations = []
    for row in rows:
        observed = _utc(row.get("observed_utc"))
        if observed is None:
            errors.append("visible-window evidence has no valid observed_utc")
            continue
        observations.append((observed, row))
    observations.sort(key=lambda item: item[0])
    good = [
        (when, row) for when, row in observations
        if row.get("window_visible") is True
        and row.get("minimized") is False
        and bool(row.get("window_title"))
        and (expected_pid is None or row.get("pid") == expected_pid)
    ]
    segments: list[list[tuple[datetime, dict[str, Any]]]] = []
    for item in good:
        if (not segments or
                (item[0] - segments[-1][-1][0]).total_seconds() >
                MAX_VISIBLE_OBSERVATION_GAP_S):
            segments.append([item])
        else:
            segments[-1].append(item)
    qualifying = [segment for segment in segments
                  if len(segment) >= 2 and
                  (segment[-1][0] - segment[0][0]).total_seconds() >= GOAL_SECONDS]
    segment = max(qualifying, key=lambda x: (x[-1][0] - x[0][0]).total_seconds()) \
        if qualifying else []
    valid = bool(segment)
    if not valid:
        errors.append(
            "need continuously sampled visible, non-minimized client-window evidence "
            f"for at least {GOAL_SECONDS:.0f} s with no observation gap over "
            f"{MAX_VISIBLE_OBSERVATION_GAP_S:.1f} s"
        )
    else:
        good = segment
    if valid and first_frame_wall and last_frame_wall:
        valid = (
            abs((good[0][0] - first_frame_wall).total_seconds()) <= 5.0
            and abs((good[-1][0] - last_frame_wall).total_seconds()) <= 5.0
        )
        if not valid:
            errors.append("frame samples do not align with the continuously visible window")
    if rows and expected_pid is not None and any(
        row.get("window_visible") is True and row.get("pid") != expected_pid
        for row in rows
    ):
        errors.append("visible-window evidence PID does not match the pinned client")
        valid = False
    if valid:
        visible_rows = [row for _, row in good]
    else:
        visible_rows = [row for _, row in good]
    if not valid and not errors:
        errors.append(
            "need visible, non-minimized titled observations for the pinned client"
        )
    return valid, errors, visible_rows


def _inside_wall_interval(
    rows: list[dict[str, Any]], start: datetime | None, end: datetime | None
) -> list[dict[str, Any]]:
    if start is None or end is None:
        return []
    selected = []
    for row in rows:
        wall = _utc(row.get("wall_time"))
        if wall is not None and start <= wall <= end:
            selected.append(row)
    return selected


def _frame_evidence(rows: list[dict[str, Any]], common_start: int, common_end: int):
    fps_rows = [
        {**(row.get("fields") or {}), "_wall_time": row.get("wall_time")}
        for row in rows if row.get("event") == "performance.fps"
    ]
    fps_rows = _inside_common(fps_rows, common_start, common_end)
    dips: list[str] = []
    invalid: list[str] = []
    all_samples: list[dict[str, Any]] = []
    previous_last: int | None = None
    focus_ok = True
    uncapped = True
    for index, row in enumerate(fps_rows):
        bounds = _window_bounds(row)
        samples = row.get("frame_samples_ms")
        count = row.get("sample_count")
        overflow = row.get("sample_overflow_count")
        first = row.get("first_frame_sequence")
        last = row.get("last_frame_sequence")
        if not isinstance(samples, list) or not isinstance(count, int):
            invalid.append(f"frame window {index}: raw frame samples/count missing")
            continue
        if count != len(samples) or overflow != 0:
            invalid.append(f"frame window {index}: sample count mismatch or overflow")
        if not isinstance(first, int) or not isinstance(last, int) or last - first + 1 != count:
            invalid.append(f"frame window {index}: frame sequence is incomplete")
        if previous_last is not None and isinstance(first, int) and first != previous_last + 1:
            invalid.append(f"frame window {index}: sequence gap or duplicate")
        if isinstance(last, int):
            previous_last = last
        if row.get("max_frames") != 0:
            uncapped = False
        if row.get("focused") not in (1, True):
            focus_ok = False
        for offset, value in enumerate(samples):
            number = _number(value)
            if number is None or number <= 0:
                invalid.append(f"frame window {index}: invalid frame duration at {offset}")
                continue
            all_samples.append({"sequence": (first + offset) if isinstance(first, int) else None,
                                "frame_ms": number})
    if not fps_rows:
        invalid.append("no raw performance.fps windows cover the common interval")
    if not uncapped:
        invalid.append("client was not uncapped (max_frames must be 0)")
    if not focus_ok:
        invalid.append("one or more frame windows were unfocused")
    values = [item["frame_ms"] for item in all_samples]
    over = [item for item in all_samples if item["frame_ms"] > FRAME_BUDGET_MS]
    if over:
        dips.append(f"{len(over)} frames exceeded {FRAME_BUDGET_MS:.3f} ms")
    return {
        "windows": len(fps_rows),
        "sample_count": len(values),
        "p50_frame_ms": _percentile(values, 0.50),
        "p95_frame_ms": _percentile(values, 0.95),
        "p99_frame_ms": _percentile(values, 0.99),
        "p99_99_frame_ms": _percentile(values, 0.9999),
        "min_frame_ms": min(values) if values else None,
        "max_frame_ms": max(values) if values else None,
        "frame_time_range_ms": max(values) - min(values) if values else None,
        "min_render_fps": 1000.0 / max(values) if values else None,
        "over_budget_count": len(over),
        "over_budget_frames": over,
        "worst_frames": sorted(all_samples, key=lambda item: item["frame_ms"],
                               reverse=True)[:12],
        "frame_samples": all_samples,
        "focus_ok": focus_ok,
        "uncapped": uncapped,
        "display_hz": sorted({row.get("display_hz") for row in fps_rows
                               if _number(row.get("display_hz")) is not None}),
        "measurement_classes": sorted({str(row.get("measurement_class", ""))
                                        for row in fps_rows}),
        "continuous": _continuous([_window_bounds(row) for row in fps_rows
                                   if _window_bounds(row)]),
    }, dips, invalid


def _server_evidence(
    rows: list[dict[str, Any]], common_start: int, common_end: int
):
    tick_rows = [
        row.get("fields") or {} for row in rows
        if row.get("event") == "performance.server-tick-window"
    ]
    rate_rows = [
        row.get("fields") or {} for row in rows if row.get("event") == "server.tick.rate"
    ]
    tick_rows = _inside_common(tick_rows, common_start, common_end)
    rate_rows = _inside_common(rate_rows, common_start, common_end)
    dips: list[str] = []
    invalid: list[str] = []
    tick_samples: list[dict[str, Any]] = []
    previous_tick: int | None = None
    for index, row in enumerate(tick_rows):
        samples = row.get("tick_samples")
        count = row.get("sample_count")
        first = row.get("first_tick")
        last = row.get("last_tick")
        if not isinstance(samples, list) or not isinstance(count, int):
            invalid.append(f"tick window {index}: raw tick samples/count missing")
            continue
        if count != len(samples) or row.get("tick_count") != count:
            invalid.append(f"tick window {index}: tick sample count mismatch/truncation")
        if not isinstance(first, int) or not isinstance(last, int) or last - first + 1 != count:
            invalid.append(f"tick window {index}: tick sequence is incomplete")
        if previous_tick is not None and isinstance(first, int) and first != previous_tick + 1:
            invalid.append(f"tick window {index}: sequence gap or duplicate")
        for offset, sample in enumerate(samples):
            if not isinstance(sample, dict):
                invalid.append(f"tick window {index}: malformed tick sample")
                continue
            tick = sample.get("tick")
            duration = _number(sample.get("total_ms"))
            if not isinstance(tick, int) or duration is None or duration <= 0:
                invalid.append(f"tick window {index}: invalid tick id/duration")
                continue
            expected = first + offset if isinstance(first, int) else None
            if expected is not None and tick != expected:
                invalid.append(f"tick window {index}: tick order mismatch")
            tick_samples.append({"tick": tick, "total_ms": duration})
        if isinstance(last, int):
            previous_tick = last
    rate_values: list[float] = []
    dropped_steps = 0
    drift_values: list[float] = []
    for index, row in enumerate(rate_rows):
        hz = _number(row.get("hz"))
        produced = row.get("ticks_produced")
        first = row.get("first_tick")
        last = row.get("last_tick")
        if hz is None or not isinstance(produced, int) or not isinstance(first, int) or not isinstance(last, int):
            invalid.append(f"rate window {index}: measured rate/tick identity missing")
            continue
        if last - first + 1 != produced:
            invalid.append(f"rate window {index}: tick count does not match sequence")
        if not (MIN_SERVER_HZ <= hz <= MAX_SERVER_HZ):
            dips.append(f"rate window {index}: {hz:.6f} Hz is outside "
                        f"{MIN_SERVER_HZ:.1f}-{MAX_SERVER_HZ:.1f}")
        rate_values.append(hz)
        drops = row.get("dropped_steps")
        if not isinstance(drops, int):
            invalid.append(f"rate window {index}: dropped-step count missing")
        else:
            dropped_steps += drops
        drift = _number(row.get("simulation_time_drift_ms"))
        if drift is None:
            invalid.append(f"rate window {index}: simulation-time drift missing")
        else:
            drift_values.append(drift)
    if not tick_rows:
        invalid.append("no raw server tick windows cover the common interval")
    if not rate_rows:
        invalid.append("no measured server.tick.rate windows cover the common interval")
    rate_windows = [_window_bounds(row) for row in rate_rows]
    valid_rate_windows = [bounds for bounds in rate_windows if bounds]
    rate_continuous = _continuous(valid_rate_windows)
    if not rate_continuous:
        invalid.append("server rate windows have a gap")
    if len(rate_rows) < math.ceil((common_end - common_start) / 1_000_000):
        invalid.append("server rate-window count is below one measured rate per common second")
    late = [sample for sample in tick_samples if sample["total_ms"] > TICK_BUDGET_MS]
    if late:
        dips.append(f"{len(late)} fixed ticks exceeded {TICK_BUDGET_MS:.3f} ms")
    if dropped_steps > ALLOWED_DROPPED_STEPS:
        dips.append(f"server dropped {dropped_steps} fixed simulation steps")
    roster_windows = [
        {"mode": row.get("mode"), "npcs": row.get("npcs"),
         "players": row.get("players")}
        for row in tick_rows
    ]
    avg_phase: dict[str, float | None] = {}
    for key in ("npc_avg_ms", "projectile_avg_ms", "contact_weapon_avg_ms",
                "snapshot_avg_ms", "gamemode_avg_ms", "players_avg_ms",
                "total_avg_ms"):
        values = [number for row in tick_rows
                  if (number := _number(row.get(key))) is not None]
        avg_phase[key] = (sum(values) / len(values)) if values else None

    # Wall-clock tick time can spike because the host preempted the process.
    # The world-phase average is the work the tick actually did. Report both
    # so a failure says whether the code or the host lost the tick.
    work_values = sorted(
        value for row in tick_rows
        if (value := _number(row.get("total_avg_ms"))) is not None)
    work_over = sum(1 for value in work_values if value > TICK_BUDGET_MS)
    work_median = (work_values[len(work_values) // 2] if work_values else None)
    work_p95 = (work_values[min(len(work_values) - 1,
                                int(len(work_values) * 0.95))]
                if work_values else None)

    # Failure attribution: which actor/phase actually lost the tick. These are
    # diagnostic only; the gate verdict still comes from the rate/tick budget.
    slow_rows = _inside_common(
        _event_fields(rows, "npc.slow-update"), common_start, common_end)
    slow_actors: list[dict[str, Any]] = []
    for row in slow_rows:
        total = _number(row.get("total_ms"))
        if total is None:
            continue
        slow_actors.append({
            "actor": row.get("actor"),
            "total_ms": total,
            "decision_ms": _number(row.get("decision_ms")),
            "navigator_ms": _number(row.get("navigator_ms")),
            "collision_ms": _number(row.get("collision_ms")),
            "physics_ms": _number(row.get("physics_ms")),
            "state": row.get("state"),
        })
    slow_actors.sort(key=lambda item: item["total_ms"], reverse=True)
    slow_actors = slow_actors[:8]

    nav_rows = _inside_common(
        _event_fields(rows, "npc.nav-budget"), common_start, common_end)
    nav_values = [value for row in nav_rows
                  if (value := _number(row.get("max_ms"))) is not None]
    nav_deferred = sum(int(row.get("deferred_this_tick") or 0)
                       for row in nav_rows)

    lod_rows = _inside_common(
        _event_fields(rows, "npc.lod.window"), common_start, common_end)
    lod_last = lod_rows[-1] if lod_rows else {}

    world_rows = _inside_common(
        _event_fields(rows, "server.world-phase-window"),
        common_start, common_end)
    world_phase_avg: dict[str, float | None] = {}
    for key in ("npc_sim_ms", "projectiles_ms", "physical_contact_ms"):
        values = [value for row in world_rows
                  if (value := _number(row.get(key))) is not None]
        world_phase_avg[key] = (sum(values) / len(values)) if values else None

    # The per-tick wall sample is the one that fails the 16.667 ms budget.
    # Keep its own phase split so a late tick names the owner, not just a count.
    slow_ticks: list[dict[str, Any]] = []
    for row in tick_rows:
        for sample in row.get("slowest_ticks") or []:
            if not isinstance(sample, dict):
                continue
            total = _number(sample.get("total_ms"))
            if total is None or total <= TICK_BUDGET_MS:
                continue
            slow_ticks.append({
                "tick": sample.get("tick"),
                "total_ms": total,
                "npc_ms": _number(sample.get("npc_ms")),
                "gamemode_ms": _number(sample.get("gamemode_ms")),
                "players_ms": _number(sample.get("players_ms")),
                "snapshot_ms": _number(sample.get("snapshot_ms")),
                "projectile_ms": _number(sample.get("projectile_ms")),
            })
    slow_ticks.sort(key=lambda item: item["total_ms"], reverse=True)
    slow_ticks = slow_ticks[:6]

    return {
        "tick_windows": len(tick_rows),
        "rate_windows": len(rate_rows),
        "rate_continuous": rate_continuous,
        "tick_count": len(tick_samples),
        "min_tick_ms": min((x["total_ms"] for x in tick_samples), default=None),
        "max_tick_ms": max((x["total_ms"] for x in tick_samples), default=None),
        "late_tick_count": len(late),
        "late_ticks": late,
        "slowest_ticks": sorted(tick_samples, key=lambda item: item["total_ms"],
                                reverse=True)[:12],
        "tick_samples": tick_samples,
        "min_hz": min(rate_values) if rate_values else None,
        "max_hz": max(rate_values) if rate_values else None,
        "dropped_steps": dropped_steps,
        "net_simulation_time_drift_ms": sum(drift_values) if drift_values else None,
        "max_abs_window_drift_ms": max((abs(x) for x in drift_values), default=None),
        "continuous": _continuous([_window_bounds(row) for row in tick_rows
                                   if _window_bounds(row)]),
        "roster_windows": roster_windows,
        "min_npcs": min((row["npcs"] for row in roster_windows
                         if isinstance(row.get("npcs"), int)), default=None),
        "max_npcs": max((row["npcs"] for row in roster_windows
                         if isinstance(row.get("npcs"), int)), default=None),
        "player_windows": sum(1 for row in roster_windows
                              if isinstance(row.get("players"), int)
                              and row["players"] > 0),
        "avg_phase_ms": avg_phase,
        "tick_work": {"median_ms": work_median, "p95_ms": work_p95,
                      "over_budget_windows": work_over,
                      "windows": len(work_values)},
        "slow_actors": slow_actors,
        "nav_budget": {"max_ms": max(nav_values) if nav_values else None,
                       "deferred": nav_deferred,
                       "windows": len(nav_rows)},
        "lod": {"hot": lod_last.get("hot_samples"),
                "warm": lod_last.get("warm_samples"),
                "cold": lod_last.get("cold_samples"),
                "wakes": lod_last.get("wakes")},
        "world_phase_avg_ms": world_phase_avg,
        "slow_ticks": slow_ticks,
    }, dips, invalid


def _match_any(value: Any, needles: list[str] | tuple[str, ...]) -> bool:
    text = str(value or "").lower()
    return any(str(needle).lower() in text for needle in needles if str(needle))


def _instance_args(manifest: dict[str, Any], role: str) -> list[str]:
    instance = _instance(manifest, role) or {}
    return [str(item) for item in instance.get("args", [])]


def _all_args(manifest: dict[str, Any]) -> list[str]:
    return [str(item) for row in manifest.get("instances", [])
            if isinstance(row, dict) for item in row.get("args", [])]


def _build_identity_check(manifest: dict[str, Any]) -> list[str]:
    """Return invalid-evidence errors for the pinned EXE and game DLL identity."""
    build = manifest.get("build_identity") or {}
    executable = build.get("executable") or manifest.get("executable")
    declared = build.get("executable_sha256") or build.get("sha256")
    errors: list[str] = []
    if not executable or not declared:
        errors.append("run manifest does not pin the executable path and SHA-256")
    else:
        actual = _sha256_file(Path(str(executable)))
        if actual is None:
            errors.append(f"pinned executable is missing: {executable}")
        elif actual.lower() != str(declared).lower():
            errors.append("pinned executable SHA-256 does not match the file on disk")
    if not build.get("game_generation") and not build.get("game_dll_sha256"):
        errors.append("run manifest does not pin a game DLL generation or SHA-256")
    return errors


def analyze(
    manifest: dict[str, Any],
    client_rows: list[dict[str, Any]],
    server_rows: list[dict[str, Any]],
    visibility_rows: list[dict[str, Any]],
    scene: dict[str, Any] | None = None,
) -> dict[str, Any]:
    failures: list[str] = []
    incomplete: list[str] = []
    reasons: list[str] = []
    scene = scene or {}
    scene_id = str(scene.get("id", ""))
    client_instance = _instance(manifest, "client") or {}
    server_instance = _instance(manifest, "server") or {}
    mode = str(manifest.get("mode") or client_instance.get("mode") or "")
    map_name = str(manifest.get("map") or "")

    if not scene:
        incomplete.append("no scene config was supplied (--scene)")
        reasons.append("scene_missing")
    else:
        required_modes = scene.get("required_mode") or []
        if (not _match_any(mode, required_modes) and
                not _match_any(manifest.get("launch_mode_name", ""), required_modes)):
            incomplete.append(
                f"run mode {mode or 'missing'} does not match scene {scene_id}")
            reasons.append("scene_mismatch")
        required_maps = scene.get("required_map") or []
        if required_maps and not _match_any(map_name, required_maps):
            incomplete.append(
                f"run map {map_name or 'missing'} does not match scene {scene_id}")
            reasons.append("scene_mismatch")
        expected_launch = str(scene.get("launch_mode", "") or "")
        actual_launch = str(manifest.get("launch_mode", "") or "")
        if expected_launch and actual_launch and expected_launch != actual_launch:
            incomplete.append(
                f"run launch mode {actual_launch} does not match scene {scene_id} "
                f"(expected {expected_launch})")
            reasons.append("scene_mismatch")

    if not client_instance or not server_instance:
        incomplete.append("run manifest must pin one client and one authoritative server")

    args = [item.lower() for item in _all_args(manifest)]
    if any("headless" in arg for arg in args):
        incomplete.append("run launch arguments include a headless flag")
        reasons.append("headless")
    if not args:
        incomplete.append("run manifest launch arguments are missing")
    for forbidden in scene.get("forbid_server_args") or []:
        if str(forbidden).lower() in [item.lower() for item in
                                      _instance_args(manifest, "server")]:
            incomplete.append(
                f"server launch arguments override the scene roster ({forbidden})")
            reasons.append("roster_mismatch")
    if scene.get("require_client_ai"):
        client_command = " ".join(_instance_args(manifest, "client")).lower()
        if "player_control ai" not in client_command:
            incomplete.append("client AI control was not active for the run")
            reasons.append("client_ai_inactive")

    identity_errors = _build_identity_check(manifest)
    if identity_errors:
        incomplete.extend(identity_errors)
        reasons.append("stale_exe")

    client_fps_all = [row for row in client_rows if row.get("event") == "performance.fps"]
    visible, visibility_errors, visible_rows = _validate_visibility(
        visibility_rows, None, None, client_instance.get("pid")
    )
    if visible:
        visible_start = _utc(visible_rows[0].get("observed_utc"))
        visible_end = _utc(visible_rows[-1].get("observed_utc"))
        client_window_rows = _inside_wall_interval(client_rows, visible_start, visible_end)
        server_window_rows = _inside_wall_interval(server_rows, visible_start, visible_end)
    else:
        visible_start = visible_end = None
        client_window_rows = server_window_rows = []
        incomplete.extend(visibility_errors)
        reasons.append("sample_gap")
    client_fps = [row for row in client_window_rows if row.get("event") == "performance.fps"]
    tick_windows = [row for row in server_window_rows
                    if row.get("event") == "performance.server-tick-window"]
    rate_windows = [row for row in server_window_rows if row.get("event") == "server.tick.rate"]
    all_sets = [client_fps, tick_windows, rate_windows]
    bounds = [
        [b for row in rows if (b := _window_bounds(row.get("fields") or {}))]
        for rows in all_sets
    ]
    if any(not row_bounds for row_bounds in bounds):
        incomplete.append("client frame and server tick/rate windows need common-clock bounds")
        common_start = common_end = 0
    else:
        common_start = max(min(x[0] for x in row_bounds) for row_bounds in bounds)
        common_end = min(max(x[1] for x in row_bounds) for row_bounds in bounds)
    common_seconds = max(0.0, (common_end - common_start) / 1_000_000.0)
    window_policy = "continuous_visible_window"
    if common_seconds > GOAL_SECONDS:
        # Warmup is outside acceptance (scenario warms before the measured run).
        # Keep the steady-state tail so a startup hitch is not silently counted
        # as a gameplay dip, and so the window is exactly the required length.
        common_start = common_end - int(round(GOAL_SECONDS * 1_000_000))
        common_seconds = GOAL_SECONDS
        window_policy = f"last_{GOAL_SECONDS:.0f}s_of_continuous_visible_window"
    if common_seconds < GOAL_SECONDS:
        incomplete.append(
            f"common client/server coverage is only {common_seconds:.3f} s "
            f"(needs {GOAL_SECONDS:.0f} s)")
        reasons.append("short_window")

    frames, frame_dips, frame_invalid = _frame_evidence(
        client_window_rows, common_start, common_end)
    server, server_dips, server_invalid = _server_evidence(
        server_window_rows, common_start, common_end)
    failures.extend(frame_dips)
    failures.extend(server_dips)
    incomplete.extend(frame_invalid)
    incomplete.extend(server_invalid)
    if any("uncapped" in item for item in frame_invalid):
        reasons.append("capped")
    if any("unfocused" in item for item in frame_invalid):
        reasons.append("unfocused")
    if not frames["continuous"]:
        incomplete.append("client frame windows have a gap")
        reasons.append("sample_gap")
    if not server["continuous"]:
        incomplete.append("server tick windows have a gap")
        reasons.append("sample_gap")
    if frames["sample_count"] < max(MIN_FRAME_SAMPLES, math.ceil(240 * common_seconds)):
        # Fewer frames than the target rate is a measured miss, not missing
        # evidence: the raw stream is complete but the client did not produce
        # 240 frames per second.
        failures.append(
            f"client produced only {frames['sample_count']} frames in the window "
            f"(needs {MIN_FRAME_SAMPLES} at 240 FPS)")
    if server["tick_count"] < math.ceil(60 * common_seconds):
        failures.append(
            f"server produced only {server['tick_count']} fixed ticks in the window "
            f"(needs 60 per second)")

    required_events = scene.get("required_events") or [
        "npc.spawn.resolved", "npc.movement-metric", "npc.pursuit-state", "npc.shot"]
    gameplay = {
        event: sum(1 for row in server_window_rows if row.get("event") == event)
        for event in required_events
    }
    for event, count in gameplay.items():
        if count <= 0:
            incomplete.append(f"no {event} event was observed in the measured window")
            reasons.append("gameplay_absent")

    if "npcs" in scene:
        expected_npcs = scene.get("npcs")
        expected_players = scene.get("players", 1)
        roster_ok = bool(server["roster_windows"]) and all(
            row.get("npcs") == expected_npcs and row.get("players") == expected_players
            for row in server["roster_windows"])
        if not roster_ok:
            incomplete.append(
                f"observed roster {server['min_npcs']}..{server['max_npcs']} NPCs / "
                f"{server['player_windows']} player windows does not match scene "
                f"{expected_npcs} NPCs / {expected_players} player")
            reasons.append("roster_mismatch")

    display_hz = frames["display_hz"]
    visible_240 = any(_number(hz) is not None and float(hz) >= 240.0
                      for hz in display_hz)
    if not display_hz:
        incomplete.append("client display refresh rate was not reported")
        reasons.append("display_unmeasured")

    host_cpu = [_number(row.get("host_cpu_percent")) for row in visible_rows]
    host_cpu = [value for value in host_cpu if value is not None]
    hot_samples = sum(1 for value in host_cpu if value >= 90.0)
    if hot_samples >= HOST_CONTENTION_MIN_SAMPLES:
        incomplete.append(
            f"host CPU was at or above 90% in {hot_samples} of {len(host_cpu)} "
            f"observations (max {max(host_cpu):.1f}%)")
        reasons.append("host_contention")
    host_mem = [_number(row.get("host_free_mem_mb")) for row in visible_rows]
    host_mem = [value for value in host_mem if value is not None]
    if host_mem and min(host_mem) < 1024.0:
        incomplete.append(
            f"host free memory fell to {min(host_mem):.0f} MiB during the "
            f"measured window")
        reasons.append("host_memory_pressure")

    fps_walls = [_utc(row.get("wall_time")) for row in client_fps]
    fps_walls = [x for x in fps_walls if x is not None]
    if fps_walls:
        visible, visibility_errors, visible_rows = _validate_visibility(
            visibility_rows, min(fps_walls), max(fps_walls), client_instance.get("pid")
        )
    else:
        incomplete.append("client performance windows have no wall timestamps inside the visible interval")
    if not visible and visibility_errors:
        incomplete.extend(x for x in visibility_errors if x not in incomplete)

    # Invalid evidence wins over a measured dip: a run measured on a saturated
    # host, an unfocused window, a truncated stream, or a stale build cannot
    # attribute a slow phase to a code owner. Measured misses stay in
    # `failures` as advisory data.
    distinct_reasons = sorted(set(reasons))
    if incomplete:
        status = "INCONCLUSIVE"
        if not distinct_reasons:
            distinct_reasons = ["invalid_evidence"]
    elif failures:
        status = "FAIL"
    else:
        status = "PASS"
    build = manifest.get("build_identity") or {}
    return {
        "status": status,
        "rule": "R-PERF-GATE-01",
        "cites": ["R-PERF-CLIENT-240-01", "R-NPC-SERVER-60HZ-01"],
        "scene": {"id": scene_id, "label": scene.get("label", ""),
                  "launch_mode": scene.get("launch_mode")},
        "host": {"cpu_max_percent": max(host_cpu) if host_cpu else None,
                 "free_mem_min_mb": min(host_mem) if host_mem else None},
        "numbers": {key: NUMBERS[key] for key in CANONICAL_NUMBERS},
        "numbers_source": NUMBERS_SOURCE,
        "numbers_sha256": NUMBERS_SHA256,
        "evidence_layers": {"server_rate": "exe", "client_frame": "exe+dll"},
        "identity": {
            "run_id": manifest.get("run_id", ""),
            "build_id": manifest.get("build_id", ""),
            "artifact_id": manifest.get("artifact_id", ""),
            "source_generation": manifest.get("source_generation", ""),
            "exe_source_generation": build.get("source_generation"),
            "executable": build.get("executable") or manifest.get("executable", ""),
            "executable_sha256": build.get("executable_sha256") or build.get("sha256", ""),
            "game_generation": build.get("game_generation", manifest.get("game_generation", "")),
            "game_dll_sha256": build.get("game_dll_sha256", ""),
            "mode": manifest.get("mode", ""),
            "map": manifest.get("map", ""),
            "profile": manifest.get("profile", ""),
            "launch_mode": manifest.get("launch_mode", ""),
            "client_pid": client_instance.get("pid"),
            "server_pid": server_instance.get("pid"),
            "client_journal": client_instance.get("journal_path", ""),
            "server_journal": server_instance.get("journal_path", ""),
            "client_journal_segments": [str(p) for p in _journal_segments(
                Path(client_instance.get("journal_path") or ""))
                if p.is_file()],
            "server_journal_segments": [str(p) for p in _journal_segments(
                Path(server_instance.get("journal_path") or ""))
                if p.is_file()],
        },
        "common_window": {"start_steady_us": common_start, "end_steady_us": common_end,
                          "seconds": common_seconds, "policy": window_policy},
        "client": frames,
        "server": server,
        "gameplay": gameplay,
        "visible_window_observations": visible_rows,
        "visible_interval_utc": {
            "start": visible_start.isoformat().replace("+00:00", "Z") if visible_start else None,
            "end": visible_end.isoformat().replace("+00:00", "Z") if visible_end else None,
        },
        "display_hz": display_hz,
        "visible_240": visible_240,
        "failures": failures,
        "incomplete": incomplete,
        "reasons": distinct_reasons,
    }


def _visible_windows(pid: int) -> list[dict[str, Any]]:
    if sys.platform != "win32":
        raise RuntimeError("window visibility queries are available on Windows only")
    user32 = ctypes.WinDLL("user32", use_last_error=True)
    enum_windows = user32.EnumWindows
    callback_type = ctypes.WINFUNCTYPE(wintypes.BOOL, wintypes.HWND, wintypes.LPARAM)
    enum_windows.argtypes = [callback_type, wintypes.LPARAM]
    enum_windows.restype = wintypes.BOOL
    get_pid = user32.GetWindowThreadProcessId
    get_pid.argtypes = [wintypes.HWND, ctypes.POINTER(wintypes.DWORD)]
    get_pid.restype = wintypes.DWORD
    is_visible = user32.IsWindowVisible
    is_visible.argtypes = [wintypes.HWND]
    is_visible.restype = wintypes.BOOL
    is_iconic = user32.IsIconic
    is_iconic.argtypes = [wintypes.HWND]
    is_iconic.restype = wintypes.BOOL
    get_title = user32.GetWindowTextW
    get_title.argtypes = [wintypes.HWND, wintypes.LPWSTR, ctypes.c_int]
    get_title.restype = ctypes.c_int
    found: list[dict[str, Any]] = []

    @callback_type
    def visit(hwnd: int, _: int) -> bool:
        owner = wintypes.DWORD()
        get_pid(hwnd, ctypes.byref(owner))
        if owner.value == pid:
            title = ctypes.create_unicode_buffer(512)
            get_title(hwnd, title, len(title))
            found.append({"hwnd": hex(hwnd), "window_title": title.value,
                          "window_visible": bool(is_visible(hwnd)),
                          "minimized": bool(is_iconic(hwnd))})
        return True

    enum_windows(visit, 0)
    return found


def _host_cpu_percent(sample_seconds: float = 0.2) -> float | None:
    """Host-wide busy CPU percentage from two GetSystemTimes deltas."""
    if sys.platform != "win32":
        return None
    kernel32 = ctypes.WinDLL("kernel32", use_last_error=True)

    class FileTime(ctypes.Structure):
        _fields_ = [("low", wintypes.DWORD), ("high", wintypes.DWORD)]

    def read() -> tuple[int, int, int]:
        idle, kernel, user = FileTime(), FileTime(), FileTime()
        if not kernel32.GetSystemTimes(ctypes.byref(idle), ctypes.byref(kernel),
                                       ctypes.byref(user)):
            raise OSError(ctypes.get_last_error(), "GetSystemTimes failed")
        value = lambda item: (item.high << 32) | item.low  # noqa: E731
        return value(idle), value(kernel), value(user)

    try:
        idle_0, kernel_0, user_0 = read()
    except OSError:
        return None
    time.sleep(max(0.02, sample_seconds))
    try:
        idle_1, kernel_1, user_1 = read()
    except OSError:
        return None
    total = (kernel_1 - kernel_0) + (user_1 - user_0)
    idle = idle_1 - idle_0
    if total <= 0:
        return None
    return round(max(0.0, min(100.0, 100.0 * (total - idle) / total)), 1)


def _host_free_mem_mb() -> float | None:
    """Host-wide free physical memory in MiB (Windows only)."""
    if sys.platform != "win32":
        return None

    class MemoryStatus(ctypes.Structure):
        _fields_ = [
            ("length", wintypes.DWORD),
            ("memory_load", wintypes.DWORD),
            ("total_phys", ctypes.c_ulonglong),
            ("avail_phys", ctypes.c_ulonglong),
            ("total_page_file", ctypes.c_ulonglong),
            ("avail_page_file", ctypes.c_ulonglong),
            ("total_virtual", ctypes.c_ulonglong),
            ("avail_virtual", ctypes.c_ulonglong),
            ("avail_extended_virtual", ctypes.c_ulonglong),
        ]

    status = MemoryStatus()
    status.length = ctypes.sizeof(MemoryStatus)
    try:
        if not ctypes.windll.kernel32.GlobalMemoryStatusEx(ctypes.byref(status)):
            return None
    except OSError:
        return None
    return round(status.avail_phys / (1024.0 * 1024.0), 1)


def _pid_alive(pid: int) -> bool:
    if pid <= 0:
        return False
    if sys.platform != "win32":
        try:
            import os
            os.kill(pid, 0)
            return True
        except OSError:
            return False
    kernel32 = ctypes.WinDLL("kernel32", use_last_error=True)
    handle = kernel32.OpenProcess(0x1000, False, int(pid))
    if not handle:
        return False
    try:
        exit_code = ctypes.c_ulong()
        return bool(kernel32.GetExitCodeProcess(handle, ctypes.byref(exit_code))
                    and exit_code.value == 259)
    finally:
        kernel32.CloseHandle(handle)


def sample_window(run_dir: Path, pid: int) -> dict[str, Any]:
    """Append one read-only visibility+host observation for the client PID."""
    windows = _visible_windows(pid)
    visible = [w for w in windows if w["window_visible"] and not w["minimized"] and w["window_title"]]
    observation = {
        "observed_utc": datetime.now(timezone.utc).isoformat(timespec="milliseconds").replace("+00:00", "Z"),
        "pid": pid,
        "window_visible": bool(visible),
        "minimized": bool(windows) and all(w["minimized"] for w in windows),
        "window_title": visible[0]["window_title"] if visible else "",
        "host_cpu_percent": _host_cpu_percent(0.05),
        "host_free_mem_mb": _host_free_mem_mb(),
        "windows": windows,
    }
    path = run_dir / "visible-window-checks.jsonl"
    path.parent.mkdir(parents=True, exist_ok=True)
    with path.open("a", encoding="utf-8") as handle:
        handle.write(json.dumps(observation, separators=(",", ":")) + "\n")
    return observation | {"evidence_path": str(path)}


def capture_window(run_dir: Path, manifest: dict[str, Any]) -> dict[str, Any]:
    client = _instance(manifest, "client")
    if not client or not isinstance(client.get("pid"), int):
        raise RuntimeError("run manifest has no client PID")
    return sample_window(run_dir, client["pid"])


def watch_visible(run_dir: Path, manifest: dict[str, Any], interval: float) -> int:
    """Sample the visible client window once per interval while the client lives."""
    client = _instance(manifest, "client")
    if not client or not isinstance(client.get("pid"), int):
        raise RuntimeError("run manifest has no client PID")
    pid = client["pid"]
    interval = max(0.25, float(interval))
    samples = 0
    try:
        while _pid_alive(pid):
            started = time.monotonic()
            sample_window(run_dir, pid)
            samples += 1
            # Keep a steady cadence: if one sample is slow, take the next
            # immediately instead of widening the observation gap.
            remaining = interval - (time.monotonic() - started)
            if remaining > 0:
                time.sleep(remaining)
    except KeyboardInterrupt:
        pass
    print(f"visible-window sampler: {samples} observation(s) for pid {pid}")
    return 0


def write_report(run_dir: Path, report: dict[str, Any]) -> Path:
    """Persist the gate report so it outlives the pruned journals."""
    payload = dict(report)
    payload["persisted_utc"] = datetime.now(timezone.utc).isoformat(
        timespec="milliseconds").replace("+00:00", "Z")
    path = run_dir / "perf-goal-gate.json"
    temporary = path.with_suffix(path.suffix + ".tmp")
    temporary.write_text(json.dumps(payload, indent=2, sort_keys=True) + "\n",
                         encoding="utf-8")
    temporary.replace(path)
    return path


def _synthetic_rows(windows: int = 60) -> tuple[dict[str, Any], list[dict[str, Any]], list[dict[str, Any]], list[dict[str, Any]]]:
    start = datetime(2026, 1, 1, tzinfo=timezone.utc)
    executable = Path(sys.executable).resolve()
    manifest = {
        "run_id": "synthetic-payload-goal",
        "mode": "Payload - mimita-pipes 24 actors (1 client + 23 NPCs) server perf",
        "map": "mimita-pipes",
        "profile": "payload-24-actors",
        "launch_mode": "79",
        "build_id": "synthetic-build",
        "artifact_id": "synthetic-artifact",
        "source_generation": 1,
        "build_identity": {
            "build_id": "synthetic-build",
            "artifact_id": "synthetic-artifact",
            "executable": str(executable),
            "executable_sha256": _sha256_file(executable),
            "source_generation": 1,
            "game_generation": 1,
            "game_dll_sha256": "a" * 64,
        },
        "_visibility_path": "synthetic",
        "instances": [
            {"role": "client", "pid": 11,
             "args": ["mimita.exe", "--client", "--startup-command", "player_control ai"]},
            {"role": "server", "pid": 12,
             "args": ["mimita.exe", "--server", "--no-npcs", "--mode", "payload"]},
        ],
    }
    client: list[dict[str, Any]] = []
    server: list[dict[str, Any]] = []
    for window in range(windows):
        start_us = window * 1_000_000
        end_us = (window + 1) * 1_000_000
        seq = window * 240 + 1
        client.append({
            "event": "performance.fps",
            "wall_time": (start + timedelta(seconds=window + 1)).isoformat().replace("+00:00", "Z"),
            "fields": {"window_start_steady_us": start_us, "window_end_steady_us": end_us,
                       "first_frame_sequence": seq, "last_frame_sequence": seq + 239,
                       "sample_count": 240, "sample_overflow_count": 0,
                       "frame_samples_ms": [4.0] * 240, "max_frames": 0,
                       "focused": 1, "display_hz": 144, "measurement_class": "visual_144"},
        })
        first_tick = window * 60 + 1
        tick_samples = [{"tick": tick, "total_ms": 5.0}
                        for tick in range(first_tick, first_tick + 60)]
        server.append({"event": "performance.server-tick-window", "fields": {
            "window_start_steady_us": start_us, "window_end_steady_us": end_us,
            "tick_count": 60, "sample_count": 60, "first_tick": first_tick,
            "last_tick": first_tick + 59, "tick_samples": tick_samples,
            "mode": "payload", "npcs": 23, "players": 1,
            "npc_avg_ms": 2.0, "projectile_avg_ms": 0.4,
            "contact_weapon_avg_ms": 0.3, "snapshot_avg_ms": 0.5,
            "gamemode_avg_ms": 0.2, "players_avg_ms": 0.1, "total_avg_ms": 4.0,
        }, "wall_time": (start + timedelta(seconds=window + 1)).isoformat().replace("+00:00", "Z")})
        server.append({"event": "server.tick.rate", "fields": {
            "window_start_steady_us": start_us, "window_end_steady_us": end_us,
            "first_tick": first_tick, "last_tick": first_tick + 59,
            "ticks_produced": 60, "wall_seconds": 1.0, "hz": 60.0,
            "dropped_steps": 0, "simulation_time_drift_ms": 0.0,
        }, "wall_time": (start + timedelta(seconds=window + 1)).isoformat().replace("+00:00", "Z")})
    server.extend([
        {"event": event, "wall_time": (start + timedelta(seconds=5)).isoformat().replace("+00:00", "Z"),
         "fields": {"actor": 200001}}
        for event in ("npc.spawn.resolved", "npc.movement-metric",
                      "npc.pursuit-state", "npc.shot")
    ])
    visible = [
        {"observed_utc": (start + timedelta(seconds=second)).isoformat().replace("+00:00", "Z"),
         "pid": 11, "window_visible": True, "minimized": False, "window_title": "MiMITA",
         "host_cpu_percent": 12.0}
        for second in range(windows + 2)
    ]
    return manifest, client, server, visible


SYNTHETIC_SCENE = {
    "id": "payload-synthetic",
    "label": "synthetic payload 24 actors",
    "launch_mode": "79",
    "required_mode": ["payload"],
    "required_map": ["mimita-pipes"],
    "npcs": 23,
    "players": 1,
    "forbid_server_args": ["--npcs"],
    "require_client_ai": True,
    "required_events": ["npc.spawn.resolved", "npc.movement-metric",
                        "npc.pursuit-state", "npc.shot"],
}


def _self_test() -> int:
    manifest, client, server, visible = _synthetic_rows()
    scene = dict(SYNTHETIC_SCENE)
    # Exercise the same pure evaluator while the filesystem evidence path is
    # supplied as a temporary JSONL file by this self-test.
    import tempfile
    with tempfile.TemporaryDirectory() as temp:
        segment_dir = Path(temp) / "segments"
        segment_dir.mkdir()
        segment_path = segment_dir / "events.jsonl"
        (segment_dir / "events-0002.jsonl").write_text(
            '{"event":"performance.fps","seq":2}\n'
            '{"event":"unrelated.large.event","seq":99}\n', encoding="utf-8"
        )
        (segment_dir / "events-0001.jsonl").write_text(
            '{"event":"performance.fps","seq":1}\n', encoding="utf-8"
        )
        segment_path.write_text('{"event":"performance.fps","seq":3}\n',
                                encoding="utf-8")
        segment_rows, segment_errors = _read_events(segment_path, CLIENT_EVENTS)
        if (segment_errors or
                [row.get("seq") for row in segment_rows] != [1, 2, 3]):
            print(json.dumps({"rotated_journal_reader_errors": segment_errors,
                              "sequences": [row.get("seq") for row in segment_rows]},
                             indent=2))
            return 1

        def evaluate(man=manifest, cli=client, srv=server, vis=visible, sc=scene):
            return analyze(man, cli, srv, vis, sc)

        baseline = evaluate()
        if baseline["status"] != "PASS":
            print(json.dumps(baseline, indent=2))
            return 1
        mutations: list[tuple[str, Any]] = []

        mutated = json.loads(json.dumps(client))
        mutated[0]["fields"]["frame_samples_ms"][0] = 4.168
        mutations.append(("over-budget frame", evaluate(cli=mutated)))

        mutated = json.loads(json.dumps(client))
        mutated[2]["fields"]["sample_overflow_count"] = 1
        mutations.append(("frame overflow", evaluate(cli=mutated)))

        mutated = json.loads(json.dumps(server))
        mutated[0]["fields"]["tick_samples"][0]["total_ms"] = 16.668
        mutations.append(("late tick", evaluate(srv=mutated)))

        mutated = json.loads(json.dumps(server))
        mutated[1]["fields"]["dropped_steps"] = 1
        mutations.append(("dropped tick", evaluate(srv=mutated)))

        mutated = json.loads(json.dumps(server))
        mutated[1]["fields"]["hz"] = 59.8
        mutations.append(("low measured Hz", evaluate(srv=mutated)))

        mutated = json.loads(json.dumps(client))
        mutated[1]["fields"]["first_frame_sequence"] += 1
        mutations.append(("frame sequence gap", evaluate(cli=mutated)))

        mutated = json.loads(json.dumps(manifest))
        mutated["instances"][0]["args"].append("--test-headless")
        mutations.append(("headless launch", evaluate(man=mutated)))

        mutated = json.loads(json.dumps(visible))
        mutated[30]["minimized"] = True
        mutations.append(("window minimized in interval", evaluate(vis=mutated)))

        mutated = json.loads(json.dumps(visible))
        mutated = mutated[:30] + mutated[31:]
        mutations.append(("visible-window observation gap", evaluate(vis=mutated)))

        mutated = json.loads(json.dumps(client))
        mutated[10]["fields"]["focused"] = 0
        mutations.append(("client lost focus", evaluate(cli=mutated)))

        mutated = json.loads(json.dumps(client))
        mutated[10]["fields"]["max_frames"] = 240
        mutations.append(("client frame cap enabled", evaluate(cli=mutated)))

        mutated = json.loads(json.dumps(server))
        del mutated[1]["fields"]["simulation_time_drift_ms"]
        mutations.append(("missing simulation drift", evaluate(srv=mutated)))

        mutated = json.loads(json.dumps(server))
        mutated[0]["fields"]["tick_count"] -= 1
        mutations.append(("tick sample count mismatch", evaluate(srv=mutated)))

        mutated = json.loads(json.dumps(server))
        mutated = [row for row in mutated if row.get("event") != "npc.shot"]
        mutations.append(("no NPC combat", evaluate(srv=mutated)))

        mutated = json.loads(json.dumps(server))
        mutated = [row for index, row in enumerate(mutated)
                   if row.get("event") != "server.tick.rate" or index != 3]
        mutations.append(("server rate window gap", evaluate(srv=mutated)))

        mutated = json.loads(json.dumps(client))
        mutated = mutated[:30] + mutated[31:]
        mutations.append(("insufficient common coverage", evaluate(cli=mutated)))

        # Scene-config mutations: a wrong scene must never be a PASS.
        mutated = json.loads(json.dumps(manifest))
        mutated["mode"] = "juggernaut horde"
        mutated["launch_mode"] = "44"
        mutations.append(("wrong scene mode/map", evaluate(man=mutated)))

        mutations.append(("no scene config", evaluate(sc={})))

        mutations.append(("unknown scene id", evaluate(sc=dict(
            SYNTHETIC_SCENE, id="does-not-exist", required_mode=["nope"]))))

        mutated = json.loads(json.dumps(server))
        for row in mutated:
            fields = row.get("fields") or {}
            if row.get("event") == "performance.server-tick-window":
                fields["npcs"] = 5
        mutations.append(("wrong NPC roster", evaluate(srv=mutated)))

        mutated = json.loads(json.dumps(manifest))
        mutated["instances"][1]["args"] = ["mimita.exe", "--server", "--npcs", "5"]
        mutations.append(("forbidden roster override", evaluate(man=mutated)))

        mutated = json.loads(json.dumps(manifest))
        mutated["instances"][0]["args"] = ["mimita.exe", "--client"]
        mutations.append(("client AI inactive", evaluate(man=mutated)))

        mutated = json.loads(json.dumps(manifest))
        mutated["build_identity"]["executable_sha256"] = "b" * 64
        mutations.append(("stale executable identity", evaluate(man=mutated)))

        mutated = json.loads(json.dumps(client))
        for row in mutated:
            row["fields"].pop("display_hz", None)
        mutations.append(("display refresh unmeasured", evaluate(cli=mutated)))

        mutated = json.loads(json.dumps(visible))
        for index in (30, 31, 32):
            mutated[index]["host_cpu_percent"] = 97.0
        mutations.append(("host contention", evaluate(vis=mutated)))

        # Precedence: a measured miss is FAIL, but invalid evidence wins.
        measured = json.loads(json.dumps(client))
        measured[0]["fields"]["frame_samples_ms"][0] = 4.168
        measured_result = evaluate(cli=measured)
        if measured_result["status"] != "FAIL":
            print(json.dumps({"over_budget_should_fail": measured_result["status"]},
                             indent=2))
            return 1
        contaminated = json.loads(json.dumps(measured))
        contaminated[10]["fields"]["focused"] = 0
        contaminated_result = evaluate(cli=contaminated)
        if (contaminated_result["status"] != "INCONCLUSIVE"
                or "unfocused" not in contaminated_result["reasons"]):
            print(json.dumps({"invalid_evidence_should_win": contaminated_result["status"],
                              "reasons": contaminated_result["reasons"]}, indent=2))
            return 1
        spike = json.loads(json.dumps(visible))
        spike[30]["host_cpu_percent"] = 97.0
        spike[31]["host_cpu_percent"] = 97.0
        if evaluate(vis=spike)["status"] != "PASS":
            print(json.dumps({"two_hot_samples_should_not_invalidate": True}, indent=2))
            return 1

        mutated = json.loads(json.dumps(visible))
        mutated[30]["host_free_mem_mb"] = 300.0
        mutations.append(("host memory pressure", evaluate(vis=mutated)))

        # Window policy: a warmup hitch is outside acceptance; a hitch in the
        # measured steady-state tail must fail.
        warm_manifest, warm_client, warm_server, warm_visible = _synthetic_rows(70)
        warm_scene = dict(scene)
        warm_client = json.loads(json.dumps(warm_client))
        warm_client[1]["fields"]["frame_samples_ms"][0] = 5.0
        warm = analyze(warm_manifest, warm_client, warm_server, warm_visible, warm_scene)
        if warm["status"] != "PASS":
            print(json.dumps({"warmup_hitch_should_be_outside_window": warm["status"],
                              "reasons": warm["reasons"]}, indent=2))
            return 1
        late_client = json.loads(json.dumps(warm_client))
        late_client[1]["fields"]["frame_samples_ms"][0] = 4.0
        late_client[-2]["fields"]["frame_samples_ms"][0] = 5.0
        late = analyze(warm_manifest, late_client, warm_server, warm_visible, warm_scene)
        if late["status"] != "FAIL":
            print(json.dumps({"measured_tail_hitch_should_fail": late["status"],
                              "reasons": late["reasons"]}, indent=2))
            return 1

        failed = [(name, result["status"]) for name, result in mutations
                  if result["status"] == "PASS"]
        if failed:
            print(json.dumps({"mutations_that_still_passed": failed}, indent=2))
            return 1
        missing_reasons = [
            (name, result["status"])
            for name, result in mutations
            if result["status"] == "INCONCLUSIVE" and not result["reasons"]
        ]
        if missing_reasons:
            print(json.dumps({"inconclusive_without_reason": missing_reasons}, indent=2))
            return 1
    print(f"perf-goal-gate self-test: PASS ({len(mutations)} failure mutations rejected)")
    return 0


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("run", nargs="?", help="run id, run directory, or run.json")
    parser.add_argument("--scene", help="scene id from devscripts/performance-scenes.json")
    parser.add_argument("--json", action="store_true", help="print the complete machine-readable report")
    parser.add_argument("--write-report", action="store_true",
                        help="persist <run>/perf-goal-gate.json")
    parser.add_argument("--capture-window", action="store_true",
                        help="append a read-only visible-window observation for the run")
    parser.add_argument("--watch-visible", action="store_true",
                        help="sample the visible window once per --interval until the client exits")
    parser.add_argument("--interval", type=float, default=1.0,
                        help="seconds between --watch-visible observations (default 1.0)")
    parser.add_argument("--self-test", action="store_true",
                        help="run synthetic acceptance and mutation checks")
    args = parser.parse_args()
    if args.self_test:
        return _self_test()
    if not args.run:
        parser.error("run is required unless --self-test is used")
    run_dir = _find_run(args.run)
    if run_dir is None:
        print(f"No run.json found for {args.run}", file=sys.stderr)
        return 2
    try:
        manifest = json.loads((run_dir / "run.json").read_text(encoding="utf-8"))
    except (OSError, json.JSONDecodeError) as exc:
        print(f"Cannot read run manifest: {exc}", file=sys.stderr)
        return 2
    if args.capture_window:
        try:
            observation = capture_window(run_dir, manifest)
        except (OSError, RuntimeError) as exc:
            print(f"Window observation failed: {exc}", file=sys.stderr)
            return 2
        print(json.dumps(observation, indent=2))
        return 0 if observation["window_visible"] else 1
    if args.watch_visible:
        try:
            return watch_visible(run_dir, manifest, args.interval)
        except (OSError, RuntimeError) as exc:
            print(f"Visible-window sampler failed: {exc}", file=sys.stderr)
            return 2

    client_instance = _instance(manifest, "client")
    server_instance = _instance(manifest, "server")
    if not client_instance or not server_instance:
        print("Run manifest is missing a client or server instance", file=sys.stderr)
        return 2
    scene = scene_config(args.scene) if args.scene else None
    if scene is not None:
        scene["id"] = args.scene
    client_path = run_dir / "client-01" / "events.jsonl"
    server_path = run_dir / "server-01" / "events.jsonl"
    client_rows, client_read_errors = _read_events(client_path, CLIENT_EVENTS)
    server_rows, server_read_errors = _read_events(server_path, SERVER_EVENTS)
    visibility_path = run_dir / "visible-window-checks.jsonl"
    if visibility_path.is_file():
        visibility_rows, visibility_read_errors = _read_events(visibility_path)
    else:
        visibility_rows, visibility_read_errors = [], []
    if not args.scene:
        parser.error("--scene is required to evaluate a run")
    if scene is None:
        report = {
            "status": "INCONCLUSIVE",
            "rule": "R-PERF-GATE-01",
            "scene": {"id": args.scene},
            "numbers": {key: NUMBERS[key] for key in CANONICAL_NUMBERS},
            "numbers_source": NUMBERS_SOURCE,
            "failures": [],
            "incomplete": [f"scene {args.scene!r} is not in {SCENES_PATH}"],
            "reasons": ["scene_missing"],
        }
    else:
        report = analyze(manifest, client_rows, server_rows, visibility_rows, scene)
    read_errors = client_read_errors + server_read_errors + visibility_read_errors
    if read_errors:
        report.setdefault("incomplete", []).extend(read_errors)
        report.setdefault("reasons", []).append("read_error")
        if report["status"] != "FAIL":
            report["status"] = "INCONCLUSIVE"
    report_path = None
    if args.write_report:
        report_path = write_report(run_dir, report)
        report["report_path"] = str(report_path)
    if args.json:
        print(json.dumps(report, indent=2, sort_keys=True))
    else:
        print(f"Performance acceptance gate (R-PERF-GATE-01): {report['status']}")
        print(f"Scene: {report.get('scene', {}).get('id', args.scene)}")
        identity = report.get("identity") or {}
        print(f"Run {identity.get('run_id', manifest.get('run_id'))} | "
              f"EXE build {identity.get('build_id', manifest.get('build_id'))} | "
              f"EXE gen {identity.get('exe_source_generation')} | "
              f"game DLL {identity.get('game_generation')}")
        client = report.get("client") or {}
        server = report.get("server") or {}
        print(f"Common window: {(report.get('common_window') or {}).get('seconds', 0):.3f}s")
        print(f"Client: {client.get('sample_count')} frames, "
              f"max {client.get('max_frame_ms')} ms, "
              f"over budget {client.get('over_budget_count')} | "
              f"display {report.get('display_hz')} Hz | "
              f"visible_240={report.get('visible_240')}")
        print(f"Server: {server.get('tick_count')} ticks, "
              f"Hz {server.get('min_hz')}..{server.get('max_hz')}, "
              f"late {server.get('late_tick_count')}, "
              f"dropped {server.get('dropped_steps')}")
        host = report.get("host") or {}
        if host.get("cpu_max_percent") is not None:
            print(f"Host: cpu_max {host.get('cpu_max_percent')}%, "
                  f"free_mem_min {host.get('free_mem_min_mb')} MiB")
        work = server.get("tick_work") or {}
        if work.get("median_ms") is not None:
            print(f"Tick work: median {work.get('median_ms'):.3f} ms, "
                  f"p95 {work.get('p95_ms'):.3f} ms, over budget "
                  f"{work.get('over_budget_windows')}/{work.get('windows')} windows")
        slow = server.get("slow_actors") or []
        if slow:
            top = slow[0]
            print(f"Slowest actor: {top.get('actor')} total {top.get('total_ms'):.3f} ms "
                  f"(decision {top.get('decision_ms')}, navigator {top.get('navigator_ms')}, "
                  f"collision {top.get('collision_ms')}, physics {top.get('physics_ms')}, "
                  f"state {top.get('state')})")
        nav = server.get("nav_budget") or {}
        if nav.get("max_ms") is not None:
            print(f"Nav budget: max {nav.get('max_ms'):.3f} ms, "
                  f"deferred {nav.get('deferred')}, windows {nav.get('windows')}")
        world = server.get("world_phase_avg_ms") or {}
        if any(value is not None for value in world.values()):
            print("World phases: " + ", ".join(
                f"{key}={value:.3f}" for key, value in world.items()
                if value is not None))
        lod = server.get("lod") or {}
        if lod.get("hot") is not None:
            print(f"LOD: hot={lod.get('hot')} warm={lod.get('warm')} "
                  f"cold={lod.get('cold')} wakes={lod.get('wakes')}")
        slow_ticks = server.get("slow_ticks") or []
        if slow_ticks:
            top = slow_ticks[0]
            print(f"Slowest tick: {top.get('total_ms'):.3f} ms "
                  f"(tick {top.get('tick')}, npc {top.get('npc_ms')}, "
                  f"gamemode {top.get('gamemode_ms')}, "
                  f"players {top.get('players_ms')}, "
                  f"snapshot {top.get('snapshot_ms')})")
        if report.get("reasons"):
            print("Invalid-evidence reasons: " + ", ".join(report["reasons"]))
        for item in (report.get("failures") or []) + (report.get("incomplete") or []):
            print(f"- {item}")
        if report_path:
            print(f"Report: {report_path}")
    return {"PASS": 0, "FAIL": 1, "INCONCLUSIVE": 2}[report["status"]]


if __name__ == "__main__":
    raise SystemExit(main())
