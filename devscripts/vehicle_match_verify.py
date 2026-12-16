#!/usr/bin/env python3
"""Run Vehicle Match verification scenarios serially and persist verdicts.

Each scenario is executed through the root dev-loop CLI (isolated run pinned to
the published generation). Saves per-scenario verdict, run id, journal paths,
assertion failures and writes a combined JSON report.
"""
from __future__ import annotations

import argparse
import json
import subprocess
import sys
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]

DEFAULT_SCENARIOS = [
    "devscripts/scenarios/vehicle_match_playable_v1.json",
    "devscripts/scenarios/vehicle_match_state_v1.json",
    "devscripts/scenarios/vehicle_match_soak_v1.json",
    "devscripts/scenarios/vehicle_match_score_1v1_v1.json",
    "devscripts/scenarios/vehicle_match_score_2v2_v1.json",
    "devscripts/scenarios/vehicle_match_score_3v3_v1.json",
    "devscripts/scenarios/vehicle_match_save_1v1_v1.json",
    "devscripts/scenarios/vehicle_match_save_2v2_v1.json",
    "devscripts/scenarios/vehicle_match_save_3v3_v1.json",
    "devscripts/scenarios/vehicle_match_save_counterfactual_1v1_v1.json",
    "devscripts/scenarios/vehicle_match_save_counterfactual_2v2_v1.json",
    "devscripts/scenarios/vehicle_match_save_counterfactual_3v3_v1.json",
    "devscripts/scenarios/vehicle_match_adapt_a_v1.json",
    "devscripts/scenarios/vehicle_match_adapt_b_v1.json",
    "devscripts/scenarios/vehicle_match_team_behavior_2v2_v1.json",
    "devscripts/scenarios/vehicle_match_team_behavior_3v3_v1.json",
    "devscripts/scenarios/vehicle_match_inference_failure_v1.json",
    "devscripts/scenarios/vehicle_match_perf_1v1_v1.json",
    "devscripts/scenarios/vehicle_ai_whiskers_v1.json",
    "devscripts/scenarios/vehicle_ai_teams_v1.json",
]


def run_one(path: str, timeout: int) -> dict:
    started = time.time()
    proc = subprocess.run(
        [sys.executable, "devscripts/dev-loop.py", "--scenario-file", path],
        cwd=ROOT, capture_output=True, text=True, timeout=timeout,
        encoding="utf-8", errors="replace")
    payload = None
    import re as _re
    text = proc.stdout + "\n" + proc.stderr
    m = _re.search(r"\[DEV SCENARIO RESULT\] verdict=\S+ result=(.+)$", text, _re.M)
    if m:
        result_path = m.group(1).strip()
        try:
            payload = json.loads(Path(result_path).read_text(encoding="utf-8"))
        except (OSError, json.JSONDecodeError):
            payload = None
    assertions = []
    if payload:
        assertions = ((payload.get("observed_behavior") or {}).get("assertions")
                      or payload.get("assertions") or [])
    failures = [a for a in assertions if not a.get("passed")]
    return {
        "scenario": path,
        "elapsed_seconds": round(time.time() - started, 1),
        "exit_code": proc.returncode,
        "verdict": (payload or {}).get("verdict", "BLOCKED"),
        "run_id": (payload or {}).get("run_id"),
        "journal_paths": (payload or {}).get("journal_paths", {}),
        "result_path": (payload or {}).get("result_path"),
        "assertion_count": len(assertions),
        "failed_assertions": failures,
        "error": None if payload else (proc.stdout + proc.stderr)[-1200:],
    }


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("scenarios", nargs="*", default=[])
    ap.add_argument("--out", default=".dev/vehicle_match_verify.json")
    ap.add_argument("--timeout", type=int, default=360)
    args = ap.parse_args()
    paths = args.scenarios or DEFAULT_SCENARIOS
    results = []
    out_path = ROOT / args.out
    for path in paths:
        result = run_one(path, args.timeout)
        results.append(result)
        print(f"[VM-VERIFY] {Path(path).stem}: {result['verdict']} "
              f"run={result['run_id']} asserts={result['assertion_count']} "
              f"failed={[a.get('id') for a in result['failed_assertions']]} "
              f"({result['elapsed_seconds']}s)", flush=True)
        out_path.parent.mkdir(parents=True, exist_ok=True)
        out_path.write_text(json.dumps({"scenarios": results}, indent=2) + "\n",
                            encoding="utf-8")
    failed = [r for r in results if r["verdict"] != "PASS"]
    print(f"[VM-VERIFY] {len(results) - len(failed)}/{len(results)} PASS out={out_path}")
    return 0 if not failed else 1


if __name__ == "__main__":
    raise SystemExit(main())
