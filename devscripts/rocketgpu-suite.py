"""Batch RocketGPU full-state verification over v3 recordings.

Loads each NPZ once, builds native full-state worker payloads per segment
(including drv, held, mutator, recording calls and credit gains), steps the
isolated RocketGPU worker, and aggregates exact/ULP/absolute metrics.
No truth state is written back after tick 0; no snapping is performed.
"""
from __future__ import annotations

import argparse
import hashlib
import importlib.util
import json
from pathlib import Path
import struct
import subprocess
import sys

import numpy as np

ROOT = Path(__file__).resolve().parents[1]
SPEC = importlib.util.spec_from_file_location(
    "rocketgpu_fullstate_verify", ROOT / "devscripts" / "rocketgpu-fullstate-verify.py")
VERIFY = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(VERIFY)


def pack_segment_payload(z, meta, n, nticks):
    seg = meta["segments"][n]
    ncars = int(meta["ncars"])
    car_log = meta["cars"][seg["cars"]]
    if len(car_log) != ncars:
        raise ValueError("car log length does not match ncars")
    keys = z.files if hasattr(z, "files") else list(z.keys())
    fields = {
        k[2:]: z[k][n].tobytes()
        for k in keys if k.startswith("s.")
    }
    frame = [int(x) for x in z["frame"]]
    at = {f: i for i, f in enumerate(frame)}
    payload = bytearray()
    payload += struct.pack("<ii", ncars, nticks)
    for entry in car_log:
        team = int(entry[1][0].get("value", 0))
        payload += struct.pack("<i", team)
        payload += VERIFY.pack_config(entry[1][1])
    payload += struct.pack("<i", len(fields))
    for name, value in sorted(fields.items()):
        encoded = name.encode("utf-8")
        payload += struct.pack("<i", len(encoded)) + encoded
        payload += struct.pack("<Q", len(value)) + value
    mutator = {k: v for k, v in seg.get("mutator", {}).items() if k != "__type__"}
    payload += struct.pack("<i", len(mutator))
    for name, value in sorted(mutator.items()):
        encoded = name.encode("utf-8")
        payload += struct.pack("<i", len(encoded)) + encoded
        packed = float(bool(value)) if isinstance(value, bool) else float(value)
        payload += struct.pack("<d", packed)
    calls = list(seg.get("calls", []))
    payload += struct.pack("<i", len(calls))
    for call in calls:
        name = call[0]
        call_args = call[1] if len(call) > 1 else []
        kwargs = call[2] if len(call) > 2 else {}
        encoded = name.encode("utf-8")
        payload += struct.pack("<i", len(encoded)) + encoded
        if name == "set_car_visit_order":
            ids = [int(x) for x in call_args[0]]
            payload += struct.pack("<i", len(ids))
            payload += struct.pack(f"<{len(ids)}i", *ids)
            payload += struct.pack("<B", 1 if kwargs.get("game_order") else 0)
        elif name == "set_boost_pad_states":
            pads = call_args[0]
            payload += struct.pack("<i", len(pads))
            for pad in pads:
                payload += struct.pack(
                    "<fBBHii",
                    float(pad.get("cooldown", 0.0)),
                    int(pad.get("is_active", 0)),
                    int(pad.get("is_big", 0)),
                    int(pad.get("pickup_frac_q", 32768)),
                    int(pad.get("prev_locked_car_id", 0)),
                    int(pad.get("cur_locked_car_id", 0)))
        elif name in ("set_respawn_slot_override", "set_kickoff_spawn_override"):
            payload += struct.pack("<ii", int(call_args[0]), int(call_args[1]))
        else:
            raise ValueError(f"unsupported recording call: {name}")
    payload += struct.pack("<B", 1 if seg.get("timer_hold") else 0)
    credits_by_frame = {}
    if "credit_tick" in keys:
        for c_tick, c_slot, c_gain in zip(
                z["credit_tick"], z["credit_slot"], z["credit_gain"]):
            credits_by_frame.setdefault(int(c_tick), []).append(
                (int(c_slot), float(c_gain)))
    ctl_arr = z["ctl"]
    drv_arr = z["drv"]
    frac_arr = z["frac"]
    start_dt_arr = z["start_dt"]
    held_arr = z["held"]
    for k in range(nticks):
        frame_id = int(seg["start"]) + k
        i = at[frame_id]
        frame_credits = list(credits_by_frame.get(i, []))
        for car in range(ncars):
            controls = [float(x) for x in ctl_arr[i, car]]
            payload += struct.pack("<5f", *controls[:5])
            payload += struct.pack("<BBB", int(controls[5] != 0),
                                   int(controls[6] != 0), int(controls[7] != 0))
            payload += struct.pack("<B", int(drv_arr[i, car] != 0))
        payload += struct.pack("<i", len(frame_credits))
        for slot, gain in frame_credits:
            payload += struct.pack("<if", int(slot), float(gain))
        start_dt_value = float(start_dt_arr[i]) if k else -1.0
        payload += struct.pack("<ff", float(frac_arr[i]), start_dt_value)
    truth_arr = z["truth"]
    truth = np.asarray([
        truth_arr[at[int(seg["start"]) + k]].astype(np.float32)
        for k in range(nticks)])
    return bytes(payload), fields, truth


def run_worker(worker, payload, mesh_dir):
    import os
    env = dict(os.environ)
    env["ROCKETGPU_COLLISION_MESH_DIR"] = str(Path(mesh_dir).resolve())
    proc = subprocess.run([worker], input=payload, env=env,
                          stdout=subprocess.PIPE, stderr=subprocess.PIPE)
    if proc.returncode != 0:
        raise RuntimeError(
            f"worker failed ({proc.returncode}): "
            f"{proc.stderr.decode('utf-8', errors='replace')[-2000:]}")
    return proc.stdout


def compare_segment(actual_all, expected_all, tick_rows=None):
    if tick_rows is None:
        tick_rows = list(range(actual_all.shape[0]))
    finite = np.isfinite(actual_all) & np.isfinite(expected_all)
    equal = (actual_all == expected_all) & finite
    errors = np.abs(actual_all.astype(np.float64)
                    - expected_all.astype(np.float64))
    ulp = VERIFY.float_ulp_error(actual_all, expected_all)
    within_1ulp = (ulp <= 1) & finite
    exact_checks = int(equal.sum())
    total_checks = int(equal.size)
    exact_body_ticks = int(equal.all(axis=2).sum()) if equal.size else 0
    total_body_ticks = int(actual_all.shape[0] * actual_all.shape[1])
    first = None
    hit = np.argwhere(~equal)
    if len(hit):
        row, body, field = (int(hit[0][0]), int(hit[0][1]), int(hit[0][2]))
        first = {
            "tick": int(tick_rows[row]) if row < len(tick_rows) else row,
            "body_index": body,
            "field_index": field,
            "field": VERIFY.BODY_FIELDS[field],
            "expected": float(expected_all[row, body, field]),
            "actual": float(actual_all[row, body, field]),
            "absolute_error": float(errors[row, body, field]),
            "ulp_error": int(ulp[row, body, field]),
            "expected_bits": VERIFY.bits_hex(expected_all[row, body, field]),
            "actual_bits": VERIFY.bits_hex(actual_all[row, body, field]),
        }
    if errors.size:
        max_error = {
            scope: float(errors[:, :, sl].max())
            for scope, sl in VERIFY.SCOPES
        }
        tiers = {label: int((errors <= tier).sum())
                 for label, tier in zip(VERIFY.ERROR_TIER_LABELS,
                                        VERIFY.ERROR_TIERS)}
        tiers[">10 mm"] = int((errors > VERIFY.ERROR_TIERS[-1]).sum())
        mean_error = float(errors.mean())
        p95_error = float(np.percentile(errors, 95))
        p99_error = float(np.percentile(errors, 99))
    else:
        max_error = {scope: 0.0 for scope, _ in VERIFY.SCOPES}
        tiers = {label: 0 for label in VERIFY.ERROR_TIER_LABELS}
        tiers[">10 mm"] = 0
        mean_error = 0.0
        p95_error = 0.0
        p99_error = 0.0
    return {
        "exact_checks": exact_checks,
        "total_checks": total_checks,
        "exact_body_ticks": exact_body_ticks,
        "total_body_ticks": total_body_ticks,
        "exact_segment": bool(total_checks > 0 and exact_checks == total_checks),
        "within_1ulp_checks": int(within_1ulp.sum()),
        "exact_segments": 1 if (total_checks > 0 and exact_checks == total_checks) else 0,
        "absolute_error_tiers": tiers,
        "max_error": max_error,
        "first_divergence": first,
        "mean_error": mean_error,
        "p95_error": p95_error,
        "p99_error": p99_error,
    }


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--data", required=True)
    parser.add_argument("--worker", required=True)
    parser.add_argument("--collision-mesh-dir",
                        default=".dev/rocketgpu-collision-meshes-reference")
    parser.add_argument("--glob", default="*.npz")
    parser.add_argument("--recording")
    parser.add_argument("--max-files", type=int)
    parser.add_argument("--max-segments", type=int)
    parser.add_argument("--min-ticks", type=int, default=20)
    parser.add_argument("--segment-start", type=int, default=0)
    parser.add_argument("--segment-end", type=int)
    parser.add_argument("--segment-step", type=int, default=1)
    parser.add_argument("--json", required=True)
    args = parser.parse_args()
    data = Path(args.data)
    files = ([Path(args.recording)] if args.recording
             else sorted(data.glob(args.glob)))
    if args.max_files:
        files = files[:args.max_files]
    report = {
        "schema": "mimita.rl.suite-verification.v1",
        "data": str(data),
        "worker": args.worker,
        "records": [],
        "summary": {},
    }
    totals = {
        "segments": 0,
        "exact_segments": 0,
        "exact_checks": 0,
        "total_checks": 0,
        "exact_body_ticks": 0,
        "total_body_ticks": 0,
        "within_1ulp_checks": 0,
    }
    all_errors_samples = []
    tier_totals = {}
    mean_errors = []
    p95_errors = []
    p99_errors = []
    worst_first = []
    max_error = {"pos": 0.0, "vel": 0.0, "angvel": 0.0, "rotation": 0.0}
    for file_index, path in enumerate(files):
        try:
            with np.load(path, allow_pickle=True) as z_file:
                z = {key: z_file[key] for key in z_file.files
                     if key == "meta" or key.startswith("s.") or key in (
                         "frame", "ctl", "drv", "held", "frac", "start_dt",
                         "truth", "credit_tick", "credit_slot", "credit_gain")}
                meta = json.loads(z["meta"].tobytes())
                at = {int(x): i for i, x in enumerate(z["frame"])}
                if meta.get("controls_only"):
                    report["records"].append(
                        {"recording": path.name, "skipped": "controls_only"})
                    continue
                nseg = len(meta["segments"])
                indices = list(range(nseg))
                indices = [i for i in indices if i >= args.segment_start]
                if args.segment_end is not None:
                    indices = [i for i in indices if i < args.segment_end]
                indices = indices[::max(1, args.segment_step)]
                if args.max_segments is not None:
                    indices = indices[:args.max_segments]
                record = {"recording": path.name, "segments": []}
                for n in indices:
                    seg = meta["segments"][n]
                    nticks = min(int(seg["ticks"]), 120)
                    if nticks < args.min_ticks:
                        continue
                    try:
                        payload, fields, truth = pack_segment_payload(
                            z, meta, n, nticks)
                        raw = run_worker(args.worker, payload,
                                         args.collision_mesh_dir)
                    except Exception as error:
                        record["segments"].append(
                            {"segment": n, "error": str(error)})
                        continue
                    bodies = int(meta["ncars"]) + 1
                    rows = 1 + nticks
                    expected_bytes = rows * bodies * 18 * 4
                    if len(raw) != expected_bytes:
                        record["segments"].append({
                            "segment": n,
                            "error": f"short worker reply {len(raw)} != {expected_bytes}"})
                        continue
                    flat = np.frombuffer(raw, dtype="<f4")
                    actual_all = np.empty((rows, bodies, 18), dtype=np.float32)
                    expected_all = np.empty((rows, bodies, 18), dtype=np.float32)
                    ncars = int(meta["ncars"])
                    actual_all[0] = VERIFY.body_rows(
                        flat[:bodies * 18], ncars)
                    expected_all[0] = VERIFY.body_rows(
                        VERIFY.state_initial_bodies(fields, ncars)
                        .reshape(-1), ncars)
                    for k in range(nticks):
                        start = (1 + k) * bodies * 18
                        actual_all[k + 1] = VERIFY.body_rows(
                            flat[start:start + bodies * 18], ncars)
                        expected_all[k + 1] = truth[k]
                    tick0_equal = (actual_all[0] == expected_all[0])
                    tick0_exact = int(tick0_equal.sum())
                    tick0_total = int(tick0_equal.size)
                    scored_rows = []
                    skipped_held = 0
                    skipped_spawn = 0
                    for k in range(nticks):
                        frame_id = int(seg["start"]) + k
                        if bool(seg.get("spawn", False)) and k == 0:
                            skipped_spawn += 1
                            continue
                        if bool(z["held"][at[frame_id]]):
                            skipped_held += 1
                            continue
                        scored_rows.append(k + 1)
                    scored_idx = np.asarray(scored_rows, dtype=np.int64)
                    if len(scored_idx):
                        scored_actual = actual_all[scored_idx]
                        scored_expected = expected_all[scored_idx]
                    else:
                        scored_actual = np.zeros((0, bodies, 18), dtype=np.float32)
                        scored_expected = np.zeros((0, bodies, 18), dtype=np.float32)
                    result = compare_segment(
                        scored_actual, scored_expected, scored_rows)
                    result["segment"] = n
                    result["start_frame"] = int(seg["start"])
                    result["ticks"] = nticks
                    result["scored_ticks"] = len(scored_rows)
                    result["skipped_held_ticks"] = skipped_held
                    result["skipped_spawn_ticks"] = skipped_spawn
                    result["tick0_restoration"] = {
                        "exact_field_checks": tick0_exact,
                        "total_field_checks": tick0_total,
                        "exact": bool(tick0_exact == tick0_total),
                    }
                    if result["first_divergence"] is not None:
                        body = result["first_divergence"]["body_index"]
                        result["first_divergence"]["body"] = (
                            f"car{body + 1}" if body < ncars else "ball")
                    record["segments"].append(result)
                    totals["candidates"] = totals.get("candidates", 0) + 1
                    totals["tick0_exact_fields"] = totals.get(
                        "tick0_exact_fields", 0) + tick0_exact
                    totals["tick0_total_fields"] = totals.get(
                        "tick0_total_fields", 0) + tick0_total
                    totals["skipped_held_ticks"] = totals.get(
                        "skipped_held_ticks", 0) + skipped_held
                    totals["skipped_spawn_ticks"] = totals.get(
                        "skipped_spawn_ticks", 0) + skipped_spawn
                    if not len(scored_rows):
                        totals["unscored_segments"] = totals.get(
                            "unscored_segments", 0) + 1
                        continue
                    totals["segments"] += 1
                    totals["exact_segments"] += result["exact_segments"]
                    totals["exact_checks"] += result["exact_checks"]
                    totals["total_checks"] += result["total_checks"]
                    totals["exact_body_ticks"] += result["exact_body_ticks"]
                    totals["total_body_ticks"] += result["total_body_ticks"]
                    totals["within_1ulp_checks"] += result["within_1ulp_checks"]
                    for key, value in result["absolute_error_tiers"].items():
                        tier_totals[key] = tier_totals.get(key, 0) + value
                    for key in max_error:
                        max_error[key] = max(max_error[key],
                                             result["max_error"][key])
                    mean_errors.append(result["mean_error"])
                    p95_errors.append(result["p95_error"])
                    p99_errors.append(result["p99_error"])
                    if result["first_divergence"] is not None and len(worst_first) < 50:
                        worst_first.append({
                            "recording": path.name,
                            "segment": n,
                            "start_frame": int(seg["start"]),
                            **result["first_divergence"],
                        })
                report["records"].append(record)
        except Exception as error:
            report["records"].append({"recording": path.name, "error": str(error)})
        if (file_index + 1) % 10 == 0:
            print(f"[SUITE] {file_index + 1}/{len(files)} files, "
                  f"{totals['segments']} segments, "
                  f"{totals['exact_segments']} exact", flush=True)
    report["summary"] = {
        **totals,
        "exact_field_rate": (totals["exact_checks"] / totals["total_checks"]
                             if totals["total_checks"] else 0.0),
        "exact_segment_rate": (totals["exact_segments"] / totals["segments"]
                               if totals["segments"] else 0.0),
        "absolute_error_tiers": tier_totals,
        "max_error": max_error,
        "solver_revision": "506bb8ab02909beedaab4cf6e510e1b59254e197",
        "arena_sha256": (json.loads(Path(
            ".dev/rl-physics-gate1/arena-reference-geometry.json").read_text(
                encoding="utf-8")).get("manifest_sha256", "")
            if Path(".dev/rl-physics-gate1/arena-reference-geometry.json").exists()
            else ""),
        "build_generation": (json.loads(Path("build/game/current.json").read_text(
            encoding="utf-8")).get("generation")
            if Path("build/game/current.json").exists() else None),
        "absolute_error_stats": {
            "mean_of_segment_means": (float(np.mean(mean_errors))
                                      if mean_errors else 0.0),
            "max_of_segment_p95": (float(max(p95_errors))
                                   if p95_errors else 0.0),
            "max_of_segment_p99": (float(max(p99_errors))
                                   if p99_errors else 0.0),
            "max": float(max(max_error.values())) if max_error else 0.0,
        },
        "first_divergences": worst_first,
    }
    out = Path(args.json)
    out.parent.mkdir(parents=True, exist_ok=True)
    out.write_text(json.dumps(report, indent=2) + "\n", encoding="utf-8")
    print(json.dumps(report["summary"], indent=2))
    return 0 if totals["exact_segments"] == totals["segments"] else 1


if __name__ == "__main__":
    sys.exit(main())
