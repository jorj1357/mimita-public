"""R-RL-PHYSICS-FAULT-01: run one clean replay and five single-fault mutations."""
from __future__ import annotations

import argparse
import importlib.util
import json
from pathlib import Path
import struct
import sys

import numpy as np

ROOT = Path(__file__).resolve().parents[1]
SPEC = importlib.util.spec_from_file_location(
    "rl_fullstate_verify", ROOT / "devscripts" / "rl-fullstate-verify.py")
VERIFY = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(VERIFY)

FAULTS = (
    (2, "skip_step_at_tick_2"),
    (3, "double_step_every_tick"),
    (4, "offset_position_2mm"),
    (5, "swap_orientation_forward_right"),
    (6, "offset_velocity_2mm_per_s"),
)


def run_case(worker, payload, truth, ncars, ticks, fault, mesh=None,
             planes=None):
    raw = VERIFY.run_worker(worker, payload, fault=fault, mesh=mesh,
                            planes=planes)
    bodies = ncars + 1
    sim = np.frombuffer(raw, dtype="<f4").reshape(ticks, bodies, 18)
    return VERIFY.compare_segment(sim, truth, ncars, ticks)


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--recording", required=True)
    parser.add_argument("--worker", required=True)
    parser.add_argument("--segment", type=int, required=True)
    parser.add_argument("--mesh")
    parser.add_argument("--planes")
    parser.add_argument("--json")
    args = parser.parse_args()
    path = Path(args.recording)
    with np.load(path, allow_pickle=True) as z:
        meta = json.loads(z["meta"].tobytes())
        ncars = int(meta["ncars"])
        n = args.segment
        seg = meta["segments"][n]
        ticks = min(int(seg["ticks"]), 120)
        frame = [int(v) for v in z["frame"]]
        index = {f: i for i, f in enumerate(frame)}
        payload = VERIFY.pack_segment(
            z["public"][n], ncars, z["ctl"], z["drv"],
            int(seg["start"]), ticks, index) + struct.pack("<d", -1.0)
        truth = np.asarray([
            z["truth"][index[int(seg["start"]) + k]].astype(np.float64)
            for k in range(ticks)])
    baseline = run_case(args.worker, payload, truth, ncars, ticks, 0,
                        mesh=args.mesh, planes=args.planes)
    mutations = []
    for fault, name in FAULTS:
        result = run_case(args.worker, payload, truth, ncars, ticks, fault,
                          mesh=args.mesh, planes=args.planes)
        first = result["first_divergence"]
        mutations.append({
            "fault": fault,
            "name": name,
            "detected": first is not None,
            "first_divergence": first,
            "passed_checks": result["passed_checks"],
            "total_checks": result["total_checks"],
        })
    report = {
        "recording": path.name,
        "segment": n,
        "ticks": ticks,
        "baseline": {
            "first_divergence": baseline["first_divergence"],
            "passed_checks": baseline["passed_checks"],
            "total_checks": baseline["total_checks"],
        },
        "mutations": mutations,
        "all_mutations_detected": all(m["detected"] for m in mutations),
        "mutation_count": len(mutations),
    }
    text = json.dumps(report, indent=2)
    print(text)
    if args.json:
        out = Path(args.json)
        out.parent.mkdir(parents=True, exist_ok=True)
        out.write_text(text + "\n", encoding="utf-8")
    return 0 if report["all_mutations_detected"] else 1


if __name__ == "__main__":
    sys.exit(main())
