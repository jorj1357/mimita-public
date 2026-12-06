#!/usr/bin/env python3
"""Post-GUI-test dashboard launch check.

Runs the same ``build-or-launch`` control action as the dashboard's
"Launch latest stable MiMITA.exe" button, then verifies the complete launch
evidence chain:

- one terminal launch report with ``complete/succeeded``;
- every required launch stage present and successful;
- a live run manifest whose server and client are online with one build ID;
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
"""

from __future__ import annotations

import argparse
import ctypes
import datetime
import json
import os
import random
import socket
import sys
import time
import uuid
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
if str(ROOT) not in sys.path:
    sys.path.insert(0, str(ROOT))

from devscripts.dev_loop import launch_report  # noqa: E402

STATE_PATH = ROOT / ".dev" / "state.json"
LOGS_ROOT = ROOT / "logs"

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
                      snapshots: dict, window: dict) -> list[str]:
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
    return failures


def gather_and_validate(report: dict) -> dict:
    launch_id = str(report.get("launch_id") or "")
    stages = launch_report.stages(ROOT, launch_id)
    manifest_path, manifest = run_manifest_for(report, stages)
    instances = manifest.get("instances") or []
    client = next((row for row in instances if row.get("role") == "client"), {})
    server = next((row for row in instances if row.get("role") == "server"), {})
    snapshots = snapshot_evidence(
        str(client.get("journal_path") or ""), launch_id)
    window = visible_window_for(int(client.get("pid") or 0)) if client.get("pid") else {}
    failures = validate_evidence(report, stages, manifest, snapshots, window)
    return {
        "launch_id": launch_id,
        "request_id": report.get("request_id") or "",
        "result": report.get("result"),
        "failure_code": report.get("failure_code") or "",
        "failure_stage": report.get("failure_stage") or "",
        "failure_detail": report.get("failure_detail") or "",
        "report_path": str(launch_report.report_dir(ROOT, launch_id)),
        "manifest_path": str(manifest_path),
        "server_pid": server.get("pid"),
        "client_pid": client.get("pid"),
        "client_journal": client.get("journal_path") or "",
        "snapshots": snapshots.get("matched", 0),
        "window_title": window.get("title", ""),
        "window_visible": bool(window.get("visible")),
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
    print(f"  server:   pid={summary['server_pid'] or '-'}")
    print(f"  client:   pid={summary['client_pid'] or '-'} "
          f"window={summary['window_title'] or '-'} visible={summary['window_visible']}")
    print(f"  snapshot: {summary['snapshots']} matching event(s) in {summary['client_journal'] or '-'}")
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
    parser.add_argument("--json", action="store_true", help="machine-readable output")
    args = parser.parse_args(argv)

    state = read_json(STATE_PATH)
    live_clients = [row for row in (state.get("instances") or [])
                    if row.get("role") == "client" and row.get("state") == "online"]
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

    summary = gather_and_validate(report)
    if args.json:
        print(json.dumps(summary, indent=2))
    else:
        print_human(summary)
    return 0 if summary["passed"] else 1


if __name__ == "__main__":
    raise SystemExit(main())
