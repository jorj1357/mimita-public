"""R-RL-PHYSICS-REPLAY-01 / R-RL-PHYSICS-FAULT-01 verification driver.

Reads a RocketGPU Full-State Suite v3 recording, sends one public-state
segment to the isolated RL physics worker, and compares every tick with truth.
The worker uses the production physics core; this script never writes
simulated state from reference truth after the initial seed.
"""
from __future__ import annotations

import argparse
import json
from pathlib import Path
import struct
import subprocess
import sys

import numpy as np

CAR_SLOTS = 61
BODY_FIELDS = (
    "pos.x", "pos.y", "pos.z",
    "vel.x", "vel.y", "vel.z",
    "angvel.x", "angvel.y", "angvel.z",
    "rot.m00", "rot.m01", "rot.m02",
    "rot.m10", "rot.m11", "rot.m12",
    "rot.m20", "rot.m21", "rot.m22",
)
# Zero tolerance: every mapped field must compare exactly equal (==).
# NaN is always a failure, including NaN against NaN.
TOLERANCE = 0.0


def decode_public_row(row, ncars):
    values = [float(v) for v in row]
    offset = 0
    cars = []
    for _ in range(ncars):
        preset = values[offset]
        team = values[offset + 1]
        state = values[offset + 2:offset + CAR_SLOTS]
        cars.append((preset, team, state))
        offset += CAR_SLOTS
    ball = values[offset:offset + 18]
    ball_asleep = values[offset + 18]
    offset += 19
    pad_count = int(values[offset])
    offset += 1
    pads = []
    for _ in range(pad_count):
        pads.append((values[offset], values[offset + 1], values[offset + 2]))
        offset += 3
    return cars, ball, ball_asleep, pads, offset


def pack_segment(public_row, ncars, ctl, drv, start, ticks, frame_index):
    cars, ball, ball_asleep, pads, _ = decode_public_row(public_row, ncars)
    parts = [struct.pack("<dd", ncars, ticks)]
    values = []
    for preset, team, state in cars:
        values.extend([preset, team, *state])
    values.extend(ball)
    values.append(1.0 if ball_asleep else 0.0)
    values.append(len(pads))
    for x, y, cooldown in pads:
        values.extend([x, y, cooldown])
    parts.append(struct.pack(f"<{len(values)}d", *values))
    tick_values = []
    for k in range(ticks):
        i = frame_index[start + k]
        for j in range(ncars):
            tick_values.extend(float(v) for v in ctl[i, j])
            tick_values.append(1.0 if drv[i, j] else 0.0)
            tick_values.append(0.0)  # credit gain is not used in THE_VOID
    parts.append(struct.pack(f"<{len(tick_values)}d", *tick_values))
    return b"".join(parts)


def run_worker(worker, payload, fault=0, mesh=None, planes=None):
    args = [str(worker)]
    if fault:
        args += ["--fault", str(fault)]
    if mesh:
        args += ["--mesh", str(mesh)]
    if planes:
        args += ["--planes", str(planes)]
    proc = subprocess.run(args, input=payload, stdout=subprocess.PIPE,
                          stderr=subprocess.PIPE)
    if proc.returncode != 0:
        raise RuntimeError(
            f"worker failed ({proc.returncode}): "
            f"{proc.stderr.decode('utf-8', errors='replace')[-2000:]}")
    return proc.stdout


def orientation_error(truth_rows, sim_axes):
    r = np.asarray(truth_rows, dtype=np.float64).reshape(3, 3)
    fwd = sim_axes[0:3]
    right = sim_axes[3:6]
    up = sim_axes[6:9]
    s = np.column_stack([fwd, right, up])
    trace = float(np.trace(r.T @ s))
    return float(np.arccos(np.clip((trace - 1.0) * 0.5, -1.0, 1.0)))


def compare_segment(sim, truth, ncars, ticks):
    bodies = ncars + 1
    # Keep float32 exactly as produced; zero tolerance compares values, not
    # rounded summaries. The worker emits RocketSim UU; truth is UU / 50.
    sim = np.asarray(sim, dtype=np.float32)[:ticks, :bodies]
    ref = np.asarray(truth, dtype=np.float32)[:ticks, :bodies]
    pos = (sim[:, :, 0:3].astype(np.float64) / 50.0).astype(np.float32)
    vel = (sim[:, :, 3:6].astype(np.float64) / 50.0).astype(np.float32)
    ang = sim[:, :, 6:9]
    axes = sim[:, :, 9:18]
    sim_rows = np.stack([
        axes[:, :, 0], axes[:, :, 3], axes[:, :, 6],
        axes[:, :, 1], axes[:, :, 4], axes[:, :, 7],
        axes[:, :, 2], axes[:, :, 5], axes[:, :, 8],
    ], axis=-1).reshape(ticks, bodies, 9)
    actual = np.empty((ticks, bodies, 18), dtype=np.float32)
    actual[:, :, 0:3] = pos
    actual[:, :, 3:6] = vel
    actual[:, :, 6:9] = ang
    actual[:, :, 9:18] = sim_rows
    # Exact numeric equality. NaN fails even if both sides are NaN.
    equal = (actual == ref) & ~np.isnan(actual) & ~np.isnan(ref)
    passed = int(equal.sum())
    total = int(equal.size)
    errors = np.abs(actual.astype(np.float64) - ref.astype(np.float64))
    ulp = np.spacing(np.abs(ref)).astype(np.float32)
    within_1ulp = errors <= ulp.astype(np.float64)
    within_1ulp &= ~np.isnan(actual) & ~np.isnan(ref)
    max_error = {
        "pos": float(errors[:, :, 0:3].max()),
        "vel": float(errors[:, :, 3:6].max()),
        "angvel": float(errors[:, :, 6:9].max()),
        "rotation": float(errors[:, :, 9:18].max()),
    }
    absolute_error = {}
    for key, sl in (("pos", slice(0, 3)), ("vel", slice(3, 6)),
                    ("angvel", slice(6, 9)), ("rotation", slice(9, 18))):
        values = errors[:, :, sl].reshape(-1)
        absolute_error[key] = {
            "mean": float(values.mean()),
            "p50": float(np.percentile(values, 50)),
            "p95": float(np.percentile(values, 95)),
            "p99": float(np.percentile(values, 99)),
            "max": float(values.max()),
        }
    first = None
    hit = np.argwhere(~equal)
    if len(hit):
        k, b, f = (int(hit[0][0]), int(hit[0][1]), int(hit[0][2]))
        first = {
            "tick": k + 1,
            "body": ("car" + str(b + 1)) if b < ncars else "ball",
            "field": BODY_FIELDS[f],
            "error": float(errors[k, b, f]),
            "actual": float(actual[k, b, f]),
            "expected": float(ref[k, b, f]),
            "actual_bits": f"0x{int(actual[k, b, f].view(np.uint32)):08x}",
            "expected_bits": f"0x{int(ref[k, b, f].view(np.uint32)):08x}",
            "tolerance": 0.0,
        }
    return {
        "passed_checks": passed,
        "within_1ulp_checks": int(within_1ulp.sum()),
        "total_checks": total,
        "first_divergence": first,
        "max_error": max_error,
        "absolute_error": absolute_error,
    }


def select_segment(z, meta, requested):
    segments = meta["segments"]
    if requested is not None:
        seg = segments[requested]
        return requested, seg
    ncars = int(meta["ncars"])
    truth = z["truth"]
    frame = z["frame"]
    index = {int(f): i for i, f in enumerate(frame)}
    for n, seg in enumerate(segments):
        ticks = min(int(seg["ticks"]), 120)
        if ticks < 20:
            continue
        rows = [index.get(int(seg["start"]) + k) for k in range(ticks)]
        if any(row is None for row in rows):
            continue
        window = truth[rows]
        if float(window[:, :, 2].min()) > 1.0:
            return n, seg
    raise RuntimeError("no airborne segment found; pass --segment")


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--recording", required=True)
    parser.add_argument("--worker", required=True)
    parser.add_argument("--segment", type=int)
    parser.add_argument("--fault", type=int, default=0, choices=range(0, 7))
    parser.add_argument("--mesh")
    parser.add_argument("--planes")
    parser.add_argument("--json")
    args = parser.parse_args()

    path = Path(args.recording)
    with np.load(path, allow_pickle=True) as z:
        meta = json.loads(z["meta"].tobytes())
        if meta.get("controls_only"):
            raise SystemExit("controls-only recordings are not in this slice")
        ncars = int(meta["ncars"])
        n, seg = select_segment(z, meta, args.segment)
        ticks = min(int(seg["ticks"]), 120)
        frame = [int(v) for v in z["frame"]]
        frame_index = {f: i for i, f in enumerate(frame)}
        payload = pack_segment(
            z["public"][n], ncars, z["ctl"], z["drv"],
            int(seg["start"]), ticks, frame_index)
        truth_rows = []
        for k in range(ticks):
            i = frame_index[int(seg["start"]) + k]
            truth_rows.append(z["truth"][i].astype(np.float64))
        truth = np.asarray(truth_rows)
        payload += struct.pack("<d", -1.0)

    raw = run_worker(args.worker, payload, fault=args.fault, mesh=args.mesh,
                     planes=args.planes)
    bodies = ncars + 1
    expected_bytes = ticks * bodies * 18 * 4
    if len(raw) != expected_bytes:
        raise SystemExit(
            f"worker returned {len(raw)} bytes, expected {expected_bytes}")
    sim = np.frombuffer(raw, dtype="<f4").reshape(ticks, bodies, 18)
    result = compare_segment(sim, truth, ncars, ticks)
    report = {
        "recording": path.name,
        "segment": n,
        "segment_start_frame": int(seg["start"]),
        "ticks": ticks,
        "ncars": ncars,
        "fault": args.fault,
        "mapping": "public-start-state; no per-tick snapping",
        **result,
    }
    text = json.dumps(report, indent=2)
    print(text)
    if args.json:
        out = Path(args.json)
        out.parent.mkdir(parents=True, exist_ok=True)
        out.write_text(text + "\n", encoding="utf-8")
    return 0 if report["first_divergence"] is None else 1


if __name__ == "__main__":
    sys.exit(main())
