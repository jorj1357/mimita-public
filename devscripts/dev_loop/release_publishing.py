"""Release Publishing state/launch helpers for the Dev Loop dashboard.

The GUI only presents state. Actual publication goes through the existing
root dev-loop release-build action; mock mode uses the same release_builder
pipeline with a local test key, mock GitHub client and mock Discord sender.
"""

from __future__ import annotations

import json
import os
import subprocess
import sys
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
STATE_DIR = ROOT / ".dev" / "release-publishing"
STATUS_PATH = STATE_DIR / "status.json"
EVENTS_PATH = STATE_DIR / "events.jsonl"
STAGES = [
    ("verify_commit", "Verify authorized pushed commit"),
    ("build_game", "Build game EXE and DLL"),
    ("build_launcher", "Build launcher"),
    ("package", "Package assets and Luau scripts"),
    ("sign", "Sign manifest"),
    ("upload_verify", "Upload and verify"),
    ("publish", "Publish release"),
    ("notify_discord", "Notify Discord"),
]


def utc_now() -> str:
    return time.strftime("%Y-%m-%dT%H:%M:%S.", time.gmtime()) + f"{int((time.time() % 1) * 1000):03d}Z"


def read_status(root: Path = ROOT) -> dict:
    path = Path(root) / ".dev" / "release-publishing" / "status.json"
    try:
        return json.loads(path.read_text(encoding="utf-8"))
    except Exception:
        return {}


def read_events(root: Path = ROOT, limit: int = 80) -> list[dict]:
    path = Path(root) / ".dev" / "release-publishing" / "events.jsonl"
    if not path.is_file():
        return []
    out = []
    for line in path.read_text(encoding="utf-8", errors="ignore").splitlines()[-limit:]:
        try:
            out.append(json.loads(line))
        except ValueError:
            pass
    return out


def latest_pushed_commit(root: Path = ROOT) -> str:
    for args in (["git", "-C", str(root), "rev-parse", "origin/unstable"],
                 ["git", "-C", str(root), "rev-parse", "HEAD"]):
        try:
            value = subprocess.check_output(args, text=True, stderr=subprocess.DEVNULL, timeout=5).strip()
            if len(value) == 40:
                return value
        except Exception:
            continue
    return ""


def latest_commit_subject(root: Path = ROOT, commit: str = "") -> str:
    if not commit:
        return ""
    try:
        return subprocess.check_output(["git", "-C", str(root), "show", "-s", "--format=%s", commit],
                                       text=True, stderr=subprocess.DEVNULL, timeout=5).strip()[:80]
    except Exception:
        return ""


def start_publish(root: Path, commit: str, channel: str = "unstable", mock: bool = False,
                  fail_stage: str = "") -> dict:
    root = Path(root).resolve()
    state_dir = root / ".dev" / "release-publishing"
    state_dir.mkdir(parents=True, exist_ok=True)
    env = os.environ.copy()
    if fail_stage:
        env["MIMITA_RELEASE_MOCK_FAIL_STAGE"] = fail_stage
    worker = root / "devscripts" / "dev_loop" / "release_publishing_worker.py"
    args = [sys.executable, str(worker), "--root", str(root), "--commit", commit,
            "--channel", channel]
    if mock:
        args.append("--mock")
    flags = 0
    if os.name == "nt":
        flags = getattr(subprocess, "CREATE_NO_WINDOW", 0) | getattr(subprocess, "DETACHED_PROCESS", 0)
    proc = subprocess.Popen(args, cwd=str(root), env=env, stdout=subprocess.DEVNULL,
                            stderr=subprocess.DEVNULL, creationflags=flags)
    return {"pid": proc.pid, "mock": bool(mock), "commit": commit, "channel": channel}


def ensure_mock_repo(root: Path) -> tuple[Path, str]:
    """Create/return a tiny committed git repo for local mock publishing.

    The mock repo has exact committed assets and Luau scripts so the real
    release_builder package/sign/publish pipeline can run quickly with a test
    key and mock GitHub/Discord. It is never a production builder checkout.
    """
    root = Path(root).resolve()
    repo = root / ".dev" / "release-publishing" / "mock-repo"
    marker = repo / "commit.txt"
    if marker.is_file() and (repo / ".git").is_dir():
        commit = marker.read_text(encoding="utf-8").strip()
        if len(commit) == 40:
            return repo, commit
    import shutil
    if repo.exists():
        shutil.rmtree(repo)
    for directory in ("assets", "config", "shaders", "Characters", "tools", "scripts/apps"):
        (repo / directory).mkdir(parents=True, exist_ok=True)
    (repo / "version.txt").write_text("2.0.8", encoding="utf-8")
    for name in ("glfw3.dll", "libgcc_s_seh-1.dll", "libstdc++-6.dll", "libwinpthread-1.dll", "tools/ffmpeg.exe"):
        (repo / name).write_bytes(b"mock-runtime-dependency")
    (repo / "assets" / "proof.txt").write_text("mock asset\n", encoding="utf-8")
    (repo / "config" / "proof.json").write_text("{}\n", encoding="utf-8")
    (repo / "shaders" / "proof.glsl").write_text("// mock shader\n", encoding="utf-8")
    (repo / "Characters" / "proof.txt").write_text("mock character\n", encoding="utf-8")
    script_source = root / "scripts" / "apps" / "update-settings.luau"
    if script_source.is_file():
        shutil.copyfile(script_source, repo / "scripts" / "apps" / "update-settings.luau")
    else:
        (repo / "scripts" / "apps" / "update-settings.luau").write_text("-- mock updater ui\n", encoding="utf-8")
    env = os.environ.copy()
    env.update({"GIT_AUTHOR_NAME": "MiMITA Mock Builder", "GIT_AUTHOR_EMAIL": "mock@example.invalid",
                "GIT_COMMITTER_NAME": "MiMITA Mock Builder", "GIT_COMMITTER_EMAIL": "mock@example.invalid",
                "GIT_AUTHOR_DATE": "2026-12-27T00:00:00Z", "GIT_COMMITTER_DATE": "2026-12-27T00:00:00Z"})
    subprocess.run(["git", "-C", str(repo), "init", "-q"], check=True, env=env)
    subprocess.run(["git", "-C", str(repo), "add", "."], check=True, env=env)
    subprocess.run(["git", "-C", str(repo), "commit", "-q", "-m", "Mock release source tree"], check=True, env=env)
    commit = subprocess.check_output(["git", "-C", str(repo), "rev-parse", "HEAD"], text=True).strip()
    marker.write_text(commit + "\n", encoding="utf-8")
    return repo, commit


def safe_error_text(message: str) -> str:
    """Redact common credential shapes before showing a failure in the GUI."""
    import re
    text = str(message or "")
    text = re.sub(r"https://discord(?:app)?\.com/api/webhooks/\S+", "[discord-webhook-redacted]", text)
    text = re.sub(r"(?i)(token|secret|password|authorization)\s*[:=]\s*\S+", r"\1=[redacted]", text)
    text = re.sub(r"\b(gh[pousr]_[A-Za-z0-9_]+)\b", "[github-token-redacted]", text)
    return text[:400]
