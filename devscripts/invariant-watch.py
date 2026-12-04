#!/usr/bin/env python3
"""Evaluate the runtime invariant registry against a pinned MiMITA run.

This is a dev-only sidecar. It reads the run journals, never changes gameplay,
and prints one green/red report. A red critical invariant is a loud failure:
it names the owner, the likely files, recent commits, dirty files, and the
observed evidence.

Usage:
  python devscripts/invariant-watch.py --run 20261203_193622_01
  python devscripts/invariant-watch.py --run <id> --json --out report.json
  python devscripts/invariant-watch.py --run <id> --watch --interval 2
  python devscripts/invariant-watch.py --run <id> --raise

The registry is config/invariants/network-lifecycle.json. The checker is
intentionally dependency-free (standard library only).
"""

from __future__ import annotations

import argparse
import datetime as dt
import json
import subprocess
import sys
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
REGISTRY = ROOT / "config" / "invariants" / "network-lifecycle.json"


def _parse_time(value: str) -> dt.datetime | None:
    if not value:
        return None
    try:
        return dt.datetime.fromisoformat(value.replace("Z", "+00:00"))
    except ValueError:
        return None


def _load_events(path: Path) -> list[dict]:
    rows: list[dict] = []
    if path.is_dir():
        files = sorted(path.glob("events*.jsonl"))
    elif path.is_file():
        files = [path]
    else:
        return rows
    for file in files:
        with file.open("r", encoding="utf-8", errors="ignore") as stream:
            for line in stream:
                try:
                    entry = json.loads(line)
                except json.JSONDecodeError:
                    continue
                entry["_time"] = _parse_time(entry.get("wall_time", ""))
                entry["_fields"] = entry.get("fields") or {}
                rows.append(entry)
    return rows


def _latest_run() -> str:
    today = dt.datetime.now(dt.timezone.utc).strftime("%Y-%m-%d")
    day = ROOT / "logs" / today
    if not day.is_dir():
        raise SystemExit(f"no logs directory for {today}")
    runs = sorted([p.name for p in day.iterdir() if p.is_dir()])
    if not runs:
        raise SystemExit(f"no runs under {day}")
    return runs[-1]


def _find_run_dir(run_id: str) -> Path:
    matches = list((ROOT / "logs").glob(f"*/{run_id}"))
    if not matches:
        raise SystemExit(f"run not found: {run_id}")
    return matches[0]


def _read_manifest(run_dir: Path) -> dict:
    path = run_dir / "run.json"
    if not path.is_file():
        return {}
    try:
        return json.loads(path.read_text(encoding="utf-8"))
    except (OSError, json.JSONDecodeError):
        return {}


def _generation(manifest: dict) -> str:
    identity = manifest.get("build_identity") or {}
    metadata = manifest.get("run_metadata") or {}
    server_metadata = manifest.get("server_run_metadata") or {}
    for value in (
        identity.get("game_generation"),
        metadata.get("game_generation"),
        server_metadata.get("game_generation"),
        manifest.get("game_generation"),
    ):
        if value not in (None, "", 0, "0"):
            return str(value)
    return ""


def _server_events(run_dir: Path) -> list[dict]:
    return _load_events(run_dir / "server-01")


def _client_events(run_dir: Path) -> list[dict]:
    return _load_events(run_dir / "client-01")


def _git(args: list[str]) -> str:
    try:
        output = subprocess.run(
            ["git", *args], cwd=ROOT, capture_output=True, text=True,
            timeout=10, check=False)
        return output.stdout.strip()
    except (OSError, subprocess.SubprocessError):
        return ""


def _attribution(paths: list[str]) -> dict:
    if not paths:
        return {"commits": "", "dirty": ""}
    commits = _git(["log", "-n", "3", "--oneline", "--", *paths])
    dirty = _git(["status", "--porcelain", "--", *paths])
    return {"commits": commits, "dirty": dirty}


def _first(events: list[dict], name: str) -> dict | None:
    for event in events:
        if event.get("event") == name:
            return event
    return None


def _all(events: list[dict], name: str) -> list[dict]:
    return [event for event in events if event.get("event") == name]


def _age_s(event: dict, now: dt.datetime) -> float | None:
    when = event.get("_time")
    if not when:
        return None
    return max(0.0, (now - when).total_seconds())


def _evidence(event: dict | None) -> dict:
    if not event:
        return {}
    fields = event.get("_fields") or {}
    keep = (
        "request_id", "reason", "reason_code", "spawn_generation",
        "server_spawn_generation", "spawn_state", "event_session_id",
        "reliable_event_id", "hud_room_code", "room_code", "actual_hz",
        "tick", "player_id", "actor_id", "generation",
        "crash_report_path", "minidump_path", "exception_code",
        "exception_address",
    )
    return {key: fields[key] for key in keep if key in fields}


def _check_spawn_activation(events: list[dict], now: dt.datetime,
                            window_s: float) -> tuple[bool, str, dict]:
    published = _all(events, "server.actor.spawn_published")
    activated = _all(events, "server.actor.spawn_activated")
    client_activated = _all(events, "client.actor.spawn_activated.received")
    if not published:
        return False, "no spawn was published", {}
    server_gens = {
        str((e.get("_fields") or {}).get("spawn_generation"))
        for e in activated
    }
    client_gens = {
        str((e.get("_fields") or {}).get("spawn_generation"))
        for e in client_activated
    }
    pending = []
    for event in published:
        gen = str((event.get("_fields") or {}).get("spawn_generation"))
        age = _age_s(event, now)
        if age is None or age > window_s:
            if gen not in server_gens or gen not in client_gens:
                pending.append(gen)
    if pending:
        last = published[-1]
        return False, (
            f"spawn generation(s) {sorted(set(pending))} published but not "
            f"activated on both sides within {window_s:.0f}s; "
            f"server_activated={sorted(server_gens)} "
            f"client_activated={sorted(client_gens)}"), last.get("_fields") or {}
    return True, f"all due generations activated ({sorted(server_gens)})", {}


def _check_first_attack(events: list[dict], now: dt.datetime,
                        window_s: float,
                        forbid_reasons: list[str]) -> tuple[bool, str, dict]:
    activations = _all(events, "server.actor.spawn_activated")
    if not activations:
        return False, "no server spawn activation", {}
    last = activations[-1]
    last_t = last.get("_time")
    fired = [e for e in _all(events, "weapon.attack.fired")
             if last_t and e.get("_time") and e["_time"] >= last_t]
    rejected = [e for e in _all(events, "weapon.attack.rejected")
                if last_t and e.get("_time") and e["_time"] >= last_t
                and (e.get("_fields") or {}).get("reason") in forbid_reasons]
    if fired:
        return True, f"{len(fired)} attack(s) accepted after spawn", {}
    if rejected:
        counts: dict[str, int] = {}
        for event in rejected:
            reason = (event.get("_fields") or {}).get("reason", "?")
            counts[reason] = counts.get(reason, 0) + 1
        return False, (
            f"0 accepted attacks after spawn; rejected={counts} "
            f"(example {_evidence(rejected[-1])})"), _evidence(rejected[-1])
    age = _age_s(last, now)
    if age is not None and age > window_s:
        return False, (
            f"no attack attempt accepted or rejected within {window_s:.0f}s "
            f"of spawn activation"), _evidence(last)
    return True, "within grace window (no attack yet)", {}


def _check_lives(events: list[dict], min_lives: int) -> tuple[bool, str, dict]:
    activations = _all(events, "server.actor.spawn_activated")
    gens = []
    for event in activations:
        gen = (event.get("_fields") or {}).get("spawn_generation")
        if gen not in gens:
            gens.append(gen)
    if len(gens) >= min_lives:
        return True, f"{len(gens)} lives activated ({gens})", {}
    return False, f"only {len(gens)} life/lives activated ({gens}); need {min_lives}", {}


def _check_forbid(events: list[dict], names: list[str]) -> tuple[bool, str, dict]:
    hits = [e for e in events if e.get("event") in names]
    if hits:
        return False, f"forbidden event(s) present: {[e.get('event') for e in hits[-3:]]}", _evidence(hits[-1])
    return True, "no forbidden events", {}


def _check_require(events: list[dict], names: list[str]) -> tuple[bool, str, dict]:
    hits = [e for e in events if e.get("event") in names]
    if hits:
        return True, f"required event(s) present: {[e.get('event') for e in hits[:3]]}", _evidence(hits[0])
    return False, f"missing required event(s): {names}", {}


def _check_field_nonempty(events: list[dict], event_name: str,
                          field: str) -> tuple[bool, str, dict]:
    hits = [e for e in events if e.get("event") == event_name]
    if not hits:
        return False, f"no {event_name} event", {}
    for event in hits:
        value = (event.get("_fields") or {}).get(field)
        if value:
            return True, f"{field}={value}", _evidence(event)
    return False, f"{field} is empty on {len(hits)} {event_name} event(s)", _evidence(hits[-1])


def _check_last_field_min(events: list[dict], event_name: str,
                          field: str, minimum: float) -> tuple[bool, str, dict]:
    hits = [e for e in events if e.get("event") == event_name]
    if not hits:
        return False, f"no {event_name} event", {}
    last = hits[-1]
    try:
        value = float((last.get("_fields") or {}).get(field))
    except (TypeError, ValueError):
        return False, f"{field} missing or non-numeric", _evidence(last)
    if value >= minimum:
        return True, f"{field}={value:.2f} >= {minimum}", _evidence(last)
    return False, f"{field}={value:.2f} < {minimum}", _evidence(last)


def _check_impact(events: list[dict]) -> tuple[bool, str, dict]:
    blood = _all(events, "bloodtest.blood-effect.applied")
    fired = _all(events, "weapon.attack.fired")
    if not fired:
        return True, "no fired attack in this run (unknown)", {}
    if blood:
        return True, f"{len(blood)} blood effect(s) applied", {}
    return False, "attacks fired but no blood effect was applied", {}


def evaluate(run_id: str, registry: dict, now: dt.datetime) -> dict:
    run_dir = _find_run_dir(run_id)
    server = _server_events(run_dir)
    client = _client_events(run_dir)
    merged = sorted(
        [e for e in server + client if e.get("_time")],
        key=lambda e: e["_time"])
    manifest = _read_manifest(run_dir)
    generation = _generation(manifest)
    if not generation:
        for event in server:
            if event.get("event") != "run.started":
                continue
            fields = event.get("_fields") or {}
            identity = fields.get("build_identity") or {}
            value = identity.get("game_generation") or fields.get("game_generation")
            if value not in (None, "", 0, "0"):
                generation = str(value)
                break
    results = []
    for item in registry.get("invariants", []):
        inv_id = item.get("id", "?")
        kind = item.get("kind", "")
        try:
            if kind == "spawn_activation":
                ok, detail, evidence = _check_spawn_activation(
                    merged, now, float(item.get("window_s", 10)))
            elif kind == "first_attack_after_spawn":
                ok, detail, evidence = _check_first_attack(
                    merged, now, float(item.get("window_s", 15)),
                    item.get("forbid_reasons") or [])
            elif kind == "lives":
                ok, detail, evidence = _check_lives(
                    merged, int(item.get("min_lives", 3)))
            elif kind == "forbid_event":
                ok, detail, evidence = _check_forbid(
                    merged, item.get("forbid") or [])
            elif kind == "require_event":
                ok, detail, evidence = _check_require(
                    merged, item.get("require") or [])
            elif kind == "field_nonempty":
                ok, detail, evidence = _check_field_nonempty(
                    merged, item.get("event", ""), item.get("field", ""))
            elif kind == "last_field_min":
                ok, detail, evidence = _check_last_field_min(
                    merged, item.get("event", ""), item.get("field", ""),
                    float(item.get("min", 0)))
            elif kind == "impact_presentation":
                ok, detail, evidence = _check_impact(merged)
            else:
                ok, detail, evidence = False, f"unknown invariant kind {kind}", {}
        except Exception as exc:  # noqa: BLE001 - report, never crash a run
            ok, detail, evidence = False, f"checker error: {exc}", {}
        result = {
            "id": inv_id,
            "severity": item.get("severity", "high"),
            "owner": item.get("owner", ""),
            "ok": ok,
            "detail": detail,
            "evidence": evidence,
            "paths": item.get("paths") or [],
            "attribution": _attribution(item.get("paths") or []) if not ok else {},
        }
        results.append(result)
    critical_fail = any(
        r["severity"] == "critical" and not r["ok"] for r in results)
    return {
        "run_id": run_id,
        "generation": generation,
        "run_dir": str(run_dir),
        "checked_utc": now.isoformat(),
        "results": results,
        "critical_fail": critical_fail,
    }


def _record_attempts(report: dict, issue_id: str, agent: str) -> None:
    """Append one pass/fail attempt per invariant to the shared issue ledger."""
    if not issue_id:
        return
    try:
        from agent_coord import CoordStore
    except ImportError:
        sys.path.insert(0, str(ROOT / "devscripts"))
        from agent_coord import CoordStore
    store = CoordStore(publish_docs=False)
    try:
        store.ensure_agent(agent, "invariant-watch")
        generation = str(report.get("generation") or "")
        generation_value = int(generation) if generation.isdigit() else 0
        alerts = str(Path(report["run_dir"]) / "dev-loop" / "alerts.jsonl")
        for result in report["results"]:
            status = "pass" if result["ok"] else "fail"
            store.issue_attempt_hook(
                agent, issue_id, source="invariant",
                ref=f"{result['id']}:{generation}:{status}",
                hypothesis=(f"invariant {result['id']} on generation "
                            f"{generation or '?'}"),
                result=status,
                game_generation=generation_value,
                run_id=str(report.get("run_id") or ""),
                first_error="" if result["ok"] else str(result.get("detail") or ""),
                evidence_path=alerts,
                next_step=("none" if result["ok"] else
                           f"fix owner={result.get('owner') or '-'} "
                           f"paths={', '.join(result.get('paths') or [])}"))
    finally:
        store.close()


def _write_alerts(report: dict) -> None:
    """Append one deduplicated, machine-readable alert per failed invariant."""
    path = Path(report["run_dir"]) / "dev-loop" / "alerts.jsonl"
    path.parent.mkdir(parents=True, exist_ok=True)
    seen: set[tuple[str, str]] = set()
    if path.is_file():
        for line in path.read_text(encoding="utf-8", errors="ignore").splitlines():
            try:
                row = json.loads(line)
            except json.JSONDecodeError:
                continue
            seen.add((str(row.get("id")), str(row.get("generation"))))
    with path.open("a", encoding="utf-8") as stream:
        for result in report["results"]:
            if result["ok"]:
                continue
            key = (result["id"], str(report["generation"]))
            if key in seen:
                continue
            seen.add(key)
            stream.write(json.dumps({
                "id": result["id"],
                "severity": result["severity"],
                "owner": result["owner"],
                "detail": result["detail"],
                "evidence": result["evidence"],
                "paths": result["paths"],
                "attribution": result["attribution"],
                "run_id": report["run_id"],
                "generation": report["generation"],
            }, separators=(",", ":")) + "\n")


def _print_report(report: dict) -> None:
    print(f"INVARIANT REPORT run={report['run_id']} "
          f"generation={report['generation'] or '?'}")
    for result in report["results"]:
        status = "PASS" if result["ok"] else "FAIL"
        owner = f" owner={result['owner']}" if result["owner"] else ""
        print(f"  {status} {result['id']} "
              f"({result['severity']}{owner})")
        print(f"       {result['detail']}")
        if not result["ok"]:
            if result["evidence"]:
                print(f"       evidence={json.dumps(result['evidence'])}")
            paths = result.get("paths") or []
            if paths:
                print(f"       paths={', '.join(paths)}")
            attribution = result.get("attribution") or {}
            if attribution.get("commits"):
                print("       recent commits:")
                for line in attribution["commits"].splitlines():
                    print(f"         {line}")
            if attribution.get("dirty"):
                print("       dirty paths:")
                for line in attribution["dirty"].splitlines():
                    print(f"         {line}")
    if report["critical_fail"]:
        print("RESULT: RED - a critical invariant failed")
    else:
        print("RESULT: GREEN")


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--run", help="run id (default: latest today)")
    parser.add_argument("--registry", type=Path, default=REGISTRY)
    parser.add_argument("--json", action="store_true", help="print JSON")
    parser.add_argument("--out", type=Path, help="write JSON report here")
    parser.add_argument("--watch", action="store_true", help="repeat")
    parser.add_argument("--interval", type=float, default=2.0)
    parser.add_argument("--raise", dest="raise_alert", action="store_true",
                        help="print the coordination/issue raise command")
    parser.add_argument("--no-alerts", action="store_true",
                        help="do not append invariant.fail rows to alerts.jsonl")
    parser.add_argument("--issue", default="",
                        help="append pass/fail attempts to this issue ledger")
    parser.add_argument("--agent", default="invariant-watch",
                        help="agent id recorded on issue attempts")
    args = parser.parse_args()

    registry = json.loads(Path(args.registry).read_text(encoding="utf-8"))
    run_id = args.run or _latest_run()
    while True:
        report = evaluate(run_id, registry, dt.datetime.now(dt.timezone.utc))
        if args.json:
            print(json.dumps(report, indent=2))
        else:
            _print_report(report)
        if args.out:
            Path(args.out).write_text(
                json.dumps(report, indent=2), encoding="utf-8")
        if not args.no_alerts:
            _write_alerts(report)
        if args.issue:
            _record_attempts(report, args.issue, args.agent)
        if args.raise_alert:
            for result in report["results"]:
                if not result["ok"]:
                    print(
                        "RAISE: python devscripts/agent-coord.py issue suggest "
                        f"<issue> \"[invariant {result['id']}] "
                        f"{result['detail']} owner={result['owner']} "
                        f"run={report['run_id']} "
                        f"generation={report['generation']}\"")
        if not args.watch:
            return 1 if report["critical_fail"] else 0
        time.sleep(max(0.5, args.interval))


if __name__ == "__main__":
    raise SystemExit(main())
