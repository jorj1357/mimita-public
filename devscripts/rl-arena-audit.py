"""Audit duplicate/overlapping arena2 geometry and authored map surfaces."""
from __future__ import annotations

import json
from pathlib import Path
import re
import sys

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "devscripts"))
import rl_arena_geometry as geo  # noqa: E402


def load_config_with_comments(path: Path):
    text = path.read_text(encoding="utf-8")
    text = re.sub(r"(?m)^\s*//.*$", "", text)
    text = re.sub(r"//.*$", "", text)
    return json.loads(text)


def main():
    glb = Path("assets/maps/rl/arena2_normalized.glb")
    triangles, nodes, document = geo.load_glb_triangles(glb, apply_transform=True)
    by_name = {}
    box_nodes = []
    shell_triangles = 0
    box_triangles = 0
    for entry in nodes:
        name = entry["name"]
        by_name[name] = entry
        if name.startswith("Cube."):
            box_nodes.append(entry)
            box_triangles += entry["triangles"]
        else:
            shell_triangles += entry["triangles"]
    map_audits = []
    for rel in ("config/maps/rl_arena.json", "config/maps/arena2.json"):
        path = ROOT / rel
        if not path.is_file():
            continue
        config = load_config_with_comments(path)
        blocks = config.get("blocks", [])
        collision_blocks = [b for b in blocks if b.get("collision", True)]
        surface_ids = [b.get("id") for b in collision_blocks
                       if any(token in str(b.get("id", "")).lower()
                              for token in ("floor", "ceiling", "wall"))]
        map_audits.append({
            "path": rel,
            "mapId": config.get("mapId"),
            "collision_blocks": len(collision_blocks),
            "floor_ceiling_wall_block_ids": surface_ids,
            "glb_objects": config.get("glb_objects", []),
            "note": "If this map loads a full arena GLB that already contains "
                    "floor/ceiling/walls, these authored blocks are duplicate "
                    "collision surfaces and must not be combined with the GLB.",
        })
    compare_path = ROOT / ".dev/rl-physics-gate1/arena2-compare.json"
    compare = json.loads(compare_path.read_text(encoding="utf-8")) if compare_path.is_file() else {}
    report = {
        "normalized_glb": str(glb),
        "triangles": int(len(triangles)),
        "shell_nodes": len(nodes) - len(box_nodes),
        "shell_triangles": int(shell_triangles),
        "box_nodes": box_nodes,
        "box_triangles": int(box_triangles),
        "exact_duplicate_faces": compare.get("topology", {}).get("candidate", {}).get("exact_duplicate_faces"),
        "overlap_findings": [
            ("Nodes Cube.008..Cube.011 add outer floor, side-wall and ceiling "
             "boxes. Their outer faces extend beyond the curved shell and "
             "account for the 16 vertices over 1 cm and 16 flipped normals."),
            ("The flat side-wall boxes overlap the curved side shell; "
             "wheel-ray at x=0, z=1 differs from pitch.obj by 0.544203 m."),
        ],
        "collision_policy": "config/reference/arena2-collision-policy.json",
        "mathematical_planes": "config/reference/rocketgpu-official-planes.json",
        "map_config_audit": map_audits,
        "runtime_code_audit": {
            "sources_checked": [
                "src/world/world-gltf-loader.cpp",
                "src/map/map-loader-gltf-nodes.cpp",
                "src/map/map-loader-collision.cpp",
                "src/map/map_loader.cpp",
            ],
            "finding": "Collision triangles come from the loaded GLB plus "
                       "authored map blocks; no implicit engine-generated "
                       "floor/wall/ceiling collision mesh was found in these "
                       "loaders. Duplicates are data-level (GLB box nodes and "
                       "authored floor/ceiling/wall blocks).",
        },
    }
    out = ROOT / ".dev/rl-physics-gate1/arena-duplicate-audit.json"
    out.write_text(json.dumps(report, indent=2) + "\n", encoding="utf-8")
    print(json.dumps({
        "triangles": report["triangles"],
        "shell_triangles": report["shell_triangles"],
        "box_triangles": report["box_triangles"],
        "map_configs": [(m["path"], m["collision_blocks"],
                         m["floor_ceiling_wall_block_ids"]) for m in map_audits],
    }, indent=2))


if __name__ == "__main__":
    main()
