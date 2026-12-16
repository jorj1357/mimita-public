#!/usr/bin/env python3
"""Run Vehicle Match performance scenarios and record measured metrics.

Samples the isolated server/client MiMITA processes with psutil while the
scenario runs, then extracts server tick/loop, vehicle tick, inference latency
and queue age, observation/decode timing, client frame and memory samples from
the pinned run journals. Evidence only: reports actual numbers without
claiming a performance gate passed.
"""
from __future__ import annotations

import argparse
import glob
import json
import math
import statistics
import subprocess
import sys
import time
from pathlib import Path

import psutil

ROOT = Path(__file__).resolve().parents[1]


def percentile(values: list[float], p: float) -> float | None:
    if not values:
        return None
    ordered = sorted(values)
    idx = min(len(ordered) - 1, max(0, int(math.ceil(p * len(ordered))) - 1))
    return ordered[idx]


def avg(values: list[float]) -> float | None:
    return sum(values) / len(values) if values else None


def sample_descendants() -> list[tuple[str, psutil.Process]]:
    found = []
    try:
        me = psutil.Process()
        for child in me.children(recursive=True):
            try:
                if child.name().lower() != "mimita.exe":
                    continue
                cmd = " ".join(child.cmdline())
                role = "server" if "--server" in cmd else "client"
                found.append((role, child))
            except (psutil.NoSuchProcess, psutil.AccessDenied, psutil.ZombieProcess):
                continue
    except (psutil.NoSuchProcess, psutil.AccessDenied):
        pass
    return found


def sample_processes(stop_flag: list[bool], result_box: dict) -> None:
    logical = psutil.cpu_count(logical=True) or 1
    state: dict[int, dict] = {}
    samples: list[dict] = []
    while not stop_flag[0]:
        now = time.monotonic()
        current = sample_descendants()
        seen = set()
        for role, proc in current:
            try:
                pid = proc.pid
                seen.add(pid)
                ct = proc.cpu_times()
                total_cpu = ct.user + ct.system
                mem = proc.memory_info()
                rss_mb = mem.rss / (1024 * 1024)
                ws_mb = getattr(mem, "wset", mem.rss) / (1024 * 1024)
                rec = state.setdefault(pid, {"role": role, "first": now,
                                             "first_cpu": total_cpu, "max_rss": 0.0,
                                             "max_ws": 0.0})
                rec["role"] = role
                rec["last"] = now
                rec["last_cpu"] = total_cpu
                rec["max_rss"] = max(rec["max_rss"], rss_mb)
                rec["max_ws"] = max(rec["max_ws"], ws_mb)
                elapsed = max(0.001, now - rec["first"])
                cpu_pct_one = 100.0 * max(0.0, total_cpu - rec["first_cpu"]) / elapsed
                samples.append({
                    "role": role, "pid": pid, "rss_mb": rss_mb, "ws_mb": ws_mb,
                    "cpu_pct_one_core": cpu_pct_one,
                    "cpu_pct_logical": cpu_pct_one / logical,
                    "cpu_pct_machine": cpu_pct_one / logical,
                })
            except (psutil.NoSuchProcess, psutil.AccessDenied, psutil.ZombieProcess):
                continue
        time.sleep(0.5)
    roles: dict[str, dict] = {}
    for role in ("server", "client"):
        per = [s for s in samples if s["role"] == role]
        if not per:
            roles[role] = {"samples": 0}
            continue
        roles[role] = {
            "samples": len(per),
            "max_rss_mb": round(max(s["rss_mb"] for s in per), 2),
            "max_working_set_mb": round(max(s["ws_mb"] for s in per), 2),
            "avg_cpu_pct_one_core": round(statistics.mean(
                s["cpu_pct_one_core"] for s in per), 2),
            "max_cpu_pct_one_core": round(max(s["cpu_pct_one_core"] for s in per), 2),
            "avg_cpu_pct_logical_cpu": round(statistics.mean(
                s["cpu_pct_logical"] for s in per), 2),
            "avg_cpu_pct_whole_machine": round(statistics.mean(
                s["cpu_pct_machine"] for s in per), 2),
            "logical_cpu_count": logical,
        }
    result_box["processes"] = roles


def parse_telemetry(events: list[dict]) -> dict:
    obs_avg, obs_max, decode_avg = [], [], []
    stale = 0
    submitted = 0
    warnings_stale = 0
    for row in events:
        ev = row.get("event", "")
        fields = row.get("fields") or {}
        text = str(fields.get("text") or fields.get("message") or "")
        if "whiskers telemetry" in text:
            import re
            def num(key):
                m = re.search(rf"{key}=([-0-9.]+)", text)
                return float(m.group(1)) if m else None
            v = num("obs_avg_ms")
            if v is not None:
                obs_avg.append(v)
            v = num("obs_max_ms")
            if v is not None:
                obs_max.append(v)
            v = num("decode_avg_ms")
            if v is not None:
                decode_avg.append(v)
            v = num("stale")
            if v is not None:
                stale += int(v)
            v = num("submitted")
            if v is not None:
                submitted += int(v)
        if "discarded stale inference" in text:
            warnings_stale += 1
    return {
        "observation_samples_windows": len(obs_avg),
        "observation_construction_avg_ms": round(avg(obs_avg), 4) if obs_avg else None,
        "observation_construction_max_ms": round(max(obs_max), 4) if obs_max else None,
        "decode_avg_ms": round(avg(decode_avg), 4) if decode_avg else None,
        "stale_inference_results": max(stale, warnings_stale),
        "inference_jobs_submitted": submitted,
    }


def summarize_journals(server_journal: Path, client_journal: Path) -> dict:
    server_events = []
    for line in server_journal.read_text(encoding="utf-8", errors="replace").splitlines():
        try:
            server_events.append(json.loads(line))
        except json.JSONDecodeError:
            continue
    client_events = []
    if client_journal.exists():
        for line in client_journal.read_text(encoding="utf-8", errors="replace").splitlines():
            try:
                client_events.append(json.loads(line))
            except json.JSONDecodeError:
                continue

    tick_windows = [r["fields"] for r in server_events
                    if r.get("event") == "performance.server-tick-window" and r.get("fields")]
    loop_windows = [r["fields"] for r in server_events
                    if r.get("event") == "performance.server-loop-window" and r.get("fields")]
    veh_perf = [r["fields"] for r in server_events
                if r.get("event") == "vehicle.performance" and r.get("fields")]
    inferences = [r["fields"] for r in server_events
                  if r.get("event") == "vehicle.ai.inference" and r.get("fields")]
    ready = [f for f in inferences if f.get("status") == "ready"]
    failed = [f for f in inferences if f.get("status") == "failed"]
    durations = [float(f.get("duration_ms", 0.0)) for f in ready]
    queue_ages = [float(f.get("queue_age_ms", 0.0)) for f in ready
                  if f.get("queue_age_ms") is not None]
    models = [r["fields"] for r in server_events
              if r.get("event") == "vehicle.ai.model_loaded" and r.get("fields")]
    loaded_models = sorted({str(f.get("model_id")) for f in models
                            if f.get("hashes_ok") is True})
    session_calls = sum(1 for r in server_events
                        if r.get("event") == "creative.capability.called"
                        and (r.get("fields") or {}).get("capability") == "ai.create_session")
    hud_snapshots = [r["fields"] for r in server_events
                     if r.get("event") == "vehicle.match.hud_snapshot" and r.get("fields")]
    participants = [int(f.get("blue_participants") or 0) + int(f.get("orange_participants") or 0)
                    for f in hud_snapshots]
    client_windows = [r["fields"] for r in client_events
                      if r.get("event") == "performance.resource-window" and r.get("fields")]
    client_slices = [r["fields"] for r in client_events
                     if r.get("event") == "performance.frame-slice" and r.get("fields")]
    client_hud = [r["fields"] for r in client_events
                  if r.get("event") == "vehicle.match.client_hud" and r.get("fields")]

    breakdown_windows = [r["fields"] for r in server_events
                         if r.get("event") == "performance.server-tick-breakdown"
                         and r.get("fields")]
    active_events = [r for r in server_events
                     if r.get("event") == "vehicle.match.phase_changed"
                     and (r.get("fields") or {}).get("to") == "ACTIVE"]
    active_start_tick = int(active_events[0]["tick"]) if active_events and \
        active_events[0].get("tick") is not None else None
    active_tick_windows = [w for w in tick_windows
                           if active_start_tick is None
                           or int(w.get("last_tick") or 0) >= active_start_tick]
    active_breakdown_windows = [w for w in breakdown_windows
                                if active_start_tick is None
                                or int(w.get("last_tick") or 0) >= active_start_tick]

    def weighted_avg(windows: list[dict], key: str, weight_key: str = "sample_count") -> float | None:
        vals = [(float(w.get(key, 0.0)), float(w.get(weight_key, 1) or 1))
                for w in windows if w.get(key) is not None]
        if not vals:
            return None
        return sum(v * n for v, n in vals) / sum(n for _, n in vals)

    tick_summary = {
        "windows": len(tick_windows),
        "samples": sum(int(w.get("sample_count") or 0) for w in tick_windows),
        "total_avg_ms": weighted_avg(tick_windows, "total_avg_ms"),
        "total_p50_ms": weighted_avg(tick_windows, "total_p50_ms"),
        "total_p95_ms": weighted_avg(tick_windows, "total_p95_ms"),
        "total_p99_ms": weighted_avg(tick_windows, "total_p99_ms"),
        "total_max_ms": max((float(w.get("total_max_ms") or 0.0) for w in tick_windows),
                            default=None),
        "gamemode_avg_ms": weighted_avg(tick_windows, "gamemode_avg_ms"),
        "players_avg_ms": weighted_avg(tick_windows, "players_avg_ms"),
        "snapshot_avg_ms": weighted_avg(tick_windows, "snapshot_avg_ms"),
        "over_16667ms_count": sum(int(w.get("over_16667ms_count") or 0) for w in tick_windows),
    }
    for k, v in list(tick_summary.items()):
        if isinstance(v, float):
            tick_summary[k] = round(v, 4)

    active_tick_samples: dict[int, float] = {}
    for w in active_tick_windows:
        for sample in w.get("tick_samples") or []:
            try:
                st = int(sample.get("tick"))
                sms = float(sample.get("total_ms"))
            except (TypeError, ValueError):
                continue
            if active_start_tick is not None and st < active_start_tick:
                continue
            active_tick_samples[st] = sms
    active_tick_values = [active_tick_samples[k] for k in sorted(active_tick_samples)]
    active_tick_summary = {
        "active_start_tick": active_start_tick,
        "windows": len(active_tick_windows),
        "samples": len(active_tick_values),
        "total_avg_ms": round(avg(active_tick_values), 4) if active_tick_values else None,
        "total_p50_ms": round(percentile(active_tick_values, 0.50), 4) if active_tick_values else None,
        "total_p95_ms": round(percentile(active_tick_values, 0.95), 4) if active_tick_values else None,
        "total_p99_ms": round(percentile(active_tick_values, 0.99), 4) if active_tick_values else None,
        "total_max_ms": round(max(active_tick_values), 4) if active_tick_values else None,
        "over_16667ms_count": sum(1 for v in active_tick_values if v > 1000.0 / 60.0),
        "gamemode_avg_ms": weighted_avg(active_tick_windows, "gamemode_avg_ms"),
        "players_avg_ms": weighted_avg(active_tick_windows, "players_avg_ms"),
        "npc_avg_ms": weighted_avg(active_tick_windows, "npc_avg_ms"),
        "snapshot_avg_ms": weighted_avg(active_tick_windows, "snapshot_avg_ms"),
    }
    for k, v in list(active_tick_summary.items()):
        if isinstance(v, float):
            active_tick_summary[k] = round(v, 4)

    active_breakdown: dict[str, dict[str, float]] = {}
    if active_breakdown_windows:
        first = active_breakdown_windows[0]
        for key in first:
            if not key.endswith("_avg_ms"):
                continue
            base = key[:-len("_avg_ms")]
            p95_key = base + "_p95_ms"
            max_key = base + "_max_ms"
            entry = {
                "avg_ms": weighted_avg(active_breakdown_windows, key, "ticks"),
                "p95_window_avg_ms": weighted_avg(active_breakdown_windows, p95_key, "ticks"),
                "max_ms": max((float(w.get(max_key) or 0.0)
                               for w in active_breakdown_windows
                               if w.get(max_key) is not None), default=0.0),
            }
            active_breakdown[base] = {
                k2: round(float(v2 or 0.0), 4) for k2, v2 in entry.items()
            }
        for mem_key in ("memory_rss_max_mb", "memory_private_max_mb",
                        "memory_working_set_max_mb", "memory_page_faults_max",
                        "memory_private_alloc_delta_mb"):
            val = max((float(w.get(mem_key) or 0.0)
                       for w in active_breakdown_windows), default=0.0)
            active_breakdown[mem_key] = {"avg_ms": round(val, 4)}

    loop_summary = {
        "windows": len(loop_windows),
        "actual_hz_avg": avg([float(w.get("actual_hz") or 0.0) for w in loop_windows]),
        "tick_avg_ms": avg([float(w.get("tick_avg_ms") or 0.0) for w in loop_windows]),
        "loop_avg_ms": avg([float(w.get("loop_avg_ms") or 0.0) for w in loop_windows]),
        "loop_p95_ms_avg": avg([float(w.get("loop_p95_ms") or 0.0) for w in loop_windows]),
        "loop_max_ms": max((float(w.get("loop_max_ms") or 0.0) for w in loop_windows),
                           default=None),
        "overruns": sum(int(w.get("overruns") or 0) for w in loop_windows),
        "tick_count": sum(int(w.get("tick_count") or 0) for w in loop_windows),
    }
    for k, v in list(loop_summary.items()):
        if isinstance(v, float):
            loop_summary[k] = round(v, 4)

    veh_update = [float(f.get("updateMs") or 0.0) for f in veh_perf]
    vehicle_summary = {
        "samples": len(veh_perf),
        "update_ms_avg": round(avg(veh_update), 4) if veh_update else None,
        "update_ms_max": round(max(veh_update), 4) if veh_update else None,
        "max_vehicles": max((int(f.get("vehicles") or 0) for f in veh_perf), default=0),
        "max_physics_entities": max((int(f.get("physicsEntities") or 0) for f in veh_perf),
                                    default=0),
        "max_awake_vehicles": max((int(f.get("awakeVehicles") or 0) for f in veh_perf),
                                  default=0),
        "max_match_participants": max(participants) if participants else 0,
    }

    inference_summary = {
        "total": len(inferences),
        "ready": len(ready),
        "failed": len(failed),
        "duration_ms_avg": round(avg(durations), 4) if durations else None,
        "duration_ms_p95": round(percentile(durations, 0.95), 4) if durations else None,
        "duration_ms_max": round(max(durations), 4) if durations else None,
        "queue_age_ms_avg": round(avg(queue_ages), 4) if queue_ages else None,
        "queue_age_ms_p95": round(percentile(queue_ages, 0.95), 4) if queue_ages else None,
        "queue_age_ms_max": round(max(queue_ages), 4) if queue_ages else None,
        "loaded_models": loaded_models,
        "model_instances_loaded": len(loaded_models),
        "session_creations": session_calls,
        "telemetry": parse_telemetry(server_events),
    }

    frame_avg = [float(w.get("frame_average_ms") or 0.0) for w in client_windows]
    frame_p95 = [float(w.get("frame_p95_ms") or 0.0) for w in client_windows]
    frame_max = [float(w.get("frame_max_ms") or 0.0) for w in client_windows]
    client_summary = {
        "resource_windows": len(client_windows),
        "frame_avg_ms": round(avg(frame_avg), 4) if frame_avg else None,
        "frame_p95_ms_avg_of_windows": round(avg(frame_p95), 4) if frame_p95 else None,
        "frame_p95_ms_max": round(max(frame_p95), 4) if frame_p95 else None,
        "frame_max_ms": round(max(frame_max), 4) if frame_max else None,
        "frames_over_budget_percent_avg": round(avg(
            [float(w.get("frames_over_target_budget_percent") or 0.0)
             for w in client_windows]), 4) if client_windows else None,
        "working_set_max_mb": round(max(
            (float(w.get("working_set_bytes") or 0) for w in client_windows),
            default=0.0) / (1024 * 1024), 2),
        "private_bytes_max_mb": round(max(
            (float(w.get("private_bytes") or 0) for w in client_windows),
            default=0.0) / (1024 * 1024), 2),
        "slice_frames": sum(int(w.get("frames") or 0) for w in client_slices),
        "hud_events": len(client_hud),
    }
    return {
        "server_tick": tick_summary,
        "server_tick_active": active_tick_summary,
        "breakdown_active": active_breakdown,
        "server_loop": loop_summary,
        "vehicle_physics": vehicle_summary,
        "inference": inference_summary,
        "client": client_summary,
    }


def run_scenario(label: str, path: str) -> dict:
    stop = [False]
    proc_box: dict = {}
    import threading
    sampler = threading.Thread(target=sample_processes, args=(stop, proc_box), daemon=True)
    sampler.start()
    started = time.time()
    proc = subprocess.Popen(
        [sys.executable, "devscripts/dev-loop.py", "--scenario-file", path],
        cwd=ROOT, stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
        text=True, encoding="utf-8", errors="replace")
    output_lines = []
    try:
        for line in proc.stdout:
            output_lines.append(line.rstrip("\n"))
            print(f"[{label}] {line.rstrip()[:240]}", flush=True)
        proc.wait()
    finally:
        stop[0] = True
        sampler.join(timeout=5.0)
    elapsed = round(time.time() - started, 2)
    payload = None
    import re as _re
    m = _re.search(r"\[DEV SCENARIO RESULT\] verdict=\S+ result=(.+)$",
                   "\n".join(output_lines), _re.M)
    if m:
        try:
            payload = json.loads(Path(m.group(1).strip()).read_text(encoding="utf-8"))
        except (OSError, json.JSONDecodeError):
            payload = None
    run_id = (payload or {}).get("run_id")
    jp = (payload or {}).get("journal_paths") or {}
    metrics = {}
    if jp.get("server") and Path(jp["server"]).exists():
        client_j = Path(jp.get("client") or "")
        metrics = summarize_journals(Path(jp["server"]),
                                     client_j if client_j.exists() else Path("__none__"))
    return {
        "label": label,
        "scenario": path,
        "run_id": run_id,
        "verdict": (payload or {}).get("verdict", "UNKNOWN"),
        "elapsed_seconds": elapsed,
        "journal_paths": jp,
        "processes": proc_box.get("processes", {}),
        "metrics": metrics,
        "assertion_failures": [
            a for a in (payload or {}).get("assertions", []) if not a.get("passed")
        ] if payload else [],
    }


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("--scenario", action="append", default=[],
                    help="label=scenario_path (repeatable)")
    ap.add_argument("--out", default=".dev/vehicle_match_perf.json")
    args = ap.parse_args()
    if not args.scenario:
        print("usage: vehicle_match_perf.py --scenario 1v1=devscripts/scenarios/...", file=sys.stderr)
        return 2
    results = []
    for spec in args.scenario:
        if "=" not in spec:
            print(f"bad --scenario {spec!r}", file=sys.stderr)
            return 2
        label, path = spec.split("=", 1)
        results.append(run_scenario(label, path))
    out_path = ROOT / args.out
    out_path.parent.mkdir(parents=True, exist_ok=True)
    out_path.write_text(json.dumps({"scenarios": results}, indent=2) + "\n",
                        encoding="utf-8")
    print(f"[PERF] wrote {out_path}")
    for r in results:
        m = r.get("metrics", {})
        print(f"[PERF] {r['label']} run={r['run_id']} verdict={r['verdict']} "
              f"tick_p95={m.get('server_tick', {}).get('total_p95_ms')}ms "
              f"active_p95={m.get('server_tick_active', {}).get('total_p95_ms')}ms "
              f"infer_avg={m.get('inference', {}).get('duration_ms_avg')}ms "
              f"obs_avg={m.get('inference', {}).get('telemetry', {}).get('observation_construction_avg_ms')}ms "
              f"models={m.get('inference', {}).get('model_instances_loaded')} "
              f"vehicles={m.get('vehicle_physics', {}).get('max_match_participants')}")
    return 0 if all(r["verdict"] == "PASS" for r in results) else 1


if __name__ == "__main__":
    raise SystemExit(main())
