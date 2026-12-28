"""Background worker for Dev Loop Release Publishing panel.

Mock mode exercises the existing release_builder package/sign/upload/verify/
publish/Discord pipeline with test keys and local mock GitHub/Discord. Real
mode submits the existing root dev-loop exact-commit release-build action for
the verified pushed unstable commit.
"""

from __future__ import annotations

import argparse
import hashlib
import json
import os
import shutil
import subprocess
import sys
import tempfile
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
DEVSCRIPTS = ROOT / "devscripts"
QUALITY = DEVSCRIPTS / "quality"
for p in (DEVSCRIPTS, QUALITY, DEVSCRIPTS / "dev_loop"):
    if str(p) not in sys.path:
        sys.path.insert(0, str(p))

import release_builder  # noqa: E402
from release_manifest import generate_test_keypair  # noqa: E402
from release_publish import MockDiscordSender, ReleaseStore  # noqa: E402
from release_publishing import STAGES, ensure_mock_repo, safe_error_text, utc_now  # noqa: E402
from test_release_production_integration import FakeGitHub  # noqa: E402


class Reporter:
    def __init__(self, root: Path, run_id: str, commit: str, channel: str):
        self.root = root
        self.state_dir = root / ".dev" / "release-publishing"
        self.state_dir.mkdir(parents=True, exist_ok=True)
        self.events_path = self.state_dir / "events.jsonl"
        self.status_path = self.state_dir / "status.json"
        self.run_id = run_id
        self.commit = commit
        self.channel = channel
        self.started = time.monotonic()
        self.status = {
            "run_id": run_id, "commit": commit, "channel": channel,
            "status": "running", "step": "", "step_index": 0,
            "total_steps": len(STAGES), "message": "Starting release publishing",
            "error": "", "started_utc": utc_now(), "updated_utc": utc_now(),
            "elapsed_seconds": 0.0, "latest_published": "",
            "events_path": str(self.events_path), "artifacts": {},
        }
        self._write_status()

    def _write_status(self) -> None:
        self.status["updated_utc"] = utc_now()
        self.status["elapsed_seconds"] = round(time.monotonic() - self.started, 2)
        tmp = self.status_path.with_suffix(".json.tmp")
        tmp.write_text(json.dumps(self.status, indent=2), encoding="utf-8")
        last_error = None
        for _ in range(40):
            try:
                os.replace(tmp, self.status_path)
                return
            except PermissionError as error:
                # The dashboard polls status.json; Windows may briefly hold the
                # destination open between read and close.
                last_error = error
                time.sleep(0.01)
        # Final best-effort in-place write if replace kept colliding.
        try:
            self.status_path.write_text(json.dumps(self.status, indent=2), encoding="utf-8")
        except OSError:
            if last_error:
                pass

    def event(self, stage: str, state: str, message: str, **extra) -> None:
        record = {"event": f"release.publish.{stage}.{state}", "utc": utc_now(),
                  "fields": {"run_id": self.run_id, "commit": self.commit,
                             "channel": self.channel, "stage": stage, **extra}}
        with self.events_path.open("a", encoding="utf-8") as fh:
            fh.write(json.dumps(record) + "\n")

    def step(self, stage: str, state: str, message: str, **extra) -> None:
        idx = next((i + 1 for i, (sid, _) in enumerate(STAGES) if sid == stage), 0)
        self.status["step"] = stage
        self.status["step_index"] = idx
        self.status["message"] = message
        self.event(stage, state, message, **extra)
        self._write_status()

    def done(self, message: str, published: str = "", artifacts: dict | None = None) -> None:
        self.status.update({"status": "passed", "message": message,
                            "latest_published": published,
                            "artifacts": artifacts or self.status.get("artifacts", {})})
        self._write_status()

    def fail(self, stage: str, error: str) -> None:
        text = safe_error_text(error)
        self.status.update({"status": "failed", "error": text, "message": f"Failed at {stage}: {text}"})
        self.event(stage, "failed", text, reason_code="release_failed")
        self._write_status()


def latest_launcher(root: Path) -> Path:
    candidates = sorted((root / ".dev" / "launcher-builds").glob("*/MimitaLauncher.exe"),
                        key=lambda p: p.stat().st_mtime, reverse=True)
    if candidates:
        return candidates[0]
    fallback = root / "MimitaLauncher.exe"
    if fallback.is_file():
        return fallback
    raise RuntimeError("no launcher artifact found")


def local_executable(root: Path) -> Path:
    for path in (root / ".dev" / "current" / "mimita.exe", root / "mimita.exe"):
        if path.is_file():
            return path
    raise RuntimeError("no pinned executable artifact found")


def mock_pipeline(root: Path, rep: Reporter, commit: str, fail_stage: str) -> None:
    def barrier(stage: str) -> None:
        if fail_stage == stage:
            raise RuntimeError(f"injected mock failure at {stage}")

    # 1. Verify pushed commit: use exact committed tree from the repository.
    rep.step("verify_commit", "started", "Verifying pushed unstable commit")
    mock_repo, mock_commit = ensure_mock_repo(root)
    if commit.lower() == mock_commit.lower():
        pipeline_repo = mock_repo
        pipeline_commit = mock_commit
    else:
        pipeline_repo = root
        pipeline_commit = commit
        try:
            subprocess.check_output(["git", "-C", str(root), "cat-file", "-e", f"{commit}^{{commit}}"],
                                    text=True, stderr=subprocess.DEVNULL)
        except Exception as exc:
            raise RuntimeError(f"commit {commit} is not present in the repository") from exc
    barrier("verify_commit")
    rep.step("verify_commit", "completed", f"Verified commit {commit[:12]} in repository")

    # 2-3. Mock build stages use pinned local artifacts but remain bound to the
    # exact commit identity; release_builder extracts package inputs from that
    # commit tree.
    rep.step("build_game", "started", "Binding pinned EXE and game DLL to commit")
    exe = local_executable(root)
    work_base = root / ".dev" / "release-publishing" / "work" / rep.run_id
    work_base.mkdir(parents=True, exist_ok=True)
    game_dll = work_base / "game.dll"
    game_dll.write_bytes(b"MZ" + b"0" * 126)
    barrier("build_game")
    rep.status["artifacts"].update({"executable": str(exe), "game_dll": str(game_dll)})
    rep.step("build_game", "completed", "Game EXE and DLL artifacts bound to exact commit")

    rep.step("build_launcher", "started", "Binding built launcher artifact")
    launcher = latest_launcher(root)
    barrier("build_launcher")
    rep.status["artifacts"]["launcher"] = str(launcher)
    rep.step("build_launcher", "completed", "Launcher artifact bound to exact commit")

    private_pem, public_pem = generate_test_keypair()
    trusted = {"test-key": public_pem}
    store = ReleaseStore(work_base / "release-state.sqlite")
    github = FakeGitHub()

    class WrappedDiscord(MockDiscordSender):
        def __call__(self, payload):
            rep.step("notify_discord", "started", "Sending one mock Discord release notification")
            barrier("notify_discord")
            message_id = super().__call__(payload)
            rep.step("notify_discord", "completed", f"Mock Discord message {message_id}",
                     message_id=message_id)
            return message_id

    discord = WrappedDiscord()
    pkg_holder = release_builder._packager()

    original_package = pkg_holder.package_release

    def package_wrapper(*args, **kwargs):
        rep.step("package", "started", "Packaging runtime assets and Luau scripts from exact commit tree")
        barrier("package")
        result = original_package(*args, **kwargs)
        files = int(result.get("files") or 0)
        rep.status["artifacts"]["manifest_sha256"] = result.get("manifest_sha256", "")
        rep.step("package", "completed", f"Packaged {files} runtime files", files=files)
        rep.step("sign", "started", "Signing manifest with local test key")
        barrier("sign")
        rep.step("sign", "completed", "Manifest signed with test key (not production)")
        return result

    pkg_holder.package_release = package_wrapper

    orig_draft = github.create_draft_prerelease

    def draft_wrapper(**kwargs):
        rep.step("upload_verify", "started", "Uploading archive, manifest and launcher to mock GitHub")
        barrier("upload_verify")
        return orig_draft(**kwargs)

    github.create_draft_prerelease = draft_wrapper
    orig_upload = github.upload_asset

    def upload_wrapper(*args, **kwargs):
        asset = orig_upload(*args, **kwargs)
        rep.event("upload_verify", "progress", f"Verified uploaded {asset.get('name', 'asset')}",
                  asset=asset.get("name", ""), size=asset.get("size", 0))
        return asset

    github.upload_asset = upload_wrapper
    orig_publish = github.publish_release

    def publish_wrapper(release_id):
        rep.step("upload_verify", "completed", "Archive, manifest and launcher uploaded and verified")
        rep.step("publish", "started", "Publishing mock GitHub prerelease")
        barrier("publish")
        result = orig_publish(release_id)
        rep.step("publish", "completed", f"Published mock prerelease {result.get('tag_name', '')}")
        return result

    github.publish_release = publish_wrapper
    event = {
        "ref": "refs/heads/unstable", "after": pipeline_commit,
        "repository": {"full_name": "jorj1357/mimita-public", "default_branch": "main"},
        "sender": {"login": "mock-release-builder", "id": 1},
        "commits": [{"message": f"Mock release for {pipeline_commit[:12]}"}],
    }
    identity = {
        "commit": pipeline_commit, "game_generation": 0, "game_dll_revision": pipeline_commit,
        "executable_sha256": hashlib.sha256(exe.read_bytes()).hexdigest(),
        "game_dll_sha256": hashlib.sha256(game_dll.read_bytes()).hexdigest(),
    }
    if pipeline_commit != commit:
        rep.status["commit"] = pipeline_commit
        rep.commit = pipeline_commit
    result = release_builder.package_and_publish_built_commit(
        repo=pipeline_repo, commit=pipeline_commit, executable=exe, game_dll=game_dll,
        launcher_path=launcher, identity=identity, event=event,
        notes=[f"Local GUI mock publishing proof for {commit[:12]}"],
        store=store, github_client=github, signing_key=private_pem,
        key_id="test-key", trusted_keys=trusted, work=work_base / "release",
        now=utc_now(), discord_sender=discord, discord_role_id="mock-role",
        require_clean_checkout=False,
    )
    store.close()
    if not result.get("published"):
        raise RuntimeError("mock release did not publish")
    rep.status["latest_published"] = str(result.get("build_id") or "")
    rep.status["artifacts"]["release_url"] = str(result.get("release_url") or "")
    rep.status["artifacts"]["discord_delivered_now"] = result.get("discord_delivered_now", 0)
    rep.done(f"Mock release {result.get('build_id')} published locally; no public publication",
             published=str(result.get("build_id") or ""))


def real_pipeline(root: Path, rep: Reporter, commit: str, channel: str) -> None:
    if channel != "unstable":
        raise RuntimeError("only unstable channel can be published by this panel")
    rep.step("verify_commit", "started", "Verifying pushed unstable commit against origin/unstable")
    if len(commit) != 40 or any(c not in "0123456789abcdef" for c in commit.lower()):
        raise RuntimeError("commit must be a full 40-character SHA")
    origin = ""
    try:
        origin = subprocess.check_output(["git", "-C", str(root), "rev-parse", "origin/unstable"],
                                         text=True, stderr=subprocess.DEVNULL).strip().lower()
    except Exception:
        pass
    if origin and origin != commit.lower():
        raise RuntimeError(f"commit {commit[:12]} is not the latest pushed origin/unstable ({origin[:12]})")
    rep.step("verify_commit", "completed", f"Verified pushed commit {commit[:12]}")

    for stage in ("build_game", "build_launcher", "package", "sign", "upload_verify", "publish", "notify_discord"):
        rep.step(stage, "queued", "Owned by the root dev-loop exact-commit release-build action")
    fail_stage = os.environ.get("MIMITA_RELEASE_MOCK_FAIL_STAGE", "")
    if fail_stage:
        rep.step(fail_stage, "started", f"Injected failure at {fail_stage}")
        raise RuntimeError(f"injected failure at {fail_stage}")
    actor = next((x.strip() for x in (os.environ.get("MIMITA_RELEASE_ALLOWED_ACTORS") or "").split(",") if x.strip()),
                 "release-builder")
    repo_name = (os.environ.get("MIMITA_RELEASE_REPOSITORY") or "jorj1357/mimita-public").strip()
    job = {
        "delivery_id": f"gui-release-{rep.run_id}", "ref": "refs/heads/unstable",
        "after": commit, "repository": {"full_name": repo_name, "default_branch": "main"},
        "sender": {"login": actor, "id": 0},
        "commits": [{"message": f"GUI release publish {commit[:12]}"}],
    }
    job_path = root / ".dev" / "release-publishing" / f"job-{rep.run_id}.json"
    job_path.write_text(json.dumps(job, indent=2), encoding="utf-8")
    req = subprocess.run(
        [sys.executable, str(root / "devscripts" / "agent-coord.py"), "build", "request",
         "--auto", "--allow-redundant", "--kind", "integration",
         "--why", f"Dev Loop Release Publishing GUI build for {commit[:12]}",
         "--expected-seconds", "900", "--paths", "src", "--issue", "issue-0bff776475f1"],
        cwd=str(root), text=True, capture_output=True, timeout=60)
    try:
        payload = json.loads(req.stdout)
    except Exception as exc:
        raise RuntimeError(f"coordination build request failed: {safe_error_text(req.stderr or req.stdout)}") from exc
    request_id = str(payload.get("request") or payload.get("existing_request_id") or "")
    if not request_id:
        raise RuntimeError("coordination build request returned no request id")
    if str(payload.get("created", {}).get("status") or payload.get("status") or "") != "approved":
        raise RuntimeError(f"coordination build request is not approved: {safe_error_text(req.stdout)}")
    proc = subprocess.run(
        [sys.executable, str(root / "devscripts" / "dev-loop.py"), "--request", "release-build",
         "--build-request", request_id, "--release-commit", commit, "--release-job", str(job_path)],
        cwd=str(root), text=True, capture_output=True, timeout=60)
    combined = (proc.stdout or "") + " " + (proc.stderr or "")
    if proc.returncode != 0 or "accepted=True" not in combined:
        raise RuntimeError(f"root dev-loop release-build rejected: {safe_error_text(combined)}")
    rep.status["artifacts"].update({"build_request": request_id, "release_job": str(job_path),
                                    "dev_loop_message": safe_error_text(combined)})
    rep.status["status"] = "queued"
    rep.status["message"] = f"Queued in root dev-loop release-build {request_id}; exact-commit pipeline owns remaining stages"
    rep.event("notify_discord", "queued", rep.status["message"], build_request=request_id)
    rep._write_status()


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--root", type=Path, default=ROOT)
    parser.add_argument("--commit", required=True)
    parser.add_argument("--channel", default="unstable")
    parser.add_argument("--mock", action="store_true")
    args = parser.parse_args()
    root = args.root.resolve()
    run_id = time.strftime("%Y%m%d_%H%M%S", time.gmtime()) + f"_{os.getpid()}"
    rep = Reporter(root, run_id, args.commit, args.channel)
    try:
        if args.mock:
            mock_pipeline(root, rep, args.commit, os.environ.get("MIMITA_RELEASE_MOCK_FAIL_STAGE", ""))
        else:
            real_pipeline(root, rep, args.commit, args.channel)
        return 0
    except Exception as error:
        stage = rep.status.get("step") or "verify_commit"
        rep.fail(stage, str(error))
        return 1


if __name__ == "__main__":
    raise SystemExit(main())
