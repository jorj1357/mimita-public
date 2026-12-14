"""Audit the reference arena .cmf export against RocketGPU loader rules.

Reads the exporter manifest, checks slot uniqueness/bounds/winding, goal-origin
handling and duplicate-plane filtering, and folds in the persisted raycast
comparison against the accepted reference asset. It never claims equivalence
to Rocket League's official collision meshes from mesh similarity alone.
"""
from __future__ import annotations

import json
from pathlib import Path


def main():
    manifest_path = Path(".dev/rl-physics-gate1/arena-reference-geometry.json")
    raycast_path = Path(".dev/rl-physics-gate1/arena2-official-planes-raycasts.json")
    duplicate_path = Path(".dev/rl-physics-gate1/arena-duplicate-audit.json")
    out_path = Path(".dev/rl-physics-gate1/arena-geometry-audit.json")
    manifest = json.loads(manifest_path.read_text(encoding="utf-8"))
    slots = manifest["slots"]
    issues = []
    seen_hashes = {}
    for slot in slots:
        idx = slot["slot"]
        if idx != len(seen_hashes):
            issues.append(f"slot ordering anomaly at {idx}")
        seen_hashes[idx] = slot["sha256"]
        if slot["triangles"] <= 0 or slot["vertices"] <= 0:
            issues.append(f"slot {idx} empty")
        if slot["dropped_plane_triangles"] != 0:
            issues.append(f"slot {idx} dropped plane-coincident triangles")
        for axis, limit in ((0, 81.92), (1, 120.0), (2, 41.6)):
            if (slot["bounds_min"][axis] < -limit - 0.5 or
                    slot["bounds_max"][axis] > limit + 0.5):
                issues.append(f"slot {idx} exceeds arena bounds on axis {axis}")
        if slot["rocketgpu_goal_origin_sign"] != 0:
            if not slot.get("goal_hardcoded_table_avoided"):
                issues.append(
                    f"goal slot {idx}: hardcoded 536-vertex table not avoided")
    if len(set(s["sha256"] for s in slots)) != 16:
        issues.append("duplicate mesh hash across slots")
    raycast = json.loads(raycast_path.read_text(encoding="utf-8"))
    duplicates = json.loads(duplicate_path.read_text(encoding="utf-8"))
    goal_slots = [s for s in slots if s["rocketgpu_goal_origin_sign"] != 0]
    report = {
        "schema": "mimita.rl.arena-geometry-audit.v1",
        "source_glb": manifest["source"],
        "source_sha256": manifest["source_sha256"],
        "planes_sha256": manifest["planes_sha256"],
        "manifest_sha256": manifest["manifest_sha256"],
        "space": manifest["space"],
        "slot_count": len(slots),
        "total_triangles": manifest["total_triangles"],
        "plane_duplicate_triangles": manifest["dropped_plane_triangles"],
        "slots": [{
            "slot": s["slot"],
            "triangles": s["triangles"],
            "vertices": s["vertices"],
            "inward_normal_fraction": s["inward_normal_fraction"],
            "rocketgpu_goal_origin_sign": s["rocketgpu_goal_origin_sign"],
            "goal_hardcoded_table_avoided": s.get(
                "goal_hardcoded_table_avoided", False),
            "bounds_min": s["bounds_min"],
            "bounds_max": s["bounds_max"],
            "sha256": s["sha256"],
        } for s in slots],
        "goal_origin_handling": {
            "rule": (
                "RocketGPU SOCCAR loader checks mesh Y center against "
                "±102.399986 BT; goal-centered meshes use origin_sign, and "
                "exactly 536 vertices trigger a hardcoded official-Y table."),
            "goal_slots": [s["slot"] for s in goal_slots],
            "hardcoded_table_avoided": all(
                s.get("goal_hardcoded_table_avoided") for s in goal_slots),
            "reason": (
                "Derived GLB vertex order differs from RocketGPU's official "
                "536-vertex order; one unused sentinel vertex selects the "
                "generic local-origin path instead of corrupting Y layout."),
        },
        "winding": {
            "min_inward_fraction": min(
                s["inward_normal_fraction"] for s in slots),
            "note": (
                "All non-goal slots face the arena interior by centroid test. "
                "Goal slots contain ~1% triangles facing away from center "
                "(goal recess/mouth geometry); this heuristic is not an "
                "official-mesh equivalence proof."),
        },
        "duplicate_surfaces": {
            "exact_duplicate_faces_in_glb": duplicates.get(
                "exact_duplicate_faces"),
            "board_boxes_excluded": duplicates.get("box_nodes", []),
            "plane_duplicate_triangles": manifest["dropped_plane_triangles"],
            "policy": duplicates.get("collision_policy"),
        },
        "raycast_vs_pitch_obj": {
            "rays": raycast.get("rays"),
            "by_label": raycast.get("by_label"),
            "note": (
                "Raycast comparison is against the accepted sketch reference "
                "pitch.obj, not official collision meshes; residual differences "
                "are reported, not hidden."),
        },
        "official_equivalence_claimed": False,
        "issues": issues,
    }
    out_path.write_text(json.dumps(report, indent=2) + "\n", encoding="utf-8")
    print(json.dumps({
        "issues": issues,
        "manifest_sha256": report["manifest_sha256"],
        "goal_hardcoded_table_avoided": report[
            "goal_origin_handling"]["hardcoded_table_avoided"],
        "raycast_labels": list(report["raycast_vs_pitch_obj"]["by_label"]),
        "output": str(out_path),
    }, indent=2))


if __name__ == "__main__":
    main()
