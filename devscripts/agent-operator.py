#!/usr/bin/env python3
"""Run a bounded declared plan against one existing isolated dev-loop run.

The operator sends only existing client commands, waits for evidence, never
treats command success as proof, and stops at the first missing required stage.
It does not start runs. Use dev-loop.py to launch and stop the owned run.
"""
from __future__ import annotations

import argparse
import json
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
if str(ROOT) not in sys.path:
    sys.path.insert(0, str(ROOT))
from devscripts.dev_loop.operator import Operator, find_run, render_report


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--run-id", required=True)
    parser.add_argument("--plan", required=True, help="JSON operation plan")
    parser.add_argument("--owner", default="", help="expected run agent for cleanup/ownership checks")
    parser.add_argument("--stop-on-finish", action="store_true",
                        help="stop only the named run through dev-loop after saving the report")
    parser.add_argument("--command-timeout", type=float, default=45.0)
    args = parser.parse_args()
    run_dir = find_run(args.run_id)
    plan = json.loads(Path(args.plan).read_text(encoding="utf-8"))
    operator = Operator(run_dir, owner=args.owner, command_timeout=args.command_timeout)
    try:
        report = operator.run_plan(plan)
    finally:
        if args.stop_on_finish:
            subprocess.run([sys.executable, str(ROOT / "devscripts" / "dev-loop.py"),
                            "--stop-test-run", operator.run_id], cwd=str(ROOT),
                           capture_output=True, text=True, timeout=60)
    text = render_report(report)
    (run_dir / "evidence" / "operator.md").write_text(text, encoding="utf-8")
    print(text)
    print(f"Report: {run_dir / 'evidence' / 'operator.json'}")
    return 0 if report["status"] == "complete" else 2


if __name__ == "__main__":
    raise SystemExit(main())
