"""Automatic post-build normal delivery verification.

Rule: R-DEVLOOP-BUILD-VERIFY-01.
A non-no-op whole-game publication is not delivered until either the live
mode-60 pair hot-swaps the same client PID to the new generation and continues
gameplay, or (when no live mode-60 pair exists) the normal dashboard
``build-or-launch`` path launches it without a physics backend env override.
"""

# R-DEVLOOP-HOTSWAP-CLIENT-LIFECYCLE-01
from __future__ import annotations

import datetime
import json
import os
import subprocess
import sys
import time
from pathlib import Path

from . import hotswap
from .process import hidden_subprocess_kwargs

_REPORT_DIR = Path(".dev") / "post-build-verification"
_GAMEPLAY_PREFIXES = (
    "arena.", "vehicle.", "player.", "npc.", "weapon.", "world.",
    "network.client.snapshot.", "network.world.", "game.audio.",
)
_LIFECYCLE_EVENTS = {
    "game.generation.swap_begin", "game.generation.candidate_loaded",
    "game.generation.old_shutdown", "game.generation.new_init",
    "game.generation.swap_end", "game.generation.activated",
    "game.generation.first_tick", "game.generation.first_snapshot",
    "game.generation.rollback", "network.hotswap.suspend",
    "network.hotswap.resume", "network.hotswap.queue_drained",
}


def utc_now() -> str:
    return datetime.datetime.now(datetime.timezone.utc).isoformat(
        timespec="milliseconds").replace("+00:00", "Z")


def _read_json(path: Path) -> dict:
    try:
        value = json.loads(path.read_text(encoding="utf-8"))
    except (OSError, ValueError, json.JSONDecodeError):
        return {}
    return value if isinstance(value, dict) else {}


def _write_json(path: Path, value: dict) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    temporary = path.with_name(f".{path.name}.{os.getpid()}.tmp")
    temporary.write_text(json.dumps(value, indent=2, sort_keys=True) + "\n",
                         encoding="utf-8")
    os.replace(temporary, path)


def _pid_alive(pid: int) -> bool:
    if int(pid or 0) <= 0:
        return False
    if os.name == "nt":
        import ctypes
        from ctypes import wintypes
        kernel32 = ctypes.WinDLL("kernel32", use_last_error=True)
        kernel32.OpenProcess.argtypes = [wintypes.DWORD, wintypes.BOOL, wintypes.DWORD]
        kernel32.OpenProcess.restype = wintypes.HANDLE
        kernel32.GetExitCodeProcess.argtypes = [wintypes.HANDLE,
                                                ctypes.POINTER(wintypes.DWORD)]
        kernel32.GetExitCodeProcess.restype = wintypes.BOOL
        kernel32.CloseHandle.argtypes = [wintypes.HANDLE]
        kernel32.CloseHandle.restype = wintypes.BOOL
        handle = kernel32.OpenProcess(0x1000, False, int(pid))
        if not handle:
            return False
        try:
            code = wintypes.DWORD()
            return bool(kernel32.GetExitCodeProcess(handle, ctypes.byref(code))
                        and code.value == 259)
        finally:
            kernel32.CloseHandle(handle)
    try:
        os.kill(int(pid), 0)
    except ProcessLookupError:
        return False
    except PermissionError:
        return True
    except OSError:
        return False
    return True


def journal_rows(journal_path: str, *, max_bytes: int = 8 * 1024 * 1024,
                 max_files: int = 4) -> list[dict]:
    if not journal_path:
        return []
    directory = Path(journal_path).parent
    try:
        files = sorted(directory.glob("events*.jsonl"),
                       key=lambda path: path.stat().st_mtime, reverse=True)
    except OSError:
        return []
    chunks: list[list[dict]] = []
    for path in files[:max_files]:
        try:
            size = path.stat().st_size
            start = max(0, size - max_bytes)
            with path.open("rb") as handle:
                handle.seek(start)
                data = handle.read()
        except OSError:
            continue
        if start > 0:
            newline = data.find(b"\n")
            if newline >= 0:
                data = data[newline + 1:]
        rows: list[dict] = []
        for raw in data.splitlines():
            try:
                row = json.loads(raw.decode("utf-8", errors="replace"))
            except json.JSONDecodeError:
                continue
            if isinstance(row, dict):
                rows.append(row)
        chunks.append(rows)
    chunks.reverse()
    result: list[dict] = []
    for chunk in chunks:
        result.extend(chunk)
    return result


def is_gameplay_event(name: str) -> bool:
    event = str(name or "")
    if not event or event in _LIFECYCLE_EVENTS:
        return False
    if event.startswith("game.generation."):
        return False
    return event.startswith(_GAMEPLAY_PREFIXES)


def _fields(row: dict | None) -> dict:
    fields = (row or {}).get("fields")
    return fields if isinstance(fields, dict) else {}


def _event_generation(row: dict) -> int:
    try:
        return int(_fields(row).get("generation") or 0)
    except (TypeError, ValueError):
        return 0


def _summary_row(row: dict | None) -> dict:
    if not isinstance(row, dict):
        return {}
    fields = _fields(row)
    keep = {key: fields.get(key) for key in
            ("generation", "old_generation", "dll", "snapshot_tick",
             "entity_count")}
    return {
        "event": str(row.get("event") or ""),
        "wall_time": str(row.get("wall_time") or ""),
        "pid": row.get("pid"),
        **{key: value for key, value in keep.items() if value is not None},
    }


def evaluate_hot_reload(client_rows: list[dict], server_rows: list[dict], *,
                        generation: int, initial_client_pids: list[int],
                        current_client_pids: list[int],
                        client_alive: bool = True,
                        server_alive: bool = True,
                        server_generation: int | None = None) -> dict:
    """Evaluate one hot-reload attempt's evidence (pure, order-preserving)."""
    failures: list[str] = []
    generation = int(generation or 0)
    initial_pids = sorted(int(pid) for pid in initial_client_pids if int(pid or 0) > 0)
    current_pids = sorted(int(pid) for pid in current_client_pids if int(pid or 0) > 0)
    same_pid = bool(initial_pids and initial_pids == current_pids)
    if not initial_pids:
        failures.append("no initial live client PID was recorded")
    elif not same_pid:
        failures.append(
            f"live client PID changed or disappeared during hot reload: "
            f"initial={initial_pids} current={current_pids}")
    if not client_alive:
        failures.append("client process is not alive after hot reload")

    activation_index = -1
    activation = None
    for index, row in enumerate(client_rows):
        if (row.get("event") == "game.generation.activated"
                and _event_generation(row) == generation):
            activation_index = index
            activation = row
    if activation is None:
        last_swap = next((row for row in reversed(client_rows)
                          if str(row.get("event") or "").startswith(
                              ("game.generation.", "network.hotswap."))), None)
        failures.append(
            f"client did not activate generation {generation}"
            + (f" (last swap event={last_swap.get('event')})"
               if isinstance(last_swap, dict) else ""))
        return {
            "passed": False,
            "failures": failures,
            "same_pid": same_pid,
            "client_pid": current_pids[0] if current_pids else 0,
            "initial_client_pids": initial_pids,
            "current_client_pids": current_pids,
            "activation_event": {},
            "first_tick": {},
            "first_snapshot": {},
            "gameplay_events": 0,
            "server_generation": int(server_generation or 0),
            "last_lifecycle_event": _summary_row(last_swap),
        }

    def first_after(event_name: str) -> tuple[int, dict | None]:
        for index in range(activation_index + 1, len(client_rows)):
            if client_rows[index].get("event") == event_name:
                return index, client_rows[index]
        return -1, None

    tick_index, first_tick = first_after("game.generation.first_tick")
    snapshot_index, first_snapshot = first_after("game.generation.first_snapshot")
    if first_tick is None:
        failures.append(
            f"client emitted no game.generation.first_tick after activating generation {generation}")
    if first_snapshot is None:
        failures.append(
            f"client emitted no game.generation.first_snapshot after activating generation {generation}")

    gameplay_rows = [
        row for row in client_rows[activation_index + 1:]
        if is_gameplay_event(str(row.get("event") or ""))
    ]
    if not gameplay_rows:
        failures.append(
            f"client emitted no gameplay/network events after activating generation {generation}")

    if server_generation is None:
        server_generation = 0
        for row in server_rows:
            if row.get("event") == "game.generation.activated":
                gen = _event_generation(row)
                if gen:
                    server_generation = gen
            elif row.get("event") == "game.hotness.summary":
                gen = _event_generation(row)
                if gen:
                    server_generation = gen
    server_generation = int(server_generation or 0)
    if not server_alive:
        failures.append("server process is not alive after hot reload")
    if server_generation != generation:
        failures.append(
            f"server generation {server_generation!r} != published generation {generation!r}")

    return {
        "passed": not failures,
        "failures": failures,
        "same_pid": same_pid,
        "client_pid": current_pids[0] if current_pids else 0,
        "initial_client_pids": initial_pids,
        "current_client_pids": current_pids,
        "activation_event": _summary_row(activation),
        "first_tick": _summary_row(first_tick),
        "first_snapshot": _summary_row(first_snapshot),
        "gameplay_events": len(gameplay_rows),
        "gameplay_event_names": sorted({str(row.get("event") or "")
                                        for row in gameplay_rows})[:12],
        "server_generation": server_generation,
        "last_lifecycle_event": _summary_row(
            next((row for row in reversed(client_rows)
                  if str(row.get("event") or "").startswith(
                      ("game.generation.", "network.hotswap."))), None)),
    }


def _state_client_pids(state: dict) -> list[int]:
    pids: list[int] = []
    raw = state.get("client_pids")
    if isinstance(raw, list):
        for value in raw:
            try:
                pid = int(value)
            except (TypeError, ValueError):
                continue
            if pid > 0:
                pids.append(pid)
    if not pids:
        for row in state.get("instances") or []:
            if not isinstance(row, dict) or row.get("role") != "client":
                continue
            if row.get("state") == "offline":
                continue
            try:
                pid = int(row.get("pid") or 0)
            except (TypeError, ValueError):
                pid = 0
            if pid > 0:
                pids.append(pid)
    return sorted(set(pids))


def _state_journal(state: dict, role: str) -> str:
    for row in state.get("instances") or []:
        if isinstance(row, dict) and row.get("role") == role:
            path = str(row.get("journal_path") or "")
            if path:
                return path
    key = "client_journal_path" if role == "client" else "server_journal_path"
    return str(state.get(key) or "")


def _client_journals(state: dict, pids: list[int]) -> dict[int, str]:
    """Resolve journals by instance PID. Never share evidence between clients."""
    journals: dict[int, str] = {}
    for row in state.get("instances") or []:
        if not isinstance(row, dict) or row.get("role") != "client":
            continue
        try:
            pid = int(row.get("pid") or 0)
        except (TypeError, ValueError):
            continue
        if pid in pids and row.get("journal_path"):
            journals[pid] = str(row["journal_path"])
    if len(pids) == 1 and pids[0] not in journals:
        path = _state_journal(state, "client")
        if path:
            journals[pids[0]] = path
    return journals


def _explicit_client_stop(root: Path, state: dict, pid: int, started: str) -> bool:
    """Accept only a stop explicitly requested for this run during verification."""
    intent = _read_json(root / ".dev" / "termination-intents" / f"{pid}.json")
    try:
        requested = datetime.datetime.fromisoformat(
            str(intent.get("requested_utc") or "").replace("Z", "+00:00"))
        begin = datetime.datetime.fromisoformat(started.replace("Z", "+00:00"))
        return (int(intent.get("pid") or 0) == pid
                and intent.get("role") == "client"
                and intent.get("reason") == "stop_client_instance"
                and intent.get("requested_by") == "dev-loop-daemon"
                and bool(state.get("run_id"))
                and intent.get("run_id") == state.get("run_id")
                and bool(state.get("daemon_pid"))
                and int(intent.get("daemon_pid") or 0) == int(state["daemon_pid"])
                and requested >= begin)
    except (TypeError, ValueError):
        return False


def _published_identity(root: Path, generation: int) -> dict:
    current = _read_json(root / "build" / "game" / "current.json")
    try:
        current_generation = int(current.get("generation") or 0)
    except (TypeError, ValueError):
        current_generation = 0
    if current_generation == int(generation):
        return current
    metadata = _read_json(root / "build" / "game" /
                          f"generation-{int(generation)}" / "generation.json")
    if metadata:
        metadata.setdefault("generation", int(generation))
    return metadata


def _report_path(root: Path, attempt_id: str) -> Path:
    safe = "".join(ch if ch.isalnum() or ch in "._-" else "_"
                   for ch in str(attempt_id or "attempt"))[:96]
    return root / _REPORT_DIR / f"{safe}.json"


def _emit(emit, event: str, fields: dict, reason: str) -> None:
    if callable(emit):
        try:
            emit(event, fields, reason)
        except Exception:
            pass


def _emit_result(root: Path, result: dict, emit) -> None:
    event = ("dev-loop.post-build-verification.passed"
             if result.get("passed")
             else "dev-loop.post-build-verification.failed")
    fields = {
        "generation": result.get("generation"),
        "attempt_id": result.get("attempt_id"),
        "client_pid": result.get("client_pid"),
        "same_pid": result.get("same_pid"),
        "activation_event": result.get("activation_event"),
        "gameplay_events": result.get("gameplay_events"),
        "server_generation": result.get("server_generation"),
        "report_path": result.get("report_path"),
        "delivery_mode": result.get("delivery_mode"),
        "failures": result.get("failures") or [],
    }
    _emit(emit, event, fields,
          f"post-build delivery verification {result.get('delivery_mode')} "
          f"{'passed' if result.get('passed') else 'failed'} for generation "
          f"{result.get('generation')}")
    if not result.get("passed"):
        hot_failure = result.get("hotswap_failed")
        if isinstance(hot_failure, dict) and hot_failure:
            _emit(emit, "dev-loop.hotswap.failed", {
                "failed_generation": hot_failure.get("failed_generation"),
                "failed_dll": hot_failure.get("failed_dll"),
                "last_known_good_generation": hot_failure.get(
                    "last_known_good_generation"),
                "last_known_good_dll": hot_failure.get("last_known_good_dll"),
                "reason": hot_failure.get("reason"),
                "path": hot_failure.get("path"),
                "report_path": result.get("report_path"),
            }, "failed hot swap preserved last-known-good generation")


def _record_failure_swap(root: Path, generation: int, failures: list[str],
                         result: dict) -> dict:
    active = hotswap.read_hotswap_active(root)
    old_generation = 0
    old_dll = ""
    try:
        old_generation = int(active.get("old_generation") or 0)
    except (TypeError, ValueError):
        old_generation = 0
    old_dll = str(active.get("old_dll") or "")
    current = _published_identity(root, generation)
    failed_dll = str(current.get("dll") or current.get("path") or "")
    reason = "; ".join(failures)[:400] or "hot_swap_failed"
    try:
        marker = hotswap.write_hotswap_failed(
            root, failed_generation=generation, failed_dll=failed_dll,
            last_known_good_generation=old_generation,
            last_known_good_dll=old_dll, reason=reason,
            source="post-build-verification",
            attempt_id=str(result.get("attempt_id") or ""))
        marker["path"] = str(root / ".dev" / "hotswap-failed.json")
        return marker
    except OSError:
        return {}


def verify_hot_reload(root: Path, state: dict, *, generation: int,
                      attempt_id: str, emit=None, timeout: float = 30.0,
                      poll_interval: float = 0.5, alive_fn=None,
                      sleep_fn=time.sleep) -> dict:
    root = Path(root)
    generation = int(generation or 0)
    alive_fn = alive_fn or _pid_alive
    initial_pids = _state_client_pids(state)
    client_journal = _state_journal(state, "client")
    client_journals = _client_journals(state, initial_pids)
    server_journal = _state_journal(state, "server")
    server_pid = int(state.get("server_pid") or 0)
    published = _published_identity(root, generation)
    started_utc = utc_now()
    started = time.monotonic()
    report_path = _report_path(root, attempt_id)
    _emit(emit, "dev-loop.post-build-verification.started", {
        "generation": generation, "attempt_id": attempt_id,
        "delivery_mode": "hot_reload",
        "initial_client_pids": initial_pids,
        "client_journal": client_journal,
        "server_journal": server_journal,
        "report_path": str(report_path),
    }, "post-build hot-reload verification started")

    final_eval: dict = {}
    while True:
        server_rows = journal_rows(server_journal)
        current_pids = [pid for pid in initial_pids if alive_fn(pid)]
        stopped_pids = [pid for pid in initial_pids if pid not in current_pids
                        and _explicit_client_stop(root, state, pid, started_utc)]
        unexpected_exits = sorted(set(initial_pids) - set(current_pids) - set(stopped_pids))
        client_alive = bool(current_pids) and not unexpected_exits
        server_alive = not server_pid or alive_fn(server_pid)
        per_client = {}
        for pid in current_pids:
            rows = journal_rows(client_journals.get(pid, ""))
            # Shared or misassigned journals cannot prove another PID's swap.
            # Legacy single-client fixtures may omit the PID entirely.
            rows = [row for row in rows if str(row.get("pid")) == str(pid)
                    or (len(initial_pids) == 1 and row.get("pid") is None)]
            per_client[pid] = evaluate_hot_reload(
                rows, server_rows, generation=generation,
                initial_client_pids=[pid], current_client_pids=[pid],
                client_alive=True, server_alive=server_alive)
        final_eval = dict(next(iter(per_client.values()), {}))
        failures = [f"client pid={pid}: {failure}"
                    for pid, evaluation in per_client.items()
                    for failure in evaluation.get("failures", [])]
        if not initial_pids:
            failures.append("no initial live client PID was recorded")
        if not current_pids:
            failures.append("client process is not alive after hot reload")
        if unexpected_exits:
            failures.append(f"unexpected client PID exit during hot reload: {unexpected_exits}")
        if not server_alive:
            failures.append("server process is not alive after hot reload")
        final_eval.update({
            "passed": not failures, "failures": failures,
            "same_pid": bool(initial_pids and current_pids and not unexpected_exits),
            "client_pid": current_pids[0] if current_pids else 0,
            "initial_client_pids": initial_pids, "current_client_pids": current_pids,
            "explicitly_stopped_client_pids": stopped_pids,
            "unexpected_exit_client_pids": unexpected_exits,
            "client_verification": per_client,
            "client_journals": client_journals,
        })
        if final_eval.get("passed"):
            break
        if not client_alive or not server_alive:
            break
        if not initial_pids:
            break
        if time.monotonic() - started >= max(0.1, float(timeout)):
            break
        sleep_fn(max(0.05, float(poll_interval)))

    failures = list(final_eval.get("failures") or [])
    result = {
        "schema_version": 1,
        "mode": "hot_reload",
        "delivery_mode": "hot_reload",
        "generation": generation,
        "attempt_id": str(attempt_id or ""),
        "started_utc": started_utc,
        "completed_utc": utc_now(),
        "duration_seconds": round(time.monotonic() - started, 3),
        "passed": not failures,
        "failures": failures,
        **{key: value for key, value in final_eval.items()
           if key not in {"passed", "failures"}},
        "client_journal": client_journal,
        "server_journal": server_journal,
        "server_pid": server_pid,
        "published_generation": generation,
        "published_dll": str(published.get("dll") or published.get("path") or ""),
        "report_path": str(report_path),
    }
    if failures:
        hotswap_failure = _record_failure_swap(root, generation, failures, result)
        if hotswap_failure:
            result["hotswap_failed"] = hotswap_failure
            result["restore_requested"] = True
    else:
        try:
            good = hotswap.record_good_generation(
                root, generation=generation,
                dll=str(published.get("dll") or published.get("path") or ""),
                code_hash=str(published.get("code_hash") or ""),
                revision=str(published.get("revision") or ""),
                source="post-build-hot-reload",
                run_id=str(state.get("run_id") or ""),
                client_pid=int(result.get("client_pid") or 0),
                server_generation=int(result.get("server_generation") or 0))
            result["last_known_good"] = good
        except (OSError, ValueError) as error:
            failures.append(f"could not record last-known-good generation: {error}")
            result["passed"] = False
            result["failures"] = failures
            hotswap_failure = _record_failure_swap(
                root, generation, failures, result)
            if hotswap_failure:
                result["hotswap_failed"] = hotswap_failure
    try:
        _write_json(report_path, result)
    except OSError as error:
        result["report_write_error"] = str(error)
    _emit_result(root, result, emit)
    return result


def evaluate_normal_launch_summary(summary: dict, *, generation: int,
                                   published: dict | None = None) -> list[str]:
    failures: list[str] = []
    if not isinstance(summary, dict) or not summary:
        return ["normal launch verification produced no summary"]
    if not summary.get("passed"):
        failures.append("normal launch verification did not pass: " +
                        "; ".join(str(item) for item in
                                  (summary.get("failures") or [])))
    if str(summary.get("result") or "") != "succeeded":
        failures.append(f"launch report result is {summary.get('result')!r}")
    if not summary.get("client_alive"):
        failures.append("normal launch client is not alive")
    if not summary.get("server_alive"):
        failures.append("normal launch server is not alive")
    if not summary.get("window_visible"):
        failures.append("normal launch client has no visible window")
    if int(summary.get("snapshots") or 0) < 1:
        failures.append("normal launch produced no fresh snapshot evidence")
    physics = summary.get("physics") if isinstance(summary.get("physics"), dict) else {}
    if physics.get("required"):
        if int(physics.get("published_generation") or 0) != int(generation):
            failures.append(
                f"normal launch published generation {physics.get('published_generation')!r} "
                f"!= built generation {generation}")
        if int(physics.get("client_loaded_generation") or 0) != int(generation):
            failures.append(
                f"normal launch client loaded generation "
                f"{physics.get('client_loaded_generation')!r} != {generation}")
        if int(physics.get("server_generation") or 0) != int(generation):
            failures.append(
                f"normal launch server generation "
                f"{physics.get('server_generation')!r} != {generation}")
        if physics.get("client_selection_source") != "default":
            failures.append(
                "normal launch client backend selection source is "
                f"{physics.get('client_selection_source')!r}, expected 'default'")
        if physics.get("server_selection_source") != "default":
            failures.append(
                "normal launch server backend selection source is "
                f"{physics.get('server_selection_source')!r}, expected 'default'")
        if not physics.get("gameplay_probe_ok"):
            failures.append("normal launch gameplay probe did not pass")
    if published:
        try:
            published_generation = int(published.get("generation") or 0)
        except (TypeError, ValueError):
            published_generation = 0
        if published_generation and published_generation != int(generation):
            failures.append(
                f"published current generation {published_generation} != built generation "
                f"{generation}")
    return failures


def verify_normal_launch(root: Path, *, generation: int, attempt_id: str,
                         emit=None, timeout: float = 180.0,
                         runner=subprocess.run) -> dict:
    root = Path(root)
    generation = int(generation or 0)
    started_utc = utc_now()
    started = time.monotonic()
    report_path = _report_path(root, attempt_id)
    env = os.environ.copy()
    removed_override = bool(env.pop("MIMITA_RL_PHYSICS_BACKEND", None))
    state = _read_json(root / ".dev" / "state.json")
    live_clients = [row for row in (state.get("instances") or [])
                    if isinstance(row, dict) and row.get("role") == "client"
                    and row.get("state") == "online"]
    command = [sys.executable,
               str(root / "devscripts" / "check-dashboard-launch.py"),
               "--json", "--timeout", str(max(1.0, float(timeout)))]
    if live_clients:
        command.append("--force")
    _emit(emit, "dev-loop.post-build-verification.started", {
        "generation": generation, "attempt_id": attempt_id,
        "delivery_mode": "normal_launch",
        "backend_override_removed": removed_override,
        "command": command,
        "report_path": str(report_path),
    }, "post-build normal launch verification started")
    summary: dict = {}
    returncode = None
    stderr = ""
    stdout = ""
    error = ""
    try:
        completed = runner(
            command, cwd=root, env=env, capture_output=True, text=True,
            timeout=max(10.0, float(timeout) + 45.0), check=False,
            **hidden_subprocess_kwargs())
        returncode = int(completed.returncode)
        stdout = str(completed.stdout or "")
        stderr = str(completed.stderr or "")
        try:
            parsed = json.loads(stdout)
            if isinstance(parsed, dict):
                summary = parsed
        except (ValueError, json.JSONDecodeError):
            summary = {}
    except (OSError, subprocess.SubprocessError) as error_obj:
        error = f"{type(error_obj).__name__}: {error_obj}"

    published = _read_json(root / "build" / "game" / "current.json")
    failures: list[str] = []
    if error:
        failures.append(f"normal launch verifier failed to run: {error}")
    if returncode not in (0, None):
        failures.append(f"normal launch verifier exited with code {returncode}")
    failures.extend(evaluate_normal_launch_summary(
        summary, generation=generation, published=published))
    if removed_override:
        if returncode == 0 and summary.get("passed"):
            pass
        else:
            failures.append("MIMITA_RL_PHYSICS_BACKEND override was present and removed")
    physics = summary.get("physics") if isinstance(summary.get("physics"), dict) else {}
    server_generation = int(physics.get("server_generation") or 0)
    activation_event = {
        "event": "dev-loop.launch.stage:complete",
        "launch_id": summary.get("launch_id") or "",
        "report_path": summary.get("report_path") or "",
    }
    result = {
        "schema_version": 1,
        "mode": "normal_launch",
        "delivery_mode": "normal_launch",
        "generation": generation,
        "attempt_id": str(attempt_id or ""),
        "started_utc": started_utc,
        "completed_utc": utc_now(),
        "duration_seconds": round(time.monotonic() - started, 3),
        "passed": not failures,
        "failures": failures,
        "client_pid": int(summary.get("client_pid") or 0),
        "same_pid": False,
        "activation_event": activation_event,
        "gameplay_events": int(summary.get("snapshots") or 0),
        "server_generation": server_generation,
        "launch_id": summary.get("launch_id") or "",
        "launch_report_path": summary.get("report_path") or "",
        "client_journal": summary.get("client_journal") or "",
        "window_visible": bool(summary.get("window_visible")),
        "backend_override_removed": removed_override,
        "command": command,
        "returncode": returncode,
        "stdout": stdout[-8000:],
        "stderr": stderr[-4000:],
        "verifier_error": error,
        "summary": summary,
        "report_path": str(report_path),
    }
    if not failures:
        try:
            good = hotswap.record_good_generation(
                root, generation=generation,
                dll=str(published.get("dll") or ""),
                code_hash=str(published.get("code_hash") or ""),
                revision=str(published.get("revision") or ""),
                source="post-build-normal-launch",
                run_id=str(summary.get("launch_id") or ""),
                client_pid=int(summary.get("client_pid") or 0),
                server_generation=server_generation)
            result["last_known_good"] = good
        except (OSError, ValueError) as error_obj:
            failures.append(f"could not record last-known-good generation: {error_obj}")
            result["passed"] = False
            result["failures"] = failures
    try:
        _write_json(report_path, result)
    except OSError as error_obj:
        result["report_write_error"] = str(error_obj)
    _emit_result(root, result, emit)
    return result


def has_live_mode60_pair(state: dict) -> bool:
    if not isinstance(state, dict):
        return False
    if str(state.get("launch_mode") or "") != "60":
        return False
    if not state.get("server_alive"):
        return False
    return bool(_state_client_pids(state))


def verify_build_delivery(root: Path, *, generation: int, attempt_id: str,
                          state: dict, emit=None, hot_reload_timeout: float = 30.0,
                          launch_timeout: float = 180.0,
                          alive_fn=None, sleep_fn=time.sleep,
                          runner=subprocess.run) -> dict:
    if has_live_mode60_pair(state):
        return verify_hot_reload(
            root, state, generation=generation, attempt_id=attempt_id,
            emit=emit, timeout=hot_reload_timeout, alive_fn=alive_fn,
            sleep_fn=sleep_fn)
    return verify_normal_launch(
        root, generation=generation, attempt_id=attempt_id, emit=emit,
        timeout=launch_timeout, runner=runner)
