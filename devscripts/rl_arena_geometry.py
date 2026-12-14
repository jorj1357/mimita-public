"""Shared read-only GLB/OBJ triangle helpers for RL arena validation."""
from __future__ import annotations

import json
from pathlib import Path
import struct

import numpy as np


def read_glb(path: Path):
    data = Path(path).read_bytes()
    magic, version, _length = struct.unpack("<4sII", data[:12])
    if magic != b"glTF" or version != 2:
        raise ValueError(f"not a glTF 2 GLB: {path}")
    offset = 12
    json_length, json_type = struct.unpack("<II", data[offset:offset + 8])
    if json_type != 0x4E4F534A:
        raise ValueError("first GLB chunk is not JSON")
    document = json.loads(data[offset + 8:offset + 8 + json_length])
    offset += 8 + json_length
    bin_length, bin_type = struct.unpack("<II", data[offset:offset + 8])
    if bin_type != 0x004E4942:
        raise ValueError("second GLB chunk is not BIN")
    binary = data[offset + 8:offset + 8 + bin_length]
    return document, binary


def write_glb(path: Path, document: dict, binary: bytes) -> None:
    payload = json.dumps(document, separators=(",", ":")).encode("utf-8")
    payload += b" " * ((4 - len(payload) % 4) % 4)
    bin_chunk = binary + b"\x00" * ((4 - len(binary) % 4) % 4)
    total = 12 + 8 + len(payload) + 8 + len(bin_chunk)
    out = bytearray()
    out += b"glTF" + struct.pack("<II", 2, total)
    out += struct.pack("<I", len(payload)) + b"JSON" + payload
    out += struct.pack("<I", len(bin_chunk)) + b"BIN\x00" + bin_chunk
    Path(path).write_bytes(bytes(out))


def quat_matrix(q):
    x, y, z, w = q
    return np.array([
        [1 - 2 * (y * y + z * z), 2 * (x * y - z * w), 2 * (x * z + y * w)],
        [2 * (x * y + z * w), 1 - 2 * (x * x + z * z), 2 * (y * z - x * w)],
        [2 * (x * z - y * w), 2 * (y * z + x * w), 1 - 2 * (x * x + y * y)],
    ], dtype=np.float64)


def node_local_matrix(node: dict) -> np.ndarray:
    matrix = np.eye(4, dtype=np.float64)
    if "matrix" in node and len(node["matrix"]) == 16:
        return np.array(node["matrix"], dtype=np.float64).reshape(4, 4).T
    if "translation" in node:
        matrix[:3, 3] = node["translation"]
    if "rotation" in node:
        matrix[:3, :3] = quat_matrix(node["rotation"])
    if "scale" in node:
        matrix[:3, :3] = matrix[:3, :3] @ np.diag(node["scale"])
    return matrix


def world_matrices(document: dict) -> dict[int, np.ndarray]:
    nodes = document.get("nodes", [])
    scene_index = document.get("scene", 0)
    scenes = document.get("scenes", [])
    roots = (scenes[scene_index].get("nodes", [])
             if scenes else list(range(len(nodes))))
    result = {}
    stack = [(int(root), np.eye(4)) for root in roots]
    while stack:
        index, parent = stack.pop()
        if index in result:
            continue
        local = node_local_matrix(nodes[index])
        world = parent @ local
        result[index] = world
        for child in nodes[index].get("children", []):
            stack.append((int(child), world))
    return result


def accessor(document: dict, binary: bytes, index: int) -> np.ndarray:
    item = document["accessors"][index]
    view = document["bufferViews"][item["bufferView"]]
    start = view.get("byteOffset", 0) + item.get("byteOffset", 0)
    components = {"SCALAR": 1, "VEC2": 2, "VEC3": 3, "VEC4": 4}[item["type"]]
    dtype = {5126: "<f4", 5125: "<u4", 5123: "<u2", 5121: "u1"}[item["componentType"]]
    count = item["count"]
    return np.frombuffer(binary, dtype=dtype, count=count * components,
                         offset=start).reshape(count, components)


def load_glb_triangles(path: Path, apply_transform: bool = True,
                       exclude_name_prefixes=()):
    document, binary = read_glb(Path(path))
    matrices = world_matrices(document) if apply_transform else {}
    parts = []
    nodes_info = []
    prefixes = tuple(exclude_name_prefixes)
    for node_index, node in enumerate(document.get("nodes", [])):
        if "mesh" not in node:
            continue
        name = node.get("name", "")
        if prefixes and name.startswith(prefixes):
            continue
        matrix = matrices.get(node_index, np.eye(4))
        mesh = document["meshes"][node["mesh"]]
        node_tris = []
        for primitive in mesh.get("primitives", []):
            positions = accessor(
                document, binary, primitive["attributes"]["POSITION"]
            ).astype(np.float64)
            indices = (accessor(document, binary, primitive["indices"]).reshape(-1)
                       if "indices" in primitive
                       else np.arange(len(positions)))
            triangles = positions[indices].reshape(-1, 3, 3)
            if apply_transform:
                flat = triangles.reshape(-1, 3)
                homogeneous = np.concatenate(
                    [flat, np.ones((len(flat), 1))], axis=1)
                transformed = (homogeneous @ matrix.T)[:, :3]
                triangles = transformed.reshape(-1, 3, 3)
            node_tris.append(triangles)
        if node_tris:
            merged = np.concatenate(node_tris)
            parts.append(merged)
            nodes_info.append({
                "node": node_index,
                "name": node.get("name", ""),
                "triangles": int(len(merged)),
                "bounds_min": merged.reshape(-1, 3).min(0).tolist(),
                "bounds_max": merged.reshape(-1, 3).max(0).tolist(),
            })
    triangles = np.concatenate(parts) if parts else np.zeros((0, 3, 3))
    return triangles, nodes_info, document


def load_obj_triangles(path: Path, units_per_meter: float = 100.0):
    vertices = []
    triangles = []
    for line in Path(path).read_text(encoding="utf-8", errors="replace").splitlines():
        if line.startswith("v "):
            parts = line.split()
            vertices.append([float(parts[1]), float(parts[2]), float(parts[3])])
        elif line.startswith("f "):
            parts = line.split()[1:]
            indices = [int(p.split("/")[0]) - 1 for p in parts]
            for i in range(1, len(indices) - 1):
                triangles.append([indices[0], indices[i], indices[i + 1]])
    verts = np.asarray(vertices, dtype=np.float64) / float(units_per_meter)
    tris = np.asarray(triangles, dtype=np.int64)
    return verts[tris], verts


def bounds(triangles: np.ndarray):
    flat = triangles.reshape(-1, 3)
    return flat.min(0), flat.max(0)
