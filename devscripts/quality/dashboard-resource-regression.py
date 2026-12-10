"""Measure a live Windows dev-loop dashboard against its resource budget.

Run for a dashboard already opened through the dev-loop, for example:
  python devscripts/dev-loop.py --ensure-dashboard
  python devscripts/quality/dashboard-resource-regression.py --pid 1234
"""

from __future__ import annotations

import argparse
import json
import os
import statistics
import sys
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
if str(ROOT) not in sys.path:
    sys.path.insert(0, str(ROOT))

from devscripts.dev_loop.build_resource_sampler import _WindowsProcessMetrics


POLICY_PATH = ROOT / "config" / "dev-loop" / "dashboard-resource-policy.json"


def run(pid: int, seconds: float = 300.0, interval: float = 1.0) -> dict:
    if os.name != "nt":
        raise RuntimeError("live dashboard resource regression requires Windows")
    if pid <= 0 or seconds < 5.0 or interval < 0.25:
        raise ValueError("pid must be positive, duration >=5s, interval >=0.25s")

    policy = json.loads(POLICY_PATH.read_text(encoding="utf-8"))
    cpu_target = float(policy.get("cpu_target_mean_percent_whole_host", 1.0))
    memory_limit_mb = float(policy.get("memory_regression_limit_mb", 200))
    sampler = _WindowsProcessMetrics()
    logical_cpus = max(1, os.cpu_count() or 1)
    rows: list[dict] = []
    started = time.monotonic()
    deadline = started + seconds
    previous_time = started
    previous_cpu = None
    while True:
        processes = {row["pid"]: row for row in sampler.sample()}
        process = processes.get(pid)
        memory = sampler.memory(pid)
        if process is None or not memory or process.get("cpu_time_100ns") is None:
            raise RuntimeError(f"dashboard PID {pid} exited or cannot be sampled")
        now = time.monotonic()
        cpu_ticks = int(process["cpu_time_100ns"])
        cpu_percent = None
        if previous_cpu is not None and now > previous_time:
            cpu_seconds = max(0, cpu_ticks - previous_cpu) / 10_000_000
            cpu_percent = cpu_seconds / (now - previous_time) / logical_cpus * 100
        rows.append({
            "elapsed_s": round(now - started, 3),
            "cpu_percent_whole_host": round(cpu_percent, 4)
            if cpu_percent is not None else None,
            "working_set_mb": memory["rss_bytes"] / (1024 * 1024),
            "private_mb": memory["private_bytes"] / (1024 * 1024),
        })
        previous_cpu, previous_time = cpu_ticks, now
        remaining = deadline - time.monotonic()
        if remaining <= 0:
            break
        time.sleep(min(interval, remaining))

    cpu_samples = [r["cpu_percent_whole_host"] for r in rows
                   if r["cpu_percent_whole_host"] is not None]
    result = {
        "pid": pid,
        "duration_s": round(rows[-1]["elapsed_s"], 2),
        "sample_count": len(rows),
        "logical_cpu_count": logical_cpus,
        "mean_cpu_percent_whole_host": round(statistics.fmean(cpu_samples), 4)
        if cpu_samples else None,
        "peak_cpu_percent_whole_host": round(max(cpu_samples), 4)
        if cpu_samples else None,
        "peak_working_set_mb": round(max(r["working_set_mb"] for r in rows), 2),
        "peak_private_mb": round(max(r["private_mb"] for r in rows), 2),
        "targets": {"mean_cpu_percent_whole_host": cpu_target,
                   "working_set_mb": memory_limit_mb,
                   "private_mb": memory_limit_mb},
        "passed": bool(cpu_samples)
        and statistics.fmean(cpu_samples) <= cpu_target
        and max(r["working_set_mb"] for r in rows) <= memory_limit_mb
        and max(r["private_mb"] for r in rows) <= memory_limit_mb,
        "samples": rows,
    }
    return result


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--pid", type=int, required=True,
                        help="PID of the visible dashboard process")
    parser.add_argument("--seconds", type=float, default=300.0,
                        help="sample duration (default: five minutes; >=5)")
    parser.add_argument("--interval", type=float, default=1.0,
                        help="sample interval in seconds")
    parser.add_argument("--out", type=Path,
                        help="optional path for the full JSON measurement")
    args = parser.parse_args(argv)
    try:
        result = run(args.pid, args.seconds, args.interval)
    except (OSError, RuntimeError, ValueError) as error:
        print(f"FAIL: dashboard resource regression: {error}", file=sys.stderr)
        return 2
    payload = json.dumps(result, indent=2)
    if args.out:
        args.out.parent.mkdir(parents=True, exist_ok=True)
        args.out.write_text(payload + "\n", encoding="utf-8")
    print(json.dumps({key: value for key, value in result.items()
                      if key != "samples"}, indent=2))
    return 0 if result["passed"] else 1


if __name__ == "__main__":
    raise SystemExit(main())
