"""Inspect the local dev-loop endpoint and request an approved launcher build."""
from __future__ import annotations

import argparse
import json
from pathlib import Path
import runpy
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[1]
STATE = ROOT / ".dev/state.json"
WATCH = ROOT / ".dev/dev-loop-watch.json"


def read_object(path):
    try:
        value = json.loads(path.read_text(encoding="utf-8-sig"))
        return value if isinstance(value, dict) else {}
    except (OSError, ValueError):
        return {}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--build-request", help="Approved dev-loop build request ID")
    parser.add_argument("--probe-only", action="store_true", help="Diagnose without requesting a build")
    args = parser.parse_args()
    if not args.probe_only and not args.build_request:
        parser.error("--build-request is required unless --probe-only is used")

    state = read_object(STATE)
    watch = read_object(WATCH)
    # Reuse the watchdog's authenticated probe and its phase diagnostics.
    probe = runpy.run_path(str(ROOT / "devscripts/dev-loop-watch.py"),
                           run_name="mimita_watch_probe")["probe_daemon_health"](state, timeout=2)
    print(f"Daemon PID: {state.get('daemon_pid')}  port: {state.get('control_port')}", flush=True)
    print(f"Watchdog health: {watch.get('daemon_health', 'unknown')} "
          f"at {watch.get('daemon_health_checked_utc', 'unknown')}", flush=True)
    print(f"Local probe: ok={probe['ok']} phase={probe['phase']} "
          f"elapsed_ms={probe['elapsed_ms']} error={probe['error'] or '-'}", flush=True)
    if args.probe_only:
        return 0 if probe["ok"] else 1
    if not probe["ok"]:
        print("Local probe failed. The dev-loop will try its bounded recovery; "
              "if the watchdog is healthy, run from the Windows host session.", flush=True)
    return subprocess.call(
        [sys.executable, str(ROOT / "devscripts/dev-loop.py"), "--request", "launcher-build",
         "--build-request", args.build_request, "--no-dashboard"], cwd=ROOT)


if __name__ == "__main__":
    raise SystemExit(main())
