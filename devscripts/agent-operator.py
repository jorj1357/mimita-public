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
    parser.add_argument("--resume", action="store_true",
                        help="reuse evidenced steps from an existing run report and finish the rest")
    args = parser.parse_args()
    run_dir = find_run(args.run_id)
    plan = json.loads(Path(args.plan).read_text(encoding="utf-8"))
    operator = Operator(run_dir, owner=args.owner, command_timeout=args.command_timeout)
    if args.resume:
        report_path = run_dir / "evidence" / "operator.json"
        existing = json.loads(report_path.read_text(encoding="utf-8")) if report_path.is_file() else {}
        by_id = {str(step.get("id")): step for step in plan.get("steps") or []}
        evidenced = set()
        for record in existing.get("steps") or []:
            if record.get("verdict") != "evidenced" or record.get("id") not in by_id:
                continue
            attempts = record.get("attempts") or []
            corr = ""
            if attempts:
                corr = str((attempts[-1].get("packet_step") or {}).get("correlation_id") or "")
            step = by_id[record["id"]]
            expect = step.get("expect") or {}
            spec = {
                "id": record["id"], "command": step.get("command") or record.get("command") or "",
                "correlation_id": corr,
                "expect": {key: expect[key] for key in ("consumed", "state_changed", "persisted")
                           if key in expect},
                "visible": bool(step.get("visible")),
            }
            if step.get("screenshot_name") and record.get("image"):
                spec["screenshot"] = record.get("image")
                if record.get("images"):
                    spec["images"] = record["images"]
            operator.specs.append(spec)
            operator.records.append(record)
            evidenced.add(record["id"])
        plan = {**plan, "steps": [step for step in plan.get("steps") or []
                                  if str(step.get("id")) not in evidenced]}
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
