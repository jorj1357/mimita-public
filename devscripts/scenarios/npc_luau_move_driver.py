#!/usr/bin/env python3
"""Gate-1 proof driver for R-NPC-MOVE-01 (issue-b3d7a9a0efb8, 2026-12-20).

Creates a fresh server Luau movement policy script for project
`npc-luau-move-proof`, attaches it to a living TDM NPC through
`mimita.npc.set_move_input`, drives live external edits of the script while the
NPC stays alive, and records script hashes, decision IDs, accepted inputs,
native applied rows, actual movement outcomes and reload evidence.

Usage:
  python devscripts/scenarios/npc_luau_move_driver.py --phase positive --build-id <id> --game-generation <gen>
  python devscripts/scenarios/npc_luau_move_driver.py --phase mutation --build-id <id> --game-generation <gen>
"""
from __future__ import annotations

import argparse
import datetime as dt
import hashlib
import json
import os
import subprocess
import sys
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
PROJECT = "npc-luau-move-proof"
SCRIPT_ID = "npc-move-policy"
WP_ROOT = Path(os.environ.get("LOCALAPPDATA", "")) / "Mimita" / "WorldProjects"
WORK_SCRIPT = WP_ROOT / PROJECT / "working" / "scripts" / f"{SCRIPT_ID}.luau"
MEASURE_DIR = ROOT / "docs" / "measurements"
MIN_MOVE_UNITS = 4.0


def move_policy_source(tag, mode):
    if mode == "v1":
        phases = "{ { x = 1, y = 0 }, { x = 0, y = 1 } }"
    elif mode == "v2":
        phases = "{ { x = -1, y = 0, dash = true }, { x = 0, y = -1, jump = true } }"
    elif mode == "wrong":
        # Deliberately wrong-direction policy mutation: moves +x while the
        # accepted movement policy expects the reversed (-x) direction.
        phases = "{ { x = 1, y = 0 } }"
    else:
        raise ValueError(mode)
    return f"""-- @bind world
-- @capabilities actor.get_state, log.warn, npc.clear_move_input, npc.set_move_input, world.find_actors, world.get_time
-- R-NPC-MOVE-01 movement policy slice (issue-b3d7a9a0efb8) revision {tag}.
-- Raw generic movement input only: no behavior preset, navigator or goal.
local MODE = "{mode}"
local PHASE_SECONDS = 1.5
local INPUT_SECONDS = 2.0
local TARGET_ACTOR_MIN = 200000
local PHASES = {phases}
local state = {{ actor = nil, key = nil, requested_at = -10.0, t0 = nil }}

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

mimita.on_tick(function()
    local now = mimita.world.get_time()
    local id = select_actor()
    if id == nil then return end
    local s = mimita.actor.get_state(id)
    if not s or not s.alive then return end
    if state.t0 == nil then state.t0 = now end
    local idx = math.floor((now - state.t0) / PHASE_SECONDS) % #PHASES + 1
    local p = PHASES[idx]
    if state.actor ~= id then
        state.actor = id
        state.key = nil
        state.requested_at = -10.0
    end
    local key = tostring(idx) .. "|" .. tostring(p.x) .. "," .. tostring(p.y) ..
        "|" .. tostring(p.jump) .. "|" .. tostring(p.dash)
    if state.key ~= key or now - state.requested_at >= INPUT_SECONDS - 0.25 then
        local applied = mimita.npc.set_move_input(id, {{
            x = p.x, y = p.y,
            jump = p.jump or false,
            dash = p.dash or false,
            down_dash = p.down_dash or false,
            duration_seconds = INPUT_SECONDS
        }})
        if applied and applied > 0 then
            state.key = key
            state.requested_at = now
            mimita.log.warn("move policy " .. MODE .. " actor=" .. tostring(id) ..
                " phase=" .. tostring(idx) .. " x=" .. tostring(p.x) ..
                " y=" .. tostring(p.y) ..
                " jump=" .. tostring(p.jump or false) ..
                " dash=" .. tostring(p.dash or false))
        end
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
            "created_utc": "2026-12-20T00:00:00Z", "format": 2, "head": None,
            "license": {"code_default": "MIT", "dependency_licenses": [],
                        "media_default": "CC-BY-4.0",
                        "status": "creator-confirmation-required"},
            "owner_account_id": "local", "parent": None, "project_id": PROJECT,
            "title": "NPC Luau movement proof", "updated_utc": "2026-12-20T00:00:00Z",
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
        time.sleep(0.12)
    return None


def start_run(args):
    cmd = [
        sys.executable, str(ROOT / "devscripts" / "dev-loop.py"),
        "--start-test-run", "--test-profile", "npc-luau-move-proof",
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


def row_iso(row):
    s = row.get("wall_time")
    return parse_iso(s) if s else None


def net_of(row):
    nd = f(row).get("net_displacement")
    if isinstance(nd, list) and len(nd) == 3:
        return nd
    return [0.0, 0.0, 0.0]


def request_of(row):
    x = float(f(row).get("x", 0.0))
    y = float(f(row).get("y", 0.0))
    return x, y


def dot_with_request(outcome_row):
    nx, ny, _ = net_of(outcome_row)
    rx, ry = request_of(outcome_row)
    rl = (rx * rx + ry * ry) ** 0.5
    if rl <= 0.0005:
        return 0.0
    return (nx * rx + ny * ry) / rl


def wait_applied(tail, source_hash, actor=None, timeout=45, decision_id=None, jump=None):
    def pred(r):
        if r.get("event") != "npc.move-input.applied":
            return False
        fr = f(r)
        if fr.get("source_hash") != source_hash:
            return False
        if actor is not None and fr.get("actor") != actor:
            return False
        if decision_id is not None and fr.get("decision_id") != decision_id:
            return False
        if jump is not None and bool(fr.get("jump")) != bool(jump):
            return False
        return True
    return wait_for(tail, pred, timeout)


def wait_decision_cycle(tail, source_hash, timeout=45):
    """Wait for an applied input under source_hash, join its accepted request
    and one-shot outcome rows by decision_id, and return all three."""
    app = wait_applied(tail, source_hash, timeout=timeout)
    if app is None:
        return None
    did = f(app).get("decision_id")
    actor = f(app).get("actor")
    acc = next((r for r in reversed(tail.rows)
                if r.get("event") == "luau.world.npc_move_input" and
                f(r).get("decision_id") == did and
                f(r).get("source_hash") == source_hash), None)
    out = wait_for(
        tail,
        lambda r: r.get("event") == "npc.move-input.outcome" and
        f(r).get("decision_id") == did and f(r).get("source_hash") == source_hash,
        timeout)
    return {"accepted": acc, "applied": app, "outcome": out,
            "decision_id": did, "actor": actor}


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--phase", choices=["positive", "mutation"], required=True)
    ap.add_argument("--build-id", required=True)
    ap.add_argument("--game-generation", type=int, required=True)
    args = ap.parse_args()

    results = []
    evidence = {"phase": args.phase, "started_utc": iso(now_utc()), "edits": []}

    def record(aid, passed, expected, actual, detail=""):
        results.append({"id": aid, "passed": bool(passed), "expected": expected,
                        "actual": actual, "detail": detail})

    v1 = move_policy_source("v1-east-north", "v1")
    v2 = move_policy_source("v2-west-south-dash-jump", "v2")
    v3 = move_policy_source("v3-restored-west-south", "v2")
    vbad = v2.replace("local PHASE_SECONDS = 1.5", "local PHASE_SECONDS = = 1.5", 1)
    vmut = move_policy_source("mut-wrong-direction", "wrong")
    h1, h2, h3, hbad, hmut = (sha256_text(x) for x in (v1, v2, v3, vbad, vmut))

    initial, initial_hash = (v1, h1) if args.phase == "positive" else (vmut, hmut)
    install_project_initial(initial)
    run = start_run(args)
    run_id = run["run_id"]
    evidence.update({
        "run_id": run_id, "run_dir": run.get("run_dir"),
        "build_identity": run.get("build_identity"),
        "server_journal": run.get("server_journal_path"),
        "client_journal": run.get("client_journal_path"),
        "policy_sources": {"v1": h1, "v2": h2, "v3": h3, "invalid": hbad,
                           "mutation": hmut},
    })
    tail = JournalTail(Path(run["server_journal_path"]))

    try:
        loaded = wait_for(
            tail,
            lambda r: r.get("event") == "luau.script.loaded" and
            f(r).get("script_id") == SCRIPT_ID and
            f(r).get("source_hash") == initial_hash,
            120)
        record("NPCMOVE-LOAD-01", loaded is not None,
               f"luau.script.loaded script_id={SCRIPT_ID} source_hash={initial_hash[:12]}",
               "loaded" if loaded else "missing")

        first = wait_decision_cycle(tail, initial_hash, 60)
        if first and first["applied"]:
            did = first["decision_id"]
            actor = f(first["accepted"]).get("actor")
            ev_app = f(first["applied"])
            record("NPCMOVE-INPUT-01", True,
                   "accepted luau.world.npc_move_input with decision_id/source_hash/actor",
                   {"decision_id": did, "actor": actor,
                    "request": list(request_of(first["accepted"])),
                    "jump": ev_app.get("jump"), "dash": ev_app.get("dash")})
            record("NPCMOVE-APPLIED-01",
                   ev_app.get("decision_id") == did and ev_app.get("actor") == actor,
                   "npc.move-input.applied with same decision_id and actor",
                   {"decision_id": ev_app.get("decision_id"), "actor": ev_app.get("actor"),
                    "tick": first["applied"].get("tick"),
                    "pos": ev_app.get("pos"), "velocity": ev_app.get("velocity")})
            out = first["outcome"]
            if out is not None:
                nx, ny, _ = net_of(out)
                dot = dot_with_request(out)
                rx, ry = request_of(out)
                record("NPCMOVE-MOVE-01",
                       dot >= MIN_MOVE_UNITS and f(out).get("applied") is True and
                       int(f(out).get("applied_ticks") or 0) >= 10 and
                       (rx > 0.5 and nx >= MIN_MOVE_UNITS or
                        ry > 0.5 and ny >= MIN_MOVE_UNITS),
                       f"actual displacement follows authored direction by >= {MIN_MOVE_UNITS} units",
                       {"decision_id": did, "outcome": f(out).get("outcome"),
                        "request": [rx, ry], "net_displacement": [nx, ny],
                        "dot_with_request": round(dot, 2),
                        "applied_ticks": f(out).get("applied_ticks"),
                        "path_distance_units": f(out).get("path_distance_units"),
                        "start_pos": f(out).get("start_pos"),
                        "end_pos": f(out).get("end_pos"),
                        "tick": out.get("tick")})
                v1_dir = {"decision_id": did, "actor": actor,
                          "request": [rx, ry], "net": [nx, ny]}
            else:
                v1_dir = None
                record("NPCMOVE-MOVE-01", False, "outcome with displacement", "timeout")
        else:
            v1_dir = None
            actor = None
            record("NPCMOVE-INPUT-01", False, "accepted input", "timeout")
            record("NPCMOVE-APPLIED-01", False, "applied row", "timeout")
            record("NPCMOVE-MOVE-01", False, "outcome", "timeout")

        if args.phase == "positive":
            t_edit = now_utc()
            atomic_write(WORK_SCRIPT, v2)
            evidence["edits"].append({"step": "edit_valid_v2", "at": iso(t_edit), "to_hash": h2})
            reload2 = wait_for(
                tail,
                lambda r: r.get("event") == "luau.script.reloaded" and
                f(r).get("script_id") == SCRIPT_ID and f(r).get("to_hash") == h2,
                20)
            if reload2:
                save_ms = (row_iso(reload2) - t_edit).total_seconds() * 1000.0 if row_iso(reload2) else None
                record("NPCMOVE-EDIT-01",
                       f(reload2).get("from_hash") == h1 and
                       f(reload2).get("reload_latency_ms", 99999) <= 1000,
                       "luau.script.reloaded H1->H2 with host reload_latency_ms <= 1000 and save-to-activation",
                       {"from_hash": f(reload2).get("from_hash"),
                        "to_hash": f(reload2).get("to_hash"),
                        "reload_latency_ms": f(reload2).get("reload_latency_ms"),
                        "save_to_activation_ms": round(save_ms, 1) if save_ms is not None else None,
                        "tick": reload2.get("tick")})
            else:
                record("NPCMOVE-EDIT-01", False, "reload H1->H2", "timeout")

            second = wait_decision_cycle(tail, h2, 45)
            if second and second["applied"]:
                did2 = second["decision_id"]
                a2 = f(second["applied"])
                r2 = f(second["accepted"])
                actor2 = a2.get("actor")
                record("NPCMOVE-EDIT-INPUT-02",
                       actor2 == actor and float(r2.get("x", 0.0)) <= -0.5 and
                       bool(r2.get("dash")) is True,
                       "accepted H2 input on same actor with reversed direction (-x) and dash flag",
                       {"decision_id": did2, "actor": actor2,
                        "request": list(request_of(second["accepted"])),
                        "jump": r2.get("jump"), "dash": r2.get("dash")})
                record("NPCMOVE-EDIT-APPLIED-02",
                       a2.get("decision_id") == did2 and a2.get("source_hash") == h2,
                       "npc.move-input.applied same H2 decision_id",
                       {"decision_id": a2.get("decision_id"), "tick": second["applied"].get("tick"),
                        "pos": a2.get("pos"), "jump": a2.get("jump"), "dash": a2.get("dash")})
                out2 = second["outcome"]
                if out2 is not None:
                    nx, ny, _ = net_of(out2)
                    dot = dot_with_request(out2)
                    record("NPCMOVE-EDIT-MOVE-02",
                           dot >= MIN_MOVE_UNITS and nx <= -MIN_MOVE_UNITS and
                           f(out2).get("applied") is True,
                           f"actual H2 displacement reversed to -x by >= {MIN_MOVE_UNITS} units",
                           {"decision_id": did2, "outcome": f(out2).get("outcome"),
                            "request": list(request_of(out2)),
                            "net_displacement": [nx, ny],
                            "dot_with_request": round(dot, 2),
                            "applied_ticks": f(out2).get("applied_ticks"),
                            "path_distance_units": f(out2).get("path_distance_units"),
                            "start_pos": f(out2).get("start_pos"),
                            "end_pos": f(out2).get("end_pos"),
                            "tick": out2.get("tick")})
                else:
                    record("NPCMOVE-EDIT-MOVE-02", False, "H2 outcome", "timeout")
                # The second H2 phase carries jump=true; prove that generic flag
                # reaches the shared movement execution boundary as well.
                jumped = wait_for(
                    tail,
                    lambda r: r.get("event") == "npc.move-input.applied" and
                    f(r).get("source_hash") == h2 and bool(f(r).get("jump")) is True and
                    f(r).get("decision_id") != did2,
                    30)
                record("NPCMOVE-EDIT-JUMP-02", jumped is not None,
                       "npc.move-input.applied under H2 with jump=true",
                       {"found": jumped is not None,
                        "decision_id": f(jumped).get("decision_id") if jumped else None,
                        "x": f(jumped).get("x") if jumped else None,
                        "y": f(jumped).get("y") if jumped else None,
                        "jump": f(jumped).get("jump") if jumped else None})
            else:
                record("NPCMOVE-EDIT-INPUT-02", False, "accepted H2 input", "timeout")
                record("NPCMOVE-EDIT-APPLIED-02", False, "applied H2", "skipped")
                record("NPCMOVE-EDIT-MOVE-02", False, "H2 displacement", "skipped")
                record("NPCMOVE-EDIT-JUMP-02", False, "H2 jump row", "skipped")

            # Invalid syntax edit: rejected, active H2 continues.
            t_bad = now_utc()
            atomic_write(WORK_SCRIPT, vbad)
            evidence["edits"].append({"step": "edit_invalid_syntax", "at": iso(t_bad), "new_hash": hbad})
            rej = wait_for(
                tail,
                lambda r: r.get("event") == "code_editor.live_reload.rejected" and
                f(r).get("new_hash") == hbad,
                20)
            bad_used = [r for r in tail.rows
                        if r.get("event") in ("luau.world.npc_move_input",
                                              "npc.move-input.applied") and
                        f(r).get("source_hash") == hbad]
            record("NPCMOVE-ROLLBACK-01", rej is not None and not bad_used,
                   "code_editor.live_reload.rejected new_hash=Hbad active_hash=H2; no input uses Hbad",
                   {"rejected": rej is not None,
                    "reason": f(rej).get("reason") if rej else None,
                    "active_hash": f(rej).get("active_hash") if rej else None,
                    "error": f(rej).get("error") if rej else None,
                    "bad_hash_inputs": len(bad_used)})
            rej_tick = int(rej.get("tick") or 0) if rej else 0
            old_alive = wait_for(
                tail,
                lambda r: f(r).get("source_hash") == h2 and
                int(r.get("tick") or 0) > rej_tick and
                r.get("event") in ("luau.world.npc_move_input",
                                   "npc.move-input.applied",
                                   "luau.api.call"),
                20)
            record("NPCMOVE-ROLLBACK-02", old_alive is not None,
                   "active H2 revision continues emitting movement input events after rejected edit",
                   {"event": old_alive.get("event") if old_alive else None,
                    "source_hash": f(old_alive).get("source_hash") if old_alive else None,
                    "tick": old_alive.get("tick") if old_alive else None})

            # Repair edit: H2 -> H3, reversed movement resumes.
            t_rep = now_utc()
            atomic_write(WORK_SCRIPT, v3)
            evidence["edits"].append({"step": "edit_repaired_v3", "at": iso(t_rep), "to_hash": h3})
            reload3 = wait_for(
                tail,
                lambda r: r.get("event") == "luau.script.reloaded" and
                f(r).get("script_id") == SCRIPT_ID and f(r).get("to_hash") == h3,
                20)
            record("NPCMOVE-REPAIR-01", reload3 is not None and
                   f(reload3).get("from_hash") == h2,
                   "luau.script.reloaded H2->H3 after repair",
                   {"from_hash": f(reload3).get("from_hash") if reload3 else None,
                    "to_hash": f(reload3).get("to_hash") if reload3 else None,
                    "reload_latency_ms": f(reload3).get("reload_latency_ms") if reload3 else None})
            third = wait_decision_cycle(tail, h3, 45) if reload3 else None
            if third and third["applied"] and third["outcome"]:
                nx, ny, _ = net_of(third["outcome"])
                dot = dot_with_request(third["outcome"])
                record("NPCMOVE-REPAIR-02",
                       dot >= MIN_MOVE_UNITS and nx <= -MIN_MOVE_UNITS and
                       f(third["outcome"]).get("applied") is True,
                       "repaired H3 decision applies and reverses actual displacement",
                       {"decision_id": third["decision_id"],
                        "outcome": f(third["outcome"]).get("outcome"),
                        "request": list(request_of(third["outcome"])),
                        "net_displacement": [nx, ny],
                        "dot_with_request": round(dot, 2),
                        "applied_ticks": f(third["outcome"]).get("applied_ticks"),
                        "tick": third["outcome"].get("tick")})
            else:
                record("NPCMOVE-REPAIR-02", False, "H3 applied+outcome", "timeout")

            respawns = [r for r in tail.rows
                        if r.get("event") == "npc.respawn" and
                        (f(r).get("actor") == actor or f(r).get("npc_id") == actor)]
            spawns = [r for r in tail.rows
                      if r.get("event") == "npc.spawn.resolved" and
                      f(r).get("npc_id") == actor]
            record("NPCMOVE-IDENTITY-01", not respawns and len(spawns) <= 1 and actor is not None,
                   "same actor id alive across live edits with no respawn",
                   {"actor": actor, "spawn_resolved_rows": len(spawns),
                    "respawn_rows": len(respawns)})
        else:
            # Mutation phase: the wrong-direction policy (+x) must NOT produce
            # the expected authored -x displacement; assertion fails as
            # designed, then the restored -x policy passes.
            if first and first["outcome"] is not None:
                nx, ny, _ = net_of(first["outcome"])
                reversed_dot = -nx  # dot(net, expected -x) for unit -x
                record("NPCMOVE-MUTATION-MOVE-01",
                       reversed_dot >= MIN_MOVE_UNITS,
                       f"mutation decision {first['decision_id']} produces >= {MIN_MOVE_UNITS} units in the authored -x direction",
                       {"decision_id": first["decision_id"],
                        "net_displacement": [nx, ny],
                        "expected_direction": [-1.0, 0.0],
                        "dot_with_expected": round(reversed_dot, 2),
                        "applied_ticks": f(first["outcome"]).get("applied_ticks"),
                        "note": "deliberate wrong-direction policy mutation (+x); expected FAIL"})
            else:
                record("NPCMOVE-MUTATION-MOVE-01", False, "mutation outcome", "timeout")
            t_rep = now_utc()
            atomic_write(WORK_SCRIPT, v3)
            evidence["edits"].append({"step": "restore_after_mutation", "at": iso(t_rep), "to_hash": h3})
            reloadm = wait_for(
                tail,
                lambda r: r.get("event") == "luau.script.reloaded" and
                f(r).get("script_id") == SCRIPT_ID and f(r).get("to_hash") == h3,
                20)
            record("NPCMOVE-MUTATION-RESTORE-01", reloadm is not None,
                   "restored valid H3 policy reloads after mutation",
                   {"from_hash": f(reloadm).get("from_hash") if reloadm else None,
                    "to_hash": f(reloadm).get("to_hash") if reloadm else None})
            restored = wait_decision_cycle(tail, h3, 45) if reloadm else None
            if restored and restored["applied"] and restored["outcome"]:
                nx, ny, _ = net_of(restored["outcome"])
                dot = dot_with_request(restored["outcome"])
                record("NPCMOVE-MUTATION-RESTORE-02",
                       dot >= MIN_MOVE_UNITS and (nx <= -MIN_MOVE_UNITS or ny <= -MIN_MOVE_UNITS),
                       "restored H3 decision applies and moves in authored direction",
                       {"decision_id": restored["decision_id"],
                        "outcome": f(restored["outcome"]).get("outcome"),
                        "request": list(request_of(restored["outcome"])),
                        "net_displacement": [nx, ny],
                        "dot_with_request": round(dot, 2),
                        "applied_ticks": f(restored["outcome"]).get("applied_ticks"),
                        "tick": restored["outcome"].get("tick")})
            else:
                record("NPCMOVE-MUTATION-RESTORE-02", False, "H3 applied+outcome", "timeout")
    finally:
        time.sleep(0.5)
        evidence["finished_utc"] = iso(now_utc())
        journal = Path(run["server_journal_path"])
        evidence["journal_bytes"] = journal.stat().st_size if journal.is_file() else 0
        stop_run(run_id)

    evidence["assertions"] = results
    if args.phase == "positive":
        evidence["verdict"] = "PASS" if results and all(r["passed"] for r in results) else "FAIL"
    else:
        mut = [r for r in results if r["id"] == "NPCMOVE-MUTATION-MOVE-01"]
        rest = [r for r in results if r["id"] != "NPCMOVE-MUTATION-MOVE-01"]
        mutation_failed = bool(mut) and not mut[0]["passed"]
        evidence["verdict"] = ("PASS" if mutation_failed and rest and
                               all(r["passed"] for r in rest) else "FAIL")
    MEASURE_DIR.mkdir(parents=True, exist_ok=True)
    out = MEASURE_DIR / f"{run_id}-npc-luau-move-gate1-{args.phase}.json"
    out.write_text(json.dumps(evidence, indent=2) + "\n", encoding="utf-8")
    print(json.dumps({"verdict": evidence["verdict"], "report": str(out),
                      "run_id": run_id,
                      "assertions": [{r["id"]: r["passed"]} for r in results]}, indent=2))
    return 0 if evidence["verdict"] == "PASS" else 1


if __name__ == "__main__":
    raise SystemExit(main())
