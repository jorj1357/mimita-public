#!/usr/bin/env python3
"""Run, record, and compare scenario regression suites (RL and other suites).

Usage:
  python devscripts/rl-regression.py                      # latest verdicts
  python devscripts/rl-regression.py --run                # run the whole suite
  python devscripts/rl-regression.py --suite <manifest>   # select any suite manifest
  python devscripts/rl-regression.py --run --record .dev/rl-gold-baseline.json
  python devscripts/rl-regression.py --compare .dev/rl-gold-baseline.json
  python devscripts/rl-regression.py --only rocket_airroll_dir_v1,rocket_ball_hit_v1

The suite is a JSON manifest under `devscripts/scenarios/suites/`. The script
is named for its original RL suite but is manifest-driven and reuses existing
RL/network/animation manifests; `rocket_*` scenarios still receive the
dev-loop's RL arena/assertion-contract validation. Creative suites use the same
manifest/verdict/baseline contract (C14 must not add a parallel suite runner).

`--run` invokes the root dev-loop once per scenario (`--scenario-file`), which
runs each scenario in an isolated test run and writes a compact result under
`logs/<date>/<run>/scenario-results/`. This script never builds, never starts a
second dev-loop, and never edits a journal. It only reads results and, when
asked, drives the existing scenario entrypoint.

A recorded baseline stores one verdict per scenario. A later `--compare`
reports REGRESSION when a baseline PASS is now FAIL or INCONCLUSIVE. A scenario
whose verdict has both PASS and FAIL on the same build is recorded as UNSTABLE
instead of PASS, because its verdict is not reproducible yet.
"""

from __future__ import annotations

import argparse
import json
import subprocess
import sys
import time
from datetime import datetime, timezone
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
LOGS = ROOT / "logs"
SCENARIO_DIR = ROOT / "devscripts" / "scenarios"
SUITE_DIR = SCENARIO_DIR / "suites"
DEFAULT_SUITE = SUITE_DIR / "rl_gold_baseline_v1.json"
DEV_LOOP = ROOT / "devscripts" / "dev-loop.py"
VERDICTS = ("PASS", "FAIL", "INCONCLUSIVE")


def utc_now() -> str:
    return datetime.now(timezone.utc).strftime("%Y-%m-%dT%H:%M:%SZ")


def load_json(path: Path) -> dict:
    try:
        value = json.loads(path.read_text(encoding="utf-8"))
    except (OSError, json.JSONDecodeError) as error:
        raise SystemExit(f"cannot read {path}: {error}") from error
    if not isinstance(value, dict):
        raise SystemExit(f"expected a JSON object in {path}")
    return value


def load_suite(path: Path) -> dict:
    suite = load_json(path)
    entries = suite.get("scenarios")
    if not isinstance(entries, list) or not entries:
        raise SystemExit(f"suite has no scenarios: {path}")
    seen: set[str] = set()
    for entry in entries:
        scenario_id = entry.get("id") if isinstance(entry, dict) else None
        if not scenario_id:
            raise SystemExit(f"suite entry without an id: {entry!r}")
        if scenario_id in seen:
            raise SystemExit(f"duplicate scenario in suite: {scenario_id}")
        seen.add(scenario_id)
        if not (SCENARIO_DIR / f"{scenario_id}.json").is_file():
            raise SystemExit(f"missing scenario file: {SCENARIO_DIR / (scenario_id + '.json')}")
    return suite


def suite_ids(suite: dict) -> list[str]:
    return [entry["id"] for entry in suite["scenarios"]]


def read_result(path: Path) -> dict | None:
    try:
        data = json.loads(path.read_text(encoding="utf-8"))
    except (OSError, json.JSONDecodeError):
        return None
    if not isinstance(data, dict):
        return None
    if data.get("result") not in VERDICTS:
        return None
    if not data.get("test_id"):
        return None
    return data


def iter_result_files(ids: set[str]):
    if not LOGS.is_dir():
        return
    for path in LOGS.rglob("scenario-results/*.json"):
        if any(path.name.startswith(f"{scenario_id}-") for scenario_id in ids):
            yield path


def collect_latest(ids: set[str]) -> dict[str, dict]:
    """Latest complete result per scenario, ordered by run id."""
    latest: dict[str, tuple[tuple[str, float], dict]] = {}
    for path in iter_result_files(ids):
        data = read_result(path)
        if data is None or data["test_id"] not in ids:
            continue
        try:
            mtime = path.stat().st_mtime
        except OSError:
            mtime = 0.0
        key = (str(data.get("run_id") or ""), mtime)
        scenario_id = data["test_id"]
        if scenario_id not in latest or key > latest[scenario_id][0]:
            latest[scenario_id] = (key, data)
    return {scenario_id: data for scenario_id, (key, data) in latest.items()}


def verdict_history(scenario_id: str, build_id: str | None) -> set[str]:
    history: set[str] = set()
    for path in iter_result_files({scenario_id}):
        data = read_result(path)
        if data is None or data["test_id"] != scenario_id:
            continue
        if build_id and data.get("build_id") != build_id:
            continue
        history.add(data["result"])
    return history


def classify(baseline: str | None, current: str | None) -> str:
    if baseline is None:
        return "NO-BASELINE"
    if current is None:
        return "MISSING"
    if baseline == "UNSTABLE":
        return "UNSTABLE"
    if baseline == current:
        return "UNCHANGED"
    if baseline == "PASS":
        return "REGRESSION"
    if current == "PASS":
        return "IMPROVED"
    return "CHANGED"


def _selected_ids(suite: dict, only: str) -> list[str]:
    wanted = [item.strip() for item in only.split(",") if item.strip()]
    ids = suite_ids(suite)
    if not wanted:
        return ids
    unknown = sorted(set(wanted) - set(ids))
    if unknown:
        raise SystemExit(f"--only names scenarios outside the suite: {', '.join(unknown)}")
    return [scenario_id for scenario_id in ids if scenario_id in wanted]


def print_collected(suite: dict, latest: dict[str, dict]) -> None:
    print(f"{'SCENARIO':40} {'RESULT':13} {'GEN':5} {'RUN'}")
    for scenario_id in suite_ids(suite):
        data = latest.get(scenario_id)
        if data is None:
            print(f"{scenario_id:40} {'NO-RESULT':13} {'-':5} -")
            continue
        generation = data.get("game_generation")
        print(f"{scenario_id:40} {data['result']:13} "
              f"{str(generation if generation is not None else '-'):5} {data.get('run_id') or '-'}")


def record_baseline(suite: dict, latest: dict[str, dict], path: Path,
                    acceptance: str) -> dict:
    results: dict[str, dict] = {}
    builds: set[str] = set()
    generations: set[int] = set()
    for scenario_id in suite_ids(suite):
        data = latest.get(scenario_id)
        if data is None:
            results[scenario_id] = {"result": "MISSING"}
            continue
        build_id = data.get("build_id")
        if build_id:
            builds.add(build_id)
        generation = data.get("game_generation")
        if isinstance(generation, int):
            generations.add(generation)
        verdict = data["result"]
        history = verdict_history(scenario_id, build_id)
        if "PASS" in history and "FAIL" in history:
            verdict = "UNSTABLE"
        results[scenario_id] = {
            "result": verdict,
            "observed_result": data["result"],
            "run_id": data.get("run_id"),
            "build_id": build_id,
            "game_generation": generation,
        }
    baseline = {
        "schema_version": 1,
        "suite": suite["id"],
        "recorded_utc": utc_now(),
        "acceptance": acceptance,
        "builds": sorted(builds),
        "generations": sorted(generations),
        "results": results,
    }
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(json.dumps(baseline, indent=2) + "\n", encoding="utf-8")
    print(f"[RL-SUITE] baseline written: {path}")
    return baseline


def run_suite(suite: dict, ids: list[str], pause_seconds: float = 1.0) -> dict[str, dict]:
    if not DEV_LOOP.is_file():
        raise SystemExit(f"missing dev-loop entrypoint: {DEV_LOOP}")
    suite_dir = LOGS / datetime.now().strftime("%Y-%m-%d") / (
        datetime.now().strftime("%Y%m%d_%H%M%S") + "_suite")
    suite_dir.mkdir(parents=True, exist_ok=True)
    status_path = suite_dir / "scenario-suite.status.json"
    collected: dict[str, dict] = {}
    status = {
        "schema_version": 1,
        "suite": suite.get("id"),
        "started_utc": utc_now(),
        "updated_utc": utc_now(),
        "total": len(ids),
        "index": 0,
        "current": "",
        "mode": "headless",
        "visible_reason": "",
        "pause_seconds": pause_seconds,
        "state": "running",
        "results": {},
    }

    def write_status() -> None:
        status["updated_utc"] = utc_now()
        status_path.write_text(json.dumps(status, indent=2) + "\n",
                               encoding="utf-8")

    for index, scenario_id in enumerate(ids, 1):
        scenario_path = SCENARIO_DIR / f"{scenario_id}.json"
        try:
            scenario_data = json.loads(scenario_path.read_text(encoding="utf-8"))
        except (OSError, json.JSONDecodeError):
            scenario_data = {}
        launch = scenario_data.get("launch") if isinstance(
            scenario_data.get("launch"), dict) else {}
        mode = str(launch.get("visibility", "headless") or "headless").strip().lower()
        reason = str(launch.get("visible_reason", "") or "").strip()
        status.update({
            "index": index,
            "current": scenario_id,
            "mode": mode,
            "visible_reason": reason,
        })
        write_status()
        print(f"[RL-SUITE] {index}/{len(ids)} {scenario_id} ({mode})", flush=True)
        completed = subprocess.run(
            [sys.executable, str(DEV_LOOP), "--scenario-file", str(scenario_path)],
            cwd=ROOT,
        )
        latest = collect_latest({scenario_id})
        data = latest.get(scenario_id)
        if data is not None:
            collected[scenario_id] = data
        verdict = data["result"] if data else "NO-RESULT"
        run_id = data.get("run_id") if data else "-"
        status["results"][scenario_id] = {
            "verdict": verdict,
            "run_id": run_id,
            "mode": mode,
            "visible_reason": reason,
        }
        print(f"[RL-SUITE] {scenario_id}: {verdict} "
              f"(exit={completed.returncode}, run={run_id})", flush=True)
        write_status()
        if pause_seconds > 0 and index < len(ids):
            time.sleep(pause_seconds)
    status["state"] = "complete"
    write_status()
    print(f"[RL-SUITE] live status: {status_path}")
    return collected


def compare(baseline_path: Path, suite: dict, latest: dict[str, dict]) -> int:
    baseline = load_json(baseline_path)
    recorded = baseline.get("results")
    if not isinstance(recorded, dict):
        raise SystemExit(f"baseline has no results map: {baseline_path}")
    counts: dict[str, int] = {}
    failures: list[str] = []
    print(f"baseline: {baseline_path}  suite={baseline.get('suite')} "
          f"recorded={baseline.get('recorded_utc')}")
    print(f"{'SCENARIO':40} {'BASELINE':12} {'CURRENT':13} CLASS")
    for scenario_id in suite_ids(suite):
        entry = recorded.get(scenario_id) or {}
        baseline_verdict = entry.get("result")
        data = latest.get(scenario_id)
        current = data["result"] if data else None
        classification = classify(baseline_verdict, current)
        counts[classification] = counts.get(classification, 0) + 1
        if classification == "REGRESSION" or (
                classification == "MISSING" and baseline_verdict == "PASS"):
            failures.append(scenario_id)
        print(f"{scenario_id:40} {str(baseline_verdict or '-'):12} "
              f"{str(current or '-'):13} {classification}")
    summary = ", ".join(f"{key}={value}" for key, value in sorted(counts.items()))
    print(f"[RL-SUITE] {summary}")
    if failures:
        print(f"[RL-SUITE] REGRESSIONS: {', '.join(failures)}", file=sys.stderr)
        return 1
    return 0


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--suite", default=str(DEFAULT_SUITE))
    action = parser.add_mutually_exclusive_group()
    action.add_argument("--run", action="store_true",
                        help="run every selected scenario through the root dev-loop")
    action.add_argument("--compare", metavar="BASELINE",
                        help="compare the latest verdicts against a recorded baseline")
    parser.add_argument("--record", metavar="PATH",
                        help="write the collected verdicts as a baseline JSON")
    parser.add_argument("--only", default="",
                        help="comma-separated subset of suite scenario ids")
    parser.add_argument("--acceptance", default="candidate baseline; human feel acceptance pending",
                        help="acceptance note stored in the baseline")
    parser.add_argument("--pause", type=float, default=0.0,
                        help="seconds to pause between visible tests (default 0.0; headless is the default)")
    args = parser.parse_args(argv)

    suite = load_suite(Path(args.suite))
    ids = _selected_ids(suite, args.only)

    if args.run:
        collected = run_suite(suite, ids, pause_seconds=max(0.0, args.pause))
        latest = dict(collected)
    else:
        latest = collect_latest(set(ids))

    if args.compare:
        return compare(Path(args.compare), suite, latest)

    if not args.run:
        print_collected(suite, latest)
    if args.record:
        record_baseline(suite, latest, Path(args.record), args.acceptance)
    return 0


if __name__ == "__main__":
    sys.exit(main())
