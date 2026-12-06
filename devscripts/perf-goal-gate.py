"""Audit a pinned visible Horde run against the 60 s 240 FPS / 60 Hz goal.

This reads the run manifest and existing client/server event journals. It does
not start, stop, focus, or control the game. `--capture-window` uses read-only
Win32 window queries and appends a visibility observation beside the run log.
"""

from __future__ import annotations

import argparse
import ctypes
from ctypes import wintypes
from datetime import datetime, timedelta, timezone
import json
import math
from pathlib import Path
import sys
from typing import Any


ROOT = Path(__file__).resolve().parents[1]
LOGS = ROOT / "logs"
FRAME_BUDGET_MS = 4.167
TICK_BUDGET_MS = 16.667
MIN_SERVER_HZ = 59.9
MAX_SERVER_HZ = 60.1
GOAL_SECONDS = 60.0
MIN_FRAME_SAMPLES = 14_400
MAX_WINDOW_GAP_US = 25_000
MAX_VISIBLE_OBSERVATION_GAP_S = 1.5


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
    errors: list[str] = []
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
            errors.append(f"frame window {index}: raw frame samples/count missing")
            continue
        if count != len(samples) or overflow != 0:
            errors.append(f"frame window {index}: sample count mismatch or overflow")
        if not isinstance(first, int) or not isinstance(last, int) or last - first + 1 != count:
            errors.append(f"frame window {index}: frame sequence is incomplete")
        if previous_last is not None and isinstance(first, int) and first != previous_last + 1:
            errors.append(f"frame window {index}: sequence gap or duplicate")
        if isinstance(last, int):
            previous_last = last
        if row.get("max_frames") != 0:
            uncapped = False
        if row.get("focused") not in (1, True):
            focus_ok = False
        for offset, value in enumerate(samples):
            number = _number(value)
            if number is None or number <= 0:
                errors.append(f"frame window {index}: invalid frame duration at {offset}")
                continue
            all_samples.append({"sequence": (first + offset) if isinstance(first, int) else None,
                                "frame_ms": number})
    if not fps_rows:
        errors.append("no raw performance.fps windows cover the common interval")
    if not uncapped:
        errors.append("client was not uncapped (max_frames must be 0)")
    if not focus_ok:
        errors.append("one or more frame windows were unfocused")
    values = [item["frame_ms"] for item in all_samples]
    over = [item for item in all_samples if item["frame_ms"] > FRAME_BUDGET_MS]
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
        "frame_samples": all_samples,
        "focus_ok": focus_ok,
        "uncapped": uncapped,
        "display_hz": sorted({row.get("display_hz") for row in fps_rows
                               if _number(row.get("display_hz")) is not None}),
        "measurement_classes": sorted({str(row.get("measurement_class", ""))
                                        for row in fps_rows}),
        "continuous": _continuous([_window_bounds(row) for row in fps_rows
                                   if _window_bounds(row)]),
    }, errors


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
    errors: list[str] = []
    tick_samples: list[dict[str, Any]] = []
    previous_tick: int | None = None
    for index, row in enumerate(tick_rows):
        samples = row.get("tick_samples")
        count = row.get("sample_count")
        first = row.get("first_tick")
        last = row.get("last_tick")
        if not isinstance(samples, list) or not isinstance(count, int):
            errors.append(f"tick window {index}: raw tick samples/count missing")
            continue
        if count != len(samples) or row.get("tick_count") != count:
            errors.append(f"tick window {index}: tick sample count mismatch/truncation")
        if not isinstance(first, int) or not isinstance(last, int) or last - first + 1 != count:
            errors.append(f"tick window {index}: tick sequence is incomplete")
        if previous_tick is not None and isinstance(first, int) and first != previous_tick + 1:
            errors.append(f"tick window {index}: sequence gap or duplicate")
        for offset, sample in enumerate(samples):
            if not isinstance(sample, dict):
                errors.append(f"tick window {index}: malformed tick sample")
                continue
            tick = sample.get("tick")
            duration = _number(sample.get("total_ms"))
            if not isinstance(tick, int) or duration is None or duration <= 0:
                errors.append(f"tick window {index}: invalid tick id/duration")
                continue
            expected = first + offset if isinstance(first, int) else None
            if expected is not None and tick != expected:
                errors.append(f"tick window {index}: tick order mismatch")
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
            errors.append(f"rate window {index}: measured rate/tick identity missing")
            continue
        if last - first + 1 != produced:
            errors.append(f"rate window {index}: tick count does not match sequence")
        if not (MIN_SERVER_HZ <= hz <= MAX_SERVER_HZ):
            errors.append(f"rate window {index}: {hz:.6f} Hz is outside 59.9-60.1")
        rate_values.append(hz)
        drops = row.get("dropped_steps")
        if not isinstance(drops, int):
            errors.append(f"rate window {index}: dropped-step count missing")
        else:
            dropped_steps += drops
        drift = _number(row.get("simulation_time_drift_ms"))
        if drift is None:
            errors.append(f"rate window {index}: simulation-time drift missing")
        else:
            drift_values.append(drift)
    if not tick_rows:
        errors.append("no raw server tick windows cover the common interval")
    if not rate_rows:
        errors.append("no measured server.tick.rate windows cover the common interval")
    rate_windows = [_window_bounds(row) for row in rate_rows]
    valid_rate_windows = [bounds for bounds in rate_windows if bounds]
    rate_continuous = _continuous(valid_rate_windows)
    if not rate_continuous:
        errors.append("server rate windows have a gap")
    if len(rate_rows) < math.ceil((common_end - common_start) / 1_000_000):
        errors.append("server rate-window count is below one measured rate per common second")
    late = [sample for sample in tick_samples if sample["total_ms"] > TICK_BUDGET_MS]
    if late:
        errors.append(f"{len(late)} fixed ticks exceeded {TICK_BUDGET_MS:.3f} ms")
    if dropped_steps:
        errors.append(f"server dropped {dropped_steps} fixed simulation steps")
    return {
        "tick_windows": len(tick_rows),
        "rate_windows": len(rate_rows),
        "rate_continuous": rate_continuous,
        "tick_count": len(tick_samples),
        "min_tick_ms": min((x["total_ms"] for x in tick_samples), default=None),
        "max_tick_ms": max((x["total_ms"] for x in tick_samples), default=None),
        "late_tick_count": len(late),
        "late_ticks": late,
        "tick_samples": tick_samples,
        "min_hz": min(rate_values) if rate_values else None,
        "max_hz": max(rate_values) if rate_values else None,
        "dropped_steps": dropped_steps,
        "net_simulation_time_drift_ms": sum(drift_values) if drift_values else None,
        "max_abs_window_drift_ms": max((abs(x) for x in drift_values), default=None),
        "continuous": _continuous([_window_bounds(row) for row in tick_rows
                                   if _window_bounds(row)]),
        "horde_mode_windows": sum(
            1 for row in tick_rows
            if str(row.get("mode", "")).lower() in {"jugger_horde", "juggernaut horde"}
            and isinstance(row.get("npcs"), int) and row["npcs"] > 0
            and isinstance(row.get("players"), int) and row["players"] > 0
        ),
        "min_npcs": min((row["npcs"] for row in tick_rows
                         if isinstance(row.get("npcs"), int)), default=None),
        "max_npcs": max((row["npcs"] for row in tick_rows
                         if isinstance(row.get("npcs"), int)), default=None),
    }, errors


def analyze(
    manifest: dict[str, Any],
    client_rows: list[dict[str, Any]],
    server_rows: list[dict[str, Any]],
    visibility_rows: list[dict[str, Any]],
) -> dict[str, Any]:
    failures: list[str] = []
    incomplete: list[str] = []
    client_instance = _instance(manifest, "client") or {}
    server_instance = _instance(manifest, "server") or {}
    mode = str(manifest.get("mode", client_instance.get("mode", ""))).lower()
    if "juggernaut" not in mode and "jugger_horde" not in mode:
        failures.append(f"run mode is not Juggernaut Horde: {mode or 'missing'}")
    if not client_instance or not server_instance:
        incomplete.append("run manifest must pin one client and one authoritative server")

    args = [str(x).lower() for row in manifest.get("instances", [])
            if isinstance(row, dict) for x in row.get("args", [])]
    if any("headless" in arg for arg in args):
        failures.append("run launch arguments include a headless flag")
    if not args:
        incomplete.append("run manifest launch arguments are missing")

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
    if common_seconds < GOAL_SECONDS:
        incomplete.append(f"common client/server coverage is only {common_seconds:.3f} s")

    frames, frame_errors = _frame_evidence(client_window_rows, common_start, common_end)
    server, server_errors = _server_evidence(server_window_rows, common_start, common_end)
    failures.extend(frame_errors)
    failures.extend(server_errors)
    if not frames["continuous"]:
        failures.append("client frame windows have a gap")
    if not server["continuous"]:
        failures.append("server tick windows have a gap")
    if frames["sample_count"] < max(MIN_FRAME_SAMPLES, math.ceil(240 * common_seconds)):
        incomplete.append(
            f"frame sample count {frames['sample_count']} is below the required count"
        )
    if frames["over_budget_count"]:
        failures.append(
            f"{frames['over_budget_count']} frames exceeded {FRAME_BUDGET_MS:.3f} ms"
        )
    if server["tick_count"] < math.ceil(60 * common_seconds):
        incomplete.append("raw fixed-tick sample count is below 60 ticks per common second")

    gameplay = {
        "npc_spawn_events": sum(1 for row in server_window_rows if row.get("event") == "npc.spawn.resolved"),
        "npc_movement_events": sum(1 for row in server_window_rows if row.get("event") == "npc.movement-metric"),
        "npc_pursuit_events": sum(1 for row in server_window_rows if row.get("event") == "npc.pursuit-state"),
        "npc_fight_events": sum(1 for row in server_window_rows if row.get("event") == "npc.shot"),
        "horde_actor_windows": server["horde_mode_windows"],
        "min_npcs_in_tick_windows": server["min_npcs"],
        "max_npcs_in_tick_windows": server["max_npcs"],
    }
    for key, label in (("npc_spawn_events", "NPC spawn"),
                       ("npc_movement_events", "NPC movement"),
                       ("npc_pursuit_events", "NPC pursuit"),
                       ("npc_fight_events", "NPC combat")):
        if gameplay[key] <= 0:
            failures.append(f"no {label} event was observed")
    if gameplay["horde_actor_windows"] != server["tick_windows"]:
        failures.append("one or more common tick windows did not show active Horde actors and a player")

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

    if failures:
        status = "FAIL"
    elif incomplete:
        status = "INCONCLUSIVE"
    else:
        status = "PASS"
    build = manifest.get("build_identity") or {}
    return {
        "status": status,
        "identity": {
            "run_id": manifest.get("run_id", ""),
            "build_id": manifest.get("build_id", ""),
            "source_generation": manifest.get("source_generation", ""),
            "game_generation": build.get("game_generation", manifest.get("game_generation", "")),
            "game_dll_sha256": build.get("game_dll_sha256", ""),
            "mode": manifest.get("mode", ""),
            "map": manifest.get("map", ""),
            "profile": manifest.get("profile", ""),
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
                          "seconds": common_seconds},
        "client": frames,
        "server": server,
        "gameplay": gameplay,
        "visible_window_observations": visible_rows,
        "visible_interval_utc": {
            "start": visible_start.isoformat().replace("+00:00", "Z") if visible_start else None,
            "end": visible_end.isoformat().replace("+00:00", "Z") if visible_end else None,
        },
        "failures": failures,
        "incomplete": incomplete,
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


def capture_window(run_dir: Path, manifest: dict[str, Any]) -> dict[str, Any]:
    client = _instance(manifest, "client")
    if not client or not isinstance(client.get("pid"), int):
        raise RuntimeError("run manifest has no client PID")
    pid = client["pid"]
    windows = _visible_windows(pid)
    visible = [w for w in windows if w["window_visible"] and not w["minimized"] and w["window_title"]]
    observation = {
        "observed_utc": datetime.now(timezone.utc).isoformat(timespec="milliseconds").replace("+00:00", "Z"),
        "pid": pid,
        "window_visible": bool(visible),
        "minimized": bool(windows) and all(w["minimized"] for w in windows),
        "window_title": visible[0]["window_title"] if visible else "",
        "windows": windows,
    }
    path = run_dir / "visible-window-checks.jsonl"
    with path.open("a", encoding="utf-8") as handle:
        handle.write(json.dumps(observation, separators=(",", ":")) + "\n")
    return observation | {"evidence_path": str(path)}


def _synthetic_rows() -> tuple[dict[str, Any], list[dict[str, Any]], list[dict[str, Any]], list[dict[str, Any]]]:
    start = datetime(2026, 1, 1, tzinfo=timezone.utc)
    manifest = {
        "run_id": "synthetic-horde-goal",
        "mode": "juggernaut horde",
        "map": "synthetic-map",
        "profile": "networking-validation",
        "build_id": "synthetic-build",
        "source_generation": 1,
        "build_identity": {"game_generation": 1, "game_dll_sha256": "a" * 64},
        "_visibility_path": "synthetic",
        "instances": [
            {"role": "client", "pid": 11, "args": ["mimita.exe", "--client"]},
            {"role": "server", "pid": 12, "args": ["mimita.exe", "--server"]},
        ],
    }
    client: list[dict[str, Any]] = []
    server: list[dict[str, Any]] = []
    for window in range(61):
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
            "mode": "jugger_horde", "npcs": 99, "players": 1,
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
         "pid": 11, "window_visible": True, "minimized": False, "window_title": "MiMITA"}
        for second in range(62)
    ]
    return manifest, client, server, visible


def _self_test() -> int:
    manifest, client, server, visible = _synthetic_rows()
    manifest["_visibility_path"] = "synthetic"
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
        visible_path = Path(temp) / "visible.jsonl"
        visible_path.write_text("\n".join(json.dumps(row) for row in visible), encoding="utf-8")
        manifest["_visibility_path"] = str(visible_path)
        baseline = analyze(manifest, client, server, visible)
        if baseline["status"] != "PASS":
            print(json.dumps(baseline, indent=2))
            return 1
        mutations: list[tuple[str, Any]] = []

        mutated = json.loads(json.dumps(client))
        mutated[0]["fields"]["frame_samples_ms"][0] = 4.168
        mutations.append(("over-budget frame", analyze(manifest, mutated, server, visible)))

        mutated = json.loads(json.dumps(client))
        mutated[2]["fields"]["sample_overflow_count"] = 1
        mutations.append(("frame overflow", analyze(manifest, mutated, server, visible)))

        mutated = json.loads(json.dumps(server))
        mutated[0]["fields"]["tick_samples"][0]["total_ms"] = 16.668
        mutations.append(("late tick", analyze(manifest, client, mutated, visible)))

        mutated = json.loads(json.dumps(server))
        mutated[1]["fields"]["dropped_steps"] = 1
        mutations.append(("dropped tick", analyze(manifest, client, mutated, visible)))

        mutated = json.loads(json.dumps(server))
        mutated[1]["fields"]["hz"] = 59.8
        mutations.append(("low measured Hz", analyze(manifest, client, mutated, visible)))

        mutated = json.loads(json.dumps(client))
        mutated[1]["fields"]["first_frame_sequence"] += 1
        mutations.append(("frame sequence gap", analyze(manifest, mutated, server, visible)))

        mutated = json.loads(json.dumps(manifest))
        mutated["instances"][0]["args"].append("--test-headless")
        mutations.append(("headless launch", analyze(mutated, client, server, visible)))

        mutated = json.loads(json.dumps(visible))
        mutated[30]["minimized"] = True
        visible_path.write_text("\n".join(json.dumps(row) for row in mutated), encoding="utf-8")
        mutations.append(("window minimized in interval", analyze(manifest, client, server, mutated)))

        mutated = json.loads(json.dumps(visible))
        mutated = mutated[:30] + mutated[31:]
        mutations.append(("visible-window observation gap", analyze(manifest, client, server, mutated)))

        mutated = json.loads(json.dumps(client))
        mutated[10]["fields"]["focused"] = 0
        mutations.append(("client lost focus", analyze(manifest, mutated, server, visible)))

        mutated = json.loads(json.dumps(client))
        mutated[10]["fields"]["max_frames"] = 240
        mutations.append(("client frame cap enabled", analyze(manifest, mutated, server, visible)))

        mutated = json.loads(json.dumps(server))
        del mutated[1]["fields"]["simulation_time_drift_ms"]
        mutations.append(("missing simulation drift", analyze(manifest, client, mutated, visible)))

        mutated = json.loads(json.dumps(server))
        mutated[0]["fields"]["tick_count"] -= 1
        mutations.append(("tick sample count mismatch", analyze(manifest, client, mutated, visible)))

        mutated = json.loads(json.dumps(server))
        mutated = [row for row in mutated if row.get("event") != "npc.shot"]
        mutations.append(("no NPC combat", analyze(manifest, client, mutated, visible)))

        mutated = json.loads(json.dumps(server))
        mutated = [row for index, row in enumerate(mutated)
                   if row.get("event") != "server.tick.rate" or index != 3]
        mutations.append(("server rate window gap", analyze(manifest, client, mutated, visible)))

        mutated = json.loads(json.dumps(client))
        mutated = mutated[:30] + mutated[31:]
        mutations.append(("insufficient common coverage", analyze(manifest, mutated, server, visible)))

        failed = [(name, result["status"]) for name, result in mutations
                  if result["status"] == "PASS"]
        if failed:
            print(json.dumps({"mutations_that_still_passed": failed}, indent=2))
            return 1
    print(f"perf-goal-gate self-test: PASS ({len(mutations)} failure mutations rejected)")
    return 0


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("run", nargs="?", help="run id, run directory, or run.json")
    parser.add_argument("--json", action="store_true", help="print the complete machine-readable report")
    parser.add_argument("--capture-window", action="store_true",
                        help="append a read-only visible-window observation for the run")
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

    client_instance = _instance(manifest, "client")
    server_instance = _instance(manifest, "server")
    if not client_instance or not server_instance:
        print("Run manifest is missing a client or server instance", file=sys.stderr)
        return 2
    client_path = run_dir / "client-01" / "events.jsonl"
    server_path = run_dir / "server-01" / "events.jsonl"
    client_rows, client_read_errors = _read_events(client_path, CLIENT_EVENTS)
    server_rows, server_read_errors = _read_events(server_path, SERVER_EVENTS)
    visibility_path = run_dir / "visible-window-checks.jsonl"
    if visibility_path.is_file():
        visibility_rows, visibility_read_errors = _read_events(visibility_path)
    else:
        visibility_rows, visibility_read_errors = [], []
    report = analyze(manifest, client_rows, server_rows, visibility_rows)
    read_errors = client_read_errors + server_read_errors + visibility_read_errors
    if read_errors:
        report["failures"].extend(read_errors)
        report["status"] = "FAIL"
    if args.json:
        print(json.dumps(report, indent=2, sort_keys=True))
    else:
        print(f"Horde performance gate: {report['status']}")
        print(f"Run {manifest.get('run_id')} | build {manifest.get('build_id')} | "
              f"generation {(manifest.get('build_identity') or {}).get('game_generation', '')}")
        print(f"Common window: {report['common_window']['seconds']:.3f}s")
        print(f"Client: {report['client']['sample_count']} frames, "
              f"max {report['client']['max_frame_ms']} ms, "
              f"over budget {report['client']['over_budget_count']}")
        print(f"Server: {report['server']['tick_count']} ticks, "
              f"Hz {report['server']['min_hz']}..{report['server']['max_hz']}, "
              f"late {report['server']['late_tick_count']}, "
              f"dropped {report['server']['dropped_steps']}")
        for item in report["failures"] + report["incomplete"]:
            print(f"- {item}")
    return {"PASS": 0, "FAIL": 1, "INCONCLUSIVE": 2}[report["status"]]


if __name__ == "__main__":
    raise SystemExit(main())
