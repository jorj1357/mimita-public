"""Export an authentic RocketGPU recording segment for Chronos playback.

Produces:
  * native-arena-serialize.bin     exact Arena::Serialize() bytes at the restored
                                   tick-0 state (raw RocketGPU wrapper)
  * production-fullstate.bin       GMIM container accepted directly by MiMITA
                                   rl_physics::Simulation::loadFullState
  * truth.jsonl                    header + one line per tick 0..ticks with
                                   car/ball pose, contacts, dodge/boost flags in
                                   MiMITA units and controls that advance the tick
  * controls.jsonl                 header + per-tick controls (same values)
  * manifest.json                  identity, hashes, units and consumption notes

Normal worker stdout remains the established body verification stream; this
tool reads and tracks its hash.
"""
from __future__ import annotations

import argparse
import hashlib
import json
import os
import struct
import subprocess
import sys
from pathlib import Path

import numpy as np


def vec3(value, default=(0.0, 0.0, 0.0)):
    if not isinstance(value, dict):
        return default
    return (float(value.get("x", default[0])),
            float(value.get("y", default[1])),
            float(value.get("z", default[2])))


def pack_config(config):
    out = bytearray()
    out += struct.pack("<9f", *vec3(config.get("hitbox_size")),
                       *vec3(config.get("hitbox_published")),
                       *vec3(config.get("hitbox_offset")))
    out += struct.pack("<6f", *vec3(config.get("front_wheels_offset")),
                       *vec3(config.get("back_wheels_offset")))
    out += struct.pack("<5f", float(config.get("front_wheel_radius", 0)),
                       float(config.get("back_wheel_radius", 0)),
                       float(config.get("front_suspension_rest", 0)),
                       float(config.get("back_suspension_rest", 0)),
                       float(config.get("dodge_deadzone", 0.5)))
    out += struct.pack("<B", 1 if config.get("three_wheels", 0) else 0)
    out += struct.pack("<H", int(config.get("body", 147)))
    out += struct.pack("<f", float(config.get("spawn_z", 36.02)))
    steer = config.get("steer_angle_curve_deg", [0] * 6)
    powerslide = config.get("powerslide_steer_angle_curve_deg", [0] * 2)
    out += struct.pack("<6f", *(float(x) for x in steer))
    out += struct.pack("<2f", *(float(x) for x in powerslide))
    return bytes(out)


def read_field_bytes(z, key, segment):
    return z[key][segment].tobytes()


def build_payload(path: Path, segment: int, ticks: int):
    with np.load(path, allow_pickle=True) as z:
        meta = json.loads(z["meta"].tobytes())
        if meta.get("controls_only"):
            raise SystemExit("controls-only recordings are not supported")
        seg = meta["segments"][segment]
        ncars = int(meta["ncars"])
        car_log = meta["cars"][seg["cars"]]
        fields = {
            k[2:]: read_field_bytes(z, k, segment)
            for k in z.files if k.startswith("s.")
        }
        start_frame = int(seg["start"])
        nticks = min(int(seg["ticks"]), ticks) if ticks > 0 else int(seg["ticks"])
        frame = [int(x) for x in z["frame"]]
        at = {f: i for i, f in enumerate(frame)}
        payload = bytearray()
        payload += struct.pack("<ii", ncars, nticks)
        for entry in car_log:
            team = int(entry[1][0].get("value", 0))
            payload += struct.pack("<i", team)
            payload += pack_config(entry[1][1])
        payload += struct.pack("<i", len(fields))
        for name, value in sorted(fields.items()):
            encoded = name.encode("utf-8")
            payload += struct.pack("<i", len(encoded)) + encoded
            payload += struct.pack("<Q", len(value)) + value
        mutator = {
            k: v for k, v in seg.get("mutator", {}).items()
            if k != "__type__"
        }
        payload += struct.pack("<i", len(mutator))
        for name, value in sorted(mutator.items()):
            encoded = name.encode("utf-8")
            payload += struct.pack("<i", len(encoded)) + encoded
            payload += struct.pack(
                "<d", float(bool(value)) if isinstance(value, bool)
                else float(value))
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
            elif name in ("set_respawn_slot_override",
                          "set_kickoff_spawn_override"):
                payload += struct.pack("<ii", int(call_args[0]), int(call_args[1]))
            else:
                raise SystemExit(f"unsupported recording call: {name}")
        payload += struct.pack("<B", 1 if seg.get("timer_hold") else 0)
        ctl_arr = z["ctl"]
        frac_arr = z["frac"]
        start_dt_arr = z["start_dt"]
        credit_ticks = z["credit_tick"] if "credit_tick" in z.files else np.zeros(0)
        credit_slots = z["credit_slot"] if "credit_slot" in z.files else np.zeros(0)
        credit_gains = z["credit_gain"] if "credit_gain" in z.files else np.zeros(0)
        credits_by_frame = {}
        for c_tick, c_slot, c_gain in zip(credit_ticks, credit_slots, credit_gains):
            credits_by_frame.setdefault(int(c_tick), []).append(
                (int(c_slot), float(c_gain)))
        controls = []
        for k in range(nticks):
            frame_id = start_frame + k
            i = at[frame_id]
            frame_credits = list(credits_by_frame.get(i, []))
            tick_controls = []
            for car in range(ncars):
                values = [float(x) for x in ctl_arr[i, car]]
                tick_controls.append({
                    "throttle": values[0],
                    "steer": values[1],
                    "pitch": values[2],
                    "yaw": values[3],
                    "roll": values[4],
                    "jump": values[5] != 0,
                    "boost": values[6] != 0,
                    "handbrake": values[7] != 0,
                    "drv": bool(z["drv"][i, car] != 0),
                })
                payload += struct.pack("<5f", *values[:5])
                payload += struct.pack("<BBB", int(values[5] != 0),
                                       int(values[6] != 0),
                                       int(values[7] != 0))
                payload += struct.pack("<B", int(z["drv"][i, car] != 0))
            controls.append(tick_controls)
            payload += struct.pack("<i", len(frame_credits))
            for slot, gain in frame_credits:
                payload += struct.pack("<if", int(slot), float(gain))
            start_dt_value = float(start_dt_arr[i]) if k else -1.0
            payload += struct.pack("<ff", float(frac_arr[i]), start_dt_value)
        return {
            "payload": bytes(payload),
            "ncars": ncars,
            "nticks": nticks,
            "start_frame": start_frame,
            "meta": meta,
            "controls": controls,
            "recording_sha256": hashlib.sha256(path.read_bytes()).hexdigest(),
        }


def sha256_file(path: Path) -> str:
    digest = hashlib.sha256()
    with path.open("rb") as handle:
        for block in iter(lambda: handle.read(1024 * 1024), b""):
            digest.update(block)
    return digest.hexdigest()


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--recording", required=True)
    parser.add_argument("--segment", type=int, default=49)
    parser.add_argument("--ticks", type=int, default=0,
                        help="0 = all segment ticks (capped by recording metadata)")
    parser.add_argument("--worker", required=True)
    parser.add_argument("--collision-mesh-dir",
                        default=".dev/rocketgpu-collision-meshes-reference")
    parser.add_argument("--out-dir", required=True)
    parser.add_argument("--solver-revision",
                        default="506bb8ab02909beedaab4cf6e510e1b59254e197")
    parser.add_argument("--arena-sha256", default="")
    parser.add_argument("--simulation-instance", default="chronos-export")
    args = parser.parse_args()

    recording = Path(args.recording)
    out_dir = Path(args.out_dir)
    out_dir.mkdir(parents=True, exist_ok=True)
    built = build_payload(recording, args.segment, args.ticks)
    nticks = built["nticks"]
    ncars = built["ncars"]
    bodies = ncars + 1

    native_path = out_dir / f"segment{args.segment}-native-arena-serialize.bin"
    production_path = out_dir / f"segment{args.segment}-production-fullstate.bin"
    worker_truth_path = out_dir / ".worker-truth.jsonl"
    for path in (native_path, production_path, worker_truth_path):
        if path.exists():
            path.unlink()

    env = dict(os.environ)
    env["ROCKETGPU_COLLISION_MESH_DIR"] = str(
        Path(args.collision_mesh_dir).resolve())
    proc = subprocess.run(
        [args.worker,
         "--emit-native-state", str(native_path),
         "--emit-production-fullstate", str(production_path),
         "--emit-truth", str(worker_truth_path)],
        input=built["payload"], env=env, stdout=subprocess.PIPE,
        stderr=subprocess.PIPE)
    if proc.returncode != 0:
        raise SystemExit(
            f"worker failed ({proc.returncode}): "
            f"{proc.stderr.decode('utf-8', errors='replace')[-4000:]}")

    expected_bytes = (1 + nticks) * bodies * 18 * 4
    if len(proc.stdout) != expected_bytes:
        raise SystemExit(
            f"worker returned {len(proc.stdout)} bytes, expected {expected_bytes}")
    if not native_path.exists() or native_path.stat().st_size == 0:
        raise SystemExit("worker produced no raw Arena::Serialize bytes")
    if not production_path.exists() or production_path.stat().st_size == 0:
        raise SystemExit("worker produced no production full-state container")
    production_bytes = production_path.read_bytes()
    if production_bytes[:4] != b"GMIM" or struct.unpack_from("<I", production_bytes, 4)[0] != 1:
        raise SystemExit("production full-state header mismatch")

    worker_rows = [json.loads(line) for line in
                   worker_truth_path.read_text(encoding="utf-8").splitlines()
                   if line.strip()]
    if len(worker_rows) != nticks + 1:
        raise SystemExit(
            f"truth rows {len(worker_rows)} != expected {nticks + 1}")

    arena_sha = args.arena_sha256
    if not arena_sha:
        geometry = Path(".dev/rl-physics-gate1/arena-reference-geometry.json")
        if geometry.exists():
            arena_sha = json.loads(
                geometry.read_text(encoding="utf-8")).get("manifest_sha256", "")

    units_note = {
        "length": "metres",
        "velocity": "metres/second",
        "angular_velocity": "radians/second",
        "orientation": "unit quaternion [x,y,z,w] in MiMITA world axes",
        "boost": "0..100 native RocketGPU boost meter",
        "axes": "MiMITA right-handed world: +Z up; car local +X forward",
        "conversion": (
            "RocketGPU compat UU -> MiMITA metres: "
            "[x,y,z]_m = [y_uu/100, -x_uu/100, z_uu/100]; "
            "angular velocity [x,y,z]_rad_s = [wy, -wx, wz]; "
            "orientation = K^-1 * basis columns then quaternion, matching "
            "src/rl_physics/rl_rocketgpu_simulation.cpp"),
    }
    header = {
        "schema": "mimita.rl.truth.v1",
        "kind": "header",
        "recording": recording.name,
        "recording_sha256": built["recording_sha256"],
        "segment": args.segment,
        "start_frame": built["start_frame"],
        "ncars": ncars,
        "ticks": nticks,
        "rows": nticks + 1,
        "tick_rate_hz": 120,
        "engine": "RocketGPU 1.4.1 full-state worker",
        "worker": str(args.worker),
        "solver_revision": args.solver_revision,
        "arena_sha256": arena_sha,
        "simulation_instance": args.simulation_instance,
        "units": units_note,
        "files": {
            "native_arena_serialize": native_path.name,
            "production_fullstate": production_path.name,
            "controls": f"segment{args.segment}-controls.jsonl",
        },
        "controls_semantics": (
            "controls row k are the controls passed to step k -> k+1; the final "
            "truth row (tick=ticks) has no following controls"),
        "native_state_note": (
            "native_arena_serialize.bin is the raw bytes returned by "
            "rocketgpu::compat::Arena::Serialize() after calls/mutator/SetFullState "
            "and before tick 0. production_fullstate.bin is the GMIM container "
            "written by captureNativeState() in rl_rocketgpu_simulation.cpp and "
            "accepted by Simulation::loadFullState()."),
    }
    truth_path = out_dir / f"segment{args.segment}-truth.jsonl"
    controls_path = out_dir / f"segment{args.segment}-controls.jsonl"
    with truth_path.open("w", encoding="utf-8", newline="\n") as truth, \
            controls_path.open("w", encoding="utf-8", newline="\n") as controls_out:
        truth.write(json.dumps(header, separators=(",", ":")) + "\n")
        controls_header = dict(header)
        controls_header["kind"] = "controls_header"
        controls_out.write(json.dumps(controls_header, separators=(",", ":")) + "\n")
        for k, row in enumerate(worker_rows):
            row["frame"] = built["start_frame"] + k
            row["controls"] = built["controls"][k] if k < nticks else None
            truth.write(json.dumps(row, separators=(",", ":")) + "\n")
            if k < nticks:
                controls_out.write(json.dumps({
                    "tick": k,
                    "frame": built["start_frame"] + k,
                    "cars": built["controls"][k],
                }, separators=(",", ":")) + "\n")
    worker_truth_path.unlink()

    manifest = dict(header)
    manifest["kind"] = "manifest"
    manifest["files"] = {
        "native_arena_serialize": {
            "path": native_path.name,
            "sha256": sha256_file(native_path),
            "bytes": native_path.stat().st_size,
        },
        "production_fullstate": {
            "path": production_path.name,
            "sha256": sha256_file(production_path),
            "bytes": production_path.stat().st_size,
        },
        "truth": {
            "path": truth_path.name,
            "sha256": sha256_file(truth_path),
            "bytes": truth_path.stat().st_size,
        },
        "controls": {
            "path": controls_path.name,
            "sha256": sha256_file(controls_path),
            "bytes": controls_path.stat().st_size,
        },
    }
    manifest_path = out_dir / f"segment{args.segment}-manifest.json"
    manifest_path.write_text(
        json.dumps(manifest, indent=2, sort_keys=True) + "\n", encoding="utf-8")
    print(json.dumps(manifest, indent=2, sort_keys=True))
    return 0


if __name__ == "__main__":
    sys.exit(main())
