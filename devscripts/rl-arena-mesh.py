"""Extract node-transformed GLB collision triangles for the RL physics worker.

Output binary: little-endian uint32 triangle count, then 9 little-endian
float32 values per triangle (a.xyz, b.xyz, c.xyz).

Spaces:
  physical  - GLB/world physical metres, glTF axes (x width, y length, z up)
  rocketsim - RocketGPU/RocketSim Bullet space (X width, Y length, Z up).
              RocketGPU uses 50 UU per Bullet metre while RL physical metres
              are 100 UU, so physical metres are multiplied by 2 uniformly.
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


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--glb", default="assets/maps/rl/arena2_normalized.glb")
    parser.add_argument("--out", required=True)
    parser.add_argument("--space", choices=("physical", "rocketsim"),
                        default="rocketsim")
    parser.add_argument("--exclude-name-prefix", action="append", default=[])
    args = parser.parse_args()
    source = Path(args.glb)
    triangles, _, _ = geo.load_glb_triangles(
        source, apply_transform=True,
        exclude_name_prefixes=tuple(args.exclude_name_prefix))
    if args.space == "rocketsim":
        # RocketGPU/RocketSim truth coordinates are UU / 50: X is width,
        # Y is goal-to-goal length, Z is up. Physical metres are doubled
        # uniformly (50 UU per Bullet metre vs 100 UU per physical metre).
        converted = 2.0 * triangles
    else:
        converted = triangles
    converted = np.asarray(converted, dtype="<f4")
    out = Path(args.out)
    out.parent.mkdir(parents=True, exist_ok=True)
    out.write_bytes(
        struct.pack("<I", len(converted)) + converted.reshape(-1).tobytes())
    print(json.dumps({
        "source": str(source),
        "source_sha256": hashlib.sha256(source.read_bytes()).hexdigest(),
        "space": args.space,
        "triangles": int(len(converted)),
        "bounds_min": converted.reshape(-1, 3).min(0).tolist(),
        "bounds_max": converted.reshape(-1, 3).max(0).tolist(),
        "output": str(out),
        "output_sha256": hashlib.sha256(out.read_bytes()).hexdigest(),
    }, indent=2))


if __name__ == "__main__":
    main()
