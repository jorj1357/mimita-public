"""Continuous RocketGPU trajectories without intermediate state restore.

Mirrors the upstream full-state long-run check: start at every Nth segment's
full state, feed recorded inputs continuously, and stop at a missing frame, a
held frame, or a spawn segment start. No state is restored after tick 0.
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


def pack_long(z, meta, seg_index, seg, rows):
    nticks = len(rows)
    ncars = int(meta["ncars"])
    car_log = meta["cars"][seg["cars"]]
    keys = z.files if hasattr(z, "files") else list(z.keys())
    payload = bytearray()
    payload += struct.pack("<ii", ncars, nticks)
    for entry in car_log:
        team = int(entry[1][0].get("value", 0))
        payload += struct.pack("<i", team)
        payload += VERIFY.pack_config(entry[1][1])
    fields = {k[2:]: z[k][seg_index].tobytes()
              for k in keys if k.startswith("s.")}
    payload += struct.pack("<i", len(fields))
    for name, value in sorted(fields.items()):
        encoded = name.encode("utf-8")
        payload += struct.pack("<i", len(encoded)) + encoded
        payload += struct.pack("<Q", len(value)) + value
    mutator = {k: v for k, v in seg.get("mutator", {}).items()
               if k != "__type__"}
    payload += struct.pack("<i", len(mutator))
    for name, value in sorted(mutator.items()):
        encoded = name.encode("utf-8")
        payload += struct.pack("<i", len(encoded)) + encoded
        payload += struct.pack("<d", float(bool(value))
                               if isinstance(value, bool) else float(value))
    calls = list(seg.get("calls", []))
    payload += struct.pack("<i", len(calls))
    for call in calls:
        name = call[0]
        args = call[1] if len(call) > 1 else []
        kwargs = call[2] if len(call) > 2 else {}
        encoded = name.encode("utf-8")
        payload += struct.pack("<i", len(encoded)) + encoded
        if name == "set_car_visit_order":
            ids = [int(x) for x in args[0]]
            payload += struct.pack("<i", len(ids))
            payload += struct.pack(f"<{len(ids)}i", *ids)
            payload += struct.pack("<B", 1 if kwargs.get("game_order") else 0)
        elif name == "set_boost_pad_states":
            pads = args[0]
            payload += struct.pack("<i", len(pads))
            for pad in pads:
                payload += struct.pack(
                    "<fBBHii", float(pad.get("cooldown", 0.0)),
                    int(pad.get("is_active", 0)), int(pad.get("is_big", 0)),
                    int(pad.get("pickup_frac_q", 32768)),
                    int(pad.get("prev_locked_car_id", 0)),
                    int(pad.get("cur_locked_car_id", 0)))
        elif name in ("set_respawn_slot_override", "set_kickoff_spawn_override"):
            payload += struct.pack("<ii", int(args[0]), int(args[1]))
        else:
            raise ValueError(f"unsupported recording call: {name}")
    payload += struct.pack("<B", 1 if seg.get("timer_hold") else 0)
    credits = {}
    if "credit_tick" in keys:
        for ct, cs, cg in zip(z["credit_tick"], z["credit_slot"],
                              z["credit_gain"]):
            credits.setdefault(int(ct), []).append((int(cs), float(cg)))
    ctl, drv = z["ctl"], z["drv"]
    frac, start_dt = z["frac"], z["start_dt"]
    for k, row in enumerate(rows):
        tick = int(seg["start"]) + k
        frame_credits = list(credits.get(int(row), []))
        for car in range(ncars):
            controls = [float(x) for x in ctl[row, car]]
            payload += struct.pack("<5f", *controls[:5])
            payload += struct.pack("<BBB", int(controls[5] != 0),
                                   int(controls[6] != 0), int(controls[7] != 0))
            payload += struct.pack("<B", int(drv[row, car] != 0))
        payload += struct.pack("<i", len(frame_credits))
        for slot, gain in frame_credits:
            payload += struct.pack("<if", int(slot), float(gain))
        start_dt_value = float(start_dt[row]) if k else -1.0
        payload += struct.pack("<ff", float(frac[row]), start_dt_value)
    return bytes(payload), fields


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--data", required=True)
    parser.add_argument("--recording", required=True)
    parser.add_argument("--worker", required=True)
    parser.add_argument("--collision-mesh-dir",
                        default=".dev/rocketgpu-collision-meshes-reference")
    parser.add_argument("--every", type=int, default=10)
    parser.add_argument("--max-runs", type=int)
    parser.add_argument("--max-ticks", type=int, default=10000)
    parser.add_argument("--json", required=True)
    args = parser.parse_args()
    path = Path(args.recording)
    with np.load(path, allow_pickle=True) as zf:
        keys = [k for k in zf.files if k == "meta" or k.startswith("s.") or k in (
            "frame", "ctl", "drv", "held", "frac", "start_dt", "truth",
            "credit_tick", "credit_slot", "credit_gain")]
        z = {k: zf[k] for k in keys}
    meta = json.loads(z["meta"].tobytes())
    if meta.get("controls_only"):
        raise SystemExit("controls-only recordings are excluded from this run")
    frame = [int(x) for x in z["frame"]]
    at = {f: i for i, f in enumerate(frame)}
    held = z["held"]
    ncars = int(meta["ncars"])
    bodies = ncars + 1
    runs = []
    totals = {"runs": 0, "exact_runs": 0, "body_ticks": 0,
              "exact_body_ticks": 0, "scored_ticks": 0, "exact_ticks": 0}
    max_error = {"pos": 0.0, "vel": 0.0, "angvel": 0.0, "rotation": 0.0}
    indices = list(range(0, len(meta["segments"]), args.every))
    for seg_index in indices:
        seg = meta["segments"][seg_index]
        if seg.get("spawn"):
            continue
        if args.max_runs is not None and len(runs) >= args.max_runs:
            break
        rows = []
        tick = 0
        while tick < args.max_ticks:
            frame_id = int(seg["start"]) + tick
            row = at.get(frame_id)
            if row is None:
                break
            if bool(held[row]):
                break
            rows.append(row)
            tick += 1
        if not rows:
            continue
        payload, fields = pack_long(z, meta, seg_index, seg, rows)
        # pack_long uses seg_index variable via closure? Pass explicitly.
        raw = SUITE.run_worker(args.worker, payload, args.collision_mesh_dir)
        n = len(rows)
        expected = np.asarray([z["truth"][row].astype(np.float32)
                               for row in rows])
        if len(raw) != (n + 1) * bodies * 18 * 4:
            raise SystemExit("short worker reply")
        flat = np.frombuffer(raw, dtype="<f4")
        actual = np.empty((n, bodies, 18), dtype=np.float32)
        for k in range(n):
            start = (k + 1) * bodies * 18
            actual[k] = VERIFY.body_rows(flat[start:start + bodies * 18], ncars)
        result = SUITE.compare_segment(actual, expected)
        first = result["first_divergence"]
        if first is not None:
            body = first["body_index"]
            first["body"] = f"car{body + 1}" if body < ncars else "ball"
            first["tick"] = int(first["tick"]) + 1
        runs.append({
            "segment": seg_index,
            "start_frame": int(seg["start"]),
            "ticks": n,
            "exact_run": bool(result["exact_segment"]),
            "exact_checks": result["exact_checks"],
            "total_checks": result["total_checks"],
            "exact_body_ticks": result["exact_body_ticks"],
            "total_body_ticks": result["total_body_ticks"],
            "within_1ulp_checks": result["within_1ulp_checks"],
            "absolute_error_tiers": result["absolute_error_tiers"],
            "first_divergence": first,
            "max_error": result["max_error"],
        })
        totals["runs"] += 1
        totals["exact_runs"] += int(result["exact_segment"])
        totals["body_ticks"] += result["total_body_ticks"]
        totals["exact_body_ticks"] += result["exact_body_ticks"]
        totals["scored_ticks"] += n
        totals["exact_ticks"] += int(result["exact_segment"]) and n
        for key in max_error:
            max_error[key] = max(max_error[key], result["max_error"][key])
    report = {
        "schema": "mimita.rl.longrun-verification.v1",
        "recording": path.name,
        "every": args.every,
        "max_ticks": args.max_ticks,
        "runs": runs,
        "summary": {**totals, "max_error": max_error},
    }
    out = Path(args.json)
    out.parent.mkdir(parents=True, exist_ok=True)
    out.write_text(json.dumps(report, indent=2) + "\n", encoding="utf-8")
    print(json.dumps(report["summary"], indent=2))
    return 0 if totals["exact_runs"] == totals["runs"] else 1


if __name__ == "__main__":
    sys.exit(main())
