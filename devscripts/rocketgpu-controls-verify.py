"""Numerical control-direction and infinite-boost probes for RocketGPU.

Uses the isolated full-state worker and real recorded initial states. Measures
native solver response signs in the car's own forward/right/up basis and
compares them with the canonical MiMITA control semantics:

  input steer +1 (right)  -> negative yaw about +Z (nose toward -local Y)
  input pitch +1 (nose down) -> positive rotation about local +Y
  input yaw +1 (right)    -> negative rotation about +Z
  input roll +1 (roll right) -> positive rotation about local +X
  input throttle +1       -> acceleration along +local X
  input reverse -1        -> acceleration along -local X
  jump                    -> +up velocity
  boost                   -> acceleration along forward and boost meter drain

The production bridge currently passes steer/pitch/yaw/roll unchanged. This
probe reports both the native response and whether an unchanged pass-through
matches MiMITA semantics; a negation mapping is the corrective sign table.
Boost probes also compare native default drain with the authoritative
RocketGPU mutator boost_used_per_second = 0 and restore-to-default depletion.
"""
from __future__ import annotations

import argparse
import json
import math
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


class Probe:
    def __init__(self, recording: str, worker: str, mesh_dir: str, out_dir: Path):
        self.recording = Path(recording)
        self.worker = worker
        self.mesh_dir = mesh_dir
        self.out_dir = out_dir
        self.out_dir.mkdir(parents=True, exist_ok=True)
        self.segment_cache = {}

    def load_segment(self, segment: int):
        if segment in self.segment_cache:
            return self.segment_cache[segment]
        with np.load(self.recording, allow_pickle=True) as z:
            meta = json.loads(z["meta"].tobytes())
            seg = meta["segments"][segment]
            ncars = int(meta["ncars"])
            car_log = meta["cars"][seg["cars"]]
            fields = {k[2:]: z[k][segment].tobytes()
                      for k in z.files if k.startswith("s.")}
            mutator = {k: v for k, v in seg.get("mutator", {}).items()
                       if k != "__type__"}
            calls = list(seg.get("calls", []))
            frac = float(z["frac"][seg["start"]])
            entry = {
                "meta": meta, "seg": seg, "ncars": ncars,
                "car_log": car_log, "fields": fields, "mutator": mutator,
                "calls": calls, "frac": frac, "timer_hold": bool(seg.get("timer_hold")),
            }
            self.segment_cache[segment] = entry
            return entry

    def run(self, segment: int, ticks: int, controls_fn,
            mutator_override=None):
        info = self.load_segment(segment)
        ncars = info["ncars"]
        payload = bytearray()
        payload += struct.pack("<ii", ncars, ticks)
        for entry in info["car_log"]:
            team = int(entry[1][0].get("value", 0))
            payload += struct.pack("<i", team)
            payload += pack_config(entry[1][1])
        fields = info["fields"]
        payload += struct.pack("<i", len(fields))
        for name, value in sorted(fields.items()):
            encoded = name.encode("utf-8")
            payload += struct.pack("<i", len(encoded)) + encoded
            payload += struct.pack("<Q", len(value)) + value
        mutator = dict(info["mutator"])
        if mutator_override:
            mutator.update(mutator_override)
        # Drop unknown mutator keys from recording? segment mutator is accepted.
        payload += struct.pack("<i", len(mutator))
        for name, value in sorted(mutator.items()):
            encoded = name.encode("utf-8")
            payload += struct.pack("<i", len(encoded)) + encoded
            payload += struct.pack(
                "<d", float(bool(value)) if isinstance(value, bool)
                else float(value))
        calls = info["calls"]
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
        payload += struct.pack("<B", 1 if info["timer_hold"] else 0)
        for k in range(ticks):
            for car in range(ncars):
                c = controls_fn(k, car)
                payload += struct.pack("<5f", *(float(x) for x in c[:5]))
                payload += struct.pack("<BBB", int(bool(c[5])), int(bool(c[6])),
                                       int(bool(c[7])))
                payload += struct.pack("<B", 1)  # drv=1 for every probe car
            payload += struct.pack("<i", 0)
            start_dt = -1.0 if k == 0 else -1.0
            payload += struct.pack("<ff", info["frac"], start_dt)
        truth_path = self.out_dir / f"probe-seg{segment}.truth.jsonl"
        if truth_path.exists():
            truth_path.unlink()
        env = dict(os.environ)
        env["ROCKETGPU_COLLISION_MESH_DIR"] = str(Path(self.mesh_dir).resolve())
        proc = subprocess.run(
            [self.worker, "--emit-truth", str(truth_path)],
            input=bytes(payload), env=env, stdout=subprocess.PIPE,
            stderr=subprocess.PIPE)
        if proc.returncode != 0:
            raise SystemExit(
                f"worker failed ({proc.returncode}): "
                f"{proc.stderr.decode('utf-8', errors='replace')[-3000:]}")
        bodies = ncars + 1
        rows = 1 + ticks
        expected = rows * bodies * 18 * 4
        if len(proc.stdout) != expected:
            raise SystemExit(
                f"worker stdout {len(proc.stdout)} != expected {expected}")
        bodies_arr = np.frombuffer(proc.stdout, dtype="<f4").reshape(
            rows, bodies, 18).copy()
        truth_rows = [json.loads(line) for line in
                      truth_path.read_text(encoding="utf-8").splitlines()
                      if line.strip()]
        truth_path.unlink()
        return bodies_arr, truth_rows


def basis(arr, tick, car):
    row = arr[tick, car]
    return (row[9:12].astype(np.float64),
            row[12:15].astype(np.float64),
            row[15:18].astype(np.float64))


def local_tuple(v, fwd, right, up):
    v = np.asarray(v, dtype=np.float64)
    return (float(np.dot(v, fwd)), float(np.dot(v, right)),
            float(np.dot(v, up)))


def yaw_angle(fwd0, right0, fwd):
    return math.atan2(float(np.dot(fwd, right0)), float(np.dot(fwd, fwd0)))


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--worker", required=True)
    parser.add_argument("--recording",
                        default=".dev/references/rocketgpu/fullstate-suite-v3/"
                                "data/d01_1v1_rain_mirror.npz")
    parser.add_argument("--collision-mesh-dir",
                        default=".dev/rocketgpu-collision-meshes-reference")
    parser.add_argument("--out-dir", default=".dev/rl-physics-gate1/control-probes")
    parser.add_argument("--json", default="")
    args = parser.parse_args()
    probe = Probe(args.recording, args.worker, args.collision_mesh_dir,
                  Path(args.out_dir))

    neutral = [0.0, 0.0, 0.0, 0.0, 0.0, 0, 0, 0]
    GROUND = 9
    AIR = 49
    checks = []

    def check(name, ok, detail):
        checks.append({"name": name, "ok": bool(ok), "detail": detail})

    # Grounded baseline: throttle +1 / reverse -1.
    base_g, _ = probe.run(GROUND, 20, lambda k, c: neutral)
    throttle_g, _ = probe.run(
        GROUND, 20, lambda k, c: [1.0 if c == 0 else 0.0] + [0.0] * 7)
    reverse_g, _ = probe.run(
        GROUND, 20, lambda k, c: [-1.0 if c == 0 else 0.0] + [0.0] * 7)
    fwd0, right0, up0 = basis(base_g, 0, 0)
    v0 = base_g[0, 0, 3:6].astype(np.float64)
    d_throttle = local_tuple(
        throttle_g[-1, 0, 3:6] - base_g[-1, 0, 3:6], fwd0, right0, up0)
    d_reverse = local_tuple(
        reverse_g[-1, 0, 3:6] - base_g[-1, 0, 3:6], fwd0, right0, up0)
    check("ground_throttle_forward", d_throttle[0] > 0.5,
          {"delta_vel_forward_native": d_throttle[0]})
    check("ground_reverse_backward", d_reverse[0] < -0.5,
          {"delta_vel_forward_native": d_reverse[0]})

    # Grounded steering: steer +1 vs -1 plus handbrake comparison.
    steer_pos, _ = probe.run(
        GROUND, 35, lambda k, c: [1.0, 1.0, 0, 0, 0, 0, 0, 0]
        if c == 0 else neutral)
    steer_neg, _ = probe.run(
        GROUND, 35, lambda k, c: [1.0, -1.0, 0, 0, 0, 0, 0, 0]
        if c == 0 else neutral)
    handbrake, _ = probe.run(
        GROUND, 35, lambda k, c: [1.0, 1.0, 0, 0, 0, 0, 0, 1]
        if c == 0 else neutral)
    yaw_pos = yaw_angle(fwd0, right0, steer_pos[-1, 0, 9:12])
    yaw_neg = yaw_angle(fwd0, right0, steer_neg[-1, 0, 9:12])
    yaw_hb = yaw_angle(fwd0, right0, handbrake[-1, 0, 9:12])
    check("ground_steer_plus_turns_native_right_basis", yaw_pos > 0.05,
          {"heading_rad": yaw_pos})
    check("ground_steer_minus_turns_opposite", yaw_neg < -0.05,
          {"heading_rad": yaw_neg})
    check("handbrake_changes_turn", abs(yaw_hb - yaw_pos) > 1e-3,
          {"no_handbrake_rad": yaw_pos, "handbrake_rad": yaw_hb})
    # Native steer +1 yaws toward basis_right (+Z positive). MiMITA input +1
    # is right = negative yaw about +Z, so pass-through is flipped.
    mimita_steer_pass = yaw_pos < 0.0

    # Jump probe.
    jump, _ = probe.run(
        GROUND, 8, lambda k, c: [0.0, 0.0, 0.0, 0.0, 0.0, 1, 0, 0]
        if c == 0 else neutral)
    d_jump = local_tuple(
        jump[5, 0, 3:6] - base_g[5, 0, 3:6], fwd0, right0, up0)
    check("jump_moves_up", d_jump[2] > 0.5,
          {"delta_vel_up_native": d_jump[2]})

    # Boost force probe on ground (no throttle input).
    boost_g, boost_truth = probe.run(
        GROUND, 20, lambda k, c: [0.0, 0.0, 0.0, 0.0, 0.0, 0, 1, 0]
        if c == 0 else [0.0, 0.0, 0.0, 0.0, 0.0, 0, 0, 0])
    d_boost = local_tuple(
        boost_g[-1, 0, 3:6] - base_g[-1, 0, 3:6], fwd0, right0, up0)
    boost_t0 = boost_truth[0]["cars"][0]["boost"]
    boost_tN = boost_truth[-1]["cars"][0]["boost"]
    check("boost_accelerates_forward", d_boost[0] > 0.1,
          {"delta_vel_forward_native": d_boost[0]})
    check("native_default_boost_drains", boost_tN < boost_t0 - 0.5,
          {"boost_tick0": boost_t0, "boost_tickN": boost_tN})

    # Infinite boost native-configuration probe: default vs authoritative
    # RocketGPU mutator boost_used_per_second=0 over the same restored state.
    air_boost_zero, truth_air_zero = probe.run(
        AIR, 20, lambda k, c: [0.0, 0.0, 0.0, 0.0, 0.0, 0, 1, 0]
        if c == 0 else [0.0] * 8,
        mutator_override={"boost_used_per_second": 0.0})
    air_boost_default, truth_air_default = probe.run(
        AIR, 20, lambda k, c: [0.0, 0.0, 0.0, 0.0, 0.0, 0, 1, 0]
        if c == 0 else [0.0] * 8)
    air_none, _ = probe.run(
        AIR, 20, lambda k, c: [0.0] * 8)
    bz0 = truth_air_zero[0]["cars"][0]["boost"]
    bzN = truth_air_zero[-1]["cars"][0]["boost"]
    bd0 = truth_air_default[0]["cars"][0]["boost"]
    bdN = truth_air_default[-1]["cars"][0]["boost"]
    air_f0, air_r0, air_u0 = basis(air_none, 0, 0)
    d_boost_zero = local_tuple(
        air_boost_zero[-1, 0, 3:6] - air_none[-1, 0, 3:6],
        air_f0, air_r0, air_u0)
    check("infboost_zero_drain_holds_meter", abs(bzN - bz0) < 1e-6,
          {"boost_tick0": bz0, "boost_tickN": bzN})
    check("infboost_zero_drain_still_accelerates", d_boost_zero[0] > 0.1,
          {"delta_vel_forward_native": d_boost_zero[0]})
    check("boost_disable_default_resumes_drain", bdN < bd0 - 0.5,
          {"boost_tick0": bd0, "boost_tickN": bdN})
    check("infboost_matches_default_initial_meter",
          abs(bz0 - bd0) < 1e-6, {"zero": bz0, "default": bd0})

    # Airborne single-axis rotational probes vs neutral.
    air_neutral, _ = probe.run(AIR, 15, lambda k, c: [0.0] * 8)
    axis_tests = {
        "pitch": ([0.0, 0.0, 1.0, 0.0, 0.0, 0, 0, 0], 1, 0.05),
        "yaw": ([0.0, 0.0, 0.0, 1.0, 0.0, 0, 0, 0], 2, 0.05),
        "roll": ([0.0, 0.0, 0.0, 0.0, 1.0, 0, 0, 0], 0, 0.05),
    }
    rotation_results = {}
    for name, (controls, axis, threshold) in axis_tests.items():
        arr, _ = probe.run(
            AIR, 15, lambda k, c, controls=controls:
            controls if c == 0 else [0.0] * 8)
        af, ar, au = basis(air_neutral, 0, 0)
        w_neutral = local_tuple(air_neutral[-1, 0, 6:9], af, ar, au)
        w_control = local_tuple(arr[-1, 0, 6:9], af, ar, au)
        delta = w_control[axis] - w_neutral[axis]
        # MiMITA input signs and expected local angular acceleration axes:
        # pitch +1 -> +localY (nose down); yaw +1 -> -localZ (right);
        # roll +1 -> +localX (right roll).
        expected_sign = {"pitch": 1.0, "yaw": -1.0, "roll": 1.0}[name]
        matches_unchanged = delta * expected_sign > 0.0
        rotation_results[name] = {
            "local_axis_index": axis,
            "neutral_w_local": w_neutral,
            "control_w_local": w_control,
            "delta_w_local_axis": delta,
            "native_response_significant": abs(delta) > threshold,
            "mimita_expected_sign": expected_sign,
            "unchanged_passthrough_matches_mimita": matches_unchanged,
            "required_mapping_sign": -1.0 if not matches_unchanged else 1.0,
        }
        check(f"air_{name}_native_response", abs(delta) > threshold,
              {"delta_w_local_axis": delta})

    # Input wiring: all positive channels active -> distinct native response.
    all_axes, _ = probe.run(
        AIR, 10, lambda k, c: [0.0, 0.5, 0.5, 0.5, 0.5, 0, 0, 0]
        if c == 0 else [0.0] * 8)
    combined = np.abs(all_axes[-1, 0, 6:9] - air_neutral[-1, 0, 6:9]).sum()
    check("air_axes_combined_response", combined > 0.1,
          {"delta_w_l1_native": float(combined)})

    # Summarize native vs MiMITA semantic sign table.
    mimita_semantics_ok = {
        "throttle": True,
        "reverse": True,
        "steer": bool(mimita_steer_pass),
        "pitch": bool(rotation_results["pitch"]["unchanged_passthrough_matches_mimita"]),
        "yaw": bool(rotation_results["yaw"]["unchanged_passthrough_matches_mimita"]),
        "roll": bool(rotation_results["roll"]["unchanged_passthrough_matches_mimita"]),
    }
    required_mapping = {
        "throttle": "pass through (throttle - brake already signed)",
        "steer": "negate input.steer for RocketGPU" if not mimita_steer_pass else "pass through",
        "pitch": rotation_results["pitch"]["required_mapping_sign"],
        "yaw": rotation_results["yaw"]["required_mapping_sign"],
        "roll": rotation_results["roll"]["required_mapping_sign"],
        "jump": "pass through",
        "boost": "pass through (threshold 0.5 matches current input)",
        "handbrake": "pass through (powerslide or handbrake > 0.5)",
    }
    native_ok = all(c["ok"] for c in checks)
    report = {
        "schema": "mimita.rl.controls-verification.v1",
        "recording": str(args.recording),
        "worker": args.worker,
        "segments": {"ground_contact": GROUND, "airborne": AIR},
        "native_checks": checks,
        "native_ok": native_ok,
        "rotation_results": rotation_results,
        "steer_heading_rad": {"plus": yaw_pos, "minus": yaw_neg,
                              "handbrake": yaw_hb},
        "boost_probes": {
            "ground_default": {"tick0": boost_t0, "tickN": boost_tN},
            "air_zero_drain": {"tick0": bz0, "tickN": bzN},
            "air_default": {"tick0": bd0, "tickN": bdN},
            "delta_vel_forward_zero_drain": d_boost_zero[0],
        },
        "mimita_semantics_with_unchanged_passthrough": mimita_semantics_ok,
        "mimita_mapping_needed": required_mapping,
        "production_mapping_note": (
            "The numerical probe measures raw RocketGPU native controls. "
            "Gate-2 fix in src/vehicles/rocketsim-backend.cpp toSimulationControls() "
            "negates steer/pitch/yaw/roll before reaching RocketGPU, and the "
            "captureCarSnapshot().lastControls path carries the same sign; the "
            "runtime rl_regression_probe checks that production mapping end to end. "
            "Recorded controls in the full-state worker remain native RLBot/RocketGPU "
            "sign convention unchanged."),
        "solver_note": (
            "No solver constant is changed. Only the canonical MiMITA -> native "
            "control sign table is measured."),
    }
    text = json.dumps(report, indent=2, sort_keys=True)
    if args.json:
        Path(args.json).parent.mkdir(parents=True, exist_ok=True)
        Path(args.json).write_text(text + "\n", encoding="utf-8")
    print(text)
    return 0 if native_ok else 1


if __name__ == "__main__":
    sys.exit(main())
