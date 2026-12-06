#!/usr/bin/env python3
"""Visible-run assertions for the client AI controller (Lane D / D7).

This reads a real client `events.jsonl` journal and asserts that the controller
performed the action and produced the expected result. It does not compile,
launch, or mutate anything. A scenario with no matching samples is
INCONCLUSIVE, never PASS.

Examples:
    python devscripts/check-client-ai-actions.py 20261206_182126 \
        --scenario teammate --scenario no-target

    python devscripts/check-client-ai-actions.py os.path/to/run \
        --scenario jump --min-rise 1.5

    python devscripts/check-client-ai-actions.py <run> --scenario all
"""

from __future__ import annotations

import argparse
import json
import sys
from dataclasses import dataclass, field
from pathlib import Path
from typing import Any, Iterable

ROOT = Path(__file__).resolve().parents[1]
LOGS = ROOT / "logs"
SCENARIOS = (
    "teammate",
    "no-target",
    "jump",
    "dash-jump",
    "air-strafe",
    "rocket-jump",
)


def resolve_run(value: str) -> Path:
    candidate = Path(value)
    if candidate.is_dir():
        return candidate
    matches = sorted(LOGS.glob(f"*/{value}"))
    if len(matches) == 1:
        return matches[0]
    if not matches:
        raise SystemExit(f"run not found: {value}")
    raise SystemExit(f"run id is ambiguous: {value}")


def iter_client_events(run_dir: Path) -> Iterable[dict[str, Any]]:
    for client in sorted(run_dir.glob("client-*")):
        for path in sorted(client.glob("events.jsonl")):
            try:
                with path.open("r", encoding="utf-8", errors="replace") as handle:
                    for line in handle:
                        line = line.strip()
                        if not line:
                            continue
                        try:
                            row = json.loads(line)
                        except json.JSONDecodeError:
                            continue
                        if isinstance(row, dict):
                            yield row
            except OSError:
                continue


def fields(row: dict[str, Any]) -> dict[str, Any]:
    value = row.get("fields")
    return value if isinstance(value, dict) else {}


def number(value: Any, default: float = 0.0) -> float:
    return float(value) if isinstance(value, (int, float)) else default


def position(row: dict[str, Any]) -> tuple[float, float, float] | None:
    value = fields(row).get("position") or fields(row).get("pos")
    if isinstance(value, list) and len(value) >= 3:
        try:
            return (float(value[0]), float(value[1]), float(value[2]))
        except (TypeError, ValueError):
            return None
    return None


@dataclass
class Result:
    scenario: str
    state: str = "INCONCLUSIVE"
    samples: int = 0
    failures: list[str] = field(default_factory=list)
    notes: list[str] = field(default_factory=list)

    def as_dict(self) -> dict[str, Any]:
        return {
            "scenario": self.scenario,
            "state": self.state,
            "samples": self.samples,
            "failures": self.failures,
            "notes": self.notes,
        }


def check_teammate(states: list[dict[str, Any]],
                   actions: list[dict[str, Any]]) -> Result:
    result = Result("teammate")
    result.samples = len(states)
    if not states:
        result.notes.append("no player.ai.state samples")
        return result
    for row in states:
        f = fields(row)
        if f.get("target_is_teammate"):
            result.failures.append(
                f"tick {row.get('tick')}: target {f.get('target_id')} is a teammate")
        if f.get("aim_mode") == "enemy" and f.get("target_is_teammate"):
            result.failures.append(
                f"tick {row.get('tick')}: enemy aim on a teammate")
    for row in actions:
        f = fields(row)
        if f.get("target_is_teammate"):
            result.failures.append(
                f"tick {row.get('tick')}: action targeted a teammate")
    result.state = "FAIL" if result.failures else "PASS"
    return result


def check_no_target(states: list[dict[str, Any]]) -> Result:
    result = Result("no-target")
    result.samples = len(states)
    if not states:
        result.notes.append("no player.ai.state samples")
        return result
    objective = 0
    moving = 0
    for row in states:
        f = fields(row)
        mode = f.get("aim_mode")
        if mode == "enemy":
            result.failures.append(
                f"tick {row.get('tick')}: enemy aim without a valid target")
        if mode == "objective":
            objective += 1
        move = f.get("move")
        if isinstance(move, list) and any(abs(number(v)) > 0.01 for v in move):
            moving += 1
    if objective == 0:
        result.notes.append("no objective aim samples")
    if moving == 0:
        result.failures.append("no forward movement samples")
    if objective == 0 and not result.failures:
        result.state = "INCONCLUSIVE"
    else:
        result.state = "FAIL" if result.failures else "PASS"
    return result


def check_jump(actions: list[dict[str, Any]], min_rise: float) -> Result:
    result = Result("jump")
    result.samples = len(actions)
    if not actions:
        result.notes.append("no player.ai.action samples")
        return result
    pressed = [r for r in actions
               if fields(r).get("jump_pressed") or fields(r).get("jump_held")]
    held = [r for r in actions if fields(r).get("jump_held")]
    if not pressed:
        result.failures.append("no jump action was pressed")
    for row in held:
        f = fields(row)
        if f.get("jump_input_mode") == "press" and number(f.get("jump_held_ticks")) > 3:
            result.failures.append(
                f"tick {row.get('tick')}: press jump held for "
                f"{f.get('jump_held_ticks')} ticks")
    zs = [p[2] for r in pressed if (p := position(r))]
    if len(zs) >= 2:
        rise = max(zs) - min(zs)
        result.notes.append(f"observed_z_span={rise:.2f}")
        if rise < min_rise:
            result.failures.append(
                f"jump z span {rise:.2f} m < required {min_rise:.2f} m")
    elif pressed:
        result.notes.append("no position samples around the jump")
    result.state = "FAIL" if result.failures else (
        "PASS" if pressed else "INCONCLUSIVE")
    return result


def check_dash_jump(actions: list[dict[str, Any]], min_move: float) -> Result:
    result = Result("dash-jump")
    result.samples = len(actions)
    if not actions:
        result.notes.append("no player.ai.action samples")
        return result
    pairs = [r for r in actions
             if fields(r).get("dash") and (fields(r).get("jump_held") or
                                           fields(r).get("jump_pressed"))]
    if not pairs:
        result.notes.append("no dash+jump pair")
        return result
    positions = [p for r in pairs if (p := position(r))]
    if len(positions) >= 2:
        dx = positions[-1][0] - positions[0][0]
        dy = positions[-1][1] - positions[0][1]
        travel = (dx * dx + dy * dy) ** 0.5
        result.notes.append(f"observed_planar_travel={travel:.2f}")
        if travel < min_move:
            result.failures.append(
                f"dash-jump travel {travel:.2f} m < required {min_move:.2f} m")
    result.state = "FAIL" if result.failures else "PASS"
    return result


def check_air_strafe(actions: list[dict[str, Any]]) -> Result:
    result = Result("air-strafe")
    result.samples = len(actions)
    if not actions:
        result.notes.append("no player.ai.action samples")
        return result
    strafes = [r for r in actions
               if fields(r).get("air_strafe") and fields(r).get("airborne")]
    result.notes.append(f"air_strafe_samples={len(strafes)}")
    if not strafes:
        result.notes.append("no airborne air-strafe sample")
        return result
    result.state = "PASS"
    return result


def check_rocket_jump(actions: list[dict[str, Any]], min_rise: float) -> Result:
    result = Result("rocket-jump")
    result.samples = len(actions)
    if not actions:
        result.notes.append("no player.ai.action samples")
        return result
    jumps = [r for r in actions if fields(r).get("rocket_jump")]
    if not jumps:
        result.notes.append("no rocket_jump action")
        return result
    zs = [p[2] for r in jumps if (p := position(r))]
    if len(zs) >= 2:
        rise = max(zs) - min(zs)
        result.notes.append(f"observed_z_span={rise:.2f}")
        if rise < min_rise:
            result.failures.append(
                f"rocket jump z span {rise:.2f} m < required {min_rise:.2f} m")
    result.state = "FAIL" if result.failures else "PASS"
    return result


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("run", help="run id or run directory")
    parser.add_argument("--scenario", action="append", choices=SCENARIOS + ("all",),
                        required=True)
    parser.add_argument("--min-rise", type=float, default=1.2,
                        help="minimum Z rise for jump/rocket-jump (m)")
    parser.add_argument("--min-move", type=float, default=2.0,
                        help="minimum planar travel for dash-jump (m)")
    parser.add_argument("--json", action="store_true", help="print JSON")
    args = parser.parse_args()

    run_dir = resolve_run(args.run)
    states: list[dict[str, Any]] = []
    actions: list[dict[str, Any]] = []
    for row in iter_client_events(run_dir):
        event = str(row.get("event") or "")
        if event == "player.ai.state":
            states.append(row)
        elif event == "player.ai.action":
            actions.append(row)

    wanted = list(SCENARIOS) if "all" in args.scenario else args.scenario
    checks = {
        "teammate": lambda: check_teammate(states, actions),
        "no-target": lambda: check_no_target(states),
        "jump": lambda: check_jump(actions, args.min_rise),
        "dash-jump": lambda: check_dash_jump(actions, args.min_move),
        "air-strafe": lambda: check_air_strafe(actions),
        "rocket-jump": lambda: check_rocket_jump(actions, args.min_rise),
    }
    results = [checks[name]() for name in wanted]
    payload = {
        "run_dir": str(run_dir),
        "states": len(states),
        "actions": len(actions),
        "results": [r.as_dict() for r in results],
    }
    if args.json:
        print(json.dumps(payload, indent=2))
    else:
        print(f"run: {run_dir}")
        print(f"player.ai.state={len(states)} player.ai.action={len(actions)}")
        for result in results:
            print(f"[{result.state}] {result.scenario} "
                  f"(samples={result.samples})")
            for note in result.notes:
                print(f"  note: {note}")
            for failure in result.failures:
                print(f"  FAIL: {failure}")
    return 1 if any(r.state == "FAIL" for r in results) else 0


if __name__ == "__main__":
    sys.exit(main())
