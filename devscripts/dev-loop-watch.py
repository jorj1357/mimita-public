# 10 17 2026, 00 40
"""Always-on dev-loop watcher/supervisor.

Keeps exactly one checkout-owned dev-loop daemon alive and picks up edited
`devscripts/dev-loop.py` and `devscripts/dev_loop/*.py` code. This implements the watcher described in
`docs/specs/dev-loop/dev-loop.md` section 19.4a, using the controlled
replacement rules in section 19.3.

Contract:
- If the checkout-owned daemon exits, promptly restart it from the current
  `devscripts/dev-loop.py`.
- If the running daemon's recorded script hash differs from the on-disk hash,
  perform a controlled replacement (stop the stale daemon, start a fresh one).
- Never spawn a competing/duplicate daemon for the same checkout; the daemon
  lock is respected and a stale lock is cleared only after its PID is dead.
- Record `dev-loop.watcher.started` / `dev-loop.watcher.restarted` (old/new
  daemon PID and script hash) in the active journal, and surface a visible error
  if it cannot keep a daemon alive.
- While a live game run is present, a source-only change is deferred by default
  so a healthy game pair is not replaced; pass `--force-source-change` to
  replace anyway.

This script does not build, launch, or own the game; it only supervises the
dev-loop daemon process.

Rules: R-DEVLOOP-UNRESPONSIVE-01, R-DEVLOOP-EXIT-REPORT-01.
"""

from __future__ import annotations

import argparse
import ctypes
import datetime
import hashlib
import json
import os
import socket
import subprocess
import sys
import time
import uuid
from pathlib import Path
from ctypes import wintypes

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "devscripts"))
from process_identity import (  # noqa: E402
    checkout_dev_loop_processes,
    pid_alive as _process_pid_alive,
    terminate_verified_dev_loop,
)
from dev_loop.watcher_behavior import allow_restart_while_game_running
from dev_loop.incident_evidence import incident_evidence, with_crash_artifact
from dev_loop.process import hidden_creationflags, hidden_startupinfo

DEV_ROOT = ROOT / ".dev"
DEV_LOOP_SCRIPT = ROOT / "devscripts" / "dev-loop.py"
LOCK_PATH = DEV_ROOT / "dev-loop.lock"
# Written when the user/dashboard explicitly stops the daemon (key Q or
# --request stop). While present the watchdog must not restart the daemon, so an
# explicit shutdown is honored; a later explicit start clears it. See dev-loop
# spec sections 19.4 and 22.2.
STOP_INTENT_PATH = DEV_ROOT / "dev-loop-stop-intent"
CURRENT_RUN_PATH = DEV_ROOT / "state.json"
WATCH_LOCK_PATH = DEV_ROOT / "dev-loop-watch.lock"
WATCH_STATE_PATH = DEV_ROOT / "dev-loop-watch.json"
WATCH_LOG_PATH = DEV_ROOT / "dev-loop-watch.log"
WATCH_LOG_MAX_BYTES = 2_000_000
# Same sink dev-loop.py uses for detached daemons. The watcher must preserve it
# too: a daemon that exits with an unhandled exception otherwise loses its
# traceback to DEVNULL and leaves only "nonzero process exit; cause unknown".
DAEMON_LOG_PATH = DEV_ROOT / "dev-loop-console.log"
LAST_GAME_CLIENT_EXIT_PATH = DEV_ROOT / "last-game-client-exit.json"
LAST_DEV_LOOP_EXIT_PATH = DEV_ROOT / "last-dev-loop-exit.json"
UNRESPONSIVE_DIAGNOSTIC_PATH = DEV_ROOT / "last-dev-loop-unresponsive.json"
EXIT_REPORTS_DIR = DEV_ROOT / "exit-reports"
TERMINATION_INTENT_DIR = DEV_ROOT / "termination-intents"
DASHBOARD_POLICY_PATH = DEV_ROOT / "dashboard-policy.json"
DASHBOARD_LOCK_PATH = DEV_ROOT / "dev-loop-dashboard.lock"
HEALTH_PROBE_TIMEOUT_SECONDS = 2.0
_LAST_HEALTH_PROBE: dict = {}
_LAST_HEALTH_SUCCESS_UTC = ""
_KERNEL32 = ctypes.WinDLL("kernel32", use_last_error=True) if os.name == "nt" else None
_WATCHED_CLIENTS: dict[tuple[str, str, int], dict] = {}
_WATCHED_DAEMONS: dict[int, subprocess.Popen] = {}
_REPORTED_DAEMON_EXITS: set[int] = set()


def utc_now() -> str:
    return datetime.datetime.now(datetime.timezone.utc).isoformat(
        timespec="milliseconds").replace("+00:00", "Z")


def log(message: str) -> None:
    line = f"[{utc_now()}] {message}"
    print(line, flush=True)
    try:
        _rotate_watch_log_if_needed()
        with open(WATCH_LOG_PATH, "a", encoding="utf-8", newline="\n") as handle:
            handle.write(line + "\n")
    except OSError:
        pass


def _rotate_watch_log_if_needed() -> None:
    """Keep watcher diagnostics bounded; retain every rotated file."""
    global WATCH_LOG_PATH
    try:
        if WATCH_LOG_PATH.stat().st_size <= WATCH_LOG_MAX_BYTES:
            return
    except OSError:
        return
    rotated = WATCH_LOG_PATH.with_name(
        f"{WATCH_LOG_PATH.stem}.{datetime.datetime.now(datetime.timezone.utc):%Y%m%dT%H%M%S%fZ}"
        f"{WATCH_LOG_PATH.suffix}")
    try:
        os.replace(WATCH_LOG_PATH, rotated)
    except OSError:
        # A prior daemon may still hold the old file open on Windows. Leave it
        # untouched and move this watcher to its own bounded file.
        WATCH_LOG_PATH = DEV_ROOT / f"dev-loop-watch-{os.getpid()}.log"


def read_json(path: Path):
    try:
        return json.loads(path.read_text(encoding="utf-8"))
    except (OSError, json.JSONDecodeError):
        return None


def write_json(path: Path, value) -> None:
    try:
        path.write_text(json.dumps(value, indent=2), encoding="utf-8")
    except OSError as error:
        log(f"unable to write {path}: {error}")


def write_json_atomic(path: Path, value) -> None:
    """Publish a small crash/exit report without leaving a partial JSON file."""
    path.parent.mkdir(parents=True, exist_ok=True)
    temporary = path.with_name(f".{path.name}.{os.getpid()}.tmp")
    try:
        temporary.write_text(json.dumps(value, indent=2), encoding="utf-8")
        os.replace(temporary, path)
    except OSError as error:
        log(f"unable to publish exit report {path}: {error}")
        try:
            temporary.unlink()
        except OSError:
            pass


def _recent_events(path: str, limit: int = 5) -> list[dict]:
    if not path:
        return []
    try:
        with open(path, "rb") as handle:
            handle.seek(0, os.SEEK_END)
            size = handle.tell()
            handle.seek(max(0, size - 256 * 1024))
            text = handle.read().decode("utf-8", errors="replace")
    except OSError:
        return []
    events = []
    for line in text.splitlines():
        try:
            record = json.loads(line)
        except json.JSONDecodeError:
            continue
        if not isinstance(record, dict) or not record.get("event"):
            continue
        fields = record.get("fields") if isinstance(record.get("fields"), dict) else {}
        events.append({
            "event": str(record.get("event", ""))[:120],
            "wall_time": str(record.get("wall_time", ""))[:40],
            "reason": str(record.get("reason", ""))[:240],
            "generation": fields.get("generation"),
            "old_generation": fields.get("old_generation"),
            "dll": fields.get("dll"),
            "source": str(record.get("source", ""))[:160],
        })
    return events[-limit:]


def _watch_log_tail(limit: int = 30) -> list[str]:
    try:
        with open(WATCH_LOG_PATH, "rb") as handle:
            handle.seek(0, os.SEEK_END)
            size = handle.tell()
            handle.seek(max(0, size - 128 * 1024))
            text = handle.read().decode("utf-8", errors="replace")
    except OSError:
        return []
    return [line[:1000] for line in text.splitlines()[-limit:]]


def _read_text_tail(path: Path, limit: int = 40) -> list[str]:
    try:
        with open(path, "rb") as handle:
            handle.seek(0, os.SEEK_END)
            size = handle.tell()
            handle.seek(max(0, size - 128 * 1024))
            text = handle.read().decode("utf-8", errors="replace")
    except OSError:
        return []
    return [line[:1000] for line in text.splitlines()[-limit:]]


def _parse_utc(value: object) -> datetime.datetime | None:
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


def _age_ms_since(value: object) -> float | None:
    parsed = _parse_utc(value)
    if parsed is None:
        return None
    now = datetime.datetime.now(datetime.timezone.utc)
    return round(max(0.0, (now - parsed).total_seconds() * 1000.0), 1)


def _termination_intent(pid: int) -> dict | None:
    value = read_json(TERMINATION_INTENT_DIR / f"{int(pid)}.json")
    return value if isinstance(value, dict) else None


def _current_generation_info() -> tuple[int, str]:
    current = read_json(ROOT / "build" / "game" / "current.json")
    if not isinstance(current, dict):
        return 0, ""
    try:
        generation = int(current.get("generation") or 0)
    except (TypeError, ValueError):
        generation = 0
    return generation, str(current.get("dll") or "")


def _generation_for_exit(last_events: list[dict]) -> tuple[int, str]:
    generation, dll = _current_generation_info()
    for row in reversed(last_events or []):
        event = str(row.get("event") or "")
        if event.startswith("game.generation.") or event.startswith(
                "network.hotswap."):
            # The active generation during old_shutdown is old_generation; after
            # activation it is generation.
            old = row.get("old_generation")
            new = row.get("generation")
            if event in ("game.generation.old_shutdown",
                         "game.generation.swap_begin",
                         "game.generation.rollback") and old:
                try:
                    return int(old), dll
                except (TypeError, ValueError):
                    pass
            if new:
                try:
                    return int(new), dll
                except (TypeError, ValueError):
                    pass
    return generation, dll


def _publish_exit_artifact(prefix: str, report: dict, last_path: Path) -> Path:
    stamp = datetime.datetime.now(datetime.timezone.utc).strftime(
        "%Y%m%dT%H%M%S%fZ")
    safe_prefix = "".join(ch if ch.isalnum() or ch in "._-" else "_"
                          for ch in str(prefix or "exit"))[:64]
    report_path = EXIT_REPORTS_DIR / f"{safe_prefix}-{stamp}.json"
    try:
        EXIT_REPORTS_DIR.mkdir(parents=True, exist_ok=True)
    except OSError:
        pass
    report["report_path"] = str(report_path)
    write_json_atomic(report_path, report)
    write_json_atomic(last_path, report)
    return report_path


def _log_paths(run: dict, client_journal: str = "") -> dict:
    events_path = str(run.get("events_path") or "")
    return {
        "client_journal": client_journal,
        "events": events_path,
        "daemon_console": str(DAEMON_LOG_PATH),
        "watch_log": str(WATCH_LOG_PATH),
        "server_journal": str(run.get("server_journal_path") or ""),
    }


def _exit_classification(exit_code: int | None) -> tuple[str, str]:
    if exit_code is None:
        return "exit code unavailable", "unknown"
    code = int(exit_code) & 0xFFFFFFFF
    known = {
        0xC0000005: "Windows exception: access violation",
        0xC00000FD: "Windows exception: stack overflow",
        0xC0000374: "Windows exception: heap corruption",
        0xC0000409: "Windows fast-fail / security check",
        0xC000001D: "Windows exception: illegal instruction",
    }
    if code == 0:
        return "normal process exit; caller unknown", "normal_exit"
    if code in known:
        return known[code], "exception_exit"
    return "nonzero process exit; cause unknown", "unknown"


def _crash_artifacts(run_id: str, pid: int) -> list[str]:
    roots = [DEV_ROOT / "crashes" / run_id, DEV_ROOT / "crashes"]
    artifacts = []
    for directory in roots:
        try:
            if not directory.is_dir() or directory.is_symlink():
                continue
            for path in directory.glob(f"crash-*-{pid}.*"):
                if path.is_file() and path.suffix.lower() in {".dmp", ".txt"}:
                    artifacts.append(str(path.resolve()))
        except OSError:
            continue
    return sorted(set(artifacts))


def _open_verified_client(instance: dict) -> tuple[int | None, str]:
    """Hold a Windows process handle only after matching the recorded EXE."""
    if _KERNEL32 is None:
        return None, "process handles unavailable on this platform"
    pid = int(instance.get("pid") or 0)
    expected = str(instance.get("executable") or "")
    if not pid or not expected:
        return None, "process identity is incomplete"
    _KERNEL32.OpenProcess.argtypes = [wintypes.DWORD, wintypes.BOOL, wintypes.DWORD]
    _KERNEL32.OpenProcess.restype = wintypes.HANDLE
    _KERNEL32.CloseHandle.argtypes = [wintypes.HANDLE]
    _KERNEL32.CloseHandle.restype = wintypes.BOOL
    _KERNEL32.WaitForSingleObject.argtypes = [wintypes.HANDLE, wintypes.DWORD]
    _KERNEL32.WaitForSingleObject.restype = wintypes.DWORD
    _KERNEL32.GetExitCodeProcess.argtypes = [
        wintypes.HANDLE, ctypes.POINTER(wintypes.DWORD)]
    _KERNEL32.GetExitCodeProcess.restype = wintypes.BOOL
    rights = 0x00100000 | 0x1000  # SYNCHRONIZE | PROCESS_QUERY_LIMITED_INFORMATION
    handle = _KERNEL32.OpenProcess(rights, False, pid)
    if not handle:
        return None, f"unable to open process handle (winerror={ctypes.get_last_error()})"
    _KERNEL32.QueryFullProcessImageNameW.argtypes = [
        wintypes.HANDLE, wintypes.DWORD, wintypes.LPWSTR,
        ctypes.POINTER(wintypes.DWORD)]
    _KERNEL32.QueryFullProcessImageNameW.restype = wintypes.BOOL
    image = ctypes.create_unicode_buffer(32768)
    image_size = wintypes.DWORD(len(image))
    if not _KERNEL32.QueryFullProcessImageNameW(
            handle, 0, image, ctypes.byref(image_size)):
        error = ctypes.get_last_error()
        _KERNEL32.CloseHandle(handle)
        return None, f"unable to verify executable (winerror={error})"
    actual = os.path.normcase(os.path.normpath(image.value))
    wanted = os.path.normcase(os.path.normpath(expected))
    if actual != wanted:
        _KERNEL32.CloseHandle(handle)
        return None, f"executable mismatch: expected {expected}; found {image.value}"
    return int(handle), ""


def _publish_client_exit(run: dict, instance: dict, exit_code: int | None,
                         observed_by: str, identity_detail: str = "") -> None:
    run_id = str(run.get("run_id") or instance.get("runtime_run_id") or "")
    pid = int(instance.get("pid") or 0)
    journal = str(instance.get("journal_path") or "")
    last_events = _recent_events(journal)
    classification, exit_kind = _exit_classification(exit_code)
    intent = _termination_intent(pid)
    observed_artifacts = _crash_artifacts(run_id, pid)
    if intent:
        intent_reason = str(intent.get("reason") or "daemon_shutdown")
        classification = f"terminated by daemon: {intent_reason}"
        exit_kind = "terminated"
        cause_status = "observed"
        exit_reason = f"terminated_by_daemon:{intent_reason}"
        crash_artifacts = []
    else:
        cause_status = "observable" if exit_kind != "unknown" else "unknown"
        exit_reason = classification
        crash_artifacts = observed_artifacts
    generation, active_dll = _generation_for_exit(last_events)
    report = {
        "schema_version": 1,
        "role": "client",
        "instance_id": str(instance.get("instance_id") or "client"),
        "run_id": run_id,
        "pid": pid,
        "executable": str(instance.get("executable") or ""),
        "process_identity": {
            "pid": pid,
            "role": "client",
            "instance_id": str(instance.get("instance_id") or "client"),
            "run_id": run_id,
            "executable": str(instance.get("executable") or ""),
            "process_started_utc": str(instance.get("process_started_utc") or ""),
            "build_id": str(instance.get("build_id") or ""),
            "launch_id": str(instance.get("launch_id") or ""),
        },
        "journal_path": journal,
        "active_generation": generation,
        "active_dll": active_dll,
        "observed_utc": utc_now(),
        "observed_by": observed_by,
        "exit_code": exit_code,
        "exit_code_hex": (f"0x{int(exit_code) & 0xFFFFFFFF:08X}"
                           if exit_code is not None else ""),
        "classification": classification,
        "exit_kind": exit_kind,
        "exit_reason": exit_reason,
        "cause_status": cause_status,
        "termination_intent": intent or {},
        "identity_detail": identity_detail,
        "last_events": last_events,
        "last_event": last_events[-1] if last_events else {},
        "last_lifecycle_event": (last_events[-1] if last_events else {}),
        "log_paths": _log_paths(run, journal),
        "crash_artifacts": crash_artifacts,
        "observed_crash_artifacts": observed_artifacts,
        "incident_evidence": with_crash_artifact(incident_evidence(journal), crash_artifacts, pid) if not intent and exit_kind != "normal_exit" else {},
    }
    _publish_exit_artifact(f"client-{pid}", report,
                           LAST_GAME_CLIENT_EXIT_PATH)
    events_path = str(run.get("events_path") or current_events_path())
    append_journal_event(events_path, "dev-loop.instance.exited", report,
                         f"GAME CLIENT EXIT: {classification}")
    last_event = report["last_event"].get("event") or "no client event available"
    log(f"GAME CLIENT EXIT: {report['instance_id']} pid={pid} "
        f"code={exit_code if exit_code is not None else 'unavailable'} "
        f"{report['exit_code_hex'] or ''} · {classification} · "
        f"last client event={last_event} · report={report['report_path']}")


def observe_managed_clients(run: dict) -> None:
    """Retain process handles so a daemon crash cannot erase a client exit."""
    instances = run.get("instances") if isinstance(run.get("instances"), list) else []
    run_id = str(run.get("run_id") or "")
    for row in instances:
        if not isinstance(row, dict) or str(row.get("role", "")).lower() != "client":
            continue
        try:
            pid = int(row.get("pid") or 0)
        except (TypeError, ValueError):
            continue
        if not pid:
            continue
        instance = dict(row)
        instance_id = str(instance.get("instance_id") or f"client-{pid}")
        key = (run_id, instance_id, pid)
        if key in _WATCHED_CLIENTS:
            continue
        handle, detail = _open_verified_client(instance)
        if handle is not None:
            _WATCHED_CLIENTS[key] = {"handle": handle, "instance": instance,
                                     "run_id": run_id, "journal_path": str(
                                         instance.get("journal_path") or ""),
                                     "events_path": str(run.get("events_path") or "")}
        elif not pid_alive(pid):
            # The watchdog may start after a client has already exited. Preserve
            # the last known event and make the missing exit code explicit.
            _publish_client_exit(run, instance, None, "watchdog", detail)
            _WATCHED_CLIENTS[key] = {"reported": True}

    for key, watched in list(_WATCHED_CLIENTS.items()):
        if watched.get("reported"):
            continue
        handle = watched.get("handle")
        if handle is None or _KERNEL32 is None:
            continue
        if _KERNEL32.WaitForSingleObject(handle, 0) != 0:
            continue
        exit_value = wintypes.DWORD()
        exit_code = (int(exit_value.value)
                     if _KERNEL32.GetExitCodeProcess(
                         handle, ctypes.byref(exit_value)) else None)
        context = {"run_id": watched.get("run_id"),
                   "events_path": str(watched.get("events_path") or ""),
                   "instances": []}
        instance = watched.get("instance", {})
        instance["journal_path"] = watched.get("journal_path", "")
        _publish_client_exit(context, instance, exit_code, "watchdog")
        _KERNEL32.CloseHandle(handle)
        watched["handle"] = None
        watched["reported"] = True


def _existing_daemon_report(pid: int) -> dict:
    """Return the newest non-unknown daemon exit report for this PID."""
    candidates: list[tuple[float, dict]] = []
    last = read_json(LAST_DEV_LOOP_EXIT_PATH)
    if (isinstance(last, dict) and int(last.get("pid") or 0) == int(pid)
            and last.get("role") == "dev-loop-daemon"):
        candidates.append((0.0, last))
    try:
        patterns = (f"daemon-crash-{int(pid)}-*.json",
                    f"daemon-{int(pid)}-*.json")
        for pattern in patterns:
            for path in EXIT_REPORTS_DIR.glob(pattern):
                value = read_json(path)
                if (isinstance(value, dict)
                        and int(value.get("pid") or 0) == int(pid)
                        and value.get("role") == "dev-loop-daemon"):
                    try:
                        mtime = path.stat().st_mtime
                    except OSError:
                        mtime = 0.0
                    candidates.append((mtime, value))
    except OSError:
        pass
    observed = [item for item in candidates
                if item[1].get("observed_by") == "dev-loop-daemon"
                or item[1].get("cause_status") not in ("unknown", "")]
    if not observed:
        return {}
    observed.sort(key=lambda item: item[0], reverse=True)
    return observed[0][1]


def _daemon_self_report(pid: int) -> dict:
    """Find a daemon-written exception/exit report (never downgrade)."""
    return _existing_daemon_report(pid)


def _emit_daemon_exit_report(run: dict, pid: int, exit_code: int | None,
                             observed_by: str, *,
                             disappeared: bool = False) -> dict:
    run_id = str(run.get("run_id") or current_events_path() and
                 (read_json(CURRENT_RUN_PATH) or {}).get("run_id") or "")
    events_path = str(run.get("events_path") or current_events_path() or "")
    last_events = _recent_events(events_path, limit=15)
    self_report = _daemon_self_report(pid)
    intent = stop_intent()
    generation, dll = _current_generation_info()
    if self_report:
        classification = str(
            self_report.get("classification")
            or self_report.get("exit_reason")
            or "daemon unhandled exception")
        exit_kind = str(self_report.get("exit_kind") or "daemon_exception")
        cause_status = str(self_report.get("cause_status") or "observed")
        exit_reason = str(self_report.get("exit_reason") or classification)
        if self_report.get("exit_code") is not None:
            exit_code = self_report.get("exit_code")
        try:
            generation = int(self_report.get("active_generation") or generation)
        except (TypeError, ValueError):
            pass
        dll = str(self_report.get("active_dll") or dll)
    elif disappeared:
        classification = "daemon process disappeared; exit code unavailable"
        exit_kind = "unknown"
        cause_status = "unknown"
        exit_reason = classification
    else:
        classification, exit_kind = _exit_classification(exit_code)
        if intent and exit_kind != "exception_exit":
            intent_reason = str(intent.get("reason") or "explicit")
            classification = f"stopped by request: {intent_reason}"
            exit_kind = "requested_stop"
            cause_status = "observed"
            exit_reason = f"stopped_by_request:{intent_reason}"
        else:
            cause_status = "observed" if exit_kind != "unknown" else "unknown"
            exit_reason = classification
    exit_code_hex = (f"0x{int(exit_code) & 0xFFFFFFFF:08X}"
                     if exit_code is not None else "")
    crash_artifacts = list((self_report or {}).get("crash_artifacts") or [])
    report = {
        "schema_version": 1,
        "role": "dev-loop-daemon",
        "run_id": run_id,
        "pid": int(pid),
        "daemon_pid": int(pid),
        "process_identity": {
            "pid": int(pid),
            "role": "dev-loop-daemon",
            "executable": str((self_report or {}).get("executable")
                              or sys.executable),
            "command_line": str((self_report or {}).get("command_line")
                                or f'"{sys.executable}" "{DEV_LOOP_SCRIPT}" --daemon'),
            "script_path": str(DEV_LOOP_SCRIPT),
            "script_hash": str((self_report or {}).get("script_hash")
                               or run.get("daemon_script_hash") or ""),
            "profile": str((self_report or {}).get("profile")
                           or run.get("profile") or ""),
            "launch_mode": str((self_report or {}).get("launch_mode")
                               or run.get("launch_mode") or ""),
        },
        "active_generation": generation,
        "active_dll": dll,
        "observed_utc": utc_now(),
        "observed_by": observed_by,
        "exit_code": exit_code,
        "exit_code_hex": exit_code_hex,
        "classification": classification,
        "exit_kind": exit_kind,
        "exit_reason": exit_reason,
        "cause_status": cause_status,
        "shutdown_intent": intent,
        "daemon_exception_report": self_report or {},
        "daemon_traceback": str((self_report or {}).get("traceback") or ""),
        "last_events": last_events,
        "last_event": last_events[-1] if last_events else {},
        "last_lifecycle_event": last_events[-1] if last_events else {},
        "log_paths": {
            "events": events_path,
            "daemon_console": str(DAEMON_LOG_PATH),
            "watch_log": str(WATCH_LOG_PATH),
        },
        "crash_artifacts": crash_artifacts,
        "watch_log_tail": _watch_log_tail(),
        "daemon_console_tail": _read_text_tail(DAEMON_LOG_PATH, 40),
    }
    _publish_exit_artifact(f"daemon-{int(pid)}", report,
                           LAST_DEV_LOOP_EXIT_PATH)
    append_journal_event(events_path, "dev-loop.watcher.daemon-exited",
                         report, f"DEV-LOOP EXIT: {classification}")
    log(f"DEV-LOOP EXIT: pid={pid} code="
        f"{exit_code if exit_code is not None else 'unavailable'} "
        f"{exit_code_hex} · {classification} · "
        f"report={report.get('report_path')}")
    return report


def observe_daemon_exits(run: dict) -> None:
    for pid, process in list(_WATCHED_DAEMONS.items()):
        exit_code = process.poll()
        if exit_code is None or pid in _REPORTED_DAEMON_EXITS:
            continue
        _REPORTED_DAEMON_EXITS.add(pid)
        _emit_daemon_exit_report(run, pid, exit_code, "watchdog")
        del _WATCHED_DAEMONS[pid]
    previous = read_json(WATCH_STATE_PATH) or {}
    try:
        previous_pid = int(previous.get("last_daemon_pid") or 0)
    except (TypeError, ValueError):
        previous_pid = 0
    if (previous_pid and previous_pid not in _WATCHED_DAEMONS
            and previous_pid not in _REPORTED_DAEMON_EXITS
            and not pid_alive(previous_pid)):
        _REPORTED_DAEMON_EXITS.add(previous_pid)
        if _existing_daemon_report(previous_pid):
            # A prior watcher/daemon already recorded this exit; do not
            # duplicate it or downgrade it after a watcher restart.
            return
        _emit_daemon_exit_report(
            run, previous_pid, None, "watchdog-reconcile", disappeared=True)


def script_sha256() -> str:
    try:
        digest = hashlib.sha256()
        sources = [DEV_LOOP_SCRIPT, ROOT / "devscripts" / "process_identity.py",
                   *sorted((ROOT / "devscripts" / "dev_loop").glob("*.py"),
                           key=lambda path: path.name)]
        for source in sources:
            digest.update(source.name.encode("utf-8"))
            digest.update(b"\0")
            digest.update(source.read_bytes())
            digest.update(b"\0")
        return digest.hexdigest()
    except OSError:
        return ""


def pid_alive(pid: int) -> bool:
    """Cross-platform liveness that never signals the target process."""
    return _process_pid_alive(pid)


def lock_pid() -> int:
    try:
        return int(LOCK_PATH.read_text(encoding="ascii").strip() or "0")
    except (OSError, ValueError):
        return 0


def probe_daemon_health(current: dict,
                        timeout: float = HEALTH_PROBE_TIMEOUT_SECONDS) -> dict:
    """Constant-time authenticated health probe with phase diagnostics."""
    port = current.get("control_port")
    token = current.get("control_token")
    result = {
        "ok": False,
        "action": "health",
        "phase": "precheck",
        "elapsed_ms": 0.0,
        "error": "",
        "response_bytes": 0,
        "daemon_pid": 0,
        "expected_pid": 0,
        "health": {},
        "checked_utc": utc_now(),
    }
    started = time.perf_counter()
    phase = "precheck"
    try:
        if not port or not token:
            result["error"] = "no control endpoint/token in state.json"
            return result
        phase = "connect"
        with socket.create_connection(
                ("127.0.0.1", int(port)),
                timeout=max(0.1, float(timeout))) as connection:
            phase = "send"
            payload = {"token": token, "action": "health",
                       "request_id": f"health-{uuid.uuid4().hex[:8]}"}
            connection.sendall((json.dumps(payload) + "\n").encode("utf-8"))
            phase = "receive"
            raw = connection.recv(65536)
            result["response_bytes"] = len(raw or b"")
            if not raw:
                result["error"] = "empty health response"
                return result
            phase = "decode"
            response = json.loads(raw.decode("utf-8"))
        if not isinstance(response, dict) or not response.get("accepted"):
            phase = "auth"
            result["error"] = (
                f"health request rejected: {str((response or {}).get('error') or 'unknown')}"
                if isinstance(response, dict) else "health response is not an object")
            return result
        health = response.get("health")
        if not isinstance(health, dict):
            # Compatibility with an older daemon that only answers status.
            state = response.get("state")
            if isinstance(state, dict):
                health = {
                    "daemon_pid": state.get("daemon_pid"),
                    "loop_heartbeat_utc": state.get("updated_at"),
                    "heartbeat_age_ms": state.get("heartbeat_age_ms"),
                    "last_status_read_error": state.get("last_status_read_error", ""),
                    "legacy_status_response": True,
                }
            else:
                result["error"] = "health response missing health object"
                return result
        phase = "complete"
        try:
            daemon_pid = int(health.get("daemon_pid") or 0)
        except (TypeError, ValueError):
            daemon_pid = 0
        result["health"] = health
        result["daemon_pid"] = daemon_pid
        result["ok"] = True
    except socket.timeout as error:
        result["error"] = f"socket timeout: {error}"
    except json.JSONDecodeError as error:
        phase = "decode"
        result["error"] = f"JSONDecodeError: {error}"
    except (OSError, ValueError) as error:
        result["error"] = f"{type(error).__name__}: {error}"
    finally:
        result["phase"] = phase
        result["elapsed_ms"] = round(
            (time.perf_counter() - started) * 1000.0, 1)
        result["checked_utc"] = utc_now()
    return result


def probe_daemon_status(current: dict,
                        timeout: float = HEALTH_PROBE_TIMEOUT_SECONDS) -> dict | None:
    """Backward-compatible wrapper returning health/state on success."""
    result = probe_daemon_health(current, timeout=timeout)
    if not result.get("ok"):
        return None
    health = result.get("health")
    return health if isinstance(health, dict) else None


def _status_matches_pid(current: dict, pid: int) -> bool:
    global _LAST_HEALTH_SUCCESS_UTC
    result = probe_daemon_health(current)
    _LAST_HEALTH_PROBE.clear()
    _LAST_HEALTH_PROBE.update(result)
    response_pid = int(result.get("daemon_pid") or 0)
    if not result.get("ok"):
        result["expected_pid"] = int(pid)
        return False
    if response_pid != int(pid):
        result["ok"] = False
        result["phase"] = "identity"
        result["response_pid"] = response_pid
        result["expected_pid"] = int(pid)
        result["error"] = (
            f"daemon_pid_mismatch: response={response_pid} expected={int(pid)}")
        return False
    _LAST_HEALTH_SUCCESS_UTC = str(result.get("checked_utc") or utc_now())
    return True


def _adopt_daemon_lock(pid: int) -> bool:
    """Restore a missing/dead lock only after the caller authenticated this PID."""
    current = lock_pid()
    if current == int(pid):
        return True
    if current and pid_alive(current):
        return False
    if LOCK_PATH.exists():
        try:
            LOCK_PATH.unlink()
        except OSError:
            return False
    try:
        descriptor = os.open(str(LOCK_PATH), os.O_CREAT | os.O_EXCL | os.O_WRONLY)
    except FileExistsError:
        return lock_pid() == int(pid)
    try:
        os.write(descriptor, str(int(pid)).encode("ascii"))
    finally:
        os.close(descriptor)
    return lock_pid() == int(pid)


def _clear_lock_for_reused_pid(pid: int) -> bool:
    """Clear a live PID lock only after a successful scan excludes that daemon."""
    if lock_pid() != int(pid):
        return lock_pid() == 0
    try:
        candidates = checkout_dev_loop_processes(
            ROOT, Path(sys.executable).resolve().parent)
    except (OSError, RuntimeError):
        return False
    if any(int(item.get("pid") or 0) == int(pid) for item in candidates):
        return False
    try:
        if lock_pid() == int(pid):
            LOCK_PATH.unlink()
    except OSError:
        return False
    return lock_pid() != int(pid)


def _active_run_or_build(state: dict) -> bool:
    if (state.get("run_alive") or state.get("active_build_generation") is not None
            or state.get("build_status") in ("building", "starting")):
        return True
    if str(state.get("active_build_phase") or "").strip():
        return True
    game_build = state.get("game_build")
    if isinstance(game_build, dict) and game_build.get("status") == "building":
        return True
    verification = state.get("post_build_verification")
    if isinstance(verification, dict) and verification.get("status") in (
            "running", "starting"):
        return True
    instances = state.get("instances")
    return isinstance(instances, list) and any(
        isinstance(item, dict) and item.get("state") in
        {"starting", "online", "running"} for item in instances)


def _build_unresponsive_diagnostic(pid: int, failure_count: int, probe: dict,
                                   run: dict, reason: str) -> dict:
    """Write the actionable artifact for a failed authenticated health probe."""
    health = probe.get("health") if isinstance(probe.get("health"), dict) else {}
    current = read_json(CURRENT_RUN_PATH) or run or {}
    if not isinstance(current, dict):
        current = {}
    heartbeat = {
        key: health.get(key) for key in (
            "loop_heartbeat_utc", "heartbeat_age_ms", "pending_control_count",
            "build_status", "active_build_generation", "active_build_phase",
            "game_build_status", "game_build_generation",
            "post_build_verification", "last_status_read_error",
            "client_pids", "server_pid", "legacy_status_response",
        ) if key in health
    }
    if not heartbeat:
        heartbeat = {key: current.get(key) for key in (
            "updated_at", "build_status", "active_build_generation",
            "active_build_phase", "game_build", "client_pids", "server_pid",
            "run_alive", "daemon_script_hash") if key in current}
    heartbeat_age_ms = probe.get("heartbeat_age_ms")
    if heartbeat_age_ms is None:
        heartbeat_age_ms = _age_ms_since(heartbeat.get("loop_heartbeat_utc")
                                         or current.get("updated_at"))
    state_summary = {
        key: current.get(key) for key in (
            "run_id", "launch_mode", "build_status", "active_build_generation",
            "active_build_phase", "game_build", "run_alive", "server_pid",
            "client_pids", "client_ready", "server_ready", "message",
            "post_build_verification", "daemon_script_hash",
        ) if key in current
    }
    events_path = str(run.get("events_path") or current.get("events_path") or "")
    logs = {
        "daemon_console": str(DAEMON_LOG_PATH),
        "watch_log": str(WATCH_LOG_PATH),
        "events_path": events_path,
        "unresponsive_diagnostic": str(UNRESPONSIVE_DIAGNOSTIC_PATH),
    }
    console_tail = _read_text_tail(DAEMON_LOG_PATH, 40)
    watch_tail = _watch_log_tail(30)
    diagnostic = {
        "schema_version": 1,
        "observed_utc": utc_now(),
        "reason": str(reason or ""),
        "daemon_pid": int(pid or 0),
        "lock_pid": int(lock_pid() or 0),
        "consecutive_failures": int(failure_count),
        "probe": {
            "phase": probe.get("phase") or "",
            "elapsed_ms": probe.get("elapsed_ms"),
            "error": probe.get("error") or "",
            "response_bytes": probe.get("response_bytes"),
            "daemon_pid": probe.get("daemon_pid"),
            "expected_pid": probe.get("expected_pid"),
            "checked_utc": probe.get("checked_utc"),
        },
        "probe_phase": probe.get("phase") or "",
        "elapsed_ms": probe.get("elapsed_ms"),
        "error": probe.get("error") or "",
        "response_bytes": probe.get("response_bytes"),
        "heartbeat": heartbeat,
        "heartbeat_age_ms": heartbeat_age_ms,
        "last_success_utc": _LAST_HEALTH_SUCCESS_UTC,
        "last_success_age_ms": _age_ms_since(_LAST_HEALTH_SUCCESS_UTC),
        "latest_state": state_summary,
        "daemon_identity": {
            "daemon_pid": int(pid or 0),
            "lock_pid": int(lock_pid() or 0),
            "profile": current.get("profile") or "",
            "launch_mode": current.get("launch_mode") or "",
            "daemon_script_hash": current.get("daemon_script_hash") or "",
            "script_path": str(DEV_LOOP_SCRIPT),
            "role": "dev-loop-daemon",
        },
        "logs": logs,
        "log_tail": {
            "daemon_console": console_tail,
            "watch_log": watch_tail,
        },
        "diagnostic_path": str(UNRESPONSIVE_DIAGNOSTIC_PATH),
    }
    write_json_atomic(UNRESPONSIVE_DIAGNOSTIC_PATH, diagnostic)
    return diagnostic


def _write_health_state(status: str, pid: int, failures: int,
                        reason: str, events_path: str, *,
                        probe: dict | None = None,
                        diagnostic: dict | None = None) -> None:
    state = read_json(WATCH_STATE_PATH) or {}
    previous = (state.get("daemon_health"), state.get("daemon_health_pid"),
                state.get("daemon_health_reason"),
                int(state.get("daemon_health_failures") or 0))
    current = (status, int(pid or 0), str(reason or ""), int(failures))
    state.update({"daemon_health": status, "daemon_health_pid": int(pid or 0),
                  "daemon_health_failures": int(failures),
                  "daemon_health_reason": str(reason or ""),
                  "daemon_health_checked_utc": utc_now()})
    if probe:
        state["daemon_health_probe"] = {
            key: probe.get(key) for key in (
                "phase", "elapsed_ms", "error", "response_bytes",
                "daemon_pid", "expected_pid", "checked_utc")
        }
    if diagnostic:
        state["daemon_unresponsive_diagnostic"] = str(
            diagnostic.get("diagnostic_path") or UNRESPONSIVE_DIAGNOSTIC_PATH)
    write_json(WATCH_STATE_PATH, state)
    if previous != current:
        fields = {"status": status, "daemon_pid": int(pid or 0),
                  "consecutive_failures": int(failures), "reason": reason}
        if probe:
            fields.update({
                "probe_phase": probe.get("phase") or "",
                "elapsed_ms": probe.get("elapsed_ms"),
                "error": probe.get("error") or "",
                "response_bytes": probe.get("response_bytes"),
                "checked_utc": probe.get("checked_utc") or "",
            })
            health = probe.get("health") if isinstance(probe.get("health"), dict) else {}
            if isinstance(health, dict) and health:
                fields["heartbeat_age_ms"] = health.get("heartbeat_age_ms")
                fields["loop_heartbeat_utc"] = health.get("loop_heartbeat_utc")
                fields["health_probe_ok"] = bool(probe.get("ok"))
        if diagnostic:
            fields.update({
                "diagnostic_path": diagnostic.get("diagnostic_path"),
                "heartbeat_age_ms": diagnostic.get("heartbeat_age_ms"),
                "error": diagnostic.get("error") or probe.get("error") if probe else diagnostic.get("error"),
                "probe_phase": diagnostic.get("probe_phase"),
                "elapsed_ms": diagnostic.get("elapsed_ms"),
                "last_success_utc": diagnostic.get("last_success_utc"),
                "log_tail": (diagnostic.get("log_tail") or {}).get("daemon_console", [])[-5:],
            })
        if status in ("healthy", "adopted"):
            event = "dev-loop.watcher.health"
        elif status in ("stopped", "stopping"):
            event = "dev-loop.watcher.stop-respected"
        elif status == "unresponsive":
            event = "dev-loop.watcher.unresponsive"
        else:
            event = "dev-loop.watcher.recovery-blocked"
        append_journal_event(events_path, event, fields,
                             reason or f"dev-loop daemon health: {status}")
        if status not in ("healthy", "adopted", "stopped", "stopping"):
            extra = ""
            if diagnostic:
                extra = (f" phase={diagnostic.get('probe_phase')}"
                         f" elapsed_ms={diagnostic.get('elapsed_ms')}"
                         f" error={diagnostic.get('error')}"
                         f" diagnostic={diagnostic.get('diagnostic_path')}")
            log(f"VISIBLE ERROR: dev-loop daemon health={status} pid={pid} "
                f"failures={failures} reason={reason}{extra}")


def dashboard_required() -> bool:
    value = read_json(DASHBOARD_POLICY_PATH)
    return bool(value.get("required", True)) if isinstance(value, dict) else True


def dashboard_present() -> bool:
    try:
        pid = int(DASHBOARD_LOCK_PATH.read_text(encoding="ascii").strip() or "0")
    except (OSError, ValueError):
        return False
    return bool(pid and pid_alive(pid))


def ensure_dashboard_presence(profile: str, launch_mode, visibility: str) -> None:
    if not dashboard_required() or dashboard_present():
        return
    args = [sys.executable, str(DEV_LOOP_SCRIPT), "--ensure-dashboard",
            "--profile", str(profile)]
    if launch_mode is not None:
        args += ["--launch-mode", str(launch_mode)]
    try:
        subprocess.Popen(
            args, cwd=str(ROOT), stdout=subprocess.DEVNULL,
            stderr=subprocess.DEVNULL,
            creationflags=getattr(subprocess, "CREATE_NO_WINDOW", 0))
    except OSError as error:
        log(f"unable to ensure dashboard: {error}")


def append_journal_event(events_path: str, event: str, fields: dict, reason: str) -> None:
    if not events_path:
        return
    record = {
        "category": "GENERAL",
        "event": event,
        "event_id": f"WATCHER_{uuid.uuid4().hex[:12]}",
        "fields": fields,
        "level": "IMPORTANT",
        "process": "dev-loop-watch",
        "process_role": "dev-loop-watcher",
        "pid": os.getpid(),
        "reason": reason,
        "wall_time": utc_now(),
    }
    try:
        with open(events_path, "a", encoding="utf-8", newline="\n") as journal:
            journal.write(json.dumps(record, separators=(",", ":")) + "\n")
    except OSError as error:
        log(f"unable to append journal event {event}: {error}")


def current_events_path() -> str:
    run = read_json(CURRENT_RUN_PATH) or {}
    return str(run.get("events_path") or "")


def stop_intent() -> dict | None:
    value = read_json(STOP_INTENT_PATH)
    return value if isinstance(value, dict) else None


def start_daemon(profile: str, launch_mode: str, visibility: str) -> int:
    # --daemon marks this as the build/game/control owner; the role marker keeps
    # Task Manager's Command Line column unambiguous (the image name stays
    # python.exe).
    args = [sys.executable, str(DEV_LOOP_SCRIPT), "--daemon",
            "--dev-loop-role=daemon", "--profile", profile,
            "--launch-mode", str(launch_mode)]
    args.append("--visible" if visibility == "visible" else "--headless")
    creationflags = 0
    startupinfo = hidden_startupinfo()
    if os.name == "nt":
        creationflags = (hidden_creationflags()
                         | getattr(subprocess, "CREATE_NEW_PROCESS_GROUP", 0))
    sink = None
    try:
        DEV_ROOT.mkdir(parents=True, exist_ok=True)
        sink = open(DAEMON_LOG_PATH, "a", encoding="utf-8")
        process = subprocess.Popen(
            args, cwd=str(ROOT), stdout=sink,
            stderr=subprocess.STDOUT, creationflags=creationflags,
            startupinfo=startupinfo, close_fds=True)
    except OSError as error:
        log(f"VISIBLE ERROR: unable to start dev-loop daemon: {error}")
        return 0
    finally:
        # The child owns its inherited handle; the watcher must not keep it.
        if sink is not None:
            sink.close()
    _WATCHED_DAEMONS[process.pid] = process
    return process.pid


def request_stop(port: int, token: str, preserve_clients: bool = False) -> None:
    if not port or not token:
        return
    try:
        with socket.create_connection(("127.0.0.1", int(port)), timeout=5.0) as connection:
            payload = {"token": token, "action": "stop",
                       "request_id": f"watch-{uuid.uuid4().hex[:8]}",
                       "preserve_clients": preserve_clients}
            connection.sendall((json.dumps(payload) + "\n").encode("utf-8"))
            connection.recv(65536)
    except (OSError, ValueError, json.JSONDecodeError) as error:
        log(f"stop request not delivered ({error}); will clear lock if PID is dead")


def wait_for_exit(pid: int, timeout: float) -> bool:
    deadline = time.time() + timeout
    while time.time() < deadline:
        if not pid_alive(pid):
            return True
        time.sleep(0.25)
    return not pid_alive(pid)


def _record_start_failure(reason: str, pid: int = 0) -> None:
    state = read_json(WATCH_STATE_PATH) or {}
    state.update({"daemon_health": "start_failed",
                  "daemon_health_pid": int(pid or 0),
                  "daemon_health_reason": str(reason),
                  "daemon_start_retry_after_epoch": time.time() + 30.0,
                  "daemon_health_updated_utc": utc_now()})
    write_json(WATCH_STATE_PATH, state)
    log(f"VISIBLE ERROR: dev-loop daemon start failed pid={pid}: {reason}; "
        "retrying in 30 seconds")


def _wait_for_authenticated_daemon(pid: int, timeout: float = 30.0) -> bool:
    deadline = time.monotonic() + max(0.0, float(timeout))
    while time.monotonic() < deadline:
        if lock_pid() != int(pid) or not pid_alive(pid):
            return False
        current = read_json(CURRENT_RUN_PATH) or {}
        if _status_matches_pid(current, pid):
            return True
        time.sleep(0.5)
    return False


def do_restart(profile: str, launch_mode: str, visibility: str, reason: str,
               old_pid: int, old_hash: str, force: bool) -> bool:
    run = read_json(CURRENT_RUN_PATH) or {}
    events_path = str(run.get("events_path") or "")
    port = int(run.get("control_port") or 0)
    token = str(run.get("control_token") or "")
    run_alive = bool(run.get("run_alive"))
    preserve_clients = bool(run_alive and run.get("client_handoff_supported"))
    policy_allows = allow_restart_while_game_running()
    build_state = dict(run, run_alive=False, instances=[])

    if _active_run_or_build(build_state):
        if getattr(do_restart, "_deferred_reason", "") != "build":
            log("source replacement deferred while a build or verification is active")
            do_restart._deferred_reason = "build"
        return False
    if run_alive and not force and (not policy_allows or not preserve_clients):
        reason_text = ("watcher behavior disabled" if not policy_allows
                       else "running daemon does not support client handoff")
        if getattr(do_restart, "_deferred_reason", "") != reason_text:
            append_journal_event(events_path, "dev-loop.watcher.source-change-deferred", {
                "reason": reason, "old_daemon_pid": old_pid, "old_script_hash": old_hash,
                "disk_script_hash": script_sha256(), "detail": reason_text,
            }, "source changed while a live run is present; deferring replacement")
            log(f"source change deferred while game is running: {reason_text}")
            do_restart._deferred_reason = reason_text
        return False

    do_restart._deferred_reason = ""
    current_pid = lock_pid()
    if current_pid and pid_alive(current_pid):
        request_stop(port, token, preserve_clients=preserve_clients)
        if not wait_for_exit(current_pid, 20.0):
            append_journal_event(events_path, "dev-loop.watcher.restart-failed", {
                "reason": reason, "stuck_daemon_pid": current_pid,
            }, "stale daemon did not exit; refusing to spawn a duplicate")
            log(f"VISIBLE ERROR: daemon PID {current_pid} did not exit; not starting a duplicate")
            return False
    # Clear a stale lock now that its owner is dead, so the new daemon starts
    # cleanly without the daemon's own stale-lock handling.
    stale = lock_pid()
    if stale and not pid_alive(stale):
        try:
            LOCK_PATH.unlink()
        except OSError:
            pass

    new_pid = start_daemon(profile, launch_mode, visibility)
    if not new_pid:
        append_journal_event(events_path, "dev-loop.watcher.restart-failed", {
            "reason": reason, "new_daemon_pid": 0,
        }, "unable to start a replacement dev-loop daemon")
        log("VISIBLE ERROR: failed to start a replacement dev-loop daemon")
        return False

    # Wait for the replacement to take the lock.
    deadline = time.time() + 30.0
    while time.time() < deadline:
        if lock_pid() and pid_alive(lock_pid()):
            break
        time.sleep(0.5)
    locked_pid = lock_pid()
    if not locked_pid or not pid_alive(locked_pid):
        _record_start_failure("replacement did not acquire the daemon lock", new_pid)
        return False
    if not _wait_for_authenticated_daemon(locked_pid, 30.0):
        _record_start_failure("replacement did not answer authenticated status",
                              locked_pid)
        return False
    new_hash = script_sha256()
    append_journal_event(current_events_path() or events_path,
                         "dev-loop.watcher.restarted", {
                             "reason": reason,
                             "old_daemon_pid": old_pid,
                             "new_daemon_pid": lock_pid() or new_pid,
                             "old_script_hash": old_hash,
                             "new_script_hash": new_hash,
                         }, "dev-loop daemon replaced by watcher")
    log(f"restarted dev-loop daemon: old_pid={old_pid} new_pid={lock_pid() or new_pid} "
        f"reason={reason}")
    state = read_json(WATCH_STATE_PATH) or {}
    state.update({
        "watcher_pid": os.getpid(),
        "last_daemon_pid": lock_pid() or new_pid,
        "last_script_hash": new_hash,
        "profile": profile,
        "launch_mode": str(launch_mode),
        "visibility": visibility,
        "restarts": int(state.get("restarts", 0)) + 1,
        "updated_at": utc_now(),
        "daemon_start_retry_after_epoch": 0,
        "daemon_health": "healthy",
        "daemon_health_pid": int(locked_pid),
        "daemon_health_failures": 0,
        "daemon_health_reason": "",
        "daemon_health_updated_utc": utc_now(),
    })
    write_json(WATCH_STATE_PATH, state)
    return True


def _replace_unresponsive_daemon(pid: int, candidate: dict | None,
                                 candidates: list[dict], run: dict,
                                 profile: str, launch_mode: str,
                                 visibility: str, running_hash: str) -> tuple[bool, str]:
    if _active_run_or_build(run):
        return False, "active game run or build; preserved"
    if len(candidates) != 1 or not candidate or int(candidate.get("pid") or 0) != int(pid):
        return False, "daemon identity is ambiguous; preserved"
    stopped, detail = terminate_verified_dev_loop(
        pid, ROOT, Path(sys.executable).resolve().parent)
    if not stopped:
        return False, detail
    if lock_pid() == int(pid):
        try:
            LOCK_PATH.unlink()
        except OSError as error:
            return False, f"stopped daemon but could not clear its lock: {error}"
    log(f"verified unresponsive checkout daemon stopped pid={pid}")
    if not do_restart(profile, launch_mode, visibility,
                      "control-unresponsive", pid, running_hash, force=True):
        return False, "replacement process could not be started"
    deadline = time.monotonic() + 30.0
    while time.monotonic() < deadline:
        current = read_json(CURRENT_RUN_PATH) or {}
        replacement_pid = lock_pid()
        if (replacement_pid and pid_alive(replacement_pid)
                and _status_matches_pid(current, replacement_pid)):
            return True, "replacement daemon authenticated and ready"
        time.sleep(0.5)
    return False, "replacement did not pass authenticated health within 30 seconds"


def _reconcile_daemon(profile: str, launch_mode: str, visibility: str,
                      run: dict, running_hash: str,
                      failure_pid: int, failure_count: int) -> tuple[int, int]:
    """Adopt one healthy daemon, start one absent daemon, or repair safely."""
    pid = lock_pid()
    alive = bool(pid and pid_alive(pid))
    try:
        candidates = checkout_dev_loop_processes(
            ROOT, Path(sys.executable).resolve().parent)
    except (OSError, RuntimeError) as error:
        _write_health_state("unknown", pid, failure_count,
                            f"process scan failed: {error}",
                            str(run.get("events_path") or ""))
        return failure_pid, failure_count
    reason = "authenticated health probe failed"

    locked_candidate = next((item for item in candidates
                             if int(item.get("pid") or 0) == int(pid)), None)
    if alive and not locked_candidate:
        if not _clear_lock_for_reused_pid(pid):
            _write_health_state("blocked", pid, failure_count,
                                "live lock PID is not a verified checkout daemon",
                                str(run.get("events_path") or ""))
            return failure_pid, failure_count
        pid = 0
        alive = False

    if alive and _status_matches_pid(run, pid):
        _write_health_state(
            "healthy", pid, 0, "", str(run.get("events_path") or ""),
            probe=dict(_LAST_HEALTH_PROBE) or None)
        return 0, 0

    if not alive:
        if len(candidates) == 0:
            _write_health_state("absent", 0, 0, "no checkout daemon process",
                                str(run.get("events_path") or ""))
            watcher_state = read_json(WATCH_STATE_PATH) or {}
            retry_after = float(watcher_state.get(
                "daemon_start_retry_after_epoch") or 0)
            if time.time() < retry_after:
                return 0, 0
            do_restart(profile, launch_mode, visibility, "daemon-not-alive",
                       pid, running_hash, force=True)
            return 0, 0
        if len(candidates) > 1:
            _write_health_state("duplicate", 0, 0,
                                f"{len(candidates)} matching checkout daemons",
                                str(run.get("events_path") or ""))
            return 0, 0
        pid = int(candidates[0].get("pid") or 0)
        if pid and _status_matches_pid(run, pid):
            if _adopt_daemon_lock(pid):
                _write_health_state(
                    "adopted", pid, 0, "restored lock for responsive daemon",
                    str(run.get("events_path") or ""),
                    probe=dict(_LAST_HEALTH_PROBE) or None)
                return 0, 0
            _write_health_state("blocked", pid, 0,
                                "could not safely adopt daemon lock",
                                str(run.get("events_path") or ""))
            return 0, 0
    else:
        try:
            candidates = checkout_dev_loop_processes(
                ROOT, Path(sys.executable).resolve().parent)
        except (OSError, RuntimeError) as error:
            _write_health_state("unknown", pid, failure_count,
                                f"process scan failed: {error}",
                                str(run.get("events_path") or ""))
            return failure_pid, failure_count

    if int(failure_pid) != int(pid):
        failure_pid, failure_count = int(pid), 0
    failure_count += 1
    probe = dict(_LAST_HEALTH_PROBE) if _LAST_HEALTH_PROBE else {
        "ok": False, "phase": "probe", "elapsed_ms": None,
        "error": reason, "response_bytes": 0, "daemon_pid": 0,
        "checked_utc": utc_now(), "health": {},
    }
    events_path = str(run.get("events_path") or "")
    diagnostic = _build_unresponsive_diagnostic(
        pid, failure_count, probe, run, reason)
    _write_health_state(
        "unresponsive", pid, failure_count, reason, events_path,
        probe=probe, diagnostic=diagnostic)
    if failure_count < 3:
        return failure_pid, failure_count

    candidate = next((item for item in candidates
                      if int(item.get("pid") or 0) == int(pid)), None)
    repaired, detail = _replace_unresponsive_daemon(
        pid, candidate, candidates, run, profile, launch_mode, visibility,
        running_hash)
    _write_health_state(
        "healthy" if repaired else "blocked", pid,
        0 if repaired else failure_count, detail, events_path,
        probe=dict(_LAST_HEALTH_PROBE) or probe)
    return (0, 0) if repaired else (failure_pid, failure_count)


def acquire_watch_lock() -> bool:
    DEV_ROOT.mkdir(parents=True, exist_ok=True)
    try:
        descriptor = os.open(str(WATCH_LOCK_PATH), os.O_CREAT | os.O_EXCL | os.O_WRONLY)
    except FileExistsError:
        owner = lock_pid_file(WATCH_LOCK_PATH)
        if owner == os.getpid():
            return True
        if owner and pid_alive(owner):
            log(f"another watcher is already running (PID {owner}); exiting")
            return False
        try:
            WATCH_LOCK_PATH.unlink()
        except OSError as error:
            log(f"VISIBLE ERROR: stale watcher lock not removable: {error}")
            return False
        return acquire_watch_lock()
    os.write(descriptor, str(os.getpid()).encode("ascii"))
    os.close(descriptor)
    return True


def lock_pid_file(path: Path) -> int:
    try:
        return int(path.read_text(encoding="ascii").strip() or "0")
    except (OSError, ValueError):
        return 0


def release_watch_lock() -> None:
    try:
        if lock_pid_file(WATCH_LOCK_PATH) == os.getpid():
            WATCH_LOCK_PATH.unlink()
    except OSError:
        pass


def run_watch(args: argparse.Namespace) -> int:
    if not acquire_watch_lock():
        return 1
    profile = args.profile
    launch_mode = args.launch_mode
    visibility = args.visibility
    # Adopt the last-used launch configuration if the caller did not override.
    run = read_json(CURRENT_RUN_PATH) or {}
    if args.profile == "npc-navigation" and run.get("profile"):
        profile = str(run.get("profile"))
    if args.launch_mode is None and run.get("launch_mode"):
        launch_mode = str(run.get("launch_mode"))
    if args.visibility is None and run.get("launch_visibility"):
        visibility = str(run.get("launch_visibility"))
    launch_mode = str(launch_mode if launch_mode is not None else "1")
    visibility = str(visibility or "visible")

    state = read_json(WATCH_STATE_PATH) or {}
    state.update({"watcher_pid": os.getpid(), "profile": profile,
                  "launch_mode": launch_mode, "visibility": visibility,
                  "started_at": utc_now(), "restarts": int(state.get("restarts", 0))})
    write_json(WATCH_STATE_PATH, state)
    append_journal_event(current_events_path(), "dev-loop.watcher.started", {
        "watcher_pid": os.getpid(), "profile": profile,
        "launch_mode": launch_mode, "visibility": visibility,
        "script_hash": script_sha256(),
    }, "dev-loop watcher started; keeping exactly one daemon alive")
    log(f"watcher started pid={os.getpid()} profile={profile} mode={launch_mode} "
        f"visibility={visibility}")

    deferred_hash = ""
    respected_intent = ""
    failed_daemon_pid = 0
    failed_health_probes = 0
    try:
        while True:
            run = read_json(CURRENT_RUN_PATH) or {}
            events_path = str(run.get("events_path") or "")
            observe_managed_clients(run)
            observe_daemon_exits(run)
            disk_hash = script_sha256()
            running_hash = str(run.get("daemon_script_hash") or "")
            current_pid = lock_pid()
            intent = stop_intent()
            daemon_alive = bool(current_pid and pid_alive(current_pid))
            if intent is not None:
                # Explicit shutdown remains authoritative over auto-recovery.
                if respected_intent != intent.get("requested_at"):
                    respected_intent = str(intent.get("requested_at") or "")
                    if not daemon_alive:
                        append_journal_event(events_path, "dev-loop.watcher.stop-respected", {
                            "reason": "explicit-shutdown",
                            "intent_reason": intent.get("reason"),
                            "requested_at": intent.get("requested_at"),
                        }, "explicit dev-loop shutdown honored; watchdog will not restart")
                        log("explicit dev-loop shutdown honored; watcher will not restart")
                deferred_hash = ""
                _write_health_state("stopping" if daemon_alive else "stopped",
                                    current_pid, 0,
                                    "explicit stop intent", events_path)
            else:
                respected_intent = ""
                failed_daemon_pid, failed_health_probes = _reconcile_daemon(
                    profile, launch_mode, visibility, run, running_hash,
                    failed_daemon_pid, failed_health_probes)
                health = read_json(WATCH_STATE_PATH) or {}
                if (health.get("daemon_health") in ("healthy", "adopted")
                        and running_hash and disk_hash
                        and running_hash != disk_hash):
                    if deferred_hash != disk_hash:
                        deferred_hash = disk_hash
                        log(f"on-disk dev-loop.py hash {disk_hash[:12]} differs from running "
                            f"{running_hash[:12]}")
                    do_restart(profile, launch_mode, visibility, "source-hash-changed",
                               lock_pid(), running_hash,
                               force=args.force_source_change)
                else:
                    deferred_hash = ""

            ensure_dashboard_presence(profile, launch_mode, visibility)

            if args.once:
                return 0
            time.sleep(max(1.0, float(args.interval)))
    except KeyboardInterrupt:
        log("watcher interrupted; releasing watch lock")
        return 0
    finally:
        release_watch_lock()


def main() -> int:
    parser = argparse.ArgumentParser(description="Always-on MiMITA dev-loop watcher")
    parser.add_argument("--profile", default="npc-navigation")
    parser.add_argument("--launch-mode", default=None)
    parser.add_argument("--visible", dest="visibility", action="store_const",
                        const="visible", default=None)
    parser.add_argument("--headless", dest="visibility", action="store_const",
                        const="headless")
    parser.add_argument("--interval", default=5.0, type=float,
                        help="seconds between checks (default 5)")
    parser.add_argument("--force-source-change", action="store_true",
                        help="replace a daemon whose script hash changed even while a run is live")
    parser.add_argument("--once", action="store_true",
                        help="run a single check and exit (for testing)")
    parser.add_argument("--dev-loop-role", default="watchdog",
                        choices=("", "watchdog", "daemon", "dashboard"),
                        help="stable role marker recorded in the process command line")
    args = parser.parse_args()
    return run_watch(args)


if __name__ == "__main__":
    raise SystemExit(main())
