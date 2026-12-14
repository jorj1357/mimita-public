"""Compare normalized arena2.glb against the measured Soccar collision mesh.

Canonical physical space: metres, X = goal-to-goal length, Y = width, Z = up.
Outputs JSON metrics plus a threshold-colored PLY and PNG.
"""
from __future__ import annotations

import argparse
import hashlib
import json
from pathlib import Path
import sys

import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt
import numpy as np

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "devscripts"))
import rl_arena_geometry as geo  # noqa: E402


def face_normals(tris):
    n = np.cross(tris[:, 1] - tris[:, 0], tris[:, 2] - tris[:, 0])
    norm = np.linalg.norm(n, axis=1)
    unit = np.zeros_like(n)
    good = norm > 1e-14
    unit[good] = n[good] / norm[good, None]
    return unit, 0.5 * norm


def nearest_on_triangles(points, tris, want_index=False, chunk=32):
    points = np.asarray(points, dtype=np.float64)
    tris = np.asarray(tris, dtype=np.float64)
    a = tris[:, 0]
    b = tris[:, 1]
    c = tris[:, 2]
    ab = b - a
    ac = c - a
    d00 = np.einsum("ij,ij->i", ab, ab)
    d01 = np.einsum("ij,ij->i", ab, ac)
    d11 = np.einsum("ij,ij->i", ac, ac)
    denom = d00 * d11 - d01 * d01
    good_tri = denom > 1e-24
    safe_denom = np.where(good_tri, denom, 1.0)
    bc = c - b
    ca = a - c
    bc2 = np.einsum("ij,ij->i", bc, bc)
    ca2 = np.einsum("ij,ij->i", ca, ca)
    ab2 = d00
    best_d2 = np.full(len(points), np.inf, dtype=np.float64)
    best_idx = np.zeros(len(points), dtype=np.int64)
    for start in range(0, len(points), chunk):
        p = points[start:start + chunk]
        k = len(p)
        ap = p[:, None, :] - a[None, :, :]  # k,T,3
        d20 = np.einsum("kti,ti->kt", ap, ab)
        d21 = np.einsum("kti,ti->kt", ap, ac)
        v = (d11[None, :] * d20 - d01[None, :] * d21) / safe_denom[None, :]
        w = (d00[None, :] * d21 - d01[None, :] * d20) / safe_denom[None, :]
        u = 1.0 - v - w
        inside = ((u >= 0.0) & (v >= 0.0) & (w >= 0.0)
                  & good_tri[None, :])
        q_plane = (a[None, :, :] + v[:, :, None] * ab[None, :, :]
                   + w[:, :, None] * ac[None, :, :])
        d2 = np.einsum("kti,kti->kt", p[:, None, :] - q_plane,
                       p[:, None, :] - q_plane)
        d2 = np.where(inside, d2, np.inf)

        def edge_candidate(from_pt, edge, edge2):
            ep = p[:, None, :] - from_pt[None, :, :]
            dot = np.einsum("kti,ti->kt", ep, edge)
            t = np.clip(dot / np.where(edge2 > 1e-24, edge2, 1.0)[None, :],
                        0.0, 1.0)
            q = from_pt[None, :, :] + t[:, :, None] * edge[None, :, :]
            diff = p[:, None, :] - q
            return np.einsum("kti,kti->kt", diff, diff)

        for from_pt, edge, edge2 in (
                (a, ab, ab2), (b, bc, bc2), (c, ca, ca2)):
            d2 = np.minimum(d2, edge_candidate(from_pt, edge, edge2))
        row_idx = np.argmin(d2, axis=1)
        row_val = d2[np.arange(k), row_idx]
        best_d2[start:start + k] = row_val
        best_idx[start:start + k] = row_idx
    if want_index:
        return np.sqrt(best_d2), best_idx
    return np.sqrt(best_d2)


def unique_vertices_and_inverse(tris, decimals=5):
    flat = tris.reshape(-1, 3)
    keys = np.round(flat, decimals)
    _, index, inverse = np.unique(
        keys, axis=0, return_index=True, return_inverse=True)
    return flat[index], inverse


def raycast(origins, directions, tris, chunk=16):
    """Moller-Trumbore nearest hit; returns t (inf for miss), face index."""
    origins = np.asarray(origins, dtype=np.float64)
    directions = np.asarray(directions, dtype=np.float64)
    a = tris[:, 0]
    e1 = tris[:, 1] - a
    e2 = tris[:, 2] - a
    best_t = np.full(len(origins), np.inf)
    best_face = np.full(len(origins), -1, dtype=np.int64)
    for start in range(0, len(origins), chunk):
        o = origins[start:start + chunk]
        d = directions[start:start + chunk]
        pvec = np.cross(d[:, None, :], e2[None, :, :])
        det = np.einsum("kti,ti->kt", pvec, e1)
        valid = np.abs(det) > 1e-12
        inv = np.where(valid, 1.0 / np.where(valid, det, 1.0), 0.0)
        tvec = o[:, None, :] - a[None, :, :]
        u = np.einsum("kti,kti->kt", tvec, pvec) * inv
        qvec = np.cross(tvec, e1[None, :, :])
        v = np.einsum("kti,ki->kt", qvec, d) * inv
        t = np.einsum("kti,ti->kt", qvec, e2) * inv
        hit = valid & (u >= 0.0) & (v >= 0.0) & (u + v <= 1.0) & (t > 1e-9)
        t = np.where(hit, t, np.inf)
        idx = np.argmin(t, axis=1)
        val = t[np.arange(len(o)), idx]
        best_t[start:start + len(o)] = val
        best_face[start:start + len(o)] = np.where(
            np.isfinite(val), idx, -1)
    return best_t, best_face


def edge_stats(tris, decimals=4):
    faces = np.round(tris, decimals)
    lookup = {}
    ids = []
    for face in faces:
        row = []
        for vertex in face:
            key = tuple(vertex.tolist())
            row.append(lookup.setdefault(key, len(lookup)))
        ids.append(row)
    edge_counts = {}
    for f in ids:
        for u, v in ((f[0], f[1]), (f[1], f[2]), (f[2], f[0])):
            edge = (u, v) if u < v else (v, u)
            edge_counts[edge] = edge_counts.get(edge, 0) + 1
    open_edges = sum(1 for count in edge_counts.values() if count == 1)
    nonmanifold = sum(1 for count in edge_counts.values() if count > 2)
    canonical = {}
    for face in faces:
        key = tuple(sorted(tuple(v.tolist()) for v in face))
        canonical[key] = canonical.get(key, 0) + 1
    duplicate_faces = sum(count - 1 for count in canonical.values() if count > 1)
    return {
        "welded_vertices": len(lookup),
        "edges": len(edge_counts),
        "open_boundary_edges": int(open_edges),
        "nonmanifold_edges": int(nonmanifold),
        "exact_duplicate_faces": int(duplicate_faces),
    }


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--candidate", default="assets/maps/rl/arena2_normalized.glb")
    parser.add_argument("--reference", default="assets/maps/rl/pitch.obj")
    parser.add_argument("--out-json", default=".dev/rl-physics-gate1/arena2-compare.json")
    parser.add_argument("--out-ply", default=".dev/rl-physics-gate1/arena2_error.ply")
    parser.add_argument("--out-png", default=".dev/rl-physics-gate1/arena2_error.png")
    args = parser.parse_args()
    candidate_path = Path(args.candidate)
    reference_path = Path(args.reference)
    cand_glb, _, _ = geo.load_glb_triangles(candidate_path, apply_transform=True)
    # normalized arena2 physical: x width, y length, z up. Convert to canonical
    # physical RL/pitch.obj axes: x length, y width, z up (swap x/y + winding).
    cand = np.stack([cand_glb[:, :, 1], cand_glb[:, :, 0],
                     cand_glb[:, :, 2]], axis=-1)
    cand = cand[:, [0, 2, 1], :]
    ref, _ = geo.load_obj_triangles(reference_path, units_per_meter=100.0)
    cand_min, cand_max = geo.bounds(cand)
    ref_min, ref_max = geo.bounds(ref)

    cand_normals, cand_area = face_normals(cand)
    ref_normals, ref_area = face_normals(ref)
    cand_verts, cand_inverse = unique_vertices_and_inverse(cand)
    ref_verts, _ = unique_vertices_and_inverse(ref)
    print(f"cand tris={len(cand)} verts={len(cand_verts)}; "
          f"ref tris={len(ref)} verts={len(ref_verts)}", flush=True)

    print("distance: candidate vertices -> reference surface", flush=True)
    cand_to_ref, cand_nearest = nearest_on_triangles(
        cand_verts, ref, want_index=True)
    print("distance: reference vertices -> candidate surface", flush=True)
    ref_to_cand, ref_nearest = nearest_on_triangles(
        ref_verts, cand, want_index=True)

    cand_centroids = cand.mean(axis=1)
    print("normals: candidate faces vs nearest reference face", flush=True)
    _, cand_face_nearest = nearest_on_triangles(
        cand_centroids, ref, want_index=True, chunk=64)
    dots = np.einsum("ij,ij->i", cand_normals, ref_normals[cand_face_nearest])
    angles = np.degrees(np.arccos(np.clip(dots, -1.0, 1.0)))

    def summary(values):
        v = np.asarray(values, dtype=np.float64)
        return {
            "count": int(len(v)),
            "min": float(v.min()) if len(v) else 0.0,
            "p50": float(np.percentile(v, 50)) if len(v) else 0.0,
            "p95": float(np.percentile(v, 95)) if len(v) else 0.0,
            "p99": float(np.percentile(v, 99)) if len(v) else 0.0,
            "max": float(v.max()) if len(v) else 0.0,
            "over_1mm": int((v > 0.001).sum()),
            "over_1cm": int((v > 0.01).sum()),
        }

    # Deterministic wheel-ray grid in canonical physical metres.
    origins, directions, labels = [], [], []
    for x in np.arange(-45.0, 45.01, 5.0):
        for y in np.arange(-38.0, 38.01, 4.0):
            origins.append([float(x), float(y), 2.0])
            directions.append([0.0, 0.0, -1.0])
            labels.append("floor")
    for x in np.arange(-45.0, 45.01, 5.0):
        for z in (1.0, 5.0, 12.0):
            for sign in (-1.0, 1.0):
                origins.append([float(x), 39.0 * sign, float(z)])
                directions.append([0.0, sign, 0.0])
                labels.append("side_wall")
    for x in np.arange(-45.0, 45.01, 5.0):
        for y in np.arange(-35.0, 35.01, 10.0):
            origins.append([float(x), float(y), 19.0])
            directions.append([0.0, 0.0, 1.0])
            labels.append("ceiling")
    for y in np.arange(-35.0, 35.01, 5.0):
        for z in (1.0, 4.0, 10.0):
            for sign in (-1.0, 1.0):
                origins.append([49.0 * sign, float(y), float(z)])
                directions.append([sign, 0.0, 0.0])
                labels.append("end_wall")
    origins = np.asarray(origins)
    directions = np.asarray(directions)
    cand_t, cand_face = raycast(origins, directions, cand)
    ref_t, ref_face = raycast(origins, directions, ref)
    both = np.isfinite(cand_t) & np.isfinite(ref_t)
    ray_diff = np.abs(cand_t[both] - ref_t[both])
    labels = np.asarray(labels)
    ray_by_label = {}
    for label in sorted(set(labels.tolist())):
        mask = labels == label
        matched = mask & both
        diffs = np.abs(cand_t[matched] - ref_t[matched])
        ray_by_label[label] = {
            "rays": int(mask.sum()),
            "both_hits": int(matched.sum()),
            "candidate_hits": int((mask & np.isfinite(cand_t)).sum()),
            "reference_hits": int((mask & np.isfinite(ref_t)).sum()),
            "missing_in_candidate": int((mask & np.isfinite(ref_t) & ~np.isfinite(cand_t)).sum()),
            "extra_in_candidate": int((mask & ~np.isfinite(ref_t) & np.isfinite(cand_t)).sum()),
            "max_diff_m": float(diffs.max()) if len(diffs) else 0.0,
        }
    print(f"raycasts={len(origins)} matched={int(both.sum())}", flush=True)

    # Colored visualization of candidate vertices.
    def color_for(error):
        return np.where(error < 0.001, 0,
                        np.where(error <= 0.01, 1, 2))
    vertex_error = cand_to_ref
    vertex_color = color_for(vertex_error)
    cand_flat = cand.reshape(-1, 3)
    # per-face max corner error using the welded-vertex inverse mapping
    face_errors = vertex_error[cand_inverse].reshape(len(cand), 3).max(axis=1)
    face_colors = color_for(face_errors)
    palette = np.array([[0, 220, 60], [245, 220, 0], [235, 30, 30]],
                       dtype=np.uint8)
    ply = Path(args.out_ply)
    ply.parent.mkdir(parents=True, exist_ok=True)
    with ply.open("w", encoding="ascii") as handle:
        handle.write("ply\nformat ascii 1.0\n")
        handle.write(f"element vertex {len(cand_flat)}\n")
        handle.write("property float x\nproperty float y\nproperty float z\n")
        handle.write("property uchar red\nproperty uchar green\nproperty uchar blue\n")
        handle.write(f"element face {len(cand)}\n")
        handle.write("property list uchar int vertex_indices\nend_header\n")
        for i, point in enumerate(cand_flat):
            rgb = palette[face_colors[i // 3]]
            handle.write(f"{point[0]:.6f} {point[1]:.6f} {point[2]:.6f} "
                         f"{rgb[0]} {rgb[1]} {rgb[2]}\n")
        for i in range(len(cand)):
            handle.write(f"3 {3 * i} {3 * i + 1} {3 * i + 2}\n")
    png = Path(args.out_png)
    png.parent.mkdir(parents=True, exist_ok=True)
    colors = palette[vertex_color] / 255.0
    fig, axes = plt.subplots(1, 3, figsize=(15, 5))
    axes[0].scatter(cand_verts[:, 0], cand_verts[:, 1], s=2,
                    c=palette[color_for(cand_to_ref)] / 255.0)
    axes[0].set_title("Top view (x length, y width)")
    axes[0].set_xlabel("x (m)")
    axes[0].set_ylabel("y (m)")
    axes[1].scatter(cand_verts[:, 0], cand_verts[:, 2], s=2,
                    c=palette[color_for(cand_to_ref)] / 255.0)
    axes[1].set_title("Side view (x length, z up)")
    axes[1].set_xlabel("x (m)")
    axes[1].set_ylabel("z (m)")
    axes[2].scatter(cand_verts[:, 1], cand_verts[:, 2], s=2,
                    c=palette[color_for(cand_to_ref)] / 255.0)
    axes[2].set_title("End view (y width, z up)")
    axes[2].set_xlabel("y (m)")
    axes[2].set_ylabel("z (m)")
    for axis in axes:
        axis.set_aspect("equal", adjustable="box")
        axis.grid(True, alpha=0.2)
    fig.suptitle("arena2 normalized vs pitch.obj vertex-to-surface error: "
                 "green <1 mm, yellow 1 mm-1 cm, red >1 cm")
    fig.tight_layout()
    fig.savefig(png, dpi=140)
    plt.close(fig)

    report = {
        "candidate": {
            "path": str(candidate_path),
            "sha256": hashlib.sha256(candidate_path.read_bytes()).hexdigest(),
            "triangles": int(len(cand)),
            "unique_vertices": int(len(cand_verts)),
            "bounds_min": cand_min.tolist(),
            "bounds_max": cand_max.tolist(),
            "size": (cand_max - cand_min).tolist(),
        },
        "reference": {
            "path": str(reference_path),
            "sha256": hashlib.sha256(reference_path.read_bytes()).hexdigest(),
            "triangles": int(len(ref)),
            "unique_vertices": int(len(ref_verts)),
            "bounds_min": ref_min.tolist(),
            "bounds_max": ref_max.tolist(),
            "size": (ref_max - ref_min).tolist(),
        },
        "bounds_difference": {
            "min": (cand_min - ref_min).tolist(),
            "max": (cand_max - ref_max).tolist(),
            "size": ((cand_max - cand_min) - (ref_max - ref_min)).tolist(),
        },
        "vertex_to_surface": {
            "candidate_to_reference": summary(cand_to_ref),
            "reference_to_candidate": summary(ref_to_cand),
        },
        "normals": {
            "matched_faces": int(len(dots)),
            "aligned_over_0deg": int((dots > 0).sum()),
            "flipped_over_90deg": int((dots < 0).sum()),
            "angle_deg": summary(angles),
        },
        "wheel_raycasts": {
            "rays": int(len(origins)),
            "candidate_hits": int(np.isfinite(cand_t).sum()),
            "reference_hits": int(np.isfinite(ref_t).sum()),
            "both_hits": int(both.sum()),
            "hit_t_difference_m": summary(ray_diff),
            "missing_in_candidate": int((np.isfinite(ref_t) & ~np.isfinite(cand_t)).sum()),
            "extra_in_candidate": int((~np.isfinite(ref_t) & np.isfinite(cand_t)).sum()),
            "by_label": ray_by_label,
        },
        "topology": {
            "candidate": edge_stats(cand),
            "reference": edge_stats(ref),
        },
        "visualization": {
            "ply": str(ply),
            "png": str(png),
            "thresholds_m": {"green": 0.001, "yellow": 0.01},
            "candidate_vertex_counts": {
                "green": int((vertex_error < 0.001).sum()),
                "yellow": int(((vertex_error >= 0.001) & (vertex_error <= 0.01)).sum()),
                "red": int((vertex_error > 0.01).sum()),
            },
            "candidate_face_counts": {
                "green": int((face_errors < 0.001).sum()),
                "yellow": int(((face_errors >= 0.001) & (face_errors <= 0.01)).sum()),
                "red": int((face_errors > 0.01).sum()),
            },
        },
    }
    out = Path(args.out_json)
    out.parent.mkdir(parents=True, exist_ok=True)
    out.write_text(json.dumps(report, indent=2) + "\n", encoding="utf-8")
    print(json.dumps({
        "bounds_difference": report["bounds_difference"],
        "candidate_to_reference": report["vertex_to_surface"]["candidate_to_reference"],
        "reference_to_candidate": report["vertex_to_surface"]["reference_to_candidate"],
        "normals": {k: report["normals"][k] for k in
                    ("aligned_over_0deg", "flipped_over_90deg")},
        "wheel_raycasts": {
            "rays": report["wheel_raycasts"]["rays"],
            "both_hits": report["wheel_raycasts"]["both_hits"],
            "missing_in_candidate": report["wheel_raycasts"]["missing_in_candidate"],
            "max_diff_m": report["wheel_raycasts"]["hit_t_difference_m"]["max"],
        },
        "topology": report["topology"],
        "visualization": report["visualization"]["candidate_vertex_counts"],
    }, indent=2))


if __name__ == "__main__":
    main()
