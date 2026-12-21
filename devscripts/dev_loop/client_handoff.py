"""Verified client handoff across a controlled dev-loop daemon restart."""

import json
import os
import uuid
from pathlib import Path

HANDOFF_PATH = Path(__file__).resolve().parents[2] / ".dev" / "client-handoff.json"


def write_handoff(data: dict, path: Path = HANDOFF_PATH) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    temporary = path.with_name(f".{path.name}.{uuid.uuid4().hex}.tmp")
    try:
        temporary.write_text(json.dumps(data), encoding="utf-8")
        os.replace(temporary, path)
    finally:
        temporary.unlink(missing_ok=True)


def identity_matches(record: dict, identity: dict) -> bool:
    expected_exe = str(record.get("executable") or "")
    actual_exe = str(identity.get("executable") or "")
    started = str(record.get("process_started_utc") or "")
    return bool(expected_exe and actual_exe and started
                and os.path.normcase(os.path.abspath(expected_exe))
                == os.path.normcase(os.path.abspath(actual_exe))
                and started == identity.get("process_started_utc"))


class AdoptedClient:
    """Process handle for a verified client that outlived its parent."""

    def __init__(self, pid: int):
        import psutil
        self._process = psutil.Process(pid)
        self.pid = pid
        self.returncode = None

    def poll(self):
        import psutil
        try:
            if self._process.is_running() and self._process.status() != psutil.STATUS_ZOMBIE:
                return None
        except psutil.NoSuchProcess:
            pass
        self.returncode = 0
        return self.returncode

    def terminate(self):
        self._process.terminate()

    def kill(self):
        self._process.kill()

    def wait(self, timeout=None):
        import psutil
        try:
            self.returncode = self._process.wait(timeout=timeout)
        except psutil.NoSuchProcess:
            self.returncode = 0
        except psutil.TimeoutExpired as error:
            import subprocess
            raise subprocess.TimeoutExpired("adopted-client", timeout) from error
        return self.returncode
