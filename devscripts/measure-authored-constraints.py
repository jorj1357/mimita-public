#!/usr/bin/env python3
"""Summarize authored-constraint Play Test samples from a run's client journal."""
from __future__ import annotations

import argparse
import json
import math
from collections import defaultdict
from pathlib import Path


def finite(value):
    return isinstance(value, (int, float)) and math.isfinite(value)


def extrema_count(values):
    count = 0
    direction = 0
    last = None
    for value in values:
        if last is None:
            last = value
            continue
        delta = value - last
        if abs(delta) < 1e-4:
            continue
        new_direction = 1 if delta > 0 else -1
        if direction and new_direction != direction:
            count += 1
        direction = new_direction
        last = value
    return count


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("run_dir")
    parser.add_argument("--out", default="")
    args = parser.parse_args()
    run = Path(args.run_dir)
    journal = run / "client-01" / "events.jsonl"
    samples = defaultdict(list)
    runtime_events = []
    for line in journal.read_text(encoding="utf-8", errors="replace").splitlines():
        if not line.strip():
            continue
        try:
            event = json.loads(line)
        except json.JSONDecodeError:
            continue
        fields = event.get("fields") or {}
        if event.get("event") == "editor.runtime.spawned":
            runtime_events.append({
                "tick": event.get("tick"),
                "constraint_count": fields.get("constraint_count"),
                "rope_count": fields.get("rope_count"),
                "runtime_generation": fields.get("runtime_generation"),
            })
        if event.get("event") != "editor.constraint.sample":
            continue
        if not fields.get("playtest_active") or fields.get("simulation_paused"):
            continue
        samples[str(fields.get("constraint_id", ""))].append(fields)

    report = {"run_dir": str(run), "journal": str(journal), "runtime": runtime_events,
              "constraints": {}}
    # Late quarter is the settled window. Anchor/axis tolerances apply there;
    # rod/rope/weld tolerances apply over the whole Play Test; spring is judged
    # by oscillation then position stability rather than noisy solver velocity.
    thresholds = {
        "point": {"late_anchor_error_m": 0.02, "anchor_error_m": 0.05},
        "rod": {"distance_error_abs_m": 0.05},
        "hinge": {"late_anchor_error_m": 0.02, "late_axis_error_deg": 1.0},
        "motor": {"late_anchor_error_m": 0.02, "late_axis_error_deg": 1.0},
        "weld": {"late_anchor_error_m": 0.02,
                 "late_orientation_error_deg": 0.5,
                 "anchor_error_m": 0.10,
                 "orientation_error_deg": 5.0},
        "rope": {"endpoint_distance_max_m": 20.25},
    }
    for cid, rows in sorted(samples.items()):
        # Drop the Play Test return/reset sample (body teleports back to its
        # authored start pose) so it cannot masquerade as settling motion.
        if len(rows) > 2 and rows[-1].get("dynamic_position_m") == rows[0].get("dynamic_position_m"):
            rows = rows[:-1]
        kind = str(rows[0].get("constraint_type", ""))
        distances = [r["endpoint_distance_m"] for r in rows if finite(r.get("endpoint_distance_m"))]
        error_abs = [abs(r["distance_error_m"]) for r in rows if finite(r.get("distance_error_m"))]
        anchors = [r["anchor_error_m"] for r in rows if finite(r.get("anchor_error_m"))]
        axes = [r["axis_error_deg"] for r in rows if finite(r.get("axis_error_deg"))]
        orientation = [r["orientation_error_deg"] for r in rows if finite(r.get("orientation_error_deg"))]
        speeds = []
        angular = []
        positions = []
        for r in rows:
            vel = r.get("dynamic_velocity_mps")
            if isinstance(vel, list) and len(vel) == 3 and all(finite(v) for v in vel):
                speeds.append(math.sqrt(sum(v * v for v in vel)))
            omega = r.get("relative_angular_speed_radps")
            if finite(omega):
                angular.append(omega)
            pos = r.get("dynamic_position_m")
            if isinstance(pos, list) and len(pos) == 3 and all(finite(v) for v in pos):
                positions.append(pos)
        nonfinite = 0
        for r in rows:
            for value in r.values():
                if isinstance(value, float) and not math.isfinite(value):
                    nonfinite += 1
                elif isinstance(value, list):
                    nonfinite += sum(1 for x in value if isinstance(x, float) and not math.isfinite(x))
        quarter = max(1, len(rows) // 4)
        late = rows[-quarter:]
        late_speeds = []
        for r in late:
            vel = r.get("dynamic_velocity_mps")
            if isinstance(vel, list) and len(vel) == 3 and all(finite(v) for v in vel):
                late_speeds.append(math.sqrt(sum(v * v for v in vel)))
        late_angular = [r["relative_angular_speed_radps"] for r in late
                        if finite(r.get("relative_angular_speed_radps"))]
        late_distances = [r["endpoint_distance_m"] for r in late
                          if finite(r.get("endpoint_distance_m"))]
        late_anchors = [r["anchor_error_m"] for r in late
                        if finite(r.get("anchor_error_m"))]
        late_axes = [r["axis_error_deg"] for r in late
                     if finite(r.get("axis_error_deg"))]
        late_orientation = [r["orientation_error_deg"] for r in late
                            if finite(r.get("orientation_error_deg"))]
        moved = 0.0
        if len(positions) >= 2:
            moved = max(math.dist(positions[0], p) for p in positions)
        entry = {
            "kind": kind,
            "sample_count": len(rows),
            "ticks": [rows[0].get("server_tick"), rows[-1].get("server_tick")],
            "distance_min_m": round(min(distances), 5) if distances else None,
            "distance_max_m": round(max(distances), 5) if distances else None,
            "distance_range_m": round(max(distances) - min(distances), 5) if distances else None,
            "distance_error_abs_max_m": round(max(error_abs), 5) if error_abs else None,
            "anchor_error_max_m": round(max(anchors), 5) if anchors else None,
            "axis_error_max_deg": round(max(axes), 5) if axes else None,
            "orientation_error_max_deg": round(max(orientation), 5) if orientation else None,
            "dynamic_direction_reversals": extrema_count(distances),
            "dynamic_motion_extent_m": round(moved, 5),
            "late_speed_max_mps": round(max(late_speeds), 5) if late_speeds else None,
            "late_distance_range_m": round(max(late_distances) - min(late_distances), 5)
                if late_distances else None,
            "late_anchor_error_max_m": round(max(late_anchors), 5) if late_anchors else None,
            "late_axis_error_max_deg": round(max(late_axes), 5) if late_axes else None,
            "late_orientation_error_max_deg": round(max(late_orientation), 5)
                if late_orientation else None,
            "angular_speed_min_radps": round(min(angular), 5) if angular else None,
            "angular_speed_max_radps": round(max(angular), 5) if angular else None,
            "late_angular_speed_mean_radps": round(sum(late_angular) / len(late_angular), 5)
                if late_angular else None,
            "target_angular_speed_radps": rows[-1].get("target_angular_speed_radps"),
            "nonfinite_count": nonfinite,
        }
        limit = thresholds.get(kind)
        if limit:
            for key, bound in limit.items():
                source = {
                    "anchor_error_m": anchors,
                    "late_anchor_error_m": late_anchors,
                    "axis_error_deg": axes,
                    "late_axis_error_deg": late_axes,
                    "orientation_error_deg": orientation,
                    "late_orientation_error_deg": late_orientation,
                    "distance_error_abs_m": error_abs,
                    "endpoint_distance_max_m": distances,
                }[key]
                entry[key + "_limit"] = bound
                entry[key + "_ok"] = bool(source) and max(source) <= bound
        if kind == "motor":
            target = entry.get("target_angular_speed_radps") or 0.0
            mean = entry.get("late_angular_speed_mean_radps")
            entry["target_speed_ok"] = (
                mean is not None and target != 0.0 and abs(mean - target) <= abs(target) * 0.05
            )
        if kind == "spring":
            late_range = entry.get("late_distance_range_m")
            entry["late_distance_range_m_limit"] = 0.05
            entry["oscillation_ok"] = entry["dynamic_direction_reversals"] >= 3
            entry["settled_position_ok"] = (
                late_range is not None and late_range <= 0.05
            )
        report["constraints"][cid] = entry

    text = json.dumps(report, indent=2)
    print(text)
    if args.out:
        out = Path(args.out)
        out.parent.mkdir(parents=True, exist_ok=True)
        out.write_text(text + "\n", encoding="utf-8")


if __name__ == "__main__":
    main()
