#!/usr/bin/env python3
"""Read-only RL physics timeline from a MiMITA run journal.

Usage:
  python devscripts/rl-events.py <run-id|run-dir|events.jsonl>            # timeline
  python devscripts/rl-events.py <run> --counts                           # event counts
  python devscripts/rl-events.py <run> --events arena.ball.contact        # filter
  python devscripts/rl-events.py <run> --tail 50                          # last N
  python devscripts/rl-events.py <run> --json                             # raw rows

The script never edits a journal, never starts/stops a process, and never
claims runtime proof. It only makes the existing events readable.
"""

from __future__ import annotations

import argparse
import json
import os
import sys
from collections import Counter
from pathlib import Path

DEFAULT_EVENTS = {
    "vehicle.contact.first",
    "vehicle.contact.manifold",
    "vehicle.wheel.visual",
    "vehicle.grounded",
    "vehicle.velocity.drop",
    "vehicle.rest.edge",
    "vehicle.rest",
    "vehicle.special_case",
    "vehicle.flip.available",
    "vehicle.flip.used",
    "vehicle.flip.reset",
    "vehicle.flip",
    "vehicle.dodge",
    "vehicle.landing",
    "vehicle.landing.edge",
    "vehicle.powerslide",
    "vehicle.jump",
    "vehicle.jump.hold",
    "vehicle.flip.cancel",
    "vehicle.stick",
    "vehicle.wall.gap",
    "vehicle.wheel.loss",
    "vehicle.camera.follow",
    "vehicle.camera.state",
    "vehicle.ballpass.request",
    "arena.ball.pair",
    "arena.ball.dribble",
    "arena.ball.contact",
    "arena.ball.roll",
    "arena.ball.pass",
    "arena.ball.pass.predict",
    "arena.ball.pass.ack",
    "arena.ball.soft_correct",
    "arena.ball.hard_resync",
    "arena.ball.handoff",
    "physics.ball.world",
    "physics.ball.pair",
    "physics.chassis.sweep",
    "physics.advance_kinematics",
    "arena.ball.goal_tint",
    "arena.air_dribble.request",
    "arena.air_dribble.setup",
    "vehicle.seat.policy",
    "arena.ball.reset",
    "physics.summary",
}

KEY_FIELDS = [
    "source",
    "tick",
    "network_tick",
    "request_tick",
    "first_part",
    "first_wheel",
    "wheel_index",
    "wheel_mask",
    "wheels_contact",
    "on_ground",
    "supported",
    "surface",
    "contact_part",
    "normal",
    "contact_point",
    "contact_local_m",
    "position",
    "velocity",
    "velocity_before",
    "velocity_after",
    "car_velocity_before",
    "ball_velocity_before",
    "ball_velocity_after",
    "speed_mps",
    "speed_before",
    "speed_after",
    "normal_speed",
    "gap_m",
    "omega_r_over_v",
    "angular_speed_rad_s",
    "visual_clearance_m",
    "visual_contact_distance_m",
    "suspension_length_m",
    "collision_radius_m",
    "ray_hit",
    "color",
    "sound",
    "client_predicted",
    "server_simulated",
    "car_vehicle_chassis",
    "car_ball_collision_owner",
    "request_car_position",
    "request_car_velocity",
    "server_car_position",
    "server_car_velocity",
    "distance_m",
    "target",
    "reason",
]


def find_run_root(value: str) -> Path:
    path = Path(value)
    if path.is_file():
        return path
    if path.is_dir():
        return path
    # Run id: logs/<date>/<run-id>
    candidates = list(Path("logs").glob(f"*/{value}"))
    if not candidates:
        candidates = list(Path("logs").glob(f"*/{value}*"))
    if not candidates:
        raise SystemExit(f"run not found: {value}")
    return candidates[0]


def journal_files(root: Path) -> list[Path]:
    if root.is_file():
        return [root]
    files: list[Path] = []
    for role in ("server-01", "client-01", "client-02"):
        role_dir = root / role
        if not role_dir.is_dir():
            continue
        files.extend(sorted(role_dir.glob("events*.jsonl"),
                            key=lambda p: p.name))
    if not files:
        files = sorted(root.glob("**/events*.jsonl"))
    return files


def field_summary(fields: dict) -> str:
    parts = []
    for key in KEY_FIELDS:
        if key not in fields:
            continue
        value = fields[key]
        if isinstance(value, float):
            text = f"{value:.3f}"
        elif isinstance(value, list):
            text = "[" + ",".join(
                f"{v:.3f}" if isinstance(v, float) else str(v) for v in value
            ) + "]"
        else:
            text = str(value)
        parts.append(f"{key}={text}")
    return " ".join(parts)


def iter_events(files: list[Path]):
    for path in files:
        try:
            with path.open("r", encoding="utf-8", errors="replace") as handle:
                for line in handle:
                    line = line.strip()
                    if not line.startswith("{"):
                        continue
                    try:
                        row = json.loads(line)
                    except json.JSONDecodeError:
                        continue
                    yield path, row
        except OSError as exc:
            print(f"[rl-events] cannot read {path}: {exc}", file=sys.stderr)


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("run", help="run id, run directory, or events.jsonl")
    parser.add_argument("--events", default="",
                        help="comma-separated event names (default: RL set)")
    parser.add_argument("--counts", action="store_true",
                        help="print event counts instead of a timeline")
    parser.add_argument("--tail", type=int, default=0,
                        help="only the last N matching rows")
    parser.add_argument("--limit", type=int, default=0,
                        help="stop after N matching rows")
    parser.add_argument("--json", action="store_true", help="print raw JSON rows")
    args = parser.parse_args()

    requested = (
        {name.strip() for name in args.events.split(",") if name.strip()}
        if args.events
        else DEFAULT_EVENTS
    )
    root = find_run_root(args.run)
    files = journal_files(root)
    if not files:
        raise SystemExit(f"no events*.jsonl under {root}")

    counts: Counter[str] = Counter()
    rows: list[tuple[Path, dict]] = []
    for path, row in iter_events(files):
        event = row.get("event", "")
        if event not in requested:
            continue
        counts[event] += 1
        rows.append((path, row))
        if args.limit and len(rows) >= args.limit:
            break

    if args.counts:
        for event, count in sorted(counts.items()):
            print(f"{count:8d}  {event}")
        print(f"\nfiles: {len(files)}  matched: {sum(counts.values())}")
        return 0

    if args.tail and len(rows) > args.tail:
        rows = rows[-args.tail:]

    for path, row in rows:
        if args.json:
            print(json.dumps(row, separators=(",", ":")))
            continue
        fields = row.get("fields") or {}
        t = row.get("t", 0.0)
        instance = row.get("instance_id", path.parent.name)
        event = row.get("event", "?")
        print(f"{t:10.3f}  {instance:10s}  {event:28s}  "
              f"{field_summary(fields)}")

    print(f"\nfiles: {len(files)}  matched: {sum(counts.values())}  "
          f"shown: {len(rows)}", file=sys.stderr)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
