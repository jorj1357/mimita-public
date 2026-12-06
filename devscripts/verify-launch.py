#!/usr/bin/env python3
"""Verify that the latest dashboard/dev-loop launch is actually healthy.

Executable form of the repeat check in
docs/regressions/dev-loop/dashboard-control-rpc-REG-2026-12-06.md.

Run it after every GUI test that launches or exercises MiMITA, before calling
the GUI test complete:

    python devscripts/verify-launch.py

It fails closed: an old successful report, stale process rows, a queued
request, or a request-acceptance event alone is not a pass. It checks the
authenticated daemon status RPC (the path that failed in the original report),
the fresh terminal launch stages, the live run manifest, the process/window
identity, and the client/server journals for the same run and build.
"""

from __future__ import annotations

import argparse
import datetime as _datetime
import json
import os
import socket
import sys
import uuid
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
STATE_PATH = ROOT / ".dev" / "state.json"
LAUNCH_REPORT_ROOT = ROOT / ".dev" / "launch-reports"
LOGS_ROOT = ROOT / "logs"

TERMINAL_OK_RESULTS = {
    "succeeded", "ready", "started", "accepted", "selected", "resolved",
    "passed", "matched", "reused", "completed",
}


def utc_now() -> _datetime.datetime:
    return _datetime.datetime.now(_datetime.timezone.utc)


def parse_utc(value: object) -> _datetime.datetime | None:
    text = str(value or "").strip()
    if not text:
        return None
    try:
        parsed = _datetime.datetime.fromisoformat(text.replace("Z", "+00:00"))
    except ValueError:
        return None
    if parsed.tzinfo is None:
        parsed = parsed.replace(tzinfo=_datetime.timezone.utc)
    return parsed.astimezone(_datetime.timezone.utc)


def read_json(path: Path) -> dict:
    try:
        value = json.loads(path.read_text(encoding="utf-8"))
        return value if isinstance(value, dict) else {}
    except (OSError, json.JSONDecodeError):
        return {}


def read_jsonl(path: Path) -> list[dict]:
    rows: list[dict] = []
    try:
        with path.open("r", encoding="utf-8", errors="replace") as handle:
            for line in handle:
                line = line.strip()
                if not line:
                    continue
                try:
                    value = json.loads(line)
                except json.JSONDecodeError:
                    continue
                if isinstance(value, dict):
                    rows.append(value)
    except OSError:
        return []
    return rows


class Checker:
    def __init__(self, as_json: bool) -> None:
        self.rows: list[dict] = []
        self.as_json = as_json

    def add(self, name: str, ok: bool, detail: str) -> bool:
        self.rows.append({"check": name, "ok": bool(ok), "detail": detail})
        if not self.as_json:
            print(f"{'PASS' if ok else 'FAIL'}  {name}: {detail}")
        return bool(ok)

    @property
    def failed(self) -> bool:
        return any(not row["ok"] for row in self.rows)


def latest_launch_dir() -> Path | None:
    try:
        directories = [path for path in LAUNCH_REPORT_ROOT.iterdir()
                       if path.is_dir() and (path / "launch.json").is_file()]
    except OSError:
        return None
    if not directories:
        return None
    return max(directories, key=lambda path: (path / "launch.json").stat().st_mtime)


def pid_alive(pid: int) -> bool:
    if pid <= 0:
        return False
    if sys.platform == "win32":
        import ctypes
        from ctypes import wintypes
        process_query_limited_information = 0x1000
        still_active = 259
        kernel32 = ctypes.WinDLL("kernel32", use_last_error=True)
        kernel32.OpenProcess.argtypes = [wintypes.DWORD, wintypes.BOOL, wintypes.DWORD]
        kernel32.OpenProcess.restype = wintypes.HANDLE
        kernel32.GetExitCodeProcess.argtypes = [wintypes.HANDLE,
                                               ctypes.POINTER(wintypes.DWORD)]
        kernel32.GetExitCodeProcess.restype = wintypes.BOOL
        kernel32.CloseHandle.argtypes = [wintypes.HANDLE]
        kernel32.CloseHandle.restype = wintypes.BOOL
        handle = kernel32.OpenProcess(process_query_limited_information, False, int(pid))
        if not handle:
            return False
        try:
            code = wintypes.DWORD()
            if not kernel32.GetExitCodeProcess(handle, ctypes.byref(code)):
                return False
            return code.value == still_active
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


def visible_windows() -> list[dict]:
    """Return visible top-level windows as {pid, title} (Windows only)."""
    if sys.platform != "win32":
        return []
    import ctypes
    from ctypes import wintypes
    user32 = ctypes.WinDLL("user32", use_last_error=True)
    windows: list[dict] = []

    callback_type = ctypes.WINFUNCTYPE(wintypes.BOOL, wintypes.HWND, wintypes.LPARAM)
    user32.EnumWindows.argtypes = [callback_type, wintypes.LPARAM]
    user32.EnumWindows.restype = wintypes.BOOL
    user32.GetWindowThreadProcessId.argtypes = [wintypes.HWND,
                                               ctypes.POINTER(wintypes.DWORD)]
    user32.GetWindowThreadProcessId.restype = wintypes.DWORD
    user32.IsWindowVisible.argtypes = [wintypes.HWND]
    user32.IsWindowVisible.restype = wintypes.BOOL
    user32.GetWindowTextLengthW.argtypes = [wintypes.HWND]
    user32.GetWindowTextLengthW.restype = ctypes.c_int
    user32.GetWindowTextW.argtypes = [wintypes.HWND, wintypes.LPWSTR, ctypes.c_int]
    user32.GetWindowTextW.restype = ctypes.c_int

    def enum_window(hwnd, _lparam):
        process_id = wintypes.DWORD()
        user32.GetWindowThreadProcessId(hwnd, ctypes.byref(process_id))
        if user32.IsWindowVisible(hwnd):
            length = user32.GetWindowTextLengthW(hwnd)
            buffer = ctypes.create_unicode_buffer(length + 1)
            user32.GetWindowTextW(hwnd, buffer, length + 1)
            windows.append({"pid": int(process_id.value), "title": buffer.value})
        return True

    user32.EnumWindows(callback_type(enum_window), 0)
    return windows


def probe_daemon_status(state: dict,
                        timeout: float = 5.0) -> tuple[dict | None, str]:
    """Use the same authenticated status action as the dashboard/watcher."""
    port = state.get("control_port")
    token = state.get("control_token")
    if not port or not token:
        return None, "no control endpoint/token in .dev/state.json"
    try:
        with socket.create_connection(("127.0.0.1", int(port)),
                                      timeout=max(0.1, float(timeout))) as connection:
            payload = {"token": token, "action": "status",
                       "request_id": f"verify-{uuid.uuid4().hex[:8]}"}
            connection.sendall((json.dumps(payload) + "\n").encode("utf-8"))
            response = json.loads(connection.recv(65536).decode("utf-8"))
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


def find_run_dir(run_id: str) -> Path | None:
    if not run_id:
        return None
    matches = [path for path in LOGS_ROOT.glob(f"*/{run_id}") if path.is_dir()]
    if not matches:
        return None
    return max(matches, key=lambda path: path.stat().st_mtime)


def last_event(rows: list[dict]) -> dict:
    return rows[-1] if rows else {}


def verify(args: argparse.Namespace) -> int:
    checker = Checker(as_json=args.json)
    now = utc_now()

    launch_dir = Path(args.launch_dir) if args.launch_dir else latest_launch_dir()
    if launch_dir is None:
        checker.add("launch-report", False, "no launch report under .dev/launch-reports")
        return finish(checker)
    launch = read_json(launch_dir / "launch.json")
    stages = read_jsonl(launch_dir / "stages.jsonl")
    launch_id = str(launch.get("launch_id") or launch_dir.name)

    # 1. The daemon control RPC is the path that failed in the original report.
    state = read_json(STATE_PATH)
    daemon_pid = int(state.get("daemon_pid") or 0)
    daemon_ok = daemon_pid > 0 and pid_alive(daemon_pid)
    status, rpc_detail = ((probe_daemon_status(state, args.rpc_timeout)
                           if daemon_ok else (None, "daemon process is not alive")))
    rpc_ok = bool(status and int(status.get("daemon_pid") or 0) == daemon_pid)
    if status and not rpc_ok:
        rpc_detail = (f"status RPC answered for PID {status.get('daemon_pid')} "
                      f"but state.json says {daemon_pid}")
    checker.add(
        "daemon-rpc", rpc_ok,
        (f"authenticated status RPC ok for daemon PID {daemon_pid}" if rpc_ok
         else f"authenticated status RPC failed for daemon PID {daemon_pid} "
              f"(alive={daemon_ok}, {rpc_detail}); record this as an RPC "
              f"failure, not a game startup failure"))

    # 2. Fresh terminal launch result, not just a queued/accepted request.
    finished = parse_utc(launch.get("finished_utc"))
    age_seconds = (now - finished).total_seconds() if finished else None
    terminal = (launch.get("result") == "succeeded"
                and not launch.get("failure_code")
                and launch.get("stage") == "complete"
                and launch.get("stage_result") == "succeeded")
    fresh = age_seconds is not None and 0 <= age_seconds <= args.max_age_seconds
    checker.add(
        "launch-terminal", terminal and fresh,
        (f"launch {launch_id} complete/succeeded {age_seconds:.0f}s ago "
         f"(max {args.max_age_seconds:.0f}s)" if terminal and fresh
         else f"launch {launch_id} result={launch.get('result')} "
              f"stage={launch.get('stage')}/{launch.get('stage_result')} "
              f"failure={launch.get('failure_code') or '-'} "
              f"age={'-' if age_seconds is None else f'{age_seconds:.0f}s'}"))

    # 3. Required stages exist and no stage failed.
    stage_names = {str(row.get("stage") or ""): row for row in stages}
    failed_stages = [row for row in stages
                     if str(row.get("result") or "") not in TERMINAL_OK_RESULTS]
    required = ["request_accepted", "artifact_selection", "artifact_validation",
                "client_process_start", "client_logger_readiness",
                "client_connection", "build_identity_match", "complete"]
    # A launch may start a fresh server or reuse a healthy one; both are valid.
    server_ready = ("server_process_start" in stage_names
                    or "server_reuse" in stage_names)
    required += (["server_process_start", "server_logger_readiness",
                  "server_gameplay_readiness"]
                 if "server_process_start" in stage_names else [])
    missing = [name for name in required if name not in stage_names]
    if not server_ready:
        missing.append("server_process_start|server_reuse")
    checker.add(
        "launch-stages", not missing and not failed_stages,
        (f"all {len(required)} required stages present, none failed"
         if not missing and not failed_stages
         else f"missing={missing or '-'} failed="
              f"{[(row.get('stage'), row.get('result')) for row in failed_stages] or '-'}"))

    complete_stage = stage_names.get("complete") or {}
    run_id = str(complete_stage.get("run_id") or
                 next((row.get("run_id") for row in stages if row.get("run_id")), ""))
    build_id = str(launch.get("build_id") or "")

    # 4. Live run manifest for this launch, matching build identity. The
    # manifest caches event_age_ms, so freshness comes from the journals' last
    # wall_time rather than from those cached numbers.
    run_dir = find_run_dir(run_id)
    manifest = read_json(run_dir / "run.json") if run_dir else {}
    instances = {str(item.get("instance_id")): item
                 for item in (manifest.get("instances") or [])
                 if isinstance(item, dict)}
    server = next((item for item in instances.values()
                   if item.get("role") == "server"), {})
    client = next((item for item in instances.values()
                   if item.get("role") == "client"), {})
    same_build = (bool(build_id)
                  and str(server.get("build_id")) == build_id
                  and str(client.get("build_id")) == build_id)
    online = (server.get("state") == "online" and client.get("state") == "online")
    server_journal = Path(str(server.get("journal_path") or ""))
    server_rows = read_jsonl(server_journal) if server_journal.is_file() else []
    client_journal = Path(str(client.get("journal_path") or ""))
    client_rows = read_jsonl(client_journal) if client_journal.is_file() else []
    server_last = parse_utc(last_event(server_rows).get("wall_time"))
    client_last = parse_utc(last_event(client_rows).get("wall_time"))
    age_seconds_rows = [round((now - last).total_seconds(), 1) if last else None
                        for last in (server_last, client_last)]
    fresh_rows = all(age is not None and age <= args.max_event_age_ms / 1000.0
                     for age in age_seconds_rows)
    checker.add(
        "run-manifest", bool(run_dir) and online and same_build and fresh_rows,
        (f"run {run_id} server/client online, build {build_id[:24]}…, "
         f"journal ages {age_seconds_rows}s"
         if run_dir and online and same_build and fresh_rows
         else f"run_dir={run_dir or '-'} online={online} build_match={same_build} "
              f"journal_ages_s={age_seconds_rows}"))

    # 5. The manifest PIDs are actually alive (no stale process rows).
    server_pid = int(server.get("pid") or 0)
    client_pid = int(client.get("pid") or 0)
    pids_ok = pid_alive(server_pid) and pid_alive(client_pid)
    checker.add(
        "processes", pids_ok,
        (f"server PID {server_pid} and client PID {client_pid} alive" if pids_ok
         else f"server PID {server_pid} alive={pid_alive(server_pid)}, "
              f"client PID {client_pid} alive={pid_alive(client_pid)}"))

    # 6. A visible rendered game window owned by the client.
    window = next((item for item in visible_windows()
                   if item["pid"] == client_pid and item["title"].strip()), None)
    checker.add(
        "window", window is not None,
        (f"visible window {window['title']!r} for client PID {client_pid}"
         if window else f"no visible window with a title for client PID {client_pid}"))

    # 7. The client journal proves connection and a post-launch snapshot; the
    # server journal freshness was already required by run-manifest.
    started = parse_utc(launch.get("started_utc"))
    applied = [row for row in client_rows
               if row.get("event") == "network.client.snapshot.applied"
               and str(row.get("run_id") or "") == run_id
               and (started is None or
                    (parse_utc(row.get("wall_time")) or started) >= started)]
    checker.add(
        "client-journal", bool(applied),
        (f"network.client.snapshot.applied seen {len(applied)}x in "
         f"{client_journal}" if applied
         else f"no post-launch network.client.snapshot.applied for run {run_id} "
              f"in {client_journal or '-'}"))

    if args.json:
        print(json.dumps({
            "result": "fail" if checker.failed else "pass",
            "launch_id": launch_id,
            "run_id": run_id,
            "build_id": build_id,
            "report_dir": str(launch_dir),
            "checks": checker.rows,
        }, indent=2))
        return 1 if checker.failed else 0
    return finish(checker)


def finish(checker: Checker) -> int:
    if checker.as_json:
        print(json.dumps({"result": "fail" if checker.failed else "pass",
                          "checks": checker.rows}, indent=2))
    else:
        print(f"RESULT: {'FAIL' if checker.failed else 'PASS'} "
              f"({sum(1 for row in checker.rows if not row['ok'])} failed of "
              f"{len(checker.rows)} checks)")
        if checker.failed:
            print("Record the failed check with the launch ID, daemon PID, "
                  "stage/code, and journals in issue-601b415c9ecc.")
    return 1 if checker.failed else 0


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(
        description="Verify the latest dashboard launch is healthy after a GUI test.")
    parser.add_argument("--launch-dir", default="",
                        help="specific .dev/launch-reports/<id> directory "
                             "(default: newest report)")
    parser.add_argument("--max-age-seconds", type=float, default=900.0,
                        help="maximum age of the launch result (default 900)")
    parser.add_argument("--max-event-age-ms", type=float, default=120000.0,
                        help="maximum manifest/journal event age in ms (default 120000)")
    parser.add_argument("--rpc-timeout", type=float, default=5.0,
                        help="authenticated daemon status RPC timeout in seconds "
                             "(default 5)")
    parser.add_argument("--json", action="store_true", help="machine-readable output")
    return verify(parser.parse_args(argv))


if __name__ == "__main__":
    raise SystemExit(main())
