"""Normalize arena2.glb node transforms to standard Soccar physical metres.

The source arena2.glb stores standard-size meshes with an extra 2x node scale.
This writes a derived GLB with every root node translation/scale multiplied by
0.5. The binary geometry, indices, and JSON topology stay identical.
"""
from __future__ import annotations

import argparse
import hashlib
import json
from pathlib import Path
import sys

import numpy as np

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "devscripts"))
import rl_arena_geometry as geo  # noqa: E402


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--glb", default="assets/maps/rl/arena2.glb")
    parser.add_argument("--out", default="assets/maps/rl/arena2_normalized.glb")
    parser.add_argument("--scale", type=float, default=0.5)
    parser.add_argument("--report", default=".dev/rl-physics-gate1/arena2-normalization.json")
    args = parser.parse_args()
    source = Path(args.glb)
    output = Path(args.out)
    document, binary = geo.read_glb(source)
    source_triangles, _, _ = geo.load_glb_triangles(source)
    source_min, source_max = geo.bounds(source_triangles)
    scale = float(args.scale)
    for node in document.get("nodes", []):
        if "matrix" in node and len(node["matrix"]) == 16:
            node["matrix"] = [v * scale for v in node["matrix"]]
            continue
        if "translation" in node:
            node["translation"] = [v * scale for v in node["translation"]]
        if "scale" in node:
            node["scale"] = [v * scale for v in node["scale"]]
    output.parent.mkdir(parents=True, exist_ok=True)
    geo.write_glb(output, document, binary)
    normalized_triangles, nodes_info, _ = geo.load_glb_triangles(output)
    normalized_min, normalized_max = geo.bounds(normalized_triangles)
    boxes = {n["name"]: n for n in nodes_info
             if n["name"].startswith("Cube.")}
    floor = boxes.get("Cube.008")
    left_wall = boxes.get("Cube.009")
    right_wall = boxes.get("Cube.010")
    ceiling = boxes.get("Cube.011")
    interior = {}
    if floor and left_wall and right_wall and ceiling:
        # Cube.009/010 inner faces are at x=-40.96 and x=+40.96 after scaling.
        width = abs(right_wall["bounds_min"][0] - left_wall["bounds_max"][0])
        field_length = right_wall["bounds_max"][1] - right_wall["bounds_min"][1]
        ceiling_m = ceiling["bounds_min"][2]
        goal_to_goal = floor["bounds_max"][1] - floor["bounds_min"][1]
        expected = {"width_m": 81.92, "field_length_m": 102.40,
                    "ceiling_m": 20.44, "goal_to_goal_m": 120.0}
        actual = {"width_m": width, "field_length_m": field_length,
                  "ceiling_m": ceiling_m, "goal_to_goal_m": goal_to_goal}
        interior = {
            "actual": actual,
            "expected": expected,
            "pass": {k: abs(actual[k] - expected[k]) < 1e-4 for k in expected},
        }
    report = {
        "source": str(source),
        "source_sha256": hashlib.sha256(source.read_bytes()).hexdigest(),
        "output": str(output),
        "output_sha256": hashlib.sha256(output.read_bytes()).hexdigest(),
        "scale": scale,
        "triangle_count": int(len(normalized_triangles)),
        "source_effective_bounds_min": source_min.tolist(),
        "source_effective_bounds_max": source_max.tolist(),
        "source_effective_size": (source_max - source_min).tolist(),
        "normalized_bounds_min": normalized_min.tolist(),
        "normalized_bounds_max": normalized_max.tolist(),
        "normalized_size": (normalized_max - normalized_min).tolist(),
        "validated_interior": interior,
        "expected_physical": {
            "width_m": 81.92,
            "field_length_m": 102.40,
            "ceiling_m": 20.44,
            "goal_to_goal_m": 120.0,
        },
        "note": "normalized GLB is physical RL metres; isolated worker converts "
                "physical metres to RocketSim Bullet space (x=length, y=width, "
                "scale 2 because RocketSim uses 50 UU per Bullet metre).",
        "nodes": nodes_info,
    }
    report_path = Path(args.report)
    report_path.parent.mkdir(parents=True, exist_ok=True)
    report_path.write_text(json.dumps(report, indent=2) + "\n", encoding="utf-8")
    print(json.dumps({k: report[k] for k in (
        "source", "source_sha256", "output", "output_sha256",
        "source_effective_size", "normalized_size", "triangle_count")}, indent=2))


if __name__ == "__main__":
    main()
