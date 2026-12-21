#!/usr/bin/env python3
"""Soak/measurement helper for Payload Luau nav slice (issue-676d43d88c5a)."""
from __future__ import annotations

import argparse
import collections
import json
import math
import subprocess
import sys
import time
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import payload_luau_nav_driver as drv

ROOT = drv.ROOT


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--build-id", required=True)
    ap.add_argument("--game-generation", type=int, required=True)
    ap.add_argument("--seconds", type=int, default=75)
    args = ap.parse_args()
    v1 = drv.load_policy()
    drv.install_project(v1)
    cmd = [
        sys.executable, str(ROOT / "devscripts" / "dev-loop.py"),
        "--start-test-run", "--test-profile", "payload-luau-proof",
        "--test-launch-mode", "33", "--test-map", "mimita-pipes",
        "--test-headless", "--test-build-id", args.build_id,
        "--test-game-generation", str(args.game_generation), "--json",
    ]
    proc = subprocess.run(cmd, cwd=ROOT, capture_output=True, text=True, timeout=300)
    if proc.returncode != 0:
        raise RuntimeError(proc.stdout + proc.stderr)
    run = json.loads(proc.stdout)
    run_id = run["run_id"]
    journal = Path(run["server_journal_path"])
    try:
        time.sleep(args.seconds)
    finally:
        drv.stop_run(run_id)
    rows = []
    if journal.is_file():
        for line in journal.read_text(encoding="utf-8", errors="replace").splitlines():
            if line.strip():
                try:
                    rows.append(json.loads(line))
                except json.JSONDecodeError:
                    pass
    owned = {}
    native_after = []
    goal_outcomes = collections.defaultdict(list)
    goal_changed = collections.defaultdict(list)
    cart_traces = []
    nav_results = collections.Counter()
    stuck = 0
    for r in rows:
        ev = r.get("event")
        f = r.get("fields") if isinstance(r.get("fields"), dict) else {}
        if ev == "npc.policy-owned":
            owned.setdefault(f.get("actor"), r.get("tick"))
        elif ev in ("npc.payload-role", "payload.npc-return"):
            a = f.get("actor")
            if a in owned and int(r.get("tick") or 0) >= int(owned[a] or 0):
                native_after.append((ev, a, r.get("tick")))
        elif ev == "npc.goal.outcome":
            goal_outcomes[f.get("actor")].append((r.get("tick"), f))
        elif ev == "npc.goal-changed":
            goal_changed[f.get("actor")].append((r.get("tick"), f))
        elif ev == "payload.cart-trace":
            cart_traces.append(f)
        elif ev == "npc.nav.result":
            nav_results[f.get("failure") or "success"] += 1
        elif ev == "npc.stuck-episode":
            stuck += 1
    actor_metrics = {}
    for actor, rows_a in goal_outcomes.items():
        positions = []
        labels = set()
        reached = 0
        for tick, f in rows_a:
            p = f.get("pos")
            if isinstance(p, list) and len(p) == 3:
                positions.append(p)
            if f.get("label"):
                labels.add(f.get("label"))
            if f.get("outcome") == "reached":
                reached += 1
        if not positions:
            continue
        moved = math.dist(positions[0], positions[-1])
        z_delta = positions[-1][2] - positions[0][2]
        actor_metrics[str(actor)] = {
            "samples": len(positions),
            "labels": sorted(labels),
            "reached": reached,
            "first_pos": [round(x, 2) for x in positions[0]],
            "last_pos": [round(x, 2) for x in positions[-1]],
            "net_displacement": round(moved, 2),
            "z_delta": round(z_delta, 2),
        }
    trace_stats = {"samples": len(cart_traces)}
    if cart_traces:
        in_band_ratios = []
        in_volume_ratios = []
        for f in cart_traces:
            npcs = f.get("npcs") or []
            if not npcs:
                continue
            in_band = sum(1 for n in npcs if abs(float(n.get("dz", 999))) <= 4.0)
            in_volume = sum(1 for n in npcs if n.get("in_volume"))
            in_band_ratios.append(in_band / len(npcs))
            in_volume_ratios.append(in_volume / len(npcs))
        trace_stats.update({
            "mean_in_band_ratio": round(sum(in_band_ratios) / len(in_band_ratios), 3) if in_band_ratios else 0,
            "max_in_band_ratio": round(max(in_band_ratios), 3) if in_band_ratios else 0,
            "mean_in_volume_ratio": round(sum(in_volume_ratios) / len(in_volume_ratios), 3) if in_volume_ratios else 0,
            "last_dz": [round(float(n.get("dz", 0)), 2) for n in (cart_traces[-1].get("npcs") or [])],
        })
    report = {
        "run_id": run_id,
        "build_identity": run.get("build_identity"),
        "server_journal": str(journal),
        "duration_seconds": args.seconds,
        "script_hash": drv.sha256_text(v1),
        "owned_actors": len(owned),
        "native_policy_rows_after_ownership": len(native_after),
        "native_policy_samples": native_after[:5],
        "goal_outcomes_total": sum(len(v) for v in goal_outcomes.values()),
        "goal_changed_total": sum(len(v) for v in goal_changed.values()),
        "nav_result_counts": dict(nav_results),
        "stuck_episodes": stuck,
        "cart_trace": trace_stats,
        "actor_metrics": actor_metrics,
    }
    out = ROOT / "docs" / "measurements" / f"{run_id}-payload-luau-soak.json"
    out.write_text(json.dumps(report, indent=2) + "\n", encoding="utf-8")
    print(json.dumps({
        "run_id": run_id, "report": str(out), "owned_actors": len(owned),
        "native_after_ownership": len(native_after),
        "goal_outcomes": report["goal_outcomes_total"],
        "cart_trace": trace_stats,
        "sample_actor_metrics": list(actor_metrics.items())[:6],
    }, indent=2))


if __name__ == "__main__":
    main()
