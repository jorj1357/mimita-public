"""Verify dev-loop script jobs, hidden process trees, and launcher boundaries.

Evidence is captured by one visible-window watcher across:
1. a nested plain-Python probe run as a dev-loop-owned job (stays windowless),
2. stopping a running nested job (owned tree is terminated and tracked),
3. prove_launcher_local.py run as a dev-loop-owned job against the built launcher.
"""

from __future__ import annotations

import argparse
import ctypes
import ctypes.wintypes as wt
import datetime
import json
import os
import re
import subprocess
import sys
import threading
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
DEV_LOOP = ROOT / "devscripts" / "dev-loop.py"
PROBE = ROOT / "devscripts" / "quality" / "job_nested_probe.py"
PROVE_LAUNCHER = ROOT / "devscripts" / "quality" / "prove_launcher_local.py"
CONSOLE_CLASSES = {
    "CASCADIA_HOSTING_WINDOW_CLASS",
    "PseudoConsoleWindow",
    "ConsoleWindowClass",
}


def utc_now() -> str:
    return datetime.datetime.now(datetime.timezone.utc).isoformat(
        timespec="milliseconds").replace("+00:00", "Z")


def pid_alive(pid: int) -> bool:
    if pid <= 0:
        return False
    if os.name != "nt":
        try:
            os.kill(pid, 0)
            return True
        except OSError:
            return False
    kernel32 = ctypes.WinDLL("kernel32", use_last_error=True)
    kernel32.OpenProcess.argtypes = [ctypes.c_ulong, ctypes.c_int, ctypes.c_ulong]
    kernel32.OpenProcess.restype = ctypes.c_void_p
    kernel32.GetExitCodeProcess.argtypes = [
        ctypes.c_void_p, ctypes.POINTER(ctypes.c_ulong)]
    kernel32.GetExitCodeProcess.restype = ctypes.c_int
    kernel32.CloseHandle.argtypes = [ctypes.c_void_p]
    handle = kernel32.OpenProcess(0x1400, 0, int(pid))
    if not handle:
        return False
    try:
        code = ctypes.c_ulong(0)
        if not kernel32.GetExitCodeProcess(handle, ctypes.byref(code)):
            return False
        return code.value == 259
    finally:
        kernel32.CloseHandle(handle)


def visible_windows() -> dict[int, dict]:
    if os.name != "nt":
        return {}
    user32 = ctypes.windll.user32
    rows: dict[int, dict] = {}
    enum_proc = ctypes.WINFUNCTYPE(ctypes.c_bool, wt.HWND, wt.LPARAM)

    def callback(hwnd, _lparam):
        if not user32.IsWindowVisible(hwnd):
            return True
        length = user32.GetWindowTextLengthW(hwnd)
        title = ctypes.create_unicode_buffer(length + 1)
        user32.GetWindowTextW(hwnd, title, length + 1)
        cls = ctypes.create_unicode_buffer(256)
        user32.GetClassNameW(hwnd, cls, 256)
        pid = wt.DWORD()
        user32.GetWindowThreadProcessId(hwnd, ctypes.byref(pid))
        rows[int(hwnd)] = {
            "hwnd": int(hwnd),
            "class": cls.value,
            "title": title.value,
            "pid": int(pid.value),
        }
        return True

    user32.EnumWindows(enum_proc(callback), 0)
    return rows


class WindowWatcher:
    def __init__(self, interval: float = 0.015) -> None:
        self.interval = interval
        self.stop_event = threading.Event()
        self.seen = visible_windows()
        self.new_windows: list[dict] = []
        self.samples = 0
        self.thread: threading.Thread | None = None

    def start(self) -> None:
        self.thread = threading.Thread(target=self._run, name="visible-window-watcher",
                                       daemon=True)
        self.thread.start()

    def _run(self) -> None:
        while not self.stop_event.is_set():
            current = visible_windows()
            self.samples += 1
            for hwnd, row in current.items():
                if hwnd not in self.seen:
                    self.seen[hwnd] = row
                    self.new_windows.append({**row, "first_seen_utc": utc_now()})
            time.sleep(self.interval)

    def stop(self) -> dict:
        self.stop_event.set()
        if self.thread is not None:
            self.thread.join(timeout=3.0)
        console = [row for row in self.new_windows
                   if row.get("class") in CONSOLE_CLASSES]
        return {
            "samples": self.samples,
            "initial_window_count": len(self.seen) - len(self.new_windows),
            "new_visible_windows": list(self.new_windows),
            "new_console_windows": console,
        }


def _hidden_kwargs() -> dict:
    if os.name != "nt":
        return {}
    startupinfo = subprocess.STARTUPINFO()
    startupinfo.dwFlags |= subprocess.STARTF_USESHOWWINDOW
    startupinfo.wShowWindow = subprocess.SW_HIDE
    return {
        "creationflags": getattr(subprocess, "CREATE_NO_WINDOW", 0),
        "startupinfo": startupinfo,
    }


def run_cli(args: list[str], timeout: float = 180.0) -> subprocess.CompletedProcess:
    return subprocess.run(
        [sys.executable, str(DEV_LOOP), *args],
        cwd=str(ROOT), capture_output=True, text=True, encoding="utf-8",
        errors="replace", timeout=timeout, **_hidden_kwargs())


def job_record(job_id: str) -> dict:
    completed = run_cli(["--job-status", job_id, "--json"], timeout=30.0)
    if completed.returncode != 0:
        raise RuntimeError(f"job-status failed: {completed.stderr.strip()}")
    return json.loads(completed.stdout)


def parse_job_id(text: str) -> str:
    match = re.search(r"\[DEV JOB\]\s+id=(job-[A-Za-z0-9_.-]+)", text)
    if not match:
        raise RuntimeError(f"job id missing from output: {text[:500]}")
    return match.group(1)


def parse_role_pids(lines: list[str]) -> dict[str, int]:
    found = {}
    for line in lines:
        match = re.search(r"\b(ROOT|CHILD|GRANDCHILD)\s+pid=(\d+)", str(line))
        if match:
            found[match.group(1).lower()] = int(match.group(2))
    return found


def scenario_nested_chain() -> dict:
    watcher = WindowWatcher()
    watcher.start()
    try:
        completed = run_cli([
            "--job-owner", "verify-dev-loop-jobs",
            "--job-label", "nested-python-chain",
            "--job-run", "python", str(PROBE), "--mode", "chain", "--hold", "0.2",
        ], timeout=60.0)
    finally:
        window_report = watcher.stop()
    output = (completed.stdout or "") + (completed.stderr or "")
    job_id = parse_job_id(output) if completed.returncode == 0 else ""
    record = job_record(job_id) if job_id else {}
    lines = (completed.stdout or "").splitlines()
    pids = parse_role_pids(lines)
    gws = {}
    for line in lines:
        match = re.match(r"(ROOT|CHILD|GRANDCHILD)\b.*\bgw=(-?\d+)", line)
        if match:
            gws[match.group(1).lower()] = int(match.group(2))
    log_path = Path(str(record.get("log_path") or ""))
    log_text = log_path.read_text(encoding="utf-8", errors="replace") if log_path.is_file() else ""
    events_paths = [ROOT / ".dev" / "script-jobs" / "events.jsonl"]
    try:
        current = json.loads((ROOT / ".dev" / "state.json").read_text(encoding="utf-8"))
        state_events = str(current.get("events_path") or "")
        if state_events:
            events_paths.append(Path(state_events))
    except (OSError, json.JSONDecodeError):
        pass
    events = []
    for events_path in events_paths:
        try:
            events.extend(
                json.loads(line) for line in
                events_path.read_text(encoding="utf-8", errors="replace").splitlines()
                if line.strip())
        except (OSError, json.JSONDecodeError):
            continue
    matching_events = [row for row in events if
                       (row.get("fields") or {}).get("job_id") == job_id]
    started_event = any(row.get("event") == "dev-loop.job.started"
                        for row in matching_events)
    finished_event = any(row.get("event") == "dev-loop.job.finished"
                         for row in matching_events)
    passed = (
        completed.returncode == 0 and
        len(pids) == 3 and
        all(value == 0 for value in gws.values()) and len(gws) == 3 and
        record.get("status") == "exited" and record.get("exit_code") == 0 and
        record.get("owner") == "verify-dev-loop-jobs" and
        bool(record.get("pid")) and bool(record.get("started_utc")) and
        bool(record.get("process_started_utc")) and bool(record.get("windows_job")) and
        "ROOT" in log_text and "CHILD" in log_text and "GRANDCHILD" in log_text and
        started_event and finished_event and
        not window_report["new_console_windows"]
    )
    return {
        "name": "nested_python_chain",
        "passed": passed,
        "returncode": completed.returncode,
        "job_id": job_id,
        "job": {key: record.get(key) for key in (
            "status", "exit_code", "pid", "owner", "started_utc",
            "process_started_utc", "windows_job", "log_path", "command_line")},
        "role_pids": pids,
        "console_window_handles": gws,
        "job_events": [row.get("event") for row in matching_events],
        "output": completed.stdout,
        "stderr": completed.stderr,
        "window_watcher": window_report,
    }


def scenario_exit_tracking() -> dict:
    completed = run_cli([
        "--job-owner", "verify-dev-loop-jobs",
        "--job-label", "exit-code-tracking",
        "--job-run", "python", "-c",
        "import sys; print('FAIL_OUT'); print('FAIL_ERR', file=sys.stderr); sys.exit(7)",
    ], timeout=30.0)
    output = (completed.stdout or "") + (completed.stderr or "")
    job_id = parse_job_id(output) if completed.returncode == 7 else ""
    record = job_record(job_id) if job_id else {}
    log_text = ""
    log_path = Path(str(record.get("log_path") or ""))
    if log_path.is_file():
        log_text = log_path.read_text(encoding="utf-8", errors="replace")
    passed = (
        completed.returncode == 7 and
        record.get("status") == "failed" and
        record.get("exit_code") == 7 and
        "FAIL_OUT" in (completed.stdout or "") and
        "FAIL_OUT" in log_text and "FAIL_ERR" in log_text and
        bool(record.get("owner")) and bool(record.get("started_utc"))
    )
    return {
        "name": "job_exit_code_tracking",
        "passed": passed,
        "returncode": completed.returncode,
        "job_id": job_id,
        "job": {key: record.get(key) for key in (
            "status", "exit_code", "pid", "owner", "started_utc",
            "windows_job", "log_path", "command_line")},
    }


def scenario_human_cli() -> dict:
    direct = subprocess.run(
        [sys.executable, "-c",
         "import sys; print('HUMAN_STDOUT'); print('HUMAN_STDERR', file=sys.stderr); sys.exit(7)"],
        cwd=str(ROOT), capture_output=True, text=True, encoding="utf-8",
        errors="replace", timeout=20.0, **_hidden_kwargs())
    status = run_cli(["--status", "--no-coord"], timeout=30.0)
    passed = (
        direct.returncode == 7 and
        "HUMAN_STDOUT" in (direct.stdout or "") and
        "HUMAN_STDERR" in (direct.stderr or "") and
        status.returncode == 0 and "[DEV STATUS]" in (status.stdout or "")
    )
    return {
        "name": "normal_human_cli_preserved",
        "passed": passed,
        "direct_returncode": direct.returncode,
        "direct_stdout": direct.stdout,
        "direct_stderr": direct.stderr,
        "dev_loop_status_returncode": status.returncode,
    }


def scenario_nested_stop() -> dict:
    watcher = WindowWatcher()
    watcher.start()
    started = None
    stop_result = None
    record = {}
    job_id = ""
    pids: dict[str, int] = {}
    all_owned = False
    all_alive_before = False
    all_dead_after = False
    error_text = ""
    try:
        for _attempt in range(3):
            started = run_cli([
                "--job-owner", "verify-dev-loop-jobs",
                "--job-label", "nested-python-stop",
                "--job-bg",
                "--job-run", "python", str(PROBE), "--mode", "sleep", "--seconds", "60",
            ], timeout=30.0)
            try:
                job_id = parse_job_id((started.stdout or "") + (started.stderr or ""))
                break
            except RuntimeError as parse_error:
                error_text = (f"{parse_error}; rc={started.returncode}; "
                              f"stdout={(started.stdout or '')[-300:]}; "
                              f"stderr={(started.stderr or '')[-300:]}")
                time.sleep(0.3)
        if not job_id:
            raise RuntimeError(error_text or "job start did not return a job id")
        deadline = time.monotonic() + 15.0
        while time.monotonic() < deadline:
            record = job_record(job_id)
            if "GRANDCHILD" in "\n".join(record.get("output_tail") or []):
                break
            time.sleep(0.1)
        pids = parse_role_pids(record.get("output_tail") or [])
        process_ids = set(int(pid) for pid in record.get("process_ids") or [])
        all_owned = bool(pids) and all(pid in process_ids for pid in pids.values())
        all_alive_before = all(pid_alive(pid) for pid in pids.values())
        stop_result = run_cli(["--job-stop", job_id], timeout=30.0)
        deadline = time.monotonic() + 10.0
        while time.monotonic() < deadline:
            record = job_record(job_id)
            if (record.get("status") in ("stopped", "exited", "failed", "orphaned")
                    and all(not pid_alive(pid) for pid in pids.values())):
                break
            time.sleep(0.1)
        all_dead_after = all(not pid_alive(pid) for pid in pids.values())
    except Exception as error:
        error_text = f"{type(error).__name__}: {error}"
        record = {"error": error_text}
    finally:
        window_report = watcher.stop()
    passed = (
        bool(started and started.returncode == 0) and
        bool(pids) and all_owned and all_alive_before and all_dead_after and
        record.get("status") == "stopped" and record.get("windows_job") is True and
        bool(record.get("log_path")) and Path(str(record.get("log_path"))).is_file() and
        not window_report["new_console_windows"]
    )
    return {
        "name": "nested_python_stop",
        "passed": passed,
        "job_id": job_id,
        "role_pids": pids,
        "all_pids_in_job_before_stop": all_owned,
        "all_alive_before_stop": all_alive_before,
        "all_dead_after_stop": all_dead_after,
        "error": error_text or str(record.get("error") or ""),
        "job": {key: record.get(key) for key in (
            "status", "exit_code", "pid", "owner", "started_utc",
            "process_started_utc", "windows_job", "log_path", "command_line")},
        "stop_returncode": stop_result.returncode if stop_result else None,
        "stop_output": ((stop_result.stdout or "") + (stop_result.stderr or "")) if stop_result else "",
        "window_watcher": window_report,
    }


def scenario_launcher_proof(launcher: Path, exe: Path, game_dll: Path,
                            work: Path) -> dict:
    watcher = WindowWatcher()
    watcher.start()
    try:
        completed = run_cli([
            "--job-owner", "verify-dev-loop-jobs",
            "--job-label", "prove-launcher-local",
            "--job-run", "python", str(PROVE_LAUNCHER),
            "--launcher", str(launcher), "--exe", str(exe),
            "--game-dll", str(game_dll), "--work", str(work),
        ], timeout=180.0)
    finally:
        window_report = watcher.stop()
    output = (completed.stdout or "") + (completed.stderr or "")
    job_id = parse_job_id(output) if completed.returncode == 0 else ""
    record = job_record(job_id) if job_id else {}
    proof_path = work / "proof.json"
    proof = {}
    try:
        proof = json.loads(proof_path.read_text(encoding="utf-8"))
    except (OSError, json.JSONDecodeError):
        proof = {}
    mock_log = work / "mock-game.jsonl"
    mock_lines = (mock_log.read_text(encoding="utf-8", errors="replace").splitlines()
                  if mock_log.is_file() else [])
    passed = (
        completed.returncode == 0 and
        bool(proof.get("all_passed")) and
        len(mock_lines) >= 2 and
        record.get("status") == "exited" and record.get("exit_code") == 0 and
        not window_report["new_console_windows"]
    )
    return {
        "name": "prove_launcher_local",
        "passed": passed,
        "returncode": completed.returncode,
        "job_id": job_id,
        "proof_all_passed": bool(proof.get("all_passed")),
        "mock_log_events": len(mock_lines),
        "launcher": str(launcher),
        "job": {key: record.get(key) for key in (
            "status", "exit_code", "pid", "owner", "started_utc",
            "process_started_utc", "windows_job", "log_path", "command_line")},
        "stderr_tail": (completed.stderr or "")[-1200:],
        "window_watcher": window_report,
    }


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--launcher", type=Path, default=None)
    parser.add_argument("--exe", type=Path, default=None)
    parser.add_argument("--game-dll", type=Path, default=ROOT / "glfw3.dll")
    parser.add_argument("--work", type=Path, default=ROOT / ".dev" / "updater-local-proof-watcher")
    parser.add_argument("--report", type=Path, default=None)
    args = parser.parse_args()

    launcher = args.launcher
    if launcher is None:
        builds = sorted((ROOT / ".dev" / "launcher-builds").glob("*/MimitaLauncher.exe"))
        if not builds:
            print("no built launcher found under .dev/launcher-builds", file=sys.stderr)
            return 2
        launcher = builds[-1]
    launcher = launcher.resolve()
    exe = (args.exe or launcher).resolve()
    report = {
        "schema": "mimita.dev_loop_jobs_verification.v1",
        "started_utc": utc_now(),
        "host": os.environ.get("COMPUTERNAME", ""),
        "launcher": str(launcher),
        "exe": str(exe),
        "game_dll": str(args.game_dll.resolve()),
        "scenarios": [],
    }
    report["scenarios"].append(scenario_nested_chain())
    report["scenarios"].append(scenario_nested_stop())
    report["scenarios"].append(scenario_exit_tracking())
    report["scenarios"].append(scenario_human_cli())
    report["scenarios"].append(scenario_launcher_proof(
        launcher, exe, args.game_dll.resolve(), args.work.resolve()))
    report["finished_utc"] = utc_now()
    report["all_passed"] = all(item.get("passed") for item in report["scenarios"])
    text = json.dumps(report, indent=2) + "\n"
    if args.report:
        args.report.parent.mkdir(parents=True, exist_ok=True)
        args.report.write_text(text, encoding="utf-8")
    print(text)
    return 0 if report["all_passed"] else 1


if __name__ == "__main__":
    raise SystemExit(main())
