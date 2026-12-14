"""Drive the isolated RocketGPU full-state worker and prove segment restoration."""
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

CONFIG_FIELDS = (
    "hitbox_size", "hitbox_published", "hitbox_offset",
    "front_wheels_offset", "back_wheels_offset",
    "front_wheel_radius", "back_wheel_radius",
    "front_suspension_rest", "back_suspension_rest", "dodge_deadzone",
)
CURVE_FIELDS = ("steer_angle_curve_deg", "powerslide_steer_angle_curve_deg")


def vec3(value, default=(0.0, 0.0, 0.0)):
    if not isinstance(value, dict):
        return default
    return (float(value.get("x", default[0])), float(value.get("y", default[1])),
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


def read_field_bytes(z, key, row):
    return z[key][row].tobytes()


def state_initial_bodies(fields, ncars):
    """Expected tick-0 body rows from the full state field bytes."""
    def f32(key, offset, count=3):
        raw = fields[key]
        return np.frombuffer(raw, dtype="<f4", count=count, offset=offset)

    bodies = []
    for car in range(ncars):
        off = car * 12
        bodies.append(np.concatenate([
            f32("car_states.pos_bt", off),
            f32("car_states.vel_bt", off),
            f32("car_states.internal_ang_vel", off),
            f32("car_states.basis_forward", off),
            f32("car_states.basis_right", off),
            f32("car_states.basis_up", off),
        ]))
    bodies.append(np.concatenate([
        f32("ball_states.pos_bt", 0),
        f32("ball_states.vel_bt", 0),
        f32("ball_states.ang_vel", 0),
        f32("ball_states.basis_forward", 0),
        f32("ball_states.basis_right", 0),
        f32("ball_states.basis_up", 0),
    ]))
    return np.asarray(bodies, dtype=np.float32)


def body_rows(flat, ncars):
    rows = []
    stride = 18
    for body in range(ncars + 1):
        row = np.asarray(flat[body * stride:(body + 1) * stride], dtype=np.float32)
        basis = row[9:18]
        # truth stores the basis by rows; worker gives columns fwd/right/up.
        row = row.copy()
        row[9:18] = np.array(
            [[basis[0], basis[3], basis[6]],
             [basis[1], basis[4], basis[7]],
             [basis[2], basis[5], basis[8]]], dtype=np.float32).reshape(9)
        rows.append(row)
    return np.asarray(rows)


BODY_FIELDS = (
    "pos.x", "pos.y", "pos.z",
    "vel.x", "vel.y", "vel.z",
    "angvel.x", "angvel.y", "angvel.z",
    "basis_fwd.x", "basis_fwd.y", "basis_fwd.z",
    "basis_right.x", "basis_right.y", "basis_right.z",
    "basis_up.x", "basis_up.y", "basis_up.z",
)
# Parent-spec absolute-error tiers converted from millimetres to Bullet units
# (1 BT = 50 UU = 0.5 m = 500 mm).
ERROR_TIER_MM = (0.01, 0.1, 1.0, 10.0)
ERROR_TIERS = tuple(v / 500.0 for v in ERROR_TIER_MM)
ERROR_TIER_LABELS = tuple(f"<={v:g} mm" for v in ERROR_TIER_MM)
SCOPES = (
    ("pos", slice(0, 3)),
    ("vel", slice(3, 6)),
    ("angvel", slice(6, 9)),
    ("rotation", slice(9, 18)),
)


def float_ulp_error(actual, expected):
    a = np.asarray(actual, dtype=np.float32).view(np.uint32).astype(np.uint64)
    e = np.asarray(expected, dtype=np.float32).view(np.uint32).astype(np.uint64)
    ao = np.where((a & 0x80000000) != 0, (~a) & 0xFFFFFFFF, a | 0x80000000)
    eo = np.where((e & 0x80000000) != 0, (~e) & 0xFFFFFFFF, e | 0x80000000)
    return np.abs(ao.astype(np.int64) - eo.astype(np.int64))


def bits_hex(value):
    return f"0x{int(np.asarray(value, dtype=np.float32).view(np.uint32)):08x}"


def field_components(index):
    name = BODY_FIELDS[index]
    base, comp = name.rsplit(".", 1)
    return base, comp


def identity_metadata(args, mesh_dir):
    solver_revision = args.solver_revision
    if not solver_revision:
        pin = Path("config/reference/rocketgpu-upstream.json")
        if pin.exists():
            data = json.loads(pin.read_text(encoding="utf-8"))
            solver_revision = (data.get("revision") or data.get("commit")
                               or data.get("commit_sha") or "")
    if not solver_revision:
        solver_revision = "506bb8ab02909beedaab4cf6e510e1b59254e197"
    arena_sha = args.arena_sha256
    if not arena_sha:
        report = Path(".dev/rl-physics-gate1/arena-reference-geometry.json")
        if mesh_dir.resolve() == Path(
                ".dev/rocketgpu-collision-meshes-reference").resolve() and report.exists():
            arena_sha = json.loads(report.read_text(encoding="utf-8")).get(
                "manifest_sha256", "")
        if not arena_sha:
            digest = hashlib.sha256()
            for slot in range(16):
                f = mesh_dir / "soccar" / f"mesh_{slot}.cmf"
                if f.exists():
                    digest.update(f.read_bytes())
            arena_sha = digest.hexdigest()
    generation = args.build_generation
    if generation is None:
        current = Path("build/game/current.json")
        if current.exists():
            generation = json.loads(current.read_text(encoding="utf-8")).get(
                "generation")
    return solver_revision, arena_sha, generation


def divergence_event(status, simulation_instance, recording_name,
                     recording_sha, segment, tick, body_index, body_names,
                     field_index, actual, expected, solver_revision,
                     arena_sha, generation):
    expected_abs = None
    absolute_error = None
    if np.isfinite(actual) and np.isfinite(expected):
        absolute_error = abs(float(actual) - float(expected))
    expected_value = float(expected) if np.isfinite(expected) else None
    actual_value = float(actual) if np.isfinite(actual) else None
    name = body_names[body_index]
    field_name, component = field_components(field_index)
    return {
        "schema": "mimita.rl.divergence.v1",
        "event": "rl.physics.divergence",
        "status": status,
        "simulation_instance": simulation_instance,
        "recording": {"name": recording_name, "sha256": recording_sha},
        "segment": int(segment),
        "tick": int(tick),
        "entity": {
            "name": name,
            "index": int(body_index),
            "kind": "ball" if name == "ball" else "car",
        },
        "field": {
            "name": field_name,
            "component": component,
            "index": int(field_index),
            "canonical": BODY_FIELDS[field_index],
        },
        "expected": expected_value,
        "actual": actual_value,
        "absolute_error": absolute_error,
        "ulp_error": int(float_ulp_error(actual, expected)),
        "expected_bits": bits_hex(expected),
        "actual_bits": bits_hex(actual),
        "solver_revision": solver_revision,
        "arena_sha256": arena_sha,
        "build_generation": generation,
        "tolerances": {"exact": 0.0, "within_1ulp": True},
    }


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--recording", required=True)
    parser.add_argument("--worker", required=True)
    parser.add_argument("--segment", type=int, default=0)
    parser.add_argument("--collision-mesh-dir",
                        default=str(Path(".dev/rocketgpu-collision-meshes-arena2")))
    parser.add_argument("--simulation-instance", default="isolated-worker")
    parser.add_argument("--solver-revision")
    parser.add_argument("--arena-sha256")
    parser.add_argument("--build-generation", type=int)
    parser.add_argument("--events", help="write divergence JSONL events")
    parser.add_argument("--json")
    args = parser.parse_args()
    path = Path(args.recording)
    recording_sha = hashlib.sha256(path.read_bytes()).hexdigest()
    with np.load(path, allow_pickle=True) as z:
        meta = json.loads(z["meta"].tobytes())
        if meta.get("controls_only"):
            raise SystemExit("controls-only recordings are not part of this proof")
        n = args.segment
        seg = meta["segments"][n]
        ncars = int(meta["ncars"])
        car_log = meta["cars"][seg["cars"]]
        if len(car_log) != ncars:
            raise SystemExit("car log length does not match ncars")
        fields = {
            k[2:]: read_field_bytes(z, k, n)
            for k in z.files if k.startswith("s.")
        }
        nticks = min(int(seg["ticks"]), 120)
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
            payload += struct.pack("<d", float(bool(value)) if isinstance(value, bool)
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
        drv_arr = z["drv"]
        frac_arr = z["frac"]
        start_dt_arr = z["start_dt"]
        held_arr = z["held"]
        truth_arr = z["truth"]
        credit_ticks = z["credit_tick"] if "credit_tick" in z.files else np.zeros(0)
        credit_slots = z["credit_slot"] if "credit_slot" in z.files else np.zeros(0)
        credit_gains = z["credit_gain"] if "credit_gain" in z.files else np.zeros(0)
        credits_by_frame = {}
        for c_tick, c_slot, c_gain in zip(credit_ticks, credit_slots, credit_gains):
            credits_by_frame.setdefault(int(c_tick), []).append(
                (int(c_slot), float(c_gain)))
        for k in range(nticks):
            frame_id = int(seg["start"]) + k
            i = at[frame_id]
            frame_credits = list(credits_by_frame.get(i, []))
            for car in range(ncars):
                controls = [float(x) for x in ctl_arr[i, car]]
                payload += struct.pack("<5f", *controls[:5])
                payload += struct.pack("<BBB", int(controls[5] != 0),
                                       int(controls[6] != 0),
                                       int(controls[7] != 0))
                payload += struct.pack("<B", int(drv_arr[i, car] != 0))
            payload += struct.pack("<i", len(frame_credits))
            for slot, gain in frame_credits:
                payload += struct.pack("<if", int(slot), float(gain))
            start_dt_value = float(start_dt_arr[i]) if k else -1.0
            payload += struct.pack("<ff", float(frac_arr[i]), start_dt_value)
        truth = np.asarray([
            truth_arr[at[int(seg["start"]) + k]].astype(np.float32)
            for k in range(nticks)])

    env = dict(os.environ)
    env["ROCKETGPU_COLLISION_MESH_DIR"] = str(
        Path(args.collision_mesh_dir).resolve())
    proc = subprocess.run([args.worker], input=bytes(payload),
                          env=env, stdout=subprocess.PIPE,
                          stderr=subprocess.PIPE)
    if proc.returncode != 0:
        raise SystemExit(
            f"worker failed ({proc.returncode}): "
            f"{proc.stderr.decode('utf-8', errors='replace')[-4000:]}")
    bodies = ncars + 1
    rows = 1 + nticks
    expected_bytes = rows * bodies * 18 * 4
    if len(proc.stdout) != expected_bytes:
        raise SystemExit(
            f"worker returned {len(proc.stdout)} bytes, expected {expected_bytes}")
    flat = np.frombuffer(proc.stdout, dtype="<f4")
    body_names = [f"car{c + 1}" for c in range(ncars)] + ["ball"]
    actual_all = np.empty((rows, bodies, 18), dtype=np.float32)
    expected_all = np.empty((rows, bodies, 18), dtype=np.float32)
    actual_all[0] = body_rows(flat[:bodies * 18], ncars)
    expected_all[0] = body_rows(
        state_initial_bodies(fields, ncars).reshape(-1), ncars)
    for k in range(nticks):
        start = (1 + k) * bodies * 18
        actual_all[k + 1] = body_rows(flat[start:start + bodies * 18], ncars)
        expected_all[k + 1] = truth[k]

    # Tick-0 restoration proof against the recording's full-state fields.
    def metric_block(actual, expected):
        finite = np.isfinite(actual) & np.isfinite(expected)
        equal = (actual == expected) & finite
        errors = np.abs(actual.astype(np.float64) - expected.astype(np.float64))
        ulp = float_ulp_error(actual, expected)
        within_1ulp = (ulp <= 1) & finite
        return finite, equal, errors, ulp, within_1ulp

    t0_finite, t0_equal, t0_errors, t0_ulp, t0_1ulp = metric_block(
        actual_all[:1], expected_all[:1])
    tick0_restoration = {
        "exact_field_checks": int(t0_equal.sum()),
        "total_field_checks": int(t0_equal.size),
        "exact_body_ticks": int(t0_equal.all(axis=2).sum()),
        "total_body_ticks": int(t0_equal.shape[0] * t0_equal.shape[1]),
        "within_1ulp_checks": int(t0_1ulp.sum()),
        "exact": bool(t0_equal.all()),
    }

    # Official full-state suite scoring: skip held frames and the spawn
    # segment's first tick (after step), and compare every other tick.
    scored_step_rows = []
    skipped_held = 0
    skipped_spawn = 0
    for k in range(nticks):
        frame_id = int(seg["start"]) + k
        if bool(seg.get("spawn", False)) and k == 0:
            skipped_spawn += 1
            continue
        if bool(held_arr[at[frame_id]]):
            skipped_held += 1
            continue
        scored_step_rows.append(k + 1)  # worker row after step k
    scored_rows = np.asarray(scored_step_rows, dtype=np.int64)
    if len(scored_rows):
        scored_actual = actual_all[scored_rows]
        scored_expected = expected_all[scored_rows]
    else:
        scored_actual = np.zeros((0, bodies, 18), dtype=np.float32)
        scored_expected = np.zeros((0, bodies, 18), dtype=np.float32)

    finite, equal, errors, ulp, within_1ulp = metric_block(
        scored_actual, scored_expected)
    total_checks = int(equal.size)
    exact_checks = int(equal.sum())
    within_1ulp_checks = int(within_1ulp.sum())
    exact_body_ticks = int(equal.all(axis=2).sum()) if len(scored_rows) else 0
    total_body_ticks = int(len(scored_rows) * bodies)
    scored_ticks = int(len(scored_rows))

    if total_checks:
        absolute_error = {}
        for scope, sl in SCOPES:
            values = errors[:, :, sl].reshape(-1)
            absolute_error[scope] = {
                "mean": float(values.mean()),
                "p50": float(np.percentile(values, 50)),
                "p95": float(np.percentile(values, 95)),
                "p99": float(np.percentile(values, 99)),
                "max": float(values.max()),
            }
        overall_errors = errors.reshape(-1)
        absolute_error["overall"] = {
            "mean": float(overall_errors.mean()),
            "p50": float(np.percentile(overall_errors, 50)),
            "p95": float(np.percentile(overall_errors, 95)),
            "p99": float(np.percentile(overall_errors, 99)),
            "max": float(overall_errors.max()),
        }
        tiers = {
            label: int((errors <= tier).sum())
            for label, tier in zip(ERROR_TIER_LABELS, ERROR_TIERS)
        }
        tiers[">10 mm"] = int((errors > ERROR_TIERS[-1]).sum())
    else:
        zero_stats = {"mean": 0.0, "p50": 0.0, "p95": 0.0, "p99": 0.0, "max": 0.0}
        absolute_error = {scope: dict(zero_stats) for scope, _ in SCOPES}
        absolute_error["overall"] = dict(zero_stats)
        tiers = {label: 0 for label in ERROR_TIER_LABELS}
        tiers[">10 mm"] = 0

    solver_revision, arena_sha, generation = identity_metadata(
        args, Path(args.collision_mesh_dir))
    mismatch_positions = np.argwhere(~equal) if total_checks else np.zeros((0, 3), dtype=np.int64)
    first_event = None
    events = []
    for index, (row_index, body, field) in enumerate(mismatch_positions):
        status = "first" if index == 0 else "additional"
        event = divergence_event(
            status, args.simulation_instance, path.name, recording_sha, n,
            int(scored_rows[row_index]), int(body), body_names, int(field),
            scored_actual[row_index, body, field],
            scored_expected[row_index, body, field],
            solver_revision, arena_sha, generation)
        if first_event is None:
            first_event = event
        events.append(event)

    first_compat = None
    if first_event is not None:
        name = first_event["entity"]["name"]
        first_compat = {
            "tick": first_event["tick"],
            "body": name,
            "entity": name,
            "field": BODY_FIELDS[first_event["field"]["index"]],
            "field_index": first_event["field"]["index"],
            "actual": first_event["actual"],
            "expected": first_event["expected"],
            "error": first_event["absolute_error"],
            "absolute_error": first_event["absolute_error"],
            "ulp_error": first_event["ulp_error"],
            "actual_bits": first_event["actual_bits"],
            "expected_bits": first_event["expected_bits"],
        }
    max_error = {scope: absolute_error[scope]["max"] for scope, _ in SCOPES}
    exact_segment = bool(total_checks > 0 and exact_checks == total_checks)
    report = {
        "schema": "mimita.rl.verification.v1",
        "recording": path.name,
        "recording_sha256": recording_sha,
        "segment": n,
        "start_frame": int(seg["start"]),
        "ticks": nticks,
        "ncars": ncars,
        "engine": "RocketGPU 1.4.1 full-state worker",
        "worker": args.worker,
        "solver_revision": solver_revision,
        "arena_sha256": arena_sha,
        "build_generation": generation,
        "simulation_instance": args.simulation_instance,
        "tick0_restoration": tick0_restoration,
        "scored_ticks": scored_ticks,
        "skipped_held_ticks": skipped_held,
        "skipped_spawn_ticks": skipped_spawn,
        "exact_checks": exact_checks,
        "exact_field_checks": exact_checks,
        "total_checks": total_checks,
        "total_field_checks": total_checks,
        "exact_body_ticks": exact_body_ticks,
        "total_body_ticks": total_body_ticks,
        "exact_segments": 1 if exact_segment else 0,
        "within_1ulp_checks": within_1ulp_checks,
        "exact_segment": exact_segment,
        "absolute_error_tiers": tiers,
        "absolute_error": absolute_error,
        "first_divergence": first_compat,
        "max_error": max_error,
        "divergence_count": len(events),
        "discrete_state_checked": False,
        "discrete_state_mismatches": [],
        "discrete_state_note": (
            "v3 truth stores body position/velocity/angular velocity/basis "
            "only; no per-tick discrete truth array is available"),
    }
    if args.events:
        event_path = Path(args.events)
        event_path.parent.mkdir(parents=True, exist_ok=True)
        with event_path.open("w", encoding="utf-8") as handle:
            for event in events:
                handle.write(json.dumps(event, separators=(",", ":")) + "\n")
            summary = {
                "schema": "mimita.rl.divergence.v1",
                "event": "rl.physics.divergence",
                "status": "summary",
                "simulation_instance": args.simulation_instance,
                "recording": {"name": path.name, "sha256": recording_sha},
                "segment": int(n),
                "solver_revision": solver_revision,
                "arena_sha256": arena_sha,
                "build_generation": generation,
                "exact_field_checks": exact_checks,
                "total_field_checks": total_checks,
                "exact_body_ticks": exact_body_ticks,
                "total_body_ticks": total_body_ticks,
                "within_1ulp_checks": within_1ulp_checks,
                "exact_segment": exact_segment,
                "first_divergence": first_compat,
                "max_error": max_error,
                "tick0_restoration": tick0_restoration,
                "scored_ticks": scored_ticks,
                "skipped_held_ticks": skipped_held,
                "skipped_spawn_ticks": skipped_spawn,
            }
            handle.write(json.dumps(summary, separators=(",", ":")) + "\n")
    text = json.dumps(report, indent=2)
    print(text)
    if args.json:
        out = Path(args.json)
        out.parent.mkdir(parents=True, exist_ok=True)
        out.write_text(text + "\n", encoding="utf-8")
    return 0 if exact_segment else 1


if __name__ == "__main__":
    sys.exit(main())
