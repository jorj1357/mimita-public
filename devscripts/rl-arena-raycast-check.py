"""Wheel-style raycast comparison: arena2 curved mesh + OfficialPlanes vs pitch.obj."""
from __future__ import annotations

import importlib.util
import json
from pathlib import Path
import sys

import numpy as np

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "devscripts"))
import rl_arena_geometry as geo  # noqa: E402

SPEC = importlib.util.spec_from_file_location(
    "rl_arena_compare", ROOT / "devscripts" / "rl-arena-compare.py")
CMP = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(CMP)


def plane_t(o, d, point, normal):
    denom = float(np.dot(normal, d))
    if abs(denom) < 1e-12:
        return np.inf
    t = float(np.dot(normal, np.asarray(point) - o) / denom)
    return t if t > 1e-9 else np.inf


def main():
    glb = ROOT / "assets/maps/rl/arena2_normalized.glb"
    ref_path = ROOT / "assets/maps/rl/pitch.obj"
    tris, _, _ = geo.load_glb_triangles(
        glb, apply_transform=True, exclude_name_prefixes=("Cube.",))
    # canonical physical RL space: x length, y width, z up.
    cand = np.stack([tris[:, :, 1], tris[:, :, 0], tris[:, :, 2]], axis=-1)
    cand = cand[:, [0, 2, 1], :]
    ref, _ = geo.load_obj_triangles(ref_path, units_per_meter=100.0)
    cfg = json.loads((ROOT / "config/reference/rocketgpu-official-planes.json")
                     .read_text(encoding="utf-8"))
    planes = []
    for plane in cfg["planes"]:
        p_bt = plane["point_bt"]
        n_bt = plane["normal_bt"]
        # Bullet (X width, Y length, Z up) -> canonical physical (x length, y width, z), /2.
        point = np.array([p_bt[1] / 2.0, p_bt[0] / 2.0, p_bt[2] / 2.0])
        normal = np.array([n_bt[1], n_bt[0], n_bt[2]], dtype=float)
        planes.append((point, normal))

    origins, directions, labels = [], [], []
    for x in np.arange(-50.0, 50.01, 5.0):
        for y in np.arange(-40.0, 40.01, 4.0):
            origins.append([float(x), float(y), 2.0])
            directions.append([0.0, 0.0, -1.0])
            labels.append("floor")
    for x in np.arange(-50.0, 50.01, 5.0):
        for z in (0.5, 1.0, 2.0, 3.0, 5.0, 12.0, 19.0):
            for sign in (-1.0, 1.0):
                origins.append([float(x), 39.0 * sign, float(z)])
                directions.append([0.0, sign, 0.0])
                labels.append("side_wall")
    for x in np.arange(-50.0, 50.01, 5.0):
        for y in np.arange(-36.0, 36.01, 6.0):
            origins.append([float(x), float(y), 19.5])
            directions.append([0.0, 0.0, 1.0])
            labels.append("ceiling")
    for y in np.arange(-36.0, 36.01, 4.0):
        for z in (0.5, 1.0, 2.0, 4.0, 10.0):
            for sign in (-1.0, 1.0):
                origins.append([49.0 * sign, float(y), float(z)])
                directions.append([sign, 0.0, 0.0])
                labels.append("end_wall")
    origins = np.asarray(origins)
    directions = np.asarray(directions)
    labels = np.asarray(labels)
    cand_t, _ = CMP.raycast(origins, directions, cand)
    for i in range(len(origins)):
        for point, normal in planes:
            cand_t[i] = min(cand_t[i], plane_t(origins[i], directions[i], point, normal))
    ref_t, _ = CMP.raycast(origins, directions, ref)
    both = np.isfinite(cand_t) & np.isfinite(ref_t)
    by_label = {}
    for label in sorted(set(labels.tolist())):
        mask = labels == label
        matched = mask & both
        diffs = np.abs(cand_t[matched] - ref_t[matched])
        by_label[label] = {
            "rays": int(mask.sum()),
            "both_hits": int(matched.sum()),
            "missing_in_candidate": int((mask & np.isfinite(ref_t) & ~np.isfinite(cand_t)).sum()),
            "extra_in_candidate": int((mask & ~np.isfinite(ref_t) & np.isfinite(cand_t)).sum()),
            "over_1mm": int((diffs > 0.001).sum()),
            "over_1cm": int((diffs > 0.01).sum()),
            "max_diff_m": float(diffs.max()) if len(diffs) else 0.0,
            "p95_diff_m": float(np.percentile(diffs, 95)) if len(diffs) else 0.0,
        }
    report = {
        "candidate": "arena2_normalized curved nodes 0-15 + RocketGPU OfficialPlanes()",
        "reference": "assets/maps/rl/pitch.obj",
        "planes_canonical_physical": [
            {"point": p.tolist(), "normal": n.tolist()} for p, n in planes],
        "rays": int(len(origins)),
        "by_label": by_label,
    }
    out = ROOT / ".dev/rl-physics-gate1/arena2-official-planes-raycasts.json"
    out.write_text(json.dumps(report, indent=2) + "\n", encoding="utf-8")
    print(json.dumps(report, indent=2))


if __name__ == "__main__":
    main()
