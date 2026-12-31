"""Check a fresh Windows windowless dashboard startup without replacing a dashboard."""

from __future__ import annotations

import argparse
import ctypes
import importlib.util
import json
import os
from pathlib import Path
import subprocess
import sys
import time
import uuid

ROOT = Path(__file__).resolve().parents[1]

# Force the same absent-stream condition even when the parent has a console.
BOOTSTRAP = """
import runpy, sys, traceback
from pathlib import Path
script, error_path = sys.argv[1:3]
sys.path.insert(0, str(Path(script).parent))
sys.argv = [script, '--dashboard', '--no-terminal-relaunch']
sys.stdin = sys.stdout = sys.stderr = None
try:
    if Path(script).name == 'dev-loop.py':
        # The dashboard can fall back to its terminal view after a Tk error.
        # Preserve that first error for the check before the fallback runs.
        from dev_loop import gui
        original_run = gui.run
        def checked_run(*args, **kwargs):
            try:
                return original_run(*args, **kwargs)
            except Exception:
                Path(error_path).write_text(traceback.format_exc(), encoding='utf-8')
                raise
        gui.run = checked_run
    runpy.run_path(script, run_name='__main__')
except BaseException as error:
    if not isinstance(error, SystemExit) or error.code not in (None, 0):
        Path(error_path).write_text(traceback.format_exc(), encoding='utf-8')
    raise
"""


def keepalive_module():
    spec = importlib.util.spec_from_file_location(
        "dashboard_keepalive", ROOT / "devscripts" / "dashboard-keepalive.py")
    assert spec and spec.loader
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


def session_started(root: Path, pid: int) -> str:
    for journal in (root / ".dev" / "dashboard-sessions").glob(f"*-pid{pid}-*/events.jsonl"):
        try:
            with journal.open(encoding="utf-8") as handle:
                for line in handle:
                    row = json.loads(line)
                    if row.get("event") == "dashboard.session.started" and row.get("pid") == pid:
                        return str(journal)
        except (OSError, ValueError):
            continue
    return ""


def close_own_window(hwnd: int) -> None:
    from ctypes import wintypes
    post = ctypes.windll.user32.PostMessageW
    post.argtypes = [wintypes.HWND, wintypes.UINT, wintypes.WPARAM, wintypes.LPARAM]
    post(hwnd, 0x0010, 0, 0)  # WM_CLOSE


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--timeout", type=float, default=90)
    args = parser.parse_args()
    if os.name != "nt":
        print("SKIP: Windows windowless Python is required.")
        return 2
    keepalive = keepalive_module()
    existing = keepalive.dashboard_processes()
    if existing:
        print(f"SKIP: dashboard already running: {[p['ProcessId'] for p in existing]}; "
              "fresh startup was not tested.")
        return 2
    pythonw = Path(sys.executable).with_name("pythonw.exe")
    if not pythonw.is_file():
        print(f"FAIL: missing {pythonw}")
        return 1
    report_dir = ROOT / ".dev" / "dashboard-startup-checks" / uuid.uuid4().hex
    report_dir.mkdir(parents=True)
    error_path = report_dir / "error.txt"
    child = subprocess.Popen(
        [str(pythonw), "-c", BOOTSTRAP, str(ROOT / "devscripts" / "dev-loop.py"),
         str(error_path)], cwd=ROOT, creationflags=subprocess.CREATE_NO_WINDOW)
    hwnd = None
    result = {"pid": child.pid, "passed": False, "journal": "", "reason": "startup timeout"}
    try:
        deadline = time.monotonic() + max(0, args.timeout)
        while time.monotonic() < deadline:
            if error_path.exists():
                result["reason"] = "dashboard startup raised an exception"
                break
            if child.poll() is not None:
                result["reason"] = f"dashboard exited early: {child.returncode}"
                break
            hwnd = keepalive.find_window(child.pid)
            journal = session_started(ROOT, child.pid)
            if hwnd and keepalive.window_state(hwnd).get("visible") and journal:
                result.update(passed=True, journal=journal, reason="visible window and session event")
                break
            time.sleep(0.25)
    finally:
        if child.poll() is None:
            if hwnd:
                close_own_window(hwnd)
                try:
                    child.wait(timeout=8)
                except subprocess.TimeoutExpired:
                    child.terminate()
            else:
                child.terminate()
            child.wait(timeout=8)
        if error_path.exists():
            result["error"] = error_path.read_text(encoding="utf-8")
        (report_dir / "result.json").write_text(json.dumps(result, indent=2), encoding="utf-8")
    print(f"{'PASS' if result['passed'] else 'FAIL'}: {result['reason']}; "
          f"report={report_dir / 'result.json'}")
    return 0 if result["passed"] else 1


if __name__ == "__main__":
    raise SystemExit(main())
