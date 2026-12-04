#!/usr/bin/env python3
"""Bake a visible stadium material into assets/maps/rl_arena.glb.

The raw RocketSim export (assets/maps/rl/arena.glb) is glTF Y-up with no
materials, normals, or UVs. The map asset assets/maps/rl_arena.glb already
carries the per-node Z-up rotation (quaternion [0.5, 0.5, 0.5, 0.5]); this
script only adds one light stadium material to every primitive so the shell is
not textured with the near-black `wallv2` fallback.

Do not replace assets/maps/rl_arena.glb with assets/maps/rl/arena.glb: the
node rotation lives in the map asset and the loader does not convert glTF
Y-up to MiMITA Z-up.

Usage:
    python devscripts/rl-arena-material.py
    python devscripts/rl-arena-material.py --check
"""

from __future__ import annotations

import json
import math
import struct
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
GLB_PATH = ROOT / "assets" / "maps" / "rl_arena.glb"

MATERIAL_NAME = "stadium_wall"
BASE_COLOR = [0.70, 0.74, 0.80, 1.0]
NODE_ROTATION = [0.5, 0.5, 0.5, 0.5]
EXPECTED_NODES = 16
# The stadium shell alone; the map's authored floor/ceiling blocks extend this
# to x +-61, y +-42, z -1..21.75.
EXPECTED_BOUNDS = ((-60.0, -41.073, -0.133), (60.0, 41.073, 20.755))
BOUNDS_TOLERANCE_M = 0.1

GLB_MAGIC = 0x46546C67
CHUNK_JSON = 0x4E4F534A
CHUNK_BIN = 0x004E4942


def read_glb(path: Path) -> tuple[dict, bytes]:
    data = path.read_bytes()
    magic, version, length = struct.unpack_from("<III", data, 0)
    if magic != GLB_MAGIC:
        raise SystemExit(f"{path} is not a GLB (magic={magic:#x})")
    if version != 2:
        raise SystemExit(f"{path} is glTF version {version}, expected 2")
    if length != len(data):
        raise SystemExit(f"{path} header length {length} != file length {len(data)}")
    offset = 12
    json_chunk = None
    bin_chunk = b""
    while offset < length:
        chunk_length, chunk_type = struct.unpack_from("<II", data, offset)
        offset += 8
        chunk = data[offset:offset + chunk_length]
        offset += chunk_length
        if chunk_type == CHUNK_JSON:
            json_chunk = chunk
        elif chunk_type == CHUNK_BIN:
            bin_chunk = chunk
    if json_chunk is None:
        raise SystemExit(f"{path} has no JSON chunk")
    return json.loads(json_chunk.decode("utf-8")), bin_chunk


def write_glb(path: Path, document: dict, bin_chunk: bytes) -> None:
    json_bytes = json.dumps(document, separators=(",", ":")).encode("utf-8")
    json_bytes += b" " * ((4 - len(json_bytes) % 4) % 4)
    bin_bytes = bin_chunk + b"\x00" * ((4 - len(bin_chunk) % 4) % 4)
    total = 12 + 8 + len(json_bytes) + 8 + len(bin_bytes)
    with path.open("wb") as handle:
        handle.write(struct.pack("<III", GLB_MAGIC, 2, total))
        handle.write(struct.pack("<II", len(json_bytes), CHUNK_JSON))
        handle.write(json_bytes)
        handle.write(struct.pack("<II", len(bin_bytes), CHUNK_BIN))
        handle.write(bin_bytes)


def accessor_vectors(document: dict, bin_chunk: bytes, accessor_index: int) -> list[tuple]:
    accessor = document["accessors"][accessor_index]
    view = document["bufferViews"][accessor["bufferView"]]
    components = {"SCALAR": 1, "VEC2": 2, "VEC3": 3, "VEC4": 4}[accessor["type"]]
    formats = {
        5120: ("b", 1),
        5121: ("B", 1),
        5122: ("h", 2),
        5123: ("H", 2),
        5125: ("I", 4),
        5126: ("f", 4),
    }
    fmt, size = formats[accessor["componentType"]]
    start = view.get("byteOffset", 0) + accessor.get("byteOffset", 0)
    stride = view.get("byteStride") or size * components
    struct_fmt = "<" + fmt * components
    return [
        struct.unpack_from(struct_fmt, bin_chunk, start + i * stride)
        for i in range(accessor["count"])
    ]


def rotate_quaternion(vector: tuple, quaternion: list[float]) -> tuple:
    qx, qy, qz, qw = quaternion
    vx, vy, vz = vector
    tx = 2.0 * (qy * vz - qz * vy)
    ty = 2.0 * (qz * vx - qx * vz)
    tz = 2.0 * (qx * vy - qy * vx)
    return (
        vx + qw * tx + (qy * tz - qz * ty),
        vy + qw * ty + (qz * tx - qx * tz),
        vz + qw * tz + (qx * ty - qy * tx),
    )


def transformed_bounds(document: dict, bin_chunk: bytes) -> tuple[tuple, tuple]:
    minimum = [math.inf, math.inf, math.inf]
    maximum = [-math.inf, -math.inf, -math.inf]
    for node in document.get("nodes", []):
        mesh_index = node.get("mesh", -1)
        if mesh_index < 0:
            continue
        rotation = node.get("rotation", [0.0, 0.0, 0.0, 1.0])
        for primitive in document["meshes"][mesh_index].get("primitives", []):
            position_index = primitive.get("attributes", {}).get("POSITION")
            if position_index is None:
                continue
            for position in accessor_vectors(document, bin_chunk, position_index):
                rotated = rotate_quaternion(position, rotation)
                for axis in range(3):
                    minimum[axis] = min(minimum[axis], rotated[axis])
                    maximum[axis] = max(maximum[axis], rotated[axis])
    return tuple(minimum), tuple(maximum)


def ensure_material(document: dict) -> int:
    materials = document.setdefault("materials", [])
    material = {
        "name": MATERIAL_NAME,
        "doubleSided": True,
        "pbrMetallicRoughness": {
            "baseColorFactor": BASE_COLOR,
            "metallicFactor": 0.0,
            "roughnessFactor": 0.85,
        },
    }
    index = next(
        (i for i, existing in enumerate(materials)
         if existing.get("name") == MATERIAL_NAME),
        None,
    )
    if index is None:
        materials.append(material)
        index = len(materials) - 1
    else:
        materials[index] = material
    for mesh in document.get("meshes", []):
        for primitive in mesh.get("primitives", []):
            primitive["material"] = index
    return index


def validate(document: dict, bin_chunk: bytes) -> list[str]:
    problems: list[str] = []
    nodes = document.get("nodes", [])
    if len(nodes) != EXPECTED_NODES:
        problems.append(f"expected {EXPECTED_NODES} nodes, found {len(nodes)}")
    for node_index, node in enumerate(nodes):
        rotation = node.get("rotation")
        if rotation is None:
            problems.append(f"node {node_index} has no rotation")
            continue
        if max(abs(a - b) for a, b in zip(rotation, NODE_ROTATION)) > 1e-4:
            problems.append(f"node {node_index} rotation {rotation} != {NODE_ROTATION}")
    material_index = next(
        (i for i, material in enumerate(document.get("materials", []))
         if material.get("name") == MATERIAL_NAME),
        None,
    )
    if material_index is None:
        problems.append(f"material {MATERIAL_NAME!r} missing")
    for mesh_index, mesh in enumerate(document.get("meshes", [])):
        for primitive_index, primitive in enumerate(mesh.get("primitives", [])):
            if primitive.get("material") != material_index:
                problems.append(
                    f"mesh {mesh_index} primitive {primitive_index} material "
                    f"{primitive.get('material')} != {material_index}"
                )
    minimum, maximum = transformed_bounds(document, bin_chunk)
    for axis, (got_min, expected_min, got_max, expected_max) in enumerate(zip(
        minimum, EXPECTED_BOUNDS[0], maximum, EXPECTED_BOUNDS[1]
    )):
        if abs(got_min - expected_min) > BOUNDS_TOLERANCE_M:
            problems.append(
                f"axis {axis} min {got_min:.3f} != {expected_min:.3f}"
            )
        if abs(got_max - expected_max) > BOUNDS_TOLERANCE_M:
            problems.append(
                f"axis {axis} max {got_max:.3f} != {expected_max:.3f}"
            )
    return problems


def main(argv: list[str]) -> int:
    check_only = "--check" in argv
    document, bin_chunk = read_glb(GLB_PATH)
    if not check_only:
        material_index = ensure_material(document)
        write_glb(GLB_PATH, document, bin_chunk)
        document, bin_chunk = read_glb(GLB_PATH)
        print(f"baked material {MATERIAL_NAME!r} at index {material_index} into {GLB_PATH}")

    problems = validate(document, bin_chunk)
    minimum, maximum = transformed_bounds(document, bin_chunk)
    print(f"nodes={len(document.get('nodes', []))} "
          f"meshes={len(document.get('meshes', []))} "
          f"materials={len(document.get('materials', []))}")
    print(f"bounds_min=({minimum[0]:.3f}, {minimum[1]:.3f}, {minimum[2]:.3f})")
    print(f"bounds_max=({maximum[0]:.3f}, {maximum[1]:.3f}, {maximum[2]:.3f})")
    if problems:
        for problem in problems:
            print(f"FAIL: {problem}")
        return 1
    print("OK: arena asset is Z-up and material-baked")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
