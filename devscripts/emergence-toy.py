"""Graph-only nodes-and-connections experiment toy.

The simulated world is an undirected adjacency graph. Node IDs are opaque
references; presentation layouts never enter graph state. Event causality is
recorded with explicit ``caused_by`` references, not timestamps or line order.
"""

from __future__ import annotations

import argparse
import hashlib
import itertools
import json
import math
import random
import statistics
import re
import sys
import threading
import time
from collections import deque
from dataclasses import dataclass, field
from datetime import datetime, timezone
from pathlib import Path
from queue import Empty, Queue
from typing import Any


ROOT = Path(__file__).resolve().parents[1]
LAB_ROOT = ROOT / ".dev" / "emergence-toy"
PRESET_DIR = LAB_ROOT / "presets"
RUN_DIR = LAB_ROOT / "runs"
DEFAULT_GRAPH = """0: 1, 2
1: 0, 3
2: 0, 3
3: 1, 2, 4
4: 3"""
DEFAULT_RULES = [
    {"id": "close-open-path", "pattern": "open_path", "action": "connect_ends"},
    {"id": "extend-edge", "pattern": "edge", "action": "extend_second"},
]


def utc_stamp() -> str:
    return datetime.now(timezone.utc).isoformat(timespec="microseconds").replace("+00:00", "Z")


def file_stamp() -> str:
    # Windows filenames cannot contain colons; the rest remains ISO-8601-like UTC.
    return utc_stamp().replace(":", "-")


def parse_graph(source: str) -> dict[str, set[str]]:
    """Parse adjacency-list text into the only modeled node fact: adjacency."""
    graph: dict[str, set[str]] = {}
    for line_no, raw in enumerate(source.splitlines(), 1):
        line = raw.strip()
        if not line or line.startswith("#"):
            continue
        if ":" not in line:
            raise ValueError(f"Line {line_no}: expected 'node: neighbor, neighbor'")
        node, neighbors_text = line.split(":", 1)
        node = node.strip()
        if not node:
            raise ValueError(f"Line {line_no}: node reference is empty")
        graph.setdefault(node, set())
        for neighbor in re.split(r"[\s,]+", neighbors_text.strip()):
            if not neighbor:
                continue
            if neighbor == node:
                raise ValueError(f"Line {line_no}: self-connections are not supported")
            graph.setdefault(neighbor, set())
            graph[node].add(neighbor)
            graph[neighbor].add(node)
    if not graph:
        raise ValueError("Graph is empty; add at least one node")
    return graph


def graph_text(graph: dict[str, set[str]]) -> str:
    return "\n".join(f"{node}: {', '.join(sorted(graph[node]))}" for node in sorted(graph))


def graph_hash(graph: dict[str, set[str]]) -> str:
    canonical = {node: sorted(graph[node]) for node in sorted(graph)}
    return hashlib.sha256(json.dumps(canonical, separators=(",", ":")).encode()).hexdigest()


def strip_jsonc_comments(source: str) -> str:
    """Remove JSONC comments without treating comment markers inside strings as comments."""
    output = []
    index = 0
    in_string = False
    escaped = False
    while index < len(source):
        char = source[index]
        next_char = source[index + 1] if index + 1 < len(source) else ""
        if in_string:
            output.append(char)
            if escaped:
                escaped = False
            elif char == "\\":
                escaped = True
            elif char == '"':
                in_string = False
            index += 1
            continue
        if char == '"':
            in_string = True
            output.append(char)
            index += 1
            continue
        if char == "/" and next_char == "/":
            while index < len(source) and source[index] not in "\r\n":
                output.append(" ")
                index += 1
            continue
        if char == "/" and next_char == "*":
            output.extend("  ")
            index += 2
            while index < len(source) and source[index:index + 2] != "*/":
                output.append("\n" if source[index] == "\n" else " ")
                index += 1
            if index >= len(source):
                raise ValueError("JSONC block comment is not closed")
            output.extend("  ")
            index += 2
            continue
        output.append(char)
        index += 1
    if in_string:
        raise ValueError("JSON string is not closed")
    return "".join(output)


def load_jsonc(source: str) -> Any:
    try:
        return json.loads(strip_jsonc_comments(source))
    except json.JSONDecodeError as exc:
        raise ValueError(f"Invalid JSON/JSONC at line {exc.lineno}, column {exc.colno}: {exc.msg}") from exc


RULE_CATALOG_VERSION = "local-rule-catalog-v1"
GENESIS_RULE = {"id": "genesis-one-node", "pattern": "empty", "action": "create_seed"}
RULE_CATALOG = [
    {"id": "grow-leaf", "pattern": "node", "action": "add_leaf"},
    {"id": "grow-low-degree", "pattern": "node", "condition": {"degree_lt": 2}, "action": "add_leaf"},
    {"id": "grow-nonprime-degree", "pattern": "node", "condition": {"degree_is": "nonprime"}, "action": "add_leaf"},
    {"id": "close-open-path", "pattern": "open_path", "action": "connect_ends"},
    {"id": "add-shared-leaf", "pattern": "open_path", "action": "add_shared_leaf"},
    {"id": "close-four-path", "pattern": "path3", "action": "connect_ends"},
    {"id": "expand-triangle", "pattern": "triangle", "action": "add_leaf"},
    {"id": "split-edge", "pattern": "edge", "action": "split_edge"},
    {"id": "remove-random-edge", "pattern": "edge", "action": "remove_edge"},
    {"id": "remove-leaf-edge", "pattern": "leaf_edge", "action": "remove_edge"},
    {"id": "remove-oldest-incident", "pattern": "node", "action": "remove_incident_oldest"},
    {"id": "remove-newest-incident", "pattern": "node", "action": "remove_incident_newest"},
    {"id": "trim-prime-degree", "pattern": "node", "condition": {"degree_is": "prime"}, "action": "remove_incident_random"},
    {"id": "cap-degree", "pattern": "node", "condition": {"degree_gt": 3}, "action": "remove_incident_random"},
    {"id": "rewire-local", "pattern": "edge", "params": {"radius": 2}, "action": "rewire_local"},
    {"id": "link-local-low-degree", "pattern": "node", "params": {"radius": 3}, "action": "connect_local_low_degree"},
]
RULES_BY_ID = {rule["id"]: rule for rule in RULE_CATALOG}


def parse_rules(source: str) -> list[dict[str, Any]]:
    try:
        rules = load_jsonc(source)
    except ValueError as exc:
        raise ValueError(f"Rules need to be a JSON/JSONC list or an object with a rules list: {exc}") from exc
    if isinstance(rules, dict):
        rules = rules.get("rules")
    if not isinstance(rules, list) or not rules:
        raise ValueError("Rules must be a non-empty list")
    allowed = {
        "empty": {"create_seed"},
        "node": {"add_leaf", "remove_incident_random", "remove_incident_oldest",
                 "remove_incident_newest", "connect_local_low_degree"},
        "edge": {"extend_second", "remove_edge", "split_edge", "rewire_local"},
        "leaf_edge": {"remove_edge"},
        "open_path": {"connect_ends", "add_shared_leaf"},
        "path3": {"connect_ends"},
        "triangle": {"add_leaf"},
    }
    result = []
    seen_ids = set()
    for index, original in enumerate(rules):
        if not isinstance(original, dict):
            raise ValueError(f"Rule {index + 1} must be an object")
        rule = dict(original)
        if "when" in rule:
            when = rule.pop("when")
            if not isinstance(when, dict):
                raise ValueError(f"Rule {index + 1}: when must be an object")
            rule.setdefault("pattern", when.get("match", ""))
            where = dict(when.get("where", {}))
            if "degree_is_prime" in where:
                where["degree_is"] = "prime" if where.pop("degree_is_prime") else "nonprime"
            rule.setdefault("condition", where)
        if "do" in rule:
            action_spec = rule.pop("do")
            if not isinstance(action_spec, dict):
                raise ValueError(f"Rule {index + 1}: do must be an object")
            action = action_spec.get("action", "")
            if action == "add_node_connected_to":
                rule["action"] = "add_leaf"
            elif action == "remove_connection":
                choose = action_spec.get("connection", {}).get("choose", "seeded_random")
                rule["action"] = {"oldest_by_runner_event_order": "remove_incident_oldest",
                                  "newest_by_runner_event_order": "remove_incident_newest"}.get(choose, "remove_incident_random")
            elif action == "add_connection":
                target = action_spec.get("to", {})
                if target.get("scope", "within_hops") != "within_hops":
                    raise ValueError("Global target selection is not part of the bounded local rule language")
                if target.get("eligible", "not_self_or_existing_neighbor") != "not_self_or_existing_neighbor":
                    raise ValueError("Unsupported connection target eligibility rule")
                rule["action"] = "connect_local_low_degree"
                rule["params"] = {"radius": int(target.get("hops", 2)),
                                   "target_choice": target.get("choose", "least_degree")}
            else:
                rule["action"] = action
        rule_id = str(rule.get("id", f"rule-{index + 1}")).strip()
        pattern = str(rule.get("pattern", ""))
        action = str(rule.get("action", ""))
        condition = rule.get("condition", {})
        params = rule.get("params", {})
        if not rule_id or rule_id in seen_ids:
            raise ValueError(f"Rule {index + 1}: id must be non-empty and unique")
        if pattern not in allowed or action not in allowed[pattern]:
            choices = "; ".join(f"{p}: {', '.join(sorted(a))}" for p, a in allowed.items())
            raise ValueError(f"Rule {rule_id}: unsupported pattern/action. Available: {choices}")
        if not isinstance(condition, dict) or set(condition) - {"degree_is", "degree_lt", "degree_gt", "degree_eq"}:
            raise ValueError(f"Rule {rule_id}: unsupported condition")
        if condition.get("degree_is") not in (None, "prime", "nonprime", "even", "odd"):
            raise ValueError(f"Rule {rule_id}: degree_is must be prime, nonprime, even, or odd")
        if any(not isinstance(value, int) or value < 0
               for key, value in condition.items() if key.startswith("degree_" ) and key != "degree_is"):
            raise ValueError(f"Rule {rule_id}: degree conditions must be non-negative integers")
        if not isinstance(params, dict) or set(params) - {"radius", "target_choice"}:
            raise ValueError(f"Rule {rule_id}: unsupported parameter")
        radius = int(params.get("radius", 2))
        if not 1 <= radius <= 6:
            raise ValueError(f"Rule {rule_id}: radius must be between 1 and 6")
        if params.get("target_choice", "least_degree") not in ("least_degree", "seeded_random"):
            raise ValueError(f"Rule {rule_id}: unsupported target choice")
        result.append({"id": rule_id, "pattern": pattern, "action": action,
                       "condition": condition, "params": {**params, "radius": radius}})
        seen_ids.add(rule_id)
    return result

def list_edges(graph: dict[str, set[str]]) -> list[tuple[str, str]]:
    return [(a, b) for a in sorted(graph) for b in sorted(graph[a]) if a < b]


def matches_for(graph: dict[str, set[str]], pattern: str) -> list[tuple[str, ...]]:
    if pattern == "empty":
        return [()] if not graph else []
    if pattern == "node":
        return [(node,) for node in sorted(graph)]
    if pattern == "edge":
        return list_edges(graph)
    if pattern == "leaf_edge":
        return [(a, b) for a, b in list_edges(graph)
                if len(graph[a]) == 1 or len(graph[b]) == 1]
    if pattern == "triangle":
        triangles = []
        for a, b, c in itertools.combinations(sorted(graph), 3):
            if b in graph[a] and c in graph[a] and c in graph[b]:
                triangles.append((a, b, c))
        return triangles
    if pattern == "open_path":
        matches = set()
        for middle in sorted(graph):
            for a, c in itertools.combinations(sorted(graph[middle]), 2):
                if c not in graph[a]:
                    matches.add((a, middle, c))
        return sorted(matches)
    if pattern == "path3":
        matches = set()
        for a, b in list_edges(graph):
            for c in graph[b] - {a}:
                for d in graph[c] - {a, b}:
                    if d not in graph[a]:
                        path = (a, b, c, d)
                        reverse = tuple(reversed(path))
                        matches.add(min(path, reverse))
        return sorted(matches)
    return []


def degree_is_prime(degree: int) -> bool:
    if degree < 2:
        return False
    divisor = 2
    while divisor * divisor <= degree:
        if degree % divisor == 0:
            return False
        divisor += 1
    return True


def rule_matches_condition(graph: dict[str, set[str]], rule: dict[str, Any],
                           match: tuple[str, ...]) -> bool:
    condition = rule.get("condition", {})
    if not condition:
        return True
    if not match:
        return False
    degree = len(graph[match[0]])
    degree_is = condition.get("degree_is")
    if degree_is == "prime" and not degree_is_prime(degree):
        return False
    if degree_is == "nonprime" and degree_is_prime(degree):
        return False
    if degree_is == "even" and degree % 2 != 0:
        return False
    if degree_is == "odd" and degree % 2 != 1:
        return False
    if "degree_lt" in condition and not degree < condition["degree_lt"]:
        return False
    if "degree_gt" in condition and not degree > condition["degree_gt"]:
        return False
    if "degree_eq" in condition and not degree == condition["degree_eq"]:
        return False
    return True


def local_non_neighbors(graph: dict[str, set[str]], anchor: str, radius: int) -> list[str]:
    distances = {anchor: 0}
    frontier = deque([anchor])
    while frontier:
        node = frontier.popleft()
        if distances[node] >= radius:
            continue
        for neighbor in graph[node]:
            if neighbor not in distances:
                distances[neighbor] = distances[node] + 1
                frontier.append(neighbor)
    return sorted(node for node, distance in distances.items()
                  if distance > 0 and distance <= radius and node not in graph[anchor])

def pattern_counts(graph: dict[str, set[str]]) -> dict[str, int]:
    edges = len(list_edges(graph))
    triangle_triplets = sum(
        len(graph[a] & graph[b])
        for a, b in list_edges(graph)
    )
    triangles = triangle_triplets // 3
    open_paths = sum(len(neighbors) * (len(neighbors) - 1) // 2
                     for neighbors in graph.values()) - 3 * triangles
    return {"edge": edges, "open_path": open_paths, "triangle": triangles,
            "node_count": len(graph)}


def graph_components(graph: dict[str, set[str]]) -> int:
    unseen = set(graph)
    count = 0
    while unseen:
        count += 1
        stack = [unseen.pop()]
        while stack:
            node = stack.pop()
            for neighbor in graph[node] & unseen:
                unseen.remove(neighbor)
                stack.append(neighbor)
    return count


def make_lattice_control(dimension: int, side: int, seed: int) -> dict[str, set[str]]:
    """Build a known periodic grid, then expose only its shuffled adjacency graph."""
    if dimension not in (2, 3) or side < 9:
        raise ValueError("Geometry controls need dimension 2 or 3 and side length >= 9")
    coordinates = list(itertools.product(range(side), repeat=dimension))
    rng = random.Random(seed)
    opaque_ids = [f"v{index:05d}" for index in range(len(coordinates))]
    rng.shuffle(opaque_ids)
    node_for = dict(zip(coordinates, opaque_ids))
    graph = {node: set() for node in opaque_ids}
    for coordinate in coordinates:
        node = node_for[coordinate]
        for axis in range(dimension):
            neighbor_coordinate = list(coordinate)
            neighbor_coordinate[axis] = (neighbor_coordinate[axis] + 1) % side
            neighbor = node_for[tuple(neighbor_coordinate)]
            graph[node].add(neighbor)
            graph[neighbor].add(node)
    return graph


def estimate_ball_growth_dimension(graph: dict[str, set[str]], seed: int,
                                   sample_count: int = 8,
                                   min_radius: int = 2,
                                   max_radius: int = 6) -> dict[str, Any]:
    """Estimate ball-growth slope using adjacency only; no fixture coordinates enter."""
    nodes = sorted(graph)
    if not nodes or max_radius <= min_radius:
        raise ValueError("Graph and a non-empty scale window are required")
    rng = random.Random(seed)
    origins = rng.sample(nodes, min(sample_count, len(nodes)))
    radii = list(range(min_radius, max_radius + 1))
    slopes = []
    volume_samples = {radius: [] for radius in radii}
    log_radii = [math.log(radius) for radius in radii]
    mean_x = sum(log_radii) / len(log_radii)
    denominator = sum((value - mean_x) ** 2 for value in log_radii)

    for origin in origins:
        distances = {origin: 0}
        frontier = deque([origin])
        while frontier:
            node = frontier.popleft()
            next_distance = distances[node] + 1
            if next_distance > max_radius:
                continue
            for neighbor in graph[node]:
                if neighbor not in distances:
                    distances[neighbor] = next_distance
                    frontier.append(neighbor)
        volumes = [sum(distance <= radius for distance in distances.values())
                   for radius in radii]
        for radius, volume in zip(radii, volumes):
            volume_samples[radius].append(volume)
        log_volumes = [math.log(volume) for volume in volumes]
        mean_y = sum(log_volumes) / len(log_volumes)
        slope = sum((x - mean_x) * (y - mean_y)
                    for x, y in zip(log_radii, log_volumes)) / denominator
        slopes.append(slope)

    return {
        "estimated_dimension": sum(slopes) / len(slopes),
        "sample_stddev": (sum((value - sum(slopes) / len(slopes)) ** 2
                               for value in slopes) / len(slopes)) ** 0.5,
        "radii": radii,
        "mean_ball_sizes": {
            str(radius): sum(values) / len(values)
            for radius, values in volume_samples.items()
        },
        "sample_count": len(origins),
    }


def run_geometry_calibration(output_root: Path = RUN_DIR, side: int = 20,
                             seeds: tuple[int, ...] = (0, 1, 2, 3, 4),
                             sample_count: int = 8) -> dict[str, Any]:
    """Calibrate the graph-only ball-growth estimator on hidden 2D/3D controls."""
    experiment_id = "geometry-calibration-" + file_stamp()
    experiment_dir = output_root / experiment_id
    experiment_dir.mkdir(parents=True, exist_ok=True)
    journal_path = experiment_dir / "events.jsonl"
    records = []
    event_index = 0

    def record(event: str, fields: dict[str, Any]) -> dict[str, Any]:
        nonlocal event_index
        event_index += 1
        item = {"schema_version": 1, "experiment_id": experiment_id,
                "run_id": experiment_id, "event_id": f"{experiment_id}-e{event_index:04d}",
                "event": event, "caused_by": [], "rule_id": "",
                "matched_pattern": "", "graph_delta": {}, "fields": fields}
        with journal_path.open("a", encoding="utf-8") as handle:
            handle.write(json.dumps(item, separators=(",", ":"), ensure_ascii=False) + "\n")
        records.append(item)
        return item

    record("experiment.started", {
        "experiment_kind": "hidden_geometry_control_calibration",
        "controls": [2, 3], "side_length": side, "seeds": list(seeds),
        "sample_origins_per_seed": sample_count,
        "estimator_input": "adjacency_only", "coordinates_saved": False,
        "method_version": "ball-growth-slope-v1",
    })
    controls = []
    for dimension in (2, 3):
        for seed in seeds:
            graph = make_lattice_control(dimension, side, seed + dimension * 1000)
            measured = estimate_ball_growth_dimension(
                graph, seed + dimension * 10000, sample_count,
                min_radius=2, max_radius=side // 3)
            item = {
                "control_dimension": dimension,
                "seed": seed,
                "graph_hash": graph_hash(graph),
                "node_count": len(graph),
                "connection_count": len(list_edges(graph)),
                **measured,
            }
            controls.append(item)
            record("geometry.control.completed", {
                **item, "opaque_id_seed": seed + dimension * 1000,
                "estimator": "mean log-ball-volume slope",
                "scale_window": [2, side // 3],
            })

    by_dimension = {
        dimension: [row["estimated_dimension"] for row in controls
                    if row["control_dimension"] == dimension]
        for dimension in (2, 3)
    }
    means = {str(dimension): sum(values) / len(values)
             for dimension, values in by_dimension.items()}
    spreads = {
        str(dimension): (sum((value - sum(values) / len(values)) ** 2
                             for value in values) / len(values)) ** 0.5
        for dimension, values in by_dimension.items()
    }
    errors = {str(dimension): abs(means[str(dimension)] - dimension)
              for dimension in (2, 3)}
    gap = means["3"] - means["2"]
    passed = (errors["2"] <= 0.8 and errors["3"] <= 0.8
              and gap >= 0.5 and spreads["2"] <= 0.35 and spreads["3"] <= 0.35)
    summary = {
        "experiment_id": experiment_id,
        "method_version": "ball-growth-slope-v1",
        "decision": "calibrated" if passed else "not_calibrated",
        "means": means, "errors": errors, "between_seed_stddev": spreads,
        "between_control_gap": gap,
        "thresholds": {"max_abs_dimension_error": 0.8,
                       "min_3d_minus_2d_gap": 0.5,
                       "max_between_seed_stddev": 0.35},
        "controls": controls,
        "journal": str(journal_path),
    }
    record("geometry.calibration.decided", {
        "decision": summary["decision"], "means": means, "errors": errors,
        "between_control_gap": gap, "between_seed_stddev": spreads,
        "thresholds": summary["thresholds"],
    })
    summary_path = experiment_dir / "summary.json"
    summary_path.write_text(json.dumps(summary, indent=2) + "\n", encoding="utf-8")
    summary["summary"] = str(summary_path)
    return summary


def format_geometry_result(result: dict[str, Any]) -> str:
    lines = [
        "HIDDEN 2D vs 3D CONTROL CALIBRATION",
        "",
        "What the measuring tool received: node IDs and connections only.",
        "The fixture coordinates were discarded before the estimator ran.",
        "",
        f"Result: {result['decision'].upper()}",
        f"2D control: estimate {result['means']['2']:.3f} (known dimension 2; error {result['errors']['2']:.3f}; seed spread {result['between_seed_stddev']['2']:.3f})",
        f"3D control: estimate {result['means']['3']:.3f} (known dimension 3; error {result['errors']['3']:.3f}; seed spread {result['between_seed_stddev']['3']:.3f})",
        f"Difference between estimates: {result['between_control_gap']:.3f}",
        "",
        "Per-seed estimates:",
    ]
    for row in result["controls"]:
        lines.append(f"  known {row['control_dimension']}D · seed {row['seed']} · estimate {row['estimated_dimension']:.3f} · {row['node_count']} nodes · {row['connection_count']} connections")
    lines.extend([
        "",
        "How to read this: a calibrated result means this estimator can distinguish these known control graphs.",
        "It does NOT mean that the rewrite rules created 3D space. That is a later, separate experiment.",
        "",
        "Journal:", result["journal"],
        "Summary:", result["summary"],
    ])
    return "\n".join(lines)


def stable_pattern_signatures(graph: dict[str, set[str]]) -> dict[str, int]:
    # Small, name-independent motif counters. They are graph facts, not node fields.
    return pattern_counts(graph)


@dataclass
class GraphRun:
    graph: dict[str, set[str]]
    rules: list[dict[str, Any]]
    run_id: str
    journal_path: Path
    seed: int = 0
    match_policy: str = "first"
    max_rewrites: int = 100
    rule_policy: str = "priority"
    node_limit: int = 4096
    connection_limit: int = 16384
    run_metadata: dict[str, Any] = field(default_factory=dict)
    on_event: Any = None
    edge_causes: dict[tuple[str, str], str] = field(default_factory=dict)
    node_causes: dict[str, str] = field(default_factory=dict)
    edge_created_order: dict[tuple[str, str], int] = field(default_factory=dict)
    event_depth: dict[str, int] = field(default_factory=dict)
    event_root: dict[str, str] = field(default_factory=dict)
    event_root_node: dict[str, str | None] = field(default_factory=dict)
    event_count: int = 0
    rewrite_count: int = 0
    logged_no_target: set[str] = field(default_factory=set)
    completed: bool = False

    def __post_init__(self):
        self.rng = random.Random(self.seed)
        for a, b in list_edges(self.graph):
            self.edge_created_order[tuple(sorted((a, b)))] = 0
        self.journal_path.parent.mkdir(parents=True, exist_ok=True)
        self._write("experiment.started", fields={
            "graph_hash": graph_hash(self.graph), "rule_set": self.rules,
            "seed": self.seed, "match_policy": self.match_policy,
            "rule_policy": self.rule_policy,
            "node_count": len(self.graph), "connection_count": len(list_edges(self.graph)),
            **self.run_metadata,
        })

    def _write(self, event: str, *, event_id: str = "", caused_by: list[str] | None = None,
               rule_id: str = "", matched_pattern: str = "", graph_delta: dict | None = None,
               fields: dict | None = None) -> str:
        if not event_id:
            event_id = f"{self.run_id}-e{self.event_count:06d}"
        parents = sorted(set(caused_by or []))
        event_fields = dict(fields or {})
        depth = max((self.event_depth.get(parent, 0) for parent in parents), default=-1) + 1
        root = self.event_root.get(parents[0], parents[0]) if parents else event_id
        root_node = next((self.event_root_node.get(parent) for parent in parents
                          if self.event_root_node.get(parent)), None)
        matched_nodes = event_fields.get("matched_nodes", [])
        if not root_node and matched_nodes:
            root_node = matched_nodes[0]
        event_fields.setdefault("causal_depth", depth)
        event_fields.setdefault("causal_root_event", root)
        event_fields.setdefault("causal_root_node", root_node)
        record = {"schema_version": 1, "experiment_id": self.run_id.rsplit("-run-", 1)[0],
                  "run_id": self.run_id, "event_id": event_id, "event": event,
                  "caused_by": parents,
                  "rule_id": rule_id, "matched_pattern": matched_pattern,
                  "graph_hash": graph_hash(self.graph),
                  "graph_delta": graph_delta or {}, "fields": event_fields}
        with self.journal_path.open("a", encoding="utf-8") as handle:
            handle.write(json.dumps(record, separators=(",", ":"), ensure_ascii=False) + "\n")
            handle.flush()
        if self.on_event:
            self.on_event(record)
        self.event_depth[event_id] = depth
        self.event_root[event_id] = root
        self.event_root_node[event_id] = root_node
        self.event_count += 1
        return event_id

    def _prune_event_metadata(self) -> None:
        live_causes = set(self.node_causes.values()) | set(self.edge_causes.values())
        for mapping in (self.event_depth, self.event_root, self.event_root_node):
            for event_id in tuple(mapping):
                if event_id not in live_causes:
                    mapping.pop(event_id, None)

    def _causes_for_match(self, match: tuple[str, ...], pattern: str) -> list[str]:
        pairs: list[tuple[str, str]] = []
        if pattern in ("edge", "leaf_edge"):
            pairs = [(match[0], match[1])]
        elif pattern == "open_path":
            pairs = [(match[0], match[1]), (match[1], match[2])]
        elif pattern == "path3":
            pairs = list(zip(match, match[1:]))
        elif pattern == "triangle":
            pairs = list(itertools.combinations(match, 2))
        elif pattern == "node" and match:
            pairs = [(match[0], neighbor) for neighbor in self.graph[match[0]]]
        causes = set()
        for a, b in pairs:
            edge = tuple(sorted((a, b)))
            if edge in self.edge_causes:
                causes.add(self.edge_causes[edge])
        for node in match:
            if node in self.node_causes:
                causes.add(self.node_causes[node])
        return sorted(causes)

    def _action_possible(self, rule: dict[str, Any], match: tuple[str, ...]) -> bool:
        action = rule["action"]
        if action == "create_seed":
            return not self.graph and len(self.graph) < self.node_limit
        if action in ("add_leaf", "extend_second"):
            return len(self.graph) < self.node_limit and len(list_edges(self.graph)) < self.connection_limit
        if action == "split_edge":
            return len(self.graph) < self.node_limit and len(list_edges(self.graph)) + 1 <= self.connection_limit
        if action == "add_shared_leaf":
            return len(self.graph) < self.node_limit and len(list_edges(self.graph)) + 2 <= self.connection_limit
        if action == "connect_ends":
            return match[-1] not in self.graph[match[0]] and len(list_edges(self.graph)) < self.connection_limit
        if action == "remove_edge":
            return len(match) == 2 and match[1] in self.graph[match[0]]
        if action.startswith("remove_incident_"):
            return bool(match) and bool(self.graph[match[0]])
        if action == "rewire_local":
            a, b = match
            return any(c != b for c in local_non_neighbors(self.graph, a, rule["params"]["radius"]))
        if action == "connect_local_low_degree":
            return bool(local_non_neighbors(self.graph, match[0], rule["params"]["radius"])) and len(list_edges(self.graph)) < self.connection_limit
        return False

    def step(self) -> dict | None:
        if self.completed:
            return None
        if self.rewrite_count >= self.max_rewrites:
            self.finish("max_rewrites")
            return None
        available: list[tuple[dict[str, Any], list[tuple[str, ...]]]] = []
        for rule in self.rules:
            matches = [match for match in matches_for(self.graph, rule["pattern"])
                       if rule_matches_condition(self.graph, rule, match)]
            applicable = [match for match in matches if self._action_possible(rule, match)]
            if matches and not applicable and rule["id"] not in self.logged_no_target:
                self.logged_no_target.add(rule["id"])
                self._write("rewrite.no_eligible_target", rule_id=rule["id"],
                            matched_pattern=rule["pattern"],
                            fields={"reason": "no legal target or resource room",
                                    "match_count": len(matches)})
            if applicable:
                available.append((rule, applicable))
                if self.rule_policy == "priority":
                    break
        if not available:
            return None
        rule, matches = (self.rng.choice(available) if self.rule_policy == "seeded_random"
                         else available[0])
        match = self.rng.choice(matches) if self.match_policy == "seeded_random" else matches[0]
        causes = self._causes_for_match(match, rule["pattern"])
        counts_before = pattern_counts(self.graph)
        added_nodes: list[str] = []
        added_connections: list[list[str]] = []
        removed_connections: list[list[str]] = []
        touched_nodes = list(match)
        action = rule["action"]
        if action == "create_seed":
            new_id = self._next_node_id()
            self.graph[new_id] = set()
            added_nodes.append(new_id)
            touched_nodes.append(new_id)
        elif action == "connect_ends":
            a, c = match[0], match[-1]
            self.graph[a].add(c)
            self.graph[c].add(a)
            added_connections.append([a, c])
        elif action in ("extend_second", "add_leaf"):
            endpoint = match[1] if action == "extend_second" else match[0]
            if action == "add_leaf" and rule["pattern"] == "triangle":
                endpoint = self.rng.choice(match)
            new_id = self._next_node_id()
            self.graph[new_id] = {endpoint}
            self.graph[endpoint].add(new_id)
            added_nodes.append(new_id)
            added_connections.append([endpoint, new_id])
            touched_nodes.append(new_id)
        elif action == "split_edge":
            a, b = match
            self.graph[a].remove(b)
            self.graph[b].remove(a)
            removed_connections.append([a, b])
            new_id = self._next_node_id()
            self.graph[new_id] = {a, b}
            self.graph[a].add(new_id)
            self.graph[b].add(new_id)
            added_nodes.append(new_id)
            added_connections.extend([[a, new_id], [new_id, b]])
            touched_nodes.append(new_id)
        elif action == "add_shared_leaf":
            a, _, c = match
            new_id = self._next_node_id()
            self.graph[new_id] = {a, c}
            self.graph[a].add(new_id)
            self.graph[c].add(new_id)
            added_nodes.append(new_id)
            added_connections.extend([[a, new_id], [c, new_id]])
            touched_nodes.append(new_id)
        elif action == "remove_edge":
            a, b = match
            self.graph[a].remove(b)
            self.graph[b].remove(a)
            removed_connections.append([a, b])
        elif action.startswith("remove_incident_"):
            anchor = match[0]
            incident = sorted(self.graph[anchor])
            if action == "remove_incident_random":
                neighbor = self.rng.choice(incident)
            else:
                def age_key(node: str) -> tuple[int, str]:
                    return (self.edge_created_order.get(tuple(sorted((anchor, node))), 0), node)
                neighbor = min(incident, key=age_key) if action.endswith("oldest") else max(incident, key=age_key)
            self.graph[anchor].remove(neighbor)
            self.graph[neighbor].remove(anchor)
            removed_connections.append([anchor, neighbor])
            touched_nodes.append(neighbor)
        elif action == "connect_local_low_degree":
            anchor = match[0]
            targets = local_non_neighbors(self.graph, anchor, rule["params"]["radius"])
            target_choice = rule["params"].get("target_choice", "least_degree")
            if target_choice == "seeded_random":
                target = self.rng.choice(targets)
            else:
                min_degree = min(len(self.graph[node]) for node in targets)
                target = self.rng.choice([node for node in targets if len(self.graph[node]) == min_degree])
            self.graph[anchor].add(target)
            self.graph[target].add(anchor)
            added_connections.append([anchor, target])
            touched_nodes.append(target)
        elif action == "rewire_local":
            anchor, old_target = match
            targets = local_non_neighbors(self.graph, anchor, rule["params"]["radius"])
            targets = [node for node in targets if node != old_target]
            new_target = self.rng.choice(targets)
            self.graph[anchor].remove(old_target)
            self.graph[old_target].remove(anchor)
            removed_connections.append([anchor, old_target])
            self.graph[anchor].add(new_target)
            self.graph[new_target].add(anchor)
            added_connections.append([anchor, new_target])
            touched_nodes.extend([old_target, new_target])
        counts_after = pattern_counts(self.graph)
        new_motif_families = [name for name in ("open_path", "triangle")
                              if counts_before.get(name, 0) == 0 and counts_after.get(name, 0) > 0]
        event_order = self.event_count
        event_id = self._write(
            "rule.applied", caused_by=causes, rule_id=rule["id"],
            matched_pattern=rule["pattern"], graph_delta={
                "added_nodes": added_nodes,
                "added_connections": added_connections,
                "removed_connections": removed_connections,
            }, fields={"event_number_for_display": self.event_count,
                      "matched_nodes": sorted(set(touched_nodes)),
                      "pattern_counts_before": counts_before,
                      "pattern_counts_after": counts_after,
                      "new_motif_families": new_motif_families,
                      "component_count_after": graph_components(self.graph)})
        for node in added_nodes:
            self.node_causes[node] = event_id
        for a, b in added_connections:
            edge = tuple(sorted((a, b)))
            self.edge_causes[edge] = event_id
            self.edge_created_order[edge] = event_order
        for a, b in removed_connections:
            edge = tuple(sorted((a, b)))
            self.edge_causes.pop(edge, None)
            self.edge_created_order.pop(edge, None)
        self.rewrite_count += 1
        self._prune_event_metadata()
        return {"event_id": event_id, "caused_by": causes, "rule": rule,
                "match": match, "added_nodes": added_nodes,
                "added_connections": added_connections,
                "removed_connections": removed_connections}

    def _next_node_id(self) -> str:
        numeric = [int(node) for node in self.graph if node.isdigit()]
        suffix = max(numeric, default=-1) + 1
        candidate = str(suffix)
        while candidate in self.graph:
            suffix += 1
            candidate = str(suffix)
        return candidate

    def finish(self, status: str = "completed", error: str = "") -> None:
        if self.completed:
            return
        self._write("experiment." + status, fields={
            "event_count": self.event_count, "rewrite_count": self.rewrite_count,
            "graph_hash": graph_hash(self.graph),
            "node_count": len(self.graph), "connection_count": len(list_edges(self.graph)),
            "pattern_counts": pattern_counts(self.graph), "error": error,
        })
        self.completed = True

def run_batch(manifest_path: Path, output_root: Path, on_event=None) -> list[dict]:
    manifest = load_jsonc(manifest_path.read_text(encoding="utf-8"))
    graph = parse_graph(manifest.get("graph", DEFAULT_GRAPH))
    base_rules = parse_rules(json.dumps(manifest.get("rules", DEFAULT_RULES)))
    seeds = manifest.get("seeds", [0, 1, 2, 3, 4])
    max_events = max(1, int(manifest.get("max_events", 100)))
    rule_sets = [[rule] for rule in base_rules]
    if len(base_rules) > 1:
        rule_sets.append(base_rules)
        rule_sets.append(list(reversed(base_rules)))
    summary = []
    exp_dir = output_root / f"experiment-{file_stamp()}"
    for variant_index, rules in enumerate(rule_sets, 1):
        for seed in seeds:
            run_id = f"{exp_dir.name}-run-{variant_index:02d}-seed-{seed}"
            run_graph = {node: set(neighbors) for node, neighbors in graph.items()}
            journal = exp_dir / run_id / "events.jsonl"
            run = GraphRun(run_graph, rules, run_id, journal, int(seed), "seeded_random",
                           max_rewrites=max_events, on_event=on_event)
            for _ in range(max_events):
                if run.step() is None:
                    break
            run.finish("completed")
            item = {"run_id": run_id, "journal": str(journal),
                    "rules": [rule["id"] for rule in rules], "seed": seed,
                    "graph_hash": graph_hash(run.graph), "pattern_counts": pattern_counts(run.graph),
                    "node_count": len(run.graph), "connection_count": len(list_edges(run.graph))}
            summary.append(item)
            print(json.dumps(item, ensure_ascii=False), flush=True)
    exp_dir.mkdir(parents=True, exist_ok=True)
    motif_families = ("edge", "open_path", "triangle")
    recurrence = {
        motif: {
            "runs_present": sum(1 for item in summary if item["pattern_counts"].get(motif, 0) > 0),
            "rule_sets_present": len({tuple(item["rules"]) for item in summary
                                       if item["pattern_counts"].get(motif, 0) > 0}),
        }
        for motif in motif_families
    }
    batch_record = {"runs": summary, "pattern_recurrence": recurrence}
    (exp_dir / "batch-summary.json").write_text(json.dumps(batch_record, indent=2) + "\n", encoding="utf-8")
    return summary


def square_cycle_count(graph: dict[str, set[str]]) -> int:
    """Count induced four-cycles using adjacency only; report as a motif, not a square in space."""
    total = 0
    for a, c in itertools.combinations(sorted(graph), 2):
        if c in graph[a]:
            continue
        common = sorted(graph[a] & graph[c])
        total += sum(1 for b, d in itertools.combinations(common, 2) if d not in graph[b])
    return total // 2


def graph_profile(graph: dict[str, set[str]], seed: int) -> dict[str, Any]:
    nodes = len(graph)
    edges = len(list_edges(graph))
    components = graph_components(graph)
    degrees = [len(graph[node]) for node in graph]
    degree_histogram: dict[str, int] = {}
    for degree in degrees:
        degree_histogram[str(degree)] = degree_histogram.get(str(degree), 0) + 1
    degree_entropy = 0.0
    if nodes:
        for count in degree_histogram.values():
            probability = count / nodes
            degree_entropy -= probability * math.log2(probability)
    component_sizes = []
    unseen = set(graph)
    while unseen:
        start = unseen.pop()
        stack = [start]
        size = 1
        while stack:
            node = stack.pop()
            found = graph[node] & unseen
            unseen.difference_update(found)
            stack.extend(found)
            size += len(found)
        component_sizes.append(size)
    component_sizes.sort(reverse=True)
    counts = pattern_counts(graph)
    counts["square"] = square_cycle_count(graph)
    windows = []
    dimension_valid = nodes >= 32 and components == 1
    if nodes:
        for min_radius, max_radius in ((1, 3), (2, 4), (2, 6)):
            fit = estimate_ball_growth_dimension(graph, seed + min_radius * 100 + max_radius,
                                                 sample_count=8,
                                                 min_radius=min_radius,
                                                 max_radius=max_radius)
            windows.append({"min_radius": min_radius, "max_radius": max_radius,
                            **fit, "valid": dimension_valid})
    return {
        "node_count": nodes,
        "connection_count": edges,
        "mean_degree": (2.0 * edges / nodes) if nodes else 0.0,
        "max_degree": max(degrees, default=0),
        "degree_histogram": degree_histogram,
        "degree_entropy_bits": degree_entropy,
        "topological_edge_density": (2.0 * edges / (nodes * (nodes - 1))) if nodes > 1 else 0.0,
        "component_count": components,
        "component_sizes": component_sizes,
        "largest_component_fraction": (component_sizes[0] / nodes) if nodes else 0.0,
        "cycle_rank": edges - nodes + components,
        "motif_counts": {key: counts.get(key, 0) for key in ("open_path", "triangle", "square")},
        "motif_families_present": sum(counts.get(key, 0) > 0 for key in ("open_path", "triangle", "square")),
        "dimension_windows": windows,
        "dimension_validity": "valid-range" if dimension_valid else "exploratory-only",
        "graph_hash": graph_hash(graph),
    }


def hop_distance(graph: dict[str, set[str]], start: str, goal: str) -> int | None:
    if start == goal:
        return 0
    distances = {start: 0}
    frontier = deque([start])
    while frontier:
        node = frontier.popleft()
        for neighbor in graph[node]:
            if neighbor == goal:
                return distances[node] + 1
            if neighbor not in distances:
                distances[neighbor] = distances[node] + 1
                frontier.append(neighbor)
    return None


def summarize_causal_propagation(graph: dict[str, set[str]], events: list[dict[str, Any]]) -> dict[str, Any]:
    rule_events = [event for event in events if event.get("event") == "rule.applied"]
    roots: dict[str, list[dict[str, Any]]] = {}
    for event in rule_events:
        root = event.get("fields", {}).get("causal_root_event", event["event_id"])
        roots.setdefault(root, []).append(event)
    cascades = []
    for root_id, records in roots.items():
        root_event = next((item for item in records if item["event_id"] == root_id), records[0])
        root_node = root_event.get("fields", {}).get("causal_root_node")
        affected = sorted({node for item in records
                           for node in item.get("fields", {}).get("matched_nodes", [])})
        radii = [hop_distance(graph, root_node, node) for node in affected
                 if root_node in graph and node in graph]
        radii = [radius for radius in radii if radius is not None]
        cascades.append({
            "root_event_id": root_id,
            "root_node": root_node,
            "descendant_count": max(0, len(records) - 1),
            "event_count": len(records),
            "max_causal_depth": max((item.get("fields", {}).get("causal_depth", 0)
                                      for item in records), default=0),
            "changed_node_count": len(affected),
            "max_graph_hop_radius": max(radii, default=None),
        })
    cascades.sort(key=lambda item: (item["descendant_count"], item["max_causal_depth"]), reverse=True)
    return {
        "rule_event_count": len(rule_events),
        "causal_event_fraction": (sum(bool(item.get("caused_by")) for item in rule_events) / len(rule_events)) if rule_events else 0.0,
        "max_causal_depth": max((item.get("fields", {}).get("causal_depth", 0) for item in rule_events), default=0),
        "largest_cascade": cascades[0] if cascades else None,
        "cascades": cascades[:32],
        "interpretation": "causal rewrite cascade in event/graph relations; not physical propagation or time",
    }


def summarize_motif_lifetimes(checkpoints: list[dict[str, Any]]) -> dict[str, Any]:
    families = ("open_path", "triangle", "square")
    result = {}
    for family in families:
        present = [(item["rewrite_count"], item["profile"]["motif_counts"].get(family, 0) > 0)
                   for item in checkpoints]
        positions = [step for step, active in present if active]
        episodes = 0
        prior_active = False
        for _step, active in present:
            if active and not prior_active:
                episodes += 1
            prior_active = active
        result[family] = {
            "present_at_checkpoints": len(positions),
            "observed_lifetime_rewrite_events": (positions[-1] - positions[0]) if positions else 0,
            "reappearance_episodes": episodes,
            "first_checkpoint": positions[0] if positions else None,
            "last_checkpoint": positions[-1] if positions else None,
        }
    return result


def format_rule_sweep_result(result: dict[str, Any]) -> str:
    recurrence = result["pattern_recurrence"]
    lines = [
        "RANDOM LOCAL RULE-PACK SWEEP",
        f"Decision: {result['status'].upper()}",
        f"Catalog: {result['catalog_version']} · pack seed: {result['pack_seed']}",
        f"Rule packs: {result['pack_count']} · runs: {result['run_count']} · stop budget: {result['max_rewrites']} rewrites/run",
        f"Bootstraps: {', '.join(result['bootstrap_modes'])}",
        "",
        "Motif-family recurrence (any checkpoint / eligible runs):",
    ]
    for name, info in recurrence.items():
        lines.append(f"  {name}: {info['present_runs']}/{info['eligible_runs']} ({info['fraction']:.1%})")
    lines.extend([
        "",
        f"Mean final nodes/connections: {result['means']['nodes']:.1f} / {result['means']['connections']:.1f}",
        f"Mean max causal depth: {result['means']['max_causal_depth']:.2f}",
        f"Runs reaching a node/connection cap: {result['budget_stop_runs']}",
        "Dimension values are exploratory graph-hop estimates, not physical dimensions.",
        "Causal depth/radius are relational event measurements, not physical signal propagation.",
        "",
        "Manifest:", result["manifest"],
        "Summary:", result["summary"],
    ])
    return "\n".join(lines)


def run_random_rule_sweep(output_root: Path = RUN_DIR, pack_count: int = 8,
                          seed_count: int = 4, max_rewrites: int = 100,
                          pack_seed: int | None = None, max_nodes: int = 256,
                          max_connections: int = 1024, on_event=None,
                          manifest_path: Path | None = None) -> dict[str, Any]:
    source_manifest_text = manifest_path.read_text(encoding="utf-8") if manifest_path else ""
    if manifest_path:
        manifest = load_jsonc(source_manifest_text)
        if manifest.get("catalog_version") != RULE_CATALOG_VERSION:
            raise ValueError("Sweep manifest uses a different rule catalog version")
        packs = manifest.get("rule_packs", [])
        pack_seed = int(manifest["pack_seed"])
        seed_values = [int(value) for value in manifest["run_seeds"]]
        max_rewrites = int(manifest["max_rewrites"])
        max_nodes = int(manifest["max_nodes"])
        max_connections = int(manifest["max_connections"])
    else:
        if pack_count < 1 or pack_count > 50:
            raise ValueError("Rule pack count must be between 1 and 50")
        if seed_count < 1 or seed_count > 100:
            raise ValueError("Seed count must be between 1 and 100")
        if max_rewrites < 1 or max_rewrites > 10000:
            raise ValueError("Rewrite limit must be between 1 and 10000")
        if max_nodes < 2 or max_connections < 1:
            raise ValueError("Graph caps must allow at least two nodes and one connection")
        if pack_seed is None:
            pack_seed = random.SystemRandom().randrange(0, 2**32)
        selector = random.Random(pack_seed)
        packs = []
        seen = set()
        for index in range(pack_count):
            for _attempt in range(100):
                count = selector.randint(2, min(4, len(RULE_CATALOG)))
                rules = selector.sample(RULE_CATALOG, count)
                key = tuple(sorted(rule["id"] for rule in rules))
                if key not in seen:
                    seen.add(key)
                    packs.append({"pack_id": f"pack-{index + 1:02d}",
                                  "rules": [dict(rule) for rule in rules]})
                    break
            else:
                raise ValueError("Could not generate a distinct rule pack")
        seed_values = [int((pack_seed + 0x9E3779B9 * (index + 1)) % (2**32))
                       for index in range(seed_count)]
        manifest = {
            "schema_version": 1,
            "experiment": "random-local-rule-pack-sweep",
            "catalog_version": RULE_CATALOG_VERSION,
            "pack_seed": pack_seed,
            "selection_method": "uniform sample without replacement; pack sizes 2-4",
            "rule_packs": packs,
            "run_seeds": seed_values,
            "bootstrap_modes": ["one_node_seed", "empty_plus_genesis"],
            "rule_policy": "seeded_random",
            "match_policy": "seeded_random",
            "max_rewrites": max_rewrites,
            "max_nodes": max_nodes,
            "max_connections": max_connections,
        }
    pack_count = len(packs)
    seed_count = len(seed_values)
    total_budget = pack_count * seed_count * 2 * max_rewrites
    if total_budget > 100000:
        raise ValueError(f"Sweep requests {total_budget} rewrites; v1 limit is 100000")
    if not packs or not seed_values:
        raise ValueError("Sweep manifest needs at least one rule pack and run seed")
    for pack in packs:
        parse_rules(json.dumps(pack.get("rules", [])))
    exp_dir = output_root / ("rule-sweep-" + file_stamp())
    exp_dir.mkdir(parents=True, exist_ok=False)
    manifest_path_out = exp_dir / "manifest.jsonc"
    if manifest_path:
        # Preserve the exact hand-edited source, including explanatory comments.
        manifest_text = source_manifest_text
        semantic_manifest = dict(manifest)
        semantic_manifest.pop("manifest_hash", None)
        manifest_hash_value = hashlib.sha256(
            json.dumps(semantic_manifest, sort_keys=True, separators=(",", ":")).encode("utf-8")
        ).hexdigest()
    else:
        manifest["experiment_id"] = exp_dir.name
        canonical = json.dumps(manifest, sort_keys=True, separators=(",", ":"))
        manifest["manifest_hash"] = hashlib.sha256(canonical.encode("utf-8")).hexdigest()
        manifest_text = "// Commentable experiment manifest. Edit, then replay with --sweep-manifest <path>.\n"
        manifest_text += json.dumps(manifest, indent=2, ensure_ascii=False) + "\n"
        manifest_hash_value = manifest["manifest_hash"]
    manifest_path_out.write_text(manifest_text, encoding="utf-8")
    summaries = []
    motif_families = ("open_path", "triangle", "square")
    checkpoint_every = max(1, max_rewrites // 8)
    for pack_index, pack in enumerate(packs, 1):
        pack_rules = parse_rules(json.dumps(pack["rules"]))
        pack_hash = hashlib.sha256(json.dumps(pack_rules, sort_keys=True, separators=(",", ":")).encode()).hexdigest()
        for bootstrap in manifest.get("bootstrap_modes", ["one_node_seed", "empty_plus_genesis"]):
            if bootstrap not in ("one_node_seed", "empty_plus_genesis"):
                raise ValueError(f"Unsupported bootstrap mode: {bootstrap}")
            rules = ([dict(GENESIS_RULE)] if bootstrap == "empty_plus_genesis" else []) + [dict(rule) for rule in pack_rules]
            for replicate, run_seed in enumerate(seed_values):
                run_id = f"{exp_dir.name}-run-p{pack_index:02d}-{bootstrap}-s{replicate:03d}"
                run_dir = exp_dir / run_id
                journal = run_dir / "events.jsonl"
                graph = {} if bootstrap == "empty_plus_genesis" else {"seed": set()}
                event_records = []
                def relay(record):
                    event_records.append(record)
                    if on_event:
                        on_event(record)
                run = GraphRun(graph, rules, run_id, journal, int(run_seed), "seeded_random",
                               max_rewrites=max_rewrites, rule_policy="seeded_random",
                               node_limit=max_nodes, connection_limit=max_connections,
                               run_metadata={"bootstrap_mode": bootstrap, "pack_id": pack["pack_id"],
                                             "pack_hash": pack_hash, "pack_seed": pack_seed,
                                             "catalog_version": RULE_CATALOG_VERSION,
                                             "manifest_hash": manifest_hash_value},
                               on_event=relay)
                checkpoints = []
                def checkpoint():
                    profile = graph_profile(run.graph, int(run_seed) + run.rewrite_count)
                    item = {"rewrite_count": run.rewrite_count, "profile": profile}
                    checkpoints.append(item)
                    run._write("measurement.graph_profile.completed", fields=item)
                    run._write("measurement.dimension.completed", fields={
                        "run_id": run_id, "graph_hash": profile["graph_hash"],
                        "estimator_version": "ball-growth-slope-v1",
                        "scale_windows": profile["dimension_windows"],
                        "validity": profile["dimension_validity"],
                        "sample_count": sum(window["sample_count"] for window in profile["dimension_windows"]),
                    })
                    run._write("measurement.complexity.completed", fields={
                        "run_id": run_id, "event_number": run.rewrite_count,
                        "motif_counts": profile["motif_counts"],
                        "degree_entropy_bits": profile["degree_entropy_bits"],
                        "cycle_rank": profile["cycle_rank"],
                        "component_profile": profile["component_sizes"],
                    })
                checkpoint()
                stop_reason = "max_rewrites"
                try:
                    for _ in range(max_rewrites):
                        result = run.step()
                        if result is None:
                            stop_reason = "quiescent"
                            break
                        if run.rewrite_count % checkpoint_every == 0:
                            checkpoint()
                        if len(run.graph) >= max_nodes:
                            stop_reason = "node_cap"
                            break
                        if len(list_edges(run.graph)) >= max_connections:
                            stop_reason = "connection_cap"
                            break
                    if not checkpoints or checkpoints[-1]["rewrite_count"] != run.rewrite_count:
                        checkpoint()
                except Exception as exc:
                    stop_reason = "failed"
                    run_error = str(exc)
                else:
                    run_error = ""
                final_profile = checkpoints[-1]["profile"] if checkpoints else graph_profile(run.graph, int(run_seed))
                lifetimes = summarize_motif_lifetimes(checkpoints)
                propagation = summarize_causal_propagation(run.graph, event_records)
                composition_events = [
                    {"event_id": event["event_id"], "rule_id": event.get("rule_id"),
                     "motif_families": event.get("fields", {}).get("new_motif_families", [])}
                    for event in event_records if event.get("event") == "rule.applied"
                    and event.get("fields", {}).get("new_motif_families")
                ]
                run._write("measurement.pattern_lifetime.completed", fields={
                    "run_id": run_id, "motif_lifetimes": lifetimes})
                run._write("measurement.propagation.completed", fields={
                    "run_id": run_id, "source_event_id": (propagation.get("largest_cascade") or {}).get("root_event_id"),
                    **propagation})
                run._write("rulepack.run.completed", fields={
                    "pack_id": pack["pack_id"], "pack_hash": pack_hash,
                    "bootstrap_mode": bootstrap, "run_seed": int(run_seed),
                    "stop_reason": stop_reason, "rewrite_count": run.rewrite_count})
                if stop_reason in ("node_cap", "connection_cap"):
                    run.finish("budget_exceeded", stop_reason)
                else:
                    run.finish(stop_reason, run_error)
                item = {
                    "run_id": run_id, "pack_id": pack["pack_id"],
                    "rules": [rule["id"] for rule in pack_rules],
                    "rule_hash": pack_hash, "bootstrap_mode": bootstrap,
                    "run_seed": int(run_seed), "stop_reason": stop_reason,
                    "rewrite_count": run.rewrite_count,
                    "graph_hash": graph_hash(run.graph),
                    "final_profile": final_profile,
                    "checkpoints": checkpoints,
                    "motif_lifetimes": lifetimes,
                    "composition_events": composition_events,
                    "causal_propagation": propagation,
                    "journal": str(journal),
                }
                summaries.append(item)
    recurrence = {}
    for family in motif_families:
        present_runs = sum(any(checkpoint["profile"]["motif_counts"].get(family, 0) > 0
                               for checkpoint in item["checkpoints"]) for item in summaries)
        recurrence[family] = {"present_runs": present_runs, "eligible_runs": len(summaries),
                              "fraction": (present_runs / len(summaries)) if summaries else 0.0}
    means = {
        "nodes": statistics.mean(item["final_profile"]["node_count"] for item in summaries) if summaries else 0.0,
        "connections": statistics.mean(item["final_profile"]["connection_count"] for item in summaries) if summaries else 0.0,
        "max_causal_depth": statistics.mean(item["causal_propagation"]["max_causal_depth"] for item in summaries) if summaries else 0.0,
    }
    result = {
        "status": "completed", "experiment_id": exp_dir.name,
        "catalog_version": RULE_CATALOG_VERSION, "pack_seed": pack_seed,
        "pack_count": pack_count, "run_count": len(summaries),
        "bootstrap_modes": manifest.get("bootstrap_modes", []),
        "max_rewrites": max_rewrites, "pattern_recurrence": recurrence,
        "means": means,
        "budget_stop_runs": sum(item["stop_reason"] in ("node_cap", "connection_cap") for item in summaries),
        "runs": summaries, "manifest": str(manifest_path_out),
    }
    summary_path = exp_dir / "summary.json"
    result["summary"] = str(summary_path)
    summary_path.write_text(json.dumps(result, indent=2, ensure_ascii=False) + "\n", encoding="utf-8")
    (exp_dir / "batch-summary.json").write_text(json.dumps({"pattern_recurrence": recurrence,
                                                               "run_count": len(summaries),
                                                               "run_ids": [item["run_id"] for item in summaries]},
                                                              indent=2) + "\n", encoding="utf-8")
    return result


def make_gui():
    import tkinter as tk
    from tkinter import filedialog, messagebox, ttk

    root = tk.Tk()
    root.title("Nodes & Connections Lab — v1")
    root.geometry("1320x820")
    root.minsize(980, 650)
    root.configure(bg="#111318")

    bg, panel, text, muted, accent = "#111318", "#1b1e26", "#e8eaf0", "#9ba3b4", "#64d9ce"
    style = ttk.Style(root)
    try:
        style.theme_use("clam")
    except tk.TclError:
        pass
    style.configure("TFrame", background=bg)
    style.configure("Panel.TFrame", background=panel)
    style.configure("TLabel", background=bg, foreground=text, font=("Segoe UI", 10))
    style.configure("Title.TLabel", font=("Segoe UI", 16, "bold"), foreground=accent)
    style.configure("Muted.TLabel", foreground=muted)
    style.configure("TButton", font=("Segoe UI", 10), padding=(9, 5))
    style.configure("TCombobox", padding=4)

    state: dict[str, Any] = {"graph": parse_graph(DEFAULT_GRAPH), "rules": list(DEFAULT_RULES),
                             "run": None, "view": "2D", "playback_graph": None, "timeline": [],
                             "timeline_cursor": 0, "initial_graph_hash": "",
                             "rate_credit": 0.0, "rate_direction": 0, "ui_event_sequence": 0,
                             "events": [], "batch_queue": Queue(), "batch_thread": None,
                             "auto_id": None, "drag": None, "layout_cache": None,
                             "geometry_result": None, "geometry_window": None}

    top = ttk.Frame(root, padding=(14, 10))
    top.pack(fill="x")
    ttk.Label(top, text="NODES & CONNECTIONS LAB", style="Title.TLabel").pack(side="left")
    ttk.Label(top, text="v1 · graph only · layout is for display", style="Muted.TLabel").pack(side="left", padx=16)
    status_var = tk.StringVar(value="Ready · no run active")
    ttk.Label(top, textvariable=status_var).pack(side="right")

    actions = ttk.Frame(root, padding=(12, 4))
    actions.pack(fill="x")
    experiment_bar = ttk.Frame(root, padding=(12, 1))
    experiment_bar.pack(fill="x")
    ttk.Label(experiment_bar, text="CONTROL EXPERIMENT", font=("Segoe UI", 9, "bold")).pack(side="left", padx=(0, 8))
    geometry_status_var = tk.StringVar(value="Checks a measuring tool on known graphs; it does not prove 3D emerged.")
    ttk.Label(experiment_bar, textvariable=geometry_status_var, style="Muted.TLabel").pack(side="left", padx=8)

    body = ttk.Frame(root, padding=(10, 4))
    body.pack(fill="both", expand=True)
    body.columnconfigure(0, weight=0, minsize=300)
    body.columnconfigure(1, weight=1, minsize=440)
    body.columnconfigure(2, weight=0, minsize=305)
    body.rowconfigure(0, weight=1)

    left = ttk.Frame(body, style="Panel.TFrame", padding=10)
    left.grid(row=0, column=0, sticky="nsew", padx=(0, 6))
    center = ttk.Frame(body, style="Panel.TFrame", padding=8)
    center.grid(row=0, column=1, sticky="nsew", padx=6)
    right = ttk.Frame(body, style="Panel.TFrame", padding=10)
    right.grid(row=0, column=2, sticky="nsew", padx=(6, 0))
    center.rowconfigure(1, weight=1)
    center.columnconfigure(0, weight=1)
    left.rowconfigure(2, weight=1)
    left.rowconfigure(5, weight=1)
    right.rowconfigure(2, weight=1)
    right.rowconfigure(5, weight=1)

    ttk.Label(left, text="Initial graph (adjacency only)", font=("Segoe UI", 11, "bold")).grid(row=0, column=0, sticky="w")
    ttk.Label(left, text="One line per node: 0: 1, 2", style="Muted.TLabel").grid(row=1, column=0, sticky="w", pady=(2, 4))
    graph_textbox = tk.Text(left, height=10, bg="#0f1116", fg=text, insertbackground=text,
                            font=("Consolas", 10), relief="flat", wrap="none")
    graph_textbox.grid(row=2, column=0, sticky="nsew")
    graph_textbox.insert("1.0", DEFAULT_GRAPH)

    rule_header = ttk.Frame(left, style="Panel.TFrame")
    rule_header.grid(row=3, column=0, sticky="ew", pady=(10, 0))
    ttk.Label(rule_header, text="Rewrite rules (JSON)", font=("Segoe UI", 11, "bold")).pack(side="left")
    ttk.Button(rule_header, text="Choose…", command=lambda: open_rule_picker()).pack(side="right")
    ttk.Label(left, text='open_path → connect_ends · edge → extend_second/remove_edge',
              style="Muted.TLabel", wraplength=280).grid(row=4, column=0, sticky="w", pady=(2, 4))
    rules_textbox = tk.Text(left, height=10, bg="#0f1116", fg=text, insertbackground=text,
                            font=("Consolas", 9), relief="flat", wrap="word")
    rules_textbox.grid(row=5, column=0, sticky="nsew")
    rules_textbox.insert("1.0", json.dumps(DEFAULT_RULES, indent=2))

    settings = ttk.Frame(left, style="Panel.TFrame")
    settings.grid(row=6, column=0, sticky="ew", pady=(10, 0))
    ttk.Label(settings, text="Max rewrites per run (1–999999)").grid(row=0, column=0, sticky="w")
    max_events_var = tk.StringVar(value="100")
    ttk.Entry(settings, textvariable=max_events_var, width=10).grid(row=0, column=1, padx=6)
    ttk.Label(settings, text="Run speed (×; negative rewinds)").grid(row=1, column=0, sticky="w", pady=(6, 0))
    speed_var = tk.StringVar(value="1.0")
    ttk.Entry(settings, textvariable=speed_var, width=10).grid(row=1, column=1, padx=6, pady=(6, 0))
    ttk.Label(settings, text="Batch seeds").grid(row=2, column=0, sticky="w", pady=(6, 0))
    seeds_var = tk.StringVar(value="8")
    ttk.Entry(settings, textvariable=seeds_var, width=9).grid(row=2, column=1, padx=6, pady=(6, 0))
    ttk.Label(settings, text="Sweep seeds").grid(row=3, column=0, sticky="w", pady=(6, 0))
    sweep_seeds_var = tk.StringVar(value="4")
    ttk.Entry(settings, textvariable=sweep_seeds_var, width=9).grid(row=3, column=1, padx=6, pady=(6, 0))
    ttk.Label(settings, text="Random rule packs").grid(row=4, column=0, sticky="w", pady=(6, 0))
    rule_packs_var = tk.StringVar(value="8")
    ttk.Entry(settings, textvariable=rule_packs_var, width=9).grid(row=4, column=1, padx=6, pady=(6, 0))
    ttk.Label(settings, text="Preset label (optional)").grid(row=5, column=0, sticky="w", pady=(6, 0))
    preset_label_var = tk.StringVar()
    ttk.Entry(settings, textvariable=preset_label_var, width=21).grid(row=5, column=1, padx=6, pady=(6, 0))

    viewbar = ttk.Frame(center, style="Panel.TFrame")
    viewbar.grid(row=0, column=0, sticky="ew", pady=(0, 4))
    ttk.Label(viewbar, text="Graph view", font=("Segoe UI", 11, "bold")).pack(side="left")
    view_var = tk.StringVar(value="2D")
    view_box = ttk.Combobox(viewbar, textvariable=view_var, values=("2D", "3D"), state="readonly", width=6)
    view_box.pack(side="left", padx=8)
    ttk.Label(viewbar, text="Display layout only", style="Muted.TLabel").pack(side="right")
    canvas = tk.Canvas(center, bg="#0c0e13", highlightthickness=0)
    canvas.grid(row=1, column=0, sticky="nsew")
    canvas.bind("<Configure>", lambda _e: draw_graph())
    view_box.bind("<<ComboboxSelected>>", lambda _e: (state.update(view=view_var.get()), draw_graph()))

    ttk.Label(right, text="Patterns & graph summary", font=("Segoe UI", 11, "bold")).grid(row=0, column=0, sticky="w")
    summary_text = tk.Text(right, height=7, bg="#0f1116", fg=text, font=("Consolas", 9), relief="flat", state="disabled")
    summary_text.grid(row=1, column=0, sticky="ew", pady=(4, 10))
    ttk.Label(right, text="Causal event feed", font=("Segoe UI", 11, "bold")).grid(row=2, column=0, sticky="nw")
    event_list = tk.Listbox(right, bg="#0f1116", fg=text, font=("Consolas", 9), relief="flat",
                            selectbackground="#25645f", activestyle="none")
    event_list.grid(row=3, column=0, sticky="nsew", pady=(4, 6))
    ttk.Label(right, text="Event details", font=("Segoe UI", 11, "bold")).grid(row=4, column=0, sticky="w", pady=(4, 0))
    detail_text = tk.Text(right, height=9, bg="#0f1116", fg=text, font=("Consolas", 8), relief="flat", state="disabled", wrap="word")
    detail_text.grid(row=5, column=0, sticky="nsew", pady=(4, 0))

    footer = ttk.Frame(root, padding=(12, 5))
    footer.pack(fill="x")
    journal_var = tk.StringVar(value="Journal: save a run to create events.jsonl")
    ttk.Label(footer, textvariable=journal_var, style="Muted.TLabel").pack(side="left")
    batch_var = tk.StringVar(value="Batch: 0 runs")
    ttk.Label(footer, textvariable=batch_var).pack(side="right")

    def edit_graph() -> bool:
        try:
            state["graph"] = parse_graph(graph_textbox.get("1.0", "end-1c"))
            state["layout_cache"] = None
            draw_graph()
            update_summary()
            return True
        except ValueError as exc:
            messagebox.showerror("Graph input", str(exc), parent=root)
            return False

    def edit_rules() -> bool:
        try:
            state["rules"] = parse_rules(rules_textbox.get("1.0", "end-1c"))
            return True
        except ValueError as exc:
            messagebox.showerror("Rule input", str(exc), parent=root)
            return False

    def open_rule_picker():
        if not edit_rules():
            return
        options = [dict(rule) for rule in RULE_CATALOG]
        known = {rule["id"] for rule in options}
        for rule in state["rules"]:
            if rule["id"] not in known:
                options.append(dict(rule))
                known.add(rule["id"])
        selected = {rule["id"] for rule in state["rules"]}
        panel = tk.Toplevel(root)
        panel.title("Choose rewrite rules")
        panel.geometry("920x660")
        panel.transient(root)
        ttk.Label(panel, text="Check the rules this run may use. The rule list is frozen when a run starts.",
                  wraplength=680).pack(anchor="w", padx=14, pady=(14, 8))
        choices = ttk.Frame(panel, padding=(14, 4))
        choices.pack(fill="both", expand=True)
        variables = {}
        for index, rule in enumerate(options):
            rule_id = rule["id"]
            variable = tk.BooleanVar(value=rule_id in selected)
            variables[rule_id] = variable
            description = f"{rule_id.replace('-', ' ')}  ·  {rule['pattern']} → {rule['action']}"
            if rule_id not in RULES_BY_ID:
                description += "  (current editor rule)"
            ttk.Checkbutton(choices, text=description, variable=variable, wraplength=440).grid(
                row=index // 2, column=index % 2, sticky="w", padx=(0, 14), pady=5)
        choices.columnconfigure(0, weight=1)
        choices.columnconfigure(1, weight=1)
        buttons = ttk.Frame(panel, padding=14)
        buttons.pack(fill="x")

        def select_all():
            for variable in variables.values():
                variable.set(True)

        def apply_selection():
            chosen = [rule for rule in options if variables[rule["id"]].get()]
            if not chosen:
                messagebox.showinfo("Choose rules", "Select at least one rule.", parent=panel)
                return
            try:
                normalized = parse_rules(json.dumps(chosen))
            except ValueError as exc:
                messagebox.showerror("Rule selection", str(exc), parent=panel)
                return
            rules_textbox.delete("1.0", "end")
            rules_textbox.insert("1.0", json.dumps(chosen, indent=2))
            state["rules"] = normalized
            write_gui_event("gui.rule_selection.applied", {
                "selected_rule_ids": [rule["id"] for rule in normalized],
                "ordered_rule_hash": hashlib.sha256(json.dumps(normalized, sort_keys=True).encode()).hexdigest(),
                "applies_to": "next_run",
            })
            status_var.set(f"Selected {len(normalized)} rules for the next run")
            panel.destroy()

        ttk.Button(buttons, text="Select All", command=select_all).pack(side="left")
        ttk.Button(buttons, text="Apply Selected", command=apply_selection).pack(side="right", padx=(6, 0))
        ttk.Button(buttons, text="Cancel", command=panel.destroy).pack(side="right")

    def save_preset():
        if not edit_graph() or not edit_rules():
            return
        PRESET_DIR.mkdir(parents=True, exist_ok=True)
        stamp = file_stamp()
        label = preset_label_var.get().strip()
        suffix = "-" + re.sub(r"[^A-Za-z0-9_-]+", "-", label).strip("-")[:48] if label else ""
        path = PRESET_DIR / f"{stamp}{suffix}.json"
        counter = 2
        while path.exists():
            path = PRESET_DIR / f"{stamp}-{counter}{suffix}.json"
            counter += 1
        try:
            max_events = get_max_events()
            playback_speed = get_playback_speed()
        except ValueError as exc:
            messagebox.showerror("Preset", str(exc), parent=root)
            return
        data = {"preset_schema": 1, "created_utc": utc_stamp(), "label": label,
                "graph": graph_text(state["graph"]), "rules": state["rules"],
                "max_events": max_events, "batch_seeds": get_seed_count(),
                "playback_speed": playback_speed}
        path.write_text(json.dumps(data, indent=2) + "\n", encoding="utf-8")
        refresh_presets()
        preset_var.set(path.name)
        status_var.set(f"Preset saved · {path.name}")

    def get_max_events() -> int:
        try:
            value = int(max_events_var.get())
        except ValueError as exc:
            raise ValueError("Max rewrites must be a whole number from 1 to 999999") from exc
        if not 1 <= value <= 999999:
            raise ValueError("Max rewrites must be from 1 to 999999")
        return value

    def get_playback_speed() -> float:
        try:
            value = float(speed_var.get())
        except ValueError as exc:
            raise ValueError("Run speed must be a finite number; use 0 to pause") from exc
        if not math.isfinite(value):
            raise ValueError("Run speed must be finite")
        return value

    def get_seed_count() -> int:
        try:
            return min(500, max(1, int(seeds_var.get())))
        except ValueError:
            return 8

    def get_sweep_settings() -> tuple[int, int, int]:
        try:
            packs = int(rule_packs_var.get())
            seeds = int(sweep_seeds_var.get())
            events = int(max_events_var.get())
        except ValueError as exc:
            raise ValueError("Packs, sweep seeds, and max events must be whole numbers") from exc
        if not 1 <= packs <= 50:
            raise ValueError("Random rule packs must be between 1 and 50")
        if not 1 <= seeds <= 100:
            raise ValueError("Sweep seeds must be between 1 and 100")
        if not 1 <= events <= 10000:
            raise ValueError("Max events per run must be between 1 and 10000")
        if packs * seeds * 2 * events > 100000:
            raise ValueError("This sweep exceeds 100,000 total rewrites. Reduce packs, seeds, or max events.")
        return packs, seeds, events

    def save_rule_file():
        source = rules_textbox.get("1.0", "end-1c")
        try:
            parsed = parse_rules(source)
        except ValueError as exc:
            messagebox.showerror("Rules cannot be saved", str(exc), parent=root)
            return
        PRESET_DIR.mkdir(parents=True, exist_ok=True)
        path = filedialog.asksaveasfilename(
            parent=root, title="Save editable rule file", initialdir=PRESET_DIR,
            initialfile="rules-" + file_stamp() + ".jsonc",
            defaultextension=".jsonc", filetypes=(("Commented rule files", "*.jsonc"), ("JSON files", "*.json")))
        if not path:
            return
        Path(path).write_text(source.rstrip() + "\n", encoding="utf-8")
        status_var.set(f"Rule file saved · {path}")

    def load_rule_file():
        PRESET_DIR.mkdir(parents=True, exist_ok=True)
        path = filedialog.askopenfilename(
            parent=root, title="Load editable rule file", initialdir=PRESET_DIR,
            filetypes=(("Commented rule files", "*.jsonc"), ("JSON files", "*.json")))
        if not path:
            return
        source = Path(path).read_text(encoding="utf-8")
        try:
            rules = parse_rules(source)
        except ValueError as exc:
            messagebox.showerror("Rule file is invalid", str(exc), parent=root)
            return
        rules_textbox.delete("1.0", "end")
        rules_textbox.insert("1.0", source)
        state["rules"] = rules
        status_var.set(f"Rule file loaded · {Path(path).name}")

    def refresh_presets():
        PRESET_DIR.mkdir(parents=True, exist_ok=True)
        names = sorted((p.name for p in PRESET_DIR.glob("*.json")), reverse=True)
        preset_box.configure(values=names)
        if names and not preset_var.get():
            preset_var.set(names[0])

    def load_preset():
        name = preset_var.get().strip()
        path = PRESET_DIR / name
        if not name or not path.is_file() or path.parent.resolve() != PRESET_DIR.resolve():
            messagebox.showinfo("Presets", "Choose a saved preset first.", parent=root)
            return
        try:
            data = load_jsonc(path.read_text(encoding="utf-8"))
            graph_value = data["graph"]
            rules_value = data["rules"]
            if state.get("auto_id") is not None:
                root.after_cancel(state["auto_id"])
                state["auto_id"] = None
            state["run"] = None
            state["playback_graph"] = None
            state["timeline"] = []
            state["timeline_cursor"] = 0
            state["events"] = []
            event_list.delete(0, "end")
            state["graph"] = parse_graph(graph_value)
            state["rules"] = parse_rules(json.dumps(rules_value))
            graph_textbox.delete("1.0", "end")
            graph_textbox.insert("1.0", graph_value)
            rules_textbox.delete("1.0", "end")
            rules_textbox.insert("1.0", json.dumps(rules_value, indent=2))
            preset_label_var.set(data.get("label", ""))
            max_events_var.set(str(min(999999, max(1, int(data.get("max_events", 100))))))
            speed_var.set(str(data.get("playback_speed", 1.0)))
            seeds_var.set(str(data.get("batch_seeds", 8)))
            state["layout_cache"] = None
            draw_graph()
            update_summary()
            status_var.set(f"Preset loaded · {name}")
        except (OSError, ValueError, KeyError, json.JSONDecodeError) as exc:
            messagebox.showerror("Preset could not load", str(exc), parent=root)

    def reset_graph():
        if state.get("auto_id") is not None:
            root.after_cancel(state["auto_id"])
            state["auto_id"] = None
        if edit_graph():
            state["run"] = None
            state["playback_graph"] = None
            state["timeline"] = []
            state["timeline_cursor"] = 0
            state["events"] = []
            event_list.delete(0, "end")
            journal_var.set("Journal: press Start Run to begin a new recorded run")
            status_var.set("Graph reset from editor")
            update_summary()

    def active_graph():
        if state.get("run") is not None and state.get("playback_graph") is not None:
            return state["playback_graph"]
        return state["graph"]

    def append_visible_event(record: dict[str, Any], label: str | None = None):
        state["events"].append(record)
        if label is None:
            label = f"{record.get('run_id', '')} · {record.get('event_id', '')} · {record.get('event', '')}"
        event_list.insert("end", label)
        overflow = len(state["events"]) - 2500
        if overflow > 0:
            del state["events"][:overflow]
            event_list.delete(0, overflow - 1)
        event_list.yview_moveto(1.0)

    def write_gui_event(event_name: str, fields: dict[str, Any]):
        run = state.get("run")
        if run is None:
            return None
        state["ui_event_sequence"] += 1
        record = {
            "schema_version": 1, "experiment_id": run.run_id.rsplit("-run-", 1)[0],
            "run_id": run.run_id,
            "event_id": f"{run.run_id}-ui{state['ui_event_sequence']:06d}",
            "event": event_name, "caused_by": [], "rule_id": "",
            "matched_pattern": "", "graph_hash": graph_hash(active_graph()),
            "graph_delta": {}, "fields": {
                "cursor": state.get("timeline_cursor", 0),
                "timeline_tip": len(state.get("timeline", [])), **fields,
            },
        }
        with run.journal_path.open("a", encoding="utf-8") as handle:
            handle.write(json.dumps(record, separators=(",", ":"), ensure_ascii=False) + "\n")
            handle.flush()
        append_visible_event(record)
        return record

    def capture_run_record(record: dict[str, Any]):
        captured = state.get("captured_run_events")
        if captured is not None:
            captured.append(record)

    def begin_run():
        if not edit_graph() or not edit_rules():
            return
        try:
            max_events = get_max_events()
            playback_speed = get_playback_speed()
        except ValueError as exc:
            messagebox.showerror("Run settings", str(exc), parent=root)
            return
        state["run"] = None
        state["playback_graph"] = None
        state["timeline"] = []
        state["timeline_cursor"] = 0
        state["events"] = []
        state["captured_run_events"] = []
        event_list.delete(0, "end")
        run_id = "experiment-" + file_stamp() + "-run-manual"
        run_dir = RUN_DIR / run_id
        suffix = 2
        while run_dir.exists():
            run_id = f"experiment-{file_stamp()}-run-manual-{suffix}"
            run_dir = RUN_DIR / run_id
            suffix += 1
        journal = run_dir / "events.jsonl"
        state["initial_graph_hash"] = graph_hash(state["graph"])
        run = GraphRun(
            {n: set(v) for n, v in state["graph"].items()}, list(state["rules"]),
            run_id, journal, 0, "first", max_rewrites=max_events,
            run_metadata={"playback_speed": playback_speed,
                          "selected_rule_ids": [rule["id"] for rule in state["rules"]]},
            on_event=capture_run_record,
        )
        state["run"] = run
        state["playback_graph"] = {node: set(neighbors) for node, neighbors in state["graph"].items()}
        for record in state.pop("captured_run_events", []):
            append_visible_event(record)
        journal_var.set("Journal: " + str(journal))
        status_var.set("Run ready · Next Event applies one rewrite; negative speed rewinds")
        draw_graph()
        update_summary()

    def apply_graph_delta(graph: dict[str, set[str]], delta: dict[str, Any], direction: int):
        added_nodes = delta.get("added_nodes", [])
        added_edges = delta.get("added_connections", [])
        removed_edges = delta.get("removed_connections", [])
        if direction > 0:
            for node in added_nodes:
                graph.setdefault(node, set())
            for a, b in removed_edges:
                if a in graph and b in graph:
                    graph[a].discard(b)
                    graph[b].discard(a)
            for a, b in added_edges:
                graph.setdefault(a, set())
                graph.setdefault(b, set())
                graph[a].add(b)
                graph[b].add(a)
        else:
            for a, b in added_edges:
                if a in graph and b in graph:
                    graph[a].discard(b)
                    graph[b].discard(a)
            for a, b in removed_edges:
                if a in graph and b in graph:
                    graph[a].add(b)
                    graph[b].add(a)
            for node in reversed(added_nodes):
                if node in graph and not graph[node]:
                    graph.pop(node)

    def timeline_entry(record: dict[str, Any]) -> dict[str, Any]:
        delta = record.get("graph_delta", {})
        return {
            "event_id": record["event_id"], "rule_id": record.get("rule_id", ""),
            "graph_hash": record["graph_hash"],
            "delta": {"added_nodes": tuple(delta.get("added_nodes", [])),
                      "added_connections": tuple(tuple(edge) for edge in delta.get("added_connections", [])),
                      "removed_connections": tuple(tuple(edge) for edge in delta.get("removed_connections", []))},
        }

    def verify_display_hash(expected_hash: str, event_id: str, direction: int) -> bool:
        observed = graph_hash(active_graph())
        if observed == expected_hash:
            return True
        write_gui_event("gui.playback.state_mismatch", {
            "event_id": event_id, "expected_hash": expected_hash,
            "observed_hash": observed, "direction": "forward" if direction > 0 else "backward",
        })
        status_var.set("Playback stopped · graph hash did not match the recorded event")
        return False

    def step_forward():
        run = state.get("run")
        if run is None:
            begin_run()
            run = state.get("run")
            if run is None:
                return False
        cursor = state["timeline_cursor"]
        timeline = state["timeline"]
        if cursor < len(timeline):
            entry = timeline[cursor]
            apply_graph_delta(state["playback_graph"], entry["delta"], 1)
            expected = entry["graph_hash"]
            if not verify_display_hash(expected, entry["event_id"], 1):
                return False
            state["timeline_cursor"] = cursor + 1
            return True
        if run.completed:
            return False
        state["captured_run_events"] = []
        result = run.step()
        captured = state.pop("captured_run_events", [])
        if result is None:
            if not run.completed:
                state["captured_run_events"] = []
                run.finish("quiescent")
                captured.extend(state.pop("captured_run_events", []))
            for record in captured:
                append_visible_event(record)
            return False
        rewrite_record = next((record for record in captured if record.get("event") == "rule.applied"), None)
        if rewrite_record is None:
            status_var.set("Run stopped · rewrite event was missing from the journal callback")
            return False
        apply_graph_delta(state["playback_graph"], rewrite_record.get("graph_delta", {}), 1)
        entry = timeline_entry(rewrite_record)
        timeline.append(entry)
        state["timeline_cursor"] = len(timeline)
        for record in captured:
            append_visible_event(record)
        if not verify_display_hash(entry["graph_hash"], entry["event_id"], 1):
            return False
        if run.rewrite_count >= run.max_rewrites and not run.completed:
            state["captured_run_events"] = []
            run.finish("max_rewrites")
            for record in state.pop("captured_run_events", []):
                append_visible_event(record)
        return True

    def step_backward():
        cursor = state.get("timeline_cursor", 0)
        if cursor <= 0:
            return False
        entry = state["timeline"][cursor - 1]
        apply_graph_delta(state["playback_graph"], entry["delta"], -1)
        expected = state["timeline"][cursor - 2]["graph_hash"] if cursor > 1 else state["initial_graph_hash"]
        if not verify_display_hash(expected, entry["event_id"], -1):
            return False
        state["timeline_cursor"] = cursor - 1
        return True

    def render_playback():
        state["layout_cache"] = None
        draw_graph()
        update_summary()

    def log_cursor_move(from_cursor: int, direction: int, count: int, elapsed_ms: float = 0.0):
        to_cursor = state["timeline_cursor"]
        if to_cursor == from_cursor:
            return
        moved = state["timeline"][from_cursor:to_cursor] if direction > 0 else state["timeline"][to_cursor:from_cursor]
        fields = {"from_cursor": from_cursor, "to_cursor": to_cursor,
                  "direction": "forward" if direction > 0 else "backward",
                  "rewrite_count": count, "state_hash": graph_hash(active_graph()),
                  "first_event_id": moved[0]["event_id"] if moved else None,
                  "last_event_id": moved[-1]["event_id"] if moved else None}
        write_gui_event("gui.playback.cursor_moved", fields)
        if direction > 0:
            write_gui_event("gui.run.progress", {
                **fields, "elapsed_ms": round(elapsed_ms, 3),
                "events_per_second": round(count * 1000.0 / elapsed_ms, 3) if elapsed_ms > 0 else None,
                "graph_hash": graph_hash(active_graph()),
            })

    def do_step():
        run = state.get("run")
        if run is None and get_playback_speed() < 0:
            begin_run()
            status_var.set("At initial graph · no earlier event to play")
            return
        before = state.get("timeline_cursor", 0)
        if step_forward():
            log_cursor_move(before, 1, state["timeline_cursor"] - before)
            render_playback()
            entry = state["timeline"][state["timeline_cursor"] - 1]
            status_var.set(f"Event {state['timeline_cursor']}/{len(state['timeline'])} · {entry['rule_id']} · press Run / Pause")
        else:
            run = state.get("run")
            if run and run.completed:
                stop = "maximum rewrite limit" if run.rewrite_count >= run.max_rewrites else "no matching rule"
                status_var.set(f"Run stopped · {stop} · {state['timeline_cursor']} events recorded")

    def previous_event():
        before = state.get("timeline_cursor", 0)
        if not step_backward():
            status_var.set("At initial graph · no earlier event to play")
            return
        log_cursor_move(before, -1, before - state["timeline_cursor"])
        render_playback()
        status_var.set(f"Rewound to event {state['timeline_cursor']}/{len(state['timeline'])}")

    def single_step():
        try:
            speed = get_playback_speed()
        except ValueError as exc:
            messagebox.showerror("Run speed", str(exc), parent=root)
            return
        if speed < 0:
            previous_event()
        else:
            do_step()

    def auto_run():
        if state.get("auto_id") is not None:
            root.after_cancel(state["auto_id"])
            state["auto_id"] = None
            write_gui_event("gui.playback.paused", {"reason": "user_toggle"})
            status_var.set(f"Paused · event {state.get('timeline_cursor', 0)}/{len(state.get('timeline', []))}")
            return
        try:
            speed = get_playback_speed()
        except ValueError as exc:
            messagebox.showerror("Run speed", str(exc), parent=root)
            return
        if speed == 0:
            write_gui_event("gui.playback.paused", {"reason": "rate_zero"})
            status_var.set("Paused · speed is 0")
            return
        if state.get("run") is None:
            begin_run()
        if state.get("run") is None:
            return
        state["rate_credit"] = 0.0
        state["rate_direction"] = 1 if speed > 0 else -1

        def schedule(delay_ms: int, accumulate: bool):
            if state.get("auto_id") is None:
                state["auto_id"] = root.after(delay_ms, lambda: pump(accumulate))

        def pump(accumulate: bool):
            state["auto_id"] = None
            try:
                current_speed = get_playback_speed()
            except ValueError as exc:
                status_var.set("Paused · " + str(exc))
                return
            if current_speed == 0:
                write_gui_event("gui.playback.paused", {"reason": "rate_zero"})
                status_var.set("Paused · speed is 0")
                return
            direction = 1 if current_speed > 0 else -1
            if direction != state["rate_direction"]:
                state["rate_direction"] = direction
                state["rate_credit"] = 0.0
            if accumulate:
                state["rate_credit"] += abs(current_speed)
            due = int(state["rate_credit"])
            if due < 1:
                schedule(400, True)
                return
            before = state["timeline_cursor"]
            count = min(due, 100)
            started = time.perf_counter()
            moved = 0
            for _ in range(count):
                advanced = step_forward() if direction > 0 else step_backward()
                if not advanced:
                    break
                moved += 1
            elapsed_ms = (time.perf_counter() - started) * 1000.0
            state["rate_credit"] = max(0.0, state["rate_credit"] - moved)
            if moved:
                log_cursor_move(before, direction, moved, elapsed_ms)
                render_playback()
                label = "forward" if direction > 0 else "backward"
                status_var.set(f"Playback {label} · {state['timeline_cursor']}/{len(state['timeline'])} · {current_speed:g}×")
            if moved < 1:
                reason = "initial graph" if direction < 0 else "run complete"
                status_var.set(f"Playback stopped · {reason} · event {state['timeline_cursor']}")
                return
            if state["rate_credit"] >= 1:
                schedule(1, False)
            else:
                schedule(400, True)

        schedule(0, True)

    def run_batch_gui():
        if not edit_graph() or not edit_rules():
            return
        if state["batch_thread"] and state["batch_thread"].is_alive():
            status_var.set("A batch is already running")
            return
        count = get_seed_count()
        try:
            max_events = get_max_events()
        except ValueError as exc:
            messagebox.showerror("Batch settings", str(exc), parent=root)
            return
        graph_source = graph_text(state["graph"])
        rules_value = list(state["rules"])
        batch_root = RUN_DIR / ("batch-" + file_stamp())
        batch_var.set("Batch running…")
        status_var.set(f"Running rule variants × {count} seeds in background")
        def worker():
            try:
                manifest = {"graph": graph_source, "rules": rules_value,
                            "seeds": list(range(count)), "max_events": max_events}
                temp = batch_root / "manifest.json"
                temp.parent.mkdir(parents=True, exist_ok=True)
                temp.write_text(json.dumps(manifest, indent=2) + "\n", encoding="utf-8")
                def report_event(record):
                    state["batch_queue"].put(("event", record, str(batch_root)))
                results = run_batch(temp, batch_root, on_event=report_event)
                state["batch_queue"].put(("done", results, str(batch_root)))
            except Exception as exc:  # surfaced in the GUI and preserved in the runner output
                state["batch_queue"].put(("error", str(exc), str(batch_root)))
        state["batch_thread"] = threading.Thread(target=worker, name="graph-toy-batch", daemon=True)
        state["batch_thread"].start()

    def run_rule_sweep_gui():
        if state["batch_thread"] and state["batch_thread"].is_alive():
            status_var.set("A batch is already running")
            return
        try:
            packs, seeds, max_events = get_sweep_settings()
        except ValueError as exc:
            messagebox.showerror("Sweep settings", str(exc), parent=root)
            return
        batch_var.set("Random sweep running…")
        status_var.set(f"Sampling {packs} rule packs × {seeds} seeds × 2 start assumptions")
        def worker():
            try:
                def report_event(record):
                    # The full stream is in each journal; sample rewrite chatter in the GUI feed.
                    fields = record.get("fields", {})
                    if (record.get("event") == "rule.applied" and
                            fields.get("event_number_for_display", 0) % 10 != 0):
                        return
                    state["batch_queue"].put(("event", record, "random-rule-sweep"))
                result = run_random_rule_sweep(
                    pack_count=packs, seed_count=seeds, max_rewrites=max_events,
                    on_event=report_event)
                state["batch_queue"].put(("sweep_done", result, result["summary"]))
            except Exception as exc:
                state["batch_queue"].put(("error", str(exc), "random-rule-sweep"))
        state["batch_thread"] = threading.Thread(target=worker, name="graph-toy-rule-sweep", daemon=True)
        state["batch_thread"].start()

    def poll_batch():
        for _ in range(512):
            try:
                kind, payload, location = state["batch_queue"].get_nowait()
            except Empty:
                break
            if kind == "sweep_done":
                result = payload
                batch_var.set(f"Rule sweep complete · {result['run_count']} runs")
                status_var.set("Random rule sweep finished · graph layout is only a display")
                journal_var.set("Sweep manifest: " + result["manifest"])
                window = state.get("sweep_window")
                if window is not None and window.winfo_exists():
                    window.destroy()
                window = tk.Toplevel(root)
                state["sweep_window"] = window
                window.title("Random Local Rule Sweep Results")
                window.geometry("900x680")
                result_text = tk.Text(window, wrap="word", font=("Consolas", 10), padx=14, pady=12)
                result_text.pack(fill="both", expand=True)
                result_text.insert("1.0", format_rule_sweep_result(result))
                result_text.configure(state="disabled")
                ttk.Button(window, text="Close", command=window.destroy).pack(pady=(0, 10))
                for row in result["runs"]:
                    event_list.insert("end", f"sweep · {row['run_id']} · {row['stop_reason']} · {row['final_profile']['motif_counts']}")
                event_list.yview_moveto(1.0)
            elif kind == "done":
                batch_var.set(f"Batch complete · {len(payload)} runs")
                status_var.set(f"Batch saved · {location}")
                for row in payload:
                    event = {"event": "run.summary", "run_id": row["run_id"],
                             "fields": row}
                    append_visible_event(event, f"batch · {row['run_id']} · patterns {row['pattern_counts']}")
            elif kind == "event":
                record = payload
                append_visible_event(record)
                status_var.set(f"Live batch · {record['run_id']} · {record['event']}")
            else:
                batch_var.set("Batch failed")
                status_var.set("Batch error · " + payload)
        if event_list.size():
            event_list.yview_moveto(1.0)
        root.after(200, poll_batch)

    def save_script_manifest():
        if not edit_graph() or not edit_rules():
            return
        try:
            max_events = get_max_events()
            playback_speed = get_playback_speed()
        except ValueError as exc:
            messagebox.showerror("Manifest settings", str(exc), parent=root)
            return
        PRESET_DIR.mkdir(parents=True, exist_ok=True)
        path = PRESET_DIR / (file_stamp() + "-batch-manifest.json")
        manifest = {"graph": graph_text(state["graph"]), "rules": state["rules"],
                    "seeds": list(range(get_seed_count())), "max_events": max_events,
                    "playback_speed": playback_speed}
        path.write_text(json.dumps(manifest, indent=2) + "\n", encoding="utf-8")
        status_var.set(f"Batch manifest saved · {path}")

    def run_geometry_calibration_gui():
        status_var.set("Measuring hidden 2D and 3D controls from connections only…")
        root.update_idletasks()
        try:
            result = run_geometry_calibration()
            state["geometry_result"] = result
            for line in Path(result["journal"]).read_text(encoding="utf-8").splitlines():
                event = json.loads(line)
                append_visible_event(event)
            event_list.yview_moveto(1.0)
            geometry_status_var.set(
                f"{result['decision'].upper()} · 2D {result['means']['2']:.2f} · 3D {result['means']['3']:.2f}"
            )
            status_var.set("Control calibration finished · graph and rewrite rules were not changed")
            journal_var.set("Geometry journal: " + result["journal"])
            batch_var.set("Geometry summary: " + result["summary"])
            update_summary()

            window = state.get("geometry_window")
            if window is not None and window.winfo_exists():
                window.destroy()
            window = tk.Toplevel(root)
            state["geometry_window"] = window
            window.title("Hidden 2D vs 3D Geometry Calibration")
            window.geometry("900x650")
            result_text = tk.Text(window, wrap="word", font=("Consolas", 10), padx=14, pady=12)
            result_text.pack(fill="both", expand=True)
            result_text.insert("1.0", format_geometry_result(result))
            result_text.configure(state="disabled")
            ttk.Button(window, text="Close", command=window.destroy).pack(pady=(0, 10))
        except Exception as exc:
            status_var.set("Geometry calibration failed · " + str(exc))
            messagebox.showerror("Geometry calibration", str(exc), parent=root)

    ttk.Button(experiment_bar, text="Run 2D vs 3D Calibration", command=run_geometry_calibration_gui).pack(side="left", padx=4)
    ttk.Button(experiment_bar, text="Run Random Rule Sweep", command=run_rule_sweep_gui).pack(side="left", padx=4)

    ttk.Button(actions, text="Apply Edits", command=lambda: (edit_graph(), edit_rules())).pack(side="left", padx=3)
    ttk.Button(actions, text="Start Run", command=begin_run).pack(side="left", padx=3)
    ttk.Button(actions, text="Step Event", command=single_step).pack(side="left", padx=3)
    ttk.Button(actions, text="Run / Pause", command=auto_run).pack(side="left", padx=3)
    ttk.Button(actions, text="Run Batch", command=run_batch_gui).pack(side="left", padx=3)
    ttk.Button(actions, text="Load Rule File", command=load_rule_file).pack(side="left", padx=3)
    ttk.Button(actions, text="Save Rule File", command=save_rule_file).pack(side="left", padx=3)
    ttk.Button(actions, text="Reset Graph", command=reset_graph).pack(side="left", padx=3)
    ttk.Button(actions, text="Save Preset", command=save_preset).pack(side="left", padx=(16, 3))
    preset_var = tk.StringVar()
    preset_box = ttk.Combobox(actions, textvariable=preset_var, width=31, state="readonly")
    preset_box.pack(side="left", padx=3)
    ttk.Button(actions, text="Load", command=load_preset).pack(side="left", padx=3)
    ttk.Button(actions, text="Save Batch Script", command=save_script_manifest).pack(side="left", padx=3)

    def update_summary():
        graph = active_graph()
        counts = pattern_counts(graph)
        content = [f"Nodes: {len(graph)}", f"Connections: {len(list_edges(graph))}",
                   f"Connected components: {graph_components(graph)}", "", "Graph motifs (counts):"]
        content.extend(f"  {key}: {value}" for key, value in counts.items() if key not in ("node_count", "edge"))
        content.append(f"  edges: {counts['edge']}")
        content.extend(["", "World model: adjacency only", "No node positions or fields."])
        result = state.get("geometry_result")
        if result:
            content.extend(["", "Geometry calibration:",
                            f"  status: {result['decision']}",
                            f"  2D control: {result['means']['2']:.2f} (known 2)",
                            f"  3D control: {result['means']['3']:.2f} (known 3)"])
        summary_text.configure(state="normal")
        summary_text.delete("1.0", "end")
        summary_text.insert("1.0", "\n".join(content))
        summary_text.configure(state="disabled")

    def show_event_detail(_event=None):
        selection = event_list.curselection()
        detail_text.configure(state="normal")
        detail_text.delete("1.0", "end")
        if selection and selection[0] < len(state["events"]):
            detail_text.insert("1.0", json.dumps(state["events"][selection[0]], indent=2))
        detail_text.configure(state="disabled")

    def draw_graph():
        graph = active_graph()
        canvas.delete("all")
        width = max(100, canvas.winfo_width())
        height = max(100, canvas.winfo_height())
        nodes = sorted(graph)
        if not nodes:
            return
        cx, cy = width / 2, height / 2
        radius = max(40, min(width, height) * 0.34)
        if state["view"] == "2D":
            positions = {node: (cx + radius * math.cos(2 * math.pi * i / len(nodes) - math.pi / 2),
                                cy + radius * math.sin(2 * math.pi * i / len(nodes) - math.pi / 2))
                         for i, node in enumerate(nodes)}
        else:
            positions = layout3d(graph)
            yaw, pitch = state.get("rotation", (0.45, 0.28))
            projected = {}
            for node, (x, y, z) in positions.items():
                x1 = x * math.cos(yaw) - z * math.sin(yaw)
                z1 = x * math.sin(yaw) + z * math.cos(yaw)
                y1 = y * math.cos(pitch) - z1 * math.sin(pitch)
                scale = radius / (2.2 + (z1 * math.cos(pitch) + y * math.sin(pitch)) * 0.25)
                projected[node] = (cx + x1 * scale, cy + y1 * scale)
            positions = projected
        for a, b in list_edges(graph):
            x1, y1 = positions[a]
            x2, y2 = positions[b]
            canvas.create_line(x1, y1, x2, y2, fill="#516071", width=2)
        for node, (x, y) in positions.items():
            canvas.create_oval(x - 18, y - 18, x + 18, y + 18, fill="#1d716b",
                               outline=accent, width=2)
            canvas.create_text(x, y, text=node, fill="white", font=("Segoe UI", 10, "bold"))
        canvas.create_text(12, 12, anchor="nw", text=f"{state['view']} DISPLAY LAYOUT · not graph data",
                           fill=accent, font=("Segoe UI", 9, "bold"))

    def rotate_view(event):
        previous = state.get("drag")
        if previous and state["view"] == "3D":
            dx, dy = event.x - previous[0], event.y - previous[1]
            yaw, pitch = state.get("rotation", (0.45, 0.28))
            state["rotation"] = (yaw + dx * 0.008, max(-1.4, min(1.4, pitch + dy * 0.008)))
            draw_graph()
        state["drag"] = (event.x, event.y)

    def layout3d(graph):
        # Temporary deterministic display layout; never written into graph or presets.
        nodes = sorted(graph)
        count = len(nodes)
        positions = {}
        for i, node in enumerate(nodes):
            digest = hashlib.sha256(node.encode()).digest()
            u = int.from_bytes(digest[:4], "big") / 2**32
            v = int.from_bytes(digest[4:8], "big") / 2**32
            z = 2 * u - 1
            angle = 2 * math.pi * v
            radial = math.sqrt(max(0.0, 1 - z * z))
            positions[node] = [radial * math.cos(angle), radial * math.sin(angle), z]
        # A few force-layout passes use only graph adjacency; these are view coordinates.
        for _ in range(28):
            delta = {n: [0.0, 0.0, 0.0] for n in nodes}
            for i, a in enumerate(nodes):
                for b in nodes[i + 1:]:
                    d = [positions[a][k] - positions[b][k] for k in range(3)]
                    dist2 = max(0.01, sum(x * x for x in d))
                    force = 0.035 / dist2
                    for k in range(3):
                        delta[a][k] += d[k] * force
                        delta[b][k] -= d[k] * force
            for a, b in list_edges(graph):
                d = [positions[a][k] - positions[b][k] for k in range(3)]
                dist = max(0.001, math.sqrt(sum(x * x for x in d)))
                force = (dist - 0.9) * 0.035 / dist
                for k in range(3):
                    delta[a][k] -= d[k] * force
                    delta[b][k] += d[k] * force
            for node in nodes:
                for k in range(3):
                    positions[node][k] += max(-0.08, min(0.08, delta[node][k]))
        return {node: tuple(value) for node, value in positions.items()}

    # Bind callbacks after their definitions; screen layout remains presentation-only.
    canvas.bind("<ButtonPress-1>", lambda e: state.update(drag=(e.x, e.y)))
    canvas.bind("<B1-Motion>", rotate_view)
    event_list.bind("<<ListboxSelect>>", show_event_detail)
    state["last_logged_speed"] = get_playback_speed()

    def on_speed_changed(*_args):
        try:
            new_speed = get_playback_speed()
        except ValueError:
            return
        old_speed = state.get("last_logged_speed", new_speed)
        if new_speed != old_speed:
            state["last_logged_speed"] = new_speed
            write_gui_event("gui.playback.rate_changed", {
                "old_rate": old_speed, "new_rate": new_speed,
                "unit": "multiplier_of_400ms_cadence",
            })

    speed_var.trace_add("write", on_speed_changed)
    refresh_presets()
    update_summary()
    draw_graph()
    root.after(200, poll_batch)
    root.mainloop()


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description="Nodes & Connections graph-only experiment toy")
    parser.add_argument("--gui", action="store_true", help="open the interactive Tk window")
    parser.add_argument("--headless", action="store_true", help="run without opening a window")
    parser.add_argument("--batch", type=Path, help="JSON experiment batch manifest")
    parser.add_argument("--geometry-calibration", action="store_true",
                        help="measure hidden 2D and 3D control graphs using adjacency only")
    parser.add_argument("--random-rule-sweep", action="store_true",
                        help="sample reproducible local rule packs and measure graph-only outcomes")
    parser.add_argument("--sweep-manifest", type=Path,
                        help="replay an editable JSONC rule-sweep manifest")
    parser.add_argument("--packs", type=int, default=8, help="random rule packs to sample")
    parser.add_argument("--seeds", type=int, default=4, help="independent run seeds per pack")
    parser.add_argument("--events", type=int, default=100, help="maximum rewrites per run")
    parser.add_argument("--seed", type=int, help="pack-selection seed; recorded for replay")
    parser.add_argument("--output", type=Path, default=RUN_DIR, help="directory for run journals")
    args = parser.parse_args(argv)
    if args.geometry_calibration:
        result = run_geometry_calibration(args.output)
        print(format_geometry_result(result), flush=True)
        return 0 if result["decision"] == "calibrated" else 2
    if args.random_rule_sweep or args.sweep_manifest:
        result = run_random_rule_sweep(
            output_root=args.output, pack_count=args.packs, seed_count=args.seeds,
            max_rewrites=args.events, pack_seed=args.seed,
            manifest_path=args.sweep_manifest)
        print(format_rule_sweep_result(result), flush=True)
        return 0 if result["status"] == "completed" else 2
    if args.batch:
        run_batch(args.batch, args.output)
        return 0
    if args.gui or not args.headless:
        try:
            make_gui()
        except Exception as exc:
            print(f"Could not start GUI: {exc}", file=sys.stderr)
            return 1
        return 0
    parser.print_help()
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
