"""Test-only mock game used to exercise the Windows launcher updater IPC.

This is NOT MiMITA gameplay proof. It lets the launcher's channel selection,
signed manifest verification, staging, handshake, J/K commands, rollback, and
offline startup be tested independently of the full game build.
"""

from __future__ import annotations

import json
import os
import sys
import time
from pathlib import Path


def write_json(path: str, value: dict) -> None:
    target = Path(path)
    tmp = target.with_suffix(target.suffix + ".tmp")
    tmp.write_text(json.dumps(value), encoding="utf-8")
    os.replace(tmp, target)


def main() -> int:
    env = os.environ
    ready = env.get("MIMITA_STARTUP_READY", "")
    token = env.get("MIMITA_HANDSHAKE_TOKEN", "")
    state_path = env.get("MIMITA_UPDATE_STATE", "")
    command_path = env.get("MIMITA_UPDATE_COMMAND", "")
    build_info_path = env.get("MIMITA_BUILD_INFO", "")
    log_path = env.get("MIMITA_MOCK_LOG", "")
    build_id = ""
    try:
        build_id = json.loads(Path(build_info_path).read_text(encoding="utf-8")).get("build_id", "")
    except Exception:
        pass
    if log_path:
        with open(log_path, "a", encoding="utf-8") as log:
            log.write(json.dumps({"event": "mock.start", "build_id": build_id, "cwd": os.getcwd()}) + "\n")
    if build_id and build_id == env.get("MIMITA_MOCK_FAIL_BUILD", ""):
        if log_path:
            with open(log_path, "a", encoding="utf-8") as log:
                log.write(json.dumps({"event": "mock.fail_startup", "build_id": build_id}) + "\n")
        return 7
    if ready and token:
        write_json(ready, {"token": token, "build_id": build_id})
    if log_path:
        with open(log_path, "a", encoding="utf-8") as log:
            log.write(json.dumps({"event": "mock.ready", "build_id": build_id}) + "\n")
    exit_build = env.get("MIMITA_MOCK_EXIT_BUILD", "")
    dismiss_build = env.get("MIMITA_MOCK_DISMISS_BUILD", "")
    accepted = False
    dismissed = False
    deadline = time.time() + float(env.get("MIMITA_MOCK_TIMEOUT", "30"))
    while time.time() < deadline:
        if exit_build and build_id == exit_build:
            return 0
        if state_path and Path(state_path).is_file():
            try:
                state = json.loads(Path(state_path).read_text(encoding="utf-8"))
            except Exception:
                state = {}
            kind = state.get("state", "")
            available = state.get("build_id", "")
            if kind == "available" and available and command_path:
                if available == dismiss_build and not dismissed:
                    write_json(command_path, {"action": "dismiss", "build_id": available})
                    dismissed = True
                    if log_path:
                        with open(log_path, "a", encoding="utf-8") as log:
                            log.write(json.dumps({"event": "mock.dismiss", "build_id": available}) + "\n")
                    if env.get("MIMITA_MOCK_EXIT_AFTER_DISMISS", "") == "1":
                        time.sleep(1.2)
                        return 0
                elif not accepted:
                    write_json(command_path, {"action": "accept", "build_id": available})
                    accepted = True
            elif kind == "staged" and command_path:
                write_json(command_path, {"action": "exit", "build_id": state.get("build_id", "")})
                time.sleep(0.2)
                return 0
        time.sleep(0.05)
    return 0


if __name__ == "__main__":
    sys.exit(main())
