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
    now = utc_now()
    request = {
        "id": _request_id(),
        "agent": args.agent,
        "issue": args.issue,
        "adapter": args.adapter,
        "surface": getattr(args, "surface", "headless"),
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


def launch(request: dict, *, dry_run: bool = False) -> dict:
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
    with log_path.open("ab") as log:
        process = subprocess.Popen(
            command, cwd=ROOT, env=env, stdout=log, stderr=subprocess.STDOUT,
            shell=(str(request.get("adapter") or "") == "generic"),
            creationflags=getattr(subprocess, "CREATE_NO_WINDOW", 0))
    request["status"] = "launched"
    request["child_pid"] = process.pid
    request["launched_utc"] = utc_now()
    request["updated_utc"] = utc_now()
    write_json(Path(request["_path"]), request)
    append_event("wake.launched", {"wake": request["id"],
                                   "agent": request.get("agent"),
                                   "adapter": request.get("adapter"),
                                   "pid": process.pid,
                                   "log": str(log_path)},
                 "wake adapter started")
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
    results = [] if dry_run else reconcile_sessions()
    for request in load_requests():
        if request.get("status") == "launched":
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
        try:
            results.append(launch(request, dry_run=dry_run))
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
    for request in load_requests():
        key = str(request.get("status") or "unknown")
        counts[key] = counts.get(key, 0) + 1
    return {
        "paused": paused,
        "reason": reason,
        "env_disabled": wake_state.env_paused(),
        "state_file": str(wake_state.state_path()),
        "requests": counts,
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
    add.add_argument("--surface", default="headless",
                     choices=("headless", "tab"),
                     help="opencode delivery: headless run (default) or a visible GUI tab with the prompt prefilled")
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
    daemon.add_argument("--interval", type=float, default=2.0)
    daemon.add_argument("--dry-run", action="store_true")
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
        print(json.dumps(record, indent=2, sort_keys=True))
        return 0
    if args.command == "status":
        print(json.dumps(status(), indent=2, sort_keys=True))
        return 0
    if args.command == "run":
        results = run_once(dry_run=args.dry_run)
        print(json.dumps(results, indent=2, sort_keys=True))
        return 0
    if args.command == "daemon":
        append_event("wake.daemon.started", {"interval": args.interval})
        last_paused = None
        while True:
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
    return 0


if __name__ == "__main__":
    sys.exit(main())
