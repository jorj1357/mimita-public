# R-AGENT-EVIDENCE-01: bounded, read-only evidence packets for agent actions.
"""Correlate an agent action request with the events that actually happened.

The packet reports the first stage that is absent instead of treating a
successful command acknowledgement as proof. Raw journals and images are read
only; every referenced event keeps its file, line, event id and tick.
"""

from __future__ import annotations

import json
import math
import re
from collections import defaultdict
from datetime import datetime, timezone
from pathlib import Path
from typing import Any


STAGES = ("requested", "delivered", "consumed", "state_changed", "visible", "persisted")
GUI_OWNER_EVENTS = {
    "mapeditor_add_object_Block": ("map-editor.add_object.result",),
    "mapeditor_add_object_PartActor": ("map-editor.add_object.result",
                                       "map-editor.actor.primitive.spawned"),
    "mapeditor_block_shape_cycle": ("map-editor.block.shape",),
    "mapeditor_context_add_object": ("map-editor.add_object.opened",),
    "mapeditor_playtest_button": ("map-editor.playtest.started",
                                  "map-editor.playtest.failed"),
    "mapeditor_actor_add_script": ("map-editor.actor.script.added",),
    "mapeditor_actor_script_open": ("map-editor.actor.script.opened",
                                    "map-editor.actor.script.open_failed"),
    "mapeditor_actor_child_collision": ("map-editor.actor.model.field.changed",),
    "mapeditor_actor_player_character_toggle": ("map-editor.actor.field.changed",
                                                "map-editor.actor.field.rejected"),
    "code-editor.close": ("code_editor.script.document.closed",),
    "code-editor.run": ("map-editor.playtest.started", "map-editor.playtest.failed"),
}
GUI_WIDGET_EVENTS = (
    "gui.button.clicked",
    "gui.checkbox.toggled",
    "gui.slider.changed",
    "gui.widget.focus",
    "gui.text_input.changed",
)
LOCAL_ACTION_COMMANDS = (
    "agent.gui_button",
    "agent.input",
    "agent.mouse_click",
    "agent.mouse_move",
    "agent.mouse_scroll",
    "agent.mouse_down",
    "agent.mouse_up",
    "agent.move",
    "agent.action",
    "agent.hold",
    "agent.shoot",
    "editor.request",
    "editor",
)


def _record_event(record: dict[str, Any], path: Path, line: int, instance: str) -> dict[str, Any]:
    fields = record.get("fields") or {}
    if not isinstance(fields, dict):
        fields = {}
    return {
        "event": str(record.get("event") or ""),
        "event_id": str(record.get("event_id") or ""),
        "correlation_id": str(record.get("correlation_id") or ""),
        "line": line,
        "journal": str(path),
        "instance": instance,
        "process": str(record.get("process") or ""),
        "tick": record.get("tick", fields.get("tick")),
        "client_tick": record.get("client_tick", fields.get("client_tick")),
        "wall_time": str(record.get("wall_time") or ""),
        "fields": fields,
    }


def read_instance_events(run_dir: Path, instance_dir: Path) -> list[dict[str, Any]]:
    # StructuredLogger rotates events.jsonl to events-NNNN.jsonl at the size
    # cap. Read rotated chunks in order before the active journal so evidence
    # correlation survives a long run or project reopen.
    journals = sorted(instance_dir.glob("events-*.jsonl"))
    active = instance_dir / "events.jsonl"
    if active.is_file():
        journals.append(active)
    result = []
    sequence = 0
    for journal in journals:
        with journal.open("r", encoding="utf-8", errors="replace") as handle:
            for line_no, line in enumerate(handle, 1):
                try:
                    record = json.loads(line)
                except (ValueError, TypeError):
                    continue
                if isinstance(record, dict):
                    # Monotonic combined line across rotated chunks so callers
                    # can bound waits with one integer.
                    sequence += 1
                    entry = _record_event(record, journal, sequence, instance_dir.name)
                    entry["journal_line"] = line_no
                    result.append(entry)
    return result


def load_events(run_dir: Path) -> list[dict[str, Any]]:
    events: list[dict[str, Any]] = []
    for instance_dir in sorted(run_dir.iterdir()):
        if not instance_dir.is_dir():
            continue
        if instance_dir.name.startswith(("client-", "server-", "dev-loop")):
            events.extend(read_instance_events(run_dir, instance_dir))
    # Dev-loop has its own event stream; retain only records that carry an event.
    events = [event for event in events if event["event"]]
    events.sort(key=lambda event: (event["instance"], event["line"]))
    return events


def tail_events(run_dir: Path, max_events: int = 1200) -> list[dict[str, Any]]:
    """Read bounded journal tails for the live viewer without full rescans."""
    events: list[dict[str, Any]] = []
    for instance_dir in sorted(run_dir.iterdir()):
        if not instance_dir.is_dir():
            continue
        journal = instance_dir / "events.jsonl"
        if not journal.is_file():
            continue
        try:
            with journal.open("rb") as handle:
                handle.seek(0, 2)
                size = handle.tell()
                chunk = min(size, 1_500_000)
                handle.seek(size - chunk)
                data = handle.read(chunk).decode("utf-8", errors="replace")
        except OSError:
            continue
        lines = data.splitlines()
        if chunk < size and lines:
            lines = lines[1:]
        numbered = list(enumerate(lines, max(1, size - len(lines) + 1)))
        for line_no, line in numbered[-max_events:]:
            try:
                record = json.loads(line)
            except (ValueError, TypeError):
                continue
            if isinstance(record, dict):
                events.append(_record_event(record, journal, line_no, instance_dir.name))
    events = [event for event in events if event["event"]]
    return sorted(events, key=lambda event: (event["instance"], event["line"]))


def load_manifest(run_dir: Path) -> dict[str, Any]:
    path = run_dir / "run.json"
    try:
        value = json.loads(path.read_text(encoding="utf-8"))
    except (OSError, ValueError):
        return {}
    return value if isinstance(value, dict) else {}


def _refs(records: list[dict[str, Any]], limit: int = 4) -> list[dict[str, Any]]:
    compact = []
    for record in records[:limit]:
        fields = record["fields"]
        selected = {
            key: fields[key]
            for key in ("command", "element_id", "widget_id", "operation", "success", "path", "shape",
                        "reason", "phase", "player_position", "tick_displacement", "player_velocity")
            if key in fields
        }
        compact.append({
            "event": record["event"],
            "event_id": record["event_id"],
            "instance": record["instance"],
            "tick": record.get("tick"),
            "client_tick": record.get("client_tick"),
            "journal": record["journal"],
            "line": record["line"],
            "fields": selected,
        })
    return compact


def _matching(records: list[dict[str, Any]], patterns: list[str] | None, *, exclude_agent: bool = True) -> list[dict[str, Any]]:
    if not patterns:
        return []
    compiled = [re.compile(pattern) for pattern in patterns]
    result = []
    for record in records:
        name = record["event"]
        if exclude_agent and name.startswith("agent.") and not any(p.match(name) for p in compiled):
            continue
        if any(p.match(name) for p in compiled):
            result.append(record)
    return result


def _stage(records: list[dict[str, Any]], required: bool = False, checked: bool = True,
           reason: str = "") -> dict[str, Any]:
    if not checked:
        status = "unchecked"
    else:
        status = "present" if records else "absent"
    stage = {"status": status, "event_count": len(records), "evidence": _refs(records)}
    if reason:
        stage["reason"] = reason
    return stage


def _is_gui_action(action: str) -> bool:
    return action.startswith("agent.gui_button")


def _gui_target(command: str, received: dict[str, Any] | None) -> str:
    if received:
        args = received["fields"].get("arguments") or []
        if args:
            return str(args[0])
    parts = command.split()
    return parts[1] if len(parts) > 1 else ""


def _owner_events_for_gui(target: str, after: list[dict[str, Any]]) -> list[dict[str, Any]]:
    owner = []
    widget_id = target.rsplit(":", 1)[-1]
    for record in after:
        name = record["event"]
        fields = record["fields"]
        if name in GUI_OWNER_EVENTS.get(target, ()):
            owner.append(record)
        elif (name == "map-editor.actor.field.focused" and
              str(fields.get("widget_id") or "") == target):
            owner.append(record)
        elif name in GUI_WIDGET_EVENTS and str(fields.get("widget_id") or "") == widget_id:
            owner.append(record)
    return owner


def build_packet(run_dir: Path, specs: list[dict[str, Any]] | None = None,
                 events: list[dict[str, Any]] | None = None) -> dict[str, Any]:
    """Build a compact evidence packet.

    Without specs, action-bearing terminal commands are discovered from the
    journal. Consumed stages use only known owner mappings; state, visibility
    and persistence stay ``unchecked`` unless a spec declares expectations.
    """
    run_dir = Path(run_dir)
    manifest = load_manifest(run_dir)
    if events is None:
        events = load_events(run_dir)
    by_correlation: dict[str, list[dict[str, Any]]] = defaultdict(list)
    for record in events:
        if record["correlation_id"]:
            by_correlation[record["correlation_id"]].append(record)

    discovered: list[dict[str, Any]] = []
    if specs is None:
        seen = set()
        for record in events:
            if record["event"] not in ("terminal.command.received", "dev-loop.command.delivered"):
                continue
            correlation = record["correlation_id"]
            if not correlation or correlation in seen:
                continue
            group = by_correlation.get(correlation, [])
            received = next((e for e in group if e["event"] == "terminal.command.received"), None)
            if not received:
                continue
            command = str(received["fields"].get("command") or "")
            full = " ".join([command, *[str(a) for a in received["fields"].get("arguments") or []]]).strip()
            if command not in LOCAL_ACTION_COMMANDS and command not in GUI_OWNER_EVENTS:
                continue
            seen.add(correlation)
            discovered.append({"id": f"step-{len(discovered) + 1}", "command": full, "correlation_id": correlation})
        specs = discovered

    screenshots = []
    for path in sorted(run_dir.glob("*/screenshots/*.json")):
        try:
            sidecar = json.loads(path.read_text(encoding="utf-8"))
        except (OSError, ValueError):
            continue
        if sidecar.get("result") == "captured" and sidecar.get("png"):
            screenshots.append({"sidecar": str(path), **sidecar})

    steps = []
    # Steps are ordered by the first journal occurrence of their correlation id.
    order = {corr: min((e["line"] for e in group), default=0) for corr, group in by_correlation.items()}
    ordered_specs = sorted(enumerate(specs), key=lambda pair: (order.get(str(pair[1].get("correlation_id") or ""), 10**9), pair[0]))
    for _, spec in ordered_specs:
        correlation = str(spec.get("correlation_id") or "")
        group = by_correlation.get(correlation, []) if correlation else []
        received = next((e for e in group if e["event"] == "terminal.command.received"), None)
        command = str(spec.get("command") or "")
        if not command and received:
            command = " ".join([str(received["fields"].get("command") or ""),
                                *[str(a) for a in received["fields"].get("arguments") or []]])
        action = command.split()[0] if command else "unknown"
        expected = spec.get("expect") or {}
        scoped_events = events
        if received:
            next_received = next(
                (e for e in events if e["instance"] == received["instance"] and
                 e["line"] > received["line"] and e["event"] == "terminal.command.received"),
                None,
            )
            start_wall = received.get("wall_time") or ""
            end_wall = (next_received or {}).get("wall_time") or ""
            if start_wall:
                scoped_events = [
                    e for e in events
                    if (not e.get("wall_time") or e["wall_time"] >= start_wall) and
                       (not end_wall or not e.get("wall_time") or e["wall_time"] <= end_wall)
                ]
        requested_events = [e for e in group if e["event"] == "dev-loop.command.delivered"]
        if not requested_events:
            requested_events = [e for e in group if e["event"] == "terminal.command.received"]
        delivered_events: list[dict[str, Any]] = []
        failed_events: list[dict[str, Any]] = []
        consumed_events: list[dict[str, Any]] = []
        stage_reason = ""
        anchor = received

        if action == "agent.gui_button":
            target = _gui_target(command, received)
            failed_events = [e for e in group if e["event"] == "agent.gui.button.failed"]
            delivered_events = [e for e in group if e["event"] == "agent.gui.button"]
            if failed_events:
                stage_reason = "target_missing"
            # Owner events do not share the command correlation id. Search the
            # bounded interval from delivery to the next terminal command.
            anchor = (delivered_events or failed_events or [received])[0] if (delivered_events or failed_events or received) else None
            if anchor and delivered_events:
                after = [e for e in events if e["instance"] == anchor["instance"] and e["line"] > anchor["line"]]
                for e in after:
                    if e["event"] == "terminal.command.received" and e["correlation_id"] != correlation:
                        break
                    consumed_events = _owner_events_for_gui(target, [e])
                    if consumed_events:
                        break
            if expected.get("consumed"):
                consumed_events = _matching(scoped_events, expected["consumed"])
        elif action in ("agent.input", "agent.hold", "agent.shoot", "agent.mouse_click",
                        "agent.mouse_move", "agent.mouse_scroll", "agent.mouse_down", "agent.mouse_up"):
            delivered_events = [e for e in events if e["event"] == "input.normalized" and e["correlation_id"] == correlation]
            if not delivered_events and received:
                delivered_events = [e for e in group if e["correlation_id"] == correlation and
                                    (e["event"].startswith("agent.") or
                                     e["event"] in ("avatar.command.dispatch", "weapon.attack.command"))]
            consumed_events = _matching(scoped_events, expected.get("consumed"))
        elif action == "agent.move" or action == "agent.action":
            delivered_events = [e for e in events if e["correlation_id"] == correlation and
                                e["event"] in ("input.normalized", "agent.move.applied", "agent.action.applied")]
            consumed_events = [e for e in events if e["correlation_id"] == correlation and
                               e["event"] in ("agent.move.applied", "agent.action.applied")]
        else:
            delivered_events = [e for e in group if e["event"] == "terminal.command.resolved"]
            consumed_events = _matching(scoped_events, expected.get("consumed"))

        if expected.get("consumed") and action in ("agent.input", "editor.request", "agent.move", "agent.action"):
            consumed_events = _matching(scoped_events, expected["consumed"])
        state_events = _matching(scoped_events, expected.get("state_changed"))
        state_extra: dict[str, Any] = {}
        move_state_checked = False
        if action == "agent.move" and "state_changed" not in expected:
            moves = [e for e in events if e["correlation_id"] == correlation and
                     e["event"] == "agent.move.applied"]
            start = next((e for e in moves if e["fields"].get("phase") == "start"), None)
            end = next((e for e in moves if e["fields"].get("phase") == "end"), None)
            if start and end:
                p0 = start["fields"].get("player_position") or []
                p1 = end["fields"].get("player_position") or []
                if len(p0) == 3 and len(p1) == 3:
                    distance = math.sqrt(sum((p1[i] - p0[i]) ** 2 for i in range(3)))
                    state_extra["displacement_m"] = round(distance, 4)
                    state_extra["start_tick"] = start.get("tick")
                    state_extra["end_tick"] = end.get("tick")
                    if distance >= float(spec.get("min_displacement_m", 0.05)):
                        state_events = [start, end]
            move_state_checked = True
        persisted_events = _matching(scoped_events, expected.get("persisted"))

        delivered_checked = True
        if failed_events and not delivered_events:
            delivered = _stage([], required=True, reason=stage_reason)
            delivered["evidence"] = _refs(failed_events)
        else:
            delivered = _stage(delivered_events, required=True, checked=delivered_checked,
                               reason="target_missing" if failed_events else "")

        operation = command.split()[-1] if command.split() else ""
        gui_semantic_click = action == "agent.gui_button" and operation not in ("down", "up")
        consumed_required = bool(expected.get("consumed")) or gui_semantic_click
        consumed = _stage(consumed_events, required=consumed_required,
                          checked=bool(expected.get("consumed")) or consumed_required)
        if action == "agent.gui_button" and operation in ("down", "up") and not expected.get("consumed"):
            consumed["status"] = "unchecked"
            consumed["reason"] = "pointer_press_release_only"

        state_checked = "state_changed" in expected or move_state_checked
        visible_checked = bool(spec.get("visible")) or "visible" in expected
        visible_events: list[dict[str, Any]] = []
        if visible_checked and anchor:
            explicit_images = set()
            if spec.get("screenshot"):
                explicit_images.add(Path(str(spec.get("screenshot"))).resolve())
            for extra in spec.get("images") or []:
                if extra:
                    explicit_images.add(Path(str(extra)).resolve())
            candidates = [s for s in screenshots if s.get("captured_tick", 0) > 0 and
                          Path(s.get("sidecar", "")).parent.parent.name == anchor["instance"]]
            chosen = []
            if explicit_images:
                chosen = [s for s in screenshots
                          if Path(s.get("png", "")).resolve() in explicit_images]
            if not chosen:
                # Without an explicit sample, associate the first captured frame
                # after the action. This is a sampled frame, not visual proof.
                after_shots = [s for s in candidates if s.get("captured_tick", 0) >=
                               int(anchor.get("tick") or anchor.get("client_tick") or 0)]
                shot = (after_shots or candidates or [None])[0]
                chosen = [shot] if shot else []
            for shot in chosen:
                visible_events.append({
                    "event": "agent.screenshot.captured",
                    "event_id": "",
                    "instance": Path(shot["sidecar"]).parent.parent.name,
                    "tick": shot.get("captured_tick"),
                    "journal": shot.get("journal_path", ""),
                    "line": 0,
                    "image": shot.get("png"),
                    "sidecar": shot.get("sidecar"),
                    "fields": {"result": shot.get("result"), "png_sha256": shot.get("png_sha256")},
                })
        state_stage = _stage(state_events, checked=state_checked)
        state_stage.update(state_extra)
        stages = {
            "requested": _stage(requested_events),
            "delivered": delivered,
            "consumed": consumed,
            "state_changed": state_stage,
            "visible": _stage(visible_events, checked=visible_checked),
            "persisted": _stage(persisted_events, checked="persisted" in expected),
        }
        requirements = spec.get("require") or ["requested", "delivered"]
        if consumed_required or expected.get("consumed"):
            requirements.append("consumed")
        if state_checked:
            requirements.append("state_changed")
        if visible_checked:
            requirements.append("visible")
        if "persisted" in expected:
            requirements.append("persisted")
        requirements = list(dict.fromkeys(requirements))
        first_missing = next((name for name in STAGES if name in requirements and stages[name]["status"] != "present"), "")
        steps.append({
            "id": str(spec.get("id") or f"step-{len(steps) + 1}"),
            "command": command,
            "action": action,
            "correlation_id": correlation,
            "required": requirements,
            "stages": stages,
            "first_missing_stage": first_missing,
            "verdict": "failed" if first_missing else "evidenced",
            "failure_reason": stage_reason or (
                "no_evidence_for_" + first_missing if first_missing else ""
            ),
            "visible_events": _refs(visible_events),
        })

    build = manifest.get("build_identity") or {}
    return {
        "schema_version": 1,
        "kind": "agent_evidence_packet",
        "generated_utc": datetime.now(timezone.utc).isoformat().replace("+00:00", "Z"),
        "run_id": manifest.get("run_id") or run_dir.name,
        "run_dir": str(run_dir),
        "run_status": manifest.get("status", ""),
        "build": {
            "game_generation": build.get("game_generation"),
            "game_dll_sha256": build.get("game_dll_sha256"),
            "executable_sha256": build.get("executable_sha256"),
            "build_id": build.get("build_id"),
        },
        "instances": [
            {"instance_id": row.get("instance_id"), "role": row.get("role"), "pid": row.get("pid"),
             "journal_path": row.get("journal_path")}
            for row in manifest.get("instances") or []
        ],
        "steps": steps,
        "summary": {
            "step_count": len(steps),
            "evidenced": sum(1 for step in steps if step["verdict"] == "evidenced"),
            "failed": sum(1 for step in steps if step["verdict"] == "failed"),
            "first_failure": next(({"step_id": step["id"], "stage": step["first_missing_stage"],
                                    "reason": step["failure_reason"]} for step in steps if step["verdict"] == "failed"), None),
        },
    }


def render_markdown(packet: dict[str, Any]) -> str:
    lines = [
        f"# Evidence packet — run {packet['run_id']}",
        "",
        f"- Run directory: `{packet['run_dir']}`",
        f"- Status: {packet['run_status']}",
        f"- Game generation: {packet['build'].get('game_generation')}",
        f"- DLL SHA-256: `{packet['build'].get('game_dll_sha256')}`",
        f"- Result: {packet['summary']['evidenced']} evidenced, {packet['summary']['failed']} failed",
        "",
    ]
    for step in packet["steps"]:
        lines.append(f"## {step['id']} — `{step['command']}`")
        lines.append("")
        lines.append(f"- Verdict: **{step['verdict']}**" + (
            f" (first missing: `{step['first_missing_stage']}`, reason: {step['failure_reason']})"
            if step["first_missing_stage"] else ""))
        for stage_name in STAGES:
            stage = step["stages"][stage_name]
            refs = ", ".join(
                f"`{ref['event']}` {ref['instance']}:{ref['line']} tick={ref['tick']}"
                for ref in stage["evidence"]
            )
            lines.append(f"- {stage_name}: **{stage['status']}**" + (f" — {refs}" if refs else ""))
        lines.append("")
    return "\n".join(lines)
