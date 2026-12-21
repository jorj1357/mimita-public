"""Nested Python probe for dev-loop script-job window and tree verification.

The root is launched by the dev-loop job runner. Children are started with
plain ``subprocess.Popen`` and no hide flags so inheritance is actually tested.
"""

from __future__ import annotations

import argparse
import ctypes
import os
import subprocess
import sys
import time


def console_window_handle() -> int:
    try:
        return int(ctypes.windll.kernel32.GetConsoleWindow() or 0)
    except (AttributeError, OSError):
        return -1


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--role", default="root", choices=("root", "child", "grandchild"))
    parser.add_argument("--mode", default="chain", choices=("chain", "sleep"))
    parser.add_argument("--seconds", type=float, default=30.0)
    parser.add_argument("--hold", type=float, default=0.15)
    args = parser.parse_args()

    print(f"{args.role.upper()} pid={os.getpid()} ppid={os.getppid()} "
          f"gw={console_window_handle()} job={os.environ.get('MIMITA_DEV_LOOP_JOB_ID', '')}",
          flush=True)
    if args.role == "root":
        child = subprocess.Popen(
            [sys.executable, str(__file__), "--role", "child",
             "--mode", args.mode, "--seconds", str(args.seconds),
             "--hold", str(args.hold)])
        if args.mode == "sleep":
            print(f"ROOT_WAITING pid={os.getpid()} child={child.pid}", flush=True)
        while child.poll() is None:
            time.sleep(0.02)
        return int(child.returncode or 0)
    if args.role == "child":
        grandchild = subprocess.Popen(
            [sys.executable, str(__file__), "--role", "grandchild",
             "--mode", args.mode, "--seconds", str(args.seconds),
             "--hold", str(args.hold)])
        while grandchild.poll() is None:
            time.sleep(0.02)
        return int(grandchild.returncode or 0)
    if args.mode == "sleep":
        time.sleep(max(0.05, args.seconds))
    else:
        time.sleep(max(0.0, args.hold))
    print("SLEEP_DONE", flush=True)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
