#!/usr/bin/env python3
"""Run paired Vehicle Match dynamic-adaptation scenarios and compare evidence.

Both scenarios start the target Whiskers V5 bot (orange owner 2001) from the
same pose but vary the ball position/velocity and teammate/opponent positions.
The script requires both scenarios to PASS, both to contain live inference,
applied controls and a physical ball touch by the target bot, and the actual
control sequences/actions to differ between the paired runs.
"""
from __future__ import annotations

import argparse
import json
import math
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]


def run_scenario(path: str) -> dict:
    import re as _re
    proc = subprocess.run(
        [sys.executable, "devscripts/dev-loop.py", "--scenario-file", path],
        cwd=ROOT, capture_output=True, text=True, timeout=240,
        encoding="utf-8", errors="replace")
    payload = None
    text = proc.stdout + "\n" + proc.stderr
    m = _re.search(r"\[DEV SCENARIO RESULT\] verdict=\S+ result=(.+)$", text, _re.M)
    if m:
        try:
            payload = json.loads(Path(m.group(1).strip()).read_text(encoding="utf-8"))
        except (OSError, json.JSONDecodeError):
            payload = None
    run_id = (payload or {}).get("run_id")
    jp = (payload or {}).get("journal_paths") or {}
    server = Path(jp.get("server") or "")
    events = []
    if server.exists():
        for line in server.read_text(encoding="utf-8", errors="replace").splitlines():
            try:
                events.append(json.loads(line))
            except json.JSONDecodeError:
                continue
    inputs = []
    touches = []
    inferences = 0
    lab = None
    for row in events:
        ev = row.get("event")
        f = row.get("fields") or {}
        if ev == "vehicle.input.applied" and f.get("owner_id") == 2001 and f.get("frozen") is False:
            inputs.append({
                "tick": f.get("tick"),
                "controls_hash": str(f.get("controls_hash")),
                "steer": f.get("steer"),
                "throttle": f.get("throttle"),
                "brake": f.get("brake"),
                "boost": f.get("boost"),
                "jump": f.get("jump"),
                "handbrake": f.get("handbrake"),
                "position": f.get("position"),
                "speed_mps": f.get("speed_mps"),
            })
        elif ev == "vehicle.ball.touch" and f.get("team") == "orange" and f.get("controller_type") == "bot":
            touches.append(f)
        elif ev == "vehicle.ai.inference" and f.get("status") == "ready":
            inferences += 1
        elif ev == "vehicle.match.lab_applied":
            lab = f
    first_pos = inputs[0]["position"] if inputs and inputs[0].get("position") else None
    last_pos = inputs[-1]["position"] if inputs and inputs[-1].get("position") else None
    travel = None
    if first_pos and last_pos:
        travel = round(math.sqrt(sum((float(last_pos[i]) - float(first_pos[i])) ** 2 for i in range(3))), 3)
    tuples = []
    for item in inputs:
        t = (round(float(item["steer"] or 0.0), 3),
             round(float(item["throttle"] or 0.0), 3),
             round(float(item["brake"] or 0.0), 3),
             round(float(item["boost"] or 0.0), 3),
             bool(item["jump"]))
        tuples.append(t)
    return {
        "scenario": path,
        "run_id": run_id,
        "verdict": (payload or {}).get("verdict", "UNKNOWN"),
        "journal": str(server),
        "lab": lab,
        "ready_inferences": inferences,
        "applied_inputs": len(inputs),
        "distinct_control_tuples": sorted({str(t) for t in tuples}),
        "first_control_tuples": [list(t) for t in tuples[:10]],
        "steer_values": sorted({float(item["steer"] or 0.0) for item in inputs}),
        "target_touches": len(touches),
        "first_touch": touches[0] if touches else None,
        "travel_m": travel,
        "assertion_failures": [a for a in (payload or {}).get("assertions", [])
                               if not a.get("passed")],
    }


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("--a", default="devscripts/scenarios/vehicle_match_adapt_a_v1.json")
    ap.add_argument("--b", default="devscripts/scenarios/vehicle_match_adapt_b_v1.json")
    ap.add_argument("--out", default=".dev/vehicle_match_adaptation.json")
    args = ap.parse_args()
    a = run_scenario(args.a)
    b = run_scenario(args.b)
    both_pass = a["verdict"] == "PASS" and b["verdict"] == "PASS"
    both_evidence = (a["applied_inputs"] >= 2 and b["applied_inputs"] >= 2 and
                     a["target_touches"] >= 1 and b["target_touches"] >= 1 and
                     a["ready_inferences"] >= 3 and b["ready_inferences"] >= 3)
    tuple_sets_differ = a["distinct_control_tuples"] != b["distinct_control_tuples"]
    sequences_differ = a["first_control_tuples"] != b["first_control_tuples"]
    actions_differ = tuple_sets_differ or sequences_differ
    ok = both_pass and both_evidence and actions_differ
    report = {
        "passed": ok,
        "both_scenarios_pass": both_pass,
        "both_have_inference_input_touch": both_evidence,
        "actions_differ_between_pairs": actions_differ,
        "tuple_sets_differ": tuple_sets_differ,
        "sequences_differ": sequences_differ,
        "pair_a": a,
        "pair_b": b,
    }
    out = ROOT / args.out
    out.parent.mkdir(parents=True, exist_ok=True)
    out.write_text(json.dumps(report, indent=2) + "\n", encoding="utf-8")
    print(json.dumps({k: report[k] for k in (
        "passed", "both_scenarios_pass", "both_have_inference_input_touch",
        "actions_differ_between_pairs", "tuple_sets_differ", "sequences_differ")}, indent=2))
    print(f"[ADAPT] wrote {out}")
    return 0 if ok else 1


if __name__ == "__main__":
    raise SystemExit(main())
