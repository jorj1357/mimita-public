"""Export validated RocketGPU Soccar collision meshes from arena2_normalized.glb.

RocketGPU's official SOCCAR loader reads 16 world-space triangle meshes
(mesh_0.cmf .. mesh_15.cmf) in Bullet units and adds the four mathematical
planes from rocketgpu-official-planes.json. This exporter:

- maps GLB nodes named mesh_0..mesh_15 to the matching RocketGPU slots;
- applies node transforms and converts physical metres to Bullet (x2);
- keeps the triangle winding expected by RocketGPU (normals face the playable
  interior) and reports the inward-normal fraction;
- drops triangles that lie exactly on one of the mathematical planes so the
  floor/ceiling/side walls are never doubled;
- writes the legacy .cmf binary (int32 num_tris, num_verts, indices, vertices);
- writes a manifest with hashes, bounds, per-slot checks and goal-origin notes.

Output is reference-arena data under .dev; the source GLB is the canonical
visual and collision reference. No game source or config is modified.
"""
from __future__ import annotations

import argparse
import hashlib
import json
from pathlib import Path
import struct
import sys

import numpy as np

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "devscripts"))
import rl_arena_geometry as geo  # noqa: E402

K_GOAL_ORIGIN_Y_BT = 102.39998626708984
MESH_COUNT = 16


def plane_sets(cfg: dict):
    """Return (point, normal) plane definitions in Bullet space."""
    planes = []
    for plane in cfg["planes"]:
        planes.append((
            np.asarray(plane["point_bt"], dtype=np.float64),
            np.asarray(plane["normal_bt"], dtype=np.float64),
            plane["name"],
        ))
    return planes


def on_plane(triangles: np.ndarray, point, normal, tol=1e-4):
    distances = np.einsum("ijk,k->ij", triangles - point, normal)
    return np.all(np.abs(distances) <= tol, axis=1)


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--glb",
                        default="assets/maps/rl/arena2_normalized.glb")
    parser.add_argument("--planes",
                        default="config/reference/rocketgpu-official-planes.json")
    parser.add_argument("--out-dir",
                        default=".dev/rocketgpu-collision-meshes-reference/soccar")
    parser.add_argument("--report",
                        default=".dev/rl-physics-gate1/arena-reference-geometry.json")
    args = parser.parse_args()

    glb = Path(args.glb)
    document, binary = geo.read_glb(glb)
    matrices = geo.world_matrices(document)
    planes = plane_sets(json.loads(Path(args.planes).read_text(encoding="utf-8")))

    slots = {}
    for node_index, node in enumerate(document.get("nodes", [])):
        name = node.get("name", "")
        if not name.startswith("mesh_"):
            continue
        try:
            slot = int(name.split("_", 1)[1].split(".")[0])
        except ValueError:
            continue
        if not 0 <= slot < MESH_COUNT:
            continue
        matrix = matrices.get(node_index, np.eye(4))
        mesh = document["meshes"][node["mesh"]]
        parts = []
        for primitive in mesh.get("primitives", []):
            positions = geo.accessor(
                document, binary, primitive["attributes"]["POSITION"]).astype(np.float64)
            indices = (geo.accessor(document, binary, primitive["indices"]).reshape(-1)
                       if "indices" in primitive else np.arange(len(positions)))
            triangles = positions[indices].reshape(-1, 3, 3)
            flat = triangles.reshape(-1, 3)
            homogeneous = np.concatenate([flat, np.ones((len(flat), 1))], axis=1)
            transformed = (homogeneous @ matrix.T)[:, :3].reshape(-1, 3, 3)
            parts.append(transformed)
        if parts:
            slots[slot] = np.concatenate(parts) * 2.0  # physical m -> Bullet

    missing = [i for i in range(MESH_COUNT) if i not in slots]
    if missing:
        raise SystemExit(f"GLB is missing collision slots: {missing}")

    out_dir = Path(args.out_dir)
    out_dir.mkdir(parents=True, exist_ok=True)
    report = {
        "source": str(glb),
        "source_sha256": hashlib.sha256(glb.read_bytes()).hexdigest(),
        "planes": str(args.planes),
        "planes_sha256": hashlib.sha256(
            Path(args.planes).read_bytes()).hexdigest(),
        "space": "Bullet (X width, Y length, Z up; 50 UU per metre)",
        "goal_origin_y_bt": K_GOAL_ORIGIN_Y_BT,
        "slots": [],
        "total_triangles": 0,
        "dropped_plane_triangles": 0,
    }

    center = np.array([0.0, 0.0, 20.0], dtype=np.float64)
    for slot in range(MESH_COUNT):
        triangles = slots[slot]
        dropped = np.zeros(len(triangles), dtype=bool)
        for point, normal, _name in planes:
            dropped |= on_plane(triangles, point, normal)
        kept = triangles[~dropped]
        report["dropped_plane_triangles"] += int(dropped.sum())
        if len(kept) == 0:
            raise SystemExit(f"slot {slot} has no triangles after plane filter")

        normals = np.cross(kept[:, 1] - kept[:, 0], kept[:, 2] - kept[:, 0])
        lengths = np.linalg.norm(normals, axis=1, keepdims=True)
        bad = lengths[:, 0] < 1e-12
        if bad.any():
            kept = kept[~bad]
            normals = normals[~bad]
            lengths = lengths[~bad]
        normals = normals / lengths
        centroids = kept.mean(axis=1)
        to_center = center - centroids
        to_center /= np.maximum(np.linalg.norm(to_center, axis=1, keepdims=True),
                                1e-12)
        inward = float((np.einsum("ij,ij->i", normals, to_center) > 0.0).mean())

        # Deduplicate vertices by exact float32 value.
        flat = kept.reshape(-1, 3).astype("<f4")
        vertices, inverse = np.unique(flat, axis=0, return_inverse=True)
        vertices = np.ascontiguousarray(vertices, dtype="<f4")
        indices = inverse.astype("<i4").reshape(-1)
        payload = struct.pack("<ii", len(kept), len(vertices))
        payload += indices.tobytes()
        payload += vertices.tobytes()
        path = out_dir / f"mesh_{slot}.cmf"
        path.write_bytes(payload)

        bounds_min = flat.min(axis=0).astype(float).tolist()
        bounds_max = flat.max(axis=0).astype(float).tolist()
        center_y = 0.5 * (bounds_min[1] + bounds_max[1])
        origin_sign = (1 if center_y > K_GOAL_ORIGIN_Y_BT else
                       (-1 if center_y < -K_GOAL_ORIGIN_Y_BT else 0))
        # RocketGPU replaces every Y coordinate with its hardcoded official
        # goal table when a goal-centered mesh has exactly 536 vertices. Our
        # derived vertex order differs from that table, so add one unused
        # sentinel vertex to take the generic origin-shift path instead.
        goal_table_avoided = False
        if origin_sign != 0 and len(vertices) == 536:
            vertices = np.vstack([
                vertices, np.zeros((1, 3), dtype="<f4")]).astype("<f4")
            goal_table_avoided = True
            payload = struct.pack("<ii", len(kept), len(vertices))
            payload += indices.tobytes()
            payload += vertices.tobytes()
            path.write_bytes(payload)
        report["slots"].append({
            "slot": slot,
            "file": str(path),
            "sha256": hashlib.sha256(payload).hexdigest(),
            "triangles": int(len(kept)),
            "vertices": int(len(vertices)),
            "dropped_plane_triangles": int(dropped.sum()),
            "bounds_min": bounds_min,
            "bounds_max": bounds_max,
            "center_y_bt": float(center_y),
            "inward_normal_fraction": inward,
            "rocketgpu_goal_origin_sign": origin_sign,
            "goal_hardcoded_table_avoided": goal_table_avoided,
            "bytes": len(payload),
        })
        report["total_triangles"] += int(len(kept))

    report["manifest_sha256"] = hashlib.sha256(
        json.dumps([s["sha256"] for s in report["slots"]]).encode("utf-8")
    ).hexdigest()
    report_path = Path(args.report)
    report_path.parent.mkdir(parents=True, exist_ok=True)
    report_path.write_text(json.dumps(report, indent=2), encoding="utf-8")
    print(json.dumps({
        "out_dir": str(out_dir),
        "report": str(report_path),
        "total_triangles": report["total_triangles"],
        "dropped_plane_triangles": report["dropped_plane_triangles"],
        "goal_origin_slots": [
            s["slot"] for s in report["slots"]
            if s["rocketgpu_goal_origin_sign"] != 0],
        "min_inward_normal_fraction": min(
            s["inward_normal_fraction"] for s in report["slots"]),
        "manifest_sha256": report["manifest_sha256"],
    }, indent=2))


if __name__ == "__main__":
    main()
