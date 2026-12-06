#!/usr/bin/env python3
"""Regression ratchet around the 60 Hz / 240 FPS acceptance gate.

The gate (`devscripts/perf-goal-gate.py`, R-PERF-GATE-01) owns the absolute
PASS / FAIL / INCONCLUSIVE verdict. This tool owns only the ratchet: it compares
the accepted client frame distribution to a stored baseline and fails a
regression even when the absolute frame budget still passes. It never changes a
gate verdict.

`render_240` is true only when the gate observed **zero** frames over 4.167 ms
with at least the required raw sample count. The target is 240 FPS render
throughput, independent of display refresh: on a 144 Hz display `visible_240`
stays false and the accepted claim is "240 FPS render throughput".

Exit codes: 0 PASS (absolute gate passes and no regression), 1 FAIL (gate FAIL
or regression), 2 INCONCLUSIVE (missing or invalid evidence). A missing
measurement never becomes PASS.
"""

from __future__ import annotations

import argparse
import datetime
import json
import os
from pathlib import Path
import subprocess
import sys
from typing import Any


ROOT = Path(__file__).resolve().parents[1]
DEFAULT_GATE = ROOT / "devscripts" / "perf-goal-gate.py"
DEFAULT_BASELINE = ROOT / "config" / "invariants" / "client-240-baseline.json"
DEFAULT_SCENE = "payload-mimita-pipes-24"
METRICS = (
    "p50_frame_ms",
    "p95_frame_ms",
    "p99_frame_ms",
    "p99_99_frame_ms",
    "max_frame_ms",
    "over_budget_count",
)


def _utc_now() -> str:
    return datetime.datetime.now(datetime.timezone.utc).isoformat(
        timespec="seconds").replace("+00:00", "Z")


def _run_dir(value: str) -> Path:
    path = Path(value)
    if path.is_file() and path.name == "run.json":
        return path.parent
    if path.is_dir():
        return path
    candidate = ROOT / "logs"
    if candidate.is_dir():
        for day in sorted(candidate.iterdir(), reverse=True):
            if not day.is_dir():
                continue
            match = day / value
            if match.is_dir():
                return match
    raise SystemExit(f"cannot resolve run {value!r} to a run directory")


def _load_gate_report(run_dir: Path, scene: str, gate: Path) -> dict[str, Any]:
    report_path = run_dir / "perf-goal-gate.json"
    if report_path.is_file():
        try:
            return json.loads(report_path.read_text(encoding="utf-8"))
        except (OSError, json.JSONDecodeError):
            pass
    if not gate.is_file():
        raise SystemExit(f"gate not found: {gate}")
    completed = subprocess.run(
        [sys.executable, str(gate), str(run_dir), "--scene", scene,
         "--write-report", "--json"],
        cwd=str(ROOT), capture_output=True, text=True, timeout=600)
    try:
        return json.loads(completed.stdout)
    except json.JSONDecodeError as error:
        raise SystemExit(f"gate did not emit a JSON report: {error}")


def _metrics(client: dict[str, Any]) -> dict[str, float | int | None]:
    return {key: client.get(key) for key in METRICS}


def _number(value: Any) -> float | None:
    try:
        return float(value)
    except (TypeError, ValueError):
        return None


def _write_baseline(path: Path, payload: dict[str, Any]) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    temporary = path.with_name(path.name + ".tmp")
    temporary.write_text(json.dumps(payload, indent=2, sort_keys=True) + "\n",
                         encoding="utf-8", newline="\n")
    os.replace(temporary, path)


def compare(report: dict[str, Any], baseline: dict[str, Any] | None,
            scene: str, tolerance_ms: float,
            tolerance_pct: float) -> dict[str, Any]:
    client = report.get("client") or {}
    sample_count = int(client.get("sample_count") or 0)
    min_samples = int(((report.get("numbers") or {}).get("min_frame_samples"))
                      or 14400)
    over_budget = int(client.get("over_budget_count") or 0)
    render_240 = (sample_count >= min_samples and over_budget == 0
                  and report.get("status") == "PASS")
    current = _metrics(client)
    result: dict[str, Any] = {
        "gate_status": report.get("status"),
        "render_240": render_240,
        "scene": scene,
        "sample_count": sample_count,
        "display_hz": report.get("display_hz"),
        "visible_240": report.get("visible_240"),
        "metrics": current,
        "regressions": [],
        "improved": False,
        "baseline_present": False,
        "baseline_scene": None,
        "tolerance_ms": tolerance_ms,
        "tolerance_pct": tolerance_pct,
    }
    if not baseline:
        result["improved"] = report.get("status") == "PASS"
        return result
    result["baseline_present"] = True
    result["baseline_scene"] = baseline.get("scene")
    if str(baseline.get("scene") or "") != scene:
        result["regressions"].append(
            f"baseline scene {baseline.get('scene')!r} does not match {scene!r}")
        return result
    base_metrics = baseline.get("metrics") or {}
    for key in METRICS:
        expected = _number(base_metrics.get(key))
        actual = _number(current.get(key))
        if expected is None or actual is None:
            continue
        tolerance = max(tolerance_ms, expected * tolerance_pct / 100.0)
        if actual > expected + tolerance:
            result["regressions"].append(
                f"{key} regressed {expected:.3f} -> {actual:.3f} "
                f"(tolerance {tolerance:.3f})")
    result["improved"] = all(
        (_number(current.get(key)) is None or
         _number(base_metrics.get(key)) is None or
         float(current[key]) <= float(base_metrics[key]))
        for key in METRICS
    )
    return result


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("run", help="run id, run directory, or run.json")
    parser.add_argument("--scene", default=DEFAULT_SCENE,
                        help="scene id from devscripts/performance-scenes.json")
    parser.add_argument("--baseline", default=str(DEFAULT_BASELINE),
                        help="baseline JSON path")
    parser.add_argument("--ratchet", action="store_true",
                        help="update the baseline on PASS when the result improves")
    parser.add_argument("--gate", default=str(DEFAULT_GATE),
                        help="perf-goal-gate.py path")
    parser.add_argument("--tolerance-ms", type=float, default=0.05)
    parser.add_argument("--tolerance-pct", type=float, default=2.0)
    parser.add_argument("--json", action="store_true")
    args = parser.parse_args(argv)

    run_dir = _run_dir(args.run)
    report = _load_gate_report(run_dir, args.scene, Path(args.gate))
    baseline_path = Path(args.baseline)
    baseline: dict[str, Any] | None = None
    if baseline_path.is_file():
        try:
            baseline = json.loads(baseline_path.read_text(encoding="utf-8"))
        except (OSError, json.JSONDecodeError):
            baseline = None
    comparison = compare(report, baseline, args.scene,
                         args.tolerance_ms, args.tolerance_pct)
    comparison["run"] = str(run_dir)
    comparison["baseline_path"] = str(baseline_path)
    status = str(report.get("status") or "INCONCLUSIVE")
    if status != "PASS":
        result = "INCONCLUSIVE" if status == "INCONCLUSIVE" else "FAIL"
        exit_code = 2 if result == "INCONCLUSIVE" else 1
    elif comparison["regressions"]:
        result = "FAIL"
        exit_code = 1
    else:
        result = "PASS"
        exit_code = 0
    comparison["result"] = result
    comparison["ratchet_updated"] = False
    if (args.ratchet and result == "PASS"
            and (baseline is None or comparison["improved"])):
        identity = report.get("identity") or {}
        payload = {
            "schema_version": 1,
            "rule": "R-PERF-CLIENT-240-01",
            "scene": args.scene,
            "target": "zero frames over 4.167 ms (240 FPS render throughput)",
            "accepted_utc": _utc_now(),
            "run_id": identity.get("run_id"),
            "build_id": identity.get("build_id"),
            "game_generation": identity.get("game_generation"),
            "executable_sha256": identity.get("executable_sha256"),
            "game_dll_sha256": identity.get("game_dll_sha256"),
            "display_hz": report.get("display_hz"),
            "visible_240": report.get("visible_240"),
            "render_240": comparison["render_240"],
            "metrics": comparison["metrics"],
            "sample_count": comparison["sample_count"],
        }
        _write_baseline(baseline_path, payload)
        comparison["ratchet_updated"] = True
    if args.json:
        print(json.dumps(comparison, indent=2, sort_keys=True))
    else:
        print(f"Client 240 ratchet: {result}")
        print(f"Gate: {status} | render_240={comparison['render_240']} | "
              f"visible_240={comparison['visible_240']} | "
              f"display={comparison['display_hz']} Hz")
        metrics = comparison["metrics"]
        print("Frames: "
              f"p50={metrics.get('p50_frame_ms')} p95={metrics.get('p95_frame_ms')} "
              f"p99={metrics.get('p99_frame_ms')} "
              f"p99.99={metrics.get('p99_99_frame_ms')} "
              f"max={metrics.get('max_frame_ms')} "
              f"over_budget={metrics.get('over_budget_count')}")
        if comparison["baseline_present"]:
            print(f"Baseline: {baseline_path} ({comparison['baseline_scene']})")
        else:
            print(f"Baseline: none at {baseline_path}")
        for item in comparison["regressions"]:
            print(f"- REGRESSION: {item}")
        if comparison["ratchet_updated"]:
            print(f"Ratchet updated: {baseline_path}")
        for item in (report.get("failures") or []) + (report.get("incomplete") or []):
            print(f"- {item}")
    return exit_code


if __name__ == "__main__":
    raise SystemExit(main())
