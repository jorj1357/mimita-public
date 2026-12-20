#!/usr/bin/env python3
"""Gate-1 proof driver for R-NPC-GOAL-01 (issue-b3d7a9a0efb8 phases 1-3).

Starts one isolated test run through the root dev-loop, drives live external
edits of the server Luau NPC navigation policy, and records causal evidence
from that run's server journal.

Usage:
  python npc_luau_gate1_driver.py --phase positive --build-id <id> --game-generation <gen>
  python npc_luau_gate1_driver.py --phase mutation --build-id <id> --game-generation <gen>
"""
from __future__ import annotations

import argparse
import datetime as dt
import hashlib
import json
import os
import shutil
import subprocess
import sys
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
PROJECT = "npc-luau-nav-proof"
SCRIPT_ID = "npc-nav-policy"
WP_ROOT = Path(os.environ.get("LOCALAPPDATA", "")) / "Mimita" / "WorldProjects"
WORK_SCRIPT = WP_ROOT / PROJECT / "working" / "scripts" / f"{SCRIPT_ID}.luau"
MEASURE_DIR = ROOT / "docs" / "measurements"

# Actor 200000 (TDM team 0 roster) spawns near (-5.55, -111.77, 282.80) on
# atdm. Goals are absolute world positions on the spawn lane so each leg is a
# short reachable trip before the other team's NPCs close in.
TARGET_A = (-5.55, -97.77, 282.80)
TARGET_B = (8.45, -111.77, 282.80)
# Unreachable by walking/navigation: 57 units above the spawn lane.
TARGET_MUTATION = (-5.55, -111.77, 340.0)


def policy_source(tag, target, recovery=True):
    return f"""-- @bind world
-- @capabilities actor.get_state, log.warn, npc.request_goal, world.find_actors, world.get_time
-- R-NPC-GOAL-01 navigation policy slice (issue-b3d7a9a0efb8) revision {tag}.
-- Server Luau chooses one NPC's destination and recovery from observed
-- position/progress; native navigation validates and executes movement.
local TARGET = {{ x = {target[0]}, y = {target[1]}, z = {target[2]} }}
local TOLERANCE = 2.0
local GOAL_SECONDS = 20.0
local STALL_SECONDS = 8.0
local RECOVERY_ENABLED = {"true" if recovery else "false"}
local RECOVERY_STEP = 8.0
local RECOVERY_SECONDS = 4.0
local TARGET_ACTOR_MIN = 200000

local state = {{
    actor = nil,
    key = nil,
    requested_at = -1,
    last_pos = nil,
    last_progress_at = 0,
    recovery_until = -1,
    recovery_count = 0,
    hold_at = -100.0,
}}

local function select_actor()
    local ids = mimita.world.find_actors({{ kind = "npc" }})
    local best = nil
    for i = 1, #ids do
        local id = ids[i]
        if id >= TARGET_ACTOR_MIN and (best == nil or id < best) then
            best = id
        end
    end
    return best
end

local function request(id, x, y, z, seconds, label, tol)
    mimita.log.warn("policy request " .. label .. " actor=" .. tostring(id) ..
        " target=" .. tostring(x) .. "," .. tostring(y) .. "," .. tostring(z))
    return mimita.npc.request_goal(id, {{
        kind = "reach", x = x, y = y, z = z,
        tolerance = tol or TOLERANCE, duration_seconds = seconds
    }})
end

local function request_main(id)
    local now = mimita.world.get_time()
    local applied = request(id, TARGET.x, TARGET.y, TARGET.z, GOAL_SECONDS, "main")
    if applied and applied > 0 then
        state.requested_at = now
        state.last_progress_at = now
        return true
    end
    return false
end

mimita.on_tick(function()
    local now = mimita.world.get_time()
    local id = select_actor()
    if id == nil then return end
    local s = mimita.actor.get_state(id)
    if not s or not s.alive then return end
    local key = tostring(TARGET.x) .. "," .. tostring(TARGET.y) .. "," ..
        tostring(TARGET.z) .. "," .. tostring(RECOVERY_ENABLED)
    if state.actor ~= id or state.key ~= key then
        if state.actor ~= id then
            state.actor = id
            state.recovery_until = -1
            state.recovery_count = 0
        end
        state.key = nil
        state.last_pos = {{ x = s.x, y = s.y, z = s.z }}
        if request_main(id) then
            state.key = key
            state.last_progress_at = now
        end
        return
    end
    local dx = TARGET.x - s.x
    local dy = TARGET.y - s.y
    local dist = math.sqrt(dx * dx + dy * dy)
    if state.last_pos then
        local mx = s.x - state.last_pos.x
        local my = s.y - state.last_pos.y
        if mx * mx + my * my >= 0.25 then
            state.last_progress_at = now
        end
    end
    state.last_pos = {{ x = s.x, y = s.y, z = s.z }}
    -- The native goal stays committed after the one-shot reached outcome, so
    -- the policy just stops renewing while the actor stands inside tolerance.
    if dist <= TOLERANCE then return end
    if state.recovery_until > 0 and now >= state.recovery_until then
        state.recovery_until = -1
        request_main(id)
        return
    end
    if now - state.requested_at >= GOAL_SECONDS - 1.0 then
        request_main(id)
        return
    end
    local stalled = (now - state.last_progress_at) >= STALL_SECONDS
    if RECOVERY_ENABLED and stalled and state.recovery_until < 0 and
        state.recovery_count < 3 then
        local len = math.max(dist, 0.001)
        local side = (id % 2 == 0) and 1.0 or -1.0
        local rx = s.x + (dx / len) * RECOVERY_STEP * 0.5 - (dy / len) * RECOVERY_STEP * side
        local ry = s.y + (dy / len) * RECOVERY_STEP * 0.5 + (dx / len) * RECOVERY_STEP * side
        local applied = request(id, rx, ry, TARGET.z, RECOVERY_SECONDS, "recovery")
        if applied and applied > 0 then
            state.recovery_count = state.recovery_count + 1
            state.recovery_until = now + RECOVERY_SECONDS
            state.last_progress_at = now
            state.requested_at = now
        end
        return
    end
end)
"""


def now_utc():
    return dt.datetime.now(dt.timezone.utc)


def iso(t):
    return t.isoformat(timespec="milliseconds").replace("+00:00", "Z")


def parse_iso(s):
    return dt.datetime.fromisoformat(s.replace("Z", "+00:00"))


def atomic_write(path: Path, text: str):
    path.parent.mkdir(parents=True, exist_ok=True)
    tmp = path.with_suffix(path.suffix + ".tmp-write")
    # Write exact UTF-8 bytes so the on-disk hash equals sha256_text(text);
    # Path.write_text would translate LF to CRLF on Windows.
    tmp.write_bytes(text.encode("utf-8"))
    os.replace(tmp, path)


def sha256_text(text):
    return hashlib.sha256(text.encode("utf-8")).hexdigest()


def install_project_initial(text: str):
    data = text.encode("utf-8")
    digest = hashlib.sha256(data).hexdigest()
    caps = []
    for line in text.splitlines():
        s = line.strip()
        if s.startswith("-- @capabilities"):
            caps = sorted({c.strip() for c in s[len("-- @capabilities"):].split(",") if c.strip()})
    blob_dir = WP_ROOT / "blobs" / "sha256"
    blob_dir.mkdir(parents=True, exist_ok=True)
    blob = blob_dir / digest
    if not blob.exists() or blob.read_bytes() != data:
        blob.write_bytes(data)
    working = WP_ROOT / PROJECT / "working"
    (working / "scripts").mkdir(parents=True, exist_ok=True)
    manifest = {"format": 1, "scripts": [{
        "script_id": SCRIPT_ID, "path": f"scripts/{SCRIPT_ID}.luau",
        "kind": "world", "context": "server", "api_version": "1",
        "capabilities": caps, "byte_length": len(data), "source_sha256": digest,
    }]}
    (working / "scripts.json").write_text(
        json.dumps(manifest, separators=(",", ":"), sort_keys=True) + "\n", encoding="utf-8")
    (working / "scripts" / f"{SCRIPT_ID}.luau").write_bytes(data)
    project_json = WP_ROOT / PROJECT / "project.json"
    if not project_json.is_file():
        project_json.write_text(json.dumps({
            "created_utc": "2026-12-19T20:00:00Z", "format": 2, "head": None,
            "license": {"code_default": "MIT", "dependency_licenses": [],
                        "media_default": "CC-BY-4.0",
                        "status": "creator-confirmation-required"},
            "owner_account_id": "local", "parent": None, "project_id": PROJECT,
            "title": "NPC Luau navigation proof", "updated_utc": "2026-12-19T20:00:00Z",
            "visibility": "local",
        }, separators=(",", ":"), sort_keys=True) + "\n", encoding="utf-8")
    return digest


class JournalTail:
    def __init__(self, path: Path):
        self.path = path
        self.offset = 0
        self.rows = []

    def poll(self):
        if not self.path.is_file():
            return []
        with self.path.open("rb") as fh:
            fh.seek(self.offset)
            data = fh.read()
        # Only consume complete lines; leave any trailing partial line.
        end = data.rfind(b"\n")
        if end < 0:
            return []
        consume = data[:end + 1]
        self.offset += len(consume)
        new = []
        for raw in consume.splitlines():
            if not raw.strip():
                continue
            try:
                row = json.loads(raw.decode("utf-8", errors="replace"))
            except json.JSONDecodeError:
                continue
            self.rows.append(row)
            new.append(row)
        return new


def wait_for(tail: JournalTail, pred, timeout, after_index=0):
    deadline = time.time() + timeout
    checked = after_index
    while time.time() < deadline:
        tail.poll()
        for row in tail.rows[checked:]:
            if pred(row):
                return row
        checked = len(tail.rows)
        time.sleep(0.15)
    return None


def start_run(args):
    cmd = [
        sys.executable, str(ROOT / "devscripts" / "dev-loop.py"),
        "--start-test-run", "--test-profile", "npc-luau-proof",
        "--test-launch-mode", "31", "--test-map", "atdm", "--test-headless",
        "--test-build-id", args.build_id,
        "--test-game-generation", str(args.game_generation), "--json",
    ]
    proc = subprocess.run(cmd, cwd=ROOT, capture_output=True, text=True, timeout=300)
    if proc.returncode != 0:
        raise RuntimeError(f"start-test-run failed: {proc.stdout}\n{proc.stderr}")
    return json.loads(proc.stdout)


def stop_run(run_id):
    subprocess.run([sys.executable, str(ROOT / "devscripts" / "dev-loop.py"),
                    "--stop-test-run", run_id], cwd=ROOT, capture_output=True, text=True, timeout=120)


def f(row):
    return row.get("fields", {}) if isinstance(row.get("fields"), dict) else {}


def wait_chain(tail, source_hash, timeout, target=None):
    """Wait for a reached outcome under source_hash (optionally for the authored
    target position) and join its accepted goal and native goal-changed rows."""
    def matches_target(r):
        if target is None:
            return True
        gp = f(r).get("goal_pos")
        if not isinstance(gp, list) or len(gp) != 3:
            return False
        dx = gp[0] - target[0]
        dy = gp[1] - target[1]
        return (dx * dx + dy * dy) <= 0.25
    out = wait_for(
        tail,
        lambda r: r.get("event") == "npc.goal.outcome" and
        f(r).get("outcome") == "reached" and
        f(r).get("source_hash") == source_hash and matches_target(r),
        timeout)
    if out is None:
        return None
    did = f(out).get("decision_id")
    goal = next((r for r in reversed(tail.rows)
                 if r.get("event") == "luau.world.npc_goal" and
                 f(r).get("decision_id") == did and
                 f(r).get("source_hash") == source_hash), None)
    changed = next((r for r in reversed(tail.rows)
                    if r.get("event") == "npc.goal-changed" and
                    f(r).get("goal_decision") == did), None)
    return {"outcome": out, "goal": goal, "changed": changed, "decision_id": did}


def row_iso(row):
    s = row.get("wall_time")
    return parse_iso(s) if s else None


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--phase", choices=["positive", "mutation"], required=True)
    ap.add_argument("--build-id", required=True)
    ap.add_argument("--game-generation", type=int, required=True)
    args = ap.parse_args()

    results = []  # assertion records
    evidence = {"phase": args.phase, "started_utc": iso(now_utc()), "edits": []}

    def record(assertion_id, passed, expected, actual, detail=""):
        results.append({"id": assertion_id, "passed": bool(passed),
                        "expected": expected, "actual": actual, "detail": detail})

    v1 = policy_source("v1-target-A", TARGET_A)
    v2 = policy_source("v2-target-B", TARGET_B)
    v3 = policy_source("v3-restored-target-A", TARGET_A)
    vmut = policy_source("mut-unreachable-no-recovery", TARGET_MUTATION, recovery=False)
    bad = v2.replace("local TOLERANCE = 2.0", "local TOLERANCE = = 2.0", 1)
    h1, h2, h3, hmut, hbad = (sha256_text(x) for x in (v1, v2, v3, vmut, bad))

    if args.phase == "positive":
        initial, initial_hash = v1, h1
    else:
        initial, initial_hash = vmut, hmut
    install_project_initial(initial)

    run = start_run(args)
    run_id = run["run_id"]
    evidence["run_id"] = run_id
    evidence["run_dir"] = run.get("run_dir")
    evidence["build_identity"] = run.get("build_identity")
    evidence["server_journal"] = run.get("server_journal_path")
    evidence["client_journal"] = run.get("client_journal_path")
    tail = JournalTail(Path(run["server_journal_path"]))

    try:
        loaded = wait_for(
            tail,
            lambda r: r.get("event") == "luau.script.loaded" and
            f(r).get("script_id") == SCRIPT_ID and f(r).get("source_hash") == initial_hash,
            120)
        record("NPCLUAU-LOAD-01", loaded is not None,
               f"luau.script.loaded script_id={SCRIPT_ID} source_hash={initial_hash[:12]}",
               "loaded" if loaded else "missing",
               iso(now_utc()))

        # Initial goal request (first accepted decision) and reached outcome.
        goal1 = wait_for(
            tail,
            lambda r: r.get("event") == "luau.world.npc_goal" and
            f(r).get("accepted") is True and f(r).get("source_hash") == initial_hash and
            f(r).get("script_id") == SCRIPT_ID,
            60)
        actor = None
        if goal1:
            d1 = f(goal1)["decision_id"]
            actor = f(goal1)["actor"]
            record("NPCLUAU-DECISION-01", True, "accepted script goal row",
                   {"decision_id": d1, "actor": actor,
                    "goal": [f(goal1).get(k) for k in ("x", "y", "z")]})
            changed1 = wait_for(
                tail,
                lambda r: r.get("event") == "npc.goal-changed" and
                f(r).get("goal_decision") == d1 and f(r).get("actor") == actor,
                10)
            record("NPCLUAU-ACTION-01", changed1 is not None and
                   f(changed1).get("goal_source") == "script" and
                   f(changed1).get("goal_script_hash") == initial_hash,
                   "npc.goal-changed goal_source=script with matching decision/hash",
                   {"found": changed1 is not None,
                    "goal_source": f(changed1).get("goal_source") if changed1 else None,
                    "goal_script_hash": f(changed1).get("goal_script_hash") if changed1 else None})
        else:
            record("NPCLUAU-DECISION-01", False, "accepted script goal row", "timeout")
            record("NPCLUAU-ACTION-01", False, "npc.goal-changed", "skipped: no goal")
        if args.phase == "positive":
            chain1 = wait_chain(tail, initial_hash, 45, TARGET_A) if goal1 else None
            record("NPCLUAU-OUTCOME-01", chain1 is not None,
                   "npc.goal.outcome reached for authored target A under initial script hash with joined goal/change rows",
                   {"found": chain1 is not None,
                    "decision_id": chain1["decision_id"] if chain1 else None,
                    "has_goal_row": bool(chain1 and chain1["goal"]),
                    "has_change_row": bool(chain1 and chain1["changed"]),
                    "pos": f(chain1["outcome"]).get("pos") if chain1 else None,
                    "distance_units": f(chain1["outcome"]).get("distance_units") if chain1 else None,
                    "tick": chain1["outcome"].get("tick") if chain1 else None})
        else:
            chain1 = None

        if args.phase == "positive":
            # Edit 1: new destination B (valid edit, same living NPC).
            t_edit = now_utc()
            atomic_write(WORK_SCRIPT, v2)
            evidence["edits"].append({"step": "edit_valid_B", "at": iso(t_edit), "to_hash": h2})
            reload2 = wait_for(
                tail,
                lambda r: r.get("event") == "luau.script.reloaded" and
                f(r).get("script_id") == SCRIPT_ID and f(r).get("to_hash") == h2,
                20)
            if reload2:
                save_ms = (row_iso(reload2) - t_edit).total_seconds() * 1000.0 if row_iso(reload2) else None
                record("NPCLUAU-EDIT-01",
                       f(reload2).get("from_hash") == h1 and
                       f(reload2).get("reload_latency_ms", 99999) <= 1000,
                       "reloaded H1->H2 with host reload_latency_ms <= 1000 and measured save->activation",
                       {"from_hash": f(reload2).get("from_hash"),
                        "to_hash": f(reload2).get("to_hash"),
                        "reload_latency_ms": f(reload2).get("reload_latency_ms"),
                        "save_to_activation_ms": round(save_ms, 1) if save_ms is not None else None,
                        "tick": reload2.get("tick")})
            else:
                record("NPCLUAU-EDIT-01", False, "luau.script.reloaded H1->H2", "timeout")

            goal2 = wait_for(
                tail,
                lambda r: r.get("event") == "luau.world.npc_goal" and
                f(r).get("source_hash") == h2 and f(r).get("accepted") is True,
                20)
            if goal2:
                d2 = f(goal2)["decision_id"]
                actor2 = f(goal2)["actor"]
                record("NPCLUAU-EDIT-DECISION-02",
                       actor2 == actor and f(goal2).get("x") == TARGET_B[0],
                       "accepted goal B with source_hash H2 on the same actor",
                       {"decision_id": d2, "actor": actor2,
                        "goal": [f(goal2).get(k) for k in ("x", "y", "z")]})
                changed2 = wait_for(
                    tail,
                    lambda r: r.get("event") == "npc.goal-changed" and
                    f(r).get("goal_decision") == d2 and f(r).get("actor") == actor2,
                    10)
                record("NPCLUAU-EDIT-ACTION-02", changed2 is not None and
                       f(changed2).get("goal_script_hash") == h2,
                       "npc.goal-changed goal_decision=d2 goal_script_hash=H2",
                       {"found": changed2 is not None,
                        "goal_source": f(changed2).get("goal_source") if changed2 else None})
                chain2 = wait_chain(tail, h2, 45, TARGET_B)
                record("NPCLUAU-EDIT-OUTCOME-02", chain2 is not None and
                       chain2["goal"] is not None and chain2["changed"] is not None,
                       f"reached outcome for authored target B under H2 joined to its accepted goal and goal-changed rows",
                       {"found": chain2 is not None,
                        "decision_id": chain2["decision_id"] if chain2 else None,
                        "has_goal_row": bool(chain2 and chain2["goal"]),
                        "has_change_row": bool(chain2 and chain2["changed"]),
                        "pos": f(chain2["outcome"]).get("pos") if chain2 else None,
                        "tick": chain2["outcome"].get("tick") if chain2 else None})
            else:
                record("NPCLUAU-EDIT-DECISION-02", False, "accepted goal B H2", "timeout")
                record("NPCLUAU-EDIT-ACTION-02", False, "goal-changed d2", "skipped")
                record("NPCLUAU-EDIT-OUTCOME-02", False, "reached d2", "skipped")

            # Edit 2: invalid script must be rejected and keep H2 active.
            t_bad = now_utc()
            atomic_write(WORK_SCRIPT, bad)
            evidence["edits"].append({"step": "edit_invalid_syntax", "at": iso(t_bad), "new_hash": hbad})
            rej = wait_for(
                tail,
                lambda r: r.get("event") == "code_editor.live_reload.rejected" and
                f(r).get("new_hash") == hbad,
                20)
            bad_used = [r for r in tail.rows
                        if r.get("event") == "luau.world.npc_goal" and f(r).get("source_hash") == hbad]
            record("NPCLUAU-ROLLBACK-01", rej is not None and not bad_used,
                   "code_editor.live_reload.rejected new_hash=Hbad active_hash=H2; no goal uses Hbad",
                   {"rejected": rej is not None,
                    "reason": f(rej).get("reason") if rej else None,
                    "active_hash": f(rej).get("active_hash") if rej else None,
                    "error": f(rej).get("error") if rej else None,
                    "bad_hash_goals": len(bad_used)})
            rej_tick = int(rej.get("tick") or 0) if rej else 0
            # The old revision keeps running and emitting events after rejection.
            old_alive = wait_for(
                tail,
                lambda r: f(r).get("source_hash") == h2 and
                int(r.get("tick") or 0) > rej_tick and
                r.get("event") in ("luau.api.call", "luau.world.npc_goal", "luau.script.print"),
                20)
            record("NPCLUAU-ROLLBACK-02", old_alive is not None,
                   "active H2 revision continues emitting events after rejected edit",
                   {"event": old_alive.get("event") if old_alive else None,
                    "source_hash": f(old_alive).get("source_hash") if old_alive else None,
                    "tick": old_alive.get("tick") if old_alive else None})

            # Edit 3: repaired valid policy reloads H2 -> H3 and restores goal A.
            t_rep = now_utc()
            atomic_write(WORK_SCRIPT, v3)
            evidence["edits"].append({"step": "edit_repaired_A", "at": iso(t_rep), "to_hash": h3})
            reload3 = wait_for(
                tail,
                lambda r: r.get("event") == "luau.script.reloaded" and
                f(r).get("script_id") == SCRIPT_ID and f(r).get("to_hash") == h3,
                20)
            record("NPCLUAU-REPAIR-01", reload3 is not None and
                   f(reload3).get("from_hash") == h2,
                   "luau.script.reloaded H2->H3 after repair",
                   {"from_hash": f(reload3).get("from_hash") if reload3 else None,
                    "to_hash": f(reload3).get("to_hash") if reload3 else None,
                    "reload_latency_ms": f(reload3).get("reload_latency_ms") if reload3 else None})
            chain3 = wait_chain(tail, h3, 45, TARGET_A) if reload3 else None
            record("NPCLUAU-REPAIR-02", chain3 is not None and
                   chain3["goal"] is not None and chain3["changed"] is not None,
                   "reached outcome for authored target A under repaired H3 joined to its accepted goal and goal-changed rows",
                   {"found": chain3 is not None,
                    "decision_id": chain3["decision_id"] if chain3 else None,
                    "has_goal_row": bool(chain3 and chain3["goal"]),
                    "has_change_row": bool(chain3 and chain3["changed"]),
                    "pos": f(chain3["outcome"]).get("pos") if chain3 else None,
                    "tick": chain3["outcome"].get("tick") if chain3 else None})
        else:
            # Mutation phase: unreachable target with recovery disabled must NOT
            # reach; the reached assertion is expected to FAIL here.
            goalm = wait_for(
                tail,
                lambda r: r.get("event") == "luau.world.npc_goal" and
                f(r).get("source_hash") == initial_hash and f(r).get("accepted") is True,
                20)
            if goalm:
                dm = f(goalm)["decision_id"]
                actor_m = f(goalm)["actor"]
                outcome_m = wait_for(
                    tail,
                    lambda r: r.get("event") == "npc.goal.outcome" and
                    f(r).get("decision_id") == dm and f(r).get("outcome") == "reached",
                    10)
                record("NPCLUAU-MUTATION-REACH-01", outcome_m is not None,
                       f"mutation decision {dm} reaches target within 10 s",
                       {"found": outcome_m is not None,
                        "decision_id": dm, "actor": actor_m,
                        "note": "deliberate wrong-policy mutation (unreachable target, recovery disabled); expected FAIL"})
            else:
                record("NPCLUAU-MUTATION-REACH-01", False, "mutation goal accepted", "timeout")
            # Restore accepted policy: reaches under restored hash H3.
            t_rep = now_utc()
            atomic_write(WORK_SCRIPT, v3)
            evidence["edits"].append({"step": "restore_after_mutation", "at": iso(t_rep), "to_hash": h3})
            reloadm = wait_for(
                tail,
                lambda r: r.get("event") == "luau.script.reloaded" and
                f(r).get("script_id") == SCRIPT_ID and f(r).get("to_hash") == h3,
                20)
            record("NPCLUAU-MUTATION-RESTORE-01", reloadm is not None,
                   "restored valid H3 policy reloads after mutation",
                   {"from_hash": f(reloadm).get("from_hash") if reloadm else None,
                    "to_hash": f(reloadm).get("to_hash") if reloadm else None})
            chainr = wait_chain(tail, h3, 45, TARGET_A) if reloadm else None
            record("NPCLUAU-MUTATION-RESTORE-02", chainr is not None and
                   chainr["goal"] is not None and chainr["changed"] is not None,
                   "reached outcome for authored target A under restored H3 joined to its accepted goal and goal-changed rows",
                   {"found": chainr is not None,
                    "decision_id": chainr["decision_id"] if chainr else None,
                    "has_goal_row": bool(chainr and chainr["goal"]),
                    "has_change_row": bool(chainr and chainr["changed"]),
                    "pos": f(chainr["outcome"]).get("pos") if chainr else None,
                    "tick": chainr["outcome"].get("tick") if chainr else None})
    finally:
        # Let the journal flush, then stop only this run.
        time.sleep(0.5)
        evidence["finished_utc"] = iso(now_utc())
        evidence["journal_bytes"] = Path(run["server_journal_path"]).stat().st_size if Path(run["server_journal_path"]).is_file() else 0
        stop_run(run_id)

    evidence["assertions"] = results
    if args.phase == "positive":
        evidence["verdict"] = "PASS" if all(r["passed"] for r in results) and results else "FAIL"
    else:
        mut = [r for r in results if r["id"] == "NPCLUAU-MUTATION-REACH-01"]
        rest = [r for r in results if r["id"] not in ("NPCLUAU-MUTATION-REACH-01",)]
        mutation_failed_as_expected = bool(mut) and not mut[0]["passed"]
        evidence["verdict"] = ("PASS" if mutation_failed_as_expected and
                               all(r["passed"] for r in rest) and rest else "FAIL")
    MEASURE_DIR.mkdir(parents=True, exist_ok=True)
    out = MEASURE_DIR / f"{run_id}-npc-luau-gate1-{args.phase}.json"
    out.write_text(json.dumps(evidence, indent=2) + "\n", encoding="utf-8")
    print(json.dumps({"verdict": evidence["verdict"], "report": str(out),
                      "run_id": run_id,
                      "assertions": [{r["id"]: r["passed"]} for r in results]}, indent=2))
    return 0 if evidence["verdict"] == "PASS" else 1


if __name__ == "__main__":
    raise SystemExit(main())
