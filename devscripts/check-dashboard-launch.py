#!/usr/bin/env python3
"""Post-GUI-test dashboard launch check.

Runs the same ``build-or-launch`` control action as the dashboard's
"Launch latest stable MiMITA.exe" button, then verifies the complete launch
evidence chain:

- one terminal launch report with ``complete/succeeded``;
- every required launch stage present and successful;
- a live run manifest whose server and client are online with one build ID;
- an authenticated daemon status RPC (the control path that failed in the
  original incident);
- live server/client PIDs and fresh server/client journals and manifest;
- fresh client journal ``network.client.snapshot.applied`` events for the
  launch;
- a visible top-level MiMITA game window owned by the client process.

The check fails closed: a missing sample, a stale row, an RPC timeout, or a
mismatched build identity is a failure with the exact stage/code and paths.

Usage:
  python devscripts/check-dashboard-launch.py            # launch + verify
  python devscripts/check-dashboard-launch.py --check-only
  python devscripts/check-dashboard-launch.py --force    # replace live clients

Contract: docs/regressions/dev-loop/dashboard-control-rpc-REG-2026-12-06.md
Spec: docs/specs/dev-loop/launch-feedback.md#gui-launch-regression-check

Rules: R-DEVLOOP-BUILD-VERIFY-01, R-LAUNCH-GENERATION-EVIDENCE-01.
"""

from __future__ import annotations

import argparse
import ctypes
import datetime
import json
import os
import socket
import subprocess
import sys
import time
import uuid
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
if str(ROOT) not in sys.path:
    sys.path.insert(0, str(ROOT))

from devscripts.dev_loop import hotswap, launch_report  # noqa: E402
from devscripts.dev_loop.process import hidden_subprocess_kwargs  # noqa: E402

STATE_PATH = ROOT / ".dev" / "state.json"
LOGS_ROOT = ROOT / "logs"
ACCEPTED_BASELINE_PATH = ROOT / "config" / "reference" / "rocketgpu-accepted-baseline.json"
CURRENT_GAME_PATH = ROOT / "build" / "game" / "current.json"
DEV_LOOP_SCRIPT = ROOT / "devscripts" / "dev-loop.py"

SUCCESS_RESULTS = {
    "succeeded", "ready", "started", "accepted", "selected", "resolved",
    "passed", "matched", "reused", "completed",
}
REQUIRED_STAGES = (
    "request_accepted",
    "artifact_selection",
    "artifact_validation",
    "launch_configuration",
    "firewall_preflight",
    "stable_launch_stage",
    "client_logger_readiness",
    "client_connection",
    "build_identity_match",
    "complete",
)
# A retained healthy server is reported as one server_reuse stage instead of
# the server start/readiness stages. A fresh client may likewise be reused.
SERVER_START_STAGES = (
    "server_process_start",
    "server_logger_readiness",
    "server_gameplay_readiness",
)
CLIENT_START_STAGES = ("client_process_start",)


def utc_now() -> str:
    return datetime.datetime.now(datetime.timezone.utc).isoformat(
        timespec="milliseconds").replace("+00:00", "Z")


def read_json(path: Path) -> dict:
    try:
        value = json.loads(path.read_text(encoding="utf-8"))
        return value if isinstance(value, dict) else {}
    except (OSError, json.JSONDecodeError):
        return {}


def newest_report_id() -> str:
    rows = launch_report.list_reports(ROOT)
    return str(rows[0].get("launch_id") or "") if rows else ""


def parse_utc(value: object) -> datetime.datetime | None:
    text = str(value or "").strip()
    if not text:
        return None
    try:
        parsed = datetime.datetime.fromisoformat(text.replace("Z", "+00:00"))
    except ValueError:
        return None
    if parsed.tzinfo is None:
        parsed = parsed.replace(tzinfo=datetime.timezone.utc)
    return parsed.astimezone(datetime.timezone.utc)


def pid_alive(pid: int) -> bool:
    if pid <= 0:
        return False
    if os.name == "nt":
        from ctypes import wintypes
        kernel32 = ctypes.WinDLL("kernel32", use_last_error=True)
        kernel32.OpenProcess.argtypes = [wintypes.DWORD, wintypes.BOOL, wintypes.DWORD]
        kernel32.OpenProcess.restype = wintypes.HANDLE
        kernel32.GetExitCodeProcess.argtypes = [wintypes.HANDLE,
                                               ctypes.POINTER(wintypes.DWORD)]
        kernel32.GetExitCodeProcess.restype = wintypes.BOOL
        kernel32.CloseHandle.argtypes = [wintypes.HANDLE]
        kernel32.CloseHandle.restype = wintypes.BOOL
        handle = kernel32.OpenProcess(0x1000, False, int(pid))
        if not handle:
            return False
        try:
            code = wintypes.DWORD()
            if not kernel32.GetExitCodeProcess(handle, ctypes.byref(code)):
                return False
            return code.value == 259  # STILL_ACTIVE
        finally:
            kernel32.CloseHandle(handle)
    try:
        os.kill(pid, 0)
    except ProcessLookupError:
        return False
    except PermissionError:
        return True
    except OSError:
        return False
    return True


def probe_daemon_status(state: dict, timeout: float) -> tuple[dict | None, str]:
    """Authenticated status RPC, the control path that failed in the incident."""
    port = int(state.get("control_port") or 0)
    token = str(state.get("control_token") or "")
    if not port or not token:
        return None, "no control endpoint/token in .dev/state.json"
    try:
        with socket.create_connection(("127.0.0.1", port), timeout=timeout) as conn:
            conn.settimeout(timeout)
            payload = {"token": token, "action": "status",
                       "request_id": f"dashboard-check-health-{uuid.uuid4().hex[:8]}"}
            conn.sendall((json.dumps(payload) + "\n").encode("utf-8"))
            response = json.loads(conn.recv(65536).decode("utf-8"))
    except socket.timeout:
        return None, f"status RPC timed out after {timeout:.1f}s"
    except (OSError, ValueError, json.JSONDecodeError) as error:
        return None, f"status RPC failed: {type(error).__name__}: {error}"
    if not isinstance(response, dict) or not response.get("accepted"):
        return None, "status RPC rejected the token/request"
    status = response.get("state")
    if not isinstance(status, dict):
        return None, "status RPC returned no state"
    return status, ""


def last_event_wall_time(path: Path) -> datetime.datetime | None:
    """Read only the tail of an events journal and parse its last row."""
    if not path.is_file():
        return None
    try:
        with path.open("rb") as handle:
            handle.seek(0, os.SEEK_END)
            size = handle.tell()
            handle.seek(max(0, size - 65536))
            tail = handle.read().decode("utf-8", errors="replace")
    except OSError:
        return None
    for line in reversed(tail.splitlines()):
        line = line.strip()
        if not line:
            continue
        try:
            row = json.loads(line)
        except json.JSONDecodeError:
            continue
        if isinstance(row, dict):
            return parse_utc(row.get("wall_time"))
    return None


def control_request(action: str, timeout: float = 15.0) -> dict:
    state = read_json(STATE_PATH)
    port = int(state.get("control_port") or 0)
    token = str(state.get("control_token") or "")
    if not port or not token:
        raise RuntimeError("dev-loop control endpoint is unavailable in .dev/state.json")
    request_id = f"dashboard-check-{uuid.uuid4().hex[:10]}"
    payload = {
        "token": token,
        "action": action,
        "request_id": request_id,
        "requested_by": "dashboard-launch-check",
        "dashboard_press_epoch": time.time(),
        "received_epoch": time.time(),
    }
    with socket.create_connection(("127.0.0.1", port), timeout=timeout) as conn:
        conn.settimeout(timeout)
        conn.sendall((json.dumps(payload) + "\n").encode("utf-8"))
        raw = conn.recv(65536)
    response = json.loads(raw.decode("utf-8"))
    response["_request_id"] = request_id
    return response


def wait_for_report(previous_id: str, timeout: float) -> dict:
    deadline = time.monotonic() + timeout
    last = {}
    while time.monotonic() < deadline:
        rows = launch_report.list_reports(ROOT)
        if rows:
            candidate = rows[0]
            last = candidate
            if (str(candidate.get("launch_id") or "") != previous_id
                    and candidate.get("result") in ("succeeded", "failed")):
                return candidate
        time.sleep(1.0)
    return last


def run_manifest_for(report: dict, stages: list[dict]) -> tuple[Path, dict]:
    run_id = ""
    for row in reversed(stages):
        run_id = str(row.get("run_id") or run_id)
    if not run_id:
        state = read_json(STATE_PATH)
        run_id = str(state.get("run_id") or "")
    if not run_id:
        return Path(), {}
    candidates = sorted(
        LOGS_ROOT.glob(f"*/{run_id}/run.json"),
        key=lambda path: path.stat().st_mtime, reverse=True)
    if not candidates:
        return Path(), {}
    path = candidates[0]
    return path, read_json(path)


def snapshot_evidence(client_journal: str, launch_id: str,
                      max_bytes: int = 128 * 1024 * 1024) -> dict:
    """Find network.client.snapshot.applied rows for this launch."""
    evidence = {"path": client_journal, "matched": 0, "scanned_bytes": 0,
                "error": ""}
    if not client_journal:
        evidence["error"] = "client journal path missing"
        return evidence
    directory = Path(client_journal).parent
    files = sorted(directory.glob("events*.jsonl"))
    if not files:
        evidence["error"] = "client journal file missing"
        return evidence
    needle = "network.client.snapshot.applied"
    for path in files:
        try:
            with path.open("rb") as handle:
                for raw in handle:
                    evidence["scanned_bytes"] += len(raw)
                    if evidence["scanned_bytes"] > max_bytes:
                        evidence["error"] = "byte cap reached before a matching event"
                        return evidence
                    if needle.encode() not in raw:
                        continue
                    try:
                        row = json.loads(raw.decode("utf-8", errors="replace"))
                    except json.JSONDecodeError:
                        continue
                    if row.get("event") != needle:
                        continue
                    row_launch = str(row.get("launch_id") or
                                     (row.get("fields") or {}).get("launch_id") or "")
                    if launch_id and row_launch and row_launch != launch_id:
                        continue
                    evidence["matched"] += 1
                    evidence["first_wall_time"] = row.get("wall_time", "")
        except OSError as error:
            evidence["error"] = f"{type(error).__name__}: {error}"
            return evidence
    return evidence


def is_rocket_league_launch(report: dict, stages: list[dict], manifest: dict) -> bool:
    """Normal Rocket League launches must select RocketGPU without env vars."""
    texts: list[str] = []
    for row in stages:
        for key in ("mode_name", "map", "profile"):
            value = row.get(key)
            if value:
                texts.append(str(value))
    instances = manifest.get("instances") if isinstance(manifest, dict) else None
    for row in instances or []:
        if not isinstance(row, dict):
            continue
        for key in ("mode", "map", "profile"):
            value = row.get(key)
            if value:
                texts.append(str(value))
    for key in ("mode_name", "map", "profile"):
        value = report.get(key)
        if value:
            texts.append(str(value))
    joined = " ".join(texts).lower()
    return "rocket league" in joined or (
        "rl_arena" in joined and "vehicle_freeplay" in joined)


def journal_event_rows(journal_path: str, event_names: set[str], *,
                       max_bytes_per_file: int = 32 * 1024 * 1024,
                       max_files: int = 6) -> list[dict]:
    """Return matching recent journal rows, newest segments first."""
    if not journal_path:
        return []
    directory = Path(journal_path).parent
    files = sorted(directory.glob("events*.jsonl"),
                   key=lambda path: path.stat().st_mtime, reverse=True)
    needles = [name.encode("utf-8") for name in sorted(event_names)]
    rows: list[dict] = []
    for path in files[:max_files]:
        try:
            size = path.stat().st_size
            start = max(0, size - max_bytes_per_file)
            with path.open("rb") as handle:
                handle.seek(start)
                data = handle.read()
        except OSError:
            continue
        if start > 0:
            newline = data.find(b"\n")
            if newline >= 0:
                data = data[newline + 1:]
        for raw in data.splitlines():
            if not any(needle in raw for needle in needles):
                continue
            try:
                row = json.loads(raw.decode("utf-8", errors="replace"))
            except json.JSONDecodeError:
                continue
            if isinstance(row, dict) and row.get("event") in event_names:
                rows.append(row)
    return rows


def _event_order_key(row: dict) -> tuple[datetime.datetime, float]:
    when = parse_utc(row.get("wall_time")) or datetime.datetime.min.replace(
        tzinfo=datetime.timezone.utc)
    try:
        t = float(row.get("t") or 0.0)
    except (TypeError, ValueError):
        t = 0.0
    return when, t


def latest_event(rows: list[dict], event_name: str) -> dict | None:
    matches = [row for row in rows if row.get("event") == event_name]
    if not matches:
        return None
    return max(matches, key=_event_order_key)


def normalize_repo_path(value: object) -> str:
    text = str(value or "").replace("\\", "/").strip()
    marker = "/build/game/generation-"
    lowered = text.lower()
    if marker in lowered:
        text = text[lowered.index(marker) + 1:]
    return text.lower()


def client_loaded_generation(rows: list[dict]) -> tuple[str, int]:
    row = latest_event(rows, "game.host.probe.started")
    if not row:
        return "", 0
    fields = row.get("fields") or {}
    dll = str(fields.get("dll") or "")
    generation = 0
    marker = "generation-"
    if marker in dll:
        tail = dll.split(marker, 1)[1]
        digits = ""
        for ch in tail:
            if ch.isdigit():
                digits += ch
            else:
                break
        if digits:
            generation = int(digits)
    return dll, generation


def run_normal_launch_gameplay_probe(client_journal: str, timeout: float = 60.0) -> dict:
    """Run the isolated regression probe in the normally launched client."""
    evidence = {"command": "rl_regression_probe", "returncode": None,
                "command_output": "", "probe": None, "error": ""}
    if not client_journal:
        evidence["error"] = "client journal missing"
        return evidence
    try:
        completed = subprocess.run(
            [sys.executable, str(DEV_LOOP_SCRIPT), "--command",
             "rl_regression_probe", "--command-timeout", str(timeout)],
            cwd=ROOT, capture_output=True, text=True, timeout=timeout + 20,
            **hidden_subprocess_kwargs())
        evidence["returncode"] = completed.returncode
        evidence["command_output"] = (
            (completed.stdout or "") + (completed.stderr or ""))[-4000:]
    except (OSError, subprocess.TimeoutExpired) as error:
        evidence["error"] = f"{type(error).__name__}: {error}"
        return evidence
    rows = journal_event_rows(
        client_journal,
        {"vehicle.physics.backend.regression_probe"},
        max_bytes_per_file=64 * 1024 * 1024)
    probe = latest_event(rows, "vehicle.physics.backend.regression_probe")
    if not probe:
        evidence["error"] = "no vehicle.physics.backend.regression_probe event"
        return evidence
    evidence["probe"] = probe.get("fields") or {}
    return evidence


def gather_rocketgpu_launch_evidence(report: dict, stages: list[dict],
                                     manifest: dict, *,
                                     run_probe: bool = True) -> tuple[dict, dict]:
    """Collect backend/identity/fix evidence for a normal dev-loop launch."""
    baseline = read_json(ACCEPTED_BASELINE_PATH)
    current = read_json(CURRENT_GAME_PATH)
    selected = hotswap.resolve_launch_generation(ROOT, current)
    instances = manifest.get("instances") or []
    client = next((row for row in instances if row.get("role") == "client"), {})
    server = next((row for row in instances if row.get("role") == "server"), {})
    client_journal = str(client.get("journal_path") or "")
    server_journal = str(server.get("journal_path") or "")
    client_names = {
        "game.host.probe.started",
        "vehicle.physics.backend.selected",
        "vehicle.physics.backend.failed",
        "vehicle.physics.backend.init_failed",
        "vehicle.physics.backend.ownership_conflict",
        "vehicle.physics.backend.regression_probe",
        "vehicle.prediction.disabled",
        "arena.ball.state",
        "arena.ball.soft_correct",
        "vehicle.pose.server_error",
        "vehicle.pose.server_divergence",
    }
    server_names = {
        "game.hotness.summary",
        "vehicle.physics.backend.selected",
        "vehicle.physics.backend.failed",
        "vehicle.physics.backend.init_failed",
        "vehicle.physics.backend.ownership_conflict",
    }
    client_rows = journal_event_rows(client_journal, client_names,
                                     max_bytes_per_file=64 * 1024 * 1024)
    server_rows = journal_event_rows(server_journal, server_names)
    client_selected = latest_event(client_rows,
                                   "vehicle.physics.backend.selected")
    server_selected = latest_event(server_rows,
                                   "vehicle.physics.backend.selected")
    server_selected_time = (_event_order_key(server_selected)
                            if server_selected else None)
    server_failure_rows = []
    for row in server_rows:
        if row.get("event") not in (
                "vehicle.physics.backend.failed",
                "vehicle.physics.backend.init_failed",
                "vehicle.physics.backend.ownership_conflict"):
            continue
        if server_selected_time is not None and _event_order_key(row) < server_selected_time:
            continue
        server_failure_rows.append(row)
    client_loaded_dll, client_loaded_gen = client_loaded_generation(client_rows)
    hotness = latest_event(server_rows, "game.hotness.summary")
    server_generation = 0
    if hotness:
        try:
            server_generation = int((hotness.get("fields") or {}).get("generation") or 0)
        except (TypeError, ValueError):
            server_generation = 0
    ball_state = latest_event(client_rows, "arena.ball.state")
    ball_fields = (ball_state.get("fields") or {}) if ball_state else {}
    probe_evidence = {"probe": None, "error": "", "returncode": None}
    if run_probe:
        probe_evidence = run_normal_launch_gameplay_probe(client_journal)
    else:
        probe = latest_event(client_rows,
                             "vehicle.physics.backend.regression_probe")
        probe_evidence["probe"] = (probe.get("fields") or {}) if probe else None
    evidence = {
        "required": is_rocket_league_launch(report, stages, manifest),
        "published_generation": int(current.get("generation") or 0),
        "published_dll": normalize_repo_path(current.get("dll")),
        "selected_generation": int(selected.get("generation") or 0),
        "selected_dll": normalize_repo_path(selected.get("dll")),
        "restored_from_failed": bool(selected.get("restored_from_failed")),
        "fallback_unavailable": bool(selected.get("fallback_unavailable")),
        "fallback_reason": str(selected.get("failure_reason") or ""),
        "client_loaded_dll": normalize_repo_path(client_loaded_dll),
        "client_loaded_generation": client_loaded_gen,
        "server_generation": server_generation,
        "client_selected": (client_selected or {}).get("fields") or {},
        "client_selected_found": bool(client_selected),
        "server_selected": (server_selected or {}).get("fields") or {},
        "server_selected_found": bool(server_selected),
        "client_failure_events": sum(
            1 for row in client_rows
            if row.get("event") in (
                "vehicle.physics.backend.failed",
                "vehicle.physics.backend.init_failed",
                "vehicle.physics.backend.ownership_conflict")),
        "server_failure_events": len(server_failure_rows),
        "soft_correct_count": sum(
            1 for row in client_rows if row.get("event") == "arena.ball.soft_correct"),
        "pose_server_error_count": sum(
            1 for row in client_rows
            if row.get("event") in (
                "vehicle.pose.server_error", "vehicle.pose.server_divergence")),
        "ball_state_found": bool(ball_state),
        "ball_server_driven": bool(ball_fields.get("serverDriven")),
        "prediction_disabled_count": sum(
            1 for row in client_rows
            if row.get("event") == "vehicle.prediction.disabled"),
        "gameplay_probe": probe_evidence,
    }
    return evidence, baseline


def validate_rocketgpu_launch_evidence(evidence: dict | None,
                                       baseline: dict | None) -> list[str]:
    failures: list[str] = []
    if not evidence or not evidence.get("required"):
        return failures
    if not baseline:
        failures.append("accepted RocketGPU baseline config is missing or unreadable")
        baseline = {}
    published = evidence.get("published_generation") or 0
    generation = evidence.get("selected_generation", published) or 0
    selected_dll = evidence.get("selected_dll", evidence.get("published_dll"))
    if published <= 0:
        failures.append("published game generation is missing in build/game/current.json")
    if generation <= 0 or not selected_dll or evidence.get("fallback_unavailable"):
        failures.append("normal launch has no valid selected game generation")
    if generation != published and not evidence.get("restored_from_failed"):
        failures.append("selected generation differs without a recorded rollback")
    if evidence.get("restored_from_failed") and not evidence.get("fallback_reason"):
        failures.append("rollback selection has no recorded failure reason")
    if evidence.get("client_loaded_generation") != generation:
        failures.append(
            f"normal launch client loaded generation {evidence.get('client_loaded_generation')!r}, "
            f"expected selected generation {generation!r} "
            f"(dll={evidence.get('client_loaded_dll')!r})")
    if selected_dll and evidence.get("client_loaded_dll") != selected_dll:
        failures.append(
            f"normal launch client DLL {evidence.get('client_loaded_dll')!r} != "
            f"selected DLL {selected_dll!r}")
    if evidence.get("server_generation") != generation:
        failures.append(
            f"server hotness generation {evidence.get('server_generation')!r} != "
            f"selected generation {generation!r}")

    for role in ("client", "server"):
        if not evidence.get(f"{role}_selected_found"):
            failures.append(f"{role} journal has no vehicle.physics.backend.selected event")
            continue
        fields = evidence.get(f"{role}_selected") or {}
        if fields.get("backend") != "rocketgpu":
            failures.append(
                f"normal dev-loop {role} selected backend {fields.get('backend')!r}, "
                "expected 'rocketgpu'")
        if fields.get("selection_source") != "default":
            failures.append(
                f"{role} backend selection source is {fields.get('selection_source')!r}, "
                "expected 'default' (normal launch must not require env override)")
        if "explicit_override" not in fields or fields.get("explicit_override") is not False:
            failures.append(
                f"{role} explicit_override is {fields.get('explicit_override')!r}, "
                "expected false")

    client_fields = evidence.get("client_selected") or {}
    server_fields = evidence.get("server_selected") or {}
    if client_fields.get("client_role") != "authoritative_snapshot_mirror":
        failures.append(
            "normal launch client backend role is "
            f"{client_fields.get('client_role')!r}, expected "
            "'authoritative_snapshot_mirror'")
    if client_fields.get("local_solver") is not False:
        failures.append(
            "normal launch client local_solver is "
            f"{client_fields.get('local_solver')!r}, expected false")
    if evidence.get("prediction_disabled_count", 0) < 1:
        failures.append(
            "normal launch client has no vehicle.prediction.disabled event "
            "(server-authoritative mirror not active)")
    identity_keys = (
        "engine_version", "reference_revision", "library_sha256",
        "cache_key", "geometry_hash", "arena_manifest_sha256",
        "collision_triangle_count", "tick_rate_hz",
    )
    for key in identity_keys:
        client_value = client_fields.get(key)
        server_value = server_fields.get(key)
        if client_value is None or server_value is None:
            failures.append(
                f"{key} missing from client/server backend identity "
                f"(client={client_value!r}, server={server_value!r})")
        elif str(client_value) != str(server_value):
            failures.append(
                f"client/server backend identity mismatch for {key}: "
                f"{client_value!r} != {server_value!r}")
    solver = baseline.get("solver") or {}
    arena = baseline.get("arena") or {}
    expected_identity = {
        "engine_version": solver.get("version"),
        "reference_revision": solver.get("revision"),
        "library_sha256": solver.get("library_sha256"),
        "cache_key": solver.get("cache_key"),
        "geometry_hash": arena.get("reference_manifest_sha256"),
        "arena_manifest_sha256": arena.get("reference_manifest_sha256"),
        "collision_triangle_count": arena.get("triangle_count"),
        "tick_rate_hz": solver.get("tick_rate_hz"),
    }
    for key, expected in expected_identity.items():
        if expected is None:
            continue
        for role, fields in (("client", client_fields), ("server", server_fields)):
            actual = fields.get(key)
            if actual is not None and str(actual) != str(expected):
                failures.append(
                    f"{role} accepted baseline mismatch for {key}: "
                    f"{actual!r} != {expected!r}")
    if evidence.get("client_failure_events", 0) > 0:
        failures.append(
            f"normal launch client logged {evidence.get('client_failure_events')} "
            "backend initialization/ownership failure event(s)")
    if evidence.get("server_failure_events", 0) > 0:
        failures.append(
            f"normal launch server logged {evidence.get('server_failure_events')} "
            "backend initialization/ownership failure event(s) after selection")
    if not evidence.get("ball_state_found"):
        failures.append("client journal has no arena.ball.state sample for the normal launch")
    elif not evidence.get("ball_server_driven"):
        failures.append(
            "normal launch client arena ball is not serverDriven (ball snap ownership fix missing)")
    if evidence.get("soft_correct_count", 0) != 0:
        failures.append(
            f"normal launch client logged {evidence.get('soft_correct_count')} "
            "arena.ball.soft_correct event(s) (duplicate prediction fix missing)")
    if evidence.get("pose_server_error_count", 0) != 0:
        failures.append(
            f"normal launch client logged {evidence.get('pose_server_error_count')} "
            "vehicle.pose.server_error/server_divergence event(s)")
    probe = evidence.get("gameplay_probe") or {}
    fields = probe.get("probe")
    if probe.get("returncode") not in (0, None) or not fields:
        failures.append(
            "normal launch gameplay regression probe did not complete "
            f"(rc={probe.get('returncode')!r}, error={probe.get('error') or '-'})")
    else:
        for key in ("ok", "mapping_ok", "input_directions_ok", "infinite_boost_ok"):
            if fields.get(key) is not True:
                failures.append(
                    f"normal launch regression probe field {key!r} is "
                    f"{fields.get(key)!r}, expected true")
    return failures


if os.name == "nt":
    from ctypes import wintypes

    _ENUM_PROC = ctypes.WINFUNCTYPE(
        wintypes.BOOL, wintypes.HWND, wintypes.LPARAM)

    def _window_owner(handle) -> tuple[bool, int, str]:
        user32 = ctypes.windll.user32
        pid = wintypes.DWORD()
        user32.GetWindowThreadProcessId(handle, ctypes.byref(pid))
        visible = bool(user32.IsWindowVisible(handle))
        length = user32.GetWindowTextLengthW(handle)
        buffer = ctypes.create_unicode_buffer(length + 1)
        user32.GetWindowTextW(handle, buffer, length + 1)
        return visible, int(pid.value), buffer.value

    def visible_window_for(pid: int) -> dict:
        found = {"visible": False, "title": ""}

        def callback(handle, _lparam):
            visible, owner, title = _window_owner(handle)
            if visible and owner == int(pid) and title:
                found["visible"] = True
                found["title"] = title
                return False
            return True

        ctypes.windll.user32.EnumWindows(_ENUM_PROC(callback), 0)
        return found
else:  # pragma: no cover - Windows is the supported host
    def visible_window_for(pid: int) -> dict:
        return {"visible": False, "title": "window check is Windows-only"}


def validate_evidence(report: dict, stages: list[dict], manifest: dict,
                      snapshots: dict, window: dict, *,
                      daemon: dict | None = None,
                      processes: dict | None = None,
                      freshness: dict | None = None,
                      physics: dict | None = None,
                      baseline: dict | None = None) -> list[str]:
    """Return every failed acceptance item; an empty list is a pass."""
    failures: list[str] = []
    if report.get("result") != "succeeded":
        failures.append(
            f"launch result is {report.get('result')!r}, not 'succeeded' "
            f"(failure_code={report.get('failure_code') or '-'} "
            f"stage={report.get('failure_stage') or '-'} "
            f"detail={report.get('failure_detail') or '-'})")
    if report.get("stage") != "complete" or report.get("stage_result") != "succeeded":
        failures.append(
            f"terminal stage is {report.get('stage')!r}/{report.get('stage_result')!r}, "
            "expected 'complete'/'succeeded'")

    by_stage: dict[str, list[dict]] = {}
    for row in stages:
        by_stage.setdefault(str(row.get("stage") or ""), []).append(row)

    def stage_ok(name: str) -> bool:
        return any(str(row.get("result") or "") in SUCCESS_RESULTS
                   for row in (by_stage.get(name) or []))

    def require(names: tuple[str, ...], alternative: str, label: str) -> None:
        if alternative and stage_ok(alternative):
            return
        missing = [name for name in names if not (by_stage.get(name) or [])]
        if missing and len(missing) == len(names):
            failures.append(
                f"missing {label} evidence: no {alternative!r} and none of {list(names)!r}")
            return
        for name in names:
            rows = by_stage.get(name) or []
            if not rows:
                failures.append(f"missing launch stage {name!r} for {label}")
            elif not stage_ok(name):
                last = rows[-1]
                failures.append(
                    f"launch stage {name!r} has no successful result "
                    f"(last={last.get('result')!r} reason={last.get('reason') or '-'})")

    for name in REQUIRED_STAGES:
        rows = by_stage.get(name) or []
        if not rows:
            failures.append(f"missing launch stage {name!r}")
            continue
        if not stage_ok(name):
            last = rows[-1]
            failures.append(
                f"launch stage {name!r} has no successful result "
                f"(last={last.get('result')!r} reason={last.get('reason') or '-'})")
    require(SERVER_START_STAGES, "server_reuse", "server launch")
    require(CLIENT_START_STAGES, "process_reuse", "client launch")

    instances = manifest.get("instances") if isinstance(manifest, dict) else None
    instances = instances if isinstance(instances, list) else []
    server = next((row for row in instances if row.get("role") == "server"), {})
    client = next((row for row in instances if row.get("role") == "client"), {})
    if not manifest:
        failures.append("run manifest missing or unreadable")
    else:
        for role, row in (("server", server), ("client", client)):
            if not row:
                failures.append(f"run manifest has no {role} instance")
                continue
            if row.get("state") != "online":
                failures.append(f"{role} instance state is {row.get('state')!r}, not 'online'")
            if not row.get("build_id"):
                failures.append(f"{role} instance has no build_id")
        if server and client:
            if server.get("build_id") != client.get("build_id"):
                failures.append(
                    f"server/client build mismatch: {server.get('build_id')!r} != "
                    f"{client.get('build_id')!r}")
            if not server.get("build_match") or not client.get("build_match"):
                failures.append("run manifest build_match is not true for both instances")
        report_build = str(report.get("build_id") or "")
        client_build = str(client.get("build_id") or "")
        if report_build and client_build and report_build != client_build:
            failures.append(
                f"launch report build {report_build!r} != client build {client_build!r}")

    if snapshots.get("matched", 0) < 1:
        failures.append(
            "no fresh network.client.snapshot.applied event for this launch "
            f"(scanned={snapshots.get('scanned_bytes')} bytes "
            f"error={snapshots.get('error') or '-'})")
    if not window.get("visible"):
        failures.append("no visible top-level MiMITA window owned by the client process")

    if daemon is not None and not daemon.get("rpc_ok"):
        failures.append(
            f"authenticated daemon status RPC failed for daemon PID "
            f"{daemon.get('daemon_pid') or '-'} ({daemon.get('detail') or 'unknown'}); "
            "this is a control-path failure, not a game startup failure")

    if processes is not None:
        for role in ("server", "client"):
            if not processes.get(f"{role}_alive"):
                failures.append(
                    f"{role} PID {processes.get(f'{role}_pid') or '-'} is not alive "
                    "even though the manifest says online")

    if freshness is not None:
        max_age = float(freshness.get("max_age_s") or 0)
        for name in ("server_journal", "client_journal", "manifest"):
            age = freshness.get(f"{name}_age_s")
            if not isinstance(age, (int, float)):
                failures.append(f"{name} has no timestamp for a freshness check")
            elif max_age > 0 and age > max_age:
                failures.append(
                    f"{name} is stale: last evidence {age:.1f}s old "
                    f"(max {max_age:.0f}s)")
    failures.extend(validate_rocketgpu_launch_evidence(physics, baseline))
    return failures


def gather_and_validate(report: dict, *, rpc_timeout: float = 5.0,
                       max_event_age_ms: float = 120000.0,
                       run_probe: bool = True) -> dict:
    launch_id = str(report.get("launch_id") or "")
    stages = launch_report.stages(ROOT, launch_id)
    manifest_path, manifest = run_manifest_for(report, stages)
    instances = manifest.get("instances") or []
    client = next((row for row in instances if row.get("role") == "client"), {})
    server = next((row for row in instances if row.get("role") == "server"), {})
    snapshots = snapshot_evidence(
        str(client.get("journal_path") or ""), launch_id)
    window = visible_window_for(int(client.get("pid") or 0)) if client.get("pid") else {}
    state = read_json(STATE_PATH)
    daemon_pid = int(state.get("daemon_pid") or 0)
    daemon_alive = pid_alive(daemon_pid)
    status, rpc_detail = ((probe_daemon_status(state, rpc_timeout)
                           if daemon_alive else (None, "daemon process is not alive")))
    rpc_ok = bool(status and int(status.get("daemon_pid") or 0) == daemon_pid)
    if status and not rpc_ok:
        rpc_detail = (f"status RPC answered for PID {status.get('daemon_pid')} "
                      f"but state.json says {daemon_pid}")
    daemon = {"daemon_pid": daemon_pid, "rpc_ok": rpc_ok,
              "detail": rpc_detail if not rpc_ok else ""}
    server_pid = int(server.get("pid") or 0)
    client_pid = int(client.get("pid") or 0)
    processes = {"server_pid": server_pid, "client_pid": client_pid,
                 "server_alive": pid_alive(server_pid),
                 "client_alive": pid_alive(client_pid)}
    now = datetime.datetime.now(datetime.timezone.utc)
    ages: dict[str, float | None] = {}
    for name, row in (("server_journal", server), ("client_journal", client)):
        last = last_event_wall_time(Path(str(row.get("journal_path") or "")))
        ages[f"{name}_age_s"] = (round((now - last).total_seconds(), 1)
                                if last else None)
    manifest_updated = parse_utc(manifest.get("updated_utc"))
    ages["manifest_age_s"] = (round((now - manifest_updated).total_seconds(), 1)
                             if manifest_updated else None)
    freshness = {**ages, "max_age_s": max_event_age_ms / 1000.0}
    physics, baseline = gather_rocketgpu_launch_evidence(
        report, stages, manifest, run_probe=run_probe)
    failures = validate_evidence(report, stages, manifest, snapshots, window,
                                 daemon=daemon, processes=processes,
                                 freshness=freshness, physics=physics,
                                 baseline=baseline)
    return {
        "launch_id": launch_id,
        "request_id": report.get("request_id") or "",
        "result": report.get("result"),
        "failure_code": report.get("failure_code") or "",
        "failure_stage": report.get("failure_stage") or "",
        "failure_detail": report.get("failure_detail") or "",
        "report_path": str(launch_report.report_dir(ROOT, launch_id)),
        "manifest_path": str(manifest_path),
        "daemon_pid": daemon_pid,
        "daemon_rpc_ok": rpc_ok,
        "server_pid": server_pid,
        "client_pid": client_pid,
        "server_alive": processes["server_alive"],
        "client_alive": processes["client_alive"],
        "client_journal": client.get("journal_path") or "",
        "journal_ages_s": {key: value for key, value in ages.items()},
        "snapshots": snapshots.get("matched", 0),
        "window_title": window.get("title", ""),
        "window_visible": bool(window.get("visible")),
        "physics": {
            "required": bool(physics.get("required")),
            "published_generation": physics.get("published_generation"),
            "selected_generation": physics.get("selected_generation"),
            "restored_from_failed": physics.get("restored_from_failed"),
            "fallback_reason": physics.get("fallback_reason"),
            "client_loaded_generation": physics.get("client_loaded_generation"),
            "server_generation": physics.get("server_generation"),
            "client_backend": (physics.get("client_selected") or {}).get("backend"),
            "server_backend": (physics.get("server_selected") or {}).get("backend"),
            "client_selection_source": (
                physics.get("client_selected") or {}).get("selection_source"),
            "server_selection_source": (
                physics.get("server_selected") or {}).get("selection_source"),
            "ball_server_driven": physics.get("ball_server_driven"),
            "soft_correct_count": physics.get("soft_correct_count"),
            "gameplay_probe_ok": (
                (physics.get("gameplay_probe") or {}).get("probe") or {}).get("ok"),
        },
        "failures": failures,
        "passed": not failures,
    }


def print_human(summary: dict) -> None:
    verdict = "PASS" if summary["passed"] else "FAIL"
    print(f"[{verdict}] dashboard launch check")
    print(f"  launch:   {summary['launch_id'] or '-'} (request {summary['request_id'] or '-'})")
    print(f"  result:   {summary['result'] or '-'} "
          f"code={summary['failure_code'] or '-'} stage={summary['failure_stage'] or '-'}")
    print(f"  report:   {summary['report_path']}")
    print(f"  manifest: {summary['manifest_path'] or '-'}")
    print(f"  daemon:   pid={summary['daemon_pid'] or '-'} rpc_ok={summary['daemon_rpc_ok']}")
    print(f"  server:   pid={summary['server_pid'] or '-'} alive={summary['server_alive']}")
    print(f"  client:   pid={summary['client_pid'] or '-'} alive={summary['client_alive']} "
          f"window={summary['window_title'] or '-'} visible={summary['window_visible']}")
    print(f"  freshness: {summary['journal_ages_s']}")
    print(f"  snapshot: {summary['snapshots']} matching event(s) in {summary['client_journal'] or '-'}")
    physics = summary.get("physics") or {}
    if physics.get("required"):
        print(f"  generation: published={physics.get('published_generation')} "
              f"selected={physics.get('selected_generation')} "
              f"client_dll={physics.get('client_loaded_generation')} "
              f"server={physics.get('server_generation')}")
        if physics.get("restored_from_failed"):
            print(f"  rollback:   {physics.get('fallback_reason') or 'reason missing'}")
        print(f"  backend: client={physics.get('client_backend') or '-'} "
              f"({physics.get('client_selection_source') or '-'}) "
              f"server={physics.get('server_backend') or '-'} "
              f"({physics.get('server_selection_source') or '-'})")
        print(f"  fixes: ball_server_driven={physics.get('ball_server_driven')} "
              f"soft_correct={physics.get('soft_correct_count')} "
              f"probe_ok={physics.get('gameplay_probe_ok')}")
    for failure in summary["failures"]:
        print(f"  FAIL: {failure}")


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--check-only", action="store_true",
                        help="validate the newest existing launch report without launching")
    parser.add_argument("--force", action="store_true",
                        help="allow replacing an already-online same-checkout client")
    parser.add_argument("--timeout", type=float, default=120.0,
                        help="seconds to wait for a terminal launch report")
    parser.add_argument("--rpc-timeout", type=float, default=5.0,
                        help="authenticated daemon status RPC timeout in seconds")
    parser.add_argument("--max-event-age-ms", type=float, default=120000.0,
                        help="maximum journal/manifest evidence age in ms")
    parser.add_argument("--json", action="store_true", help="machine-readable output")
    args = parser.parse_args(argv)

    state = read_json(STATE_PATH)
    live_clients = [row for row in (state.get("instances") or [])
                    if row.get("role") == "client" and row.get("state") == "online"]
    if not args.check_only and os.environ.get("MIMITA_RL_PHYSICS_BACKEND"):
        print(
            "FAIL: unset MIMITA_RL_PHYSICS_BACKEND before running the normal "
            "dev-loop launch regression test; RocketGPU must be the default",
            file=sys.stderr)
        return 2
    if live_clients and not args.force and not args.check_only:
        message = (
            "refusing to replace live same-checkout client(s) "
            f"{[row.get('pid') for row in live_clients]}; rerun with --force only "
            "when no other test depends on them")
        print(message, file=sys.stderr)
        return 2

    if args.check_only:
        report = launch_report.load_report(ROOT)
        if not report:
            print("FAIL: no launch report exists", file=sys.stderr)
            return 1
    else:
        previous = newest_report_id()
        try:
            response = control_request("build-or-launch")
        except (OSError, RuntimeError, json.JSONDecodeError) as error:
            daemon = read_json(STATE_PATH).get("daemon_pid")
            print(f"FAIL: dashboard launch RPC failed ({type(error).__name__}: {error}); "
                  f"daemon_pid={daemon}", file=sys.stderr)
            return 1
        if not response.get("accepted"):
            print(f"FAIL: dashboard launch request rejected: {response}", file=sys.stderr)
            return 1
        report = wait_for_report(previous, args.timeout)
        if not report or str(report.get("launch_id") or "") == previous:
            print(f"FAIL: no new launch report within {args.timeout:.0f}s "
                  f"(request {response.get('_request_id')})", file=sys.stderr)
            return 1

    summary = gather_and_validate(report, rpc_timeout=args.rpc_timeout,
                                  max_event_age_ms=args.max_event_age_ms,
                                  run_probe=not args.check_only)
    if args.json:
        print(json.dumps(summary, indent=2))
    else:
        print_human(summary)
    return 0 if summary["passed"] else 1


if __name__ == "__main__":
    raise SystemExit(main())
