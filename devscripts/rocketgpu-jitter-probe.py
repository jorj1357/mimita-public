"""Per-tick vertical jitter trace: recorded reference vs native RocketGPU.

Runs the isolated verified worker with optional wheel-contact diagnostics and
compares z, vertical velocity, geometric suspension compression and wheel
contacts against the recording. Does not change physics constants or the
normal worker output.
"""
from __future__ import annotations

import argparse
import importlib.util
import json
import os
from pathlib import Path
import struct
import subprocess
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


def run_worker_diag(worker, payload, mesh_dir):
    env = dict(os.environ)
    env["ROCKETGPU_COLLISION_MESH_DIR"] = str(Path(mesh_dir).resolve())
    env["ROCKETGPU_WORKER_DIAGNOSTICS"] = "1"
    proc = subprocess.run([worker], input=payload, env=env,
                          stdout=subprocess.PIPE, stderr=subprocess.PIPE)
    if proc.returncode != 0:
        raise RuntimeError(
            f"worker failed ({proc.returncode}): "
            f"{proc.stderr.decode('utf-8', errors='replace')[-3000:]}")
    return proc.stdout


def pack_controls_only(z, meta, seg_index, seg, nticks):
    ncars = int(meta["ncars"])
    payload = bytearray()
    payload += struct.pack("<ii", ncars, nticks)
    for entry in meta["cars"][seg["cars"]]:
        payload += struct.pack("<i", int(entry[1][0].get("value", 0)))
        payload += VERIFY.pack_config(entry[1][1])
    keys = list(z.keys())
    fields = {k[2:]: z[k][seg_index].tobytes()
              for k in keys if k.startswith("s.")}
    payload += struct.pack("<i", len(fields))
    for name, value in sorted(fields.items()):
        e = name.encode()
        payload += struct.pack("<i", len(e)) + e + struct.pack("<Q", len(value)) + value
    mutator = {k: v for k, v in seg.get("mutator", {}).items()
               if k != "__type__"}
    payload += struct.pack("<i", len(mutator))
    for name, value in sorted(mutator.items()):
        e = name.encode()
        payload += struct.pack("<i", len(e)) + e
        payload += struct.pack("<d", float(bool(value))
                               if isinstance(value, bool) else float(value))
    calls = list(seg.get("calls", []))
    payload += struct.pack("<i", len(calls))
    for call in calls:
        name, args = call[0], call[1]
        kwargs = call[2] if len(call) > 2 else {}
        e = name.encode()
        payload += struct.pack("<i", len(e)) + e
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
                    "<fBBHii", float(pad.get("cooldown", 0)),
                    int(pad.get("is_active", 0)), int(pad.get("is_big", 0)),
                    int(pad.get("pickup_frac_q", 32768)),
                    int(pad.get("prev_locked_car_id", 0)),
                    int(pad.get("cur_locked_car_id", 0)))
        elif name in ("set_respawn_slot_override", "set_kickoff_spawn_override"):
            payload += struct.pack("<ii", int(args[0]), int(args[1]))
        else:
            raise ValueError(f"unsupported call {name}")
    payload += struct.pack("<B", 1)  # skip setDriving: controls-only semantics
    frames = [int(x) for x in z["frame"]]
    at = {f: i for i, f in enumerate(frames)}
    perm = seg.get("perm", list(range(ncars)))
    for k in range(nticks):
        row = at[int(seg["start"]) + k]
        for slot in range(ncars):
            c = z["ctl"][row, perm[slot]]
            payload += struct.pack("<5f", *[float(x) for x in c[:5]])
            payload += struct.pack("<BBB", int(c[5] != 0), int(c[6] != 0),
                                   int(c[7] != 0))
            payload += struct.pack("<B", 1)
        payload += struct.pack("<i", 0)
        # controls-only keeps the start frame fraction; NaN leaves mutator value.
        payload += struct.pack("<ff", float("nan"), -1.0)
    return bytes(payload), fields, perm


def body_row_to_columns(row):
    return np.asarray(row, dtype=np.float32)


def suspension_compression(row, config):
    """Geometric suspension compression (BT and mm) for the four wheels.

    Uses RocketGPU's wheel setup and floor-plane raycast formula with the
    recorded/native body pose. Valid for the flat-floor contact windows here.
    """
    pos = np.asarray(row[0:3], dtype=np.float64)
    fwd = np.asarray(row[9:12], dtype=np.float64)
    right = np.asarray(row[12:15], dtype=np.float64)
    up = np.asarray(row[15:18], dtype=np.float64)
    oz = float(config["hitbox_offset"]["z"])
    fronts = config["front_wheels_offset"]
    backs = config["back_wheels_offset"]
    front_rest = float(config["front_suspension_rest"])
    back_rest = float(config["back_suspension_rest"])
    front_radius = float(config["front_wheel_radius"])
    back_radius = float(config["back_wheel_radius"])
    out = []
    for wheel in range(4):
        front = wheel < 2
        left = (wheel % 2) != 0
        offset = dict(fronts if front else backs)
        if left:
            offset["y"] = -float(offset["y"])
        offset["z"] = oz
        rest_pub = (front_rest if front else back_rest) - 12.0
        bone_z = np.floor(np.float32(oz - rest_pub) * 100.0 + 0.5) / 100.0
        rest_uu = oz - bone_z
        radius_uu = front_radius if front else back_radius
        off_bt = np.array([offset["x"], offset["y"], offset["z"]],
                          dtype=np.float64) * 0.02
        source = pos + fwd * off_bt[0] + right * off_bt[1] + up * off_bt[2]
        radius_bt = radius_uu * 0.02
        rest_bt = rest_uu * 0.02
        if up[2] > 1e-6 and source[2] > 0.0:
            trace_len = source[2] / up[2]
            contact = True
            suspension_len = trace_len - radius_bt
            compression = rest_bt - suspension_len
        else:
            contact = False
            compression = 0.0
        out.append({
            "wheel": wheel,
            "contact_geometric": bool(contact),
            "compression_bt": float(compression),
            "compression_mm": float(compression * 500.0),
        })
    return out


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--recording", required=True)
    parser.add_argument("--segment", type=int, required=True)
    parser.add_argument("--car", type=int, required=True,
                        help="0-based car index in recording/arena order")
    parser.add_argument("--tick-start", type=int, required=True)
    parser.add_argument("--tick-end", type=int, required=True)
    parser.add_argument("--controls-only", action="store_true")
    parser.add_argument("--worker", required=True)
    parser.add_argument("--collision-mesh-dir",
                        default=".dev/rocketgpu-collision-meshes-reference")
    parser.add_argument("--json", required=True)
    parser.add_argument("--csv")
    args = parser.parse_args()
    z, meta = load_recording(args.recording)
    seg = meta["segments"][args.segment]
    ncars = int(meta["ncars"])
    bodies = ncars + 1
    nticks = min(int(seg["ticks"]), 120)
    frames = [int(x) for x in z["frame"]]
    at = {f: i for i, f in enumerate(frames)}
    perm = list(range(ncars))
    if args.controls_only:
        if not meta.get("controls_only"):
            raise SystemExit("--controls-only requested for normal recording")
        payload, fields, perm = pack_controls_only(
            z, meta, args.segment, seg, nticks)
        timer_hold = True
    else:
        payload, fields, truth = SUITE.pack_segment_payload(
            z, meta, args.segment, nticks)
        # SUITE pack returns bytes; truth unused here
    raw = run_worker_diag(args.worker, payload, args.collision_mesh_dir)
    rows = 1 + nticks
    body_row_bytes = bodies * 18 * 4
    diag_row_bytes = ncars * 5
    if len(raw) != rows * (body_row_bytes + diag_row_bytes):
        raise SystemExit(f"unexpected diagnostic reply {len(raw)} != "
                         f"{rows * (body_row_bytes + diag_row_bytes)}")
    native_bodies = np.empty((rows, bodies, 18), dtype=np.float32)
    ref_bodies = np.empty((rows, bodies, 18), dtype=np.float32)
    diag = np.empty((rows, ncars, 5), dtype=np.uint8)
    native_bodies[0] = VERIFY.body_rows(
        np.frombuffer(raw[:body_row_bytes], dtype="<f4"), ncars)
    ref_bodies[0] = VERIFY.body_rows(
        VERIFY.state_initial_bodies(fields, ncars).reshape(-1), ncars)
    diag[0] = np.frombuffer(
        raw[body_row_bytes:body_row_bytes + diag_row_bytes],
        dtype=np.uint8).reshape(ncars, 5)
    P = list(perm) + [ncars]
    for k in range(nticks):
        row = at[int(seg["start"]) + k]
        offset = (1 + k) * (body_row_bytes + diag_row_bytes)
        native_bodies[k + 1] = VERIFY.body_rows(
            np.frombuffer(raw[offset:offset + body_row_bytes], dtype="<f4"),
            ncars)
        diag[k + 1] = np.frombuffer(
            raw[offset + body_row_bytes:offset + body_row_bytes + diag_row_bytes],
            dtype=np.uint8).reshape(ncars, 5)
        ref_bodies[k + 1] = z["truth"][row][P]
    # Optional v5 API reference wheel states.
    name = Path(args.recording).name[:-len(".npz")]
    v5_path = (Path(".dev/references/rocketgpu/fullstate-suite-v5/data") /
               f"{name}.api.npz")
    api_wheels = None
    api_on_ground = None
    if v5_path.exists():
        with np.load(v5_path, allow_pickle=True) as z5:
            if int(z5["frame"][0]) == int(frames[0]) and len(z5["frame"]) == len(frames):
                api_wheels = z5["game_x_wheels"]
                api_on_ground = z5["game_x_on_ground"]
    entry = meta["cars"][seg["cars"]][args.car]
    config = entry[1][1]
    # Determine reference/native row for car: worker body order matches
    # meta arena order; controls-only perm is identity in sampled files.
    car = args.car
    trace = []
    for k in range(args.tick_start, min(args.tick_end, nticks - 1) + 1):
        worker_row = k + 1
        row_index = at[int(seg["start"]) + k]
        nrow = native_bodies[worker_row, car]
        rrow = ref_bodies[worker_row, car]
        ref_api_wheels = (api_wheels[row_index, car].tolist()
                          if api_wheels is not None else None)
        ref_api_onground = (int(api_on_ground[row_index, car])
                            if api_on_ground is not None else None)
        ncomp = suspension_compression(nrow, config)
        rcomp = suspension_compression(rrow, config)
        nwheels = [int(x) for x in diag[worker_row, car, :4]]
        nong = int(diag[worker_row, car, 4])
        trace.append({
            "segment_tick": k,
            "frame": int(seg["start"]) + k,
            "reference_z_bt": float(rrow[2]),
            "native_z_bt": float(nrow[2]),
            "z_equal_bits": bool(rrow[2:3].tobytes() == nrow[2:3].tobytes()),
            "reference_vz_bt_s": float(rrow[5]),
            "native_vz_bt_s": float(nrow[5]),
            "vz_equal_bits": bool(rrow[5:6].tobytes() == nrow[5:6].tobytes()),
            "reference_wheels_api": ref_api_wheels,
            "reference_on_ground_api": ref_api_onground,
            "native_wheels": nwheels,
            "native_on_ground": nong,
            "reference_compression_mm": [x["compression_mm"] for x in rcomp],
            "native_compression_mm": [x["compression_mm"] for x in ncomp],
            "reference_compression_bt": [x["compression_bt"] for x in rcomp],
            "native_compression_bt": [x["compression_bt"] for x in ncomp],
        })
    # Oscillation metrics over requested window.
    zr = np.array([t["reference_z_bt"] for t in trace], dtype=np.float64)
    zn = np.array([t["native_z_bt"] for t in trace], dtype=np.float64)
    vzr = np.array([t["reference_vz_bt_s"] for t in trace], dtype=np.float64)
    sign = np.sign(vzr)
    nonzero = sign != 0
    flips = int(np.sum(sign[1:][nonzero[1:] & nonzero[:-1]] !=
                       sign[:-1][nonzero[1:] & nonzero[:-1]]))
    summary = {
        "ticks_compared": len(trace),
        "z_equal_bits_all": bool(all(t["z_equal_bits"] for t in trace)),
        "vz_equal_bits_all": bool(all(t["vz_equal_bits"] for t in trace)),
        "z_peak_to_peak_reference_mm": float((zr.max() - zr.min()) * 500.0),
        "z_peak_to_peak_native_mm": float((zn.max() - zn.min()) * 500.0),
        "z_min_reference_bt": float(zr.min()),
        "z_max_reference_bt": float(zr.max()),
        "vz_sign_flips_reference": flips,
        "vz_min_reference_bt_s": float(vzr.min()),
        "vz_max_reference_bt_s": float(vzr.max()),
        "reference_wheel_contact_all_true": (
            bool(all(all(w == 1 for w in t["reference_wheels_api"])
                     for t in trace))
            if trace and trace[0]["reference_wheels_api"] is not None else None),
        "native_wheel_contact_all_true": bool(
            all(all(w == 1 for w in t["native_wheels"]) for t in trace)),
        "reference_compression_range_mm": [
            min(min(t["reference_compression_mm"]) for t in trace),
            max(max(t["reference_compression_mm"]) for t in trace)],
        "native_compression_range_mm": [
            min(min(t["native_compression_mm"]) for t in trace),
            max(max(t["native_compression_mm"]) for t in trace)],
        "max_compression_abs_diff_mm": max(
            abs(a - b) for t in trace
            for a, b in zip(t["reference_compression_mm"],
                            t["native_compression_mm"])),
        "solver_revision": "506bb8ab02909beedaab4cf6e510e1b59254e197",
    }
    report = {
        "schema": "mimita.rl.vertical-jitter-trace.v1",
        "recording": Path(args.recording).name,
        "recording_sha256": __import__("hashlib").sha256(
            Path(args.recording).read_bytes()).hexdigest(),
        "segment": args.segment,
        "segment_start_frame": int(seg["start"]),
        "car_index": car,
        "tick_start": args.tick_start,
        "tick_end": args.tick_end,
        "controls_only": bool(args.controls_only),
        "worker": args.worker,
        "summary": summary,
        "trace": trace,
    }
    out = Path(args.json)
    out.parent.mkdir(parents=True, exist_ok=True)
    out.write_text(json.dumps(report, indent=2) + "\n", encoding="utf-8")
    if args.csv:
        import csv
        with open(args.csv, "w", newline="", encoding="utf-8") as fh:
            writer = csv.writer(fh)
            writer.writerow([
                "segment_tick", "frame", "ref_z_bt", "native_z_bt",
                "ref_vz_bt_s", "native_vz_bt_s",
                "ref_wheels", "native_wheels",
                "ref_compression_mm", "native_compression_mm"])
            for t in trace:
                writer.writerow([
                    t["segment_tick"], t["frame"],
                    f"{t['reference_z_bt']:.9g}", f"{t['native_z_bt']:.9g}",
                    f"{t['reference_vz_bt_s']:.9g}",
                    f"{t['native_vz_bt_s']:.9g}",
                    t["reference_wheels_api"], t["native_wheels"],
                    [round(x, 6) for x in t["reference_compression_mm"]],
                    [round(x, 6) for x in t["native_compression_mm"]]])
    print(json.dumps(summary, indent=2))
    return 0


if __name__ == "__main__":
    sys.exit(main())
