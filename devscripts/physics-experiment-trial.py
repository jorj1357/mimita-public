#!/usr/bin/env python3
"""Run one native physics experiment trial matrix from JSON hot reload.

For each requested configuration this driver:
  1. writes the three `physicsExperiment` selectors into both RL vehicle
     profiles (baseline `rl_soccar` and `rl_soccar_freeplay`),
  2. verifies that the profile JSON still parses and carries the intended
     values,
  3. runs the behaviour routes with the vehicle physics trace off (so the
     journal volume cannot perturb timing and scenario verdicts stay honest),
  4. optionally runs the oracle routes with the trace on, where the per-tick
     `vehicle.physics.*` samples exist,
  5. extracts a durable report per run with `physics-experiment-report.py`,
  6. records one trial manifest with the exact generation, profile revision and
     run ids, then restores the trace off.

No C++ is compiled. The only mutation is the profile JSON, which is the
hot-reloaded experiment surface owned by docs/specs/vehicles/rl-freeplay-1to1.md
§8a.
"""

from __future__ import annotations

import argparse
import importlib.util
import json
import re
import subprocess
import sys
from datetime import datetime, timezone
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
DEV_LOOP = ROOT / "devscripts" / "dev-loop.py"
REPORT = ROOT / "devscripts" / "physics-experiment-report.py"
PROFILES = [
    ROOT / "config" / "vehicle-profiles" / "rl_soccar.json",
    ROOT / "config" / "vehicle-profiles" / "rl_soccar_freeplay.json",
]
DEBUG_LOGGER = ROOT / "config" / "debuglogger.json"
RESULTS = ROOT / "docs" / "research" / "physics-parity" / "results"

SELECTORS = {
    "alignSuspensionRelativeVelocityThreshold": "A",
    "sampleFrictionCurveAtWheelHardpoint": "B",
    "calculateFrictionEffectiveMassAtContact": "C",
}

CONFIGS = {
    "baseline": (),
    "A": ("A",),
    "B": ("B",),
    "C": ("C",),
    "AB": ("A", "B"),
    "AC": ("A", "C"),
    "BC": ("B", "C"),
    "ABC": ("A", "B", "C"),
}

# Behaviour routes: trace off, scenario verdicts comparable to the gold suite.
BEHAVIOUR_ROUTES = [
    "rocket_landing_rear_wheels_v1",
    "rocket_landing_front_wheels_v1",
    "rocket_powerslide_180_v1",
    "rocket_powerslide_180_normal_v1",
    "rocket_wall_climb_speed_v1",
]

# Oracle routes: trace on, per-tick treatment samples.
ORACLE_ROUTES = [
    "rocket_landing_rear_wheels_v1",
    "rocket_powerslide_180_v1",
]


def load_jsonc():
    spec = importlib.util.spec_from_file_location(
        "mimita_jsonc", ROOT / "devscripts" / "jsonc.py")
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


def set_selectors(config: str) -> dict:
    selected = CONFIGS[config]
    values = {name: letter in selected for name, letter in SELECTORS.items()}
    for path in PROFILES:
        text = path.read_text(encoding="utf-8")
        for name, value in values.items():
            pattern = re.compile(
                rf'("{name}"\s*:\s*)(true|false)')
            text, count = pattern.subn(
                lambda m, v=value: m.group(1) + ("true" if v else "false"),
                text, count=1)
            if count != 1:
                raise SystemExit(f"{path}: selector {name} not found")
        path.write_text(text, encoding="utf-8", newline="")
    jsonc = load_jsonc()
    for path in PROFILES:
        parsed = jsonc.load(str(path))
        block = parsed.get("physicsExperiment") or {}
        for name, value in values.items():
            if bool(block.get(name)) != value:
                raise SystemExit(
                    f"{path}: selector {name} did not load as {value}")
    return values


def set_trace(enabled: bool) -> None:
    text = DEBUG_LOGGER.read_text(encoding="utf-8")
    level = "trace" if enabled else "important"
    pattern = re.compile(
        r'("vehicle_physics"\s*:\s*\{\s*"level"\s*:\s*)"(?:trace|important)"')
    text, count = pattern.subn(lambda m: m.group(1) + f'"{level}"', text, count=1)
    if count != 1:
        raise SystemExit("vehicle_physics level not found in debuglogger.json")
    DEBUG_LOGGER.write_text(text, encoding="utf-8", newline="")
    if json.loads(text)["categories"]["vehicle_physics"]["level"] != level:
        raise SystemExit("debuglogger did not load the requested level")


def run_scenario(scenario_id: str) -> dict:
    scenario = ROOT / "devscripts" / "scenarios" / f"{scenario_id}.json"
    if not scenario.is_file():
        return {"scenario": scenario_id, "verdict": "MISSING", "run_id": ""}
    completed = subprocess.run(
        [sys.executable, str(DEV_LOOP), "--scenario-file", str(scenario)],
        cwd=ROOT, capture_output=True, text=True)
    output = (completed.stdout or "") + (completed.stderr or "")
    verdict = "NO-RESULT"
    for line in output.splitlines():
        if "[DEV SCENARIO RESULT] verdict=" in line:
            for part in line.split():
                if part.startswith("verdict="):
                    verdict = part.split("=", 1)[1]
    # Run ids are YYYYMMDD_HHMMSS; the date directory is YYYY-MM-DD, so this
    # pattern cannot pick up the date path by mistake.
    matches = re.findall(r"(\d{8}_\d{6})", output)
    run_id = matches[-1] if matches else ""
    return {"scenario": scenario_id, "verdict": verdict,
            "run_id": run_id, "exit": completed.returncode}


def extract_report(label: str, run_id: str) -> dict:
    if not run_id:
        return {"label": label, "report": "", "oracle": "NO-RUN"}
    completed = subprocess.run(
        [sys.executable, str(REPORT), "--run", run_id, "--config", label],
        cwd=ROOT, capture_output=True, text=True)
    output = (completed.stdout or "") + (completed.stderr or "")
    verdict = "FAIL"
    for line in output.splitlines():
        if line.startswith("[PHYS-EXP]") and "oracle" in line:
            verdict = "PASS" if "oracle PASS" in line else "FAIL"
    return {"label": label, "run_id": run_id, "oracle": verdict,
            "exit": completed.returncode}


def generation_identity() -> dict:
    path = ROOT / "build" / "game" / "current.json"
    try:
        data = json.loads(path.read_text(encoding="utf-8"))
    except (OSError, json.JSONDecodeError):
        return {}
    return {"generation": data.get("generation"),
            "dll_sha256": data.get("dll_sha256"),
            "changed_sources": data.get("changed_sources")}


def main(argv=None) -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--configs", default="baseline,A,B,C",
                        help="comma separated: " + ",".join(CONFIGS))
    parser.add_argument("--oracle-configs", default="baseline,A,B,C",
                        help="configurations that also get trace-on oracle runs")
    parser.add_argument("--routes", default=",".join(BEHAVIOUR_ROUTES))
    parser.add_argument("--oracle-routes", default=",".join(ORACLE_ROUTES))
    parser.add_argument("--manifest", default="")
    parser.add_argument("--label-prefix", default="",
                        help="prefix every report label, e.g. after a template change")
    parser.add_argument("--dry-run", action="store_true")
    args = parser.parse_args(argv)

    configs = [c.strip() for c in args.configs.split(",") if c.strip()]
    oracle_configs = {c.strip() for c in args.oracle_configs.split(",") if c.strip()}
    routes = [r.strip() for r in args.routes.split(",") if r.strip()]
    oracle_routes = [r.strip() for r in args.oracle_routes.split(",") if r.strip()]
    for config in configs:
        if config not in CONFIGS:
            raise SystemExit(f"unknown config {config}")

    manifest = {
        "schema_version": 1,
        "started_utc": datetime.now(timezone.utc).isoformat(),
        "generation_identity": generation_identity(),
        "configs": {},
    }
    try:
        for config in configs:
            values = set_selectors(config)
            print(f"[TRIAL] config={config} selectors={values}", flush=True)
            entry = {"selectors": values, "behaviour": [], "oracle": [],
                     "trace_runs": []}
            if args.dry_run:
                manifest["configs"][config] = entry
                continue
            set_trace(False)
            for route in routes:
                outcome = run_scenario(route)
                label = f"{args.label_prefix}{config}_{route}"
                report = extract_report(label, outcome["run_id"])
                outcome["report_oracle"] = report["oracle"]
                print(f"[TRIAL] {config} {route}: {outcome['verdict']} "
                      f"run={outcome['run_id']}", flush=True)
                entry["behaviour"].append(outcome)
            if config in oracle_configs:
                set_trace(True)
                for route in oracle_routes:
                    outcome = run_scenario(route)
                    label = f"{args.label_prefix}{config}_{route}_trace"
                    report = extract_report(label, outcome["run_id"])
                    outcome["report_oracle"] = report["oracle"]
                    print(f"[TRIAL] {config} {route} (trace): "
                          f"{outcome['verdict']} run={outcome['run_id']} "
                          f"oracle={report['oracle']}", flush=True)
                    entry["oracle"].append(outcome)
                    entry["trace_runs"].append(outcome["run_id"])
            manifest["configs"][config] = entry
    finally:
        set_trace(False)
        set_selectors("baseline")

    manifest["finished_utc"] = datetime.now(timezone.utc).isoformat()
    path = Path(args.manifest) if args.manifest else (
        RESULTS / f"_trial-manifest-{datetime.now().strftime('%Y%m%d_%H%M%S')}.json")
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(json.dumps(manifest, indent=2) + "\n", encoding="utf-8")
    print(f"[TRIAL] manifest {path}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
