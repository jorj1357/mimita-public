"""Compare production/lab actual states against a mimita.rl.truth.v1 stream.

Inputs:
  --truth   truth.jsonl produced by rocketgpu-chronos-export.py
  --actual  JSONL with a header line (optional) and one row per tick carrying
            cars[{position,orientation,velocity,angular_velocity}] and
            ball{position,orientation,velocity,angular_velocity} in MiMITA
            units, plus tick (and optional frame/name). Rows are matched by tick.
Output:
  --events  JSONL of mimita.rl.divergence.v1 events (first/additional/summary)
  stdout    compact summary JSON

Comparison is exact float32 equality on every pose/orientation/velocity/
angular-velocity component. No state write-back, snapping or tolerance fudge.
"""
from __future__ import annotations

import argparse
import json
import math
import sys
from pathlib import Path

import numpy as np

SCHEMA = "mimita.rl.divergence.v1"
FIELDS = (
    ("position", 3),
    ("orientation", 4),
    ("velocity", 3),
    ("angular_velocity", 3),
)


def f32(value):
    return np.float32(value)


def ulp_error(actual: float, expected: float) -> int:
    a = np.asarray(actual, dtype=np.float32).view(np.uint32)
    e = np.asarray(expected, dtype=np.float32).view(np.uint32)
    ao = np.where((a & 0x80000000) != 0, (~a) & 0xFFFFFFFF, a | 0x80000000)
    eo = np.where((e & 0x80000000) != 0, (~e) & 0xFFFFFFFF, e | 0x80000000)
    return int(abs(int(ao) - int(eo)))


def bits_hex(value: float) -> str:
    return f"0x{int(np.asarray(value, dtype=np.float32).view(np.uint32)):08x}"


def numeric(value):
    if value is None:
        return None
    v = float(value)
    return v if math.isfinite(v) else None


def load_rows(path: Path):
    rows = {}
    header = None
    for line in path.read_text(encoding="utf-8").splitlines():
        if not line.strip():
            continue
        obj = json.loads(line)
        if obj.get("kind") in ("header", "controls_header"):
            if header is None:
                header = obj
            continue
        if "tick" in obj:
            rows[int(obj["tick"])] = obj
    return header, rows


def component_name(index: int) -> str:
    return ("x", "y", "z", "w")[index]


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--truth", required=True)
    parser.add_argument("--actual", required=True)
    parser.add_argument("--events", required=True)
    parser.add_argument("--simulation-instance", default="in-game-production")
    args = parser.parse_args()

    truth_path = Path(args.truth)
    actual_path = Path(args.actual)
    truth_header, truth_rows = load_rows(truth_path)
    actual_header, actual_rows = load_rows(actual_path)
    if truth_header is None:
        raise SystemExit("truth file has no header")
    solver_revision = truth_header.get("solver_revision", "")
    arena_sha = truth_header.get("arena_sha256", "")
    recording = truth_header.get("recording", "")
    segment = truth_header.get("segment", 0)

    events = []
    total = 0
    exact = 0
    missing_ticks = []
    for tick in sorted(actual_rows):
        if tick not in truth_rows:
            missing_ticks.append(tick)
            continue
        expected_row = truth_rows[tick]
        actual_row = actual_rows[tick]
        for kind_key, truth_list_key in (("car", "cars"), ("ball", "ball")):
            t_entities = expected_row.get(truth_list_key)
            a_entities = actual_row.get(truth_list_key)
            if kind_key == "ball":
                t_entities = [t_entities] if isinstance(t_entities, dict) else []
                a_entities = [a_entities] if isinstance(a_entities, dict) else []
            else:
                t_entities = t_entities or []
                a_entities = a_entities or []
            for index, t_ent in enumerate(t_entities):
                a_ent = a_entities[index] if index < len(a_entities) and isinstance(a_entities[index], dict) else {}
                name = "ball" if kind_key == "ball" else f"car{index + 1}"
                for field, width in FIELDS:
                    t_vals = t_ent.get(field) or []
                    a_vals = a_ent.get(field) or []
                    for comp in range(width):
                        total += 1
                        if comp >= len(t_vals) or comp >= len(a_vals):
                            events.append({
                                "schema": SCHEMA, "event": "rl.physics.divergence",
                                "status": "first" if not events else "additional",
                                "simulation_instance": args.simulation_instance,
                                "recording": {"name": recording,
                                              "sha256": truth_header.get("recording_sha256", "")},
                                "segment": segment, "tick": tick,
                                "entity": {"name": name, "index": index, "kind": kind_key},
                                "field": {"name": field, "component": component_name(comp),
                                          "index": comp, "canonical": f"{field}.{component_name(comp)}"},
                                "expected": numeric(t_vals[comp]) if comp < len(t_vals) else None,
                                "actual": numeric(a_vals[comp]) if comp < len(a_vals) else None,
                                "absolute_error": None, "ulp_error": None,
                                "expected_bits": "", "actual_bits": "",
                                "solver_revision": solver_revision, "arena_sha256": arena_sha,
                                "tolerances": {"exact": 0.0, "within_1ulp": True},
                            })
                            continue
                        e = f32(t_vals[comp])
                        a = f32(a_vals[comp])
                        if e == a or (math.isnan(float(e)) and math.isnan(float(a))):
                            exact += 1
                            continue
                        events.append({
                            "schema": SCHEMA, "event": "rl.physics.divergence",
                            "status": "first" if not events else "additional",
                            "simulation_instance": args.simulation_instance,
                            "recording": {"name": recording,
                                          "sha256": truth_header.get("recording_sha256", "")},
                            "segment": segment, "tick": tick,
                            "entity": {"name": name, "index": index, "kind": kind_key},
                            "field": {"name": field, "component": component_name(comp),
                                      "index": comp, "canonical": f"{field}.{component_name(comp)}"},
                            "expected": numeric(float(e)),
                            "actual": numeric(float(a)),
                            "absolute_error": abs(float(a) - float(e)) if math.isfinite(float(a)) and math.isfinite(float(e)) else None,
                            "ulp_error": ulp_error(a, e),
                            "expected_bits": bits_hex(e),
                            "actual_bits": bits_hex(a),
                            "solver_revision": solver_revision,
                            "arena_sha256": arena_sha,
                            "tolerances": {"exact": 0.0, "within_1ulp": True},
                        })
    summary = {
        "schema": SCHEMA,
        "event": "rl.physics.divergence",
        "status": "summary",
        "simulation_instance": args.simulation_instance,
        "recording": {"name": recording, "sha256": truth_header.get("recording_sha256", "")},
        "segment": segment,
        "actual_ticks": len(actual_rows),
        "truth_ticks": len(truth_rows),
        "missing_truth_ticks": missing_ticks,
        "exact_field_checks": exact,
        "total_field_checks": total,
        "exact": bool(total > 0 and exact == total and not missing_ticks),
        "first_divergence": none_first(events),
        "solver_revision": solver_revision,
        "arena_sha256": arena_sha,
    }
    out_path = Path(args.events)
    out_path.parent.mkdir(parents=True, exist_ok=True)
    with out_path.open("w", encoding="utf-8", newline="\n") as handle:
        for event in events:
            handle.write(json.dumps(event, separators=(",", ":")) + "\n")
        handle.write(json.dumps(summary, separators=(",", ":")) + "\n")
    print(json.dumps(summary, indent=2, sort_keys=True))
    return 0 if summary["exact"] else 1


def none_first(events):
    return events[0] if events else None


if __name__ == "__main__":
    sys.exit(main())
