#!/usr/bin/env python3
"""Vehicle Match mutation checks (issue-e861af9f7a13).

Applies one bounded, reversible defect at a time to the authored Lua mode
scripts or the pinned model manifest, runs the named verification scenario
through the root dev-loop, requires a non-PASS verdict, then restores the
original bytes and re-checks the baseline scenario. Runtime mutations that
depend only on scripts/configs need no compiler invocation.
"""
from __future__ import annotations

import argparse
import json
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
LUA = ROOT / "scripts/modes/vehicle_match/init.luau"
ADAPTER = ROOT / "scripts/modes/whiskers_adapter.luau"
MANIFEST = ROOT / "config/models/whiskers_v5.json"

MUTATIONS = [
    {
        "id": "M-GOAL-DOUBLE-POINT",
        "file": LUA,
        "scenario": "devscripts/scenarios/vehicle_match_state_v1.json",
        "old": "state.blue_score = (tonumber(state.blue_score) or 0) + 1",
        "new": "state.blue_score = (tonumber(state.blue_score) or 0) + 2",
    },
    {
        "id": "M-WRONG-SCORER-ATTRIBUTION",
        "file": LUA,
        "scenario": "devscripts/scenarios/vehicle_match_state_v1.json",
        "old": '    local scorerName = "Unknown"',
        "new": '    local scorerName = "Wrong Scorer"',
    },
    {
        "id": "M-WRONG-SCORING-TEAM",
        "file": LUA,
        "scenario": "devscripts/scenarios/vehicle_match_state_v1.json",
        "old": "local scoringTeam = teamNameFromIdx(scoringTeamIdx)",
        "new": 'local scoringTeam = "orange"',
    },
    {
        "id": "M-POPULATION-LIMIT-EXCEEDED",
        "file": MANIFEST,
        "kind": "manifest_team_sizes",
        "scenario": "devscripts/scenarios/vehicle_match_playable_v1.json",
    },
    {
        "id": "M-TIMER-DECREMENT-DURING-KICKOFF",
        "file": LUA,
        "scenario": "devscripts/scenarios/vehicle_match_playable_v1.json",
        "old": "local function advanceKickoff(dt, tick, events)\n    state.phase_timer_ticks = (tonumber(state.phase_timer_ticks) or 0) - dt",
        "new": "local function advanceKickoff(dt, tick, events)\n    state.regulation_ticks = (tonumber(state.regulation_ticks) or 0) - dt\n    state.phase_timer_ticks = (tonumber(state.phase_timer_ticks) or 0) - dt",
    },
    {
        "id": "M-INFINITE-BOOST-LEAK-ACTIVE",
        "file": LUA,
        "scenario": "devscripts/scenarios/vehicle_match_playable_v1.json",
        "old": "    enterPhase(PHASE_ACTIVE, 0, tick, events,\n        state.overtime and \"overtime_kickoff_go\" or \"kickoff_go\")",
        "new": "    enterPhase(PHASE_ACTIVE, 0, tick, events,\n        state.overtime and \"overtime_kickoff_go\" or \"kickoff_go\")\n    setBoostPolicyAll(readAllVehicles(mimita.vehicle.bot_config()), \"infinite\", events, state.round, PHASE_ACTIVE)",
    },
    {
        "id": "M-SPLIT-VEHICLE-RELEASE",
        "file": LUA,
        "scenario": "devscripts/scenarios/vehicle_match_playable_v1.json",
        "old": "            if mimita.vehicle.set_input_gate(v.handle, false) then\n                released[#released + 1] = v.id\n            end",
        "new": "            if mimita.vehicle.set_input_gate(v.handle, false) then\n                released[#released + 1] = v.id\n            end\n            if #released >= 1 then break end",
    },
    {
        "id": "M-OVERTIME-GOAL-NOT-ENDING-ROUND",
        "file": LUA,
        "scenario": "devscripts/scenarios/vehicle_match_state_v1.json",
        "old": "local winnerNow = state.overtime == true",
        "new": "local winnerNow = false",
    },
    {
        "id": "M-ROUND-RESET-REMOVES-PARTICIPANTS",
        "file": LUA,
        "scenario": "devscripts/scenarios/vehicle_match_state_v1.json",
        "old": "    setBoostPolicyAll(participants, \"infinite\", events, state.round, PHASE_INTERMISSION)\n    setGates(participants, false)",
        "new": "    for _, v in ipairs(participants) do\n        if v.obs and v.obs.controller and v.obs.controller.kind == \"bot\" then\n            mimita.vehicle.release_controller(v.handle, v.obs.controller)\n            mimita.vehicle.despawn(v.handle)\n        end\n    end\n    setBoostPolicyAll(participants, \"infinite\", events, state.round, PHASE_INTERMISSION)\n    setGates(participants, false)",
    },
    {
        "id": "M-PRERECORDED-CONSTANT-AI-ACTION",
        "file": ADAPTER,
        "scenario": "devscripts/scenarios/vehicle_match_playable_v1.json",
        "old": "    local row = ACTIONS[bestIndex]",
        "new": "    local row = ACTIONS[17]",
    },
    {
        "id": "M-FABRICATED-SAVE-NO-CONTACT",
        "file": LUA,
        "scenario": "devscripts/scenarios/vehicle_match_state_v1.json",
        "old": "    if processGoal(tick, ballObs, events) then return end",
        "new": "    if processGoal(tick, ballObs, events) then return end\n    if state.phase == PHASE_ACTIVE and not state.__mut_save then\n        state.__mut_save = true\n        emit(events, \"vehicle.match.save\", {round = state.round, phase = state.phase, tick = tick, touch_id = 0, save_id = 0})\n    end",
    },
    {
        "id": "M-FABRICATED-GOAL-NO-CROSSING",
        "file": LUA,
        "scenario": "devscripts/scenarios/vehicle_match_state_v1.json",
        "old": "    if processGoal(tick, ballObs, events) then return end",
        "new": "    if processGoal(tick, ballObs, events) then return end\n    if state.phase == PHASE_ACTIVE and not state.__mut_goal then\n        state.__mut_goal = true\n        state.blue_score = (tonumber(state.blue_score) or 0) + 1\n        emit(events, \"vehicle.goal.accepted\", {round = state.round, phase = state.phase, tick = tick, goal_id = \"\", scoring_team = \"blue\", blue_score = state.blue_score, orange_score = state.orange_score})\n    end",
    },
    {
        "id": "M-UI-WRONG-TEAM-COLOR",
        "file": LUA,
        "scenario": "devscripts/scenarios/vehicle_match_ui_2v2_v1.json",
        "old": "        blue = {color = {0.25, 0.58, 1.0, 1.0}},",
        "new": "        blue = {color = {1.0, 0.18, 0.16, 1.0}},",
    },
    {
        "id": "M-UI-MISSING-NAMETAGS",
        "file": LUA,
        "scenario": "devscripts/scenarios/vehicle_match_ui_1v1_v1.json",
        "old": "    local ok, err = mimita.world.set_labels(labels)",
        "new": "    local ok, err = mimita.world.set_labels({})",
    },
    {
        "id": "M-UI-STALE-ENTITY-ATTACHMENT",
        "file": LUA,
        "scenario": "devscripts/scenarios/vehicle_match_ui_2v2_v1.json",
        "old": "    if lastNametagKey == key then return end\n    lastNametagKey = key",
        "new": "    if lastNametagKey == key then return end\n    if lastNametagKey ~= nil and lastNametagKey ~= \"\" and #labels > 0 then return end\n    lastNametagKey = key",
    },
    {
        "id": "M-UI-WRONG-PRESET-POPULATION",
        "file": ROOT / "devscripts/dev-launch-modes.json",
        "scenario": "devscripts/scenarios/vehicle_match_ui_2v2_v1.json",
        "old": "\"MIMITA_VEHICLE_MATCH_PRESET\": \"2v2\"",
        "new": "\"MIMITA_VEHICLE_MATCH_PRESET\": \"1v1\"",
    },
]


def run_scenario(scenario: str, timeout: int = 300) -> tuple[str, dict | None, str]:
    import re as _re
    proc = subprocess.run(
        [sys.executable, "devscripts/dev-loop.py", "--scenario-file", scenario],
        cwd=ROOT, capture_output=True, text=True, timeout=timeout, encoding="utf-8", errors="replace",
    )
    verdict = ""
    payload = None
    text = proc.stdout + "\n" + proc.stderr
    m = _re.search(r"\[DEV SCENARIO RESULT\] verdict=(\S+) result=(.+)$", text, _re.M)
    if m:
        verdict = m.group(1).strip()
        try:
            payload = json.loads(Path(m.group(2).strip()).read_text(encoding="utf-8"))
        except (OSError, json.JSONDecodeError):
            payload = None
    if not verdict:
        verdict = "UNKNOWN"
    return verdict, payload, (proc.stdout + proc.stderr)[-4000:]


def apply_mutation(m: dict, original: bytes):
    if m.get("kind") == "manifest_team_sizes":
        doc = json.loads(original.decode("utf-8"))
        sizes = doc.setdefault("declared_team_sizes", [1, 2, 3])
        if 4 not in sizes:
            sizes.append(4)
        m["file"].write_text(json.dumps(doc, indent=2) + "\n", encoding="utf-8")
        return
    text = original.decode("utf-8").replace("\r\n", "\n")
    count = text.count(m["old"])
    if count != 1:
        raise RuntimeError(f"{m['id']}: expected one mutation site, found {count}")
    m["file"].write_text(text.replace(m["old"], m["new"], 1), encoding="utf-8", newline="\n")


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("--only", action="append", default=[])
    ap.add_argument("--baseline", action="store_true")
    ap.add_argument("--out", default=".dev/vehicle_match_mutations.json")
    args = ap.parse_args()
    selected = [m for m in MUTATIONS if not args.only or m["id"] in args.only]
    results = []
    baselines = {}
    if args.baseline:
        for scenario in sorted({m["scenario"] for m in selected}):
            verdict, payload, _ = run_scenario(scenario)
            baselines[scenario] = verdict
            print(f"[MUTATION] baseline {scenario}: {verdict}", flush=True)
            if verdict != "PASS":
                print("[MUTATION] baseline scenario did not pass; aborting", flush=True)
                return 2
    for m in selected:
        original = m["file"].read_bytes()
        try:
            apply_mutation(m, original)
            verdict, payload, tail = run_scenario(m["scenario"])
            detected = verdict != "PASS"
            record = {
                "id": m["id"], "file": str(m["file"].relative_to(ROOT)),
                "scenario": m["scenario"], "verdict": verdict,
                "detected": detected,
                "first_failed_assertion": next(
                    (a.get("assertion_id") for a in
                     (((payload or {}).get("observed_behavior") or {}).get("assertions")
                      or (payload or {}).get("assertions", []))
                     if not a.get("passed")), None) if payload else None,
                "tail": tail[-800:] if not detected else "",
            }
            results.append(record)
            print(f"[MUTATION] {m['id']}: verdict={verdict} detected={detected}", flush=True)
        except Exception as exc:
            results.append({"id": m["id"], "error": str(exc), "detected": False})
            print(f"[MUTATION] {m['id']}: ERROR {exc}", flush=True)
        finally:
            m["file"].write_bytes(original)
    Path(ROOT / args.out).parent.mkdir(parents=True, exist_ok=True)
    (ROOT / args.out).write_text(json.dumps(
        {"baselines": baselines, "results": results}, indent=2) + "\n", encoding="utf-8")
    failed = [r for r in results if not r.get("detected")]
    print(f"[MUTATION] detected={len(results) - len(failed)}/{len(results)} out={args.out}")
    return 0 if not failed else 1


if __name__ == "__main__":
    raise SystemExit(main())
