"""Generate Whiskers V5 observation encoder fixtures.

Development-only evidence for issue-e861af9f7a13. Reads the pinned upstream
checkout (whiskers/obs.py, whiskers/state.py at commit c301ec4), builds
canonical tensors from serialized MiMITA world states using an independent
implementation of the documented MiMITA->Whiskers conversion, runs the
upstream ObsBuilder (ball_pred=true, opp_inputs=false) and writes:

  - observation-fixtures.json          (audit/evidence fixtures)
  - devscripts/quality/whiskers_observation_fixtures.inc (C++ test data)

Usage:
  python devscripts/experiments/vehicle_ai/generate_observation_fixtures.py \
    --src <pinned upstream src> --out-json <path> --out-inc <path>
"""
from __future__ import annotations

import argparse
import json
import math
import sys
from pathlib import Path

import numpy as np

ROOT = Path(__file__).resolve().parents[3]
MAP_PATH = ROOT / "config" / "maps" / "rl_arena.json"

# MiMITA world (metres, x long axis, blue -x, z up) -> Whiskers canonical
# (uu, X width, Y length, blue defends -y): proper +90 deg rotation about z,
# then 1 m = 100 uu.
def pos_to_canonical_uu(p):
    x, y, z = p
    return np.array([-y, x, z], dtype=np.float64) * 100.0


def dir_to_canonical(v):
    x, y, z = v
    return np.array([-y, x, z], dtype=np.float64)


def make_car(present=False, team=0, pos=(0, 0, 0), vel=(0, 0, 0), angvel=(0, 0, 0),
             forward=(1, 0, 0), up=(0, 0, 1), boost=0.0, on_ground=True,
             has_jumped=False, has_double_jumped=False, has_flipped=False,
             is_jumping=False, is_flipping=False, can_dodge=False,
             is_supersonic=False, is_demoed=False, dodge_time_left=0.0,
             demo_time_left=0.0, last_input=None):
    return {
        "present": bool(present),
        "team": int(team),
        "pos_m": list(map(float, pos)),
        "vel_mps": list(map(float, vel)),
        "ang_vel": list(map(float, angvel)),
        "forward": list(map(float, forward)),
        "up": list(map(float, up)),
        "boost0to100": float(boost),
        "on_ground": bool(on_ground),
        "has_jumped": bool(has_jumped),
        "has_double_jumped": bool(has_double_jumped),
        "has_flipped": bool(has_flipped),
        "is_jumping": bool(is_jumping),
        "is_flipping": bool(is_flipping),
        "can_dodge": bool(can_dodge),
        "is_supersonic": bool(is_supersonic),
        "is_demoed": bool(is_demoed),
        "dodge_time_left": float(dodge_time_left),
        "demo_time_left": float(demo_time_left),
        "last_input": {
            "throttle": 0.0, "brake": 0.0, "steer": 0.0, "pitch": 0.0, "yaw": 0.0,
            "roll": 0.0, "jump": 0.0, "boost_input": 0.0, "handbrake": 0.0,
            **(last_input or {}),
        },
    }


def empty_car():
    return make_car(present=False)


def build_cases(pads):
    cases = []
    all_ready = [{"pos_m": p["position"], "active": True, "time_left": 0.0} for p in pads]

    # 1. Blue kickoff: canonical blue slot 0 is self; orange slot 1 present.
    cases.append({
        "name": "blue_kickoff",
        "description": "rl_arena spawn state, all pads ready, blue perspective",
        "agent_slot": 0,
        "ball": {"pos_m": [0.0, 0.0, 0.9525], "vel_mps": [0.0, 0.0, 0.0],
                 "ang_vel": [0.0, 0.0, 0.0]},
        "pads": all_ready,
        "cars": [
            make_car(True, 0, (-40.0, 0.0, 0.2), forward=(1, 0, 0), up=(0, 0, 1),
                     boost=33.0, on_ground=True, can_dodge=True),
            make_car(True, 1, (40.0, 0.0, 0.2), forward=(-1, 0, 0), up=(0, 0, 1),
                     boost=33.0, on_ground=True, can_dodge=True),
            empty_car(), empty_car(), empty_car(), empty_car(),
        ],
    })

    # 2. Orange perspective with mirroring, pad permutation, drive input.
    pads_cooldown = []
    for i, p in enumerate(pads):
        active = (i % 3) == 0
        t = 0.0 if active else (2.5 + 0.25 * (i % 7))
        pads_cooldown.append({"pos_m": p["position"], "active": active, "time_left": t})
    cases.append({
        "name": "orange_midfield_pad_cooldown",
        "description": "orange self drives with cooldown pads, mirror+pads permutation",
        "agent_slot": 1,
        "ball": {"pos_m": [12.5, -8.25, 1.875], "vel_mps": [9.0, 3.5, -1.25],
                 "ang_vel": [0.4, -1.1, 2.2]},
        "pads": pads_cooldown,
        "cars": [
            make_car(True, 0, (-18.0, 9.0, 0.21), vel=(4.0, -2.0, 0.0),
                     forward=(0.8, -0.6, 0.0), up=(0, 0, 1), boost=66.0),
            make_car(True, 1, (11.0, -7.0, 0.21), vel=(12.0, 3.0, 0.1), angvel=(0.1, 0.2, -0.4),
                     forward=(0.997, 0.05, 0.05), up=(-0.05, 0.02, 0.998),
                     boost=48.0, can_dodge=True, is_supersonic=False,
                     last_input={"throttle": 1.0, "steer": -0.5, "boost_input": 1.0}),
            empty_car(), empty_car(), empty_car(), empty_car(),
        ],
    })

    # 3. Aerial, rotated, high-speed ball with prediction fold/bounce, 3 cars.
    cases.append({
        "name": "blue_aerial_three_cars",
        "description": "airborne blue car, dodge timer, fast airborne ball, opponent aerial, missing slots",
        "agent_slot": 0,
        "ball": {"pos_m": [1.0, 2.0, 12.5], "vel_mps": [18.0, -9.0, -14.0],
                 "ang_vel": [2.0, -3.0, 1.0]},
        "pads": pads_cooldown,
        "cars": [
            make_car(True, 0, (4.0, 5.0, 9.0), vel=(8.0, -1.5, 6.0), angvel=(1.5, -2.0, 0.75),
                     forward=(0.7071, 0.0, 0.7071), up=(-0.7071, 0.0, 0.7071),
                     boost=77.0, on_ground=False, has_jumped=True, is_jumping=True,
                     can_dodge=True, dodge_time_left=0.8,
                     last_input={"throttle": 1.0, "pitch": -1.0, "jump": 1.0, "boost_input": 1.0}),
            make_car(True, 1, (-6.0, -3.0, 4.0), vel=(-9.0, 2.0, 3.0), angvel=(-0.5, 0.25, 0.1),
                     forward=(0.5, -0.5, 0.7071), up=(0.5, -0.5, -0.7071),
                     boost=12.0, on_ground=False, has_jumped=True, has_double_jumped=True,
                     has_flipped=True, is_flipping=True, can_dodge=False),
            make_car(True, 0, (-30.0, 20.0, 0.2), vel=(0.0, 0.0, 0.0),
                     forward=(1.0, 0.0, 0.0), up=(0, 0, 1), boost=100.0,
                     last_input={"throttle": 0.0, "handbrake": 1.0}),
            empty_car(), empty_car(), empty_car(),
        ],
    })

    # 4. Self in slot 2 to prove other-slot ordering and padding zeros.
    cases.append({
        "name": "self_slot_two_ordering",
        "description": "agent in canonical slot 2; other slots iterate ascending skipping self",
        "agent_slot": 2,
        "ball": {"pos_m": [-5.0, 4.0, 1.0], "vel_mps": [-2.0, 1.0, 0.5],
                 "ang_vel": [0.0, 0.0, 1.0]},
        "pads": all_ready,
        "cars": [
            make_car(True, 0, (-12.0, -6.0, 0.2), vel=(1.0, 0.5, 0.0),
                     boost=20.0, can_dodge=True, is_supersonic=True),
            make_car(True, 1, (20.0, 4.0, 0.2), vel=(-3.0, 0.0, 0.0),
                     forward=(-1.0, 0.0, 0.0), up=(0, 0, 1), boost=55.0),
            make_car(True, 0, (0.0, 0.0, 0.2), vel=(0.0, 5.0, 0.0),
                     forward=(0.0, 1.0, 0.0), up=(0, 0, 1), boost=33.0,
                     last_input={"throttle": 1.0, "steer": 1.0, "handbrake": 1.0}),
            empty_car(),
            make_car(True, 1, (25.0, -10.0, 3.0), vel=(-4.0, 1.0, 2.0),
                     boost=0.0, on_ground=False, is_demoed=True, demo_time_left=1.25),
            empty_car(),
        ],
    })

    # 5. Orange aerial with another orange (teammate) and missing players.
    cases.append({
        "name": "orange_teammate_and_opponent",
        "description": "orange self with teammate and opponent, yawed orientation, ball high",
        "agent_slot": 3,
        "ball": {"pos_m": [-20.0, 15.0, 18.0], "vel_mps": [-12.0, 7.0, 4.0],
                 "ang_vel": [-1.0, 2.0, -0.5]},
        "pads": pads_cooldown,
        "cars": [
            make_car(True, 0, (-25.0, 12.0, 0.2), vel=(-5.0, -1.0, 0.0),
                     boost=10.0, on_ground=True),
            empty_car(),
            make_car(True, 0, (10.0, -20.0, 6.0), vel=(3.0, 4.0, 1.0),
                     forward=(0.0, 0.6, 0.8), up=(0.0, -0.8, 0.6),
                     boost=40.0, on_ground=False, has_jumped=True, can_dodge=True,
                     dodge_time_left=0.3),
            make_car(True, 1, (18.0, 6.0, 4.0), vel=(-6.0, -2.0, 1.5), angvel=(0.3, 0.1, 0.2),
                     forward=(-0.8, 0.0, 0.6), up=(0.6, 0.0, 0.8),
                     boost=88.0, on_ground=False, has_jumped=True,
                     last_input={"throttle": 1.0, "pitch": -0.75, "roll": 0.5, "boost_input": 1.0}),
            make_car(True, 1, (-35.0, -14.0, 0.2), vel=(0.0, 0.0, 0.0),
                     forward=(-0.2, 0.9798, 0.0), up=(0.0, 0.0, 1.0),
                     boost=33.0, can_dodge=True),
            empty_car(),
        ],
    })

    # 6. Extreme clamp / fold edges for ball prediction.
    cases.append({
        "name": "ball_prediction_edges",
        "description": "ball near wall/floor with high risen and falling velocities; zero car velocities",
        "agent_slot": 0,
        "ball": {"pos_m": [48.0, -30.0, 0.4], "vel_mps": [30.0, 20.0, 25.0],
                 "ang_vel": [6.0, -6.0, 3.0]},
        "pads": all_ready,
        "cars": [
            make_car(True, 0, (0.0, 0.0, 0.2), vel=(0.0, 0.0, 0.0),
                     boost=5.0, can_dodge=True,
                     last_input={"throttle": 1.0, "steer": -1.0, "jump": 0.0}),
            empty_car(), empty_car(), empty_car(), empty_car(), empty_car(),
        ],
    })
    return cases


def canonicalize_case(case, PAD_POSITIONS):
    """Independent implementation of the documented MiMITA->Whiskers conversion."""
    A_FIELDS = None
    from whiskers.state import A, C, ARENA_DIM, CAR_DIM, NUM_PADS
    agent_slot = int(case["agent_slot"])
    arena = np.zeros((1, ARENA_DIM), dtype=np.float32)
    ball = case["ball"]
    arena[0, A.BALL_POS] = pos_to_canonical_uu(ball["pos_m"])
    arena[0, A.BALL_VEL] = dir_to_canonical(ball["vel_mps"]) * 100.0
    arena[0, A.BALL_ANGVEL] = dir_to_canonical(ball["ang_vel"])
    # Pads: map by nearest canonical xy position, 25 uu tolerance.
    active = np.zeros(NUM_PADS, dtype=np.float32)
    left = np.zeros(NUM_PADS, dtype=np.float32)
    for pad in case["pads"]:
        p = pos_to_canonical_uu(pad["pos_m"])
        d2 = (PAD_POSITIONS[:, 0] - p[0]) ** 2 + (PAD_POSITIONS[:, 1] - p[1]) ** 2
        j = int(np.argmin(d2))
        if float(d2[j]) > 25.0 * 25.0:
            raise SystemExit(f"unmapped pad at {pad['pos_m']}")
        active[j] = 1.0 if pad["active"] else 0.0
        left[j] = max(0.0, float(pad["time_left"]))
    arena[0, A.PAD_ACTIVE] = active
    arena[0, A.PAD_TIME_LEFT] = left

    cars = np.zeros((1, 6, CAR_DIM), dtype=np.float32)
    for slot, car in enumerate(case["cars"]):
        if not car["present"]:
            continue
        c = cars[0, slot]
        c[C.PRESENT] = 1.0
        c[C.TEAM] = 1.0 if car["team"] == 1 else 0.0
        c[C.POS] = pos_to_canonical_uu(car["pos_m"])
        c[C.VEL] = dir_to_canonical(car["vel_mps"]) * 100.0
        c[C.ANGVEL] = dir_to_canonical(car["ang_vel"])
        c[C.FORWARD] = dir_to_canonical(car["forward"])
        c[C.UP] = dir_to_canonical(car["up"])
        c[C.BOOST] = min(100.0, max(0.0, float(car["boost0to100"])))
        c[C.ON_GROUND] = 1.0 if car["on_ground"] else 0.0
        c[C.HAS_JUMPED] = 1.0 if car["has_jumped"] else 0.0
        c[C.HAS_DOUBLE_JUMPED] = 1.0 if car["has_double_jumped"] else 0.0
        c[C.HAS_FLIPPED] = 1.0 if car["has_flipped"] else 0.0
        c[C.IS_JUMPING] = 1.0 if car["is_jumping"] else 0.0
        c[C.IS_FLIPPING] = 1.0 if car["is_flipping"] else 0.0
        c[C.CAN_DODGE] = 1.0 if car["can_dodge"] else 0.0
        c[C.DODGE_TIME_LEFT] = float(car["dodge_time_left"])
        c[C.IS_SUPERSONIC] = 1.0 if car["is_supersonic"] else 0.0
        c[C.IS_DEMOED] = 1.0 if car["is_demoed"] else 0.0
        c[C.DEMO_TIME_LEFT] = float(car["demo_time_left"])
    ctl = case["cars"][agent_slot]["last_input"]
    prev = np.array([[
        min(1.0, max(-1.0, float(ctl["throttle"]) - float(ctl["brake"]))),
        min(1.0, max(-1.0, float(ctl["steer"]))),
        min(1.0, max(-1.0, float(ctl["pitch"]))),
        min(1.0, max(-1.0, float(ctl["yaw"]))),
        min(1.0, max(-1.0, float(ctl["roll"]))),
        min(1.0, max(0.0, float(ctl["jump"]))),
        min(1.0, max(0.0, float(ctl["boost_input"]))),
        min(1.0, max(0.0, float(ctl["handbrake"]))),
    ]], dtype=np.float32)
    return arena, cars, prev, agent_slot


def emit_inc(cases_with_obs, path: Path):
    # Layout per car: present,team,pos3,vel3,angvel3,forward3,up3,boost,
    # flags9(on_ground,has_jumped,has_double_jumped,has_flipped,is_jumping,
    # is_flipping,can_dodge,is_supersonic,is_demoed),dodge,demo,input9
    lines = ["// Generated by generate_observation_fixtures.py — do not edit by hand.",
             "struct WhiskersObservationFixture {",
             "    const char* name;",
             "    int agentSlot;",
             "    float ball[3][3];",
             "    int padCount;",
             "    float pads[34][5];",
             "    float cars[6][38];",
             "    float expected[462];",
             "};",
             "static const WhiskersObservationFixture kWhiskersObservationFixtures[] = {"]
    def fnum(v):
        return repr(float(np.float32(v)))
    def vec(v):
        return "{" + ", ".join(fnum(x) for x in v) + "}"
    for case, obs in cases_with_obs:
        lines.append("    {")
        lines.append(f"        {json.dumps(case['name'])},")
        lines.append(f"        {int(case['agent_slot'])},")
        lines.append("        {" + ", ".join([
            vec(case["ball"]["pos_m"]), vec(case["ball"]["vel_mps"]),
            vec(case["ball"]["ang_vel"])]) + "},")
        lines.append(f"        {len(case['pads'])},")
        pad_rows = []
        for pad in case["pads"]:
            pad_rows.append("{" + ", ".join(
                [fnum(x) for x in pad["pos_m"]] +
                ["1.0" if pad["active"] else "0.0", fnum(pad["time_left"])]) + "}")
        lines.append("        {" + ", ".join(pad_rows) + "},")
        car_rows = []
        for car in case["cars"]:
            flags = [car[k] for k in ("on_ground", "has_jumped", "has_double_jumped",
                                      "has_flipped", "is_jumping", "is_flipping",
                                      "can_dodge", "is_supersonic", "is_demoed")]
            inp = car["last_input"]
            vals = ([1.0 if car["present"] else 0.0, float(car["team"])] +
                    list(car["pos_m"]) + list(car["vel_mps"]) + list(car["ang_vel"]) +
                    list(car["forward"]) + list(car["up"]) + [float(car["boost0to100"])] +
                    [1.0 if b else 0.0 for b in flags] +
                    [float(car["dodge_time_left"]), float(car["demo_time_left"])] +
                    [float(inp[k]) for k in ("throttle", "brake", "steer", "pitch", "yaw",
                                             "roll", "jump", "boost_input", "handbrake")])
            assert len(vals) == 38, len(vals)
            car_rows.append("{" + ", ".join(fnum(x) for x in vals) + "}")
        lines.append("        {" + ", ".join(car_rows) + "},")
        lines.append("        {" + ", ".join(fnum(x) for x in obs) + "},")
        lines.append("    },")
    lines.append("};")
    lines.append("static const int kWhiskersObservationFixtureCount = sizeof(kWhiskersObservationFixtures) / sizeof(kWhiskersObservationFixtures[0]);")
    path.write_text("\n".join(lines) + "\n", encoding="utf-8")


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--src", type=Path, required=True)
    ap.add_argument("--out-json", type=Path, required=True)
    ap.add_argument("--out-inc", type=Path, required=True)
    ap.add_argument("--map", type=Path, default=MAP_PATH)
    args = ap.parse_args()

    sys.path.insert(0, str(args.src))
    import torch
    from whiskers.obs import ObsBuilder
    from whiskers.state import PAD_POSITIONS, ARENA_DIM, CAR_DIM

    map_doc = json.loads(args.map.read_text(encoding="utf-8"))
    pads = map_doc["boost_pads"]
    assert len(pads) == 34, len(pads)
    cases = build_cases(pads)
    builder = ObsBuilder("cpu", ball_pred=True, opp_inputs=False)
    assert builder.obs_dim == 462, builder.obs_dim

    cases_with_obs = []
    records = []
    for case in cases:
        arena, cars, prev, slot = canonicalize_case(case, PAD_POSITIONS)
        assert arena.shape[1] == ARENA_DIM and cars.shape[2] == CAR_DIM
        obs = builder.build(
            torch.from_numpy(arena), torch.from_numpy(cars),
            torch.from_numpy(prev),
            torch.tensor([0], dtype=torch.long),
            torch.tensor([slot], dtype=torch.long),
        )
        arr = obs.numpy().astype(np.float32)
        assert arr.shape == (1, 462), arr.shape
        assert np.all(np.isfinite(arr))
        flat = arr[0].tolist()
        cases_with_obs.append((case, flat))
        records.append({
            "name": case["name"], "description": case["description"],
            "agent_slot": slot, "state": {
                "ball": case["ball"], "pads": case["pads"], "cars": case["cars"],
            },
            "expected_observation": flat[:297],
            "expected_other_cars": flat[297:],
        })

    doc = {
        "schema": "mimita-whiskers-observation-fixture-v1",
        "policy": "Whiskers V5",
        "repo": "https://github.com/adventure-gpt/whiskers-v5-bot",
        "commit": "c301ec471a6b94c0f61d4256e334f5baef6ecd0d",
        "license": "MIT",
        "encoder": "whiskers/obs.py ObsBuilder(ball_pred=true, opp_inputs=false)",
        "observation_dim": 462,
        "global_dim": 297,
        "other_car_slots": 5,
        "coordinate_mapping": {
            "mimita_world": "metres, x long axis, blue -x, z up",
            "canonical": "uu, X width, Y length, blue defends -y; X=-y*100, Y=x*100, Z=z*100",
            "team": {"blue": 0, "orange": 1},
            "spin_units": "rad/s rotated as a vector; boost 0..100; pad time seconds",
            "prev_controls": "[clamp(throttle-brake,-1,1), steer, pitch, yaw, roll, jump, boost, handbrake]",
        },
        "cases": records,
    }
    args.out_json.parent.mkdir(parents=True, exist_ok=True)
    args.out_json.write_text(json.dumps(doc, indent=2) + "\n", encoding="utf-8")
    args.out_inc.parent.mkdir(parents=True, exist_ok=True)
    emit_inc(cases_with_obs, args.out_inc)
    print(json.dumps({"cases": len(records), "obs_dim": 462,
                      "out_json": str(args.out_json), "out_inc": str(args.out_inc)}, indent=2))


if __name__ == "__main__":
    main()
