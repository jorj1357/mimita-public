#!/usr/bin/env python3
"""Read-only network connection trace and assertion tool.

Reads the canonical per-instance events.jsonl files plus networkingconfig.json
and validates one followable reconnect/health chain. It does not start a build,
launch a process, or write gameplay state.
"""

from __future__ import annotations

import argparse
import json
import re
import sys
from datetime import datetime, timezone
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
DEFAULT_CONFIG = ROOT / "config" / "networkingconfig.json"
LOGS_ROOT = ROOT / "logs"

NETWORK_PREFIXES = (
    "network.",
    "game.generation.swap_",
    "game.generation.candidate_loaded",
    "game.generation.old_shutdown",
    "game.generation.new_init",
    "game.generation.first_tick",
    "game.generation.first_snapshot",
)


def strip_json_comments(text: str) -> str:
    out: list[str] = []
    i = 0
    in_string = False
    escape = False
    while i < len(text):
        ch = text[i]
        if in_string:
            out.append(ch)
            if escape:
                escape = False
            elif ch == "\\":
                escape = True
            elif ch == '"':
                in_string = False
            i += 1
            continue
        if ch == '"':
            in_string = True
            out.append(ch)
            i += 1
            continue
        if ch == "/" and i + 1 < len(text) and text[i + 1] == "/":
            while i < len(text) and text[i] not in "\r\n":
                i += 1
            continue
        out.append(ch)
        i += 1
    return "".join(out)


def load_config(path: Path) -> dict:
    text = path.read_text(encoding="utf-8")
    return json.loads(strip_json_comments(text))


def resolve_run(value: str | None) -> Path:
    if value:
        candidate = Path(value)
        if candidate.is_file():
            return candidate.parent
        if candidate.is_dir():
            return candidate
        for run_json in LOGS_ROOT.glob(f"**/{value}/run.json"):
            return run_json.parent
        raise FileNotFoundError(f"run not found: {value}")
    candidates = sorted(LOGS_ROOT.glob("**/run.json"), key=lambda p: p.stat().st_mtime)
    if not candidates:
        raise FileNotFoundError("no run.json under logs/")
    return candidates[-1].parent


def read_run(run_dir: Path) -> tuple[dict, list[Path], list[Path]]:
    run = json.loads((run_dir / "run.json").read_text(encoding="utf-8"))
    client_journals: list[Path] = []
    server_journals: list[Path] = []
    for instance in run.get("instances", []):
        source = Path(instance.get("journal_path", ""))
        if not source.name:
            continue
        directory = source.parent
        if not directory.is_dir():
            continue
        journals = sorted(directory.glob("events-*.jsonl")) + [directory / "events.jsonl"]
        journals = [p for p in journals if p.is_file()]
        if instance.get("role") == "client":
            client_journals.extend(journals)
        elif instance.get("role") == "server":
            server_journals.extend(journals)
    return run, client_journals, server_journals


def iter_events(paths: list[Path]):
    for path in paths:
        with path.open("r", encoding="utf-8", errors="replace") as handle:
            for line in handle:
                if not line:
                    continue
                if '"event":"network.' not in line and '"event":"game.generation.' not in line:
                    continue
                try:
                    record = json.loads(line)
                except json.JSONDecodeError:
                    continue
                name = str(record.get("event", ""))
                if name.startswith(NETWORK_PREFIXES):
                    yield record


def event_time(record: dict) -> float:
    value = record.get("wall_time")
    if value:
        try:
            return datetime.fromisoformat(value.replace("Z", "+00:00")).timestamp()
        except ValueError:
            pass
    return 0.0


def field(record: dict, name: str, default=None):
    fields = record.get("fields")
    return fields.get(name, default) if isinstance(fields, dict) else default


def event_context(record: dict) -> tuple[int, int, int]:
    connection = field(record, "connection_id", 0)
    player = int(field(record, "local_player_id", 0) or 0)
    if not connection:
        connection = player
    return (
        int(connection or 0),
        int(field(record, "attempt_id", 0) or 0),
        player,
    )


def validate_initial_joins(records: list[dict]) -> tuple[list[dict], list[str]]:
    """Check the first missing event in each recorded client join attempt.

    Server events may be co-located in the client journal by older run
    manifests. Correlation is therefore by the client instance and the time
    window bounded by adjacent connect requests, not by journal filename.
    """
    ordered = sorted(records, key=event_time)
    requests = [r for r in ordered
                if r.get("event") == "network.client.connect.requested"]
    if not requests:
        return [], []

    stages = [
        ("client preflight", {"network.client.connect.preflight"}),
        ("client transport ready", {"network.client.transport.ready"}),
        ("client hello or join request", {
            "network.client.hello.sent", "network.client.join.request_sent"}),
        ("server received request", {
            "network.server.client-hello-accepted",
            "network.server.join.received",
            "network.server.join.rejected"}),
        ("server acceptance/rejection response", {
            "network.server.client-hello-welcome-send",
            "network.server.join.accepted",
            "network.server.join.rejected"}),
        ("client received acceptance/rejection packet", {
            "network.client.first-packet.received",
            "network.client.join.rejected"}),
        ("client applied acceptance/rejection", {
            "network.client.join.accepted",
            "network.client.join.rejected"}),
    ]
    joins: list[dict] = []
    errors: list[str] = []

    for index, request in enumerate(requests):
        start = event_time(request)
        end = event_time(requests[index + 1]) if index + 1 < len(requests) else float("inf")
        instance = str(request.get("instance_id", ""))
        window = [r for r in ordered if start <= event_time(r) < end]
        client_window = [r for r in window
                         if str(r.get("instance_id", "")) == instance
                         and str(field(r, "role", "client")) == "client"]
        server_window = [r for r in window
                         if str(field(r, "role", "")) == "server"
                         or str(r.get("process", "")) == "server"]
        joined = client_window + server_window
        names = {str(r.get("event", "")) for r in joined}

        first_missing = ""
        for label, alternatives in stages:
            if not (names & alternatives):
                first_missing = label
                break

        accepted = any(r.get("event") == "network.client.join.accepted"
                       for r in client_window)
        rejected = any(r.get("event") == "network.client.join.rejected"
                       for r in client_window)
        timed_out = next((r for r in client_window
                          if r.get("event") == "network.client.connect.timed-out"), None)
        terminal = ("accepted" if accepted else "rejected" if rejected else
                    "timed_out" if timed_out else "incomplete")

        # WELCOME is packet type 2 and JOIN_ACCEPT is packet type 21. A
        # different first datagram proves transport only, not acceptance.
        first_packet = next((r for r in client_window
                             if r.get("event") == "network.client.first-packet.received"), None)
        if accepted and first_packet is not None:
            packet_type = field(first_packet, "packet_type")
            if packet_type is not None and int(packet_type) not in (2, 21):
                first_missing = "WELCOME or JOIN_ACCEPT packet (type 2 or 21)"

        if accepted:
            required_after_accept = [
                ("client map-ready send", {"network.client.map.ready_sent"}),
                ("server map-ready receipt", {"network.server.map.ready_received"}),
                ("server authoritative spawn", {"network.server.spawn.assigned"}),
                ("client authoritative spawn apply", {"network.client.spawn.applied"}),
            ]
            for label, alternatives in required_after_accept:
                if not (names & alternatives):
                    first_missing = first_missing or label
                    break

        if first_missing:
            errors.append(
                f"join {index + 1} ({instance or 'unknown client'}): first missing stage: "
                f"{first_missing}; outcome={terminal}; run_id={request.get('run_id', '')}"
            )
        joins.append({
            "client_instance": instance,
            "started": request.get("wall_time", ""),
            "outcome": terminal,
            "first_missing_stage": first_missing,
            "timeout_stage": field(timed_out, "stage", "") if timed_out else "",
            "connection_id": field(request, "connection_id", 0),
            "server_address": field(request, "server_address", ""),
            "map": field(request, "map", ""),
        })
    return joins, errors


def validate_local_server_startup_order(records: list[dict]) -> tuple[list[dict], list[str]]:
    """Ensure a locally hosted client does not start connecting before readiness.

    A launch with no readiness event and no connect request is still in the
    creating-room phase; it is not a connection timeout or failed join.
    """
    ordered = sorted(records, key=event_time)
    launches = [r for r in ordered if r.get("event") == "network.gui-server.launch"]
    phases: list[dict] = []
    errors: list[str] = []
    for index, launch in enumerate(launches):
        start = event_time(launch)
        next_start = (event_time(launches[index + 1])
                      if index + 1 < len(launches) else float("inf"))
        server_pid = int(field(launch, "server_pid", 0) or 0)
        window = [r for r in ordered if start <= event_time(r) < next_start]
        ready = next((r for r in window
                      if r.get("event") == "network.server.local-gameplay-ready"
                      and int(r.get("pid", 0) or 0) == server_pid), None)
        requests = [r for r in window
                    if r.get("event") == "network.client.connect.requested"
                    and str(r.get("instance_id", "")) == str(launch.get("instance_id", ""))
                    and str(field(r, "server_address", field(r, "remote_endpoint", "")))
                    .startswith("127.0.0.1:")]
        request = requests[0] if requests else None
        if request and (ready is None or event_time(request) < event_time(ready)):
            errors.append(
                f"local server pid {server_pid}: client connect requested before "
                "network.server.local-gameplay-ready; keep phase=creating_room"
            )
        phases.append({
            "server_pid": server_pid,
            "phase": ("creating_room" if ready is None else
                      "ready_waiting_for_client" if request is None else "connecting"),
            "ready_at": ready.get("wall_time", "") if ready else "",
            "connect_requested_at": request.get("wall_time", "") if request else "",
        })
    return phases, errors


def validate_damage_queue_teardown(records: list[dict]) -> list[str]:
    """Require teardown's queued-damage discard to precede any next join."""
    ordered = sorted(records, key=event_time)
    errors: list[str] = []
    leaves = [r for r in ordered
              if r.get("event") == "network.client.disconnect.requested"]
    for leave in leaves:
        start = event_time(leave)
        instance = str(leave.get("instance_id", ""))
        following = [r for r in ordered
                     if event_time(r) > start
                     and str(r.get("instance_id", "")) == instance]
        next_join = next((r for r in following
                          if r.get("event") == "network.client.connect.requested"), None)
        end = event_time(next_join) if next_join else float("inf")
        cleared = any(r.get("event") == "network.client.damage.queue.cleared"
                      and start <= event_time(r) < end for r in following)
        if not cleared:
            errors.append(
                f"client {instance or 'unknown'}: leave lacks "
                "network.client.damage.queue.cleared before the next join"
            )
    return errors


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--run", help="run id or run directory; default latest")
    parser.add_argument("--connection", type=int, help="filter by connection_id")
    parser.add_argument("--json", action="store_true", help="machine-readable summary")
    args = parser.parse_args()

    config = load_config(DEFAULT_CONFIG)
    retries = config.get("retries", {})
    interval_ms = float(retries.get("reconnect_interval_ms", 0))
    grace_ms = float(retries.get("reconnect_grace_ms", 0))
    max_attempts = int(retries.get("reconnect_max_attempts", 0))

    run_dir = resolve_run(args.run)
    run, client_paths, server_paths = read_run(run_dir)
    paths = client_paths + server_paths
    records = sorted(iter_events(paths), key=event_time)

    if args.connection is not None:
        records = [r for r in records if event_context(r)[0] == args.connection]

    errors: list[str] = []
    joins, join_errors = validate_initial_joins(records)
    errors.extend(join_errors)
    server_startup_phases, startup_errors = validate_local_server_startup_order(records)
    errors.extend(startup_errors)
    errors.extend(validate_damage_queue_teardown(records))
    attempts: dict[tuple[int, int], list[dict]] = {}
    swap_windows: list[tuple[float, float]] = []
    swap_open: float | None = None
    terminal_seen = False
    recovery_seen = False
    generation_activations = 0
    rejected_slots: list[dict] = []

    for record in records:
        name = record.get("event", "")
        if name == "game.generation.swap_begin":
            swap_open = event_time(record)
        elif name == "game.generation.swap_end":
            if swap_open is not None:
                swap_windows.append((swap_open, event_time(record)))
            swap_open = None
        elif name == "network.client.reconnect.attempt":
            if str(field(record, "result", "")) == "ok":
                key = event_context(record)[:2]
                attempts.setdefault(key, []).append(record)
        elif name == "network.client.reconnect.terminal":
            terminal_seen = True
            elapsed = float(field(record, "elapsed_ms", 0) or 0)
            if grace_ms > 0 and elapsed + 1.0 < grace_ms:
                errors.append(
                    f"terminal before grace at seq {record.get('seq')}: "
                    f"elapsed_ms={elapsed} grace_ms={grace_ms}"
                )
        elif name == "network.client.snapshot.recovery":
            recovery_seen = True
        elif name == "game.generation.activated":
            generation_activations += 1
        elif name == "network.server.reconnect.rejected":
            if not field(record, "slot_state"):
                errors.append(
                    f"server reconnect rejection lacks slot_state at seq {record.get('seq')}"
                )
            rejected_slots.append(record)

    # Compatibility with pre-contract journals: attempts and server rejections
    # were previously folded into network.session.health.
    if not attempts:
        for record in records:
            if record.get("event") != "network.session.health":
                continue
            trigger = str(field(record, "trigger", ""))
            attempt = int(field(record, "reconnect_attempt", 0) or 0)
            if trigger == "reconnect_attempt" and attempt > 0:
                key = (int(field(record, "local_player_id", 0) or 0), 0)
                attempts.setdefault(key, []).append(record)
            elif trigger == "reconnect_rejected":
                rejected_slots.append(record)

    for (connection_id, attempt_id), rows in attempts.items():
        for previous, current in zip(rows, rows[1:]):
            delta_ms = (event_time(current) - event_time(previous)) * 1000.0
            if interval_ms > 0 and delta_ms + 50.0 < interval_ms:
                errors.append(
                    f"connection {connection_id} attempt {attempt_id}: "
                    f"spacing {delta_ms:.0f}ms < configured {interval_ms:.0f}ms"
                )
        numbers = [int(field(row, "attempt", 0) or 0) for row in rows]
        if max_attempts > 0 and max(numbers or [0]) > max_attempts:
            errors.append(
                f"connection {connection_id}: attempt {max(numbers)} > max {max_attempts}"
            )

    for begin, end in swap_windows:
        for record in records:
            if record.get("event") != "network.client.reconnect.attempt":
                continue
            when = event_time(record)
            if begin <= when <= end:
                errors.append(
                    f"reconnect attempt during intentional swap at seq {record.get('seq')}"
                )

    connection_events = {
        event_context(record)[0]
        for record in records
        if event_context(record)[0] != 0 and (
            str(record.get("event", "")).startswith("network.client.")
            or str(record.get("event", "")).startswith("network.server.reconnect.")
            or str(record.get("event", "")).startswith("network.server.join.")
        )
    }
    summary = {
        "run_id": run.get("run_id"),
        "journals": [str(p) for p in paths],
        "network_events": len(records),
        "connections": sorted(connection_events | {
            key[0] for key in attempts if key[0] != 0
        }),
        "attempts": sum(len(v) for v in attempts.values()),
        "swap_windows": len(swap_windows),
        "generation_activations": generation_activations,
        "terminal_seen": terminal_seen,
        "recovery_seen": recovery_seen,
        "server_rejections": len(rejected_slots),
        "initial_joins": joins,
        "initial_join_attempts": len(joins),
        "initial_joins_status": (
            "NOT_COVERED" if not joins else
            "PASS" if not join_errors else "FAIL"
        ),
        "local_server_startup_phases": server_startup_phases,
        "errors": errors,
    }

    if args.json:
        print(json.dumps(summary, indent=2))
    else:
        print(f"run={summary['run_id']} events={summary['network_events']} "
              f"connections={summary['connections']} attempts={summary['attempts']}")
        print(f"swap_windows={summary['swap_windows']} "
              f"generation_activations={generation_activations} "
              f"terminal={terminal_seen} recovery={recovery_seen} "
              f"server_rejections={summary['server_rejections']}")
        print(f"initial_joins={len(joins)} status={summary['initial_joins_status']}")
        for error in errors:
            print(f"ERROR: {error}")
        if not records:
            print("ERROR: no network events found in this run")
        elif not errors and joins:
            print("PASS: recorded initial join stage chain is complete")
        elif not errors:
            print("PARTIAL: reconnect/health trace is consistent; "
                  "initial join is NOT_COVERED")
    if not records:
        return 2
    return 1 if errors else 0


if __name__ == "__main__":
    raise SystemExit(main())
