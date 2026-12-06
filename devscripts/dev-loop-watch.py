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
DASHBOARD_POLICY_PATH = DEV_ROOT / "dashboard-policy.json"
DASHBOARD_LOCK_PATH = DEV_ROOT / "dev-loop-dashboard.lock"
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
    report = {
        "schema_version": 1,
        "role": "client",
        "instance_id": str(instance.get("instance_id") or "client"),
        "run_id": run_id,
        "pid": pid,
        "executable": str(instance.get("executable") or ""),
        "journal_path": journal,
        "observed_utc": utc_now(),
        "observed_by": observed_by,
        "exit_code": exit_code,
        "exit_code_hex": (f"0x{int(exit_code) & 0xFFFFFFFF:08X}"
                           if exit_code is not None else ""),
        "classification": classification,
        "exit_kind": exit_kind,
        "cause_status": "unknown",
        "identity_detail": identity_detail,
        "last_events": last_events,
        "last_event": last_events[-1] if last_events else {},
        "crash_artifacts": _crash_artifacts(run_id, pid),
    }
    write_json_atomic(LAST_GAME_CLIENT_EXIT_PATH, report)
    events_path = str(run.get("events_path") or current_events_path())
    append_journal_event(events_path, "dev-loop.instance.exited", report,
                         f"GAME CLIENT EXIT: {classification}")
    last_event = report["last_event"].get("event") or "no client event available"
    log(f"GAME CLIENT EXIT: {report['instance_id']} pid={pid} "
        f"code={exit_code if exit_code is not None else 'unavailable'} "
        f"{report['exit_code_hex'] or ''} · {classification} · "
        f"last client event={last_event} · report={LAST_GAME_CLIENT_EXIT_PATH}")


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


def observe_daemon_exits(run: dict) -> None:
    run_id = str(run.get("run_id") or "")
    for pid, process in list(_WATCHED_DAEMONS.items()):
        exit_code = process.poll()
        if exit_code is None or pid in _REPORTED_DAEMON_EXITS:
            continue
        _REPORTED_DAEMON_EXITS.add(pid)
        intent = stop_intent()
        classification, exit_kind = _exit_classification(exit_code)
        report = {
            "schema_version": 1,
            "role": "dev-loop-daemon",
            "run_id": run_id,
            "pid": pid,
            "observed_utc": utc_now(),
            "exit_code": exit_code,
            "exit_code_hex": f"0x{int(exit_code) & 0xFFFFFFFF:08X}",
            "classification": classification,
            "exit_kind": exit_kind,
            "shutdown_intent": intent,
            "cause_status": "unknown",
            "watch_log_tail": _watch_log_tail(),
        }
        write_json_atomic(LAST_DEV_LOOP_EXIT_PATH, report)
        append_journal_event(str(run.get("events_path") or ""),
                             "dev-loop.watcher.daemon-exited", report,
                             f"DEV-LOOP EXIT: {classification}")
        log(f"DEV-LOOP EXIT: pid={pid} code={exit_code} "
            f"0x{int(exit_code) & 0xFFFFFFFF:08X} · {classification} · "
            f"report={LAST_DEV_LOOP_EXIT_PATH}")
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
        report = {
            "schema_version": 1,
            "role": "dev-loop-daemon",
            "run_id": run_id,
            "pid": previous_pid,
            "observed_utc": utc_now(),
            "exit_code": None,
            "exit_code_hex": "",
            "classification": "daemon process disappeared; exit code unavailable",
            "exit_kind": "unknown",
            "cause_status": "unknown",
            "watch_log_tail": _watch_log_tail(),
        }
        write_json_atomic(LAST_DEV_LOOP_EXIT_PATH, report)
        append_journal_event(str(run.get("events_path") or ""),
                             "dev-loop.watcher.daemon-exited", report,
                             "DEV-LOOP EXIT: process disappeared; exit code unavailable")
        log(f"DEV-LOOP EXIT: pid={previous_pid} exit code unavailable; "
            f"report={LAST_DEV_LOOP_EXIT_PATH}")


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


def probe_daemon_status(current: dict, timeout: float = 1.0) -> dict | None:
    """Use the existing authenticated status action as the daemon health probe."""
    port = current.get("control_port")
    token = current.get("control_token")
    if not port or not token:
        return None
    try:
        with socket.create_connection(("127.0.0.1", int(port)),
                                      timeout=max(0.1, float(timeout))) as connection:
            payload = {"token": token, "action": "status",
                       "request_id": f"health-{uuid.uuid4().hex[:8]}"}
            connection.sendall((json.dumps(payload) + "\n").encode("utf-8"))
            response = json.loads(connection.recv(65536).decode("utf-8"))
    except (OSError, ValueError, json.JSONDecodeError):
        return None
    state = response.get("state") if isinstance(response, dict) else None
    return state if response.get("accepted") and isinstance(state, dict) else None


def _status_matches_pid(current: dict, pid: int) -> bool:
    state = probe_daemon_status(current)
    return bool(state and int(state.get("daemon_pid") or 0) == int(pid))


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
    instances = state.get("instances")
    return isinstance(instances, list) and any(
        isinstance(item, dict) and item.get("state") in
        {"starting", "online", "running"} for item in instances)


def _write_health_state(status: str, pid: int, failures: int,
                        reason: str, events_path: str) -> None:
    state = read_json(WATCH_STATE_PATH) or {}
    previous = (state.get("daemon_health"), state.get("daemon_health_pid"),
                state.get("daemon_health_reason"))
    current = (status, int(pid or 0), str(reason or ""))
    state.update({"daemon_health": status, "daemon_health_pid": int(pid or 0),
                  "daemon_health_failures": int(failures),
                  "daemon_health_reason": str(reason or ""),
                  "daemon_health_checked_utc": utc_now()})
    write_json(WATCH_STATE_PATH, state)
    if previous != current:
        fields = {"status": status, "daemon_pid": int(pid or 0),
                  "consecutive_failures": int(failures), "reason": reason}
        if status in ("healthy", "adopted"):
            event = "dev-loop.watcher.health"
        elif status in ("stopped", "stopping"):
            event = "dev-loop.watcher.stop-respected"
        else:
            event = "dev-loop.watcher.recovery-blocked"
        append_journal_event(events_path, event, fields,
                             reason or f"dev-loop daemon health: {status}")
        if status not in ("healthy", "adopted", "stopped", "stopping"):
            log(f"VISIBLE ERROR: dev-loop daemon health={status} pid={pid} "
                f"failures={failures} reason={reason}")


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
    if os.name == "nt":
        creationflags = (getattr(subprocess, "DETACHED_PROCESS", 0)
                         | getattr(subprocess, "CREATE_NEW_PROCESS_GROUP", 0))
    sink = None
    try:
        DEV_ROOT.mkdir(parents=True, exist_ok=True)
        sink = open(DAEMON_LOG_PATH, "a", encoding="utf-8")
        process = subprocess.Popen(
            args, cwd=str(ROOT), stdout=sink,
            stderr=subprocess.STDOUT, creationflags=creationflags,
            close_fds=True)
    except OSError as error:
        log(f"VISIBLE ERROR: unable to start dev-loop daemon: {error}")
        return 0
    finally:
        # The child owns its inherited handle; the watcher must not keep it.
        if sink is not None:
            sink.close()
    _WATCHED_DAEMONS[process.pid] = process
    return process.pid


def request_stop(port: int, token: str) -> None:
    if not port or not token:
        return
    try:
        with socket.create_connection(("127.0.0.1", int(port)), timeout=5.0) as connection:
            payload = {"token": token, "action": "stop",
                       "request_id": f"watch-{uuid.uuid4().hex[:8]}"}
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

    if run_alive and not force:
        append_journal_event(events_path, "dev-loop.watcher.source-change-deferred", {
            "reason": reason, "old_daemon_pid": old_pid, "old_script_hash": old_hash,
            "disk_script_hash": script_sha256(),
        }, "source changed while a live run is present; deferring replacement")
        log("source change detected but a live run is present; deferring "
            "(pass --force-source-change to replace)")
        return False

    current_pid = lock_pid()
    if current_pid and pid_alive(current_pid):
        request_stop(port, token)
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
    reason = "authenticated status request failed"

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
        _write_health_state("healthy", pid, 0, "", str(run.get("events_path") or ""))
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
                _write_health_state("adopted", pid, 0,
                                    "restored lock for responsive daemon",
                                    str(run.get("events_path") or ""))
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
    _write_health_state("unresponsive", pid, failure_count, reason,
                        str(run.get("events_path") or ""))
    if failure_count < 3:
        return failure_pid, failure_count

    candidate = next((item for item in candidates
                      if int(item.get("pid") or 0) == int(pid)), None)
    repaired, detail = _replace_unresponsive_daemon(
        pid, candidate, candidates, run, profile, launch_mode, visibility,
        running_hash)
    _write_health_state("healthy" if repaired else "blocked", pid,
                        0 if repaired else failure_count, detail,
                        str(run.get("events_path") or ""))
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
