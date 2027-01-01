#!/usr/bin/env python3
"""Measure TDM NPC spacing, route diversity and stuck counters from server journals.

Reads every events*.jsonl in a run's server instance directory. Positions come
from npc.move-input.applied; nearest-neighbor samples update each actor's last
known position when its position event arrives. Route cells use 4 m XY buckets
from npc.goal-changed goal positions and npc.nav.result destinations.
"""
from __future__ import annotations

import argparse
import collections
import json
import math
import pathlib
import statistics
import sys


def json_events(path: pathlib.Path):
    with path.open(encoding="utf-8", errors="replace") as handle:
        for line in handle:
            try:
                yield json.loads(line)
            except json.JSONDecodeError:
                continue


def event_files(server_dir: pathlib.Path):
    files = sorted(server_dir.glob("events*.jsonl"))
    keyed = []
    for path in files:
        first_wall = ""
        for event in json_events(path):
            first_wall = event.get("wall_time", "")
            break
        keyed.append((first_wall, path.name, path))
    return [item[2] for item in sorted(keyed)]


def analyze(server_dir: pathlib.Path, tick_limit: int | None = None):
    positions_by_tick = collections.defaultdict(dict)
    goal_cells = collections.defaultdict(set)
    nav_cells = collections.defaultdict(set)
    stuck = collections.Counter()
    stuck_displacements = []
    corner = collections.Counter()
    progress_failed = collections.Counter()
    stuck_recovery = collections.Counter()
    detours = collections.Counter()
    counts = collections.Counter()
    map_active = []
    map_starts = []
    map_loaded = []
    swaps = []
    max_tick = 0

    for path in event_files(server_dir):
        for event in json_events(path):
            name = event.get("event", "")
            fields = event.get("fields") or {}
            tick = event.get("tick", 0)
            if tick_limit is not None and tick > tick_limit:
                continue
            max_tick = max(max_tick, tick)
            counts[name] += 1

            position_field = {
                "npc.move-input.applied": "pos",
                "npc.nav.result": "source",
                "npc.goal-changed": "pos",
                "npc.target-changed": "pos",
                "npc.utility-decision": "position",
                "npc.attack-gate": "pos",
            }.get(name)
            if position_field:
                actor = fields.get("actor")
                pos = fields.get(position_field)
                if actor is not None and isinstance(pos, list) and len(pos) == 3:
                    positions_by_tick[tick][actor] = tuple(pos)

            if name == "npc.goal-changed":
                pos = fields.get("goal_pos")
                if isinstance(pos, list) and len(pos) >= 2:
                    goal_cells[fields.get("actor")].add((round(pos[0] / 4.0), round(pos[1] / 4.0)))
            elif name == "npc.nav.result" and fields.get("success"):
                pos = fields.get("destination")
                if isinstance(pos, list) and len(pos) >= 2:
                    nav_cells[fields.get("actor")].add((round(pos[0] / 4.0), round(pos[1] / 4.0)))
            elif name == "npc.stuck-episode":
                stuck[fields.get("actor")] += 1
                displacement = fields.get("net_displacement")
                if isinstance(displacement, (int, float)):
                    stuck_displacements.append(float(displacement))
            elif name == "npc.corner-stuck":
                corner[fields.get("actor")] += 1
            elif name == "npc.movement-progress-failed":
                progress_failed[fields.get("actor")] += 1
            elif name == "npc.stuck-recovery":
                stuck_recovery[fields.get("actor")] += 1
            elif name == "luau.script.print":
                message = fields.get("message") or ""
                if message.startswith("TDM NPC detour actor="):
                    try:
                        actor = int(message.split("actor=", 1)[1].split()[0])
                    except (IndexError, ValueError):
                        actor = -1
                    detours[actor] += 1
            elif name == "network.mode.active" and fields.get("map"):
                map_active.append(fields.get("map"))
            elif name == "network.mode.start" and fields.get("map"):
                map_starts.append(fields.get("map"))
            elif name == "map.server-load-success" and fields.get("requested_path"):
                map_loaded.append(fields.get("requested_path"))
            elif name == "map.swap.applied":
                swaps.append(fields.get("map"))

    last_positions = {}
    nearest = []
    overlap_samples = 0
    sample_count = 0
    for tick in sorted(positions_by_tick):
        current = positions_by_tick[tick]
        last_positions.update(current)
        for actor, pos in current.items():
            nearest_distance = None
            for other, other_pos in last_positions.items():
                if other == actor:
                    continue
                distance = math.dist(pos, other_pos)
                if nearest_distance is None or distance < nearest_distance:
                    nearest_distance = distance
            if nearest_distance is not None:
                nearest.append(nearest_distance)
                sample_count += 1
                if nearest_distance < 1.2:
                    overlap_samples += 1

    def percentile(values, fraction):
        if not values:
            return None
        ordered = sorted(values)
        index = min(len(ordered) - 1, int(len(ordered) * fraction))
        return round(ordered[index], 3)

    def actor_map(counter):
        return {str(k): v for k, v in sorted(counter.items(), key=lambda item: str(item[0]))}

    return {
        "server_directory": str(server_dir),
        "max_tick": max_tick,
        "maps_active_last": (map_starts[-1] if map_starts else
                             (map_active[-1] if map_active else None)),
        "maps_active_distinct": sorted(set(map_starts + map_active)),
        "maps_loaded": map_loaded,
        "map_swaps": swaps,
        "event_counts": {
            "npc_move_input_applied": counts["npc.move-input.applied"],
            "npc_stuck_episode": counts["npc.stuck-episode"],
            "npc_corner_stuck": counts["npc.corner-stuck"],
            "npc_progress_failed": counts["npc.movement-progress-failed"],
            "npc_stuck_recovery": counts["npc.stuck-recovery"],
            "luau_script_print_detour": sum(detours.values()),
        },
        "spacing": {
            "samples": sample_count,
            "nearest_p01_m": percentile(nearest, 0.01),
            "nearest_p05_m": percentile(nearest, 0.05),
            "nearest_median_m": round(statistics.median(nearest), 3) if nearest else None,
            "nearest_min_m": percentile(nearest, 0.0),
            "samples_below_1_2m": overlap_samples,
        },
        "stuck": {
            "episode": actor_map(stuck),
            "episode_total": sum(stuck.values()),
            "episode_net_displacement_median_m": round(statistics.median(stuck_displacements), 3) if stuck_displacements else None,
            "episode_net_displacement_p10_m": percentile(stuck_displacements, 0.10),
            "episode_net_displacement_below_2m": sum(1 for value in stuck_displacements if value < 2.0),
            "corner": actor_map(corner),
            "corner_total": sum(corner.values()),
            "progress_failed": actor_map(progress_failed),
            "progress_failed_total": sum(progress_failed.values()),
            "recovery": actor_map(stuck_recovery),
            "recovery_total": sum(stuck_recovery.values()),
            "script_detours": actor_map(detours),
            "script_detours_total": sum(detours.values()),
        },
        "routes": {
            "goal_cells_4m_per_actor": {str(k): len(v) for k, v in sorted(goal_cells.items(), key=lambda item: str(item[0]))},
            "goal_cells_4m_distinct": len(set().union(*goal_cells.values())) if goal_cells else 0,
            "nav_cells_4m_per_actor": {str(k): len(v) for k, v in sorted(nav_cells.items(), key=lambda item: str(item[0]))},
            "nav_cells_4m_distinct": len(set().union(*nav_cells.values())) if nav_cells else 0,
        },
    }


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("run_dir", help="isolated run directory (contains server-01) or server-01 itself")
    parser.add_argument("--server-instance", default="server-01")
    parser.add_argument("--max-tick", type=int, default=None,
                        help="ignore events after this server tick for equal-window comparison")
    parser.add_argument("--json-out")
    args = parser.parse_args()
    run_dir = pathlib.Path(args.run_dir)
    server_dir = run_dir if run_dir.name.startswith("server-") else run_dir / args.server_instance
    if not server_dir.is_dir():
        parser.error(f"server journal directory not found: {server_dir}")
    report = analyze(server_dir, args.max_tick)
    text = json.dumps(report, indent=2, sort_keys=True)
    if args.json_out:
        out = pathlib.Path(args.json_out)
        out.parent.mkdir(parents=True, exist_ok=True)
        out.write_text(text + "\n", encoding="utf-8")
    print(text)
    return 0


if __name__ == "__main__":
    sys.exit(main())
