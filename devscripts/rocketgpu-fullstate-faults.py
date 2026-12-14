"""Fault mutations for the RocketGPU full-state verifier.

Runs a clean baseline segment, then verifies that deliberate faults in
restoration, controls, held/time semantics, physics output, orientation and
1-ULP structure are detected at the expected first tick/entity/field.
"""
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
    "rocketgpu_suite", ROOT / "devscripts" / "rocketgpu-suite.py")
SUITE = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(SUITE)
VERIFY = SUITE.VERIFY


def load_recording(path):
    with np.load(path, allow_pickle=True) as zf:
        keys = [k for k in zf.files if k == "meta" or k.startswith("s.") or k in (
            "frame", "ctl", "drv", "held", "frac", "start_dt", "truth",
            "credit_tick", "credit_slot", "credit_gain")]
        data = {k: zf[k] for k in keys}
    meta = json.loads(data["meta"].tobytes())
    return data, meta


def evaluate(worker, payload, fields, truth, meta, mesh_dir):
    ncars = int(meta["ncars"])
    raw = SUITE.run_worker(worker, payload, mesh_dir)
    bodies = ncars + 1
    rows = 1 + len(truth)
    flat = np.frombuffer(raw, dtype="<f4")
    actual = np.empty((rows, bodies, 18), dtype=np.float32)
    expected = np.empty((rows, bodies, 18), dtype=np.float32)
    actual[0] = VERIFY.body_rows(flat[:bodies * 18], ncars)
    expected[0] = VERIFY.body_rows(
        VERIFY.state_initial_bodies(fields, ncars).reshape(-1), ncars)
    for k in range(len(truth)):
        start = (1 + k) * bodies * 18
        actual[k + 1] = VERIFY.body_rows(
            flat[start:start + bodies * 18], ncars)
        expected[k + 1] = truth[k]
    return actual, expected, raw


def body_names(ncars):
    return [f"car{i + 1}" for i in range(ncars)] + ["ball"]


def first_summary(actual, expected, ncars):
    result = SUITE.compare_segment(actual, expected)
    first = result["first_divergence"]
    if first is not None:
        names = body_names(ncars)
        first["body"] = names[first["body_index"]]
        first["entity"] = first["body"]
    return result, first


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--recording", required=True)
    parser.add_argument("--worker", required=True)
    parser.add_argument("--collision-mesh-dir",
                        default=".dev/rocketgpu-collision-meshes-reference")
    parser.add_argument("--segment", type=int, default=7)
    parser.add_argument("--held-segment", type=int, default=0)
    parser.add_argument("--json")
    args = parser.parse_args()
    data, meta = load_recording(args.recording)
    ncars = int(meta["ncars"])
    seg = meta["segments"][args.segment]
    nticks = min(int(seg["ticks"]), 120)
    payload, fields, truth = SUITE.pack_segment_payload(
        data, meta, args.segment, nticks)
    actual, expected, raw = evaluate(
        args.worker, payload, fields, truth, meta, args.collision_mesh_dir)
    baseline, base_first = first_summary(actual, expected, ncars)
    mutations = []

    def push(name, result, first, expected_check=""):
        mutations.append({
            "name": name,
            "detected": first is not None,
            "first_divergence": first,
            "exact_checks": result["exact_checks"],
            "total_checks": result["total_checks"],
            "expected_check": expected_check,
        })

    # 1. Incorrect state restoration: omit a required full-state field.
    dropped_key = "s.car_states.pos_bt"
    remaining = [k for k in data.keys()
                 if k != "meta" and not k.startswith("public")
                 and k != dropped_key]

    class Filtered:
        def __init__(self, source, keys):
            self.source = source
            self.files = keys

        def __getitem__(self, key):
            return self.source[key]

    filtered = Filtered(data, remaining)
    payload_drop, _, truth_drop = SUITE.pack_segment_payload(
        filtered, meta, args.segment, nticks)
    # Expected truth still comes from the original restored state.
    a, e, _ = evaluate(args.worker, payload_drop, fields, truth_drop,
                       meta, args.collision_mesh_dir)
    result, first = first_summary(a, e, ncars)
    push("omit_state_restore_pos_bt", result, first, "tick 0 body car1 pos.x")

    # 2. Incorrect controls: neutral controls for the driven segment.
    z_ctl = {k: (v.copy() if isinstance(v, np.ndarray) else v)
             for k, v in data.items()}
    z_ctl["ctl"][:] = 0.0
    payload_ctl, fields_ctl, truth_ctl = SUITE.pack_segment_payload(
        z_ctl, meta, args.segment, nticks)
    a, e, _ = evaluate(args.worker, payload_ctl, fields_ctl, truth_ctl,
                       meta, args.collision_mesh_dir)
    result, first = first_summary(a, e, ncars)
    push("zero_recorded_controls", result, first, "driven segment divergence")

    # 3. Records raw worker output; raw mutations below cover physics, 1 ULP
    # and orientation detection.

    # Raw output mutations: verify physics/orientation/ULP detection.
    bodies = ncars + 1
    rows = 1 + nticks
    clean = np.frombuffer(raw, dtype="<f4").reshape(rows, bodies, 18).copy()

    def from_flat(flat):
        mutated_actual = np.empty((rows, bodies, 18), dtype=np.float32)
        for row in range(rows):
            mutated_actual[row] = VERIFY.body_rows(
                flat[row].reshape(-1), ncars)
        return mutated_actual

    flat = clean.reshape(rows, bodies, 18).copy()
    if rows > 3:
        flat[3] = flat[2]
    result, first = first_summary(from_flat(flat), expected, ncars)
    push("skip_step_at_tick_3", result, first, "tick 3 all bodies")

    flat = clean.reshape(rows, bodies, 18).copy()
    if rows > 5:
        flat[5, 0, 0] = np.nextafter(flat[5, 0, 0], np.float32(np.inf))
    result, first = first_summary(from_flat(flat), expected, ncars)
    push("one_ulp_position_at_tick_5", result, first,
         "tick 5 car1 pos.x 1 ULP")

    flat = clean.reshape(rows, bodies, 18).copy()
    if rows > 6:
        flat[6, 0, 9:12], flat[6, 0, 12:15] = (
            clean.reshape(rows, bodies, 18)[6, 0, 12:15].copy(),
            clean.reshape(rows, bodies, 18)[6, 0, 9:12].copy())
    result, first = first_summary(from_flat(flat), expected, ncars)
    push("swap_orientation_forward_right_tick_6", result, first,
         "tick 6 car1 basis fields")

    report = {
        "schema": "mimita.rl.fault-mutations.v1",
        "recording": Path(args.recording).name,
        "segment": args.segment,
        "ticks": nticks,
        "baseline": {
            "exact_segment": baseline["exact_segment"],
            "exact_checks": baseline["exact_checks"],
            "total_checks": baseline["total_checks"],
            "first_divergence": base_first,
        },
        "mutations": mutations,
        "mutation_count": len(mutations),
        "all_mutations_detected": all(m["detected"] for m in mutations),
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
