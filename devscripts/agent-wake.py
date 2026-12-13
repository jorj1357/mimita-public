#!/usr/bin/env python3
"""Durable, model-agnostic wake queue for MiMITA agents."""

from __future__ import annotations

import argparse
import datetime
import json
import os
import re
import shutil
import subprocess
import sys
import time
import uuid
from pathlib import Path
from urllib.parse import urlencode

ROOT = Path(__file__).resolve().parents[1]
DEV_ROOT = ROOT / ".dev"
STATE_ROOT = DEV_ROOT / "agent-wake"
REQUEST_ROOT = STATE_ROOT / "requests"
LOG_ROOT = STATE_ROOT / "logs"
EVENTS_PATH = STATE_ROOT / "events.jsonl"
BUILD_READY = ROOT / "build" / "game" / "ready.json"
BUILD_CURRENT = ROOT / "build" / "game" / "current.json"
BUILD_ATTEMPT = ROOT / "build" / "game" / "last-attempt.json"
BUILD_PROGRESS = ROOT / "build" / "game" / "progress.json"
DEV_LOOP_STATE = DEV_ROOT / "state.json"
POLICY_PATH = ROOT / "config" / "dev-loop" / "agent-wake-policy.json"
ARCHIVE_ROOT = STATE_ROOT / "archive"
DAEMON_PID_PATH = STATE_ROOT / "daemon.pid"
MAINTENANCE_STAMP = STATE_ROOT / "maintenance.json"

DEFAULT_POLICY = {
    "version": 1,
    "max_active_wakes": 2,
    "max_active_wakes_during_build": 0,
    "min_available_ram_mb": 3072.0,
    "max_host_cpu_percent": 75.0,
    "child_priority": "below_normal",
    "child_priority_during_build": "idle",
    "surface": "session",
    "max_defer_seconds": 1800.0,
    "defer_event_min_seconds": 600.0,
    "stale_awaiting_send_hours": 12.0,
    "request_archive_days": 14.0,
    "daemon_interval_seconds": 5.0,
}

ACTIVE_STATUSES = {"claimed", "launched"}
TERMINAL_STATUSES = {"delivered", "cancelled", "failed"}
PRIORITY_FLAGS = {"below_normal": 0x00004000, "idle": 0x00000040}

if str(ROOT) not in sys.path:
    sys.path.insert(0, str(ROOT))

from devscripts import wake_state  # noqa: E402


class WakePaused(RuntimeError):
    """Raised when a launch is attempted while the wake queue is paused."""


def utc_now() -> str:
    return datetime.datetime.now(datetime.timezone.utc).isoformat(
        timespec="milliseconds").replace("+00:00", "Z")


def read_json(path: Path) -> dict:
    try:
        value = json.loads(path.read_text(encoding="utf-8"))
        return value if isinstance(value, dict) else {}
    except (OSError, json.JSONDecodeError):
        return {}


def write_json(path: Path, value: dict) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    temporary = path.with_suffix(path.suffix + ".tmp")
    temporary.write_text(json.dumps(value, indent=2, sort_keys=True) + "\n",
                         encoding="utf-8")
    os.replace(temporary, path)


def append_event(event: str, fields: dict, reason: str = "") -> None:
    STATE_ROOT.mkdir(parents=True, exist_ok=True)
    record = {
        "category": "AGENT_WAKE",
        "event": event,
        "event_id": "WAKE_" + uuid.uuid4().hex,
        "fields": fields,
        "level": "IMPORTANT",
        "pid": os.getpid(),
        "process": "agent-wake",
        "process_role": "agent-wake",
        "reason": reason,
        "wall_time": utc_now(),
    }
    with EVENTS_PATH.open("a", encoding="utf-8", newline="\n") as handle:
        handle.write(json.dumps(record, separators=(",", ":")) + "\n")


def policy() -> dict:
    """Wake admission policy; the config file overrides the documented defaults."""
    values = dict(DEFAULT_POLICY)
    for key, value in read_json(POLICY_PATH).items():
        if value is not None:
            values[key] = value
    return values


def epoch(value: object) -> float:
    try:
        return datetime.datetime.fromisoformat(
            str(value).replace("Z", "+00:00")).timestamp()
    except ValueError:
        return 0.0


def host_sample() -> dict:
    """Single host resource reading from the shared sampling owner."""
    try:
        from devscripts.dev_loop import build_resource_sampler
        return build_resource_sampler.sample_host_once()
    except Exception as error:  # noqa: BLE001 - admission fails closed below
        return {"available": False,
                "reason": f"host_sample_failed:{type(error).__name__}"}


def build_state() -> tuple[bool, str]:
    """Return (active, reason) for a build that would compete for host CPU/RAM."""
    state = read_json(DEV_LOOP_STATE)
    game = state.get("game_build")
    if isinstance(game, dict) and str(game.get("status") or "") in {
            "building", "running"}:
        return True, "game_dll_building"
    batch = state.get("active_batch")
    if isinstance(batch, dict) and batch:
        targets = {str(item) for item in batch.get("targets") or []}
        completed = {str(item) for item in batch.get("completed") or []}
        if targets - completed and not batch.get("failed"):
            return True, "batch_build_active"
    if state.get("batch_pending"):
        return True, "batch_build_pending"
    if str(state.get("build_status") or "") in {"building", "running"}:
        return True, "exe_build_active"
    progress = read_json(BUILD_PROGRESS)
    if str(progress.get("status") or "") in {"building", "running"}:
        return True, "game_dll_progress_active"
    return False, ""


def active_wakes() -> list[dict]:
    """Launched requests whose adapter child is still alive."""
    rows = []
    for request in load_requests():
        if str(request.get("status") or "") != "launched":
            continue
        child = int(request.get("child_pid") or 0)
        if child and pid_alive(child):
            rows.append(request)
    return rows


def admission(request: dict, *, values: dict | None = None,
              sample: dict | None = None, active: int | None = None,
              building: tuple[bool, str] | None = None,
              now: float | None = None) -> dict:
    """Decide whether one wake may start now, and why.

    Build-first: no wake starts while a build is active or pending, because
    the compile job count is RAM-bound and wake sessions sit on the same
    budget. CPU/RAM deferral is overridable after ``max_defer_seconds`` so
    reviewer work is not starved; the build rule and the quota never are.
    """
    values = values or policy()
    sample = sample if sample is not None else host_sample()
    active = len(active_wakes()) if active is None else active
    building = building if building is not None else build_state()
    now = time.time() if now is None else now
    age = max(0.0, now - epoch(request.get("created_utc")))
    base = {"sample": sample, "active": active, "age_seconds": round(age, 1),
            "building": building[0], "build_reason": building[1]}

    def deferred(reason: str, *, overridable: bool) -> dict:
        if overridable and age >= float(values["max_defer_seconds"]):
            return {**base, "admit": True, "override": True,
                    "reason": f"defer_override:{reason}"}
        return {**base, "admit": False, "override": False, "reason": reason}

    if building[0] and active >= int(values["max_active_wakes_during_build"]):
        return deferred(f"build_in_progress:{building[1]}", overridable=False)
    if active >= int(values["max_active_wakes"]):
        return deferred("wake_quota", overridable=False)
    if not sample.get("available"):
        return deferred(
            f"resource_sample_unavailable:{sample.get('reason') or 'unknown'}",
            overridable=True)
    ram = sample.get("available_ram_mb")
    if isinstance(ram, (int, float)) and float(ram) < float(
            values["min_available_ram_mb"]):
        return deferred(f"resource_pressure:ram:{int(ram)}mb", overridable=True)
    cpu = sample.get("cpu_percent")
    if isinstance(cpu, (int, float)) and float(cpu) > float(
            values["max_host_cpu_percent"]):
        return deferred(f"resource_pressure:cpu:{float(cpu):.0f}pct",
                        overridable=True)
    return {**base, "admit": True, "override": False, "reason": ""}


def _record_deferral(request: dict, decision: dict, values: dict) -> None:
    """Persist the wait reason and emit at most one reminder per reason/window."""
    reason = str(decision.get("reason") or "")
    previous = str(request.get("wait_reason") or "")
    last = epoch(request.get("deferred_utc"))
    now = time.time()
    request["wait_reason"] = reason
    request["defer_seconds"] = int(decision.get("age_seconds") or 0)
    request["updated_utc"] = utc_now()
    write_json(Path(request["_path"]), request)
    if previous == reason and now - last < float(
            values["defer_event_min_seconds"]):
        return
    request["deferred_utc"] = utc_now()
    write_json(Path(request["_path"]), request)
    sample = decision.get("sample") or {}
    append_event(
        "wake.deferred",
        {"wake": request.get("id"), "agent": request.get("agent"),
         "issue": request.get("issue"), "wait_reason": reason,
         "active_wakes": decision.get("active"),
         "cpu_percent": sample.get("cpu_percent"),
         "available_ram_mb": sample.get("available_ram_mb"),
         "build": decision.get("build_reason"),
         "age_seconds": decision.get("age_seconds")},
        "wake held for host resources or the build slot")


def pid_alive(pid: int) -> bool:
    if pid <= 0:
        return False
    if os.name == "nt":
        import ctypes
        kernel32 = ctypes.WinDLL("kernel32", use_last_error=True)
        handle = kernel32.OpenProcess(0x1000, False, int(pid))
        if not handle:
            return False
        kernel32.CloseHandle(handle)
        return True
    try:
        os.kill(pid, 0)
    except OSError:
        return False
    return True


def request_paths() -> list[Path]:
    REQUEST_ROOT.mkdir(parents=True, exist_ok=True)
    return sorted(REQUEST_ROOT.glob("*.json"))


def load_requests() -> list[dict]:
    rows = []
    for path in request_paths():
        value = read_json(path)
        if value:
            value["_path"] = str(path)
            rows.append(value)
    return rows


def _request_id(prefix: str = "wake") -> str:
    return f"{prefix}-{uuid.uuid4().hex[:12]}"


def add_request(args: argparse.Namespace) -> dict:
    paused, reason = wake_state.is_paused()
    if paused:
        raise SystemExit(
            f"wake queue is paused ({reason}); run 'agent-wake.py resume' first")
    REQUEST_ROOT.mkdir(parents=True, exist_ok=True)
    prompt = args.prompt or ""
    if args.prompt_file:
        prompt = Path(args.prompt_file).read_text(encoding="utf-8")
    if not prompt.strip():
        raise SystemExit("a prompt or --prompt-file is required")
    dedupe_key = str(args.dedupe_key or "").strip()
    if dedupe_key:
        for existing in load_requests():
            if existing.get("dedupe_key") != dedupe_key:
                continue
            if existing.get("status") in {"failed", "cancelled"}:
                existing["status"] = "queued"
                existing["attempts"] = 0
                existing["error"] = ""
                existing["child_pid"] = 0
                existing["claimed_utc"] = ""
                existing["launched_utc"] = ""
                existing["updated_utc"] = utc_now()
                write_json(Path(existing["_path"]), existing)
                append_event("wake.requeued", {
                    "wake": existing["id"], "agent": existing.get("agent"),
                    "issue": existing.get("issue"), "dedupe_key": dedupe_key,
                }, "deduplicated wake retry")
            return existing
    condition = {
        "kind": args.when,
        "journal": args.journal,
        "event": args.event,
        "field": args.field,
        "value": args.value,
        "min_generation": int(args.min_generation or 0),
        "revision": args.revision,
        "attempt_id": args.attempt_id,
        "timeout_seconds": float(args.timeout_seconds or 0),
    }
    issue = str(args.issue or "")
    if issue:
        # One live wake per issue, agent, and condition kind. Companion wakes
        # for different conditions (build-failed vs build-published) stay
        # separate because only one of them can fire.
        for existing in load_requests():
            if (existing.get("status") in ACTIVE_STATUSES | {"queued"}
                    and str(existing.get("agent") or "") == args.agent
                    and str(existing.get("issue") or "") == issue
                    and str((existing.get("condition") or {}).get("kind")
                            or "") == args.when):
                append_event("wake.deduplicated",
                             {"wake": existing.get("id"),
                              "agent": args.agent, "issue": issue,
                              "condition": args.when},
                             "duplicate wake for the same issue, agent, and condition")
                return existing
    surface = str(getattr(args, "surface", "") or policy().get("surface")
                  or "headless")
    if surface not in {"headless", "tab", "session"}:
        surface = "headless"
    now = utc_now()
    request = {
        "id": _request_id(),
        "agent": args.agent,
        "issue": args.issue,
        "adapter": args.adapter,
        "surface": surface,
        "model": args.model,
        "opencode_agent": args.opencode_agent,
        "opencode_server": getattr(args, "opencode_server", ""),
        "command": args.adapter_command,
        "prompt": prompt,
        "dedupe_key": dedupe_key,
        "condition": condition,
        "fallbacks": list(args.fallback_adapter or []),
        "status": "queued",
        "attempts": 0,
        "created_utc": now,
        "updated_utc": now,
        "claimed_utc": "",
        "launched_utc": "",
        "child_pid": 0,
        "log_path": str(LOG_ROOT / f"{now.replace(':', '-')}-{args.agent}.log"),
        "offset": 0,
        "last_condition": "",
    }
    path = REQUEST_ROOT / f"{request['id']}.json"
    write_json(path, request)
    append_event("wake.queued", {"wake": request["id"], "agent": args.agent,
                                 "issue": args.issue, "condition": condition},
                 "wake request queued")
    try:
        ensure_daemon()
    except Exception as error:  # noqa: BLE001 - an add must never fail on this
        append_event("wake.daemon.error", {"error": str(error)},
                     "wake queued but the drain daemon did not start")
    return request


def _journal_match(request: dict) -> tuple[bool, str]:
    condition = request.get("condition") or {}
    journal = Path(str(condition.get("journal") or ""))
    if not journal.is_absolute():
        journal = ROOT / journal
    if not journal.is_file():
        return False, "journal missing"
    offset = int(request.get("offset") or 0)
    try:
        with journal.open("rb") as handle:
            handle.seek(offset)
            for raw in handle:
                offset = handle.tell()
                try:
                    row = json.loads(raw.decode("utf-8", errors="replace"))
                except json.JSONDecodeError:
                    continue
                if row.get("event") != condition.get("event"):
                    continue
                field = str(condition.get("field") or "")
                expected = condition.get("value", "")
                if not field or str((row.get("fields") or {}).get(field)) == str(expected):
                    request["offset"] = offset
                    return True, f"matched event {condition.get('event')}"
            request["offset"] = offset
    except OSError as error:
        return False, f"journal read failed: {error}"
    return False, "event not seen"


def condition_met(request: dict) -> tuple[bool, str]:
    condition = request.get("condition") or {}
    kind = str(condition.get("kind") or "")
    now = time.monotonic()
    created = request.get("created_utc", "")
    timeout_seconds = float(condition.get("timeout_seconds") or 0)
    if kind == "build-published":
        ready = read_json(BUILD_READY)
        current = read_json(BUILD_CURRENT)
        generation = int(current.get("generation") or ready.get("generation") or 0)
        revision = str(current.get("revision") or ready.get("revision") or "")
        min_generation = int(condition.get("min_generation") or 0)
        expected_revision = str(condition.get("revision") or "")
        if ready.get("status") == "ready" and generation >= min_generation:
            if not expected_revision or revision == expected_revision:
                return True, f"build generation {generation} published"
        return False, f"waiting for build generation >= {min_generation}"
    if kind == "build-failed":
        attempt = read_json(BUILD_ATTEMPT)
        progress = read_json(BUILD_PROGRESS)
        expected = str(condition.get("attempt_id") or "")
        failed = (str(attempt.get("status") or "") == "failed" or
                  str(progress.get("status") or "") == "failed")
        if expected and expected not in {
                str(attempt.get("build_attempt_id") or ""),
                str(progress.get("build_attempt_id") or "")}:
            return False, f"waiting for failed attempt {expected}"
        if failed:
            return True, "build attempt failed"
        return False, "waiting for build failure"
    if kind == "journal-event":
        return _journal_match(request)
    if kind == "timeout":
        created_epoch = 0.0
        try:
            created_epoch = datetime.datetime.fromisoformat(
                created.replace("Z", "+00:00")).timestamp()
        except ValueError:
            pass
        if timeout_seconds > 0 and time.time() - created_epoch >= timeout_seconds:
            return True, "wake timeout reached"
        return False, "waiting for timeout"
    if kind == "manual":
        return True, "manual wake"
    return False, f"unknown condition {kind!r}"


def _first_line(request: dict) -> str:
    prompt = str(request.get("prompt") or "")
    summary = " ".join(
        line.strip() for line in prompt.splitlines()[:3] if line.strip())
    summary = re.sub(r"\s+", " ", summary).strip()
    if len(summary) > 160:
        summary = summary[:157].rstrip() + "..."
    parts = [f"MiMITA agent-wake {request.get('id')}",
             f"agent {request.get('agent')}"]
    issue = str(request.get("issue") or "")
    if issue:
        parts.append(f"issue {issue}")
    else:
        match = re.search(r"\bctx-[0-9a-f]{12}\b", prompt)
        if match:
            parts.append(f"context {match.group(0)}")
    if summary:
        parts.append(f"task: {summary}")
    log_path = str(request.get("log_path") or "")
    if log_path:
        parts.append("full prompt follows; if missing read "
                     f"{Path(log_path).with_suffix('.prompt.txt')}")
    else:
        parts.append("full prompt follows")
    return " | ".join(parts)


def _prompt(request: dict) -> str:
    issue = request.get("issue") or "(none)"
    return (
        _first_line(request) + "\n\n"
        f"Wake request: {request.get('id')}\n"
        f"Coordination agent: {request.get('agent')}\n"
        f"Issue: {issue}\n\n"
        "First run:\n"
        "  python devscripts/agent-coord.py begin --agent "
        f"{request.get('agent')} --task \"wake test\"\n"
        "  python devscripts/agent-coord.py sync --agent "
        f"{request.get('agent')}\n"
        f"  python devscripts/agent-coord.py observe {issue} "
        f"--agent {request.get('agent')}\n\n"
        "The sync result includes a brain_check with your current issue and "
        "claimable work. Review it before acting. When you send, ask, or reply, "
        "review the returned brain_check; if the message discusses an issue, "
        "pass --issue <id> so the discussion is appended to that issue. Use "
        "`python devscripts/agent-coord.py issue suggest <id> \"<suggestion>\" "
        f"--agent {request.get('agent')}` "
        "to append a standalone idea. Avoid duplicate issues and unrelated "
        "status notes. Claim work only when you choose to own it, using "
        "`python devscripts/agent-coord.py next --claim "
        f"--agent {request.get('agent')}`.\n\n"
        "Prior-mention recognition (required before asking the user to repeat "
        "a requirement):\n"
        "  - Use the latest user context in sync/brain_check to identify the "
        "request. Find the canonical issue by explicit ID or careful issue "
        "search, then read `issue brief <id> --cold`.\n"
        "  - The brief's user_context_recurrence gives the total distinct user "
        "messages linked to that issue and recent quote excerpts. This total is "
        "issue-wide; count only excerpts that refer to the same requirement.\n"
        "  - Same stable source_ref retries count once. Separate user messages "
        "count separately. Do not claim semantic matches when uncertain.\n"
        "  - Before replying, tell the user the confirmed number of matching "
        "mentions, cite the issue/context IDs, and state what is implemented "
        "and what proof is still missing. If the match is uncertain, say what "
        "you found and label the count uncertain instead of asking the user "
        "to repeat the request.\n\n"
        "Evidence-gap review and collaboration:\n"
        "  - Review `brain_check.build_resource_gaps` and compare the issue's "
        "acceptance criteria with the evidence actually available. A missing "
        "sample is unknown, never zero.\n"
        "  - For each new gap_key, append one evidence-backed suggestion to the "
        "best existing issue (create a complete issue only if none fits), then "
        "use an issue-linked coordination message to ask the relevant agent to "
        "review the evidence and agree on the smallest useful next check. Check "
        "the issue for that gap_key first to prevent duplicate reports.\n"
        "  - If the gap blocks your current goal and a safe in-scope fix is clear, "
        "claim and implement it under normal ownership/build rules. Otherwise "
        "leave an explicit owner, next step, and unknowns; do not infer causes, "
        "auto-close issues, or self-approve runtime proof.\n\n"
        "Do not invoke a compiler, build.py, a module worker, or a second "
        "dev-loop. The root dev-loop is the only builder. Use isolated test "
        "runs and the normal game commands. Inspect the exact run's "
        "events.jsonl for required and forbidden events. Report the first "
        "divergence, evidence, and confidence back to the issue. Follow "
        "AGENTS.md; edit code under normal ownership and build-approval rules. "
        "Commit only when the task or user asks.\n\n"
        "Proof-first completion:\n"
        "  - Review `proof status` and your task's proof record before claiming "
        "completion.\n"
        "  - A build is not behavior proof. Use the exact pinned run journal "
        "and required events.\n"
        "  - If issue context is missing, run `issue readiness` and add the "
        "missing reproduction, expected behavior, acceptance, paths, or proof "
        "expectation with `issue context`.\n"
        "  - If you are waiting for a build/test, use `next --mode waiting` "
        "to take a missing-field, missing-evidence, stale-proof, or review-only "
        "task. Never edit a file leased by another agent.\n"
        "  - Do not close a behavior issue without proven integration/unit "
        "evidence or a reasoned exemption.\n\n"
        "Requested work:\n" + request.get("prompt", "")
    )


def _desktop_opencode_root() -> Path | None:
    """Return the OpenCode desktop data root when it exists."""
    appdata = os.environ.get("APPDATA")
    if not appdata:
        return None
    root = Path(appdata) / "ai.opencode.desktop"
    return root if root.is_dir() else None


def _desktop_opencode_cli() -> Path | None:
    """Prefer the desktop app's CLI, which talks to the shared GUI service."""
    root = _desktop_opencode_root()
    if root is not None:
        candidates = sorted(
            (root / "cli").glob("*/opencode-cli.exe"),
            key=lambda path: path.parent.name,
        )
        if candidates:
            return candidates[-1]
    found = shutil.which("opencode-cli")
    return Path(found) if found else None


def _desktop_opencode_server_from_log(root: Path) -> str:
    logs = root / "logs"
    if not logs.is_dir():
        return ""
    latest = max(
        logs.glob("*/main.log"),
        key=lambda path: path.stat().st_mtime,
        default=None,
    )
    if latest is None:
        return ""
    try:
        text = latest.read_text(encoding="utf-8", errors="replace")
    except OSError:
        return ""
    matches = re.findall(r"url:\s*'?(http://127\.0\.0\.1:\d+)'?", text)
    return matches[-1] if matches else ""


def _desktop_opencode_server() -> str:
    """Resolve the shared OpenCode GUI service URL, if available."""
    explicit = os.environ.get("OPENCODE_SERVER", "").strip()
    if explicit:
        return explicit
    root = _desktop_opencode_root()
    return _desktop_opencode_server_from_log(root) if root is not None else ""


def _opencode_server_for(request: dict) -> str:
    return (str(request.get("opencode_server") or "").strip()
            or _desktop_opencode_server())


def _short_tab_prompt(request: dict, prompt_path: Path) -> str:
    """Bounded prompt for the deep link; the full prompt stays on disk."""
    issue = str(request.get("issue") or "(none)")
    return (
        f"MiMITA wake {request.get('id')} for {request.get('agent')} "
        f"(issue {issue}). Full instructions: {prompt_path}. "
        "Read that file, then run "
        f"`python devscripts/agent-coord.py begin --agent "
        f"{request.get('agent')} --task \"wake\"` and `sync` before acting."
    )


def _tab_url(request: dict, prompt_path: Path) -> str:
    """Desktop deep link that opens a visible tab with the prompt prefilled."""
    params = urlencode({
        "directory": str(ROOT),
        "prompt": _short_tab_prompt(request, prompt_path),
    })
    return f"opencode://new-session?{params}"


def _open_url(url: str) -> None:
    if os.name == "nt":
        os.startfile(url)  # noqa: S606 - intentional shell-free protocol open
        return
    subprocess.Popen(["xdg-open", url],
                     stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)


def _session_url(session_id: str) -> str:
    """Desktop deep link that opens an existing session as a visible tab."""
    return f"opencode://session/{session_id}"


def _should_open_tab(request: dict) -> bool:
    """Autonomous opencode wakes adopt the session tab; `tab` is confirm-mode."""
    return (str(request.get("adapter") or "") == "opencode"
            and str(request.get("surface") or "") in {"session", "headless"})


def _start_follower(request: dict, log_path: Path) -> None:
    """Start the bounded helper that opens the wake's session as a GUI tab."""
    if request.get("follower_pid") and pid_alive(int(request["follower_pid"])):
        return
    follow_log = Path(str(log_path)).with_suffix(".follow.log")
    flags = getattr(subprocess, "CREATE_NO_WINDOW", 0)
    if os.name == "nt":
        flags |= PRIORITY_FLAGS["idle"]
    with follow_log.open("ab") as log:
        process = subprocess.Popen(
            [sys.executable, str(Path(__file__).resolve()),
             "follow", "--wake", str(request.get("id") or "")],
            cwd=ROOT, stdout=log, stderr=subprocess.STDOUT,
            creationflags=flags)
    request["follower_pid"] = process.pid
    request["follower_started_utc"] = utc_now()
    request["updated_utc"] = utc_now()
    if request.get("_path"):
        write_json(Path(request["_path"]), request)


def follow(wake_id: str, *, attempts: int = 24, interval: float = 5.0) -> dict:
    """Open a launched wake's session as a visible desktop tab, bounded in time."""
    last_reason = "session not found"
    for attempt in range(max(1, attempts)):
        reconcile_sessions()
        request = next(
            (row for row in load_requests() if row.get("id") == wake_id), None)
        if request is None:
            return {"wake": wake_id, "opened": False, "reason": "request missing"}
        if request.get("tab_opened_utc"):
            return {"wake": wake_id, "opened": False, "reason": "already opened"}
        session_id = str(request.get("session_id") or "")
        if session_id:
            url = _session_url(session_id)
            try:
                _open_url(url)
            except Exception as error:  # noqa: BLE001 - report, keep the wake
                request["tab_error"] = str(error)
                request["updated_utc"] = utc_now()
                write_json(Path(request["_path"]), request)
                append_event("wake.tab.failed",
                             {"wake": wake_id, "session_id": session_id,
                              "error": str(error)},
                             "wake session tab could not be opened")
                return {"wake": wake_id, "opened": False,
                        "reason": f"open failed: {error}"}
            request["tab_url"] = url
            request["tab_opened_utc"] = utc_now()
            request["updated_utc"] = utc_now()
            write_json(Path(request["_path"]), request)
            append_event("wake.session.opened",
                         {"wake": wake_id,
                          "agent": request.get("agent"),
                          "issue": request.get("issue"),
                          "session_id": session_id,
                          "url": url,
                          "attempts": attempt + 1},
                         "wake session opened as a visible desktop tab")
            return {"wake": wake_id, "opened": True, "session_id": session_id,
                    "url": url}
        status = str(request.get("status") or "")
        if status in {"delivered", "failed", "cancelled"} and not session_id:
            last_reason = f"wake {status} without a matched session"
            break
        time.sleep(max(1.0, interval))
    append_event("wake.tab.skipped",
                 {"wake": wake_id, "reason": last_reason},
                 "no visible tab: the wake session was not found on the GUI service")
    return {"wake": wake_id, "opened": False, "reason": last_reason}


def daemon_alive() -> int:
    try:
        pid = int(DAEMON_PID_PATH.read_text(encoding="utf-8").strip() or 0)
    except (OSError, ValueError):
        return 0
    return pid if pid and pid_alive(pid) else 0


def ensure_daemon() -> int:
    """Start the single wake daemon when the queue needs draining.

    Only the shared checkout state root owns a daemon; tests and overlays that
    override ``MIMITA_AGENT_WAKE_ROOT`` never spawn one.
    """
    if wake_state.state_root().resolve() != STATE_ROOT.resolve():
        return 0
    if os.environ.get("MIMITA_AGENT_WAKE_NO_DAEMON", "").strip():
        return 0
    paused, _reason = wake_state.is_paused()
    if paused:
        return 0
    alive = daemon_alive()
    if alive:
        return alive
    STATE_ROOT.mkdir(parents=True, exist_ok=True)
    lock = STATE_ROOT / "daemon.lock"
    try:
        fd = os.open(str(lock), os.O_CREAT | os.O_EXCL | os.O_WRONLY)
    except FileExistsError:
        try:
            if time.time() - lock.stat().st_mtime > 60.0:
                lock.unlink()
            else:
                return daemon_alive()
        except OSError:
            return daemon_alive()
        try:
            fd = os.open(str(lock), os.O_CREAT | os.O_EXCL | os.O_WRONLY)
        except FileExistsError:
            return daemon_alive()
    try:
        os.close(fd)
        log_path = LOG_ROOT / "daemon.log"
        log_path.parent.mkdir(parents=True, exist_ok=True)
        flags = getattr(subprocess, "CREATE_NO_WINDOW", 0)
        if os.name == "nt":
            flags |= PRIORITY_FLAGS["idle"]
        with log_path.open("ab") as log:
            process = subprocess.Popen(
                [sys.executable, str(Path(__file__).resolve()), "daemon",
                 "--interval", str(policy()["daemon_interval_seconds"])],
                cwd=ROOT, stdout=log, stderr=subprocess.STDOUT,
                creationflags=flags)
        DAEMON_PID_PATH.write_text(str(process.pid), encoding="utf-8")
        append_event("wake.daemon.spawned", {"pid": process.pid},
                     "wake daemon started so deferred work drains when pressure clears")
        return process.pid
    finally:
        try:
            lock.unlink()
        except OSError:
            pass


def maintenance(*, now: float | None = None) -> dict:
    """Cancel stale confirm-tabs and archive terminal requests."""
    values = policy()
    now = time.time() if now is None else now
    stale_seconds = float(values["stale_awaiting_send_hours"]) * 3600.0
    archive_seconds = float(values["request_archive_days"]) * 86400.0
    month = datetime.datetime.now(datetime.timezone.utc).strftime("%Y-%m")
    cancelled: list[str] = []
    archived = 0
    for path in request_paths():
        request = read_json(path)
        status = str(request.get("status") or "")
        created = epoch(request.get("created_utc"))
        touched = epoch(request.get("updated_utc") or request.get("created_utc"))
        if status == "awaiting-send" and now - created >= stale_seconds:
            request["status"] = "cancelled"
            request["error"] = "stale awaiting-send wake"
            request["updated_utc"] = utc_now()
            write_json(path, request)
            append_event("wake.cancelled",
                         {"wake": request.get("id"),
                          "reason": "stale_awaiting_send"},
                         "confirm-tab wake expired without a human send")
            cancelled.append(str(request.get("id") or ""))
            status = "cancelled"
        if status in TERMINAL_STATUSES and now - touched >= archive_seconds:
            target = ARCHIVE_ROOT / month
            target.mkdir(parents=True, exist_ok=True)
            try:
                os.replace(path, target / path.name)
            except OSError:
                continue
            archived += 1
    write_json(MAINTENANCE_STAMP,
               {"utc": utc_now(), "cancelled": cancelled, "archived": archived})
    return {"cancelled": cancelled, "archived": archived}


def _adapter_command(request: dict, prompt: str, prompt_path: Path) -> list[str]:
    adapter = str(request.get("adapter") or "opencode")
    agent = str(request.get("agent") or "agent")
    if adapter == "opencode":
        server = _opencode_server_for(request)
        desktop_cli = _desktop_opencode_cli()
        if desktop_cli is not None:
            # The desktop CLI defaults to the same background service as the
            # GUI, so the session appears in the sidebar. Do not pass --server
            # or --standalone: the service owns the local auth and a --server
            # URL triggers a password prompt. Popen already sets cwd=ROOT.
            command = [str(desktop_cli), "run", "--format", "json", "--auto",
                       "--title", f"wake {request.get('id')}"]
        else:
            executable = shutil.which("opencode") or "opencode"
            command = [executable, "run", "--dir", str(ROOT), "--format", "json",
                       "--auto", "--title", f"wake {request.get('id')}"]
            if server:
                # The npm CLI can attach to the GUI service when the desktop
                # CLI binary is unavailable; auth comes from the environment.
                command.extend(["--attach", server])
        if request.get("model"):
            command.extend(["--model", str(request["model"])])
        if request.get("opencode_agent"):
            command.extend(["--agent", str(request["opencode_agent"])])
        command.append(prompt)
        return command
    if adapter == "codex":
        executable = shutil.which("codex") or "codex"
        command = [executable, "exec", "--cd", str(ROOT),
                   "--sandbox", "workspace-write", "--json", prompt]
        if request.get("model"):
            command.extend(["--model", str(request["model"])])
        return command
    command = str(request.get("command") or "")
    if not command:
        raise RuntimeError("generic adapter requires --command")
    command = command.replace("{prompt_file}", str(prompt_path))
    command = command.replace("{issue}", str(request.get("issue") or ""))
    command = command.replace("{agent}", agent)
    return [command]


def launch(request: dict, *, dry_run: bool = False,
           during_build: bool = False) -> dict:
    paused, reason = wake_state.is_paused()
    if paused:
        raise WakePaused(f"wake queue is paused ({reason})")
    subject = _prompt(request)
    log_path = Path(str(request.get("log_path") or LOG_ROOT / "wake.log"))
    log_path.parent.mkdir(parents=True, exist_ok=True)
    prompt_path = log_path.with_suffix(".prompt.txt")
    prompt_path.write_text(subject, encoding="utf-8")
    surface = str(request.get("surface") or "headless")
    if (str(request.get("adapter") or "") == "opencode" and surface == "tab"):
        tab_url = _tab_url(request, prompt_path)
        if dry_run:
            return {"wake": request["id"], "tab_url": tab_url,
                    "prompt_file": str(prompt_path), "dry_run": True}
        try:
            _open_url(tab_url)
        except Exception as error:  # noqa: BLE001 - surface the protocol failure
            request["status"] = "failed"
            request["error"] = f"tab open failed: {error}"
            request["updated_utc"] = utc_now()
            write_json(Path(request["_path"]), request)
            append_event("wake.tab.failed",
                         {"wake": request.get("id"), "error": str(error)},
                         "visible GUI tab could not be requested")
            raise
        request["attempts"] = int(request.get("attempts") or 0) + 1
        request["status"] = "awaiting-send"
        request["tab_url"] = tab_url
        request["tab_opened_utc"] = utc_now()
        request["updated_utc"] = utc_now()
        write_json(Path(request["_path"]), request)
        append_event("wake.tab.requested",
                     {"wake": request.get("id"),
                      "agent": request.get("agent"),
                      "issue": request.get("issue"),
                      "url": tab_url,
                      "prompt_file": str(prompt_path)},
                     "visible GUI tab requested; waiting for the human to send")
        return {"wake": request["id"], "tab_url": tab_url,
                "status": "awaiting-send", "prompt_file": str(prompt_path)}
    command = _adapter_command(request, subject, prompt_path)
    if dry_run:
        return {"wake": request["id"], "command": command,
                "prompt_file": str(prompt_path), "dry_run": True}
    if str(request.get("adapter") or "") == "opencode":
        desktop_cli = _desktop_opencode_cli()
        append_event(
            "wake.adapter",
            {
                "wake": request.get("id"),
                "executable": command[0] if command else "",
                "server": _opencode_server_for(request),
                "service": "desktop" if desktop_cli is not None else (
                    "attach" if "--attach" in command else "private"),
                "standalone": desktop_cli is None and "--attach" not in command,
            },
            "opencode adapter target selected for GUI visibility",
        )
    request["attempts"] = int(request.get("attempts") or 0) + 1
    request["status"] = "claimed"
    request["claimed_utc"] = utc_now()
    request["updated_utc"] = utc_now()
    write_json(Path(request["_path"]), request)
    append_event("wake.claimed", {"wake": request["id"],
                                  "agent": request.get("agent"),
                                  "adapter": request.get("adapter")},
                 "wake condition met")
    env = dict(os.environ)
    env["MIMITA_AGENT_ID"] = str(request.get("agent") or "agent")
    env["MIMITA_WAKE_ID"] = str(request.get("id") or "")
    env["MIMITA_WAKE_ISSUE"] = str(request.get("issue") or "")
    values = policy()
    priority = str(values["child_priority_during_build" if during_build
                       else "child_priority"] or "below_normal")
    creationflags = getattr(subprocess, "CREATE_NO_WINDOW", 0)
    if os.name == "nt":
        creationflags |= PRIORITY_FLAGS.get(priority,
                                            PRIORITY_FLAGS["below_normal"])
    preexec = None
    if os.name != "nt":
        preexec = lambda: os.nice(10)  # noqa: E731 - single-use child niceness
    with log_path.open("ab") as log:
        process = subprocess.Popen(
            command, cwd=ROOT, env=env, stdout=log, stderr=subprocess.STDOUT,
            shell=(str(request.get("adapter") or "") == "generic"),
            creationflags=creationflags, preexec_fn=preexec)
    request["status"] = "launched"
    request["child_pid"] = process.pid
    request["child_priority"] = priority
    request["launched_utc"] = utc_now()
    request["updated_utc"] = utc_now()
    request["wait_reason"] = ""
    write_json(Path(request["_path"]), request)
    append_event("wake.launched", {"wake": request["id"],
                                   "agent": request.get("agent"),
                                   "adapter": request.get("adapter"),
                                   "pid": process.pid,
                                   "priority": priority,
                                   "during_build": bool(during_build),
                                   "log": str(log_path)},
                 "wake adapter started")
    if _should_open_tab(request):
        _start_follower(request, log_path)
    return {"wake": request["id"], "pid": process.pid,
            "command": command, "log": str(log_path)}


def _mark_delivered(request: dict, reason: str) -> None:
    request["status"] = "delivered"
    request["delivered_utc"] = utc_now()
    request["updated_utc"] = utc_now()
    write_json(Path(request["_path"]), request)
    append_event("wake.delivered",
                 {"wake": request.get("id"),
                  "session_id": request.get("session_id")},
                 reason)


def run_once(*, dry_run: bool = False) -> list[dict]:
    paused, reason = wake_state.is_paused()
    if paused:
        return [{"disabled": True, "reason": reason}]
    values = policy()
    results = [] if dry_run else reconcile_sessions()
    sample = host_sample()
    building = build_state()
    active = len(active_wakes())
    ordered = sorted(load_requests(),
                     key=lambda row: str(row.get("created_utc") or ""))
    for request in ordered:
        if request.get("status") == "launched":
            if (not dry_run
                    and _should_open_tab(request)
                    and request.get("session_id")
                    and not request.get("tab_opened_utc")
                    and not request.get("follower_started_utc")):
                # Adopt a wake launched before the visible-tab surface existed.
                _start_follower(
                    request,
                    Path(str(request.get("log_path") or LOG_ROOT / "wake.log")))
            child = int(request.get("child_pid") or 0)
            if child and not pid_alive(child):
                if request.get("session_id"):
                    _mark_delivered(
                        request, "adapter session exists and the child exited")
                    continue
                fallbacks = list(request.get("fallbacks") or [])
                if fallbacks:
                    request["adapter"] = fallbacks.pop(0)
                    request["fallbacks"] = fallbacks
                    request["status"] = "queued"
                    request["child_pid"] = 0
                    request["updated_utc"] = utc_now()
                    write_json(Path(request["_path"]), request)
                    append_event("wake.retry",
                                 {"wake": request["id"],
                                  "adapter": request["adapter"]},
                                 "previous adapter process exited; trying fallback")
                else:
                    request["status"] = "failed"
                    request["error"] = "adapter process exited"
                    request["updated_utc"] = utc_now()
                    write_json(Path(request["_path"]), request)
                    append_event("wake.failed",
                                 {"wake": request["id"],
                                  "error": request["error"]},
                                 "adapter process exited")
            continue
        if request.get("status") not in {"queued", "claimed"}:
            continue
        if request.get("session_id"):
            # A prior reconcile already found the delivery session; do not
            # start the same wake twice just because the adapter exited.
            if not dry_run:
                _mark_delivered(
                    request, "queued wake already has a delivered session")
                results.append({"wake": request["id"],
                                "status": request["status"]})
            continue
        if request.get("status") == "claimed":
            claimed_at = str(request.get("claimed_utc") or "")
            try:
                age = time.time() - datetime.datetime.fromisoformat(
                    claimed_at.replace("Z", "+00:00")).timestamp()
            except ValueError:
                age = 9999
            if age < 300:
                continue
        met, reason = condition_met(request)
        request["last_condition"] = reason
        request["updated_utc"] = utc_now()
        write_json(Path(request["_path"]), request)
        if not met:
            continue
        decision = admission(request, values=values, sample=sample,
                             active=active, building=building)
        if not decision["admit"]:
            if not dry_run:
                _record_deferral(request, decision, values)
            results.append({"wake": request["id"], "status": "deferred",
                            "wait_reason": decision["reason"]})
            continue
        if decision.get("override"):
            append_event(
                "wake.deferred.override",
                {"wake": request["id"], "agent": request.get("agent"),
                 "reason": decision["reason"],
                 "age_seconds": decision.get("age_seconds"),
                 "active_wakes": decision.get("active")},
                "wake exceeded its max deferral; starting under resource pressure")
        try:
            results.append(launch(request, dry_run=dry_run,
                                  during_build=bool(decision.get("building"))))
            active += 1
        except Exception as error:  # noqa: BLE001 - queue must survive adapters
            request["status"] = "failed"
            request["error"] = str(error)
            request["updated_utc"] = utc_now()
            write_json(Path(request["_path"]), request)
            append_event("wake.failed", {"wake": request["id"],
                                         "error": str(error)},
                         "wake adapter failed to launch")
    return results


def reconcile_launched() -> list[dict]:
    """Recover launched requests whose child process has exited."""
    results = []
    for request in load_requests():
        if request.get("status") != "launched":
            continue
        child = int(request.get("child_pid") or 0)
        if not child or pid_alive(child):
            continue
        if request.get("session_id"):
            _mark_delivered(
                request, "adapter session exists; stale launched request")
            results.append({"wake": request["id"],
                            "status": request["status"]})
            continue
        fallbacks = list(request.get("fallbacks") or [])
        if fallbacks:
            request["adapter"] = fallbacks.pop(0)
            request["fallbacks"] = fallbacks
            request["status"] = "queued"
            request["child_pid"] = 0
            request["updated_utc"] = utc_now()
            write_json(Path(request["_path"]), request)
            append_event("wake.retry", {"wake": request["id"],
                                         "adapter": request["adapter"]},
                         "stale launched request recovered by scheduler")
        else:
            request["status"] = "failed"
            request["error"] = "adapter process exited; reconciled by scheduler"
            request["updated_utc"] = utc_now()
            write_json(Path(request["_path"]), request)
            append_event("wake.failed", {"wake": request["id"],
                                          "error": request["error"]},
                         "stale launched request reconciled by scheduler")
        results.append({"wake": request["id"], "status": request["status"]})
    return results


_SESSION_CACHE = {"at": 0.0, "rows": []}
SESSION_CACHE_SECONDS = 10.0


def _session_rows() -> list[dict]:
    """List recent OpenCode sessions from the shared GUI service."""
    executable = _desktop_opencode_cli()
    if executable is None:
        found = shutil.which("opencode")
        executable = Path(found) if found else None
    if executable is None:
        return []
    try:
        result = subprocess.run(
            [str(executable), "session", "list", "--format", "json", "-n", "30"],
            cwd=ROOT, text=True, encoding="utf-8", errors="replace",
            capture_output=True, timeout=20, check=False,
            creationflags=getattr(subprocess, "CREATE_NO_WINDOW", 0))
    except (OSError, subprocess.SubprocessError):
        return []
    try:
        rows = json.loads(result.stdout)
    except json.JSONDecodeError:
        return []
    return rows if isinstance(rows, list) else []


def _cached_session_rows() -> list[dict]:
    now = time.monotonic()
    if now - _SESSION_CACHE["at"] < SESSION_CACHE_SECONDS:
        return _SESSION_CACHE["rows"]
    rows = _session_rows()
    _SESSION_CACHE["at"] = now
    _SESSION_CACHE["rows"] = rows
    return rows


def reconcile_sessions() -> list[dict]:
    """Attach the real OpenCode session id to headless and tab wakes."""
    rows = None
    results = []
    for request in load_requests():
        if request.get("session_id"):
            continue
        if str(request.get("status") or "") not in {
                "launched", "awaiting-send", "tab-linked"}:
            continue
        if rows is None:
            rows = _cached_session_rows()
        wake_id = str(request.get("id") or "")
        match = next(
            (row for row in rows
             if wake_id and wake_id in str(row.get("title") or "")),
            None)
        if not match:
            continue
        request["session_id"] = str(match.get("id") or "")
        request["session_title"] = str(match.get("title") or "")
        request["session_matched_utc"] = utc_now()
        if str(request.get("status") or "") == "awaiting-send":
            request["status"] = "tab-linked"
        request["updated_utc"] = utc_now()
        write_json(Path(request["_path"]), request)
        append_event("wake.session",
                     {"wake": wake_id,
                      "session_id": request["session_id"],
                      "title": request["session_title"],
                      "directory": match.get("directory")},
                     "wake session identified in the shared OpenCode service")
        results.append({"wake": wake_id,
                        "session_id": request["session_id"],
                        "status": request["status"]})
    return results


def cancel_pending() -> list[str]:
    """Cancel queued/claimed requests. Launched children are left running."""
    cancelled = []
    for request in load_requests():
        if request.get("status") not in {"queued", "claimed"}:
            continue
        request["status"] = "cancelled"
        request["updated_utc"] = utc_now()
        write_json(Path(request["_path"]), request)
        append_event("wake.cancelled", {"wake": request["id"]},
                     "cancelled by pause --cancel-pending")
        cancelled.append(str(request["id"]))
    return cancelled


def status() -> dict:
    paused, reason = wake_state.is_paused()
    counts = {"queued": 0, "claimed": 0, "launched": 0,
              "awaiting-send": 0, "tab-linked": 0, "delivered": 0,
              "failed": 0, "cancelled": 0}
    deferred = []
    for request in load_requests():
        key = str(request.get("status") or "unknown")
        counts[key] = counts.get(key, 0) + 1
        if key in {"queued", "claimed"} and request.get("wait_reason"):
            deferred.append({
                "wake": request.get("id"),
                "agent": request.get("agent"),
                "issue": request.get("issue"),
                "wait_reason": request.get("wait_reason"),
                "created_utc": request.get("created_utc"),
            })
    building = build_state()
    return {
        "paused": paused,
        "reason": reason,
        "env_disabled": wake_state.env_paused(),
        "state_file": str(wake_state.state_path()),
        "policy_path": str(POLICY_PATH),
        "requests": counts,
        "active_wakes": len(active_wakes()),
        "max_active_wakes": policy().get("max_active_wakes"),
        "building": building[0],
        "build_reason": building[1],
        "deferred": deferred,
        "daemon_pid": daemon_alive(),
        "checked_utc": utc_now(),
    }


def main() -> int:
    parser = argparse.ArgumentParser()
    sub = parser.add_subparsers(dest="command", required=True)
    add = sub.add_parser("add")
    add.add_argument("--agent", required=True)
    add.add_argument("--issue", default="")
    add.add_argument("--dedupe-key", default="")
    add.add_argument("--when", required=True,
                     choices=("build-published", "build-failed",
                              "journal-event", "timeout", "manual"))
    add.add_argument("--adapter", default="opencode",
                     choices=("opencode", "codex", "generic"))
    add.add_argument("--surface", default=None,
                     choices=("headless", "tab", "session"),
                     help=("opencode delivery: headless run, a visible confirm "
                           "tab with the prompt prefilled (tab), or the policy "
                           "default that opens the created session as a visible "
                           "tab (session)"))
    add.add_argument("--fallback-adapter", action="append", default=[],
                     choices=("opencode", "codex", "generic"))
    add.add_argument("--model", default="")
    add.add_argument("--opencode-agent", default="")
    add.add_argument("--opencode-server", default="",
                     help="OpenCode GUI/service URL; auto-detected from the desktop app when omitted")
    add.add_argument("--command", dest="adapter_command", default="")
    add.add_argument("--prompt", default="")
    add.add_argument("--prompt-file", default="")
    add.add_argument("--journal", default="")
    add.add_argument("--event", default="")
    add.add_argument("--field", default="")
    add.add_argument("--value", default="")
    add.add_argument("--min-generation", type=int, default=0)
    add.add_argument("--revision", default="")
    add.add_argument("--attempt-id", default="")
    add.add_argument("--timeout-seconds", type=float, default=0)
    sub.add_parser("list")
    sub.add_parser("reconcile")
    run = sub.add_parser("run")
    run.add_argument("--once", action="store_true")
    run.add_argument("--dry-run", action="store_true")
    daemon = sub.add_parser("daemon")
    daemon.add_argument("--interval", type=float, default=5.0)
    daemon.add_argument("--dry-run", action="store_true")
    follow_parser = sub.add_parser("follow")
    follow_parser.add_argument("--wake", required=True)
    follow_parser.add_argument("--attempts", type=int, default=24)
    follow_parser.add_argument("--interval", type=float, default=5.0)
    sub.add_parser("maintenance")
    cancel = sub.add_parser("cancel")
    cancel.add_argument("wake_id")
    pause = sub.add_parser("pause")
    pause.add_argument("--reason", default="")
    pause.add_argument("--agent", default="")
    pause.add_argument("--cancel-pending", action="store_true")
    resume = sub.add_parser("resume")
    resume.add_argument("--agent", default="")
    sub.add_parser("status")
    args = parser.parse_args()
    if args.command == "add":
        print(json.dumps(add_request(args), indent=2, sort_keys=True))
        return 0
    if args.command == "list":
        print(json.dumps(load_requests(), indent=2, sort_keys=True))
        return 0
    if args.command == "reconcile":
        print(json.dumps({"launched": reconcile_launched(),
                          "sessions": reconcile_sessions()},
                         indent=2, sort_keys=True))
        return 0
    if args.command == "cancel":
        for path in request_paths():
            request = read_json(path)
            if request.get("id") == args.wake_id:
                request["status"] = "cancelled"
                request["updated_utc"] = utc_now()
                write_json(path, request)
                append_event("wake.cancelled", {"wake": args.wake_id})
                print(json.dumps(request, indent=2, sort_keys=True))
                return 0
        raise SystemExit(f"unknown wake request {args.wake_id}")
    if args.command == "pause":
        agent = (args.agent or os.environ.get("MIMITA_AGENT_ID") or
                 "wake-operator")
        record = wake_state.set_paused(agent, args.reason)
        cancelled = cancel_pending() if args.cancel_pending else []
        append_event("wake.paused", {
            "reason": record["reason"], "by": agent,
            "cancel_pending": bool(args.cancel_pending),
            "cancelled": cancelled}, "automatic wake paused")
        print(json.dumps({**record, "cancelled": cancelled,
                          "cancel_pending": bool(args.cancel_pending)},
                         indent=2, sort_keys=True))
        return 0
    if args.command == "resume":
        agent = (args.agent or os.environ.get("MIMITA_AGENT_ID") or
                 "wake-operator")
        record = wake_state.clear_paused(agent)
        append_event("wake.resumed", {
            "by": agent, "env_disabled": wake_state.env_paused()},
            "automatic wake resumed")
        try:
            record["daemon_pid"] = ensure_daemon()
        except Exception:  # noqa: BLE001 - resume must still succeed
            record["daemon_pid"] = 0
        print(json.dumps(record, indent=2, sort_keys=True))
        return 0
    if args.command == "status":
        print(json.dumps(status(), indent=2, sort_keys=True))
        return 0
    if args.command == "follow":
        print(json.dumps(follow(args.wake, attempts=args.attempts,
                                interval=args.interval),
                         indent=2, sort_keys=True))
        return 0
    if args.command == "maintenance":
        print(json.dumps(maintenance(), indent=2, sort_keys=True))
        return 0
    if args.command == "run":
        results = run_once(dry_run=args.dry_run)
        print(json.dumps(results, indent=2, sort_keys=True))
        return 0
    if args.command == "daemon":
        DAEMON_PID_PATH.parent.mkdir(parents=True, exist_ok=True)
        DAEMON_PID_PATH.write_text(str(os.getpid()), encoding="utf-8")
        append_event("wake.daemon.started", {"interval": args.interval,
                                             "pid": os.getpid()})
        last_paused = None
        last_maintenance = 0.0
        try:
            while True:
                if time.time() - last_maintenance >= 3600.0:
                    try:
                        maintenance()
                    except Exception as error:  # noqa: BLE001 - daemon survives
                        append_event("wake.daemon.error",
                                     {"error": f"maintenance: {error}"},
                                     "wake daemon maintenance failed")
                    last_maintenance = time.time()
                paused, reason = wake_state.is_paused()
                if paused:
                    if last_paused is not True:
                        append_event("wake.daemon.paused", {"reason": reason},
                                     "wake daemon idle while queue is paused")
                    last_paused = True
                else:
                    if last_paused is True:
                        append_event("wake.daemon.resumed", {},
                                     "wake daemon resumed after pause")
                    last_paused = False
                    try:
                        run_once(dry_run=args.dry_run)
                    except Exception as error:  # noqa: BLE001 - daemon stays alive
                        append_event("wake.daemon.error", {"error": str(error)},
                                     "wake daemon iteration failed")
                time.sleep(max(0.5, args.interval))
        finally:
            try:
                if daemon_alive() == os.getpid():
                    DAEMON_PID_PATH.unlink(missing_ok=True)
            except OSError:
                pass
            append_event("wake.daemon.stopped", {"pid": os.getpid()})
    return 0


if __name__ == "__main__":
    sys.exit(main())
