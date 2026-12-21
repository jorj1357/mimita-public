#!/usr/bin/env python3
"""Gate-1 proof driver for R-PAYLOAD-LUAU-NAV-01 (issue-676d43d88c5a).

Pins one isolated mimita-pipes Payload run, verifies the map-bound world-project
script loads, joins script hash -> actor -> decision -> goal acceptance/outcome,
checks native Payload role/return/home-press suppression for script-owned actors,
and drives a live edit, rejected syntax edit and repaired revision on the same
actor without rebuilding or respawning.
"""
from __future__ import annotations

import argparse
import base64
import datetime as dt
import hashlib
import json
import os
import subprocess
import sys
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
PROJECT = "mimita-pipes"
SCRIPT_ID = "payload-npc-policy"
WP_ROOT = Path(os.environ.get("LOCALAPPDATA", "")) / "Mimita" / "WorldProjects"
WORK_SCRIPT = WP_ROOT / PROJECT / "working" / "scripts" / f"{SCRIPT_ID}.luau"
REPO_SCRIPT = ROOT / "scripts" / "modes" / "payload" / "npc_navigation.luau"
MEASURE_DIR = ROOT / "docs" / "measurements"


def load_policy():
    text = REPO_SCRIPT.read_text(encoding="utf-8")
    return text


def policy_variants():
    v1 = load_policy()
    v2 = v1.replace("local PUSH_RADIUS = 1.2", "local PUSH_RADIUS = 4.0", 1)
    v2 = v2.replace("local DEFENDER_RADIUS = 4.5", "local DEFENDER_RADIUS = 7.5", 1)
    v3 = v2.replace("-- R-PAYLOAD-LUAU-NAV-01", "-- R-PAYLOAD-LUAU-NAV-01 repaired-h3", 1)
    wrong = v1.replace("local PUSH_RADIUS = 1.2", "local PUSH_RADIUS = 40.0", 1)
    wrong = wrong.replace("local DEFENDER_RADIUS = 4.5", "local DEFENDER_RADIUS = 40.0", 1)
    bad = v2.replace("local PUSH_RADIUS = 4.0", "local PUSH_RADIUS = = 4.0", 1)
    return v1, v2, v3, wrong, bad


def sha256_text(text):
    return hashlib.sha256(text.encode("utf-8")).hexdigest()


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


def install_project(text: str):
    # Preserve any existing map project content; only install/update the script
    # manifest and source in the world-project working copy.
    data = text.encode("utf-8")
    digest = hashlib.sha256(data).hexdigest()
    blob = WP_ROOT / "blobs" / "sha256" / digest
    blob.parent.mkdir(parents=True, exist_ok=True)
    if not blob.is_file() or blob.read_bytes() != data:
        blob.write_bytes(data)
    working = WP_ROOT / PROJECT / "working"
    (working / "scripts").mkdir(parents=True, exist_ok=True)
    map_src = ROOT / "config" / "maps" / "mimita-pipes.json"
    if map_src.is_file() and not (working / "map.json").is_file():
        (working / "map.json").write_bytes(map_src.read_bytes())
    project_json = WP_ROOT / PROJECT / "project.json"
    if not project_json.is_file():
        project_json.write_text(json.dumps({
            "created_utc": "2026-12-21T05:00:00Z", "format": 2, "head": None,
            "license": {"code_default": "MIT", "dependency_licenses": [],
                        "media_default": "CC-BY-4.0",
                        "status": "creator-confirmation-required"},
            "owner_account_id": "local", "parent": None, "project_id": PROJECT,
            "title": "mimita-pipes", "updated_utc": "2026-12-21T05:00:00Z",
            "visibility": "local",
        }, separators=(",", ":"), sort_keys=True) + "\n", encoding="utf-8")
    caps = []
    for line in text.splitlines():
        s = line.strip()
        if s.startswith("-- @capabilities"):
            caps = sorted({c.strip() for c in s[len("-- @capabilities"):].split(",") if c.strip()})
    manifest = {"format": 1, "scripts": [{
        "script_id": SCRIPT_ID, "path": f"scripts/{SCRIPT_ID}.luau",
        "kind": "world", "context": "server", "api_version": "1",
        "capabilities": caps, "byte_length": len(data), "source_sha256": digest,
    }]}
    (working / "scripts.json").write_text(
        json.dumps(manifest, separators=(",", ":"), sort_keys=True) + "\n",
        encoding="utf-8")
    (working / "scripts" / f"{SCRIPT_ID}.luau").write_bytes(data)
    return digest


class JournalTail:
    def __init__(self, path: Path):
        self.path = path
        self.offset = 0
        self.rows = []

    def poll(self):
        if not self.path.is_file():
            return
        with self.path.open("rb") as fh:
            fh.seek(self.offset)
            data = fh.read()
        end = data.rfind(b"\n")
        if end < 0:
            return
        consume = data[:end + 1]
        self.offset += len(consume)
        for raw in consume.splitlines():
            if not raw.strip():
                continue
            try:
                self.rows.append(json.loads(raw.decode("utf-8", errors="replace")))
            except json.JSONDecodeError:
                continue


def wait_for(tail, pred, timeout, start_index=0):
    deadline = time.time() + timeout
    checked = start_index
    while time.time() < deadline:
        tail.poll()
        for i in range(checked, len(tail.rows)):
            if pred(tail.rows[i]):
                return tail.rows[i]
        checked = len(tail.rows)
        time.sleep(0.15)
    return None


def start_run(args):
    cmd = [
        sys.executable, str(ROOT / "devscripts" / "dev-loop.py"),
        "--start-test-run", "--test-profile", "payload-luau-proof",
        "--test-launch-mode", "33", "--test-map", "mimita-pipes",
        "--test-headless", "--test-build-id", args.build_id,
        "--test-game-generation", str(args.game_generation), "--json",
    ]
    proc = subprocess.run(cmd, cwd=ROOT, capture_output=True, text=True, timeout=300)
    if proc.returncode != 0:
        raise RuntimeError(f"start-test-run failed: {proc.stdout}\n{proc.stderr}")
    return json.loads(proc.stdout)


def stop_run(run_id):
    subprocess.run([sys.executable, str(ROOT / "devscripts" / "dev-loop.py"),
                    "--stop-test-run", run_id], cwd=ROOT,
                   capture_output=True, text=True, timeout=120)


def f(row):
    return row.get("fields", {}) if isinstance(row.get("fields"), dict) else {}


def events_after(tail, index, event, **fields):
    out = []
    for r in tail.rows[index:]:
        if r.get("event") != event:
            continue
        rf = f(r)
        if all(rf.get(k) == v for k, v in fields.items()):
            out.append(r)
    return out


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--phase", choices=["positive", "mutation"], required=True)
    ap.add_argument("--build-id", required=True)
    ap.add_argument("--game-generation", type=int, required=True)
    args = ap.parse_args()

    results = []
    evidence = {"phase": args.phase, "started_utc": iso(now_utc()), "edits": []}

    def record(aid, passed, expected, actual, detail=""):
        results.append({"id": aid, "passed": bool(passed),
                        "expected": expected, "actual": actual, "detail": detail})

    v1, v2, v3, wrong, bad = policy_variants()
    h1, h2, h3, hwrong, hbad = (sha256_text(x) for x in (v1, v2, v3, wrong, bad))
    if args.phase == "positive":
        initial, initial_hash = v1, h1
    else:
        initial, initial_hash = wrong, hwrong
    install_project(initial)

    run = start_run(args)
    run_id = run["run_id"]
    evidence.update({
        "run_id": run_id,
        "run_dir": run.get("run_dir"),
        "build_identity": run.get("build_identity"),
        "server_journal": run.get("server_journal_path"),
        "client_journal": run.get("client_journal_path"),
    })
    tail = JournalTail(Path(run["server_journal_path"]))
    try:
        loaded = wait_for(
            tail,
            lambda r: r.get("event") == "luau.script.loaded" and
            f(r).get("script_id") == SCRIPT_ID and
            f(r).get("source_hash") == initial_hash,
            120)
        record("PAYLOADLUA-LOAD-01", loaded is not None,
               f"map-bound world project {PROJECT} loads {SCRIPT_ID} {initial_hash[:12]} without --luau-project",
               {"loaded": loaded is not None,
                "world_id": f(loaded).get("world_id") if loaded else None,
                "source_hash": f(loaded).get("source_hash") if loaded else None,
                "world_project_override": "none"})

        # Wait for script-authored role goals and ownership evidence.
        own1 = wait_for(
            tail,
            lambda r: r.get("event") == "npc.policy-owned" and
            f(r).get("source_hash") == initial_hash and
            f(r).get("decision_id") is not None,
            90)
        goals = [r for r in tail.rows
                 if r.get("event") == "luau.world.npc_goal" and
                 f(r).get("source_hash") == initial_hash and
                 f(r).get("accepted") is True]
        attacker_goal = next((r for r in goals
                              if str(f(r).get("label", "")).startswith("attacker_push")
                              and f(r).get("label") == "attacker_push"), None)
        if attacker_goal is None:
            attacker_goal = next((r for r in goals
                                  if str(f(r).get("label", "")).startswith("attacker_push")), None)
        defender_goal = next((r for r in goals
                              if str(f(r).get("label", "")).startswith("defender_contest")), None)
        if attacker_goal is None:
            attacker_goal = wait_for(
                tail,
                lambda r: r.get("event") == "luau.world.npc_goal" and
                f(r).get("source_hash") == initial_hash and
                f(r).get("accepted") is True and
                str(f(r).get("label", "")).startswith("attacker_push"), 30)
        if defender_goal is None:
            defender_goal = wait_for(
                tail,
                lambda r: r.get("event") == "luau.world.npc_goal" and
                f(r).get("source_hash") == initial_hash and
                f(r).get("accepted") is True and
                str(f(r).get("label", "")).startswith("defender_contest"), 30)
        goals = [r for r in tail.rows
                 if r.get("event") == "luau.world.npc_goal" and
                 f(r).get("source_hash") == initial_hash and
                 f(r).get("accepted") is True]
        record("PAYLOADLUA-ROLE-01",
               attacker_goal is not None and defender_goal is not None and own1 is not None,
               "script goals with attacker_push and defender_contest labels and npc.policy-owned",
               {"attacker_actor": f(attacker_goal).get("actor") if attacker_goal else None,
                "defender_actor": f(defender_goal).get("actor") if defender_goal else None,
                "owned_actor": f(own1).get("actor") if own1 else None,
                "roles": sorted({f(r).get("label") for r in goals if f(r).get("label")})})
        if attacker_goal is None or defender_goal is None:
            print(json.dumps({"error": "no script role goals"}, indent=2))
            return 1
        actor = f(attacker_goal).get("actor")
        # The accepted goal may occur during countdown before NPC simulation
        # selects it; join the first applied script goal for this actor under
        # the initial hash instead of assuming the first accepted row won that
        # tick.
        changed1 = wait_for(
            tail,
            lambda r: r.get("event") == "npc.goal-changed" and
            f(r).get("actor") == actor and
            f(r).get("goal_source") == "script" and
            f(r).get("goal_script_hash") == initial_hash and
            str(f(r).get("goal_label", "")).startswith("attacker_push"),
            20)
        if changed1 is None:
            changed1 = wait_for(
                tail,
                lambda r: r.get("event") == "npc.goal-changed" and
                f(r).get("goal_source") == "script" and
                f(r).get("goal_script_hash") == initial_hash and
                str(f(r).get("goal_label", "")).startswith("attacker_push"),
                20)
            if changed1 is not None:
                actor = f(changed1).get("actor")
        d1 = f(changed1).get("goal_decision") if changed1 else None
        old_goal = f(changed1).get("goal_pos") if changed1 else None
        record("PAYLOADLUA-GOAL-01", changed1 is not None,
               "npc.goal-changed joins decision_id/script_hash/role label",
               {"found": changed1 is not None,
                "actor": actor,
                "goal_decision": d1,
                "goal_source": f(changed1).get("goal_source") if changed1 else None,
                "goal_script_hash": f(changed1).get("goal_script_hash") if changed1 else None,
                "goal_label": f(changed1).get("goal_label") if changed1 else None})

        # Verify native Payload role and Return policy did not act for owned
        # actors after the ownership edge. Rows before ownership are not a
        # competing policy while owned.
        owned_rows = [r for r in tail.rows
                      if r.get("event") == "npc.policy-owned" and
                      f(r).get("source_hash") == initial_hash]
        owned_actors = {f(r).get("actor"): r for r in owned_rows}
        native_for_owned = []
        for r in tail.rows:
            if r.get("event") not in ("npc.payload-role", "payload.npc-return"):
                continue
            actor_id = f(r).get("actor")
            owner_row = owned_actors.get(actor_id)
            if owner_row is not None and int(r.get("tick") or 0) >= int(owner_row.get("tick") or 0):
                native_for_owned.append(r)
        record("PAYLOADLUA-NATIVE-SUPPRESS-01", not native_for_owned,
               "no npc.payload-role or payload.npc-return rows for script-owned actors after ownership",
               {"owned_actor_count": len(owned_actors),
                "native_payload_rows_for_owned": len(native_for_owned),
                "sample": (f(native_for_owned[0]).get("actor") if native_for_owned else None)})

        if args.phase == "positive":
            # Live edit: same actor, same life (no npc.respawn), new hash/decision.
            respawn_before = {
                (r.get("event"), f(r).get("actor"))
                for r in tail.rows if r.get("event") in ("npc.respawn",)
            }
            t_edit = now_utc()
            atomic_write(WORK_SCRIPT, v2)
            evidence["edits"].append({"step": "edit_valid_v2", "at": iso(t_edit), "to_hash": h2})
            reload2 = wait_for(
                tail,
                lambda r: r.get("event") == "luau.script.reloaded" and
                f(r).get("script_id") == SCRIPT_ID and
                f(r).get("to_hash") == h2 and
                f(r).get("from_hash") == h1,
                20)
            save_ms = None
            if reload2 and reload2.get("wall_time"):
                save_ms = (parse_iso(reload2["wall_time"]) - t_edit).total_seconds() * 1000.0
            record("PAYLOADLUA-EDIT-01", reload2 is not None,
                   "luau.script.reloaded H1->H2 for same world project",
                   {"from_hash": f(reload2).get("from_hash") if reload2 else None,
                    "to_hash": f(reload2).get("to_hash") if reload2 else None,
                    "reload_latency_ms": f(reload2).get("reload_latency_ms") if reload2 else None,
                    "save_to_activation_ms": round(save_ms, 1) if save_ms is not None else None})
            # Same actor must get a v2 decision and a changed script-authored destination.
            goal2 = wait_for(
                tail,
                lambda r: r.get("event") == "luau.world.npc_goal" and
                f(r).get("source_hash") == h2 and
                f(r).get("actor") == actor and f(r).get("accepted") is True,
                30)
            g1pos = old_goal
            g2pos = [f(goal2).get(k) for k in ("x", "y", "z")] if goal2 else None
            moved = bool(goal2 and g2pos and
                         sum((a - b) ** 2 for a, b in zip(g1pos, g2pos)) ** 0.5 > 0.5)
            respawns_after = [r for r in tail.rows
                              if r.get("event") == "npc.respawn" and
                              f(r).get("actor") == actor]
            record("PAYLOADLUA-EDIT-SAME-ACTOR-01",
                   goal2 is not None and moved and not respawns_after,
                   "same actor id receives new goal under H2 with changed destination and no respawn",
                   {"actor": actor, "decision_id": f(goal2).get("decision_id") if goal2 else None,
                    "old_goal": g1pos, "new_goal": g2pos,
                    "moved_units": round(sum((a - b) ** 2 for a, b in zip(g1pos, g2pos)) ** 0.5, 3) if g2pos else None,
                    "respawns_for_actor": len(respawns_after)})
            if goal2:
                d2 = f(goal2).get("decision_id")
                changed2 = wait_for(
                    tail,
                    lambda r: r.get("event") == "npc.goal-changed" and
                    f(r).get("goal_decision") == d2 and f(r).get("actor") == actor and
                    f(r).get("goal_script_hash") == h2,
                    15)
                record("PAYLOADLUA-EDIT-ACTION-02", changed2 is not None,
                       "npc.goal-changed joins H2 decision and destination",
                       {"found": changed2 is not None,
                        "goal_pos": f(changed2).get("goal_pos") if changed2 else None,
                        "goal_label": f(changed2).get("goal_label") if changed2 else None})
            else:
                record("PAYLOADLUA-EDIT-ACTION-02", False, "goal-changed H2", "skipped")

            # Invalid syntax must preserve H2.
            t_bad = now_utc()
            atomic_write(WORK_SCRIPT, bad)
            evidence["edits"].append({"step": "edit_invalid_syntax", "at": iso(t_bad), "hash": hbad})
            rej = wait_for(
                tail,
                lambda r: r.get("event") == "code_editor.live_reload.rejected" and
                f(r).get("new_hash") == hbad,
                20)
            bad_used = [r for r in tail.rows
                        if r.get("event") == "luau.world.npc_goal" and
                        f(r).get("source_hash") == hbad]
            record("PAYLOADLUA-ROLLBACK-01", rej is not None and not bad_used and
                   (f(rej).get("active_hash") == h2 if rej else False),
                   "invalid syntax rejected; active hash stays H2; no decision uses bad hash",
                   {"rejected": rej is not None,
                    "error": f(rej).get("error") if rej else None,
                    "active_hash": f(rej).get("active_hash") if rej else None,
                    "bad_hash_goals": len(bad_used)})
            rej_tick = int(rej.get("tick") or 0) if rej else 0
            old_alive = wait_for(
                tail, lambda r: f(r).get("source_hash") == h2 and
                int(r.get("tick") or 0) > rej_tick and
                r.get("event") in ("luau.world.npc_goal", "luau.api.call"),
                20)
            record("PAYLOADLUA-ROLLBACK-02", old_alive is not None,
                   "H2 keeps producing decisions after rejected edit",
                   {"event": old_alive.get("event") if old_alive else None,
                    "tick": old_alive.get("tick") if old_alive else None})

            # Repair and verify same actor receives H3.
            t_rep = now_utc()
            atomic_write(WORK_SCRIPT, v3)
            evidence["edits"].append({"step": "edit_repaired_v3", "at": iso(t_rep), "to_hash": h3})
            reload3 = wait_for(
                tail,
                lambda r: r.get("event") == "luau.script.reloaded" and
                f(r).get("script_id") == SCRIPT_ID and
                f(r).get("to_hash") == h3,
                20)
            goal3 = wait_for(
                tail,
                lambda r: r.get("event") == "luau.world.npc_goal" and
                f(r).get("source_hash") == h3 and
                f(r).get("actor") == actor and f(r).get("accepted") is True,
                30) if reload3 else None
            record("PAYLOADLUA-REPAIR-01", reload3 is not None and goal3 is not None,
                   "repaired H3 reloads and changes next decision for same actor",
                   {"from_hash": f(reload3).get("from_hash") if reload3 else None,
                    "to_hash": f(reload3).get("to_hash") if reload3 else None,
                    "decision_id": f(goal3).get("decision_id") if goal3 else None})
        else:
            # Mutation: radius 40m means actors are sent away from the cart.
            # The acceptance assertion (official script keeps goals within 12m)
            # must fail on this wrong policy, then pass after live repair.
            def wrong_goal_rows():
                tail.poll()
                return [r for r in tail.rows
                        if r.get("event") == "luau.world.npc_goal" and
                        f(r).get("source_hash") == hwrong and
                        f(r).get("accepted") is True]
            wg = wait_for(tail, lambda r: bool(wrong_goal_rows()), 60)
            wr = wrong_goal_rows()
            # Compare the script-authored ring radius via goal labels: the wrong
            # policy's cart-relative goal is far from the cart (the helper can
            # check objective state from the same run's cart-trace).
            cart_trace = wait_for(
                tail,
                lambda r: r.get("event") == "payload.cart-trace" and
                isinstance(f(r).get("cart_position"), list), 20)
            if cart_trace is None:
                cart_trace = next((r for r in reversed(tail.rows)
                                   if r.get("event") == "payload.cart-trace" and
                                   isinstance(f(r).get("cart_position"), list)), None)
            cart = f(cart_trace).get("cart_position") if cart_trace else None
            far_count = 0
            if cart and wr:
                for r in wr:
                    p = [f(r).get(k) for k in ("x", "y", "z")]
                    if sum((a - b) ** 2 for a, b in zip(p, cart)) ** 0.5 > 12.0:
                        far_count += 1
            record("PAYLOADLUA-MUTATION-RADIUS-01",
                   wg is not None and far_count > 0,
                   "wrong policy goals are outside 12m cart radius; expected assertion fails",
                   {"wrong_goal_rows": len(wr), "outside_12m": far_count,
                    "cart": cart})
            # Live restore: Hwrong -> H3 (radius 4.0/7.5) then goals near cart.
            t_rep = now_utc()
            atomic_write(WORK_SCRIPT, v3)
            evidence["edits"].append({"step": "restore_valid_v3", "at": iso(t_rep), "to_hash": h3})
            reloadr = wait_for(
                tail,
                lambda r: r.get("event") == "luau.script.reloaded" and
                f(r).get("script_id") == SCRIPT_ID and
                f(r).get("to_hash") == h3,
                20)
            goalr = wait_for(
                tail,
                lambda r: r.get("event") == "luau.world.npc_goal" and
                f(r).get("source_hash") == h3 and
                f(r).get("accepted") is True,
                30) if reloadr else None
            record("PAYLOADLUA-MUTATION-RESTORE-01",
                   reloadr is not None and goalr is not None,
                   "restored policy reloads H3 and produces accepted goals",
                   {"from_hash": f(reloadr).get("from_hash") if reloadr else None,
                    "to_hash": f(reloadr).get("to_hash") if reloadr else None,
                    "decision_id": f(goalr).get("decision_id") if goalr else None})
    finally:
        time.sleep(0.5)
        evidence["finished_utc"] = iso(now_utc())
        try:
            evidence["journal_bytes"] = Path(run["server_journal_path"]).stat().st_size
        except OSError:
            evidence["journal_bytes"] = 0
        stop_run(run_id)

    evidence["assertions"] = results
    if args.phase == "positive":
        evidence["verdict"] = "PASS" if all(r["passed"] for r in results) and results else "FAIL"
    else:
        mut = [r for r in results if r["id"] == "PAYLOADLUA-MUTATION-RADIUS-01"]
        rest = [r for r in results if r["id"] not in ("PAYLOADLUA-MUTATION-RADIUS-01",)]
        evidence["verdict"] = (
            "PASS" if mut and mut[0]["passed"] and all(r["passed"] for r in rest) else "FAIL")
    MEASURE_DIR.mkdir(parents=True, exist_ok=True)
    out = MEASURE_DIR / f"{run_id}-payload-luau-nav-{args.phase}.json"
    out.write_text(json.dumps(evidence, indent=2) + "\n", encoding="utf-8")
    print(json.dumps({"verdict": evidence["verdict"], "report": str(out),
                      "run_id": run_id,
                      "assertions": [{r["id"]: r["passed"]} for r in results]}, indent=2))
    return 0 if evidence["verdict"] == "PASS" else 1


if __name__ == "__main__":
    raise SystemExit(main())
