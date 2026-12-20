"""Flat-ground Source movement worksheet. This does not run MiMITA."""

import hashlib
import json
import math
import re
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
PRESET = ROOT / "config/movement/movement-source.json"
raw = PRESET.read_bytes()
text = raw.decode("utf-8-sig")


def number(key):
    match = re.search(r'^\s*"' + re.escape(key) + r'"\s*:\s*(-?[\d.]+)', text, re.M)
    if not match:
        raise ValueError(f"Missing preset value: {key}")
    return float(match.group(1))


speed = number("max_speed")
friction = number("friction") * number("surface_friction")
stop_speed = number("stop_speed")
ground_accel = number("ground_acceleration")
air_accel = number("air_acceleration")
air_cap = number("air_max_wishspeed")
gain = number("air_speed_gain_multiplier")
dt = 1 / 60


def ground(v, wish):
    magnitude = math.hypot(*v)
    remaining = max(0, magnitude - max(magnitude, stop_speed) * friction * dt)
    scale = remaining / magnitude if magnitude > 0.1 else 0
    v = tuple(x * scale for x in v)
    if wish is None:
        return v
    projection = sum(x * y for x, y in zip(v, wish))
    amount = max(0, min(ground_accel * speed * dt, speed - projection))
    return tuple(x + amount * y for x, y in zip(v, wish))


def air(v, wish, multiplier):
    projection = sum(x * y for x, y in zip(v, wish))
    amount = max(0, min(air_accel * speed * dt * number("surface_friction") * multiplier,
                        min(speed, air_cap) - projection))
    return tuple(x + amount * y for x, y in zip(v, wish))


def rounded(v):
    return [round(x, 6) for x in v]


turn = (speed, 0.0)
stop = (speed, 0.0)
ground_samples = {}
stop_samples = {}
for tick in range(1, 61):
    turn = ground(turn, (0.0, 1.0))
    stop = ground(stop, None)
    if tick in (1, 3, 6, 12, 30, 60):
        ground_samples[tick] = rounded(turn)
        stop_samples[tick] = rounded(stop)

air_samples = {}
for name, wish in (("perpendicular", (0.0, 1.0)),
                   ("oblique_braking", (-0.2, math.sqrt(0.96)))):
    air_samples[name] = {
        "valve_formula_matched_parameters": rounded(air((speed, 0.0), wish, 1)),
        "mimita_formula": rounded(air((speed, 0.0), wish, gain)),
    }

print(json.dumps({
    "scope": "mathematical model only; flat ground, no collision or abilities",
    "preset": str(PRESET.relative_to(ROOT)),
    "preset_sha256": hashlib.sha256(raw).hexdigest(),
    "tick_hz": 60,
    "parameters": {"speed": speed, "friction": friction, "stop_speed": stop_speed,
                   "ground_accel": ground_accel, "air_accel": air_accel,
                   "air_cap": air_cap, "air_gain": gain},
    "axes": ["original forward", "new side"],
    "ground_forward_to_side_by_tick": ground_samples,
    "ground_release_by_tick": stop_samples,
    "air_first_tick": air_samples,
}, indent=2))
