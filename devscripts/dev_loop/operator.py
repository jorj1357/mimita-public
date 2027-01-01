# R-AGENT-OPERATOR-01: bounded observe/act/verify operator over existing dev-loop input.
"""Execute declared real actions and stop on the first unsupported claim.

This module invokes only the existing dev-loop command path and existing
client commands (agent.gui_button, agent.input, agent.move, editor, ...).
It never injects input itself and never retries a mutating action after state
already changed.
"""
from __future__ import annotations

import json
import os
import re
import subprocess
import sys
import time
from datetime import datetime, timezone
from pathlib import Path
from typing import Any

ROOT = Path(__file__).resolve().parents[2]
if str(ROOT) not in sys.path:
    sys.path.insert(0, str(ROOT))
from devscripts.dev_loop.evidence_packet import build_packet, load_manifest, read_instance_events
from devscripts.dev_loop import parallel_test_runs as parallel_runs


def utc_now() -> str:
    return datetime.now(timezone.utc).isoformat().replace("+00:00", "Z")


def find_run(run: str) -> Path:
    path = Path(run)
    if path.is_dir() and (path / "run.json").is_file():
        return path.resolve()
    logs = ROOT / "logs"
    matches = sorted(logs.glob(f"*/{run}")) if logs.is_dir() else []
    matches = [item for item in matches if (item / "run.json").is_file()]
    if not matches:
        raise SystemExit(f"run not found: {run}")
    return matches[-1].resolve()


class Operator:
    def __init__(self, run_dir: Path, owner: str = "", command_timeout: float = 45.0):
        self.run_dir = run_dir
        self.manifest = load_manifest(run_dir)
        self.run_id = str(self.manifest.get("run_id") or run_dir.name)
        self.owner = owner
        self.command_timeout = command_timeout
        self.clients = [row.get("instance_id") for row in self.manifest.get("instances") or []
                        if row.get("role") == "client" and row.get("instance_id")]
        self.client = self.clients[0] if self.clients else "client-01"
        self.journal = run_dir / self.client / "events.jsonl"
        self.specs: list[dict[str, Any]] = []
        self.records: list[dict[str, Any]] = []
        self.evidence_dir = run_dir / "evidence"
        self.evidence_dir.mkdir(parents=True, exist_ok=True)
        self._journal_cache: dict[str, dict[str, Any]] = {}

    def _read_file_records(self, path: Path, instance: str) -> list[dict[str, Any]]:
        key = str(path)
        cached = self._journal_cache.get(key)
        if cached is None:
            cached = {"offset": 0, "line": 0, "records": []}
            self._journal_cache[key] = cached
        try:
            size = path.stat().st_size
        except OSError:
            return cached["records"]
        if size < cached["offset"]:
            cached.update({"offset": 0, "line": 0, "records": []})
        if size > cached["offset"]:
            try:
                with path.open("rb") as handle:
                    handle.seek(cached["offset"])
                    data = handle.read()
            except OSError:
                return cached["records"]
            end = data.rfind(b"\n")
            if end >= 0:
                chunk = data[: end + 1]
                cached["offset"] += len(chunk)
                for raw in chunk.splitlines():
                    cached["line"] += 1
                    try:
                        record = json.loads(raw.decode("utf-8", errors="replace"))
                    except (ValueError, TypeError):
                        continue
                    if not isinstance(record, dict):
                        continue
                    fields = record.get("fields") or {}
                    if not isinstance(fields, dict):
                        fields = {}
                    cached["records"].append({
                        "event": str(record.get("event") or ""),
                        "event_id": str(record.get("event_id") or ""),
                        "correlation_id": str(record.get("correlation_id") or ""),
                        "line": 0, "journal_line": cached["line"],
                        "journal": str(path), "instance": instance,
                        "process": str(record.get("process") or ""),
                        "tick": record.get("tick", fields.get("tick")),
                        "client_tick": record.get("client_tick", fields.get("client_tick")),
                        "wall_time": str(record.get("wall_time") or ""),
                        "fields": fields,
                    })
        return cached["records"]

    def _events(self) -> list[dict[str, Any]]:
        result: list[dict[str, Any]] = []
        for instance_dir in sorted(self.run_dir.iterdir()):
            if not instance_dir.is_dir():
                continue
            if not instance_dir.name.startswith(("client-", "server-", "dev-loop")):
                continue
            files = sorted(instance_dir.glob("events-*.jsonl"))
            active = instance_dir / "events.jsonl"
            if active.is_file():
                files.append(active)
            sequence = 0
            for path in files:
                for record in self._read_file_records(path, instance_dir.name):
                    sequence += 1
                    record["line"] = sequence
                    result.append(record)
        return result

    def _client_events(self, client: str | None = None) -> list[dict[str, Any]]:
        target = client or self.client
        return [event for event in self._events() if event["instance"] == target]

    def _send(self, command: str, timeout: float | None = None,
              client: str | None = None) -> dict[str, Any]:
        target = client or self.client
        started = time.monotonic()
        try:
            queued = parallel_runs.queue_parallel_command(self.run_id, target, command)
        except Exception as error:  # noqa: BLE001 - report delivery failure as evidence
            return {"ok": False, "error": "queue_failed", "command": command,
                    "seconds": round(time.monotonic() - started, 3), "detail": str(error)}
        return {"ok": True, "command": command, "seconds": round(time.monotonic() - started, 3),
                "result": {"request_id": queued.get("request_id"),
                           "queue_path": queued.get("queue_path")},
                "request_id": queued.get("request_id")}

    def _matching_received(self, command: str, before_line: int,
                           client: str | None = None) -> dict[str, Any] | None:
        for event in reversed(self._client_events(client)):
            if event["line"] <= before_line:
                break
            fields = event["fields"]
            if event["event"] == "terminal.command.received" and str(fields.get("command") or "") == command.split()[0]:
                return event
        return None

    def _wait_for(self, patterns: list[str] | None, timeout: float, after_line: int = 0,
                  client: str | None = None) -> dict[str, Any]:
        if not patterns:
            return {"met": True, "reason": "no_expectation"}
        compiled = [re.compile(pattern) for pattern in patterns]
        deadline = time.monotonic() + timeout
        while time.monotonic() < deadline:
            events = [event for event in self._client_events(client) if event["line"] > after_line]
            for pattern in compiled:
                if any(pattern.match(event["event"]) for event in events):
                    return {"met": True}
            time.sleep(0.25)
        return {"met": False, "reason": "expectation_timeout"}

    def _wait_move_end(self, correlation: str, timeout: float,
                       client: str | None = None) -> dict[str, Any]:
        deadline = time.monotonic() + timeout
        while time.monotonic() < deadline:
            for event in self._client_events(client):
                if (event["event"] == "agent.move.applied" and
                        event["correlation_id"] == correlation and
                        event["fields"].get("phase") == "end"):
                    return {"met": True, "event": event["event"], "tick": event.get("tick")}
            time.sleep(0.25)
        return {"met": False, "reason": "move_end_timeout"}

    def _screenshot(self, step_id: str, name: str, client: str | None = None) -> str:
        target = client or self.client
        shot = f"{step_id}-{name}.png".replace(" ", "_")
        rel = (self.run_dir / target / "screenshots" / shot).relative_to(ROOT).as_posix()
        result = self._send(f"agent.screenshot {rel}", timeout=15, client=target)
        sidecar = Path(ROOT / rel).with_suffix(".json")
        deadline = time.monotonic() + 12
        while time.monotonic() < deadline and not sidecar.is_file():
            time.sleep(0.2)
        return str(sidecar.with_suffix(".png")) if sidecar.is_file() else ""

    def _save(self, status: str, current: dict[str, Any] | None = None) -> dict[str, Any]:
        packet = (build_packet(self.run_dir, self.specs, events=self._events())
                  if self.specs else {"steps": [], "summary": {}})
        report = {
            "schema_version": 1, "kind": "agent_operator_report",
            "updated_utc": utc_now(), "run_id": self.run_id,
            "owner": self.owner, "status": status,
            "current": current or {}, "steps": self.records,
            "packet_summary": packet.get("summary", {}),
            "packet": packet,
        }
        target = self.evidence_dir / "operator.json"
        tmp = target.with_suffix(".tmp")
        tmp.write_text(json.dumps(report, indent=2), encoding="utf-8")
        os.replace(tmp, target)
        return report

    def run_step(self, step: dict[str, Any], index: int) -> dict[str, Any]:
        step_id = str(step.get("id") or f"step-{index}")
        command = str(step.get("command") or "").strip()
        if not command:
            raise ValueError(f"step {step_id} has no command")
        if step.get("requires_owner") and self.owner and self.manifest.get("agent") not in ("", self.owner):
            return {"id": step_id, "command": command, "verdict": "failed",
                    "failure_reason": "run_not_owned", "current": {"status": "stopped"}}
        expect = step.get("expect") or {}
        client = str(step.get("client") or self.client)
        if self.clients and client not in self.clients:
            return {"id": step_id, "command": command, "verdict": "failed",
                    "failure_reason": "unknown_client", "current": {"status": "stopped"}}
        max_attempts = 1 + max(0, min(2, int(step.get("retries") or 0)))
        allow_retry = bool(step.get("safe_retry")) and bool(step.get("idempotent"))
        attempts: list[dict[str, Any]] = []
        for attempt in range(1, max_attempts + 1):
            current = {"id": step_id, "command": command, "client": client,
                       "status": "running", "attempt": attempt,
                       "started_utc": utc_now()}
            self._save("running", current)
            events_before = self._client_events(client)
            before_line = events_before[-1]["line"] if events_before else 0
            send = self._send(command, client=client)
            received = self._matching_received(command, before_line, client=client)
            correlation = received["correlation_id"] if received else ""
            if not correlation:
                # The command may not have reached a terminal. Give the journal a short window.
                deadline = time.monotonic() + 2
                while time.monotonic() < deadline and not correlation:
                    time.sleep(0.2)
                    received = self._matching_received(command, before_line, client=client)
                    correlation = received["correlation_id"] if received else ""
            if not correlation:
                # issue-eb1310e3795e: queued request id is the same correlation
                # id terminal.command.* uses; retain it when legacy/truncated
                # fields omit the command name.
                send_result = send.get("result") if isinstance(send.get("result"), dict) else {}
                correlation = str(send_result.get("request_id") or send.get("request_id") or "")
            spec = {
                "id": step_id, "command": command, "correlation_id": correlation,
                "client": client,
                "expect": {key: expect[key] for key in ("consumed", "state_changed", "persisted") if key in expect},
                "visible": bool(step.get("visible")),
            }
            frame_paths: list[str] = []
            frame_count = max(0, min(12, int(step.get("record_frames") or 0)))
            record_clients = step.get("record_clients") or [client]
            if frame_count and correlation:
                interval = max(0.12, float(step.get("record_interval_seconds") or 0.3))
                for frame_index in range(frame_count):
                    for record_client in record_clients:
                        frame_path = self._screenshot(
                            step_id, f"frame_{frame_index:02d}",
                            client=record_client if record_client in self.clients else client)
                        if frame_path:
                            frame_paths.append(frame_path)
                    if frame_index + 1 < frame_count:
                        time.sleep(interval)
            if spec["expect"].get("consumed") or spec["expect"].get("state_changed"):
                wait = self._wait_for(spec["expect"].get("consumed") or spec["expect"].get("state_changed"),
                                      float(step.get("timeout_seconds") or 12), before_line,
                                      client=client)
            else:
                wait = {"met": True}
            if command.startswith("agent.move ") and correlation:
                move_wait = self._wait_move_end(correlation, float(step.get("timeout_seconds") or 20),
                                                client=client)
                wait = move_wait if wait.get("met", True) else wait
            image = ""
            images: list[str] = []
            visible_clients = step.get("visible_clients")
            if step.get("visible"):
                targets = visible_clients if isinstance(visible_clients, list) and visible_clients else [client]
                for target in targets:
                    shot = self._screenshot(
                        step_id, step.get("screenshot_name") or "action",
                        client=target if target in self.clients else client)
                    if shot:
                        images.append(shot)
                if images:
                    image = images[0]
            if image:
                spec["screenshot"] = image
            if len(images) > 1:
                spec["images"] = images
            # Replace a prior attempt's spec for the same step id with this attempt.
            self.specs = [old for old in self.specs if old["id"] != step_id] + [spec]
            packet = build_packet(self.run_dir, self.specs, events=self._events())
            packet_step = next((item for item in packet["steps"] if item["id"] == step_id), None)
            verdict = packet_step["verdict"] if packet_step else "failed"
            reason = packet_step["failure_reason"] if packet_step else "not_in_packet"
            if verdict == "evidenced" and not wait["met"]:
                verdict, reason = "failed", "expectation_timeout"
            attempt_record = {
                "attempt": attempt, "command_result": send, "packet_step": packet_step,
                "image": image, "images": images, "frames": frame_paths, "wait": wait,
            }
            attempts.append(attempt_record)
            if verdict == "evidenced":
                record = {"id": step_id, "command": command, "client": client,
                          "verdict": verdict,
                          "first_missing_stage": "", "failure_reason": "", "attempts": attempts,
                          "image": image, "images": images}
                self.records = [old for old in self.records if old["id"] != step_id] + [record]
                return record
            retryable = allow_retry and reason in ("no_evidence_for_requested", "no_evidence_for_delivered",
                                                   "command_timeout", "expectation_timeout")
            if not retryable or attempt == max_attempts:
                record = {"id": step_id, "command": command, "client": client,
                          "verdict": "failed",
                          "first_missing_stage": packet_step["first_missing_stage"] if packet_step else "",
                          "failure_reason": reason, "attempts": attempts, "image": image,
                          "images": images}
                self.records = [old for old in self.records if old["id"] != step_id] + [record]
                return record
            time.sleep(0.5)
        raise AssertionError("unreachable")

    def run_plan(self, plan: dict[str, Any]) -> dict[str, Any]:
        steps = plan.get("steps") or []
        current = None
        for index, step in enumerate(steps, 1):
            record = self.run_step(step, index)
            if record["verdict"] != "evidenced":
                current = {"id": record["id"], "status": "failed",
                           "first_missing_stage": record.get("first_missing_stage"),
                           "failure_reason": record.get("failure_reason")}
                return self._save("failed", current)
        current = {"id": "", "status": "complete"}
        return self._save("complete", current)


def render_report(report: dict[str, Any]) -> str:
    lines = [f"# Autonomous operator — run {report['run_id']}",
             "", f"Status: **{report['status']}**", ""]
    for step in report["steps"]:
        mark = "PASS" if step["verdict"] == "evidenced" else "FAIL"
        lines.append(f"- {mark} `{step['id']}` — `{step['command']}`")
        if step["verdict"] != "evidenced":
            lines.append(f"  - first missing: `{step.get('first_missing_stage')}` ({step.get('failure_reason')})")
        for image in step.get("images") or ([step["image"]] if step.get("image") else []):
            lines.append(f"  - image: `{image}`")
    return "\n".join(lines) + "\n"
