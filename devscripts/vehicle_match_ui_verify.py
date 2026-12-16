#!/usr/bin/env python3
"""Run Vehicle Match UI presets/HUD/nametag scenarios and persist verdicts."""
from __future__ import annotations

import argparse
import json
import re
import subprocess
import sys
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]

DEFAULT_SCENARIOS = [
    "devscripts/scenarios/vehicle_match_ui_1v1_v1.json",
    "devscripts/scenarios/vehicle_match_ui_2v2_v1.json",
    "devscripts/scenarios/vehicle_match_ui_3v3_v1.json",
    "devscripts/scenarios/vehicle_match_ui_rounds_v1.json",
]


def run_one(path: str, timeout: int, max_attempts: int = 2) -> dict:
    started = time.time()
    attempts = []
    result = None
    for attempt in range(1, max_attempts + 1):
        attempt_started = time.time()
        proc = subprocess.run(
            [sys.executable, "devscripts/dev-loop.py", "--scenario-file", path],
            cwd=ROOT, capture_output=True, text=True, timeout=timeout,
            encoding="utf-8", errors="replace")
        payload = None
        text = proc.stdout + "\n" + proc.stderr
        m = re.search(r"\[DEV SCENARIO RESULT\] verdict=\S+ result=(.+)$", text, re.M)
        result_path = m.group(1).strip() if m else None
        if result_path:
            try:
                payload = json.loads(Path(result_path).read_text(encoding="utf-8"))
            except (OSError, json.JSONDecodeError):
                payload = None
        assertions = []
        if payload:
            assertions = ((payload.get("observed_behavior") or {}).get("assertions")
                          or payload.get("assertions") or [])
        failures = [a for a in assertions if not a.get("passed")]
        verdict = (payload or {}).get("verdict", "BLOCKED")
        attempt_record = {
            "attempt": attempt,
            "elapsed_seconds": round(time.time() - attempt_started, 1),
            "exit_code": proc.returncode,
            "verdict": verdict,
            "run_id": (payload or {}).get("run_id"),
            "failed_assertions": failures,
            "error": None if payload else text[-1200:],
        }
        attempts.append(attempt_record)
        result = {
            "scenario": path,
            "elapsed_seconds": round(time.time() - started, 1),
            "exit_code": proc.returncode,
            "verdict": verdict,
            "run_id": (payload or {}).get("run_id"),
            "journal_paths": (payload or {}).get("journal_paths", {}),
            "result_path": result_path,
            "assertion_count": len(assertions),
            "failed_assertions": failures,
            "error": None if payload else text[-1600:],
            "attempts": attempts,
        }
        if verdict == "PASS":
            break
        # Retry inconclusive/blocked external delivery or startup races once.
        if verdict == "FAIL" and failures:
            break
    return result


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("scenarios", nargs="*", default=[])
    ap.add_argument("--out", default=".dev/vehicle_match_ui_verify.json")
    ap.add_argument("--timeout", type=int, default=260)
    ap.add_argument("--multiclient", action="store_true",
                    help="also run the two-client VM-UI-10 color-update proof")
    args = ap.parse_args()
    paths = args.scenarios or DEFAULT_SCENARIOS
    results = []
    out_path = ROOT / args.out
    for path in paths:
        result = run_one(path, args.timeout)
        results.append(result)
        print(f"[VM-UI-VERIFY] {Path(path).stem}: {result['verdict']} "
              f"run={result['run_id']} asserts={result['assertion_count']} "
              f"failed={[a.get('id') for a in result['failed_assertions']]} "
              f"({result['elapsed_seconds']}s)", flush=True)
        out_path.parent.mkdir(parents=True, exist_ok=True)
        out_path.write_text(json.dumps({"scenarios": results}, indent=2) + "\n",
                            encoding="utf-8")
    multiclient = None
    if args.multiclient:
        multiclient_attempts = []
        for attempt in range(1, 3):
            try:
                proc = subprocess.run(
                    [sys.executable, "devscripts/vehicle_match_ui_multiclient.py",
                     "--out", ".dev/vehicle_match_ui_multiclient.json"],
                    cwd=ROOT, capture_output=True, text=True, timeout=360,
                    encoding="utf-8", errors="replace")
                multiclient = json.loads(
                    (ROOT / ".dev" / "vehicle_match_ui_multiclient.json")
                    .read_text(encoding="utf-8"))
            except (subprocess.TimeoutExpired, OSError, json.JSONDecodeError) as exc:
                multiclient = {
                    "passed": False,
                    "error": f"{type(exc).__name__}: {exc}",
                }
            multiclient_attempts.append({
                "attempt": attempt,
                "passed": bool(multiclient.get("passed")),
                "run_id": multiclient.get("run_id"),
                "error": multiclient.get("error"),
                "checks": multiclient.get("checks"),
            })
            if multiclient.get("passed"):
                break
            time.sleep(2.0)
        multiclient["attempts"] = multiclient_attempts
        multiclient["verdict"] = "PASS" if multiclient.get("passed") else "FAIL"
        print(f"[VM-UI-VERIFY] multiclient: {multiclient['verdict']} "
              f"run={multiclient.get('run_id')}", flush=True)
        out_path.write_text(json.dumps({"scenarios": results,
                                        "multiclient": multiclient}, indent=2) + "\n",
                            encoding="utf-8")
    failed = [r for r in results if r["verdict"] != "PASS"]
    if multiclient is not None and multiclient.get("verdict") != "PASS":
        failed.append(multiclient)
    total = len(results) + (1 if multiclient is not None else 0)
    print(f"[VM-UI-VERIFY] {total - len(failed)}/{total} PASS out={out_path}")
    return 0 if not failed else 1


if __name__ == "__main__":
    raise SystemExit(main())
