#!/usr/bin/env python3
"""VM-UI-15 existing healthbar regression check with temporary config hot reload.

config/healthbar.json currently keeps world healthbars off with
max_distance=0.01. This script saves the exact bytes, raises max_distance for
one isolated TDM scenario run, runs devscripts/scenarios/
vehicle_match_ui_healthbar_v1.json through the root dev-loop, and always
restores the original bytes (verifying the SHA-256) in a finally block.
"""
from __future__ import annotations

import argparse
import hashlib
import json
import re
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
CONFIG = ROOT / "config" / "healthbar.json"
SCENARIO = ROOT / "devscripts" / "scenarios" / "vehicle_match_ui_healthbar_v1.json"


def sha256(data: bytes) -> str:
    return hashlib.sha256(data).hexdigest()


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("--out", default=".dev/vehicle_match_ui_healthbar_verify.json")
    args = ap.parse_args()
    original = CONFIG.read_bytes()
    original_sha = sha256(original)
    text = original.decode("utf-8")
    needle = '"max_distance": 0.01,'
    if text.count(needle) != 1:
        print(f"[HEALTHBAR-CHECK] expected one {needle!r}, found {text.count(needle)}",
              file=sys.stderr)
        return 2
    mutated = text.replace(needle, '"max_distance": 500.0,', 1).encode("utf-8")
    report: dict = {
        "config_path": "config/healthbar.json",
        "original_sha256": original_sha,
        "temporary_change": "max_distance 0.01 -> 500.0 for one isolated run",
        "restored": False,
    }
    try:
        CONFIG.write_bytes(mutated)
        report["temporary_sha256"] = sha256(CONFIG.read_bytes())
        proc = subprocess.run(
            [sys.executable, "devscripts/dev-loop.py", "--scenario-file",
             str(SCENARIO)],
            cwd=ROOT, capture_output=True, text=True, timeout=300,
            encoding="utf-8", errors="replace")
        output = (proc.stdout or "") + "\n" + (proc.stderr or "")
        m = re.search(r"\[DEV SCENARIO RESULT\] verdict=(\S+) result=(.+)$",
                      output, re.M)
        report["exit_code"] = proc.returncode
        report["verdict"] = m.group(1) if m else "UNKNOWN"
        report["result_path"] = m.group(2).strip() if m else None
        report["output_tail"] = output[-1200:]
        if report["result_path"] and Path(report["result_path"]).exists():
            payload = json.loads(Path(report["result_path"]).read_text(
                encoding="utf-8"))
            report["run_id"] = payload.get("run_id")
            report["journal_paths"] = payload.get("journal_paths", {})
            assertions = (((payload.get("observed_behavior") or {})
                           .get("assertions")) or payload.get("assertions") or [])
            report["assertions"] = [
                {"id": a.get("assertion_id"), "passed": a.get("passed"),
                 "actual": a.get("actual")}
                for a in assertions
            ]
            report["failed_assertions"] = [
                a["id"] for a in report["assertions"] if not a.get("passed")
            ]
        report["passed"] = report.get("verdict") == "PASS"
        return 0 if report["passed"] else 1
    finally:
        CONFIG.write_bytes(original)
        report["restored"] = sha256(CONFIG.read_bytes()) == original_sha
        out_path = ROOT / args.out
        out_path.parent.mkdir(parents=True, exist_ok=True)
        out_path.write_text(json.dumps(report, indent=2) + "\n",
                            encoding="utf-8")
        print(f"[HEALTHBAR-CHECK] verdict={report.get('verdict')} "
              f"passed={report.get('passed')} restored={report['restored']} "
              f"run={report.get('run_id')} out={args.out}")


if __name__ == "__main__":
    raise SystemExit(main())
