"""Launcher build action owned by the root dev-loop.

An agent never invokes the launcher compiler directly. It files an approved
coordination build request, then asks the root dev-loop to run this action.
The action is serialized by the daemon's existing build-idle guard and records
its evidence under .dev/launcher-builds/.
"""

from __future__ import annotations

import hashlib
import json
import os
import shutil
import subprocess
import time
from datetime import datetime, timezone
from pathlib import Path


def _utc_now() -> str:
    return datetime.now(timezone.utc).isoformat(timespec="milliseconds").replace("+00:00", "Z")


def _sha256(path: Path) -> str:
    digest = hashlib.sha256()
    with path.open("rb") as handle:
        for chunk in iter(lambda: handle.read(1024 * 1024), b""):
            digest.update(chunk)
    return digest.hexdigest()


def _approved_request(
    build_request_id: str,
    allowed_statuses: tuple[str, ...] = ("approved", "queued"),
) -> tuple[bool, str, dict]:
    if not build_request_id:
        return False, "launcher-build rejected: --build-request is required", {}
    try:
        from devscripts.agent_coord import CoordStore
        store = CoordStore(publish_docs=False)
        try:
            row = store.conn.execute(
                "SELECT * FROM build_requests WHERE request_id=?", (build_request_id,)
            ).fetchone()
            request = dict(row) if row else {}
        finally:
            store.close()
    except Exception as error:
        return False, f"launcher-build rejected: cannot read build request: {error}", {}
    if not request:
        return False, "launcher-build rejected: unknown build request", {}
    if str(request.get("status") or "") not in allowed_statuses:
        return False, (
            "launcher-build rejected: request status is "
            f"{request.get('status') or 'missing'}"
        ), request
    return True, "approved", request


def run_launcher_build(
    root: Path,
    build_request_id: str,
    requested_by: str,
    *,
    timeout_seconds: float = 300.0,
    log=print,
    allowed_statuses: tuple[str, ...] = ("approved", "queued"),
) -> dict:
    root = Path(root).resolve()
    ok, message, request = _approved_request(build_request_id, allowed_statuses)
    if not ok:
        return {"success": False, "error": message, "build_request": build_request_id}
    if not requested_by.strip():
        return {"success": False, "error": "launcher-build rejected: requester identity is missing",
                "build_request": build_request_id}

    started_utc = _utc_now()
    folder_name = started_utc.replace(":", "-")
    evidence_dir = root / ".dev" / "launcher-builds" / folder_name
    evidence_dir.mkdir(parents=True, exist_ok=True)
    build_script = root / "launcher" / "build.bat"
    if not build_script.is_file():
        result = {"success": False, "error": f"launcher build script missing: {build_script}",
                  "build_request": build_request_id, "evidence_dir": str(evidence_dir)}
        (evidence_dir / "result.json").write_text(json.dumps(result, indent=2), encoding="utf-8")
        return result

    started = time.monotonic()
    output = ""
    return_code = -1
    error = ""
    try:
        completed = subprocess.run(
            ["cmd", "/c", str(build_script)],
            cwd=str(root),
            env=os.environ.copy(),
            stdout=subprocess.PIPE,
            stderr=subprocess.STDOUT,
            text=True,
            timeout=timeout_seconds,
            creationflags=getattr(subprocess, "CREATE_NO_WINDOW", 0),
        )
        output = completed.stdout or ""
        return_code = completed.returncode
    except subprocess.TimeoutExpired as exc:
        output = (exc.stdout or "") if isinstance(exc.stdout, str) else ""
        error = f"launcher build timed out after {timeout_seconds:.0f}s"
    except OSError as exc:
        error = f"could not start launcher build: {exc}"
    duration = round(time.monotonic() - started, 3)
    (evidence_dir / "build.log").write_text(output, encoding="utf-8")
    log(output.rstrip())

    executable = root / "MimitaLauncher.exe"
    success = return_code == 0 and not error and executable.is_file() and executable.stat().st_size > 0
    result = {
        "success": success,
        "build_request": build_request_id,
        "requested_by": requested_by,
        "request_status_at_start": request.get("status"),
        "started_utc": started_utc,
        "finished_utc": _utc_now(),
        "duration_seconds": duration,
        "return_code": return_code,
        "error": error or ("" if success else "launcher build failed or produced no executable"),
        "evidence_dir": str(evidence_dir),
        "log_path": str(evidence_dir / "build.log"),
    }
    if success:
        artifact = evidence_dir / "MimitaLauncher.exe"
        shutil.copyfile(executable, artifact)
        identity = {
            "artifact_id": folder_name,
            "executable": str(artifact),
            "source_executable": str(executable),
            "sha256": _sha256(artifact),
            "size_bytes": artifact.stat().st_size,
            "build_request": build_request_id,
            "built_utc": result["finished_utc"],
        }
        (evidence_dir / "build-identity.json").write_text(
            json.dumps(identity, indent=2), encoding="utf-8")
        result["artifact"] = str(artifact)
        result["sha256"] = identity["sha256"]
        result["size_bytes"] = identity["size_bytes"]
    (evidence_dir / "result.json").write_text(json.dumps(result, indent=2), encoding="utf-8")
    return result
