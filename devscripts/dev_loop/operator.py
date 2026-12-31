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
        self.client = next((row.get("instance_id") for row in self.manifest.get("instances") or []
                            if row.get("role") == "client"), "client-01")
        self.journal = run_dir / self.client / "events.jsonl"
        self.specs: list[dict[str, Any]] = []
        self.records: list[dict[str, Any]] = []
        self.evidence_dir = run_dir / "evidence"
        self.evidence_dir.mkdir(parents=True, exist_ok=True)

    def _client_events(self) -> list[dict[str, Any]]:
        return read_instance_events(self.run_dir, self.run_dir / self.client)

    def _send(self, command: str, timeout: float | None = None) -> dict[str, Any]:
        argv = [sys.executable, str(ROOT / "devscripts" / "dev-loop.py"),
                "--run-id", self.run_id, "--client", self.client, "--command", command, "--json"]
        started = time.monotonic()
        try:
            proc = subprocess.run(argv, cwd=str(ROOT), capture_output=True, text=True,
                                  timeout=timeout or self.command_timeout)
        except subprocess.TimeoutExpired as error:
            return {"ok": False, "error": "command_timeout", "command": command,
                    "seconds": round(time.monotonic() - started, 3), "detail": str(error)}
        payload: Any = None
        try:
            payload = json.loads(proc.stdout.strip()) if proc.stdout.strip() else None
        except ValueError:
            payload = None
        return {"ok": proc.returncode == 0, "command": command, "seconds": round(time.monotonic() - started, 3),
                "returncode": proc.returncode, "result": payload,
                "stderr": (proc.stderr or "").strip()[-500:], "stdout": (proc.stdout or "").strip()[-500:]}

    def _matching_received(self, command: str, before_line: int) -> dict[str, Any] | None:
        for event in reversed(self._client_events()):
            if event["line"] <= before_line:
                break
            fields = event["fields"]
            if event["event"] == "terminal.command.received" and str(fields.get("command") or "") == command.split()[0]:
                return event
        return None

    def _wait_for(self, patterns: list[str] | None, timeout: float, after_line: int = 0) -> dict[str, Any]:
        if not patterns:
            return {"met": True, "reason": "no_expectation"}
        compiled = [re.compile(pattern) for pattern in patterns]
        deadline = time.monotonic() + timeout
        while time.monotonic() < deadline:
            events = [event for event in self._client_events() if event["line"] > after_line]
            for pattern in compiled:
                if any(pattern.match(event["event"]) for event in events):
                    return {"met": True}
            time.sleep(0.25)
        return {"met": False, "reason": "expectation_timeout"}

    def _wait_move_end(self, correlation: str, timeout: float) -> dict[str, Any]:
        deadline = time.monotonic() + timeout
        while time.monotonic() < deadline:
            for event in self._client_events():
                if (event["event"] == "agent.move.applied" and
                        event["correlation_id"] == correlation and
                        event["fields"].get("phase") == "end"):
                    return {"met": True, "event": event["event"], "tick": event.get("tick")}
            time.sleep(0.25)
        return {"met": False, "reason": "move_end_timeout"}

    def _screenshot(self, step_id: str, name: str) -> str:
        shot = f"{step_id}-{name}.png".replace(" ", "_")
        rel = (self.run_dir / self.client / "screenshots" / shot).relative_to(ROOT).as_posix()
        result = self._send(f"agent.screenshot {rel}", timeout=15)
        sidecar = Path(ROOT / rel).with_suffix(".json")
        deadline = time.monotonic() + 12
        while time.monotonic() < deadline and not sidecar.is_file():
            time.sleep(0.2)
        return str(sidecar.with_suffix(".png")) if sidecar.is_file() else ""

    def _save(self, status: str, current: dict[str, Any] | None = None) -> dict[str, Any]:
        packet = build_packet(self.run_dir, self.specs) if self.specs else {"steps": [], "summary": {}}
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
        max_attempts = 1 + max(0, min(2, int(step.get("retries") or 0)))
        allow_retry = bool(step.get("safe_retry")) and bool(step.get("idempotent"))
        attempts: list[dict[str, Any]] = []
        for attempt in range(1, max_attempts + 1):
            current = {"id": step_id, "command": command, "status": "running", "attempt": attempt,
                       "started_utc": utc_now()}
            self._save("running", current)
            events_before = self._client_events()
            before_line = events_before[-1]["line"] if events_before else 0
            send = self._send(command)
            received = self._matching_received(command, before_line)
            correlation = received["correlation_id"] if received else ""
            if not correlation:
                # The command may not have reached a terminal. Give the journal a short window.
                deadline = time.monotonic() + 2
                while time.monotonic() < deadline and not correlation:
                    time.sleep(0.2)
                    received = self._matching_received(command, before_line)
                    correlation = received["correlation_id"] if received else ""
            spec = {
                "id": step_id, "command": command, "correlation_id": correlation,
                "expect": {key: expect[key] for key in ("consumed", "state_changed", "persisted") if key in expect},
                "visible": bool(step.get("visible")),
            }
            frame_paths: list[str] = []
            frame_count = max(0, min(12, int(step.get("record_frames") or 0)))
            if frame_count and correlation:
                interval = max(0.12, float(step.get("record_interval_seconds") or 0.3))
                for frame_index in range(frame_count):
                    frame_path = self._screenshot(step_id, f"frame_{frame_index:02d}")
                    if frame_path:
                        frame_paths.append(frame_path)
                    if frame_index + 1 < frame_count:
                        time.sleep(interval)
            if spec["expect"].get("consumed") or spec["expect"].get("state_changed"):
                wait = self._wait_for(spec["expect"].get("consumed") or spec["expect"].get("state_changed"),
                                      float(step.get("timeout_seconds") or 12), before_line)
            else:
                wait = {"met": True}
            if command.startswith("agent.move ") and correlation:
                move_wait = self._wait_move_end(correlation, float(step.get("timeout_seconds") or 20))
                wait = move_wait if wait.get("met", True) else wait
            image = self._screenshot(step_id, step.get("screenshot_name") or "action") if step.get("visible") else ""
            if image:
                spec["screenshot"] = image
            # Replace a prior attempt's spec for the same step id with this attempt.
            self.specs = [old for old in self.specs if old["id"] != step_id] + [spec]
            packet = build_packet(self.run_dir, self.specs)
            packet_step = next((item for item in packet["steps"] if item["id"] == step_id), None)
            verdict = packet_step["verdict"] if packet_step else "failed"
            reason = packet_step["failure_reason"] if packet_step else "not_in_packet"
            if verdict == "evidenced" and not wait["met"]:
                verdict, reason = "failed", "expectation_timeout"
            attempt_record = {
                "attempt": attempt, "command_result": send, "packet_step": packet_step,
                "image": image, "frames": frame_paths, "wait": wait,
            }
            attempts.append(attempt_record)
            if verdict == "evidenced":
                record = {"id": step_id, "command": command, "verdict": verdict,
                          "first_missing_stage": "", "failure_reason": "", "attempts": attempts,
                          "image": image}
                self.records = [old for old in self.records if old["id"] != step_id] + [record]
                return record
            retryable = allow_retry and reason in ("no_evidence_for_requested", "no_evidence_for_delivered",
                                                   "command_timeout", "expectation_timeout")
            if not retryable or attempt == max_attempts:
                record = {"id": step_id, "command": command, "verdict": "failed",
                          "first_missing_stage": packet_step["first_missing_stage"] if packet_step else "",
                          "failure_reason": reason, "attempts": attempts, "image": image}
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
        if step.get("image"):
            lines.append(f"  - image: `{step['image']}`")
    return "\n".join(lines) + "\n"
